"""The four addresses on the school run. X along the building, Z towards the road."""
import math
import numpy as np
from kit import rgb, disc, arch, strokes
from builds_kit import BLUE, DARK, GOLD, INK, IRON, JADE, LIT, MILK, OAK, RED

NAMES = {2:'MERE BOARD SCHOOL',3:'ELM STREET SCHOOL',11:'WILLOW PRIMARY',12:'ALDER INFANTS'}
PAPER = [GOLD, RED, BLUE, MILK, JADE]


def road(k,zone):
    # Read the live road mask so paint ends on the tar even on the curved terrace.
    def edge(x,z):
        u,v = k.town.world((x,z))
        return k.town.surf[int(u/256),int(v/256)] & 8
    run = np.arange(.1,64,.1)
    lo = next(z for z in run if edge(0,z))
    hi = next(z for z in run if z > lo and not edge(0,z))
    print(NAMES[zone],'crossing',round(lo,2),round(hi,2))
    x = {2:1,3:0,11:-1.6,12:-4.8}[zone]
    z = lo-1.
    with k.at(x+1.9,k.ground(x+1.9,z),z):
        k.pole(0,0,2.09,.034)
        for a in (-90,90):
            with k.at(turn=a):
                for r,d,m in [(.315,.04,RED),(.262,.051,GOLD)]:
                    k.ngon(disc(0,1.95,r),d,m)
                k.rect(-.255,1.87,.255,2.03,.056,RED)
                k.letters('STOP',0,1.903,.057,.096,MILK,deep=.003,lift=.003)
                k.letters('SCHOOL',0,2.06,.06,.069,INK,deep=.005)
    for j in np.arange(lo+.8,hi-.4,1.12):
        k.stripe((x-1.38,j),(x+1.38,j),.52,MILK)
    for side in (-1,1):
        for a in range(10):
            ends = []
            for i in (a,a+1):
                u = x+side*(2+i*1.16)
                v = next(z for z in run if z>lo-2 and edge(u,z))
                ends.append((u,v+.52+.42*(i%2)))
            k.stripe(*ends,.1,GOLD)
        for line in strokes('SCHOOL',.75)[0]:
            pts=[(x+side*(5.8+1.95*b),lo+2.7+side*a) for a,b in line]
            for a,b in zip(pts,pts[1:]):
                k.stripe(a,b,.12,MILK)


def classroom(k,x,y,w,h,z,style):
    steel = style == 3
    paint = IRON if steel else MILK
    with k.at(x,y,z):
        l = w/2
        k.box(-l,0,-.7,l,h,-.52,DARK)
        k.box(-l,-.12,-.55,l,.03,.14,'limestone')
        if not k.fine:
            return
        # Desks against a painted wall, pinboard, exercise books, shades.
        k.rect(-l,.18,l,h-.24,-.505,('stucco',rgb(162,154,132)),ao=.65)
        k.rect(-l+.08,.33,l-.1,1.03,-.487,JADE)
        for i in range(5):
            a = -l+.15+i*(w-.32)/5
            k.rect(a,.56,a+.18,.83+.07*(i%2),-.47,PAPER[(i+int(x))%5])
        k.box(-l+.05,.09,-.46,l-.06,.16,-.18,OAK)
        for i in range(3):
            a=-l+.18+i*(w-.3)/3
            k.box(a,.16,-.36,a+.23,.21,-.21,PAPER[i])
        k.rect(-l+.04,h-.18,l-.04,h-.1,-.46,LIT)
        for a in np.linspace(-l,l,5 if steel else 4):
            k.box(a-.03,0,-.15,a+.03,h,-.04,paint)
        for b in np.linspace(0,h,5 if steel or style==2 else 3):
            k.box(-l,b-.032,-.14,l,b+.032,-.05,paint)
        if style in (11,12):
            for i in range(3):
                a,b = (i-1)*w/3,h*.64+.21*math.sin(x+i)
                with k.at(a,b,-.17,roll=i*12):
                    for j in range(5):
                        t,u=(2*math.pi*m/5 for m in (j,j+2))
                        k.poly([(0,0,0),(.18*math.cos(t),.18*math.sin(t),0),
                                (.18*math.cos(u),.18*math.sin(u),0)],PAPER[(i+int(x))%4])


