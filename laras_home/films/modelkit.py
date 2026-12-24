"""Models of our own that move (.fmd): bones, rigid parts, shapes. src/film_model.h is the reader.

    python -B laras_home/films/modelkit.py NAME OUT_DIR

A module of films/models has `def build(M)`. Metres; the model stands on 0 0 0 and looks along +z; x is to its left hand's side
seen from behind to the right (x right, y up, z ahead: as the sets have it, yaw 0). Quaternions are x y z w.
"""
import struct
import sys
from pathlib import Path

import numpy as np

from setkit import load, normals, press, smooth

VERT = np.dtype([('p', '<f4', 3), ('n', 'i1', 4), ('t', 'i1', 4), ('uv', '<f4', 2), ('b', 'u1', 4), ('w', 'u1', 4), ('ao', 'u1'), ('pad', 'u1', 3)])
PART = np.dtype([('first', '<u4'), ('count', '<u4'), ('mat', '<i4'), ('flags', '<u4')])
MATL = np.dtype([('colour', '<f4', 4), ('rough', '<f4'), ('metal', '<f4'), ('emit', '<f4'), ('relief', '<f4'), ('pic', '<i4'), ('flags', '<u4'), ('pad', '<u4', 2)])
BONE = np.dtype([('parent', '<i4'), ('rest', '<f4', 7), ('name', 'S32')])
SPOT = np.dtype([('name', 'S24'), ('bone', '<i4'), ('p', '<f4', 3)])
CLIP = np.dtype([('name', 'S32'), ('fps', '<f4'), ('frames', '<u4'), ('kind', '<u4'), ('loop', '<u4'), ('at', '<u8'), ('lo', '<f4', 3), ('span', '<f4')])
assert (VERT.itemsize, PART.itemsize, MATL.itemsize, BONE.itemsize, SPOT.itemsize, CLIP.itemsize) == (40, 16, 48, 64, 40, 72)
BOTH_SIDES, CUT, VEIL, GLOW, WET, SOFT = 1, 2, 4, 8, 16, 32     # flags of a material: seen from both sides; cut out by the picture's alpha; light goes through;
                                                              # shines by itself (emit); a wet skin over it; see-through (alpha, drawn last)


def qmul(a, b):
    a, b = np.asarray(a, float), np.asarray(b, float)
    x, y, z, w = [a[..., i] for i in range(4)]
    X, Y, Z, W = [b[..., i] for i in range(4)]
    return np.stack([w*X+x*W+y*Z-z*Y, w*Y-x*Z+y*W+z*X, w*Z+x*Y-y*X+z*W, w*W-x*X-y*Y-z*Z], -1)


def qaxis(axis, angle):
    axis, angle = np.asarray(axis, float), np.asarray(angle, float)
    axis = axis/np.linalg.norm(axis, axis=-1, keepdims=True)
    return np.concatenate([axis*np.sin(angle/2)[..., None], np.cos(angle/2)[..., None]], -1)


def qturn(q, v):
    q, v = np.asarray(q, float), np.asarray(v, float)
    t = 2*np.cross(q[..., :3], v)
    return v+q[..., 3:]*t+np.cross(q[..., :3], t)


def qmat(m):
    """Rotation matrices (... x 3 x 3, columns the axes) -> quaternions."""
    m = np.asarray(m, float)
    t = np.stack([1+m[..., 0, 0]-m[..., 1, 1]-m[..., 2, 2], 1-m[..., 0, 0]+m[..., 1, 1]-m[..., 2, 2], 1-m[..., 0, 0]-m[..., 1, 1]+m[..., 2, 2], 1+m[..., 0, 0]+m[..., 1, 1]+m[..., 2, 2]], -1)
    k = t.argmax(-1)
    a = np.stack([np.stack([t[..., 0], m[..., 1, 0]+m[..., 0, 1], m[..., 0, 2]+m[..., 2, 0], m[..., 2, 1]-m[..., 1, 2]], -1),
                  np.stack([m[..., 1, 0]+m[..., 0, 1], t[..., 1], m[..., 2, 1]+m[..., 1, 2], m[..., 0, 2]-m[..., 2, 0]], -1),
                  np.stack([m[..., 0, 2]+m[..., 2, 0], m[..., 2, 1]+m[..., 1, 2], t[..., 2], m[..., 1, 0]-m[..., 0, 1]], -1),
                  np.stack([m[..., 2, 1]-m[..., 1, 2], m[..., 0, 2]-m[..., 2, 0], m[..., 1, 0]-m[..., 0, 1], t[..., 3]], -1)], -2)
    q = np.take_along_axis(a, k[..., None, None], -2)[..., 0, :]
    return q/np.linalg.norm(q, axis=-1, keepdims=True)


