import os, sys, re

src_dir = sys.argv[-1] if len(sys.argv) > 1 else "ak_src"
patched = []

def replace_fn(txt, fn_name, new_fn_code):
    sig = "void " + fn_name + "(CPU *c) {"
    i = txt.find(sig)
    assert i >= 0, f"{fn_name} not found!"
    e = txt.find(chr(10) + "}", i)
    assert e > i, f"{fn_name} end brace not found!"
    return txt[:i] + new_fn_code + txt[e+2:]

def strip_write_barriers_in_fn(txt, fn_name, add_release_fence=True):
    sig = "void " + fn_name + "(CPU *c) {"
    i = txt.find(sig)
    assert i >= 0, f"{fn_name} not found!"
    e = txt.find(chr(10) + "}", i)
    body = txt[i:e+2]
    body = body.replace("c->fn = ", "(void)")
    body = re.sub(r"\bwr8\(", "ak_nt_wr8(", body)
    body = re.sub(r"\bwr16\(", "ak_nt_wr16(", body)
    body = re.sub(r"\bwr32\(", "ak_nt_wr32(", body)
    body = re.sub(r"\bwr64\(", "ak_nt_wr64(", body)
    if add_release_fence:
        body = body.replace("return; }", "__atomic_thread_fence(__ATOMIC_RELEASE); return; }")
    helpers = (
        "static inline void ak_nt_wr8(uint64_t a, uint8_t v) { *(uint8_t *)(uintptr_t)a = v; }" + chr(10) +
        "static inline void ak_nt_wr16(uint64_t a, uint16_t v) { __builtin_memcpy((void *)(uintptr_t)a, &v, 2); }" + chr(10) +
        "static inline void ak_nt_wr32(uint64_t a, uint32_t v) { __builtin_memcpy((void *)(uintptr_t)a, &v, 4); }" + chr(10) +
        "static inline void ak_nt_wr64(uint64_t a, uint64_t v) { __builtin_memcpy((void *)(uintptr_t)a, &v, 8); }" + chr(10)
    )
    if "ak_nt_wr8(" not in txt[:i]:
        return txt[:i] + helpers + body + txt[e+2:]
    return txt[:i] + body + txt[e+2:]

# 1. code_0000.c: F_140002eb0 (Release LSE fast-path) + F_1400041a0 (Native UTF-16 FString constructor, 2,067x!)
p000 = os.path.join(src_dir, "code_0000.c")
if os.path.exists(p000):
    s = open(p000).read()
    if "F_140002eb0_destroy" not in s and "void F_140002eb0(CPU *c) {" in s:
        sig = "void F_140002eb0(CPU *c) {"
        i = s.find(sig)
        e = s.find(chr(10) + "}", i)
        orig_body = s[i:e+2]
        slow = orig_body.replace("void F_140002eb0(CPU *c) {", "static __attribute__((noinline)) void F_140002eb0_destroy(CPU *c) {", 1)
        old_atom = "if (!zf) goto L_140002f0d;"
        i_rbx = slow.find("R_rbx = (uint64_t)(R_rcx);")
        i_jmp = slow.find(old_atom, i_rbx)
        assert i_rbx > 0 and i_jmp > i_rbx
        slow = slow[:i_rbx] + "R_rbx = (uint64_t)(R_rcx); R_rdi = 0; zf = 1;" + slow[i_jmp + len(old_atom):]
        fast = (
            slow + chr(10) +
            "void F_140002eb0(CPU *c) {" + chr(10) +
            "    if (__builtin_expect(!c->rcx, 0)) { c->rax = 0; c->rsp += 8; return; }" + chr(10) +
            "    uint32_t prev = __atomic_fetch_add((uint32_t *)(uintptr_t)(c->rcx + 8ull), 0xffffffffu, __ATOMIC_ACQ_REL);" + chr(10) +
            "    if (__builtin_expect(prev != 1u, 1)) { c->rax = (uint64_t)(prev - 1u); c->rsp += 8; return; }" + chr(10) +
            "    F_140002eb0_destroy(c);" + chr(10) +
            "}"
        )
        s = s[:i] + fast + s[e+2:]
    if "void F_1400041a0(CPU *c) {" in s:
        s = replace_fn(s, "F_1400041a0",
            "extern void F_140fcd870(CPU *c);" + chr(10) +
            "void F_1400041a0(CPU *c) {" + chr(10) +
            "    uint64_t self = c->rcx, orig_rsp = c->rsp;" + chr(10) +
            "    const uint16_t *src = (const uint16_t *)(uintptr_t)c->rdx;" + chr(10) +
            "    uint32_t len = 0u;" + chr(10) +
            "    if (src && *src) { const uint16_t *p = src; while (*p++) {} len = (uint32_t)(p - src); }" + chr(10) +
            "    *(uint64_t *)(uintptr_t)self = 0ull;" + chr(10) +
            "    *(uint32_t *)(uintptr_t)(self + 8ull) = len;" + chr(10) +
            "    *(uint32_t *)(uintptr_t)(self + 12ull) = len;" + chr(10) +
            "    if (len) {" + chr(10) +
            "        uint64_t s_rbx = c->rbx, s_rsi = c->rsi, s_rdi = c->rdi;" + chr(10) +
            "        c->rcx = 0ull; c->rdx = len * 2u; c->r8 = 8u;" + chr(10) +
            "        c->rsp = orig_rsp - 0x40ull; *(uint64_t *)(uintptr_t)c->rsp = 0x140004202ull;" + chr(10) +
            "        F_140fcd870(c);" + chr(10) +
            "        uint64_t buf = c->rax;" + chr(10) +
            "        *(uint64_t *)(uintptr_t)self = buf;" + chr(10) +
            "        uint32_t cur = *(uint32_t *)(uintptr_t)(self + 8ull);" + chr(10) +
            "        if (cur && buf) __builtin_memcpy((void *)(uintptr_t)buf, src, (size_t)cur * 2u);" + chr(10) +
            "        c->rbx = s_rbx; c->rsi = s_rsi; c->rdi = s_rdi;" + chr(10) +
            "    }" + chr(10) +
            "    c->rax = self; c->rsp = orig_rsp + 8ull;" + chr(10) +
            "}")
    open(p000, "w").write(s)
    patched.append("code_0000")
    print("✅ Patched code_0000.c (Release LSE + FString UTF-16 constructor)")

