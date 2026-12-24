"""The houses of a finished city file as rooms.py sees them: every front at the street with its lot, its name board, its storeys.

    python -B -I run.py lotsof CITY.trc [name of a board ...]      lists the houses that carry it
"""
import math
import struct
import sys
from collections import namedtuple

import numpy as np
from shapely.geometry import Polygon

import facade
from pack import FACADE

S = 1024.
M = 434.
PRISM = np.dtype([('first', '<u4'), ('count', '<u4'), ('low', '<f4'), ('high', '<f4')])
PLACE = np.dtype([('x', '<f4'), ('z', '<f4'), ('s', '<f4'), ('d', '<f4'), ('yaw', '<u2'), ('room', '<u2'), ('way', '<u2'), ('link', '<i2'), ('kind', 'u1'), ('zone', 'u1'),
                  ('pad', '<u2')])
KINDS = ['home', 'shop', 'office', 'pub', 'cafe', 'works', 'school', 'church', 'station', 'hall', 'bench', 'stop', 'stall', 'quay', 'monument', 'phone', 'post', 'news', 'edge', 'grass']
ZONES = ['old', 'village', 'georgian', 'terrace', 'borough', 'city', 'station', 'wharf', 'docklands', 'port', 'works', 'estate', 'suburb']
# The name boards of textures.py in their order.
BOARDS = ['Harcourt & Sons', 'The Copper Kettle', 'Pennington Bakers', 'A. Whitlock Butcher', 'Mere Records', 'Kingsmere Savings Bank', 'Star of Bengal', 'Fairweather Travel',
          'The Three Herons', 'Oddfellows Arms', 'Trimble & Co. Tailors', 'Marlowe Books', 'Lantern Chinese Kitchen', "Saddler's Yard", 'Quayside Chandlery', "Nell's Cafe",
          "Bright's Pharmacy", 'Dunmore Jewellers', 'The Crossed Keys', "Hobb's Hardware", 'Regal Shoes', 'Amber Dry Cleaners', "Fenwicke's", 'The Anchor', 'Papworth Pianos',
          'Corner Greengrocer', 'Golden Fry', 'Swift Repairs', 'Bellamy Antiques', 'Wren Florist', "Tolliver's Toys", 'Minster Tea Rooms', 'Kowalski & Daughter', 'Le Petit Four',
          'Haddon Opticians', 'The Mitre', 'Victory Video', 'Bakhshi Textiles', 'Rosetti Ices', 'Mapstone Maps', 'The Old Dock', 'Fernley Dairy', 'Cutler & Webb', 'Moon & Sixpence',
          'Portside Radio', 'Seven Stars', 'Linden Studio', 'Gallery on the Walls', 'Hartwell Insurance', 'Kemp Estate Agents', 'The Weaver', 'Nightingale Knits', 'Tandem Cycles',
          'Oxley Tobacconist', 'Blue Door Bistro', 'Northfield Co-op', 'Sovereign Cinema', 'Aldhelm Press', 'Pike & Perch', "Cobbler's Last", 'Tide Tables', 'The Ferryman',
          'Ballantyne', 'Lost Property']
Lot = namedtuple('Lot', 'front cell a d wide tall base ring prism low high names boards door place kind zone seed')


def mix(x):
    x &= 0xffffffff
    x ^= x >> 16
    x = x*0x7feb352d & 0xffffffff
    x ^= x >> 15
    x = x*0x846ca68b & 0xffffffff
    return x ^ x >> 16


def boards_of(seed, cells):
    """The names over the shops of a front: one for every cell of `cells` that is a shop, by the front's seed (city.glsl does the same)."""
    return {c: mix(int(seed) ^ (c*2654435 & 0xffffffff)) % 64 for c in cells}


def seed_with(boards, most=1 << 31, step=1 << 22):
    """A seed for a front whose shops shall have these boards {cell: index of BOARDS}, None if there is none below `most`."""
    for lo in range(1, most, step):
        s = np.arange(lo, lo+step, dtype=np.uint64)
        for c, b in boards.items():
            x = s ^ np.uint64(c*2654435 & 0xffffffff)
            for shift, k in ((16, 0x7feb352d), (15, 0x846ca68b)):
                x = (x ^ x >> np.uint64(shift))*np.uint64(k) & np.uint64(0xffffffff)
            s = s[(x ^ x >> np.uint64(16)) % np.uint64(64) == b]
            if not len(s):
                break
        if len(s) and boards_of(s[0], boards) == boards:
            return int(s[0])
    return None


