#!/usr/bin/env python3
"""clos2-nx (2026-12-22; the method of shadow-nx's and dmc4-nx's device remap tools, credit them): moves Renut's device
offsets and D3D data addresses from Beautiful Katamari's (XDK 2.0.5632, the base) to Castlevania: Lords of Shadow 2's (2.0.21256).

ZONES is the whole layout: a Katamari offset at or past the first column sits the second column later here. They are
Shadow of Mordor's (shadow-nx's docs/shadow-device-map.tsv), whose XDK is the same 2.0.21256: 85 of its 102 hooked D3D
functions are here word for word, field offsets included (tools/xdk_twin_match.py), and the data words are read at the
same instructions of the matched functions (tools/xdk_data_twin.py; docs/clos2-notes.md, "The device layout"). SITES lists where the sources hold an offset; each must
match, or nothing is written. Every changed number keeps its Katamari value in a comment.

    python tools/clos2_device_remap.py [--apply]
"""
import re, sys
from pathlib import Path
R = Path('app/src/renut_engine/gpu')
D3D, N, S = R / 'd3d/d3d.h', R / 'd3d/d3d_native.h', R / 'd3d/d3d_native_state.cpp'
DEV, DRAW, ST, RES = (R / 'd3d/hooks' / f for f in ('device.cpp', 'draw.cpp', 'state.cpp', 'resource.cpp'))
ZONES = [(0, 0), (0x2A80, 128), (0x2AC0, None), (0x2E24, 0x1AC), (0x2E28, 0x1B0), (0x2E30, 0x1B8), (0x2E78, None),
         (0x2EA6, 0x19E), (0x2ECE, None), (0x2EF4, 0x184), (0x2EF8, None), (0x2F93, 0x180), (0x33A4, None),
         (0x3474, 0x1A0), (0x3478, None), (0x34A8, 0x1A8), (0x34B4, 0x1AC), (0x3A88, None), (0x4098, 0x1B0), (0x4150, None),
         (0x5404, 0x1B0), (0x5408, None), (0x540C, 0x1B4), (0x54AC, None), (0x56E4, 0x848), (0x56EC, None),
         (0x56F8, 0x850), (0x56FC, None)]
MOVED = {0x2E8C: 0x2A70, 0x2EDA: 0x2A8A}  # the samplers' MaxAnisotropy and ZFilter bytes went into the public part


def zone(k):
    if k in MOVED:
        return MOVED[k]
    s = [z for z in ZONES if z[0] <= k][-1][1]
    if s is None:
        raise SystemExit('offset 0x%X is in no measured zone' % k)
    return k + s


def names(path, prefix=''):
    """every `constexpr u32 NAME = VALUE;` of a device offset in the file"""
    skip = {'kDeviceAllocSize', 'kDeviceSnapshotSize'}
    for m in re.finditer(r'constexpr u32 (%s\w+) = (0x[0-9A-Fa-f]+|\d{5});' % prefix, path.read_bytes().decode('utf8')):
        v = int(m.group(2), 0)
        if m.group(1) not in skip and 0x2A80 <= v < 0x5700 and v != 0x4000:  # 0x4000: a size, not an offset
            yield m.group(0), m.group(1), m.group(2), v


