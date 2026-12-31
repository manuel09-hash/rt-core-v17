#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#define _GNU_SOURCE
#include <android/log.h>
// === V15_MIRAGE_EXTERNS ===
// === V16_MIRAGE_EXTERNS ===
extern int  ak_mirage_create_gfx_pipes(void *dev, uint64_t pc, uint32_t cnt, const void *pCI, const void *pAlloc, uint64_t *pPipes);
extern int  ak_mirage_create_comp_pipes(void *dev, uint64_t pc, uint32_t cnt, const void *pCI, const void *pAlloc, uint64_t *pPipes);
extern int  ak_memgov_create_cmdpool(void *dev, const void *pCI, const void *pAlloc, uint64_t *pPool);
extern void ak_memgov_destroy_cmdpool(void *dev, uint64_t pool, const void *pAlloc);
extern int  ak_encfast_begin_cb(void *cb, const void *pBI);
extern void ak_encfast_bind_pipe(void *cb, uint32_t bp, uint64_t pipe);
extern int  ak_sv_enum_dev_exts(void *pd, const char *pLayer, uint32_t *pCnt, void *pProps);
extern int  ak_mipshield_create_image(void *dev, const void *pCI, const void *pAlloc, uint64_t *pImg);
extern void ak_mipshield_destroy_image(void *dev, uint64_t img, const void *pAlloc);
extern int  ak_mipshield_create_view(void *dev, const void *pCI, const void *pAlloc, uint64_t *pView);
extern void ak_pw_notify_shader(uint32_t addCnt);

#include <dirent.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <ucontext.h>
#include <unistd.h>
#include <link.h>
#include <elf.h>
#include <pthread.h>
#include <sys/mman.h>
typedef void (*PFN_vkDestroySwapchainKHR_t)(void*, uint64_t, const void*);
static PFN_vkDestroySwapchainKHR_t g_real_destroy_swap = NULL;
extern void ak_sv_on_instance(void *inst, void *gipa);
extern void ak_sv_on_device(void *pd, void *dev, void *gdpa);
extern int  ak_sv_create_swapchain(void *dev, const void *pCI, const void *pAlloc, uint64_t *pSwap);
extern void ak_sv_destroy_swapchain(void *dev, uint64_t sw);
extern int  ak_sv_queue_present(void *q, const void *pPI);
typedef int (*pfn_mtx_op)(pthread_mutex_t *);
typedef int (*pfn_mtx_init)(pthread_mutex_t *, const pthread_mutexattr_t *);
static pfn_mtx_op g_real_mtx_lock = NULL;
static pfn_mtx_op g_real_mtx_trylock = NULL;
static pfn_mtx_init g_real_mtx_init = NULL;
static volatile int g_revive_spin = 0;
static uint32_t g_noop_destroy_cnt = 0;

static void revive_if_poisoned(pthread_mutex_t *m) {
    while (__atomic_exchange_n(&g_revive_spin, 1, __ATOMIC_ACQUIRE)) {}
    if (__atomic_load_n((uint16_t *)m, __ATOMIC_ACQUIRE) == 0xffffu) {
        memset(m, 0, sizeof(pthread_mutex_t));
        pthread_mutexattr_t attr;
        pthread_mutexattr_init(&attr);
        pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
        if (g_real_mtx_init) g_real_mtx_init(m, &attr);
        else pthread_mutex_init(m, &attr);
        pthread_mutexattr_destroy(&attr);
    }
    __atomic_store_n(&g_revive_spin, 0, __ATOMIC_RELEASE);
}

// Zero-Poison destroy: never writes 0xffff so libc-internal pthread_cond_wait never aborts!
static int guard_pthread_mutex_destroy(pthread_mutex_t *m) {
    if (!m) return 0;
    __atomic_fetch_add(&g_noop_destroy_cnt, 1u, __ATOMIC_RELAXED);
    return 0;
}

static int guard_pthread_mutex_lock(pthread_mutex_t *m) {
    if (!m) return 22;
    if (__builtin_expect(__atomic_load_n((uint16_t *)m, __ATOMIC_RELAXED) == 0xffffu, 0)) {
        revive_if_poisoned(m);
    }
    return g_real_mtx_lock(m);
}

static int guard_pthread_mutex_trylock(pthread_mutex_t *m) {
    if (!m) return 22;
    if (__builtin_expect(__atomic_load_n((uint16_t *)m, __ATOMIC_RELAXED) == 0xffffu, 0)) {
        revive_if_poisoned(m);
    }
    return g_real_mtx_trylock(m);
}

static void patch_rela_table(uintptr_t base, const Elf64_Rela *rela, size_t bytes, const Elf64_Sym *symtab, const char *strtab) {
    size_t cnt = bytes / sizeof(Elf64_Rela);
    size_t pg = (size_t)sysconf(_SC_PAGESIZE);
    for (size_t i = 0; i < cnt; i++) {
        uint32_t rtype = (uint32_t)((rela + i)->r_info & 0xffffffffu);
        if (rtype != 1026u && rtype != 1025u) continue;
        uint32_t sidx = (uint32_t)((rela + i)->r_info >> 32);
        if (!sidx) continue;
        const char *sn = strtab + (symtab + sidx)->st_name;
        void *rep = NULL;
        if (!strcmp(sn, "pthread_mutex_lock")) rep = (void *)guard_pthread_mutex_lock;
        else if (!strcmp(sn, "pthread_mutex_trylock")) rep = (void *)guard_pthread_mutex_trylock;
        else if (!strcmp(sn, "pthread_mutex_destroy")) rep = (void *)guard_pthread_mutex_destroy;
        if (!rep) continue;
        uintptr_t *slot = (uintptr_t *)(base + (rela + i)->r_offset);
        if (*slot == (uintptr_t)rep) continue;
        uintptr_t pstart = ((uintptr_t)slot) & ~(pg - 1u);
        if (mprotect((void *)pstart, pg, PROT_READ | PROT_WRITE) == 0) {
            __atomic_store_n(slot, (uintptr_t)rep, __ATOMIC_RELEASE);
        }
    }
}

static int mg_patch_cb(struct dl_phdr_info *info, size_t size, void *data) {
    (void)size; (void)data;
    const char *nm = info->dlpi_name ? info->dlpi_name : "";
    if (!*nm) return 0;
    if (strstr(nm, "/libc.so") || strstr(nm, "ld-android") || strstr(nm, "libdl.so") || strstr(nm, "libarkham_vk.so")) return 0;
    uintptr_t base = (uintptr_t)info->dlpi_addr;
    const Elf64_Dyn *dyn = NULL;
    for (int i = 0; i < info->dlpi_phnum; i++) {
        if ((info->dlpi_phdr + i)->p_type == PT_DYNAMIC) {
            dyn = (const Elf64_Dyn *)(base + (info->dlpi_phdr + i)->p_vaddr);
            break;
        }
    }
    if (!dyn) return 0;
    const Elf64_Sym *symtab = NULL;
    const char *strtab = NULL;
    const Elf64_Rela *jmprel = NULL, *rela = NULL;
    size_t jmpsize = 0, relasize = 0;
    for (; dyn->d_tag != DT_NULL; dyn++) {
        uintptr_t p = (uintptr_t)dyn->d_un.d_ptr;
        uintptr_t resolved = (p < base) ? (base + p) : p;
        if (dyn->d_tag == DT_SYMTAB) symtab = (const Elf64_Sym *)resolved;
        else if (dyn->d_tag == DT_STRTAB) strtab = (const char *)resolved;
        else if (dyn->d_tag == DT_JMPREL) jmprel = (const Elf64_Rela *)resolved;
        else if (dyn->d_tag == DT_PLTRELSZ) jmpsize = (size_t)dyn->d_un.d_val;
        else if (dyn->d_tag == DT_RELA) rela = (const Elf64_Rela *)resolved;
        else if (dyn->d_tag == DT_RELASZ) relasize = (size_t)dyn->d_un.d_val;
    }
    if (!symtab || !strtab) return 0;
    if (jmprel && jmpsize) patch_rela_table(base, jmprel, jmpsize, symtab, strtab);
    if (rela && relasize) patch_rela_table(base, rela, relasize, symtab, strtab);
    return 0;
}

static void refresh_mutex_got_guard(int force) {
    (void)force;
    if (!g_real_mtx_lock) {
        void *lc = dlopen("libc.so", RTLD_LAZY | RTLD_NOLOAD);
        if (!lc) lc = RTLD_DEFAULT;
        g_real_mtx_lock = (pfn_mtx_op)dlsym(lc, "pthread_mutex_lock");
        g_real_mtx_trylock = (pfn_mtx_op)dlsym(lc, "pthread_mutex_trylock");
        g_real_mtx_init = (pfn_mtx_init)dlsym(lc, "pthread_mutex_init");
    }
    if (!g_real_mtx_lock) return;
    dl_iterate_phdr(mg_patch_cb, NULL);
}
static void *mg_watchdog_fn(void *arg) {
    (void)arg;
    for (int i = 0; i < 600; i++) {
        refresh_mutex_got_guard(1);
        usleep(100000);
    }
    return NULL;
}
static void shim_vkDestroySwapchainKHR(void *dev, uint64_t sw, const void *pAlloc) {
    refresh_mutex_got_guard(1);
    ak_sv_destroy_swapchain(dev, sw); if (g_real_destroy_swap) g_real_destroy_swap(dev, sw, pAlloc);
}
__attribute__((constructor)) static void mg_early_boot_init(void) {
    refresh_mutex_got_guard(1);
    pthread_t wt;
    if (!pthread_create(&wt, NULL, mg_watchdog_fn, NULL)) pthread_detach(wt);
}

void* adrenotools_open_libvulkan(
    int dlopen_mode, int feature_flags, const char* tmp_dir,
    const char* hook_dir, const char* custom_driver_dir,
    const char* custom_driver_name, const char* file_redirect_dir,
    void** gpu_mapping_handle);

enum {
    ADRENO_CUSTOM = 1,
    EXT_NAME_SZ = 256,
    DEV_NAME_SZ = 256,
    UUID_SZ = 16,
    REST_SZ = 1024,
    LOG_BUF_SZ = 512,
    CRASH_BUF_SZ = 1024,
    PATH_BUF_SZ = 1024,
    COMM_BUF_SZ = 64,
    MAX_ADPF_TIDS = 8,
    SCRATCH_QWORDS = 16,
    MAX_EXTS = 1024,
    MAX_CLONES = 32,
    CLONE_BUF_SZ = 320,
    CLR_CNT = 4,
    SWAP_SZ = 104,
    MAX_SPV_ID = 65536,
    FEAT10_CNT = 55,
    FEAT11_CNT = 12,
    FEAT12_CNT = 47,
    FEAT13_CNT = 15,
    ROB2_CNT = 3,
    CBC_CNT = 2,
    VAD_CNT = 2
};

static void vk_log(const char* fmt, ...) {
    char buf[LOG_BUF_SZ];
    va_list ap; va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    __android_log_print(ANDROID_LOG_INFO, "ArkhamVK", "%s", buf);
    FILE* fp = fopen("/sdcard/Download/ak_vk.log", "a");
    if (fp) { fprintf(fp, "%s%c", buf, 10); fclose(fp); }
}

// Real Android NDK ADPF PerformanceHint Session (connects to Qualcomm QAPE hint_low_latency!)
typedef void* (*PFN_adpfGetMgr)(void);
typedef void* (*PFN_adpfCreateSess)(void*, const int32_t*, size_t, int64_t);
typedef int   (*PFN_adpfReportDur)(void*, int64_t);
static void* g_adpf_sess = NULL;
static PFN_adpfReportDur g_adpf_report = NULL;
static uint64_t g_last_frame_ns = 0;
static uint32_t g_present_cnt = 0;
static int g_adpf_tried = 0;

static uint64_t now_mono_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

static void try_init_adpf_session(void) {
    if (g_adpf_tried) return;
    g_adpf_tried = 1;
    void* la = dlopen("libandroid.so", RTLD_NOW | RTLD_LOCAL);
    if (!la) return;
    PFN_adpfGetMgr getMgr = (PFN_adpfGetMgr)dlsym(la, "APerformanceHint_getManager");
    PFN_adpfCreateSess createSess = (PFN_adpfCreateSess)dlsym(la, "APerformanceHint_createSession");
    g_adpf_report = (PFN_adpfReportDur)dlsym(la, "APerformanceHint_reportActualWorkDuration");
    if (!getMgr || !createSess || !g_adpf_report) return;
    void* mgr = getMgr();
    if (!mgr) return;
    int32_t tids[MAX_ADPF_TIDS];
    size_t tcnt = 0;
    DIR* d = opendir("/proc/self/task");
    if (d) {
        struct dirent* ent;
        while ((ent = readdir(d)) != NULL && tcnt < MAX_ADPF_TIDS) {
            int tid = atoi(ent->d_name);
            if (tid <= 0) continue;
            char p[EXT_NAME_SZ], comm[COMM_BUF_SZ];
            snprintf(p, sizeof(p), "/proc/self/task/%d/comm", tid);
            FILE* fp = fopen(p, "r");
            if (!fp) continue;
            memset(comm, 0, sizeof(comm));
            if (fgets(comm, sizeof(comm) - 1, fp)) {
                if (strstr(comm, "Game Thread") || strstr(comm, "RenderingThread") ||
                    strstr(comm, "SDLThread") || strstr(comm, "dxvk-submit") || strstr(comm, "dxvk-queue")) {
                    *(tids + tcnt++) = (int32_t)tid;
                }
            }
            fclose(fp);
        }
        closedir(d);
    }
    if (tcnt == 0) *(tids + tcnt++) = (int32_t)getpid();
    const char* fpsEnv = getenv("DXVK_FRAME_RATE");
    int fps = (fpsEnv && atoi(fpsEnv) >= 20) ? atoi(fpsEnv) : 60;
    int64_t targetNs = 1000000000ll / (int64_t)fps;
    g_adpf_sess = createSess(mgr, tids, tcnt, targetNs);
    vk_log("ADPF PerformanceHintSession active: %zu frame threads, target=%lld ns -> %p", tcnt, (long long)targetNs, g_adpf_sess);
}

static volatile uint8_t* g_aw_shm = NULL;
static int g_aw_shm_init = 0;
static uint32_t get_aw_flags(void) {
    if (!g_aw_shm_init) {
        g_aw_shm_init = 1;
        const char* p = getenv("ARKHAM_WARP_SHM");
        if (p && *p) {
            int fd = open(p, O_RDONLY);
            if (fd >= 0) {
                void* m = mmap(NULL, 256, PROT_READ, MAP_SHARED, fd, 0);
                close(fd);
                if (m != MAP_FAILED) g_aw_shm = (volatile uint8_t*)m;
            }
        }
    }
    return g_aw_shm ? *(const volatile uint32_t*)(g_aw_shm + 80) : 28u;
}

