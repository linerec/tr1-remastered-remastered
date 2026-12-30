"""run.py fit_x_flats OLD NEW, immediately after fit_x_mist.
Measurements in metres above the old water. SAND and FLAT overlap by one column.
RUNL per vertex: retained water in city units, bar, rock, shell bank (bytes).
JOIN per south edge: first cell drawn by flats.cpp.
"""
import os
from pathlib import Path
import sys

import numpy as np
from numpy import sin, cos, exp
from scipy import ndimage as nd

import addcar
import beach_plan as plan
from fit_b_quay import HOLD, Kit, Ready, IRON, ZINC, TEAL
from fit_b_sand import M, K, LOW, NI, NJ, I0
from fit_j_ground import smooth
from pack import MESH, THING, VERTEX

N = 2*NI-1
BED = -4260
I, J = np.mgrid[:N, :NJ]
U, V = (I+I0)/4, J/8
X = (U-np.array([plan.wall(v) for v in V[0]]))/K
Z = V/K
JOIN = (X[:-1,:-1] >= 44.8+.51*sin(V[:-1,:-1]*.29)).argmax(0).astype('<i2')


def at(y, x, z):
    a, b = np.asarray(x)/256-I0, np.asarray(z)/128
    i, j = a.astype(int).clip(0,N-2), b.astype(int).clip(0,NJ-2)
    f, g = a-i, b-j
    return np.where((a<0)|(a>=N-1)|(b<0)|(b>=NJ-1), BED,
                    (1-np.maximum(f,g))*y[i,j]+np.maximum(f-g,0)*y[i+1,j]+
                    np.maximum(g-f,0)*y[i,j+1]+np.minimum(f,g)*y[i+1,j+1])


def limit(y):
    # The lower envelope of cones with rise 26 units per edge. A second
    # pass from below would flatten the deepest parts of tidal pools.
    for h in (y,y.T):
        n = np.arange(len(h))[:,None]*26
        h[:] = np.minimum.accumulate(h-n,axis=0)+n
        h[:] = np.minimum.accumulate((h+n)[::-1],axis=0)[::-1]-n
    return y


