import os, sys, glob, collections
_sdir = os.path.dirname(os.path.abspath(__file__))
if _sdir not in sys.path: sys.path.insert(0, _sdir)
import ak_post_neon_and_loops as _akpost
import ak_x86scan as _akscan
root = next(iter(sys.argv[1:]), '.')
tot_p = collections.Counter(); tot_s = collections.Counter(); n_mod = 0
for cf in sorted(glob.glob(os.path.join(root, '**', 'code_*.c'), recursive=True)):
    s = open(cf).read()
    t = _akpost.process(s, tot_p, True)
    rep = []
    t2 = _akscan.process(t, tot_s, rep, cf, False)
    if t2 != s:
        open(cf, 'w').write(t2)
        n_mod += 1
print(f'PhysX Wave 5 NEON+Leaf updated {n_mod} files! NEON={dict(tot_p)} | Leaf={tot_s["leaf-localized"]}')