static struct sigaction g_prev_segv;
static int g_segv_hooked = 0;
static void vk_segv_handler(int sig, siginfo_t* info, void* uctx) {
    int fd = open("/sdcard/Download/ak_crash.log", O_CREAT | O_WRONLY | O_TRUNC, 0666);
    if (fd >= 0 && uctx) {
        char cb[CRASH_BUF_SZ];
        ucontext_t* uc = (ucontext_t*)uctx;
        uint64_t pc = (uint64_t)uc->uc_mcontext.pc;
        uint64_t lr = (uint64_t)*(uc->uc_mcontext.regs + 30);
        uint64_t x0 = (uint64_t)*(uc->uc_mcontext.regs + 0);
        uint64_t x1 = (uint64_t)*(uc->uc_mcontext.regs + 1);
        uint64_t x2 = (uint64_t)*(uc->uc_mcontext.regs + 2);
        Dl_info dpc, dlr;
        memset(&dpc, 0, sizeof(dpc)); memset(&dlr, 0, sizeof(dlr));
        dladdr((void*)pc, &dpc); dladdr((void*)lr, &dlr);
        int n = snprintf(cb, sizeof(cb),
            "=== HOST SIGSEGV ===%csig=%d code=%d addr=%p%c"
            "HOST_PC: 0x%llx (%s + 0x%llx)%c"
            "HOST_LR: 0x%llx (%s + 0x%llx)%c"
            "X0=0x%llx X1=0x%llx X2=0x%llx%c",
            10, sig, info ? info->si_code : 0, info ? info->si_addr : NULL, 10,
            (unsigned long long)pc, dpc.dli_fname ? dpc.dli_fname : "?", (unsigned long long)(pc - (uint64_t)dpc.dli_fbase), 10,
            (unsigned long long)lr, dlr.dli_fname ? dlr.dli_fname : "?", (unsigned long long)(lr - (uint64_t)dlr.dli_fbase), 10,
            (unsigned long long)x0, (unsigned long long)x1, (unsigned long long)x2, 10);
        if (n > 0) write(fd, cb, (size_t)n);
        close(fd);
    }
    if (g_prev_segv.sa_flags & SA_SIGINFO) g_prev_segv.sa_sigaction(sig, info, uctx);
    else { sigaction(sig, &g_prev_segv, NULL); raise(sig); }
}

static uint32_t g_fp16_patched_cnt = 0;
static int is_preamble_op(uint32_t op) {
    if (op == 17 || op == 10 || op == 11 || op == 14 || op == 15 || op == 16 || op == 331) return 1;
    if ((op >= 2 && op <= 8) || op == 317 || op == 330) return 1;
    if ((op >= 71 && op <= 75) || op == 332 || op == 5632 || op == 5633) return 1;
    return 0;
}
static int is_fp16_legal_op(uint32_t op) {
    if (op == 12 || op == 87 || op == 88) return 1;
    if (op == 127 || op == 129 || op == 131 || op == 133 || op == 136 || op == 138 || op == 139) return 1;
    if (op >= 142 && op <= 148) return 1;
    return 0;
}
static __thread int t_v17_fp16_hint = 0;
__attribute__((visibility("default"))) void ak_vk_set_fp16_hint(int allow) { t_v17_fp16_hint = allow; }
extern int ak_v17_is_post_boot(void);
extern void ak_v17_compile_lock(void);
extern void ak_v17_compile_unlock(void);
extern int ak_mirage_rpnone_create_rp(void *dev, const void *pCI, const void *pAlloc, uint64_t *pRP);
static uint32_t* inject_fp16_spirv(const uint32_t* code, size_t codeSize, size_t* outSize) {
    if (!t_v17_fp16_hint) return NULL;
    if (!(get_aw_flags() & 16u)) return NULL;
    if (!code || codeSize < 24 || (codeSize & 3u) != 0) return NULL;
    size_t wordCnt = codeSize >> 2;
    if (*code != 0x07230203u) return NULL;
    uint32_t bound = *(code + 3);
    if (bound == 0 || bound > MAX_SPV_ID) return NULL;

    int has_frag = 0, has_non_frag = 0;
    size_t insertPos = 0;
    size_t pos = 5;
    while (pos < wordCnt) {
        uint32_t w0 = *(code + pos);
        uint32_t wc = w0 >> 16;
        uint32_t op = w0 & 0xFFFFu;
        if (wc == 0 || pos + wc > wordCnt) return NULL;
        if (op == 15 && wc >= 3) {
            if (*(code + pos + 1) == 4u) has_frag = 1;
            else has_non_frag = 1;
        }
        if (insertPos == 0 && !is_preamble_op(op)) insertPos = pos;
        pos += wc;
    }
    if (!has_frag || has_non_frag || insertPos == 0) return NULL;

    uint8_t* f32Type = (uint8_t*)calloc(bound, 1);
    uint8_t* relaxed = (uint8_t*)calloc(bound, 1);
    uint32_t* addIds = (uint32_t*)malloc(bound * sizeof(uint32_t));
    if (!f32Type || !relaxed || !addIds) { free(f32Type); free(relaxed); free(addIds); return NULL; }

    uint32_t f32Scalar = 0;
    uint32_t addCnt = 0;
    pos = 5;
    while (pos < wordCnt) {
        uint32_t w0 = *(code + pos);
        uint32_t wc = w0 >> 16;
        uint32_t op = w0 & 0xFFFFu;
        if (op == 71 && wc >= 3) {
            uint32_t tid = *(code + pos + 1);
            if (*(code + pos + 2) == 0u && tid < bound) *(relaxed + tid) = 1;
        } else if (op == 22 && wc >= 3) {
            uint32_t rid = *(code + pos + 1);
            if (*(code + pos + 2) == 32u && rid < bound) { f32Scalar = rid; *(f32Type + rid) = 1; }
        } else if (op == 23 && wc >= 4) {
            uint32_t rid = *(code + pos + 1);
            uint32_t cty = *(code + pos + 2);
            if (rid < bound && cty == f32Scalar && f32Scalar != 0) *(f32Type + rid) = 1;
        } else if (op == 24 && wc >= 4) {
            uint32_t rid = *(code + pos + 1);
            uint32_t col = *(code + pos + 2);
            if (rid < bound && col < bound && *(f32Type + col)) *(f32Type + rid) = 1;
        } else if (is_fp16_legal_op(op) && wc >= 3) {
            uint32_t rty = *(code + pos + 1);
            uint32_t rid = *(code + pos + 2);
            if (rty < bound && rid < bound && *(f32Type + rty) && !*(relaxed + rid)) {
                *(relaxed + rid) = 1;
                *(addIds + addCnt++) = rid;
            }
        }
        pos += wc;
    }

    uint32_t* out = NULL;
    if (addCnt > 0) {
        size_t extraWords = (size_t)addCnt * 3u;
        size_t newWords = wordCnt + extraWords;
        out = (uint32_t*)malloc(newWords * sizeof(uint32_t));
        if (out) {
            memcpy(out, code, insertPos * sizeof(uint32_t));
            uint32_t* wp = out + insertPos;
            for (uint32_t i = 0; i < addCnt; i++) {
                *(wp + 0) = (3u << 16) | 71u;
                *(wp + 1) = *(addIds + i);
                *(wp + 2) = 0u;
                wp += 3;
            }
            memcpy(wp, code + insertPos, (wordCnt - insertPos) * sizeof(uint32_t));
            *outSize = newWords * sizeof(uint32_t);
            uint32_t c = __sync_add_and_fetch(&g_fp16_patched_cnt, 1u);
            if (c == 1u || (c % 250u) == 0u) vk_log("FP16 RelaxedPrecision active: %u fragment shaders boosted", c);
        }
    }
    free(f32Type); free(relaxed); free(addIds);
    return out;
}

typedef void* VkInstance;
typedef void* VkPhysicalDevice;
typedef void* VkDevice;
typedef void* VkQueue;
typedef void* VkCommandBuffer;
typedef uint64_t VkHandle64;
typedef uint32_t VkBool32;
typedef int32_t VkResult;
typedef void (*PFN_vkVoidFunction)(void);

struct VkBaseHeader { int32_t sType; void* pNext; };
struct VkExtProps { char extensionName[EXT_NAME_SZ]; uint32_t specVersion; };
struct VkPhysDevPropsPrefix {
    uint32_t apiVersion; uint32_t driverVersion; uint32_t vendorID; uint32_t deviceID;
    uint32_t deviceType; char deviceName[DEV_NAME_SZ]; uint8_t uuid[UUID_SZ]; uint8_t pad[REST_SZ];
};
struct VkMaint5Props {
    int32_t sType; void* pNext;
    VkBool32 earlyFragCov; VkBool32 earlyFragMask; VkBool32 dsSwizzleOne;
    VkBool32 polyPtSize; VkBool32 nonStrict1px; VkBool32 nonStrictWide;
};
struct VkMaint6Props {
    int32_t sType; void* pNext;
    VkBool32 blockTexelMultiLayer; uint32_t maxCombinedImgSamplerDescCnt; VkBool32 fsrClampInputs;
};
struct VkFeat10 { VkBool32 b[FEAT10_CNT]; };
struct VkFeat2  { int32_t sType; void* pNext; struct VkFeat10 f; };
struct VkFeat11 { int32_t sType; void* pNext; VkBool32 b[FEAT11_CNT]; };
struct VkFeat12 { int32_t sType; void* pNext; VkBool32 b[FEAT12_CNT]; };
struct VkFeat13 { int32_t sType; void* pNext; VkBool32 b[FEAT13_CNT]; };
struct VkRob2   { int32_t sType; void* pNext; VkBool32 b[ROB2_CNT]; };
struct VkCbc    { int32_t sType; void* pNext; VkBool32 b[CBC_CNT]; };
struct VkVad    { int32_t sType; void* pNext; VkBool32 b[VAD_CNT]; };
struct VkOneBool { int32_t sType; void* pNext; VkBool32 enabled; };
struct VkLine6 { int32_t sType; void* pNext; VkBool32 b0, b1, b2, b3, b4, b5; };
static uint32_t* sanitize_qcom_spv(const uint32_t* code, size_t sz, size_t* outSz, int is_turnip) {
    if (is_turnip || !code || sz < 24 || (sz & 3u) != 0 || *code != 0x07230203u) return NULL;
    size_t wc = sz >> 2, pos = 5; int hit = 0;
    while (pos < wc) {
        uint32_t w0 = *(code + pos), ilen = w0 >> 16, op = w0 & 0xFFFFu;
        if (ilen == 0 || pos + ilen > wc) return NULL;
        if (op == 54) break;
        if (op == 10 && ilen >= 2 && !strcmp((const char*)(code + pos + 1), "SPV_KHR_subgroup_uniform_control_flow")) hit = 1;
        if (op == 16 && ilen == 3 && *(code + pos + 2) == 6021u) hit = 1;
        pos += ilen;
    }
    if (!hit) return NULL;
    uint32_t* out = (uint32_t*)malloc(sz); if (!out) return NULL;
    memcpy(out, code, 20); size_t wp = 5; pos = 5;
    while (pos < wc) {
        uint32_t w0 = *(code + pos), ilen = w0 >> 16, op = w0 & 0xFFFFu;
        int drop = 0;
        if (op == 10 && ilen >= 2 && !strcmp((const char*)(code + pos + 1), "SPV_KHR_subgroup_uniform_control_flow")) drop = 1;
        if (op == 16 && ilen == 3 && *(code + pos + 2) == 6021u) drop = 1;
        if (!drop) { memcpy(out + wp, code + pos, ilen * 4u); wp += ilen; }
        pos += ilen;
    }
    *outSz = wp * 4u;
    vk_log("Stripped broken SPV_KHR_subgroup_uniform_control_flow (%zu -> %zu B)", sz, *outSz);
    return out;
}

struct VkDevCreateInfo {
    int32_t sType; const void* pNext; uint32_t flags;
    uint32_t queueCreateInfoCount; const void* pQueueCreateInfos;
    uint32_t enabledLayerCount; const char* const* ppEnabledLayerNames;
    uint32_t enabledExtensionCount; const char* const* ppEnabledExtensionNames;
    const struct VkFeat10* pEnabledFeatures;
};
struct VkShaderModCI { int32_t sType; const void* pNext; uint32_t flags; size_t codeSize; const uint32_t* pCode; };
struct VkStageCI {
    int32_t sType; const void* pNext; uint32_t flags; uint32_t stage;
    VkHandle64 module; const char* pName; const void* pSpec;
};
struct VkPipeRendCI {
    int32_t sType; const void* pNext; uint32_t viewMask; uint32_t colorCount;
    const int32_t* pColorFormats; int32_t depthFormat; int32_t stencilFormat;
};
struct VkGfxPipeCI {
    int32_t sType; const void* pNext; uint32_t flags; uint32_t stageCount;
    const struct VkStageCI* pStages;
    const void* pVertexInput; const void* pInputAssembly; const void* pTess;
    const void* pViewport; const void* pRaster; const void* pMultisample;
    const void* pDepthStencil; const void* pColorBlend; const void* pDynamic;
    VkHandle64 layout; VkHandle64 renderPass; uint32_t subpass;
    VkHandle64 baseHandle; int32_t baseIndex;
};
struct VkCompPipeCI {
    int32_t sType; const void* pNext; uint32_t flags;
    struct VkStageCI stage; VkHandle64 layout; VkHandle64 baseHandle; int32_t baseIndex;
};
struct VkBufCI {
    int32_t sType; const void* pNext; uint32_t flags; uint64_t size;
    uint32_t usage; uint32_t sharingMode; uint32_t qfCount; const uint32_t* pQf;
};
struct VkDevBufMemReq { int32_t sType; const void* pNext; const struct VkBufCI* pCreateInfo; };
struct VkBufViewCI {
    int32_t sType; const void* pNext; uint32_t flags; VkHandle64 buffer;
    int32_t format; uint64_t offset; uint64_t range;
};
struct VkExtent2D { uint32_t w; uint32_t h; };
struct VkExtent3D { uint32_t w; uint32_t h; uint32_t d; };
struct VkSurfCaps {
    uint32_t minImg; uint32_t maxImg; struct VkExtent2D curExt; struct VkExtent2D minExt; struct VkExtent2D maxExt;
    uint32_t maxLayers; uint32_t supTrans; uint32_t curTrans; uint32_t supAlpha; uint32_t supUsage;
};
struct VkSurfCaps2 { int32_t sType; void* pNext; struct VkSurfCaps caps; };
struct VkPresentInfo {
    int32_t sType; const void* pNext; uint32_t waitSemCnt; const VkHandle64* pWaitSems;
    uint32_t swapCnt; const VkHandle64* pSwaps; const uint32_t* pImgIdx; VkResult* pResults;
};
struct VkImgCI {
    int32_t sType; const void* pNext; uint32_t flags; int32_t imageType; int32_t format;
    struct VkExtent3D extent; uint32_t mipLevels; uint32_t arrayLayers; int32_t samples;
    int32_t tiling; uint32_t usage; int32_t sharingMode; uint32_t qfCount; const uint32_t* pQf;
    int32_t initialLayout;
};
struct VkSamplerCI {
    int32_t sType; const void* pNext; uint32_t flags;
    int32_t magFilter; int32_t minFilter; int32_t mipmapMode;
    int32_t addressModeU; int32_t addressModeV; int32_t addressModeW;
    float mipLodBias; VkBool32 anisotropyEnable; float maxAnisotropy;
    VkBool32 compareEnable; int32_t compareOp; float minLod; float maxLod;
    int32_t borderColor; VkBool32 unnormalizedCoordinates;
};
struct VkImgSubres { uint32_t aspectMask; uint32_t mipLevel; uint32_t arrayLayer; };
struct VkImgSubres2 { int32_t sType; const void* pNext; struct VkImgSubres sub; uint32_t pad; };
struct VkSubresLayout { uint64_t offset; uint64_t size; uint64_t rowPitch; uint64_t arrayPitch; uint64_t depthPitch; };
struct VkSubresLayout2 { int32_t sType; void* pNext; struct VkSubresLayout layout; };
struct VkDevImgSubresInfo { int32_t sType; const void* pNext; const struct VkImgCI* pCreateInfo; const struct VkImgSubres2* pSubresource; };
struct VkFlags64Node { int32_t sType; const void* pNext; uint64_t flags64; };
struct VkBindDescSetsInfo2 {
    int32_t sType; const void* pNext; uint32_t stageFlags; VkHandle64 layout;
    uint32_t firstSet; uint32_t descriptorSetCount; const VkHandle64* pDescriptorSets;
    uint32_t dynamicOffsetCount; const uint32_t* pDynamicOffsets;
};
struct VkPushConstInfo2 {
    int32_t sType; const void* pNext; VkHandle64 layout;
    uint32_t stageFlags; uint32_t offset; uint32_t size; const void* pValues;
};
struct VkPushDescSetInfo2 {
    int32_t sType; const void* pNext; uint32_t stageFlags; VkHandle64 layout;
    uint32_t set; uint32_t descriptorWriteCount; const void* pDescriptorWrites;
};
struct VkPushDescTemplInfo2 {
    int32_t sType; const void* pNext; VkHandle64 templ; VkHandle64 layout;
    uint32_t set; uint32_t pad; const void* pData;
};

