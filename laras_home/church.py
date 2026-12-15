"""The village church on the hill north of the fields, in its churchyard (country room CY).

Plan (sectors; x east, z north; the floor F0 = -2304, the hilltop):
  nave      x 116..123, z 80..84, a west gallery x 115 at F0 - 2048, the chancel x 124..126, z 81..83 (F0 - 256)
  tower     x 111..114, z 81..83: a 3 x 3 shaft (x 111..113) and the passage (114, 82) from the gallery
  south door (118, 80) from the churchyard path
Rooms: NV (nave, chancel, gallery) and TW (tower) here, the churchyard CY in country.py. Walls have no thickness:
both sides of a wall are wall sectors of their rooms and each room draws its own face of it.

The way to the bell: from the nave floor onto the organ console (3 clicks), up the organ case onto the gallery
(jump and grab, 5 clicks), through the passage into the tower, then round the shaft on stone ledges (vaults of 2
and 3 clicks, jump-grabs of 4) to the top landing beside the bell, where the lever on the east wall opens the museum
door in the house (a camera shows it)."""
import math

import numpy as np

import country as K

S = 1024
F0 = -2304
E = F0 - 3584                  # eaves
R = F0 - 5632                  # nave ridge
RC = F0 - 4864                 # chancel ridge
TT = F0 - 9472                 # tower: inner ceiling
TOP = F0 - 9984                # tower: roof (outside); the parapet rises PARA above it
PARA = 384
SPIRE_H = 11000
SPIRE_TOP = TOP - SPIRE_H
SPIRE_FINIAL = SPIRE_TOP - 720
ZC = 82.5 * S                  # the axis
NAVE_HW, CH_HW = 2560, 1536
DOOR_X = 118
DOOR_TOP = F0 - 2048
# the tower ledges, clockwise from the passage: (cell, height above F0)
LEDGES = [((113, 82), 2048), ((113, 83), 2560), ((112, 83), 3072), ((111, 83), 3840), ((111, 82), 4864),
          ((111, 81), 5376), ((112, 81), 5888), ((113, 81), 6912)]
SHAFT = (112, 82)
SWITCH_CELL = (113, 81)
SWITCH = ((113.5 * S), F0 - 6912, (81.5 * S), 0x4000)       # x, y, z, angle: on the east wall
OPEN_TOP, OPEN_BOT = F0 - 8960, F0 - 7680                   # the belfry openings
BELFRY = [('S', 81 * S, 112 * S), ('N', 84 * S, 112 * S), ('W', 111 * S, 82 * S)]   # TW side, plane, start
BELL = (112.5 * S, ZC)
BELL_PROFILE = [(300, F0 - 8448), (430, F0 - 8320), (480, F0 - 7936), (530, F0 - 7552), (650, F0 - 7236),
                (690, F0 - 7168)]
# the churchyard (the country room CY's rectangle and its contents)
CY_RECT = (106, 133, 76, 92)
GRAVES = [(116, 87), (118, 87), (120, 87), (122, 87), (124, 87), (117, 89), (119, 89), (121, 89), (123, 89),
          (129, 79), (129, 81), (129, 83), (129, 85), (131, 80), (131, 82), (131, 84),
          (122, 77), (124, 77), (126, 77), (108, 80), (108, 82), (108, 84), (108, 86), (110, 79)]
NORTH_GATE = (119, 120)                     # the gate in the north wall, down to Westborough's Church Green
YEWS = [(108.5, 77.6, 1.7), (108.6, 89.6, 1.9), (131.5, 89.4, 1.8), (131.5, 77.5, 1.6), (126.5, 89.5, 1.7),
        (113.0, 89.5, 1.8)]
CHURCH_CENTRE = (119 * S, ZC)


def church_cells():
    out = set()
    for x in range(111, 115):
        for z in range(81, 84):
            out.add((x, z))
    for x in range(115, 124):
        for z in range(80, 85):
            out.add((x, z))
    for x in range(124, 127):
        for z in range(81, 84):
            out.add((x, z))
    return out


def churchyard(Kmap):
    """the churchyard's cells in the country layout"""
    x0, x1, z0, z1 = CY_RECT
    for sx in range(x0, x1):
        for sz in range(z0, z1):
            Kmap[(sx, sz)] = 'grass'
    for sz in range(z0, z1):
        Kmap[(x0, sz)] = Kmap[(x1 - 1, sz)] = 'cwall'
    for sx in range(x0, x1):
        Kmap[(sx, z1 - 1)] = 'cwall'
    Kmap[(112, 75)] = Kmap[(113, 75)] = 'gravel'                 # through the boundary hedge: the lychgate
    for sx in NORTH_GATE:                                       # the north gate (green.py's Church Green beyond)
        Kmap[(sx, z1 - 1)] = Kmap[(sx, z1 - 2)] = 'gravel'
    for sz in range(76, 80):
        Kmap[(112, sz)] = Kmap[(113, sz)] = 'gravel'
    for sx in range(114, 120):
        Kmap[(sx, 78)] = Kmap[(sx, 79)] = 'gravel'
    for c in church_cells():
        Kmap[c] = 'church'
    for c in GRAVES:
        assert Kmap[c] == 'grass', c
        Kmap[c] = 'grave'


def roof_n(z):
    return E - (R - E) * -1 * (1 - min(abs(z - ZC), NAVE_HW) / NAVE_HW) if False else \
        E + (R - E) * (1 - min(abs(z - ZC), NAVE_HW) / NAVE_HW)


def roof_c(z):
    return E + (RC - E) * (1 - min(abs(z - ZC), CH_HW) / CH_HW)


def arch(z):
    """the chancel arch: springs at the eaves on z = 81, 84, pointed apex F0 - 4352"""
    t = min(abs(z - ZC) / CH_HW, 1.0)
    return E - 768 * (1 - t ** 1.5)


