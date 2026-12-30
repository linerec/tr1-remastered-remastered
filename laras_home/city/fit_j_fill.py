"""run.py fit_j_fill OLD NEW. Small deliveries on long quiet walks."""
from collections import Counter, defaultdict
import math
import sys

import numpy as np
import shapely as g

import bodies
import facade
import holds
import traffic
from pack import CHNK, MESH, THING, VERTEX
from toykit import Toys, M
from joy_fill_sites import SITES, NARROW
from joy_fill_stock import jobs, stock, trades
from joy_fill_visits import fit_visits

B = 1024.
corners = np.array([[-1,-1], [1,-1], [1,1], [-1,1]])
visits = [(270.66,179.17), (42.07,114.99), (324.18,81.66),
          (245.89,356.53), (316.88,126.33), (192.88,287.33)]


def axes(degrees):
    a = math.radians(degrees)
    return np.array([[math.cos(a),math.sin(a)], [math.sin(a),-math.cos(a)]])


def at(p, y):
    return np.array([p[0], y, p[1]])


def floor(k, p):
    x, z = np.clip(np.asarray(p).T/512, 0, 1023.999)
    i, j = x.astype(int), z.astype(int)
    u, v = x-i, z-j
    h = k.h
    return ((1-u)*h[i,j]+u*h[i+1,j])*(1-v)+((1-u)*h[i,j+1]+u*h[i+1,j+1])*v


