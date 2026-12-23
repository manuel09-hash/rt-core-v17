#!/usr/bin/env python3
"""Whole-tree scanner/patcher for generated code_*.c.  usage: ak_x86scan.py SRC_DIR [--write] [--keep-fn]
Passes: (1) drop `c->fn =` stores  (2) leaf functions: move private guest-stack slots into a host local
(3) MSVC -1/0/1 results for the native strcmp/strncmp/memcmp  (4) natives  (5) report-only findings.
Default is a dry run. --write keeps .bak files."""
import os, re, sys, shutil, collections

HEAD = re.compile(r'^(?:static )?(?:__attribute__\(\([^\n]*?\)\) )?void (F_[0-9a-f]+\w*)\(CPU \*c\) \{', re.M)
CALL = re.compile(r'\bF_[0-9a-f]+\w*\(c\)|\bI_\w+\(|call_ind|missing_func|rt_sj|rt_eh|rt_setjmp|\bPUSH\(c')
REG = re.compile(r'\bR_r\w+')
SIZES = {'8': 1, '16': 2, '32': 4, '64': 8, 'f': 4, 'd': 8, 'x': 16}
ACCESS = re.compile(r'\b(rd|wr)s?(8|16|32|64|f|d|x)\(\(uint64_t\)\((R_r\w+)(?: \+ (0x[0-9a-f]+)ull)?\)')
ARITH = re.compile(r'\{ uint64_t a = R_rsp, b = \(uint64_t\)(0x[0-9a-f]+)ull, r;.*?r = \(uint64_t\)\(a ([-+]) b\);.*?R_rsp = \(uint64_t\)\(r\); \}')
ASSIGN = re.compile(r'^\s*(R_r\w+) = (.*);\s*$')
WRITEBACK = re.compile(r'\{ (?:C\.[\w\[\]]+ = [RX]_\w+; )+return; \}|^\s*(?:C\.[\w\[\]]+ = [RX]_\w+; )+$')
MIXED = 'mixed'

class Skip(Exception): pass

def s64(v): return v - (1 << 64) if v >> 63 else v

def step(line, st, edits):
    """Transfer function for one line. st: reg -> offset from entry rsp. edits: list filled with the new line."""
    st = dict(st)
    body = WRITEBACK.sub('', line)
    new = line
    m = ARITH.search(body)
    if m:
        if not isinstance(st.get('R_rsp'), int): raise Skip('rsp unknown')
        k = int(m[1], 16)
        st['R_rsp'] += k if m[2] == '+' else -k
        edits.append(new); return st
    m = re.match(r'^\s*PUSHL\((.*)\);\s*$', body)
    if m:
        if REG.search(m[1]) and any(r in st for r in REG.findall(m[1]) if r != 'R_rsp') : raise Skip('push of stack pointer')
        st['R_rsp'] -= 8; o = st['R_rsp']
        edits.append('    { uint64_t pv_ = (uint64_t)(%s); R_rsp -= 8; wrs64(AKF(%d), pv_); }' % (m[1], o)); return st
    m = re.match(r'^\s*\{ uint64_t v = POPL\(\); (R_\w+) = (.*); \}\s*$', body)
    if m:
        o = st['R_rsp']; st['R_rsp'] += 8; st.pop(m[1], None)
        edits.append('    { uint64_t v = rds64(%s); R_rsp += 8; %s = %s; }' % ('AKF(%d)' % o if o < 0 else 'R_rsp', m[1], m[2]))
        return st
    if re.match(r'^\s*R_rsp \+= 8;', body):     # the guest ret
        st['R_rsp'] = st.get('R_rsp', 0) + 8
        edits.append(new); return st
    def repl(a):
        kind, size, reg, k = a[1], a[2], a[3], a[4]
        if reg not in st: return a[0]
        if st[reg] == MIXED: raise Skip('ambiguous stack pointer')
        off = st[reg] + (s64(int(k, 16)) if k else 0)
        if off >= 0: return a[0]                       # caller memory / home space: stays guest
        if off + SIZES[size] > 0: raise Skip('straddles return address')
        return '%ss%s(AKF(%d)' % (kind, size, off)
    new = ACCESS.sub(repl, new)
    rest = WRITEBACK.sub('', ACCESS.sub('A(', body))
    m = ASSIGN.match(rest)
    if m:
        expr = re.sub(r'\(uint64_t\)|[()]', '', m[2])
        a = re.fullmatch(r'(R_r\w+)(?: \+ (0x[0-9a-f]+)ull)?', expr)
        if a and a[1] in st:
            st[m[1]] = MIXED if st[a[1]] == MIXED else st[a[1]] + (s64(int(a[2], 16)) if a[2] else 0)
        else:
            if any(r in st for r in REG.findall(m[2])): raise Skip('stack pointer escapes')
            st.pop(m[1], None)
    else:
        used = [r for r in REG.findall(rest) if r in st]
        if used:
            # anything else that touches a stack alias (index register, stored pointer, partial write) aborts
            raise Skip('stack pointer used: ' + used[0])
    edits.append(new); return st

