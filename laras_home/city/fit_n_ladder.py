"""run.py fit_n_ladder OLD NEW. Furniture, grips and body clearance in the same frame."""
from collections import Counter, defaultdict
from math import cos, sin, pi, ceil
from pathlib import Path
import sys

import numpy as np
from scipy.spatial import cKDTree
import bodies
import fit_b_shore as h
import fit_s_things as ft
from kit import Kit, M, rgb
from fit_b_shore import CHNK, MESH, VERTEX

Y = np.array([0., 1., 0.])
OAK = ('wood', rgb(153, 128, 98))
WHITE = ('paint', rgb(241, 235, 212))
IRON = ('metal', rgb(64, 70, 67))
BRASS = ('metal', rgb(184, 145, 72))
RED = ('paint', rgb(202, 52, 36))
WIDTH, PITCH, HANDLE = .43, .275, 1.
ROUTE = 32
STEEL, WOOD = bodies.MATTER['steel'], bodies.MATTER['wood']


# Measured offsets in the wall frame (out, along). Stay on the same
# facade and carry every mesh section, landing and grip together.
# Keys are the foot in hundredths of a block, before the refit.
SET_OUT = {
    # Trellises and irons underneath projecting roof walks.
    (74.05, 12.69): (0, -420), (173.41, 19.31): (0, -420),
    (131.18, 74.38): (40, 660), (290.32, 105.11): (40, 660),
    (132.36, 210.65): (0, -360), (21.52, 342.23): (0, -360),
    (172.52, 381.75): (0, -1500), (176.87, 382.08): (0, -360),
    (215.91, 394.13): (0, 660), (253.98, 408.29): (0, -1060),
    (245.03, 410.33): (360, 0), (248.70, 409.99): (360, 0),
    (236.66, 118.86): (400, 0), (152.72, 417.22): (400, 0),
    (235.93, 424.30): (180, -1500), (12.69, 429.81): (40, 660),
    (73.56, 472.32): (280, 240), (67.36, 490.09): (0, 660),
    (63.91, 499.31): (0, -360),
    # Clear the gate pier and the second ladder on the timber frame.
    (69.30, 263.80): (280, 300), (212.81, 311.54): (-112, 840),
    # Balcony nosings and the ladder buried in the next roof.
    (32.40, 20.29): (220, 900), (220.01, 41.64): (0, 660),
    (290.13, 55.18): (0, 660), (124.98, 73.92): (1560, 0),
    (374.05, 267.89): (40, 2220),
}

# Irons that belong to a larger prop or to the masonry itself.
BUILT_IN = {
    (191., 239.54): ('quay_dq_fish2_0', 0, 1020),
    (206.38, 236.89): ('quay_dq_chain1_1', 300, -85),
    (216.95, 234.68): ('', 100, 0),
}

# Small grates at the screen, sluice and drain. The post ladders
# above steep pitches need the high edge of the roof under both feet.
STEPS = {(329.20, 229.90): 26, (485.01, 381.07): 0, (258., 242.78): 8, (191., 239.54): 0,
         (206.38, 236.89): 0,
         (209.49, 328.86): 75, (221.75, 390.80): 148}
DECKS = {(20.44, 261.93), (213.05, 177.27), (310.15, 298.26),
         (28.78, 262.28), (485.01, 381.07), (191., 239.54), (206.38, 236.89),
         (186.34, 207.17), (316.55, 309.45), (124.98, 73.92), (374.05, 267.89)}


def place(p):
    return tuple(np.round(p[::2]/1024, 2))


def notch(r, centre, half, platform):
    # Cut a rectangular opening, retaining the original row for the
    # largest piece. On a sloping surface interpolate both new ends.
    a, b = r['a'].astype(float), r['b'].astype(float)
    d = b-a
    v = d[::2] if platform else d
    length = np.linalg.norm(v)
    if length < 1:
        return []
    normal = np.array([v[1], -v[0]])/length
    delta = centre-(a[::2] if platform else a)
    x, z = delta@v/length, delta@normal
    width = float(r['half'])
    l, u = max(0, x-half), min(length, x+half)
    i, j = max(-width, z-half), min(width, z+half)
    if u-l<1 or j-i<1:
        return []
    parts = []
    axis = np.array([normal[0], 0, normal[1]]) if platform else normal
    for start, end, low, high in ((0, l, -width, width), (u, length, -width, width),
                                  (l, u, -width, i), (l, u, j, width)):
        if end-start<5 or high-low<5:
            continue
        part = r.copy()
        p = a+axis*((low+high)*.5)
        part['a'], part['b'] = p+d*(start/length), p+d*(end/length)
        part['half'] = (high-low)*.5
        parts.append(((end-start)*(high-low), part))
    if not parts:
        raise ValueError('opening would take whole slab')
    parts.sort(key=lambda pair: -pair[0])
    for field in ('a', 'b', 'half'):
        r[field] = parts[0][1][field]
    return [part for _, part in parts[1:]]


