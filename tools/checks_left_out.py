#!/usr/bin/env python3
"""clos2-nx (2026-12-30; the user: "by 900p i meant 1600 x 900"): Lords of Shadow 2 checks at its start that its render targets fit into the
360's 2,048 tiles of EDRAM and 3,600 of hierarchical Z. At 1280x720 (xam_video_mode_words) one does not, and the check's function
(sub_8225B760) shows an error screen for good. The renderer has no such limit: the function now asks rex_check_left_out
(sdk/src/kernel/xam/xam_video.cpp), which says yes only for those two checks and only while xam_video_mode_words is set.

The change is on the function's own first line, so no line below it moves (GCC finds a profile's counts by the line).

  python tools/checks_left_out.py [--gen app/generated] [--check]        exit code 1 when the function is not there once
"""
import argparse
import glob
import os
import sys

OLD = 'DEFINE_REX_FUNC(sub_8225B760) {'
NEW = 'bool rex_check_left_out(uint32_t); ' + OLD + ' if (rex_check_left_out(ctx.r3.u32)) [[unlikely]] return;  // tools/checks_left_out.py'


def main():
    p = argparse.ArgumentParser()
    p.add_argument('--gen', default=os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'app', 'generated'))
    p.add_argument('--check', action='store_true')
    a = p.parse_args()
    found = done = 0
    for path in glob.glob(os.path.join(a.gen, '*.cpp')):
        with open(path, 'rb') as f:
            text = f.read()
        if OLD.encode() not in text:
            continue
        lines = text.split(b'\n')
        for i, line in enumerate(lines):
            if line.rstrip(b'\r') == NEW.encode():
                found += 1
                done += 1
            elif line.rstrip(b'\r') == OLD.encode():
                found += 1
                if not a.check:
                    lines[i] = NEW.encode() + (b'\r' if line.endswith(b'\r') else b'')
                    done += 1
                    with open(path, 'wb') as f:
                        f.write(b'\n'.join(lines))
    print(f'checks_left_out: the check function found {found} time(s), {done} changed')
    return 0 if found == 1 and done == 1 else 1


if __name__ == '__main__':
    sys.exit(main())
