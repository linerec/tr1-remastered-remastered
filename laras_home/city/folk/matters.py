"""What is at stake this year, for everybody, found in what has happened to them.

Each function below looks at one person and either finds that his life has led up to this matter, and says who, how much, since
when, until which day and how it will go; or finds nothing. The words are in world/townsfolk/matters.txt and stuff.txt.
Endings that would change where somebody works or sleeps come late in the year, for the week in weeks.py is one week.
"""
import datetime as dt
import math
import re
from random import Random

from .persons import BLOCKS, CLUBS, W, rnd
from .lives import FAITH, NOW, VILLAGES
from .works import TITLES

from townsfolk import matters as M                           # noqa: E402  (persons.py has put it on the path)

DAY = dt.date(1997, 1, 1)
PAY = {1: 8200, 2: 11400, 3: 15600, 4: 22500, 5: 34000}
SHOPS = ('shopkeeper', 'landlord')
MONTH_KO = '일월 이월 삼월 사월 오월 유월 칠월 팔월 구월 시월 십일월 십이월'.split()
NTH = [('first', '첫째'), ('second', '둘째'), ('third', '셋째'), ('fourth', '넷째'), ('fifth', '다섯째'), ('sixth', '여섯째')]
WEEK = [('Monday', '월요일'), ('Tuesday', '화요일'), ('Wednesday', '수요일'), ('Thursday', '목요일'), ('Friday', '금요일'), ('Saturday', '토요일'), ('Sunday', '일요일')]


def yday(m, d):
    return (dt.date(1997, m, d)-DAY).days


def weekday(n):
    return (DAY+dt.timedelta(n)).weekday()


def on(n, *days):
    """The first day from n on that is one of these weekdays."""
    while weekday(n) not in days:
        n += 1
    return n


def work_day(n):
    return on(n, 0, 1, 2, 3, 4)


def month(n, year=False):
    d = DAY+dt.timedelta(n)
    return [M.MONTHS[d.month-1]+(f' {d.year}' if year or d.year < 1997 else ''), (f'{d.year}년 ' if year or d.year < 1997 else '')+f'{d.month}월']


def tens(v, k=10):
    return int(round(v/k)*k)


