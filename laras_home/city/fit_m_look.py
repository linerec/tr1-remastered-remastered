"""run.py fit_m_look OLD NEW. What the hill is dressed in: ground covers, trees, running water. The heights are those of OLD's town."""
import os
import struct
import sys
from pathlib import Path

import numpy as np
from numba import njit
from PIL import Image
from scipy import ndimage as nd
from scipy.spatial import cKDTree as nd_tree

import hill_paint
import hill_trees
from materials import PICTURES

SIDE = 512
VIEWS = 4
M = 434.


def unit(a):
    return a/np.linalg.norm(a)


def direction(a):
    return np.array([np.cos(a), 0., np.sin(a)])


def spray(kind):
    # The sprig of the live boughs, small, for the four exposures of each tree: R how light it is, A its outline.
    a = hill_paint.plants()[hill_paint.PLANTS.index(('oak_a','pine_a','thorn')[kind])]
    a = np.asarray(Image.fromarray(a,'RGBA').resize((SIDE,SIDE),Image.LANCZOS))
    lum = (a[...,:3]/255.)**2.2@np.array([.2126,.7152,.0722])
    on = a[...,3]>120
    lum = np.sqrt(np.clip(lum/np.percentile(lum[on],97),0,1))
    c = np.where(on,60+195*lum,0).astype('u1')
    return np.stack([c,c,c,on.astype('u1')*255],2)


@njit
def expose(vertices, mask, size):
    # Orthographic z buffer. R,G are the normal in the picture plane.
    # B carries leaf light or (below 32) wood. A carries coverage.
    depth = np.full((size,size),-10.)
    pic = np.zeros((size,size,4),np.uint8)
    for i in range(0,len(vertices),3):
        a,b,c = vertices[i:i+3]
        u,v = b-a,c-a
        det = u[0]*v[1]-u[1]*v[0]
        if abs(det)<1.e-8:
            continue
        for y in range(max(0,int(min(a[1],b[1],c[1]))),min(size,1+int(max(a[1],b[1],c[1])))):
            for x in range(max(0,int(min(a[0],b[0],c[0]))),min(size,1+int(max(a[0],b[0],c[0])))):
                dx,dy = x+.5-a[0],y+.5-a[1]
                s,t = (dx*v[1]-dy*v[0])/det,(dy*u[0]-dx*u[1])/det
                if min(s,t,1-s-t)<0:
                    continue
                p = a+u*s+v*t
                if p[2]<=depth[y,x]:
                    continue
                light = 20.
                if a[8]>.5:
                    value = mask[min(255,int(p[7]*256)),min(255,int(p[6]*256)),0]
                    if value==0:
                        continue
                    light = 40+value*(.46+.38*(a[8]-1))
                depth[y,x] = p[2]
                length = max(.01,np.sqrt(p[3]**2+p[4]**2+p[5]**2))
                pic[y,x,0] = 128+126*p[3]/length
                pic[y,x,1] = 128+126*p[4]/length
                pic[y,x,2] = light
                pic[y,x,3] = 255
    return pic