# 2. code_0006.c: Lock-free FEventWin::Trigger/Wait + F_14007c840
p006 = os.path.join(src_dir, "code_0006.c")
if os.path.exists(p006):
    s = open(p006).read()
    s = replace_fn(s, "F_14007c6e0", "void F_14007c6e0(CPU *c) { c->rcx = rd64(c->rcx + 0x10ull); c->rsp -= 0x20ull; I_kernel32_dll_SetEvent(c); c->rsp += 0x28ull; }")
    s = replace_fn(s, "F_14007c700", "void F_14007c700(CPU *c) { c->rcx = rd64(c->rcx + 0x10ull); c->rsp -= 0x30ull; I_kernel32_dll_WaitForSingleObject(c); c->rsp += 0x38ull; c->rcx = ((uint32_t)c->rax == 0u) ? 1ull : 0ull; c->rax = c->rcx; }")
    s = replace_fn(s, "F_14007c840", "void F_14007c840(CPU *c) { uint32_t v = rd32(c->rcx + 0x18ull); if (v == 0) wr32(c->rcx + 0x24ull, 1u); c->rax = v; c->rsp += 8; }")
    open(p006, "w").write(s)
    patched.append("code_0006")

# 3. code_0066.c: F_1405d7300
p066 = os.path.join(src_dir, "code_0066.c")
if os.path.exists(p066):
    s = open(p066).read()
    s = replace_fn(s, "F_1405d7300",
        "void F_1405d7300(CPU *c) {" + chr(10) +
        "    uint64_t self = c->rcx, saved_rbx = c->rbx, orig_rsp = c->rsp;" + chr(10) +
        "    uint64_t sub = rd64(self + 0x24ull);" + chr(10) +
        "    c->rcx = sub; c->rdx = 0xffffffffu;" + chr(10) +
        "    c->rsp = orig_rsp - 0x30ull; *(uint64_t *)(uintptr_t)c->rsp = 0x1405d7316ull;" + chr(10) +
        "    call_ind(c, rd64(rd64(sub) + 0x18ull));" + chr(10) +
        "    c->rcx = self; c->rbx = saved_rbx; c->rsp = orig_rsp;" + chr(10) +
        "    F_140fd2b50(c);" + chr(10) +
        "}")
    open(p066, "w").write(s)
    patched.append("code_0066")

# 4. code_0185.c: 4 Hot UE3 Core Helpers (16,509 call-sites!)
p185 = os.path.join(src_dir, "code_0185.c")
if os.path.exists(p185):
    s = open(p185).read()
    s = replace_fn(s, "F_140f63630",
        "extern void F_140f62750(CPU *c);" + chr(10) +
        "void F_140f63630(CPU *c) {" + chr(10) +
        "    uint64_t self = c->rcx, s_rbx = c->rbx, orig_rsp = c->rsp;" + chr(10) +
        "    c->r9 = (uint32_t)c->r8; c->r8 = 0ull;" + chr(10) +
        "    *(uint32_t *)(uintptr_t)(orig_rsp - 0x18ull) = 1u;" + chr(10) +
        "    c->rsp = orig_rsp - 0x40ull; *(uint64_t *)(uintptr_t)c->rsp = 0x140f6364cull;" + chr(10) +
        "    F_140f62750(c);" + chr(10) +
        "    c->rax = self; c->rbx = s_rbx; c->rsp = orig_rsp + 8ull;" + chr(10) +
        "}")
    s = replace_fn(s, "F_140f63660",
        "extern void F_140f62b30(CPU *c);" + chr(10) +
        "void F_140f63660(CPU *c) {" + chr(10) +
        "    uint64_t self = c->rcx, s_rbx = c->rbx, orig_rsp = c->rsp;" + chr(10) +
        "    c->r9 = (uint32_t)c->r8; c->r8 = 0ull;" + chr(10) +
        "    *(uint32_t *)(uintptr_t)(orig_rsp - 0x18ull) = 1u;" + chr(10) +
        "    c->rsp = orig_rsp - 0x40ull; *(uint64_t *)(uintptr_t)c->rsp = 0x140f6367cull;" + chr(10) +
        "    F_140f62b30(c);" + chr(10) +
        "    c->rax = self; c->rbx = s_rbx; c->rsp = orig_rsp + 8ull;" + chr(10) +
        "}")
    s = replace_fn(s, "F_140f57ba0",
        "extern void F_140fcd890(CPU *c);" + chr(10) +
        "void F_140f57ba0(CPU *c) {" + chr(10) +
        "    uint64_t p = c->rcx;" + chr(10) +
        "    if (p && (p < rd64(0x14347ac68ull) || p >= rd64(0x14347ac70ull))) {" + chr(10) +
        "        uint64_t orig_rsp = c->rsp;" + chr(10) +
        "        c->rsp = orig_rsp - 0x30ull; *(uint64_t *)(uintptr_t)c->rsp = 0x140f57bc0ull;" + chr(10) +
        "        F_140fcd890(c);" + chr(10) +
        "        c->rsp = orig_rsp;" + chr(10) +
        "    }" + chr(10) +
        "    c->rsp += 8ull;" + chr(10) +
        "}")
    s = replace_fn(s, "F_140f57a60",
        "void F_140f57a60(CPU *c) { wr64(c->rcx, 0x1429ac110ull); c->rax = c->rcx; c->rsp += 8ull; }")
    open(p185, "w").write(s)
    patched.append("code_0185")
    print("✅ Patched code_0185.c (16,509 UE3 FName/Pool call-sites!)")

