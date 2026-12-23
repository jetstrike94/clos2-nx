#!/usr/bin/env python3
"""clos2-nx (2026-12-24): every Xbox 360 shader container of the game, as Renut's translator reads them
(app/shaders/{vs,ps}_<xxh3_64>.bin; game data, never committed).

The game keeps its compiled shaders in Data00.packed as bmp/vsh/psb/**.psb and bmp/vsh/vsb/**.vsb: a short header, then one
container (magic 0x102A1100 / 01) at any byte. This reads those, every other file of every archive, the loose files (movies left
out), the DLC and the executable's image, with renut_shader_dump.py's own scan, and says where each source's containers were.

  python tools/clos2_shader_dump.py [--jobs 10] [--shaders-only]
"""
import argparse
import collections
import glob
import multiprocessing
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from clos2_packed import Packed  # noqa: E402
import renut_shader_dump as rsd  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DATA = os.path.dirname(ROOT)
OUT = os.path.join(ROOT, 'app', 'shaders')


def work(job):
    path, part, parts, only = job
    found = {'vs': 0, 'ps': 0}
    where = collections.Counter()
    bad = []
    p = Packed(path)
    for i, e in enumerate(p.files):
        shader = e[0].endswith(('.psb', '.vsb'))
        if i % parts != part or (only and not shader):
            continue
        try:
            data = p.read(e)
        except Exception as x:
            bad.append('%s: %s' % (e[0], x))
            continue
        before = found['vs'] + found['ps']
        rsd.extract_containers(data, OUT, False, found)
        n = found['vs'] + found['ps'] - before
        if n:
            where[('shader' if shader else e[0].rsplit('/', 1)[-1].partition('.')[2])] += n
        elif shader:
            bad.append(e[0] + ': no container')
    return path, found, where, bad


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--jobs', type=int, default=10)
    ap.add_argument('--shaders-only', action='store_true')
    a = ap.parse_args()
    os.makedirs(OUT, exist_ok=True)
    archives = [p for p in glob.glob(os.path.join(DATA, 'game', '**', '*.packed'), recursive=True) +
                glob.glob(os.path.join(DATA, 'dlc', '**', '*.packed'), recursive=True)]
    jobs = [(p, k, a.jobs, a.shaders_only) for p in archives for k in range(a.jobs)]
    with multiprocessing.Pool(a.jobs) as pool:
        total = collections.defaultdict(collections.Counter)
        for path, found, where, bad in pool.imap_unordered(work, jobs):
            total[path].update(where)
            for b in bad[:5]:
                print('  ', b)
    for p in archives:
        print(os.path.relpath(p, DATA), dict(total[p]))
    if not a.shaders_only:
        loose = [os.path.join(ROOT, 'out', 'renut_image.bin')]
        for d in ('game', 'dlc'):
            for base, _, names in os.walk(os.path.join(DATA, d)):
                loose += [os.path.join(base, n) for n in names if not n.lower().endswith(('.packed', '.bik', '.xexp', '.xex', '.ogg'))]
        for f in loose:
            found = {'vs': 0, 'ps': 0}
            rsd.extract_containers(open(f, 'rb').read(), OUT, False, found)
            if found['vs'] or found['ps']:
                print(os.path.relpath(f, DATA), found)
    names = os.listdir(OUT)
    print('app/shaders:', sum(n.startswith('vs_') for n in names), 'vertex,', sum(n.startswith('ps_') for n in names), 'pixel')


if __name__ == '__main__':
    main()
