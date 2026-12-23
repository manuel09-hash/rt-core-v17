#!/usr/bin/env python3
"""Post-translation pass over generated code_*.c (no recompiler needed). Run after ak_x86scan.py --write.
usage: ak_post_neon_and_loops.py SRC_DIR [--write] [--no-loops]     (default: dry run; idempotent)
  1. per-lane SSE loops (exact translator templates) and dpps -> ak_* calls
  2. straight-line array loops: plain accesses + a fence each side (Clang can then vectorize or emit memcpy/memset)
  3. NEON natives for the two 8-wide rounding-average functions F_1411989b0 / F_141199210"""
import os, re, sys, shutil, collections

TEMPLATES = [
    ('{ XMM s_ = @S@, d_ = @D@, r_; for (int k = 0; k < 8; k++) { __typeof__(d_.h[0]) a = d_.h[k], b = s_.h[k]; (void)a; r_.h[k] = ((int16_t)(a + b > 32767 ? 32767 : a + b < -32768 ? -32768 : a + b)); } @D@ = r_; }',
     '@D@ = ak_paddsw(@D@, @S@);'),
    ('{ XMM s_ = @S@, d_ = @D@, r_; for (int k = 0; k < 8; k++) { __typeof__(d_.h[0]) a = d_.h[k], b = s_.h[k]; (void)a; r_.h[k] = ((int16_t)(a - b > 32767 ? 32767 : a - b < -32768 ? -32768 : a - b)); } @D@ = r_; }',
     '@D@ = ak_psubsw(@D@, @S@);'),
    ('{ XMM s_ = @S@, d_ = @D@, r_; for (int k = 0; k < 16; k++) { __typeof__(d_.c[0]) a = d_.c[k], b = s_.c[k]; (void)a; r_.c[k] = ((int8_t)(a + b > 127 ? 127 : a + b < -128 ? -128 : a + b)); } @D@ = r_; }',
     '@D@ = ak_paddsb(@D@, @S@);'),
    ('{ XMM s_ = @S@, d_ = @D@, r_; for (int k = 0; k < 16; k++) { __typeof__(d_.c[0]) a = d_.c[k], b = s_.c[k]; (void)a; r_.c[k] = ((int8_t)(a - b > 127 ? 127 : a - b < -128 ? -128 : a - b)); } @D@ = r_; }',
     '@D@ = ak_psubsb(@D@, @S@);'),
    ('{ XMM s_ = @S@, d_ = @D@, r_; for (int k = 0; k < 16; k++) { __typeof__(d_.b[0]) a = d_.b[k], b = s_.b[k]; (void)a; r_.b[k] = ((uint8_t)(a + b > 255 ? 255 : a + b)); } @D@ = r_; }',
     '@D@ = ak_paddusb(@D@, @S@);'),
    ('{ XMM s_ = @S@, d_ = @D@, r_; for (int k = 0; k < 8; k++) { __typeof__(d_.w[0]) a = d_.w[k], b = s_.w[k]; (void)a; r_.w[k] = ((uint16_t)(a + b > 65535 ? 65535 : a + b)); } @D@ = r_; }',
     '@D@ = ak_paddusw(@D@, @S@);'),
    ('{ XMM s_ = @S@, d_ = @D@, r_; for (int k = 0; k < 16; k++) { __typeof__(d_.b[0]) a = d_.b[k], b = s_.b[k]; (void)a; r_.b[k] = ((uint8_t)(a > b ? a - b : 0)); } @D@ = r_; }',
     '@D@ = ak_psubusb(@D@, @S@);'),
    ('{ XMM s_ = @S@, d_ = @D@, r_; for (int k = 0; k < 8; k++) { __typeof__(d_.w[0]) a = d_.w[k], b = s_.w[k]; (void)a; r_.w[k] = ((uint16_t)(a > b ? a - b : 0)); } @D@ = r_; }',
     '@D@ = ak_psubusw(@D@, @S@);'),
    ('{ XMM s_ = @S@, d_ = @D@, r_; for (int k = 0; k < 16; k++) { __typeof__(d_.b[0]) a = d_.b[k], b = s_.b[k]; (void)a; r_.b[k] = ((uint8_t)((a + b + 1) >> 1)); } @D@ = r_; }',
     '@D@ = ak_pavgb(@D@, @S@);'),
    ('{ XMM s_ = @S@, d_ = @D@, r_; for (int k = 0; k < 8; k++) { __typeof__(d_.w[0]) a = d_.w[k], b = s_.w[k]; (void)a; r_.w[k] = ((uint16_t)((a + b + 1) >> 1)); } @D@ = r_; }',
     '@D@ = ak_pavgw(@D@, @S@);'),
    ('{ XMM s_ = @S@, d_ = @D@, r_; for (int k = 0; k < 16; k++) { __typeof__(d_.c[0]) a = d_.c[k], b = s_.c[k]; (void)a; r_.c[k] = ((int8_t)(b < 0 ? -b : b)); } @D@ = r_; }',
     '@D@ = ak_pabsb(@D@, @S@);'),
    ('{ XMM s_ = @S@, d_ = @D@, r_; for (int k = 0; k < 8; k++) { __typeof__(d_.h[0]) a = d_.h[k], b = s_.h[k]; (void)a; r_.h[k] = ((int16_t)(b < 0 ? -b : b)); } @D@ = r_; }',
     '@D@ = ak_pabsw(@D@, @S@);'),
    ('{ XMM s_ = @S@, d_ = @D@, r_; for (int k = 0; k < 4; k++) { __typeof__(d_.i[0]) a = d_.i[k], b = s_.i[k]; (void)a; r_.i[k] = (b < 0 ? -b : b); } @D@ = r_; }',
     '@D@ = ak_pabsd(@D@, @S@);'),
    ('{ XMM s_ = @S@, d_ = @D@, r_; for (int k = 0; k < 8; k++) { __typeof__(d_.h[0]) a = d_.h[k], b = s_.h[k]; (void)a; r_.h[k] = ((int16_t)(((int32_t)a * b) >> 16)); } @D@ = r_; }',
     '@D@ = ak_pmulhw(@D@, @S@);'),
    ('{ XMM s_ = @S@, d_ = @D@, r_; for (int k = 0; k < 8; k++) { __typeof__(d_.w[0]) a = d_.w[k], b = s_.w[k]; (void)a; r_.w[k] = ((uint16_t)(((uint32_t)a * b) >> 16)); } @D@ = r_; }',
     '@D@ = ak_pmulhuw(@D@, @S@);'),
    ('{ XMM s_ = @S@, d_ = @D@, r_; for (int k = 0; k < 8; k++) { __typeof__(d_.h[0]) a = d_.h[k], b = s_.h[k]; (void)a; r_.h[k] = ((int16_t)(((a * b >> 14) + 1) >> 1)); } @D@ = r_; }',
     '@D@ = ak_pmulhrsw(@D@, @S@);'),
    ('{ XMM s_ = @S@, d_ = @D@, r_; for (int k = 0; k < 16; k++) r_.b[k] = (s_.b[k] & 0x80) ? 0 : d_.b[s_.b[k] & 15]; @D@ = r_; }',
     '@D@ = ak_pshufb(@D@, @S@);'),
    ('{ XMM s_ = @S@, d_ = @D@, r_; for (int k = 0; k < 8; k++) { int a = d_.h[k], b = s_.h[k]; r_.b[k] = (uint8_t)(a > 127 ? 127 : a < -128 ? -128 : a); r_.b[k + 8] = (uint8_t)(b > 127 ? 127 : b < -128 ? -128 : b); } @D@ = r_; }',
     '@D@ = ak_packsswb(@D@, @S@);'),
    ('{ XMM s_ = @S@, d_ = @D@, r_; for (int k = 0; k < 8; k++) { int a = d_.h[k], b = s_.h[k]; r_.b[k] = (uint8_t)(a > 255 ? 255 : a < 0 ? 0 : a); r_.b[k + 8] = (uint8_t)(b > 255 ? 255 : b < 0 ? 0 : b); } @D@ = r_; }',
     '@D@ = ak_packuswb(@D@, @S@);'),
    ('{ XMM s_ = @S@, d_ = @D@, r_; for (int k = 0; k < 4; k++) { int32_t a = d_.i[k], b = s_.i[k]; r_.w[k] = (uint16_t)(a > 32767 ? 32767 : a < -32768 ? -32768 : a); r_.w[k + 4] = (uint16_t)(b > 32767 ? 32767 : b < -32768 ? -32768 : b); } @D@ = r_; }',
     '@D@ = ak_packssdw(@D@, @S@);'),
    ('{ XMM s_ = @S@, d_ = @D@, r_; for (int k = 0; k < 4; k++) { int32_t a = d_.i[k], b = s_.i[k]; r_.w[k] = (uint16_t)(a > 65535 ? 65535 : a < 0 ? 0 : a); r_.w[k + 4] = (uint16_t)(b > 65535 ? 65535 : b < 0 ? 0 : b); } @D@ = r_; }',
     '@D@ = ak_packusdw(@D@, @S@);'),
    ('{ XMM s_ = @S@, d_ = @D@, r_; for (int k = 0; k < 4; k++) r_.i[k] = d_.h[2*k] * s_.h[2*k] + d_.h[2*k+1] * s_.h[2*k+1]; @D@ = r_; }',
     '@D@ = ak_pmaddwd(@D@, @S@);'),
    ('{ XMM s_ = @S@, d_ = @D@, r_; for (int k = 0; k < 8; k++) { int t = d_.b[2*k] * s_.c[2*k] + d_.b[2*k+1] * s_.c[2*k+1]; r_.h[k] = (int16_t)(t > 32767 ? 32767 : t < -32768 ? -32768 : t); } @D@ = r_; }',
     '@D@ = ak_pmaddubsw(@D@, @S@);'),
    ('{ XMM s_ = @S@, d_ = @D@, r_ = {0}; for (int h = 0; h < 2; h++) { uint32_t t = 0; for (int k = 0; k < 8; k++) { int v = d_.b[h*8+k] - s_.b[h*8+k]; t += v < 0 ? -v : v; } r_.q[h] = t; } @D@ = r_; }',
     '@D@ = ak_psadbw(@D@, @S@);'),
    ('{ XMM s_ = @S@, d_ = @D@, r_; for (int k = 0; k < 4; k++) { __typeof__(d_.f[0]) a = d_.f[k], b = s_.f[k]; (void)a; r_.f[k] = (sqrtf(b)); } @D@ = r_; }',
     '@D@ = ak_sqrtps(@D@, @S@);'),
    ('{ XMM s_ = @S@, d_ = @D@, r_; for (int k = 0; k < 4; k++) { __typeof__(d_.f[0]) a = d_.f[k], b = s_.f[k]; (void)a; r_.f[k] = (1.0f / b); } @D@ = r_; }',
     '@D@ = ak_rcpps(@D@, @S@);'),
    ('{ XMM s_ = @S@, d_ = @D@, r_; for (int k = 0; k < 4; k++) { __typeof__(d_.f[0]) a = d_.f[k], b = s_.f[k]; (void)a; r_.f[k] = (1.0f / sqrtf(b)); } @D@ = r_; }',
     '@D@ = ak_rsqrtps(@D@, @S@);'),
    ('{ XMM d_ = @D@, r_ = {0}; for (int k = 1; k < 16; k++) r_.b[k] = d_.b[k - 1]; @D@ = r_; }',
     '@D@ = ak_pslldq(@D@, 1);'),
    ('{ XMM d_ = @D@, r_ = {0}; for (int k = 0; k + 1 < 16; k++) r_.b[k] = d_.b[k + 1]; @D@ = r_; }',
     '@D@ = ak_psrldq(@D@, 1);'),
    ('{ XMM d_ = @D@, r_ = {0}; for (int k = 2; k < 16; k++) r_.b[k] = d_.b[k - 2]; @D@ = r_; }',
     '@D@ = ak_pslldq(@D@, 2);'),
    ('{ XMM d_ = @D@, r_ = {0}; for (int k = 0; k + 2 < 16; k++) r_.b[k] = d_.b[k + 2]; @D@ = r_; }',
     '@D@ = ak_psrldq(@D@, 2);'),
    ('{ XMM d_ = @D@, r_ = {0}; for (int k = 3; k < 16; k++) r_.b[k] = d_.b[k - 3]; @D@ = r_; }',
     '@D@ = ak_pslldq(@D@, 3);'),
    ('{ XMM d_ = @D@, r_ = {0}; for (int k = 0; k + 3 < 16; k++) r_.b[k] = d_.b[k + 3]; @D@ = r_; }',
     '@D@ = ak_psrldq(@D@, 3);'),
    ('{ XMM d_ = @D@, r_ = {0}; for (int k = 4; k < 16; k++) r_.b[k] = d_.b[k - 4]; @D@ = r_; }',
     '@D@ = ak_pslldq(@D@, 4);'),
    ('{ XMM d_ = @D@, r_ = {0}; for (int k = 0; k + 4 < 16; k++) r_.b[k] = d_.b[k + 4]; @D@ = r_; }',
     '@D@ = ak_psrldq(@D@, 4);'),
    ('{ XMM d_ = @D@, r_ = {0}; for (int k = 5; k < 16; k++) r_.b[k] = d_.b[k - 5]; @D@ = r_; }',
     '@D@ = ak_pslldq(@D@, 5);'),
    ('{ XMM d_ = @D@, r_ = {0}; for (int k = 0; k + 5 < 16; k++) r_.b[k] = d_.b[k + 5]; @D@ = r_; }',
     '@D@ = ak_psrldq(@D@, 5);'),
    ('{ XMM d_ = @D@, r_ = {0}; for (int k = 6; k < 16; k++) r_.b[k] = d_.b[k - 6]; @D@ = r_; }',
     '@D@ = ak_pslldq(@D@, 6);'),
    ('{ XMM d_ = @D@, r_ = {0}; for (int k = 0; k + 6 < 16; k++) r_.b[k] = d_.b[k + 6]; @D@ = r_; }',
     '@D@ = ak_psrldq(@D@, 6);'),
    ('{ XMM d_ = @D@, r_ = {0}; for (int k = 7; k < 16; k++) r_.b[k] = d_.b[k - 7]; @D@ = r_; }',
     '@D@ = ak_pslldq(@D@, 7);'),
    ('{ XMM d_ = @D@, r_ = {0}; for (int k = 0; k + 7 < 16; k++) r_.b[k] = d_.b[k + 7]; @D@ = r_; }',
     '@D@ = ak_psrldq(@D@, 7);'),
    ('{ XMM d_ = @D@, r_ = {0}; for (int k = 8; k < 16; k++) r_.b[k] = d_.b[k - 8]; @D@ = r_; }',
     '@D@ = ak_pslldq(@D@, 8);'),
    ('{ XMM d_ = @D@, r_ = {0}; for (int k = 0; k + 8 < 16; k++) r_.b[k] = d_.b[k + 8]; @D@ = r_; }',
     '@D@ = ak_psrldq(@D@, 8);'),
    ('{ XMM d_ = @D@, r_ = {0}; for (int k = 9; k < 16; k++) r_.b[k] = d_.b[k - 9]; @D@ = r_; }',
     '@D@ = ak_pslldq(@D@, 9);'),
    ('{ XMM d_ = @D@, r_ = {0}; for (int k = 0; k + 9 < 16; k++) r_.b[k] = d_.b[k + 9]; @D@ = r_; }',
     '@D@ = ak_psrldq(@D@, 9);'),
    ('{ XMM d_ = @D@, r_ = {0}; for (int k = 10; k < 16; k++) r_.b[k] = d_.b[k - 10]; @D@ = r_; }',
     '@D@ = ak_pslldq(@D@, 10);'),
    ('{ XMM d_ = @D@, r_ = {0}; for (int k = 0; k + 10 < 16; k++) r_.b[k] = d_.b[k + 10]; @D@ = r_; }',
     '@D@ = ak_psrldq(@D@, 10);'),
    ('{ XMM d_ = @D@, r_ = {0}; for (int k = 11; k < 16; k++) r_.b[k] = d_.b[k - 11]; @D@ = r_; }',
     '@D@ = ak_pslldq(@D@, 11);'),
    ('{ XMM d_ = @D@, r_ = {0}; for (int k = 0; k + 11 < 16; k++) r_.b[k] = d_.b[k + 11]; @D@ = r_; }',
     '@D@ = ak_psrldq(@D@, 11);'),
    ('{ XMM d_ = @D@, r_ = {0}; for (int k = 12; k < 16; k++) r_.b[k] = d_.b[k - 12]; @D@ = r_; }',
     '@D@ = ak_pslldq(@D@, 12);'),
    ('{ XMM d_ = @D@, r_ = {0}; for (int k = 0; k + 12 < 16; k++) r_.b[k] = d_.b[k + 12]; @D@ = r_; }',
     '@D@ = ak_psrldq(@D@, 12);'),
    ('{ XMM d_ = @D@, r_ = {0}; for (int k = 13; k < 16; k++) r_.b[k] = d_.b[k - 13]; @D@ = r_; }',
     '@D@ = ak_pslldq(@D@, 13);'),
    ('{ XMM d_ = @D@, r_ = {0}; for (int k = 0; k + 13 < 16; k++) r_.b[k] = d_.b[k + 13]; @D@ = r_; }',
     '@D@ = ak_psrldq(@D@, 13);'),
    ('{ XMM d_ = @D@, r_ = {0}; for (int k = 14; k < 16; k++) r_.b[k] = d_.b[k - 14]; @D@ = r_; }',
     '@D@ = ak_pslldq(@D@, 14);'),
    ('{ XMM d_ = @D@, r_ = {0}; for (int k = 0; k + 14 < 16; k++) r_.b[k] = d_.b[k + 14]; @D@ = r_; }',
     '@D@ = ak_psrldq(@D@, 14);'),
    ('{ XMM d_ = @D@, r_ = {0}; for (int k = 15; k < 16; k++) r_.b[k] = d_.b[k - 15]; @D@ = r_; }',
     '@D@ = ak_pslldq(@D@, 15);'),
    ('{ XMM d_ = @D@, r_ = {0}; for (int k = 0; k + 15 < 16; k++) r_.b[k] = d_.b[k + 15]; @D@ = r_; }',
     '@D@ = ak_psrldq(@D@, 15);'),
    ('{ XMM d_ = @D@, r_ = {0}; for (int k = 16; k < 16; k++) r_.b[k] = d_.b[k - 16]; @D@ = r_; }',
     '@D@ = ak_pslldq(@D@, 16);'),
    ('{ XMM d_ = @D@, r_ = {0}; for (int k = 0; k + 16 < 16; k++) r_.b[k] = d_.b[k + 16]; @D@ = r_; }',
     '@D@ = ak_psrldq(@D@, 16);'),
    ('{ XMM s_ = @S@, r_; for (int k = 0; k < 4; k++) r_.i[k] = cvt_i32(sse_round(c, s_.f[k])); @D@ = r_; }',
     '@D@ = ak_cvtps2dq(c, @S@);'),
]

