#!/usr/bin/env python3
"""clos2-nx (2026-12-24): are the pictures of a standing scene the same while an in-run A/B flips?

  python tools/still_compare.py <folder> <first> <last> [--log run.log] [--settle 4] [--target 261]

Each picture (captura_NNN_*.png, by number) against the next: how many pixels differ, by how much at most, and in which
columns and rows. With --log the lines "renut_surface_trim on|off from this frame" (renut_diag_formats) and the pictures'
own lines give each picture's half; then every on picture is also compared with every off one.

--settle: leave out pictures taken less than so many seconds after a flip. A flip makes the targets again, and the game's
slow values (eye adaptation) need about 2 s to come back (2026-12-24, run trim3: 322,000 pixels off 0.2 s after a flip,
28,000 after 2 s, the usual few thousand from 3 s on). That is the flip's doing, not the setting's.

--target N: the halves of that in-run A/B target, from the lines "[renut A/B] target N on|off from this frame"
(renut_diag_formats). With several targets in banjo_renut_ab_targets only the pictures of N's own two halves are used.
"""
import argparse
import itertools
import pathlib
import re

import numpy as np
from PIL import Image


def load(p):
    return np.asarray(Image.open(p).convert('RGB')).astype(np.int16)


def clock(line):
    m = re.search(r' (\d+):(\d+):([\d.]+)\]', line)
    return int(m[1]) * 3600 + int(m[2]) * 60 + float(m[3]) if m else 0.0


def diff(a, b):
    d = np.abs(a - b).max(axis=2)
    n = int((d > 0).sum())
    if not n:
        return 'the same'
    ys, xs = np.nonzero(d)
    return f'{n} pixels differ, at most {int(d.max())}, columns {xs.min()}-{xs.max()}, rows {ys.min()}-{ys.max()}'


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('folder')
    ap.add_argument('first', type=int)
    ap.add_argument('last', type=int)
    ap.add_argument('--log')
    ap.add_argument('--settle', type=float, default=0.0)
    ap.add_argument('--target', type=int)
    a = ap.parse_args()
    files = {}
    for p in pathlib.Path(a.folder).glob('captura_*.png'):
        n = int(p.name.split('_')[1])
        if a.first <= n <= a.last:
            files[n] = p
    half = {}
    if a.log:
        on, flip = True, None
        for line in open(a.log, encoding='utf-8', errors='replace'):
            m = re.search(r'renut_surface_trim (on|off) from this frame', line) if not a.target else None
            if m:
                on, flip = m.group(1) == 'on', clock(line)
            m = re.search(r'\[renut A/B\] target (\d+) (on|off) from this frame', line) if a.target else None
            if m:
                on, flip = (m.group(2) == 'on') if int(m.group(1)) == a.target else None, clock(line)
            m = re.search(r'captura_(\d+)_\d+s\.png', line)
            if m:
                n = int(m.group(1))
                half[n] = on
                if on is None:
                    files.pop(n, None)
                if a.settle and flip is not None and clock(line) - flip < a.settle:
                    files.pop(n, None)
    pictures = {n: load(p) for n, p in sorted(files.items())}
    for x, y in itertools.pairwise(sorted(pictures) if not a.settle else []):
        mark = lambda n: {True: ' on', False: ' off', None: ''}[half.get(n)]
        print(f'{x}{mark(x)} / {y}{mark(y)}: {diff(pictures[x], pictures[y])}')
    if half:
        pairs = [(x, y) for x in pictures for y in pictures if half.get(x) is True and half.get(y) is False]
        same = sum(bool((pictures[x] == pictures[y]).all()) for x, y in pairs)
        print(f'on against off: {len(pairs)} pairs, {same} the same')
        # A scene that is not quite still (grain, a flame, a glowing button): a change made by the switch itself shows as
        # pixels that never change within the on pictures, nor within the off ones, and are not the same in both.
        groups = [np.stack([pictures[n] for n in pictures if half.get(n) is h]) for h in (True, False)]
        if min(len(g) for g in groups) < 2:
            return
        still = [(g.max(axis=0) == g.min(axis=0)).all(axis=2) for g in groups]
        both = still[0] & still[1]
        d = np.abs(groups[0][0] - groups[1][0]).max(axis=2) * both
        ys, xs = np.nonzero(d)
        print(f'{len(groups[0])} on, {len(groups[1])} off: {both.mean():.1%} of the pixels never change within either; of those '
              f'{len(ys)} differ between on and off' +
              (f', at most {int(d.max())}, columns {xs.min()}-{xs.max()}, rows {ys.min()}-{ys.max()}' if len(ys) else ''))
        if len(ys):
            edge = xs >= 1008
            print(f'  in the 16 columns at the right edge {int(edge.sum())}; elsewhere {int((~edge).sum())}, at most '
                  f'{int(d[ys, xs][~edge].max()) if (~edge).any() else 0}')
        # The others: the range of one state against the other's, by the mean of each (a shift of all would show here).
        rest = ~both
        if rest.any():
            m = groups[0].mean(axis=0)[rest] - groups[1].mean(axis=0)[rest]
            print(f'still only while on: {int((still[0] & ~still[1]).sum())}, still only while off: {int((still[1] & ~still[0]).sum())}')
            print(f'the moving pixels: mean on minus off {m.mean():+.4f}, largest shift of one pixel {np.abs(m).max():.2f}')


if __name__ == '__main__':
    main()
