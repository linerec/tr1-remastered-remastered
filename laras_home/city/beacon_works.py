"""The mason's work on Beacon Hill. All geometry here is east, up, north in metres."""
import math
import random
import numpy as np
import shapely as g
from scipy import ndimage as nd

import beacon_line as L
import cars
import beacon_land as A

Y = np.array((0.,1.,0.))
IRON = 'metal',0x3d433a
WHITE = 'paintline',0xe1ecec
DARK = 'metal',0x2b2c27
STONE = 'granite',0xb2bcbd
LIME = 'limestone',0xc8d7e0
OAK = 'oak',0x6689ad
AMBER = 'lamp',0x3585ff
TAR = 'asphalt_old',0xc4c5bd
GLASS = 'chrome',0xcab899
DRY = 'drystone',0xffffff
ROCK = 'dolerite',0xffffff
COPE = 0xffffff,0xe4e8ea,0xccd3d6,0xf2ece2,0xd8d4cc
RED = 'gloss',0x3434c4


def xyz(x,y,z):
    return np.stack(np.broadcast_arrays(x,y,z),-1)


def strip(a,b):
    return np.stack((a[:-1],b[:-1],b[1:],a[1:]),1)


def pairs(a,b):
    return np.stack((a,np.roll(a,-1,axis=0),np.roll(b,-1,axis=0),b),1)


class Works:
    def __init__(self,h):
        self.h = h
        self.benches = []
        self.parked = []                    # name, place, the way its front looks, tint, drawn to (m)
        self.faces,self.steps,self.walls,self.solids,self.holds,self.lights = [],[],[],[],[],[]
        self.rng = np.random.default_rng(1966)
        self.reach = 220

    def street(self,x,z):
        return A.street(self.h,x,z)

    def land(self,x,z):
        return A.sample(self.h,x,z)

    def face(self,p,mat,floor=0,up=False,toward=None):
        p = np.asarray(p,float)
        p = p.reshape(-1,p.shape[-2],3)
        if p.shape[1]==4:
            p = p[:,[0,1,2,0,2,3]].reshape(-1,3,3)
        if floor or up:
            reverse = ((p[:,1,0]-p[:,0,0])*(p[:,2,2]-p[:,0,2]) >
                       (p[:,2,0]-p[:,0,0])*(p[:,1,2]-p[:,0,2]))
            p[reverse] = p[reverse,::-1]
        elif toward is not None:
            reverse = (np.cross(p[:,1]-p[:,0],p[:,2]-p[:,0])*toward).sum(-1) < 0
            p[reverse] = p[reverse,::-1]
        self.faces.append((p,mat,self.reach))
        if floor:
            self.steps.append((p,floor))

    def wall(self,a,b,r,low,high,m=8):
        self.walls.append((a[0],a[2],b[0],b[2],r,low,high,m))

    def grip(self,a,b,n=(0,-1),kind=0,flags=1):
        self.holds.append((a,b,n,kind,flags,4 if kind==0 else .06))

    def solid(self,p,lo,hi):
        self.solids.append((np.asarray(p)[:,::2],lo,hi))

    def block(self,x,y,z,w,h,d,mat,hard=False,angle=0):
        s,c = math.sin(angle),math.cos(angle)
        u = np.array([c,0,s])*(w/2)
        v = np.array([-s,0,c])*(d/2)
        p = np.array([u+v,-u+v,-u-v,u-v])+[x,y,z]
        q = p+Y*h
        self.face(pairs(q,p),mat)
        self.face(q,mat,4 if hard else 0,True)
        self.face(p,mat)
        if hard:
            self.solid(p,y,y+h)

    def pole(self,a,b,r,mat,n=7):
        a,b = np.array(a),np.array(b)
        v = b-a
        v /= np.linalg.norm(v)
        u = np.cross(v,Y if abs(v[1])<.96 else [1,0,0])
        u /= np.linalg.norm(u)
        t = np.arange(n)*2*np.pi/n
        ring = r*(np.cos(t[:,None])*u+np.sin(t[:,None])*np.cross(v,u))
        self.face(pairs(a+ring,b+ring),mat)
        caps = np.stack((ring*0,ring,np.roll(ring,-1,0)),1)
        self.face(np.r_[caps+b,caps[:,::-1]+a],mat)

    def rail(self,p,q):
        self.pole(p,q,.035,IRON,8 if abs(p[1]-q[1])<.01 else 7)
        self.grip(p,q,(0,0),6,16)
        for k in range(math.ceil(np.linalg.norm(q-p)/.53)):
            n = math.ceil(np.linalg.norm(q-p)/.53)
            a,b = p+(q-p)*k/n,p+(q-p)*(k+1)/n
            self.wall(a,b,.035,min(a[1],b[1])-1.1,(a[1]+b[1])/2+.035,267)

    def bench(self,x,y,z):
        # Use the real town seat so ground_places offers the sit action.
        self.benches.append((x,y,z))
        self.wall([x-420/L.M,y,z],[x+420/L.M,y,z],110/L.M,y+150/L.M,y+205/L.M)
        for u in (-300/L.M,300/L.M):
            self.wall([x+u-.138,y,z],[x+u+.138,y,z],80/L.M,y,y+150/L.M)



def route(q,offset=0,up=0):
    x,z,y,dx,dz,w,k = L.road(q)
    return xyz(x-offset*dz,y+k*offset+up,z+offset*dx)


def runs(flag,least=2):
    """First and last row of each unbroken stretch."""
    ids = np.flatnonzero(np.diff(np.r_[False,flag,False])).reshape(-1,2)
    return [(i,j) for i,j in ids if j-i>=least]


def gates(q,side):
    """Metres along the road to the nearest place where a path meets it on this side."""
    best = np.full(len(q),99.)
    for t in A.trails().values():
        for i in np.flatnonzero(np.diff(t['tar'].astype(int))):
            at,_ = A.nearest(*t['p'][i:i+1].T)
            v = t['p'][i+(0 if not t['tar'][i] else 1)]
            x,z,y,dx,dz = L.road(at)[:5]
            if ((v[1]-z)*dx-(v[0]-x)*dz)[0]*side>0:
                # A path that comes in at a slant needs a longer opening.
                a,b = t['p'][max(0,i-3)],t['p'][min(len(t['p'])-1,i+4)]
                across = abs((b[1]-a[1])*dx-(b[0]-a[0])*dz)[0]/max(.1,math.hypot(*(b-a)))
                best = np.minimum(best,abs(q-at[0])*np.clip(across,.35,1.))
    return best


MARL = 'gravel',0x8fa3a8


def course_mesh(t):
    """The hill road: a narrow ribbon of old tar with a broken line down its middle, worn verges, no kerbs. Dry walls stand only where one could
    drive over the edge, white posts round the bends."""
    q = np.arange(L.START-4,L.LENGTH+.01,.8)
    p = route(q)
    x,z,y,dx,dz,w,k = L.road(q)
    left,right = A.edges(q)
    tight = nd_max(abs(L._bend[np.minimum(q.astype(int),len(L._bend)-1)]),25)
    mark = np.where(tight>.022,(q%6)<4,(q%9)<3)&(q>L.START+16)&(q<L.LENGTH-9)
    t.reach = 2300
    a,b = route(q,.05),route(q,-.05)
    for sign,width,mid in ((-1,right,b),(1,left,a)):
        edge = route(q,width*sign)
        t.face(strip(mid,edge),TAR,1)
        # The verge: a hand of tarry grit, then turf over the side of the bench.
        ragged = .55+.16*np.sin(q*.9)+.13*np.sin(q*.37+sign)
        out = route(q,(width+ragged)*sign,-.05)
        t.face(strip(edge,out),MARL,1)
        foot = out.copy()
        foot[:,1] = np.minimum(out[:,1]-.12,t.land(out[:,0],out[:,2])-.10)
        t.face(strip(out,foot)[:,::sign],('soil',0x7f8c95))
    n = mark[:-1]&mark[1:]
    t.face(strip(b,a)[~n],TAR,1)
    t.face(strip(b,a)[n],('paintline',0xd2dcdc),1)
    def low(sign,width,far):
        v = route(q,sign*(width+far))
        return t.land(v[:,0],v[:,2])-v[:,1]
    for sign,width in ((-1,right),(1,left)):
        gate = gates(q,sign)
        clear = (gate>1.7)&(q>L.START+22)&(q<L.LENGTH-3)
        fall = np.minimum(low(sign,width,9.),low(sign,width,6.)-1.5)
        outer = nd_max(L._bend[np.minimum(q.astype(int),len(L._bend)-1)]*-sign,9)   # + on the outside of a bend
        need = (fall<-4.4)&(low(sign,width,17.)<-7.6)
        need = grow(need,14)|((outer>.030)&(fall<-2.2))
        wall = grow(shrink(need,9),9)&clear
        for i,j in runs(wall,9):
            dry_wall(t,q[i:j],sign,(width+.86)[i:j])
        posts = ~grow(wall,3)&clear&((outer>.013)|(fall<-3.4))
        for i,j in runs(posts,6):
            for m in range(i+2,j,12):
                post(t,route(q[m],sign*(width[m]+.48)))
        # The rock of the cutting is held here and there by an old revetment.
        high = low(sign,width,3.4)
        cut = shrink(high>1.9,4)&clear&((q%170)<70)
        # (Never a short one: a few metres of wall in a bank are a riddle, not a wall.)
        for i,j in runs(cut,36):
            top = np.clip(nd.gaussian_filter1d(high[i:j],6,mode='nearest'),1.1,1.75)
            revet(t,q[i:j],sign,width[i:j],top*np.minimum(1,np.minimum(np.arange(j-i),np.arange(j-i)[::-1])/5.+.25))
    for at,side,half in L.BAYS:
        stop(t,at,side)
    signs(t)