def hatch_faces(k, vertices, tri, scale, openings):
    # Split only deck faces that cross a hatch. Carry UV, colour and
    # normals through the cuts, including boards spanning several bays.
    p = vertices['p'].astype(float)*scale
    selected = np.zeros(len(tri), bool)
    for centre, front, side in openings:
        rel = p[tri]-centre
        u, v, y = rel@front, rel@side, rel[:, :, 1]
        selected |= ((y.min(1)>-145) & (y.max(1)<340) &
                     (u.max(1)>24) & (u.min(1)<365) & (v.max(1)>-186) & (v.min(1)<186))
    for ids in tri[selected]:
        src = vertices[ids]
        faces = [np.column_stack((p[ids], src['n']/127., src['ao']/255., src['uv']*(16./65535)-8))]
        for centre, front, side in openings:
            keep = []
            for poly in faces:
                for axis, limit in ((front, 24), (-front, -365), (side, -186), (-side, -186)):
                    d = (poly[:, :3]-centre)@axis-limit
                    if d.min()>=0:
                        continue
                    if d.max()<=0:
                        keep.append(poly)
                        break
                    inside, outside = [], []
                    for i, row in enumerate(poly):
                        if (d[i]<0)!=(d[i-1]<0):
                            hit = row+(poly[i-1]-row)*(d[i]/(d[i]-d[i-1]))
                            inside.append(hit)
                            outside.append(hit)
                        (outside if d[i]<0 else inside).append(row)
                    keep.append(np.array(outside))
                    poly = np.array(inside)
            faces = keep
        for face in faces:
            for j in range(1, len(face)-1):
                t = face[[0, j, j+1]]
                k.poly(t[:, :3]/M, int(src['m'][0]), t[:, 6], t[:, 7:], t[:, 3:6])
    return selected


def frame(t):
    a = int(t['yaw'])*pi/32768
    return t['p'].astype(float), np.array([cos(a), 0., sin(a)]), np.array([sin(a), 0., -cos(a)])


def lookout(k, fine, height, step):
    # The two lower stiles carry the narrow treads. The handrails open
    # out to the existing break in the fence, leaving room for a turn.
    with k.at(-.92, 0, -2.51):
        for side in (-1, 1):
            x = side*(WIDTH/2+.03)
            k.box(x-.03, -.24, -.05, x+.03, height, .05, OAK)
            k.bars((x, height-.32, 0), (side*.45, height+.03, 0), .06, OAK)
            x = .45*side
            k.box(x-.032, height-.18, -.05, x+.032, height+HANDLE, .05, OAK)
            k.box(x-.034, height+.6, -.052, x+.034, height+HANDLE, .052, WHITE)
            k.box(x-.048, height-.11, -.06, x+.048, height-.04, .22, IRON)
            if fine:
                for y in np.arange(.26, height, .82):
                    k.tube([(side*.245, y, -.055), (side*.245, y, -.048)], .012, BRASS)
        for y in np.arange(.75*step, height, step):
            k.box(-WIDTH/2, y-.022, -.046, WIDTH/2, y+.022, .046, OAK)
    # A slatted watch chair in the seaward corner, field glasses on
    # a swivelling pedestal at standing eye height beside the chair.
    with k.at(-2.13, height, 1.89):
        for x in (-.235, .235):
            k.box(x-.026, 0, .20, x+.026, .70, .25, WHITE)
            k.bars((x, 0, -.19), (x, 1.05, -.28), .05, WHITE)
            k.box(x-.035, .67, -.25, x+.035, .72, .27, OAK)
        for i in range(5):
            k.box(-.26, .45, -.23+.096*i, .26, .492, -.14+.096*i, OAK)
        for i in range(4):
            k.box(-.26, .56+.119*i, -.266, .26, .67+.119*i, -.221, RED if i%2 else WHITE)
    with k.at(-1.36, height, 2.26):
        k.tube([(0, 0, 0), (0, 1.43, 0)], .038, IRON)
        k.tube([(0, .01, 0), (0, .06, 0)], .122, BRASS)
        k.tube([(0, 1.38, 0), (0, 1.53, 0)], .052, BRASS)
        k.box(-.068, 1.49, -.04, .068, 1.54, .04, IRON)
        for x in (-.05, .05):
            k.tube([(x, 1.54, -.12), (x, 1.54, .13)], [.032, .049], IRON, 10)
            k.tube([(x, 1.54, .115), (x, 1.54, .15)], .051, BRASS, 10)
            k.tube([(x, 1.54, .15), (x, 1.54, .154)], .043, 'glass', 10)


def ladder(k, height, pitch, fine):
    for x in (-WIDTH/2-.025, WIDTH/2+.025):
        k.box(x-.025, 0, -.036, x+.025, height, .036, IRON)
        for y in np.arange(.19, height, 1.64):
            k.box(x-.024, y-.027, -.35, x+.024, y+.027, 0, IRON)
    for y in np.arange(pitch*.75, height, pitch):
        if fine:
            k.tube([(-.22, y, 0), (.22, y, 0)], .022, 'steel', 6)
        else:
            k.box(-.22, y-.022, -.018, .22, y+.022, .018, 'steel')


