"""Reads binary FBX files: enough of them for meshes, skins, blend shapes, skeletons and animation curves."""
import struct
import zlib

import numpy as np

KIND = {b'f': '<f4', b'd': '<f8', b'l': '<i8', b'i': '<i4', b'b': 'u1'}
TICKS = 46186158000                                        # of a second


class Node:
    __slots__ = ('name', 'p', 'kids')

    def __init__(self, name, p, kids):
        self.name, self.p, self.kids = name, p, kids

    def all(self, name):
        return [k for k in self.kids if k.name == name]

    def one(self, name):
        for k in self.kids:
            if k.name == name:
                return k
        return None

    def get(self, name, other=None):
        k = self.one(name)
        return k.p[0] if k is not None and k.p else other

    def props(self):
        """Properties70 (or 60) as a table."""
        out = {}
        for n, skip in (('Properties70', 4), ('Properties60', 3)):
            q = self.one(n)
            if q:
                for k in q.kids:
                    v = k.p[skip:]
                    out[k.p[0]] = v[0] if len(v) == 1 else v
        return out


def read(path):
    raw = open(path, 'rb').read()
    assert raw[:18] == b'Kaydara FBX Binary', path
    version = struct.unpack_from('<I', raw, 23)[0]
    head = '<QQQB' if version >= 7500 else '<IIIB'
    size = struct.calcsize(head)

    def value(at):
        t = raw[at:at+1]
        at += 1
        if t in KIND:
            n, packed, length = struct.unpack_from('<III', raw, at)
            at += 12
            data = raw[at:at+length]
            return np.frombuffer(zlib.decompress(data) if packed else data, KIND[t], n), at+length
        if t in b'SR':
            n = struct.unpack_from('<I', raw, at)[0]
            s = raw[at+4:at+4+n]
            return (s.decode('utf8', 'replace') if t == b'S' else s), at+4+n
        f = {b'Y': '<h', b'C': '<?', b'I': '<i', b'F': '<f', b'D': '<d', b'L': '<q'}[t]
        return struct.unpack_from(f, raw, at)[0], at+struct.calcsize(f)

    def node(at):
        end, count, _, n = struct.unpack_from(head, raw, at)
        at += size
        if not end:
            return None, at
        name = raw[at:at+n].decode()
        at += n
        p = []
        for _ in range(count):
            v, at = value(at)
            p.append(v)
        kids = []
        while at < end:
            k, at = node(at)
            if k is None:
                break
            kids.append(k)
        return Node(name, p, kids), end
    at, top = 27, []
    while at < len(raw)-160:
        k, at = node(at)
        if k is None:
            break
        top.append(k)
    return Node('', [version], top)


class Scene:
    """Objects by number, and what hangs on what."""

    def __init__(self, path):
        self.root = read(path)
        self.o, self.kids, self.up = {}, {}, {}
        for k in self.root.one('Objects').kids:
            self.o[k.p[0]] = k
        for c in self.root.one('Connections').kids:
            kind, a, b = c.p[0], c.p[1], c.p[2]
            self.kids.setdefault(b, []).append((a, c.p[3] if len(c.p) > 3 else None))
            self.up.setdefault(a, []).append((b, c.p[3] if len(c.p) > 3 else None))

    @staticmethod
    def title(n):
        return n.p[1].split('\0')[0]

    def under(self, i, kind=None):
        return [(a, self.o[a], how) for a, how in self.kids.get(i, []) if a in self.o and (kind is None or self.o[a].name == kind)]

    def models(self):
        return {i: n for i, n in self.o.items() if n.name == 'Model'}

    def parent(self, i):
        for b, how in self.up.get(i, []):
            if how is None and (b == 0 or b in self.o and self.o[b].name == 'Model'):
                return b
        return 0


def euler(x, y, z, order=0):
    """FBX turns in degrees to matrices; order 0 is x first, then y, then z."""
    a = np.radians(np.stack(np.broadcast_arrays(x, y, z), -1).astype(float))
    c, s = np.cos(a), np.sin(a)
    o, i = np.zeros(a.shape[:-1]), np.ones(a.shape[:-1])
    X = np.stack([i, o, o, o, c[..., 0], -s[..., 0], o, s[..., 0], c[..., 0]], -1).reshape(a.shape[:-1]+(3, 3))
    Y = np.stack([c[..., 1], o, s[..., 1], o, i, o, -s[..., 1], o, c[..., 1]], -1).reshape(a.shape[:-1]+(3, 3))
    Z = np.stack([c[..., 2], -s[..., 2], o, s[..., 2], c[..., 2], o, o, o, i], -1).reshape(a.shape[:-1]+(3, 3))
    M = dict(zip('XYZ', (X, Y, Z)))
    q = ['XYZ', 'XZY', 'YZX', 'YXZ', 'ZXY', 'ZYX'][order]
    return M[q[2]]@M[q[1]]@M[q[0]]
