"""The dressing room behind the library's east wall: Lara's expedition clothes, behind a locked door (the quest
system opens it: the key lies at the bottom of the pool; see quests/home.quest).

Room CL: sectors x 44..47, z 46..49 with its border; inside x 45..46, z 47..48 (floor -1280 as the library, ceiling
-2816). The library (room 7) and CL meet on the plane x = 46080 over z 48..49 (one sector, under a 1024 lintel as the
museum's doorway): the library's border sector (45, 48) leads to CL, CL's (44, 48) to the library. The door item stands
in the library's sector (44, 48) facing west (angle 0xC000): closed, it walls up both of those sectors.

The library's east wall had two small paintings over that spot: they come off (build_home.py drops their HD triangles,
the classic wall picture becomes plain panelling) and the smaller one hangs in the dressing room instead."""
import interior as I

S = 1024
F = -1280                      # floor
C = -2816                      # ceiling (the library's)
LIB = 7                        # the library
DOOR_CELL = (44, 48)           # the door item's sector (in the library)
DOOR_ANGLE = -0x4000           # 0xC000, facing -x: it blocks the sector at x + 1 (items store int16)
TOP_DOOR = F - 1024
X = 45 * S                     # the wall plane
Z0, Z1 = 48 * S, 49 * S        # the doorway along it
BANDS = [(0, 'panel'), (1024, 'damask')]
# the library's HD pictures over the doorway: (z0, z1, y0, y1) boxes, triangles proud of the wall inside them go
PICTURES_HD = [(49600, 50400, -2700, -1800), (48800, 49350, -2420, -1700)]
PAINTING_OT = {174: 169}       # classic: the picture on the wall quad there -> the plain panel
# where Lara stands to use the door, walks in to, and comes back out to (blocks)
OUTSIDE = (44.35, 48.5)
INSIDE = (45.8, 48.5)
# HD ambient cube (6 RGBA) for every CL sector: the mean of the library's own cubes in vanilla GYM.TRG
LIBRARY_CUBE = (100, 54, 36, 255, 114, 64, 43, 255, 91, 47, 37, 255, 120, 66, 30, 255, 104, 57, 39, 255, 106, 58, 37, 255)


