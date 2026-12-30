"""run.py closed_b OLD NEW. Engine shed, storm water and the park ventilator.

Dimensions below are on the centre lines. Builders return room coordinates
(including the offset from the front to the centre), as in deep_hall.
"""
import math
import sys
from pathlib import Path
from collections import namedtuple

import numpy as np
import kit
import rooms
import lotsof
import room_bake
import room_paint
import paint_closed_b
import closed_pictures
closed_pictures.hang()
import deep_hall as hall
import deep_things
import deep_train as train
from places_under import deep_room, append, FRONTS, DEEP
from room_kit import RoomKit, SHINY, ALWAYS
from things_under import board, MILK, STEEL, OAK, INK
from deep_things import BRASS, SOOT, WINE, IRON, PATINA
from kit import rgb, arch, rect
from deep_hall import polar, link

class ServiceRoom(RoomKit):
    def lamp(self, *args, group=0, **kw):
        super().lamp(*args, **kw)
        self.lamps[-1].group = group
        return self


def room(w,d,h):
    k = ServiceRoom(deep_room(w,d,h).site)
    k.marks['height'] = h
    return k


SIDE = 1024
BOTH = (-1,1)
RUST = ('gloss',rgb(82,61,48),SHINY)
RIM = ('gloss',rgb(86,82,74),SHINY)
LIGHT = ('gloss',rgb(255,198,111),ALWAYS)
SKY = ('gloss',rgb(191,225,252))
D = math.pi/180


def grate(k,a,b,c,d,y):
    # Edge flats and welded bearing bars. Keep the slots open to light and sight.
    with k.of(shade=False,dark=True):
        metal = ('gloss',rgb(54,58,58))
        k.boxes([(x-.003,y-.03,b,x+.003,y,d) for x in np.arange(a+.025,c,.052)],
                metal,skip='fb')
        k.boxes([(a,y-.042,z-.006,c,y-.03,z+.006) for z in np.arange(b+.04,d,.162)],
                metal,skip='lr')
        k.boxes([(a,y-.125,z-.017,c,y,z+.017) for z in (b,d)]+
                [(x-.016,y-.125,b,x+.016,y,d) for x in (a,c)],IRON)
        k.boxes([(x-.022,y-.18,b,x+.022,y-.04,d) for x in np.arange(a+1.44,c,1.44)],IRON)


def slab(k,a,b,c,d,y,thick=.23,tile='kb_mesh'):
    if tile=='kb_mesh':
        grate(k,a,b,c,d,y)
    else:
        with k.papered(tile,3.36,shiny=False):
            k.box(a,y-thick,b,c,y,d,None)
            if tile=='kb_flags':
                k.tag[-1]['bits'] |= 0x3000
    k.tread((a,y,(b+d)/2),(c,y,(b+d)/2),(d-b)/2,thick,257)


def edge(k,p,q,n):
    for a,b in pairs(np.linspace(p,q,1+math.ceil(math.dist(p,q)/8))):
        k.grip('LEDGE',a,b,n,49,2.35)


def pairs(points):
    return zip(points,points[1:])


def guard(k,p,q):
    base = np.linspace(p,q,1+math.ceil(math.dist(p,q)/1.54))
    k.bars(base,base+[0,1.02,0],.047,RIM)
    k.bars(base,base+[0,.13,0],.087,INK)
    for y,r,m in ((.13,.024,IRON),(.57,.023,RUST),(1.015,.033,RIM)):
        k.tube([base[0]+(0,y,0),base[-1]+(0,y,0)],r,m,7)
    if abs(p[1]-q[1])<.1:
        link(k,p,q,.09,0,1.04)
    else:
        for a,b in pairs(base):
            link(k,a,b,.09,0,1.04)


def lamp(k,x,y,z,turn=0,power=6):
    with k.at(x,y,z,turn=turn):
        k.box(-.078,-.39,-.04,.078,.17,.065,INK)
        k.tube([(0,-.31,0),(0,.22,.49),(0,.33,.49),(0,.33,0)],.034,RIM)
        k.tube([(0,-.13,.02),(0,-.13,.27)],.022,BRASS)
        k.put('kb_lamp',0,0,.51,turn=k.r.uniform(0,45),scale=.91)
        k.lamp(0,-.07,.78,(power*1.83,power*1.03,power*.49),.21)


def ladder(k,x,y,z,h,turn=0):
    # +z is the side one climbs from. z is the lip of the landing.
    with k.at(x,y,z,turn=turn):
        for s in BOTH:
            a = s*.36
            k.tube([(a,0,.12),(a,h-y+.57,.12),(a,h-y+.65,.03),(a,h-y+.65,-.11),(a,h-y,-.11)],.037,RIM,8)
            for v in np.arange(.32,h-y,1.39):
                k.box(a-.033,v,-.02,a+.033,v+.065,.14,IRON)
        rungs = np.linspace(.23,h-y-.075,round((h-y)/.29))
        k.bars([(-.37,v,.12) for v in rungs],[(.37,v,.12) for v in rungs],.047,STEEL)
        k.grip('LADDER',(0,0,.12),(0,h-y,.12),(0,1),49)
        edge(k,(-.48,h-y,0),(.48,h-y,0),(0,1))


def iron_chain(k,length):
    step = length/max(1,round(length/.19))
    for i in range(round(length/.19)):
        with k.at(y=-(i+.5)*step,turn=i*90):
            k.tube([(.066*math.cos(t),.131*math.sin(t),0) for t in np.arange(10)*math.pi/5],.018,RIM,5,closed=True)


def drain(k,x,y,z,h):
    k.tube([(x,y,z),(x,h,z)],.156,RUST,12)
    for v in np.arange(y+.45,h,2.72):
        k.lathe([(.153,v),(.209,v+.03),(.209,v+.135),(.154,v+.15)],12,RIM,(x,0,z))
        k.box(x-.09,v+.03,z-.39,x+.09,v+.13,z,INK)
    k.grip('PIPE',(x,y,z+.15),(x,h,z+.15),(0,1),16)


def mouth(k,x,y,other,reach=5.55):
    # In a wall's frame looking into the hall.
    with k.at(x,y,0):
        slab(k,-1.1,3-reach,1.1,.01,0,.2,'kb_flags')
        k.box(-1.3,2.7,3-reach,1.3,2.92,0,'brick_dark')
        k.solid(-1.3,3-reach,1.3,0,2.7,2.92,True)
        for s in BOTH:
            a = 1.2*s
            k.box(a-.1,0,3-reach,a+.1,2.7,0,'brick_dark')
            k.solid(a-.1,3-reach,a+.1,0,0,2.7,True)
        k.around(rect(0,0,2.2,2.7),.21,0,.13,'brick_blue')
        with k.at(4,0,-reach):
            k.neck(other)
            # Beyond the transfer plane. Keep the unused back of the bend closed.
            k.solid(2.9,-3.15,5.1,-3,0,2.7,True)
            k.box(2.9,0,-3.15,5.1,2.7,-3,'brick_dark')


