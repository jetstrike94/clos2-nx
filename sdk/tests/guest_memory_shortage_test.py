"""Builds and runs guest_memory_shortage_test.cpp on the PC. With --old REV it uses that commit's guest_memory_switch.cpp."""
import pathlib, subprocess, sys, tempfile, shutil
root = pathlib.Path(__file__).resolve().parents[2]
core = root / 'sdk/src/core'
old = sys.argv[sys.argv.index('--old') + 1] if '--old' in sys.argv else None
def text(name):
    if old:
        return subprocess.run(['git', 'show', f'{old}:sdk/src/core/{name}'], cwd=root, capture_output=True, check=True).stdout.decode('utf-8')
    return (core / name).read_text('utf-8')
src = text('guest_memory_switch.cpp')
cut = src.index('#if defined(__SWITCH__)') + len('#if defined(__SWITCH__)')
end = src.index('}  // extern "C"') + len('}  // extern "C"')
src = src[cut:end].replace('#include <switch.h>', '').replace('#include <malloc.h>', '')
hdr = text('guest_memory_switch.h').replace('#if defined(__SWITCH__)', '#if 1').replace('#ifdef __SWITCH__', '#if 1')
cxx = shutil.which('clang++') or r'C:\Program Files\LLVM\bin\clang++.exe'
if '--cxx' in sys.argv: cxx = sys.argv[sys.argv.index('--cxx') + 1]
with tempfile.TemporaryDirectory() as t:
    t = pathlib.Path(t)
    (t / 'guest_memory_cut.inc').write_text(src, 'utf-8')
    (t / 'guest_memory_switch.h').write_text(hdr, 'utf-8')
    exe = t / 'test.exe'
    subprocess.run([cxx, '-std=c++20', '-O1', '-w', f'-I{t}', *(['-DOLD_CODE'] if old else []), str(pathlib.Path(__file__).with_suffix('.cpp')), '-o', str(exe)], check=True)
    sys.exit(subprocess.run([str(exe)]).returncode)
