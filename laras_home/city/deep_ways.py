"""How people get from the doors of a train to the street and back, in the four long stations and the lower bore of High Street.

deep_ways.py OUT_DIR ../../src/city_deep_ways.inl [picture folder]     OUT_DIR holds city.trc and rooms.trr

Walks over the decks (PLAT) between the walls (PRSM) as she would, round everybody who stands, sits or sells there, and never
against a moving stair. One search from the way out finds the way of every door."""
import heapq
import math
import sys
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import numpy as np
import shapely
from shapely.geometry import Polygon

import deep_split
import lotsof
import rooms

M = 434.
CELL = .2
FOOT = .30                                                      # half a pair of shoulders
CARS, CAR, DOOR = 4, 15.6, 4.1
QUEUES = ('stand_', 'lean_', 'sit_', 'stall_', 'busk_', 'sweep_', 'guard_', 'barrier_')
PLAT = np.dtype([('a', '<f4', 3), ('b', '<f4', 3), ('half', '<f4'), ('thick', '<f4'), ('surface', '<u4'), ('pad', '<u4', 3)])


class Site:
    def __init__(self, town, plan, use, name):
        row = [r for r in town.get(b'ROOM', rooms.ROW) if r['name'].decode() == name][0]
        p = [q for q in plan if q['name'].decode() == name][0]
        self.name, self.o, self.along = name, row['o'].astype(float), row['along'].astype(float)
        self.w, self.d, self.h = float(row['w']), float(row['d']), float(row['h'])
        a, c = p['uses']
        self.marks = {}
        for u in use[a:a+c]:
            if u['reach'] < -500:
                self.marks[u['name'].decode()] = (*[float(v) for v in u['p']], -1000-float(u['reach']))
        self.x0, self.z0 = -self.w/2-1, -self.d-1.5
        self.nx, self.nz = int((self.w+2)/CELL)+1, int((self.d+3)/CELL)+1
        self.floors(town.get(b'PLAT', PLAT))
        self.walls(town)

    def local(self, p):
        q = (np.asarray(p, float)-self.o)/M
        x, z = q[..., 0], q[..., 2]
        return np.stack([x*self.along[0]+z*self.along[1], q[..., 1], x*self.along[1]-z*self.along[0]], -1)

    def cells(self, lo, hi):
        i = np.arange(max(0, int((lo[0]-self.x0)/CELL)-1), min(self.nx, int((hi[0]-self.x0)/CELL)+2))
        j = np.arange(max(0, int((lo[1]-self.z0)/CELL)-1), min(self.nz, int((hi[1]-self.z0)/CELL)+2))
        i, j = [v.ravel() for v in np.meshgrid(i, j, indexing='ij')]
        return i, j, self.x0+i*CELL, self.z0+j*CELL

    def floors(self, plat):
        a, b, half = self.local(plat['a']), self.local(plat['b']), plat['half']/M
        near = (np.minimum(a[:, 0], b[:, 0])-half < self.w/2+1) & (np.maximum(a[:, 0], b[:, 0])+half > -self.w/2-1)
        near &= (np.minimum(a[:, 2], b[:, 2])-half < 1) & (np.maximum(a[:, 2], b[:, 2])+half > -self.d-1)
        near &= (np.minimum(a[:, 1], b[:, 1]) > -3) & (np.maximum(a[:, 1], b[:, 1]) < self.h+1)
        self.at = {}                                            # cell: heights one stands at
        for p, q, h in zip(a[near], b[near], half[near]):
            d = (q-p)[[0, 2]]
            length = max(1e-3, float(np.hypot(*d)))
            u = d/length
            c = np.array([[p[0], p[2]], [q[0], q[2]]])
            i, j, x, z = self.cells(c.min(0)-h, c.max(0)+h)
            s = (x-p[0])*u[0]+(z-p[2])*u[1]
            t = (z-p[2])*u[0]-(x-p[0])*u[1]
            on = (s > -.03) & (s < length+.03) & (abs(t) < h+.02)
            y = p[1]+(q[1]-p[1])*np.clip(s/length, 0, 1)
            for ii, jj, v in zip(i[on], j[on], y[on]):
                self.at.setdefault((int(ii), int(jj)), []).append(float(v))
        for k, v in self.at.items():
            v.sort()
            keep = []
            for y in v:
                if keep and y-keep[-1] < .45:
                    keep[-1] = y                                # the upper of two that lie on each other
                else:
                    keep.append(y)
            self.at[k] = keep

    def walls(self, town):
        ring, prism = town.get(b'RING', '<f4').reshape(-1, 2), town.get(b'PRSM', lotsof.PRISM)
        middle = self.local(np.array([[ring[q['first']][0], q['low'], ring[q['first']][1]] for q in prism]))
        near = (abs(middle[:, 0]) < self.w/2+30) & (middle[:, 2] < 30) & (middle[:, 2] > -self.d-30)
        self.wall = {}
        for q in prism[near]:
            low, high = (float(q['low'])-self.o[1])/M, (float(q['high'])-self.o[1])/M
            if high < -.5 or low > self.h or q['count'] < 3:
                continue
            r = ring[q['first']:q['first']+q['count']]
            p = self.local(np.stack([r[:, 0], np.full(len(r), self.o[1]), r[:, 1]], 1))
            g = Polygon(p[:, [0, 2]]).buffer(0).buffer(FOOT-.06)
            if g.is_empty:
                continue
            i, j, x, z = self.cells(g.bounds[:2], g.bounds[2:])
            on = shapely.contains_xy(g, x, z)
            for ii, jj in zip(i[on], j[on]):
                self.wall.setdefault((int(ii), int(jj)), []).append((low, high))

    def clear(self, k, y):
        return not any(low < y+1.7 and high > y+.36 for low, high in self.wall.get(k, ()))

    def graph(self, up):
        """Nodes one may stand at. up: they leave, so no stair that goes down is theirs; otherwise none that goes up."""
        people = [m for n, m in self.marks.items() if n.startswith(QUEUES)]
        belts = []
        for i in range(8):
            a, b = self.marks.get(f'esc_{i}_foot'), self.marks.get(f'esc_{i}_top')
            if a and b:
                belts.append((i, np.array(a[:3]), np.array(b[:3])))
        node, self.belt = {}, {}
        for (i, j), ys in self.at.items():
            x, z = self.x0+i*CELL, self.z0+j*CELL
            for y in ys:
                if not self.clear((i, j), y):
                    continue
                if any(abs(m[1]-y) < 1.2 and (m[0]-x)**2+(m[2]-z)**2 < .47**2 for m in people):
                    continue
                edge = 0
                for a, b in ((2, 0), (-2, 0), (0, 2), (0, -2), (1, 1), (1, -1), (-1, 1), (-1, -1)):
                    if not any(abs(v-y) < .6 for v in self.at.get((i+a, j+b), ())):
                        edge += 1
                cost = 1.
                wrong = False
                for n, a, b in belts:
                    d = (b-a)[[0, 2]]
                    length = float(np.hypot(*d))
                    u = d/length
                    s, t = (x-a[0])*u[0]+(z-a[2])*u[1], (z-a[2])*u[0]-(x-a[0])*u[1]
                    if -.1 < s < length+.1 and abs(t) < .62 and abs(a[1]+(b[1]-a[1])*s/length-y) < .7:
                        if bool(n % 2) != up:
                            wrong = True
                        elif abs(t) > .16:
                            cost = 3.
                        else:
                            self.belt[i, j, round(y, 2)] = n
                if wrong or edge > 2:
                    continue
                if edge or any((i+a, j+b) in self.wall and not self.clear((i+a, j+b), y) for a, b in ((1, 0), (-1, 0), (0, 1), (0, -1))):
                    cost *= 1.8
                node.setdefault((i, j), []).append((y, cost))
        return node

    def near(self, node, p, reach=1.6):
        best, at = 1e9, None
        i0, j0 = round((p[0]-self.x0)/CELL), round((p[2]-self.z0)/CELL)
        r = int(reach/CELL)
        for i in range(i0-r, i0+r+1):
            for j in range(j0-r, j0+r+1):
                for n, (y, _) in enumerate(node.get((i, j), ())):
                    q = math.dist((self.x0+i*CELL, y*2, self.z0+j*CELL), (p[0], p[1]*2, p[2]))
                    if q < best:
                        best, at = q, (i, j, n)
        return at, best

    def search(self, node, start):
        """Seconds of play from everywhere to the start."""
        done, back, queue = {}, {start: None}, [(0., start)]
        cost = {start: 0.}
        steps = [(a, b, math.hypot(a, b)*CELL) for a in (-1, 0, 1) for b in (-1, 0, 1) if a or b]
        while queue:
            c, k = heapq.heappop(queue)
            if k in done:
                continue
            done[k] = c
            i, j, n = k
            y, w = node[i, j][n]
            for a, b, d in steps:
                for m, (h, v) in enumerate(node.get((i+a, j+b), ())):
                    if abs(h-y) > .24*d/CELL:
                        continue
                    if a and b and not any(abs(q-y) < .4 for q, _ in node.get((i+a, j), ())) | any(abs(q-y) < .4 for q, _ in node.get((i, j+b), ())):
                        continue
                    t = c+math.hypot(d, h-y)*(w+v)/2
                    q = (i+a, j+b, m)
                    if t < cost.get(q, 1e9)-1e-9:
                        cost[q], back[q] = t, k
                        heapq.heappush(queue, (t, q))
        return cost, back

    def point(self, node, k):
        return np.array([self.x0+k[0]*CELL, node[k[0], k[1]][k[2]][0], self.z0+k[1]*CELL])

    def straight(self, node, p, q):
        """Whether one may go straight from p to q, and the floor falls evenly there."""
        n = max(1, int(math.hypot(q[0]-p[0], q[2]-p[2])/(CELL*.5)))
        for s in range(n+1):
            r = p+(q-p)*s/n
            here = node.get((round((r[0]-self.x0)/CELL), round((r[2]-self.z0)/CELL)), ())
            if not any(abs(y-r[1]) < .13 for y, _ in here):
                return False
        return True

    def way(self, node, back, k):
        path = []
        while k is not None:
            path.append(k)
            k = back[k]
        p = [self.point(node, q) for q in path]
        belt = [self.belt.get((q[0], q[1], round(node[q[0], q[1]][q[2]][0], 2)), -1) for q in path]
        out, i = [0], 0
        while i < len(p)-1:
            j = i+1
            hi = min(len(p)-1, i+160)
            for t in range(hi, i+1, -1):
                if len(set(belt[i+1:t])) > 1 or (belt[i] != belt[t] and t-i > 1 and set(belt[i+1:t]) != {belt[i]}):
                    continue
                if self.straight(node, p[i], p[t]):
                    j = t
                    break
            out.append(j)
            i = j
        return [(p[q], belt[q] if q == a or belt[q] == belt[a] else -1) for a, q in zip([out[0]]+out[:-1], out)]


