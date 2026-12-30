"""A scout fete between the rose walk and the pond."""
import numpy as np
from math import pi, cos, sin

from joy_sea import Yard, town, X, Y, Z, M, green, cream, red, gold, iron, blue, white, oak, sheet
from toykit import SOUND, WET, rect
import holds


def spars(y,x,h):
    m = y.m
    y.slab(x-1.14,-1.18,x+1.14,1.18,h,'planks')
    for f in (-1,1):
        for r in (-1,1):
            a,b = x+r*.91,f*.98
            y.post(a,b,y.ground(a,b)-.05,h+1,.147,'wood')
            for j in range(4):
                y0 = h-.245-j*.044
                m.bars([a-.111,y0,b],[a+.111,y0,b],.225,sheet,.035,caps=True)
            m.bars([a,y.ground(a,b),b],[x-r*.91,h-.21,b],.087,'wood')
        m.bars([x-.95,h+.92,.98*f],[x+.95,h+.92,.98*f],.045,oak)
        m.bars([x+.91,h+.88,.98*f],[x+.91,h+2.49,.98*f],.128,'wood')
    m.bars([x+.91,h+2.43,-1.16],[x+.91,h+2.43,1.16],.154,'wood',caps=True)
    m.bars([x+.91,h+2.41,0],[x+.91,h+2.17,0],.062,'steel')
    y.ladder(x,1.33,y.ground(x,1.33),h)


def runway(k):
    y = Yard(k,k.where(314.4,391.18))
    m,p = y.m,y.p
    for i,h in enumerate([6.5,5,3.5,2]):
        x = i*9
        spars(y,x,h)
        if i<3:
            y.cable((x+.91,h+2.17,0),(x+9.91,h+.67,0))
        if i==0:
            m.bars([x+.91,h+2.44,1],[x+.91,h+3.7,1],.048,white)
            m.quads([[(x+.91,h+3.67,1),(x+.91,h+3.02,1),(x-.36,h+3.22,1),(x-.36,h+3.22,1)]],red,two=True)
        for f in (-1,1):
            m.bars([x+.95,h+2.32,f*.78],[x+.95,h+2.32,f*1.12],.16,oak,caps=True)
    k.spring(rect(p(29.82,.64,0),2.93,2.6),style='net',throw=1.44,high=3.1,name='sea_scout_net')
    for f in (-1,1):
        for r in (-1,1):
            y.post(29.82+1.46*r,1.29*f,-.26,.67,.128,green)
    y.save('scouts',far=212)
    # Chalk on the walk. Each child has drawn the same tower a little differently.
    y = Yard(k,k.where(313.32,390.82),-28)
    for j,(cx,cz) in enumerate([(-1.93,-.11),(.24,.19),(2.28,-.19)]):
        ink = ('concrete', (0xff86c6ec,0xffdcb1af,0xffa1d9ed)[j])
        def line(x,z,u,v):
            a,b = cx+x,cz+z
            c,d = cx+u,cz+v
            y.m.bars([a,y.ground(a,b)+.017,b],[c,y.ground(c,d)+.017,d],.034,ink,.009)
        lean = (j-1)*.084
        for f in (-1,1):
            line(-.29*f,-.43,-.19*f+lean,.37)
            line(.17*f,-.19,.008,.056)
        for r in range(4):
            h = r*.183-.326
            line(-.238+lean*r/4,h,.241+lean*r/4,h+.02*sin(r+j))
        line(-.32+lean,.35,.31+lean,.36)
        line(.17+lean,.36,.19+lean,.68)
        line(.19+lean,.68,.46+lean,.61)
        line(.46+lean,.61,.19+lean,.51)
    y.save('chalk',far=50)
    k.gap('sea_scout','Three Knots','매듭 셋',[p(0,6.5,0),p(9,5,0),p(18,3.5,0),p(27,2,0)],
          radius=1.77,seconds=19)
    k.gap('sea_dry','Dry Socks','보송한 양말',[p(27,2,0),p(29.82,.64,0),town(328.74,391.48,.62),
          town(331.12,391.48,.55)],radius=1.36,seconds=11)


