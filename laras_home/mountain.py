"""The hill track and the gateway: from a gap in the headland's stone hedge a walled track runs south over the downs,
switches back east along the mountain's flank, turns south up into the snow to a walled forecourt, where an Inca
gateway is cut into the cliff, after the entrance in the opening film (SNOW.FMV): two leaning slabs, a carved lintel
hung with icicles (TR1 Caves' own textures), the dark passage behind. The passage runs on north under the mountain
into the tunnel of wallport.py: its side branch down to the end-level trigger (the TRR proxy's home-exit patch makes
Lara's Home end into level 1, Caves, which leads on to Vilcabamba as usual), its main way out onto TR2's Great Wall.

Cells (x east, z north), half-open ranges:
  gate      x 150..152, z 66        the gap in the stone hedge south of the headland
  leg A     x 150..152, z 54..65    walled track over the downs, rising 1, then 2 clicks a sector
  turn 1    x 150..152, z 51..53
  leg B     x 153..162, z 51..53    east along the flank, 2 clicks a sector: rock above, a wall below
  turn 2    x 163..165, z 51..53
  leg C     x 163..165, z 38..50    south, up into the snow
  forecourt x 153..166, z 34..37    level at FLOOR, snow, walled
  lookout   x 149..152, z 34..37    the forecourt's west end, a terrace of the Great Wall (greatwall.py): parapets
                                    (kind gwall) on x 148 and along row z 38 (x 148..162), the cliff tower behind
  gateway   x 155..159, z 33        the carved front, its face at z = 34 sectors; the door x 156..158
  passage   x 156..158, z 22..33    floor FLOOR, ceiling CEIL; open at its north end (row 21: wallport's tunnel)
Rooms MN (x 149..178, z 47..65) and MS (x 149..178, z 22..46) are coast rooms (coastland.ROOMS).
"""
import math

import numpy as np

S = 1024
FLOOR = -76                     # the forecourt and the passage, clicks
CEIL = FLOOR - 12               # the passage ceiling (the door is 3072 high)
CLIFF_TOP = -99                 # the cliff edge above the gateway (row of corners z 33)
TRIG_Z = None                   # the end-level trigger's row: none (it is in wallport's tunnel now)
DOOR = (156, 159)               # door / passage cells x
PASS_Z = (22, 34)               # passage cells z (row 33 is the doorway); row 21 leads into wallport.TUN
OPEN_NORTH = True               # no far wall: the passage goes on into the tunnel
KMIN = 0.55                     # the passage's light deep inside (times the forecourt's ambient), as the tunnel's
GATEWAY = (155, 160)            # cells of row 33 drawn by gateway() instead of the terrain
ZF = 34 * S                     # the gateway's face
SNOW_LO, SNOW_HI = 27, 72       # snow cover from none to all, clicks up

# TR1 HD textures (1\TEX, Caves): used by id, no copy needed
TEXIDS = {'snow': 64, 'snowp1': 76, 'snowp2': 85, 'srock': 72, 'srock2': 73, 'srock3': 66, 'gstone': 74,
          'gstone2': 107,
          'snowstone': 82, 'frz_l': 100, 'frz_m1': 101, 'frz_m2': 102, 'frz_r': 104, 'relief_a': 112,
          'relief_b': 111, 'band': 113, 'cave_floor': 81}


def bz(z):
    """leg A's rise toward the south (clicks added to the headland's W profile)"""
    z = min(z, 66)
    if z >= 58:
        return -3 - (66 - z)
    return -11 - 2 * (58 - max(z, 54))