def nd_max(a,n):
    from scipy.ndimage import maximum_filter1d
    return maximum_filter1d(a,n)


def grow(a,n):
    return nd_max(a.astype(np.uint8),2*n+1)>0


def shrink(a,n):
    return ~grow(~a,n)


def dry_wall(t,q,sign,off,high=.98):
    """Field stones without mortar: two leaning faces, a cope of stones on edge, a level collision."""
    old = t.reach
    mid = route(q,sign*off)
    tilt = np.gradient(mid[:,1])
    def lineat(o,up):
        v = route(q,sign*(off+o))
        v[:,1] = mid[:,1]+up
        return v
    lo,hi = lineat(-.30,-.5),lineat(.30,-.5)
    for arr in (lo,hi):
        arr[:,1] = np.minimum(arr[:,1],t.land(arr[:,0],arr[:,2])-.22)
    wave = .035*np.sin(q*1.7)+.03*np.sin(q*.61)
    a,b = lineat(-.19,high),lineat(.19,high)
    a[:,1] += wave
    b[:,1] += wave
    t.reach = 1500
    t.face(strip(lo,a)[:,::sign],DRY)
    t.face(strip(b,hi)[:,::sign],DRY)
    t.face(strip(a,b),DRY,4)
    for m,flip in ((0,1),(-1,-1)):
        t.face(np.array([lo[m],hi[m],b[m],a[m]])[::sign*flip],DRY)
    for j in range(len(q)-1):
        t.wall(mid[j],mid[j+1],.23,min(lo[j,1],hi[j,1],lo[j+1,1],hi[j+1,1]),(mid[j,1]+mid[j+1,1])/2+high+.13)
    # Cope stones, each its own size.
    t.reach = 170
    v,e = (a+b)/2,np.gradient((a+b)/2,axis=0)
    e /= np.linalg.norm(e,axis=1)[:,None]
    # Slabs set on edge, close together, all leaning the same way: their tops make one ragged, nearly level line.
    r = t.rng.uniform(.035,.095,int((q[-1]-q[0])/.07)+2)
    s = .06+np.cumsum(np.r_[r[0],r[:-1]+r[1:]+t.rng.uniform(.002,.012,len(r)-1)])
    keep = s<q[-1]-q[0]-.12
    s,r = s[keep],r[keep,None]
    c = np.stack([np.interp(s,q-q[0],v[:,m]) for m in range(3)],1)
    u = np.stack([np.interp(s,q-q[0],e[:,m]) for m in range(3)],1)
    n = np.cross(u,Y)
    n /= np.linalg.norm(n,axis=1)[:,None]
    swing = t.rng.normal(0,.07,(len(s),1))                    # none quite square to the wall
    u,n = u+n*swing,n-u*swing
    f = t.rng.uniform(.185,.245,(len(s),1))
    g = t.rng.uniform(.15,.245,(len(s),1))
    lean = u*t.rng.uniform(.030,.075,(len(s),1))
    base = np.stack((c-u*r-n*f,c+u*r-n*f,c+u*r+n*f,c-u*r+n*f),1)-Y*.03
    # Weathered: the shoulders are off, the crown is narrow.
    arris = np.stack((c-u*r*.94-n*f*.98+lean*.6,c+u*r*.94-n*f*.98+lean*.6,c+u*r*.94+n*f*.98+lean*.6,c-u*r*.94+n*f*.98+lean*.6),1)+Y*g[:,None]*.66
    top = np.stack((c-u*r*.62-n*f*.66+lean,c+u*r*.62-n*f*.66+lean,c+u*r*.62+n*f*.66+lean,c-u*r*.62+n*f*.66+lean),1)+Y*g[:,None]
    tint = t.rng.integers(len(COPE),size=len(s))
    for k,shade in enumerate(COPE):
        m = tint==k
        t.face(top[m],('cope',shade),up=True)
        for a,b in ((base,arris),(arris,top)):
            for j in range(4):
                t.face(np.stack((a[m,j],b[m,j],b[m,(j+1)%4],a[m,(j+1)%4]),1),('cope',shade))
    t.reach = old


def revet(t,q,sign,width,high):
    face = route(q,sign*(width+1.35))
    front = route(q,sign*(width+1.72))
    front[:,1] = face[:,1]+high
    rear = route(q,sign*(width+2.2))
    rear[:,1] = front[:,1]
    base = face-Y*.35
    base[:,1] = np.minimum(base[:,1],t.land(base[:,0],base[:,2])-.22)
    back = rear-Y*(high[:,None]+.6)
    t.reach = 900
    t.face(strip(base,front)[:,::sign],DRY)
    t.face(strip(front,rear),DRY,4)
    t.face(strip(rear,back)[:,::sign],DRY)
    for m,flip in ((0,1),(-1,-1)):
        t.face(np.array([base[m],back[m],rear[m],front[m]])[::sign*flip],DRY)
    for j in range(len(q)-1):
        t.wall((face[j]+front[j])/2,(face[j+1]+front[j+1])/2,.2,base[j,1],front[j:j+2,1].mean())


def stop(t,at,side):
    """A place to pull in: a seat of the town, a litter bin, a view."""
    t.reach = 260
    x,z,y,dx,dz,w,k = L.road(at)
    out = float(np.sum(L.bays(at)))+w/2
    for j in (-3.4,3.4):
        v = route(at+j,side*(out+.1))
        s = route(at+j,side*(out-.55))
        ground = float(route(at+j,side*(out-.55))[1])
        t.block(s[0],ground-.2,s[2],2.0,.22,.8,STONE,True)
        t.bench(s[0],ground+.02,s[2])
    v = route(at,side*(out-.4))
    t.pole(v-Y*.1,v+Y*.80,.25,('gloss',0x3c5b2e),12)
    t.pole(v+Y*.80,v+Y*.86,.28,DARK,12)
    t.wall(v+[0,0,-.05],v+[0,0,.05],.26,v[1],v[1]+.86,11)


def finger(t,v,ways,high=2.1):
    """An oak post with an arm for each way. ways: directions (dx, dz)."""
    x,y,z = v
    base = min(-.5,t.land(x,z)-y-.45)
    t.block(x,y+base,z,.13,high-base,.13,OAK)
    t.block(x,y+high,z,.15,.05,.15,OAK)
    t.wall(v-[.03,0,0],v+[.03,0,0],.075,y+base,y+high,10)
    for i,(a,b) in enumerate(ways):
        n = math.hypot(a,b)
        u = np.array([a/n,0,b/n])
        w = np.array([-u[2],0,u[0]])*.016
        c = v+Y*(high-.16-.19*i)
        shape = [(.08,-.075),(.66,-.075),(.77,0),(.66,.075),(.08,.075)]
        f = np.array([c+u*m+Y*h for m,h in shape])
        for s in (1,-1):
            g = f+w*s
            t.face(np.stack([np.broadcast_to(g[0],(3,3)),g[1:4],g[2:]],1)[:,::s],OAK)
        t.face(pairs(f-w,f+w),OAK)
        # Two rows of cut letters, filled in white: from any reading distance no more than strokes.
        for s in (1,-1):
            for row,up in ((.050,.022),(.044,-.030)):
                n0 = 9 if row==.050 else 6
                for m in range(n0):
                    o = c+u*(.13+m*.052)+Y*up+w*s*1.06
                    d = u*.016
                    t.face(np.array([o-d-Y*row*.5,o+d-Y*row*.5,o+d+Y*row*.5,o-d+Y*row*.5])[::s],WHITE)


