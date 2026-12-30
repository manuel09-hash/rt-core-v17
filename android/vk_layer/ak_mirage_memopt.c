#define _GNU_SOURCE
#include <sys/types.h>
#include <dirent.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <pthread.h>
#include <sched.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>

typedef int   (*pfn_mallopt_t)(int, int);
typedef void* (*pfn_adpf_mgr_t)(void);
typedef void* (*pfn_adpf_create_t)(void*, const int32_t*, size_t, int64_t);
typedef int   (*pfn_adpf_set_t)(void*, const int32_t*, size_t);
typedef void  (*pfn_adpf_rep_t)(void*, int64_t);

static pfn_mallopt_t  g_mallopt  = NULL;
static pfn_adpf_set_t g_adpf_set = NULL;
static pfn_adpf_rep_t g_adpf_rep = NULL;
static void          *g_adpf_ses = NULL;
static cpu_set_t      g_fast_cpus;
static cpu_set_t      g_slow_cpus;
static int            g_has_split_cpus = 0;

struct TidCpu { int32_t tid; unsigned long prev_ticks; };
static struct TidCpu g_tid_hist[0x100];

static void init_cpu_topology_and_adpf(void) {
    CPU_ZERO(&g_fast_cpus);
    CPU_ZERO(&g_slow_cpus);
    int fast_n = 0, slow_n = 0;
    for (int c = 0; c < 0x10; c++) {
        char p[0x80], buf[0x40];
        snprintf(p, sizeof(p), "/sys/devices/system/cpu/cpu%d/cpufreq/cpuinfo_max_freq", c);
        FILE *f = fopen(p, "r");
        if (!f) continue;
        long khz = 0;
        if (fgets(buf, sizeof(buf), f)) khz = atol(buf);
        fclose(f);
        if (khz >= 2350000L) { CPU_SET(c, &g_fast_cpus); fast_n++; }
        else if (khz > 0L)   { CPU_SET(c, &g_slow_cpus); slow_n++; }
    }
    if (fast_n >= 2 && slow_n >= 1) g_has_split_cpus = 1;

    void *liba = dlopen("libandroid.so", RTLD_NOW | RTLD_LOCAL);
    if (liba) {
        pfn_adpf_mgr_t fn_mgr = (pfn_adpf_mgr_t)dlsym(liba, "APerformanceHint_getManager");
        pfn_adpf_create_t fn_cr = (pfn_adpf_create_t)dlsym(liba, "APerformanceHint_createSession");
        g_adpf_set = (pfn_adpf_set_t)dlsym(liba, "APerformanceHint_setThreads");
        g_adpf_rep = (pfn_adpf_rep_t)dlsym(liba, "APerformanceHint_reportActualWorkDuration");
        if (fn_mgr && fn_cr) {
            void *mgr = fn_mgr();
            int32_t self_tid = (int32_t)getpid();
            if (mgr) g_adpf_ses = fn_cr(mgr, &self_tid, 1, 16666666LL);
        }
    }
}

static unsigned long lookup_prev_ticks(int32_t tid, unsigned long cur) {
    uint32_t h = ((uint32_t)tid * 2654435761u) & 0xFFu;
    for (uint32_t i = 0; i < 0x100; i++) {
        uint32_t idx = (h + i) & 0xFFu;
        if ((g_tid_hist + idx)->tid == tid) {
            unsigned long pv = (g_tid_hist + idx)->prev_ticks;
            (g_tid_hist + idx)->prev_ticks = cur;
            return cur >= pv ? (cur - pv) : 0ul;
        }
        if ((g_tid_hist + idx)->tid == 0) {
            (g_tid_hist + idx)->tid = tid;
            (g_tid_hist + idx)->prev_ticks = cur;
            return cur;
        }
    }
    return 0ul;
}

static int pin_hot_threads_and_boost(void) {
    DIR *d = opendir("/proc/self/task");
    if (!d) return 0;
    struct { int32_t tid; unsigned long dt; } top[0x8];
    memset(top, 0, sizeof(top));
    int32_t self_gov = (int32_t)syscall(178);
    if (g_has_split_cpus) sched_setaffinity(self_gov, sizeof(cpu_set_t), &g_slow_cpus);

    struct dirent *de;
    while ((de = readdir(d)) != NULL) {
        int32_t tid = atoi(de->d_name);
        if (tid <= 0 || tid == self_gov) continue;
        char sp[0x60], sb[0x200];
        snprintf(sp, sizeof(sp), "/proc/self/task/%d/stat", tid);
        int fd = open(sp, O_RDONLY);
        if (fd < 0) continue;
        ssize_t n = read(fd, sb, sizeof(sb) - 1);
        close(fd);
        if (n <= 16) continue;
        *(sb + n) = 0;
        char *rp = strrchr(sb, ')');
        if (!rp) continue;
        unsigned long ut = 0, st = 0;
        if (sscanf(rp + 2, "%*c %*d %*d %*d %*d %*d %*u %*u %*u %*u %*u %lu %lu", &ut, &st) != 2) continue;
        unsigned long dt = lookup_prev_ticks(tid, ut + st);
        if (dt >= 4ul) {
            for (int k = 0; k < 0x6; k++) {
                if (dt > (top + k)->dt) {
                    for (int m = 0x5; m > k; m--) *(top + m) = *(top + m - 1);
                    (top + k)->tid = tid;
                    (top + k)->dt  = dt;
                    break;
                }
            }
        } else if (dt == 0ul && g_has_split_cpus) {
            sched_setaffinity(tid, sizeof(cpu_set_t), &g_slow_cpus);
        }
    }
    closedir(d);

    int32_t hot_tids[0x8];
    size_t hc = 0;
    for (int k = 0; k < 0x6; k++) {
        int32_t t = (top + k)->tid;
        if (t > 0) {
            if (g_has_split_cpus) sched_setaffinity(t, sizeof(cpu_set_t), &g_fast_cpus);
            setpriority(PRIO_PROCESS, (id_t)t, -10);
            *(hot_tids + hc) = t;
            hc++;
        }
    }
    if (hc > 0 && g_adpf_ses) {
        if (g_adpf_set) g_adpf_set(g_adpf_ses, hot_tids, hc);
        if (g_adpf_rep) g_adpf_rep(g_adpf_ses, 23000000LL);
    }
    return (int)hc;
}

