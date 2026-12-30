"""run.py reach FILE.rules ROOM ... [--data DIR] [--start MARK] [--goal MARK]

Builds directly from RoomKit. See reach_motion for flight assumptions. Use
'# reach start ROOM/NAME' and '# reach goal ROOM/NAME' for ambiguous sections.
"""
import argparse
from collections import defaultdict, deque
from dataclasses import dataclass
from heapq import heappop, heappush
from importlib import import_module
from itertools import count
import math
from pathlib import Path
import struct
import time

import shapely as sh

from reach_rules import Rules
from reach_links import Graph, Link
from reach_space import xyz, xz, shift, pose, R


def canonical(name):
    return name if name.startswith('kc_') else 'kc_'+name


def build(names):
    kits = {}
    for n in names:
        room = canonical(n)
        default = next((m for m,group in [('closed_a','walk halt coats clerk wait throat'),
                         ('closed_b','storm shed shaft'),('closed_c','bath river shelter home')]
                        if room[3:] in group.split()),None)
        for module in ('stage_12','stage_3','stage_45',default):
            if not module or not Path(__file__).with_name(module+'.py').exists():
                continue
            m = import_module(module)
            builders = getattr(m,'ROOMS',{})
            if not isinstance(builders,dict):
                builders = {r:f for r,f,*rest in builders}
            f = builders.get(room) or getattr(m,'build_'+room[3:],None) or getattr(m,room[3:],None)
            if callable(f):
                kits[room] = f()
                break
        else:
            raise ValueError('No kit builder for '+room)
    return kits


