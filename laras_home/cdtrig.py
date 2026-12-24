"""cdtrig.py [PHD]: every trigger with a CD-track action (TR1 action 8) in a level: room, sector, world cell, track.
Default: the installed game's GYM.PHD. (Tracks 28..50 are Lara's Home's tutorial lines; track 50's one-shot flag
starts the engine's 4-second countdown to the level's end, tomb1_orig 0xB0BC.)"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import read_level
from build_home import fd_parse

path = sys.argv[1] if len(sys.argv) > 1 else r'C:\Program Files (x86)\Steam\steamapps\common\Tomb Raider I-III Remastered\1\DATA\GYM.PHD'
L = read_level(path)
n = 0
for ri, r in enumerate(L.rooms):
    for k, s in enumerate(r.sectors):
        for w, d in fd_parse(L.floordata, s[0]):
            if (w & 0x1F) != 4:
                continue
            for a in d[1:]:
                if ((a >> 10) & 0xF) == 8:
                    ix, iz = k // r.nz, k % r.nz
                    print(f'room {ri:3} sector {ix:2},{iz:2} cell ({r.x // 1024 + ix}, {r.z // 1024 + iz}) trigger type '
                          f'{(w >> 8) & 0x3F} setup {d[0]:04X}: track {a & 0x3FF}')
                    n += 1
print(n, 'CD-track actions')
