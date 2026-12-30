"""run.py fit_m_land OLD NEW. Replace GRID's test hill. Keep every old item number."""
from pathlib import Path
import math
import os
import struct
import sys

import numpy as np
import shapely as g

import addcar
import bodies
from holds import HOLD
from mesh import MAT,VERTEX
from pack import CHNK,MESH,THING
import beacon_land as A
import beacon_line as L
import beacon_works as W
import hill_stone

M = L.M
CENTRE = np.array([262.,0.,760.])*1024
FLIP = np.array([1,1,-1])
VERT = np.dtype([('p','<3f4'),('c','<u4'),('b','<u4')])
TILE = np.dtype([('c','<4f4'),('first','<u4'),('count','<u4'),('soft','<u4')])


PLANTS = [2,3,4,15,16]
# The part of the outer country that is laid anew, in blocks: from the hill's square to where the new coast meets the old one.
NEW = -100,512,820,1284
BED = -6.2                                                 # the sea's floor in the far country


class Outer:
    """The land round the hill's square: the hill runs out into the old hills, and the old coast is moved back to the hill's cliffs."""
    def __init__(o,v,idx):
        o.v = v
        k = v['b']>>24
        ids = np.flatnonzero(k==0)
        p = v['p'][ids].astype(float)
        x,z = p[:,0]-CENTRE[0]/M,p[:,2]-CENTRE[2]/M
        near = (abs(x-300)<1900)&(z>-1100)&(z<2300)
        o.x,o.z,o.y,ids = x[near],z[near],p[near,1],ids[near]
        # The old surface, triangle by triangle.
        back = np.full(len(v),-1)
        back[ids] = np.arange(len(ids))
        tri = back[idx[k[idx[:,0]]==0]]
        tri = tri[(tri>=0).all(1)]
        o.finder = o.grid(tri)
        dry = o.y>1
        o.colour = A.cKDTree(np.column_stack((o.x,o.z))[dry]),v['c'][ids][dry]

    def grid(o,tri,step=6.):
        """Heights on a square net, filled from the triangles themselves."""
        from numba import njit
        @njit
        def fill(p,m,x0,z0,step):
            for t in range(len(p)):
                a,b,c = p[t]
                det = (b[0]-a[0])*(c[1]-a[1])-(c[0]-a[0])*(b[1]-a[1])
                if abs(det)<1e-9:
                    continue
                lo0,hi0 = min(a[0],b[0],c[0]),max(a[0],b[0],c[0])
                lo1,hi1 = min(a[1],b[1],c[1]),max(a[1],b[1],c[1])
                for i in range(max(0,int(np.ceil((lo0-x0)/step))),min(m.shape[0]-1,int((hi0-x0)/step))+1):
                    for j in range(max(0,int(np.ceil((lo1-z0)/step))),min(m.shape[1]-1,int((hi1-z0)/step))+1):
                        x,z = x0+i*step,z0+j*step
                        u = ((x-a[0])*(c[1]-a[1])-(c[0]-a[0])*(z-a[1]))/det
                        w = ((b[0]-a[0])*(z-a[1])-(x-a[0])*(b[1]-a[1]))/det
                        if u>=-1e-9 and w>=-1e-9 and u+w<=1+1e-9:
                            m[i,j] = max(m[i,j],a[2]+u*(b[2]-a[2])+w*(c[2]-a[2]))
        m = np.full((520,500),-99.)
        o.corner,o.step = (-1200.,-900.),step
        fill(np.column_stack((o.x,o.z,o.y))[tri],m,*o.corner,step)
        hole = m<-90
        i = A.nd.distance_transform_edt(hole,return_distances=False,return_indices=True)
        return m[tuple(i)]

    def old(o,x,z):
        x,z = np.broadcast_arrays(np.asarray(x,float),np.asarray(z,float))
        return A.nd.map_coordinates(o.finder,[(x.ravel()-o.corner[0])/o.step,(z.ravel()-o.corner[1])/o.step],order=1,mode='nearest').reshape(x.shape)

    def height(o,x,z):
        x,z = np.broadcast_arrays(np.asarray(x,float),np.asarray(z,float))
        west,east,north = A.X[0,0],A.X[-1,0],A.Z[0,-1]
        old = o.old(x,z)
        d = np.hypot(np.maximum(west-x,0),np.maximum(z-north,0))
        reach = 235+40*np.cos((x+z)/90)
        s = (1-L.smooth(d/reach))*L.smooth((z-L.SOUTH)/90)
        # Of the hill's own shape as far as the survey goes.
        own = A.survey(np.clip(x,-890,750),np.clip(z,-1000,890),1)
        inland = A.shore(z)-x
        s = np.where(z>north,s*(1-L.smooth((x-520)/160)),s)
        y = old+(own-old)*s
        # Towards the cliffs the old hills come down to the height of the sea wall.
        t = L.smooth((z-L.SOUTH-12)/50)*(1-L.smooth((z-1120)/130))
        brow = 34+.26*np.maximum(inland,0)+9*np.sin(z/61)+6*np.sin(z/23+1)
        low = -np.logaddexp(-y/9,-brow/9)*9
        y = y+(low-y)*t
        face = np.maximum(-3+2.1*inland+2.2*np.sin(x/5.1+z/9.3),-3.2)
        y = np.where(inland>0,y+(np.minimum(y,face)-y)*t,y+(BED-y)*np.where(t>.02,1.,0.))
        return y

    def wet(o,x,z):
        return (z>L.SOUTH-1)&(z<1230)&(x>A.shore(z)-9)


