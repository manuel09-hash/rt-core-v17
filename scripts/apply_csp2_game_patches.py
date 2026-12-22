import sys, os, glob

args = list(sys.argv)
args.pop(0)
dry_run = "--dry-run" in args
target_dir = next((a for a in args if not a.startswith("-")), "ak_src")
touched_bases = set()

def save_patched(path, content):
    base = os.path.basename(path)[:-2]
    touched_bases.add(base)
    if not dry_run:
        open(path, "w").write(content)

def replace_c_func(src, func_sig, new_body):
    idx = src.find(func_sig)
    if idx < 0:
        raise RuntimeError(f"Function not found: {func_sig}")
    brace_start = src.find("{", idx)
    depth = 0
    end = -1
    for i in range(brace_start, len(src)):
        ch = src[i]
        if ch == "{":
            depth += 1
        elif ch == "}":
            depth -= 1
            if depth == 0:
                end = i + 1
                break
    if end < 0:
        raise RuntimeError(f"Unbalanced braces in {func_sig}")
    return src[:idx] + new_body + src[end:]

def wrap_c_func_with_orig(src, func_name, wrapper_body):
    sig = f"void {func_name}(CPU *c)"
    idx = src.find(sig)
    if idx < 0:
        raise RuntimeError(f"Function not found for wrap: {sig}")
    brace_start = src.find("{", idx)
    depth = 0
    end = -1
    for i in range(brace_start, len(src)):
        if src[i] == "{": depth += 1
        elif src[i] == "}":
            depth -= 1
            if depth == 0:
                end = i + 1
                break
    orig_fn = src[idx:end].replace(sig, f"static void {func_name}_orig(CPU *c)", 1)
    return src[:idx] + orig_fn + chr(10) + wrapper_body + src[end:]

# 1. Native Software Tile Occlusion Culler (code_0206.c)
NATIVE_141131870 = """void F_141131870(CPU *c) {
    c->fn = 0x141131870ull;
    uint64_t rcx = C.rcx, rdx = C.rdx;
    int32_t x0 = (int32_t)rd32(rdx), y0 = (int32_t)rd32(rdx + 4ull);
    int32_t x1 = (int32_t)rd32(rdx + 8ull), y1 = (int32_t)rd32(rdx + 12ull);
    uint32_t b0 = rd8(rcx), b1 = rd8(rcx + 1ull), b2 = rd8(rcx + 2ull);
    uint64_t grid = rd64(rcx + 8ull);
    int32_t col0 = x0 >> 3, row0 = y0 >> 2;
    uint32_t cols = (uint32_t)(((x1 + 7) >> 3) - col0);
    uint32_t rows = (uint32_t)(((y1 + 3) >> 2) - row0);
    uint32_t stride = b2 - b0, row_step = stride - cols;
    int32_t start_idx = (int32_t)(((uint32_t)row0 - b1) * stride - b0 + (uint32_t)col0);
    uint64_t p = grid + (uint64_t)((int64_t)start_idx * 4);
    uint32_t m_left  = rd32(0x142d1a4d0ull + (uint32_t)(x0 & 7) * 4u);
    uint32_t m_right = rd32(0x142d1a4b0ull + (uint32_t)(x1 & 7) * 4u);
    uint32_t m_bot   = rd32(0x142d1a4a0ull + (uint32_t)(y1 & 3) * 4u);
    uint32_t m_top   = rd32(0x142d1a490ull + (uint32_t)(y0 & 3) * 4u);
    uint32_t hit = 0, rem_rows = rows - 1u;
    if (rem_rows != 0) {
        int64_t adv = (int64_t)(int32_t)row_step * 4 + 4;
        do {
            if (hit != 0) break;
            uint32_t ic = cols - 1u, cm = m_top & m_left;
            if (ic != 0) { do { hit |= rd32(p) & cm; p += 4ull; cm = m_top; } while (--ic != 0); }
            hit |= rd32(p) & cm & m_right;
            m_top = 0xFFFFFFFFu;
            p = (uint64_t)((int64_t)p + adv);
        } while (--rem_rows != 0);
    }
    if (hit == 0) {
        m_top &= m_bot;
        uint32_t ic = cols - 1u, cm = m_top & m_left;
        if (ic != 0) { do { hit |= rd32(p) & cm; p += 4ull; cm = m_top; } while (--ic != 0); }
        hit |= rd32(p) & cm & m_right;
    }
    C.rax = (C.rax & ~0xFFull) | (hit ? 1ull : 0ull);
    C.rsp += 8ull;
}"""