def signs(t):
    """Where a path meets the road, and where two paths part."""
    t.reach = 160
    for name,w in A.trails().items():
        p,y = w['p'],w['y']
        for i in np.flatnonzero(np.diff(w['tar'].astype(int))):
            up = 1 if not w['tar'][i+1] else -1
            j = i+1 if up>0 else i
            m = int(np.clip(j+up*3,1,len(p)-2))
            d = (p[m+1]-p[m-1])*up
            n = np.array([-d[1],d[0]])/max(math.hypot(*d),.01)
            at = p[m]+n*(w['half'][m]+.75)
            finger(t,np.array([at[0],t.land(*at),at[1]]),[d])
    for name in ('spur','west','crag','coast'):
        w = A.trails()[name]
        i = int(np.flatnonzero(w['p'][:,1]>L.FOOT_Z+13)[0])
        d = w['p'][i+2]-w['p'][i]
        n = np.array([-d[1],d[0]])/math.hypot(*d)
        at = w['p'][i]+n*(w['half'][i]+.8)
        finger(t,np.array([at[0],t.land(*at),at[1]]),[d],2.3)
        kissing(t,w,i+4)


def kissing(t,w,i):
    """The field wall at the foot of a path: a gap with a swing gate, always open enough to run through."""
    p,d = w['p'][i],w['p'][i+2]-w['p'][i]
    d = d/math.hypot(*d)
    n = np.array([-d[1],d[0]])
    for s in (1,-1):
        c = p+n*s*1.35
        v = np.array([c[0],t.land(*c),c[1]])
        t.block(*(v-Y*.5),.34,1.85,.34,STONE)
        t.wall(v-[.03,0,0],v+[.03,0,0],.18,v[1]-.5,v[1]+1.35)
    # The gate itself is folded back against the outer post.
    c = p+n*1.52
    v = np.array([c[0],t.land(*c),c[1]])
    u = np.array([n[0]*.35+d[0]*.94,0,n[1]*.35+d[1]*.94])
    for h in (.28,.55,.82,1.1):
        t.pole(v+Y*h+u*.12,v+Y*h+u*1.15,.028,OAK,5)
    for m in (.12,.62,1.15):
        t.pole(v+Y*.2+u*m,v+Y*1.16+u*m,.034,OAK,5)
    t.pole(v+Y*.28+u*.12,v+Y*1.1+u*1.15,.026,OAK,5)
    t.wall(v+u*.1,v+u*1.15,.04,v[1],v[1]+1.15,10)


def post(t,v):
    x,y,z = v
    base = min(-.22,t.land(x,z)-y-.12)
    for a,b,m in ((base,.53,WHITE),(.53,.74,DARK),(.74,.86,WHITE)):
        t.block(x,y+a,z,.105,b-a,.105,m)
    for s in (-1,1):
        t.block(x+s*.062,y+.58,z,.02,.10,.06,AMBER)
    t.wall(v-[.03,0,0],v+[.03,0,0],.06,y+base,y+.86,264)


# ---- the ways on foot ------------------------------------------------------

def stairs(t):
    """Where a path is too steep for boots it is pitched: rough blocks set by hand, no two alike. The last climb from the car park is a proper stair."""
    for name,w in A.trails().items():
        p,y,half = w['p'],w['y'],w['half']
        for a,b in runs(w['steep'],3):
            flight(t,p[a:b],y[a:b],half[a:b]*(1. if name=='crest' else .86),name=='crest')


def flight(t,p,y,half,fine):
    if y[-1]<y[0]:
        p,y,half = p[::-1],y[::-1],half[::-1]
    s = np.r_[0,np.cumsum(np.hypot(*np.diff(p,axis=0).T))]
    y = np.maximum.accumulate(y)+np.arange(len(y))*1e-5
    n = max(1,math.ceil((y[-1]-y[0])/L.RISER))
    level = np.linspace(y[0],y[-1],n+1)
    at = np.interp(level,y,s)                               # where the way reaches each level
    # No tread shorter than a boot: the short ones borrow from their neighbours.
    for _ in range(60):
        d = np.diff(at)
        need = np.maximum(.30-d,0)
        if need.max()<.004:
            break
        at[1:-1] += .25*(np.r_[need,0][1:-1]*0+(need[:-1]-need[1:]))
    at = np.maximum.accumulate(at)
    c = np.stack([np.interp(at,s,p[:,m]) for m in (0,1)],1)
    f = np.stack([np.interp(at,s,np.gradient(p[:,m],s)) for m in (0,1)],1)
    f /= np.hypot(*f.T)[:,None]
    side = np.stack((-f[:,1],f[:,0]),1)
    w = np.interp(at,s,half)
    rng = t.rng
    jit = np.zeros((len(at),2)) if fine else rng.uniform(-.055,.055,(len(at),2))*np.minimum(1,np.gradient(at)/.5)[:,None]
    edge = np.zeros((len(at),2,3))
    for k,sg in enumerate((1,-1)):
        wide = w*(1 if fine else rng.uniform(.90,1.16,len(at)))
        v = c+side*(sg*wide)[:,None]+f*jit[:,k:k+1]
        edge[:,k] = xyz(v[:,0],0,v[:,1])
    t.reach = 650 if fine else 330
    tone = [('pitching',i) for i in (0xffffff,0xeef2f4,0xf6f8f8)] if fine else [('pitching',i) for i in (0xffffff,0xd4dade,0xe8ecec,0xc4ccd2)]
    pick = rng.integers(len(tone),size=n)
    l,r = edge[:,0],edge[:,1]
    up = level[1:]
    for m in range(len(tone)):
        i = np.flatnonzero(pick==m)
        if not len(i):
            continue
        h0,h1 = level[i][:,None],up[i][:,None]
        top = np.stack((l[i],l[i+1],r[i+1],r[i]),1)
        top[:,:,1] = h1
        t.face(top,tone[m],2)
        # front, then the two sides down into the ground
        a,b = l[i].copy(),r[i].copy()
        lo = np.stack((a,b),1)
        lo[:,:,1] = h0-.10
        t.face(np.stack((top[:,0],top[:,3],lo[:,1],lo[:,0]),1),tone[m])
        for sg,(j,k) in ((1,(0,1)),(-1,(3,2))):
            u,v = top[:,j].copy(),top[:,k].copy()
            g,h = u.copy(),v.copy()
            g[:,1] = np.minimum(u[:,1]-.36,t.land(u[:,0],u[:,2])-.12)
            h[:,1] = np.minimum(v[:,1]-.36,t.land(v[:,0],v[:,2])-.12)
            t.face(np.stack((u,g,h,v),1)[:,::sg],tone[m])
    end = np.stack((l[-1],r[-1]),0)
    back = np.stack((r[-1],l[-1],l[-1],r[-1]),0).copy()
    back[:2,1],back[2:,1] = level[-1],level[-1]-.4
    t.face([back],tone[0])
    if fine:
        # One iron rail on the open side, a post at every sixth step.
        ids = np.unique(np.r_[np.arange(0,n,6),n-1])
        v = r[ids]+(l[ids]-r[ids])*.06
        v[:,1] = up[ids]
        for a,b in zip(v,v[1:]):
            t.rail(a+Y*.92,b+Y*.92)
            t.pole(a+Y*.46,b+Y*.46,.017,IRON,6)
        for a in v:
            t.pole(a-Y*.3,a+Y*.92,.026,IRON,7)


# ---- the summit ------------------------------------------------------------

def outline(x0,z0,x1,z1,r,step=1.):
    """A rounded rectangle, anticlockwise from above (east, north), with its outward normals."""
    pts,ns = [],[]
    for cx,cz,a in ((x1-r,z1-r,0),(x0+r,z1-r,90),(x0+r,z0+r,180),(x1-r,z0+r,270)):
        for u in np.radians(np.linspace(a,a+90,max(3,int(r*1.57/step)+1))):
            pts.append((cx+r*np.cos(u),cz+r*np.sin(u)))
            ns.append((np.cos(u),np.sin(u)))
    pts,ns = np.array(pts),np.array(ns)
    out,nor = [],[]
    for i in range(len(pts)):
        a,b = pts[i],pts[(i+1)%len(pts)]
        n = max(1,int(np.hypot(*(b-a))/step))
        for k in range(n):
            out.append(a+(b-a)*k/n)
            m = ns[i]+(ns[(i+1)%len(pts)]-ns[i])*k/n
            nor.append(m/np.hypot(*m))
    return np.array(out),np.array(nor)


