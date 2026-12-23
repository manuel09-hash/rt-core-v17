#include "host/process.h"
#include "host/tls.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <sys/mman.h>

// ---- host/process.h ----
int host_executable_path(char *path, uint32_t size) {
    if (!path || size < 2) return 0;
    ssize_t n = readlink("/proc/self/exe", path, size - 1);
    if (n <= 0 || (uint32_t)n >= size) return 0;
    path[n] = '\0';
    return 1;
}

int host_thread_cpu_time(uint64_t *user_ns, uint64_t *kernel_ns) {
    struct timespec ts;
    if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts) != 0) return 0;
    if (user_ns) *user_ns = (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
    if (kernel_ns) *kernel_ns = 0;
    return 1;
}

int host_thread_cpu_time_of(pthread_t thread, uint64_t *user_ns, uint64_t *kernel_ns) {
    clockid_t cid;
    struct timespec ts;
    if (pthread_getcpuclockid(thread, &cid) != 0) return 0;
    if (clock_gettime(cid, &ts) != 0) return 0;
    if (user_ns) *user_ns = (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
    if (kernel_ns) *kernel_ns = 0;
    return 1;
}

int host_core_ticks(uint64_t *busy, uint64_t *total, int max) {
    (void)busy; (void)total; (void)max;
    return 0;
}

int host_next_mapping(uint64_t *address, uint64_t *size, int *protection) {
    FILE *f = fopen("/proc/self/maps", "r");
    if (!f) return 0;
    char line[512];
    int found = 0;
    while (fgets(line, sizeof line, f)) {
        unsigned long long start = 0, end = 0;
        char perms[8] = {0};
        if (sscanf(line, "%llx-%llx %4s", &start, &end, perms) == 3 && end > *address) {
            *address = (uint64_t)start;
            *size = (uint64_t)(end - start);
            int p = PROT_NONE;
            if (*(perms + 0) == 'r') p |= PROT_READ;
            if (*(perms + 1) == 'w') p |= PROT_WRITE;
            if (*(perms + 2) == 'x') p |= PROT_EXEC;
            *protection = p;
            found = 1;
            break;
        }
    }
    fclose(f);
    return found;
}

int host_run_shell(const char *command) {
    (void)command;
    return -1;
}

// ---- host/tls.h (offline stubs) ----
HostTls *host_tls_client_new(const char *server_name) { (void)server_name; return NULL; }
void host_tls_free(HostTls *tls) { (void)tls; }
void host_tls_feed(HostTls *tls, const uint8_t *bytes, size_t size) { (void)tls; (void)bytes; (void)size; }
HostTlsResult host_tls_handshake(HostTls *tls) { (void)tls; return HOST_TLS_FAILED; }
HostTlsResult host_tls_write(HostTls *tls, const void *data, size_t size, size_t *written) {
    (void)tls; (void)data; (void)size; if (written) *written = 0; return HOST_TLS_FAILED;
}
HostTlsResult host_tls_read(HostTls *tls, void *data, size_t size, size_t *got) {
    (void)tls; (void)data; (void)size; if (got) *got = 0; return HOST_TLS_FAILED;
}
void host_tls_close(HostTls *tls) { (void)tls; }
const uint8_t *host_tls_output(HostTls *tls, size_t *size) { (void)tls; if (size) *size = 0; return NULL; }
void host_tls_output_clear(HostTls *tls) { (void)tls; }
int host_tls_error_code(HostTls *tls) { (void)tls; return -1; }
int host_tls_version(HostTls *tls) { (void)tls; return 0; }
uint32_t host_tls_cipher(HostTls *tls) { (void)tls; return 0; }

// ---- Gamepad (will wire to SDL3 Gamepad next) ----
#include <jni.h>
#include <pthread.h>
#include <string.h>
#include <SDL3/SDL.h>
#include "win64/runtime/ak_reflex2_shared.h"
#include <math.h>
#include <fcntl.h>
#include <stdlib.h>
static AkWarpSharedState g_ak_warp_fallback = { 0ull, 0ull, 0ull, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0u, 0u, 1.0f, 0.55f, 0.45f, 0u, 0u, 0.f };
static AkWarpSharedState *g_ak_shm_ptr = NULL;
static inline AkWarpSharedState *ak_shm(void) {
    AkWarpSharedState *p = __atomic_load_n(&g_ak_shm_ptr, __ATOMIC_ACQUIRE);
    if (__builtin_expect(p != NULL, 1)) return p;
    const char *path = getenv("ARKHAM_WARP_SHM");
    if (path && *path) {
        int fd = open(path, O_RDWR | O_CREAT, 0666);
        if (fd >= 0) {
            (void)ftruncate(fd, 128);
            void *m = mmap(NULL, 128, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
            close(fd);
            if (m != MAP_FAILED && m != NULL) {
                p = (AkWarpSharedState *)m;
                __atomic_store_n(&g_ak_shm_ptr, p, __ATOMIC_RELEASE);
                return p;
            }
        }
    }
    return &g_ak_warp_fallback;
}
static inline uint64_t ak_glue_mono_ns(void) {
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}
static inline void ak_deadzone_vel(int16_t rx, int16_t ry, float *ovx, float *ovy) {
    float fx = (float)rx / 32767.0f, fy = (float)ry / 32767.0f;
    float mag = sqrtf(fx * fx + fy * fy);
    if (mag < 0.18f) { *ovx = 0.0f; *ovy = 0.0f; return; }
    float sc = (mag - 0.18f) / (0.82f * mag);
    if (sc > 1.25f) sc = 1.25f;
    *ovx = fx * sc; *ovy = fy * sc;
}


static pthread_mutex_t g_vpad_mu = PTHREAD_MUTEX_INITIALIZER;
static uint32_t g_vpad_pkt = 1;
static uint16_t g_vpad_btns = 0;
static uint8_t  g_vpad_lt = 0, g_vpad_rt = 0;
static int16_t  g_vpad_lx = 0, g_vpad_ly = 0, g_vpad_rx = 0, g_vpad_ry = 0;

void gamepad_start(void) {}
int gamepad_connected(int user) { return user == 0 ? 1 : 0; }

int gamepad_state(int user, uint8_t out[16], int guide) {
    (void)guide;
    if (user != 0) return 0;
    pthread_mutex_lock(&g_vpad_mu);
    uint32_t pkt = g_vpad_pkt;
    uint16_t btns = g_vpad_btns;
    uint8_t lt = g_vpad_lt, rt = g_vpad_rt;
    int16_t lx = g_vpad_lx, ly = g_vpad_ly, rx = g_vpad_rx, ry = g_vpad_ry;
    pthread_mutex_unlock(&g_vpad_mu);
    {
        static int16_t prev_rx = 0, prev_ry = 0;
        AkWarpSharedState *sh = ak_shm();
        float vx = 0.f, vy = 0.f;
        ak_deadzone_vel(rx, ry, &vx, &vy);
        sh->live_vx = vx; sh->live_vy = vy;
        sh->render_vx = vx; sh->render_vy = vy;
        __atomic_store_n(&sh->render_ts_ns, ak_glue_mono_ns(), __ATOMIC_RELEASE);
        if (sh->reflex_mode != 0u && sh->draw_ahead > 0.01f) {
            float da = sh->draw_ahead;
            float lead_x = (float)rx + (float)(rx - prev_rx) * da * 0.90f + vx * da * 4200.0f;
            float lead_y = (float)ry + (float)(ry - prev_ry) * da * 0.90f + vy * da * 4200.0f;
            if (vx == 0.f && vy == 0.f) { lead_x = (float)rx; lead_y = (float)ry; }
            if (lead_x > 32767.f) lead_x = 32767.f; else if (lead_x < -32767.f) lead_x = -32767.f;
            if (lead_y > 32767.f) lead_y = 32767.f; else if (lead_y < -32767.f) lead_y = -32767.f;
            prev_rx = rx; prev_ry = ry;
            rx = (int16_t)lead_x; ry = (int16_t)lead_y;
        } else { prev_rx = rx; prev_ry = ry; }
    }
    memcpy(out + 0,  &pkt,  4);
    memcpy(out + 4,  &btns, 2);
    out[6] = lt;
    out[7] = rt;
    memcpy(out + 8,  &lx,   2);
    memcpy(out + 10, &ly,   2);
    memcpy(out + 12, &rx,   2);
    memcpy(out + 14, &ry,   2);
    return 1;
}

int gamepad_rumble(int user, uint16_t left, uint16_t right) {
    (void)user; (void)left; (void)right; return 0;
}

JNIEXPORT void JNICALL Java_com_arkhamrecomp_android_ArkhamActivity_nativeSetPad(
    JNIEnv *env, jclass cls, jint btns, jint lt, jint rt, jint lx, jint ly, jint rx, jint ry) {
    (void)env; (void)cls;
    pthread_mutex_lock(&g_vpad_mu);
    g_vpad_btns = (uint16_t)btns;
    g_vpad_lt = (uint8_t)lt;
    g_vpad_rt = (uint8_t)rt;
    g_vpad_lx = (int16_t)lx;
    g_vpad_ly = (int16_t)ly;
    g_vpad_rx = (int16_t)rx;
    g_vpad_ry = (int16_t)ry;
    g_vpad_pkt++;
    pthread_mutex_unlock(&g_vpad_mu);
    {
        AkWarpSharedState *sh = ak_shm();
        float vx = 0.f, vy = 0.f;
        ak_deadzone_vel((int16_t)rx, (int16_t)ry, &vx, &vy);
        sh->stick_rx = (float)rx / 32767.0f;
        sh->stick_ry = (float)ry / 32767.0f;
        sh->live_vx = sh->live_vx * 0.30f + vx * 0.70f;
        sh->live_vy = sh->live_vy * 0.30f + vy * 0.70f;
    }
}

JNIEXPORT void JNICALL Java_com_arkhamrecomp_android_ArkhamActivity_nativeSendKey(
    JNIEnv *env, jclass cls, jint scancode, jboolean down) {
    (void)env; (void)cls;
    SDL_Event ev;
    memset(&ev, 0, sizeof(ev));
    SDL_Window *win = SDL_GetKeyboardFocus();
    if (!win) {
        int n = 0;
        SDL_Window **wins = SDL_GetWindows(&n);
        if (wins && n > 0) win = wins[0];
        if (wins) SDL_free(wins);
    }
    ev.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    ev.key.windowID = win ? SDL_GetWindowID(win) : 1;
    ev.key.scancode = (SDL_Scancode)scancode;
    ev.key.mod = SDL_GetModState();
    ev.key.key = SDL_GetKeyFromScancode((SDL_Scancode)scancode, ev.key.mod, true);
    ev.key.down = down ? true : false;
    SDL_PushEvent(&ev);
}
void gamepad_battery(int user, uint8_t *type, uint8_t *level) { (void)user; if (type) *type = 0; if (level) *level = 0; }

// ---- GPU capture debug stub ----
void rt_gpu_capture_frame(void) {}


extern volatile uint64_t g_arkham_present_frames;
JNIEXPORT jlong JNICALL Java_com_arkhamrecomp_android_ArkhamActivity_nativeGetPresentFrames(
    JNIEnv *env, jclass cls) {
    (void)env; (void)cls;
    return (jlong)__atomic_load_n(&g_arkham_present_frames, __ATOMIC_RELAXED);
}
JNIEXPORT void JNICALL Java_com_arkhamrecomp_android_ArkhamActivity_nativeSetReflexParams(
    JNIEnv *env, jclass cls, jint mode, jint extra, jfloat strength, jfloat drawAhead, jfloat shield, jint edgeFill, jint invertY) {
    (void)env; (void)cls;
    AkWarpSharedState *sh = ak_shm();
    sh->reflex_mode   = (uint32_t)mode;
    sh->extra_frames  = (uint32_t)extra;
    sh->warp_strength = (float)strength;
    sh->draw_ahead    = (float)drawAhead;
    sh->pivot_shield  = (float)shield;
    sh->edge_fill     = (uint32_t)edgeFill;
    sh->invert_y      = (uint32_t)invertY;
}
