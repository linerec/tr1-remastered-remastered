"""HD and classic meshes of the country's rooms: plain arrays of vertices in level units, turned into .TRG and .PHD records."""
import struct

import numpy as np

import trg

S, Y = 1024, 2560
REC = struct.Struct('<i4f6i')
SUN = np.array([0.533, -0.71, -0.466]); SUN /= np.linalg.norm(SUN)               # as the garden was lit (country.py), y down
SUN_RGB, AMB_RGB = np.array([168., 165, 160]), np.array([104., 107, 112])      # neutral: the hour's own colour comes from the game (noon.py)
LEAF = (.5, 2., 32., 24.)                                                      # a leaf's sway, record type 7


class Room:
    """What one room draws. Points are in level units, y down."""

    def __init__(self, r, layers):
        self.r, self.layers, self.parts, self.classic = r, layers, {}, []

    def add(self, key, v, tri):
        if len(tri):
            self.parts.setdefault(key, []).append((v, np.asarray(tri, np.int64).reshape(-1)))

    def tris(self, p, n, uv, tri, tex, tint=1., sun=1., ao=1., sway=None, amb=AMB_RGB):
        """p (n, 3) level units; n normals (y down); uv 0..1; tint (n, 3) or a factor; sun, ao: 0..1 each vertex."""
        p, n = np.asarray(p, float), np.asarray(n, float)
        m = len(p)
        v = np.zeros(m, trg.VDT)
        q = p-[self.r.x, 0, self.r.z]
        q[(q > 32767) & (q < 32769)] = 32767                                      # a room of 31 blocks ends one unit short
        if m and abs(q).max() > 32767:
            raise ValueError(f'beyond the room: {q.min(0)} {q.max(0)}')
        v['p'][:, :3] = np.rint(q)
        n = n/np.maximum(np.linalg.norm(n, axis=1), 1e-9)[:, None]
        v['n'][:, :3] = np.rint(n*127+127)
        v['n'][:, 3] = np.asarray([self.layers[t] for t in np.broadcast_to(tex, m)]) if np.ndim(tex) else self.layers[tex]
        light = np.clip(n@SUN/.71, 0, 1.25)*sun
        tint = np.broadcast_to(np.asarray(tint, float), (m, 3))
        v['l'][:, :3] = np.clip(tint*SUN_RGB*np.asarray(light)[:, None], 0, 255)
        v['c'][:, :3] = np.clip(tint*amb*np.broadcast_to(np.asarray(ao, float), m)[:, None], 0, 255)
        v['l'][:, 3], v['c'][:, 3] = np.rint(np.clip(uv, 0, 1)*255).T
        if sway is not None:
            v['p'][:, 3] = sway
        self.add((0, 0., 0., 0., 0.) if sway is None else (7, *LEAF), v, tri)

    def water(self, p, uv, tri, tex, params, colour):
        """A moving additive layer (record type 1, the blended range): the game slides its picture along."""
        v = np.zeros(len(p), trg.VDT)
        q = p-[self.r.x, 0, self.r.z]
        assert abs(q).max() <= 32768
        v['p'][:, :3] = np.clip(np.rint(q), -32768, 32767)
        v['n'][:, :3], v['n'][:, 3] = (127, 0, 127), self.layers[tex]
        v['c'][:, :3] = colour
        v['l'][:, 3], v['c'][:, 3] = np.rint(np.clip(uv, 0, 1)*255).T
        self.add((1, *params), v, tri)

    def quads(self, q, tex, tint=1., uv=((0, 0), (1, 0), (1, 1), (0, 1)), sun=1., ao=1., both=False):
        """q (n, 4, 3): flat faces of their own, lit by their own normal."""
        q = np.asarray(q, float).reshape(-1, 4, 3)
        n = np.cross(q[:, 2]-q[:, 0], q[:, 1]-q[:, 0])                                  # the game shows the side its corners turn right on
        flat = np.linalg.norm(n, axis=1) < 1e-6
        n[flat] = np.cross(q[flat, 3]-q[flat, 0], q[flat, 2]-q[flat, 0])
        k = np.arange(len(q)*4).reshape(-1, 4)
        tri = k[:, [0, 1, 2, 0, 2, 3]]
        u = np.broadcast_to(np.asarray(uv, float), (len(q), 4, 2)).reshape(-1, 2)
        t = np.asarray(tint, float)
        t = np.repeat(np.broadcast_to(t, (len(q), 3)), 4, 0) if t.ndim < 3 else t.reshape(-1, 3)
        w = [np.repeat(np.broadcast_to(np.asarray(a, float), len(q)), 4) if np.ndim(a) < 2 else np.asarray(a, float).ravel() for a in (sun, ao)]
        self.tris(q.reshape(-1, 3), np.repeat(n, 4, 0), u, tri, tex, t, *w)
        if both:
            self.tris(q.reshape(-1, 3), -np.repeat(n, 4, 0), u, tri[:, ::-1], tex, t, *w)

    def records(self):
        """[(key, packed vertices, indices)], each picture list welded."""
        out = []
        for key, parts in sorted(self.parts.items()):
            start = np.cumsum([0]+[len(v) for v, _ in parts])
            raw = trg.packed_vertices(np.concatenate([v for v, _ in parts]))
            u, inv = np.unique(raw, return_inverse=True)
            out.append((key, u, inv.ravel()[np.concatenate([i+a for a, (_, i) in zip(start, parts)])]))
        return out


class Heap:
    """The vertices and indices of a whole .TRG, put together again from what stays and what is new."""

    def __init__(self, hd):
        b = hd['blob']
        self.ni, self.nv = struct.unpack_from('<II', b)
        self.ix = np.frombuffer(b, '<u4', self.ni, 8)
        self.raw = np.frombuffer(b, 'V20', self.nv, 8+4*self.ni).copy()
        d = self.raw.view(trg._DISK)
        self.pos = d['p'][:, :3]
        w = d['p'][:, 3].astype(np.int32)
        self.layer = d['n'][:, 3].astype(np.int32)+np.where(w < 0, ((-1-w) >> 12) << 8, 0)
        self.new_i, self.new_v, self.at, self.base = [], [], 0, 0

    def vertices(self, u):
        """Vertex records as the builder holds them, with whole layers."""
        d = self.raw[u].view(trg._DISK)
        v = d.astype(trg.VDT)
        w = v['p'][:, 3]
        wide = w < 0
        v['p'][wide, 3] = ((-1-w[wide].astype(np.int32)) & 4095)*8
        v['n'][:, 3] = self.layer[u]
        return v

    def put(self, packed, idx):
        """-> first index, count"""
        first = self.at
        self.new_i.append((np.asarray(idx, np.int64)+self.base).astype('<u4'))
        self.new_v.append(packed)
        self.at += len(idx)
        self.base += len(packed)
        return first, len(idx)

    def keep(self, tri):
        u, inv = np.unique(tri.ravel(), return_inverse=True)
        return self.put(self.raw[u], inv.ravel())

    def blob(self):
        i, v = np.concatenate(self.new_i), np.concatenate(self.new_v)
        return struct.pack('<II', len(i), len(v))+i.tobytes()+v.tobytes()