# ---------------------------------------------------------------- interior
def build(B, cy):
    """NV and TW in the interior builder B; cy: the churchyard's room index"""
    nv = B.room('NV', 114, 79, 14, 7, R, F0, ambient=5600, amb=(0.27, 0.26, 0.25))
    WALL = [(0, 'stone_base'), (640, 'whitewash')]
    nv.fill(115, 115, 80, 84, F0 - 2048, R, 'oak', None, WALL, side='panel')         # the west gallery
    nv.fill(116, 123, 80, 84, F0, R, 'ashlar', None, WALL)
    for x0, x1 in ((117, 118), (120, 121)):                                        # box pews
        for z in (81, 83):
            nv.fill(x0, x1, z, z, F0 - 512, R, None, None, WALL, side='panel')
            box_pew(nv, x0, x1, z)
    from people import SEATED
    from npcanim import SEAT_HEIGHTS
    for _, oid, x, z, _ in SEATED:
        if SEAT_HEIGHTS[oid] > 227:
            seat_pad(nv, x * S, z * S, SEAT_HEIGHTS[oid])
    nv.fill(116, 116, 83, 83, F0 - 768, R, 'oak', None, WALL, side='oak')           # organ console
    nv.fill(116, 116, 84, 84, F0 - 2048, R, 'oak', None, WALL, side='panel')        # organ case
    nv.fill(122, 122, 83, 83, F0 - 512, R, 'oak', None, WALL, side='oak')           # pulpit steps
    nv.fill(123, 123, 83, 83, F0 - 1024, R, 'oak', None, WALL, side='panel')        # pulpit
    nv.fill(124, 126, 81, 83, F0 - 256, RC, 'marble', None, WALL)                   # chancel
    nv.fill(126, 126, 82, 82, F0 - 768, RC, 'linen', None, WALL, side='cloth')      # altar
    for c in list(nv.cells):                                 # wall bands from the nave floor everywhere
        nv.cells[c].bands = [(h + (nv.cells[c].floor - F0), m) if k else (0, m)
                             for k, (h, m) in enumerate(WALL)]
    nv.links[(DOOR_X, 79)] = cy
    nv.links[(114, 82)] = 'TW'
    nv.opening(cy, 'S', 80 * S, DOOR_X * S, (DOOR_X + 1) * S, DOOR_TOP, F0)
    nv.opening('TW', 'W', 115 * S, 82 * S, 83 * S, F0 - 3072, F0 - 2048)
    nave_decor(nv)

    tw = B.room('TW', 110, 80, 6, 5, TT, F0 - 512, ambient=6000, amb=(0.2, 0.2, 0.19))
    TWALL = [(0, 'stone_in')]
    tw.fill(SHAFT[0], SHAFT[0], SHAFT[1], SHAFT[1], F0 - 512, TT, 'oak', 'beam_dark', TWALL)
    for (cx, cz), h in LEDGES:
        tw.fill(cx, cx, cz, cz, F0 - h, TT, 'ashlar', 'beam_dark', TWALL, side='stone_base')
    tw.fill(114, 114, 82, 82, F0 - 2048, F0 - 3072, 'oak', 'beam_dark', TWALL)
    for c in list(tw.cells):
        tw.cells[c].bands = [(0, 'stone_in')]
    tw.links[(115, 82)] = 'NV'
    tw.opening('NV', 'E', 115 * S, 82 * S, 83 * S, F0 - 3072, F0 - 2048)
    for side, at, a0 in BELFRY:
        tw.opening(cy, side, at, a0, a0 + S, OPEN_TOP, OPEN_BOT)
    tower_decor(tw)
    return nv, tw


def box_pew(r, x0, x1, z):
    X0, X1, Z0, Z1 = x0 * S, (x1 + 1) * S, z * S, (z + 1) * S
    t, top = 70, F0 - 512
    r.box('panel', X0, X1, top, F0, Z0, Z0 + t, skip=('bottom', 's'))
    r.box('panel', X0, X1, top, F0, Z1 - t, Z1, skip=('bottom', 'n'))
    r.box('panel', X0, X0 + t, top, F0, Z0 + t, Z1 - t, skip=('bottom', 'w', 'n', 's'))
    r.box('panel', X1 - t, X1, top, F0, Z0 + t, Z1 - t, skip=('bottom', 'e', 'n', 's'))
    r.box({'top': 'oak', 'side': 'panel'}, (x0 + 1) * S - 30, (x0 + 1) * S + 30, top + 40, F0, Z0 + t, Z1 - t,
          skip=('bottom', 'n', 's'))
    r.quad('oak', [(X0 + t, F0, Z1 - t), (X1 - t, F0, Z1 - t), (X1 - t, F0, Z0 + t), (X0 + t, F0, Z0 + t)], (0, -1, 0))
    # Two east-facing seats: the congregation looks down the nave toward the altar.
    # Their short depth leaves the bent knees and shins clear of the front edge.
    for x in (X0, X0 + S):
        r.box('oak', x + 90, x + 305, F0 - 227, F0 - 194, Z0 + t, Z1 - t, skip=('bottom',))
        r.box('oak', x + 90, x + 114, F0 - 590, F0 - 227, Z0 + t, Z1 - t)
        for z in (Z0 + 130, Z1 - 180):
            r.box('oak', x + 130, x + 265, F0 - 194, F0, z, z + 50, skip=('bottom', 'top'))


def seat_pad(r, x, z, height=239):
    """A thin pad supports the taller skeleton without lifting its feet off the floor."""
    r.box('cloth', x - 65, x + 79, F0 - height, F0 - 227, z - 120, z + 120, skip=('bottom',))


def chandelier(r, x, z, y, chain_top):
    r.box('iron', x - 14, x + 14, chain_top, y - 60, z - 14, z + 14, skip=('top', 'bottom'))
    n, rad = 8, 420
    for k in range(n):
        a0, a1 = 2 * math.pi * k / n, 2 * math.pi * (k + 1) / n
        p0 = (x + rad * math.sin(a0), z + rad * math.cos(a0)); p1 = (x + rad * math.sin(a1), z + rad * math.cos(a1))
        xa, xb = sorted((p0[0], p1[0])); za, zb = sorted((p0[1], p1[1]))
        r.box('iron', xa - 18, xb + 18, y - 40, y, za - 18, zb + 18)
        cx, cz = p0
        r.box('candle', cx - 22, cx + 22, y - 260, y - 40, cz - 22, cz + 22, skip=('bottom',))
        r.box('flame', cx - 12, cx + 12, y - 330, y - 260, cz - 12, cz + 12, glow=1.7)
        sx = x + (rad / 2) * math.sin(a0); sz = z + (rad / 2) * math.cos(a0)          # spokes
        r.box('iron', min(x, sx) - 10, max(x, sx) + 10, y - 30, y - 10, min(z, sz) - 10, max(z, sz) + 10)
    r.prism('iron', x, z, y - 90, y + 60, 60, 90, n=8)


def candlestick(r, x, z, base):
    r.prism('gold', x, z, base - 120, base, 50, 90, n=8, cap=False)
    r.prism('gold', x, z, base - 520, base - 120, 26, 26, n=6, cap=False)
    r.prism('gold', x, z, base - 560, base - 520, 70, 40, n=8)
    r.box('candle', x - 26, x + 26, base - 800, base - 560, z - 26, z + 26, skip=('bottom',))
    r.box('flame', x - 13, x + 13, base - 880, base - 800, z - 13, z + 13, glow=1.7)


