#!/usr/bin/env python3
"""clos2-nx (2026-12-22): one line per function of an address range of the generated code: address, instructions, the calls
from inside the range and from outside it, the calls it makes, and the hook name that has it (hook files), for placing a library's
functions by link order.   python tools/func_block.py GEN LO HI [NAMES.txt: "<name> <address>" lines]"""
import collections
import glob
import os
import re
import sys

gen, lo, hi = sys.argv[1], int(sys.argv[2], 16), int(sys.argv[3], 16)
names = {}
if len(sys.argv) > 4:
    for l in open(sys.argv[4], encoding='utf8'):
        p = l.split()
        if len(p) > 1 and re.fullmatch('[0-9A-Fa-f]{8}', p[1]):
            names[int(p[1], 16)] = p[0]
F = re.compile(r'^DEFINE_REX_FUNC\((sub_[0-9A-F]{8}|\w+)\)')
C = re.compile(r'\b(sub_[0-9A-F]{8}|__imp__\w+)\(ctx, base\)')
size, calls, callers = {}, collections.defaultdict(list), collections.defaultdict(collections.Counter)
for f in glob.glob(os.path.join(gen, '*recomp*.cpp')):
    cur = None
    for l in open(f, encoding='utf8'):
        m = F.match(l)
        if m:
            cur = m.group(1); size[cur] = 0; continue
        if cur is None: continue
        if l.startswith('\t// '): size[cur] += 1
        for t in C.findall(l):
            t = t.replace('__imp__sub_', 'sub_')
            calls[cur].append(t); callers[t][cur] += 1
def a(n): return int(n[4:], 16) if re.fullmatch('sub_[0-9A-F]{8}', n) else 0
for n in sorted((n for n in size if lo <= a(n) < hi), key=a):
    ins = sum(v for k, v in callers[n].items() if lo <= a(k) < hi); out = sum(v for k, v in callers[n].items() if not lo <= a(k) < hi)
    print('%08X %4d in %3d out %4d %-40s %s' % (a(n), size[n], ins, out, names.get(a(n), ''),
          ' '.join(dict.fromkeys(names.get(a(t), t.replace('sub_', '').replace('__imp__', '')) for t in calls[n]))[:170]))