typedef PFN_vkVoidFunction (*PFN_gipa)(VkInstance, const char*);
typedef PFN_vkVoidFunction (*PFN_gdpa)(VkDevice, const char*);
typedef VkResult (*PFN_createInst)(const void*, const void*, VkInstance*);
typedef void (*PFN_getProps)(VkPhysicalDevice, struct VkPhysDevPropsPrefix*);
typedef void (*PFN_getProps2)(VkPhysicalDevice, void*);
typedef void (*PFN_getFeat)(VkPhysicalDevice, struct VkFeat10*);
typedef void (*PFN_getFeat2)(VkPhysicalDevice, void*);
typedef VkResult (*PFN_enumDevExt)(VkPhysicalDevice, const char*, uint32_t*, struct VkExtProps*);
typedef VkResult (*PFN_getSurfCaps)(VkPhysicalDevice, VkHandle64, struct VkSurfCaps*);
typedef VkResult (*PFN_getSurfCaps2)(VkPhysicalDevice, const void*, struct VkSurfCaps2*);
typedef VkResult (*PFN_createDev)(VkPhysicalDevice, const struct VkDevCreateInfo*, const void*, VkDevice*);
typedef VkResult (*PFN_createSM)(VkDevice, const struct VkShaderModCI*, const void*, VkHandle64*);
typedef void (*PFN_destroySM)(VkDevice, VkHandle64, const void*);
typedef VkResult (*PFN_createGfxP)(VkDevice, VkHandle64, uint32_t, const struct VkGfxPipeCI*, const void*, VkHandle64*);
typedef VkResult (*PFN_createCompP)(VkDevice, VkHandle64, uint32_t, const struct VkCompPipeCI*, const void*, VkHandle64*);
typedef VkResult (*PFN_createBuf)(VkDevice, const struct VkBufCI*, const void*, VkHandle64*);
typedef void (*PFN_getDevBufReq)(VkDevice, const struct VkDevBufMemReq*, void*);
typedef VkResult (*PFN_createBufV)(VkDevice, const struct VkBufViewCI*, const void*, VkHandle64*);
typedef VkResult (*PFN_createImg)(VkDevice, const struct VkImgCI*, const void*, VkHandle64*);
typedef void (*PFN_destroyImg)(VkDevice, VkHandle64, const void*);
typedef VkResult (*PFN_createSamp)(VkDevice, const struct VkSamplerCI*, const void*, VkHandle64*);
typedef void (*PFN_getImgLayout)(VkDevice, VkHandle64, const struct VkImgSubres*, struct VkSubresLayout*);
typedef void (*PFN_cmdBindIB)(VkCommandBuffer, VkHandle64, uint64_t, uint32_t);
typedef void (*PFN_cmdBeginQuery)(VkCommandBuffer, VkHandle64, uint32_t, uint32_t);
typedef VkResult (*PFN_createSwap)(VkDevice, const void*, const void*, VkHandle64*);
typedef VkResult (*PFN_acquireImg)(VkDevice, VkHandle64, uint64_t, VkHandle64, VkHandle64, uint32_t*);
typedef VkResult (*PFN_acquireImg2)(VkDevice, const void*, uint32_t*);
typedef VkResult (*PFN_queuePresent)(VkQueue, const struct VkPresentInfo*);
typedef void (*PFN_cmdBindDS)(VkCommandBuffer, uint32_t, VkHandle64, uint32_t, uint32_t, const VkHandle64*, uint32_t, const uint32_t*);
typedef void (*PFN_cmdPushConst)(VkCommandBuffer, VkHandle64, uint32_t, uint32_t, uint32_t, const void*);
typedef void (*PFN_cmdPushDS)(VkCommandBuffer, uint32_t, VkHandle64, uint32_t, uint32_t, const void*);
typedef void (*PFN_cmdPushDSTempl)(VkCommandBuffer, VkHandle64, VkHandle64, uint32_t, const void*);

static void* g_drv_lib = NULL;
static void* g_self_lib = NULL;
static PFN_gipa g_real_gipa = NULL;
static PFN_createInst g_real_create_inst = NULL;
static PFN_getProps g_real_get_props = NULL;

struct VkMemType64 { uint32_t propFlags; uint32_t heapIdx; };
struct VkMemHeap64 { uint64_t size; uint32_t flags; uint32_t pad; };
struct VkPhysMemProps64 {
    uint32_t typeCnt; struct VkMemType64 types[0x20];
    uint32_t heapCnt; struct VkMemHeap64 heaps[0x10];
};
struct VkPhysMemProps2_64 { int32_t sType; void* pNext; struct VkPhysMemProps64 props; };
struct VkMemBudgetEXT64 { int32_t sType; void* pNext; uint64_t heapBudget[0x10]; uint64_t heapUsage[0x10]; };
_Static_assert(sizeof(struct VkMemHeap64) == 16, "VkMemHeap64");
_Static_assert(__builtin_offsetof(struct VkPhysMemProps64, heaps) == 264, "heaps_off");
_Static_assert(__builtin_offsetof(struct VkPhysMemProps2_64, props) == 16, "props2_off");
typedef void (*PFN_getMemProps)(VkPhysicalDevice, struct VkPhysMemProps64*);
typedef void (*PFN_getMemProps2)(VkPhysicalDevice, struct VkPhysMemProps2_64*);
static PFN_getMemProps  g_real_get_mem_props  = NULL;
static PFN_getMemProps2 g_real_get_mem_props2 = NULL;

static volatile uint64_t g_vk_live_bytes;
static void clamp_vk_heaps(struct VkPhysMemProps64* mp, void* pNext) {
    const uint64_t maxHeap = 2560ULL << 20;
    const uint64_t maxBdg  = 1792ULL << 20;
    if (mp) {
        uint32_t n = mp->heapCnt <= 0x10u ? mp->heapCnt : 0x10u;
        for (uint32_t i = 0; i < n; i++) {
            if ((mp->heaps + i)->size > maxHeap) (mp->heaps + i)->size = maxHeap;
        }
    }
    struct VkBaseHeader* cur = (struct VkBaseHeader*)pNext;
    while (cur) {
        if (cur->sType == 1000237000) {
            struct VkMemBudgetEXT64* b = (struct VkMemBudgetEXT64*)cur;
            uint64_t _live = __atomic_load_n(&g_vk_live_bytes, __ATOMIC_RELAXED); for (int i = 0; i < 0x10; i++) { if (*(b->heapBudget + i) > maxBdg) *(b->heapBudget + i) = maxBdg; if (*(b->heapBudget + i) > 0 && *(b->heapUsage + i) < _live) *(b->heapUsage + i) = _live; }
        }
        cur = (struct VkBaseHeader*)cur->pNext;
    }
}
static void shim_vkGetPhysicalDeviceMemoryProperties(VkPhysicalDevice pd, struct VkPhysMemProps64* pMP) {
    if (!g_real_get_mem_props || !pMP) return;
    g_real_get_mem_props(pd, pMP);
    clamp_vk_heaps(pMP, NULL);
}
typedef struct { uint32_t sType; const void *pNext; uint64_t allocationSize; uint32_t memoryTypeIndex; } AkVkMemAI;
typedef VkResult (*PFN_akAllocMem)(VkDevice, const AkVkMemAI *, const void *, VkHandle64 *);
typedef void     (*PFN_akFreeMem)(VkDevice, VkHandle64, const void *);
static PFN_akAllocMem g_real_alloc_mem = NULL;
static PFN_akFreeMem  g_real_free_mem  = NULL;
static volatile uint64_t g_vk_live_bytes = 0;
static volatile uint64_t g_vk_peak_bytes = 0;
static volatile uint64_t g_vk_alloc_cnt  = 0;
static pthread_mutex_t g_vk_mem_mu = PTHREAD_MUTEX_INITIALIZER;
static struct { uint64_t h; uint64_t sz; } g_vk_mem_tbl[0x4000];
static void ak_log_vram_stat(void) {
    uint64_t n = __atomic_fetch_add(&g_vk_alloc_cnt, 1u, __ATOMIC_RELAXED);
    if ((n & 0x3Fu) != 0u) return;
    FILE *f = fopen("/sdcard/Download/ak_vram_live.txt", "w");
    if (f) {
        fprintf(f, "VRAM_Live=%lluMB VRAM_Peak=%lluMB Ops=%llu",
            (unsigned long long)(__atomic_load_n(&g_vk_live_bytes, __ATOMIC_RELAXED) >> 20),
            (unsigned long long)(__atomic_load_n(&g_vk_peak_bytes, __ATOMIC_RELAXED) >> 20),
            (unsigned long long)n);
        fclose(f);
    }
}
static VkResult ak_mirage_vkAllocateMemory(VkDevice dev, const AkVkMemAI *pAI, const void *pAlloc, VkHandle64 *pMem) {
    VkResult r = g_real_alloc_mem ? g_real_alloc_mem(dev, pAI, pAlloc, pMem) : -1;
    if (r == 0 && pAI && pMem && *pMem) {
        uint64_t h = (uint64_t)(*pMem), sz = pAI->allocationSize;
        pthread_mutex_lock(&g_vk_mem_mu);
        uint32_t ix = (uint32_t)((h * 11400714819323198485ULL) >> 50) & 0x3FFFu;
        for (uint32_t k = 0; k < 0x100u; k++) {
            uint32_t s = (ix + k) & 0x3FFFu;
            if ((g_vk_mem_tbl + s)->h == 0u || (g_vk_mem_tbl + s)->h == h) {
                (g_vk_mem_tbl + s)->h = h; (g_vk_mem_tbl + s)->sz = sz; break;
            }
        }
        pthread_mutex_unlock(&g_vk_mem_mu);
        uint64_t lv = __atomic_add_fetch(&g_vk_live_bytes, sz, __ATOMIC_RELAXED);
        uint64_t pk = __atomic_load_n(&g_vk_peak_bytes, __ATOMIC_RELAXED);
        if (lv > pk) __atomic_store_n(&g_vk_peak_bytes, lv, __ATOMIC_RELAXED);
        ak_log_vram_stat();
    }
    return r;
}
static void ak_mirage_vkFreeMemory(VkDevice dev, VkHandle64 mem, const void *pAlloc) {
    if (mem) {
        uint64_t h = (uint64_t)mem, sz = 0;
        pthread_mutex_lock(&g_vk_mem_mu);
        uint32_t ix = (uint32_t)((h * 11400714819323198485ULL) >> 50) & 0x3FFFu;
        for (uint32_t k = 0; k < 0x100u; k++) {
            uint32_t s = (ix + k) & 0x3FFFu;
            if ((g_vk_mem_tbl + s)->h == h) { sz = (g_vk_mem_tbl + s)->sz; (g_vk_mem_tbl + s)->h = 0u; (g_vk_mem_tbl + s)->sz = 0u; break; }
        }
        pthread_mutex_unlock(&g_vk_mem_mu);
        if (sz > 0) {
            uint64_t cur = __atomic_load_n(&g_vk_live_bytes, __ATOMIC_RELAXED);
            __atomic_store_n(&g_vk_live_bytes, cur > sz ? (cur - sz) : 0u, __ATOMIC_RELAXED);
            ak_log_vram_stat();
        }
    }
    if (g_real_free_mem) g_real_free_mem(dev, mem, pAlloc);
}
static void shim_vkGetPhysicalDeviceMemoryProperties2(VkPhysicalDevice pd, struct VkPhysMemProps2_64* pMP2) {
    if (!g_real_get_mem_props2 || !pMP2) return;
    g_real_get_mem_props2(pd, pMP2);
    clamp_vk_heaps(&pMP2->props, pMP2->pNext);
}

static PFN_getProps2 g_real_get_props2 = NULL;
static PFN_getFeat g_real_get_feat = NULL;
static PFN_getFeat2 g_real_get_feat2 = NULL;
static PFN_enumDevExt g_real_enum_ext = NULL;
static PFN_getSurfCaps g_real_surf_caps = NULL;
static PFN_getSurfCaps2 g_real_surf_caps2 = NULL;
static PFN_createDev g_real_create_dev = NULL;
static PFN_gdpa g_real_gdpa = NULL;
static PFN_createSM g_real_create_sm = NULL;
static PFN_destroySM g_real_destroy_sm = NULL;
static PFN_createGfxP g_real_create_gfxp = NULL;
static PFN_createCompP g_real_create_compp = NULL;
static PFN_createBuf g_real_create_buf = NULL;
static PFN_getDevBufReq g_real_get_dev_buf_req = NULL;
static PFN_createBufV g_real_create_bufv = NULL;
static PFN_createImg g_real_create_img = NULL;
static PFN_destroyImg g_real_destroy_img = NULL;
static PFN_createSamp g_real_create_samp = NULL;
static PFN_getImgLayout g_real_get_img_layout = NULL;
static PFN_cmdBindIB g_real_bind_ib = NULL;
static PFN_cmdBeginQuery g_real_begin_query = NULL;
static PFN_createSwap g_real_create_swap = NULL;
static PFN_acquireImg g_real_acquire = NULL;
static PFN_acquireImg2 g_real_acquire2 = NULL;
static PFN_queuePresent g_real_present = NULL;
static PFN_cmdBindDS g_real_bind_ds = NULL;
static PFN_cmdPushConst g_real_push_const = NULL;
static PFN_cmdPushDS g_real_push_ds = NULL;
static PFN_cmdPushDSTempl g_real_push_ds_templ = NULL;

static int g_is_turnip = 1;
static int g_native_maint5 = 1;
static int g_native_maint6 = 1;
static int g_native_nscm = 1;
static int g_logged_present = 0;
static int g_logged_pipe_ok = 0;

