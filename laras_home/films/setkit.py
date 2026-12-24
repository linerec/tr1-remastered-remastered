"""The sets of the films: a small city file each (laras_home/city/pack.py, src/city_data.h), so that Kingsmere's own renderer draws them.

    python -B laras_home/films/setkit.py NAME OUT_DIR

A module of films/sets has `def build(S)`. Everything it says is in metres of the set: x right (east), y up, z away (north);
yaw in degrees, 0 along +z, 90 along +x. The set's middle is 0 0 0, which lies in the middle of the 512 x 512 blocks of the file.
Written are city.trc, city.tex and marks.json; `film.grd` is the ground the actors stand on.
"""
import hashlib
import importlib.util
import json
import math
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

import numpy as np
from PIL import Image

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent/'city'))
import materials
from mesh import MAT, MATS, VERTEX, Mesh

M = 434.                                        # units a metre
BLOCK = 1024.
SIZE, CHUNK, MIDDLE = 512, 32, 26000.
HALF = SIZE*BLOCK/2
TEXCONV = Path.home()/'tools/texconv/texconv.exe'
CACHE = Path('build/films/cache')
PHOTOS = Path('build/photos')
# Flags of materials (city_shaders.h, FILM): GROUND blends this picture and the next two of the array by the corner's uv; DEEP gives it
# relief near the lens; VEIL is snow, sand or cloth that light goes a little way into; ALWAYS lets nothing lie on it.
GROUND, DEEP, VEIL, SHINES, BEDS = 65536, 131072, 262144, 524288, 1048576      # BEDS: rock in layers; on a wall its second look is mirrored, never turned
MESH = np.dtype([('c', '<f4', 3), ('r', '<f4'), ('scale', '<f4'), ('base', '<u4'), ('first', '<u4', 3), ('count', '<u4', 3), ('near', '<f4', 3), ('flags', '<u4')])
THING = np.dtype([('p', '<f4', 3), ('yaw', '<u2'), ('scale', '<u2'), ('mesh', '<u2'), ('flags', '<u2'), ('tint', '<u4'), ('seed', '<u4'), ('far', '<f4')])
FACADE = np.dtype([('o', '<f4', 3), ('along', '<f4', 2), ('cell', '<f4', 2), ('cols', '<u2'), ('rows', '<u2'), ('grid', '<u4'), ('mats', 'u1', 4),
                   ('wall', '<u4'), ('trim', '<u4'), ('paint', '<u4'), ('frame', '<u4'), ('seed', '<u4'), ('chunk', '<u4')])
CHNK = np.dtype([('c', '<f4', 3), ('r', '<f4'), ('mesh', '<u4'), ('things', '<u4', 2), ('cells', '<u4', 2), ('low', '<f4'), ('high', '<f4'), ('pad', '<u4')])


def rgb(c):
    """'#rrggbb' or (r, g, b) 0..1 as the renderer packs it: red lowest."""
    if isinstance(c, str):
        v = [int(c.lstrip('#')[i:i+2], 16) for i in (0, 2, 4)]
    elif isinstance(c, (int, np.integer)):
        return int(c)
    else:
        v = [int(round(255*min(max(x, 0), 1))) for x in c]
    return v[0] | v[1] << 8 | v[2] << 16 | 0xFF000000


# ------------------------------------------------------------------------------------------------ arithmetic for pictures and heights
def tiling(n, seed, slope=2., low=1, high=None, stretch=(1, 1)):
    """Noise that tiles, n x n, mean 0, deviation 1. slope: the greater the softer."""
    f = np.fft.fftfreq(n)*n
    r = np.hypot(f[:, None]*stretch[0], f[None]*stretch[1])
    a = np.where((r >= low) & (r <= (high or n)), 1/np.maximum(r, 1)**(slope/2+.5), 0)
    q = np.real(np.fft.ifft2(np.fft.fft2(np.random.default_rng(seed).normal(size=(n, n)))*a))
    return ((q-q.mean())/q.std()).astype(np.float32)


def _hash(i, j, seed):
    h = (i.astype(np.uint32)*np.uint32(374761393)) ^ (j.astype(np.uint32)*np.uint32(668265263)) ^ np.uint32(seed*974711 & 0xFFFFFFFF)
    h = (h ^ (h >> np.uint32(13)))*np.uint32(1274126177)
    return ((h ^ (h >> np.uint32(16))) & np.uint32(0xFFFFFF)).astype(np.float32)/16777216.


def value(x, z, seed=0):
    """Value noise 0..1 of any arrays of places."""
    with np.errstate(over='ignore'):
        i, j = np.floor(x).astype(np.int64), np.floor(z).astype(np.int64)
        u, v = (x-i).astype(np.float32), (z-j).astype(np.float32)
        u, v = u*u*u*(u*(u*6-15)+10), v*v*v*(v*(v*6-15)+10)
        i, j = i.astype(np.int32), j.astype(np.int32)
        a, b, c, d = _hash(i, j, seed), _hash(i+1, j, seed), _hash(i, j+1, seed), _hash(i+1, j+1, seed)
    return (a+(b-a)*u)*(1-v)+(c+(d-c)*u)*v


def fbm(x, z, octaves=5, seed=0, gain=.5, ridged=False):
    """Mountains: -1..1 or, ridged, 0..1 with sharp crests."""
    out, amp, all_ = np.zeros(np.broadcast(x, z).shape, np.float32), 1., 0.
    for k in range(octaves):
        c, s = math.cos(k*1.1+.4), math.sin(k*1.1+.4)
        q = value((x*c-z*s)*2**k, (x*s+z*c)*2**k, seed+k*17)
        out += amp*((1-abs(2*q-1))**2 if ridged else 2*q-1)
        all_ += amp
        amp *= gain
    return out/all_


def smooth(x, a, b):
    t = np.clip((x-a)/(b-a), 0, 1)
    return t*t*(3-2*t)


