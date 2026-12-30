"""run.py fit_rides OLD_FOLDER NEW_FOLDER. Only city.trc changes."""
import sys
from pathlib import Path
import numpy as np
import addcar
import bodies
import kit
from lotsof import PRISM
from pack import CHNK, MESH, THING, VERTEX
import seaside_rides as shop

# Ride in city_rides.cpp: three static anchors, the moving parts, then 24 horses.
anchors = ('gallopers', 'helter', 'wheel_frame')
parts = ('wheel_rim', 'wheel_car', 'spindle', 'crank', 'mat', 'bar', 'rope', 'gate')


def make(name):
    def build(fine):
        k = kit.Kit(fine)
        if name in shop.names:
            shop.horse(k, shop.names.index(name))
        else:
            getattr(shop, name)(k)
        p, n, m, ao, uv, tri = k.arrays()
        assert np.isfinite(n).all() and np.isfinite(p).all()
        if fine:
            ao = kit.lighten(p/434, n, tri, ao, 2.3, name in anchors, 10, floor=.42)
        return kit.Ready((p,n,m,ao,uv,tri))
    return addcar.lods(build)


def foundations(sec, found):
    # Keep ownership numbers stable for HOLD and the ship. The remaining
    # core fits inside the taper. The two long wheel blockers become pads
    # inside the actual concrete shoes; the legs are in the runtime query.
    pr = np.frombuffer(sec[b'PRSM'], PRISM).copy()
    ring = np.frombuffer(sec[b'RING'], '<f4').reshape(-1,2).copy()
    for name in anchors[1:]:
        t = found[name]
        a = t['yaw']*np.pi/32768
        rot = np.array([[np.cos(a),np.sin(a)],[np.sin(a),-np.cos(a)]])
        center = t['p'][[0,2]]
        for j in np.flatnonzero(np.abs(pr['low']-t['p'][1])<434):
            row = pr[j]
            if row['count'] not in (4,10):
                continue
            p = ring[row['first']:row['first']+row['count']]
            q = (p-center)@rot/434
            x,z = q.mean(0)
            if name == 'helter' and np.hypot(x,z)<.05 and abs(np.linalg.norm(q[0])-3.3)<.05:
                p[:] = center+q@rot*434*.53
                row['high'] = row['low']+11.8*434
            elif name == 'wheel_frame' and abs(abs(x)-8.2)<.05 and abs(z)<.05 and abs(np.ptp(q[:,1])-12)<.05:
                p[:] = center+((q-(x,0))*(.7,.12)+(np.sign(x)*8,4.86))@rot*434
                row['high'] = t['p'][1]+.7*434
            else:
                continue
            print(name, 'refitted PRSM', j)
    sec[b'PRSM'], sec[b'RING'] = pr.tobytes(), ring.tobytes()