def nave_decor(r):
    # roofs: boarded slopes, tie beams, king posts, ridge, wall plates
    for zs, sgn in ((80 * S, 1), (85 * S, -1)):
        r.quad('beam', [(115 * S, E, zs), (124 * S, E, zs), (124 * S, R, ZC), (115 * S, R, ZC)],
               (0, 2560, 2048 * sgn))
    for zs, sgn in ((81 * S, 1), (84 * S, -1)):
        r.quad('beam', [(124 * S, E, zs), (127 * S, E, zs), (127 * S, RC, ZC), (124 * S, RC, ZC)],
               (0, 1536, 1280 * sgn))
    for x in (116.5, 118.5, 120.5, 122.5):
        X = x * S
        r.box('beam_dark', X - 130, X + 130, E + 60, E + 330, 80 * S, 85 * S, skip=('n', 's'))
        r.box('beam_dark', X - 90, X + 90, R + 60, E + 60, ZC - 90, ZC + 90, skip=('top', 'bottom'))
        for sgn in (1, -1):                                   # braces from the posts to the rafters
            za = ZC + sgn * 90; zb = ZC + sgn * 1500
            yb = roof_n(zb) + 80
            r.quad('beam_dark', [(X - 70, R + 900, za), (X - 70, yb, zb), (X - 70, yb + 220, zb), (X - 70, R + 1150, za)],
                   (-1, 0, 0))
            r.quad('beam_dark', [(X + 70, R + 900, za), (X + 70, yb, zb), (X + 70, yb + 220, zb), (X + 70, R + 1150, za)],
                   (1, 0, 0))
    r.box('beam_dark', 115 * S, 124 * S, R, R + 200, ZC - 100, ZC + 100, skip=('top', 'e', 'w'))
    r.box('beam_dark', 124 * S, 127 * S, RC, RC + 180, ZC - 90, ZC + 90, skip=('top', 'w', 'e'))
    r.box('beam_dark', 125.5 * S - 120, 125.5 * S + 120, E + 60, E + 300, 81 * S, 84 * S, skip=('n', 's'))
    for z0, z1 in ((80 * S, 80 * S + 200), (85 * S - 200, 85 * S)):
        r.box('beam_dark', 115 * S, 124 * S, E, E + 260, z0, z1, skip=('top', 'e', 'w'))
    # the chancel arch: the wall above it, seen from both sides
    zs = [81 * S + (3 * S) * k / 12 for k in range(13)]
    for za, zb in zip(zs[:-1], zs[1:]):
        r.quad('whitewash', [(124 * S, RC, za), (124 * S, RC, zb), (124 * S, arch(zb), zb), (124 * S, arch(za), za)],
               (-1, 0, 0))
        if roof_c(za) < arch(za) - 1 or roof_c(zb) < arch(zb) - 1:
            r.quad('whitewash', [(124 * S, roof_c(za), za), (124 * S, roof_c(zb), zb), (124 * S, arch(zb), zb),
                                 (124 * S, arch(za), za)], (1, 0, 0))
        for nx in (-1, 1):                                     # a stone moulding along the arch
            X = 124 * S + nx * 6
            r.quad('stone_base', [(X, arch(za) - 110, za), (X, arch(zb) - 110, zb), (X, arch(zb), zb), (X, arch(za), za)],
                   (nx, 0, 0))
    for z in (81 * S, 84 * S):                                 # responds under the springs
        for nx in (-1, 1):
            X = 124 * S + nx * 6
            r.quad('stone_base', [(X, E, z - 110), (X, E, z + 110), (X, F0, z + 110), (X, F0, z - 110)], (nx, 0, 0))
    # windows
    for xc in (116.5, 120.5, 122.5):
        r.lancet('S', 80 * S, xc * S, 560, F0 - 1536, F0 - 2900, F0 - 3360, glow=1.05)
    for xc in (117.5, 119.5, 121.5, 123.5):
        r.lancet('N', 85 * S, xc * S, 560, F0 - 1536, F0 - 2900, F0 - 3360, glow=1.05)
    r.lancet('S', 81 * S, 125.5 * S, 448, F0 - 1792, F0 - 2900, F0 - 3300, glow=1.05)
    r.lancet('N', 84 * S, 125.5 * S, 448, F0 - 1792, F0 - 2900, F0 - 3300, glow=1.05)
    r.lancet('E', 127 * S, ZC, 1280, F0 - 2304, F0 - 3600, F0 - 4300, glow=1.1, fw=128)
    for dz in (-213, 213):                                     # mullions of the east window
        r.box('stone_base', 127 * S - 40, 127 * S - 2, F0 - 3700, F0 - 2304, ZC + dz - 45, ZC + dz + 45,
              skip=('e', 'bottom', 'top'))
    # the door: a pointed head inside, a stone frame
    r.wall_rect('stone_base', 'S', 80 * S, DOOR_X * S - 140, DOOR_X * S, DOOR_TOP - 140, F0, off=4)
    r.wall_rect('stone_base', 'S', 80 * S, (DOOR_X + 1) * S, (DOOR_X + 1) * S + 140, DOOR_TOP - 140, F0, off=4)
    r.wall_rect('stone_base', 'S', 80 * S, DOOR_X * S, (DOOR_X + 1) * S, DOOR_TOP - 140, DOOR_TOP, off=4)
    # altar: cross, candlesticks; reredos; altar step frontal stripe
    ab = F0 - 768
    X = 126.72 * S
    r.box('gold', X - 35, X + 35, ab - 900, ab, ZC - 35, ZC + 35)
    r.box('gold', X - 35, X + 35, ab - 700, ab - 630, ZC - 230, ZC + 230)
    for dz in (-330, 330):
        candlestick(r, 126.65 * S, ZC + dz, ab)
    r.wall_rect('frame', 'E', 127 * S, 81.55 * S, 83.45 * S, F0 - 2250, F0 - 780, off=6)
    r.wall_rect('relief2', 'E', 127 * S, 81.7 * S, 83.3 * S, F0 - 2120, F0 - 900, off=10, tint=(1.1, 0.95, 0.6))
    r.wall_rect('gold', 'W', 126 * S, 82.15 * S, 82.85 * S, F0 - 740, F0 - 300, off=4)
    # chancel: altar rail
    Xr = 125 * S + 300
    r.box('oak', Xr - 40, Xr + 40, F0 - 256 - 720, F0 - 256 - 660, 81 * S + 60, 84 * S - 60)
    for k in range(13):
        zz = 81 * S + 120 + k * (3 * S - 240) / 12
        r.box('oak', Xr - 18, Xr + 18, F0 - 256 - 660, F0 - 256, zz - 18, zz + 18, skip=('top', 'bottom'))
    # organ pipes over the case, against the north wall
    for k in range(9):
        x = 116 * S + 90 + k * 105
        h = 900 + 700 * (1 - abs(k - 4) / 4)
        r.prism('gold', x, 85 * S - 110, F0 - 2048 - h, F0 - 2048, 44, 44, n=6)
        r.prism('iron', x, 85 * S - 110, F0 - 2048 - 140, F0 - 2048 - 100, 46, 46, n=6, cap=False)
    r.box('oak', 116 * S, 117 * S, F0 - 2048 - 200, F0 - 2048, 85 * S - 300, 85 * S - 200, skip=('bottom', 'n'))
    r.box('oak', 116 * S + 150, 117 * S - 150, F0 - 768 - 380, F0 - 768, 84 * S - 120, 84 * S, skip=('bottom', 'n'))
    r.box('linen', 116 * S + 170, 117 * S - 170, F0 - 768 - 60, F0 - 768 - 20, 84 * S - 260, 84 * S - 120)
    # gallery balustrade
    Xg = 116 * S
    r.box('oak', Xg - 70, Xg, F0 - 2048 - 760, F0 - 2048 - 690, 80 * S, 84 * S, skip=('n', 's'))
    for k in range(17):
        zz = 80 * S + 100 + k * (4 * S - 200) / 16
        r.box('oak', Xg - 50, Xg - 20, F0 - 2048 - 690, F0 - 2048, zz - 15, zz + 15, skip=('top', 'bottom'))
    # font by the door, lectern, pulpit sounding board and rail
    fx, fz = 116.5 * S, 80.5 * S
    r.prism('stone_base', fx, fz, F0 - 200, F0, 260, 300, n=8)
    r.prism('ashlar', fx, fz, F0 - 680, F0 - 200, 150, 170, n=8, cap=False)
    r.prism('ashlar', fx, fz, F0 - 1000, F0 - 680, 400, 260, n=8)
    r.prism('lead', fx, fz, F0 - 1010, F0 - 1000, 330, 330, n=8)
    lx, lz = 123.3 * S, 81.5 * S
    r.prism('gold', lx, lz, F0 - 120, F0, 120, 160, n=8)
    # An open reading desk; the robed vicar has empty, folded hands.
    r.prism('gold', lx, lz, F0 - 420, F0 - 120, 30, 30, n=6, cap=False)
    r.quad('oak', [(lx - 260, F0 - 420, lz + 260), (lx + 100, F0 - 480, lz + 260),
                   (lx + 100, F0 - 480, lz - 260), (lx - 260, F0 - 420, lz - 260)], (-.16, -1, 0))
    r.quad('linen', [(lx - 180, F0 - 445, lz + 160), (lx + 60, F0 - 485, lz + 160),
                     (lx + 60, F0 - 485, lz - 160), (lx - 180, F0 - 445, lz - 160)], (-.16, -1, 0))
    r.box('oak', 123 * S + 80, 124 * S - 80, F0 - 3000, F0 - 2880, 83 * S + 80, 84 * S - 80)
    r.box('oak', 123 * S + 480, 123 * S + 520, F0 - 2880, F0 - 1024, 84 * S - 60, 84 * S - 20, skip=('top', 'bottom'))
    for z0, z1, x0, x1 in ((83 * S, 83 * S + 50, 123 * S, 124 * S), (83 * S, 84 * S, 123 * S, 123 * S + 50)):
        r.box('panel', x0, x1, F0 - 1024 - 420, F0 - 1024, z0, z1, skip=('bottom',))
    # memorial tablets on the walls
    r.wall_rect('frame', 'N', 85 * S, 116.7 * S - 900, 116.7 * S - 300, F0 - 2560, F0 - 1900, off=4) \
        if False else None
    for side, at, a in (('S', 80 * S, 121.5 * S), ('N', 85 * S, 118.5 * S), ('N', 85 * S, 120.5 * S)):
        r.wall_rect('frame', side, at, a - 280, a + 280, F0 - 2500, F0 - 1820, off=4)
        r.wall_rect('dark_marble', side, at, a - 220, a + 220, F0 - 2440, F0 - 1880, off=8)
    # light
    chandelier(r, 118.5 * S, ZC, F0 - 2700, E + 330)
    chandelier(r, 121.5 * S, ZC, F0 - 2700, E + 330)
    r.light(118.5 * S, F0 - 2900, ZC, 6200, (0.85, 0.7, 0.48), hd=85)
    r.light(121.5 * S, F0 - 2900, ZC, 6200, (0.85, 0.7, 0.48), hd=85)
    r.light(126.2 * S, F0 - 2600, ZC, 3600, (0.95, 0.78, 0.5), hd=30)
    r.light(126.4 * S, F0 - 3100, ZC, 5200, (0.55, 0.6, 0.75), hd=60)
    r.light(120.5 * S, F0 - 2500, 80.7 * S, 4200, (0.6, 0.62, 0.7), hd=40)
    r.light(119.5 * S, F0 - 2500, 84.3 * S, 4200, (0.6, 0.62, 0.7), hd=40)
    r.light(115.6 * S, F0 - 3400, ZC, 3800, (0.7, 0.62, 0.5), hd=50)


