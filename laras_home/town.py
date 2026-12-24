"""The town behind the estate (Lara's Home): a gate through the west wall of the sunken garden (room 24) opens on a
high street that runs along the estate wall, with a market square, a town hall with a clock tower, two lanes, shops
and houses. Townsfolk (human models from the three games) stand about it: TOWNSFOLK, extras.py, home.quest.

Rooms (sectors, rings included): the gate G x 26..28 z 43..46; the town TA z 22..37, TB z 36..53, TC z 52..67, all
x 0..27. Street level y 2560 (the garden's floor). The estate wall's town face is the plane x = 27648, its top y -1024;
above it the town looks into the estate's upper rooms (37-40) and they into the town (portals without door data).

Classic: sectors (a building is raised cells, its top at the eaves) and the faces they make. HD: a mesh of its own
(facades, roofs, streets, furniture) lit by the sun as the countryside is (country.SUN), with the buildings' shadows.
Facade pictures are London's (TR3) and Venice's clock (TR2), four to a texture (2 x 2 atlases) to spare layers.
"""
import math
import os
import struct

import numpy as np

import interior
from interior import Room, Builder, S, VDT
from country import SUN, SUN_RGB, AMB_RGB

GAME = os.environ.get('TR123_GAME') or r'C:\Program Files (x86)\Steam\steamapps\common\Tomb Raider I-III Remastered'   # the game folder (build.ps1 reads TR123_GAME too)
GY = 2560                   # street level
TOP = -7168                 # the town rooms' classic ceiling (open sky above; the clock tower's tip stays below it)
WALL_X = 27 * S             # the estate wall's town face
WALL_TOP = -1024
GATE_Z0, GATE_Z1 = 44, 46   # the gate: sector rows 44 and 45
GATE_TOP = 512
STOREY = 1280
ROOMS = [('TA', 22, 16), ('TB', 36, 18), ('TC', 52, 16)]      # key, first z (ring), nz; x 0..27
SPLITS = [37 * S, 53 * S]                                      # planes between them
FOG_GRID = 2 * S                                                # see Mesh.triangles: the engine fogs per vertex
# the estate's upper rooms behind the wall top: (room, first open z row, last + 1)
UPPER = [(40, 23, 33), (39, 33, 51), (38, 51, 65), (37, 65, 67)]
OPEN_X = (1, 26)
OPEN_Z = (23, 66)

# ---------------------------------------------------------------- textures
TILES = {'cobble': ('3', 642), 'slab': ('3', 1293), 'brick': ('3', 650), 'slate': ('3', 476)}
ATLAS = {                   # 2 x 2: top left, top right, bottom left, bottom right
    'atlasA': [('3', 3363), ('3', 3362), ('3', 521), ('3', 3366)],
    'atlasB': [('3', 449), ('3', 525), ('3', 3360), ('3', 3365)],
    'atlasC': [('3', 3358), 'clock', ('3', 3367), ('3', 3361)],
}


