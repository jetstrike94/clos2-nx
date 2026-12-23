#!/usr/bin/env python3
"""clos2-nx (2026-12-24; after da2-nx's da2_shader_files.py): where the web installer finds the game's shaders in the
player's own Data00.packed: file, offset, stored size, coding, and each container's place in the decoded bytes. Numbers
and hashes only, no game data. Every shader file is under one 64 KB block, so each is one zlib stream.

  python tools/clos2_shader_files.py [--wanted app/shaders] [--out out/clos2_shader_files.json] [--keep app/config/nro_shaders.json]
"""
import argparse
import hashlib
import json
import os
import struct
import sys
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from clos2_packed import Packed  # noqa: E402
import renut_shader_dump as rsd  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--game', default=os.path.join(ROOT, '..', 'game'))
    ap.add_argument('--wanted', default=os.path.join(ROOT, 'app', 'shaders'))
    ap.add_argument('--out', default=os.path.join(ROOT, 'out', 'clos2_shader_files.json'))
    ap.add_argument('--keep', default=os.path.join(ROOT, 'app', 'config', 'nro_shaders.json'))
    a = ap.parse_args()
    left = {hashlib.sha256(open(os.path.join(a.wanted, n), 'rb').read()).hexdigest(): n for n in os.listdir(a.wanted) if n.endswith('.bin')}
    total = len(left)
    p = Packed(os.path.join(a.game, 'Data00.packed'))
    assert p.kind == 2
    records = []
    for name, size, offset in p.files:
        if not name.endswith(('.psb', '.vsb')):
            continue
        p.f.seek(offset)
        whole, stored = struct.unpack('<II', p.f.read(8))
        assert whole == stored + 4 and size <= p.block, name
        data = zlib.decompress(p.f.read(stored))
        assert len(data) == size, name
        here = []
        for at in rsd.find_shader_headers(data, aligned=False):
            virt, phys = struct.unpack_from('>II', data, at + 4)
            digest = hashlib.sha256(data[at:at + virt + phys]).hexdigest()
            if left.pop(digest, None):
                here.append({'at': at, 'length': virt + phys, 'sha256': digest})
        if here:
            records.append({'root': 'game', 'file': 'Data00.packed', 'offset': offset + 8, 'stored': stored, 'size': size, 'codec': 'zlib',
                            'containers': here})
    keep = json.load(open(a.keep))['nro_shaders'] if os.path.exists(a.keep) else []
    json.dump({'image_sha256': [], 'records': records, 'nro_shaders': keep}, open(a.out, 'w'), indent=1)
    print(f'{total} shaders: {total - len(left)} in Data00.packed ({len(records)} records, {sum(r["stored"] for r in records)} bytes stored), '
          f'{len(left)} not found {sorted(left.values())[:5]}, {len(keep)} kept in the NRO')


if __name__ == '__main__':
    main()
