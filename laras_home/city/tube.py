"""The running line. x increases towards the docks, heights from the platform."""
import math
from functools import partial
from pathlib import Path
import sys

import numpy as np

import closed_b as b
import deep_train as train
import kit
import paint_tube
import places_under
import rooms
from deep_things import BRASS, SOOT, WINE, IRON, PATINA
from things_under import INK, MILK, STEEL, OAK
from room_kit import RoomKit, SHINY, LIT, ALWAYS
from kit import rgb

BED = -.82
RAILS = (-9,-19)
BOTH = (-1,1)
REFUGES = (-26,-16,-5.5,5.5,16,26)
LINING = ('','tr_brick','tr_brick','tr_iron','tr_iron','tr_cast')
WHITE = ('gloss',rgb(217,212,186))
WARM = ('gloss',rgb(255,197,110),LIT)
ICE = ('gloss',rgb(172,238,245),LIT)
RED = ('gloss',rgb(251,55,16),ALWAYS)
GREEN = ('gloss',rgb(41,232,128),ALWAYS)
WET = ('gloss',rgb(54,79,77),SHINY)
RUST = ('gloss',rgb(140,67,33),SHINY)
STOPS = (('kd_deep','kd_deep'),('kd_high','kd_back'),('kd_south',)*2,
         ('kd_sea',)*2,('kd_ocean',)*2,('kd_dock',)*2)


def grade(n,x):
    return -.1*(np.clip(x+24,0,20)+np.clip(x-4,0,20)) if n==2 else 0.


def sign(k,key,x,y,z,w=1.25,h=.30):
    k.box(x-w/2-.025,y-h/2-.025,z-.038,x+w/2+.025,y+h/2+.025,z,IRON)
    k.picture('tr_'+key,x-w/2,y-h/2,x+w/2,y+h/2,z+.004,flags=SHINY)


def block(k,x,a,z,u,h,v,m):
    k.box(x,a,z,u,h,v,m)
    k.solid(x,z,u,v,a,h,True)


def slab(k,x,z,u,v,y=BED,m='concrete'):
    k.box(x,y-.17,z,u,y,v,m)
    k.tread((x,y,(z+v)/2),(u,y,(z+v)/2),(v-z)/2,.17,257)


def caged(k,blue=False):
    k.lathe([(.12,-.2),(.15,-.17),(.15,-.14),(.09,-.135)],12,IRON)
    k.lathe([(.079,-.14),(.113,-.09),(.113,.122),(.082,.14)],12,ICE if blue else WARM,ao=.57)
    k.lathe([(.18,.13),(.18,.159),(.082,.224),(.044,.29)],12,BRASS)
    for i in range(6):
        with k.at(turn=i*60):
            k.tube([(0,-.168,.12),(0,.143,.12)],.009,IRON,5)
    k.tube([(0,.28,0),(0,.51,0)],.019,SOOT)


def way(k,a,c):
    # The same rail section and 590 mm sleeper pitch as the station.
    k.box(a,-1,-1.91,c,BED,1.91,'gravel')
    k.tag[-1]['bits'] |= 0x3000
    xs=np.arange(-31.71,32,.59)
    xs=xs[(xs>=a)&(xs<c)]
    k.boxes([(x-.104,BED,-1.34,x+.104,-.741,1.34) for x in xs],'wood')
    for s in BOTH:
        z=s*.72
        for r,y,h,m in ((.079,-.744,-.716,IRON),(.026,-.716,-.634,train.ROOF),(.046,-.634,-.594,STEEL)):
            k.box(a,y,z-r,c,h,z+r,m)
        k.boxes([(x-.09,-.748,z-.139,x+.09,-.696,z+.139) for x in xs],IRON)
        k.boxes([(x-.037,-.71,z+.106*j-.029,x+.037,-.662,z+.106*j+.029) for x in xs for j in BOTH],b.RIM)
    k.box(a,-.711,-1.36,c,-.634,-1.268,SOOT)
    k.tread((a,BED,0),(c,BED,0),1.92,.2,257)


def vault(k,n,a,c):
    with k.papered(LINING[n],2 if n<3 else 2.4,shiny=n in (3,4)):
        for j in range(18):
            p,q=math.pi*j/18,math.pi*(j+1)/18
            k.poly([(x,2.04+1.9*math.sin(t),1.9*math.cos(t)) for x,t in ((a,q),(c,q),(c,p),(a,p))],None)
            k.tag[-1]['bits'] |= 0x2000
    # Return and feeder cables on porcelain bobbins, clear of the doorways.
    for i,(y,r) in enumerate(((1.75,.039),(1.935,.026),(2.15,.029),(2.32,.036))):
        path=[(x,y-.067*math.sin(math.pi*(x+32)/2)**2,-1.766+.018*i) for x in np.linspace(a,c,1+int((c-a)*2))]
        k.tube(path,r,SOOT if i!=1 else RUST,5)
    if n in (2,4):
        for z,r in ((1.32,.136),(1.55,.064)):
            k.tube([(a,2.82,z),(c,2.82,z)],r,PATINA,10)


