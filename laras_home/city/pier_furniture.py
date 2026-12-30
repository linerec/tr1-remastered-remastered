"""Ironwork, joinery and concessions from the toll gate out to the fishing rail."""
import math
import numpy as np
from kit import Hole
from pavilion import (pi, rgb, arch, disc, rect, sphere, light, ring, turret,
                      cream, ivory, green, pale, gold, wine, red, ink, iron, walnut, bulb)
import market as mkt
import market_paint as mpaint
import seaside

colours = (rgb(236,65,51),rgb(255,205,68),rgb(50,190,159),rgb(90,144,242),rgb(243,121,166))


def bench(k):
    k.stop(-2.36,0,-.56,2.36,.47,.56)
    k.stop(-2.36,.47,-.1,2.36,1.02,.1)
    for s in (-1,1):
        with k.at(scale=(1,1,s)):
            for j in range(5):
                k.box(-2.4,.406,.061+.105*j,2.4,.474,.157+.105*j,walnut if j%2 else ('oak',rgb(205,149,86)))
            for j in range(4):
                z = .127-.027*j
                k.box(-2.4,.53+j*.14,z-.034,2.4,.649+j*.14,z+.034,green)
            for x in (-2.2,0,2.2):
                k.line([(x,.01,.52),(x,.08,.43),(x,.38,.32),(x,.38,.08),(x,1.09,0)],.089,iron)
                k.box(x-.09,0,.39,x+.09,.052,.59,iron)
                if not k.fine:
                    continue
                k.line([(x,.09,.41),(x,.325,0),(x,.37,.56),(x,.56,.56),(x,.69,.49),(x,.74,.33),(x,.74,.07)],.059,green)
                k.line([(x,.56+.071*math.sin(a),.44+.089*math.cos(a)) for a in np.linspace(0,2*pi,11)],.035,gold)
                k.boxes([(x-.014,.474,.10+i*.105,x+.014,.485,.132+i*.105) for i in range(5)],'steel')
    k.box(-2.43,1.06,-.086,2.43,1.14,.086,walnut)
    k.box(-.28,.816,-.135,.28,.93,-.115,gold)


def standard(k,x,z):
    k.stop(x-.17,0,z-.17,x+.17,4.,z+.17)
    with k.at(x,0,z):
        k.lathe([(.26,0),(.26,.1),(.2,.17),(.16,.32),(.13,.81),(.19,.9),(.18,.97),(.09,1.12),(.064,3.44),(.13,3.52),(.077,3.61),(.078,4.)],12 if k.fine else 6,iron)
        for h in (.22,1.,3.49):
            k.lathe([(.142,h),(.148,h+.073)],10 if k.fine else 5,gold)
        for s in (-1,1):
            k.line([(0,3.1,0),(0,3.22,s*.33),(0,3.54,s*.6),(0,3.67,s*.6)],.07,iron)
            if k.fine:
                k.line([(0,3.38+.16*math.sin(a),s*(.24+.16*math.cos(a))) for a in np.linspace(0,2*pi,13)],.041,green)
        for v,h in ((0,4.24),(-.6,3.85),(.6,3.85)):
            k.lathe([(.068,h-.33),(.18,h-.26),(.167,h-.185)],12 if k.fine else 5,green,(0,0,v))
            sphere(k,0,h,v,.253,('lamp',rgb(255,244,212)),24)


def festoon(k,x,z,v):
    p = [(x+13*t,4.02-2.73*t*(1-t),z+(v-z)*t) for t in np.linspace(0,1,13)]
    k.line(p,.025,iron)
    for j,(u,y,b) in enumerate(p[1:-1]):
        if not k.fine and j%2:
            continue
        k.lathe([(.046,y-.124),(.041,y-.04),(.018,y+.01)],6,iron,(u,0,b))
        sphere(k,u,y-.188,b,.083,('lamp',colours[(j+int(x))%5]),14,1.26)