def summit(t):
    """The terrace: big flags on the levelled crest, a battered wall where the hill falls away, a parapet to lean on."""
    top = L.TOP
    p,n = outline(*L.TERRACE,L.CORNER)
    t.reach = 1300
    # Flags in bays between bands of setts, two rings of them round the tower.
    poly = g.Polygon(p)
    centre = g.Point(*L.TOWER)
    bands = g.union_all([centre.buffer(r+.24,48).difference(centre.buffer(r-.24,48)) for r in (13.1,16.9)]+
                        [g.box(a-.2,-40,a+.2,40) for a in np.arange(-22.5,46,9.)]+[g.box(-40,a-.2,60,a+.2) for a in np.arange(-21.,24,9.)])
    bands = g.union(g.difference(bands,centre.buffer(16.9,48)),centre.buffer(17.14,48).difference(centre.buffer(16.66,48)))
    bands = g.intersection(g.union(bands,centre.buffer(13.34,48).difference(centre.buffer(12.86,48))),poly)
    for shape,mat in ((g.difference(poly,bands),('yorkstone',0xa9adac)),(bands,('setts',0xb4b8b9))):
        tris = g.get_parts(g.constrained_delaunay_triangles(g.segmentize(shape,6)))
        x,z = g.get_coordinates(tris).reshape(-1,4,2)[:,:3].transpose(2,0,1)
        t.face(xyz(x,top,z),mat,2)
    q,m = np.r_[p,p[:1]],np.r_[n,n[:1]]
    ground = t.land(*(q+m*1.0).T)
    fall = top-ground
    doors = [w['p'][-1] for k,w in A.trails().items() if abs(w['y'][-1]-top)<.5]
    far = np.min([np.hypot(*(q-d).T) for d in doors],axis=0)
    wall = (fall>.45)&(far>1.9)
    def ring(off,y):
        v = q+m*np.reshape(off,(-1,1))
        return xyz(v[:,0],y,v[:,1])
    # The battered wall: from under the turf to the flags.
    foot = np.minimum(ground,top)-.7
    lo = ring(.12+.11*(top-foot),foot)
    hi = ring(.12,top)
    lip = ring(0.,top)
    big = 'limestone',0xaebcc2
    t.face(strip(lo,hi),big)
    t.face(strip(lip,hi),big,2)
    # Parapet.
    b0,b1 = ring(-.42,top),ring(.12,top)
    # One comes up here to look down: a kerb of stone to put a foot on, and railings one sees through.
    c0,c1 = ring(-.38,top+.30),ring(.08,top+.30)
    e0,e1 = ring(-.45,top+.30),ring(.15,top+.30)
    f0,f1 = ring(-.43,top+.42),ring(.13,top+.42)
    on = wall[:-1]&wall[1:]
    for a,b in ((c0,b0),(b1,c1)):
        t.face(strip(a,b)[on],big)
    for a,b in ((e0,c0),(c1,e1),(f0,e0),(e1,f1)):
        t.face(strip(a,b)[on],LIME)
    t.face(strip(f0,f1)[on][:,::-1],LIME,4)
    for i,j in runs(on,1):
        for k,s in ((i,-1),(j,1)):
            t.face(np.array([b0[k],b1[k],c1[k],c0[k]])[::s],big)
            t.face(np.array([e0[k],e1[k],f1[k],f0[k]])[::s],LIME)
    mid = ring(-.05,top)
    for i in range(len(q)-1):
        if on[i]:
            a,b = mid[i]-[0,top,0]+Y*top,mid[i+1]-[0,top,0]+Y*top
            t.pole(a+Y*1.09,b+Y*1.09,.030,IRON,8)
            for y in (.60,.76,.92):
                t.pole(a+Y*y,b+Y*y,.011,IRON,5)
            n = max(1,round(np.linalg.norm(b-a)/1.5))
            for k in range(n+(not on[(i+1)%len(on)])):
                c = a+(b-a)*k/n
                t.pole(c+Y*.40,c+Y*1.10,.024,IRON,7)
                t.block(c[0],top+.42,c[2],.13,.02,.13,IRON)
            # Wall and parapet are one body: no slit between the two for anybody to drop into.
            t.wall(mid[i],mid[i+1],.36,min(foot[i],foot[i+1]) if fall[i]>1. else top-.2,top+1.10)
    # Where the rock stands higher than the flags there is only a course of blocks at its foot.
    # The oldest thing up here: the beacon's iron basket on its mound.
    t.reach = 420
    x,z = L.MOUND
    v = np.array([x,L.MOUND_TOP,z])
    for k,(r,h) in enumerate(((1.25,.32),(.95,.30),(.66,.30))):
        t.pole(v+Y*(.30*k-.35*(k==0)),v+Y*(.30*k+h),r,STONE,8)
    t.wall(v-[.3,0,0],v+[.3,0,0],.9,v[1]-.2,v[1]+.9)
    a = v+Y*.9
    t.pole(a,a+Y*3.6,.085,('oak',0x38506a),8)
    for h in (1.2,1.6,2.0,2.4,2.8):
        t.pole(a+Y*h-[.19,0,0],a+Y*h+[.19,0,0],.022,IRON,6)
    c = a+Y*3.6
    for h,r in ((0.,.22),(.34,.33),(.72,.42)):
        u = np.linspace(0,2*np.pi,13)
        for i in range(12):
            t.pole(c+[r*np.cos(u[i]),h,r*np.sin(u[i])],c+[r*np.cos(u[i+1]),h,r*np.sin(u[i+1])],.02,IRON,5)
    for u in np.arange(12)*np.pi/6:
        d = np.array([np.cos(u),0,np.sin(u)])
        t.pole(c+d*.22,c+d*.42+Y*.74,.016,IRON,5)
    # Four seats along the southern wall.
    for x in (-9.,11.,20.,29.):
        t.bench(x,top,L.TERRACE[1]+1.5)


def lawn(t,x0,z0,x1,z1,y,r=1.6):
    """A bed of turf behind a kerb one can sit on or step over."""
    p,n = outline(x0,z0,x1,z1,r,.8)
    q,m = np.r_[p,p[:1]],np.r_[n,n[:1]]
    def ring(off,up):
        v = q+m*off
        return xyz(v[:,0],y+up,v[:,1])
    stone = 'limestone',0xb4c3ca
    out,lip,back = ring(0.,-.02),ring(0.,.34),ring(-.34,.34)
    t.face(strip(out,lip),stone)
    t.face(strip(lip,back),stone,4,True)
    # Turf, a little higher in the middle.
    inner = g.Polygon((p-n*.34))
    tris = g.get_parts(g.constrained_delaunay_triangles(g.segmentize(inner,1.6)))
    grid = [g.Point(a,b) for a in np.arange(x0+1.2,x1-1,1.7) for b in np.arange(z0+1.2,z1-1,1.7)]
    pts = np.r_[g.get_coordinates(g.segmentize(inner,1.6).exterior)[:-1],[(k.x,k.y) for k in grid if inner.buffer(-.7).contains(k)]]
    tris = [k for k in g.get_parts(g.delaunay_triangles(g.MultiPoint(pts))) if inner.buffer(.01).contains(k.centroid)]
    c = g.get_coordinates(tris).reshape(-1,4,2)[:,:3]
    deep = np.array([[inner.exterior.distance(g.Point(*b)) for b in a] for a in c])
    t.face(xyz(c[...,0],y+.30+.34*np.clip(deep/3.,0,1)**.8,c[...,1]),('grass',0xffffff),3)
    hull = outline(x0,z0,x1,z1,r,4.)[0]
    hull = hull[np.linspace(0,len(hull),8,endpoint=False).astype(int)]
    t.solid(xyz(hull[:,0],np.full(8,y),hull[:,1]),y-.2,y+.33)


