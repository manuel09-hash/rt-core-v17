import sys, os, glob

args = list(sys.argv)
args.pop(0)
dry_run = "--dry-run" in args
target_dir = next((a for a in args if not a.startswith("-")), "game_src")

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

NATIVE_141131870 = """void F_141131870(CPU *c) {
    c->fn = 0x141131870ull;
    uint64_t rcx = C.rcx, rdx = C.rdx;
    int32_t x0 = (int32_t)rd32(rdx);
    int32_t y0 = (int32_t)rd32(rdx + 4ull);
    int32_t x1 = (int32_t)rd32(rdx + 8ull);
    int32_t y1 = (int32_t)rd32(rdx + 12ull);
    uint32_t b0 = rd8(rcx);
    uint32_t b1 = rd8(rcx + 1ull);
    uint32_t b2 = rd8(rcx + 2ull);
    uint64_t grid = rd64(rcx + 8ull);

    int32_t col0 = x0 >> 3;
    int32_t row0 = y0 >> 2;
    uint32_t cols = (uint32_t)(((x1 + 7) >> 3) - col0);
    uint32_t rows = (uint32_t)(((y1 + 3) >> 2) - row0);
    uint32_t stride = b2 - b0;
    uint32_t row_step = stride - cols;
    int32_t start_idx = (int32_t)(((uint32_t)row0 - b1) * stride - b0 + (uint32_t)col0);
    uint64_t p = grid + (uint64_t)((int64_t)start_idx * 4);

    uint32_t m_left  = rd32(0x142d1a4d0ull + (uint32_t)(x0 & 7) * 4u);
    uint32_t m_right = rd32(0x142d1a4b0ull + (uint32_t)(x1 & 7) * 4u);
    uint32_t m_bot   = rd32(0x142d1a4a0ull + (uint32_t)(y1 & 3) * 4u);
    uint32_t m_top   = rd32(0x142d1a490ull + (uint32_t)(y0 & 3) * 4u);

    uint32_t hit = 0;
    uint32_t rem_rows = rows - 1u;
    if (rem_rows != 0) {
        int64_t adv = (int64_t)(int32_t)row_step * 4 + 4;
        do {
            if (hit != 0) break;
            uint32_t ic = cols - 1u;
            uint32_t cm = m_top & m_left;
            if (ic != 0) {
                do {
                    hit |= rd32(p) & cm;
                    p += 4ull;
                    cm = m_top;
                } while (--ic != 0);
            }
            hit |= rd32(p) & cm & m_right;
            m_top = 0xFFFFFFFFu;
            p = (uint64_t)((int64_t)p + adv);
        } while (--rem_rows != 0);
    }
    if (hit == 0) {
        m_top &= m_bot;
        uint32_t ic = cols - 1u;
        uint32_t cm = m_top & m_left;
        if (ic != 0) {
            do {
                hit |= rd32(p) & cm;
                p += 4ull;
                cm = m_top;
            } while (--ic != 0);
        }
        hit |= rd32(p) & cm & m_right;
    }
    C.rax = (C.rax & ~0xFFull) | (hit ? 1ull : 0ull);
    C.rsp += 8ull;
}"""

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
s206_new = replace_c_func(open(f206).read(), "void F_141131870(CPU *c)", NATIVE_141131870)
if not dry_run:
    open(f206, "w").write(s206_new)

f189 = os.path.join(target_dir, "code_0189.c")
s189_new = replace_c_func(open(f189).read(), "void F_140fcfa80(CPU *c)", NATIVE_140fcfa80)
if not dry_run:
    open(f189, "w").write(s189_new)

OLD_PMADDWD = "for (int k = 0; k < 4; k++) r_.i[k] = d_.h[2*k] * s_.h[2*k] + d_.h[2*k+1] * s_.h[2*k+1];"
NEW_PMADDWD = "r_.vi = (v4i)vpaddq_s32(vmull_s16(vget_low_s16((int16x8_t)d_.vh), vget_low_s16((int16x8_t)s_.vh)), vmull_high_s16((int16x8_t)d_.vh, (int16x8_t)s_.vh));"

OLD_PSHUFB = "for (int k = 0; k < 16; k++) r_.b[k] = (s_.b[k] & 0x80) ? 0 : d_.b[s_.b[k] & 15];"
NEW_PSHUFB = "r_.vb = (v16b)vqtbl1q_u8((uint8x16_t)d_.vb, vandq_u8((uint8x16_t)s_.vb, vdupq_n_u8(0x8fu)));"