# 5. code_0189.c: Top 3 Most-Called Functions in BatmanAK — GMalloc Free/Realloc/Malloc (53,231 call-sites!)
p189 = os.path.join(src_dir, "code_0189.c")
if os.path.exists(p189):
    s = open(p189).read()
    s = replace_fn(s, "F_140fcd890",
        "void F_140fcd890(CPU *c) {" + chr(10) +
        "    uint64_t gm = rd64(0x143a8eb90ull);" + chr(10) +
        "    c->rdx = c->rcx; c->rcx = gm;" + chr(10) +
        "    call_ind(c, rd64(rd64(gm) + 0x28ull));" + chr(10) +
        "}")
    s = replace_fn(s, "F_140fcd870",
        "void F_140fcd870(CPU *c) {" + chr(10) +
        "    uint64_t ptr = c->rcx, gm = rd64(0x143a8eb90ull);" + chr(10) +
        "    c->r10 = ptr; c->r9 = (uint32_t)c->r8; c->r8 = (uint32_t)c->rdx; c->rdx = ptr; c->rcx = gm;" + chr(10) +
        "    call_ind(c, rd64(rd64(gm) + 0x20ull));" + chr(10) +
        "}")
    s = replace_fn(s, "F_140fcd850",
        "void F_140fcd850(CPU *c) {" + chr(10) +
        "    uint32_t sz = (uint32_t)c->rcx; uint64_t gm = rd64(0x143a8eb90ull);" + chr(10) +
        "    c->r9 = sz; c->r8 = (uint32_t)c->rdx; c->rdx = sz; c->rcx = gm;" + chr(10) +
        "    call_ind(c, rd64(rd64(gm) + 0x18ull));" + chr(10) +
        "}")
    open(p189, "w").write(s)
    patched.append("code_0189")
    print("✅ Patched code_0189.c (53,231 GMalloc Free/Realloc/Malloc call-sites!)")

# 6. code_0190.c: UE3 TArray Slack Calculator F_140fe03b0 (4,913 call-sites!)
p190 = os.path.join(src_dir, "code_0190.c")
if os.path.exists(p190):
    s = open(p190).read()
    s = replace_fn(s, "F_140fe03b0",
        "void F_140fe03b0(CPU *c) {" + chr(10) +
        "    uint32_t elem = (uint32_t)c->rcx, alloc = (uint32_t)c->rdx, bpe = (uint32_t)c->r8, res;" + chr(10) +
        "    if ((int32_t)elem < (int32_t)alloc) {" + chr(10) +
        "        uint32_t slack = alloc - elem;" + chr(10) +
        "        uint32_t sb = (uint32_t)((int64_t)(int32_t)slack * (int64_t)(int32_t)bpe);" + chr(10) +
        "        if (sb < 0x4000u && (int32_t)(elem * 3u) >= (int32_t)(alloc * 2u)) res = alloc;" + chr(10) +
        "        else if (slack <= 0x40u && elem != 0u) res = alloc;" + chr(10) +
        "        else res = elem;" + chr(10) +
        "    } else if ((int32_t)elem <= 0) {" + chr(10) +
        "        res = 0u;" + chr(10) +
        "    } else if ((int32_t)elem <= 16) {" + chr(10) +
        "        res = (elem + 3u) & 0xfffffffcu;" + chr(10) +
        "    } else {" + chr(10) +
        "        int32_t x3 = (int32_t)(elem * 3u);" + chr(10) +
        "        uint32_t add = (uint32_t)((x3 + ((x3 >> 31) & 7)) >> 3);" + chr(10) +
        "        res = add + elem + 16u;" + chr(10) +
        "        if ((int32_t)elem > (int32_t)res) res = 0x7fffffffu;" + chr(10) +
        "    }" + chr(10) +
        "    c->rax = res; c->rsp += 8ull;" + chr(10) +
        "}")
    open(p190, "w").write(s)
    patched.append("code_0190")
    print("✅ Patched code_0190.c (F_140fe03b0 TArray Slack math, 4,913x!)")

# 7. code_0192.c: Native ARM64 128-bit Lock-Free SList Pop & Push
p192 = os.path.join(src_dir, "code_0192.c")
if os.path.exists(p192):
    s = open(p192).read()
    s = replace_fn(s, "F_141001ae0",
        "void F_141001ae0(CPU *c) {" + chr(10) +
        "    uint64_t *p64 = (uint64_t *)(uintptr_t)c->rcx;" + chr(10) +
        "    uint64_t h0 = __atomic_load_n(p64, __ATOMIC_ACQUIRE);" + chr(10) +
        "    if (__builtin_expect(h0 == 0, 1)) { c->rax = 0; c->rsp += 8; return; }" + chr(10) +
        "    uint64_t t0 = __atomic_load_n(p64 + 1, __ATOMIC_ACQUIRE);" + chr(10) +
        "    unsigned __int128 exp = ((unsigned __int128)t0 << 64) | h0;" + chr(10) +
        "    for (;;) {" + chr(10) +
        "        uint64_t head = (uint64_t)exp, tag = (uint64_t)(exp >> 64);" + chr(10) +
        "        if (head == 0) { c->rax = 0; c->rsp += 8; return; }" + chr(10) +
        "        uint64_t next = *(const uint64_t *)(uintptr_t)head;" + chr(10) +
        "        unsigned __int128 des = ((unsigned __int128)(tag + 0xffffffffull) << 64) | next;" + chr(10) +
        "        if (__atomic_compare_exchange_n((unsigned __int128 *)p64, &exp, des, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {" + chr(10) +
        "            c->rax = head; c->rsp += 8; return;" + chr(10) +
        "        }" + chr(10) +
        "    }" + chr(10) +
        "}")
    s = replace_fn(s, "F_141001a10",
        "void F_141001a10(CPU *c) {" + chr(10) +
        "    uint64_t *p64 = (uint64_t *)(uintptr_t)c->rcx, new_head = c->rdx, delta = c->r8;" + chr(10) +
        "    uint64_t h0 = __atomic_load_n(p64, __ATOMIC_RELAXED), t0 = __atomic_load_n(p64 + 1, __ATOMIC_RELAXED);" + chr(10) +
        "    unsigned __int128 exp = ((unsigned __int128)t0 << 64) | h0;" + chr(10) +
        "    for (;;) {" + chr(10) +
        "        uint64_t new_hi = (((uint64_t)(exp >> 64)) & 0xffffffff00000000ull) + 0x100000000ull + delta;" + chr(10) +
        "        unsigned __int128 des = ((unsigned __int128)new_hi << 64) | new_head;" + chr(10) +
        "        if (__atomic_compare_exchange_n((unsigned __int128 *)p64, &exp, des, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {" + chr(10) +
        "            c->rax = (uint64_t)exp; c->rdx = (uint64_t)(exp >> 64); c->rcx = new_hi; c->rsp += 8; return;" + chr(10) +
        "        }" + chr(10) +
        "    }" + chr(10) +
        "}")
    open(p192, "w").write(s)
    patched.append("code_0192")