def weep(k,x,y,z,length,colour=RUST):
    # Hairline runoff on the bearing face, darkest at the fixing.
    for j in range(3):
        a = x+k.r.uniform(-.034,.034)
        b = a+k.r.uniform(.008,.025)
        end = y-length*k.r.uniform(.24,1)
        k.poly([(a,end,z),(b,y,z),(a-.008,y,z)],colour,ao=.54)


def perimeter(k,w,d,low,top,doors):
    for i in range(4):
        r = d if i%2==0 else w
        l = w if i%2==0 else d
        with k.at(*polar(i*90,-r),turn=i*90):
            gaps = doors.get(i,[])
            cuts = [rect(x,y,2.2,2.7) for x,y,_ in gaps]
            with k.papered('kb_brick',2.4,shiny=False):
                k.wall(-l,low,l,top,0,None,cuts,deep=.28,reveal='brick_dark')
            start = -l
            for x,y,other in sorted(gaps):
                k.solid(start,-.3,x-1.1,0,low,top,True)
                if y>low:
                    k.solid(x-1.1,-.3,x+1.1,0,low,y,True)
                k.solid(x-1.1,-.3,x+1.1,0,y+2.7,top,True)
                start = x+1.1
                if other:
                    mouth(k,x,y,other)
            k.solid(start,-.3,l,0,low,top,True)
            for x in np.arange(-l+1,l,2.68):
                if any(abs(x-a)<1.5 for a,_,_ in gaps):
                    continue
                k.box(x-.095,low,0,x+.095,top,.114,'brick_dark')
                k.box(x-.162,low,0,x+.162,low+.82,.19,'brick_blue')
                for y in np.arange(low+.76,top,4.5):
                    k.box(x-.157,y,0,x+.157,y+.132,.174,'granite')


def truss(k,p,q,depth=.63):
    pts = np.linspace(p,q,max(3,round(math.dist(p,q)/.78)+1))
    k.bars([p],[q],.15,IRON,.13)
    low = pts-(0,depth,0)
    k.bars([low[0]],[low[-1]],.102,RIM)
    pts[::2] = low[::2]
    k.bars(pts[:-1],pts[1:],.074,IRON)


def wheel(k,r):
    k.tube([(r*math.sin(t),r*math.cos(t),0) for t in np.arange(32)*math.pi/16],.042,WINE,8,closed=True)
    for t in range(0,360,60):
        with k.at(roll=t):
            k.box(-.025,0,-.024,.025,r,.024,RUST)
    k.tube([(0,0,-.36),(0,0,.058)],.083,BRASS,12)
    k.tube([(0,r,0),(0,r,.17)],.038,OAK,8)


def stock(k):
    # Short wheelbase shed stock. Shut the leaves and take the saloon lamps out.
    train.car(k)
    for a in (0,180):
        with k.at(turn=a):
            for x in (-4.1,4.1):
                with k.at(x,0,1.38):
                    for s in BOTH:
                        train.leaf(k,s)
            k.box(-7.55,.93,1.172,7.55,2.11,1.19,SOOT)
    for tag in k.tag:
        t = tag['tint']
        red,green,blue = t&255,(t>>8)&255,(t>>16)&255
        if red>green*1.5 and red>95:
            tag['tint'] = rgb(int(red*.63),int(green*.79+14),int(blue*.81+13))
        if tag['bits'] & 0xc000:
            tag.update(bits=0,tint=rgb(79,71,58))


def cover(k,start,end,phase):
    profile = [(-1.53,1.37),(-1.49,2.36),(-1.24,2.68),(-.72,2.836),(0,2.91),
               (.72,2.83),(1.24,2.68),(1.49,2.36),(1.54,1.12)]
    rows = []
    for x in np.linspace(start,end,38):
        fold = math.sin(x*8+phase)
        rows.append([(x,y+(.23*math.cos(x*.85+phase) if y<2 else .04*fold),
                      z*(1+.031*fold)) for z,y in profile])
    with k.papered('kb_canvas',2.2):
        k.sheet(rows,None,two=True,flip=True)
    for i in (0,37):
        k.tube(rows[i],.033,OAK)
    for i in (6,31):
        k.tube([(x,y+.034,z*1.02) for x,y,z in rows[i]],.031,RUST)


def models():
    result = {}
    def make(key):
        result[key] = RoomKit(None)
        return result[key]
    deep_things.lantern(make('kb_lamp'))
    stock(make('kb_coach'))
    for i,(a,b) in enumerate([(-7.65,1.7),(-5.4,7.47)]):
        cover(make('kb_sheet'+str(i)),a,b,i*3)
    k = make('kc_table')
    with k.at(y=.594,scale=.83):
        stock(k)
    k.box(-6.88,-.45,-1.28,6.88,-.075,1.28,IRON)
    for s in BOTH:
        z = .598*s
        k.box(-6.84,-.075,z-.055,6.84,.101,z+.055,STEEL)
        truss(k,(-6.72,4.9,s*1.35),(6.72,4.9,s*1.35),.75)
        for x in (-6.48,-4,0,4,6.48):
            k.box(x-.052,-.08,s*1.317-.052,x+.052,4.93,s*1.317+.052,RIM)
            k.line([(x,3.25,s*1.32),(x,4.32,s*.36)],.09,IRON)
    k.box(-6.82,4.87,-1.4,6.82,5,1.4,'wood')
    k.box(-6.74,4.986,-.08,6.74,5.012,.08,MILK)
    k = make('kc_crane')
    for x in (-.61,.61):
        k.box(x-.07,-.09,-11.85,x+.07,.57,11.85,RIM)
        for y in (-.14,.54):
            k.box(x-.14,y,-11.9,x+.14,y+.082,11.9,IRON)
        for z in range(-11,12):
            k.box(x-.092,-.09,z-.046,x+.092,.57,z+.046,INK)
            for y in (.01,.48):
                k.tube([(x-.12,y,z),(x+.12,y,z)],.035,STEEL)
    for z in (-11.47,11.47):
        k.box(-1.46,-.28,z-.28,1.46,.41,z+.28,IRON)
    k = make('kc_trolley')
    k.box(-.92,.63,-.61,.92,.79,.61,RUST)
    k.box(-.41,-.34,-.48,.41,.68,.48,IRON)
    for x in (-.63,.63):
        with k.at(x,.94,0,turn=90):
            wheel(k,.39)
    k = make('kc_chain')
    iron_chain(k,6.95)
    k.tube([(0,-6.86,-.1),(0,-6.86,.1)],.238,IRON,12)
    k.tube([(0,-6.94,0),(0,-7.21,0),(.16,-7.36,0),(.34,-7.27,0),(.36,-7.09,0)],.064,RIM,10)
    for z in (-.11,.11):
        k.tube([(0,-6.86,z),(0,-6.86,z*1.39)],.118,RIM,10)
    k = make('kc_float')
    for x in np.arange(-9,9,.45):
        k.box(x,-.13,-1,x+.43,0,1,'wood')
    for x in (-8,-4,0,4,8):
        k.tube([(x,-.29,-.96),(x,-.29,.96)],.21,PATINA,10)
        for z in (-.76,.76):
            k.tube([(x,-.29,z-.035),(x,-.29,z+.035)],.226,BRASS,10)
    k = make('kc_fan')
    k.lathe([(.29,-.5),(.53,-.24),(.53,.26),(.23,.42)],24,IRON)
    for a in range(0,360,60):
        with k.at(turn=a):
            with k.at(tilt=-14):
                k.box(.38,-.057,-.36,2.92,.057,.36,RIM,bevel=.044)
                k.box(.51,-.087,-.035,2.86,-.049,.035,IRON)
                k.box(2.71,-.068,-.36,2.81,.066,.36,MILK)
    return result


