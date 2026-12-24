#!/usr/bin/env python3
"""clos2-nx (2026-12-24): records of older DKSH caches carried into a new one after some shaders were translated again.

tools/deko3d_variant_cache.py --prune keeps the variants its lists name; the ones the emulator or the console compiled themselves are lost
with it, and without --prune every variant of the old texts stays (a third of the file here). This adds the older caches' records whose key
the new cache lacks, except those known (variant_keys.json, the key memo written with the older cache) as variants of a shader whose GLSL
changed. A record nobody can name is kept: its key is the hash of its text, so at worst it is never asked for.

  python tools/dksh_cache_carry.py --new <cache> --memo <older variant_keys.json> --new-memo <the new one> --out <cache> <older cache> ...
"""
import argparse
import json
import os
import struct
import sys

HEAD = 4 + 4 + 16  # "BDKC", version, compiler tag


def records(path):
    b = open(path, 'rb').read()
    assert b[:4] == b'BDKC', f'{path}: not a DKSH cache'
    at, out = HEAD, {}
    while at + 12 <= len(b):
        key, size = struct.unpack_from('<QI', b, at)
        if at + 12 + size > len(b):
            break
        out[key] = b[at + 12:at + 12 + size]
        at += 12 + size
    return b[:HEAD], out


ap = argparse.ArgumentParser()
ap.add_argument('--new', required=True)
ap.add_argument('--memo', required=True)
ap.add_argument('--new-memo', required=True)
ap.add_argument('--out', required=True)
ap.add_argument('older', nargs='+')
a = ap.parse_args()
head, new = records(a.new)


def memo(path):
    """(shader, digest of its text as the cache tool writes it, key) of every variant."""
    for entry, key in json.load(open(path, encoding='utf-8')).items():
        name, text, _ = entry.split('|', 2)
        yield name, text.rsplit(':', 1)[1], key


now = {name: digest for name, digest, _ in memo(a.new_memo)}
stale, named = set(), set()
for name, digest, key in memo(a.memo):
    named.add(key)
    if digest != now.get(name):
        stale.add(key)
count = len(new)
for path in a.older:
    h, old = records(path)
    if h != head:
        sys.exit(f'{path}: another version or compiler')
    missing = [k for k in old if k not in new]
    add = [k for k in missing if k not in stale]
    new.update((k, old[k]) for k in add)
    print(f'{path}: {len(old)} records, {len(missing)} not in the new cache, {len(missing) - len(add)} of a changed shader, {len(add)} carried over '
          f'({sum(k not in named for k in add)} unnamed)')
with open(a.out, 'wb') as f:
    f.write(head)
    for k, v in new.items():
        f.write(struct.pack('<QI', k, len(v)) + v)
print(f'{count} -> {len(new)} records, {os.path.getsize(a.out)} bytes -> {a.out}')