def ring(k,n):
    arc=[(0,2.04+1.83*math.sin(t),1.83*math.cos(t)) for t in np.linspace(0,math.pi,21)]
    iron=n in (3,4)
    k.line(arc,.116 if iron else .18,IRON if iron else 'brick_dark' if n<3 else 'concrete',.113,up=(1,0,0))
    if iron:
        k.line([(0,2.04+(y-2.04)*.954,z*.954) for x,y,z in arc],.174,b.RIM,.038,up=(1,0,0))
        k.boxes([(-.103,y-.031,z-.031,.103,y+.031,z+.031) for _,y,z in arc[::2]],STEEL)
    for s in BOTH:
        k.box(-.089,1.63,1.69*s-.035,.089,2.15,1.69*s+.035,IRON)
    for y in (1.74,1.94,2.13):
        k.tube([(0,y,-1.89),(0,y,-1.678)],.06,MILK,6)
    if n in (2,4):
        k.tube([(-.057,2.82,1.32),(.057,2.82,1.32)],.177,IRON,10)


def wall(k,n,a,c,z,side):
    if c<=a:
        return
    with k.papered(LINING[n],2 if n<3 else 2.4,shiny=n in (3,4)):
        with k.at((a+c)/2,0,z,turn=180 if side>0 else 0):
            k.rect((a-c)/2,-.94,(c-a)/2,2.05,0,None)
            k.tag[-1]['bits'] |= 0x2000
    v=z+side*.22
    k.solid(a,min(z,v),c,max(z,v),-1.03,3.8,True)
    k.box(a,-.82,z-.077,c,-.55,z+.077,IRON)
    for x in np.arange(a+.72,c-.18,1.2 if n in (3,4) else 2.4):
        k.box(x-.054,-.8,z-.077,x+.054,2.056,z+.077,IRON if n>2 else 'brick_dark')
        k.box(x-.118,-.65,z-.10,x+.118,-.33,z+.10,b.RIM)


def refuge(k,j,stored=False):
    # Looks towards the track. The white arris is visible edge-on down the line.
    slab(k,-.51,-.72,.51,.01)
    block(k,-.58,-.96,-.81,.58,1.72,-.70,'brick_dark')
    for s in BOTH:
        x=.565*s
        block(k,x-.064,BED,-.71,x+.064,1.58,0,'brick_stock')
        k.box(x-.078,BED,-.046,x+.078,1.59,.081,WHITE)
    block(k,-.65,1.54,-.72,.65,2.05,.018,'brick_dark')
    k.box(-.65,1.51,-.032,.65,1.64,.077,WHITE)
    sign(k,str(j),0,1.794,.076,.353,.278)
    if stored:
        k.boxes([(-.48,BED+i*.181,-.624,.48,BED+i*.181+.17,-.15+.03*(i%2)) for i in range(10)],OAK)
        k.solid(-.5,-.69,.5,0,BED,1.26)
    else:
        k.mark('safe_'+str(j),0,BED,-.395)
        if j in (2,10):
            with k.at(.27,1.03,-.36):
                caged(k)
            k.lamp(.24,1,-.14,(3.7,1.92,.64),.21)
        else:
            k.box(-.37,.56,-.699,.37,.613,-.64,b.RIM)


def bore(k,n,i):
    z=RAILS[i]
    side=1-2*i
    with k.at(z=z):
        cuts=(-32,-24,-4,4,24,32)
        for a,c in zip(cuts,cuts[1:]):
            way(k,a,c)
            vault(k,n,a,c)
        for x in np.arange(-31,32,2):
            # Leave the enamel header clear above the mouth of the gallery.
            if abs(x)>1:
                k.put('tr_rib'+str(n),x,0,0)
        for s in BOTH:
            openings=[(-3.85,3.85)] if s!=side or i==0 else []
            if s==side:
                for j,x in enumerate(REFUGES):
                    openings.append((x-.61,x+.61))
                    with k.at(x,0,s*1.9,turn=180 if s>0 else 0):
                        refuge(k,j+1+6*i)
            elif i==1:
                openings.append((10.39,11.61))
                with k.at(11,0,1.9,turn=180):
                    refuge(k,12,True)
            a=-32
            for l,r in sorted(openings+[(32,32)]):
                for u in [q for q in cuts if a<q<l]+[l]:
                    wall(k,n,a,u,1.9*s,s)
                    a=u
                a=r
        for j,x in enumerate((-28,-19,-9,0,10,20,29)):
            with k.at(x,2.48,.96 if j%2 else -.87):
                caged(k,n==5 or n==4 and j%2)
                k.tube([(0,.42,0),(0,1.17,0)],.018,IRON)
                k.lamp(0,-.21,0,(4.5,6.8,7.5) if n==5 or n==4 and j%2 else (10.8,6.32,2.87),.32)
        for s in BOTH:
            stop=n-1+int(s>0)
            k.mark(f'neck_{STOPS[stop][i]}#{i+1}',32*s,BED,0,90*s)
            k.put('tr_throat',38*s,0,0)
            k.put('tr_stop'+str(stop),44*s,0,0,turn=90 if s<0 else -90)
            with k.at(s*23,0,1.9*side,turn=180 if side>0 else 0):
                sign(k,'warning',0,.74,.10,1.65,.396)
        k.mark('track_'+str(i),0,0,0,90*side)


