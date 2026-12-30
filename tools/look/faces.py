"""Offline survey of the town. Run via heavy.sh and py.sh, from the tree.

faces.py BANK REPORT [--lod 0|1|2] [--part START STOP] [--distance METRES]
faces.py BANK REPORT --summarize
faces.py BANK REPORT --inspect FILE.npz [--limit N]
faces.py --plant

LOD 2 is the flat front pass with middle props. Place numbers (owner) index
places.csv, face numbers are local to that mesh and LOD. Units internally m.
Findings are conservative candidates. A cutout's rectangle includes clear
pixels. There is no claim that a camera can see every candidate.
"""
import argparse
import csv
import math
from pathlib import Path
import struct
import sys
import time

import numpy as np
from numba import njit

sys.path.insert(0, str(Path(__file__).resolve().parents[2]/'laras_home/city/web'))
import trc

BLOCK = 1024/434
NEAR = 32/434
FAR = 1150000/434
STEP = (1/NEAR-1/FAR)/(2**24-1)
ANGLE = math.cos(math.radians(2))
TILE = 32*BLOCK


class City(trc.City):
    def at_rest(self):
        # Keep original THNG indices including GDS3. No invented ride positions.
        pass


def far_land(path, extent):
    data = path.read_bytes()
    magic, nv, ni, tiles, rim = struct.unpack_from('<8s4I', data)
    assert magic == b'KMSFAR01'
    offset = 24+28*tiles
    v = np.frombuffer(data, '3f4,V7,u1', nv, offset)
    t = np.frombuffer(data, '<u4', ni, offset+20*nv).reshape(-1, 3)
    p = v['f0'][t]
    near = (p[:, :, (0, 2)].max(1) >= -TILE).all(1) & (p[:, :, (0, 2)].min(1) <= extent+TILE).all(1)
    near &= np.isin(v['f2'][t[:, 0]], [0, 2, 11, 14, 15, 16])
    p = p[near].copy()
    flip = np.cross(p[:, 1]-p[:, 0], p[:, 2]-p[:, 0])[:, 1] > 0
    p[flip] = p[flip, ::-1]
    return p, np.flatnonzero(near)


