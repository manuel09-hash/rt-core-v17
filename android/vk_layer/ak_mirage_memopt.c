#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <dirent.h>
#include <dlfcn.h>
#include <pthread.h>
#include <sys/mman.h>
typedef int (*pfn_mallopt_t)(int, int);
static pfn_mallopt_t g_mallopt = NULL;
static long read_sys_used_mb(long *out_avl) {
    FILE *f = fopen("/proc/meminfo", "r");
    if (!f) return 0;
    long tot = 0, avl = 0; char ln[160];
    while (fgets(ln, sizeof(ln), f)) {
        if (!strncmp(ln, "MemTotal:", 9)) tot = atol(ln + 9) >> 10;
        else if (!strncmp(ln, "MemAvailable:", 13)) avl = atol(ln + 13) >> 10;
        if (tot && avl) break;
    }
    fclose(f);
    if (out_avl) *out_avl = avl;
    return (tot > avl) ? (tot - avl) : 0;
}
static long read_kgsl_mb(void) {
    FILE *f = fopen("/sys/class/kgsl/kgsl/page_alloc", "r");
    if (!f) return 0;
    long long b = 0; if (fscanf(f, "%lld", &b) != 1) b = 0;
    fclose(f); return (long)(b >> 20);
}
static void mirage_drop_fd_pagecache(void) {
    DIR *d = opendir("/proc/self/fd");
    if (!d) return;
    struct dirent *de; char lp[128], tg[384];
    while ((de = readdir(d)) != NULL) {
        int fd = atoi(de->d_name);
        if (fd <= 2) continue;
        snprintf(lp, sizeof(lp), "/proc/self/fd/%d", fd);
        ssize_t n = readlink(lp, tg, sizeof(tg) - 1);
        if (n <= 4) continue;
        *(tg + n) = 0;
        if (strstr(tg, ".upk") || strstr(tg, ".tfc") || strstr(tg, ".usm") || strstr(tg, ".bnk")) {
            posix_fadvise(fd, 0, 0, 4);
        }
    }
    closedir(d);
}
static void mirage_cold_anon_sweep(int aggr) {
    FILE *f = fopen("/proc/self/maps", "r");
    if (!f) return;
    char ln[512]; size_t min_sz = aggr ? (4u << 20) : (16u << 20);
    while (fgets(ln, sizeof(ln), f)) {
        char *e1 = NULL, *e2 = NULL;
        unsigned long lo = strtoul(ln, &e1, 16);
        if (!e1 || *e1 != '-') continue;
        unsigned long hi = strtoul(e1 + 1, &e2, 16);
        if (!e2 || *e2 != ' ' || hi <= lo || (hi - lo) < min_sz) continue;
        const char *pm = e2 + 1;
        if (*pm != 'r' || *(pm + 3) != 'p') continue;
        if (strstr(ln, "stack") || strstr(ln, "kgsl") || strstr(ln, "dmabuf") || strstr(ln, ".so")) continue;
        if (strstr(ln, "anon:libc_malloc") || strstr(ln, "anon:scudo") || strstr(ln, "anon:dalvik") || strchr(pm + 4, '/') == NULL) {
            madvise((void *)(uintptr_t)lo, (size_t)(hi - lo), 20);
        }
    }
    fclose(f);
}
static void *mirage_ram_gov(void *arg) {
    (void)arg; int tick = 0;
    for (;;) {
        sleep(3); tick += 3;
        if (g_mallopt) g_mallopt(-101, 0);
        long avl = 0, used = read_sys_used_mb(&avl);
        if (used >= 8150) mirage_drop_fd_pagecache();
        if (used >= 8600 || avl <= 2300) mirage_cold_anon_sweep(used >= 8950);
        if (tick >= 12) {
            tick = 0;
            FILE *lf = fopen("/sdcard/Download/ArkhamKnightRecomp/ak_memopt.log", "a");
            if (lf) {
                fprintf(lf, "[MirageRAM] sys=%ldMB free=%ldMB kgsl=%ldMB\n", used, avl, read_kgsl_mb());
                fclose(lf);
            }
        }
    }
    return NULL;
}
__attribute__((constructor)) static void mirage_memopt_boot(void) {
    setenv("DOTNET_GCHeapHardLimit", "0x04000000", 1);
    setenv("DOTNET_GCConserveMemory", "9", 1);
    setenv("DOTNET_gcServer", "0", 1);
    setenv("AK_MEMOPT_TOTAL_MB", "5120", 1);
    setenv("AK_MEMOPT_AVAIL_MB", "640", 1);
    setenv("DXVK_CONFIG", "d3d11.maxDeviceMemory = 1408; d3d11.maxSharedMemory = 640; dxvk.maxChunkSize = 8; dxvk.numCompilerThreads = 3; dxvk.enableMemoryDefrag = True; d3d11.maxImplicitDiscardSize = 48; d3d11.cachedDynamicResources = a; d3d11.maxFrameLatency = 2; dxvk.trackPipelineLifetime = True", 1);
    g_mallopt = (pfn_mallopt_t)dlsym(RTLD_DEFAULT, "mallopt");
    if (g_mallopt) { g_mallopt(-100, 0); g_mallopt(-101, 0); }
    FILE *lf = fopen("/sdcard/Download/ArkhamKnightRecomp/ak_memopt.log", "w");
    if (lf) { fputs("[MirageRAM] Cloud NDK Active: UE3=5GB/640MB CoreCLR=64MB DXVK=1408MB+Defrag\n", lf); fclose(lf); }
    pthread_t t; if (pthread_create(&t, NULL, mirage_ram_gov, NULL) == 0) pthread_detach(t);
}
