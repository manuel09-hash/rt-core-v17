#define _GNU_SOURCE
#include <jni.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <dlfcn.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <zlib.h>
#include <android/log.h>

#define PW_LOG(...) do { __android_log_print(ANDROID_LOG_INFO, "AK_PREWARM", __VA_ARGS__); FILE *_f = fopen("/sdcard/Download/ak_prewarm.log", "a"); if (_f) { fprintf(_f, __VA_ARGS__); fprintf(_f, "\n"); fclose(_f); } } while(0)

typedef int32_t HRESULT;
typedef HRESULT (*PFN_D3D11CreateDevice)(void*, int, void*, uint32_t, const uint32_t*, uint32_t, uint32_t, void**, uint32_t*, void**);
typedef HRESULT (*PFN_CreateShader)(void*, const void*, size_t, void*, void**);
typedef uint32_t (*PFN_Release)(void*);

static uint32_t rd_u32(const uint8_t *p) {
    return (uint32_t)(*(p + 0)) | ((uint32_t)(*(p + 1)) << 8) | ((uint32_t)(*(p + 2)) << 16) | ((uint32_t)(*(p + 3)) << 24);
}

static int detect_dxbc_stage(const uint8_t *dxbc, uint32_t sz) {
    if (sz < 36) return -1;
    uint32_t nchunks = rd_u32(dxbc + 28);
    if (nchunks > 64) nchunks = 64;
    for (uint32_t i = 0; i < nchunks; i++) {
        uint32_t off_pos = 32 + i * 4;
        if (off_pos + 4 > sz) break;
        uint32_t coff = rd_u32(dxbc + off_pos);
        if (coff + 12 > sz) continue;
        const uint8_t *c = dxbc + coff;
        if (*(c + 0) == 'S' && *(c + 1) == 'H' && (*(c + 2) == 'E' || *(c + 2) == 'D') && (*(c + 3) == 'X' || *(c + 3) == 'R')) {
            uint32_t ver = rd_u32(c + 8);
            return (int)((ver >> 16) & 0xFFFFu);
        }
    }
    return -1;
}

static void write_prog(const char *path, uint32_t done, uint32_t total, const char *st) {
    char tmp_p[512];
    snprintf(tmp_p, sizeof(tmp_p), "%s.tmp", path);
    FILE *f = fopen(tmp_p, "w");
    if (f) { fprintf(f, "%u %u %s\n", done, total, st); fclose(f); rename(tmp_p, path); }
}

