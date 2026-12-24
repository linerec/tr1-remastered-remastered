"""Contact-preserving re-time for an actor's existing entrance, cycle and stop."""
from rig import *
from dataclasses import dataclass
import re

def ease(t,a,b):
    u=np.clip((t-a)/(b-a),0.,1.)
    return u*u*(3.-2.*u)
def coords(p,m):return np.array([p, *fk(p,m)[[3,6,10,13,14]]])
def times(t,keys):
    return np.interp(t,*np.array(keys).T)
def curve(keys):
    a=np.array(keys)
    return PchipInterpolator(a[:,0],a[:,1:])
def ik(p,m,k,target,pole,amount=1):
    """Two links, fixed lengths, nearest reachable endpoint; pole is a direction."""
    if amount<=0:return
    j=fk(p,m)
    a,b,c=j[k:k+3]
    u,v=B[k+1],B[k+2]
    v1,v2=norm(u),norm(v)
    d=target-a
    n=unit(d)
    plane=unit(pole-np.dot(n,pole)*n)
    dist=np.clip(norm(d),abs(v1-v2)+.005,v1+v2-.0006)
    along=(v1**2-v2**2+dist**2)/(2*dist)
    at=along*n+np.sqrt(max(0,v1**2-along**2))*plane
    ma=around(b-a,at)@m[k]
    mb=around(c-b,n*dist-at)@m[k+1]
    m[k:k+2]=blend(m[k:k+2],np.array([ma,mb]),amount)
def flatten(t,u):
    return t*(1-u)+np.mean(t)*u
@dataclass(frozen=True)
class Gait:
    # Relative time, shoulder arc, knee lift, lateral sway and look-ahead
    start:float=1.22
    cruise:float=1.04
    brake:float=1.10
    arm:float=.80
    knee:float=.88
    sway:float=.87
    anticipation:float=.46

def travel(header,name):
    a=re.search('k'+name+r'\[\] = \{([^}]+)\}',header)
    return np.array([int(k) for k in re.findall('[0-9]+',a[1])])*.1/434
def mark(pos,angle):
    return V(pos[0],0,pos[1]),yaw(angle)
