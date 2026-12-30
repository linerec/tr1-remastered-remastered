"""Houses of Kingsmere whose doors open. Works on a finished city file, so it survives a new plan of the town.

    python -B -I run.py rooms CITY.trc OUT.trc OUT.trr [place ...] [quick] [people=DIR]

people: where people.trp and people.names (people97.py) lie, so that nobody serves in hat and coat.

Every place (places_*.py) says what it is: a build function, the name boards or the kind of house it wants, a quarter, a
size. choose() looks the lots of the file over and takes the best; the house keeps its front in the far picture, its door
and its name for everybody who walks there. What was solid becomes walls, floors and furniture; the rows of ROOM tell the
game which cells of which front give way. OUT.trr holds what is inside, light and all; src/city_rooms_gl.cpp draws it.
"""
import hashlib
import importlib
import math
import os
import re
import struct
import sys
import time
import zlib
from concurrent.futures import ThreadPoolExecutor
from dataclasses import astuple
from pathlib import Path

import numpy as np
from shapely.geometry import Polygon, box
from shapely.ops import unary_union

import kit
import lotsof
import room_bake
import room_paint
import room_things
from kit import M
from lotsof import S
from folk.posts import NUMBER
from mesh import mat
from room_kit import ALWAYS, DYED, FRONT, GLASS, LIT, PICTURE, ROOM, TILE, WALL, RoomKit, Site

MODULES = sorted(p.stem for p in Path(__file__).parent.glob('places_*.py'))
SIDE = 512                                                    # dots along a picture of light
ROW = np.dtype([('name', 'S16'), ('o', '<f4', 3), ('along', '<f4', 2), ('w', '<f4'), ('d', '<f4'), ('h', '<f4'), ('front', '<u4'), ('cell', '<u4'), ('cells', '<u4'),
                ('place', '<i4'), ('door', '<f4'), ('kind', '<u4'), ('cell2', '<u4'), ('cells2', '<u4'), ('thing', '<i4')])
VERTEX = np.dtype([('p', '<i2', 3), ('m', '<u2'), ('n', 'i1', 3), ('ao', 'u1'), ('c', 'u1', 4), ('uv', '<f2', 2), ('lm', '<u2', 2)])
DRAW = np.dtype([('room', '<i4'), ('what', '<u4'), ('leaf', '<i4'), ('first', '<u4'), ('count', '<u4'), ('base', '<u4'), ('pad', '<u4', 2)])
MODEL = np.dtype([('name', 'S16'), ('first', '<u4'), ('count', '<u4'), ('clear', '<u4'), ('nclear', '<u4'), ('base', '<u4'), ('r', '<f4'), ('near', '<u4'), ('pad', '<u4')])
COPY = np.dtype([('p', '<f4', 3), ('scale', '<f4'), ('q', '<f4', 4), ('tint', '<u4'), ('seed', '<u4'), ('model', '<u4'), ('room', '<u4')])
PLAN = np.dtype([('name', 'S16'), ('lo', '<f4', 3), ('hi', '<f4', 3), ('eye', '<f4', 3), ('dims', '<u4', 3), ('air', '<u4'), ('light', '<u4'), ('copies', '<u4', 2), ('lamps', '<u4', 2),
                 ('windows', '<u4', 2), ('seats', '<u4', 2), ('leaves', '<u4', 2), ('uses', '<u4', 2), ('nav', '<u4'), ('nx', '<u4'), ('nz', '<u4'), ('w', '<f4'), ('d', '<f4'), ('h', '<f4'),
                 ('kind', '<u4'), ('level', '<f4', 2), ('pad', '<u4')])
LAMP = np.dtype([('p', '<f4', 3), ('r', '<f4'), ('c', '<f4', 3), ('name', '<u4')])
WINDOW = np.dtype([('o', '<f4', 3), ('door', '<i4'), ('u', '<f4', 3), ('clear', '<f4'), ('v', '<f4', 3), ('pad', '<f4')])
SEAT = np.dtype([('p', '<f4', 3), ('yaw', '<f4'), ('way', '<f4', 3), ('high', '<f4'), ('role', '<u4'), ('act', '<u4'), ('table', '<i4'), ('pad', '<u4')])
HOURS = np.dtype([('at', '<f4', (7, 4))])                     # Sunday first: open from, to, and again from, to; 0 0 shut
CUP = np.dtype([('p', '<f4', 3), ('there', '<f4')])          # beside SEAT: where that guest's glass stands
LEAF = np.dtype([('name', 'S16'), ('pivot', '<f4', 3), ('swing', '<f4'), ('axis', '<f4', 3), ('slide', '<u4')])
USE = np.dtype([('name', 'S16'), ('p', '<f4', 3), ('reach', '<f4')])
WORK = np.dtype([('name', 'S16'), ('room', '<u4'), ('kind', '<u4'), ('lo', '<3f4'), ('hi', '<3f4'),
                 ('a', '<3f4'), ('b', '<3f4'), ('axis', '<3f4'), ('angle', '<f4'), ('yaw', '<f4'), ('seconds', '<f4'), ('length', '<f4')])
ROLES = ['serve', 'bar', 'table', 'bench', 'queue', 'browse', 'work', 'stand']
ACTS = ('ActStand ActWalk ActHurry ActRun ActTalk ActWait ActSit ActLean ActEat ActPhone ActShop ActPram ActDog ActLookUp ActPoint ActCower ActFall ActGetUp ActListen ActLaugh ActRead ActSmoke '
        'ActBrowse ActWork ActSitRead ActSitTalk').split()
WHAT = {FRONT: 0, ROOM: 1, GLASS: 2, 'leaf': 3, 'pane': 4}
KINDS = ['pub', 'cafe', 'shop', 'home', 'church', 'library', 'works', 'arcade']


def places(names=()):
    out = {}
    for m in MODULES:
        try:
            out.update(importlib.import_module(m).PLACES)
        except Exception as e:                              # somebody is writing on it: the other places do not care
            print(f'{m} is left out: {type(e).__name__} {e}', flush=True)
    return {n: out[n] for n in (names or out)}


# The city deals out its names by chance. Where one of them has a house of its own the others get another one, which the town's book knows.
SOLE = {'penningtons': ('Pennington Bakers', 'Le Petit Four'), 'tollivers': ("Tolliver's Toys", 'Lost Property'), 'victory_video': ('Victory Video', 'Portside Radio'), 'sovereign': ('Sovereign Cinema', 'Linden Studio')}


