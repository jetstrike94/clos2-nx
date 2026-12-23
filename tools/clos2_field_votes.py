#!/usr/bin/env python3
"""clos2-nx (2026-12-22): this game's Direct3D device offsets, voted by aligned instructions.

Pairs this game's hooked Direct3D functions with another port's (shadow-nx or dmc4-nx: the same hook names), follows
matching calls to pair the helpers they share, aligns each pair by instruction form, and counts for every load, store or
addi displacement >= 0x2A00 the displacement at the same place in this game. Read-only on the other port.

  python -I tools/clos2_field_votes.py REFERENCE_PORT REFERENCE_MAP OUT.tsv
"""
import collections, difflib, os, re, struct, sys
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
B = 0x82000000
HOOK = re.compile(r'^\s*BANJO_RENUT_(HOOK\w*)\(sub_([0-9A-F]{8})')


def hooks(root):
    d = os.path.join(root, 'app', 'src', 'renut_engine', 'gpu', 'd3d', 'hooks')
    out = {}
    for f in sorted(os.listdir(d)):
        for l in open(os.path.join(d, f), encoding='utf8', errors='replace'):
            m = HOOK.match(l)
            k = re.search(r'Katamari sub_([0-9A-F]{8})', l) or re.search(r'Katamari (sub_\w+)', l)
            if m and k:
                out[k.group(1)] = int(m.group(2), 16)
    return out


def refmap(path):
    out = {}
    for l in open(path, encoding='utf8'):
        p = l.split()
        if len(p) > 1 and not l.startswith('#') and re.fullmatch(r'[0-9A-Fa-f]{8}', p[1]):
            out[p[0]] = int(p[1], 16)
    return out


class Img:
    def __init__(self, path):
        self.b = open(path, 'rb').read()

    def w(self, a):
        o = a - B
        return struct.unpack_from('>I', self.b, o)[0] if 0 <= o + 4 <= len(self.b) else 0

    def fn(self, a, lim=900):
        out, far = [], a
        while len(out) < lim:
            w = self.w(a)
            op = w >> 26
            if w == 0 or (op == 0):
                break
            out.append((a, w))
            if op == 16:
                d = w & 0xFFFC
                d -= 0x10000 if d & 0x8000 else 0
                far = max(far, a + d)
            if op == 18 and not w & 1:
                d = w & 0x3FFFFFC
                d -= 0x4000000 if d & 0x2000000 else 0
                if 0 < d < 0x1000:
                    far = max(far, a + d)
                elif a >= far:
                    break
            if w == 0x4E800020 and a >= far:
                break
            a += 4
        return out


def key(w):
    op = w >> 26
    if op in (31, 19, 63, 59):
        return (op, (w >> 1) & 0x3FF)
    if op in (30, 58, 62):
        return (op, w & 3)
    return (op, w & 1 if op == 18 else 0)


def disp(w):
    op = w >> 26
    if op in (14,) or 32 <= op <= 55 or op in (58, 62):
        d = w & (0xFFFC if op in (58, 62) else 0xFFFF)
        return d if 0x2800 <= d < 0x8000 and (w >> 16) & 31 not in (1,) else None
    return None


def call(a, w):
    if w >> 26 != 18 or not w & 1:
        return None
    d = w & 0x3FFFFFC
    return a + d - (0x4000000 if d & 0x2000000 else 0)


def main():
    ref, rmap, out = sys.argv[1:4]
    me, it = Img(os.path.join(HERE, 'out', 'renut_image.bin')), Img(os.path.join(ref, 'out', 'renut_image.bin'))
    a, b = refmap(os.path.join(HERE, 'tools', 'renut_hook_map_clos2.txt')), refmap(rmap)
    ha, hb = hooks(HERE), hooks(ref)
    pairs = [(b[n], a[n], n) for n in a if n in b] + [(hb[n], ha[n], n) for n in ha if n in hb]
    seen, votes, where, q = set(), collections.defaultdict(collections.Counter), {}, collections.deque(pairs)
    while q:
        ra, ma, n = q.popleft()
        if (ra, ma) in seen:
            continue
        seen.add((ra, ma))
        x, y = it.fn(ra), me.fn(ma)
        if not x or not y or not (0.5 < len(x) / len(y) < 2):
            continue
        s = difflib.SequenceMatcher(None, [key(w) for _, w in x], [key(w) for _, w in y], autojunk=False)
        if s.ratio() < 0.6:
            continue
        for i, j, k in s.get_matching_blocks():
            if k < 3:
                continue
            for t in range(k):
                (p, u), (r, v) = x[i + t], y[j + t]
                du, dv = disp(u), disp(v)
                if du and dv:
                    votes[du][dv] += 1
                    where.setdefault((du, dv), '%08X/%08X' % (p, r))
                cu, cv = call(p, u), call(r, v)
                if cu and cv and k >= 6 and (cu, cv) not in seen and 0x82617000 <= cv < 0x8263C898:
                    q.append((cu, cv, '%s>' % n))
    with open(out, 'w') as f:
        for d in sorted(votes):
            c = votes[d].most_common(3)
            f.write('%d\t0x%X\t%s\n' % (d, d, '\t'.join('%d 0x%X (%+d) x%d %s' % (v, v, v - d, m, where[(d, v)]) for v, m in c)))
    print('%d pairs, %d displacements -> %s' % (len(seen), len(votes), out))


main()