def pond(k):
    y = Yard(k,town(330,391.48,0))
    m,p = y.m,y.p
    for i,x in enumerate(np.arange(-4.56,5.1,1.44)):
        h = .51+.083*(i%3)
        y.slab(x-.32,-.32,x+.32,.32,h,'wood',1.03)
        for dy in [.12,.2]:
            m.box(x-.34,h-dy,-.34,x+.34,h-dy+.046,.34,iron)
        k.hold(p(x-.32,h,0),p(x+.32,h,0),holds.BEAM,width=.63)
    # A tiny regatta moored to the far post.
    for i in range(3):
        with m.at(4.1-i*.52,.29,1.14+i*.18,turn=17*i):
            m.box(-.167,0,-.32,.167,.115,.32,(blue,green,red)[i],bevel=.042)
            m.bars([0,.112,0],[0,.77,0],.018,oak)
            m.quads([[(0,.21,-.29),(0,.21,0),(0,.74,0),(0,.74,0)]],sheet,two=True)
        m.bars([4.1-i*.52,.37,1.14+i*.18],[4.08,.42,0],.012,'wood')
    y.save('regatta')
    # A turf bank. Wing strips fall away from the raised edges of the worn run.
    y = Yard(k,k.where(324.63,396.93),-36)
    m,p = y.m,y.p
    wing = [.79,.96,1.16,1.35,1.61,1.96,2.37,2.81,3.19,3.54,3.84,4.13]
    cross = [-z for z in wing[::-1]]+wing
    middle = len(wing)-1
    profile = [(-4,0),(-3.55,.12),(-2.1,1.14),(-.92,2.22),(-.46,2.4),(1.41,2.45),
               (4,1.98),(8.72,.58),(10.8,.13),(12.1,0)]
    x = np.linspace(-4,12.1,49)
    heights = np.interp(x,*np.array(profile).T)
    def row(u,h):
        out = []
        for z in cross:
            d = abs(z)
            t = np.clip((d-1.16)/2.68,0,1)
            shoulder = np.interp(d,wing[:6],[0,.089,.161,.176,.114,0])
            turf = (h+shoulder*min(1,h))*(1-3*t*t+2*t*t*t)
            edge = -.16 if d>3.9 or h==0 else .019
            out.append([u,y.ground(u,z)+turf+edge,z])
        return np.array(out)
    points = [row(u,h) for u,h in zip(x,heights)]
    for a,b in zip(points,points[1:]):
        for j in range(len(cross)-1):
            m.quads([[a[j],a[j+1],b[j+1],b[j]]],'soil' if j==middle else 'grass',two=True)
            if j in (0,len(cross)-2):
                continue
            n = max(1,int(np.ceil(abs(a[j+1,1]-a[j,1])/.21)))
            for l in range(n):
                u,v = np.interp([l/n,(l+1)/n],[0,1],cross[j:j+2])
                h = (a[j,1]+b[j,1])*.5*(1-(l+.5)/n)+(a[j+1,1]+b[j+1,1])*.5*(l+.5)/n
                if j!=middle or a[0,0]<1:
                    k.wall(p(a[0,0],h,(u+v)/2),p(b[0,0],h,(u+v)/2),v-u,3.4,18)
    path = [p(*((q[middle]+q[middle+1])*.5)) for q in points if q[0,0]>=1]
    k.chute(path,.794,name='sea_tea_tray',speed=7,flags=WET,use=[])
    for i in range(3):
        m.box(-.31,2.462+i*.056,-.5,.25,2.51+i*.056,-.078,red if i==2 else cream)
    y.save('bank')
    k.gap('sea_best_china','The Good China','손님용 찻잔',[path[0],path[19],path[-1]],seconds=6,radius=1.22)


