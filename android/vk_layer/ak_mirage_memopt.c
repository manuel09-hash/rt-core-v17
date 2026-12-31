#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <signal.h>
#include <ucontext.h>
#include <dlfcn.h>
#include <stdatomic.h>
#include <malloc.h>
#define _GNU_SOURCE
#include <sys/types.h>
#include <dirent.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <pthread.h>
static struct sigaction g_ak_prev_segv;
static _Atomic int g_ak_oob_cnt = 0;
static void ak_dxvk_mmu_shield(int sig, siginfo_t *si, void *uctx) {
    if (sig == SIGSEGV && si && uctx) {
        ucontext_t *uc = (ucontext_t *)uctx;
        uint64_t pc = (uint64_t)uc->uc_mcontext.pc;
        uint64_t *regs = (uint64_t *)uc->uc_mcontext.regs;
        uint64_t dst = *(regs + 0);
        uint64_t src = *(regs + 1);
        uint64_t len = *(regs + 2);
        uint64_t lr  = *(regs + 30);
        uint64_t addr = (uint64_t)(uintptr_t)si->si_addr;
        Dl_info di_pc, di_lr;
        int is_libc = (dladdr((void *)(uintptr_t)pc, &di_pc) && di_pc.dli_fname && strstr(di_pc.dli_fname, "libc.so"));
        int is_dxvk = (dladdr((void *)(uintptr_t)lr, &di_lr) && di_lr.dli_fname && strstr(di_lr.dli_fname, "libdxvk_d3d11.so"));
        if (is_libc && is_dxvk && dst > 0x10000ull && len > 0 && len <= 65536ull) {
            uint64_t valid = 0;
            if (addr > src && addr < src + len) valid = addr - src;
            uint8_t *d = (uint8_t *)(uintptr_t)dst;
            const uint8_t *s = (const uint8_t *)(uintptr_t)src;
            for (uint64_t i = 0; i < valid; i++) *(d + i) = *(s + i);
            for (uint64_t i = valid; i < len; i++) *(d + i) = 0;
            int n = atomic_fetch_add(&g_ak_oob_cnt, 1) + 1;
            if (n <= 16) {
                FILE *lf = fopen("/sdcard/Download/ak_oob_rescued.log", "a");
                if (lf) { fprintf(lf, "[DXVK-MMU-SHIELD] Rescued V16 OOB memcpy #%d addr=0x%llx (valid=%llu rem=%llu zero-filled)\n", n, (unsigned long long)addr, (unsigned long long)valid, (unsigned long long)(len - valid)); fclose(lf); }
            }
            *(regs + 0) = dst;
            uc->uc_mcontext.pc = lr;
            return;
        }
    }
    if (g_ak_prev_segv.sa_flags & SA_SIGINFO) {
        if (g_ak_prev_segv.sa_sigaction && g_ak_prev_segv.sa_sigaction != ak_dxvk_mmu_shield)
            g_ak_prev_segv.sa_sigaction(sig, si, uctx);
    } else if (g_ak_prev_segv.sa_handler && g_ak_prev_segv.sa_handler != SIG_DFL && g_ak_prev_segv.sa_handler != SIG_IGN) {
        g_ak_prev_segv.sa_handler(sig);
    } else {
        signal(sig, SIG_DFL); raise(sig);
    }
}
static void ak_ensure_dxvk_shield(void) {
    mallopt(-100, 1); mallopt(-104, 0);
    struct sigaction cur;
    if (sigaction(SIGSEGV, NULL, &cur) == 0 && cur.sa_sigaction != ak_dxvk_mmu_shield) {
        g_ak_prev_segv = cur;
        struct sigaction sa;
        memset(&sa, 0, sizeof(sa));
        sa.sa_sigaction = ak_dxvk_mmu_shield;
        sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
        sigaction(SIGSEGV, &sa, NULL);
    }
}

#include <sched.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <sys/time.h>
#include <ucontext.h>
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