def walk_corners(W):
    """(cx, cz) -> clicks of every walkable corner"""
    out = {}

    def rect(x0, x1, z0, z1, f):              # cells x0..x1-1, z0..z1-1 -> corners x0..x1, z0..z1
        for cx in range(x0, x1 + 1):
            for cz in range(z0, z1 + 1):
                v = f(cx, cz)
                assert out.get((cx, cz), v) == v, ((cx, cz), out[(cx, cz)], v)
                out[(cx, cz)] = v
    rect(150, 153, 54, 67, lambda x, z: W[x] + bz(z))       # the gate (row 66) and leg A
    rect(150, 153, 51, 54, lambda x, z: W[x] - 19)           # turn 1
    rect(153, 163, 51, 54, lambda x, z: -30 - 2 * (x - 153))
    rect(163, 166, 51, 54, lambda x, z: -50)
    rect(163, 166, 38, 51, lambda x, z: -50 - 2 * (51 - z))
    rect(149, 167, 34, 38, lambda x, z: FLOOR)
    return out


WALLS_LOW = ([(149, z) for z in range(51, 66)] + [(153, z) for z in range(54, 66)] +
             [(x, 54) for x in range(154, 167)] + [(166, z) for z in range(51, 54)])
WALLS_SNOW = ([(166, z) for z in range(38, 51)] + [(166, 38), (167, 38)] + [(167, z) for z in range(34, 38)])
WALLS_GW = [(148, z) for z in range(34, 39)] + [(x, 38) for x in range(149, 163)]   # the Great Wall's parapets


def kinds(K):
    for sx in range(150, 153):
        K[(sx, 66)] = 'mpath'                                 # the gap in the headland's stone hedge
        for sz in range(51, 66):
            K[(sx, sz)] = 'mpath'
    for sx in range(153, 166):
        for sz in range(51, 54):
            K[(sx, sz)] = 'mpath'
    for sx in range(163, 166):
        for sz in range(38, 51):
            K[(sx, sz)] = 'mpath'
    for sx in range(149, 167):
        for sz in range(34, 38):
            K[(sx, sz)] = 'mpath'
    for c in WALLS_LOW:
        K[c] = 'cwall'
    for c in WALLS_SNOW:
        K[c] = 'swall'
    for c in WALLS_GW:
        K[c] = 'gwall'
    for sx in range(DOOR[0], DOOR[1]):
        for sz in range(PASS_Z[0], PASS_Z[1]):
            K[(sx, sz)] = 'tunnel'


def anchors(put, W, fbm):
    """heights of the track (walkable), the wall bases, the rock above the track, the cliff and the peak"""
    wc = walk_corners(W)
    for (cx, cz), v in wc.items():
        put(cx, cz, v, True)
    done = set(wc)

    def soft(cx, cz, v):
        if (cx, cz) not in done:
            put(cx, cz, v); done.add((cx, cz))
    # wall bases: the outer corners of a wall cell as high as the track beside it, so walls stand level
    for sx, sz in WALLS_LOW + WALLS_SNOW + WALLS_GW:
        near = [wc[c] for c in ((sx, sz), (sx + 1, sz), (sx, sz + 1), (sx + 1, sz + 1)) if c in wc]
        if not near:
            near = [FLOOR]
        for c in ((sx, sz), (sx + 1, sz), (sx, sz + 1), (sx + 1, sz + 1)):
            soft(*c, min(near))
    # rock above the track: 9 clicks up within a sector south of leg B / turn 1 and west of leg C
    for cx in range(149, 164):
        soft(cx, 50, wc.get((max(cx, 150), 51), -30) - 9)
    for cz in range(40, 50):                         # (rising out of the forecourt's wall at its south end)
        soft(162, cz, wc[(163, cz)] - (4, 7)[cz - 40] if cz < 42 else wc[(163, cz)] - 9)
    # the cliff over the forecourt
    for cx in range(150, 170):
        soft(cx, 33, CLIFF_TOP + (0 if GATEWAY[0] <= cx <= GATEWAY[1] else 1.5 * fbm(cx * 0.7, 3.3, 41)))
    # the rock over the passage: at least 14 clicks over its floor, rising into the massif
    for cx in range(GATEWAY[0], GATEWAY[1] + 1):
        for cz in range(PASS_Z[0] - 1, PASS_Z[1] - 1):
            soft(cx, cz, min(CLIFF_TOP - 3 - 1.6 * (33 - cz), massif(cx, cz, fbm)))
    # the massif: everything more than 46 clicks up is its shape (the field relaxes the slopes below it)
    for cx in range(134, 178):
        for cz in range(14, 48):
            h = massif(cx, cz, fbm)
            if h < -46:
                soft(cx, cz, h)


