#!/usr/bin/env python3
"""clos2-nx (2026-12-25): puts a COPY of a save at the start of any mission, to test a scene without playing up to it.

data.dat, 1081348 bytes, little-endian: three blocks at 0 (the last checkpoint), 0x80000 (the mission's start) and 0x100000 (the player's profile: gamma, options), then 4 bytes of checksum.
A block is: u32 length and "Castlevania Lords Of Shadow 2 savegame", float version (0.11), u32 length and name ("AutoSave"), u32 count, then for each entry a type byte ('S' text, 'B' true or false, 'N' number,
as text all three), u32 length and key, u32 length and value. The checksum is the sum over the file of (byte xor (position and 255)).

  python tools/clos2_save_goto.py <data.dat> --show                                            what the checkpoint, the mission and the gamma are
  python tools/clos2_save_goto.py <data.dat> --mission Awake_1 --map Cathepre --out <new.dat>  the same save at that mission's start
  python tools/clos2_save_goto.py <data.dat> --fresh --mission Chaos_1 --map Dungeon --out <new.dat>
                                                            as the game's own debug menu does it (TestMission in scripts/menu/debugmenu.lc): every variable cleared, only the map and the
                                                            mission set. The game then gives the player the abilities of that point of the story (the mission's preset)

The missions and their maps are in levels/missionlist.lc of Data00.packed (docs/clos2-notes.md, section 41). Never write over the player's own save: --out must be another file.
"""
import argparse
import os
import struct
import sys

BLOCKS = (0, 0x80000)
PROFILE = 0x100000
SIZE = 1081348


def checksum(body):
    return sum(sum(b ^ i for i, b in enumerate(body[at:at + 256])) for at in range(0, len(body), 256))


def parse(data, at):
    def text(o):
        n, = struct.unpack_from('<I', data, o)
        return data[o + 4:o + 4 + n].decode('latin-1'), o + 4 + n
    o = at
    title, o = text(o)
    version = data[o:o + 4]
    o += 4
    name, o = text(o)
    count, = struct.unpack_from('<I', data, o)
    o += 4
    entries = []
    for _ in range(count):
        kind = chr(data[o])
        key, o = text(o + 1)
        value, o = text(o)
        entries.append([kind, key, value])
    return title, version, name, entries, o - at


def build(title, version, name, entries):
    def text(s):
        s = s.encode('latin-1')
        return struct.pack('<I', len(s)) + s
    return text(title) + version + text(name) + struct.pack('<I', len(entries)) + b''.join(e[0].encode('latin-1') + text(e[1]) + text(e[2]) for e in entries)


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument('save')
    a.add_argument('--show', action='store_true')
    a.add_argument('--mission')
    a.add_argument('--map')
    a.add_argument('--fresh', action='store_true')
    a.add_argument('--spawn', default='')
    a.add_argument('--sections', default='')
    a.add_argument('--set', action='append', default=[], metavar='KEY=VALUE', help='any other entry that exists')
    a.add_argument('--out')
    o = a.parse_args()
    data = bytearray(open(o.save, 'rb').read())
    if len(data) != SIZE:
        sys.exit('not a save of this game: %d bytes' % len(data))
    if checksum(data[:-4]) != struct.unpack('<I', data[-4:])[0]:
        sys.exit('the checksum does not match: the layout must have been read wrongly, nothing written')
    for at in BLOCKS:
        title, version, name, entries, used = parse(data, at)
        if build(title, version, name, entries) != bytes(data[at:at + used]):
            sys.exit('block %X does not come out the same when written back, nothing written' % at)
        if o.show:
            print('block %X: %d entries, %d bytes' % (at, len(entries), used))
            for kind, key, value in entries:
                if key.startswith(('Checkpoint@', 'MainMission@', 'CurrentMission', '__Preset')):
                    print('   %s = %s' % (key, value))
    if o.show:
        i = data.find(b'RT_CopyRamp', PROFILE)
        if i > 0:
            print('gamma (RT_CopyRamp, 0 = the middle): %.4f' % struct.unpack_from('<f', data, i + 12)[0])
    if not o.mission:
        return
    if not o.map or not o.out or os.path.abspath(o.out) == os.path.abspath(o.save):
        sys.exit('--mission needs --map and --out (another file)')
    new = {'Checkpoint@Map': o.map, 'Checkpoint@Mission': o.mission, 'Checkpoint@SpawnPoint': o.spawn, 'Checkpoint@SectionList': o.sections, 'Checkpoint@Status': 'begin',
           'MainMission@Map': o.map, 'MainMission@Mission': o.mission, 'MainMission@Status': 'begin'}
    new.update(s.split('=', 1) for s in o.set)
    for at in BLOCKS:
        title, version, name, entries, used = parse(data, at)
        if o.fresh:
            entries = [['S', k, new[k]] for k in ('Checkpoint@Map', 'Checkpoint@Mission', 'Checkpoint@SpawnPoint', 'Checkpoint@SectionList')]
        for e in entries:
            if e[1] in new:
                e[2] = new[e[1]]
        block = build(title, version, name, entries)
        room = 0x80000
        if len(block) > room:
            sys.exit('the block does not fit')
        data[at:at + room] = block + b'\0' * (room - len(block))
    data[-4:] = struct.pack('<I', checksum(data[:-4]))
    os.makedirs(os.path.dirname(os.path.abspath(o.out)), exist_ok=True)
    open(o.out, 'wb').write(data)
    print('%s: %s on %s' % (o.out, o.mission, o.map))


if __name__ == '__main__':
    main()
