"""The old ballroom. run.py fit_r_dive CITY_IN CITY_OUT, after m24a.
All measurements in metres, x east, y up, z north. See dive_plan.inl.
"""
import math
import struct
import sys
from pathlib import Path

import numpy as np
from kit import Kit, M, rgb, disc
from pack import CHNK
from toykit import Toys

X, Z = 459*1024, 72*1024
Y = -2560-10.8*M
PLAN = Path(__file__).resolve().parents[2]/'src/dive_plan.inl'
pi, sin, cos = math.pi, math.sin, math.cos
iron = ('plating', rgb(47, 76, 73))
verdigris = ('copper', rgb(72, 123, 111))
gold = ('gilt', rgb(228, 170, 76))
white = ('stucco', rgb(209, 192, 154))
glass = ('chrome', rgb(173, 211, 193))
dark = ('rubber', rgb(29, 32, 29))
rust = ('rust', rgb(132, 82, 46))
oak = ('oak', rgb(134, 91, 51))
red = ('cloth', rgb(148, 37, 25))
paint = dict(Iron=iron, Gilt=gold, Plaster=white, Brass=verdigris, Mirror=glass, Rust=rust, Oak=oak, Stand=iron)


def frame():
    k = Kit()
    k.R[2, 2] = -1
    return k


