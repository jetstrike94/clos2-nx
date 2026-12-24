#!/usr/bin/env python3
"""clos2-nx (2026-12-24, da2-nx's): the hand-written natives of natives/ whose original is this game's function, instruction for
instruction (tools/natives_find.py, "found"), and that hold no address of their own game and call no guest function.

Writes app/src/cpu/hot/sdk/clos2_library_natives.h (each source header's helpers and the chosen natives, the helpers in a
namespace of this port's own, so two ports' helpers of one name do not meet) and app/src/cpu/hot/hand.txt. The
sine's constants are this game's (read from its instructions; SINE below). Switches: katamari_sdk_natives_off's groups
(1 C runtime, 2 maths, 32 Direct3D-side).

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
    ('82958610', '828DAF50', 'pgr4/sdk/pgr4_sdk_crt_natives.h', 0, 'strchr'),
    ('82958D80', '828DB010', 'pgr4/sdk/pgr4_sdk_crt_natives.h', 0, 'strrchr'),
    ('82958410', '828DAF00', 'pgr4/sdk/pgr4_sdk_crt_natives.h', 0, 'strncmp'),
    ('829601E0', '828DB550', 'pgr4/sdk/pgr4_sdk_crt_natives.h', 0, '_stricmp'),
    ('8295EB80', '828DBF18', 'pgr4/sdk/pgr4_sdk_crt_natives.h', 0, 'wcslen'),
    ('82975728', '828F4E30', 'pgr4/sdk/pgr4_sdk_crt_natives.h', 0, 'mbtowc of the C locale'),
    ('8295E328', '828E1A00', 'pgr4/sdk/pgr4_sdk_crt_natives.h', 0, 'control word translation'),
    ('829637A0', '828E59B0', 'pgr4/sdk/pgr4_sdk_crt_natives.h', 0, 'frexp exponent'),
    ('82964060', '828E6218', 'pgr4/sdk/pgr4_sdk_crt_natives.h', 0, 'status word to code'),
    ('82BC4AE0', '828E2C00', 'pgr4/sdk/pgr4_sdk_crt_natives.h', 0, 'memcmp'),
    ('8295F340', '8247B9F0', 'pgr3/sdk/pgr3_sdk_crt_natives.h', 0, 'memchr'),
    ('8295BC30', '82479D88', 'pgr3/sdk/pgr3_sdk_crt_natives.h', 0, '_fpclass'),
    ('82963970', '82486E80', 'pgr3/sdk/pgr3_sdk_crt_natives.h', 0, 'round to nearest even'),
    ('8295B480', '8247A2A0', 'pgr3/sdk/pgr3_sdk_math_natives.h', 1, "pow's integer classifier"),
    ('826A41E0', '826B33B0', 'pgr4/sdk/pgr4_sdk_d3d_natives.h', 5, 'SetLastError'),
    ('826A49B0', '826B2310', 'pgr4/sdk/pgr4_sdk_d3d_natives.h', 5, '128-byte chunk copy, aligned source'),
    ('826A4CD4', '826B2634', 'pgr4/sdk/pgr4_sdk_d3d_natives.h', 5, '128-byte chunk copy, any source'),
    ('826A51A0', '826B2B00', 'pgr4/sdk/pgr4_sdk_d3d_natives.h', 5, '128-byte chunk copy, aligned source, dcbz of the destination'),
    ('826A5530', '826B2E90', 'pgr4/sdk/pgr4_sdk_d3d_natives.h', 5, '128-byte chunk copy, any source, dcbz of the destination'),
    ('826A5A50', '823C7E70', 'pgr3/sdk/pgr3_sdk_d3d_natives.h', 5, '128-byte chunk copy, unaligned source'),
    ('8297CFB8', '823E9A68', 'pgr3/sdk/pgr3_sdk_d3d_natives.h', 5, 'descriptor byte swap'),
    ('829579A8', '82954478', 'blur/blur_hand_natives_jq012.h', 1, 'sine'),
    ('8295E0E0', '82954F28', 'blur/blur_hand_natives_batch2.h', 1, 'exp'),
]
# Natives already in banjo_hand_natives.h: only a line in hand.txt.
BASE = [('82957E60', '82C111C0', 'r3', 'memcpy (the large blocks)'), ('82957470', '827E7A40', '', 'memset'),
        ('82681C00', '821FE108', '', 'SetVertexShaderConstantF (the float constants\' writer)'),
        ('82681CD8', '821FE230', '', 'SetPixelShaderConstantF (the float constants\' writer)')]
# Blur's sine: its table, its 1.0 and its "too large" answer, and where this game has them (829579B4-82957A74).
SINE = {'0x82C40200u': '0x82CCD520u', '0x82005090u': '0x8200DF80u', '0x82C40908u': '0x82CCDC50u'}
# Blur's exp: its table of constants (here 8295E0E0-E0E4: 709.78, -708.40, infinity, 1 / ln 2, ...), and its memo of recent
# arguments (a near-exact option of Blur's, with a counter of its own) left out.
EXP = {'0x82C40350u': '0x82CCDB30u', 'if (blur_nx_exp_memo) {': 'if constexpr (false) {', 'REX_NX_CENSUS(31);': '',
       'REX_NX_CENSUS(32);': ''}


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


CHUNK_FRAME = '''namespace clos2_pgr4_sdk_d3d {
// clos2-nx: the block copies' save slots (r1 - 48: v65, v64, r30, r31; VEC false: r30, r31 alone), for the guard's comparison only.
template <bool VEC, class S>
[[gnu::always_inline]] inline void ChunkFrame(PPCContext& ctx, u8* base, S& s) {
  if constexpr (kGuarded || !std::is_same_v<S, ::banjo::hot::Fast>) {
    const u32 n = VEC ? 48u : 16u, at = ctx.r1.u32 - n;
    if (!Straight(at, n) || !s.Note(at, n)) [[unlikely]] return;
    u8* d = ::banjo::hot::Raw(base, at);
    if constexpr (VEC) {
      for (int i = 0; i < 16; i++) {
        d[i] = ctx.v65.u8[15 - i];
        d[16 + i] = ctx.v64.u8[15 - i];
      }
    }
    const u64 r30 = __builtin_bswap64(ctx.r30.u64), r31 = __builtin_bswap64(ctx.r31.u64);
    std::memcpy(d + n - 16u, &r30, 8);
    std::memcpy(d + n - 8u, &r31, 8);
    ::banjo::hot::Card(base, at, n);
  }
}
}  // namespace clos2_pgr4_sdk_d3d
'''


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
        if 'batch2' in header:
            for a, b in EXP.items():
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
                if here == '829579A8':
                    # The sine's save slots: Blur's original has f30/f31 as locals (0), this game's the registers. The slots
                    # are dead after the return; with the registers' bytes the guard compares every call (2026-12-24).
                    for off, reg in ((16, 'f30'), (24, 'f31')):
                        assert t.count(f'St64(d + {off}, 0);') == 1
                        t = t.replace(f'St64(d + {off}, 0);', f'St64(d + {off}, ctx.{reg}.u64);')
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
    text = '\n'.join(out) + '\n'
    # Three of the block copies save r30/r31 (and two of them v64/v65) below their stack pointer and restore them at the end. The
    # native changes neither the registers nor those bytes, which are dead after the return: only where the guard compares
    # (the PC's build, a guard's form) it leaves the original's bytes, so that every call of it is compared (2026-12-24, verify5).
    first = 'namespace n_826A49B0 {'
    assert text.count(first) == 1
    text = text.replace(first, CHUNK_FRAME + first)
    for here, args, vec in (('826A4CD4', '<false, false>', 'true'), ('826A51A0', '<true, true>', 'false'),
                            ('826A5530', '<true, false>', 'true')):
        i = text.index(f'namespace n_{here} {{')
        call = f'  return clos2_pgr4_sdk_d3d::ChunkCopy{args}(ctx, base, s);\n'
        j = text.index(call, i)
        assert j < text.index(f'}}  // namespace n_{here}', i), here
        text = (text[:j] + f'  if (!clos2_pgr4_sdk_d3d::ChunkCopy{args}(ctx, base, s)) [[unlikely]] return false;\n'
                f'  clos2_pgr4_sdk_d3d::ChunkFrame<{vec}>(ctx, base, s);\n  return true;\n' + text[j + len(call):])
    (HOT / 'sdk' / 'clos2_library_natives.h').write_text(text, encoding='utf-8', newline='\n')
    (HOT / 'hand.txt').write_text('\n'.join(hand) + '\n', encoding='utf-8', newline='\n')
    # A native has a hook of its own only by a line in localized.txt; without it, only its callers' copies use it and every
    # other caller runs the generated code (tools/localize_native.py's warning; found 2026-12-24: memcpy's 632 of 674 callers).
    local = ['# clos2-nx: the localized native copies (tools/localize_native.py --list). Katamari\'s taken out (2026-12-24).',
             '# A line is "<address> [options] <what>". Written by tools/clos2_library_natives.py: the hand-written natives of',
             '# hand.txt, each with a hook of its own. The machine copies are in localized_bulk.txt.']
    for line in hand:
        if not line.startswith('#'):
            local.append(f'{line.split()[0]} {line.split("#", 1)[1].strip()} (hand-written native)')
    (HOT / 'localized.txt').write_text('\n'.join(local) + '\n', encoding='utf-8', newline='\n')
    print(f'{len(PICK)} natives in clos2_library_natives.h, {len(PICK) + len(BASE)} lines in hand.txt')


if __name__ == '__main__':
    main()
