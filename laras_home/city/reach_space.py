"""A RoomKit at one setting of its works. Walk patches and clear passages."""
from collections import defaultdict
import heapq
import math

import numpy as np
import shapely as sh
from shapely.ops import nearest_points

from reach_motion import BODY, U, run_time

R = 110/U
STEP = .35
IRON = (1,2,3,4,6,7)


def xz(p):
    return p[0],p[2]


def shift(p,y):
    return p[0],p[1]+y,p[2]


def along(p,n,r):
    return p[0]+n[0]*r,p[1],p[2]+n[-1]*r


def xyz(p):
    return tuple(round(float(x),5) for x in p)


def unit(p,q):
    x,z = q[0]-p[0],q[2]-p[2]
    d = max(math.hypot(x,z),1.e-8)
    return x/d,z/d


def dot(a,b):
    return a[0]*b[0]+a[-1]*b[-1]


def strip(a,b,r):
    x,z = unit(a,b)
    return sh.Polygon([xz(along(p,(-z,x),d)) for p,d in ((a,r),(a,-r),(b,-r),(b,r))])


def pose(row,t,offset):
    name,kind,lo,hi,a,b,axis,angle,yaw,seconds,length = row
    p = a+(b-a)*t+offset
    points = np.array([[x,y,z] for x in (lo[0],hi[0]) for y in (lo[1],hi[1]) for z in (lo[2],hi[2])])
    if kind==1 and t:
        axis = np.array(axis)/np.linalg.norm(axis)
        c,s = math.cos(angle*t),math.sin(angle*t)
        points = points*c+np.cross(axis,points)*s+np.outer(points@axis,axis)*(1-c)
    c,s = math.cos(yaw),math.sin(yaw)
    points = points@np.array([[c,0,-s],[0,1,0],[s,0,c]])+p
    return xyz(p),sh.MultiPoint(points[:,[0,2]]).convex_hull,points[:,1].min(),points[:,1].max()


class Patch:
    """A connected polygon. Route between two contacts through shared triangle sides."""
    def __init__(self,shape,y,kind='floor',a=None,b=None):
        self.shape,self.y,self.kind = shape,float(y),kind
        self.a,self.b = a,b
        self.clear = shape.buffer(.0003,quad_segs=1)
        sh.prepare(self.clear)
        self.mesh = None
        self.cache = {}
        self.p = self.at(shape.representative_point())
        self.rest = kind=='floor' and not shape.buffer(-.45,quad_segs=1).is_empty

    def at(self,p):
        x,z = p.coords[0]
        y = self.y
        if self.a:
            a,b = self.a,self.b
            dx,dz = b[0]-a[0],b[2]-a[2]
            y = a[1]+(b[1]-a[1])*((x-a[0])*dx+(z-a[2])*dz)/(dx*dx+dz*dz)
        return x,y,z

    def nearest(self,p):
        return self.at(nearest_points(self.shape,sh.Point(xz(p)))[0])

    def build_mesh(self):
        tris = sh.get_parts(sh.constrained_delaunay_triangles(self.shape))
        self.mesh = sh.STRtree(tris)
        self.adj = defaultdict(list)
        self.mid = [p.coords[0] for p in sh.centroid(tris)]
        edges = {}
        for i,tri in enumerate(tris):
            coords = list(tri.exterior.coords)
            for a,b in zip(coords,coords[1:]):
                if (b,a) in edges:
                    j = edges[b,a]
                    m = ((a[0]+b[0])/2,(a[1]+b[1])/2)
                    self.adj[i].append((j,m))
                    self.adj[j].append((i,m))
                edges[a,b] = i

    def path(self,p,q):
        if (p,q) in self.cache:
            return self.cache[p,q]
        a,b = xz(p),xz(q)
        if a==b or self.clear.covers(sh.LineString([a,b])):
            return [p,q]
        if self.mesh is None:
            self.build_mesh()
        start,end = [self.mesh.nearest(sh.Point(t)) for t in (a,b)]
        prev = {start:(None,a)}
        cost = {start:0}
        todo = [(0,start)]
        while todo:
            _,i = heapq.heappop(todo)
            if i==end:
                break
            for j,m in self.adj[i]:
                d = cost[i]+math.dist(self.mid[i],self.mid[j])
                if d<cost.get(j,math.inf):
                    prev[j],cost[j] = (i,m),d
                    heapq.heappush(todo,(d+math.dist(self.mid[j],b),j))
        if end not in prev:
            return []
        route = [b]
        while end!=start:
            end,m = prev[end]
            route.append(m)
        # Skip as many portals as possible without leaving the walkable polygon.
        route.append(a)
        reduced = [p]
        i = len(route)-1
        while i:
            j = i-1
            while j>0 and self.clear.covers(sh.LineString([route[i],route[j-1]])):
                j -= 1
            reduced.append(self.at(sh.Point(route[j])) if j else q)
            i = j
        self.cache[p,q] = reduced
        self.cache[q,p] = reduced[::-1]
        return reduced


