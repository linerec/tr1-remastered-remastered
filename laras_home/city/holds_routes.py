"""Street starts, crossings and the six climbs."""
from collections import Counter
from math import atan2, cos, hypot, pi, sin
from random import Random

import numpy as np
import shapely as g
from shapely.geometry import Point

import holds_roofs
from holds_things import FINDS, rgb, M

LEDGE, PIPE, LADDER, BAR, LINE, AWNING, BEAM, ROPE = range(8)
TOP, HANDS, LOOSE, WET, SOUND, ROUTE = 1, 2, 4, 8, 16, 32
NONE, PROP = 0xffffffff, 1 << 31
S = 1024


def xyz(p, y):
    return float(p[0]), float(y), float(p[1])


def angle(n):
    return atan2(n[0], -n[1])


def at(t, u, v):
    q = Point(u*S, v*S)
    return int(t.roofs.nearest(q))


def fixture(t, style, p, y, n, measure=0, size=1., tint=0xffffffff, far=36):
    t.extra.append(((style, measure), xyz(p, y), angle(n), size, tint, far))
    return PROP+len(t.th)+len(t.extra)-1


def vertical(t, p, n, base, top, style, owner, route=False, stand=True):
    """Keep a continuous run across HCEL cuts. A joint never looks like the top."""
    height = top-base
    if height < 400:
        return
    kind = PIPE if style == 'drain' else ROPE if style == 'fall' else LADDER
    tint = (rgb(46, 58, 57), rgb(77, 79, 77), rgb(71, 54, 48), rgb(39, 48, 59))[int(p.sum())%4]
    # Sections on tall buildings keep the model's diameter and tread pitch near their nominal sizes.
    count = max(1, round(height/4530)) if style not in ('stage', 'escape') else 1
    run = height/count
    nominal = max(640, round(run/512)*512)
    for j in range(count):
        prop = fixture(t, style, p, base+j*run, n, nominal, run/nominal, tint if kind == PIPE else 0xffffffff, 45 if route else 25)
    flags = (TOP if stand else 0) | (ROUTE if route else 0) | (WET if kind == PIPE else 0)
    if style != 'trellis':
        flags |= SOUND
    t.put(xyz(p, base), xyz(p, top), n, kind, flags, owner if owner != NONE else prop)
    if style in ('stage', 'escape'):
        unit = M*run/nominal
        w = (2.6 if style == 'stage' else 1.32)*unit
        d = np.array([-n[1], n[0]])
        for k in np.arange(2.35, height/unit, 2.35):
            y = base+k*unit
            edge = p+n*.68*unit
            t.put(xyz(edge-w*d, y), xyz(edge+w*d, y), n, BEAM, TOP | (flags & ROUTE), prop, .8*unit)
            for s in (-1, 1):
                t.floor(p+s*w*d+n*.28*unit, p+s*.43*unit*d+n*.28*unit, y, y, .38*unit, 48)


def cross(t, a, b, y, z, style, route=False):
    if z > y:
        a, b, y, z = b, a, z, y
    length = hypot(*(b-a))
    d = (b-a)/length
    n = np.array([d[1], -d[0]])
    grade = round((z-y)*100/length)
    end = y+grade*.01*length
    for k in range(12):
        p, q = (a+(b-a)*j/12 for j in (k, k+1))
        if not t.clear(p, q, y+(end-y)*(k+1)/12-12, y+(end-y)*k/12+780, 90):
            return False
    if style != 'boards':
        for p, h in ((a, y), (b, end)):
            fixture(t, 'post', p, h, n, far=32)
    owner = fixture(t, style, a, y, n, grade, length/(4*M), far=52)
    flags = ROUTE if route else 0
    if style == 'boards':
        width = length*.17
        t.put(xyz(a, y), xyz(b, end), (0, 0), BEAM, TOP | flags, owner, width)
        t.floor(a, b, y, end, width/2, 80)
    else:
        t.put(xyz(a, y), xyz(b, end), (0, 0), LINE, flags | (SOUND if style == 'wire' else WET), owner)
    return True


def bracket(t, p, y, n, style, route=False):
    d = np.array([-n[1], n[0]])
    c = p+n*.86*M
    a, b = c-.82*M*d, c+.82*M*d
    if not t.clear(a, b, y-930, y+200, 130):
        return
    owner = fixture(t, style, p, y, n)
    t.put(xyz(a, y), xyz(b, y), n, BAR, SOUND | (ROUTE if route else 0), owner)