def station(k,j):
    # The platform recedes a further thirty-two metres to its little pool of light.
    with k.at(turn=90):
        way(k,0,32)
    k.box(-4,-1,-32,4,5,-31.9,SOOT)
    colour=(WINE,WINE,PATINA,PATINA,BRASS,IRON)[j]
    for s in BOTH:
        with k.at(x=2.65*s):
            k.box(-.96,-.91,-32,.96,0,0,'concrete')
            k.box(-.96,-.08,-32,.96,.015,0,WHITE)
            k.box(-.98,-.83,-32,-.94,0,0,colour)
            for z in (-3,-9,-15,-21,-27):
                k.box(-.15,0,z-.15,.15,3.5,z+.15,colour)
                k.box(-.29,2.72,z-.26,.29,3.8,z+.26,WARM,ao=.44)
    k.box(-3.61,3.85,-32,3.61,4.24,0,colour)
    k.box(-1.84,2.35,-16,1.84,3.25,-15.8,colour)
    k.picture('tr_stop'+str(j),-1.77,2.4,1.77,3.18,-15.79,flags=LIT)
    for z in (-3,-10,-17,-24,-30):
        k.box(-1.36,3.4,z-.12,1.36,3.6,z+.12,WARM,ao=.7)


def gallery(k,n):
    # Through from one bore to the other. The outer bay is a part of the line's history.
    for z,v in ((-17.1,-10.9),(-7.1,-1.1)):
        if n!=4 or z<-10:
            slab(k,-3.86,z,3.86,v)
        if n!=5 or z<-10:
            k.box(-3.86,3.66,z,3.86,3.87,v,'brick_dark' if n<3 else 'concrete')
        for s in BOTH:
            x=3.97*s
            with k.papered(LINING[n],2,shiny=n in (3,4)):
                block(k,x-.12,-1.3,z,x+.12,3.88,v,None)
            for a in (z+.17,(z+v)/2,v-.17):
                k.box(x-.22,BED,a-.12,x+.22,3.71,a+.12,IRON)
        for a in (z+.17,v-.17):
            k.box(-3.87,2.06,a-.14,3.87,2.35,a+.14,IRON)
            k.box(-3.87,2.018,a-.18,3.87,2.09,a+.18,b.RIM)
            k.boxes([(x-.044,2.115,a-.156,x+.044,2.197,a+.156) for x in np.arange(-3.62,3.8,.32)],STEEL)
            for s in BOTH:
                k.line([(s*3.72,.78,a),(s*2.53,2.16,a)],.181,IRON)
        for a in (z,v):
            k.box(-3.86,2.27,a-.06,3.86,3.79,a+.06,'brick_dark')
        for j in range(4):
            x=-3.3+j*.28
            k.tube([(x,2.73,z),(x,2.73,v)],.069 if j else .163,PATINA if j else RUST,9)
        if n!=5 or z<-10:
            with k.at(0,2.86,(v+z)/2):
                caged(k,z<-10)
                k.tube([(0,.44,0),(0,.81,0)],.018,IRON)
                k.lamp(.24,-.3,0,(8,12,15) if z<-10 else (17,10,4),.36)
    with k.at(0,0,-10.94,turn=180):
        sign(k,'road'+str(n),0,2.51,.14,2.42,.54)
    with k.at(0,0,-7.08,turn=180):
        sign(k,'road'+str(n),0,2.64,.15,2.68,.61)
    with k.papered(LINING[n],2):
        block(k,-3.88,-1.4,-1.1,3.88,3.76,-.93,None)
    k.lamp(1.65,1.39,-5.57,(6.3,4.1,2.44),.32)


def cache(k,n,x,y,z):
    with k.at(x,y,z,turn=180):
        block(k,-.42,0,-.28,.42,.78,.28,OAK)
        k.box(-.45,.76,-.31,.45,.82,.31,b.RIM)
        for s in BOTH:
            k.box(.31*s-.025,.04,-.293,.31*s+.025,.815,.293,BRASS)
        k.mark('tr_show',0,.824,0,0)
        k.use('tr_find'+str(n),0,.95,0,1.19)
        k.lamp(0,1.54,.33,(2.81,1.83,.68),.145)


def loft(k,n):
    # A low stack and a high shelf, with space to turn at the top.
    for x,z,u,v,h in ((-3.58,-3.94,-.5,-1.19,1.16),(.23,-3.29,2.21,-1.39,.09)):
        block(k,x,BED,z,u,h,v,'brick_dark' if n==1 else 'planks')
        slab(k,x,z,u,v,h,'oak')
        k.grip('ledge',(u,h,z),(x,h,z),(0,-1),17,2.37)
        k.grip('ledge',(u,h,v),(u,h,z),(1,0),17,2.37)
        k.box(x,h-.18,z-.035,u,h,z+.026,STEEL)
    cache(k,n,-2.46,1.16,-1.87)
    k.rough(-3.63,BED,-4,-.49,1.14,-1.15)


def exchange(k):
    loft(k,1)
    with k.at(3.56,0,-5.32,turn=-90):
        k.box(-.39,-.48,-.25,.39,1.48,0,OAK,bevel=.04)
        k.box(-.318,.06,0,.318,1.14,.062,WINE,bevel=.03)
        sign(k,'tel',0,1.33,.03,.77,.18)
        k.tube([(0,.61,.06),(0,.61,.168)],.172,BRASS,16)
        for t in np.linspace(.65,5.8,10):
            x,y=.12*math.cos(t),.61+.12*math.sin(t)
            k.tube([(x,y,.166),(x,y,.173)],.024,INK,8)
        k.tube([(-.23,.85,.15),(-.19,1,.123),(.19,1,.123),(.23,.85,.15)],[.084,.042,.042,.084],SOOT,10)
        k.tube([(-.24,.88,.159),(-.39,.78,.16),(-.36,-.16,.15),(-.22,-.21,.14),(-.14,.08,.083)],.018,INK)
        k.lamp(0,1.52,.42,(3.4,1.7,.66),.16)
    for j in range(6):
        x=3.68-j*.084
        k.tube([(x,1.42,-5.38),(x,2.57,-5.38),(x,2.63,-5.74),(x,2.25,-6.99)],.022,INK)