static int check_is_turnip(VkPhysicalDevice pd) {
    if (!g_real_get_props || !pd) return 0;
    struct VkPhysDevPropsPrefix pr; memset(&pr, 0, sizeof(pr));
    g_real_get_props(pd, &pr);
    return (strstr(pr.deviceName, "Turnip") != NULL || strstr(pr.deviceName, "turnip") != NULL) ? 1 : 0;
}
static int list_has_ext(const struct VkExtProps* arr, uint32_t cnt, const char* name) {
    for (uint32_t i = 0; i < cnt; i++) if (!strcmp((arr + i)->extensionName, name)) return 1;
    return 0;
}
static void list_add_ext(struct VkExtProps* arr, uint32_t* pCnt, const char* name, uint32_t ver) {
    if (*pCnt >= MAX_EXTS || list_has_ext(arr, *pCnt, name)) return;
    struct VkExtProps* dst = arr + (*pCnt);
    memset(dst, 0, sizeof(*dst));
    strncpy(dst->extensionName, name, EXT_NAME_SZ - 1);
    dst->specVersion = ver;
    (*pCnt)++;
}

static VkResult shim_vkGetPhysicalDeviceSurfaceCapabilitiesKHR(VkPhysicalDevice pd, VkHandle64 surf, struct VkSurfCaps* pCaps) {
    if (!g_real_surf_caps) return -1;
    VkResult r = g_real_surf_caps(pd, surf, pCaps);
    if (r == 0 && pCaps && (pCaps->supTrans & 1u)) pCaps->curTrans = 1u;
    return r;
}
static VkResult shim_vkGetPhysicalDeviceSurfaceCapabilities2KHR(VkPhysicalDevice pd, const void* pInfo, struct VkSurfCaps2* pCaps2) {
    if (!g_real_surf_caps2) return -1;
    VkResult r = g_real_surf_caps2(pd, pInfo, pCaps2);
    if (r == 0 && pCaps2 && (pCaps2->caps.supTrans & 1u)) pCaps2->caps.curTrans = 1u;
    return r;
}

static VkResult shim_vkEnumerateDeviceExtensionProperties(
    VkPhysicalDevice pd, const char* pLayerName, uint32_t* pCount, struct VkExtProps* pProps) {
    if (!g_real_enum_ext) return -1;
    if (pLayerName && *pLayerName) return g_real_enum_ext(pd, pLayerName, pCount, pProps);
    uint32_t rawCnt = 0;
    VkResult vr = g_real_enum_ext(pd, NULL, &rawCnt, NULL);
    if (vr < 0 || !pCount) return vr;
    if (rawCnt > MAX_EXTS - 16) rawCnt = MAX_EXTS - 16;
    struct VkExtProps* raw = (struct VkExtProps*)calloc(MAX_EXTS, sizeof(struct VkExtProps));
    struct VkExtProps* out = (struct VkExtProps*)calloc(MAX_EXTS, sizeof(struct VkExtProps));
    if (!raw || !out) { free(raw); free(out); return -2; }
    if (rawCnt > 0) g_real_enum_ext(pd, NULL, &rawCnt, raw);
    int turnip = check_is_turnip(pd);
    uint32_t outCnt = 0;
    for (uint32_t i = 0; i < rawCnt; i++) {
        const char* nm = (raw + i)->extensionName;
        if (!turnip) {
            if (!strcmp(nm, "VK_EXT_graphics_pipeline_library") || !strcmp(nm, "VK_KHR_pipeline_library") || !strcmp(nm, "VK_EXT_shader_object") || !strcmp(nm, "VK_KHR_shader_subgroup_uniform_control_flow")) continue;
        }
        *(out + outCnt++) = *(raw + i);
    }
    list_add_ext(out, &outCnt, "VK_KHR_load_store_op_none", 1);
    list_add_ext(out, &outCnt, "VK_KHR_maintenance5", 1);
    list_add_ext(out, &outCnt, "VK_KHR_maintenance6", 1);
    list_add_ext(out, &outCnt, "VK_EXT_non_seamless_cube_map", 1);
    VkResult ret = 0;
    if (!pProps) { *pCount = outCnt; } else {
        uint32_t n = (*pCount < outCnt) ? *pCount : outCnt;
        if (n > 0) memcpy(pProps, out, n * sizeof(struct VkExtProps));
        *pCount = n;
        if (n < outCnt) ret = 5;
    }
    free(raw); free(out);
    return ret;
}

static void shim_vkGetPhysicalDeviceProperties2(VkPhysicalDevice pd, void* pProps2) {
    if (!g_real_get_props2 || !pProps2) return;
    g_real_get_props2(pd, pProps2);
    struct VkBaseHeader* cur = (struct VkBaseHeader*)pProps2;
    while (cur) {
        if (cur->sType == 1000470001) {
            struct VkMaint5Props* m5 = (struct VkMaint5Props*)cur;
            m5->dsSwizzleOne = 1u; m5->polyPtSize = 1u;
        } else if (cur->sType == 1000545001) {
            struct VkMaint6Props* m6 = (struct VkMaint6Props*)cur;
            if (m6->maxCombinedImgSamplerDescCnt == 0) m6->maxCombinedImgSamplerDescCnt = 1u;
            m6->blockTexelMultiLayer = 1u;
        }
        cur = (struct VkBaseHeader*)cur->pNext;
    }
}

static void shim_vkGetPhysicalDeviceFeatures2(VkPhysicalDevice pd, void* pFeat2) {
    if (!g_real_get_feat2 || !pFeat2) return;
    g_real_get_feat2(pd, pFeat2);
    int turnip = check_is_turnip(pd);
    struct VkBaseHeader* cur = (struct VkBaseHeader*)pFeat2;
    while (cur) {
        int32_t st = cur->sType;
        if (st == 1000323000 && !turnip) { ((struct VkOneBool*)cur)->enabled = 0u; } else if (st == 1000470000 || st == 1000545000 || st == 1000422000) {
            ((struct VkOneBool*)cur)->enabled = 1u;
        } else if (st == 1000286000 && !turnip) {
            struct VkRob2* r = (struct VkRob2*)cur; *(r->b + 0) = 1u; *(r->b + 2) = 1u;
        }
        cur = (struct VkBaseHeader*)cur->pNext;
    }
}
static void mask_bools(VkBool32* dst, const VkBool32* sup, int cnt) {
    for (int i = 0; i < cnt; i++) *(dst + i) = (*(dst + i) && *(sup + i)) ? 1u : 0u;
}

static VkResult shim_vkCreateDevice(
    VkPhysicalDevice pd, const struct VkDevCreateInfo* pCI, const void* pAlloc, VkDevice* pDev) {
    if (!g_real_create_dev || !pCI) return -1;
    if (!g_segv_hooked) {
        g_segv_hooked = 1;
        struct sigaction sa; memset(&sa, 0, sizeof(sa));
        sa.sa_sigaction = vk_segv_handler; sa.sa_flags = SA_SIGINFO;
        sigaction(SIGSEGV, &sa, &g_prev_segv);
    }
    struct VkPhysDevPropsPrefix pr; memset(&pr, 0, sizeof(pr));
    if (g_real_get_props) g_real_get_props(pd, &pr);
    g_is_turnip = check_is_turnip(pd);

    uint32_t supCnt = 0;
    struct VkExtProps* sup = (struct VkExtProps*)calloc(MAX_EXTS, sizeof(struct VkExtProps));
    if (sup && g_real_enum_ext && g_real_enum_ext(pd, NULL, &supCnt, NULL) == 0 && supCnt > 0) {
        if (supCnt > MAX_EXTS) supCnt = MAX_EXTS;
        g_real_enum_ext(pd, NULL, &supCnt, sup);
    }
        g_native_maint5 = 0;
    g_native_maint6 = sup ? list_has_ext(sup, supCnt, "VK_KHR_maintenance6") : 0;
    int has_khr_ls  = sup ? list_has_ext(sup, supCnt, "VK_KHR_load_store_op_none") : 0;
    int has_ext_ls  = sup ? list_has_ext(sup, supCnt, "VK_EXT_load_store_op_none") : 0;
    g_native_nscm   = sup ? list_has_ext(sup, supCnt, "VK_EXT_non_seamless_cube_map") : 0;
    int has_rob2    = sup ? list_has_ext(sup, supCnt, "VK_EXT_robustness2") : 0;
    int has_cbc     = sup ? list_has_ext(sup, supCnt, "VK_EXT_custom_border_color") : 0;
    int has_dce     = sup ? list_has_ext(sup, supCnt, "VK_EXT_depth_clip_enable") : 0;
    int has_ext_vad = sup ? list_has_ext(sup, supCnt, "VK_EXT_vertex_attribute_divisor") : 0;
    int has_khr_vad = sup ? list_has_ext(sup, supCnt, "VK_KHR_vertex_attribute_divisor") : 0;

    const char** kept = (const char**)calloc(MAX_EXTS, sizeof(const char*));
    uint32_t keptCnt = 0;
    for (uint32_t i = 0; i < pCI->enabledExtensionCount && keptCnt < MAX_EXTS - 4; i++) {
        const char* req = *(pCI->ppEnabledExtensionNames + i);
        if (!req) continue;
        if (!g_is_turnip && !strcmp(req, "VK_KHR_shader_subgroup_uniform_control_flow")) continue;
        if (!g_is_turnip && (!strcmp(req, "VK_EXT_graphics_pipeline_library") || !strcmp(req, "VK_KHR_pipeline_library") || !strcmp(req, "VK_EXT_shader_object"))) continue;
        if (!strcmp(req, "VK_KHR_load_store_op_none") && !has_khr_ls && has_ext_ls) req = "VK_EXT_load_store_op_none";
        if (!strcmp(req, "VK_KHR_vertex_attribute_divisor") && !has_khr_vad && has_ext_vad) req = "VK_EXT_vertex_attribute_divisor";
        if (supCnt == 0 || list_has_ext(sup, supCnt, req)) {
            int dup = 0;
            for (uint32_t k = 0; k < keptCnt; k++) if (!strcmp(*(kept + k), req)) { dup = 1; break; }
            if (!dup) *(kept + keptCnt++) = req;
        }
    }
    struct VkDevCreateInfo ci = *pCI;
    ci.enabledExtensionCount = keptCnt;
    ci.ppEnabledExtensionNames = keptCnt ? kept : NULL;

    struct VkFeat10 sup10, safe10;
    memset(&sup10, 0, sizeof(sup10));
    if (g_real_get_feat) g_real_get_feat(pd, &sup10);
    if (!g_is_turnip && ci.pEnabledFeatures) {
        safe10 = *ci.pEnabledFeatures;
        mask_bools(safe10.b, sup10.b, FEAT10_CNT);
        ci.pEnabledFeatures = &safe10;
    }

    uint8_t* clonePool = (uint8_t*)calloc(MAX_CLONES, CLONE_BUF_SZ);
    int cloneCnt = 0;
    if (!g_is_turnip && clonePool && g_real_get_feat2 && ci.pNext) {
        const struct VkBaseHeader* src = (const struct VkBaseHeader*)ci.pNext;
        while (src && cloneCnt < MAX_CLONES) {
            int32_t st = src->sType;
            size_t nsz = 0;
            if (st == 1000059000) nsz = sizeof(struct VkFeat2);
            else if (st == 49) nsz = sizeof(struct VkFeat11);
            else if (st == 51) nsz = sizeof(struct VkFeat12);
            else if (st == 53) nsz = sizeof(struct VkFeat13);
            else if (st == 1000286000 && has_rob2) nsz = sizeof(struct VkRob2);
            else if (st == 1000287002 && has_cbc) nsz = sizeof(struct VkCbc);
            else if (st == 1000411000 || st == 1000028000) nsz = sizeof(struct VkCbc);
            else if (st == 1000259000) nsz = sizeof(struct VkLine6);
            else if (st == 1000102000 || st == 1000462000 || st == 1000275000 || (st == 1000422000 && g_native_nscm)) nsz = sizeof(struct VkOneBool);
            else if ((st == 1000190002 && has_ext_vad) || (st == 1000525002 && (has_khr_vad || has_ext_vad))) nsz = sizeof(struct VkVad);
            else if ((st == 1000470000 && g_native_maint5) || (st == 1000545000 && g_native_maint6) || (st == 1000422000 && g_native_nscm) || (st == 1000102000 && has_dce)) nsz = sizeof(struct VkOneBool);
            if (nsz > 0 && nsz <= CLONE_BUF_SZ) {
                uint8_t* slot = clonePool + (cloneCnt * CLONE_BUF_SZ);
                memcpy(slot, src, nsz);
                struct VkBaseHeader* dst = (struct VkBaseHeader*)slot;
                dst->pNext = NULL;
                if (st == 1000525002 && !has_khr_vad && has_ext_vad) dst->sType = 1000190002;
                if (st == 1000059000) mask_bools(((struct VkFeat2*)dst)->f.b, sup10.b, FEAT10_CNT);
                else if (st == 49) { struct VkFeat11 q; memset(&q, 0, sizeof(q)); q.sType = 49; struct VkFeat2 h; memset(&h, 0, sizeof(h)); h.sType = 1000059000; h.pNext = &q; g_real_get_feat2(pd, &h); mask_bools(((struct VkFeat11*)dst)->b, q.b, FEAT11_CNT); }
                else if (st == 51) { struct VkFeat12 q; memset(&q, 0, sizeof(q)); q.sType = 51; struct VkFeat2 h; memset(&h, 0, sizeof(h)); h.sType = 1000059000; h.pNext = &q; g_real_get_feat2(pd, &h); mask_bools(((struct VkFeat12*)dst)->b, q.b, FEAT12_CNT); }
                else if (st == 53) { struct VkFeat13 q; memset(&q, 0, sizeof(q)); q.sType = 53; struct VkFeat2 h; memset(&h, 0, sizeof(h)); h.sType = 1000059000; h.pNext = &q; g_real_get_feat2(pd, &h); mask_bools(((struct VkFeat13*)dst)->b, q.b, FEAT13_CNT); }
                else if (st == 1000286000) { struct VkRob2 q; memset(&q, 0, sizeof(q)); q.sType = 1000286000; struct VkFeat2 h; memset(&h, 0, sizeof(h)); h.sType = 1000059000; h.pNext = &q; g_real_get_feat2(pd, &h); mask_bools(((struct VkRob2*)dst)->b, q.b, ROB2_CNT); }
                else if (st == 1000287002 || st == 1000411000 || st == 1000028000) { struct VkCbc q; memset(&q, 0, sizeof(q)); q.sType = st; struct VkFeat2 h; memset(&h, 0, sizeof(h)); h.sType = 1000059000; h.pNext = &q; g_real_get_feat2(pd, &h); mask_bools(((struct VkCbc*)dst)->b, q.b, CBC_CNT); }
                else if (st == 1000259000) { struct VkLine6 q; memset(&q, 0, sizeof(q)); q.sType = st; struct VkFeat2 h; memset(&h, 0, sizeof(h)); h.sType = 1000059000; h.pNext = &q; g_real_get_feat2(pd, &h); mask_bools(&((struct VkLine6*)dst)->b0, &q.b0, 6); }
                else if (dst->sType == 1000190002 || dst->sType == 1000525002) { struct VkVad q; memset(&q, 0, sizeof(q)); q.sType = dst->sType; struct VkFeat2 h; memset(&h, 0, sizeof(h)); h.sType = 1000059000; h.pNext = &q; g_real_get_feat2(pd, &h); mask_bools(((struct VkVad*)dst)->b, q.b, VAD_CNT); }
                else { struct VkOneBool q; memset(&q, 0, sizeof(q)); q.sType = dst->sType; struct VkFeat2 h; memset(&h, 0, sizeof(h)); h.sType = 1000059000; h.pNext = &q; g_real_get_feat2(pd, &h); mask_bools(&((struct VkOneBool*)dst)->enabled, &q.enabled, 1); }
                cloneCnt++;
            }
            src = (const struct VkBaseHeader*)src->pNext;
        }
        if (cloneCnt > 0) {
            for (int i = 0; i + 1 < cloneCnt; i++) ((struct VkBaseHeader*)(clonePool + i * CLONE_BUF_SZ))->pNext = clonePool + (i + 1) * CLONE_BUF_SZ;
            ci.pNext = clonePool;
        } else ci.pNext = NULL;
    }
    VkResult res = g_real_create_dev(pd, &ci, pAlloc, pDev);
    refresh_mutex_got_guard(1);
    vk_log("vkCreateDevice gpu='%s' turnip=%d m5=%d awFlags=0x%x exts=%u -> res=%d",
        pr.deviceName, g_is_turnip, g_native_maint5, get_aw_flags(), keptCnt, (int)res);
    free(clonePool); free(kept); free(sup);

    if (res == 0 && pDev && *pDev && g_real_gdpa) {
        VkDevice dev = *pDev;
        g_real_create_sm       = (PFN_createSM)g_real_gdpa(dev, "vkCreateShaderModule");
        g_real_destroy_sm      = (PFN_destroySM)g_real_gdpa(dev, "vkDestroyShaderModule");
        g_real_create_gfxp     = (PFN_createGfxP)g_real_gdpa(dev, "vkCreateGraphicsPipelines");
        g_real_create_compp    = (PFN_createCompP)g_real_gdpa(dev, "vkCreateComputePipelines");
        g_real_create_buf      = (PFN_createBuf)g_real_gdpa(dev, "vkCreateBuffer");
        g_real_alloc_mem       = (PFN_akAllocMem)g_real_gdpa(dev, "vkAllocateMemory");
        g_real_free_mem        = (PFN_akFreeMem)g_real_gdpa(dev, "vkFreeMemory");
        g_real_get_dev_buf_req = (PFN_getDevBufReq)g_real_gdpa(dev, "vkGetDeviceBufferMemoryRequirements");
        if (!g_real_get_dev_buf_req) g_real_get_dev_buf_req = (PFN_getDevBufReq)g_real_gdpa(dev, "vkGetDeviceBufferMemoryRequirementsKHR");
        g_real_create_bufv     = (PFN_createBufV)g_real_gdpa(dev, "vkCreateBufferView");
        g_real_create_img      = (PFN_createImg)g_real_gdpa(dev, "vkCreateImage");
        g_real_destroy_img     = (PFN_destroyImg)g_real_gdpa(dev, "vkDestroyImage");
        g_real_create_samp     = (PFN_createSamp)g_real_gdpa(dev, "vkCreateSampler");
        g_real_get_img_layout  = (PFN_getImgLayout)g_real_gdpa(dev, "vkGetImageSubresourceLayout");
        g_real_bind_ib         = (PFN_cmdBindIB)g_real_gdpa(dev, "vkCmdBindIndexBuffer");
        g_real_begin_query     = (PFN_cmdBeginQuery)g_real_gdpa(dev, "vkCmdBeginQuery");
        g_real_create_swap     = (PFN_createSwap)g_real_gdpa(dev, "vkCreateSwapchainKHR");
        g_real_acquire         = (PFN_acquireImg)g_real_gdpa(dev, "vkAcquireNextImageKHR");
        g_real_acquire2        = (PFN_acquireImg2)g_real_gdpa(dev, "vkAcquireNextImage2KHR");
        g_real_present         = (PFN_queuePresent)g_real_gdpa(dev, "vkQueuePresentKHR");
        g_real_destroy_swap         = (PFN_vkDestroySwapchainKHR_t)g_real_gdpa(dev, "vkDestroySwapchainKHR");
        ak_sv_on_device(pd, dev, (void*)g_real_gdpa);
        g_real_bind_ds         = (PFN_cmdBindDS)g_real_gdpa(dev, "vkCmdBindDescriptorSets");
        g_real_push_const      = (PFN_cmdPushConst)g_real_gdpa(dev, "vkCmdPushConstants");
        g_real_push_ds         = (PFN_cmdPushDS)g_real_gdpa(dev, "vkCmdPushDescriptorSetKHR");
        g_real_push_ds_templ   = (PFN_cmdPushDSTempl)g_real_gdpa(dev, "vkCmdPushDescriptorSetWithTemplateKHR");
    }
    return res;
}

