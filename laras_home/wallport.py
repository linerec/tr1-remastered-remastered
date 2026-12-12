"""TR2's Great Wall behind the mountain's gateway: the start of The Great Wall (2\\DATA\\WALL.TR2) and the wall.

The mountain's passage (mountain.py) no longer ends the level where it enters the rock. It runs on north into a
tunnel (room TUN, built here) that forks under the mountain:
  * a side branch slopes down west to a cave with the end-level trigger: TR1's level 1 (Caves), as before;
  * the main tunnel jogs east and comes out of a cliff onto TR2 Lara's start ledge, facing the way she faces when
    The Great Wall begins. From there TR2's own way leads down the slope into the ravine, up the gully to the
    east tower and onto the wall.

The WALL rooms are ported whole (SET: the start, the ravine and its pool, the gully, the hills, the wall with its
towers and rooms, the valley north of it): classic rooms (faces, sectors, portals, lights), HD meshes, ambient
cubes, climbable sectors (GYM.CLB). They are turned 180 degrees about y, a TR2 point (x, y, z) going to
(WX * 1024 - x, y + DY, WZ * 1024 - z), so that the ledge's back faces the mountain. A turn keeps the winding of
every face; floor tilts and the climb bits flip, ambient cube faces +x/-x and +z/-z swap. Not ported: items
(enemies, pickups, doors), triggers, cameras, sound sources, boxes (nothing walks by AI here), two static meshes.
The one portal out of SET (room 4 -> 41, the west tower's door to the rest of the level) is sealed.

Placement: the TR2 rooms lie north of the mountain's sea cliff (world z -20..12, x 150..197) and do not overlap
any GYM room's HD in space (checked offline: the mountain room MS reaches z 16 at the most). The tunnel crosses
MS's HD skirt (the cliff face down to the sea, z 17..19): cut_ms() removes the skirt inside the tube.

Budgets (asserted by build_home): HD layers are a byte (255 less the engine's 4): the Great Wall's 40 new pictures
are merged down to 9 (MERGE, DROP_LAYERS); GYM.TRG must stay under 63 MiB: the TR2 foliage (leaf cards, bushes)
is thinned to FOLIAGE_BUDGET bytes, whole cards and bushes at a time, the kept ones a little larger.
"""
import os
import math
import struct

import numpy as np

from trlev import GAME, read_level, read_tex
from trg import read_trg

S = 1024
SET = [35, 78, 36, 37, 38, 70, 67, 68, 69, 72, 73, 40, 71, 31] + list(range(0, 31)) + [32, 33, 34, 77]
WX, WZ, DY = 224, 32, -20480         # TR2 (x, y, z) -> (WX * S - x, y + DY, WZ * S - z); start ledge floor -71 clicks
SEAL = {(4, 41)}                     # (room, beyond): portals out of SET

# TR2 pictures merged into a look-alike (the layer budget), and records drawn only with pictures dropped
MERGE = {1570: 1567, 1568: 1567, 1569: 1567,                         # bushes
         124: 122, 123: 122,                                         # leafy ground
         120: 110, 121: 110, 125: 110, 126: 110, 128: 110,           # mossy rocks
         107: 114, 111: 114, 116: 114, 118: 114, 119: 114,           # blue-grey rock
         4002: 114, 4003: 114, 4004: 114,
         127: 129, 136: 129, 137: 129, 138: 129,                     # grass
         115: 112, 139: 112, 141: 112,                               # stone wall with grass
         108: 109, 135: 117}                                       # 117: greatwall.TEXSRC's gw_body
DROP_LAYERS = {1474, 3602, 3603, 142}  # cobwebs, a glow in the west tower, the bars of a window
FOLIAGE_TYPES = (7, 8)
FOLIAGE_BUDGET = 2_900_000           # bytes of the thinned foliage (indices * 4 + vertices * 20)
ROUTE = {35: 1.6, 78: 1.3, 36: 1.6, 37: 1.3, 38: 1.6, 70: 1.6, 31: 1.6, 13: 1.4}   # keep more where Lara walks
LAYER_PARAMS = {3: (1,), 10: (1,), 11: (1,), 12: (1,), 14: (1,), 17: (1,), 19: (1,), 13: (1, 2, 3), 20: (1, 2)}
VDT = np.dtype([('p', '<i2', 4), ('n', 'u1', 4), ('l', 'u1', 4), ('c', 'u1', 4)])

# ---------------------------------------------------------------- the tunnel (world sectors, clicks)
FLOOR, CEIL = -76, -88               # = mountain.FLOOR, mountain.CEIL: the passage
LEDGE = -71                          # the mouth's floor (TR2 9 clicks: the ledge Lara starts on)
MOUTH_CEIL = -78                     # room 35's top over the ledge (TR2 512)
CAVE = -66                           # the Caves branch's floor at its end
TUN_RECT = (149, 164, 10, 22)        # interior x0, x1, z0, z1; the border is one sector around it
MS_DOOR = (156, 159)                 # the passage's cells x: MS row 21 <-> TUN row 22
MOUTH = (161, 164)                   # the mouth's cells x: room 35's border row 10 <-> TUN row 9
CAVE_CELLS = [(149, 19), (150, 19), (149, 20), (150, 20)]   # the end-level trigger
TUBE = [((161, 164), (10, 13), (CEIL, LEDGE)), ((156, 164), (13, 15), (CEIL, FLOOR)), ((156, 159), (15, 22), (CEIL, FLOOR)),
        ((151, 156), (19, 21), (CEIL, CAVE)), ((149, 151), (18, 22), (CEIL, CAVE))]    # boxes: x, z (sectors), y (clicks)


