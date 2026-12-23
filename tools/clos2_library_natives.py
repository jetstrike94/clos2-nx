#!/usr/bin/env python3
"""clos2-nx (2026-12-22): the hand-written natives of natives/ whose original is this game's function, instruction for
instruction (tools/natives_find.py, "found"), and that hold no address of their own game and call no guest function.

Writes app/src/cpu/hot/sdk/clos2_library_natives.h (each source header's helpers and the chosen natives, the helpers in a
namespace of this port's own, so two ports' helpers of one name do not meet) and app/src/cpu/hot/hand.txt. The
sine's constants are this game's (read from its instructions; SINE below). Switches: katamari_sdk_natives_off's groups
(1 C runtime, 2 maths, 32 Direct3D-side), the in-run A/B 661, and CMake RENUT_CLOS2_LIBRARY_NATIVES.

  python tools/clos2_library_natives.py
"""
import csv
import pathlib
import re

ROOT = pathlib.Path(__file__).resolve().parent.parent
N = ROOT / 'natives'
HOT = ROOT / 'app' / 'src' / 'cpu' / 'hot'
# here -> (the native, its header, the switch's group, what it is)
PICK = [
    ('82AD8E00', '828DAF50', 'pgr4/sdk/pgr4_sdk_crt_natives.h', 0, 'strchr'),
    ('82AE04D0', '828DB010', 'pgr4/sdk/pgr4_sdk_crt_natives.h', 0, 'strrchr'),
    ('82ADDB90', '828DAF00', 'pgr4/sdk/pgr4_sdk_crt_natives.h', 0, 'strncmp'),
    ('82ADE110', '828DB550', 'pgr4/sdk/pgr4_sdk_crt_natives.h', 0, '_stricmp'),
    ('82AD7D40', '828DBF18', 'pgr4/sdk/pgr4_sdk_crt_natives.h', 0, 'wcslen'),
    ('82AD5E20', '828F4E30', 'pgr4/sdk/pgr4_sdk_crt_natives.h', 0, 'mbtowc of the C locale'),
    ('82AE02B0', '828E1A00', 'pgr4/sdk/pgr4_sdk_crt_natives.h', 0, 'control word translation'),
    ('82AE73C8', '828E59B0', 'pgr4/sdk/pgr4_sdk_crt_natives.h', 0, 'frexp exponent'),
    ('82AE7FB8', '828E6218', 'pgr4/sdk/pgr4_sdk_crt_natives.h', 0, 'status word to code'),
    ('82AEC1E0', '828F2EA8', 'pgr4/sdk/pgr4_sdk_crt_natives.h', 0, 'wide digit value'),
    ('82C8A300', '828E2C00', 'pgr4/sdk/pgr4_sdk_crt_natives.h', 0, 'memcmp'),
    ('82AD9F80', '8247B9F0', 'pgr3/sdk/pgr3_sdk_crt_natives.h', 0, 'memchr'),
    ('82ADB398', '8247E650', 'pgr3/sdk/pgr3_sdk_crt_natives.h', 0, 'wcsncmp'),
    ('82ADD7E0', '82479D88', 'pgr3/sdk/pgr3_sdk_crt_natives.h', 0, '_fpclass'),
    ('82AEE7A0', '82486E80', 'pgr3/sdk/pgr3_sdk_crt_natives.h', 0, 'round to nearest even'),
    ('82AD93E0', '8247A2A0', 'pgr3/sdk/pgr3_sdk_math_natives.h', 1, "pow's integer classifier"),
    ('82AFB1E0', '826B33B0', 'pgr4/sdk/pgr4_sdk_d3d_natives.h', 5, 'SetLastError'),
    ('82AFB610', '826B2310', 'pgr4/sdk/pgr4_sdk_d3d_natives.h', 5, '128-byte chunk copy, aligned source'),
    ('82AFB934', '826B2634', 'pgr4/sdk/pgr4_sdk_d3d_natives.h', 5, '128-byte chunk copy, any source'),
    ('82AFC6B0', '823C7E70', 'pgr3/sdk/pgr3_sdk_d3d_natives.h', 5, '128-byte chunk copy, unaligned source'),
    ('82676E98', '823E9A68', 'pgr3/sdk/pgr3_sdk_d3d_natives.h', 5, 'descriptor byte swap'),
    ('82AD9220', '82954478', 'blur/blur_hand_natives_jq012.h', 1, 'sine'),
]
# Natives already in banjo_hand_natives.h: only a line in hand.txt.
BASE = [('82AD7F50', '82C111C0', 'r3', 'memcpy (the large blocks)'), ('82AD8AC0', '827E7A40', '', 'memset')]
# Blur's sine: its table, its 1.0 and its "too large" answer, and where this game has them (82AD922C-82AD92EC).
SINE = {'0x82C40200u': '0x82D3C668u', '0x82005090u': '0x82000CD8u', '0x82C40908u': '0x82D3CE10u'}