def cart(k):
    k.box(-.78,.265,-.58,.78,.367,.58,train.RED)
    k.box(-.82,.367,-.6,.82,.428,.6,'planks')
    for s in BOTH:
        k.tube([(-.714,.36,.49*s),(-.714,1.06,.49*s),(-.61,1.21,.49*s)],.038,STEEL)
        for x in (-.532,.532):
            k.tube([(x,.188,.47*s),(x,.188,.59*s)],.188,IRON,12)
            k.tube([(x,.188,.589*s),(x,.188,.62*s)],.089,BRASS,9)
    k.tube([(-.61,1.21,-.53),(-.61,1.21,.53)],.044,OAK)
    k.box(-.43,.433,-.52,.07,.81,.29,train.GREEN,bevel=.032)
    for j in range(5):
        k.tube([(.38,.43,-.47+j*.204),(.38,.83,-.47+j*.204)],.084,RUST,8)


def gate(k,name,z):
    for s in BOTH:
        x,u=sorted((.86*s,3.85*s))
        if name=='tr_cabin':
            block(k,x,BED,z-.096,u,2.37,z+.096,'planks')
        else:
            # Open railings give a view of the battery locomotive through the gate.
            k.solid(x,z-.096,u,z+.096,BED,2.37,True)
            k.box(x,BED,z-.096,u,-.52,z+.096,'corrugated')
        k.box(x,.94,z-.117,u,1.019,z+.117,IRON)
        for a in np.arange(x+.16,u,.34):
            k.box(a-.037,BED,z-.136,a+.037,2.37,z+.136,OAK if name=='tr_cabin' else STEEL)
    block(k,-3.85,1.62,z-.09,3.85,3.73,z+.09,IRON)
    k.work(name,'SLIDE',(-.865,0,-.079,.865,2.47,.079),(0,BED,z),(1.91,BED,z),1.19)


def bank(k):
    gate(k,'tr_cabin',-4.79)
    with k.at(0,0,-4.96,turn=180):
        sign(k,'key',0,1.96,0)
    k.use('tr_lock',-.48,.28,-5.01,1.36)
    k.use('tr_key',-5.5,.58,-6.54,1.15)
    k.mark('tr_hook',-5.5,.58,-6.54,180)
    k.put('tr_cart',1.63,BED,-13.42,turn=13)
    k.solid(.69,-14.18,2.48,-12.68,BED,.43)
    cache(k,2,-2.48,BED,-1.66)
    block(k,.71,BED,-2.02,3.29,.02,-1.18,OAK)
    with k.at(1.53,.021,-1.67,turn=180):
        k.lathe([(.101,0),(.149,.04),(.155,.148),(.113,.23),(.055,.237)],16,STEEL)
        k.lathe([(.066,.235),(.024,.27)],10,INK)
        k.tube([(.11,.063,0),(.22,.13,0),(.246,.22,0)],[.054,.038,.032],BRASS)
        k.tube([(.11,.13,0),(.11,.3,0),(0,.36,0),(-.11,.3,0),(-.11,.13,0)],.016,INK)
        for x in (-.4,-.62):
            k.lathe([(.062,0),(.082,.126),(.068,.126),(.062,.018)],12,MILK,(x,0,0))
    with k.at(2.58,1.17,-1.123,turn=180):
        k.picture('tr_may',-.32,-.43,.32,.43,0)
    k.lamp(1.77,1.31,-2.7,(8.7,5.2,2.6),.19)
    k.tube([(-3.16,-.79,-6.18),(-3.16,1.76,-6.18),(-2.95,2.38,-6.18),(-2.54,2.73,-6.18)],.17,PATINA,12)
    k.tube([(-3.16,.97,-6.18),(-3.16,1.13,-6.18)],.24,BRASS,12)
    pool(k,-2.72,-6.09,1.15,.73)


def motor(k):
    k.box(-2.58,.383,-.868,2.58,.737,.868,INK)
    k.box(-2.63,.716,-.95,2.63,.85,.95,RUST)
    k.box(-.418,.85,-.818,2.38,1.65,.818,train.GREEN,bevel=.071)
    k.box(-2.19,.85,-.877,-.42,1.54,.877,train.GREEN)
    k.box(-2.32,2.48,-.974,-.31,2.61,.974,IRON,bevel=.048)
    for s in BOTH:
        for x in (-2.13,-.48):
            k.box(x-.063,1.41,.81*s-.064,x+.063,2.5,.81*s+.064,train.GREEN)
        for x in (-1.52,1.52):
            k.tube([(x,.41,.61*s),(x,.41,.79*s)],.323,IRON,15)
            k.tube([(x,.41,.76*s),(x,.41,.826*s)],.171,RUST,12)
            k.tube([(x,.41,.78*s),(x,.41,.858*s)],.083,BRASS,12)
        k.tube([(2.37,1.35,.56*s),(2.46,1.35,.56*s)],.132,BRASS,12)
        for j in range(14):
            x=j*.158
            k.box(x,.972,s*.83-.018,x+.058,1.499,s*.83+.018,SOOT)
    k.box(-1.79,1.541,-.643,-1.36,1.66,.643,OAK)
    k.tube([(1.83,1.59,0),(1.83,1.9,0)],.107,IRON,10)


