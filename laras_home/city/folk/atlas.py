"""The town as its people know it: streets, house numbers, shops by the name over the door, works, schools.

survey() reads the city file once and freezes what lives are told in terms of (plan.json). bind() finds every frozen
address again in a later city file, so a new plan moves doors and not biographies.
"""
import json
import math
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
S = 1024.
PLACE = np.dtype([('x', '<f4'), ('z', '<f4'), ('s', '<f4'), ('d', '<f4'), ('yaw', '<u2'), ('room', '<u2'), ('way', '<u2'), ('link', '<i2'), ('kind', 'u1'),
                  ('zone', 'u1'), ('pad', '<u2')])
KINDS = ['home', 'shop', 'office', 'pub', 'cafe', 'works', 'school', 'church', 'station', 'hall', 'bench', 'stop', 'stall', 'quay', 'monument', 'phone', 'post',
         'news', 'edge', 'grass']
ZONES = ['old', 'village', 'georgian', 'terrace', 'borough', 'city', 'station', 'wharf', 'docklands', 'port', 'works', 'estate', 'suburb']
HEART = (198., 294.)
HOUSE = 2.9                         # blocks of front to a house
# The name boards of textures.py, in their order: the trade behind each.
SIGNS = [('Harcourt & Sons', 'outfitter'), ('The Copper Kettle', 'cafe'), ('Pennington Bakers', 'baker'), ('A. Whitlock Butcher', 'butcher'), ('Mere Records', 'records'),
         ('Kingsmere Savings Bank', 'bank'), ('Star of Bengal', 'curry'), ('Fairweather Travel', 'travel'), ('The Three Herons', 'pub'), ('Oddfellows Arms', 'pub'),
         ('Trimble & Co. Tailors', 'tailor'), ('Marlowe Books', 'books'), ('Lantern Chinese Kitchen', 'chinese'), ("Saddler's Yard", 'leather'),
         ('Quayside Chandlery', 'chandler'), ("Nell's Cafe", 'cafe'), ("Bright's Pharmacy", 'chemist'), ('Dunmore Jewellers', 'jeweller'), ('The Crossed Keys', 'pub'),
         ("Hobb's Hardware", 'hardware'), ('Regal Shoes', 'shoes'), ('Amber Dry Cleaners', 'cleaner'), ("Fenwicke's", 'furnisher'), ('The Anchor', 'pub'),
         ('Papworth Pianos', 'pianos'), ('Corner Greengrocer', 'greengrocer'), ('Golden Fry', 'chippy'), ('Swift Repairs', 'repairs'), ('Bellamy Antiques', 'antiques'),
         ('Wren Florist', 'florist'), ("Tolliver's Toys", 'toys'), ('Minster Tea Rooms', 'cafe'), ('Kowalski & Daughter', 'deli'), ('Le Petit Four', 'cakes'),
         ('Haddon Opticians', 'optician'), ('The Mitre', 'pub'), ('Victory Video', 'video'), ('Bakhshi Textiles', 'fabric'), ('Rosetti Ices', 'ices'),
         ('Mapstone Maps', 'maps'), ('The Old Dock', 'pub'), ('Fernley Dairy', 'dairy'), ('Cutler & Webb', 'solicitor'), ('Moon & Sixpence', 'pub'),
         ('Portside Radio', 'electrical'), ('Seven Stars', 'pub'), ('Linden Studio', 'photo'), ('Gallery on the Walls', 'gallery'), ('Hartwell Insurance', 'insurance'),
         ('Kemp Estate Agents', 'estate_agent'), ('The Weaver', 'pub'), ('Nightingale Knits', 'wool'), ('Tandem Cycles', 'cycles'), ('Oxley Tobacconist', 'newsagent'),
         ('Blue Door Bistro', 'bistro'), ('Northfield Co-op', 'grocer'), ('Sovereign Cinema', 'cinema_shop'), ('Aldhelm Press', 'printer'), ('Pike & Perch', 'tackle'),
         ("Cobbler's Last", 'cobbler'), ('Tide Tables', 'chandler'), ('The Ferryman', 'pub'), ('Ballantyne', 'hair'), ('Lost Property', 'second_hand')]


def mix(x):
    x &= 0xffffffff
    x ^= x >> 16
    x = x*0x7feb352d & 0xffffffff
    x ^= x >> 15
    x = x*0x846ca68b & 0xffffffff
    return x ^ x >> 16


def sections(path):
    import struct
    raw = open(path, 'rb').read()
    out = {}
    for i in range(struct.unpack_from('<I', raw, 8)[0]):
        t, stride, at, size = struct.unpack_from('<4sIQQ', raw, 32+24*i)
        out[t] = raw[at:at+size]
    return out


def places(sec):
    return np.frombuffer(sec[b'WPLC'], PLACE)


def boards(sec):
    """[(u, v, number in SIGNS)] of the name board over every shop door: the shader's own draw."""
    import facade
    from pack import FACADE
    f, grid = np.frombuffer(sec[b'FACD'], FACADE), np.frombuffer(sec[b'GRID'], '<u2')
    out = []
    for q in f:
        if q['rows'] != 1:
            continue
        for i, c in enumerate(grid[q['grid']:q['grid']+q['cols']]):
            name = facade.NAMES[int(c)] if int(c) < len(facade.NAMES) else ''
            if name.startswith(('shop', 'timber_shop')) or name == 'arcade':
                t = (i+.5+(.36 if name in ('shop_door', 'shop_plate_door') else 0.))*q['cell'][0]/S
                a = q['along']
                k = mix(int(q['seed']) ^ (i*2654435 & 0xffffffff)) % 64
                out.append((q['o'][0]/S+a[0]*t+a[1]*.42, q['o'][2]/S+a[1]*t-a[0]*.42, k))
    return np.array(out)


