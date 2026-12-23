#!/usr/bin/env python3
"""clos2-nx (2026-12-24): places functions of one game in another game linked with the same XDK, by their exact code.

Both games' library functions are the same object code, so only what the linker fills in differs: branch displacements,
and the immediates that build a data address (a lis of an image address and the addi / ori / load / store on that
register). Those are masked, everything else (registers, field offsets, constants) must be equal.

    python tools/xdk_twin_match.py <image A> <image B> <map A> [--base 0x82000000] [--out FILE]

<map A> has `<name> <address in A or -> <evidence>` lines (tools/renut_hook_map_*.txt). Prints one line a function:
name, address in A, the matches in B, the number of instructions compared, and how the length was found.
"""
import argparse
import struct
import sys

import numpy as np


def pdata(img):
    pe = struct.unpack_from('<I', img, 0x3C)[0]
    nsec = struct.unpack_from('<H', img, pe + 6)[0]
    opt = struct.unpack_from('<H', img, pe + 20)[0]
    out = {}
    text = []
    for i in range(nsec):
        o = pe + 24 + opt + 40 * i
        name = img[o:o + 8].rstrip(b'\0').decode('latin1')
        vs, va = struct.unpack_from('<II', img, o + 8)
        flags = struct.unpack_from('<I', img, o + 36)[0]
        if flags & 0x20000000:
            text.append((va, va + vs))
        if name == '.pdata':
            for k in range(0, vs - 7, 8):
                a, w = struct.unpack_from('>II', img, va + k)
                if a:
                    out[a] = (w >> 8) & 0x3FFFFF
    return out, text


def leaf_length(words, i, limit=600):
    """to the first blr / unconditional b that no earlier forward branch passes"""
    far = i
    for k in range(i, min(i + limit, len(words))):
        w = int(words[k])
        op = w >> 26
        if op == 16:
            d = w & 0xFFFC
            d = d - 0x10000 if d & 0x8000 else d
            far = max(far, k + d // 4)
        if (w == 0x4E800020 or (op == 18 and not w & 1)) and k >= far:
            return k + 1 - i
    return limit


def masked(words):
    """(value, mask) of each instruction with the linker's fields left out"""
    val, msk = [], []
    addr = set()
    for w in map(int, words):
        op, rd, ra = w >> 26, (w >> 21) & 31, (w >> 16) & 31
        m = 0xFFFFFFFF
        if op == 18:
            m = 0xFC000003
        elif op == 15 and ra == 0 and 0x8200 <= (w & 0xFFFF) <= 0x8400:
            m = 0xFFFF0000
            addr.add(rd)
        elif op in (14, 24) or 32 <= op <= 55 or op in (58, 62):
            base = ra if op != 24 else rd
            if base in addr:
                m = 0xFFFF0000 if op not in (58, 62) else 0xFFFF0003
        if op in (14, 15, 32, 34, 40, 42, 33) and rd in addr and not (op == 15 and m == 0xFFFF0000) \
                and not (op == 14 and ra in addr):
            addr.discard(rd)
        val.append(w & m)
        msk.append(m)
    return val, msk


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('a')
    ap.add_argument('b')
    ap.add_argument('map')
    ap.add_argument('--base', type=lambda s: int(s, 0), default=0x82000000)
    ap.add_argument('--out')
    x = ap.parse_args()
    ia, ib = open(x.a, 'rb').read(), open(x.b, 'rb').read()
    wa = np.frombuffer(ia[:len(ia) & ~3], '>u4').astype(np.uint32)
    wb = np.frombuffer(ib[:len(ib) & ~3], '>u4').astype(np.uint32)
    pa, _ = pdata(ia)
    pb, tb = pdata(ib)
    inside = np.zeros(len(wb), bool)
    for lo, hi in tb:
        inside[lo // 4:hi // 4] = True
    lines = []
    for line in open(x.map, encoding='utf-8'):
        if not line.strip() or line.startswith('#'):
            continue
        name, at, _ = (line.split(None, 2) + [''])[:3]
        if at == '-':
            lines.append('%s - - 0 absent-in-A' % name)
            continue
        at = int(at, 16)
        i = (at - x.base) // 4
        n, how = (pa[at], 'pdata') if at in pa else (leaf_length(wa, i), 'leaf')
        val, msk = masked(wa[i:i + n])
        # most selective instruction first: the one with the fewest equals in B
        order = sorted(range(n), key=lambda k: -bin(msk[k]).count('1'))[:12]
        hits = None
        for k in order + list(range(n)):
            if hits is None:
                hits = np.nonzero(((wb & np.uint32(msk[k])) == np.uint32(val[k])) & inside)[0] - k
                hits = hits[(hits >= 0) & (hits + n <= len(wb))]
            else:
                hits = hits[(wb[hits + k] & np.uint32(msk[k])) == np.uint32(val[k])]
            if not len(hits):
                break
        lines.append('%s %08X %s %d %s' % (name, at, ','.join('%08X' % (x.base + 4 * h) for h in hits[:9]) or 'none', n, how))
    text = '\n'.join(lines) + '\n'
    if x.out:
        open(x.out, 'w').write(text)
    one = sum(1 for q in lines if q.split()[2] not in ('none', '-') and ',' not in q.split()[2])
    print(text)
    print('%d lines, %d with one match' % (len(lines), one))


if __name__ == '__main__':
    main()