def surround(k,base,r,top,w,z,depth):
    # Independent voussoirs keep the reveals rectangular in texture space.
    spring = top-r
    for x in (-r-w,r):
        k.box(x,base,z,x+w,spring,z+depth,None)
    for a,b in pairs(np.linspace(0,math.pi,27)):
        k.plate([(s*math.cos(t),spring+s*math.sin(t))
                 for s,t in ((r,a),(r+w,a),(r+w,b),(r,b))],[],z,z+depth,None,back=True,edge=True)


def shed_roof(k):
    ts = np.linspace(-math.pi/2,math.pi/2,29)
    def p(x,t,d=0):
        return (x,12.95+(4-d)*math.cos(t),(15-d)*math.sin(t))
    with k.papered('kb_brick',2.4,rgb(172,161,155)):
        for a,b in pairs(ts):
            k.poly([p(-32,a),p(32,a),p(32,b),p(-32,b)],None)
            k.solid(-32,p(0,a)[2],32,p(0,b)[2],min(p(0,a)[1],p(0,b)[1]),17,True)
    with k.at(31.98,0,0,turn=-90):
        with k.papered('kb_brick',2.4,rgb(189,169,151)):
            for d in (0,.29,.58):
                surround(k,0,3.405+d,8.82+d,.29,.22,.77-d*.79)
        lamp(k,0,6.26,.32,power=12)
    for x in range(-32,33,8):
        for d,w in [(.11,.16),(.67,.11)]:
            k.line([p(x,a,d) for a in ts],w,IRON)
        web = [p(x,t,.12 if i%2 else .66) for i,t in enumerate(np.linspace(-1.57,1.57,57))]
        k.bars(web[:-1],web[1:],.081,RIM)
        for a,b in pairs(ts):
            k.solid(x-.094,p(x,a,.67)[2],x+.094,p(x,b,.67)[2],
                    min(p(x,a,.67)[1],p(x,b,.67)[1])-.06,17)
        if x%16==0:
            k.tube([(x,16.5,0),(x,15.24,0)],.037,RIM)
            k.lathe([(.44,15.06),(.48,15.14),(.18,15.43)],12,IRON,(x,0,0))
            k.lathe([(.34,15.02),(.34,15.07)],12,('gloss',rgb(197,227,243),ALWAYS),(x,0,0),ao=.37)
            k.lamp(x,14.94,0,(27,40,54),.43,(0,-1,0),.42,.88)


def pits(k):
    # Square apron with a circular opening. The iron curb covers the joint.
    r = 6.78
    def point(a,r):
        return polar(a,r,0)
    def outer(a):
        return point(a,7.15/max(abs(math.sin(a*D)),abs(math.cos(a*D))))
    with k.papered('kb_flags',3.36):
        for a,b in pairs(np.linspace(0,360,97)):
            k.poly([point(a,r),outer(a),outer(b),point(b,r)],None)
            k.tag[-1]['bits'] |= 0x3000
    k.lathe([(r+.02,0),(r,-.32)],96,IRON,cap=False)
    k.lathe([(1.1,-.31),(1.1,-.09)],32,IRON)
    k.work('kc_sump','LEVEL',(-r,-.32,-r,r,-.145,r),-.145,-.145,1)
    with k.papered('kb_flags',3.36):
        k.floor(-7.15,-7.15,7.15,7.15,-.31,None)
    for x in np.arange(-7.1,7.13,.1):
        z = math.sqrt(max(0,r*r-x*x))
        for a,b,y in [(-7.15,-z,0),(-z,z,-.31),(z,7.15,0)]:
            if b-a>.001:
                k.tread((x,y,a),(x,y,b),.05,.12,257)
    for side in (0,180):
        with k.at(turn=side):
            slab(k,-32,7.15,32,15,0,.25,'kb_flags')
            for x in (-32,7.15):
                slab(k,x,.79,-7.15 if x<0 else 32,7.15,0,.25,'kb_flags')
            slab(k,7.15,-.79,12,.79,0,.25,'kb_flags')
            slab(k,24,-.79,32,.79,0,.25,'kb_flags')
            slab(k,12,-.79,24,.79,-1.54,.25,'kb_flags')
            for s in BOTH:
                z = .87*s
                k.box(12,-1.55,z-.08,24,0,z+.08,'brick_blue')
                k.solid(12,z-.08,24,z+.08,-1.55,0)
                k.box(12,-.07,s*.735-.11,24,.017,s*.735+.11,RIM)
                for x in (13,18,23):
                    k.box(x-.46,-.5,s*.77-.035,x+.46,-.38,s*.77+.035,LIGHT,ao=.32)
                    k.lamp(x,-.47,s*.61,(1.87,1.07,.44),.14)
            for x in (12,24):
                k.box(x-.045,-1.54,-.8,x+.045,0,.8,'brick_dark')
                k.solid(x-.045,-.8,x+.045,.8,-1.54,0)
            ladder(k,12.05,-1.54,0,0,90)
            edge(k,(12.35,0,.79),(23.85,0,.79),(0,-1))
            edge(k,(23.85,0,-.79),(12.35,0,-.79),(0,1))
            for x in (8.2,26):
                k.box(x-.41,.01,-.09,x+.41,.075,.09,MILK)
    for z in (-9.16,-5.5,-2.72,0,4.12,8.67):
        gap = math.sqrt(max(0,7.07**2-z*z))
        for a,b in [(-31.92,-gap),(gap,31.92)]:
            with k.at((a+b)/2,.696,z):
                first = len(k.parts)
                train.rails(k,(b-a)/2,False)
                if z==0:
                    # Keep only the two rail sections over the pits.
                    for parts in (k.parts,k.tag):
                        del parts[first:-7]
    k.lathe([(6.71,-.14),(6.84,.048),(7.03,.048),(7.07,-.1)],96,RIM,cap=False)
    for r in (6.84,7):
        k.tube([polar(a,r,.056) for a in range(0,360,4)],.027,STEEL,6,closed=True)
    for a in range(0,360,6):
        with k.at(turn=a):
            k.box(-.038,.045,6.895,.038,.077,6.965,BRASS)


