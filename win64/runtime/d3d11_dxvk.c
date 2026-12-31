#include <stdint.h>
volatile uint64_t g_arkham_present_frames = 0;
static uint64_t ak_last_zfg_frames = 0;
// d3d11.dll and dxgi.dll on DXMT, a Direct3D 11 implementation for Metal built as native libraries (dxmt/dxmt.mk),
// for a game that imports them (D3D11_BACKEND = dxmt in its Makefile).
//
// The game gets DXMT's own objects. A Direct3D object is a pointer to a table of functions (its vtable), and the
// game calls a method by calling the function in the table. DXMT's tables hold arm64 functions, which the runtime
// doesn't know as guest code: such a call ends in rt_unknown_call (rt.c), which this file answers. For every
// object the game is handed, the bridge has "adopted" its vtable: it knows each function in it and the shim that
// calls it with a Win64 call's arguments. The shims are generated from the Direct3D headers (tools/gen_d3d11.py,
// which also explains what they translate); the few that need more are written here.
//
// What the bridge doesn't do:
// - Exclusive fullscreen: a swap chain asked to go fullscreen stays a window, and a display's mode is never changed.
//   A game's full-screen window (as SDL2 makes one) works, being an ordinary window.
// - Objects the game implements and hands to Direct3D (an IUnknown for SetPrivateDataInterface): DXMT would call
//   guest code as if it were arm64.
// - Handles: a HANDLE argument or result (shared resources, a swap chain's frame latency event) is passed through
//   as the number it is, and DXMT's native build has no Windows handles behind it.
// - An interface asked for by an IID that isn't in the headers the shims come from: the call says so in the log
//   and the game then calls a function the bridge doesn't know.
#include <dlfcn.h>
#include <limits.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <wchar.h>
// the Windows headers first: rt.h's short macro names (A0, G, PTR...) must not reach them
#define CINTERFACE
#define COBJMACROS
#include <d3d11_4.h>
#include <d3d11sdklayers.h>
#include <dxgi1_6.h>
#undef interface   // the Windows headers' word for struct; here it is a name
#include "host/process.h"
#include "rt.h"

// ---------------- reading a Win64 call ----------------

// Where argument `position` of the call is (This is 0): its register, or its 8 bytes on the guest's stack.
static void *argument_slot(CPU *c, int position) {
    switch (position) {
    case 0:
        return &c->rcx;
    case 1:
        return &c->rdx;
    case 2:
        return &c->r8;
    case 3:
        return &c->r9;
    default:
        return PTR(c->rsp + 8 + 8 * (uint64_t)position);
    }
}

// The argument's bytes. Win64 passes a value of 1, 2, 4 or 8 bytes in the slot and any other by a pointer in it.
static void *argument_bytes(CPU *c, int position, size_t size) {
    void *slot = argument_slot(c, position);
    if (size == 1 || size == 2 || size == 4 || size == 8)
        return slot;
    return *(void **)slot;
}

#define ARGUMENT(type, position) (*(type *)argument_bytes(c, position, sizeof(type)))
// a float among the first four arguments is in the xmm register of its position
#define ARGUMENT_IN_XMM(type, position) (*(type *)&c->xmm[position])

#define RETURN(result)                                                                                                 \
    do {                                                                                                               \
        _Static_assert(sizeof(result) <= 8, "a result this large is returned through a pointer");                      \
        c->rax = 0;                                                                                                    \
        memcpy(&c->rax, &(result), sizeof(result));                                                                    \
    } while (0)
#define RETURN_IN_XMM(result) (c->xmm[0].f[0] = (result))

// Guest text has 16-bit characters and the host's wchar_t has 32: a copy for the call, to free(). NULL stays NULL.
static wchar_t *bridge_wide_text(const uint16_t *text) {
    if (!text)
        return NULL;
    size_t length = 0;
    while (text[length])
        length++;
    wchar_t *wide = malloc((length + 1) * sizeof *wide);
    for (size_t k = 0; k <= length; k++)
        wide[k] = text[k];
    return wide;
}

// ---------------- the functions the bridge knows ----------------

typedef void (*BridgeShim)(CPU *c, uint64_t target);

typedef struct {
    const char *name;   // "ID3D11Device::CreateBuffer"
    BridgeShim shim;
} BridgeMethod;

typedef struct BridgeInterface {
    const char *name;
    GUID iid;
    const BridgeMethod *methods;   // in vtable order
    int method_count;
} BridgeInterface;

// An arm64 function of DXMT's and the shim that calls it. The table is only added to; `address` is written last,
// so a game thread can look a function up while another adopts an object.
typedef struct {
    _Atomic uint64_t address;
    BridgeShim shim;
    const char *name;
    uint8_t qx_kind;
} KnownFunction;

#define KNOWN_SLOTS 16384   // a power of two; the headers have about 2000 methods
static KnownFunction known[KNOWN_SLOTS];
static int known_count;

// A vtable whose functions are all known for an interface, so adopting another object of its kind is one lookup.
typedef struct {
    _Atomic(void *) vtable;
    const BridgeInterface *interface;
} AdoptedTable;

#define ADOPTED_SLOTS 4096
static AdoptedTable adopted[ADOPTED_SLOTS];
static int adopted_count;

static pthread_mutex_t adopt_lock = PTHREAD_MUTEX_INITIALIZER;

static size_t slot_of(uint64_t value, size_t slots) {
    return (size_t)((value >> 3) * 0x9E3779B97F4A7C15ull >> 40) & (slots - 1);
}

static KnownFunction *find_known(uint64_t address) {
    for (size_t slot = slot_of(address, KNOWN_SLOTS);; slot = (slot + 1) & (KNOWN_SLOTS - 1)) {
        uint64_t there = atomic_load_explicit(&known[slot].address, memory_order_relaxed);
        if (there == address)
            return &known[slot];
        if (!there)
            return NULL;
    }
}

// With adopt_lock held.

// ---------------- Arkham Quixote Native Buffer & Staging-Texture Pool ----------------
#define QX_SLOTS 16384
#define QX_MAX_FREE_BUF 256
#define QX_MAX_FREE_TEX 128
#define QX_MAX_BUF_BYTES (48u << 20)
#define QX_MAX_TEX_BYTES (24u << 20)

typedef struct {
    void *obj;
    uint8_t state; uint32_t freed_frame;
    uint8_t kind;
    uint32_t bytes;
    uint32_t stamp;
    union {
        D3D11_BUFFER_DESC buf;
        D3D11_TEXTURE2D_DESC tex;
    } desc;
} QxEntry;

static QxEntry qx_tbl[QX_SLOTS];

/* ================ ASTERWAKE VULKAN & TURNIP SUITE (QUIXOTE OFF DEFAULT) ================ */
#include <sys/mman.h>
#include <fcntl.h>
#define AK_REAP_CAP 4096
#define AK_TS_RING  4
#define AK_QD2      2

static volatile uint8_t *g_aw_shm = NULL;
static int g_aw_shm_tried = 0;
static volatile uint32_t g_ak_frame_no = 10;
static volatile uint64_t g_ak_state_gen = 1;

typedef struct { void *obj; uint32_t frame; } AkReapItem;
static AkReapItem g_reap_q[AK_REAP_CAP];
static volatile uint32_t g_reap_head = 0, g_reap_tail = 0;
static pthread_mutex_t g_reap_push_mu = PTHREAD_MUTEX_INITIALIZER;
static int g_reap_started = 0;

