#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "rt.h"

extern void I_kernel32_dll_CreateDirectoryW(CPU *c);

// ---- kernel32 missing helper ----
void I_kernel32_dll_lstrlenW(CPU *c) {
    const uint16_t *s = (const uint16_t *)PTR(A0);
    size_t n = 0;
    if (s) while (s[n]) n++;
    RET(n);
}

// ---- memory ops ----
void I_msvcr100_dll_memcpy(CPU *c) {
    if (A0 && A1 && A2) memcpy(PTR(A0), PTR(A1), (size_t)A2);
    RET(A0);
}
void I_msvcr100_dll_memmove(CPU *c) {
    if (A0 && A1 && A2) memmove(PTR(A0), PTR(A1), (size_t)A2);
    RET(A0);
}
void I_msvcr100_dll_memset(CPU *c) {
    if (A0 && A2) memset(PTR(A0), (int)(A1 & 0xFF), (size_t)A2);
    RET(A0);
}
void I_msvcr100_dll_memcmp(CPU *c) {
    RET((int64_t)memcmp(PTR(A0), PTR(A1), (size_t)A2));
}
void I_msvcr100_dll_memchr(CPU *c) {
    void *p = memchr(PTR(A0), (int)(A1 & 0xFF), (size_t)A2);
    RET(G(p));
}

// ---- float math ----
void I_msvcr100_dll_powf(CPU *c)   { RETF(powf(AF(0), AF(1))); }
void I_msvcr100_dll_asinf(CPU *c)  { RETF(asinf(AF(0))); }
void I_msvcr100_dll_acosf(CPU *c)  { RETF(acosf(AF(0))); }
void I_msvcr100_dll_sinf(CPU *c)   { RETF(sinf(AF(0))); }
void I_msvcr100_dll_cosf(CPU *c)   { RETF(cosf(AF(0))); }
void I_msvcr100_dll_tanf(CPU *c)   { RETF(tanf(AF(0))); }
void I_msvcr100_dll_atanf(CPU *c)  { RETF(atanf(AF(0))); }
void I_msvcr100_dll_atan2f(CPU *c) { RETF(atan2f(AF(0), AF(1))); }
void I_msvcr100_dll_sqrtf(CPU *c)  { RETF(sqrtf(AF(0))); }
void I_msvcr100_dll_expf(CPU *c)   { RETF(expf(AF(0))); }
void I_msvcr100_dll_logf(CPU *c)   { RETF(logf(AF(0))); }
void I_msvcr100_dll_log10f(CPU *c) { RETF(log10f(AF(0))); }
void I_msvcr100_dll_floorf(CPU *c) { RETF(floorf(AF(0))); }
void I_msvcr100_dll_ceilf(CPU *c)  { RETF(ceilf(AF(0))); }
void I_msvcr100_dll_fmodf(CPU *c)  { RETF(fmodf(AF(0), AF(1))); }
void I_msvcr100_dll_fabsf(CPU *c)  { RETF(fabsf(AF(0))); }
void I_msvcr100_dll_sinhf(CPU *c)  { RETF(sinhf(AF(0))); }
void I_msvcr100_dll_coshf(CPU *c)  { RETF(coshf(AF(0))); }
void I_msvcr100_dll_tanhf(CPU *c)  { RETF(tanhf(AF(0))); }
void I_msvcr100_dll__hypot(CPU *c) { RETD(hypot(AD(0), AD(1))); }
void I_msvcr100_dll__fpclass(CPU *c) {
    double x = AD(0);
    if (isnan(x)) { RET(0x0002); return; }
    if (isinf(x)) { RET(signbit(x) ? 0x0004 : 0x0200); return; }
    if (x == 0.0) { RET(signbit(x) ? 0x0020 : 0x0040); return; }
    RET(signbit(x) ? 0x0008 : 0x0100);
}

// ---- wide strings, numbers, dirs ----
static uint16_t wlo(uint16_t ch) {
    return (ch >= 'A' && ch <= 'Z') ? (uint16_t)(ch + 32) : ch;
}

void I_msvcr100_dll__wtoi64(CPU *c) {
    const uint16_t *s = (const uint16_t *)PTR(A0);
    if (!s) { RET(0); return; }
    while (*s == 32 || *s == 9 || *s == 13 || *s == 10) s++;
    int neg = 0;
    if (*s == '-') { neg = 1; s++; }
    else if (*s == '+') s++;
    int64_t v = 0;
    while (*s >= '0' && *s <= '9') { v = v * 10 + (*s - '0'); s++; }
    RET(neg ? -v : v);
}

