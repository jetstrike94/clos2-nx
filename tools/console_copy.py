#!/usr/bin/env python3
"""clos2-nx (2026-12-23): a folder of files copied to the port's own folder on the console's card, over sys-ftpd-light.

Built on the base's tools/switch_remote.py: every card path goes through its sd_path (refused outside --root). Only MKD,
STOR, SIZE and LIST are used: nothing is deleted or renamed. A file already there at its size is kept, so a copy that
stopped goes on where it was. No button is pressed. Every console run needs the owner's word first.

    python tools/console_copy.py --base <base>/tools --host IP --root /switch/clos2-nx LOCAL_DIR REMOTE_DIR
        [--skip REGEX ...] [--check]        (REMOTE_DIR "" = the port's folder; --check: compare sizes, send nothing)
"""
import argparse
import os
import posixpath
import re
import sys
import time


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--base', required=True)
    ap.add_argument('--host', required=True)
    ap.add_argument('--root', required=True)
    ap.add_argument('--skip', action='append', default=[])
    ap.add_argument('--check', action='store_true')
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
        rel = '' if rel == '.' else rel
        for n in names:
            path = posixpath.join(rel, n)
            if any(s.search(path) for s in skip):
                continue
            dirs.setdefault(rel, []).append((n, os.path.join(top, n), os.path.getsize(os.path.join(top, n))))
    total = sum(s for d in dirs.values() for _, _, s in d)
    count = sum(len(d) for d in dirs.values())
    print('%d files, %d folders, %.1f MB' % (count, len(dirs), total / 1e6), flush=True)

    lister = [None]

    def on_card(folder):
        """The folder's files and sizes, over one connection kept open: a new one for each folder takes seconds."""
        for attempt in range(8):
            try:
                if lister[0] is None:
                    lister[0] = sr.ftp_open(a.host)
                    lister[0].timeout = 4  # now and then the server never sends a listing: ask again soon
                    lister[0].sock.settimeout(4)
                return listing(lister[0], folder)
            except Exception as e:
                if isinstance(e, sr.error_perm) and str(e).startswith('550'):
                    return None  # no such folder
                if lister[0] is not None:
                    sr.rst_close(lister[0].sock)
                    lister[0] = None
                time.sleep(0.5 + attempt)
        sys.exit('stopped: %s could not be listed' % folder)

    def listing(f, folder):
        f.cwd(folder)
        lines, out = [], {}
        f.retrlines('LIST', lines.append)
        for line in lines:
            p = line.split(None, 8)
            if len(p) == 9 and not line.startswith('d'):
                out[p[8]] = int(p[4])
        return out

    made, failed, sent, kept, bad = set(), [], 0, 0, 0
    f, t0, last = None, time.time(), time.time()
    done = 0
    for rel in sorted(dirs):
        folder = sr.sd_path(posixpath.join(a.remote, rel))
        have = on_card(folder)
        if have is None and not a.check:
            part = sr.SD_ROOT
            for piece in folder[len(sr.SD_ROOT):].strip('/').split('/'):
                part = sr.sd_path(posixpath.join(part, piece))
                if part in made:
                    continue
                try:
                    sr.ftp_retry(a.host, lambda c, p=part: c.mkd(p), tries=1)
                except sr.error_perm:
                    pass  # there already
                made.add(part)
        have = have or {}
        for name, path, size in dirs[rel]:
            if have.get(name) == size:
                kept += 1
                done += size
                continue
            if a.check:
                bad += 1
                print('DIFFERS', posixpath.join(rel, name), 'card', have.get(name), 'here', size)
                continue
            for attempt in range(6):
                try:
                    if f is None:
                        f = sr.ftp_open(a.host)
                        f.voidcmd('TYPE I')
                    with open(path, 'rb') as src:
                        f.storbinary('STOR ' + sr.sd_path(posixpath.join(folder, name)), src, blocksize=1 << 18)
                    sent += 1
                    done += size
                    break
                except Exception as e:
                    print('%s retry %s (%s)' % (time.strftime('%H:%M:%S'), name, str(e).strip()), flush=True)
                    if f is not None:
                        sr.rst_close(f.sock)
                        f = None
                    time.sleep(1.0 + attempt * 2.0)
            else:
                failed.append(posixpath.join(rel, name))
                if len(failed) >= 3:
                    sys.exit('stopped: three files failed: %s' % failed)
            if time.time() - last > 15:
                last = time.time()
                print('%s %.0f of %.0f MB, %.1f MB/s' % (time.strftime('%H:%M:%S'), done / 1e6, total / 1e6,
                                                         done / 1e6 / (last - t0)), flush=True)
    if f is not None:
        try:
            f.quit()
        except Exception:
            pass
    if lister[0] is not None:
        sr.rst_close(lister[0].sock)
    print('%s sent %d, kept %d, failed %d, differing %d, %.0f s' % (time.strftime('%H:%M:%S'), sent, kept, len(failed),
                                                                   bad, time.time() - t0), flush=True)
    sys.exit(1 if failed or bad else 0)


if __name__ == '__main__':
    main()
