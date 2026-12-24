"""Where somebody can stand about in Kingsmere without being in anybody's way.

    python -B -I laras_home/occasion_spots.py find CITY.trc U V [REACH]        good places near a point of the plan (blocks)
    python -B -I laras_home/occasion_spots.py check CITY.trc FILE.quest [OUT]  every place an [occasion] of the file uses

A guest stands at the edge of a pavement or on open paving: out of the houses and of every lane, off the doors, clear of
whatever stands there, and with enough of the pavement left for the people of the town to pass him.
"""
import math
from pathlib import Path
import re
import sys

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE/'city'), str(HERE)]
import numpy as np  # noqa: E402
import shapely  # noqa: E402
from shapely.geometry import LineString, Point, box  # noqa: E402

S, M = 1024., 434.
EAST, NORTH = -180, 488                     # the plan's corner in the level
BODY = .26*M/S                              # half a grown person
KINDS = 'home shop office pub cafe works school church station hall bench stop stall quay monument phone post news edge grass'.split()


class City:
    def __init__(self, path):
        import walks
        from traffic import LANE, PLACE, POINT, STEP, WAY
        sec = self.sec = walks.sections(path)
        self.height_ = np.frombuffer(sec[b'HGHT'], '<i2').reshape(1025, 1025)
        self.surf = np.frombuffer(sec[b'SURF'], 'u1').reshape(2048, 2048)
        self.solid = walks.solids(sec, self.height)
        shapely.prepare(self.solid)
        self.things = [(n, g) for n, g, *_ in walks.obstacles(sec)]
        self.tree = shapely.STRtree([g for _, g in self.things])
        lane, pt = np.frombuffer(sec[b'TLAN'], LANE), np.frombuffer(sec[b'TPNT'], POINT)
        self.lanes = [LineString(np.c_[p['x'], p['z']]/S) for l in lane if len(p := pt[l['first']:l['first']+l['count']]) > 1]
        self.lane_tree = shapely.STRtree(self.lanes)
        way, step = np.frombuffer(sec[b'WWAY'], WAY), np.frombuffer(sec[b'WPNT'], STEP)
        self.ways = []
        for w in way:
            q = step[w['first']:w['first']+w['count']]
            if len(q) > 1:
                self.ways.append((np.c_[q['x'], q['z']].astype(float)*8/S, q['left'].astype(float)/S, q['right'].astype(float)/S, int(w['kind']), int(w['crossing'])))
        self.way_lines = [LineString(p) for p, *_ in self.ways]
        self.way_tree = shapely.STRtree(self.way_lines)
        place = np.frombuffer(sec[b'WPLC'], PLACE)
        self.place = place
        self.doors = np.c_[place['x'], place['z']]/S

    def height(self, u, v):
        a, b = min(max(u*2, 0), 1023.99), min(max(v*2, 0), 1023.99)
        i, j = int(a), int(b)
        f, g = a-i, b-j
        h = self.height_
        return float(h[i, j]*(1-f)*(1-g)+h[i+1, j]*f*(1-g)+h[i, j+1]*(1-f)*g+h[i+1, j+1]*f*g)

    def ground(self, u, v):
        return int(self.surf[min(max(int(u*4), 0), 2047), min(max(int(v*4), 0), 2047)] & 7)

    def left(self, u, v):
        """How many metres of the pavement are left beside somebody who stands there; None: no walk goes by."""
        p = Point(u, v)
        best = None
        for i in self.way_tree.query(p.buffer(2.6)):
            pts, l, r, kind, crossing = self.ways[i]
            line = self.way_lines[i]
            s = line.project(p)
            q = line.interpolate(s)
            d = q.distance(p)
            seg = np.searchsorted(np.r_[0, np.cumsum(np.hypot(*np.diff(pts, axis=0).T))], s, side='right')-1
            k = min(max(int(seg), 0), len(pts)-2)
            a, b = pts[k], pts[k+1]
            side = (b[0]-a[0])*(v-a[1])-(b[1]-a[1])*(u-a[0])      # above 0: left of the way in the plan
            room_l, room_r = l[k], r[k]
            off = d if side > 0 else -d
            # what is free on either side of him for the middle of a walker
            clear = max(room_r+off-2*BODY-.04, room_l-off-2*BODY-.04)
            if off > room_l+2*BODY or -off > room_r+2*BODY:
                continue                    # he stands beside the walk
            clear = clear*S/M
            best = clear if best is None else min(best, clear)
        return best

    def faults(self, u, v, lies=False):
        p = Point(u, v)
        out = []
        if self.solid.distance(p) < .20*M/S:
            out.append('in a house')
        if self.ground(u, v) in (0, 6):
            out.append("on the carriageway" if self.ground(u, v) == 0 else "in the water")
        near = [(self.things[i][1].distance(p), self.things[i][0]) for i in self.tree.query(p.buffer(1.))]
        if near and min(near)[0] < .30*M/S:
            out.append('in the '+min(near)[1])
        d = min((self.lanes[i].distance(p) for i in self.lane_tree.query(p.buffer(3.))), default=9.)
        if d*S/M < 1.75:
            out.append(f'{d*S/M:.1f} m from the middle of a lane')
        e = np.hypot(self.doors[:, 0]-u, self.doors[:, 1]-v)
        k = int(e.argmin())
        if e[k]*S/M < .95:
            out.append(f'{e[k]*S/M:.1f} m from a {KINDS[self.place["kind"][k]]}')
        free = self.left(u, v)
        if free is not None and free < .15:
            out.append(f'{free:.2f} m of the pavement left')
        return out

    def find(self, u, v, reach=6., most=8):
        found = []
        spot = Point(u, v)
        for i in self.way_tree.query(spot.buffer(reach)):
            pts, l, r, kind, crossing = self.ways[i]
            if crossing >= 0:
                continue
            line = self.way_lines[i]
            for s in np.arange(.4, line.length-.4, .35):
                q, w = line.interpolate(s), line.interpolate(s+.1)
                if q.distance(spot) > reach:
                    continue
                d = np.array([w.x-q.x, w.y-q.y])
                d /= np.hypot(*d) or 1.
                nrm = np.array([-d[1], d[0]])
                k = min(int(s/line.length*(len(pts)-1)), len(pts)-2)
                for side, room in ((1, l[k]), (-1, r[k])):
                    at = np.array([q.x, q.y])+nrm*side*(room+.02)
                    if self.faults(*at):
                        continue
                    face = -nrm*side
                    found.append((q.distance(spot), at[0], at[1], math.degrees(math.atan2(face[0], face[1])), self.left(*at)))
        found.sort()
        out = []
        for f in found:
            if all(math.hypot(f[1]-g[1], f[2]-g[2]) > 1.2 for g in out):
                out.append(f)
            if len(out) == most:
                break
        return out


