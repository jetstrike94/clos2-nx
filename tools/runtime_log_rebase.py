#!/usr/bin/env python3
"""clos2-nx (2026-12-24): the run-time shader variants named by older logs, for a new translation of the shaders.

A log line "run-time variant (stage 4, 9825 bytes, base 9743 bytes f640a38cfccac7b9): 901 65520u;" names its shader by the size and
FNV-1a 64 of its GLSL text; when the translator changes, the text changes and tools/deko3d_variant_cache.py --runtime-log no longer finds
it. This looks the shader up in the older package (deko3d_glsl.bin, by hash) and writes the lines again with the new text's size and hash.

  python tools/runtime_log_rebase.py --old <older deko3d_glsl.bin> --glsl out/deko3d_shaders/glsl_opt --out <new log> <log> ...
"""
import argparse
import os
import re
import struct
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from deko3d_shader_package import ZSTD  # noqa: E402
from deko3d_variant_cache import fnv1a64  # noqa: E402

ap = argparse.ArgumentParser()
ap.add_argument('--old', required=True)
ap.add_argument('--glsl', required=True)
ap.add_argument('--out', required=True)
ap.add_argument('logs', nargs='+')
a = ap.parse_args()

b = open(a.old, 'rb').read()
magic, version, count, dict_size, table, data = struct.unpack_from('<4s5I', b, 0)
assert magic == b'BDKG' and version == 1, 'not a GLSL package'
words = os.path.join(tempfile.mkdtemp(), 'dict').replace('\\', '/')
open(words, 'wb').write(b[32:32 + dict_size])


def unpack(frame):
    more = ['-D', words] if dict_size else []
    return subprocess.run([ZSTD, '-d', '-q', '-c', *more], input=frame, stdout=subprocess.PIPE, check=True).stdout



line_re = re.compile(r'(run-time variant \(stage (\d+), )\d+ bytes, base (\d+) bytes ([0-9a-f]{16})(\): .*)$')
wanted, lines = {}, []
for path in a.logs:
    for line in open(path, encoding='utf-8', errors='replace'):
        m = line_re.search(line.rstrip())
        if m:
            wanted[(int(m.group(2)), int(m.group(3)), m.group(4))] = None
            lines.append(m)
sizes = {k[1] for k in wanted}
for i in range(count):
    h, offset, packed, size, stage = struct.unpack_from('<Q4I', b, table + 56 * i)
    if size not in sizes:
        continue
    text = unpack(b[data + offset:data + offset + packed])
    assert len(text) == size
    key = (stage, size, f'{fnv1a64(text):016x}')
    if key in wanted:
        wanted[key] = ('vs' if stage == 0 else 'ps') + f'_{h:016X}.glsl'
seen, changed = set(), 0
with open(a.out, 'w', encoding='utf-8') as out:
    for m in lines:
        key = (int(m.group(2)), int(m.group(3)), m.group(4))
        name = wanted[key]
        if name is None or (key, m.group(5)) in seen:
            continue
        seen.add((key, m.group(5)))
        text = open(os.path.join(a.glsl, name), 'rb').read()
        new = f'{fnv1a64(text):016x}'
        changed += new != m.group(4)
        out.write(f'{m.group(1)}0 bytes, base {len(text)} bytes {new}{m.group(5)}\n')
print(f'{len(lines)} lines, {len(wanted)} shaders named, {sum(v is not None for v in wanted.values())} found; {len(seen)} variants written, {changed} of a changed shader')