# 2. Native Range Lookup (#02 7.0% in code_0189.c)
NATIVE_140fcfa80 = """void F_140fcfa80(CPU *c) {
    c->fn = 0x140fcfa80ull;
    uint64_t rcx = C.rcx;
    int32_t key = (int32_t)(uint32_t)C.rdx;
    uint64_t desc = rd64(rcx + 0xe4ull);
    int32_t hint = (int32_t)rd32(rcx + 0xecull);
    int32_t count = (int32_t)rd32(desc + 0x8ull);
    if (hint >= 0 && hint < count) {
        uint64_t ep = rd64(desc) + ((uint64_t)(uint32_t)hint << 4);
        int32_t s = (int32_t)rd32(ep);
        if (s <= key && (int32_t)((uint32_t)s + rd32(ep + 4ull)) > key) {
            C.rax = (uint64_t)(int64_t)hint;
            C.rsp += 8ull;
            return;
        }
    }
    if (count > 0) {
        uint64_t p = rd64(desc);
        for (int32_t i = 0; i < count; i++, p += 16ull) {
            int32_t s = (int32_t)rd32(p);
            if (s <= key && (int32_t)((uint32_t)s + rd32(p + 4ull)) > key) {
                C.rax = (uint32_t)i;
                C.rsp += 8ull;
                return;
            }
        }
    }
    C.rax = 0xFFFFFFFFull;
    C.rsp += 8ull;
}"""

f206 = os.path.join(target_dir, "code_0206.c")
save_patched(f206, replace_c_func(open(f206).read(), "void F_141131870(CPU *c)", NATIVE_141131870))

f189 = os.path.join(target_dir, "code_0189.c")
save_patched(f189, replace_c_func(open(f189).read(), "void F_140fcfa80(CPU *c)", NATIVE_140fcfa80))

# 3. ARM64 NEON pmaddwd & pshufb across all code_*.c
OLD_PMADDWD = "for (int k = 0; k < 4; k++) r_.i[k] = d_.h[2*k] * s_.h[2*k] + d_.h[2*k+1] * s_.h[2*k+1];"
NEW_PMADDWD = "r_.vi = (v4i)vpaddq_s32(vmull_s16(vget_low_s16((int16x8_t)d_.vh), vget_low_s16((int16x8_t)s_.vh)), vmull_high_s16((int16x8_t)d_.vh, (int16x8_t)s_.vh));"
OLD_PSHUFB = "for (int k = 0; k < 16; k++) r_.b[k] = (s_.b[k] & 0x80) ? 0 : d_.b[s_.b[k] & 15];"
NEW_PSHUFB = "r_.vb = (v16b)vqtbl1q_u8((uint8x16_t)d_.vb, vandq_u8((uint8x16_t)s_.vb, vdupq_n_u8(0x8fu)));"

for path in sorted(glob.glob(os.path.join(target_dir, "code_*.c"))):
    txt = open(path).read()
    if OLD_PMADDWD in txt or OLD_PSHUFB in txt:
        save_patched(path, txt.replace(OLD_PMADDWD, NEW_PMADDWD).replace(OLD_PSHUFB, NEW_PSHUFB))

