"""run.py fit_j_line2 OLD NEW. Eight ways across the installed town.
The upper wire takes the hands. The bearer below takes the feet.
Survey marks are u, v, height in metres and the two measured bearing seats.
"""
from math import ceil, cos, sin, radians
from pathlib import Path
import sys

import numpy as np
import holds as h
from kit import Kit, M, rgb
from toykit import Toys
from fit_j_gaps import WORDS

X, Y, Z = np.eye(3)
iron = ('metal', rgb(58, 70, 72))
zinc = ('alu', rgb(132, 141, 137))
rope = ('wood', rgb(144, 111, 76))
cream = ('gloss', rgb(224, 217, 189))
brick = ('gloss', rgb(145, 57, 42))
green = ('gloss', rgb(40, 93, 83))
blue = ('gloss', rgb(53, 90, 123))
cloth = ('fabric', rgb(190, 175, 150))
boards = [('wood', rgb(*c)) for c in ((127, 100, 80), (147, 123, 102), (116, 96, 79), (157, 133, 107))]

# The two numbers after each height are the feet of the trestle, left and right.
# None follows the terrain. Leave the road clear under the middle spans.
routes = {
    'flowers': [
        (195.1, 294.2, 9.8, None, None), (191.6, 291.25, 9.05, 5.45, 7.94),
        (183.5, 286.9, 7.1, None, None), (179.5, 288, 6.4, None, None)],
    'buoy': [
        (178.2, 268.5, 26.4, 21.9, 23.1), (189.4, 259.9, 14.4, None, None),
        (190.7, 238, 4.5, None, None), (191.4, 234.3, 3.7, None, None)],
    'post': [
        (208.7, 328.8, 23.3, 17.2, 17.6), (207.4, 347, 23.3, 19.9, 19.9),
        (208.1, 352.7, 23.3, 20.7, 22.5), (214, 374, 19.6, 16.7, 17.5),
        (221, 391.3, 17.8, 9.3, 11.1), (238.2, 400.5, 14.8, 5.6, 6.9),
        (244, 404.6, 14, 8.9, 8.9), (254, 405.5, 7.6, 4.3, None)],
    'relay': [
        (274.1, 418.4, 32.6, 22.7, 21.7), (282.2, 410.1, 32.6, 30.2, 30.1),
        (300, 400, 20, None, None), (317, 393, 12.8, None, None),
        (343.7, 384, 10.4, 6.95, 6.95), (365, 383, 9.5, None, None),
        (382.9, 376.7, 7.3, None, None)],
    'steam': [
        (398.65, 312, 10.1, 7.9, 7.9), (399, 305.6, 10.1, None, None),
        (399, 295, 10.1, None, None), (399, 286.7, 10.1, 8.96, 8.96)],
    'sail': [
        (344, 128.8, 10.4, None, None), (344.8, 124.4, 10, 8.65, 8.04),
        (344.8, 115, 7, None, None), (342.7, 101, 5, None, None),
        (340, 89.5, 3.2, 1.04, 1.04)],
    'airer': [
        (18, 76, 68.8, 67.1, 67.1), (27.8, 61, 64.3, 62.85, 62.85),
        (27.8, 56.4, 64.3, 62.85, 62.85), (26, 41.8, 57.2, 56.2, 56.2)]
}


def flat(d):
    q = d*([1, 0, 1])
    return q/np.linalg.norm(q)


def marks(rows):
    return np.array([[u*1024, y*M, v*1024] for u, v, y, *_ in rows])


def pier():
    # Follow the three widths of the south fascia, clear of the bathing steps.
    a = radians(-4)
    f = np.array([cos(a), 0, sin(a)])
    side = np.cross(Y, f)
    origin = marks([(337.4, 87.5, 1.1)])[0]
    return np.array([origin + (x*f+z*side+.51*Y)*M for x, z in
                     [(2, 6.29), (49, 6.29), (102.5, 6.29), (107.55, 13.79),
                      (128.45, 13.79), (133.5, 6.29), (181.46, 6.29), (187.54, 21.79), (235.5, 21.79)]])