def scour(town):
    # At the edge of the scour the undisturbed bed is 1700 units down.
    # One vertex per sector. A long apron on the ebb side, two tails of sand.
    k = frame()
    i, j = np.indices((25, 21))
    a, b = (i-12)/11.7, (j-10)/9.55
    r = (abs(a)**3.1+abs(b+.055*np.sin(5*a))**3.1)**(1/3.1)
    r += .027*np.sin(11*a+8*b)+.023*np.cos(13*b-6*a)
    t = np.clip((1-r)/.38, 0, 1)
    t[[0,-1],:] = t[:,[0,-1]] = 0
    h = -4260-(16.5*M-1700)*t*t*(3-2*t)
    rows = []
    p = np.stack(((i-12)*1024/M, (h-Y)/M, (j-10)*1024/M), axis=-1)
    for i in range(24):
        for j in range(20):
            x, z = X+(i-12)*1024, Z+(j-10)*1024
            assert (town.surf[x//256:x//256+4,z//256:z//256+4] % 8 == 6).all()
            rows.append(struct.pack('<6f2I', x,z,x+1024,z+1024,h[i:i+2,j:j+2].min(),h[i,j],0,0x52444956))
            A, B, C, D = p[i,j], p[i+1,j], p[i+1,j+1], p[i,j+1]
            k.poly([A,D,C], 'soil')
            k.poly([A,C,B], 'soil')
    town.sec[b'DEEP'] += b''.join(rows)
    town._mesh('rd_scour', (X,Y,Z), k, 3)


def bead(k, p, radius, mat, n=6):
    k.lathe([(0,-radius),(.94*radius,-.35*radius),(.94*radius,.35*radius),(0,radius)], n, mat, p, cap=False)


def column(k, x, y, z, end):
    k.tube([(x,y,z),(x,y,end)], .228, white, 14)
    for a in np.arange(0,2*pi,.524):
        dx, dy = .217*cos(a), .217*sin(a)
        k.tube([(x+dx,y+dy,z+.42),(x+dx,y+dy,end-.42)], .035, iron, 5)
    for f, s in ((z,1),(end,-1)):
        for d,w,m in ((0,.4,verdigris),(.14,.34,gold),(.24,.29,iron),(.39,.26,gold)):
            k.tube([(x,y,f+d*s),(x,y,f+(d+.09)*s)],w,m,12)
        for a in np.arange(0,2*pi,.7854):
            bead(k,(x+.32*cos(a),y+.32*sin(a),f+.2*s),.072,white)


def dome(k):
    # One half still glazed. A torn seam through the crown leads to the chain.
    def at(t, a):
        return (-10+3.17*cos(t)*cos(a), 3.17*cos(t)*sin(a), 5+2.1*sin(t))
    for i in range(20):
        a, b = i*pi/10, (i+1)*pi/10
        n = (3+i%3) if i>=10 else i%2+1
        k.tube([at(t,a) for t in np.linspace(0,n*.22,8)],.063,iron,6)
        for j in range(n):
            t, u = j*.22, (j+1)*.22
            k.tube([at(t,a),at(t,b)],.045,verdigris,5)
            if i>=10 and (3*i+j)%7:
                q = [at(t,a),at(t,b),at(u,b),at(u,a)]
                if j==n-1:
                    q.pop(2)
                k.poly(q,('stained',rgb(84,145,132)))
                k.poly(q[::-1],glass)
    for r in (3.15,3.37):
        k.tube([(-10+r*cos(a),r*sin(a),4.94) for a in np.linspace(0,2*pi,40)],.085,gold)


def lamp(k, fallen=False):
    k.tube([(0,0,0),(0,0,-1.37)], .056, gold)
    for z,r in ((-.14,.28),(-.87,.68),(-1.32,.32)):
        k.tube([(r*cos(a),r*sin(a),z) for a in np.linspace(0,2*pi,25)],.048,gold)
    for i in range(12):
        a = i*pi/6
        path = [(r*cos(a),r*sin(a)-s,z) for r,s,z in ((.28,0,-.14),(.56,.09,-.51),(.68,0,-.87),(.58,.08,-1.15),(.32,0,-1.32))]
        k.tube(path,.022,gold,4)
        for p in path[1:]:
            bead(k,p,.075,glass)
        if not fallen:
            bead(k,(path[2][0],path[2][1]-.16,-.87),.067,white)


def hall(k):
    for line in PLAN.read_text().splitlines():
        if not line.startswith('BLOCK('):
            continue
        kind,*coords = line[6:-1].split(',')
        a,b,c,d,e,f = map(float,coords)
        if kind=='Column':
            column(k,(a+d)/2,(b+e)/2,c,f)
        elif kind!='Pipes':
            k.box(a,b,c,d,e,f,paint[kind])
    dome(k)
    # Herringbone. Each run of four squares ends against the next stave.
    # Strips of sprung floor remain on the front of the stage.
    for i in range(-78,79):
        for j in range(-78,79):
            if (i+j)%4:
                continue
            left = (i+j)%8==0
            u,v = (i+(2 if left else .5))*.15,(j+(.5 if left else 2))*.15
            x,y = (u-v)*.707107,(u+v)*.707107
            if abs(x)>14.48 or abs(y)>4.68 or abs(x-4)<.4:
                continue
            if x>6 and -2<y<3.5 or k.r.random()<.04:
                continue
            shade = int(k.r.integers(118,193))
            z = -.89 if x<4 else -4.99
            lift = k.r.uniform(-13,0) if k.r.random()<.032 else 0
            with k.at(x,y,z,turn=lift,roll=45 if left else -45):
                k.box(-.296,-.071,-.012,.296,.071,.023,('boards',rgb(shade,int(shade*.68),int(shade*.41))),
                      'b' if lift else 'blrud')
    for x in np.arange(-14.4,4,.86):
        k.box(x,-4.98,-5,x+.033,4.98,-4.95,iron)
    # Riveted ribs on the ceiling, the coves picked out in tarnished brass.
    for x in (-14,-6,0,6,12,14):
        for dz,m in ((0,iron),(.14,verdigris)):
            k.box(x-.105,-5,4.81-dz,x+.105,5,5-dz,m)
        for y in range(-4,5):
            bead(k,(x,y,4.66),.069,gold)
        for side in (-1,1):
            k.tube([(x,side*(3.49+1.25*sin(a)),3.41+1.27*cos(a)) for a in np.linspace(0,pi/2,10)],.073,iron)
    for y in (-4.7,-3.35,3.36,4.7):
        k.tube([(-14.8,y,4.82),(14.8,y,4.82)],.136,white)
        k.tube([(-14.8,y+.13,4.75),(14.8,y+.13,4.75)],.047,gold)
    # Sand has flowed in under the broken glazing.
    for i in range(26):
        x=i*1.1-14.2
        for j in range(4):
            z=j*1.4-.65
            k.poly([(x,-4.98,z),(x,-4.97,z+1.4),(x+1.1,-4.98,z+1.4),(x+1.1,-4.94,z)],
                   ('soil',rgb(170,154,113)))
    for i in range(66):
        x,z=k.r.uniform(-14,14),k.r.uniform(-.58,4.84)
        with k.at(x,-4.96,z,scale=(1,.42,1.47)):
            bead(k,(0,0,0),k.r.uniform(.03,.21),rust if i%4==0 else white,5)
    # The gallery with scroll brackets and a scalloped valance.
    for i in range(23):
        x = -6.99+i*.498
        k.tube([(x,2,1.17),(x,2,2.33)],.036,iron)
        bead(k,(x,2,2.28),.071,gold)
        k.tube([(x+.23*cos(a),2.43+.34*sin(a),1.05) for a in np.linspace(0,2*pi,11)],.036,verdigris,5)
        if i%2==0:
            k.tube([(x,1.9,1.21),(x,2.9,1.26),(x,4.96,2.7)],.056,iron)
            k.tube([(x,2.6+.56*cos(a),2.12+.56*sin(a)) for a in np.linspace(0,2*pi,17)],.044,iron)
    for y,z in ((2,2.3),(1.78,1.12),(2.96,1.09),(2.12,1.09)):
        k.tube([(-7,y,z),(4,y,z)],.061,gold)
    for i in range(11):
        x = i-7
        path = [(x+t,1.85-.28*sin(pi*t),1.08) for t in np.linspace(0,1,9)]
        k.tube(path,.14,red)
        k.tube([(a,b-.12,c) for a,b,c in path],.027,gold)
    # Ceiling roses behind the pendants. The cloth has fallen toward the sand.
    for x in (-4,2,9,13):
        for r,z,m in ((.84,4.99,white),(.73,4.93,gold),(.47,4.88,white)):
            k.tube([(x,-.34,z),(x,-.34,z-.056)],r,m,20)
        for a in np.linspace(0,2*pi,13)[:-1]:
            bead(k,(x+.56*cos(a),-.34+.56*sin(a),4.89),.108,white)
    for x in (-6.88,3.67):
        for i in range(6):
            k.tube([(x+.11*i+.14*sin(t*5),1.78-t*(3.15+.38*cos(i)),1.29+.08*cos(i*3+t*4))
                    for t in np.linspace(0,1,11)],.093,red,6)
    for i in range(9):
        x = -13+i*3.2
        k.tube([(x,-5.1,-4.9),(x+.61,-4.96,-1.6),(x,-5.08,4.9)],
               [.22,.16,.27],('soil',rgb(136,128,95)),7)
    for x,y,z in ((-10,-4.49,-2.4),(-13,-4.55,-3),(-5,-4.54,2.6),(7,-4.56,.24)):
        with k.at(x,y,z,turn=x*19,roll=83):
            k.box(-.22,-.035,-.22,.22,.035,.22,oak)
            for side in (-.19,.19):
                for v in (-.19,.19):
                    k.tube([(side,-.43,v),(side,.5 if v>0 else .02,v)],.026,iron)
            k.box(-.21,.25,.17,.21,.45,.215,oak)
    for i in range(4):
        x = 8.35+i*.56
        k.tube([(x,-4.57,1.74),(x+.25,-4.57,4.98)],.19,iron,10,cap=False)
        k.tube([(x,-4.57,1.73),(x,-4.57,1.85)],.195,gold,10,cap=False)
    with k.at(1,-4.2,2.4,turn=69,tilt=16):
        lamp(k,True)
    for i in range(9):
        x = 8.16+i*.324
        p = (x,-4.18,2+.23*abs(i-3))
        k.tube([p,(x,-4.39,5)],.157,verdigris,12,cap=False)
        k.tube([p,(x,-4.18,p[2]+.13)],.168,gold,12,cap=False)
        k.tube([(x,-4.18,p[2]+.16),(x,-4.18,p[2]+.18)],.151,dark,12)
    k.tube([(9.13,-4.19,2.1),(9.12,-4.2,1.68),(9.3,-4.07,1.45),(9.4,-4,1.33)],[.08,.096,.11,.073],('gloss',rgb(85,82,57)),9)
    bead(k,(9.34,-3.985,1.405),.026,dark)
    # Mirror plates and the cloakroom behind the stage.
    for x in np.linspace(6,13,6):
        k.tube([(x,-2,-4.81),(x,3.4,-4.81)],.064,gold)
    for y in (-2,3.4):
        k.tube([(6,y,-4.81),(13,y,-4.81)],.08,verdigris)
    for y in (-.6,.35):
        k.box(-6.85,y-.14,-4.99,3.8,y+.14,-4.85,iron)
        for i in range(22):
            x = -6.5+i*.47
            k.tube([(x,y,-4.86),(x,y-.05,-4.57),(x,y+.1,-4.56)],.029,gold,5)
            if i in (1,6,13,16):
                k.letters(str(i+(30 if y>0 else 10)),x,y+.13,-4.84,.15,white)
    # Three music desks, the tallest has caught the strap.
    for x,y,z in ((-12,-.8,-3),(-10.8,-1.9,-4),(-13,-1.9,-1.94)):
        k.tube([(x,-4.99,z),(x,y,z)],.045,gold)
        for i in range(3):
            k.tube([(x,y-.74,z),(x+.43*cos(i*2.094),y-1,z+.43*sin(i*2.094))],.036,iron)
        for h in (y-.31,y+.31):
            k.tube([(x,h,z-.52),(x,h,z+.52)],.035,gold)
        for dz in np.linspace(-.5,.5,6):
            k.tube([(x,y-.31,z+dz),(x,y+.31,z+dz)],.027,iron)
    # Pale encrusting fingers, concentrated at the current-facing rims.
    for i in range(46):
        x = k.r.uniform(-13.5,13.5)
        y = k.r.choice([-4.95,1.8]) if -7<x<4 else -4.95
        z = k.r.uniform(1.4,4.7)
        for j in range(5):
            dx,dy = k.r.uniform(-.13,.13), k.r.uniform(.08,.32)
            k.tube([(x,y,z),(x+dx,y+dy*.7,z+.035*j),(x+dx,y+dy,z+.032*j)], [.055,.034,.011],white,5)


def mooring(k):
    k.lathe([(.15,-.52),(.53,-.3),(.51,.42),(.22,.64),(.12,.95),(0,1)],16,('gloss',rgb(241,138,35)))
    k.lathe([(.53,.1),(.53,.26)],16,white,cap=False)
    k.tube([(0,.86,0),(0,2.14,0)],.047,iron)
    k.box(-.06,1.48,-.036,.64,2.13,.036,white)
    k.box(.31,1.48,-.047,.65,2.13,.047,('gloss',rgb(40,76,142)))
    for i in range(99):
        with k.at(0,-.58-.155*i,0,turn=i%2*90):
            k.tube([(.057*cos(a),.111*sin(a),0) for a in np.linspace(0,2*pi,11)],.018,rust,5)
    k.box(-.56,-16.5,-.56,.56,-15.62,.56,'concrete')


def board(k):
    with k.at(turn=-86,scale=(-1,1,1)):
        for x in (-.92,.92):
            k.box(x-.06,0,-.09,x+.06,1.9,.04,iron)
        k.box(-1.13,.72,-.14,1.13,1.96,.03,verdigris,bevel=.035)
        k.box(-1.08,.78,.03,1.08,1.91,.05,iron)
        for word,y,h,m in (('BALLROOM',1.65,.18,white),('1901 - 1953',1.47,.1,gold),('METRES     MINS',1.25,.103,white),('SLACK WATER ONLY',.81,.067,gold)):
            k.letters(word,0,y,.052,h,m,deep=.012,lift=.002)
        for y in (1.035,1.12):
            bead(k,(.33,y,.071),.019,white)
        bead(k,(-.48,1,.071),.024,white)


def moving(name,k):
    if name=='lamp':
        lamp(k)
    elif name=='leaf':
        k.box(-.092,-1.59,-.645,.092,1.59,.645,oak)
        for z in np.linspace(-.48,.48,7):
            k.box(.092,-1.57,z-.005,.099,1.57,z+.005,dark)
        for y in np.linspace(-1.43,1.43,10):
            for z in (-.56,.56):
                bead(k,(.13,y,z),.04,iron)
        for z in (-.56,.56):
            k.box(.09,-1.59,z-.045,.12,1.59,z+.045,gold)
        for y in (-1.46,-.17,1.46):
            k.box(.09,y-.046,-.59,.13,y+.046,.59,verdigris)
        for y in (-.78,.79):
            k.tube([(.15,y+.46*sin(a),.39*cos(a)) for a in np.linspace(0,2*pi,21)],.045,gold)
    elif name=='bar':
        k.tube([(0,0,-1.46),(0,0,1.46)],.087,rust,9)
        for z in (-.24,.24):
            k.tube([(0,0,z-.1),(0,0,z+.1)],.1,gold,9)
    elif name=='hatch':
        k.box(-.08,-1.3,-1.2,.08,1.3,1.2,iron)
        for i in range(7):
            k.box(.074,-1.29,-1.18+i*.34,.1,1.29,-.88+i*.34,('plating',rgb(52+i,76,73)))
    elif name=='ring':
        k.tube([(.15,.28*sin(a),.28*cos(a)) for a in np.linspace(0,2*pi,25)],.04,gold)
    elif name=='exit':
        k.box(-1.5,-.08,-1.3,1.5,.08,1.3,iron)
        for z in (-1,0,1):
            k.box(-1.5,-.11,z-.038,1.5,-.08,z+.038,white)
    elif name=='bag':
        k.box(-.13,-.19,-.28,.13,.18,.28,red,bevel=.045)
        k.tube([(0,.12,-.21),(-.19,.48,0),(0,.12,.21)],.027,oak)
        for z in (-.17,.17):
            k.box(.129,-.19,z-.026,.143,.18,z+.026,oak)
            k.box(.142,-.05,z-.04,.15,.034,z+.04,gold)
        k.box(.15,-.06,-.101,.157,.106,.101,white)
        with k.at(.16,0,0,turn=90,scale=(-1,1,1)):
            k.letters('W R',0,.008,0,.052,iron,deep=.004,lift=.001)
    elif name.startswith('tag'):
        k.tube([(0,0,-.025),(0,0,.025)],.14,gold,16)
        with k.at(scale=(-1,1,1)):
            k.letters(name[3:],0,-.05,.027,.105,dark,deep=.004,lift=.001)
        bead(k,(0,.1,.02),.018,dark)
    elif name.startswith('num'):
        with k.at(scale=(-1,1,1)):
            k.letters(name[3:],0,0,0,.181,white,deep=.012,lift=.002)
    elif name=='air':
        with k.at(scale=(1,.17,.84)):
            bead(k,(0,0,0),1.04,glass,20)
            for i in range(9):
                bead(k,(cos(2*i),-.21,sin(2*i)),.11,glass)
    elif name=='kelp':
        for i in range(6):
            k.tube([(sin(i+t*3)*t*.35,t*(1+.22*i),t*cos(i)*.67) for t in np.linspace(0,1,8)],
                   [.042,.055,.071,.068,.063,.09,.057,.005],('weed',rgb(115,122,51)),4)
    elif name=='crab':
        with k.at(scale=(1,.44,.74)):
            bead(k,(0,0,0),.19,rust,9)
        for s in (-1,1):
            for j in range(4):
                z = j*.07-.1
                k.tube([(0,0,0),(.23*s,.06,z),(.36*s,-.088,z*1.6)],.018,rust,4)
            bead(k,(.17*s,.03,.17),.059,gold)
    elif name=='seal':
        # The animal in Seafront station, back in the water. Room materials
        # have a third field for local light, which the sea does not need.
        from deep_sea import seal
        class Cast(Kit):
            def _put(self,p,n,m,ao,uv,tri):
                return super()._put(p,n,m[:2] if isinstance(m,tuple) else m,ao,uv,tri)
        animal = Cast()
        animal.R = k.R.copy()
        with animal.at(turn=90):
            seal(animal)
        k.parts.extend(animal.parts)
    elif name=='fish':
        # Separate members of the Seafront shoal can part around a swimmer.
        k.tube([(-.155,0,0),(-.014,0,0),(.137,.006,0)],[.009,.033,.004],glass,6)
        k.tube([(-.185,0,0),(-.13,0,0)],[.032,.006],verdigris,4)
        k.tube([(-.069,.026,0),(.047,.03,0)],.008,iron,4)
        for side in (-1,1):
            bead(k,(.074,.013,.012*side),.007,dark,5)


def fit(old,new):
    town = Toys(old,checks='off')
    assert 'rd_scour' not in town.names
    scour(town)
    for name,build,p,angle in (('hall',hall,(X,Y,Z),7),('buoy',mooring,(X-10*M,-2560,Z+9*M),0),
                               ('board',board,(436.55*1024,1.1*M,75.45*1024),0)):
        k = frame()
        with k.at(tilt=angle):
            build(k)
        town._mesh('rd_'+name,p,k,3)
    names = 'lamp leaf bar hatch ring exit bag air kelp crab fish seal'.split()
    names += ['tag'+str(i) for i in (7,12,19,27,34,43,56,68,91)]+['num'+str(i) for i in range(10)]
    for name in names:
        k = frame()
        moving(name,k)
        town._mesh('rd_'+name,(0,0,0),k,3)
        town.props.pop()
    for i,row in enumerate(town.props):
        row['seed'] = 0x52440000+i
    # Board screwed to the inside of the fishing rail.
    centre = np.array([436.55,75.45])*1024
    arm = np.array([sin(pi/45),cos(pi/45)])*1.13*M
    town.collision.append((centre-arm,centre+arm,.105*M,1.1*M,3.06*M,11))
    town.finish()
    spans = np.frombuffer(town.sec[b'GDS3'],'<u4').reshape(-1,2).copy()
    chunks = np.frombuffer(town.sec[b'CHNK'],CHNK).copy()
    for start,end in ((0,3),(3,4)):
        free, = np.nonzero(spans[:,1]==0)
        pos = town.props[start]['p']
        pick = free[np.linalg.norm(chunks['c'][free][:,::2]-pos[::2],axis=1).argmin()]
        spans[pick] = len(town.things)+start,end-start
        c = chunks[pick]
        for i in range(start,end):
            p = town.props[i]['p']
            _,v,t,scale = town.models[i]
            xyz = v['p']*scale*[1,1,-1]+p
            c['r'] = max(c['r'],np.linalg.norm(xyz-c['c'],axis=1).max()+4)
            c['low'],c['high'] = min(c['low'],xyz[:,1].min()-4),max(c['high'],xyz[:,1].max()+4)
            print(pick,spans[pick],town.models[i][0],len(t)//3,'triangles',xyz.min(0),xyz.max(0))
    town.sec[b'GDS3'],town.sec[b'CHNK'] = spans.tobytes(),chunks.tobytes()
    town.save(new)


if __name__=='__main__':
    fit(*map(Path,sys.argv[1:]))
