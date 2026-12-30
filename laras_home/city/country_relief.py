"""The far country's shape: valleys cut by water, ranges lifted behind them. country_relief.py FOLDER_WITH_CITY.TRC makes art/country_relief.npz
anew (ten minutes; only when the hill or the town's rim has changed); load() reads it.
Two nets: 48 km at 48 m, then 16 km at 10 m round the town and its hill. Metres of the file `far` (x east, z north)."""
import sys, time, numpy as np, numba as nb
from pathlib import Path
from scipy import ndimage as nd
import fit_far as F, beacon_land as A, beacon_line as L
B=1024/434; SEA=-5.9; CX,CZ=262*B,760*B
smooth=lambda t: np.clip(t,0,1)**2*(3-2*np.clip(t,0,1))
bell=lambda t: np.exp(-t*t)

@nb.njit(fastmath=True)
def flood(h,base,rec,order):
    """Priority flood from the base cells: every cell gets the way its water leaves by, also out of hollows. order: outlets first."""
    n,m=h.shape; N=n*m; done=np.zeros(N,np.uint8); hk=np.empty(N*2,np.float64); hi=np.empty(N*2,np.int64); size=0; f=h.ravel(); b=base.ravel(); top=0
    def_=0
    for i in range(N):
        if b[i]:
            done[i]=1; rec[i]=i; k=size; size+=1; hk[k]=f[i]; hi[k]=i
            while k>0:
                p=(k-1)>>1
                if hk[p]<=hk[k]: break
                a=hk[p]; hk[p]=hk[k]; hk[k]=a; c=hi[p]; hi[p]=hi[k]; hi[k]=c; k=p
    level=np.empty(N)
    while size:
        key=hk[0]; i=hi[0]; size-=1; hk[0]=hk[size]; hi[0]=hi[size]; k=0
        while True:
            c=2*k+1
            if c>=size: break
            if c+1<size and hk[c+1]<hk[c]: c+=1
            if hk[k]<=hk[c]: break
            a=hk[c]; hk[c]=hk[k]; hk[k]=a; q=hi[c]; hi[c]=hi[k]; hi[k]=q; k=c
        order[top]=i; top+=1; level[i]=key; x=i//m; y=i%m
        for dx in range(-1,2):
            for dy in range(-1,2):
                u=x+dx; v=y+dy
                if (dx==0 and dy==0) or u<0 or v<0 or u>=n or v>=m: continue
                j=u*m+v
                if done[j]: continue
                done[j]=1; rec[j]=i; k=size; size+=1; hk[k]=max(f[j],key+1e-4); hi[k]=j
                while k>0:
                    p=(k-1)>>1
                    if hk[p]<=hk[k]: break
                    a=hk[p]; hk[p]=hk[k]; hk[k]=a; c=hi[p]; hi[p]=hi[k]; hi[k]=c; k=p
    # Where the ground itself falls to a neighbour, the steepest way is the water's.
    for i in range(N):
        if b[i]: continue
        x=i//m; y=i%m; best=0.; at=rec[i]
        for dx in range(-1,2):
            for dy in range(-1,2):
                u=x+dx; v=y+dy
                if (dx==0 and dy==0) or u<0 or v<0 or u>=n or v>=m: continue
                j=u*m+v; s=(level[i]-level[j])/((dx*dx+dy*dy)**.5)
                if s>best: best=s; at=j
        rec[i]=at
    return top

