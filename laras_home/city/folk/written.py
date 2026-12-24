"""The people written by hand: folk/written/*.txt. They get their houses and chairs first; the years fill the rest of the town
round them, and whatever is not written about them comes from the same lists as everybody's.

    late                                                      from here to the end of the file: people who move in after everybody
                                                              else's lives have been lived. The town runs round nobody new, and
                                                              whoever Lara has met keeps his number and his past. Homes: 'room NAME'
                                                              (over a house one can walk into) or 'with SLUG' only
    firm KEY | English | Korean | Street N | trade            a business the shop signs do not know
    @ SLUG f 1926-11-02 | Dorothy Pell | 도러시 펠
    is org=irish faith=chapel edu=2 status=3 st=retired tags=dog,smoker voice=2,8     (whatever differs)
    home Bankside 31      or: over Cheap Street 23, tower Larch House 47, village Netherfold 3, care 0 12, boat 3, loft 1 23, mission 4, with SLUG
    work straker:fitter 1961 | English | Korean               KEY:title since; the words only where the title does not do.
                                                              KEY may be @Street N for the shop there
    was port:docker 1955-1984
    at 01234 10-12.5 room copper_kettle                       hours of his own instead of a shift: days from Monday 0, from-to, and where: room NAME,
                                                              work, or U,V in blocks (the nearest bench)
    kin husband | Arthur Pell | 아서 펠 | 1921-1988 heart     years, then cause; @Place for somebody away; m1947 the wedding
    kin wife | Mary Tibbs | 메리 팁스 | 1941 here dinner@stagnes m1962     lives with him: a citizen of the usual sort
    kin son | keith                                           somebody else of these files
    tie lamb friend 1961                                      friend, work, next, club, home, school
    up, ev YEAR, temper, manner, habit, taste, pocket, belief, want, fear, regret, proud, tip, hello, job    English || Korean
    care KEY a                                                one of issues.txt as well
    issue, then lines: o 04-17! wary | English || Korean      o open, s at stake, d to be decided, c to a friend, t if trusted; from when, mood
    btw SLUG | English || Korean                               what stands between them, from this side
    know SLUG no lamb | English || Korean                     true or no, from whom
"""
import datetime as dt
import re
from pathlib import Path

from .atlas import KINDS
from .lives import NOW, House, Person
from .persons import BLOCKS, W
from .rooms import GONE, KEY, ROOMS
from .works import HOUSES, TITLES

HERE = Path(__file__).resolve().parent
SECTIONS = ('temper', 'manner', 'habit', 'taste', 'pocket', 'belief', 'want', 'fear', 'regret', 'proud')
WED = {'husband', 'wife'}
MIRROR = {'husband': 'wife', 'wife': 'husband', 'partner': 'partner', 'son': 'parent', 'daughter': 'parent', 'mother': 'child', 'father': 'child', 'brother': 'sib', 'sister': 'sib'}


def helps():
    """{slug: [lever]} of written/help.txt: what Lara could do in the lives written by hand."""
    out = {}
    for no, row in enumerate((HERE/'written'/'help.txt').read_text(encoding='utf8').split('\n'), 1):
        if not row.strip() or row.startswith('#'):
            continue
        slug, _, rest = row.partition(' ')
        head, does, after, feels = (q.strip() for q in re.split(r'(?<!\|)\|(?!\|)', rest))
        out.setdefault(slug, []).append(W._lever(f'{head} | {does} | - | {after} | {feels}', f'help {no}'))
    return out


HELP = helps()