def groups(idx,n):
    """Number of the planted thing each vertex belongs to."""
    from scipy.sparse import coo_matrix
    from scipy.sparse.csgraph import connected_components
    a,b = idx[:,[0,1]].T.ravel(),idx[:,[1,2]].T.ravel()
    return connected_components(coo_matrix((np.ones(len(a),bool),(a,b)),(n,n)),directed=False)[1]


def woods(v,idx,kinds,name_of,net,tri,extra,dense,outer,rng,at):
    """The hill's woods do not end at a ruled line: crowns that stood where the hill now is are planted beyond its edge, thinning out."""
    t = idx[kinds==3]
    if not len(t):                                         # the country has its trees one by one (fit_m_country, fit_m_look.beyond)
        return net,tri
    who = name_of[t[:,0]]
    px,pz = at
    here = (px[t[:,0]]>A.X[0,0])&(px[t[:,0]]<A.X[-1,0])&(pz[t[:,0]]>L.SOUTH)&(pz[t[:,0]]<A.Z[0,-1])
    t,who = t[here],who[here]
    if not len(t):                                         # trees in far places' streets, none by the hill
        return net,tri
    names,first,count = np.unique(who,return_index=True,return_counts=True)
    names = names[count==np.bincount(count).argmax()][:900]
    a,b = np.meshgrid(np.arange(A.X[0,0]-300,A.X[-1,0]+90,8.),np.arange(L.SOUTH+30,A.Z[0,-1]+300,8.),indexing='ij')
    x,z = a.ravel()+rng.uniform(-3.7,3.7,a.size),b.ravel()+rng.uniform(-3.7,3.7,a.size)
    d = np.hypot(np.maximum(A.X[0,0]-x,0),np.maximum(z-A.Z[0,-1],0))
    near = np.clip(A.sample(dense,x,z),0,1)
    wide = A.nd.gaussian_filter(rng.standard_normal(a.shape),4).ravel()
    wide /= wide.std()
    p = np.clip(1.25*near+.30*wide,0,1)*(1-L.smooth((d+45*wide)/265))
    ok = (d>4)&(rng.random(len(x))<p)&(A.shore(z)-x>34)
    x,z = x[ok],z[ok]
    y = outer.height(x,z)
    parts,faces,n = [],[],len(net)
    for i in range(len(x)):
        f = t[who==names[rng.integers(len(names))]]
        ids,back = np.unique(f,return_inverse=True)
        c = v[ids].copy()
        c0 = c['p'].astype(float)
        mid = (c0.min(0)+c0.max(0))/2
        size = rng.uniform(1.15,1.75)
        new = (c0-[mid[0],c0[:,1].min(),mid[2]])*size
        c['p'] = new+[x[i]+262*L.B,y[i]-.4+rng.uniform(.2,.9),z[i]+760*L.B]
        parts.append(c)
        faces.append(back.reshape(-1,3)+n)
        n += len(c)
    c = np.concatenate(parts)
    extra.append(c)
    print('crowns planted beyond the hill',len(x))
    return np.concatenate((net,c['p'].astype(float))),np.concatenate([tri]+faces)


