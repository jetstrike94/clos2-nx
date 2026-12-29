#!/usr/bin/env python3
"""dmc4-nx (2026-12-18): the emulator's NRO from the Switch build's own objects, without touching that build.

Stock Ryujinx 1.4.0 runs an NRO without a loader and refuses the pseudo-handle in svcMapProcessCodeMemory,
svcSetProcessMemoryPermission and svcMapProcessMemory (0xE401): the guest memory window needs REX_GM_SELF_HANDLE (port
832), a compile-time key. This compiles guest_memory_switch.cpp with the key, puts it first on the link line
(--allow-multiple-definition is the build's own) and makes app/out/switch-emu/renut.nro. The console's NRO is unchanged.

  python tools/relink_emu.py [--from switch] [--to switch-emu] [-n]
"""
import os, re, shlex, struct, subprocess, sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
arg = lambda k, d: sys.argv[sys.argv.index(k) + 1] if k in sys.argv else d
SRC = os.path.join(ROOT, 'app', 'out', arg('--from', 'switch'))
DST = os.path.join(ROOT, 'app', 'out', arg('--to', 'switch-emu'))
DRY = '-n' in sys.argv
# unit -> its key, its object. dmc4-nx (2026-12-18): input_system.cpp too, for input_live_file (a pad driven by hand).
UNITS = {'guest_memory_switch.cpp': ('-DREX_GM_SELF_HANDLE=1', 'guest_memory_self_handle.o'),
         'input_system.cpp': ('-DREX_INPUT_LIVE=1', 'input_system_live.o'),
         # clos2-nx (2026-12-25): the menus' pad too (tools/play.py ui)
         'window_switch.cpp': ('-DREX_INPUT_LIVE=1', 'window_switch_live.o')}


def edges(path):
    """(outputs, rule, inputs, variables) of every build statement; $-escapes undone in paths."""
    text = open(path, encoding='utf-8').read().replace('$\n', '')
    for m in re.finditer(r'^build (.+?)\n((?:  .*\n)*)', text, re.M):
        head = m.group(1).replace('$:', '\0')
        outs, _, rest = head.partition(':')
        rest = rest.split(' || ')[0].split(' | ')[0]
        un = lambda s: [x.replace('\1', ' ').replace('\0', ':') for x in s.replace('$ ', '\1').split()]
        rest = un(rest)
        var = dict(re.findall(r'^  (\w+) = (.*)$', m.group(2), re.M))
        yield un(outs.split(' | ')[0]), rest[0], rest[1:], {k: v.replace('$:', ':').replace('$ ', ' ').replace('$$', '$') for k, v in var.items()}


def run(cmd):
    if DRY:
        print(' '.join(cmd)[:1500]); return
    r = subprocess.run(cmd, cwd=SRC, capture_output=True, text=True)
    if r.returncode:
        sys.exit(f'failed ({r.returncode}): {" ".join(cmd)[:300]}\n{r.stdout[-3000:]}{r.stderr[-3000:]}')


units, link = {}, None
for outs, rule, ins, var in edges(os.path.join(SRC, 'build.ninja')):
    if rule.startswith('CXX_COMPILER'):
        for u in UNITS:
            if any(i.endswith('/' + u) for i in ins): units.setdefault(u, (outs, ins, var))
    if outs[0] == 'renut' and rule.startswith('CXX_EXECUTABLE_LINKER'):
        link = (outs, ins, var)
assert len(units) == len(UNITS) and link, 'the compile or the link statement is not in build.ninja'
cache = open(os.path.join(SRC, 'CMakeCache.txt'), encoding='utf-8').read()
CXX = re.search(r'^CMAKE_CXX_COMPILER:\w+=(.*)$', cache, re.M).group(1)
split = lambda s: shlex.split(s.replace('\\', '/'), posix=True)
os.makedirs(DST, exist_ok=True)
p = lambda n: os.path.join(DST, n).replace('\\', '/')
# a define's value keeps its quotes: \" in the ninja file is the shell's escape, so no slash change there
keep = lambda s: shlex.split(s, posix=True)
for u, (outs, ins, v) in units.items():
    run([CXX] + keep(v.get('DEFINES', '')) + keep(v.get('INCLUDES', '')) + keep(v.get('FLAGS', '')) +
        [UNITS[u][0], '-c', [i for i in ins if i.endswith('/' + u)][0], '-o', p(UNITS[u][1])])