# 8. code_0200.c: Native ARM64 Constant-Buffer Fast-Commit (F_141092940)
p200 = os.path.join(src_dir, "code_0200.c")
if os.path.exists(p200):
    s = open(p200).read()
    s = replace_fn(s, "F_141092940",
        "void F_141092940(CPU *c) {" + chr(10) +
        "    uint64_t self = c->rcx, rhi = c->rdx, orig_rsp = c->rsp;" + chr(10) +
        "    if (rd32(self + 0x64ull) == 0u) { c->rax = 0; c->rsp = orig_rsp + 8ull; return; }" + chr(10) +
        "    uint64_t s_rbx = c->rbx, s_rbp = c->rbp, s_rsi = c->rsi, s_rdi = c->rdi;" + chr(10) +
        "    uint32_t total_sz = rd32(self + 0x70ull), stride = rd32(self + 0x5cull);" + chr(10) +
        "    uint32_t sub_idx  = (total_sz - 1u) / stride;" + chr(10) +
        "    *(uint32_t *)(uintptr_t)(self + 0x58ull) = sub_idx;" + chr(10) +
        "    uint64_t buf = rd64(rd64(self + 0x48ull) + (uint64_t)(int64_t)(int32_t)sub_idx * 8ull);" + chr(10) +
        "    uint64_t ctx = rd64(rhi + 0x30ull), sp = orig_rsp - 0x58ull;" + chr(10) +
        "    uint64_t mapped_ptr = sp + 0x38ull;" + chr(10) +
        "    *(uint64_t *)(uintptr_t)mapped_ptr = 0ull;" + chr(10) +
        "    *(uint64_t *)(uintptr_t)(sp + 0x28ull) = mapped_ptr;" + chr(10) +
        "    *(uint32_t *)(uintptr_t)(sp + 0x20ull) = 0u;" + chr(10) +
        "    c->rcx = ctx; c->rdx = buf; c->r8 = 0; c->r9 = 4;" + chr(10) +
        "    c->rsp = sp - 8ull; *(uint64_t *)(uintptr_t)c->rsp = 0x1410929c3ull;" + chr(10) +
        "    call_ind(c, rd64(rd64(ctx) + 0x70ull));" + chr(10) +
        "    void *dst = *(void **)(uintptr_t)mapped_ptr;" + chr(10) +
        "    const void *src = *(const void **)(uintptr_t)(self + 0x68ull);" + chr(10) +
        "    if (dst && src && total_sz) __builtin_memcpy(dst, src, total_sz);" + chr(10) +
        "    buf = rd64(rd64(self + 0x48ull) + (uint64_t)(int64_t)(int32_t)rd32(self + 0x58ull) * 8ull);" + chr(10) +
        "    ctx = rd64(rhi + 0x30ull);" + chr(10) +
        "    c->rcx = ctx; c->rdx = buf; c->r8 = 0;" + chr(10) +
        "    c->rsp = sp - 8ull; *(uint64_t *)(uintptr_t)c->rsp = 0x141092a13ull;" + chr(10) +
        "    call_ind(c, rd64(rd64(ctx) + 0x78ull));" + chr(10) +
        "    *(uint32_t *)(uintptr_t)(self + 0x64ull) = 0u;" + chr(10) +
        "    *(uint32_t *)(uintptr_t)(self + 0x70ull) = 0u;" + chr(10) +
        "    c->rbx = s_rbx; c->rbp = s_rbp; c->rsi = s_rsi; c->rdi = s_rdi;" + chr(10) +
        "    c->rax = 1; c->rsp = orig_rsp + 8ull;" + chr(10) +
        "}")
    open(p200, "w").write(s)
    patched.append("code_0200")

# 9. code_0205.c: Proven 5-arg Native Zlib + Adler32 (F_141108660) + Barrier-Free LZO1X (F_1410f64b0)
p205 = os.path.join(src_dir, "code_0205.c")
if os.path.exists(p205):
    t = open(p205).read()
    HDR = (
        "extern int rt_zlib_uncompress_wb(uint64_t, uint64_t, uint64_t, uint32_t, int);" + chr(10) +
        "extern uint32_t rt_zlib_adler32(uint32_t, uint64_t, uint32_t);" + chr(10)
    )
    WRAP_UNCOMP = (
        "void F_141104480(CPU *c) {" + chr(10) +
        "    uint32_t orig_cap = rd32(c->rdx);" + chr(10) +
        "    int rc = rt_zlib_uncompress_wb(c->rcx, c->rdx, c->r8, (uint32_t)c->r9, 15);" + chr(10) +
        "    if (rc == 0) { c->rax = 0ull; c->rsp += 8ull; return; }" + chr(10) +
        "    wr32(c->rdx, orig_cap);" + chr(10) +
        "    F_141104480_orig(c);" + chr(10) +
        "}"
    )
    if "F_141104480_orig" not in t and "void F_141104480(CPU *c) {" in t:
        t = t.replace("void F_141104480(CPU *c) {", HDR + "static void F_141104480_orig(CPU *c) {", 1)
        nx = t.find(chr(10) + "void F_", t.find("static void F_141104480_orig(CPU *c) {") + 20)
        assert nx > 0
        t = t[:nx] + chr(10) + WRAP_UNCOMP + chr(10) + t[nx:]
    t = replace_fn(t, "F_141108660", "void F_141108660(CPU *c) { c->rax = (uint64_t)rt_zlib_adler32((uint32_t)c->rcx, c->rdx, (uint32_t)c->r8); c->rsp += 8ull; }")
    if "ak_nt_wr8" not in t:
        t = strip_write_barriers_in_fn(t, "F_1410f64b0", True)
    open(p205, "w").write(t)
    patched.append("code_0205")