def terrace(t):
    """What makes one stay up there: flowers round the tower, two lawns, a tea garden above the town, lamps for the evening, a table that names the hills."""
    top = L.TOP
    r = random.Random(1904)
    def put(name,x,z,deg=0.,reach=150.,y=top,tint=0xffffffff):
        a = math.radians(deg)                                       # the way its front looks: 0 north, 90 to the sea
        t.parked.append((name,(x,y,z),(math.sin(a),math.cos(a)),tint,reach))
    x,z = L.TOWER
    ways = [180.,90.,math.degrees(math.atan2(-20.6-x,17.9-z))%360,262.]        # the door, the cable car, the crest, the west path
    for k in range(20):
        a = k*18.+9
        if min(abs((a-w+180)%360-180) for w in ways) < 15:
            continue
        b = math.radians(a)
        put('greens_council_bed_sm',x+15.*math.sin(b),z+15.*math.cos(b),a)
    for a in (166.,194.):
        b = math.radians(a)
        put('yard97_urn_1',x+12.4*math.sin(b),z+12.4*math.cos(b),a,110.)
    t.reach = 700
    lawn(t,19.6,9.6,29.4,20.4,top)
    lawn(t,32.,9.6,39.,17.6,top)
    up = top+.52
    for a,b in ((22.6,17.2),(26.6,12.6),(35.6,14.)):
        put('greens_young_tree',a,b,r.uniform(0,360),240.,up)
    for a,b in ((21.4,12.),(24.4,14.6),(27.4,17.6),(25.,18.8),(34.,12.),(37.4,15.6),(33.6,15.8)):
        put('greens_daisy_tuft',a,b,r.uniform(0,360),80.,up-.02)
    for a,b,c in ((23.,8.4,180.),(26.2,8.4,180.),(35.4,8.4,180.),(18.4,15.,270.),(30.7,17.4,90.)):
        put('yard97_memorial_seat_1',a,b,c,160.)
    # The tea garden: the hut, and tables under parasols with the town at one's feet.
    put('yard97_tea_hut_0',15.6,-12.8,180.,300.)
    for j,(b,xs) in enumerate(((-17.4,(9.4,14.2,19.0,23.8)),(-21.6,(7.2,12.0,16.8,21.6,26.4)))):
        for i,a in enumerate(xs):
            put('parasol',a,b,0.,240.)
            for s in (-1,1):
                put('cafe',a+s*1.02,b+r.uniform(-.12,.12),r.uniform(-7,7)+(180 if s>0 else 0),160.)
    for a,b in ((5.4,-13.8),(11.6,-13.4),(20.,-13.4),(26.6,-13.2)):
        put('planter',a,b,0.)
    for a,b in ((6.2,-19.4),(28.4,-20.6),(11.,-12.4),(30.6,6.6),(-13.,-14.),(-10.,21.4),(17.4,21.2)):
        put('yard97_litter_1',a,b,r.uniform(0,360),110.)
    for a,b,c in ((-9.,21.8,0.),(-4.4,22.2,0.),(4.4,22.2,0.),(9.,21.8,0.)):        # the view inland
        put('yard97_memorial_seat_1',a,b,c,160.)
    t.reach = 420
    for a,b in ((-6.,-12.6),(4.2,-12.6),(28.6,-13.4),(17.8,6.4),(30.7,20.6),(41.6,12.6),(-16.4,-6.6),(-16.8,14.2),(-1.,21.6),(14.,20.2),(43.,-9.),(4.6,-24.6)):
        lamp(t,a,top,b)
    # The table of the hills: a drum of granite, a bronze plate with a line to every summit and town one can see from here.
    a = np.array([-8.4,top,-20.6])
    t.pole(a,a+Y*.10,1.42,STONE,24)
    t.pole(a+Y*.10,a+Y*.94,.86,('granite',0x9aa4a6),24)
    t.pole(a+Y*.94,a+Y*1.02,1.02,STONE,24)
    t.pole(a+Y*1.02,a+Y*1.05,.90,('copper',0x6f93b8),32)
    t.pole(a+Y*1.05,a+Y*1.09,.10,('copper',0x9fc4dc),12)
    for k in range(24):
        c = math.radians(k*15.)
        d = np.array([math.sin(c),0,math.cos(c)])
        t.pole(a+Y*1.052+d*(.30 if k%3 else .14),a+Y*1.052+d*(.80 if k%6 else .87),.007 if k%6 else .014,('copper',0x9fc4dc),4)
    t.wall(a-[.02,0,0],a+[.02,0,0],1.0,top-.2,top+1.05)


def car_park(t):
    t.reach = 1500
    x,z,u,v = L.PARK
    y = L.PARK_UP
    p,n = outline(-L.PARK_HALF[0],-L.PARK_HALF[1],*L.PARK_HALF,2.5)
    def world(a):
        return np.stack((x+a[...,0]*u-a[...,1]*v,z+a[...,0]*v+a[...,1]*u),-1)
    flat = g.Polygon(p)
    # The throat to the road.
    end = route(L.LENGTH-np.array([0.,6.]))[:,[0,2]]
    tris = g.get_parts(g.constrained_delaunay_triangles(g.segmentize(flat,5)))
    a = world(g.get_coordinates(tris).reshape(-1,4,2)[:,:3])
    t.face(xyz(a[...,0],y,a[...,1]),TAR,1)
    q = np.r_[p,p[:1]]
    m = np.r_[n,n[:1]]
    e0,e1 = world(q),world(q+m*.7)
    gap = np.hypot(*(e0-end[0]).T)<5.6
    lay = ~gap[:-1]|~gap[1:]
    a,b = xyz(e0[:,0],y,e0[:,1]),xyz(e1[:,0],y-.05,e1[:,1])
    c = b.copy()
    c[:,1] = np.minimum(b[:,1]-.15,t.land(b[:,0],b[:,2])-.1)
    t.face(strip(a,b)[lay],MARL,1)
    t.face(strip(c,b)[lay],('soil',0x7f8c95))
    # A wall on the falling side.
    far = world(q+m*7.)
    fall = t.land(far[:,0],far[:,1])-y
    doors = np.array([A.trails()['crest']['p'][0],A.trails()['tarn']['p'][0]])
    d = np.min([np.hypot(*(e0-k).T) for k in doors],axis=0)
    need = (fall<-2.)&(d>2.)&(np.hypot(*(e0-end[0]).T)>7.)
    for i,j in runs(need,4):
        yard_wall(t,world(q[i:j]+m[i:j]*.95),y)
    # Bays along both sides, a stand for the bus at the far end.
    t.reach = 300
    for s in (-1,1):
        for k in range(10):
            a = np.array([[-11.5+k*2.6,s*9.6],[-11.5+k*2.6,s*5.]])
            w = np.array([[.05,0]])
            r = world(np.r_[a-w,(a+w)[::-1]])
            t.face([xyz(r[:,0],y+.012,r[:,1])],WHITE,up=True)


def fleet(t):
    """Who has driven up today: a fine day's car park, two bays in three taken, the ice-cream van, the tea hut and its bins, three motorcycles."""
    r = random.Random(1997)
    x,z,u,v = L.PARK
    def put(name,a,b,fa,fb,turn=0.,reach=400.):
        c,s = math.cos(math.radians(turn)),math.sin(math.radians(turn))
        fa,fb = fa*c-fb*s,fa*s+fb*c
        t.parked.append((name,(x+a*u-b*v,L.PARK_UP,z+a*v+b*u),(fa*u-fb*v,fa*v+fb*u),cars.colour(r,name) if name in cars.MODELS else 0xffffffff,reach))
    kinds = ['hatch90','saloon','estate','hatch80','saloon','hatch90','estate','van_small','hatch80','saloon','hatch90','estate']
    r.shuffle(kinds)
    empty = {(-1,1),(-1,6),(1,0),(1,4),(1,7),(-1,8)}
    for s in (-1,1):
        for k in range(9):
            if (s,k) in empty:
                continue
            nose = s if r.random()<.72 else -s
            put(kinds.pop(),-10.2+2.6*k+r.uniform(-.14,.14),s*(7.28+r.uniform(-.18,.12)),0.,nose,r.uniform(-1.6,1.6))
    for k in range(3):
        put('motorcycle',10.05+.95*k,-7.9+r.uniform(-.1,.1),0.,1.,9+r.uniform(-4,4),190.)
    put('ice_van',15.1,-6.2,0.,1.,1.,480.)
    put('yard97_tea_hut_0',15.6,6.5,-1.,0.,0.,300.)
    put('yard97_drum_bin_0',14.4,4.2,-1.,0.,0.,60.)
    put('yard97_drum_bin_0',13.9,-2.7,-1.,0.,20.,60.)