def junction(k):
    gate(k,'tr_shunt',-5.21)
    with k.at(.33,BED,-3.44,turn=180):
        motor(k)
        k.solid(-2.57,-.87,2.57,.87,0,1.77)
    cache(k,3,2.92,BED,-1.63)
    for s in BOTH:
        z=-3.44+s*.72
        k.line([(-3.85,-.68,z),(3.85,-.68,z)],.082,STEEL)
        k.line([(-11,-.58,-9+.72*s),(-6,-.58,-8.61+.72*s),(-3.69,-.58,-7.54+.72*s),
                (-1.81,-.58,-5.62+.72*s),(1,-.58,z)],.07,STEEL)
    with k.at(2.91,0,-6.11,turn=180):
        k.tube([(0,BED,0),(0,2.31,0)],.078,SOOT)
        k.box(-.24,.67,-.21,.24,1.9,.1,IRON,bevel=.076)
        for y in (.917,1.322,1.725):
            k.tube([(0,y,.11),(0,y,.173)],.144,INK,14)
            k.box(-.169,y+.145,.11,.169,y+.173,.36,IRON)
        sign(k,'points',0,.412,.13,.97,.216)
        k.use('tr_points',0,.19,.43,1.34)
        k.mark('tr_signal',0,0,.181)
    k.lamp(-.74,2.33,-2.89,(6.2,9.3,10.9),.24)


def pool(k,x,z,w,d,y=BED+.008):
    pts=[(x+w*(1+.08*math.sin(t*6))*math.cos(t),y,z+d*math.sin(t)) for t in np.linspace(0,-math.tau,32,endpoint=False)]
    k.poly(pts,WET)
    k.tag[-1]['bits'] |= 0x3000


def harbour(k):
    # A pipe bridge across the sump. A low step on either bank lets her climb back out.
    slab(k,-3.85,-7.11,3.85,-5.92)
    slab(k,-3.85,-2.48,3.85,-1.1)
    slab(k,-3.85,-5.92,3.85,-2.48,-1.45)
    k.floor(-3.85,-5.93,3.85,-2.48,-.865,WET)
    k.tag[-1]['bits'] |= 0x3000
    for x in (-.28,0,.28):
        k.tube([(x,-.673,-6.39),(x,-.673,-2.17)],.155,PATINA,12)
        for z in (-5.89,-4.33,-2.52):
            k.tube([(x,-.673,z-.064),(x,-.673,z+.064)],.184,BRASS,12)
    k.tread((0,-.52,-6.42),(0,-.52,-2.17),.42,.27,257)
    k.grip('beam',(0,-.52,-6.36),(0,-.52,-2.19),flags=17,free=.84)
    for s in BOTH:
        k.grip('ledge',(-3.7*s,BED,-4.2+1.72*s),(3.7*s,BED,-4.2+1.72*s),(0,-s),17,2.31)
    cache(k,4,2.93,BED,-1.64)
    for j,x in enumerate((-2.49,0,2.49)):
        with k.at(x,1.04,-1.13,turn=180):
            # Water painted on a circular fan, behind glass bars and two concentric flanges.
            arc=np.linspace(0,math.tau,49)[:-1]
            k.poly([(.929*math.cos(t),.929*math.sin(t),.05) for t in arc],('@tr_sound',None,LIT|SHINY),
                   ao=.52,uv=[(.5+.499*math.cos(t+j*.08),.5-.499*math.sin(t+j*.08)) for t in arc])
            for r,d,m in ((1.027,.117,IRON),(.943,.041,BRASS),(.899,.026,PATINA)):
                k.tube([(r*math.cos(t),r*math.sin(t),.139) for t in arc],d,m,8,closed=True)
            for t in arc[::3]:
                u,v=1.03*math.cos(t),1.03*math.sin(t)
                k.tube([(u,v,.217),(u,v,.28)],.041,BRASS,6)
            for u in (-.38,.38):
                k.tube([(u,-.84,.126),(u,.84,.126)],.024,IRON)
            k.lamp(0,0,.73,(1.48,11.3,8.6),.45)
    # The hoisted flood shutter, guides and lifting chains.
    for s in BOTH:
        x=3.22*s
        block(k,x-.183,BED,-6.3,x+.183,3.63,-5.94,train.RED)
        k.tube([(x,1.87,-6.35),(x,3.63,-6.35)],.053,BRASS)
    k.box(-3.19,1.66,-6.23,3.19,3.67,-5.96,train.RED)
    k.box(-3.19,1.62,-6.32,3.19,1.82,-5.89,IRON)
    k.boxes([(x,1.81,-6.31,x+.107,3.66,-5.89) for x in np.arange(-2.91,3,.66)],IRON)
    with k.at(0,2.24,-6.34,turn=180):
        sign(k,'high',0,0,0,1.97,.47)
    for x in (-12,-2,8,21):
        pool(k,x,-9.28,1.51,1.14,BED+.024)