# clos2-nx (2026-12-29): Ryujinx reads a thread's name through the word at 0x1A8 of its thread-local storage (Nintendo's own layout) whenever the
# thread waits on a service. Behind the sync that word was a variable of ours: an invalid read, whose report asks for the name again, until
# Ryujinx's stack was full ("Stack overflow.", GetThreadName; the program stands still at its start). The first 1 KB is kept zero here. The
# console reads nothing there.
if not DRY:
    open(p('emu_tls_pad.cpp'), 'w').write('extern "C" { __attribute__((used, section(".tdata"), aligned(16))) __thread char rex_emu_tls_pad[0x400] = {0}; }\n')
run([CXX] + split(link[2].get('FLAGS', '')) + ['-c', p('emu_tls_pad.cpp'), '-o', p('emu_tls_pad.o')])
v = link[2]
objs = [i for i in link[1] if i.endswith(('.obj', '.o'))]
flags = split(v.get('LINK_FLAGS', ''))
maps = [f for f in flags if '-Map' in f]
flags = [f for f in flags if f not in maps]
rsp = p('renut.rsp')
open(rsp, 'w', newline='\n').write('\n'.join(o.replace('\\', '/') for o in objs + split(v.get('LINK_LIBRARIES', ''))))
# the unit comes before the flags: they hold --whole-archive with the library's own copy, and the first definition wins
run([CXX] + split(v.get('FLAGS', '')) + [p('emu_tls_pad.o'), '-Wl,-u,rex_emu_tls_pad'] + [p(o) for _, o in UNITS.values()] + flags + split(v.get('LINK_PATH', '')) + ['@' + rsp, '-o', p('renut')])
DKP = 'C:/devkitPro'
run([DKP + '/devkitA64/bin/aarch64-none-elf-strip.exe', '--strip-all', '-o', p('renut.stripped.elf'), p('renut')])
# clos2-nx (2026-12-25): GCC 16's unwinder has `mrs xN, gcspr_el0` behind a chkfeat test that no Switch passes; Ryujinx translates it all the
# same and stops at a register it does not know ("Unknown MRS 0xD53B2521"), so every C++ exception ended the run. Here it reads 0.
if not DRY:
    elf = bytearray(open(p('renut.stripped.elf'), 'rb').read())
    shoff, = struct.unpack_from('<Q', elf, 0x28)
    shentsize, shnum = struct.unpack_from('<HH', elf, 0x3A)
    patched = 0
    for k in range(shnum):
        _, kind, sflags, _, off, size = struct.unpack_from('<IIQQQQ', elf, shoff + k * shentsize)
        if kind != 1 or not sflags & 4:  # SHT_PROGBITS, SHF_EXECINSTR
            continue
        at = elf.find(b'\x25\x3b\xd5', off, off + size)
        while at >= 0:
            word, = struct.unpack_from('<I', elf, at - 1)
            if (at - 1 - off) % 4 == 0 and word & 0xFFFFFFE0 == 0xD53B2520:
                struct.pack_into('<I', elf, at - 1, 0xD2800000 | word & 31)  # mov xN, #0
                patched += 1
            at = elf.find(b'\x25\x3b\xd5', at + 1, off + size)
    open(p('renut.stripped.elf'), 'wb').write(elf)
    print(f'{patched} reads of gcspr_el0 made 0 for the emulator')
run([DKP + '/tools/bin/elf2nro.exe', p('renut.stripped.elf'), p('renut.nro'), '--nacp=' + os.path.join(SRC, 'renut.nacp').replace('\\', '/'),
     '--icon=' + os.path.join(ROOT, 'tools', 'switch', 'icon', 'clos2_icon.jpg').replace('\\', '/')])
if not DRY:
    names = subprocess.run([DKP + '/devkitA64/bin/aarch64-none-elf-nm.exe', p('renut')], capture_output=True, text=True).stdout
    if 'SelfHandleServerMain' not in names:
        sys.exit('the self-handle unit is not in the linked program')
    print(f'{len(objs)} objects + {len(units)} emulator units -> {p("renut.nro")} ({os.path.getsize(p("renut.nro")):,} bytes)')
