"""The town plan of 1997: one sheet for the whole of Lara's Home, from the manor to Kingsmere. src/map_plan.cpp paints it.

    python -B -I run.py townplan CITY.trc LEVEL OUT.map [road=road.txt] [cafe=cafe_marks.txt] [picture=PNG]
                                                        [shire=DIR relief=field.npz]

CITY.trc: the city file, for what stands there (houses, rails, rooms one can enter). LEVEL: the folder with GYM.PHD,
GYM.SRF and GYM.LND, for the country between; without a GYM.LND the country comes from the plan it is built after
(laras_home/shire/plan.py) and its solved heights. Fields, their use and their gates are read out of shire/dress.py as
plain tables (nothing of it is run); houses are the blocks that
GYM.LND leaves to the level, and so are the trees as long as it marks no woods. The streets, parks and water of the city
come from growth.py, which lays them the same way every time; names.py names them. road.txt: the country road, its lanes
and junctions.
Run it again when the city, the level or the road changes: it takes a few seconds.

Everything is in level blocks here: x east, z north. In the file: 1/40 of a block from ORIGIN, two bytes a number.
  SHAP  one shape: sort (SORTS below), first ring, rings, box; in the order they are painted
  RING  first point, points
  PNTS  x z
  NAME  a name: where, rank, sort, from which scale on, its street's line, both languages
  TEXT  the words, UTF-8 and a nought after each
  NODE, EDGE, LINE   the net of streets the way is found on
  AREA  quarters, squares and parks, for the name of the place one is in
"""
import ast
import json
import math
import re
import struct
import sys
import time
import zlib
from pathlib import Path

import numpy as np
import shapely
import shapely.affinity as af
from scipy import ndimage
from shapely.geometry import LineString, MultiLineString, MultiPolygon, Point, Polygon, box
from shapely.ops import linemerge, unary_union

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
import trlev  # noqa: E402

import growth  # noqa: E402
import landmarks  # noqa: E402
import lotsof  # noqa: E402
import names  # noqa: E402
import nods  # noqa: E402
import ocean  # noqa: E402
from growth import SIZE, U0, V0, polygons  # noqa: E402
from surface import Roads  # noqa: E402

S = 1024.
ORIGIN, FINE = (-760, -330), 40                             # 1638 blocks either way
SHEET = box(-759, -329, 877, 1307)
MANOR = 0, 71, 22, 68                                       # the rooms of the house and its gardens: x0 x1 z0 z1
LAND_X = -48, 162                                           # where one can walk, west to east
KEEP = [*range(0, 102), *range(105, 119), 144, 145, 153, 154, 162, 163, 171, 172, *range(179, 186)]      # rooms that stay when the old towns go

# In the order they are painted. The names are those of enum Sort in src/map_plan.h.
SORTS = ('LAND', 'SHOAL', 'HILL', 'PLOUGH', 'CORN', 'SAND', 'ROCK', 'SNOW', 'WOOD', 'CONTOUR', 'HEDGE', 'GARDEN', 'PAVEMENT', 'OLD', 'HOMES', 'TRADE', 'ESTATE', 'YARD',
         'PARK', 'SQUARE', 'RIM', 'WATER', 'POOL', 'PATH', 'LANE', 'MINOR', 'MAJOR', 'RED', 'ISLAND', 'HOUSE', 'SIGHT', 'OPEN', 'DECK', 'RAIL', 'FADE')
SORT = {n: i for i, n in enumerate(SORTS)}
QUARTER, SQUARE, PARK, STREET, SIGHT, SHOP, WATER, STATION, COUNTRY, ROADNO, MANSION = range(11)       # enum What of a name
EYES, PART, WHOLE = 1, 2, 4                                 # flags: named once she has been there; a stretch of a street to write on; its whole line, not written


# ------------------------------------------------------------------------------------------------ names
QUARTERS = [                                                # u, v; scale from which it shows; how far it reaches
    ('Old Town', '구시가', 212, 316, 0), ('St Agnes', '세인트애그니스', 100, 152, 0), ('Alder End', '올더엔드', 92, 416, 0), ('Northfield', '노스필드', 226, 440, 0),
    ('Shipley Wharf', '시플리 부두', 290, 186, 0), ('Docklands', '도크랜즈', 408, 374, 0), ('Seafront', '바닷가', 312, 62, 0), ('South Side', '남쪽 주택가', 236, 72, 0),
    ('Alder Road', '북서쪽 교외', 40, 440, 0), ('North Works', '북쪽 공장 지대', 316, 486, 0), ('The Port', '항만', 446, 440, 0), ('West Side', '서쪽 단지', 30, 108, 0)]
SIGHTS = [                                                  # name, Korean, u, v, scale from which it shows (px a block at 1080 lines)
    ('The Minster', '대성당', 173, 278, 2.2), ('Market Hall', '실내 시장', 229, 275.5, 5), ('City Hall', '시청', 275, 272, 2.2), ('Halcyon Theatre', '핼시언 극장', 239, 347, 3.6),
    ('Sovereign Cinema', '소버린 극장', 209.6, 186, 4), ('Grand Hotel', '그랜드 호텔', 333, 115, 3.2), ('Asteria', '아스테리아 호텔', 308, 110, 6), ('Fish Market', '어시장', 340.5, 150, 3.6),
    ('Ferry Terminal', '페리 터미널', 404, 287, 3), ('Lighthouse', '등대', 410, 183, 3), ('Ocean Terminal', '오션 터미널', 471, 228, 3), ('Power Station', '발전소', 37, 277, 3),
    ('Weir Park', '위어 파크 축구장', 25.8, 183, 2.6), ("Tarn's Brewery", '탄 양조장', 125, 200, 4.5), ('Waterworks', '정수장', 26, 229, 4), ('Gasholder', '가스 저장고', 15.5, 296, 6),
    ('Big Wheel', '대관람차', 329.4, 74.6, 5), ('Pier Pavilion', '부두 파빌리온', 427, 81, 3.2), ('Container Yard', '컨테이너 야적장', 460, 372, 4), ('Goods Yard', '화물역', 354, 312, 5),
    ('Barrow Knoll', '배로 언덕', 296, 15, 3.6)]
OPEN_ = [(80, 'Castle Mound', '성터', PARK), (81, 'Minster Close', '대성당 마당', SQUARE)]
GREENS = {'Castle Mound': '성터', 'Northfield Green': '노스필드 그린', 'St Agnes Green': '세인트애그니스 그린', 'Alder Green': '올더 그린', "Queen's Park": '퀸스 공원',
          'Abbey Meadows': '애비 메도스', 'Market Place': '장터', 'Minster Close': '대성당 마당', 'Exchange Square': '거래소 광장', 'Pleasure Beach': '부두 놀이터', 'Ocean Quay': '오션 부두',
          'City Hall Square': '시청 광장'}
ROOMS = {                                                   # ROOM rows of the city file: name, Korean, sign
    'crossed_keys': ('The Crossed Keys', '크로스드 키스', 'pub'), 'nells': ("Nell's Cafe", '넬스 카페', 'cafe'), 'golden_fry': ('Golden Fry', '골든 프라이', 'food'),
    'arch_pianos': ('Eastwick, Pianos', '이스트윅 피아노', 'shop'), 'mere_records': ('Mere Records', '미어 레코드', 'shop'), 'marlowe': ('Marlowe Books', '말로 서점', 'shop'),
    'oxley': ('Oxley, Tobacconist', '옥슬리 담배 가게', 'shop'), 'lucky_tide': ('Lucky Tide', '럭키 타이드', 'play'), 'ballantyne': ('Ballantyne', '밸런타인 이발소', 'shop'),
    'amber': ('Amber Launderette', '앰버 빨래방', 'shop'), 'library': ('Public Library', '공공 도서관', 'book'), 'sjomannskirke': ("Nordic Seamen's Church", '북유럽 선원 교회', 'church'),
    'kitchen': ('Number 27', '27번지', 'home'), 'old_dock': ('The Old Dock', '올드 독', 'pub'), 'toll_house': ('Toll House Museum', '톨하우스 박물관', 'museum'),
    'slab_lobby': ('Kestrel House', '케스트럴 하우스', 'home'), 'slab_flat': None,
    'victory_video': ('Victory Video', '빅토리 비디오', 'film'), 'penningtons': ('Pennington Bakers', '페닝턴 빵집', 'food'), 'tollivers': ("Tolliver's Toys", '톨리버 장난감 가게', 'shop'),
    'post_office': ('Kingsmere Post Office', '킹스미어 우체국', 'post'), 'booking_hall': ('Booking hall', '매표소', 'station'), 'buffet': ('Refreshment Room', '역 식당', 'cafe'),
    'courier_news': ('The Kingsmere Courier', '킹스미어 쿠리어 신문사', 'press'), 'radio_971': ('Radio Kingsmere 97.1', '라디오 킹스미어 97.1', 'air'),
    'police_desk': ('Police station', '경찰서', 'police'), 'casualty': ('Infirmary, casualty', '병원 응급실', 'care'), 'grand_hotel': ('The Grand Hotel', '그랜드 호텔', 'bed'),
    'sovereign': ('The Sovereign', '소버린 극장', 'film'),
    'copper_kettle': ('The Copper Kettle', '코퍼 케틀', 'cafe'), 'kettle': ('The Copper Kettle', '코퍼 케틀', 'cafe'), 'cafe': ('The Copper Kettle', '코퍼 케틀', 'cafe')}