def textures(outdir):
    """key -> picture file (DDS of the games, or a composed PNG) for the town's new HD layers"""
    from PIL import Image
    out = {k: os.path.join(GAME, g, 'TEX', f'{i}.DDS') for k, (g, i) in TILES.items()}

    def load(src):
        if src == 'clock':          # Venice's clock face is four pictures: top half 235 | 236, bottom 233 | 234
            c = Image.new('RGB', (1024, 1024))
            for k, i in enumerate((235, 236, 233, 234)):
                im = Image.open(os.path.join(GAME, '2', 'TEX', f'{i}.DDS')).convert('RGB').resize((512, 512))
                c.paste(im, ((k % 2) * 512, (k // 2) * 512))
            return c.resize((512, 512), Image.LANCZOS)
        g, i = src
        # RGB, not RGBA: Pillow resamples RGBA premultiplied, and TR3's facade alpha is only a mask (mean ~10), so
        # the colour went black with red/yellow/white specks wherever the mask was ~0 (B0006)
        return Image.open(os.path.join(GAME, g, 'TEX', f'{i}.DDS')).convert('RGB').resize((512, 512), Image.LANCZOS)

    # 512 x 512 like every level layer: the game copies a level's pictures into one texture array of 512 x 512
    # layers (tomb123.exe 0x140009ba0) and silently skips a picture of any other size, which then draws black
    os.makedirs(outdir, exist_ok=True)
    for key, cells in ATLAS.items():
        A = Image.new('RGBA', (512, 512))
        for k, src in enumerate(cells):
            A.paste(load(src).resize((256, 256), Image.LANCZOS), ((k % 2) * 256, (k // 2) * 256))
        A.putalpha(255)     # TR3's facade pictures keep a mask in alpha (mean 2..80 of 255); TR1 reads alpha as cut-out
        p = os.path.join(outdir, f'town_{key}.png')
        A.save(p)
        out[key] = p
    return out


# HD materials: texture (a town key, or a GYM texture id), repeat in world units (> 0) or atlas cell (-1..-4: top
# left, top right, bottom left, bottom right), tint
MAT = dict(
    cobble=('cobble', 1024, (1, 1, 1)),
    slab=('slab', 1024, (1, 1, 1)),
    kerb=(3034, 512, (.9, .9, .88)),
    brick=('brick', 512, (1, 1, 1)),
    brick_dark=('brick', 512, (.78, .72, .7)),
    slate=('slate', 1024, (1, 1, 1)),
    slate_dark=('slate', 1024, (.8, .82, .86)),
    tiles=(1153, 1024, (1, 1, 1)),
    sash=('atlasA', -1, (1, 1, 1)),
    sash2=('atlasA', -2, (1, 1, 1)),
    lit=('atlasA', -3, (1, 1, 1)),
    shop=('atlasA', -4, (1, 1, 1)),
    ital=('atlasB', -1, (1, 1, 1)),
    bay=('atlasB', -2, (1, 1, 1)),
    pillars=('atlasB', -3, (1, 1, 1)),
    pediment=('atlasB', -4, (1, 1, 1)),
    door=('atlasC', -1, (1, 1, 1)),
    clock=('atlasC', -2, (1, 1, 1)),
    mansard=('atlasC', -3, (1, 1, 1)),
    columns=('atlasC', -4, (1, 1, 1)),
    stone=(3037, 1280, (1, 1, 1)),
    stone_pale=(3037, 1280, (1.15, 1.12, 1.05)),
    stone_base=(3034, 1024, (1, 1, 1)),
    ashlar=(3025, 1024, (1, 1, 1)),
    lead=(592, 1024, (.62, .64, .68)),
    iron=(592, 512, (.3, .3, .3)),
    red=(592, 512, (1.25, .16, .12)),
    glass=(1157, 1024, (.55, .6, .65)),
    lamp=(1157, 1024, (1, 1, 1)),
    wood=(25, 512, (.62, .48, .36)),
    paint_green=(25, 512, (.25, .42, .3)),
    paint_red=(25, 512, (.62, .16, .14)),
    paint_blue=(25, 512, (.2, .28, .5)),
    paint_black=(25, 512, (.16, .16, .17)),
    cloth_red=(3045, 512, (1.2, .35, .3)),
    cloth_green=(3045, 512, (.4, .85, .45)),
    cloth_blue=(3045, 512, (.4, .5, 1.1)),
    cloth_cream=(3045, 512, (1.25, 1.2, 1.0)),
    fruit_red=(3045, 256, (.94, .27, .16)),
    fruit_orange=(3045, 256, (1.04, .62, .21)),
    fruit_green=(3045, 256, (.48, .83, .27)),
    terracotta=(3034, 512, (1.05, .6, .42)),
)
GLOW = {'lamp': 1.0}
# classic object textures (GYM's own) by role
CLASSIC = dict(road=1004, pave=1011, roof=1016, facade=1135, wall=1011)
FULL = [(0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0)]
UP = np.array([0.0, -1.0, 0.0])


def side_pts(side, plane, s0, s1, top, bot):
    """a rectangle on a vertical plane looking toward side (E: +x ...), s0 < s1 along it, top < bot: TL TR BR BL as
    seen from the side it looks to, and its normal"""
    if side == 'E':
        return [(plane, top, s0), (plane, top, s1), (plane, bot, s1), (plane, bot, s0)], (1, 0, 0)
    if side == 'W':
        return [(plane, top, s1), (plane, top, s0), (plane, bot, s0), (plane, bot, s1)], (-1, 0, 0)
    if side == 'N':
        return [(s1, top, plane), (s0, top, plane), (s0, bot, plane), (s1, bot, plane)], (0, 0, 1)
    return [(s0, top, plane), (s1, top, plane), (s1, bot, plane), (s0, bot, plane)], (0, 0, -1)


DIRV = dict(E=(1, 0), W=(-1, 0), N=(0, 1), S=(0, -1))


# ---------------------------------------------------------------- HD mesh
class Mesh:
    """polygons (visible order: the engine's TL TR BR BL) with uvs, then triangles, clipped at the room planes"""

    def __init__(self):
        self.polys = []          # (mat, points (k, 3), uv (k, 2) bytes 0..255, normal)

    @staticmethod
    def visible(P, n):
        P = [np.asarray(p, float) for p in P]
        c = np.zeros(3)
        for k in range(1, len(P) - 1):
            c += np.cross(P[k + 1] - P[0], P[k] - P[0])
        return np.dot(c, n) >= 0

    def face(self, mat, pts, n, uv=None, sub=1):
        """a planar convex polygon; a tiled material repeats over the world (u along the face to the right, v down
        it), an atlas cell maps once (uv: fractions at the corners, default the whole cell over a quad)"""
        n = np.asarray(n, float)
        n = n / np.linalg.norm(n)
        P = [np.asarray(p, float) for p in pts]
        if len(P) == 4 and np.linalg.norm(P[0] - P[1]) < 1e-6:          # a triangle given as TL == TR
            P = [P[0], P[2], P[3]]
            if uv is not None:
                uv = [uv[0], uv[2], uv[3]]
        if not self.visible(P, n):
            P = P[::-1]
            if uv is not None:
                uv = uv[::-1]
        tex, T, _ = MAT[mat]
        if T < 0:
            cell = -T - 1
            if uv is None:
                uv = FULL if len(P) == 4 else [(0.5, 0.0), (1.0, 1.0), (0.0, 1.0)]
            ub, vb = (cell % 2) * 128 + 1, (cell // 2) * 128 + 1
            UV = np.array([(ub + u * 125, vb + v * 125) for u, v in uv], float)
            self.polys.append((mat, np.array(P), UV, n))
            return
        # tiled: u, v world-affine; pieces cut at every tile (and sub-tile) line
        if abs(n[1]) > 0.95:
            eu, ev = np.array([1.0, 0, 0]), np.array([0, 0, 1.0])
        else:
            eu = np.cross(-n, UP); eu /= np.linalg.norm(eu)
            ev = np.cross(eu, n); ev /= np.linalg.norm(ev)
        poly = [(p, float(p @ eu) / T * sub, float(p @ ev) / T * sub) for p in P]
        for piece in self._grid(poly):
            cu = sum(q[1] for q in piece) / len(piece)
            cv = sum(q[2] for q in piece) / len(piece)
            ku, kv = math.floor(cu / sub) * sub, math.floor(cv / sub) * sub
            pts2 = np.array([q[0] for q in piece])
            UV = np.array([(np.clip((q[1] - ku) / sub, 0, 1) * 255, np.clip((q[2] - kv) / sub, 0, 1) * 255)
                           for q in piece])
            self.polys.append((mat, pts2, UV, n))

    @staticmethod
    def _clip(poly, k, val, keep_ge):
        out = []
        for i in range(len(poly)):
            a, b = poly[i], poly[(i + 1) % len(poly)]
            ia = a[k] >= val - 1e-9 if keep_ge else a[k] <= val + 1e-9
            ib = b[k] >= val - 1e-9 if keep_ge else b[k] <= val + 1e-9
            if ia:
                out.append(a)
            if ia != ib:
                t = (val - a[k]) / (b[k] - a[k])
                out.append((a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t))
        return out

    def _grid(self, poly):
        pieces = [poly]
        for k in (1, 2):
            nxt = []
            for p in pieces:
                lo = math.floor(min(q[k] for q in p) + 1e-6)
                hi = math.ceil(max(q[k] for q in p) - 1e-6)
                for c in range(lo, hi):
                    q = self._clip(self._clip(p, k, c, True), k, c + 1, False)
                    if len(q) >= 3:
                        nxt.append(q)
            pieces = nxt
        return pieces

    # ------------------------------------------------------------ shapes
    def box(self, mat, x0, x1, y0, y1, z0, z1, skip=()):
        """axis-aligned box, y0 top < y1 bottom; mat: one or a dict by face (top, bottom, e, w, n, s, side)"""
        m = (lambda k: mat.get(k, mat.get('side'))) if isinstance(mat, dict) else (lambda k: mat)
        if 'top' not in skip:
            self.face(m('top'), [(x0, y0, z1), (x1, y0, z1), (x1, y0, z0), (x0, y0, z0)], (0, -1, 0))
        if 'bottom' not in skip:
            self.face(m('bottom'), [(x0, y1, z0), (x1, y1, z0), (x1, y1, z1), (x0, y1, z1)], (0, 1, 0))
        for side, plane, a0, a1 in (('E', x1, z0, z1), ('W', x0, z0, z1), ('N', z1, x0, x1), ('S', z0, x0, x1)):
            if side.lower() not in skip:
                p, n = side_pts(side, plane, a0, a1, y0, y1)
                self.face(m(side.lower()), p, n)

    def prism(self, mat, cx, cz, y0, y1, r0, r1, n=8, cap=True, rot=0.0):
        a = [rot + 2 * math.pi * (k + 0.5) / n for k in range(n)]
        P = lambda r, aa, y: (cx + r * math.sin(aa), y, cz + r * math.cos(aa))
        for k in range(n):
            a0 = a[k]
            a1 = a0 + 2 * math.pi / n   # unwrapped: a[0] made the last side's mid angle half a turn off (B0006)
            am = (a0 + a1) / 2
            slope = (r1 - r0) / max(abs(y1 - y0), 1)
            nrm = (math.sin(am), -slope, math.cos(am))
            if r0 > 0:
                self.face(mat, [P(r0, a1, y0), P(r0, a0, y0), P(r1, a0, y1), P(r1, a1, y1)], nrm)
            else:
                self.face(mat, [P(0, 0, y0), P(r1, a0, y1), P(r1, a1, y1)], nrm)
        if cap and r0 > 0:
            self.face(mat, [P(r0, a[k], y0) for k in range(n)], (0, -1, 0))

    def ledge(self, mat, side, plane, a0, a1, top, bot, out, back=0):
        """a strip standing out of a wall plane (cornice, string course, fascia)"""
        if side == 'E':
            self.box(mat, plane - back, plane + out, top, bot, a0, a1, skip=('w',))
        elif side == 'W':
            self.box(mat, plane - out, plane + back, top, bot, a0, a1, skip=('e',))
        elif side == 'N':
            self.box(mat, a0, a1, top, bot, plane - back, plane + out, skip=('s',))
        else:
            self.box(mat, a0, a1, top, bot, plane - out, plane + back, skip=('n',))

    # ------------------------------------------------------------ triangles
    def triangles(self):
        """-> list of (mat, P (3, 3), UV (3, 2), n), cut at the town rooms' planes"""
        out = []
        for mat, P, UV, n in self.polys:
            for k in range(1, len(P) - 1):
                tri = [(P[0], UV[0]), (P[k], UV[k]), (P[k + 1], UV[k + 1])]
                parts = [tri]
                for zc in SPLITS:
                    nxt = []
                    for t in parts:
                        zs = [q[0][2] for q in t]
                        if min(zs) < zc - 1 and max(zs) > zc + 1:
                            for keep_ge in (False, True):
                                q = self._clip_uv(t, zc, keep_ge)
                                for j in range(1, len(q) - 1):
                                    nxt.append([q[0], q[j], q[j + 1]])
                        else:
                            nxt.append(t)
                    parts = nxt
                # the engine fogs per vertex (exp(-(d / 15000)^2) at the corners, blended over the face), so a facade
                # spanning many sectors fogged far less in its middle than a person standing there. Cut every
                # triangle on a world grid (shared edges get the same cuts: no cracks); uvs stay affine.
                for ax in (0, 1, 2):
                    nxt = []
                    for t in parts:
                        vs = [q[0][ax] for q in t]
                        cuts = [c * FOG_GRID for c in range(math.floor(min(vs) / FOG_GRID) + 1,
                                                            math.ceil(max(vs) / FOG_GRID))
                                if min(vs) + 1 < c * FOG_GRID < max(vs) - 1]
                        pieces = [t]
                        for c in cuts:
                            rest = []
                            for p in pieces:
                                for keep_ge in (False, True):
                                    q = self._clip_uv(p, c, keep_ge, ax)
                                    if len(q) >= 3:
                                        rest.append(q)
                            pieces = rest
                        for q in pieces:
                            for j in range(1, len(q) - 1):
                                nxt.append([q[0], q[j], q[j + 1]])
                    parts = nxt
                for t in parts:
                    out.append((mat, np.array([q[0] for q in t]), np.array([q[1] for q in t]), n))
        return out

    @staticmethod
    def _clip_uv(poly, zc, keep_ge, ax=2):
        out = []
        for i in range(len(poly)):
            a, b = poly[i], poly[(i + 1) % len(poly)]
            ia = a[0][ax] >= zc if keep_ge else a[0][ax] <= zc
            ib = b[0][ax] >= zc if keep_ge else b[0][ax] <= zc
            if ia:
                out.append(a)
            if ia != ib:
                t = (zc - a[0][ax]) / (b[0][ax] - a[0][ax])
                out.append((a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t))
        return out


# ---------------------------------------------------------------- the plan
STYLES = {
    # ground storey, upper storeys (cycled), top storey (or None)
    'brick': ('shop', ['sash'], None),
    'brick2': ('shop', ['sash2', 'lit'], None),
    'house': ('sash', ['sash'], None),
    'house2': ('sash2', ['sash2'], None),
    'stucco': ('shop', ['bay'], None),
    'grand': ('pillars', ['ital'], None),
    'hall': ('columns', ['ital'], 'pediment'),
}


class Bldg:
    def __init__(self, key, x0, x1, z0, z1, storeys, roof, style, ridge='x', outside=False, wall='brick',
                 roofmat='slate', fascia='paint_green', chimneys=True):
        self.key, self.x0, self.x1, self.z0, self.z1 = key, x0, x1, z0, z1
        self.storeys, self.roof, self.style, self.ridge, self.outside = storeys, roof, style, ridge, outside
        self.wall, self.roofmat, self.fascia, self.chimneys = wall, roofmat, fascia, chimneys
        self.eave = GY - storeys * STOREY
        self.X0, self.X1, self.Z0, self.Z1 = x0 * S, (x1 + 1) * S, z0 * S, (z1 + 1) * S

    def cells(self):
        return [(x, z) for x in range(self.x0, self.x1 + 1) for z in range(self.z0, self.z1 + 1)]

    def roof_top(self):
        if self.roof == 'gable':
            w = (self.X1 - self.X0) if self.ridge == 'z' else (self.Z1 - self.Z0)
            return self.eave - 0.62 * w / 2
        if self.roof == 'mansard':
            return self.eave - 1280
        return self.eave - 448


BUILDINGS = [
    # south of the south lane (z 29..31)
    Bldg('A1', 14, 19, 23, 28, 4, 'flat', 'grand', fascia='paint_black'),
    Bldg('A2', 9, 13, 23, 28, 3, 'gable', 'brick', ridge='x', fascia='paint_red'),
    Bldg('A3', 5, 8, 23, 28, 3, 'gable', 'house2', ridge='x', roofmat='tiles'),
    # between the south lane and the square
    Bldg('B1', 14, 19, 32, 37, 3, 'gable', 'stucco', ridge='z', fascia='paint_blue'),
    Bldg('B2', 9, 13, 32, 37, 3, 'gable', 'brick2', ridge='x', fascia='paint_green', roofmat='slate_dark'),
    Bldg('B3', 5, 8, 32, 37, 2, 'gable', 'house', ridge='x', roofmat='tiles'),
    # the town hall on the square's west side
    Bldg('HALL', 5, 8, 38, 51, 3, 'flat', 'hall', wall='stone_pale', chimneys=False),
    # between the square and the north lane
    Bldg('D1', 14, 19, 52, 57, 3, 'mansard', 'grand', fascia='paint_black'),
    Bldg('D2', 9, 13, 52, 57, 3, 'gable', 'brick2', ridge='x', fascia='paint_red'),
    Bldg('D3', 5, 8, 52, 57, 2, 'gable', 'house', ridge='x', roofmat='tiles'),
    # north of the north lane (z 58..60)
    Bldg('E1', 14, 19, 61, 66, 3, 'gable', 'brick', ridge='z', fascia='paint_blue', roofmat='slate_dark'),
    Bldg('E2', 9, 13, 61, 66, 3, 'gable', 'stucco', ridge='x', fascia='paint_green'),
    Bldg('E3', 5, 8, 61, 66, 2, 'gable', 'house2', ridge='x'),
    # the west row, backing on the town's edge
    Bldg('W1', 1, 4, 23, 37, 3, 'gable', 'house', ridge='z', wall='brick_dark'),
    Bldg('W2', 1, 4, 38, 51, 2, 'gable', 'house2', ridge='z', roofmat='tiles'),
    Bldg('W3', 1, 4, 52, 66, 3, 'gable', 'house', ridge='z', wall='brick_dark', roofmat='slate_dark'),
    # across the high street's ends, outside the rooms
    Bldg('SEND', 20, 26, 17, 22, 3, 'gable', 'stucco', ridge='x', outside=True, fascia='paint_green'),
    Bldg('NEND', 20, 26, 67, 72, 4, 'mansard', 'grand', outside=True, fascia='paint_black'),
]
GRID = {c: b for b in BUILDINGS for c in b.cells()}
TOWER = (6 * S, 8 * S, 44 * S, 46 * S)                       # the clock tower on the town hall (x0 x1 z0 z1)
TOWER_Y = dict(base=-1280, stage=-3328, clock=-4864, belfry=-5888, tip=-6980)
MONUMENT = (14, 44)                                           # its cell (raised 2 clicks: the plinth)
LAMPS = [(20.45, 25.5), (20.45, 33.5), (20.45, 41.0), (20.45, 49.0), (20.45, 55.5), (20.45, 63.5),
         (9.55, 38.55), (9.55, 51.45), (18.55, 51.45)]
WALL_LAMPS = [(GATE_Z0 * S - 520, ), (GATE_Z1 * S + 520, )]
STALLS = [(11.5, 50.3, 'cloth_red'), (14.0, 50.3, 'cloth_green'), (16.5, 50.3, 'cloth_blue')]
BENCHES = [(12.2, 44.5, 90), (16.8, 44.5, 270), (14.5, 41.8, 0), (14.5, 47.2, 180)]
PHONE = (18.5, 38.55)
POSTBOX = (20.4, 37.6)


def in_town(c):
    return OPEN_X[0] <= c[0] <= OPEN_X[1] and OPEN_Z[0] <= c[1] <= OPEN_Z[1]


def ground(c):
    """None (a building, or outside), 'road' or 'pave'"""
    if not in_town(c) or c in GRID:
        return None
    x, z = c
    if 20 <= x <= 26:
        return 'pave' if x in (20, 26) else 'road'
    if 9 <= x <= 19 and 38 <= z <= 51:
        return 'square'
    return 'road'                                             # the lanes


# ---------------------------------------------------------------- HD geometry
def facades(M):
    for b in BUILDINGS:
        ground_m, upper, top = STYLES[b.style]
        for side in 'EWNS':
            dx, dz = DIRV[side]
            if side in 'EW':
                plane = b.X1 if side == 'E' else b.X0
                cells = [((b.x1 if side == 'E' else b.x0), z) for z in range(b.z0, b.z1 + 1)]
            else:
                plane = b.Z1 if side == 'N' else b.Z0
                cells = [(x, (b.z1 if side == 'N' else b.z0)) for x in range(b.x0, b.x1 + 1)]
            run = []
            for c in cells:
                nb = (c[0] + dx, c[1] + dz)
                a = c[1] if side in 'EW' else c[0]
                if ground(nb) is not None:
                    run.append(a)
                    continue
                if run:
                    street_run(M, b, side, plane, run); run = []
                o = GRID.get(nb)
                if o is not None and o is not b and o.eave > b.eave:
                    p, n = side_pts(side, plane, a * S, (a + 1) * S, b.eave, o.eave)
                    M.face(b.wall, p, n)
                elif o is None and not in_town(nb) and b.outside:
                    p, n = side_pts(side, plane, a * S, (a + 1) * S, b.eave, GY)
                    M.face(b.wall, p, n)
            if run:
                street_run(M, b, side, plane, run)
        roof(M, b)


def street_run(M, b, side, plane, run):
    """facade bays over consecutive sectors a (along the wall) that look onto a street"""
    ground_m, upper, top = STYLES[b.style]
    a0, a1 = run[0] * S, (run[-1] + 1) * S
    nb = len(run)
    # bays: left to right as seen from the street (the order of `run` is increasing world coordinate)
    for i, a in enumerate(run):
        s0, s1 = a * S, (a + 1) * S
        for k in range(b.storeys):
            top_y, bot_y = GY - (k + 1) * STOREY, GY - k * STOREY
            if k == 0:
                m = ground_m
                if ground_m == 'shop':
                    m = 'door' if i % 3 == 1 or nb == 1 else 'shop'
                elif ground_m in ('sash', 'sash2'):
                    m = 'door' if i % 2 == 0 else ground_m
                elif ground_m in ('pillars', 'columns'):
                    mid = (nb - 1) / 2
                    m = 'door' if abs(i - mid) < 0.75 else ground_m
            elif k == b.storeys - 1 and top:
                m = top
            else:
                m = upper[(k - 1 + (i if b.style == 'brick2' else 0)) % len(upper)]
            p, n = side_pts(side, plane, s0, s1, top_y, bot_y)
            M.face(m, p, n)
    # string course, cornice, shop fascias
    M.ledge('stone_base', side, plane, a0, a1, GY - STOREY - 40, GY - STOREY + 24, 40)
    M.ledge('stone_base', side, plane, a0, a1, b.eave - 128, b.eave + 64, 112)
    if ground_m == 'shop':
        M.ledge(b.fascia, side, plane, a0, a1, GY - STOREY + 24, GY - STOREY + 250, 56)
    if b.style in ('grand', 'hall') and b.storeys > 1:
        M.ledge('stone_base', side, plane, a0, a1, GY - 2 * STOREY - 32, GY - 2 * STOREY + 32, 32)


def roof(M, b):
    X0, X1, Z0, Z1, ye = b.X0, b.X1, b.Z0, b.Z1, b.eave
    if b.roof == 'gable':
        oh = 160
        if b.ridge == 'z':
            half = (X1 - X0) / 2; xm = X0 + half; rise = 0.62 * half; yr = ye - rise
            yo = ye + oh * rise / half
            M.face(b.roofmat, [(xm, yr, Z0), (xm, yr, Z1), (X1 + oh, yo, Z1), (X1 + oh, yo, Z0)], (rise, -half, 0))
            M.face(b.roofmat, [(xm, yr, Z1), (xm, yr, Z0), (X0 - oh, yo, Z0), (X0 - oh, yo, Z1)], (-rise, -half, 0))
            M.face('wood', [(X1, ye, Z0), (X1 + oh, ye, Z0), (X1 + oh, ye, Z1), (X1, ye, Z1)], (0, 1, 0))
            M.face('wood', [(X0 - oh, ye, Z0), (X0, ye, Z0), (X0, ye, Z1), (X0 - oh, ye, Z1)], (0, 1, 0))
            M.face(gable_mat(b), [(xm, yr, Z0), (X1, ye, Z0), (X0, ye, Z0)], (0, 0, -1))
            M.face(gable_mat(b), [(xm, yr, Z1), (X0, ye, Z1), (X1, ye, Z1)], (0, 0, 1))
            ends = [(xm, Z0 + 384), (xm, Z1 - 384)]
        else:
            half = (Z1 - Z0) / 2; zm = Z0 + half; rise = 0.62 * half; yr = ye - rise
            yo = ye + oh * rise / half
            M.face(b.roofmat, [(X1, yr, zm), (X0, yr, zm), (X0, yo, Z1 + oh), (X1, yo, Z1 + oh)], (0, -half, rise))
            M.face(b.roofmat, [(X0, yr, zm), (X1, yr, zm), (X1, yo, Z0 - oh), (X0, yo, Z0 - oh)], (0, -half, -rise))
            M.face('wood', [(X0, ye, Z1), (X1, ye, Z1), (X1, ye, Z1 + oh), (X0, ye, Z1 + oh)], (0, 1, 0))
            M.face('wood', [(X0, ye, Z0 - oh), (X1, ye, Z0 - oh), (X1, ye, Z0), (X0, ye, Z0)], (0, 1, 0))
            M.face(gable_mat(b), [(X0, yr, zm), (X0, ye, Z0), (X0, ye, Z1)], (-1, 0, 0))
            M.face(gable_mat(b), [(X1, yr, zm), (X1, ye, Z1), (X1, ye, Z0)], (1, 0, 0))
            ends = [(X0 + 384, zm), (X1 - 384, zm)]
        if b.chimneys:
            for cx, cz in ends:
                M.box('brick', cx - 224, cx + 224, yr - 720, yr + 200, cz - 288, cz + 288, skip=('bottom',))
                M.box('stone_base', cx - 256, cx + 256, yr - 784, yr - 720, cz - 320, cz + 320, skip=())
                for off in (-128, 128):
                    if b.ridge == 'z':
                        M.prism('terracotta', cx, cz + off, yr - 960, yr - 784, 52, 64, n=6)
                    else:
                        M.prism('terracotta', cx + off, cz, yr - 960, yr - 784, 52, 64, n=6)
    elif b.roof == 'flat':
        M.face('lead', [(X0, ye, Z1), (X1, ye, Z1), (X1, ye, Z0), (X0, ye, Z0)], (0, -1, 0))
        t = 160
        par = 'stone_pale' if b.style == 'hall' else 'stone'
        for x0, x1, z0, z1 in ((X0, X1, Z0, Z0 + t), (X0, X1, Z1 - t, Z1), (X0, X0 + t, Z0 + t, Z1 - t),
                               (X1 - t, X1, Z0 + t, Z1 - t)):
            M.box(par, x0, x1, ye - 448, ye, z0, z1, skip=('bottom', 'top'))
        for x0, x1, z0, z1 in ((X0 - 48, X1 + 48, Z0 - 48, Z0 + t + 32), (X0 - 48, X1 + 48, Z1 - t - 32, Z1 + 48),
                               (X0 - 48, X0 + t + 32, Z0 + t + 32, Z1 - t - 32),
                               (X1 - t - 32, X1 + 48, Z0 + t + 32, Z1 - t - 32)):
            M.box('stone_base', x0, x1, ye - 512, ye - 448, z0, z1)
    elif b.roof == 'mansard':
        ins, h = 480, 1280
        yt = ye - h
        top = [(X0 + ins, Z0 + ins), (X1 - ins, Z0 + ins), (X1 - ins, Z1 - ins), (X0 + ins, Z1 - ins)]
        # each side: bays of the mansard picture, the top edge pulled in by the inset (a trapezoid at the ends)
        for side in 'EWNS':
            if side in 'EW':
                L0, L1 = Z0, Z1
            else:
                L0, L1 = X0, X1
            nb = int(round((L1 - L0) / S))
            for i in range(nb):
                a0, a1 = L0 + i * S, L0 + (i + 1) * S
                t0 = L0 + ins + (a0 - L0) * (L1 - L0 - 2 * ins) / (L1 - L0)
                t1 = L0 + ins + (a1 - L0) * (L1 - L0 - 2 * ins) / (L1 - L0)
                if side == 'E':
                    pts = [(X1 - ins, yt, t0), (X1 - ins, yt, t1), (X1, ye, a1), (X1, ye, a0)]; n = (h, -ins, 0)
                elif side == 'W':
                    pts = [(X0 + ins, yt, t1), (X0 + ins, yt, t0), (X0, ye, a0), (X0, ye, a1)]; n = (-h, -ins, 0)
                elif side == 'N':
                    pts = [(t1, yt, Z1 - ins), (t0, yt, Z1 - ins), (a0, ye, Z1), (a1, ye, Z1)]; n = (0, -ins, h)
                else:
                    pts = [(t0, yt, Z0 + ins), (t1, yt, Z0 + ins), (a1, ye, Z0), (a0, ye, Z0)]; n = (0, -ins, -h)
                M.face('mansard', pts, n)
        M.box({'top': 'lead', 'side': 'stone_base'}, X0 + ins - 64, X1 - ins + 64, yt - 64, yt, Z0 + ins - 64,
              Z1 - ins + 64, skip=('bottom',))


def gable_mat(b):
    return b.wall if b.wall.startswith('brick') else 'brick'


def tower(M):
    x0, x1, z0, z1 = TOWER
    Y = TOWER_Y
    cx, cz = (x0 + x1) / 2, (z0 + z1) / 2
    M.box('brick', x0, x1, Y['stage'], Y['base'], z0, z1, skip=('top', 'bottom'))
    M.box('stone_base', x0 - 64, x1 + 64, Y['stage'], Y['stage'] + 128, z0 - 64, z1 + 64, skip=())
    M.box('ashlar', x0, x1, Y['clock'], Y['stage'], z0, z1, skip=('top', 'bottom'))
    w = 1440
    for side in 'EWNS':
        if side in 'EW':
            plane = x1 + 20 if side == 'E' else x0 - 20
            p, n = side_pts(side, plane, cz - w / 2, cz + w / 2, Y['clock'] + 48, Y['clock'] + 48 + w)
        else:
            plane = z1 + 20 if side == 'N' else z0 - 20
            p, n = side_pts(side, plane, cx - w / 2, cx + w / 2, Y['clock'] + 48, Y['clock'] + 48 + w)
        M.face('clock', p, n)
    M.box('stone_base', x0 - 96, x1 + 96, Y['clock'] - 96, Y['clock'] + 64, z0 - 96, z1 + 96, skip=())
    # the belfry: corner piers and a parapet round an open lantern (a dark core)
    p = 320
    for xa, za in ((x0, z0), (x1 - p, z0), (x0, z1 - p), (x1 - p, z1 - p)):
        M.box('stone_pale', xa, xa + p, Y['belfry'], Y['clock'] - 96, za, za + p, skip=('top', 'bottom'))
    M.box('paint_black', x0 + 200, x1 - 200, Y['belfry'], Y['clock'] - 96, z0 + 200, z1 - 200, skip=('top', 'bottom'))
    M.box('stone_base', x0 - 64, x1 + 64, Y['belfry'] - 96, Y['belfry'], z0 - 64, z1 + 64, skip=())
    # the spire
    M.prism('slate_dark', cx, cz, Y['tip'], Y['belfry'] - 96, 0, (x1 - x0) / 2 * 1.414 + 40, n=4, rot=0.0)
    M.prism('iron', cx, cz, Y['tip'] - 180, Y['tip'] + 40, 18, 18, n=6)
    M.prism('red', cx, cz, Y['tip'] - 240, Y['tip'] - 180, 0, 40, n=6, cap=False)


def streets(M):
    for x in range(OPEN_X[0], OPEN_X[1] + 1):
        for z in range(OPEN_Z[0], OPEN_Z[1] + 1):
            g = ground((x, z))
            if g is None:               # the monument's cell too: its octagonal steps leave the corners open (B0006)
                continue
            X0, X1, Z0, Z1 = x * S, (x + 1) * S, z * S, (z + 1) * S
            mat = 'cobble' if g == 'road' else 'slab'
            if g in ('pave', 'square'):            # a kerb along the carriageway / lanes
                for side, (dx, dz) in DIRV.items():
                    if ground((x + dx, z + dz)) == 'road':
                        k = 128
                        if side == 'E':
                            M.face('kerb', [(X1 - k, GY, Z1), (X1, GY, Z1), (X1, GY, Z0), (X1 - k, GY, Z0)], (0, -1, 0)); X1 -= k
                        elif side == 'W':
                            M.face('kerb', [(X0, GY, Z1), (X0 + k, GY, Z1), (X0 + k, GY, Z0), (X0, GY, Z0)], (0, -1, 0)); X0 += k
                        elif side == 'N':
                            M.face('kerb', [(X0, GY, Z1), (X1, GY, Z1), (X1, GY, Z1 - k), (X0, GY, Z1 - k)], (0, -1, 0)); Z1 -= k
                        else:
                            M.face('kerb', [(X0, GY, Z0 + k), (X1, GY, Z0 + k), (X1, GY, Z0), (X0, GY, Z0)], (0, -1, 0)); Z0 += k
            M.face(mat, [(X0, GY, Z1), (X1, GY, Z1), (X1, GY, Z0), (X0, GY, Z0)], (0, -1, 0), sub=2)


def estate_wall(M):
    """the estate wall's town face, its coping, plinth and buttresses, the gate's surround and lanterns"""
    X = WALL_X
    g0, g1 = GATE_Z0 * S, GATE_Z1 * S
    for z0, z1, top, bot in ((OPEN_Z[0] * S, g0, WALL_TOP, GY), (g0, g1, WALL_TOP, GATE_TOP),
                             (g1, (OPEN_Z[1] + 1) * S, WALL_TOP, GY)):
        p, n = side_pts('W', X, z0, z1, top, bot)
        M.face('stone', p, n)
    M.ledge('stone_base', 'W', X, OPEN_Z[0] * S, (OPEN_Z[1] + 1) * S, WALL_TOP, WALL_TOP + 128, 160)
    for z0, z1 in ((OPEN_Z[0] * S, g0 - 320), (g1 + 320, (OPEN_Z[1] + 1) * S)):
        M.ledge('stone_base', 'W', X, z0, z1, GY - 448, GY, 96)
    for zc in range(26, 66, 6):
        if GATE_Z0 - 2 <= zc <= GATE_Z1 + 1:
            continue
        M.ledge('stone', 'W', X, zc * S - 192, zc * S + 192, WALL_TOP + 256, GY, 224)
    # the gate: piers, lintel, cornice
    for z0, z1 in ((g0 - 320, g0), (g1, g1 + 320)):
        M.ledge('ashlar', 'W', X, z0, z1, GATE_TOP - 256, GY, 192)
    M.ledge('ashlar', 'W', X, g0 - 320, g1 + 320, GATE_TOP - 384, GATE_TOP, 192)
    M.ledge('stone_base', 'W', X, g0 - 400, g1 + 400, GATE_TOP - 480, GATE_TOP - 384, 256)
    M.ledge('stone_pale', 'W', X, (g0 + g1) / 2 - 160, (g0 + g1) / 2 + 160, GATE_TOP - 320, GATE_TOP + 96, 232)
    for zc in (g0 - 560, g1 + 560):
        M.ledge('iron', 'W', X, zc - 24, zc + 24, GATE_TOP - 700, GATE_TOP - 640, 220)
        lamp(M, X - 220, zc, GATE_TOP - 640, small=True)


def lamp(M, x, z, y_top, small=False):
    """a lantern hanging from / standing on y_top (its glass below)"""
    r = 110 if small else 130
    h = 260 if small else 340
    M.box('lamp', x - r, x + r, y_top, y_top + h, z - r, z + r, skip=('top',))
    M.prism('iron', x, z, y_top - 150, y_top, 0, r + 40, n=4, rot=0.0, cap=False)
    M.box('iron', x - r - 20, x + r + 20, y_top + h, y_top + h + 32, z - r - 20, z + r + 20)


def furniture(M):
    for lx, lz in LAMPS:
        x, z = lx * S, lz * S
        M.prism('iron', x, z, GY - 360, GY, 70, 95, n=8)
        M.prism('iron', x, z, GY - 1980, GY - 360, 38, 46, n=8, cap=False)
        lamp(M, x, z, GY - 2320 + 0)
    # the monument in the square: two steps, a pedestal, an obelisk
    mx, mz = (MONUMENT[0] + 0.5) * S, (MONUMENT[1] + 0.5) * S
    M.prism('stone', mx, mz, GY - 256, GY, 560, 560, n=8, rot=math.pi / 8)
    M.prism('stone', mx, mz, GY - 512, GY - 256, 440, 440, n=8, rot=math.pi / 8)
    M.box('stone_pale', mx - 300, mx + 300, GY - 1600, GY - 512, mz - 300, mz + 300, skip=('bottom',))
    M.box('stone_base', mx - 340, mx + 340, GY - 1700, GY - 1600, mz - 340, mz + 340)
    M.prism('stone_pale', mx, mz, GY - 3900, GY - 1700, 150, 250, n=4)
    M.prism('stone_pale', mx, mz, GY - 4200, GY - 3900, 0, 150, n=4, cap=False)
    # benches round it
    for bx, bz, deg in BENCHES:
        bench(M, bx * S, bz * S, deg)
    # market stalls on the square's north side
    for sx, sz, cloth in STALLS:
        stall(M, sx * S, sz * S, cloth)
    # a red telephone box, a pillar box
    px, pz = PHONE[0] * S, PHONE[1] * S
    M.box('red', px - 300, px + 300, GY - 1500, GY, pz - 300, pz + 300, skip=('bottom',))
    for side in 'EWNS':
        if side in 'EW':
            p, n = side_pts(side, px + (306 if side == 'E' else -306), pz - 200, pz + 200, GY - 1200, GY - 380)
        else:
            p, n = side_pts(side, pz + (306 if side == 'N' else -306), px - 200, px + 200, GY - 1200, GY - 380)
        M.face('glass', p, n)
    M.box('red', px - 330, px + 330, GY - 1640, GY - 1500, pz - 330, pz + 330)
    M.prism('red', px, pz, GY - 1760, GY - 1640, 170, 467, n=4, cap=True)
    bx, bz = POSTBOX[0] * S, POSTBOX[1] * S
    M.prism('red', bx, bz, GY - 900, GY, 150, 150, n=12)
    M.prism('red', bx, bz, GY - 1010, GY - 900, 60, 175, n=12)
    M.box('paint_black', bx - 90, bx + 90, GY - 700, GY - 660, bz - 158, bz + 158, skip=())


def bench(M, x, z, deg):
    """a park bench facing deg (0: +z)"""
    a = math.radians(deg)
    fx, fz = math.sin(a), math.cos(a)            # facing
    rx, rz = fz, -fx                             # its right
    def bx(c0, c1, f0, f1, y0, y1, mat):
        pts = lambda f, c: (x + fx * f + rx * c, z + fz * f + rz * c)
        xs = [pts(f, c)[0] for f in (f0, f1) for c in (c0, c1)]
        zs = [pts(f, c)[1] for f in (f0, f1) for c in (c0, c1)]
        M.box(mat, min(xs), max(xs), y0, y1, min(zs), max(zs))
    bx(-560, 560, -150, 150, GY - 246, GY - 186, 'wood')                 # seat
    bx(-560, 560, -190, -150, GY - 706, GY - 326, 'wood')                # back
    for c in (-480, 480):
        bx(c - 30, c + 30, -180, 160, GY - 706, GY, 'iron')


def produce(M, mat, cx, z, rng):
    """Two offset rows of small faceted fruit, with room for the seller's wrist."""
    for row in range(8):
        for side in (-1, 1):
            x = cx + side*32 + rng.uniform(-3, 3)
            cz = z - 214 + row*70 + rng.uniform(-4, 4)
            r = rng.uniform(27, 32)
            # The short spans fit inside a single patch of peel. Use local UVs
            # so the mesh stays small even where a tray crosses a tile seam.
            phase = rng.uniform(0, math.pi)
            def point(a, height, radius):
                return (x + r*radius*math.sin(a), GY-535-r*height, cz + r*radius*math.cos(a))
            for k in range(6):
                a, b = phase + k*math.pi/3, phase + (k+1)*math.pi/3
                rings = ((0., .42), (.84, 1.), (1.62, .81), (2., 0.))
                for (lo,rl),(hi,rh) in zip(rings,rings[1:]):
                    pts = [point(a,lo,rl), point(b,lo,rl), point(b,hi,rh)]
                    if rh:
                        pts.append(point(a,hi,rh))
                    n = np.array([math.sin((a+b)/2), (rh-rl)/(hi-lo), math.cos((a+b)/2)])
                    if not M.visible(pts,n):
                        pts.reverse()
                    uv = np.array([(92,92),(92,148),(148,148),(148,92)][:len(pts)],float)
                    M.polys.append((mat,np.array(pts),uv,n/np.linalg.norm(n)))


def stall(M, x, z, cloth):
    """a market stall: a table, posts, a sloping canopy, produce"""
    M.box('wood', x - 560, x + 560, GY - 495, GY - 435, z - 380, z + 380)
    M.box(cloth, x - 540, x + 540, GY - 435, GY - 40, z - 390, z - 360, skip=('top', 'bottom'))
    y_lo, y_hi = GY - 1650, GY - 1870
    for px in (x - 520, x + 520):
        for pz in (z - 360, z + 360):
            M.prism('wood', px, pz, y_lo + (pz - (z - 560)) / 1080 * (y_hi - y_lo) - 20, GY, 26, 26, n=6)
    pts = [(x - 640, y_lo, z - 560), (x + 640, y_lo, z - 560), (x + 640, y_hi, z + 520), (x - 640, y_hi, z + 520)]
    M.face(cloth, pts, (0, -1, -0.2))
    M.face(cloth, pts[::-1], (0, 1, 0.2))
    rng = np.random.default_rng(int(x) * 7 + int(z))
    for k in range(6):
        cx = x - 420 + k * 168
        mat = ['fruit_red', 'fruit_orange', 'fruit_green'][int(rng.integers(0, 3))]
        M.box('wood', cx - 70, cx + 70, GY - 535, GY - 495, z - 260, z + 330)
        produce(M, mat, cx, z, np.random.default_rng(int(cx)+int(z)))


# ---------------------------------------------------------------- lighting
def occluders():
    """boxes (x0, x1, y0, y1, z0, z1) that cast the sun's shadows: buildings (to their roofs' middle), the estate
    wall, the clock tower"""
    out = []
    for b in BUILDINGS:
        out.append((b.X0, b.X1, (b.eave + b.roof_top()) / 2, GY, b.Z0, b.Z1))
    out.append((WALL_X, WALL_X + S, WALL_TOP, GY, 0, 80 * S))
    x0, x1, z0, z1 = TOWER
    out.append((x0, x1, TOWER_Y['belfry'], GY, z0, z1))
    return np.array(out, float)


def shade(P, N, tint, glow):
    """direct (l) and ambient (c) light as country.shade, with shadows from the occluders"""
    f = np.clip((N @ SUN) / 0.71, 0, 1)
    O = P + N * 6.0
    sh = np.ones(len(P))
    inv = 1.0 / SUN
    for x0, x1, y0, y1, z0, z1 in occluders():
        t1 = (np.array([x0, y0, z0]) - O) * inv
        t2 = (np.array([x1, y1, z1]) - O) * inv
        tmin = np.minimum(t1, t2).max(1)
        tmax = np.maximum(t1, t2).min(1)
        hit = (tmax >= np.maximum(tmin, 1.0))
        sh[hit] = 0.0
    up = np.clip(-N[:, 1], 0, 1)
    # walls darken toward the street (light from the sky reaches the bottom of a street less)
    depth = np.clip((P[:, 1] - (GY - 3000)) / 3000, 0, 1)
    occ = 1.0 - 0.22 * depth * (1 - up)
    l = SUN_RGB[None, :] * (f * sh)[:, None] * tint
    c = AMB_RGB[None, :] * ((1.0 + 0.2 * (1 - up)) * occ)[:, None] * tint
    g = glow > 0
    if g.any():
        l[g] = np.array([255, 236, 190]) * glow[g, None]
        c[g] = np.array([255, 236, 190]) * glow[g, None]
    return np.clip(l, 0, 255), np.clip(c, 0, 255)


# ---------------------------------------------------------------- rooms
class TownRoom(Room):
    """a town room: its classic faces come from the cells (roles mapped to GYM object textures); faces of a None
    band are not drawn"""

    def all_faces(self):
        out = []
        for m, p, n in self.cell_faces():
            if m is None:
                continue
            out.append(((0, 1024, CLASSIC[m], (1, 1, 1)), p, np.asarray(n, float), None, None))
        return out


class Town(Builder):
    def __init__(self, A, fd_append, say):
        super().__init__(A, fd_append, say)
        g = self.room('G', 26, GATE_Z0 - 1, 3, GATE_Z1 - GATE_Z0 + 2, GATE_TOP, GY, flags=0x100, ambient=5600,
                      amb=(0.46, 0.43, 0.39))
        g.fill(27, 27, GATE_Z0, GATE_Z1 - 1, GY, GATE_TOP, 'stone_base', 'stone', [(0, 'stone')])
        for z in range(GATE_Z0, GATE_Z1):
            g.links[(26, z)] = 'TB'
            g.links[(28, z)] = 24
        g.opening('TB', 'W', WALL_X, GATE_Z0 * S, GATE_Z1 * S, GATE_TOP, GY)
        g.opening(24, 'E', WALL_X + S, GATE_Z0 * S, GATE_Z1 * S, GATE_TOP, GY)
        self.town = []
        for k, (key, z0, nz) in enumerate(ROOMS):
            r = TownRoom(key, 0, z0, 28, nz, TOP, GY, flags=0x100, ambient=4800, amb=(0.78, 0.75, 0.68))
            self.rooms[key] = r
            self.town.append(r)
            for x in range(OPEN_X[0], OPEN_X[1] + 1):
                for z in range(z0 + 1, z0 + nz - 1):
                    c = (x, z)
                    b = GRID.get(c)
                    if b is not None:
                        r.cells[c] = interior.Cell(b.eave, TOP, 'roof', None, [(0, None)], side='facade')
                    elif c == MONUMENT:
                        r.cells[c] = interior.Cell(GY - 512, TOP, 'pave', None, [(0, None)], side='wall')
                    else:
                        r.cells[c] = interior.Cell(GY, TOP, 'road' if ground(c) == 'road' else 'pave', None,
                                                   [(0, 'wall'), (GY - WALL_TOP, None)])
            tx0, tx1, tz0, tz1 = TOWER
            for x in range(tx0 // S, tx1 // S):
                for z in range(tz0 // S, tz1 // S):
                    if (x, z) in r.cells:
                        r.cells[(x, z)] = interior.Cell(-5632, TOP, 'roof', None, [(0, None)], side='facade')
            # the gate first: a wall plane's first opening is the one cell_faces cuts
            if key == 'TB':
                for z in range(GATE_Z0, GATE_Z1):
                    r.links[(27, z)] = 'G'
                r.opening('G', 'E', WALL_X, GATE_Z0 * S, GATE_Z1 * S, GATE_TOP, GY)
            # the neighbouring town rooms (door data on the shared ring rows, portals the whole width and height)
            if k > 0:
                prev = ROOMS[k - 1][0]
                for x in range(OPEN_X[0], OPEN_X[1] + 1):
                    r.links[(x, z0)] = prev
                r.opening(prev, 'S', (z0 + 1) * S, OPEN_X[0] * S, (OPEN_X[1] + 1) * S, TOP, GY)
            if k + 1 < len(ROOMS):
                nxt = ROOMS[k + 1][0]
                for x in range(OPEN_X[0], OPEN_X[1] + 1):
                    r.links[(x, z0 + nz - 1)] = nxt
                r.opening(nxt, 'N', (z0 + nz - 1) * S, OPEN_X[0] * S, (OPEN_X[1] + 1) * S, TOP, GY)
            # over the estate wall into the upper rooms
            for ui, ua, ub in UPPER:
                a, bnd = max(ua, z0 + 1), min(ub, z0 + nz - 1)
                if a < bnd:
                    r.opening(ui, 'E', WALL_X, a * S, bnd * S, -4096, WALL_TOP)

    def connect(self):
        """after place() and link(): the estate's side of the gate (room 24) and of the views over the wall"""
        for z in range(GATE_Z0, GATE_Z1):
            # room 24's west ring: door data up to room 39 (whose wall top is there); the gate's rows lead to G
            s = self.existing_sector(24, 27, z)
            fd = self.A.floordata
            assert s[3] == -127 or (s[0] and fd[s[0]] & 0x1F == 1 and fd[s[0] + 1] == 39), ('room 24: gate sector', z, s)
            s[:] = [self.door_fd('G'), 0xFFFF, 255, -127, 255, -127]
        self.add_portal(24, 'G', 'W', WALL_X + S, GATE_Z0 * S, GATE_Z1 * S, GATE_TOP, GY)
        self.cut_classic(24, 'x', WALL_X + S, GATE_Z0 * S, GATE_Z1 * S, GATE_TOP, GY)
        n = 0
        for key, z0, nz in ROOMS:
            for ui, ua, ub in UPPER:
                a, bnd = max(ua, z0 + 1), min(ub, z0 + nz - 1)
                if a < bnd:
                    self.add_portal(ui, key, 'W', WALL_X, a * S, bnd * S, -4096, WALL_TOP)
                    n += 1
        self.apply_decor()
        self.say(f'town: gate in room 24 at x {WALL_X + S}, z {GATE_Z0 * S}..{GATE_Z1 * S}; {n} portals over the wall; '
                 f'rooms {[(r.key, r.index) for r in self.rooms.values()]}')

    def room_of(self, z):
        for key, z0, nz in ROOMS:
            if z < (z0 + nz - 1) * S:
                return self.rooms[key]
        return self.rooms[ROOMS[-1][0]]

    def hd_town(self, layer_of, TL):
        """-> {room index: VDT vertices} of the town rooms and the gate"""
        M = Mesh()
        streets(M)
        estate_wall(M)
        facades(M)
        tower(M)
        furniture(M)
        tris = M.triangles()
        lay = {}

        def layer(mat):
            if mat not in lay:
                tex = MAT[mat][0]
                lay[mat] = TL[tex] if isinstance(tex, str) else layer_of(tex)
            return lay[mat]

        buckets = {r.key: [] for r in self.town}
        for t in tris:
            mat, P, UV, n = t
            c = P.mean(0) + n * 4
            buckets[self.room_of(c[2]).key].append(t)
        out = {}
        for r in self.town:
            ts = buckets[r.key]
            nt = len(ts)
            P = np.array([t[1] for t in ts], float).reshape(-1, 3)
            N = np.repeat(np.array([t[3] for t in ts], float), 3, axis=0)
            UV = np.array([t[2] for t in ts], float).reshape(-1, 2)
            tint = np.repeat(np.array([MAT[t[0]][2] for t in ts], float), 3, axis=0)
            glow = np.repeat(np.array([GLOW.get(t[0], 0.0) for t in ts], float), 3)
            L = np.repeat(np.array([layer(t[0]) for t in ts], np.uint16), 3)
            l, c = shade(P, N, tint, glow)
            v = np.zeros(nt * 3, VDT)
            ox, oz = r.x0 * S, r.z0 * S
            assert np.abs(P[:, 0] - ox).max() < 32767 and np.abs(P[:, 2] - oz).max() < 32767
            v['p'][:, 0] = np.round(P[:, 0] - ox); v['p'][:, 1] = np.round(P[:, 1]); v['p'][:, 2] = np.round(P[:, 2] - oz)
            v['n'][:, :3] = np.clip(np.round(N * 127 + 127), 0, 254)
            v['n'][:, 3] = L
            v['l'][:, :3] = np.round(l); v['l'][:, 3] = np.clip(np.round(UV[:, 0]), 0, 255)
            v['c'][:, :3] = np.round(c); v['c'][:, 3] = np.clip(np.round(UV[:, 1]), 0, 255)
            out[r.index] = v
            self.say(f'town HD {r.key}: room {r.index}, {nt} triangles')
        g = self.rooms['G']
        out[g.index] = interior.hd_arrays(g.all_faces(), g.shade, g.x0 * S, g.z0 * S, layer_of)
        self.say(f'town HD G: room {g.index}, {len(out[g.index]) // 3} triangles')
        return out


# ---------------------------------------------------------------- townsfolk
# (id, slot, x, z in sectors, facing degrees: 0 = +z north, 90 = +x east)
TOWNSFOLK = [
    ('porter', 32, 25.2, 43.2, 270),          # by the gate
    ('constable', 10, 22.6, 47.0, 250),
    ('punk', 9, 21.6, 39.2, 300),
    ('guard', 15, 23.0, 65.6, 180),           # at the bank, the high street's north end
    ('businesswoman', 16, 20.7, 52.8, 120),
    ('stranger', 20, 13.0, 45.6, 100),        # round the monument
    ('colonel', 23, 15.9, 43.4, 290),
    ('grocer', 7, 11.5, 50.85, 180),          # behind the market stalls
    ('salesman', 25, 14.0, 50.85, 180),
    ('fishmonger', 186, 16.5, 50.85, 180),
    ('monk', 187, 12.1, 41.2, 40),
    ('brother', 188, 12.8, 40.5, 10),
    ('tourist', 31, 17.2, 40.3, 300),
    ('clerk', 185, 10.4, 44.0, 90),           # before the town hall
    ('mayor', 34, 10.4, 46.3, 90),
    ('mountaineer', 26, 7.0, 30.4, 90),       # in the south lane
    ('traveller', 24, 17.8, 30.6, 260),
    ('drifter', 73, 23.5, 58.2, 200),
    ('swat', 18, 18.8, 59.4, 90),             # in the north lane
    ('sergeant', 11, 8.6, 59.0, 90),
    ('dealer', 28, 22.0, 63.0, 160),
    ('loafer', 27, 25.4, 60.0, 270),
    ('cabby', 7, 21.0, 27.0, 30),             # a second of the civilian's model (quest: near)
    # the rest of TR2's and TR3's people (extras.IMPORTS_TR2)
    ('blackcoat', 12, 23.5, 24.6, 0),         # the high street's south end
    ('docker', 29, 24.5, 30.2, 300),
    ('exterminator', 125, 22.2, 33.8, 60),
    ('watchman', 13, 25.4, 35.5, 270),
    ('furtrader', 75, 23.6, 41.6, 270),
    ('butler', 149, 25.6, 46.5, 240),         # by the gate
    ('hunter', 74, 24.4, 51.0, 270),
    ('mechanic', 148, 23.0, 54.4, 270),
    ('dockhand', 14, 21.6, 56.0, 90),
    ('woodcutter', 107, 24.2, 62.0, 240),
    ('plumber', 122, 10.5, 30.5, 90),          # the south lane
    ('deckhand', 33, 13.4, 29.4, 180),
    ('musician', 123, 15.0, 38.8, 180),       # the square
    ('masked', 19, 18.5, 48.5, 225),
    ('pilgrim', 76, 6.0, 59.5, 90),           # the north lane: asleep at its end
    ('explorer', 124, 11.8, 58.6, 90),
    ('welder', 98, 14.5, 59.5, 270),
]