def far(source,dest,h,outer=None):
    """Cut the old terrain along NEW, lay a new country between that line and the hill's square."""
    with source.open('rb') as f:
        name,nv,ni,nt,rim = struct.unpack('<8s4I',f.read(24))
        assert name==b'KMSFAR01'
        tiles = np.fromfile(f,TILE,nt)
        v = np.fromfile(f,VERT,nv)
        idx = np.fromfile(f,'<u4',ni).reshape(-1,3)
    outer = outer or Outer(v,idx)
    point = v['p'][:,::2].astype(float)/L.B
    point = np.where(abs(point-point.round())<.00008,point.round(),point)
    boxes = point[idx]
    low,high = boxes.min(1),boxes.max(1)
    u0,v0,u1,v1 = NEW
    hit = (high[:,0]>u0)&(low[:,0]<u1)&(high[:,1]>v0)&(low[:,1]<v1)
    inside = (low[:,0]>=u0)&(high[:,0]<=u1)&(low[:,1]>=v0)&(high[:,1]<=v1)
    kinds = v['b'][idx[:,0]]>>24
    plant = np.isin(kinds,PLANTS)
    # Whole trees and hedges go, never half of one.
    px,pz = v['p'][:,0]-CENTRE[0]/M,v['p'][:,2]-CENTRE[2]/M
    gone = ((px>A.X[0,0]-4)&(px<A.X[-1,0]+2)&(pz>L.SOUTH-2)&(pz<A.Z[0,-1]+4))|outer.wet(px,pz)
    name_of = groups(idx[plant],nv)
    bad = np.zeros(name_of.max()+1,bool)
    bad[name_of[np.unique(idx[plant])][gone[np.unique(idx[plant])]]] = True
    remove = (plant&bad[name_of[idx[:,0]]])|(inside&(kinds==0))
    border = hit&~inside&(kinds==0)
    rect = g.box(*NEW)
    extra,parts,rimpoints = [],[],[]
    total = 0
    start_nv = nv
    for tile in tiles:
        start = int(tile['first'])//3
        end = start+int(tile['count'])//3
        pieces = idx[start:end][~(border|remove)[start:end]]
        added = []
        for i in np.flatnonzero(border[start:end])+start:
            points = boxes[i]
            poly = g.Polygon(points)
            if poly.area<1e-10:
                continue
            inverse = np.linalg.inv(np.c_[points,np.ones(3)])
            for piece in g.get_parts(poly.difference(rect)):
                if piece.area<1e-10:
                    continue
                tris = g.orient_polygons(g.constrained_delaunay_triangles(piece),exterior_cw=not poly.exterior.is_ccw)
                pts = g.get_coordinates(tris).reshape(-1,4,2)[:,:3].reshape(-1,2)
                data = np.full(len(pts),v[idx[i,0]],VERT)
                y = np.c_[pts,np.ones(len(pts))]@inverse@v['p'][idx[i],1]
                data['p'] = W.xyz(pts[:,0]*L.B,y,pts[:,1]*L.B)
                added.append(nv+np.arange(len(pts)).reshape(-1,3))
                extra.append(data)
                on = (abs(pts[:,0]-u0)<1e-7)|(abs(pts[:,0]-u1)<1e-7)|(abs(pts[:,1]-v0)<1e-7)|(abs(pts[:,1]-v1)<1e-7)
                rimpoints.append(np.column_stack((pts,y))[on])
                nv += len(pts)
        parts.append(np.vstack([pieces]+added) if added else pieces)
    # Triangles that already ended on the line.
    whole = idx[hit&inside&(kinds==0)].ravel()
    q = point[whole]
    on = (q[:,0]==u0)|(q[:,0]==u1)|(q[:,1]==v0)|(q[:,1]==v1)
    rimpoints.append(np.column_stack((q,v['p'][whole,1]))[on])
    ring = np.concatenate(rimpoints)
    ring = ring[~((ring[:,1]==v0)&(ring[:,0]>1e-6)&(ring[:,0]<512-1e-6))]
    key = np.rint(ring[:,:2]*4096).astype(np.int64)
    _,one = np.unique(key,axis=0,return_index=True)
    ring = ring[one]
    # ---- the new net: the ring, the hill's edge at every half block, rows along the coast, a loose grid between.
    n = np.arange(1025)
    edge = [np.column_stack((n*0.,512+n/2,h[0,2:])),np.column_stack((n*0+512.,512+n/2,h[1024,2:])),np.column_stack((n/2,n*0+1024.,h[:,1026]))]
    edge = np.concatenate(edge)
    rng = np.random.default_rng(612)
    zz = np.arange(A.Z[0,-1]-150,1290,6.5)
    lay = []
    for off in (-22.,-7.,0.,4.5,10.,16.,23.,32.,46.):
        z = zz+rng.uniform(-1.5,1.5,len(zz))+off%3
        lay.append(np.column_stack((A.shore(z)-off+rng.uniform(-1.1,1.1,len(z)),z)))
    z = np.arange(L.SOUTH+4,A.Z[0,-1]-150,6.5)
    lay.append(np.column_stack((A.shore(z)+9,z)))
    lay = np.concatenate(lay)/L.B+[262,760]
    a,b = np.meshgrid(np.arange(u0+4,u1-3,5.),np.arange(v0+4,v1-3,5.),indexing='ij')
    loose = np.column_stack((a.ravel(),b.ravel()))+rng.uniform(-1.3,1.3,(a.size,2))
    xz = (loose-[262,760])*L.B
    calm = (xz[:,0]>A.shore(xz[:,1])+40)&(rng.random(len(xz))<.86)
    loose = loose[~calm]
    def clear(p,q,d):
        return p[A.cKDTree(q[:,:2]).query(p)[0]>d]
    def within(p,m=0.):
        return p[(p[:,0]>u0+m)&(p[:,0]<u1-m)&(p[:,1]>v0+m)&(p[:,1]<v1-m)&((p[:,0]<-.7)|(p[:,0]>512.7)|(p[:,1]>1024.7))]
    fixed = np.concatenate((ring,edge))
    key = np.rint(fixed[:,:2]*4096).astype(np.int64)
    _,one = np.unique(key[::-1],axis=0,return_index=True)   # the hill's own height wins at the shared corner
    fixed = fixed[::-1][one]
    lay = clear(within(lay,1.),fixed,1.2)
    loose = clear(clear(within(loose,1.5),fixed,2.6),lay,2.6)
    free = np.concatenate((lay,loose))
    xz = (free-[262,760])*L.B
    net = np.concatenate((fixed,np.column_stack((free,outer.height(*xz.T)))))
    from scipy.spatial import Delaunay
    tri = Delaunay(net[:,:2]).simplices
    mid = net[tri,:2].mean(1)
    ok = (mid[:,0]>u0)&(mid[:,0]<u1)&(mid[:,1]>v0)&(mid[:,1]<v1)&~((mid[:,0]>0)&(mid[:,0]<512)&(mid[:,1]<1024))
    tri = tri[ok]
    p = net[tri]
    area = (p[:,1,0]-p[:,0,0])*(p[:,2,1]-p[:,0,1])-(p[:,2,0]-p[:,0,0])*(p[:,1,1]-p[:,0,1])
    flat = idx[(kinds==0)][:4000]
    q = v['p'][flat]
    turn = np.sign(np.median((q[:,1,0]-q[:,0,0])*(q[:,2,2]-q[:,0,2])-(q[:,2,0]-q[:,0,0])*(q[:,1,2]-q[:,0,2])))
    flip = np.sign(area)!=turn
    tri[flip] = tri[flip][:,::-1]
    tri = tri[abs(area)>1e-7]
    size = (u1-u0)*(v1-v0)-512*512
    assert abs(abs(area).sum()/2/size-1)<1e-6,abs(area).sum()/2/size
    data = np.zeros(len(net),VERT)
    data['p'] = W.xyz(net[:,0]*L.B,net[:,2],net[:,1]*L.B)
    q = data['p'].astype(float)
    fn = np.cross(q[tri[:,1]]-q[tri[:,0]],q[tri[:,2]]-q[tri[:,0]])
    fn *= np.sign(fn[:,1:2])
    vn = np.stack([np.bincount(tri.ravel(),np.repeat(fn[:,k],3),len(net)) for k in range(3)],1)
    vn /= np.maximum(np.linalg.norm(vn,axis=1),1e-9)[:,None]
    byte = np.rint((vn+1)*127).astype(np.uint32)
    data['b'] = byte[:,0]|byte[:,1]<<8|byte[:,2]<<16
    xz = (net[:,:2]-[262,760])*L.B
    data['c'] = outer.colour[1][outer.colour[0].query(xz)[1]]
    # Woods run on over the seam: the fourth byte is how dark with trees the ground lies.
    cover,trees = A.vegetation(A.heights())
    dense = A.nd.gaussian_filter(np.histogram2d(trees[:,1],trees[:,2],[np.r_[A.X[:,0]-A.H/2,A.X[-1,0]+A.H/2],np.r_[A.Z[0]-A.H/2,A.Z[0,-1]+A.H/2]])[0],14/A.H)*36
    d = np.hypot(np.maximum(A.X[0,0]-xz[:,0],0),np.maximum(xz[:,1]-A.Z[0,-1],0))
    wood = np.clip(A.sample(dense,xz[:,0],xz[:,1]),0,1)
    c = data['c'].copy()
    alpha = (c>>24)/255.
    alpha += (wood-alpha)*(1-L.smooth(d/160))*(xz[:,0]<A.X[-1,0])
    data['c'] = (c&0xffffff)|(np.rint(np.clip(alpha,0,1)*255).astype(np.uint32)<<24)
    extra.append(data)
    q,tri = woods(v,idx,kinds,name_of,q,tri,extra,dense,outer,rng,(px,pz))
    # Each new triangle goes to the nearest tile.
    hard = np.flatnonzero(tiles['soft']==0)
    home = hard[A.cKDTree(tiles['c'][hard][:,[0,2]]).query(q[tri].mean(1)[:,::2])[1]]
    order = np.argsort(home,kind='stable')
    cuts = np.searchsorted(home[order],np.arange(nt+1))
    for k in range(nt):
        if cuts[k+1]>cuts[k]:
            parts[k] = np.vstack((parts[k],nv+tri[order[cuts[k]:cuts[k+1]]]))
    nv += len(q)
    merged = np.concatenate([v]+extra)
    # What still stands on moved ground moves with it.
    mv = np.isin(v['b']>>24,PLANTS)&(np.arange(len(v))>=rim)&(point[:,0]>u0)&(point[:,0]<u1)&(point[:,1]>v0)&(point[:,1]<v1)
    k = np.flatnonzero(mv)
    a,b = px[k].astype(float),pz[k].astype(float)
    move = outer.height(a,b)-outer.old(a,b)
    # One tree moves as one thing.
    who = name_of[k]
    count = np.maximum(np.bincount(who),1)
    move = (np.bincount(who,move)/count)[who]
    merged['p'][k,1] += move.astype('f4')
    total = 0
    for tile,piece in zip(tiles,parts):
        tile['first'],tile['count'] = total,piece.size
        total += piece.size
        if piece.size:
            tile['c'][3] = max(tile['c'][3],np.linalg.norm(merged['p'][piece.ravel()]-tile['c'][:3],axis=1).max()+1)
    print('far removed',remove.sum(),'cut',border.sum(),'new triangles',len(tri),'plants moved',len(k),'by at most',round(float(abs(move).max(initial=0)),1),'vertices',nv)
    with dest.with_suffix('.new').open('wb') as f:
        f.write(struct.pack('<8s4I',name,nv,total,nt,rim))
        tiles.tofile(f)
        merged.tofile(f)
        np.vstack(parts).astype('<u4').tofile(f)
    os.replace(dest.with_suffix('.new'),dest)
    return outer