def shaft(k):
    loft(k,5)
    for j in range(8):
        y=3.63+j*2.72
        for s in BOTH:
            x=3.87*s
            k.box(x-.14,y,-6.98,x+.14,y+2.72,-1.07,'concrete')
            z=-4.05+2.94*s
            k.box(-3.87,y,z-.123,3.87,y+2.72,z+.123,'concrete')
            k.box(-3.86,y,z-.31,3.86,y+.22,z+.31,IRON)
            k.line([(x*.87,y,-6.78),(x*.87,y+2.72,-1.33)],.17,IRON)
    k.solid(-3.85,-7.12,3.85,-1.06,3.83,4.04,True)
    with k.of(skylight=True,shade=False):
        k.floor(-3.87,-7.1,3.87,-1.1,25.4,b.SKY,up=False)
    with k.at(0,25.31,-4.1,tilt=90):
        k.window(-3.65,-2.78,3.65,2.78,0)
    for y in (4.77,8.2,13.6,18.9,24.3):
        k.box(-3.81,y,-4.35,3.81,y+.162,-4.12,IRON)
    for j in range(19):
        x=-3.5+j*.39
        k.tube([(x,24.83,-7.1),(x,24.83,-1.1)],.052,IRON)
    k.lamp(0,5.8,-4,(20,29,37),1.03)
    with k.at(3.66,0,-4.88,turn=-90):
        sign(k,'shaft',0,1.64,.06,1.64,.41)
        k.box(-.92,BED,-.13,.92,.12,.63,'wood')
        k.tube([(0,-.43,.58),(0,-.43,.71)],.39,INK,15)
        k.tube([(0,-.43,.703),(0,-.43,.723)],.33,SOOT,15)
        for i in range(13):
            u=.72+i*.047
            k.tube([(-.54+.016*i,-.78,u),(.36+.03*math.sin(i),-.71,u+.048)],.029,'weed',5)
    for j in range(7):
        x=-3.47+j*.115
        k.tube([(x,BED,-5.73),(x,1.06+.34*math.sin(j),-5.73)],.026,'rust')


def approach(k):
    # The centre of this 12 m piece is exactly 12 m from the last recess
    # in the running bore. It always faces room -z, in either direction.
    train.tunnel(k)
    for i,(p,*_) in enumerate(k.parts):
        if np.allclose(p[:,2],1.90) and np.ptp(p[:,0])>11:
            del k.parts[i],k.tag[i]
            break
    with k.at(z=1.9,turn=180):
        with k.papered('ku_soot',1.6):
            k.rect(-6,-.912,-.61,2.042,0,None)
            k.rect(.61,-.912,6,2.042,0,None)
        refuge(k,1)


def approach_bed(k,x,z):
    """Station builder, in room metres. x is the centre of the 12 m piece at +/-38."""
    for a,c in ((x-6,x-.5),(x+.5,x+6)):
        k.solid(a,z+1.9,c,z+2.12,-1,3.8,True)
    k.solid(x-6,z-2.12,x+6,z-1.9,-1,3.8,True)
    k.solid(x-.53,z+2.6,x+.53,z+2.76,-1,3.8,True)
    for s in BOTH:
        k.solid(x+.59*s-.09,z+1.9,x+.59*s+.09,z+2.6,-1,3.8,True)
    # A station bed can stop at z+1.70, inside the 1.90 m brickwork.
    k.tread((x-.51,BED,z+2.05),(x+.51,BED,z+2.05),.58,.18,257)