def workshop(k):
    with k.at(-29.8,0,-5.2,turn=90):
        k.box(-2.12,0,-1.56,2.12,1.01,-.16,'brick_blue')
        k.box(-2.2,.94,-1.63,2.2,1.08,-.11,RIM)
        k.solid(-2.2,-1.64,2.2,-.11,0,1.08)
        k.tread((-2.2,1.08,-.87),(2.2,1.08,-.87),.76)
        k.box(-1.02,0,-.14,-.38,.49,.24,'brick_blue')
        k.tread((-1.02,.49,.05),(-.38,.49,.05),.19)
        k.box(1.74,0,-.14,2.14,.49,.24,'brick_blue')
        k.tread((1.74,.49,.05),(2.14,.49,.05),.19)
        k.lathe([(1.06,2.01),(1.06,2.13),(.31,2.77),(.31,13.88)],12,INK,(.55,0,-.94))
        k.drum(.55,-.94,1.04,2.01,13.88)
        for i in range(74):
            a,b = k.r.uniform(-.36,1.43),k.r.uniform(-1.38,-.35)
            with k.at(a,1.08,b,turn=i*41):
                k.box(-.12,0,-.086,.091,k.r.uniform(.064,.18),.082,SOOT,bevel=.03)
        k.lathe([(.36,0),(.26,.55),(.36,.71)],8,OAK,(-1.64,0,1))
        k.box(-2,.71,.8,-1.23,.86,1.2,IRON)
        k.box(-1.79,.85,.87,-1.46,1.12,1.13,IRON)
        k.box(-2.12,1.09,.81,-1.16,1.25,1.19,RIM,bevel=.025)
        k.solid(-2.14,.68,-1.15,1.32,0,1.25)
        k.tube([(-1.65,1.12,-.49),(-.78,1.12,-.79)],.043,OAK)
        k.box(-1.74,1.08,-.71,-1.59,1.24,-.31,IRON)
        lamp(k,-1.46,2.74,-2.11,power=8)
    with k.at(28.75,0,6.7,turn=-90):
        k.box(-2.28,0,-1.09,2.28,.48,1.09,'granite')
        k.solid(-2.28,-1.09,2.28,1.09,0,2.31)
        for i in range(19):
            x = i*.159-1.43
            k.tube([(x-.075,1.36,0),(x+.075,1.36,0)],.92 if i%2 else .86,PATINA if i%2 else INK,18)
        for s in BOTH:
            k.tube([(1.48*s,1.36,0),(2.08*s,1.36,0)],.51,BRASS,18)
            k.box(s*1.77-.18,.48,-.39,s*1.77+.18,1.34,.39,IRON)
        board(k,'kb_amp',0,1.4,.97,.86,.32)
        lamp(k,1.52,3.4,-3.19,power=8)


def build_shed():
    from stage_12 import shed
    k = room(64,48,17)
    with k.at(z=-24.35):
        perimeter(k,32,15,-.16,17,{0:[(13.25,5,'kc_pits#2')],
            2:[(-11,0,'kc_storm'),(-20.55,5,'kc_pits'),(23,5,'kc_halt'),(21,9.5,'kc_pits#3')]})
        pits(k)
        shed_roof(k)
        workshop(k)
        for i,(x,z,turn) in enumerate([(-18,-9.16,0),(14,8.67,180),(19,-5.5,0)]):
            k.put('kb_coach',x,.696,z,turn=turn)
            k.put('kb_sheet'+str(1 if i<2 else 0),x,.696,z,turn=turn)
            ladder(k,x+7.68,0,z,3.44,90)
            k.solid(x-7.68,z-1.41,x+7.68,z+1.41,0,3.44,True)
            k.tread((x-7.66,3.44,z),(x+7.66,3.44,z),1.32)
            edge(k,(x-7.45,3.44,z+1.36),(x+7.45,3.44,z+1.36),(0,1))
        for z in (-9.08,-5.5,0,4.1,8.68):
            # Blind archways behind the old stop blocks.
            with k.at(31.97,0,z,turn=-90):
                k.around(arch(0,.02,3.22,4.56),.18,0,.19,'brick_blue')
                k.box(-1.24,.42,.12,1.24,.68,.38,OAK)
                for x in (-.72,.72):
                    k.line([(x,0,1.12),(x,.59,.31),(x,.04,.29)],.14,IRON)
                    k.tube([(x,.57,.35),(x,.57,.54)],.2,RIM,10)
                k.solid(-1.24,.12,1.24,1.12,0,.69)
        shed(k)
        for side in (0,180):
            with k.at(turn=side):
                for a in (-28,-12,4,20):
                    lamp(k,a,6.95,14.92,180,7)
                for x in range(-28,29,8):
                    k.box(x-.2,0,10.87,x+.2,12.93,11.29,IRON)
                    k.solid(x-.24,10.84,x+.24,11.32,0,13)
                    for y in (0,5,9.5):
                        k.box(x-.29,y,10.82,x+.29,y+.66,11.34,RIM)
                        k.boxes([(x+a,y+b,10.78,x+a+.043,y+b+.044,10.83)
                                 for a in (-.22,.17) for b in (.08,.52)],STEEL)
                        for a in (-.2,.2):
                            with k.at(x+a,y+.52,10.819,turn=180):
                                weep(k,0,0,0,.39)
                        if y!=9.5:
                            for s in BOTH:
                                def bracket(t):
                                    return x+s*(.14+2.6*(1-math.cos(t))),y+2.28+2.26*math.sin(t),11.04
                                k.line([bracket(t) for t in np.linspace(0,1.57,12)],.18,RIM)
                                top = (x+s*.17,y+4.54,11.04)
                                for t in np.linspace(.25,1.33,7):
                                    k.line([bracket(t),top],.067,IRON)
                                k.line([(x+s*.13,y+4.54,11.04),(x+s*2.76,y+4.54,11.04)],.11,RIM)
                    if x%16==4:
                        lamp(k,x,3.16,10.8,180,10)
                    with k.at(x,0,14.96,turn=180):
                        for base in (0,5,9.5):
                            if (side==180 and x==20 and base==0) or (side==0 and x==20 and base==9.5):
                                continue
                            with k.papered('kb_brick',2.4,rgb(228,217,197)):
                                k.around(arch(0,base+.02,6.85,4.17,1.92),.31,0,.31,None)
                                for s in BOTH:
                                    k.box(s*3.77-.2,base,.01,s*3.77+.2,base+4.42,.39,None)
                                    k.box(s*3.62-.29,base+2.11,.01,s*3.62+.29,base+2.36,.46,'granite')
                k.box(-31.8,11.46,11.27,31.8,11.71,11.69,IRON)
                k.box(-31.8,11.69,11.39,31.8,11.82,11.57,STEEL)
                k.solid(-31.8,11.27,31.8,11.69,11.46,11.82)
    return k


