"""The country round Kingsmere laid out by people: villages, lanes, fields, hedges, woods. (metres of the file `far`)
Rules after photographs from English hills: lanes go from village to village along the easy ground; the land between them is cut into fields of two to eight
hectares with nearly straight sides that meet in T's; every field has its own colour; hedges are dark lines with trees at odd distances; woods keep to steep
ground and to streams, or are whole fields; above the last wall lies the open moor."""
import sys, math, time, numpy as np
from scipy import ndimage as nd
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import dijkstra
from scipy.spatial import cKDTree
import shapely as g
from shapely.ops import polygonize, unary_union
from PIL import Image, ImageDraw
import country_relief as R
B=R.B; SIDE=4096; CELL=3.; X0,Z0=-8600.,-4300.
smooth=R.smooth
PASTURE,HAY,CEREAL,SOIL,MOOR,WOOD=range(6)
KIND=np.array([.25,.50,.75,1.,0.,.25])
EXITS=[(0,150*B,1),(0,215*B,1),(0,310.5*B,1),(0,407.5*B,1)]                 # the town's roads at its west edge

class Land:
    def __init__(s,d):
        s.h=d['near'].astype(float); s.x0,s.z0,s.s=d['near_at']; s.area=d['near_area']
        gx,gz=np.gradient(nd.gaussian_filter(s.h,1.5),s.s); s.slope=np.hypot(gx,gz)
        s.rough=R.noise(np.random.default_rng(3),s.h.shape,22)
    def at(s,f,x,z,order=1):
        x,z=np.broadcast_arrays(np.asarray(x,float),np.asarray(z,float))
        return nd.map_coordinates(f,[(x.ravel()-s.x0)/s.s,(z.ravel()-s.z0)/s.s],order=order,mode='nearest').reshape(x.shape)
    def height(s,x,z): return s.at(s.h,x,z)

def town(x,z,m=0.): return (x>-m)&(x<512*B+m)&(z>-1512-m)&(z<1024*B+m)
def dry(x,z,m=0.):
    river=(x<0)&(abs(z-R.river(np.minimum(x,0)))<R.channel(x)*1.25+m)
    return (x<R.coast(z)-m)&~river

def wander(p):
    """No line of the country is ruled: everything drawn passes through this slow bend."""
    x,z=p[...,0],p[...,1]
    a=5.5*np.sin(x/97+z/171+1.3)+3.5*np.sin(x/43-z/61+.4); b=5.5*np.sin(z/89-x/203+2.1)+3.5*np.sin(z/47+x/67+3.)
    k=smooth(np.maximum(np.maximum(-x,x-512*B),np.maximum(-1512-z,z-1024*B))/60)      # none at the seam with the town
    return np.stack((x+a*k,z+b*k),-1)

def sites(L,rng):
    """Villages in the valleys near water, farms on the easy ground between."""
    n=9000; x=rng.uniform(X0+300,R.coast(0)+1500,n*3); z=rng.uniform(Z0+300,Z0+SIDE*CELL-300,n*3); ok=dry(x,z,150)&~town(x,z,420); x,z=x[ok],z[ok]
    h=L.height(x,z); s=L.at(L.slope,x,z); wet=L.at(nd.maximum_filter(np.log10(L.area+1),25),x,z)
    score=-abs(h-45)/70-s*9+.8*np.clip(wet-5.2,0,1.4)+rng.normal(0,.25,len(x))-2.*(h>170)-3*(h<4)
    def pick(score,gap,most,taken):
        out=list(taken); new=[]
        for i in np.argsort(-score):
            if len(new)>=most: break
            if score[i]<-3: break
            if all((x[i]-a)**2+(z[i]-b)**2>gap*gap for a,b in out): out.append((x[i],z[i])); new.append((x[i],z[i]))
        return new
    v=pick(score,1500,26,[]); f=pick(-s*7-abs(h-80)/130+rng.normal(0,.5,len(x))-3.*(h>190)-3*(h<3),430,150,v)
    return np.array(v),np.array(f)

