"""run.py deep_ab OLD NEW [trial]. Two more stations in an unsplit pair."""
import sys
from collections import namedtuple
from pathlib import Path

import numpy as np

import kit
import lotsof
import rooms
import room_bake as bake
import room_paint
import deep_light
import deep_south
import deep_sea
from places_under import DEEP, FRONTS, append
from room_kit import RoomKit, ROOM, ALWAYS, LIT

PLACES = {}
ROOMS = {'kd_south': deep_south.build_south, 'kd_sea': deep_sea.build_sea}
OFFSETS = {'kd_south': (0,-40,60), 'kd_sea': (78,-40,60)}
WORDS = 'kd_south|South Side|사우스사이드\nkd_sea|Seafront|시프론트'


def models():
    result = {}
    for key, draw in {**deep_south.MODELS, **deep_sea.MODELS}.items():
        k = result[key] = RoomKit(None)
        draw(k)
    return result


def light(name,k,stock,side):
    # The Square's lamp rays and air grid. Reserve chart space for the lining,
    # steps and paving. Filigree and moving objects take light from the air.
    parts = k.pieces()
    charts, shadow, colour = [], [], []
    b = bake.Bake()
    b.where, b.luv = {}, []
    def cast(tag,p,t):
        if not tag['shade'] or tag['bits'] & (ALWAYS|LIT):
            return
        v = p[t]
        v = v[np.ptp(v,axis=1).max(1)>.22]
        if len(v):
            shadow.append(v)
            colour.append(np.tile(bake.albedo(tag,room_paint.average),(len(v),1)))
    for i,(tag,p,n,ao,uv,t) in enumerate(parts):
        cast(tag,p,t)
        if tag['dark'] or tag['bits'] & (ALWAYS|LIT):
            continue
        least = .08 if tag.get('skylight') else 4. if side==256 else .72
        span = sorted(np.ptp(p,axis=0))
        if span[1]*span[2] < least*.5:
            continue
        got,_ = bake.charts(p,n,t,least)
        for c in got:
            if c[6] < .25 and not tag.get('skylight'):
                continue
            if i not in b.where:
                b.where[i] = len(b.luv)
                b.luv.append(np.full((len(p),2),-1.))
            charts.append((i,c))
    for key,R,o,*_ in k.copies:
        if key in stock and key!='kd_ab_light':
            for tag,p,_,_,_,t in stock[key].pieces():
                cast(tag,p@R+o,t)
    v = np.concatenate(shadow)
    order,box,link = bake._build(v.min(1).astype('f'),v.max(1).astype('f'))
    v = v[order]
    world = v[:,0].copy(),v[:,1]-v[:,0],v[:,2]-v[:,0]
    rho = np.concatenate(colour)[order].astype('f')
    pitch = .09
    unit = side//512 or 1
    while True:
        sizes = [(int(c[5]/pitch)+3,int(c[6]/pitch)+3) for i,c in charts]
        at = bake.pack(sizes,side//unit)
        if at is not None:
            break
        pitch *= 1.06
        assert pitch < 6, 'Too many charts'
    print(name,len(charts),'charts',round(pitch/unit,3),'m per dot',flush=True)
    pos,normals,pixels,glazing = [],[],[],[]
    for (i,(idx,a,d,u,w,W,H,m)),(X,Y),(sw,sh) in zip(charts,at,sizes):
        tag,p = parts[i][:2]
        p = p[idx]
        nx,ny = sw*unit,sh*unit
        uv = np.stack([(p@u-a)/W,(p@w-d)/H],1)
        b.luv[b.where[i]][idx] = (unit*np.array([X+1,Y+1])+uv*(nx-2*unit,ny-2*unit))/side
        x,y = np.meshgrid(np.arange(nx),np.arange(ny))
        x,y = x.ravel(),y.ravel()
        A = np.clip(W*(x+.5-unit)/(nx-2*unit),.015,W-.015)
        B = np.clip(H*(y+.5-unit)/(ny-2*unit),.015,H-.015)
        pos.append((a+A)[:,None]*u+(d+B)[:,None]*w+((p@m).mean()+.016)*m)
        normals.append(np.tile(m,(len(x),1)))
        pixels.append((Y*unit+y)*side+X*unit+x)
        glazing.append(np.full(len(x),tag.get('skylight',False)))
    b.lo = np.array([-32.,0.,-k.site.d-.35])+.06
    b.hi = np.array([32.,k.site.h,-.35])-.06
    b.dims = (24,9,32)
    grid = np.stack(np.meshgrid(*[np.linspace(a,d,n) for a,d,n in zip(b.lo,b.hi,b.dims)],indexing='ij'),-1).reshape(-1,3)
    pos.append(np.repeat(grid,6,0))
    normals.append(np.tile(np.concatenate([np.eye(3),-np.eye(3)]),(len(grid),1)))
    glazing.append(np.zeros(len(grid)*6,bool))
    lamps = np.array([(*q.p,*q.c,q.r) for q in k.lamps])
    south = name=='kd_south'
    centre = k.site.d/2+.35
    P,N,G = np.concatenate(pos),np.concatenate(normals),np.concatenate(glazing)
    layers = deep_light.expose(P,N,G,lamps,south,centre,*world,box,link)
    x,y,z = P.T
    # Suppress the broad lamp return, keeping a warm pool under each pendant.
    layers[0] = np.maximum(.012,layers[0]-(.067,.056,.047))*.84
    if south:
        r = x*x+(z+centre)**2
        layers[1,~G] *= (.045+(.37+1.59*(y/26).clip(0,1)**2)*np.exp(-r/201))[~G,None]
        # A slant through one clear section of the lantern, centred on the urn.
        u,w = x-2.56-.177*y,z+centre-1.35+.167*y
        sun = 29*np.exp(-.89*(u*u+.55*w*w))*(.35+.65*np.maximum(N[:,1],0))
        sun *= (.79+.21*np.cos(4*u))*(.82+.18*np.cos(4*w))
        layers[1,~G] += sun[~G,None]*(1.4,.98,.57)
        layers[1,G] *= 2.3
    else:
        sea = z>-9.86
        layers[1] = np.exp(np.minimum(0.,(z+10)/2.9))[:,None]*(1.65,1.89,1.43)
        layers[1,sea] = (1.36+.54*y[sea,None])*(.87,1.32,1.28)
        layers[0,sea] *= (.46,.65,.59)
    pixels = np.concatenate(pixels)
    b.pics,b.air,b.cube = [],[],[]
    b.eye = eye = np.array([2.,1.55,-centre])
    D = bake._cube(64)
    for day,layer in enumerate(layers):
        pic = np.zeros((side*side,3),'f')
        pic[pixels] = layer[:len(pixels)]
        b.pics.append(pic.reshape(side,side,3))
        air = bake._probe(layer[len(pixels):].reshape(-1,6,3),b.dims)
        air[...,:3] *= 1.36
        air[...,3:] *= .54
        b.air.append(air)
        got = bake._look(np.tile(eye,(len(D),1)),D,*world,rho,box,link,rho,np.zeros_like(rho),
                         np.zeros((len(v),6),'f'),np.zeros(len(v),np.int64),b.pics[-1],np.full((1,3),.36,'f'),2 if day else 0)
        if not day:
            for q in k.lamps:
                d = np.asarray(q.p)-eye
                length = max(.01,np.linalg.norm(d))
                angle = max(.014,q.r/length*.38)
                got += np.clip(1-(1-D@(d/length))/angle**2,0,1)[:,None]*np.asarray(q.c)*.38
        b.cube.append(got.reshape(6,64,64,3))
    return b


def refit(src,dst,mode='full'):
    src,dst = Path(src),Path(dst)
    if src.resolve()==dst.resolve() or mode not in ('full','trial') or (src/'deep.trr').exists():
        raise ValueError('Use an unsplit input and a separate output folder')
    dst.mkdir(parents=True,exist_ok=True)
    kit.CACHE = dst.parent/'cache'
    kit.CACHE.mkdir(exist_ok=True)
    town = lotsof.Town(src/'city.trc')
    existing = town.get(b'ROOM',rooms.ROW)
    assert not set(existing['name']) & {n.encode() for n in ROOMS}
    h = next(r for r in existing if r['front']==FRONTS[0])
    Lot = namedtuple('Lot','a d prism low')
    lot = Lot(h['o'][[0,2]].astype(float)/lotsof.S,h['along'],-1,-30000)
    stock = models()
    rows,below,builds,full = [],[],{},{}
    for name,build in ROOMS.items():
        x,y,z = OFFSETS[name]
        f = rooms.Frame(lot,0,DEEP+kit.M*y)
        f.o = f(x,0,z)[[0,2]]
        k = builds[name] = build()
        k.copies = [('kd_ab_light' if key=='kd_light' else key,*fields) for key,*fields in k.copies]
        assert len(k.seats)>=24 and all(len(n.encode())<=16 for n in stock)
        print(name,'origin',f(0,0,0),flush=True)
        s = k.site
        assert all(len(n.encode())<=16 for n,*_ in k.uses)
        print(name,len(k.lamps),'lights',len(k.solids),'solids',len(k.floors),'treads',len(k.grips),'grips',flush=True)
        rows.append((name.encode(),f(0,0,0),f.a,s.w,s.d,s.h,0,0,0,-1,s.door,6,0,0,-1))
        below.append((lot,s,f,k))
    town.put(b'ROOM',np.concatenate([existing,np.array(rows,rooms.ROW)]))
    h,surface = town.sec[b'HGHT'],town.sec[b'SURF']
    print('carve',rooms.carve(town,below),flush=True)
    town.sec[b'HGHT'],town.sec[b'SURF'] = h,surface
    town.write(dst/'city.trc')
    if mode=='full' and (src/'light1024.npz').exists():
        with np.load(src/'light1024.npz') as p:
            full.update(p)
    def pack(name,k,out):
        # Re-use the original line's models by index, including the tunnel rings.
        costs = {}
        for j,m in enumerate(out['MODL']):
            key = m['name'].item().decode()
            out['models'][key] = j
            costs[key] = (int(m['count'])+int(m['nclear']))//3
        own = sum(len(t) for *_,t in k.parts)
        total = own+sum(costs[n] for n,*_ in k.copies)
        print(name,own,'own',total,'with copies',flush=True)
        assert own<=260000 and total<700000
        b = light(name,k,stock,256 if mode=='trial' else 1024)
        if mode=='full':
            full[name] = np.stack([bake.bc6(q) for q in b.pics])
            b.pics = [q.reshape(512,2,512,2,3).mean((1,3)) for q in b.pics]
        else:
            b.pics = [q.repeat(2,0).repeat(2,1) for q in b.pics]
        # Only opaque masonry needs centring. Glass and moving leaves remain
        # in room coordinates so the renderer can draw them in later passes.
        z = .35+k.site.d/2
        for t,p,*_ in k.pieces():
            if t['group']==ROOM:
                p[:,2] += z
            assert np.abs(p).max()<=32.7,(name,p.min(0),p.max(0))
        start = len(out['DRAW'])
        i = rooms.pack(name,dict(kind='works',hours=[(0,28)]*7),k,k.site,b,{},out)
        d = out['DRAW'].pop(start)
        assert d['what']==1
        index = len(out['MODL'])
        out['MODL'].append(np.array(((name+'_shell').encode(),d['first'],d['count'],0,0,d['base'],56,0,0),rooms.MODEL))
        out['COPY'].append(np.array(((0,0,-z),1,(0,0,0,1),0xffffffff,0,index,i),rooms.COPY))
        out['PLAN'][i]['copies'][1] += 1
        for t,p,*_ in k.pieces():
            if t['group']==ROOM:
                p[:,2] -= z
    append(src/'rooms.trr',dst/'rooms.trr',builds,stock,WORDS,pack)
    if mode=='full':
        np.savez(dst/'light1024.npz',**full)


if __name__=='__main__':
    refit(*sys.argv[1:])
