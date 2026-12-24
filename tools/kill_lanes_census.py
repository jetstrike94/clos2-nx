"""clos2-nx (2026-12-24): which of the game's shaders use a vector kill (KILLE / KILLGT / KILLGE / KILLNE) whose operands have more lanes
than the translator compared without DMC_RECOMP_KILL_LANES (the lanes of the write mask, one for a kill that writes nothing), and
which use DST. Reads the containers of app/shaders (game data) with their microcode; prints the count and the names.

  python tools/kill_lanes_census.py [folder] [--names]
"""
import pathlib
import struct
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
args = [a for a in sys.argv[1:] if not a.startswith('--')]
folder = pathlib.Path(args[0]) if args else ROOT / 'app' / 'shaders'
KILLS = {24: 'KILLE', 25: 'KILLGT', 26: 'KILLGE', 27: 'KILLNE'}


def alu(words):
    """(vector opcode, vector write mask, the three swizzles) of an ALU instruction."""
    w0, w1, w2 = words
    return (w2 >> 24) & 31, (w0 >> 16) & 15, [(w1 >> 16) & 255, (w1 >> 8) & 255, w1 & 255]


def lanes(swizzle):
    return [(((swizzle >> (2 * i)) & 3) + i) & 3 for i in range(4)]


def ucode(data):
    """The microcode words of a shader container (0x102A1100 / 01): virtual size, physical size, ... (XenosRecomp's shader.h)."""
    virtual = struct.unpack_from('>I', data, 4)[0]
    offset, size = struct.unpack_from('>2I', data, struct.unpack_from('>I', data, 24)[0])  # the Shader header: physicalOffset, size
    return struct.unpack_from('>%dI' % (size // 4), data, virtual + offset)


found, dst, per = {}, [], {}
for f in sorted(folder.glob('*.bin')):
    data = f.read_bytes()
    try:
        w = ucode(data)
    except struct.error:
        print('unreadable', f.name)
        continue
    # the control flow: pairs of 48-bit instructions, until the first instruction's address
    n, end, i = [], None, 0
    while end is None or i < end:
        a, b, c = w[i], w[i + 1], w[i + 2]
        for lo, hi in ((a, b & 0xFFFF), ((b >> 16) | (c & 0xFFFF) << 16, c >> 16)):
            op = hi >> 12
            if op in (1, 2, 3, 4, 5, 6, 13, 14):  # the exec forms
                address, count, sequence = lo & 0xFFF, (lo >> 12) & 7, (lo >> 16) & 0xFFF
                if count:
                    end = address * 3 if end is None else min(end, address * 3)
                n += [(address + k, (sequence >> (2 * k)) & 1) for k in range(count)]
        i += 3
        if i > 3000:
            break
    for address, fetch in n:
        if fetch or address * 3 + 3 > len(w):
            continue
        op, mask, swz = alu(w[address * 3:address * 3 + 3])
        if op in KILLS:
            used = [k for k in range(4) if mask >> k & 1] or [0]
            two = [tuple(lanes(s)) for s in swz[:2]]
            pairs = {(two[0][k], two[1][k]) for k in range(4)}
            if len(pairs) > len({(two[0][k], two[1][k]) for k in used}):
                found.setdefault(f.stem, []).append(KILLS[op])
        elif op == 28:
            dst.append(f.stem)
print(len(found), 'shaders with a vector kill that lost lanes;', len(set(dst)), 'with DST; of', len(list(folder.glob('*.bin'))))
if '--names' in sys.argv:
    for name, ops in found.items():
        print(name, *ops)