def blocks(text):
    """The header's top level inside `namespace banjo::hand`: (name or None, text) in order; None: preprocessor lines."""
    text = re.sub(r'\\\r?\n', '\\\n', text.replace('\r\n', '\n'))
    lines, out, i = text.split('\n'), [], 0
    while i < len(lines):
        m = re.match(r'namespace (\w+) \{', lines[i])
        if m:
            j = i
            if not lines[i].rstrip().endswith('}'):
                # The namespace's own closing line: a function inside ends in a brace of its own in the first column too.
                end = re.compile(rf'\}}\s*//\s*namespace {m.group(1)}\b')
                while j < len(lines) and not end.match(lines[j]):
                    j += 1
                assert j < len(lines), f'no "}}  // namespace {m.group(1)}"'
            out.append((m.group(1), '\n'.join(lines[i:j + 1])))
            i = j + 1
        elif re.match(r'#\s*(if|ifdef|ifndef|else|elif|endif|define|undef|include)', lines[i]):
            j = i
            while lines[j].endswith('\\'):
                j += 1
            out.append((None, '\n'.join(lines[i:j + 1])))
            i = j + 1
        else:
            i += 1
    return out


def main():
    exact = {}
    with open(N / 'natives.csv', encoding='utf-8') as f:
        for r in csv.DictReader(f):
            exact.setdefault((r['address'], r['code'].split('/')[1] if '/' in r['code'] else ''), r['exact'])
    out = ["// clos2-nx: hand-written natives of the library (natives/) for this game's own copies of the same functions.",
           '// Written by tools/clos2_library_natives.py: do not edit; run it again. GPL-3.0; credits: pgr3-nx, pgr4-nx, blur-nx.',
           '#pragma once', '#include "cpu/hot/sdk/katamari_sdk_natives.h"  // SdkOn: the switches', '']
    hand = ["# clos2-nx: hand-written natives. Katamari's taken out (2026-12-22). A line is",
            '#   <address or generated name> [id=<namespace suffix>] [exact=<registers>]',
            '# Written by tools/clos2_library_natives.py: the library natives (natives/) whose original function is this',
            "# game's, instruction for instruction. New ones only from a console profile (docs/optimising-functions.md)."]
    for here, there, regs, what in BASE:
        hand.append(f'{here} id={there}{" exact=" + regs if regs else ""}   # {what}')
    for k, header in enumerate(dict.fromkeys(p[2] for p in PICK)):
        picks = {p[1]: p for p in PICK if p[2] == header}
        text = (N / header).read_text(encoding='utf-8')
        if 'jq012' in header:
            for a, b in SINE.items():
                assert a in text, a
                text = text.replace(a, b)
        bl = blocks(text)
        helpers = sorted({n for n, _ in bl if n and not n.startswith('n_') and n not in ('banjo', 'hand')})
        out.append(f'// ---- natives/{header}')
        body, found = [], set()
        for name, t in bl:
            if name is not None and not name.startswith('n_') and any(
                    x not in picks for x in re.findall(r'\bn_([0-9A-F]{8})::', t)):
                print(f'{header}: a helper block of natives not picked left out ({t.count(chr(10)) + 1} lines)')
                continue
            if name is None or not name.startswith('n_'):
                body.append((name, t))
            elif name[2:] in picks:
                here, _, _, group, what = picks[name[2:]]
                found.add(name[2:])
                t = t.replace(f'namespace {name} {{', f'namespace n_{here} {{  // {what}', 1).replace(
                    f'}}  // namespace {name}', f'}}  // namespace n_{here}')
                t, n = re.subn(r'(inline bool Native\([^{]*\{)', rf'\1 if (!SdkOn({group}u)) [[unlikely]] return false;', t)
                assert n == 1, (name, n)
                # Blur's own switch and run counter for the native (banjo_hand_ids.h): SdkOn above is this port's.
                t = re.sub(r'\n  if \(!On\(kN[0-9A-F]{8}\)\)[^\n]*', '', t)
                t = re.sub(r'\n  s\.Hand\(kN[0-9A-F]{8}, 0\);', '', t)
                body.append((name, t))
        missing = set(picks) - found
        assert not missing, (header, missing)
        inside = False
        for name, t in body:
            if (name is not None) != inside:
                out.append('namespace banjo::hand {' if name is not None else '}  // namespace banjo::hand')
                inside = name is not None
            for h in helpers:
                t = re.sub(rf'\b{h}\b', f'clos2_{h}', t)
            out.append(t)
        if inside:
            out.append('}  // namespace banjo::hand')
        out.append('')
        for there, p in picks.items():
            regs = exact.get((there, header.split('/')[0]), '')
            hand.append(f'{p[0]}{" exact=" + regs.replace(" ", "") if regs else ""}   # {p[4]} (natives/{header}, {there})')
    (HOT / 'sdk' / 'clos2_library_natives.h').write_text('\n'.join(out) + '\n', encoding='utf-8', newline='\n')
    (HOT / 'hand.txt').write_text('\n'.join(hand) + '\n', encoding='utf-8', newline='\n')
    print(f'{len(PICK)} natives in clos2_library_natives.h, {len(PICK) + len(BASE)} lines in hand.txt')


if __name__ == '__main__':
    main()
