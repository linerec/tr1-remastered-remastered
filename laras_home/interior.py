"""Interiors built from a sector description: the museum behind the library and the village church (nave, bell
tower). One description gives the classic room (sectors, faces, vertex light, lights), the HD mesh (TRG submesh,
lights, ambient cubes) and the portals.

Conventions (as country.py): world units, y down, sectors of 1024. A room spans sectors x0..x0+nx-1, z0..z0+nz-1
including a border ring; two rooms that meet share a plane, each one's border sector there being the other's
first open sector. Faces are given as 4 points TL, TR, BR, BL of a planar quad and the normal of their visible
side (orient() puts them in visible order; TL == TR makes a triangle).

Lighting: house rooms in TR1 Remastered have HD ambient cubes on their floor sectors (the library's are warm,
~100/55/37) and a few TRG lights (x, y, z world, rgb, 1); every TRG light also draws an unoccluded glow, so none may
sit behind a closed door (Room.light hd=0, Room cube=...); the vertex colours carry the baked light (c ~ the lit colour, l ~ a quarter of it). Classic vertex light is
0 (bright) .. 8191 (dark): the library's run 3140..5904 under ambient 5904.
"""
import math
import struct

import numpy as np

from country import Country

S = 1024
VDT = np.dtype([('p', '<i2', 4), ('n', 'u1', 4), ('l', 'u1', 4), ('c', 'u1', 4)])
DIRS = dict(E=(1, 0), W=(-1, 0), N=(0, 1), S=(0, -1))

# materials: HD texture id (DDS), world size of one texture repeat (0: fit the face once), classic object texture,
# HD tint
MATS = dict(
    marble=(23, 1024, 176, (1, 1, 1)),
    coffer=(15, 1024, 166, (1, 1, 1)),
    panel=(17, 1024, 169, (1, 1, 1)),
    damask=(18, 1024, 170, (1, .9, .9)),
    plaster=(14, 1024, 165, (1, 1, 1)),
    whitewash=(14, 1024, 165, (1.15, 1.12, 1.05)),
    plaster_sk=(24, 1024, 177, (1, 1, 1)),
    wood=(25, 1024, 179, (1, 1, 1)),
    oak=(25, 512, 179, (.62, .48, .36)),
    dark_marble=(48, 1024, 240, (1, 1, 1)),
    red_marble=(49, 1024, 241, (1, 1, 1)),
    beam=(1128, 1024, 195, (1, 1, 1)),
    beam_dark=(1128, 1024, 195, (.6, .5, .42)),
    frame=(50, 0, 244, (1, 1, 1)),
    gilt=(50, 512, 244, (1, 1, 1)),
    relief1=(53, 0, 245, (1, 1, 1)),
    relief2=(55, 0, 247, (1, 1, 1)),
    stone=(3037, 1280, 1011, (1, 1, 1)),
    stone_in=(3037, 1280, 1011, (.92, .9, .86)),
    stone_base=(3034, 1024, 1013, (1, 1, 1)),
    ashlar=(3025, 1024, 1135, (1, 1, 1)),
    slate=(592, 1024, 1067, (1, 1, 1)),
    glass=(1157, 0, 248, (1, 1, 1)),
    door_wood=(1130, 1024, 1073, (1, 1, 1)),
    gold=(3007, 512, 1098, (1, .85, .55)),
    bronze=(3011, 1024, 1098, (1.25, .92, .55)),
    iron=(592, 512, 1067, (.35, .33, .32)),
    cloth=(18, 512, 170, (1.15, .45, .42)),
    linen=(14, 512, 165, (1.25, 1.25, 1.2)),
    fabric=(3045, 512, 170, (1, 1, 1)),          # crumpled cloth (TR2's bed linen): coats, cases
    candle=(14, 512, 165, (1.3, 1.25, 1.1)),
    flame=(3007, 512, 1098, (1.4, 1.1, .5)),
    roof=(1153, 1024, 1016, (1, 1, 1)),
    lead=(592, 1024, 1067, (.7, .72, .75)),
    gravel=(1103, 1024, 1004, (1, 1, 1)),
)
PAINTINGS = [8, 9, 10, 11, 12, 158, 159, 161, 160, 205, 202, 203]
PAINT_OT = [200, 201]


