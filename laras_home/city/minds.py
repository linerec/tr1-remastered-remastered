"""What src/city_mind.cpp knows of the people beyond their diaries: python -B -I run.py minds COMMAND, with the city environment.

    build FOLDER                  reads FOLDER/kingsmere.folk, writes FOLDER/minds.dat (beside citizens.dat; run it after citizens build)
    words                         world/townsfolk/minds_*.txt -> src/minds_*.inl; needs no city
    who FOLDER k04217 ..          what stands in it about somebody

Temper, purse, health, the days on which what is on his mind turns, and everybody he knows who crosses his path in a
week. When two of them meet is not written down: both diaries know it (city_mind.cpp: meet()).
"""
import json
import struct
import sys
import zlib
from collections import Counter, defaultdict
from pathlib import Path
from random import Random

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent/'world')]
from townsfolk import matters as M, words as W               # noqa: E402

MAGIC, VERSION = b'KMM1', 3
HEAD = struct.Struct('<4s8I')           # .., version, people, places, stages, ties, size of the tables, packed or not, check
PERSON = struct.Struct('<10B4B3I2BH4B')   # temper; purse, standing, strain, years; flags, first stage, first tie, how many of each, limits; fame, roads, courtesy, spare
STAGE = struct.Struct('<3H2B')          # from which day of the year, what it runs up to (0xffff nothing), key and flags, mood | which << 4, weight
TIE = struct.Struct('<HBb')             # who, what he is to him, how close (below nought: they do not speak)
RATE, METRE, BLOCK = 20., 434., 1024.

STANDING = ('work', 'visitor', 'retired', 'school', 'home', 'tot', 'idle', 'student', 'sick')
MOODS = ('calm', 'cheerful', 'tired', 'wary', 'angry', 'scared')
FLAGS = ('nerves', 'back', 'chest', 'ulcer', 'deaf', 'heart', 'smoker', 'pub', 'dog', 'baby', 'small', 'kids', 'churchgoer', 'tea', 'rovers', 'walker', 'night', 'alone', 'visitor', 'pupil', 'widow', 'bets', 'books', 'music', 'woman',
         'teen', 'car', 'garden', 'foreign', 'chapel', 'police', 'medic')
TIES = ('none', 'mate', 'child', 'parent', 'sibling', 'kin', 'house', 'love', 'friend', 'work', 'school', 'club', 'next', 'pub', 'keeper', 'custom', 'ex')
TRADES = ('', 'pub', 'baker', 'cakes', 'chippy', 'cafe', 'ices', 'deli', 'grocer', 'greengrocer', 'butcher', 'newsagent', 'chemist', 'toys', 'records', 'florist', 'video', 'books', 'electrical', 'second_hand', 'travel', 'curry', 'chinese',
          'bistro', 'jeweller', 'outfitter', 'shoes', 'bank', 'hair', 'cobbler', 'tackle', 'antiques', 'wool')
# What a day at it does to one: the back, the smile, the clock. Three each.
BACK = dict(docks=3, shipbuilding=3, engineering=2, welding=3, fishing=3, fish=2, nets=1, packing=2, brewing=2, cooperage=3, haulage=2, power=2, railways=2, refuse=3, roads=3, gardening=2, building=3, nursing=2, hospital=2, cleaning=2,
            laundry=2, joinery=2, roofing=3, plumbing=2, windows=2, housework=2, cooking=2, care=2, market=2, funfair=2, turf=2, biscuits=2, tanning=2, ropes=2, sewing=1, knitting=1, decorating=2, stores=2, catering=2, shop=1, pubs=1,
            hair=1, butchery=2, baking=2, post=2, firefighting=2, policing=1, the_sea=2, ferries=1, football=3, gas=2, water=2, milk=2, scrap=3, chimneys=2, hotels=1, buses=1, children=2, boats=2, theatre=1)
SMILE = dict(shop=3, pubs=3, hotels=2, catering=3, buses=2, taxis=3, telephone_sales=3, teaching=3, nursing=2, medicine=2, policing=2, parking=3, banking=2, hair=3, market=3, funfair=3, ferries=3, housing=2, social_work=3, care=2, children=3,
             telephones=2, betting=2, cinema=2, property=2, swimming=2, books=1, post=1, railways=1, law=1, church=1, funerals=2)
CLOCK = dict(packing=3, biscuits=3, typing=2, records=2, bookkeeping=2, electronics=2, security=3, power=2, cinema=1, insurance=2, banking=1, telephone_sales=3, parking=2, cleaning=2, fish=2, sewing=2, haulage=1, shipping=1, council=2,
             printing=1, laundry=2, stores=1, nets=1, knitting=2, telephones=2, shop=1, morse=1, customs=1)
