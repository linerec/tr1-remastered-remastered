"""The Winter Pavilion. All measurements from the centre of the west threshold.
The same frames put the joinery and its solid outlines on the pier.
"""
import math
import numpy as np
from kit import Kit, M, Ready, arch, rect, disc, rgb
from seaside import onion

pi = math.pi
cream = ('gloss', rgb(246, 227, 189))
ivory = ('gloss', rgb(244, 241, 218))
green = ('gloss', rgb(24, 85, 87))
pale = ('gloss', rgb(115, 181, 169))
gold = ('gilt', rgb(251, 192, 81))
wine = ('cloth', rgb(143, 28, 42))
red = ('gloss', rgb(176, 47, 48))
ink = ('gloss', rgb(22, 36, 55))
iron = ('gloss', rgb(34, 62, 65))
walnut = ('oak', rgb(152, 101, 72))
bulb = ('lamp', rgb(255, 214, 137))


class Joiner(Kit):
    def __init__(self, fine):
        super().__init__(fine)
        self.blocks = []

    def stop(self, a, b, c, d, e, f):
        if self.fine:
            corners = np.array([(a,b,c), (d,b,c), (d,b,f), (a,b,f)])@self.R+self.o
            self.blocks.append((corners[:, [0,2]], corners[0,1], (np.array((a,e,c))@self.R+self.o)[1]))

    def solid(self, a, b, c, d, e, f, m):
        self.box(a,b,c,d,e,f,m)
        self.stop(a,b,c,d,e,f)

    def finish_piece(self):
        p,n,m,ao,uv,t = self.arrays()
        ao *= .94 + .06*n[:,1]
        ao *= np.clip(.76+p[:,1]/(M*2), .72, 1)
        return Ready((p,n,m,ao,uv,t))