def check_data(folder):
    """Read only the section directories. The pre-bake kits own all geometry."""
    for name in ('rooms.trr','deep.trr','city.trc'):
        path = Path(folder)/name
        if not path.exists() and name=='deep.trr':
            continue
        with path.open('rb') as f:
            header = f.read(32)
            if name.endswith('.trr') and header[:8]==b'TRROOMS2':
                size = struct.unpack_from('<I',header,8)[0]
                table = [struct.unpack('<4sIQQII',f.read(32)) for _ in range(size)]
                print(name,' '.join('%s=%d'%(tag.decode(),n//stride) for tag,stride,_,n,*_ in table
                                    if tag in (b'PLAN',b'USES',b'WORK') and stride))
            else:
                print(name,header[:8],path.stat().st_size,'bytes')


@dataclass(frozen=True)
class Node:
    room: str
    place: int
    state: object
    air: int = 1800
    contact: tuple = ()


@dataclass
class Move:
    src: Node
    dst: Node
    name: str
    points: list
    ticks: int
    share: float
    clock: tuple
    breath: int
    take: str = ''
    rest: bool = False
    launch: tuple = ()


def other(name):
    return name[5:].split('#')[0]


def spot(text,room):
    return tuple(text.split('/',1)) if '/' in text else (room,text)


def fmt(p):
    return '('+','.join('%.2f'%x for x in p)+')'


def reachable(starts,edges):
    todo,seen = deque(starts),set(starts)
    while todo:
        for v in edges.get(todo.popleft(),()):
            if v not in seen:
                seen.add(v)
                todo.append(v)
    return seen


class Section:
    def __init__(self,kits,source='',start=None,goal=None,hook=True):
        self.kits = kits
        self.rules = Rules(kits,source)
        self.cache = {}
        self.hook = hook
        self.names = {r:{n:xyz(p) for n,p,d in k.uses} for r,k in kits.items()}
        self.keys = {n[3:] for r in kits for n in self.names[r] if n.startswith('st_') and not n.startswith('st_leaf')}
        self.keys.update('token'+n[3:] for r in kits for n in self.names[r] if n.startswith('sg_'))
        self.rules.gates = {n[3:] for r in kits for n in self.names[r] if n.startswith('sg_')}
        self.actions = {rule.name for rule in self.rules.events['use']}
        first,last = next(iter(kits)),next(reversed(kits))
        def external(r):
            return [n for n in self.names[r] if n.startswith('neck_') and other(n) not in kits]
        start = start or self.rules.options.get('start')
        goal = goal or self.rules.options.get('goal')
        if not start:
            previous = dict(halt='walk',shed='halt',storm='shed',bath='wait',shaft='bath',river='wait',
                            shelter='lock',throat='wait',walk='high')
            inlet = 'neck_kc_'+previous.get(first[3:],'')
            start = next((n for n in ('start','cp_start',inlet,*external(first)) if n in self.names[first]),None)
        if not goal:
            goal = next((n for n in ('goal','exit',*reversed(external(last)),'kc_park',*self.names[last])
                         if n in self.names[last] and n!=start and (not n.startswith('neck_') or other(n) not in kits)),None)
        if not (start and goal):
            raise ValueError('set # reach start and # reach goal to use or mark names')
        self.start,self.goal = spot(start,first),spot(goal,last)
        for r,n in (self.start,self.goal):
            if n not in self.names[r]:
                raise ValueError('missing endpoint '+r+'/'+n)
        self.fail = set()
        for r in kits:
            for n in self.names[r]:
                if n.startswith(('sg_','sw_')) and n not in self.actions:
                    self.fail.add('no use rule for '+n)
        self.visited = defaultdict(set)
        self.seen = set()
        self.unlocked = set()
        self.machine = set()
        self.by = defaultdict(list)
        self.final = set()
        self.parents = {}
        self.points = {}
        self.cost = {}
        self.limit = 100000
        self.dead = set()

    def graph(self,r,state):
        key = r,state.local(r)
        if key not in self.cache:
            g = Graph(self.kits[r],dict(key[1]),self.hook)
            self.cache[key] = g
            self.fail.update(g.notes)
            g.options = defaultdict(list)
            for name,places in g.spots.items():
                for i,p in places:
                    g.options[i].append((name,p))
            for rule in self.rules.events['near']:
                if rule.name in self.names[r] and rule.actions:
                    for i,p in g.nearby(self.names[r][rule.name],float(rule.args[0])):
                        g.options[i].append((rule.name,p))
        return self.cache[key]

    def locate(self,r,s,p,old,i):
        new = self.graph(r,s)
        if new is old:
            return i,p
        if i>=old.count:
            for j in range(new.count,len(new.places)):
                a,b = old.places[i],new.places[j]
                if a.row==b.row and math.dist(a.p,b.p)<.05:
                    return j,b.p
            return -1,p
        for key,(shape,h,c,a) in old.decks.items():
            if abs(p[1]-h)<.01 and shape.buffer(.001).covers(sh.Point(xz(p))) and key in new.decks:
                _,_,d,b = new.decks[key]
                x,z = p[0]-c[0],p[2]-c[2]
                u,v = math.cos(b-a),math.sin(b-a)
                p = xyz((d[0]+x*u+z*v,p[1]+d[1]-c[1],d[2]+z*u-x*v))
                break
        close = list(new.nearby(p,.22))
        if not close:
            close = [(j,q) for j,q in new.nearby(p,40) if math.dist(xz(q),xz(p))<.12
                     and (new.places[j].kind=='swim' or q[1]<p[1])]
        return min(close,key=lambda pair: math.dist(p,pair[1]),default=(-1,p))

    def near(self,r,path):
        result = []
        for rule in self.rules.events['near']:
            if not rule.actions or rule.name not in self.names[r]:
                continue
            point = self.names[r][rule.name]
            for a,b in zip(path,path[1:] or path):
                d = math.dist(a,b)**2
                t = max(0,min(1,sum((x-u)*(v-u) for x,u,v in zip(point,a,b))/d)) if d else 0
                if math.dist(point,[u+t*(v-u) for u,v in zip(a,b)])<=float(rule.args[0]):
                    result.append(rule.number)
                    break
        return result

    def choices(self,u,g,p):
        i,r,s = u.place,u.room,u.state
        for link in g.links[i]:
            yield link,'',''
        for name,q in g.options[i]:
            self.seen.add((r,name))
            finish = (r,name)==self.goal
            if name.startswith('sg_') and 'took token'+name[3:] not in s.flags:
                self.machine.add(name)
            if name.startswith('neck_') and other(name) in self.kits:
                event = 'neck'
            elif name.startswith('st_'):
                event = 'take'
            elif name in self.actions:
                event = 'use'
            elif finish:
                event = 'exit'
            elif any(rule.name==name and rule.actions for rule in self.rules.events['near']):
                event = 'nearby'
            else:
                continue
            seconds = .5 if event in ('use','take') else 0
            yield Link(i,q,q,event+' '+name,seconds,0),event,name
        times = [t for key,t in s.timers]+list(s.phase)
        if times:
            yield Link(i,p,p,'wait',min(times)/30,0),'wait',''

    def reserve(self,r,s,path,ticks,walk):
        """Time left as the trailing edge clears each closing door. A long
        stretch after a door has no bearing on whether she made it through."""
        out = []
        for key,left in s.timers:
            if key[0]!=r:
                continue
            row = self.rules.rows.get(key)
            if row is None or row[1]!=0:
                out.append((key[1],left-ticks))
                continue
            _,shape,low,high = pose(row,0,0)
            shape = shape.buffer(R)
            distance = sum(math.dist(a,b) for a,b in zip(path,path[1:]))
            at = 0
            last = None
            for a,b in zip(path,path[1:]):
                d = math.dist(a,b)
                if low<max(a[1],b[1])+1.76 and high>min(a[1],b[1])+.01:
                    line = sh.LineString([xz(a),xz(b)])
                    cut = line.intersection(shape)
                    if not cut.is_empty:
                        last = at+max(line.project(sh.Point(p)) for p in sh.get_coordinates(cut))
                at += d
            if last is not None:
                elapsed = math.ceil(30*walk*last/max(.001,distance))
                out.append((key[1],left-elapsed))
        return tuple(out)

    def edges(self,u):
        r,i,s = u.room,u.place,u.state
        if i<0:
            return
        g = self.graph(r,s)
        self.visited[r,s.local(r)].add(i)
        p = self.points[u]
        for l,event,name in self.choices(u,g,p):
            path,walk = g.travel(i,p,l.p)
            if not path:
                continue
            ticks = math.ceil((walk+l.seconds)*30-1.e-6)
            if event=='wait':
                ticks = round(l.seconds*30)
            clock = self.reserve(r,s,path,ticks,walk) if s.timers and event!='wait' else ()
            if any(t<0 for n,t in clock):
                continue
            if not event and any(key[0]==r and left<ticks for key,left in s.timers):
                continue
            a,b = g.places[i],g.places[l.end]
            air = u.air
            diving = 'dive' in (a.kind,b.kind)
            if diving:
                air -= ticks
                if air<0:
                    continue
            target,q,j = r,l.q,l.end
            route = path+list(l.via)+([q] if q!=path[-1] else [])
            state = s
            if s.timers or s.phase:
                state,_ = self.rules.apply(s,r,ticks=ticks)
            near = self.near(r,route)
            key = name[3:] if event=='take' else ''
            delay = 0
            if event in ('take','use','neck') or near:
                result = self.rules.apply(state,r,'leave' if event=='neck' else event,
                                          r if event=='neck' else key or name,near=near)
                if not result:
                    continue
                state,delay = result
            if diving and delay:
                air -= delay
                if air<0:
                    continue
            if delay and (state.timers or state.phase):
                state,_ = self.rules.apply(state,r,ticks=delay)
            if event=='neck':
                target = other(name)
                mate = 'neck_'+r+name[5+len(target):]
                state,_ = self.rules.apply(state,target,'enter',target)
                landing = self.graph(target,state).spots.get(mate)
                if not landing:
                    self.fail.add('unpaired or blocked neck '+target+'/'+mate)
                    continue
                j,q = landing[0]
            elif state.local(r)!=s.local(r):
                j,q = self.locate(r,state,q,g,l.end)
            if event in ('use','nearby') and state==s and (r,name)!=self.goal:
                continue
            finish = (r,name)==self.goal
            if finish and j>=0:
                j = -2
            v = Node(target,j,state,air if b.kind=='dive' else 1800,
                     q if state.timers or b.kind=='dive' or j==-1 else ())
            if v==u:
                continue
            share = max(l.share,(1800-air)/1800 if diving else 0)
            yield Move(u,v,l.move,route,ticks+delay,share,clock,air if diving else -1,key,b.rest,l.p),q

    def search(self):
        r,n = self.start
        state,_ = self.rules.apply(self.rules.start,r,'enter',r)
        graph = self.graph(r,state)
        self.starts = set()
        heap,serial = [],count()
        for i,p in graph.spots[n]:
            u = Node(r,i,state)
            self.starts.add(u)
            self.points[u],self.cost[u] = p,(0,0)
            heappush(heap,(0,0,next(serial),u))
        if not heap:
            self.fail.add('no clear start at '+n)
        reverse = defaultdict(set)
        while heap:
            length,ticks,_,u = heappop(heap)
            if self.cost[u]!=(length,ticks):
                continue
            if len(self.cost)>self.limit:
                self.fail.add('state limit reached, incomplete')
                break
            if u.place==-2:
                self.final.add(u)
                continue
            for move,q in self.edges(u):
                v = move.dst
                self.by[u].append((v,move.take))
                reverse[v].add(u)
                # Tessellation of a continuous flight of stairs adds no moves.
                cost = length+int(move.name not in ('step','stairs','balance','wait')),ticks+move.ticks
                if v not in self.cost or cost<self.cost[v]:
                    self.cost[v],self.points[v],self.parents[v] = cost,q,move
                    heappush(heap,(*cost,next(serial),v))
        self.dead = set(self.cost)-reachable(self.final|self.starts,reverse)
        # A state at the inlet with different inventory can still walk back out.
        exits = {v for v in self.dead if v.room==r and v.place>=0 and
                 any(i==v.place for i,p in self.graph(r,v.state).spots[n])}
        self.dead -= reachable(exits,reverse)
        self.route = []
        if self.final:
            best = min(self.final,key=self.cost.get)
            self.best = best
            while best in self.parents:
                self.route.append(self.parents[best])
                best = self.parents[best].src
            self.route.reverse()
        else:
            self.fail.add('no route')
        for key in sorted(self.keys):
            # A fresh traversal with every pickup of this thing removed. All
            # other transitions are identical because inventory is in the node.
            todo,visited = list(self.starts),set(self.starts)
            while todo:
                u = todo.pop()
                if u in self.final:
                    self.unlocked.add(key)
                    break
                for v,take in self.by[u]:
                    if take!=key and v not in visited:
                        visited.add(v)
                        todo.append(v)
        return self

    def sight(self):
        for r,marks in self.names.items():
            for n,p in marks.items():
                if not n.startswith('see_'):
                    continue
                key = n[4:]
                for (room,local),graph in self.cache.items():
                    if room!=r:
                        continue
                    q = next((marks[s] for s in (key,'st_'+key,'sw_'+key,'sg_'+key) if s in marks),None)
                    if q is None and key in graph.decks:
                        q = graph.decks[key][2]
                    clear = 'missing' if q is None else 'clear' if graph.clear(shift(p,1.6),q) else 'blocked'
                    yield f'{room} {local or "initial"} {n} {clear}'

    def setback(self,m,checkpoint):
        """Miss just short of the far edge. Price the fastest return to takeoff."""
        u = m.src
        g = self.graph(u.room,u.state)
        a,b = m.launch,m.points[-1]
        d = max(math.dist(xz(a),xz(b)),.01)
        miss = tuple(x+(y-x)*min(.5,.30/d) for x,y in zip(b,a))
        below = [(s.at(sh.Point(xz(miss))),i) for i,s in enumerate(g.places[:g.count])
                 if s.y<miss[1]-.3 and sh.intersects_xy(s.shape,*xz(miss)) and s.kind!='dive']
        if not below:
            return checkpoint+m.ticks/30,'checkpoint'
        p,i = max(below,key=lambda item:item[0][1])
        todo = [(0,i,p)]
        seen = set()
        while todo:
            t,j,q = heappop(todo)
            if j in seen:
                continue
            seen.add(j)
            if j==u.place:
                return t+g.travel(j,q,a)[1]+math.sqrt(max(0,miss[1]-p[1])/6.22),'via '+fmt(p)
            for link in g.links[j]:
                if link.end not in seen:
                    heappush(todo,(t+g.travel(j,q,link.p)[1]+link.seconds,link.end,link.q))
        return math.inf,'no local return from '+fmt(p)

    def report(self):
        from reach_report import report
        return report(self)


def main():
    import sys
    if '--tube' in sys.argv:
        import reach_tube
        return reach_tube.main()
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('rules',type=Path)
    parser.add_argument('rooms',nargs='+')
    parser.add_argument('--start')
    parser.add_argument('--goal')
    parser.add_argument('--data',type=Path)
    parser.add_argument('--no-hook',action='store_true')
    options = parser.parse_args()
    start = time.perf_counter()
    if options.data:
        check_data(options.data)
    kits = build(options.rooms)
    section = Section(kits,options.rules.read_text(encoding='utf-8-sig'),options.start,options.goal,not options.no_hook)
    print(section.search().report())
    print('%.2f seconds'%(time.perf_counter()-start))
    return int(bool(section.fail))


if __name__=='__main__':
    raise SystemExit(main())