def merge(a, b):
    if a is None: return dict(b)
    return {r: (a[r] if a.get(r) == b.get(r) else MIXED) for r in set(a) | set(b)}

def localize(fn):
    if CALL.search(fn) or re.search(r'\bswitch\b', fn) or 'R_rsp' not in fn: raise Skip('not a plain leaf')
    lines = fn.split('\n')
    labels = {m[1]: i for i, l in enumerate(lines) for m in [re.match(r'^\s*(L_\w+):', l)] if m}
    start = next((i for i, l in enumerate(lines) if re.search(r'uint64_t R_\w+ = C\.', l)), None)
    if start is None: raise Skip('no register cache')
    ins = {start + 1: {'R_rsp': 0}}; out = {}; work = [start + 1]; n = 0
    while work:
        i = work.pop(); n += 1
        if n > 40 * len(lines): raise Skip('no fixpoint')
        if i >= len(lines) - 1: continue
        l = lines[i]; st = ins[i]; succ = [i + 1]; e = []
        g = re.match(r'^\s*(?:if \([^;{}]*\) )?goto (L_\w+);', l)
        if re.match(r'^\s*L_\w+:;?\s*$', l): e.append(l)
        elif g:
            e.append(l); succ = [labels[g[1]]] + ([i + 1] if l.strip().startswith('if') else [])
        elif 'goto' in l: raise Skip('complex goto')
        else:
            st = step(l, st, e)
            if 'return;' in l: succ = []
        out[i] = e[0]
        for j in succ:
            m = merge(ins.get(j), st)
            if m != ins.get(j): ins[j] = m; work.append(j)
    new = [out.get(i, l) for i, l in enumerate(lines)]
    text = '\n'.join(new)
    offs = [int(x) for x in re.findall(r'AKF\((-\d+)\)', text)]
    if not offs: raise Skip('no private slots')
    size = (-min(offs) + 15) & ~15
    text = re.sub(r'AKF\((-\d+)\)', lambda m: '(uint64_t)(uintptr_t)(ak_fr + %d)' % (size + int(m[1])), text)
    # xmm6-15 are callee-saved: if saved to a private slot and reloaded from the same one, skip the write-back
    for k in range(6, 16):
        saved = set(re.findall(r'wrsx\(\(uint64_t\)\(uintptr_t\)\(ak_fr \+ (\d+)\), X_%d\)' % k, text))
        loaded = set(re.findall(r'\bX_%d = rdsx\(\(uint64_t\)\(uintptr_t\)\(ak_fr \+ (\d+)\)\)' % k, text))
        if saved and saved == loaded: text = text.replace('C.xmm[%d] = X_%d; ' % (k, k), '')
    first, rest = text.split('\n', 1)
    return first + '\n    uint8_t ak_fr[%d] __attribute__((aligned(16)));' % size + '\n' + rest

NATIVES = {
'F_140cab170': r'''void F_140cab170(CPU *c) {
    uint64_t p = c->rcx;
    wr64(p, 0x14211cce0ull); wr64(p + 8, 0); wr64(p + 0x10, 0); wr32(p + 0x18, 0);
    wr64(p + 0x24, 0); wr64(p + 0x2c, 0); wr32(p + 0x34, 0); wr64(p + 0x38, 0x142058328ull);
    for (uint64_t o = 0x40; o <= 0x58; o += 8) wr64(p + o, 0);
    for (uint64_t o = 0x64; o <= 0x94; o += 8) wr64(p + o, 0);
    wr32(p + 0xb0, 0); wr32(p + 0xb4, 0xffffffffu); wr64(p + 0xb8, 0);
    uint32_t f = rd32(p + 0x60) & 0xfffffff8u, v = rd32(0x14311eab4ull) << 3;
    wr32(p + 0x60, ((v ^ f) & 0xf8u) ^ f);
    c->rcx = f; c->rdx = p; c->rax = p; c->rsp += 8ull;
}''',
}

