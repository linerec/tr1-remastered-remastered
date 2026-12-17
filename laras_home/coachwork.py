"""Remaster bodies in the same local frame as the CAB2 doors and driver."""
from functools import lru_cache
from math import sin, cos, pi, tau

import numpy as np

from west90 import Shapes


@lru_cache(maxsize=3)
def body(oid):
    bus, cab = oid==138, oid==137
    w,l = (477,1360) if bus else (373,916) if cab else (360,867)
    paint,trim = (1,12) if bus else (0,14) if cab else (2,13)
    roof = 872 if bus else 778 if cab else 696
    seat = 945 if bus else 108 if cab else 102
    front, rear = seat+265, seat-227
    g=Shapes()

    def box(m,x,h,z,width,height,depth,r=0):
        g.box(0,m,(x,h,z),(width,height,depth),bevel=r)

    def bar(m,a,b,r,n=8):
        g.bar(0,m,a,b,r,n)

    def shell(m,*levels):
        # Rounded, variable sections. Each section is height, width from
        # centre, rear, front, corner radius. The corners are true arcs.
        V,F=[],[]
        for h,x,a,b,r in levels:
            r=min(r,x-.1,(b-a)/2-.1)
            for k,(u,v) in enumerate(((x-r,b-r),(-x+r,b-r),(-x+r,a+r),(x-r,a+r))):
                for j in range(4):
                    t=(k+j/3)*pi/2
                    V.append((u+r*cos(t),h,v+r*sin(t)))
        n=16
        for start in range(0,len(V)-n,n):
            for i in range(n):
                a,b=start+i,start+(i+1)%n
                F.extend([(b,a,a+n),(b,a+n,b+n)])
        top=len(V)-n
        for i in range(1,n-1):
            F.extend([(0,i,i+1),(top,top+i+1,top+i)])
        g.add(0,m,V,F)

    shell(10,(103,w-65,-l+65,l-65,62),(147,w-24,-l+9,l-9,53))
    shell(trim,(134,w-16,-l+14,l-14,45),(171,w+1,-l,l,38),(197,w,-l,l,33))
    shell(paint,(192,w,-l,rear,32),(383,w,-l,rear,46),(430,w-16,-l+29,rear,51))
    shell(paint,(191,w,front,l,26),(351,w,front,l,35),(409,w-15,front,l-11,40),
          (436,w-38,front,l-64,52))
    if bus:
        shell(1,(420,w-8,-l,rear,49),(862,w-8,-l,rear,49))
        shell(1,(851,w,-l,l,46),(1534,w,-l,l,49),(1615,w-16,-l+13,l-13,63),
              (1652,w-53,-l+39,l-39,84),(1667,w-122,-l+86,l-86,100))
        for h in (907,1582):
            shell(5,(h-22,w+2,-l-2,l+2,57),(h+22,w+2,-l-2,l+2,57))
        for h in (666,1334):
            for d in (-1,1):
                for k in range(5 if h==666 else 6):
                    z=-1075+425*k
                    x=d*(w+1)
                    box(3,x,h,z,12,333,389,4)
                    box(4,x+6*d,h,z,6,300,358,2)
                    box(11,x+11*d,h+69,z,5,9,372)
                    box(6,x+11*d,h-153,z,6,6,376)
                for sign in (-1,1):
                    if sign==1 and h==666:
                        continue
                    box(3,d*213,h,sign*(l+2),403,332,10)
                    box(4,d*213,h,sign*(l+9),379,302,7)
                    box(11,d*213,h+76,sign*(l+14),385,10,5)
                box(12,d*(w+4),1021,0,12,119,1270)
        box(0,0,1018,l+7,630,142,22,7)
        for z in range(-1050,1150,305):
            box(14,0,1118,z,638,27,30)
    else:
        tail=-688 if cab else -553
        rake=60 if cab else 117
        shell(3,(411,w-26,tail-66,rear,44),(469,w-26,tail-43,rear,39),
              (roof-57,w-47,tail+rake,rear,38))
        shell(paint,(roof-56,w-9,tail+rake-19,front+4,54),
              (roof-18,w-24,tail+rake,front-15,74),
              (roof,w-68,tail+rake+36,front-39,92))
        for d in (-1,1):
            # Slanted quarter-light frame, swept C pillar and opening B pillar.
            for z1,z2,r in ((tail-36,tail+rake,21),(rear-6,rear-6,17)):
                bar(paint,(d*(w-23),413,z1),(d*(w-43),roof-39,z2),r)
            bar(6,(d*(w-6),421,tail-34),(d*(w-6),421,rear-6),6)
            box(6,d*w,388,-421,10,14,77,4)
            bar(11,(d*(w-22),437,front),(d*(w-22),424,l-116),6)
        if cab:
            box(0,0,785,210,237,82,106,25)
            box(7,0,792,212,211,63,104,16)
            bar(6,(0,444,front),(0,444,l-73),6)
        else:
            shell(5,(roof-9,w-45,tail+rake+18,front-25,82),
                  (roof+6,w-109,tail+rake+90,front-104,84))
    # Leave the player's sight line clear through the windscreen.
    box(10,0,199,seat,2*w-55,24,520,25)
    box(11,0,411,front-13,2*w-54,49,84,24)
    for d in (-1,1):
        # A raked windscreen and a pair of wipers sit ahead of the moving
        # door frames. Keep these off the cabin bone so the glass stays put.
        rake=13 if bus else 86 if cab else 152
        bar(paint,(d*(w-29),412,front+rake),(d*(w-14),roof-35,front-3),19)
        bar(10,(d*(w-111),437,front+rake-4),(d*(w-228),465,front+rake-18),6,6)
        bar(11,(d*(w-72),449,front+rake-10),(d*(w-292),478,front+rake-22),4,6)
        bar(trim,(d*(w-22),roof-42,rear-11),(d*(w-22),roof-42,front),15)
        box(14,d*166,266,seat-10,284,95,229,49)
        box(10,d*166,405,seat-139,284,297,60,24)
        box(14,d*166,575,seat-148,147,88,60,24)
    bar(10,(173,408,front-23),(173,450,front-189),15)
    def rim(i):
        return 173+86*cos(tau*i/16),450+86*sin(tau*i/16),front-190
    for i in range(16):
        bar(10,rim(i),rim(i+1),10,6)
        if i in (0,8,12):
            bar(11,(173,450,front-190),rim(i),7,6)
    for d in (-1,1):
        for side in (-1,1):
            x=side*(w-80)
            g.cyl(0,6,(x,308,d*(l+3)),(0,0,d),53,25,14,48)
            g.cyl(0,9 if d==1 else 8,(x,308,d*(l+18)),(0,0,d),42,12,14,34)
            box(7,x,382,d*(l+4),66,20,15,6)
        box(6,0,178,d*(l+6),w*2-16,46,60,26)
        box(15 if d<0 else 5,0,133,d*(l+15),184,39,15,6)
        for z in (-l*.64,l*.64):
            r=156 if bus else 136
            for off,size,t,depth,m in ((0,r-8,r,64,10),(37,r,r-21,14,10),
                                       (47,r*.65,r*.54,12,11),(53,43,32,14,6)):
                g.cyl(0,m,(d*(w-19+off),r,z),(d,0,0),size,depth,24,t)
            for j in range(8):
                a=tau*j/8
                g.cyl(0,14,(d*(w+35),r+56*sin(a),z+56*cos(a)),(d,0,0),12,5,7)
    box(10,0,305,l+6,254,158,15)
    for j in range(-5,6):
        if cab:
            bar(6,(j*22,236,l+17),(j*22,377,l+17),5,6)
        else:
            box(11,0,305+j*13,l+17,230,5,7)
    points,ids=[],[]
    for _,m,V,F in g.parts:
        q=np.rint(V[F]).astype(int)
        ok=np.any(np.cross(q[:,1]-q[:,0],q[:,2]-q[:,0]),axis=1)
        points.append(q[ok])
        ids.append(np.full(ok.sum(),m))
    return np.concatenate(points),np.concatenate(ids)
