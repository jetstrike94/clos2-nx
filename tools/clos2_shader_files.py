#!/usr/bin/env python3
"""clos2-nx (2026-12-24; after da2-nx's da2_shader_files.py): where the web installer finds the game's shaders in the
player's own Data00.packed: file, offset, stored size, coding, and each container's place in the decoded bytes. Numbers
and hashes only, no game data. Every shader file is under one 64 KB block, so each is one zlib stream.
What Data00.packed does not hold is looked for in the DLC's archives and listed by its place in the player's DLC package
("root": "dlc", "optional": true: a player without the DLC does not need it).

  python tools/clos2_shader_files.py [--wanted app/shaders] [--out out/clos2_shader_files.json] [--keep app/config/nro_shaders.json]
"""
import argparse
import glob
import hashlib
import json
import mmap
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
    ap.add_argument('--dlc', default=os.path.join(ROOT, '..', 'dlc'), help='the extracted DLC packages, a folder each')
    ap.add_argument('--packages', default=os.path.join(ROOT, '..', '4B4E084D', '00000002'), help='the packages as they came')
    ap.add_argument('--wanted', default=os.path.join(ROOT, 'app', 'shaders'))
    ap.add_argument('--out', default=os.path.join(ROOT, 'out', 'clos2_shader_files.json'))
    ap.add_argument('--keep', default=os.path.join(ROOT, 'app', 'config', 'nro_shaders.json'))
    a = ap.parse_args()
    left = {hashlib.sha256(open(os.path.join(a.wanted, n), 'rb').read()).hexdigest(): n for n in os.listdir(a.wanted) if n.endswith('.bin')}
    total = len(left)
    records = []

    def scan(path, root, file, base):
        p = Packed(path)
        assert p.kind == 2
        for name, size, offset in p.files:
            if not name.endswith(('.psb', '.vsb')) or not left:
                continue
            p.f.seek(offset)
            whole, stored = struct.unpack('<II', p.f.read(8))
            assert whole == stored + 4 and size <= p.block, name
            raw = p.f.read(stored)
            data = zlib.decompress(raw)
            assert len(data) == size, name
            here = []
            for at in rsd.find_shader_headers(data, aligned=False):
                virt, phys = struct.unpack_from('>II', data, at + 4)
                digest = hashlib.sha256(data[at:at + virt + phys]).hexdigest()
                if left.pop(digest, None):
                    here.append({'at': at, 'length': virt + phys, 'sha256': digest})
            if here:
                at = offset + 8 if base is None else base.find(raw)
                assert at >= 0, name + ': not in one piece in the package'
                records.append({'root': root, 'file': file, 'offset': at, 'stored': stored, 'size': size, 'codec': 'zlib',
                                **({'optional': True} if root == 'dlc' else {}), 'containers': here})

    scan(os.path.join(a.game, 'Data00.packed'), 'game', 'Data00.packed', None)
    in_game = total - len(left)
    for path in sorted(glob.glob(os.path.join(a.dlc, '*', '*', 'Data00.packed'))):
        package = os.path.relpath(path, a.dlc).replace('\\', '/').split('/')[0]
        with open(os.path.join(a.packages, package), 'rb') as f:
            scan(path, 'dlc', package, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ))
    keep = json.load(open(a.keep))['nro_shaders'] if os.path.exists(a.keep) else []
    json.dump({'image_sha256': [], 'records': records, 'nro_shaders': keep}, open(a.out, 'w'), indent=1)
    print(f'{total} shaders: {in_game} in Data00.packed, {total - in_game - len(left)} in the DLC ({len(records)} records, {sum(r["stored"] for r in records)} bytes stored), '
          f'{len(left)} not found {sorted(left.values())[:5]}, {len(keep)} kept in the NRO')


if __name__ == '__main__':
    main()