def mat_of(mat):
    """(hd id, T, classic ot, tint) of a material name or tuple"""
    return MATS[mat] if isinstance(mat, str) else mat


class Cell:
    __slots__ = ('floor', 'ceil', 'fmat', 'cmat', 'bands', 'side', 'nofloor', 'noceil')

    def __init__(self, floor, ceil, fmat, cmat, bands, side=None):
        self.floor, self.ceil, self.fmat, self.cmat, self.bands = floor, ceil, fmat, cmat, bands
        self.side = side or bands[0][1]
        self.nofloor = fmat is None
        self.noceil = cmat is None


class Room:
    def __init__(self, key, x0, z0, nx, nz, yt, yb, flags=0, ambient=5800, amb=(0.3, 0.29, 0.27), cube=None):
        self.key, self.x0, self.z0, self.nx, self.nz, self.yt, self.yb = key, x0, z0, nx, nz, yt, yb
        self.flags, self.ambient = flags, ambient
        self.amb = np.array(amb, float)
        # HD ambient cube for every sector (6 RGBA = 24 bytes): lights moving things (Lara, doors) without TRG lights
        self.cube = None if cube is None else bytes(bytearray(int(c) for c in cube))
        assert self.cube is None or len(self.cube) == 24
        self.cells = {}
        self.links = {}                      # sector -> room key (or index): the door floor data
        self.openings = []                   # portals: dict(to, side, at, a0, a1, top, bot)
        self.quads = []                      # (mat, pts, normal, tint, glow)
        self.cquads = []                     # the same, classic only (what cut_classic draws again of a wall)
        self.lights = []                     # (x, y, z, radius, rgb, hd strength)
        self.items = []                      # (object id, x, top y, z, angle): set on a surface at top y
        self.index = None
        self.blocked = {}                    # wall sectors that are furniture: floor and ceiling, no walls against them

    # ------------------------------------------------------------ description
    def fill(self, sx0, sx1, sz0, sz1, floor, ceil, fmat, cmat, bands, side=None):
        for sx in range(sx0, sx1 + 1):
            for sz in range(sz0, sz1 + 1):
                self.cells[(sx, sz)] = Cell(floor, ceil, fmat, cmat, bands, side)

    def solid(self, sx, sz, furniture=False):
        c = self.cells.pop((sx, sz), None)
        if furniture:
            self.blocked[(sx, sz)] = c

    def opening(self, to, side, at, a0, a1, top, bot):
        self.openings.append(dict(to=to, side=side, at=at, a0=a0, a1=a1, top=top, bot=bot))

    def quad(self, mat, pts, normal, tint=None, glow=None):
        n = np.asarray(normal, float)
        self.quads.append((mat, [tuple(map(float, p)) for p in pts], n / (np.linalg.norm(n) + 1e-12), tint, glow))

    def tri(self, mat, a, b, c, normal, tint=None, glow=None):
        self.quad(mat, [a, a, b, c], normal, tint, glow)

    def light(self, x, y, z, radius, rgb, hd=90.0):
        """hd=0: bakes into the vertex light and lights the classic room, but is no TRG light. A TRG light draws a
        glow that nothing occludes (not even a closed door item): one behind a door shows as a halo on the door."""
        self.lights.append((x, y, z, radius, np.asarray(rgb, float), hd))

    def box(self, mat, x0, x1, y0, y1, z0, z1, skip=(), tint=None, glow=None):
        """an axis-aligned box (y0 top < y1 bottom); mat: one material or dict by face (top, bottom, e, w, n, s,
        side = the default)"""
        m = (lambda k: mat.get(k, mat.get('side'))) if isinstance(mat, dict) else (lambda k: mat)
        if 'top' not in skip:
            self.quad(m('top'), [(x0, y0, z1), (x1, y0, z1), (x1, y0, z0), (x0, y0, z0)], (0, -1, 0), tint, glow)
        if 'bottom' not in skip:
            self.quad(m('bottom'), [(x1, y1, z1), (x0, y1, z1), (x0, y1, z0), (x1, y1, z0)], (0, 1, 0), tint, glow)
        if 'e' not in skip:
            self.quad(m('e'), [(x1, y0, z0), (x1, y0, z1), (x1, y1, z1), (x1, y1, z0)], (1, 0, 0), tint, glow)
        if 'w' not in skip:
            self.quad(m('w'), [(x0, y0, z1), (x0, y0, z0), (x0, y1, z0), (x0, y1, z1)], (-1, 0, 0), tint, glow)
        if 'n' not in skip:
            self.quad(m('n'), [(x1, y0, z1), (x0, y0, z1), (x0, y1, z1), (x1, y1, z1)], (0, 0, 1), tint, glow)
        if 's' not in skip:
            self.quad(m('s'), [(x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0)], (0, 0, -1), tint, glow)

    def prism(self, mat, cx, cz, y0, y1, r0, r1, n=8, cap=True, rot=0.0, tint=None, glow=None):
        """an n-sided upright frustum: radius r0 at y0 (top), r1 at y1 (bottom)"""
        a = [rot + 2 * math.pi * (k + 0.5) / n for k in range(n)]
        for k in range(n):
            a0 = a[k]
            a1 = a0 + 2 * math.pi / n   # unwrapped: a[0] made the last side's mid angle half a turn off (B0006)
            p = lambda r, aa, y: (cx + r * math.sin(aa), y, cz + r * math.cos(aa))
            am = (a0 + a1) / 2
            nrm = (math.sin(am), (r1 - r0) / max(abs(y1 - y0), 1) * -1, math.cos(am))
            self.quad(mat, [p(r0, a1, y0), p(r0, a0, y0), p(r1, a0, y1), p(r1, a1, y1)], nrm, tint, glow)
            if cap and r0 > 0:
                self.quad(mat, [(cx, y0, cz), (cx, y0, cz), p(r0, a0, y0), p(r0, a1, y0)], (0, -1, 0), tint, glow)

    def wall_rect(self, mat, side, at, a0, a1, top, bot, off=0.0, tint=None, glow=None, top1=None):
        """a rectangle on a wall plane seen from inside the room: side = the wall (E: the plane x = at, seen from
        the west...), a0 < a1 along the wall, top < bot, off: distance in front of the plane; top1: the top at a1
        if it differs (a sloping top)"""
        t0, t1 = top, top if top1 is None else top1
        if side == 'E':
            X = at - off
            self.quad(mat, [(X, t1, a1), (X, t0, a0), (X, bot, a0), (X, bot, a1)], (-1, 0, 0), tint, glow)
        elif side == 'W':
            X = at + off
            self.quad(mat, [(X, t0, a0), (X, t1, a1), (X, bot, a1), (X, bot, a0)], (1, 0, 0), tint, glow)
        elif side == 'N':
            Z = at - off
            self.quad(mat, [(a0, t0, Z), (a1, t1, Z), (a1, bot, Z), (a0, bot, Z)], (0, 0, -1), tint, glow)
        else:
            Z = at + off
            self.quad(mat, [(a1, t1, Z), (a0, t0, Z), (a0, bot, Z), (a1, bot, Z)], (0, 0, 1), tint, glow)

    def wall_point(self, side, at, a, y, off=0.0):
        """the world point on a wall (as wall_rect)"""
        if side == 'E':
            return (at - off, y, a)
        if side == 'W':
            return (at + off, y, a)
        if side == 'N':
            return (a, y, at - off)
        return (a, y, at + off)

    def lancet(self, side, at, centre, w, sill, spring, apex, off=6.0, glass='glass', frame='stone_base',
               glow=1.0, fw=96):
        """a pointed window on a wall: glass and a stone surround"""
        a0, a1 = centre - w / 2, centre + w / 2
        N = {'E': (-1, 0, 0), 'W': (1, 0, 0), 'N': (0, 0, -1), 'S': (0, 0, 1)}[side]
        P = lambda a, y, o=off: self.wall_point(side, at, a, y, o)
        self.wall_rect(glass, side, at, a0, a1, spring, sill, off=off, glow=glow)
        self.quad(glass, [P(centre, apex), P(centre, apex), P(a1, spring), P(a0, spring)], N, glow=glow)
        o2 = off - 2
        self.wall_rect(frame, side, at, a0 - fw, a0, spring, sill + fw, off=o2)
        self.wall_rect(frame, side, at, a1, a1 + fw, spring, sill + fw, off=o2)
        self.wall_rect(frame, side, at, a0 - fw, a1 + fw, sill, sill + fw, off=o2)
        self.quad(frame, [P(a0 - fw, spring, o2), P(centre, apex - fw, o2), P(centre, apex, o2), P(a0, spring, o2)], N)
        self.quad(frame, [P(centre, apex - fw, o2), P(a1 + fw, spring, o2), P(a1, spring, o2), P(centre, apex, o2)], N)

    # ------------------------------------------------------------ faces from the cells
    def cell_faces(self):
        out = []
        for (sx, sz), c in list(self.cells.items()) + list(self.blocked.items()):
            x0, z0, x1, z1 = sx * S, sz * S, (sx + 1) * S, (sz + 1) * S
            if not c.nofloor:
                out.append((c.fmat, [(x0, c.floor, z1), (x1, c.floor, z1), (x1, c.floor, z0), (x0, c.floor, z0)],
                            (0, -1, 0)))
            if not c.noceil:
                out.append((c.cmat, [(x1, c.ceil, z1), (x0, c.ceil, z1), (x0, c.ceil, z0), (x1, c.ceil, z0)],
                            (0, 1, 0)))
            for d, (dx, dz) in DIRS.items():
                if (sx, sz) in self.blocked:
                    break
                n = self.cells.get((sx + dx, sz + dz))
                # the wall: its ends (left, right as seen from inside the cell), the normal into the cell
                if d == 'E':
                    a, b, nrm, plane = (x1, z1), (x1, z0), (-1, 0, 0), (x1, z0, z1)
                elif d == 'W':
                    a, b, nrm, plane = (x0, z0), (x0, z1), (1, 0, 0), (x0, z0, z1)
                elif d == 'N':
                    a, b, nrm, plane = (x0, z1), (x1, z1), (0, 0, -1), (z1, x0, x1)
                else:
                    a, b, nrm, plane = (x1, z0), (x0, z0), (0, 0, 1), (z0, x0, x1)
                spans = []
                if (sx + dx, sz + dz) in self.blocked:
                    continue
                if n is not None:
                    if n.floor < c.floor:
                        spans.append((n.floor, c.floor, [(0, n.side)], c.floor))
                    if n.ceil > c.ceil:
                        spans.append((c.ceil, n.ceil, c.bands, c.floor))
                else:
                    holes = [o for o in self.openings
                             if o['side'] == d and o['at'] == plane[0] and o['a0'] < plane[2] and o['a1'] > plane[1]]
                    if not holes:
                        spans.append((c.ceil, c.floor, c.bands, c.floor))
                    else:
                        o = holes[0]
                        assert o['a0'] <= plane[1] and o['a1'] >= plane[2], ('opening must cover whole sectors', o)
                        if o['top'] > c.ceil:
                            spans.append((c.ceil, o['top'], c.bands, c.floor))
                        if o['bot'] < c.floor:
                            spans.append((o['bot'], c.floor, c.bands, c.floor))
                for top, bot, bands, base in spans:
                    for k, (h, mat) in enumerate(bands):
                        hb = base - h                                   # band bottom (y)
                        ht = base - bands[k + 1][0] if k + 1 < len(bands) else -1e9
                        t, bt = max(top, ht), min(bot, hb)
                        if t < bt:
                            out.append((mat, [(a[0], t, a[1]), (b[0], t, b[1]), (b[0], bt, b[1]), (a[0], bt, a[1])],
                                        nrm))
        return out

    def all_faces(self):
        """(mat, pts, normal, tint, glow)"""
        return [(m, p, np.asarray(n, float), None, None) for m, p, n in self.cell_faces()] + self.quads

    # ------------------------------------------------------------ lighting
    def shade(self, P, N):
        """rgb brightness (1 = full) at points P with normals N"""
        B = np.tile(self.amb, (len(P), 1)).astype(float)
        for x, y, z, r, rgb, _ in self.lights:
            d = np.array([x, y, z], float) - P
            dist = np.linalg.norm(d, axis=1) + 1e-6
            lam = np.clip((d * N).sum(1) / dist, 0, 1) * 0.7 + 0.3
            f = np.clip(1 - dist / r, 0, 1) ** 1.6
            B += (lam * f)[:, None] * rgb[None, :]
        return B


