#!/usr/bin/env python3
"""profile_win.py <nsmbw_profile.txt> [out/symbols/nsmbw.exe] [--scene N] [--top N]

The Windows sampling profiler's output (settings.ini profiler = 1, rt_plat_win.c) by function:
each sample's innermost frame inside nsmbw.exe (time in Windows / driver DLLs is counted at the
function that called them, marked "in DLLs"), its caller, and the scene it was taken in (3 world
map, 5 stage, ...). Names come from the exe's nsmbw.pdb (build.py keeps both in out/symbols/),
read with llvm-symbolizer (needs nsmbw.pdb next to the exe, under that name).
The exe must be the very build that was profiled.
"""
import argparse, collections, os, subprocess, sys

IMAGE_BASE = 0x140000000            # build.py links at a fixed address (--image-base, no ASLR)
SCENES = {3: 'world map', 5: 'stage', 6: 'game setup', 7: 'course in', 10: 'game over / continue'}


def symbolize(exe, offsets):
    """offset -> function name (llvm-symbolizer, one batch)"""
    offs = sorted(set(o for o in offsets if o))
    names = {0: '(outside nsmbw.exe)'}
    if not offs: return names
    inp = '\n'.join(hex(IMAGE_BASE + o) for o in offs) + '\n'
    r = subprocess.run(['llvm-symbolizer', '--obj=' + exe, '--functions=linkage', '--no-inlines'],
                       input=inp, capture_output=True, text=True)
    blocks = [b for b in r.stdout.split('\n\n') if b.strip()]
    for o, b in zip(offs, blocks):
        n = b.split('\n')[0].strip()
        names[o] = n if n and n != '??' else '?+%X' % o
    return names


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('profile'); ap.add_argument('exe', nargs='?', default=os.path.join(os.path.dirname(__file__), '..', 'out', 'symbols', 'nsmbw.exe'))
    ap.add_argument('--scene', type=int); ap.add_argument('--top', type=int, default=40)
    a = ap.parse_args()
    rows = []
    for l in open(a.profile):
        if l.startswith('#'): print(l.strip()); continue
        p = l.split()
        if len(p) < 4: continue
        n, leaf, caller, ext = int(p[0]), int(p[1], 16), int(p[2], 16), int(p[3])
        rows.append((n, leaf, caller, ext & 1, ext >> 8))
    names = symbolize(a.exe, [r[1] for r in rows] + [r[2] for r in rows])
    by_scene = collections.Counter()
    for n, _, _, _, sc in rows: by_scene[sc] += n
    total = sum(by_scene.values())
    print('scenes: ' + ', '.join('%d %s %.0f%%' % (s, SCENES.get(s, ''), 100 * c / total) for s, c in by_scene.most_common()))
    sel = [r for r in rows if a.scene is None or r[4] == a.scene]
    tot = sum(r[0] for r in sel) or 1
    fn, fn_dll, callers = collections.Counter(), collections.Counter(), collections.defaultdict(collections.Counter)
    for n, leaf, caller, dll, _ in sel:
        f = names.get(leaf, '?'); fn[f] += n
        if dll: fn_dll[f] += n
        callers[f][names.get(caller, '?')] += n
    print('\n%d samples%s' % (tot, '' if a.scene is None else ' in scene %d' % a.scene))
    print('  self   (in DLLs)  function   <- top callers')
    for f, n in fn.most_common(a.top):
        cs = ', '.join('%s %.0f%%' % (c, 100 * k / n) for c, k in callers[f].most_common(3))
        d = ' (%4.1f%%)' % (100 * fn_dll[f] / tot) if fn_dll[f] else '         '
        print('%6.2f%% %s  %s   <- %s' % (100 * n / tot, d, f, cs))
    print('\nin Windows / driver DLLs: %.1f%%' % (100 * sum(fn_dll.values()) / tot))


if __name__ == '__main__':
    main()