def yard_wall(t,p,y):
    """dry_wall for a line on the plan at one level."""
    s = np.r_[0,np.cumsum(np.hypot(*np.diff(p,axis=0).T))]
    f = np.gradient(p,axis=0)
    f /= np.hypot(*f.T)[:,None]
    n = np.stack((-f[:,1],f[:,0]),1)
    def lineat(o,up):
        v = p+n*o
        return xyz(v[:,0],y+up,v[:,1])
    lo,hi = lineat(-.30,-.5),lineat(.30,-.5)
    for a in (lo,hi):
        a[:,1] = np.minimum(a[:,1],t.land(a[:,0],a[:,2])-.22)
    a,b = lineat(-.19,1.),lineat(.19,1.)
    t.face(strip(lo,a),DRY)
    t.face(strip(b,hi),DRY)
    t.face(strip(a,b),DRY,4)
    for m,fl in ((0,1),(-1,-1)):
        t.face(np.array([lo[m],hi[m],b[m],a[m]])[::fl],DRY)
    for j in range(len(p)-1):
        t.wall([p[j,0],y,p[j,1]],[p[j+1,0],y,p[j+1,1]],.23,min(lo[j,1],hi[j,1]),y+1.)


def foot():
    z = L.FOOT_Z
    south = float(L.metres(*L.ROAD_FOOT)[1])
    pieces = []
    for a,b in L.STUBS:
        left,right = (np.array([a,b])-262)*L.B
        pieces.append(g.box(left,south-6,right,z))
    x = float(L.metres(*L.ROAD_FOOT)[0])
    pieces += [g.box(pieces[0].bounds[0],z-3.5,pieces[-1].bounds[2],z+3.5),
               g.box(x-3,z,x+3,z+15)]
    return g.intersection(g.buffer(g.buffer(g.union_all(pieces),4.3),-4.3),
                          g.box(-620,south,580,z+8))


def paving(t,poly,mat,rise=0.):
    from shapely import constrained_delaunay_triangles as triangles
    # Short chords across the seams into town.
    south = L.SOUTH
    lines = np.r_[south+np.arange(0,22,1.5),L.FOOT_Z+10]
    for a,b in zip(lines,lines[1:]):
        rings = g.intersection(poly,g.box(-620,a,560,b))
        tris = g.get_parts(triangles(g.segmentize(rings,1.18 if a<south+6 else 5)))
        if not len(tris):
            continue
        x,z = g.get_coordinates(tris).reshape(-1,4,2)[:,:3,:].transpose(2,0,1)
        y = t.street(x,z)
        t.face(xyz(x,y+rise,z),mat,1)


def lamp(t,x,y,z):
    a = np.array([x,y,z])
    for lo,hi,r,mat in ((-.32,.6,.128,IRON),(.6,4.69,.071,IRON),(4.69,4.78,.26,IRON),
                        (4.78,5.15,.206,('lamp',0xaddaff)),(5.15,5.25,.29,DARK),(5.25,5.38,.18,IRON)):
        t.pole(a+Y*lo,a+Y*hi,r,mat,8)
    t.wall(a-[.04,0,0],a+[.04,0,0],.082,y-.35,y+4.82,267)
    t.lights.append((x,y+4.83,z,10.,1.,.72,.36,1.13))


def junctions(t):
    p = foot()
    z = L.FOOT_Z
    t.reach = 750
    paving(t,p,TAR)
    path = g.difference(g.box(-538,z-5.44,512,z-3.5),p)
    paving(t,path,'paving',.11)
    for part in g.get_parts(path):
        a,b = np.array(g.segmentize(part.exterior,4).xy)
        v = xyz(a,t.street(a,b)+.11,b)
        t.face(strip(v,v-Y*.31),STONE)
    for a,b in L.STUBS:
        x = ((a+b)*.5-262)*L.B
        for r in (0,.34):
            for dx in np.arange(.4,(b-a)*L.B/2-.27,1.02):
                t.block(x-dx,t.street(x-dx,z-4.5-r)+.006,z-4.5-r,.59,.016,.15,WHITE)
    for x in np.arange(-532,512,34):
        if not g.contains_xy(p,x,z-5.19):
            lamp(t,x,t.street(x,z-5.19)+.1,z-5.19)
    for q in np.arange(L.START+14,L.START+100,30):
        x,y,z = route(q,-L.road(q)[5]/2-1.4)
        lamp(t,x,t.land(x,z),z)


def water(t):
    """The becks and the tarn."""
    for x,z,y,half,under in A.becks():
        t.reach = 420
        f = np.stack((np.gradient(x),np.gradient(z)),1)
        f /= np.hypot(*f.T)[:,None]
        n = xyz(-f[:,1],0,f[:,0])
        v = xyz(x,y,z)
        w = half[:,None]*n
        t.face(strip(v-w,v+w),('water',0x9f9872),up=True)
        for s in (-1,1):
            a = v+s*w
            t.face(strip(a,a+s*n*.7-Y*.30),('water',0x9f9872),up=True)
        t.reach = 330
        for i,j in runs(under,2):
            for k,s in ((i,-1),(j-1,1)):
                culvert(t,v[k],f[k]*s,half[k])
        # Stones the water has rolled down and left.
        t.reach = 190
        for k in np.flatnonzero(t.rng.random(len(x))<.62):
            if under[max(0,k-2):k+3].any():
                continue
            s = t.rng.choice([-1,1])
            c = v[k]+n[k]*s*(half[k]*t.rng.uniform(.3,1.25))
            boulder(t,c,t.rng.uniform(.12,.42))
        falls = np.flatnonzero(np.diff(y)<-.62)
        for k in falls[::2]:
            boulder(t,v[k]+n[k]*half[k]*1.1,t.rng.uniform(.4,.75))
            boulder(t,v[k]-n[k]*half[k]*1.1,t.rng.uniform(.4,.75))
    # The tarn's level plane runs into its own banks.
    t.reach = 700
    a = np.linspace(0,2*np.pi,97)
    cx,cz,rx,rz = A.TARN
    r = np.ones(97)
    for _ in range(30):
        r += np.clip(1.10-A.tarn(cx+rx*r*np.cos(a),cz+rz*r*np.sin(a)),-.1,.1)
    ring = xyz(cx+rx*r*np.cos(a),A.WATER,cz+rz*r*np.sin(a))
    t.face(np.stack((np.broadcast_to([cx,A.WATER,cz],ring[1:].shape),ring[:-1],ring[1:]),1),('water',0x8a7a5e),up=True)
    rng = np.random.default_rng(410)
    blades = []
    for u in rng.uniform(0,2*np.pi,150):
        if np.sin(3*u+1)<-.25:
            continue
        i = int(u/(2*np.pi)*96)
        c = ring[i]+(ring[i+1]-ring[i])*rng.random()
        xx,zz = rng.normal([c[0],c[2]],[.55,.55],(17,2)).T
        for p0,q0,y in zip(xx,zz,t.land(xx,zz)):
            if abs(y-A.WATER)>.30:
                continue
            p = np.array([p0,y-.085,q0])
            d = np.array([rng.uniform(-.13,.13),rng.uniform(.43,1.19),rng.uniform(-.12,.12)])
            for k in range(2):
                off = np.array([.021,0,.013]) if k else np.array([-.013,0,.021])
                blades.append((p-off,p+off,p+d))
    t.reach = 210
    t.face(blades,('leaves',0x418197))


def boulder(t,c,r,mat=None):
    """A rounded block sunk by a third into the ground."""
    rng = t.rng
    n = 7
    a = np.arange(n)*2*np.pi/n+rng.random()
    y = float(t.land(c[0],c[2]))
    rad = r*rng.uniform(.8,1.15,(3,n))
    rows = [xyz(c[0]+rad[k]*f*np.cos(a),y+h*r,c[2]+rad[k]*f*np.sin(a)) for k,(f,h) in enumerate(((1.,-.55),(.98,.12),(.60,.52)))]
    mat = mat or ('dolerite',int(rng.choice([0xf4f4f4,0xd8dcde,0xffffff])))
    for u,v in zip(rows,rows[1:]):
        t.face(pairs(v,u),mat)
    top = rows[-1].mean(0)+Y*.05*r
    t.face(np.stack((np.broadcast_to(top,(n,3)),rows[-1],np.roll(rows[-1],-1,0)),1),mat,3 if r>.35 else 0,True)
    if r>.55:
        t.solid(rows[1],y-.4*r,y+.5*r)