class Street:
    def __init__(self, k):
        self.k = k
        s = k.sec
        self.town = holds.Town(k.head, s)
        self.v = np.frombuffer(s[b'VERT'], VERTEX)
        self.mesh = np.frombuffer(s[b'MESH'], MESH)
        self.ix = np.frombuffer(s[b'INDX'], '<u4')
        self.body = np.frombuffer(s[b'BODY'], bodies.BODY)
        self.ways = np.frombuffer(s[b'WWAY'], traffic.WAY)
        self.steps = np.frombuffer(s[b'WPNT'], traffic.STEP).copy()
        xy = np.c_[self.steps['x'], self.steps['z']].astype(float)*8
        lines, self.segments = [], []
        protected = []
        for w in self.ways:
            i, n = int(w['first']), int(w['count'])
            line = g.LineString(xy[i:i+n])
            if w['kind'] in (1, 4):
                protected.append(line.buffer((2.45 if w['kind']==1 else 1.10)*M))
            lines.append(line)
            self.segments.extend(range(i,i+n-1))
        self.walk = g.STRtree(lines)
        for tag, kind, radius in [(b'WPLC',traffic.PLACE,1.14), (b'TSTP',traffic.STOP,4.5)]:
            for q in np.frombuffer(s[tag], kind):
                r = 4 if tag==b'WPLC' and q['kind']==11 else radius
                protected.append(g.Point(q['x'],q['z']).buffer(r*M,quad_segs=3))
        for q in np.frombuffer(s[b'DOOR'],'<f4').reshape(-1,8):
            protected.append(g.Point(q[0],q[2]).buffer(1.8*M))
        for q in np.frombuffer(s[b'TJCT'],traffic.JOINT):
            protected.append(g.Point(q['x'],q['z']).buffer(q['r']+1.0*M))
        cells = self.town.grid
        for f in self.town.front:
            o = f['o'][::2]
            if abs(f['o'][1]-floor(k,o))>2*M:
                continue
            x = f['along']*f['cell'][0]
            for i,c in enumerate(cells[f['grid']:][:f['cols']]):
                if c>=len(facade.NAMES):
                    continue
                key = facade.NAMES[c]
                if 'shop' in key or 'door' in key or key.startswith('glass') or key in ('arcade','garage','lobby'):
                    a = o+i*x
                    d = holds.right(f['along'])*2.5*M
                    protected.append(g.Polygon([a,a+x,a+x+d,a+d]))
        # Low display goods and loose articles may have no BODY.
        t = k.things
        ix = t['mesh']-k.head[3]
        y = t['p'][:,1]-floor(k,t['p'][:,::2])
        self.fine = g.STRtree(g.points(t['p'][(t['far']>0)&(self.body['kind'][ix]==0)&
                                          (y>-.1*M)&(y<1.75*M)&(self.mesh[t['mesh']]['r']<2.7*M),::2]))
        self.no = g.STRtree(protected)
        # Doors on the ground and the east stand are built into the model,
        # outside FACD. Keep the full forecourt open in front of the garages.
        self.aprons = g.STRtree([
            g.box(u*B,v*B,x*B,z*B) for u,v,x,z in [
                (24.2,92,32.4,98.2), (45.6,161,47.22,204),
                (310.7,110.1,312.25,115.3), (243.7,326.1,245.3,327.4)]])
        self.spec = {}
        self.art = stock()
        self.library = {}
        self.groups, self.fixed, self.pads, self.grips = [], [], [], []
        self.count = Counter()

    def dimensions(self, key):
        if key not in self.spec:
            if key in self.art:
                m,h,_ = self.art[key]
                v = m.arrays()[0]/M
            else:
                i = self.k.names.index(key)
                m = self.mesh[self.k.head[3]+i]
                v = self.v['p'][self.ix[m['first'][0]:][:m['count'][0]]+m['base']]*float(m['scale'])/M
                b = self.body[i]
                assert b['kind']==bodies.FIXED, key
                h = (b['mid'][1]+b['half'][1])/M
                v = np.vstack((v,(b['mid']+b['half'])/M,(b['mid']-b['half'])/M))
            self.spec[key] = (*np.max(np.abs(v[:,::2]),axis=0), float(h))
        return self.spec[key]

    def put(self, key, pos, angle=0, art=None):
        k = self.k
        if art is None and key in k.names and key not in self.art:
            mesh = k.head[3]+k.names.index(key)
        elif key in self.library:
            mesh = self.library[key]
        else:
            mesh = self.library[key] = k.head[4]+len(k.models)
            k._mesh('fill_'+key,pos,art if art is not None else self.art[key][0],3)
            k.props.pop()
        row = np.zeros((),THING)
        row['mesh'],row['p'],row['tint'],row['scale'] = mesh,pos,0xffffffff,4096
        row['yaw'] = round(angle*65536/360)%65536
        row['far'] = 92*M
        row['seed'] = int(pos[0]+pos[2]*31)&0xffffffff
        self.fixed.append(row)

    def wall(self, a, b, half, low, high, mat):
        self.k.collision.append((a,b,half*M,low,high,bodies.MATTER[mat]))

    def piece(self, key, p, y, angle):
        a,r,h = self.dimensions(key)
        d = axes(angle)[0]
        # In the old gardens the path is cut into the hill. Surveyed
        # bearing heights at the four feet, relative to the height field.
        for kind,u,v,drop in [('knee',171.372,321.057,.147),('post',171.883,320.631,.064),
                              ('stool',169.697,314.999,.214),('horse',170.410,315.324,.202)]:
            if key==kind and math.hypot(p[0]-u*B,p[1]-v*B)<.12*M:
                y -= drop*M
        self.put(key,at(p,y),angle)
        if key in self.art:
            if key=='cart':
                p = p-.15*M*d
                a = .67
            self.wall(p-d*a*M,p+d*a*M,r,y-9,y+h*M,self.art[key][2])
        if key=='guard':
            self.hold(at(p-d*a*M,y+h*M),at(p+d*a*M,y+h*M),holds.BEAM,.17)

    def hold(self, a, b, kind, width, normal=(0,0), flags=holds.TOP):
        q = np.linspace(a,b,1+max(1,math.ceil(np.linalg.norm(a-b)/4050)))
        for u,v in zip(q,q[1:]):
            self.grips.append((u,v,normal,kind,flags,width*M,holds.NONE,0))

    def place(self, p, angle, job, radius, special=False):
        one,two,gap = jobs[job]
        a,b,h = self.dimensions(one)
        c,e,t = self.dimensions(two)
        half = a+c+gap/2
        width = max(b,e)
        x,z = axes(angle)
        # Nearest first. On bends try a short distance along the same pavement.
        shifts = [0]+[j*i for i in range(1,int(radius)+1) for j in (1,-1)]
        for s in shifts:
            if abs(s)>radius:
                break
            for off in (.83,1.08,1.41,1.96) if special else (.90,1.52):
                for side in (1,-1):
                    q = p+M*(s*x+side*(off+width)*z)
                    # The steps here are proud of the height field.
                    if any(np.linalg.norm(q-B*np.array(where))<3*M for where in
                           [(302.58,118.86),(167.20,320.15),(207.35,12.82)]):
                        continue
                    if any(math.hypot(q[0]-old[0],q[1]-old[1])<6*M for old,_ in self.groups):
                        continue
                    if np.min(q)<4*M or np.max(q)>512*B-4*M:
                        continue
                    frame = np.array([x*side,z*side])
                    pts = q+(corners*[half,width])@frame*M
                    if not self.clear(pts, q):
                        continue
                    origins = [q-(half-a)*frame[0]*M,q+(half-c)*frame[0]*M]
                    pads = [o+(corners*d)@frame*M for o,d in zip(origins,[(a,b),(c,e)])]
                    ys = [floor(self.k,pad) for pad in pads]
                    if any(np.ptp(y)>.065*M for y in ys):
                        continue
                    for name,o,y,pad in zip((one,two),origins,ys,pads):
                        self.piece(name,o,float(np.mean(y)),angle+(180 if side<0 else 0))
                        self.pads.append(g.Polygon(pad))
                    self.groups.append((q,job))
                    self.count[job]+=1
                    print('line', job, *np.round(q/B,5), round(angle,2), side)
                    return True
        return False

    def clear(self, pts, q):
        k = self.k
        lo = np.floor(pts.min(0)/256).astype(int)
        hi = np.floor(pts.max(0)/256).astype(int)
        surf = k.surf[lo[0]:hi[0]+1,lo[1]:hi[1]+1]
        if ((surf&40!=0)|(surf&7==6)).any():
            return False
        poly = g.Polygon(pts)
        def close(tree, gap):
            return len(tree.query(poly,predicate='dwithin',distance=gap*M))
        if close(self.walk,.80) or close(self.no,.16) or close(self.fine,.34) or close(self.aprons,.1):
            return False
        y = floor(k,q)
        if len(self.town.obstacles(poly,y+.075*M,y+2.6*M,.16*M)):
            return False
        return True

    def fill(self):
        for u,v,angle,zone,kind,front,shift,radius,traffic_count in SITES:
            p = np.array([u,v])*B
            if any(np.linalg.norm(p-np.array(q)*B)<7*M for q in visits):
                continue
            if len(self.fixed)>=1170:
                break
            nearby = [(np.linalg.norm(p-q)/M,job) for q,job in self.groups]
            if any(d<9.2 for d,_ in nearby):
                continue
            seen = {j for d,j in nearby if d<52}
            order = trades(zone,kind,front,shift,traffic_count)
            # Park paths sometimes inherit a port zone from the next street.
            # The gardening crew have a barrow here, never a load of fish.
            if kind==3 or 78<u<101 and 250<v<279:
                order = ('verge','rest','garden','stone','posts','boundary')
            if 175<u<185 and 230<v<240:
                order = ('stone','rest','rail')
            for job in order:
                if job not in seen and self.place(p,angle,job,min(5,radius-.6)):
                    break
        for u,v,angle,path,zone,use in NARROW:
            p = np.array([u,v])*B
            seen = {job for q,job in self.groups if np.linalg.norm(q-p)<49*M}
            if path==3 or zone in (1,7,8,9,11,12):
                options = ('posts','boundary','rail','wash')
            else:
                options = ('rail','wash','posts','boundary')
            for job in options:
                if job not in seen and self.place(p,angle,job,6,True):
                    break
        print('groups',self.count)

    def finish(self):
        k = self.k
        s = k.sec
        # Endpoints of each individual segment use its worst clearance.
        # Interpolated offsets are then safe even on very long segments.
        idx = np.array(self.segments)
        xy = np.c_[self.steps['x'],self.steps['z']].astype(float)*8
        paths = g.linestrings(np.stack([xy[idx],xy[idx+1]],axis=1))
        tree = g.STRtree(self.pads)
        pair,dist = tree.query_nearest(paths,max_distance=4*M,return_distance=True)
        print('minimum half path',round(dist.min()/M,3))
        assert dist.min()>=.75*M
        for key in ('left','right'):
            for j in (0,1):
                np.minimum.at(self.steps[key],idx[pair[0]]+j,np.maximum(0,dist-.39*M).astype(int))
        s[b'WPNT'] = self.steps.tobytes()
        h = np.concatenate((np.frombuffer(s[b'HOLD'],holds.HOLD),np.array(self.grips,holds.HOLD)))
        cell = ((h['a']+h['b'])[:,[0,2]]/8192).astype(int)
        ids = cell[:,1]*128+cell[:,0]
        s[b'HOLD'] = h[np.argsort(ids,kind='stable')].tobytes()
        s[b'HCEL'] = np.searchsorted(np.sort(ids),np.arange(129*129)).astype('<u4').tobytes()
        chunks = np.frombuffer(s[b'CHNK'],CHNK).copy()
        spans = np.frombuffer(s[b'GDS3'],'<u4').reshape(-1,2).copy()
        free = np.flatnonzero(spans[:,1]==0)
        groups = defaultdict(list)
        for row in self.fixed:
            j = free[np.linalg.norm(chunks['c'][free][:,::2]-row['p'][::2],axis=1).argmin()]
            groups[j].append(row)
        for j,rows in groups.items():
            spans[j] = len(k.things)+len(k.props),len(rows)
            for row in rows:
                k.props.append(row)
                i = int(row['mesh'])
                r = self.mesh['r'][i]+np.linalg.norm(self.mesh['c'][i]) if i<k.head[4] else 0
                if not r:
                    _,v,_,scale = k.models[i-k.head[4]]
                    r = np.linalg.norm(v['p'].astype(float),axis=1).max()*scale
                chunks['r'][j] = max(chunks['r'][j],np.linalg.norm(row['p']-chunks['c'][j])+r+80)
                chunks['high'][j] = max(chunks['high'][j],row['p'][1]+r)
                chunks['low'][j] = min(chunks['low'][j],row['p'][1]-r)
        s[b'GDS3'],s[b'CHNK'] = spans.tobytes(),chunks.tobytes()
        triangles = sum(len(t)//3 for _,v,t,_ in k.models)
        print(len(k.props),'things',len(k.models),'models',triangles,'triangles',
              len(k.collision),'walls',len(self.grips),'grips',len(k.add),'toys')
        assert len(k.props)<=1200 and len(k.models)<=24 and triangles<=60000


def fit(old,new):
    k = Toys(old,checks='off')
    street = Street(k)
    fit_visits(street)
    street.fill()
    street.finish()
    k.save(new)


if __name__=='__main__':
    fit(*sys.argv[1:])
