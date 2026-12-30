"""The Beacon, 1966. Metres east, up, north from the entrance floor.
Angles are bearings in radians. Only the packer reflects the model's z.
"""
from math import atan2, cos, sin, pi, tau, degrees, ceil
import numpy as np
from kit import Kit, rgb
from beacon_line import place, TOWER, TOWER_FOOT, TOP, M, B

U, V = place(*TOWER)
CENTRE = np.array([1024*U, M*TOP, 1024*V])
HALL, TEA, LOOK, SKY = STOPS = (.04, 88., 95., 101.5)
MOUNT, CROW, TIP = 112., 148., 150.
CAR_Z, CAR_W, CAR_D = -2.83, 1.06, 1.05
DOOR, VANE = -10.42, 1.56
TRACK, GLIDE, TABLE = 7.15, 10.83, 9.71
BASKET, HALF, DEEP = 12.7, 1.28, .61
SILL, RAIL = 8.34, 8.56
STAIR, CORE, WELL, N = 1.02, .74, 2.47, 44
FLIGHTS = (13, 1, 1)
SLOT, RUNG = 4.04, .31
# The Home is in level units. The other bearings are from the town plan.
POINTS = [('MINSTER',173,276), ('MARKET HALL',229,275.5), ('HOME',224,-450),
          ('PIER',386,84), ('LIGHTHOUSE',410,183), ('LINER',458,226)]
SCOPES = [(a*pi/180,r,h) for h,r in [(LOOK,7.26),(SKY,7.76)] for a in (156,197,274,57)]
PROFILE = [(4.45,11),(5.05,10.92),(5.5,10.52),(7,9.09),(9,7.94),(12,6.89),
           (16,6.04),(22,5.39),(30,4.94),(44,4.55),(60,4.31),(73,4.2),
           (78,4.32),(81,4.62),(83,5.31),(85,6.61),(86,8.04),(87,10.75),(87.58,12)]
COLOURS = [(255,251,220),(255,153,36),(43,137,255),(255,40,24),(181,79,255)]
cream = 'stucco', rgb(250,247,236)          # slipform concrete, painted: smooth, no boards to be seen from below
stone = 'limestone', rgb(222,218,200)
white = 'gloss', rgb(247,240,214)
brass = 'gilt'
teal = 'gloss', rgb(20,76,76)
ink = 'gloss', rgb(38,49,57)
berry = 'gloss', rgb(191,39,29)
warm = 'lamp', rgb(255,198,111)
red = 'lamp', rgb(255,32,19)
flooring = 'granite', rgb(209,182,150)
X,Y,Z = np.eye(3)


def at(a, r, y=0, z=0):
    return np.array([r*sin(a),y,z+r*cos(a)])


def band(k,r,y,s,h,m,n=64,z=0):
    # Positive rise faces out, positive radius change faces down.
    a = np.arange(n+1)*tau/n
    def path(radius,height):
        return np.stack((radius*np.sin(a),a*0+height,z+radius*np.cos(a)),1)
    p,q = path(r,y),path(s,h)
    k.quads(np.stack([p[:-1],p[1:],q[1:],q[:-1]],1),m)


def trim(k,r,y,w,h,m,n=64):
    k.lathe([(r-w,y),(r,y),(r,y+h),(r-w,y+h),(r-w,y)],n,m,cap=False)


def ring(k,r,y,w,m,n=64):
    k.tube([at(i*tau/n,r,y) for i in range(n)],w,m,8,closed=True)


class Site:
    def __init__(self):
        self.wall, self.plat, self.step, self.hold, self.lamp = [], [], [], [], []
        self.parts = []

    def fence(self,a,b,lo,hi,width=.08,mat=11):
        self.wall.append((a[[0,2]],b[[0,2]],width*.5,lo,hi,256+mat))

    def rail(self,r,y,h,n=64,skip=(),mat=11,w=.08,z=0):
        for i in range(n):
            if i not in skip:
                self.fence(at(i*tau/n,r,z=z),at((i+1)*tau/n,r,z=z),y,y+h,w,mat)

    def box(self,x,y,z,w,h,d,mat=11):
        if w>=d:
            self.fence(np.array([x-w*.5,0,z]),np.array([x+w*.5,0,z]),y,y+h,d,mat)
        else:
            self.fence(np.array([x,0,z-d*.5]),np.array([x,0,z+d*.5]),y,y+h,w,mat)

    def light(self,p,reach=5,power=.75,colour=(1,.66,.34)):
        self.lamp.append((*world(p),reach*M,*colour,power))

    def grip(self,a,b,n,kind=0,flags=1):
        self.hold.append((world(a),world(b),n[[0,2]],kind,flags,3*M if not kind else 0,0xffffffff,0))

    def lip(self,r,y,n=48,skip=(),flags=1):
        for i in range(n):
            if i not in skip:
                self.grip(at((i+1)*tau/n,r,y),at(i*tau/n,r,y),at((i+.5)*tau/n,1),flags=flags)

    def tread(self,p):
        self.step.extend([p[:3],[p[0],p[2],p[3]]])

    def slab(self,k,r,y,inner=0,z=0,m=flooring,thick=.36,holes=(),n=96):
        # Polygon with true holes for the stairs, lift and service hatch.
        import mapbox_earcut as ear
        loops = [[at(i*tau/n,r,y) for i in range(n)]]
        if inner:
            loops.append([at(-i*tau/n,inner,y,z) for i in range(n)])
        for x0,z0,x1,z1 in holes:
            loops.append([[x0,y,z0],[x1,y,z0],[x1,y,z1],[x0,y,z1]])
        p = np.concatenate(loops)
        idx = ear.triangulate_float64(p[:,[0,2]],np.cumsum(list(map(len,loops)),dtype=np.uint32)).reshape(-1,3)
        idx = idx[:,::-1]
        k._put(p,np.tile(Y,(len(p),1)),m,1,None,idx)
        k._put(p-thick*Y,np.tile(-Y,(len(p),1)),cream,.79,None,idx[:,::-1])
        for loop in loops:
            a,b = np.array(loop),np.roll(loop,-1,axis=0)
            k.quads(np.stack([a-thick*Y,b-thick*Y,b,a],axis=1),stone)
        self.step.extend(p[idx])

    def block(self,x0,z0,x1,z1,y,depth=.35):
        self.plat.append((world([x0,y,(z0+z1)/2]),world([x1,y,(z0+z1)/2]),(z1-z0)*M/2,depth*M,1,(0,0,0)))

    def part(self,name,origin,fn,reach=2900,moving=False):
        meshes = []
        for lod in range(3 if not moving else 2):
            k = Kit(fine=lod==0)
            fn(k,self if lod==0 else Site(),lod)
            meshes.append(k)
        self.parts.append((name,np.array(origin),meshes,reach,moving))