def models():
    things={}
    def new(name):
        k=RoomKit(None)
        things['tr_'+name]=k
        return k
    for j in range(1,6):
        ring(new('rib'+str(j)),j)
    for j in range(6):
        station(new('stop'+str(j)),j)
    approach(new('throat'))
    train.tunnel(new('tail'))
    cart(new('cart'))
    for name in ('cabin','shunt'):
        k=new(name)
        for s in BOTH:
            k.box(s*.813-.049,0,-.085,s*.813+.049,2.44,.085,IRON)
        for y in (.03,1.13,2.35):
            k.box(-.86,y,-.072,.86,y+.082,.072,IRON)
        if name=='cabin':
            k.box(-.8,.037,-.04,.8,1.18,.04,'planks')
            k.box(-.69,.87,-.166,-.43,.931,-.055,BRASS)
        for x in np.arange(-.74,.8,.149):
            k.box(x,1.16 if name=='cabin' else .07,-.028,x+.031,2.4,.028,IRON)
    k=new('key')
    k.tube([(0,-.142,0),(0,.012,0)],.016,BRASS)
    k.box(-.05,-.14,-.014,0,-.102,.014,BRASS)
    k.tube([(.046*math.cos(t),.05+.046*math.sin(t),0) for t in np.linspace(0,math.tau,16,endpoint=False)],.01,BRASS,closed=True)
    for j in range(1,6):
        k=new('find'+str(j))
        if j==1:
            k.tube([(0,.104,0),(0,.104,.027)],.104,BRASS,21)
            for t in np.linspace(0,math.tau,8,endpoint=False):
                k.tube([(0,.104,.029),(.081*math.cos(t),.104+.081*math.sin(t),.029)],.007,IRON)
        elif j==2:
            sign(k,'road2',0,.083,0,.53,.127)
        elif j==3:
            k.tube([(-.146,.054,0),(-.084,.054,0),(-.056,.054,0),(.122,.054,0)],[.021,.022,.052,.051],BRASS,12)
            k.box(-.016,.076,.032,.017,.086,.056,SOOT)
        elif j==4:
            k.lathe([(.108,0),(.137,.037),(.131,.261),(.078,.31)],16,('gloss',rgb(27,162,146),ALWAYS),ao=.35)
            for y in (.012,.276):
                k.lathe([(.135,y),(.131,y+.024)],16,BRASS)
        else:
            k.picture('tr_print',-.254,0,.254,.786,0)
            k.tube([(-.29,.04,.019),(.29,.04,.019)],.04,WHITE,10)
    for lit in (0,1):
        k=new('clear' if lit else 'stop')
        k.tube([(0,.917+lit*.808,0),(0,.917+lit*.808,.044)],.119,GREEN if lit else RED,14)
        k.tube([(0,BED,.13),(.42-.84*lit,.183,.14)],.031,STEEL)
        k.tube([(.42-.84*lit,.16,.14),(.42-.84*lit,.324,.14)],.052,RUST)
    k=new('blade')
    k.box(-2.5,-.056,-.028,2.5,.013,.028,STEEL)
    k=new('drop')
    k.tube([(0,0,0),(0,.118,0)],[.013,.004],('gloss',rgb(171,230,240),ALWAYS),5,ao=.21)
    k=new('rack')
    for s in BOTH:
        with k.at(s*1.27,0,0):
            k.tube([(0,0,0),(0,2.32,0)],.043,STEEL)
            for i in range(3):
                with k.at(turn=i*120):
                    k.tube([(0,.44,0),(0,0,.51)],.028,IRON)
            k.box(-.42,1.87,-.19,.42,2.37,.19,IRON)
            k.box(-.36,1.92,-.21,.36,2.31,.21,('gloss',rgb(252,232,174),ALWAYS))
    for fox in (0,1):
        k=new('fox' if fox else 'mouse')
        fur=('cloth',rgb(143,92,56) if fox else rgb(87,75,63))
        k.tube([(0,.236,-.32),(0,.25,-.18),(0,.238,.194),(0,.33,.359)],[.085,.166,.133,.108],fur,10)
        k.tube([(0,.355,.29),(0,.372,.382),(0,.338,.558)],[.108,.137,.04],fur,10)
        k.tube([(0,.338,.548),(0,.342,.579)],.031,INK)
        for s in BOTH:
            k.tube([(.074*s,.42,.342),(.102*s,.603,.34)],[.065,.014],fur,7)
            k.tube([(.078*s,.387,.454),(.083*s,.389,.475)],.016,train.GLOW,6,ao=.25)
            for z in (-.211,.193):
                k.tube([(.082*s,.251,z),(.086*s,.033,z),(.087*s,.026,z+.069)],[.056,.032,.027],fur)
        k.tube([(0,.274,-.287),(.04,.16,-.51),(.14,.086,-.73),(.21,.091,-.837)],
               [.06,.113,.084,.057] if fox else .014,fur)
        if fox:
            k.tube([(.21,.091,-.837),(.28,.109,-.986)],[.058,.016],WHITE)
    # The Toll House keeps them on the sill behind the telescope.
    k=things['line_shelf']=RoomKit(None)
    k.box(-.776,0,.004,.776,.048,.263,OAK,bevel=.009)
    k.box(-.769,.048,.01,.769,.468,.044,PATINA,bevel=.012)
    for y in (.06,.444):
        k.box(-.755,y,.044,.755,y+.012,.056,BRASS)
    for x in (-.73,-.486,-.052,.169,.411,.73):
        k.box(x-.008,.048,.044,x+.008,.452,.061,BRASS)
    for x in (-.63,.63):
        k.line([(x,-.181,.016),(x,.01,.234)],.023,BRASS)
    for j,x in enumerate((-.601,-.272,.047,.29,.568),1):
        sign(k,str(j),x,.023,.272,.038,.03)
    return things


def fall(k):
    def lower(p):
        x,y,z=p
        return (x,y+grade(2,x),z)
    for p,n,*_ in k.parts:
        p[:,1]+=grade(2,p[:,0])
        x=np.abs(p[:,0])
        n[:,0]+=np.where((x<24)&(x>4),n[:,1]*.1,0)
        n/=np.maximum(np.linalg.norm(n,axis=1,keepdims=True),1e-9)
    k.floors=[(lower(a),lower(c),*rest) for a,c,*rest in k.floors]
    k.solids=[(p,lo+grade(2,max(x for x,z in p)),hi+grade(2,min(x for x,z in p)),wall)
              for p,lo,hi,wall in k.solids]
    k.copies=[(key,r,np.array(lower(p)),*more) for key,r,p,*more in k.copies]
    k.uses=[(key,lower(p),r) for key,p,r in k.uses]
    k.works=[(*part[:4],np.array(lower(part[4])),np.array(lower(part[5])),*part[6:]) for part in k.works]
    for q in k.lamps:
        q.p=lower(q.p)


def build(n):
    k=b.room(64,23,25.55 if n==5 else 4.4)
    for i in range(2):
        bore(k,n,i)
    gallery(k,n)
    (exchange,bank,junction,harbour,shaft)[n-1](k)
    if n==2:
        fall(k)
    for p,*_ in k.parts:
        assert np.max(abs(p))<=32.7
    return k


