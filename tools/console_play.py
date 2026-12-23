#!/usr/bin/env python3
"""clos2-nx (2026-12-23): this port played by hand on the console, a short step at a time (tools/play.py's steps, sent
through the base's tools/switch_remote.py: sys-botbase presses and screenshots; the card is not touched).

  console_play.py --base <base>/tools --host IP --title HEX [--every S] [--switch] OUT_PREFIX "<buttons>:<seconds> ..."

Nothing is pressed unless the running title is --title; it is asked again before each step that presses something, and
everything is released at the end. Started from the homebrew menu the game has the menu's own title, so look at the
picture before the next steps. Buttons are the Xbox pad's (the port's by-position layout: Xbox A = the Switch's B);
--switch: the Switch's own names (A B X Y L R ZL ZR PLUS MINUS HOME DUP DDOWN DLEFT DRIGHT). The left stick < > ^ v, the
camera ( ) [ ]; joined by +; "-" is nothing. Pictures: OUT_PREFIX_00.jpg ... one at the end, and one every --every
seconds of waiting (each stalls the game about 250 ms: none while a scene is measured).
"""
import argparse
import sys
import time

XBOX = dict(A='B', B='A', X='Y', Y='X', LB='L', RB='R', LT='ZL', RT='ZR', START='PLUS', BACK='MINUS', UP='DUP',
            DOWN='DDOWN', LEFT='DLEFT', RIGHT='DRIGHT', LS='LSTICK', RS='RSTICK')
STICK = {'<': ('LEFT', -32767, 0), '>': ('LEFT', 32767, 0), '^': ('LEFT', 0, 32767), 'v': ('LEFT', 0, -32767),
         '(': ('RIGHT', -20000, 0), ')': ('RIGHT', 20000, 0), '[': ('RIGHT', 0, 20000), ']': ('RIGHT', 0, -20000)}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--base', required=True)
    ap.add_argument('--host', required=True)
    ap.add_argument('--title', required=True)
    ap.add_argument('--every', type=float, default=0.0)
    ap.add_argument('--switch', action='store_true')
    ap.add_argument('out')
    ap.add_argument('steps')
    a = ap.parse_args()
    sys.path.insert(0, a.base)
    import switch_remote as sr
    names = {b: b for b in sr.BUTTONS} if a.switch else XBOX

    steps = []  # all of it read before anything is sent
    for s in a.steps.split():
        what, _, secs = s.rpartition(':')
        buttons, sticks = [], {}
        for part in what.split('+'):
            if part in ('-', ''):
                continue
            if part in names:
                buttons.append(names[part])
            elif all(c in STICK for c in part):
                for c in part:
                    side, x, y = STICK[c]
                    ox, oy = sticks.get(side, (0, 0))
                    sticks[side] = (ox + x, oy + y)
            else:
                sys.exit('no such button: %s (nothing pressed)' % part)
        steps.append((s, buttons, sticks, float(secs)))

    bot = sr.Bot(a.host)
    shots = 0

    def shot():
        nonlocal shots
        name = '%s_%02d.jpg' % (a.out, shots)
        bot.shot(name)
        shots += 1
        print(time.strftime('%H:%M:%S'), name, flush=True)

    def running():
        words = bot.ask('getTitleID', timeout=8).split()
        return words[-1].upper() if words else ''

    held, moved = set(), set()

    def release(keep=(), keep_sticks=()):
        for b in sorted(held - set(keep)):
            bot.send('release ' + b)
        for side in sorted(moved - set(keep_sticks)):
            bot.send('setStick %s 0 0' % side)
        held.intersection_update(keep)
        moved.intersection_update(keep_sticks)

    try:
        for text, buttons, sticks, secs in steps:
            release(buttons, sticks)  # what this step holds as well stays held: a menu's stick, then the stick and A
            if buttons or sticks:
                now = running()
                if now != a.title.upper():
                    print('stopped before %s: the running title is %s' % (text, now or 'none'))
                    break
                for b in buttons:
                    if b not in held:
                        held.add(b)
                        bot.send('press ' + b)
                for side, (x, y) in sticks.items():
                    moved.add(side)
                    bot.send('setStick %s %d %d' % (side, x, y))
            end = time.time() + secs
            while time.time() < end:
                left = end - time.time()
                if a.every and left > a.every:
                    time.sleep(a.every)
                    shot()
                else:
                    time.sleep(left)
        release()
        time.sleep(0.2)
        shot()
    finally:
        release()
        bot.close()


if __name__ == '__main__':
    main()