def world(p):
    return CENTRE+np.array(p)*M


def stairs(k,b,lod):
    if lod:
        return
    # Broad landing astride the east radius on each complete revolution.
    tops,soffits,risers,flanks,noses,hand,feet = [],[],[],[],[],[],[]
    base = pi/2-2*tau/N
    for storey, turns in enumerate(FLIGHTS):
        start,end = STOPS[storey:storey+2]
        rise = (end-start)/turns
        for j in range(turns):
            floor = start+j*rise
            for i in range(N):
                a,c = base+i*tau/N,base+(i+1)*tau/N
                y = floor+max(0,i-3)*rise/(N-4)
                p,q,r,s = top = np.array([at(a,CORE,y,STAIR),at(a,WELL,y,STAIR),
                                            at(c,WELL,y,STAIR),at(c,CORE,y,STAIR)])
                tops.append(top)
                b.tread(top)
                dh = .22*Y
                soffits.append(top[::-1]-dh)
                flanks.append([q-dh,r-dh,r,q])
                dy = rise/(N-4)*Y if i>=4 else 0*Y
                risers.extend([[p-dy,q-dy,q,p],[p-dh,q-dh,q-dh-dy,p-dh-dy]])
                if i>=4:
                    noses.append([p+.003*Y,q+.003*Y,q*.93+r*.07+.003*Y,p*.93+s*.07+.003*Y])
                t = at(a,WELL-.042,y,STAIR)
                u = at(c,WELL-.042,y+(rise/(N-4) if i>=3 else 0),STAIR)
                if i>=4 or (storey==0 and j>0):
                    hand.append([t+Y*1.12,u+Y*1.12])
                    if i%2==0:
                        feet.append([t,t+1.12*Y])
                    b.fence(t,u,y,y+1.13,.06)
    for i in range(4):
        a,c = base+i*tau/N,base+(i+1)*tau/N
        top = np.array([at(a,CORE,SKY,STAIR),at(a,WELL,SKY,STAIR),
                        at(c,WELL,SKY,STAIR),at(c,CORE,SKY,STAIR)])
        tops.append(top)
        b.tread(top)
        soffits.append(top[::-1]-.22*Y)
        if i==3:
            p,q=top[2:]
            risers.append([p-.22*Y,q-.22*Y,q,p])
            k.line([p,p+Y*1.18,q+Y*1.18,q],.05,brass)
            b.fence(p,q,SKY,SKY+1.18)
    for faces,m in [(tops,stone),(soffits,cream),(flanks,teal),(risers,cream),(noses,'rubber')]:
        k.quads(faces,m)
    k.bars(*np.array(hand).transpose(1,0,2),.052,brass)
    k.bars(*np.array(feet).transpose(1,0,2),.035,teal)
    k.lathe([(CORE,HALL),(CORE,SKY+1)],32,cream,centre=(0,0,STAIR))
    b.rail(CORE-.04,HALL,SKY+1,24,mat=8,z=STAIR)
    for j in range(15):
        y = (j*(TEA-HALL)/13+HALL if j<13 else STOPS[j-12])
        p = at(.02,.79,y+2.37,STAIR)
        k.boxes([[*(p-.17*X-.04*Z),*(p+.17*X+.18*Y+.05*Z)]],warm)
        b.light(p+.1*Z,4,.61)


def ladder(k,b,z,lo,hi,lod,x=0):
    if lod==2:
        return
    for s in (-1,1):
        a = np.array([x+s*RUNG,lo,z])
        k.tube([a,a+Y*(hi-lo)],.037,ink,8)
    if lod:
        return
    n = max(1,round((hi-lo)*M/4530))
    run = (hi-lo)/n
    unit = run*M/max(640,round(run*M/512)*512)
    for i in range(n):
        y = lo+i*run
        t = np.arange(.25*unit,run,.295*unit)+y
        a = np.stack([t*0+x,t,t*0+z],axis=1)
        k.bars(a-RUNG*X,a+RUNG*X,.036,'alu')
        for j in range(2):
            low,high = y+j*run/2,y+(j+1)*run/2
            b.grip([x,low,z],[x,high,z],Z,2,48+int(abs(high-hi)<.001))


