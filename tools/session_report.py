#!/usr/bin/env python3
"""clos2-nx (2026-12-24): a play session's renut log as one row per 10 s report: fps, the frame's length (median, 99th, longest),
the render thread's and the GPU's time a frame, draws, pipelines and shaders made, slow reads, and which part held the frame back.

  python tools/session_report.py <renut_NNN.log> [--from HH:MM] [--to HH:MM] [--below FPS] [--csv FILE]
Without a range: the summary (fps bands, what held the frame, the slowest rows, the longest frames).
"""
import argparse
import collections
import re
import statistics

ap = argparse.ArgumentParser()
ap.add_argument('log')
ap.add_argument('--from', dest='a', default='00:00')
ap.add_argument('--to', dest='b', default='99:99')
ap.add_argument('--below', type=float, default=0)
ap.add_argument('--csv')
ap.add_argument('--rows', action='store_true')
o = ap.parse_args()

rows, cur = [], None
events = collections.defaultdict(list)
F = lambda m, g=1: float(m.group(g)) if m else 0.0
for line in open(o.log, encoding='utf-8', errors='replace'):
    if len(line) < 25 or line[0] != '[':
        continue
    t = line[12:20]
    if '[warning]' in line:
        events['warning'].append((t, line[25:].split('] ', 3)[-1].strip()[:150]))
    m = re.search(r'\] \[renut\] 10\.0 s: (\d+) game frames \(([\d.]+) fps\), render thread busy ([\d.]+) ms a frame .*?GPU ([\d.]+) ms a frame.*?; (\d+) draws', line)
    if m:
        cur = dict(t=t, frames=int(m[1]), fps=float(m[2]), render=float(m[3]), gpu=float(m[4]), draws=int(m[5]) / max(int(m[1]), 1))
        cur['built'] = F(re.search(r'(\d+) pipelines built', line))
        rows.append(cur)
        continue
    if cur is None:
        continue
    m = re.search(r'frame pacing .*?percentiles ([\d.]+) / ([\d.]+) / ([\d.]+) / ([\d.]+) ms, the longest ([\d.]+)', line)
    if m:
        cur.update(p50=float(m[1]), p90=float(m[2]), p99=float(m[3]), longest=float(m[5]))
        continue
    m = re.search(r"Swap's frames-ahead limit (\d+) \(([\d.]+) ms\)", line)
    if m:
        cur['ahead'] = float(m[2])  # ms a second the game thread waited because the GPU was behind
        continue
    m = re.search(r'pipeline cache \d+ hits, (\d+) made', line)
    if m:
        cur['made'] = int(m[1])
        continue
    m = re.search(r'uam (\d+) compiles \(avg (\d+) ms', line)
    if m:
        cur['uam'] = int(m[1])

prev = 0
for r in rows:
    r['newshaders'] = r.get('uam', prev) - prev
    prev = r.get('uam', prev)
    r['ms'] = 10000 / r['frames'] if r['frames'] else 0
    # the game thread waits for the GPU's pace: GPU bound; else its own work is the frame
    r['held'] = 'cap' if r['fps'] > 58 else 'GPU' if r['gpu'] > 0.93 * r['ms'] else 'render' if r['render'] > 0.9 * r['ms'] else 'game'

sel = [r for r in rows if o.a <= r['t'][:5] <= o.b and (not o.below or r['fps'] < o.below)]
if o.csv:
    keys = ['t', 'fps', 'ms', 'p50', 'p99', 'longest', 'render', 'gpu', 'draws', 'made', 'newshaders', 'ahead', 'held']
    with open(o.csv, 'w') as f:
        f.write(','.join(keys) + '\n')
        for r in rows:
            f.write(','.join(str(r.get(k, '')) for k in keys) + '\n')
if o.rows or o.a != '00:00' or o.below:
    print('time      fps    p50    p99 longest render    gpu  draws made shaders ahead held')
    for r in sel:
        print(f"{r['t']} {r['fps']:5.1f} {r.get('p50', 0):6.1f} {r.get('p99', 0):6.1f} {r.get('longest', 0):7.0f} {r['render']:6.1f} "
              f"{r['gpu']:6.1f} {r['draws']:6.0f} {r.get('made', 0):4d} {r['newshaders']:7d} {r.get('ahead', 0):5.0f} {r['held']}")
    raise SystemExit
play = [r for r in rows if r['draws'] > 150]  # scenes, not films, menus or loading
print(f"{len(rows)} reports, {len(play)} of them scenes (over 150 draws a frame); mean fps in scenes "
      f"{sum(r['frames'] for r in play) / (10 * len(play)):.1f}, median {statistics.median(r['fps'] for r in play):.1f}")
for lo, hi in ((0, 20), (20, 25), (25, 28), (28, 30), (30, 33), (33, 40), (40, 50), (50, 999)):
    n = [r for r in play if lo <= r['fps'] < hi]
    held = collections.Counter(r['held'] for r in n)
    print(f"  {lo:3d} to {hi if hi < 999 else '..':>3}: {len(n):4d} ({100 * len(n) / len(play):4.1f} %)  {dict(held)}")
print('held by, all scenes:', dict(collections.Counter(r['held'] for r in play)))
print(f"GPU ms a frame in scenes: median {statistics.median(r['gpu'] for r in play):.1f}; render thread {statistics.median(r['render'] for r in play):.1f}")
print('longest single frames:', ', '.join(f"{r['t']} {r.get('longest', 0):.0f} ms" for r in sorted(play, key=lambda r: -r.get('longest', 0))[:25]))
for lim in (50, 100, 200, 500, 1000):
    print(f"  reports with a frame over {lim} ms: {sum(r.get('longest', 0) > lim for r in play)}")
print('warnings:')
for k, n in collections.Counter(re.sub(r'[0-9A-Fa-f]{6,}|\d+', '#', w)[:80] for _, w in events['warning']).most_common(12):
    print(f'  {n:4d}  {k}')