def railings(k,outline):
    a,b = [],[]
    for l,r in zip(outline,outline[1:]):
        dx,dz = np.subtract(r,l)
        length = math.hypot(dx,dz)
        n = max(1,round(length/2.07))
        with k.at(l[0],0,l[1],-math.degrees(math.atan2(dz,dx))):
            k.stop(0,0,-.046,length,1.13,.046)
            k.rail([(0,0,0),(length,0,0)],1.12,ivory,length/n,2,.039,.055)
            k.box(0,.125,-.037,length,.18,.037,green)
            if not k.fine:
                continue
            # Pairs of opposed C scrolls meet over a short central stem.
            for i in range(n):
                u = length*(i+.5)/n
                a.append((u,.16,0))
                b.append((u,1.12,0))
                for s in (-1,1):
                    h = .39*length/n
                    p = [(u+s*h,.16,0),(u,.56,0),(u+s*h,.98,0)]
                    p.extend((u+s*(h-.185+.185*math.cos(t)),.846+.155*math.sin(t),0) for t in np.linspace(pi/4,pi*1.86,8))
                    a.extend(p[:-1])
                    b.extend(p[1:])
            k.bars(a,b,.033,ivory)
            a.clear()
            b.clear()


def planks(k,side):
    if not k.fine:
        k.slab(seaside.edge(),0,'planks')
        return
    k.slab(seaside.edge(),-.046,'felt')
    rows,nails = [],[]
    for x in np.arange(0.,236.,.25):
        z = np.interp(x+.125,*side.T)-.03
        rows.append((x,-.052,-z,x+.243,0,z))
        for v in (-z+.25,z-.25,-2.2,2.2):
            nails.append((x+.101,0,v-.014,x+.132,.006,v+.014))
    k.boxes(rows,'planks','d')
    k.boxes(nails,'steel','dlrfb')


