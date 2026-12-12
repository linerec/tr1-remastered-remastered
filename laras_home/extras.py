"""Objects brought into GYM from other TR1 levels, the items placed with them, triggers, and the .PDP / .MAP
files that go with the build (see objimport.py)."""
import os
import struct

from trlev import read_level, GAME
from objimport import AnimSet, Importer, read_pdp, write_pdp

DATA = os.path.join(GAME, '1', 'DATA')

# (source level, object id, MAP line or None). TR1 object ids: 55 SWITCH_TYPE1, 57 DOOR_TYPE1, 83 SAVEGAME_ITEM,
# 114-117 PUZZLE_OPTION1-4, 127 LEADBAR_OPTION, 133-136 KEY_OPTION1-4, 150 SCION_OPTION
IMPORTS = [
    ('LEVEL2', 55, None),                                   # the wall lever (ITEM\SWITCH_TYPE1.TRM)
    ('LEVEL4', 57, 'DOOR_TYPE1=DOOR_7'),                    # St Francis' Folly: panelled door, lion knocker
    ('LEVEL4', 133, 'KEY_OPTION1=KEY_OPTION1_4'),           # Neptune key
    ('LEVEL4', 134, 'KEY_OPTION2=KEY_OPTION2_4'),           # Atlas key
    ('LEVEL4', 135, 'KEY_OPTION3=KEY_OPTION3_4'),           # Damocles key
    ('LEVEL4', 136, 'KEY_OPTION4=KEY_OPTION4_4'),           # Thor key
    ('LEVEL8B', 114, 'PUZZLE_OPTION1=PUZZLE_OPTION1_8A_8B'),  # Eye of Horus
    ('LEVEL8B', 115, 'PUZZLE_OPTION2=PUZZLE_OPTION2_8A_8B'),  # Scarab
    ('LEVEL8B', 116, 'PUZZLE_OPTION3=PUZZLE_OPTION3_8A_8B'),  # Seal of Anubis
    ('LEVEL8B', 117, 'PUZZLE_OPTION4=PUZZLE_OPTION4_8A_8B'),  # Ankh
    ('LEVEL6', 127, None),                                  # lead bar
    ('LEVEL10A', 150, None),                                # the Scion
    # townsfolk (town.TOWNSFOLK): TR1's own humans in their own slots (HD: ITEM\<SLOT>.TRM)
    ('LEVEL3B', 27, None),                                  # LARSON
    ('LEVEL4', 28, None),                                   # PIERRE
    ('LEVEL10A', 31, None),                                 # MERCENARY2 (the cowboy)
    ('LEVEL10A', 32, None),                                 # MERCENARY3 (Kold)
]
# From other games: (game, level, object id there, TR1 slot, MAP line). TR1 slot ids follow tomb1_orig's name table
# (LARA = 0); TEMP5..TEMP9 (184..188) are never used by the game.
IMPORTS_TR2 = [
    ('2', 'ASSAULT', 260, 184, 'TEMP5=WINSTON'),            # Winston, the butler (TR2's home level; HD WINSTON.TRM)
    # townsfolk (town.TOWNSFOLK) in enemy slots GYM never fills (8 it has: an 18-mesh object of its own) (an item that is never triggered stays inactive:
    # no AI, not a target) and the spare TEMP slots
    ('3', 'NEVADA', 65, 7, 'WOLF=CIVVIE'),
    ('3', 'SEWER', 53, 9, 'BAT=PUNK1'),
    ('3', 'AREA51', 60, 10, 'CROCODILE=MP1'),
    ('3', 'COMPOUND', 61, 11, 'ALLIGATOR=MP2'),
    ('3', 'ROOFS', 56, 15, 'APE=SECURITY_GUARD'),
    ('3', 'OFFICE', 57, 16, 'RAT=LON_BOSS'),
    ('3', 'ROOFS', 51, 73, 'PHOTO_OPTION=LON_MERCENARY1'),   # not VOLE: the remastered draws a vole out of shape
    ('3', 'AREA51', 63, 18, 'DINOSAUR=SWAT_GUN'),
    ('3', 'TONYBOSS', 73, 20, 'WARRIOR1=TONY'),
    ('3', 'HOUSE', 361, 23, 'CENTAUR=ARMY_WINSTON'),
    ('3', 'CRASH', 37, 24, 'MUMMY=STHPAC_MERCENARY'),
    ('2', 'FLOATING', 19, 25, 'DINO_WARRIOR=CULT2'),
    ('2', 'CATACOMB', 48, 26, 'FISH=BANDIT1'),
    ('2', 'FLOATING', 41, 34, 'EVIL_NATLA=CHINESE1'),
    ('2', 'FLOATING', 43, 185, 'TEMP6=CHINESE3'),
    ('2', 'DECK', 34, 186, 'TEMP7=WORKER4'),                # 20 meshes (LIVING's 33 is WORKER3B: 19)
    ('2', 'MONASTRY', 53, 187, 'TEMP8=MONK1'),
    ('2', 'MONASTRY', 54, 188, 'TEMP9=MONK2'),
    # the rest of TR2's and TR3's people: the enemy slots left (12-14, 19, 29, 33; not WARRIOR2 / 3: TR1 copies
    # WARRIOR1's whole object - anims, meshes, skeleton - over them at load (seen in game memory), so a 20-bone model
    # there drew stretched strips to stale bone matrices), the cogs (control only, never triggered), PUZZLE_DONE1-4
    # (no puzzle holes in GYM) and inventory models GYM never shows (no explosives, no pickups, no gamma option)
    ('2', 'VENICE', 16, 12, 'LION=CULT1'),
    ('2', 'VENICE', 17, 13, 'LIONESS=CULT1B'),
    ('2', 'VENICE', 18, 14, 'PUMA=CULT1C'),
    ('2', 'HOUSE', 20, 19, 'RAPTOR=CULT3_HOUSE'),
    ('2', 'RIG', 30, 122, 'PUZZLE_DONE1=WORKER1'),
    ('2', 'RIG', 31, 98, 'GAMMA_OPTION=WORKER2'),
    ('2', 'RIG', 32, 29, 'SKATEBOARD=WORKER3_PLATFORM_RIG'),
    ('2', 'LIVING', 33, 33, 'NATLA=WORKER3B'),
    ('2', 'MONASTRY', 49, 74, 'COG_1=BANDIT2'),
    ('2', 'SKIDOO', 50, 75, 'COG_2=BANDIT2B'),
    ('2', 'PLATFORM', 256, 76, 'COG_3=DYING_MONK'),
    ('3', 'SHORE', 20, 107, 'EXPLOSIVE_OPTION=TRIBEAXE'),
    ('3', 'SHORE', 21, 123, 'PUZZLE_DONE2=BLOWPIPE'),
    ('3', 'CHAMBER', 40, 124, 'PUZZLE_DONE3=WHITE_SOLDIER'),
    ('3', 'CHAMBER', 50, 125, 'PUZZLE_DONE4=FLAMETHROWER_BLOKE'),
    ('3', 'AREA51', 62, 148, 'PICKUP_OPTION1=BOB'),
    ('3', 'HOUSE', 360, 149, 'PICKUP_OPTION2=WINSTON_TR3'),
]
# HD models installed under another name than their game's (1\ITEM is one folder): installed name -> source name
TRM_SRC = {'WINSTON_TR3': 'WINSTON'}
# slots whose classic meshes get flat colours instead of textures: TR1 reads at most 4096 object textures and the
# people above bring ~4000 of their own; these 17 are seen textured in HD (their TRMs) only
FLAT_CLASSIC = {12, 13, 14, 19, 29, 33, 74, 75, 76, 98, 107, 122, 123, 124, 125, 148, 149}
WINSTON = 184
SWITCH, DOOR = 55, 57
IDS = dict(pistols=99, shotgun=100, magnums=101, uzis=102, shells=104, clips=105, uzi_clips=106, medi=108,
           bigmedi=109, key1=133, key2=134, key3=135, key4=136, horus=114, scarab=115, anubis=116, ankh=117,
           leadbar=127, scion=150)