static long get_self_rss_mb(void) {
    FILE *f = fopen("/proc/self/status", "r");
    if (!f) return 0;
    char ln[0xA0]; long kb = 0;
    while (fgets(ln, sizeof(ln), f)) {
        if (!strncmp(ln, "VmRSS:", 6)) { kb = atol(ln + 6); break; }
    }
    fclose(f);
    return kb >> 10;
}

static long read_sys_used_mb(long *out_avl) {
    FILE *f = fopen("/proc/meminfo", "r");
    if (!f) return 0;
    long tot = 0, avl = 0; char ln[0xA0];
    while (fgets(ln, sizeof(ln), f)) {
        if (!strncmp(ln, "MemTotal:", 9)) tot = atol(ln + 9) >> 10;
        else if (!strncmp(ln, "MemAvailable:", 13)) avl = atol(ln + 13) >> 10;
        if (tot && avl) break;
    }
    fclose(f);
    if (out_avl) *out_avl = avl;
    return (tot > avl) ? (tot - avl) : 0;
}

static void drop_stream_pagecache(void) {
    DIR *d = opendir("/proc/self/fd");
    if (!d) return;
    struct dirent *de; char lp[0x60], tg[0x180];
    while ((de = readdir(d)) != NULL) {
        int fd = atoi(de->d_name);
        if (fd <= 2) continue;
        snprintf(lp, sizeof(lp), "/proc/self/fd/%d", fd);
        ssize_t n = readlink(lp, tg, sizeof(tg) - 1);
        if (n <= 4) continue;
        *(tg + n) = 0;
        if (strstr(tg, ".upk") || strstr(tg, ".tfc") || strstr(tg, ".usm") ||
            strstr(tg, ".bnk") || strstr(tg, ".pack") || strstr(tg, ".bin") || strstr(tg, ".exe")) {
            posix_fadvise(fd, 0, 0, 4);
        }
    }
    closedir(d);
}

static void wicked_vm_trim(int do_cold) {
    FILE *f = fopen("/proc/self/maps", "r");
    if (!f) return;
    char ln[0x200];
    while (fgets(ln, sizeof(ln), f)) {
        unsigned long lo = 0, hi = 0; char prm[0x8] = {0};
        if (sscanf(ln, "%lx-%lx %4s", &lo, &hi, prm) != 3 || hi <= lo) continue;
        size_t sz = (size_t)(hi - lo);
        if (*prm == 'r' && *(prm + 1) == '-' && *(prm + 2) == 'x' && *(prm + 3) == 'p') {
            if (do_cold && strstr(ln, "libarkham_knight.so") && sz >= (16u << 20)) {
                madvise((void *)(uintptr_t)lo, sz, 20);
            }
        } else if (lo <= 0x140001000ul && hi >= 0x142400000ul && *(prm + 1) == 'w') {
            madvise((void *)(uintptr_t)0x140001000ul, 0x2300000ul, 21);
        }
    }
    fclose(f);
}

static long read_cpu_cur_mhz(int c) {
    char p[0x80], b[0x40];
    snprintf(p, sizeof(p), "/sys/devices/system/cpu/cpu%d/cpufreq/scaling_cur_freq", c);
    FILE *f = fopen(p, "r");
    if (!f) return 0;
    long khz = 0;
    if (fgets(b, sizeof(b), f)) khz = atol(b);
    fclose(f);
    return khz / 1000L;
}