def kiosk(k,kind):
    title = ('MINT ROCK','READINGS','TACKLE','DOUGHNUTS')[kind]
    m = (red,('gloss',rgb(91,50,127)),green,('gloss',rgb(216,89,44)))[kind]
    k.solid(-1.52,0,-1.04,1.52,.16,1.04,'planks')
    k.solid(-1.52,.16,-1.04,1.52,2.58,-.94,m)
    k.solid(-1.53,.16,.68,1.53,1.02,1.05,m)
    k.solid(-1.54,.16,-1.,-1.44,2.58,.97,m)
    k.box(-1.64,1.,.59,1.64,1.1,1.26,walnut)
    k.box(-1.55,2.39,-1.05,1.55,2.56,1.08,cream)
    for x in (-1.48,1.48):
        k.box(x-.075,0,.92,x+.075,2.79,1.07,cream)
    for i in range(12):
        x = -1.8+.3*i
        k.box(x,2.43,-1.29,x+.301,2.59,1.43,m if i%2 else ivory)
        if k.fine:
            k.plate(disc(x+.15,2.44,.148,16),[],1.39,1.435,m if i%2 else ivory,back=True,edge=True)
    k.box(-1.72,2.57,-1.18,1.72,2.69,1.26,green)
    for a in (0,180):
        with k.at(0,0,.05,a):
            k.box(-1.5,2.63,.82,1.5,3.24,1.03,m)
            k.box(-1.46,2.68,1.03,1.46,3.19,1.07,ink)
            k.letters(title,0,2.8,1.07,.285,cream,lift=0,deep=.044)
            k.box(-1.57,3.24,.77,1.57,3.31,1.11,gold)
    if not k.fine:
        return
    for x in np.linspace(-1.32,1.32,9):
        k.box(x-.13,.16,1.05,x+.13,.89,1.072,cream)
        k.box(x-.11,.21,1.072,x+.11,.83,1.092,m)
        sphere(k,x,2.7,1.105,.052,bulb,8)
    # 25 cm deep photographic timber shelves on the back wall (each kiosk its own trade, zero repeats).
    backs = (
        ('back_sweet_jars', 'back_tea_caddies'),
        ('back_books', 'back_hats'),
        ('back_fishing_tackle', 'back_tools'),
        ('back_bread', 'back_sweet_jars'),
    )[kind]
    k.box(-1.44, .16, -.94, 1.44, .88, -.68, cream, 'db')
    mpaint.back_shelf(k, -1.44, .88, 1.44, 2.38, -.94, backs[0], depth=.25, frame_mat=cream, back_name2=backs[1], ox=(.15*kind) % 1.0)
    def counter_tray(cx, w, photo, ox=0., oy=0., bulge=.022, relief=.018, tilt=15., rim='planks'):
        d = .50
        with k.at(cx, 1.12, .94, tilt=tilt):
            k.boxes([(-w/2, 0, d/2-.016, w/2, .062, d/2), (-w/2, 0, -d/2, w/2, .068, -d/2+.016),
                     (-w/2, 0, -d/2, -w/2+.016, .064, d/2), (w/2-.016, 0, -d/2, w/2, .064, d/2)], rim, 'd')
            mpaint.relief_bed(k, -w/2+.018, -d/2+.018, w/2-.018, d/2-.018, .054, photo, ox=ox, oy=oy, bulge=bulge, relief=relief, nx=6, nz=4, ao=.98)
    def cash_till(cx, cz=.90):
        with k.at(cx, 1.10, cz):
            k.box(-.21, 0, -.16, .21, .09, .16, ('gloss', rgb(168, 162, 146)), 'd')
            k.box(-.19, .09, -.15, .19, .26, .11, ('gloss', rgb(184, 178, 162)), 'd')
            tm, (u0, v0, u1, v1) = mpaint.single_uv('till_1990s')
            k.quads([[(-.18, .09, .115), (.18, .09, .115), (.18, .26, .115), (-.18, .26, .115)]], tm,
                    uv=[[(u0, v0), (u1, v0), (u1, v1), (u0, v1)]], ao=.92)
    if kind==0:
        # MINT ROCK: heaped loose sweets & seaside fudge/nuts trays + vintage labelled glass sweet jars + rock sticks + till.
        counter_tray(-.92, .82, 'sweets_loose', ox=.05, oy=.10, bulge=.024, relief=.020)
        counter_tray(-.02, .82, 'nuts_dried_fruit', ox=.25, oy=.15, bulge=.022, relief=.018)
        for j, (jx, jc) in enumerate(((-1.38, rgb(138, 52, 46)), (.54, rgb(162, 118, 48)), (.72, rgb(64, 108, 82)))):
            mpaint.sweet_jar(k, jx, 1.10, .82, jc, red if j % 2 else gold, scale=1.02)
        for i in range(5):
            k.tube([(-1.26 + i*.075, 1.16, 1.18), (-1.18 + i*.075, 1.18, 1.04)], .012, ('gloss', colours[i % 5]))
        cash_till(1.12, .88)
        mkt.card(k, -.92, 1.13, 1.21, 0)
        mkt.card(k, -.02, 1.13, 1.21, 4)
    elif kind==1:
        k.lathe([(.24,1.1),(.14,1.19),(.18,1.22)],12,gold,(0,0,.92))
        sphere(k,0,1.40,.92,.22,('chrome',rgb(142,187,254)),14)
        counter_tray(-.68, .58, 'birthday_cards', ox=.15, oy=.20, bulge=.012, relief=.012)
        counter_tray(.68, .58, 'jewellery_trays', ox=.35, oy=.20, bulge=.014, relief=.014)
        for s in (-1,1):
            k.box(1.18*s-.22,1.11,.94,1.18*s+.22,1.44,1.02,ink)
            k.ngon(disc(1.18*s,1.28,.12),1.032,gold)
            k.ngon(disc(1.18*s+.045,1.30,.098),1.042,ink)
    elif kind==2:
        # TACKLE: realistic slender cork-handled fishing rods on left + heaped tackle/tools & torches trays + tackle box + till.
        for i in range(5):
            x = -1.36 + i*.095
            k.line([(x, 1.10, .86), (x + .12, 2.26, .66)], .011, iron if i % 2 else green)
            k.lathe([(.018, 1.12), (.020, 1.34)], 8, ('oak', rgb(176, 132, 82)), (x + .012, 0, .84))
            k.lathe([(.028, 1.26), (.028, 1.30)], 8, 'steel', (x + .026, 0, .87))
        counter_tray(-.46, .78, 'tools_second_hand', ox=.12, oy=.08, bulge=.018, relief=.018)
        counter_tray(.40, .78, 'batteries_torches', ox=.08, oy=.18, bulge=.016, relief=.016)
        k.box(-.88, 1.10, .64, -.54, 1.26, .84, green, 'd')
        k.box(-.89, 1.25, .63, -.53, 1.28, .85, gold, 'd')
        cash_till(1.10, .88)
        mkt.card(k, -.46, 1.13, 1.20, 6)
        mkt.card(k, .40, 1.13, 1.20, 7)
    else:
        # DOUGHNUTS: paper-lined steel trays with real buns/cakes & loaves relief + 3D golden ring doughnuts breaking edge + till.
        counter_tray(-.88, .84, 'buns_cakes', ox=.10, oy=.10, bulge=.022, relief=.018, tilt=9., rim='steel')
        counter_tray(.04, .84, 'bread_loaves', ox=.40, oy=.20, bulge=.024, relief=.020, tilt=9., rim='steel')
        for i in range(6):
            ring(k, -1.16 + i*.19, 1.19, 1.10 - (i % 2)*.08, .054, .036, ('gloss', rgb(196, 118, 46)), 8)
        cash_till(1.06, .88)
        mkt.card(k, -.88, 1.13, 1.20, 3)
        mkt.card(k, .04, 1.13, 1.20, 1)