def tower_decor(r):
    bx, bz = BELL
    # the bell: a bronze profile, dark inside, a clapper
    prof = BELL_PROFILE
    for (r0, y0), (r1, y1) in zip(prof[:-1], prof[1:]):
        r.prism('bronze', bx, bz, y0, y1, r0, r1, n=16, cap=(y0 == prof[0][1]))
    yl = prof[-1][1]
    n = 16
    for k in range(n):
        a0, a1 = 2 * math.pi * k / n, 2 * math.pi * (k + 1) / n
        pr = prof[-1][0] - 20
        r.quad('iron', [(bx, yl - 400, bz), (bx, yl - 400, bz), (bx + pr * math.sin(a1), yl - 4, bz + pr * math.cos(a1)),
                        (bx + pr * math.sin(a0), yl - 4, bz + pr * math.cos(a0))], (0, 1, 0))
    r.prism('iron', bx, bz, yl - 250, yl + 120, 60, 90, n=8)
    # headstock across the frame, the frame, the rope
    r.box('beam_dark', bx - 170, bx + 170, F0 - 8704, F0 - 8448, bz - 760, bz + 760)
    for dz in (-640, 640):
        r.box('beam_dark', 111 * S, 114 * S, F0 - 8990, F0 - 8704, bz + dz - 130, bz + dz + 130, skip=('e', 'w'))
    for dx in (-1100, 1100):
        r.box('beam_dark', bx + dx - 110, bx + dx + 110, F0 - 8990 + 286, TT, bz - 770, bz + 770, skip=('top', 'bottom')) \
            if False else None
    for xx in (111 * S + 140, 114 * S - 140):                  # posts from the frame to the ceiling
        for dz in (-640, 640):
            r.box('beam_dark', xx - 110, xx + 110, TT, F0 - 8990, bz + dz - 110, bz + dz + 110, skip=('top', 'bottom'))
    # a wheel on the headstock's north end, and the rope down the shaft
    wz = bz + 700
    wy = F0 - 8576
    for k in range(16):
        a0, a1 = 2 * math.pi * k / 16, 2 * math.pi * (k + 1) / 16
        p0 = (bx + 620 * math.sin(a0), wy + 620 * math.cos(a0)); p1 = (bx + 620 * math.sin(a1), wy + 620 * math.cos(a1))
        xa, xb = sorted((p0[0], p1[0])); ya, yb = sorted((p0[1], p1[1]))
        r.box('beam_dark', xa - 25, xb + 25, ya - 25, yb + 25, wz - 30, wz + 30)
    for a in (0, math.pi / 2):
        r.box('beam_dark', bx - 620 * abs(math.sin(a)) - 20, bx + 620 * abs(math.sin(a)) + 20,
              wy - 620 * abs(math.cos(a)) - 20, wy + 620 * abs(math.cos(a)) + 20, wz - 20, wz + 20)
    rx, rz = bx + 600, bz + 300
    r.box('oak', rx - 18, rx + 18, wy, F0 - 1400, rz - 18, rz + 18, skip=('top',))
    r.box('cloth', rx - 34, rx + 34, F0 - 2300, F0 - 1700, rz - 34, rz + 34)          # the sally
    # belfry openings: a mullion, a sill, a stone surround inside
    for side, at, a0 in BELFRY:
        a1 = a0 + S
        c = (a0 + a1) / 2
        if side in ('S', 'N'):
            r.box('stone_base', c - 60, c + 60, OPEN_TOP, OPEN_BOT, at - 80, at + 80)
            r.box('stone_base', a0, a1, OPEN_BOT - 40, OPEN_BOT + 40, at - 120, at + 120, skip=('e', 'w'))
        else:
            r.box('stone_base', at - 80, at + 80, OPEN_TOP, OPEN_BOT, c - 60, c + 60)
            r.box('stone_base', at - 120, at + 120, OPEN_BOT - 40, OPEN_BOT + 40, a0, a1, skip=('n', 's'))
        r.wall_rect('stone_base', side, at, a0 - 110, a0, OPEN_TOP - 110, OPEN_BOT + 40, off=4)
        r.wall_rect('stone_base', side, at, a1, a1 + 110, OPEN_TOP - 110, OPEN_BOT + 40, off=4)
        r.wall_rect('stone_base', side, at, a0, a1, OPEN_TOP - 110, OPEN_TOP, off=4)
    # the passage's arch and a lantern at the landing; the lever's plate
    r.wall_rect('stone_base', 'W', 114 * S, 82 * S - 110, 82 * S, F0 - 3072 - 110, F0 - 2048, off=4) if False else None
    lx, lz = 113.5 * S, 82.5 * S
    r.box('iron', lx - 8, lx + 8, TT, F0 - 3200, lz - 8, lz + 8, skip=('top', 'bottom'))
    r.box('iron', lx - 110, lx + 110, F0 - 3220, F0 - 3180, lz - 110, lz + 110)
    r.box('flame', lx - 70, lx + 70, F0 - 3180, F0 - 2980, lz - 70, lz + 70, glow=1.5)
    r.box('iron', lx - 110, lx + 110, F0 - 2980, F0 - 2940, lz - 110, lz + 110)
    r.wall_rect('dark_marble', 'E', 114 * S, 81.15 * S, 81.85 * S, F0 - 6912 - 1100, F0 - 6912 - 250, off=3)
    # light
    r.light(113.5 * S, F0 - 3000, 82.5 * S, 3800, (0.95, 0.72, 0.45), hd=30)
    r.light(111.5 * S, F0 - 5600, 82.5 * S, 4400, (0.55, 0.55, 0.55), hd=30)
    r.light(112.5 * S, F0 - 8300, 81.3 * S, 4600, (0.75, 0.78, 0.85), hd=24)
    r.light(112.5 * S, F0 - 8300, 83.7 * S, 4600, (0.75, 0.78, 0.85), hd=24)
    r.light(111.3 * S, F0 - 8300, 82.5 * S, 4600, (0.75, 0.78, 0.85), hd=24)
    r.light(113.5 * S, F0 - 8400, 81.5 * S, 3200, (0.9, 0.8, 0.6), hd=16)


