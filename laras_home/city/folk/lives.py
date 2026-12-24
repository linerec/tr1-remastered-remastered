"""Kingsmere's families, year by year from 1905 to 29 March 1997.

Nobody is rolled with a biography: people are born to parents, sent to the school at the end of the street, taken on where
hands are wanted and laid off where they are not, meet at work or at the Pavilion, move when the lanes are pulled down.
What happens to several is one event that all of them remember. Seeded: the same plan.json gives the same lives.
"""
import json
import math
import zlib
from bisect import bisect_right
from pathlib import Path
from random import Random

from . import works
from .works import HOUSES, LEAST, SMALL, TITLES, TRADES

HERE = Path(__file__).resolve().parent
NOW, TODAY = 1997, 87               # day of the year of 29 March, counted from 0
FIRST = 1905


def interp(table, x):
    """{year: value}, straight lines between."""
    ks = sorted(table)
    if x <= ks[0]:
        return table[ks[0]]
    if x >= ks[-1]:
        return table[ks[-1]]
    i = bisect_right(ks, x)
    a, b = ks[i-1], ks[i]
    return table[a]+(table[b]-table[a])*(x-a)/(b-a)


# ------------------------------------------------------------------------------------------------ the times
PEOPLE = {1905: 7000, 1911: 7500, 1914: 7700, 1918: 7300, 1931: 8300, 1939: 8700, 1942: 7600, 1946: 8700, 1961: 9700, 1971: 9500, 1981: 8800, 1991: 8600, 1996: 9000, 1997: 9000}
BIRTHS = {1905: 3.6, 1914: 3.0, 1917: 2.2, 1920: 3.1, 1933: 1.85, 1941: 1.8, 1947: 2.8, 1955: 2.3, 1964: 3.0, 1977: 1.75, 1990: 1.95, 1997: 1.8}
OUT_OF_WORK = {1905: .06, 1909: .10, 1914: .04, 1916: .01, 1921: .16, 1927: .11, 1932: .24, 1938: .12, 1941: .02, 1955: .015, 1967: .025, 1972: .045, 1983: .15, 1989: .075, 1993: .125, 1997: .08}
WIVES = {1905: .12, 1931: .13, 1943: .4, 1948: .22, 1961: .35, 1971: .47, 1981: .57, 1991: .66, 1997: .69}
LEAVING = {1905: 13, 1918: 13, 1919: 14, 1946: 14, 1947: 15, 1972: 15, 1973: 16, 1997: 16}
DIVORCE = {1905: 0, 1945: .0005, 1950: .002, 1970: .004, 1972: .011, 1997: .013}

# origin: (first year, last year, weight, sort of arrival, reasons); reasons are keys the words are found under
ARRIVALS = [
    ('british', 1905, 1950, 100, 'any', ('work', 'work', 'railway', 'yard', 'family', 'marriage')), ('british', 1951, 1997, 44, 'any', ('work', 'work', 'family', 'marriage', 'fresh_start', 'sea_air')), ('scottish', 1905, 1997, 7, 'any', ('yard', 'work', 'navy')), ('welsh', 1905, 1997, 6, 'any', ('pits_shut', 'teaching', 'work')),
    ('irish', 1905, 1922, 7, 'any', ('dock_work', 'boat_train')), ('irish', 1923, 1972, 9, 'single', ('nursing', 'building', 'boat_train', 'building')), ('irish', 1984, 1990, 4, 'single', ('building', 'no_work_home')),
    ('chinese_sea', 1905, 1932, 1.2, 'sailor', ('jumped_ship', 'paid_off')), ('yemeni', 1910, 1950, 1.6, 'sailor', ('stokehold', 'paid_off')), ('nordic', 1905, 1960, 1.5, 'sailor', ('paid_off', 'married_ashore')),
    ('maltese', 1912, 1968, 1.5, 'any', ('navy', 'dock_work')), ('italian', 1905, 1938, 1.3, 'family', ('ices',)), ('italian', 1951, 1964, 2, 'any', ('brickworks', 'hotels')),
    ('jewish', 1905, 1914, 1.2, 'family', ('missed_boat', 'pogrom')), ('jewish', 1938, 1939, 6, 'any', ('kindertransport', 'refugee38')), ('polish', 1946, 1950, 34, 'any', ('polish_army', 'camp')),
    ('ukrainian', 1947, 1950, 6, 'any', ('dp',)), ('baltic', 1947, 1950, 4, 'any', ('dp',)), ('german', 1946, 1955, 3, 'single', ('war_bride', 'pow_stayed')), ('hungarian', 1956, 1957, 24, 'any', ('uprising',)),
    ('jamaican', 1954, 1962, 24, 'single', ('buses', 'nursing', 'work', 'sent_for')), ('jamaican', 1963, 1972, 5, 'any', ('sent_for',)), ('islands', 1955, 1962, 16, 'single', ('buses', 'nursing', 'work')), ('islands', 1963, 1972, 3, 'any', ('sent_for',)),
    ('punjabi', 1955, 1968, 15, 'single', ('foundry', 'partition', 'cousin')), ('punjabi', 1965, 1984, 10, 'any', ('sent_for', 'marriage')), ('mirpuri', 1958, 1968, 13, 'single', ('dam', 'cousin')), ('mirpuri', 1969, 1990, 8, 'any', ('sent_for', 'marriage')),
    ('gujarati', 1968, 1970, 7, 'family', ('kenya',)), ('gujarati', 1972, 1973, 60, 'family', ('uganda',)), ('gujarati', 1974, 1992, 2, 'any', ('sent_for', 'marriage')), ('sylheti', 1948, 1964, 1.5, 'sailor', ('stokehold', 'jumped_ship')),
    ('sylheti', 1965, 1990, 4, 'any', ('restaurant', 'sent_for')), ('cypriot', 1953, 1964, 10, 'any', ('cafe_uncle', 'work')), ('cypriot', 1974, 1975, 30, 'family', ('cyprus74',)), ('turkish', 1955, 1974, 4, 'any', ('tailoring', 'cyprus_trouble')),
    ('hongkong', 1960, 1976, 6, 'any', ('paddy', 'restaurant')), ('hongkong', 1977, 1997, 2.4, 'any', ('sent_for', 'handover')), ('portuguese', 1965, 1975, 3, 'any', ('hotels',)), ('spanish', 1960, 1972, 1.6, 'any', ('hotels',)),
    ('chilean', 1974, 1977, 7, 'family', ('coup',)), ('vietnamese', 1979, 1982, 16, 'family', ('boat',)), ('iranian', 1979, 1986, 3.5, 'any', ('revolution', 'studies')), ('ghanaian', 1962, 1997, 1.3, 'any', ('studies', 'nursing')),
    ('nigerian', 1962, 1997, 1.6, 'any', ('studies', 'nursing', 'sea')), ('tamil', 1984, 1997, 3, 'any', ('war_lanka',)), ('kurdish', 1989, 1994, 4.5, 'any', ('village_burnt',)), ('somali', 1989, 1996, 11, 'family', ('war_somalia',)),
    ('bosnian', 1992, 1995, 9, 'family', ('war_bosnia',)), ('korean', 1991, 1997, 1.6, 'family', ('company',)), ('filipino', 1975, 1997, 1.4, 'single', ('nursing', 'sea', 'hotels')), ('french', 1965, 1997, .9, 'single', ('marriage', 'hotels')),
    ('antipodean', 1965, 1997, 1., 'single', ('working_holiday', 'marriage'))]
FAITH = {'irish': 'catholic', 'maltese': 'catholic', 'italian': 'catholic', 'polish': 'catholic', 'portuguese': 'catholic', 'spanish': 'catholic', 'chilean': 'catholic', 'filipino': 'catholic', 'hungarian': 'catholic',
         'jewish': 'jewish', 'punjabi': 'sikh', 'mirpuri': 'muslim', 'sylheti': 'muslim', 'yemeni': 'muslim', 'somali': 'muslim', 'turkish': 'muslim', 'kurdish': 'muslim', 'bosnian': 'muslim', 'iranian': 'muslim',
         'gujarati': 'hindu', 'tamil': 'hindu', 'cypriot': 'orthodox', 'ukrainian': 'orthodox', 'jamaican': 'pentecostal', 'islands': 'church', 'ghanaian': 'pentecostal', 'nigerian': 'pentecostal', 'hongkong': '', 'chinese_sea': '',
         'vietnamese': '', 'korean': '', 'french': 'catholic', 'baltic': '', 'nordic': '', 'german': '', 'antipodean': ''}
# Where the roads, the railway and the ferry come from: (name, u, v of the way in).
OUTSIDE = [('Marsh End', 200, 511), ('Westborough', 204, 1), ('Shipley Halt', 260, 420), ('St Orrin', 204, 262), ('Upper Barrow', 36, 511), ('Netherfold', 1, 146), ('Coldharbour', 474, 511)]
VILLAGES = ['Marsh End', 'Westborough', 'Shipley Halt', 'St Orrin', 'Upper Barrow', 'Netherfold', 'Coldharbour']
VANISHED = ['Herring Court', 'Tallow Yard', "Fuller's Rents", 'Cinder Row', 'Lobster Alley', 'Paradise Place', 'Vinegar Yard', 'Star Court', "Widow's Row", 'Gibraltar Buildings', 'Slip Street', 'Lime Kiln Court']


class Person:
    __slots__ = ('n', 'sex', 'g', 's', 'born', 'day', 'died', 'why', 'org', 'mo', 'fa', 'kids', 'mates', 'homes', 'jobs', 'sch', 'ev', 'came', 'out', 'edu', 'maid', 'hh', 'here', 'key', 'job', 'status', 'health', 'gen', 'faith', 'mixed', 'wit')

    def __init__(self, n, sex, g, s, born, day, org):
        self.n, self.sex, self.g, self.s, self.born, self.day, self.org = n, sex, g, s, born, day, org
        self.died, self.why, self.mo, self.fa = 0, '', -1, -1
        self.kids, self.mates, self.homes, self.jobs, self.sch, self.ev, self.health = [], [], [], [], [], [], []
        self.came, self.out, self.edu, self.maid, self.hh, self.here, self.key, self.job, self.status = None, None, 0, '', None, True, '', None, 2.
        self.gen, self.faith, self.mixed, self.wit = 0, '', '', 0.

    def age(self, y):
        return y-self.born

    def exact(self):
        """Age on the first day."""
        return NOW-self.born-(self.day > TODAY)

    def note(self, y, kind, **k):
        self.ev.append((y, kind, k))


class House:                        # a household
    __slots__ = ('n', 'who', 'unit', 'since')

    def __init__(self, n):
        self.n, self.who, self.unit, self.since = n, [], None, 0


class Emp:
    __slots__ = ('key', 'heads', 'titles', 'staff', 'x', 'z', 'open', 'shut', 'kind', 'trade', 'sign', 'owner', 'want', 'days', 'prem', 'en', 'ko')

    def __init__(self, key, heads, titles, x, z, kind, a=0, b=9999, trade='', prem=-1, en='', ko=''):
        self.key, self.heads, self.titles, self.x, self.z, self.kind, self.open, self.shut, self.trade, self.prem, self.en, self.ko = key, heads, titles, x, z, kind, a, b, trade, prem, en, ko
        self.staff, self.owner, self.want = {}, None, 0


def well_known(g, s):
    """Somebody of that name is known outside this town: nobody here has it by accident (not_these.txt)."""
    if not KNOWN:
        KNOWN.update(int(w, 16) for line in (HERE/'not_these.txt').read_text(encoding='ascii').splitlines() if line[:1] != '#' for w in line.split())
    return zlib.crc32((f'{s} {g}' if '-' in g else f'{g} {s}').encode()) in KNOWN


KNOWN = set()


def names():
    """{origin: {'m': [(name, from, to)], 'f': ..., 's': [name]}}, {(origin, name): Korean}"""
    raw = json.loads((HERE/'names.json').read_text(encoding='utf8'))
    out, ko = {}, {}
    for org, d in raw.items():
        out[org] = {}
        for k in 'mfs':
            rows = []
            for row in d.get(k, '').split('|'):
                w = row.split()
                if not w:
                    continue
                i = next(i for i, q in enumerate(w) if '가' <= q[0] <= '힣')
                name = ' '.join(w[:i])
                ko[org, k, name] = w[i]
                rows.append((name, int(w[i+1]), int(w[i+2])) if len(w) > i+2 else (name, 1800, 2000))
            out[org][k] = rows
    for org in ('scottish', 'welsh'):
        for k in 'mf':
            out[org][k] = out['british'][k]
    return out, ko