def cells(x, z, seed=0):
    """Voronoi: distance to the nearest border between two plates (0 on it), the plate's number, 0..1 a colour of its own."""
    i, j = np.floor(x).astype(np.int32), np.floor(z).astype(np.int32)
    best, second = np.full(x.shape, 9., np.float32), np.full(x.shape, 9., np.float32)
    own, bx, bz = np.zeros(x.shape, np.float32), np.zeros(x.shape, np.float32), np.zeros(x.shape, np.float32)
    pts = []
    with np.errstate(over='ignore'):
        for a in range(-2, 3):
            for b in range(-2, 3):
                px, pz = i+a+_hash(i+a, j+b, seed), j+b+_hash(i+a, j+b, seed+5)
                d = np.hypot(px-x, pz-z).astype(np.float32)
                near = d < best
                own = np.where(near, _hash(i+a, j+b, seed+9), own)
                bx, bz = np.where(near, px, bx), np.where(near, pz, bz)
                best = np.minimum(best, d)
                pts.append((px, pz))
    edge = np.full(x.shape, 9., np.float32)
    for px, pz in pts:
        dx, dz = px-bx, pz-bz
        l = np.hypot(dx, dz)
        k = ((bx+px)/2-x)*dx+((bz+pz)/2-z)*dz
        edge = np.where(l > 1e-4, np.minimum(edge, k/np.maximum(l, 1e-4)), edge)
    return edge, own, best


def normals(high, strength):
    """A height picture that tiles -> the renderer's normal picture (x right, y down the picture is its negative v)."""
    gx = (np.roll(high, -1, 1)-np.roll(high, 1, 1))*strength
    gy = (np.roll(high, -1, 0)-np.roll(high, 1, 0))*strength
    l = np.sqrt(gx*gx+gy*gy+1)
    return np.dstack([-gx/l*.5+.5, -gy/l*.5+.5])


def photo(name):
    """One of the CC0 photographs that Kingsmere is made of (ambientCG): colour, height, roughness, 0..1."""
    get = lambda kind, mode: np.asarray(Image.open(PHOTOS/name/(kind+'.jpg')).convert(mode), np.float32)/255
    return get('Color', 'RGB'), get('Displacement', 'L') if (PHOTOS/name/'Displacement.jpg').exists() else None, get('Roughness', 'L')


