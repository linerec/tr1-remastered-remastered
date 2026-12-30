"""run.py fit_s_builds OLD NEW. Renew named landmarks and turn the school addresses into schools."""
import math
from pathlib import Path
import sys

import numpy as np
import addcar
import bodies
import fit_climb
import fit_loose
import fit_pier
import kit
import lotsof
from pack import MESH, VERTEX, CHNK
from pier_boards import PLAT
from builds_kit import M, Works
import builds_rooms


class Town(fit_pier.Town):
    def __init__(self, path):
        super().__init__(path)
        self.things = self.things.copy()
        self.at = fit_loose.ground(self.s)
        self.chunks = np.frombuffer(self.s[b'CHNK'],CHNK).copy()
        self.walls, self.floors, self.lamps, self.climbs = [], [], [], []
        self.surf = np.frombuffer(self.s[b'SURF'],'u1').reshape(2048,2048).copy()
        self.reuse = {}
        self.counts = {}
        self.changed = set()


    def ground(self,x,z):
        return (self.at(*self.world((x,z)))-self.origin[1])/M

    def light(self,p,r,power):
        x,z = self.world(p[[0,2]])
        self.lamps.append((x,self.origin[1]+p[1]*M,z,r*M,1.,.78,.5,power))

    def body(self,p,kind):
        lo,hi = p[:,1].min(),p[:,1].max()
        corners = p[:,[0,2]]
        q = self.world(corners)
        low,high = self.origin[1]+lo*M,self.origin[1]+hi*M
        if kind == 'prism':
            self.blocks = [(corners,lo,hi)]
            self.collision(self)
            return
        if np.linalg.norm(q[1]-q[0]) < np.linalg.norm(q[2]-q[1]):
            q = np.roll(q,1,axis=0)
        a,b = (q[0]+q[3])/2,(q[1]+q[2])/2
        half = np.linalg.norm(q[0]-q[3])/2
        if kind == 'wall':
            self.walls.append((a,b,half,low,high,bodies.MATTER['steel']))
        else:
            self.floors.append(((*a[:1],high,a[1]),(*b[:1],high,b[1]),half,high-low,1,(0,0,0)))
        if kind != 'floor':
            solid = np.zeros((),fit_climb.SOLID)
            solid['p'][:4] = q[::-1]
            solid['low'],solid['high'],solid['n'],solid['layer'] = low,high,4,fit_climb.FITTING
            self.climbs.append(solid)

    def read(self,i,lod):
        m = self.mesh[i]
        a,n = int(m['first'][lod]),int(m['count'][lod])
        ix = np.frombuffer(self.s[b'INDX'],'<u4',n,a*4).reshape(-1,3)
        used,t = np.unique(ix,return_inverse=True)
        v = np.frombuffer(self.s[b'VERT'],VERTEX)[used+m['base']]
        return (v['p'].astype(float)*m['scale'],v['n']/127.,v['m'],v['ao']/255.,
                (v['uv']/65535.-.5)*16,t.reshape(-1,3))

    def build(self,name,make,cell=0,keep=None):
        if cell:
            if name=='viaduct':
                self.origin = np.zeros(3)
                self.axes = np.diag([1.,-1.])
            else:
                self.frame(name+'.0.0')
            cells = {tuple(map(int,n.split('.')[1:])):self.first+i for i,n in enumerate(self.names) if n.startswith(name+'.')}
        else:
            cells = {(0,0):self.frame(name)}
        result = {i:[] for i in cells.values()}
        counts = []
        for lod in range(2):
            k = Works(self,lod==0)
            make(k)
            counts.append(k.triangles())
            if name != 'viaduct':
                assert counts[-1] <= (14000,900)[lod], (name,counts)
            ready = kit.Ready(k.arrays())
            split = kit.split(ready,cell,list(cells)) if cell else {(0,0):(None,ready)}
            if name=='viaduct':
                most = max(piece.triangles() for _,piece in split.values())
                print('Largest railway cell',lod,most)
                assert most <= (14000,900)[lod]
            for key,i in cells.items():
                q = split[key][1] if key in split else kit.Ready(kit.Kit().arrays())
                if keep:
                    p,n,m,ao,uv,t = self.read(i,lod)
                    t = keep(p,n,m,ao,uv,t,np.array([key[0],0,key[1]])*cell,lod)
                    u = q.arrays()
                    q = kit.Ready(tuple(np.concatenate([v,x]) for v,x in zip((p,n,m,ao,uv,t),(*u[:5],u[5]+len(p)))))
                if not q.triangles():
                    # An unused split cell stays addressable at both distances.
                    stub = kit.Kit()
                    stub.rect(-.01,-10,.01,-9.99,0,'concrete')
                    q = stub
                result[i].append(q)
        for i,pair in result.items():
            self.set(i,pair)
            self.changed.add(i)
        self.counts[name] = counts
        print(name,'built near/far',*counts,flush=True)

    def school(self,place,make):
        name = 'school_'+lotsof.ZONES[place['zone']]
        x,z = float(place['x']),float(place['z'])
        # Use a trim slot in this chunk. No new THNG index and no displaced doorway.
        chunk = self.chunks[int(x//32768)*16+int(z//32768)]
        start,num = map(int,chunk['things'])
        def score(i):
            b = self.things[i]
            n = self.names[b['mesh']-self.first]
            if not n.startswith(('roof_moss','roof_lap','roof_roll','roof_patch','roof_drip')):
                return math.inf
            return np.linalg.norm(b['p'][[0,2]]-[x,z])
        i = min(range(start,start+num),key=score)
        assert math.isfinite(score(i)), name
        t = self.things[i]
        print('trim replaced',self.names[t['mesh']-self.first],t['p'][[0,2]]/1024)
        idx = self.h[4]
        row = np.zeros(1,MESH)[0]
        row['near'][1] = 170*1024
        self.mesh.insert(idx,row)
        self.h[4] += 1
        self.names.append(name)
        self.things[i] = ((x,self.at(x,z),z),(-int(place['yaw']))%65536,4096,idx,0,0xffffffff,1874,170*1024)
        self.build(name,lambda k:make(k,place['zone']))

    def finish(self,new):
        self.s[b'THNG'] = self.things.tobytes()
        self.s[b'SURF'] = self.surf.tobytes()
        self.s[b'PNAM'] = b''.join(n.encode()+b'\0' for n in self.names)
        extra = self.h[4]-self.end
        self.s[b'BODY'] += bytes(extra*bodies.BODY.itemsize)
        self.chunks['mesh'] += extra
        for c in self.chunks:
            a,n = map(int,c['things'])
            for t in self.things[a:a+n]:
                if t['mesh'] in self.changed:
                    m = self.mesh[t['mesh']]
                    size = np.linalg.norm(t['p']-c['c'])+np.linalg.norm(m['c'])+m['r']
                    c['pad'] = max(int(c['pad']),math.ceil(size-c['r']))
        self.s[b'CHNK'] = self.chunks.tobytes()
        for tag,values,dtype in [(b'PLAT',self.floors,PLAT),(b'CLMB',self.climbs,fit_climb.SOLID),
                                  (b'WALL',self.walls,bodies.WALL),(b'LAMP',self.lamps,'<f4')]:
            more = np.array(values,dtype=dtype).tobytes()
            # the last floors are the liner's
            cut = len(self.s[tag])-(48*int(np.frombuffer(self.s[b'SHIP'],'<u4')[0]) if tag==b'PLAT' and b'SHIP' in self.s else 0)
            self.s[tag] = self.s[tag][:cut]+more+self.s[tag][cut:]
            print(tag,len(values),'added')
        self.save(new)


def retain(p,n,m,ao,uv,t,offset,lod):
    return t


def refit(old,new):
    assert old.resolve()!=new.resolve()
    new.mkdir(parents=True,exist_ok=True)
    for n in ('city.trc','rooms.trr','city.tex'):
        if (new/n).exists() and (new/n).samefile(old/n):
            raise ValueError('shared destination '+n)
    town = Town(old)
    if 'school_georgian' in town.names:
        print('Schools already fitted')
        return
    import builds_school, builds_halls, builds_rail, builds_places, builds_stock, builds_bays
    builds_stock.stock(town,old,new)
    for place in np.frombuffer(town.s[b'WPLC'],lotsof.PLACE):
        if place['kind'] == lotsof.KINDS.index('school'):
            town.school(place,builds_school.school)
    builds_halls.fit(town)
    builds_rail.fit(town)
    builds_places.fit(town)
    builds_bays.fit(town)
    town.finish(new)
    if (old/'rooms.trr').exists():
        builds_rooms.signs(old/'rooms.trr',new/'rooms.trr')


if __name__ == '__main__':
    refit(*map(Path,sys.argv[1:]))