class World:
    def __init__(self, folder, lod, bank=None):
        self.c = c = City(folder/'city.trc')
        self.lod = lod
        self.side = c.size//c.chunk
        self.table = c['MTAB'].reshape(-1, 8).astype(float)
        self.mesh = m = c['MESH']
        self.index = c['INDX']
        self.vertices = c['VERT']
        self.mats = c.mats+['far']
        self.names = [f'module{i}' for i in range(c.first_prop)]+c.names
        self.names += [f'ground{i}' for i in range(len(c['CHNK']))]+['flat', 'far']
        self.far, self.far_id = far_land((bank or folder)/'far', c.size*BLOCK)
        t, f, g = c['THNG'], c['FACD'], c['GRID']
        self.nt, self.nf, self.ng = len(t), len(f), len(g)
        self.ground = len(t)+len(g)+len(f)
        n = self.ground+len(c['CHNK'])+1
        self.pos = pos = np.zeros((n, 3))
        self.basis = b = np.tile(np.eye(3), (n, 1, 1))
        self.meshid = ids = np.full(n, -1, np.int32)
        self.remap = np.zeros((n, 4), np.int32)
        self.range = np.full(n, FAR)
        self.seed = np.zeros(n, 'u4')
        a = slice(0, len(t))
        pos[a] = t['p']/434.
        ids[a] = t['mesh']
        self.seed[a] = t['seed']
        scale = t['scale']/4096.
        yaw = t['yaw']*(math.tau/65536)
        x, z = np.cos(yaw), np.sin(yaw)
        b[a, 0, 0], b[a, 2, 0], b[a, 0, 2], b[a, 2, 2] = x, z, z, -x
        lean = np.flatnonzero(m['flags'][ids[a]] & 4)
        k = t['seed'][lean].view('i1').reshape(-1, 4)[:, 2:]/256.
        front = np.column_stack([np.zeros(len(k)), k[:, 0], np.ones(len(k))])
        up = np.cross(front, np.column_stack([np.ones(len(k)), k[:, 1], np.zeros(len(k))]))
        for d in (up, front):
            d /= np.linalg.norm(d, axis=1)[:, None]
        b[lean] = b[lean] @ np.stack([np.cross(up, front), up, front], axis=2)
        b[a] *= scale[:, None, None]
        self.remap[a] = int(c['KEYS'][3])
        obj = m[ids[a]]
        self.range[a] = np.minimum(obj['r']*scale*2/.0011, t['far']*1.4*np.where(obj['flags'] & 65536, 2, 1)+obj['r']*scale)/434
        ids[np.flatnonzero((t['far'] <= 0) | (scale == 0))] = -1
        # Make even the empty cells addressable. They have no triangles.
        cells = np.flatnonzero(g < c.first_prop)
        if lod == 2:
            cells = cells[:0]
        fi = c['CELL'][cells].astype(int)
        fr = f[fi]
        a = len(t)+cells
        ids[a] = g[cells]
        col, row = (cells-fr['grid']) % fr['cols'], (cells-fr['grid'])//fr['cols']
        pos[a] = fr['o']/434.
        pos[a, 0] += (col+.5)*fr['cell'][:, 0]*fr['along'][:, 0]/434
        pos[a, 2] += (col+.5)*fr['cell'][:, 0]*fr['along'][:, 1]/434
        pos[a, 1] += row*fr['cell'][:, 1]/434
        self.range[a] = 52*BLOCK
        self.fit = fit = np.ones((n, 2))
        fit[a] = fr['cell']/c['MODS'].reshape(-1, 2)[g[cells]]
        if lod == 2:
            a = np.arange(len(f))+len(t)+len(g)
            fr = f
            ids[a] = len(m)
            pos[a] = fr['o']/434.
            fit[a] = fr['cell']*np.column_stack([fr['cols'], fr['rows']])/434.
        x, z = fr['along'].T
        b[a, 0, 0], b[a, 2, 0], b[a, 0, 2], b[a, 2, 2] = x, z, z, -x
        self.remap[a] = fr['mats'][:, [0, 1, 2, 2]]
        a = np.arange(len(c['CHNK']))
        ids[self.ground+a] = c['CHNK']['mesh']
        pos[self.ground+a] = np.column_stack([(a//self.side+.5)*TILE, np.full(len(a), c.middle/434), (a%self.side+.5)*TILE])
        ids[-1] = len(m)+1
        self.count = np.r_[m['count'][:, min(lod, 1)]//3, 2, len(self.far), 0][ids]
        self.bounds()

    def bounds(self):
        # Exact local boxes, transformed into conservative world boxes.
        lo, hi = np.zeros((2, len(self.mesh)+3, 3))
        for i in np.unique(self.meshid[self.count > 0]):
            if i == len(self.mesh):
                hi[i] = [1, 1, 0]
            elif i < len(self.mesh):
                p = self.points(i)
                lo[i], hi[i] = p.min(axis=(0, 1)), p.max(axis=(0, 1))
        center = (hi+lo)[self.meshid]*.5
        extent = (hi-lo)[self.meshid]*.5
        center[:, :2] *= self.fit
        extent[:, :2] *= self.fit
        center = self.pos+np.einsum('ijk,ik->ij', self.basis, center)
        extent = np.einsum('ijk,ik->ij', np.abs(self.basis), extent)
        self.lo, self.hi = center-extent, center+extent
        self.lo[-1], self.hi[-1] = self.far.min((0, 1)), self.far.max((0, 1))

    def points(self, i, lod=None):
        r = self.mesh[i]
        k = min(self.lod, 1) if lod is None else lod
        ix = self.index[r['first'][k]:][:r['count'][k]].reshape(-1, 3)
        return self.vertices['p'][r['base']+ix].astype(float)*(float(r['scale'])/434)

    def tile(self, tile, pad):
        x, z = divmod(tile, self.side)
        left, right = np.array([x, z])*TILE, np.array([x+1, z+1])*TILE
        left[left == 0] = -1e6
        right[right >= self.side*TILE] = 1e6
        owners = np.flatnonzero((self.count > 0) & (self.lo[:, 0] <= right[0]+pad) &
                                (self.hi[:, 0] >= left[0]-pad) & (self.lo[:, 2] <= right[1]+pad) &
                                (self.hi[:, 2] >= left[1]-pad))
        far = np.flatnonzero(((self.far[:, :, (0, 2)].max(1) >= left-pad) &
                              (self.far[:, :, (0, 2)].min(1) <= right+pad)).all(1))
        owners = owners[owners != len(self.pos)-1]
        count = int(self.count[owners].sum())+len(far)
        return left, right, expand(owners, self.meshid, self.pos, self.basis, self.fit, self.remap, self.mesh,
                                   self.index, self.vertices, self.table, self.ground, self.nt, min(1, self.lod),
                                   count, self.far, self.far_id, far, left, right, pad)

@njit(cache=True)
def singular(p, u):
    # Jacobian of the linear map on an orthonormal tangent frame.
    x, y, z = p[1, 0]-p[0, 0], p[1, 1]-p[0, 1], p[1, 2]-p[0, 2]
    a, b, c = p[2, 0]-p[0, 0], p[2, 1]-p[0, 1], p[2, 2]-p[0, 2]
    h = math.sqrt((y*c-z*b)**2+(z*a-x*c)**2+(x*b-y*a)**2)
    if h < 1e-11:
        return 0., 0., 0., 0., 0.
    xx, yy, xy = x*x+y*y+z*z, a*a+b*b+c*c, x*a+y*b+z*c
    length = math.sqrt(max(xx, yy, xx+yy-2*xy))
    i, j = u[1, 0]-u[0, 0], u[1, 1]-u[0, 1]
    k, l = u[2, 0]-u[0, 0], u[2, 1]-u[0, 1]
    span = math.sqrt(max(i*i+j*j, k*k+l*l, (i-k)**2+(j-l)**2))
    det = abs(i*l-j*k)/h
    trace = ((i*i+j*j)*yy+(k*k+l*l)*xx-2*(i*k+j*l)*xy)/(h*h)
    high = .5*(trace+math.sqrt(max(0., trace*trace-4*det*det)))
    return .5*h, length, span, high/det if det > 1e-12 else 0., 1024*math.sqrt(det)


@njit(cache=True)
def expand(owners, ids, pos, basis, fit, remap, mesh, index, vert, table, ground, nt, lod,
           count, far, far_id, land, left, right, pad):
    pts, uv = np.empty((count, 3, 3)), np.empty((3, 2))
    meta, size = np.empty((count, 4), np.int32), np.empty((count, 5), np.float32)
    q = np.empty((3, 3))
    n = 0
    for owner in owners:
        mid = ids[owner]
        flat = mid == len(mesh)
        chunk = owner >= ground
        start, length, base, step = 0, 2, 0, 1.
        if not flat:
            start = int(mesh[mid]['first'][lod])
            length = int(mesh[mid]['count'][lod]//3)
            base = int(mesh[mid]['base'])
            step = mesh[mid]['scale']/434.
        for j in range(length):
            nx, ny, nz, mat, ao = 0., 0., 0., 0, 0.
            for k in range(3):
                if flat:
                    w = (0, 1, 2, 2, 1, 3)[3*j+k]
                    q[k, 0], q[k, 1], q[k, 2] = (w & 1)*fit[owner, 0], (w >> 1)*fit[owner, 1], 0.
                    nz = 3.
                else:
                    v = vert[base+index[start+3*j+k]]
                    mat = int(v['m'])
                    q[k, 0] = v['p'][0]*step*fit[owner, 0]
                    q[k, 1] = v['p'][1]*step*fit[owner, 1]
                    q[k, 2] = v['p'][2]*step
                    nx += v['n'][0]/fit[owner, 0]
                    ny += v['n'][1]/fit[owner, 1]
                    nz += v['n'][2]
                    ao += v['ao']/765.
                    uv[k, 0] = v['uv'][0]*(16./65535)-8.
                    uv[k, 1] = v['uv'][1]*(16./65535)-8.
                for d in range(3):
                    pts[n, k, d] = pos[owner, d]+basis[owner, d, 0]*q[k, 0]+basis[owner, d, 1]*q[k, 1]+basis[owner, d, 2]*q[k, 2]
            outside = False
            for axis in range(2):
                d = 2*axis
                if (max(pts[n, 0, d], pts[n, 1, d], pts[n, 2, d]) < left[axis]-pad or
                        min(pts[n, 0, d], pts[n, 1, d], pts[n, 2, d]) >= right[axis]+pad):
                    outside = True
            if outside:
                continue
            if mat < 4 and not chunk:
                mat = remap[owner, mat]
            flags = int(table[mat, 7])
            mapped = table[mat, 0] >= 0
            offset = 0
            if chunk and flags == 32769:
                offset = 65
                for k in range(3):
                    if uv[k, 0] > 3.99:
                        uv[k, 0] -= (3 if uv[k, 0] > 5.99 else 2)*8192.*16/65535
            elif chunk and mat == 39:
                offset = 120
            elif owner < nt and mat == 108:
                offset = 100
            elif owner < nt and mat == 57:
                offset = -1
            if mapped and not flags & 1:
                scale = table[mat, 1]*434.
                aspect = abs(table[mat, 2]) if flags & 14680064 else 1.
                ny /= max(1.e-15, math.sqrt(nx*nx+ny*ny+nz*nz))
                r = math.hypot(nx, nz)
                for k in range(3):
                    x, y, z = q[k, 0], q[k, 1], q[k, 2]
                    if chunk and mat == 32 and ao < .8 and uv[k, 1] > -7:
                        uv[k, 0] *= 32/1.12
                        uv[k, 1] = (uv[k, 1]+6)/1.43
                    elif chunk and (mat == 25 or mat == 26) and .15 < ny < .999 and r > 0:
                        uv[k, 0] = (nz*x-nx*z)/r*scale
                        uv[k, 1] = ((nx*x+nz*z)/r*ny-y*math.sqrt(1-ny*ny))*scale*aspect
                    elif abs(ny)*r > max(abs(nx), abs(nz))*math.sqrt(max(0., 1-ny*ny)) or r == 0:
                        uv[k, 0], uv[k, 1] = x*scale, z*scale*aspect
                    else:
                        uv[k, 0], uv[k, 1] = (z if abs(nx) > abs(nz) else x)*scale, -y*scale*aspect
            area, length_m, span, ratio, density = singular(pts[n], uv)
            if area <= 0:
                continue
            meta[n, 0], meta[n, 1], meta[n, 2], meta[n, 3] = owner, j, mat, offset
            size[n, 0], size[n, 1], size[n, 2] = area, length_m, span
            size[n, 3], size[n, 4] = ratio, density if mapped else -1.
            n += 1
    for j in land:
        pts[n] = far[j]
        meta[n, 0], meta[n, 1], meta[n, 2], meta[n, 3] = len(ids)-1, far_id[j], len(table), 0
        size[n, 0], size[n, 1], size[n, 2], size[n, 3], size[n, 4] = singular(pts[n], uv)
        size[n, 4] = -1.
        n += 1
    return pts[:n], meta[:n], size[:n]

@njit(cache=True)
def cut(src, dst, count, a, b, c, d):
    """Clip (x,y,signed plane gap) against one linear half-space."""
    n = 0
    if not count:
        return n
    x, y, h = src[count-1, 0], src[count-1, 1], src[count-1, 2]
    start = a*x+b*y+c*h+d
    for k in range(count):
        u, v, w = src[k, 0], src[k, 1], src[k, 2]
        end = a*u+b*v+c*w+d
        if (end < 0) != (start < 0):
            t = start/(start-end)
            dst[n, 0], dst[n, 1], dst[n, 2] = x+t*(u-x), y+t*(v-y), h+t*(w-h)
            n += 1
        if end >= 0:
            dst[n, 0], dst[n, 1], dst[n, 2] = u, v, w
            n += 1
        x, y, h, start = u, v, w, end
    return n


@njit(cache=True)
def overlap(p, q, normal, gap, src, dst):
    # Orthogonal projection along p's normal. Clip the *overlap*, not the
    # whole triangle or just the distance between two triangle centres.
    d = 0
    if abs(normal[1]) > abs(normal[d]):
        d = 1
    if abs(normal[2]) > abs(normal[d]):
        d = 2
    x, y = (d+1)%3, (d+2)%3
    for i in range(3):
        h = 0.
        for k in range(3):
            h += (q[i, k]-p[0, k])*normal[k]
        src[i, 0] = q[i, x]-p[0, x]-normal[x]*h
        src[i, 1] = q[i, y]-p[0, y]-normal[y]*h
        src[i, 2] = h
    n = 3
    sign = 1 if normal[d] > 0 else -1
    for i in range(3):
        k = (i+1)%3
        a, b = sign*(p[i, y]-p[k, y]), sign*(p[k, x]-p[i, x])
        n = cut(src, dst, n, a, b, 0., a*(p[0, x]-p[i, x])+b*(p[0, y]-p[i, y]))
        src, dst = dst, src
        if n < 3:
            return 0., 0., 0., 0., 0.
    n = cut(src, dst, n, 0., 0., 1., gap)
    n = cut(dst, src, n, 0., 0., -1., gap)
    area, u, v, hmin, hmax = 0., 0., 0., gap, -gap
    for i in range(n):
        k = (i+1)%n
        area += src[i, 0]*src[k, 1]-src[i, 1]*src[k, 0]
        u += src[i, 0]
        v += src[i, 1]
        hmin, hmax = min(hmin, src[i, 2]), max(hmax, src[i, 2])
    if n < 3:
        return 0., 0., 0., 0., 0.
    u, v = u/n, v/n
    w = -(u*normal[x]+v*normal[y])/normal[d]
    return abs(.5*area/normal[d]), max(0., hmin, -hmax), p[0, 0]+(w if d == 0 else u if x == 0 else v), p[0, 1]+(w if d == 1 else u if x == 1 else v), p[0, 2]+(w if d == 2 else u if x == 2 else v)


@njit(cache=True)
def pairs(p, meta, sizes, reach, left, right, distance):
    n = len(p)
    pad = max(.015, STEP*distance**2)
    head = np.full(262144, -1, np.int32)
    box, normal = np.empty((n, 6)), np.empty((n, 3))
    cells = np.empty((n, 6), np.int32)
    total = 0
    for i in range(n):
        if sizes[i, 0] <= .01 or meta[i, 3] < 0:
            continue
        count = 1
        for d in range(3):
            a, b = (d+1)%3, (d+2)%3
            normal[i, d] = ((p[i, 1, a]-p[i, 0, a])*(p[i, 2, b]-p[i, 0, b])-
                            (p[i, 1, b]-p[i, 0, b])*(p[i, 2, a]-p[i, 0, a]))/(2*sizes[i, 0])
            box[i, d] = min(p[i, 0, d], p[i, 1, d], p[i, 2, d])
            box[i, d+3] = max(p[i, 0, d], p[i, 1, d], p[i, 2, d])
            cells[i, d] = math.floor(box[i, d]/2)
            cells[i, d+3] = math.floor((box[i, d+3]+pad)/2)
            count *= cells[i, d+3]-cells[i, d]+1
        total += count
    who, link = np.empty(total, np.int32), np.empty(total, np.int32)
    seen = np.full(n, -1, np.int32)
    src, dst = np.empty((10, 3)), np.empty((10, 3))
    out = [(0., 0., 0., 0., 0., 0., 0., 0.) for _ in range(0)]
    slot = 0
    for i in range(n):
        if sizes[i, 0] <= .01 or meta[i, 3] < 0:
            continue
        for x in range(cells[i, 0], cells[i, 3]+1):
            for y in range(cells[i, 1], cells[i, 4]+1):
                for z in range(cells[i, 2], cells[i, 5]+1):
                    h = (x*73856093 ^ y*19349663 ^ z*83492791) & 262143
                    at = head[h]
                    head[h], who[slot], link[slot] = slot, i, at
                    slot += 1
                    while at >= 0:
                        j = who[at]
                        at = link[at]
                        if i == j or seen[j] == i:
                            continue
                        seen[j] = i
                        if meta[i, 3] != meta[j, 3]:
                            continue
                        dot = normal[i, 0]*normal[j, 0]+normal[i, 1]*normal[j, 1]+normal[i, 2]*normal[j, 2]
                        if dot <= ANGLE:
                            continue
                        dist = min(distance, reach[meta[i, 0]], reach[meta[j, 0]])
                        limit = max(.015, STEP*dist*dist)
                        if (box[i, 0] > box[j, 3]+limit or box[j, 0] > box[i, 3]+limit or
                                box[i, 1] > box[j, 4]+limit or box[j, 1] > box[i, 4]+limit or
                                box[i, 2] > box[j, 5]+limit or box[j, 2] > box[i, 5]+limit):
                            continue
                        area, gap, u, v, w = overlap(p[i], p[j], normal[i], limit, src, dst)
                        if area <= .01 or gap >= limit:
                            continue
                        if left[0] <= u < right[0] and left[1] <= w < right[1]:
                            if limit > .015:
                                close = overlap(p[i], p[j], normal[i], .015, src, dst)[0]
                            else:
                                close = area
                            out.append((float(i), float(j), area, gap, u/BLOCK, w/BLOCK, v, close))
    result = np.empty((len(out), 8))
    for i in range(len(out)):
        for k in range(8):
            result[i, k] = out[i][k]
    return result

def displacement(a, b):
    # Support lines of projected outlines for 72 horizontal bearings,
    # elevation and slopes. Captures bulges between axis-aligned bounds.
    angle = np.arange(72)*(math.tau/72)
    dirs = np.concatenate([np.column_stack((np.cos(angle), np.full(len(angle), h), np.sin(angle)))
                           for h in (-1., 0., 1.)]+[np.array([[0., 1., 0.], [0., -1., 0.]])])
    dirs /= np.linalg.norm(dirs, axis=1)[:, None]
    def support(p):
        if not p.size:
            return np.zeros(len(dirs))
        p = np.unique(p.reshape(-1, 3), axis=0)
        # Bound temporary memory for large landmarks.
        return np.maximum.reduce([(v@dirs.T).max(0) for v in np.array_split(p, 1+len(p)//4096)])
    return np.abs(support(a)-support(b)), dirs


def outlines(w, out):
    rows = []
    total = 0
    for mid in np.unique(w.meshid[:w.ground]):
        if mid < 0 or mid >= len(w.mesh):
            continue
        r = w.mesh[mid]
        ids = np.flatnonzero(w.meshid[:w.ground] == mid)
        edge = r['near'][0]/434.
        if edge <= 0:
            continue
        if r['first'][0] == r['first'][1] and r['count'][0] == r['count'][1]:
            continue
        near, middle = w.points(mid, 0), w.points(mid, 1)
        delta, dirs = displacement(near, middle)
        norm = np.linalg.norm(dirs[None, :, :]/np.column_stack([w.fit[ids], np.ones(len(ids))])[:, None, :], axis=2)
        scale = np.linalg.norm(w.basis[ids, :, 0], axis=1)
        lost = (delta[None, :]/norm).max(1)*scale
        for h in (1440, 2160):
            distance = edge*scale*min(2., h/1080.)
            pixels = lost*h/(2*np.tan(np.pi/8)*distance)
            possible = distance <= w.range[ids]
            total += int(possible.sum())
            for j in np.flatnonzero((pixels > 6) & possible):
                i = ids[j]
                x, y, z = w.pos[i]
                rows.append([i, w.names[mid], x/BLOCK, z/BLOCK, y, h, distance[j], lost[j], pixels[j],
                             np.prod(np.sort(w.hi[i]-w.lo[i])[-2:])])
    with (out/'outline.csv').open('w', newline='') as file:
        writer = csv.writer(file, lineterminator='\n')
        writer.writerow('owner name u v height_m screen distance_m loss_m pixels box_m2'.split())
        writer.writerows(rows)
    print('LOD transitions', total, 'over six pixels', len(rows), flush=True)


def inspect(args):
    folder = args.inspect.parent
    if folder.name.startswith('surface'):
        from surface_checks import inspect_surface
        return inspect_surface(args.inspect, args.limit)
    mats = (folder/'materials.txt').read_text().splitlines()
    names = {int(row['owner']): row['name'] for row in csv.DictReader((folder/'places.csv').open())}
    with np.load(args.inspect) as file:
        p, u = file['pairs'], file['uv']
    print('a face mat b face mat area_m2 min_gap_m u v height_m area_inside_15mm_m2')
    for row in p[np.argsort(-p[:, 6])[:args.limit]]:
        i, j, k, l, m, n = map(int, row[:6])
        print(names[i], j, mats[k], names[l], m, mats[n], *row[6:])
    masks = uv_faults(u, np.load(folder/'median.npy'))
    print('kind owner face material u v height_m area_m2 length_m uv_span ratio px_per_m')
    for name, mask in zip(('stretch', 'density', 'collapsed', 'one_tile'), masks):
        for row in u[mask][:args.limit]:
            print(name, names[int(row[0])], int(row[1]), mats[int(row[2])], *row[3:])

def plant():
    """Inject isolated defects into independent copies of a known clean patch."""
    from surface_checks import gaps, survey, CELL, wall_checks
    from types import SimpleNamespace
    original = np.array([[[0., 0., 0.], [2., 0., 0.], [0., 0., 2.]],
                         [[2., 0., 0.], [2., 0., 2.], [0., 0., 2.]]])
    m = np.array([[12, 0, 29, 0], [12, 1, 29, 0]], 'i4')
    s = np.full((2, 5), 2., 'f4')
    lo, hi = np.zeros(2), np.full(2, TILE)
    reach = np.full(13, 300.)
    assert not len(pairs(original, m, s, reach, lo, hi, 300.))
    for i in range(10):
        p = original.copy()
        p[1] = p[0]+[.02*i, .001*i, 0.]
        risk = pairs(p, m, s, reach, lo, hi, 300.)
        assert len(risk) == 1 and risk[0, -1] > 1.5
        p[1, :, 1] += .03
        assert not len(pairs(p, m, s, reach, lo, hi, 60.))
        assert len(pairs(p, m, s, reach, lo, hi, 300.)) == 1
        p[1] = p[1, ::-1]
        assert not len(pairs(p, m, s, reach, lo, hi, 300.))
        uv = np.array([[0., 0.], [1., 0.], [0., 1.]])
        clean = np.zeros((1, 11))
        clean[0, 6:] = singular(p[0], uv)
        med = np.array([512.])
        assert not any(mask[0] for mask in uv_faults(clean, med))
        for k, scale in enumerate(([3.+i, 1.], [3.+i, 3.+i], [0., 1.], [1., 1.])):
            test = clean.copy()
            test[0, 6:] = singular(p[0]*(15+i if k == 3 else 1), uv*scale)
            assert uv_faults(test, med)[k][0]
        p = original.copy()
        p[1, 0] = [1., 0., 1.01+i*.002]
        edge = gaps(p, m, s, 0., 0., 12, 10)
        assert {8., 9.} <= {row[0] for row in edge}
        surf = np.zeros((4, 4), np.uint8)
        height = np.zeros((4, 4))
        feet = np.array([[.2, .03+i*.01, .2, 1.], [.2, -.03-i*.01, .2, 1.]])
        owners = np.array([0, 1])
        wall = np.array([[[.8, 0., 0.], [.8, 0., 2.], [.8, 4., 0.]]])
        pp = np.concatenate([original, wall, original+np.array([0., 1., 0.])])
        mm = np.concatenate([m, m[:1], m])
        ss = np.full((5, 5), 2., 'f4')
        rows, rays = survey(pp, mm, ss, 0., 0., surf, height, feet, owners, 12, 10, 1)
        assert {0., 1., 2., 4., 5., 6.} <= {r[0] for r in rows}, set(r[0] for r in rows)
        mm[:2, 0] = 3
        rows, _ = survey(pp, mm, ss, 0., 0., surf, height, feet, owners, 12, 10, 1)
        assert any(r[0] == 7 for r in rows)
        walls = np.zeros(1, trc.WALL)
        walls['a'], walls['b'], walls['half'], walls['high'] = [86.8, 0], [86.8, 434], 20, 868
        w = SimpleNamespace(c={'WALL': walls}, hi=np.full((2, 3), 2.))
        assert len(wall_checks(w, feet)) == 2
        mid = original.copy()
        mid[:, :, 0] *= .5
        assert displacement(original, mid)[0].max() > .99
    print('10/10 each: close, distance, stretch, density, no UV, single tile, open, T, hole, '
          'back from ground/roof, float, sink, road, prop, wall, outline')

def inside(p, left, right):
    c = p.mean(axis=1)
    return (c[:, 0] >= left[0]) & (c[:, 0] < right[0]) & (c[:, 2] >= left[1]) & (c[:, 2] < right[1])


def scan(w, args):
    out = args.report/f'lod{args.lod}'
    out.mkdir(exist_ok=True)
    with (out/'places.csv').open('w', newline='') as file:
        table = csv.writer(file, lineterminator='\n')
        table.writerow(['owner', 'name', 'u', 'v', 'height_m', 'mesh', 'faces'])
        for i in np.flatnonzero(w.count):
            x, y, z = w.pos[i]
            table.writerow([i, w.names[w.meshid[i]], round(x/BLOCK, 6), round(z/BLOCK, 6), round(y, 6), w.meshid[i], w.count[i]])
    (out/'materials.txt').write_text('\n'.join(w.mats)+'\n', newline='\n')
    start = time.monotonic()
    for tile in range(*args.part):
        path = out/f'{tile:03}.npz'
        if path.exists() and not args.redo:
            continue
        left, right, (p, meta, size) = w.tile(tile, max(.015, STEP*args.distance**2)+.001)
        hits = pairs(p, meta, size, w.range, left, right, args.distance)
        a, b = (meta[k.astype(int), :3] for k in hits[:, :2].T)
        owned = inside(p, left, right)
        use = owned & (size[:, 4] >= 0)
        uv = np.column_stack([meta[use, :3], p[use].mean(1)[:, [0, 2, 1]]/[BLOCK, BLOCK, 1], size[use]]).astype('f4')
        order = uv[:, 10].argsort()
        uv = uv[order]
        # Each tile stands on its own. An interrupted run never looks complete.
        tmp = path.with_suffix('.part')
        with tmp.open('wb') as f:
            np.savez(f, faces=owned.sum(), pairs=np.column_stack([a, b, hits[:, 2:]]), uv=uv, distance=args.distance)
        tmp.replace(path)
        if tile % 8 == 0 or tile == args.part[1]-1:
            print(tile, int(owned.sum()), len(hits), len(uv), round(time.monotonic()-start, 2), flush=True)


def uv_faults(u, median):
    _, length, span, ratio, density = u[:, 6:].T
    base = median[u[:, 2].astype(int)]
    return ((ratio > 2.5), (density > 0) & ((density > 2*base) | (density < .5*base)),
            density == 0, (length > 20) & (span <= math.sqrt(2)+.001))


def summarize(args):
    out = args.report/f'lod{args.lod}'
    mats = (out/'materials.txt').read_text().splitlines()
    files = sorted(out.glob('[0-9][0-9][0-9].npz'))
    samples = [[] for _ in mats]
    faces = mapped = close = far = 0
    distances = set()
    for path in files:
        with np.load(path) as f:
            faces += int(f['faces'])
            distances.add(float(f['distance']))
            p, u = f['pairs'], f['uv']
            near = int((p[:, -1] > .01).sum())
            close += near
            far += len(p)-near
            mapped += len(u)
            valid = u[:, 10] > 0
            m = u[valid, 2].astype(int)
            d = u[valid, 10]
            order = np.argsort(m, kind='stable')
            for i, group in enumerate(np.split(d[order], np.cumsum(np.bincount(m, minlength=len(mats)))[:-1])):
                if len(group):
                    samples[i].append(group)
    median = np.array([np.median(np.concatenate(x)) if x else 0. for x in samples])
    del samples
    np.save(out/'median.npy', median)
    counts = np.zeros((len(mats), 5), int)
    by_pair = np.zeros((2, len(mats), len(mats)), int)
    for path in files:
        with np.load(path) as f:
            p, u = f['pairs'], f['uv']
            np.add.at(by_pair, ((p[:, -1] <= .01).astype(int), np.minimum(p[:, 2], p[:, 5]).astype(int),
                                np.maximum(p[:, 2], p[:, 5]).astype(int)), 1)
            for col, mask in enumerate((np.ones(len(u), bool), *uv_faults(u, median))):
                counts[:, col] += np.bincount(u[mask, 2].astype(int), minlength=len(mats))
    with (out/'counts.csv').open('w', newline='') as f:
        w = csv.writer(f, lineterminator='\n')
        w.writerow(['name', 'median_px_m', 'textured', 'stretch', 'density', 'no_uv', 'one_tile'])
        for i, row in enumerate(counts):
            w.writerow([mats[i], median[i], *row])
    with (out/'pairs.csv').open('w', newline='') as f:
        w = csv.writer(f, lineterminator='\n')
        w.writerow(['a', 'b', 'close', 'distance_only'])
        for i, j in zip(*np.nonzero(by_pair.sum(0))):
            w.writerow([mats[i], mats[j], *by_pair[:, i, j]])
    print(out, len(files), 'tiles', distances, 'm', faces, 'triangles, close', close, 'distance only', far,
          'mapped/stretch/density/no_uv/one_tile', counts.sum(0), flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('bank', type=Path, nargs='?')
    parser.add_argument('report', type=Path, nargs='?')
    parser.add_argument('--lod', type=int, choices=(0, 1, 2), default=0)
    parser.add_argument('--part', nargs=2, type=int, default=(0, 256))
    parser.add_argument('--distance', type=float, default=300.)
    parser.add_argument('--redo', action='store_true')
    parser.add_argument('--summarize', action='store_true')
    parser.add_argument('--plant', action='store_true')
    parser.add_argument('--assets', type=Path)
    parser.add_argument('--inspect', type=Path)
    parser.add_argument('--limit', type=int, default=10)
    parser.add_argument('--outline', action='store_true')
    parser.add_argument('--surface', action='store_true')
    parser.add_argument('--surface-counts', action='store_true')
    parser.add_argument('--stride', type=int, default=8)
    parser.add_argument('--grounds', action='store_true')
    parser.add_argument('--plan', type=Path)
    parser.add_argument('--fittings', action='store_true')
    args = parser.parse_args()
    if args.surface_counts:
        from surface_checks import surface_counts
        return surface_counts(args.report/f'surface{args.lod}')
    if args.inspect:
        return inspect(args)
    if args.plant:
        return plant()
    args.report.mkdir(exist_ok=True, parents=True)
    if args.grounds:
        from path_checks import audit
        return audit(args)
    if args.summarize:
        return summarize(args)
    w = World(args.bank, args.lod, args.assets)
    if args.fittings:
        from fitting_checks import fittings
        return fittings(w, args.report)
    if args.surface:
        from surface_checks import surfaces
        return surfaces(w, args)
    if args.outline:
        return outlines(w, args.report)
    scan(w, args)


if __name__ == '__main__':
    main()