def doors(track, ahead):
    """As city_deep_line.inl counts them: car c from the front, j the pair of leaves nearer it."""
    x, y, z, _ = track
    for c in range(CARS):
        for j in (0, 1):
            yield c*2+j, x+ahead*((c-1.5)*CAR+(DOOR if j else -DOOR)), y, z


LINES = {'kd_back': (3,), 'kd_south': (4, 5), 'kd_sea': (6, 7), 'kd_ocean': (8, 9), 'kd_dock': (10, 11)}


def station(name, folder, pictures):
    lines, town = LINES[name], lotsof.Town(Path(folder)/'city.trc')
    _, sec = deep_split.read(Path(folder)/'rooms.trr')
    s = Site(town, np.frombuffer(sec['PLAN'][1], rooms.PLAN), np.frombuffer(sec['USES'][1], rooms.USE), name)
    out = s.marks.get('steps') or s.marks.get('arrival') or (-17.8, 0, -1.69, 0)
    # The last of it is the door itself, which nobody sees through: there they come and go.
    turn = math.radians(out[3]) if name != 'kd_back' else math.pi
    through = np.array(out[:3], float)-np.array([math.sin(turn), 0, math.cos(turn)])*(3.9 if name == 'kd_south' else 1.15)
    rows, line = {}, [name]
    for leaves in (True, False):
        node = s.graph(leaves)
        start, off = s.near(node, out)
        cost, back = s.search(node, start)
        line.append(f'way out {off:.2f} m off, {len(cost)} cells')
        found = []
        for l in lines:
            edge, track = s.marks[f'edge_{l%2}'], s.marks[f'track_{l%2}']
            side = -1. if edge[2] < track[2] else 1.
            gap = abs(edge[2]-track[2])
            for d, x, y, z in doors(track, -1. if l % 2 else 1.):
                lane = 0. if leaves else (1.35 if d % 2 else -1.35)
                want = (x+lane, y, z+side*(gap+(1.0 if leaves else 1.15)))
                best = None
                for shift in (0, .4, -.4, .8, -.8, 1.3, -1.3, 1.9, -1.9, 2.6, -2.6):
                    k, far = s.near(node, (want[0]+shift, y, want[2]+side*abs(shift)*.12), .5)
                    if k in cost and (best is None or far+abs(shift)*.3 < best[1]):
                        best = k, far+abs(shift)*.3
                if best is None:
                    line.append(f'NO WAY line {l} door {d} {"out" if leaves else "in"}')
                    continue
                way = s.way(node, back, best[0])
                if not leaves:
                    way = [(p, way[i+1][1] if i+1 < len(way) else -1) for i, (p, _) in enumerate(way)][::-1]
                way = way+[(through, -1)] if leaves else [(through, -1)]+way
                rows[l, d, int(not leaves)] = way
                found.append((sum(math.dist(a[0], b[0]) for a, b in zip(way, way[1:])), len(way)))
        if found:
            line.append(f'{"out" if leaves else "in"}: {len(found)} ways, {min(found)[0]:.0f} to {max(found)[0]:.0f} m, at most {max(v[1] for v in found)} corners')
    if pictures:
        picture(s, list(rows.items()), Path(pictures)/(name+'.png'))
    return rows, '; '.join(line)