# summits (corner x, z, clicks): the peak over the gateway, a range west and south of it falling to the sea
PEAKS = ((159, 28, -126), (155, 29, -114), (163, 29, -114), (151, 26, -104), (168, 26, -96), (157, 22, -118),
         (162, 21, -108), (152, 20, -100), (146, 29, -102), (143, 24, -116), (139, 31, -88), (147, 19, -104),
         (141, 38, -72), (169, 31, -86), (166, 18, -80), (171, 22, -72), (137, 20, -62))


def massif(cx, cz, fbm):
    """the mountain's height at a corner: rounded summits (gentle within a sector, then steepening to about
    4 clicks a sector), ridged by noise"""
    h = min(v + 1.6 * d * d if d < 1.2 else v + 2.3 + 4.0 * (d - 1.2) ** 1.08
            for px, pz, v in PEAKS for d in (math.hypot(cx - px, cz - pz),))
    h = h + 3.0 * fbm(cx * 0.45, cz * 0.45, 71) - 2.0 * abs(fbm(cx * 0.9, cz * 0.9, 73))
    return h if h > -116 else -116 - 0.5 * (-116 - h)        # 16-bit heights: the summit stays under -124


def sector(cell):
    """(floor, ceiling, floordata functions) of a passage sector, else None"""
    sx, sz = cell
    if not (DOOR[0] <= sx < DOOR[1] and PASS_Z[0] <= sz < PASS_Z[1]):
        return None
    funcs = []
    if TRIG_Z is not None and sz == TRIG_Z:     # trigger (type 0), all-bits mask, one action: end the level (7)
        funcs.append((4, [0x3E00, 0x8000 | (7 << 10)]))
    return FLOOR, CEIL, funcs


def cover(y):
    """how much of the ground is snow at height y (units, y down): none below SNOW_LO clicks up, all above SNOW_HI.
    The climb: grass and gravel on leg A, the first patches along leg B, half at the second turn, then more and
    more until the forecourt and the peak are all snow"""
    t = float(np.clip((-float(y) / 256.0 - SNOW_LO) / (SNOW_HI - SNOW_LO), 0, 1))
    return t * t * (3 - 2 * t)


def patch(x, z, fbm):
    """0..1, coherent over a few sectors: where the snow lies first (low values) and last"""
    x = (math.floor(float(x) / 512.0) + 0.5) * 512.0      # in 512 blocks, so the first patches are not scraps
    z = (math.floor(float(z) / 512.0) + 0.5) * 512.0
    return float(np.clip((0.5 + 0.5 * fbm(x / 3400.0, z / 3400.0, 61, 3) - 0.22) / 0.56, 0, 1))


def snowy(x, z, y, fbm):
    return patch(x, z, fbm) < cover(y)


def rock_mat(mat, x, z, ytop, fbm):
    """the rock of a cliff cell: bare, then snow-capped ledges (66), then snow-hung blocks (72 / 73)"""
    if snowy(x, z, ytop, fbm):
        return 's' + mat
    if cover(ytop) > 0.18:
        return 'srock3'
    return mat