pm_cnt = 0
ps_cnt = 0
for path in sorted(glob.glob(os.path.join(target_dir, "code_*.c"))):
    txt = open(path).read()
    c1 = txt.count(OLD_PMADDWD)
    c2 = txt.count(OLD_PSHUFB)
    if c1 or c2:
        pm_cnt += c1
        ps_cnt += c2
        if not dry_run:
            txt = txt.replace(OLD_PMADDWD, NEW_PMADDWD).replace(OLD_PSHUFB, NEW_PSHUFB)
            open(path, "w").write(txt)

print(f"[CSP2] Upgraded F_141131870 + F_140fcfa80 + {pm_cnt} pmaddwd + {ps_cnt} pshufb -> ARM64 NEON! (dry_run={dry_run})")

# --- ARKHAM NATIVE MOBILE ENGINE: UE3 FSceneRenderer + FEventWin ARM64 Overhaul ---
c006_p = os.path.join(sys.argv[-1], 'code_0006.c')
if os.path.exists(c006_p):
    t006 = open(c006_p).read()
    i_trig = t006.find('void F_14007c6e0(CPU *c) {')
    e_trig = t006.find(chr(10) + '}' + chr(10), i_trig)
    if i_trig >= 0 and e_trig > i_trig:
        fast_trig = (
            'void F_14007c6e0(CPU *c) {' + chr(10) +
            '    c->rcx = rd64(c->rcx + 0x10ull);' + chr(10) +
            '    I_kernel32_dll_SetEvent(c);' + chr(10) +
            '    c->rsp += 8ull;' + chr(10) +
            '}'
        )
        t006 = t006[:i_trig] + fast_trig + t006[e_trig+2:]
    i_wait = t006.find('void F_14007c700(CPU *c) {')
    e_wait = t006.find(chr(10) + '}' + chr(10), i_wait)
    if i_wait >= 0 and e_wait > i_wait:
        fast_wait = (
            'void F_14007c700(CPU *c) {' + chr(10) +
            '    c->rcx = rd64(c->rcx + 0x10ull);' + chr(10) +
            '    c->rsp -= 0x30ull;' + chr(10) +
            '    I_kernel32_dll_WaitForSingleObject(c);' + chr(10) +
            '    c->rsp += 0x38ull;' + chr(10) +
            '    c->rcx = ((uint32_t)c->rax == 0u) ? 1ull : 0ull;' + chr(10) +
            '    c->rax = c->rcx;' + chr(10) +
            '}'
        )
        t006 = t006[:i_wait] + fast_wait + t006[e_wait+2:]
    open(c006_p, 'w').write(t006)
    print('[UE3-MOBILE] Patched code_0006.c FEventWin::Trigger/Wait (23.9% hotspot)!')