class Town:
    """The sim. plan: atlas.load(); reserved: homes and seats the written people take."""

    def __init__(self, plan, seed=1905, people=9000, reserved=(), seats=None, say=lambda *a: None):
        self.r = Random(seed)
        self.plan, self.say, self.goal = plan, say, people
        self.P, self.H = [], []
        self.names, self.ko = names()
        self.seats = seats or {}
        self.used = {}
        self.year = FIRST
        self.reserved = set(reserved)
        self.units()
        self.employers()
        self.affairs = []           # what several people share: dict(y, kind, who, ...)
        self.due = {}               # who comes home from his studies in which year

    # ------------------------------------------------------------------------------------------------ places
    def units(self):
        """Every home there is or was: [kind, status, room, from, to, address, x, z]."""
        r = Random(77)
        self.U = []
        self.free = {}
        add = lambda *a: self.U.append(list(a)+[None])
        plan = self.plan
        for i, (zone, x, z, st, n, room, hx, hz) in enumerate(plan['homes']):
            t = r.random()
            if zone == 'terrace':
                k = 1 if t < .52 else 2 if t < .86 else 3
                since = 1862+r.randrange(40)
                for j in range(k):
                    add('house' if k == 1 else 'flat', 2+.7*r.random() if k == 1 else 1.7, 6 if k == 1 else 3.4, since, 9999, ('h', i, j if k > 1 else -1, k), x, z)
            elif zone == 'georgian':
                k = 1 if t < .25 else 4
                for j in range(k):
                    add('house' if k == 1 else 'flat', 4.6 if k == 1 else 2.6+.6*r.random(), 7 if k == 1 else 3, 1810, 9999, ('h', i, j if k > 1 else -1, k), x, z)
            elif zone in ('old', 'station'):
                k = 1 if t < .3 else 3
                for j in range(k):
                    add('house' if k == 1 else 'flat', 3.2 if k == 1 else 2.2, 5 if k == 1 else 3, 1780, 9999, ('h', i, j if k > 1 else -1, k), x, z)
            elif zone == 'suburb':
                for j in range(2 if room > 5 else 1):       # semi-detached: the pair behind one gate
                    add('semi', 3.2+.8*r.random(), 5.5, 1925+r.randrange(13), 9999, ('h', i, j, 1), x, z)
        blocks = [(p, i) for i, p in enumerate(plan['premises']) if p[1] == 'estate' and p[0] in ('office', 'works')]
        towers = [(h[1], h[2], ('e', i)) for i, h in enumerate(plan['homes']) if h[0] == 'estate']+[(p[2], p[3], ('p', i)) for p, i in blocks]
        self.towers = towers
        for t, (x, z, ident) in enumerate(towers):
            for j in range(54):
                add('tower', 1.4+.5*r.random(), 4, 1965+t % 8, 9999, ('t', t, j), x, z)
        lobbies = [i for i, p in enumerate(plan['premises']) if p[0] == 'office' and p[1] == 'docklands']
        lobbies.sort(key=lambda i: math.dist(plan['premises'][i][2:4], (352, 280)))
        self.lofts = lobbies[:4]
        for t, i in enumerate(self.lofts):
            p = plan['premises'][i]
            for j in range(20):
                add('loft', 4.3, 2.6, 1988+t*2, 9999, ('l', t, j), p[2], p[3])
        for i, p in enumerate(plan['premises']):
            if p[0] in ('shop', 'pub', 'cafe') and p[6]:
                if p[7] == 'pub':
                    add('pub', 2.6, 5, 1850, 9999, ('o', i, 0), p[2], p[3])
                elif r.random() < .5 and p[7] not in ('bank', 'insurance', 'solicitor', 'estate_agent'):
                    add('over', 2.2, 4, 1850, 9999, ('o', i, 0), p[2], p[3])
        for c, name in enumerate(VANISHED):
            for j in range(56):
                add('court', 1., 5, 1800, 1962+c//3+(j % 2), ('v', c, j+1), 190+r.uniform(-25, 25), 300+r.uniform(-25, 25))
        for t, (name, y0, n) in enumerate((('Belvedere House', 1966, 30), ('Larchmount', 1974, 24))):
            e = HOUSES['belvedere' if t == 0 else 'larchmount']['at']
            for j in range(n):
                add('care', 2, 1, y0, 9999, ('c', t, j), e[1], e[2])
        for j in range(9):
            add('boat', 1.8, 2, 1948, 9999, ('b', j), 92, 251)
        for j in range(16):
            add('mission', 1, 1, 1880, 9999, ('m', j), 296, 279)
        for t, (name, u, v) in enumerate(OUTSIDE):          # the villages: in by the bus, the train or the road
            for j in range(48):
                add('village', 2.2+1.9*r.random(), 5, 1850+(j % 5)*28, 9999, ('x', t, j), u, v)
        for i, u in enumerate(self.U):
            if u[5] in self.reserved:
                u[8] = -1
            else:
                self.free.setdefault(u[0], set()).add(i)

    def employers(self):
        plan = self.plan
        left = {i for i, p in enumerate(plan['premises']) if p[0] in ('works', 'office')}
        left -= {i for i, p in enumerate(plan['premises']) if p[1] == 'estate' and p[0] in ('office', 'works')}
        left -= set(self.lofts)
        self.E = {}
        self.site = {}              # employer -> [('p', premise) or ('h', home)] where its people go in
        for key, h in HOUSES.items():
            kinds, u, v, n = h['at']
            pool = [(math.dist(p[2:4], (u, v)), ('p', i)) for i, p in enumerate(plan['premises']) if p[0] in kinds and (p[0] not in ('works', 'office') or i in left)]
            if 'home' in kinds:
                pool += [(math.dist(q[1:3], (u, v)), ('h', i)) for i, q in enumerate(plan['homes'])]
            pool.sort()
            got = [q for _, q in pool[:n]]
            left -= {i for k, i in got if k == 'p'}
            self.site[key] = got
            x, z = self.spot(got[0])
            self.E[key] = Emp(key, h['heads'], h['titles'], x, z, 'house', min(h['heads']), en=h['en'], ko=h['ko'])
        # Small trades in what is left.
        r = Random(1066)
        sur = [s for s, _, _ in self.names['british']['s']]
        for i in sorted(left):
            p = plan['premises'][i]
            pool = [(s, s[4]) for s in SMALL if p[1] in s[2].split()] or [(s, s[4]) for s in SMALL if 'city' in s[2] or 'works' in s[2]]
            s = r.choices([q[0] for q in pool], [q[1] for q in pool])[0]
            if s[4] == 1 and s[0] in [e.en for e in self.E.values()]:
                s = r.choice([q[0] for q in pool if '{s}' in q[0][0]])
            name = r.choice(sur)
            while any(name in e.en for e in self.E.values()):
                name = r.choice(sur)
            key = f'w{i}'
            titles = [(a, float(b)) for a, b in (q.split(':') for q in s[3].split())]
            many = sum(b for _, b in titles)
            since = r.choice((1905, 1919, 1934, 1947, 1958, 1964, 1971, 1978, 1983, 1986, 1989, 1992))
            if p[1] == 'docklands':
                since = max(since, 1987+r.randrange(7))
            self.E[key] = Emp(key, {since: 1, since+3: many, 1997: many}, titles, p[2], p[3], 'small', since, en=s[0].replace('{s}', name), ko=s[1].replace('{s}', self.ko['british', 's', name]))
            self.site[key] = [('p', i)]
        for i, p in enumerate(plan['premises']):
            if p[0] in ('shop', 'pub', 'cafe') and p[6] and p[7]:
                t = TRADES[p[7]]
                since = r.choice((1905, 1905, 1905, 1912, 1921, 1926, 1933, 1948, 1953, 1959, 1964, 1968, 1973, 1977, 1981, 1984, 1987, 1990, 1993, 1995))
                if p[7] in ('video',):
                    since = 1982+r.randrange(8)
                elif p[7] in ('curry', 'chinese'):
                    since = r.choice((1962, 1966, 1971, 1976, 1984, 1990))
                elif p[7] == 'pub':
                    since = 1905
                key = f's{i}'
                many = sum(b for _, b in t['staff'])
                self.E[key] = Emp(key, {since: many, 1997: many}, [(a, float(b)) for a, b in t['staff']], p[2], p[3], 'shop', since, trade=p[7], prem=i, en=p[6], ko=p[6])
                self.site[key] = [('p', i)]
        # The market hall and its square.
        self.E['market'] = Emp('market', {1905: 70, 1950: 80, 1975: 70, 1997: 58}, [('stall', 34.), ('stall_help', 18.)], 214, 285, 'house', en='the market', ko='시장')
        self.site['market'] = [('p', i) for i, p in enumerate(plan['premises']) if p[0] == 'stall']
        # Work that has no door of its own.
        self.E['service'] = Emp('service', {1905: 360, 1914: 330, 1920: 210, 1935: 190, 1942: 30, 1948: 0}, [('servant', 9.), ('cook_house', 1.)], 170, 340, 'none', en='service', ko='남의집살이')
        self.E['own'] = Emp('own', {1905: 70, 1950: 60, 1980: 90, 1997: 120}, [('window', 3.), ('sweep', 1.), ('decorator', 4.), ('childminder', 4.), ('charwoman', 5.), ('carpenter', 2.), ('plumber', 1.)], 200, 200, 'none', en='own account', ko='자영업')
        self.E['sea'] = Emp('sea', {1905: 260, 1914: 280, 1938: 220, 1943: 330, 1955: 260, 1975: 160, 1985: 60, 1997: 30}, [('seaman', 1.)], 400, 300, 'none', en='sea', ko='바다')
        self.E['away'] = Emp('away', {1905: 40, 1950: 90, 1985: 200, 1997: 260}, [('lorry', 1.), ('council_clerk', 2.), ('accountant', 1.5), ('secretary', 2.), ('fitter', 1.), ('electrician', 1.), ('programmer', .8), ('teacher', 1.), ('manager', 1.5)], 252, 420, 'none', en='work out of town', ko='다른 도시 직장')
        self.site['away'] = self.site['rail']
        for key in self.seats:          # a shop whose owner is written looks for no other
            if isinstance(key, tuple) and key[0] in self.E:
                self.E[key[0]].titles = [q for q in self.E[key[0]].titles if q[0] != key[1]]

    def spot(self, ref):
        k, i = ref
        if k == 'p':
            return self.plan['premises'][i][2:4]
        return self.plan['homes'][i][1:3]

    # ------------------------------------------------------------------------------------------------ people
    def given(self, org, sex, born, avoid=()):
        r = self.r
        pool = self.names[org]['m' if sex == 'm' else 'f']
        w = [1. if a <= born <= b else math.exp(-min(abs(born-a), abs(born-b))/2.5) for _, a, b in pool]
        for _ in range(12):
            g = r.choices(pool, w)[0][0]
            if g not in avoid:
                break
        return g

    def person(self, sex, born, org='british', sur=None, g=None):
        r = self.r
        if sur is None:
            pool = self.names[org]['s']
            sur = r.choice(pool)[0]
        g = g or self.given(org, sex, born)
        for _ in range(9):                                   # two of a name would be two bills to one door
            if self.used.get((g, sur), 0) < 1:
                break
            g = self.given(org, sex, born)
        self.used[g, sur] = self.used.get((g, sur), 0)+1
        p = Person(len(self.P), sex, g, sur, born, r.randrange(365), org)
        p.wit = min(1, max(0, r.gauss(.5, .18)))
        f = FAITH.get(org)
        p.faith = f if f is not None else r.choices(('church', 'chapel', 'catholic', ''), (55, 14, 4, 27) if born < 1945 else (30, 5, 4, 61))[0]
        self.P.append(p)
        return p

    def ko_name(self, p):
        """Given and family name in Korean letters."""
        def one(k, name, orgs):
            for o in orgs:
                if (o, k, name) in self.ko:
                    return self.ko[o, k, name]
            return next(v for (o, kk, n), v in self.ko.items() if n == name and kk == k)
        k = 'm' if p.sex == 'm' else 'f'
        orgs = (p.org, 'british')
        return one(k, p.g, orgs), one('s', p.s, orgs)

    def house(self, who, y):
        h = House(len(self.H))
        self.H.append(h)
        for p in who:
            self.join(p, h)
        h.since = y
        return h

    def join(self, p, h):
        if p.hh is h:
            return
        if p.hh is not None:
            self.leave(p)
        h.who.append(p)
        p.hh = h

    def leave(self, p):
        h = p.hh
        if h is None:
            return
        h.who.remove(p)
        p.hh = None
        if not h.who and h.unit is not None:
            self.vacate(h)

    def vacate(self, h):
        u = self.U[h.unit]
        if u[8] is h:
            u[8] = None
            if self.year < u[4]:
                self.free.setdefault(u[0], set()).add(h.unit)
        h.unit = None

    def settle(self, h, i, y, why):
        if h.unit is not None:
            self.vacate(h)
        u = self.U[i]
        u[8] = h
        self.free[u[0]].discard(i)
        h.unit, h.since = i, y
        for p in h.who:
            p.homes.append((i, y, why))

    def find_home(self, h, y, kinds=None, near=None, why='', sample=26):
        """A free place that suits: purse, room, work and mother within reach."""
        r = self.r
        purse = max([p.status for p in h.who if p.age(y) >= 16] or [2])
        n = len(h.who)
        kinds = kinds or ('house', 'flat', 'semi', 'tower', 'loft', 'over', 'court', 'village')
        best = None
        pts = near or []
        if not pts:
            pts = [(e.x, e.z) for e in (p.job and self.E[p.job[0]] for p in h.who) if e]
        young = all(p.age(y) < 38 for p in h.who)
        for k in kinds:
            pool = self.free.get(k)
            if not pool:
                continue
            some = sorted(pool) if len(pool) <= sample else r.sample(sorted(pool), sample)
            for i in some:
                u = self.U[i]
                if not u[3] <= y < u[4]:
                    continue
                cost = 1.4*abs(u[1]-purse)+.9*max(0, n-u[2])+.25*max(0, u[2]-n-1)
                if k == 'loft':
                    cost += 0 if young and purse > 3.4 else 5
                if k == 'court' and y < 1930:
                    cost -= .3
                if pts:
                    cost += .018*min(math.dist((u[6], u[7]), q) for q in pts)
                cost += r.random()*.9
                if best is None or cost < best[0]:
                    best = cost, i
        if best is None:
            return False
        self.settle(h, best[1], y, why)
        return True

    # ------------------------------------------------------------------------------------------------ 1905
    def begin(self):
        r, y = self.r, FIRST
        total = 0
        while total < PEOPLE[1905]:
            a = r.randrange(21, 66)
            org = r.choices(('british', 'irish', 'scottish', 'welsh', 'nordic'), (92, 4, 2, 2, .6))[0]
            man = self.person('m', y-a, org)
            who = [man]
            man.status = self.purse(man, r.gauss(2.1, .7))
            if r.random() < .84:
                w = self.person('f', y-max(19, a-r.randrange(-2, 6)), org if r.random() < .6 else 'british')
                self.marry(man, w, max(1860, y-max(0, a-23-r.randrange(5))), quiet=True)
                who.append(w)
                for k in range(max(0, min(12, y-man.mates[0][1]))):
                    if w.age(y-k) < 43 and w.age(y-k) > 18 and r.random() < .22 and k < 26:
                        c = self.child(w, man, y-k, quiet=True)
                        if c.age(y) >= 14 and r.random() < .5:
                            c.here, c.out = False, (y-1, 'elsewhere', 'before')
                        else:
                            who.append(c)
            h = self.house(who, y)
            self.find_home(h, y, why='')
            total += len(who)
        self.say('1905', total, 'people', len(self.H), 'households')

    def purse(self, p, v):
        return max(1., min(5., v))

    def marry(self, a, b, y, how='', quiet=False):
        m, w = (a, b) if a.sex == 'm' else (b, a)
        kind = 'm'
        a.mates.append([b.n, y, 0, kind, '', how])
        b.mates.append([a.n, y, 0, kind, '', how])
        if w.sex == 'f' and not (y > 1978 and self.r.random() < .12) and m.org not in ('korean', 'hongkong', 'vietnamese'):
            w.maid = w.maid or w.s
            w.s = m.s
        if not quiet:
            f = dict(who=[m.n, w.n], how=how)
            m.note(y, 'wed', o=w.n, how=how)
            w.note(y, 'wed', o=m.n, how=how)

    def mate(self, p):
        """The one he or she lives with as a couple now."""
        if p.mates and not p.mates[-1][2]:
            return self.P[p.mates[-1][0]]
        return None

    def child(self, w, m, y, quiet=False):
        r = self.r
        sex = 'm' if r.random() < .512 else 'f'
        org = m.org if m is not None and m.org != 'british' else w.org
        local = org if org != 'british' else 'british'
        gen = max(w.gen, m.gen if m else 0)+1 if org != 'british' else 0
        sibs = {self.P[k].g for k in w.kids}
        pool = local
        if org not in ('british', 'scottish', 'welsh') and (gen >= 3 or r.random() < (.12 if FAITH.get(org) in ('muslim', 'sikh', 'hindu') else .55)):
            pool = 'british'
        if FAITH.get(org) in ('muslim',) and pool == 'british':
            pool = local
        g = self.given(pool, sex, y, sibs)
        if sex == 'm' and m is not None and y < 1965 and r.random() < .1 and m.g not in sibs and pool == m.org:
            g = m.g
        c = self.person(sex, y, org, (m.s if m is not None else w.s), g)
        c.mixed = (w.org if m is not None and w.org != m.org else '')
        c.gen = gen
        c.mo, c.fa = w.n, m.n if m is not None else -1
        c.faith = w.faith if r.random() < .75 else ''
        c.wit = min(1, max(0, .5*c.wit+.25*(w.wit+(m.wit if m else w.wit))))
        c.status = max(w.status, m.status if m else 1)
        w.kids.append(c.n)
        if m is not None:
            m.kids.append(c.n)
        return c

    # ------------------------------------------------------------------------------------------------ one year
    def run(self):
        self.begin()
        for y in range(FIRST+1, NOW+1):
            self.year = y
            self.part = 1. if y < NOW else .24               # 1997 is young
            self.alive = [p for p in self.P if p.here and not p.died]
            self.births(y)
            self.deaths(y)
            self.history(y)
            self.leaving_school(y)
            self.weddings(y)
            self.work(y)
            self.partings(y)
            self.homes(y)
            self.come_and_go(y)
            self.luck(y)
            if y % 10 == 5 or y == NOW:
                n = [p for p in self.P if p.here and not p.died]
                self.say(y, len(n), 'people', sum(1 for h in self.H if h.who), 'households', sum(1 for p in n if p.job), 'in work', sum(1 for h in self.H if h.who and h.unit is None), 'without a door')
        self.last_count()
        return self

    def births(self, y):
        r = self.r
        tfr = interp(BIRTHS, y)
        for w in self.alive:
            if w.sex != 'f' or not 15 < y-w.born < 45:
                continue
            a = y-w.born
            m = self.mate(w)
            shape = math.exp(-((a-(27.5 if y < 1975 else 28.5))/6.6)**2/2)/(6.6*2.507)
            q = tfr*shape*1.32
            k = len(w.kids)
            if m is None:
                q *= .05 if y < 1960 else .1 if y < 1980 else .3
            else:
                q *= (1.5 if k == 0 else 1.25 if k == 1 else .75 if k == 2 else .5) if y > 1930 else 1.1
                if w.org not in ('british', 'scottish', 'welsh', 'german', 'french', 'nordic') and w.gen < 2:
                    q *= 1.35
                last = self.P[w.kids[-1]].born if w.kids else 0
                if y-last < 2:
                    q *= .12
            if r.random() < q*self.part:
                c = self.child(w, m, y)
                if y == NOW:
                    c.day = r.randrange(TODAY)
                two = [c]
                if r.random() < .012:
                    d = self.child(w, m, y)
                    d.day = c.day
                    two.append(d)
                for q in two:
                    if w.hh is not None:
                        self.join(q, w.hh)
                    q.homes.append((w.hh.unit if w.hh else None, y, 'born'))

    def deaths(self, y):
        r = self.r
        t = (y-1905)/92.
        base = .0165*math.exp(-1.18*t)
        infant = interp({1905: .11, 1920: .075, 1935: .055, 1950: .03, 1970: .018, 1997: .006}, y)
        for p in list(self.alive):
            a = y-p.born
            if a == 0:
                q = infant*(.6+.2*(3-min(p.status, 3)))
            elif a < 15:
                q = interp({1905: .006, 1935: .003, 1950: .0008, 1997: .0002}, y)
            else:
                q = base*math.exp(.089*(a-50))*(1 if p.sex == 'm' else .62)
                q += .0008*(1-t)
                q *= 1.25-.1*p.status
            if y == 1918 and 15 < a < 45:
                q += .012
            if r.random() < q*self.part:
                self.die(p, y, self.cause(p, a, y))
        for p in self.P:                                    # those who went away grow old as well
            if p.out and not p.died and not p.here:
                a = y-p.born
                if a > 30 and r.random() < base*math.exp(.089*(a-50))*(1 if p.sex == 'm' else .62)*self.part:
                    self.die(p, y, r.choice(('heart', 'cancer', 'stroke', 'pneumonia') if a < 80 else ('old_age', 'stroke', 'heart')))

    def cause(self, p, a, y):
        r = self.r
        if a == 0:
            return 'infant'
        if a < 15:
            return r.choice(('diphtheria', 'scarlet_fever', 'measles', 'tb') if y < 1945 else ('leukaemia', 'road', 'meningitis'))
        if y == 1918 and a < 45 and r.random() < .7:
            return 'flu18'
        job = p.job[1] if p.job else p.jobs[-1][1] if p.jobs else ''
        if a < 45:
            return r.choice(('tb', 'accident', 'pneumonia', 'heart') if y < 1950 else ('accident', 'cancer', 'heart', 'road', 'cancer'))
        if job in ('fitter', 'welder', 'plater', 'yard_labour', 'stoker', 'riveter') and y > 1968 and r.random() < .16:
            return 'asbestos'
        if a > 80:
            return r.choice(('old_age', 'old_age', 'stroke', 'pneumonia', 'heart'))
        return r.choice(('heart', 'heart', 'cancer', 'cancer', 'stroke', 'chest'))

    def die(self, p, y, why):
        p.died, p.why = y, why
        p.here = False
        m = self.mate(p)
        if m is not None:
            m.mates[-1][2], m.mates[-1][4] = y, 'd'
            p.mates[-1][2], p.mates[-1][4] = y, 'x'
            if not m.died:
                m.note(y, 'widowed', o=p.n, why=why)
        for k in p.kids:
            c = self.P[k]
            if not c.died:
                c.note(y, 'father' if p.sex == 'm' else 'mother', o=p.n, why=why)
        if p.age(y) < 30:
            for k in (p.mo, p.fa):
                if k >= 0 and not self.P[k].died:
                    self.P[k].note(y, 'lost_child', o=p.n, why=why)
            for s in self.siblings(p):
                if not s.died and s.age(y) > 3:
                    s.note(y, 'lost_sib', o=p.n, why=why)
        self.quit(p, y, 'died')
        h = p.hh
        self.leave(p)
        if h is not None and h.who and all(q.age(y) < 16 for q in h.who):
            self.orphans(h, y)
        return p

    def orphans(self, h, y):
        for c in list(h.who):
            kin = [self.P[k] for k in (c.mo, c.fa) if k >= 0]
            pool = []
            for k in kin:
                if k.here and not k.died and k.hh is not None:
                    pool.insert(0, k)
                for g in (k.mo, k.fa):
                    if g >= 0 and self.P[g].here and not self.P[g].died and self.P[g].hh is not None:
                        pool.append(self.P[g])
                pool += [s for s in self.siblings(k) if s.here and not s.died and s.hh is not None and s.age(y) > 20]
            pool += [s for s in self.siblings(c) if s.here and not s.died and s.hh is not None and s.age(y) > 19]
            if pool:
                a = pool[0]
                self.join(c, a.hh)
                c.homes.append((a.hh.unit, y, 'taken_in'))
                c.note(y, 'raised_by', o=a.n)
                a.note(y, 'took_in', o=c.n)
            else:
                self.leave(c)
                c.here, c.out = False, (y, 'elsewhere', 'home')

    def siblings(self, p):
        out = {}
        for k in (p.mo, p.fa):
            if k >= 0:
                for c in self.P[k].kids:
                    if c != p.n:
                        out[c] = self.P[c]
        return list(out.values())

    # ------------------------------------------------------------------------------------------------ what the papers wrote about
    def affair(self, y, kind, who, **k):
        n = len(self.affairs)
        self.affairs.append(dict(y=y, kind=kind, who=[p.n for p in who], **k))
        for p in who:
            p.note(y, kind, a=n)
        return n

    def history(self, y):
        r, P = self.r, self.alive
        men = [p for p in P if p.sex == 'm' and not p.died]
        if y in (1914, 1915, 1916, 1917, 1918):
            for p in men:
                if 18 <= p.age(y) <= 41 and r.random() < .16 and not any(e[1] == 'war1' for e in p.ev) and p.job is None or 18 <= p.age(y) <= 38 and r.random() < .11 and not any(e[1] == 'war1' for e in p.ev):
                    p.note(y, 'war1', at=r.choice(('the Somme', 'Ypres', 'Gallipoli', 'Salonika', 'Mesopotamia', 'the North Sea', 'Arras')))
                    self.quit(p, y, 'war')
                    if r.random() < .14:
                        self.die(p, y+(y < 1918 and r.random() < .5), 'war1')
        if y in (1939, 1940, 1941, 1942, 1943, 1944):
            for p in men:
                if 18 <= p.age(y) <= 40 and r.random() < .17 and not any(e[1] == 'war2' for e in p.ev):
                    at = r.choice(('North Africa', 'Italy', 'Normandy', 'Burma', 'the Atlantic convoys', 'the Arctic convoys', 'Greece', 'Malta', 'Singapore', 'a bomber station in Lincolnshire', 'the Orkneys'))
                    p.note(y, 'war2', at=at, pow=at in ('Singapore',) or at in ('Greece', 'North Africa') and r.random() < .3)
                    self.quit(p, y, 'war')
                    if r.random() < .055:
                        self.die(p, min(1945, y+r.randrange(3)), 'war2')
            for p in P:
                if p.sex == 'f' and 18 <= p.age(y) <= 30 and self.mate(p) is None and r.random() < .1 and not any(e[1] == 'war_f' for e in p.ev):
                    p.note(y, 'war_f', at=r.choice(('Land Army', 'ATS', 'WRNS', 'WAAF', 'munitions', 'the buses', 'the yard')))
        if y == 1939:
            kids = [p for p in P if 5 <= p.age(y) <= 13 and not p.died]
            for p in kids:
                if r.random() < .55:
                    p.note(1939, 'evac', at=r.choice(VILLAGES[1:]+['a farm in Dorset', 'a vicarage in Devon', 'a miner\'s house in Wales']), y1=r.choice((1939, 1940, 1942, 1944, 1945)))
        if y == 1941:
            streets = {}
            for h in self.H:
                if h.who and h.unit is not None and self.U[h.unit][5][0] == 'h':
                    st = self.plan['homes'][self.U[h.unit][5][1]][3]
                    streets.setdefault(st, []).append(h)
            hit = r.sample([s for s in sorted(streets) if len(streets[s]) > 8], 9)
            self.bombed = hit
            for st in hit:
                for h in r.sample(streets[st], max(3, len(streets[st])//4)):
                    for p in list(h.who):
                        if r.random() < .16:
                            self.die(p, 1941, 'raid')
                        elif not p.died:
                            p.note(1941, 'bombed', st=st)
                    if h.who:
                        self.vacate(h)
        if y == 1978:
            crew = [p for p in men if p.job and p.job[0] == 'fish' and p.job[1] in ('skipper', 'deckhand') and 18 < p.age(y) < 57]
            crew = r.sample(crew, min(4, len(crew)))
            for p in crew:
                self.die(p, 1978, 'good_intent')
            self.lost_boat = [p.n for p in crew]
        if y in (1911, 1912, 1926, 1945, 1955, 1966, 1972, 1984):
            who = {1911: ('port', 'sea'), 1912: ('port',), 1926: ('port', 'rail', 'buses', 'courier', 'electric', 'gas', 'straker'), 1945: ('port',), 1955: ('port', 'rail'), 1966: ('sea', 'nightstar'), 1972: ('port',), 1984: ('port', 'electric')}[y]
            out = [p for p in P if p.job and p.job[0] in who and not p.died]
            if out:
                n = len(self.affairs)
                self.affairs.append(dict(y=y, kind='strike', who=[p.n for p in out], at=who))
                for p in out:
                    p.note(y, 'strike', a=n, scab=r.random() < .04)
        if y == 1947 or y == 1963:
            for p in P:
                if 7 <= p.age(y) <= 15 and r.random() < .12:
                    p.note(y, 'freeze')
        if y == 1952:
            for p in P:
                if (p.job and p.job[1] == 'tram_driver') or (6 <= p.age(y) <= 12 and r.random() < .1):
                    p.note(1952, 'last_tram')
        if y == 1953:
            for p in P:
                if 5 <= p.age(y) <= 12 and r.random() < .12:
                    p.note(1953, 'coronation')
        if y == 1960:
            for h in self.H:
                if h.who and h.unit is not None and self.U[h.unit][5][0] == 'h':
                    st = self.plan['streets'][self.plan['homes'][self.U[h.unit][5][1]][3]][0]
                    if st in ('Bankside', 'Seaview Road', 'Marine Street', 'Ferry Road', 'Mill Lane', 'Primrose Road', 'Embankment', 'Tanners Hill'):
                        for p in h.who:
                            if p.age(y) > 4:
                                p.note(1960, 'flood')
        if y == 1977:
            for p in P:
                if 4 <= p.age(y) <= 11 and r.random() < .12:
                    p.note(1977, 'jubilee')
        if y == 1987:
            for h in self.H:
                if h.who and h.unit is not None and r.random() < .07:
                    for p in h.who:
                        if p.age(y) > 5:
                            p.note(1987, 'storm')
        # National service
        if 1949 <= y <= 1960:
            for p in men:
                if p.age(y) in (18, 19, 20, 21) and p.org in ('british', 'scottish', 'welsh', 'irish', 'maltese', 'yemeni', 'chinese_sea', 'nordic', 'jewish', 'italian') and not any(e[1] == 'ns' for e in p.ev) and r.random() < .42:
                    if p.job and p.job[1] in ('seaman', 'deckhand', 'fireman_loco'):
                        continue
                    p.note(y, 'ns', at=r.choice(('Catterick', 'Germany', 'Germany', 'Cyprus', 'Malaya', 'Suez', 'Kenya', 'Aldershot', 'Korea' if y < 1953 else 'Hong Kong', 'Aden', 'Christmas Island' if y > 1956 else 'Trieste')))

    # ------------------------------------------------------------------------------------------------ school
    def leaving_school(self, y):
        r = self.r
        end = int(interp(LEAVING, y))
        for p in self.alive:
            a = p.age(y)
            if a < 5 or a > 21 or p.died:
                continue
            if a == 5 and p.hh is not None and p.hh.unit is not None:
                p.sch.append((self.school(p, y, 5), y, 0))
            elif a == 11 and y > 1944:
                key = self.school(p, y, 11)
                if y < 1974:
                    ok = p.wit+.05*p.status+r.gauss(0, .12) > .82
                    p.note(y, 'eleven', ok=ok)
                    key = 'minster_school' if ok else ('alder' if y < 1968 or r.random() < .5 else 'kingsway')
                elif p.status > 3.6 and r.random() < .5:
                    key = 'minster_school'
                if p.sch:
                    p.sch[-1] = p.sch[-1][:2]+(y,)
                p.sch.append((key, y, 0))
            elif a == 11 and y <= 1944 and p.sch and p.wit > .78 and p.status > 1.6 and r.random() < .35:
                p.sch[-1] = p.sch[-1][:2]+(y,)
                p.sch.append(('minster_school', y, 0))
                p.note(y, 'scholarship')
            if end <= a <= 21 and p.sch and not p.sch[-1][2]:
                key = p.sch[-1][0]
                stay = 0.
                if a < 18:
                    grammar = key == 'minster_school'
                    stay = (.75 if grammar and a < 16 else .4 if grammar else .02) if y < 1960 else (.95 if grammar else .1 if a < 16 else .1) if y < 1973 else (.8 if grammar else .22+.02*max(0, y-1980))
                    stay *= .5+p.wit
                    if a >= 17:
                        stay = .95 if stay > 0 and a == 17 else 0
                    if a == 16 and stay > r.random():
                        stay = 1
                if a < 18 and r.random() < stay:
                    p.edu = max(p.edu, 1 if a < 16 else 1)
                    continue
                p.sch[-1] = p.sch[-1][:2]+(y,)
                p.edu = max(p.edu, 2 if a >= 18 else 1 if a >= 16 and p.wit > .45 or key == 'minster_school' else 0)
                if a >= 18:
                    share = interp({1905: .1, 1938: .15, 1950: .25, 1965: .4, 1985: .45, 1997: .55}, y)*(.6+.6*p.wit)
                    if p.wit > .55 and r.random() < share:
                        p.edu = 3
                        p.note(y, 'university', at=r.choice(('London', 'Leeds', 'Bristol', 'Manchester', 'Hull', 'Cardiff', 'Leicester', 'Exeter', 'Sheffield', 'Norwich' if y > 1963 else 'Reading')), y1=y+3)
                        self.go(p, y, 'studies', p.ev[-1][2]['at'])
                        if r.random() < .5 and y+3 < NOW:
                            self.due.setdefault(y+3, []).append(p)
                        continue
                p.note(y, 'left_school', age=a)

    def school(self, p, y, a):
        u = self.U[p.hh.unit] if p.hh is not None and p.hh.unit is not None else None
        x, z = (u[6], u[7]) if u else (200, 250)
        best = None
        for key, h in HOUSES.items():
            if 'ages' in h and h['ages'][0] == (5 if a < 11 else 11) and min(h['heads']) <= y and not (a >= 11 and h.get('grammar')):
                e = self.E[key]
                d = math.dist((x, z), (e.x, e.z))
                if best is None or d < best[0]:
                    best = d, key
        return best[1] if best else 'provost'

    # ------------------------------------------------------------------------------------------------ love
    def weddings(self, y):
        r = self.r
        girls, boys = [], []
        rate = interp({1905: .11, 1920: .13, 1935: .12, 1941: .15, 1950: .19, 1968: .19, 1980: .11, 1997: .08}, y)*self.part
        for p in self.alive:
            if p.died or not p.here:
                continue
            a = p.age(y)
            if a < (17 if y < 1950 else 18) or a > 72 or self.mate(p) is not None or p.sch and not p.sch[-1][2]:
                continue
            if p.sex == 'f':
                q = rate*math.exp(-((a-(23 if y < 1975 else 26))/6.)**2/2) if a > 22 else rate*(.25 if a < 19 else .7)
                if a > 35:
                    q = rate*.12
                if r.random() < q:
                    girls.append(p)
            boys.append(p) if p.sex == 'm' and a > 18 else None
        r.shuffle(girls)
        gone = set()
        for w in girls:
            if self.mate(w) is not None:
                continue
            a = w.age(y)
            kin = {s.n for s in self.siblings(w)}
            some = r.sample(boys, min(34, len(boys))) if boys else []
            near = [m for m in some if m.n not in gone and m.n not in kin and m.fa != w.fa or w.fa < 0 and m.n not in gone]
            best = None
            for m in near:
                if m.n in kin or m.n == w.fa or self.mate(m) is not None or m.died or w.n in m.kids:
                    continue
                c = abs(m.age(y)-a-2.2)*.34+abs(m.status-w.status)*.8+(0 if m.org == w.org else 1.1 if y > 1960 or m.org in ('british', 'irish', 'scottish', 'welsh') and w.org in ('british', 'irish', 'scottish', 'welsh') else 2.6)+r.random()*1.4
                if FAITH.get(w.org) in ('muslim', 'sikh', 'hindu') and m.org != w.org:
                    c += 4 if y < 1985 else 2.2
                if FAITH.get(m.org) in ('muslim', 'sikh', 'hindu') and m.org != w.org:
                    c += 3 if y < 1985 else 1.6
                if m.job and w.job and m.job[0] == w.job[0]:
                    c -= 1.4
                if best is None or c < best[0]:
                    best = c, m
            if best is None or best[0] > 4.4 or r.random() < .2:
                # somebody from outside
                org = w.org if r.random() < (.95 if FAITH.get(w.org) in ('muslim', 'sikh', 'hindu') else .55) else 'british'
                m = self.person('m', y-max(19, a+r.randrange(-1, 6)), org)
                m.status = self.purse(m, w.status+r.gauss(0, .4))
                m.edu = 1 if m.wit > .55 else 0
                m.came = (y, 'marriage', r.choice(VILLAGES+['London', 'Portsmouth', 'Hull', 'Norwich', 'Bristol']) if org in ('british', 'scottish', 'welsh') else org)
                m.note(y, 'came', why='marriage', frm=m.came[2])
                how = 'marriage' if FAITH.get(w.org) in ('muslim', 'sikh', 'hindu') else self.met(m, w, y, True)
            else:
                m = best[1]
                how = self.met(m, w, y)
            gone.add(m.n)
            again = bool(w.mates or m.mates)
            living = y > 1974 and FAITH.get(w.org) not in ('muslim', 'sikh', 'hindu') and FAITH.get(m.org) not in ('muslim', 'sikh', 'hindu') and r.random() < interp({1975: .1, 1985: .35, 1997: .62}, y)
            self.marry(m, w, y, how, quiet=living)
            if living:
                m.mates[-1][3] = w.mates[-1][3] = 'c'
                w.s, w.maid = (w.maid or w.s), ''
                m.note(y, 'together', o=w.n, how=how)
                w.note(y, 'together', o=m.n, how=how)
            # under whose roof?
            h = House(len(self.H))
            keep = w.hh if again and w.hh is not None and self.head(w.hh) is w else m.hh if again and m.hh is not None and self.head(m.hh) is m else None
            if keep is not None:
                self.join(m, keep)
                self.join(w, keep)
                for k in w.kids+m.kids:
                    c = self.P[k]
                    if c.here and not c.died and c.age(y) < 16 and c.hh is not keep and (c.mo == w.n or c.hh is None):
                        self.join(c, keep)
                continue
            self.H.append(h)
            pts = [(self.U[q.hh.unit][6], self.U[q.hh.unit][7]) for q in (w, m) if q.hh is not None and q.hh.unit is not None]
            kids = [self.P[k] for k in w.kids if self.P[k].here and not self.P[k].died and self.P[k].age(y) < 16 and self.P[k].hh is w.hh]
            old = (w.hh, m.hh)
            for q in [m, w]+kids:
                self.join(q, h)
            if not self.find_home(h, y, near=pts, why='wed'):
                roof = next((q for q in old if q is not None and q.who and q.unit is not None), None)
                if roof is None:
                    self.move_away(h, y, 'no_home')
                    continue
                for q in list(h.who):
                    self.join(q, roof)
                    q.homes.append((roof.unit, y, 'with_parents'))

    def head(self, h):
        """Whose name is on the rent book."""
        y = self.year
        adults = [p for p in h.who if p.age(y) >= 18] or h.who
        kids = {p.n for p in adults}
        tops = [p for p in adults if p.mo not in kids and p.fa not in kids] or adults
        return max(tops, key=lambda p: (p.job is not None, -abs(p.age(y)-48)))

    def met(self, m, w, y, out=False):
        r = self.r
        if not out:
            if m.job and w.job and m.job[0] == w.job[0]:
                return 'work'
            if m.sch and w.sch and m.sch[-1][0] == w.sch[-1][0] and abs(m.born-w.born) < 3 and r.random() < .5:
                return 'school'
            if m.hh and w.hh and m.hh.unit is not None and w.hh.unit is not None:
                a, b = self.U[m.hh.unit], self.U[w.hh.unit]
                if math.dist(a[6:8], b[6:8]) < 16:
                    return 'street'
        if m.faith and m.faith == w.faith and r.random() < .22:
            return 'church'
        pool = [('pavilion', 1905, 1966, 5), ('sovereign', 1936, 1975, 3), ('tram', 1905, 1952, 1.5), ('pier', 1905, 1997, 1.5), ('raid', 1940, 1943, 3), ('coffee_bar', 1956, 1966, 3), ('palais', 1960, 1980, 3), ('pub', 1955, 1997, 4), ('bus', 1953, 1997, 1),
                ('friends', 1905, 1997, 3), ('warehouse9', 1988, 1997, 3), ('football', 1920, 1997, 1), ('library', 1905, 1997, .7), ('rain', 1905, 1997, .8), ('advert', 1980, 1997, .7), ('hospital', 1930, 1997, .6), ('evening_class', 1950, 1997, .8), ('wedding', 1905, 1997, 1.2)]
        pool = [(k, w_) for k, a, b, w_ in pool if a <= y <= b]
        return r.choices([k for k, _ in pool], [q for _, q in pool])[0]

    def partings(self, y):
        r = self.r
        q = interp(DIVORCE, y)*self.part
        if not q:
            return
        for w in self.alive:
            m = self.mate(w) if w.sex == 'f' and not w.died else None
            if m is None or m.died or not m.here:
                continue
            since = y-w.mates[-1][1]
            free = 1.8 if w.mates[-1][3] == 'c' else 1.
            if 1 < since < 28 and r.random() < q*free*(1.3 if since < 12 else .7)*(.25 if FAITH.get(w.org) in ('muslim', 'sikh', 'hindu') else 1):
                why = r.choice(('drink', 'grew_apart', 'grew_apart', 'somebody', 'somebody', 'money', 'nights', 'temper'))
                kind = 'v' if w.mates[-1][3] == 'm' else 's'
                for a, b in ((w, m), (m, w)):
                    a.mates[-1][2], a.mates[-1][4] = y, kind
                    a.note(y, 'parted', o=b.n, why=why, wed=kind == 'v')
                for k in w.kids:
                    c = self.P[k]
                    if not c.died and 4 < c.age(y) < 18:
                        c.note(y, 'parents_parted')
                # he goes, as a rule
                h = House(len(self.H))
                self.H.append(h)
                goes = m if r.random() < .82 else w
                self.join(goes, h)
                if not self.find_home(h, y, kinds=('flat', 'tower', 'over', 'boat', 'mission'), why='parted'):
                    self.move_away(h, y, 'parted')

    # ------------------------------------------------------------------------------------------------ work
    def quit(self, p, y, why):
        if p.job is None:
            return
        key, title, since = p.job
        e = self.E[key]
        e.staff.pop(p.n, None)
        if e.owner == p.n:
            e.owner = None
        p.jobs.append((key, title, since, y, why))
        p.job = None

    def hire(self, p, key, title, y, by=None):
        if p.job is not None:
            self.quit(p, y, 'better')
        e = self.E[key]
        e.staff[p.n] = title
        p.job = (key, title, y)
        t = TITLES[title]
        p.status = self.purse(p, p.status*.55+t['pay']*.45+self.r.gauss(0, .12))
        if by is not None:
            p.note(y, 'spoke_for', o=by, e=key)
        if title in ('landlord', 'shopkeeper') and e.owner is None:
            e.owner = p.n

    def wants(self, p, y):
        """Does this one look for work this year?"""
        a = p.age(y)
        end = int(interp(LEAVING, y))
        if a < end or (p.sch and not p.sch[-1][2]):
            return False
        if p.sex == 'm':
            return a < 65 or (y < 1948 and a < 71)
        if a >= 60 and y >= 1940 or a >= 68:
            return False
        if self.mate(p) is None and not any(self.P[k].age(y) < 5 and not self.P[k].died for k in p.kids):
            return a < 60 or y < 1940
        share = interp(WIVES, y)
        small = [k for k in p.kids if not self.P[k].died and self.P[k].age(y) < 5]
        young = [k for k in p.kids if not self.P[k].died and self.P[k].age(y) < 12]
        if small:
            share *= .22 if y < 1970 else .5 if y < 1988 else .68
        elif young:
            share *= .75
        if FAITH.get(p.org) in ('muslim',) and p.gen < 2:
            share *= .3
        return ((p.n*2654435761 & 0xffffffff)/4294967296.) < share

    def work(self, y):
        r = self.r
        E = self.E
        folk = [p for p in self.alive if p.here and not p.died]
        # Who stops
        for p in folk:
            if p.job is None:
                continue
            a = p.age(y)
            key, title, since = p.job
            t = TITLES[title]
            if not self.wants(p, y):
                own = title in ('landlord', 'shopkeeper', 'stall', 'scrap')
                if a >= 60 and own and a < 71 and r.random() < .6:
                    continue
                self.quit(p, y, 'retired' if a >= 58 else 'home')
                if a >= 58 and y-since > 8:
                    p.note(y, 'retired', e=key, t=title, n=y-since)
            elif y >= t['b']:
                self.quit(p, y, 'trade_gone')
                p.note(y, 'trade_gone', t=title)
            elif y > 1985 and a >= 55 and t['look'] in ('docker', 'builder') and r.random() < .05*self.part:
                self.quit(p, y, 'ill')
                p.note(y, 'worn_out', t=title)
            elif r.random() < (.15 if a < 23 else .075 if a < 35 else .03 if a < 50 else .012)*self.part*(1 if title not in ('landlord', 'shopkeeper') else .35):
                self.quit(p, y, 'change')
        # What there is to do
        supply = sum(1 for p in folk if self.wants(p, y))
        idle = interp(OUT_OF_WORK, y)
        raw = {}
        for key, e in E.items():
            raw[key] = interp(e.heads, y) if e.open <= y < e.shut else 0
        scale = supply*(1-idle)/max(1, sum(raw.values()))
        self.scale = scale
        for key, e in E.items():
            n = raw[key]
            if e.kind == 'house' or e.kind == 'none':
                n = n*(scale if y < 1990 else 1+(scale-1)*.9)
            elif e.kind == 'small':
                n = n*min(1.25, max(.6, scale))
            goal = max(0, int(round(n))) if raw[key] else 0
            if y >= 1990 and key in self.seats:
                goal = max(0, goal-self.seats[key])
            over = len(e.staff)-goal
            if (over > max(1, .02*goal) or over > 0 and y >= 1990 and key in self.seats) and not e.kind == 'shop':
                shed = over/max(1, len(e.staff))
                staff = sorted(e.staff, key=lambda n_: (self.P[n_].job[2]*(1 if self.P[n_].age(y) < 55 else .985), n_), reverse=True)
                gone = [self.P[n_] for n_ in staff[:over]]
                big = shed > .09 and over >= 6
                if big or goal == 0:
                    a = len(self.affairs)
                    self.affairs.append(dict(y=y, kind='shut' if goal == 0 else 'laid_off', who=[p.n for p in gone], e=key))
                    for p in gone:
                        p.note(y, 'shut' if goal == 0 else 'laid_off', a=a, e=key, t=p.job[1], n=y-p.job[2])
                for p in gone:
                    self.quit(p, y, 'laid_off')
            e.want = goal-len(e.staff)
        # The queue
        seekers = [p for p in folk if p.job is None and self.wants(p, y)]
        r.shuffle(seekers)
        by_field = {}
        for p in seekers:
            for j in p.jobs[-3:]:
                by_field.setdefault(TITLES[j[1]]['field'], []).append(p)
        young = [p for p in seekers if p.age(y) < 24]
        # Shops first look for an owner, and the son is asked first.
        jobs = []
        for key, e in E.items():
            if e.kind == 'shop' and e.open <= y:
                have = {}
                for t in e.staff.values():
                    have[t] = have.get(t, 0)+1
                for t, n in e.titles:
                    if t in ('assistant', 'waiter', 'barmaid', 'kitchen') and y > 1948 and n > 1:
                        n -= r.random() < .25
                    for _ in range(int(n)-have.get(t, 0)):
                        jobs.append((0 if t in ('shopkeeper', 'landlord') else 2, r.random(), key, t))
            elif e.want > 0:
                have = {}
                for t in e.staff.values():
                    have[t] = have.get(t, 0)+1
                full = [(t, w) for t, w in e.titles if TITLES[t]['a'] <= y < TITLES[t]['b']]
                if not full:
                    continue
                total = sum(w for _, w in full)
                goal = len(e.staff)+e.want
                need = sorted(((goal*w/total-have.get(t, 0), t) for t, w in full), reverse=True)
                got = 0
                for d, t in need:
                    for _ in range(max(0, int(round(d)))):
                        if got < e.want:
                            jobs.append((1, r.random(), key, t))
                            got += 1
                while got < e.want:
                    jobs.append((1, r.random(), key, need[0][1]))
                    got += 1
        jobs.sort()
        for _, _, key, title in jobs:
            e, t = E[key], TITLES[title]
            f = interp({1940: t['f'][0], 1970: t['f'][1], 1993: t['f'][2]}, y)
            pool = by_field.get(t['field'], [])
            some = (r.sample(pool, 8) if len(pool) > 8 else list(pool))
            some += r.sample(seekers, min(24, len(seekers)))
            if title in ('shopkeeper', 'landlord'):
                last = getattr(self, 'owners', {}).get(key)
                if last is not None:
                    some += [self.P[k] for k in self.P[last].kids if self.P[k].here and not self.P[k].died and 21 <= self.P[k].age(y) < 55]
                    w = self.P[last].mates[-1][0] if self.P[last].mates else -1
                    if w >= 0 and self.P[w].here and not self.P[w].died and self.P[w].age(y) < 66:
                        some.append(self.P[w])
                some += [self.P[k] for k in e.staff if self.P[k].age(y) > 26]
            else:
                last = None
            woman = r.random() < f
            best = None
            for p in some:
                if p.died or not p.here or (p.job is not None and (title not in ('shopkeeper', 'landlord') or p.job[1] in ('shopkeeper', 'landlord', 'exec_kr'))):
                    continue
                a = p.age(y)
                if a < LEAST.get(title, 14):
                    continue
                c = r.random()*1.3+(1.5 if p.job is not None and p.job[0] != key else 0)
                if (p.sex == 'f') != woman:
                    c += 4 if f in (0, 1) or f < .03 or f > .97 else 1.1
                if p.sex == 'm' and f == 1 or title in ('shopkeeper', 'landlord', 'stall', 'scrap', 'taxi', 'driving_i') and a < 20:
                    continue
                gap = t['edu']-p.edu
                c += 2.6*gap if gap > 0 else -.35*gap
                if gap > 1:
                    continue
                exp = sum(j[3]-j[2]+1 for j in p.jobs if TITLES[j[1]]['field'] == t['field'])
                c -= min(2.6, .32*exp)
                if t['edu'] >= 2 and not exp and a > 40:
                    c += 1.5
                if title in ('shopkeeper', 'landlord', 'skipper', 'foreman_yard', 'sister', 'sergeant', 'head', 'manager', 'bank_manager', 'manager_shop', 'team_lead', 'stall', 'warden_h', 'scrap', 'councillor', 'taxi'):
                    c += 2.5 if a < 27 else 0
                    c -= .5 if a > 33 else 0
                if title == 'head' and (exp < 9):
                    c += 3
                if title == 'councillor' and a < 33:
                    c += 4
                if title == 'footballer':
                    c += 0 if 17 <= a <= 32 and p.sex == 'm' else 9
                if t['pay'] >= 4 and p.status < 2:
                    c += .5
                c += .25*abs(t['pay']-p.status)
                if t['look'] in ('docker', 'builder') and a > 52 and not exp:
                    c += 2
                if t['look'] in ('docker', 'builder') and any(j[4] == 'ill' for j in p.jobs):
                    continue
                if e.trade in ('curry',) and p.org not in ('sylheti', 'mirpuri', 'punjabi') and title in ('shopkeeper', 'chef', 'waiter'):
                    c += 3
                if e.trade in ('curry', 'chinese') and p.org in {'curry': ('sylheti', 'mirpuri'), 'chinese': ('hongkong', 'vietnamese')}[e.trade]:
                    c -= 3
                if e.trade in ('chinese',) and p.org not in ('hongkong', 'chinese_sea', 'vietnamese'):
                    c += 3
                if title == 'exec_kr' and p.org != 'korean' or title == 'imam' and p.faith != 'muslim' or title == 'granthi' and p.faith != 'sikh' or title in ('clergy',) and p.faith in ('muslim', 'sikh', 'hindu', ''):
                    c += 30
                if p.came and p.came[1] in _REASON_JOBS and title in _REASON_JOBS[p.came[1]] and not p.jobs:
                    c -= 2
                if e.x and p.hh is not None and p.hh.unit is not None:
                    c += .019*math.dist((e.x, e.z), self.U[p.hh.unit][6:8])
                kin = None
                for k in (p.fa, p.mo):
                    if k >= 0 and k in e.staff:
                        kin = k
                        c -= 1.1
                if last is not None and (p.fa == last or p.mo == last or p.n == (self.P[last].mates[-1][0] if self.P[last].mates else -1)):
                    c -= 5
                if best is None or c < best[0]:
                    best = c, p, kin
            if best is None or best[0] > (5.5 if t['edu'] >= 2 or title in ('footballer', 'imam', 'granthi', 'clergy', 'exec_kr') or e.trade in ('curry', 'chinese') else 7.5):
                if t['edu'] >= 2 or title in ('exec_kr', 'imam', 'granthi', 'clergy', 'landlord', 'shopkeeper', 'chef', 'footballer', 'pilot', 'skipper'):
                    self.newcomer(y, key, title)
                continue
            _, p, kin = best
            if last is not None and (p.fa == last or p.mo == last):
                p.note(y, 'took_over', o=last, e=key)
            elif title in ('shopkeeper', 'landlord') and e.kind == 'shop':
                p.note(y, 'own_shop', e=key)
                kin = None
            if p in seekers:
                seekers.remove(p)
            self.hire(p, key, title, y, kin if kin is not None and r.random() < .5 and p.age(y) < 26 else None)
            if title in ('shopkeeper', 'landlord'):
                self.owners = getattr(self, 'owners', {})
                self.owners[key] = p.n
        for p in seekers:
            if p.jobs and p.jobs[-1][3] <= y-2 and p.sex == 'm' and 25 < p.age(y) < 60 and not any(ev[1] == 'long_idle' and ev[0] > y-12 for ev in p.ev[-4:]):
                p.note(y, 'long_idle')

    def newcomer(self, y, key, title):
        """Somebody sent for from outside: a doctor, a publican, a goalkeeper."""
        r, t = self.r, TITLES[title]
        e = self.E[key]
        f = interp({1940: t['f'][0], 1970: t['f'][1], 1993: t['f'][2]}, y)
        sex = 'f' if r.random() < f else 'm'
        org = 'british'
        if title == 'exec_kr':
            org = 'korean'
        elif title in ('imam',):
            org = r.choice(('mirpuri', 'sylheti'))
        elif title == 'granthi':
            org = 'punjabi'
        elif e.trade == 'curry':
            org = 'sylheti'
        elif e.trade == 'chinese':
            org = 'hongkong'
        elif title in ('doctor', 'gp', 'nurse', 'midwife') and y > 1962:
            org = r.choices(('british', 'irish', 'gujarati', 'nigerian', 'filipino', 'ghanaian', 'iranian', 'mirpuri', 'jamaican', 'islands'), (62, 9, 8, 4, 4 if y > 1974 else 0, 3, 3 if y > 1979 else 0, 4, 2, 2))[0]
        a = r.randrange(18, 30) if title == 'footballer' else r.randrange(25, 48)
        p = self.person(sex, y-a, org)
        p.edu = max(t['edu'], p.edu)
        p.wit = max(p.wit, .5+.1*t['edu'])
        p.status = t['pay']
        p.came = (y, 'post', r.choice(['London', 'Bristol', 'Birmingham', 'Leeds', 'Norwich', 'Plymouth', 'Liverpool', 'Glasgow', 'Hull', 'Swansea']) if org in ('british',) else org)
        p.note(y, 'came', why='post', frm=p.came[2])
        who = [p]
        if a > 27 and r.random() < .55 and title != 'clergy' or title == 'exec_kr' and r.random() < .7:
            m = self.person('f' if sex == 'm' else 'm', y-a+r.randrange(-1, 5), org)
            m.status = p.status*.8
            m.came = (y, 'with', p.came[2])
            m.note(y, 'came', why='with', frm=p.came[2])
            self.marry(p, m, y-r.randrange(1, max(2, min(12, a-20))), 'before', quiet=True)
            who.append(m)
            w = p if p.sex == 'f' else m
            for q in range(1, 9):
                if 19 < w.age(y-q) < 41 and r.random() < .22:
                    c = self.child(w, m if p is w else p, y-q, quiet=True)
                    c.came = (y, 'with', p.came[2])
                    who.append(c)
                    if c.age(y) >= 5:
                        c.sch.append(('', y-c.age(y)+5, 0))
        h = self.house(who, y)
        kinds = {'landlord': ('pub',), 'shopkeeper': ('over', 'flat', 'house')}.get(title)
        if title == 'landlord' or title == 'shopkeeper':
            own = [i for i in self.free.get('pub' if title == 'landlord' else 'over', ()) if self.U[i][5] == ('o', e.prem, 0)]
            if own:
                self.settle(h, own[0], y, 'shop')
        if h.unit is None and not self.find_home(h, y, near=[(e.x, e.z)], why='came') and not self.find_home(h, y, kinds, why='came'):
            for q in who:
                q.here, q.out = False, (y, 'elsewhere', 'no_home')
                self.leave(q)
            return
        self.hire(p, key, title, y)
        if title in ('shopkeeper', 'landlord'):
            self.owners = getattr(self, 'owners', {})
            self.owners[key] = p.n
            p.note(y, 'own_shop', e=key)

    # ------------------------------------------------------------------------------------------------ doors
    def homes(self, y):
        r = self.r
        live = [h for h in self.H if h.who]
        # The lanes come down.
        for h in live:
            if h.unit is not None and self.U[h.unit][4] <= y:
                c = self.U[h.unit][5][1]
                for p in h.who:
                    if p.age(y) > 3:
                        p.note(y, 'cleared', st=VANISHED[c])
                self.vacate(h)
                self.find_home(h, y, kinds=('tower', 'flat', 'house'), why='cleared')
        for h in live:
            if h.unit is None and h.who:
                if not self.find_home(h, y, why='found'):
                    self.shelter(h, y)
        # Publicans live over the bar, and shopkeepers often do.
        for h in live:
            for p in list(h.who):
                if p.job and p.job[1] in ('landlord', 'shopkeeper') and h.unit is not None and self.U[h.unit][5][0] != 'o':
                    e = self.E[p.job[0]]
                    own = [i for i in self.free.get('pub' if p.job[1] == 'landlord' else 'over', ()) if self.U[i][5] == ('o', e.prem, 0)]
                    if own and (p.job[1] == 'landlord' or r.random() < .12):
                        self.settle(h, own[0], y, 'shop')
            if h.unit is not None and h.who and self.U[h.unit][0] == 'pub' and not any(p.job and p.job[1] == 'landlord' and ('o', self.E[p.job[0]].prem, 0) == self.U[h.unit][5] for p in h.who):
                self.vacate(h)
                if not self.find_home(h, y, why='left_pub'):
                    self.shelter(h, y)
        for h in live:
            if not h.who or h.unit is None:
                continue
            u = self.U[h.unit]
            head = self.head(h)
            n = len(h.who)
            t = r.random()
            purse = max(p.status for p in h.who)
            if y-h.since < 3:
                continue
            crowd = n-u[2]
            if crowd > 0 and t < .10+.06*crowd:
                self.find_home(h, y, kinds=('house', 'semi', 'tower'), why='bigger')
            elif purse > u[1]+1. and t < .10 and u[0] not in ('pub',):
                if y >= 1925 and self.find_home(h, y, kinds=('semi', 'house') if n > 2 or y < 1988 else ('semi', 'house', 'loft', 'flat'), why='better'):
                    if y > 1955 and self.U[h.unit][0] in ('semi', 'house'):
                        for p in h.who:
                            if p is head or self.mate(head) is p:
                                p.note(y, 'bought', u=h.unit)
            elif purse < u[1]-1.4 and t < .08 and u[0] not in ('pub', 'over'):
                if y in (1991, 1992, 1993) and u[0] in ('semi', 'house'):
                    for p in h.who:
                        if p.age(y) > 8:
                            p.note(y, 'repossessed', u=h.unit)
                self.find_home(h, y, kinds=('flat', 'tower', 'house'), why='cheaper')
            elif u[0] == 'loft' and n > 2 and t < .3:
                self.find_home(h, y, kinds=('semi', 'house'), why='bigger')
            elif t < .02:
                self.find_home(h, y, why='change')
            # the old
            if n == 1 and head.age(y) > 78 and t > .93:
                kid = [self.P[k] for k in head.kids if self.P[k].here and not self.P[k].died and self.P[k].hh is not None and self.P[k].hh.unit is not None and self.P[k].hh.unit >= 0]
                if kid and r.random() < .5:
                    k = r.choice(kid)
                    self.join(head, k.hh)
                    head.homes.append((k.hh.unit, y, 'with_child'))
                    head.note(y, 'moved_in_with', o=k.n)
                    k.note(y, 'took_in', o=head.n)
                elif y >= 1966 and self.find_home(h, y, kinds=('care',), why='care'):
                    head.note(y, 'care')
        # Leaving the nest
        leave_q = interp({1905: .03, 1950: .03, 1970: .07, 1985: .09, 1997: .085}, y)*self.part
        for p in self.alive:
            if p.died or not p.here or p.hh is None or self.mate(p) is not None:
                continue
            a = p.age(y)
            if 18 <= a <= 40 and (p.mo >= 0 and self.P[p.mo].hh is p.hh or p.fa >= 0 and self.P[p.fa].hh is p.hh) and r.random() < leave_q*(1.5 if p.job else .5)*(.3 if FAITH.get(p.org) in ('muslim', 'sikh', 'hindu') else 1):
                kids = [self.P[k] for k in p.kids if self.P[k].hh is p.hh and self.P[k].age(y) < 16]
                h = House(len(self.H))
                self.H.append(h)
                old = p.hh
                if not kids and y > 1955 and r.random() < .5:
                    pool = [q for q in self.alive if q is not p and q.here and not q.died and q.hh is not None and q.hh.unit is not None and abs(q.age(y)-a) < 6 and self.mate(q) is None and q.sex == p.sex and
                            len(q.hh.who) < 3 and all(abs(z.age(y)-a) < 8 for z in q.hh.who)]
                    if pool:
                        q = r.choice(pool)
                        self.join(p, q.hh)
                        p.homes.append((q.hh.unit, y, 'share'))
                        p.note(y, 'share', o=q.n)
                        q.note(y, 'share', o=p.n)
                        continue
                for z in [p]+(kids if p.sex == 'f' else []):
                    self.join(z, h)
                if not self.find_home(h, y, kinds=('flat', 'over', 'tower', 'loft', 'boat') if purse_ok(p) else ('flat', 'over', 'tower', 'mission'), why='own'):
                    for z in list(h.who):
                        self.join(z, old)

    def shelter(self, h, y):
        """No door to be had: with family, or away."""
        for p in list(h.who):
            for k in [p.mo, p.fa]+[s.n for s in self.siblings(p)]+p.kids:
                if k >= 0:
                    q = self.P[k]
                    if q.here and not q.died and q.hh is not None and q.hh is not h and q.hh.unit is not None and q.hh.unit >= 0 and len(q.hh.who)+len(h.who) < 11 and q.age(y) >= 18:
                        roof = q.hh
                        for z in list(h.who):
                            self.join(z, roof)
                            z.homes.append((roof.unit, y, 'with_family'))
                        return
        self.move_away(h, y, 'no_home')

    # ------------------------------------------------------------------------------------------------ in and out
    def go(self, p, y, why, where=''):
        self.quit(p, y, 'left')
        p.here = False
        p.out = (y, where or self.r.choice(['London', 'London', 'Southampton', 'Bristol', 'Birmingham', 'Reading', 'Portsmouth', 'Crawley' if y > 1950 else 'Croydon']), why)
        self.leave(p)

    def move_away(self, h, y, why):
        r = self.r
        where = ''
        if 1947 <= y <= 1972 and why in ('work', 'better', '') and r.random() < .3:
            where, why = r.choice((('Australia', 'ten_pound'), ('Canada', 'ten_pound'), ('New Zealand', 'ten_pound'))), 'ten_pound'
            where = where[0]
        elif y < 1930 and r.random() < .25:
            where = r.choice(('Canada', 'Australia', 'South Africa'))
        for p in list(h.who):
            self.go(p, y, why, where)
            where = p.out[1]
            for s in self.siblings(p):
                if s.here and not s.died and s.age(y) > 6 and abs(s.age(y)-p.age(y)) < 9 and where in ('Australia', 'Canada', 'New Zealand', 'South Africa'):
                    s.note(y, 'sib_away', o=p.n)

    def come_and_go(self, y):
        r = self.r
        for p in self.due.pop(y, ()):
            if p.died:
                continue
            roof = next((self.P[k].hh for k in (p.mo, p.fa) if k >= 0 and self.P[k].here and not self.P[k].died and self.P[k].hh is not None and self.P[k].hh.unit is not None), None)
            p.here, p.out = True, None
            if roof is not None:
                self.join(p, roof)
                p.homes.append((roof.unit, y, 'with_parents'))
            else:
                h = self.house([p], y)
                if not self.find_home(h, y, why='back'):
                    self.leave(p)
                    p.here, p.out = False, (y, 'London', 'work')
        live = [h for h in self.H if h.who]
        now = sum(len(h.who) for h in live)
        goal = interp(PEOPLE, y)*self.goal/9000. if y > 1960 else interp(PEOPLE, y)
        if y == NOW:
            goal = self.goal+25
        base = .011*(1 if y < NOW else .2)
        for h in live:
            a = self.head(h).age(y)
            idle = all(p.job is None for p in h.who if 18 < p.age(y) < 60)
            q = base*(1.25 if a < 40 else .7 if a < 60 else .3)*(1.8 if idle and a < 60 else 1)
            if y > 1995 and any(p.job and p.job[1] in ('landlord', 'shopkeeper', 'head', 'exec_kr', 'clergy') for p in h.who):
                continue
            if r.random() < q:
                now -= len(h.who)
                self.move_away(h, y, r.choice(('work', 'work', 'better', 'family')))
        while now > goal+30 and y < NOW:
            h = r.choice(live)
            if h.who and self.head(h).age(y) < 45:
                now -= len(h.who)
                self.move_away(h, y, 'work')
        kinds = [q for q in ARRIVALS if q[1] <= y <= q[2]]
        tries = 0
        while now < goal and tries < 900:
            tries += 1
            org, _, _, w, how, why = r.choices(kinds, [q[3] for q in kinds])[0]
            n = self.arrive(org, how, r.choice(why), y)
            now += n
            if n == 0 and r.random() < .15:
                break

    def arrive(self, org, how, why, y):
        r = self.r
        abroad = org not in ('british', 'scottish', 'welsh')
        frm = org if abroad else r.choice(VILLAGES+['London', 'Portsmouth', 'Southampton', 'Hull', 'Grimsby', 'Lowestoft', 'Birmingham', 'Newcastle', 'Plymouth', 'Swindon', 'Norwich']) if org == 'british' else r.choice(('Glasgow', 'Dundee', 'Aberdeen', 'Leith')) if org == 'scottish' else r.choice(('Swansea', 'Cardiff', 'the Rhondda', 'Newport'))
        a = r.randrange(19, 36) if how != 'family' else r.randrange(24, 46)
        if why == 'kindertransport':
            p = self.person(r.choice('mf'), y-r.randrange(6, 16), org)
            p.came = (y, why, frm)
            p.note(y, 'came', why=why, frm=frm)
            host = [h for h in self.H if h.who and h.unit is not None and h.unit >= 0 and self.head(h).age(y) > 30 and self.mate(self.head(h)) is not None]
            h = r.choice(host)
            self.join(p, h)
            p.homes.append((h.unit, y, 'taken_in'))
            p.note(y, 'raised_by', o=self.head(h).n)
            self.head(h).note(y, 'took_in', o=p.n)
            p.sch.append((self.school(p, y, 5), y, 0))
            return 1
        sex = 'm' if how == 'sailor' or r.random() < (.3 if why in ('nursing', 'war_bride') else .49 if how == 'single' else .47) else 'f'
        if why == 'war_bride':
            sex = 'f'
        if why == 'nursing' and sex == 'm':
            why = 'work' if org != 'irish' else 'building'
        p = self.person(sex, y-a, org)
        p.edu = 2 if why in ('nursing', 'studies', 'teaching', 'company') else 1 if p.wit > .55 else 0
        p.status = self.purse(p, r.gauss(1.6 if abroad else 2.4, .6)+(1.6 if why == 'company' else 0))
        p.came = (y, why, frm)
        p.note(y, 'came', why=why, frm=frm)
        who = [p]
        fam = how == 'family' or how == 'any' and r.random() < .55
        if why == 'sent_for':                               # to somebody who is here already
            pool = [q for q in self.P if q.here and not q.died and q.org == org and self.mate(q) is None and 20 <= q.age(y) <= 48 and q.sex != p.sex and q.hh is not None and q.hh.unit is not None]
            if pool:
                q = min(pool, key=lambda q: abs(q.age(y)-a))
                self.marry(q, p, max(q.came[0]-6 if q.came else y-6, max(q.born, p.born)+18), 'before', quiet=True)
                q.note(y, 'sent_for', o=p.n)
                self.join(p, q.hh)
                p.homes.append((q.hh.unit, y, 'sent_for'))
                w, m = (p, q) if p.sex == 'f' else (q, p)
                n = 1
                for t in range(2, 8):
                    if 18 < w.age(y-t) < 40 and r.random() < .22 and q.mates[-1][1] <= y-t:
                        c = self.child(w, m, y-t, quiet=True)
                        c.came = (y, 'with', frm)
                        c.gen = 1
                        c.note(y, 'came', why='with', frm=frm)
                        self.join(c, q.hh)
                        c.homes.append((q.hh.unit, y, 'sent_for'))
                        if c.age(y) >= 5:
                            c.sch.append((self.school(c, y, 5), y, 0))
                        n += 1
                return n
        if fam and a > 21:
            m = self.person('f' if sex == 'm' else 'm', y-a+r.randrange(-1, 5) if sex == 'm' else y-a-r.randrange(0, 5), org)
            m.came = (y, 'with', frm)
            m.note(y, 'came', why='with', frm=frm)
            m.status = p.status
            m.edu = 1 if m.wit > .6 else 0
            since = y-r.randrange(1, max(2, min(14, a-19)))
            self.marry(p, m, since, 'before', quiet=True)
            who.append(m)
            w = p if p.sex == 'f' else m
            d = m if w is p else p
            for t in range(1, y-since+1):
                if 18 < w.age(y-t) < 42 and r.random() < .24:
                    c = self.child(w, d, y-t, quiet=True)
                    c.came = (y, 'with', frm)
                    c.gen = 1 if abroad else 0
                    if c.age(y) > 4:
                        c.note(y, 'came', why='with', frm=frm)
                    who.append(c)
            if r.random() < .07:
                g = self.person(r.choice('mf'), y-a-r.randrange(22, 34), org, p.s)
                g.came = (y, 'with', frm)
                g.note(y, 'came', why='with', frm=frm)
                g.kids.append(p.n)
                if g.sex == 'f':
                    p.mo = g.n
                else:
                    p.fa = g.n
                who.append(g)
        if len(who) == 1 and y > 1950 and a < 34 and r.random() < .55:
            pool = [q for q in self.alive if q.here and not q.died and q.hh is not None and q.hh.unit is not None and abs(q.age(y)-a) < 7 and self.mate(q) is None and q.sex == sex and len(q.hh.who) < 4 and
                    all(abs(z.age(y)-a) < 9 for z in q.hh.who) and (q.org == org or org == 'british')]
            if pool:
                q = r.choice(pool)
                self.join(p, q.hh)
                p.homes.append((q.hh.unit, y, 'share'))
                p.note(y, 'share', o=q.n)
                q.note(y, 'share', o=p.n)
                return 1
        h = self.house(who, y)
        # Near those who speak the language.
        near = [(self.U[q.hh.unit][6], self.U[q.hh.unit][7]) for q in self.P[-4000:] if q.org == org and q.here and not q.died and q not in who and q.hh is not None and q.hh.unit is not None and q.hh.unit >= 0] if abroad else []
        kinds = ('mission', 'flat', 'court') if how == 'sailor' else None
        if not self.find_home(h, y, kinds, near=r.sample(near, min(3, len(near))) if near else None, why='came'):
            for q in who:
                self.leave(q)
                q.here, q.out = False, (y, 'elsewhere', 'no_home')
            return 0
        for q in who:
            if 5 <= q.age(y) < 11:
                q.sch.append((self.school(q, y, 5), y, 0))
            elif 11 <= q.age(y) < int(interp(LEAVING, y)):
                q.sch.append((self.school(q, y, 11) if y > 1944 else self.school(q, y, 5), y, 0))
        return len(who)

    # ------------------------------------------------------------------------------------------------ and luck
    LUCK = [('pools', .0004, 18, 80, 1928, 1995), ('bonds', .0007, 18, 90, 1957, 1997), ('lottery', .003, 18, 90, 1995, 1997), ('burgled', .006, 20, 90, 1972, 1997), ('rescue', .0009, 10, 60, 1905, 1997), ('band', .004, 12, 40, 1905, 1997),
            ('marathon', .0025, 20, 55, 1982, 1997), ('garden_cup', .004, 40, 85, 1948, 1997), ('stage', .003, 9, 60, 1905, 1997), ('broken_leg', .004, 7, 70, 1905, 1997), ('ulcer', .003, 30, 65, 1930, 1990), ('chest', .004, 35, 75, 1905, 1997),
            ('nerves', .005, 22, 65, 1945, 1997), ('back', .006, 28, 60, 1930, 1997), ('heart', .003, 45, 75, 1965, 1997), ('deaf', .004, 45, 75, 1950, 1997), ('stopped_drinking', .0016, 28, 65, 1950, 1997), ('stopped_smoking', .005, 25, 75, 1970, 1997),
            ('night_school', .004, 18, 50, 1930, 1997), ('open_uni', .0022, 25, 60, 1971, 1997), ('driving', .006, 40, 65, 1965, 1997), ('court', .002, 16, 40, 1905, 1997), ('picture_paper', .002, 6, 80, 1920, 1997), ('first_flight', .006, 25, 70, 1965, 1997),
            ('dog', .004, 20, 80, 1930, 1997), ('tattoo', .003, 16, 30, 1920, 1997), ('found_faith', .0025, 18, 70, 1905, 1997), ('lost_faith', .0025, 18, 70, 1914, 1997), ('voice', .002, 8, 50, 1905, 1997), ('allotment', .005, 28, 70, 1917, 1997),
            ('boat_own', .0018, 24, 60, 1920, 1997), ('pigeons', .0015, 16, 50, 1905, 1985), ('trial', .0012, 15, 20, 1920, 1997), ('fell_in', .002, 4, 14, 1905, 1997), ('swimming_cup', .003, 8, 16, 1910, 1997), ('school_play', .004, 6, 16, 1920, 1997)]

    def luck(self, y):
        r = self.r
        rows = [q for q in self.LUCK if q[4] <= y <= q[5]]
        total = sum(q[1] for q in rows)*self.part
        folk = [p for p in self.alive if p.here and not p.died]
        for p in folk:
            if r.random() < total:
                k = r.choices(rows, [q[1] for q in rows])[0]
                if k[2] <= p.age(y) <= k[3] and not any(e[1] == k[0] for e in p.ev):
                    if k[0] == 'pigeons' and p.sex == 'f' or k[0] == 'trial' and p.sex == 'f' or k[0] == 'boat_own' and (p.status < 2.4 or p.came and y-p.came[0] < 9):
                        continue
                    p.note(y, k[0])
                    if k[0] in ('ulcer', 'chest', 'nerves', 'back', 'heart', 'deaf'):
                        p.health.append((k[0], y))
                    if k[0] == 'pools':
                        p.status = min(5, p.status+1.2)

    # ------------------------------------------------------------------------------------------------ 29 March 1997
    def last_count(self):
        """Exactly so many, by whole households; nobody without a door."""
        r = self.r
        self.year = NOW
        live = [h for h in self.H if h.who]
        for h in live:
            if h.unit is None:
                self.shelter(h, NOW)
        now = sum(len(h.who) for h in self.H if h.who)
        tries = 0
        while now < self.goal+6:
            now += self.arrive('british', 'any', 'work', NOW)
            tries += 1
            if tries > 900:
                break
        live = [h for h in self.H if h.who]
        r.shuffle(live)
        live.sort(key=lambda h: any(p.job for p in h.who))
        while now > self.goal:
            over = now-self.goal
            h = next((h for h in live if h.who and len(h.who) <= over and not any(p.age(NOW) < 16 for p in h.who) and self.U[h.unit][0] not in ('pub', 'care')), None) or \
                next((h for h in live if h.who and len(h.who) <= over), None)
            if h is None:
                break
            now -= len(h.who)
            self.move_away(h, NOW, 'work')
        # Children of school age sit in a school, whoever they came with.
        for p in self.P:
            if p.here and not p.died and 5 <= p.exact() <= 15:
                good = p.sch and not p.sch[-1][2] and p.sch[-1][0] in HOUSES and HOUSES[p.sch[-1][0]]['ages'][0] <= p.exact()+1 <= HOUSES[p.sch[-1][0]]['ages'][1]+1
                if not good:
                    old = p.exact() >= 11
                    p.sch.append((self.school(p, NOW, 11 if old else 5), max(p.born+(11 if old else 5), p.came[0] if p.came else 0), 0))
        for p in self.P:                                    # the small ones to the school at the end of the street, brothers together
            if p.here and not p.died and p.sch and not p.sch[-1][2] and 'ages' in HOUSES.get(p.sch[-1][0], {}) and HOUSES[p.sch[-1][0]]['ages'][0] == 5:
                key = self.school(p, NOW, 5)
                if key != p.sch[-1][0]:
                    p.sch[-1] = (key, max(p.sch[-1][1], p.hh.since), 0)
        self.say('end', now, 'of', self.goal)


def purse_ok(p):
    return p.status > 3.2


_REASON_JOBS = {'nursing': ('nurse', 'hosp_domestic', 'care'), 'buses': ('conductor', 'bus_driver', 'bus_mechanic'), 'dock_work': ('docker',), 'building': ('labourer', 'bricklayer', 'scaffolder'), 'railway': ('platelayer', 'porter', 'fireman_loco'),
                'yard': ('fitter', 'plater', 'riveter', 'shipwright', 'welder'), 'stokehold': ('stoker', 'seaman'), 'paid_off': ('seaman', 'docker'), 'jumped_ship': ('laundress', 'kitchen', 'waiter', 'seaman'), 'ices': ('shopkeeper', 'stall'),
                'brickworks': ('labourer', 'bricklayer'), 'hotels': ('waiter', 'chambermaid', 'chef', 'kitchen'), 'restaurant': ('waiter', 'chef', 'kitchen'), 'tailoring': ('machinist',), 'foundry': ('machinist_e', 'labourer', 'biscuit'),
                'dam': ('biscuit', 'machinist_e', 'bus_driver'), 'uganda': ('shopkeeper', 'bookkeeper', 'machinist'), 'kenya': ('shopkeeper', 'bookkeeper'), 'company': ('exec_kr', 'engineer_e'), 'sea': ('seaman',), 'teaching': ('teacher', 'infant'),
                'war_somalia': ('taxi', 'charwoman', 'security'), 'village_burnt': ('machinist', 'kitchen', 'stall_help'), 'cafe_uncle': ('waiter', 'chef', 'shopkeeper'), 'navy': ('fitter', 'docker', 'stoker')}


# The last look at who does what: the years have let some grow old in a trade, and hired some for it who cannot have learnt it yet.
# (title, from, to, what he is instead). Whom he works for, since when, and everything else stays.
OTHERWISE = [('footballer', 0, 36.5, 'trainer'), ('teacher', 21.5, 99, 'classroom'), ('infant', 21.5, 99, 'classroom'), ('doctor', 24, 99, 'lab'), ('gp', 27, 99, 'recep_dr'), ('architect', 25, 99, 'draughtsman'),
             ('curator', 24, 99, 'museum_att'), ('fireman', 0, 56, 'mechanic'), ('ambulance', 0, 61, 'hosp_porter'), ('sergeant', 0, 60, 'caretaker_s')]


def exchange(T, a, b):
    """Two shops of one name change their houses, and whoever lives over them: a person written by hand comes to the one with the room."""
    A, B = T.E[a], T.E[b]
    for k in ('x', 'z', 'prem'):
        p, q = getattr(A, k), getattr(B, k)
        setattr(A, k, q)
        setattr(B, k, p)
    T.site[a], T.site[b] = T.site[b], T.site[a]
    ref = {('o', A.prem, 0): (('o', B.prem, 0), B.x, B.z), ('o', B.prem, 0): (('o', A.prem, 0), A.x, A.z)}
    for u in T.U:
        if u[5] in ref:
            u[5], u[6], u[7] = ref[u[5]]


# Whose name is over the door.
BOARDS = {'Star of Bengal': ('sylheti', 'bengali', 'mirpuri'), 'Lantern Chinese Kitchen': ('hongkong', 'chinese_sea', 'vietnamese'), 'Bakhshi Textiles': ('mirpuri', 'punjabi', 'gujarati'), 'Kowalski & Daughter': ('polish', 'ukrainian'), 'Rosetti Ices': ('italian', 'maltese')}


def right_boards(T):
    """A Chinese kitchen is not kept by Mr Farthing: he and somebody whom the board fits change places, each since the year he has had his own."""
    fixed, n = getattr(T, 'fixed', set()), 0
    fine = lambda p: p.here and not p.died and p.job and not p.key and p.n not in fixed and p.hh is not None
    for key in sorted(T.E, key=str):
        e = T.E[key]
        if e.kind != 'shop' or e.en not in BOARDS:
            continue
        for p in [T.P[k] for k, title in sorted(e.staff.items()) if title == 'shopkeeper']:
            if not fine(p) or p.org in BOARDS[e.en]:
                continue
            rank = {'shopkeeper': 0, 'chef': 1, 'manager_shop': 1, 'waiter': 2, 'assistant': 3, 'kitchen': 3}
            pool = [q for q in T.P if q.org in BOARDS[e.en] and fine(q) and q.job[1] in rank and 27 < q.exact() < 67 and T.E[q.job[0]].kind == 'shop' and T.E[q.job[0]].en not in BOARDS and not (T.U[q.hh.unit][5][0] == 'o' and T.E[q.job[0]].prem == T.U[q.hh.unit][5][1])]
            if not pool or T.U[p.hh.unit][5][0] == 'o' and T.U[p.hh.unit][5][1] == e.prem:
                continue
            q = min(pool, key=lambda q: (rank[q.job[1]], abs(q.exact()-46), q.n))
            (a, ta, ya), (b, tb, yb) = p.job, q.job
            p.job = b, tb, max(ya, p.born+18)
            q.job = a, ta, max(ya, q.born+22, q.came[0]+1 if q.came else 0)
            del T.E[a].staff[p.n], T.E[b].staff[q.n]
            T.E[b].staff[p.n], T.E[a].staff[q.n] = tb, ta
            for z in (p, q):
                z.ev = [v for v in z.ev if v[1] != 'own_shop']
                if z.job[1] == 'shopkeeper':
                    z.ev = sorted(z.ev+[(z.job[2], 'own_shop', {'e': z.job[0]})], key=lambda v: v[0])
            n += 1
    return n


def right_titles(T):
    n = 0
    for title, a, b, now in OTHERWISE:
        for p in T.P:
            if p.job and p.job[1] == title and not p.key and p.here and not p.died and not a <= p.exact() <= b:
                p.job = (p.job[0], now, p.job[2])
                T.E[p.job[0]].staff[p.n] = now
                n += 1
    return n