class Hand:
    def __init__(self):
        self.count, self.reserved, self.seats, self.rows, self.busy = 0, set(), {}, {}, []
        self.cast, self.firms, self.shops = {}, [], {}

    # ------------------------------------------------------------------------------------------------ into the town
    def move_in(self, T):
        """Everybody of these files becomes a person of the sim, on the last day of it."""
        self.T = T
        self.n = {}
        for key, en, ko, prem, trade in self.firms:
            self.firm(T, key, en, ko, prem, trade)
        from .lives import Emp
        for name, (en, ko, trade, (u, v), _, hours) in ROOMS.items():       # the houses one can walk into
            if hours and name not in KEY.values():
                T.E['r_'+name] = Emp('r_'+name, {1950: 1}, [], u, v, 'shop' if trade else 'small', 1950, en=en, ko=ko)
                T.E['r_'+name].trade = trade
                T.site['r_'+name] = [('r', name)]
                for i, q in enumerate(T.plan['premises']):              # the same house by its number: one shop, one keeper
                    if trade and (q[7] == trade or q[6] == GONE.get(name)) and abs(q[2]-u)+abs(q[3]-v) < 4:
                        self.vacate(T, i)
        for late in (False, True):
            self.settle(T, [q for q in self.cast.values() if q['late'] == late])
        T.say(f'{len(self.cast)} written, {self.count} with their families')

    def settle(self, T, cast):
        for q in cast:
            self.n[q['slug']] = self.person(q['name'], q['ko'], q['sex'], q['born'], q)
        for q in cast:
            if q['home'][0] == 'with':
                continue
            h = House(len(T.H))
            T.H.append(h)
            i = self.unit(q['home'])
            u = T.U[i]
            h.unit, u[8] = i, h
            h.since = q['since'] or NOW-9
            q['house'] = h
            self.enter(self.n[q['slug']], h, q)
        for q in cast:
            if q['home'][0] == 'with':
                q['house'] = self.cast[q['home'][1]]['house']
                self.enter(self.n[q['slug']], q['house'], q)
        self.between = []
        for q in cast:
            self.family(q)
        for old, young in self.between:
            self.grand(T, old, young)
        for q in cast:
            self.school(self.n[q['slug']])

    def vacate(self, T, prem):
        """Whoever had a door gives it up."""
        for k, e in list(T.E.items()):
            if T.site.get(k) == [('p', prem)]:
                for n in list(e.staff):
                    T.quit(T.P[n], NOW, 'shut')
                T.site.pop(k)                               # its name stays with those who worked there
                e.shut, e.titles = NOW-1, []

    def firm(self, T, key, en, ko, prem, trade):
        from .lives import Emp
        p = T.plan['premises'][prem]
        self.vacate(T, prem)
        T.E[key] = Emp(key, {1950: 1}, [], p[2], p[3], 'small', 1950, en=en, ko=ko)
        T.site[key] = [('p', prem)]

    @staticmethod
    def names(name, ko, org):
        """(given, family, and both in Korean). Koreans and Chinese are written family first: 'Kim Sang-woo | 김상우', 'Lau Yuk-ching | 라우 육칭'."""
        a, _, b = name.rpartition(' ')
        if org in ('korean', 'hongkong') and '-' in b and '-' not in a:
            sk, gk = ko.split(' ', 1) if ' ' in ko else (ko[0], ko[1:])
            return b, a, gk, sk
        gk, _, sk = ko.rpartition(' ')
        return a, b, gk, sk

    def person(self, name, ko, sex, born, q, org=''):
        T = self.T
        g, s, gk, sk = self.names(name, ko, org or (q or {}).get('org', ''))
        d = dt.date.fromisoformat(born) if '-' in born else dt.date(int(born), 1, 1)+dt.timedelta(sum(map(ord, name)) % 300)
        p = Person(len(T.P), sex, g, s, d.year, (d-dt.date(d.year, 1, 1)).days, (q or {}).get('org', 'british'))
        T.P.append(p)
        T.fixed = getattr(T, 'fixed', set()) | {p.n}
        k = 'm' if sex == 'm' else 'f'
        T.ko[p.org, k, g], T.ko[p.org, 's', s] = gk, sk
        p.wit, p.status = .6, float((q or {}).get('status', 2.4))
        p.edu = int((q or {}).get('edu', 0))
        p.faith = (q or {}).get('faith', '')
        if q:
            p.key = q['slug']
        return p

    def enter(self, p, h, q):
        T = self.T
        h.who.append(p)
        p.hh = h
        p.homes.append((h.unit, h.since, 'own'))
        if q.get('work'):
            key, title, since = q['work'][:3]
            key = self.key(key)
            if title in TITLES and key in T.E:
                T.E[key].staff[p.n] = title
                p.job = (key, title, since)
        for key, title, a, b in q.get('was', ()):
            p.jobs.append((self.key(key), title, a, b, 'change'))
        if q.get('org') and q['org'] not in ('british', 'scottish', 'welsh') and q.get('came'):
            p.came = (int(q['came']), 'work', q['org'])

    def key(self, key):
        return key

    def unit(self, home):
        T = self.T
        kind = home[0]
        for i, u in enumerate(T.U):
            if u[5] == home[1]:
                return i
        ref = home[1]
        x, z = T.plan['premises'][ref[1]][2:4] if ref[0] == 'o' else ROOMS[ref[1]][3] if ref[0] == 'r' else (200, 250)
        T.U.append([kind if kind != 'over' else 'over', 2.5, 5, 1850, 9999, ref, x, z, None])
        return len(T.U)-1

    def family(self, q):
        T, P = self.T, self.T.P
        me = self.n[q['slug']]
        for rel, name, ko, rest in q['kin']:
            word = rel.split('_')[-1]
            if name in self.n:
                o = self.n[name]
            else:
                y = re.match(r'(\d{4})(?:-(\d{4}))?', rest)
                sex = 'f' if word in ('wife', 'mother', 'sister', 'daughter', 'aunt', 'granddaughter', 'niece') else 'm'
                if word == 'partner':
                    sex = 'f' if 'f' in rest.split() else 'm'
                if ' ' not in name:
                    name, ko = name+' '+me.s, ko+' '+T.ko[me.org, 's', me.s]
                o = self.person(name, ko, sex, y[1], None, me.org)
                o.org, o.faith, o.status = me.org, me.faith, me.status
                k = 'm' if sex == 'm' else 'f'
                g, s, gk, sk = self.names(name, ko, me.org)
                T.ko[o.org, k, g], T.ko[o.org, 's', s] = gk, sk
                words = rest.split()[1:]
                if y[2]:
                    o.died, o.here = int(y[2]), False
                    o.why = next((w for w in words if w in W.TERMS['why']), 'old_age')
                    words = [w for w in words if w != o.why]
                elif any(w.startswith('@') for w in words):
                    i = next(i for i, w in enumerate(words) if w.startswith('@'))
                    o.here = False
                    o.out = (NOW-10, ' '.join(w for w in words[i:] if not re.fullmatch(r'm\d{4}', w))[1:].replace('_', ' '), 'work')
                elif 'here' in words:
                    o.hh = me.hh
                    me.hh.who.append(o)
                    o.homes.append((me.hh.unit, max(me.hh.since, o.born), 'own'))
                    for w in words:
                        if '@' in w and not w.startswith('@'):
                            title, key = w.split('@')
                            since = max(o.born+18, NOW-8)
                            T.E[key].staff[o.n] = title
                            o.job = (key, title, since)
                            o.edu = max(o.edu, TITLES[title]['edu'])
                    self.school(o)
                else:
                    o.here, o.out = False, (NOW-10, 'elsewhere', 'work')
            m = re.search(r'm(\d{4})', rest)
            if word in ('grandfather', 'grandmother', 'grandson', 'granddaughter'):
                self.between.append((o, me) if word in ('grandfather', 'grandmother') else (me, o))
                continue
            self.link(me, word, o, int(m[1]) if m else None, 'ex' in rel)
        # Father and mother under one roof, and nothing said of them: they are married.
        a, b = (self.T.P[k] if k >= 0 else None for k in (me.mo, me.fa))
        if a is not None and b is not None and a.hh is not None and a.hh is b.hh and not a.mates and not b.mates:
            self.link(a, 'husband', b, max(a.born+19, me.born-3), False)

    def grand(self, T, old, young):
        """The one between a grandparent and a grandchild: a parent there already, else a son who is not of the town."""
        par = [T.P[k] for k in (young.fa, young.mo) if k >= 0]
        if any(old.n in (p.fa, p.mo) for p in par):
            return
        free = [p for p in par if (p.fa if old.sex == 'm' else p.mo) < 0 and p.born > old.born+15]
        if free:
            p = next((p for p in free if p.s == old.s), free[0])
        else:
            y = max(old.born+19, min(young.born-19, (old.born+young.born)//2))
            g = T.given(old.org, 'm', y)
            p = self.person(f'{g} {old.s}', f"{T.ko[old.org, 'm', g]} {T.ko[old.org, 's', old.s]}", 'm', str(y), dict(org=old.org, slug=''))
            p.key = ''
            p.status, p.faith, p.here, p.out = old.status, old.faith, False, (NOW-10, 'elsewhere', 'work')
            self.child(p, young)
        self.child(old, p)

    def link(self, me, word, o, wed, ex):
        if word in ('wife', 'husband', 'partner'):
            if any(z[0] == o.n for z in me.mates):
                return
            y = wed or max(me.born, o.born)+24
            kind = 'c' if word == 'partner' else 'm'
            end = o.died or me.died or (NOW-6 if ex else 0)
            how = 'd' if o.died else 'v' if ex else ''
            me.mates.append([o.n, y, end, kind, how, ''])
            o.mates.append([me.n, y, end, kind, 'x' if o.died else how, ''])
            me.mates.sort(key=lambda z: (not z[2], z[1]))
            f = me if me.sex == 'f' else o
            if kind == 'm' and f.sex == 'f' and f.s == (o if f is me else me).s and not f.maid:
                f.maid = ''
            if not o.key and not o.died and o.hh is not None:
                o.note(y, 'wed', o=me.n, how='')
        elif word in ('son', 'daughter'):
            self.child(me, o)
        elif word in ('mother', 'father'):
            self.child(o, me)
        elif word in ('brother', 'sister'):
            par = [self.T.P[k] for k in (me.mo, me.fa) if k >= 0] or [self.T.P[k] for k in (o.mo, o.fa) if k >= 0]
            if not par:
                m = self.person('Ann '+me.s, '앤 '+self.T.ko[me.org, 's', me.s], 'f', str(min(me.born, o.born)-27), None)
                m.died, m.here, m.why, m.org = min(NOW-4, m.born+71), False, 'old_age', me.org
                self.T.ko[m.org, 'f', 'Ann'], self.T.ko[m.org, 's', me.s] = '앤', self.T.ko[me.org, 's', me.s]
                par = [m]
            for k in par:
                self.child(k, me)
                self.child(k, o)

    def child(self, parent, c):
        if c.n not in parent.kids:
            parent.kids.append(c.n)
        if parent.sex == 'f':
            c.mo = parent.n
        else:
            c.fa = parent.n
        for z in parent.mates:                              # and the other parent, where there is only one it can be
            o = self.T.P[z[0]]
            if z[1] <= c.born+1 and (not z[2] or z[2] >= c.born) and c.n not in o.kids:
                o.kids.append(c.n)
                if o.sex == 'f' and c.mo < 0:
                    c.mo = o.n
                elif o.sex == 'm' and c.fa < 0:
                    c.fa = o.n

    def school(self, p):
        T = self.T
        if p.sch or p.hh is None or not p.here:
            return
        a = p.exact()
        if p.came and p.came[0] > p.born+15 or p.org not in ('british', 'scottish', 'welsh', 'irish') and p.came:
            return
        if a >= 5:
            p.sch.append((T.school(p, max(p.born+5, 1937), 5), p.born+5, 0 if a < 11 else p.born+11))
        end = 14 if p.born < 1933 else 15 if p.born < 1957 else 16
        if a >= 11 and p.born >= 1934:
            key = 'minster_school' if p.edu >= 2 else T.school(p, max(p.born+11, 1945), 11)
            p.sch.append((key, p.born+11, 0 if a < 16 else p.born+(18 if p.edu >= 2 else end)))
        elif a >= 14 and p.sch:
            p.sch[-1] = p.sch[-1][:2]+(p.born+end,)

    # ------------------------------------------------------------------------------------------------ into the sheets
    def know(self, folk):
        """Ties and tags; and who has his cares written already."""
        self.F = folk
        here = {p.n for p in folk.L}
        for q in self.cast.values():
            me = self.n[q['slug']]
            self.busy.append(me.n)
            for t in q.get('tags', '').split(','):
                if t:
                    folk.tags[me.n].add(t)
            for slug, kind, year in q['tie']:
                if slug not in self.n:
                    raise ValueError(f'{q["slug"]}: nobody is called {slug}')
                o = self.n[slug]
                warm = {'friend': 88, 'work': 62, 'next': 60, 'club': 64, 'home': 72, 'school': 74, 'foe': 12, 'love': 82}[kind]
                kind = {'friend': 'club', 'foe': 'next'}.get(kind, kind)
                folk.tie[me.n][o.n] = [kind, year, warm]
                folk.tie[o.n][me.n] = [kind, year, warm]
            if q.get('tr'):
                folk.tr[me.n] = q['tr']
        if any(self.n[s].n not in here for s in self.n):
            raise ValueError('somebody written has no house')

    def finish(self, b):
        """The written words over the drawn ones."""
        for q in self.cast.values():
            me = self.n[q['slug']]
            row = b.rows[b.k[me.n]]
            row['key'] = q['slug']
            if q['job']:
                row['own_work'] = q['job']
            for sec in SECTIONS:
                if q[sec]:
                    row['own_'+sec] = q[sec]
            for a, c in (('up', 'own_up'), ('tip', 'own_tip'), ('hello', 'own_hello')):
                if q[a]:
                    row[c] = q[a][0] if a != 'hello' else q[a]
            if q['ev']:
                row['ev'] = [[y, 'own', dict(en=en, ko=ko)] for y, en, ko in sorted(q['ev'])]
            if q['issue']:
                row['own_issue'] = [dict(line=z) for z in q['issue']]
                row['iss'] = [['own', 'a', i, {}, 0, None] for i in range(len(q['issue']))]+[[k, r, None, {n: 0 for n in W.ISSUES[k].pick}, 0, None] for k, r in q['care']]
            if q['slug'] in HELP:
                row['own_help'] = HELP[q['slug']]
            if q['btw']:
                row['own_btw'] = [[b.k[self.n[slug].n], en, ko] for slug, en, ko in q['btw']]
            if q.get('voice'):
                row['vo'] = q['voice']
            if q.get('st'):
                row['st'] = q['st']
            if q['know']:
                row['know'] = [[b.k[self.n[slug].n], [en, ko], int(true), b.k[self.n[src].n] if src else -1] for slug, true, src, en, ko in q['know']]+row['know'][:1]


def read(plan, say=print):
    hand = Hand()
    streets = [s[0] for s in plan['streets']]
    taken = {}

    def door(rows, st, n, kinds=None, field=4, skip=()):
        """The row of a street nearest to a number; it takes that number, and whoever had it takes its."""
        k = streets.index(st)
        f = 3 if rows is plan['homes'] else 4
        pool = [i for i, h in enumerate(rows) if h[f] == k and (kinds is None or h[0] in kinds) and i not in skip]
        if not pool:
            raise ValueError(f'no door on {st}')
        i = min(pool, key=lambda i: (abs(rows[i][f+1]-n)+(0 if (rows[i][f+1]-n) % 2 == 0 else 3), i))
        if rows[i][f+1] != n:
            for other, g in ((plan['homes'], 3), (plan['premises'], 4)):
                for h in other:
                    if h[g] == k and h[g+1] == n:
                        h[g+1] = rows[i][f+1]
            rows[i][f+1] = n
        return i
    two = lambda t: tuple(q.strip() for q in t.split('||'))
    files = sorted(q for q in (HERE/'written').glob('*.txt') if q.name != 'help.txt') if (HERE/'written').exists() else []
    cur = None
    for path in files:
        late = False
        for no, row in enumerate(path.read_text(encoding='utf8').split('\n'), 1):
            row = row.strip()
            if not row or row.startswith('#'):
                continue
            try:
                word, _, rest = row.partition(' ')
                rest = rest.strip()
                if word == 'late':
                    late = True
                elif word == 'firm':
                    key, en, ko, at, trade = (q.strip() for q in rest.split('|'))
                    st, _, n = at.rpartition(' ')
                    i = door(plan['premises'], st, int(n), ('shop', 'pub', 'office', 'works'), skip=taken.get('p', set()))
                    taken.setdefault('p', set()).add(i)
                    hand.firms.append((key, en, ko, i, trade))
                elif word == '@':
                    a, en, ko = (q.strip() for q in rest.split('|'))
                    slug, sex, born = a.split()
                    if slug in hand.cast:
                        raise ValueError('twice')
                    cur = hand.cast[slug] = dict(late=late, slug=slug, sex=sex, born=born, name=en, ko=ko, kin=[], tie=[], ev=[], issue=[], care=[], know=[], btw=[], since=0, was=[], job=None, up=[], tip=[], hello=[], home=None, at=f'{path.name} {no}', **{s: [] for s in SECTIONS})
                elif word == 'is':
                    for q in rest.split():
                        k, _, v = q.partition('=')
                        cur[k] = v
                    if 'voice' in cur and isinstance(cur['voice'], str):
                        cur['voice'] = [int(q) for q in cur['voice'].split(',')]
                    if isinstance(cur.get('since'), str):
                        cur['since'] = int(cur['since'])
                elif word == 'tr':
                    cur['tr'] = [int(q) for q in rest.split()]
                    assert len(cur['tr']) == 10
                elif word == 'home':
                    cur['home'] = 'shop' if rest == 'over shop' else home(plan, rest, door, taken)
                elif word == 'work':
                    a, *w = (q.strip() for q in rest.split('|'))
                    cur['work'] = seat(plan, a, door, hand)
                    if cur['home'] == 'shop':
                        i = int(cur['work'][0][1:])
                        assert i not in taken.setdefault('o', set()), 'somebody lives over that shop'
                        taken['o'].add(i)
                        cur['home'] = ('pub' if plan['premises'][i][7] == 'pub' else 'over'), ('o', i, 0), [('o', i, 0)]
                    if w:
                        cur['job'] = tuple(w)
                elif word == 'at':
                    m = re.fullmatch(r'([0-6]+) ([\d.]+)-([\d.]+) (?:room (\w+)|(work)|([\d.]+),([\d.]+))', rest)
                    assert m and float(m[2]) < float(m[3]) and (not m[4] or m[4] in ROOMS), 'days from-to where'
                    cur.setdefault('at_', []).append((m[1], float(m[2]), float(m[3]), ('r', m[4]) if m[4] else 'work' if m[5] else (float(m[6]), float(m[7]))))
                elif word == 'was':
                    m = re.fullmatch(r'(\S+):(\S+) (\d{4})-(\d{4})', rest)
                    assert m[1] in HOUSES or m[1] in ('sea', 'own', 'away', 'market') or any(m[1] == f[0] for f in hand.firms), m[1]
                    assert m[2] in TITLES, m[2]
                    cur['was'].append((m[1], m[2], int(m[3]), int(m[4])))
                elif word == 'kin':
                    q = [z.strip() for z in rest.split('|')]
                    cur['kin'].append((q[0], q[1], q[2] if len(q) > 2 else '', q[3] if len(q) > 3 else ''))
                elif word == 'tie':
                    q = rest.split()
                    cur['tie'].append((q[0], q[1], int(q[2]) if len(q) > 2 else 1988))
                elif word == 'ev':
                    y, _, t = rest.partition(' ')
                    cur['ev'].append((int(y),)+two(t))
                elif word in SECTIONS:
                    cur[word].append(two(rest))
                elif word in ('up', 'tip', 'hello', 'job'):
                    if word == 'job':
                        cur['job'] = two(rest)
                    else:
                        cur[word].append(two(rest))
                elif word == 'care':
                    k, r = rest.split()
                    assert k in W.ISSUES, k
                    cur['care'].append((k, r))
                elif word == 'issue':
                    cur['issue'].append([])
                elif word in ('o', 's', 'd', 'c', 't') and cur['issue']:
                    a, _, t = rest.partition('|')
                    day, *mood = a.split()
                    cur['issue'][-1].append([W.yearday(day.rstrip('!')), word, mood[0] if mood else '']+list(two(t)))
                elif word == 'btw':
                    a, _, t = rest.partition('|')
                    cur['btw'].append((a.strip(),)+two(t))
                elif word == 'know':
                    a, _, t = rest.partition('|')
                    q = a.split()
                    cur['know'].append((q[0], q[1] == 'yes', q[2] if len(q) > 2 else None)+two(t))
                else:
                    raise ValueError('what is '+word)
            except (ValueError, AssertionError, KeyError, TypeError, IndexError) as e:
                raise ValueError(f'{path.name} {no}: {row[:90]}: {e}') from None
    for q in hand.cast.values():
        if q['home'] is None:
            raise ValueError(f'{q["at"]}: {q["slug"]} has no home')
        if q['late']:
            continue
        if q['home'][0] != 'with':
            hand.reserved |= set(q['home'][2])
        hand.count += 1+sum(1 for k in q['kin'] if 'here' in k[3].split())
        for k in q['kin']:
            for w in k[3].split():
                if '@' in w and not w.startswith('@'):
                    t, key = w.split('@')
                    hand.seats[key] = hand.seats.get(key, 0)+1
    hand.rows = {}
    return hand


def home(plan, text, door, taken):
    """(kind, unit's address, everything that is no longer to let)."""
    w = text.split()
    used = taken.setdefault('h', set())
    if w[0] == 'with':
        return 'with', w[1]
    if w[0] == 'over':
        i = door(plan['premises'], ' '.join(w[1:-1]), int(w[-1]), ('shop', 'pub', 'office', 'cafe'), skip=taken.get('o', set()))
        taken.setdefault('o', set()).add(i)
        return ('pub' if plan['premises'][i][7] == 'pub' else 'over'), ('o', i, 0), [('o', i, 0)]
    if w[0] == 'tower':
        n = int(w[-1])
        ref = ('t', BLOCKS.index(' '.join(w[1:-1])), (n//10-1)*6+n % 10-1)
        assert 0 <= ref[2] < 54 and 1 <= n % 10 <= 6, 'no such flat'
    elif w[0] == 'village':
        from .lives import OUTSIDE
        t = [o[0] for o in OUTSIDE].index(' '.join(w[1:-1]))
        ref = ('x', t, int(w[-1]))
    elif w[0] == 'care':
        ref = ('c', int(w[1]), int(w[2]))
    elif w[0] == 'room':
        assert not ROOMS[w[1]][5] or w[1] == 'copper_kettle', 'nobody lives in a shop'
        ref = ('r', w[1])
    elif w[0] in ('boat', 'mission'):
        ref = (w[0][0], int(w[1]))
    elif w[0] == 'loft':
        n = int(w[2])
        ref = ('l', int(w[1]), (n//10-1)*4+n % 10-1)
    else:
        i = door(plan['homes'], ' '.join(w[:-1]), int(w[-1]), skip=used)
        used.add(i)
        every = [('h', i, j, k) for j in range(-1, 4) for k in range(1, 5)]
        return 'house', ('h', i, -1, 1), every
    assert ref not in used, 'somebody lives there'
    used.add(ref)
    return {'t': 'tower', 'x': 'village', 'c': 'care', 'b': 'boat', 'm': 'mission', 'l': 'loft', 'r': 'flat'}[ref[0]], ref, [ref]


def shop(plan, text, hand):
    """'Dock Road 42 pub': the premises whose board says so (atlas.py reads the boards off the houses), nearest to that address; the
    same words are the same shop, others another one. The boards move when the city is made anew, and the shopkeeper with them."""
    if text in hand.shops:
        return hand.shops[text]
    st, n, trade = re.fullmatch(r"(.+) (\d+) (\w+)", text).groups()
    k, P = [s[0] for s in plan['streets']].index(st), plan['premises']
    row = min((q for q in P if q[4] == k), key=lambda q: abs(q[5]-int(n)))
    rooms = [(r[2], r[3]) for r in ROOMS.values()]           # those have keepers of their own
    far = lambda q: ((q[2]-row[2])**2+(q[3]-row[3])**2)**.5
    pool = [i for i, q in enumerate(P) if q[7] == trade and q[6] and i not in hand.shops.values() and i not in {f[3] for f in hand.firms}
            and not any(t == trade and abs(q[2]-u)+abs(q[3]-v) < 3 for t, (u, v) in rooms)]
    assert pool, f'no {trade} to be had'
    hand.shops[text] = i = min(pool, key=lambda i: (P[i][4] != k, far(P[i])))
    return i


def seat(plan, text, door, hand):
    """'straker:fitter 1961' or '@Dock Road 42 pub:landlord 1979'."""
    m = re.fullmatch(r'([@!]?[^:]+):(\S+) (\d{4})', text)
    assert m, 'KEY:title year'
    key, title, since = m[1], m[2], int(m[3])
    assert title in TITLES, title
    if key.startswith('!'):
        assert ROOMS[key[1:]][5], key
        return 'r_'+key[1:], title, since
    if key.startswith('@'):
        i = shop(plan, key[1:], hand)
        key = f's{i}'
        hand.seats[key, title] = hand.seats.get((key, title), 0)+1
    else:
        assert key in HOUSES or key in ('own', 'sea', 'away', 'market') or any(key == f[0] for f in hand.firms), key
        hand.seats[key] = hand.seats.get(key, 0)+1
    return key, title, since