static VkResult shim_vkCreateShaderModule(VkDevice dev, const struct VkShaderModCI* pCI, const void* pAlloc, VkHandle64* pMod) {
    if (!g_real_create_sm || !pCI) return -1;
    ak_pw_notify_shader(1u); size_t fp16Sz = 0;
    uint32_t* fp16Code = inject_fp16_spirv(pCI->pCode, pCI->codeSize, &fp16Sz);
    if (fp16Code) {
        struct VkShaderModCI mci = *pCI;
        mci.pCode = fp16Code; mci.codeSize = fp16Sz;
        VkResult r = g_real_create_sm(dev, &mci, pAlloc, pMod);
        free(fp16Code);
        if (r == 0) return 0;
    }
    size_t sanSz = 0; uint32_t* san = sanitize_qcom_spv(pCI->pCode, pCI->codeSize, &sanSz, g_is_turnip);
    if (san) { struct VkShaderModCI sci = *pCI; sci.pNext = NULL; sci.pCode = san; sci.codeSize = sanSz; VkResult sr = g_real_create_sm(dev, &sci, pAlloc, pMod); free(san); return sr; }
    return g_real_create_sm(dev, pCI, pAlloc, pMod);
}

static void shim_vkCmdBeginQuery(VkCommandBuffer cmd, VkHandle64 pool, uint32_t query, uint32_t flags) {
    if (!g_real_begin_query) return;
    if (get_aw_flags() & 4u) flags &= ~1u;
    g_real_begin_query(cmd, pool, query, flags);
}

static const struct VkShaderModCI* find_inline_sm(const void* pNext) {
    const struct VkBaseHeader* c = (const struct VkBaseHeader*)pNext;
    while (c) { if (c->sType == 16) return (const struct VkShaderModCI*)c; c = (const struct VkBaseHeader*)c->pNext; }
    return NULL;
}
static const void* strip_sType_chain(const void* pNext, int32_t dropType, uint32_t* outFlags32, uint64_t* scratch64) {
    const struct VkBaseHeader* c = (const struct VkBaseHeader*)pNext;
    while (c) {
        if (c->sType == dropType && outFlags32) *outFlags32 |= (uint32_t)((const struct VkFlags64Node*)c)->flags64;
        c = (const struct VkBaseHeader*)c->pNext;
    }
    const struct VkBaseHeader* head = (const struct VkBaseHeader*)pNext;
    while (head && head->sType == dropType) head = (const struct VkBaseHeader*)head->pNext;
    if (head && head->pNext && ((const struct VkBaseHeader*)head->pNext)->sType == dropType && scratch64) {
        memcpy(scratch64, head, SCRATCH_QWORDS * sizeof(uint64_t));
        ((struct VkBaseHeader*)scratch64)->pNext = ((const struct VkBaseHeader*)head->pNext)->pNext;
        return scratch64;
    }
    return head;
}

struct VkPipeRendV8 { int32_t sType; const void* pNext; uint32_t viewMask, colorCount; const int32_t* pColorFormats; int32_t depthFormat, stencilFormat; };
struct VkPLCI_Empty { int32_t sType; const void* pNext; uint32_t flags, setCnt; const void* pSets; uint32_t pcCnt; const void* pPC; };
struct VkVI_Empty { int32_t sType; const void* pNext; uint32_t flags, bCnt; const void* pB; uint32_t aCnt; const void* pA; };
typedef VkResult (*PFN_createPL)(VkDevice, const void*, const void*, VkHandle64*);
static int g_v8_pipe_ok = 0;
static int g_v8_bisected = 0;

static void run_live_bisect(VkDevice dev, const struct VkGfxPipeCI* origCI) {
    if (g_v8_bisected || !g_real_create_sm || !g_real_create_gfxp || !g_real_gdpa) return;
    g_v8_bisected = 1;
    VkHandle64 realVS = 0, realFS = 0;
    for (uint32_t s = 0; s < origCI->stageCount && origCI->pStages; s++) {
        const struct VkStageCI* st = origCI->pStages + s;
        const struct VkShaderModCI* sm = find_inline_sm(st->pNext);
        if (sm && sm->pCode && sm->codeSize > 0) {
            const char* dp = (st->stage == 1u) ? "/sdcard/Download/fail_vs.spv" : ((st->stage == 16u) ? "/sdcard/Download/fail_fs.spv" : "/sdcard/Download/fail_other.spv");
            FILE* fp = fopen(dp, "wb"); if (fp) { fwrite(sm->pCode, 1, sm->codeSize, fp); fclose(fp); }
            struct VkShaderModCI csm = *sm; csm.pNext = NULL;
            VkHandle64 m = 0; VkResult mr = g_real_create_sm(dev, &csm, NULL, &m);
            vk_log("BISECT createSM stage=%u sz=%zu -> r=%d mod=0x%llx", st->stage, sm->codeSize, (int)mr, (unsigned long long)m);
            if (st->stage == 1u) realVS = m; else if (st->stage == 16u) realFS = m;
        }
    }
    uint32_t* dv = (uint32_t*)calloc(64, 4); uint32_t* df = (uint32_t*)calloc(32, 4);
    if (!dv || !df) { free(dv); free(df); return; }
    *(dv+0)=0x07230203u; *(dv+1)=0x00010600u; *(dv+3)=12u; *(dv+5)=0x00020011u; *(dv+6)=1u;
    *(dv+7)=0x0003000eu; *(dv+9)=1u; *(dv+10)=0x0006000fu; *(dv+12)=4u; *(dv+13)=0x6e69616du; *(dv+15)=9u;
    *(dv+16)=0x00040047u; *(dv+17)=9u; *(dv+18)=11u; *(dv+20)=0x00020013u; *(dv+21)=2u;
    *(dv+22)=0x00030021u; *(dv+23)=3u; *(dv+24)=2u; *(dv+25)=0x00030016u; *(dv+26)=6u; *(dv+27)=32u;
    *(dv+28)=0x00040017u; *(dv+29)=7u; *(dv+30)=6u; *(dv+31)=4u; *(dv+32)=0x00040020u; *(dv+33)=8u; *(dv+34)=3u; *(dv+35)=7u;
    *(dv+36)=0x0004003bu; *(dv+37)=8u; *(dv+38)=9u; *(dv+39)=3u; *(dv+40)=0x0004002bu; *(dv+41)=6u; *(dv+42)=10u; *(dv+43)=0u;
    *(dv+44)=0x0007002cu; *(dv+45)=7u; *(dv+46)=11u; *(dv+47)=10u; *(dv+48)=10u; *(dv+49)=10u; *(dv+50)=10u;
    *(dv+51)=0x00050036u; *(dv+52)=2u; *(dv+53)=4u; *(dv+54)=0u; *(dv+55)=3u; *(dv+56)=0x000200f8u; *(dv+57)=5u;
    *(dv+58)=0x0003003eu; *(dv+59)=9u; *(dv+60)=11u; *(dv+61)=0x000100fdu; *(dv+62)=0x00010038u;
    *(df+0)=0x07230203u; *(df+1)=0x00010600u; *(df+3)=6u; *(df+5)=0x00020011u; *(df+6)=1u;
    *(df+7)=0x0003000eu; *(df+9)=1u; *(df+10)=0x0005000fu; *(df+11)=4u; *(df+12)=4u; *(df+13)=0x6e69616du; *(df+14)=0u;
    *(df+15)=0x00030010u; *(df+16)=4u; *(df+17)=7u; *(df+18)=0x00020013u; *(df+19)=2u;
    *(df+20)=0x00030021u; *(df+21)=3u; *(df+22)=2u; *(df+23)=0x00050036u; *(df+24)=2u;
    *(df+25)=4u; *(df+26)=0u; *(df+27)=3u; *(df+28)=0x000200f8u; *(df+29)=5u; *(df+30)=0x000100fdu; *(df+31)=0x00010038u;
    struct VkShaderModCI mv = {16, NULL, 0, 63 * 4, dv}, mf = {16, NULL, 0, 32 * 4, df};
    VkHandle64 dmV = 0, dmF = 0; g_real_create_sm(dev, &mv, NULL, &dmV); g_real_create_sm(dev, &mf, NULL, &dmF);
    free(dv); free(df);
    PFN_createPL cpl = (PFN_createPL)g_real_gdpa(dev, "vkCreatePipelineLayout");
    VkHandle64 empPL = 0; struct VkPLCI_Empty plci = {30, NULL, 0, 0, NULL, 0, NULL};
    if (cpl) cpl(dev, &plci, NULL, &empPL);
    struct VkPipeRendV8 rc; memset(&rc, 0, sizeof(rc));
    const struct VkBaseHeader* c = (const struct VkBaseHeader*)origCI->pNext;
    while (c) { if (c->sType == 1000044002) { rc = *(const struct VkPipeRendV8*)c; rc.pNext = NULL; break; } c = (const struct VkBaseHeader*)c->pNext; }
    struct VkVI_Empty evi = {19, NULL, 0, 0, NULL, 0, NULL};
    struct VkStageCI* pair = (struct VkStageCI*)calloc(2, sizeof(struct VkStageCI));
    (pair+0)->sType = 18; (pair+0)->stage = 1u; (pair+0)->module = dmV; (pair+0)->pName = "main";
    (pair+1)->sType = 18; (pair+1)->stage = 16u; (pair+1)->module = dmF; (pair+1)->pName = "main";
    struct VkGfxPipeCI tci = *origCI; tci.flags = 0; tci.pNext = &rc; tci.stageCount = 2; tci.pStages = pair;
    VkHandle64 outP = 0;
    tci.pVertexInput = &evi; tci.layout = empPL; int r_base = (int)g_real_create_gfxp(dev, 0, 1u, &tci, NULL, &outP);
    outP = 0; tci.layout = origCI->layout; int r_lay = (int)g_real_create_gfxp(dev, 0, 1u, &tci, NULL, &outP);
    outP = 0; tci.pVertexInput = origCI->pVertexInput; (pair+0)->module = realVS ? realVS : dmV; (pair+1)->module = dmF; int r_vs = (int)g_real_create_gfxp(dev, 0, 1u, &tci, NULL, &outP);
    outP = 0; tci.pVertexInput = &evi; (pair+0)->module = dmV; (pair+1)->module = realFS ? realFS : dmF; int r_fs = (int)g_real_create_gfxp(dev, 0, 1u, &tci, NULL, &outP);
    outP = 0; tci.pVertexInput = origCI->pVertexInput; (pair+0)->module = realVS ? realVS : dmV; (pair+1)->module = realFS ? realFS : dmF; int r_nospec = (int)g_real_create_gfxp(dev, 0, 1u, &tci, NULL, &outP);
    vk_log("BISECT RESULT: base=%d lay=%d realVS=%d realFS=%d noSpec=%d", r_base, r_lay, r_vs, r_fs, r_nospec);
    free(pair);
}