def nursery():
    cards = [spray(i) for i in range(3)]
    models = []
    for i in range(12):
        v = hill_trees.grow(i//4,i%4)
        models.append(v)
        for a in np.arange(VIEWS)*(2*np.pi/VIEWS):
            frame = np.stack([direction(a),[0,1,0],direction(a+np.pi/2)],1)
            p = v.astype(float)
            p[:,:3] = p[:,:3]@frame
            p[:,3:6] = p[:,3:6]@frame
            p[:,:2] = (p[:,:2]+[.6,.07])*(SIDE/1.2)
            pic = expose(p,cards[i//4],SIDE)
            # Extend colour and normals under empty texels before mip filtering.
            index = nd.distance_transform_edt(pic[:,:,3]==0,return_distances=False,return_indices=True)
            pic[:,:,:3] = pic[tuple(index)][:,:,:3]
            cards.append(pic)
    return np.array(list(map(len,models)),'<u4'),np.concatenate(models),np.array(cards)


def on(path, x, z):
    """Height of the far country's ground in metres, from its triangles."""
    with path.open('rb') as f:
        _,nv,ni,nt,_ = struct.unpack('<8s4I',f.read(24))
        f.seek(24+28*nt)
        v = np.fromfile(f,[('p','<3f4'),('c','<u4'),('b','<u4')],nv)
        t = np.fromfile(f,'<u4',ni).reshape(-1,3)
    t = t[(v['b'][t[:,0]]>>24)==0]
    p = v['p'][t].astype(float)
    out = np.full(len(x),-99.)
    mid = nd_tree(p[:,:,::2].mean(1))
    for start in range(0,len(x),4000):
        k = slice(start,start+4000)
        a,b,c = p[mid.query(np.column_stack((x[k],z[k])),24)[1]].transpose(2,0,1,3)
        u,w = b-a,c-a
        d = u[...,0]*w[...,2]-u[...,2]*w[...,0]
        d = np.where(abs(d)<1e-9,1e-9,d)
        dx,dz = x[k][:,None]-a[...,0],z[k][:,None]-a[...,2]
        r,s = (dx*w[...,2]-dz*w[...,0])/d,(dz*u[...,0]-dx*u[...,2])/d
        i = np.minimum(np.minimum(r,s),1-r-s).argmax(1)
        n = np.arange(len(i))
        out[k] = a[n,i,1]+u[n,i,1]*r[n,i]+w[n,i,1]*s[n,i]
    return out


def beyond(src, land, line, trees):
    """The trees outside the hill's square: its own woods run out over the seam, then hedges, copses and valleys of the country."""
    import country_pack
    t = country_pack.trees(src/'country.look').astype(float)
    x,z = t[:,0]-line.SUMMIT[0]*line.B,t[:,1]-line.SUMMIT[1]*line.B
    d = np.hypot(np.maximum(np.maximum(-t[:,0],t[:,0]-512*line.B),0),np.maximum(np.maximum(-1512-t[:,1],t[:,1]-1024*line.B),0))
    west,east,north = land.X[0,0],land.X[-1,0],land.Z[0,-1]
    seam = np.hypot(np.maximum(west-x,0),np.maximum(z-north,0))
    rng = np.random.default_rng(2612)
    # As dense at the seam as the wood on the other side of it.
    bins = [np.r_[land.X[:,0]-land.H/2,east+land.H/2],np.r_[land.Z[0]-land.H/2,north+land.H/2]]
    dense = nd.gaussian_filter(np.histogram2d(trees[:,1],trees[:,2],bins)[0],14/land.H)*36
    a,b = np.meshgrid(np.arange(west-300,east+90,6.),np.arange(line.SOUTH+30,north+300,6.),indexing='ij')
    wide = nd.gaussian_filter(rng.standard_normal(a.shape),5).ravel()
    wide /= wide.std()
    a,b = a.ravel()+rng.uniform(-2.7,2.7,a.size),b.ravel()+rng.uniform(-2.7,2.7,a.size)
    out = np.hypot(np.maximum(west-a,0),np.maximum(b-north,0))
    p = np.clip(1.25*np.clip(land.sample(dense,a,b),0,1)+.30*wide,0,1)*(1-line.smooth((out+45*wide)/265))
    k = (out>3)&(rng.random(len(a))<p*.62)&(land.shore(b)-a>34)
    a,b = a[k],b[k]
    # There the country's own trees give way.
    own = (seam>.5)&(d<1500)&~((seam<150)&(z>line.SOUTH)&(x<east)&(rng.random(len(x))<1-seam/150))
    x,z = np.r_[x[own],a],np.r_[z[own],b]
    tall = np.r_[t[own,2],rng.uniform(9,16,len(a))]
    kind = np.r_[t[own,3],(rng.random(len(a))<.10)*1.].astype(int)
    lonely = nd_tree(np.column_stack((x,z))).query(np.column_stack((x,z)),4)[0][:,3]>17
    lot = rng.random(len(x))
    form = np.select([kind==1,kind==2],[np.where(lot<.5,1,np.where(lot<.75,2,3)),np.full(len(x),2)],np.where(lonely|(lot<.2),0,np.where(lot<.7,1,3)))
    y = on(src/'far',x+line.SUMMIT[0]*line.B,z+line.SUMMIT[1]*line.B)
    k = y>-3
    print('trees in the country',int(k.sum()),'of them the hill\'s own beyond its edge',len(a))
    return np.column_stack((np.where(kind==1,1,0),x,z,tall,rng.uniform(0,2*np.pi,len(x)),form,y))[k]


def make(src, out):
    import addcar
    import beacon_land as land
    import beacon_line as line
    sec = addcar.load(str(src/'city.trc'))[2]
    head = struct.unpack_from('<8i',sec[b'HILL'])
    assert head[:4]==(0,1024,2049,1025)
    h = np.frombuffer(sec[b'HILL'],'<f4',offset=32).reshape(2049,1025)[:1025]/np.float32(M)
    cover,trees = land.vegetation(land.heights())
    cover = cover[:,2:].copy()
    if b'NTH1' in sec:                         # JOY x_north
        from fit_x_north import planting
        trees = planting(sec[b'NTH1'],cover,trees)
    oaks = sec.get(b'NTH2',b'')
    del sec
    kind,x,z,size,angle,form = trees.T
    assert ((kind>=0)&(kind<=2)&(kind==kind.astype(int))&(size>0)&(size<32)).all()
    u,v = (trees[:,1:3].astype(float)+np.array(line.SUMMIT)*line.B).T
    a,b = u/land.H,v/land.H-1024
    assert min(a.min(),b.min())>=0 and max(a.max(),b.max())<=1024
    y = nd.map_coordinates(h,[a,b],order=1)
    rng = np.random.default_rng(1534)
    if (src/'country.look').exists():
        more = beyond(src,land,line,trees)
        y = np.r_[y,more[:,6]]
        kind,x,z,size,angle,form = np.concatenate((trees,more[:,:6])).T
        u,v = x+line.SUMMIT[0]*line.B,z+line.SUMMIT[1]*line.B
    inside = len(trees)
    model = kind*4+form
    rows = np.column_stack((u*M,y*M,v*M,size*M,np.cos(angle),np.sin(angle),model,rng.random(len(kind))))
    # In squares of sixteen blocks, as the painter gathers them.
    cell = np.floor(u*M/16384)*4096+np.floor(v*M/16384)
    if len(oaks):                    # JOY x_north
        rows = np.vstack((rows,np.frombuffer(oaks,'<f4').reshape(-1,8)))
        cell = np.floor(rows[:,0]/16384)*4096+np.floor(rows[:,2]/16384)
        model = rows[:,6]
    rows = rows[np.argsort(cell*12+model,kind='stable')].astype('<f4')
    xx,zz = land.X,land.Z[:,2:]
    bank,_,wide = (a[:,2:] for a in land.beck(land.X,land.Z))
    tarn = land.tarn(xx,zz)
    wet = np.maximum(np.clip((wide+1.9-bank)/1.7,0,1),np.clip((1.18-tarn)*7,0,1))
    path = land.path_distance()[:,2:]
    hard = np.concatenate([t['p'][t['steep']] for t in land.trails().values()])
    pitched = np.clip(1.6-land.cKDTree(hard).query(np.stack(np.broadcast_arrays(xx,zz),-1))[0],0,1)
    cover[(wet>.4)&(cover!=7)] = 4
    cover[cover==8] = 4
    # Nothing grows through the flags of the terrace.
    cover[land.terrace(xx,zz)<1.2] = 7
    weights = [nd.gaussian_filter((cover==i).astype('f'),.71) for i in range(8)]
    # Down a scree run lanes: where stones still travel it is bare, between them grass and bilberry have caught hold from above.
    gx,gz = np.gradient(nd.gaussian_filter(h,4),land.H)
    g = np.maximum(np.hypot(gx,gz),1e-6)
    grain = nd.gaussian_filter(rng.standard_normal(h.shape),1.1)
    at,lane = np.indices(h.shape).astype(float),grain.copy()
    for sign in (1,-1):
        q = at.copy()
        for _ in range(15):
            here = [nd.map_coordinates(w,q,order=1,mode='nearest') for w in (gx/g,gz/g)]
            q += sign*np.array(here)
            lane += nd.map_coordinates(grain,q,order=1,mode='nearest')
    lane = (lane-lane.mean())/lane.std()+.8*nd.gaussian_filter(rng.standard_normal(h.shape),9)*18
    held_ = weights[4]*np.clip((lane-.15)/.7,0,1)*(wet<.05)*(np.hypot(*np.gradient(h,land.H))<1.0)
    weights[4] -= held_
    weights[5] += held_*.6
    weights[0] += held_*.4
    # Turf, longer grass and heather go over into each other within some metres: with an edge they look like a soldier's jacket.
    kin = [0,5,2]
    all_ = sum(weights[i] for i in kin)
    soft = [nd.gaussian_filter((cover==i).astype('f'),3.6)+1e-6 for i in kin]
    for i,s in zip(kin,soft):
        weights[i] = all_*(.25*weights[i]/np.maximum(all_,1e-6)+.75*s/sum(soft))
    # Full only well inside what road, car park and terrace cover: there the ground may be left out.
    paved = (land.heights.near[:,2:]<.15)|(land.park(xx,zz)<-.3)|(land.terrace(xx,zz)<-.3)
    weights[7] = np.where(paved,np.minimum(1,weights[7]+.01),np.minimum(weights[7],.8))
    dx,dz = np.gradient(h,land.H)
    ny = 1/np.sqrt(1+dx*dx+dz*dz)
    canopy = np.zeros_like(h)
    np.add.at(canopy,(np.rint(a).astype(int),np.rint(b).astype(int)),size[:inside]/14)
    shade = nd.gaussian_filter(canopy,2.35)*17+nd.gaussian_filter(canopy,.78)*1.9
    hollow = sum(np.maximum(0,nd.gaussian_filter(h,s)-h)/s for s in (1,4,12))
    ao = np.clip(np.exp(-.91*shade-.34*hollow),.24,1)
    # Keep all original samples at the join, along cuttings and beside water.
    held = (cover==7)|(path<2.6)|(wet>.1)|(ny<.69)
    held[[0,-1],:] = held[:,[0,-1]] = True
    clearance = np.minimum(nd.distance_transform_edt(~held)/64,1)
    # Layer three also tells how far the edge of the nearest path is (two metres either way), on which side of its middle one stands (in half
    # widths, .5 on the line: only a number that changes its sign there keeps a narrow path whole between the samples) and where it is stepped.
    way = np.clip((path-land.path_width()[:,2:])/4+.5,0,1)
    across = np.clip(land.path_side()[:,2:]/8+.5,0,1)
    fields = np.array([np.stack(layer,2) for layer in
                       ((.5-.5*dx*ny,.5-.5*dz*ny,ao,clearance),weights[:4],weights[4:],
                        (wet,across,way,pitched))])
    fields = np.rint(fields*255).astype('u1')
    # White water is a broken crest above the existing water, never a second lake.
    foam = []
    for bx,bz,by,half,under in land.becks():
        s = np.r_[0,np.cumsum(np.hypot(np.diff(bx),np.diff(bz)))]
        f = np.stack((np.gradient(bx),np.gradient(bz)),1)
        f /= np.hypot(*f.T)[:,None]
        fall = np.maximum(-np.gradient(by)/np.maximum(np.gradient(s),.01),0)
        lines = []
        for side in (-1,1):
            for t in (side*.06,side*.96):
                lines.append(np.column_stack(((bx-f[:,1]*t*half+line.SUMMIT[0]*line.B)*M,(by+.035)*M,
                                             (bz+f[:,0]*t*half+line.SUMMIT[1]*line.B)*M,fall,np.full_like(s,t),s)))
        lines = np.array(lines).reshape(2,2,-1,6)
        quads = np.stack([lines[:,i,j:j+len(s)-1] for i,j in ((0,0),(1,0),(1,1),(0,0),(1,1),(0,1))],2)
        foam.append(quads[:,~(under[1:]|under[:-1])].reshape(-1,6))
    foam = np.concatenate(foam).astype('<f4')
    counts,verts,cards = nursery()
    layers = [PICTURES.index(k) for k in ('grass','granite','gravel','soil','bark','hedge')]
    tiles,plants = hill_paint.tiles(),hill_paint.plants()
    head = struct.pack('<8s16I',b'KMSLOOK2',1025,SIDE,len(rows),len(verts),len(cards),len(foam),tiles.shape[1],len(tiles),plants.shape[1],len(plants),*layers)
    out.mkdir(exist_ok=True,parents=True)
    tmp = out/'hill.look.tmp'
    with tmp.open('wb') as f:
        f.write(head)
        for item in (counts,h.astype('<f4'),fields,rows,verts,cards,foam,tiles,plants):
            item.tofile(f)
    os.replace(tmp,out/'hill.look')
    print('hill.look',len(rows),'trees',len(verts)//3,'tree triangles',len(cards),'cards',len(foam)//3,'foam triangles')


if __name__=='__main__':
    make(Path(sys.argv[1]),Path(sys.argv[2]))