class Space:
    def __init__(self,k,values):
        self.k = k
        self.grips = list(k.grips)
        self.waters,self.decks,self.chains = {},{},{}
        self.raw = [(sh.Polygon(c),a,b) for c,a,b,_ in k.solids]
        flat = defaultdict(list)
        slopes = []
        def deck(shape,y,thick):
            if shape.area>.00001:
                flat[round(float(y),4)].append(shape)
                self.raw.append((shape,y-thick,y))
        for a,b,r,h,surface in k.floors:
            shape = strip(a,b,r)
            if abs(b[1]-a[1])<.001:
                deck(shape,a[1],h)
            elif shape.area>.0001:
                slopes.append((shape,xyz(a),xyz(b)))
        for kind,a,b,n,flags,width in k.grips:
            if kind==6 and width>0:
                deck(strip(a,b,width/2),a[1],.05)
        shifts = {w[0]:(w[5]-w[4])*values.get(w[0],0) for w in k.works}
        for w in k.works:
            key,kind = w[:2]
            offset = np.zeros(3)
            if key in ('kc_trolley','kc_chain'):
                offset += shifts.get('kc_crane',0)
            if key=='kc_chain':
                offset += shifts.get('kc_trolley',0)
            p,shape,low,high = pose(w,values.get(key,0),offset)
            if kind==3:
                self.waters[key] = (shape,p[1])
            elif kind==2:
                self.chains[len(self.grips)] = w[-1]
                self.grips.append((7,shift(p,-w[-1]),p,(0,0),0,0))
            elif shape.area>.00001:
                self.decks[key] = (shape,high,p,w[8]+w[7]*values.get(key,0))
                deck(shape,high,high-low)
        self.index = sh.STRtree([p for p,a,b in self.raw])
        self.padded = [p.buffer(R-.0001,quad_segs=2) for p,a,b in self.raw]
        self.walls = sh.STRtree(self.padded)
        self.places = []
        for y,parts in flat.items():
            shape = sh.union_all(parts,grid_size=.001)
            self.cut(shape,y)
            for pool,level in self.waters.values():
                if level-y>.90 and pool.intersects(shape):
                    water = pool.intersection(shape)
                    self.cut(water,y,'dive')
        for pool,level in self.waters.values():
            bottoms = [p for y,parts in flat.items() if y<level-.90 for p in parts]
            bottoms += [s for s,a,b in slopes if min(a[1],b[1])<level-.9]
            if bottoms:
                self.cut(pool.intersection(sh.union_all(bottoms)),level-1.35,'swim')
        for shape,a,b in slopes:
            if b[1]<a[1]:
                a,b = b,a
            for pool,h in self.waters.values():
                t = min(1,(h-.90-a[1])/(b[1]-a[1]))
                if t>0:
                    end = xyz([x+t*(y-x) for x,y in zip(a,b)])
                    wet = pool.intersection(strip(a,end,120))
                    self.cut(shape.intersection(wet),(a[1]+end[1])/2,'dive',a,b)
                    shape = shape.difference(wet)
            self.cut(shape,(a[1]+b[1])/2,'stairs',a,b)
        self.count = len(self.places)
        self.tree = sh.STRtree([s.shape for s in self.places])

    def cut(self,shape,y,kind='floor',a=None,b=None):
        if shape.area<.0001:
            return
        blocks = []
        for i in self.walls.query(shape):
            _,low,high = self.raw[i]
            if a:
                l = max(0,(low-BODY-a[1])/(b[1]-a[1]))
                h = min(1,(high-STEP-a[1])/(b[1]-a[1]))
                if h>l:
                    ends = [tuple(u+t*(v-u) for u,v in zip(a,b)) for t in (l,h)]
                    blocks.append(self.padded[i].intersection(strip(*ends,120)))
                continue
            if high>y+STEP and low<y+(1.0 if kind=='dive' else BODY)-.001:
                blocks.append(self.padded[i])
            elif y+.01<high<=y+STEP:
                blocks.append(self.raw[i][0])
        if kind=='floor':
            blocks += [pool for pool,h in self.waters.values() if h>y+.90]
        if blocks:
            shape = sh.difference(shape,sh.union_all(blocks,grid_size=.001),grid_size=.001)
        for part in sh.get_parts(shape):
            if part.area>.006:
                self.places.append(Patch(part,y,kind,a,b))

    def nearby(self,p,r):
        x,y,z = p
        for i in self.tree.query(sh.box(x-r,z-r,x+r,z+r)):
            s = self.places[i]
            if abs(s.y-y)>r and not s.a:
                continue
            q = s.nearest(p)
            if math.dist(p,q)<=r+.001:
                yield int(i),q

    def water(self,p):
        return max([0.]+[y-p[1] for pool,y in self.waters.values() if sh.intersects_xy(pool,*xz(p))])

    def clear(self,p,q,body=0,step=0,ignore=()):
        """Clip the sight or body segment to each prism's vertical range first."""
        x,y,z = p
        dx,dy,dz = (b-a for a,b in zip(p,q))
        ray = sh.LineString([(x,z),xz(q)]) if dx or dz else sh.Point(x,z)
        tree = self.walls if body else self.index
        for i in tree.query(ray):
            shape,lo,hi = self.raw[i]
            if hi<=min(y,q[1])+step+.001 or lo>=max(y,q[1])+body-.001 or i in ignore:
                continue
            if body:
                shape = self.padded[i]
            if dy and (dx or dz):
                l,h = sorted(((lo-body-y)/dy,(hi-step-y)/dy))
                l,h = max(l,0),min(h,1)
                if h<=l:
                    continue
                segment = sh.LineString([(x+dx*t,z+dz*t) for t in (l,h)])
            else:
                segment = ray
            if shape.intersects(segment):
                return False
        return True

    def travel(self,i,p,q):
        if p==q:
            return [p],0
        s = self.places[i]
        path = s.path(p,q)
        if not path:
            return [],math.inf
        d = sum(math.dist(a,b) for a,b in zip(path,path[1:]))
        if s.kind in ('dive','swim'):
            return path,d/1.3
        wet = 0
        for pool,y in self.waters.values():
            if y>s.y:
                portion = pool.intersection(sh.LineString([xz(a) for a in path])).length
                wet += portion*(1/(1-.55*min(1,(y-s.y)/.9))-1)
        return path,run_time(d+wet)
