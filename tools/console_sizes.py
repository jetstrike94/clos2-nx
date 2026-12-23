#!/usr/bin/env python3
"""clos2-nx (2026-12-23): the sizes of the files under LOCAL_DIR against the console card's, read only.

Small folders by SIZE (no data connection: sys-ftpd-light hangs on LIST when its data sockets run out), folders of
--big files or more by LIST. Every path goes through the base's switch_remote.sd_path.

    python tools/console_sizes.py --base <base>/tools --host IP --root /switch/clos2-nx LOCAL_DIR REMOTE_DIR [--skip RE]
"""
import argparse, os, posixpath, re, sys, time
ap = argparse.ArgumentParser()
for n in ('--base', '--host', '--root'):
    ap.add_argument(n, required=True)
ap.add_argument('--skip', action='append', default=[])
ap.add_argument('--big', type=int, default=40)
ap.add_argument('local')
ap.add_argument('remote')
a = ap.parse_args()
sys.path.insert(0, a.base)
import switch_remote as sr
sr.SD_ROOT = sr.root_of(['--root', a.root])
skip = [re.compile(s, re.I) for s in a.skip]
dirs = {}
for top, _, names in os.walk(a.local):
    rel = os.path.relpath(top, a.local).replace('\\', '/')
    for n in names:
        p = posixpath.normpath(posixpath.join(rel, n))
        if not any(s.search(p) for s in skip):
            dirs.setdefault(posixpath.normpath(rel), {})[n] = os.path.getsize(os.path.join(top, n))
f = None


def ask(what):
    global f
    for attempt in range(6):
        try:
            if f is None:
                f = sr.ftp_open(a.host)
                f.timeout = 8
                f.sock.settimeout(8)
                f.voidcmd('TYPE I')
            return what(f)
        except sr.error_perm as e:
            if str(e).startswith('550'):
                return None
        except Exception:
            pass
        if f is not None:
            sr.rst_close(f.sock)
            f = None
        time.sleep(0.5 + attempt)
    sys.exit('stopped: the card did not answer')


def listing(c, folder):
    c.cwd(folder)
    lines = []
    c.retrlines('LIST', lines.append)
    c.voidcmd('TYPE I')  # LIST set ASCII
    return {p[8]: int(p[4]) for p in (x.split(None, 8) for x in lines) if len(p) == 9 and not p[0].startswith('d')}


t0 = last = time.time()
seen = bad = 0
total = sum(len(d) for d in dirs.values())
for rel in sorted(dirs, key=lambda d: len(dirs[d])):
    folder, want = sr.sd_path(posixpath.join(a.remote, rel)), dirs[rel]
    have = (ask(lambda c: listing(c, folder)) or {}) if len(want) >= a.big else None
    for n, size in want.items():
        got = have.get(n) if have is not None else ask(lambda c: c.size(sr.sd_path(posixpath.join(folder, n))))
        seen += 1
        if got != size:
            bad += 1
            print('DIFFERS', posixpath.join(rel, n), 'card', got, 'here', size, flush=True)
        if time.time() - last > 15:
            last = time.time()
            print('%.0f s: %d of %d' % (last - t0, seen, total), flush=True)
print('%d files looked at, %d differ, %.0f s' % (seen, bad, time.time() - t0))
sys.exit(1 if bad else 0)