def round_arch(k,r,y,thick):
    angles = np.linspace(0,math.pi,23)
    def pt(t,d):
        return ((r+d)*math.cos(t),y+(r+d)*math.sin(t))
    for j,(a,b) in enumerate(pairs(angles)):
        points = [pt(a,0),pt(a,.67),pt(b,.67),pt(b,0)]
        with k.papered('kb_brick',2.4,rgb(192,178,168) if j%2 else rgb(233,229,218)):
            k.plate(points,[],-thick,thick,None,back=True,edge=True)
        k.solid(points[3][0],-thick,points[0][0],thick,min(points[0][1],points[3][1]),
                max(points[1][1],points[2][1]))
    for z in (-thick,thick):
        k.line([(*pt(t,.64),z) for t in angles],.107,'granite')


def crown(k,r,y):
    # A round aperture with a deep reveal and a stepped iron curb.
    k.lathe([(r+.26,y-.6),(r,y-.55),(r,y-.03),(r+.26,y)],48,RIM,cap=False)
    for side in (0,90):
        with k.at(turn=side):
            for a in np.arange(-r+.25,r,.48):
                b = math.sqrt(r*r-a*a)
                k.box(a-.045,y-.21,-b,a+.045,y-.11,b,IRON)
    with k.at(y=y-.04,tilt=90):
        for j in range(-4,5):
            a = j*r/4.5
            b = math.sqrt(r*r-a*a)
            k.window(-b,a-r/9,b,a+r/9,0,clear=.84)
    with k.of(shade=False,skylight=True):
        k.poly([polar(t,r+.02,y+.001) for t in reversed(range(0,360,6))],SKY)
    k.drum(0,0,r,y-.16,y+.02)
    k.marks['sky'] = (k.world(0,y,0),r)
    # Scattered blue beneath the crown, including on moonlit nights.
    k.lamp(0,y-.84,0,(12,21,33),.55,(0,-1,0),.74,.94)


def vaults(k):
    # The two intersecting barrel surfaces share all four arrises.
    for x in range(-24,25,12):
        with k.at(x):
            for a in (0,90,180,270):
                with k.at(turn=a):
                    length,span = (5.5,6) if a%180==0 else (6,5.5)
                    # Each groin is the higher of the intersecting barrels.
                    def point(u,t):
                        return span*u,16.3+5.66*math.sqrt(max(0,1-u*u)),length*t
                    cut = .43 if x==0 else 0
                    def inner(u):
                        f = 2.31/math.hypot(length,span*u)
                        return f*span*u,21.64,f*length
                    vals = np.sin(np.linspace(-math.pi/2,math.pi/2,29))
                    if cut:
                        vals = np.unique(np.r_[vals,-cut,cut])
                    with k.papered('kb_brick',2.4,rgb(211,202,189)):
                        for a,b in pairs(vals):
                            p = point(a,max(abs(a),cut))
                            q = point(b,max(abs(b),cut))
                            if cut and max(abs(a),abs(b))<=cut:
                                k.poly([inner(a/cut),inner(b/cut),q,p],'granite')
                            corners = [p,q]
                            if b<1: corners.append(point(b,1))
                            if a>-1: corners.append(point(a,1))
                            k.poly(corners,None)
                    arc = [point(t,t) for t in np.sin(np.linspace(math.asin(cut),math.pi/2,19))]
                    k.line(arc,.42,'brick_dark',.46)
                    k.line([(u,y-.23,z) for u,y,z in arc],.16,'granite',.15)
            for s in BOTH:
                with k.at(z=8.5*s):
                    with k.papered('kb_brick',2.4,rgb(177,161,152)):
                        for a,b in pairs(np.linspace(0,math.pi,17)):
                            k.poly([(u,16.3+3*math.sin(t),3*math.cos(t))
                                    for u,t in [(-6,b),(6,b),(6,a),(-6,a)]],None)
                            k.solid(-6,3*math.cos(b),6,3*math.cos(a),16.3+3*min(math.sin(a),math.sin(b)),22,True)
            for z in (-5.5,5.5):
                with k.papered('kb_brick',2.4,rgb(164,156,148)):
                    k.box(-6,16.31,z-.06,6,22,z+.06,None)
                for y in (-3.46,15.3):
                    with k.at(z=z):
                        round_arch(k,4.8,y,.74)
            for a,b in pairs(np.linspace(-5.5,5.5,13)):
                h = 16.3+5.66*math.sqrt(max(0,1-(max(abs(a),abs(b))/5.5)**2))
                width = 6*min(abs(a),abs(b))/5.5
                for s in BOTH:
                    k.solid(min(s*width,s*6),a,max(s*width,s*6),b,h,22,True)
            for a,b in pairs(np.linspace(-6,6,13)):
                h = 16.3+5.66*math.sqrt(max(0,1-(max(abs(a),abs(b))/6)**2))
                width = 5.5*min(abs(a),abs(b))/6
                for s in BOTH:
                    k.solid(a,min(s*width,s*5.5),b,max(s*width,s*5.5),h,22,True)
    crown(k,2.31,21.99)
    for x in (-18,0,18):
        k.lamp(x,14.8,0,(61,78,94),1.21)
    for x in (-18,-6,6,18):
        for s in BOTH:
            with k.at(x,0,5.5*s,turn=180 if s>0 else 0):
                with k.papered('kb_brick',2.4,shiny=False):
                    k.box(-1.2,-8,-1.2,1.2,16.52,1.2,None)
                    for a in (-.79,.79):
                        k.box(a-.19,-8,1.19,a+.19,15.34,1.31,None)
                k.solid(-1.2,-1.2,1.2,1.31,-8,16.52,True)
                for y in (-7.9,-3.81,3.42,14.86,15.16):
                    k.box(-1.34,y,-1.34,1.34,y+.29,1.34,'granite')
                    k.box(-1.39,y+.22,-1.39,1.39,y+.31,1.39,'brick_blue')
                lamp(k,0,6.43,1.24,power=9)
                if x*s>0:
                    lamp(k,0,-.68,1.28,power=4)
        with k.at(x,0,0,turn=90):
            for y in (-3.46,15.3):
                round_arch(k,4.3,y,.82)
            for z in (-8.5,8.5):
                # partition ribs of the outer aisles, parallel with the cross arch
                with k.at(-z):
                    round_arch(k,2.26,15.3,.55)


