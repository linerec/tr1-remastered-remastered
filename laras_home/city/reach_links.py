"""Directed transfers between walkable areas, ironwork and handholds."""
from collections import defaultdict
from dataclasses import dataclass
from functools import lru_cache
import math

import shapely as sh
from shapely.ops import nearest_points
from scipy.spatial import cKDTree

from reach_motion import U, HAND, FRONT, BODY, LAUNCH, span, flight, swing, bar, rope
from reach_space import IRON, STEP, Space, along, dot, shift, unit, xyz, xz

KINDS = 'ledge pipe ladder bar line awning beam rope'.split()


@dataclass(frozen=True)
class Link:
    end: int
    p: tuple
    q: tuple
    move: str
    seconds: float
    share: float
    via: tuple = ()


class Hold:
    rest = False
    def __init__(self,row,g,p):
        self.row,self.g,self.p = row,g,p
        self.kind = KINDS[g[0]]
        self.n = tuple(g[3])
        self.y = p[1]
        self.foot = shift(along(p,self.n,FRONT),-HAND)


@lru_cache(4096)
def releases(kind,rise,catch,length):
    return sorted(swing(kind,rise,catch,length),reverse=True)


class Graph(Space):
    def __init__(self,k,values=None,hook=True):
        super().__init__(k,values or {})
        self.links = defaultdict(list)
        self.spots = defaultdict(list)
        self.hook = hook
        self.notes = []
        self.walks()
        self.holds()
        self.rough()
        self.actions()

    def link(self,i,j,p,q,name,seconds,share=0,via=()):
        if i!=j and share<=1.000001:
            self.links[i].append(Link(j,p,q,name,float(seconds),float(share),tuple(via)))

    def arc(self,p,q,mode,t,catch=False,release=None):
        # Check each crossed prism over its interval of flight ticks.
        a = p if release is None else shift(p,release[1])
        if mode in ('leap','drop','lunge'):
            a = shift(p,-HAND)
        n = unit(p,q)
        if mode=='leap':
            a = along(a,n,FRONT)
        b = along(q,n,-.26) if catch else q
        d = math.dist(xz(a),xz(b))
        if d<.01:
            return self.clear(a,shift(b,-HAND if catch else 0),BODY,.07)
        ray = sh.LineString([xz(a),xz(b)])
        path = flight(*(release[2:] if release else LAUNCH[mode]))
        for ix in self.walls.query(ray):
            _,lo,hi = self.raw[ix]
            if hi<=min(a[1],q[1]-(HAND if catch else 0))+.015 or lo>a[1]+BODY+5:
                continue
            inter = self.padded[ix].intersection(ray)
            if inter.is_empty:
                continue
            line = sh.get_coordinates(inter)
            x,z = xz(a)
            start = max(0,int(math.dist((x,z),line[0])/d*t))
            end = min(t,math.ceil(math.dist((x,z),line[-1])/d*t))
            for tick in range(start,end+1):
                y = a[1]+(path[tick-1][2] if tick else 0)
                if tick==t and not catch:
                    y = q[1]
                if y+.06<hi and y+BODY>lo+.01:
                    return False
        return True

    def jump(self,i,j,p,q,catch=False):
        s = self.places[i]
        d = math.dist(xz(p),xz(q))
        dy = round(q[1]-p[1],5)
        if dy < -9 or dy>4.22:
            return
        for mode in ('stand','run'):
            limit,t = span(mode,dy,catch)
            if d>limit or not t:
                continue
            if mode=='run' and not s.clear.covers(sh.LineString([xz(p),xz(along(p,unit(p,q),-2.36))])):
                continue
            if self.arc(p,q,mode,t,catch):
                share = max(d/limit,dy/(4.21 if catch else 850/U))
                self.link(i,j,p,q,mode+(' catch' if catch else ' jump'),t/30+.2,share)
                return

    def walks(self):
        for i,s in enumerate(self.places):
            for j in sorted(self.tree.query(s.shape,predicate='dwithin',distance=6)):
                if i==j:
                    continue
                o = self.places[j]
                if not (s.a or o.a) and o.y-s.y>2 and o.kind not in ('swim','dive'):
                    continue
                a,b = nearest_points(s.shape,o.shape)
                p,q = s.at(a),o.at(b)
                h,d = q[1]-p[1],a.distance(b)
                if s.a or o.a:
                    candidates = [(p,q)]
                    for ramp in (s,o):
                        if ramp.a:
                            candidates.extend((s.nearest(t),o.nearest(t)) for t in (ramp.a,ramp.b))
                    p,q = min(candidates,key=lambda pair:math.dist(*pair))
                    h,d = q[1]-p[1],math.dist(xz(p),xz(q))
                if 'dive' in (s.kind,o.kind) or 'swim' in (s.kind,o.kind):
                    if d>.55 or (h>1.8 and o.kind=='floor') or (h>1.8 and s.kind=='floor'):
                        continue
                    if not self.clear(shift(p,.1),shift(q,.1),.8,.3):
                        continue
                    dist = math.dist(p,q)
                    self.link(i,j,p,q,'dive' if 'dive' in (s.kind,o.kind) else 'swim',dist/1.3,dist/78)
                elif d<.12 and abs(h)<=STEP+.001:
                    self.link(i,j,p,q,'stairs' if s.a or o.a else 'step',.12,abs(h)/STEP)
                elif s.a or o.a:
                    continue
                elif d<.60 and h<-.35:
                    # Step past the rim before descending. Nearest points on
                    # stacked patches can coincide directly under the deck.
                    for dx,dz in ((0,0),(1,0),(0,1),(-1,0),(0,-1)):
                        land = o.nearest(along(q,(dx,dz),.4))
                        out = (land[0],p[1],land[2])
                        if math.dist(out,p)<=.8 and self.clear(p,out,BODY,.07) and self.clear(out,land,BODY,.07):
                            self.link(i,j,p,land,'drop',math.sqrt(-h/6.22),-h/9)
                            break
                elif d>.05:
                    self.jump(i,j,p,q)

    def holds(self):
        rows = defaultdict(list)
        for row,g in enumerate(self.grips):
            kind,a,b,n,flags,width = g
            if kind==5:
                continue
            length = math.dist(a,b)
            if kind in (1,2,7):
                samples = {0.,1.,min(1.,HAND/length)}
                samples.update((s.y+HAND-a[1])/(b[1]-a[1]) for s in self.places[:self.count]
                               if a[1]<s.y+HAND<b[1] and s.kind=='floor')
            else:
                m = max(2,math.ceil(length/2.4))
                samples = {t/m for t in range(m+1)}
            for t in sorted(samples):
                p = xyz([x+t*(y-x) for x,y in zip(a,b)])
                rows[row].append(len(self.places))
                self.places.append(Hold(row,g,p))
        for row,ids in rows.items():
            kind = self.grips[row][0]
            for i,j in zip(ids,ids[1:]):
                a,b = self.places[i],self.places[j]
                if kind==6:
                    continue
                if not self.clear(a.foot,b.foot,BODY,.10):
                    continue
                d = math.dist(a.p,b.p)
                if kind==4:
                    self.link(i,j,a.p,b.p,'ride line',d/3)
                elif kind in (0,1,2,7):
                    pole = kind!=0
                    self.link(i,j,a.p,b.p,a.kind if pole else 'shimmy',d/(.60 if pole else .62))
                    self.link(j,i,b.p,a.p,'slide down' if pole else 'shimmy',d/(3.25 if pole else .62))
        holds = self.places[self.count:]
        if not holds:
            return
        tree = cKDTree([g.p for g in holds])
        for i,g in enumerate(holds,self.count):
            self.attach(i,g)
            for j in tree.query_ball_point(g.p,7):
                j += self.count
                h = self.places[j]
                if g.row!=h.row and g.kind!='beam' and h.kind!='beam':
                    self.transfer(i,j,g,h)
            if g.kind=='bar' or g.row in self.chains and i==rows[g.row][0]:
                self.swing_out(i,g)
            if self.hook and g.kind in ('bar','beam','line','rope') and i==rows[g.row][len(rows[g.row])//2]:
                self.rope_crossing(g)

    def attach(self,i,g):
        kind,a,b,n,flags,width = g.g
        p = g.p
        top = flags&1 and not flags&2 and (kind==0 and width>=BODY or kind in (1,2,7) and p==xyz(b))
        if top or kind==6:
            for j,q in self.nearby(along(p,n,-.44 if top else 0),.40 if top else .09):
                if abs(q[1]-p[1])>.056 or self.places[j].kind in ('dive','swim'):
                    continue
                if top and not self.clear(shift(along(p,n,.28),.04),shift(q,.04),BODY):
                    continue
                self.link(i,j,p,q,'pull up' if top else 'balance',1 if top else .1)
                if top:
                    self.link(j,i,q,p,'hang',.55)
                else:
                    # The overlap of a beam and the floor below has infinitely
                    # many nearest pairs. Also test both sides at the grip.
                    dx,dz = unit(a,b)
                    for side in (-1,1):
                        outside = along(q,(dz,-dx),side*(width/2+.32))
                        if not self.clear(q,outside,BODY,.07):
                            continue
                        for h in self.tree.query(sh.Point(xz(outside)),predicate='intersects'):
                            deck = self.places[h]
                            land = deck.at(sh.Point(xz(outside)))
                            drop = q[1]-land[1]
                            if .35<drop<=9 and self.clear(outside,land,BODY,.07):
                                self.link(j,h,q,land,'drop',math.sqrt(drop/6.22),drop/9,[outside])
        radius = 22 if self.hook and kind in IRON else 6
        for j in self.tree.query(sh.Point(xz(p)),predicate='dwithin',distance=radius):
            s = self.places[j]
            if s.kind not in ('floor','swim') or s.y>p[1]+8:
                continue
            q = s.nearest(along(p,n,.34))
            d,h = math.dist(xz(q),xz(p)),p[1]-q[1]
            facing = not any(n) or dot(n,unit(p,q))>=.499 or kind in (3,4,6)
            if s.kind=='swim':
                if d<.64 and facing and kind!=6:
                    if 1.4<h<2.35:
                        self.link(j,i,q,p,'swim catch',.6,h/2.35)
                    if 1.4<h<12 and self.clear(g.foot,q,1,.15):
                        self.link(i,j,p,q,'splash',math.sqrt(h/6.22))
                continue
            if self.water(g.foot)>1.75:
                continue
            if kind!=6 and facing and d<6 and h<=4.22:
                if d<=.635 and .88<=h and self.clear(q,g.foot,BODY,.16):
                    if kind in (1,2,7) and abs(h-HAND)<=.25:
                        self.link(j,i,q,p,'grasp '+g.kind,.25)
                    elif kind==0 and h<=1152/U and top:
                        self.link(j,i,q,p,'vault grip',.42,h/(1152/U))
                    elif span('up',round(h,5),True)[1]:
                        self.link(j,i,q,p,'up catch',.7,h/4.21)
                elif d>.63:
                    self.jump(j,i,q,p,True)
            if kind!=6 and d<.58 and HAND-.3<=h<=HAND+9 and facing:
                if self.clear(g.foot,q,BODY,.15):
                    self.link(i,j,p,q,'let go',.17+math.sqrt(max(0,h-HAND)/6.22),max(0,h-HAND)/9)
            if kind in (0,1,2,7) and d>.6 and dot(n,unit(p,q))>.95:
                limit,t = span('leap',round(-h,5))
                if d<=limit and self.arc(p,q,'leap',t):
                    self.link(i,j,p,q,'leap back',t/30,d/limit)
            if self.hook and kind in IRON and h>2.35:
                self.cast(j,i,s,g,q)

    def cast(self,j,i,s,g,q):
        p = g.p
        # A hook on a beam must clear the side of the girder, including the winch path.
        if g.kind=='beam':
            _,a,b,_,_,width = g.g
            dx,dz = unit(a,b)
            choices = [(dz,-dx),(-dz,dx)]
        else:
            choices = [g.n]
        for n in choices:
            side = along(p,n,width/2+.31) if g.kind=='beam' else along(p,n,.28)
            start = s.nearest(side) if g.kind=='beam' else q
            hand = shift(start,680/U)
            d = math.dist(hand,p)
            if d>22 or (any(g.n) and dot(g.n,unit(p,start))<-.01):
                continue
            end = shift(side,-HAND)
            if not self.clear(hand,shift(side,-.05)) or not self.clear(start,end,BODY,.15):
                continue
            if g.kind!='beam' and not self.clear(hand,shift(p,-.025)):
                continue
            if g.kind=='beam' and not self.clear(shift(side,.02),shift(p,.02),BODY):
                continue
            self.link(j,i,start,p,'hook '+g.kind,d/90+d/4+.7,d/22,[side])
            break

    def transfer(self,i,j,g,h):
        p,q = g.p,h.p
        d,rise = math.dist(xz(p),xz(q)),round(q[1]-p[1],5)
        if g.kind in ('bar','line'):
            return
        if h.kind=='ledge' and math.dist(p,q)<=(.3 if g.kind=='ledge' else 300/U)+1.e-6 and dot(g.n,h.n)>=-.65:
            if self.clear(g.foot,h.foot,BODY,.1):
                self.link(i,j,p,q,'corner',(.27 if g.kind=='ledge' else .47),math.dist(p,q)/(.3 if g.kind=='ledge' else 300/U))
        elif d<.36 and abs(rise)>.24 and dot(g.n,h.n)>=.49:
            mode = 'drop' if rise<0 else 'lunge'
            _,t = span(mode,rise,True)
            if t and self.clear(g.foot,h.foot,BODY,.12):
                self.link(i,j,p,q,mode+' catch',t/30,abs(rise)/(9.55 if rise<0 else 2.02))
        elif d>.6 and dot(g.n,unit(p,q))>.97 and (not any(h.n) or dot(h.n,unit(q,p))>.49):
            limit,t = span('leap',rise,True)
            if d<=limit and self.arc(p,q,'leap',t,True):
                self.link(i,j,p,q,'leap back catch',t/30,d/limit)

    def swing_out(self,i,g):
        kind = 'bar' if g.kind=='bar' else 'rope'
        length = self.chains.get(g.row,6.)
        pivot = g.p if kind=='bar' else shift(g.p,length)
        for j in self.tree.query(sh.Point(xz(pivot)),predicate='dwithin',distance=16):
            s = self.places[j]
            if s.kind!='floor':
                continue
            q = s.nearest(pivot)
            d = math.dist(xz(pivot),xz(q))
            rise = round(q[1]-pivot[1],4)
            if d<.2 or rise>1 or rise<-length-8:
                continue
            n = unit(pivot,q)
            if kind=='bar' and abs(dot(unit(g.g[1],g.g[2]),n))>.25:
                continue
            opts = releases(kind,rise,False,length)
            if not opts or opts[0][0][0]<d:
                continue
            arc = list(bar()) if kind=='bar' else rope(length)
            for (limit,t),at,r in reversed(opts):
                if limit<d or r[0]>d or limit-d>1.5:
                    continue
                points = [shift(along(pivot,n,v[0]),v[1]) for tick,v in arc[:at]]
                if any(not self.clear(a,b,BODY,.10) for a,b in zip(points,points[1:])):
                    continue
                if self.arc(along(pivot,n,r[0]),q,kind,t,False,r):
                    self.link(i,j,g.p,q,kind+' release t'+str(at),(at+t)/30,d/opts[0][0][0],points[::4])
                    break

    def rope_crossing(self,g):
        """Cast from a lip to iron overhead. Wind to the current straight
        span and release on the first forward pass across a gap."""
        pivot = g.p
        floors = []
        for i in self.tree.query(sh.Point(xz(pivot)),predicate='dwithin',distance=16):
            patch = self.places[i]
            if patch.kind!='floor' or patch.y>pivot[1]-2:
                continue
            p = patch.nearest(pivot)
            if math.dist(xz(p),xz(pivot))>.6:
                floors.append((i,p))
        for i,p in floors:
            palm = shift(p,680/U)
            length = math.dist(palm,pivot)
            if length>22 or not self.clear(palm,shift(pivot,-.04)):
                continue
            n = unit(p,pivot)
            angle = math.acos((pivot[1]-palm[1])/length)
            if not .12<=angle<=1.15:
                continue
            for j,q in floors:
                if i==j or dot(n,unit(pivot,q))<.996:
                    continue
                d = math.dist(xz(pivot),xz(q))
                if d>length*2.4:
                    continue
                options = swing('rope',q[1]-pivot[1],False,length,angle)
                limit = max((v[0][0] for v in options),default=0)
                if d>limit:
                    continue
                for (gap,t),at,rel in sorted(options):
                    if gap<d or gap>d+1.2 or rel[0]>=d:
                        continue
                    feet = [shift(along(pivot,n,r[0]),r[1]) for _,r in rope(length,angle)[:at]]
                    if any(not self.clear(a,b,BODY,.1) for a,b in zip(feet,feet[1:])):
                        break
                    if self.arc(along(pivot,n,rel[0]),q,'rope',t,False,rel):
                        self.link(i,j,p,q,'hook swing t'+str(at),(at+t)/30+length/90,max(length/22,d/limit),feet[::4])
                        break

    def rough(self):
        # Never infer roughness from an ordinary solid. Accept a climb line
        # (feet, lip, normal) or an entire strip (left, right, normal, low, high).
        rows = getattr(self.k,'roughs',getattr(self.k,'rough_faces',()))
        for row in rows:
            if len(row)<3 or not all(hasattr(x,'__len__') for x in row[:2]):
                self.notes.append('unknown rough face '+str(row))
                continue
            a,b,n = row[:3]
            if len(row)>=5 and hasattr(row[4],'__len__') and not hasattr(n,'__len__'):
                a,b,low,high,n = row[:5]
            elif len(row)>=5 and hasattr(n,'__len__'):
                low,high = row[3:5]
            elif len(a)==len(b)==3 and hasattr(n,'__len__'):
                low,high = sorted((a[1],b[1]))
            else:
                self.notes.append('unknown rough face '+str(row))
                continue
            width = math.hypot(a[0]-b[0],a[-1]-b[-1])
            count = max(1,math.ceil(width/1.2))
            for k in range(count+1 if width else 1):
                x,z = (a[c]+k/count*(b[c]-a[c]) for c in (0,-1))
                foot = along((x,low,z),n,.30)
                top = (x,high,z)
                if self.water(foot)>.01 or not self.clear(foot,along(top,n,.30),BODY,.1):
                    continue
                for i,p in self.nearby(foot,.48):
                    for j,q in self.nearby(along(top,n,-.4),.45):
                        if not self.clear(shift(along(top,n,.3),.05),shift(q,.05),BODY):
                            continue
                        d = high-low
                        if d>0 and self.places[i].kind=='floor' and self.places[j].kind=='floor':
                            self.link(i,j,p,q,'rough climb',d/1.4,d/28)
                            self.link(j,i,q,p,'rough descent',d/1.4,d/112)

    def actions(self):
        for name,point,r in self.k.uses:
            p = xyz(point)
            goal = shift(p,-1) if r>0 else p
            for i,q in self.nearby(goal,r if r>0 else .48):
                if r<=0 or self.clear(shift(q,1),p):
                    self.spots[name].append((i,q))
            if r>0:
                for i in range(self.count,len(self.places)):
                    g = self.places[i]
                    if math.dist(shift(g.foot,1),p)<=r and self.clear(shift(g.foot,1),p):
                        self.spots[name].append((i,g.p))