def binoculars(k):
    k.stop(-.18,0,-.18,.18,1.62,.18)
    k.lathe([(.28,0),(.28,.106),(.15,.2),(.078,1.23),(.16,1.27),(.11,1.45)],14,green)
    k.box(-.136,.94,-.18,.135,1.21,-.07,iron)
    k.box(-.06,1.08,-.192,.06,1.11,-.18,gold)
    for x in (-.12,.12):
        k.tube([(x,1.42,-.42),(x,1.54,.42)],.097,'chrome',14)
        k.tube([(x,1.5,.24),(x,1.55,.47)],.125,green,14)
        k.tube([(x,1.55,.47),(x,1.56,.49)],.1,ink,14)
        k.tube([(x,1.408,-.49),(x,1.42,-.4)],.062,iron,12)


def chair(k,m):
    k.stop(-.34,0,-.5,.34,.68,.5)
    for s in (-.34,.34):
        k.line([(s,0,.54),(s,1.035,-.57)],.053,walnut)
        k.line([(s,0,-.54),(s,.52,.42)],.052,walnut)
        k.line([(s,0,-.54),(s,.62,-.16)],.044,walnut)
    for i,x in enumerate(np.linspace(-.34,.255,8)):
        k.sheet([[(u,y,z) for y,z in ((1.03,-.57),(.48,-.29),(.36,.05),(.51,.42))] for u in (x,x+.085)],m if i%2 else ivory,two=True)
    for y,z in ((1.03,-.57),(.51,.42),(.04,-.5)):
        k.line([(-.35,y,z),(.35,y,z)],.052,walnut)


def chair_green(k):
    chair(k, green)


def chair_wine(k):
    chair(k, wine)