DST = r'(?:C\.xmm\[\d+\]|c->xmm\[\d+\]|X_\d+)'
def compile_t(t):
    r = re.escape(t).replace('@S@', '@s@', 1)
    r = r.replace('@s@', r'(?P<src>[^\n]+?)')
    r = r.replace('@D@', '(?P<dst>%s)' % DST, 1).replace('@D@', '(?P=dst)')
    return re.compile(r)
RULES = []
for t, rep in TEMPLATES:
    key = max(re.split(r'@[SD]@', t), key=len)
    RULES.append((key, compile_t(t), rep))
# templates that start with the destination capture it first; same regex logic applies

DPPS = re.compile(r'\{ XMM s_ = (?P<src>[^\n]+?), d_ = (?P<dst>%s), r_ = \{0\}; float t = 0; for \(int k = 0; k < 4; k\+\+\)'
                  r' if \((?P<imm>\d+) >> \(4 \+ k\) & 1\) t \+= d_\.f\[k\] \* s_\.f\[k\];'
                  r' for \(int k = 0; k < 4; k\+\+\) if \((?P=imm) >> k & 1\) r_\.f\[k\] = t; (?P=dst) = r_; \}' % DST)
MOVMSK = re.compile(r'\{ uint32_t r = 0; for \(int k = 0; k < 16; k\+\+\) r \|= \(uint32_t\)\((?P<v>%s)\.b\[k\] >> 7\) << k; (?P<w>[^\n]*?) \}$' % DST, re.M)

