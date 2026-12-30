"""run.py fit_cable_line OLD NEW. The festival ropeway between the halls."""
import math
import sys
from pathlib import Path

import numpy as np

import cable_kit as kit
import rope_line as line
import holds
import traffic
from mesh import MAT
from pack import CHNK, MESH, THING
from toykit import Toys
from rope_line import M


PLAT = np.dtype([('a','<3f4'),('b','<3f4'),('half','<f4'),('thick','<f4'),('surface','<u4'),('pad','<3u4')])


class Line(Toys):
    def __init__(self, old):
        super().__init__(old, checks='off')
        self.levels = {}
        self.start = self.head[4]

    def model(self, name, kits, distances):
        """Three levels share a scale and one base vertex. Keep only referenced corners."""
        scale = max(1/16, max(np.abs(k.arrays()[0]).max() for k in kits)/32000.)
        vs, ts, base = [], [], 0
        for k in kits:
            v,t,_ = k.finish(scale)
            used, back = np.unique(t,return_inverse=True)
            assert len(used), name
            vs.append(v[used])
            ts.append(back.ravel().astype('<u4')+base)
            base += len(used)
        j = self.start+len(self.models)
        v = np.concatenate(vs)
        self.models.append((name,v,np.concatenate(ts),scale))
        flags = 0x20000 | (8 if MAT['carglass'] in v['m'] else 0)
        counts = np.array([len(t) for t in ts])
        self.levels[j] = counts, np.array(distances)*M, flags
        print(name, *(counts//3))
        return j

    def place(self, j, p, angle=0., tint=0xffffffff):
        q = np.zeros((),THING)
        q['p'],q['scale'],q['tint'],q['far'] = p*M,4096,tint,self.levels[j][1][2]
        q['yaw'] = round(angle*32768/math.pi)%65536
        q['mesh'],q['seed'] = j,0x43410000+len(self.props)
        self.props.append(q)

    def finish(self):
        if self.closed:
            return
        super().finish()
        s = self.sec
        meshes = np.frombuffer(s[b'MESH'], MESH).copy()
        for j,(counts,edges,flags) in self.levels.items():
            m = meshes[j]
            m['first'] = m['first'][0]+np.cumsum(counts)-counts
            m['count'],m['near'],m['flags'] = counts,edges,flags
        s[b'MESH'] = meshes.tobytes()
        if not self.props:
            return
        spans = np.frombuffer(s[b'GDS3'],'<u4').reshape(-1,2).copy()
        chunks = np.frombuffer(s[b'CHNK'],CHNK).copy()
        free, = np.nonzero(spans[:,1]==0)
        if not len(free):
            raise ValueError('No free GDS3 spans for the ropeway')
        # Leave room for other steps. Group neighbouring things in route order.
        groups = np.array_split(np.arange(len(self.props)),min(6,len(free),len(self.props)))
        for group in groups:
            mid = np.mean([self.props[i]['p'] for i in group],axis=0)
            pick = free[np.linalg.norm(chunks['c'][free]-mid,axis=1).argmin()]
            free = free[free!=pick]
            spans[pick] = len(self.things)+group[0],len(group)
            c = chunks[pick]
            for i in group:
                q = self.props[i]
                m = meshes[q['mesh']]
                r = m['r']+np.linalg.norm(m['c'])+M
                c['r'] = max(c['r'],np.linalg.norm(q['p']-c['c'])+r)
                c['high'] = max(c['high'],q['p'][1]+r)
                c['low'] = min(c['low'],q['p'][1]-r)
        s[b'GDS3'],s[b'CHNK'] = spans.tobytes(),chunks.tobytes()


def cabins(town):
    models = [kit.cabin(i) for i in range(3)]
    return {n:town.model(n,[m[n] for m in models],(38,165,1100)) for n in models[0]}


def towers(town):
    for row in line.pylons():
        o = np.array([row['u']*line.B,row['rope'],row['v']*line.B])
        d = row['way']
        angle = math.atan2(-d[0],d[1])
        ground = town.ground(*(o[::2]*M))/M
        levels = [kit.pylon(row,i,ground) for i in range(3)]
        j = town.model('cable_pylon_%02d'%row['number'],[t.k for t in levels],(64,210,1500))
        town.place(j,o,angle)
        yield row,o,levels[0]


def wires(town):
    for i,span in enumerate(kit.spans()):
        levels,origins = zip(*(kit.rope(span,lod) for lod in range(3)))
        j = town.model('cable_wire_%02d'%(i+1),levels,(75,235,1500))
        town.place(j,origins[0])
        yield span[0]


def check(row,o,t,path):
    """Check the climbing capsule, both exits and the space swept by the bowl and roof."""
    d = row['way']
    delta = path[:,::2]-o[::2]
    along = delta@d
    across = delta@line.right(d)
    runs = []
    for side in (-kit.G,kit.G):
        use = (abs(along)<7)&(abs(across-side)<.01)
        z = along[use]
        order = np.argsort(z)
        assert len(z)>=6
        runs.append((z[order],path[use,1][order]-o[1]))
    # On these straight reaches the x gap is constant. Bound the rope over
    # the full depth of every triangle, including a radius before and behind.
    p,_,_,_,_,tri = t.k.arrays()
    p = p[tri]*[1/M,1/M,-1/M]
    a,b = p.min(1),p.max(1)
    walls = np.array([[*a,*b,r,l,h] for a,b,r,l,h,_ in t.walls])
    start,end = walls[:,:2],walls[:,2:4]
    direction = end-start
    length = np.linalg.norm(direction,axis=1)
    axis = direction/length[:,None]
    half = walls[:,4]
    width = abs(axis[:,::-1])*half[:,None]
    lo,hi = np.minimum(start,end)-width,np.maximum(start,end)+width
    for u,v,r,h in t.plats:
        a = np.vstack([a,u-(0,h,r)])
        b = np.vstack([b,v+(0,0,r)])
    a = np.vstack([a,np.column_stack([lo[:,0],walls[:,5],lo[:,1]])])
    b = np.vstack([b,np.column_stack([hi[:,0],walls[:,6],hi[:,1]])])
    gap = kit.G-np.maximum(abs(a[:,0]),abs(b[:,0]))
    near = gap<line.WIDE+.25
    z0,z1 = a[:,2]-line.WIDE-.25,b[:,2]+line.WIDE+.25
    extrema = [np.interp(q,z,h) for z,h in runs for q in (z0,z1)]
    top = np.maximum.reduce(extrema)
    low = np.minimum.reduce(extrema)
    for z,h in runs:
        for q,y in zip(z,h):
            inside = (z0<=q)&(q<=z1)
            top[inside] = np.maximum(top[inside],y)
            low[inside] = np.minimum(low[inside],y)
    overlap = (b[:,1]>=low-line.UNDER)&(a[:,1]<=top-line.ROOF)
    assert not np.any(near&overlap), (t.number, a[near&overlap][:4], b[near&overlap][:4])

    def clear(x,z,foot,head):
        rel = [x,z]-start
        along = (rel*axis).sum(1)
        across = abs(rel[:,0]*axis[:,1]-rel[:,1]*axis[:,0])
        distance = np.hypot(np.maximum(0,np.maximum(-along,along-length)),np.maximum(across-half,0))
        hit = (walls[:,5]<head)&(walls[:,6]>foot+.005)
        return distance[hit].min(initial=10.)

    def landing(x,z,y):
        return any(u[0]<=x<=v[0] and abs(z-u[2])<=r and abs(y-u[1])<.01 for u,v,r,_ in t.plats)

    ladders = [h for h in t.holds if h[2]==holds.LADDER]
    assert len(ladders)==2+t.water
    margins = []
    for foot,head,_,_,n in ladders:
        out = n[1]
        at = head[2]+out*101/M
        lip = head[2]-out*192/M
        y = head[1]
        assert landing(0,lip,y)
        margins.append(clear(0,at,foot[1],y))
        for v in np.linspace(at,lip,15):
            margins.append(clear(0,v,y,y+762/M))
    # From the main landing around either upright to the second ladder.
    for side in (-1,1):
        route = [(0,-.54),(.76*side,-.61),(.76*side,.84),(0,.80)]
        for u,v in zip(route,route[1:]):
            for x,q in np.linspace(u,v,20):
                assert landing(x,q,kit.WALK)
                margins.append(clear(x,q,kit.WALK,kit.WALK+762/M))
    print('pylon',t.number,'ladders',len(ladders),'climb radius %.3f'%min(margins),
          'lane %.3f'%min(gap[overlap]),'sheaves',t.wheels,'mean bend %.2f'%(t.bend/t.wheels))
    assert min(margins)>=94/M and t.bend/t.wheels<=4.5


def square(town,o,d):
    """Keep the memorial seat in Exchange Square. Slide it along the slats,
    then bow the one passing footpath away from the foot of the ladder."""
    centre = o[::2]*M
    sec = town.sec
    near, = np.nonzero(np.linalg.norm(town.things['p'][:,::2]-centre,axis=1)<1.6*M)
    for i in near:
        seat = town.things[i]
        if 'memorial_seat' not in town.names[int(seat['mesh'])-town.head[3]]:
            continue
        angle = float(seat['yaw'])*math.pi/32768
        axis = np.array([math.cos(angle),math.sin(angle)])
        seat['p'][::2] += math.copysign(1.71*M,d@axis)*axis
        seat['p'][1] = town.ground(*seat['p'][::2])
        print('Exchange Square seat moved along its length 1.71 m')
    ways = np.frombuffer(sec[b'WWAY'],traffic.WAY).copy()
    points = np.frombuffer(sec[b'WPNT'],'<u2').reshape(-1,4).copy()
    local = (points[:,:2].astype(float)*8-centre)/M
    close = np.linalg.norm(local,axis=1)
    changed = 0
    for way in ways:
        start = int(way['first'])
        ids = np.arange(start,start+int(way['count']))
        if len(ids)<3 or min(close[ids])>1.5:
            continue
        # Leave the nodes and the entrances exactly where they were.
        inner = ids[1:-1]
        normal = line.right(local[ids[-1]]-local[ids[0]])
        normal /= np.linalg.norm(normal)
        if normal@local[ids[len(ids)//2]]<0:
            normal = -normal
        shift = .67*np.clip((3.15-close[inner])/1.85,0,1)
        points[inner,:2] = np.rint(points[inner,:2]+shift[:,None]*normal*M/8)
        narrow = inner[shift>0]
        points[narrow,2:] = np.minimum(points[narrow,2:],int(.38*M))
        path = points[ids,:2].astype(float)*8
        way['length'] = np.linalg.norm(np.diff(path,axis=0),axis=1).sum()
        changed += len(narrow)
    print('footpath samples moved',changed)
    sec[b'WWAY'],sec[b'WPNT'] = ways.tobytes(),points.tobytes()


def contacts(town):
    plat,grips,lights = [],[],[]
    path,_ = line.loop()
    for row,o,t in towers(town):
        d = row['way']
        frame = np.array([line.right(d),d])
        def world(p):
            x,z = p[::2]@frame
            return (o+[x,p[1],z])*M
        check(row,o,t,path)
        if row['number']==2:
            square(town,o,d)
        for a,b,r,y,h,m in t.walls:
            town.collision.append(((o[::2]+a@frame)*M,(o[::2]+b@frame)*M,r*M,(o[1]+y)*M,(o[1]+h)*M,m))
        for a,b,r,h in t.plats:
            plat.append((world(a),world(b),r*M,h*M,1,(0,0,0)))
        for a,b,kind,width,n in t.holds:
            grips.append((world(a),world(b),n@frame,kind,holds.TOP|holds.SOUND,width*M,holds.NONE,0))
        for p,r,*colour in t.lights:
            lights.append((*world(p),round(r*M),*colour))
    # A balance line, with the same slope as each piece of steel. No wall
    # across the moving grip. Every segment shares the previous endpoint.
    for span in wires(town):
        for a,b in zip(span,span[1:]):
            a,b = (a+kit.WIRE*kit.Y)*M,(b+kit.WIRE*kit.Y)*M
            w = kit.WIRE*M
            plat.append((a,b,w,2*w,1,(0,0,0)))
            grips.append((a,b,(0,0),holds.BEAM,holds.TOP|holds.SOUND,2*w,holds.NONE,0))
    sec = town.sec
    floors = np.frombuffer(sec[b'PLAT'],PLAT)
    # The liner counts its platforms from the end.
    end = len(floors)-int(np.frombuffer(sec[b'SHIP'],'<u4')[0])
    sec[b'PLAT'] = np.concatenate([floors[:end],np.array(plat,PLAT),floors[end:]]).tobytes()
    h = np.concatenate([np.frombuffer(sec[b'HOLD'],holds.HOLD),np.array(grips,holds.HOLD)])
    cell = ((h['a']+h['b'])[:,::2]/8192).astype(int)
    index = cell[:,0]+128*cell[:,1]
    order = np.argsort(index,kind='stable')
    sec[b'HOLD'] = h[order].tobytes()
    sec[b'HCEL'] = np.searchsorted(index[order],np.arange(129*129)).astype('<u4').tobytes()
    sec[b'LAMP'] += np.array(lights,'<f4').tobytes()
    print('added',len(plat),'PLAT',len(town.collision),'WALL',len(grips),'HOLD',len(lights),'LAMP')


def fit(old,new):
    town = Line(old)
    cabins(town)
    contacts(town)
    town.props.sort(key=lambda q:-q['p'][2])
    town.save(new)


if __name__ == '__main__':
    fit(*map(Path,sys.argv[1:]))