def terrain(old, piles):
    x, z = X, Z
    # Independent bends in the two systems of bars. In the gaps a narrow
    # channel meanders across the tidal slope, cutting through the crowns.
    bend = 2.2*sin(.092*z+.063*x)+1.65*cos(.21*z-.047*x)+.46*sin(.33*z+.19*x)
    phase = (x+bend)*.344+1.36*sin(.024*x+.066*z)+.29*cos(.15*x-.14*z)
    throat = abs(sin(.084*z+.69*sin(.098*x)+.3*cos(.23*x+.11*z)))
    gap = smooth((.39-throat)/.33)
    bar = .5+.5*cos(phase)
    wave = (.19+.036*cos(.07*x-.22*z))*(bar-.5)*(1-gap)-gap*.084
    h = -.899-.0127*(x-55)+wave+.025*sin(.129*z+.13*x)+.009*sin(.74*z+.53*x)
    shell = exp(-((x-87-2.1*sin(.43*z)-.38*(z-95))/2.6)**2-((z-95)/13)**2)
    ledge = np.hypot((x-78-2.9*sin(.34*z)-.27*(z-126))/4.3,(z-126)/8.5)
    rock = smooth((1.18-ledge+.11*cos(.98*x+.55*z)+.08*sin(2*z))/ .46)
    h += shell*.103+rock*(.225+.046*sin(2.6*x+.5*z)+.043*cos(2*z))
    h -= .16*exp(-((ledge-1.17)/.26)**2)
    for u,v in piles:
        i,j = round(u*4)-I0,round(v*8)
        if i<0 or i>=N: continue
        sl = np.s_[max(0,i-6):i+7,j-9:j+10]
        r = ((U[sl]-u)/(1.24*K))**2+((V[sl]-v)/(.91*K))**2
        h[sl] -= .158*exp(-r)
    # Off the harbour the old ramp already falls away. Ease into it.
    north = smooth((V-94)/21)
    h -= north*(1.94-.86*smooth((x-50)/47))
    h += (BED/M-LOW/M-h)*smooth((x-159+3*sin(.09*z)+1.7*cos(.21*z))/34)
    reach = smooth((V-1.8-.62*sin(.11*x)-.33*cos(.26*x))/8.6)*smooth((117-V-.73*cos(.12*x))/11)
    # Softly join the original slope, including the wreck's retaining rim.
    existing = np.full(x.shape,BED,dtype=float)
    existing[:NI] = old
    y = existing + smooth((x-44)/10)*(LOW+h*M-existing)
    y += (BED-y)*(1-reach)*smooth((x-43)/20)
    y = np.clip(y,BED,0)
    y[(existing==BED)&(x<47)] = BED
    y[-1] = BED
    y[:,0] = y[:,-1] = BED
    # The buried inland edge of the old grid must not cut the beach.
    slope = limit(np.where(x<40,0,2*np.rint(y/2)).astype(int))
    y = np.where(x>=40,slope,existing).astype('<i2')
    # The old beach has a steep drop at each end. Feather the change
    # landward there, under water, as well as along the coast.
    apron = (x<40)&(x>=34)&((V<6)|(V>103))
    lower = limit(np.where(x<34,0,2*np.rint(existing/2)).astype(int))
    y[apron] = (2*np.rint((existing+(lower-existing)*smooth((x-34)/6))/2))[apron]
    # Flood out from the seaward and side boundaries to the lowest spill
    # point in each depression. A water surface is level across its pool.
    fill = np.where((I==N-1)|(J==0)|(J==NJ-1),y,0).astype('<i2')
    for _ in range(700):
        q = np.maximum(y,nd.minimum_filter(fill,3))
        if np.array_equal(fill,q): break
        fill = q
    else: raise ValueError('spill not found')
    left = np.where(X>=44, np.clip(fill-y,0,65),0)
    # Also record the water behind the existing groyne and wreck lips.
    # Their own horizontal water meshes are retained on the dry side of JOIN.
    from fit_b_sand import GROYNES
    a,b = plan.WRECK
    dx,dz = (U-a)/K,(V-b)/K
    bowls = np.hypot((dx-.18*dz+.36*sin(.81*dz))/3.45,dz/np.where(dz>0,7.68,9.))<1.02
    for a,b,c,s,length in GROYNES:
        dx,dz = (U-a)/K,(V-b)/K
        along,off = dx*c+dz*s,dz*c-dx*s
        bowls |= np.hypot((along-.727*length)/4.4,(off-2.23+.13*sin(x))/1.14)<1.01
    left[bowls] = np.clip(-2464-y[bowls],0,255)
    run = np.stack([left,255*bar*(1-gap),255*rock,255*shell],2).round().astype('u1')
    for axis in (0,1):
        mask = np.minimum(X[:-1],X[1:]) if not axis else np.minimum(X[:,:-1],X[:,1:])
        step = abs(np.diff(y,axis=axis))[mask>=40]
        print('step',axis,step.max(),(step>26).sum())
        assert step.max()<=26
    print('height at 45,55,100,165 m', [round(np.median(y[(abs(X-d)<.3)&(V>10)&(V<95)]-LOW)/M,3) for d in (45,55,100,165)])
    print('retained water > 3cm, square metres',int((left>13).sum()*256*128/M**2))
    return y, run


def placements(head,sec):
    things = np.frombuffer(sec[b'THNG'],THING)
    labels = sec[b'PNAM'].decode().split(chr(0))
    out = {}
    for i,name in enumerate(labels):
        if name.startswith(('bq_iron','bq_landing','shore_groyne','shore_return','way_tide','shore_buoy','shore_float','mud.0.','beach.0.')):
            for t in things[things['mesh']==i+head[3]]:
                if t['scale']: out[name] = t
    return out


def axes(t):
    a = t['yaw']*np.pi/32768
    return np.array([[cos(a),sin(a)],[sin(a),-cos(a)]])


def foundations(props):
    for name,t in props.items():
        if not name.startswith('bq_iron'): continue
        for j in range(10):
            x = 6+(int(name[7:])+j)*4.65
            n,w = (17,21) if x>=188 else (11,13) if 108<=x<=128 else (5,5.5)
            for z in np.linspace(.76-w,w-.76,n):
                yield t['p'][::2]/1024+np.array([j*4.65,z])@axes(t)*K


