#!/usr/bin/env python3
# clos2-nx: what one thread does more of in some of the console profiler's 10 s reports than in others.
#
# The recording: logs/rex/rex_profile.log of a run with, in clos2.toml,
#   switch_profile_stacks = true
#   switch_profile_stacks_ms = 1
#   switch_profile_stacks_thread = "Main XThread"
# (without the last key the samples are spread over every thread: some 130 for the main thread in 10 s, too few).
#
#   python tools/main_thread_profile.py rex_profile.log clos2-nx.elf
#       one line a report: fps, the thread's CPU, its frames over 45 ms
#   python tools/main_thread_profile.py rex_profile.log clos2-nx.elf --slow 19,20 --normal 21,22,23 [--top 40]
#       milliseconds a slow frame has more, by function
#
# The ELF must be the one of the NRO that ran. The numbers in --slow and --normal are the first column of the list.

import argparse
import bisect
import collections
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import switch_hot_bulk  # noqa: E402  (its symbols())


def reports(path, elf, thread):
    starts, names = switch_hot_bulk.symbols(elf)[:2]
    text = open(path, encoding="utf-8", errors="replace").read().split("\n==== ")[1:]
    out = []
    for w in text:
        fps = float(re.search(r"game ([\d.]+) fps", w)[1])
        cpu, count = 0.0, collections.Counter()
        heads = list(re.finditer(r'^-- thread (\d+) "([^"]*)": CPU ([\d.]+)%', w, re.M))
        for k, m in enumerate(heads):
            if not m[2].startswith(thread):
                continue
            cpu = float(m[3])
            part = w[m.start():heads[k + 1].start() if k + 1 < len(heads) else len(w)]
            for q in re.finditer(r"^\s+[\d.]+%\s+pc image\+0x([0-9a-f]+) x(\d+)", part, re.M):
                count[names[bisect.bisect_right(starts, int(q[1], 16)) - 1]] += int(q[2])
            break
        h = re.search(r"during the hitches: (\d+) frames over 45 ms \((\d+) ms", w)
        out.append((fps, cpu, count, int(h[1]) if h else 0, int(h[2]) if h else 0))
    return out


def milliseconds(reps, which):
    # CPU by function over these reports (10 s each), and their frames
    d, frames = collections.Counter(), 0.0
    for i in which:
        fps, cpu, count = reps[i][:3]
        n = sum(count.values())
        if not n:
            sys.exit("report %d has no samples of this thread" % i)
        frames += fps * 10
        for k, v in count.items():
            d[k] += v / n * cpu * 100
    return d, frames


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("log")
    ap.add_argument("elf")
    ap.add_argument("--thread", default="Main XThread")
    ap.add_argument("--slow")
    ap.add_argument("--normal")
    ap.add_argument("--top", type=int, default=40)
    a = ap.parse_args()
    reps = reports(a.log, a.elf, a.thread)
    if not a.slow or not a.normal:
        for i, (fps, cpu, count, n, ms) in enumerate(reps):
            print("%3d  %5.1f fps  CPU %5.1f %%  %5.1f ms a frame  %5d samples  %s" % (
                i, fps, cpu, cpu * 10 / fps if fps else 0, sum(count.values()),
                "%d frames over 45 ms (%d ms)" % (n, ms) if n else ""))
        return
    slow = [int(x) for x in a.slow.split(",")]
    s, fs = milliseconds(reps, slow)
    r, fr = milliseconds(reps, [int(x) for x in a.normal.split(",")])
    long_frames = sum(reps[i][3] for i in slow)
    if not long_frames:
        sys.exit("no frame over 45 ms in the slow reports")
    extra = {k: (s[k] - r[k] / fr * fs) / long_frames for k in set(s) | set(r)}
    print("%d long frames; each has %.1f ms more than the %.1f ms of a normal frame" % (
        long_frames, sum(extra.values()), sum(r.values()) / fr))
    for k, v in sorted(extra.items(), key=lambda z: -z[1])[:a.top]:
        print("%6.2f ms more  (normal %.2f)  %s" % (v, r[k] / fr, k[:120]))


if __name__ == "__main__":
    main()