SIGNS = ('', 'pub', 'cafe', 'food', 'shop', 'play', 'book', 'church', 'home', 'museum', 'station', 'port', 'light', 'car', 'garage', 'post', 'police', 'care', 'press', 'air', 'bed', 'film')
RIVER_NAME = 'River Mere', '미어강'
SEA_NAME = 'English Channel', '영국 해협'
MANOR_NAME = 'Croft Manor', '크로프트 저택'
COUNTRY_NAMES = [                                           # name, Korean, x, z, sign, scale
    ('The church', '교회', 119, 82, 'church', 1.7), ('Building site', '공사 현장', 169.5, 0, '', 3.), ('Water mill', '물레방앗간', -23.5, 158, 'home', 1.7),
    ('Cider barn', '사과주 헛간', -5, 318, 'home', 1.7), ('Lighthouse', '등대', 150.5, 323, 'light', 1.3), ('Listening post', '청음 초소', 115, 477, 'home', 1.7),
    ('Home Farm', '농장', 13, 192, 'home', 1.7), ('The sands', '모래 해변', 172, 192, '', 2.), ('The mountain', '눈 덮인 산', 158, 42, '', 2.), ('Wend Brook', '웬드 개울', 30, 160, 'brook', 2.2)]


# ------------------------------------------------------------------------------------------------ small helpers
def shift(g):
    """From the plan's blocks to the level's."""
    return af.translate(g, U0, V0)


def tidy(g, least=.4, fine=.03):
    if g.is_empty:
        return g
    g = g.simplify(fine) if fine else g
    return MultiPolygon([p for p in polygons(g if g.is_valid else g.buffer(0), least)])


def cells(mask, x0, z0):
    """The blocks of a grid as one shape."""
    rows = []
    for i in range(mask.shape[1]):
        m = np.r_[0, mask[:, i].astype(int), 0]
        d = np.flatnonzero(np.diff(m))
        rows += [box(x0+a, z0+i, x0+b, z0+i+1) for a, b in zip(d[::2], d[1::2])]
    return unary_union(rows) if rows else Polygon()


def soft(g, r, fine=.12):
    """Corners of the grid worn off."""
    if g.is_empty:
        return g
    return tidy(g.buffer(r, quad_segs=4).buffer(-2*r, quad_segs=4).buffer(r, quad_segs=4), 1.5, fine)


def level_lines(h, at, x0, z0):
    """Marching squares: the lines where the grid h (at the blocks' middles) passes a height."""
    a = h >= at
    segs = []
    nx, nz = h.shape
    code = a[:-1, :-1]*1+a[1:, :-1]*2+a[1:, 1:]*4+a[:-1, 1:]*8
    for i, j in zip(*np.nonzero((code > 0) & (code < 15))):
        c = code[i, j]
        v = h[i, j], h[i+1, j], h[i+1, j+1], h[i, j+1]

        def cut(p, q):
            t = (at-v[p])/(v[q]-v[p])
            P = ((0, 0), (1, 0), (1, 1), (0, 1))
            return x0+.5+i+P[p][0]+(P[q][0]-P[p][0])*t, z0+.5+j+P[p][1]+(P[q][1]-P[p][1])*t
        s, e, n, w = (0, 1), (1, 2), (2, 3), (3, 0)
        for p, q in {1: [(w, s)], 2: [(s, e)], 3: [(w, e)], 4: [(e, n)], 5: [(w, n), (s, e)], 6: [(s, n)], 7: [(w, n)], 8: [(n, w)], 9: [(n, s)], 10: [(n, e), (w, s)],
                     11: [(n, e)], 12: [(e, w)], 13: [(e, s)], 14: [(s, w)]}[int(c)]:
            segs.append((cut(*p), cut(*q)))
    if not segs:
        return []
    g = linemerge([LineString(q) for q in segs if q[0] != q[1]])
    return [x.simplify(.1) for x in (g.geoms if hasattr(g, 'geoms') else [g]) if x.length > 7]


def round_line(line, r=2.):
    """A road's line without the corners of its marks."""
    p = np.asarray(line.coords)
    return LineString(growth.smooth(p, r)) if len(p) > 2 else line


# ------------------------------------------------------------------------------------------------ the sheet
class Sheet:
    def __init__(self):
        self.shapes, self.rings, self.points = [], [], []
        self.names, self.text, self.known = [], bytearray(b'\0'), {'': 0}
        self.nodes, self.edges, self.lines = [], [], []
        self.areas = []
        self.count = {}
        self.wet = []

    def put(self, sort, g):
        """Polygons go in as they are, lines as open rings."""
        if g is None or g.is_empty:
            return
        if hasattr(g, 'geoms'):
            for q in g.geoms:
                self.put(sort, q)
            return
        if isinstance(g, Polygon):
            g = shapely.geometry.polygon.orient(g, 1)
            rings = [np.asarray(g.exterior.coords)[:-1]]+[np.asarray(i.coords)[:-1] for i in g.interiors]
        elif isinstance(g, LineString):
            rings = [np.asarray(g.coords)]
        else:
            return
        first = len(self.rings)
        lo, hi = np.full(2, 65535), np.zeros(2, int)
        for r in rings:
            q = np.clip(np.rint((r-np.array(ORIGIN))*FINE), 0, 65535).astype(int)
            keep = np.r_[True, np.any(np.diff(q, axis=0) != 0, axis=1)]
            q = q[keep]
            if len(q) < (3 if isinstance(g, Polygon) else 2):
                continue
            self.rings.append((sum(map(len, self.points)) if False else self.total, len(q)))
            self.points.append(q)
            self.total += len(q)
            lo, hi = np.minimum(lo, q.min(0)), np.maximum(hi, q.max(0))
        n = len(self.rings)-first
        if n:
            self.shapes.append((SORT[sort], 0 if isinstance(g, Polygon) else 1, n, first, *lo, *hi))
            c = self.count.setdefault(sort, [0, 0])
            c[0] += 1
            c[1] += sum(k for _, k in self.rings[first:])
    total = 0

    def word(self, s):
        if s not in self.known:
            self.known[s] = len(self.text)
            self.text += s.encode()+b'\0'
        return self.known[s]

    def name(self, what, rank, en, ko, x, z, scale, line=None, width=0., sign='', flags=0, key=''):
        """rank: whose turn it is when two want the same spot, the lowest first. scale: pixels a block, at 1080 lines, from which it shows."""
        first = len(self.lines)
        if line is not None:
            self.lines += [tuple(q) for q in np.asarray(line.simplify(.15).coords)]
        self.names.append((what, SIGNS.index(sign), flags, rank, x, z, scale, width, first, len(self.lines)-first, self.word(en), self.word(ko), self.word(key)))
        return len(self.names)-1

    def area(self, g, name, rank):
        for p in polygons(tidy(g, 1., .4)):
            q = np.asarray(p.exterior.coords)[:-1]
            self.areas.append((name, rank, len(self.lines), len(q)))
            self.lines += [tuple(a) for a in q]

    def write(self, path, stamp):
        pts = np.concatenate(self.points).astype('<u2')
        shapes = np.array(self.shapes, '<u4').reshape(-1, 8)
        shap = np.zeros(len(shapes), np.dtype([('sort', 'u1'), ('open', 'u1'), ('rings', '<u2'), ('first', '<u4'), ('box', '<u2', 4)]))
        shap['sort'], shap['open'], shap['rings'], shap['first'], shap['box'] = shapes[:, 0], shapes[:, 1], shapes[:, 2], shapes[:, 3], shapes[:, 4:]
        shap = shap[np.argsort(shap['sort'], kind='stable')]
        q = lambda a: np.clip(np.rint((np.asarray(a, float).reshape(-1, 2)-np.array(ORIGIN))*FINE), 0, 65535).astype('<u2')
        name = np.zeros(len(self.names), np.dtype([('what', 'u1'), ('sign', 'u1'), ('flags', 'u1'), ('rank', 'u1'), ('at', '<u2', 2), ('scale', '<f4'), ('width', '<f4'),
                                                   ('first', '<u4'), ('count', '<u4'), ('en', '<u4'), ('ko', '<u4'), ('key', '<u4')]))
        for r, (what, sign, flags, rank, x, z, scale, width, first, count, en, ko, key) in zip(name, self.names):
            r['what'], r['sign'], r['flags'], r['rank'], r['at'], r['scale'], r['width'], r['first'], r['count'], r['en'], r['ko'], r['key'] = \
                what, sign, flags, rank, q((x, z))[0], scale, width, first, count, en, ko, key
        node = q(self.nodes)
        edge = np.zeros(len(self.edges), np.dtype([('a', '<u2'), ('b', '<u2'), ('first', '<u4'), ('count', '<u2'), ('flags', '<u2'), ('name', '<i4'), ('long', '<f4'), ('width', '<f4')]))
        for r, e in zip(edge, self.edges):
            r['a'], r['b'], r['first'], r['count'], r['flags'], r['name'], r['long'], r['width'] = e
        area = np.zeros(len(self.areas), np.dtype([('name', '<i4'), ('rank', '<u4'), ('first', '<u4'), ('count', '<u4')]))
        for r, a in zip(area, self.areas):
            r['name'], r['rank'], r['first'], r['count'] = a
        sections = [(b'SHAP', shap), (b'RING', np.array(self.rings, '<u4')), (b'PNTS', pts), (b'NAME', name), (b'TEXT', np.frombuffer(bytes(self.text), 'u1')), (b'NODE', node),
                    (b'EDGE', edge), (b'LINE', q(self.lines)), (b'AREA', area)]
        head = struct.pack('<8sIIiiII', b'TRPLAN01', len(sections), len(SORTS), *ORIGIN, FINE, stamp)
        table, body, pos = b'', [], len(head)+16*len(sections)
        for tag, a in sections:
            raw = a.tobytes()
            pos = (pos+3) & ~3
            table += struct.pack('<4sIII', tag, a.dtype.itemsize*(int(np.prod(a.shape[1:])) if a.ndim > 1 else 1), pos, len(raw))
            body.append((pos, raw))
            pos += len(raw)
        with open(path, 'wb') as f:
            f.write(head+table)
            for p, raw in body:
                f.write(b'\0'*(p-f.tell()))
                f.write(raw)
        return pos


