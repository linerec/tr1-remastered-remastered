"""A suburban main road and a country lane wind back to different town streets.
No navigation boards. The map points at buildings, not the through road.
"""
from math import cos, sin, pi, hypot
from random import Random

import streetscape as s
import hedgerows


def drive():
    # Centreline, clockwise. Follow every room link even at the bend.
    for z in range(260,433):
        yield 23,z
    for i in range(101):
        a=i*pi/100
        yield int(38.5-15*cos(a)),int(432+15*sin(a))
    for z in range(432,259,-1):
        yield 53,z
    for x in range(52,22,-1):
        yield x,260


def ceiling(x,z,h,sky):
    if 18<=x<29 and 352<=z<357 and h==0:
        return -3
    return sky


def asphalt(x,z):
    if z>=432:
        return False  # the bend uses a continuous road surface over the turf
    return (abs(x-23.5)<4.6 or (z>=260 and abs(x-53.5)<3.6)
            or (z<260 and abs(x-45.5)<2.6)
            or (23<=x<=56 and abs(z-260.5)<2.6))


def surface(b,H,box):
    lo,start,hi,end=box
    for z in range(start,end):
        def material(x):
            # Use a non-bladed underlay under the arc and vehicle aprons.
            if z>=432 and abs(hypot(x+.5-38.5,z+.5-432)-15)<4.2:
                return 'turf'
            if z<308 and z-start>=22 and (29<=x<33 or 58<=x<62):
                return 'court'
            if ((start in (308,398) and 28<=x<32 or start==368 and 57<=x<61)
                    and 6<=z-start<=11):
                return 'court'
            if asphalt(x+.5,z+.5):
                return 'asphalt'
            if z<309 and (17<=x<30 or 48<=x<59 or z<265):
                return 'walk'
            return 'field' if z<355 or x<42 else 'grass'
        u=lo
        while u<hi:
            r=u+1
            while r<min(hi,u+4) and material(r)==material(u):
                r+=1
            b.flat(u,z,r,z+1,0,material(u))
            u=r
    west=lo==12
    # A quiet lane returns to the second city entrance across the junction.
    for z in range(start,min(end,432)):
        if 257<=z<264:
            continue
        cx=23.5 if west else 45.5 if z<260 else 53.5
        w=4.31-1.05*max(0,z-412)/20 if west else 2.3 if z<260 else 3.26
        for sign in (-1,1):
            x=cx+sign*w
            u=x-sign*1.05/20 if west and z>=412 else x
            s.face(b,[(x-.028,z,.024),(x+.028,z,.024),
                      (u+.028,z+1,.024),(u-.028,z+1,.024)][::-1],'white')
        if z%3==0:
            b.flat(cx-.046,z,cx+.046,z+.91,0,'white',7)
        if west and z<412:
            for x in (cx-2.19,cx+2.19):
                if z%3==1:
                    b.flat(x-.028,z,x+.028,z+.72,0,'white',6)
    if start==248:
        for x in range(max(28,lo),min(50,hi),3):
            if not 42<=x<=47:
                b.flat(x,260.46,x+1,260.54,0,'white',6)
        for x in ((19,20,21,22,23,24,25,26,27) if west else (43,44,45,46,47)):
            b.flat(x+.12,254.3,x+.63,255.7,0,'white',8)
    if start==428:
        # Each arc shares its last two vertices with the next. Keep the
        # markings above the road surface, including at the room join.
        for i in range(64):
            def point(j,r,h=.055):
                a=j*pi/64
                return 38.5-r*cos(a),432+r*sin(a),h
            if (point(i+.5,15)[0]<42)!=west:
                continue
            for r in (11.5,13.25,15,16.75):
                s.face(b,[point(i,r,.02),point(i,r+1.75,.02),
                          point(i+1,r+1.75,.02),point(i+1,r,.02)],'asphalt')
            for r in (11.71,18.23,15):
                if r==15 and i%3:
                    continue
                s.face(b,[point(i,r),point(i,r+.071),point(i+1,r+.071),point(i+1,r)],'white')


def verge(b,H,box,rng):
    lo,start,hi,end=box
    west=lo==12
    x=lo if west else hi
    sign=1 if west else -1
    # Broken hedgerows rise with the banks, instead of vertical block scenery.
    for z in range(start,end,2):
        def p(d,t):
            return x+sign*d,t,(3-d)*(.94+.54*sin(t*.31)+.35*cos(t*.13))
        q=[p(0,z+2),p(3,z+2),p(3,z),p(0,z)]
        s.face(b,q if west else q[::-1],'bank')
        for j in (z,z+1):
            H[lo if west else hi-1,j]=5
    z=start+2.1
    while z<end-2:
        u=lo+rng.uniform(2.91,4.47) if west else hi-rng.uniform(3.28,5.64)
        if not (west and 350<=z<=359):
            s.tree(b,u,z,rng.uniform(.8,1.88))
        z+=rng.uniform(2.81,6.04)
    if start==428:
        for x in range(lo,hi):
            H[x,457]=4
        for x in range(lo+3,hi-2,4):
            s.tree(b,x,454+rng.uniform(-.3,.5),rng.uniform(1,1.54))
        for x in range(lo,hi,3):
            s.face(b,[(x,458,6),(x+3,458,6),(x+3,455,0),(x,455,0)],'bank')


