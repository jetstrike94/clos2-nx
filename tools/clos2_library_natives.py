#!/usr/bin/env python3
"""clos2-nx (2026-12-24, da2-nx's): the hand-written natives of natives/ whose original is this game's function, instruction for
instruction (tools/natives_find.py, "found"), and that hold no address of their own game and call no guest function.

Writes app/src/cpu/hot/sdk/clos2_library_natives.h (each source header's helpers and the chosen natives, the helpers in a
namespace of this port's own, so two ports' helpers of one name do not meet) and app/src/cpu/hot/hand.txt.  Switches: katamari_sdk_natives_off's groups
(1 C runtime, 2 maths, 32 Direct3D-side).

  python tools/clos2_library_natives.py [the base's natives folder: this repository does not carry it]
"""
import csv
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
N = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / 'natives'
HOT = ROOT / 'app' / 'src' / 'cpu' / 'hot'
# here -> (the native, its header, the switch's group, what it is, what it does otherwise and what it costs)
# The costs: Cortex-A57 cycles a call, tools/native_bench/cycles.py on made-up calls of many lengths (2026-12-29): the native against
# the machine copy of the same function. What takes more than 80 % of the copy, or has no loop and under 45 instructions, is out:
# mbtowc, the control word's and status word's translations, frexp's exponent, round to nearest even, pow's classifier, SetLastError (no
# loop); strncmp 81 %, sine 93 %, memchr 99 %, _fpclass 100 %, exp 101 %, wcslen 125 %, the descriptor's byte swap 150 %, memcmp 363 %.
PICK = [
    ('82958610', '828DAF50', 'pgr4/sdk/pgr4_sdk_crt_natives.h', 0, 'strchr',
     'a byte a turn as the original, but plain compares: no condition registers kept, two registers written at the end; 30 cycles against 42 (71 %)'),
    ('82958D80', '828DB010', 'pgr4/sdk/pgr4_sdk_crt_natives.h', 0, 'strrchr',
     'a byte a turn as the original, but plain compares and one register written at the end; 42 cycles against 54 (78 %)'),
    ('829601E0', '828DB550', 'pgr4/sdk/pgr4_sdk_crt_natives.h', 0, '_stricmp',
     'a byte a turn as the original; plain compares, one register written at the end; 92 cycles against 120 (77 %)'),
    ('826A49B0', '826B2310', 'pgr4/sdk/pgr4_sdk_d3d_natives.h', 5, '128-byte chunk copy, aligned source',
     'one memcpy of the whole length and one card mark, for eight swapped loads and stores a chunk; 387 cycles against 1,104 (35 %)'),
    ('826A4CD4', '826B2634', 'pgr4/sdk/pgr4_sdk_d3d_natives.h', 5, '128-byte chunk copy, any source',
     'as 826A49B0: one memcpy from the bytes as they lie, for aligned loads and a permute of each pair; 387 cycles against 1,294 (30 %)'),
    ('826A51A0', '826B2B00', 'pgr4/sdk/pgr4_sdk_d3d_natives.h', 5, '128-byte chunk copy, aligned source, dcbz of the destination',
     'as 826A49B0; the lines are not zeroed before they are written whole; 624 cycles against 1,905 (33 %)'),
    ('826A5530', '826B2E90', 'pgr4/sdk/pgr4_sdk_d3d_natives.h', 5, '128-byte chunk copy, any source, dcbz of the destination',
     'as 826A4CD4; the lines are not zeroed before they are written whole; 624 cycles against 2,216 (28 %)'),
    ('826A5A50', '823C7E70', 'pgr3/sdk/pgr3_sdk_d3d_natives.h', 5, '128-byte chunk copy, unaligned source',
     'one memmove of the whole chunks and one card mark, then the registers as the loop leaves them; 218 cycles against 355 (61 %)'),
]
# Natives already in banjo_hand_natives.h: only a line in hand.txt.
BASE = [('82957E60', '82C111C0', 'r3', 'memcpy (the large blocks): up to 128 bytes by 16-byte pieces that overlap, above that RexCopyUp, for loops of bytes, words and lines; 76 cycles against 440 (17 %)'),
        ('82957470', '827E7A40', '', 'memset: up to 64 bytes by pieces that overlap, above that RexFillUp, for loops of bytes, words and lines; 14 cycles against 26 to 32 at 16 to 64 bytes, 71 against 79 over all lengths to 4 KB'),
        ('82681C00', '821FE108', '', 'SetVertexShaderConstantF (the float constants\' writer): 16 bytes at a time without swaps (above eight constants RexCopyUp), one card mark; 62 cycles against 138 (45 %)'),
        ('82681CD8', '821FE230', '', 'SetPixelShaderConstantF (the float constants\' writer): as the vertex shader\'s; 63 cycles against 138 (45 %)')]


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
                here, _, _, group, what, why = picks[name[2:]]
                found.add(name[2:])
                t = t.replace(f'namespace {name} {{', f'namespace n_{here} {{  // {what}: {why}', 1).replace(
                    f'}}  // namespace {name}', f'}}  // namespace n_{here}')
                t, n = re.subn(r'(inline bool Native\([^{]*\{)', rf'\1 if (!SdkOn({group}u)) [[unlikely]] return false;', t)
                assert n == 1, (name, n)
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
            hand.append(f'{p[0]}{" exact=" + regs.replace(" ", "") if regs else ""}   # {p[4]} (natives/{header}, {there}): {p[5]}')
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
