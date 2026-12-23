#!/usr/bin/env python3
"""clos2-nx (2026-12-24): a memory search in a running PC test (this port's renut.exe only), to keep a tutorial fight from ending a
long test run: find a float of the game's (the health) by how it changes, then hold it.

  python tools/pc_mem.py PID base                      the guest memory's host address and its committed size
  python tools/pc_mem.py PID snap LO HI                start: every big-endian float between LO and HI
  python tools/pc_mem.py PID lt|le|gt|eq|ne               keep those that are now less / greater / equal / not equal to the last look
  python tools/pc_mem.py PID near V EPS                keep those within EPS of V
  python tools/pc_mem.py PID show [n]
  python tools/pc_mem.py PID health                    the addresses that look like Dracula's health
  python tools/pc_mem.py PID set ADDR VALUE            one float (guest address, hex)
  python tools/pc_mem.py PID hold ADDR VALUE SECONDS   the same 20 times a second
The state between calls is out/pc_mem_PID.npz. Nothing of this is in the port.
"""
import ctypes as C
import ctypes.wintypes as W
import pathlib
import sys
import time

import numpy as np

R = pathlib.Path(__file__).resolve().parent.parent
K = C.WinDLL('kernel32', use_last_error=True)


class MBI(C.Structure):
    _fields_ = [('Base', C.c_uint64), ('AllocBase', C.c_uint64), ('AllocProt', W.DWORD), ('Part', W.WORD), ('Size', C.c_uint64),
                ('State', W.DWORD), ('Protect', W.DWORD), ('Type', W.DWORD)]


K.OpenProcess.restype = W.HANDLE
K.VirtualQueryEx.argtypes = [W.HANDLE, C.c_uint64, C.POINTER(MBI), C.c_size_t]
K.ReadProcessMemory.argtypes = [W.HANDLE, C.c_uint64, C.c_void_p, C.c_size_t, C.POINTER(C.c_size_t)]
K.WriteProcessMemory.argtypes = [W.HANDLE, C.c_uint64, C.c_void_p, C.c_size_t, C.POINTER(C.c_size_t)]
K.QueryFullProcessImageNameW.argtypes = [W.HANDLE, W.DWORD, C.c_wchar_p, C.POINTER(W.DWORD)]


def regions(h, lo=0, hi=1 << 47):
    a, m = lo, MBI()
    while a < hi and K.VirtualQueryEx(h, a, C.byref(m), C.sizeof(m)):
        yield m.Base, m.Size, m.State, m.Protect, m.Type
        a = m.Base + m.Size


def read(h, a, n):
    b, g = np.empty(n, np.uint8), C.c_size_t()
    ok = K.ReadProcessMemory(h, a, b.ctypes.data, n, C.byref(g))
    return b if ok and g.value == n else None