def one_of_each(town, lots, own):
    """own: {place: its front or -1}. The neighbours on every front keep their names."""
    from pack import FACADE
    swap = {lotsof.BOARDS.index(a): lotsof.BOARDS.index(b) for p, (a, b) in SOLE.items() if p in own}
    fac = town.get(b'FACD', FACADE).copy()
    done = left = 0
    for q in lots:
        cells = [c for c, b in enumerate(q.boards) if b >= 0]
        now = lotsof.boards_of(fac['seed'][q.front], cells)
        if q.front in own.values() or not any(b in swap for b in now.values()):
            continue
        seed = lotsof.seed_with({c: swap.get(b, b) for c, b in now.items()})
        if seed is None:                                    # too many shops on one front for any seed: it stays
            left += 1
            continue
        fac['seed'][q.front] = seed
        done += 1
    town.put(b'FACD', fac)
    print(f'names that are somebody\'s own: {done} fronts have others now, {left} could not', flush=True)


# ---------------------------------------------------------------------------------------------------- which house
def fit(lot, w, d, side=.16, back=.2):
    """The room's middle along the front (blocks) when a room w x d metres fits into the lot, or None."""
    g = Polygon(lot.ring).buffer(-1e-3)
    n = np.array([-lot.d[1], lot.d[0]])
    ww, dd = (w+2*side)*M/S, (WALL+d+back)*M/S
    if ww > lot.wide+1e-3:
        return None
    mid = lot.wide/2
    for off in sorted(np.arange(-(lot.wide-ww)/2, (lot.wide-ww)/2+1e-6, .05), key=abs):
        a, b = lot.a+lot.d*(mid+off-ww/2)+n*.004, lot.a+lot.d*(mid+off+ww/2)+n*.004
        a, b = a+(b-a)*1e-3, b-(b-a)*1e-3
        if g.contains(Polygon([a, b, b+n*dd, a+n*dd])):
            return mid+off
    return None


def site(town, lot, place):
    """The best room this lot has for a place: (cost, Site, middle, floor)."""
    w0, d0, h0 = place['size']
    best = None
    for k in np.linspace(1., .66, 12):
        for q in np.linspace(1., .6, 11):
            c = 2.2*(1-k)+(1-q)
            if best and c >= best[0]:
                break
            m = fit(lot, w0*k, d0*q)
            if m is not None:
                best = (c, w0*k, d0*q, m)
                break
    if not best:
        return None
    cost, w, d, m = best
    door = lot.door if lot.door is not None else (lot.boards.index(next(b for b in lot.boards if b >= 0))+.5)*lot.wide/len(lot.names) if any(b >= 0 for b in lot.boards) else lot.wide/2
    n = np.array([-lot.d[1], lot.d[0]])
    at = lot.a+lot.d*door-n*.12
    g = float(town.height(*at))
    floor = max(lot.base, g)+9.
    u, v = np.meshgrid(np.linspace(-w/2, w/2, 7)*M/S, np.linspace(WALL, WALL+d, 7)*M/S)
    p = lot.a+lot.d*(m+u.ravel())[:, None]+n*v.ravel()[:, None]
    hill = float(town.height(p[:, 0], p[:, 1]).max())
    f = M/S
    up = head2 = 0.
    if place.get('storeys', 1) > 1:
        q = town.above(lot)
        if q is None:
            return None
        up, head2 = (lot.base+lot.tall-floor)/M+.06, (lot.base+lot.tall+q[2]-floor)/M
    s = Site(w=w, d=d, h=(lot.base+lot.tall-floor)/M-.2, up=up, head2=head2, left=-m/f, right=(lot.wide-m)/f, foot=(lot.base-floor)/M, head=(lot.base+lot.tall-floor)/M, step=(floor-g)/M,
             door=(door-m)/f, seed=lot.seed)
    if s.h < place.get('least', 2.35):
        return None
    cost += 1.2*max(0., s.step-.3)+1.5*max(0., (hill-floor)/M)+.6*max(0., h0-s.h)
    return cost, s, m, floor


def choose(town, lots, name, place, taken, say=print, show=0):
    """The lot for a place: by its board, its quarter, its size."""
    if place.get('site'):                                   # it knows itself where it stands: (lot, Site, middle in blocks, floor)
        q, s, m, floor = place['site'](town, lots, taken)
        say(f'{name}: at {q.a[0]:.1f} {q.a[1]:.1f}, room {s.w:.1f} x {s.d:.1f} x {s.h:.2f} m')
        return q, s, m, floor
    best = None
    for q in lots:
        if q.prism in taken or q.place < 0:
            continue
        rank = 0.
        if place.get('boards'):
            got = [i for i, b in enumerate(place['boards']) if lotsof.BOARDS.index(b) in q.boards]
            if not got:
                continue
            rank += .5*got[0]
        if place.get('fronts') and not any(n in place['fronts'] for n in q.names):
            continue
        if place.get('zones'):
            if q.zone not in place['zones']:
                continue
            rank += .25*place['zones'].index(q.zone)
        if place.get('kinds') and q.kind not in place['kinds']:
            continue
        if place.get('high'):
            if (q.high-q.base)/M < place['high']:
                continue
        got = site(town, q, place)
        if not got:
            continue
        mid = q.a+q.d*q.wide/2
        if place.get('near'):
            rank += np.linalg.norm(mid-np.array(place['near'](town)))/40.
        if place.get('kind') and q.kind != place['kind']:
            rank += .3
        c = got[0]+rank
        if show:
            say(f'   {c:.2f} {q.zone} {q.kind} place {q.place} {[lotsof.BOARDS[b] for b in q.boards if b >= 0]} front {q.wide*S/M:.1f} at {q.a[0]:.1f} {q.a[1]:.1f} room {got[1].w:.1f} x {got[1].d:.1f} x {got[1].h:.2f} step {got[1].step:.2f} {q.names}')
        if best is None or c < best[0]:
            best = (c, q, *got[1:])
    if best is None:
        raise SystemExit(f'no house for {name}')
    c, q, s, m, floor = best
    say(f'{name}: {q.zone} {q.kind} place {q.place}, front {q.wide*S/M:.1f} m at {q.a[0]:.1f} {q.a[1]:.1f}, room {s.w:.1f} x {s.d:.1f} x {s.h:.2f} m, step {s.step:.2f}, cost {c:.2f}')
    return q, s, m, floor


# ---------------------------------------------------------------------------------------------------- the city file
class Frame:
    """From a room's metres to the city's units."""

    def __init__(self, lot, m, floor):
        o = lot.a+lot.d*m
        self.o, self.a, self.y = o*S, np.asarray(lot.d, float), floor

    def __call__(self, x, y, z):
        return np.array([self.o[0]+(self.a[0]*x+self.a[1]*z)*M, self.y+y*M, self.o[1]+(self.a[1]*x-self.a[0]*z)*M])