def ground(sec,outer=None):
    header = struct.unpack_from('<8i',sec[b'HILL'])
    assert header[:4]==(0,1024,2049,1025)
    grid = np.frombuffer(sec[b'HILL'],'<f4',offset=32).reshape(header[2:4]).copy()
    base = np.frombuffer(sec[b'HGHT'],'<i2').reshape(2049,2049)
    h = A.heights().copy()
    old = base[:1025,1022:1025]/M
    assert abs(h[:,:3]-old).max()<1e-6, 'the town has another north edge: renew beacon.npz'
    grid[:1025] = h[:,2:]*M
    if outer is not None:
        x = A.X[-1,0]+A.H*np.arange(1,1025)[:,None]
        z = A.Z[:,2:]
        y = outer.height(np.broadcast_to(x,(1024,1025)),np.broadcast_to(z,(1024,1025)))
        grid[1025:] = y*M
        grid[1025:,0] = base[1025:,1024]
    sec[b'HILL'] = sec[b'HILL'][:32]+grid.tobytes()
    return h


def surfaces(sec,h):
    surf = np.frombuffer(sec[b'SURF'],'u1').reshape(4096,4096).copy()
    face = surf[:2048,2048:]
    face[:] = 3
    x,z = L.metres(np.arange(2048)[:,None]/4+.125,np.arange(2048)[None,:]/4+512.125)
    x,z = np.broadcast_arrays(x,z)
    wide = lambda a: a[:-1,2:-1].repeat(2,0).repeat(2,1)
    near = wide(A.path_distance())<6
    a,b = np.nonzero(near)
    on = A.sample(A.path_distance(),x[a,b],z[a,b])<A.sample(A.path_width(),x[a,b],z[a,b])+.12
    face[a[on],b[on]] = 2
    crest = A.sample(A.path_distance('crest'),x[a,b],z[a,b])<1.4
    face[a[crest],b[crest]] = 1
    face[A.terrace(x,z)<0] = 1
    face[A.park(x,z)<.1] = 8
    foot = z<L.FOOT_Z+8
    face[foot&g.contains_xy(W.foot(),x,z)] = 8
    a,b = np.nonzero(wide(A.track_distance())<11)
    for start in range(0,len(a),50000):
        i,j = a[start:start+50000],b[start:start+50000]
        q,d = A.nearest(x[i,j],z[i,j])
        xx,zz,y,dx,dz,w,k = L.road(q)
        left,right = A.edges(q)
        side = (z[i,j]-zz)*dx-(x[i,j]-xx)*dz
        good = (q>=L.START-3)&(d<np.where(side>0,left,right))
        face[i[good],j[good]] = 8
    grid = np.frombuffer(sec[b'HILL'],'<f4',offset=32).reshape(2049,1025)/M
    wet = (grid[:-1,:-1]+grid[1:,:-1]+grid[:-1,1:]+grid[1:,1:])/4<-5.88
    half = surf[:,2048:]
    half[2048:] = 3
    half[wet.repeat(2,0).repeat(2,1)] = 6
    # The tarn is water to stand in.
    face[A.tarn(x,z)<.93] = 6 if A.WATER<-5 else face[A.tarn(x,z)<.93]
    sec[b'SURF'] = surf.tobytes()


