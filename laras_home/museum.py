"""The museum behind the library: a gallery of the things Lara found on her travels, behind a door in the
library's south wall that opens only from the bell tower of the village church (church.py).

Room MU: sectors x 34..44, z 36..47 with its border; the gallery x 35..43, z 37..45 (floor -1280 as the library,
ceiling -4352), a doorway sector (43, 46) under a 1024 lintel. The library (room 7) and MU meet on the plane
z = 48128: the library's border sector (43, 46) leads to MU, MU's (43, 47) to the library. The door item stands in
the library's sector (43, 47) facing south: closed, it walls up both of those sectors (TR1 door logic)."""
import interior as I

S = 1024
F = -1280                      # floor
C = -4352                      # ceiling
LIB = 7                        # the library
DOOR_CELL = (43, 47)           # the door item's sector (in the library)
TOP_DOOR = F - 1024
BANDS = [(0, 'panel'), (1024, 'damask'), (2560, 'plaster')]

# displays: (cells x0..x1 at z, item ids along x)
TABLES = [((36, 37, 43), [99, 101, 102, 100]),          # pistols, magnums, uzis, shotgun
          ((36, 37, 39), [104, 105, 106, 108, 109]),    # ammunition, medipacks
          ((41, 42, 43), [134, 135, 136]),              # the keys of St Francis' Folly (Neptune's: the pool)
          ((41, 42, 39), [114, 115, 116, 117])]         # Eye of Horus, Scarab, Seal of Anubis, Ankh
PLINTHS = [((39, 41), 150, 896),                       # the Scion
           ((39, 38), 127, 768)]                       # the lead bar