def add_grips(town, grips):
    from holds import HOLD, NONE
    rows = []
    for f, (kind, a, b, n, flags, free) in grips:
        start, end = f(*a), f(*b)
        x, z = f.a
        normal = x*n[0]+z*n[1], z*n[0]-x*n[1]
        # Only the horizontal extent matters to the cell search. Keep a vertical
        # ladder or pipe whole, or every join would be a false top.
        length = np.linalg.norm((end-start)[[0, 2]])
        parts = max(1, math.ceil(length/4096))
        for i in range(parts):
            rows.append((start+(end-start)*i/parts, start+(end-start)*(i+1)/parts, normal, kind, flags, free*M, NONE, 0))
    a = np.array(rows, HOLD)
    if b'HOLD' in town.sec:
        a = np.concatenate((town.get(b'HOLD', HOLD), a))
    x, z = ((a['a']+a['b'])[:, [0, 2]]/8192).astype(int).T
    if np.any((x < 0) | (z < 0) | (x >= 128) | (z >= 128)):
        raise ValueError('Grips outside Kingsmere')
    ids = z*128+x
    order = np.argsort(ids, kind='stable')
    town.put(b'HOLD', a[order])
    town.put(b'HCEL', np.searchsorted(ids[order], np.arange(129*129)).astype('<u4'))


def carve(town, rows):
    """rows: [(lot, site, frame, kit)]. The houses' ground floors become rooms for whoever walks."""
    ring, prism = town.get(b'RING', '<f4').reshape(-1, 2), town.get(b'PRSM', lotsof.PRISM).copy()
    plat_t = np.dtype([('a', '<f4', 3), ('b', '<f4', 3), ('half', '<f4'), ('thick', '<f4'), ('surface', '<u4'), ('pad', '<u4', 3)])
    plat = town.get(b'PLAT', plat_t)
    n = int(math.sqrt(len(town.sec[b'SURF'][1])))
    surf = town.get(b'SURF', 'u1').copy().reshape(n, n)
    h = town.get(b'HGHT', '<i2')
    nh = int(round(math.sqrt(len(h))))
    h = h.copy().reshape(nh, nh)
    pts, new, floors, dug = [ring], [], [], 0
    grips = []
    closed = [r['o'] for r in town.get(b'ROOM', ROW) if r['name'].startswith(b'kc_')] if b'ROOM' in town.sec else []
    at = len(ring)

    def block(xy, low, high):
        nonlocal at
        p = np.asarray(xy, float)
        if len(p) > 1 and np.allclose(p[0], p[-1]):
            p = p[:-1]
        area = (p[:, 0]*np.roll(p[:, 1], -1)-np.roll(p[:, 0], -1)*p[:, 1]).sum()
        if area < 0:
            p = p[::-1]
        pts.append(p.astype('<f4'))
        new.append((at, len(p), low, high))
        at += len(p)
    def house(q):
        a = ring[q['first']:q['first']+q['count']]/S
        return Polygon(a).buffer(0) if len(a) > 2 else Polygon()
    for lot, s, f, k in sorted(rows, key=lambda r: r[2].y):          # from below: two of them may be in one house
        if 'shape' in k.marks:
            m = f(0, 0, -s.d/2)[[0, 2]]/S
            houses = unary_union([house(q) for q in prism if q['count'] > 2 and np.hypot(*(ring[q['first']]/S-m)) < 22])
        top = max(k.marks['height'], k.marks.get('top', 0.))
        high = f.y+(top+.12)*M
        wild = bool(k.grips or k.works) or any(n.startswith('neck_') for n, *_ in k.uses) or any(np.linalg.norm(f(0, 0, 0)-p) < 1 for p in closed)
        if wild:
            grips.extend((f, g) for g in k.grips)
            # Solid vault ribs may descend from this cap. Use the actual bounds:
            # big underground halls can be centred on z=0, unlike shops.
            if k.parts:
                lo, hi = (fn([fn(q[0], axis=0) for q in k.parts], axis=0) for fn in (np.min, np.max))
            else:
                lo, hi = (-s.w/2, 0, -WALL-s.d), (s.w/2, top, 0)
            block([f(x, 0, z)[[0, 2]] for x, z in ((lo[0], lo[2]), (hi[0], lo[2]), (hi[0], hi[2]), (lo[0], hi[2]))],
                  f.y+top*M, high)
        if lot.prism >= 0:                                  # the house begins over the ceiling; high up, there is house below as well
            p = prism[lot.prism]
            low = p['low']
            if f.y-low > 900:
                block(lot.ring*S, low, f.y-14.)
                low = f.y-14.
            p['low'] = high
        g = Polygon(lot.ring*S).buffer(0) if lot.prism >= 0 else Polygon()
        far = 60.
        corner = [f(x, 0, z)[[0, 2]] for x, z in k.marks.get('shape', ((-s.w/2, 0), (s.w/2, 0), (s.w/2, -WALL-s.d), (-s.w/2, -WALL-s.d)))]
        cuts = [[(-far, 1), (-s.w/2, 1), (-s.w/2, -far), (-far, -far)], [(s.w/2, 1), (far, 1), (far, -far), (s.w/2, -far)],
                [(-s.w/2, -WALL-s.d), (s.w/2, -WALL-s.d), (s.w/2, -far), (-s.w/2, -far)]]
        if 'shape' in k.marks:                              # a room with corners of its own: marks['open'] is what stops being house
            cuts = [None]
        for c in cuts:
            q = g.difference(Polygon([f(x, 0, z)[[0, 2]] for x, z in k.marks['open']])) if c is None else g.intersection(Polygon([f(x, 0, z)[[0, 2]] for x, z in c]))
            for part in getattr(q, 'geoms', [q]):
                if part.geom_type == 'Polygon' and part.area > 400:
                    block(np.array(part.simplify(1.).exterior.coords), low, high)
        for c, a, b, wall in k.solids:
            block([f(x, 0, z)[[0, 2]] for x, z in c], f.y+a*M, f.y+b*M)
        for a, b, half, thick, surface in k.floors:
            row = np.zeros((), plat_t)
            row['a'], row['b'], row['half'], row['thick'], row['surface'] = f(*a), f(*b), half*M, thick*M, surface
            if wild:
                row['surface'] = surface | 256 | 512
                row['pad'][0] = max(0, math.ceil(high-min(row['a'][1], row['b'][1])))
            floors.append(row)
        if wild and lot.prism < 0:
            continue                        # leave the street above intact, even below the limit of HGHT
        # Nobody's view ends at this house any more, and no hill comes through its floor.
        c = np.array(corner)/S
        gx, gz = np.meshgrid(np.arange(int(c[:, 0].min()*4)-1, int(c[:, 0].max()*4)+2), np.arange(int(c[:, 1].min()*4)-1, int(c[:, 1].max()*4)+2), indexing='ij')
        room = Polygon(c).buffer(.02)
        import shapely
        inside = shapely.contains_xy(room, (gx+.5)/4, (gz+.5)/4)
        if f.y-lot.low < 1600:
            surf[gx[inside], gz[inside]] = 1
        gx, gz = np.meshgrid(np.arange(int(c[:, 0].min()*2)-1, int(c[:, 0].max()*2)+3), np.arange(int(c[:, 1].min()*2)-1, int(c[:, 1].max()*2)+3), indexing='ij')
        inside = shapely.contains_xy(Polygon(c).buffer(-.05), gx/2, gz/2)
        if 'shape' in k.marks:                              # and the last hand's breadth before its walls, where there is house behind them and no pavement
            inside |= shapely.contains_xy(Polygon(c).buffer(.75).intersection(houses.buffer(-.4)), gx/2, gz/2)
        inside &= h[gx, gz] > f.y-12
        h[gx[inside], gz[inside]] = int(f.y-40)
        dug += int(inside.sum())
    ship = town.sec.get(b'SHIP')
    keep, keepf = (np.frombuffer(ship[1], '<u4')[[1, 0]] if ship and len(ship[1]) else (0, 0))      # hers are the last rows
    fresh = np.array(new, lotsof.PRISM)
    cut = len(prism)-int(keep)
    town.put(b'PRSM', np.concatenate([prism[:cut], fresh, prism[cut:]]))
    town.put(b'RING', np.concatenate(pts).astype('<f4'))
    cut = len(plat)-int(keepf)
    town.put(b'PLAT', np.concatenate([plat[:cut], np.array(floors, plat_t), plat[cut:]]))
    town.put(b'SURF', surf.reshape(-1))
    town.put(b'HGHT', h.reshape(-1))
    if grips:
        add_grips(town, grips)
    return len(new), len(floors), dug