def orient(q, n):
    """TL TR BR BL in visible order (mirrored left-right if given the other way round)"""
    Q = [np.asarray(p, float) for p in q]
    c = np.cross(Q[2] - Q[0], Q[1] - Q[0]) + np.cross(Q[3] - Q[0], Q[2] - Q[0])
    if np.dot(c, n) < 0:
        return [q[1], q[0], q[3], q[2]], True
    return q, False


def _split(p, normal, T, maxs=512):
    """split a planar quad (TL, TR, BR, BL) into sub-quads at texture tile lines and at most maxs apart, with
    0..255 uvs from world position (u along the face, v down); T <= 0: the texture once over the whole quad"""
    P = [np.array(q, float) for q in p]
    if T <= 0:
        return [(P, [(0, 0), (255, 0), (255, 255), (0, 255)])]
    n = np.asarray(normal, float)
    horiz = abs(n[1]) > 0.7
    eu = P[1] - P[0]; ev = P[3] - P[0]
    if np.linalg.norm(eu) < 1e-6:                       # triangle given as TL == TR
        eu = P[2] - P[3]
    lu, lv = np.linalg.norm(eu), max(np.linalg.norm(ev), np.linalg.norm(P[2] - P[1]))

    def world_uv(q):
        if horiz:
            return q[0], -q[2]
        if abs(n[0]) >= abs(n[2]):
            s = q[2] if n[0] > 0 else -q[2]
        else:
            s = -q[0] if n[2] > 0 else q[0]
        return s, q[1]

    def cuts(L, w0, w1):
        ts = {0.0, 1.0}
        lo, hi = min(w0, w1), max(w0, w1)
        k = math.floor(lo / T) + 1
        while k * T < hi - 1e-3:
            ts.add((k * T - w0) / (w1 - w0)); k += 1
        m = max(1, int(math.ceil(L / maxs - 1e-6)))
        for i in range(1, m):
            ts.add(i / m)
        return sorted(t for t in ts if -1e-6 <= t <= 1 + 1e-6)

    at = lambda s, t: (1 - t) * ((1 - s) * P[0] + s * P[1]) + t * ((1 - s) * P[3] + s * P[2])
    pu = P[1] if np.linalg.norm(P[1] - P[0]) > 1e-6 else P[2]
    p0u = P[0] if np.linalg.norm(P[1] - P[0]) > 1e-6 else P[3]
    su = cuts(lu, world_uv(p0u)[0], world_uv(pu)[0]) if abs(world_uv(pu)[0] - world_uv(p0u)[0]) > 1e-3 else [0.0, 1.0]
    w0, w1 = world_uv(P[0])[1], world_uv(P[3])[1]
    sv = cuts(lv, w0, w1) if abs(w1 - w0) > 1e-3 else [0.0, 1.0]
    out = []
    for s0, s1 in zip(su[:-1], su[1:]):
        for t0, t1 in zip(sv[:-1], sv[1:]):
            q = [at(s0, t0), at(s1, t0), at(s1, t1), at(s0, t1)]
            c = sum(q) / 4
            wu, wv = world_uv(c)
            bu, bv = math.floor(wu / T) * T, math.floor(wv / T) * T
            uv = []
            for v in q:
                a, b = world_uv(v)
                uv.append((int(round(np.clip((a - bu) / T, 0, 1) * 255)), int(round(np.clip((b - bv) / T, 0, 1) * 255))))
            out.append((q, uv))
    return out