def places(text):
    """[(occasion, who, level x, z, yaw)] of a quest file."""
    here = None
    for line in text.splitlines():
        line = line.split(' ;')[0].strip()
        m = re.fullmatch(r'\[occasion (\w+)\]', line)
        if m or line.startswith('['):
            here = m and m.group(1)
        if here and line.startswith('cast'):
            w = line.partition('=')[2].split()
            yield here, w[0], *map(float, w[1:4])


def main():
    what, city = sys.argv[1], City(sys.argv[2])
    if what == 'find':
        u, v = float(sys.argv[3]), float(sys.argv[4])
        for d, x, z, yaw, free in city.find(u, v, float(sys.argv[5]) if len(sys.argv) > 5 else 6.):
            print(f'plan {x:.2f} {z:.2f}  level {x+EAST:.2f} {z+NORTH:.2f} {yaw:.0f}  y {2560-city.height(x, z):.0f}  {free if free is None else round(free, 2)} m left')
        return
    bad = 0
    for name, who, x, z, yaw in places(Path(sys.argv[3]).read_text('utf8')):
        if z < NORTH:
            continue
        f = city.faults(x-EAST, z-NORTH, lies=who == 'pilgrim')
        bad += bool(f)
        free = city.left(x-EAST, z-NORTH)
        print(f'{name:16s} {who:14s} {x:8.2f} {z:8.2f}  y {2560-city.height(x-EAST, z-NORTH):5.0f}  {"open" if free is None else f"{free:.2f} m left"}  {"; ".join(f) or "good"}')
    print(bad, 'faults')
    sys.exit(bad > 0)


if __name__ == '__main__':
    main()
