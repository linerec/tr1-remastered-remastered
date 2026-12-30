"""Add the walks after rooms. run.py fit_life OLD NEW. Only additions to the place book.
Coordinates in this file are blocks, except in a landmark Frame, which takes metres.
"""
import math
from pathlib import Path
import struct
import sys

import numpy as np
from scipy.spatial import cKDTree
from shapely.geometry import LineString

import addcar
from landmarks import Frame, PIER, WHEEL, ARCADES
from traffic import NODE, WAY, STEP, PLACE, S, M
from web.trc import PLAT, THING

# Place.pad, also in city_front.h. The low six bits distinguish the members of a scene.
ROLES = ('shore rail seat gate door wheel games shelter keeper queue second ticket chips fish school music '
         'board photo porter brush search quarrel break patrol pair family mole square station park dock high terrace').split()
MARK = 0xa000
K = M/S


def plan(path):
    """Read the town's own street names and lines. Sample long streets all the way along."""
    raw = path.read_bytes()
    magic, n, _, x, z, scale, _ = struct.unpack_from('<8sIIiiII', raw)
    assert magic == b'TRPLAN01'
    tables = {}
    for i in range(n):
        tag, stride, start, size = struct.unpack_from('<4sIII', raw, 32+i*16)
        tables[tag] = raw[start:start+size]
    offset = np.array([x+180, z-488])
    lines = np.frombuffer(tables[b'LINE'], '<u2').reshape(-1, 2)/scale+offset
    for what, _, flags, rank, u, v, _, _, first, count, en, _, _ in struct.iter_unpack('<4B2H2f5I', tables[b'NAME']):
        name = tables[b'TEXT'][en:].split(b'\0', 1)[0].decode()
        if what == 3 and flags & 4 and count >= 2:
            line = LineString(lines[first:first+count])
            for t in (np.arange(math.ceil(line.length/15))+.5)/max(1, math.ceil(line.length/15)):
                yield name, 'high' if rank <= 32 or name == 'High Street' else 'street', line.interpolate(t, normalized=True).coords[0]
        elif what in (1, 2, 7) or what == 4 and any(k in name for k in ('Dock', 'Terminal', 'Quay', 'Market', 'Pier', 'Wheel', 'Arcade')):
            yield name, {1:'square', 2:'park', 7:'station'}.get(what, 'dock'), tuple(np.array([u, v])/scale+offset)


def coords(t):
    return np.column_stack([t['x'], t['z']]).astype(float)/S


