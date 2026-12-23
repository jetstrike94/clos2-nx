#!/usr/bin/env python3
"""clos2-nx (2026-12-22): what the disc's space is, and every Bink movie's size, frame rate, length and sound tracks.
Reads headers only.   python -I tools/clos2_media_census.py <game folder> <out.txt>"""
import collections
import os
import struct
import sys

game, out = sys.argv[1], sys.argv[2]
ext = collections.defaultdict(lambda: [0, 0])
movies = []
for root, _, files in os.walk(game):
    for name in files:
        path = os.path.join(root, name)
        size = os.path.getsize(path)
        e = os.path.splitext(name)[1].lower() or '(none)'
        ext[e][0] += 1
        ext[e][1] += size
        with open(path, 'rb') as f:
            head = f.read(256)
        if head[:3] in (b'BIK', b'KB2'):
            _, frames, largest, _, w, h, num, den, flags, tracks = struct.unpack_from('<10I', head, 4)
            pos = 44 + 4 * tracks
            sound = []
            for t in range(min(tracks, 16)):
                rate, tflags = struct.unpack_from('<HH', head, pos + 4 * t)
                sound.append(f'{rate}{"s" if tflags & 0x2000 else "m"}{"dct" if tflags & 0x1000 else "rdft"}')
            fps = num / den if den else 0
            movies.append((os.path.relpath(path, game), size, head[:4].decode('latin1'), w, h, fps, frames, sound, flags))
with open(out, 'w', encoding='utf-8') as o:
    total = sum(v[1] for v in ext.values())
    o.write(f'{total / 1048576:.0f} MB in {sum(v[0] for v in ext.values())} files\n')
    for e, (n, s) in sorted(ext.items(), key=lambda kv: -kv[1][1]):
        o.write(f'{e:10} {n:6} files {s / 1048576:9.1f} MB\n')
    secs = sum(m[6] / m[5] for m in movies if m[5])
    msize = sum(m[1] for m in movies)
    o.write(f'\n{len(movies)} Bink movies, {msize / 1048576:.0f} MB, {secs / 60:.1f} minutes, '
            f'{msize * 8 / secs / 1e6:.2f} Mbit/s on average\n')
    for m in sorted(movies, key=lambda m: -m[1]):
        o.write(f'{m[1] / 1048576:8.1f} MB {m[2]} {m[3]}x{m[4]} {m[5]:.2f} fps {m[6] / m[5]:7.1f} s '
                f'{m[1] * 8 / (m[6] / m[5]) / 1e6:5.2f} Mbit/s tracks {",".join(m[7]) or "none"} {m[0]}\n')
print(open(out, encoding='utf-8').read()[:4200])