ROOMS={'kt_'+str(n):partial(build,n) for n in range(1,6)}
SITES={name:((i-2)*100,-128,-12) for i,name in enumerate(ROOMS)}
WORDS="""kt_1|Tramway bore|전차 터널
kt_2|Market Bank|시장 비탈
kt_3|Battery Road|축전지 기관차 측선
kt_4|Under the harbour|항구 아래
kt_5|North Works|북쪽 공사장
do_tr_find1|Take the worn tramway token|닳은 전차 토큰 줍기
do_tr_find2|Take the enamel plate|법랑 표지판 줍기
do_tr_find3|Take the driver's whistle|기관사 호루라기 줍기
do_tr_find4|Take the green lamp glass|녹색 램프 유리 줍기
do_tr_find5|Take the unissued poster|미발행 포스터 줍기
do_tr_key|Take the cabin key|작업실 열쇠 줍기
do_tr_lock|Open the platelayers' cabin|선로 작업실 열기
do_tr_points|Throw the siding points|측선 전환기 당기기
tr_locked|A brass tag reads “Spare in No. 03”.|황동 꼬리표에 ‘예비 열쇠는 03번’이라고 적혀 있다.
tr_kept|For the Lantern Line shelf at the museum.|박물관의 등불선 전시대에 놓아야겠다.
tr_got|The tag says Market Bank.|꼬리표에 시장 비탈이라고 적혀 있다.
tr_open|The lock gives.|자물쇠가 풀렸다.
tr_clear|The siding is clear.|측선이 열렸다."""


def mouths(out):
    """Replace only the scenery of the open ends. Preserve the two routes out of town."""
    names=[bytes(p['name']).rstrip(b'\0').decode() for p in out['PLAN']]
    model=[bytes(m['name']).rstrip(b'\0').decode() for m in out['MODL']]
    for j,stops in enumerate(STOPS):
        for name in set(stops):
            if name not in names:
                continue
            index=names.index(name)
            row=out['PLAN'][index].copy()
            out['PLAN'][index]=row
            u,nu=map(int,row['uses'])
            uses=out['USES'][u:u+nu]
            marks={bytes(r['name']).rstrip(b'\0').decode():r['p'] for r in uses}
            i,nc=map(int,row['copies'])
            copies=[]
            for q in out['COPY'][i:i+nc]:
                x=q['p'][0]
                tail=model[q['model']] in ('kd_ring','kd_t_tunnel','kd_t_end','kd_drop','kd_light','cd_lamp')
                if tail and (x>32 and j<5 or x<-32 and j>0):
                    continue
                copies.append(q)
            for i,station_name in enumerate(stops):
                if station_name!=name:
                    continue
                x,y,z=marks.get('track_'+str(i),(0,0,(-7.25,-27.45)[i] if j==0 else -13.1))
                for s in BOTH:
                    number=j+int(s>0)
                    if not 1<=number<=5:
                        continue
                    uses.append(np.array((f'neck_kt_{number}#{i+1}'.encode(),(x+44*s,y+BED,z),-1000-90*s),rooms.USE))
                    uses.append(np.array((f'safe_{"e" if s>0 else "w"}{i}'.encode(),(x+38*s,y+BED,z+2.295),-1180),rooms.USE))
                    for a in range(38,111,12):
                        m=model.index('tr_throat' if a==38 else 'tr_tail')
                        copies.append(np.array(((x+s*a,y,z),1,(0,0,0,1),0xffffffff,0,m,index),rooms.COPY))
            row['uses']=len(out['USES']),len(uses)
            out['USES'].extend(uses)
            row['copies']=len(out['COPY']),len(copies)
            out['COPY'].extend(sorted(copies,key=lambda q:int(q['model'])))


def pack(name,k,out,things,full,side):
    bottom=b.BOTTOM
    try:
        b.BOTTOM={name:-5.2 if name=='kt_2' else -1.55}
        # A continuous wall is the shadow proxy outside the light volume.
        light=b.lighting(k,name,dict(things,tr_throat=things['tr_tail']),side)
    finally:
        b.BOTTOM=bottom
    if side==1024:
        full[name]=np.stack([rooms.room_bake.bc6(q) for q in light.pics])
        light.pics=[q.reshape(512,2,512,2,3).mean((1,3)) for q in light.pics]
    else:
        light.pics=[q.repeat(2,0).repeat(2,1) for q in light.pics]
    rooms.pack(name,dict(kind='works',hours=[(0,28)]*7),k,k.site,light,{},out)
    if name=='kt_5':
        mouths(out)


def refit(src,dst,side=1024):
    src,dst,side=Path(src),Path(dst),int(side)
    if src.resolve()==dst.resolve() or side not in (256,1024):
        raise ValueError('Separate output and side 256 or 1024 required')
    dst.mkdir(parents=True,exist_ok=True)
    kit.CACHE=dst.parent/'cache'
    kit.CACHE.mkdir(exist_ok=True)
    builds={name:f() for name,f in ROOMS.items()}
    things=models()
    for name,k in builds.items():
        tris=lambda m:sum(len(q[-1]) for q in m.parts)
        own=tris(k)
        total=own+sum(tris(things[c[0]]) for c in k.copies)
        print(name,own,'triangles,',total,'including copies',flush=True)
        assert own<=260000 and total<=700000
    full={}
    if side==1024 and (src/'light1024.npz').exists():
        with np.load(src/'light1024.npz') as old:
            full.update(old)
    saved=b.ROOMS
    try:
        b.ROOMS=[(n,f,SITES[n]) for n,f in ROOMS.items()]
        b.place(src,dst,builds)
    finally:
        b.ROOMS=saved
    places_under.append(src/'rooms.trr',dst/'rooms.trr',builds,things,WORDS,
                        lambda n,k,out:pack(n,k,out,things,full,side),deep_light=full)
    if full:
        np.savez(dst/'light1024.npz',**full)


if __name__=='__main__':
    refit(*sys.argv[1:])