void I_msvcr100_dll__wcstoui64(CPU *c) {
    const uint16_t *s = (const uint16_t *)PTR(A0);
    uint64_t *endp = (uint64_t *)PTR(A1);
    int base = (int)A2;
    if (!s) { RET(0); return; }
    char buf[128];
    size_t i = 0;
    while (i + 1 < sizeof(buf) && s[i] && s[i] < 128) { buf[i] = (char)s[i]; i++; }
    buf[i] = 0;
    char *end = NULL;
    unsigned long long v = strtoull(buf, &end, base);
    if (endp) *endp = A0 + (uint64_t)(end - buf) * 2;
    RET(v);
}

void I_msvcr100_dll__wmkdir(CPU *c) {
    uint64_t saved_rdx = c->rdx;
    c->rdx = 0;
    I_kernel32_dll_CreateDirectoryW(c);
    c->rdx = saved_rdx;
    RET(c->rax ? 0 : (uint64_t)-1);
}

void I_msvcr100_dll__wcsicoll(CPU *c) {
    const uint16_t *a = (const uint16_t *)PTR(A0);
    const uint16_t *b = (const uint16_t *)PTR(A1);
    while (*a || *b) {
        uint16_t ca = wlo(*a), cb = wlo(*b);
        if (ca != cb) { RET((int64_t)((int)ca - (int)cb)); return; }
        a++; b++;
    }
    RET(0);
}

void I_msvcr100_dll__wcslwr_s(CPU *c) {
    uint16_t *s = (uint16_t *)PTR(A0);
    size_t n = (size_t)A1;
    if (!s || n == 0) { RET(22); return; }
    for (size_t i = 0; i < n && s[i]; i++) s[i] = wlo(s[i]);
    RET(0);
}

void I_msvcr100_dll__itoa_s(CPU *c) {
    int val = (int)A0;
    char *buf = (char *)PTR(A1);
    size_t sz = (size_t)A2;
    int radix = (int)A3;
    if (!buf || sz == 0) { RET(22); return; }
    if (radix == 16) snprintf(buf, sz, "%x", (unsigned)val);
    else snprintf(buf, sz, "%d", val);
    RET(0);
}

void I_msvcr100_dll__purecall(CPU *c) {
    rt_log("[msvcr100] _purecall!");
    RET(0);
}

// ---- double math ----
void I_msvcr100_dll_log(CPU *c)   { RETD(log(AD(0))); }
void I_msvcr100_dll_log10(CPU *c) { RETD(log10(AD(0))); }
void I_msvcr100_dll_exp(CPU *c)   { RETD(exp(AD(0))); }
void I_msvcr100_dll_pow(CPU *c)   { RETD(pow(AD(0), AD(1))); }
void I_msvcr100_dll_sin(CPU *c)   { RETD(sin(AD(0))); }
void I_msvcr100_dll_cos(CPU *c)   { RETD(cos(AD(0))); }
void I_msvcr100_dll_tan(CPU *c)   { RETD(tan(AD(0))); }
void I_msvcr100_dll_asin(CPU *c)  { RETD(asin(AD(0))); }
void I_msvcr100_dll_acos(CPU *c)  { RETD(acos(AD(0))); }
void I_msvcr100_dll_atan(CPU *c)  { RETD(atan(AD(0))); }
void I_msvcr100_dll_atan2(CPU *c) { RETD(atan2(AD(0), AD(1))); }
void I_msvcr100_dll_sqrt(CPU *c)  { RETD(sqrt(AD(0))); }
void I_msvcr100_dll_floor(CPU *c) { RETD(floor(AD(0))); }
void I_msvcr100_dll_ceil(CPU *c)  { RETD(ceil(AD(0))); }
void I_msvcr100_dll_fmod(CPU *c)  { RETD(fmod(AD(0), AD(1))); }
void I_msvcr100_dll_fabs(CPU *c)  { RETD(fabs(AD(0))); }

#include <sys/stat.h>

void I_msvcr100_dll_wcsstr(CPU *c) {
    const uint16_t *hay = (const uint16_t *)PTR(A0);
    const uint16_t *nee = (const uint16_t *)PTR(A1);
    if (!hay || !nee) { RET(0); return; }
    if (!nee[0]) { RET(A0); return; }
    for (size_t i = 0; hay[i]; i++) {
        size_t j = 0;
        while (nee[j] && hay[i + j] == nee[j]) j++;
        if (!nee[j]) { RET(A0 + i * 2); return; }
    }
    RET(0);
}

void I_msvcr100_dll_wcsrchr(CPU *c) {
    const uint16_t *s = (const uint16_t *)PTR(A0);
    uint16_t ch = (uint16_t)A1;
    if (!s) { RET(0); return; }
    uint64_t last = 0;
    for (size_t i = 0; ; i++) {
        if (s[i] == ch) last = A0 + i * 2;
        if (!s[i]) break;
    }
    RET(last);
}