class Town:
    """The sections of a city file."""

    def __init__(self, path):
        raw = open(path, 'rb').read()
        self.head = raw[:32]
        self.sec, self.order = {}, []
        for i in range(struct.unpack_from('<I', raw, 8)[0]):
            tag, stride, at, size = struct.unpack_from('<4sIQQ', raw, 32+24*i)
            self.sec[tag] = [stride, raw[at:at+size]]
            self.order.append(tag)

    def get(self, tag, dtype):
        return np.frombuffer(self.sec[tag][1], dtype)

    def put(self, tag, a):
        a = np.ascontiguousarray(a)
        stride = a.dtype.itemsize*(int(np.prod(a.shape[1:])) if a.ndim > 1 else 1)
        if tag not in self.sec:
            self.order.append(tag)
        self.sec[tag] = [stride, a.tobytes()]

    def write(self, path):
        pos, table, body = 32+24*len(self.order), b'', []
        for tag in self.order:
            stride, data = self.sec[tag]
            pos = (pos+15) & ~15
            table += struct.pack('<4sIQQ', tag, stride, pos, len(data))
            body.append((pos, data))
            pos += len(data)
        with open(path, 'wb') as f:
            f.write(self.head[:8]+struct.pack('<I', len(self.order))+self.head[12:32]+table)
            for p, data in body:
                f.write(b'\0'*(p-f.tell()))
                f.write(data)

    # ------------------------------------------------------------------------------------------
    def height(self, u, v):
        h = self.get(b'HGHT', '<i2')
        n = int(round(math.sqrt(len(h))))
        h = h.reshape(n, n)
        u, v = np.clip(np.asarray(u, float)*2, 0, n-1.001), np.clip(np.asarray(v, float)*2, 0, n-1.001)
        i, j = u.astype(int), v.astype(int)
        f, g = u-i, v-j
        return (h[i, j]*(1-f)+h[i+1, j]*f)*(1-g)+(h[i, j+1]*(1-f)+h[i+1, j+1]*f)*g

    def above(self, lot):
        """The first row of windows over a street floor: (first cell, cells, height, front), None if it leans out."""
        f = self.get(b'FACD', FACADE)
        o = f['o'][lot.front]
        hit = np.flatnonzero((np.abs(f['o'][:, 0]-o[0]) < 4) & (np.abs(f['o'][:, 2]-o[2]) < 4) & (np.abs(f['o'][:, 1]-o[1]-lot.tall) < 4)
                             & (np.abs(f['along']-f['along'][lot.front]).max(1) < 1e-3))
        if not len(hit) or f['cell'][hit[0], 1] < 1000:
            return None
        q = f[hit[0]]
        return int(q['grid']), int(q['cols']), float(q['cell'][1]), int(hit[0])

    def things(self, name):
        """Rows of THNG with this name: [(row, x z in blocks, y, yaw in degrees)]."""
        from pack import THING
        names = self.sec[b'PNAM'][1].split(b'\0')
        k = names.index(name.encode())+struct.unpack_from('<6I', self.head, 8)[3]
        t = self.get(b'THNG', THING)
        return [(int(i), (float(t['p'][i, 0])/S, float(t['p'][i, 2])/S), float(t['p'][i, 1]), float(t['yaw'][i])*360/65536) for i in np.flatnonzero(t['mesh'] == k)]

    def lots(self):
        """Every front with a street floor, joined to the house behind it and to the place people walk to."""
        f, grid = self.get(b'FACD', FACADE), self.get(b'GRID', '<u2')
        ring, prism = self.get(b'RING', '<f4').reshape(-1, 2)/S, self.get(b'PRSM', PRISM)
        place = self.get(b'WPLC', PLACE)
        edges = {}
        for i, q in enumerate(prism):
            r = ring[q['first']:q['first']+q['count']]
            for a, b in zip(r, np.roll(r, -1, 0)):
                edges.setdefault((round(float(a[0])*4), round(float(a[1])*4)), []).append((i, a, b))
        at = np.stack([place['x'], place['z']], 1)/S
        out = []
        for i, q in enumerate(f):
            if q['rows'] != 1 or q['cell'][1] < 1200:
                continue
            cells = grid[q['grid']:q['grid']+q['cols']]
            names = [facade.NAMES[c] if c < len(facade.NAMES) else '' for c in cells]
            if not any(names):
                continue
            a, d = np.array([q['o'][0], q['o'][2]])/S, np.asarray(q['along'], float)
            wide = q['cols']*q['cell'][0]/S
            b = a+d*wide
            mine = None
            k = (round(a[0]*4), round(a[1]*4))
            for x in (0, -1, 1):
                for z in (0, -1, 1):
                    for p, u, v in edges.get((k[0]+x, k[1]+z), ()):
                        if math.dist(u, a) < .03 and math.dist(v, b) < .03 and prism[p]['high'] > q['o'][1]+1000:
                            mine = p
            if mine is None:
                continue
            boards, doors = [], []
            for c, n in enumerate(names):
                board = n.startswith(('shop', 'timber_shop')) or n == 'arcade'
                boards.append(mix(int(q['seed']) ^ (c*2654435 & 0xffffffff)) % 64 if board else -1)
                if 'door' in n:
                    doors.append((c+.5+(.36 if n in ('shop_door', 'shop_plate_door') else 0.))*q['cell'][0]/S)
            r = ring[prism[mine]['first']:prism[mine]['first']+prism[mine]['count']]
            n = np.array([d[1], -d[0]])
            best = None
            for t in doors or [(c+.5)*q['cell'][0]/S for c in range(len(names))]:
                p = a+d*t+n*.42
                e = np.linalg.norm(at-p, axis=1)
                j = int(e.argmin())
                if e[j] < .3:
                    best = j, t
                    break
            pl = place[best[0]] if best else None
            out.append(Lot(i, int(q['grid']), a, d, wide, float(q['cell'][1]), float(q['o'][1]), r, mine, float(prism[mine]['low']), float(prism[mine]['high']), names, boards,
                           best[1] if best else None, best[0] if best else -1, KINDS[pl['kind']] if best else '', ZONES[pl['zone']] if best else '', int(q['seed'])))
        return out