static VkResult build_one_gfx_pipe(VkDevice dev, VkHandle64 cache, const struct VkGfxPipeCI* srcCI, const void* pAlloc, VkHandle64* outPipe, int allowFp16, int fixDs) {
    struct VkGfxPipeCI ci = *srcCI; struct VkPipeRendV8 rc;
    if (!g_native_maint5) {
        ci.flags &= 0x00007FFFu;
        const struct VkBaseHeader* c = (const struct VkBaseHeader*)ci.pNext; const struct VkPipeRendV8* fr = NULL;
        while (c) { if (c->sType == 1000044002) { fr = (const struct VkPipeRendV8*)c; break; } c = (const struct VkBaseHeader*)c->pNext; }
        if (fr) { rc = *fr; rc.pNext = NULL; if (fixDs && rc.depthFormat == 0 && (rc.stencilFormat == 129 || rc.stencilFormat == 130)) rc.depthFormat = rc.stencilFormat; ci.pNext = &rc; }
        else ci.pNext = NULL;
    }
    struct VkStageCI* stgs = (struct VkStageCI*)calloc(8, sizeof(struct VkStageCI));
    VkHandle64* tMods = (VkHandle64*)calloc(8, sizeof(VkHandle64));
    uint32_t** fpB = (uint32_t**)calloc(8, sizeof(uint32_t*));
    struct VkShaderModCI* inSM = (struct VkShaderModCI*)calloc(8, sizeof(struct VkShaderModCI));
    size_t mc = 0, fc = 0; uint32_t sc = ci.stageCount;
    if (sc > 0 && sc <= 8u && ci.pStages) {
        memcpy(stgs, ci.pStages, sc * sizeof(struct VkStageCI));
        for (uint32_t s = 0; s < sc; s++) if (!(stgs + s)->module) {
            const struct VkShaderModCI* sm = find_inline_sm((stgs + s)->pNext);
            if (sm) {
                size_t sanSz = 0; uint32_t* sanC = sanitize_qcom_spv(sm->pCode, sm->codeSize, &sanSz, g_is_turnip);
                const uint32_t* srcCode = sanC ? sanC : sm->pCode;
                size_t srcSz = sanC ? sanSz : sm->codeSize;
                size_t fpSz = 0; uint32_t* fpC = (allowFp16 && (stgs + s)->stage == 16u) ? inject_fp16_spirv(srcCode, srcSz, &fpSz) : NULL;
                if (!g_native_maint5) {
                    struct VkShaderModCI csm = *sm; csm.pNext = NULL;
                    if (fpC) { csm.pCode = fpC; csm.codeSize = fpSz; } else { csm.pCode = srcCode; csm.codeSize = srcSz; }
                    VkHandle64 m = 0; if (g_real_create_sm && g_real_create_sm(dev, &csm, NULL, &m) == 0 && m) { (stgs + s)->module = m; (stgs + s)->pNext = NULL; *(tMods + mc++) = m; }
                    free(fpC); free(sanC);
                } else if (fpC) { free(sanC); *(fpB + fc) = fpC; *(inSM + fc) = *sm; (inSM + fc)->pCode = fpC; (inSM + fc)->codeSize = fpSz; (stgs + s)->pNext = inSM + fc; fc++; }
                else free(sanC);
            }
        }
        ci.pStages = stgs;
    }
    VkResult r = g_real_create_gfxp(dev, cache, 1u, &ci, pAlloc, outPipe);
    if (g_real_destroy_sm) for (size_t i = 0; i < mc; i++) g_real_destroy_sm(dev, *(tMods + i), NULL);
    for (size_t i = 0; i < fc; i++) free(*(fpB + i));
    free(stgs); free(tMods); free(fpB); free(inSM);
    return r;
}
static VkResult shim_vkCreateGraphicsPipelines(VkDevice dev, VkHandle64 cache, uint32_t count, const struct VkGfxPipeCI* pCIs, const void* pAlloc, VkHandle64* pPipes) {
    if (!count || !pCIs || !pPipes) return g_real_create_gfxp(dev, cache, count, pCIs, pAlloc, pPipes);
    VkResult fin = 0;
    for (uint32_t i = 0; i < count; i++) {
        *(pPipes + i) = 0;
        int wantFp16 = (get_aw_flags() & 16u) != 0; VkResult r = build_one_gfx_pipe(dev, cache, pCIs + i, pAlloc, pPipes + i, wantFp16, 0);
        if (wantFp16 && (r < 0 || !*(pPipes + i))) r = build_one_gfx_pipe(dev, cache, pCIs + i, pAlloc, pPipes + i, 0, 0);
        if (r < 0 || !*(pPipes + i)) r = build_one_gfx_pipe(dev, cache, pCIs + i, pAlloc, pPipes + i, 0, 1);
        if (r < 0) { run_live_bisect(dev, pCIs + i); vk_log("gfxPipe FAILED -> %d", (int)r); if (fin == 0) fin = r; }
        else if (!g_v8_pipe_ok) { g_v8_pipe_ok = 1; vk_log("FIRST vkCreateGraphicsPipelines SUCCEEDED -> 0 (pipe=0x%llx)", (unsigned long long)*(pPipes + i)); }
    }
    return fin;
}
static VkResult m5_vkCreateComputePipelines(VkDevice dev, VkHandle64 cache, uint32_t count, const struct VkCompPipeCI* pCIs, const void* pAlloc, VkHandle64* pPipes) {
    if (!count || !pCIs) return g_real_create_compp(dev, cache, count, pCIs, pAlloc, pPipes);
    struct VkCompPipeCI* cis = (struct VkCompPipeCI*)calloc(count, sizeof(struct VkCompPipeCI));
    VkHandle64* tmpMods = (VkHandle64*)calloc(count, sizeof(VkHandle64));
    size_t modCnt = 0;
    for (uint32_t i = 0; i < count; i++) {
        *(cis + i) = *(pCIs + i);
        if (!g_is_turnip) (cis + i)->flags &= 0x00007FFFu;
        (cis + i)->pNext = NULL;
        if (!(cis + i)->stage.module) {
            const struct VkShaderModCI* sm = find_inline_sm((cis + i)->stage.pNext);
            if (sm && g_real_create_sm) {
                struct VkShaderModCI csm = *sm; csm.pNext = NULL;
                size_t cSanSz = 0; uint32_t* cSan = sanitize_qcom_spv(csm.pCode, csm.codeSize, &cSanSz, g_is_turnip);
                if (cSan) { csm.pCode = cSan; csm.codeSize = cSanSz; }
                VkHandle64 mod = 0;
                if (g_real_create_sm(dev, &csm, NULL, &mod) == 0 && mod) {
                    (cis + i)->stage.module = mod;
                    (cis + i)->stage.pNext = NULL;
                    *(tmpMods + modCnt++) = mod;
                }
                free(cSan);
            }
        }
    }
    VkResult r = g_real_create_compp(dev, cache, count, cis, pAlloc, pPipes);
    if (g_real_destroy_sm) for (size_t i = 0; i < modCnt; i++) g_real_destroy_sm(dev, *(tmpMods + i), NULL);
    free(tmpMods); free(cis);
    return r;
}
static VkResult m5_vkCreateBuffer(VkDevice dev, const struct VkBufCI* pCI, const void* pAlloc, VkHandle64* pBuf) {
    uint64_t scratch[SCRATCH_QWORDS];
    struct VkBufCI ci = *pCI;
    ci.pNext = strip_sType_chain(ci.pNext, 1000470006, &ci.usage, scratch);
    if (ci.usage == 0) ci.usage = 3u;
    return g_real_create_buf(dev, &ci, pAlloc, pBuf);
}
static void m5_vkGetDeviceBufferMemoryRequirements(VkDevice dev, const struct VkDevBufMemReq* pInfo, void* pOut) {
    if (!g_real_get_dev_buf_req || !pInfo || !pInfo->pCreateInfo) return;
    uint64_t scratch[SCRATCH_QWORDS];
    struct VkBufCI bci = *pInfo->pCreateInfo;
    bci.pNext = strip_sType_chain(bci.pNext, 1000470006, &bci.usage, scratch);
    if (bci.usage == 0) bci.usage = 3u;
    struct VkDevBufMemReq req = *pInfo;
    req.pCreateInfo = &bci;
    g_real_get_dev_buf_req(dev, &req, pOut);
}
static VkResult m5_vkCreateBufferView(VkDevice dev, const struct VkBufViewCI* pCI, const void* pAlloc, VkHandle64* pView) {
    uint64_t scratch[SCRATCH_QWORDS];
    struct VkBufViewCI ci = *pCI;
    ci.pNext = strip_sType_chain(ci.pNext, 1000470006, NULL, scratch);
    return g_real_create_bufv(dev, &ci, pAlloc, pView);
}
static float ak_v17_max_aniso(void) {
    static uint32_t s_chk = 0; static float s_cap = 4.0f;
    if ((s_chk++ & 63u) == 0u) {
        FILE *f = fopen("/sdcard/Download/ArkhamKnightRecomp/arkham_engine.cfg", "r");
        if (f) { int l = 2; if (fscanf(f, "%d", &l) == 1) { s_cap = (l <= 0) ? 1.0f : (l == 1) ? 2.0f : (l == 2) ? 4.0f : (l == 3) ? 8.0f : 16.0f; } fclose(f); }
    }
    return s_cap;
}
static VkResult shim_vkCreateSampler(VkDevice dev, const struct VkSamplerCI* pCI, const void* pAlloc, VkHandle64* pSamp) {
    struct VkSamplerCI ci = *pCI;
    if (!g_native_nscm) ci.flags &= ~4u;
    float cap = ak_v17_max_aniso();
    if (ci.anisotropyEnable && ci.maxAnisotropy > cap) {
        ci.maxAnisotropy = cap;
        if (cap <= 1.0f) ci.anisotropyEnable = 0u;
    }
    return g_real_create_samp(dev, &ci, pAlloc, pSamp);
}
static VkResult shim_v17_turnip_gfx_pipes(VkDevice dev, VkHandle64 cache, uint32_t cnt, const void* pCIs, const void* pAlloc, VkHandle64* pPipes) {
    int lock = (ak_v17_is_post_boot() && (get_aw_flags() & 32u)) ? 1 : 0;
    if (lock) ak_v17_compile_lock();
    VkResult r = (VkResult)ak_mirage_create_gfx_pipes(dev, cache, cnt, pCIs, pAlloc, pPipes);
    if (lock) ak_v17_compile_unlock();
    return r;
}
static VkResult shim_v17_turnip_comp_pipes(VkDevice dev, VkHandle64 cache, uint32_t cnt, const void* pCIs, const void* pAlloc, VkHandle64* pPipes) {
    int lock = (ak_v17_is_post_boot() && (get_aw_flags() & 32u)) ? 1 : 0;
    if (lock) ak_v17_compile_lock();
    VkResult r = (VkResult)ak_mirage_create_comp_pipes(dev, cache, cnt, pCIs, pAlloc, pPipes);
    if (lock) ak_v17_compile_unlock();
    return r;
}
static void m5_vkGetImageSubresourceLayout2KHR(VkDevice dev, VkHandle64 img, const struct VkImgSubres2* pSub, struct VkSubresLayout2* pOut) {
    if (g_real_get_img_layout && pSub && pOut) g_real_get_img_layout(dev, img, &pSub->sub, &pOut->layout);
}
static void m5_vkGetDeviceImageSubresourceLayoutKHR(VkDevice dev, const struct VkDevImgSubresInfo* pInfo, struct VkSubresLayout2* pOut) {
    if (!pInfo || !pInfo->pCreateInfo || !pInfo->pSubresource || !pOut) return;
    memset(&pOut->layout, 0, sizeof(pOut->layout));
    if (g_real_create_img && g_real_get_img_layout && g_real_destroy_img) {
        VkHandle64 tmp = 0;
        if (g_real_create_img(dev, pInfo->pCreateInfo, NULL, &tmp) == 0 && tmp) {
            g_real_get_img_layout(dev, tmp, &pInfo->pSubresource->sub, &pOut->layout);
            g_real_destroy_img(dev, tmp, NULL);
            return;
        }
    }
    uint64_t w = pInfo->pCreateInfo->extent.w ? pInfo->pCreateInfo->extent.w : 1u;
    uint64_t h = pInfo->pCreateInfo->extent.h ? pInfo->pCreateInfo->extent.h : 1u;
    pOut->layout.rowPitch = ((w * 4u) + 63u) & ~63ull;
    pOut->layout.arrayPitch = pOut->layout.rowPitch * h;
    pOut->layout.depthPitch = pOut->layout.arrayPitch;
    pOut->layout.size = pOut->layout.arrayPitch;
}
static void m5_vkCmdBindIndexBuffer2KHR(VkCommandBuffer cmd, VkHandle64 buf, uint64_t off, uint64_t sz, uint32_t idxType) {
    (void)sz;
    if (g_real_bind_ib) g_real_bind_ib(cmd, buf, off, idxType);
}
static void m5_vkGetRenderingAreaGranularityKHR(VkDevice dev, const void* pInfo, struct VkExtent2D* pGran) {
    (void)dev; (void)pInfo;
    if (pGran) { pGran->w = 1; pGran->h = 1; }
}
static void m6_vkCmdBindDescriptorSets2KHR(VkCommandBuffer cmd, const struct VkBindDescSetsInfo2* p) {
    if (!g_real_bind_ds || !p) return;
    if (p->stageFlags & 0x1Fu) g_real_bind_ds(cmd, 0u, p->layout, p->firstSet, p->descriptorSetCount, p->pDescriptorSets, p->dynamicOffsetCount, p->pDynamicOffsets);
    if (p->stageFlags & 0x20u) g_real_bind_ds(cmd, 1u, p->layout, p->firstSet, p->descriptorSetCount, p->pDescriptorSets, p->dynamicOffsetCount, p->pDynamicOffsets);
}
static void m6_vkCmdPushConstants2KHR(VkCommandBuffer cmd, const struct VkPushConstInfo2* p) {
    if (g_real_push_const && p) g_real_push_const(cmd, p->layout, p->stageFlags, p->offset, p->size, p->pValues);
}
static void m6_vkCmdPushDescriptorSet2KHR(VkCommandBuffer cmd, const struct VkPushDescSetInfo2* p) {
    if (!g_real_push_ds || !p) return;
    if (p->stageFlags & 0x1Fu) g_real_push_ds(cmd, 0u, p->layout, p->set, p->descriptorWriteCount, p->pDescriptorWrites);
    if (p->stageFlags & 0x20u) g_real_push_ds(cmd, 1u, p->layout, p->set, p->descriptorWriteCount, p->pDescriptorWrites);
}
static void m6_vkCmdPushDescriptorSetWithTemplate2KHR(VkCommandBuffer cmd, const struct VkPushDescTemplInfo2* p) {
    if (g_real_push_ds_templ && p) g_real_push_ds_templ(cmd, p->templ, p->layout, p->set, p->pData);
}

