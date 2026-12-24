#!/usr/bin/env python3
"""da2-nx (2026-12-22; from dmc4-nx's out/live.py and hand.py): this port played by hand, a short step at a time.

  play.py start <run> <seconds> [--key=value ...]   the PC program with a pad driven by out/live_pad.txt (run it in the
                                                    background); its log and pictures go to out/pc_runs/<run>
  play.py do "<buttons>:<seconds> ..." [n]          the pad held like that for that long, step by step; then the last n
                                                    pictures (one every 2 s) side by side in out/live.png
  play.py sheet [n]                                 the pictures alone
  play.py ui "<buttons>:<seconds> ..." [n]          the emulator only: the same for the menus drawn by the port (the Switch's own
                                                    buttons: A B X Y L R ZL ZR PLUS MINUS UP DOWN LEFT RIGHT); "MENU" the six
                                                    that open the game menu, whose picture is the screen's, not the captures'
Buttons: A B X Y LB RB LT RT START BACK UP DOWN LEFT RIGHT joined by +; the left stick < > ^ v, the camera ( ) [ ] (left,
right, up, down); "-" is nothing. clos2-nx (2026-12-24): renut_vsync off, because with the
PC's screen asleep every present takes 500 ms (3.8 fps).
 DA2_SD=<the emulator SD's da2-nx folder>: the emulator's pad and pictures instead.
"""
import os
import pathlib
import shutil
import subprocess
import sys
import time

R = pathlib.Path(__file__).resolve().parent.parent
SD = os.environ.get('DA2_SD')
PC = R / 'app' / 'out' / os.environ.get('DA2_PC', 'pc')  # DA2_PC=pc_miss: another PC build folder
PAD = pathlib.Path(SD) / 'live_pad.txt' if SD else R / 'out' / f"live_pad{'_' + os.environ['DA2_PC'] if 'DA2_PC' in os.environ else ''}.txt"  # one pad a PC folder
CAP = pathlib.Path(SD) / 'capturas' if SD else PC / 'capturas'
BITS = dict(UP=1, DOWN=2, LEFT=4, RIGHT=8, START=0x10, BACK=0x20, LS=0x40, RS=0x80, LB=0x100, RB=0x200, A=0x1000, B=0x2000,
            X=0x4000, Y=0x8000)
STICK = {'<': (0, -32767), '>': (0, 32767), '^': (1, 32767), 'v': (1, -32767),
         '(': (2, -20000), ')': (2, 20000), '[': (3, 20000), ']': (3, -20000)}


def pad(state=''):
    bits, axes, triggers = 0, [0, 0, 0, 0], [0, 0]
    for part in filter(None, state.split('+')):
        if part in BITS:
            bits |= BITS[part]
        elif part in ('LT', 'RT'):
            triggers[part == 'RT'] = 255
        else:
            for c in part:
                axis, value = STICK[c]
                axes[axis] = value
    new = PAD.with_suffix('.new')
    new.write_text(f'{bits:X} ' + ' '.join(map(str, axes + triggers)))
    for _ in range(100):
        try:
            os.replace(new, PAD)
            return
        except PermissionError:
            time.sleep(0.005)


HID = dict(A=1, B=2, X=4, Y=8, L=0x40, R=0x80, ZL=0x100, ZR=0x200, PLUS=0x400, MINUS=0x800, LEFT=0x1000, UP=0x2000, RIGHT=0x4000,
           DOWN=0x8000, MENU=0xCF)


def ui(state=''):
    (PAD.parent / (PAD.name + '.ui')).write_text(f"{sum(HID[p] for p in state.split('+') if p):X}\n")


def sheet(n):
    from PIL import Image
    files = sorted(CAP.glob('*.png'), key=lambda p: p.stat().st_mtime)[-n - 1:-1]
    cols = min(3, max(1, len(files)))
    out = Image.new('RGB', (cols * 640, 361 * ((len(files) + cols - 1) // cols or 1)))
    for i, f in enumerate(files):
        out.paste(Image.open(f).convert('RGB').resize((639, 360)), ((i % cols) * 640, (i // cols) * 361))
    out.save(R / 'out' / (f"live_{os.environ['DA2_PC']}.png" if 'DA2_PC' in os.environ else 'live.png'))
    print([f.name for f in files])


def start(name, seconds, extra):
    folder = R / 'out' / 'pc_runs' / name
    folder.mkdir(parents=True, exist_ok=True)
    log = folder / f'{name}.log'
    for f in list(CAP.glob('*.png')) + [log]:
        f.unlink(missing_ok=True)
    pad()
    given = {a.split('=')[0] for a in extra}
    keys = ['--audio_mute=true', '--window_start_minimized=false', '--fullscreen=false', '--log_file_writer=false',
            f'--user_data_root={R / "out" / "pc_user"}', '--renut_gpu_backend=vulkan', '--renut_vsync=false', '--nfsmw_captura_cada_s=2',
            '--nfsmw_captura_max=1000', '--input_script=99999:A', f'--game_data_root={R.parent / "game"}',
            f'--update_data_root={R.parent / "update"}']
    args = [str(PC / 'renut.exe'), f'--log_file={log}', f'--input_live_file={PAD}',
            *[k for k in keys if k.split('=')[0] not in given], *extra]
    p = subprocess.Popen(args, cwd=PC, stdout=open(folder / 'stdout.txt', 'w'),
                         stderr=open(folder / 'stderr.txt', 'w'))
    print('pid', p.pid, flush=True)
    try:
        p.wait(seconds)
    except subprocess.TimeoutExpired:
        p.kill()
        p.wait()
    print('over, exit code', p.returncode, hex(p.returncode & 0xFFFFFFFF))
    for f in CAP.glob('*.png'):
        shutil.move(f, folder / f.name)


if __name__ == '__main__':
    what = sys.argv[1]
    if what == 'start':
        start(sys.argv[2], float(sys.argv[3]), sys.argv[4:])
    elif what == 'ui':
        try:
            for step in sys.argv[2].split():
                state, seconds = step.rsplit(':', 1)
                ui('' if state == '-' else state)
                time.sleep(float(seconds))
        finally:
            ui()
        if len(sys.argv) > 3:
            sheet(int(sys.argv[3]))
    elif what == 'do':
        try:
            for step in sys.argv[2].split():
                state, seconds = step.rsplit(':', 1)
                pad('' if state == '-' else state)
                time.sleep(float(seconds))
        finally:
            pad()
        if len(sys.argv) > 3:
            sheet(int(sys.argv[3]))
    elif what == 'sheet':
        sheet(int(sys.argv[2]) if len(sys.argv) > 2 else 6)