def games(k,x,z):
    for i in range(8):
        for offset in ([-.28,.28] if i in (2,5) else [0]):
            a,b = x+offset,z+i*.56
            q = [(a+p,b+t) for p,t in [(-.28,0),(.28,0),(.28,.56),(-.28,.56),(-.28,0)]]
            for p,t in zip(q,q[1:]):
                k.stripe(p,t,.034,MILK)
            for line in strokes(str(1+i+(i>2)+(i>5)+(offset>0)),.3)[0]:
                for p,t in zip(line,line[1:]):
                    k.stripe((a+p[0],b+.43-p[1]),(a+t[0],b+.43-t[1]),.03,GOLD)
    for i in range(27):
        def pt(j):
            return (x+2+.54*math.sin(j*.48),z+j*.17)
        k.stripe(pt(i),pt(i+1),.26 if i<26 else .4,[JADE,GOLD,RED][i//3%3])
    a,b=pt(27)
    for o in (-.087,.087):
        k.stripe((a+o,b-.05),(a+o,b+.008),.05,INK,.05)


def school(k,zone):
    old,elm,low,annex = [zone==n for n in (2,3,11,12)]
    a,b = {2:(-1.72,10.35),3:(-3.23,3.22),11:(-2.,22.),12:(-1.15,12.7)}[zone]
    h = {2:14.65,3:12.55,11:3.82,12:6.58}[zone]
    col = RED if old else JADE if elm else BLUE
    wall = 'brick_red' if old else ('brick_stock',rgb(156,125,98)) if elm else 'brick_stock'
    z = .12 if elm else .55 if annex else .72
    mid = (a+b)/2
    # Infill against the existing block, leaving the last metre of the entry clear.
    k.solid(a,-.35,-1.23,-1.09,3.25,z,wall)
    k.solid(1.09,-.35,-1.23,b,3.25,z,wall)
    k.solid(a,3.25,-1.3,b,h,z,wall)
    k.box(-1.09,-.18,-.92,1.09,3.26,-.75,INK)
    for s in (-1,1):
        with k.at(s*.99,0,-.07,turn=-s*80):
            k.box(-.51,0,-.04,.51,2.65,.04,col)
            k.rect(-.44,.94,.44,2.47,.049,DARK)
            k.box(-.47,.89,.046,.47,.95,.1,'gilt')
    k.name('BOYS' if old else 'WELCOME',0,2.7,z+.13,2.42,.54,col)
    k.box(a-.12,h,-1.23,b+.12,h+.24,z+.17,'limestone')
    k.name(NAMES[zone],mid,h-.8 if not low else 3.21,z+(.72 if annex else .2),min(b-a-.2,9.),.81 if not low else .54,INK)
    if old:
        for x in (0,8.76):
            k.box(x-1.31,-.28,z,x-1.12,3.4,z+.32,'sandstone')
            k.box(x+1.12,-.28,z,x+1.31,3.4,z+.32,'sandstone')
            k.box(x-1.36,3.32,z,x+1.36,3.62,z+.4,'sandstone')
        k.box(7.74,0,z,9.78,2.67,z+.12,JADE)
        k.name('GIRLS',8.76,2.7,z+.15,2.4,.54,RED)
        for x in (8.25,9.26):
            k.rect(x-.4,1,x+.4,2.38,z+.14,DARK)
        with k.at(mid,h,0):
            k.box(-1.1,.2,-1.75,1.1,1.48,.58,'brick_red')
            k.box(-1.23,1.4,-1.8,1.23,1.65,.65,'sandstone')
            for x in (-.92,.92):
                for t in (-1.46,.36):
                    k.box(x-.1,1.65,t-.1,x+.1,3.48,t+.1,IRON)
            k.lathe([(.62,1.98),(.42,2.28),(.32,2.88),(.08,3.05),(.08,3.5)],12,'gilt',(0,0,-.55))
            k.box(-1.31,3.37,-1.86,1.31,3.48,.76,IRON)
            k.lathe([(1.87,3.45),(.84,4.25),(.11,6.),(.14,6.4)],4,'copper',(0,0,-.55),a0=math.pi/4)
            if k.fine:
                k.letters('1886',0,.55,.59,.6,MILK,deep=.01)
    if elm:
        k.solid(-2.48,h+.18,-4,2.48,h+1.43,.14,wall)
        k.box(-2.6,h+1.42,-4.2,2.6,h+1.62,.26,'concrete')
        k.name('ASSEMBLY HALL',0,h+.44,.25,4.28,.72,JADE)
        k.pole(2.68,.34,h+4,.065,PALE_METAL)
        k.box(2.72,h+2.85,.29,4.85,h+3.96,.36,BLUE)
        k.box(2.8,h+3.32,.36,4.85,h+3.49,.4,MILK)
    if low:
        k.solid(2.,-.45,.6,22,3.65,5.1,wall)
        k.solid(2.,3.65,.6,22,3.91,5.6,'felt')
        k.box(2.,3.23,5.1,22,3.67,5.56,BLUE)
        k.name(NAMES[zone],11.,3.18,5.69,7.6,.61,BLUE)
        z=5.16
    rows = [(.82,2.13)] if low else [(.91,2.1),(3.62,1.68)] if annex else [(3.72,3.18),(7.82,3.12)] if elm else [(.94,2.2),(4.32,3.5),(9.,3.5)]
    for y,high in rows:
        left,right = (a+.3,b-.3) if y>3 else (2.36 if low else 1.55,7.2 if old else b-.34)
        n = max(1,round((right-left)/2.64))
        dx = (right-left)/n
        for i in range(n):
            x=left+(i+.5)*dx
            if low:
                k.box(x-dx/2,0,z,x+dx/2,.81,z+.06,PAPER[i%5])
            classroom(k,x,y,dx-.36,high,z+.59,zone)
            if old and k.fine:
                k.around(arch(x,y,dx-.31,high+.35,.32),.115,z+.6,.08,'sandstone')
        k.box(left-.2,y-.22,z,right+.2,y-.11,z+.67,'sandstone')
    if not k.fine:
        return
    if old or low:
        end = 14. if old else 17.
        k.railings(1.52,b,end)
        k.railings(a,-1.49,end)
        for x in [-1.49,1.52,b]:
            k.solid(x-.18,-.4,end-.19,x+.18,1.87,end+.19,wall)
            k.box(x-.24,1.86,end-.24,x+.24,2.,end+.24,'limestone')
        k.name(NAMES[zone],4.3,.74,end+.15,4.66,.69,col)
        with k.at(1.58,0,end-1,turn=90):
            k.railings(-1,1,0)
        if low:
            k.stripe((0,-.77),(0,5.1),3.65,'paving',.027)
            for i in range(3):
                z0,z1 = 5+i*4.5,9.5+i*4.5
                for x in np.arange(-1.8,22,1.7):
                    k.stripe((x+.85,z0),(x+.85,z1),1.71,'asphalt_old',.026)
            for t in np.arange(18.5,41.,4.5):
                k.stripe((-.039*t,t),(-.039*(t+4.5),t+4.5),3.46,'asphalt_old',.026)
            # Match the grass footfall mask to the new path along the existing walk.
            q = k.town.world(np.array([[-4,-1],[23,-1],[-4,42],[23,42]]))/256
            u,v = np.mgrid[tuple(slice(int(a),int(b)+1) for a,b in zip(q.min(0),q.max(0)))]
            x,t = np.moveaxis(((np.stack([u,v],axis=-1)+.5)*256-k.town.origin[[0,2]])@k.town.axes/434,-1,0)
            plot = ((t>=5)&(t<18.5)&(x>=-1.8)&(x<22))|((t>=0)&(t<41)&(abs(x+.039*t)<1.73))
            surf = k.town.surf
            use = plot & ((surf[u,v]&7)==3)
            surf[u[use],v[use]] &= 248
            for x in (10,13):
                for t in (9,10.5):
                    with k.at(x,k.ground(x,t),t):
                        k.pole(0,0,2.12,.055,RED)
            for y in np.arange(.27,2.16,.31):
                k.bars([(10,y,9),(13,y,9)],[(10,y,10.5),(13,y,10.5)],.07,BLUE)
            for x in np.arange(10,13.1,.3):
                k.bars([(x,2.09,9)],[(x,2.09,10.5)],.065,GOLD)
        else:
            for x in (7.6,10.1):
                for t in (8.,12.8):
                    with k.at(x,0,t):
                        k.pole(0,0,2.27,.06)
            k.solid(7.4,2.24,7.8,10.32,2.39,13.,'corrugated')
            for t in np.arange(8.4,12.7,.64):
                k.line([(8.21,0,t),(8.21,.66,t),(9.49,.66,t),(9.49,0,t)],.056,IRON)
            k.name('CYCLES',8.8,1.82,12.92,1.96,.42,JADE)
        games(k,3.2,7.1 if low else 4.4)
        for x in (5.,8.) if low else (3.2,6.):
            with k.at(x,k.ground(x,end-.56),end-.56,turn=180):
                k.bench()
    if annex:
        k.stripe((0,0),(-4.4,5.6),1.55,'paving')
        k.railings(-2,12,4.98)
        k.name(NAMES[zone],1.4,1.13,5.58,4.,.55,JADE)
        for x in (-.24,3.):
            k.box(x-.034,1.25,4.92,x+.034,1.37,5.53,IRON)
    if elm:
        for s in (-1,1):
            with k.at(turn=180 if s<0 else 0):
                k.railings(1.21,3.08,s*.24,1.42)
        k.name('ELM STREET SCHOOL',0,3.2,.92,5.91,.44,JADE,LIT)
    road(k,zone)
    k.bulb(0,2.65,.2,4,.75)


PALE_METAL = ('plating',rgb(205,211,208))