class Walks:
    def __init__(self, head, sec):
        self.sec = sec
        self.node = np.frombuffer(sec[b'WNOD'], NODE)
        self.ways = np.frombuffer(sec[b'WWAY'], WAY).copy()
        self.steps = np.frombuffer(sec[b'WPNT'], STEP)
        self.places = np.frombuffer(sec[b'WPLC'], PLACE).copy()
        self.old = coords(self.node)
        self.tree = cKDTree(self.old)
        self.xy = list(self.old)
        self.lines, self.more, self.spots = [], [], []
        self.names = sec[b'PNAM'].decode().rstrip('\0').split('\0')
        self.things = np.frombuffer(sec[b'THNG'], THING)
        self.first = head[3]
        self.plat = np.frombuffer(sec[b'PLAT'], PLAT)
        self.high = np.frombuffer(sec[b'HGHT'], '<i2').reshape(1025, -1)
        self.face = np.frombuffer(sec[b'SURF'], 'u1').reshape(2048, -1)
        self.path = np.column_stack([self.steps['x'], self.steps['z']])/128
        self.counters = []
        self.deck = []

    def named(self, name, default):
        if name in self.names:
            t = self.things[self.things['mesh'] == self.first+self.names.index(name)]
            if len(t):
                uv = t['p'][:, ::2]/S
                p = uv[np.linalg.norm(uv-default, axis=1).argmin()]
                if math.dist(p, default) < 6:
                    return p
        return default

    def node_at(self, p):
        self.xy.append(np.round(np.array(p)*128)/128)
        return len(self.xy)-1

    def join(self, a, b, width=.68, zone=7, kind=3):
        if a == b:
            return
        p, q = [np.round(self.xy[i]*128).astype(int) for i in (a, b)]
        d = math.dist(p, q)*8
        assert d > 1 and min(*p, *q) >= 0 and max(*p, *q) < 65536
        w = int(M*width)
        self.lines.append((a, b, len(self.steps)+len(self.more), d, 2, -1, kind, zone, 0))
        self.more.extend([(*p, w, w), (*q, w, w)])

    def spot(self, role, p, face, number=0, kind=14, room=1):
        self.spots.append((role, np.array(p), math.atan2(face[0], face[1]), number, kind, room))

    def counter(self, f, x, z, dx, dz):
        i = len(self.counters)
        p = np.array(f.uv(x, z))
        step = np.array(f.uv(x+dx, z+dz))-p
        height = self.deck[0]['a'][1] if i < 10 else self.high[tuple(np.rint(p*2).astype(int))]
        self.counters.append((*list(p*S), height, math.atan2(*step)))
        self.spot('keeper', p, step, i)
        for role, gap in [('queue', 1.28), ('second', 2.19)]:
            self.spot(role, p+gap*step, -step, i)

    def pier(self):
        f = Frame(*PIER)
        # The PLAT which goes all the way out, the ride stage, then the pier head.
        for q in self.plat:
            x, z = f.back(*(q['a'][::2]/S))
            end, side = f.back(*(q['b'][::2]/S))
            if abs(z)+abs(side) < .3 and end-x > 10 and 0 <= round(x) <= 195 and q['half'] >= 4*M:
                self.deck.append(q)
        self.deck.sort(key=lambda q: -np.linalg.norm(q['b']-q['a']))
        if not self.deck:
            raise ValueError('Missing pier PLAT')
        uv = f.uv
        root = self.tree.query(uv(-4, 0))[1]
        gate = self.node_at(uv(0, 0))
        self.join(root, gate, 1.1)
        rows = {}
        # Two directions of travel, pinched in to pass BETWEEN each pair of booths.
        for s in (-1, 1):
            last = gate
            for x in [3, 9, 15, 26, 38, 41, 47, 52, 60, 63, 69, 74, 80, 88, 96, 103,
                      109, 113, 123, 128, 134, 142, 146, 149, 155, 160, 164, 167, 173, 178, 185, 190]:
                narrow = any(abs(x-b) <= 3 for b in (44, 66, 152, 170))
                z = 1.25 if narrow or 113 <= x <= 123 or x == 3 else 2.62
                j = rows[x,s] = self.node_at(uv(x, s*z))
                self.join(last, j, .32 if narrow or abs(x-118) <= 10 or x in (3, 52, 74, 160, 178) else .84)
                last = j
            # Go round the Pavilion by both terraces. Its door faces back along the deck.
            for x,z in [(190,10),(190,18),(198,18),(211,18),(224,18),(233.5,18),(233.5,9),(233.5,0)]:
                if z == 0 and s == 1:
                    j = end
                else:
                    j = self.node_at(uv(x,s*z))
                    if z == 0:
                        end = j
                self.join(last,j,.8)
                last = j
            last = rows[109,s]
            for x,z in [(109,10.9),(118,11.5),(127,10.9)]:
                j = self.node_at(uv(x,s*z))
                self.join(last,j,.55)
                last = j
            self.join(last,rows[128,s],.55)
        for x in (9,26,38,52,60,74,88,103,109,128,134,146,160,185,190):
            self.join(rows[x,-1],rows[x,1],.56)

        def at(role,x,z,dx,dz,i=0,kind=14):
            p = np.array(uv(x,z))
            self.spot(role,p,uv(x+dx,z+dz)-p,i,kind)

        for x in (44,66,152,170):
            for s in (-1,1):
                self.counter(f,x-1.82,3.47*s,-1,0)
        for i,(name,z) in enumerate([('helter',6.6),('gallopers',-6)]):
            x0,z0 = f.back(*self.named(name,uv(118,z)))
            self.counter(f, x0-5.6, z0, -1, 0)
        for i,x in enumerate([20.5,33.5,46.5,59.5,72.5,85.5,98.5,137.5,150.5,163.5,176.5]):
            for j,s in enumerate((-1,1)):
                at('seat',x+.83*s,.34*s,0,s,i*2+j,10)
        for i,x in enumerate((11,16,24,32,36,49,55,61,71,75,80,85,87,95,101,135,141,144,156,163,176,180)):
            for j,s in enumerate((-1,1)):
                at('rail',x,4.98*s,0,s,i*2+j,13)
        for i,x in enumerate((7,12,29,56,77,92,100,105,132,146,158,182,188)):
            at('gate',x,(-1 if i%2 else 1)*1.65,1,.4,i)
        # The entrance is five metres beyond the start of the broad head.
        door = f.back(*self.named('pavilion',uv(193,0)))[0]
        if abs(door-193)>1:
            door = 193
        at('door',door-1,0,1,0)
        for i in range(6):
            at('shelter',door-1.08,(-1 if i%2 else 1)*(1.3+.88*(i//2)),-1,0,i)
        for i in range(16):
            s = -1 if i%2 else 1
            at('terrace',194+i//2*5,19.9*s,0,s,i,13)
        for i in range(2):
            at('ticket',46.18+i*1.08,-3.1,1-2*i,0,i)
            at('fish',91.9+1.55*i,4.94,0,1,i)
            at('board',29.75+1.41*i,-3.96,1-2*i,0,i)
            at('search',54+1.25*i,3.81,1-2*i,0,i)
            at('pair',139+i*.73,-4.87,0,-1,i,13)
            at('family',95+i*.7,3.96,0,1,i)
        at('chips',72,-.34,0,-1,0,10)
        at('school',103.9,-3.65,-1,0)
        for i in range(6):
            at('school',101.55+(i%2)*.87,-4.38+i//2*.72,1,0,i+1)
        at('music',82.75,-4.3,0,1)
        at('photo',136,1.43,0,1)
        at('photo',135.6,4.39,0,-1,1)
        at('photo',136.27,4.39,0,-1,2)
        at('porter',63,1.38,1,0)
        at('porter',17,1.73,1,0,1)
        at('brush',78.5,-4.98,0,-1)
        at('break',97.27,.34,0,1,0,10)
        at('patrol',84,2,1,0)
        at('patrol',154,-1.36,-1,0,1)
        # The promenade and the arcades. Use the centres of the actual ride and buildings if relocated.
        w = Frame(*self.named('wheel_frame',WHEEL[:2]),WHEEL[2])
        a = Frame(*ARCADES)
        self.counter(w,-4.65,6.45,0,1)
        for i,(name,x) in enumerate([('arcade_a',-13.4),('arcade_b',12.4)]):
            cx,cz = a.back(*self.named(name,a.uv(x,0)))
            self.counter(a,cx,cz+1.78,0,1)
            for j in range(7):
                side = -1 if j%2 else 1
                self.spot('shelter',a.uv(cx+side*(1.08+j//2*1.49),cz+.82),(1,0),6+i*7+j)
                self.spot('games',a.uv(cx+side*(1.6+j//2*1.54),cz+2.3),(-1,0),i*7+j)
        for j in range(9):
            self.spot('wheel',w.uv(-3.08+j*1.12,8.64),(-1,0),j)
        for j in range(2):
            self.spot('quarrel',w.uv(2+j*1.04,7.72),(0,1-2*j),j)
        for j in range(16):
            self.spot('shore',uv(-4.4+1.1*(j%3),-24+j*3.1),(1,0),j)
        for frame,x,reach in ((a,-13.4,6),(a,12.4,6),(w,0,7)):
            last = None
            for dx in (-reach,0,reach):
                j = self.node_at(frame.uv(x+dx,3.45 if frame is a else 8.27))
                if last is not None:
                    self.join(last,j)
                if dx:
                    self.join(int(self.tree.query(self.xy[j])[1]),j,.44)
                last = j

    def mole(self):
        # Follow the paved breakwater, stopping short of the lighthouse and its footings.
        here = np.array([350.4,151.5])
        last = self.tree.query(here)[1]
        pieces = [p for p in self.plat if p['surface'] == 1 and abs(p['half']/M-4.1) < .08]
        for i in range(24):
            q = next((p for p in pieces if math.dist(p['a'][::2]/S,here)<.06),None)
            if q is None:
                break
            a, here = here, q['b'][::2]/S
            normal = np.array([a[1]-here[1],here[0]-a[0]])/math.dist(a,here)
            j = self.node_at(a+normal*K)
            self.join(last,j,.59)
            if i%2:
                self.spot('mole',a+normal*2.35*K,normal,i,13)
            last = j

    def town(self, names):
        # Subdivide long *existing* ways at their own intermediate steps. Never add a
        # crossing or change a street number used by a light, stop or doorway.
        for i,w in enumerate(self.ways):
            if w['kind'] in (1,4) or w['length'] <= 39*M or w['a'] == w['b']:
                continue
            a,b = int(w['a']), int(w['b'])
            start,n = int(w['first']),int(w['count'])
            path = self.path[start:start+n]
            d = np.r_[0,np.cumsum(np.linalg.norm(np.diff(path,axis=0),axis=1))]
            if d[-1] < .01:
                continue
            d *= float(w['length'])/d[-1]
            cuts = sorted(set(np.searchsorted(d,np.linspace(0,d[-1],math.ceil(d[-1]/(17*M))+1)[1:-1]))-{0,n-1})
            at = self.places['way']==i
            old = self.places['s'].copy() if at.any() else None
            j = 0
            for end in [*cuts,n-1]:
                if d[end] <= d[j]:
                    continue
                k = b if end == n-1 else self.node_at(path[end])
                item = (a,k,start+j,d[end]-d[j],end-j+1,-1,w['kind'],w['zone'],w['pad'])
                if not j:
                    self.ways[i] = item
                else:
                    if old is not None:
                        match = at & (old>=d[j])
                        self.places['way'][match] = len(self.ways)+len(self.lines)
                        self.places['s'][match] = old[match]-d[j]
                    self.lines.append(item)
                j,a = end,k
        base = np.array(self.xy)
        tree = cKDTree(base)
        # Fill the public parts of squares, greens and forecourts. Only across
        # unbroken paving/grass at walking grade, never across a kerb or water.
        wanted = list(names)+[('Goods Yard','dock',(354,312)),('Container Yard','dock',(460,372))]
        spurs = []
        for q in self.places:
            kind = int(q['kind'])
            if kind in (8,12,13,14,19):
                wanted.append(('',{8:'station',12:'square',13:'dock',14:'square',19:'park'}[kind],np.array([q['x'],q['z']])/S))
        for name,role,p in wanted:
            if role == 'street' or not (2 < p[0] < 510 and 2 < p[1] < 510):
                continue
            dist, ids = tree.query(p,8)
            if dist[0] < 9 or dist[0] > 32:
                continue
            for j in ids:
                a = base[j]
                v = np.linspace(a,p,int(math.dist(p,a)*6)+2)
                spots = np.floor(4*(v[:,None,:]+np.array([[0,0],[.19,0],[-.19,0],[0,.19],[0,-.19]]))).astype(int)
                surface = self.face[spots[:,:,0],spots[:,:,1]]
                if not np.isin(surface,[1,3,33]).all():
                    continue
                heights = self.high[tuple(np.rint(2*v).astype(int).T)]
                if np.abs(np.diff(heights.astype(float))).max() > 94:
                    continue
                for point in np.linspace(a,p,math.ceil(math.dist(p,a)/7)+1)[1:]:
                    k = self.node_at(point)
                    self.join(j,k,.32,0,2)
                    j = k
                spurs.append((role,self.xy[j],(a-p)/math.dist(a,p)))
                break
        # Pick a wide walk, with enough room beside the stream. One pair serves
        # overlapping circles, so streets sharing a square do not each add a crowd.
        public = np.concatenate((self.ways,np.array(self.lines,WAY)))
        select = np.isin(public['kind'],[0,2,3]) & (public['length'] > 2*M) & (public['first'] < len(self.steps))
        # Include all intermediate steps of the public ways, not doorways.
        edges = np.concatenate([np.arange(int(w['first']),int(w['first'])+int(w['count'])-1) for w in public[select]])
        edges = np.unique(edges)
        wide = np.maximum(self.steps['left'],self.steps['right'])
        edges = edges[(wide[edges] > .58*M)&(np.linalg.norm(self.path[edges+1]-self.path[edges],axis=1)>.04)]
        tree = cKDTree(self.path[edges])
        used = []
        def pair(role,x,along,across):
            # Distinct feet and destinations even on the first visible tick.
            for sign in (1,-1):
                y = x+along*(sign*1.21*K)
                if min(y)>0 and max(y)<512 and not self.face[tuple((y*4).astype(int))]&24:
                    used.append((role,x))
                    self.spot(role,x,along*sign+across*.34,len(used)%64)
                    self.spot(role,y,-along*sign+across*.34,len(used)%64)
                    return True
            return False
        for role,x,along in spurs:
            if not any(math.dist(x,q)<9 for _,q in used):
                pair(role,x,along,along[::-1]*[-1,1])
        order = ['station','square','park','high','dock','street']
        for name,role,p in sorted(wanted,key=lambda q:order.index(q[1])):
            if role == 'street' or 327 < p[0] < 438 and 67 < p[1] < 102:
                continue
            # Count in the catchment of the aim, not the nearest node to it.
            # A dock shift ends before the evening walk so cannot serve both.
            need = 2 if name and role in ('high','square','park') else 1
            need -= sum(math.dist(p,q)<15.6 and (r!='dock' or role=='dock') for r,q in used)
            if need<=0:
                continue
            for a,j in zip(*tree.query(p,72)):
                if a>16:
                    break
                e = edges[j]
                x = self.path[e]
                if any(math.dist(x,q)<2.8 for _,q in used):
                    continue
                normal = (self.path[e+1]-x)[::-1]*[-1,1]
                normal /= np.linalg.norm(normal)
                if self.steps['left'][e] < self.steps['right'][e]:
                    normal *= -1
                point = x+normal*min(.62*M,wide[e]*.8)/S
                if not (0<point[0]<512 and 0<point[1]<512) or self.face[tuple((point*4).astype(int))]&24:
                    continue
                if pair(role,point,normal[::-1]*[-1,1],-normal):
                    need -= 1
                    if not need:
                        break

    def finish(self):
        ways = np.concatenate([self.ways,np.array(self.lines,WAY)])
        steps = np.concatenate([self.steps,np.array(self.more,STEP)])
        nodes = np.zeros(len(self.xy),NODE)
        nodes['x'],nodes['z'] = np.asarray(self.xy).T*S
        links = [[] for _ in nodes]
        segments = []
        for k,w in enumerate(ways):
            a,b = int(w['a']),int(w['b'])
            links[a].append(k)
            if b != a:
                links[b].append(k)
            if w['kind'] in (1,4):
                continue
            j,n = int(w['first']),int(w['count'])
            segments.extend((k,l) for l in range(j,j+n-1))
        assert all(links) and len(ways)<32000 and len(nodes)<65535 and max(map(len,links))<65535
        nodes['count'] = list(map(len,links))
        nodes['first'][1:] = np.cumsum(nodes['count'][:-1])
        # Project onto the nearest segment, including signed lateral offset from it.
        wi,si = np.array(segments).T
        path = np.column_stack([steps['x'],steps['z']]).astype(float)*8
        a = path[si]
        v = path[si+1]-a
        long = np.linalg.norm(v,axis=1)
        mid = cKDTree(a+v/2)
        places = []
        for role,p,yaw,index,kind,room in self.spots:
            near = mid.query(p*S,24)[1]
            delta = p*S-a[near]
            f = np.clip((delta*v[near]).sum(1)/np.maximum(1,long[near]**2),0,1)
            miss = delta-v[near]*f[:,None]
            m = np.linalg.norm(miss,axis=1).argmin()
            e = near[m]
            way = ways[wi[e]]
            j = int(way['first'])
            arc = np.r_[0,np.cumsum(np.linalg.norm(np.diff(path[j:j+int(way['count'])],axis=0),axis=1))]
            s = (arc[si[e]-j]+f[m]*long[e])*way['length']/max(1,arc[-1])
            d = np.dot(miss[m],v[e,::-1]*[-1,1])/max(1,long[e])
            code = MARK+64*ROLES.index(role)+index
            places.append((*list(p*S),s,d,round(yaw*65536/math.tau)&65535,room,wi[e],-1,kind,way['zone'],code))
        assert len(self.places)+len(places)<32767
        print('nodes ways steps places',len(nodes),len(ways),len(steps),len(self.places)+len(places),
              'new places',len(places),'longest lateral %.2f m'%(max(abs(p[3]) for p in places)/M))
        self.sec.update({b'WNOD':nodes.tobytes(),b'WLNK':np.array([j for a in links for j in a],'<u2').tobytes(),
                         b'WWAY':ways.tobytes(),b'WPNT':steps.tobytes(),b'WPLC':self.places.tobytes()+np.array(places,PLACE).tobytes(),
                         b'LFHT':np.array(self.deck,PLAT).tobytes(),b'LFST':np.array(self.counters,'<f4').tobytes()})


def city(old,new):
    import front_goods
    head,order,sec = addcar.load(old/'city.trc')
    if b'LFST' in sec:
        return
    walks = Walks(head,sec)
    walks.pier()
    walks.mole()
    path = old/'kingsmere.map'
    if not path.exists():
        path = Path(__file__).resolve().parents[3]/'data_deep/tube1/out/kingsmere.map'
    walks.town(plan(path))
    walks.finish()
    front_goods.fit(head,sec)
    order += [(b'LFHT',48),(b'LFST',16),(b'LFMS',4)]
    addcar.save(str(new/'city.trc'),head,order,sec)


def run(old,new):
    if old.resolve()==new.resolve():
        raise ValueError('Use a separate destination')
    new.mkdir(parents=True,exist_ok=True)
    city(old,new)
    import front_acts
    front_acts.refit(old,new)


if __name__ == '__main__':
    run(*map(Path,sys.argv[1:3]))