class Walk:
    def __init__(self,src,anchors,turns,style,lead=None):
        self.style=style
        h=(src/'src/lara_walk.h').read_text()
        self.d0,self.d1=travel(h,'In'),travel(h,'Out')
        self.loops=turns+132/432
        self.len=self.d0[-1]+self.d1[-1]+self.loops*610.4/434
        u=np.vstack(anchors)
        t=np.r_[0,np.cumsum(norm(np.diff(u,axis=0),axis=1))]
        path=CubicSpline(t,u,bc_type=((1,unit(u[1]-u[0])),(1,unit(u[-1]-u[-2]))))
        table=path(np.linspace(0,t[-1],2400))
        self.dist=np.r_[0,np.cumsum(norm(np.diff(table,axis=0),axis=1))]
        self.sp=CubicSpline(self.dist,table)
        self.scale=self.dist[-1]/self.len
        self.mid=1.2*self.loops
        self.end=1.2+self.mid+(len(self.d1)-1)/120
        # Integrate the pace envelope once so splicing two source clips
        # does not introduce a time derivative kink at either seam.
        x=np.linspace(0,self.end,800)
        y=style.cruise+(style.start-style.cruise)*(1-ease(x,0,1.65))+(style.brake-style.cruise)*ease(x,self.end-1.3,self.end)
        self.time=np.r_[0,np.cumsum((y[1:]+y[:-1])*.5*np.diff(x))]
        self.n=round(self.time[-1]*30)
        self.time*=self.n/(30*self.time[-1])
        self.t=np.interp(np.arange(self.n+1)/30,self.time,x)
        self.frame=[self.source(u) for u in self.t]
        self.base=np.array([a[0] for a in self.frame])
        self.angle=np.unwrap(np.radians([a[1] for a in self.frame]))*180/np.pi
        self.angle=gaussian_filter1d(self.angle,3,mode='nearest')
        self.root=np.array([a[2] for a in self.frame])
        self.rot=np.array([a[3] for a in self.frame])
        self.contacts=[]
        self.lead=lead
        self.solve()
    def source(self,t):
        if t<1.2:
            name='walk_in';f=t*120;d=np.interp(f,np.arange(len(self.d0)),self.d0)
        elif t<1.2+self.mid:
            name='stride';f=(336+(t-1.2)*360)%432;d=self.d0[-1]+(t-1.2)*610.4/(434*1.2)
        else:
            name='walk_out';f=(t-1.2-self.mid)*120;d=self.len-self.d1[-1]+np.interp(f,np.arange(len(self.d1)),self.d1)
        n=len(bank['stage.'+name])
        i=min(n-1,int(f));u=f-i
        p,a=decoded(name,i)
        r,b=decoded(name,(i+1)%n if name=='stride' else min(i+1,n-1))
        P=p+u*(r-p); m=blend(a,b,u)
        pos=self.sp(d*self.scale); dx,dz=self.sp(d*self.scale,1)
        return V(pos[0],0,pos[1]),np.degrees(np.arctan2(dx,dz)),P,m
    def solve(self):
        style=self.style
        n=len(self.frame)
        # Original rotations already contain the actor's counter-swing.
        # Smooth quantisation noise before solving contacts, never afterwards.
        root=gaussian_filter1d(self.root,.78,axis=0,mode='nearest')
        self.root=root.copy()
        old=self.rot.copy()
        for k in range(15):
            self.rot[:,k]=R.from_matrix(gaussian_filter1d(old[:,k],.8,axis=0,mode='nearest')).as_matrix()
        for i in range(n):
            a=self.angle[i]
            pre=self.angle[min(n-1,i+int(30*style.anticipation))]
            v=np.clip(pre-a,-21,21)
            p,m=self.root[i],self.rot[i]
            p[0]*=style.sway
            p[1]=1+(p[1]-1)*.83-.004
            m[7]=yaw(-.18*v)@m[7]
            m[14]=yaw(.6*v)@pitch(5*(1-ease(i,0,55))+2.5*ease(i,n-52,n-10))@m[14]
            if self.lead is not None:
                m[14]=yaw(self.lead[i])@m[14]
            for k in (8,11):
                # Damp fore/aft pendulum on a sleepy approach.
                f=fk(p,m)[k+2]-fk(p,m)[k]
                angle=np.degrees(np.arctan2(f[2],-f[1]))-3
                m[k:k+3]=pitch(angle*(1-style.arm))@m[k:k+3]
            self.root[i]=self.base[i]+yaw(a)@p
            self.rot[i]=yaw(a)@m
        # Project stance into world space once. During a turn even the
        # ankle orientation must be held, or the sole pivots on the carpet.
        self.locked={}
        for k in [3,6]:
            J=np.array([fk(p,m)[k] for p,m in zip(self.root,self.rot)])
            on=J[:,1]<.144
            for l,r in edges(on):
                if r-l<4:continue
                med=(l+r-1)//2
                D=J[l:r]
                anchor=D[len(D)//2].copy();anchor[1]=.129
                if r==n or l==0:
                    anchor=J[0 if l==0 else -1].copy();anchor[1]=.129
                self.contacts.append((l,r,k,anchor))
                Q=self.rot[med,k]
                # Keep the toe slightly out on the trailing leg.
                angle=np.degrees(np.arctan2(Q[0,2],Q[2,2]))
                flat=yaw(angle)
                for i in range(max(0,l-5),min(n,r+5)):
                    weight=ease(i,l-6,l+1)*(1-ease(i,r-2,r+5))
                    m=self.rot[i];p=self.root[i]
                    j=fk(p,m)
                    at=j[k]+weight*(anchor-j[k])
                    if k==3 or k==6:
                        loaded=norm(at-j[k-2])
                        maxreach=norm(B[k-1])+norm(B[k])-.0025
                        if loaded>maxreach:p[1]-=min(.037,(loaded-maxreach)*1.1)
                    self.locked[i,k]=at
                    m[k]=blend(m[k],flat,weight)
        for i,(p,m) in enumerate(zip(self.root,self.rot)):
            for k in (3,6):
                j=fk(p,m)
                q=j[k].copy()
                at=self.locked.get((i,k))
                if at is None:
                    q[1]=.13+(q[1]-.13)*style.knee
                    at=q
                side=1 if k==6 else -1
                pole=yaw(self.angle[i])@V(side*.14,0,1)
                # Keep the source twist, solve the knee once using the final hips.
                ik(p,m,k-2,at,pole)
    def measure(self):
        print('frames',self.n,'seconds',self.n/30,'m',self.dist[-1],'scale',self.scale)
        for a,b,k,v in sorted(self.contacts):
            err=[]
            for i in range(a+2,b-2):
                p,m=self.root[i],self.rot[i]
                Y=yaw(self.angle[i])
                pos=np.round((self.base[i]+V(-44.829,8.848,17.880))*434)/434-V(-44.829,8.848,17.880)
                w=pos+Y@approx(Y.T@(p-self.base[i]),Y.T@m)[k]
                err.append(norm(v-w)*1000)
            print(k,a,b,'drift(mm)',round(max(err or [0]),2),'anchor',v)
def edges(on):
    return np.where(np.diff(np.r_[False,on,False]))[0].reshape(-1,2)