static inline volatile uint8_t *ak_get_aw_shm(void) {
    if (__builtin_expect(g_aw_shm != NULL, 1)) return g_aw_shm;
    if (__builtin_expect(g_aw_shm_tried, 1)) return NULL;
    g_aw_shm_tried = 1;
    const char *p = getenv("ARKHAM_WARP_SHM");
    if (!p || !*p) return NULL;
    int fd = open(p, O_RDWR);
    if (fd < 0) return NULL;
    void *m = mmap(NULL, 256, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    close(fd);
    if (m != MAP_FAILED) g_aw_shm = (volatile uint8_t *)m;
    return g_aw_shm;
}

static inline uint32_t ak_aw_flags(void) {
    volatile uint8_t *m = ak_get_aw_shm();
    return m ? *(volatile uint32_t *)(m + 80) : 29u;
}
static inline uint32_t ak_aw_timing_mode(void) {
    volatile uint8_t *m = ak_get_aw_shm();
    return m ? *(volatile uint32_t *)(m + 84) : 0u;
}

static void *ak_turnip_reaper_fn(void *arg) {
    (void)arg;
    for (;;) {
        uint32_t cur_f = __atomic_load_n(&g_ak_frame_no, __ATOMIC_RELAXED);
        uint32_t t = __atomic_load_n(&g_reap_tail, __ATOMIC_RELAXED);
        uint32_t h = __atomic_load_n(&g_reap_head, __ATOMIC_ACQUIRE);
        uint32_t budget = 0;
        while (t != h && budget < 64u) {
            AkReapItem it = *(g_reap_q + (t & (AK_REAP_CAP - 1u)));
            if ((uint32_t)(cur_f - it.frame) < 2u) break;
            __atomic_store_n(&g_reap_tail, t + 1u, __ATOMIC_RELEASE);
            if (it.obj) {
                typedef uint32_t (*PFN_Rel)(void *);
                void **vt = *(void ***)it.obj;
                ((PFN_Rel)*(vt + 2))(it.obj);
            }
            t++;
            budget++;
        }
        usleep(budget == 64u ? 500 : 3000);
    }
    return NULL;
}

static inline void ak_reap_push_bg(void *obj) {
    if (!obj) return;
    if (__builtin_expect(!g_reap_started, 0)) {
        pthread_mutex_lock(&g_reap_push_mu);
        if (!g_reap_started) {
            g_reap_started = 1;
            pthread_t th;
            if (pthread_create(&th, NULL, ak_turnip_reaper_fn, NULL) == 0) pthread_detach(th);
        }
        pthread_mutex_unlock(&g_reap_push_mu);
    }
    if (0) {
        typedef uint32_t (*PFN_Rel)(void *);
        void **vt = *(void ***)obj;
        ((PFN_Rel)*(vt + 2))(obj);
        return;
    }
    pthread_mutex_lock(&g_reap_push_mu);
    uint32_t h = g_reap_head;
    uint32_t t = __atomic_load_n(&g_reap_tail, __ATOMIC_ACQUIRE);
    if ((h - t) < (AK_REAP_CAP - 2u)) {
        AkReapItem *slot = g_reap_q + (h & (AK_REAP_CAP - 1u));
        slot->obj = obj;
        slot->frame = __atomic_load_n(&g_ak_frame_no, __ATOMIC_RELAXED);
        __atomic_store_n(&g_reap_head, h + 1u, __ATOMIC_RELEASE);
        pthread_mutex_unlock(&g_reap_push_mu);
    } else {
        pthread_mutex_unlock(&g_reap_push_mu);
        typedef uint32_t (*PFN_Rel)(void *);
        void **vt = *(void ***)obj;
        ((PFN_Rel)*(vt + 2))(obj);
    }
}

typedef struct { uint64_t Frequency; int Disjoint; } AkTsDisjoint;
static void *g_ts_dev = NULL, *g_ts_ctx = NULL;
static void *g_ts_disj[AK_TS_RING], *g_ts_q0[AK_TS_RING], *g_ts_q1[AK_TS_RING], *g_ts_q2[AK_TS_RING];
static uint8_t g_ts_active[AK_TS_RING], g_ts_mid_done = 0, g_ts_begun = 0;
static uint32_t g_ts_slot = 0, g_ts_draws_in_frame = 0;

static void ak_gpu_ts_init(void *dev) {
    if (!dev || g_ts_dev) return;
    typedef int32_t (*PFN_CreateQuery)(void *, const uint32_t *, void **);
    typedef void (*PFN_GetImmCtx)(void *, void **);
    void **dvt = *(void ***)dev;
    void *imm = NULL;
    ((PFN_GetImmCtx)*(dvt + 40))(dev, &imm);
    if (!imm) return;
    uint32_t d_disj[AK_QD2] = { 3u, 0u };
    uint32_t d_ts[AK_QD2]   = { 2u, 0u };
    for (int i = 0; i < AK_TS_RING; i++) {
        if (((PFN_CreateQuery)*(dvt + 24))(dev, d_disj, g_ts_disj + i) < 0) return;
        if (((PFN_CreateQuery)*(dvt + 24))(dev, d_ts,   g_ts_q0 + i) < 0) return;
        if (((PFN_CreateQuery)*(dvt + 24))(dev, d_ts,   g_ts_q1 + i) < 0) return;
        if (((PFN_CreateQuery)*(dvt + 24))(dev, d_ts,   g_ts_q2 + i) < 0) return;
    }
    g_ts_ctx = imm;
    g_ts_dev = dev;
}

static inline void ak_gpu_ts_on_draw(void *ctx) {
    uint32_t mode = ak_aw_timing_mode();
    if (__builtin_expect(mode == 0u || !g_ts_ctx || ctx != g_ts_ctx, 1)) return;
    typedef void (*PFN_Async)(void *, void *);
    void **cvt = *(void ***)ctx;
    uint32_t s = g_ts_slot & (AK_TS_RING - 1u);
    if (!g_ts_begun) {
        g_ts_begun = 1;
        g_ts_mid_done = 0;
        g_ts_draws_in_frame = 0;
        ((PFN_Async)*(cvt + 27))(ctx, *(g_ts_disj + s));
        ((PFN_Async)*(cvt + 28))(ctx, *(g_ts_q0 + s));
    }
    g_ts_draws_in_frame++;
    if (mode == 2u && !g_ts_mid_done && g_ts_draws_in_frame == 140u) {
        g_ts_mid_done = 1;
        ((PFN_Async)*(cvt + 28))(ctx, *(g_ts_q1 + s));
    }
}

static void ak_gpu_ts_on_present(void) {
    uint32_t mode = ak_aw_timing_mode();
    volatile uint8_t *shm = ak_get_aw_shm();
    if (!mode || !g_ts_ctx || !shm) { g_ts_begun = 0; return; }
    typedef void (*PFN_Async)(void *, void *);
    typedef int32_t (*PFN_GetData)(void *, void *, void *, uint32_t, uint32_t);
    void **cvt = *(void ***)g_ts_ctx;
    uint32_t s = g_ts_slot & (AK_TS_RING - 1u);
    if (g_ts_begun) {
        if (mode == 2u && !g_ts_mid_done) ((PFN_Async)*(cvt + 28))(g_ts_ctx, *(g_ts_q1 + s));
        ((PFN_Async)*(cvt + 28))(g_ts_ctx, *(g_ts_q2 + s));
        ((PFN_Async)*(cvt + 28))(g_ts_ctx, *(g_ts_disj + s));
        *(g_ts_active + s) = 1;
        g_ts_begun = 0;
    }
    uint32_t rd = (g_ts_slot + 1u) & (AK_TS_RING - 1u);
    if (*(g_ts_active + rd)) {
        AkTsDisjoint dj = {0, 0};
        uint64_t t0 = 0, t1 = 0, t2 = 0;
        if (((PFN_GetData)*(cvt + 29))(g_ts_ctx, *(g_ts_disj + rd), &dj, sizeof(dj), 1u) == 0 && !dj.Disjoint && dj.Frequency > 0) {
            int ok0 = (((PFN_GetData)*(cvt + 29))(g_ts_ctx, *(g_ts_q0 + rd), &t0, 8u, 1u) == 0);
            int ok2 = (((PFN_GetData)*(cvt + 29))(g_ts_ctx, *(g_ts_q2 + rd), &t2, 8u, 1u) == 0);
            if (ok0 && ok2 && t2 >= t0) {
                float total_ms = (float)((double)(t2 - t0) * 1000.0 / (double)dj.Frequency);
                *(volatile float *)(shm + 88) = total_ms;
                if (mode == 2u && ((PFN_GetData)*(cvt + 29))(g_ts_ctx, *(g_ts_q1 + rd), &t1, 8u, 1u) == 0 && t1 >= t0 && t2 >= t1) {
                    *(volatile float *)(shm + 92) = (float)((double)(t1 - t0) * 1000.0 / (double)dj.Frequency);
                    *(volatile float *)(shm + 96) = (float)((double)(t2 - t1) * 1000.0 / (double)dj.Frequency);
                }
            }
            *(g_ts_active + rd) = 0;
        }
    }
    g_ts_slot++;
}
/* ======================================================================================= */

static pthread_mutex_t qx_mu = PTHREAD_MUTEX_INITIALIZER;
static uint32_t qx_free_bufs = 0, qx_free_texs = 0;
static uint16_t qx_fbuf[QX_MAX_FREE_BUF];
static uint16_t qx_ftex[QX_MAX_FREE_TEX];
static uint64_t qx_free_buf_bytes = 0, qx_free_tex_bytes = 0;
static uint32_t qx_used_slots = 0, qx_stamp = 0;
static uint64_t qx_buf_hits = 0, qx_tex_hits = 0;

static inline uint32_t qx_native_addref(void *obj) {
    typedef uint32_t (*Fn)(void *);
    void **vt = *(void ***)obj;
    return ((Fn)(*(vt + 1)))(obj);
}
static inline uint32_t qx_native_release(void *obj) {
    typedef uint32_t (*Fn)(void *);
    void **vt = *(void ***)obj;
    return ((Fn)(*(vt + 2)))(obj);
}
static uint32_t qx_tex_est_bytes(const D3D11_TEXTURE2D_DESC *d) {
    uint64_t px = (uint64_t)(d->Width ? d->Width : 1) * (uint64_t)(d->Height ? d->Height : 1);
    uint64_t arr = d->ArraySize ? d->ArraySize : 1;
    uint64_t b = px * 4ull * arr;
    if (d->MipLevels != 1) b = (b * 4ull) / 3ull;
    return b > 0x7FFFFFFFull ? 0x7FFFFFFFu : (uint32_t)b;
}
static void *qx_pop_buf(const D3D11_BUFFER_DESC *desc) {
    pthread_mutex_lock(&qx_mu);
    if (qx_free_bufs > 0) {
        for (uint32_t k = 0; k < qx_free_bufs; k++) {
            size_t i = qx_fbuf[k];
            if (qx_tbl[i].bytes == desc->ByteWidth &&
                memcmp(&qx_tbl[i].desc.buf, desc, sizeof(*desc)) == 0) {
                void *obj = qx_tbl[i].obj;
                qx_tbl[i].state = 1;
                qx_fbuf[k] = qx_fbuf[--qx_free_bufs];
                qx_free_buf_bytes -= qx_tbl[i].bytes;
                uint64_t hits = ++qx_buf_hits;
                pthread_mutex_unlock(&qx_mu);
                qx_native_addref(obj);
                if (hits == 1 || hits == 100 || hits == 1000 || hits == 5000)
                    rt_log("[quixote] buffer pool hits=%llu (free=%u, %llu KB)",
                           (unsigned long long)hits, qx_free_bufs, (unsigned long long)(qx_free_buf_bytes >> 10));
                return obj;
            }
        }
    }
    pthread_mutex_unlock(&qx_mu);
    return NULL;
}
static void *qx_pop_tex(const D3D11_TEXTURE2D_DESC *desc) {
    if ((ak_aw_flags() & 2u) == 0u) return NULL;
    uint32_t cur_f = __atomic_load_n(&g_ak_frame_no, __ATOMIC_RELAXED);
    pthread_mutex_lock(&qx_mu);
    if (qx_free_texs > 0) {
        for (uint32_t k = 0; k < qx_free_texs; k++) {
            size_t i = qx_ftex[k];
            if ((uint32_t)(cur_f - qx_tbl[i].freed_frame) >= 4u && qx_tbl[i].desc.tex.Width == desc->Width &&
                qx_tbl[i].desc.tex.Height == desc->Height &&
                memcmp(&qx_tbl[i].desc.tex, desc, sizeof(*desc)) == 0) {
                void *obj = qx_tbl[i].obj;
                qx_tbl[i].state = 1;
                qx_ftex[k] = qx_ftex[--qx_free_texs];
                qx_free_tex_bytes -= qx_tbl[i].bytes;
                uint64_t hits = ++qx_tex_hits;
                pthread_mutex_unlock(&qx_mu);
                qx_native_addref(obj);
                if (hits == 1 || hits == 100 || hits == 1000)
                    rt_log("[quixote] staging-tex pool hits=%llu (free=%u, %llu KB)",
                           (unsigned long long)hits, qx_free_texs, (unsigned long long)(qx_free_tex_bytes >> 10));
                return obj;
            }
        }
    }
    pthread_mutex_unlock(&qx_mu);
    return NULL;
}
static void qx_track_buf(void *obj, const D3D11_BUFFER_DESC *desc) {
    pthread_mutex_lock(&qx_mu);
    if (qx_used_slots < (QX_SLOTS * 3) / 4) {
        size_t slot = slot_of((uint64_t)(uintptr_t)obj, QX_SLOTS);
        size_t tomb = QX_SLOTS;
        size_t chosen = QX_SLOTS;
        for (size_t n = 0; n < QX_SLOTS; n++, slot = (slot + 1) & (QX_SLOTS - 1)) {
            if (qx_tbl[slot].state == 0) { chosen = (tomb < QX_SLOTS) ? tomb : slot; break; }
            if (qx_tbl[slot].state == 3 && tomb == QX_SLOTS) tomb = slot;
            if ((qx_tbl[slot].state == 1 || qx_tbl[slot].state == 2) && qx_tbl[slot].obj == obj) {
                pthread_mutex_unlock(&qx_mu);
                return;
            }
        }
        if (chosen >= QX_SLOTS) chosen = tomb;
        if (chosen >= QX_SLOTS) { pthread_mutex_unlock(&qx_mu); return; }
        slot = chosen;
        qx_tbl[slot].obj = obj;
        qx_tbl[slot].state = 1;
        qx_tbl[slot].kind = 1;
        qx_tbl[slot].bytes = desc->ByteWidth;
        qx_tbl[slot].desc.buf = *desc;
        qx_used_slots++;
        pthread_mutex_unlock(&qx_mu);
        qx_native_addref(obj);
        return;
    }
    pthread_mutex_unlock(&qx_mu);
}
static void qx_track_tex(void *obj, const D3D11_TEXTURE2D_DESC *desc) {
    pthread_mutex_lock(&qx_mu);
    if (qx_used_slots < (QX_SLOTS * 3) / 4) {
        size_t slot = slot_of((uint64_t)(uintptr_t)obj, QX_SLOTS);
        size_t tomb = QX_SLOTS;
        size_t chosen = QX_SLOTS;
        for (size_t n = 0; n < QX_SLOTS; n++, slot = (slot + 1) & (QX_SLOTS - 1)) {
            if (qx_tbl[slot].state == 0) { chosen = (tomb < QX_SLOTS) ? tomb : slot; break; }
            if (qx_tbl[slot].state == 3 && tomb == QX_SLOTS) tomb = slot;
            if ((qx_tbl[slot].state == 1 || qx_tbl[slot].state == 2) && qx_tbl[slot].obj == obj) {
                pthread_mutex_unlock(&qx_mu);
                return;
            }
        }
        if (chosen >= QX_SLOTS) chosen = tomb;
        if (chosen >= QX_SLOTS) { pthread_mutex_unlock(&qx_mu); return; }
        slot = chosen;
        qx_tbl[slot].obj = obj;
        qx_tbl[slot].state = 1;
        qx_tbl[slot].kind = 2;
        qx_tbl[slot].bytes = qx_tex_est_bytes(desc);
        qx_tbl[slot].desc.tex = *desc;
        qx_used_slots++;
        pthread_mutex_unlock(&qx_mu);
        qx_native_addref(obj);
        return;
    }
    pthread_mutex_unlock(&qx_mu);
}
static int qx_on_release_one(void *obj) {
    void *evict_obj = NULL;
    int handled = 0;
    pthread_mutex_lock(&qx_mu);
    size_t slot = slot_of((uint64_t)(uintptr_t)obj, QX_SLOTS);
    for (size_t n = 0; n < QX_SLOTS; n++, slot = (slot + 1) & (QX_SLOTS - 1)) {
        if (qx_tbl[slot].state == 0) break;
        if (qx_tbl[slot].state == 1 && qx_tbl[slot].obj == obj) {
            handled = 1;
            uint8_t kind = qx_tbl[slot].kind;
            uint32_t b = qx_tbl[slot].bytes;
            int fit = (kind == 1)
                ? (qx_free_bufs < QX_MAX_FREE_BUF && qx_free_buf_bytes + b <= QX_MAX_BUF_BYTES)
                : (qx_free_texs < QX_MAX_FREE_TEX && qx_free_tex_bytes + b <= QX_MAX_TEX_BYTES);
            if (fit) {
                qx_tbl[slot].state = 2;
                qx_tbl[slot].stamp = ++qx_stamp;
                if (kind == 1) { qx_fbuf[qx_free_bufs++] = (uint16_t)slot; qx_free_buf_bytes += b; }
                else           { qx_ftex[qx_free_texs++] = (uint16_t)slot; qx_free_tex_bytes += b; }
            } else {
                qx_tbl[slot].state = 3;
                qx_tbl[slot].obj = NULL;
                qx_used_slots--;
                evict_obj = obj;
            }
            break;
        }
    }
    pthread_mutex_unlock(&qx_mu);
    if (evict_obj) ak_reap_push_bg(evict_obj);
    return handled;
}


static void learn_function(uint64_t address, const BridgeMethod *method) {
    KnownFunction *function = find_known(address);
    if (function) {
        // One function in two tables is normal (an interface and the one it extends). With two different shims
        // it isn't: the second would read the call's arguments the wrong way.
        if (function->shim != method->shim)
            rt_log("[d3d11] one function is both %s and %s; calls to it are made as %s\n", function->name, method->name,
                   function->name);
        return;
    }
    if (known_count == KNOWN_SLOTS / 2) {
        rt_log("[d3d11] too many Direct3D functions (raise KNOWN_SLOTS)\n");
        abort();
    }
    size_t slot = slot_of(address, KNOWN_SLOTS);
    while (atomic_load_explicit(&known[slot].address, memory_order_relaxed))
        slot = (slot + 1) & (KNOWN_SLOTS - 1);
    known[slot].shim = method->shim;
    known[slot].name = method->name;
    known[slot].qx_kind =
        (strstr(method->name, "::Release") != NULL) ? 1 :
        (strcmp(method->name, "ID3D11Device::CreateBuffer") == 0) ? 2 :
        (strcmp(method->name, "ID3D11Device::CreateTexture2D") == 0) ? 3 : 0;
    atomic_store(&known[slot].address, address);
    known_count++;
}

static int is_adopted(void *vtable, const BridgeInterface *interface) {
    size_t slot = slot_of((uint64_t)(uintptr_t)vtable ^ (uint64_t)(uintptr_t)interface, ADOPTED_SLOTS);
    for (;; slot = (slot + 1) & (ADOPTED_SLOTS - 1)) {
        void *there = atomic_load(&adopted[slot].vtable);
        if (!there)
            return 0;
        if (there == vtable && adopted[slot].interface == interface)
            return 1;
    }
}

// Makes the functions of the object's vtable callable by the game, as the methods of `interface`.
static void adopt_object(void *object, const BridgeInterface *interface) {
    void **vtable = *(void ***)object;
    if (is_adopted(vtable, interface))
        return;
    pthread_mutex_lock(&adopt_lock);
    if (!is_adopted(vtable, interface)) {
        for (int k = 0; k < interface->method_count; k++)
            learn_function((uint64_t)(uintptr_t)vtable[k], &interface->methods[k]);
        if (adopted_count == ADOPTED_SLOTS / 2) {
            rt_log("[d3d11] too many kinds of Direct3D object (raise ADOPTED_SLOTS)\n");
            abort();
        }
        size_t slot = slot_of((uint64_t)(uintptr_t)vtable ^ (uint64_t)(uintptr_t)interface, ADOPTED_SLOTS);
        while (atomic_load(&adopted[slot].vtable))
            slot = (slot + 1) & (ADOPTED_SLOTS - 1);
        adopted[slot].interface = interface;
        atomic_store(&adopted[slot].vtable, vtable);
        adopted_count++;
    }
    pthread_mutex_unlock(&adopt_lock);
}

// The objects a call handed back in objects[0..count), each NULL or an `interface`.
static void bridge_adopt(void **objects, unsigned count, const BridgeInterface *interface) {
    if (!objects)
        return;
    for (unsigned k = 0; k < count; k++)
        if (objects[k])
            adopt_object(objects[k], interface);
}

static void bridge_adopt_by_iid(const GUID *iid, void **object);

// The game called `target`, an address that is no guest function. Answers whether it was one of DXMT's.
static void T_IDXGISwapChain_Present(CPU *c, uint64_t target);
/* === AK_MIRAGE_DRS_GSR2_BRIDGE (AC Mirage drs_gpu_span + 4-Hook GSR2 + ZeroFG) === */
#include <sys/mman.h>
#include <fcntl.h>
typedef struct {
    uint32_t magic; int32_t drs_mode; int32_t gsr2_on; int32_t zerofg_on;
    float drs_ratio; float jitter_x; float jitter_y; float gpu_ms;
    uint32_t frame_no; uint32_t has_depth; uint32_t has_vel; uint32_t scene_w; uint32_t scene_h;
} AkMirageDrsShm;
static AkMirageDrsShm *g_ak_drs_shm = NULL;
static volatile int g_ak_drs_mode = 0, g_ak_gsr2_on = 0, g_ak_zfg_on = 0;
static float g_ak_drs_ratio = 1.0f, g_ak_drs_ema_ms = 16.6f;
static int g_ak_drs_step = 0;
static uint32_t g_ak_drs_cooldown = 0, g_ak_drs_frame = 0;
static volatile uint32_t g_ak_vel_seen = 0;
static const float k_drs_steps[5] = { 1.00f, 0.90f, 0.80f, 0.70f, 0.60f };
static const float k_halton_x[8] = { 0.5000f, 0.2500f, 0.7500f, 0.1250f, 0.6250f, 0.3750f, 0.8750f, 0.0625f };
static const float k_halton_y[8] = { 0.3333f, 0.6667f, 0.1111f, 0.4444f, 0.7778f, 0.2222f, 0.5556f, 0.8889f };
static void ak_drs_init_shm(void) {
    if (g_ak_drs_shm) return;
    int fd = open("/sdcard/Download/ak_drs_live.shm", O_RDWR | O_CREAT, 0666);
    if (fd < 0) return;
    if (ftruncate(fd, (off_t)sizeof(AkMirageDrsShm)) == 0) {
        void *m = mmap(NULL, sizeof(AkMirageDrsShm), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
        if (m && m != MAP_FAILED) { g_ak_drs_shm = (AkMirageDrsShm *)m; g_ak_drs_shm->magic = 0x44525332u; g_ak_drs_shm->drs_ratio = 1.0f; }
    }
    close(fd);
}
static void ak_drs_poll_cfg(void) {
    FILE *f = fopen("/sdcard/Download/ak_sgsr2_cfg.txt", "r");
    if (!f) return;
    char ln[64];
    while (fgets(ln, sizeof(ln), f)) {
        int val = 0;
        if (sscanf(ln, "drs=%d", &val) == 1) g_ak_drs_mode = val;
        else if (sscanf(ln, "gsr2=%d", &val) == 1) g_ak_gsr2_on = val;
        else if (sscanf(ln, "zerofg=%d", &val) == 1) g_ak_zfg_on = val;
    }
    fclose(f);
}
static void ak_drs_tick_present(double frame_ms, int has_depth) {
    ak_drs_init_shm();
    g_ak_drs_frame++;
    if ((g_ak_drs_frame & 15u) == 1u) ak_drs_poll_cfg();
    if (frame_ms > 1.0 && frame_ms < 250.0) g_ak_drs_ema_ms = g_ak_drs_ema_ms * 0.85f + (float)frame_ms * 0.15f;
    int mode = g_ak_drs_mode;
    if (mode == 0) { g_ak_drs_step = 0; g_ak_drs_ratio = 1.0f; }
    else if (mode == 1) {
        if (g_ak_drs_cooldown > 0) g_ak_drs_cooldown--;
        else if (g_ak_drs_ema_ms > 35.0f && g_ak_drs_step < 4) { g_ak_drs_step++; g_ak_drs_cooldown = 45; }
        else if (g_ak_drs_ema_ms < 26.5f && g_ak_drs_step > 0) { g_ak_drs_step--; g_ak_drs_cooldown = 60; }
        g_ak_drs_ratio = *(k_drs_steps + g_ak_drs_step);
    } else if (mode >= 50 && mode <= 100) g_ak_drs_ratio = (float)mode * 0.01f;
    if (g_ak_drs_shm) {
        uint32_t ph = g_ak_drs_frame & 7u;
        g_ak_drs_shm->drs_mode = mode; g_ak_drs_shm->gsr2_on = g_ak_gsr2_on; g_ak_drs_shm->zerofg_on = g_ak_zfg_on;
        g_ak_drs_shm->drs_ratio = g_ak_drs_ratio;
        g_ak_drs_shm->jitter_x = (*(k_halton_x + ph) - 0.5f) * (g_ak_gsr2_on ? 1.0f : 0.0f);
        g_ak_drs_shm->jitter_y = (*(k_halton_y + ph) - 0.5f) * (g_ak_gsr2_on ? 1.0f : 0.0f);
        g_ak_drs_shm->gpu_ms = g_ak_drs_ema_ms; g_ak_drs_shm->frame_no = g_ak_drs_frame;
        g_ak_drs_shm->has_depth = has_depth ? 1u : 0u; g_ak_drs_shm->has_vel = g_ak_vel_seen;
    }
}





#include <sched.h>
#include <unistd.h>
static void T_ID3D11DeviceContext_ClearState(CPU *c, uint64_t target);
static void T_ID3D11DeviceContext_FinishCommandList(CPU *c, uint64_t target);
static void T_ID3D11DeviceContext_DrawIndexedInstanced(CPU *c, uint64_t target);
static void T_ID3D11DeviceContext_GetData(CPU *c, uint64_t target);
static void T_ID3D11DeviceContext_Map(CPU *c, uint64_t target);
#include <sys/syscall.h>
#include <dlfcn.h>
#include <time.h>
typedef void *(*pfn_adpf_get_mgr)(void);
typedef void *(*pfn_adpf_create)(void *, const int32_t *, size_t, int64_t);
typedef int   (*pfn_adpf_report)(void *, int64_t);
static void *ak_adpf_sess = NULL;
static pfn_adpf_report ak_adpf_report_fn = NULL;
static int ak_adpf_inited = 0;
static int64_t ak_adpf_prev_ns = 0;
static void ak_adpf_tick(void) {
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
    int64_t now = (int64_t)ts.tv_sec * 1000000000LL + ts.tv_nsec;
    if (!ak_adpf_inited) {
        ak_adpf_inited = 1;
        void *lib = dlopen("libandroid.so", RTLD_NOW);
        if (lib) {
            pfn_adpf_get_mgr get_mgr = (pfn_adpf_get_mgr)dlsym(lib, "APerformanceHint_getManager");
            pfn_adpf_create create_s = (pfn_adpf_create)dlsym(lib, "APerformanceHint_createSession");
            ak_adpf_report_fn = (pfn_adpf_report)dlsym(lib, "APerformanceHint_reportActualWorkDuration");
            if (get_mgr && create_s && ak_adpf_report_fn) {
                void *mgr = get_mgr();
                if (mgr) {
                    extern volatile int32_t g_ak_main_tid, g_ak_render_tid, g_ak_dxvk_cs_tid;
                int32_t tids[4]; size_t ntid = 0;
                tids[ntid++] = (int32_t)syscall(SYS_gettid);
                if (g_ak_main_tid > 0 && g_ak_main_tid != tids[0]) tids[ntid++] = g_ak_main_tid;
                if (g_ak_render_tid > 0 && g_ak_render_tid != tids[0]) tids[ntid++] = g_ak_render_tid;
                if (g_ak_dxvk_cs_tid > 0) tids[ntid++] = g_ak_dxvk_cs_tid;
                    ak_adpf_sess = create_s(mgr, tids, ntid, 16666667LL);
                }
            }
        }
    }
    if (ak_adpf_sess && ak_adpf_report_fn && ak_adpf_prev_ns > 0) {
        int64_t dt = now - ak_adpf_prev_ns;
        if (dt > 0 && dt < 500000000LL) ak_adpf_report_fn(ak_adpf_sess, dt);
    }
    ak_adpf_prev_ns = now;
}
static inline uint64_t ak_rd_cnt(void) {
#ifdef __aarch64__
    uint64_t v; __asm__ volatile("mrs %0, cntvct_el0" : "=r"(v)); return v;
#else
    return 0;
#endif
}
static inline uint64_t ak_rd_frq(void) {
#ifdef __aarch64__
    uint64_t f; __asm__ volatile("mrs %0, cntfrq_el0" : "=r"(f)); return f ? f : 19200000ull;
#else
    return 1000000000ull;
#endif
}
static uint64_t ak_prof_present_t, ak_prof_map_t, ak_prof_gd_t, ak_prof_d3d_t, ak_prof_last_t;
static uint32_t ak_prof_frames, ak_prof_calls, ak_prof_draws, ak_prof_maps, ak_prof_gds, ak_prof_si;
static void T_ID3D11DeviceContext_IASetInputLayout(CPU *c, uint64_t target);
static void T_ID3D11DeviceContext_IASetPrimitiveTopology(CPU *c, uint64_t target);
static void T_ID3D11DeviceContext_RSSetState(CPU *c, uint64_t target);
static void T_ID3D11DeviceContext_OMSetDepthStencilState(CPU *c, uint64_t target);
static void T_ID3D11DeviceContext_OMSetBlendState(CPU *c, uint64_t target);
static void T_ID3D11DeviceContext_VSSetConstantBuffers(CPU *c, uint64_t target);
static void T_ID3D11DeviceContext_PSSetConstantBuffers(CPU *c, uint64_t target);
static void T_ID3D11DeviceContext_VSSetSamplers(CPU *c, uint64_t target);
static void T_ID3D11DeviceContext_PSSetSamplers(CPU *c, uint64_t target);
static void T_ID3D11DeviceContext_IASetIndexBuffer(CPU *c, uint64_t target);

typedef struct {
    void *ctx;
    void *vs;
    void *ps;
    uint8_t vs_valid, ps_valid, vp_valid, rt_valid, il_valid, topo_valid, rs_valid, dss_valid, blend_valid, blend_has_f, ib_valid;
    void *il, *rs, *dss, *blend, *ib;
    uint32_t topo, dss_ref, blend_mask, ib_fmt, ib_off;
    uint16_t vscb_mask, pscb_mask, vssmp_mask, pssmp_mask;
    void *vscb[14];
    void *pscb[14];
    void *vssmp[16];
    enum { AK_SRV32 = 32, AK_SRV16 = 16, AK_VB8 = 8 };
    uint32_t pssrv_mask;
    uint16_t vssrv_mask;
    uint8_t  vb_mask;
    void *pssrv[AK_SRV32];
    void *vssrv[AK_SRV16];
    void *vb[AK_VB8];
    uint32_t vb_str[AK_VB8];
    uint32_t vb_off[AK_VB8];
    void *pssmp[16];
    float blend_f[4];
    float vp[6];
    uint32_t rt_n;
    void *rtv[8];
    void *dsv;
    uint32_t epoch;
} AkCtxCache;
extern int ak_engine_live_tier(void);
extern int ak_engine_shadows_tier(void);
extern int ak_engine_rain_enabled(void);
extern volatile uint32_t g_ak_boot_presented;
extern void ak_engine_poll_cfg(void);
static uint64_t g_ak_rain_shaders[256];
static uint32_t g_ak_rain_shader_cnt = 0;
typedef struct { uint64_t ctx; uint8_t rain_ps, rain_vs; } AkRainCtx;
static AkRainCtx g_ak_rain_ctx[32];
static int ak_mem_has(const uint8_t *h, size_t hlen, const char *n, size_t nlen) {
    if (hlen < nlen) return 0;
    for (size_t i = 0; i <= hlen - nlen; i++) {
        if (*(h + i) == (uint8_t)(*n) && memcmp(h + i, n, nlen) == 0) return 1;
    }
    return 0;
}
static void ak_register_shader_if_rain(uint64_t sh, const uint8_t *bc, size_t len) {
    if (!sh || !bc || len < 32) return;
    if (ak_mem_has(bc, len, "RainDropTexture", 15) ||
        ak_mem_has(bc, len, "RainStreakTexture", 17) ||
        ak_mem_has(bc, len, "RainSplashTexture", 17) ||
        ak_mem_has(bc, len, "RainSprayBuffer", 15) ||
        ak_mem_has(bc, len, "RainSpatter", 11)) {
        uint32_t idx = __atomic_fetch_add(&g_ak_rain_shader_cnt, 1u, __ATOMIC_RELAXED) & 255u;
        __atomic_store_n(g_ak_rain_shaders + idx, sh, __ATOMIC_RELAXED);
    }
}
static inline int ak_is_rain_sh(uint64_t sh) {
    if (!sh) return 0;
    uint32_t n = __atomic_load_n(&g_ak_rain_shader_cnt, __ATOMIC_RELAXED);
    if (n > 256u) n = 256u;
    for (uint32_t i = 0; i < n; i++) {
        if (__atomic_load_n(g_ak_rain_shaders + i, __ATOMIC_RELAXED) == sh) return 1;
    }
    return 0;
}
static inline AkRainCtx *ak_get_rain_ctx(uint64_t ctx) {
    uint32_t h = (uint32_t)((ctx >> 4) * 2654435761u) & 31u;
    for (uint32_t i = 0; i < 32u; i++) {
        AkRainCtx *s = g_ak_rain_ctx + ((h + i) & 31u);
        uint64_t cur = __atomic_load_n(&s->ctx, __ATOMIC_RELAXED);
        if (cur == ctx) return s;
        if (cur == 0 && __atomic_compare_exchange_n(&s->ctx, &cur, ctx, 0, __ATOMIC_RELAXED, __ATOMIC_RELAXED)) return s;
    }
    return g_ak_rain_ctx + h;
}
static volatile uint32_t g_ak_cache_epoch = 1;
static uint32_t g_ak_frame_draws = 0;
static int g_ak_in_shadow_pass = 0, g_ak_seen_color_pass = 0;
static void *g_ak_v17_main_dsv = NULL;
static float g_ak_vp_w = 0.0f, g_ak_vp_h = 0.0f;

static AkCtxCache g_ak_ctx_fallback[4];
static __thread uint32_t g_ak_query_spins = 0;
static __thread void *g_ak_last_query = NULL;

static inline AkCtxCache *ak_get_bank(CPU *c) {
    if (__builtin_expect(c && c->gsbase != 0, 1)) {
        AkCtxCache **pp = (AkCtxCache **)(uintptr_t)(c->gsbase + 0x1908);
        AkCtxCache *b = *pp;
        if (__builtin_expect(!b, 0)) { b = (AkCtxCache *)calloc(4, sizeof(AkCtxCache)); *pp = b; }
        if (b) { AkCtxCache *_rb = (b); uint32_t _gep = __atomic_load_n(&g_ak_cache_epoch, __ATOMIC_ACQUIRE); if (__builtin_expect(_rb->epoch != _gep, 0)) { memset(_rb, 0, 4 * sizeof(AkCtxCache)); _rb->epoch = _gep; } return _rb; }
    }
    return g_ak_ctx_fallback;
}

static inline AkCtxCache *ak_get_cache_c(CPU *c, void *ctx) {
    AkCtxCache *bank = ak_get_bank(c);
    for (int i = 0; i < 4; i++) {
        if (bank[i].ctx == ctx) return &bank[i];
    }
    for (int i = 0; i < 4; i++) {
        if (!bank[i].ctx) {
            memset(&bank[i], 0, sizeof(AkCtxCache));
            bank[i].ctx = ctx;
            return &bank[i];
        }
    }
    memset(&bank[0], 0, sizeof(AkCtxCache));
    bank[0].ctx = ctx;
    return &bank[0];
}

static inline void ak_inval_cache_c(CPU *c, void *ctx) {
    AkCtxCache *bank = ak_get_bank(c);
    for (int i = 0; i < 4; i++) {
        if (!ctx || bank[i].ctx == ctx) {
            void *saved = bank[i].ctx;
            memset(&bank[i], 0, sizeof(AkCtxCache));
            bank[i].ctx = saved;
        }
    }
}

static void T_ID3D11DeviceContext_DrawIndexed(CPU *c, uint64_t target);
static void T_ID3D11DeviceContext_Draw(CPU *c, uint64_t target);
static void T_ID3D11Device_CreateVertexShader(CPU *c, uint64_t target);
static void T_ID3D11Device_CreatePixelShader(CPU *c, uint64_t target);
static void T_ID3D11DeviceContext_OMSetRenderTargets(CPU *c, uint64_t target);
static void T_ID3D11DeviceContext_RSSetViewports(CPU *c, uint64_t target);
static void T_ID3D11DeviceContext_ExecuteCommandList(CPU *c, uint64_t target);
static void T_ID3D11DeviceContext_VSSetShader(CPU *c, uint64_t target);
static void T_ID3D11DeviceContext_PSSetShader(CPU *c, uint64_t target);
static volatile uint32_t g_d3d_diag_logged = 0;
static volatile uint32_t g_vs_ok = 0, g_vs_fail = 0, g_ps_ok = 0, g_ps_fail = 0, g_exec_cl = 0;
static volatile uint32_t g_frame_draws = 0;

static inline KnownFunction *ak_find_known_fast(CPU *c, uint64_t target) {
    if (__builtin_expect(c && c->gsbase != 0, 1)) {
        KnownFunction ***ppp = (KnownFunction ***)(uintptr_t)(c->gsbase + 0x1930ull);
        KnownFunction **kc = *ppp;
        if (__builtin_expect(!kc, 0)) { kc = (KnownFunction **)calloc(64, sizeof(KnownFunction *)); *ppp = kc; }
        if (__builtin_expect(kc != NULL, 1)) {
            uint32_t slot = (uint32_t)((target >> 2) ^ (target >> 9)) & 63u;
            KnownFunction *hit = *(kc + slot);
            if (__builtin_expect(hit && hit->address == target, 1)) return hit;
            KnownFunction *f = find_known(target);
            if (f) *(kc + slot) = f;
            return f;
        }
    }
    return find_known(target);
}
static void T_ID3D11Device_CreateQuery(CPU *c, uint64_t target);
static void T_ID3D11DeviceContext_Begin(CPU *c, uint64_t target);
static void T_ID3D11DeviceContext_End(CPU *c, uint64_t target);
static void T_ID3D11DeviceContext_PSSetShaderResources(CPU *c, uint64_t target);
static void T_ID3D11DeviceContext_VSSetShaderResources(CPU *c, uint64_t target);
static void T_ID3D11DeviceContext_IASetVertexBuffers(CPU *c, uint64_t target);
static void T_ID3D11DeviceContext_Draw(CPU *c, uint64_t target);
static void T_ID3D11DeviceContext_DrawIndexed(CPU *c, uint64_t target);
static void T_ID3D11DeviceContext_DrawIndexedInstanced(CPU *c, uint64_t target);
extern volatile int32_t g_ak_main_tid, g_ak_render_tid, g_ak_dxvk_cs_tid;
enum { AK_OCC_CAP = 2048, AK_ADPF_N = 3 };
static void *g_ak_occ_qset[AK_OCC_CAP];
static uint8_t g_ak_in_occ_bracket = 0;
/* using earlier g_ak_v17_main_dsv */
static const volatile uint8_t *g_ak_v17_shm = NULL;
static int g_ak_v17_shm_tried = 0;
static inline const volatile uint8_t *ak_v17_get_shm(void) {
    if (__builtin_expect(!g_ak_v17_shm_tried, 0)) {
        int fd = open(getenv("ARKHAM_WARP_SHM") ? getenv("ARKHAM_WARP_SHM") : "/sdcard/Download/ak_warp.shm", O_RDONLY);
        if (fd >= 0) {
            void *m = mmap(NULL, 256, PROT_READ, MAP_SHARED, fd, 0);
            close(fd);
            if (m != MAP_FAILED) g_ak_v17_shm = (const volatile uint8_t *)m;
            g_ak_v17_shm_tried = 1;
        }
    }
    return g_ak_v17_shm;
}
static inline int32_t ak_v17_shm_i32(uint32_t off, int32_t def_v) {
    const volatile uint8_t *s = ak_v17_get_shm();
    return s ? *(const volatile int32_t *)(s + off) : def_v;
}
static inline void ak_occ_set_update(void *q, int is_occ) {
    if (!q) return;
    uint32_t h = (uint32_t)(((uintptr_t)q >> 4) ^ ((uintptr_t)q >> 13)) & (AK_OCC_CAP - 1u);
    for (uint32_t i = 0; i < 16u; ++i) {
        uint32_t idx = (h + i) & (AK_OCC_CAP - 1u);
        void *cur = *(g_ak_occ_qset + idx);
        if (cur == q) { if (!is_occ) *(g_ak_occ_qset + idx) = (void *)(uintptr_t)1u; return; }
        if (is_occ && (cur == NULL || cur == (void *)(uintptr_t)1u)) { *(g_ak_occ_qset + idx) = q; return; }
        if (!is_occ && cur == NULL) return;
    }
    if (is_occ) *(g_ak_occ_qset + h) = q;
}
static inline int ak_occ_has(void *q) {
    if (!q) return 0;
    uint32_t h = (uint32_t)(((uintptr_t)q >> 4) ^ ((uintptr_t)q >> 13)) & (AK_OCC_CAP - 1u);
    for (uint32_t i = 0; i < 16u; ++i) {
        void *cur = *(g_ak_occ_qset + ((h + i) & (AK_OCC_CAP - 1u)));
        if (cur == q) return 1;
        if (cur == NULL) return 0;
    }
    return 0;
}
typedef void (*pfn_vk_fp16_hint_t)(int);
static pfn_vk_fp16_hint_t g_fn_vk_fp16_hint = NULL;
static int g_fn_vk_fp16_resolved = 0;
static void ak_v17_classify_ps_fp16(const uint8_t *bc, size_t len) {
    if (__builtin_expect(!g_fn_vk_fp16_resolved, 0)) {
        g_fn_vk_fp16_resolved = 1;
        g_fn_vk_fp16_hint = (pfn_vk_fp16_hint_t)dlsym(RTLD_DEFAULT, "ak_vk_set_fp16_hint");
    }
    if (!g_fn_vk_fp16_hint) return;
    if ((ak_aw_flags() & 16u) == 0u || !bc || len < 64u || len > 32768u) { g_fn_vk_fp16_hint(0); return; }
    if (ak_mem_has(bc, len, "Specular", 8) || ak_mem_has(bc, len, "Reflection", 10) ||
        ak_mem_has(bc, len, "DeferredLight", 13) || ak_mem_has(bc, len, "Tonemap", 7) ||
        ak_mem_has(bc, len, "Histogram", 9) || ak_mem_has(bc, len, "Shadow", 6) ||
        ak_mem_has(bc, len, "Velocity", 8) || ak_mem_has(bc, len, "SSAO", 4)) {
        g_fn_vk_fp16_hint(0);
    } else { g_fn_vk_fp16_hint(1); }
}
static inline void ak_v17_clear_fp16_hint(void) { if (g_fn_vk_fp16_hint) g_fn_vk_fp16_hint(0); }
static void ak_v17_adpf_tick(void) {
    if ((ak_aw_flags() & 128u) == 0u) return;
    ak_adpf_tick();
    static uint32_t s_rebind = 0;
    if (ak_adpf_sess && (++s_rebind & 255u) == 64u) {
        typedef int (*pfn_set_threads_t)(void *, const int32_t *, size_t);
        static pfn_set_threads_t s_set_thr = NULL; static int s_lk = 0;
        if (!s_lk) { s_lk = 1; void *la = dlopen("libandroid.so", RTLD_NOW); if (la) s_set_thr = (pfn_set_threads_t)dlsym(la, "APerformanceHint_setThreads"); }
        if (s_set_thr) {
            int32_t tids[AK_ADPF_N]; size_t n = 0;
            int32_t rt = __atomic_load_n(&g_ak_render_tid, __ATOMIC_RELAXED);
            int32_t mt = __atomic_load_n(&g_ak_main_tid, __ATOMIC_RELAXED);
            int32_t ct = __atomic_load_n(&g_ak_dxvk_cs_tid, __ATOMIC_RELAXED);
            if (rt > 0) *(tids + n++) = rt;
            if (mt > 0 && mt != rt) *(tids + n++) = mt;
            if (ct > 0 && ct != rt && ct != mt) *(tids + n++) = ct;
            if (n > 0) s_set_thr(ak_adpf_sess, tids, n);
        }
    }
}
#define AK_RET1() do { c->rsp += 8; return 1; } while (0)
#define AK_CLR_EXT_CACHE(cc_ptr) do { if (cc_ptr) { (cc_ptr)->pssrv_mask = 0; (cc_ptr)->vssrv_mask = 0; (cc_ptr)->vb_mask = 0; } } while (0)
static int call_known_function(CPU *c, uint64_t target) {
    KnownFunction *function = ak_find_known_fast(c, target);
    if (!function)
        return 0;
    uint64_t _t0_p = (__builtin_expect(function->shim == T_IDXGISwapChain_Present, 0)) ? ak_rd_cnt() : 0ull;
    if (__builtin_expect(c && c->gsbase != 0, 1)) {
        uint32_t *lc = (uint32_t *)(uintptr_t)(c->gsbase + 0x1928ull);
        if (__builtin_expect((++(*lc) & 255u) == 0u, 0)) __atomic_fetch_add(&ak_prof_calls, 256, __ATOMIC_RELAXED);
    }
    if (function->shim == T_ID3D11DeviceContext_OMSetRenderTargets) {
        AkCtxCache *_omc = ak_get_cache_c(c, (void *)(uintptr_t)c->rcx); AK_CLR_EXT_CACHE(_omc);
        uint32_t _nrt = (uint32_t)c->rdx;
        uint64_t _rt0 = (_nrt > 0u && c->r8) ? rd64(c->r8) : 0ull;
        void *_dsv = (void *)(uintptr_t)c->r9;
        if (_nrt >= 2u && _rt0 != 0ull && _dsv != NULL) { g_ak_seen_color_pass = 1; g_ak_v17_main_dsv = _dsv; }
        g_ak_in_shadow_pass = (g_ak_seen_color_pass && _nrt == 0u && _dsv != NULL && _dsv != g_ak_v17_main_dsv) ? 1 : 0;
        function->shim(c, target);
        AK_RET1();
    }
    if (function->shim == T_ID3D11DeviceContext_PSSetShader) {
        AkRainCtx *_rc = ak_get_rain_ctx(c->rcx);
        _rc->rain_ps = (uint8_t)ak_is_rain_sh(c->rdx);
    } else if (function->shim == T_ID3D11DeviceContext_VSSetShader) {
        AkRainCtx *_rc = ak_get_rain_ctx(c->rcx);
        _rc->rain_vs = (uint8_t)ak_is_rain_sh(c->rdx);
    } else if (function->shim == T_ID3D11Device_CreatePixelShader || function->shim == T_ID3D11Device_CreateVertexShader) {
        uint64_t _bc = c->rdx, _blen = c->r8, _pp = rd64(c->rsp + 0x28ull);
        ak_v17_classify_ps_fp16((const uint8_t *)(uintptr_t)c->rdx, (size_t)c->r8); function->shim(c, target); ak_v17_clear_fp16_hint();
        if ((uint32_t)c->rax == 0u && _bc && _blen > 32u && _pp) {
            ak_register_shader_if_rain(rd64(_pp), (const uint8_t *)(uintptr_t)_bc, (size_t)_blen);
        }
        { c->rsp += 8; return 1; }
    }
    if (function->shim == T_ID3D11DeviceContext_DrawIndexed || function->shim == T_ID3D11DeviceContext_Draw || function->shim == T_ID3D11DeviceContext_DrawIndexedInstanced) {
        if (__builtin_expect(g_ak_in_occ_bracket, 0)) AK_RET1();
        __atomic_fetch_add(&ak_prof_draws, 1, __ATOMIC_RELAXED);
        ++g_ak_frame_draws;
        function->shim(c, target);
    } else if (function->shim == T_ID3D11DeviceContext_Map) {
        __atomic_fetch_add(&ak_prof_maps, 1, __ATOMIC_RELAXED);
        function->shim(c, target);
    } else if (function->shim == T_IDXGISwapChain_Present) {
        { static uint32_t _ak_pf = 0; if (++_ak_pf > 10u) g_ak_boot_presented = 1u; }
        ak_prof_si = (uint32_t)c->rdx;
        function->shim(c, target);
        uint64_t _now = ak_rd_cnt();
        g_ak_frame_draws = 0; g_ak_in_shadow_pass = 0; g_ak_seen_color_pass = 0; __atomic_store_n(&g_ak_render_tid, (int32_t)syscall(__NR_gettid), __ATOMIC_RELAXED); g_ak_in_occ_bracket = 0; ak_v17_adpf_tick(); { static uint32_t _ep = 0; if ((++_ep & 15u) == 1u) ak_engine_poll_cfg(); }
        __atomic_fetch_add(&ak_prof_present_t, _now - _t0_p, __ATOMIC_RELAXED);
        { AkCtxCache *_icc = ak_get_cache_c(c, NULL); AK_CLR_EXT_CACHE(_icc); } ak_inval_cache_c(c, NULL);
        { static uint64_t _ak_drs_prev_t = 0; uint64_t _dt = (_ak_drs_prev_t && _now > _ak_drs_prev_t) ? (_now - _ak_drs_prev_t) : 0; _ak_drs_prev_t = _now; ak_drs_tick_present((double)_dt * 1000.0 / (double)ak_rd_frq(), g_ak_v17_main_dsv != NULL); } __atomic_fetch_add(&g_arkham_present_frames, 1, __ATOMIC_RELAXED);
        if (++ak_prof_frames >= 60) {
            if (ak_prof_last_t) {
                double to_ms = 1000.0 / (double)ak_rd_frq();
                double tot_ms = (double)(_now - ak_prof_last_t) * to_ms / 60.0;
                double p_ms = (double)__atomic_exchange_n(&ak_prof_present_t, 0, __ATOMIC_RELAXED) * to_ms / 60.0;
                double m_ms = (double)__atomic_exchange_n(&ak_prof_map_t, 0, __ATOMIC_RELAXED) * to_ms / 60.0;
                double g_ms = (double)__atomic_exchange_n(&ak_prof_gd_t, 0, __ATOMIC_RELAXED) * to_ms / 60.0;
                double d_ms = (double)__atomic_exchange_n(&ak_prof_d3d_t, 0, __ATOMIC_RELAXED) * to_ms / 60.0;
                double o_ms = d_ms - m_ms - g_ms; if (o_ms < 0) o_ms = 0;
                double cpu_ms = tot_ms - p_ms - d_ms; if (cpu_ms < 0) cpu_ms = 0;
                uint32_t cl = __atomic_exchange_n(&ak_prof_calls, 0, __ATOMIC_RELAXED) / 60;
                uint32_t dr = __atomic_exchange_n(&ak_prof_draws, 0, __ATOMIC_RELAXED) / 60;
                uint32_t mp = __atomic_exchange_n(&ak_prof_maps, 0, __ATOMIC_RELAXED) / 60;
                uint32_t gd = __atomic_exchange_n(&ak_prof_gds, 0, __ATOMIC_RELAXED) / 60;
                FILE *pf = fopen("/sdcard/Download/ak_prof.txt", "a");
                if (pf) {
                    fprintf(pf, "[PROF] fps=%.1f frame=%.1fms | present=%.1fms(si=%u) map=%.1fms(%u) getdata=%.1fms(%u) d3d_other=%.1fms | cpu_game=%.1fms | calls=%u draws=%u\n",
                        tot_ms > 0.1 ? 1000.0 / tot_ms : 0.0, tot_ms, p_ms, ak_prof_si, m_ms, mp, g_ms, gd, o_ms, cpu_ms, cl, dr);
                    fclose(pf);
                }
            } else {
                __atomic_exchange_n(&ak_prof_present_t, 0, __ATOMIC_RELAXED);
                __atomic_exchange_n(&ak_prof_map_t, 0, __ATOMIC_RELAXED);
                __atomic_exchange_n(&ak_prof_gd_t, 0, __ATOMIC_RELAXED);
                __atomic_exchange_n(&ak_prof_d3d_t, 0, __ATOMIC_RELAXED);
                __atomic_exchange_n(&ak_prof_calls, 0, __ATOMIC_RELAXED);
                __atomic_exchange_n(&ak_prof_draws, 0, __ATOMIC_RELAXED);
                __atomic_exchange_n(&ak_prof_maps, 0, __ATOMIC_RELAXED);
                __atomic_exchange_n(&ak_prof_gds, 0, __ATOMIC_RELAXED);
            }
            ak_prof_last_t = _now;
            { AkCtxCache *_icc = ak_get_cache_c(c, NULL); AK_CLR_EXT_CACHE(_icc); } ak_inval_cache_c(c, NULL); ak_prof_frames = 0;
        }
        { c->rsp += 8; return 1; }
    } else if (function->shim == T_ID3D11DeviceContext_VSSetShader) {
        void *ctx = (void *)(uintptr_t)c->rcx, *vs = (void *)(uintptr_t)c->rdx;
        if ((uint32_t)c->r9 == 0) {
            AkCtxCache *cc = ak_get_cache_c(c, ctx);
            if (cc->vs_valid && cc->vs == vs) { c->rsp += 8; return 1; }
            cc->vs = vs; cc->vs_valid = 1;
        }
        function->shim(c, target);
    } else if (function->shim == T_ID3D11DeviceContext_PSSetShader) {
        void *ctx = (void *)(uintptr_t)c->rcx, *ps = (void *)(uintptr_t)c->rdx;
        if ((uint32_t)c->r9 == 0) {
            AkCtxCache *cc = ak_get_cache_c(c, ctx);
            if (cc->ps_valid && cc->ps == ps) { c->rsp += 8; return 1; }
            cc->ps = ps; cc->ps_valid = 1;
        }
        function->shim(c, target);
    } else if (function->shim == T_ID3D11DeviceContext_RSSetViewports) {
        void *ctx = (void *)(uintptr_t)c->rcx;
        uint32_t n = (uint32_t)c->rdx;
        const float *vp = (const float *)(uintptr_t)c->r8;
        AkCtxCache *cc = ak_get_cache_c(c, ctx);
        if (n == 1 && vp) {
            if (cc->vp_valid && memcmp(cc->vp, vp, 24) == 0) { c->rsp += 8; return 1; }
            memcpy(cc->vp, vp, 24); cc->vp_valid = 1;
        } else {
            cc->vp_valid = 0;
        }
        function->shim(c, target);
    } else if (function->shim == T_ID3D11DeviceContext_IASetInputLayout) {
        AkCtxCache *cc = ak_get_cache_c(c, (void *)(uintptr_t)c->rcx);
        void *il = (void *)(uintptr_t)c->rdx;
        if (cc->il_valid && cc->il == il) { c->rsp += 8; return 1; }
        cc->il = il; cc->il_valid = 1;
        function->shim(c, target);
    } else if (function->shim == T_ID3D11DeviceContext_IASetPrimitiveTopology) {
        AkCtxCache *cc = ak_get_cache_c(c, (void *)(uintptr_t)c->rcx);
        uint32_t topo = (uint32_t)c->rdx;
        if (cc->topo_valid && cc->topo == topo) { c->rsp += 8; return 1; }
        cc->topo = topo; cc->topo_valid = 1;
        function->shim(c, target);
    } else if (function->shim == T_ID3D11DeviceContext_RSSetState) {
        AkCtxCache *cc = ak_get_cache_c(c, (void *)(uintptr_t)c->rcx);
        void *rs = (void *)(uintptr_t)c->rdx;
        if (cc->rs_valid && cc->rs == rs) { c->rsp += 8; return 1; }
        cc->rs = rs; cc->rs_valid = 1;
        function->shim(c, target);
    } else if (function->shim == T_ID3D11DeviceContext_OMSetDepthStencilState) {
        AkCtxCache *cc = ak_get_cache_c(c, (void *)(uintptr_t)c->rcx);
        void *dss = (void *)(uintptr_t)c->rdx;
        uint32_t ref = (uint32_t)c->r8;
        if (cc->dss_valid && cc->dss == dss && cc->dss_ref == ref) { c->rsp += 8; return 1; }
        cc->dss = dss; cc->dss_ref = ref; cc->dss_valid = 1;
        function->shim(c, target);
    } else if (function->shim == T_ID3D11DeviceContext_OMSetBlendState) {
        AkCtxCache *cc = ak_get_cache_c(c, (void *)(uintptr_t)c->rcx);
        void *bl = (void *)(uintptr_t)c->rdx;
        const float *bf = (const float *)(uintptr_t)c->r8;
        uint32_t mask = (uint32_t)c->r9;
        uint8_t has_f = bf ? 1 : 0;
        if (cc->blend_valid && cc->blend == bl && cc->blend_mask == mask && cc->blend_has_f == has_f &&
            (!has_f || memcmp(cc->blend_f, bf, 16) == 0)) { c->rsp += 8; return 1; }
        cc->blend = bl; cc->blend_mask = mask; cc->blend_has_f = has_f;
        if (has_f) memcpy(cc->blend_f, bf, 16);
        cc->blend_valid = 1;
        function->shim(c, target);
    } else if (function->shim == T_ID3D11DeviceContext_VSSetConstantBuffers) {
        AkCtxCache *cc = ak_get_cache_c(c, (void *)(uintptr_t)c->rcx);
        uint32_t slot = (uint32_t)c->rdx, n = (uint32_t)c->r8;
        void **bufs = (void **)(uintptr_t)c->r9;
        if (bufs && slot + n <= 14 && n > 0) {
            uint16_t m = (uint16_t)(((1u << n) - 1u) << slot);
            if ((cc->vscb_mask & m) == m && memcmp(&cc->vscb[slot], bufs, n * sizeof(void *)) == 0) { c->rsp += 8; return 1; }
            memcpy(&cc->vscb[slot], bufs, n * sizeof(void *));
            cc->vscb_mask |= m;
        } else { cc->vscb_mask = 0; }
        function->shim(c, target);
    } else if (function->shim == T_ID3D11DeviceContext_PSSetConstantBuffers) {
        AkCtxCache *cc = ak_get_cache_c(c, (void *)(uintptr_t)c->rcx);
        uint32_t slot = (uint32_t)c->rdx, n = (uint32_t)c->r8;
        void **bufs = (void **)(uintptr_t)c->r9;
        if (bufs && slot + n <= 14 && n > 0) {
            uint16_t m = (uint16_t)(((1u << n) - 1u) << slot);
            if ((cc->pscb_mask & m) == m && memcmp(&cc->pscb[slot], bufs, n * sizeof(void *)) == 0) { c->rsp += 8; return 1; }
            memcpy(&cc->pscb[slot], bufs, n * sizeof(void *));
            cc->pscb_mask |= m;
        } else { cc->pscb_mask = 0; }
        function->shim(c, target);
    } else if (function->shim == T_ID3D11DeviceContext_PSSetSamplers) {
        AkCtxCache *cc = ak_get_cache_c(c, (void *)(uintptr_t)c->rcx);
        uint32_t slot = (uint32_t)c->rdx, n = (uint32_t)c->r8;
        void **smps = (void **)(uintptr_t)c->r9;
        if (smps && slot + n <= 16 && n > 0) {
            uint16_t m = (uint16_t)(((1u << n) - 1u) << slot);
            if ((cc->pssmp_mask & m) == m && memcmp(&cc->pssmp[slot], smps, n * sizeof(void *)) == 0) { c->rsp += 8; return 1; }
            memcpy(&cc->pssmp[slot], smps, n * sizeof(void *));
            cc->pssmp_mask |= m;
        } else { cc->pssmp_mask = 0; }
        function->shim(c, target);
    } else if (function->shim == T_ID3D11DeviceContext_VSSetSamplers) {
        AkCtxCache *cc = ak_get_cache_c(c, (void *)(uintptr_t)c->rcx);
        uint32_t slot = (uint32_t)c->rdx, n = (uint32_t)c->r8;
        void **smps = (void **)(uintptr_t)c->r9;
        if (smps && slot + n <= 16 && n > 0) {
            uint16_t m = (uint16_t)(((1u << n) - 1u) << slot);
            if ((cc->vssmp_mask & m) == m && memcmp(&cc->vssmp[slot], smps, n * sizeof(void *)) == 0) { c->rsp += 8; return 1; }
            memcpy(&cc->vssmp[slot], smps, n * sizeof(void *));
            cc->vssmp_mask |= m;
        } else { cc->vssmp_mask = 0; }
        function->shim(c, target);
    } else if (function->shim == T_ID3D11DeviceContext_IASetIndexBuffer) {
        AkCtxCache *cc = ak_get_cache_c(c, (void *)(uintptr_t)c->rcx);
        void *ib = (void *)(uintptr_t)c->rdx;
        uint32_t fmt = (uint32_t)c->r8, off = (uint32_t)c->r9;
        if (cc->ib_valid && cc->ib == ib && cc->ib_fmt == fmt && cc->ib_off == off) { c->rsp += 8; return 1; }
        cc->ib = ib; cc->ib_fmt = fmt; cc->ib_off = off; cc->ib_valid = 1;
        function->shim(c, target);
    } else if (function->shim == T_ID3D11DeviceContext_ClearState ||
               function->shim == T_ID3D11DeviceContext_FinishCommandList ||
               function->shim == T_ID3D11DeviceContext_ExecuteCommandList) {
        ak_inval_cache_c(c, (void *)(uintptr_t)c->rcx);
        function->shim(c, target);
    } else if (function->shim == T_ID3D11DeviceContext_GetData) {
        static void *s_last_q = NULL; static uint32_t s_q_spins = 0;
        void *qptr = (void *)(uintptr_t)c->rdx;
        void *pdata = (void *)(uintptr_t)c->r8;
        uint32_t dsize = (uint32_t)c->r9;
        uint32_t *pflags = (uint32_t *)(uintptr_t)(c->rsp + 0x28ull);
        int32_t occ_mode = ak_v17_shm_i32(208u, 2);
        if (ak_occ_has(qptr)) {
            if (occ_mode == 2) {
                if (pdata && dsize >= 8u) *(uint64_t *)pdata = 64ull;
                else if (pdata && dsize >= 4u) *(uint32_t *)pdata = 1u;
                c->rax = 0;
                AK_RET1();
            }
            __atomic_fetch_add(&ak_prof_gds, 1, __ATOMIC_RELAXED);
            if (occ_mode == 1 && pflags) *pflags |= 1u;
            function->shim(c, target);
            if ((uint32_t)c->rax == 1u) {
                if (occ_mode == 1) {
                    if (pdata && dsize >= 8u) *(uint64_t *)pdata = 64ull;
                    else if (pdata && dsize >= 4u) *(uint32_t *)pdata = 1u;
                    c->rax = 0;
                } else if (qptr == s_last_q && ++s_q_spins > 8u) {
                    if (pdata && dsize >= 8u) *(uint64_t *)pdata = 64ull;
                    else if (pdata && dsize >= 4u) *(uint32_t *)pdata = 1u;
                    c->rax = 0; s_q_spins = 0;
                } else { s_last_q = qptr; }
            } else { s_last_q = NULL; s_q_spins = 0; }
            AK_RET1();
        }
        __atomic_fetch_add(&ak_prof_gds, 1, __ATOMIC_RELAXED);
        function->shim(c, target);
    } else if (function->shim == T_ID3D11DeviceContext_PSSetShaderResources) {
        AkCtxCache *cc = ak_get_cache_c(c, (void *)(uintptr_t)c->rcx);
        uint32_t slot = (uint32_t)c->rdx, n = (uint32_t)c->r8;
        void **srvs = (void **)(uintptr_t)c->r9;
        if (srvs && n > 0u && slot + n <= 32u) {
            while (n > 0u && (cc->pssrv_mask & (1u << slot)) && *(cc->pssrv + slot) == *srvs) { ++slot; ++srvs; --n; }
            if (n == 0u) AK_RET1();
            while (n > 0u && (cc->pssrv_mask & (1u << (slot + n - 1u))) && *(cc->pssrv + slot + n - 1u) == *(srvs + n - 1u)) { --n; }
            for (uint32_t i = 0; i < n; ++i) { *(cc->pssrv + slot + i) = *(srvs + i); cc->pssrv_mask |= (1u << (slot + i)); }
            c->rdx = slot; c->r8 = n; c->r9 = (uint64_t)(uintptr_t)srvs;
        } else { cc->pssrv_mask = 0; }
        function->shim(c, target);
    } else if (function->shim == T_ID3D11DeviceContext_VSSetShaderResources) {
        AkCtxCache *cc = ak_get_cache_c(c, (void *)(uintptr_t)c->rcx);
        uint32_t slot = (uint32_t)c->rdx, n = (uint32_t)c->r8;
        void **srvs = (void **)(uintptr_t)c->r9;
        if (srvs && n > 0u && slot + n <= 16u) {
            while (n > 0u && (cc->vssrv_mask & (uint16_t)(1u << slot)) && *(cc->vssrv + slot) == *srvs) { ++slot; ++srvs; --n; }
            if (n == 0u) AK_RET1();
            while (n > 0u && (cc->vssrv_mask & (uint16_t)(1u << (slot + n - 1u))) && *(cc->vssrv + slot + n - 1u) == *(srvs + n - 1u)) { --n; }
            for (uint32_t i = 0; i < n; ++i) { *(cc->vssrv + slot + i) = *(srvs + i); cc->vssrv_mask |= (uint16_t)(1u << (slot + i)); }
            c->rdx = slot; c->r8 = n; c->r9 = (uint64_t)(uintptr_t)srvs;
        } else { cc->vssrv_mask = 0; }
        function->shim(c, target);
    } else if (function->shim == T_ID3D11DeviceContext_IASetVertexBuffers) {
        AkCtxCache *cc = ak_get_cache_c(c, (void *)(uintptr_t)c->rcx);
        uint32_t slot = (uint32_t)c->rdx, n = (uint32_t)c->r8;
        void **vbs = (void **)(uintptr_t)c->r9;
        const uint32_t *strs = (const uint32_t *)(uintptr_t)rd64(c->rsp + 0x28ull);
        const uint32_t *offs = (const uint32_t *)(uintptr_t)rd64(c->rsp + 0x30ull);
        if (vbs && strs && offs && n > 0u && slot + n <= 8u) {
            uint8_t m = (uint8_t)(((1u << n) - 1u) << slot);
            if ((cc->vb_mask & m) == m &&
                memcmp(cc->vb + slot, vbs, n * sizeof(void *)) == 0 &&
                memcmp(cc->vb_str + slot, strs, n * sizeof(uint32_t)) == 0 &&
                memcmp(cc->vb_off + slot, offs, n * sizeof(uint32_t)) == 0) AK_RET1();
            memcpy(cc->vb + slot, vbs, n * sizeof(void *));
            memcpy(cc->vb_str + slot, strs, n * sizeof(uint32_t));
            memcpy(cc->vb_off + slot, offs, n * sizeof(uint32_t));
            cc->vb_mask |= m;
        } else { cc->vb_mask = 0; }
        function->shim(c, target);
    } else if (function->shim == T_ID3D11Device_CreateQuery) {
        const uint32_t *qd = (const uint32_t *)(uintptr_t)c->rdx;
        void **ppq = (void **)(uintptr_t)c->r8;
        function->shim(c, target);
        if ((int32_t)c->rax >= 0 && qd && ppq && *ppq) {
            uint32_t qt = *qd;
            ak_occ_set_update(*ppq, (qt == 2u || qt == 4u) ? 1 : 0);
        }
    } else if (function->shim == T_ID3D11DeviceContext_Begin) {
        void *qptr = (void *)(uintptr_t)c->rdx;
        if (ak_v17_shm_i32(208u, 2) == 2 && ak_occ_has(qptr)) { g_ak_in_occ_bracket = 1; AK_RET1(); }
        function->shim(c, target);
    } else if (function->shim == T_ID3D11DeviceContext_End) {
        void *qptr = (void *)(uintptr_t)c->rdx;
        if (ak_occ_has(qptr)) {
            if (g_ak_in_occ_bracket) { g_ak_in_occ_bracket = 0; AK_RET1(); }
            if (ak_v17_shm_i32(208u, 2) == 2) AK_RET1();
        }
        function->shim(c, target);
    } else if (function->qx_kind == 1) {
        void *self = (void *)(uintptr_t)c->rcx;
        function->shim(c, target);
        if (c->rax == 1 && self && qx_on_release_one(self)) {
            __atomic_fetch_add(&g_ak_cache_epoch, 1u, __ATOMIC_RELEASE);
            { AkCtxCache *_icc = ak_get_cache_c(c, NULL); AK_CLR_EXT_CACHE(_icc); } ak_inval_cache_c(c, NULL);
            c->rax = 0;
        } else if (c->rax == 0) {
            __atomic_fetch_add(&g_ak_cache_epoch, 1u, __ATOMIC_RELEASE);
            { AkCtxCache *_icc = ak_get_cache_c(c, NULL); AK_CLR_EXT_CACHE(_icc); } ak_inval_cache_c(c, NULL);
        }
    } else if (function->qx_kind == 2) {
        const D3D11_BUFFER_DESC *bdesc = (const D3D11_BUFFER_DESC *)(uintptr_t)c->rdx;
        const void *init_data = (const void *)(uintptr_t)c->r8;
        void **pp_out = (void **)(uintptr_t)c->r9;
        int poolable = 0;
        void *reused = NULL;
        void *dev_self = (void *)(uintptr_t)c->rcx;
        if (__builtin_expect(!g_ts_dev && dev_self != NULL, 0)) ak_gpu_ts_init(dev_self);
        if (reused) {
            *pp_out = reused;
            c->rax = 0;
        } else {
            function->shim(c, target);
            if (poolable && (int32_t)c->rax >= 0 && *pp_out)
                qx_track_buf(*pp_out, bdesc);
        }
    } else if (function->qx_kind == 3) {
        const D3D11_TEXTURE2D_DESC *tdesc = (const D3D11_TEXTURE2D_DESC *)(uintptr_t)c->rdx;
        const void *init_data = (const void *)(uintptr_t)c->r8;
        void **pp_out = (void **)(uintptr_t)c->r9;
        int poolable = 0 && tdesc && !init_data && pp_out &&
            tdesc->Usage == D3D11_USAGE_DEFAULT && tdesc->Width <= 2048u && tdesc->Height <= 2048u &&
            (tdesc->BindFlags & (D3D11_BIND_RENDER_TARGET | D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_UNORDERED_ACCESS)) == 0;
        D3D11_TEXTURE2D_DESC norm;
        if (poolable) {
            norm = *tdesc;
            if (norm.Width == 0) norm.Width = 1;
            if (norm.Height == 0) norm.Height = 1;
            if (norm.SampleDesc.Count == 0) norm.SampleDesc.Count = 1;
            if (norm.SampleDesc.Count == 1 && norm.SampleDesc.Quality != 0) norm.SampleDesc.Quality = 0;
        }
        void *reused = poolable ? qx_pop_tex(&norm) : NULL;
        if (reused) {
            *pp_out = reused;
            c->rax = 0;
        } else {
            function->shim(c, target);
            if (poolable && (int32_t)c->rax >= 0 && *pp_out)
                qx_track_tex(*pp_out, &norm);
        }
    } else {
        function->shim(c, target);
    }
    c->rsp += 8;   // the return address the game's call pushed
    /* timer barrier stripped for Wave 5 speed */
    return 1;
}

#include "d3d11_thunks.h"

static void T_ID3D11Device_CreateTexture2D(CPU *c, uint64_t target) {
    const D3D11_TEXTURE2D_DESC *in_desc = ARGUMENT(const D3D11_TEXTURE2D_DESC *, 1);
    D3D11_TEXTURE2D_DESC desc;
    if (in_desc) {
        desc = *in_desc;
        if (desc.Width == 0) desc.Width = 1;
        if (desc.Height == 0) desc.Height = 1;
        if (desc.SampleDesc.Count == 0) desc.SampleDesc.Count = 1;
        if (desc.SampleDesc.Count == 1 && desc.SampleDesc.Quality != 0) {
            rt_log("[d3d11] CreateTexture2D fix: Count=1 Quality=%u -> 0 (fmt=%u %ux%u)",
                   desc.SampleDesc.Quality, desc.Format, desc.Width, desc.Height);
            desc.SampleDesc.Quality = 0;
        }
        if ((desc.BindFlags & 0x20u) && desc.Width >= 640u && (desc.Format == 34u || desc.Format == 35u || desc.Format == 37u)) g_ak_vel_seen = 1u;
        if (g_ak_drs_mode > 0 && g_ak_drs_ratio < 0.99f && desc.ArraySize == 1u && desc.MipLevels == 1u && desc.Usage == 0u && (desc.BindFlags & 0x60u) && desc.Width >= 960u && desc.Height >= 540u) {
            uint32_t nw = ((uint32_t)((float)desc.Width * g_ak_drs_ratio)) & ~15u;
            uint32_t nh = ((uint32_t)((float)desc.Height * g_ak_drs_ratio)) & ~15u;
            if (nw >= 512u && nh >= 288u) { desc.Width = nw; desc.Height = nh; if (g_ak_drs_shm) { g_ak_drs_shm->scene_w = nw; g_ak_drs_shm->scene_h = nh; } }
        }
        c->rdx = (uint64_t)(uintptr_t)&desc;
    }
    T_ID3D11Device_CreateTexture2D_raw(c, target);
    if ((int32_t)c->rax < 0 && in_desc) {
        rt_log("[d3d11] CreateTexture2D FAILED hr=0x%08x (%ux%u mips=%u arr=%u fmt=%u sc=%u sq=%u use=%u bind=0x%x misc=0x%x)",
               (unsigned)(uint32_t)c->rax, desc.Width, desc.Height, desc.MipLevels, desc.ArraySize,
               desc.Format, desc.SampleDesc.Count, desc.SampleDesc.Quality,
               desc.Usage, desc.BindFlags, desc.MiscFlags);
    }
}

static void bridge_adopt_by_iid(const GUID *iid, void **object) {
    if (!object || !*object)
        return;
    size_t interface_count = sizeof bridge_interfaces / sizeof bridge_interfaces[0];
    for (size_t k = 0; k < interface_count; k++)
        if (!memcmp(iid, &bridge_interfaces[k]->iid, sizeof *iid)) {
            adopt_object(*object, bridge_interfaces[k]);
            return;
        }
    rt_log("[d3d11] the game was given an interface the bridge has no shims for: "
           "{%08x-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x}\n",
           (unsigned)iid->Data1, iid->Data2, iid->Data3, iid->Data4[0], iid->Data4[1], iid->Data4[2], iid->Data4[3],
           iid->Data4[4], iid->Data4[5], iid->Data4[6], iid->Data4[7]);
}

// ---------------- descriptions with text ----------------
// DXGI_ADAPTER_DESC (and 1, 2, 3) and DXGI_OUTPUT_DESC (and 1) start with a name in WCHARs. The host's WCHAR is
// 32 bits and the guest's 16, so the host's structures are larger: DXMT fills one of its own and the guest's gets
// the name, and then what follows it as it is (both have it at a multiple of 8 bytes, so it is laid out the same).
//
// The name itself is stored in two ways. An output's is text in the host's WCHARs. An adapter's is the graphics
// device's name as UTF-16, which DXMT's native build writes into the start of its wider array as it is
// (dxgi_adapter.cpp): those bytes are already what the guest reads. (A name set with DXMT's dxgi.customDeviceDesc
// option is in host WCHARs instead, and would reach the game cut off after its first character.)
typedef enum { NAME_IN_HOST_WCHARS, NAME_IN_UTF16 } NameKind;

static void copy_description(void *guest, const void *host, size_t host_size, size_t characters, NameKind kind) {
    uint16_t *guest_name = guest;
    if (kind == NAME_IN_UTF16) {
        memcpy(guest_name, host, characters * sizeof *guest_name);
    } else {
        const wchar_t *host_name = host;
        for (size_t k = 0; k < characters; k++)
            guest_name[k] = (uint16_t)host_name[k];
    }
    if (sizeof(WCHAR) == 2) {
        memcpy(guest, host, host_size);
        return;
    }
    size_t host_name_size = characters * sizeof(wchar_t);
    memcpy(guest_name + characters, (const char *)host + host_name_size, host_size - host_name_size);
}

#define DESCRIPTION_SHIM(shim, type, characters, kind)                                                                 \
    static void shim(CPU *c, uint64_t target) {                                                                        \
        type description;                                                                                              \
        memset(&description, 0, sizeof description);                                                                   \
        void *guest = ARGUMENT(void *, 1);                                                                             \
        HRESULT result = ((HRESULT (*)(void *, type *))target)(ARGUMENT(void *, 0), guest ? &description : NULL);      \
    if (SUCCEEDED(result) && guest) { \
        rt_log("[dxgi] " #shim " hr=0x%x sizeof(WCHAR)=%zu sizeof(desc)=%zu\n", (unsigned)result, sizeof(WCHAR), sizeof(description)); \
            copy_description(guest, &description, sizeof description, characters, kind);                               \
    } \
        RETURN(result);                                                                                                \
    }

DESCRIPTION_SHIM(T_IDXGIAdapter_GetDesc, DXGI_ADAPTER_DESC, 128, NAME_IN_HOST_WCHARS)
DESCRIPTION_SHIM(T_IDXGIAdapter1_GetDesc1, DXGI_ADAPTER_DESC1, 128, NAME_IN_HOST_WCHARS)
DESCRIPTION_SHIM(T_IDXGIAdapter2_GetDesc2, DXGI_ADAPTER_DESC2, 128, NAME_IN_HOST_WCHARS)
DESCRIPTION_SHIM(T_IDXGIAdapter4_GetDesc3, DXGI_ADAPTER_DESC3, 128, NAME_IN_HOST_WCHARS)
DESCRIPTION_SHIM(T_IDXGIOutput_GetDesc, DXGI_OUTPUT_DESC, 32, NAME_IN_HOST_WCHARS)

extern void *rt_window_metal_layer(uint64_t hwnd);

static void T_IDXGIFactory_CreateSwapChain(CPU *c, uint64_t target) {
    rt_log("[dxgi] CreateSwapChain ENTER");
    DXGI_SWAP_CHAIN_DESC desc;
    const DXGI_SWAP_CHAIN_DESC *in_desc = ARGUMENT(const DXGI_SWAP_CHAIN_DESC *, 2);
    if (in_desc) {
        desc = *in_desc;
        void *sdl_win = rt_window_metal_layer((uint64_t)(uintptr_t)desc.OutputWindow);
        rt_log("[d3d11] CreateSwapChain hwnd=0x%llx -> sdl_win=%p (%ux%u)\n",
               (unsigned long long)(uintptr_t)desc.OutputWindow, sdl_win,
               desc.BufferDesc.Width, desc.BufferDesc.Height);
        if (sdl_win) desc.OutputWindow = (HWND)sdl_win;
    }
    IDXGISwapChain **out = ARGUMENT(IDXGISwapChain **, 3);
    HRESULT result = ((HRESULT (*)(void *, void *, const DXGI_SWAP_CHAIN_DESC *, IDXGISwapChain **))target)(
        ARGUMENT(void *, 0), ARGUMENT(void *, 1), in_desc ? &desc : NULL, out);
    if (SUCCEEDED(result))
        bridge_adopt((void **)out, 1, &I_IDXGISwapChain);
    RETURN(result);
}

static void T_IDXGIFactory2_CreateSwapChainForHwnd(CPU *c, uint64_t target) {
    uint64_t hwnd = (uint64_t)(uintptr_t)ARGUMENT(void *, 2);
    void *sdl_win = rt_window_metal_layer(hwnd);
    IDXGISwapChain1 **out = ARGUMENT(IDXGISwapChain1 **, 6);
    HRESULT result = ((HRESULT (*)(void *, void *, HWND, const void *, const void *, void *, IDXGISwapChain1 **))target)(
        ARGUMENT(void *, 0), ARGUMENT(void *, 1), (HWND)(sdl_win ? sdl_win : (void *)(uintptr_t)hwnd),
        ARGUMENT(const void *, 3), ARGUMENT(const void *, 4), ARGUMENT(void *, 5), out);
    if (SUCCEEDED(result))
        bridge_adopt((void **)out, 1, &I_IDXGISwapChain1);
    RETURN(result);
}

DESCRIPTION_SHIM(T_IDXGIOutput6_GetDesc1, DXGI_OUTPUT_DESC1, 32, NAME_IN_HOST_WCHARS)

// ---------------- DXMT's libraries ----------------

typedef HRESULT (*CreateDeviceFunction)(IDXGIAdapter *, D3D_DRIVER_TYPE, HMODULE, UINT, const D3D_FEATURE_LEVEL *, UINT,
                                        UINT, ID3D11Device **, D3D_FEATURE_LEVEL *, ID3D11DeviceContext **);
typedef HRESULT (*CreateDeviceAndSwapChainFunction)(IDXGIAdapter *, D3D_DRIVER_TYPE, HMODULE, UINT,
                                                    const D3D_FEATURE_LEVEL *, UINT, UINT, const DXGI_SWAP_CHAIN_DESC *,
                                                    IDXGISwapChain **, ID3D11Device **, D3D_FEATURE_LEVEL *,
                                                    ID3D11DeviceContext **);
typedef HRESULT (*CreateFactoryFunction)(REFIID, void **);
typedef HRESULT (*CreateFactory2Function)(UINT, REFIID, void **);

static CreateDeviceFunction host_create_device;
static CreateDeviceAndSwapChainFunction host_create_device_and_swap_chain;
static CreateFactoryFunction host_create_factory;
static CreateFactoryFunction host_create_factory1;
static CreateFactory2Function host_create_factory2;
static pthread_once_t libraries_once = PTHREAD_ONCE_INIT;

static void open_libraries(void) {
    setenv("DXVK_WSI_DRIVER", "SDL3", 1);
    void *dxgi = dlopen("libdxvk_dxgi.so", RTLD_NOW | RTLD_GLOBAL);
    if (!dxgi) rt_log("[d3d11] dlopen libdxvk_dxgi.so failed: %s\n", dlerror());
    void *d3d11 = dlopen("libdxvk_d3d11.so", RTLD_NOW | RTLD_GLOBAL);
    if (!d3d11) rt_log("[d3d11] dlopen libdxvk_d3d11.so failed: %s\n", dlerror());
    if (!dxgi || !d3d11) return;
    host_create_device = (CreateDeviceFunction)dlsym(d3d11, "D3D11CreateDevice");
    host_create_device_and_swap_chain = (CreateDeviceAndSwapChainFunction)dlsym(d3d11, "D3D11CreateDeviceAndSwapChain");
    host_create_factory = (CreateFactoryFunction)dlsym(dxgi, "CreateDXGIFactory");
    host_create_factory1 = (CreateFactoryFunction)dlsym(dxgi, "CreateDXGIFactory1");
    host_create_factory2 = (CreateFactory2Function)dlsym(dxgi, "CreateDXGIFactory2");
    rt_unknown_call = call_known_function;
    rt_log("[d3d11] Direct3D 11 on DXVK-Native (Vulkan/SDL3) ready!\n");
}

#define E_FAIL_GUEST 0x80004005u

// ---------------- the DLLs' exports ----------------

// HRESULT D3D11CreateDevice(adapter, driver type, software, flags, feature levels, their count, SDK version,
//                           device out, feature level out, immediate context out)
void I_d3d11_dll_D3D11CreateDevice(CPU *c) {
    rt_log("[d3d11] D3D11CreateDevice ENTER tid=%u", rt_thread_id());
    pthread_once(&libraries_once, open_libraries);
    if (!host_create_device) {
        RET(E_FAIL_GUEST);
        return;
    }
    ID3D11Device **device = ARGUMENT(ID3D11Device **, 7);
    ID3D11DeviceContext **context = ARGUMENT(ID3D11DeviceContext **, 9);
    HRESULT result = host_create_device(ARGUMENT(IDXGIAdapter *, 0), ARGUMENT(D3D_DRIVER_TYPE, 1), ARGUMENT(HMODULE, 2),
                                        ARGUMENT(UINT, 3), ARGUMENT(const D3D_FEATURE_LEVEL *, 4), ARGUMENT(UINT, 5),
                                        ARGUMENT(UINT, 6), device, ARGUMENT(D3D_FEATURE_LEVEL *, 8), context);
    rt_log("[d3d11] D3D11CreateDevice(adapter=%p, type=%u, flags=0x%x, nlevels=%u, sdk=%u) -> hr=0x%08x dev=%p ctx=%p",
           (void *)ARGUMENT(IDXGIAdapter *, 0), (unsigned)ARGUMENT(D3D_DRIVER_TYPE, 1),
           (unsigned)ARGUMENT(UINT, 3), (unsigned)ARGUMENT(UINT, 5), (unsigned)ARGUMENT(UINT, 6),
           (unsigned)result, device ? (void *)*device : NULL, context ? (void *)*context : NULL);
    if (SUCCEEDED(result)) {
        bridge_adopt((void **)device, 1, &I_ID3D11Device);
        bridge_adopt((void **)context, 1, &I_ID3D11DeviceContext);
    }
    RETURN(result);
}

// HRESULT D3D11CreateDeviceAndSwapChain(the same first seven, swap chain description, swap chain out, device out,
//                                       feature level out, immediate context out)
void I_d3d11_dll_D3D11CreateDeviceAndSwapChain(CPU *c) {
    rt_log("[d3d11] D3D11CreateDeviceAndSwapChain ENTER tid=%u", rt_thread_id());
    pthread_once(&libraries_once, open_libraries);
    if (!host_create_device_and_swap_chain) {
        RET(E_FAIL_GUEST);
        return;
    }
    DXGI_SWAP_CHAIN_DESC desc;
    const DXGI_SWAP_CHAIN_DESC *in_desc = ARGUMENT(const DXGI_SWAP_CHAIN_DESC *, 7);
    if (in_desc) {
        desc = *in_desc;
        void *sdl_win = rt_window_metal_layer((uint64_t)(uintptr_t)desc.OutputWindow);
        if (sdl_win) desc.OutputWindow = (HWND)sdl_win;
    }
    IDXGISwapChain **swap_chain = ARGUMENT(IDXGISwapChain **, 8);
    ID3D11Device **device = ARGUMENT(ID3D11Device **, 9);
    ID3D11DeviceContext **context = ARGUMENT(ID3D11DeviceContext **, 11);
    HRESULT result = host_create_device_and_swap_chain(
        ARGUMENT(IDXGIAdapter *, 0), ARGUMENT(D3D_DRIVER_TYPE, 1), ARGUMENT(HMODULE, 2), ARGUMENT(UINT, 3),
        ARGUMENT(const D3D_FEATURE_LEVEL *, 4), ARGUMENT(UINT, 5), ARGUMENT(UINT, 6),
        in_desc ? &desc : NULL, swap_chain, device, ARGUMENT(D3D_FEATURE_LEVEL *, 10), context);
    rt_log("[d3d11] D3D11CreateDeviceAndSwapChain(adapter=%p, type=%u, flags=0x%x) -> hr=0x%08x sc=%p dev=%p ctx=%p",
           (void *)ARGUMENT(IDXGIAdapter *, 0), (unsigned)ARGUMENT(D3D_DRIVER_TYPE, 1),
           (unsigned)ARGUMENT(UINT, 3), (unsigned)result,
           swap_chain ? (void *)*swap_chain : NULL, device ? (void *)*device : NULL, context ? (void *)*context : NULL);
    if (SUCCEEDED(result)) {
        bridge_adopt((void **)swap_chain, 1, &I_IDXGISwapChain);
        bridge_adopt((void **)device, 1, &I_ID3D11Device);
        bridge_adopt((void **)context, 1, &I_ID3D11DeviceContext);
    }
    RETURN(result);
}

// After open_libraries.
static void create_factory(CPU *c, CreateFactoryFunction create) {
    if (!create) {
        RET(E_FAIL_GUEST);
        return;
    }
    HRESULT result = create(ARGUMENT(REFIID, 0), ARGUMENT(void **, 1));
    if (SUCCEEDED(result))
        bridge_adopt_by_iid(ARGUMENT(const GUID *, 0), ARGUMENT(void **, 1));
    RETURN(result);
}

// HRESULT CreateDXGIFactory(interface ID, factory out)
static volatile int g_d3d_init_done = 0;
static CPU *g_wd_main_cpu = NULL;
static CPU *g_wd_render_cpu = NULL;
void I_dxgi_dll_CreateDXGIFactory(CPU *c) {
    if (!g_wd_main_cpu) { g_wd_main_cpu = c; if (!g_ak_main_tid) __atomic_store_n(&g_ak_main_tid, (int32_t)syscall(__NR_gettid), __ATOMIC_RELAXED); }
    pthread_once(&libraries_once, open_libraries);
    create_factory(c, host_create_factory);
}

void I_dxgi_dll_CreateDXGIFactory1(CPU *c) {
    if (!g_wd_main_cpu) g_wd_main_cpu = c;
    pthread_once(&libraries_once, open_libraries);
    create_factory(c, host_create_factory1);
}

// HRESULT CreateDXGIFactory2(flags, interface ID, factory out)
void I_dxgi_dll_CreateDXGIFactory2(CPU *c) {
    pthread_once(&libraries_once, open_libraries);
    if (!host_create_factory2) {
        RET(E_FAIL_GUEST);
        return;
    }
    HRESULT result = host_create_factory2(ARGUMENT(UINT, 0), ARGUMENT(REFIID, 1), ARGUMENT(void **, 2));
    if (SUCCEEDED(result))
        bridge_adopt_by_iid(ARGUMENT(const GUID *, 1), ARGUMENT(void **, 2));
    RETURN(result);
}

uint64_t rt_wait_nonzero64(uint64_t addr) {
    uint64_t v = ({ uint64_t _v; __builtin_memcpy(&_v, (const void *)(uintptr_t)addr, 8); __atomic_thread_fence(__ATOMIC_ACQUIRE); _v; });
    if (v) return v;
    while (!g_d3d_init_done) usleep(1000);
            rt_log("[wait] tid=%u waiting for device at 0x%llx", rt_thread_id(), (unsigned long long)addr);
    for (int i = 0; i < 120000; i++) {
        usleep(1000);
        v = ({ uint64_t _v; __builtin_memcpy(&_v, (const void *)(uintptr_t)addr, 8); __atomic_thread_fence(__ATOMIC_ACQUIRE); _v; });
        if (v) {
            rt_log("[wait] tid=%u device ready after %d ms (dev=0x%llx)", rt_thread_id(), i, (unsigned long long)v);
            return v;
        }
    }
    rt_log("[wait] tid=%u gave up: device still NULL", rt_thread_id());
    return 0;
}

/* ---- D3D device guard ---- */
__thread int rt_in_dev_guard;
extern void F_14109ec20(CPU *c);
static inline uint64_t rt_rd64_u(uint64_t addr) {
    uint64_t v;
    __builtin_memcpy(&v, (const void *)(uintptr_t)addr, 8);
    return v;
}
static inline void rt_wr64_u(uint64_t addr, uint64_t v) {
    __builtin_memcpy((void *)(uintptr_t)addr, &v, 8);
}
void rt_ensure_d3d_device(CPU *c, uint64_t rhi) {
    static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
    if (!rhi || rt_rd64_u(rhi + 0x2c)) return;
    rt_log("[guard] device NULL in CreateBuffer tid=%u rhi=0x%llx", rt_thread_id(), (unsigned long long)rhi);
    pthread_mutex_lock(&mu);
    if (!rt_rd64_u(rhi + 0x2c)) {
        CPU saved = *c;
        c->rcx = rhi;
        c->rsp -= 0x28;
        rt_wr64_u(c->rsp, 0x14108d7a0ull);
        rt_in_dev_guard = 1; F_14109ec20(c); rt_in_dev_guard = 0;
        *c = saved;
                {
            uint32_t susp = 0, zero = 0;
            __builtin_memcpy(&susp, (const void *)(uintptr_t)0x1431d653cull, 4);
            if (susp != 0) {
                __builtin_memcpy((void *)(uintptr_t)0x1431d653cull, &zero, 4);
                __sync_synchronize();
                rt_log("[guard] Reset GIsRenderingThreadSuspended 0x%x -> 0", susp);
            }
        }
        g_d3d_init_done = 1;
        rt_log("[guard] InitD3DDevice done, device=0x%llx", (unsigned long long)rt_rd64_u(rhi + 0x2c));
        g_wd_render_cpu = c;
        { static int wd_started = 0; if (!wd_started) { wd_started = 1; pthread_t t; extern void *rt_hang_watchdog(void *); if (pthread_create(&t, NULL, rt_hang_watchdog, NULL) == 0) pthread_detach(t); } }
    }
    pthread_mutex_unlock(&mu);
}

/* FSuspendRenderingThread ctor bypass while rt_ensure_d3d_device runs on RenderingThread */
int rt_suspend_bypass(CPU *c) {
    if (!rt_in_dev_guard) return 0;
    rt_log("[bypass] rt_suspend_bypass ENTER rcx=0x%llx rdx=0x%llx",
           (unsigned long long)c->rcx, (unsigned long long)c->rdx);
    uint64_t o = c->rcx;
    uint32_t g_thr = 0, zero = 0, rdx32 = (uint32_t)c->rdx;
    __builtin_memcpy(&g_thr, (const void *)(uintptr_t)0x1431d652cull, 4);
    __builtin_memcpy((void *)(uintptr_t)(o + 0), &g_thr, 4);
    __builtin_memcpy((void *)(uintptr_t)(o + 4), &zero, 4);
    __builtin_memcpy((void *)(uintptr_t)(o + 8), &rdx32, 4);
    c->rax = o;
    c->rsp += 8;
    return 1;
}

/* ---- Nvidia GameWorks stubs (PSM + Godrays) ---- */
static uint64_t gfsdk_psm_vtable[64];
static uint64_t gfsdk_psm_obj[8];
static pthread_once_t gfsdk_psm_once = PTHREAD_ONCE_INIT;

static void gfsdk_psm_noop(CPU *c) {
    RET(0);
}

static void gfsdk_psm_init(void) {
    uint64_t fn = rt_host_fn(gfsdk_psm_noop, "GFSDK_PSM::noop");
    for (int i = 0; i < 64; i++) gfsdk_psm_vtable[i] = fn;
    gfsdk_psm_obj[0] = (uint64_t)(uintptr_t)gfsdk_psm_vtable;
}

void I_gfsdk_psm_win64_dll_GFSDK_PSM_Create(CPU *c) {
    pthread_once(&gfsdk_psm_once, gfsdk_psm_init);
    if (c->rcx) {
        uint64_t ptr = (uint64_t)(uintptr_t)gfsdk_psm_obj;
        __builtin_memcpy((void *)(uintptr_t)c->rcx, &ptr, 8);
    }
    rt_log("[gfsdk] GFSDK_PSM_Create(out=0x%llx, ver=0x%llx) -> dummy obj",
           (unsigned long long)c->rcx, (unsigned long long)c->rdx);
    RET(0);
}

void I_gfsdk_godrayslib_x64_dll__GFSDK_GodraysLib_OpenDX__YA_AW4GFSDK_GodraysLib_Status__MQEIAUGFSDK_GodraysLib_Ctx__QEIAUID3D11Device__QEIAUID3D11DeviceContext__PEAUgfsdk_new_delete_t___Z(CPU *c) {
    RET(0);
}

void I_gfsdk_godrayslib_x64_dll__GFSDK_GodraysLib_CloseDX__YA_AW4GFSDK_GodraysLib_Status__QEIAUGFSDK_GodraysLib_Ctx___Z(CPU *c) {
    RET(0);
}

void I_gfsdk_godrayslib_x64_dll__GFSDK_GodraysLib_RenderVolume__YA_AW4GFSDK_GodraysLib_Status__QEIAUGFSDK_GodraysLib_Ctx__QEIAUID3D11DeviceContext__PEBUGFSDK_GodraysLib_ShadowMapDesc__PEAUID3D11ShaderResourceView__PEBUGFSDK_GodraysLib_CookieDesc__3PEBUGFSDK_GodraysLib_DepthBufferDesc__3PEBUGFSDK_GodraysLib_LightDesc__PEBUGFSDK_GodraysLib_ViewerDesc__PEBUGFSDK_GodraysLib_AirlightDesc__MMW4GFSDK_GodraysLib_Technique__W4GFSDK_GodraysLib_BufferSize___NIIPEAUID3D11BlendState___Z(CPU *c) {
    RET(0);
}

void *rt_hang_watchdog(void *arg) {
    (void)arg;
    for (int i = 1; i <= 6; i++) {
        sleep(5);
        uint64_t mfn = g_wd_main_cpu ? g_wd_main_cpu->fn : 0;
        uint64_t mrsp = g_wd_main_cpu ? g_wd_main_cpu->rsp : 0;
        uint64_t mret = mrsp ? rt_rd64_u(mrsp) : 0;
        uint64_t rfn = g_wd_render_cpu ? g_wd_render_cpu->fn : 0;
        uint64_t rrsp = g_wd_render_cpu ? g_wd_render_cpu->rsp : 0;
        uint64_t rret = rrsp ? rt_rd64_u(rrsp) : 0;
        uint64_t q_comp = rt_rd64_u(0x143a8e998ull);
        uint64_t q_sub  = rt_rd64_u(0x143a8e9a4ull);
        uint32_t g_thr  = 0;
        __builtin_memcpy(&g_thr, (const void *)(uintptr_t)0x1431d652cull, 4);
        uint64_t mrdi = g_wd_main_cpu ? g_wd_main_cpu->rdi : 0;
        uint64_t mrbx = g_wd_main_cpu ? g_wd_main_cpu->rbx : 0;
        uint32_t mval = 0;
        if (mrdi > 0x10000) __builtin_memcpy(&mval, (const void *)(uintptr_t)mrdi, 4);
        rt_log("[watchdog +%ds] Game fn=0x%llx ret=0x%llx (rdi=0x%llx val=%u target=%llu) | Render fn=0x%llx ret=0x%llx | Q comp=%llu sub=%llu g_thr=%u",
               i * 5, (unsigned long long)mfn, (unsigned long long)mret,
               (unsigned long long)mrdi, mval, (unsigned long long)mrbx,
               (unsigned long long)rfn, (unsigned long long)rret,
               (unsigned long long)q_comp, (unsigned long long)q_sub, g_thr);
    }
    return NULL;
}

void I_nvgsa_x64_dll_GFSDK_GSA_ReleaseSDK(CPU *c) { RET(0); }

void I_nvgsa_x64_dll_GFSDK_GSA_RegisterOption(CPU *c) { RET(0); }

void I_nvgsa_x64_dll_GFSDK_GSA_LoadConfigFile(CPU *c) { RET(0); }

void I_nvgsa_x64_dll_GFSDK_GSA_SaveConfigFile(CPU *c) { RET(0); }

void I_nvgsa_x64_dll_GFSDK_GSA_SetOptionValue(CPU *c) { RET(0); }

void I_nvgsa_x64_dll_GFSDK_GSA_GetOptionValue(CPU *c) { RET(0); }