def shaft(k,b,lod):
    # The two opposite slots carry the lift glazing and the north ladder.
    n = 64 if lod<2 else 32
    for j,((y,r),(h,s)) in enumerate(zip(PROFILE,PROFILE[1:])):
        def arc(u,v):
            p = np.array([at(i*tau/n,v,u) for i in range(n+1)])
            for i in range(n+1):
                if min(i,n-i)==1:
                    p[i,0] = .83 if i==1 else -.83
                    p[i,2] = (v*v-.83**2)**.5
                if abs(i-n//2)==1:
                    p[i,0] = 1.16 if i<n//2 else -1.16
                    p[i,2] = -(v*v-1.16**2)**.5
            for i in range(2,n//2-1):
                a = np.arcsin(.83/v)+(i-1)/(n//2-2)*(pi-np.arcsin(.83/v)-np.arcsin(1.16/v))
                p[i] = at(a,v,u)
                p[n-i] = p[i]*[-1,1,1]
            return p
        p,q = arc(y,r),arc(h,s)
        def face(a,c,d,e,m):
            k.poly([a,c,d,e],m)
            k.poly([a,e,d,c],m,.8)
        for i in range(n):
            if i in [0,n-1,n//2-1,n//2]:
                continue
            a,c,d,e = p[i],p[i+1],q[i+1],q[i]
            window = i in (n//4,3*n//4) and j in (5,7,9,11)
            mat = 'carglass' if window else cream
            if i in [3,n-4] and j==4:
                mat = ('concrete',rgb(151,164,124))
            if i==14 and j==3:
                mat = stone
            face(a,c,d,e,mat)
            if not lod:
                count = max(1,ceil(max(np.linalg.norm(e-a-Y*(h-y)),np.linalg.norm(d-c-Y*(h-y)))/.08))
                for l in range(count):
                    f = (l+.5)/count
                    b.fence(a+(e-a)*f,c+(d-c)*f,y+(h-y)*l/count,y+(h-y)*(l+1)/count,.075,13 if window else 8)
            if i% (n//16)==0 and not lod==2:
                v = at(i*tau/n,1)
                w = at(i*tau/n+pi/2,.105 if r<6 else .19)
                a0,e0 = a+v*(.16 if r<6 else .32),e+v*(.16 if s<6 else .32)
                face(a-w,a0,e0,e-w,stone)
                face(a0,a+w,e+w,e0,white)
        for i,back in [(1,SLOT),(n-1,SLOT),(n//2-1,CAR_Z-CAR_D-.055),(n//2+1,CAR_Z-CAR_D-.055)]:
            a,c = p[i].copy(),q[i].copy()
            a[2]=c[2]=back
            face(p[i],a,c,q[i],stone)
            b.fence(a,p[i],y,h,.065,8)
        k.box(-.83,y,SLOT-.15,.83,h,SLOT,stone,skip='ud')
        b.box(0,y,SLOT-.075,1.66,h-y,.15,8)
    ladder(k,b,SLOT+.19,HALL,TEA,lod)
    if not lod:
        for y in np.arange(.42,TEA,2.05):
            for x in [-RUNG,RUNG]:
                k.box(x-.026,y,SLOT,x+.026,y+.067,SLOT+.2,ink)


def lettering(k,text,x,y,z,h,m=white,wide=None):
    with k.at(x,y,z,scale=(-1,1,1)):
        k.letters(text,0,0,0,h,m,wide=wide,lift=.007,deep=.006)


def board(k,x,y,z,a,w,rows,paint=teal,pen=white):
    h = .21*len(rows)+.16
    with k.at(x,y,z,turn=degrees(a)):
        k.box(-w/2,0,-.07,w/2,h,0,brass,bevel=.018)
        k.box(.025-w/2,.025,-.01,w/2-.025,h-.025,.02,paint,skip='b')
        plan=rows[0]=='FLOOR PLAN'
        for j,text in enumerate(rows):
            lettering(k,text,.575 if plan else 0,h-.24-j*.21,.021,.127,pen,w-1.34 if plan else w-.14)
        if plan:
            # North up. From the printed side of the board, east is local -x.
            with k.at(-.62,h/2,.02):
                def loop(x,y,r,mat,n,first=0,last=0):
                    angle=np.arange(first,n+1-last)*tau/n
                    k.line([[-x-r*sin(t),y-r*cos(t),.009] for t in angle],.018,mat,up=Z)
                loop(0,0,.506,white,40,1,1)
                loop(0,.049,.118,brass,24)
                for i in range(10):
                    a=i*tau/10
                    k.bars([-.051*sin(a),.049+.051*cos(a),.009],
                           [-.11*sin(a),.049+.11*cos(a),.009],.009,brass,up=Z)
                k.box(-.051,-.185,0,.051,-.085,.022,berry)
                k.box(.154,-.235,0,.337,-.181,.022,brass)
                loop(0,-.50,.068,berry,16)
                for text,x,y in [('N',0,.545),('TICKETS',-.243,-.155),('LIFT',0,-.27),
                                 ('STAIR',0,.213),('IN',0,-.639)]:
                    lettering(k,text,-x,y,.001,.05,white,.218)
        for sign in [-1,1]:
            for u in [.075,h-.075]:
                k.tube([(sign*(w/2-.075),u,.02),(sign*(w/2-.075),u,.04)],.018,'chrome')


def glass(k,p,clear=True):
    q = np.array(p)
    uv = np.tile((2 if clear else 0,0),(4,1))
    k.quads(q,'carglass',uv=uv,two=True)


def windows(k,b,lod,y,h,r,skip=()):
    n = 64
    base = .36 if y!=LOOK else .84
    bars, seals = [],[]
    for i in range(n):
        a,c = i*tau/n,(i+1)*tau/n
        if i in skip:
            continue
        p,q,t,u = at(a,r,y),at(c,r,y),at(c,r,h),at(a,r,h)
        b.fence(p,q,y,h,.092,13)
        bars.append([p,u])
        if lod==2:
            k.poly([p,q,t,u],('gloss',rgb(34,57,71)))
            if i%2==0:
                k.poly([p+Y*.7+at(a,.03),q+Y*.7+at(c,.03),q+Y*.94+at(c,.03),p+Y*.94+at(a,.03)],warm)
            continue
        for lo,hi,m in [(0,base,teal),(h-y-.46,h-y,cream)]:
            k.quads([[p+lo*Y,q+lo*Y,q+hi*Y,p+hi*Y]],m,two=True)
        glass(k,[p+Y*base,q+Y*base,t-Y*.46,u-Y*.46],not lod and i%4!=0)
        if lod<2:
            for v in (base,h-y-.46):
                seals.append([p+Y*v,q+Y*v])
            if i%8==0:
                for f in np.arange(.1,1,.1):
                    v = (1-f)*p+f*q
                    seals.append([v+Y*base,v+Y*(h-y-.46)])
        if i%(2 if not lod else 8)==0:
            v = at(a,r-.42,h)
            k.lathe([(.146,-.23),(.21,-.16),(.21,-.105)],10,warm,centre=v)
            k.lathe([(.24,-.103),(.24,-.06),(.12,0)],10,brass,centre=v)
            if i%8==0:
                b.light(v-Y*.31,6.7,1.13)
    if not lod:
        # Polished band and handrail, broken at the revolving entrance and service door.
        for v in (h-.44,y+base+.046):
            path=[]
            for i in range(n):
                if i in skip:
                    continue
                path.append([at(i*tau/n,r-.084,v),at((i+1)*tau/n,r-.084,v)])
            k.bars(*np.array(path).transpose(1,0,2),.058,brass)
        # Radial panel joints and a recessed continuous row of warm ceiling lights.
        for radius in (r-1.12,r-2.75):
            trim(k,radius,h-.12,.146,.138,teal,96)
            band(k,radius-.116,h-.13,radius-.03,h-.13,warm,96)
        bars2=[[at(i*tau/32,r-2.75,h-.064),at(i*tau/32,r-.1,h-.064)] for i in range(32)]
        k.bars(*np.asarray(bars2).transpose(1,0,2),.071,stone,d=.121)
    if bars:
        k.bars(*np.array(bars).transpose(1,0,2),.082,brass,d=.092)
    if seals:
        k.bars(*np.array(seals).transpose(1,0,2),.028,'rubber')


def shaft_car(k,b,lod):
    if lod==2:
        k.box(-1.16,HALL,-3.97,1.16,SKY+3,-3.9,ink)
        return
    f,g = CAR_Z-CAR_D,CAR_Z+CAR_D
    h = SKY+2.86
    for x in [-CAR_W,CAR_W]:
        k.box(x-.05,HALL,f,x+.05,h,g,teal)
        b.box(x,HALL,CAR_Z,.1,h-HALL,2*CAR_D)
    k.box(-CAR_W,HALL,g,CAR_W,h,g+.08,cream)
    b.box(0,HALL,g+.04,CAR_W*2,h-HALL,.08)
    for j,y in enumerate(STOPS):
        top = STOPS[j+1] if j<3 else h
        glass(k,[[-CAR_W,y+2.5,f],[CAR_W,y+2.5,f],[CAR_W,top,f],[-CAR_W,top,f]])
        b.box(0,y+2.5,f,CAR_W*2,top-y-2.5,.055,13)
        k.box(-1.15,y+2.48,f-.052,1.15,y+2.66,f+.06,brass)
        if not lod:
            board(k,0,y+2.48,f-.07,pi,1.88,['LIFT   G  1  2  3'])
            for x in (-1.12,1.12):
                k.box(x-.08,y,f-.13,x+.08,y+2.48,f+.06,teal)
                k.tube([(x,y+1.13,f-.13),(x,y+1.13,f-.16)],.052,warm,12)
    k.box(-1.18,h,f-.09,1.18,h+.13,g+.08,teal)
    for y in np.arange(6,TEA-1,3.5):
        k.box(-1.16,y,f-.043,1.16,y+.051,f+.034,ink)


def deck(k,b,lod,y,r):
    holes = [(-CAR_W,CAR_Z-CAR_D,CAR_W,CAR_Z+CAR_D)]
    if y==TEA:
        holes.append((-.81,SLOT,.81,5.52))
    b.slab(k,r,y,WELL,STAIR,holes=holes)
    # Load-bearing beams under the deck. STEP covers the curved edge and cutouts.
    for x in (-1,1):
        for i in range(12):
            z0,z1 = -r+i*r/6,-r+(i+1)*r/6
            w = (r*r-max(abs(z0),abs(z1))**2)**.5
            if w>3:
                b.block(min(2.5*x,w*x),z0,max(2.5*x,w*x),z1,y)
    for a,m in [(r,brass),(r-.17,teal)]:
        trim(k,a,y-.32,.037,.057,m,96)
    if y==TEA:
        for s in [-1,1]:
            p,q = np.array([s*.83,y,SLOT]),np.array([s*.83,y,5.54])
            k.line([p,p+Y,q+Y,q],.051,ink)
            b.fence(p,q,y,y+1.04)
        p,q = np.array([-.83,y,5.54]),np.array([.83,y,5.54])
        k.line([p+Y,q+Y],.051,ink)
        b.fence(p,q,y,y+1.04)


def rooms(k,b,lod):
    b.slab(k,TOWER_FOOT,HALL,thick=.18)
    # One flush mat under the revolving assembly.
    k.lathe([(1.65,HALL-.075),(1.65,HALL+.018)],48,'rubber',centre=(0,0,DOOR))
    b.block(-1.37,DOOR-1.14,1.37,DOOR+1.14,HALL+.018,.11)
    windows(k,b,lod,HALL,4.45,10.61,skip=[30,31,32,33,0,63])
    trim(k,11.08,4.27,.55,.36,cream)
    trim(k,11.125,4.36,.11,.068,brass)
    # Leave the ladder slot open through the hall roof.
    b.slab(k,10.95,4.45,4.03,holes=[(-.79,4.04,.79,5.53)],thick=.18)
    # Shell at the opening for the lift, with a bay on each side.
    for s in (-1,1):
        p = at(pi+s*tau/32,10.61,HALL)
        q = np.array([-s*VANE,HALL,DOOR])
        k.bars(p+1.67*Y,q+1.67*Y,.15,teal,d=3.34,up=Y,caps=True)
        b.fence(p,q,HALL,3.42,.15)
        k.tube([q,q+Y*3.54],.105,brass,12)
    k.box(-2.17,3.38,-10.78,2.17,4.34,-10.08,teal,bevel=.03)
    if lod!=2:
        # A north service entrance and the two walls of its slot.
        for s in (-1,1):
            p,q=np.array([.83*s,HALL,SLOT]),at(s*tau/64,10.61,HALL)
            k.bars(p+2.14*Y,q+2.14*Y,.08,stone,d=4.28,caps=True)
            b.fence(p,q,HALL,4.28,.08,8)
        k.box(-.83,HALL,SLOT-.15,.83,4.45,SLOT,teal,skip='ud')
        b.box(0,HALL,SLOT-.075,1.66,4.45-HALL,.15)
        with k.at(turn=180):
            lettering(k,'THE BEACON',0,3.67,10.8,.36,brass,3.87)
    for y,h,r,outer in [(TEA,92.42,11.0,12),(LOOK,99.42,SILL,9)]:
        deck(k,b,lod,y,outer)
        windows(k,b,lod,y,h,r,skip=[15,16] if y==TEA else [])
        if y==TEA:
            b.slab(k,12,92.85,4.2,thick=.43)
            b.lip(12,92.85)
            b.lip(12,TEA)
            trim(k,12.11,h,.22,.21,cream)
            trim(k,12.14,h+.19,.10,.055,brass)
            trim(k,11.08,TEA-.1,.18,.19,teal)
        else:
            b.slab(k,9,99.85,4.2,thick=.43)
            b.lip(9,99.85,flags=2)  # Only 1.29 m clear under the next deck.
            b.lip(9,LOOK)
            trim(k,9.12,h,.23,.21,cream)
            trim(k,9.15,h+.19,.10,.055,brass)
        if lod<2:
            for i in range(32):
                a=i*tau/32
                p = at(a,r+.048,y-.07)
                k.bars(p-Y*.19,p,.048,('concrete',rgb(147,137,112)))
    deck(k,b,lod,SKY,9.1)
    b.lip(9.1,SKY)
    for y,h in [(92.85,94.64),(99.85,SKY-.36)]:
        band(k,4.2,y,4.2,h,stone)
        b.rail(4.2,y,h-y,mat=8)
    for y in STOPS[1:]:
        # The last four treads open east to the gallery.
        for i in range(N):
            if i in range(N//4-2,N//4+2):
                continue
            a,c=i*tau/N,(i+1)*tau/N
            p,q=at(a,WELL+.035,y,STAIR),at(c,WELL+.035,y,STAIR)
            k.line([p,p+Y*1.19,q+Y*1.19],.045,brass)
            b.fence(p,q,y,y+1.19)
    ladder(k,b,12.27,TEA,92.85,lod)
    ladder(k,b,9.34,92.85,SKY,lod)
    if not lod:
        for z,y,h in [(12.27,TEA,92.85),(9.34,92.85,SKY)]:
            for x in [-RUNG,RUNG]:
                for u in (y-.093,h-.1):
                    k.box(x-.024,u,z-.48,x+.024,u+.055,z,ink)


def entrance(k,b,lod):
    if lod:
        return
    # Ticket island and the pearwood slats under its brass cap.
    x,z = -5.15,-4.3
    k.box(x-1.89,HALL,z-.53,x+1.89,1.04,z+.53,teal,bevel=.057)
    k.box(x-1.96,1.04,z-.61,x+1.96,1.136,z+.61,'oak',bevel=.03)
    b.box(x,HALL,z,3.92,1.136-HALL,1.22,10)
    for a in np.arange(-1.8,1.86,.13):
        k.box(x+a,.13,z-.56,x+a+.043,1.03,z-.53,brass,skip='f')
    board(k,x,.27,z-.59,pi,2.16,['TICKETS','ADULT  1.50','CHILD   .50'])
    k.box(x-1.27,1.136,z-.25,x-.71,1.47,z+.26,ink,bevel=.046)
    for j in range(7):
        k.box(x-1.21+j*.062,1.46,z,x-1.17+j*.062,1.49,z+.047,white)
    for a,rows in [(2.46,['THE BEACON','OPENED MAY 1966','KINGSMERE']),
                   (1.92,['WEATHER RING','WHITE   FAIR','AMBER   CHANGE','BLUE   RAIN','RED   GALE','VIOLET   SNOW']),
                   (1.25,['FLOOR PLAN','3   OPEN RING','2   LOOKOUT','1   THE SLOW TURN','G   ENTRANCE','STAIRS EAST'])]:
        p=at(a,10.28,.87)
        board(k,*p,a+pi,2.62,rows)
        for sign in [-1,1]:
            v=p+at(a+pi/2,1.03*sign)
            k.bars(v+.22*Y,v+.22*Y+at(a,.32),.075,brass)
    for r,w,m in [(8.74,.12,teal),(8.51,.037,brass),(5.37,.07,brass)]:
        band(k,r,HALL+.004,r-w,HALL+.004,m,96)
    for x in [-2.38,2.38]:
        board(k,x,2.57,-2.87,pi,2.04,['STAIRS' if x>0 else 'TICKETS'])
        for s in [-.7,.7]:
            k.tube([(x+s,2.92,-2.84),(x+s,4.29,-2.84)],.012,ink)


def vanes(k,b,lod):
    k.lathe([(.087,0),(.087,3.33)],12,brass)
    for i in range(3):
        with k.at(turn=i*120):
            glass(k,[[.07,.11,0],[VANE,.11,0],[VANE,3.21,0],[.07,3.21,0]])
            for h in (.045,3.22):
                k.box(.06,h,-.048,VANE,h+.074,.048,brass)
            k.box(VANE-.042,.11,-.025,VANE,3.22,.025,'rubber')
            for sign in (-1,1):
                k.line([[.35,1.06,0],[.35,1.06,.1*sign],[1.34,1.06,.1*sign],[1.34,1.06,0]],.04,brass)


def car(k,b,lod):
    w,d = CAR_W-.06,CAR_D-.02
    k.box(-w,-.14,-d,w,0,d,flooring)
    k.box(-w,2.44,-d,w,2.56,d,white)
    k.box(-.7,2.408,-.55,.7,2.44,.55,warm,skip='u')
    k.box(-w,0,d-.05,w,2.44,d,teal)
    for x in [-w,w]:
        k.box(x-.03,0,-d,x+.03,2.44,d,'alu')
        k.line([[x,1,-.9],[x*.9,1,-.9],[x*.9,1,.87],[x,1,.87]],.045,brass)
        for y in [.98,1.26]:
            k.tube([(x,y,.28),(x*.92,y,.28)],.065,warm,12)
    if not lod:
        board(k,0,1.14,d-.07,pi,1.57,['UP   /   DOWN','ACTION TO GO'])


def gate(k,b,lod):
    glass(k,[[-CAR_W,0,0],[CAR_W,0,0],[CAR_W,2.48,0],[-CAR_W,2.48,0]])
    for x in [-CAR_W,0,CAR_W]:
        k.box(x-.024,0,-.025,x+.024,2.48,.025,ink)
    for y in [.04,1.01,2.4]:
        k.box(-CAR_W,y,-.035,CAR_W,y+.035,.035,brass)



def dining(k,b,lod):
    # Travelling parquet, inlaid rim and the fixed window sill beyond it.
    band(k,GLIDE,.019,TRACK,.019,'teak',96)
    for r in [TRACK+.12,GLIDE-.15]:
        band(k,r,.023,r-.045,.023,brass,96)
    for i in range(16):
        with k.at(turn=i*22.5):
            with k.at(z=TABLE):
                k.lathe([(.315,.021),(.29,.068),(.066,.1),(.052,.696),(.45,.71),(.51,.74)],16,brass)
                k.lathe([(.54,.741),(.54,.804),(.522,.82)],24,white)
                if not lod:
                    trim(k,.543,.772,.012,.017,brass,24)
                    k.box(-.43,.821,-.151,.43,.826,.151,('fabric',rgb(99,147,138) if i%2 else rgb(203,131,96)))
                    # A small pot of pinks, two cups, saucers and a folded card.
                    k.lathe([(.087,.82),(.106,.96)],10,teal)
                    for x in (-.05,0,.05):
                        k.tube([(0,.95,0),(x,1.11,x)],.006,teal)
                        k.lathe([(.018,1.084),(.047,1.13),(.028,1.15)],8,berry,centre=(x,0,x))
                    for x in [-.31,.31]:
                        k.lathe([(.059,.82),(.112,.835),(.117,.844)],16,white,centre=(x,0,0))
                        k.lathe([(.046,.844),(.062,.936),(.055,.939)],16,white,centre=(x,0,0),cap=False)
                        k.lathe([(.056,.928),(.056,.934)],16,'oak',centre=(x,0,0))
                        k.line([[x,.86,.05],[x,.86,.089],[x,.922,.089],[x,.922,.05]],.013,white)
            for s in (-1,1):
                with k.at(.971*s,0,TABLE,turn=-90*s):
                    k.box(-.236,.421,-.215,.236,.51,.231,teal,bevel=.04)
                    k.box(-.234,.497,-.241,.234,.916,-.183,'oak',bevel=.025)
                    for u in [-.185,.185]:
                        for v in [-.156,.156]:
                            k.bars([u,.431,v],[u*1.16,.012,v*1.14],.032,brass)


def cakes(k,b,lod):
    if lod:
        return
    x,z = -5.44,-.4
    with k.at(x,TEA,z,turn=90):
        k.box(-2.09,0,-.56,2.09,1.04,.56,teal,bevel=.046)
        k.box(-2.15,1.04,-.6,2.15,1.123,.6,white,bevel=.029)
        board(k,0,.22,.606,0,3.17,['THE SLOW TURN','ONE TURN IN 22 MINUTES'],ink,brass)
        for i,paint in enumerate((white,berry,'oak',brass)):
            with k.at(i-.5*3,1.123,.06):
                k.lathe([(.177,0),(.07,.13),(.29,.153),(.303,.172)],24,brass)
                k.lathe([(.23,.173),(.23,.32)],24,paint)
                trim(k,.237,.231,.012,.031,white,24)
                for a in np.arange(8)*pi/4:
                    k.lathe([(.036,.32),(.038,.345),(.015,.37)],8,berry,centre=at(a,.161))
                k.lathe([(.296,.18),(.294,.36),(.262,.428),(.188,.5),(.051,.546)],20,'carglass',cap=False)
                k.lathe([(.051,.546),(.058,.591),(.028,.612)],10,brass)
    b.box(x,TEA,z,1.2,1.123,4.3)
    b.light([x+.9,TEA+2.26,z],5,.9)
    board(k,x-.03,TEA+2.12,z,pi/2,3.76,['THE SLOW TURN','KEEP BAGS OFF THE SILL','THEY WILL GO TO WALES WITHOUT YOU'])
    for dz in [-1.52,1.52]:
        k.tube([[x-.06,TEA+2.88,z+dz],[x-.06,92.42,z+dz]],.018,brass)
    for j in range(4):
        with k.at(x,TEA+1.125,z-j+.5*3,turn=90):
            k.box(-.16,0,.425,.16,.137,.45,teal)
            lettering(k,['VICTORIA','CHERRY','COCOA','LEMON'][j],0,.04,.451,.042,white,.293)


def scope(k,b,lod,a,r,h):
    p = at(a,r,h)
    b.box(p[0],h,p[2],.29,1.53,.3)
    with k.at(*p,turn=degrees(a)):
        k.lathe([(.36,0),(.36,.062),(.21,.132),(.148,.19),(.098,.36),(.098,1.18),
                 (.17,1.23),(.17,1.29)],20,ink)
        for u,v in [(.206,.134),(.122,.357),(.126,1.09),(.18,1.23)]:
            trim(k,u,v,.044,.039,brass,20)
        k.box(-.23,1.26,-.135,.23,1.53,.14,brass,bevel=.038)
        k.box(-.129,1.3,-.16,.13,1.42,-.13,teal)
        k.box(-.06,1.37,-.181,.06,1.386,-.16,ink)
        if not lod:
            for i in range(8):
                k.lathe([(.016,.062),(.016,.082)],6,'alu',centre=at(i*pi/4,.3))
        with k.at(y=1.535,tilt=14):
            for u in (-.112,.112):
                with k.at(x=u,tilt=90):
                    k.lathe([(.074,-.29),(.074,-.202),(.108,-.171),(.129,.21),(.14,.253)],16,ink,cap=False)
                    for y in (-.181,.151,.243):
                        trim(k,.14,y,.037,.035,brass,16)
                    for y in [-.29,.247]:
                        k.lathe([(.072,y),(.072,y+.004)],14,teal)
                        k.poly([(.072*cos(t),y,.072*sin(t)) for t in np.arange(14)*tau/14],teal)
            for u in (-.285,.285):
                k.line([[u*.67,0,0],[u,0,0],[u,-.26,-.135]],.046,brass)


def viewing(k,b,lod):
    # Twin rounds of painted iron, cast finials and the prismatic glass tube.
    for i in range(64):
        if i in (0,1,62,63):
            continue
        a=i*tau/64
        p=at(a,RAIL,SKY)
        q=at(a+tau/64,RAIL,SKY)
        b.fence(p,q,SKY,SKY+1.26,.11)
        k.line([p+1.24*Y,q+1.24*Y],.082,brass)
        k.line([p+.922*Y,q+.922*Y],.046,white)
        if lod==2:
            k.bars(p,p+1.23*Y,.055,white)
            continue
        for f in (0,.25,.5,.75):
            v=p*(1-f)+q*f
            k.bars(v,v+Y*(.944 if f else 1.24),.026 if f else .06,white)
        if not lod and i%2==0:
            k.lathe([(.084,0),(.079,.146),(.059,.19),(.052,1.225),(.081,1.243),(.056,1.29)],10,white,centre=p)
            k.lathe([(.038,1.29),(.078,1.334),(.071,1.39),(.028,1.423)],10,brass,centre=p)
    if lod==2:
        return
    for a,r,h in SCOPES:
        scope(k,b,lod,a,r,h)
    if lod:
        return
    p = at(pi,6.57,SKY)
    k.lathe([(.48,0),(.39,.088),(.15,.15),(.119,.81),(.72,.899),(.8,.924),(.8,.99)],48,brass,centre=p)
    b.box(0,SKY,p[2],1.38,1,1.4)
    with k.at(*p):
        for r in [.19,.57,.742]:
            trim(k,r,.989,.012,.006,ink,48)
        for j in range(16):
            with k.at(turn=j*22.5):
                k.poly([(-.021,.997,.07),(0,.997,.682 if j%2==0 else .49),(.021,.997,.07)],ink)
        for text,a in zip('NESW',range(0,360,90)):
            with k.at(turn=a):
                with k.at(0,.991,.617,tilt=-90):
                    lettering(k,text,0,0,0,.078,ink)
        for name,u,v in POINTS:
            a=atan2(u-U,v-V)
            with k.at(turn=degrees(a)):
                k.line([[0,.998,.56],[0,.998,.76]],.007,ink)
    band(k,SILL,LOOK+.846,SILL-.45,LOOK+.846,brass)
    band(k,SILL-.45,LOOK+.846,SILL-.45,LOOK+.765,teal)
    for j,(name,u,v) in enumerate(POINTS):
        a=atan2(u-U,v-V)
        # A surveyed leader and a small cut-paper skyline on the fixed sill.
        with k.at(turn=degrees(a)):
            k.line([[0,LOOK+.852,SILL-.13],[0,LOOK+.852,SILL-.01]],.009,ink)
            with k.at(0,LOOK+.852,SILL-.22-.13*(j%2),tilt=-90):
                lettering(k,name,0,0,0,.057,ink,.48)
            outline = [
                [(-11,0),(-11,5),(-9,5),(-9,2),(-4,4),(-2,4),(-2,8),(2,8),(2,4),(8,2),(8,5),(10,5),(10,0)],
                [(-10,0),(-10,3),(-2,5),(-2,7),(0,9),(2,7),(2,5),(10,3),(10,0)],
                [(-11,0),(-11,4),(-7,6),(-4,4),(0,7),(4,4),(7,6),(11,4),(11,0)],
                [(-10,0),(-10,1),(-5,1),(-5,4),(0,7),(5,4),(5,1),(10,1),(10,0)],
                [(-6,0),(-2,2),(-1,8),(-2,9),(0,11),(2,9),(1,8),(2,2),(6,0)],
                [(-12,3),(-6,3),(-6,5),(-4,5),(-4,3),(1,3),(1,5),(3,5),(3,3),(12,3),(9,0),(-9,0)]][j]
            k.poly([(x*.015,LOOK+.858,SILL-.164+z*.012) for x,z in outline],teal)


def crowns(k,b,lod):
    # A smaller slot at the north side of the open deck lets the stair emerge.
    b.slab(k,3.93,MOUNT,thick=.41)
    # Ceiling over the stair head, including a dark brass cornice.
    band(k,.02,SKY+3.17,3.74,SKY+3.17,cream)
    trim(k,3.8,SKY+3.15,.16,.17,brass)
    for i in range(40):
        if i in (8,9,10,11) or 15<=i<26:
            continue
        p,q=at(i*tau/40,3.74,SKY),at((i+1)*tau/40,3.74,SKY)
        k.quads([[p,q,q+Y*3.17,p+Y*3.17]],cream,two=True)
        b.fence(p,q,SKY,SKY+3.17,.09,8)
    k.lathe([(3.74,SKY+3.17),(3.63,106.2),(3.34,109.56),(3.78,110.47),(3.78,111.59)],64,cream)
    b.rail(3.58,SKY+3.17,6.92,mat=8)
    trim(k,3.94,110.39,.28,.13,brass)
    trim(k,3.94,111.49,.28,.09,ink)
    for y in (102.28,103.99,106.58,108.84,110.23):
        for x in (-RUNG,RUNG):
            k.bars([x,y,3.3],[x,y,4.12],.044,ink)
    for i in range(16):
        a=(i+.5)*tau/16
        p=at(a,3.77,SKY+3.12)
        q=at(a,3.48,109.6)
        k.bars(p,q,.19,stone)
        b.grip(p,q,at(a,1),1,16)
    ladder(k,b,4.12,SKY,MOUNT,lod)
    ladder(k,b,1.81,MOUNT,CROW,lod)
    b.slab(k,1.61,CROW,thick=.17,m='steel',n=40)
    b.lip(1.61,CROW,32)
    for i in range(9):
        y=MOUNT+i*4
        m=berry if i%2==0 else white
        k.lathe([(.69,y),(.69,y+4)],24,m,cap=False)
        trim(k,.742,y+.05,.09,.15,ink,24)
        b.rail(.65,y,4,20,mat=11)
        for x in [-RUNG,RUNG]:
            k.line([[x,y+.25,.6],[x,y+.25,1.81],[x,y+3.63,.6]],.063,m)
        if not lod:
            for u in (0,pi/2,pi,-pi/2):
                v=at(u,.774,y+.154)
                k.lathe([(.059,0),(.059,.122)],10,brass,centre=v)
        if i%3==2:
            for sign in [-1,1]:
                k.tube([[.54*sign,y+2,0],[.98*sign,y+2,0]],.069,ink)
                k.lathe([(.128,0),(.122,.23),(.057,.3)],10,red,centre=(sign*.94,y+2,0))
    k.lathe([(.24,CROW),(.1,TIP-.43),(.25,TIP-.39)],16,ink)
    b.box(0,CROW,0,.28,TIP-CROW,.28)
    k.lathe([(.22,TIP-.39),(.22,TIP-.1),(.12,TIP)],20,red)
    b.light([0,TIP,0],5,1.47,(1,.05,.013))


def signal(k,b,lod,colour):
    n=96 if not lod else 64
    lamp = 'lamp',rgb(*colour)
    trim(k,3.99,110.54,.23,.92,lamp,n)
    k.tube([at(i*tau/64,RAIL-.04,SKY+1.14) for i in range(2,63)],.038,lamp,8)


def cradle(k,b,lod):
    w,d=HALF,DEEP
    k.box(-w,-.17,-d,w,0,d,ink)
    k.box(-w,.0,d-.06,w,.206,d,berry)
    for s in [-1,1]:
        x=s*(w-.08)
        k.line([[x,0,-d],[x,1.14,-d],[x,1.14,d],[x,0,d]],.055,'alu')
        k.box(x-.09,.12,d-.14,x+.09,.46,d,teal)
        k.tube([[x,.44,d-.07],[x,5.24,d-.07],[x,5.24,-.94],[x,4.85,-.94]],.026,'steel')
        k.box(x-.11,4.84,-1.18,x+.11,5.28,-.84,berry)
    for h in (.61,1.14):
        k.bars([-w,h,d],[w,h,d],.055,'alu')


def build():
    b=Site()
    for name,y,fn,reach in [('shaft',46,shaft,2900),('steps',51,stairs,156),('lift',51,shaft_car,280),
                            ('decks',51,rooms,2900),('hall',2,entrance,90),('cafe',88,cakes,85),
                            ('view',98,viewing,380),('mast',126,crowns,2900)]:
        b.part(name,[0,y,0],fn,reach)
    for name,fn in [('vane',vanes),('car',car),('gate',gate),('dining',dining),
                    ('cradle',cradle)]:
        b.part(name,[0,0,0],fn,moving=True)
    # Lit from below all the way up: the landmark of the night. A reach that ends in .5 is light without a lamp to be seen.
    for y,r,turn,power in [(13,11.4,0,1.5),(31,9.6,1.05,1.5),(51,8.9,0,1.35),(70,8.7,1.05,1.35)]:
        for i in range(3):
            b.lamp.append((*world(at(turn+i*tau/3+.35,r,y)),22*M+.5,1,.80,.56,power))
    for i,colour in enumerate(COLOURS):
        b.part('light_'+str(i),[0,0,0],lambda k,b,lod: signal(k,b,lod,colour),moving=True)
    return b