def overpass(b,H):
    for x,r in ((12,19),(28,42)):
        b.box((x+r)/2,354.5,r-x,5,0,16,'brick2','grass')
        for i in range(x,r):
            for z in range(352,357):
                H[i,z]=16
    b.box(23.5,354.5,9,5,13,16,'stone','roof')
    s.face(b,[(19,352,13),(28,352,13),(28,357,13),(19,357,13)],'brick2')
    for z in (351.97,357.03):
        b.box(27,z,30,.25,16,17,'base','cap')
        for i in range(12,42,2):
            b.box(i+.3,z,.36,.38,16,17.51,'brick2','stone')
        for x in (18.8,28.2):
            b.box(x,z,.57,.53,0,16,'stone','cap')
    b.hd_mode=True
    for x in (19.12,27.88):
        s.rod(b,(x,352,10.8),(x,357,10.8),.088,'iron')
        for z in (352.4,354.5,356.6):
            b.box(x,z,.23,.37,10.01,10.69,'lantern','iron')
    for z in (352,357):
        s.rail(b,12.4,z,41.6,z,base=16)
    b.hd_mode=False


def orchard(b,x,z):
    for i in range(2):
        for k in range(4):
            s.tree(b,x+4.31*i+.23*sin(k),z+5*k+.46*i,.84+.09*((i+k)%3))


def build(b,box,H):
    lo,z,hi,end=box
    west=lo==12
    rng=Random(z+lo)
    surface(b,H,box)
    verge(b,H,box,rng)
    if z<308:
        # Two different street frontages and a small green opposite the shops.
        x=29 if west else 58
        if z==248:
            if west:
                s.terrace(b,H,29,250,4,3)
            else:
                s.shelter(b,61,257)
                s.tree(b,65,253,1.33)
        s.terrace(b,H,x,z+19,4,3,shop=z==248)
        if z==278:
            s.terrace(b,H,x,z+6,4,3,shop=not west)
        for j in (4,16,26):
            if z==248 and j==4:
                continue
            b.hd_mode=True
            s.lamp(b,28.51 if west else 57.45,z+j,-1)
            b.hd_mode=False
        if west:
            for j in (5,12,22):
                s.tree(b,17.21,z+j,1.22)
        elif z==278:
            orchard(b,43.9,z+6)
        # Recessed car courts occupy the gap between terraces, off the road.
        a=31 if west else 60
        for j,col in enumerate(((138,39,43),(38,61,83),(125,122,104))):
            if not west and z==248 and j==2:
                continue
            p=z+23.5+j*2
            s.parked(b,H,a,p,1 if j%2 else -1,col)
            b.flat(a-2,p-.94,a+1.5,p+.94,0,'asphalt',3)
            b.flat(a-2,p+.935,a+1.5,p+.97,0,'white',5)
        b.hd_mode=True
        s.rail(b,a-2.06,z+22.98,a-2.06,z+28.5)
        if not west:
            s.shelter(b,65,z+27)
        b.hd_mode=False
        if z==248 and west:
            b.hd_mode=True
            s.shelter(b,35.4,264.5)
            b.hd_mode=False
    elif z==338 and west:
        overpass(b,H)
    elif z==428:
        b.hd_mode=True
        for i in range(36):
            def at(j):
                a=j*pi/36
                return 38.5-19.41*cos(a),432+19.41*sin(a)
            if (at(i+.5)[0]<42)==west:
                s.rail(b,*at(i),*at(i+1))
        b.hd_mode=False
        for x in ([30.3,34.8,39.6] if west else [44.2,47]):
            for j in (0,6):
                s.tree(b,x,430+j,1.01)
    else:
        if z in (308,398) and west or z==368 and not west:
            s.terrace(b,H,31 if west else 59,z+8,4,2)
            b.hd_mode=True
            s.cask(b,35 if west else 63,z+7.1)
            for k in range(3):
                s.cask(b,(32 if west else 60)+.52*k,z+7.3)
            b.hd_mode=False
        elif west:
            orchard(b,32,z+4)
        else:
            s.tree(b,61,z+4,1.73)
            s.tree(b,64,z+21,1.31)
        if not west:
            for j in (2,11,16,24):
                s.tree(b,45+rng.uniform(-1,1),z+j,rng.uniform(1,1.52))
        b.hd_mode=True
        for j in range(1,29,6):
            for x in ((18.51,28.51) if west else (49.52,57.5)):
                s.pole(b,x,z+j,0,1.24,.044,'white')
                s.pole(b,x,z+j,1.12,1.38,.047,'scarlet')
        a=30 if west else 59
        s.rail(b,a,z+1,a,z+6)
        s.rail(b,a,z+14,a,z+29)
        b.hd_mode=False
    hedgerows.verge(b,H,box)