def fit(src, dst):
    if src.resolve() == dst.resolve():
        raise ValueError('use separate input and output folders')
    head, order, sec = addcar.load(src/'city.trc')
    names = [n.decode() for n in sec[b'PNAM'].split(b'\0')[:-1]]
    first, last = head[3:5]
    mesh = np.frombuffer(sec[b'MESH'], MESH).copy()
    things = np.frombuffer(sec[b'THNG'], THING).copy()
    body = np.frombuffer(sec[b'BODY'], bodies.BODY).copy()
    assert len(names) == last-first == len(body)
    found = {}
    for name in anchors:
        j, = np.flatnonzero(things['mesh']==first+names.index(name))
        t = found[name] = things[j]
        print(name, 'at', t['p'], 'blocks', t['p']/1024, 'yaw', int(t['yaw'])*360/65536, 'scale',t['scale']/4096)
        if name=='gallopers':
            t['far'] = 0  # drawn by city_moves along with the horses
    sec[b'THNG'] = things.tobytes()
    foundations(sec,found)
    labels = list(anchors+parts)+shop.names
    keys = labels[:5]+['ride_'+name.lower() for name in labels[5:]]
    machine_count = len(keys)
    mills = 'grip_windmill_0' in names
    if mills:
        labels.extend(['sails','mast'])
        keys.extend(['ride_sails','grip_windmill_0'])
    extra = [n for n in keys if n not in names]
    if extra:
        assert all(n.startswith('ride_') for n in extra)
        names.extend(extra)
        mesh = np.concatenate([mesh[:last],np.zeros(len(extra),MESH),mesh[last:]])
        body = np.concatenate([body,np.zeros(len(extra),bodies.BODY)])
        chunks = np.frombuffer(sec[b'CHNK'], CHNK).copy()
        chunks['mesh'] += len(extra)
        sec[b'CHNK'] = chunks.tobytes()
        sec[b'PNAM'] = b''.join(n.encode()+b'\0' for n in names)
        head[4] += len(extra)
    ids = [names.index(n) for n in keys]
    vs, ix = [sec[b'VERT']], [sec[b'INDX']]
    nv, ni = len(vs[0])//VERTEX.itemsize, len(ix[0])//4
    for k, name in zip(ids,labels):
        row = mesh[first+k]
        if name!='mast':
            body[k] = np.zeros((), bodies.BODY)
        pair, scale = make(name)
        base = int(row['base'])
        same = abs(row['scale']-scale)<1e-6
        vertices, indices, points, offset = [], [], [], 0
        for lod, (v, i) in enumerate(pair):
            a = (base+offset)*VERTEX.itemsize
            b = int(row['first'][lod])*4
            vb, ib = v.tobytes(), (i+offset).astype('<u4').tobytes()
            same = same and len(i)==row['count'][lod] and vs[0][a:a+len(vb)]==vb and ix[0][b:b+len(ib)]==ib
            vertices.append(vb)
            indices.append(ib)
            points.append(v['p'].astype(float)*scale)
            offset += len(v)
        if not same:
            row['base'], row['scale'] = nv,scale
            for lod in range(2):
                row['first'][lod], row['count'][lod] = ni,len(indices[lod])//4
                vs.append(vertices[lod])
                ix.append(indices[lod])
                ni += len(indices[lod])//4
            nv += offset
            row['first'][2],row['count'][2] = row['first'][1],row['count'][1]
            p = np.concatenate(points)
            row['c'], row['r'] = (p.min(0)+p.max(0))/2,np.linalg.norm(np.ptp(p,0))/2
        row['near'] = ((34 if name in anchors or name=='wheel_rim' else 26)*434,900*1024,0)
        print(name, 'triangles', row['count'][:2]//3)
    if mills:
        if b'SAIL' not in sec:
            order.append((b'SAIL',4))
        sec[b'SAIL'] = np.array(ids[-2:],'<u4').tobytes()
    # Give the roof finds a shaft and a head. Separate beached boats from
    # their moving sisters so the tide never leaves a fixed wall on water.
    parts0 = np.frombuffer(sec[b'PART'],bodies.PART)
    box = bodies.box
    hull = bodies.fixed('wood',box(-1.87,-.22,-.49,1.82,.242,.49),
                        box(-1.36,.12,-.742,1.25,.48,-.578),box(-1.36,.12,.578,1.25,.48,.742),
                        box(-1.94,0,-.482,-1.53,.5,.482),box(1.28,0,-.441,1.98,.612,.441))
    for item in ('grip_weathercock_0','grip_windmill_0','boat_row'):
        if item not in names:
            continue
        k=names.index(item)
        if item=='boat_row':
            still='ride_beached'
            if still not in names:
                names.append(still)
                cut=head[4]
                mesh=np.concatenate([mesh[:cut],mesh[first+k:first+k+1],mesh[cut:]])
                body=np.concatenate([body,np.zeros(1,bodies.BODY)])
                chunks=np.frombuffer(sec[b'CHNK'],CHNK).copy()
                chunks['mesh']+=1
                sec[b'CHNK']=chunks.tobytes()
                head[4]+=1
                sec[b'PNAM']+=still.encode()+b'\0'
            rows=(things['mesh']==first+k)&((things['flags']&0x4000)==0)&(things['p'][:,2]<119*1024)&(things['far']>0)
            k=names.index(still)
            things['mesh'][rows]=first+k
            sec[b'THNG']=things.tobytes()
            shape=hull
        else:
            shape=bodies.fixed('steel',bodies.drum(.088,0,1.32),box(-.54,.832,-.091,.54,1.86,.174))
        if body[k]['kind']:
            continue
        bodies.TABLE['ride_fit']=shape
        b, extra_parts=bodies.tables({'ride_fit':None})
        del bodies.TABLE['ride_fit']
        b['first']=len(parts0)
        body[k]=b[0]
        parts0=np.concatenate([parts0,extra_parts])
    sec[b'PART']=parts0.tobytes()
    if b'RIDE' not in sec:
        order.append((b'RIDE',4))
    sec.update({b'MESH':mesh.tobytes(), b'BODY':body.tobytes(), b'VERT':b''.join(vs), b'INDX':b''.join(ix),
                b'RIDE':np.array(ids[:machine_count],'<u4').tobytes()})
    dst.mkdir(parents=True,exist_ok=True)
    addcar.save(str(dst/'city.trc'),head,order,sec)


if __name__=='__main__':
    fit(*map(Path,sys.argv[1:]))