static int run_child_prewarm(const char *pack_path, const char *cache_dir, const char *prog_path, const char *lib_dir, const char *drv_path) {
    remove("/sdcard/Download/ak_prewarm.log");
    setenv("TMPDIR", cache_dir, 1);
    setenv("XDG_CACHE_HOME", cache_dir, 1);
    setenv("AK_MIRAGE_CACHE_DIR", cache_dir, 1);
    if (drv_path && *drv_path) setenv("ARKHAM_VK_DRIVER_DIR", drv_path, 1);
    setenv("ARKHAM_VK_DRIVER_NAME", "libvulkan_freedreno.so", 1);
    setenv("ARKHAM_VK_HOOK_DIR", lib_dir, 1);
    setenv("DXVK_WSI_DRIVER", "SDL3", 1);
    setenv("DXVK_SHADER_CACHE", "1", 1);
    setenv("DXVK_SHADER_CACHE_PATH", cache_dir, 1);
    setenv("MESA_SHADER_CACHE_DIR", cache_dir, 1);
    setenv("MESA_SHADER_CACHE_MAX_SIZE", "512M", 1);
    setenv("DXVK_CONFIG", "dxvk.numCompilerThreads=4;dxvk.maxChunkSize=16", 1);

    write_prog(prog_path, 0, 36970, "LOADING_TURNIP");
    PW_LOG("Start prewarm: lib_dir=%s cache=%s drv=%s", lib_dir, cache_dir, drv_path ? drv_path : "");
    char so_p[512];
    snprintf(so_p, sizeof(so_p), "%s/libSDL3.so", lib_dir); dlopen(so_p, RTLD_NOW | RTLD_GLOBAL); snprintf(so_p, sizeof(so_p), "%s/libadrenotools.so", lib_dir); dlopen(so_p, RTLD_NOW | RTLD_GLOBAL);
    snprintf(so_p, sizeof(so_p), "%s/libarkham_vk.so", lib_dir); void *h_vk = dlopen(so_p, RTLD_NOW | RTLD_GLOBAL);
    PW_LOG("dlopen libarkham_vk=%p err=%s", h_vk, h_vk ? "ok" : dlerror());
    snprintf(so_p, sizeof(so_p), "%s/libdxvk_dxgi.so", lib_dir); void *h_gi = dlopen(so_p, RTLD_NOW | RTLD_GLOBAL);
    PW_LOG("dlopen libdxvk_dxgi=%p err=%s", h_gi, h_gi ? "ok" : dlerror());
    snprintf(so_p, sizeof(so_p), "%s/libdxvk_d3d11.so", lib_dir); void *h_dx = dlopen(so_p, RTLD_NOW | RTLD_GLOBAL);
    if (!h_dx) { PW_LOG("dlopen libdxvk_d3d11 FAILED: %s", dlerror()); return -2; }
    PFN_D3D11CreateDevice pCreate = (PFN_D3D11CreateDevice)dlsym(h_dx, "D3D11CreateDevice");
    if (!pCreate) { PW_LOG("D3D11CreateDevice symbol missing"); return -3; }

    void *dev = NULL, *ctx = NULL;
    uint32_t fl_in = 0xb000u, fl_out = 0;
    HRESULT hr = pCreate(NULL, 1, NULL, 0, &fl_in, 1, 7, &dev, &fl_out, &ctx);
    PW_LOG("D3D11CreateDevice hr=0x%x dev=%p fl=0x%x", (unsigned)hr, dev, fl_out);
    if (hr < 0 || !dev) return -4;

    write_prog(prog_path, 0, 36970, "UNPACKING_DXBC");
    FILE *pf = fopen(pack_path, "rb");
    if (!pf) { PW_LOG("pack open failed: %s", pack_path); return -5; }
    fseek(pf, 0, SEEK_END); long csz = ftell(pf); fseek(pf, 0, SEEK_SET);
    uint8_t *cbuf = (uint8_t *)malloc((size_t)csz);
    if (!cbuf || fread(cbuf, 1, (size_t)csz, pf) != (size_t)csz) { fclose(pf); return -6; }
    fclose(pf);

    size_t cap = 160u * 1024u * 1024u;
    uint8_t *raw = (uint8_t *)malloc(cap);
    if (!raw) { free(cbuf); return -7; }
    z_stream zs; memset(&zs, 0, sizeof(zs));
    zs.next_in = cbuf; zs.avail_in = (uInt)csz;
    if (inflateInit(&zs) != Z_OK) { free(cbuf); free(raw); return -8; }
    size_t raw_len = 0;
    for (;;) {
        if (raw_len + (8u << 20) > cap) {
            cap += (64u << 20);
            uint8_t *nr = (uint8_t *)realloc(raw, cap);
            if (!nr) { inflateEnd(&zs); free(cbuf); free(raw); return -9; }
            raw = nr;
        }
        zs.next_out = raw + raw_len; zs.avail_out = (uInt)(cap - raw_len);
        int zr = inflate(&zs, Z_NO_FLUSH); raw_len = (size_t)zs.total_out;
        if (zr == Z_STREAM_END) break;
        if (zr != Z_OK) { inflateEnd(&zs); free(cbuf); free(raw); return -10; }
    }
    inflateEnd(&zs); free(cbuf);

    uint32_t total = 0;
    for (size_t pos = 0; pos + 32 <= raw_len; ) {
        if (*(raw + pos) == 'D' && *(raw + pos + 1) == 'X' && *(raw + pos + 2) == 'B' && *(raw + pos + 3) == 'C') {
            uint32_t ssz = rd_u32(raw + pos + 24);
            if (ssz >= 32 && pos + ssz <= raw_len) { total++; pos += ssz; continue; }
        }
        pos++;
    }
    if (total == 0) total = 1;
    PW_LOG("Unpacked %zu MB, compiling %u shaders...", raw_len >> 20, total);
    void **vt = *(void ***)dev;
    PFN_CreateShader fnVS = (PFN_CreateShader)(*(vt + 12));
    PFN_CreateShader fnGS = (PFN_CreateShader)(*(vt + 13));
    PFN_CreateShader fnPS = (PFN_CreateShader)(*(vt + 15));
    PFN_CreateShader fnHS = (PFN_CreateShader)(*(vt + 16));
    PFN_CreateShader fnDS = (PFN_CreateShader)(*(vt + 17));
    PFN_CreateShader fnCS = (PFN_CreateShader)(*(vt + 18));

    uint32_t done = 0, ok = 0;
    for (size_t pos = 0; pos + 32 <= raw_len; ) {
        if (*(raw + pos) == 'D' && *(raw + pos + 1) == 'X' && *(raw + pos + 2) == 'B' && *(raw + pos + 3) == 'C') {
            uint32_t ssz = rd_u32(raw + pos + 24);
            if (ssz >= 32 && pos + ssz <= raw_len) {
                int st = detect_dxbc_stage(raw + pos, ssz);
                PFN_CreateShader fn = (st==0)?fnPS:(st==1)?fnVS:(st==2)?fnGS:(st==3)?fnHS:(st==4)?fnDS:(st==5)?fnCS:NULL;
                if (fn) {
                    void *sh = NULL;
                    if (fn(dev, raw + pos, ssz, NULL, &sh) >= 0 && sh) {
                        void **svt = *(void ***)sh; ((PFN_Release)(*(svt + 2)))(sh); ok++;
                    }
                }
                done++;
                if ((done & 127u) == 0u || done == total) write_prog(prog_path, done, total, "COMPILING");
                pos += ssz; continue;
            }
        }
        pos++;
    }
    free(raw);
    if (ctx) { void **cvt = *(void ***)ctx; ((PFN_Release)(*(cvt + 2)))(ctx); }
    ((PFN_Release)(*(vt + 2)))(dev);
    write_prog(prog_path, total, total, "DONE");
    PW_LOG("Turnip prewarm DONE: %u/%u compiled", ok, total);
    return 0;
}

