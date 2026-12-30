"""run.py fit_j_ups OLD NEW. Working faces of the eight long crossings."""
from math import ceil, radians, sin, cos
from pathlib import Path
import sys

import numpy as np
import holds as h
from kit import M, rgb
from toykit import Toys, SEAT, SOUND
from fit_j_line2 import (Works, routes, pier, marks, frame, X, Y, Z,
                         iron, zinc, green, blue, brick, cream, rope, boards)

ochre = ('gloss', rgb(167, 92, 46))
plum = ('gloss', rgb(116, 58, 74))
canvas = ('fabric', rgb(219, 200, 165))
coal = ('metal', rgb(52, 51, 49))
hemp = ('fabric', rgb(239, 210, 146))


def axis(yaw):
    t = radians(yaw)
    return sin(t)*X+cos(t)*Z


def ends(key):
    return pier() if key == 'tide' else marks(routes[key])


def height(k, p):
    return k.ground(*p[::2])/M


class Street(Works):
    def finish(self):
        if self.closed:
            return
        old = np.frombuffer(self.sec[b'HOLD'], h.HOLD)
        rows = np.concatenate((old, np.array(self.grips, h.HOLD)))
        x, z = ((rows['a']+rows['b'])[:, ::2]/8192).astype(int).T
        cell = 128*z+x
        order = np.argsort(cell, kind='stable')
        self.sec[b'HOLD'] = rows[order].tobytes()
        self.sec[b'HCEL'] = np.searchsorted(cell[order], np.arange(129*129)).astype('<u4').tobytes()
        Toys.finish(self)
        print('ups', len(self.props), 'things', len(self.add), 'toys', len(self.collision), 'walls',
              len(self.grips), 'grips', sum(len(t)//3 for _, v, t, s in self.models), 'triangles')

    def attach(self, name, p, m, role=3):
        self._mesh('ups_'+name, p, m, role)
        row = list(self.add[-1])
        if not row[6]:
            row[5] = len(self.things)+len(self.props)-1
        row[6] += 1
        self.add[-1] = tuple(row)


def planks(k, m, p, f, a, b, width, paint, beam=False):
    s = np.cross(Y, f)
    n = ceil(width/.255)
    for j in range(n):
        v = ((j+.5)/n-.5)*width*s-.059*Y
        m.bars(a+v, b+v, width/n-.006, boards[j%4], .118, caps=True)
    for j in (-1, 1):
        v = j*(width/2-.076)*s-.196*Y
        m.bars(a+v, b+v, .13, paint, .17, caps=True)
    k.solid(p+a*M, p+b*M, width, .13, 10)
    if beam:
        k.grip(p+a*M, p+b*M, h.BEAM, width)


def rail(k, m, p, f, a, b, paint):
    for v in np.linspace(a, b, 1+ceil(np.linalg.norm(b-a)/2.1)):
        m.bars(v-.19*Y, v+.91*Y, .054, paint)
    for y in (.48, .92):
        m.bars(a+y*Y, b+y*Y, .058, paint, caps=True)
    k.grip(p+(a+.92*Y)*M, p+(b+.92*Y)*M, h.BEAM, .062)


def foot(k, m, p, f, v, paint, width=.117):
    bottom = v+(height(k, p+M*v)-p[1]/M-v[1]-.075)*Y
    m.bars(bottom, v, width, paint, caps=True)
    m.bars(bottom, bottom+.24*Y, width*1.42, iron, caps=True)
    k.solid(p+M*(v-f*width/2), p+M*(v+f*width/2), width, v[1]-bottom[1])


def climb(k, m, p, f, at, depth, paint, kind, span=0):
    s = np.cross(Y, f)
    if kind == h.LADDER:
        for j in (-1, 1):
            a = at+.325*j*s
            m.bars(a-depth*Y, a+.78*Y, .063, paint, caps=True)
            for d in np.arange(.14, depth, 1.96):
                m.bars(a-d*Y, a-d*Y-.33*f, .048, zinc)
        if span:
            for d in np.arange(.14, depth, 1.96):
                c = at-d*Y-.33*f
                m.bars(c-span*s, c+span*s, .062, paint)
        for d in np.arange(.15, depth, .28):
            m.bars(at-d*Y-.32*s, at-d*Y+.32*s, .042, zinc)
    elif kind == h.PIPE:
        m.tube([at-depth*Y, at+.17*Y, at+.26*Y-.13*f, at+.26*Y-.41*f], .067, paint, 10)
        for d in np.arange(.1, depth, 1.33):
            m.tube([at-(d+.1)*Y, at-d*Y], .084, zinc)
            m.bars(at-d*Y, at-d*Y-.33*f, .063, iron)
            c = at-d*Y-.33*f
            m.bars(c-.77*s, c+.77*s, .067, zinc)
    else:
        m.tube([at-depth*Y, at+.17*Y, at+.17*Y-.34*f], .043, hemp, 8)
        for d in np.arange(.3, depth, .52):
            m.lathe([(.044, -.065), (.086, 0), (.05, .065)], 8, hemp, at-d*Y)
    k.grip(p+(at-depth*Y)*M, p+at*M, kind, normal=f)
    if kind != h.LADDER:
        row = list(k.grips[-1])
        row[4] |= h.TOP
        k.grips[-1] = tuple(row)


def cradle(k, name, m, p, f, yaw, a, b, seconds, paint):
    # Negative v6 on a seated lift. Step on to release the brake.
    s = np.cross(Y, f)
    timed = [(*(p+M*a), 0), (*(p+M*b), seconds)]
    k.lift(timed, .61, .77, yaw,
           dwell=.24, rail=.77, flags=SEAT | SOUND, use=[], name='ups_'+name)
    k.add[-1][-1][6] = -1
    chair = frame()
    chair.bars(-.61*f-.071*Y, .61*f-.071*Y, 1.54, iron, .142, caps=True)
    chair.bars(-.29*f+.126*Y, .29*f+.126*Y, 1.11, paint, .24, caps=True)
    chair.bars(-.28*f+.256*Y, .28*f+.256*Y, 1.13, canvas, .045, caps=True)
    for j in (-1, 1):
        v = j*.77*s
        for end in (-1, 1):
            chair.bars(v+end*.58*f, v+end*.58*f+.77*Y, .049, zinc)
        chair.bars(v-.61*f+.77*Y, v+.61*f+.77*Y, .061, paint, caps=True)
        chair.bars(v-.075*Y, v+.17*j*s-.075*Y, .11, zinc)
    k.attach(name+'_seat', p+M*a, chair, 0)
    top = max(a[1], b[1])
    cross = a+(top-a[1]+2.58)*Y
    for j in (-1, 1):
        v = cross+j*.955*s
        foot(k, m, p, f, v, paint, .138)
        m.tube([v-.12*f, v+.12*f], .19, iron, 12)
        m.bars(v-.26*Y, v-.71*Y-.65*j*s, .078, zinc)
        # The brake shoes follow the two bright guides. Bolt each mast
        # to the stage and run the line over the sheave to the winding drum.
        shoe = a if a[1] < b[1] else b
        z = shoe+j*.955*s
        m.tube([z+.21*Y-.134*f, v-.134*f], .027, zinc)
        m.tube([z+.21*Y+.18*j*s, v+.18*j*s], .021, rope)
        m.tube([z+.29*Y-.15*f, z+.29*Y+.15*f], .204, paint, 10)
        m.bars(v-2.78*Y, v-2.78*Y-f, .122, iron)
    m.bars(cross-s*1.11, cross+s*1.11, .16, paint, caps=True)


# Outward bearings from LINE2, distance of last upright, trade colour and grip.
entries = {
    'flowers': (135, 10.2, plum, h.PIPE),
    'buoy': (270, 5.1, brick, h.LADDER),
    'post': (300, 6.45, blue, h.LADDER),
    'relay': (115, 16.3, green, None),
    'steam': (85, 8.1, ochre, h.LADDER),
    'sail': (320, 7.4, blue, h.ROPE),
    'tide': (235, 13.5, green, h.ROPE),
    'airer': (110, 6.7, plum, None),
}


def trade(k, m, p, f, s, lip, low, key, paint):
    # The low things left in front are all solid, including the wheels.
    def load(distance, length, wide, tall, mat, wheels=False):
        a = lip+distance*f
        a[1] = height(k, p+a*M)-p[1]/M
        base = .23 if wheels else -.065
        u, v = a-length*.5*f, a+length*.5*f
        m.bars(u+Y*(tall+base)/2, v+Y*(tall+base)/2, wide, mat, tall-base, caps=True)
        k.solid(p+M*(u+tall*Y), p+M*(v+tall*Y), wide, tall+.075, 10)
        for j in (-1, 1):
            m.bars(u+.5*wide*j*s+(tall-.056)*Y, v+.5*wide*j*s+(tall-.056)*Y, .056, paint, .1)
            for w in (u+.13*f, v-.13*f):
                if wheels:
                    q = w+.49*wide*j*s+.154*Y
                    m.tube([q-.035*s, q+.035*s], .155, iron, 9)
                    m.tube([q-.045*s, q+.045*s], .073, zinc, 9)
                q = w+wide*.5*s*j
                m.bars(q+base*Y, q+tall*Y, .039, zinc)
        return a+tall*Y

    def flowers(at):
        m.lathe([(.109, 0), (.145, .23), (.157, .26)], 9, zinc, at)
        for i in range(9):
            v = at+.135*(cos(2.4*i)*s+sin(2.4*i)*f)+(.42+.08*cos(i))*Y
            m.bars(at+.15*Y, v, .017, green)
            m.lathe([(.03, -.052), (.069, .02), (.045, .057)], 6, paint if i%3 else cream, v)

    footline = lip-.33*f+(low-lip[1])*Y
    if key == 'flowers':
        for j in (-1, 1):
            v = footline+j*.77*s+(1.21+.19*j)*Y
            m.bars(v, v+.34*f, .21, paint, .049, caps=True)
            flowers(v+.217*f+.023*Y)
            m.bars(v-.27*Y, v+.26*f, .037, zinc)
        # A line of tubs on the wedding arch. Petals on the last boards.
        for t in np.arange(2.22, 7.59, 1.12):
            flowers(t*f-.57*s+2.57*Y)
            for i in range(4):
                v = t*f+.28*cos(t*i)*s+1.64*Y+.11*i*f
                m.bars(v-.027*s, v+.027*s, .041, ('fabric', paint[1]), .008)
        for j in (-1, 1):
            v = 2.45*f+.51*j*s
            m.bars(v, v+1.48*Y, .101, paint)
            m.bars(v+.32*Y, v+1.19*f+1.46*Y, .069, zinc)
    elif key == 'buoy':
        # An arch template hangs from the left standard.
        a = footline-.81*s+.1*f+2.06*Y
        for r in (.32, .405):
            arc = [a+r*(cos(t)*s+sin(t)*Y) for t in np.linspace(0, 3.14159, 13)]
            m.tube([arc[0]-.91*Y, *arc, arc[-1]-.91*Y], .034, boards[1])
        for t in np.linspace(0, 3.14159, 7):
            v = cos(t)*s+sin(t)*Y
            m.bars(a+.31*v, a+.42*v, .038, cream)
        m.bars(a-.4*s-.91*Y, a+.4*s-.91*Y, .057, brick, caps=True)
        # The mason has been dressing a new stone for the tracery.
        v = load(3.04, .93, 1.64, .82, 'limestone')
        for j in (-1, 1):
            m.bars(v-.47*f+.56*j*s, v+.47*f+.56*j*s, .042, rope, .018)
        m.lathe([(.17, 0), (.17, .34), (.19, .36)], 9, 'limestone', lip-.8*f+.72*s)
    elif key == 'post':
        # Outgoing bags on a bar, one full and one slack.
        v = footline+.77*s+2.1*Y
        m.bars(v, v+.71*f, .055, iron, caps=True)
        for i in range(2):
            a = v+(.225+.35*i)*f
            m.tube([a, a-.23*Y], .023, hemp)
            m.lathe([(.093, -.84+.17*i), (.175, -.74+.17*i), (.151, -.39),
                     (.046, -.22), (.102, -.17)], 10, ('fabric', brick[1]), a)
            m.lathe([(.167, -.48), (.163, -.41)], 10, canvas, a)
        q = load(3.42, .86, 1.39, .78, boards[2], True)
        # Bolt the ladder down to a level shoe across the camber.
        a = lip.copy()
        a[1] = low+.09
        m.bars(a-.27*f-.076*Y, a+.92*f-.076*Y, 1.33, iron, .152, caps=True)
        k.solid(p+M*(a-.27*f), p+M*(a+.92*f), 1.33, .152)
        for j in (-1, 1):
            v = q+j*.4*s
            m.bars(v-.38*f, v+.38*f, .45, canvas, .055, caps=True)
            m.bars(v-.23*s+.04*Y, v+.23*s+.04*Y, .033, blue, .02)
        for j in range(3):
            a = lip-.68*s-(.63+.41*j)*f
            m.lathe([(.11, 0), (.18, .11), (.16, .36), (.04, .51), (.08, .53)], 8, brick, a)
            m.lathe([(.162, .33), (.15, .39)], 8, canvas, a)
    elif key == 'relay':
        for d in (6.32, 7.98):
            a = d*f-.83*s
            m.bars(a-.73*Y, a+1.86*Y, .057, zinc)
            for i in range(4):
                c = a+(1.17+.18*i)*Y
                m.bars(c-.41*f, c+.41*f, .027, cream)
        for t in (1.75, 13.18):
            v = t*f-.54*s
            m.bars(v-.34*Y, v+.93*Y, .097, green)
            m.bars(v-.34*Y, v-1.76*Y+(.94 if t>5 else -.94)*f, .093, iron)
        for j in (-1, 1):
            m.line([1.6*f+.56*j*s-.21*Y, 7.1*f+.56*j*s-1.22*Y,
                    14.1*f+.56*j*s-.21*Y], .102, zinc)
    elif key == 'steam':
        q = load(3.64, 1.07, 1.53, .87, boards[3], True)
        m.bars(q-.51*f, q+.51*f, 1.49, coal, .031, caps=True)
        for i in range(42):
            v = q+(.167*(i%6-2.5)+.037*sin(i))*f+(.21*(i//6-3)+.036*cos(i))*s
            m.lathe([(.134, -.029), (.104, .061), (.034, .117+.046*sin(3*i))], 5,
                    iron if i%3 else coal, v)
        v = footline-.77*s+.13*f
        m.tube([v-.13*f+.37*Y, v+.37*Y, v+.17*f+.52*Y,
                v+.17*f+1.82*Y, v+2*Y, v-.15*f+2*Y], .097, paint, 10)
        for d in (.66, 1.67):
            m.tube([v+.17*f+d*Y, v+.17*f+(d+.09)*Y], .135, zinc, 10)
        for j in (-1, 1):
            a = lip-.75*f+j*.69*s
            m.tube([a, a+.37*Y, a+.51*Y-.16*f, a+.51*Y-.76*f], .101, paint, 10)
            m.tube([a+.51*Y-.71*f, a+.51*Y-.77*f], .148, zinc, 10)
    elif key == 'sail':
        v = footline-.77*s+.14*f
        m.bars(v+.52*Y, v+2.24*Y, .038, hemp)
        for i in range(6):
            a = v+(.69+.28*i)*Y
            m.lathe([(.061, -.112), (.107, -.063), (.107, .063), (.061, .112)],
                    8, canvas if i%2 else paint, a)
        for d in (.52, 2.24):
            m.bars(v+d*Y-.14*f, v+d*Y, .045, zinc)
        for i in range(7):
            a = lip-.72*s-(.46+.28*i)*f+.6*Y
            m.lathe([(.082, -.13), (.115, 0), (.092, .1)], 9, cream if i%2 else brick, a)
        a = lip-.71*s-.45*f+.6*Y
        m.bars(a, a-1.74*f, .034, rope)
        m.tube([lip-.13*f-.31*s+.14*Y, lip-.13*f+.31*s+.14*Y], .093, zinc, 12)
    elif key == 'tide':
        a = footline+.77*s+.24*f+1.17*Y
        m.bars(a-.24*f, a+.17*f, .29, boards[2], .048, caps=True)
        m.lathe([(.137, .024), (.15, .32), (.157, .35)], 10, zinc, a)
        m.lathe([(.153, .13), (.157, .25)], 10, paint, a)
        m.bars(a+.21*Y, a+.69*Y+.21*s, .037, boards[0])
        m.bars(a+.64*Y+.19*s, a+.78*Y+.25*s, .103, cream, .036, caps=True)
        for i in range(3):
            v = lip-.84*s-(.49+.39*i)*f
            m.lathe([(.14, 0), (.146, .32), (.153, .34)], 10, zinc, v)
            m.lathe([(.135, .342), (.135, .348)], 9, paint if i else cream, v)
            m.bars(v+.31*Y, v+.57*Y+.15*s, .043, boards[1])
    elif key == 'airer':
        q = load(3.29, .83, 1.35, .69, canvas, True)
        for i in range(4):
            v = q+(.35 if i%2 else -.35)*s+(.19 if i>1 else -.19)*f
            for j in range(2+i%2):
                a = v+j*.068*Y+.026*sin(i+j)*s+.033*Y
                mat = canvas if (i+j)%3 else ('fabric', paint[1])
                m.bars(a-.26*s, a+.26*s, .32, mat, .064, caps=True)
                for side in (-1, 1):
                    c = a+side*.26*s
                    m.tube([c-.16*f, c+.16*f], .033, mat, 8)
        for i in range(5):
            a = (1.87+.43*i)*f-.53*s-.11*Y
            m.bars(a, a-.29*f, .05, rope)
            m.quads([[a, a-.29*f, a-.29*f-.67*Y, a-.73*Y+.097*s]], canvas if i%2 else ('fabric', paint[1]), two=True)


def entry(k, name, yaw, reach, paint, kind):
    m = frame()
    p = ends(name)[0]
    f = axis(yaw)
    s = np.cross(Y, f)
    up = {'tide': 5.8, 'flowers': 1.63}.get(name, 0)
    lip = reach*f+up*Y
    low = height(k, p+lip*M)-p[1]/M
    lift = kind is None
    front = lip-(.72 if lift else .19)*f
    back = front-f*2.19
    planks(k, m, p, f, back, front, 1.96, paint)
    for j in (-1, 1):
        rail(k, m, p, f, back+.92*j*s, front+.92*j*s, paint)
    if lift:
        cradle(k, name, m, p, f, yaw+180, reach*f+(low+.14)*Y, lip+.06*Y,
               10.6 if name == 'relay' else 15.7, paint)
    else:
        climb(k, m, p, f, lip, up-low, paint, kind, .77)
        for j in (-1, 1):
            a = front-.14*f+j*.77*s
            foot(k, m, p, f, a-.1*Y, paint, .147)
            for d in np.arange(.36, up-low-1.9, 2.08):
                v = a-d*Y
                m.bars(v, v-1.54*j*s-1.97*Y, .057, zinc)
            m.bars(a-2*Y, back+j*.77*s-.21*Y, .089, iron)
        # The cloth wrapped over the outside rail takes the wear of the rope.
        v = front+.81*s+.94*Y
        k.soft(p+M*(v-.14*X-.09*Y-.14*Z), p+M*(v+.14*X+.14*Z), depth=.04,
               stuff=2, use=[], name='ups_'+name)
        m.bars(v-.14*f-.041*Y, v+.14*f-.041*Y, .28, canvas, .082, caps=True)
    if name == 'tide':
        trade(k, m, p, f, s, lip, low, name, paint)
        k.attach(name, p, m)
        k.chute([p+M*(back+.32*f), p+M*(back-.35*f), p+M*2.35*f, p+M*1.22*f],
                half=.67, speed=5, end=3, name='ups_paint', style='rubbish')
        return
    beam = name in ('sail', 'post', 'steam')
    width = .54 if beam else 1.19
    if name == 'relay':
        # The aerial crew lift out the centre bay to swing the mast up.
        for a, b in ((1.42*f, 6.45*f), (7.84*f, back)):
            planks(k, m, p, f, a, b, 1.74, paint)
            rail(k, m, p, f, a-.83*s, b-.83*s, paint)
        for j in (-1, 1):
            v = .51*j*s-.4*Y
            m.bars(f*5.5+v, f*8.92+v, .104, zinc)
    else:
        a = (1.86 if up else 1.4)*f+up*Y
        planks(k, m, p, f, a, back, width, paint, beam)
        if not beam:
            rail(k, m, p, f, a-.55*s, back-.55*s, paint)
    trade(k, m, p, f, s, lip, low, name, paint)
    k.attach(name, p, m)


# From the last board, head for a load on the pavement or take the slide.
returns = {
    'flowers': (265, 6.8, 1), 'buoy': (125, 9.6, -1), 'post': (145, 10.22, 2),
    'relay': (130, 11.2, -1), 'steam': (315, 13.9, -1), 'sail': (125, 6.7, 5),
    'tide': (100, 0, -2), 'airer': (45, 7.25, -3),
}


def leave(k, key, yaw, reach, stuff):
    p = ends(key)[-1]
    f = axis(yaw)
    s = np.cross(Y, f)
    m = frame()
    name = 'back_'+key
    paint = entries[key][2]
    q = p+f*M*reach
    low = (1.1 if key == 'sail' else height(k, q))-p[1]/M
    if stuff == -3:
        planks(k, m, p, f, f*1.4, f*(reach-.72), 1.54, paint)
        for j in (-1, 1):
            rail(k, m, p, f, f*2.21+j*.74*s, f*(reach-.72)+j*.74*s, paint)
        cradle(k, name, m, p, f, yaw, f*reach, f*reach+(low+.16)*Y, 6.8, paint)
        k.attach(name, p, m)
    elif stuff == -2:
        # The tide board, just over the water. The pier steps are inboard.
        planks(k, m, p, f, f*.22, f*2.38, 1.18, paint)
        for j in (-1, 1):
            m.bars(-.31*f-.44*Y+j*.41*s, 2.01*f-.12*Y+j*.41*s, .087, iron)
        v = .58*f+.46*s+.05*Y
        m.bars(v-.28*f, v+.28*f, .21, canvas, .09, caps=True)
        k.soft(p+(v-.11*X-.09*Y-.23*Z)*M, p+(v+.11*X+.23*Z)*M, .04, 2, name='ups_'+name, use=[])
        k.attach(name, p, m)
    elif stuff == -1:
        lip = 4.16 if key == 'steam' else 2.47
        path = [1.19*f, lip*f, f*(reach-1.4)+Y*(low+.64), f*reach+Y*(low+.24)]
        k.chute([p+v*M for v in path], half=.73, speed=7.4, end=4.2,
                style='coal' if key == 'steam' else 'rubbish', name='ups_'+name)
    else:
        q[1] += M*(low+.53)
        size = M*np.array([1.59, 0, 1.59])
        k.soft(q-size-.61*M*Y, q+size, depth=.23, stuff=stuff, style='net' if stuff == 5 else 'skip',
               name='ups_'+name)


# A rise from the street, then the gap to the next roof. Angles face out.
# Where two existing roofs meet, turn, take-off and second gutter replace
# the temporary roof over the works. Heights are metres above quay datum.
yards = {
    'market': (188.378693, 297.344238, 18.148, 120, plum),
    'high': (212.689026, 311.825012, 11.458, 30, blue, -30, 14.0, 15.6),
    'square': (269.157043, 347.312012, 4.664, 105, green),
    'central': (255.549805, 406.781250, 4.624, 90, brick),
    'prom': (312.396790, 91.719337, 11.617, 0, blue),
    'ocean': (473, 185.364258, 10.61, 0, ochre),
    'park': (321.158691, 402.484161, 5.562, 330, green),
    'estate': (38.293846, 73.995300, 8.043, 0, brick, 0, 2.4, 5.2),
    'mill': (122.416229, 213.351074, 10.951, 300, blue),
    'brew': (128.555161, 197.809753, 14.648, 165, green),
    'football': (26, 157.782227, 9.06, 180, brick),
    'hospital': (278.749420, 323.429779, 30.731, 240, green),
}


def cover(k, m, p, key, f, s, a, b, paint):
    # The top boards protect the passage below. Lace the tall towers together
    # above head height, with ties back under the eaves, clear of the jump.
    rise = p[1]/M-height(k, p+b*M)
    for j in (-1, 1):
        u = a+.15*f+j*1.27*s
        w = b-.15*f+j*1.27*s
        count = int((rise-3)/2.72)
        for i in range(count):
            c = .38+2.72*i
            m.bars(u-c*Y, w-c*Y, .074, zinc)
            m.bars(u-c*Y, w-(c+2.72)*Y, .065, zinc)
            m.bars(w-c*Y, u-(c+2.72)*Y, .065, zinc)
            if not i%2:
                m.bars(u-(c+.64)*Y, u-2.77*f-(c+.64)*Y, .077, iron)
            m.bars(u-(c+2.72)*Y, u-2.54*j*s-(c+2.72)*Y, .076, paint)
        if count:
            m.bars(u-(.38+2.72*count)*Y, w-(.38+2.72*count)*Y, .074, zinc)
        if key in ('market', 'prom', 'football', 'square'):
            # A scalloped canvas edge. Fade the sunward side.
            for i in range(14):
                q = a+(b-a)*i/14+j*1.43*s-.22*Y
                r = q+(b-a)/14
                cloth = canvas if i%2 else ('fabric', paint[1])
                m.quads([[q, r, r-.24*Y, q-.24*Y]], cloth, two=True)
                m.tube([q-.24*Y, (q+r)*.5-.285*Y, r-.24*Y], .019, cloth)
        else:
            m.bars(u-.42*Y, w-.42*Y, .115, 'corrugated', .24)
    if key in ('market', 'square', 'central', 'park', 'football', 'prom'):
        # Enamel roundels, milk glass under the canopy and a lead drip edge.
        for j in (-1, 1):
            q = b+j*.91*s-.27*Y
            m.tube([q, q+.075*f], .22, paint, 12)
            m.tube([q+.076*f, q+.093*f], .156, cream, 12)
            m.tube([q+.094*f, q+.104*f], .088, paint, 10)
            c = (a+b)*.5+.82*j*s
            m.lathe([(.061, -.47), (.147, -.37), (.125, -.29), (.062, -.28)], 10, cream, c)
            m.bars(c-.28*Y, c-.09*Y, .076, iron)
    if key in ('mill', 'brew', 'ocean'):
        # Return pulley for the sacks and a coil of its spare fall.
        q = b-.97*s+.29*Y
        m.tube([q-.11*s, q+.11*s], .274, iron, 12)
        m.tube([q-.18*s, q+.18*s], .115, paint, 10)
        for i in range(4):
            c = q-.88*f-(.25-i*.053)*Y
            m.tube([c+.242*(cos(t)*f+sin(t)*s) for t in np.linspace(0, 6.28, 17)], .027, rope)
        m.bars(q-.29*Y, q, .109, zinc)


def yard(k, key, u, v, y, yaw, paint, *pair):
    f = axis(yaw)
    s = np.cross(Y, f)
    p = marks([(u, v, y)])[0]
    m = frame()
    lift = key in ('brew', 'hospital')
    if not pair:
        # A little roof over the loaders. Both ends open for the handcart.
        a, b = 1.68*f, 5.8*f
        planks(k, m, p, f, a, b, 2.82, paint)
        for j in (-1, 1):
            edge = j*1.27*s
            for at in (a+.15*f, b-.15*f):
                foot(k, m, p, f, at+edge-.17*Y, paint, .128)
                m.bars(at+edge-1.17*Y, at-.21*Y, .077, zinc)
            m.bars(a+edge-.28*Y, b+edge-.28*Y, .14, iron, .24)
            m.bars(a+edge*1.09-.14*Y, b+edge*1.09-.14*Y, .084, paint, .31, caps=True)
            m.bars(a+edge*1.09-.19*Y, b+edge*1.09-.19*Y, .092, cream, .046)
        cover(k, m, p, key, f, s, a, b, paint)
        at = (6.52 if lift else 6.0)*f
    else:
        at = f*0
    low = height(k, p+M*at)-y
    if lift:
        cradle(k, key, m, p, f, yaw+180, at+(low+.145)*Y, at+.06*Y, 6.8 if key == 'brew' else 10.8, paint)
    else:
        climb(k, m, p, f, at, -low, paint, h.LADDER, 0 if pair else 1.27)
        if not pair:
            for j in (-1, 1):
                for i in range(4):
                    c = a+(.22+.35*i)*f+(.82+.06*cos(i))*j*s+.006*Y
                    m.bars(c-.093*f, c+.093*f, .06, paint, .009)
        v = at-.33*s+.68*Y
        m.bars(v-.154*f, v+.154*f, .135, canvas, .145, caps=True)
        k.soft(p+M*(v-.089*X-.07*Y-.089*Z), p+M*(v+.089*X+.07*Y+.089*Z),
               depth=.03, stuff=2, use=[], name='ups_'+key)
    k.attach(key, p, m)


def fit(old, new):
    k = Street(old)
    for key, spec in entries.items():
        entry(k, key, *spec)
    for key, spec in returns.items():
        leave(k, key, *spec)
    for key, spec in yards.items():
        yard(k, key, *spec)
    k.save(new)


if __name__ == '__main__':
    fit(*map(Path, sys.argv[1:]))