# ---------------------------------------------------------------------------------------------------- what is inside
def lit_things(names, say=print):
    """The models used: name -> [(tag, p, n, tri, uv, ao)], shaded in their own corners."""
    out = {}
    for n in names:
        build, near = room_things.THINGS[n]
        k = RoomKit(None, 1)
        build(k)
        pieces = k.pieces()
        p = np.concatenate([q[1] for q in pieces])
        nn = np.concatenate([q[2] for q in pieces])
        at = np.cumsum([0]+[len(q[1]) for q in pieces])
        solid = [q[0]['mat'] != mat('glass') and not q[0]['bits'] & (LIT | ALWAYS) for q in pieces]
        tri = np.concatenate([q[5]+a for q, a in zip(pieces, at)])
        skip = np.repeat([not v for v in solid], np.diff(at))
        ao = kit.lighten(p, nn, tri, np.ones(len(p)), .35, True, 32, .30, skip=skip) if any(solid) else np.ones(len(p))
        out[n] = [(t, q, m, tr, uv, ao[a:b] if ok else own) for (t, q, m, own, uv, tr), a, b, ok in zip(pieces, at[:-1], at[1:], solid)]
    return out


def corners(tag, p, n, ao, uv, lm, sheets, tiles):
    """Vertices of one piece."""
    v = np.zeros(len(p), VERTEX)
    if np.abs(p).max(initial=0) > 32.75:                     # millimetres in sixteen bits: what lies further would be pressed flat
        print(f'  TOO FAR: a piece of {tag["mat"]} reaches {np.abs(p).max():.1f} m from the middle of its room, 32.7 is the end', flush=True)
    v['p'] = np.rint(np.clip(p, -32.7, 32.7)*1000)
    v['n'] = np.rint(n*127)
    bits = tag['bits']
    if tag['pic']:
        kind, name = tag['pic']
        if kind == 'pic':
            l, u0, v0, u1, v1 = sheets[name]
            uv = np.stack([u0+(u1-u0)*uv[:, 0], v0+(v1-v0)*uv[:, 1]], 1)
            v['m'] = PICTURE | l | bits
        else:
            v['m'] = TILE | tiles[name] | bits
    else:
        v['m'] = tag['mat'] | bits
        uv = np.where(uv < -7.5, 0, uv)
    t = tag['tint']
    v['c'] = (t & 255, t >> 8 & 255, t >> 16 & 255, 255)
    v['ao'] = np.rint(np.clip(ao, 0, 1)*255)
    v['uv'] = uv
    v['lm'] = 0xFFFF if lm is None else np.where(lm >= 0, np.rint(np.clip(lm, 0, .9999)*65534), 0xFFFF)
    return v


def quaternion(R):
    """Of a turn given as rows (p@R), with its scale taken out: x y z w in the room's axes."""
    m = (R/np.linalg.norm(R, axis=1, keepdims=True)).T
    t = np.trace(m)
    if t > 0:
        s = math.sqrt(t+1)*2
        q = [(m[2, 1]-m[1, 2])/s, (m[0, 2]-m[2, 0])/s, (m[1, 0]-m[0, 1])/s, s/4]
    else:
        i = int(np.argmax(np.diag(m)))
        j, k = (i+1) % 3, (i+2) % 3
        s = math.sqrt(max(1+m[i, i]-m[j, j]-m[k, k], 1e-12))*2
        q = [0, 0, 0, (m[k, j]-m[j, k])/s]
        q[i], q[j], q[k] = s/4, (m[j, i]+m[i, j])/s, (m[k, i]+m[i, k])/s
    return q


def nav(k, s, cell=.2, body=.21, y=0.):
    """Where feet can go: a grid of a floor of the room, 1 free. What stops them upstairs is told by k.marks['open2'], a shape of
    the floor there is (shapely, x and z), if there is not one everywhere."""
    import shapely
    x0, z0 = -s.w/2, -WALL-s.d
    nx, nz = int(math.ceil(s.w/cell)), int(math.ceil((s.d+WALL)/cell))
    solid = [Polygon(c).buffer(0) for c, a, b, _ in k.solids if a < y+1.6 and b > y+.12]
    walls = box(-90, -90, 90, 90).difference(k.marks['open2'] if y >= 1 and 'open2' in k.marks else Polygon(k.marks['shape']).buffer(0) if 'shape' in k.marks else box(-s.w/2, -WALL-s.d, s.w/2, .5))
    block = unary_union(solid+[walls]).buffer(body)
    gx, gz = np.meshgrid(np.arange(nx), np.arange(nz), indexing='ij')
    free = ~shapely.contains_xy(block, x0+(gx+.5)*cell, z0+(gz+.5)*cell)
    return free.T.astype('u1'), nx, nz                        # [z][x]