def gym_src(here, name):
    b = os.path.join(here, 'backup', name)
    return b if os.path.exists(b) else os.path.join(DATA, name)


class Extras:
    def __init__(self, here, A, fd_append, say):
        self.here, self.A, self.fd_append, self.say = here, A, fd_append, say
        self.P = read_pdp(gym_src(here, 'GYM.PDP'))
        self.map_lines = open(gym_src(here, 'GYM.MAP'), 'rb').read().decode('ascii').split('\r\n')
        self.map_lines = [l for l in self.map_lines if l.strip()]
        self.new_objtex = 0

    def import_objects(self):
        imp = Importer(self.A, self.P, self.say)
        cache = {}
        for lv, oid, line in IMPORTS:
            if lv not in cache:
                cache[lv] = (read_level(os.path.join(DATA, lv + '.PHD')), read_pdp(os.path.join(DATA, lv + '.PDP')))
            S, SP = cache[lv]
            imp.add(S, SP, oid)
            if line:
                self.map_lines.append(line)
        for game, lv, oid, slot, line in IMPORTS_TR2:
            d = os.path.join(GAME, game, 'DATA')
            key = (game, lv)
            if key not in cache:
                cache[key] = (read_level(os.path.join(d, lv + '.TR2')), read_pdp(os.path.join(d, lv + '.PDP')))
            S, SP = cache[key]
            imp.add(S, SP, oid, slot, flat=slot in FLAT_CLASSIC)
            if line:
                self.map_lines.append(line)
        self.new_objtex = imp.finish()

    def item(self, oid, room, x, y, z, angle=0, flags=0):
        self.A.items.append([oid, room, int(x), int(y), int(z), int(angle) & 0xFFFF if angle >= 0 else int(angle),
                             -1, flags])
        return len(self.A.items) - 1

    def sector(self, room, x, z):
        rm = self.A.rooms[room]
        return rm.sectors[(x // 1024 - rm.x // 1024) * rm.nz + (z // 1024 - rm.z // 1024)]

    def switch_trigger(self, room, x, z, switch_item, targets, oneshot=True, extra=()):
        """TRIGGER/SWITCH floor data on the switch's sector: the switch, then each target item; extra: more
        action words (already encoded) appended before the end"""
        s = self.sector(room, x, z)
        assert s[0] == 0, 'switch sector has floor data already'
        acts = [switch_item] + list(targets)
        words = [(0 << 10) | a for a in acts] + list(extra)
        words[-1] |= 0x8000
        setup = 0x3E00 | (0x100 if oneshot else 0)
        s[0] = self.fd_append(self.A.floordata, [(4 | (2 << 8), [setup] + words)])

    def bottom(self, oid):
        """the lowest point (largest y) of an object's first frame: set on a surface at y = top - bottom"""
        if not hasattr(self, '_anims'):
            self._anims = AnimSet(self.A)
        m = [m for m in self._anims.movs if m[0] == oid]
        if not m:
            return 0
        return struct.unpack_from('<6h', self._anims.frames, m[0][4])[3]

    def camera(self, x, y, z, room, flags=0):
        n, b = self.A.cameras
        self.A.cameras = (n + 1, b + struct.pack('<iiihH', int(x), int(y), int(z), room, flags))
        return n

    def write(self, out_dir):
        open(os.path.join(out_dir, 'GYM.PDP'), 'wb').write(write_pdp(self.P))
        open(os.path.join(out_dir, 'GYM.MAP'), 'wb').write('\r\n'.join(self.map_lines).encode('ascii'))
        self.say('extras: MAP', self.map_lines)


def place(E, B, museum, church, say):
    """the museum door in the library, the exhibits on their stands, the lever in the bell tower and its trigger:
    lever -> door, with a camera in the library that looks at the door while it opens"""
    S = 1024
    door = E.item(DOOR, museum.LIB, (museum.DOOR_CELL[0] + 0.5) * S, museum.F, (museum.DOOR_CELL[1] + 0.5) * S, 0)
    mu = B.rooms['MU']
    n = 0
    for oid, x, top, z, ang in mu.items:
        E.item(oid, mu.index, x, top - E.bottom(oid), z, ang); n += 1
    tw = B.rooms['TW']
    x, y, z, ang = church.SWITCH
    sw = E.item(SWITCH, tw.index, x, y, z, ang)
    cam = E.camera(40.6 * S, -2350, 50.8 * S, museum.LIB)
    words = [sw, door, (1 << 10) | cam, 6 | 0x100, (6 << 10) | door | 0x8000]
    B.trigger('TW', church.SWITCH_CELL[0], church.SWITCH_CELL[1], [(4 | (2 << 8), [0x3E00 | 0x100] + words)])
    say(f'extras: museum door item {door}, {n} exhibits, lever item {sw} in room {tw.index}, camera {cam}')
    return door, sw


# ---------------------------------------------------------------- NPCs (driven by the proxy's quest system)
NPC_SPOTS = {
    # name: (slot, coast room key, x, z sectors, facing degrees: 0 = +z): Winston keeps the mountain track's gate,
    # facing the headland Lara comes from
    'winston': (WINSTON, 'MN', 151.5, 64.4, 0.0),
}


def place_npcs(E, C, F, say):
    """the NPC items; C: the Country (coast room indices), F: the outdoor height field"""
    S = 1024
    idx = {r['key']: r['index'] for r in C.rooms}
    out = {}
    for name, (slot, key, x, z, deg) in NPC_SPOTS.items():
        y = int(round(F.Y(x * S, z * S)))
        out[name] = E.item(slot, idx[key], x * S, y, z * S, int(round(deg / 360.0 * 65536)))
        say(f'extras: NPC {name} item {out[name]} (slot {slot}) in room {idx[key]} at ({x * S:.0f}, {y}, {z * S:.0f})')
    return out


def place_townsfolk(E, TW, town, say):
    """the townsfolk's items on the town's streets (town.TOWNSFOLK; their talk: home.quest)"""
    S = 1024
    for name, slot, x, z, deg in town.TOWNSFOLK:
        r = TW.room_of(z * S)
        c = (int(x), int(z))
        assert c in r.cells and r.cells[c].floor == town.GY, ('townsperson off the street', name, c)
        a = int(round(deg / 360.0 * 65536)) % 65536
        E.item(slot, r.index, x * S, town.GY, z * S, a - 65536 if a >= 32768 else a)     # a signed 16-bit angle
    say(f'extras: {len(town.TOWNSFOLK)} townsfolk in the town')


def place_foreman(E, WP, worksite, say):
    """the foreman of the Great Wall's building site, on the ledge below the boarded door (worksite.py; his talk:
    home.quest `foreman`). His model is the town deckhand's (slot 33): a second item of it."""
    S = 1024
    x, z, floor = worksite.NPC_SPOT
    room = WP.newidx[worksite.WALL_ROOM]
    s = E.sector(room, int(x * S), int(z * S))
    assert s[3] == floor, ('the foreman is not on his ledge', s)
    a = int(round(worksite.NPC_ANGLE / 360.0 * 65536))
    i = E.item(worksite.FOREMAN, room, x * S, floor * 256, z * S, a)
    say(f'extras: foreman item {i} (slot {worksite.FOREMAN}) in room {room} at ({x * S:.0f}, {floor * 256}, {z * S:.0f})')
    return i


# ---------------------------------------------------------------- the quest's items (home.quest)
KEY = 133                       # KEY_OPTION1 (the Neptune key's model): the quest makes it a pickup (pickup = yes)
GUN_ITEM = 84                   # the pistols, a pickup sprite of GYM's own
POOL_ROOM, POOL_KEY = 14, (39.35, 59.6)          # the bottom of the pool (floor 6144)
BEACH_PISTOLS = ('CE', 166.4, 91.45)             # the beach's north-east corner, under the cliff


def place_quest_items(E, B, closet, C, F, say):
    """the dressing-room door in the library, its key in the pool, the pistols on the beach"""
    S = 1024
    door = E.item(DOOR, closet.LIB, (closet.DOOR_CELL[0] + 0.5) * S, closet.F, (closet.DOOR_CELL[1] + 0.5) * S,
                  closet.DOOR_ANGLE)
    rm = E.A.rooms[POOL_ROOM]
    x, z = POOL_KEY
    s = rm.sectors[(int(x) - rm.x // S) * rm.nz + (int(z) - rm.z // S)]
    assert s[3] != -127 and rm.flags & 1, ('the pool key is not in water', s)
    key = E.item(KEY, POOL_ROOM, x * S, s[3] * 256 - E.bottom(KEY), z * S, 0x2000)
    idx = {r['key']: r['index'] for r in C.rooms}
    k, x, z = BEACH_PISTOLS
    y = int(round(F.Y(x * S, z * S)))
    guns = E.item(GUN_ITEM, idx[k], x * S, y, z * S, 0)
    say(f'extras: dressing-room door item {door}, pool key item {key} (y {s[3] * 256}), beach pistols item {guns} '
        f'in room {idx[k]} at y {y}')
    return door, key, guns