def park(k):
    runway(k)
    pond(k)
    f, = k.near('greens_bandstand',303.5,381,2)
    y = Yard(k,k.things['p'][f],float(k.things['yaw'][f])*180/32768)
    p = y.p
    # Eight valleys of the old sheet copper dome, and its open ring of grips.
    for j in range(8):
        angle = pi*j/4
        edge = np.array([cos(angle),0,sin(angle)])
        along = np.cross(Y,edge)
        q = [p(*(edge*d+Y*h)) for d,h in [(.48,6.23),(.86,6.07),(2.18,5.65),(4.31,4.64)]]
        k.chute(q,.54,stand=True,name='sea_dome%d'%j,flags=WET,use=[])
        c = edge*4.31+Y*4.64
        k.hold(p(*(c-along*1.72)),p(*(c+along*1.72)),holds.LEDGE,
               (edge@y.axes)[::2],2.13,holds.TOP)
        for r in np.arange(.48,4.31,.23):
            h = np.interp(r,[.48,.86,2.18,4.31],[6.23,6.07,5.65,4.64])
            c = edge*r+h*Y
            k.wall(p(*(c-along*r*.413)),p(*(c+along*r*.413)),.244,h-4.16,11)
    y.ladder(0,-4.39,1.08,4.64,-1)
    y.save('music')
    for i in np.flatnonzero(k.labels=='fence_park'):
        t = k.things[i]
        u,v = t['p'][::2]/1024
        if 290<u<341 and 370<v<410 and t['far']>0:
            y = Yard(k,t['p'],float(t['yaw'])*180/32768)
            k.hold(y.p(-1.18,700/M,0),y.p(1.18,700/M,0),holds.BEAM,width=.09)
    # The bowls club's green roller, its drum and shafts balanced over the axle.
    y = Yard(k,k.where(293.28,377.74))
    p,m = y.p,y.m
    k.tilt(p(-1.51,.57,0),p(1.51,.57,0),half=.36,weight=0,name='sea_roller',use=[])
    for f in (-1,1):
        m.bars([-1.5,.48,f*.34],[1.5,.48,f*.34],.08,green,.123,caps=True)
    m.box(-1.51,.51,-.32,1.51,.57,.32,oak)
    y.save('handles',True)
    y = Yard(k,y.origin)
    with y.m.at(0,.257,0,tilt=90):
        y.m.lathe([(.203,-.59),(.252,-.54),(.252,.54),(.203,.59)],16,green)
    y.save('roller')
    f, = k.near('greens_roundabout_play',320.2,376.4,2)
    a = k.things['p'][f]
    k.spin(a+Y*.34*M,a+(1.22*X+.34*Y)*M,speed=13,fling=4.3,use=[f],name='sea_roundabout')
    # Keep the integral rubber mat still under the disc as it turns.
    y = Yard(k,a,25)
    y.m.lathe([(2.68,-.035),(2.68,.048),(2.59,.055)],32,('concrete',0xff384961))
    y.save('rubber')


    # The park keeper has just dug over the beds. Leave the sandstone rims hard.
    for i in np.flatnonzero(np.char.startswith(k.labels,'greens_council_bed_')):
        t = k.things[i]
        u,v = t['p'][::2]/1024
        if not (295<u<332 and 378<v<411 and t['far']>0):
            continue
        w,d = (1.25,.60) if k.labels[i].endswith('_sm') else (2.05,.85)
        a = float(t['yaw'])*pi/32768
        if abs(sin(a))>abs(cos(a)):
            w,d = d,w
        trim = min(abs(sin(a)),abs(cos(a)))
        scale = min(w/(w+d*trim),d/(d+w*trim))
        w,d = w*scale,d*scale
        lo,hi = t['p']+np.array([[-w,.035,-d],[w,.35,d]])*M
        k.soft(lo,hi,depth=.16,stuff=0,name='sea_bed%d_%d'%(round(10*u),round(10*v)),use=[])
    for i in np.flatnonzero(k.labels=='greens_park_lamp'):
        t = k.things[i]
        u,v = t['p'][::2]/1024
        if 295<u<332 and 378<v<411 and t['far']>0:
            y = Yard(k,t['p'],float(t['yaw'])*180/32768)
            k.hold(y.p(0,.18,.07),y.p(0,2.63,.07),holds.PIPE,y.axes[2,::2],flags=holds.WET|holds.SOUND)
            k.hold(y.p(-.32,2.62,0),y.p(.32,2.62,0),holds.BAR)