class Works(Toys):
    def __init__(self, old):
        super().__init__(old, checks='off')
        self.grips = []
        self.titles = []
        self.stations = {}

    def grip(self, a, b, kind, width=0, normal=X*0):
        cuts = np.linspace(a, b, 1+ceil(np.linalg.norm(b-a)/4020))
        for i, (p, q) in enumerate(zip(cuts, cuts[1:])):
            flags = h.ROUTE | h.SOUND
            if kind == h.LEDGE or (kind == h.LADDER and i == len(cuts)-2):
                flags |= h.TOP
            self.grips.append((p, q, normal[::2], kind, flags, width*M, h.NONE, 0))

    def solid(self, a, b, width, depth, matter=11):
        self.collision.append((a[::2], b[::2], width*M/2, a[1]-depth*M, a[1], matter))

    def fit_part(self, key, p, m, bed, stuff):
        # A folded sheet or a coil of net at the edge of the platform.
        # Its fixed frame and the working span belong to this same toy.
        name = 'way_'+key
        self.soft(bed+M*np.array([-.42, -.18, -.42]), bed+M*np.array([.42, 0, .42]),
                  depth=.08, stuff=stuff, use=[], name=name)
        self._mesh(name, p, m, 3)
        row = list(self.add[-1])
        row[5:7] = len(self.things)+len(self.props)-1, 1
        self.add[-1] = tuple(row)

    def finish(self):
        if self.closed:
            return
        assert len(self.props) <= 60
        old = np.frombuffer(self.sec[b'HOLD'], h.HOLD)
        rows = np.concatenate((old, np.array(self.grips, h.HOLD)))
        x, z = ((rows['a']+rows['b'])[:, ::2]/8192).astype(int).T
        cell = 128*z+x
        order = np.argsort(cell, kind='stable')
        self.sec[b'HOLD'] = rows[order].tobytes()
        self.sec[b'HCEL'] = np.searchsorted(cell[order], np.arange(129*129)).astype('<u4').tobytes()
        self.sec[b'GWRD'] += b''.join(self.titles)
        super().finish()
        print('line2', len(self.props), 'things', len(self.collision), 'walls',
              len(self.grips), 'grips', sum(len(t)//3 for _, v, t, s in self.models), 'triangles')


def frame():
    m = Kit()
    m.R[2, 2] = -1
    return m


def bundle(m, centre, fabric):
    for i in range(3):
        d = centre-(.175-i*.062)*Y
        m.bars(d-.405*X, d+.405*X, .81, fabric, .058, caps=True)
    for z in (-.26, .26):
        a = centre+z*Z-.016*Y
        m.line([a-.414*X-.15*Y, a-.414*X, a+.414*X, a+.414*X-.15*Y], .032, rope)


def ladder(k, m, p, at, side, height, paint):
    n = np.cross(Y, side)
    for j in (-1, 1):
        q = at+.29*j*side
        m.bars(q-height*Y, q+.65*Y, .054, paint, caps=True)
        m.bars(q-.08*Y, q-.08*Y-.31*n, .049, zinc)
    for t in np.arange(.15, height-.04, .28):
        q = at-t*Y
        m.bars(q-.29*side, q+.29*side, .036, zinc)
    k.grip(p+(at-height*Y)*M, p+at*M, h.LADDER, normal=n)


def landing(k, m, p, f, side, row, paint, key, i):
    # Open ends, rungs down the outer face. The two legs can sit on different roofs.
    for j in range(12):
        c = (j-5.5)*.28*side-.066*Y
        m.bars(c-f*2.34, c+f*2.34, .272, boards[j%4], .132, caps=True)
    k.solid(p-2.34*M*f, p+2.34*M*f, 3.36, .132, 10)
    # Leave the existing moving post bag room to pass under the north edge.
    post_belt = key == 'post' and i+1 == len(routes[key])
    for j, base in zip((-1, 1), row[3:]):
        foot = (.72 if post_belt and j < 0 else 1.25)*j*side
        x, y, z = p+foot*M
        depth = (y-k.ground(x, z))/M+.12 if base is None else y/M-base
        depth = max(.31, depth)
        m.bars(foot-2.32*f-.21*Y, foot+2.32*f-.21*Y, .13, iron, .16)
        m.bars(foot-depth*Y, foot-.16*Y, .26, paint, caps=True)
        k.solid(p+(foot-.13*f)*M, p+(foot+.13*f)*M, .26, depth)
        for end in (-1, 1):
            m.bars(foot-Y*min(depth, 1.94), foot+end*1.86*f-.25*Y, .095, zinc)
        if j < 0:
            left = depth
    if key == 'sail' and i == 0:
        ladder(k, m, p, -side*1.86-f, -f, 10.538, paint)
    elif key == 'post' and i == 4:
        ladder(k, m, p, side*1.86+f, f, 5.637, paint)
    else:
        ladder(k, m, p, side*1.86, f, depth, paint)
    bays = 0 if post_belt else int((min(depth, left)-.45)/2.45)
    for bay in range(bays):
        a = .31+2.45*bay
        for j in (-1, 1):
            m.bars(j*side*1.25-a*Y, -j*side*1.25-(a+2.45)*Y, .061, zinc)
    bundle(m, -1.12*side+.19*Y, cloth)


def carrier(k, m, p, q, key, paint):
    f = flat(q-p)
    side = np.cross(Y, f)
    d = (q-p)/M
    length = np.linalg.norm(d*([1, 0, 1]))
    # Let the feet arrive on level boards before they turn.
    a, b = 2.16*f, d-2.16*f
    if key == 'steam':
        # Twin steam mains. A choice of either pipe or the walk between clips.
        for j in (-1, 1):
            e = j*side*.52
            m.tube([a+e-.17*Y, b+e-.17*Y], .17, paint, 10)
            for c in np.linspace(a+.3*f, b-.3*f, ceil(length/5.4)):
                m.tube([c+e-.17*Y-.06*f, c+e-.17*Y+.06*f], .19, zinc, 10)
            k.solid(p+(a+e)*M, p+(b+e)*M, .34, .34)
            k.grip(p+(a+e)*M, p+(b+e)*M, h.BEAM, .34)
        for c in np.linspace(a, b, ceil(length/2)):
            m.bars(c-.74*side-.39*Y, c+.74*side-.39*Y, .11, iron)
        for j, t in enumerate(np.linspace(-.2, .2, 3)):
            m.bars(a-.06*Y+t*side, b-.06*Y+t*side, .195, boards[j], .12)
        k.solid(p+a*M, p+b*M, .61, .12, 10)
        return
    if abs(d[1]) < .08 and length < 32:
        # Roof ladders laid flat between roofers' boards.
        for j in (-1, 1):
            m.bars(a+j*.61*side-.2*Y, b+j*.61*side-.2*Y, .12, paint, .28)
        for i, c in enumerate(np.linspace(-.54, .54, 5)):
            m.bars(a+c*side-.065*Y, b+c*side-.065*Y, .259, boards[i%4], .13)
        k.solid(p+a*M, p+b*M, 1.34, .13, 10)
        return
    # The companion line is fixed at each end. Catch the traveller above it
    # by jumping at the tackle. The next pulley is always beyond the platform.
    for j in (-1, 1):
        m.bars(a+.117*j*side-.085*Y, b+.117*j*side-.085*Y, .197, rope if key in ('buoy','sail') else iron, caps=True)
    k.grip(p+a*M, p+b*M, h.BEAM, .44)
    top = 3.04*Y
    for c in (a, b):
        m.bars(c-1.32*side-.145*Y, c+1.32*side-.145*Y, .118, iron)
        for j in (-1, 1):
            v = c+j*1.17*side
            m.bars(v-.21*Y, v+top+.19*Y, .166, paint, caps=True)
            m.bars(v-.21*Y, v+.28*Y, .25, iron, caps=True)
            k.solid(p+(v-.092*f+top+.19*Y)*M, p+(v+.092*f+top+.19*Y)*M, .25, 3.44)
            m.bars(v+top-.63*Y, c+top+.09*Y+j*.53*side, .066, zinc)
        m.bars(c+top-side*1.32+.09*Y, c+top+side*1.32+.09*Y, .14, paint)
    m.bars(a+top, b+top, .046, zinc, caps=True)
    k.grip(p+(a+top)*M, p+(b+top)*M, h.LINE)
    for i, c in enumerate(np.linspace(a, b, 2+int(length/2.7))[1:-1]):
        m.bars(c-.24*side-.14*Y, c+.24*side-.14*Y, .066, zinc)
        if key == 'post':
            # Paired fairleads for the parcel rope.
            m.bars(c-.14*Y-.26*side, c-.36*Y-.26*side, .07, paint)
            m.tube([c-.33*Y-.28*side, c-.33*Y-.19*side], .09, zinc)
        if key in ('flowers', 'airer', 'sail'):
            # Bunting, sheets and signal flags hang below the return rope.
            w = .18 if key == 'flowers' else .47
            if key == 'airer' and i%3 == 1:
                for x in (-.31, .31):
                    m.bars(c+f*x-.11*Y, c+f*x-.22*Y, .036, rope)
                m.bars(c-.31*f-.2*Y, c+.31*f-.2*Y, .04, cream)
                m.bars(c-.31*f-.2*Y, c-.31*f-1.02*Y, .036, cream, .22, up=f)
                m.bars(c+.31*f-.2*Y, c+.31*f-1.02*Y, .036, cream, .22, up=f)
                continue
            u, v = c-f*w-.12*Y, c+f*w-.12*Y
            mat = (cream, paint, brick, cream, blue)[i%5]
            m.quads([[u, v, v-.57*Y+.11*side, u-(.57 if key != 'flowers' else .03)*Y+.11*side]],
                    ('fabric', mat[1]), two=True)


def tracks(m, f, side, stain):
    # The painter has walked through a spill. Shorter soles as it wears off.
    for i in range(5):
        sole = f*(.44*i-.97)+side*(.094 if i%2 else -.094)+.006*Y
        for mid, long, wide in ((-.096, .046, .038), (.062, .086, .049)):      # heel, ball of the foot
            ring = np.linspace(0, 2*np.pi, 15)[:-1]
            m.poly([sole+.004*Y+f*(mid+long*sin(q))+side*wide*(1-.09*i)*cos(q)*(1+.14*sin(q)) for q in ring], stain, n=Y)


def balcony(k, m, p, key):
    # Two optional last jumps. Brackets sit on the measured aisle and tower faces.
    if key == 'flowers':
        u, v, nx, nz, paint = 178.4567, 286.1930, .970, .242, green
    else:
        u, v, nx, nz, paint = 384.8535, 377.8279, -.991, .130, blue
    wall = np.array([u*1024, p[1]-.52*M, v*1024])
    n = flat(np.array([nx, 0, nz]))
    along = np.cross(n, Y)
    base = (wall-p)/M
    c = base+.89*n
    for i in range(7):
        a = c+(i-3)*.25*n-.071*Y
        m.bars(a-1.51*along, a+1.51*along, .243, boards[i%4], .14, caps=True)
    k.solid(p+(c-1.51*along)*M, p+(c+1.51*along)*M, 1.75, .14, 10)
    for j in (-1, 1):
        o = base+1.21*j*along
        m.bars(o-.2*Y, o+1.75*n-.2*Y, .098, paint, .13)
        m.bars(o-1.64*Y, o+1.53*n-.25*Y, .116, iron)
        m.bars(o+.11*n-1.69*Y, o+.11*n, .128, paint)
    edge = wall+1.765*n*M
    k.grip(edge-1.51*M*along, edge+1.51*M*along, h.LEDGE, 3, normal=n)
    a = c-1.69*along
    ladder(k, m, p, a, n, max(.3, (wall[1]-k.ground(*(p+a*M)[::2]))/M), paint)


def trade(m, f, side, key, i, count):
    # Things left at the end of a shift. Keep the hand and foot lanes clear.
    c = -1.14*side+1.22*f
    if key == 'flowers':
        m.lathe([(.14, 0), (.19, .29), (.204, .31)], 9, zinc, c)
        for j in range(8):
            a = j*2.4
            tip = c+(.53+.065*sin(3*a))*Y+.16*(sin(a)*f+cos(a)*side)
            m.bars(c+.26*Y, tip, .015, green)
            m.lathe([(.044, -.05), (.076, 0), (.042, .04)], 6, cream if j%3 else brick, tip)
    elif key in ('sail', 'buoy'):
        # Cork floats in pairs, and the bell on the river lookout.
        for j in range(3):
            a = c+(j-1)*.224*f
            m.lathe([(.084, 0), (.113, .11), (.094, .23), (.028, .26)], 8, brick if j != 1 else cream, a)
        if key == 'buoy' and i+1 == count:
            m.line([c-.16*side, c-.16*side+1.77*Y, c+.35*side+1.77*Y], .065, brick)
            at = c+.21*side
            m.lathe([(.18, 1.39), (.11, 1.5), (.075, 1.65), (.032, 1.76)], 12, 'gilt', at)
            m.tube([at+1.43*Y, at+.89*Y], .019, rope)
    elif key == 'post':
        for j in (-1, 1):
            a = c+j*.245*f
            m.lathe([(.16, 0), (.23, .22), (.2, .47), (.064, .59), (.112, .66)], 8, brick, a)
            m.lathe([(.225, .29), (.22, .34)], 8, cream, a)
    elif key == 'relay':
        # Coax aerials, strapped to the outside of the timber.
        a = c-.43*side
        m.bars(a-.36*Y, a+2.46*Y, .054, iron)
        m.bars(a+2.39*Y-.74*f, a+2.39*Y+.74*f, .038, zinc)
        for j in range(5):
            b = a+2.39*Y+(.25*j-.57)*f
            m.bars(b-side*(.47-.05*j), b+side*(.47-.05*j), .028, zinc)
    elif key == 'steam':
        for j in (-1, 1):
            a = c+.14*j*f
            m.lathe([(.052, .006), (.059, .115), (.051, .12)], 9, cream, a)
            m.lathe([(.045, .121), (.045, .124)], 9, boards[2], a)
            m.line([a+.04*side+.022*Y, a+.092*side+.046*Y, a+.09*side+.095*Y, a+.04*side+.09*Y], .013, cream)
        m.lathe([(.077, 0), (.078, .27), (.04, .31), (.05, .37)], 10, green, c-.21*side)
    elif key == 'airer':
        if not i or i+1 == count:
            # One at either end, reunited by the crossing.
            m.bars(.19*Y-side*1.09-f*.21, .19*Y-side*1.09+f*.13, .118, brick, .02)
            m.bars(.19*Y-side*1.09+f*.13, .19*Y-side*.93+f*.13, .085, brick, .026)


def build(k):
    for key, rows in routes.items():
        paint = dict(flowers=green, buoy=brick, post=blue, relay=green, steam=green, sail=blue, airer=iron)[key]
        pts = marks(rows)
        k.stations[key] = pts
        for i, p in enumerate(pts):
            m = frame()
            f = flat(pts[i+1]-p if i+1 < len(pts) else p-pts[i-1])
            side = np.cross(Y, f)
            landing(k, m, p, f, side, rows[i], paint, key, i)
            trade(m, f, side, key, i, len(pts))
            if i+1 == len(pts) and key in ('flowers', 'relay'):
                balcony(k, m, p, key)
            if i == 0:
                tracks(m, f, side, cream if key in ('flowers', 'post', 'relay') else iron)
            if i+1 < len(pts):
                carrier(k, m, p, pts[i+1], key, paint)
            k.fit_part(key+str(i), p, m, p+(-1.12*side+.19*Y)*M, 2)
    outside(k)


def outside(k):
    pts = k.stations['tide'] = pier()
    for i, (p, q) in enumerate(zip(pts, pts[1:])):
        m = frame()
        d = (q-p)/M
        f = flat(d)
        side = np.cross(Y, f)
        length = np.linalg.norm(d)
        if not i:
            tracks(m, f, side, green)
        # A painter's stage on the ironwork. Return by the existing promenade.
        for j in range(5):
            a = (j-2)*.245*side-.062*Y
            cuts = np.linspace(a-.41*f, a+d+.41*f, 1+ceil(length/4.45))
            for u, v in zip(cuts, cuts[1:]):
                m.bars(u, v-.008*f, .238, boards[j%4], .124, caps=True)
        k.solid(p-.41*M*f, q+.41*M*f, 1.225, .124, 10)
        for c in np.linspace(0*d, d, 2+int(length/3.6)):
            m.bars(c-1.31*side-.21*Y, c+.74*side-.21*Y, .116, green)
            m.bars(c-1.15*side-1.42*Y, c+.58*side-.21*Y, .089, green)
            if np.linalg.norm(c-.5*d) > .867:
                m.bars(c+.58*side-.25*Y, c+.58*side+.8*Y, .061, cream)
        for j in (-1, 1):
            end = .5*d+.58*side+j*.867*f
            m.bars(end-.24*Y, end+.82*Y, .061, cream)
            m.bars(end-.24*Y, end+1.22*side-.24*Y, .106, green)
        a = .58*side+.83*Y
        for start, end in ((a, a+d*.5-.867*f), (a+d*.5+.867*f, a+d)):
            m.bars(start, end, .074, green)
            k.grip(p+start*M, p+end*M, h.BEAM, .075)
        # A pot of the paint on the boards beside the net.
        at = .5*d+1.11*side+.66*f
        m.lathe([(.116, 0), (.124, .22), (.133, .24)], 10, zinc, at)
        m.lathe([(.11, .241), (.111, .245)], 10, green, at)
        m.bars(at+.08*Y, at-.13*f+.42*Y, .035, rope)
        # Short stages outside the turn with a net to catch the outer jump.
        bay = d*.5+side*1.17
        m.bars(bay-.87*f-.08*Y, bay+.87*f-.08*Y, 1.28, green, .16, caps=True)
        k.solid(p+(bay-.87*f)*M, p+(bay+.87*f)*M, 1.28, .16)
        bundle(m, bay+.19*Y, 'net')
        ladder(k, m, p, bay+.83*side, f, 7.99, green)
        k.fit_part('tide'+str(i), p, m, p+M*(bay+.19*Y), 5)


def book(k):
    names = {
        'flowers': (0, 'Something Borrowed', '빌려 온 꽃다발'),
        'buoy': (0, 'The Bell Buoy', '강 위의 종소리'),
        'post': (2, 'Last Collection', '마지막 우편물 수거'),
        'relay': (2, 'Local Reception', '우리 동네 수신 상태'),
        'steam': (1, 'Tea on the Boat', '배에서 마시는 차'),
        'sail': (4, 'Half a Knot', '반 매듭'),
        'tide': (4, 'Wet Paint Both Sides', '양쪽 다 페인트칠 중'),
        'airer': (3, 'One Sock Missing', '양말 한 짝의 행방')
    }
    first, rem = divmod(len(k.sec[b'GWRD']), WORDS.size)
    assert not rem and len(k.gaps)+len(names) <= 512
    for key, (quarter, en, ko) in names.items():
        pts = k.stations[key]
        # Leave the clock off. The only rule is to keep off the street.
        k.gap('long_'+key, en, ko, pts, flags=1, radius=2.05, text=first+len(k.titles))
        k.titles.append(WORDS.pack(quarter, en.encode('utf-16le'), ko.encode('utf-16le')))


def fit(old, new):
    k = Works(old)
    build(k)
    book(k)
    k.save(new)


if __name__ == '__main__':
    fit(*map(Path, sys.argv[1:]))