void I_msvcr100_dll_wcstod(CPU *c) {
    const uint16_t *s = (const uint16_t *)PTR(A0);
    char buf[256];
    size_t i = 0;
    if (s) {
        while (s[i] && i < sizeof(buf) - 1) { buf[i] = (char)(s[i] & 0x7F); i++; }
    }
    buf[i] = 0;
    char *end = NULL;
    double v = strtod(buf, &end);
    if (A1) *(uint64_t *)PTR(A1) = A0 + (uint64_t)(end - buf) * 2;
    memcpy(&c->xmm[0], &v, sizeof(double));
}

extern char *rt_host_path(const char *win);
void I_msvcr100_dll__wstat64i32(CPU *c) {
    const uint16_t *ws = (const uint16_t *)PTR(A0);
    uint8_t *st_out = (uint8_t *)PTR(A1);
    if (!ws || !st_out) { RET((uint64_t)-1); return; }
    char wpath[1024], hpath[1024];
    size_t i = 0;
    while (ws[i] && i < sizeof(wpath) - 1) { wpath[i] = (char)(ws[i] & 0x7F); i++; }
    wpath[i] = 0;
    char *hp = rt_host_path(wpath); if (!hp) { RET((uint64_t)-1); return; } snprintf(hpath, sizeof(hpath), "%s", hp); free(hp);
    struct stat st;
    if (stat(hpath, &st) != 0) { RET((uint64_t)-1); return; }
    memset(st_out, 0, 48);
    uint16_t mode = S_ISDIR(st.st_mode) ? 0040777 : 0100666;
*(uint16_t *)(st_out + 6) = mode;
*(int32_t *)(st_out + 20) = (int32_t)st.st_size;
*(int64_t *)(st_out + 24) = (int64_t)st.st_atime;
*(int64_t *)(st_out + 32) = (int64_t)st.st_mtime;
*(int64_t *)(st_out + 40) = (int64_t)st.st_ctime;
    RET(0);
}

void I_nvgsa_x64_dll_GFSDK_GSA_InitializeSDK(CPU *c) { RET(0); }

void I_msvcr100_dll_strstr(CPU *c) {
    const char *s1 = (const char *)PTR(A0);
    const char *s2 = (const char *)PTR(A1);
    RET(s1 && s2 ? (uint64_t)(uintptr_t)strstr(s1, s2) : 0);
}

void I_msvcr100_dll_strchr(CPU *c) {
    const char *s = (const char *)PTR(A0);
    int ch = (int)(int32_t)A1;
    RET(s ? (uint64_t)(uintptr_t)strchr(s, ch) : 0);
}

void I_msvcr100_dll_wcstoul(CPU *c) {
    const uint16_t *ws = (const uint16_t *)PTR(A0);
    uint64_t *endp = (uint64_t *)PTR(A1);
    int base = (int)(int32_t)A2;
    if (!ws) { if (endp) *endp = 0; RET(0); return; }
    char buf[128]; size_t i = 0;
    while (ws[i] && i < sizeof(buf) - 1) { buf[i] = (char)(ws[i] & 0x7F); i++; }
    buf[i] = 0;
    char *ep = NULL;
    unsigned long v = strtoul(buf, &ep, base);
    if (endp) *endp = (uint64_t)(uintptr_t)(ws + (ep ? (size_t)(ep - buf) : 0));
    RET((uint64_t)(uint32_t)v);
}

void I_imm32_dll_ImmAssociateContextEx(CPU *c) { RET(1); }
void I_wtsapi32_dll_WTSRegisterSessionNotification(CPU *c) { RET(1); }
void I_user32_dll_GetCursorInfo(CPU *c) {
    uint8_t *pci = (uint8_t *)PTR(A0);
    if (pci) { memset(pci + 4, 0, 20); *(uint32_t *)(pci + 4) = 1; }
    RET(1);
}

#include <ctype.h>
void I_msvcr100_dll_isdigit(CPU *c)  { RET(isdigit((unsigned char)A0) ? 1 : 0); }
void I_msvcr100_dll_isxdigit(CPU *c) { RET(isxdigit((unsigned char)A0) ? 1 : 0); }
void I_msvcr100_dll_printf(CPU *c)   { RET(0); }

void I_msvcp100_dll__max___numeric_limits__K_std__SA_KXZ(CPU *c) { RET(0xFFFFFFFFFFFFFFFFull); }

void I_winhttp_dll_WinHttpCheckPlatform(CPU *c) { RET(1); }

void I_msvcr100_dll_isspace(CPU *c) { int ch = (int)(uint32_t)A0; RET((ch == ' ' || (ch >= 9 && ch <= 13)) ? 1 : 0); }
void I_msvcp100_dll___Orphan_all__Container_base0_std__QEAAXXZ(CPU *c) { RET(0); }
