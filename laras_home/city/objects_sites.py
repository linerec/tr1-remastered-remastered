"""Find room on the actual plots. Distances in metres except inside the spatial indices."""
from collections import Counter, defaultdict
from math import atan2, cos, pi, sin
from random import Random
import numpy as np
import shapely as g
from shapely.geometry import Polygon, LineString
from kit import M
from pack import THING, MESH
import holds
import facade
import traffic
import objects_gardens as gardens
import objects_houses as houses
import objects_street as street
from objects_trade import trade
from objects_models import KINDS

LIMIT = 9000


def frame(d):
    return np.array([d, [d[1], -d[0]]])


def box(p, axes, l, r, a, b):
    return Polygon(p+np.array([[l, a], [r, a], [r, b], [l, b]])@axes*M)


def priority(u, v):
    return (117 < u < 241 and 378 < v < 486 or 336 < u < 465 and 323 < v < 405 or
            68 < u < 106 and 22 < v < 62)


class Sites:
    def __init__(self, head, sec, original, bounds):
        self.world = w = holds.Town(head, sec)
        self.bounds = bounds
        self.original = original
        self.adds = []
        self.recent = defaultdict(list)
        self.used = Counter()
        self.no = Counter()
        self.r = Random(19971027)
        self.changes = []
        # The ground-level façade has one grid row. Keep a swept approach in front of every door,
        # including doors in the NEXT plot. A bay projects nearly a metre beyond the prism.
        faces, keep = [], []
        self.upper = defaultdict(list)
        for f in w.front:
            x, y, z = map(float, f['o'])
            if y-w.ground((x,z)) < 860:
                continue
            first, cols = int(f['grid']), int(f['cols'])
            for i, k in enumerate(w.grid[first:first+cols]):
                if k < len(facade.NAMES) and facade.NAMES[k].startswith('sash'):
                    self.upper[round(x), round(z)].append(((i+.5)*float(f['cell'][0])/M, y))
        for f in w.front:
            if f['rows'] != 1 or f['cell'][1] < 950:
                continue
            x, y, z = map(float, f['o'])
            if not (2048 < x < 510*1024 and 2048 < z < 510*1024):
                continue
            p = np.array([x, z])
            if abs(w.ground(p)-y) > 395:
                continue
            start, cols = int(f['grid']), int(f['cols'])
            cells = [facade.NAMES[i] if i < len(facade.NAMES) else '' for i in w.grid[start:start+cols]]
            if not any(cells):
                continue
            axes = frame(f['along'].astype(float))
            width = float(f['cell'][0])/M
            for i, label in enumerate(cells):
                q = p+axes[0]*width*M*(i+.5)
                if 'door' in label or label in ('garage', 'service', 'arcade'):
                    dw = width*.283 if label == 'house_door' else width*.49
                    keep.append(box(q, axes, -dw, dw, -.05, 11.5 if label in ('grand_door', 'lobby_door') else 6.7 if label in ('garage', 'mill_door', 'house_door') else 4))
                elif label == 'bay':
                    keep.append(box(q, axes, -.44*width, .44*width, -.05, 1.13))
            faces.append((p, axes, width, y, cells, float(f['cell'][1])/M))
        self.r.shuffle(faces)
        self.faces = sorted(faces, key=lambda row: not priority(*(row[0]/1024)))
        self.doors = g.STRtree(keep)
        self.walks, self.lanes = [], []
        for tag, dtype, path, typ, unit, lines in (
                (b'WWAY', traffic.WAY, b'WPNT', traffic.STEP, 8., self.walks),
                (b'TLAN', traffic.LANE, b'TPNT', traffic.POINT, 1., self.lanes)):
            pts = np.frombuffer(sec[path], typ)
            xy = np.column_stack([pts['x'], pts['z']])*unit
            for row in np.frombuffer(sec[tag], dtype):
                i, n = int(row['first']), int(row['count'])
                if n > 1:
                    lines.append(LineString(xy[i:i+n]))
        self.walks, self.lanes = g.STRtree(self.walks), g.STRtree(self.lanes)
        # Sleeping, loose and climbable fittings can have no BODY. Reserve their visible bounds too.
        meshes = np.frombuffer(sec[b'MESH'], MESH)
        other = []
        for t in original:
            x, y, z = map(float, t['p'])
            if t['far'] <= 0 or not 0 < x < 524288 or not 0 < z < 524288:
                continue
            if y-w.ground((x, z)) > 2400:
                continue
            m = meshes[t['mesh']]
            r = min(float(m['r'])*.66, 670.)
            if r < 18:
                continue
            other.append(g.box(x-r, z-r, x+r, z+r))
        self.other = g.STRtree(other)

    def ground(self, p):
        surface = int(self.world.surf[tuple(np.clip(np.asarray(p)//256, 0, 2047).astype(int))])
        return self.world.ground(p)-(48 if surface & 8 else 0), surface

    def nearby(self, p):
        i, j = (p//4096).astype(int)
        for a in range(i-1, i+2):
            for b in range(j-1, j+2):
                yield from self.recent.get((a, b), ())

    def remember(self, p, key, poly, low, high):
        self.recent[tuple((p//4096).astype(int))].append((key, poly, low, high, p))
        self.used[key] += 1
        self.changes.append((key, p, low))

    def try_site(self, names, p, axes, y=None, offset=.08, grass=False, wall=False, step=False, unused=False):
        # p on the supporting wall. Offset to the *back*, including overhang and projecting handles.
        # y omitted for free-standing pieces. Require terrain support around the entire footprint.
        if len(self.changes) >= LIMIT:
            return False
        attached = y is not None
        keys = [(name, s) for name in names for s in (0, 1)]
        if unused:
            keys = [k for k in keys if not self.used[k]]
        self.r.shuffle(keys)
        keys.sort(key=lambda key: self.used[key] > 0)
        for key in keys[:4]:
            name, style = key
            mi, lo, hi, far = self.bounds[key]
            x0, y0, z0 = lo
            x1, y1, z1 = hi
            back = 0 if wall and name in ('aerial', 'dish', 'downpipe', 'vent_pipe', 'cable', 'porch') else z0
            gap = min(offset, .055) if name in ('cellar', 'cobbled_drain') else offset
            at = p+M*(axes[1]*(gap-back)-axes[0]*(x0+x1)*.5)
            poly = box(at, axes, x0, x1, z0, z1)
            corners = np.array(poly.exterior.coords)[:4]
            if corners.min() < 512 or corners.max() > 523500:
                continue
            if not attached:
                samples = [self.ground(q) for q in (*corners, at)]
                height, surface = zip(*samples)
                if any(a & 40 or a & 7 in (4, 6) for a in surface) or (grass and sum((a&7)==3 for a in surface)<3):
                    self.no['surface'] += 1
                    continue
                if max(height)-min(height) > (7 if name in gardens.flat else 28):
                    self.no['slope'] += 1
                    continue
                base = min(height)-1-min(y0*M, 0)*.66
                if name == 'cellar':
                    base = height[-1]+.807*M
                if name == 'cobbled_drain' and all((a & 7) == 3 for a in surface) and offset > .08:
                    continue
            else:
                base = y
            low, high = base+y0*M, base+y1*M
            if name in ('escape', 'cellar', 'scaffold') and (len(self.walks.query(poly, predicate='dwithin', distance=.89*M))
                                                               or len(self.doors.query(poly, predicate='intersects'))):
                continue
            if not wall and not step:
                if len(self.doors.query(poly, predicate='intersects')):
                    self.no['approach'] += 1
                    continue
            # A wall fitting has to touch its supporting plane. Only query outward of the brick.
            test = box(at, axes, x0, x1, back+.014, z1) if wall else poly
            if len(self.world.obstacles(test, low, high, 0 if wall else 17)):
                self.no['solid'] += 1
                continue
            if len(self.other.query(test, predicate='intersects')):
                self.no['detail'] += 1
                continue
            if not wall and not step:
                if len(self.walks.query(poly, predicate='dwithin', distance=.89*M)):
                    self.no['walk'] += 1
                    continue
                if len(self.lanes.query(poly, predicate='dwithin', distance=2.67*M)):
                    self.no['road'] += 1
                    continue
            rare = name in gardens.large+street.works+['gnome', 'memorial', 'fountain', 'trough', 'sign', 'phone', 'sundial', 'barrow']
            if any(((k == key or (rare and k[0] == name)) and np.linalg.norm(at-q)<(9 if rare else 7)*M) or
                   (l < high+21 and h > low-21 and g.dwithin(poly, shape, 45))
                   for k, shape, l, h, q in self.nearby(at)):
                self.no['neighbour'] += 1
                continue
            yaw = round(atan2(*axes[0, ::-1])*32768/pi) & 65535
            self.adds.append(((at[0], base, at[1]), yaw, 4096, mi, 0, 0xffffffff, self.r.randrange(1 << 24), far))
            self.remember(at, key, poly, low, high)
            return True
        return False

    def renew(self, head):
        # Inherit the original cap height and plot line. Nothing built across a gap.
        w = self.world
        for t in self.original:
            name = w.names[int(t['mesh'])-head[3]]
            if name not in ('hedge', 'chimney_pot') or t['far'] <= 0:
                continue
            x, y, z = map(float, t['p'])
            p = np.array([x, z])
            if not priority(x/1024, z/1024) and (name == 'chimney_pot' or self.r.random() > .63):
                continue
            pot = name == 'chimney_pot'
            # Use a common treatment for a stretch of approximately one plot width.
            pool = houses.pots if pot else ['privet', 'conifers', 'coping', 'pickets', 'railings', 'gate', 'wicket']
            keys = [(n, s) for n in pool for s in range(2)]
            self.r.shuffle(keys)
            a = int(t['yaw'])*pi/32768
            axes = frame([cos(a), sin(a)])
            if not pot:
                style = (int(x//5250)*31+int(z//5250)*13)%5
                main = pool[style]
                next_to = any(np.linalg.norm(q-p) < 2.55*M and k[0] in gardens.edges for k, _, _, _, q in self.nearby(p))
                if next_to and int((x+z)/131)%7 == 0:
                    main = ('gate', 'wicket')[style%2]
                keys.sort(key=lambda key: (key[0] != main, key[0] in ('gate', 'wicket'), key[0] not in ('privet', 'conifers')))
            for key in keys:
                mi, lo, hi, far = self.bounds[key]
                scale = min(.99, int(t['scale'])/4096) if pot else (1024*int(t['scale'])/4096/M)/(hi[0]-lo[0])
                poly = box(p, axes, lo[0]*scale, hi[0]*scale, lo[2]*scale, hi[2]*scale)
                if not pot:
                    if key[0] in ('gate', 'wicket') and (not next_to or key[0] != main):
                        continue
                    if len(self.doors.query(poly, predicate='intersects')) or len(self.walks.query(poly, predicate='dwithin', distance=.6*M)):
                        break
                    feet = [self.ground(q) for q in [p, *list(poly.exterior.coords)[:4]]]
                    levels = [level for level, _ in feet]
                    if max(levels)-min(levels) > 24 or any(code & 40 for _, code in feet):
                        break
                    y = min(levels)-1-min(0, lo[1]*scale*M)*.72
                if any(key == k and np.linalg.norm(q-p) < (4.1 if pot else 4.05)*M for k, _, _, _, q in self.nearby(p)):
                    continue
                t['mesh'], t['scale'], t['far'], t['tint'] = mi, round(scale*4096), far, 0xffffffff
                t['p'][1] = y
                self.remember(p, key, poly, y, y+hi[1]*scale*M)
                break

    def houses(self):
        r, put = self.r, self.try_site
        for p, axes, width, y, cells, h in self.faces:
            u, v = p/1024
            main = priority(u, v)
            if not main and r.random() > .39:
                continue
            front = 'house_door' in cells
            for i, label in enumerate(cells):
                q = p+axes[0]*M*width*(i+.5)
                def fixed(group, right, above, out=-.006):
                    return put(group, q+axes[0]*M*right, axes, y+above*M, out, wall=True)
                if label == 'house_door':
                    if r.random() < .54:
                        item = r.choice(['alarm', 'basket', 'lamp', 'number'])
                        fixed([item], -.39*width, 1.61 if item == 'number' else r.uniform(2.34, 2.48))
                    if r.random() < .21 and h>3.45 and width>2.53:
                        fixed(['porch'], 0, 3.08)
                    if r.random() < .37 and width > 2.54:
                        put(['milk'], q-axes[0]*width*M*.108, axes, y+150*h*M/1536, .092, step=True)
                    if not main:
                        continue
                    put(['scraper', 'coalhole'], q-axes[0]*width*M*.365, axes, offset=.37)
                    put(['mosaic'], q, axes, offset=.824, grass=True, step=True)
                elif label in ('house_ground', 'house_ground_arch', 'bay'):
                    if label != 'bay' and r.random() < (.52 if front else .29):
                        fixed(['flowerbox'], 0, 420*h/1536+.006)
                    if label != 'bay' and width > 2.47 and r.random() < .56:
                        group = ['tie_x', 'tie_s', 'airbrick', 'cable', 'vent_pipe', 'downpipe', 'aerial', 'dish', 'extractor']
                        item = r.choice(group)
                        fixed([item], width*.388, dict(airbrick=.21, cable=.28, vent_pipe=.25, downpipe=.23,
                              aerial=4.38, dish=3.68).get(item, 2.32))
                    if not front and r.random() < .13 and width > 3.14:
                        sash = self.upper[round(p[0]), round(p[1])]
                        for centre, level in sash:
                            if abs(centre-(i+.5)*width)<.52 and abs(level-y-h*M)<20:
                                fixed(['balcony'], centre-(i+.5)*width, h+.12)
                                break
                    if front or label == 'bay':
                        put(['border', 'roses', 'gnome', 'birdbath', 'mower', 'urn', 'sundial'] if r.random()<.36 else ['border', 'roses'], q, axes,
                            offset=1.31 if label == 'bay' else .61, grass=True)
                        if main or r.random()<.32:
                            put(['border', 'privet', 'conifers'], q, axes, offset=3.79, grass=True)
                    else:
                        if r.random() < .43:
                            put(gardens.large, q, axes, offset=1.19, grass=True)
                        if r.random() < .73:
                            put(gardens.small, q, axes, offset=.36, grass=True)
                        if i==0 and r.random() < .52:
                            # Party return starts at the house rather than isolated in the lawn.
                            put(['lap', 'wall_glass', 'wire', 'railings'], p+axes[1]*M*1.20,
                                frame(axes[1]), offset=.13, grass=True)
                        if main:
                            put(['cellar', 'cobbled_drain', 'dustbin', 'butt'], q, axes, offset=.27)

    def business(self):
        r, put = self.r, self.try_site
        furniture = street.benches+street.posts+street.bins+['cabinet', 'phone', 'notice', 'rack', 'tub', 'fountain', 'sign']
        for p, axes, width, y, cells, h in self.faces:
            u, v = p/1024
            main = priority(u, v)
            for i, label in enumerate(cells):
                q = p+axes[0]*M*width*(i+.5)
                if label in ('lobby', 'lobby_door', 'grand_door', 'shop_wood', 'shop_plate', 'shop_awning', 'arcade'):
                    if not main and r.random() > .46:
                        continue
                    shop = label.startswith('shop')
                    if shop and label != 'shop_awning' and r.random()<.24:
                        put(['awning'], q, axes, y+3.16*M, -.006, wall=True)
                    if 'door' in label:
                        continue
                    group = ['board', 'barrow', 'tub', 'basket_bin'] if shop else furniture
                    put(group, q, axes, offset=1.41 if shop else 1.18)
                    if r.random()<(.42 if main else .14):
                        put(furniture+['trough', 'pay', 'meter', 'grit'], q, axes, offset=3.49)
                    if label == 'lobby' and i==0 and len(cells)>=3 and sum(self.used['memorial', a] for a in (0,1))<2:
                        put(['memorial'], q, axes, offset=8.27)
                elif label in ('service', 'garage', 'mill', 'mill_door'):
                    # Ends of loading bays and blank returns, never across the shutter itself.
                    if width > 2.6 and r.random()<.31:
                        put(['extractor', 'alarm', 'lamp', 'cable'], q+axes[0]*width*.42*M, axes, y+2.38*M, -.004, wall=True)
                    dock = u>334 and 160<v<431
                    if dock and width>3.3 and label=='mill' and r.random()<.23:
                        put(['scaffold'], q, axes, offset=.24)
                    group = trade if dock else ['sacks', 'crates', 'handcart', 'pallet', 'tyres', 'barrel', 'bottles', 'cabinet']
                    for a in (-1, 1):
                        end = q+axes[0]*M*a*(width*.5+1.37)
                        put(group, end, axes, offset=1.23)
                        if dock:
                            put(group+[n for n in street.works if n!='scaffold'], end, axes, offset=5.51)
        # Keep each stop's original passengers, route and board. Furnish only stops with room
        # behind them, looking towards the nearest lane.
        self.waiting = []
        for t in np.frombuffer(self.world.sec[b'TSTP'], traffic.STOP):
            if not self.stop(t):
                self.waiting.append(t)

    def stop(self, t, wide=False, last=False):
        p = np.array([t['x'], t['z']], float)
        lane = self.lanes.geometries[self.lanes.nearest(g.Point(p))]
        foot = np.asarray(lane.interpolate(lane.project(g.Point(p))).coords[0])
        n = foot-p
        length = np.linalg.norm(n)
        if length < 20 or length > 5*M:
            return
        n /= length
        axes = frame([-n[1], n[0]])
        choices = (0, -3.2, 3.2, -1.2, 1.2, -4.8, 4.8, -5.6, 5.6) if last else (-4, 4, -1.8, 1.8) if wide else (-2.5, 2.5)
        if last:
            if any(k[0] in street.shelters for k, *_ in self.nearby(p)):
                return
        for side in choices:
            for setback in ((2.7, 3.5, 4.2, 5, 5.6, 6.1) if last else (5.3, 3.2, 6.1) if wide else (3.8, 4.6)):
                stops = [n for n in street.shelters if not all(self.used[n, s] for s in (0, 1))] if last else street.shelters
                if self.try_site(stops, p+M*(side*axes[0]-setback*n), axes, offset=0, unused=last):
                    return True

    def returns(self):
        # The mill's tall row often starts above a shutter or a door and cannot take a stair.
        # Look for a wide unbroken return, including those on the rear of terraces.
        for p, axes, width, y, cells, h in self.faces:
            if 'house_ground' not in cells or 'house_door' in cells or len(cells)<2:
                continue
            mid = p+axes[0]*M*width*len(cells)*.5
            if not all(self.used['escape', s] for s in (0, 1)) and width*len(cells)>5.62:
                # Centre the top landing on an actual first-floor opening. The mesh origin
                # is the landing, whereas try_site centres the stair's complete footprint.
                for centre, level in self.upper[round(p[0]), round(p[1])]:
                    if centre < 1.1 or centre+5.87 > width*len(cells):
                        continue
                    landing = p+M*centre*axes[0]
                    foot = landing+M*(5.76*axes[0]+.4*axes[1])
                    ground, code = self.ground(foot)
                    top = ground+3.65*M
                    if not code & 40 and -.24*M < top-level < .58*M:
                        if self.try_site(['escape'], landing+2.37*M*axes[0], axes, top, -.005, wall=True):
                            break
            elif not all(self.used['scaffold', s] for s in (0, 1)):
                self.try_site(['scaffold'], mid, axes, offset=.29)
            if all(self.used[n, s] for n in ('escape', 'scaffold') for s in (0, 1)):
                break

    def cellar_access(self):
        # A terrace can share one cellar entry. Prefer the scarcer finish once we know
        # which doors actually fit, without rerolling any of the gardens around them.
        first = len(self.changes)-len(self.adds)
        doors = [i for i in range(first, len(self.changes)) if self.changes[i][0][0] == 'cellar']
        keep, omit = [], []
        for i in sorted(doors, key=lambda i: self.used[self.changes[i][0]]):
            key, p, _ = self.changes[i]
            if any(np.linalg.norm(p-q)<7*M for q in keep):
                omit.append(i)
                self.used[key] -= 1
                if not self.used[key]:
                    del self.used[key]
                self.no['shared cellar'] += 1
            else:
                keep.append(p)
        for i in sorted(omit, reverse=True):
            del self.adds[i-first]
            del self.changes[i]

    def infill(self):
        # Exceptionally deep forecourts and yards can take a standing trailer or a stair flight.
        # Make this a second pass so these scarce places do not crowd out the everyday things.
        def missing(names):
            return [n for n in names if not all(self.used[n, s] for s in (0, 1))]

        for stop in self.waiting:
            if not missing(street.shelters):
                break
            self.stop(stop, True)
        for p, axes, width, y, cells, h in self.faces:
            mid = p+axes[0]*M*width*len(cells)*.5
            u, v = mid/1024
            if 'house_ground' in cells and 'house_door' not in cells:
                if missing(['cellar']) and width*len(cells)>3.7:
                    self.try_site(['cellar'], mid, axes, offset=.055)
                if missing(['cobbled_drain']):
                    # Along a return, hard against the brick, with one end at the corner.
                    for end, direction in ((p, 1), (p+width*len(cells)*M*axes[0], -1)):
                        q = end+M*(1.52*direction*axes[0]+.82*axes[1])
                        if self.try_site(['cobbled_drain'], q-1.5*M*axes[0], frame(-axes[1]), offset=0):
                            break
                if missing(['coalhole']):
                    self.try_site(['coalhole'], mid, axes, offset=.57)
            if 'mill' in cells and missing(['scaffold']):
                self.try_site(['scaffold'], mid, axes, offset=.25)
            if 'mill' in cells or 'service' in cells or 'garage' in cells:
                if u>330 and 160<v<441:
                    need = missing(trade+[n for n in street.works if n!='scaffold'])
                    if need:
                        self.try_site(need, mid, axes, offset=8.11)
            if not missing(gardens.large+['cellar', 'cobbled_drain', 'escape', 'coalhole']+trade+street.works):
                break


def place(head, sec, original, bounds):
    sites = Sites(head, sec, original, bounds)
    sites.renew(head)
    sites.business()
    sites.houses()
    sites.infill()
    sites.returns()
    for t in sites.waiting:
        if all(sites.used[n, s] for n in street.shelters for s in (0, 1)):
            break
        sites.stop(t, wide=True, last=True)
    sites.cellar_access()
    print('Clearance rejections', dict(sites.no))
    print('Unplaced', sorted(set(KINDS)-{n for n, s in sites.used}))
    print(len(sites.changes), 'places,', len(sites.adds), 'added,', len(sites.used), 'forms')
    assert 0 < len(sites.changes) <= LIMIT
    return sites.adds