def main():
    folder, target = sys.argv[1], Path(sys.argv[2])
    pictures = sys.argv[3] if len(sys.argv) > 3 else None
    rows = {}
    with ProcessPoolExecutor(5) as pool:
        for ways, line in pool.map(station, LINES, [folder]*5, [pictures]*5):
            print(line)
            rows.update(ways)
    points, first = [], {}
    for k, way in rows.items():
        first[k] = (len(points), len(way))
        points += way
    with open(target, 'w', encoding='ascii', newline='\n') as f:
        f.write('// Made by laras_home/city/deep_ways.py: x y z in the metres of the room, and the moving stair that leads there or -1.\n')
        f.write('constexpr WayPoint wayPoints[] = {\n')
        for i in range(0, len(points), 6):
            f.write(' '.join('{%.2ff,%.2ff,%.2ff,%d},' % (*p, b) for p, b in points[i:i+6])+'\n')
        f.write('};\n// line 3 to 11, door 0 to 7, out and in: first, count\nconstexpr WayRow ways[9][8][2] = {\n')
        for l in range(3, 12):
            f.write('{'+','.join('{'+','.join('{%d,%d}' % first.get((l, d, w), (0, 0)) for w in (0, 1))+'}' for d in range(8))+'},\n')
        f.write('};\n')
    print(len(rows), 'ways of 144,', len(points), 'points')