def classic_pieces(pts, n, T):
    """sub-quads for classic faces (one object texture per piece)"""
    return _split(pts, n, T if T <= 0 else max(T, 1024), maxs=max(T, 1024) if T > 0 else 1e9)


def hd_arrays(faces, shade, ox, oz, layer_of, scale=170.0):
    """VDT vertices (3 per triangle) of faces [(mat, pts, normal, tint, glow)], lit by shade(P, N)"""
    lst = []
    for mat, pts, n, tint, glow in faces:
        hd, T, ot, mt = mat_of(mat)
        tt = np.asarray(tint if tint is not None else mt, float)
        pts, _ = orient(pts, n)
        for q, uv in _split(pts, n, T):
            lst.append((layer_of(hd), q, n, uv, tt, -1.0 if glow is None else glow))
    if not lst:
        return np.zeros(0, VDT)
    nq = len(lst)
    Q = np.array([e[1] for e in lst], float)                      # (nq, 4, 3)
    Nn = np.array([e[2] for e in lst], float)                     # (nq, 3)
    UV = np.array([e[3] for e in lst], float)                     # (nq, 4, 2)
    TT = np.array([e[4] for e in lst], float)                     # (nq, 3)
    G = np.array([e[5] for e in lst], float)                      # (nq,)
    L = np.array([e[0] for e in lst], np.uint8)
    B = shade(Q.reshape(-1, 3), np.repeat(Nn, 4, axis=0)).reshape(nq, 4, 3)
    B = np.maximum(B, G[:, None, None])
    col = np.clip(TT[:, None, :] * B * scale, 0, 255)            # (nq, 4, 3)
    order = np.array([0, 1, 2, 0, 2, 3])
    v = np.zeros(nq * 6, VDT)
    P6 = Q[:, order].reshape(-1, 3)
    v['p'][:, 0] = np.round(P6[:, 0] - ox); v['p'][:, 1] = np.round(P6[:, 1]); v['p'][:, 2] = np.round(P6[:, 2] - oz)
    assert np.abs(P6[:, 0] - ox).max() < 32767 and np.abs(P6[:, 2] - oz).max() < 32767
    v['n'][:, :3] = np.repeat(np.clip(np.round(Nn * 127 + 127), 0, 254), 6, axis=0)
    v['n'][:, 3] = np.repeat(L, 6)
    C6 = col[:, order].reshape(-1, 3)
    U6 = UV[:, order].reshape(-1, 2)
    v['c'][:, :3] = np.round(C6); v['c'][:, 3] = U6[:, 1]
    v['l'][:, :3] = np.round(C6 * 0.55); v['l'][:, 3] = U6[:, 0]
    return v