def fittings(sec,props,y):
    # Add to the actual prop at both distances, so moving the float or
    # buoy carries its chain. Keep both kinds of grip in step with the iron.
    ladders = np.frombuffer(sec[b'LADR'],'<f4').reshape(-1,5).copy()
    kits = {}
    fixed = {}
    for tag in (b'WGRP',b'HOLD'):
        grips = np.frombuffer(sec[tag],HOLD).copy()
        for i in np.flatnonzero(grips['kind']==2):
            a = grips['a'][i]
            x,h,z = a
            if not (345<x/1024<439 and 70<z/1024<88 and -2850<h<-2700): continue
            low = float(at(y,x,z))-55
            if h<=low: continue
            a[1] = low
            key = round(x),round(z)
            if key in fixed: continue
            fixed[key] = low
            seen = np.hypot(ladders[:,0]-x,ladders[:,1]-z)<5
            ladders[seen,3] = low
            prefix = 'bq_iron' if seen.any() else 'way_tide'
            if not seen.any():
                from fit_j_line2 import pier
                pts = pier()
                name = 'way_tide'+str(np.argmin(np.linalg.norm((pts[:-1]+pts[1:])[:,::2]*.5-[x,z],axis=1)))
            if seen.any():
                name = min((k for k in props if k.startswith(prefix)),
                           key=lambda k: abs((([x,z]-props[k]['p'][::2])@axes(props[k]))[0]/M-21))
            t = props[name]
            p = ([x,z]-t['p'][::2])@axes(t)/M
            d = grips['n'][i]@axes(t)
            e = np.array([-d[1],d[0]])/np.linalg.norm(d)
            kit = kits.setdefault(name,Kit(True))
            def point(a,b):
                u,v = p+a*e
                return (u,(b-t['p'][1])/M,v)
            for side in (-1,1):
                off = side*(.278 if seen.any() else .29)
                kit.tube([point(off,low),point(off,h+12)],.041 if seen.any() else .032,ZINC,7)
            for b in np.arange(h-60,low,-.289*M):
                kit.bars([point(-.29,b)],[point(.29,b)],.041,IRON)
            print(name,'ladder',round(x/1024,2),round(z/1024,2),'+',round((h-low)/M,2),'m')
        sec[tag] = grips.tobytes()
    sec[b'LADR'] = ladders.tobytes()
    for n,(u,v) in enumerate(plan.BUOYS):
        name = 'shore_buoy'+str(n)
        if name not in props: name = 'shore_float'
        t = props[name]
        x,z = (np.array([u,v])*1024-t['p'][::2])@axes(t)/M
        k = kits.setdefault(name,Kit(True))
        print(name,'chain',u,v)
        for i in range(36):
            a = np.arange(10)*np.pi/5
            f = .027*cos(a)
            g = -.054+.053*sin(a)-.081*i
            r = .14*sin(.098*i)
            k.tube(np.stack([x+r+f*(i%2),g,z+f*(1-i%2)],1),.009,IRON,4,closed=True)

    return kits

