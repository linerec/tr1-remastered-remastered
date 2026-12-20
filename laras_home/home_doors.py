"""Recreate the imported doorway edits from the player's GYM and ASSAULT.

The vertex bank is only a source for home_estate. It may contain unused
intermediate vertices from clipping. Its order follows the operations here.
"""
from functools import lru_cache
import struct

import numpy as np

import build_home as bh
import closet
import country
import frontdoor as fd
import home_rooms
import museum
import town
import trg


class Source:
    def __init__(self, path, level, slot):
        self.t = trg.read_trg(path, False)
        n, m = struct.unpack_from('<II', self.t['blob'])
        self.index = np.frombuffer(self.t['blob'], '<u4', n, 8)
        self.verts = np.frombuffer(self.t['blob'], trg._DISK, m, 8+4*n)
        self.off = self.t['blob_at']+8+4*n
        self.rooms = home_rooms.Level(level).rooms
        self.slot = slot
        if slot:
            for rm in self.rooms:
                rm.x += bh.DX
                rm.z += bh.DZ

    def mesh(self, i, kind=None, opaque=False):
        rows = struct.iter_unpack('<i4f6i', self.t['rooms'][i]['r44'])
        return np.concatenate([self.index[r[5]:r[5]+r[6] if opaque else r[9]+r[10]]
                               for r in rows if kind is None or r[0] == kind]).reshape(-1, 3)

    def layer(self, tex):
        return self.t['ids'].index(tex)+1