def spillways(k):
    for i,(x,s) in enumerate([(-10.95,-1),(-10.9,1),(-7.24,1),(-7.3,-1)]):
        with k.at(x,11.76,11.5*s,turn=0 if s<0 else 180):
            with k.at(tilt=90):
                k.lathe([(1.27,-.08),(1.27,.21),(1.37,.24),(1.37,.4),(1.02,.4),(1.02,-.06)],32,IRON,cap=False)
                k.lathe([(1.04,.012),(1.04,.025)],28,SOOT,ao=.16)
                for t in range(0,360,20):
                    k.lathe([(.062,.4),(.062,.469)],6,RUST,polar(t,1.21))
            # The sheet runs to the invert. The moving water plane hides
            # the drowned section and the impact mark stirs its foam.
            rows = np.linspace(0,1,29)
            cols = np.linspace(-1,1,17)
            sheet = [[(u*(.89+.74*v),-.32-19.44*v+.18*u*u,
                       .42+2.26*math.sqrt(v)+.116*math.sin(14*u+19*v)) for u in cols] for v in rows]
            uv = [[(.5+.5*u,v) for u in cols] for v in rows]
            with k.of(shade=False):
                k.sheet(sheet,('gloss',rgb(97,113,125),0x1000),two=True,uv=uv)
            k.mark('fall_'+str(i),0,-.32,2.13)
            # Width and lowest point encoded as the far corner in the same frame.
            k.mark('outlet_'+str(i),2,-19.76,2.13)
            k.solid(-1.3,0,1.3,.42,-1.3,1.3)
            k.lamp(0,-1.32,1.31,(3,5,7),.57)
            for a in (-1.51,1.51):
                drain(k,a,-19.76,.3,3.51)
                for j in range(9):
                    weep(k,a*.8-j*.045*np.sign(a),-.71,.007,8.76,('gloss',rgb(64,65,51)))


def keeper(k):
    with k.at(-26,4,10.98,turn=180):
        k.box(-.87,.82,-.42,.87,.93,.41,OAK)
        for x in (-.79,.79):
            for z in (-.29,.29):
                k.box(x-.05,0,z-.05,x+.05,.82,z+.05,IRON)
        k.solid(-.87,-.42,.87,.41,0,.93)
        k.box(-.36,.93,-.16,.39,1.41,.15,WINE,bevel=.04)
        k.box(-.33,1,.15,.01,1.36,.167,INK)
        k.box(.039,1.18,.15,.34,1.36,.17,LIGHT,ao=.13)
        for i in range(8):
            x = -.31+i*.041
            k.box(x,1,.168,x+.014,1.36,.184,OAK)
        for x in (.105,.26):
            k.tube([(x,1.074,.15),(x,1.074,.22)],.051,BRASS,10)
        k.tube([(-.24,1.41,0),(-.51,2.15,0)],.009,STEEL)
        for x,a in ((.53,12),(.81,-24)):
            with k.at(x,0,.82,turn=a):
                k.box(-.102,0,-.12,.102,.13,.261,INK,bevel=.038)
                k.lathe([(.113,.07),(.093,.2),(.123,.454),(.099,.454),(.084,.284)],10,OAK)
        k.use('kc_radio',0,1.19,.3,1.46)
        lamp(k,-.94,2.27,-.47,power=5)


def build_storm():
    from stage_3 import reservoir
    return reservoir()


def landing(k,a,y,which):
    with k.at(turn=a):
        slab(k,-1.78,7.26,1.78,10.76,y)
        truss(k,(-1.73,y-.15,7.3),(1.73,y-.15,7.3))
        for x in (-1.62,1.62):
            k.line([(x,y-2.35,12.92),(x,y-.21,7.42),(x,y-.21,12.92)],.124,IRON)
        edge(k,(-1.75,y,7.26),(1.75,y,7.26),(0,-1))
        if which==0:
            # The jackdaw has taken a strip of signal wire too.
            with k.at(-1.12,y,8.44):
                k.lathe([(.14,0),(.36,.146),(.4,.19),(.22,.17),(.16,.07)],14,OAK)
                for i in range(51):
                    with k.at(turn=i*47):
                        h = k.r.uniform(.06,.21)
                        k.line([(-.32,h,.19),(.05,h+.024,.34),(.26,h+.02,.27)],.017,OAK if i%3 else RUST)
                for x,z in ((.106,.04),(-.08,.075),(-.019,-.08)):
                    k.lathe([(.025,.093),(.066,.141),(.058,.19),(.022,.238)],8,('gloss',rgb(166,203,196)),(x,0,z))
                k.tube([(-.45,.002,.54),(-.39,.23,.15),(.22,.14,-.27),(.39,.28,-.01)],.014,BRASS)
            k.use('kc_nest',-1.12,y+.25,8.44,1.2)
        elif which==1:
            slab(k,-1.74,6.23,1.74,7.27,y,.15,'kb_flags')
            for x in (-1.63,1.63):
                k.tube([(x,y-.05,6.41),(x,31.24,6.41)],.023,RIM)
                k.box(x-.104,y,6.31,x+.104,y+.31,6.51,IRON)
            for s in BOTH:
                guard(k,(s*1.67,y,6.32),(s*.69,y,6.32))
            for i,(x,z) in enumerate([(-.92,6.72),(-.38,7.08),(1.15,6.91)]):
                with k.at(x,y,z,turn=156+i*27):
                    k.lathe([(.185,0),(.187,.38),(.201,.397),(.176,.397),(.17,.29)],18,RIM)
                    k.lathe([(.17,.28),(.17,.34)],18,PATINA)
                    k.tube([(.19*math.cos(t),.32+.23*math.sin(t),0) for t in np.linspace(0,math.pi,13)],.009,STEEL)
                    board(k,'kb_paint',0,.19,.187,.27,.12)
            k.use('kc_paint',-.43,y+.4,7.16,1.3)
        else:
            with k.at(0,y+1.53,12.91,turn=180):
                k.picture('kb_names',-1,-.46,1,.46,0)
                k.use('kc_names',0,0,.14,1.62)
        lamp(k,1.27,y+2.15,12.83,180,power=5.8)


