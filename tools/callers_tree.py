#!/usr/bin/env python3
"""clos2-nx (2026-12-24): who calls a function, up the call graph (branches and data words that hold its address), from
the image alone.   python tools/callers_tree.py ADDR [ADDR ...] [--depth 6] [--width 6] [--image out/renut_image.bin]"""
import argparse, bisect, collections, os, struct
import numpy as np
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
ap = argparse.ArgumentParser()
ap.add_argument('addr', nargs='+'); ap.add_argument('--depth', type=int, default=6); ap.add_argument('--width', type=int, default=6)
ap.add_argument('--image', default=os.path.join(ROOT, 'out', 'renut_image.bin'))
a = ap.parse_args()
img = open(a.image, 'rb').read()
B = 0x82000000
pe = struct.unpack_from('<I', img, 0x3C)[0]
nsec, opt = struct.unpack_from('<H', img, pe + 6)[0], struct.unpack_from('<H', img, pe + 20)[0]
fn, code = [], []
for i in range(nsec):
    o = pe + 24 + opt + 40 * i
    vs, va = struct.unpack_from('<II', img, o + 8)
    if img[o:o + 6] == b'.pdata': fn = sorted(x for x in struct.unpack_from('>%dI' % (vs // 8 * 2), img, va)[::2] if x)
    if struct.unpack_from('<I', img, o + 36)[0] & 0x20000000: code.append((va, vs))
W = np.frombuffer(img[:len(img) & ~3], '>u4').astype(np.int64)
callers = collections.defaultdict(set)
for va, vs in code:
    w = W[va // 4:(va + vs) // 4]
    br = np.nonzero(((w >> 26) == 18) & ((w & 2) == 0))[0]
    d = ((w[br] & 0x3FFFFFC) ^ 0x2000000) - 0x2000000
    for k, t in zip(br, B + va + 4 * br + d): callers[int(t)].add(B + va + 4 * int(k))
words = collections.defaultdict(list)
for k in np.nonzero((W >= B + 0x1B0000) & (W < B + 0xCA0000))[0]: words[int(W[k])].append(B + 4 * int(k))
text = code[0]
def own(x): return fn[max(0, bisect.bisect_right(fn, x) - 1)]
seen = set()
def show(t, d):
    if t in seen: print('  ' * d + '%08X (above)' % t); return
    seen.add(t)
    c = collections.Counter(own(x) for x in callers[t]); wd = [x for x in words[t] if not any(va <= x - B < va + vs for va, vs in code)]
    print('  ' * d + '%08X  %d callers%s' % (t, len(c), '  words at ' + ' '.join('%08X' % x for x in wd[:4]) if wd else ''))
    if d < a.depth:
        for f, _ in list(c.items())[:a.width]: show(f, d + 1)
        if len(c) > a.width: print('  ' * (d + 1) + '... %d more' % (len(c) - a.width))
for x in a.addr: show(int(x, 16), 0)