def lanes(L,villages,farms):
    """Every road is the cheapest way to the net that is there already: along the slope, seldom over the river, gladly on an old road."""
    s=24.; n=int(SIDE*CELL/s); i,j=np.meshgrid(np.arange(n),np.arange(n),indexing='ij'); x,z=X0+(i+.5)*s,Z0+(j+.5)*s
    h=L.height(x,z); land=(x<R.coast(z)-45)&~town(x,z,-1.); river=~dry(x,z,8)&land; steep=L.at(L.slope,x,z)
    base=1+(steep/.10)**2+2.5*(h>170)*np.clip((h-170)/60,0,3)+6*(h<1.5)+26*river; base=np.where(land,base,1e5); num=np.arange(n*n).reshape(n,n)
    steps=[(1,0),(0,1),(1,1),(1,-1),(2,1),(1,2),(2,-1),(1,-2)]; made=np.zeros((n,n),bool); ways=[]
    def graph(old=.32):
        c=np.where(made,base*old,base); a,b,w=[],[],[]
        for di,dj in steps:
            p=num[max(0,-di):n-max(0,di),max(0,-dj):n-max(0,dj)]; q=num[max(0,di):n+min(0,di) if di<0 else n,max(0,dj):n+min(0,dj) if dj<0 else n]
            p=num[:n-di,(0 if dj>=0 else -dj):(n-dj if dj>=0 else n)]; q=num[di:,(dj if dj>=0 else 0):(n if dj>=0 else n+dj)]
            l=math.hypot(di,dj)*s; climb=abs(h.ravel()[p.ravel()]-h.ravel()[q.ravel()])/l
            a.append(p.ravel()); b.append(q.ravel()); w.append(l*(c.ravel()[p.ravel()]+c.ravel()[q.ravel()])/2*(1+(climb/.075)**2))
        return coo_matrix((np.concatenate(w),(np.concatenate(a),np.concatenate(b))),(n*n,n*n)).tocsr()
    cell=lambda p: num[int(np.clip((p[0]-X0)//s,0,n-1)),int(np.clip((p[1]-Z0)//s,0,n-1))]
    def lay(target,sources,rank,old=.32):
        d,pre,_=dijkstra(graph(old),directed=False,indices=np.unique(sources),return_predecessors=True,min_only=True); out=[]
        for t in np.atleast_1d(target):
            if not np.isfinite(d[t]) or d[t]>3e5: continue
            path=[t]
            while pre[path[-1]]>=0: path.append(pre[path[-1]])
            path=np.array(path); a,b=path//n,path%n; made[a,b]=True; out.append((rank,np.stack((X0+(a+.5)*s,Z0+(b+.5)*s),1)))
        return out
    ends=[cell(p) for p in EXITS]; far=[cell(p) for p in ((X0+30,R.river(np.array(X0))-900),(X0+30,3900.),(X0+30,-2600.),(-3600.,Z0+30),(-5200.,Z0+SIDE*CELL-40),(-1500.,Z0+SIDE*CELL-40),(900.,Z0+SIDE*CELL-40))]
    for e,t in zip((ends[1],ends[2],ends[0],ends[0],ends[3],ends[3],ends[3]),far): ways+=lay(t,[e],2)
    order=np.argsort(np.hypot(villages[:,0],villages[:,1]-900))
    for v in villages[order]: ways+=lay(cell(v),np.flatnonzero(made.ravel()),1)
    tree=cKDTree(villages)
    for k,v in enumerate(villages):                                               # and a second way out, to a neighbour
        for q in tree.query(v,5)[1][1:]:
            if q>k: ways+=lay(cell(villages[q]),[cell(v)],1,1.15)
    for k in range(0,len(farms),12): ways+=lay([cell(f) for f in farms[k:k+12]],np.flatnonzero(made.ravel()),0)
    tree=cKDTree(farms)
    for k in range(0,len(farms),3):                                               # field tracks from farm to farm: they shut the net
        for q in tree.query(farms[k],4)[1][1:4:2]: ways+=lay(cell(farms[q]),[cell(farms[k])],0,1.3)
    return ways

def round_off(p,k=3):
    for _ in range(k):
        if len(p)<3: return p
        q=np.empty((2*len(p)-2,2)); q[0::2]=.75*p[:-1]+.25*p[1:]; q[1::2]=.25*p[:-1]+.75*p[1:]; q[0],q[-1]=p[0],p[-1]; p=q
    return p

def merge(ways):
    """One line for each stretch, the highest rank wins; loops of two parallel cells vanish."""
    seen={}; out=[]
    for rank,p in sorted(ways,key=lambda w:-w[0]):
        run=[]
        for a,b in zip(p[:-1],p[1:]):
            key=(tuple(a),tuple(b)) if tuple(a)<tuple(b) else (tuple(b),tuple(a))
            if key in seen:
                if len(run)>1: out.append((rank,np.array(run)))
                run=[]; continue
            seen[key]=rank
            if not run: run=[a]
            run.append(b)
        if len(run)>1: out.append((rank,np.array(run)))
    # Where another begins or ends the line is parted: that point stays when the bends are rounded, and the lanes go on meeting.
    from collections import Counter
    deg=Counter()
    for _,p in out:
        for q in p[1:-1]: deg[tuple(q)]+=2
        deg[tuple(p[0])]+=1; deg[tuple(p[-1])]+=1
    parts=[]
    for rank,p in out:
        a=0
        for i in range(1,len(p)):
            if i==len(p)-1 or deg[tuple(p[i])]!=2: parts.append((rank,p[a:i+1])); a=i
    return parts

def split(poly,rng,goal,depth=0):
    a=poly.area; box=np.array(g.oriented_envelope(poly).exterior.coords)[:4]; e=box[1]-box[0]; f=box[3]-box[0]
    if np.hypot(*f)>np.hypot(*e): e,f=f,e; o=box[0]
    else: o=box[0]
    want=goal(poly.centroid)
    if depth>14 or a<want*rng.uniform(.75,1.6): return [poly]
    t=rng.uniform(.36,.64); turn=rng.normal(0,.10); c=o+e*t+f*.5; d=f/np.hypot(*f); d=np.array([d[0]*math.cos(turn)-d[1]*math.sin(turn),d[0]*math.sin(turn)+d[1]*math.cos(turn)])
    r=2*np.hypot(*(np.abs(e)+np.abs(f))); cut=g.LineString([c-d*r,c+d*r]); n=np.array([-d[1],d[0]])*r
    half=g.Polygon([c-d*r,c+d*r,c+d*r+n,c-d*r+n]); out=[]
    for q in (poly.intersection(half),poly.difference(half)):
        for piece in g.get_parts(q):
            if piece.geom_type=='Polygon' and piece.area>150: out+=split(piece,rng,goal,depth+1)
    return out

def lay_out(d):
    """d: country_relief.load(). -> maps [x][z] of SIDE cells, trees (x, z, tall, kind), villages, farms, lanes (rank, points)"""
    t0=time.time(); rng=np.random.default_rng(1604); L=Land(d)
    villages,farms=sites(L,rng); print('villages',len(villages),'farms',len(farms),flush=True)
    ways=merge(lanes(L,villages,farms)); ways=[(r,round_off(p)) for r,p in ways]; print('lanes',len(ways),'km',round(sum(np.hypot(*np.diff(p,axis=0).T).sum() for _,p in ways)/1000),round(time.time()-t0),'s',flush=True)
    # ---- blocks and fields
    frame=g.box(X0-50,Z0-50,X0+SIDE*CELL+50,Z0+SIDE*CELL+50); zz=np.arange(Z0-60,Z0+SIDE*CELL+60,30.); shore=g.LineString(np.stack((R.coast(zz)-12,zz),1)); xx=np.arange(X0-60,1.,40.)
    banks=[g.LineString(np.stack((xx,R.river(xx)+k*(R.channel(xx)*1.3+14)),1)) for k in (-1,1)]
    square=g.box(0,-1512,512*B,1024*B); lines=[frame.exterior,square.exterior,shore]+banks+[g.LineString(p) for _,p in ways if len(p)>1]
    blocks=[b for b in polygonize(unary_union(lines))]
    def goal(c):
        h=float(L.height(c.x,c.y)); near=math.hypot(c.x-300,c.y-1400)
        return (3.0+3.2*smooth((h-60)/130)+6.*smooth((h-165)/60)+1.5*smooth((near-3500)/3000))*1e4
    fields,whole=[],[]
    for b in blocks:
        c=b.representative_point()
        if not dry(np.array(c.x),np.array(c.y),4) or town(np.array(c.x),np.array(c.y)): continue
        whole.append(b.area/1e4); fields+=split(b,rng,goal)
    print('blocks',len(blocks),'hectares',np.percentile(whole,[5,50,95,100]).round(),'fields',len(fields),round(time.time()-t0),'s',flush=True)
    c=np.array([[f.representative_point().x,f.representative_point().y] for f in fields]); area=np.array([f.area for f in fields]); h=L.height(*c.T); s=L.at(nd.gaussian_filter(L.slope,4),*c.T); rough=L.at(L.rough,*c.T)
    moor=h+26*rough+120*np.clip(s-.24,0,1)>182; wood=(~moor&(s+.045*rough>.245))|(~moor&(rng.random(len(c))<.055)); wood|=moor&(s>.30)&(rng.random(len(c))<.35)&(h<250); wood&=area>2500
    flat=smooth((.13-s)/.08)*smooth((130-h)/70); lot=rng.random(len(c)); use=np.full(len(c),PASTURE)
    use[lot<.16+.08*flat]=HAY; use[(lot>.25)&(lot<.25+.46*flat)]=CEREAL; use[(lot>.74)&(lot<.74+.10*flat)]=SOIL; use[moor]=MOOR; use[wood]=WOOD
    use[(area<2500)&~moor]=PASTURE; tone=rng.beta(2.2,2.2,len(c)); print('uses',np.bincount(use,minlength=6),'wood share',round(area[use==WOOD].sum()/area.sum(),3))
    # ---- drawn at 1.5 m and halved: kind, tone, wood, lines
    BIG=SIDE*2; k=2/CELL; px=lambda p: [tuple(q) for q in np.stack(((p[:,0]-X0)*k,(p[:,1]-Z0)*k),1)]
    im=[Image.new('L',(BIG,BIG),v) for v in (64,128,0)]; dr=[ImageDraw.Draw(q) for q in im]; dark=Image.new('L',(BIG,BIG),0); dd=ImageDraw.Draw(dark); pale=Image.new('L',(BIG,BIG),0); dp=ImageDraw.Draw(pale)
    rings=[]
    for f,u,q in zip(fields,use,tone):
        p=wander(g.get_coordinates(g.segmentize(f.exterior,14.))); pts=px(p); rings.append(p)
        dr[0].polygon(pts,fill=int(KIND[u]*255)); dr[1].polygon(pts,fill=int(40+175*q)); dr[2].polygon(pts,fill=255 if u==WOOD else 0)
    trees=[]
    def add(x,z,size,kind): trees.append(np.column_stack((x,z,size,kind)))
    # Hedges: one draw of the lot for each side of a field; some are only a fence, some a line of trees.
    done=set()
    for f,u,p in zip(fields,use,rings):
        q=g.get_coordinates(f.exterior); corner=cKDTree(q); 
        for a,b in zip(q[:-1],q[1:]):
            l=math.hypot(*(b-a)); key=tuple(sorted((tuple((a//9).astype(int)),tuple((b//9).astype(int)))))
            if l<12 or key in done: continue
            done.add(key); n=max(2,int(l/12)); line=wander(a+(b-a)*np.linspace(0,1,n+1)[:,None]); m=line[n//2]
            if not dry(m[0],m[1],3) or town(m[0],m[1],3): continue
            wild=u==MOOR; strong=rng.random(); v=int(255*(.32 if wild else .35+.65*min(1,strong*1.5))); 
            for i in range(n):
                if rng.random()<(.03 if not wild else .10): continue
                dd.line(px(line[i:i+2]),fill=v,width=3 if strong>.3 and not wild else 2)
            if wild: continue
            rate=(.004 if strong<.45 else .016 if strong<.86 else .062)*l; t=rng.random(rng.poisson(rate))
            if len(t): w=wander(a+(b-a)*t[:,None]); add(w[:,0]+rng.normal(0,.7,len(t)),w[:,1]+rng.normal(0,.7,len(t)),rng.uniform(7.5,17,len(t)),np.where(rng.random(len(t))<.18,2,0))
    for r,p in ways:
        q=wander(g.get_coordinates(g.segmentize(g.LineString(p),12.))); d=np.gradient(q,axis=0); d/=np.maximum(np.hypot(*d.T),1e-6)[:,None]; n=np.stack((-d[:,1],d[:,0]),1); w=(2.,2.9,4.2)[r]
        dp.line(px(q),fill=(150,190,235)[r],width=(2,3,5)[r],joint='curve')
        for side in (-1,1):
            e=q+n*side*(w+2.4); run=rng.random(len(e))<.90
            for i in range(len(e)-1):
                if run[i]: dd.line(px(e[i:i+2]),fill=205,width=2)
            m=rng.random(len(e))<(.03,.06,.05)[r]
            if m.any(): add(e[m,0]+n[m,0]*side*2,e[m,1]+n[m,1]*side*2,rng.uniform(8,18,m.sum()),np.zeros(m.sum()))
    shrink=lambda q: np.asarray(q,np.float32).reshape(SIDE,2,SIDE,2).mean((1,3)).T/255                    # [x][z]
    kind,shade,woods,dark,pale=[shrink(q) for q in (*im,dark,pale)]
    i,j=np.meshgrid(np.arange(SIDE),np.arange(SIDE),indexing='ij'); x,z=X0+(i+.5)*CELL,Z0+(j+.5)*CELL
    # Trees along the water, denser the steeper the bank; ragged edges of the woods.
    a=L.at(L.area,x,z); hh=L.height(x,z); ss=L.at(L.slope,x,z); ragged=nd.gaussian_filter(rng.standard_normal((SIDE,SIDE)),2.2); ragged/=ragged.std(); wide=nd.gaussian_filter(rng.standard_normal((SIDE,SIDE)),9); wide/=wide.std()
    beck=np.clip(nd.gaussian_filter((a>2.2e5).astype(np.float32),2.4)*2.4,0,1)*(hh<235)*(hh>-3); beck=(beck*(1+.8*wide)>.55)*1.
    hang=(ss+.05*wide+.03*ragged>.40)&(hh<215)
    soft=nd.gaussian_filter(woods,1.4); woods=np.maximum(np.maximum((soft+.20*ragged+.05*wide>.5)*1.,beck),hang*1.)
    land=dry(x,z,2)&~town(x,z,-2); woods*=land
    # ---- trees of the woods: near the hill every crown, further off only the edge and some within
    near=np.hypot(np.maximum(np.maximum(-x,x-512*B),0),np.maximum(np.maximum(-1512-z,z-1024*B),0)); edge=nd.uniform_filter(woods,7)<.93
    gap=np.where(near<700,8.5,np.where(near<1800,11.,np.where(near<3200,16.,1e9))); gap=np.where(edge,np.minimum(gap,np.where(near<4600,13.,1e9)),gap*np.where(near<700,1.,1.35)); lot=rng.random((SIDE,SIDE))<(woods>.5)*(CELL/gap)**2
    a,b=np.nonzero(lot); pine=(hh[lot]>120)&(wide[lot]>.35)
    add(X0+(a+rng.random(len(a)))*CELL,Z0+(b+rng.random(len(a)))*CELL,rng.uniform(9,18,len(a))*np.where(hh[lot]>190,.7,1.),np.where(pine,1,np.where(rng.random(len(a))<.12,2,0)))
    T=np.concatenate(trees); d=np.hypot(np.maximum(np.maximum(-T[:,0],T[:,0]-512*B),0),np.maximum(np.maximum(-1512-T[:,1],T[:,1]-1024*B),0)); ok=(d<4600)&dry(T[:,0],T[:,1],3)&~town(T[:,0],T[:,1],2)&(T[:,1]>Z0)&(T[:,0]>X0)
    ok&=~((T[:,1]<40)&(T[:,0]>-60)); T=T[ok]; print('trees',len(T),'of them within 1 km',(d[ok]<1000).sum())
    byte=lambda q: (q*255).astype('u1')
    return dict(land=L,kind=byte(kind),shade=byte(shade),wood=byte(woods),dark=byte(dark),pale=byte(pale),trees=T,villages=villages,farms=farms,ways=ways)
