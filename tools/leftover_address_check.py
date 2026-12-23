#!/usr/bin/env python3
"""da2-nx (2026-12-22): game addresses in a port's sources that are still the base's own (Beautiful Katamari's or Nuts & Bolts').

The linker names only those that are no function of the new game. One that is some other function links and is called: here
GameXMemFree (sub_824CAB98) would have been. Lists, for each source file the build compiles, the lines whose sub_ / 0x82...
address is also in the base's copy of the file (comments, strings and UNHOOKED lines left out).

  python tools/leftover_address_check.py --base <the base's folder> [--ninja app/out/pc/build.ninja]
Exit 1 when a REX_IMPORT line is among them; the others are for reading (the base keeps inert files of older games).
"""
import argparse
import glob
import os
import re
import sys

ADDRESS = re.compile(r'(?:sub_|0x)(8[2-4][0-9A-Fa-f]{6})\b')


def code(path):
    s = open(path, encoding='utf-8', errors='replace').read()
    s = re.sub(r'/\*.*?\*/', lambda m: '\n' * m.group(0).count('\n'), s, flags=re.S)
    return re.sub(r'//[^\n]*', '', s)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--base', required=True)
    ap.add_argument('--ninja', default='app/out/pc/build.ninja')
    a = ap.parse_args()
    text = open(a.ninja, encoding='utf-8', errors='replace').read()
    built = {os.path.basename(p) for p in re.findall(r'([^/\\\s]+\.cpp)', text)}
    bad = 0
    for path in sorted(glob.glob('app/src/**/*', recursive=True)):
        path = path.replace('\\', '/')
        old = os.path.join(a.base, path)
        if not path.endswith(('.cpp', '.h', '.inc')) or '/hot/' in path or not os.path.isfile(old):
            continue
        if path.endswith('.cpp') and os.path.basename(path) not in built:
            continue
        base = {x.upper() for x in ADDRESS.findall(code(old))}
        for i, line in enumerate(code(path).split('\n'), 1):
            if 'UNHOOKED' in line or '"' in line:
                continue
            for x in ADDRESS.findall(line):
                if x.upper() in base:
                    bad += 'REX_IMPORT' in line
                    print(f'{path}:{i}: {x} {line.strip()[:110]}')
    print(f'{bad} REX_IMPORT lines with an address of the base')
    sys.exit(1 if bad else 0)


if __name__ == '__main__':
    main()