# 10. code_0206.c: Native ARM64 LZ4_decompress_fast
p206 = os.path.join(src_dir, "code_0206.c")
if os.path.exists(p206):
    s = open(p206).read()
    lz4_decl = "extern int32_t rt_lz4_decompress_fast(const uint8_t *src, uint8_t *dst, int32_t originalSize);" + chr(10)
    if "rt_lz4_decompress_fast" not in s:
        inc_end = s.rfind("#include")
        nl_pos = s.find(chr(10), inc_end)
        s = s[:nl_pos+1] + lz4_decl + s[nl_pos+1:]
        s = replace_fn(s, "F_14110c530",
            "void F_14110c530(CPU *c) { c->rax = (uint32_t)rt_lz4_decompress_fast((const uint8_t *)(uintptr_t)c->rcx, (uint8_t *)(uintptr_t)c->rdx, (int32_t)(uint32_t)c->r8); c->rsp += 8; }")
    open(p206, "w").write(s)
    patched.append("code_0206")

# 11. code_0216.c: Scaleform GRefCountBase::Release LSE Fast-Path (F_141220050, 2,449x!)
p216 = os.path.join(src_dir, "code_0216.c")
if os.path.exists(p216):
    s = open(p216).read()
    s = replace_fn(s, "F_141220050",
        "void F_141220050(CPU *c) {" + chr(10) +
        "    uint64_t self = c->rcx;" + chr(10) +
        "    if (__builtin_expect(__atomic_fetch_sub((uint32_t *)(uintptr_t)(self + 8ull), 1u, __ATOMIC_ACQ_REL) != 1u, 1)) { c->rsp += 8ull; return; }" + chr(10) +
        "    if (self) {" + chr(10) +
        "        uint64_t orig_rsp = c->rsp;" + chr(10) +
        "        c->rdx = 1ull; c->rsp = orig_rsp - 0x30ull; *(uint64_t *)(uintptr_t)c->rsp = 0x141220069ull;" + chr(10) +
        "        call_ind(c, rd64(rd64(self)));" + chr(10) +
        "        c->rsp = orig_rsp;" + chr(10) +
        "    }" + chr(10) +
        "    c->rsp += 8ull;" + chr(10) +
        "}")
    open(p216, "w").write(s)
    patched.append("code_0216")
    print("✅ Patched code_0216.c (Scaleform Release LSE fast-path, 2,449x!)")

# 12. code_0267.c & code_0269.c: Wwise Audio + Vorbis oggpack_read
p267 = os.path.join(src_dir, "code_0267.c")
if os.path.exists(p267):
    s = open(p267).read()
    s = replace_fn(s, "F_1415f2570", "void F_1415f2570(CPU *c) { c->rax = (uint32_t)(rd32(0x143155e94ull) << 1); c->rsp += 8; }")
    open(p267, "w").write(s)
    patched.append("code_0267")

p269 = os.path.join(src_dir, "code_0269.c")
if os.path.exists(p269):
    s = open(p269).read()
    if "ak_nt_wr8" not in s:
        s = strip_write_barriers_in_fn(s, "F_14161b650", False)
    open(p269, "w").write(s)
    patched.append("code_0269")

