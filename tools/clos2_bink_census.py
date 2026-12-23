#!/usr/bin/env python3
"""clos2-nx (2026-12-24): the game's Bink movies by folder and shape, read from their headers and frame tables.

  python tools/clos2_bink_census.py [../game/Video ../dlc]"""
import collections
import os
import struct
import sys

roots = sys.argv[1:] or ['../game/Video', '../dlc']
groups = collections.defaultdict(lambda: [0, 0, 0, 0.0])
for root in roots:
    for base, _, names in os.walk(root):
        for n in names:
            if not n.lower().endswith('.bik'):
                continue
            p = os.path.join(base, n)
            with open(p, 'rb') as f:
                h = f.read(44)
                sig, size, frames, largest, _, w, hgt, num, den, flags, tracks = struct.unpack('<4s10I', h)
                f.seek(44 + 4 * tracks)
                audio = [struct.unpack('<HH', f.read(4)) for _ in range(tracks)]
                f.seek(44 + 12 * tracks)
                table = [x & ~1 for x in struct.unpack('<%dI' % (frames + 1), f.read(4 * frames + 4))]
                sound = 0
                if tracks:
                    for at in table[:-1]:
                        f.seek(at)
                        for _ in range(tracks):
                            k, = struct.unpack('<I', f.read(4))
                            sound += k
                            f.seek(k, 1)
            rel = os.path.relpath(p, root).replace('\\', '/').split('/')
            top = 'dlc' if 'dlc' in root else (rel[0] if len(rel) > 1 else n)
            key = (top, sig.decode(), '%dx%d' % (w, hgt), '%.2f' % (num / den), hex(flags), tuple(audio))
            g = groups[key]
            g[0] += 1; g[1] += os.path.getsize(p); g[2] += sound; g[3] += frames * den / num
total = [0, 0, 0, 0.0]
for k, g in sorted(groups.items(), key=lambda x: -x[1][1]):
    print('%-24s %s %9s %6s fps flags %-10s %-28s %4d files %7.1f MB (sound %5.1f) %7.0f s %6.2f Mbit/s' % (
        *k[:5], k[5], g[0], g[1] / 1e6, g[2] / 1e6, g[3], g[1] * 8e-6 / max(g[3], .01)))
    total = [a + b for a, b in zip(total, g)]
print('all: %d files, %.1f MB, sound %.1f MB, %.0f s' % (total[0], total[1] / 1e6, total[2] / 1e6, total[3]))