def sphere(k, x, y, z, r, m, sides=16, stretch=1.):
    n = sides if k.fine else 6
    k.lathe([(r*math.cos(a), stretch*r*math.sin(a)) for a in np.linspace(-pi/2, pi/2, n//2+1)],
            n, m, (x,y,z), sharp=85, cap=False)


def ring(k, x, y, z, r, w, m, n=32):
    k.line([(x+r*math.sin(t),y,z+r*math.cos(t)) for t in np.arange(n)*2*pi/n],w,m,closed=True)


def light(k, x, y, z, r=.18):
    k.lathe([(.05,-.28),(.09,-.21),(.12,-.19),(.10,-.13)], 12 if k.fine else 6, gold, (x,y,z))
    sphere(k,x,y,z,r,bulb)


def turret(k, x, z, r, h):
    with k.at(x,0,z):
        n = 12
        a = np.arange(n)*2*pi/n+pi/n
        ap = r*math.cos(pi/n)
        w = 2*r*math.sin(pi/n)
        foot = np.stack([r*np.cos(a),r*np.sin(a)],1)
        k.stop(-ap*.81,0,-ap*.81,ap*.81,h,ap*.81)
        k.lathe([(r,0),(r,h)],n,cream,a0=pi/n)
        k.sweep(foot,[(.12,0),(.12,.45),(.02,.54),(.02,.8),(.1,.86),(.1,.96)],green)
        k.sweep(foot,[(0,h-.55),(.16,h-.42),(.16,h-.23),(.29,h-.17),(.29,h+.06),(-.1,h+.06)],ivory)
        for i in range(n):
            with k.at(0,0,0,i*360/n):
                for y,hh in ((1.1,h*.46-1.2),(h*.46+.28,h*.54-1.04)) if h>8 else ((1.1,h-1.88),):
                    o = arch(0,y,w*.67,hh,n=8)
                    k.ngon(o,ap+.025,ink)
                    if k.fine:
                        k.around(o,.074,ap+.02,.085,pale)
                        k.box(-.022,y,ap+.03,.022,y+hh,ap+.085,cream)
                        for b in (.33,.67):
                            k.box(-w*.33,y+hh*b,ap+.04,w*.33,y+hh*b+.04,ap+.09,cream)
                if k.fine:
                    k.box(w/2-.06,.88,ap-.08,w/2+.06,h-.38,ap+.07,ivory)
                    light(k,0,h-.29,ap+.24,.115)
        onion(k,0,h,0,r*.96,n=28)
        if k.fine:
            for t in range(0,360,30):
                with k.at(turn=t):
                    k.line([(0,h+r*b*.96,r*a*.96) for a,b in ((1.14,.08),(1.04,.18),(1.18,.6),(.94,1.1),(.47,1.55),(.16,1.95))],.061,gold)
            sphere(k,0,h+r*2.12,0,r*.17,gold)
            k.tube([(0,h+r*2.14,0),(0,h+3.15*r,0)],.047,gold)


def window(k, o, z):
    # One opening through the full wall. Transparent material on both faces.
    k.ngon(o,z-.19,'carglass')
    k.ngon(o,z-.19,'carglass',back=True)
    x,y = o.lo
    w,h = o.w,o.h
    if not k.fine:
        return
    for depth in (z-.42,z-.055):
        k.plate(o.grown(.13),[o.grown(-.05)],depth,depth+.115,cream if depth<z-.2 else pale,
                edge=True,back=True)
    k.box(x-.13,y-.15,z-.51,x+w+.13,y,z+.14,ivory)
    for u in (x+w/3,x+w*2/3):
        k.box(u-.031,y,z-.24,u+.031,y+h-w*.5,z-.13,green)
    for v in (y+(h-w*.5)*.51,y+h-w*.5):
        k.box(x,v-.04,z-.25,x+w,v+.04,z-.11,green)
    for a in np.arange(1,6)*pi/6:
        k.line([(x+w/2,y+h-w*.5,z-.18),(x+w/2+w*.51*math.cos(a),y+h-w*.5+w*.51*math.sin(a),z-.18)],.047,green)


def doors(k, w, z):
    # A pair standing open, the latch and the push bar on opposite sides.
    for s in (-1,1):
        x = s*(w/2-.09)
        k.box(x-.105,0,z-.44,x+.105,3.55,z+.09,green)
        with k.at(x,.22,z,-s*90):
            a,b = -w*.46,0.
            if s>0:
                a,b = -b,-a
            # local x projects outward on both leaves
            o = rect((a+b)/2,1.03,b-a-.34,1.76)
            k.plate(rect((a+b)/2,0,b-a,3.13),[o],-.072,.072,green,back=True,edge=True,open_=True)
            k.stop(a,0,-.072,b,3.13,.072)
            k.ngon(o,0,'carglass')
            k.ngon(o,0,'carglass',back=True)
            k.box((a+b)/2-.03,1.,-.04,(a+b)/2+.03,2.81,.04,cream)
            for sign in (-1,1):
                k.box(a+.12,.13,sign*.081-.015,b-.12,.77,sign*.081+.015,pale)
                k.box(a+.04,.87,sign*.11-.04,b-.04,.94,sign*.11+.04,gold)
    k.box(-w/2,3.35,z-.46,w/2,3.57,z+.14,gold)


def poster(k, x, z, title):
    with k.at(x,.92,z):
        k.box(-.79,0,0,.79,2.18,.14,green)
        k.box(-.72,.07,.14,.72,2.11,.16,cream)
        k.box(-.68,.11,.16,.68,2.07,.18,ink)
        k.ngon(disc(0,1.18,.48),.19,red)
        k.ngon(disc(.12,1.25,.35),.2,gold)
        for i in range(5):
            k.line([(u,.68+i*.078+.055*math.sin(u*9+i),.22) for u in np.linspace(-.67,.67,14)],.048,pale)
        k.letters(title,0,1.77,.18,.19,ivory,wide=1.22,deep=.025,lift=0)
        k.letters('2 PM',0,.27,.18,.21,gold,deep=.025,lift=0)


def frontage(k, width, front=False, rear=False):
    w = width/2
    door = front or rear
    bays = [s*x for x in (5.9,9.1,12.3) for s in (-1,1)] if door else list(range(-14,15,4))
    holes = [arch(x,.98,2.6 if door else 3.,5.57,n=14 if k.fine else 6) for x in bays]
    if door:
        holes.append(rect(0,0,3.8,3.45))
        holes.append(arch(0,3.6,3.8,2.91))
    k.wall(-w,0,w,8.48,0,('boards',rgb(242,229,204)),holes,.38,ivory,True,True)
    for o in holes:
        if o.lo[1]>.5:
            window(k,o,0)
    for a,b in ((-w,-1.9),(1.9,w)) if door else ((-w,w),):
        k.stop(a,0,-.38,b,8.48,0)
        k.box(a,0,-.44,b,.72,.1,green)
        k.box(a,.64,-.47,b,.78,.14,cream)
    if door:
        k.stop(-1.9,3.4,-.38,1.9,8.48,0)
        doors(k,3.8,0)
        k.solid(-1.96,0,.01,1.96,.11,.84,'limestone')
        for s in (-1,1):

            if k.fine:
                poster(k,3.14*s,.04,'TEA DANCE' if s>0 else 'MATINEE')
                k.line([(s*2.09,2.8,0),(s*2.09,3.1,.6),(s*2.09,3.4,.6)],.09,green)
                light(k,s*2.09,3.52,.6,.24)
    for x in ([-13.9,-10.7,-7.5,-4.3,4.3,7.5,10.7,13.9] if door else range(-16,17,4)):
        k.box(x-.12,0,-.43,x+.12,7.75,.14,pale)
        if k.fine:
            for y in (.15,6.7,7.46):
                k.box(x-.21,y,-.47,x+.21,y+.17,.23,cream)
    for y,d,m in ((6.94,.17,green),(7.11,.2,gold),(7.81,.25,pale),(8.1,.36,cream)):
        k.box(-w,y,-.48,w,y+.14,d,m)
    k.tube([(-w,8.27,.36),(w,8.27,.36)],.115,green,10)
    for x in (-w+2.59,w-2.59):
        k.tube([(x,8.3,.36),(x,7.7,.36),(x,7.36,.18),(x,.26,.18),(x,.1,.37)],.082,green,9)
    if front:
        k.box(-7.55,6.86,0,7.55,8.93,.43,green)
        k.box(-7.35,6.99,.43,7.35,8.8,.48,gold)
        k.box(-7.25,7.09,.48,7.25,8.7,.53,ink)
        k.letters('PAVILION',0,7.27,.53,1.21,ivory,deep=.14,lift=0,neon=rgb(255,207,103))
        for s in (-1,1):
            for x in (5.29,5.95,6.61):
                sphere(k,x*s,7.87,.55,.135,bulb,10)
        k.box(-4.7,3.66,.04,4.7,3.86,2.46,green)
        k.box(-4.74,3.72,2.38,4.74,4.04,2.53,cream)
        for x in np.arange(-4.5,4.6,.38):
            sphere(k,x,3.87,2.54,.085,bulb,8)
        for s in (-1,1):
            k.line([(4.38*s,2.64,0),(4.38*s,3.73,2.2)],.13,gold)


def roof(k):
    roofline = [(0.,-16.),(38.,-16.),(38.,16.),(0.,16.)]
    cx,r = 16.,9.3
    n = 48 if k.fine else 24
    hole = [(cx+r*math.cos(t),r*math.sin(t)) for t in np.arange(n)*2*pi/n]
    for y,m,up in ((8.47,cream,False),(8.74,'copper',True)):
        k.slab(roofline,y,m,up,[hole])
    k.sweep(roofline,[(.44,8.11),(.54,8.24),(.54,8.51),(.22,8.74),(-.12,8.76)],ivory)
    # The four spandrels outside the circle are also walkable.
    for i in range(n):
        a = np.array(hole[i])
        b = np.array(hole[(i+1)%n])
        def edge(p):
            d = p-(cx,0)
            return d*(r/np.max(abs(d)))+(cx,0)
        if k.fine:
            strip = [a,b]
            for q in (edge(b),edge(a)):
                if min(np.linalg.norm(q-t) for t in strip)>.001:
                    strip.append(q)
            k.blocks.append((np.asarray(strip),8.47,8.74))
    for a,b,c,d in ((0,-16,cx-r,16),(cx+r,-16,38,16),(cx-r,-16,cx+r,-r),(cx-r,r,cx+r,16)):
        k.stop(a,8.47,b,c,8.74,d)
    if k.fine:
        for x in np.arange(.5,38,1.):
            stop = math.sqrt(max(0,r*r-(x-cx)**2))
            for z in (-16,16):
                k.line([(x,8.76,z),(x,8.76,math.copysign(stop,z))],.055,'steel')
    # The ribs spring from a continuous drum. Its inside edge shows under the roof.
    for y,w,m in ((8.32,.25,green),(8.48,.14,gold),(8.78,.25,green),(9.,.19,cream)):
        ring(k,cx,y,0,r,w,m,n)
    k.sweep(hole,[(0,8.27),(.24,8.27),(.24,9.),(-.11,9.),(-.11,8.27),(0,8.27)],cream)
    last = None
    for i,t in enumerate(np.linspace(0,pi/2,10 if k.fine else 6)):
        rad,y = r*math.cos(t),9+6.65*math.sin(t)
        if i:
            for a in (1,-1):
                profile = [last,(rad,y)]
                k.lathe(profile[::a],n,'carglass',(cx,0,0),cap=False)
            if rad>.8:
                ring(k,cx,y,0,rad,.112,pale,n)
            for j in range(8):
                # Eight sectors, in short concentric steps for feet on the glass.
                a,b = j*pi/4,(j+1)*pi/4
                for start,end in ((a,(a+b)*.5),((a+b)*.5,b)):
                    pts = [(cx+q*math.cos(u),q*math.sin(u)) for q,u in ((last[0],start),(last[0],end),(rad,end),(rad,start))]
                    if k.fine:
                        k.blocks.append((np.array(pts[:3] if rad<.01 else pts),last[1]-.16,(last[1]+y)*.5))
        last = (rad,y)
    for j in range(24 if k.fine else 12):
        with k.at(cx,0,0,j*(15 if k.fine else 30)):
            p = [(0,9+6.65*math.sin(t),r*math.cos(t)) for t in np.linspace(0,pi/2,10 if k.fine else 6)]
            k.line(p,.16,cream,.24,up=(1,0,0))
            if k.fine and j%2==0:
                for _,y,z in p[1:-1:2]:
                    sphere(k,0,y+.1,z+.1,.112,bulb,8)
    k.lathe([(1.18,15.51),(1.2,15.86),(.94,15.98),(.94,17.05),(1.19,17.17)],20,cream,(cx,0,0))
    onion(k,cx,17.14,0,1.,n=24)
    k.tube([(cx,19.,0),(cx,22.45,0)],.051,gold)
    k.sheet([[(cx+x,21.18+y+.12*math.sin(3*x),.25*math.sin(4*x)) for x in np.linspace(0,2.1,12)] for y in (0,1.2)],wine,two=True)
    # The tall slot for the fire drop sits behind a lower service roof.
    k.solid(26.76,8.71,-7.9,27.47,14.08,7.9,green)
    k.box(26.61,13.96,-8.,27.62,14.21,8.,'copper')
    for z in np.arange(-7.64,7.8,1.53):
        k.box(26.68,10.,z-.072,27.55,14.,z+.072,cream)
        k.box(26.48,10.21,z-.083,26.76,10.48,z+.083,gold)
    with k.at(26.73,11.,0,-90):
        k.letters('KINGSMERE',0,.25,0,1.16,cream,lift=0)
        for y in (-.35,1.95):
            k.box(-7.97,y,0,7.97,y+.11,.18,gold)
    k.solid(26.1,8.7,-9.1,30.,10.08,9.1,('boards',rgb(187,204,186)))
    k.box(25.91,10.01,-9.3,30.19,10.3,9.3,'copper')
    for y,m in ((8.89,green),(9.76,gold),(9.93,cream)):
        k.box(25.93,y,-9.16,30.14,y+.12,9.16,m)
    for z in range(-9,10,2):
        k.box(26.,8.72,z-.07,30.1,10.08,z+.07,green)


def build(k):
    import places_pavilion
    for x,z,angle,w in ((0,0,-90,32),(38,0,90,32),(19,16,0,38),(19,-16,180,38)):
        with k.at(x,0,z,angle):
            frontage(k,w,x==0,x==38)
    for x in (.5,37.5):
        for z in (-15.5,15.5):
            turret(k,x,z,2.23,10.8)
    roof(k)
    places_pavilion.hall(k)





def join(k,build,**kw):
    if isinstance(k,Joiner):
        build(k,**kw)
    else:
        item = Joiner(k.fine)
        build(item,**kw)
        k.parts.extend(item.parts)