c106_p = os.path.join(sys.argv[-1], 'code_0106.c')
if os.path.exists(c106_p):
    t106 = open(c106_p).read()
    fn_s = t106.find('void F_140831200(CPU *c) {')
    a_s  = t106.find('L_1408312a3:;', fn_s)
    a_e  = t106.find('L_14083137e:;', a_s)
    assert fn_s >= 0 and a_s > fn_s and a_e > a_s, 'F_140831200 anchors missing'
    tier_helper = (
        '#include <math.h>' + chr(10) +
        'extern int ak_engine_live_tier(void);' + chr(10) +
        'static float g_ak_orig_dist_scale = 0.0f, g_ak_orig_scr_cull = 0.0f;' + chr(10) +
        'static inline int ak_ue3_sync_globals(void) {' + chr(10) +
        '    int tr = ak_engine_live_tier();' + chr(10) +
        '    float cur_d = *(volatile float *)(uintptr_t)0x1431917fcull;' + chr(10) +
        '    float cur_s = *(volatile float *)(uintptr_t)0x143104740ull;' + chr(10) +
        '    if (__builtin_expect(g_ak_orig_dist_scale <= 0.01f && cur_d > 0.05f, 0)) g_ak_orig_dist_scale = cur_d;' + chr(10) +
        '    if (__builtin_expect(g_ak_orig_scr_cull <= 0.0f && cur_s > 0.0f, 0)) g_ak_orig_scr_cull = cur_s;' + chr(10) +
        '    if (g_ak_orig_dist_scale > 0.05f) {' + chr(10) +
        '        static const float k_ds[5] = { 0.42f, 0.58f, 0.74f, 0.88f, 1.00f };' + chr(10) +
        '        float want = g_ak_orig_dist_scale * k_ds[tr];' + chr(10) +
        '        if (fabsf(cur_d - want) > 0.005f) *(volatile float *)(uintptr_t)0x1431917fcull = want;' + chr(10) +
        '    }' + chr(10) +
        '    return tr;' + chr(10) +
        '}' + chr(10)
    )
    fast_aabb = (
        'L_1408312a3:;' + chr(10) +
        '    R_rsi = (uint64_t)(rd64((uint64_t)(R_r9 + R_rcx*8u)));' + chr(10) +
        '    wrs32((uint64_t)(R_rsp + 0x4cull), 0u);' + chr(10) +
        '    wrs32((uint64_t)(R_rsp + 0x50ull), 0u);' + chr(10) +
        '    wrs8((uint64_t)(R_rsp + 0x40ull), 0u);' + chr(10) +
        '    R_r10 = (uint64_t)(R_rsi + 0x18ull);' + chr(10) +
        '    R_rbp = (uint64_t)(rd64((uint64_t)(R_rdi + 0x78ull)));' + chr(10) +
        '    { int _tr = ak_ue3_sync_globals();' + chr(10) +
        '      float _vx = rdf(R_rbp + 0x550ull), _vy = rdf(R_rbp + 0x554ull), _vz = rdf(R_rbp + 0x558ull);' + chr(10) +
        '      float _ox = rdf(R_r10), _oy = rdf(R_r10 + 4ull), _oz = rdf(R_r10 + 8ull);' + chr(10) +
        '      float _ex = rdf(R_r10 + 0xcull), _ey = rdf(R_r10 + 0x10ull), _ez = rdf(R_r10 + 0x14ull);' + chr(10) +
        '      X_2 = (XMM){0}; X_2.f[0] = _vx; X_1 = (XMM){0}; X_1.f[0] = _vy; X_0 = (XMM){0}; X_0.f[0] = _vz;' + chr(10) +
        '      X_3 = (XMM){0}; X_3.f[0] = _ox + _ex; X_6 = (XMM){0}; X_6.f[0] = _ox - _ex;' + chr(10) +
        '      X_5 = (XMM){0}; X_5.f[0] = _oy + _ey; X_4 = (XMM){0}; X_4.f[0] = _oy - _ey;' + chr(10) +
        '      X_8 = (XMM){0}; X_8.f[0] = _oz + _ez; X_7 = (XMM){0}; X_7.f[0] = _oz - _ez;' + chr(10) +
        '      float _dx = fmaxf(0.0f, fabsf(_vx - _ox) - _ex);' + chr(10) +
        '      float _dy = fmaxf(0.0f, fabsf(_vy - _oy) - _ey);' + chr(10) +
        '      float _dz = fmaxf(0.0f, fabsf(_vz - _oz) - _ez);' + chr(10) +
        '      float _dsq = _dx*_dx + _dy*_dy + _dz*_dz;' + chr(10) +
        '      if (_tr < 4 && _dsq > (2000.0f * 2000.0f)) {' + chr(10) +
        '          float _me = fmaxf(_ex, fmaxf(_ey, _ez));' + chr(10) +
        '          if (_me < 210.0f) {' + chr(10) +
        '              static const float _kc[4] = { 0.0032f, 0.0014f, 0.0005f, 0.00018f };' + chr(10) +
        '              if ((_me * _me) < _dsq * _kc[_tr]) _dsq = 1.0e30f;' + chr(10) +
        '          }' + chr(10) +
        '      }' + chr(10) +
        '      X_9 = (XMM){0}; X_9.f[0] = _dsq;' + chr(10) +
        '    }' + chr(10) +
        '    '
    )
    t106 = t106[:fn_s] + tier_helper + t106[fn_s:a_s] + fast_aabb + t106[a_e:]
    open(c106_p, 'w').write(t106)
    print('[UE3-MOBILE] Patched code_0106.c FSceneRenderer native ARM64 + Genshin screen-space culler!')
for _stale in ('ak_objs/code_0006.o', 'ak_objs/code_0106.o'):
    if os.path.exists(_stale): os.remove(_stale)
