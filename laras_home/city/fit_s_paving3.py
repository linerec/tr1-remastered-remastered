"""run.py fit_s_paving3 OLD NEW. Six street sheets, stone courses, vehicle crossings
and wear on the actual street meshes. No city.tex layers or new material IDs.
"""
from collections import Counter
import os
from pathlib import Path
import shutil
import struct
import sys

import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage as ndi
from scipy.spatial import cKDTree
import shapely as sh

import addcar
import art
import kerb_drop
from fit_s_ground import Deck, Town, left, rect, unit, xz
from fit_s_shops2 import _bc7_mode6_level
from pack import CHNK, MESH, THING, FACADE, Solid, VERTEX
import traffic

M, S = 434., 1024.
B = M/S
N = 960                         # 32 px wrap apron inside the clamped street array


def grain(rng, pitch):
    a = rng.standard_normal((pitch, pitch), dtype=np.float32)
    if pitch < N:
        a = ndi.zoom(a, N/pitch, order=1, mode='grid-wrap', grid_mode=True)
    return (a-a.mean())/a.std()


def sat(a):
    return np.clip(a, 0., 1.)


def fissure(draw, rng, a, b, width, depth=0):
    """Split at a displaced midpoint. The occasional short fork dies inside the stone."""
    d = b-a
    if d@d < 16 or depth == 8:
        draw.line([tuple(a), tuple(b)], fill=int(rng.integers(135, 256)), width=width)
        return
    mid = (a+b)*.5 + left(d)*rng.uniform(-.165, .165)
    if depth == 2 and rng.random() < .28:
        fissure(draw, rng, mid, mid+.51*left(d)+.20*d, 1, depth+1)
    fissure(draw, rng, a, mid, width, depth+1)
    fissure(draw, rng, mid, b, width, depth+1)