class Matters:
    def __init__(self, folk, busy=(), say=lambda *a: None):
        self.F, self.T, self.P = folk, folk.T, folk.P
        self.by = {p.n: p for p in folk.L}
        self.busy = set(busy)
        self.say = say
        self.r = Random(1997)
        self.used = {}
        self.list = []                                      # the matters
        self.has = {p.n: [] for p in folk.L}                # n: [[number, role]]
        self.count = {k: 0 for k in KEYS}
        self.far = {}                                       # relatives in the old country: n: [[rel, en, ko, sex, born, place]]
        self.firms, self.schemes, self.rooms = {}, {}, set()
        self.doctors = sorted(p.n for p in folk.L if p.job and p.job[1] in ('gp', 'doctor') and p.n not in self.busy)
        self.cls, self.worked = {}, {}
        for p in folk.L:
            if p.sch and not p.sch[-1][2] and p.n not in self.busy:
                self.cls.setdefault(p.sch[-1][0], []).append(p)
            if p.n not in self.busy:
                for j in p.jobs:
                    if j[3]-j[2] > 5:
                        self.worked.setdefault(j[0], []).append((p, j[2], j[3]))
        self.give()

    # ------------------------------------------------------------------------------------------------ tools
    def pool(self, sec, p=None, n=0):
        """The least used words of a list that fit him: [English, Korean] or, where a line has parts, a list of such."""
        rows = W.STUFF[sec]
        tags, num = (self.F.tags[p.n], {'a': p.exact()}) if p is not None else (set(), {'a': 40})
        some = []
        for i, q in enumerate(rows):
            if W.holds(q[0], tags, num):
                some.append((self.used.get((sec, i), 0)*(.5 if q[0] else 1)+3*self.r.random()-2*bool(q[0]), i))
        i = min(some)[1]
        self.used[sec, i] = self.used.get((sec, i), 0)+1
        en, ko = rows[i][1], rows[i][2]
        if '~' in en or '~' in ko:
            a, b = en.split('~'), ko.split('~')
            k = max(len(a), len(b))
            return [[(a+[a[-1]]*k)[j], (b+[b[-1]]*k)[j]] for j in range(k)]
        return [en, ko]

    def firm(self, key):
        e = self.T.E[key]
        return [e.en, W.term('signs', e.en, 'ko') if e.kind == 'shop' else e.ko]

    def title(self, t, p):
        q = TITLES[t]
        en = q['en']
        if p.sex == 'f':
            en = {'postman': 'postwoman', 'barman': 'barmaid', 'dustman': 'binwoman', 'fireman': 'firefighter', 'draughtsman': 'draughtswoman', 'storeman': 'storewoman', 'waiter': 'waitress'}.get(en, en)
        return [en, q['ko']]

    def street(self, p):
        """Where he lives, as one says it: a street, or the name of the block."""
        a = self.F.at[p.n][4]
        if a[0] in 'hfo':
            s = self.F.streets[a[1]]
            return [s, W.term('streets', s, 'ko')]
        if a[0] == 't':
            b = BLOCKS[a[1] % len(BLOCKS)]
            return [b, W.term('blocks', b, 'ko')]
        return [self.F.address(p.hh.unit, 'en').split(', ')[-1], self.short(p)]

    def short(self, p):
        a = self.F.address(p.hh.unit, 'ko')
        return re.sub(r' (\d+번지|\d+호실?|\d+호)$', '', a)

    def addr(self, unit):
        return [self.F.address(unit, 'en'), self.F.address(unit, 'ko')]

    def any_street(self, p):
        near = [s for s in ('Cheap Street', 'Dock Road', 'Station Parade', 'Abbey Road', 'Exchange Square', 'Embankment', 'Wharf Road', 'Library Road', 'North Road', 'Marsh Road', 'Alder Road', 'Balaclava Street', 'Gasworks Road', 'Bathhouse Road', 'Kiln Road', 'Tannery Road', 'Osier Road', 'Marine Street') if s in self.F.streets]
        s = self.r.choice(near)
        return [s, W.term('streets', s, 'ko')]

    def free(self, n, most=1):
        return n in self.by and n not in self.busy and len(self.has[n]) < most and self.other(n)

    kind = ''                                               # the one being looked for

    def other(self, n):
        """Not in two of the same kind: nobody has two friends after two places in one spring."""
        return all(self.list[i]['k'] != self.kind for i, *_ in self.has[n])

    def spouse(self, p):
        m = self.T.mate(p)
        return m if m is not None and m.n in self.by and m.hh is p.hh and m.n not in self.busy else None

    def friend(self, p, low=0, high=200, sex=None, warm=40, no=()):
        rows = [(-t[2], n) for n, t in self.F.tie[p.n].items() if t[2] >= warm and n in self.by and n not in self.busy and n not in no and self.other(n) and low <= self.by[n].exact() <= high and (sex is None or self.by[n].sex == sex)]
        if not rows and self.last and warm < 60 and sex is None:                      # who else is there: somebody of the street
            st = self.F.at[p.n][0]
            rows = [(-t[2], n) for n, t in self.F.tie[p.n].items() if n in self.by and n not in self.busy and n not in no and max(low, 25) <= self.by[n].exact() <= high] or [(abs(self.by[n].exact()-p.exact()), n) for n in self.by if st >= 0 and self.F.at[n][0] == st and self.by[n].hh is not p.hh and n not in self.busy and n not in no and (low if high < 25 else max(low, 25)) <= self.by[n].exact() <= high]
            if not rows:                                    # or the nearest door there is
                x, z = self.F.at[p.n][2:4]
                rows = [(abs(self.F.at[n][2]-x)+abs(self.F.at[n][3]-z), n) for n in self.by if self.by[n].hh is not p.hh and n not in self.busy and n not in no and (low if high < 25 else max(low, 25)) <= self.by[n].exact() <= high]
        return self.by[min(rows)[1]] if rows else None

    def mates(self, p, title=None):
        if not p.job or self.T.E[p.job[0]].kind == 'none':
            return []
        return [self.by[n] for n, t in sorted(self.T.E[p.job[0]].staff.items()) if n != p.n and n in self.by and n not in self.busy and (title is None or t == title)]

    def sibs(self, p, here=True):
        return [q for q in self.T.siblings(p) if not q.died and (q.n in self.by) == here and q.n not in self.busy]

    def kid(self, p, a=0, b=17, home=True):
        return [self.P[k] for k in p.kids if k in self.by and k not in self.busy and a <= self.P[k].exact() <= b and (self.P[k].hh is p.hh) == home]

    def near(self, p):
        return [self.by[n] for n in self.F.near[p.n] if n in self.by and n not in self.busy and self.by[n].hh is not p.hh and self.by[n].exact() > 20]

    def wage(self, p):
        """Pounds a year."""
        return tens(PAY[TITLES[p.job[1]]['pay']]*(.92+.2*rnd('wage', p.n)), 100) if p.job else 0

    def other_firm(self, p):
        keys = [k for k, e in self.T.E.items() if e.kind == 'house' and k not in ('market', p.job[0] if p.job else '') and len(e.staff) > 15 and k not in ('rovers', 'police', 'fire', 'infirmary')]
        return self.firm(self.r.choice(sorted(keys)))

    def relative(self, p, rel):
        """Somebody of the family who stayed in the old country; the brothers and sisters here have the same."""
        fam = min([p.n]+[q.n for q in self.T.siblings(p) if q.came])
        rows = self.far.setdefault(fam, [])
        for q in rows:
            if q[0] == rel:
                return ['x']+q[1:5]+[rel]
        base = self.P[fam]
        r = Random(fam*31+len(rows))
        sex = 'f' if rel in ('mother', 'sister', 'grandmother', 'daughter') else 'm'
        age = {'mother': 27, 'father': 31, 'sister': -4, 'brother': -3, 'son': -26, 'daughter': -24}[rel]
        born = base.born-age+r.randrange(-3, 4)
        org = base.org
        g = self.T.given(org, sex, born, (base.g,))
        ko = self.T.ko.get((org, sex, g), g)
        rows.append([rel, g, ko, sex, born])
        return ['x', g, ko, sex, born, rel]

    def stayed(self, p):
        """Which relatives may still be alive over there."""
        have = {k for k in (p.mo, p.fa) if k >= 0}
        out = []
        if p.mo < 0 and p.exact() < 62:
            out.append('mother')
        if not have or p.exact() > 30:
            out.append('sister' if rnd('sis', min([p.n]+[q.n for q in self.T.siblings(p)])) < .5 else 'brother')
        return out

    def origin(self, p):
        q = W.TERMS['origins'].get(p.org, [p.org, p.org])
        return [q[0], q[1]]

    def ev(self, p, *kinds):
        return next(((y, k) for y, kind, k in reversed(p.ev) if kind in kinds), None)

    # ------------------------------------------------------------------------------------------------ sharing them out
    last = False                                            # looking for the last few: anybody will do

    def give(self):
        people = [p for p in self.F.L if p.n not in self.busy]
        self.r.shuffle(people)
        order = [p for p in people if p.exact() >= 3]
        for p in order:                                     # first what only a few lives lead to
            if not self.has[p.n] and rnd('first', p.n) < .8:
                self.find(p, 1, 14)
        for turn in range(2):
            for p in order:
                if len(self.has[p.n]) > turn or turn and (len(self.has[p.n]) >= 2 or rnd('second', p.n) > (.42 if p.exact() > 17 else .2 if p.exact() > 6 else 0)):
                    continue
                self.find(p, turn+1)
        for p in order:                                     # nobody is left out: a third matter for the other one if need be
            if not self.has[p.n]:
                for wide in (3, 9, 40):
                    self.last = wide > 3
                    m = self.find(p, wide) or p.exact() < 23 and self.first_chance(p)
                    if m:
                        break
        self.last = False
        # The children of a house where something is wrong know it; the smallest only that.
        for p in people:
            a = p.exact()
            if 5 <= a < 16 and len(self.has[p.n]) < 2:
                for q in (p.mo, p.fa):
                    row = next((z for z in self.has.get(q, ()) if any(l[0] == 'k' for l in M.LINE[self.list[z[0]]['k']]) and self.P[q].hh is p.hh and all(w[0] != z[0] for w in self.has[p.n])), None) if q >= 0 else None
                    if row and (z := self.list[row[0]]) and (z['k'] not in ('custody',) or z['p'].get('c') == p.n):
                        self.has[p.n].append([row[0], 'k'])
                        break
        left = [p for p in order if not self.has[p.n]]
        self.say(f'{len(self.list)} matters, {len(left)} people over two without one: {[(p.n, p.exact(), self.F.status(p)) for p in left[:6]]}')

    def find(self, p, most, low=0):
        a = p.exact()
        group = YOUNG if a < 16 else TEEN+GROWN[1:] if a < 20 else GROWN
        mine = {self.list[i]['k'] for i, _ in self.has[p.n]}
        rows = [(k, w) for k, w, lo, hi in group if w >= low and lo <= a <= hi and k not in mine and not (mine & CLASH.get(k, set()))]
        while rows:
            ws = [w/(1+(self.count[k]/90)**1.6) for k, w in rows]
            i = self.r.choices(range(len(rows)), ws)[0]
            k = rows.pop(i)[0]
            self.kind = k
            m = getattr(self, 'm_'+k)(p, most)
            if m:
                self.put(p, k, m)
                return True
        return False

    def put(self, p, key, m):
        end, at, people, days, money, numbers, texts = m
        people = {'a': p.n, **{k: (q.n if hasattr(q, 'n') and not isinstance(q, (list, int)) else q) for k, q in people.items() if q is not None}}
        n = len(self.list)
        self.list.append(dict(k=key, e=end, at=[int(t) for t in at], p=people, d={k: int(v) for k, v in days.items() if v is not None}, m={k: v for k, v in money.items() if v is not None},
                              n={k: v for k, v in numbers.items() if v is not None}, t={k: list(v) for k, v in texts.items() if v is not None}))
        self.has[p.n].append([n, 'a'])
        self.kind = key
        if 'b' in people and any(q[0] == 'b' for q in M.LINE[key]) and isinstance(people['b'], int) and people['b'] in self.by and people['b'] not in self.busy and self.other(people['b']):
            self.has[people['b']].append([n, 'b'])
        if 'c' in people and any(q[0] == 'c' for q in M.LINE[key]) and self.free(people['c'], 3):
            self.has[people['c']].append([n, 'c'])
        self.count[key] += 1

    def late(self, p, key, share):
        """Whether it ends the way that changes the week."""
        return rnd('end', key, p.n) < share

    # ================================================================================================ work
    def m_cut(self, p, most):
        if not p.job or NOW-p.job[2] < 3 or p.exact() > 63 or p.exact() < 20:
            return
        key = p.job[0]
        if 'what.'+key not in W.STUFF:
            return
        e = self.T.E[key]
        if key not in self.firms:
            r = Random(key)
            d1 = work_day(yday(4, 11)+r.randrange(45))
            self.firms[key] = dict(d1=d1, d2=work_day(d1+4), n2=max(3, int(len(e.staff)*(.09+.08*r.random()))), used=0, late1=work_day(yday(10, 31)+r.randrange(14)))
        f = self.firms[key]
        if f['used'] >= len(e.staff)*.4:
            return
        c = [q for q in self.mates(p) if abs(q.job[2]-p.job[2]) < 9 and q.exact() > 20]
        if not c:
            return
        b = self.spouse(p)
        if b is None:
            up = [self.by[k] for k in (p.mo, p.fa) if k in self.by and self.by[k].hh is p.hh]
            b = up[0] if up else None
        if b is not None and not self.free(b.n, most):
            b = None
        end = 'kept' if not self.late(p, 'cut', .28) else 'gone' if rnd('cg', p.n) < .5 else 'left'
        f['used'] += 1
        n1 = NOW-p.job[2]
        week = self.wage(p)/52
        m3 = tens(min(210, week)*min(20, n1)*(1.4 if p.exact() > 41 else 1), 10)
        m1 = tens(m3*(1.5+.5*rnd('cm', p.n))+300, 100)
        d1, d2 = (f['d1'], f['d2']) if end == 'kept' else (f['late1'], work_day(f['late1']+4))
        home = tens(self.wage(p)/12*.42, 10)
        last = max([j[2] for q in self.mates(p, p.job[1]) for j in [q.job]] or [p.job[2]])
        till = month(min(364+300, 120+int(m1/max(60, home/2.2)*7)), True)
        return end, [d1-3, d2, d2+50], dict(b=b, c=self.r.choice(c)), dict(d1=d1, d2=d2, d3=d2+9), dict(m1=m1, m2=home, m3=m3, m4=tens(week*.2, 1)), \
            dict(n1=n1, n2=f['n2'], y1=p.job[2], y2=min(last, NOW-1)), dict(what=self.pool('what.'+key), t=self.title(p.job[1], p), firm=self.firm(key), firm2=self.other_firm(p), street=self.street(p), when=till, bank=['Savings Bank', '저축은행'])

    def m_rival(self, p, most):
        if not p.job or NOW-p.job[2] < 4 or not 24 <= p.exact() <= 60 or p.job[1] in SHOPS+('councillor', 'head', 'gp', 'doctor'):
            return
        c = [q for q in self.mates(p, p.job[1]) if self.free(q.n, most) and q.job[2] > p.job[2] and NOW-q.job[2] >= 1 and abs(q.exact()-p.exact()) < 18 and self.T.mate(p) is not q]
        if not c:
            return
        b = self.r.choice(c)
        e = self.spouse(p) or self.friend(p, 18, no=(b.n,))
        if e is None:
            return
        d1 = work_day(yday(4, 8)+self.r.randrange(70))
        d2 = work_day(d1+7)
        return ('won' if rnd('rv', p.n) < .5 else 'lost'), [d2, d2+35], dict(b=b, e=e), dict(d1=d1, d2=d2, d3=work_day(d2+34)), dict(m1=tens(self.wage(p)*(.09+.08*self.r.random()), 50), m2=tens(120+self.r.random()*900, 10)), \
            dict(y1=p.job[2], y2=b.job[2], n1=NOW-b.job[2]), dict(post=self.pool('post', p), firm=self.firm(p.job[0]), firm2=self.other_firm(p))

    def m_blame(self, p, most):
        if not p.job or NOW-p.job[2] < 2 or not 18 <= p.exact() <= 62 or p.job[1] in SHOPS:
            return
        c = self.mates(p)
        up = [q for q in c if self.free(q.n, most) and TITLES[q.job[1]]['pay'] >= TITLES[p.job[1]]['pay'] and NOW-q.job[2] > 3 and q.exact() > 28 and self.T.mate(p) is not q]
        c = [q for q in c if q.exact() < 40 and q.kids and self.P[q.kids[-1]].exact() < 3]
        if not up or not c:
            return
        b = max(up, key=lambda q: (TITLES[q.job[1]]['pay'], rnd('up', q.n, p.n)))
        c = self.r.choice(c)
        if c is b:
            return
        d1 = work_day(yday(3, 3)+self.r.randrange(20))
        d2 = work_day(yday(4, 10)+self.r.randrange(50))
        return ('said' if rnd('bl', p.n) < .45 else 'kept'), [d2+1, d2+120], dict(b=b, c=c), dict(d1=d1, d2=d2, d3=d2+119), dict(m1=tens(180+self.r.random()**2*3000, 10)), dict(n1=NOW-p.job[2]), dict(thing=self.pool('blunder', p), firm=self.firm(p.job[0]))

    def m_claim(self, p, most):
        if p.exact() < 47:
            return
        hard = [j for j in p.jobs if j[3]-j[2] >= 9 and TITLES[j[1]]['field'] in ('docks', 'shipbuilding', 'engineering', 'welding', 'building', 'power', 'railways', 'sewing', 'knitting', 'packing', 'nursing', 'fishing', 'haulage', 'roofing', 'ropes', 'tanning', 'laundry', 'fish', 'biscuits') and self.T.E[j[0]].kind == 'house' and j[3] > 1962]
        if not hard:
            return
        j = max(hard, key=lambda j: j[3]-j[2])
        c = [self.by[n] for n, t in sorted(self.F.tie[p.n].items()) if n in self.by and n not in self.busy and any(k[0] == j[0] for k in self.by[n].jobs+([self.by[n].job] if self.by[n].job else []))]
        c = c or [q for q, y0, y1 in self.worked.get(j[0], ()) if q is not p and y0 < j[3] and y1 > j[2]]
        c = [q for q in c if q.kids and q.exact() > 45]
        if not c:
            return
        d1 = work_day(yday(4, 14)+self.r.randrange(70))
        m1 = tens(1200+self.r.random()**1.5*7000, 50)
        end = 'took' if rnd('cl', p.n) < .5 else 'fought'
        d2 = work_day(d1+55+self.r.randrange(40))
        part = self.pool('part', p)
        return end, [d1+1, d1+40 if end == 'took' else d2+1], dict(b=self.spouse(p) or self.friend(p, 30), c=self.r.choice(c)), dict(d1=d1, d2=d2), dict(m1=m1, m2=tens(m1*.4, 50), m3=tens(m1*2.6, 100)), \
            dict(n1=j[3]-j[2], y1=j[2]+min(6, (j[3]-j[2])//2), y2=self.r.randrange(1986, 1996)), dict(part=part, firm=self.firm(j[0]))

    def m_last_day(self, p, most):
        if not p.job or NOW-p.job[2] < 5:
            return
        end = 65 if p.sex == 'm' else 60
        turn = end-p.exact()
        if turn != 1 or p.day < 245 or p.day > 355:
            return
        c = [q for q in self.mates(p) if q.exact() > 25]
        if not c:
            return
        b = self.spouse(p)
        if b is not None and not self.free(b.n, most):
            b = None
        d1 = work_day(p.day)
        return ('part' if rnd('ld', p.n) < .4 else 'stop'), [d1, 400], dict(b=b, c=max(c, key=lambda q: q.exact())), dict(d1=d1), dict(m1=62+int(rnd('pn', p.n)*70)), dict(n1=NOW-p.job[2], n2=end), dict(firm=self.firm(p.job[0]), hob=self.pool('pastime', p))

    def m_lease(self, p, most):
        if not p.job or p.job[1] != 'shopkeeper' or p.exact() < 30:
            return
        e = self.T.E[p.job[0]]
        since = p.job[2]
        if NOW-since < 3:
            return
        shop = self.firm(p.job[0])
        kids = [q for q in self.kid(p, 18, 45)+self.kid(p, 18, 45, False) if self.free(q.n, most)]
        end = 'sign' if not self.late(p, 'lease', .3) else 'child' if kids and rnd('lc', p.n) < .6 else 'sold'
        d1 = work_day(yday(5, 2)+self.r.randrange(60)) if end == 'sign' else work_day(yday(11, 3)+self.r.randrange(30))
        rent = tens(3600+self.r.random()*5000, 100)
        b = self.r.choice(kids) if kids else None
        return end, [d1-9, d1+150 if end == 'sign' else 400], dict(b=b), dict(d1=d1, d2=on(d1+149, 5)), dict(m1=tens(rent*(1.35+.5*self.r.random()), 100), m2=rent, m3=tens(6000+self.r.random()*22000, 500), m4=round(8+since % 7*3.1+(since-1950)*.9, 2) if since > 1952 else 11.5, m5=tens(260+self.r.random()*600, 5)), \
            dict(y1=since, n2=p.exact()+5, n3=(max(5, min(12, since-b.born)) if b is not None and b.born < 1990 else None) if b is not None else None), dict(shop=shop, into=self.pool('into'))

    def m_takings(self, p, most):
        if not p.job or p.job[1] not in SHOPS or NOW-p.job[2] < 2:
            return
        staff = [q for q in self.mates(p) if self.free(q.n, most) and q.hh is not p.hh and q.exact() > 17]
        if not staff:
            return
        b = self.r.choice(staff)
        end = 'house' if not self.late(p, 'takings', .3) else 'let'
        d1 = work_day(yday(4, 21)+self.r.randrange(12)) if end == 'house' else work_day(yday(11, 10)+self.r.randrange(20))
        now = tens(420+self.r.random()*1300, 5)
        return end, [yday(5, 7) if end == 'house' else d1, d1+80 if end == 'house' else 400], dict(b=b), dict(d1=d1, d2=yday(5, 6), d3=on(d1+78, 5)), dict(m1=now, m2=tens(now*(1.25+.3*self.r.random()), 5), m3=tens(4000+self.r.random()*12000, 500), m4=tens(now*.42, 5), m5=tens(60+TITLES[b.job[1]]['pay']*38, 1)), \
            dict(y1=max(p.job[2], 1985+self.r.randrange(9))), dict(shop=self.firm(p.job[0]), street=self.street(p), bank=['Savings Bank', '저축은행'])

    def m_seek(self, p, most):
        if self.F.status(p) != 'idle' or p.exact() > 62 or p.job:
            return
        real = [j for j in p.jobs if j[1] != 'saturday' and j[0] not in ('sea', 'own', 'away', 'service')]
        j = real[-1] if real else None
        if j is None and p.exact() > 21:
            return
        end = 'took' if rnd('sk', p.n) < .5 else 'held'
        d1 = on(yday(9, 1)+self.r.randrange(30), 0)
        b = self.spouse(p)
        if b is None:
            up = [self.by[k] for k in (p.mo, p.fa) if k in self.by and self.by[k].hh is p.hh]
            b = up[0] if up else None
        if b is not None and not self.free(b.n, most):
            b = None
        c = self.friend(p, 18, no=(b.n,) if b is not None else ()) or next(iter(self.sibs(p)), None)
        d2 = work_day(d1+20)
        since = ['last summer', '작년 여름'] if j is None else [f'{j[3]}', f'{j[3]}년'] if j[3] < 1996 else month(-1*self.r.randrange(20, 200) if j[3] == 1996 else 8+self.r.randrange(50))
        bill = self.pool('bill')
        return end, [d1, d2+12 if end == 'held' else d1+60], dict(b=b, c=c), dict(d1=d1, d2=d2, d3=work_day(d2+11)), dict(m1=48.35 if p.exact() >= 25 else 38.30, m2=tens(74+self.r.random()*130, 1), m3=round(2.7+self.r.random()*1.1, 1)+.05), \
            dict(n1=12+self.r.randrange(70), n2=14+self.r.randrange(90)), dict(t=self.title(j[1], p) if j else None, firm2=self.firm(j[0]) if j else None, school=(self.firm(p.sch[-1][0]) if p.sch else ['school', '학교']) if j is None else None, firm=self.other_firm(p), bill=bill, street=self.street(p), thing=self.pool('treasure', p), when=since, when2=['May', '오월'])

    def m_nights(self, p, most):
        t = self.F.tags[p.n]
        if not p.job or 'night' not in t and self.F.hours.get(p.n) not in ('late', 'early', 'shift') or NOW-p.job[2] < 2:
            return
        b, kids = self.spouse(p), self.kid(p, 6, 15)
        if b is None or not kids or not self.free(b.n, most):
            return
        end = 'stay' if not self.late(p, 'nights', .3) else 'days'
        c = self.r.choice(kids)
        e = [q for q in self.mates(p) if q.exact() > 35 and q is not b]
        if not e:
            return
        d1 = work_day(yday(4, 14)+self.r.randrange(60)) if end == 'stay' else work_day(yday(10, 13)+self.r.randrange(30))
        d2 = on(d1+10, 0)
        shift = {'night': ['nights', '야간'], 'late': ['the late shift', '저녁'], 'early': ['earlies', '새벽']}.get(self.F.hours.get(p.n), ['shifts', '교대'])
        a, b_, c_ = self.pool('school_day'), self.pool('school_day'), self.pool('school_day')
        if b_ == a:
            b_ = self.pool('school_day')
        return end, [d1 if end == 'stay' else d2, on(d1+60, 6)+1], dict(b=b, c=c, e=max(e, key=lambda q: TITLES[q.job[1]]['pay'])), dict(d1=d1, d2=d2, d3=work_day(d1+20), d4=on(d1+60, 6)), dict(m1=tens(self.wage(p)/52*.17, 1)), dict(y1=max(p.job[2], b.mates[-1][1])), dict(shift=shift, firm=self.firm(p.job[0]), ev1=a, ev2=b_, ev3=c_)

    # ================================================================================================ the family
    def m_parent_care(self, p, most):
        if not 34 <= p.exact() <= 70:
            return
        old = [self.by[k] for k in (p.mo, p.fa) if k in self.by and self.by[k].exact() >= 74 and self.by[k].hh is not p.hh and self.free(k, most) and self.T.U[self.by[k].hh.unit][0] not in ('care', 'mission', 'boat')]
        if not old:
            return
        b = old[0]
        if len(b.hh.who) > 2:
            return
        sib = [q for q in self.T.siblings(p) if not q.died and q.n not in self.busy and q.exact() > 18]
        if not sib:
            return
        c = min(sib, key=lambda q: (q.n in self.by, rnd('pc', q.n, p.n)))
        if c.n in self.by:
            st = self.street(c)
            far = ['on '+st[0]+', and it might as well be Leeds' if c.hh.unit != p.hh.unit else 'upstairs', st[1]+'에' if c.hh.unit != p.hh.unit else '바로 위층에']
        else:
            w = c.out[1] if c.out and c.out[1] and c.out[1] != 'elsewhere' else 'London'
            far = ['in '+w, W.term('places', w, 'ko')+'에']
        slip = self.pool('slip')
        doc = self.by[self.doctors[int(rnd('gp', b.n)*len(self.doctors))]]
        d0 = yday(2, 1)+self.r.randrange(30)
        d1 = work_day(yday(4, 14)+self.r.randrange(50))
        home = self.r.choice((['Belvedere House', '벨비디어 요양원'], ['Larchmount', '라치마운트 요양원']))
        end = 'stay' if not self.late(p, 'pcare', .16) else 'home' if rnd('ph', p.n) < .5 else 'room'
        if end != 'stay':
            d1 = work_day(yday(12, 8)+self.r.randrange(9))
        own = 'owner' in self.F.tags[b.n]
        return end, [d1, d1+70], dict(b=b, c=c), dict(d0=d0, d1=d1, d2=d0+20, d3=d1+20, d4=d1+68), dict(m1=tens(265+self.r.random()*90, 5)), dict(n1=b.exact(), y1=max(b.hh.since, b.homes[-1][1] if b.homes else 0, b.born)), \
            dict(slip=slip[0], slip_i=slip[1], home=home, addr=self.addr(b.hh.unit) if own or True else None, far=far, give=self.pool('give_up', p), doc=['Dr '+doc.s, self.T.ko_name(doc)[1]+' 선생님'], when=month(d1+170))

    def m_rift(self, p, most):
        if p.exact() < 27:
            return
        sib = [q for q in self.sibs(p) if q.exact() > 24 and self.free(q.n, most) and q.hh is not p.hh]
        kin = None
        if sib:
            b = self.r.choice(sib)
            kin = ['sister', '언니' if p.sex == 'f' else '누나'] if b.sex == 'f' and b.born < p.born else ['sister', '여동생'] if b.sex == 'f' else ['brother', '오빠' if p.sex == 'f' else '형'] if b.born < p.born else ['brother', '남동생']
        else:
            return
        dead = [self.P[k] for k in (p.mo, p.fa) if k >= 0 and self.P[k].died]
        who = dead[0] if dead else None
        y = self.r.randrange(max(1978, max(p.born, b.born)+20), 1995) if max(p.born, b.born)+20 < 1994 else None
        if y is None or who is None:
            return
        if who.died >= y and rnd('rf', p.n) < .5:
            y = min(1995, who.died)
        f = p.faith
        over = self.pool('over.'+f if f in ('muslim', 'hindu', 'sikh') else 'over', p)
        place = self.pool('scene' if f in ('church', 'chapel', 'catholic', 'orthodox', 'pentecostal', '') and p.org in ('british', 'scottish', 'welsh', 'irish') else 'scene.other')
        bd = b.day if b.day > yday(5, 10) and b.day < 350 else None
        end = 'met' if rnd('re', p.n) < .55 or bd is None else 'not'
        d1 = bd if end == 'not' else on(yday(5, 5)+self.r.randrange(120), 5, 6)
        return end, [d1-24, d1+1], dict(b=b, who=who), dict(d0=yday(2, 24)+self.r.randrange(28), d1=d1), {}, dict(y1=y, y2=min(1996, y+3+self.r.randrange(4)), n1=NOW-y, n2=(NOW-b.born) if bd else None), dict(kin=kin, over=over, over2=self.pool('peace'), place=place)

    def m_estate(self, p, most):
        rows = [(self.P[k], k) for k in (p.mo, p.fa) if k >= 0 and self.P[k].died >= 1994]
        if not rows or p.exact() < 24:
            return
        who = rows[0][0]
        other = [self.P[k] for k in (p.mo, p.fa) if k >= 0 and k != who.n]
        if other and not other[0].died and self.T.mate(who) is not None:
            return
        sib = [q for q in self.sibs(p) if q.exact() > 22 and self.free(q.n, most)]
        if not sib or not who.homes:
            return
        b = self.r.choice(sib)
        u = who.homes[-1][0]
        if u is None or u < 0 or self.T.U[u][8] not in (None, -1) or self.T.U[u][0] not in ('house', 'semi', 'village', 'flat'):
            v = self.r.choice(('Marsh End', 'Shipley Halt', 'St Orrin', 'Netherfold'))
            n = 2+self.r.randrange(30)
            addr = [f'{n} Chapel Row, {v}', f'{W.term("places", v, "ko")} 채플 로 {n}번지']
        else:
            addr = self.addr(u)
        worth = tens(31000+self.r.random()*46000, 500)
        d1 = work_day(yday(4, 25)+self.r.randrange(70))
        end = 'sell' if rnd('es', p.n) < .6 else 'buy'
        d2 = d1+26
        return end, [d2+1 if end == 'sell' else d1, d1+70], dict(b=b, who=who), dict(d1=d1, d2=d2, d3=d1+66), dict(m1=worth, m2=tens(worth/(1+len([q for q in self.T.siblings(p) if not q.died])), 100)), {}, dict(addr=addr)

    def m_wedding2(self, p, most):
        if not 40 <= p.exact() <= 72:
            return
        for b in self.kid(p, 20, 37, False)+self.kid(p, 20, 37):
            if not self.free(b.n, most) or not b.mates or b.mates[-1][2] or b.mates[-1][3] != 'c':
                continue
            c = self.P[b.mates[-1][0]]
            if c.n not in self.by or c.n in self.busy:
                continue
            ex = [self.P[k] for k in (b.mo, b.fa) if k >= 0 and k != p.n]
            ex = ex[0] if ex and not ex[0].died and any(q[0] == ex[0].n and q[2] and q[4] in 'vs' for q in p.mates) else None
            y1 = next((q[2] for q in p.mates if ex is not None and q[0] == ex.n), None)
            d1 = on(yday(5, 3)+self.r.randrange(130), 5)
            n1 = 40+self.r.randrange(70)
            return '', [d1+1, d1+40], dict(b=b, c=c, ex=ex), dict(d1=d1, d2=d1+31), dict(m1=tens(1800+self.r.random()*4200, 50)), dict(n1=n1, n2=12+self.r.randrange(16), y1=y1), {}

    def m_due(self, p, most):
        if p.sex != 'f' or not 20 <= p.exact() <= 41:
            return
        b = self.spouse(p)
        if b is None or not self.free(b.n, most) or any(self.P[k].exact() < 1 for k in p.kids) or len(p.kids) > 4:
            return
        c = next((self.by[k] for k in (p.mo, b.mo) if k in self.by and k not in self.busy), None)
        d1 = yday(8, 20)+self.r.randrange(110)
        n1 = 4+self.r.randrange(6)
        d2 = d1+n1+1
        sex = self.r.choice('mf')
        org = b.org if b.org != 'british' else p.org
        g = self.T.given(org if FAITH.get(org) in ('muslim', 'sikh', 'hindu') else 'british', sex, 1997, tuple(self.P[k].g for k in p.kids))
        ko = self.T.ko.get((org, sex, g)) or self.T.ko.get(('british', sex, g)) or g
        gran = next((self.P[k] for k in (p.fa, p.mo, b.fa, b.mo) if k >= 0), None)
        q = self.ev(b, 'parents_parted')
        lost = p.exact() > 23 and rnd('dl', p.n) < .3
        return '', [d2-2, d2], dict(b=b, c=c, who=gran), dict(d0=yday(6, 1)+self.r.randrange(30), d1=d1, d2=d2), dict(m1=tens(self.wage(p)/52*.6, 1) if p.job else 15+self.r.randrange(30)), \
            dict(n1=n1, n2=(q[0]-b.born) if q else None, y1=self.r.randrange(1993, 1997) if lost else None), dict(nth=list(NTH[min(5, len(p.kids))]), firm=self.firm(p.job[0]) if p.job else None, rooms=self.pool('rooms'), street=self.street(p), name=[g, ko])

    def m_custody(self, p, most):
        for q in reversed(p.mates):
            if not q[2] or q[4] not in ('v', 's') or q[0] not in self.by or q[0] in self.busy:
                continue
            b = self.by[q[0]]
            kids = [self.P[k] for k in p.kids if k in b.kids and k in self.by and k not in self.busy and self.P[k].hh is b.hh and 4 <= self.P[k].exact() <= 14]
            if kids and self.free(b.n, most) and b.hh is not p.hh:
                c = min(kids, key=lambda k: k.n)
                to = self.pool('town')
                n2 = W.STUFF_MILES[to[0]]
                end = 'train' if rnd('cu', p.n) < .3 else 'court'
                d1 = work_day(yday(4, 28)+self.r.randrange(70)) if end == 'court' else work_day(yday(12, 1)+self.r.randrange(8))
                return end, [d1+1, d1+15 if end == 'court' else 400], dict(b=b, c=c), dict(d1=d1, d2=on(d1+17, 5)), dict(m1=tens(700+self.r.random()*1500, 50), m2=tens(13000+self.r.random()*9000, 500)), dict(n1=c.exact(), n2=n2), dict(to=to)

    def m_strain(self, p, most):
        b = self.spouse(p)
        if b is None or not self.free(b.n, most) or p.exact() < 27 or NOW-p.mates[-1][1] < 4:
            return
        c = next(iter(self.sibs(p)), None) or self.friend(p, 22, no=(b.n,)) or self.friend(p, 22, warm=20, no=(b.n,))
        if c is None or c.hh is p.hh:
            return
        root = None
        for y, kind, k in reversed(p.ev):
            if kind == 'lost_child' and y > 1970:
                g = self.P[k['o']]
                root = [f'{g.g}, that we lost in {y}', f'{y}년에 잃은 {self.T.ko_name(g)[0]}']
            elif kind in ('laid_off', 'shut') and y > 1979:
                root = [f'what being laid off in {y} did to me', f'{y}년에 해고된 뒤로 달라진 저']
            elif kind == 'strike' and k.get('scab'):
                root = [f'that I went in, in {y}, when everybody else was out', f'{y}년 파업 때 혼자 출근한 일']
            elif kind == 'took_in' and k.get('o') is not None and self.P[k['o']].born < p.born and self.P[k['o']].hh is p.hh:
                root = ['three of us at the table, and one of them my '+('mother' if self.P[k['o']].sex == 'f' else 'father'), '한 식탁에 셋이 앉는 것, 그중 하나가 '+('어머니' if self.P[k['o']].sex == 'f' else '아버지')+'인 것']
            if root:
                break
        root = root or self.pool('root', p)
        d1 = on(yday(4, 12)+self.r.randrange(110), 5, 6)
        end = 'left' if rnd('st', p.n) < .22 else 'talk'
        d2 = d1+9
        when = self.r.choice((['Christmas', '크리스마스'], ['the new year', '새해'], ['October', '시월'], ['the summer', '작년 여름'], [f'{self.r.choice((1994, 1995, 1996))}', '']))
        if not when[1]:
            when[1] = when[0]+'년'
        return end, [d2+1 if end == 'left' else d1+1, d1+47], dict(b=b, c=c), dict(d1=d1, d2=d2, d3=on(d1+39, 5)), {}, dict(n1=NOW-p.mates[-1][1]), dict(root=root, what=self.pool('holds', p), when=when, street=self.street(c) if c.n in self.by else ['the other side of town', '도시 반대편'])

    def m_match2(self, p, most):
        if p.exact() < 38 or p.exact() > 72:
            return
        for b in self.kid(p, 18, 31)+self.kid(p, 18, 31, False):
            if not self.free(b.n, most) or b.mates and not b.mates[-1][2]:
                continue
            side = lambda q: q.org if q.org not in ('scottish', 'welsh', 'antipodean') else 'british'
            some = [q for q in self.F.L if q.sex != b.sex and abs(q.exact()-b.exact()) <= 5 and q.exact() >= 18 and side(q) != side(b) and (not q.mates or q.mates[-1][2]) and self.free(q.n, 1) and q.n not in p.kids and (side(q) == 'british') != (side(b) == 'british')]
            if not some:
                return
            c = some[int(rnd('m2', b.n)*len(some))]
            self.F.tie[b.n][c.n] = self.F.tie[c.n][b.n] = ['love', NOW-1, 96]
            of = lambda q: [f'{q.faith.capitalize()}', W.term('faiths', q.faith, 'ko')] if q.faith in ('muslim', 'sikh', 'hindu', 'jewish') else self.people(q)
            d1 = on(yday(4, 13)+self.r.randrange(110), 6)
            when = self.r.choice((['November', '십일월'], ['January', '일월'], ['the autumn', '작년 가을']))
            rel = self.r.choice((['my brother', '형제'], ['the aunts', '이모님들'], ['my mother', '어머니'], ['the whole street', '동네 사람들']))
            if rel[0] == 'my mother' and (p.mo < 0 or self.P[p.mo].died):
                rel = ['the aunts', '이모님들']
            return '', [d1+1, d1+75], dict(b=b, c=c), dict(d0=yday(3, 1)+self.r.randrange(24), d1=d1), {}, {}, dict(cof=of(c), aof=of(p), when=when, rel=rel)

    def people(self, q):
        names = {'british': ('English', '영국'), 'scottish': ('Scottish', '스코틀랜드'), 'welsh': ('Welsh', '웨일스'), 'irish': ('Irish', '아일랜드'), 'jamaican': ('Jamaican', '자메이카'), 'islands': ('West Indian', '카리브해'), 'hongkong': ('Chinese', '중국'), 'chinese_sea': ('Chinese', '중국'), 'cypriot': ('Greek', '그리스계'),
                 'italian': ('Italian', '이탈리아'), 'polish': ('Polish', '폴란드'), 'ghanaian': ('Ghanaian', '가나'), 'nigerian': ('Nigerian', '나이지리아'), 'maltese': ('Maltese', '몰타'), 'vietnamese': ('Vietnamese', '베트남'), 'chilean': ('Chilean', '칠레'), 'hungarian': ('Hungarian', '헝가리'), 'ukrainian': ('Ukrainian', '우크라이나'),
                 'korean': ('Korean', '한국'), 'french': ('French', '프랑스'), 'german': ('German', '독일'), 'portuguese': ('Portuguese', '포르투갈'), 'spanish': ('Spanish', '스페인'), 'filipino': ('Filipino', '필리핀'), 'nordic': ('Norwegian', '노르웨이'), 'baltic': ('Latvian', '라트비아'), 'turkish': ('Turkish', '터키'), 'iranian': ('Persian', '이란'),
                 'kurdish': ('Kurdish', '쿠르드'), 'somali': ('Somali', '소말리아'), 'bosnian': ('Bosnian', '보스니아'), 'yemeni': ('Yemeni', '예멘'), 'antipodean': ('Australian', '호주')}
        return list(names.get(q.org, ('from away', '타지')))

    def m_going(self, p, most):
        for b in self.kid(p, 17, 18):
            t = self.F.tags[b.n]
            if not self.free(b.n, most) or not ('student' in t or b.edu >= 2) or b.job:
                continue
            to = self.pool('town')
            d2 = yday(8, 14)
            end = 'yes' if rnd('go', b.n) < .68 else 'no'
            subj = self.pool('subject')
            return end, [d2, yday(9, 28)], dict(b=b), dict(d1=yday(7, 18)+self.r.randrange(9), d2=d2, d3=yday(9, 27) if end == 'yes' else yday(9, 1)), dict(m1=tens(2900+self.r.random()*900, 50), m2=tens((self.wage(p) or 7000)/52, 1)), {}, \
                dict(uni=to, subj=subj, grade=self.pool('grade'), firm=self.firm(p.job[0]) if p.job else ['the Co-op', '생협'], firm2=self.other_firm(p))

    def m_school(self, p, most):
        for b in self.kid(p, 6, 15):
            if not self.free(b.n, 1) or not b.sch or b.sch[-1][2]:
                continue
            key = b.sch[-1][0]
            staff = [self.by[n] for n, t in sorted(self.T.E[key].staff.items()) if t in ('teacher', 'head', 'infant') and n in self.by and n not in self.busy and n != p.n]
            f = [q for q in self.cls.get(key, ()) if q is not b and abs(q.exact()-b.exact()) <= 1 and q.hh is not b.hh]
            if not staff or not f:
                continue
            small = b.exact() < 11
            q = self.pool('trouble.small' if small else 'trouble.big', b)
            alt = [k for k in (('provost', 'tern', 'northfield', 'stagnes', 'inkerman') if small else ('alder', 'kingsway')) if k != key]
            end = 'ok' if rnd('sc', b.n) < .85 else 'move'
            d1 = work_day(yday(4, 15)+self.r.randrange(55))
            d2 = yday(9, 3)
            if end == 'move':
                d1 = work_day(yday(7, 7)+self.r.randrange(12))
            return end, [d1+1, (d1+45 if end == 'ok' else d2+40)], dict(b=b, c=self.r.choice(staff), f=self.r.choice(f)), dict(d1=d1, d2=d2, d3=on((d1+42 if end == 'ok' else d2+36), 5)), {}, dict(n1=b.exact()), \
                dict(school=self.firm(key), other=self.firm(self.r.choice(alt)), trouble=q[0], mine=q[1], next=q[2], street=self.street(b))

    def m_back_again(self, p, most):
        if p.exact() < 45:
            return
        for b in self.kid(p, 23, 45):
            if not self.free(b.n, most) or b.mates and not b.mates[-1][2] or any(self.P[k].hh is b.hh for k in b.kids):
                continue
            w = self.pool('was_at')
            where = w if isinstance(w[0], str) else w[0] if b.sex == 'f' else w[1]
            ex = [q for q in reversed(b.mates) if q[2]]
            some = self.T.given('british', 'f' if b.sex == 'm' else 'm', b.born+self.r.randrange(-3, 3))
            exn = ['x', some, self.T.ko['british', 'f' if b.sex == 'm' else 'm', some], 'f' if b.sex == 'm' else 'm', b.born, 'ex'] if not ex else ex[0][0]
            end = 'stay' if not self.late(b, 'back', .25) else 'go'
            d1 = work_day(yday(5, 1)+self.r.randrange(90)) if end == 'stay' else work_day(yday(11, 20)+self.r.randrange(9))
            return end, [d1+1, d1+75], dict(b=b, ex=exn), dict(d0=yday(1, 10)+self.r.randrange(60), d1=d1, d2=yday(12, 27), d3=on(d1+72, 6)), dict(m1=15+5*self.r.randrange(4), m2=tens(700+self.r.random()*2600, 10)), dict(n1=b.exact()), dict(where=where, room=self.pool('room_now'), street=self.street(p), street2=self.any_street(p))

    def m_leaving(self, p, most):
        if not p.job or not 22 <= p.exact() <= 52 or NOW-p.job[2] < 2 or p.job[1] in SHOPS or TITLES[p.job[1]]['pay'] < 2:
            return
        b = self.spouse(p)
        if b is not None and not self.free(b.n, most):
            return
        up = [self.by[k] for k in (p.mo, p.fa) if k in self.by and k not in self.busy and self.by[k].hh is not p.hh]
        c2 = None
        if b is not None:
            c2 = next((self.by[k] for k in (b.mo, b.fa) if k in self.by and k not in self.busy), None) or self.friend(b, 18, no=(p.n,))
        to = self.pool('far_place')
        end = 'stay' if not self.late(p, 'leaving', .3) else 'go'
        if b is None and up:
            b_ = None
        d1 = work_day(yday(4, 18)+self.r.randrange(80)) if end == 'stay' else work_day(yday(10, 10)+self.r.randrange(30))
        c = up[0] if up else self.friend(p, 40)
        if b is None:
            b = self.friend(p, 20) if c is None else None
        if b is None and c is None:
            return
        b = b or c
        if not self.free(b.n, most):
            return
        return end, [d1+1, d1+60 if end == 'stay' else yday(12, 10)], dict(b=b, c=c, c2=c2), dict(d0=yday(3, 6)+self.r.randrange(21), d1=d1, d2=yday(12, 29), d3=yday(12, 29)), dict(m1=tens(self.wage(p)*(1.3+.5*self.r.random()), 500)), dict(n1=c.exact() if c is not None else None), \
            dict(t=self.title(p.job[1], p), to=to, street=self.street(c if c is not None else p))

    def m_shares2(self, p, most):
        if p.exact() < 30 or 'gen1' in self.F.tags[p.n]:
            return
        sib = [q for q in self.sibs(p) if self.free(q.n, most) and q.exact() > 24]
        who = [self.P[k] for k in (p.mo, p.fa) if k >= 0 and self.P[k].died and self.P[k].died < 1996]
        if not sib or not who:
            return
        b = self.r.choice(sib)
        m1 = tens(1100+self.r.random()*900, 10)
        want, want2 = self.pool('want', p), self.pool('want', b)
        if want == want2:
            want2 = self.pool('want', b)
        end = 'split' if rnd('sh', p.n) < .55 else 'row'
        d1 = yday(6, 2)
        y1 = max(p.born, min(who[0].died-1, p.born+6))
        return end, [d1+4+self.r.randrange(9), d1+60+self.r.randrange(30)], dict(b=b, who=who[0]), dict(d1=d1, d2=work_day(d1+55)), dict(m1=m1, m2=m1//2), dict(y1=y1), dict(bank=['Savings Bank', '저축은행'], want=want, want2=want2)

    def m_visa(self, p, most):
        if not p.came or p.came[0] < 1983 or 'gen1' not in self.F.tags[p.n] or p.exact() < 24:
            return
        left = self.stayed(p)
        if not left:
            return
        rel = left[int(rnd('vr', p.n)*len(left))]
        b = self.relative(p, rel)
        c = self.friend(p, 18) or self.spouse(p)
        if c is None:
            return
        words = {'mother': ['son' if p.sex == 'm' else 'daughter', '아들' if p.sex == 'm' else '딸'], 'sister': ['brother' if p.sex == 'm' else 'sister', '형제' if p.sex == 'm' else '자매'], 'brother': ['brother' if p.sex == 'm' else 'sister', '형제' if p.sex == 'm' else '누이']}[rel]
        d1 = work_day(yday(4, 20)+self.r.randrange(50))
        d2 = work_day(d1+110+self.r.randrange(30))
        end = 'yes' if rnd('vs', p.n) < .45 else 'no'
        return end, [d1+1, d2-20 if end == 'yes' else d2+1], dict(b=b, c=c), dict(d1=d1, d2=d2), dict(m1=tens(280+self.r.random()*700, 10)), dict(n1=NOW-b[4], y1=max(b[4]+4, min(p.came[0], p.came[0]-1-self.r.randrange(4)))), dict(kin=words, **{'from': self.origin(p)})

    def m_back_home(self, p, most):
        if not p.came or 'gen1' not in self.F.tags[p.n] and p.org != 'irish' or p.exact() < 28 or p.org in ('british', 'scottish', 'welsh'):
            return
        if not (p.mo < 0 and p.exact() < 66):
            return
        b = self.relative(p, 'mother')
        if NOW-b[4] > 96:
            return
        c = self.relative(p, 'brother' if rnd('bh', min([p.n]+[q.n for q in self.T.siblings(p)])) < .5 else 'sister')
        d0 = yday(3, 1)+self.r.randrange(24)
        far = p.org in ('irish', 'french', 'german', 'nordic', 'spanish', 'portuguese', 'italian', 'maltese', 'polish')
        end = 'send' if rnd('bs', p.n) < .7 else 'go'
        d1 = work_day(yday(4, 11)+self.r.randrange(24)) if end == 'send' else yday(11, 1)+self.r.randrange(20)
        d2 = d1+17+self.r.randrange(30)
        return end, [d1+1 if end == 'send' else d1-14, d2+1], dict(b=b, c=c), dict(d0=d0, d1=d1, d2=d2), dict(m1=tens(110+self.r.random()*110, 10) if far else tens(420+self.r.random()*300, 10)), dict(y1=max(p.came[0], NOW-2-self.r.randrange(9))), dict(street=self.street(p), **{'from': self.origin(p)})

    def m_adopted(self, p, most):
        if 'adopted' not in self.F.tags[p.n] and not (p.mo < 0 and p.fa < 0 and p.org == 'british' and 24 < p.exact() < 55 and rnd('ad2', p.n) < .25):
            return
        g = self.T.given('british', p.sex, p.born, (p.g,))
        b = self.spouse(p)
        d0 = yday(2, 1)+self.r.randrange(40)
        v = self.r.choice(('Marsh End', 'Shipley Halt', 'St Orrin', 'Netherfold', 'Coldharbour'))
        d = DAY+dt.timedelta(p.day)
        d1 = yday(5, 1)+self.r.randrange(60)
        d2 = d1+40
        return '', [d1+20, d2+1], dict(b=b), dict(d0=d0, d1=d1, d2=d2), {}, dict(y1=p.born, n1=4+self.r.randrange(9)), dict(name=[g, self.T.ko['british', p.sex, g]], place=[v, W.term('places', v, 'ko')], day=[f'{d.day} {M.MONTHS[d.month-1]}', f'{d.month}월 {d.day}일'])

    # ================================================================================================ the house and the money
    def m_arrears(self, p, most):
        t = self.F.tags[p.n]
        if not ('poor' in t or 'poorish' in t) or p.exact() < 20 or p is not self.T.head(p.hh) and self.T.mate(p) is None or self.T.U[p.hh.unit][0] in ('care', 'mission', 'boat'):
            return
        b = next((self.by[k] for k in (p.mo, p.fa) if self.free(k, most) and self.by[k].hh is not p.hh), None) or next((q for q in self.sibs(p) if q.born < p.born-3 and self.free(q.n, most) and q.hh is not p.hh), None)
        end = 'stay' if not self.late(p, 'arrears', .16) else 'lose'
        d1 = work_day(yday(4, 14)+self.r.randrange(50)) if end == 'stay' else work_day(yday(11, 24)+self.r.randrange(6))
        n1 = 3+self.r.randrange(4)
        rent = tens(150+self.r.random()*130, 1)
        m1 = n1*rent
        tower = int(rnd('fl', p.n)*len(self.T.towers))
        flat = BLOCKS[tower % len(BLOCKS)]
        return end, [d1+1, d1+95 if end == 'stay' else 400], dict(b=b), dict(d0=yday(3, 1)+self.r.randrange(24), d1=d1, d2=yday(12, 29)), dict(m1=m1, m2=tens(m1*.4, 10), m3=8+self.r.randrange(9), m4=tens(m1*.35, 1)), dict(n1=n1), \
            dict(what=['mortgage', '대출금'] if 'owner' in t else ['rent', '집세'], why=self.pool('behind', p), thing=self.pool('treasure', p), flat=[f'a flat in {flat}', W.term('blocks', flat, 'ko')], street=self.street(p), when=month(d1+200))

    def m_offer(self, p, most):
        u = self.T.U[p.hh.unit][0]
        if u not in ('tower', 'flat', 'house') or 'owner' in self.F.tags[p.n] or p.exact() < 21 or self.F.tags[p.n] & {'rich'}:
            return
        weak = [q for q in p.hh.who if q is not p and (q.exact() < 12 or 'chest' in self.F.tags[q.n]) and q.n not in self.busy]
        c = self.near(p)
        if not c:
            return
        tower = int(rnd('of', p.n)*len(self.T.towers))
        if u == 'tower' and self.F.at[p.n][4][1] == tower:
            tower = (tower+1) % len(self.T.towers)
        flat = BLOCKS[tower % len(BLOCKS)]
        end = 'wait' if not self.late(p, 'offer', .2) else 'go'
        d1 = work_day(yday(4, 10)+self.r.randrange(80)) if end == 'wait' else work_day(yday(12, 1)+self.r.randrange(9))
        return end, [d1, d1+55 if end == 'wait' else 400], dict(b=weak[0] if weak else None, c=c[0]), dict(d1=d1, d2=work_day(d1+53)), {}, dict(y1=max(p.hh.since, 1989+self.r.randrange(5)), n1=5+self.r.randrange(24), n2=3+self.r.randrange(5), n3=2+self.r.randrange(7), n4=180+self.r.randrange(700)), \
            dict(fault=self.pool('fault', p), visit=self.pool('visit'), drip=self.pool('drip'), street=self.street(p), addr=self.addr(p.hh.unit), flat=[flat, W.term('blocks', flat, 'ko')])

    def m_wall2(self, p, most):
        a = self.F.at[p.n]
        if self.T.U[p.hh.unit][0] not in ('house', 'semi', 'village') or p.exact() < 35 or p is not self.T.head(p.hh) and rnd('wh', p.n) < .5:
            return
        some = [q for q in self.near(p) if self.T.U[q.hh.unit][0] in ('house', 'semi', 'village') and self.free(q.n, most) and q.exact() > 32 and self.F.at[q.n][0] == a[0]]
        if not some:
            return
        b = min(some, key=lambda q: abs(self.F.at[q.n][1]-a[1]))
        y1 = max(p.hh.since, b.hh.since)
        if y1 > 1992:
            return
        end = 'tea' if rnd('wl', p.n) < .6 else 'law'
        d1 = yday(4, 9)+self.r.randrange(60)
        return end, [d1+1, d1+66], dict(b=b), dict(d0=yday(2, 15)+self.r.randrange(12), d1=d1, d2=yday(3, 5)+self.r.randrange(20)), dict(m1=tens(240+self.r.random()*700, 10), m2=tens(45+self.r.random()*40, 5), m3=tens(420+self.r.random()*900, 10)), dict(y1=y1, y2=min(1996, y1+2+self.r.randrange(max(1, 1995-y1)))), dict(plants=self.pool('plants'), street=self.street(p))

    def m_loan(self, p, most):
        if p.exact() < 19:
            return
        some = [self.by[n] for n, t in sorted(self.F.tie[p.n].items()) if t[2] >= 40 and self.free(n, most) and self.by[n].exact() > 18]
        if not some and self.last:
            some = [q for q in [self.friend(p, 19)] if q is not None]
        if not some:
            return
        b = self.r.choice(some)
        c = self.friend(p, 18, warm=20, no=(b.n,))
        end = 'paid' if rnd('ln', p.n) < .55 else 'gone'
        d1 = on(yday(4, 11)+self.r.randrange(60), 4)
        pub = ['the pub', '술집'] if {'pub', 'drinker'} & self.F.tags[p.n] and {'pub', 'drinker'} & self.F.tags[b.n] else ['the cafe on '+(s := self.any_street(p))[0], s[1]+' 카페']
        return end, [d1+1, d1+40], dict(b=b, c=c), dict(d0=yday(2, 1)+self.r.randrange(50), d1=d1, d2=d1+38), dict(m1=tens(60+self.r.random()**2*700, 10), m2=round(1+self.r.random()*7, 2)), dict(y1=self.F.tie[p.n][b.n][1] if b.n in self.F.tie[p.n] else 1995), dict([('for', self.pool('loan_for'))], need=self.pool('loan_need'), avoid=self.pool('avoid'), pub=pub, street=self.any_street(p))

    def m_tick(self, p, most):
        if 'bets' not in self.F.tags[p.n] or p.exact() < 21:
            return
        b = self.spouse(p)
        if b is None or not self.free(b.n, most):
            return
        pubs = [e for e in self.T.E.values() if e.trade == 'pub']
        e = pubs[int(rnd('tp', p.n)*len(pubs))]
        end = 'told' if rnd('tk', p.n) < .65 else 'hid'
        d1 = on(yday(4, 11)+self.r.randrange(40), 4)
        n1 = 9+self.r.randrange(6)
        m1 = tens(320+self.r.random()*900, 10)
        return end, [d1+1, d1+7*n1], dict(b=b), dict(d1=d1), dict(m1=m1, m2=tens(m1*.3, 10), m3=tens(m1*.35, 10), m4=tens(m1*1.6, 10)), dict(n1=n1), dict(pub=[e.en, W.term('signs', e.en, 'ko')], thing=self.pool('treasure', p), street=self.any_street(p), when=self.r.choice((['Christmas', '크리스마스'], ['the new year', '새해'], ['November', '십일월'])))

    def m_operation(self, p, most):
        if p.exact() < 24:
            return
        op = self.pool('op', p)
        b = self.spouse(p) or self.friend(p, 20)
        if b is None or not self.free(b.n, most):
            return
        dep = next((q for q in p.hh.who if q.n != p.n and q is not b and (q.exact() < 13 or q.exact() > 79) and q.n not in self.busy), None)
        lost = [q for q in [self.P[k] for k in (p.mo, p.fa) if k >= 0]+self.T.siblings(p) if q.died and q.died > 1950 and q.why in ('heart', 'illness', 'cancer', '')]
        who = lost[0] if lost else None
        docs = [self.by[n] for n in self.doctors if self.by[n].job[1] == 'doctor'] or [self.by[n] for n in self.doctors]
        doc = docs[int(rnd('op', p.n)*len(docs))]
        end = 'done' if rnd('od', p.n) < .55 else 'late'
        d1 = work_day(yday(4, 16)+self.r.randrange(120))
        d2 = work_day(d1+70)
        clinic = self.r.choice((['the clinic out at Coldharbour', '콜드하버 병원'], ['the private place on the Marsh End road', '마시엔드 길 개인 병원']))
        return end, [d1+1, d1+60 if end == 'done' else d2+1], dict(b=b, e=dep, who=who), dict(d0=yday(2, 3)+self.r.randrange(40), d1=d1, d2=d2, d3=d1+58), dict(m1=tens(1900+self.r.random()*3000, 50)), dict(y1=1994+self.r.randrange(3), y2=who.died if who is not None else None, n1=5+self.r.randrange(28), n2=11+self.r.randrange(160)), \
            dict(op=[f'my {op[0][0]}' if False else op[0][0], op[0][1]], cant=op[1], can=op[2], doc=['Dr '+doc.s, self.T.ko_name(doc)[1]+' 선생님'], firm=clinic, fund=self.pool('fund', p))

    def m_big_house(self, p, most):
        if p.exact() < 66 or self.T.U[p.hh.unit][0] not in ('house', 'semi', 'village') or len(p.hh.who) > 1:
            return
        late = next((self.P[q[0]] for q in reversed(p.mates) if q[4] == 'd'), None)
        if late is None:
            return
        kids = [q for q in self.kid(p, 25, 70, False) if self.free(q.n, most)]
        b = kids[0] if kids else None
        c = self.friend(p, 55, no=(b.n,) if b else ()) or self.friend(p, 40, warm=20, no=(b.n,) if b else ())
        there = self.r.choice((['Belvedere House', '벨비디어 요양원'], ['Larchmount', '라치마운트 요양원'], ['the sheltered flats behind St Agnes', '세인트애그니스 뒤 노인 아파트']))
        end = 'stay' if not self.late(p, 'bighouse', .22) else 'go'
        d1 = work_day(yday(4, 28)+self.r.randrange(80)) if end == 'stay' else work_day(yday(11, 10)+self.r.randrange(20))
        return end, [d1-6, d1+60 if end == 'stay' else 400], dict(b=b, c=c, late=late), dict(d1=d1, d2=yday(12, 29), d3=d1+58), {}, dict(y1=late.died, n1=5+int(rnd('rm', p.n)*3)), dict(street=self.street(p), there=there, thing=self.pool('heirloom'))

    def m_pension(self, p, most):
        t = self.F.tags[p.n]
        if p.exact() < 68 or p.job or not (t & {'poor', 'poorish'} or self.last) or self.T.U[p.hh.unit][0] in ('care', 'mission'):
            return
        b = next(iter(self.near(p)), None) or self.friend(p, 20, warm=15)
        if b is None:
            return
        d1 = work_day(yday(4, 11)+self.r.randrange(70))
        end = 'yes' if rnd('pe', p.n) < .6 else 'no'
        pay = 62+int(rnd('pn', p.n)*24)+.45
        return end, [d1+2, d1+55], dict(b=b), dict(d1=d1, d2=work_day(d1+24), d3=on(d1+53, 4)), dict(m1=pay, m2=tens(78+self.r.random()*70, 1), m3=round(6+self.r.random()*14, 1)+.05, m4=tens(420+self.r.random()*900, 5), m5=tens(35+self.r.random()*190, 5)), dict(y1=1940+self.r.randrange(30)), dict(bill=self.pool('bill'), thing=self.pool('dear', p), street=self.any_street(p))

    def m_fees(self, p, most):
        if self.T.U[p.hh.unit][0] != 'care':
            return
        c = [q for q in self.F.L if q is not p and self.T.U[q.hh.unit][0] == 'care' and self.T.U[q.hh.unit][5][1] == self.T.U[p.hh.unit][5][1] and q.n not in self.busy]
        k = [self.P[k] for k in p.kids if k in self.by and k not in self.busy]
        k = k or [q for q in self.sibs(p)] or [q for s in self.T.siblings(p) for q in [self.P[z] for z in s.kids] if q.n in self.by and q.n not in self.busy]
        past = [h for h in p.homes[:-1] if h[0] is not None and h[0] >= 0]
        if not c or not past:
            return
        b = k[0] if k else self.friend(p, 20, warm=10)
        if b is None:
            return
        a = self.F.where(past[-1][0])
        st = self.F.streets[a[0]] if a[0] >= 0 else None
        d1 = on(yday(4, 19)+self.r.randrange(90), 5)
        home = self.T.U[p.hh.unit][5][1]
        return '', [d1+1, d1+90], dict(b=b, c=self.r.choice(c)), dict(d1=d1), dict(m1=tens(270+self.r.random()*70, 5), m2=tens(33000+self.r.random()*30000, 500)), {}, dict(home=[['Belvedere House', '벨비디어 요양원'], ['Larchmount', '라치마운트 요양원']][home], street=[st, W.term('streets', st, 'ko')] if st else ['Dock Road', W.term('streets', 'Dock Road', 'ko')], thing=self.pool('heirloom'))

    def m_street(self, p, most):
        a = self.F.at[p.n]
        if a[0] < 0 or p.exact() < 24 or p.exact() > 86:
            return
        st = a[0]
        if st not in self.schemes:
            if len(self.schemes) >= 40:
                return
            if any(abs(st-q) < 2 for q in self.schemes):
                return
            q = self.pool('scheme')
            d1 = on(yday(4, 15)+self.r.randrange(80), 1, 2, 3)
            self.schemes[st] = dict(q=q, d1=d1, d2=work_day(d1+44), end='won' if self.r.random() < .5 else 'lost', used=0)
        f = self.schemes[st]
        if f['used'] >= 5:
            return
        c = self.near(p)
        if not c or NOW-p.hh.since < 3:
            return
        f['used'] += 1
        s = self.F.streets[st]
        return f['end'], [f['d1']+1, f['d2']+1], dict(b=c[0]), dict(d1=f['d1'], d2=f['d2']), {}, dict(y1=max(p.hh.since, p.homes[-1][1] if p.homes else 0, p.born), n1=6+self.r.randrange(40), n2=34+st % 50, n3=5+st % 9), dict(scheme=f['q'][0], harm=f['q'][1], thing=f['q'][2], street=[s, W.term('streets', s, 'ko')])

    def m_start_up(self, p, most):
        if not p.job or not 23 <= p.exact() <= 52 or NOW-p.job[2] < 3 or p.job[1] in SHOPS or p.job[0] in ('own', 'market'):
            return
        b = self.spouse(p)
        if b is not None and b.n in self.busy:
            b = None
        c = [q for q in self.mates(p) if q is not b]
        if not c:
            return
        who = next((self.by[k] for k in (p.fa, p.mo) if k in self.by and k not in self.busy), None)
        d1 = work_day(yday(4, 21)+self.r.randrange(70))
        end = 'no' if not self.late(p, 'startup', .35) else 'go'
        if end == 'go':
            d1 = work_day(yday(10, 20)+self.r.randrange(20))
        n3 = 5+self.r.randrange(20)
        return end, [d1+1, d1+70 if end == 'no' else 400], dict(b=b, c=self.r.choice(c), who=who), dict(d1=d1, d2=d1+60), dict(m1=tens(700+self.r.random()*2300, 50), m2=tens(210+self.r.random()*240, 10)), dict(n1=NOW-p.job[2], n2=p.exact()+1, n3=n3, n4=n3-1), \
            dict(idea=self.pool('idea', p), firm=self.firm(p.job[0]), street=self.any_street(p), bank=['Savings Bank', '저축은행'])

    # ================================================================================================ what comes to anybody
    def m_witness(self, p, most):
        if not 19 <= p.exact() <= 78:
            return
        b = self.friend(p, 18, 80, warm=30)
        if b is None or not self.free(b.n, most):
            return
        c = self.friend(p, 18, 80, warm=20, no=(b.n,)) if rnd('wt', p.n) < .5 else None
        d1 = work_day(yday(4, 14)+self.r.randrange(80))
        return ('said' if rnd('ws', p.n) < .6 else 'dark'), [d1+1, d1+45], dict(b=b, c=c), dict(d0=yday(2, 7)+self.r.randrange(40), d1=d1, d2=d1+40), {}, {}, dict(what=self.pool('seen'), errand=self.pool('errand', p), street=self.street(p), street2=self.any_street(p))

    def m_old_flame(self, p, most):
        if p.exact() < 52 or self.T.mate(p) is not None or p.org not in ('british', 'scottish', 'welsh', 'irish', 'jewish', 'italian'):
            return
        b = self.friend(p, 40, warm=30) or next(iter(self.sibs(p)), None)
        if b is None or not self.free(b.n, most):
            return
        sex = 'f' if p.sex == 'm' else 'm'
        g = self.T.given('british', sex, p.born+self.r.randrange(-3, 4))
        y1 = max(p.born+18, min(1968, p.born+18+self.r.randrange(8)))
        d1 = on(yday(4, 23)+self.r.randrange(80), 2, 3, 4)
        return ('went' if rnd('of', p.n) < .65 else 'didnt'), [d1+1, d1+50], dict(b=b), dict(d1=d1), {}, dict(y1=y1, n1=NOW-y1), \
            dict(name=[g, self.T.ko['british', sex, g]], to=self.pool('town'), event=self.pool('visit_for'), place=self.pool('meet_at'), hide=self.pool('hidden'), cover=self.pool('cover'), wear=self.pool('wear'), knew=self.pool('knew'))

    def m_club_room(self, p, most):
        for key in self.F.club.get(p.n, ()):
            c = next(z for z in CLUBS if z[0] == key)
            if p.exact() < 24 or c[8][1] < 30 or key in self.rooms:
                continue
            some = [self.by[n] for n in self.F.members[key] if n != p.n and self.free(n, most) and self.by[n].exact() > 22]
            if not some:
                continue
            self.rooms.add(key)
            d1 = work_day(yday(4, 15)+self.r.randrange(60))
            tin = tens(240+self.r.random()*700, 5)
            return ('stay' if rnd('cr', p.n) < .6 else 'join'), [d1+1, d1+50], dict(b=self.r.choice(some)), dict(d1=d1, d2=on(d1+48, 5)), \
                dict(m1=tens(300+self.r.random()*600, 10), m2=tin, m3=tens(tin*1.3, 5), m4=tens(70+self.r.random()*300, 5)), dict(y1=1948+self.r.randrange(40), n1=len(self.F.members[key])), \
                dict(club=[c[2], c[3]], when=self.r.choice((['November', '십일월'], ['January', '일월'])))

    def m_lodger(self, p, most):
        if self.T.U[p.hh.unit][0] not in ('house', 'semi', 'village', 'over', 'pub') or p.exact() < 38 or len(p.hh.who) > 2 or self.kid(p, 0, 15):
            return
        b = self.friend(p, 30) or next(iter(self.near(p)), None)
        if b is None or not self.free(b.n, most):
            return
        sex = self.r.choice('mmf')
        s = self.r.choice(self.T.names['british']['s'])[0]
        rent = 32+self.r.randrange(24)
        d1 = work_day(yday(4, 11)+self.r.randrange(60))
        return ('stay' if rnd('lo', p.n) < .6 else 'gone'), [d1+1, d1+45], dict(b=b), dict(d1=d1, d2=d1+42), dict(m1=rent, m2=rent*4+20, m3=rent+8), dict(y1=max(p.hh.since, 1989+self.r.randrange(7))), \
            dict(name=[('Mr ' if sex == 'm' else 'Miss ')+s, self.T.ko['british', 's', s]+' 씨'], addr=self.addr(p.hh.unit), bill=self.pool('bill'), to=self.pool('town'))

    def m_grandkids(self, p, most):
        if p.exact() < 48:
            return
        for b in self.kid(p, 22, 48, False)+self.kid(p, 22, 48):
            if not self.free(b.n, most):
                continue
            row = next((q for q in reversed(b.mates) if q[2] >= 1990 and q[4] in ('v', 's')), None)
            if row is None:
                continue
            ex = self.P[row[0]]
            kid = next((self.P[k] for k in b.kids if k in ex.kids and k not in self.by and not self.P[k].died and self.P[k].out and 3 <= self.P[k].exact() <= 13), None)
            if kid is None or ex.n in self.by or ex.died:
                continue
            d1 = on(yday(4, 19)+self.r.randrange(80), 5)
            return '', [d1+1, d1+40], dict(b=b, c=kid, ex=ex), dict(d1=d1, d2=d1+36), {}, dict(n1=kid.exact(), n2=max(2, NOW-row[2])), dict(when=[str(row[2]), f'{row[2]}년'], to=self.pool('town'))

    def m_promise(self, p, most):
        late = [self.P[q[0]] for q in reversed(p.mates) if q[4] == 'd' and self.P[q[0]].died >= 1978]+[self.P[k] for k in (p.mo, p.fa) if k >= 0 and self.P[k].died >= 1980]
        if not late or p.exact() < 26:
            return
        late = late[0]
        b = next((self.by[k] for k in p.kids if k in self.by and k not in self.busy and self.by[k].exact() > 17), None) or next(iter(self.sibs(p)), None) or self.friend(p, 20)
        if b is None:
            return
        q = self.pool('deed')
        d1 = yday(4, 18)+int(rnd('pd', late.n)*110)
        return ('did' if rnd('pr', p.n) < .6 else 'not'), [d1+1, d1+60], dict(b=b, late=late), dict(d1=d1, d2=d1+58), {}, dict(y1=late.died), dict(deed=q[0], thing=q[1], street=self.street(p))

    def m_wish(self, p, most):
        if p.exact() < 80:
            return
        b = next((q for q in self.kid(p, 25, 75, False)+self.kid(p, 25, 75)+self.near(p) if self.free(q.n, 3)), None) or self.friend(p, 20, warm=10)
        if b is None:
            b = next((q for q in self.F.L if q.job and q.job[1] in ('home_help', 'care') and self.free(q.n, 3) and rnd('ca', q.n, p.n) < .3), None)
        if b is None:
            return
        d1 = work_day(yday(4, 14)+self.r.randrange(80))
        return '', [d1+1, d1+60], dict(b=b), dict(d1=d1), {}, dict(n1=p.exact()), dict(thing=self.pool('dear', p), street=self.street(p))

    def m_licence(self, p, most):
        if p.exact() < 71 or 'car' not in self.F.tags[p.n]:
            return
        b = next((q for q in self.kid(p, 25, 70, False)+self.kid(p, 25, 70) if self.free(q.n, most)), None) or self.friend(p, 40)
        if b is None or not self.free(b.n, most):
            return
        doc = self.by[self.doctors[int(rnd('gp', p.n)*len(self.doctors))]]
        d1 = work_day(yday(4, 21)+self.r.randrange(70))
        d = self.r.randrange(6)
        return ('lost' if rnd('li', p.n) < .6 else 'kept'), [d1, on(d1+30, d)+1], dict(b=b), dict(d0=yday(2, 20)+self.r.randrange(30), d1=d1, d2=on(d1+30, d)), {}, dict(y1=p.born+20+self.r.randrange(14)), \
            dict(doc=['Dr '+doc.s, self.T.ko_name(doc)[1]+' 선생님'], place=self.pool('drive_to'), street2=self.any_street(p), day=list(WEEK[d]))

    def m_night_class(self, p, most):
        if not p.job or not 24 <= p.exact() <= 58 or p.edu > 1 or self.T.E[p.job[0]].kind == 'none':
            return
        b = self.spouse(p) or self.friend(p, 20)
        c = [self.by[n] for n, t in sorted(self.T.E['college'].staff.items()) if t == 'lecturer' and n in self.by and n not in self.busy and n != p.n]
        if b is None or not c:
            return
        y1 = next((y for y, kind, k in p.ev if kind == 'left_school'), p.born+15)
        d = self.r.randrange(4)
        d1 = on(yday(4, 14)+self.r.randrange(50), d)
        return ('stuck' if rnd('nc', p.n) < .6 else 'quit'), [d1+1, yday(7, 4)+self.r.randrange(12)], dict(b=b, c=self.r.choice(c)), dict(d1=d1, d2=yday(7, 3)), dict(m1=14+self.r.randrange(22)), dict(y1=y1, n1=p.exact()), \
            dict(subj=self.pool('course'), found=self.pool('found'), firm=self.firm(p.job[0]), day=list(WEEK[d]))

    # ================================================================================================ the young
    def m_first_job(self, p, most):
        if not p.job or not 16 <= p.exact() <= 20 or p.job[1] == 'saturday' or p.job[2] < NOW-1 or p.jobs:
            return
        up = [q for q in self.mates(p) if q.exact() > 28 and q.hh is not p.hh]
        if not up:
            return
        kin = [q for k in (p.mo, p.fa) if k >= 0 for q in self.T.siblings(self.P[k]) if q.n in self.by and q.n not in self.busy and q.job]
        rel = (['aunt', '이모'] if kin[0].sex == 'f' else ['uncle', '삼촌']) if kin else ['dad', '아빠'] if p.fa in self.by else ['neighbour', '이웃']
        end = 'kept' if not self.late(p, 'firstjob', .25) else 'out'
        d1 = work_day(yday(4, 25)+self.r.randrange(60)) if end == 'kept' else work_day(yday(12, 1)+self.r.randrange(15))
        lad = self.T.given('british', 'm', 1980, (p.g,))
        do = self.pool('doing_it', p)
        return end, [d1, d1+90 if end == 'kept' else 400], dict(b=self.r.choice(up), f=self.friend(p, 15, 24, warm=20)), dict(d1=d1, d2=yday(12, 30)), dict(m1=tens(78+self.r.random()*55, 1), m2=tens(9+self.r.random()*60, 1)), {}, \
            dict(firm=self.firm(p.job[0]), firm2=self.firm(kin[0].job[0]) if kin and self.T.E[kin[0].job[0]].kind != 'none' else self.other_firm(p), rel=rel, fetch=self.pool('fetch'), do=do, trip=self.pool('lads_trip'), behind=self.pool('hide'), when=['August', '팔월'], o2=['a lad called '+lad, self.T.ko['british', 'm', lad]])

    def m_own_room(self, p, most):
        if not p.job and not self.last or p.job and p.job[1] == 'saturday' or not (16 if self.last else 17) <= p.exact() <= 24 or p.mates or p.kids:
            return
        b = next((self.by[k] for k in (p.mo, p.fa) if k in self.by and self.by[k].hh is p.hh and self.free(k, most)), None)
        if b is None and self.last:
            b = next((o for o in p.hh.who if o.exact() > 21 and self.free(o.n, 9)), None) or self.friend(p, 25)
        if b is None:
            return
        pay = self.wage(p)/52 if p.job else 44
        s2 = self.any_street(p)
        d1 = work_day(yday(4, 14)+self.r.randrange(80))
        return '', [d1+1, d1+80], dict(b=b), dict(d0=yday(2, 24)+self.r.randrange(32), d1=d1), dict(m1=tens(26+self.r.random()*16, 1), m2=tens(pay*.82, 1), m3=tens(12+self.r.random()*13, 1)), \
            dict(n1=p.exact(), n2=30), dict(street=self.street(p), street2=s2, firm=['the college', '학교'] if not p.job else self.firm(p.job[0]) if self.T.E[p.job[0]].kind != 'none' else ['work', '일터'])

    def first_chance(self, p):
        """For somebody young with no family and no friend here yet: looking for work, or saving for something."""
        m = self.m_own_room(p, 9) or self.m_first_job(p, 9)
        if m:
            self.put(p, 'own_room' if 'street2' in m[6] else 'first_job', m)
            return True
        key = 'seek' if p.exact() > 17 or self.F.status(p) != 'school' and p.exact() > 15 else 'saving'
        m = getattr(self, 'm_'+key)(p, 9) if key == 'saving' or not p.job else None
        if m is None and p.exact() > 15:
            for key in ('loan', 'night_class', 'promise', 'start_up', 'nan', 'move_up', 'saving'):
                m = getattr(self, 'm_'+key)(p, 9)
                if m:
                    break
        if m:
            self.put(p, key, m)
        return bool(m)

    def m_exams(self, p, most):
        a = p.exact()
        if a not in (15, 16, 17, 18) or self.F.status(p) not in ('school', 'student') or not p.sch:
            return
        big = a >= 17
        if a == 16 and (p.born, p.day) < (1980, 243):
            return
        b = next((self.by[k] for k in (p.mo, p.fa) if k in self.by and self.free(k, most) and self.by[k].hh is p.hh), None)
        if b is None:
            b = next((self.by[k] for k in (p.mo, p.fa) if k in self.by and k not in self.busy), None)
            if b is None or not self.free(b.n, 2):
                return
        if not big and (p.born, p.day) >= (1981, 243):
            return
        key = p.sch[-1][0]
        c = [self.by[n] for n, t in sorted(self.T.E[key].staff.items()) if t in ('teacher', 'head', 'lecturer') and n in self.by and n not in self.busy and n not in (p.mo, p.fa)]
        if not c:
            return
        end = 'pass' if rnd('ex', p.n) < .68 else 'fail'
        d1 = work_day(yday(6, 3)+self.r.randrange(6))
        d2 = yday(8, 14) if big else yday(8, 21)
        return end, [d1+1, d2, d2+80 if end == 'fail' else d2+30], dict(b=b, c=self.r.choice(c)), dict(d1=d1, d2=d2), {}, dict(n1=3 if big else 9), dict(subj=self.pool('exam.big' if big else 'exam'), plan=self.pool('plan.big' if big else 'plan', p), really=self.pool('really', p), firm=self.other_firm(p))

    def m_move_up(self, p, most):
        if not (1985, 243) <= (p.born, p.day) < (1986, 243) or not p.sch or p.sch[-1][2]:
            return
        key = p.sch[-1][0]
        some = [q for q in self.cls.get(key, ()) if q is not p and (1985, 243) <= (q.born, q.day) < (1986, 243) and self.free(q.n, 1)]
        if not some:
            return
        b = self.r.choice(some)
        up = ['alder', 'kingsway']
        self.r.shuffle(up)
        c = [self.by[n] for n, t in sorted(self.T.E[key].staff.items()) if t in ('teacher', 'head') and n in self.by and n not in self.busy]
        if not c:
            return
        f = self.T.given('british', p.sex, 1986, (p.g, b.g))
        d3 = on(yday(10, 11)+self.r.randrange(30), 5)
        return '', [yday(8, 28), yday(9, 12), d3+1], dict(b=b, c=self.r.choice(c)), dict(d1=yday(7, 23), d2=yday(9, 3), d3=d3), {}, {}, dict(school=self.firm(up[0]), other=self.firm(up[1]), thing=self.pool('together'), f=[f, self.T.ko['british', p.sex, f]])

    def m_saving(self, p, most):
        if not 6 <= p.exact() <= (13 if most < 9 else 18):
            return
        q = self.pool('toy', p)
        price = float(q[1][0])
        c = next((self.by[k] for k in (p.mo, p.fa) if k in self.by and self.by[k].hh is p.hh), None) or next((o for o in p.hh.who if o.exact() > 25), None)
        b = self.friend(p, 5, 15)
        if c is None or b is None:
            return
        who = next((self.by[k] for j in (p.mo, p.fa) if j >= 0 for k in (self.P[j].mo, self.P[j].fa) if k in self.by), None) or c
        got = round(price*(.3+.35*self.r.random()), 2)
        d1 = yday(4, 26)+self.r.randrange(50)
        end = 'got' if rnd('sv', p.n) < .55 else 'spent'
        lent = round(1+.5*self.r.randrange(5), 2)
        return end, [d1+20, d1+70], dict(b=b, c=c, who=who), dict(d1=d1, d2=on(d1+18, 5)), dict(m1=price, m2=got, m3=round(.5*(1+self.r.randrange(3)), 2), m4=round(got+lent, 2), m5=lent, m6=round(.1+.05*self.r.randrange(12), 2)), {}, dict(thing=q[0], chore=self.pool('chore'), give=self.pool('naughty'))

    def m_lost_toy(self, p, most):
        c = next((self.by[k] for k in (p.mo, p.fa) if k in self.by and self.by[k].hh is p.hh), None) or next((o for o in p.hh.who if o.exact() > 17), None)
        g = next((q for q in self.near(p) if q.exact() > 25), None) or (self.friend(c, 20, warm=15) if c is not None else None)
        if c is None or g is None:
            return
        a, b = self.pool('beast'), self.pool('beast')
        if a == b:
            b = self.pool('beast')
        d1 = yday(4, 5)+self.r.randrange(60)
        return '', [d1+4, d1+30], dict(c=c, g=g), dict(d1=d1, d2=d1+3), {}, {}, dict(name=self.pool('beast_name'), beast=a, other=b, street=self.street(p))

    def m_broke_it(self, p, most):
        if not 7 <= p.exact() <= 13:
            return
        b = [q for q in self.near(p) if q.exact() > 30]
        c = self.friend(p, 6, 14)
        if not b or c is None:
            return
        wrong = self.friend(p, 6, 14, no=(c.n,)) or next((q for q in self.cls.get(p.sch[-1][0] if p.sch else '', ()) if q.n not in (p.n, c.n) and abs(q.exact()-p.exact()) < 2), None)
        if wrong is None:
            return
        d0 = yday(3, 8)+self.r.randrange(19)
        d1 = yday(4, 14)+self.r.randrange(60)
        end = 'told' if rnd('bi', p.n) < .7 else 'note'
        return end, [d1-3, d1+30], dict(b=b[0], c=c, wrong=wrong), dict(d0=d0, d1=d1), dict(m1=round(1.2+self.r.random()*5, 1)), {}, dict(thing=self.pool('broken'), game=self.pool('ball'), street=self.street(p))

    def m_nan(self, p, most):
        if not 6 <= p.exact() <= 18:
            return
        old = [self.by[k] for j in (p.mo, p.fa) if j >= 0 for k in (self.P[j].mo, self.P[j].fa) if k in self.by and self.by[k].exact() >= 74 and self.free(k, 2)]
        if not old:
            return
        b = old[0]
        lost = [q for q in self.T.siblings(b) if q.died] or [self.P[q[0]] for q in b.mates if q[4] == 'd']
        c = next((self.by[k] for k in (p.mo, p.fa) if k in self.by), None)
        if c is None:
            return
        if lost:
            g = lost[0]
            sib = g in self.T.siblings(b)
            word = (['the sister who died' if g.sex == 'f' else 'the brother who died', '돌아가신 '+('자매' if g.sex == 'f' else '형제')] if sib else ['the one who died', '먼저 돌아가신 분'])
            name = [g.g, self.T.ko_name(g)[0]]
            if g.g == p.g:
                return
        else:
            g = self.T.given(b.org if (b.org, p.sex) and b.org in self.T.names else 'british', p.sex, b.born, (p.g,))
            name, word = [g, self.T.ko.get((b.org, p.sex, g)) or self.T.ko.get(('british', p.sex, g), g)], ['a friend from school, seventy years ago', '칠십 년 전 학교 친구']
        d = self.r.randrange(7)
        d1 = on(yday(5, 1)+self.r.randrange(80), d)
        return '', [d1+1, d1+80], dict(b=b, c=c), dict(d1=d1), {}, {}, dict(name=name, who=word, thing=self.pool('with_nan'), day=list(WEEK[d]))

    def m_team(self, p, most):
        if not 8 <= p.exact() <= 17:
            return
        t = self.F.tags[p.n]
        sec, club = 'other', None
        for k, s in (('club:band', 'band'), ('club:juniors', 'juniors'), ('club:scouts', 'scouts'), ('swimming_h', 'swimming_h'), ('football', 'football'), ('drawing', 'drawing')):
            if k in t and 'event.'+s in W.STUFF:
                sec = s
                club = {'band': ['the Harbour Band', '항구 악단'], 'juniors': ['the Rovers juniors', '로버스 유소년 팀'], 'scouts': ['the scouts', '스카우트']}.get(s)
                break
        b = self.friend(p, 7, 17)
        if b is None or not self.free(b.n, 2):
            return
        if club is None:
            if not p.sch or p.sch[-1][2]:
                return
            club = self.firm(p.sch[-1][0])
        q = self.pool('event.'+sec)
        lead = [self.by[n] for n, w in sorted(self.T.E[p.sch[-1][0]].staff.items()) if w in ('teacher', 'head') and n in self.by and n not in self.busy] if p.sch and p.sch[-1][0] in self.T.E else []
        if not lead:
            return
        d1 = on(yday(4, 19)+self.r.randrange(70), 5)
        end = 'in' if rnd('tm', p.n) < .55 else 'out'
        return end, [d1+1, d1+35], dict(b=b, c=self.r.choice(lead)), dict(d0=d1-9, d1=d1, d2=on(d1+60, 5)), {}, {}, dict(event=q[0], role=q[1], place=q[2], club=club)


# key, weight, from age, to age
GROWN = [('own_room', 26, 17, 24), ('cut', 12, 20, 64), ('rival', 9, 24, 60), ('blame', 9, 18, 62), ('claim', 24, 47, 92), ('last_day', 60, 58, 65), ('lease', 40, 30, 80), ('takings', 40, 21, 80), ('seek', 60, 18, 63), ('nights', 22, 22, 60), ('parent_care', 20, 34, 70), ('rift', 12, 27, 88), ('estate', 22, 24, 75), ('wedding2', 30, 40, 72),
         ('due', 9, 20, 41), ('custody', 70, 22, 60), ('strain', 6, 27, 75), ('match2', 15, 38, 72), ('going', 40, 34, 64), ('school', 16, 24, 60), ('back_again', 14, 45, 84), ('leaving', 9, 22, 52), ('shares2', 9, 30, 84), ('visa', 16, 24, 80), ('back_home', 14, 28, 66), ('adopted', 60, 24, 55), ('arrears', 11, 20, 76),
         ('offer', 10, 21, 84), ('wall2', 9, 35, 86), ('loan', 7, 19, 78), ('tick', 24, 21, 80), ('operation', 6, 24, 92), ('big_house', 30, 66, 99), ('pension', 34, 68, 99), ('fees', 90, 60, 105), ('street', 11, 24, 86), ('start_up', 10, 23, 52), ('witness', 7, 19, 78), ('old_flame', 14, 52, 90), ('club_room', 30, 24, 88), ('lodger', 12, 38, 80), ('grandkids', 40, 48, 88),
         ('promise', 11, 26, 92), ('licence', 24, 71, 92), ('night_class', 11, 24, 58), ('wish', 9, 80, 110)]
TEEN = [('own_room', 26, 17, 24), ('first_job', 30, 16, 20), ('seek', 40, 16, 21), ('exams', 60, 15, 18), ('nan', 8, 6, 18), ('team', 12, 8, 17)]
YOUNG = [('lost_toy', 50, 3, 6), ('exams', 60, 15, 18), ('move_up', 60, 10, 11), ('saving', 11, 6, 13), ('broke_it', 11, 7, 13), ('nan', 16, 6, 18), ('team', 14, 8, 17)]
KEYS = sorted({k[0] for k in GROWN+TEEN+YOUNG})
CLASH = {}
for a, b in [('cut', 'last_day'), ('cut', 'leaving'), ('cut', 'start_up'), ('cut', 'seek'), ('cut', 'rival'), ('rival', 'leaving'), ('rival', 'last_day'), ('rival', 'start_up'), ('blame', 'rival'), ('lease', 'takings'), ('seek', 'nights'), ('strain', 'due'), ('strain', 'leaving'), ('strain', 'tick'), ('rift', 'estate'),
             ('rift', 'shares2'), ('estate', 'shares2'), ('due', 'leaving'), ('arrears', 'offer'), ('big_house', 'pension'), ('big_house', 'fees'), ('pension', 'fees'), ('leaving', 'start_up'), ('leaving', 'custody'), ('visa', 'back_home'), ('rift', 'parent_care'), ('back_again', 'big_house'), ('arrears', 'estate'), ('leaving', 'wall2'),
             ('leaving', 'street'), ('operation', 'due'), ('nights', 'last_day'), ('last_day', 'leaving'), ('last_day', 'start_up'), ('cut', 'takings'), ('due', 'custody'), ('pension', 'claim'), ('offer', 'wall2'), ('offer', 'big_house'), ('tick', 'arrears'), ('due', 'exams'), ('first_job', 'exams'), ('first_job', 'cut'), ('strain', 'nights')]:
    CLASH.setdefault(a, set()).add(b)
    CLASH.setdefault(b, set()).add(a)