def block_of_rock(t,x,z,r):
    """What has come off a crag: angular, no two alike, sunk by a third, standing and walked on as it looks."""
    from scipy.spatial import ConvexHull
    rng = t.rng
    n = 30
    k = np.arange(n)+.5
    phi,tilt = np.pi*(1+5**.5)*k,np.arccos(1-2*k/n)
    d = np.stack((np.cos(phi)*np.sin(tilt),np.cos(tilt),np.sin(phi)*np.sin(tilt)),1)+rng.normal(0,.13,(n,3))
    d /= (abs(d)**5).sum(1)[:,None]**.2                      # between a ball and a chest
    p = d*rng.uniform(.80,1.04,(n,1))*np.array((1.,rng.uniform(.50,.82),rng.uniform(.62,.95)))*r*.92
    a,b,c = rng.uniform(0,2*np.pi),*rng.normal(0,.22,2)
    for i,j,w in ((0,1,b),(1,2,c),(0,2,a)):
        u,v = p[:,i].copy(),p[:,j].copy()
        p[:,i],p[:,j] = u*math.cos(w)-v*math.sin(w),u*math.sin(w)+v*math.cos(w)
    hull = ConvexHull(p)
    soil = t.land(x+p[hull.vertices,0],z+p[hull.vertices,2])
    p = p+[x,soil.min()-p[:,1].min()-.34*r*rng.uniform(.8,1.3),z]
    tri = p[hull.simplices]
    if r>.3:                                                  # the arrises are knocked off
        w = rng.uniform(.10,.26,(len(tri),1,1))
        worn = (tri*(1-w)+tri.mean(1,keepdims=True)*w).reshape(-1,3)
        skin = ConvexHull(worn)
        tri,out = worn[skin.simplices],skin.equations[:,:3]
    else:
        out = hull.equations[:,:3]
    mat = 'dolerite',int(rng.choice([0xffffff,0xe0e6ea,0xf0f2f2,0xccd4da]))
    flat = (out[:,1]>.72)&(r>.42)
    t.face(tri[~flat],mat,toward=out[~flat])
    if flat.any():
        t.face(tri[flat],mat,3,True)
    if r<.42:
        return
    lo,hi = soil.min()-.15,p[:,1].max()-.10
    edges = np.unique(np.sort(hull.simplices[:,[0,1,1,2,2,0]].reshape(-1,2),1),axis=0)
    cuts = np.linspace(lo,hi,4 if r>.9 else 3)
    for u,v in zip(cuts,cuts[1:]):
        e = p[edges]
        # As wide as the block is at the top of the slice: nobody is stopped before the stone.
        h = v if v<hi else (u+v)/2
        on = (e[:,0,1]-h)*(e[:,1,1]-h)<0
        if on.sum()<3:
            continue
        s = (h-e[on,0,1])/(e[on,1,1]-e[on,0,1])
        q = e[on,0]+(e[on,1]-e[on,0])*s[:,None]
        q = q[ConvexHull(q[:,::2]).vertices]
        while len(q)>8:                                       # eight corners are all a solid has
            w = np.hypot(*(np.roll(q,-1,0)-q)[:,::2].T)
            q = np.delete(q,int(w.argmin()),0)
        t.solid(q,u,v)


def culvert(t,p,f,half):
    """A stone arch in the side of the road. f: horizontal direction out of the bank."""
    r = half+.42
    u = np.array([-f[1],0,f[0]])
    n = np.array([f[0],0,f[1]])
    a = np.linspace(0,np.pi,15)
    ring = lambda k: p+(np.cos(a)*k)[:,None]*u+(np.sin(a)*k*.86-.22)[:,None]*Y
    i,o = ring(r),ring(r+.34)
    for off,s in ((n*.16,1),(-n*.16,-1)):
        t.face(strip(i+off,o+off),LIME,toward=n*s)
    t.face(strip(o+n*.16,o-n*.16),STONE)
    t.face(strip(i-n*.16,i+n*.16),STONE)
    # Spandrels up to the verge.
    h = max(float(t.land(p[0]-f[0]*1.6,p[2]-f[1]*1.6))-p[1]+.15,(r+.34)*.86+.05)
    wide = r+1.5
    top = lambda x: p+u*x+Y*h
    for m in range(len(a)-1):
        q = np.array([o[m],o[m+1],top((r+.34)*np.cos(a[m+1])),top((r+.34)*np.cos(a[m]))])
        t.face([q+n*.1],DRY,toward=n)
        t.face([q-n*.1],DRY,toward=-n)
    for s in (1,-1):
        e = o[0] if s>0 else o[-1]
        q = np.array([e,e+u*s*(wide-r-.34),top(s*wide),top(s*(r+.34))])
        q[0,1],q[1,1] = p[1]-.6,p[1]-.6
        t.face([q+n*.1],DRY,toward=n)
        t.face([q-n*.1],DRY,toward=-n)
    c0,c1 = top(wide),top(-wide)
    for c,k in ((c0,1),(c1,-1)):
        d0 = c-Y*(h+.6)
        t.face([np.array([d0+n*.1,d0-n*.1,c-n*.1,c+n*.1])],DRY,toward=u*k)
    t.face([[c0-n*.14,c1-n*.14,c1+n*.14,c0+n*.14]],STONE,up=True)
    t.wall(p-u*wide,p-u*r,.18,p[1]-.5,p[1]+h)
    t.wall(p+u*r,p+u*wide,.18,p[1]-.5,p[1]+h)
    # Darkness in the pipe.
    d = ring(r+.02)-n*.10
    t.face(np.stack((np.broadcast_to(p-n*.10-Y*.22,d[1:].shape),d[:-1],d[1:]),1),('soot',0x0a0a0a))


ROUTES = (6,17,29)


def column(t,poly,bottom,top,mat,lean=0.,worn=0.,head=0.):
    """worn: how far the weather has rounded its head back from the edge; head: how much higher that stands at the back."""
    top,crown = top-(.55*worn if worn else 0),top
    a = xyz(poly[:,0],bottom,poly[:,1])
    b = xyz(poly[:,0],top,poly[:,1])
    # The exposed nose leans between bedding planes. Keep the joint
    # vertices fixed and fit the collision in slices within 3 cm.
    b[1:3,2] += lean
    n = max(1,math.ceil(abs(lean)/.055))
    # The notches between two noses are too narrow for a body: the collision is flush there.
    flush = np.array([[0,0,-.32],[0,0,0],[0,0,0],[0,0,-.32],[0,0,0],[0,0,0]])
    for k in range(n):
        t.solid(flush+a+(b-a)*((k+.5)/n),bottom+(top-bottom)*k/n,bottom+(top-bottom)*(k+1)/n)
    c = b
    if worn:
        # Not a cut block: the front of the head slopes back, each corner by its own.
        c = b.copy()
        inward = b.mean(0)-b
        inward /= np.linalg.norm(inward,axis=1)[:,None]
        c[:4] += inward[:4]*(worn*t.rng.uniform(.7,1.3,(4,1)))
        c[:4,2] += worn*.5
        c[:,1] = crown
        t.solid((flush+b)*.5+c*.5,top,crown)
        t.face(strip(np.vstack((c,c[:1])),np.vstack((b,b[:1]))),mat)
    t.face(np.stack([np.broadcast_to(c.mean(0),c.shape),c,np.roll(c,-1,0)],1),mat,3)
    # Break the tall faces along horizontal joints. Only the front and back
    # are exposed. End joints are stitched to the next column below.
    for i in (0,1,2,4):
        j = (i+1)%len(a)
        rows = max(1,math.ceil((top-bottom)/1.65))
        p,q = np.linspace(a[i],b[i],rows+1),np.linspace(a[j],b[j],rows+1)
        t.face(strip(q,p),mat)


