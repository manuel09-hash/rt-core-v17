import os, sys

src_dir = sys.argv[-1] if len(sys.argv) > 1 else "ak_src"
patched = []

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

# 2. code_0106.c: Native ARM64 FSceneRenderer visibility & distance culler
p106 = os.path.join(src_dir, "code_0106.c")
if os.path.exists(p106):
    t = open(p106).read()
    VIS = """extern int ak_engine_live_tier(void);
void F_140831200(CPU *c) {
    uint64_t view = c->rcx;
    int32_t count = (int32_t)c->rdx;
    uint64_t bptr = c->r8;
    uint64_t out_vis = c->r9;
    uint64_t out_dist = rd64(c->rsp + 0x28ull);
    if (count > 0) {
        float vx = rdf(view + 0x270ull);
        float vy = rdf(view + 0x274ull);
        float vz = rdf(view + 0x278ull);
        int tier = ak_engine_live_tier();
        float dscale = (tier == 0) ? 0.38f : (tier == 1) ? 0.58f : (tier == 2) ? 0.80f : (tier == 3) ? 1.0f : 1.25f;
        float rscale = (tier == 0) ? 18.0f : (tier == 1) ? 11.0f : (tier == 2) ? 6.0f : 0.0f;
        for (int32_t i = 0; i < count; i++) {
            float dx = rdf(bptr) - vx;
            float dy = rdf(bptr + 4ull) - vy;
            float dz = rdf(bptr + 8ull) - vz;
            float dist_sq = dx * dx + dy * dy + dz * dz;
            float max_d = rdf(bptr + 24ull) * dscale;
            uint8_t vis = 0;
            if (dist_sq < max_d * max_d) {
                if (rscale > 0.0f && dist_sq > (3200.0f * 3200.0f)) {
                    float ex = rdf(bptr + 12ull), ey = rdf(bptr + 16ull), ez = rdf(bptr + 20ull);
                    float rad_sq = ex * ex + ey * ey + ez * ez;
                    vis = (rad_sq * (rscale * rscale) >= dist_sq * 0.0001f) ? 1u : 0u;
                } else {
                    vis = 1u;
                }
            }
            wr8(out_vis + (uint64_t)i, vis);
            wrf(out_dist + ((uint64_t)i << 2), __builtin_sqrtf(dist_sq));
            bptr += 28ull;
        }
    }
    c->rsp += 8ull;
}"""
    iv = t.find("void F_140831200(CPU *c) {")
    ev = t.find(chr(10) + "void F_", iv + 10)
    if iv >= 0 and ev > iv:
        t = t[:iv] + VIS + chr(10) + t[ev:]
        open(p106, "w").write(t)
        patched.append("code_0106")

# 3. code_0205.c: Native Android libz.so uncompress (F_141104480) + adler32 (F_141108660)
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
        t = HDR + t
        t = t.replace("void F_141104480(CPU *c) {", "static void F_141104480_orig(CPU *c) {", 1)
        nx = t.find(chr(10) + "void F_", t.find("static void F_141104480_orig(CPU *c) {") + 20)
        assert nx > 0
        t = t[:nx] + chr(10) + WRAP_UNCOMP + chr(10) + t[nx:]
    ia = t.find("void F_141108660(CPU *c) {")
    ea = t.find(chr(10) + "void F_", ia + 20)
    if ia >= 0 and ea > ia:
        t = t[:ia] + WRAP_ADLER + chr(10) + t[ea:]
    open(p205, "w").write(t)
    patched.append("code_0205")

# 4. code_0276.c: Unmask X-Ray on memcpy (F_1416c26d8) & memset (F_1416c26d2) while keeping exact import semantics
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
assert len(patched) == 4, f"Expected 4 patched files, got {patched}"