# 13. code_0276.c & code_0277.c: All 43 Static CRT Memory, String, Math, Stack & F_1416c28a4 (3,161x) Intrinsics!
p276 = os.path.join(src_dir, "code_0276.c")
if os.path.exists(p276):
    s = open(p276).read()
    s = replace_fn(s, "F_1416c26d8", "void F_1416c26d8(CPU *c) { if (c->r8) __builtin_memcpy((void *)(uintptr_t)c->rcx, (const void *)(uintptr_t)c->rdx, (size_t)c->r8); c->rax = c->rcx; c->rsp += 8; }")
    s = replace_fn(s, "F_1416c26d2", "void F_1416c26d2(CPU *c) { if (c->r8) __builtin_memset((void *)(uintptr_t)c->rcx, (int)(c->rdx & 0xFFu), (size_t)c->r8); c->rax = c->rcx; c->rsp += 8; }")
    s = replace_fn(s, "F_1416c28e6", "void F_1416c28e6(CPU *c) { if (c->r8) __builtin_memmove((void *)(uintptr_t)c->rcx, (const void *)(uintptr_t)c->rdx, (size_t)c->r8); c->rax = c->rcx; c->rsp += 8; }")
    s = replace_fn(s, "F_1416c298a", "void F_1416c298a(CPU *c) { c->rax = (uint64_t)(int64_t)__builtin_memcmp((const void *)(uintptr_t)c->rcx, (const void *)(uintptr_t)c->rdx, (size_t)c->r8); c->rsp += 8; }")
    s = replace_fn(s, "F_1416c30da", "void F_1416c30da(CPU *c) { c->rax = (uint64_t)__builtin_strlen((const char *)(uintptr_t)c->rcx); c->rsp += 8; }")
    s = replace_fn(s, "F_1416c29c0", "void F_1416c29c0(CPU *c) { c->rax = (uint64_t)(int64_t)__builtin_strncmp((const char *)(uintptr_t)c->rcx, (const char *)(uintptr_t)c->rdx, (size_t)c->r8); c->rsp += 8; }")
    s = replace_fn(s, "F_1416c2af8", "void F_1416c2af8(CPU *c) { c->rax = (uint64_t)(uintptr_t)__builtin_strchr((const char *)(uintptr_t)c->rcx, (int)c->rdx); c->rsp += 8; }")
    s = replace_fn(s, "F_1416c2afe", "void F_1416c2afe(CPU *c) { c->rax = (uint64_t)(uintptr_t)__builtin_strrchr((const char *)(uintptr_t)c->rcx, (int)c->rdx); c->rsp += 8; }")
    s = replace_fn(s, "F_1416c28e0", "void F_1416c28e0(CPU *c) { c->rax = (uint64_t)(uintptr_t)__builtin_strstr((const char *)(uintptr_t)c->rcx, (const char *)(uintptr_t)c->rdx); c->rsp += 8; }")
    s = replace_fn(s, "F_1416c2f20", "void F_1416c2f20(CPU *c) { c->rsp += 8; }")
    s = replace_fn(s, "F_1416c2900", "void F_1416c2900(CPU *c) { c->rsp += 8; }")
    s = replace_fn(s, "F_1416c28a4",
        "extern void F_1416c27f4(CPU *c);" + chr(10) +
        "void F_1416c28a4(CPU *c) {" + chr(10) +
        "    uint64_t orig_rsp = c->rsp;" + chr(10) +
        "    c->rsp = orig_rsp - 0x30ull; *(uint64_t *)(uintptr_t)c->rsp = 0x1416c28adull;" + chr(10) +
        "    F_1416c27f4(c);" + chr(10) +
        "    c->rax = (c->rax != 0ull) ? 0ull : 0xffffffffull;" + chr(10) +
        "    c->rsp = orig_rsp + 8ull;" + chr(10) +
        "}")
    for fn, op in [
        ("F_1416c30bc", "__builtin_sqrtf"), ("F_1416c30b6", "__builtin_floorf"), ("F_1416c30b0", "__builtin_ceilf"),
        ("F_1416c28bc", "__builtin_sinf"),  ("F_1416c28c2", "__builtin_cosf"),   ("F_1416c28c8", "__builtin_tanf"),
        ("F_1416c2960", "__builtin_asinf"), ("F_1416c2966", "__builtin_acosf"),  ("F_1416c2984", "__builtin_atanf"),
        ("F_1416c2978", "__builtin_expf"),  ("F_1416c297e", "__builtin_logf"),   ("F_1416c29a8", "__builtin_log10f")
    ]:
        s = replace_fn(s, fn, f"void {fn}(CPU *c) {{ c->xmm[0].f[0] = {op}(c->xmm[0].f[0]); c->rsp += 8; }}")
    for fn, op in [("F_1416c26c6", "__builtin_powf"), ("F_1416c28ce", "__builtin_atan2f"), ("F_1416c2972", "__builtin_fmodf")]:
        s = replace_fn(s, fn, f"void {fn}(CPU *c) {{ c->xmm[0].f[0] = {op}(c->xmm[0].f[0], (c->xmm + 1)->f[0]); c->rsp += 8; }}")
    for fn, op in [("F_1416c30c2", "__builtin_sqrt"), ("F_1416c30ec", "__builtin_floor"), ("F_1416c299c", "__builtin_sin"), ("F_1416c29a2", "__builtin_cos")]:
        s = replace_fn(s, fn, f"void {fn}(CPU *c) {{ double a, r; __builtin_memcpy(&a, c->xmm, 8); r = {op}(a); __builtin_memcpy(c->xmm, &r, 8); c->rsp += 8; }}")
    for fn, op in [("F_1416c3110", "__builtin_atan2"), ("F_1416c3116", "__builtin_fmod")]:
        s = replace_fn(s, fn, f"void {fn}(CPU *c) {{ double a, b, r; __builtin_memcpy(&a, c->xmm, 8); __builtin_memcpy(&b, c->xmm + 1, 8); r = {op}(a, b); __builtin_memcpy(c->xmm, &r, 8); c->rsp += 8; }}")
    open(p276, "w").write(s)
    patched.append("code_0276")

p277 = os.path.join(src_dir, "code_0277.c")
if os.path.exists(p277):
    s = open(p277).read()
    s = replace_fn(s, "F_1416c31ac", "void F_1416c31ac(CPU *c) { c->rax = (uint64_t)(int64_t)__builtin_strcmp((const char *)(uintptr_t)c->rcx, (const char *)(uintptr_t)c->rdx); c->rsp += 8; }")
    s = replace_fn(s, "F_1416c31b8", "void F_1416c31b8(CPU *c) { c->xmm[0].f[0] = __builtin_tanhf(c->xmm[0].f[0]); c->rsp += 8; }")
    for fn, op in [
        ("F_1416c3140", "__builtin_tan"), ("F_1416c3146", "__builtin_acos"), ("F_1416c3170", "__builtin_asin"),
        ("F_1416c3176", "__builtin_atan"), ("F_1416c317c", "__builtin_ceil"), ("F_1416c3182", "__builtin_exp"),
        ("F_1416c3188", "__builtin_log"), ("F_1416c31b2", "__builtin_log10")
    ]:
        s = replace_fn(s, fn, f"void {fn}(CPU *c) {{ double a, r; __builtin_memcpy(&a, c->xmm, 8); r = {op}(a); __builtin_memcpy(c->xmm, &r, 8); c->rsp += 8; }}")
    s = replace_fn(s, "F_1416c318e", "void F_1416c318e(CPU *c) { double a, b, r; __builtin_memcpy(&a, c->xmm, 8); __builtin_memcpy(&b, c->xmm + 1, 8); r = __builtin_pow(a, b); __builtin_memcpy(c->xmm, &r, 8); c->rsp += 8; }")
    open(p277, "w").write(s)
    patched.append("code_0277")