def use_name(name):
    # Keep both the room and the passage number in a 16 byte USES field.
    if name.startswith('neck_') and '#' in name and len(name.encode()) > 16:
        room, number = name[5:].split('#')
        return ('n'+number+'_'+room).encode()
    return name.encode()


def pack(name, place, k, s, baked, things, out):
    """Adds one room to the tables of the file. out: dict of lists."""
    index = len(out['PLAN'])
    if k.works:
        out.setdefault('WORK', []).extend(np.array((name_.encode(), index, *values), WORK) for name_, *values in k.works)
    pieces = k.pieces()
    sheets, tiles = out['sheets'], out['tiles']
    groups = {}
    for i, q in enumerate(pieces):
        g = q[0]['group']
        groups.setdefault((WHAT.get(g, WHAT.get(g.rstrip('0123456789'), 1)), int(g[4:]) if g.startswith(('leaf', 'pane')) else -1), []).append(i)
    for (what, leaf), members in sorted(groups.items()):
        vs, ts, at = [], [], 0
        for i in members:
            tag, p, n, ao, uv, tri = pieces[i]
            if tag['mat'] == mat('glass') and what in (0, 1, 3):
                continue
            lm = baked.luv[baked.where[i]] if baked is not None and i in baked.where else None
            vs.append(corners(tag, p, n, ao, uv, lm, sheets, tiles))
            ts.append(tri+at)
            at += len(p)
        if not vs:
            continue
        store(out, vs, ts, index, what, leaf)
    lo, hi = (baked.lo, baked.hi) if baked is not None else (np.array([-s.w/2, 0, -WALL-s.d]), np.array([s.w/2, s.h, -WALL]))
    row = np.zeros((), PLAN)
    row['name'], row['lo'], row['hi'], row['eye'] = name.encode(), lo, hi, baked.eye if baked is not None else (0, 1.5, -s.d/2)
    row['w'], row['d'], row['h'], row['kind'] = s.w, s.d, max(k.marks['height'], k.marks.get('top', 0.)), KINDS.index(place['kind'])
    row['level'] = s.up, 0.
    row['light'] = index
    if baked is not None:
        row['dims'], row['air'] = baked.dims, len(out['AIR0'])//(4*4*3)
        a, b = (q.transpose(2, 1, 0, 3).reshape(-1, 6) for q in baked.air)               # z slowest
        t = np.zeros((3, len(a), 4), '<f4')
        t[0, :, :3], t[0, :, 3] = a[:, :3], a[:, 3]
        t[1, :, :3], t[1, :, 3] = b[:, :3], b[:, 3]
        t[2] = np.stack([a[:, 4], a[:, 5], b[:, 4], b[:, 5]], 1)
        out['AIR0'] += t.transpose(1, 0, 2).astype('<f4').tobytes()                      # nodes of 3 x 4 numbers
        for q in baked.pics:
            out['LGHT'].append(room_bake.bc6(q).tobytes())
        for q in baked.cube:
            out['CUBE'].append(cube_mips(q))
    for key, kind, items in (('LAMP', LAMP, [((*q.p,), q.r, q.c, 1 if q.name else 0) for q in k.lamps]),
                             ('WIND', WINDOW, [(q.o, q.door, q.u, q.clear, q.v, 0) for q in k.windows_]),
                             ('SEAT', SEAT, [(q.p, math.radians(q.yaw), q.way or q.p, q.high, ROLES.index(q.role), ACTS.index(q.act), q.table, NUMBER[q.post]) for q in k.seats]),
                             ('LEAF', LEAF, [(q.name.encode(), q.pivot, q.swing if q.slide else math.radians(q.swing), q.axis, int(q.slide)) for q in k.leaves]),
                             ('USES', USE, [(use_name(n), p, r) for n, p, r in k.uses])):
        f = {'LAMP': 'lamps', 'WIND': 'windows', 'SEAT': 'seats', 'LEAF': 'leaves', 'USES': 'uses'}[key]
        row[f] = len(out[key]), len(items)
        out[key] += [np.array(q, kind) for q in items]
    out['CUPS'] += [np.array(((*(q.cup or (0, 0, 0)),), float(q.cup is not None)), CUP) for q in k.seats]
    first = len(out['COPY'])
    for model in sorted({q[0] for q in k.copies}):
        for n, R, o, tint, seed in k.copies:
            if n == model:
                c = np.zeros((), COPY)
                c['p'], c['scale'], c['q'], c['tint'], c['seed'], c['model'], c['room'] = o, np.linalg.norm(R[0]), quaternion(R), tint, seed, out['models'][n], index
                out['COPY'].append(c)
    row['copies'] = first, len(out['COPY'])-first
    h = np.zeros((), HOURS)
    h['at'] = [tuple(place['hours'][d if len(place['hours']) == 7 else 0 if d == 0 else 1])+(0.,)*(4-len(place['hours'][d if len(place['hours']) == 7 else 0 if d == 0 else 1])) for d in range(7)]
    out['HOUR'].append(h)
    grid, nx, nz = nav(k, s)
    row['nav'], row['nx'], row['nz'] = len(out['NAVG']), nx, nz
    out['NAVG'] += grid.tobytes()
    if s.up:
        out['NAVG'] += nav(k, s, y=s.up)[0].tobytes()
    out['PLAN'].append(row)
    return index


def store(out, vs, ts, room, what, leaf):
    """Welds corners and keeps them; faces of glass come last in a model."""
    v, t = np.concatenate(vs), np.concatenate(ts)
    raw, back = np.unique(v.view('V24'), return_inverse=True)
    t = back.ravel()[t]
    order, first = np.unique(t.ravel(), return_index=True)
    o = order[np.argsort(first)]
    rank = np.empty(len(raw), np.int64)
    rank[o] = np.arange(len(o))
    v, t = raw[o].view(VERTEX), rank[t].astype('<u4')
    base, start = out['nv'], out['ni']
    out['VERT'].append(v)
    out['INDX'].append(t.ravel())
    out['nv'] += len(v)
    out['ni'] += t.size
    if room is not None:
        out['DRAW'].append(np.array((room, what, leaf, start, t.size, base, (0, 0)), DRAW))
    return start, t.size, base