static VkResult shim_vkCreateSwapchainKHR(VkDevice dev, const void* pCI, const void* pAlloc, VkHandle64* pSwap) {
    VkResult r = (VkResult)ak_sv_create_swapchain(dev, pCI, pAlloc, pSwap);
    vk_log("vkCreateSwapchainKHR -> %d", (int)r);
    return r;
}
static VkResult shim_vkAcquireNextImageKHR(VkDevice dev, VkHandle64 swap, uint64_t timeout, VkHandle64 sem, VkHandle64 fence, uint32_t* pIdx) {
    VkResult r = g_real_acquire(dev, swap, timeout, sem, fence, pIdx);
    return (r == 1000001003) ? 0 : r;
}
static VkResult shim_vkAcquireNextImage2KHR(VkDevice dev, const void* pInfo, uint32_t* pIdx) {
    VkResult r = g_real_acquire2(dev, pInfo, pIdx);
    return (r == 1000001003) ? 0 : r;
}
/* V8_QP_BEGIN */
enum { V8Q_PATH = 256, V8Q_COMM = 64, V8Q_TIDS = 8 };
typedef void* (*PFN_v8Mgr)(void);
typedef void* (*PFN_v8Create)(void*, const int32_t*, size_t, int64_t);
typedef int   (*PFN_v8Rep)(void*, int64_t);
typedef void  (*PFN_v8BeginQ)(VkCommandBuffer, VkHandle64, uint32_t, uint32_t);
static void* g_v8_sess = NULL;
static PFN_v8Rep g_v8_rep = NULL;
static PFN_v8BeginQ g_v8_begin_q = NULL;
static uint64_t g_v8_last_ns = 0;
static uint32_t g_v8_fcnt = 0;
static int g_v8_tried = 0;
static uint64_t v8_now_ns(void) {
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}
static void v8_init_adpf(void) {
    if (g_v8_tried) return; g_v8_tried = 1;
    void* la = dlopen("libandroid.so", RTLD_NOW | RTLD_LOCAL); if (!la) return;
    PFN_v8Mgr gm = (PFN_v8Mgr)dlsym(la, "APerformanceHint_getManager");
    PFN_v8Create cs = (PFN_v8Create)dlsym(la, "APerformanceHint_createSession");
    g_v8_rep = (PFN_v8Rep)dlsym(la, "APerformanceHint_reportActualWorkDuration");
    if (!gm || !cs || !g_v8_rep) return;
    void* mgr = gm(); if (!mgr) return;
    int32_t tids[V8Q_TIDS]; size_t tc = 0; DIR* d = opendir("/proc/self/task");
    if (d) {
        struct dirent* e;
        while ((e = readdir(d)) != NULL && tc < V8Q_TIDS) {
            int tid = atoi(e->d_name); if (tid <= 0) continue;
            char p[V8Q_PATH], c[V8Q_COMM]; memset(c, 0, sizeof(c));
            snprintf(p, sizeof(p), "/proc/self/task/%d/comm", tid);
            FILE* f = fopen(p, "r"); if (!f) continue;
            if (fgets(c, sizeof(c) - 1, f) && (strstr(c, "Game Thread") || strstr(c, "RenderingThread") || strstr(c, "SDLThread") || strstr(c, "dxvk-submit") || strstr(c, "dxvk-queue"))) *(tids + tc++) = tid;
            fclose(f);
        }
        closedir(d);
    }
    if (!tc) *(tids + tc++) = getpid();
    const char* fe = getenv("DXVK_FRAME_RATE"); int fps = (fe && atoi(fe) >= 20) ? atoi(fe) : 60;
    g_v8_sess = cs(mgr, tids, tc, 1000000000ll / fps);
    vk_log("ADPF HintSession active: %zu frame threads -> %p", tc, g_v8_sess);
}
static void shim_v8_vkCmdBeginQuery(VkCommandBuffer cmd, VkHandle64 pool, uint32_t q, uint32_t flags) {
    if (get_aw_flags() & 4u) flags &= ~1u;
    if (g_real_begin_query) g_real_begin_query(cmd, pool, q, flags);
}
static VkResult shim_vkQueuePresentKHR(VkQueue q, const struct VkPresentInfo* pPI) {
    uint64_t t = v8_now_ns(); /* V17: single authoritative ADPF in libarkham_knight.so */
    if (g_v8_sess && g_v8_rep && g_v8_last_ns) {
        uint64_t d = t - g_v8_last_ns;
        if (d > 100000ull && d < 250000000ull) g_v8_rep(g_v8_sess, (int64_t)d);
    }
    g_v8_last_ns = t;
    VkResult r = (VkResult)ak_sv_queue_present(q, pPI);
    if (pPI && pPI->pResults) for (uint32_t i = 0; i < pPI->swapCnt; i++) if (*(pPI->pResults + i) == 1000001003) *(pPI->pResults + i) = 0;
    if (r == 1000001003) r = 0;
    if (!g_logged_present) { g_logged_present = 1; vk_log("FIRST vkQueuePresentKHR -> %d", (int)r); }
    return r;
}
/* === AK_MIRAGE_184_SHMOD: Immediate VkShaderModule release after pipeline creation === */
#include <zlib.h>
typedef struct { uint32_t sType; uint32_t pad0; const void *pNext; uint32_t flags; uint32_t stage; uint64_t module; const char *pName; const void *pSpec; } AkVkStageCI;
typedef struct { uint32_t sType; uint32_t pad0; const void *pNext; uint32_t flags; uint32_t pad1; size_t codeSize; const uint32_t *pCode; } AkVkRawSMCI;
typedef struct { uint32_t raw_sz; uint32_t comp_sz; uint32_t flags; uint32_t pad; uint8_t data[]; } AkM184Mod;
#define AK_M184_CAP 65536u
static AkM184Mod *g_m184_tbl[AK_M184_CAP];
static pthread_mutex_t g_m184_mtx = PTHREAD_MUTEX_INITIALIZER;
static uint64_t g_m184_raw_bytes = 0, g_m184_comp_bytes = 0, g_m184_released = 0, g_m184_proxied = 0;
static inline uint32_t ak_m184_hash(uint64_t h) { return (uint32_t)((h ^ (h >> 17) ^ (h >> 33)) & (AK_M184_CAP - 1u)); }
static int ak_m184_insert(AkM184Mod *m) {
    uint32_t idx = ak_m184_hash((uint64_t)(uintptr_t)m);
    for (uint32_t n = 0; n < 256u; n++) {
        uint32_t s = (idx + n) & (AK_M184_CAP - 1u);
        AkM184Mod *cur = *(g_m184_tbl + s);
        if (cur == NULL || cur == (AkM184Mod *)(uintptr_t)1) { *(g_m184_tbl + s) = m; return 1; }
    }
    return 0;
}
static AkM184Mod *ak_m184_find(uint64_t key) {
    if (key < 4096ull) return NULL;
    uint32_t idx = ak_m184_hash(key);
    for (uint32_t n = 0; n < 256u; n++) {
        uint32_t s = (idx + n) & (AK_M184_CAP - 1u);
        AkM184Mod *cur = *(g_m184_tbl + s);
        if (cur == NULL) return NULL;
        if ((uint64_t)(uintptr_t)cur == key) return cur;
    }
    return NULL;
}
static AkM184Mod *ak_m184_remove(uint64_t key) {
    if (key < 4096ull) return NULL;
    uint32_t idx = ak_m184_hash(key);
    for (uint32_t n = 0; n < 256u; n++) {
        uint32_t s = (idx + n) & (AK_M184_CAP - 1u);
        AkM184Mod *cur = *(g_m184_tbl + s);
        if (cur == NULL) return NULL;
        if ((uint64_t)(uintptr_t)cur == key) { *(g_m184_tbl + s) = (AkM184Mod *)(uintptr_t)1; return cur; }
    }
    return NULL;
}
static void ak_m184_log_stats(void) {
    FILE *f = fopen("/sdcard/Download/ak_mirage184_shmod.log", "w");
    if (f) {
        fprintf(f, "[Mirage-1.8.4] proxied=%llu released_temp_modules=%llu raw_spirv=%.1fMB compressed=%.1fMB\n",
            (unsigned long long)g_m184_proxied, (unsigned long long)g_m184_released,
            (double)g_m184_raw_bytes / 1048576.0, (double)g_m184_comp_bytes / 1048576.0);
        fclose(f);
    }
}
static VkResult ak_m184_create_sm(VkDevice dev, const struct VkShaderModCI *pCI, const void *pAlloc, VkHandle64 *pMod) {
    const AkVkRawSMCI *ci = (const AkVkRawSMCI *)pCI;
    if (ci && ci->pCode && ci->codeSize >= 16 && ci->codeSize <= (8u << 20) && ci->pNext == NULL && pMod) {
        uLongf bound = compressBound((uLong)ci->codeSize);
        AkM184Mod *m = (AkM184Mod *)malloc(sizeof(AkM184Mod) + (size_t)bound);
        if (m) {
            uLongf dst_len = bound;
            if (compress2(m->data, &dst_len, (const Bytef *)ci->pCode, (uLong)ci->codeSize, 1) == Z_OK) {
                m->raw_sz = (uint32_t)ci->codeSize; m->comp_sz = (uint32_t)dst_len; m->flags = ci->flags; m->pad = 0;
                AkM184Mod *shrunk = (AkM184Mod *)realloc(m, sizeof(AkM184Mod) + (size_t)dst_len);
                if (shrunk) m = shrunk;
                pthread_mutex_lock(&g_m184_mtx);
                int ok = ak_m184_insert(m);
                if (ok) { g_m184_proxied++; g_m184_raw_bytes += ci->codeSize; g_m184_comp_bytes += dst_len; }
                pthread_mutex_unlock(&g_m184_mtx);
                if (ok) { *pMod = (VkHandle64)(uintptr_t)m; return 0; }
            }
            free(m);
        }
    }
    return shim_vkCreateShaderModule(dev, pCI, pAlloc, pMod);
}
static void ak_m184_destroy_sm(VkDevice dev, VkHandle64 mod, const void *pAlloc) {
    pthread_mutex_lock(&g_m184_mtx);
    AkM184Mod *m = ak_m184_remove((uint64_t)mod);
    pthread_mutex_unlock(&g_m184_mtx);
    if (m) { free(m); return; }
    if (g_real_destroy_sm) g_real_destroy_sm(dev, mod, pAlloc);
}
static VkHandle64 ak_m184_inflate_tmp(VkDevice dev, uint64_t handle) {
    pthread_mutex_lock(&g_m184_mtx);
    AkM184Mod *m = ak_m184_find(handle);
    uint32_t rsz = m ? m->raw_sz : 0, csz = m ? m->comp_sz : 0, flg = m ? m->flags : 0;
    uint8_t *cbuf = NULL;
    if (m && rsz > 0 && csz > 0) { cbuf = (uint8_t *)malloc(csz); if (cbuf) memcpy(cbuf, m->data, csz); }
    pthread_mutex_unlock(&g_m184_mtx);
    if (!cbuf) return 0;
    uint8_t *raw = (uint8_t *)malloc(rsz);
    VkHandle64 tmp_mod = 0;
    if (raw) {
        uLongf out_len = rsz;
        if (uncompress(raw, &out_len, cbuf, csz) == Z_OK && out_len == rsz) {
            AkVkRawSMCI ci; memset(&ci, 0, sizeof(ci));
            ci.sType = 16u; ci.flags = flg; ci.codeSize = rsz; ci.pCode = (const uint32_t *)raw;
            if (g_real_create_sm(dev, (const struct VkShaderModCI *)&ci, NULL, &tmp_mod) != 0) tmp_mod = 0;
        }
        free(raw);
    }
    free(cbuf);
    return tmp_mod;
}
static VkResult ak_m184_gfx_pipes(VkDevice dev, VkHandle64 cache, uint32_t count, const struct VkGfxPipeCI *pCIs, const void *pAlloc, VkHandle64 *pPipes) {
    if (!pCIs || count == 0 || !g_real_create_sm || !g_real_destroy_sm) return shim_v17_turnip_gfx_pipes(dev, cache, count, pCIs, pAlloc, pPipes);
    struct VkGfxPipeCI *cis = (struct VkGfxPipeCI *)malloc(sizeof(struct VkGfxPipeCI) * count);
    if (!cis) return shim_v17_turnip_gfx_pipes(dev, cache, count, pCIs, pAlloc, pPipes);
    memcpy(cis, pCIs, sizeof(struct VkGfxPipeCI) * count);
    AkVkStageCI **stage_bufs = (AkVkStageCI **)calloc(count, sizeof(AkVkStageCI *));
    VkHandle64 *tmps = (VkHandle64 *)malloc(sizeof(VkHandle64) * (count * 8u + 8u));
    uint32_t n_tmp = 0;
    for (uint32_t i = 0; i < count; i++) {
        uint8_t *base = (uint8_t *)(cis + i);
        uint32_t sc = *(uint32_t *)(base + 20);
        const AkVkStageCI *orig_st = *(const AkVkStageCI **)(base + 24);
        if (sc > 0 && sc <= 8u && orig_st) {
            AkVkStageCI *st = (AkVkStageCI *)malloc(sizeof(AkVkStageCI) * sc);
            if (st) {
                memcpy(st, orig_st, sizeof(AkVkStageCI) * sc);
                for (uint32_t j = 0; j < sc; j++) {
                    VkHandle64 tm = ak_m184_inflate_tmp(dev, (st + j)->module);
                    if (tm) { (st + j)->module = (uint64_t)tm; if (tmps) *(tmps + n_tmp++) = tm; }
                }
                *(const AkVkStageCI **)(base + 24) = st;
                if (stage_bufs) *(stage_bufs + i) = st;
            }
        }
    }
    VkResult res = shim_v17_turnip_gfx_pipes(dev, cache, count, cis, pAlloc, pPipes);
    for (uint32_t k = 0; k < n_tmp; k++) g_real_destroy_sm(dev, *(tmps + k), NULL);
    if (n_tmp > 0) {
        pthread_mutex_lock(&g_m184_mtx);
        g_m184_released += n_tmp;
        if ((g_m184_released % 250u) < n_tmp) ak_m184_log_stats();
        pthread_mutex_unlock(&g_m184_mtx);
    }
    if (stage_bufs) { for (uint32_t i = 0; i < count; i++) free(*(stage_bufs + i)); free(stage_bufs); }
    free(tmps); free(cis);
    return res;
}
static VkResult ak_m184_comp_pipes(VkDevice dev, VkHandle64 cache, uint32_t count, const struct VkCompPipeCI *pCIs, const void *pAlloc, VkHandle64 *pPipes) {
    if (!pCIs || count == 0 || !g_real_create_sm || !g_real_destroy_sm) return shim_v17_turnip_comp_pipes(dev, cache, count, pCIs, pAlloc, pPipes);
    struct VkCompPipeCI *cis = (struct VkCompPipeCI *)malloc(sizeof(struct VkCompPipeCI) * count);
    if (!cis) return shim_v17_turnip_comp_pipes(dev, cache, count, pCIs, pAlloc, pPipes);
    memcpy(cis, pCIs, sizeof(struct VkCompPipeCI) * count);
    VkHandle64 *tmps = (VkHandle64 *)malloc(sizeof(VkHandle64) * (count + 4u));
    uint32_t n_tmp = 0;
    for (uint32_t i = 0; i < count; i++) {
        AkVkStageCI *st = (AkVkStageCI *)((uint8_t *)(cis + i) + 24);
        VkHandle64 tm = ak_m184_inflate_tmp(dev, st->module);
        if (tm) { st->module = (uint64_t)tm; if (tmps) *(tmps + n_tmp++) = tm; }
    }
    VkResult res = shim_v17_turnip_comp_pipes(dev, cache, count, cis, pAlloc, pPipes);
    for (uint32_t k = 0; k < n_tmp; k++) g_real_destroy_sm(dev, *(tmps + k), NULL);
    if (n_tmp > 0) { pthread_mutex_lock(&g_m184_mtx); g_m184_released += n_tmp; pthread_mutex_unlock(&g_m184_mtx); }
    free(tmps); free(cis);
    return res;
}