# ---------------------------------------------------------------- exterior (drawn by the churchyard room)
class Faces:
    """world faces [(material, pts TL TR BR BL, outward normal)] (the materials of interior.MATS)"""

    def __init__(self):
        self.f = []

    def quad(self, mat, pts, n):
        n = np.asarray(n, float)
        self.f.append((mat, [tuple(map(float, p)) for p in pts], n / np.linalg.norm(n)))

    def box(self, mat, x0, x1, y0, y1, z0, z1, skip=()):
        m = (lambda k: mat.get(k, mat.get('side'))) if isinstance(mat, dict) else (lambda k: mat)
        if 'top' not in skip:
            self.quad(m('top'), [(x0, y0, z1), (x1, y0, z1), (x1, y0, z0), (x0, y0, z0)], (0, -1, 0))
        if 'bottom' not in skip:
            self.quad(m('bottom'), [(x1, y1, z1), (x0, y1, z1), (x0, y1, z0), (x1, y1, z0)], (0, 1, 0))
        for k, n, pts in (('e', (1, 0, 0), [(x1, y0, z0), (x1, y0, z1), (x1, y1, z1), (x1, y1, z0)]),
                          ('w', (-1, 0, 0), [(x0, y0, z1), (x0, y0, z0), (x0, y1, z0), (x0, y1, z1)]),
                          ('n', (0, 0, 1), [(x1, y0, z1), (x0, y0, z1), (x0, y1, z1), (x1, y1, z1)]),
                          ('s', (0, 0, -1), [(x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0)])):
            if k not in skip:
                self.quad(m(k), pts, n)


def _pt(axis, at, a, y, off=0.0):
    return (at + off, y, a) if axis == 'x' else (a, y, at + off)