def streets(edge):
    """[(name, line)]: growth.py's streets under the names names.py gives them."""
    import growth
    import names
    c = growth.build(1190, np.load(edge))
    left = {id(k): list(k) for k in (names.OLD, names.PORT, names.WEST, names.NORTH, names.SOUTH)}
    out = []
    for s in c.streets:
        name = s.name or (left[id(names.lists(s))] or left[id(names.SOUTH)]).pop(0)
        line = s.line
        a, b = line.coords[0], line.coords[-1]
        if math.dist(b, HEART) < math.dist(a, HEART):       # numbers begin at the end nearest to the market cross
            line = line.reverse()
        out.append((name, line, s.width, s.kind))
    return out


NOT_NAMED = ('Ringway',)            # nobody has his front door on the Ringway


class Finder:
    def __init__(self, rows):
        import shapely
        self.rows = rows
        self.lines = [r[1] for r in rows]
        self.shapely = shapely

    def at(self, x, z, avoid=NOT_NAMED):
        """(street, blocks along it, side 0 left 1 right) of a door."""
        p = self.shapely.Point(x, z)
        best = min((l.distance(p)-w/2+(6 if n in avoid else 0)+(3 if k == 'bridge' else 0), i) for i, (n, l, w, k) in enumerate(self.rows))[1]
        l = self.lines[best]
        t = l.project(p)
        a, b = l.interpolate(max(t-.5, 0)), l.interpolate(min(t+.5, l.length))
        side = (b.x-a.x)*(z-a.y)-(b.y-a.y)*(x-a.x)
        return best, t, 0 if side > 0 else 1


def survey(city, edge):
    """The town frozen: {'streets', 'homes', 'premises'}."""
    sec = sections(city)
    p, sign = places(sec), boards(sec)
    rows = streets(edge)
    find = Finder(rows)
    out = dict(streets=[[n, round(l.length, 1), [[round(x, 1), round(y, 1)] for x, y in l.simplify(.4).coords]] for n, l, w, k in rows], homes=[], premises=[])
    used = {}
    doors = []
    for i, q in enumerate(p):
        kind = KINDS[q['kind']]
        if q['kind'] > 9 and kind != 'stall':
            continue
        x, z = float(q['x']/S), float(q['z']/S)
        st, t, side = find.at(x, z)
        doors.append((i, kind, ZONES[q['zone']], x, z, st, t, side, int(q['room'])))
    for i, kind, zone, x, z, st, t, side, room in doors:
        if kind == 'home':
            continue
        name = trade = ''
        if kind in ('shop', 'pub', 'cafe') and len(sign):
            d = np.hypot(sign[:, 0]-x, sign[:, 1]-z)
            k = int(d.argmin())
            if d[k] < 1.2:
                name, trade = SIGNS[int(sign[k, 2])]
        if kind == 'cafe' and not name:
            trade = 'tables'
        n = number(used, st, t, side)
        out['premises'].append([kind, zone, round(x, 2), round(z, 2), st, n, name, trade])
    # Houses stand wall to wall: every front of a residential street is somebody's, and the nearest door of the net is his.
    homes = [d for d in doors if d[1] == 'home']
    by = {}
    for d in homes:
        by.setdefault((d[5], d[7]), []).append(d)
    for (st, side), ds in sorted(by.items()):
        length = rows[st][1].length
        taken = set()
        for i, kind, zone, x, z, _, t, _, room in sorted(ds, key=lambda d: d[6]):
            wide = 4.6 if zone == 'suburb' else 7. if zone == 'estate' else HOUSE
            for off in ((0,) if zone in ('estate', 'suburb') else (0, -1, 1)):
                slot = int((t+off*wide)/HOUSE)
                if slot < 0 or slot*HOUSE > length or slot in taken or (off and any(abs(d[6]-(slot+.5)*HOUSE) < 1.2 and d is not None and d[0] != i for d in ds)):
                    continue
                taken.add(slot)
                n = 2*slot+1+side
                while (st, n) in used:
                    n += 2
                used[st, n] = 1
                l = rows[st][1]
                q = l.interpolate(min(max((slot+.5)*HOUSE, 0), length))
                out['homes'].append([zone, round(x, 2), round(z, 2), st, n, room, round(q.x, 1), round(q.y, 1)])
    return out


def number(used, st, t, side):
    n = 2*int(t/HOUSE)+1+side
    while (st, n) in used:
        n += 2
    used[st, n] = 1
    return n


def save(plan, path=HERE/'plan.json'):
    with open(path, 'w', encoding='utf8', newline='\n') as f:
        f.write('{\n')
        for j, k in enumerate(('streets', 'homes', 'premises')):
            f.write(f'"{k}": [\n'+',\n'.join(json.dumps(r, ensure_ascii=False, separators=(',', ':')) for r in plan[k])+'\n]'+(',' if j < 2 else '')+'\n')
        f.write('}\n')


def load(path=HERE/'plan.json'):
    return json.loads(Path(path).read_text(encoding='utf8'))