def press(a, srgb):
    """BC7 blocks of every mip, kept between builds."""
    a = np.ascontiguousarray((np.clip(a, 0, 1)*255+.5).astype(np.uint8) if a.dtype != np.uint8 else a)
    key = CACHE/(hashlib.sha1(a.tobytes()+repr((a.shape, srgb)).encode()).hexdigest()+'.bc7')
    n = a.shape[0]
    if not key.exists():
        key.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory() as tmp:
            Image.fromarray(a, 'RGBA').save(Path(tmp)/'p.png', compress_level=1)
            subprocess.run([str(TEXCONV), '-nologo', '-y', '-f', 'BC7_UNORM'+('_SRGB' if srgb else ''), '-m', '0', '-dx10', '-sepalpha', *(['-srgb'] if srgb else []), '-o', tmp, str(Path(tmp)/'p.png')],
                           check=True, stdout=subprocess.PIPE)
            raw = next(p for p in Path(tmp).iterdir() if p.suffix.lower() == '.dds').read_bytes()
        if raw[84:88] != b'DX10':
            raise ValueError('unexpected DDS')
        key.with_suffix('.tmp').write_bytes(raw[148:])
        key.with_suffix('.tmp').replace(key)
    raw, out, at = key.read_bytes(), [], 0
    while True:
        k = max(1, (n+3)//4)**2*16
        out.append(raw[at:at+k])
        at += k
        if n == 1:
            return out
        n //= 2


# ------------------------------------------------------------------------------------------------ the set
class Set:
    def __init__(self, name, side=2048):
        self.name, self.side = name, side
        self.mats, self.rows, self.pictures = list(MATS), [], []
        self.table = {n: list(materials.TABLE[n]) for n in MATS}
        self.kinds, self.number, self.things = [], {}, []
        self.lamps, self.marks, self.grounds = [], {}, []
        self.air = dict(hour=12.)
        self.fine = None
        self.dark, self.many, self.shining = [], [], []

    # ---- materials
    def _picture(self, colour, high=None, normal=None, rough=.8, ao=None, relief=.01, metres=2., deep=False):
        n = self.side
        def fit(a, mode):
            a = np.asarray(a)
            if a.dtype != np.uint8:
                a = (np.clip(a, 0, 1)*255+.5).astype(np.uint8)
            return a.astype(np.float32)/255 if a.shape[:2] == (n, n) else np.asarray(Image.fromarray(a, mode).resize((n, n), 3), np.float32)/255
        c = fit(colour, 'RGB')
        h = fit((high-np.min(high))/max(np.ptp(high), 1e-6), 'L') if high is not None else np.full((n, n), .5, np.float32)
        q = fit(normal, 'RGB')[..., :2] if normal is not None else normals(h, relief*n/(2*metres)) if high is not None else np.full((n, n, 2), .5, np.float32)
        r = fit(rough, 'L') if np.ndim(rough) else np.full((n, n), rough, np.float32)
        o = fit(ao, 'L') if ao is not None else .62+.38*smooth(h, .0, .55) if high is not None else np.ones((n, n), np.float32)
        self.pictures.append((np.dstack([c, h if deep else np.ones((n, n), np.float32)]), np.dstack([q, r, o])))
        return len(self.pictures)-1

    def material(self, name, colour=None, high=None, normal=None, rough=.8, ao=None, metres=2., tint=(1, 1, 1), metal=0., relief=.01, flags=0, deep=False, like=None, emit=0., lamp=None):
        """emit: the picture shines by itself, so many times its colours (0 to 15), and as strongly as the lamp of this name burns (S.lamp(..., name=)).
        colour, high, normal, rough, ao: pictures (n x n [x 3], uint8 or 0..1) that tile over `metres`; colour may be one colour (r, g, b).
        relief: how many metres lie between black and white of `high`; deep: near the lens it is seen to stand out, not only shaded."""
        if name in self.table and name not in MATS:
            raise ValueError('twice: '+name)
        if name not in MATS:
            self.mats.append(name)
            if len(self.mats) > 250:
                raise ValueError('too many materials')
        if like is not None:                                                 # the picture of another material (of a ground: its number 0 1 2) in another size
            other, k = like if isinstance(like, tuple) else (like, 0)
            self.table[name] = [self.table[other][0]+k, metres*M, 1., metal, tuple(tint), flags | (DEEP if deep else 0)]
        elif colour is None or np.ndim(colour) == 1:
            self.table[name] = [None, metres*M, rough, metal, tuple(np.asarray(colour if colour is not None else tint, float)), flags]
        else:
            k = self._picture(colour, high, normal, rough, ao, relief, metres, deep)
            self.table[name] = [k, metres*M, 1., metal, tuple(tint), flags | (DEEP if deep else 0)]
        self.table[name].append(relief*M)
        if emit:
            if self.table[name][0] is None:
                raise ValueError('what shines needs a picture: '+name)
            self.table[name][5] |= SHINES
            self.shining.append((name, emit, lamp))
        return name

    def ground_material(self, name, a, b=None, c=None, metres=2., deep=False, flags=0):
        """Up to three grounds in one, mixed by the corners (S.terrain's `mix`): each a dict of colour, high, rough ... as in material()."""
        first = None
        for q in (a, b or a, c or b or a):
            q = dict(q)
            k = self._picture(q.pop('colour'), deep=True, metres=metres, **q)
            first = k if first is None else first
        self.mats.append(name)
        self.table[name] = [first, metres*M, 1., 0., (1., 1., 1.), GROUND | (DEEP if deep else 0) | flags, a.get('relief', .01)*M]
        return name

    def _mat(self, m):
        if isinstance(m, (int, np.integer)):
            return int(m)
        if m not in self.mats:
            raise KeyError(f'{m}: no such material (S.material first)')
        return self.mats.index(m)

    # ---- kinds of things
    def mesh(self, name, V, F, material='concrete', uv=None, smooth_=40., ao=None, mix=None, far=2400., near=None, coarse=None, shade=True, N=None, tint=None):
        """V n x 3 metres, F m x 3 (counter-clockwise seen from outside, x right y up z away). material: one name, or one for every face.
        uv: n x 2 (rarely needed: pictures are laid by the place itself). mix: n x 2, how much of the second and third ground.
        smooth_: edges flatter than this angle are rounded. near: metres to where `coarse` (V, F) takes over; tint: n x 3 colours 0..1."""
        if name in self.number:
            raise ValueError('twice: '+name)
        self.number[name] = len(self.kinds)
        lods = [self._corners(V, F, material, uv, smooth_, ao, mix, N, tint)]
        if coarse is not None:
            lods.append(self._corners(coarse[0], coarse[1], material, None, smooth_, None, coarse[2] if len(coarse) > 2 else None, None, None))
        self.kinds.append(dict(name=name, lods=lods, far=far, near=near or 1e5, flags=0 if shade else 0))
        return name

    def _corners(self, V, F, material, uv, angle, ao, mix, N, tint):
        V, F = np.asarray(V, np.float64), np.asarray(F, np.int64)
        # Metres of the set to the model's axes: a thing's front looks south there (z turned over), which keeps the winding outward.
        a, b, c = V[F[:, 0]], V[F[:, 1]], V[F[:, 2]]
        fn = np.cross(b-a, c-a)
        area = np.linalg.norm(fn, axis=1)
        keep = area > 1e-12
        F, fn, area = F[keep], fn[keep], area[keep]
        mats = np.full(len(F), self._mat(material)) if not isinstance(material, (list, np.ndarray)) else np.array([self._mat(m) for m in material])[keep]
        # (x right, y up, z away) is left-handed: a face that turns left as seen from outside has its normal inwards by the right-hand rule
        unit = -fn/area[:, None]
        if N is not None:
            cn = np.asarray(N, float)[F]
        elif angle <= 0:
            cn = np.repeat(unit[:, None], 3, 1)
        else:
            key = np.round(V*2000).astype(np.int64)
            _, same = np.unique(key, axis=0, return_inverse=True)
            same = same.ravel()
            sums = np.zeros((same.max()+1, 3))
            for k in range(3):
                np.add.at(sums, same[F[:, k]], unit*area[:, None])
            sums /= np.maximum(np.linalg.norm(sums, axis=1, keepdims=True), 1e-12)
            cn = sums[same[F]]
            if angle < 180:
                sharp = (cn*unit[:, None]).sum(-1) < math.cos(math.radians(angle))
                cn = np.where(sharp[..., None], unit[:, None], cn)
        n = len(F)
        v = np.zeros(n*3, VERTEX)
        p = V[F].reshape(-1, 3)
        q = cn.reshape(-1, 3)
        v['m'] = np.repeat(mats, 3)
        q = q/np.maximum(np.linalg.norm(q, axis=1, keepdims=True), 1e-9)
        v['n'] = np.rint(np.stack([q[:, 0], q[:, 1], -q[:, 2]], 1)*127)
        v['ao'] = 255 if ao is None else np.rint(np.clip(np.asarray(ao, float)[F].ravel(), 0, 1)*255)
        t = np.zeros((n*3, 2)) if uv is None else np.asarray(uv, float)[F].reshape(-1, 2)
        if mix is not None:
            t = np.clip(np.asarray(mix, float)[F].reshape(-1, 2), 0, 1)
        v['uv'] = np.rint(np.clip(t/16+.5, 0, 1)*65535)
        if tint is not None:
            c = (np.clip(np.asarray(tint, float)[F].reshape(-1, 3), 0, 1)*np.array([31, 63, 31])+.5).astype(np.int64)
            v['uv'] = np.stack([c[:, 0] << 11 | c[:, 1] << 5 | c[:, 2], np.zeros(len(c), np.int64)], 1)
        xyz = np.stack([p[:, 0], p[:, 1], -p[:, 2]], 1)*M
        # what turns left here turns left there: x right, y up, and z towards one, which is right-handed
        return xyz, v

    def put(self, name, x, y, z, yaw=0., scale=1., tint='#ffffff', far=None, seed=None):
        if y is None:
            y = float(self.height(x, z))
        self.things.append((self.number[name], x, y, z, yaw, scale, rgb(tint), far, seed))

    # ---- ready shapes: each defines a kind
    def box(self, name, x, y, z, material, bevel=.0, **more):
        """x wide, y high, z deep, standing on its middle."""
        q = Mesh().box(-x/2, 0, -z/2, x/2, y, z/2, 0, bevel=bevel)
        return self._from(q, name, material, **more)

    def _from(self, q, name, material, **more):
        V, F, N = [], [], []
        for p, n, m, ao, uv in q.f:
            k = len(V)
            V += [(a[0], a[1], -a[2]) for a in p]
            N += [(a[0], a[1], -a[2]) for a in n]
            F += [(k, k+i, k+i+1) for i in range(1, len(p)-1)]
        return self.mesh(name, V, F, material, N=N, **more)

    def lathe(self, name, profile, material, sides=32, **more):
        """profile: (radius, height) from below to above."""
        p = np.asarray(profile, float)
        a = np.arange(sides)*math.tau/sides
        V = np.stack([p[:, None, 0]*np.sin(a), np.broadcast_to(p[:, None, 1], (len(p), sides)), p[:, None, 0]*np.cos(a)], -1).reshape(-1, 3)
        i, j = np.meshgrid(np.arange(len(p)-1), np.arange(sides), indexing='ij')
        a, b, c, d = i*sides+j, i*sides+(j+1) % sides, (i+1)*sides+(j+1) % sides, (i+1)*sides+j
        F = np.concatenate([np.stack([a, b, c], -1).reshape(-1, 3), np.stack([a, c, d], -1).reshape(-1, 3)])
        return self.mesh(name, V, self.outward(V, F, (0, 0, 0), axis=True), material, **more)

    def cylinder(self, name, radius, high, material, sides=24, top=None, **more):
        t = radius if top is None else top
        return self.lathe(name, [(0, 0), (radius, 0), (t, high), (0, high)], material, sides, **more)

    @staticmethod
    def outward(V, F, middle, axis=False):
        """Turns every face to look away from the middle (axis: from the upright line through it)."""
        V, F = np.asarray(V, float), np.asarray(F)
        a, b, c = V[F[:, 0]], V[F[:, 1]], V[F[:, 2]]
        n = -np.cross(b-a, c-a)
        o = (a+b+c)/3-np.asarray(middle, float)
        if axis:
            ends = abs(n[:, 1]) > .999*np.linalg.norm(n, axis=1)
            mid = (V[:, 1].min()+V[:, 1].max())/2
            o[:, 1] = np.where(ends, (a[:, 1]+b[:, 1]+c[:, 1])/3-mid, 0)
            o[ends, 0] = o[ends, 2] = 0
        F = F.copy()
        turn = (n*o).sum(1) < 0
        F[turn] = F[turn][:, ::-1]
        return F

    def sweep(self, name, path, radius, material, sides=10, squash=1., **more):
        """A tube along points; radius one number or one a point."""
        V, F = tube(path, radius, sides, squash)
        return self.mesh(name, V, F, material, **more)

    def rock(self, name, seed, size=(1, 1, 1), material='granite', rough=.35, cuts=9, detail=4, sink=.12, **more):
        """A boulder: a ball cut by planes, then worn. size: metres over all."""
        V, F = ball(detail)
        r = np.random.default_rng(seed)
        d = np.ones(len(V))
        for _ in range(cuts):
            n = r.normal(size=3)
            n /= np.linalg.norm(n)
            k = V@n
            d = np.minimum(d, np.where(k > .05, r.uniform(.62, .95)/np.maximum(k, .05), 9))
        q = V*d[:, None]
        w = fbm(q[:, 0]*1.7+seed*3.1+q[:, 1]*1.3, q[:, 2]*1.7-q[:, 1]*1.9+seed*7.7, 5, seed, .55)
        q = q*(1+rough*.32*w[:, None])
        q = q*np.asarray(size, float)/2
        q[:, 1] += np.asarray(size, float)[1]*(.5-sink)
        return self.mesh(name, q, F, material, **{'smooth_': 50, 'ao': np.clip(.55+q[:, 1]/max(size[1], .01)*1.3, .35, 1), **more})

    # ---- ground
    def terrain(self, height, rings, material, mix=None, at=(0., 0.), hole=None, ao=True, patch=64, name=None):
        """The ground as a formula. height(x, z) -> metres, of any arrays. rings: [(half side in metres, step in metres), ...] from the middle
        out: each ring is a square with the hole of the one before. mix(x, z, y, slope) -> (second, third) ground, 0..1.
        hole(x, z) -> True where there is none. The finest ring that holds a place is what actors stand on."""
        cx, cz = at
        inner = 0.
        base = name or f'ground{len(self.grounds)}'
        self.grounds.append(height)
        for k, (half, step) in enumerate(rings):
            n = int(round(half/step/patch))*2 or 2
            wide = half*2/n
            m = int(round(wide/step))
            outside = None                                               # the lines of the ring round this one, as they meet its edge
            if k+1 < len(rings):
                h, s = rings[k+1]
                c = int(round(h/s/patch))*2 or 2
                c *= int(round(h*2/c/s))
                q = np.linspace(-h, h, c+1)
                q[(abs(q) < half) & (abs(q) > half-h*2/c+1e-6)] *= 0
                outside = np.unique(np.concatenate([q[abs(q) < half-1e-6], [-half, half]]))
            for i in range(n):
                for j in range(n):
                    x0, z0 = cx-half+i*wide, cz-half+j*wide
                    if inner and x0 >= cx-inner-1e-6 and x0+wide <= cx+inner+1e-6 and z0 >= cz-inner-1e-6 and z0+wide <= cz+inner+1e-6:
                        continue
                    self._patch(f'{base}_{k}_{i}_{j}', height, x0, z0, wide, m, material, mix, hole, ao, inner, (cx, cz), k == len(rings)-1, half, outside)
            inner = half
        q = getattr(self, 'fine', None)
        if q is None:
            half, step = next((r for r in rings if r[0] >= 24), rings[-1])
            step = max(step, half/512)
            c = int(half/step)
            u = np.arange(-c, c+1)*step
            X, Z = np.meshgrid(cx+u, cz+u, indexing='ij')
            self.fine = (cx-c*step, cz-c*step, step, np.asarray(height(X, Z), np.float32))

    def _patch(self, name, height, x0, z0, wide, m, material, mix, hole, ao, inner, middle, last, half=0., outside=None):
        s = wide/m
        u = np.arange(-1, m+2)*s
        xs, zs = x0+u, z0+u
        if inner:                                                        # a line of the grid that falls just within the ring inside is drawn back to its edge: no slit between the two
            for line, mid in ((xs, middle[0]), (zs, middle[1])):
                d = line-mid
                near = (abs(d) < inner-1e-6) & (abs(d) > inner-s+1e-6)
                line[near] = mid+np.sign(d[near])*inner
        X, Z = np.meshgrid(xs, zs, indexing='ij')
        Y = np.asarray(height(X, Z), np.float64)
        gx = (Y[2:, 1:-1]-Y[:-2, 1:-1])/np.maximum(X[2:, 1:-1]-X[:-2, 1:-1], 1e-6)
        gz = (Y[1:-1, 2:]-Y[1:-1, :-2])/np.maximum(Z[1:-1, 2:]-Z[1:-1, :-2], 1e-6)
        x, y, z = X[1:-1, 1:-1], Y[1:-1, 1:-1].copy(), Z[1:-1, 1:-1]
        if outside is not None:                                          # its last points lie on the lines of the coarser ring: no sky between them on curved ground
            for sign in (-half, half):
                e = abs(x-middle[0]-sign) < 1e-6
                if e.any():
                    y[e] = np.interp(z[e], middle[1]+outside, np.asarray(height(np.full(len(outside), middle[0]+sign), middle[1]+outside), np.float64))
                e = abs(z-middle[1]-sign) < 1e-6
                if e.any():
                    y[e] = np.interp(x[e], middle[0]+outside, np.asarray(height(middle[0]+outside, np.full(len(outside), middle[1]+sign)), np.float64))
        l = np.sqrt(gx*gx+gz*gz+1)
        N = np.stack([-gx/l, 1/l, -gz/l], -1)
        k = m+1
        V = np.stack([x, y, z], -1).reshape(-1, 3)
        N = N.reshape(-1, 3)
        i, j = np.meshgrid(np.arange(m), np.arange(m), indexing='ij')
        a, b, c, d = i*k+j, (i+1)*k+j, (i+1)*k+j+1, i*k+j+1            # a (0,0) b (1,0) c (1,1) d (0,1)
        flip = np.abs(y[:-1, :-1]-y[1:, 1:]) > np.abs(y[1:, :-1]-y[:-1, 1:])
        t1 = np.where(flip[..., None], np.stack([a, b, d], -1), np.stack([a, b, c], -1))      # counter-clockwise from above
        t2 = np.where(flip[..., None], np.stack([b, c, d], -1), np.stack([a, c, d], -1))
        keep = np.ones((m, m), bool)
        if inner:                                                        # the ring inside is somebody else's
            mx, mz = (xs[1:-2]+xs[2:-1])/2, (zs[1:-2]+zs[2:-1])/2
            keep &= ~((abs(mx-middle[0]) < inner)[:, None] & (abs(mz-middle[1]) < inner)[None])
        if hole is not None:
            keep &= ~np.asarray(hole(x[:-1, :-1]+s/2, z[:-1, :-1]+s/2), bool)
        F = np.concatenate([t1[keep], t2[keep]])
        if not len(F):
            return
        mixed = np.stack(mix(x, z, y, 1/l), -1).reshape(-1, 2) if mix is not None else np.zeros((len(V), 2))
        shade = np.ones(len(V))
        if ao is True:                                                   # hollows are darker than humps
            from scipy import ndimage
            wide_ = ndimage.uniform_filter(Y, min(9, m), mode='nearest')[1:-1, 1:-1]
            shade = np.clip(1-(wide_-y)/(4*s)*.5, .45, 1).ravel()
        # A skirt closes the seam to the coarser ring.
        rim = np.concatenate([np.arange(k), k*(k-1)+np.arange(k), np.arange(k)*k, np.arange(k)*k+k-1]).reshape(4, k)
        n0 = len(V)
        low = V[rim.ravel()].copy()
        low[:, 1] -= max(2.5*s, .02)
        V = np.concatenate([V, low])
        N = np.concatenate([N, N[rim.ravel()]])
        mixed = np.concatenate([mixed, mixed[rim.ravel()]])
        shade = np.concatenate([shade, shade[rim.ravel()]])
        side = []
        for e in range(4):
            p, q = rim[e], n0+e*k+np.arange(k)
            c = (V[p[:-1]]+V[p[1:]])/2-[middle[0], 0, middle[1]]           # not where the ring inside has the ground: a wall would stand in it
            use = ~((abs(c[:, 0]) < inner-1e-6) & (abs(c[:, 2]) < inner-1e-6)) if inner else np.ones(k-1, bool)
            s1 = np.stack([p[:-1], q[:-1], q[1:]], -1)
            s2 = np.stack([p[:-1], q[1:], p[1:]], -1)
            w = np.concatenate([s1, s2])
            w = w[np.concatenate([use, use])]
            side += [w, w[:, ::-1]]
        if hole is None and not (inner and last):
            F = np.concatenate([F]+side)
        self.mesh(name, V, F, material, N=N, mix=mixed, ao=shade)
        self.put(name, 0, 0, 0)

    def ground(self, H, x0, z0, step, material, mix=None, hole=None, name=None, patch=64):
        """A height field, numpy [along x, along z]."""
        H = np.asarray(H, float)

        def height(x, z):
            u, v = np.clip((np.asarray(x)-x0)/step, 0, H.shape[0]-1.0001), np.clip((np.asarray(z)-z0)/step, 0, H.shape[1]-1.0001)
            i, j = u.astype(int), v.astype(int)
            f, g = u-i, v-j
            return (H[i, j]*(1-f)+H[i+1, j]*f)*(1-g)+(H[i, j+1]*(1-f)+H[i+1, j+1]*f)*g
        self.grounds.append(height)
        base = name or f'ground{len(self.grounds)}'
        for i in range(0, H.shape[0]-1, patch):
            for j in range(0, H.shape[1]-1, patch):
                a, b = min(patch, H.shape[0]-1-i), min(patch, H.shape[1]-1-j)
                if a == b:
                    self._patch(f'{base}_{i}_{j}', height, x0+i*step, z0+j*step, a*step, a, material, mix, hole, True, 0, (0, 0), False)
                else:
                    for p in range(0, a, min(a, b)):
                        for q in range(0, b, min(a, b)):
                            c = min(a-p, b-q, min(a, b))
                            self._patch(f'{base}_{i}_{j}_{p}_{q}', height, x0+(i+p)*step, z0+(j+q)*step, c*step, c, material, mix, hole, True, 0, (0, 0), False)
        if self.fine is None:
            self.fine = (x0, z0, step, H.astype(np.float32))

    def stand_on(self, x0, z0, step, H):
        """The ground for the actors, if it is not the terrain's own (stairs, a floor over it)."""
        self.fine = (x0, z0, step, np.asarray(H, np.float32))

    def height(self, x, z):
        if not self.grounds:
            return 0.
        return self.grounds[-1](np.asarray(x, float), np.asarray(z, float))

    def far(self, name, V, F, material, **more):
        self.mesh(name, V, F, material, far=5000., **more)
        self.put(name, 0, 0, 0)

    # ---- light, places
    def sky(self, **air):
        self.air.update(air)

    def lamp(self, x, y, z, reach, colour=(1, .75, .45), power=1., name=None):
        """power below 0: shines all round, above: downwards as a street lamp does. name: the film may light and dim it."""
        c = rgb(colour) if isinstance(colour, str) else None
        r, g, b = [((c >> s & 255)/255)**2.2 for s in (0, 8, 16)] if c is not None else colour
        self.lamps.append((name or '', x, y, z, reach, r, g, b, power))

    def inside(self, x0, y0, z0, x1, y1, z1, light=.03):
        """A box under a roof: the sky does not light it (0 none of it, 1 all). Its own faces have to keep the sun out."""
        self.dark.append((x0, y0, z0, x1, y1, z1, light))

    def scatter(self, name, x, z, yaw=None, scale=1., tint=0xFFFFFFFF, far=60., y=None):
        """Many copies at once: arrays of places on the ground. far: metres to which they are drawn."""
        x, z = np.asarray(x, float), np.asarray(z, float)
        n = len(x)
        r = np.random.default_rng(n+self.number[name])
        full = lambda v: np.broadcast_to(np.asarray(v), (n,))
        self.many.append((self.number[name], x, full(self.height(x, z) if y is None else y).astype(float), z, r.uniform(0, 360, n) if yaw is None else full(yaw), full(scale).astype(float),
                          full(tint).astype(np.uint32), full(far).astype(float)))

    def mark(self, name, x, y, z, yaw=0.):
        self.marks[name] = [round(float(v), 4) for v in (x, self.height(x, z) if y is None else y, z, yaw)]

    # ---- the file
    def write(self, folder):
        folder = Path(folder)
        folder.mkdir(parents=True, exist_ok=True)
        verts, index, meshes = [], [], []
        nv = ni = 0

        def store(lods, near, flags=0):
            nonlocal nv, ni
            row = np.zeros((), MESH)
            base = nv
            big = max([np.abs(x).max() if len(x) else 1. for x, _ in lods])
            scale = max(big/32000., 1/32.)
            lo, hi = np.full(3, 1e30), np.full(3, -1e30)
            for k, (xyz, v) in enumerate(lods):
                v = v.copy()
                v['p'] = np.rint(xyz/scale)
                raw, first, back = np.unique(v.view('V16'), return_index=True, return_inverse=True)
                back = back.ravel()
                order = np.argsort(first)                                    # neighbours stay neighbours
                rank = np.empty(len(raw), np.int64)
                rank[order] = np.arange(len(raw))
                row['first'][k], row['count'][k] = ni, len(back)
                index.append((rank[back]+(nv-base)).astype('<u4'))
                verts.append(raw[order].view(VERTEX))
                nv += len(raw)
                ni += len(back)
                if len(xyz):
                    lo, hi = np.minimum(lo, xyz.min(0)), np.maximum(hi, xyz.max(0))
            for k in range(len(lods), 3):
                row['first'][k], row['count'][k] = row['first'][len(lods)-1], row['count'][len(lods)-1]
            row['c'], row['r'], row['scale'], row['base'] = (lo+hi)/2, np.linalg.norm(hi-lo)/2, scale, base
            row['near'], row['flags'] = near, flags
            meshes.append(row)
        nothing = (np.zeros((3, 3)), np.zeros(3, VERTEX))
        for _ in range(7):                                                   # the renderer wants modules of houses; nobody has one here
            store([nothing], (1e9, 0, 0), 1)
        for k in self.kinds:
            store(k['lods'], (k['near']*M, k['far']*M, 0), k['flags'])
        first_prop, first_chunk = 7, 7+len(self.kinds)
        th = np.zeros(len(self.things), THING)
        for i, (kind, x, y, z, yaw, scale, tint, far, seed) in enumerate(self.things):
            t = th[i]
            t['p'] = (x*M+HALF, y*M, z*M+HALF)
            # a thing's own front looks south as modelled, and z was turned over with it: its yaw counts from north to east here
            t['yaw'] = int(round(-yaw/360*65536)) & 65535
            if not 0 < scale < 15.9:
                raise ValueError('scale of '+self.kinds[kind]['name'])
            t['scale'], t['mesh'], t['tint'], t['far'] = int(round(scale*4096)), first_prop+kind, tint, (far or self.kinds[kind]['far'])*M
            t['seed'] = (int(x*97+5000)*7919 ^ int(z*97+5000)*104729) & 0xFFFFFF if seed is None else seed
        for kind, x, y, z, yaw, scale, tint, far in self.many:
            t = np.zeros(len(x), THING)
            t['p'] = np.stack([x*M+HALF, y*M, z*M+HALF], 1)
            t['yaw'], t['scale'] = np.rint(-yaw/360*65536).astype(np.int64) & 65535, np.rint(scale*4096)
            t['mesh'], t['tint'], t['far'] = first_prop+kind, tint, far*M
            t['seed'] = np.arange(len(x))*7919 & 0xFFFFFF
            th = np.concatenate([th, t])
        side = SIZE//CHUNK
        cu, cv = [np.clip((th['p'][:, k]/BLOCK/CHUNK).astype(int), 0, side-1) for k in (0, 2)]
        tc = cu*side+cv
        order = np.argsort(tc, kind='stable')
        th, tc = th[order], tc[order]
        kind = np.array(meshes, MESH)
        turn, size = th['yaw']*(math.tau/65536), th['scale']/4096.
        mc = kind['c'][th['mesh']]*size[:, None] if len(th) else np.zeros((0, 3))
        at_ = th['p']+np.stack([np.cos(turn)*mc[:, 0]+np.sin(turn)*mc[:, 2], mc[:, 1], np.sin(turn)*mc[:, 0]-np.cos(turn)*mc[:, 2]], 1)
        out_ = kind['r'][th['mesh']]*size
        chunks = np.zeros(side*side, CHNK)
        empty = len(meshes)
        for k in range(side*side):
            c = chunks[k]
            c['mesh'] = len(meshes)
            row = np.zeros((), MESH)
            row['scale'], row['base'] = 2., 0
            meshes.append(row)
            a, b = np.searchsorted(tc, [k, k+1])
            c['things'] = a, b-a
            c['c'] = ((k//side+.5)*CHUNK*BLOCK, 0, (k % side+.5)*CHUNK*BLOCK)
            c['r'] = CHUNK*BLOCK*.75
            if b > a:
                c['pad'] = max(0, (np.linalg.norm(at_[a:b]-c['c'], axis=1)+out_[a:b]).max()-c['r'])
        for n, emit, lamp in self.shining:
            row = next((i+1 for i, q in enumerate(self.lamps) if lamp and q[0] == lamp), 0)
            self.table[n][3] = min(emit, 15.9)+16*row
        table = np.zeros((len(self.mats), 8), '<f4')
        layers = []
        for i, n in enumerate(self.mats):
            pic, wide, rough, metal, tint, flags = self.table[n][:6]
            used = any((v['m'] == i).any() for v in verts)
            if isinstance(pic, str):                                         # one of the town's, only if somebody wears it
                pic = self._town(pic) if used else None
            if flags & (GROUND | DEEP | SHINES):                                      # their roughness is all in the picture: the place holds the relief
                rough = self.table[n][6]
            table[i] = (-1 if pic is None else pic, 1/wide, rough, metal, *tint, flags)
        deep = np.array([self.table[n][6] if len(self.table[n]) > 6 else 0. for n in self.mats], '<f4')
        m = self.mats.index
        keys = np.array([m('fabric'), m('leaves'), 1e6, m('gloss'), m('lamp'), 1e6, m('paintline'), m('carglass'), m('net')], '<f4')
        gx, gz, gs, H = self.fine if self.fine is not None else (-1000., -1000., 1000., np.zeros((3, 3), np.float32))
        lamps = np.array([(x*M+HALF, y*M, z*M+HALF, reach*M, r, g, b, power) for _, x, y, z, reach, r, g, b, power in self.lamps], '<f4').reshape(-1, 8)
        sections = [(b'VERT', np.concatenate(verts)), (b'INDX', np.concatenate(index)), (b'MESH', np.array(meshes, MESH)), (b'FACD', np.zeros(0, FACADE)), (b'GRID', np.zeros(0, '<u2')),
                    (b'CELL', np.zeros(0, '<u4')), (b'THNG', th), (b'CHNK', chunks), (b'MODS', np.full((7, 2), 1024., '<f4')), (b'LAMP', lamps),
                    (b'SKYV', self._open()),
                    (b'PNAM', np.frombuffer(b''.join(k['name'].encode()+b'\0' for k in self.kinds)+b'', 'u1')), (b'MTAB', table), (b'KEYS', keys),
                    (b'MATS', np.frombuffer(b'\0'.join(n.encode() for n in self.mats)+b'\0', 'u1')), (b'DEPF', deep),
                    (b'FGRD', np.concatenate([np.array([gx, gz, gs, H.shape[0], H.shape[1], 0, 0, 0], '<f4'), H.astype('<f4').ravel()])),
                    (b'LNAM', np.frombuffer(b''.join(n.encode()+b'\0' for n, *_ in self.lamps) or b'\0', 'u1')), (b'AIRS', np.array([self.air.get('hour', 12.)], '<f4')),
                    (b'MRKS', np.frombuffer(b''.join(n.encode()+b'\0'+struct.pack('<4f', *v) for n, v in self.marks.items()) or b'\0', 'u1'))]
        head = struct.pack('<8s6I', b'TRCITY01', len(sections), SIZE, CHUNK, first_prop, first_chunk, int(MIDDLE))
        toc, body, pos = b'', [], len(head)+24*len(sections)
        for tag, a in sections:
            raw = a.tobytes()
            pos = (pos+15) & ~15
            toc += struct.pack('<4sIQQ', tag, a.dtype.itemsize*(int(np.prod(a.shape[1:])) if a.ndim > 1 else 1), pos, len(raw))
            body.append((pos, raw))
            pos += len(raw)
        with open(folder/'city.trc', 'wb') as f:
            f.write(head+toc)
            for p, raw in body:
                f.write(b'\0'*(p-f.tell()))
                f.write(raw)
        self._press(folder/'city.tex')
        (folder/'marks.json').write_text(json.dumps(dict(marks=self.marks, air=self.air, kinds=[k['name'] for k in self.kinds], lamps=[n for n, *_ in self.lamps]), indent=0), 'utf8', newline='')
        r = dict(vertices=nv, triangles=ni//3, kinds=len(self.kinds), things=len(th), materials=len(self.mats)-len(MATS), pictures=len(self.pictures), mb=round(pos/1e6, 1))
        print(self.name, r)
        return r

    def _open(self):
        """How much of the sky each place sees: 256 x 256 squares of 4.7 m at the eight heights of city_gl.cpp (kSkyAt), east quickest."""
        v = np.full((8, SIZE//2, SIZE//2), 255, 'u1')
        c = ((np.arange(SIZE//2)+.5)*2*BLOCK-HALF)/M
        y = np.array([0, 512, 1536, 3072, 6144, 10240, 16384, 26624])/M
        for x0, y0, z0, x1, y1, z1, light in self.dark:
            half = BLOCK/M
            box = np.ix_((y >= y0-.6) & (y <= max(y1, y0+.1)), (c > z0-half*.4) & (c < z1+half*.4), (c > x0-half*.4) & (c < x1+half*.4))
            v[box] = int(round(light*255))
        return v

    def _town(self, name):
        if not hasattr(self, 'town'):
            self.town = {}
        if name not in self.town:
            import textures
            c, s = textures.draw(PHOTOS, name)
            n = self.side
            up = lambda a: np.asarray(Image.fromarray((np.clip(a, 0, 1)*255+.5).astype(np.uint8), 'RGBA').resize((n, n), 3))
            self.pictures.append((up(c), up(s)))
            self.town[name] = len(self.pictures)-1
        return self.town[name]

    def _press(self, path):
        if not self.pictures:
            self.pictures.append((np.ones((self.side, self.side, 4), np.float32), np.ones((self.side, self.side, 4), np.float32)*.5))
        n = self.side
        mips = int(math.log2(n))+1
        with open(path, 'wb') as f:
            f.write(struct.pack('<8I', 0x58455454, n, len(self.pictures), mips, 4, 4, 4, 4))
            for i in range(2):
                q = [press(p[i], not i) for p in self.pictures]
                for m in range(mips):
                    for b in q:
                        f.write(b[m])
            f.write(bytes(32))                                               # no signs, no posters


# ------------------------------------------------------------------------------------------------ shapes
def ball(detail):
    """An icosphere, radius 1."""
    t = (1+5**.5)/2
    V = np.array([(-1, t, 0), (1, t, 0), (-1, -t, 0), (1, -t, 0), (0, -1, t), (0, 1, t), (0, -1, -t), (0, 1, -t), (t, 0, -1), (t, 0, 1), (-t, 0, -1), (-t, 0, 1)], float)
    F = np.array([(0, 11, 5), (0, 5, 1), (0, 1, 7), (0, 7, 10), (0, 10, 11), (1, 5, 9), (5, 11, 4), (11, 10, 2), (10, 7, 6), (7, 1, 8), (3, 9, 4), (3, 4, 2), (3, 2, 6), (3, 6, 8), (3, 8, 9),
                  (4, 9, 5), (2, 4, 11), (6, 2, 10), (8, 6, 7), (9, 8, 1)])
    V /= np.linalg.norm(V, axis=1, keepdims=True)
    for _ in range(detail):
        e = np.sort(np.concatenate([F[:, [0, 1]], F[:, [1, 2]], F[:, [2, 0]]]), 1)
        u, back = np.unique(e, axis=0, return_inverse=True)
        back = back.ravel()
        mid = V[u].mean(1)
        k = len(V)
        V = np.concatenate([V, mid/np.linalg.norm(mid, axis=1, keepdims=True)])
        a, b, c = [k+back[i*len(F):(i+1)*len(F)] for i in range(3)]
        F = np.concatenate([np.stack([F[:, 0], a, c], 1), np.stack([F[:, 1], b, a], 1), np.stack([F[:, 2], c, b], 1), np.stack([a, b, c], 1)])
    return V, Set.outward(V, F, (0, 0, 0))


def tube(path, radius, sides=10, squash=1., cap=True):
    P = np.asarray(path, float)
    n = len(P)
    R = np.broadcast_to(np.asarray(radius, float), (n,))
    T = np.gradient(P, axis=0)
    T /= np.maximum(np.linalg.norm(T, axis=1, keepdims=True), 1e-9)
    up = np.array([0., 1, 0]) if abs(T[0, 1]) < .9 else np.array([1., 0, 0])
    V = []
    for i in range(n):
        side = np.cross(up, T[i])
        side /= max(np.linalg.norm(side), 1e-9)
        up = np.cross(T[i], side)
        a = np.arange(sides)*math.tau/sides
        V.append(P[i]+R[i]*(np.cos(a)[:, None]*side+squash*np.sin(a)[:, None]*up))
    V = np.concatenate(V)
    i, j = np.meshgrid(np.arange(n-1), np.arange(sides), indexing='ij')
    a, b, c, d = i*sides+j, i*sides+(j+1) % sides, (i+1)*sides+(j+1) % sides, (i+1)*sides+j
    F = np.concatenate([np.stack([a, b, c], -1).reshape(-1, 3), np.stack([a, c, d], -1).reshape(-1, 3)])
    if cap:
        k = len(V)
        V = np.concatenate([V, P[:1], P[-1:]])
        j = np.arange(sides)
        e = (n-1)*sides
        F = np.concatenate([F, np.stack([np.full(sides, k), (j+1) % sides, j], -1), np.stack([np.full(sides, k+1), e+j, e+(j+1) % sides], -1)])
    q = V[F]
    mid = np.concatenate([np.repeat((P[:-1]+P[1:])/2, sides, 0)]*2+([np.repeat((P[:1]+P[1:2])/2, sides, 0), np.repeat((P[-1:]+P[-2:-1])/2, sides, 0)] if cap else []))
    out = (-np.cross(q[:, 1]-q[:, 0], q[:, 2]-q[:, 0])*(q.mean(1)-mid)).sum(1)
    F[out < 0] = F[out < 0][:, ::-1]
    return V, F


def load(name, folder='sets'):
    path = HERE/folder/(name+'.py')
    spec = importlib.util.spec_from_file_location('film_'+name, path)
    mod = importlib.util.module_from_spec(spec)
    sys.path[:0] = [str(HERE), str(path.parent), str(path.parent.parent/'sets')]
    spec.loader.exec_module(mod)
    return mod


def main(name, out):
    mod = load(name)
    S = Set(name, getattr(mod, 'SIDE', 2048))
    mod.build(S)
    S.write(Path(out)/name)


if __name__ == '__main__':
    main(*sys.argv[1:3])