def natives(name, fn):
    if name in NATIVES and '__orig' not in fn: return NATIVES[name]
    if name == 'F_1413cff30':
        return r'''void F_1413cff30(CPU *c) {
    uint64_t self = c->rcx, sp = c->rsp, rc = rd64(self + 8);
    uint32_t n = rd32(rc) - 1u; wr32(rc, n);
    c->rdx = rc;
    if (__builtin_expect(n == 0, 0)) {
        c->rcx = rd64(0x143e0a190ull);
        c->rsp = sp - 0x30ull; wrs64(c->rsp, 0x1413cff4eull);
        call_ind(c, rd64(rd64(c->rcx) + 0x60ull));
    }
    wr32(self, rd32(self) & 0xfffffde0u);
    wr64(self + 8, 0); wr64(self + 0x10, 0); wr64(self + 0x18, 0);
    c->rax = 0; c->rsp = sp + 8ull;
}'''
    return None

def functions(src):
    for m in HEAD.finditer(src):
        e = src.find('\n}', m.start())
        if e > 0 and '}' not in src[m.end():src.find('\n', m.end())]:
            yield m[1], m.start(), e + 2

def process(src, stats, report, path, keep_fn):
    out = []; last = 0
    for name, a, b in functions(src):
        fn = src[a:b]; old = fn
        if not keep_fn:
            fn, n = re.subn(r'^[ \t]*c->fn = 0x[0-9a-f]+ull;\n', '', fn, flags=re.M); stats['fn-store'] += n
        nat = natives(name, fn)
        if nat: fn = nat; stats['native'] += 1
        else:
            try: fn = localize(fn); stats['leaf-localized'] += 1
            except (Skip, KeyError, TypeError) as ex: stats['skip: ' + str(ex).split(':')[0]] += 1
        fn, n = re.subn(r'c->rax = \(uint64_t\)\(int64_t\)(__builtin_(?:strcmp|strncmp|memcmp)\(.*?\)); c->rsp',
                        r'{ int r_ = \1; c->rax = (uint32_t)((r_ > 0) - (r_ < 0)); } c->rsp', fn); stats['crt-sign'] += n
        if re.search(r'0xedb88320|0x04c11db7|0x82f63b78', old, re.I): report.append((path, name, 'CRC polynomial'))
        if re.search(r'goto L_', old) and re.search(r'\bwr(8|32|64)\(', old) and len(old) < 2500:
            labels = [(m[1], m.start()) for m in re.finditer(r'^(L_\w+):', old, re.M)]
            if any(old.find('goto %s;' % l, p) > 0 for l, p in labels): report.append((path, name, 'small store loop (memcpy/memset candidate)'))
        if len(re.findall(r'for \(int k = 0; k < (?:16|8|4); k\+\+\)', old)) >= 2: report.append((path, name, 'scalarized SIMD: re-run patched translator'))
        out.append(src[last:a]); out.append(fn); last = b
    out.append(src[last:])
    return ''.join(out)

def main():
    root = sys.argv[1]; write = '--write' in sys.argv; keep = '--keep-fn' in sys.argv
    stats = collections.Counter(); report = []
    for d, _, files in os.walk(root):
        for f in sorted(files):
            if not re.match(r'code_\d+\.c$', f): continue
            p = os.path.join(d, f); s = open(p).read(); t = process(s, stats, report, p, keep)
            if write and t != s:
                if not os.path.exists(p + '.bak'): shutil.copy(p, p + '.bak')
                open(p, 'w').write(t)
    for k, v in stats.most_common(): print('%8d  %s' % (v, k))
    with open(os.path.join(root, 'ak_scan_report.tsv'), 'w') as f:
        f.writelines('\t'.join(r) + '\n' for r in report)
    print(len(report), 'report-only findings -> ak_scan_report.tsv;', 'WRITTEN' if write else 'dry run')

if __name__ == '__main__': main()