def build(B):
    """B: interior.Builder -> the room"""
    r = B.room('CL', 44, 46, 4, 4, C, F, ambient=5200, amb=(0.42, 0.38, 0.33), cube=LIBRARY_CUBE)
    r.fill(45, 46, 47, 48, F, C, 'wood', 'plaster', BANDS)
    r.links[DOOR_CELL] = LIB
    r.opening(LIB, 'W', X, Z0, Z1, TOP_DOOR, F)
    E = 47 * S                                     # the east wall: the rail and the clothes
    # skirting and a picture rail all round
    for side, at, a0, a1 in (('E', E, 47 * S, 49 * S), ('N', 49 * S, 45 * S, 47 * S), ('S', 47 * S, 45 * S, 47 * S)):
        r.wall_rect('oak', side, at, a0, a1, F - 160, F, off=14)
        r.wall_rect('gilt', side, at, a0, a1, F - 1060, F - 1024, off=10)
    r.wall_rect('oak', 'W', X, 47 * S, 48 * S, F - 160, F, off=14)
    r.wall_rect('gilt', 'W', X, 47 * S, 49 * S, F - 1060, F - 1024, off=10)
    # a shelf over the rail on two brackets
    r.box('oak', E - 560, E, F - 1470, F - 1430, 47 * S + 20, 49 * S - 20)
    for zc in (47.25, 48.75):
        r.box('oak', E - 60, E, F - 1430, F - 1250, zc * S - 25, zc * S + 25, skip=('e',))
    # the rail
    r.box('bronze', E - 300, E - 270, F - 1340, F - 1310, 47 * S + 60, 49 * S - 60)
    for zc in (47 * S + 60, 49 * S - 90):
        r.box('bronze', E - 300, E, F - 1345, F - 1305, zc, zc + 30, skip=('e',))
    # clothes on hangers: (centre z in blocks, thickness, length, tint): shoulders, then the body, both cloth
    coats = [(47.22, 150, 880, (0.36, 0.40, 0.58)),      # a navy greatcoat
             (47.48, 130, 760, (0.72, 0.55, 0.38)),      # a tan field jacket
             (47.74, 90, 620, (1.10, 1.10, 1.05)),       # white shirts
             (47.92, 90, 640, (1.05, 1.00, 0.88)),
             (48.2, 150, 900, (0.42, 0.45, 0.30)),       # an olive parka
             (48.5, 120, 700, (0.95, 0.40, 0.33)),       # red wool
             (48.78, 150, 960, (0.22, 0.22, 0.25))]      # a black evening coat
    for zc, w, ln, tint in coats:
        z0, z1 = zc * S - w / 2, zc * S + w / 2
        r.box('bronze', E - 300, E - 270, F - 1380, F - 1325, zc * S - 6, zc * S + 6)               # the hook
        r.box('oak', E - 470, E - 100, F - 1325, F - 1290, zc * S - 14, zc * S + 14)                 # the hanger
        r.box('fabric', E - 455, E - 115, F - 1300, F - 1180, z0 + 15, z1 - 15, tint=tint)          # shoulders
        r.box('fabric', E - 490, E - 80, F - 1180, F - 1295 + ln, z0, z1, tint=tint)
    # hat boxes and a case on the shelf
    for zc, rad, h, tint in ((47.35, 150, 190, (0.80, 0.62, 0.45)),
                             (47.75, 130, 160, (0.85, 0.90, 0.95))):
        r.prism('fabric', E - 280, zc * S, F - 1470 - h, F - 1470, rad, rad, n=10, tint=tint)
    r.box('fabric', E - 520, E - 60, F - 1720, F - 1470, 48.2 * S, 48.95 * S, tint=(0.46, 0.30, 0.19))  # a leather case
    r.box('gold', E - 530, E - 50, F - 1600, F - 1585, 48.2 * S - 4, 48.95 * S + 4)
    # a boot bench on the south wall, boots on it
    r.box('oak', 45 * S + 120, 46 * S + 500, F - 430, F - 380, 47 * S, 47 * S + 380)
    for xc in (45 * S + 200, 46 * S + 420):
        r.box('oak', xc - 40, xc + 40, F - 380, F, 47 * S + 40, 47 * S + 340, skip=('bottom',))
    for k, xc in enumerate((45.35, 45.55, 45.95, 46.15)):
        r.box('iron', xc * S - 70, xc * S + 70, F - 430 - 300, F - 430, 47 * S + 90, 47 * S + 330,
              tint=(1.2, 0.9, 0.7) if k < 2 else None)
    # a tall mirror on the north wall
    r.wall_rect('frame', 'N', 49 * S, 45.15 * S, 45.95 * S, F - 1380, F - 140, off=6)
    r.wall_rect('glass', 'N', 49 * S, 45.15 * S + 70, 45.95 * S - 70, F - 1310, F - 210, off=10)
    # the library's small painting, rehung on the west wall beside the door
    r.wall_rect('frame', 'W', X, 47.15 * S, 47.85 * S, F - 1420, F - 640, off=6)
    r.wall_rect((I.PAINTINGS[3], 0, I.PAINT_OT[1], (1, 1, 1)), 'W', X, 47.15 * S + 70, 47.85 * S - 70, F - 1350, F - 710,
                off=10)
    # a lamp under the ceiling
    r.prism('gold', 46 * S, 48 * S, C, C + 120, 40, 40, n=8)
    r.prism('linen', 46 * S, 48 * S, C + 120, C + 300, 120, 200, n=10, tint=(1.3, 1.2, 1.0), glow=1.2)
    # baked + classic only (hd=0): as TRG lights their glow shone through the closed door as a big radial halo in
    # the library (B0005); Lara and the door are lit by LIBRARY_CUBE instead
    r.light(46 * S, C + 500, 48 * S, 3000, (0.95, 0.82, 0.62), hd=0)
    r.light(45.3 * S, F - 900, 48.5 * S, 1500, (0.35, 0.3, 0.25), hd=0)
    return r


def library_side(B):
    """the library's side: its border sector leads to CL, a portal on the plane, the classic wall cut (the picture
    there becomes plain panelling) and a frame round the doorway (the HD wall is cut in build_home.py)"""
    s = B.existing_sector(LIB, 45, 48)
    assert s[3] == -127, s
    s[:] = [B.door_fd('CL'), 0xFFFF, 255, -127, 255, -127]
    B.add_portal(LIB, 'CL', 'E', X, Z0, Z1, TOP_DOOR, F)
    B.cut_classic(LIB, 'x', X, Z0, Z1, TOP_DOOR, F, ot_map=PAINTING_OT)
    d = B.decorate(LIB)
    # architrave: jambs and a head with a gilt cornice, standing proud of the panelling
    d.box('oak', X - 70, X, TOP_DOOR - 120, F, Z0 - 120, Z0, skip=('bottom', 'e'))
    d.box('oak', X - 70, X, TOP_DOOR - 120, F, Z1, Z1 + 120, skip=('bottom', 'e'))
    d.box('oak', X - 70, X, TOP_DOOR - 120, TOP_DOOR, Z0, Z1, skip=('bottom', 'e'))
    d.box('gilt', X - 110, X, TOP_DOOR - 200, TOP_DOOR - 120, Z0 - 170, Z1 + 170, skip=('e',))
