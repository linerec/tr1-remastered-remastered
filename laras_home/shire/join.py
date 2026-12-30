"""Where the country becomes Kingsmere: JOIN in GYM.LND. The last blocks of our land once more, as src/country_join.cpp
draws them over it in the town's own tar and turf and by the town's own light: not at all where they begin, wholly where
the town does. So there is no line at which one renderer ends and the other begins."""
import re
import struct
from pathlib import Path

import numpy as np
import shapely

import plan

S = 1024
FROM, TO = 440., 486.                                    # home_rain.inl reads the same two numbers
VERTEX = np.dtype([('p', '<f4', 3), ('n', 'i1', 4), ('fade', '<f4'), ('mat', '<u4')])


def materials():
    """The town's own numbers of its materials (city/mesh.py)."""
    s = (Path(__file__).resolve().parent.parent/'city'/'mesh.py').read_text()
    names = re.findall(r"'(\w+)'", s[s.index("'wall'"):s.index("'paintline'")+12])
    return {n: names.index(n) for n in ('asphalt', 'grass', 'paintline', 'rustic', 'limestone')}


def part(land):
    mat = materials()
    c = plan.curve('a37', .5)
    out, tris = [], []

    def lay(x, z, up, m, keep):
        """A sheet over a grid of places."""
        n = land.normal(x.ravel(), z.ravel()).reshape(*x.shape, 3)*[1, -1, 1]
        n /= np.linalg.norm(n, axis=-1, keepdims=True)
        v = np.zeros(x.shape, VERTEX)
        v['p'] = np.stack([x*S, land.h(x, z)+up, z*S], -1)
        v['n'][..., :3] = np.rint(n*127)
        v['mat'] = m
        v['fade'] = plan.ease((z-FROM)/(TO-FROM))*keep
        base = sum(len(q) for q in out)
        k = base+np.arange(x.size).reshape(x.shape)
        q = np.stack([k[:-1, :-1], k[:-1, 1:], k[1:, 1:], k[1:, :-1]], -1).reshape(-1, 4)
        f = v['fade']
        some = (f[:-1, :-1]+f[:-1, 1:]+f[1:, 1:]+f[1:, :-1]).ravel() > 0
        if m == mat['grass']:
            # The zero-fade corner of a two-block cell can be in the sea. Keep its whole face inland.
            shore = plan.coast_x(z)
            offshore = (z >= plan.BEND) & (x > shore)
            some &= ~offshore.ravel()[q-base].any(1)
        q = q[some]
        tris.append(q[:, [0, 1, 2, 0, 2, 3]].reshape(-1, 3))
        out.append(v.ravel())
    z = np.r_[np.arange(FROM, 480, 1.), np.arange(480, 488.01, .5)]
    i = np.searchsorted(c[600:, 1], z).clip(0, len(c)-601)+600
    i[-1] = len(c)-1
    x0, half = np.interp(z, c[600:, 1], c[600:, 0]), plan.road_half(i, .5)
    t = np.linspace(-1, 1, 9)
    low = 9*plan.ease((z-481)/6.5)
    lay(x0[:, None]+half[:, None]*t, np.repeat(z[:, None], 9, 1), (13-low*1.2)[:, None], mat['asphalt'], 1.)
    # The lines run through: the dashes of the middle where our tar has them (paint.py, lane), the line along the edge up to the kerb.
    s = np.arange(len(c))*.5

    def line(a, b, off, wide):
        """From a to b along the road, blocks; off: how far from the middle at a point of the way."""
        u = np.linspace(a, b, max(2, int(np.ceil((b-a)/.5))+1))
        k = np.interp(u, s, np.arange(len(c)))
        x, zz = np.interp(k, np.arange(len(c)), c[:, 0]), np.interp(k, np.arange(len(c)), c[:, 1])
        o = off(k)
        up = 14.6-9*1.2*plan.ease((zz-481)/6.5)
        lay(np.stack([x+o-wide, x+o+wide], 1), np.stack([zz, zz], 1), up[:, None], mat['paintline'], 1.)
    first = s[np.argmin(abs(c[:, 1]-FROM))]
    for n in range(int(first//4), int(s[-1]//4)+1):
        if 4*n+.34 > first and 4*n+2.06 < s[-1]:
            line(4*n+.34, 4*n+2.06, lambda k: 0*k, .049)
    for sg in (-1, 1):
        line(first, s[-1]-1.5, lambda k: sg*(plan.road_half(k, .5)-.195), .034)
    lanes = [(n, w) for n, (w, _, _) in plan.LANES.items()]
    for sg in (-1, 1):
        far = 178 if sg > 0 else 74
        d = np.r_[0, .5, np.arange(1, 16), np.arange(16, far, 2.)]
        x, zz = x0[:, None]+sg*(half[:, None]+d), np.repeat(z[:, None], len(d), 1)
        keep = np.ones(x.shape)
        for n, w in lanes:
            keep = np.minimum(keep, plan.ease((plan.along(n, x, zz)[0].reshape(x.shape)-w-.2)/.7))
        keep = np.minimum(keep, plan.ease(shapely.distance(plan.POST, shapely.points(x, zz))/1.5))
        keep *= (x < plan.coast_x(zz)-1.5) & (x > plan.LAND[0]+1)
        order = slice(None, None, -1) if sg < 0 else slice(None)
        lay(x[:, order], zz[:, order], 5-low[:, None]*.4, mat['grass'], keep[:, order])
    # West of the first country room the sector rim was an invisible wall. Face it in stone.
    wall(out, tris, mat, land.edge['H'][:, 0])
    v, q = np.concatenate(out), np.concatenate(tris)
    data = struct.pack('<II', len(v), q.size)+v.tobytes()+q.astype('<u4').tobytes()
    print(f'join: {len(v)} corners, {len(q)} triangles')
    return b'JOIN'+struct.pack('<I', len(data))+data


def wall(out, tris, mat, height):
    def face(points, normal, stone):
        v = np.zeros(4, VERTEX)
        v['p'], v['n'][:, :3], v['mat'], v['fade'] = points, normal, mat[stone], 1
        a = sum(len(row) for row in out)
        out.append(v)
        tris.append(a+np.array([[0, 1, 2], [0, 2, 3]]))

    z = int(plan.NORTH*S)
    for u in range(132):
        a, b = (u-180)*S, (u-179)*S
        y = height[2*u:2*u+3]
        top = int(max(y))+960
        for lo, hi, depth, stone in ((int(min(y))-870, top, 178, 'rustic'), (top, top+70, 200, 'limestone')):
            face([(a, lo, z), (b, lo, z), (b, hi, z), (a, hi, z)], (0, 0, 127), stone)
            face([(b, lo, z-depth), (a, lo, z-depth), (a, hi, z-depth), (b, hi, z-depth)], (0, 0, -127), stone)
            face([(a, hi, z), (b, hi, z), (b, hi, z-depth), (a, hi, z-depth)], (0, 127, 0), stone)
            for x, side in ((a, -1), (b, 1)):
                p = [(x, lo, z), (x, lo, z-depth), (x, hi, z-depth), (x, hi, z)]
                face(p[::side], (127*side, 0, 0), stone)
