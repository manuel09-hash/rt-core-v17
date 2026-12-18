#define _GNU_SOURCE
#include <dlfcn.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "rt.h"

// ---- MSVC 2010 CRT data imports ----
static char g_acmdln_buf[512] = "BatmanAK.exe";
static uint16_t g_wcmdln_buf[64] = {'B','a','t','m','a','n','A','K','.','e','x','e',0};
static uint64_t g_acmdln_ptr = 0;
static uint64_t g_wcmdln_ptr = 0;
static int g_fmode_val = 0;
static int g_commode_val = 0;
static uint64_t g_empty_env[4] = {0, 0, 0, 0};
static uint64_t g_environ_ptr = 0;
static uint64_t g_wenviron_ptr = 0;
static char g_argv0_str[] = "BatmanAK.exe";
static uint64_t g_argv_arr[4] = {0, 0, 0, 0};

uint64_t msvcr100_data_import(const char *name) {
    if (strncmp(name, "msvcr100.dll!", 13) != 0)
        return 0;
    const char *sym = name + 13;
    if (strcmp(sym, "_acmdln") == 0) {
        g_acmdln_ptr = (uint64_t)(uintptr_t)g_acmdln_buf;
        return (uint64_t)(uintptr_t)&g_acmdln_ptr;
    }
    if (strcmp(sym, "_wcmdln") == 0) {
        g_wcmdln_ptr = (uint64_t)(uintptr_t)g_wcmdln_buf;
        return (uint64_t)(uintptr_t)&g_wcmdln_ptr;
    }
    if (strcmp(sym, "_fmode") == 0)
        return (uint64_t)(uintptr_t)&g_fmode_val;
    if (strcmp(sym, "_commode") == 0)
        return (uint64_t)(uintptr_t)&g_commode_val;
    if (strcmp(sym, "_environ") == 0) {
        g_environ_ptr = (uint64_t)(uintptr_t)g_empty_env;
        return (uint64_t)(uintptr_t)&g_environ_ptr;
    }
    if (strcmp(sym, "_wenviron") == 0) {
        g_wenviron_ptr = (uint64_t)(uintptr_t)g_empty_env;
        return (uint64_t)(uintptr_t)&g_wenviron_ptr;
    }
    return 0;
}

// ---- MSVC 2010 CRT startup & helper functions ----
void I_msvcr100_dll___getmainargs(CPU *c) {
    g_argv_arr[0] = (uint64_t)(uintptr_t)g_argv0_str;
*(g_argv_arr + 1) = 0;
    if (c->rcx) *(uint32_t *)(uintptr_t)c->rcx = 1;
    if (c->rdx) *(uint64_t *)(uintptr_t)c->rdx = (uint64_t)(uintptr_t)g_argv_arr;
    if (c->r8)  *(uint64_t *)(uintptr_t)c->r8  = (uint64_t)(uintptr_t)g_empty_env;
    c->rax = 0;
}

void I_msvcr100_dll___set_app_type(CPU *c) { c->rax = 0; }
void I_msvcr100_dll___setusermatherr(CPU *c) { c->rax = 0; }
void I_msvcr100_dll__configthreadlocale(CPU *c) { c->rax = 0; }
void I_msvcr100_dll___crt_debugger_hook(CPU *c) { c->rax = 0; }
void I_msvcr100_dll__set_abort_behavior(CPU *c) { c->rax = 0; }
void I_msvcr100_dll__set_invalid_parameter_handler(CPU *c) { c->rax = 0; }
void I_msvcr100_dll__set_purecall_handler(CPU *c) { c->rax = 0; }
void I_msvcr100_dll__XcptFilter(CPU *c) { c->rax = 0; }
void I_msvcr100_dll__onexit(CPU *c) { c->rax = c->rcx; }
void I_msvcr100_dll___dllonexit(CPU *c) { c->rax = c->rcx; }
void I_msvcr100_dll__cexit(CPU *c) { c->rax = 0; }
void I_msvcr100_dll__ismbblead(CPU *c) { c->rax = 0; }

void I_msvcr100_dll__amsg_exit(CPU *c) {
    rt_log("[msvcr100] _amsg_exit(%d)", (int)c->rcx);
    exit(1);
}

void I_msvcr100_dll_wcscpy_s(CPU *c) {
    uint16_t *dst = (uint16_t *)(uintptr_t)c->rcx;
    size_t n = (size_t)c->rdx;
    const uint16_t *src = (const uint16_t *)(uintptr_t)c->r8;
    if (!dst || !src || n == 0) { c->rax = 22; return; }
    size_t i = 0;
    while (i + 1 < n && src[i]) { dst[i] = src[i]; i++; }
    dst[i] = 0;
    c->rax = 0;
}

static uint16_t wlower(uint16_t ch) {
    return (ch >= 'A' && ch <= 'Z') ? (uint16_t)(ch + 32) : ch;
}