def build(B):
    """B: interior.Builder -> the room"""
    r = B.room('MU', 34, 36, 11, 12, C, F, ambient=5000, amb=(0.46, 0.43, 0.39))
    r.fill(35, 43, 37, 45, F, C, 'marble', 'coffer', BANDS)
    r.fill(43, 43, 46, 46, F, TOP_DOOR, 'marble', 'panel', [(0, 'panel')])
    r.links[(43, 47)] = LIB
    r.opening(LIB, 'N', 47 * S, 43 * S, 44 * S, TOP_DOOR, F)
    # display tables: solid sectors
    for (x0, x1, z), ids in TABLES:
        for x in range(x0, x1 + 1):
            r.solid(x, z, furniture=True)
        cx0, cx1 = x0 * S + 120, (x1 + 1) * S - 120
        z0, z1 = z * S + 160, (z + 1) * S - 160
        top = F - 640
        r.box('dark_marble', cx0 + 70, cx1 - 70, top + 60, F - 90, z0 + 70, z1 - 70, skip=('bottom',))
        r.box('red_marble', cx0 + 30, cx1 - 30, F - 90, F, z0 + 30, z1 - 30, skip=('bottom',))
        r.box({'top': 'red_marble', 'side': 'gilt'}, cx0, cx1, top, top + 60, z0, z1)
        for k, oid in enumerate(ids):
            r.items.append((oid, cx0 + (cx1 - cx0) * (k + 0.5) / len(ids), top, (z + 0.5) * S, 0))
        r.light((x0 + x1 + 1) * S / 2, F - 2000, (z + 0.5) * S, 4200, (0.9, 0.78, 0.6), hd=70)
    for (x, z), oid, h in PLINTHS:
        r.solid(x, z, furniture=True)
        cx, cz = (x + 0.5) * S, (z + 0.5) * S
        top = F - h
        r.box('red_marble', cx - 380, cx + 380, F - 140, F, cz - 380, cz + 380, skip=('bottom',))
        r.box('dark_marble', cx - 280, cx + 280, top + 90, F - 140, cz - 280, cz + 280, skip=('bottom', 'top'))
        r.box({'top': 'red_marble', 'side': 'gilt'}, cx - 340, cx + 340, top, top + 90, cz - 340, cz + 340)
        r.items.append((oid, cx, top, cz, 0))
        r.light(cx, F - 2000, cz, 3800 if oid != 150 else 4800, (1.0, 0.86, 0.62), hd=90 if oid == 150 else 60)
    # paintings in gilt frames
    k = [0]

    def painting(side, at, centre, w=896, h=1152, mid=F - 1800):
        hd = I.PAINTINGS[k[0] % len(I.PAINTINGS)]
        ot = I.PAINT_OT[k[0] % 2]
        k[0] += 1
        a0, a1 = centre - w / 2, centre + w / 2
        r.wall_rect('frame', side, at, a0 - 110, a1 + 110, mid - h / 2 - 110, mid + h / 2 + 110, off=6)
        r.wall_rect((hd, 0, ot, (1, 1, 1)), side, at, a0, a1, mid - h / 2, mid + h / 2, off=10)

    for zc in (38.5, 41.5, 44.5):
        painting('W', 35 * S, zc * S)
    for zc in (38.5, 41.5):
        painting('E', 44 * S, zc * S)
    for xc in (36.5, 42.5):
        painting('S', 37 * S, xc * S)
    for xc in (36.5, 39.5):
        painting('N', 46 * S, xc * S)
    # the south wall's centre: a relief in a gilt frame behind the lead bar and the Scion
    r.wall_rect('frame', 'S', 37 * S, 38.45 * S, 40.55 * S, F - 2620, F - 980, off=6)
    r.wall_rect('relief1', 'S', 37 * S, 38.6 * S, 40.4 * S, F - 2480, F - 1120, off=10)
    # a gilt cornice under the coffers and a picture rail
    for side, at, a0, a1 in (('W', 35 * S, 37 * S, 46 * S), ('E', 44 * S, 37 * S, 46 * S),
                             ('S', 37 * S, 35 * S, 44 * S), ('N', 46 * S, 35 * S, 43 * S)):
        r.wall_rect('gilt', side, at, a0, a1, C + 200, C + 300, off=30)
        r.wall_rect('gilt', side, at, a0, a1, F - 1040, F - 1000, off=16)
    # light: a wash from the coffers, the vestibule
    r.light(39.5 * S, C + 900, 41.5 * S, 8200, (0.5, 0.46, 0.4), hd=60)
    r.light(43.5 * S, F - 900, 46.5 * S, 2200, (0.6, 0.55, 0.45), hd=30)
    return r


def library_side(B):
    """the library's side: its border sector leads to MU, a portal on the plane, the classic wall cut and a frame
    round the doorway (the HD wall is cut in build_home.py)"""
    s = B.existing_sector(LIB, 43, 46)
    assert s[3] == -127, s
    s[:] = [B.door_fd('MU'), 0xFFFF, 255, -127, 255, -127]
    B.add_portal(LIB, 'MU', 'S', 47 * S, 43 * S, 44 * S, TOP_DOOR, F)
    B.cut_classic(LIB, 'z', 47 * S, 43 * S, 44 * S, TOP_DOOR, F)
    d = B.decorate(LIB)
    Z = 47 * S
    # architrave: jambs and a head with a gilt cornice, standing proud of the bookcases
    d.box('oak', 43 * S - 120, 43 * S, TOP_DOOR - 120, F, Z, Z + 70, skip=('bottom', 's'))
    d.box('oak', 44 * S, 44 * S + 120, TOP_DOOR - 120, F, Z, Z + 70, skip=('bottom', 's'))
    d.box('oak', 43 * S, 44 * S, TOP_DOOR - 120, TOP_DOOR, Z, Z + 70, skip=('bottom', 's'))
    d.box('gilt', 43 * S - 170, 44 * S + 170, TOP_DOOR - 200, TOP_DOOR - 120, Z, Z + 110, skip=('s',))
    d.light(43.5 * S, F - 1500, 48.5 * S, 2600, (0.5, 0.45, 0.38))
