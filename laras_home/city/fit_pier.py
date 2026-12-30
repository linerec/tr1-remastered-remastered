"""run.py fit_pier OLD_FOLDER NEW_FOLDER. Replace only named pieces; keep every THNG and PRSM index."""
import math
import struct
import sys
from pathlib import Path

import numpy as np
import addcar
import bodies
import kit
import lotsof
import pavilion
import seaside
import places_pavilion
from pack import CHNK, MESH, THING, VERTEX, S

M = kit.M


class Town:
    def __init__(self, path):
        self.h,self.order,self.s = addcar.load(str(path/'city.trc'))
        self.names = self.s[b'PNAM'].decode().split('\0')[:-1]
        self.things = np.frombuffer(self.s[b'THNG'],THING)
        self.mesh = list(np.frombuffer(self.s[b'MESH'],MESH).copy())
        self.prism = np.frombuffer(self.s[b'PRSM'],lotsof.PRISM).copy()
        self.ring = np.frombuffer(self.s[b'RING'],'<f4').reshape(-1,2).copy()
        self.added,self.points,self.count = [],[],len(self.ring)
        self.new = {}
        self.first,self.end = self.h[3:5]
        assert self.first+len(self.names)==self.end

    def frame(self,name):
        i = self.first+self.names.index(name)
        t = self.things[self.things['mesh']==i][0]
        a = int(t['yaw'])*math.tau/65536
        c,s = math.cos(a),math.sin(a)
        self.origin = t['p'].astype(float)
        self.axes = np.array([[c,s],[s,-c]])
        return i

    def world(self,p):
        return self.origin[[0,2]]+np.asarray(p)@self.axes*M

    def collision(self,k):
        for corners,lo,hi in k.blocks:
            p = self.world(corners)
            if np.sum(p[:,0]*np.roll(p[:,1],-1)-p[:,1]*np.roll(p[:,0],-1))<0:
                p = p[::-1]
            low,high = self.origin[1]+lo*M,self.origin[1]+hi*M
            # Reuse the old shell addresses. HOLD and external references keep them.
            if self.reuse and len(p)==4:
                index = next((j for j,q in self.reuse.items()
                              if np.max(abs(q.mean(0)-corners.mean(0)))<.18
                              and np.max(abs(np.ptp(q,0)-np.ptp(corners,0)))<.52),None)
                if index is not None:
                    old = self.prism[index]
                    self.ring[old['first']:old['first']+4] = p
                    old['low'],old['high'] = low,high
                    self.reuse.pop(index)
                    continue
            self.added.append((self.count,len(p),low,high))
            self.points.append(p)
            self.count += len(p)

    def pieces(self,name,make,cell=0,glass=False):
        pair = []
        self.frame(name+'.0.0' if cell else name)
        self.reuse = {}
        if name in ('pavilion','arcade_a','arcade_b'):
            for j in np.flatnonzero((self.prism['count']==4)&(abs(self.prism['high']-self.origin[1]-M*(7.4 if name=='pavilion' else 7.))<2)):
                r = self.prism[j]
                q = (self.ring[r['first']:r['first']+4]-self.origin[[0,2]])@self.axes/M
                if np.max(abs(q))<39:
                    self.reuse[j] = q
        for fine in (True,False):
            k = pavilion.Joiner(fine)
            make(k)
            if fine:
                self.collision(k)
            ready = k.finish_piece()
            if cell:
                cells = [tuple(map(int,n.split('.')[1:])) for n in self.names if n.startswith(name+'.')]
                split = kit.split(ready,cell,cells)
                pair.append({f'{name}.{i}.{j}':piece for (i,j),(_,piece) in split.items()})
            else:
                pair.append({name:ready})
        assert pair[0].keys()==pair[1].keys()
        for n in pair[0]:
            idx = self.first+self.names.index(n)
            self.set(idx,[q[n] for q in pair],glass)
        print(name,*(sum(a.triangles() for a in p.values()) for p in pair),'near/far triangles',flush=True)

    def set(self,i,pair,glass=False):
        row = self.mesh[i]
        scale = max(1/16,max(abs(q.arrays()[0]).max() for q in pair)/32000)
        row['scale'] = scale
        row['near'][0] = 32*S
        if glass:
            row['flags'] |= 8
        self.new[i] = [q.finish(scale)[:2] for q in pair]

    def hall(self):
        self.frame('pavilion.0.0')
        lamp = np.frombuffer(self.s[b'LAMP'],'<f4').reshape(-1,8)
        nearest = np.linalg.norm(lamp[:,[0,2]]-self.world((19,0)),axis=1).argmin()
        # Keep the four jambs and flank walls at their old addresses. Open the end door.
        found = 0
        for r in self.prism:
            if abs(r['low']-self.origin[1])>2 or r['count']!=4:
                continue
            p = self.ring[r['first']:r['first']+4]
            local = (p-self.origin[[0,2]])@self.axes/M
            if np.max(abs(local.mean(0)-[37.8,0]))<.06 and abs(np.ptp(local[:,1])-32)<.1:
                p[:] = self.world([(37.6,-16),(37.6,-1.9),(38,-1.9),(38,-16)])
                r['high'] = self.origin[1]+7.4*M
                found += 1
        assert found==1,'Pavilion rear wall moved'
        door = np.dtype([('p','<f4',3),('yaw','<f4'),('wide','<f4'),('high','<f4'),('kind','<u4'),('pad','<u4')])
        doors = np.frombuffer(self.s[b'DOOR'],door).copy()
        j = np.linalg.norm(doors['p']-self.origin,axis=1).argmin()
        assert np.linalg.norm(doors[j]['p']-self.origin)<8
        doors[j]['wide'],doors[j]['high'] = 3.26*M,3.12*M
        doors[j]['p'][1] += .22*M
        rear = doors[j:j+1].copy()
        rear['p'][0,[0,2]] = self.world([38.,0.])
        rear['yaw'] += 180
        cut = len(doors)-int(np.frombuffer(self.s[b'SHIP'],'<u4')[2])
        self.s[b'DOOR'] = np.concatenate([doors[:cut],rear,doors[cut:]]).tobytes()
        self.pieces('pavilion',pavilion.build,50,True)
        ids = []
        parts = ('drop','console','silver','key','spots','lever','hatch','flash','night','lamps')
        for n in parts:
            make = places_pavilion.MOVING[n]
            i = self.h[4]
            ids.append(i-self.first)
            row = np.zeros(1,MESH)[0]
            row['near'][1] = 57*S
            self.mesh.insert(i,row)
            self.h[4] += 1
            self.names.append('pavilion_'+n)
            pair = []
            for fine in (True,False):
                k = pavilion.Joiner(fine)
                make(k)
                pair.append(k.finish_piece())
            self.set(i,pair)
        info = struct.pack('<5f11I',*self.origin,*self.axes[0],nearest,*ids)
        self.order.append((b'PIER',len(info)))
        self.s[b'PIER'] = info
        chunks = np.frombuffer(self.s[b'CHNK'],CHNK).copy()
        chunks['mesh'] += len(ids)
        self.s[b'CHNK'] = chunks.tobytes()
        self.s[b'PNAM'] = b''.join(n.encode()+b'\0' for n in self.names)
        self.s[b'BODY'] += np.zeros(len(ids),bodies.BODY).tobytes()

    def save(self,dst):
        ship = int(np.frombuffer(self.s[b'SHIP'],'<u4')[1])
        cut = len(self.prism)-ship
        self.s[b'PRSM'] = np.concatenate([self.prism[:cut],np.array(self.added,lotsof.PRISM),self.prism[cut:]]).tobytes()
        self.s[b'RING'] = np.concatenate([self.ring]+self.points).astype('<f4').tobytes()
        print(len(self.added),'new outlines',flush=True)
        # Drop orphan ranges, including all replaced triangles. Keep shared LODs shared.
        vert = np.frombuffer(self.s[b'VERT'],VERTEX)
        ix = np.frombuffer(self.s[b'INDX'],'<u4')
        vs,ts = [],[]
        nv = ni = 0
        for i,r in enumerate(self.mesh):
            base = int(r['base'])
            if i in self.new:
                pair = self.new[i]
                size = 0
                for j,(v,t) in enumerate(pair):
                    vs.append(v)
                    ts.append((t+size).astype('<u4'))
                    r['first'][j],r['count'][j] = ni,len(t)
                    size += len(v)
                    ni += len(t)
                for j in range(len(pair),3):
                    r['first'][j],r['count'][j] = r['first'][j-1],r['count'][j-1]
                p = np.concatenate([v['p'] for v,t in pair]).astype(float)*r['scale']
                r['c'],r['r'] = (p.min(0)+p.max(0))/2,np.linalg.norm(np.ptp(p,0))/2
            else:
                # Only the vertices in use: a step before this one may have put its own at the end of the file, far from the base.
                ranges,parts = {},[]
                for j,(a,b) in enumerate(zip(r['first'].copy(),r['count'])):
                    if (a,b) not in ranges:
                        ranges[a,b] = ni
                        parts.append(ix[a:a+b])
                        ni += int(b)
                    r['first'][j] = ranges[a,b]
                used,t = np.unique(np.concatenate(parts),return_inverse=True)
                ts.append(t.astype('<u4'))
                vs.append(vert[base+used.astype(np.int64)])
                size = len(used)
            r['base'] = nv
            nv += size
        self.s[b'VERT'] = np.concatenate(vs).tobytes()
        self.s[b'INDX'] = np.concatenate(ts).tobytes()
        self.s[b'MESH'] = np.array(self.mesh,MESH).tobytes()
        addcar.save(str(dst/'city.trc'),self.h,self.order,self.s)