def crag(t):
    t.reach = 1050
    rng = t.rng
    l,r = A.CRAG
    edges = np.r_[0,np.cumsum(rng.uniform(1.05,2.6,37))]
    edges = l+(r-l)*edges/edges[-1]
    # Keep the climbs broad enough for both hands and a pull-up.
    for k in ROUTES:
        edges[k+1] = max(edges[k+1],edges[k]+2.08)
    previous = None
    # Whole groups of columns have lost their heads, others a joint or two: no battlement stands along the brow.
    lost = np.zeros(len(edges)-1)
    i = 0
    while i<len(lost):
        k = int(rng.integers(1,5))
        lost[i:i+k] = rng.choice([0,0,.35,.9,1.6,2.7])
        i += k
    lost[[i for i in range(len(lost)) if min(abs(i-k) for k in ROUTES)<=1]] = 0
    for i,(a,b) in enumerate(zip(edges,edges[1:])):
        x = (a+b)/2
        y = float(A.crag_top(x))
        tall = float(A.shaft(x))
        # Eroded joints in a sill dipping east. The chimney is the missing
        # nose of one column between two longer teeth.
        lip = float(A.cliff(x))+rng.uniform(-.88,.81)
        turf = float(t.land(x,lip+3.3))                 # their heads end at the turf behind them
        high = turf-.12+rng.uniform(-.55,.22)+.20*math.cos(i*.58)-lost[i]*min(1,tall/30)
        if i%21 in (4,5):
            high -= 4.05*min(1,tall/30)
            lip += .62
        if i==ROUTES[2]:
            lip += 1.35
        if i in ROUTES:
            high = turf+.10
        mid = high-(21.9 if i in ROUTES else 19.6+3.2*np.sin(i/6)+rng.uniform(-2,2))*min(1,tall/40)
        shelf = min(abs(i-k) for k in ROUTES)<=1
        toe = lip-(1.58 if shelf else .14+.96*math.sin(i*.44)**2)
        low = min(y-tall-2,float(t.land(x,toe-1.))-2)
        mat = 'column',int(rng.choice([0xffffff,0xdfe3e6,0xccd2d6,0xf0f4f8,0xe4e8ee,0xd6d2cc]))
        rear = (float(A.cliff(a))+8.,float(A.cliff(b))+8.)
        def ring(z):
            return np.array([[a,z+.42],[a+.32,z],[b-.32,z],[b,z+.42],[b,rear[1]],[a,rear[0]]])
        column(t,ring(toe),low,mid,mat,0.,0. if shelf or toe>lip-.5 else rng.uniform(.15,.40))
        lean = 0. if shelf else rng.uniform(-.65,.26)
        worn = 0. if shelf else rng.uniform(.22,.62)
        column(t,ring(lip),mid,high,mat,lean,worn)
        if toe<lip-.66 and not shelf and i%3:
            for j in range(9):
                v = [a+.33+(b-a-.66)*(j%3)/2,mid,lip-.21-.15*(j//3)]
                t.pole(v,np.array(v)+[.08*math.sin(j*4),rng.uniform(.17,.44),-.12],
                       .017,('leaves',0x567e78),4)
        # Exposed returns where successive hexagons differ in depth or height.
        left = (low,mid,high-.55*worn,toe+.42,lip+.42)
        def seam(x,u,v,back):
            def depth(col,h):
                if not col or h<col[0] or h>col[2]:
                    return back
                return col[3 if h<col[1] else 4]
            ls = sorted(set((list(u[:3]) if u else [])+(list(v[:3]) if v else [])))
            for p,q in zip(ls,ls[1:]):
                z0,z1 = depth(u,(p+q)/2),depth(v,(p+q)/2)
                if abs(z0-z1)>.00001:
                    t.face([[x,p,z0],[x,q,z0],[x,q,z1],[x,p,z1]],mat)
        seam(a,previous,left,rear[0])
        previous = left
        if i==len(edges)-2:
            seam(b,left,None,rear[1])
        t.grip([a+.32+worn*.7,high,lip+lean+worn*.9],[b-.32-worn*.7,high,lip+lean+worn*.9])
        if not shelf:
            continue
        t.grip([a+.32,mid,toe],[b-.32,mid,toe])
        if i not in ROUTES:
            continue
        rank = ROUTES.index(i)
        # A rake of pale seams, a wandering fracture and the chimney.
        for k,(base,top,z) in enumerate(((y-43,mid,toe),(mid,high,lip))):
            steps = math.ceil((top-base-1.89)/(.18,.212,.243)[rank])
            w = (.96,.78,.60)[rank]
            for j,h in enumerate(np.linspace(base+1.89,top,steps+1)[:-1]):
                cx = x+(.04,.16,.21)[rank]*math.sin(j*(.17,.26,.41)[rank])
                t.grip([cx-w/2,h,z-.07],[cx+w/2,h,z-.07],flags=34)
                t.block(cx,h-.055,z-.035,w,.055,.07,LIME if j%6==0 else STONE)
        for j in range(15):
            d = np.array([math.cos(j*2.4),math.sin(j*2.4)])*(.036*math.sqrt(j+1))
            p = np.array([x+.53+d[0],mid,lip-.37+d[1]])
            o = p+[d[0],rng.uniform(.12,.26),d[1]]
            t.pole(p,o,.009,('leaves',0x547548),4)
            t.pole(o,o+Y*.041,.03,('flowers',0x9a76be),6)
        t.pole([x-.48,mid+.26,lip],[x-.48,mid+.26,lip-.16],.032,'rust')
        t.pole([x-.48,mid+.20,lip-.16],[x-.48,mid+.32,lip-.16],.017,'rust')
    # Detached, fractured column heads in the scree below the traversing path.
    t.reach = 360
    scattered = []
    for x,z in rng.uniform((l-14,-86),(r+16,-30),(420,2)):
        r = rng.uniform(.19,1.16) if len(scattered)>45 else rng.uniform(.75,2.1)
        if z+r>A.cliff(x)-5.5:
            continue
        if any((x-u)**2+(z-v)**2 < (r+w+.02)**2 for u,v,w in scattered):
            continue
        theta = np.arange(6)*np.pi/3
        if np.ptp(t.land(x+r*np.cos(theta),z+r*np.sin(theta)))>r*1.45:
            continue
        scattered.append((x,z,r))
        block_of_rock(t,x,z,r)
    # On every scree lie loose stones of all sizes, the great ones far down where they rolled to, with company.
    cover = A.vegetation(A.heights())[0]
    i,j = np.nonzero(cover==A.SCREE)
    x,z = A.X[i,0],A.Z[0,j]
    dry = (A.beck(A.X,A.Z)[0][i,j]>5)&(A.tarn(A.X,A.Z)[i,j]>1.5)&(z>L.SOUTH+30)
    low = np.clip((A.nd.maximum_filter(A.heights(),25)[i,j]-A.heights()[i,j])/14,0,1)       # how far under the top of its slope
    lot = A.noise(np.random.default_rng(77),cover.shape,7)[i,j]
    p = dry*(.25+low)*np.exp(1.1*lot)
    pick = rng.choice(len(x),min(1500,len(x)),replace=False,p=p/p.sum())
    far,trail = np.array(scattered),A.path_distance()[i,j]
    t.reach = 210
    for k in pick:
        r = .09*(1-rng.random())**-.62*(.7+.8*low[k])
        a,b = x[k]+rng.uniform(-.6,.6),z[k]+rng.uniform(-.6,.6)
        if r>.62 or np.any(np.hypot(far[:,0]-a,far[:,1]-b)<far[:,2]+r+.03) or trail[k]<1.5+r:
            continue
        block_of_rock(t,a,b,r) if r>.2 else boulder(t,np.array([a,0,b]),r)


def fence(t):
    """The estate's march wall with a deer fence on it: stone to the hip, oak posts and wire above. It ends where the cliffs do its work."""
    t.reach = 420
    p = A.march()
    f = np.gradient(p,axis=0)
    f /= np.hypot(*f.T)[:,None]
    n = np.stack((-f[:,1],f[:,0]),1)
    y = t.land(*p.T)
    def lineat(o,up):
        q = p+n*o
        return xyz(q[:,0],y+up,q[:,1])
    lo,hi,c,d = lineat(-.31,-.6),lineat(.31,-.6),lineat(-.2,1.12),lineat(.2,1.12)
    t.face(strip(lo,c),DRY)
    t.face(strip(d,hi),DRY)
    t.face(strip(c,d),DRY,4)
    t.reach = 230
    for i in range(0,len(p),2):
        w = np.array([p[i,0],y[i]+1.0,p[i,1]])
        t.block(*w,.11,2.05,.11,OAK)
    for h in (1.45,1.8,2.2,2.6,3.0):
        w = xyz(p[::2,0],y[::2]+h,p[::2,1])
        o = xyz(n[::2,0],0,n[::2,1])*.012
        for s,e in ((o,Y*.012),):
            t.face(strip(w-e,w+e),IRON)
            t.face(strip(w+e,w-e),IRON)
    for i in range(len(p)-1):
        t.wall([p[i,0],0,p[i,1]],[p[i+1,0],0,p[i+1,1]],.22,min(y[i],y[i+1])-.4,max(y[i],y[i+1])+4.3,10)


def build(h):
    t = Works(h)
    for fn in (course_mesh,car_park,fleet,stairs,summit,terrace,junctions,water,crag,fence):
        n = sum(len(f[0]) for f in t.faces)
        fn(t)
        print(fn.__name__,sum(len(f[0]) for f in t.faces)-n,'triangles')
    return t