class Fit:
    def __init__(self, old):
        self.old = old.resolve()
        self.head, self.order, self.sec = ft.load(old/'city.trc')
        self.names = self.sec[b'PNAM'].decode().split('\0')[:-1]
        self.things = np.frombuffer(self.sec[b'THNG'], ft.THING).copy()
        self.collision = []
        self.mesh = np.frombuffer(self.sec[b'MESH'], MESH).copy()
        self.vertex = np.frombuffer(self.sec[b'VERT'], VERTEX)
        self.index = np.frombuffer(self.sec[b'INDX'], '<u4')
        self.v, self.i = [self.sec[b'VERT']], [self.sec[b'INDX']]
        self.nv, self.ni = len(self.vertex), len(self.index)
        self.rows = np.concatenate([np.frombuffer(self.sec[tag], h.HOLD) for tag in (b'HOLD', b'WGRP')])
        self.tags = np.asarray(self.names)[self.things['mesh']-self.head[3]]
        self.extra = []
        self.count = Counter()
        self.iron = defaultdict(list)
        self.walls = np.frombuffer(self.sec[b'WALL'], bodies.WALL).copy()
        self.platforms = np.frombuffer(self.sec[b'PLAT'], h.PLAT).copy()
        self.plats = []
        self.bridge = []
        self.lower = {}
        self.ties = defaultdict(list)
        self.irons = defaultdict(list)
        self.hatches = defaultdict(list)
        self.terrain = np.frombuffer(self.sec[b'HGHT'], '<i2').reshape(1025, 1025)
        self.treads = []
        self.shelves = set()
        self.shorts = defaultdict(list)
        self.prisms = np.frombuffer(self.sec[b'PRSM'], [('first','u4'),('n','u4'),('low','f4'),('high','f4')])
        self.ring = np.frombuffer(self.sec[b'RING'], '<f4').reshape(-1, 2)
        self.bounds = self.ring[self.prisms['first']]

    def replace(self, name, make, cut=None, openings=None):
        m = self.mesh[self.head[3]+self.names.index(name)]
        old = m.copy()
        m['base'] = self.nv
        for level in range(3):
            if level==2 and old['first'][1]==old['first'][2]:
                m['first'][2], m['count'][2] = m['first'][1], m['count'][1]
                continue
            k = Kit(fine=level==0)
            make(k, level==0)
            if cut or openings:
                start, length = int(old['first'][level]), int(old['count'][level])
                used, back = np.unique(self.index[start:start+length], return_inverse=True)
                prev = self.vertex[old['base']+used]
                tri = back.reshape(-1, 3)
                remove = (hatch_faces(k, prev, tri, old['scale'], openings) if openings else
                          cut(prev['p'][tri]*old['scale']/M))
                if not level and not remove.any():
                    raise ValueError('missing ladder or deck in '+name)
            v, idx, _ = k.finish(float(old['scale']))
            if cut or openings:
                idx = np.concatenate([tri[~remove].ravel(), idx+len(prev)])
                v = np.concatenate([prev, v])
            used, back = np.unique(idx, return_inverse=True)
            m['first'][level], m['count'][level] = self.ni, idx.size
            self.v.append(v[used].tobytes())
            self.i.append((back.ravel()+self.nv-int(m['base'])).astype('<u4').tobytes())
            self.ni += idx.size
            self.nv += len(used)
            m['r'] = max(m['r'], np.linalg.norm(v['p'][used]*m['scale']-m['c'], axis=1).max()+1)

    def wall(self, p, across, width, depth, low, high, matter=STEEL):
        # 256 retains the thin strip at height, like balcony rails.
        self.collision.append(((p-width*across/2)[::2], (p+width*across/2)[::2],
                               depth/2, low, high, matter | 256))

    def watch(self):
        watch, = self.things[(self.tags=='shore_watch') & (self.things['scale']>0)]
        o, x, z = frame(watch)
        foot = o-M*(.92*x+2.51*z)
        j, = np.where((self.rows['kind']==h.LADDER) &
                      (np.linalg.norm(self.rows['a']-foot, axis=1)<70))[0]
        r = self.rows[j]
        height = (r['b'][1]-o[1])/M
        pitch = height/round(height/PITCH)
        def cut(p):
            return ((abs(p[:, :, 0]+.92)<.5) & (p[:, :, 2]<-2.29) &
                    (p[:, :, 2]>-2.61)).all(axis=1)
        self.replace('shore_watch', lambda k, fine: lookout(k, fine, height, pitch), cut)
        r['a'] = foot
        r['room'] = pitch*M
        deck = float(r['b'][1])
        for sign in (-1, 1):
            self.wall(foot+sign*.45*M*x, x, .064*M, .10*M, deck-.18*M, deck+HANDLE*M, WOOD)
        self.wall(o+M*(-2.13*x+1.89*z), x, .52*M, .50*M, deck, deck+.492*M, WOOD)
        self.wall(o+M*(-2.13*x+1.64*z), x, .52*M, .05*M, deck+.492*M, deck+1.05*M, WOOD)
        self.wall(o+M*(-1.36*x+2.26*z), x, .13*M, .13*M, deck, deck+1.58*M)
        print('watch, rise %.3f, clear width %.2f, pitch %.3f, handles %.2f m' % (height, WIDTH, pitch, HANDLE))
        return j

    def hatch(self):
        # The inner irons used to be drawn on the heeled hold wall.
        # The hatch step and the grip are plumb (fit_b_shore.barge).
        t, = self.things[(self.tags=='shore_barge') & (self.things['scale']>0)]
        o, x, z = frame(t)
        p = o+M*(-1.99*x+.91*Y-.39*z)
        r, = self.rows[(self.rows['kind']==h.LADDER) & (np.linalg.norm(self.rows['a']-p, axis=1)<30)]
        height = (r['b'][1]-r['a'][1])/M
        pitch = height/round(height/PITCH)
        def cut(v):
            a = -pi/18
            across = v[:, :, 2]*cos(a)-v[:, :, 1]*sin(a)
            return ((abs(v[:, :, 0]+2.01)<.048) & (abs(across)<.37)).all(axis=1)
        def make(k, fine):
            with k.at(-1.99, .91, -.39, turn=90):
                ladder(k, height, pitch, fine)
        self.replace('shore_barge', make, cut)
        self.rows['room'][(self.rows['kind']==h.LADDER) & (np.linalg.norm(self.rows['a']-p, axis=1)<30)] = pitch*M

    def missing(self):
        # Early quay ladders are built into the stone chunks (surface.py).
        # LADR gives the middle of the rung and the direction of the water.
        rows = self.rows[self.rows['kind']==h.LADDER]
        def add(name, a, b, n, pitch, first=None):
            if len(rows) and np.min(np.linalg.norm(rows['a'][:, ::2]-a[::2], axis=1))<115:
                return
            if any(np.linalg.norm(r[0]-a)<115 for r in self.extra):
                return
            self.extra.append((a, b, n[::2], h.LADDER, h.TOP | h.SOUND, pitch, h.NONE,
                               0 if first is None else round(first*16)+1))
            if name in ('bill', 'leaning'):
                self.shelves.add(tuple(np.rint(a).astype(int)))
            self.count[name] += 1
        for x, z, angle, low, high in np.frombuffer(self.sec[b'LADR'], '<f4').reshape(-1, 5):
            n = np.array([cos(angle), 0., sin(angle)])
            add('quay', np.array([x, low, z]), np.array([x, high, z]), n, 118., 4.)
        for j, name in enumerate(self.names):
            if not (name.startswith('roof_ladder_') or name in ('harb2_quay_ladder', 'nod_bill_ladder', 'high_ladder.47')):
                continue
            for t in self.things[(self.things['mesh']==self.head[3]+j) & (self.things['scale']>0)]:
                o, x, z = frame(t)
                if name.startswith('roof_ladder_'):
                    count = int(name.rsplit('_', 1)[1])
                    a = o-z*(.31*M)
                    add('roof', a, a+Y*(127*count), -z, (127*count-.32*M)/(count-1), .34*M)
                elif name=='high_ladder.47':
                    # Bolt the formerly loose ladder to a work shelf. The
                    # stepped rail strips now take the place of its loose box.
                    add('leaning', o+z*68, o+Y*904-z*74, z, 116., 80.)
                    body = np.frombuffer(self.sec[b'BODY'], bodies.BODY).copy()
                    body[j] = np.zeros(1, bodies.BODY)[0]
                    self.sec[b'BODY'] = body.tobytes()
                elif name=='nod_bill_ladder':
                    a = o+M*(.55*x+.82*z)
                    add('bill', a, a+3.1*M*(cos(pi/12)*Y-sin(pi/12)*z), z, .28*M*cos(pi/12))
                else:
                    a = o+39*z
                    add('harbour', a-2560*Y, a, z, 132., 67.)
        self.rows = np.concatenate([self.rows, np.array(self.extra, h.HOLD)])

    def built_in(self, site, p, q, n, side, chain):
        name, out, along = BUILT_IN[site]
        move = out*n+along*side
        if name:
            t, = self.things[(self.tags==name) & (self.things['scale']>0)]
            o, x, z = frame(t)
            mesh = t['mesh']
        else:
            key = tuple((p[::2]//(self.head[2]*1024)).astype(int))
            chunks = np.frombuffer(self.sec[b'CHNK'], CHNK)
            chunk = chunks[key[0]*(self.head[1]//self.head[2])+key[1]]
            mesh = chunk['mesh']
            self.ties[key].append((p+move, q+move, n, out+165))
            o = chunk['c'].astype(float)
            o[1] = self.head[5]
            x, _, z = np.eye(3)
            marks = np.frombuffer(self.sec[b'LADR'], '<f4').reshape(-1, 5).copy()
            mask = np.linalg.norm(marks[:, :2]-p[::2], axis=1)<1
            marks[mask, :2] += move[::2]
            self.sec[b'LADR'] = marks.tobytes()
        self.irons[mesh].append((o, np.array([x, Y, z]), p, q, n, side, move))
        for field in ('a', 'b'):
            self.rows[field][chain] += move
        return p+move, q+move

    def move_irons(self):
        # Keep the mesh and index runs intact. Only the independent
        # rails and rungs move, never the surrounding quay or planks.
        vertices = self.vertex.copy()
        for mesh, items in self.irons.items():
            m = self.mesh[mesh]
            for o, axes, p, q, n, side, move in items:
                for level in range(3):
                    i, count = m['first'][level], m['count'][level]
                    used, back = np.unique(self.index[i:i+count], return_inverse=True)
                    ids = m['base']+used
                    v = self.vertex['p'][ids].astype(float)*m['scale']@axes+(o-p)
                    # The quay stiles reach 800 units below low water.
                    mask = (abs(v@n)<28) & (abs(v@side)<155) & (v[:, 1]>-825) & (v[:, 1]<q[1]-p[1]+370)
                    tri = back.reshape(-1, 3)
                    selected = mask[tri].all(axis=1)
                    if not level and (selected.sum()<40 or np.ptp(v[tri[selected], 1], axis=1).max()<q[1]-p[1]-5):
                        raise ValueError(('missing irons', place(p)))
                    pick = ids[np.unique(tri[selected])]
                    shifted = self.vertex['p'][pick]+np.rint(axes@move/m['scale'])
                    if np.max(abs(shifted), initial=0)>32767:
                        raise ValueError('shift out of range')
                    vertices['p'][pick] = shifted
                    if len(pick):
                        m['r'] = max(m['r'], np.linalg.norm(shifted*m['scale']-m['c'], axis=1).max()+2)
        self.v[0] = vertices.tobytes()

    def set_out(self, p, q, n, side, chain, site):
        out, along = SET_OUT[site]
        move = out*n+along*side
        ids = np.flatnonzero((self.things['scale']>0) &
                             (np.linalg.norm(self.things['p'][:, ::2]-p[::2], axis=1)<145))
        models = []
        for i in ids:
            name = self.tags[i]
            o, _, z = frame(self.things[i])
            if name.startswith(('grip_rungs_', 'grip_escape_', 'grip_trellis_')):
                if np.linalg.norm((o-p)[::2])>2 or not p[1]-2<=o[1]<q[1]-2:
                    continue
            elif name.startswith('roof_ladder_'):
                if np.linalg.norm(o-z*.31*M-p)>2:
                    continue
            elif name=='harb2_quay_ladder':
                if np.linalg.norm(o+39*z-q)>2:
                    continue
            else:
                continue
            models.append(i)
        if not models:
            raise ValueError(('missing fixture', site))
        # The fire escape has its own pair of treads at each storey.
        if any(self.tags[i].startswith('grip_escape_') for i in models):
            for r in self.platforms:
                if not p[1]<r['a'][1]<q[1] or abs(r['thick']-48)>1:
                    continue
                mid = (r['a']+r['b'])*.5-p
                if abs(abs(mid@side)-374)<2 and abs(mid@n-119.5)<2:
                    r['a'] += move
                    r['b'] += move
        self.things['p'][models] += move
        for field in ('a', 'b'):
            self.rows[field][chain] += move
        if out>100:
            key = tuple(((p+move)[::2]//(self.head[2]*1024)).astype(int))
            self.ties[key].append((p+move, q+move, n, out+165))
        self.count['relocated'] += 1
        return p+move, q+move

    def recesses(self, p, q, n, site):
        # Hatches through the extra floor covering the engine pits
        # and through the underside of the dock footbridge.
        if site in {(178.58, 204.49), (178.12, 204.67), (191.09, 210.34),
                    (191.23, 210.94), (222.93, 325.11), (226.86, 315.58)}:
            plats = self.platforms
            width = 351.54 if q[1]<-40000 else 7777.28
            ids = np.flatnonzero(((plats['surface'] & 512)!=0) & (abs(plats['half']-width)<1))
            for r in [self.platforms[i] for i in ids]+self.plats:
                if not 0<=r['a'][1]-q[1]<=795 or r['a'][1]!=r['b'][1]:
                    continue
                c = p+n*(200 if r['a'][1]==q[1] else -65)
                parts = notch(r, c[::2], 300 if r['a'][1]==q[1] else 553, True)
                if parts and q[1]>-40000:
                    if not self.bridge:
                        self.bridge.append(r)
                    self.bridge.extend(parts)
                self.plats.extend(parts)
        # These two scaffold kits have continuous boards across the
        # opening in the drawing too. Work in the local mesh frame.
        if site in {(31.63, 275.71), (37.07, 276.57), (42.51, 277.43), (370.97, 363.87)}:
            name = 'joy_st_wedge' if site==(370.97, 363.87) else 'estate_painters'
            t, = self.things[(self.tags==name) & (self.things['scale']>0)]
            o, x, z = frame(t)
            axes = np.array([x, Y, z])
            self.hatches[name].append((axes@(q-o), axes@n, axes@np.cross(Y, n)))
        # Open just the square above the irons in the scaffold decks.
        if site in {(31.63, 275.71), (37.07, 276.57), (42.51, 277.43),
                    (370.97, 363.87), (317.21, 230.50), (17.47, 74.12), (24.19, 42.76)}:
            w = self.walls
            for i in np.flatnonzero((abs(w['high']-q[1])<85) & (w['high']-w['low']<220)):
                r = w[i]
                if r['half']<180:
                    continue
                self.collision.extend(notch(r, (q+n*179)[::2], 186, False))

    def flights(self, hut):
        ids = np.flatnonzero(self.rows['kind']==h.LADDER)
        a, b = self.rows['a'][ids], self.rows['b'][ids]
        foot = cKDTree(b).query(a)[0]>24
        top = cKDTree(a).query(b)[0]>24
        self.approach = b[top].astype(float)
        self.approach[:, ::2] += self.rows['n'][ids[top]]*190
        dist, nxt = cKDTree(a).query(b)
        styles = {}
        for j, name in enumerate(self.names):
            if name.startswith(('grip_rungs_', 'grip_stage_', 'grip_escape_', 'grip_trellis_')):
                height = int(name.rsplit('_', 1)[1])/M
                pitch = height/round(height/PITCH)
                if name.startswith('grip_rungs_'):
                    self.replace(name, lambda k, fine: ladder(k, height, pitch, fine))
                for t in self.things[(self.things['mesh']==j+self.head[3]) & (self.things['scale']>0)]:
                    styles[tuple(np.rint(t['p']).astype(int))] = (name, pitch*M*t['scale']/4096)
        for i in np.flatnonzero(foot):
            chain = [ids[i]]
            while dist[i]<24:
                i = nxt[i]
                if ids[i] in chain:
                    raise ValueError('cyclic flight')
                chain.append(ids[i])
            first, last = self.rows[chain[0]], self.rows[chain[-1]]
            p, q = first['a'].astype(float), last['b'].astype(float)
            n = np.array([first['n'][0], 0., first['n'][1]])
            side = np.cross(Y, n)
            style, pitch = styles.get(tuple(np.rint(p).astype(int)), ('', 0))
            site = place(p)
            # Several older kits label every section as a summit.
            self.rows['flags'][chain[:-1]] &= 0xfffe
            if site in BUILT_IN:
                p, q = self.built_in(site, p, q, n, side, chain)
            if site in SET_OUT:
                p, q = self.set_out(p, q, n, side, chain, site)
            # Finish at the signal box below the tunnel arch.
            if site == (316.55, 309.45):
                q = q-145*Y
                last['b'] = q
                last['flags'] = h.TOP | h.SOUND
            self.recesses(p, q, n, site)
            if style.startswith('grip_rungs_'):
                self.rows['room'][chain] = pitch
                p = self.canopy(first, p, n, pitch, style)
                first['a'] = p
                if first['pad']:
                    self.rows['pad'][chain] = first['pad']
            # Roofers' grates bridge the space between the irons and a
            # receding roof. Never lay a solid across the climb itself.
            wheel = np.linalg.norm((q-p)[::2])>900
            portable = tuple(np.rint(p).astype(int)) in self.shelves
            # Some built-in estate ladders end directly under a parapet.
            parapet = (first['flags'] & h.SOUND) and q[1]-p[1]>12*M and p[1]>2*M
            if style or wheel or portable or parapet or site in DECKS:
                self.landing(q-96*Y if site==(28.78, 262.28) else q, n)
            if site in STEPS:
                self.landing(p+Y*STEPS[site], -n, bottom=True)
            elif not first['pad'] and self.high_start(p, n):
                self.landing(p, -n, bottom=True)
            if last['flags'] & ROUTE:
                self.opening(q, n)
                last['flags'] |= h.TOP
            for j in chain:
                r = self.rows[j]
                lo, hi = r['a'].astype(float), r['b'].astype(float)
                width = WIDTH+.12 if j==hut else .53 if style.startswith('grip_rungs_') else .64
                if style.startswith('grip_trellis_'):
                    width = 1.
                pieces = max(1, ceil(np.linalg.norm((hi-lo)[::2])/64))
                for k in range(pieces):
                    mid = lo+(hi-lo)*(k+.5)/pieces
                    half = (hi[1]-lo[1])/(2*pieces)
                    self.wall(mid, side, width*M, (.092 if j==hut else .06)*M,
                              mid[1]-half, mid[1]+half, WOOD if j==hut else STEEL)
                self.count['solid rows'] += 1

    def canopy(self, first, p, n, pitch, style):
        # A later canopy may cover the entire approach. Start on its roof
        # and cut the buried part away without stretching the other sections.
        high = self.prisms['high']
        mask = (high>p[1]+900) & (high<first['b'][1]-940) & (self.prisms['low']<high-22)
        mask &= (abs(self.bounds[:, 0]-p[0])<24000) & (abs(self.bounds[:, 1]-p[2])<24000)
        def inside(poly, v):
            x, z = (poly-v).T
            i = (z>0)!=(np.roll(z, 1)>0)
            dx, dz = np.roll(x, 1)-x, np.roll(z, 1)-z
            return np.count_nonzero(x[i]-z[i]*dx[i]/dz[i]>0)%2
        for i in np.flatnonzero(mask):
            start, size, low, top = self.prisms[i]
            poly = self.ring[start:start+size]
            if not all(inside(poly, (p+n*d)[::2]) for d in (60, 180, 355)):
                continue
            pick = (self.tags==style) & (self.things['scale']>0)
            ids = np.flatnonzero(pick)
            ids = ids[np.linalg.norm(self.things['p'][ids]-p, axis=1)<2]
            if len(ids)!=1:
                continue
            t = self.things[ids[0]]
            end = p[1]+int(style.rsplit('_', 1)[1])*int(t['scale'])/4096
            if end<top+365:
                continue
            t['scale']=t['far']=0
            y = p[1]+pitch*.75
            y += ceil((top+38-y)/pitch)*pitch
            p = p.copy()
            p[1] = top
            key = tuple((p[::2]//(self.head[2]*1024)).astype(int))
            self.shorts[key].append((p, n, end, y, pitch))
            first['pad'] = round((y-top)*16)+1
            self.count['canopy starts'] += 1
            return p
        return p

    def opening(self, q, n):
        # Scaffolds sometimes have a square collision slab projecting
        # through the last rung. Recess only the edge across the ladder.
        w = self.walls
        mask = (abs(w['high']-q[1])<20) & (w['high']-w['low']<130)
        for i in np.flatnonzero(mask):
            r = w[i]
            a, b = r['a'].astype(float), r['b'].astype(float)
            length = np.linalg.norm(b-a)
            if length<240:
                continue
            u = (b-a)/length
            offset = q[::2]-a
            half = float(r['half'])
            along = offset@u
            depth = half-offset@n[::2]
            if abs(n[::2]@u)>.02 or not 45<depth<245 or not 0<along<length or 2*half-depth<95:
                continue
            lo, hi = max(0, along-160), min(length, along+160)
            for x, y in [(0, lo), (hi, length)]:
                if y-x>5:
                    self.collision.append((a+x*u, a+y*u, half, r['low'], r['high'], r['matter']))
            r['a'], r['b'] = a+lo*u-n[::2]*depth*.5, a+hi*u-n[::2]*depth*.5
            r['half'] = half-depth*.5
            self.count['openings'] += 1

    def high_start(self, p, n):
        # A gallery set back from the wall can leave a full storey of air
        # below the first rung. Preserve existing ground, quays and platforms.
        q = p+218*n
        if p[1] < 0 or p[1]-self.terrain[tuple(np.rint(q[::2]/512).astype(int))]<540:
            return False
        a, b = self.platforms['a'], self.platforms['b']
        near = (np.minimum(a[:, 1], b[:, 1])<p[1]+320) & (np.maximum(a[:, 1], b[:, 1])>p[1]-390)
        d = b[near]-a[near]
        v = q-a[near]
        t = np.clip(np.sum(v[:, ::2]*d[:, ::2], axis=1)/np.maximum(1, (d[:, ::2]**2).sum(axis=1)), 0, 1)
        return not np.any(np.linalg.norm((v-d*t[:, None])[:, ::2], axis=1)<self.platforms['half'][near])

    def stairs(self):
        # A flat promenade STEP can mask the sloping PLAT for the first
        # 100 units of rise. Put the flight itself in the same tread table.
        for r in self.platforms:
            a, b = r['a'].astype(float), r['b'].astype(float)
            d = b-a
            run = np.linalg.norm(d[::2])
            if not (320*1024<a[0]<444*1024 and a[2]<142*1024 and r['half']>155 and
                    abs(d[1])>115 and .21*run<abs(d[1])<.80*run and max(a[1], b[1])<6*M):
                continue
            s = np.cross(Y, d)*(r['half']/run)
            self.treads.extend([([a-s, a+s, b+s], 2), ([a-s, b+s, b-s], 2)])

    def landing(self, q, n, bottom=False):
        key = tuple((q[::2]//(self.head[2]*1024)).astype(int))
        x = np.cross(Y, n)
        gap = self.approach-(q+x*355+n*48)
        close = (np.abs(gap@x)<310) & (np.abs(gap@n)<398) & (abs(gap[:, 1])<840)
        wing = not bottom and not close.any()
        if place(q) in {(316.55, 309.45), (221.58, 350.41), (186.34, 207.17)}:
            wing = -1
        self.count['starts' if bottom else 'tops'] += 1
        depth = 280 if bottom and place(q)==(209.49, 328.86) else 440
        item = (q, n, bottom, wing, depth)
        if place(q) in {(316.55, 309.45), (186.34, 207.17)}:
            self.lower[b'kc_throat' if q[1]<-20000 else b'kd_dock'] = item
        else:
            self.iron[key].append(item)
        self.wall(q-n*(26+depth/2), x, 454, depth, q[1]-38, q[1])
        if bottom:
            return
        # One wing beside the opening gives a landing even when a
        # chimney stands on the far side of the coping.
        if wing:
            self.wall(q+x*355*wing+n*48, x, 380, 548, q[1]-38, q[1])
        for off in ((174, -518) if wing==-1 else (-174, 518 if wing else 174)):
            self.wall(q+off*x, n, 32, 26, q[1]-35, q[1]+HANDLE*M)

    @staticmethod
    def grate(k, c, n, x, bottom, wing, depth):
        k.bars(c-.06*n-.044*Y, c-((26+depth)/M)*n-.044*Y, 1.046, IRON, .088, caps=True)
        if wing:
            a = c+(355/M)*x*wing-.044*Y
            k.bars(a-(226/M)*n, a+(322/M)*n, 380/M, IRON, .088, caps=True)
            k.bars(c+.5*x*wing+.63*n, c+.5*x*wing-.32*n-.55*Y, .065, IRON, caps=True)
        if not bottom:
            for off in ((174, -518) if wing==-1 else (-174, 518 if wing else 174)):
                a = c+(off/M)*x
                k.bars(a-.06*n, a+Y*HANDLE, .06, 'steel', caps=True)
        for sign in (-1, 1):
            a = c+.4*sign*x
            k.bars(a-.07*n, a-.69*n-.45*Y, .065, IRON, caps=True)

    def lower_rooms(self, new):
        # Street chunks are unloaded underground. Keep the grates with
        # the room that owns the irons. Leave the other draws, shell
        # copies, light maps and all model numbers alone.
        import hashlib
        import rooms
        from charges import File
        main, deep = (File(self.old/path) for path in ('rooms.trr', 'deep.trr'))
        houses = np.frombuffer(self.sec[b'ROOM'], rooms.ROW)
        plans = np.frombuffer(main.raw(b'PLAN'), rooms.PLAN)
        copies = np.frombuffer(main.raw(b'COPY'), rooms.COPY)
        models = np.frombuffer(main.raw(b'MODL'), rooms.MODEL).copy()
        draws = np.frombuffer(main.raw(b'DRAW'), rooms.DRAW).copy()
        v = np.frombuffer(deep.raw(b'VERT'), rooms.VERTEX)
        ix = np.frombuffer(deep.raw(b'INDX'), '<u4')
        header = np.frombuffer(main.raw(b'DEEP'), '<u4').copy()
        if tuple(header[1:3])!=(len(v), len(ix)):
            raise ValueError('wrong room geometry')
        vertices, indices = [v], [ix]
        for name, (p, n, bottom, wing, depth) in self.lower.items():
            house, = houses[houses['name']==name]
            room, = np.flatnonzero(plans['name']==name)
            x, z = house['along']
            axes = np.array([[x, 0, z], [0, 1, 0], [z, 0, -x]])
            o = house['o'].astype(float)
            if name==b'kd_dock':
                j, = np.flatnonzero(models['name']==b'kd_dock_shell')
                copy, = copies[(copies['room']==room) & (copies['model']==j)]
                if copy['q'][3]!=1 or copy['scale']!=1 or not models[j]['near'] & 2:
                    raise ValueError('dock frame')
                o += axes@copy['p']*M
                row = models[j]
            else:
                j, = np.flatnonzero((draws['room']==room) & (draws['what']==1) & (draws['pad'][:, 0]==1))
                row = draws[j]
            start, count, base = (int(row[key]) for key in ('first', 'count', 'base'))
            original = ix[start:start+count]
            row['first'] = header[2]
            pieces = []
            if name==b'kd_dock':
                # The bridge skin, flags and soffit share the same four
                # corners. Fit each layer to the remaining PLAT rectangles.
                tri = original.reshape(-1, 3)
                corners = v['p'][tri+base]
                pick = (np.isin(corners[:, :, 0], (11000, 16000)) &
                        (abs(corners[:, :, 2])==17920) &
                        np.isin(corners[:, :, 1], (11710, 12480, 12500))).all(axis=1)
                if not pick.any():
                    raise ValueError('missing dock bridge')
                original = tri[~pick].ravel()
                used, back = np.unique(tri[pick], return_inverse=True)
                deck = v[used+base]
                for r in self.bridge:
                    ends = (np.array([r['a'], r['b']])-o)@axes/M
                    along = ends[:, 0]*1000
                    across = (ends[:, 2].mean()+np.array([-1, 1])*r['half']/M)*1000
                    part = deck.copy()
                    part['p'][:, 0] = np.rint(np.where(deck['p'][:, 0]==11000, along.min(), along.max()))
                    part['p'][:, 2] = np.rint(np.where(deck['p'][:, 2]<0, across.min(), across.max()))
                    pieces.append((part, back.ravel()))
            k = Kit()
            self.grate(k, axes@(p-o)/M, axes@n, axes@np.cross(Y, n), bottom, wing, depth)
            bars, ids, _ = k.finish(M/1000)
            steel = np.zeros(len(bars), rooms.VERTEX)
            for key in ('p', 'm', 'n', 'ao'):
                steel[key] = bars[key]
            steel['c'] = (94, 103, 100, 255)
            steel['lm'] = 65535
            pieces.append((steel, ids))
            indices.append(original)
            header[2] += len(original)
            for part, local in pieces:
                vertices.append(part)
                indices.append(local.astype('<u4')+(int(header[1])-base))
                header[1] += len(part)
                header[2] += len(local)
            row['count'] = header[2]-row['first']
        deep.set(b'VERT', np.concatenate(vertices).tobytes())
        deep.set(b'INDX', np.concatenate(indices).tobytes())
        main.set(b'DEEP', header.tobytes())
        main.set(b'DRAW', draws.tobytes())
        main.set(b'MODL', models.tobytes())
        for book, name in ((deep, 'deep.trr'), (main, 'rooms.trr')):
            tmp = new/(name+'.new')
            book.write(tmp)
            if book is deep and b'RFIT' in main.packed:
                main.set(b'RFIT', hashlib.sha256(tmp.read_bytes()).digest())
            tmp.replace(new/name)

    def finish_grates(self):
        chunks = np.frombuffer(self.sec[b'CHNK'], CHNK).copy()
        # These are fixed to the masonry. Add them to its own chunk,
        # leaving the scarce extra prop spans and all THNG numbers alone.
        for key in sorted(self.iron.keys() | self.shorts.keys() | self.ties.keys()):
            items = self.iron[key]
            i = key[0]*(self.head[1]//self.head[2])+key[1]
            o = chunks['c'][i].astype(float)
            o[1] = self.head[5]
            k = Kit()
            for p, q, n, depth in self.ties[key]:
                for y in np.arange(p[1]+88, q[1], 720):
                    for sign in (-1, 1):
                        c = (p-o+(y-p[1])*Y+sign*102*np.cross(Y, n))/M
                        k.bars(c, c-depth/M*n, .055, IRON, caps=True)
            for p, n, end, y, pitch in self.shorts[key]:
                x = np.cross(Y, n)
                for side in (-1, 1):
                    start = (p-o)/M+side*.24*x
                    k.bars(start, start+(end-p[1])/M*Y, .05, IRON, caps=True)
                for height in np.arange(y, end, pitch):
                    c = (p-o+(height-p[1])*Y)/M
                    k.bars(c-.22*x, c+.22*x, .043, 'steel', caps=True)
            for p, n, bottom, wing, depth in items:
                self.grate(k, (p-o)/M, n, np.cross(Y, n), bottom, wing, depth)
            m = self.mesh[chunks['mesh'][i]]
            v, idx, _ = k.finish(float(m['scale']))
            used, back = np.unique(idx, return_inverse=True)
            points = v['p'][used]*m['scale']+o
            self.v.append(v[used].tobytes())
            more = (back.ravel()+self.nv-int(m['base'])).astype('<u4')
            self.nv += len(used)
            old = {}
            for level in range(3):
                a, length = int(m['first'][level]), int(m['count'][level])
                if (a, length) not in old:
                    old[a, length] = self.ni
                    self.i.extend([self.index[a:a+length].tobytes(), more.tobytes()])
                    self.ni += length+more.size
                m['first'][level], m['count'][level] = old[a, length], length+more.size
            m['r'] = max(m['r'], np.linalg.norm(points-o-m['c'], axis=1).max()+8)
            chunks['r'][i] = max(chunks['r'][i], np.linalg.norm(points-chunks['c'][i], axis=1).max()+80)
            chunks['high'][i] = max(chunks['high'][i], points[:, 1].max())
        self.sec[b'CHNK'] = chunks.tobytes()

    def run(self, new):
        if new.resolve()==self.old:
            raise ValueError('use a separate output directory')
        if np.any((self.rows['kind']==h.LADDER) & (self.rows['room']==118.)):
            raise ValueError('use the unfitted input')
        hut = self.watch()
        self.hatch()
        self.missing()
        self.flights(hut)
        self.stairs()
        for name, openings in self.hatches.items():
            def rim(k, fine):
                for centre, front, side in openings:
                    for sign in (-1, 1):
                        c = (centre+sign*195*side-20*Y)/M
                        k.bars(c+24/M*front, c+365/M*front, 18/M, IRON, 40/M, caps=True)
            self.replace(name, rim, openings=openings)
        self.move_irons()
        self.finish_grates()
        self.sec[b'VERT'], self.sec[b'INDX'] = b''.join(self.v), b''.join(self.i)
        self.sec[b'MESH'] = self.mesh.tobytes()
        cut = len(self.sec[b'HOLD'])//h.HOLD.itemsize
        self.sec[b'HOLD'] = self.rows[:cut].tobytes()
        rows = self.rows[cut:]
        cells = ((rows['a']+rows['b'])[:, ::2]/8192).astype(int) @ [1, 128]
        order = np.argsort(cells, kind='stable')
        self.sec[b'WGRP'] = rows[order].tobytes()
        self.sec[b'WGCL'] = np.searchsorted(cells[order], np.arange(16385)).astype('<u4').tobytes()
        print(dict(self.count), 'extra walls', len(self.collision), 'grate groups', len(self.iron), flush=True)
        new.mkdir(parents=True, exist_ok=True)
        if self.lower:
            self.lower_rooms(new)
        self.sec[b'THNG'] = self.things.tobytes()
        self.sec[b'WALL'] = self.walls.tobytes()
        # The liner counts its platforms from the end.
        end = len(self.platforms)-int(np.frombuffer(self.sec[b'SHIP'], '<u4')[0])
        self.sec[b'PLAT'] = np.concatenate([self.platforms[:end], np.array(self.plats, h.PLAT),
                                            self.platforms[end:]]).tobytes()
        ft.save(new/'city.trc', self.head, self.order, self.sec,
                {b'WALL': np.array(self.collision, bodies.WALL).tobytes(),
                 b'STEP': np.array(self.treads, h.FACE).tobytes()})


if __name__=='__main__':
    Fit(Path(sys.argv[1])).run(Path(sys.argv[2]))