def collision(sec,t):
    def world(p):
        return np.asarray(p)*M+CENTRE
    faces = []
    for tri,layer in t.steps:
        row = np.empty(len(tri),[('p','<f4',(3,3)),('layer','<u4')])
        row['p'],row['layer'] = np.rint(world(tri)),layer
        faces.append(row)
    sec[b'STEP'] += np.concatenate(faces).tobytes()
    # The trees, as thick as they are drawn at her hips; bushes let one through.
    from hill_trees import FORMS
    kind,x,z,tall,_,form = A.vegetation(A.heights())[1].T
    thick = np.array([[FORMS[k,v]['thick'] for v in range(4)] for k in range(3)])
    k = kind<2
    r = tall[k]*thick[kind[k].astype(int),form[k].astype(int)]*.95
    y = A.sample(t.h,x[k],z[k])
    stems = np.column_stack((x[k],z[k],x[k],z[k],r,y-.6,y+tall[k]*.8,np.full(k.sum(),10+512)))
    print('trunks',len(stems))
    wall = np.concatenate((np.array(t.walls),stems))
    wall[:,:7] *= M
    wall[:,:4] += np.tile(CENTRE[::2],2)
    wall = wall.astype('<f4')
    wall.view('<u4')[:,7] = wall[:,7].astype('<u4')
    sec[b'WALL'] += wall.tobytes()
    solids = np.zeros(len(t.solids),[('p','<f4',(8,2)),('y','<f4',2),('n','<u4'),('kind','<u4')])
    for row,(p,a,b) in zip(solids,t.solids):
        row['p'][:len(p)] = p*M+CENTRE[::2]
        row['n'],row['kind'],row['y'] = len(p),3,[a*M,b*M]
    sec[b'CLMB'] += solids.tobytes()
    lights = np.array(t.lights,'<f4')
    lights[:,:3] = world(lights[:,:3])
    lights[:,3] *= M
    sec[b'LAMP'] += lights.tobytes()
    grips = np.array([(world(a),world(b),n,k,f,r*M,0xffffffff,0) for a,b,n,k,f,r in t.holds],HOLD)
    old = np.frombuffer(sec[b'HOLD'],HOLD)
    cell = ((grips['a']+grips['b'])[:,::2]/8192).astype(int)
    ids = cell[:,1]*256+cell[:,0]
    assert ids.min()>=32768
    index = np.frombuffer(sec[b'HCEL'],'<u4').copy()
    assert index[32768]==len(old)
    index += np.searchsorted(np.sort(ids),np.arange(len(index))).astype('<u4')
    sec[b'HOLD'] += grips[np.argsort(ids,kind='stable')].tobytes()
    sec[b'HCEL'] = index.tobytes()
    print('STEP WALL CLMB LAMP HOLD added',sum(map(len,faces)),len(wall),len(solids),len(lights),len(grips))


