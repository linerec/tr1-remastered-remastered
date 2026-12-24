"""The houses one can walk into (../rooms.py), as places of work and of living: the door of each is ROOM.place of the city file.

Their keepers are written by hand (written/80_rooms.txt) and stand behind the counter in the opening hours of the room; from
Sunday, as the rooms count them. A city file without rooms has the nearest door of the kind instead.
"""
import numpy as np

ROW = np.dtype([('name', 'S16'), ('o', '<f4', 3), ('along', '<f4', 2), ('w', '<f4'), ('d', '<f4'), ('h', '<f4'), ('front', '<u4'), ('cell', '<u4'), ('cells', '<u4'),
                ('place', '<i4'), ('door', '<f4'), ('kind', '<u4'), ('cell2', '<u4'), ('cells2', '<u4'), ('thing', '<i4')])
WEEK = [()]+[(8, 18.5)]*5+[(9, 13)]
# name: what it is called, trade (works.py TRADES) or '', where (blocks), kinds of door that would do, opening hours from Sunday
ROOMS = {
    'old_dock': ('The Old Dock', '올드 독', 'pub', (193.5, 327.2), ('pub',), [(12, 22.5)]+[(11, 15, 17.5, 23)]*4+[(11, 23)]*2),
    'crossed_keys': ('The Crossed Keys', '크로스드 키스', 'pub', (322.2, 174.2), ('pub',), [(12, 22.5)]+[(11, 23)]*6),
    'nells': ("Nell's Cafe", '넬스 카페', 'cafe', (198.5, 85.2), ('cafe', 'shop'), [()]+[(6.5, 15.5)]*5+[(6.5, 14)]),
    'golden_fry': ('Golden Fry', '골든 프라이', 'chippy', (112.8, 352.5), ('shop',), [()]+[(11.5, 14, 16.5, 23)]*6),
    'mere_records': ('Mere Records', '미어 레코드', 'records', (194.6, 429.1), ('shop',), [(11, 16)]+[(10, 18)]*3+[(10, 20)]+[(10, 18)]*2),
    'marlowe': ('Marlowe Books', '말로 서점', 'books', (194.9, 423.2), ('shop',), [()]+[(10, 17.5)]*6),
    'oxley': ('Oxley Tobacconist', '옥슬리 담배 가게', 'newsagent', (193.1, 324.9), ('shop',), [(6, 13)]+[(5.5, 18)]*5+[(6, 17)]),
    'lucky_tide': ('Lucky Tide', '럭키 타이드', '', (331.5, 93.4), ('cafe', 'shop', 'quay'), [(10, 22)]*7),
    'ballantyne': ('Ballantyne', '밸런타인 이발소', 'hair', (96.6, 376.8), ('shop',), [(), ()]+[(9, 17.5)]*5),
    'amber': ('Amber Dry Cleaners', '앰버 세탁소', 'cleaner', (204.7, 440.3), ('shop',), [(7, 21)]*7),
    'library': ('the City Library', '시립 도서관', '', (276.6, 311.9), ('hall', 'office', 'shop'), [()]+[(9.5, 19)]*5+[(9.5, 17)]),
    'sjomannskirke': ("the Nordic Seamen's Church", '북유럽 선원 교회', '', (336.9, 181.6), ('church', 'office', 'works'), [(10, 21)]*7),
    'arch_pianos': ('Eastwick, Pianos', '이스트윅 피아노', 'pianos', (315.9, 273.4), ('shop', 'works'), WEEK),
    'toll_house': ('the Toll House Museum', '톨하우스 박물관', '', (195.6, 262.6), ('hall', 'office', 'shop'), [(10, 16), (), (), (), (10, 16), (10, 16), (10, 16)]),
    'kitchen': ('27 Depot Road', '디포 로드 27번지', '', (131.8, 438.3), ('home',), []),
    'slab_flat': ('83 Kestrel House', '케스트럴 하우스 83호', '', (32.9, 19.8), ('home',), []),
    'copper_kettle': ('The Copper Kettle', '코퍼 케틀', 'cafe', (197.2, 72.0), ('cafe', 'shop'), [(9, 18)]+[(7, 20)]*5+[(8, 20)]),
}
GONE = {'copper_kettle': "Tolliver's Toys"}     # what the plan has in its house: moved out when the lives begin to be told
KEY = {'toll': 'toll_house'}                    # firms that were there before the room was