struct TidCpu { int32_t tid; unsigned long prev_ticks; char name[0x18]; int last_cpu; char state; unsigned long last_dt; };
static struct TidCpu g_tid_hist[0x100];

/* Lock-free async-signal-safe True On-CPU Hardware PC ringbuffer */
static volatile uint64_t g_pc_ring[0x1000];
static volatile uint32_t g_pc_wr = 0;
static volatile uint64_t g_prof_total = 0;

static inline void enable_arm64_fpcr_fz(void) {
    uint64_t fpcr = 0;
    __asm__ __volatile__("mrs %0, fpcr" : "=r"(fpcr));
    if (!(fpcr & (1ULL << 24))) {
        fpcr |= (1ULL << 24);
        __asm__ __volatile__("msr fpcr, %0" :: "r"(fpcr));
    }
}

static void sigprof_true_cpu_handler(int sig, siginfo_t *si, void *uctx) {
    (void)sig; (void)si;
    enable_arm64_fpcr_fz();
    if (!uctx) return;
    ucontext_t *uc = (ucontext_t *)uctx;
    uint64_t pc = (uint64_t)uc->uc_mcontext.pc;
    if (pc > 0x1000ULL) {
        uint32_t idx = __atomic_fetch_add(&g_pc_wr, 1u, __ATOMIC_RELAXED) & 0xFFFu;
        *(g_pc_ring + idx) = pc;
        __atomic_fetch_add(&g_prof_total, 1ULL, __ATOMIC_RELAXED);
    }
}

static void start_true_cpu_profiler(void) {
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_sigaction = sigprof_true_cpu_handler;
    sa.sa_flags = SA_SIGINFO | SA_RESTART;
    sigemptyset(&sa.sa_mask);
    if (sigaction(SIGPROF, &sa, NULL) == 0) {
        struct itimerval itv;
        itv.it_interval.tv_sec = 0;
        itv.it_interval.tv_usec = 4000; /* 250 Hz True On-CPU sampling */
        itv.it_value = itv.it_interval;
        setitimer(ITIMER_PROF, &itv, NULL);
    }
}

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

static struct TidCpu* update_tid_rec(int32_t tid, unsigned long cur, const char *nm, char st, int cpu_id) {
    uint32_t h = ((uint32_t)tid * 2654435761u) & 0xFFu;
    for (uint32_t i = 0; i < 0x100; i++) {
        uint32_t idx = (h + i) & 0xFFu;
        struct TidCpu *e = g_tid_hist + idx;
        if (e->tid == tid || e->tid == 0) {
            unsigned long pv = e->tid ? e->prev_ticks : cur;
            e->tid = tid;
            e->prev_ticks = cur;
            e->last_dt = cur >= pv ? (cur - pv) : 0ul;
            e->state = st;
            e->last_cpu = cpu_id;
            strncpy(e->name, nm, 0x17);
            *(e->name + 0x17) = 0;
            return e;
        }
    }
    return NULL;
}