def furniture(k):
    side = np.array(seaside.edge()[:8])
    planks(k,side)
    railings(k,seaside.edge())
    def width(x):
        return np.interp(x,*side.T)-.61
    for x in range(14,230,13):
        for s in (-1,1):
            standard(k,x,width(x)*s)
            if x<216 and abs(x+6.5-118)>19 and not 167<x<190:
                festoon(k,x,width(x)*s,width(x+13)*s)
    for x in np.arange(20.5,181,13.):
        if abs(x-118)>14:
            with k.at(x,0,0):
                bench(k)
    for i,x in enumerate((44.,66.,152.,170.)):
        for s in (-1,1):
            with k.at(x,0,s*3.57,180 if s>0 else 0):
                kiosk(k,(i+(2 if s>0 else 0))%4)
    for s in (-1,1):
        turret(k,3.2,s*4.,1.54,5.33)
        for x in (28.,87.,136.,196.,225.):
            with k.at(x,0,s*(width(x)-.38),0 if s>0 else 180):
                binoculars(k)
        for x in (18.,51.,98.,146.,178.,191.,215.):
            with k.at(x,0,s*(width(x)-.02)):
                k.stop(-.28,0,-.28,.28,.93,.28)
                k.lathe([(.29,0),(.29,.83),(.33,.85),(.33,.95),(.25,.96),(.25,.82)],14 if k.fine else 6,green,cap=False)
                k.lathe([(.252,.8),(.252,.82)],12,ink)
                for y in (.14,.79):
                    ring(k,0,y,0,.291,.03,gold,12)
            with k.at(x+1.42,.64,s*(width(x)+.48),tilt=90):
                for i in range(8):
                    k.tube([(.363*math.cos(t),0,.363*math.sin(t)) for t in np.linspace(i*pi/4,(i+1)*pi/4,5)],.093,red if i%2==0 else cream,8)
    # Seasonal deckchairs are placed dynamically by src/city_rides.cpp (pier_chair_g / pier_chair_w) in dry summer weather.
    # Rod rests, lines over the end, bait pails.
    for z in (6.,-5.):
        k.tube([(234.95,.85,z+.28),(239.6,2.38,z+.32)],.029,green,8)
        k.tube([(239.6,2.38,z+.32),(239.58,-9.,z+.34)],.009,'steel',4)
        k.lathe([(.16,0),(.22,.36),(.195,.36),(.17,.04)],14,'steel',(234.82,0,z-.72))
        k.tube([(235.15,.86,z+.22),(235.15,.86,z+.35)],.106,'steel',10)
    with k.at(11.,0,3.,180):
        k.solid(-.32,0,-.35,.32,.12,.39,'steel')
        k.solid(-.15,0,-.31,.15,1.45,-.15,red)
        k.tube([(0,1.38,-.36),(0,1.38,-.08)],.36,red,24)
        k.ngon(disc(0,1.38,.311,28),-.071,cream)
        for t in np.linspace(-2.4,2.4,21):
            k.line([(r*math.sin(t),1.38+r*math.cos(t),-.058) for r in (.24,.285)],.014,ink)
        k.line([(0,1.38,-.041),(-.06,1.6,-.041)],.024,red)
        k.letters('WEIGH',0,.89,-.13,.136,ivory,deep=.03)
    for angle,text in ((-90,'KINGSMERE PIER'),(90,'COME AGAIN')):
        with k.at(3.2,0,0,angle):
            outer = arch(0,3.89,5.64,3.44,1.64)
            inner = arch(0,3.89,4.96,1.23,1.18)
            k.plate(Hole(np.concatenate([outer.p[1:],outer.p[:1],inner.p[:1],inner.p[:0:-1]])),[],0,.41,green,back=True,edge=True)
            k.letters(text,0,5.43,.41,.5,ivory,wide=4.34,deep=.09,neon=rgb(252,198,90),lift=0)
            k.ngon(disc(0,6.61,.49),.433,cream)
            k.line([(0,6.99,.46),(0,6.61,.46),(.22,6.51,.46)],.052,iron)
            for t in np.linspace(0,pi,22):
                sphere(k,2.68*math.cos(t),5.7+1.47*math.sin(t),.42,.066,bulb,8)
    k.stop(2.8,4.5,-2.47,3.6,6.6,2.47)