def simd(src, st):
    for key, rx, rep in RULES:
        if key not in src: continue
        def f(m, rep=rep):
            st['simd'] += 1
            s = m.groupdict().get('src') or ''
            return rep.replace('@D@', m['dst']).replace('@S@', s)
        src = rx.sub(f, src)
    src, n = DPPS.subn(lambda m: '%s = ak_dpps(%s, %s, %su);' % (m['dst'], m['dst'], m['src'], m['imm']), src); st['dpps'] += n
    src, n = MOVMSK.subn(lambda m: '{ uint32_t r = ak_pmovmskb(%s); %s }' % (m['v'], m['w']), src); st['movmsk'] += n
    return src

WR = re.compile(r'\bwr(?:8|16|32|64|f|d|x)\(')
MEM = re.compile(r'\b(rd|wr)(8|16|32|64|f|d|x)\(')
BAD = re.compile(r'PUSHL|POPL|\bF_[0-9a-f]+\w*\(|\bI_\w+\(|call_ind|__atomic|__sync|return|switch|goto|^\s*L_\w+:', re.M)

def addresses(body, kind):
    """address expressions of every rd*/wr* call (balanced parentheses)"""
    for m in re.finditer(r'\b%s(?:8|16|32|64|f|d|x)\(' % kind, body):
        depth, i = 1, m.end()
        while depth and i < len(body):
            depth += {'(': 1, ')': -1}.get(body[i], 0)
            if depth == 0 or (depth == 1 and body[i] == ','): break
            i += 1
        yield body[m.end():i]