# 4. Native ARM64 libz.so Decompressor + Adler32 in code_0205.c
f205 = os.path.join(target_dir, "code_0205.c")
t205 = open(f205).read()
ZLIB_DECLS = """extern int rt_zlib_uncompress_wb(uint64_t dst_va, uint64_t dst_len_va, uint64_t src_va, uint32_t src_len, int wbits);
extern uint32_t rt_zlib_adler32(uint32_t adler, uint64_t buf_va, uint32_t len);
"""
WRAP_43D0 = ZLIB_DECLS + """void F_1411043d0(CPU *c) {
    uint32_t orig_cap = rd32(c->rdx);
    int wbits = (int32_t)rds32(c->rsp + 0x28ull);
    int rc = rt_zlib_uncompress_wb(c->rcx, c->rdx, c->r8, (uint32_t)c->r9, wbits);
    if (__builtin_expect(rc == 0, 1)) {
        c->rax = 0ull;
        c->rsp += 8ull;
        return;
    }
    wr32(c->rdx, orig_cap);
    F_1411043d0_orig(c);
}"""
WRAP_4480 = """void F_141104480(CPU *c) {
    uint32_t orig_cap = rd32(c->rdx);
    int rc = rt_zlib_uncompress_wb(c->rcx, c->rdx, c->r8, (uint32_t)c->r9, 15);
    if (__builtin_expect(rc == 0, 1)) {
        c->rax = 0ull;
        c->rsp += 8ull;
        return;
    }
    wr32(c->rdx, orig_cap);
    F_141104480_orig(c);
}"""
NATIVE_ADLER = """void F_141108660(CPU *c) {
    c->rax = (uint32_t)rt_zlib_adler32((uint32_t)c->rcx, c->rdx, (uint32_t)c->r8);
    c->rsp += 8ull;
}"""
t205 = wrap_c_func_with_orig(t205, "F_1411043d0", WRAP_43D0)
t205 = wrap_c_func_with_orig(t205, "F_141104480", WRAP_4480)
t205 = replace_c_func(t205, "void F_141108660(CPU *c)", NATIVE_ADLER)
save_patched(f205, t205)

# 5. Inline CRT memcpy/memset in code_0276.c without clobbering c->fn
f276 = os.path.join(target_dir, "code_0276.c")
t276 = open(f276).read()
FAST_MEMCPY = """void F_1416c26d8(CPU *c) {
    if (c->rcx && c->rdx && c->r8) __builtin_memcpy((void *)(uintptr_t)c->rcx, (const void *)(uintptr_t)c->rdx, (size_t)c->r8);
    c->rax = c->rcx;
    c->rsp += 8ull;
}"""
t276 = replace_c_func(t276, "void F_1416c26d8(CPU *c)", FAST_MEMCPY)
if "void F_1416c26d2(CPU *c)" in t276 and "I_msvcr100_dll_memset" in t276:
    FAST_MEMSET = """void F_1416c26d2(CPU *c) {
    if (c->rcx && c->r8) __builtin_memset((void *)(uintptr_t)c->rcx, (int)(c->rdx & 0xFFu), (size_t)c->r8);
    c->rax = c->rcx;
    c->rsp += 8ull;
}"""
    t276 = replace_c_func(t276, "void F_1416c26d2(CPU *c)", FAST_MEMSET)
save_patched(f276, t276)

# 6. FEventWin::Trigger/Wait fast-path in code_0006.c
c006_p = os.path.join(target_dir, "code_0006.c")
t006 = open(c006_p).read()
t006 = replace_c_func(t006, "void F_14007c6e0(CPU *c)", """void F_14007c6e0(CPU *c) {
    c->rcx = rd64(c->rcx + 0x10ull);
    I_kernel32_dll_SetEvent(c);
    c->rsp += 8ull;
}""")
t006 = replace_c_func(t006, "void F_14007c700(CPU *c)", """void F_14007c700(CPU *c) {
    c->rcx = rd64(c->rcx + 0x10ull);
    c->rsp -= 0x30ull;
    I_kernel32_dll_WaitForSingleObject(c);
    c->rsp += 0x38ull;
    c->rcx = ((uint32_t)c->rax == 0u) ? 1ull : 0ull;
    c->rax = c->rcx;
}""")
save_patched(c006_p, t006)

