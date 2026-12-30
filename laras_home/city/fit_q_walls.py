"""run.py fit_q_walls OLD NEW. Keep the walks clear and fit stone and timber."""
import math
from pathlib import Path
import sys

import numpy as np
import shapely as g
from shapely.affinity import translate

import addcar
import bodies
import traffic
from fit_j_solid import Fit, M
from fit_climb import SOLID, FITTING

B = 1024.
GRAVES = ('greens_table_tomb', 'greens_gravestone_1', 'greens_gravestone_2')


def axes(yaw):
    a = int(yaw)*math.tau/65536
    return np.array([[math.cos(a), math.sin(a)], [math.sin(a), -math.cos(a)]])


def bounds(p):
    return p.min(0), p.max(0)


class Town(Fit):
    def __init__(self, head, sec):
        super().__init__(head, sec)
        self.th = self.th.copy()
        self.kind = np.array(self.names)[self.th['mesh']-head[3]]
        step = self.read(b'WPNT', traffic.STEP)
        pts = np.c_[step['x'], step['z']].astype(float)*8
        self.walks = g.STRtree([g.LineString(pts[w['first']:][:w['count']]) for w in self.read(b'WWAY', traffic.WAY)])
        self.skip = self.read(b'CFIT', '<u4')

    def clearance(self, p):
        j = self.walks.nearest(p)
        return g.distance(p, self.walks.geometries[j])/M, j

    def footprint(self, t):
        p = self.triangles(t['mesh'])[0].reshape(-1, 3)
        return g.MultiPoint(p[:, ::2]@axes(t['yaw'])*int(t['scale'])/4096+t['p'][::2]).convex_hull

    def churchyard(self):
        centre = np.array([179.5, 264.8])*B
        turn = axes(round(14*65536/360))
        lawn = g.Polygon(np.array([[-10,-5.3], [10,-5.3], [10,5.3], [-10,5.3]])@turn*M+centre)
        live = self.th['far'] > 0
        graves = np.flatnonzero(live & np.isin(self.kind, GRAVES))
        near = np.linalg.norm(self.th['p'][:, ::2]-centre, axis=1) < 9*B
        near &= live & ~np.isin(self.kind, (*GRAVES, 'greens_ground_minster'))
        fixed = []
        for i in np.flatnonzero(near):
            t = self.th[i]
            if self.body[t['mesh']-self.head[3]]['parts'] and abs(t['p'][1]) < 2*M:
                fixed.append(self.footprint(t))
        for i in np.flatnonzero((self.pr['low'] < 2*M) & (self.pr['high'] > 0)):
            a, n = self.pr[i]['first'], self.pr[i]['count']
            p = self.rings[a:a+n]
            if len(p) >= 3 and np.linalg.norm(p[0]-centre) < 30*B:
                fixed.append(g.Polygon(p).buffer(0))
        stone = {i: self.footprint(self.th[i]) for i in graves}
        choices = sorted((x*x+z*z, x*.125*M, z*.125*M) for x in range(-48,49) for z in range(-48,49))
        for i in graves:
            t = self.th[i]
            before, j = self.clearance(stone[i])
            if before >= .55:
                continue
            others = g.STRtree(fixed+[q for k, q in stone.items() if k != i])
            for _, x, z in choices:
                ring = translate(stone[i], x, z)
                if not lawn.contains(ring) or self.clearance(ring)[0] < .55:
                    continue
                if len(others.query(ring, predicate='dwithin', distance=.91*M)):
                    continue
                point = t['p'][::2]+[x,z]
                if np.any(point//(32*B) != t['p'][::2]//(32*B)):
                    continue
                dy = np.diff(self.ground(np.array([t['p'][::2],point])))[0]
                t['p'][::2] = point
                t['p'][1] += dy
                stone[i] = self.footprint(t)
                print('stone', i, 'way', j, round(before,3), 'to', round(self.clearance(stone[i])[0],3), t['p']/[B,M,B])
                break
            else:
                print('no clear place for', i)
        print('stone clearances m', [round(float(self.clearance(q)[0]),3) for q in stone.values()])
        for name in GRAVES:
            k = self.names.index(name)
            p = self.triangles(k+self.head[3])[0]
            # Isolate the courses by their vertical faces. Ignore inscription paint.
            rise = np.ptp(p[..., 1], axis=1)
            parts = []
            for a, b in np.unique(np.c_[p[..., 1].min(1),p[..., 1].max(1)][rise>12], axis=0):
                v = p[(p[...,1].min(1)==a) & (p[...,1].max(1)==b)].reshape(-1,3)
                parts.append(bounds(v))
            self.boxes(k, parts)

    def double_gate(self, name, half, height, angle):
        # The two leaves open against the inner edges of their piers.
        # Keep the brick and stone, UVs and row numbers at every distance.
        k = self.names.index(name)
        mesh = self.mesh[k+self.head[3]]
        ids = np.unique(np.concatenate([self.ix[a:a+n] for a,n in zip(mesh['first'],mesh['count']) if n]))+mesh['base']
        p = self.v['p'][ids].astype(float)*mesh['scale']
        normal = self.v['n'][ids].astype(float)
        leaf = (p[:,1]>0) & (p[:,1]<(height+.03)*M)
        for s in [-1,1]:
            take = leaf & ((p[:,0]<=0) if s<0 else (p[:,0]>0))
            a = math.radians(90 if s<0 else angle-90)
            r = np.array([[math.cos(a),math.sin(a)],[-math.sin(a),math.cos(a)]])
            hinge = np.array([s*half*M,0])
            p[take,::2] = (p[take,::2]-hinge)@r+hinge-[s*.024*M,0]
            normal[take,::2] = normal[take,::2]@r
        self.v['p'][ids] = np.rint(p/mesh['scale'])
        self.v['n'][ids] = np.rint(normal)
        self.mesh[k+self.head[3]]['r'] = max(mesh['r'],np.linalg.norm(p-mesh['c'],axis=1).max()+1)
        tri, _, mat = self.triangles(k+self.head[3])
        timber = (tri[:,:,1].min(1)>0) & (tri[:,:,1].max(1)<(height+.03)*M)
        boxes = []
        for sign in [-1,1]:
            take = tri[:,0,0]*sign>0
            leafbox = bounds(tri[timber & take].reshape(-1,3))
            assert leafbox[1][0]-leafbox[0][0] < .05*M, name
            if leafbox[1][0]-leafbox[0][0]<1:
                # The cutout wrought iron is two sided with zero thickness.
                leafbox[0][0] -= 2
                leafbox[1][0] += 2
            boxes.append(leafbox)
            for group in np.unique(mat[~timber & take]):
                boxes.append(bounds(tri[(mat==group) & take].reshape(-1,3)))
        self.posts(name, boxes)

    def gates(self):
        self.v = self.v.copy()
        self.mesh = self.mesh.copy()
        self.double_gate('greens_garden_gate', .58, .98, 22)
        self.double_gate('obj2_gate_wood_ajar', .90, 1.28, 24)
        self.double_gate('obj2_gate_iron_ajar', .84, 1.35, 26)
        key = 'greens_gate_open'
        tri = self.triangles(self.names.index(key)+self.head[3])[0]
        self.posts(key,[bounds(tri[tri[:,0,0]*s>0].reshape(-1,3)) for s in [-1,1]])
        key = 'greens_close_gate'
        k = self.names.index(key)
        tri, _, mat = self.triangles(k+self.head[3])
        boxes = []
        for group in ('limestone','sandstone','oak'):
            v = tri[mat==self.mats.index(group)]
            if group=='limestone':
                boxes.extend(bounds(v[v[:,0,0]*s>0].reshape(-1,3)) for s in [-1,1])
            else:
                boxes.append(bounds(v.reshape(-1,3)))
        self.boxes(k,boxes)

    def posts(self, name, boxes):
        for i in np.flatnonzero((self.kind==name) & (self.th['far']>0)):
            t = self.th[i]
            scale = int(t['scale'])/4096
            rings = []
            for lo,hi in boxes:
                x,y,z = lo
                u,v,w = hi
                ring = np.array([[x,z],[x,w],[u,w],[u,z]])@axes(t['yaw'])*scale
                rings.append((ring,y*scale,v*scale))
            origin = t['p'][::2].astype(float)
            def clears(p):
                return all(self.clearance(g.Polygon(ring+p))[0] >= .47 for ring,_,_ in rings)
            if not clears(origin):
                # Align free-standing suburban gates with the footpath, but
                # never detach a leaf from a fixed pier. Leave a clear gap
                # when the path turns across the entire opening.
                offsets = [.05*k*s*M for k in range(1,15) for s in [-1,1]] if name=='greens_garden_gate' else []
                for step in offsets:
                    p = origin+step*axes(t['yaw'])[0]
                    if np.all(origin//(32*B)==p//(32*B)) and clears(p):
                        t['p'][1] += np.diff(self.ground(np.array([origin,p])))[0]
                        t['p'][::2] = p
                        self.count['aligned '+name] += 1
                        break
                else:
                    t['far'] = 0
                    self.count['open gap '+name] += 1
                    continue
            for ring,y,v in rings:
                self.block(ring+t['p'][::2],t['p'][1]+y,t['p'][1]+v,FITTING)

    def retire(self):
        # Retired garden rows once went on stopping a walker. Do not touch
        # vehicles, moving stock, breakables or anything drawn by a toy.
        idx = self.th['mesh']-self.head[3]
        mask = (self.th['far']<=0) & (self.body['kind'][idx]==bodies.FIXED) & ((self.body['flags'][idx]&bodies.BREAKS)==0)
        mask &= (self.kind=='hedge') | np.char.startswith(self.kind,'yard97_')
        removed = np.setdiff1d(np.flatnonzero(mask),np.r_[self.skip,list(self.moving)])
        print('retired',len(removed),'above bed',sum(self.th['p'][removed,1]>-2600))
        self.sec[b'CFIT'] += removed.astype('<u4').tobytes()

    def run(self):
        self.churchyard()
        self.gates()
        print(dict(self.count))
        self.retire()
        for tag,data in [(b'THNG',self.th),(b'BODY',self.body),(b'VERT',self.v),(b'MESH',self.mesh)]:
            self.sec[tag] = data.tobytes()
        self.sec[b'PART'] += np.asarray(self.new_parts,bodies.PART).tobytes()
        self.sec[b'CLMB'] += np.asarray(self.solids,SOLID).tobytes()
        print(len(self.new_parts),'parts',len(self.solids),'solids')


def main(src, dst):
    if src.resolve()==dst.resolve():
        raise ValueError('use a separate output')
    head, order, sec = addcar.load(src/'city.trc')
    Town(head, sec).run()
    dst.mkdir(parents=True,exist_ok=True)
    addcar.save(str(dst/'city.trc'),head,order,sec)


if __name__=='__main__':
    main(*map(Path,sys.argv[1:]))
