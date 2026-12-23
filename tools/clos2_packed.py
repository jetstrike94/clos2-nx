#!/usr/bin/env python3
"""clos2-nx (2026-12-24): reads the game's .packed archives (magic BFPK, little-endian index).

Layout: "BFPK", u8 kind (0 stored, 1 and 2 packed), u8 version, u16, in kind 2 u32 block size (0x10000), u32 file count, then for each file u32 name length, the name, u32 unpacked size, u64 offset. A stored file's bytes
lie at the offset. A packed file is u32 bytes that follow, then in kind 1 one zlib stream, in kind 2 blocks: u32 packed length, a zlib stream of up to one block.

  python tools/clos2_packed.py <archive> [--list] [--ext] [--extract <pattern> --out <folder>]
"""
import argparse
import collections
import fnmatch
import os
import struct
import zlib


class Packed:
    def __init__(self, path):
        self.f = open(path, 'rb')
        magic, self.kind, self.version, _ = struct.unpack('<4sBBH', self.f.read(8))
        self.block = struct.unpack("<I", self.f.read(4))[0] if self.kind == 2 else 0
        count, = struct.unpack('<I', self.f.read(4))
        head = self.f.tell()
        if magic != b'BFPK':
            raise ValueError('not a BFPK archive: ' + path)
        buf = self.f.read(64 << 20)
        self.files = []
        at = 0
        for _ in range(count):
            n, = struct.unpack_from('<I', buf, at)
            name = buf[at + 4:at + 4 + n].decode('latin-1')
            size, offset = struct.unpack_from('<IQ', buf, at + 4 + n)
            self.files.append((name, size, offset))
            at += 16 + n
        self.data_at = head + at

    def read(self, entry):
        name, size, offset = entry
        self.f.seek(offset)
        if self.kind == 0:
            return self.f.read(size)
        total, = struct.unpack('<I', self.f.read(4))
        if self.kind == 1:
            return zlib.decompress(self.f.read(total))
        out = bytearray()
        while len(out) < size:
            n, = struct.unpack('<I', self.f.read(4))
            block = self.f.read(n)
            out += zlib.decompress(block) if n else b''
            if not n:
                raise ValueError('empty block in ' + name)
        return bytes(out)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('archive')
    ap.add_argument('--list', action='store_true')
    ap.add_argument('--ext', action='store_true')
    ap.add_argument('--extract')
    ap.add_argument('--out')
    a = ap.parse_args()
    p = Packed(a.archive)
    print('%s: kind %d version %d block %X, %d files, data from %X' % (a.archive, p.kind, p.version, p.block, len(p.files), p.data_at))
    if a.ext:
        count, size = collections.Counter(), collections.Counter()
        for n, s, o in p.files:
            e = n.rsplit('/', 1)[-1].partition('.')[2]
            count[e] += 1
            size[e] += s
        for e, s in size.most_common(60):
            print('%8d %14d  .%s' % (count[e], s, e))
    if a.list:
        for n, s, o in p.files:
            print('%12d %12X %s' % (s, o, n))
    if a.extract:
        k = 0
        for e in p.files:
            if fnmatch.fnmatch(e[0], a.extract):
                dst = os.path.join(a.out, e[0])
                os.makedirs(os.path.dirname(dst), exist_ok=True)
                open(dst, 'wb').write(p.read(e))
                k += 1
        print(k, 'files written')


if __name__ == '__main__':
    main()