class Bank:
    def __init__(self):
        self.data = bytearray(b'DOR1')
        self.verts = []
        self.sources = {}

    def add(self, v, fmt, *args):
        self.data += struct.pack('<'+fmt, *args)
        self.verts.append(v)
        return len(self.verts)-1

    def read(self, src, k):
        key = (src.slot, int(k))
        if key not in self.sources:
            self.sources[key] = self.add(src.verts[k], 'BI', 1+src.slot, src.off+20*int(k))
        return self.sources[key]

    def move(self, k, dx, dy, dz):
        v = self.verts[k].copy()
        v['p'][:3] += np.array([dx, dy, dz], np.int16)
        return self.add(v, 'BI3h', 3, k, dx, dy, dz)

    def polygon(self, src, room, tri, planes):
        poly = [(self.read(src, k), src.verts['p'][k, :3].astype(float)+[room.x, 0, room.z])
                for k in tri]
        for axis, sign, value in planes:
            clipped = []
            for (i, a), (j, b) in zip(poly, poly[1:]+poly[:1]):
                ia = (a[axis]-value)*sign >= 0
                if ia:
                    clipped.append((i, a))
                if ia != ((b[axis]-value)*sign >= 0):
                    t = (value-a[axis])/(b[axis]-a[axis])
                    point = a+(b-a)*t
                    v = bh.lerp_v((self.verts[i], *a), (self.verts[j], *b), t, room)[0]
                    k = self.add(v, 'BIId3h', 4, i, j, t, *v['p'][:3])
                    clipped.append((k, point))
            poly = clipped
            if len(poly) < 3:
                return []
        return [k for k, _ in poly]

    def opening(self, src, ri, axis, plane, sign, a0, a1, y0, y1):
        room = src.rooms[ri]
        ids = src.mesh(ri)
        xyz = src.verts['p'][ids, :3].astype(int)+[room.x, 0, room.z]
        along = 2-axis
        a, y = xyz[:, :, along], xyz[:, :, 1]
        mask = (((xyz[:, :, axis]-plane)*sign >= -24).all(1) &
                (a.max(1) > a0+1) & (a.min(1) < a1-1) & (y.max(1) > y0+1) & (y.min(1) < y1-1))
        inside = [(along, 1, a0), (along, -1, a1)]
        for tri in ids[mask]:
            for bounds in ([(along, -1, a0)], [(along, 1, a1)],
                           inside+[(1, -1, y0)], inside+[(1, 1, y1)]):
                self.polygon(src, room, tri, bounds)

    def gate(self, src):
        dest = src.rooms[bh.EX[77-19]]
        for ri in (bh.EX[77-19], bh.EX[60-19]):
            room = src.rooms[ri]
            for tri in src.mesh(ri, 6):
                z = src.verts['p'][tri, 2].mean()+room.z
                south = z < (country.GATE_Z0+country.GATE_Z1)/2
                h = country.GATE_Z0 if south else country.GATE_Z1
                sign = 1 if south else -1
                dx = country.GATE_X-dest.x+sign*(room.z-h)
                dz = h-dest.z-sign*(room.x-country.GATE_X)
                for k in tri:
                    v = src.verts[k].copy()
                    x, z = v['p'][[0, 2]].astype(int)
                    v['p'][[0, 2]] = dx+sign*z, dz-sign*x
                    nx, nz = v['n'][[0, 2]].astype(int)-127
                    v['n'][[0, 2]] = 127+sign*nz, 127-sign*nx
                    self.add(v, 'BIbhh', 5, self.read(src, k), sign, dx, dz)

    def doorway(self, gym, assault):
        porch = bh.EX[60-19]
        for src, ri, x, sign in ((gym, 11, fd.X_IN, -1), (assault, porch, fd.X_OUT, 1)):
            ids = src.mesh(ri)
            rm = src.rooms[ri]
            xyz = src.verts['p'][ids, :3].astype(int)+[rm.x, 0, rm.z]
            mask = ((xyz[:, :, 0].min(1) < x) & (xyz[:, :, 0].max(1) > x) &
                    (np.abs(xyz[:, :, 1]-fd.Y_FLOOR) < 2).all(1))
            for tri in ids[mask]:
                self.polygon(src, rm, tri, [(0, sign, x)])
        # The jamb and soffit belong to the porch in the new level.
        for ri in (10, 11):
            rm = gym.rooms[ri]
            sel = np.unique(gym.mesh(ri))
            for k in sel[gym.verts['n'][sel, 3] == gym.layer(fd.TID_DOOR_IN)]:
                self.move(self.read(gym, k), rm.x-assault.rooms[porch].x, 0, rm.z-assault.rooms[porch].z)

    def fills(self, src):
        rm = src.rooms[11]
        ids = src.mesh(11, 0)
        world = src.verts['p'][ids, :3].astype(int)+[rm.x, 0, rm.z]
        for axis, plane, a0, _, _, _, sign, _, copies in bh.HALL_FILLS:
            ai = 0 if axis == 'x' else 2
            bi = 2-ai
            for s0, s1, c0, c1, dy, only in copies:
                normal = src.verts['n'][ids[:, 0], ai].astype(int)-127
                m = ((np.abs(world[:, :, ai]-plane) <= 2).all(1) & (normal*sign > 100) &
                     (world[:, :, bi] >= s0-2).all(1) & (world[:, :, bi] <= s1+2).all(1) &
                     (world[:, :, 1].max(1) > c0) & (world[:, :, 1].min(1) < c1))
                if only:
                    m &= np.isin(src.verts['n'][ids[:, 0], 3], [src.layer(t) for t in only])
                for tri in ids[m]:
                    for k in self.polygon(src, rm, tri, [(1, 1, c0), (1, -1, c1)]):
                        self.move(k, a0-s0 if bi == 0 else 0, dy, a0-s0 if bi == 2 else 0)

    def floor(self, src):
        # Select the two free cells and the existing floor within HALL_RELIGHT.
        rm = src.rooms[11]
        ids = src.mesh(11)
        world = src.verts['p'][ids, :3].astype(int)+[rm.x, 0, rm.z]
        layers = [src.layer(t) for t in bh.HALL_FLOOR_HD]
        lay = src.verts['n'][ids[:, 0], 3]
        x, _, z = world.mean(1).T
        flat = (world[:, :, 1] == 2560).all(1)
        rx0, rx1, rz0, rz1 = bh.HALL_RELIGHT
        rows = []
        for cx, cz in bh.HALL_CRATES:
            cell = (cx, cz)
            (a, b), _ = bh.HALL_CARPET.get(cell, (bh.HALL_FLOOR_DONOR, None))
            m = flat & (lay == layers[int(cell in bh.HALL_CARPET)]) & (x//1024 == a) & (z//1024 == b)
            for k in ids[m].ravel():
                rows.append(self.move(self.read(src, k), (cx-a)*1024, 0, (cz-b)*1024))
        split = len(rows)
        m = flat & np.isin(lay, layers) & (x > rx0) & (x < rx1) & (z > rz0) & (z < rz1)
        for k in ids[m].ravel():
            rows.append(self.read(src, k))
        bounds = [rx0-rm.x, rx1-rm.x, rz0-rm.z, rz1-rm.z]
        self.data += struct.pack('<BII4i', 6, len(rows), split, *bounds)
        self.data += np.array(rows, '<u4').tobytes()
        # Harmonic fill with the original floor's lit boundary held fixed.
        v = np.array([self.verts[k] for k in rows], trg._DISK)
        points, inv = np.unique(v['p'][:, [0, 2]], axis=0, return_inverse=True)
        inv = inv.ravel()
        sums, count = np.zeros((len(points), 6)), np.zeros(len(points))
        np.add.at(sums, inv[split:], np.c_[v['l'][:, :3], v['c'][:, :3]][split:])
        np.add.at(count, inv[split:], 1)
        x, z = points.T
        a, b, c, d = bounds
        fixed = ((x <= a) | (x >= b) | (z <= c) | (z >= d)) & (count > 0)
        values = sums/np.maximum(count[:, None], 1)
        values[count == 0] = values[fixed].mean(0)
        triangles = inv.reshape(-1, 3)
        pairs = np.c_[inv, np.roll(triangles, -1, axis=1).ravel()]
        e = np.unique(np.sort(pairs, 1), axis=0)
        i, j = np.r_[e[:, 0], e[:, 1]], np.r_[e[:, 1], e[:, 0]]
        deg = np.bincount(i)[:, None]
        for _ in range(3000):
            acc = np.stack([np.bincount(i, weights=c) for c in values[j].T], 1)
            values[~fixed] = (acc/deg)[~fixed]
        v['l'][:, :3] = np.rint(values[inv, :3])
        v['c'][:, :3] = np.rint(values[inv, 3:])
        self.verts.extend(v)

    def shutters(self, src):
        for ri in bh.EX:
            room = src.rooms[ri]
            for p in room.portals:
                if p['room'] in bh.EX or p['room'] in bh.HOUSE:
                    continue
                points = np.array(p['verts'])
                axis = int(np.argmax(np.abs(p['normal'])))
                along = 2-axis
                a0, a1 = points[:, along].min(), points[:, along].max()
                y0, y1 = points[:, 1].min(), points[:, 1].max()
                at = points[0, axis]
                normal = np.array(p['normal'])*127+127
                rows = []
                if y1-y0 < 1536:
                    ids = np.unique(src.mesh(ri, opaque=True))
                    xyz = src.verts['p'][ids, :3].astype(int)
                    near = ((np.abs(xyz[:, axis]-at) <= 4) & (xyz[:, along] >= a0-700)
                            & (xyz[:, along] <= a1+700) & (xyz[:, 1] >= y0-700) & (xyz[:, 1] <= y1+700))
                    rows = [self.read(src, k) for k in ids[near]]
                    if not rows:
                        raise ValueError('shutter without surrounding wall')
                    leaves = [[(c, y0), (c+1024, y0), (c+1024, y1), (c, y1)] for c in range(a0, a1, 1024)]
                else:
                    leaves = [points[:, [along, 1]]]
                self.data += struct.pack('<BI', 7, len(rows))+np.array(rows, '<u4').tobytes()
                for leaf in leaves:
                    for j, (a, y) in enumerate(leaf):
                        v = np.zeros((), trg._DISK)
                        v['p'][[axis, 1, along]] = at, y, a
                        v['n'][:3] = normal
                        for field, corners in (('l', (1, 2)), ('c', (2, 3))):
                            v[field][:3] = src.verts[field][ids[near], :3].mean(0) if rows else 6
                            v[field][3] = 255 if j in corners else 0
                        self.add(v, 'B3h3BB', 8, *v['p'][:3], *normal, j)


@lru_cache(maxsize=1)
def _compile(game, stock):
    gym = Source(stock/'GYM.TRG', stock/'GYM.PHD', 0)
    assault = Source(game/'2/DATA/ASSAULT.TRG', game/'2/DATA/ASSAULT.TR2', 1)
    b = Bank()
    b.opening(gym, museum.LIB, 2, 47*1024, -1, 43*1024, 44*1024, museum.TOP_DOOR, museum.F)
    b.opening(gym, museum.LIB, 0, closet.X, 1, closet.Z0, closet.Z1, closet.TOP_DOOR, closet.F)
    b.opening(assault, bh.EX[24-19], 0, town.WALL_X+1184, -1, town.GATE_Z0*1024, town.GATE_Z1*1024,
              town.GATE_TOP, town.GY)
    b.doorway(gym, assault)
    b.fills(gym)
    b.floor(gym)
    b.gate(assault)
    b.shutters(assault)
    return bytes(b.data), np.array(b.verts, trg._DISK).view('V20')


def generate(game, stock):
    return _compile(game, stock)[1].copy()


def recipe(game, stock):
    return _compile(game, stock)[0]