# 7. FSceneRenderer::InitViews Native ARM64 Culler (32m landmark cap + live LOD tier) in code_0106.c
c106_p = os.path.join(target_dir, "code_0106.c")
t106 = open(c106_p).read()
fn_s = t106.find("void F_140831200(CPU *c) {")
a_s  = t106.find("L_1408312a3:;", fn_s)
a_e  = t106.find("L_14083137e:;", a_s)
assert fn_s >= 0 and a_s > fn_s and a_e > a_s, "F_140831200 anchors missing"

tier_helper = """#include <math.h>
extern int ak_engine_live_tier(void);
"""
fast_aabb = """L_1408312a3:;
    R_rsi = (uint64_t)(rd64((uint64_t)(R_r9 + R_rcx*8u)));
    wrs32((uint64_t)(R_rsp + 0x4cull), 0u);
    wrs32((uint64_t)(R_rsp + 0x50ull), 0u);
    wrs8((uint64_t)(R_rsp + 0x40ull), 0u);
    R_r10 = (uint64_t)(R_rsi + 0x18ull);
    R_rbp = (uint64_t)(rd64((uint64_t)(R_rdi + 0x78ull)));
    { int _tr = ak_engine_live_tier();
      float _vx = rdf(R_rbp + 0x550ull), _vy = rdf(R_rbp + 0x554ull), _vz = rdf(R_rbp + 0x558ull);
      float _ox = rdf(R_r10), _oy = rdf(R_r10 + 4ull), _oz = rdf(R_r10 + 8ull);
      float _ex = rdf(R_r10 + 0xcull), _ey = rdf(R_r10 + 0x10ull), _ez = rdf(R_r10 + 0x14ull);
      X_2 = (XMM){0}; X_2.f[0] = _vx; X_1 = (XMM){0}; X_1.f[0] = _vy; X_0 = (XMM){0}; X_0.f[0] = _vz;
      X_3 = (XMM){0}; X_3.f[0] = _ox + _ex; X_6 = (XMM){0}; X_6.f[0] = _ox - _ex;
      X_5 = (XMM){0}; X_5.f[0] = _oy + _ey; X_4 = (XMM){0}; X_4.f[0] = _oy - _ey;
      X_8 = (XMM){0}; X_8.f[0] = _oz + _ez; X_7 = (XMM){0}; X_7.f[0] = _oz - _ez;
      float _dx = fmaxf(0.0f, fabsf(_vx - _ox) - _ex);
      float _dy = fmaxf(0.0f, fabsf(_vy - _oy) - _ey);
      float _dz = fmaxf(0.0f, fabsf(_vz - _oz) - _ez);
      float _dsq = _dx*_dx + _dy*_dy + _dz*_dz;
      if (_tr < 4 && _dsq > (1500.0f * 1500.0f)) {
          float _me = fmaxf(_ex, fmaxf(_ey, _ez));
          if (_me < 3200.0f) {
              static const float _kc[4] = { 0.0050f, 0.0020f, 0.0007f, 0.0002f };
              if ((_me * _me) < _dsq * (*(_kc + _tr))) _dsq = 1.0e30f;
          }
      }
      X_9 = (XMM){0}; X_9.f[0] = _dsq;
    }
    """
t106 = t106[:fn_s] + tier_helper + t106[fn_s:a_s] + fast_aabb + t106[a_e:]
save_patched(c106_p, t106)

manifest_p = os.path.join(target_dir, "patched_manifest.txt")
sorted_bases = sorted(touched_bases)
if not dry_run:
    open(manifest_p, "w").write(chr(10).join(sorted_bases) + chr(10))
print(f"[OVERHAUL] Patched {len(sorted_bases)} game files -> {sorted_bases}")