def rebuild(head,sec,props,kits,old,y):
    mesh = np.frombuffer(sec[b'MESH'],MESH).copy()
    verts,idx = np.frombuffer(sec[b'VERT'],VERTEX),np.frombuffer(sec[b'INDX'],'<u4')
    vs,ts = [sec[b'VERT']],[sec[b'INDX']]
    nv,nt = len(verts),len(idx)
    dx,dz = np.gradient(y.astype(float),256,128)
    for name,t in props.items():
        shore = name.startswith(('beach.0.','mud.0.'))
        if not shore and name not in kits: continue
        m = mesh[t['mesh']]
        start,counts,base = m['first'].copy(),m['count'].copy(),int(m['base'])
        m['base'] = nv
        if shore:
            assert t['yaw']==0 and m['scale']==2
            a,b = map(int,(start[0],counts[0]))
            tri = idx[a:a+b].reshape(-1,3)
            used,ii = np.unique(tri.ravel(),return_inverse=True)
            v = verts[used+base].copy()
            p = v['p']*[2,2,-2]+t['p']
            i,j = np.rint(p[:,0]/256-I0).astype(int),np.rint(p[:,2]/128).astype(int)
            corner = (abs(p[:,0]-(i+I0)*256)<1.5)&(abs(p[:,2]-j*128)<1.5)&(abs(p[:,1]-old[i,j])<2.5)
            face = ii.reshape(-1,3)
            keep = ~corner[face].all(1)|(i[face].min(1)<JOIN[j[face].min(1).clip(0,NJ-2)])
            tri = face[keep]
            adjust = corner & (X[i,j]>=34)
            r,s = i[adjust],j[adjust]
            v['p'][adjust,1] = (y[r,s]-t['p'][1])/2
            n = np.stack([-dx[r,s],np.ones(len(r)),dz[r,s]],1)
            v['n'][adjust] = np.rint(n*(127/np.linalg.norm(n,axis=1))[:,None])
            used,ii = np.unique(tri.ravel(),return_inverse=True)
            v = v[used]
            tri = ii.ravel().astype('<u4')
            vs.append(v.tobytes())
            ts.append(tri.tobytes())
            m['first'][:2],m['count'][:2] = nt,len(tri)
            nv += len(v)
            nt += len(tri)
            continue
        # Some short buoy models use very fine quantisation.
        extra = Ready(kits[name].arrays())
        scale = max(float(m['scale']),np.abs(extra.arrays()[0]).max()/32000)
        v,tri = extra.finish(scale)[:2]
        pos = [v['p'].astype(float)*scale]
        vs.append(v.tobytes())
        nv += len(v)
        for lod in range(2):
            a,b = map(int,(start[lod],counts[lod]))
            used,ii = np.unique(idx[a:a+b],return_inverse=True)
            d = verts[used+base].copy()
            d['p'] = np.rint(d['p'].astype(float)*m['scale']/scale)
            pos.append(d['p'].astype(float)*scale)
            k = np.r_[ii.ravel()+nv-int(m['base']),tri.ravel()].astype('<u4')
            m['first'][lod],m['count'][lod] = nt,len(k)
            vs.append(d.tobytes())
            ts.append(k.tobytes())
            nv += len(d)
            nt += len(k)
        m['first'][2],m['count'][2] = m['first'][1],m['count'][1]
        p = np.vstack(pos)
        m['scale'] = scale
        m['c'] = (p.min(0)+p.max(0))/2
        m['r'] = np.linalg.norm(p-m['c'],axis=1).max()+3
    sec[b'MESH'] = mesh.tobytes()
    sec[b'VERT'],sec[b'INDX'] = b''.join(vs),b''.join(ts)


def atlas(src,dst,y):
    from fit_shore import grid
    a = np.empty((2048,2048,4),'u1')
    with (src/'shore.bin').open('rb') as f:
        assert f.read(8)==b'SHORE001'
        for row in a.reshape(64,32,64,32,4).transpose(0,2,1,3,4):
            for tile in row:
                c = f.read(4)
                tile[:] = np.frombuffer(c,'u1') if any(c) else np.frombuffer(f.read(4096),'u1').reshape(tile.shape)
    depth = (LOW-.5*(y[:-1,1::2]+y[1:,1::2]))/M
    field = a[:512,I0:I0+N-1].transpose(1,0,2)
    mask = X[:-1,1::2]>40
    field[:,:,1][mask] = grid(depth,-2,6)[mask]
    field[:,:,2][mask] = grid(-np.clip((2.8-depth)/1.6,0,1),-1,1)[mask]
    with (dst/'shore.bin.new').open('wb') as f:
        f.write(b'SHORE001')
        for row in a.reshape(64,32,64,32,4).transpose(0,2,1,3,4):
            for tile in row:
                c = tile[0,0]
                f.write(c.tobytes() if c.any() and (tile==c).all() else bytes(4)+tile.tobytes())
    os.replace(dst/'shore.bin.new',dst/'shore.bin')


def main(src,dst):
    assert src.resolve()!=dst.resolve()
    dst.mkdir(exist_ok=True,parents=True)
    head,order,sec = addcar.load(src/'city.trc')
    props = placements(head,sec)
    old = np.frombuffer(sec[b'SAND'],'<i2').reshape(NI,NJ)
    piles = list(foundations(props))
    assert len(piles)==400
    y,run = terrain(old,piles)
    kits = fittings(sec,props,y)
    rebuild(head,sec,props,kits,old,y)
    sec[b'SAND'] = y[:NI].tobytes()
    import shore_models
    models,rows = shore_models.pack()
    for k,stride,data in ((b'FLAT',2,y[NI-1:]),(b'RUNL',4,run),(b'JOIN',2,JOIN),
                          (b'SHLF',16,models),(b'SROW',24,rows)):
        assert k not in sec
        order.append((k,stride))
        sec[k] = bytes(data)
    atlas(src,dst,y)
    addcar.save(str(dst/'city.trc'),head,order,sec)


if __name__=='__main__':
    main(*map(Path,sys.argv[1:]))