# === WAVE 3 + WAVE 4 PURE ARM64 & NEON ENGINE OVERHAUL ===
if os.path.exists(p000):
    s = open(p000).read()
    if "void F_14000db40(CPU *c) {" in s and "0x143a9f930ull" in s:
        s = replace_fn(s, "F_14000db40",
            "void F_14000db40(CPU *c) {" + chr(10) +
            "    float *out = (float *)(uintptr_t)c->rcx;" + chr(10) +
            "    const uint32_t *rot = (const uint32_t *)(uintptr_t)c->rdx;" + chr(10) +
            "    const uint32_t *org = (const uint32_t *)(uintptr_t)c->r8;" + chr(10) +
            "    uint32_t p_u = *(rot + 0), y_u = *(rot + 1), r_u = *(rot + 2);" + chr(10) +
            "    const float *trig = (const float *)(uintptr_t)0x143a9f930ull;" + chr(10) +
            "    float SR = *(trig + (uint16_t)r_u), SP = *(trig + (uint16_t)p_u), SY = *(trig + (uint16_t)y_u);" + chr(10) +
            "    float CR = *(trig + (uint16_t)(r_u + 0x4000u)), CP = *(trig + (uint16_t)(p_u + 0x4000u)), CY = *(trig + (uint16_t)(y_u + 0x4000u));" + chr(10) +
            "    uint32_t sign_m = *(const uint32_t *)(uintptr_t)0x141bc1830ull;" + chr(10) +
            "    float SPSR = SP * SR, CRSP = CR * SP;" + chr(10) +
            "    float m6 = CP * SR, m8 = CRSP * CY + SY * SR;" + chr(10) +
            "    uint32_t m6u, m8u; __builtin_memcpy(&m6u, &m6, 4); m6u ^= sign_m; __builtin_memcpy(&m6, &m6u, 4);" + chr(10) +
            "    __builtin_memcpy(&m8u, &m8, 4); m8u ^= sign_m; __builtin_memcpy(&m8, &m8u, 4);" + chr(10) +
            "    *(out + 0) = CY * CP; *(out + 1) = CP * SY; *(out + 2) = SP; *(out + 3) = 0.0f;" + chr(10) +
            "    *(out + 4) = SPSR * CY - CR * SY; *(out + 5) = SPSR * SY + CY * CR; *(out + 6) = m6; *(out + 7) = 0.0f;" + chr(10) +
            "    *(out + 8) = m8; *(out + 9) = CY * SR - CRSP * SY; *(out + 10) = CP * CR; *(out + 11) = 0.0f;" + chr(10) +
            "    __builtin_memcpy(out + 12, org, 12); *(out + 15) = 1.0f;" + chr(10) +
            "    __atomic_thread_fence(__ATOMIC_RELEASE);" + chr(10) +
            "    c->r11 = c->rcx; c->rax = c->rcx; c->rsp += 8ull;" + chr(10) +
            "}")
        open(p000, "w").write(s)

if os.path.exists(p185):
    s = open(p185).read()
    if "F_140f638d0_slow" not in s and "void F_140f638d0(CPU *c) {" in s:
        s = s.replace("void F_140f638d0(CPU *c) {", "static __attribute__((noinline)) void F_140f638d0_slow(CPU *c) {", 1)
        nx = s.find(chr(10) + "void F_", s.find("F_140f638d0_slow") + 20)
        fast_638 = (
            chr(10) + "void F_140f638d0(CPU *c) {" + chr(10) +
            "    uint32_t lo = *(const uint32_t *)(uintptr_t)(c->rcx + 8ull);" + chr(10) +
            "    if (__builtin_expect((lo & 0x1000u) != 0u, 1)) {" + chr(10) +
            "        uint32_t hi = *(const uint32_t *)(uintptr_t)(c->rcx + 12ull);" + chr(10) +
            "        c->rdx = hi; c->rcx = lo; c->rax = ((uint64_t)hi << 32) | (uint64_t)lo; c->rsp += 8ull; return;" + chr(10) +
            "    }" + chr(10) +
            "    F_140f638d0_slow(c);" + chr(10) +
            "}" + chr(10)
        )
        s = s[:nx] + fast_638 + s[nx:]
    if "F_140f577d0_slow" not in s and "void F_140f577d0(CPU *c) {" in s:
        s = s.replace("void F_140f577d0(CPU *c) {", "extern void F_140fa4e90(CPU *c);" + chr(10) + "static __attribute__((noinline)) void F_140f577d0_slow(CPU *c) {", 1)
        nx = s.find(chr(10) + "void F_", s.find("F_140f577d0_slow") + 20)
        fast_577 = (
            chr(10) + "void F_140f577d0(CPU *c) {" + chr(10) +
            "    uint64_t g = rd64(0x14347ac90ull);" + chr(10) +
            "    if (__builtin_expect(g != 0ull, 1)) { c->rcx = g; c->rdx = g; c->r8 = g; F_140fa4e90(c); return; }" + chr(10) +
            "    F_140f577d0_slow(c);" + chr(10) +
            "}" + chr(10)
        )
        s = s[:nx] + fast_577 + s[nx:]
    open(p185, "w").write(s)

p188 = os.path.join(src_dir, "code_0188.c")
if os.path.exists(p188):
    s = open(p188).read()
    if "void F_140fb44d0(CPU *c) {" in s:
        s = replace_fn(s, "F_140fb44d0",
            "void F_140fb44d0(CPU *c) {" + chr(10) +
            "    uint64_t *tbl = (uint64_t *)(uintptr_t)0x143a82fe0ull;" + chr(10) +
            "    const uint64_t def_fn = 0x140fa5fc0ull;" + chr(10) +
            "    if (__builtin_expect(*(const uint32_t *)(uintptr_t)0x143a8bc60ull == 0u, 0)) {" + chr(10) +
            "        *(uint32_t *)(uintptr_t)0x143a8bc60ull = 1u;" + chr(10) +
            "        for (uint32_t i = 0; i < 0x1000u; i++) *(tbl + i) = def_fn;" + chr(10) +
            "        c->r8 = 0ull;" + chr(10) +
            "    }" + chr(10) +
            "    uint32_t idx32 = (uint32_t)c->rcx;" + chr(10) +
            "    if (idx32 != 0xffffffffu) {" + chr(10) +
            "        int32_t sidx = (int32_t)idx32;" + chr(10) +
            "        if (sidx < 0 || idx32 > 0x1000u || *(tbl + (int64_t)sidx) != def_fn) {" + chr(10) +
            "            *(uint32_t *)(uintptr_t)0x143a8b070ull = idx32;" + chr(10) +
            "        }" + chr(10) +
            "        uint64_t vt = *(const uint64_t *)(uintptr_t)c->rdx;" + chr(10) +
            "        c->rcx = (uint64_t)(int64_t)sidx;" + chr(10) +
            "        *(tbl + (int64_t)sidx) = vt;" + chr(10) +
            "        c->rax = vt & ~0xFFull;" + chr(10) +
            "    } else {" + chr(10) +
            "        c->rax = c->rax & ~0xFFull;" + chr(10) +
            "    }" + chr(10) +
            "    c->r9 = def_fn; c->r10 = 0x143a82fe0ull; c->rsp += 8ull;" + chr(10) +
            "}")
    open(p188, "w").write(s)
    if "code_0188" not in patched: patched.append("code_0188")