def snow_mat(x, z):
    """which snow picture a forecourt / upper track quad gets: prints here and there, wolves near the door"""
    h = (int(x // 2048) * 73856093 ^ int(z // 2048) * 19349663) & 0xFFFF
    if abs(x - 157.5 * S) < 2.5 * S and z < 37 * S and h % 3:
        return 'snowp2'
    return ('snow', 'snowp1', 'snow', 'snowp2')[h % 4]


# ---------------------------------------------------------------- the gateway and the passage (HD)
def _face(T, P4, n, layer, Tu, Tv, **kw):
    """a planar quad P4 (a0, a1, b1, b0: bottom left, bottom right, top right, top left as seen from outside) cut
    into pieces no bigger than Tu x Tv, each mapped onto the texture (u along a0->a1, v from the top down)"""
    P4 = [np.asarray(p, float) for p in P4]
    lu = max(np.linalg.norm(P4[1] - P4[0]), np.linalg.norm(P4[2] - P4[3]))
    lv = max(np.linalg.norm(P4[3] - P4[0]), np.linalg.norm(P4[2] - P4[1]))
    nu, nv = max(1, math.ceil(lu / Tu - 1e-6)), max(1, math.ceil(lv / Tv - 1e-6))

    def at(s, t):                       # s along the bottom/top edges, t from bottom (0) to top (1)
        lo = P4[0] + (P4[1] - P4[0]) * s; hi = P4[3] + (P4[2] - P4[3]) * s
        return lo + (hi - lo) * t
    for i in range(nu):
        s0, s1 = i / nu, (i + 1) / nu
        for j in range(nv):
            t0, t1 = j / nv, (j + 1) / nv
            du = min(1.0, lu / nu / Tu) * 255; dv = min(1.0, lv / nv / Tv) * 255
            P = [at(s0, t0), at(s1, t0), at(s1, t1), at(s0, t1)]
            uv = [(0, dv), (du, dv), (du, 0), (0, 0)]
            T.quad(P, n, layer, uv, **kw)


def _norm(P4):
    P = [np.asarray(p, float) for p in P4]
    n = np.cross(P[1] - P[0], P[3] - P[0])
    return n / (np.linalg.norm(n) + 1e-9)


def gateway(T, L, light):
    """the carved front, the slabs, the lintel, the passage (fixed light, darkening inward)"""
    y0, y1 = FLOOR * 256.0, CEIL * 256.0
    yl = y1 - 1100.0                                   # lintel top
    yc = CLIFF_TOP * 256.0                             # the lid over the gateway block
    xa, xb = 154.6 * S, 160.4 * S
    dl0, dr0 = DOOR[0] * S, DOOR[1] * S                # door edges at the floor
    dl1, dr1 = dl0 + 300, dr0 - 300                    # ... at the door top (the jambs lean in)
    g = lambda k: L[k][0]

    def outer(P4, n, layer, Tu=1024, Tv=1024):
        _face(T, P4, n, layer, Tu, Tv)
    zn = (0.0, 0.0, 1.0)
    # the front of the block around the door, the band over the lintel, the lid, the sides
    outer([(xa, y0, ZF), (dl0, y0, ZF), (dl1, y1, ZF), (xa, y1, ZF)], zn, g('gstone2'))
    outer([(dr0, y0, ZF), (xb, y0, ZF), (xb, y1, ZF), (dr1, y1, ZF)], zn, g('gstone2'))
    outer([(xa, yl, ZF), (xb, yl, ZF), (xb, yl - 640, ZF), (xa, yl - 640, ZF)], zn, g('band'), Tu=1450, Tv=640)
    outer([(xa, yl - 640, ZF), (xb, yl - 640, ZF), (xb, yc, ZF), (xa, yc, ZF)], zn, g('gstone2'))
    outer([(xa, y1, ZF), (xb, y1, ZF), (xb, yl, ZF), (xa, yl, ZF)], zn, g('gstone'))        # behind the lintel
    outer([(xa, yc, ZF), (xb, yc, ZF), (xb, yc, 33 * S), (xa, yc, 33 * S)], (0.0, -1.0, 0.0), g('snow'), 2048, 2048)
    outer([(xa, y0, 33 * S), (xa, y0, ZF), (xa, yc, ZF), (xa, yc, 33 * S)], (-1.0, 0.0, 0.0), g('gstone2'))
    outer([(xb, y0, ZF), (xb, y0, 33 * S), (xb, yc, 33 * S), (xb, yc, ZF)], (1.0, 0.0, 0.0), g('gstone2'))
    # the lintel: carved front hung with icicles (four pictures), stone ends and soffit, snow on top
    lx0, lx1, lz = 154.9 * S, 160.1 * S, ZF + 320
    w = (lx1 - lx0) / 4
    for k, key in enumerate(('frz_l', 'frz_m1', 'frz_m2', 'frz_r')):
        P = [(lx0 + k * w, y1, lz), (lx0 + (k + 1) * w, y1, lz), (lx0 + (k + 1) * w, yl, lz), (lx0 + k * w, yl, lz)]
        _face(T, P, zn, g(key), w + 1, 1101)
    outer([(lx0, yl, ZF), (lx1, yl, ZF), (lx1, yl, lz), (lx0, yl, lz)], (0.0, -1.0, 0.0), g('snow'), 2048, 2048)
    outer([(lx0, y1, lz), (lx1, y1, lz), (lx1, y1, ZF), (lx0, y1, ZF)], (0.0, 1.0, 0.0), g('gstone'))
    outer([(lx0, y1, ZF), (lx0, y1, lz), (lx0, yl, lz), (lx0, yl, ZF)], (-1.0, 0.0, 0.0), g('gstone'))
    outer([(lx1, y1, lz), (lx1, y1, ZF), (lx1, yl, ZF), (lx1, yl, lz)], (1.0, 0.0, 0.0), g('gstone'))
    # the slabs: leaning in, a relief near the top of each front
    jz = ZF + 230
    for side, (o0, o1, i0, i1, rel) in (('l', (155.05 * S, 155.45 * S, dl0, dl1, 'relief_a')),
                                        ('r', (159.95 * S, 159.55 * S, dr0, dr1, 'relief_b'))):
        a0, a1 = (o0, i0) if side == 'l' else (i0, o0)          # bottom left/right as seen from the forecourt
        b0, b1 = (o1, i1) if side == 'l' else (i1, o1)
        frt = [(a0, y0, jz), (a1, y0, jz), (b1, y1, jz), (b0, y1, jz)]
        tm = 1.0 - 1100.0 / 3072.0                                  # the relief on the top 1100 units
        mid = lambda p, q: (p[0] + (q[0] - p[0]) * tm, y0 + (y1 - y0) * tm, jz)
        m0, m1 = mid(frt[0], frt[3]), mid(frt[1], frt[2])
        _face(T, [frt[0], frt[1], m1, m0], zn, g('gstone'), 1100, 1024)
        _face(T, [m0, m1, frt[2], frt[3]], zn, g(rel), 1100, 1101)
        # inner face (toward the door) and outer face, from the front back to the block
        for (xb0, xb1), sgn in (((i0, i1), 1 if side == 'l' else -1), ((o0, o1), -1 if side == 'l' else 1)):
            P = [(xb0, y0, ZF), (xb0, y0, jz), (xb1, y1, jz), (xb1, y1, ZF)]
            if sgn < 0:
                P = [P[1], P[0], P[3], P[2]]
            n = _norm(P)
            if n[0] * sgn < 0:
                n = -n
            _face(T, P, n, g('gstone'), 1024, 1024)
    # the passage: leaning walls, ceiling, floor (snow blown in, then the cave floor), the far wall, all dark inward
    zb = PASS_Z[0] * S
    amb = np.array([92, 98, 112], float)

    def dark(P4, n, layer, Tu=1024, Tv=1024):
        P4 = [np.asarray(p, float) for p in P4]
        k = np.array([max(KMIN, np.clip((p[2] - (zb + 600)) / (ZF - zb - 600), 0, 1) ** 1.7) for p in P4])
        Pn = np.array(P4)
        l0, c0 = light(Pn, np.tile(np.asarray(n, float), (4, 1)))
        c = np.maximum(c0, amb * 0.75) * k[:, None]
        l = l0 * 0.35 * k[:, None]
        _face(T, P4, n, layer, Tu, Tv, l=l.mean(0), c=c.mean(0))  # faces are short enough for one colour each

    for za in range(zb, ZF, 512):
        zc = za + 512
        P = [(dl0, y0, za), (dl0, y0, zc), (dl1, y1, zc), (dl1, y1, za)]          # west wall, facing +x
        n = _norm(P)
        dark(P, -n if n[0] < 0 else n, g('gstone' if (za // 1024) % 2 else 'gstone2'))
        P = [(dr0, y0, zc), (dr0, y0, za), (dr1, y1, za), (dr1, y1, zc)]          # east wall, facing -x
        n = _norm(P)
        dark(P, -n if n[0] > 0 else n, g('gstone2' if (za // 1024) % 2 else 'gstone'))
        dark([(dl1, y1, za), (dr1, y1, za), (dr1, y1, zc), (dl1, y1, zc)], (0.0, 1.0, 0.0), g('gstone'))
        dark([(dl0, y0, zc), (dr0, y0, zc), (dr0, y0, za), (dl0, y0, za)], (0.0, -1.0, 0.0),
             g('snow' if za >= ZF - 512 else 'cave_floor'))
    if not OPEN_NORTH:
        dark([(dr0, y0, zb), (dl0, y0, zb), (dl1, y1, zb), (dr1, y1, zb)], zn, g('cave_floor'))
    return dict(door=(dl0, dr0), y=(y0, y1, yl, yc))


# ---------------------------------------------------------------- falling snow near the top
SNOWFALL_PARAMS = ((1, (0.011, -0.055, 0.0, 0.0)), (1, (-0.007, -0.034, 0.0, 0.0)))


def make_snowfall(out_dir):
    """a tileable picture of flakes on black (additive), 512 px: a few big soft ones, many small"""
    import os
    from PIL import Image
    rng = np.random.default_rng(7)
    N = 512
    img = np.zeros((N, N), np.float32)
    yy, xx = np.mgrid[0:N, 0:N]
    for r, n, a in ((2.6, 30, 1.0), (1.7, 110, 0.85), (1.1, 260, 0.6)):
        for _ in range(n):
            cx, cy = rng.uniform(0, N, 2)
            dx = (xx - cx + N / 2) % N - N / 2
            dy = (yy - cy + N / 2) % N - N / 2
            img += a * rng.uniform(0.6, 1.0) * np.exp(-(dx * dx + dy * dy * 0.7) / (2 * r * r))
    img = np.clip(img, 0, 1) ** 0.9
    rgb = (np.stack([img] * 3, -1) * 255).astype(np.uint8)
    p = os.path.join(out_dir, 'snowfall.png')
    Image.fromarray(rgb).save(p)
    return p


def snowfall(T, L, F):
    """vertical sheets of flakes drifting down over the upper track and the forecourt (additive, both sides),
    fading at their edges and with the snow cover below them"""
    lay = L['snowfall'][0]
    col = np.array([112, 110, 108], float)
    sheets = [((152.5, z), (167.5, z)) for z in (35.7, 39.6, 44.2)]
    sheets += [((x, 34.6), (x, 49.0)) for x in (154.6, 160.4, 164.6)]
    for (xa, za), (xb, zb) in sheets:
        L2 = math.hypot(xb - xa, zb - za) * S
        n = np.array([-(zb - za), 0.0, xb - xa]); n /= np.linalg.norm(n)
        nseg = int(round(L2 / 1024))
        for k in range(nseg):
            t0, t1 = k / nseg, (k + 1) / nseg
            pa = np.array([xa + (xb - xa) * t0, 0, za + (zb - za) * t0]) * [S, 1, S]
            pb = np.array([xa + (xb - xa) * t1, 0, za + (zb - za) * t1]) * [S, 1, S]
            ga, gb = float(F.Y(pa[0], pa[2])), float(F.Y(pb[0], pb[2]))
            ea, eb = min(t0, 1 - t0, 0.25) / 0.25, min(t1, 1 - t1, 0.25) / 0.25      # fade at the ends
            ca, cb = cover(ga) ** 2, cover(gb) ** 2
            if ca + cb < 0.05:
                continue
            # 512-high bands from just under the ground to 5.4 sectors up: dark at both ends, full from 0.9 to 3.2
            fade = lambda h: float(np.interp(h, [-256, 900, 3200, 5376], [0, 1, 1, 0]))
            for h0 in range(-256, 5376, 512):
                h1 = h0 + 512
                f0, f1 = fade(h0), fade(h1)
                for key, tile in zip(SNOWFALL_PARAMS, (1024, 2048)):
                    P = [np.array([pa[0], ga - h0, pa[2]]), np.array([pb[0], gb - h0, pb[2]]),
                         np.array([pb[0], gb - h1, pb[2]]), np.array([pa[0], ga - h1, pa[2]])]
                    cs = np.array([col * ea * ca * f0, col * eb * cb * f0, col * eb * cb * f1, col * ea * ca * f1])
                    if cs.max() < 1:
                        continue
                    u0 = (k * 1024 % tile) / tile * 255; u1 = u0 + 1024.0 / tile * 255
                    v0 = ((h0 + 256) % tile) / tile * 255; v1 = v0 + 512.0 / tile * 255
                    uv = [(u0, v1), (u1, v1), (u1, v0), (u0, v0)]      # v grows downward (y down)
                    for sgn in (1, -1):
                        T.quad(P, n * sgn, lay, uv, key=key, l=0, c=cs, w=0.0)


# ---------------------------------------------------------------- classic geometry of the gateway and passage
def classic(quad):
    """quad(points (x, y, z) x4 in classic order, ot key): the passage and the front, as plain quads"""
    y0, y1, yc = FLOOR * 256, CEIL * 256, CLIFF_TOP * 256
    x0, x1 = DOOR[0] * S, DOOR[1] * S
    for sz in range(PASS_Z[0], PASS_Z[1]):
        za, zb = sz * S, (sz + 1) * S
        quad([(x0, y0, zb), (x1, y0, zb), (x1, y0, za), (x0, y0, za)], 'stone')          # floor, seen from above
        quad([(x0, y1, za), (x1, y1, za), (x1, y1, zb), (x0, y1, zb)], 'stone')          # ceiling, from below
        quad([(x0, y1, za), (x0, y1, zb), (x0, y0, zb), (x0, y0, za)], 'stone')          # west wall, facing +x
        quad([(x1, y1, zb), (x1, y1, za), (x1, y0, za), (x1, y0, zb)], 'stone')          # east wall, facing -x
    zb0 = PASS_Z[0] * S
    if not OPEN_NORTH:
        quad([(x1, y1, zb0), (x0, y1, zb0), (x0, y0, zb0), (x1, y0, zb0)], 'stone')      # the far wall, facing +z
    ga, gb = GATEWAY[0] * S, GATEWAY[1] * S
    for (a, b) in ((ga, x0), (x1, gb)):                                                    # the front beside the door
        quad([(b, y1, ZF), (a, y1, ZF), (a, y0, ZF), (b, y0, ZF)], 'stone')
    quad([(gb, yc, ZF), (ga, yc, ZF), (ga, y1, ZF), (gb, y1, ZF)], 'stone')               # over the door
    quad([(ga, yc, ZF), (gb, yc, ZF), (gb, yc, 33 * S), (ga, yc, 33 * S)], 'stone')       # the lid