def main():
    pid, cmd, a = int(sys.argv[1]), sys.argv[2], sys.argv[3:]
    h = K.OpenProcess(0x0438 | 0x1000, False, pid)  # query, read, write
    name, n = C.create_unicode_buffer(1024), W.DWORD(1024)
    K.QueryFullProcessImageNameW(h, 0, name, C.byref(n))
    assert 'clos2-nx' in name.value and name.value.endswith('renut.exe'), name.value
    # The image is at guest 82000000: the first page of the executable's header copy, "MZ" there.
    base = None
    for b in (0x100000000, 0x200000000, 0x400000000, 0x800000000):
        x = read(h, b + 0x82000000, 2)
        if x is not None and bytes(x) == b'MZ':
            base = b
            break
    assert base is not None, 'guest memory not found'
    live = [(b, s) for b, s, st, pr, _ in regions(h, base + 0x10000, base + 0xA0000000)
            if st == 0x1000 and pr & 0xCC and not (0x82000000 <= b - base < 0x83000000)]
    if cmd == 'base':
        print(hex(base), len(live), 'regions', sum(s for _, s in live) >> 20, 'MB')
        return
    state = R / 'out' / f'pc_mem_{pid}.npz'

    def floats(addrs):
        out = np.full(len(addrs), np.nan, np.float32)
        page = addrs >> 16
        for p in np.unique(page):
            i = np.nonzero(page == p)[0]
            b = read(h, base + (int(p) << 16), 65536)
            if b is None:
                continue
            out[i] = b.view('>f4')[(addrs[i] & 0xFFFF) >> 2]
        return out

    if cmd == 'snap':
        lo, hi = float(a[0]), float(a[1])
        A, V = [], []
        for b, s in live:
            for o in range(0, s, 1 << 24):
                x = read(h, b + o, min(1 << 24, s - o))
                if x is None:
                    continue
                f = x.view('>f4').astype(np.float32)
                with np.errstate(invalid='ignore'):
                    i = np.nonzero((f >= lo) & (f <= hi))[0]
                A.append(i.astype(np.int64) * 4 + (b + o - base))
                V.append(f[i])
        A, V = np.concatenate(A), np.concatenate(V)
        np.savez(state, A=A, V=V)
        print(len(A), 'floats')
        return
    if cmd == 'health':
        # Dracula's health v (200 at most at the start) shows in the HUD as the fraction v / 200 and a bar 127.5 of it long.
        A, V = [], []
        for b, s in live:
            for o in range(0, s, 1 << 24):
                x = read(h, b + o, min(1 << 24, s - o))
                if x is not None:
                    f = x.view('>f4').astype(np.float32)
                    with np.errstate(invalid='ignore'):
                        i = np.nonzero((f > 0.001) & (f <= 200))[0]
                    A.append(i.astype(np.int64) * 4 + (b + o - base))
                    V.append(f[i])
        A, V = np.concatenate(A), np.concatenate(V)
        order = np.argsort(A)
        A, V = A[order], V[order]
        # Two copies of the bar's length close to each other, the fraction near them, the value anywhere.
        o2 = np.lexsort((A, V))
        same = np.nonzero((V[o2][1:] == V[o2][:-1]) & (A[o2][1:] - A[o2][:-1] < 0x4000) & (V[o2][1:] > 0.5) & (V[o2][1:] < 127.4))[0]
        bar = o2[same]
        by = np.argsort(V)
        SV, SA = V[by], A[by]

        def around(x):
            return SA[np.searchsorted(SV, x * 0.999999):np.searchsorted(SV, x * 1.000001, 'right')]
        seen = set()
        for q in bar:
            fr = V[q] / 127.5
            fa, va = around(fr), around(fr * 200)
            fa = fa[np.abs(fa - A[q]) < 0x20000]
            if 0 < len(fa) < 6 and 0 < len(va) < 12 and fr * 200 not in seen:
                seen.add(fr * 200)
                print(f'{fr * 200:.3f}: value at', ' '.join(f'{x:08X}' for x in va[:12]), '| fraction', ' '.join(f'{x:08X}' for x in fa[:6]),
                      f'| bar {A[q]:08X}')
        return
    if cmd in ('set', 'hold'):
        adr = [int(x, 16) for x in a[0].split(',')]
        v = np.array([float(a[1])], '>f4')
        end = time.time() + (float(a[2]) if cmd == 'hold' else 0)
        g = C.c_size_t()
        while True:
            for x in adr:
                K.WriteProcessMemory(h, base + x, v.ctypes.data, 4, C.byref(g))
            if time.time() >= end:
                return
            time.sleep(0.05)
    d = np.load(state)
    A, V = d['A'], d['V']
    now = floats(A)
    if cmd == 'show':
        for x, o, v in list(zip(A, V, now))[:int(a[0]) if a else 40]:
            print(f'{x:08X} {o:.4f} -> {v:.4f}')
        print(len(A))
        return
    with np.errstate(invalid='ignore'):
        keep = {'lt': now < V, 'le': now <= V, 'gt': now > V, 'eq': now == V, 'ne': (now != V) & (now == now),
                'near': np.abs(now - (float(a[0]) if a else 0)) <= (float(a[1]) if len(a) > 1 else 0)}[cmd]
    A, V = A[keep], now[keep]
    np.savez(state, A=A, V=V)
    print(len(A), 'left', [f'{x:08X}={v:.3f}' for x, v in list(zip(A, V))[:12]])


if __name__ == '__main__':
    main()
