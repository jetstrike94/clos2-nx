#!/usr/bin/env python3
"""clos2-nx (2026-12-24): data addresses of one game in another game linked with the same XDK: for every function
tools/xdk_twin_match.py placed (one match), the addresses built by lis + addi / ori / load / store at the same
instruction offset in both, and the branch targets (`bl`) likewise. Prints each pair with how many places agree;
a data address with two different partners is reported as a conflict.

    python tools/xdk_data_twin.py <image A> <image B> <twin file> [--calls] [--want ADDR,ADDR...]
"""
import argparse
import collections
import struct


def built(words):
    """offset -> address built or used at that instruction (lis tracked per register)"""
    hi, out = {}, {}
    for k, w in enumerate(words):
        op, rd, ra, imm = w >> 26, (w >> 21) & 31, (w >> 16) & 31, w & 0xFFFF
        s = imm - 0x10000 if imm & 0x8000 else imm
        if op == 15 and ra == 0:
            hi[rd] = (imm << 16) & 0xFFFFFFFF
            continue
        if op == 24 and rd in hi:  # ori ra,rs,imm
            out[k] = hi[rd] | imm
        elif op == 14 and ra in hi:
            out[k] = (hi[ra] + s) & 0xFFFFFFFF
        elif (32 <= op <= 55) and ra in hi:
            out[k] = (hi[ra] + s) & 0xFFFFFFFF
        elif op in (58, 62) and ra in hi:
            out[k] = (hi[ra] + (s & ~3)) & 0xFFFFFFFF
        if op in (14, 32, 33, 34, 35, 40, 41, 42, 43, 58) and rd in hi:
            del hi[rd]
        elif op == 18 and w & 1:
            for r in list(hi):
                if r < 14:
                    del hi[r]
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('a')
    ap.add_argument('b')
    ap.add_argument('twin')
    ap.add_argument('--base', type=lambda s: int(s, 0), default=0x82000000)
    ap.add_argument('--calls', action='store_true')
    ap.add_argument('--want', default='')
    x = ap.parse_args()
    ia, ib = open(x.a, 'rb').read(), open(x.b, 'rb').read()
    pairs = collections.defaultdict(collections.Counter)
    calls = collections.defaultdict(collections.Counter)
    where = {}
    for line in open(x.twin):
        f = line.split()
        if len(f) < 4 or f[1] == '-' or f[2] in ('none', '-') or ',' in f[2]:
            continue
        a, b, n = int(f[1], 16), int(f[2], 16), int(f[3])
        wa = struct.unpack_from('>%dI' % n, ia, a - x.base)
        wb = struct.unpack_from('>%dI' % n, ib, b - x.base)
        ba, bb = built(wa), built(wb)
        for k in ba:
            if k in bb and x.base <= ba[k] < x.base + len(ia):
                pairs[ba[k]][bb[k]] += 1
                where.setdefault(ba[k], '%s+0x%X' % (f[0], 4 * k))
        for k in range(n):
            if wa[k] >> 26 == 18 and wb[k] >> 26 == 18:
                d = lambda w: ((w & 0x3FFFFFC) ^ 0x2000000) - 0x2000000
                calls[a + 4 * k + d(wa[k])][b + 4 * k + d(wb[k])] += 1
                where.setdefault(a + 4 * k + d(wa[k]), '%s+0x%X' % (f[0], 4 * k))
    want = [int(q, 16) for q in x.want.split(',') if q]
    for name, tab in (('data', pairs), ('call', calls)):
        if name == 'call' and not x.calls and not want:
            continue
        for a in sorted(tab):
            if want and a not in want:
                continue
            c = tab[a].most_common()
            print('%s %08X -> %s  first %s%s' % (name, a, ', '.join('%08X (%d)' % q for q in c), where[a],
                                                 '  CONFLICT' if len(c) > 1 else ''))
    for a in want:
        if a not in pairs and a not in calls:
            print('none %08X' % a)


if __name__ == '__main__':
    main()