def flags(kind):
    """Ten 60 cm courses. Integral 15 cm units, no cut slivers across the wrap.
    The shorter block repeat is 4 m square and uses 20 x 10 cm concrete bricks.
    """
    rng = np.random.default_rng(1278+kind)
    york, block = kind == 1, kind == 2
    rows, step = (40, 48) if block else (10, 24)
    dy = N//rows
    y, x = np.indices((N, N), dtype=np.float32)+.5
    cuts = Image.new('L', (N, N))
    draw = ImageDraw.Draw(cuts)
    tone, temp, dx, fall, dip, patch = np.zeros((6, N, N), np.float32)
    choices = [1] if block else ([3, 4, 5, 6, 7] if york else [4, 5, 6])
    # Council flags cannot fill a seven-unit remainder (1.05 metres).
    fill = {0}
    for size in range(1, N//step+1):
        if any(size-w in fill for w in choices):
            fill.add(size)
    for j in range(rows):
        u = 0
        while u < N:
            n = int(rng.choice([w for w in choices if (N-u)//step-w in fill]))
            w = n*step
            v = j*dy
            sl = np.s_[v:v+dy, u:u+w]
            dx[sl] = np.minimum(x[sl]-u, u+w-x[sl])
            style = rng.random()
            tone[sl] = rng.uniform(-9, 9) if not york else rng.uniform(-11, 11)
            temp[sl] = rng.uniform(-1, 1)*(4 if york else 3)
            fall[sl] = rng.uniform(-1.1, 1.1) + (x[sl]-u-w/2)*rng.uniform(-.035, .035)
            if style < .065:
                tone[sl] += 17
                temp[sl] -= 3
            elif style < .16:
                dip[sl] = 1.
                fall[sl] -= 10.
            elif style < .265 and not block:
                a = np.array([u+rng.uniform(.05, .95)*w, v])
                b = np.array([u+rng.uniform(.08, .92)*w, v+dy])
                fissure(draw, rng, a, b, rng.choice([1, 1, 2]).item())
            elif style < .28 and not block:
                patch[sl] = 1.
            u += w
    fine, rough, mid = [grain(rng, i) for i in (N, 285, 63)]
    wide, dirt, wash = [grain(rng, i) for i in (11, 29, 5)]
    edge = np.minimum(dx, dy/2-abs(y % dy-dy/2))
    # Eroded arrises, open gritty joints and isolated deeper chips.
    gap = edge - .15*fine - .28*rough - np.maximum(0., mid-1.05)*(2.6 if york else 1.7)
    joint = sat(1.55-gap)
    bevel = sat(1.-gap/(3.4 if york else 2.6))
    cracks = ndi.gaussian_filter(np.asarray(cuts, np.float32)/255., .48, mode='wrap')
    damp = dip*sat(1.12-edge/12+.16*mid)
    salt = sat(.70*wide+.42*dirt-1.05)
    moss = sat(.38*dirt+.55*wide+.18*rough-.25)*sat(1.7-edge*.36)
    value = (145 if not york else 139)+tone+fine*8+rough*5+mid*3+dirt*4+wide*4+wash*3
    value += 6*salt-22*damp-10*dip-24*sat(-wide*.65-dirt*.45-1.)
    value += 5*bevel-12*bevel**2
    value = value*(1.-patch)+(90+fine*13+mid*5+wide*7)*patch
    value = value*(1.-joint)+(69+15*rough+13*mid+9*fine)*joint
    value *= (1.-.59*cracks)*(1.-.38*moss)
    rgb = np.stack([value+5+temp, value+4*moss, value-8-temp-14*moss], -1)
    height = fall - 5*joint - 3*bevel - 3*cracks + .24*fine + .43*rough + mid*(1.4 if york else .55)
    height = ndi.gaussian_filter(height, .65, mode='wrap')
    ao = sat(.979-.28*joint-.15*bevel-.12*damp-.09*patch-.19*cracks)
    colour = np.dstack([rgb/255., ao])
    yield colour
    if not block:
        slope = [(np.roll(height, 1, k)-np.roll(height, -1, k))*.055 for k in (1, 0)]
        yield np.dstack([.5+.5*slope[0], .5+.5*slope[1], sat(.85+.05*mid-.23*damp-.15*patch), ao])


def bitumen():
    """Fourteen metres of aggregate, fretting, irregular old fills and repaired cracks.
    RGB is a multiplier in linear light. Alpha distinguishes polished tar from grit.
    """
    rng = np.random.default_rng(315)
    fine, chips, tight, mid, wide, stain = [grain(rng, i) for i in (N, 460, 152, 48, 15, 7)]
    cuts = Image.new('L', (N, N))
    draw = ImageDraw.Draw(cuts)
    y, x = np.indices((N, N), dtype=np.float32)
    fill, rim = np.zeros((2, N, N), np.float32)
    for i in range(21):
        a = rng.uniform(55, N-55, 2)
        b = np.clip(a+rng.normal(0, 89, 2), 26, N-26)
        fissure(draw, rng, a, b, int(rng.choice([1, 1, 2, 3])))
        if i < 8:
            u, v = (x-a[0]), (y-a[1])
            d = np.hypot(u+v*rng.uniform(-.7, .7), v*rng.uniform(.65, 2.1))
            d += .9*chips+1.25*tight+3.4*mid+4.6*wide-rng.uniform(12, 36)
            fill = np.maximum(fill, sat(.6-d*.27)*rng.uniform(.13, .33))
            rim = np.maximum(rim, sat(1.3-abs(d)*.46)*sat(.64+.52*mid))
    seal = sat(np.asarray(cuts, np.float32)/255.+.42*rim)
    dust = sat(.47*wide+.5*mid+.16*tight-.85)
    holes = sat(.6*stain+.50*wide+.12*tight-1.05)
    value = 1.+.09*fine+.096*chips+.068*tight+.046*mid+.053*wide+.06*stain
    value *= 1.-.46*seal-fill-.19*holes+.087*dust
    return np.dstack([.49*value+.023*dust, .49*value, .49*value-.031*dust,
                      sat(.84-.52*seal-.44*fill-.28*holes+.05*mid)])


def sheets(old, new):
    with (old/'street.tex').open('rb') as src:
        h = list(struct.unpack('<8I', src.read(32)))
        if h[:2] != [0x54525453, 1024] or h[3:5] != [2, 11] or h[2]+6 > 192:
            raise ValueError('unexpected street.tex')
        levels = [[] for _ in range(11)]
        for kind in range(4):
            for pic in flags(kind) if kind < 3 else (bitumen(),):
                # Independent alpha (occlusion or roughness), not coverage. Downsample
                # in linear light, including the periodic margin on every side.
                q = np.pad(sat(pic), ((32, 32), (32, 32), (0, 0)), mode='wrap')
                if kind < 3:
                    q[:, :, :3] = np.where(q[:, :, :3] <= .04045, q[:, :, :3]/12.92,
                                            ((q[:, :, :3]+.055)/1.055)**2.4)
                for m in range(11):
                    data = q.copy()
                    data[:, :, :3] = np.where(q[:, :, :3] <= .0031308, q[:, :, :3]*12.92,
                                               1.055*q[:, :, :3]**(1/2.4)-.055)
                    levels[m].append(_bc7_mode6_level(np.rint(data*255).astype(np.uint8)))
                    if len(q)>1:
                        k = len(q)//2
                        q = q.reshape(k, 2, k, 2, 4).mean((1, 3))
                print('sheet', len(levels[0]), 'linear mean', q.ravel().round(4), flush=True)
        first = h[2]
        h[2] += 6
        tmp = new/'street.tex.new'
        with tmp.open('wb') as out:
            out.write(struct.pack('<8I', *h))
            for m, extra in enumerate(levels):
                size = max(1, 256 >> m)**2*16
                for _ in range(first):
                    out.write(src.read(size))
                for layer in extra:
                    assert len(layer) == size
                    out.write(layer)
            shutil.copyfileobj(src, out)
        os.replace(tmp, new/'street.tex')
    return first


class Streets:
    land = Town.land
    code = Town.code
    stamp = Town.stamp
    lay = Town.lay

    def __init__(self, old, first):
        self.head, self.order, sec = addcar.load(str(old/'city.trc'))
        self.sec = sec
        self.stats = Counter()
        self.rng = np.random.default_rng(359)
        self.mat = {n: i for i, n in enumerate(sec[b'MATS'].decode().split('\0'))}
        mt = np.frombuffer(sec[b'MTAB'], '<f4').reshape(-1, 8).copy()
        # Negative depth on the single flag picture is the street array base.
        # No dependency on which other worker appended sheets before this pass.
        mt[self.mat['paving'], 3] = -first
        sec[b'MTAB'] = mt.tobytes()
        self.mesh = np.frombuffer(sec[b'MESH'], MESH).copy()
        self.chunk = np.frombuffer(sec[b'CHNK'], CHNK)
        self.th = np.frombuffer(sec[b'THNG'], THING).copy()
        pn = sec[b'PNAM'].decode().split('\0')
        self.names = np.array([pn[i] if 0 <= i < len(pn) else '' for i in self.th['mesh'].astype(int)-self.head[3]])
        self.v = np.frombuffer(sec[b'VERT'], VERTEX).copy()
        self.t = np.frombuffer(sec[b'INDX'], '<u4')
        self.h = np.frombuffer(sec[b'HGHT'], '<i2').reshape(1025, -1)
        self.face = np.frombuffer(sec[b'SURF'], 'u1').reshape(2048, -1)
        self.lanes = np.frombuffer(sec[b'TLAN'], traffic.LANE)
        self.points = np.frombuffer(sec[b'TPNT'], traffic.POINT)
        self.solids = [Solid(*divmod(k, self.head[1]//self.head[2])) for k in range(len(self.chunk))]
        self.overlay, self.plats = [], []
        self.grass = None

        # Only active street triangles, in absolute vertex numbers even for
        # meshes with base zero. No intermediate copies of unused corners.
        self.chunks = []
        tags = [self.mat[n] for n in ('paving', 'asphalt', 'setts', 'kerb', 'cobbles', 'yorkstone',
                                      'ground_edge', 'street_marks_0', 'street_marks_1')]
        tris, where = [], []
        for k, c in enumerate(self.chunk):
            m = self.mesh[c['mesh']]
            f, n = int(m['first'][0]), int(m['count'][0])
            q = self.t[f:f+n].reshape(-1, 3)+m['base']
            sel = np.flatnonzero(np.isin(self.v['m'][q[:, 0]], tags))
            tris.append(q[sel])
            where.append(np.full(len(sel), k))
            self.chunks.append((f, n, sel))
        self.tri, self.owner = np.concatenate(tris), np.concatenate(where)
        self.centres = np.array([s.centre for s in self.solids])
        self.p = self.v['p'][self.tri]*2.+self.centres[self.owner][:, None]
        self.keep = np.ones(len(self.tri), bool)
        w = self.v[self.tri[:, 0]]
        self.up = w['n'][:, 1] > 107
        self.base = self.up & (w['uv'][:, 1] == 0)
        self.m = w['m']
        self.road = self.base & self.is_mat('asphalt')
        self.tar = Deck(self.p[self.road])
        self.foot = self.base & self.is_mat('paving')
        self.pave = Deck(self.p[self.foot])
        # Verge edging has its own taller UV tag. Only the carriageway faces
        # define a landing or the dirty line at the foot of the kerb.
        face = self.is_mat('kerb') & (w['n'][:, 1] == 0) & (w['uv'][:, 1] < 36000)
        tri = self.p[face][:, :, ::2]/S
        a = tri[:, 0]
        b = np.where((a != tri[:, 1]).any(1)[:, None], tri[:, 1], tri[:, 2])
        pair = np.stack([a, b], axis=1)
        swap = (a[:, 0]*1024+a[:, 1]) > (b[:, 0]*1024+b[:, 1])
        pair[swap] = pair[swap, ::-1]
        self.edges = np.unique(pair[np.linalg.norm(a-b, axis=1)>.001], axis=0)
        self.runs = sh.get_parts(sh.line_merge(sh.multilinestrings(self.edges)))
        self.lines = sh.STRtree(self.runs)
        # Midpoints at 8 cm intervals give a cheap smooth distance along fillets.
        self.kerb = cKDTree(sh.get_coordinates(sh.segmentize(sh.linestrings(self.edges), .034)))
        print('running kerb metres', round(sh.length(self.runs).sum()/B), flush=True)

    def is_mat(self, name):
        return self.m == self.mat[name]

    def things(self, prefixes):
        keep = np.array([n.startswith(prefixes) for n in self.names])
        return self.th[keep & (self.th['far'] > 0)]

    def drives(self):
        """Let down only straight uninterrupted kerbs facing a real vehicle door.
        Keep the original crossing flanks, pavement furniture and landings clear.
        """
        g = self.things(('obj2_garage_', 'obj2_yard_gate', 'obj2_shutter_'))
        blockers = self.things(('lamp_', 'bus_stop', 'post_box', 'signpost', 'tree_', 'bollard'))
        obstacles = cKDTree(blockers['p'][:, ::2]/S)
        old = self.is_mat('kerb') & self.up
        pt = self.p[old].reshape(-1, 3)
        low = cKDTree(pt[pt[:, 1]-self.land(pt[:, ::2]/S) < -17][:, ::2]/S)
        self.stats['existing low kerb samples'] = low.n
        landings = []
        for t in g:
            q = t['p'][::2]/S
            line = self.runs[self.lines.nearest(sh.Point(q))]
            z = line.project(sh.Point(q))
            c = np.array(line.interpolate(z).coords[0])
            d = q-c
            if not .79 < np.linalg.norm(d) < 3.15:
                continue
            n = unit(d)
            theta = t['yaw']*(2*np.pi/65536)
            if n@[-np.sin(theta), np.cos(theta)] < .90 or abs(t['p'][1]-self.land(q[None])[0]) > 62:
                continue
            if min(z, line.length-z) < 1.1 or low.query(c)[0]<1.18 or obstacles.query(c+.35*n)[0]<.98:
                continue
            if any(np.linalg.norm(c-h.c)<2.13 for h in landings):
                continue
            across = np.array([-1., -.55, 0, .55, 1.])[:, None]*left(n)
            if sh.distance(sh.points(c+across), line).max()>.045:
                continue
            apron = sh.points(c+across*.82+.36*n)
            if sh.distance(apron, self.pave.shape[self.pave.index.nearest(apron)]).max()>.04:
                continue
            if not ((self.code(c+across-.21*n)&15) == 8).all():
                continue
            L = kerb_drop.Landing(line, c, n, .59, .47, 0)
            landings.append(L)
        self.stats['new vehicle crossings'] = len(landings)
        if not landings:
            return
        print('first drive', landings[0].c, flush=True)
        # Use the same physical slopes and collision strips as pedestrian crossings.
        soup = kerb_drop.Soup.__new__(kerb_drop.Soup)
        soup.t, soup.v, soup.chunk = self, self.v[self.tri], self.owner
        soup.src, soup.p = np.arange(len(self.tri)), self.p
        soup.gone, soup.new, soup.centre = ~self.keep, [], self.centres
        self.plats = kerb_drop.lower(self, soup, landings)
        soup.back()

    def traffic(self):
        rng = self.rng
        seats, repairs, end, seen = [], [], [], []
        for l in self.lanes:
            p = xz(self.points[l['first']:][:l['count']])
            if len(p)<2 or l['flags'] & 192:
                continue
            line = sh.LineString(p)
            if l['kind']:
                # Follow the turning traffic too. Use just one well-used sweep
                # at a fork so there is no mat of intersecting wheel ribbons.
                if l['kind'] not in (1, 2) or line.length<.55 or l['kind']==1 and rng.random()>.34:
                    continue
                q = sh.get_coordinates(line.simplify(.042))
                for a, b in zip(q, q[1:]):
                    if np.linalg.norm(b-a)<.10 or self.code((a+b)*.5)&15 != 8:
                        continue
                    tip = unit(b-a)*.013
                    self.stamp(rect(a-tip, b+tip, 1.16), 'asphalt', lift=2, tile=4)
                    self.stats['bend segments'] += 1
                continue
            if l['control'] or l['ncross']:
                end.append(p[-1])
            if line.length < 4.5:
                continue
            # Each resurfacing gang owns a run of carriageway including the other lane.
            dist = rng.uniform(1.8, 9.)
            while dist < line.length-1.:
                c = np.array(line.interpolate(dist).coords[0])
                d = unit(np.array(line.interpolate(dist+.3).coords[0])-line.interpolate(dist-.3).coords[0])
                if self.code(c)&15 == 8:
                    if not any((c-a)@(c-a)<9. for a in seen[-25:]):
                        along = rng.random()<.6
                        axis = d if along else left(d)
                        q = c+left(d)*rng.uniform(-.94, .94)
                        length = rng.uniform(1.3, 4.7) if along else rng.uniform(1.6, 3.4)
                        width = rng.uniform(.32, .97)
                        repairs.append(rect(q-axis*length*B*.5, q+axis*length*B*.5, width*B))
                        seen.append(c)
                    if l['left']<0 and rng.random()<.4:
                        seats.append((c, d))
                dist += rng.uniform(6., 15.)
        if repairs:
            # Stay clear of all earlier covers, trench repairs and road paint.
            obstacles = []
            for c in self.chunk:
                m = self.mesh[c['mesh']]
                q = self.t[m['first'][0]:][:m['count'][0]].reshape(-1, 3)+m['base']
                v = self.v[q[:, 0]]
                pick = np.isin(v['m'], [self.mat['paintline'], self.mat['steel']])
                obstacles.append((self.v['p'][q[pick]][:, :, ::2]*2.+self.centres[len(obstacles), ::2])/S)
            uv = self.v['uv'][self.tri, 1].mean(1)*16./65535.-8.
            obstacles.append(self.p[self.is_mat('asphalt') & (abs(uv)<1.)][:, :, ::2]/S)
            tree = sh.STRtree(sh.polygons(np.concatenate(obstacles)))
            for r in repairs:
                if tree.query(sh.Polygon(r), 'dwithin', distance=.025).size:
                    continue
                self.stamp(r, 'asphalt', lift=4, tile=3)
                self.stats['new trench cuts'] += 1
        self.lay()
        self.stop = cKDTree(np.array(end).reshape(-1, 2))
        # Sample each signed plane on the deck and the wheel ribbons alike.
        # Far from its two straight ends the age of the tar is constant.
        gangs = []
        for c, d in seats:
            if all(np.linalg.norm(c-a)>16. for a, _ in gangs):
                gangs.append((c, d))
        self.stats['resurfaced lengths'] = len(gangs)
        self.c, self.d = [np.asarray(q) for q in zip(*gangs)]
        self.gangs = cKDTree(self.c)


    def places(self):
        f = np.frombuffer(self.sec[b'FACD'], FACADE)
        w = f['o'][:, ::2].astype(float)/S
        seg = np.stack([w, w+f['along']*f['cols'][:, None]*f['cell'][:, :1]/S], 1)
        self.walls = cKDTree(sh.get_coordinates(sh.segmentize(sh.linestrings(seg), .105)))
        hotspots = self.things(('shops2_pub_sign_', 'shops2_pub_slate_', 'bus_stop', 'nod_bus_stop', 'cinema.'))
        self.busy = cKDTree(hotspots['p'][:, ::2]/S)
        self.stats['gum sites'] = len(hotspots)
        poles = self.things(('lamp_', 'bus_stop', 'post_box', 'signpost'))
        self.poles = cKDTree(poles['p'][:, ::2]/S)
        # Keep the original deck intact. Clipped dirt at a lamp foot sits one
        # vertex step above it, avoiding T-junction cracks along long triangles.
        sites = poles['p'][:, ::2]/S
        a, b = self.pave.index.query(sh.points(sites), 'dwithin', distance=.15)
        i = np.flatnonzero(self.foot)[b]
        select = self.keep[i]
        i, a = i[select], a[select]
        if len(i):
            tri, first = np.unique(i, return_index=True)
            at = sites[a[first]]*S
            w = self.v[self.tri[tri]]
            q = np.concatenate([self.p[tri], w['uv'].astype(float), w['ao'][:, :, None].astype(float)], 2)
            owner = np.arange(len(q))
            for col, axis in zip((0, 2), np.eye(2)):
                q[:, :, col] -= (at[owner]@axis)[:, None]
                for t in (-146., 0., 146.):
                    q, owner = kerb_drop.cut(q, owner, axis, t)
                inside = abs(q[:, :, col].mean(1)) < 146.
                q, owner = q[inside], owner[inside]
                q[:, :, col] += (at[owner]@axis)[:, None]
            q[:, :, 1] += 2.
            chunks = self.owner[tri[owner]]
            for k in np.unique(chunks):
                pick = chunks == k
                s = self.solids[k]
                v = w[owner[pick]].copy()
                v['p'] = np.rint((q[pick, :, :3]-s.centre)/2.)
                t = np.arange(v.size).reshape(-1, 3)
                d = np.diff(v['p'][:, :, ::2].astype(float), axis=1)
                t = t[d[:, 0, 0]*d[:, 1, 1] != d[:, 0, 1]*d[:, 1, 0]]
                s.rows.append(v.ravel())
                s.tris.append(t+s.n)
                s.n += v.size
            self.stats['pole feet'] = len(np.unique(a))

        # The old shopping streets keep stone. Use the boundary of the actual
        # cobbled paths, not the sett gutters present on every modern street.
        stone = self.base & (self.is_mat('cobbles') | (self.is_mat('setts') &
                            (self.v['ao'][self.tri[:, 0]] > 205)))
        self.old = cKDTree(sh.get_coordinates(sh.segmentize(sh.polygons(self.p[stone][:, :, ::2]/S), .35)))

    def attributes(self, w, k, wheel):
        def write(mask, u, v):
            w['uv'][mask] = np.rint(np.clip(np.column_stack([u, v])/16+.5, 0., 1.)*65535)

        x = (w['p'][:, ::2]*2.+self.centres[k, ::2])/S
        m = w['m']
        top = w['n'][:, 1]>107
        uv = w['uv']*16./65535-8.
        feet = (m == self.mat['paving']) & top & (uv[:, 1]<-7.9)
        if feet.any():
            xy = x[feet]
            # Signed distance to the change of material, a clean threshold
            # across triangles. The quay and old town retain their stone.
            u, v = xy.T
            quay = np.maximum.reduce([184-u, u-314, abs(v+.305*(u-270)-244)-11])
            old = np.minimum(self.old.query(xy)[0]-3., quay)
            modern = np.minimum(np.maximum(403-u, 282-v), np.maximum(184-v, u-104))
            bed = np.where(old<0, -3+old, np.where(modern<0, 3-modern,
                          np.clip(3-modern, 0, 3)-np.clip(3-old, 0, 3)))
            dist = self.kerb.query(xy)[0]/B
            write(feet, np.clip(bed, -7., 7.), -7.35+.42*np.minimum(dist, 9.))
            wall = self.walls.query(xy)[0]/B
            pole = self.poles.query(xy)[0]/B
            occlusion = 34*sat(1.-wall/.54)+99*sat(1.-pole/.37)
            busy = sat((4.-self.busy.query(xy)[0])/2.8)
            w['ao'][feet] = np.rint(255-np.minimum(105, occlusion+18*busy))
            self.stats['footway corners'] += len(xy)
        asphalt = (m == self.mat['asphalt']) & top
        base = asphalt & (uv[:, 1]<-7.9)
        # tag=4 spans [1,3]. Its low edge and the top of a patch coincide,
        # so distinguish the two by triangle before changing a corner.
        wheel &= asphalt
        at = base | wheel
        if at.any():
            xy = x[at]
            _, near = self.gangs.query(xy)
            q = xy-self.c[near]
            d = self.d[near]
            age = np.maximum(abs((d*q).sum(1))-4.6, abs((left(d)*q).sum(1))-5.6)
            edge = self.kerb.query(xy)[0]/B
            write(at, np.clip(age, -7, 7), np.where(base[at], -7.3+.53*np.minimum(10., edge), uv[at, 1]))
            w['ao'][at] = np.rint(255-24*sat(1.-self.stop.query(xy)[0]/4.))
        kerb = (m==self.mat['kerb']) & (abs(uv[:, 1])<.01)
        if kerb.any():
            write(kerb, uv[kerb, 0], np.minimum(.45, self.kerb.query(x[kerb])[0]/B))
        drain = (m==self.mat['setts']) & (w['ao']==191) & top
        if drain.any():
            pt = sh.points(x[drain])
            line = self.runs[self.lines.nearest(pt)]
            along = sh.line_locate_point(line, pt)/B
            write(drain, (along % 512.)/32.-8., -6.+np.minimum(1., sh.distance(pt, line)/B))

    def save(self, new):
        vs, ix = [self.v], [self.t]
        nv, ni = len(self.v), len(self.t)
        cursor = 0
        for k, (c, s, (f, n, sel)) in enumerate(zip(self.chunk, self.solids, self.chunks)):
            m = self.mesh[c['mesh']]
            ok = np.ones(n//3, bool)
            ok[sel] = self.keep[cursor:cursor+len(sel)]
            cursor += len(sel)
            old = self.t[f:f+n].reshape(-1, 3)[ok]
            def flag_wheels(v, index):
                tri = index.reshape(-1, 3)
                tag = v['uv'][tri, 1].mean(1)*16./65535.-8.
                wheel = np.zeros(len(v), bool)
                wheel[tri[(tag>1.) & (tag<3.1)]] = True
                return wheel

            used, inv = np.unique(old, return_inverse=True)
            used += m['base']
            w = self.v[used]
            self.attributes(w, k, flag_wheels(w, inv))
            self.v[used] = w
            if not s.rows and ok.all():
                continue
            if s.rows:
                v, index = s.arrays()
                used, inv = np.unique(index, return_inverse=True)
                v = v[used]
                self.attributes(v, k, flag_wheels(v, inv))
                vs.append(v)
                old = np.r_[old.ravel(), inv.reshape(-1).astype('<u4')+np.uint32(nv-int(m['base']))]
                nv += len(v)
            more = old.ravel().astype('<u4')
            ix.append(more)
            assert not len(more) or int(more.max())+int(m['base']) < nv
            m['first'], m['count'] = ni, len(more)
            ni += len(more)
        self.sec[b'MESH'] = self.mesh.tobytes()
        self.sec[b'THNG'] = self.th.tobytes()
        for tag, arrays in ((b'VERT', vs), (b'INDX', ix)):
            self.sec[tag] = b''.join(memoryview(v).cast('B') for v in arrays)
        if self.plats:
            row = np.dtype([('f', '<f4', 8), ('surface', '<u4'), ('pad', '<u4', 3)])
            a = np.zeros(len(self.plats), row)
            q = np.asarray(self.plats)
            a['f'], a['surface'], a['pad'] = q[:, :8], q[:, 8], q[:, 9:]
            s = self.sec
            cut = len(s[b'PLAT'])-48*(int(np.frombuffer(s[b'SHIP'], '<u4')[0]) if b'SHIP' in s else 0)
            s[b'PLAT'] = s[b'PLAT'][:cut]+a.tobytes()+s[b'PLAT'][cut:]
        addcar.save(str(new/'city.trc'), self.head, self.order, self.sec)
        print('added vertices', nv-len(self.v), 'indices appended', ni-len(self.t), 'platforms', len(self.plats))
        print(self.stats)


if __name__ == '__main__':
    old, new = map(Path, sys.argv[1:])
    if old.resolve() == new.resolve():
        raise ValueError('distinct input and output required')
    new.mkdir(parents=True, exist_ok=True)
    streets = Streets(old, sheets(old, new))
    streets.drives()
    streets.traffic()
    streets.places()
    streets.save(new)