def depth(lot, back=.25, side=.25):
    """How deep a rectangle on the front can be: [(from, to along the front, deep)] in blocks, the best few."""
    g = Polygon(lot.ring).buffer(-1e-3)
    n = np.array([-lot.d[1], lot.d[0]])                       # into the house
    best = []
    for w in np.arange(1.6, lot.wide-.1, .2):
        for t in np.arange(side, lot.wide-w-side+.05, .2):
            lo, hi = .5, 18.
            for _ in range(9):
                m = (lo+hi)/2
                p, q = lot.a+lot.d*t+n*.05, lot.a+lot.d*(t+w)+n*.05
                if g.contains(Polygon([p, q, q+n*(m+back), p+n*(m+back)])):
                    lo = m
                else:
                    hi = m
            best.append((w*lo, t, t+w, lo))
    return max(best) if best else (0, 0, 0, 0)


if __name__ == '__main__':
    t = Town(sys.argv[1])
    lots = t.lots()
    print(len(lots), 'fronts')
    for name in sys.argv[2:]:
        k = BOARDS.index(name) if name in BOARDS else -1
        for q in lots:
            if not (k in q.boards if k >= 0 else name in q.names or name == q.kind):
                continue
            area, t0, t1, deep = depth(q)
            mid = q.a+q.d*(q.door if q.door is not None else q.wide/2)
            print(f'{name:18s} {q.zone:8s} {q.kind:5s} place {q.place:4d} at {mid[0]:6.1f} {mid[1]:6.1f} front {q.wide*S/M:5.1f} m of {len(q.names)}: {",".join(q.names)[:60]:60s} tall {q.tall/M:.2f}  '
                  f'room {(t1-t0)*S/M:4.1f} x {deep*S/M:4.1f} m  storeys {(q.high-q.base)/M:4.1f} m  ground {(float(t.height(*mid))-q.base)/M:+.2f}  corners {len(q.ring)}')