def facade(Fc, axis, at, out, a0, a1, top0, top1, holes=(), bottom=None, plinth=F0 - 320):
    """a wall face on the plane axis = at (outward normal sign out along that axis) from a0 to a1 along the other
    axis; top linear from top0 to top1; bottom: None = the ground (country.Y) else a function of a; holes:
    [(h0, h1, ytop, ybot)] spanning whole pieces; stone above the plinth line, stone_base below"""
    n = (out, 0, 0) if axis == 'x' else (0, 0, out)
    cuts = {a0, a1} | {k * S for k in range(int(a0 // S) + 1, int(math.ceil(a1 / S)))}
    for h in holes:
        cuts |= {h[0], h[1]}
    cuts = sorted(c for c in cuts if a0 <= c <= a1)
    top = lambda a: top0 + (top1 - top0) * (a - a0) / (a1 - a0)
    for pa, pb in zip(cuts[:-1], cuts[1:]):
        if bottom is None:
            ga = float(K.Y(*((at, pa) if axis == 'x' else (pa, at)))) + 64
            gb = float(K.Y(*((at, pb) if axis == 'x' else (pb, at)))) + 64
        else:
            ga, gb = bottom(pa), bottom(pb)
        bands = [(top(pa), top(pb), ga, gb)]
        for h0, h1, yt, yb in holes:
            if h0 <= pa and pb <= h1:
                bands = [(t0, t1, b0, b1) for t0, t1, b0, b1 in bands]
                new = []
                for t0, t1, b0, b1 in bands:
                    if yt > max(t0, t1):
                        new.append((t0, t1, min(yt, b0), min(yt, b1)))
                    if yb < min(b0, b1):
                        new.append((max(yb, t0), max(yb, t1), b0, b1))
                bands = new
        for t0, t1, b0, b1 in bands:
            if bottom is None and max(b0, b1) > plinth and min(t0, t1) < plinth:
                pl0, pl1 = max(plinth, t0), max(plinth, t1)
                Fc.quad('stone', [_pt(axis, at, pa, t0), _pt(axis, at, pb, t1), _pt(axis, at, pb, pl1),
                                  _pt(axis, at, pa, pl0)], n)
                Fc.quad('stone_base', [_pt(axis, at, pa, pl0), _pt(axis, at, pb, pl1), _pt(axis, at, pb, b1),
                                       _pt(axis, at, pa, b0)], n)
            elif b0 - t0 > 1 or b1 - t1 > 1:
                Fc.quad('stone', [_pt(axis, at, pa, t0), _pt(axis, at, pb, t1), _pt(axis, at, pb, b1),
                                  _pt(axis, at, pa, b0)], n)


def ext_lancet(Fc, axis, at, out, c, w, sill, spring, apex, fw=96):
    """a window seen from outside: dark glass and a surround, just proud of the wall"""
    n = (out, 0, 0) if axis == 'x' else (0, 0, out)
    P = lambda a, y, o: _pt(axis, at, a, y, out * o)
    a0, a1 = c - w / 2, c + w / 2
    Fc.quad('glass', [P(a0, spring, 6), P(a1, spring, 6), P(a1, sill, 6), P(a0, sill, 6)], n)
    Fc.quad('glass', [P(c, apex, 6), P(c, apex, 6), P(a1, spring, 6), P(a0, spring, 6)], n)
    for pts in ([P(a0 - fw, spring, 10), P(a0, spring, 10), P(a0, sill + fw, 10), P(a0 - fw, sill + fw, 10)],
                [P(a1, spring, 10), P(a1 + fw, spring, 10), P(a1 + fw, sill + fw, 10), P(a1, sill + fw, 10)],
                [P(a0 - fw - 40, sill, 10), P(a1 + fw + 40, sill, 10), P(a1 + fw + 40, sill + fw, 10),
                 P(a0 - fw - 40, sill + fw, 10)],
                [P(a0 - fw, spring, 10), P(c, apex - fw, 10), P(c, apex, 10), P(a0, spring, 10)],
                [P(c, apex - fw, 10), P(a1 + fw, spring, 10), P(a1, spring, 10), P(c, apex, 10)]):
        Fc.quad('stone_base', pts, n)


def exterior():
    """the church seen from the churchyard, and the lychgate"""
    Fc = Faces()
    gy = lambda x, z: float(K.Y(x, z))
    # nave
    facade(Fc, 'z', 80 * S, -1, 115 * S, 124 * S, E, E, holes=[(DOOR_X * S, (DOOR_X + 1) * S, DOOR_TOP, 1e9)])
    facade(Fc, 'z', 85 * S, 1, 115 * S, 124 * S, E, E)
    facade(Fc, 'x', 115 * S, -1, 80 * S, 81 * S, E, roof_n(81 * S))
    facade(Fc, 'x', 115 * S, -1, 84 * S, 85 * S, roof_n(84 * S), E)
    facade(Fc, 'x', 124 * S, 1, 80 * S, 81 * S, E, roof_n(81 * S))
    facade(Fc, 'x', 124 * S, 1, 84 * S, 85 * S, roof_n(84 * S), E)
    facade(Fc, 'x', 124 * S, 1, 81 * S, ZC, roof_n(81 * S), R, bottom=roof_c)
    facade(Fc, 'x', 124 * S, 1, ZC, 84 * S, R, roof_n(84 * S), bottom=roof_c)
    # chancel
    facade(Fc, 'z', 81 * S, -1, 124 * S, 127 * S, E, E)
    facade(Fc, 'z', 84 * S, 1, 124 * S, 127 * S, E, E)
    facade(Fc, 'x', 127 * S, 1, 81 * S, ZC, E, RC)
    facade(Fc, 'x', 127 * S, 1, ZC, 84 * S, RC, E)
    # tower
    holes = lambda a0: [(a0, a0 + S, OPEN_TOP, OPEN_BOT)]
    facade(Fc, 'z', 81 * S, -1, 111 * S, 115 * S, TOP - PARA, TOP - PARA, holes=holes(112 * S))
    facade(Fc, 'z', 84 * S, 1, 111 * S, 115 * S, TOP - PARA, TOP - PARA, holes=holes(112 * S))
    facade(Fc, 'x', 111 * S, -1, 81 * S, 84 * S, TOP - PARA, TOP - PARA, holes=holes(82 * S))
    facade(Fc, 'x', 115 * S, 1, 81 * S, ZC, TOP - PARA, TOP - PARA, bottom=lambda a: roof_n(a) + 40)
    facade(Fc, 'x', 115 * S, 1, ZC, 84 * S, TOP - PARA, TOP - PARA, bottom=lambda a: roof_n(a) + 40)
    Fc.quad('lead', [(111 * S, TOP, 84 * S), (115 * S, TOP, 84 * S), (115 * S, TOP, 81 * S), (111 * S, TOP, 81 * S)],
            (0, -1, 0))
    tower_top(Fc)
    for y in (F0 - 4200, OPEN_BOT + 200):                      # string courses
        Fc.box('stone_base', 111 * S - 70, 115 * S + 70, y - 110, y, 81 * S - 70, 81 * S, skip=('n',))
        Fc.box('stone_base', 111 * S - 70, 115 * S + 70, y - 110, y, 84 * S, 84 * S + 70, skip=('s',))
        Fc.box('stone_base', 111 * S - 70, 111 * S, y - 110, y, 81 * S, 84 * S, skip=('e', 'n', 's'))
    for side, at, a0 in BELFRY:                                # surrounds of the belfry openings
        axis = 'x' if side in ('E', 'W') else 'z'
        out = -1 if side in ('S', 'W') else 1
        n = (out, 0, 0) if axis == 'x' else (0, 0, out)
        P = lambda a, y: _pt(axis, at, a, y, out * 8)
        a1 = a0 + S
        for pa, pb, yt, yb in ((a0 - 120, a0, OPEN_TOP - 120, OPEN_BOT + 60), (a1, a1 + 120, OPEN_TOP - 120, OPEN_BOT + 60),
                               (a0, a1, OPEN_TOP - 120, OPEN_TOP), (a0 - 120, a1 + 120, OPEN_BOT, OPEN_BOT + 60)):
            Fc.quad('stone_base', [P(pa, yt), P(pb, yt), P(pb, yb), P(pa, yb)], n)
    # a clock on the south face
    cx, cy, cz = 113 * S, F0 - 6300, 81 * S - 10
    for k in range(12):
        a0, a1 = 2 * math.pi * k / 12, 2 * math.pi * (k + 1) / 12
        Fc.quad('gold', [(cx, cy, cz), (cx, cy, cz), (cx + 470 * math.sin(a1), cy - 470 * math.cos(a1), cz),
                         (cx + 470 * math.sin(a0), cy - 470 * math.cos(a0), cz)], (0, 0, -1))
        Fc.quad('linen', [(cx, cy, cz - 4), (cx, cy, cz - 4), (cx + 400 * math.sin(a1), cy - 400 * math.cos(a1), cz - 4),
                          (cx + 400 * math.sin(a0), cy - 400 * math.cos(a0), cz - 4)], (0, 0, -1))
        tx, ty = cx + 350 * math.sin(a0), cy - 350 * math.cos(a0)
        Fc.box('iron', tx - 14, tx + 14, ty - 14, ty + 14, cz - 12, cz - 6, skip=('n',))
    Fc.box('iron', cx - 16, cx + 16, cy - 320, cy, cz - 16, cz - 8, skip=('n',))
    Fc.box('iron', cx, cx + 230, cy - 16, cy + 16, cz - 16, cz - 8, skip=('n',))
    # roofs
    roofs(Fc, 115 * S - 200, 124 * S + 200, 80 * S, 85 * S, E, R)
    roofs(Fc, 124 * S, 127 * S + 200, 81 * S, 84 * S, E, RC)
    # windows
    for xc in (116.5, 120.5, 122.5):
        ext_lancet(Fc, 'z', 80 * S, -1, xc * S, 560, F0 - 1536, F0 - 2900, F0 - 3360)
    for xc in (117.5, 119.5, 121.5, 123.5):
        ext_lancet(Fc, 'z', 85 * S, 1, xc * S, 560, F0 - 1536, F0 - 2900, F0 - 3360)
    ext_lancet(Fc, 'z', 81 * S, -1, 125.5 * S, 448, F0 - 1792, F0 - 2900, F0 - 3300)
    ext_lancet(Fc, 'z', 84 * S, 1, 125.5 * S, 448, F0 - 1792, F0 - 2900, F0 - 3300)
    ext_lancet(Fc, 'x', 127 * S, 1, ZC, 1280, F0 - 2304, F0 - 3600, F0 - 4300, fw=128)
    ext_lancet(Fc, 'x', 111 * S, -1, ZC, 448, F0 - 3200, F0 - 4300, F0 - 4700)   # the tower's west window
    # the south door: frame, a hood mould, buttresses at the corners
    Z = 80 * S - 8
    for pa, pb, yt, yb in ((DOOR_X * S - 160, DOOR_X * S, DOOR_TOP - 160, F0), ((DOOR_X + 1) * S, (DOOR_X + 1) * S + 160,
                                                                              DOOR_TOP - 160, F0),
                           (DOOR_X * S, (DOOR_X + 1) * S, DOOR_TOP - 160, DOOR_TOP)):
        Fc.quad('stone_base', [(pb, yt, Z), (pa, yt, Z), (pa, yb, Z), (pb, yb, Z)], (0, 0, -1))
    c = (DOOR_X + 0.5) * S
    Fc.quad('stone_base', [(DOOR_X * S - 200, DOOR_TOP - 160, Z - 4), (c, DOOR_TOP - 700, Z - 4),
                           (c, DOOR_TOP - 560, Z - 4), (DOOR_X * S - 40, DOOR_TOP - 160, Z - 4)], (0, 0, -1))
    Fc.quad('stone_base', [(c, DOOR_TOP - 700, Z - 4), ((DOOR_X + 1) * S + 200, DOOR_TOP - 160, Z - 4),
                           ((DOOR_X + 1) * S + 40, DOOR_TOP - 160, Z - 4), (c, DOOR_TOP - 560, Z - 4)], (0, 0, -1))
    for x, z, dx, dz in ((115 * S, 80 * S, -1, -1), (124 * S, 80 * S, 1, -1), (115 * S, 85 * S, -1, 1),
                         (124 * S, 85 * S, 1, 1)):
        x0, x1 = sorted((x, x + dx * 220)); z0, z1 = sorted((z, z + dz * 220))
        g = max(gy(x0, z0), gy(x1, z1)) + 64
        Fc.box('stone_base', x0, x1, F0 - 2600, g, z0, z1, skip=('bottom',))
    lychgate(Fc)
    return Fc.f


def roofs(Fc, x0, x1, z0, z1, eave, ridge, over=256, th=170):
    zc = (z0 + z1) / 2
    hw = (z1 - z0) / 2
    k = (eave - ridge) / hw                                     # drop per unit from the ridge
    for zs, sgn in ((z0, -1), (z1, 1)):
        ze = zs + sgn * over                                    # the eave edge
        ye = eave - th + k * over
        yr = ridge - th
        n = (0, -hw, sgn * (eave - ridge))
        Fc.quad('roof', [(x0, yr, zc), (x1, yr, zc), (x1, ye, ze), (x0, ye, ze)], n)
        Fc.quad('beam_dark', [(x0, ye, ze), (x1, ye, ze), (x1, ye + 140, ze), (x0, ye + 140, ze)], (0, 0, sgn))
        Fc.quad('beam_dark', [(x1, ye + 140, ze), (x0, ye + 140, ze), (x0, eave + 40, zs), (x1, eave + 40, zs)], (0, 1, 0))
    for x, sgn in ((x0, -1), (x1, 1)):                           # verges
        for zs, s2 in ((z0, -1), (z1, 1)):
            ze = zs + s2 * over
            Fc.quad('beam_dark', [(x, ridge - th, zc), (x, ridge - th, zc), (x, eave - th + k * over, ze),
                                  (x, eave - th + k * over + 140, ze)] if False else
                    [(x, ridge - th, zc), (x, eave - th + k * over, ze), (x, eave - th + k * over + 160, ze),
                     (x, ridge - th + 160, zc)], (sgn, 0, 0))
    Fc.box('roof', x0, x1, ridge - th - 90, ridge - th + 20, zc - 90, zc + 90, skip=('bottom',))


def tower_top(Fc):
    """parapet with merlons, four pinnacles and the broach spire"""
    spire(Fc)
    y0 = TOP - PARA
    for (xa, xb, za, zb) in ((111 * S, 115 * S, 81 * S, 81 * S + 160), (111 * S, 115 * S, 84 * S - 160, 84 * S),
                             (111 * S, 111 * S + 160, 81 * S, 84 * S), (115 * S - 160, 115 * S, 81 * S, 84 * S)):
        Fc.box('stone_base', xa, xb, y0 - 60, y0, za, zb, skip=('bottom',))
        L = max(xb - xa, zb - za)
        nm = 5
        for k in range(nm):
            t0 = (k + 0.15) / nm; t1 = (k + 0.55) / nm
            if xb - xa > zb - za:
                Fc.box('stone', xa + L * t0, xa + L * t1, y0 - 420, y0 - 60, za, zb, skip=('bottom',))
            else:
                Fc.box('stone', xa, xb, y0 - 420, y0 - 60, za + L * t0, za + L * t1, skip=('bottom',))
    for x, z in ((111 * S, 81 * S), (115 * S, 81 * S), (111 * S, 84 * S), (115 * S, 84 * S)):
        Fc.box('stone', x - 200, x + 200, y0 - 900, y0, z - 200, z + 200, skip=('bottom',))
        apex = (x, y0 - 2300, z)
        for (ax, az), (bx, bz), n in ((((x - 200), (z - 200)), ((x + 200), (z - 200)), (0, -0.3, -1)),
                                      (((x + 200), (z - 200)), ((x + 200), (z + 200)), (1, -0.3, 0)),
                                      (((x + 200), (z + 200)), ((x - 200), (z + 200)), (0, -0.3, 1)),
                                      (((x - 200), (z + 200)), ((x - 200), (z - 200)), (-1, -0.3, 0))):
            Fc.quad('stone', [apex, apex, (bx, y0 - 900, bz), (ax, y0 - 900, az)], n)


def spire(Fc):
    """A slender stone octagon; short courses keep the texture scale at the tip."""
    cx, cz = 113 * S, ZC
    apothem = 960.0                 # 416 units clear of the inner north/south parapet

    def radius(h):
        t = h / SPIRE_H
        return apothem * (1 - t) * (1 + 0.10 * t)   # slight entasis

    def ring(h, extra=0):
        a = radius(h) + extra + (32 if h in (3648, 7232) else 0)
        b = a * (math.sqrt(2) - 1)
        return [(cx + x, TOP - h, cz + z) for x, z in
                ((a, b), (b, a), (-b, a), (-a, b), (-a, -b), (-b, -a), (b, -a), (a, -b))]

    def face(mat, pts, normal=None):
        q = np.asarray(pts, float)
        n = np.cross(q[2] - q[0], q[1] - q[0]) + np.cross(q[3] - q[0], q[2] - q[0])
        if normal is not None:
            n = np.asarray(normal, float)
        elif np.dot(n, np.mean(q, axis=0) - np.array([cx, np.mean(q, axis=0)[1], cz])) < 0:
            n = -n
        Fc.quad(mat, pts, n)

    def course(h0, h1, e0=0, e1=0, mat='stone'):
        lo, hi = ring(h0, e0), ring(h1, e1)
        for k in range(8):
            j = (k + 1) % 8
            face(mat, [hi[j], hi[k], lo[k], lo[j]])

    # Broaches rise from a small square foot to the octagon above the parapet.
    lo, hi = ring(0), ring(640)
    for k in range(0, 8, 2):
        j = (k + 1) % 8
        corner = (cx + math.copysign(apothem, lo[k][0] - cx), TOP,
                  cz + math.copysign(apothem, lo[k][2] - cz))
        face('stone_base', [hi[k], hi[j], corner, corner])
        face('stone', [hi[k], hi[k], corner, lo[k]])
        face('stone', [hi[j], hi[j], lo[j], corner])
    levels = sorted({0, SPIRE_H - 180} | set(range(1280, SPIRE_H - 180, 1280)) |
                    {3584, 3584 + 64, 7168, 7168 + 64})
    for h0, h1 in zip(levels, levels[1:]):
        band = any(abs(h0 - h) < 1 for h in (3584, 7168))
        course(h0, h1, mat='stone_base' if band else 'stone')
    course(SPIRE_H - 180, SPIRE_H, mat='stone_base')

    # Gabled lucarnes on the cardinal faces: stone cheeks and a dark inset lancet.
    for h, width, height, depth in ((1900, 420, 680, 230), (6100, 260, 440, 150)):
        for angle in (0, math.pi / 2, math.pi, 3 * math.pi / 2):
            nx, nz = math.sin(angle), math.cos(angle)
            front = radius(h) + depth
            back = radius(h + height + width / 2) - 30
            def p(u, v, d):
                return (cx + nx * d + nz * u, TOP - h - v, cz + nz * d - nx * u)
            w = width / 2
            face('stone_base', [p(-w, height, front), p(w, height, front), p(w, 0, front), p(-w, 0, front)])
            face('glass', [p(-w * .55, height * .8, front + 4), p(w * .55, height * .8, front + 4),
                           p(w * .55, 90, front + 4), p(-w * .55, 90, front + 4)])
            peak = p(0, height + w, front)
            face('stone_base', [peak, peak, p(w, height, front), p(-w, height, front)])
            for sign in (-1, 1):
                face('stone', [p(sign * w, height, front), p(sign * w, height, back),
                               p(sign * w, 0, back), p(sign * w, 0, front)] if sign == 1 else
                              [p(sign * w, height, back), p(sign * w, height, front),
                               p(sign * w, 0, front), p(sign * w, 0, back)], (sign * nz, 0, -sign * nx))
                pts = [p(0, height + w, front + 30), p(0, height + w, back),
                       p(sign * (w + 35), height - 35, back), p(sign * (w + 35), height - 35, front + 30)]
                if sign == -1:
                    pts.reverse()
                face('stone_base', pts, (sign * nz, -1, -sign * nx))
    # Iron rod with a small gilded cross, visible as a warm glint at the crown.
    Fc.box('iron', cx - 16, cx + 16, SPIRE_FINIAL, SPIRE_TOP + 80, cz - 16, cz + 16, skip=('bottom',))
    Fc.box('gold', cx - 28, cx + 28, SPIRE_FINIAL, SPIRE_TOP - 240, cz - 28, cz + 28)
    Fc.box('gold', cx - 210, cx + 210, SPIRE_FINIAL + 150, SPIRE_FINIAL + 206, cz - 28, cz + 28)


def lychgate(Fc):
    g = float(K.Y(113 * S, 75.5 * S))
    xs, zs = (112 * S + 90, 114 * S - 90), (75 * S + 110, 76 * S - 110)
    for x in xs:
        for z in zs:
            gg = float(K.Y(x, z)) + 60
            Fc.box('oak', x - 80, x + 80, g - 2050, gg, z - 80, z + 80, skip=('bottom', 'top'))
            Fc.box('stone_base', x - 130, x + 130, gg - 260, gg, z - 130, z + 130, skip=('bottom',))
    for z in zs:
        Fc.box('beam_dark', 112 * S - 120, 114 * S + 120, g - 2210, g - 2050, z - 90, z + 90)
    for x in xs:
        Fc.box('beam_dark', x - 90, x + 90, g - 2210, g - 2050, zs[0] - 90, zs[1] + 90, skip=('top',))
    ridge, eave = g - 3150, g - 2160
    roofs(Fc, 112 * S - 260, 114 * S + 260, 75 * S - 40, 76 * S + 40, eave, ridge, over=260, th=60)
    for x, nx in ((112 * S - 200, -1), (114 * S + 200, 1)):     # gable boards
        Fc.quad('oak', [(x, ridge - 40, 75.5 * S), (x, ridge - 40, 75.5 * S), (x, eave, 76 * S + 30),
                        (x, eave, 75 * S - 30)], (nx, 0, 0))


def headstone(Fc, sx, sz, cross=False):
    """a headstone at the west of the cell facing east, a kerb before it"""
    x, z = sx * S + 330, (sz + 0.5) * S
    g = float(K.Y(x, z)) + 40
    if cross:
        Fc.box('ashlar', x - 60, x + 60, g - 1100, g, z - 60, z + 60, skip=('bottom',))
        Fc.box('ashlar', x - 60, x + 60, g - 900, g - 780, z - 330, z + 330, skip=('bottom',))
        Fc.box('stone_base', x - 160, x + 160, g - 200, g, z - 200, z + 200, skip=('bottom',))
    else:
        Fc.box('ashlar', x - 70, x + 70, g - 760, g, z - 300, z + 300, skip=('bottom',))
        Fc.box('ashlar', x - 70, x + 70, g - 860, g - 760, z - 200, z + 200, skip=('bottom',))
    gk = float(K.Y(x + 500, z)) + 40
    Fc.box('stone_base', x + 90, x + 640, min(g, gk) - 120, max(g, gk), z - 280, z + 280, skip=('bottom',))