static void write_xray_and_cpu(int sec, int hot_n) {
    FILE *f = fopen("/proc/self/smaps", "r");
    if (!f) return;
    long b_gpu = 0, b_ak = 0, b_clr = 0, b_scudo = 0, b_anon = 0, b_vk = 0, b_file = 0;
    int cat = 3; char ln[0x180];
    while (fgets(ln, sizeof(ln), f)) {
        char c0 = *ln;
        if ((c0 >= '0' && c0 <= '9') || (c0 >= 'a' && c0 <= 'f')) {
            if (strstr(ln, "kgsl") || strstr(ln, "dmabuf")) cat = 0;
            else if (strstr(ln, "libarkham_knight")) cat = 1;
            else if (strstr(ln, "coreclr") || strstr(ln, "BmSDK") || strstr(ln, "bmsdk_rt")) cat = 6;
            else if (strstr(ln, "scudo") || strstr(ln, "libc_malloc")) cat = 2;
            else if (strstr(ln, "dxvk") || strstr(ln, "vulkan") || strstr(ln, "freedreno") || strstr(ln, "adreno")) cat = 4;
            else if (strchr(ln, '/') != NULL) cat = 5;
            else cat = 3;
        } else if (!strncmp(ln, "Rss:", 4)) {
            long kb = atol(ln + 4);
            if (cat == 0) b_gpu += kb;
            else if (cat == 1) b_ak += kb;
            else if (cat == 2) b_scudo += kb;
            else if (cat == 4) b_vk += kb;
            else if (cat == 5) b_file += kb;
            else if (cat == 6) b_clr += kb;
            else b_anon += kb;
        }
    }
    fclose(f);
    long avl = 0, sys_mb = read_sys_used_mb(&avl), rss = get_self_rss_mb();
    long x4_mhz = read_cpu_cur_mhz(7), big_mhz = read_cpu_cur_mhz(5);
    FILE *o = fopen("/sdcard/Download/ArkhamKnightRecomp/ak_smaps_xray.txt", "w");
    if (o) {
        fprintf(o, "t=%ds | CPU X4=%ldMHz Big=%ldMHz pinnedHot=%d | AppRSS=%ldMB SysUsed=%ldMB Free=%ldMB%c",
            sec, x4_mhz, big_mhz, hot_n, rss, sys_mb, avl, 10);
        fprintf(o, "  GPU_KGSL_DMABUF       = %ld MB%c", b_gpu >> 10, 10);
        fprintf(o, "  UE3_VirtualAlloc_Anon = %ld MB%c", b_anon >> 10, 10);
        fprintf(o, "  Scudo_Native_Malloc   = %ld MB%c", b_scudo >> 10, 10);
        fprintf(o, "  AOT_libarkham_knight  = %ld MB%c", b_ak >> 10, 10);
        fprintf(o, "  BmSDK_NoRoslyn_Host   = %ld MB%c", b_clr >> 10, 10);
        fprintf(o, "  DXVK_Turnip_Driver    = %ld MB%c", b_vk >> 10, 10);
        fprintf(o, "  Mapped_Files_Other    = %ld MB%c", b_file >> 10, 10);
        fclose(o);
    }
}

static void *wicked_cpu_ram_gov(void *arg) {
    (void)arg;
    init_cpu_topology_and_adpf();
    int sec = 0;
    for (;;) {
        sleep(2);
        sec += 2;
        int hot_n = pin_hot_threads_and_boost();
        drop_stream_pagecache();
        if (sec == 6 || (sec % 12) == 0) {
            wicked_vm_trim(sec >= 24);
            if (g_mallopt) g_mallopt(-104, 0);
        }
        if ((sec % 6) == 0) write_xray_and_cpu(sec, hot_n);
    }
    return NULL;
}

__attribute__((constructor)) static void wicked_boot_init(void) {
    setenv("AK_MEMOPT_TOTAL_MB", "4608", 1);
    setenv("AK_MEMOPT_AVAIL_MB", "640", 1);
    setenv("DOTNET_GCHeapHardLimit", "0x04000000", 1);
    setenv("DOTNET_GCConserveMemory", "9", 1);
    setenv("DOTNET_gcServer", "0", 1);
    setenv("DOTNET_TieredPGO", "0", 1);
    setenv("MESA_SHADER_CACHE_MAX_SIZE", "128M", 1);
    setenv("TU_DEBUG", "noconform", 1);
    setenv("DXVK_CONFIG",
        "dxgi.maxDeviceMemory = 1024; dxgi.maxSharedMemory = 512; "
        "dxvk.maxChunkSize = 8; dxvk.maxMemoryBudget = 1024; "
        "dxvk.numCompilerThreads = 2; dxvk.enableMemoryDefrag = True; "
        "dxvk.enableGraphicsPipelineLibrary = Auto; dxvk.trackPipelineLifetime = True; "
        "d3d11.relaxedBarriers = True; d3d11.ignoreGraphicsBarriers = True; "
        "d3d11.constantBufferRangeCheck = False; d3d11.maxImplicitDiscardSize = 64; "
        "d3d11.maxFrameLatency = 2; dxgi.syncInterval = 0; dxgi.tearFree = False", 1);
    g_mallopt = (pfn_mallopt_t)dlsym(RTLD_DEFAULT, "mallopt");
    if (g_mallopt) { g_mallopt(-100, 0); g_mallopt(-104, 0); }
    pthread_t t;
    if (pthread_create(&t, NULL, wicked_cpu_ram_gov, NULL) == 0) pthread_detach(t);
}