class Model:
    def __init__(self, name, side=1024):
        self.name, self.side = name, side
        self.mats, self.names, self.pictures = [], [], []
        self.parents, self.rest, self.bone_names = [-1], [np.array([0, 0, 0, 0, 0, 0, 1.])], ['root']
        self.v, self.f, self.parts, self.clips, self.rows, self.shape_rows, self.spots = [], [], [], [], [], [], []
        self.n = 0

    def bones(self, names, parents, rest):
        """rest: n x 7, place and quaternion of each bone in its parent's axes. Bone 0 is the root."""
        self.bone_names, self.parents, self.rest = list(names), list(parents), [np.asarray(r, float) for r in rest]

    def bone(self, name, parent='root', at=(0, 0, 0), turn=(0, 0, 0, 1)):
        """One more, for rigid parts: a hinge at `at` in its parent's axes."""
        self.bone_names.append(name)
        self.parents.append(self.bone_names.index(parent))
        self.rest.append(np.array([*at, *turn], float))
        return name

    def material(self, name, colour=(.6, .6, .6), high=None, normal=None, rough=.6, ao=None, metal=0., relief=.004, emit=0., alpha=None, flags=0, metres=1.):
        """colour etc.: pictures laid by uv (0 0 the picture's upper left corner), or one colour. relief: metres from black to white of `high` over a picture of `metres`."""
        r = np.zeros((), MATL)
        r['colour'], r['rough'], r['metal'], r['emit'], r['relief'], r['pic'], r['flags'] = (1, 1, 1, 1), 1, metal, emit, relief, -1, flags
        if np.ndim(colour) == 1:
            r['colour'][:len(colour)] = colour
            r['rough'] = rough
        else:
            n = self.side
            from PIL import Image

            def fit(a, mode):
                a = np.asarray(a)
                a = (np.clip(a, 0, 1)*255+.5).astype(np.uint8) if a.dtype != np.uint8 else a
                return np.asarray(a if a.shape[:2] == (n, n) else Image.fromarray(a, mode).resize((n, n), 3), np.float32)/255
            h = fit(high, 'L') if high is not None else np.full((n, n), .5, np.float32)
            q = fit(normal, 'RGB')[..., :2] if normal is not None else normals(h, relief*n/(2*metres)) if high is not None else np.full((n, n, 2), .5, np.float32)
            self.pictures.append((np.dstack([fit(colour, 'RGB'), fit(alpha, 'L') if alpha is not None else np.ones((n, n), np.float32)]),
                                  np.dstack([q, fit(rough, 'L') if np.ndim(rough) else np.full((n, n), rough, np.float32),
                                             fit(ao, 'L') if ao is not None else .6+.4*smooth(h, 0, .5) if high is not None else np.ones((n, n), np.float32)])))
            r['pic'] = len(self.pictures)-1
        self.names.append(name)
        self.mats.append(r)
        return name

    def mesh(self, V, F, material, uv=None, bone='root', bones=None, N=None, smooth_=60., ao=None, flags=0):
        """V n x 3 in the rest pose, F m x 3 counter-clockwise from outside. bones: (index n x 4, weight n x 4), else all hangs on `bone`.
        -> the numbers of the first corner and the one behind the last (for M.shapes, in the order of V)."""
        V, F = np.asarray(V, float), np.asarray(F, np.int64)
        uv = np.zeros((len(V), 2)) if uv is None else np.asarray(uv, float)
        a, b, c = V[F[:, 0]], V[F[:, 1]], V[F[:, 2]]
        fn = -np.cross(b-a, c-a)
        if N is None:
            _, same = np.unique(np.round(V*5000).astype(np.int64), axis=0, return_inverse=True)
            same = same.ravel()
            s = np.zeros((same.max()+1, 3))
            for k in range(3):
                np.add.at(s, same[F[:, k]], fn)
            N = s[same]
        N = N/np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-12)
        # The picture's right on the skin, for its relief.
        d1, d2, u1, u2 = b-a, c-a, uv[F[:, 1]]-uv[F[:, 0]], uv[F[:, 2]]-uv[F[:, 0]]
        det = u1[:, 0]*u2[:, 1]-u2[:, 0]*u1[:, 1]
        t = (d1*u2[:, 1:]-d2*u1[:, 1:])*np.sign(det)[:, None]
        T = np.zeros_like(V)
        for k in range(3):
            np.add.at(T, F[:, k], t)
        T = T-N*(T*N).sum(1, keepdims=True)
        T = np.where(np.linalg.norm(T, axis=1, keepdims=True) > 1e-9, T, np.cross(N, [.3, .9, .2]))
        T /= np.maximum(np.linalg.norm(T, axis=1, keepdims=True), 1e-12)
        hand = np.zeros(len(V))
        bt = (d2*u1[:, :1]-d1*u2[:, :1])*np.sign(det)[:, None]
        B = np.zeros_like(V)
        for k in range(3):
            np.add.at(B, F[:, k], bt)
        hand = np.where((np.cross(N, T)*B).sum(1) < 0, -127, 127)
        v = np.zeros(len(V), VERT)
        v['p'], v['uv'] = V, uv
        v['n'][:, :3], v['t'][:, :3], v['t'][:, 3] = np.rint(N*127), np.rint(T*127), hand
        if bones is None:
            v['b'][:, 0], v['w'][:, 0] = self.bone_names.index(bone), 255
        else:
            i, w = np.asarray(bones[0]), np.asarray(bones[1], float)
            i, w = np.pad(i, ((0, 0), (0, 4-i.shape[1]))), np.pad(w, ((0, 0), (0, 4-w.shape[1])))
            w = w/np.maximum(w.sum(1, keepdims=True), 1e-9)
            q = np.floor(w*255+.5).astype(int)
            q[:, 0] += 255-q.sum(1)
            v['b'], v['w'] = i, np.clip(q, 0, 255)
        v['ao'] = 255 if ao is None else np.rint(np.clip(ao, 0, 1)*255)
        p = np.zeros((), PART)
        p['first'], p['count'], p['mat'], p['flags'] = 3*sum(len(f) for f in self.f), 3*len(F), self.names.index(material), flags
        self.parts.append(p)
        self.v.append(v)
        self.f.append(F+self.n)
        first = self.n
        self.n += len(V)
        return first, self.n

    def clip(self, name, rows, fps=30., loop=False, travel=0.):
        """rows: frames x bones x 7 (place, quaternion), each bone in its parent's axes. travel: metres one round takes it along: then it
        goes by the way the actor's path has made, not by the clock."""
        rows = np.asarray(rows, np.float32)
        if rows.shape[1:] != (len(self.parents), 7):
            raise ValueError(f'{name}: {rows.shape}, there are {len(self.parents)} bones')
        c = np.zeros((), CLIP)
        c['name'], c['fps'], c['frames'], c['kind'], c['loop'], c['at'] = name.encode(), fps, len(rows), 0, loop, sum(r.size//7 for r in self.rows)
        c['span'] = travel
        self.clips.append(c)
        self.rows.append(rows.reshape(-1, 7))

    def turns(self, name, keys, fps=30., loop=False, seconds=None):
        """A clip for rigid parts from a few keys: {bone: [(second, degrees, axis) ...]} (smooth from one to the next); the rest keep still."""
        end = seconds or max(k[-1][0] for k in keys.values())
        t = np.arange(int(end*fps)+1)/fps
        rows = np.tile(np.array(self.rest, float), (len(t), 1, 1))
        for bone, k in keys.items():
            i = self.bone_names.index(bone)
            at, deg = np.array([q[0] for q in k], float), np.array([q[1] for q in k], float)
            j = np.clip(np.searchsorted(at, t, 'right')-1, 0, len(at)-2)
            u = np.clip((t-at[j])/np.maximum(at[j+1]-at[j], 1e-6), 0, 1)
            a = deg[j]+(deg[j+1]-deg[j])*u*u*(3-2*u)
            rows[:, i, 3:] = qmul(self.rest[i][3:], qaxis(k[0][2], np.radians(a)))
        self.clip(name, rows, fps, loop)

    def shapes(self, name, V, fps=15., loop=False, faces=None):
        """V: frames x corners x 3, all corners of the model in the order they were given (or of its last mesh, the others rest)."""
        V = np.asarray(V, float)
        all_ = np.concatenate([v['p'] for v in self.v])
        if V.shape[1] != self.n:
            full = np.broadcast_to(all_, (len(V), self.n, 3)).copy()
            full[:, self.n-V.shape[1]:] = V
            V = full
        F = np.concatenate(self.f)
        lo = V.reshape(-1, 3).min(0)
        span = float((V.reshape(-1, 3).max(0)-lo).max()) or 1.
        out = np.zeros((len(V), self.n, 4), '<i2')
        _, same = np.unique(np.round(all_*5000).astype(np.int64), axis=0, return_inverse=True)
        same = same.ravel()
        for k, p in enumerate(V):
            fn = -np.cross(p[F[:, 1]]-p[F[:, 0]], p[F[:, 2]]-p[F[:, 0]])
            s = np.zeros((same.max()+1, 3))
            for i in range(3):
                np.add.at(s, same[F[:, i]], fn)
            n = s[same]
            n /= np.maximum(abs(n).sum(1, keepdims=True), 1e-12)                       # the eight-sided way of packing a direction
            u, w = n[:, 0], n[:, 1]
            u, w = np.where(n[:, 2] < 0, (1-abs(w))*np.where(u < 0, -1, 1), u), np.where(n[:, 2] < 0, (1-abs(u))*np.where(w < 0, -1, 1), w)
            out[k, :, :3] = np.rint((p-lo)/span*65535-32768)
            out[k, :, 3] = (np.rint(u*127).astype(np.int64) & 255 | (np.rint(w*127).astype(np.int64) & 255) << 8).astype(np.uint16).astype('<i2')
        c = np.zeros((), CLIP)
        c['name'], c['fps'], c['frames'], c['kind'], c['loop'], c['at'], c['lo'], c['span'] = name.encode(), fps, len(V), 1, loop, sum(len(r) for r in self.shape_rows), lo, span
        self.clips.append(c)
        self.shape_rows.append(out.reshape(-1, 4))

    def spot(self, name, bone='root', at=(0, 0, 0)):
        s = np.zeros((), SPOT)
        s['name'], s['bone'], s['p'] = name.encode(), self.bone_names.index(bone), at
        self.spots.append(s)

    def write(self, folder):
        folder = Path(folder)
        folder.mkdir(parents=True, exist_ok=True)
        b = np.zeros(len(self.parents), BONE)
        b['parent'], b['rest'], b['name'] = self.parents, np.array(self.rest), [n.encode() for n in self.bone_names]
        pics = b''
        if self.pictures:
            n = self.side
            mips = n.bit_length()
            pics = struct.pack('<4I', n, len(self.pictures), mips, 0)
            for i in range(2):
                q = [press(p[i], not i) for p in self.pictures]
                pics += b''.join(x[m] for m in range(mips) for x in q)
        sections = [(b'VERT', np.concatenate(self.v)), (b'INDX', np.concatenate(self.f).astype('<u4').ravel()), (b'PART', np.array(self.parts, PART)), (b'MATL', np.array(self.mats, MATL)), (b'BONE', b),
                    (b'SPOT', np.array(self.spots, SPOT) if self.spots else np.zeros(0, SPOT)), (b'CLIP', np.array(self.clips, CLIP) if self.clips else np.zeros(0, CLIP)),
                    (b'ROWS', np.concatenate(self.rows) if self.rows else np.zeros((0, 7), '<f4')), (b'SHPS', np.concatenate(self.shape_rows) if self.shape_rows else np.zeros((0, 4), '<i2')),
                    (b'PICS', np.frombuffer(pics, 'u1'))]
        pos = 16+24*len(sections)
        toc, body = b'', []
        for tag, a in sections:
            raw = a.tobytes()
            pos = (pos+15) & ~15
            toc += struct.pack('<4sIQQ', tag, a.dtype.itemsize*(int(np.prod(a.shape[1:])) if a.ndim > 1 else 1), pos, len(raw))
            body.append((pos, raw))
            pos += len(raw)
        with open(folder/(self.name+'.fmd'), 'wb') as f:
            f.write(struct.pack('<8s2I', b'TRFILM01', len(sections), 0)+toc)
            for p, raw in body:
                f.write(b'\0'*(p-f.tell()))
                f.write(raw)
        print(self.name, dict(corners=self.n, triangles=sum(len(f) for f in self.f), bones=len(self.parents), clips=[c['name'].item().decode() for c in self.clips], mb=round(pos/1e6, 1)))


if __name__ == '__main__':
    mod = load(sys.argv[1], 'models')
    m = Model(sys.argv[1], getattr(mod, 'SIDE', 1024))
    mod.build(m)
    m.write(sys.argv[2])