@nb.njit(fastmath=True)
def carve(h,base,rec,order,area,up,K,m_,dt,step,hold):
    """Implicit stream power (n=1): dh/dt = up - K A^m S. order: outlets first."""
    n,m=h.shape; f=h.ravel(); b=base.ravel(); a=area.ravel(); k=K.ravel(); u=up.ravel(); keep=hold.ravel()
    a[:]=step*step
    for t in range(len(order)-1,-1,-1):
        i=order[t]
        if not b[i]: a[rec[i]]+=a[i]
    for t in range(len(order)):
        i=order[t]
        if b[i] or keep[i]>=1: continue
        j=rec[i]; d=step*(1. if (i//m==j//m or i%m==j%m) else 1.41421356)
        c=k[i]*dt*a[i]**m_/d
        new=(f[i]+u[i]*dt+c*min(f[j],f[i]+u[i]*dt))/(1+c)
        f[i]+= (new-f[i])*(1-keep[i])

def noise(rng,shape,w):
    a=nd.gaussian_filter(rng.standard_normal(shape),w,mode='wrap'); return a/a.std()

def coast(z):
    """East edge of the land in metres: the headlands of the old chart."""
    return F.coast(z/B)*B

def river(x): return F.river(x/B)*B

def lift(x,z,rng,s):
    """How fast the ground rises: the low farm country round the estuary, the moors behind it, the high range on the skyline."""
    d=np.hypot(x-200,(z-900)*.92)
    w=noise(rng,x.shape,900/s)*.20+noise(rng,x.shape,2600/s)*.16
    low=.42+.26*smooth((d-900)/2600)
    moor=1.0*smooth((d*(1+w)-3300)/2500)
    range_=1.7*smooth((d*(1+w*.8)-8200)/4200)*(1-.75*smooth((d-17500)/6000))
    # a long whaleback in the north-west, a lone round top in the west, a blunt shoulder in the south-west: marks to steer by
    top=1.1*bell(((x+4700)*.8+(z-5200)*.6)/2100)*bell(((x+4700)*.6-(z-5200)*.8)/900)+1.3*bell(np.hypot(x+6900,z-900)/1050)+.9*bell(np.hypot(x+5200,z+3300)/1300)
    vale=1-.70*bell((z-river(np.minimum(x,0)))/(560+.13*np.maximum(-x,0)))*smooth((2600-x)/600)
    return (low+moor+range_+top)*vale*(1+.35*w)

def channel(x): return (8+np.clip(-x/B/540,0,1)*33)*B

def run(h,x,z,s,steps,dt,K0,D,seed,hold,tell,out):
    """out: how far the land reached before the sea took its edge."""
    rng=np.random.default_rng(seed); n=h.shape; sea=x>coast(z)+out; wet=(x<0)&(abs(z-river(np.minimum(x,0)))<np.maximum(channel(x)*.8,s*.8))
    base=(sea|wet)&(hold<.5); base[0]=base[-1]=True; base[:,0]=base[:,-1]=True
    up=lift(x,z,rng,s)*1e-3; K=K0*np.exp(.38*noise(rng,n,420/s)+.25*noise(rng,n,1500/s))
    rec=np.empty(h.size,np.int64); order=np.empty(h.size,np.int64); area=np.empty(n); free=1-hold
    h[base&(sea|wet)]=SEA
    for t in range(steps):
        flood(h,base,rec,order); carve(h,base,rec,order,area,up,K,.46,dt,s,hold)
        k=max(1,int(np.ceil(4*D*dt/(s*s)/.8)))
        for _ in range(k): h+=np.where(base,0,D*dt/k*nd.laplace(h,mode='nearest')/(s*s)*free)
        if t%20==0 or t==steps-1: print(tell,t,'top',h.max().round(),'mean',h[~base].mean().round(1),flush=True)
    return h,area,sea,wet

def town_and_hill(x,z,S):
    """What is already there: (height, how firmly it holds). The town, its hill with the hill's own flanks, the grounds of Home."""
    import addcar
    sec=addcar.load(S+'/city.trc')[2]; H=np.frombuffer(sec[b'HGHT'],'<i2').reshape(2049,2049)[:1025,:1025]/434.
    d=np.hypot(np.maximum(np.maximum(-x,x-512*B),0),np.maximum(np.maximum(-1512-z,z-1024*B),0))
    t=nd.map_coordinates(H,[np.clip(x/B*2,0,1024),np.clip(z/B*2,0,1024)],order=1)
    e=F.estate(x/B,np.minimum(z,0)/B); t=np.where(z<0,t+(e-t)*smooth(-z/110),t)
    own=A.survey(np.clip(x-CX,-890,750),np.clip(z-CZ,-1000,890),1); a=smooth((z-CZ-L.SOUTH)/90)
    t=t+(own-t)*a; reach=np.where(z>512*B,520.,340.)
    return t,1-smooth(d/reach)

FILE=Path(__file__).parent/'art/country_relief.npz'

def load():
    """-> {near, wide: heights in metres, [x][z]; near_at, wide_at: corner x, z and step; near_area: how much land sends its water through a cell, m2}"""
    d=np.load(FILE); o={k:d[k] for k in ('near_at','wide_at')}
    for k in ('near','wide'): o[k]=(np.cumsum(np.cumsum(d[k],axis=1),axis=0)/50.-60).astype('f4')
    o['near_area']=np.exp2(d['near_area']/8.)-1; return o

def keep(nets,area):
    o={}
    for k,(h,x0,z0,s) in nets.items():
        q=np.rint((h.astype(float)+60)*50).astype(np.int64); assert 0<q.min() and q.max()<65535
        o[k]=np.diff(np.diff(q,axis=0,prepend=0),axis=1,prepend=0).astype(np.int32); o[k+'_at']=np.array([x0,z0,s],float)
    np.savez_compressed(FILE,near_area=np.rint(np.log2(area.astype(float)+1)*8).astype('u1'),**o)

if __name__=='__main__':
    t0=time.time(); src=sys.argv[1]; nets={}; big=np.random.default_rng(1997)
    s=48.; n=1024; x=np.arange(n)*s-24576-3000; z=np.arange(n)*s-24576+1500; x,z=np.meshgrid(x,z,indexing='ij')
    h=20+8*noise(big,x.shape,12)+3*noise(big,x.shape,3); T,hold=town_and_hill(x,z,src); h+=(T-h)*hold
    h,area,_,_=run(h,x,z,s,200,1.6e4,2.1e-4,.20,5,hold,'wide',420.)
    nets['wide']=h,x[0,0],z[0,0],s; print('wide',round(time.time()-t0),'s, quantiles',np.percentile(h[x<coast(z)],[5,25,50,75,95,99,100]).round())
    # The near net: the same water, finer. The coast is cut where the sea stands now, through the land that lay further out.
    S=10.; N=1600; X=np.arange(N)*S-10400.; Z=np.arange(N)*S-6200.; X,Z=np.meshgrid(X,Z,indexing='ij')
    q=nd.map_coordinates(h,[(X-x[0,0])/s,(Z-z[0,0])/s],order=3)+1.2*noise(big,X.shape,14)+.5*noise(big,X.shape,4)
    T,hold=town_and_hill(X,Z,src); e=np.minimum(np.minimum(X-X[0,0],X[-1,0]-X),np.minimum(Z-Z[0,0],Z[0,-1]-Z)); hold=np.maximum(hold,1-smooth(e/900)); T=np.where(e<900,q,T)
    q+=(T-q)*hold; q,area,_,_=run(q,X,Z,S,26,1.6e4,2.1e-4,.20,6,hold,'near',420.)
    nets['near']=q,X[0,0],Z[0,0],S; keep(nets,area); print('near',round(time.time()-t0),'s, quantiles',np.percentile(q[X<coast(Z)],[5,25,50,75,95,99,100]).round())