JNIEXPORT jint JNICALL Java_com_arkhamrecomp_android_LauncherActivity_nativePrewarmTurnip(
    JNIEnv *env, jclass cls, jstring jPack, jstring jCache, jstring jProg, jstring jLibDir, jstring jDrv) {
    (void)cls;
    const char *pack_p = (*env)->GetStringUTFChars(env, jPack, NULL);
    const char *cache_d = (*env)->GetStringUTFChars(env, jCache, NULL);
    const char *prog_p = (*env)->GetStringUTFChars(env, jProg, NULL);
    const char *lib_d = (*env)->GetStringUTFChars(env, jLibDir, NULL);
    const char *drv_p = (*env)->GetStringUTFChars(env, jDrv, NULL);
    pid_t pid = fork();
    int rc = -1;
    if (pid == 0) { _exit(run_child_prewarm(pack_p, cache_d, prog_p, lib_d, drv_p) == 0 ? 0 : 1); }
    else if (pid > 0) { int st = 0; waitpid(pid, &st, 0); rc = (WIFEXITED(st) && WEXITSTATUS(st) == 0) ? 0 : -11; }
    (*env)->ReleaseStringUTFChars(env, jPack, pack_p);
    (*env)->ReleaseStringUTFChars(env, jCache, cache_d);
    (*env)->ReleaseStringUTFChars(env, jProg, prog_p);
    (*env)->ReleaseStringUTFChars(env, jLibDir, lib_d);
    (*env)->ReleaseStringUTFChars(env, jDrv, drv_p);
    return rc;
}