for bname, fn_list in [
    ("code_0001", ["F_14000fb60", "F_140012200", "F_14000f990", "F_140010140"]),
    ("code_0045", ["F_14043b8d0"]),
    ("code_0063", ["F_1405ac510"]),
    ("code_0134", ["F_140af2730"]),
]:
    bp = os.path.join(src_dir, bname + ".c")
    if os.path.exists(bp):
        bs = open(bp).read()
        ordered = sorted([f for f in fn_list if ("void " + f + "(CPU *c) {") in bs], key=lambda f: bs.find("void " + f + "(CPU *c) {"))
        for fn_t in ordered:
            bs = strip_write_barriers_in_fn(bs, fn_t, True)
        if ordered:
            open(bp, "w").write(bs)
            if bname not in patched: patched.append(bname)

# Wave 4: Run ak_post_neon_and_loops (26+ hardware NEON SIMD ops + loop fences + avg8 natives) & ak_x86scan (leaf register promotion) across ALL code_*.c in src_dir!
import collections as _col, glob as _glob
_sdir = os.path.dirname(os.path.abspath(__file__))
if _sdir not in sys.path: sys.path.insert(0, _sdir)
import ak_post_neon_and_loops as _akpost
import ak_x86scan as _akscan


# Wave 5: Hook BmSDK-AK EngineTick (F_1405d9850 in code_0066.c) + protect CI sed c->fn anchors
p066 = os.path.join(src_dir, "code_0066.c")
if os.path.exists(p066):
    s066 = open(p066).read()
    if "void F_1405d9850(CPU *c) {" in s066 and "ak_bmsdk_tick" not in s066:
        s066 = s066.replace("void F_1405d9850(CPU *c) {", "extern void ak_bmsdk_tick(CPU *c);" + chr(10) + "void F_1405d9850(CPU *c) { ak_bmsdk_tick(c);", 1)
        open(p066, "w").write(s066)
        if "code_0066" not in patched: patched.append("code_0066")
_neon_files = 0
_tot_post = _col.Counter()
_tot_scan = _col.Counter()
for _cf in sorted(_glob.glob(os.path.join(src_dir, "code_*.c"))):
    _bname = os.path.basename(_cf)[:-2]
    _orig = open(_cf).read()
    _st_p = _col.Counter()
    _after_p = _akpost.process(_orig, _st_p, True)
    if _after_p != _orig or _bname in patched:
        _st_s = _col.Counter()
        _rep_s = []
        _keep_fn = (_bname in ('code_0000', 'code_0165', 'code_0199'))
        _after_s = _akscan.process(_after_p, _st_s, _rep_s, _cf, _keep_fn)
        open(_cf, "w").write(_after_s)
        _tot_post.update(_st_p)
        _tot_scan.update(_st_s)
        _neon_files += 1
        if _bname not in patched:
            patched.append(_bname)

print(f"Wave 4 NEON + Leaf-Reg Pass modified {_neon_files} files! NEON stats={dict(_tot_post)} | Leaf-localized={_tot_scan['leaf-localized']}")

manifest_p = os.path.join(src_dir, "patched_manifest.txt")
open(manifest_p, "w").write(chr(10).join(patched) + chr(10))
print("Wrote Wave 2 patched_manifest.txt:", patched)


# --- Full Team-BmSDK 6 Epic Detour Wrappers ---
_bmsdk_hooks = [
    ("code_0066.c", "F_1405d9850", "ak_hook_EngineTick"),
    ("code_0188.c", "F_140fbbb20", "ak_hook_ProcessInternal"),
    ("code_0199.c", "F_141087f80", "ak_hook_ProcessDeferredMessage"),
    ("code_0185.c", "F_140f63450", "ak_hook_AddObject"),
    ("code_0185.c", "F_140f6dab0", "ak_hook_ConditionalPostLoad"),
    ("code_0185.c", "F_140f638d0", "ak_hook_ConditionalDestroy"),
]
for _cf_name, _sym, _hook_fn in _bmsdk_hooks:
    _cf_path = os.path.join(src_dir, _cf_name)
    if os.path.exists(_cf_path):
        _s = open(_cf_path).read()
        _target_decl = "void " + _sym + "(CPU *c) {"
        if _target_decl in _s and (_sym + "_orig") not in _s:
            _wrap = (
                "extern void " + _hook_fn + "(CPU *c);" + chr(10) +
                "void " + _sym + "_orig(CPU *c);" + chr(10) +
                "void " + _sym + "(CPU *c) { " + _hook_fn + "(c); }" + chr(10) +
                "void " + _sym + "_orig(CPU *c) {"
            )
            _s = _s.replace(_target_decl, _wrap, 1)
            open(_cf_path, "w").write(_s)
            if "patched_files" in dir() and isinstance(patched_files, list) and _cf_name not in patched_files:
                patched_files.append(_cf_name)
            with open("patched_manifest.txt", "a") as _mf:
                _mf.write(_cf_name + chr(10))
            print("Patched BmSDK Epic detour:", _sym, "in", _cf_name)