def starts(t):
    graph, block, gaps = holds_roofs.links(t)
    own = Counter()
    rng = Random(198703)
    stages = set()
    occupied = []
    for i in sorted(t.home):
        faces = list(t.faces[i])
        rng.shuffle(faces)
        faces.sort(key=lambda f: t.preference.get(tuple(f[0]), 0))
        side = list(faces)
        need = 2 if len(block[i]) < 2 or i in t.marked or all(t.top[j] > t.top[i] for j in block[i]) else 1
        for a, b, n, name in side+side:
            if own[i] >= need:
                break
            length = hypot(*(b-a))
            d = (b-a)/length
            urban = name in ('coping', 'balustrade', 'capping', 'deco_top')
            route = i in t.marked
            options = [.27, length/M-.27, .74, length/M-.74, length/M*.5]
            if rng.random() < .5:
                options[:2] = options[:2][::-1]
            if urban and len(stages) < 2 and length > 6*M and not route and 3360 < t.top[i]-t.ground(a) < 9200:
                options.insert(0, length/M*.5)
            options += [length/M*f for f in (.15, .85, .25, .75, .4, .6)]
            for offset in options:
                if not .24 < offset < length/M-.24:
                    continue
                wall = a+d*offset*M
                y = t.top[i]
                ground = t.ground(wall+n*280)
                if y-ground < 370:
                    continue
                if any(hypot(*(wall-o)) < 1150 for o in occupied[-12:]):
                    continue
                if not t.clear(wall+n*85, wall+n*460, ground+90, y+100, 225, i):
                    continue
                if not t.clear(wall-n*95, wall-n*375, y, y+780, 165, i):
                    continue
                if not t.houses[i].covers(Point(wall-n*355)):
                    continue
                style = 'drain'
                if urban and (own[i] or rng.random() < .74):
                    style = 'rungs'
                    if 3600 < y-ground < 8800 and rng.random() < .26 and t.clear(wall+n*390-d*640, wall+n*390+d*640, ground, y, 395, i):
                        style = 'escape'
                elif not urban and rng.random() < .1 and y-ground < 4800 and not route:
                    style = 'trellis'
                if len(stages) < 2 and not route and i not in stages and urban and 3360 < y-ground < 9200 and min(offset, length/M-offset) > 2.82 and t.clear(wall+n*420-d*1210, wall+n*420+d*1210, ground, y, 403, i):
                    stages.add(i)
                    style = 'stage'
                lip = t.eaves[i, tuple(a)]
                if style == 'drain':
                    if y-lip > 395:
                        style = 'rungs'
                    else:
                        y = min(y+285, lip-12)
                p = wall+n*(96 if style == 'drain' else 142)
                vertical(t, p, n, ground, y, style, i, route)
                own[i] += 1
                occupied.append(wall)
                if style == 'drain' and not route and rng.random() < .14:
                    c = wall+d*(585 if offset < length/M/2 else -585)+n*226
                    if t.clear(c, c, ground, ground+540, 380, i):
                        if rng.random() < .5:
                            prop = fixture(t, 'bins', c, ground, n, far=19)
                            for x, height in ((-.41, .86), (.38, 1.05)):
                                e = c+d*x*M
                                t.floor(e-d*124, e+d*124, ground+height*M, ground+height*M, 125, height*M)
                        else:
                            fixture(t, 'crate', c, ground, n, far=21)
                            t.floor(c-d*156, c+d*156, ground+300, ground+300, 156, 300)
                if urban and length > 2200 and rng.random() < .24:
                    bracket(t, (a+b)/2, ground+1440, n, 'hoist')
                break
    # Podiums and stepped office blocks. Follow a setback from the roof immediately below it.
    for i in sorted(t.home):
        if own[i] or t.low[i] < t.ground(t.houses[i].representative_point().coords[0])+700:
            continue
        for base in (None, t.low[i]):
            for a, b, n, name in t.faces[i]:
                for u in (.25, .65, .1, .9, .5, .33, .66):
                    p = a+(b-a)*u+n*180
                    y = base if base is not None else t.ground(p)
                    if base is not None and not any(j in t.home and abs(t.top[j]-base) < 110
                                                    for j in t.roofs.query(Point(p), predicate='within')):
                        continue
                    if t.clear(p, p, y+1, t.top[i]+700, 136, i):
                        vertical(t, p, n, y, t.top[i], 'rungs', i)
                        if base is None:
                            own[i] += 1
                        break
                else:
                    continue
                break
            else:
                continue
            break
    # The last return of a very thin end terrace may have only a short length with room for both feet.
    for group in holds_roofs.groups(t.home, block):
        if sum(own[i] for i in group) >= 2:
            continue
        for i in group:
            if t.reserved.covers(t.houses[i]):
                continue
            for a, b, n, name in t.faces[i]:
                for u in np.arange(.05, .96, .05):
                    wall = a+(b-a)*u
                    p = wall+n*168
                    base = t.ground(p)
                    if any(hypot(*(wall-o)) < 780 for o in occupied):
                        continue
                    if not t.houses[i].covers(Point(wall-n*320)):
                        continue
                    if not t.clear(p, p+n*240, base+70, t.top[i]+760, 148, i):
                        continue
                    if not t.clear(wall-n*165, wall-n*320, t.top[i], t.top[i]+762, 100, i):
                        continue
                    vertical(t, p, n, base, t.top[i], 'rungs', i)
                    own[i] += 1
                    occupied.append(wall)
                    if sum(own[j] for j in group) >= 2:
                        break
                if sum(own[j] for j in group) >= 2:
                    break
    for p, y, n in t.shops[::9]:
        bracket(t, p, y, n, 'lamp')
    _, _, gaps = holds_roofs.links(t, 3600)
    linked = set()
    for i, j, a, b in gaps:
        if i in t.marked or j in t.marked or i in linked or j in linked or rng.random() > .55:
            continue
        y, z = t.top[i], t.top[j]
        if abs(y-z) < 360:
            ok = cross(t, a, b, y+100, z+100, 'boards')
        elif abs(y-z) < min(970, .42*hypot(*(a-b))):
            ok = cross(t, a, b, y+520, z+520, rng.choice(('wire', 'linen', 'flags')))
        else:
            continue
        if ok:
            linked.update((i, j))
    print('street starts', sum(own.values()), len(own), 'houses, reached', len(holds_roofs.reachable(own, graph)),
          'of', len(t.home), 'scaffolds', sorted(stages), flush=True)


