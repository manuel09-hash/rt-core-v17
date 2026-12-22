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