VALUES = [  # (file, name, old, new)
    (D3D, 'kDeviceAllocSize', '0x5700', '0x6080'), (D3D, 'kDeviceSnapshotSize', '0x31A0', '0x3320'),
    (S, 'kRenderStateTable', '0x82AD8E48', '0x82CB57B0'), (S, 'kSamplerStateTable', '0x82AD9308', '0x82CB5C70'),
    (S, 'kFormatTable', '0x820FA9D0', '0x82086CB8'), (RES, 'kFormatTable', '0x820FA9D0', '0x82086CB8'),
    (DEV, 'kGlobalQwordVa', '0x82AD93F8', '0x82CB5DD0'), (DEV, 'kVdGlobalDeviceImportSlot', '0x82000750', '0x820008F4'),
    (DEV, 'kDeviceCapsVa', '0x820FC1F8', '0x82087860'), (DRAW, 'kFullViewport', '0x820FAEB4', '0x82086D38'),
    (RES, 'kGameNoLargePagesVa', '0x8315DFE0', '0x82D41CD0'), (RES, 'kHiZOwnerVa', '0x8315E830', '0x82D406F8'),
]
LITS = [  # (file, old, new) where a rule by zone does not say it all
    (DEV, 'kDeviceOffsetsMinusOne[] = {21532, 21536, 14912};', 'kDeviceOffsetsMinusOne[] = {21968, 21972, 15340};'),
    (DEV, 'd.SetW(16688, 0);', 'd.SetW(17120, 0);'),
    (DEV, 'for (u32 offset = 0x34B8; offset <= 0x34CC; offset += 4)', 'for (u32 offset = 0x3664; offset <= 0x3678; offset += 4)'),
    (N, 'TouchBits(0x2780, 0x300)', 'TouchBits(0x2780, 0x324)'),
    (N, 'TouchBits(0x2DF4, 0x108)', 'TouchBits(0x2FA0, 0xEC)'),
    (R / 'render/draw.h', 'kDeviceOwnDeclarationBegin = 0x2F98, kDeviceOwnDeclarationEnd = 0x2F98 + 52 + 15 * 12;',
     'kDeviceOwnDeclarationBegin = 0x3118, kDeviceOwnDeclarationEnd = 0x3118 + 52 + 15 * 12;'),
    (R / 'render/draw.h', 'if (at < 0x2A80)', 'if (at < 0x2AA4)'),  # the samplers' ZFilter bytes, read by draws
    (R / 'render/draw.h', 'if (at < 0x2DF8)', 'if (at < 0x2FA4)'), (R / 'render/draw.h', 'if (at < 0x2EF8)', 'if (at < 0x3088)'),
    (R / 'render/draw.h', 'if (at < 0x317C)', 'if (at < 0x32FC)'),
    (R / 'render/draw.cpp', 'kDeviceDeclarationOffset = 0x2F98;', 'kDeviceDeclarationOffset = 0x3118;'),
    (R / 'render/draw.cpp', '10880 && 11776 < d3d::kDeviceSnapshotSize', '10944 && 12160 < d3d::kDeviceSnapshotSize'),
    (R / 'render/draw.cpp', 'device_state + kCensusTailBegin, 10880 - kCensusTailBegin', 'device_state + kCensusTailBegin, 10944 - kCensusTailBegin'),
    (R / 'backend/queued.cpp', 'kDeltaPrivateUnreadBegin = 10880, kDeltaPrivateUnreadEnd = 11776;', 'kDeltaPrivateUnreadBegin = 10944, kDeltaPrivateUnreadEnd = 12160;'),
    (R / 'backend/queued.cpp', 'static_assert(kDeltaReadChunks.count == 39);', 'static_assert(kDeltaReadChunks.count == 40);'),
    (R / 'render/draw.cpp', 'device_state + 11776, d3d::kDeviceSnapshotSize - 11776', 'device_state + 12160, d3d::kDeviceSnapshotSize - 12160'),
]
ACCESS = re.compile(r'(\b(?:d|device)\.(?:W|SetW|B|SetB|H|SetH|F|SetF|Q|SetQ)\(|device(?:_va)? \+ |d\.bytes \+ |\bf\()(0x[0-9A-F]{4})\b')


def main():
    texts, count = {}, 0

    def get(p):
        return texts.setdefault(p, p.read_bytes().decode('utf8'))

    def one(p, old, new, note):
        nonlocal count
        t = get(p)
        if t.count(old) != 1:
            raise SystemExit('%s: %r matches %d times; nothing written' % (p, old, t.count(old)))
        i = t.index(old) + len(old)
        texts[p] = t[:i - len(old)] + new + ('  // clos2-nx: %s' % note if new.endswith(';') and t[i:i + 1] in '\r\n ' else '') + t[i:]
        count += 1
    for p in (D3D, N, S, DEV):
        for text, name, old, v in list(names(p, 'kDeviceOffset' if p in (DEV, D3D) else '')):
            if zone(v) == v:
                continue
            new = ('0x%X' if old.startswith('0x') else '%d') % zone(v)
            one(p, text, text.replace(old, new), '%s->%s' % (old, new))
    for p, name, old, new in VALUES:
        one(p, 'constexpr u32 %s = %s;' % (name, old), 'constexpr u32 %s = %s;' % (name, new), '%s->%s' % (old, new))
    for p, old, new in LITS:
        one(p, old, new, 'moved for this XDK')
    for p in (S, DEV, DRAW, ST):
        out = []
        for line in get(p).split('\n'):
            code, sep, comment = line.partition('//')
            moved = []

            def sub(m):
                v = int(m.group(2), 16)
                if v < 0x2AC0 or zone(v) == v or 'clos2-nx' in comment and 'moved' in comment:
                    return m.group(0)
                moved.append('%s->0x%X' % (m.group(2), zone(v)))
                return m.group(1) + '0x%X' % zone(v)
            new = ACCESS.sub(sub, code)
            if moved:
                count += len(moved)
                cr = '\r' if line.endswith('\r') else ''
                line = new.rstrip('\r') + sep + comment.rstrip('\r') + ('  // ' if not sep else '; ') + 'clos2-nx: ' + ', '.join(moved) + cr
            out.append(line)
        texts[p] = '\n'.join(out)
    print('%d places in %d files' % (count, len(texts)))
    if '--apply' in sys.argv:
        for p, t in texts.items():
            p.write_bytes(t.encode('utf8'))
        print('written')


main()
