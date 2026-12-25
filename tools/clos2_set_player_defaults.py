"""clos2-nx (2026-12-25): the player's default options (app/clos2_switch.toml) put into a finished NRO, nothing else touched.

The NRO carries that file as text and writes it as clos2.toml at its first start (src/renut_app.h, DefaultConfigFile). A change
of it alone needs no build when the new text is exactly as long as the old one: the program's code, data and addresses stay byte
for byte those of the NRO that was trained, measured and tested. A text of another length needs the real build (docs/building.md
section 4, the same profile: the text is no code), because its length is compiled in.

  python tools/clos2_set_player_defaults.py <in.nro> <out.nro> [--toml app/clos2_switch.toml]

It refuses when the old text is not there exactly once, when the lengths differ, when the new text is not valid TOML or holds
anything but plain ASCII with LF line ends, and when <out.nro> is <in.nro>. After writing it reads both back and says how many
bytes differ and where.
"""
import argparse
import hashlib
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
HEAD = b"# Castlevania: Lords of Shadow 2 for the Switch: your options."


def md5(b):
    return hashlib.md5(b).hexdigest()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("nro_in")
    ap.add_argument("nro_out")
    ap.add_argument("--toml", default=str(ROOT / "app" / "clos2_switch.toml"))
    a = ap.parse_args()
    src, dst = pathlib.Path(a.nro_in), pathlib.Path(a.nro_out)
    if src.resolve() == dst.resolve():
        sys.exit("the output is the input: give another name")
    new = pathlib.Path(a.toml).read_bytes()
    if b"\r" in new or b"\0" in new or any(c > 126 for c in new) or not new.startswith(HEAD):
        sys.exit("the new text is not plain ASCII with LF line ends, or not the player's file")
    try:
        import tomllib
        tomllib.loads(new.decode("ascii"))
    except ImportError:
        print("no tomllib in this Python (3.11 has it): the text is not checked as TOML")
    data = src.read_bytes()
    if data[0x10:0x14] != b"NRO0":
        sys.exit("not an NRO")
    if data.count(HEAD) != 1:
        sys.exit("the player's text is in the NRO %d times, not once" % data.count(HEAD))
    at = data.index(HEAD)
    end = data.index(b"\0", at)
    old = data[at:end]
    if len(old) != len(new):
        sys.exit("the new text has %d bytes, the old one %d: the same length is needed (or a real build)" % (len(new), len(old)))
    out = data[:at] + new + data[end:]
    assert len(out) == len(data)
    dst.parent.mkdir(parents=True, exist_ok=True)
    dst.write_bytes(out)
    back = dst.read_bytes()
    diff = [i for i in range(at, end) if back[i] != data[i]]
    same_outside = back[:at] == data[:at] and back[end:] == data[end:]
    print("in ", src, len(data), md5(data))
    print("out", dst, len(back), md5(back))
    print("the text at 0x%x, %d bytes: %d of them differ; every byte outside it is the same: %s"
          % (at, len(new), len(diff), same_outside))
    if not same_outside or back[at:end] != new:
        sys.exit("ERROR: something else changed")


main()