KIN = {'wife': 'mate', 'husband': 'mate', 'partner': 'mate', 'mother': 'parent', 'father': 'parent', 'stepmother': 'parent', 'stepfather': 'parent', 'daughter': 'child', 'son': 'child', 'stepson': 'child', 'stepdaughter': 'child',
       'sister': 'sibling', 'brother': 'sibling', 'half_sister': 'sibling', 'half_brother': 'sibling', 'ex_wife': 'ex', 'ex_husband': 'ex', 'ex': 'ex'}
CLOSE = {'mate': 92, 'child': 88, 'parent': 80, 'sibling': 58, 'kin': 36, 'ex': -20}
# Matters that stand between the two they are about.
STRAINED = {'wall2': 45, 'blame': 60, 'rival': 35, 'rift': 70, 'custody': 65, 'shares2': 40, 'lent': 20, 'claim': 30, 'broke_it': 15}


def load(path):
    raw = Path(path).read_bytes()
    magic, n = struct.unpack_from('<4sI', raw)
    if magic != b'KMF1':
        raise ValueError('not a kingsmere.folk')
    head, at, rows = json.loads(zlib.decompress(raw[8:8+n])), 8+n, []
    for size in head['sizes']:
        rows += json.loads(zlib.decompress(raw[at:at+size]))
        at += size
    return head, rows


# ------------------------------------------------------------------------------------------------ what is on their minds
def keys():
    """The matters in the order of minds_words.txt; the number of one is what the file and the game call it."""
    out = ['own']
    for _, row in W._rows('minds_words.txt'):
        if row.startswith('matter '):
            k = row[7:].partition('|')[0].split('/')[0].strip()
            if k not in out:
                out.append(k)
    return out


