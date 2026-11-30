"""prof.py <binary> <nsmbw_profile.txt> [N]: the Linux sampler's profile (NSMBW_PROFILE=1) by function,
with samples in shared libraries (libc / libm) named from the "#map" lines (CHANGELOG 193)."""
import sys, subprocess, bisect, collections
binary, prof = sys.argv[1], sys.argv[2]
syms = []
for l in subprocess.run(['nm', '-n', binary], capture_output=True, text=True).stdout.splitlines():
    p = l.split()
    if len(p) == 3 and p[1] in 'tTwW': syms.append((int(p[0], 16), p[2]))
addrs = [a for a, _ in syms]
c = collections.Counter(); tot = 0
for l in open(prof):
    if l.startswith('#'): continue
    n, a = l.split()[:2]; n = int(n); a = int(a, 16); tot += n
    i = bisect.bisect_right(addrs, a) - 1
    c[syms[i][1] if i >= 0 else '?'] += n
N = int(sys.argv[3]) if len(sys.argv) > 3 else 40
for k, n in c.most_common(N): print(f'{100*n/tot:6.2f}%  {k}')
print(tot, 'samples')
# shared libraries: name samples from the "#map" lines
maps = []
for l in open(prof):
    if l.startswith('#map '):
        p = l[5:].split(); lo, hi = [int(x, 16) for x in p[0].split('-')]; off = int(p[2], 16)
        if len(p) >= 6: maps.append((lo, hi, off, p[5]))
if maps:
    libc = collections.Counter(); cache = {}
    def lsyms(path):
        if path not in cache:
            out = subprocess.run(['nm', '-D', '-n', '--defined-only', path], capture_output=True, text=True).stdout.splitlines()
            ss = [(int(q[0], 16), q[2]) for q in (x.split() for x in out) if len(q) == 3 and q[1] in 'tTiWw']
            cache[path] = ([a for a, _ in ss], ss)
        return cache[path]
    for l in open(prof):
        if l.startswith('#'): continue
        n, a = l.split()[:2]; n = int(n); a = int(a, 16)
        for lo, hi, off, path in maps:
            if lo <= a < hi and not path.endswith(binary.split('/')[-1]):
                ad, ss = lsyms(path); fo = a - lo + off
                i = bisect.bisect_right(ad, fo) - 1
                libc[path.split('/')[-1] + ':' + (ss[i][1] if i >= 0 else '?')] += n
    print('--- shared libraries')
    for k, n in libc.most_common(15): print(f'{100*n/tot:6.2f}%  {k}')