# The houses whose name was over other shops as well: what those are called where the city file has given them other boards, and their trade then.
OTHERS = {'Pennington Bakers': ('Le Petit Four', 'cakes', (194.8, 436.3)), "Tolliver's Toys": ('Lost Property', 'second_hand', (200.6, 319.2)), 'Victory Video': ('Portside Radio', 'electrical', (190.5, 203.1)),
          'Sovereign Cinema': ('Linden Studio', 'photo', (0, 0))}


def has_room(name, u, v):
    return name in OTHERS and abs(OTHERS[name][2][0]-u)+abs(OTHERS[name][2][1]-v) < 4


def rename(T):
    """After the lives: whoever is in one of the others has been there all the time, under the name that is over it now."""
    for q in T.plan['premises']:
        if q[6] in OTHERS and not has_room(q[6], q[2], q[3]):
            q[6], q[7] = OTHERS[q[6]][:2]
    for e in T.E.values():
        if e.kind == 'shop' and e.en in OTHERS and not has_room(e.en, e.x, e.z):
            e.en, e.trade = OTHERS[e.en][:2]
            e.ko = e.en


def follow(T, bound, over):
    """And whoever goes in by a door with another board over it, because there was none of his in the street: his shop is that one, if both are such
    that anybody can stand behind the counter. How many."""
    from .atlas import SIGNS
    from .works import TRADES
    trade = dict(SIGNS)
    plain = lambda t: t in TRADES and all(title in ('shopkeeper', 'assistant') for title, _ in TRADES[t]['staff'])
    n = 0
    for e in T.E.values():
        name = over.get(bound.get(('p', e.prem))) if e.kind == 'shop' and e.prem >= 0 else None
        if not name or name == e.en or name in OTHERS or e.en in OTHERS and has_room(e.en, e.x, e.z) or not plain(e.trade) or not plain(trade[name]) or any(T.P[k].key for k in e.staff):
            continue
        e.en, e.ko, e.trade = name, name, trade[name]
        T.plan['premises'][e.prem][6:8] = [name, trade[name]]
        n += 1
    return n


def boards(plan):
    """What the rooms changed about the boards of the houses since the plan was drawn up (places_cafe.py): one Copper Kettle is
    enough, the others are tea rooms."""
    for q in plan['premises']:
        if q[6] == 'The Copper Kettle':
            q[6] = 'Minster Tea Rooms'
    return plan


def doors(sec, net, kinds):
    """{('r', room): place}: by the city file, else the nearest door of its kind."""
    rows = np.frombuffer(sec[b'ROOM'], ROW) if b'ROOM' in sec else ()
    known = {r['name'].decode(): int(r['place']) for r in rows if 0 <= r['place'] < len(net)}
    out = {}
    for name, (_, _, _, (u, v), sort, _) in ROOMS.items():
        if name in known:
            out['r', name] = known[name]
            continue
        pool = np.flatnonzero(np.isin(net['kind'], [kinds.index(k) for k in sort]))
        d = np.hypot(net['x'][pool]/1024-u, net['z'][pool]/1024-v)
        out['r', name] = int(pool[int(d.argmin())])
    return out


def room_of(key):
    """The room somebody works in, by the key of his firm; None for any other firm."""
    return key[2:] if key.startswith('r_') else KEY.get(key)


def shift(name, d, longest=11.5):
    """(from, to) behind the counter on a day of weeks.py (Monday 0, holidays 7), or None. Nobody stands there round the clock:
    where a house is open the same long hours all week, he has Mondays off and somebody else shuts up."""
    hours = ROOMS[name][5]
    if not hours:
        return None
    dd = 2 if d == 7 else d
    day = hours[(dd+1) % 7]
    if not day or dd == 0 and all(h == hours[0] for h in hours):
        return None
    a, b = day[0]-.25, day[-1]+.15
    return (a, b) if ROOMS[name][2] in ('pub', 'chippy') or name == 'copper_kettle' else (a, min(b, a+longest))        # Len lives next door, and is never there