# ------------------------------------------------------------------------------------------------ the city
class Town:
    """What growth.py and its helpers claim, as kingsmere.py does it, without raising a single house."""

    def __init__(self):
        self.c = growth.build(1190)
        landmarks.claim(self.c)
        nods.claim(self.c)
        self.roads = Roads(self.c)


def korean():
    t = json.loads((HERE.parent/'world'/'townsfolk'/'terms.json').read_text('utf8'))
    return t['streets']


def street_names(c):
    """Every street's name, the way names.py gives them out."""
    left = {id(k): list(k) for k in (names.OLD, names.PORT, names.WEST, names.NORTH, names.SOUTH)}
    out = []
    for s in c.streets:
        out.append(s.name or (left[id(names.lists(s))] or left[id(names.SOUTH)]).pop(0))
    return out


TINT = {'old': 'OLD', 'village': 'OLD', 'georgian': 'HOMES', 'terrace': 'HOMES', 'borough': 'OLD', 'city': 'OLD', 'station': 'OLD', 'wharf': 'TRADE', 'docklands': 'TRADE',
        'port': 'TRADE', 'works': 'TRADE', 'estate': 'ESTATE', 'suburb': 'ESTATE'}


def draw_city(sheet, t, trc):
    c, r = t.c, t.roads
    frame = box(0, 0, SIZE, SIZE)
    by = {}
    for b in c.blocks:
        by.setdefault(TINT[b.zone], []).append(b.shape)
    for k, g in by.items():
        sheet.put(k, shift(tidy(unary_union(g))))
    for g, what, name in c.sites:
        sheet.put('YARD' if what != 'sight' or name not in ('Barrow Knoll',) else 'PARK', shift(tidy(g.difference(r.wet))))
    sheet.put('PARK', shift(tidy(r.green, 1.)))
    river = unary_union([w for k, w in c.wet.items() if k != 'sea']).difference(c.wet['sea']).buffer(.02)
    up = LineString(growth.smooth([(4, 262.5), (-14, 268), (-52, 264), (-104, 240), (-168, 246), (-250, 214), (-360, 222), (-600, 170)], 4.))
    taper = unary_union([Point(*up.interpolate(d).coords[0]).buffer(8.6-5*d/up.length, quad_segs=6) for d in np.arange(0, up.length, 2.)]).intersection(box(-700, -200, 2, 600))
    sheet.put('WATER', shift(tidy(unary_union([river.intersection(box(0, -9, SIZE+9, SIZE+9)), taper]).buffer(.2).buffer(-.2))))
    # Nobody drew a line where the town ends: the ground of the country comes in under its last streets.
    for d in (2.5, 6, 10, 14.5, 20):
        ring = frame.difference(box(d, d, SIZE+9, SIZE-d))
        sheet.put('RIM', shift(tidy(ring.intersection(c.land).difference(box(326, 0, SIZE, 60)).difference(box(420, 420, SIZE, SIZE)), .5)))
    sheet.put('PAVEMENT', shift(tidy(c.land.intersection(frame).difference(r.wild).buffer(.05))))
    sheet.put('SQUARE', shift(tidy(r.paved)))
    # Carriageways by rank. The greater road goes through where two meet.
    rank = {'dual': 'RED', 'avenue': 'MAJOR', 'road': 'MAJOR', 'quay': 'MAJOR', 'bridge': 'MAJOR', 'old': 'MINOR', 'estate': 'MINOR', 'mews': 'LANE', 'lane': 'LANE'}
    run = box(-9, -9, SIZE+9, SIZE+9)
    decks = {}
    for s in c.streets:
        k = rank[s.kind]
        if s.kind == 'road' and not s.name:
            k = 'MINOR'
        if s.deck:
            decks.setdefault(k, []).append(s.line.buffer(s.deck/2+.55, cap_style=2, join_style=1))
        else:
            decks.setdefault('LANE', []).append(s.line.buffer(max(.9, s.width/2-.35), cap_style=2))
    ringway = next(s.line for s in c.streets if s.kind == 'dual')
    for x, y, q in c.circuses:
        decks['RED' if ringway.distance(Point(x, y)) < 3 else 'MAJOR'].append(Point(x, y).buffer(q+.3, quad_segs=12))
    keep = unary_union([r.drive.buffer(.7), box(-9, -9, SIZE+9, SIZE+9).difference(frame), r.bridges, r.lanes.buffer(.4)])
    for k in ('RED', 'MAJOR', 'MINOR', 'LANE'):
        g = unary_union(decks.get(k, [])).buffer(1.5, quad_segs=3).buffer(-1.5, quad_segs=3).intersection(keep).intersection(run)
        sheet.put(k, shift(tidy(g, .6)))
    sheet.put('ISLAND', shift(tidy(r.islands)))
    # What stands there, from the city file.
    f = lotsof.File(trc) if hasattr(lotsof, 'File') else None
    raw = Path(trc).read_bytes()
    sec = {}
    for i in range(struct.unpack_from('<I', raw, 8)[0]):
        tag, stride, at, size = struct.unpack_from('<4sIQQ', raw, 32+24*i)
        sec[tag] = raw[at:at+size]
    del f
    ring = np.frombuffer(sec[b'RING'], '<f4').reshape(-1, 2)/S
    prism = np.frombuffer(sec[b'PRSM'], np.dtype([('first', '<u4'), ('count', '<u4'), ('low', '<f4'), ('high', '<f4')]))
    sites = [g for g, *_ in c.sites]
    tree = shapely.STRtree(sites)
    plain, sight = [], []
    for first, count, low, high in prism:
        g = Polygon(ring[first:first+count])
        if not g.is_valid:
            g = g.buffer(0)
        if g.is_empty or g.area < .55 or high-low < 500:
            continue
        own = any(sites[i].contains(g.representative_point()) and c.sites[i][2] != 'Arches' for i in tree.query(g))
        (sight if own else plain).append(g)
    houses = tidy(unary_union([g.buffer(.02) for g in plain]), .5, .04)
    sheet.put('HOUSE', shift(houses))
    big = unary_union([g.buffer(.05) for g in sight]+[landmarks_foot(c)])
    sheet.put('SIGHT', shift(tidy(big, .8, .05).difference(shapely.make_valid(houses).buffer(.01))))
    # Piers, jetties, the mole: whatever one walks on over the sea.
    flor = np.frombuffer(sec[b'FLOR'], np.dtype([('a', '<f4', 3), ('b', '<f4', 3), ('half', '<f4'), ('thick', '<f4'), ('surface', '<u4'), ('pad', '<u4', 3)]))
    deck = []
    for q in flor:
        a, b = q['a'][[0, 2]]/S, q['b'][[0, 2]]/S
        if min(q['a'][1], q['b'][1]) < -3000 or max(q['a'][1], q['b'][1]) > 2000 or math.dist(a, b) < .05:
            continue
        deck.append(LineString([a, b]).buffer(float(q['half'])/S, cap_style=2))
    deck = unary_union(deck).buffer(.08).buffer(-.08).intersection(unary_union([r.wet.difference(r.bridges), c.wet['sea']]))
    berth = box(ocean.BERTH[0], ocean.BERTH[1], ocean.BERTH[2], ocean.BERTH[3])
    sheet.put('DECK', shift(tidy(deck.difference(berth), 1.)))
    # Rails.
    trak = np.frombuffer(sec[b'TRAK'], np.dtype([('name', 'S16'), ('first', '<u4'), ('count', '<u4'), ('gauge', '<f4'), ('speed', '<f4'), ('way', '<i4'), ('pad', '<u4', 3)]))
    trkp = np.frombuffer(sec[b'TRKP'], '<f4').reshape(-1, 4)/S
    main = {}
    for q in trak:
        main[q['name'].decode()] = trkp[q['first']:q['first']+q['count']][:, [0, 2]]
    if 'up' in main and 'down' in main:                     # two rails of one line are drawn as one
        d = LineString(main.pop('down'))
        up = main.pop('up')
        mid = np.array([(np.add(p, d.interpolate(d.project(Point(p))).coords[0]))/2 for p in up])
        main['main'] = mid
    for q in main.values():
        sheet.put('RAIL', shift(LineString(q).simplify(.06)))
    return sec