def fit(old,new):
    assert old.resolve()!=new.resolve()
    new.mkdir(exist_ok=True,parents=True)
    for name in ('city.trc','rooms.trr'):
        if (new/name).exists() and (new/name).samefile(old/name):
            raise ValueError('destination shares source file: '+name)
    town = Town(old)
    if all(tag in town.s for tag in (b'PIER',b'PDEK',b'PARC',b'PBCK')):
        for name in ('city.trc','rooms.trr'):
            (new/name).write_bytes((old/name).read_bytes())
        return
    if b'PIER' not in town.s:
        town.hall()
    if b'PDEK' not in town.s:
        town.pieces('pier',seaside.pier,60)
        town.order.append((b'PDEK',4))
        town.s[b'PDEK'] = struct.pack('<I',1)
    import pier_arcade
    if b'PARC' not in town.s:
        for n in ('arcade_a','arcade_b'):
            make,kw,_ = seaside.KINDS[n]
            town.pieces(n,lambda k: make(k,**kw))
        town.pieces('nod_booth',pier_arcade.booth)
        town.order.append((b'PARC',4))
        town.s[b'PARC'] = struct.pack('<I',1)
    from pier_boards import Scan
    scan = None
    if b'PBCK' not in town.s:
        scan = Scan(town)
        scan.city()
        town.order.append((b'PBCK',4))
        town.s[b'PBCK'] = struct.pack('<I',1)
    pier_arcade.room_back(old,new,scan)
    if scan:
        scan.report()
    town.save(new)


if __name__=='__main__':
    fit(*map(Path,sys.argv[1:]))