static int pin_hot_threads_and_boost(int dump_true_cpu, int sec) {
    DIR *d = opendir("/proc/self/task");
    if (!d) return 0;
    struct TidCpu *top[0x10];
    memset(top, 0, sizeof(top));
    unsigned long sum_dt = 0;
    int32_t self_gov = (int32_t)syscall(178);
    if (g_has_split_cpus) sched_setaffinity(self_gov, sizeof(cpu_set_t), &g_slow_cpus);

    struct dirent *de;
    while ((de = readdir(d)) != NULL) {
        int32_t tid = atoi(de->d_name);
        if (tid <= 0 || tid == self_gov) continue;
        char sp[0x60], sb[0x240];
        snprintf(sp, sizeof(sp), "/proc/self/task/%d/stat", tid);
        int fd = open(sp, O_RDONLY);
        if (fd < 0) continue;
        ssize_t n = read(fd, sb, sizeof(sb) - 1);
        close(fd);
        if (n <= 16) continue;
        *(sb + n) = 0;
        char *lp = strchr(sb, '(');
        char *rp = strrchr(sb, ')');
        if (!lp || !rp || rp <= lp) continue;
        char tname[0x18];
        size_t nlen = (size_t)(rp - lp - 1);
        if (nlen > 0x17) nlen = 0x17;
        memcpy(tname, lp + 1, nlen);
        *(tname + nlen) = 0;

        char st = 'S';
        unsigned long ut = 0, stime = 0;
        int psr = -1;
        if (sscanf(rp + 2, "%c %*d %*d %*d %*d %*d %*u %*u %*u %*u %*u %lu %lu %*d %*d %*d %*d %*d %*d %*u %*u %*d %*u %*u %*u %*u %*u %*u %*u %*u %*u %*u %*u %*u %*u %*d %d",
                   &st, &ut, &stime, &psr) < 3) continue;

        struct TidCpu *rec = update_tid_rec(tid, ut + stime, tname, st, psr);
        if (!rec) continue;
        unsigned long dt = rec->last_dt;
        sum_dt += dt;
        if (dt >= 2ul) {
            for (int k = 0; k < 0xA; k++) {
                if (!*(top + k) || dt > (*(top + k))->last_dt) {
                    for (int m = 0x9; m > k; m--) *(top + m) = *(top + m - 1);
                    *(top + k) = rec;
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
        struct TidCpu *r = *(top + k);
        if (r && r->tid > 0 && r->last_dt >= 3ul) {
            if (g_has_split_cpus) sched_setaffinity(r->tid, sizeof(cpu_set_t), &g_fast_cpus);
            setpriority(PRIO_PROCESS, (id_t)r->tid, -10);
            *(hot_tids + hc) = r->tid;
            hc++;
        }
    }
    if (hc > 0 && g_adpf_ses) {
        if (g_adpf_set) g_adpf_set(g_adpf_ses, hot_tids, hc);
        if (g_adpf_rep) g_adpf_rep(g_adpf_ses, 23000000LL);
    }

    if (dump_true_cpu) {
        struct MapSeg { unsigned long lo, hi, foff; char lib[0x30]; } segs[0x80];
        int nseg = 0;
        FILE *mf = fopen("/proc/self/maps", "r");
        if (mf) {
            char mln[0x200];
            while (fgets(mln, sizeof(mln), mf) && nseg < 0x80) {
                unsigned long lo = 0, hi = 0, foff = 0; char prm[0x8] = {0};
                if (sscanf(mln, "%lx-%lx %4s %lx", &lo, &hi, prm, &foff) == 4 && *(prm + 2) == 'x') {
                    char *sl = strrchr(mln, '/');
                    char *nl = strchr(mln, 10);
                    if (nl) *nl = 0;
                    (segs + nseg)->lo = lo; (segs + nseg)->hi = hi; (segs + nseg)->foff = foff;
                    strncpy((segs + nseg)->lib, sl ? (sl + 1) : "jit_anon", 0x2F);
                    *((segs + nseg)->lib + 0x2F) = 0;
                    nseg++;
                }
            }
            fclose(mf);
        }

        long c_ak = 0, c_dxvk = 0, c_tu = 0, c_libc = 0, c_clr = 0, c_oth = 0, c_tot = 0;
        struct { uint64_t bucket; uint32_t cnt; char lib[0x24]; } bkts[0x40];
        memset(bkts, 0, sizeof(bkts));

        for (int i = 0; i < 0x1000; i++) {
            uint64_t pc = *(g_pc_ring + i);
            if (!pc) continue;
            c_tot++;
            const char *lnm = "jit_anon";
            uint64_t rel = pc;
            for (int s = 0; s < nseg; s++) {
                if (pc >= (segs + s)->lo && pc < (segs + s)->hi) {
                    lnm = (segs + s)->lib;
                    rel = (pc - (segs + s)->lo) + (segs + s)->foff;
                    break;
                }
            }
            if (strstr(lnm, "arkham_knight")) c_ak++;
            else if (strstr(lnm, "dxvk")) c_dxvk++;
            else if (strstr(lnm, "freedreno") || strstr(lnm, "vulkan") || strstr(lnm, "adreno")) c_tu++;
            else if (strstr(lnm, "libc.so")) c_libc++;
            else if (strstr(lnm, "coreclr") || strstr(lnm, "jit")) c_clr++;
            else c_oth++;

            uint64_t bk = rel & ~0xFFULL; /* 256-byte function hot region */
            int placed = 0;
            for (int b = 0; b < 0x40; b++) {
                if ((bkts + b)->cnt > 0 && (bkts + b)->bucket == bk) { (bkts + b)->cnt++; placed = 1; break; }
            }
            if (!placed) {
                int min_i = 0;
                for (int b = 1; b < 0x40; b++) if ((bkts + b)->cnt < (bkts + min_i)->cnt) min_i = b;
                if ((bkts + min_i)->cnt <= 1) {
                    (bkts + min_i)->bucket = bk;
                    (bkts + min_i)->cnt = 1;
                    strncpy((bkts + min_i)->lib, lnm, 0x23);
                }
            }
        }

        FILE *tf = fopen("/sdcard/Download/ArkhamKnightRecomp/ak_true_cpu.txt", "w");
        if (tf) {
            fprintf(tf, "=== TRUE ON-CPU HARDWARE PROFILE (t=%ds, total_samples=%llu) ===%c",
                sec, (unsigned long long)g_prof_total, 10);
            if (c_tot > 0) {
                fprintf(tf, "LIBRARY CPU SHARE: arkham_knight=%ld%% | dxvk=%ld%% | turnip_vk=%ld%% | libc=%ld%% | clr_jit=%ld%% | other=%ld%%%c",
                    (c_ak * 100) / c_tot, (c_dxvk * 100) / c_tot, (c_tu * 100) / c_tot,
                    (c_libc * 100) / c_tot, (c_clr * 100) / c_tot, (c_oth * 100) / c_tot, 10);
            }
            fprintf(tf, "--- TOP THREADS BY REAL KERNEL TICKS (sum=%lu) ---%c", sum_dt, 10);
            for (int k = 0; k < 0xA; k++) {
                struct TidCpu *r = *(top + k);
                if (!r) break;
                unsigned long pct = sum_dt ? ((r->last_dt * 100ul) / sum_dt) : 0ul;
                fprintf(tf, "  #%d tid=%d name=%s state=%c core=cpu%d ticks=%lu (%lu%%)%c",
                    k + 1, r->tid, r->name, r->state, r->last_cpu, r->last_dt, pct, 10);
            }
            fprintf(tf, "--- TOP REAL ARM64 HARDWARE PC OFFSETS ---%c", 10);
            for (int pass = 0; pass < 0xC; pass++) {
                int best = -1;
                for (int b = 0; b < 0x40; b++) {
                    if ((bkts + b)->cnt > 0 && (best < 0 || (bkts + b)->cnt > (bkts + best)->cnt)) best = b;
                }
                if (best < 0 || (bkts + best)->cnt < 2) break;
                fprintf(tf, "  %s + 0x%llx  hits=%u (%ld%%)%c",
                    (bkts + best)->lib, (unsigned long long)(bkts + best)->bucket,
                    (bkts + best)->cnt, c_tot ? (((long)(bkts + best)->cnt * 100L) / c_tot) : 0L, 10);
                (bkts + best)->cnt = 0;
            }
            fclose(tf);
        }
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

static long read_kgsl_proc_mb(void) {
    char p[0x80], b[0x40];
    long sum_b = 0;
    const char *files[0x2] = { "gpumem_mapped", "gpumem_unmapped" };
    for (int i = 0; i < 0x2; i++) {
        snprintf(p, sizeof(p), "/sys/class/kgsl/kgsl-3d0/proc/%d/%s", (int)getpid(), *(files + i));
        FILE *f = fopen(p, "r");
        if (f) {
            if (fgets(b, sizeof(b), f)) sum_b += atol(b);
            fclose(f);
        }
    }
    return sum_b >> 20;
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
    long avl = 0, sys_mb = read_sys_used_mb(&avl), rss = get_self_rss_mb(), kgsl_tot = read_kgsl_proc_mb();
    long x4_mhz = read_cpu_cur_mhz(7), big_mhz = read_cpu_cur_mhz(5);
    FILE *o = fopen("/sdcard/Download/ArkhamKnightRecomp/ak_smaps_xray.txt", "w");
    if (o) {
        fprintf(o, "t=%ds | CPU X4=%ldMHz Big=%ldMHz pinnedHot=%d | AppRSS=%ldMB KGSL_Total=%ldMB SysUsed=%ldMB Free=%ldMB%c",
            sec, x4_mhz, big_mhz, hot_n, rss, kgsl_tot, sys_mb, avl, 10);
        fprintf(o, "  GPU_Mapped_In_RSS     = %ld MB%c", b_gpu >> 10, 10);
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
    enable_arm64_fpcr_fz();
    init_cpu_topology_and_adpf();
    int sec = 0, prof_on = 0;
    for (;;) {
        sleep(2);
        sec += 2;
        if (!prof_on && sec >= 10) { start_true_cpu_profiler(); prof_on = 1; }
        int hot_n = pin_hot_threads_and_boost((sec % 6) == 0, sec);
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
    enable_arm64_fpcr_fz();
    setenv("AK_MEMOPT_TOTAL_MB", "5120", 1);
    setenv("AK_MEMOPT_AVAIL_MB", "1024", 1);
    setenv("DOTNET_GCHeapHardLimit", "0x0C000000", 1);
    setenv("DOTNET_GCConserveMemory", "9", 1);
    setenv("DOTNET_gcServer", "0", 1);
    setenv("DOTNET_TieredPGO", "0", 1);
    setenv("MESA_SHADER_CACHE_MAX_SIZE", "128M", 1);
    setenv("TU_DEBUG", "noconform", 1);
    setenv("DXVK_CONFIG",
        "dxgi.maxDeviceMemory = 1792; dxgi.maxSharedMemory = 768; "
        "dxvk.maxChunkSize = 16; dxvk.maxMemoryBudget = 1792; "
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

static void *ak_shield_watchdog_thr(void *arg) {
    (void)arg;
    for (;;) { ak_ensure_dxvk_shield(); usleep(200000); }
    return NULL;
}
__attribute__((constructor)) static void ak_shield_ctor(void) {
    ak_ensure_dxvk_shield();
    pthread_t th;
    if (pthread_create(&th, NULL, ak_shield_watchdog_thr, NULL) == 0) pthread_detach(th);
}

#include <dirent.h>
#include <fcntl.h>
#include <malloc.h>
static void ak_purge_upk_pagecache(void) {
    DIR *d = opendir("/proc/self/fd");
    if (!d) return;
    struct dirent *de;
    char lp[64], tgt[512];
    while ((de = readdir(d)) != NULL) {
        int fd = atoi(de->d_name);
        if (fd < 3) continue;
        snprintf(lp, sizeof(lp), "/proc/self/fd/%d", fd);
        ssize_t n = readlink(lp, tgt, sizeof(tgt) - 1);
        if (n <= 4) continue;
        *(tgt + n) = 0;
        if (strstr(tgt, ".upk") || strstr(tgt, ".tfc") || strstr(tgt, ".bik") || strstr(tgt, ".pcc") || strstr(tgt, ".xxx")) {
            posix_fadvise(fd, 0, 0, POSIX_FADV_DONTNEED);
        }
    }
    closedir(d);
    mallopt(-100, 1);
}
static void *ak_upk_fadv_thr(void *arg) {
    (void)arg;
    for (;;) { sleep(3); ak_purge_upk_pagecache(); }
    return NULL;
}
__attribute__((constructor)) static void ak_upk_fadv_ctor(void) {
    pthread_t th;
    if (pthread_create(&th, NULL, ak_upk_fadv_thr, NULL) == 0) pthread_detach(th);
}