def staircase(k):
    # Two turns. Where a flight has fallen, climb the vertical cut between
    # adjacent horizontal landings. All cuts have a clear approach from below.
    for j in range(8):
        a = j*90
        y = -6+j*4
        broken = j in (1,4,6)
        for i in range(22):
            angle = a-10+i*90/22
            b = angle+90/22
            if broken:
                h = y if i<11 else y+4
                rise = 0.
            else:
                h = y+np.clip((i-5)*.25,0,4)
                rise = .25 if 5<=i<21 else 0.
            with k.at(turn=(angle+b)/2):
                grate(k,-.408,10.42,.408,12.79,h)
                for z in (10.45,12.74):
                    k.box(-.431,h-.19,z-.038,.431,h,z+.038,IRON)
            k.tread(polar(angle-.08,11.61,h),polar(b+.08,11.61,h+rise),1.193,.265,257)
            k.line([polar(angle,10.45,h+.027),polar(angle,12.76,h+.027)],.039,RIM)
            if i%4==0:
                k.line([polar(angle,12.95,h-1.2),polar(angle,10.57,h-.18),polar(angle,12.96,h-.18)],.096,RUST)
        if broken:
            with k.at(turn=a+35):
                ladder(k,0,y,11.61,y+4,-90)
                k.box(-.01,y,10.43,.08,y+4,12.74,IRON)
                k.solid(0,10.43,.08,12.74,y,y+4)
                with k.at(0,y+4,10.48):
                    iron_chain(k,2.52)
                    k.grip('ROPE',(0,-2.52,0),(0,0,0),flags=16)
        for i in range(4):
            start = a+11+i*16
            end = start+16
            h = y+(4 if i>=2 else 0) if broken else y+i
            if broken and i==1:
                end = a+34
            if broken and i==2:
                start = a+36
            guard(k,polar(start,10.47,h+.08),polar(end,10.47,h+(.08 if broken else 1.08)))
            k.line([polar(start,10.49,h-.15),polar(end,10.49,h+(-.15 if broken else .85))],.11,IRON,.26)
        if j in (2,3,5):
            landing(k,a,y,[2,3,5].index(j))
        if j!=0:
            edge(k,polar(a-9,10.43,y),polar(a+9,10.43,y),
                 (-math.sin(a*D),-math.cos(a*D)))
    hall.segment(k,710,730,10.42,12.79,26,.31,RIM)
    k.tread((-2,26,11.57),(2,26,11.57),1.16,.3,257)


def build_shaft():
    k = room(44,36,32)
    with k.at(z=-13.5):
        with k.papered('kb_flags',3.36,shiny=False):
            k.floor(-13,-13,13,13,-6,None)
        for i in range(-65,65):
            x = i*.2+.1
            d = math.sqrt(13.09**2-x*x)
            k.tread((x,-6,-d),(x,-6,d),.1,.32,257)
        for s in BOTH:
            k.box(.55*s-.08,-6,-12.87,.55*s+.08,-5.93,12.87,RIM)
        k.boxes([(-.51,-6,z,.51,-5.97,z+.038) for z in np.arange(-12.88,12.9,.14)],IRON)
        w = 13*math.tan(7.5*D)
        for i in range(24):
            with k.at(*polar(i*15,13),turn=i*15+180):
                with k.papered('kb_brick',2.4,rgb(242 if i%3 else 220,237,231),shiny=False):
                    holes = [rect(0,-6,2.2,2.7)] if i in (6,12,18) else []
                    k.wall(-w,-6,w,32,0,None,holes,reveal='brick_blue')
                if i in (6,12,18):
                    mouth(k,0,-6,{6:'kc_wait',12:'kc_bath',18:'kc_hypo'}[i],5.65)
                    for s in BOTH:
                        k.solid(1.4*s-.31,-.32,1.4*s+.31,.01,-6,-3.3,True)
                    with k.papered('kb_brick',2.4):
                        for d in (0,.32,.64):
                            surround(k,-6,1.29+d,-2.44+d,.3,0,.43-.42*d)
                    lamp(k,-1.57,-3.32,.42,power=9)
                    k.lamp(0,-4.09,-1.12,(18,11,4),.33)
                k.solid(-w,-.32,w,0,-3.3 if i in (6,12,18) else -6,32,True)
                if i%3==1:
                    # Glazed drain covers. The former continuous hand pipe
                    # would bypass all five flights with one cast.
                    k.tube([(.66,-6,.29),(.66,31.41,.29)],.156,RUST,12)
                    for h in np.arange(-5.55,31.4,2.72):
                        k.lathe([(.156,h),(.21,h+.03),(.21,h+.12),(.156,h+.15)],10,RIM,(.66,0,.29))
                    for x in (-.44,-.28,-.12):
                        k.tube([(x,-6,.136),(x,31.52,.136)],.041,INK,6)
                    k.boxes([(-.56,y,0,.046,y+.041,.234) for y in range(-5,32)],RIM)
                if i in (2,9,13,18,22):
                    lamp(k,0,-3.71,0,power=9.1)
                for y in (-1.62,6.35,14.35,22.35,30.35):
                    with k.papered('kb_cast',1.18,shiny=False):
                        k.box(-w,y-.32,0,w,y+.32,.153,None)
                    for dh in (-.34,.31):
                        k.box(-w,y+dh,.15,w,y+dh+.057,.23,RIM)
                    k.box(-.12,y-.31,.15,.12,y+.31,.22,IRON)
                    k.boxes([(x,y+t,.22,x+.038,y+t+.038,.251)
                             for x in (-.074,.036) for t in (-.22,.18)],STEEL)
                    for x in (-.048,.059):
                        weep(k,x,y+.181,.221,.43)
        from stage_45 import shaft_stage
        shaft_stage(k)
        for y in (29.39,31.41):
            k.tube([polar(a,3.19,y) for a in range(0,360,5)],.145,IRON,10,closed=True)
        for a in range(0,360,15):
            with k.at(turn=a):
                with k.papered('kb_cast',1.72):
                    k.box(-.445,29.4 if 15<a<345 else 31.3,3.195,.445,31.71,3.34,None)
                if 15<a<345:
                    k.solid(-.445,3.195,.445,3.34,29.4,31.74,True)
                k.poly([polar(t,r,31.5) for t,r in [(-7.5,3.16),(7.5,3.16),(7.5,13.28),(-7.5,13.28)]],
                       'brick_blue')
                k.solid(-1.72,3.23,1.72,13.19,31.52,32,True)
        # An angle ring laps both the faceted ceiling and the circular
        # throat. The central daylight opening keeps its glass.
        k.lathe([(3.11,31.37),(3.11,31.63),(3.41,31.63),
                 (3.41,31.43),(3.11,31.37)],64,IRON,cap=False)
        crown(k,3.16,31.98)
        with k.of(shade=False,skylight=True):
            k.poly([polar(t,3.63,32.005) for t in reversed(range(0,360,5))],SKY)
        # A shallow sunshade over the bearing. The annular skylight
        # remains visible from the foot of the shaft.
        k.lathe([(1.68,31.54),(1.74,31.75)],32,IRON)
        for a in range(0,360,45):
            with k.at(turn=a):
                k.box(-.071,31.61,1.55,.071,31.69,3.18,RIM)
        for a in (35,145,210,307):
            k.lamp(*polar(a,6.36,21),(23,34,46),1.35)
        k.lamp(0,-1.25,0,(23,31,42),.9,(0,-1,0),.71,.88)
    return k


ROOMS = [('kc_shed',build_shed,(-78,-84,-60)),
         ('kc_storm',build_storm,(0,-84,-60)),
         ('kc_shaft',build_shaft,(74,-84,-60))]
BOTTOM = {'kc_shed':-1.54,'kc_storm':-8,'kc_shaft':-6}
WORDS = """kc_shed|North engine shed|북부 기관고
kc_storm|Storm reservoir|우수 저류조
kc_shaft|Park ventilator|공원 환기탑"""