def loop_ok(body):
    if BAD.search(body) or not WR.search(body) or 'AK_LOOP' in body: return False
    stepped = set(re.findall(r'R_rsp|(R_\w+) = \((?:uint\d+_t\))?\(r\)', body)) - {''}
    loaded = set(re.findall(r'(R_\w+) = [^;\n]*\brd(?:8|16|32|64)\(', body))
    addr_regs = [set(re.findall(r'\bR_\w+', a)) for a in addresses(body, 'wr')]
    every = set().union(*addr_regs, *[set(re.findall(r'\bR_\w+', a)) for a in addresses(body, 'rd')])
    if every & loaded: return False                       # pointer chasing / reloaded base
    return all(regs & stepped for regs in addr_regs)      # each store is indexed by an induction register

def loops(src, st):
    pos = 0
    while True:
        m = re.compile(r'^(L_\w+):;?\n', re.M).search(src, pos)
        if not m: return src
        label = m[1]; pos = m.end()
        fn_end = src.find('\n}', m.end())
        back = re.compile(r'^[ \t]*if \([^\n;{}]*\) goto %s;\n' % label, re.M).search(src, m.end(), fn_end)
        if not back: continue
        fn_start = src.rfind('\nvoid ', 0, m.start())
        if len(re.findall(r'goto %s;' % label, src[fn_start:fn_end])) != 1: continue
        body = src[m.end():back.start()]
        if not loop_ok(body): continue
        new = MEM.sub(r'\1s\2(', body)
        chunk = '    AK_LOOP_FENCE();\n' + m[0] + new + back[0] + '    AK_LOOP_FENCE();\n'
        src = src[:m.start()] + chunk + src[back.end():]
        pos = m.start() + len(chunk); st['loop'] += 1

