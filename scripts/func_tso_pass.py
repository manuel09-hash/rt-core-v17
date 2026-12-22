import glob, re, sys

SYNC_PAT = re.compile(
    r'__atomic_|cmpxchg|xchg|mfence|sfence|lfence|_mm_pause|sched_yield|'
    r'WaitForSingleObject|WaitForMultipleObjects|SetEvent|ResetEvent|'
    r'ReleaseSemaphore|CriticalSection|SRWLock|ConditionVariable|Interlocked|'
    r'CreateThread|_beginthreadex|SwitchToThread|Sleep\('
)
# Convert rd/wr unless address is a literal static global (0x14...)
MEM_PAT = re.compile(r'\b(rd|wr)(8|16|32|64)\((?!\(?uint64_t\)?\s*\(?\s*0x14|0x14)')

src_dir = sys.argv <inline-citation-chip>1</inline-citation-chip> if len(sys.argv) > 1 else "ak_src"
sep = chr(10) + "void F_"
total = pure = converted = 0

for p in sorted(glob.glob(f"{src_dir}/code_*.c")):
    txt = open(p, errors="ignore").read()
    parts = txt.split(sep)
    out = [parts[0]]
    for fn in parts[1:]:
        total += 1
        if fn.startswith("14000b870(") or SYNC_PAT.search(fn):
            out.append(fn)
        else:
            pure += 1
            new_fn, n = MEM_PAT.subn(r'\1\2_nt(', fn)
            converted += n
            out.append(new_fn)
    open(p, "w").write(sep.join(out))

print(f"=== FUNC-TSO PASS: {pure}/{total} pure functions ({100*pure/total:.1f}%), {converted} mem ops converted to 1-cycle non-TSO ===")