def tun_cells():
    """{(x, z): (corner floors (x0z0, x1z0, x0z1, x1z1), ceiling)} of the tunnel's open cells"""
    hz = {13: FLOOR, 12: -74, 11: -72, 10: LEDGE}           # the mouth leg slopes down (z corners)
    hx = {x: FLOOR + 2 * (156 - x) for x in range(151, 157)}   # the branch slopes down west (x corners)
    out = {}
    for x in range(156, 159):                               # the straight leg from the passage
        for z in range(15, 22):
            out[(x, z)] = ((FLOOR,) * 4, CEIL)
    for x in range(156, 164):                               # the jog east
        for z in (13, 14):
            out[(x, z)] = ((FLOOR,) * 4, CEIL)
    for x in range(MOUTH[0], MOUTH[1]):                     # the leg to the mouth
        for z in (10, 11, 12):
            out[(x, z)] = ((hz[z], hz[z], hz[z + 1], hz[z + 1]), MOUTH_CEIL if z == 10 else CEIL)
    for x in range(151, 156):                               # the branch to the Caves
        for z in (19, 20):
            out[(x, z)] = ((hx[x], hx[x + 1], hx[x], hx[x + 1]), CEIL)
    for x in (149, 150):                                    # the cave at its end
        for z in range(18, 22):
            out[(x, z)] = ((CAVE,) * 4, CEIL)
    return out


def light_factor(x, z):
    """0..1 brightness in the tunnel at world (x, z) in sectors: daylight at the mouth, dim inside"""
    day = np.clip((12.5 - z) / 2.5, 0, 1) * (x >= MOUTH[0] - 0.5)
    return KIN + (1 - KIN) * float(day) ** 1.5


KIN = 0.55                                       # the light deep inside: mountain.KMIN
DARK = np.array([92, 98, 112], float) * 0.75     # the passage's ambient (mountain.gateway); times light_factor
DAY = np.array([150, 146, 128], float)


def tun_colour(x, z):
    f = light_factor(x / S, z / S)
    t = (f - KIN) / (1 - KIN)
    return DARK * KIN * (1 - t) + DAY * t


# ---------------------------------------------------------------- geometry helpers
def flip_bits(b):
    """climb bits (0x100 +z, 0x200 +x, 0x400 -z, 0x800 -x) after the turn"""
    return ((b & 0x100) << 2) | ((b & 0x400) >> 2) | ((b & 0x200) << 2) | ((b & 0x800) >> 2)


def flip_tilt(word):
    xt = (word & 0xFF) - 256 * ((word & 0xFF) > 127)
    zt = ((word >> 8) & 0xFF) - 256 * (((word >> 8) & 0xFF) > 127)
    return (((-zt) & 0xFF) << 8) | ((-xt) & 0xFF)


def _clip(poly, axis, val, keep_below):
    out = []
    for k in range(len(poly)):
        a, b = poly[k], poly[(k + 1) % len(poly)]
        ia = a[axis] <= val if keep_below else a[axis] >= val
        ib = b[axis] <= val if keep_below else b[axis] >= val
        if ia:
            out.append(a)
        if ia != ib:
            t = (val - a[axis]) / (b[axis] - a[axis])
            out.append(a + (b - a) * t)
    return out


def box_cut(V, I, lo, hi):
    """remove the parts of the triangles (V: VDT, room-relative; I: local indices) inside the box lo..hi
    (room-relative x, absolute y, room-relative z); the parts outside are kept (clipped, attributes interpolated)"""
    tri = I.reshape(-1, 3)
    if not len(tri):
        return V, I, 0
    P = V['p'][:, :3].astype(float)[tri]
    touch = np.ones(len(tri), bool)
    for a in range(3):
        touch &= (P[:, :, a].max(1) > lo[a] + 0.5) & (P[:, :, a].min(1) < hi[a] - 0.5)
    if not touch.any():
        return V, I, 0
    flat = np.concatenate([V['p'].astype(float), V['n'].astype(float), V['l'].astype(float),
                           V['c'].astype(float)], 1)                 # 16 values a vertex: p4 n4 l4 c4
    regions = [[(0, lo[0], True)], [(0, hi[0], False)],
               [(0, lo[0], False), (0, hi[0], True), (1, lo[1], True)],
               [(0, lo[0], False), (0, hi[0], True), (1, hi[1], False)],
               [(0, lo[0], False), (0, hi[0], True), (1, lo[1], False), (1, hi[1], True), (2, lo[2], True)],
               [(0, lo[0], False), (0, hi[0], True), (1, lo[1], False), (1, hi[1], True), (2, hi[2], False)]]
    new_v, new_i = [], []
    base = len(V)
    for t in np.where(touch)[0]:
        layer = V['n'][tri[t, 0], 3]
        for reg in regions:
            poly = [flat[i] for i in tri[t]]
            for axis, val, below in reg:
                poly = _clip(poly, axis, val, below)
                if len(poly) < 3:
                    break
            if len(poly) < 3:
                continue
            ids = []
            for q in poly:
                v = np.zeros((), VDT)
                v['p'] = np.round(q[0:4]); v['n'] = np.clip(np.round(q[4:8]), 0, 255); v['n'][3] = layer
                v['l'] = np.clip(np.round(q[8:12]), 0, 255); v['c'] = np.clip(np.round(q[12:16]), 0, 255)
                new_v.append(v); ids.append(base + len(new_v) - 1)
            for k in range(1, len(ids) - 1):
                new_i.append((ids[0], ids[k], ids[k + 1]))
    V2 = np.concatenate([V, np.array(new_v, VDT)]) if new_v else V
    I2 = np.concatenate([tri[~touch].reshape(-1), np.array(new_i, np.int64).reshape(-1)]).astype(np.uint32)
    return V2, I2, int(touch.sum())