def avg_native(name, second):
    return '''void %s(CPU *c) {
    int32_t n = (int32_t)rds32(c->rsp + 0x28ull);
    uint64_t s = c->rcx + 1ull%s, d = c->rdx;
    if (n <= 0) { c->rax = (uint32_t)n; %s c->rsp += 8ull; return; }
    int64_t step = (int32_t)c->r9;
    uint64_t a = c->rcx%s - c->rdx, b = %s;
    AK_LOOP_FENCE();
    XMM x0 = {0}, x1 = {0};
    for (int32_t i = 0; i < n; i++, d += (uint64_t)step) {
        x1.q[0] = rds64(a + d); x0.q[0] = rds64(%s);
        x1.q[0] = ak_avg8(x1.q[0], x0.q[0]);
        wrs64(d, x1.q[0]);
    }
    AK_LOOP_FENCE();
    c->xmm[0] = x0; c->xmm[1] = x1; c->rax = 0; c->rcx = a; c->rdx = d; %s c->rsp += 8ull;
}''' % ((name, '', 'c->r8 = c->rcx + 1ull;', '', 's - c->rdx', 'b + d', 'c->r8 = b; c->r9 = (uint64_t)step;') if second else
        (name, '', 'c->rcx += 1ull;', ' + 1ull', '0', 'd', 'c->r8 = (uint64_t)step;'))