def landmarks_foot(c):
    """The minster's cross and the castle's ring are models, not houses."""
    m = landmarks.Frame(*landmarks.MINSTER)
    foot = unary_union([m.shape(-36.6, -10.4, 38.2, 10.4), m.shape(8.7, -21.2, 20.3, 21.2), m.shape(-37.2, -13.8, -28.2, 13.8)])
    ring = Point(168., 317.).buffer(12.*landmarks.K).difference(Point(168., 317.).buffer(9.9*landmarks.K))
    hall = landmarks.Frame(275., 272., -12.)
    hall = landmarks.Frame(*hall.uv(0, -3.6), -12.)
    return unary_union([foot, ring, hall.shape(-29.6, -15.4, 29.6, 15.4)])


# ------------------------------------------------------------------------------------------------ the country
class Country:
    """The level's outdoor floors on one grid of blocks."""

    def __init__(self, folder):
        folder = Path(folder)
        self.raw = (folder/'GYM.PHD').read_bytes()
        level = trlev.read_level(folder/'GYM.PHD')
        srf = self.surfaces(folder/'GYM.SRF')
        near = [(i, r) for i, r in enumerate(level.rooms) if max(r.nx, r.nz) <= 256 and i in KEEP]
        x0, z0 = min(r.x for _, r in near)//1024, min(r.z for _, r in near)//1024
        x1, z1 = max(r.x//1024+r.nx for _, r in near), max(r.z//1024+r.nz for _, r in near)
        self.x0, self.z0 = x0, z0
        shape = x1-x0, z1-z0
        self.floor = np.full(shape, 127, int)               # the highest floor under the sky, clicks, down is more
        self.indoor = np.zeros(shape, bool)
        self.mat = np.full(shape, 255, 'u1')
        self.wall = np.zeros(shape, bool)                   # a wall amid the open: hedges, houses
        for i, r in near:
            a = np.array(r.sectors, int).reshape(r.nx, r.nz, 6)
            sky, wet = r.flags & 256, r.flags & 1
            for u in range(1, r.nx-1):
                for v in range(1, r.nz-1):
                    x, z = r.x//1024+u-x0, r.z//1024+v-z0
                    f = a[u, v, 3]
                    if f == -127:
                        self.wall[x, z] |= bool(sky)
                        continue
                    if a[u, v, 2] != 255 or wet:
                        continue
                    if not sky:
                        self.indoor[x, z] = True
                    elif f < self.floor[x, z]:
                        self.floor[x, z] = f
                        self.mat[x, z] = srf[i][u, v] if srf and i < len(srf) and srf[i].shape == (r.nx, r.nz) else 3
        self.open = self.floor != 127

    @staticmethod
    def surfaces(path):
        raw = path.read_bytes() if path.exists() else b''
        if raw[:4] != b'SRF1':
            return []
        out, pos = [], 8
        for _ in range(struct.unpack_from('<H', raw, 6)[0]):
            nx, nz = struct.unpack_from('<HH', raw, pos+8)
            out.append(np.frombuffer(raw, 'u1', nx*nz, pos+12).reshape(nx, nz))
            pos += 12+nx*nz
        return out

    def grid(self, mask):
        return cells(mask, self.x0, self.z0)

    def within(self, x0, x1, z0, z1):
        m = np.zeros(self.open.shape, bool)
        m[max(0, x0-self.x0):max(0, x1-self.x0), max(0, z0-self.z0):max(0, z1-self.z0)] = True
        return m


class Relief:
    """Heights and what lies there, `sub` samples a block: GYM.LND, or the plan the level will be built after."""
    KIND = dict(grass=0, asphalt=1, track=2, path=3, water=4, sand=5, rock=6, wood=7, hedge=8, plough=9, barley=10, hay=11, house=12, none=255)
    SEA = -2560
    OWN = -32768                                                # a house, a wall, a trunk: the block keeps its own floor

    def __init__(self, level, shire=None, relief=None):
        lnd = Path(level)/'GYM.LND'
        self.plan = None
        folder = Path(shire) if shire else HERE.parent/'shire'
        if (folder/'plan.py').exists():
            import importlib.util
            spec = importlib.util.spec_from_file_location('shire_plan', folder/'plan.py')
            self.plan = importlib.util.module_from_spec(spec)
            sys.modules['shire_plan'] = self.plan                # its dataclass asks for it
            spec.loader.exec_module(self.plan)
        self.built = lnd.exists()
        self.fields = self.written(folder/'dress.py', 'FIELDS') or {}
        self.gates = self.written(folder/'dress.py', 'GATES') or {}
        self.solid = np.zeros((1, 1), bool)
        if self.built:
            raw = lnd.read_bytes()
            _, self.x0, self.z0, nx, nz, self.sub, _ = struct.unpack_from('<4siiiiiI', raw)
            at = struct.calcsize('<4siiiiiI')+32
            self.h = np.frombuffer(raw, '<i2', nx*nz, at).reshape(nx, nz).astype(float)
            self.kind = np.frombuffer(raw, 'u1', nx*nz, at+2*nx*nz).reshape(nx, nz)
            self.kept = self.kind == 255
            own = self.h == self.OWN
            m = self.sub//2
            self.solid = own[m::self.sub, m::self.sub]
            near = ndimage.uniform_filter(np.where(own, 0, self.h), 3), ndimage.uniform_filter((~own).astype(float), 3)
            self.h = np.where(own, near[0]/np.maximum(near[1], .1), self.h)
            # Beside the old rooms its floor is the sea's bed, also under the mountain's far slopes: the solved field has them.
            f = np.load(relief)['h'] if relief else self.h
            if f.shape == self.h.shape:
                z = np.arange(self.h.shape[1])[None]/self.sub+self.z0
                slope = (self.kind == 4) & (self.h < self.SEA-1500) & (z < 128) & (f > self.SEA+460)
                self.h, self.kind = np.where(slope, f, self.h), np.where(slope, 0, self.kind)
        else:
            P = self.plan
            f = np.load(relief)
            self.x0, self.z0, self.sub, self.h, self.kept = P.X0, P.Z0, P.SUB, f['h'], f['kept']
            x, z = P.grid()
            self.kind = np.zeros(self.h.shape, 'u1')
            self.kind[f['wet'] < .1] = 4
        x = np.arange(self.h.shape[0])[:, None]/self.sub+self.x0
        z = np.arange(self.h.shape[1])[None]/self.sub+self.z0
        self.x, self.z = np.broadcast_to(x, self.h.shape), np.broadcast_to(z, self.h.shape)
        sea = self.h < self.SEA+460
        if self.plan is not None:
            sea |= (self.x > self.plan.coast_x(self.z)) & (self.z > 250)
        sea &= ~((self.kind == 4) & (self.x < 156))
        self.sea = sea

    @staticmethod
    def written(file, name):
        """A table of plain numbers and words out of a source file, which is not run for it."""
        if not file.exists():
            return None
        for q in ast.parse(file.read_text('utf8')).body:
            if isinstance(q, ast.Assign) and getattr(q.targets[0], 'id', '') == name:
                return ast.literal_eval(q.value)
        return None

    def stands(self, clear):
        """Houses and trees, from the blocks that keep their own floor. clear: roads and hedges, whose posts are no trees."""
        s = self.solid
        if not s.any():
            return [], []
        m = self.sub//2
        s = s & ~self.kept[m::self.sub, m::self.sub][:s.shape[0], :s.shape[1]]
        house = ndimage.binary_opening(s, np.ones((3, 3)))
        roofs = polygons(af.translate(cells(house, 0, 0), self.x0, self.z0), 6)
        many, n = ndimage.label(s & ~ndimage.binary_dilation(house, iterations=2), np.ones((3, 3)))
        size = np.bincount(many.ravel())
        trees = [Point(i+self.x0+.5, j+self.z0+.5) for i, j in zip(*np.nonzero((many > 0) & (size[many] < 4)))]
        return roofs, [p for p in trees if not clear.contains(p)]

    def cells(self, mask, step=1):
        """Samples as squares round them."""
        g = cells(mask[::step, ::step], 0, 0)
        k = step/self.sub
        return af.translate(af.scale(g, k, k, origin=(0, 0)), self.x0-k/2, self.z0-k/2)


def draw_country(sheet, k, relief, road, land):
    """Downs, coast, lanes and what stands there. k: the old rooms that stay."""
    R = relief
    dry = ~R.sea
    ground = land.buffer(-.3)
    inside = box(R.x0+2, R.z0+2, R.x0+(R.h.shape[0]-1)/R.sub-2, V0)
    # Hills: warmer the higher, a line every thousand and twenty-four units.
    lift = np.clip((R.x-R.x0-3)/40, 0, 1)                       # the survey ends in the west: its hills run out before
    low = ndimage.gaussian_filter(np.where(dry & ~R.kept, R.h, np.where(R.kept, np.minimum(R.h, 6000), 0))*lift*lift*(3-2*lift), 2.2)[::2, ::2]
    step = 2/R.sub
    x0, z0 = R.x0-.5*step, R.z0-.5*step
    for at in (3000, 5000, 7200, 9400):
        g = soft(af.translate(af.scale(cells(low > at, 0, 0), step, step, origin=(0, 0)), x0, z0), 3., .3)
        sheet.put('HILL', g.intersection(ground))
    manor = box(MANOR[0]+24, MANOR[2]-2, MANOR[1]+8, MANOR[3]+2)
    clear = ground.intersection(inside).difference(manor)
    for at in [*np.arange(1024, 9000, 1024), *np.arange(12288, low.max(), 4096)]:         # on the mountain they would run together
        for q in level_lines(low, at+1., 0, 0):
            q = af.translate(af.scale(q, step, step, origin=(0, 0)), x0, z0)
            pts = np.asarray(q.coords)
            if len(pts) < 14:
                continue
            ring = np.allclose(pts[0], pts[-1])
            few = pts[:-1:4] if ring else np.concatenate([pts[:-3:4], pts[-1:]])
            few = np.concatenate([few, few[:1]]) if ring else few
            sheet.put('CONTOUR', LineString(growth.smooth(few, 1.6)).simplify(.12).intersection(clear))
    for name, sort, r, least in (('wood', 'WOOD', 1.2, 6), ('plough', 'PLOUGH', .5, 20), ('barley', 'CORN', .5, 20), ('hay', 'CORN', .5, 20), ('rock', 'ROCK', .8, 3),
                                 ('sand', 'SAND', .8, 3)):
        m = R.kind == R.KIND[name]
        if m.any() and not (R.fields and sort in ('PLOUGH', 'CORN')):          # the fields' own outlines are finer than the grid
            sheet.put(sort, tidy(soft(R.cells(m & dry), r, .15).intersection(ground), least, .1))
    hedge = R.kind == R.KIND['hedge']
    if hedge.any() and not R.fields:
        sheet.put('HEDGE', tidy(R.cells(hedge).buffer(.1).buffer(-.25), .3, .05))
    house = R.kind == R.KIND['house']
    if house.any():
        sheet.put('HOUSE', tidy(R.cells(house).buffer(-.1, join_style=2), .8, .05))
    edges = []
    for name, (what, _, outline) in R.fields.items():
        ring = Polygon(growth.smooth(outline, 2., True))
        ring = ring if ring.is_valid else ring.buffer(0)
        if what != 'pasture':
            sheet.put('PLOUGH' if what == 'plough' else 'CORN', ring.intersection(ground))
        edge = ring.exterior.difference(unary_union([Point(p).buffer(1.6) for p in R.gates.get(name, [])]))
        edges.append(edge)
        for q in getattr(edge, 'geoms', [edge]):
            sheet.put('HEDGE', q.simplify(.08))
    lanes = [q.buffer(2.5) for _, _, q in road.lanes]+([road.main.buffer(6.)] if road.main is not None else [])
    roofs, trees = R.stands(unary_union([q.buffer(2.2) for q in edges]+lanes))
    old = k.grid(k.wall | k.open)                               # walls and cliffs of the rooms that stay are no houses
    for q in roofs:
        if q.intersection(old).area < .3*q.area:
            sheet.put('HOUSE', q)
    if trees and not (R.kind == R.KIND['wood']).any():
        tree = shapely.STRtree(trees)
        full = [p.buffer(4.6, quad_segs=5) for p in trees if len(tree.query(p.buffer(7.))) > 4]     # a few together are a wood
        wood = unary_union(full).buffer(2.).buffer(-3.4) if full else Polygon()
        sheet.put('WOOD', tidy(soft(wood.difference(unary_union(lanes)), .8, .2).intersection(ground), 60., .15))
    # What stays of the old level: the beach, the cliffs under the mountain, its snow, the gardens, the church's paths.
    flat = np.where(k.open, -k.floor*256., -1e9)
    stay = k.open & ~k.within(*MANOR)
    beach = R.kept & dry & (R.x > 162.5) & (R.z > 150) & (R.h < 700) | R.kept & dry & (R.h < -350) & (R.x > 140) & (R.z > 60)
    sheet.put('SAND', tidy(soft(R.cells(beach), 1., .12).intersection(ground), 4.))
    peak = soft(R.cells((R.h > 7600) & R.kept & (R.x > 128) & (R.z < 75)), 1.2, .12)
    sheet.put('ROCK', peak.intersection(ground))
    sheet.put('SNOW', soft(R.cells((R.h > 13000) & R.kept & (R.x > 128) & (R.z < 75)), 1.2, .12).intersection(ground))
    sheet.put('GARDEN', soft(k.grid(k.within(*MANOR) & k.within(26, 71, 22, 68)), .1))
    gravel = stay & (k.mat == 2)
    sheet.put('LANE', tidy(soft(k.grid(gravel), .8, .2), 5.))
    roof = soft(k.grid(ndimage.binary_closing(np.pad(k.indoor, 3), iterations=2)[3:-3, 3:-3]), .4, .05)
    for q in polygons(roof, 3.):                                # the tunnel and what lies behind it are no buildings
        sheet.put('SIGHT' if q.centroid.x < 140 else 'ROCK', q)
    # Roads and lanes; the brook under them.
    P = R.plan
    if P is not None:
        far = LineString(growth.smooth([(-112, 176), (-150, 186), (-206, 178), (-280, 204), (-400, 196)], 4.))
        sheet.put('WATER', tidy(unary_union([brook(P), far.buffer(.8)]).buffer(.15).buffer(-.1), 1., .06).intersection(box(-900, -900, 148, 900)))
        sheet.put('POOL', brook(P).intersection(box(147.4, 0, 148.6, 300)).buffer(-.12))           # no line where it comes into the sea
        if not R.built:                                         # until the level is there its yards are what the plan says
            for g, _ in P.PADS.values():
                sheet.put('YARD', g)
            for g in (box(-27, 153, -20.6, 157.4), box(-7, 314, -4, 320.4), box(5, 186, 11, 190), box(13, 194, 20, 198), box(6, 197, 9, 202), box(95, 160, 98, 163), box(101, 161, 104, 164),
                      box(111, 474, 121, 480)):
                sheet.put('HOUSE', g)
            sheet.put('SIGHT', Point(150.5, 322.6).buffer(1.6, quad_segs=8))
    for kind, half, q in road.lanes:
        if kind == 'path':
            sheet.put('PATH', q.intersection(ground.buffer(1.)))
        else:
            sheet.put('LANE', q.buffer(half+.25, cap_style=1))
    if road.main is not None:
        a, b = road.main.coords[-1], (road.main.coords[-1][0], V0+1.)       # the last stretch, which the city paves (surface.py, approach)
        sheet.put('MAJOR', tidy(unary_union([road.main.buffer(road.width/2+.35, cap_style=2), LineString([a, b]).buffer(4.5, cap_style=2), taper(road.main, road.width/2+.35)]).buffer(1.2).buffer(-1.2)))


def taper(line, half, length=7., end=1.35):
    """The road runs out into the manor's lane: narrower and narrower beyond its first point."""
    p, q = np.array(line.coords[0]), np.array(line.interpolate(1.5).coords[0])
    d = (p-q)/np.linalg.norm(p-q)
    n = np.array((-d[1], d[0]))
    return Polygon([p-d*.5+n*half, p+d*length+n*end, p+d*length-n*end, p-d*.5-n*half])


def brook(P):
    b = LineString(P.curve('brook'))
    return unary_union([Point(*b.interpolate(d).coords[0]).buffer(.9+1.7*min(1, d/250), quad_segs=4) for d in np.arange(0, b.length, .7)])


def around(sheet, c, land, known):
    """The country nobody can go to, as far as the print reaches: fields, copses, lanes that lead away from the town."""
    r = np.random.default_rng(1997)
    area = box(-520, -260, 420, 1250).intersection(land)
    pts = []
    for i, x in enumerate(np.arange(-540, 440, 37.)):
        for z in np.arange(-280, 1270, 33.):
            pts.append((x+r.uniform(-14, 14), z+(i % 2)*16+r.uniform(-13, 13)))
    fields = shapely.voronoi_polygons(shapely.MultiPoint(pts))
    lines = []
    for g in fields.geoms:
        if g.intersects(known.buffer(-1.)):                      # only whole fields: none is cut by the edge of what is known
            continue
        g = g.intersection(area)
        if g.is_empty or g.area < 90:
            continue
        t = r.random()
        for q in polygons(g.buffer(-.7), 60):
            if t < .16:
                sheet.put('PLOUGH', q)
            elif t < .38:
                sheet.put('CORN', q)
            elif t < .47:
                sheet.put('WOOD', soft(q.buffer(-3), 3., .3))
            if r.random() < .8:
                lines.append(q.exterior.simplify(.3))
    for q in lines:                                             # gates and gaps
        a, n = r.uniform(0, q.length), r.uniform(.55, .95)
        ring = LineString(list(q.coords)+list(q.coords)[1:])
        sheet.put('HEDGE', shapely.ops.substring(ring, a, a+q.length*n))
    # Streets that leave the town go on as lanes, the great ones as roads.
    frame = box(1, 1, SIZE-1, SIZE-1)
    gone = []
    for s in c.streets:
        ends = np.asarray(s.line.coords)
        for a, b in ((ends[0], ends[min(3, len(ends)-1)]), (ends[-1], ends[max(-4, -len(ends))])):
            if frame.contains(Point(a)) or a[0] > 490 or (a[1] < 5 and a[0] > 66):
                continue
            d = (a-b)/max(1e-6, np.hypot(*(a-b)))
            out = np.array([-1., 0]) if a[0] < 2 else np.array([0, 1.]) if a[1] > SIZE-2 else np.array([0, -1.])
            great = s.kind == 'road' and s.name
            q, way = [a-d*4], a
            for i in range(9 if great else int(r.integers(3, 6))):
                q.append(way)
                d = d*.55+out*.45+np.array([out[1], out[0]])*r.uniform(-.55, .55)
                d /= np.hypot(*d)
                way = way+d*r.uniform(28, 44)
            line = shift(LineString(growth.smooth(q, 3.)))
            wet = [line.project(Point(p)) for w in sheet.wet for p in shapely.get_coordinates(line.intersection(w))]
            if wet and min(wet) > 12:                            # no bridge is built for a lane that ends in the paper
                line = shapely.ops.substring(line, 0, min(wet)-9)
            if any(line.crosses(o) for o in gone):
                line = shapely.ops.substring(line, 0, 24)
            gone.append(line)
            sheet.put('MAJOR' if great else 'LANE', line.buffer((s.deck/2+.55) if great else 1.7, cap_style=2).intersection(land))


# ------------------------------------------------------------------------------------------------ the road between
class Road:
    """road.txt: the country road's centre line ([line]: s x z ...), its lanes ([lanes]: name, half width, surface, points)."""

    def __init__(self, path=None):
        self.main, self.lanes, self.width = None, [], 4.1
        now, line = '', []
        for raw in Path(path).read_text('utf8').splitlines() if path else ():
            m = re.search(r'carriageway ([\d.]+) blocks', raw)
            if m:
                self.width = float(m.group(1))
            m = re.match(r'\[(\w+)\]', raw)
            if m:
                now = m.group(1)
                continue
            if raw.startswith('#') or not raw.strip():
                continue
            p = raw.split()
            if now == 'line':
                line.append((float(p[1]), float(p[2])))
            elif now == 'lanes':
                q = [float(v) for v in p[3:]]
                self.lanes.append((p[2], float(p[1]), LineString(growth.smooth(list(zip(q[::2], q[1::2])), 2.))))
        if line:
            self.main = LineString(growth.smooth(line, 2.))


# ------------------------------------------------------------------------------------------------ the net
def net(sheet, c, titles, index, road):
    """Streets cut where they meet. A roundabout is a ring that one goes round clockwise."""
    RIM = 6.4
    lines = []
    for i, s in enumerate(c.streets):
        g = s.line
        for x, y, q in c.circuses:
            if g.distance(Point(x, y)) < 1.5 and s.deck:
                g = g.difference(Point(x, y).buffer(RIM, quad_segs=24))
        for p in (g.geoms if hasattr(g, 'geoms') else [g]):
            if p.length > .3:
                lines.append((shift(p), i, 0 if s.deck else 1, s.width))
    if road.main is not None:                               # it ends on Kingsway's own line
        lines.append((road.main, -1, 0, road.width))
        way = road.main.coords[-1]
        start = min((shift(s.line).coords[k] for s in c.streets if s.name == 'Kingsway' for k in (0, -1)), key=lambda q: math.dist(q, way))
        lines.append((LineString([way, start]), -1, 0, road.width))
        lines += [(q, -2, 1 if kind == 'path' else 0, 2*half) for kind, half, q in road.lanes]
    # A street that growth.py cut off at the houses' line goes on to the middle of the one it meets.
    tree = shapely.STRtree([q[0] for q in lines])
    grown = []
    for a, (g, i, foot, w) in enumerate(lines):
        pts = list(g.coords)
        for end in (0, -1):
            e = Point(pts[end])
            if any(abs(e.distance(Point(x+U0, y+V0))-RIM) < .2 for x, y, _ in c.circuses):
                continue
            near = [(lines[b][0].distance(e), b) for b in tree.query(e.buffer(16.)) if b != a]
            far, b = min(near, default=(99., -1))
            if .3 < far < w/2+lines[b][3]/2+(7. if i >= 0 else 2.):
                q = lines[b][0].interpolate(lines[b][0].project(e)).coords[0]
                pts = [q]+pts if end == 0 else pts+[q]
        grown.append((LineString(pts), i, foot, w))
    lines = grown
    # Every line is cut at the ends of the others and where it crosses them.
    tree = shapely.STRtree([q[0] for q in lines])
    cut = []
    for a, (g, i, foot, w) in enumerate(lines):
        at = {0., g.length}
        for b in tree.query(g.buffer(1.6)):
            if b == a:
                continue
            o = lines[b][0]
            x = g.intersection(o)
            for p in (x.geoms if hasattr(x, 'geoms') else [x]):
                if not p.is_empty and p.geom_type == 'Point':
                    at.add(g.project(p))
            for e in (o.coords[0], o.coords[-1]):
                if g.distance(Point(e)) < 1.6:
                    at.add(g.project(Point(e)))
        at = sorted(at)
        keep = [at[0]]
        for t in at[1:]:
            if t-keep[-1] > .8:
                keep.append(t)
        keep[-1] = g.length
        for s, e in zip(keep, keep[1:]):
            q = shapely.ops.substring(g, s, e)
            if q.length > .2:
                cut.append((q, i, foot, w))
    nodes = []

    def node(p, reach=1.7):
        for k, q in enumerate(nodes):
            if math.dist(p, q) < reach:
                return k
        nodes.append(tuple(p))
        return len(nodes)-1

    def edge(a, b, q, flags, title, w):
        pts = [tuple(p) for p in np.asarray(q.simplify(.02 if flags & 2 else .08).coords)]
        pts[0], pts[-1] = nodes[a], nodes[b]
        sheet.edges.append((a, b, len(sheet.lines), len(pts), flags, title, LineString(pts).length if len(pts) > 1 else 0., w))
        sheet.lines += pts
    rim = {}
    for q, i, foot, w in cut:
        ends = []
        for p in (q.coords[0], q.coords[-1]):
            ring = next((k for k, (x, y, _) in enumerate(c.circuses) if abs(math.dist(p, (x+U0, y+V0))-RIM) < .5), None)
            n = node(p, 1.7 if ring is None else .6)
            if ring is not None:
                rim.setdefault(ring, set()).add(n)
            ends.append(n)
        if ends[0] != ends[1]:
            edge(*ends, q, foot, index[i] if i >= 0 else index['a37'] if i == -1 else -1, w)
    for k, ns in rim.items():
        x, y = c.circuses[k][0]+U0, c.circuses[k][1]+V0
        ns = sorted(ns, key=lambda n: -math.atan2(nodes[n][1]-y, nodes[n][0]-x))      # clockwise
        for a, b in zip(ns, ns[1:]+ns[:1]):
            p, q = (math.atan2(nodes[n][1]-y, nodes[n][0]-x) for n in (a, b))
            while q >= p-1e-6:
                q -= math.tau
            arc = [(x+RIM*math.cos(t), y+RIM*math.sin(t)) for t in np.linspace(p, q, max(3, int((p-q)/.2)+1))]
            edge(a, b, LineString(arc), 2, -1, 8.)
    sheet.nodes = nodes
    # Is it in one piece?
    group = list(range(len(nodes)))

    def root(a):
        while group[a] != a:
            a = group[a]
        return a
    for e in sheet.edges:
        group[root(e[0])] = root(e[1])
    sizes = np.bincount([root(a) for a in range(len(nodes))])
    for r in np.flatnonzero((sizes > 0) & (sizes < sizes.max())):
        e = [q for q in sheet.edges if root(q[0]) == r]
        print('   apart:', sorted({sheet.text[sheet.names[q[5]][10]:].split(b'\0')[0].decode() for q in e if q[5] >= 0}), [tuple(round(v) for v in nodes[q[0]]) for q in e][:3])
    print(len(nodes), 'junctions', len(sheet.edges), 'stretches,', int((sizes > 0).sum()), 'pieces, the largest', int(sizes.max()))
    return nodes


# ------------------------------------------------------------------------------------------------ everything together
def label(sheet, t, sec, road, cafe, country):
    c = t.c
    ko = korean()
    titles = street_names(c)
    index = {}
    for i, (s, n) in enumerate(zip(c.streets, titles)):
        line = shift(s.line.intersection(box(-4, -4, SIZE+4, SIZE+4)))
        if line.geom_type != 'LineString':
            line = max(line.geoms, key=lambda g: g.length)
        major = s.kind in ('dual', 'avenue', 'quay', 'old', 'bridge') or (s.kind == 'road' and s.name)
        if s.kind == 'dual' or n in ('Kingsway', 'Embankment'):
            major = True
        scale = 2.6 if s.kind in ('dual', 'avenue') or n in ('High Street', 'Dock Road', 'Mercer Road', 'North Road', 'Alder Road') else 3.6 if major and s.kind != 'bridge' else 5. if s.width > 6 else 7.5
        rank = 30 if s.kind in ('dual', 'avenue') else 32 if major else 60 if s.deck else 66
        m = line.interpolate(.5, normalized=True)
        index[i] = sheet.name(STREET, rank, n, ko.get(n, n), m.x, m.y, scale, line, s.width, flags=WHOLE)
        # Written between the squares and the great crossings only.
        shut = [shift(g).buffer(.8) for g, k, _ in c.places if k in ('market', 'square', 'close')]
        shut += [Point(x+U0, y+V0).buffer(q+1.5) for x, y, q in c.circuses]
        for j, o in enumerate(c.streets):
            if j == i or not (o.kind in ('dual', 'avenue', 'quay', 'old') or o.kind == 'road' and o.name):
                continue
            x = s.line.intersection(o.line)
            for p in (x.geoms if hasattr(x, 'geoms') else [x]):
                if not p.is_empty and p.geom_type == 'Point':
                    shut.append(shift(p).buffer(o.width/2+.6))
        left = line.difference(unary_union(shut))
        for p in (left.geoms if hasattr(left, 'geoms') else [left]):
            if p.geom_type == 'LineString' and p.length > 5:
                q = p.interpolate(.5, normalized=True)
                sheet.name(STREET, rank, n, ko.get(n, n), q.x, q.y, scale, p, p.length, flags=PART)
        if n not in ko:
            print('no Korean for', n)
    if road.main is not None:
        m = road.main.interpolate(.5, normalized=True)
        index['a37'] = sheet.name(ROADNO, 12, 'A37', 'A37', m.x, m.y, .8, road.main, road.width)
        print('A37', round(road.main.length), 'blocks')
    else:
        index['a37'] = -1
    for en, k, u, v, _ in QUARTERS:
        i = sheet.name(QUARTER, 20, en, k, u+U0, v+V0, 1.6)
        index['q', en] = i
    sheet.name(QUARTER, 2, 'Kingsmere', '킹스미어', 250+U0, 330+V0, .0)
    sheet.name(MANSION, 3, *MANOR_NAME, 48, 42, .0, sign='home')
    for g, kind, name in c.greens+c.places+[q for q in c.sites if q[2] in GREENS]:
        if name not in GREENS or (name == "Queen's Park" and g.area < 1500):
            continue
        p = g.representative_point()
        q = g.centroid if g.contains(g.centroid) else p
        if name in ('Ocean Quay', 'Minster Close') and g.area > 0:
            q = Point(*{'Ocean Quay': (472, 268), 'Minster Close': (176, 264)}[name])
        wide = math.sqrt(g.area)
        index['p', name] = sheet.name(PARK if kind in ('park', 'green', 'castle', 'garden') else SQUARE, 31 if name == 'Market Place' else 40, name, GREENS[name], q.x+U0, q.y+V0,
                                          9. if name == 'Minster Close' else max(2., min(6., 70/wide)), width=wide)
    for en, k, u, v, scale in SIGHTS:
        sheet.name(SIGHT, 26 if scale < 2.5 else 42 if scale < 3.5 else 50, en, k, u+U0, v+V0, scale, sign='light' if en == 'Lighthouse' else 'port' if en in ('Ferry Terminal', 'Ocean Terminal') else 'church' if en == 'The Minster' else '')
    sheet.name(STATION, 25, 'Kingsmere Central', '킹스미어 중앙역', 260+U0, 410+V0, 1.8, sign='station')
    mid = growth.smooth(growth.RIVER, 3.)
    for a, b in ((4, 66), (258, 344)):
        q = [(x+U0, y+V0) for x, y in mid if a < x < b]
        sheet.name(WATER, 28, *RIVER_NAME, *q[len(q)//2], 2.2, LineString(q), LineString(q).length, flags=PART)
    sheet.name(WATER, 10, *SEA_NAME, 288, 330, .0)
    # Rooms one can enter: a sign, and the name once she has been there.
    H = np.dtype([('name', 'S16'), ('o', '<f4', 3), ('along', '<f4', 2), ('w', '<f4'), ('d', '<f4'), ('h', '<f4'), ('front', '<u4'), ('cell', '<u4'), ('cells', '<u4'), ('place', '<i4'),
                  ('door', '<f4'), ('kind', '<u4'), ('cell2', '<u4'), ('cells2', '<u4'), ('thing', '<i4')])
    got = set()
    for r in np.frombuffer(sec.get(b'ROOM', b''), H):
        key = r['name'].decode()
        if key not in ROOMS:
            print('a room without a name on the map:', key)
            continue
        if ROOMS[key] is None:
            continue
        en, k, sign = ROOMS[key]
        a, w, d = r['along'].astype(float), float(r['w'])*434/S, float(r['d'])*434/S
        o = r['o'][[0, 2]].astype(float)/S                  # the middle of its front; its x runs along it, the room lies behind
        ring = [o+a*x+np.array([a[1], -a[0]])*0+np.array([-a[1], a[0]])*z*side for side in (1,) for x, z in ((-w/2, 0), (w/2, 0), (w/2, d), (-w/2, d))]
        sheet.put('OPEN', shift(Polygon(ring)))
        sheet.name(SHOP, 55, en, k, o[0]+U0, o[1]+V0, 4.2, sign=sign, flags=EYES, key=key)
        got.add(en)
    if cafe and 'The Copper Kettle' not in got:
        marks = {}
        walls = None
        for row in Path(cafe).read_text('utf8').splitlines():
            p = row.split()
            if len(p) >= 5 and re.fullmatch(r'-?\d+', p[1]):
                marks[p[0]] = [int(q) for q in p[1:4]]
            if p[:1] == ['walls']:
                q = re.findall(r'-?\d+', row)
                walls = [(int(a)/S, int(b)/S) for a, b in zip(q[::2], q[1::2])]
        if 'door' in marks:
            x, _, z = marks['door']
            sheet.put('OPEN', Polygon(walls).buffer(.25, join_style=2) if walls else Point(x/S, z/S).buffer(1.5))
            sheet.name(SHOP, 54, 'The Copper Kettle', '코퍼 케틀', x/S, z/S, 3.6, sign='cafe', flags=EYES, key='copper_kettle')
    for en, k, x, z, sign, scale in COUNTRY_NAMES:
        if sign == 'brook':
            q = LineString(growth.smooth([(-40, 150), (-22, 148.8), (-8, 152), (8, 157), (26, 156), (42, 150.6), (58, 148), (72, 151)], 3.))
            sheet.name(WATER, 29, en, k, x, z, scale, q, q.length, flags=PART)
            continue
        sheet.name(COUNTRY, 24 if sign else 27, en, k, x, z, scale, sign=sign)
    return titles, index


def quarters(sheet, c, index):
    """Which quarter a street corner belongs to: the zones the town grew in, gathered under the names people use."""
    names_ = {'old': 'Old Town', 'docklands': 'Docklands', 'port': 'The Port', 'wharf': 'Shipley Wharf'}
    where = {q[0]: Point(q[2], q[3]) for q in QUARTERS}
    villages = {'St Agnes': Point(96, 170).buffer(42), 'Alder End': Point(88, 394).buffer(40), 'Northfield': Point(201, 418).buffer(44)}
    land = c.land.intersection(box(0, 0, SIZE, SIZE))
    left = land
    by = {}

    def give(name, g):
        nonlocal left
        g = g.intersection(left)
        by[name] = unary_union([by.get(name, Polygon()), g])
        left = left.difference(g)
    give('Old Town', unary_union([b.shape.buffer(4) for b in c.blocks if b.zone == 'old']+[g for g, k, n in c.places if n in ('Market Place', 'Minster Close')]).buffer(4).buffer(-3))
    give('Seafront', box(300, 56, 352, 128))
    for zone, name in names_.items():
        if zone != 'old':
            give(name, unary_union([b.shape.buffer(6) for b in c.blocks if b.zone == zone]).buffer(5).buffer(-4))
    give('The Port', box(452, 160, 512, 430).union(box(380, 334, 512, 364)))
    for name, g in villages.items():
        give(name, g)
    for name, g in (('Alder Road', box(0, 380, 160, 512)), ('West Side', box(0, 0, 70, 250)), ('North Works', box(228, 452, 460, 512)), ('Northfield', box(150, 452, 230, 512)), ('South Side', box(70, 0, 300, 150))):
        give(name, g)
    del where
    for name, g in by.items():
        sheet.area(shift(g), index['q', name], 2)


def main(trc, level, out, *more):
    opt = dict(m.split('=', 1) for m in more)
    t0 = time.time()
    t = Town()
    c = t.c
    road = Road(opt.get('road'))
    k = Country(level)
    R = Relief(level, opt.get('shire'), opt.get('relief'))
    if not R.kept.any():                                        # a GYM.LND that does not say what is the old level's: its rooms do
        u, v = np.floor(R.x).astype(int)-k.x0, np.floor(R.z).astype(int)-k.z0
        inside = (u >= 0) & (v >= 0) & (u < k.open.shape[0]) & (v < k.open.shape[1])
        R.kept = inside & k.open[np.clip(u, 0, k.open.shape[0]-1), np.clip(v, 0, k.open.shape[1]-1)]
    sheet = Sheet()
    # The sea: beyond the coast the city has, and the one the country has.
    west, south, far, north = SHEET.bounds
    city_sea = shift(c.wet['sea'])
    top = [p for p in city_sea.exterior.coords if p[1] > V0+SIZE]
    tx, tz = min(p[0] for p in top), max(p[1] for p in top)
    beyond = Polygon([(tx, tz-1), (tx+10, tz+30), (tx+34, tz+110), (tx+30, north), (far, north), (far, V0-1), (500, V0-1), (500, tz-1)])
    m = R.sea & (R.z < V0+.1)
    shore = soft(R.cells(m), .7, .08)
    rx = R.x0+(R.h.shape[0]-1)/R.sub
    lowest = min((q for g in polygons(shore, 200) for q in g.exterior.coords if q[0] > rx-1), key=lambda q: q[1])[1]
    south_sea = Polygon([(rx-1.5, V0+.5), (far, V0+.5), (far, -190), (520, -120), (400, -46), (310, -22), (262, lowest-8), (rx-1.5, lowest)])
    mouth = brook(R.plan).intersection(box(146.5, 0, 200, 300)) if R.plan is not None else Polygon()
    sea = unary_union([shore, mouth, south_sea, city_sea.intersection(box(-400, V0-.5, far, tz)), beyond]).buffer(.5).buffer(-.5)
    sea = tidy(MultiPolygon([Polygon(g.exterior, [i for i in g.interiors if Polygon(i).area > 3]) for g in polygons(sea, 60)]), 60., .06)
    land = tidy(SHEET.difference(sea), 3., 0)
    sheet.put('LAND', land)
    known = unary_union([box(LAND_X[0]-2, -24, 260, V0), box(U0, V0, U0+SIZE, V0+SIZE)])
    solid = unary_union([box(R.x0+26, R.z0+14, 260, V0), box(U0, V0, U0+SIZE, V0+SIZE)])
    sheet.wet = [shift(af.translate(LineString([(-14, 268), (-52, 264), (-104, 240), (-168, 246), (-250, 214)]).buffer(9.), 0, 0))]
    draw_country(sheet, k, R, road, land)
    around(sheet, c, land, solid)
    for i in range(7):                                          # beyond what one can reach the print runs out
        sheet.put('FADE', tidy(SHEET.difference(known.buffer(34+26*i, quad_segs=8)).difference(sea.buffer(.3)), 50., .5))
    sec = draw_city(sheet, t, trc)
    titles, index = label(sheet, t, sec, road, opt.get('cafe'), k)
    quarters(sheet, c, index)
    for g, kind, name in c.greens+c.places+[q for q in c.sites if q[2] in GREENS]:
        if ('p', name) in index and name not in ('The quays',):
            sheet.area(shift(g.buffer(1.)), index['p', name], 1)
    nodes = net(sheet, c, titles, index, road)
    del nodes
    stamp = zlib.crc32(k.raw[:4096]+struct.pack('<I', len(k.raw))) & 0xFFFFFFFF
    size = sheet.write(out, stamp)
    print({n: tuple(v) for n, v in sheet.count.items()})
    print(f'{size/1024:.0f} KB, {len(sheet.shapes)} shapes, {sheet.total} points, {len(sheet.names)} names, {len(sheet.areas)} areas, {time.time()-t0:.1f} s')
    if 'picture' in opt:
        picture(sheet, opt['picture'])


def picture(sheet, path, k=2.):
    """Only to look at while this file is being written; the game's own drawing is src/map_plan.cpp."""
    from PIL import Image, ImageDraw
    col = {'LAND': (236, 232, 218), 'SEA': (190, 212, 220), 'SHOAL': (204, 222, 226), 'DOWN': (222, 226, 200), 'SAND': (240, 230, 196), 'ROCK': (206, 200, 186), 'SNOW': (248, 248, 250),
           'WOOD': (196, 212, 176), 'GARDEN': (206, 222, 184), 'OLD': (228, 212, 196), 'HOMES': (232, 222, 206), 'TRADE': (222, 216, 212), 'ESTATE': (226, 226, 204), 'PARK': (204, 222, 180),
           'WATER': (190, 212, 220), 'SQUARE': (244, 236, 220), 'YARD': (226, 218, 204), 'PAVEMENT': (246, 243, 234), 'LANE': (255, 255, 255), 'MINOR': (255, 255, 255), 'MAJOR': (252, 232, 170),
           'RED': (240, 180, 110), 'ISLAND': (204, 222, 180), 'HOUSE': (206, 184, 166), 'SIGHT': (160, 104, 90), 'OPEN': (176, 70, 60), 'DECK': (214, 200, 180)}
    w, h = int(960*k), int(1120*k)
    im = Image.new('RGB', (w, h), (255, 255, 255))
    d = ImageDraw.Draw(im)
    pts = np.concatenate(sheet.points)/FINE+np.array(ORIGIN)
    for sort, open_, n, first, *_ in sorted(sheet.shapes, key=lambda q: q[0]):
        name = SORTS[sort]
        for i in range(n):
            a, m = sheet.rings[first+i]
            xy = [((x+400)*k, h-(z+60)*k) for x, z in pts[a:a+m]]
            if open_:
                d.line(xy, fill={'CONTOUR': (206, 190, 160), 'RAIL': (90, 90, 90)}.get(name, (150, 140, 120)), width=1)
            else:
                d.polygon(xy, fill=col.get(name, (255, 0, 255)) if i == 0 else col['PAVEMENT'])
    for e in sheet.edges:
        d.line([((x+400)*k, h-(z+60)*k) for x, z in sheet.lines[e[2]:e[2]+e[3]]], fill=(200, 60, 200), width=1)
    im.save(path)


if __name__ == '__main__':
    main(*sys.argv[1:])
