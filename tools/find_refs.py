#!/usr/bin/env python3
"""clos2-nx (2026-12-24): where an image's code builds a data address (lis + addi / ori / load / store) or branches to
one, and the data words that hold it.
    python tools/find_refs.py ADDR [ADDR ...] [--image out/renut_image.bin] [--near N]   (--near: within N bytes above)
"""
import argparse, bisect, os, struct
import numpy as np
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
BASE = 0x82000000


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('addr', nargs='+')
    ap.add_argument('--image', default=os.path.join(ROOT, 'out', 'renut_image.bin'))
    ap.add_argument('--near', type=lambda s: int(s, 0), default=0)
    a = ap.parse_args()
    img = open(a.image, 'rb').read()
    pe = struct.unpack_from('<I', img, 0x3C)[0]
    nsec, opt = struct.unpack_from('<H', img, pe + 6)[0], struct.unpack_from('<H', img, pe + 20)[0]
    fn, code = [], []
    for i in range(nsec):
        o = pe + 24 + opt + 40 * i
        vs, va = struct.unpack_from('<II', img, o + 8)
        if img[o:o + 6] == b'.pdata':
            fn = sorted(x for x in struct.unpack_from('>%dI' % (vs // 8 * 2), img, va)[::2] if x)
        if struct.unpack_from('<I', img, o + 36)[0] & 0x20000000:
            code.append((va, vs))
    want = [int(x, 16) for x in a.addr]
    own = lambda va: '%08X' % fn[max(0, bisect.bisect_right(fn, va) - 1)]
    words = np.frombuffer(img[:len(img) & ~3], '>u4')
    for t in want:
        for k in np.nonzero(words == t)[0]:
            va = BASE + 4 * int(k)
            print('%08X word at %08X' % (t, va))
    for sva, vs in code:
        w = words[sva // 4:(sva + vs) // 4].astype(np.int64)
        op = w >> 26
        va = BASE + sva + 4 * np.arange(len(w), dtype=np.int64)
        br = np.nonzero((op == 18) & ((w & 2) == 0))[0]
        d = ((w[br] & 0x3FFFFFC) ^ 0x2000000) - 0x2000000
        tg = va[br] + d
        for t in want:
            for k in br[tg == t]:
                print('%08X branch at %08X in %s' % (t, va[k], own(int(va[k]))))
        for t in want:
            for lis in np.nonzero((op == 15) & (((w >> 16) & 31) == 0))[0]:
                h = (int(w[lis]) & 0xFFFF) << 16
                if abs(h - t) > 0x10000:
                    continue
                r = (int(w[lis]) >> 21) & 31
                for k in range(lis + 1, min(lis + 40, len(w))):
                    x = int(w[k]); o, ra, rd, im = x >> 26, (x >> 16) & 31, (x >> 21) & 31, x & 0xFFFF
                    s = im - 0x10000 if im & 0x8000 else im
                    v = None
                    if o == 24 and rd == r: v = h | im
                    elif (o == 14 or 32 <= o <= 55) and ra == r: v = h + s
                    elif o in (58, 62) and ra == r: v = h + (s & ~3)
                    if v is not None and t <= v <= t + a.near:
                        print('%08X built at %08X op %d%s in %s' % (v, va[k], o, ' (store)' if 36 <= o <= 39 or o in (44, 45, 47, 52, 53, 54, 55, 62) else '', own(int(va[k]))))
                    if o in (14, 15, 32, 34, 40, 42, 58) and rd == r:
                        break


if __name__ == '__main__':
    main()
