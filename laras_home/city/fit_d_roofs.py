"""run.py fit_d_roofs OLD NEW. The roofs one can put a foot on, and Mr Shen's hide dragon."""
from math import cos, sin, pi, radians
from pathlib import Path
import struct
import sys

import numpy as np
from kit import Kit, M, rgb
from toykit import Toys


def floors(k):
    # The slates from fit_b_quay.lofts and the narrow, striped shop roofs from
    # pier_furniture.kiosk with the moves of fit_b_quay. Keep the counters open.
    def frame(name, u, v, angle):
        x, z = k.things['p'][:,::2].T/1024
        i, = np.flatnonzero((k.things['mesh'] == k.head[3]+k.names.index(name)) & (np.hypot(x-u,z-v)<5))
        origin = k.things['p'][i]
        a = round(radians(angle)*32768/pi)*pi/32768
        return lambda x,y,z: origin + M*np.array((x*cos(a)+z*sin(a), y, x*sin(a)-z*cos(a)))

    def floor(a, b, half, thick, surface):
        k.sec[b'PLAT'] += struct.pack('<8f4I', *a, *b, half*M, thick*M, surface, 0, 0, 0)

    p = frame('bq_lofts', 344.2, 131.5, 81)
    for x,z,w,h in [(-8.18,1.14,2.04,7.6), (-3.31,1.49,2.17,8.6),
                    (2.14,.92,2.04,7.93), (7.96,1.35,2.38,8.26)]:
        for s in (-1,1):
            floor(p(x,h+w*.72,z-2.28), p(x+s*(w+.19),h-.19*.72,z-2.28), 2.47, 1.95, 1)
    p = frame('pier.0.0', 337.4, 87.5, -4)
    for x in (44.,69.36,152.,166.64):
        for s in (-1,1):
            floor(p(x-1.72,2.69,s*2.87),p(x+1.72,2.69,s*2.87),1.22,.16,2)


red = ('gloss',rgb(235,39,19))
gold = ('gloss',rgb(255,194,46))
jade = ('gloss',rgb(16,132,103))
ink = ('fabric',rgb(21,25,38))
paper = ('fabric',rgb(249,227,164))


def face(k, pts, paint):
    k.poly(pts,paint)
    k.poly(pts[::-1],paint)


def scale(k):
    # Gilt outline, dyed through. The hole is cut out, not painted.
    def rim(r):
        return [(0,r*cos(t*pi/6),r*.84*sin(t*pi/6)) for t in range(12)]
    outer, inner = rim(.135), rim(.057)
    for i in range(12):
        face(k,[outer[i-1],outer[i],inner[i],inner[i-1]],gold if i%3 else red)
    k.tube(outer+[outer[0]],.009,gold,5)


def joint(k):
    for s in (-1,1):
        with k.at(.027*s,0,.14):
            scale(k)
        k.tube([(s*.034,.114,.005),(s*.034,.114,.032)],.024,gold)
    k.tube([(0,.152,-.024),(0,.14,.31)],.029,gold)
    k.tube([(0,-.13,-.016),(0,-.14,.30)],.018,red)
    face(k,[(0,.135,0),(0,.293,.24),(0,.13,.176)],jade)
    face(k,[(0,.135,.02),(0,.265,.23),(0,.14,.09)],gold)
    for y in (-1,1):
        face(k,[(0,.14*y,0),(0,.008*y,0),(0,.13*y,.147),(0,.143*y,.31)],red)
        face(k,[(0,.14*y,.31),(0,0,.30),(0,.13*y,.147)],red)


def dragon(k):
    k.tube([(0,.015,.19),(0,.049,0),(0,.067,-.22),(0,.081,-.47)],
           [.118,.243,.151,.104],red,12)
    k.tube([(0,-.03,-.05),(0,-.206,-.29),(0,-.204,-.48)],[.092,.047,.031],gold,9)
    for s in (-1,1):
        def line(points,width,m):
            k.tube([(s*x,y,z) for x,y,z in points],width,m,8)
        line([(.09,.21,-.037),(.157,.384,.14),(.208,.40,.32),(.2,.5,.44)],[.055,.043,.032,.003],gold)
        line([(.125,.329,.074),(.139,.502,.17)],[.03,.004],gold)
        for i in range(4):
            line([(.12,.19-.078*i,0),(.195,.25-.105*i,.187),(.222,.33-.151*i,.49)],
                 [.054,.064,.002],jade if i%2 else gold)
        line([(.09,.083,-.43),(.221,.077,-.54),(.27,.16,-.59),(.285,.214,-.53)],.012,gold)
        line([(.085,-.05,-.13),(.081,-.034,-.395)],.023,gold)
        line([(.076,-.013,-.35),(.076,-.119,-.359)],[.032,.003],paper)
        for radius,x,m in [(.107,.169,gold),(.081,.203,paper),(.053,.223,ink),(.018,.239,paper)]:
            line([(x,.155,-.131),(x+.018,.155,-.131)],radius,m)
        line([(.058,.155,-.18),(.146,.238,-.12),(.221,.306,.14)],[.04,.045,.001],red)
        line([(.03,-.204,-.344),(.046,-.361,-.215),(.06,-.409,-.14)],[.048,.025,.002],red)
    k.tube([(0,-.77,.088),(0,.1,.088)],.018,ink)


def sheet(k):
    k.box(-.33,-.22,-.008,.33,.22,.008,paper)
    for s in (-1,1):
        k.bars((-.31,.199*s,0),(.31,.199*s,0),.016,red)
        for i in range(5):
            k.box(.087*i-.22,-.16,s*.009,.087*i-.208,.11-i*.02,s*.009+.004,ink)
    k.letters('47',.215,.067,.011,.091,ink)


def coat(k):
    for s in (-1,1):
        k.tube([(.08*s,.57,0),(.20*s,.41,.10),(.18*s,.074,.16)],[.095,.076,.048],ink)
        k.tube([(.16*s,.43,.127),(.11*s,.552,.089),(.02*s,.39,.208)],.027,('fabric',rgb(56,59,75)))
    k.tube([(0,.028,0),(0,.36,0),(0,.523,0),(0,.61,0)],[.278,.226,.239,.131],ink,12)
    with k.at(.102,.358,.222,roll=-19):
        k.box(-.084,-.04,-.017,.084,.045,.016,paper)
        k.box(-.078,-.025,.016,-.063,.036,.019,red)


def fit(old,new):
    k = Toys(old,checks='off')
    floors(k)
    for name,draw in [('head',dragon),('hide',joint),('scale',scale),('paper',sheet),('coat',coat)]:
        m = Kit()
        draw(m)
        k._mesh('roofs_'+name,(0,0,0),m,0)
        k.props.pop()  # carried, never a static instance
    k.save(new)


if __name__ == '__main__':
    fit(*map(Path,sys.argv[1:]))