def packed(t):
    # One local frame per 48 m square and draw distance. Snap all corners
    # to one common grid BEFORE splitting into models. No seam at a boundary.
    p = np.concatenate([q for q,_,_ in t.faces])
    counts = [len(q) for q,_,_ in t.faces]
    def material(m):
        return m if isinstance(m,tuple) else (m,0xffffff)
    mats,dyes = zip(*(material(m) for _,m,_ in t.faces))
    mat = np.repeat([MAT[m] for m in mats],counts)
    dye = np.repeat(dyes,counts)
    reach = np.repeat([r for _,_,r in t.faces],counts)
    p = np.rint(p*M).astype(np.int32)
    # Remove coincident interior cap pairs at changes of material.
    raw = np.sort(p.view('V12').reshape(-1,3),axis=1).view('V36')
    _,index,count = np.unique(raw,return_inverse=True,return_counts=True)
    exposed = count[index.ravel()]==1
    p,mat,dye,reach = (a[exposed] for a in (p,mat,dye,reach))
    n = np.cross(p[:,1].astype(float)-p[:,0],p[:,2]-p[:,0])
    centre = np.rint(p.mean(1)/(48*M)).astype(int)
    group = np.column_stack((centre,reach))
    keys,ids = np.unique(group,axis=0,return_inverse=True)
    order = np.argsort(ids.ravel(),kind='stable')
    bounds = np.r_[0,np.bincount(ids.ravel()).cumsum()]
    for (x,y,z,r),a,b in zip(keys,bounds,bounds[1:]):
        ix = order[a:b]
        norm = np.linalg.norm(n[ix],axis=1)
        ix = ix[norm>0]
        if not len(ix):
            continue
        origin = np.array([x,y,z])*48*M
        v = np.zeros((len(ix),3),VERTEX)
        delta = (p[ix]-origin)*FLIP
        assert abs(delta).max()<=32767, (origin,delta[np.abs(delta).max((1,2)).argmax()])
        v['p'] = delta
        v['n'] = np.rint(n[ix]*FLIP*(127/norm[norm>0,None]))[:,None,:]
        v['m'] = mat[ix,None]
        v['ao'] = 255
        c = dye[ix]
        v['uv'][:,:,0] = (((c&248)<<8)|((c>>5)&2016)|(c>>19))[:,None]
        raw,back = np.unique(v.view('V16'),return_inverse=True)
        yield origin+CENTRE,r,raw.view(VERTEX),back.reshape(-1,3)[:,::-1].astype('<u4').ravel()