void I_msvcr100_dll__wcsnicmp(CPU *c) {
    const uint16_t *a = (const uint16_t *)(uintptr_t)c->rcx;
    const uint16_t *b = (const uint16_t *)(uintptr_t)c->rdx;
    size_t n = (size_t)c->r8;
    for (size_t i = 0; i < n; i++) {
        uint16_t ca = wlower(a[i]);
        uint16_t cb = wlower(b[i]);
        if (ca != cb) { c->rax = (uint64_t)(int64_t)((int)ca - (int)cb); return; }
        if (ca == 0) break;
    }
    c->rax = 0;
}

static pthread_mutex_t g_crt_locks[64];
static pthread_once_t g_crt_locks_once = PTHREAD_ONCE_INIT;
static void init_crt_locks(void) {
    pthread_mutexattr_t attr;
    pthread_mutexattr_init(&attr);
    pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
    for (int i = 0; i < 64; i++) pthread_mutex_init(&g_crt_locks[i], &attr);
}
void I_msvcr100_dll__lock(CPU *c) {
    pthread_once(&g_crt_locks_once, init_crt_locks);
    pthread_mutex_lock(&g_crt_locks[c->rcx & 63]);
    c->rax = 0;
}
void I_msvcr100_dll__unlock(CPU *c) {
    pthread_once(&g_crt_locks_once, init_crt_locks);
    pthread_mutex_unlock(&g_crt_locks[c->rcx & 63]);
    c->rax = 0;
}

void I_msvcr100_dll__aligned_malloc(CPU *c) {
    size_t sz = (size_t)c->rcx;
    size_t al = (size_t)c->rdx;
    if (al < sizeof(void *)) al = sizeof(void *);
    if (sz == 0) sz = 1;
    void *p = NULL;
    if (posix_memalign(&p, al, sz) != 0) p = NULL;
    c->rax = (uint64_t)(uintptr_t)p;
}
void I_msvcr100_dll__aligned_free(CPU *c) {
    if (c->rcx) free((void *)(uintptr_t)c->rcx);
    c->rax = 0;
}

static unsigned char g_iob_buf[3 * 48];
void I_msvcr100_dll___iob_func(CPU *c) {
    c->rax = (uint64_t)(uintptr_t)g_iob_buf;
}

static void sanitize_sym(const char *src, char *dst, size_t max) {
    size_t i = 0;
    for (; src[i] && i + 1 < max; i++) {
        char ch = src[i];
        int ok = (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ||
                 (ch >= '0' && ch <= '9') || ch == '_';
        dst[i] = ok ? ch : '_';
    }
    dst[i] = 0;
}

extern gfn msvcr100_bridge_lookup(const char *sym);
gfn msvcr100_resolve(const char *name) {
    int is_crt = (strncmp(name, "msvcr100.dll!", 13) == 0);
    int is_cpp = (strncmp(name, "msvcp100.dll!", 13) == 0);
    if (!is_crt && !is_cpp)
        return NULL;
    if (is_crt) { gfn f = msvcr100_bridge_lookup(name + 13); if (f) return f; }

    static void *self = NULL;
    if (!self) {
        Dl_info info;
        if (dladdr((void *)msvcr100_resolve, &info) && info.dli_fname)
            self = dlopen(info.dli_fname, RTLD_NOLOAD | RTLD_NOW);
        if (!self) self = RTLD_DEFAULT;
    }

    char clean[256];
    sanitize_sym(name + 13, clean, sizeof clean);

    char full[320];
    if (is_cpp) {
        snprintf(full, sizeof full, "I_msvcp140_dll_%s", clean);
        return (gfn)dlsym(self, full);
    }

    static const char *prefixes[] = {
        "I_msvcr100_dll_",
        "I_ucrtbase_dll_",
        "I_vcruntime140_dll_",
        "I_api_ms_win_crt_runtime_l1_1_0_dll_",
        "I_api_ms_win_crt_stdio_l1_1_0_dll_",
        "I_api_ms_win_crt_string_l1_1_0_dll_",
        "I_api_ms_win_crt_heap_l1_1_0_dll_",
        "I_api_ms_win_crt_math_l1_1_0_dll_",
        "I_api_ms_win_crt_time_l1_1_0_dll_",
        "I_api_ms_win_crt_convert_l1_1_0_dll_",
        "I_api_ms_win_crt_locale_l1_1_0_dll_",
        "I_api_ms_win_crt_filesystem_l1_1_0_dll_",
        "I_api_ms_win_crt_environment_l1_1_0_dll_",
        "I_api_ms_win_crt_utility_l1_1_0_dll_",
        "I_api_ms_win_crt_multibyte_l1_1_0_dll_",
    };
    for (size_t i = 0; i < sizeof(prefixes) / sizeof(prefixes[0]); i++) {
        snprintf(full, sizeof full, "%s%s", prefixes[i], clean);
        void *sym = dlsym(self, full);
        if (sym) return (gfn)sym;
    }
    return NULL;
}