def stages(head, p, key):
    """[(day, due, key, must decide, mood, which, weight)]: the first ones weigh most."""
    out = []
    which = 0
    for mid, role, *_ in p.get('mat', ()):
        m = head['matters'][mid]
        at = [d for d in m['at'] if d < 365]
        lines = M.LINE[m['k']]
        for s in range(len(at)+1):
            now = [q for q in lines if q[0] == role and q[3] == 'o' and q[1] <= s and q[2] in ('', m['e'])]
            if not now:
                continue
            top = max(q[1] for q in now)
            mood = next(q[4] for q in now if q[1] == top)
            decide = [q for q in lines if q[0] == role and q[3] == 'd' and q[1] == top and q[2] in ('', m['e']) and q[5]]
            out.append((at[s-1] if s else 0, at[s] if s < len(at) else 0xffff, key.get(m['k'], 0), bool(decide), mood, which, (100, 60, 45)[min(which, 2)]*(10 if role == 'a' else 7 if role == 'b' else 5)//10))
        which += 1
    for key_, role, other, picks, shift, kin in p['iss']:
        rows = []
        if key_ == 'own':
            line = p['own_issue'][other or 0]['line']
            rows = sorted({(q[0], q[2] or 'calm') for q in line if q[1] == 'o'})
            decide = any(q[1] == 'd' for q in line)
        elif key_ in W.ISSUES:
            rows = sorted({(max(0, s if fixed else s+shift), mood or 'calm') for r, s, fixed, d, mood, en, ko in W.ISSUES[key_].line if r == role and d == 'o'})
            decide = False
        seen = {}
        for day, mood in rows:
            seen[day] = mood
        days = sorted(d for d in seen if d < 365)
        for i, day in enumerate(days):
            out.append((day if i else 0, days[i+1] if i+1 < len(days) else 0xffff, key.get(key_, 0), decide, seen[day], which, 70 if key_ == 'own' and len(days) > 1 else 45 if key_ != 'own' else 30))
        which += 1
    return [q for q in out if q[5] < 16]


# ------------------------------------------------------------------------------------------------ who crosses his path
def present(head, rows):
    """{plan: {place: [(who, from, until, purpose)]}}, hours from four in the morning."""
    xy = [(q[4], q[5]) for q in head['places']]
    out = [defaultdict(list) for _ in range(8)]
    for p in rows:
        v = p['pace']*METRE*3600/RATE/BLOCK/1.35              # blocks in an hour of the clock
        for d in range(8):
            w = p['wk'][d]
            for i, (m, place, why, flags, lead, follow) in enumerate(w):
                a = m/60
                if i:
                    x, z = xy[w[i-1][1]]
                    a += ((xy[place][0]-x)**2+(xy[place][1]-z)**2)**.5/v
                b = w[i+1][0]/60 if i+1 < len(w) else 28.
                if b > a:
                    out[d][place].append((p['k'], a, b, why))
    return out


def ties(head, rows):
    """{who: {other: [kind, close]}}"""
    n = len(rows)
    out = [{} for _ in range(n)]

    def put(a, b, kind, close):
        if a == b or not (0 <= a < n and 0 <= b < n):
            return
        old = out[a].get(b)
        if old is None or abs(close) > abs(old[1]) and old[0] not in ('mate', 'child', 'parent', 'sibling'):
            out[a][b] = [kind, close]
    for p in rows:
        k = p['k']
        for rel, o in p['kin']:
            if isinstance(o, int):
                kind = KIN.get(rel, 'kin')
                put(k, o, kind, CLOSE[kind]+(8 if o in p['hh'] else 0))
        for o in p['hh']:
            put(k, o, 'house', 62)
        for kind, o, since, close in p['tie']:
            put(k, o, kind if kind in TIES else 'house' if kind == 'home' else 'friend', close)
    # They meet over a counter, at a bar, in the same seat of the same bus.
    here = present(head, rows)
    over = Counter()
    for d in range(8):
        for place, who in here[d].items():
            if head['places'][place][0] not in ('shop', 'pub', 'cafe', 'stall'):
                continue
            staff = [q for q in who if q[3] == 1]
            for k, a, b, why in who:
                if why in (3, 4, 5, 7, 8):
                    for s, c, e, _ in staff:
                        if min(b, e)-max(a, c) > .08:
                            over[k, s] += 1
    regular = defaultdict(list)
    for p in rows:
        if 'pub' in p:
            regular[p['pub']].append(p['k'])
    for (k, s), times in over.items():
        put(k, s, 'keeper', min(38, 8+6*times))
        put(s, k, 'custom', min(34, 6+6*times))
    for place, who in regular.items():
        for i, k in enumerate(who):
            for o in who[i+1:i+4]:                            # his corner of the bar
                put(k, o, 'pub', 30)
                put(o, k, 'pub', 30)
    for m in head['matters']:
        if m['k'] in STRAINED:
            a, b = m['p'].get('a'), m['p'].get('b')
            if isinstance(a, int) and isinstance(b, int) and a < n and b < n:
                for x, y in ((a, b), (b, a)):
                    q = out[x].get(y) or ['kin' if m['k'] in ('rift', 'shares2') else 'ex' if m['k'] == 'custody' else 'next' if m['k'] == 'wall2' else 'work', 0]
                    if q[0] not in ('mate', 'child', 'parent') or q[1] < 40:
                        out[x][y] = [q[0], -STRAINED[m['k']]]
    rank = {'mate': 60, 'child': 50, 'parent': 50, 'sibling': 25, 'house': 20, 'love': 20, 'friend': 25, 'kin': 5, 'work': 10}
    for k in range(n):
        rows_ = sorted(out[k].items(), key=lambda q: -(abs(q[1][1])+rank.get(q[1][0], 0)))
        room = 40 if sum(q[1][0] == 'custom' for q in rows_) > 6 else 24
        out[k] = dict(rows_[:room])
    return out


def flags(p, rows, year=1997.24):
    age = year-int(p['b'][:4])-int(p['b'][5:7])/12
    of = lambda o: year-int(rows[o]['b'][:4])-int(rows[o]['b'][5:7])/12
    has = set(p['ill']) | set(p['hob'])
    small = [of(o) for o in p['hh']]
    f = {q for q in FLAGS[:9] if q in has} | {q for q in ('churchgoer', 'tea', 'rovers', 'walker', 'bets', 'books', 'car') if q in has}
    if age > 17:
        f |= {'baby'} if any(a < 1.4 for a in small) else set()
        f |= {'small'} if any(a < 5 for a in small) else set()
        f |= {'kids'} if any(5 <= a < 16 for a in small) else set()
    if p.get('job') and p['job'][3] == 'night':
        f.add('night')
    if p.get('job') and p['job'][1] in ('constable', 'sergeant'):
        f.add('police')
    if p.get('job') and p['job'][1] in ('nurse', 'sister', 'midwife', 'doctor', 'gp', 'ambulance', 'fireman'):
        f.add('medic')
    if not p['hh'] and p['st'] != 'visitor':
        f.add('alone')
    for name, yes in (('visitor', 'vis' in p), ('pupil', p['st'] == 'school'), ('widow', any(r in ('late_wife', 'late_husband') for r, _ in p['kin'])), ('music', has & {'guitar', 'records'} or set(p['club']) & {'band', 'minster_choir', 'chapel_choir'}),
                      ('woman', p['sex'] == 'f'), ('teen', 12.5 < age < 18), ('garden', 'gardening' in has or 'allotments' in p['club']), ('foreign', bool(p.get('came')) and p.get('org') not in ('british', 'scottish', 'welsh', 'irish')), ('chapel', p['f'] == 'chapel')):
        if yes:
            f.add(name)
    return sum(1 << i for i, q in enumerate(FLAGS) if q in f), age


def strain(head, p):
    if not p.get('job'):
        return 0
    title = p['job'][1]
    field = head['titles'][title][2]
    back = 0 if title in ('architect', 'surveyor', 'estate_neg', 'recep_dr', 'bus_office', 'ferry_office', 'yard_office') else BACK.get(field, 0)
    return back | SMILE.get(field, 0) << 2 | CLOCK.get(field, 0) << 4


def fame(p, age):
    """How much he has seen of a woman off the television, of a hundred; and of fifteen, how surely he sees the half past six news (low
    four bits) and the paper of the morning."""
    has, idle, r = set(p['hob']), p['st'] in ('retired', 'home', 'idle'), Random(p['k']*7+1)
    if age < 4:
        return 0, 0
    e = .22+.48*('television' in has)+.14*idle+.12*('books' in has)+.10*('cinema_goer' in has)+.16*('games' in has)+.10*(age < 20)+.10*r.random()
    news = .30+.42*('television' in has)+.18*idle+.10*(age > 40)
    paper = 0 if age < 12 else .16+.22*(age > 34)+.14*(age > 60)+.16*bool(has & {'crossword', 'books'})+.10*idle
    if p['st'] == 'visitor':
        e, news, paper = .55*e, .4*news, .5*paper
    return int(100*max(0, min(1, e))), int(15*max(0, min(1, news)))|int(15*max(0, min(1, paper))) << 4


def build(folder, say=print):
    head, rows = load(folder/'kingsmere.folk')
    n = len(rows)
    assert all(p['k'] == i for i, p in enumerate(rows))
    key = {k: i for i, k in enumerate(keys())}
    lost = Counter()
    know = ties(head, rows)
    people, st, ti = bytearray(), bytearray(), bytearray()
    ns = nt = 0
    for p in rows:
        for mid, *_ in p.get('mat', ()):
            lost[head['matters'][mid]['k']] += head['matters'][mid]['k'] not in key
        q = stages(head, p, key)
        t = sorted(know[p['k']].items())
        f, age = flags(p, rows)
        s = p['st'] if p['st'] in STANDING else 'idle'
        people += PERSON.pack(*[max(0, min(100, int(v))) for v in p['tr']], p['money'], STANDING.index(s), strain(head, p), max(0, min(110, int(age))), f, ns, nt, len(q), len(t), 0, *fame(p, age), p['civ'][0], 0)
        for day, due, k, decide, mood, which, weight in q:
            st += STAGE.pack(day, due, k | decide << 15, MOODS.index(mood) | which << 4, weight)
        for o, (kind, close) in t:
            ti += TIE.pack(o, TIES.index(kind), max(-100, min(100, int(close))))
        ns += len(q)
        nt += len(t)
    places = bytes(TRADES.index(t) if t in TRADES else 0 for t in (head['firms'][q[6]][4] if q[6] else '' for q in head['places']))
    raw = bytes(people)+bytes(st)+bytes(ti)+places
    z = zlib.crc32(raw)
    from folk.dat import pack
    packed = pack(raw)
    (folder/'minds.dat').write_bytes(HEAD.pack(MAGIC, VERSION, n, len(places), ns, nt, len(raw), len(packed), z)+packed)
    say(f'{n} people, {ns} stages, {nt} ties ({nt/n:.1f} each), {len(raw)} bytes, {len(packed)+HEAD.size} on disk')
    if +lost:
        say('no words in minds_words.txt for', dict(+lost))
    c = Counter(kind for k in know for kind, _ in k.values())
    say(' '.join(f'{a} {b}' for a, b in c.most_common()))
    return 0


def main(args):
    if args[:1] == ['build']:
        return build(Path(args[1]))
    if args[:1] == ['words']:
        import minds_words
        import minds_cards
        minds_cards.main()
        return minds_words.main()
    if args[:1] == ['who']:
        head, rows = load(Path(args[1])/'kingsmere.folk')
        know = ties(head, rows)
        key = {k: i for i, k in enumerate(keys())}
        back = {i: k for k, i in key.items()}
        for a in args[2:]:
            p = rows[int(a.lstrip('k'))]
            f, age = flags(p, rows)
            print(p['g'], p['s'], int(age), p['st'], p.get('job'), [q for i, q in enumerate(FLAGS) if f >> i & 1])
            for q in stages(head, p, key):
                print('   from', q[0], 'until', q[1], back[q[2]], 'must decide' if q[3] else '', q[4], q[6])
            for o, (kind, close) in sorted(know[p['k']].items(), key=lambda z: -z[1][1]):
                print('  ', kind, close, rows[o]['g'], rows[o]['s'])
        return 0
    print(__doc__)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