def lighting(k,name,things,side):
    # Let the air light small castings. In particular, keep the minimum
    # two-by-two charts of the thousands of bolt heads off the lightmap.
    parts,where = [],{}
    for i,(tag,p,n,ao,uv,tri) in enumerate(k.pieces()):
        spans = np.sort(np.ptp(p,axis=0))
        if tag['dark'] or tag['bits'] & 0xc000 or spans[-1]<.29 or spans[-2]<.14:
            continue
        dark = spans[-1]*spans[-2] < (5 if side==256 else .54) or len(p)>64 and not tag.get("skylight")
        where[i] = len(parts)
        parts.append((dict(tag,dark=dark),p,n,ao,uv,tri))
    stuff = {}
    for key,mat in things.items():
        stuff[key] = [(tag,p,n,t) for tag,p,n,ao,uv,t in mat.pieces()
                      if key!="kb_lamp" and tag['shade'] and not tag['bits'] & 0xc000 and np.ptp(p,axis=0).max()>.42]
    s = k.site
    bounds = ((-s.w/2,BOTTOM[name],-s.d-.35),(s.w/2,s.h,-.35))
    def bake(lamps):
        light = room_bake.bake(parts,k.copies,stuff,lamps,bounds,room_paint.average,
                               side=side,texel=.32 if side==256 else .1,
                               rays=12 if side==256 else 40,rounds=1 if side==256 else 3,
                               high=True,say=lambda msg:print(msg,flush=True))
        light.where = where
        return light
    light = bake(k.lamps)
    light.cube[0] *= .13
    light.pics[0] += np.array([.133,.154,.192],np.float32)
    light.air[0][...,:3] += (.128,.154,.191)
    permanent = [q for q in k.lamps if not getattr(q,'group',0)]
    if len(permanent)<len(k.lamps):
        dark = bake(permanent)
        for section in ('pics','air','cube'):
            getattr(light,section)[1] = getattr(dark,section)[0]
    elif not k.windows_:
        for q in (light.pics[1],light.air[1],light.cube[1]):
            q.fill(0)
    else:
        # Light beyond the grille, still faintly blue by moonlight.
        for i,j in where.items():
            if k.tag[i].get('skylight'):
                uv = light.luv[j]
                assert np.min(uv)>=0
                x,y = np.floor(uv.min(0)*side).astype(int)
                u,v = np.ceil(uv.max(0)*side).astype(int)
                light.pics[0][y:v,x:u] = (.37,.44,.56)
                light.pics[1][y:v,x:u] = (8.,8.5,9.4)
    return light


def pack(name,k,out,things,full,side=SIDE):
    light = lighting(k,name,things,side)
    if side==1024:
        full[name] = np.stack([room_bake.bc6(q) for q in light.pics])
        light.pics = [q.reshape(512,2,512,2,3).mean((1,3)) for q in light.pics]
    elif side==256:
        light.pics = [q.repeat(2,0).repeat(2,1) for q in light.pics]
    else:
        raise ValueError(side)
    # Centre just the vertices in signed millimetres. Positions of marks,
    # machinery, light probes, solids and grips stay in the room frame.
    z = k.site.d/2+.35
    for p,*_ in k.parts:
        p[:,2] += z
        assert np.abs(p).max()<=32.7,(name,p.min(0),p.max(0))
    before = len(out['DRAW'])
    try:
        i = rooms.pack(name,dict(kind='works',hours=[(0,28)]*7),k,k.site,light,{},out)
    finally:
        for p,*_ in k.parts:
            p[:,2] -= z
    assert len(out['DRAW'])==before+1
    d = out['DRAW'].pop()
    index = len(out['MODL'])
    out['MODL'].append(np.array(((name+'_shell').encode(),d['first'],d['count'],0,0,d['base'],54,0,0),rooms.MODEL))
    out['COPY'].append(np.array(((0,0,-z),1,(0,0,0,1),0xffffffff,0,index,i),rooms.COPY))
    out['PLAN'][i]['copies'][1] += 1


def place(src,dst,builds):
    town = lotsof.Town(src/'city.trc')
    original = town.get(b'ROOM',rooms.ROW)
    if any(r['name'].decode() in builds for r in original):
        raise ValueError('Begin before the North shed')
    h = next(r for r in original if r['front']==FRONTS[0])
    lot = namedtuple('Lot','a d prism low')(h['o'][[0,2]].astype(float)/lotsof.S,h['along'],-1,-60000)
    below,rows = [],[]
    for name,_,(x,y,z) in ROOMS:
        k = builds[name]
        s = k.site
        f = rooms.Frame(lot,0,DEEP+kit.M*y)
        f.o = f(x,0,z)[[0,2]]
        rows.append((name.encode(),f(0,0,0),f.a,s.w,s.d,s.h,0,0,0,-1,s.door,6,0,0,-1))
        below.append((lot,s,f,k))
        print(name,'origin',f(0,0,0),'along',f.a,'holds',len(k.grips),'works',len(k.works),flush=True)
    town.put(b'ROOM',np.concatenate([original,np.array(rows,rooms.ROW)]))
    old = {tag:town.sec[tag] for tag in (b'HGHT',b'SURF')}
    print('carve',rooms.carve(town,below),flush=True)
    town.sec.update(old)
    town.write(dst/'city.trc')


def geometry(src,dst):
    import json
    src,dst = Path(src),Path(dst)
    if src.resolve()==dst.resolve():
        raise ValueError('Give the refit a new folder')
    dst.mkdir(parents=True,exist_ok=True)
    kit.CACHE = dst.parent/'cache'
    kit.CACHE.mkdir(exist_ok=True)
    builds = {name:build() for name,build,_ in ROOMS}
    things = models()
    for k in builds.values():
        for tag in k.tag:
            if tag['pic']==('tile','kb_brick'):
                tag['bits'] |= 0x2000
        assert all(len(n.encode())<=16 for n,_,_ in k.uses)
        assert all(kind==3 or n in things for n,kind,*_ in k.works)
    place(src,dst,builds)
    data = {n:dict(works=k.works,grips=k.grips,uses=k.uses) for n,k in builds.items()}
    (dst/'closed_b.json').write_text(json.dumps(data,default=lambda a:a.tolist(),indent=1)+'\n',
                                     encoding='utf-8',newline='\n')
    return builds,things


def refit(src,dst,side=SIDE):
    src,dst = Path(src),Path(dst)
    builds,things = geometry(src,dst)
    full = {}
    previous = src/'light1024.npz'
    if previous.exists():
        with np.load(previous) as old:
            full.update(old)
    append(src/'rooms.trr',dst/'rooms.trr',builds,things,WORDS,
           lambda n,k,out:pack(n,k,out,things,full,int(side)),deep_light=full)
    if int(side)==1024:
        np.savez(dst/'light1024.npz',**full)


if __name__=='__main__':
    refit(*sys.argv[1:])