NATIVES = {'F_1411989b0': avg_native('F_1411989b0', True), 'F_141199210': avg_native('F_141199210', False)}

def natives(src, st):
    for name, code in NATIVES.items():
        m = re.search(r'^void %s\(CPU \*c\) \{\n' % name, src, re.M)
        if not m: continue
        e = src.find('\n}', m.start()) + 2
        if 'ak_avg8' in src[m.start():e]: continue
        src = src[:m.start()] + code + src[e:]; st['native'] += 1
    return src

def process(src, st, do_loops):
    new = simd(natives(src, st), st)
    if do_loops: new = loops(new, st)
    if new != src and '#include "ak_post.h"' not in new:
        new = new.replace('#include "cpu.h"\n', '#include "cpu.h"\n#include "ak_post.h"\n', 1)
    return new

def main():
    root = sys.argv[1]; write = '--write' in sys.argv
    st = collections.Counter(); left = []; header = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'ak_post.h')
    for d, _, files in os.walk(root):
        code = [f for f in sorted(files) if re.match(r'code_\d+\.c$', f)]
        for f in code:
            p = os.path.join(d, f); s = open(p).read(); t = process(s, st, '--no-loops' not in sys.argv)
            st['files'] += 1
            left += ['%s: %s\n' % (p, l.strip()[:200]) for l in t.split('\n') if re.search(r'for \(int \w+ = 0', l)]
            if write and t != s:
                if not os.path.exists(p + '.prepost'): shutil.copy(p, p + '.prepost')
                open(p, 'w').write(t)
        if code and write: shutil.copy(header, os.path.join(d, 'ak_post.h'))
    if not st['files']: sys.exit('no code_*.c files under ' + root)
    for k, v in sorted(st.items()): print('%8d  %s' % (v, k))
    open('ak_post_leftover.txt', 'w').writelines(left)
    print(len(left), 'SIMD loops not rewritten -> ak_post_leftover.txt;', 'WRITTEN' if write else 'dry run')

if __name__ == '__main__': main()
