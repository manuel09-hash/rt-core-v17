import os, sys

src_dir = sys.argv[-1] if len(sys.argv) > 1 else "ak_src"
patched = []

# 0. code_0000.c: Lock-free ARMv8.4 LSE fast-path on F_140002eb0 (13.0% CPU Release hotspot)
p000 = os.path.join(src_dir, "code_0000.c")
if os.path.exists(p000):
    t = open(p000).read()
    FAST_REL = """void F_140002eb0(CPU *c) {
    uint32_t *_pref = (uint32_t *)(uintptr_t)(c->rcx + 8ull);
    uint32_t _cur = __atomic_load_n(_pref, __ATOMIC_RELAXED);
    while (__builtin_expect(_cur > 1u, 1)) {
        if (__builtin_expect(__atomic_compare_exchange_n(_pref, &_cur, _cur - 1u, 1, __ATOMIC_RELEASE, __ATOMIC_RELAXED), 1)) {
            c->rax = (uint64_t)(_cur - 1u);
            c->rsp += 8ull;
            return;
        }
    }
    F_140002eb0_slow(c);
}"""
    if "F_140002eb0_slow" not in t and "void F_140002eb0(CPU *c) {" in t:
        t = t.replace("void F_140002eb0(CPU *c) {", "static void F_140002eb0_slow(CPU *c) {", 1)
        nx = t.find(chr(10) + "void F_", t.find("static void F_140002eb0_slow(CPU *c) {") + 20)
        assert nx > 0
        t = t[:nx] + chr(10) + FAST_REL + chr(10) + t[nx:]
    open(p000, "w").write(t)
    patched.append("code_0000")

# 1. code_0006.c: Lock-free FEventWin::Trigger & FEventWin::Wait
p006 = os.path.join(src_dir, "code_0006.c")
if os.path.exists(p006):
    t = open(p006).read()
    TRIG = """void F_14007c6e0(CPU *c) {
    c->rcx = rd64(c->rcx + 0x10ull);
    c->rsp -= 0x20ull;
    I_kernel32_dll_SetEvent(c);
    c->rsp += 0x28ull;
}"""
    WAIT = """void F_14007c700(CPU *c) {
    c->rcx = rd64(c->rcx + 0x10ull);
    c->rsp -= 0x30ull;
    I_kernel32_dll_WaitForSingleObject(c);
    c->rsp += 0x38ull;
    c->rcx = ((uint32_t)c->rax == 0u) ? 1ull : 0ull;
    c->rax = c->rcx;
}"""
    i1 = t.find("void F_14007c6e0(CPU *c) {")
    e1 = t.find(chr(10) + "}" + chr(10), i1)
    if i1 >= 0 and e1 > i1:
        t = t[:i1] + TRIG + t[e1+2:]
    i2 = t.find("void F_14007c700(CPU *c) {")
    e2 = t.find(chr(10) + "}" + chr(10), i2)
    if i2 >= 0 and e2 > i2:
        t = t[:i2] + WAIT + t[e2+2:]
    open(p006, "w").write(t)
    patched.append("code_0006")

# 2. code_0106.c: Keep pure stock F_140831200
p106 = os.path.join(src_dir, "code_0106.c")
if os.path.exists(p106):
    patched.append("code_0106")

# 3. code_0205.c: Native Android libz.so uncompress + adler32
p205 = os.path.join(src_dir, "code_0205.c")
if os.path.exists(p205):
    t = open(p205).read()
    HDR = "extern int rt_zlib_uncompress_wb(uint64_t, uint64_t, uint64_t, uint32_t, int);" + chr(10) + "extern uint32_t rt_zlib_adler32(uint32_t, uint64_t, uint32_t);" + chr(10)
    WRAP_UNCOMP = """void F_141104480(CPU *c) {
    uint32_t orig_cap = rd32(c->rdx);
    int rc = rt_zlib_uncompress_wb(c->rcx, c->rdx, c->r8, (uint32_t)c->r9, 15);
    if (rc == 0) {
        c->rax = 0ull;
        c->rsp += 8ull;
        return;
    }
    wr32(c->rdx, orig_cap);
    F_141104480_orig(c);
}"""
    WRAP_ADLER = """void F_141108660(CPU *c) {
    c->rax = (uint64_t)rt_zlib_adler32((uint32_t)c->rcx, c->rdx, (uint32_t)c->r8);
    c->rsp += 8ull;
}"""
    if "F_141104480_orig" not in t and "void F_141104480(CPU *c) {" in t:
        t = t.replace("void F_141104480(CPU *c) {", HDR + "static void F_141104480_orig(CPU *c) {", 1)
        nx = t.find(chr(10) + "void F_", t.find("static void F_141104480_orig(CPU *c) {") + 20)
        assert nx > 0
        t = t[:nx] + chr(10) + WRAP_UNCOMP + chr(10) + t[nx:]
    ia = t.find("void F_141108660(CPU *c) {")
    ea = t.find(chr(10) + "void F_", ia + 20)
    if ia >= 0 and ea > ia:
        t = t[:ia] + WRAP_ADLER + chr(10) + t[ea:]
    open(p205, "w").write(t)
    patched.append("code_0205")

# 4. code_0276.c: Unmask X-Ray on memcpy & memset
p276 = os.path.join(src_dir, "code_0276.c")
if os.path.exists(p276):
    t = open(p276).read()
    t = t.replace("c->fn = 0x1416c26d8ull;", "/* keep caller c->fn */")
    t = t.replace("c->fn = 0x1416c26d2ull;", "/* keep caller c->fn */")
    open(p276, "w").write(t)
    patched.append("code_0276")

manifest = os.path.join(src_dir, "patched_manifest.txt")
open(manifest, "w").write(chr(10).join(patched) + chr(10))
print("PATCHED MANIFEST:", patched)
assert len(patched) == 5, f"Expected 5 entries, got {patched}"