def finds(t):
    rng = Random(1971)
    homes = list(sorted(t.flat))
    rng.shuffle(homes)
    out = []
    for i in homes:
        if len(out) >= round(len(t.home)/10):
            break
        deck = g.union_all(t.flat[i]).buffer(-535)
        if deck.is_empty:
            continue
        y = t.top[i]
        for p in (deck.representative_point(), deck.centroid, *[a.centroid for a in t.flat[i]]):
            if not deck.covers(p):
                continue
            c = np.array([p.x, p.y])
            if not t.clear(c, c, y, y+1000, 535, i):
                continue
            name = FINDS[len(out)%len(FINDS)]
            n = t.faces[i][0][2]
            owner = fixture(t, name, c, y+3, n, far=19)
            out.append(dict(kind=name, x=round(p.x/S-180, 4), z=round(1024-p.y/S, 4),
                            y=round(y+3, 2), roof=int(i), thing=owner-PROP))
            break
    return out

def shows(t):
    t.marked.update(at(t, x, z) for x, z in [(209, 269), (212, 275), (212, 282), (219, 277)])
    t.marked.update(at(t, 65, v) for v in (189, 186, 183, 180, 177, 174, 171))
    t.marked.add(at(t, 220.1, 278))
    # High Street. The upper yards turn away from the river. Cross the printers' lane twice.
    for x, z, u, v, style in ((214.67, 283.8, 218.25, 283.8, 'boards'), (214.43, 277., 218.1, 277., 'flags')):
        a, b = np.array([x, z])*S, np.array([u, v])*S
        rise = 310 if style == 'boards' else 530
        y, h = t.top[at(t, x, z)], t.top[at(t, u, v)]
        ok = cross(t, a, b, y+rise, h+rise, style, True)
        if not ok:
            raise ValueError('blocked market crossing: '+style)
    # The quay side of the corner house.
    i = at(t, 209, 269)
    a, b = np.array([207.161, 266.571])*S, np.array([211.08, 265.795])*S
    d = (b-a)/hypot(*(b-a))
    n = np.array([d[1], -d[0]])
    p = a+410*d+135*n
    if t.clear(p, p, t.ground(p)+10, t.top[i], 171, i):
        vertical(t, p, n, t.ground(p), t.top[i], 'rungs', i, True)
    bracket(t, a+d*1120, t.ground(p)+1300, n, 'lamp', True)
    # Rear of the terrace. A drying run between two kitchen returns.
    for i in sorted(t.home):
        c = t.houses[i].centroid
        if 68.3 < c.x/S < 71 and 175 < c.y/S < 186:
            t.marked.add(i)
    returns = sorted([i for i in t.marked if 68.3 < t.houses[i].centroid.x/S < 71], key=lambda i: t.houses[i].centroid.y)
    if len(returns) >= 2:
        i, j = returns[:2]
        f = t.houses[i].centroid
        q = t.houses[j].centroid
        a, b = np.array([f.x, f.y]), np.array([q.x, q.y])
        cross(t, a, b, t.top[i]+540, t.top[j]+540, 'linen', True)
    i = at(t, 65, 189)
    p = np.array([68.43, 189.84])*S
    if t.clear(p, p, t.ground(p)+30, t.top[i], 180, i):
        vertical(t, p, np.array([1., 0.]), t.ground(p), t.top[i], 'trellis', i, True)
    for k, row in enumerate(t.rows):
        a, b, n, kind, flags, room, owner, pad = row
        if owner in t.marked or owner == NONE and 68 < a[0]/S < 73 and 170 < a[2]/S < 191:
            t.rows[k] = a, b, n, kind, flags | ROUTE, room, owner, pad

    def frame(x, z, yaw):
        d = np.array([cos(yaw*pi/180), sin(yaw*pi/180)])
        n = np.array([d[1], -d[0]])
        return lambda u, v: np.array([x, z])*S+M*(u*d+v*n), d, n

    def rail(a, b, y, width, owner=NONE):
        if not t.clear(a, b, y-20, y+850, 50):
            return
        t.put(xyz(a, y), xyz(b, y), (0, 0), BEAM, TOP | SOUND | ROUTE, owner, width)
        t.floor(a, b, y, y, width/2, 70)

    # The south west tower has no spire. Work from the outside of its angle buttresses.
    pos, d, n = frame(172., 276., 14.)
    i = at(t, 159.6, 268.8)
    datum = t.top[i]-18*M
    y = datum+33*M
    for u in (-36.52, -28.68):
        p = pos(u, 15.73)
        vertical(t, p, n, t.ground(p), datum+11.6*M, 'rungs', i, True)
        vertical(t, p, n, datum+11.6*M, y, 'fall', i, True)
        for h, off in ((11.6, 15.53), (20.6, 15.18), (29., 14.83)):
            c = pos(u, off)
            t.edge(c-d*270, c+d*270, n, datum+h*M, i, HANDS | ROUTE)
    for h in (1.9, 11.9, 20.7, 21.3):
        t.edge(pos(-35.9, 14.27), pos(-29.3, 14.27), n, datum+h*M, i, HANDS | ROUTE)
    vertical(t, pos(-30.1, 14.36), n, t.ground(pos(-30.1, 14.36)), y, 'drain', i, True)
    rail(pos(-36.1, 13.6), pos(-29.1, 13.6), y, 488, i)
    t.edge(pos(-36., 14.2), pos(-29., 14.2), n, y+1.6*M, i, TOP | ROUTE)
    for h in (11.6, 20.6, 29., 33.):
        a, b = pos(-36.55, 15.72), pos(-28.65, 15.72)
        # Narrow timber walks around the bells, supported at the two buttresses.
        cross(t, a, b, datum+h*M, datum+h*M, 'boards', True)
    for u in (-35., -30.1):
        cross(t, pos(u, 15.72), pos(u, 13.42), y, y, 'boards', True)
    # Kingsmere Central, up the west wing, then round the side of the dial.
    pos, d, n = frame(260, 420, 4.)
    wing, clock = at(t, 251.7, 411.3), at(t, 247, 409.3)
    roof = 17.9*M
    t.floor(pos(-28.9, 19), pos(-15.1, 19), roof, roof, 4.45*M)
    for x in (-26.4, -16.1):
        p = pos(x, 26.56)
        vertical(t, p, n, t.ground(p), 13.3*M, 'drain' if x < -20 else 'rungs', wing, True)
        # Iron service ladder over the attic pitch.
        p = pos(x, 26.36)
        vertical(t, p, n, 13.3*M, roof, 'rungs', wing, True)
        cross(t, pos(x, 26.36), pos(x, 23.2), roof, roof, 'boards', True)
    t.edge(pos(-29., 26.41), pos(-13., 26.41), n, 13.3*M, wing, TOP | ROUTE)
    for h in (6.72, 7.62, 14.12, 21.32, 22.7, 30.7):
        t.edge(pos(-36., 26.62 if h < 22 else 27.22), pos(-29., 26.62 if h < 22 else 27.22),
               n, M*h, clock, HANDS | ROUTE)
    vertical(t, pos(-28.24, 21.7), d, roof, 30.7*M, 'rungs', clock, True)
    vertical(t, pos(-36.82, 20.3), -d, 0., 30.7*M, 'rungs', clock, True)
    for h in (22.7, 30.7):
        cross(t, pos(-36.8, 19.), pos(-28.2, 19.), h*M, h*M, 'boards', True)
        for x in (-36.8, -28.2):
            cross(t, pos(x, 19.), pos(x, 26.9), h*M, h*M, 'boards', True)

    # The landward portal of the working gantry. Nothing on a moving load.
    def things(names):
        for j, q in enumerate(t.th):
            name = t.names[int(q['mesh'])-t.head[3]]
            if name in names:
                u, base, v = map(float, q['p'])
                yield j, name, base, frame(u/S, v/S, int(q['yaw'])*360/65536)

    for j, name, y, (pos, d, n) in things(('gantry', 'gantry_idle')):
        for s in (-1, 1):
            p = pos(s*8.2, -22.17)
            vertical(t, p, -n, t.ground(p), y+30.1*M, 'rungs' if s < 0 else 'fall', PROP+j, True)
            bracket(t, pos(s*8.2, -21.76), y+14.41*M, -n, 'hoist', True)
        for h in (3.3, 14.4, 30.1):
            rail(pos(-8.45, -21), pos(8.45, -21), y+h*M, 434, PROP+j)
        for s in (-1, 1):
            rail(pos(s*8.2, -21), pos(s*8.2, -3), y+14.4*M, 434, PROP+j)
            for level in (14.4, 30.1):
                cross(t, pos(s*8.2, -22.24), pos(s*8.2, -21.), y+level*M, y+level*M, 'boards', True)
    for j, name, y, (pos, d, n) in things(('stack_a', 'stack_b')):
        i = int(t.roofs.nearest(Point(pos(0, 0))))
        p = pos(10.5, 8.)
        if t.clear(p, p, y+20, t.top[i], 125):
            vertical(t, p, n, t.ground(p), t.top[i], 'rungs', i, True)
            t.edge(pos(-12.3, 7.63), pos(12.3, 7.63), n, t.top[i], i, TOP | ROUTE | SOUND)
    # Outer maintenance stringers, clear of the moving cars on both sides of the axle.
    for j, name, y, (pos, d, n) in things(('wheel_frame',)):
        fixture(t, 'wheel_steps', pos(0, 0), y, n, far=50)
        for s in (-1, 1):
            normal = n*s
            for side in (-1, 1):
                a = pos(side*7.86, s*6.31)
                b = pos(side*4.1, s*5.26)
                c = pos(side*.35, s*4.53)
                for p, q, h, k in ((a, b, 0., 9.66), (b, c, 9.66, 21.)):
                    t.put(xyz(p, y+h*M), xyz(q, y+k*M), normal, LADDER, ROUTE | SOUND | (TOP if k == 21 else 0), PROP+j)
            rail(pos(-4.6, s*4.212), pos(4.6, s*4.212), y+9.835*M, 151, PROP+j)
            rail(pos(-.85, s*4.12), pos(.85, s*4.12), y+21.89*M, 291, PROP+j)
    pos, d, n = frame(337.4, 87.5, -4.)
    for s in (-1, 1):
        a, b = pos(.05, s*5.45), pos(2.3, s*5.45)
        if t.dry(a, b):
            t.put(xyz(a, 2.18*M), xyz(b, 2.18*M), s*n, BAR, SOUND | ROUTE, NONE)