def classic_light(b):
    return int(np.clip(7000 - 3600 * b, 700, 7900))


class Builder:
    def __init__(self, A, fd_append, say):
        self.A, self.fd_append, self.say = A, fd_append, say
        self.rooms = {}
        self.decor = {}                      # existing room index -> Room (faces and lights added to it)

    def room(self, *a, **k):
        r = Room(*a, **k)
        self.rooms[r.key] = r
        return r

    def decorate(self, index, amb=(0.33, 0.31, 0.29)):
        """a Room standing for an existing room: its quads go into that room (classic and HD)"""
        if index not in self.decor:
            rm = self.A.rooms[index]
            self.decor[index] = Room(('decor', index), rm.x // S, rm.z // S, rm.nx, rm.nz, rm.yt, rm.yb, amb=amb)
        return self.decor[index]

    def idx(self, key):
        return key if isinstance(key, int) else self.rooms[key].index

    def door_fd(self, to):
        return self.fd_append(self.A.floordata, [(1, [self.idx(to)])])

    # ------------------------------------------------------------ classic rooms
    def place(self):
        """append the rooms to the level"""
        base = len(self.A.rooms)
        for k, r in enumerate(self.rooms.values()):
            r.index = base + k
        for r in self.rooms.values():
            self.A.rooms.append(self.classic(r))

    def _classic_faces(self, r, rm, faces):
        vid = {(v[0], v[1], v[2]): i for i, v in enumerate(rm.verts)}
        P, N, ids_new, glow_v = [], [], [], {}
        base = len(rm.verts)

        def v(p, n):
            key = (int(round(p[0])) - rm.x, int(round(p[1])), int(round(p[2])) - rm.z)
            if key not in vid or vid[key] < base:
                if key in vid and vid[key] >= base:
                    return vid[key]
                vid[key] = len(rm.verts)
                rm.verts.append((key[0], key[1], key[2], 0))
                P.append((key[0] + rm.x, key[1], key[2] + rm.z)); N.append(n)
            return vid[key]

        for mat, pts, n, tint, glow in faces:
            hd, T, ot, _ = mat_of(mat)
            pts, _ = orient(pts, n)
            for q, _uv in classic_pieces(pts, n, T):
                ids = [v(p, n) for p in q]
                if glow is not None:
                    for i in ids:
                        glow_v[i] = max(glow_v.get(i, 0), glow)
                if ids[0] == ids[1]:
                    rm.tris.append((ids[0], ids[2], ids[3], ot))
                else:
                    rm.quads.append((ids[0], ids[1], ids[2], ids[3], ot))
        B = r.shade(np.array(P, float).reshape(-1, 3), np.array(N, float).reshape(-1, 3)).mean(1)
        for k in range(base, len(rm.verts)):
            x, y, z, _ = rm.verts[k]
            lit = classic_light(max(B[k - base], glow_v.get(k, 0)))
            rm.verts[k] = (x, y, z, lit)
        rm.vattr = list(getattr(rm, 'vattr', []))[:base] + [0] * (len(rm.verts) - base)
        rm.vlight2 = list(getattr(rm, 'vlight2', []))[:base] + [v[3] for v in rm.verts[base:]]
        assert len(rm.verts) <= 3900, (r.key, len(rm.verts))   # engine buffer: 4096 per room

    def classic(self, r):
        A = self.A
        rm = type(A.rooms[0])()
        rm.x, rm.z, rm.nx, rm.nz = r.x0 * S, r.z0 * S, r.nx, r.nz
        rm.yt, rm.yb = r.yt, r.yb
        rm.sectors = []
        for ix in range(r.nx):
            for iz in range(r.nz):
                cell = (r.x0 + ix, r.z0 + iz)
                c = r.cells.get(cell)
                if cell in r.links:
                    rm.sectors.append([-1, 0xFFFF, 255, -127, 255, -127])      # door floor data: after place()
                elif c is not None:
                    assert c.floor % 256 == 0 and c.ceil % 256 == 0, (r.key, cell)
                    rm.sectors.append([0, 0xFFFF, 255, c.floor // 256, 255, c.ceil // 256])
                else:
                    rm.sectors.append([0, 0xFFFF, 255, -127, 255, -127])
        rm.verts, rm.quads, rm.tris = [], [], []
        rm.vattr, rm.vlight2 = [], []
        self._classic_faces(r, rm, r.all_faces())
        rm.sprites, rm.portals = [], []
        rm.lights = [(int(x), int(y), int(z), int(min(8191, 3600 * float(np.mean(rgb)))), int(rad))
                     for x, y, z, rad, rgb, _ in r.lights][:8]
        rm.ambient = r.ambient
        rm.statics = []
        rm.alt = -1
        rm.flags = r.flags
        self.say(f'interior {r.key}: room {r.index}, {len(rm.verts)} classic vertices, {len(rm.quads)} quads, '
                 f'{len(rm.tris)} triangles, {len(r.lights)} lights')
        return rm

    def link(self):
        """door floor data and portals of the new rooms (after place(): every index is known)"""
        for r in self.rooms.values():
            rm = self.A.rooms[r.index]
            for cell, to in r.links.items():
                s = rm.sectors[(cell[0] - r.x0) * r.nz + (cell[1] - r.z0)]
                s[0] = self.door_fd(to)
            for o in r.openings:
                Country.portal(rm, self.idx(o['to']), o['side'], o['at'], o['a0'], o['a1'], o['top'], o['bot'])

    def apply_decor(self):
        """classic quads of the decorations of existing rooms"""
        for index, r in self.decor.items():
            rm = self.A.rooms[index]
            n0 = len(rm.quads)
            self._classic_faces(r, rm, r.quads + r.cquads)
            self.say(f'interior: room {index} decorated, {len(rm.quads) - n0} classic quads added')

    def trigger(self, key, sx, sz, funcs):
        """floor data functions on an open sector of a new room"""
        s = self.sector(key, sx, sz)
        assert s[0] == 0 and s[3] != -127, (key, sx, sz, s)
        s[0] = self.fd_append(self.A.floordata, funcs)

    def sector(self, key, sx, sz):
        r = self.rooms[key]
        return self.A.rooms[r.index].sectors[(sx - r.x0) * r.nz + (sz - r.z0)]

    def existing_sector(self, index, sx, sz):
        rm = self.A.rooms[index]
        return rm.sectors[(sx - rm.x // S) * rm.nz + (sz - rm.z // S)]

    def add_portal(self, room_index, to, side, at, a0, a1, top, bot):
        Country.portal(self.A.rooms[room_index], self.idx(to), side, at, a0, a1, top, bot)

    def cut_classic(self, index, axis, plane, a0, a1, y0, y1, ot_map=None):
        """remove an existing room's classic faces lying in a wall plane over a rectangle (a: the other horizontal
        axis); the parts of them outside the rectangle are drawn again (same texture, or ot_map[texture]) by the
        room's decoration, in the classic room only (the HD wall is cut by build_home.py)"""
        rm = self.A.rooms[index]
        ia, ib = (0, 2) if axis == 'x' else (2, 0)        # index of the plane axis, of the along axis
        off = (rm.x, 0, rm.z)
        keep, cut = [], 0
        dec = self.decorate(index)
        for q in rm.quads:
            P = [(rm.verts[k][0] + rm.x, rm.verts[k][1], rm.verts[k][2] + rm.z) for k in q[:4]]
            on = all(abs(p[ia] - plane) < 2 for p in P)
            if not on:
                keep.append(q); continue
            lo, hi = min(p[ib] for p in P), max(p[ib] for p in P)
            ylo, yhi = min(p[1] for p in P), max(p[1] for p in P)
            if hi <= a0 + 1 or lo >= a1 - 1 or yhi <= y0 + 1 or ylo >= y1 - 1:
                keep.append(q); continue
            cut += 1
            ot = (ot_map or {}).get(q[4] & 0x7FFF, q[4])
            # the visible normal of the original quad: from its winding (TR1: cross(v1 - v0, v2 - v0) points away
            # from the viewer, as orient() assumes)
            Pa = [np.array(p, float) for p in P]
            nrm = -np.cross(Pa[1] - Pa[0], Pa[2] - Pa[0])
            nrm = nrm / (np.linalg.norm(nrm) + 1e-9)
            for (b0, b1, c0, c1) in ((lo, a0, ylo, yhi), (a1, hi, ylo, yhi), (max(lo, a0), min(hi, a1), ylo, y0),
                                     (max(lo, a0), min(hi, a1), y1, yhi)):
                if b1 - b0 < 1 or c1 - c0 < 1:
                    continue
                pt = (lambda b, y: (plane, y, b)) if axis == 'x' else (lambda b, y: (b, y, plane))
                dec.quad((0, 1024, ot, (1, 1, 1)), [pt(b0, c0), pt(b1, c0), pt(b1, c1), pt(b0, c1)], nrm)
                dec.cquads.append(dec.quads.pop())
        rm.quads = keep
        self.say(f'interior: room {index}: {cut} classic quads cut at {axis} = {plane}')
        return cut

    # ------------------------------------------------------------ HD
    def hd(self, layer_of):
        """-> {room index: (VDT vertices, r28 bytes, m, amb bytes)} of the new rooms"""
        out = {}
        for r in self.rooms.values():
            v = hd_arrays(r.all_faces(), r.shade, r.x0 * S, r.z0 * S, layer_of)
            lights = sorted((l for l in r.lights if l[5] > 0), key=lambda l: -l[5])[:6]
            r28 = b''.join(struct.pack('<6fi', float(x), float(y), float(z), *(float(c) for c in rgb * hd), 1)
                           for x, y, z, rad, rgb, hd in lights)
            out[r.index] = (v, r28, len(lights), (r.cube or bytes(24)) * (r.nx * r.nz))
        return out

    def decor_hd(self, index, layer_of):
        r = self.decor.get(index)
        if r is None:
            return np.zeros(0, VDT)
        return hd_arrays(r.quads, r.shade, r.x0 * S, r.z0 * S, layer_of)