static PFN_vkVoidFunction shim_vkGetDeviceProcAddr(VkDevice dev, const char* pName) {
    if (pName && !strcmp(pName, "vkAllocateMemory") && g_real_alloc_mem) return (PFN_vkVoidFunction)ak_mirage_vkAllocateMemory;
    if (pName && !strcmp(pName, "vkFreeMemory") && g_real_free_mem) return (PFN_vkVoidFunction)ak_mirage_vkFreeMemory;
    if (pName && !strcmp(pName, "vkCreateImage")) return (PFN_vkVoidFunction)ak_mipshield_create_image;
    if (pName && !strcmp(pName, "vkBeginCommandBuffer")) return (PFN_vkVoidFunction)ak_encfast_begin_cb;
    if (pName && !strcmp(pName, "vkCmdBindPipeline")) return (PFN_vkVoidFunction)ak_encfast_bind_pipe;
    if (pName && !strcmp(pName, "vkCreateRenderPass")) return (PFN_vkVoidFunction)ak_mirage_rpnone_create_rp;
    if (pName && !strcmp(pName, "vkCreateCommandPool")) return (PFN_vkVoidFunction)ak_memgov_create_cmdpool;
    if (pName && !strcmp(pName, "vkDestroyCommandPool")) return (PFN_vkVoidFunction)ak_memgov_destroy_cmdpool;
    if (pName && g_real_create_samp && !strcmp(pName, "vkCreateSampler")) return (PFN_vkVoidFunction)shim_vkCreateSampler;
    if (pName && g_is_turnip && !strcmp(pName, "vkCreateGraphicsPipelines")) return (PFN_vkVoidFunction)ak_m184_gfx_pipes;
    if (pName && g_is_turnip && !strcmp(pName, "vkCreateComputePipelines")) return (PFN_vkVoidFunction)ak_m184_comp_pipes;
    if (pName && !strcmp(pName, "vkDestroyImage")) return (PFN_vkVoidFunction)ak_mipshield_destroy_image;
    if (pName && !strcmp(pName, "vkCreateImageView")) return (PFN_vkVoidFunction)ak_mipshield_create_view;
    if (pName && g_is_turnip && !strcmp(pName, "vkCreateShaderModule") && g_real_create_sm) return (PFN_vkVoidFunction)ak_m184_create_sm;
    if (pName && g_is_turnip && !strcmp(pName, "vkDestroyShaderModule") && g_real_destroy_sm) return (PFN_vkVoidFunction)ak_m184_destroy_sm;
    if (!g_real_gdpa || !pName) return NULL;
    if (!g_is_turnip) {
        if (!strcmp(pName, "vkCreateShaderModule") && g_real_create_sm) return (PFN_vkVoidFunction)shim_vkCreateShaderModule;
        if (!strcmp(pName, "vkCreateGraphicsPipelines") && g_real_create_gfxp) return (PFN_vkVoidFunction)shim_vkCreateGraphicsPipelines;
        if (!strcmp(pName, "vkCmdBeginQuery") && g_real_begin_query) return (PFN_vkVoidFunction)shim_vkCmdBeginQuery;
    }
    if (!g_native_maint5) {
        if (!strcmp(pName, "vkCreateComputePipelines")) return (PFN_vkVoidFunction)m5_vkCreateComputePipelines;
        if (!strcmp(pName, "vkCreateBuffer")) return (PFN_vkVoidFunction)m5_vkCreateBuffer;
        if (!strcmp(pName, "vkGetDeviceBufferMemoryRequirements") || !strcmp(pName, "vkGetDeviceBufferMemoryRequirementsKHR")) return (PFN_vkVoidFunction)m5_vkGetDeviceBufferMemoryRequirements;
        if (!strcmp(pName, "vkCreateBufferView")) return (PFN_vkVoidFunction)m5_vkCreateBufferView;
    }
    if (!g_native_nscm && g_real_create_samp && !strcmp(pName, "vkCreateSampler")) return (PFN_vkVoidFunction)shim_vkCreateSampler;
    if (!g_is_turnip) {
        if (!strcmp(pName, "vkCreateSwapchainKHR") && g_real_create_swap) return (PFN_vkVoidFunction)shim_vkCreateSwapchainKHR;
        if (!strcmp(pName, "vkAcquireNextImageKHR") && g_real_acquire) return (PFN_vkVoidFunction)shim_vkAcquireNextImageKHR;
        if (!strcmp(pName, "vkAcquireNextImage2KHR") && g_real_acquire2) return (PFN_vkVoidFunction)shim_vkAcquireNextImage2KHR;
    }
    if (g_is_turnip && !strcmp(pName, "vkCmdBeginQuery") && g_real_begin_query) return (PFN_vkVoidFunction)shim_v8_vkCmdBeginQuery;
    if (!strcmp(pName, "vkCreateSwapchainKHR") && g_real_create_swap) return (PFN_vkVoidFunction)shim_vkCreateSwapchainKHR;
    if (!strcmp(pName, "vkAcquireNextImageKHR") && g_real_acquire) return (PFN_vkVoidFunction)shim_vkAcquireNextImageKHR;
    if (!strcmp(pName, "vkAcquireNextImage2KHR") && g_real_acquire2) return (PFN_vkVoidFunction)shim_vkAcquireNextImage2KHR;
    if (!strcmp(pName, "vkQueuePresentKHR") && g_real_present) return (PFN_vkVoidFunction)shim_vkQueuePresentKHR;
    if (!strcmp(pName, "vkDestroySwapchainKHR") && g_real_destroy_swap) return (PFN_vkVoidFunction)shim_vkDestroySwapchainKHR;
    PFN_vkVoidFunction fn = g_real_gdpa(dev, pName);
    if (fn) return fn;
    if (!strcmp(pName, "vkCmdBindIndexBuffer2KHR") || !strcmp(pName, "vkCmdBindIndexBuffer2")) return (PFN_vkVoidFunction)m5_vkCmdBindIndexBuffer2KHR;
    if (!strcmp(pName, "vkGetRenderingAreaGranularityKHR") || !strcmp(pName, "vkGetRenderingAreaGranularity")) return (PFN_vkVoidFunction)m5_vkGetRenderingAreaGranularityKHR;
    if (!strcmp(pName, "vkGetImageSubresourceLayout2KHR") || !strcmp(pName, "vkGetImageSubresourceLayout2")) return (PFN_vkVoidFunction)m5_vkGetImageSubresourceLayout2KHR;
    if (!strcmp(pName, "vkGetDeviceImageSubresourceLayoutKHR") || !strcmp(pName, "vkGetDeviceImageSubresourceLayout")) return (PFN_vkVoidFunction)m5_vkGetDeviceImageSubresourceLayoutKHR;
    if (!strcmp(pName, "vkCmdBindDescriptorSets2KHR") || !strcmp(pName, "vkCmdBindDescriptorSets2")) return (PFN_vkVoidFunction)m6_vkCmdBindDescriptorSets2KHR;
    if (!strcmp(pName, "vkCmdPushConstants2KHR") || !strcmp(pName, "vkCmdPushConstants2")) return (PFN_vkVoidFunction)m6_vkCmdPushConstants2KHR;
    if (!strcmp(pName, "vkCmdPushDescriptorSet2KHR") || !strcmp(pName, "vkCmdPushDescriptorSet2")) return (PFN_vkVoidFunction)m6_vkCmdPushDescriptorSet2KHR;
    if (!strcmp(pName, "vkCmdPushDescriptorSetWithTemplate2KHR") || !strcmp(pName, "vkCmdPushDescriptorSetWithTemplate2")) return (PFN_vkVoidFunction)m6_vkCmdPushDescriptorSetWithTemplate2KHR;
    return NULL;
}

static VkResult shim_vkCreateInstance(const void* pCI, const void* pAlloc, VkInstance* pInst) {
    if (!g_real_create_inst) return -1;
    VkResult r = g_real_create_inst(pCI, pAlloc, pInst);
    vk_log("vkCreateInstance -> %d", (int)r);
    if (r == 0 && pInst && *pInst && g_real_gipa) {
        VkInstance inst = *pInst;
        ak_sv_on_instance(inst, (void*)g_real_gipa);
        g_real_get_props  = (PFN_getProps)g_real_gipa(inst, "vkGetPhysicalDeviceProperties");
        g_real_get_mem_props  = (PFN_getMemProps)g_real_gipa(inst, "vkGetPhysicalDeviceMemoryProperties");
        g_real_get_mem_props2 = (PFN_getMemProps2)g_real_gipa(inst, "vkGetPhysicalDeviceMemoryProperties2");
        if (!g_real_get_mem_props2) g_real_get_mem_props2 = (PFN_getMemProps2)g_real_gipa(inst, "vkGetPhysicalDeviceMemoryProperties2KHR");
        g_real_get_props2 = (PFN_getProps2)g_real_gipa(inst, "vkGetPhysicalDeviceProperties2");
        if (!g_real_get_props2) g_real_get_props2 = (PFN_getProps2)g_real_gipa(inst, "vkGetPhysicalDeviceProperties2KHR");
        g_real_get_feat   = (PFN_getFeat)g_real_gipa(inst, "vkGetPhysicalDeviceFeatures");
        g_real_get_feat2  = (PFN_getFeat2)g_real_gipa(inst, "vkGetPhysicalDeviceFeatures2");
        if (!g_real_get_feat2) g_real_get_feat2 = (PFN_getFeat2)g_real_gipa(inst, "vkGetPhysicalDeviceFeatures2KHR");
        g_real_enum_ext   = (PFN_enumDevExt)g_real_gipa(inst, "vkEnumerateDeviceExtensionProperties");
        g_real_surf_caps  = (PFN_getSurfCaps)g_real_gipa(inst, "vkGetPhysicalDeviceSurfaceCapabilitiesKHR");
        g_real_surf_caps2 = (PFN_getSurfCaps2)g_real_gipa(inst, "vkGetPhysicalDeviceSurfaceCapabilities2KHR");
        g_real_create_dev = (PFN_createDev)g_real_gipa(inst, "vkCreateDevice");
        g_real_gdpa       = (PFN_gdpa)g_real_gipa(inst, "vkGetDeviceProcAddr");
    }
    return r;
}

__attribute__((visibility("default"))) PFN_vkVoidFunction vkGetInstanceProcAddr(VkInstance inst, const char* pName) {
    if (!pName || !g_real_gipa) return NULL;
    if (!strcmp(pName, "vkGetInstanceProcAddr")) return (PFN_vkVoidFunction)vkGetInstanceProcAddr;
    if (!strcmp(pName, "vkCreateInstance")) {
        if (!g_real_create_inst) g_real_create_inst = (PFN_createInst)g_real_gipa(inst, pName);
        return g_real_create_inst ? (PFN_vkVoidFunction)shim_vkCreateInstance : NULL;
    }
    if (!inst) return g_real_gipa(NULL, pName);
    if (!strcmp(pName, "vkEnumerateDeviceExtensionProperties")) return (PFN_vkVoidFunction)shim_vkEnumerateDeviceExtensionProperties;
    if (!strcmp(pName, "vkGetPhysicalDeviceSurfaceCapabilitiesKHR") && g_real_surf_caps) return (PFN_vkVoidFunction)shim_vkGetPhysicalDeviceSurfaceCapabilitiesKHR;
    if (!strcmp(pName, "vkGetPhysicalDeviceSurfaceCapabilities2KHR") && g_real_surf_caps2) return (PFN_vkVoidFunction)shim_vkGetPhysicalDeviceSurfaceCapabilities2KHR;
    if (!strcmp(pName, "vkGetPhysicalDeviceMemoryProperties") && g_real_get_mem_props) return (PFN_vkVoidFunction)shim_vkGetPhysicalDeviceMemoryProperties;
    if ((!strcmp(pName, "vkGetPhysicalDeviceMemoryProperties2") || !strcmp(pName, "vkGetPhysicalDeviceMemoryProperties2KHR")) && g_real_get_mem_props2) return (PFN_vkVoidFunction)shim_vkGetPhysicalDeviceMemoryProperties2;
    if (!strcmp(pName, "vkGetPhysicalDeviceProperties2") || !strcmp(pName, "vkGetPhysicalDeviceProperties2KHR")) return (PFN_vkVoidFunction)shim_vkGetPhysicalDeviceProperties2;
    if (!strcmp(pName, "vkGetPhysicalDeviceFeatures2") || !strcmp(pName, "vkGetPhysicalDeviceFeatures2KHR")) return (PFN_vkVoidFunction)shim_vkGetPhysicalDeviceFeatures2;
    if (!strcmp(pName, "vkCreateDevice")) return (PFN_vkVoidFunction)shim_vkCreateDevice;
    if (!strcmp(pName, "vkGetDeviceProcAddr")) return (PFN_vkVoidFunction)shim_vkGetDeviceProcAddr;
    return g_real_gipa(inst, pName);
}

__attribute__((visibility("default"))) void* arkham_open_vulkan(void) {
    if (!g_drv_lib) {
        struct stat st;
        if (stat("/sdcard/Download/ak_vk.log", &st) == 0 && st.st_size > 65536) {
            FILE* fp = fopen("/sdcard/Download/ak_vk.log", "a"); if (fp) fclose(fp);
        }
        vk_log("=== NEW VK SESSION (v9.5 TURNIP+ZERO-POISON) ===");
        const char* hook = getenv("ARKHAM_VK_HOOK_DIR");
        const char* dir  = getenv("ARKHAM_VK_DRIVER_DIR");
        const char* name = getenv("ARKHAM_VK_DRIVER_NAME");
        const char* tmp  = getenv("TMPDIR");
        if (tmp && *tmp) mkdir(tmp, 0777);
        if (hook && *hook && dir && *dir && name && *name) {
            char hdir[PATH_BUF_SZ], ddir[PATH_BUF_SZ], full[PATH_BUF_SZ];
            size_t hl = strlen(hook), dl = strlen(dir);
            snprintf(hdir, sizeof(hdir), "%s%s", hook, (hl > 0 && *(hook + hl - 1) == '/') ? "" : "/");
            snprintf(ddir, sizeof(ddir), "%s%s", dir,  (dl > 0 && *(dir  + dl - 1) == '/') ? "" : "/");
            snprintf(full, sizeof(full), "%s%s", ddir, name);
            if (access(full, R_OK) == 0) {
                g_drv_lib = adrenotools_open_libvulkan(
                    RTLD_NOW, ADRENO_CUSTOM, (tmp && *tmp) ? tmp : NULL,
                    hdir, ddir, name, NULL, NULL);
                vk_log("adrenotools driver '%s' -> %p", full, g_drv_lib);
            } else {
                vk_log("custom driver missing '%s', falling back to system", full);
            }
        }
        if (!g_drv_lib) {
            g_drv_lib = dlopen("libvulkan.so", RTLD_NOW | RTLD_LOCAL);
            vk_log("loaded system Qualcomm libvulkan.so -> %p", g_drv_lib);
        }
        if (g_drv_lib) g_real_gipa = (PFN_gipa)dlsym(g_drv_lib, "vkGetInstanceProcAddr");
    }
    if (!g_real_gipa) return g_drv_lib;
    if (!g_self_lib) {
        Dl_info info;
        if (dladdr((void*)arkham_open_vulkan, &info) && info.dli_fname)
            g_self_lib = dlopen(info.dli_fname, RTLD_NOW | RTLD_NOLOAD);
        if (!g_self_lib) g_self_lib = dlopen("libarkham_vk.so", RTLD_NOW | RTLD_NOLOAD);
    }
    return g_self_lib ? g_self_lib : g_drv_lib;
}