def picture(s, ways, path):
    from PIL import Image, ImageDraw
    z = 5
    im = Image.new('RGB', (s.nx*z, s.nz*z), (24, 26, 30))
    d = ImageDraw.Draw(im)
    for (i, j), ys in s.at.items():
        y = max(ys)
        c = int(60+90*min(1, y/max(1, s.h)))
        d.rectangle((i*z, j*z, i*z+z-1, j*z+z-1), fill=(c, c, c+10))
    for (i, j), w in s.wall.items():
        if any(low < 1.7 and high > .4 for low, high in w):
            d.rectangle((i*z, j*z, i*z+z-1, j*z+z-1), fill=(110, 50, 40))
    to = lambda p: ((p[0]-s.x0)/CELL*z, (p[2]-s.z0)/CELL*z)
    for n, m in s.marks.items():
        if n.startswith(QUEUES):
            x, y = to(m)
            d.ellipse((x-5, y-5, x+5, y+5), fill=(230, 200, 60))
    for (l, door, w), p in ways:
        d.line([to(q) for q, _ in p], fill=(90, 220, 130) if not w else (110, 160, 255), width=2)
        for (q, _), (r, b) in zip(p, p[1:]):
            if b >= 0:
                d.line([to(q), to(r)], fill=(255, 80, 200), width=4)
    im.save(path)


if __name__ == '__main__':
    main()