def cube_mips(c):
    """Six faces and their smaller versions, each softer than the last, as BC6H."""
    raw, a = [], np.asarray(c, np.float32)
    while True:
        raw.append(np.concatenate([room_bake.bc6(f) for f in a]).tobytes())
        n = a.shape[1]
        if n <= 4:
            return b''.join(raw)
        # each step gathers a wider neighbourhood
        b = a.reshape(6, n//2, 2, n//2, 2, 3).mean((2, 4))
        if n//2 >= 8:
            p = np.pad(b, ((0, 0), (1, 1), (1, 1), (0, 0)), mode='edge')
            b = (p[:, :-2, 1:-1]+p[:, 2:, 1:-1]+p[:, 1:-1, :-2]+p[:, 1:-1, 2:]+2*b)/6
        a = b.astype(np.float32)


def bake(name, k, s, things, quick, say=print):
    """The light, from the last run if nothing has changed."""
    pieces = k.pieces()
    where = {}
    use = []
    for i, q in enumerate(pieces):
        if q[0]['group'] == ROOM or (q[0]['group'] == FRONT and q[0]['shade']):
            where[i] = len(use)
            tag = dict(q[0], dark=q[0]['dark'] or bool(q[0]['bits'] & (LIT | ALWAYS)))
            use.append((tag, *q[1:]))
    stuff = {n: [(dict(t, dyed=t['dyed']), p, m, tri) for t, p, m, tri, uv, ao in v if t['mat'] != mat('glass')] for n, v in things.items()}
    closed = name.startswith('kc_')
    code = hashlib.sha1((Path(__file__).parent/'room_bake.py').read_bytes()+repr((quick, SIDE, bool(k.marks.get('high')), closed)).encode())
    for t, p, n, ao, uv, tri in use:
        code.update(repr((t, )).encode()+p.tobytes()+tri.tobytes()+(ao.tobytes() if t['bits'] else b''))
    for n, R, o, tint, seed in k.copies:
        code.update(n.encode()+R.tobytes()+o.tobytes()+str(tint).encode())
    for n in sorted({c[0] for c in k.copies}):
        for t, p, m, tri in stuff[n]:
            code.update(p.tobytes())
    code.update(repr([astuple(q) for q in k.lamps]).encode())
    cache = kit.CACHE/f'light_{name}_{code.hexdigest()[:14]}.npz'
    if cache.exists():
        with np.load(cache, allow_pickle=True) as z:
            b = z['b'].item()
        r = room_bake.Bake()
        r.__dict__.update(b)
        r.where = where
        return r
    t = time.time()
    box_ = ((-s.w/2, 0., -WALL-s.d), (s.w/2, max(k.marks['height'], k.marks.get('top', 0.)), -WALL))
    if name.startswith('kc_') and use:
        box_ = (np.min([p.min(axis=0) for _, p, *_ in use], axis=0),
                np.max([p.max(axis=0) for _, p, *_ in use], axis=0))
    preview = closed and SIDE <= 256
    r = room_bake.bake(use, k.copies, stuff, k.lamps, box_, room_paint.average, side=SIDE, rays=12 if preview else 40 if quick else 192,
                       say=say, high=bool(k.marks.get('high')), closed=closed, rounds=1 if preview else 3)
    say(f'    light in {time.time()-t:.1f} s: lamps {r.spread[0]:.3f}, day {r.spread[1]:.3f}')
    kit.CACHE.mkdir(parents=True, exist_ok=True)
    tmp = cache.with_suffix(f'.{os.getpid()}.npz')
    np.savez(tmp, b=np.array(r.__dict__, dtype=object))
    os.replace(tmp, cache)
    r.where = where
    return r


def front_shade(k):
    """The outside of a front gets its corners darkened as every prop does."""
    at = [i for i, q in enumerate(k.tag) if q['group'] == FRONT and not q['bits'] & (LIT | ALWAYS)]
    if not at:
        return
    parts = [k.parts[i] for i in at]
    p, n = np.concatenate([q[0] for q in parts]), np.concatenate([q[1] for q in parts])
    cut = np.cumsum([0]+[len(q[0]) for q in parts])
    ao = kit.lighten(p, n, np.concatenate([q[5]+a for q, a in zip(parts, cut)]), np.ones(len(p)), 1.2, False, 32, .35)
    for i, a, b in zip(at, cut[:-1], cut[1:]):
        q = k.parts[i]
        k.parts[i] = (q[0], q[1], q[2], ao[a:b], q[4], q[5])


def main(src, dst, trr, *args):
    t0 = time.time()
    names = [a for a in args if '=' not in a and a not in ('quick', 'show')]
    quick = 'quick' in args
    show = 'show' in args
    town = lotsof.Town(src)
    lots = town.lots()
    print(f'{time.time()-t0:.1f} s, {len(lots)} fronts', flush=True)
    chosen, taken = [], set()
    for name, place in places(names).items():
        q, s, m, floor = choose(town, lots, name, place, taken, show=show)
        if show:
            continue
        taken.add(q.prism)
        k = RoomKit(s, 1)
        k.r = np.random.default_rng(5)
        place['build'](k)
        if len(k.marks.get('door', ())) > 1:                # a shutter, not a door: how wide, how high
            k.mark('gate', k.marks['door'][1], k.marks['door'][2], 0.)
        if place.get('early'):                              # so many hours before it opens somebody is at work in there
            k.mark('early', float(place['early']), 0, 0)
        front_shade(k)
        chosen.append((name, place, q, s, Frame(q, m, floor), k))
    if show:
        return
    print(f'{time.time()-t0:.1f} s built', flush=True)
    used = sorted({c[0] for *_, k in chosen for c in k.copies} | set(sum((list(p.get('spare', ())) for _, p, *_ in chosen), [])))
    things = lit_things(used)
    pics = {t['pic'] for *_, k in chosen for t in k.tag if t['pic']} | {q[0]['pic'] for v in things.values() for q in v if q[0]['pic']}
    layers, sheets = room_paint.sheet({n for kind, n in pics if kind == 'pic'})
    tl, tiles = room_paint.tiles({n for kind, n in pics if kind == 'tile'})
    out = {q: [] for q in ('VERT', 'INDX', 'DRAW', 'MODL', 'COPY', 'PLAN', 'LAMP', 'WIND', 'SEAT', 'LEAF', 'USES', 'LGHT', 'CUBE', 'HOUR', 'CUPS')}
    out['raw'] = sorted(set(sum((list(p.get('raw', ())) for _, p, *_ in chosen), [])))
    out.update(nv=0, ni=0, sheets=sheets, tiles=tiles, models={}, AIR0=bytearray(), NAVG=bytearray())
    for n in used:
        solid = [q for q in things[n] if q[0]['mat'] != mat('glass')]
        clear = [q for q in things[n] if q[0]['mat'] == mat('glass')]
        spans = []
        for part in (solid, clear):
            if not part:
                spans.append((0, 0, 0))
                continue
            at = np.cumsum([0]+[len(q[1]) for q in part])
            spans.append(store(out, [corners(t, p, m, ao, uv, None, sheets, tiles) for t, p, m, tri, uv, ao in part], [q[3]+a for q, a in zip(part, at)], None, 0, -1))
        # one base for both: the glass keeps its own
        r = max(float(np.linalg.norm(q[1], axis=1).max()) for q in things[n])
        out['models'][n] = len(out['MODL'])
        row = np.zeros((), MODEL)
        row['name'], row['first'], row['count'], row['clear'], row['nclear'], row['base'], row['r'], row['near'] = \
            n.encode(), spans[0][0], spans[0][1], spans[1][0], spans[1][1], spans[0][2], r, int(room_things.THINGS[n][1])
        row['pad'] = spans[1][2]
        out['MODL'].append(row)
    for name, place, q, s, f, k in chosen:                   # what a place changes about it: a neighbour's door, chairs outside
        if place.get('town'):
            place['town'](town, q, s, f, k)
    if any(n in SOLE for n, *_ in chosen):
        one_of_each(town, lots, {n: q.front for n, _, q, *_ in chosen})
    rows = np.zeros(len(chosen), ROW)
    for i, (name, place, q, s, f, k) in enumerate(chosen):      # a hall of the promenade, an arch: nobody's errand so far
        if q.place < 0 and (place['kind'] == 'arcade' or place.get('walk')):
            chosen[i] = (name, place, q._replace(place=door_step(town, f(k.marks['door'][0] if 'door' in k.marks else s.door, 0, .95), f(0, 0, 0)-f(0, 0, 1))), s, f, k)
    for i, (name, place, q, s, f, k) in enumerate(chosen):
        baked = bake(name, k, s, things, quick)
        pack(name, place, k, s, baked, things, out)
        o = f(0, 0, 0)
        above = town.above(q) if s.up else None
        rows[i] = (name.encode(), o, q.d, s.w, s.d, max(k.marks['height'], k.marks.get('top', 0.)), max(q.front, 0), max(q.cell, 0), len(q.names), q.place, k.marks.get('door', (999.,))[0], KINDS.index(place['kind']),
                   above[0] if above else s.side[0], above[1] if above else s.side[1], getattr(s, 'thing', -1))
        tri = sum(len(p[5]) for p in k.parts)
        print(f'  {name}: {tri} triangles, {len(k.copies)} things, {len(k.seats)} seats, {len(k.solids)} solids', flush=True)
    town.put(b'ROOM', rows)
    # Whoever goes out for a pint has to know that this is a public house now, and how many it holds.
    walk = town.get(b'WPLC', lotsof.PLACE).copy()
    for name, place, q, s, f, k in chosen:
        kind = dict(pub='pub', cafe='cafe', shop='shop', library='shop', arcade='cafe', church='church').get(place['kind'], place.get('walk'))
        if q.place >= 0 and kind:
            walk['kind'][q.place] = lotsof.KINDS.index(kind)
            walk['room'][q.place] = max(int(walk['room'][q.place]), sum(e.role not in ('serve', 'work') for e in k.seats)*2//3)
    town.put(b'WPLC', walk)
    print('carved', carve(town, [(q, s, f, k) for _, _, q, s, f, k in chosen]))
    town.write(dst)
    write(trr, out, layers, tl, next((a[7:] for a in args if a.startswith('people=')), None))
    print(f'{time.time()-t0:.1f} s, {Path(trr).stat().st_size/1e6:.1f} MB: {out["nv"]} corners, {out["ni"]//3} triangles, {len(layers)} sheets, {len(tl)} tiles')


def door_step(town, at, into):
    """A new row of WPLC: a place people can have on their minds, reached from the nearest walk. Its number."""
    from traffic import STEP, WAY
    walk, ways, steps = town.get(b'WPLC', lotsof.PLACE), town.get(b'WWAY', WAY), town.get(b'WPNT', STEP)
    x, best = np.array([at[0], at[2]]), None
    for i, w in enumerate(ways):
        if w['crossing'] >= 0:
            continue
        a = steps[w['first']:w['first']+w['count']]
        c = np.stack([a['x']*8., a['z']*8.], 1)
        if len(c) < 2 or np.abs(c-x).sum(1).min() > 60000:
            continue
        e = np.diff(c, axis=0)
        l = np.maximum(np.linalg.norm(e, axis=1), 1e-6)
        t = np.clip(((x-c[:-1])*e).sum(1)/l**2, 0, 1)
        h = c[:-1]+e*t[:, None]
        g = np.linalg.norm(x-h, axis=1)
        k = int(g.argmin())
        if best is None or g[k] < best[0]:
            side = e[k][0]*(x-h[k])[1]-e[k][1]*(x-h[k])[0]
            best = float(g[k]), i, float(np.r_[0, np.cumsum(l)][k]+t[k]*l[k]), math.copysign(float(g[k]), side)
    row = np.zeros(1, lotsof.PLACE)
    near = int(np.hypot(walk['x']-x[0], walk['z']-x[1]).argmin())
    row['x'], row['z'], row['way'], row['s'], row['d'], row['link'], row['zone'] = x[0], x[1], best[1], best[2], best[3], -1, walk['zone'][near]
    row['yaw'] = int(round(math.atan2(into[0], into[2])/math.tau*65536)) & 65535
    town.put(b'WPLC', np.concatenate([walk, row]))
    return len(walk)


OUTDOORS = {'Male_Adult_04', 'Male_Adult_05', 'Male_Adult_07', 'Male_Adult_10', 'Male_Adult_12', 'Medical_Male_02', 'Medical_Male_03', 'Construction_Male_02',
            'Construction_Male_07', 'Fire_Male_02', 'Sports_Male_02', 'Sports_Male_04', 'Police_Male_03', 'Police_Male_07', 'Security_Male_01', 'Female_Adult_04', 'Female_Adult_07', 'Medical_Female_02',
            'Medical_Female_03', 'Security_Female_01'}


def tidy(folder):
    """One byte a look of people.trp: 1 for somebody without hat, bag or coat, fit to stand behind a counter."""
    from people_looks import LOOK
    raw = Path(folder, 'people.trp').read_bytes()
    names = sorted((int(q.split()[0]), q.split()[1]) for q in Path(folder, 'people.names').read_text().splitlines() if q.strip())
    first = np.array([n for n, _ in names])
    keep = {'body', 'head', 'hair', 'glasses', 'bigglasses'}
    for i in range(struct.unpack_from('<I', raw, 8)[0]):
        tag, stride, at, size = struct.unpack_from('<4sIQQ', raw, 16+24*i)
        if tag == b'LOOK':
            out = bytearray()
            for q in np.frombuffer(raw[at:at+size], LOOK):
                parts = [names[int(np.searchsorted(first, m, 'right'))-1][1] for m in q['bit']['mesh'][:q['n']]]
                for bag in ('carrier', 'carrier_l'):        # everybody has these two for his shopping; they are out of sight
                    if bag in parts:
                        parts.remove(bag)
                out.append(all(p.split('.')[0] in keep and (p.split('.')[0] != 'body' or p[5:].split('+')[0] not in OUTDOORS) for p in parts))
            print(f'{sum(out)} of {len(out)} people may stand behind a counter')
            return bytes(out)
    return b''


def squeeze(tag, stride, raw):
    """src/city_rooms_pack.h unpacks it: blocks of a megabyte, each deflated by itself; before that corners as differences,
    byte beside like byte, and numbers of corners as steps."""
    how = {b'VERT': 1, b'INDX': 2, b'AIR0': 1}.get(tag, 0)
    a = np.frombuffer(raw, 'u1')
    if how == 1:
        a = a.reshape(-1, stride).copy()
        a[1:] -= a[:-1].copy()
        a = a.T
    elif how == 2:
        d = np.diff(np.frombuffer(raw, '<u4').astype('<i8'), prepend=0).astype('<i4')
        a = ((d << 1) ^ (d >> 31)).astype('<u4').view('u1').reshape(-1, 4).T
    a = a.tobytes()
    def one(i):
        z = zlib.compressobj(9, zlib.DEFLATED, -15)
        return z.compress(a[i:i+(1 << 20)])+z.flush()
    with ThreadPoolExecutor(6) as pool:                     # zlib lets the others run meanwhile
        parts = list(pool.map(one, range(0, len(a), 1 << 20)))
    return how, b''.join(struct.pack('<I', len(p)) for p in parts)+b''.join(parts), len(parts)


def most_rooms():
    """How many the game takes (src/city_rooms_data.h). With more it would refuse the whole file."""
    return int(re.search(r'kMostRooms = (\d+)', (Path(__file__).resolve().parents[2]/'src/city_rooms_data.h').read_text()).group(1))


def write(path, out, layers, tl, folk=None):
    if len(out['PLAN']) > most_rooms():
        sys.exit(f"{len(out['PLAN'])} rooms, the game takes {most_rooms()}: kMostRooms in src/city_rooms_data.h")
    from textures import encode
    conv = os.environ.get('TEXCONV') or str(Path.home()/'tools/texconv/texconv.exe')
    code = hashlib.sha1(b'7 1'+b''.join(np.asarray(q).tobytes() for q in layers+tl)).hexdigest()[:14]
    cache = kit.CACHE/f'sheets_{code}.npz'
    if cache.exists():
        with np.load(cache, allow_pickle=True) as z:
            a, b = z['a'].item(), z['b'].item()
    else:
        # Letters want the better code; papers and carpets do with half as much.
        enc = [encode([q.convert('RGBA') for q in v], conv, True, *how) if v else [] for v, how in ((layers, ('BC7', 16)), (tl, ('BC1', 8)))]
        a, b = (b''.join(q[m] for m in range(n) for q in e) for e, n in zip(enc, (8, 10)))
        kit.CACHE.mkdir(parents=True, exist_ok=True)
        np.savez(cache, a=np.array(a, object), b=np.array(b, object))
    kinds = dict(DRAW=DRAW, MODL=MODEL, COPY=COPY, PLAN=PLAN, LAMP=LAMP, WIND=WINDOW, SEAT=SEAT, LEAF=LEAF, USES=USE, HOUR=HOURS, CUPS=CUP)
    sec = [(b'VERT', 24, np.concatenate(out['VERT']).tobytes()), (b'INDX', 4, np.concatenate(out['INDX']).tobytes())]
    sec += [(n.encode(), t.itemsize, np.array(out[n], t).tobytes()) for n, t in kinds.items()]
    if out.get('WORK'):
        sec.append((b'WORK', WORK.itemsize, np.array(out['WORK'], WORK).tobytes()))
    air = np.frombuffer(bytes(out['AIR0']), '<u4') & 0xFFFFF000     # the light of the air to a part in two thousand: more is noise, and dear
    sec += [(b'AIR0', 48, air.tobytes()), (b'NAVG', 1, bytes(out['NAVG'])), (b'LGHT', 16, b''.join(out['LGHT'])), (b'CUBE', 16, b''.join(out['CUBE'])), (b'SHEE', 16, a), (b'TILE', 8, b)]
    raw = b''                                               # pictures the game itself moves about: name, size, pixels
    for n in out['raw']:
        im = np.asarray(room_paint.draw(n).convert('RGBA'))
        raw += struct.pack('<16s4I', n.encode(), im.shape[1], im.shape[0], im.nbytes, 0)+im.tobytes()
    sec += [(b'RAWP', 1, raw), (b'WORD', 1, b'\n'.join(p.read_bytes().rstrip() for p in sorted(Path(__file__).parent.glob('rooms_words*.txt')))+b'\0')]
    if folk and Path(folk, 'people.names').exists():
        sec.append((b'TIDY', 1, tidy(folk)))
    head = struct.pack('<8s6I', b'TRROOMS2', len(sec), SIDE, len(layers), len(tl), len(out['PLAN']), 64)
    pos, table, body = len(head)+32*len(sec), b'', []
    for tag, stride, raw in sec:
        pos = (pos+15) & ~15
        how, packed, blocks = squeeze(tag, stride, raw)
        table += struct.pack('<4sIQQII', tag, stride, pos, len(raw), how, blocks)
        body.append((pos, packed))
        pos += len(packed)
        print('   ', tag.decode(), len(raw)//stride, f'{len(raw)/1e6:.2f} MB > {len(packed)/1e6:.2f}', end='')
    with open(path, 'wb') as f:
        f.write(head+table)
        for p, raw in body:
            f.write(b'\0'*(p-f.tell()))
            f.write(raw)
    print()


if __name__ == '__main__':
    main(*sys.argv[1:])