def seats(head,sec,t):
    # Use the packed near model for the seat collision, including its bevel.
    idx = head[3]+sec[b'PNAM'].split(bytes(1)).index(b'bench_stone')
    m = np.frombuffer(sec[b'MESH'],MESH)[idx]
    a,n = m['first'][0],m['count'][0]
    index = np.frombuffer(sec[b'INDX'],'<u4')[a:a+n]+m['base']
    vertex = np.frombuffer(sec[b'VERT'],VERTEX)
    p = vertex['p'][index].astype(float).reshape(-1,3,3)*m['scale']*FLIP
    seat = p[p[:,:,1].min(1)>p[:,:,1].max()-1][:,::-1]
    assert len(seat)
    for centre in t.benches:
        t.steps.append((seat/M+centre,4))
    return idx


def props(head,sec,t,bench):
    chunks = np.frombuffer(sec[b'CHNK'],CHNK).copy()
    spans = np.frombuffer(sec[b'GDS3'],'<u4').reshape(-1,2).copy()
    for i in range(16):
        for j in range(16,32):
            k = i*32+j
            q = chunks[k]
            patch = t.h[64*i:64*i+65,64*(j-16)+2:64*(j-16)+67]*M
            q['low'],q['high'] = patch.min(),patch.max()
            q['c'][1] = (patch.min()+patch.max())*.5
            q['r'] = np.hypot(24576,(patch.max()-patch.min())*.5)
    free = np.flatnonzero((spans[:,1]==0)&(np.arange(len(spans))%32>=16))
    groups = {}
    vs,ix = [sec[b'VERT']],[sec[b'INDX']]
    nv,ni = len(vs[0])//16,len(ix[0])//4
    meshes = []
    for pos,r,v,index in packed(t):
        m = np.zeros((),MESH)
        p = v['p'].astype(float)
        m['c'],m['r'] = (p.max(0)+p.min(0))*.5,np.linalg.norm(np.ptp(p,axis=0))*.5
        m['scale'],m['base'],m['first'],m['count'],m['near'] = 1,nv,ni,len(index),(72*M,r*M,0)
        row = np.zeros((),THING)
        row['p'],row['mesh'],row['tint'] = pos,head[4]+len(meshes),0xffffffff
        row['scale'],row['far'],row['seed'] = 4096,r*M,0x19660000+len(meshes)
        meshes.append(m)
        vs.append(v.tobytes())
        ix.append(index.tobytes())
        nv,ni = nv+len(v),ni+len(index)
        mid = pos+m['c']*FLIP
        j = free[np.linalg.norm(chunks['c'][free][:,::2]-mid[::2],axis=1).argmin()]
        groups.setdefault(j,[]).append(row)
        c = chunks[j]
        c['r'] = max(c['r'],np.linalg.norm(c['c']-mid)+m['r'])
        c['low'],c['high'] = min(c['low'],pos[1]+p[:,1].min()),max(c['high'],pos[1]+p[:,1].max())
    for i,centre in enumerate(t.benches):
        pos = CENTRE+M*np.asarray(centre)
        j = free[np.linalg.norm(chunks['c'][free][:,::2]-pos[::2],axis=1).argmin()]
        row = np.zeros((),THING)
        row['p'],row['mesh'],row['tint'] = pos,bench,0xffffffff
        row['scale'],row['far'],row['seed'] = 4096,250*M,0x19668000+i
        groups.setdefault(j,[]).append(row)
        c = chunks[j]
        c['r'] = max(c['r'],np.linalg.norm(pos-c['c'])+2*M)
        c['high'] = max(c['high'],pos[1]+M)
    names = sec[b'PNAM'].split(bytes(1))
    for i,(name,at,(fx,fz),tint,reach) in enumerate(t.parked):
        pos = CENTRE+M*np.asarray(at)
        j = free[np.linalg.norm(chunks['c'][free][:,::2]-pos[::2],axis=1).argmin()]
        row = np.zeros((),THING)
        row['p'],row['mesh'],row['tint'] = pos,head[3]+names.index(name.encode()),tint
        row['yaw'] = round(math.atan2(fx,-fz)*32768/math.pi)%65536
        row['scale'],row['far'],row['seed'] = 4096,reach*M,0x4c00+i     # stands level: nothing in the upper half
        groups.setdefault(j,[]).append(row)
        c = chunks[j]
        c['r'] = max(c['r'],np.linalg.norm(pos-c['c'])+4*M)
        c['high'] = max(c['high'],pos[1]+3*M)
    new = []
    for j,rows in groups.items():
        spans[j] = len(sec[b'THNG'])//32+len(new),len(rows)
        new.extend(rows)
    cut = head[4]*MESH.itemsize
    sec[b'MESH'] = sec[b'MESH'][:cut]+np.array(meshes,MESH).tobytes()+sec[b'MESH'][cut:]
    sec[b'PNAM'] += b''.join(('beacon_land_%04d'%j).encode()+bytes(1) for j in range(len(meshes)))
    sec[b'BODY'] += bytes(len(meshes)*bodies.BODY.itemsize)
    sec[b'THNG'] += np.array(new,THING).tobytes()
    head[4] += len(meshes)
    chunks['mesh'] += len(meshes)
    sec[b'CHNK'],sec[b'GDS3'] = chunks.tobytes(),spans.tobytes()
    sec[b'VERT'],sec[b'INDX'] = b''.join(vs),b''.join(ix)
    print('models',len(new),'spans',len(groups),'triangles',sum(len(q) for q in ix[1:])//12)


def fit(old,new):
    assert old.resolve()!=new.resolve()
    head,order,sec = addcar.load(str(old/'city.trc'))
    assert head[1:3]==[1024,32] and b'beacon_land_' not in sec[b'PNAM']
    new.mkdir(exist_ok=True,parents=True)
    with (old/'far').open('rb') as f:
        _,nv,ni,nt,_ = struct.unpack('<8s4I',f.read(24))
        f.seek(24+28*nt)
        v = np.fromfile(f,VERT,nv)
        outer = Outer(v,np.fromfile(f,'<u4',ni).reshape(-1,3))
    h = ground(sec,outer)
    surfaces(sec,h)
    MAT.update(hill_stone.add(old,new,sec))
    t = W.build(h)
    bench = seats(head,sec,t)
    collision(sec,t)
    props(head,sec,t,bench)
    far(old/'far',new/'far',h,outer)
    addcar.save(str(new/'city.trc'),head,order,sec)


if __name__=='__main__':
    fit(*map(Path,sys.argv[1:]))