def _hash01(a, b, c, seed):
    """a deterministic 0..1 from four integers"""
    M = 0xFFFFFFFFFFFFFFFF
    h = ((a * 73856093) ^ (b * 19349663) ^ (c * 83492791) ^ (seed * 2654435761)) & M
    h = ((h ^ (h >> 13)) * 1274126177) & M
    return ((h ^ (h >> 16)) & 0xFFFFFF) / float(0x1000000)


def components(tri):
    """connected components of triangles sharing vertices: label per triangle"""
    parent = np.arange(tri.max() + 1)

    def find(a):
        while parent[a] != a:
            parent[a] = parent[parent[a]]
            a = parent[a]
        return a
    for t in tri:
        ra = find(t[0])
        for v in t[1:]:
            rb = find(v)
            if ra != rb:
                parent[rb] = ra
    return np.array([find(t[0]) for t in tri])


# ---------------------------------------------------------------- the port
class Port:
    def __init__(self, say):
        self.say = say
        self.W = read_level(os.path.join(GAME, '2', 'DATA', 'WALL.TR2'))
        self.T = read_trg(os.path.join(GAME, '2', 'DATA', 'WALL.TRG'), False)
        self.texids, self.texlay = read_tex(os.path.join(GAME, '2', 'DATA', 'WALL.TEX'))
        b = self.T['blob']
        ni, nv = struct.unpack_from('<II', b, 0)
        self.idx = np.frombuffer(b, '<u4', ni, 8)
        self.V = np.frombuffer(b, VDT, nv, 8 + ni * 4)
        self.secW = np.cumsum([0] + [r.nx * r.nz for r in self.W.rooms])

    # ------------------------------------------------------------ helpers
    def origin(self, r):
        return WX * S - (r.x + r.nx * S), WZ * S - (r.z + r.nz * S)

    def world_cell(self, r, i, j):
        return WX - 1 - (r.x // S + i), WZ - 1 - (r.z // S + j)

    def records(self, ri):
        tr = self.T['rooms'][ri]
        out = []
        for k in range(tr['n44']):
            rec = list(struct.unpack_from('<iffffiiiiii', tr['r44'], k * 44))
            s, c1, c2, c3 = rec[5], rec[6], rec[8], rec[10]
            out.append((rec, [self.idx[s:s + c1], self.idx[s + c1:s + c1 + c2],
                              self.idx[s + c1 + c2:s + c1 + c2 + c3]]))
        return out

    def tr2_id(self, layer):
        """TR2 layer (1-based) -> the TR2 picture id it stands for here (merged), None for no picture"""
        if layer == 0:
            return None
        assert layer <= len(self.T['ids']), ('engine layer in a WALL room', layer)
        i = self.T['ids'][layer - 1]
        return MERGE.get(i, i)

    # ------------------------------------------------------------ classic rooms
    def classic(self, A, C, fd_parse, fd_append, tile16_to_8, pal1, tex_ids, tex_lay, map_hd):
        say, W = self.say, self.W
        self.tun = len(A.rooms)
        self.newidx = {ri: self.tun + 1 + k for k, ri in enumerate(SET)}
        self.ms = C.index_of('MS')
        # object textures and pages
        self.tex_pending = []
        used_ot = sorted({q[4] & 0x7FFF for ri in SET for q in W.rooms[ri].quads} |
                         {t[3] & 0x7FFF for ri in SET for t in W.rooms[ri].tris})
        tiles = sorted({W.objtex[o][1] & 0x7FFF for o in used_ot})
        tile_map = {t: len(A.tiles8) + k for k, t in enumerate(tiles)}
        ot_map = {o: len(A.objtex) + k for k, o in enumerate(used_ot)}
        for t in tiles:
            A.tiles8.append(tile16_to_8(W.tiles16[t], pal1))
        for o in used_ot:
            attr, tile, uv = W.objtex[o]
            A.objtex.append([attr, tile_map[tile & 0x7FFF], uv])
            l2 = self.texlay[o] if o < len(self.texlay) else 0xFFFF
            if l2 != 0xFFFF and l2 < len(self.texids):   # filled in by layers(): map_hd ids are handed out in
                i2 = self.texids[l2]                     # order, and country.py names some ASSAULT ones (1103, 1153)
                self.tex_pending.append((len(tex_lay), MERGE.get(i2, i2)))
            tex_lay.append(0xFFFF)
        self.tex_ids, self.tex_lay = tex_ids, tex_lay
        say(f'Great Wall: object textures {len(used_ot)}, pages {tiles}')

        # the tunnel first, then the WALL rooms
        A.rooms.append(self.tunnel_room(A, fd_append))
        self.seals = {}
        for ri in SET:
            A.rooms.append(self.room(A, ri, fd_parse, fd_append, ot_map))
        # links: MS <-> TUN (the passage), TUN <-> room 35 (the mouth)
        ms, tun, r35 = A.rooms[self.ms], A.rooms[self.tun], A.rooms[self.newidx[35]]
        for sx in range(*MS_DOOR):
            self.set_sector(ms, sx, TUN_RECT[3] - 1, [fd_append(A.floordata, [(1, [self.tun])]), 0xFFFF, 255, -127, 255,
                                                    -127])
        for sx in range(*MOUTH):
            k = self.sector_index(r35, sx, TUN_RECT[2])
            r35.sectors[k] =[fd_append(A.floordata, [(1, [self.tun])]), 0xFFFF, 255, -127, 255, -127]
        top, bot = max(ms.yt, tun.yt), min(ms.yb, tun.yb)
        C.portal(tun, self.ms, 'N', TUN_RECT[3] * S, MS_DOOR[0] * S, MS_DOOR[1] * S, top, bot)
        C.portal(ms, self.tun, 'S', TUN_RECT[3] * S, MS_DOOR[0] * S, MS_DOOR[1] * S, top, bot)
        top, bot = max(r35.yt, tun.yt), min(r35.yb, tun.yb)
        C.portal(r35, self.tun, 'N', TUN_RECT[2] * S, MOUTH[0] * S, MOUTH[1] * S, top, bot)
        C.portal(tun, self.newidx[35], 'S', TUN_RECT[2] * S, MOUTH[0] * S, MOUTH[1] * S, top, bot)
        # the engine's own water surface on the pools: off, as on the TR2 house's (build_home)
        nfix = 0
        for ri in SET:
            rm = A.rooms[self.newidx[ri]]
            if rm.flags & 1:
                for p in rm.portals:
                    if tuple(p['normal']) == (0, 1, 0) and not A.rooms[p['room']].flags & 1:
                        p['normal'] = (1, 8192, 0); nfix += 1
        say(f'Great Wall: rooms TUN {self.tun}, WALL {SET[0]}..{SET[-1]} -> {self.tun + 1}..{self.tun + len(SET)}, '
            f'water portals detuned {nfix}, sealed {[(r, len(p)) for r, p in self.seals.items()]}')

    @staticmethod
    def sector_index(rm, sx, sz):
        i, j = sx - rm.x // S, sz - rm.z // S
        assert 0 <= i < rm.nx and 0 <= j < rm.nz, (sx, sz, rm.x // S, rm.z // S, rm.nx, rm.nz)
        return i * rm.nz + j

    def set_sector(self, rm, sx, sz, s):
        rm.sectors[self.sector_index(rm, sx, sz)] = s

    def room(self, A, ri, fd_parse, fd_append, ot_map):
        src = self.W.rooms[ri]
        rm = type(src)()
        ox, oz = self.origin(src)
        W2, D2 = src.nx * S, src.nz * S
        rm.x, rm.z, rm.yb, rm.yt = ox, oz, src.yb + DY, src.yt + DY
        for v in src.verts:
            assert -32768 <= v[1] + DY <= 32767
        rm.verts = [(W2 - v[0], v[1] + DY, D2 - v[2], v[3]) for v in src.verts]
        rm.vattr = [0] * len(rm.verts)
        rm.vlight2 = [v[3] for v in rm.verts]
        rm.quads = [tuple(q[:4]) + (ot_map[q[4] & 0x7FFF],) for q in src.quads]
        rm.tris = [tuple(t[:3]) + (ot_map[t[3] & 0x7FFF],) for t in src.tris]
        rm.sprites = []
        rm.portals = []
        sealed = []
        for p in src.portals:
            verts = [(W2 - v[0], v[1] + DY, D2 - v[2]) for v in p['verts']]
            normal = (-p['normal'][0], p['normal'][1], -p['normal'][2])
            if p['room'] not in self.newidx:
                assert (ri, p['room']) in SEAL, ('portal out of SET', ri, p['room'])
                sealed.append(dict(normal=normal, verts=verts))
                continue
            rm.portals.append(dict(room=self.newidx[p['room']], normal=normal, verts=verts))
        if sealed:
            self.seals[self.newidx[ri]] = sealed
            tex = rm.quads[0][4]
            for p in sealed:                           # classic: a dark quad, seen from inside the room
                n = np.array(p['normal'], float)
                v = [np.array(x, float) for x in p['verts']]
                order = [0, 1, 2, 3]
                if np.dot(np.cross(v[1] - v[0], v[2] - v[0]), n) > 0:
                    order = [0, 3, 2, 1]
                base = len(rm.verts)
                for k in order:
                    rm.verts.append((int(v[k][0]), int(v[k][1]), int(v[k][2]), 8000))
                    rm.vattr.append(0); rm.vlight2.append(8000)
                rm.quads.append((base, base + 1, base + 2, base + 3, tex))
        rm.nz, rm.nx = src.nz, src.nx
        rm.sectors = []
        clicks = DY // 256
        for s in reversed(src.sectors):                # the turn: sector (i, j) -> (nx-1-i, nz-1-j)
            fd, box, below, floor, above, ceil = s
            funcs, cut = [], False
            for w, d in fd_parse(self.W.floordata, fd):
                f = w & 0x1F
                if f == 1:
                    if d[0] not in self.newidx:
                        cut = True
                        continue
                    funcs.append((1, [self.newidx[d[0]]]))
                elif f in (2, 3):
                    funcs.append((f, [flip_tilt(d[0])]))
                elif f == 5:
                    funcs.append((5, []))
            if cut:
                rm.sectors.append([0, 0xFFFF, 255, -127, 255, -127])
                continue
            vt = lambda r: 255 if r == 255 else self.newidx.get(r, 255)
            rm.sectors.append([fd_append(A.floordata, funcs), 0xFFFF, vt(below),
                               floor if floor == -127 else floor + clicks, vt(above),
                               ceil if ceil == -127 else ceil + clicks])
        rm.ambient = src.ambient
        rm.lights = [(WX * S - l[0], l[1] + DY, WZ * S - l[2], l[3], l[5]) for l in src.lights]
        rm.statics = []
        rm.alt = -1
        rm.flags = (src.flags & 0x1) | (0x100 if src.flags & 0x28 else 0)
        return rm

    def tunnel_room(self, A, fd_append):
        import country
        x0, x1, z0, z1 = TUN_RECT
        rm = type(A.rooms[0])()
        rm.x, rm.z = (x0 - 1) * S, (z0 - 1) * S
        rm.nx, rm.nz = x1 - x0 + 2, z1 - z0 + 2
        cells = tun_cells()
        rm.yt = min(c for _, c in cells.values()) * 256
        rm.yb = max(max(f) for f, _ in cells.values()) * 256
        rm.sectors = []
        for sx in range(x0 - 1, x1 + 1):
            for sz in range(z0 - 1, z1 + 1):
                if (sx, sz) in cells:
                    (a, b, c, d), ceil = cells[(sx, sz)]
                    assert a + d == b + c
                    dx, dz = b - a, c - a
                    funcs = []
                    if dx or dz:
                        funcs.append((2, [((-dz) & 0xFF) << 8 | ((-dx) & 0xFF)]))
                    if (sx, sz) in CAVE_CELLS:          # trigger (type 0), all-bits mask: end the level (7)
                        funcs.append((4, [0x3E00, 0x8000 | (7 << 10)]))
                    rm.sectors.append([fd_append(A.floordata, funcs), 0xFFFF, 255, min(a, b, c, d), 255, ceil])
                elif sz == z1 and MS_DOOR[0] <= sx < MS_DOOR[1]:
                    rm.sectors.append([fd_append(A.floordata, [(1, [self.ms])]), 0xFFFF, 255, -127, 255, -127])
                elif sz == z0 - 1 and MOUTH[0] <= sx < MOUTH[1]:
                    rm.sectors.append([fd_append(A.floordata, [(1, [self.newidx[35]])]), 0xFFFF, 255, -127, 255,
                                       -127])
                else:
                    rm.sectors.append([0, 0xFFFF, 255, -127, 255, -127])
        # classic faces: the same tube as the HD one (flat walls)
        rm.verts, rm.quads, rm.tris, rm.sprites, rm.portals = [], [], [], [], []
        vid = {}

        def v(p):
            key = (int(p[0]) - rm.x, int(p[1]), int(p[2]) - rm.z)
            if key not in vid:
                vid[key] = len(rm.verts)
                rm.verts.append(key + (5200,))
            return vid[key]
        for P, n, _k in self.tube_faces():
            # a classic face shows its side where cross(v1 - v0, v2 - v0) points away (as the seal quads)
            a = [np.array(q, float) for q in P]
            if np.dot(np.cross(a[1] - a[0], a[2] - a[0]), np.array(n, float)) > 0:
                P = P[::-1]
            rm.quads.append((v(P[0]), v(P[1]), v(P[2]), v(P[3]), country.OT['stone']))
        rm.vattr = [0] * len(rm.verts)
        rm.vlight2 = [p[3] for p in rm.verts]
        rm.ambient = A.rooms[self.ms].ambient if self.ms < len(A.rooms) else 4000
        rm.lights, rm.statics = [], []
        rm.alt = -1
        rm.flags = 0
        return rm

    def tube_faces(self):
        """the tunnel's faces: [(4 world points counter-clockwise seen from inside, inward normal, kind)]"""
        cells = tun_cells()
        out = []

        def hf(cell, cx, cz):            # floor height (units) at corner (cx, cz) of a cell
            (a, b, c, d), _ = cells[cell]
            return {(0, 0): a, (1, 0): b, (0, 1): c, (1, 1): d}[(cx, cz)] * 256
        for (sx, sz), (_f, ceil) in cells.items():
            X0, X1, Z0, Z1 = sx * S, (sx + 1) * S, sz * S, (sz + 1) * S
            yc = ceil * 256
            f00, f10, f01, f11 = (hf((sx, sz), 0, 0), hf((sx, sz), 1, 0), hf((sx, sz), 0, 1), hf((sx, sz), 1, 1))
            out.append(([(X0, f00, Z0), (X0, f01, Z1), (X1, f11, Z1), (X1, f10, Z0)], (0, -1, 0), 'floor'))
            out.append(([(X0, yc, Z0), (X1, yc, Z0), (X1, yc, Z1), (X0, yc, Z1)], (0, 1, 0), 'ceil'))
            for (dx, dz), (pa, pb), ya, yb in (
                    ((1, 0), ((X1, Z0), (X1, Z1)), f10, f11), ((-1, 0), ((X0, Z1), (X0, Z0)), f01, f00),
                    ((0, 1), ((X1, Z1), (X0, Z1)), f11, f01), ((0, -1), ((X0, Z0), (X1, Z0)), f00, f10)):
                nb = (sx + dx, sz + dz)
                n = (-dx, 0, -dz)
                if nb in cells:
                    yc2 = cells[nb][1] * 256
                    if yc2 > yc:                       # the neighbour's ceiling is lower: a lintel down to it
                        out.append(([(pa[0], yc2, pa[1]), (pb[0], yc2, pb[1]), (pb[0], yc, pb[1]),
                                     (pa[0], yc, pa[1])], n, 'wall'))
                    continue
                if dz == 1 and sz + 1 == TUN_RECT[3] and MS_DOOR[0] <= sx < MS_DOOR[1]:
                    continue                           # the passage
                if dz == -1 and sz - 1 == TUN_RECT[2] - 1 and MOUTH[0] <= sx < MOUTH[1]:
                    continue                           # the mouth
                out.append(([(pa[0], ya, pa[1]), (pb[0], yb, pb[1]), (pb[0], yc, pb[1]), (pa[0], yc, pa[1])], n,
                            'wall'))
        return out

    # ------------------------------------------------------------ HD layers
    def layers(self, new_ids, map_hd, CL, TEXSRC):
        """add the pictures the WALL rooms use to the level's list; self.lmap: TR2 layer -> GYM layer"""
        used = set()
        for ri in SET:
            for rec, parts in self.records(ri):
                allp = np.concatenate(parts)
                ls = set(np.unique(self.V['n'][allp, 3]).tolist()) if len(allp) else set()
                ls |= {int(rec[k] + 0.5) for k in LAYER_PARAMS.get(rec[0], ())}
                used |= ls - {0}
        gw = {}
        for key, src in TEXSRC.items():                # pictures greatwall.py already lists (same 2\TEX file)
            gw[int(os.path.basename(src).split('.')[0])] = CL[key]
        for k, i2 in [(k, i2) for k, i2 in self.tex_pending if i2 not in DROP_LAYERS]:   # GYM.TEX fallback table
            nid = new_ids[gw[i2] - 1] if i2 in gw else map_hd(i2)
            if nid not in self.tex_ids:
                self.tex_ids.append(nid)
            self.tex_lay[k] = self.tex_ids.index(nid)
        self.lmap = np.zeros(256, np.int32)
        added = []
        for l in sorted(used):
            i = self.tr2_id(l)
            if i in DROP_LAYERS:
                continue
            if i in gw:
                self.lmap[l] = gw[i]
                continue
            nid = map_hd(i)
            if nid not in new_ids:
                new_ids.append(nid); added.append(i)
            self.lmap[l] = new_ids.index(nid) + 1
        self.drop = {l for l in used if self.tr2_id(l) in DROP_LAYERS}
        self.say(f'Great Wall: HD layers used {len(used)}, new {len(added)} {added}, dropped {sorted(self.drop)}')

    # ------------------------------------------------------------ HD
    def hd(self, CL, layer_of, sample_amb, Tris):
        """-> [(room index, [(rec[:5], V, [I0, I1, I2])], r28, m, flags, pad, amb bytes)] in room order"""
        out = [self.tunnel_hd(CL, layer_of, sample_amb, Tris)]
        recs_by_room = {}
        fol = []                                        # (room, record no, component cost, hash, keep weight, ...)
        for ri in SET:
            r = self.W.rooms[ri]
            ox, oz = self.origin(r)
            recs = []
            for rec, parts in self.records(ri):
                allp = np.concatenate(parts)
                if not len(allp):
                    continue
                ls = set(np.unique(self.V['n'][allp, 3]).tolist()) - {0}
                if ls and ls <= self.drop:
                    continue
                uniq, inv = np.unique(allp, return_inverse=True)
                V = self.V[uniq].copy()
                p = V['p'].astype(np.int32)
                y = p[:, 1] + DY
                assert y.min() >= -32768 and y.max() <= 32767, (ri, y.min(), y.max())
                V['p'][:, 0] = r.nx * S - p[:, 0]
                V['p'][:, 1] = y
                V['p'][:, 2] = r.nz * S - p[:, 2]
                V['n'][:, 0] = 254 - np.minimum(V['n'][:, 0], 254)
                V['n'][:, 2] = 254 - np.minimum(V['n'][:, 2], 254)
                V['n'][:, 3] = self.lmap[V['n'][:, 3]]
                head = list(rec[:5])
                for k in LAYER_PARAMS.get(rec[0], ()):
                    l = int(rec[k] + 0.5)
                    head[k] = float(self.lmap[l]) if l else 0.0
                cuts = np.cumsum([0] + [len(q) for q in parts])
                I = [inv[cuts[k]:cuts[k + 1]].astype(np.uint32) for k in range(3)]
                recs.append([head, V, I])
            recs_by_room[ri] = recs
        self.thin(recs_by_room)
        # the mouth: TR2's rock behind the ledge (a two-sided wall on the room's edge, z = 10 sectors) is cut where
        # the tunnel comes through, down to the tunnel's floor; below that it stays, a step down to the ledge
        lo_w = (MOUTH[0] * S, MOUTH_CEIL * 256, TUN_RECT[2] * S - 2)
        hi_w = (MOUTH[1] * S, LEDGE * 256, 12.6 * S)
        ncut = {}
        for ri in SET:
            r = self.W.rooms[ri]
            ox, oz = self.origin(r)
            lo = (lo_w[0] - ox, lo_w[1], lo_w[2] - oz)
            hi = (hi_w[0] - ox, hi_w[1], hi_w[2] - oz)
            for e in recs_by_room[ri]:
                for k in range(3):
                    if len(e[2][k]):
                        e[1], e[2][k], n = box_cut(e[1], e[2][k], lo, hi)
                        if n:
                            ncut[ri] = ncut.get(ri, 0) + n
        self.say('Great Wall: mouth cut (room: triangles)', ncut)
        # TR2's vines and rock that reach into the tunnel itself (round the mouth): cut out of the tube
        ncut = {}
        for (xa, xb), (za, zb), (yc, yf) in TUBE:
            for ri in SET:
                r = self.W.rooms[ri]
                ox, oz = self.origin(r)
                lo, hi = (xa * S - ox, yc * 256, za * S - oz), (xb * S - ox, yf * 256, zb * S - oz)
                for e in recs_by_room[ri]:
                    for k in range(3):
                        if len(e[2][k]):
                            e[1], e[2][k], n = box_cut(e[1], e[2][k], lo, hi)
                            if n:
                                ncut[ri] = ncut.get(ri, 0) + n
        self.say('Great Wall: tunnel volume cut (room: triangles)', ncut)
        for ri in SET:
            r = self.W.rooms[ri]
            ni = self.newidx[ri]
            recs = [e for e in recs_by_room[ri] if sum(len(q) for q in e[2])]
            if ni in self.seals:
                recs += self.seal_hd(ni, r, layer_of, Tris)
            tr = self.T['rooms'][ri]
            r28 = bytearray(tr['r28'])
            for k in range(tr['m']):
                x, y, z = struct.unpack_from('<fff', r28, k * 28)
                struct.pack_into('<fff', r28, k * 28, WX * S - x, y + DY, WZ * S - z)
            n = r.nx * r.nz
            amb = np.frombuffer(self.T['amb'], np.uint8, n * 24, int(self.secW[ri]) * 24).reshape(n, 6, 4)
            amb = amb[::-1][:, [1, 0, 2, 3, 5, 4]]
            out.append((ni, recs, bytes(r28), tr['m'], tr['flags'], tr['pad'], amb.tobytes()))
        return out

    def thin(self, recs_by_room):
        """thin the foliage records to FOLIAGE_BUDGET: whole cards (type 8) and bushes (type 7) kept or dropped by
        a hash of where they stand, more kept on Lara's way (ROUTE); the kept ones grow by up to 1.6"""
        items = []                                     # (room, rec, part, tris of the component, cost, h, weight)
        total = 0
        for ri, recs in recs_by_room.items():
            for e in recs:
                if e[0][0] not in FOLIAGE_TYPES:
                    continue
                for k in range(3):
                    I = e[2][k]
                    if not len(I):
                        continue
                    tri = I.reshape(-1, 3).astype(np.int64)
                    lab = components(tri)
                    P = e[1]['p'][:, :3].astype(float)
                    grid = 64.0 if e[0][0] == 8 else 700.0
                    order = np.argsort(lab, kind='stable')
                    _u, starts = np.unique(lab[order], return_index=True)
                    for ts in np.split(order, starts[1:]):
                        vs = np.unique(tri[ts])
                        cen = P[vs].mean(0)
                        cost = len(ts) * 12 + len(vs) * 20
                        h = _hash01(int(cen[0] // grid), int(cen[1] // grid), int(cen[2] // grid), ri * 7 + k)
                        items.append((ri, id(e), e, k, ts, vs, cost, h, ROUTE.get(ri, 1.0)))
                        total += cost
        C = np.array([it[6] for it in items], float)
        H = np.array([it[7] for it in items], float)
        Wt = np.array([it[8] for it in items], float)
        lo, hi = 0.0, 1.0
        for _ in range(30):                            # keep fraction p: cost of {h < p * weight} = budget
            p = (lo + hi) / 2
            kept = C[H < np.minimum(1.0, p * Wt)].sum()
            lo, hi = (p, hi) if kept < FOLIAGE_BUDGET else (lo, p)
        p = lo
        keep_cost = 0
        groups = {}
        for it in items:
            groups.setdefault((it[1], it[3]), []).append(it)
        for (_eid, k), its in groups.items():
            e = its[0][2]
            tri = e[2][k].reshape(-1, 3)
            keep_t = []
            for it in its:
                frac = min(1.0, p * it[8])
                if it[7] >= frac:
                    continue
                keep_t.append(it[4]); keep_cost += it[6]
                s = min(1.6, math.sqrt(1.0 / max(frac, 1e-3)))
                if s > 1.01:                           # grow about the bottom centre
                    vs = it[5]
                    P = e[1]['p'][vs, :3].astype(float)
                    c = np.array([P[:, 0].mean(), P[:, 1].max(), P[:, 2].mean()])
                    Q = c + (P - c) * s
                    e[1]['p'][vs, :3] = np.round(np.clip(Q, -32768, 32767)).astype(np.int16)
            e[2][k] = (tri[np.concatenate(keep_t)] if keep_t else tri[:0]).reshape(-1).astype(np.uint32)
        self.say(f'Great Wall: foliage {len(items)} cards/bushes, {total} bytes -> kept {keep_cost} (p {p:.3f})')

    def seal_hd(self, ni, r, layer_of, Tris):
        ox, oz = self.origin(r)
        T = Tris(ox, oz)
        lay = self.lmap_id(114, layer_of)
        for p in self.seals[ni]:
            P = [np.array([v[0] + ox, v[1], v[2] + oz], float) for v in p['verts']]
            T.quad(P, np.array(p['normal'], float), lay, [(0, 255), (255, 255), (255, 0), (0, 0)], l=0, c=6)
        return [([rt, *pr], V, [I, np.zeros(0, np.uint32), np.zeros(0, np.uint32)]) for rt, pr, V, I in T.arrays()]

    def lmap_id(self, tr2_id, layer_of):
        for l in range(1, len(self.T['ids']) + 1):
            if self.tr2_id(l) == tr2_id and self.lmap[l]:
                return int(self.lmap[l])
        raise KeyError(tr2_id)

    def tunnel_hd(self, CL, layer_of, sample_amb, Tris):
        x0, x1, z0, z1 = TUN_RECT
        ox, oz = (x0 - 1) * S, (z0 - 1) * S
        T = Tris(ox, oz)
        rock = self.lmap_id(114, layer_of)
        for P, n, kind in self.tube_faces():
            P = [np.array(q, float) for q in P]
            cx = np.mean([q[0] for q in P]) / S; cz = np.mean([q[2] for q in P]) / S
            tr2 = cz < 15 and cx >= 158.5 or cz < 13          # TR2's rock toward the mouth, TR1's stone inside
            if kind in ('floor', 'ceil'):
                ux, uz = min(q[0] for q in P), min(q[2] for q in P)
                uv = [((q[0] - ux) / S * 255, (q[2] - uz) / S * 255) for q in P]
                layer = CL['cave_floor'] if kind == 'floor' else rock if tr2 else CL['gstone']
                T.quad(P, np.array(n, float), layer, uv, l=0, c=np.array([tun_colour(q[0], q[2]) for q in P]))
                continue
            # walls: P0, P1 the bottom edge (ends a, b), P2, P3 the top; one band per 1024 down from the top
            layer = rock if tr2 else CL['gstone2' if int(cz + cx) % 2 else 'gstone']
            pa, pb = P[0], P[1]
            yt, ya, yb = P[3][1], P[0][1], P[1][1]
            t = yt
            while t < max(ya, yb) - 1:
                ba, bb = max(t, min(t + S, ya)), max(t, min(t + S, yb))
                Q = [np.array([pa[0], ba, pa[2]]), np.array([pb[0], bb, pb[2]]), np.array([pb[0], t, pb[2]]),
                     np.array([pa[0], t, pa[2]])]
                uv = [(0, (ba - t) / S * 255), (255, (bb - t) / S * 255), (255, 0), (0, 0)]
                T.quad(Q, np.array(n, float), layer, uv, l=0, c=np.array([tun_colour(q[0], q[2]) for q in Q]))
                t += S
        # the ledge's ground at the mouth (z = 10 sectors) runs from -71 clicks at x 163 up to -73 at x 164, above the
        # tunnel's floor (-71): a riser closes the gap under its edge
        Z = TUN_RECT[2] * S
        Q = [np.array(q, float) for q in ((163 * S, LEDGE * 256, Z), (164 * S, LEDGE * 256, Z), (164 * S, -73 * 256, Z))]
        T.tri(Q, (0.0, 0.0, 1.0), rock, [(0, 255), (255, 255), (255, 128)], l=0,
              c=np.array([tun_colour(q[0], q[2]) for q in Q]))
        # the passage's leaning walls (mountain.gateway: the jambs lean in 300 at the top) meet the tunnel's
        # upright ones at the MS edge: a sliver of wall closes the gap on each side, both ways
        import mountain
        y0, y1 = mountain.FLOOR * 256.0, mountain.CEIL * 256.0
        Z = z1 * S
        for xa, xb in ((MS_DOOR[0] * S, MS_DOOR[0] * S + 300), (MS_DOOR[1] * S, MS_DOOR[1] * S - 300)):
            P = [np.array(q, float) for q in ((xa, y0, Z), (xa, y1, Z), (xb, y1, Z), (xa, y0, Z - 1))]
            for nz in (1.0, -1.0):
                T.tri(P[:3], (0.0, 0.0, nz), CL['gstone'], [(0, 255), (0, 0), (40, 0)], l=0, c=tun_colour(xa, Z))
        recs = [([rt, *pr], V, [I, np.zeros(0, np.uint32), np.zeros(0, np.uint32)]) for rt, pr, V, I in T.arrays()]
        nx, nz = x1 - x0 + 2, z1 - z0 + 2
        smp = np.frombuffer(sample_amb, np.uint8).reshape(6, 4).astype(float)
        amb = bytearray()
        for i in range(nx):
            for j in range(nz):
                f = light_factor(x0 - 1 + i + 0.5, z0 - 1 + j + 0.5)
                cube = smp.copy(); cube[:, :3] *= f
                amb += np.clip(np.round(cube), 0, 255).astype(np.uint8).tobytes()
        return (self.tun, recs, b'', 0, 0, None, bytes(amb))         # pad None: the country rooms' (build_home)

    # ------------------------------------------------------------ the mountain's skirt in the tube
    def cut_ms(self, recs, ms_room):
        """MS's HD (country.hd_rooms records) without its sea-cliff skirt inside the tunnel"""
        cells = tun_cells()
        boxes = [((156, 159), (15, 22)), ((151, 156), (19, 21)), ((149, 151), (18, 22))]
        out = []
        n = 0
        for rtype, params, V, I in recs:
            for (xa, xb), (za, zb) in boxes:
                ys = [cells[(x, z)][1] * 256 for x in range(xa, xb) for z in range(za, zb)]
                yf = [max(cells[(x, z)][0]) * 256 for x in range(xa, xb) for z in range(za, zb)]
                lo = (xa * S - ms_room.x, min(ys), za * S - ms_room.z)
                hi = (xb * S - ms_room.x, max(yf), zb * S - ms_room.z)
                V, I, k = box_cut(V, I, lo, hi)
                n += k
            out.append((rtype, params, V, I))
        self.say('Great Wall: MS skirt triangles cut in the tunnel', n)
        return out

    # ------------------------------------------------------------ climbing
    def climb_cells(self, fd_parse):
        out = []
        for ri in SET:
            r = self.W.rooms[ri]
            for k, s in enumerate(r.sectors):
                if not s[0]:
                    continue
                for w, _d in fd_parse(self.W.floordata, s[0]):
                    if (w & 0x1F) == 6:
                        sx, sz = self.world_cell(r, k // r.nz, k % r.nz)
                        out.append((sx, sz, flip_bits(w & 0x0F00), s[3] * 256 + DY))
        self.say('Great Wall: climbable sectors', out)
        return out
