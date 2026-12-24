"""What stands between two people who matter to each other: one entry for the pair, a sentence from each side.

world/townsfolk/between.txt has the sentences; here is found which of them their two lives allow.
"""
from random import Random

from .lives import NOW
from .persons import W, rnd
from .works import TITLES

MOST = 4


class Between:
    def __init__(self, folk, busy=()):
        self.F, self.T, self.P = folk, folk.T, folk.P
        self.by = {p.n: p for p in folk.L}
        self.busy = set(busy)
        self.used, self.pairs, self.of, self.done = {}, [], {p.n: [] for p in folk.L}, set()
        T, P = self.T, self.P
        for p in folk.L:                                    # couples, and what is left of couples
            m = T.mate(p)
            if m is not None and m.n in self.by and p.n < m.n:
                self.add('spouse', p, m, self.couple(p, m))
            for q in p.mates:
                if q[2] and q[4] in ('v', 's') and q[0] in self.by and p.n < q[0]:
                    o = self.by[q[0]]
                    kid = next((P[k] for k in p.kids if k in o.kids and k in self.by and P[k].exact() < 16), None)
                    goes = p if p.homes and p.homes[-1][1] >= q[2] and not (o.homes and o.homes[-1][1] >= q[2]) else o
                    a, b = (goes, p if goes is o else o)
                    self.add('ex', a, b, ({'kids'} if kid else set(), dict(n=max(1, q[2]-q[1]), e=q[2], k=kid)))
        order = sorted(folk.L, key=lambda p: rnd('btw', p.n))
        for turn in range(2):
            for p in order:
                kin = [('child' if k.exact() > 17 else 'small', p, k) for k in (P[n] for n in p.kids) if k.n in self.by]
                kin += [('child' if p.exact() > 17 else 'small', P[n], p) for n in (p.mo, p.fa) if n in self.by]
                kin += [('sibling',)+((q, p) if (q.born, q.day, q.n) < (p.born, p.day, p.n) else (p, q)) for q in T.siblings(p) if q.n in self.by]
                kin = [q for q in kin if (min(q[1].n, q[2].n), max(q[1].n, q[2].n)) not in self.done]
                kin.sort(key=lambda q: (len(self.of[q[1].n])+len(self.of[q[2].n]), rnd('kb', q[1].n, q[2].n)))
                mine = [i for i in self.of[p.n] if self.pairs[i][0] in ('child', 'small', 'sibling')]
                if kin and len(mine) <= turn and len(self.of[p.n]) < MOST-1+turn:
                    kind, a, b = kin[0]
                    if len(self.of[a.n]) < 6 and len(self.of[b.n]) < 6 and b.exact() > 4 and a.exact() > 4:
                        self.add(kind, a, b, self.family(kind, a, b))
                if any(self.pairs[i][0] in ('school', 'work', 'club', 'home', 'next') for i in self.of[p.n]) or p.exact() < 5:
                    continue
                for n, t in sorted(folk.tie[p.n].items(), key=lambda z: -z[1][2]):
                    q = self.by.get(n)
                    if q is None or t[2] < (50 if turn == 0 else 25) or len(self.of[n]) >= 5 or t[0] not in ('school', 'work', 'club', 'home', 'next') or (min(p.n, n), max(p.n, n)) in self.done:
                        continue
                    if (p.exact() < 17) != (q.exact() < 17) or p.exact() < 17 and t[0] != 'school':
                        continue
                    a, b = (p, q) if rnd('ab', min(p.n, n), max(p.n, n)) < .5 else (q, p)
                    if t[0] == 'work':
                        w = self.shared_firm(a, b)
                        if w is None:
                            continue
                        since = max(w[1], t[1])
                        self.add('work', *((a, b) if self.start(a, w[0]) <= self.start(b, w[0]) else (b, a)), (set(), dict(y=since, firm=w[0], e2=min(1996, since+1+int(rnd('e2', a.n, b.n)*max(1, 1995-since))), street=None)))
                    else:
                        self.add(t[0], a, b, ({'minor'} if a.exact() < 17 else set(), dict(y=t[1], e2=min(1996, t[1]+1+int(rnd('e2', a.n, b.n)*max(1, 1995-t[1]))), street=self.street(a))))
                    break

    def street(self, p):
        a = self.F.at[p.n][4]
        s = self.F.streets[a[1]] if a[0] in 'hfo' else None
        return [s, W.term('streets', s, 'ko')] if s else ['this landing' if a[0] == 't' else 'our road', '이 층' if a[0] == 't' else '우리 길']

    def start(self, p, key):
        return min([j[2] for j in p.jobs+([p.job] if p.job else []) if j[0] == key] or [9999])

    def shared_firm(self, a, b):
        for j in ([a.job+(NOW, '')] if a.job else [])+a.jobs[::-1]:
            for k in ([b.job+(NOW, '')] if b.job else [])+b.jobs[::-1]:
                if j[0] == k[0] and self.T.E[j[0]].kind != 'none' and min(j[3], k[3])-max(j[2], k[2]) >= 1:
                    return j[0], max(j[2], k[2])
        return None

    def ev(self, p, *kinds):
        return next(((y, kind, k) for y, kind, k in reversed(p.ev) if kind in kinds), None)

    def one(self, p, s, side):
        """His tags with a: or b: before them."""
        t = set(self.F.tags[p.n])
        t.discard('ill')
        if p.health:
            t.add('ill')
        if 'gen2' not in t and p.org not in ('british', 'scottish', 'welsh') and not p.came:
            t.add('gen2')
        purse = p.status
        t |= {'money+'} if purse > 3.6 else {'money-'} if purse < 1.7 else set()
        s |= {f'{side}:{q}' for q in t}

    def couple(self, a, b):
        s, v = set(), {}
        self.one(a, s, 'a')
        self.one(b, s, 'b')
        q = a.mates[-1]
        v['y'], v['n'] = q[1], max(1, NOW-q[1])
        s.add('cohab') if q[3] == 'c' else None
        s |= {'long'} if v['n'] > 27 else {'young'} if v['n'] < 5 else set()
        how = q[5] if q[5] in W.TERMS['how'] else ''
        v['how'] = W.TERMS['how'][how]
        if 'a:nokids' in s and 'b:nokids' in s:
            s.add('nokids')
            v['e'] = q[1]+min(9, v['n']//2)
        kid = next((self.P[k] for k in a.kids if k in b.kids and k in self.by and self.P[k].exact() < 15), None)
        if kid is not None:
            s.add('kids')
        if a.org != b.org and not ({a.org, b.org} <= {'british', 'scottish', 'welsh'}):
            s.add('mixed')
        elif a.came and b.came and a.came[0] == b.came[0] and q[1] < a.came[0] and 'a:gen1' in s:
            s.add('came')
            v['e'] = a.came[0]
        e = next((z for z in a.ev if z[1] == 'lost_child' and any(w[1] == 'lost_child' and w[2]['o'] == z[2]['o'] for w in b.ev)), None)
        if e:
            g = self.P[e[2]['o']]
            s.add('lost_child')
            v['k'] = [g.g, self.T.ko_name(g)[0]]
        flip = False
        for x, y, f in ((a, b, False), (b, a, True)):
            z = next((w for w in x.ev if w[1] == 'strike' and w[2].get('scab') and w[0] > q[1]), None)
            if z:
                s.add('a:scab')
                v['e'], flip = z[0], f
                break
            z = next((w for w in x.ev if w[1] in ('laid_off', 'shut') and w[0] > max(1978, q[1]) and x.sex == 'm'), None)
            if z:
                s.add('a:laid_off')
                v['e'], v['firm'], flip = z[0], z[2]['e'], f
                break
            z = next((w for w in x.ev if w[1] == 'sent_for' and w[2]['o'] == y.n), None)
            if z and x.came:
                s.add('sent_for')
                v['e'], v['n1'], flip = z[0], max(1, z[0]-x.came[0]), f
                break
        if self.shared_firm(a, b) and a.job and b.job and a.job[0] == b.job[0]:
            s.add('firm')
            v.setdefault('firm', a.job[0])
        if {'a:retired', 'b:retired'} <= s:
            s.add('retired')
        if not flip and not s & {'a:scab', 'a:laid_off', 'sent_for'} and rnd('fl', a.n) < .5:
            flip = True
        if flip:
            s = {('b' if t[0] == 'a' else 'a')+t[1:] if t[:2] in ('a:', 'b:') and t not in ('a:scab', 'a:laid_off') else t for t in s}
        v['street'] = self.street(a)
        return s, v, flip

    def family(self, kind, a, b):
        s, v = set(), {}
        self.one(a, s, 'a')
        self.one(b, s, 'b')
        v['street'] = self.street(b)
        if kind in ('child', 'small'):
            v['xage'], v['e2'] = b.exact(), b.born+6
            sib = self.T.siblings(b)
            if sib and all(q.born > b.born for q in sib):
                s.add('b:firstborn')
            if sib and all(q.born < b.born for q in sib):
                s.add('b:lastborn')
            f = lambda p: self.F.main_field(p)
            if f(a) and f(a) == f(b) and b.job and TITLES[b.job[1]]['field'] == f(b):
                s.add('b:same_trade')
            e = self.ev(b, 'laid_off', 'shut')
            u = self.ev(b, 'university')
            if e and e[0] > 1975 and b.age(e[0]) < 50:
                s.add('b:laid_off')
                v['e'] = e[0]
            elif u:
                s.add('b:university')
                v['e'] = u[0]
            if self.ev(b, 'parted'):
                s.add('b:parted')
            if a.hh is b.hh and b.exact() > 20:
                s |= {'b:lives_home', 'b:abroad_no'}
            if any(not self.P[k].died and self.P[k].exact() < 14 for k in b.kids):
                s.add('b:kids2')
            if not b.kids and self.T.mate(b) is not None:
                s.add('b:nokids2')
            if b.exact() > 30:
                s.add('b:a30')
            if b.exact() > 11:
                s.add('b:big')
            if b.wit > .68:
                s.add('b:pupil_top')
            if self.ev(a, 'parted') and self.ev(b, 'parents_parted'):
                s.add('a:parted')
            return s, v
        half = a.mo >= 0 and b.mo >= 0 and a.fa >= 0 and b.fa >= 0 and (a.mo != b.mo or a.fa != b.fa)
        if half:
            s.add('half')
        if a.sex == b.sex and max(a.exact(), b.exact()) > 20:
            s.add('sisters' if a.sex == 'f' and max(a.born, b.born) < 1965 else 'brothers' if a.sex == 'm' else '')
        if b.exact() < 17 and a.exact() < 18 and a.hh is b.hh:
            s.add('minor')
        elif b.exact() < 17:
            s.add('apart')
        if all(q.born <= b.born for q in self.T.siblings(b)):
            s.add('b:lastborn')
        for k, en, ko in ((b.mo, 'mother', '어머니'), (b.fa, 'father', '아버지')):
            if k >= 0 and k in (a.mo, a.fa) and self.P[k].died and 3 <= b.age(self.P[k].died) <= 11 and a.age(self.P[k].died) > 8:
                s.add('together_loss')
                v['parent'], v['xthen'], v['athen'] = [en, ko], b.age(self.P[k].died), a.age(self.P[k].died)
        e = next((z for z in a.ev if z[1] == 'strike' and not z[2].get('scab') and b.age(z[0]) > 18 and not any(w[1] == 'strike' and w[0] == z[0] for w in b.ev)), None)
        if e and any(j[2] <= e[0] <= j[3] and TITLES[j[1]]['pay'] >= 3 for j in b.jobs+([b.job+(NOW, '')] if b.job else [])):
            s.add('opposite_picket')
            v['e'] = e[0]
        if self.ev(b, 'university') and self.ev(a, 'left_school'):
            s.add('b:university')
        z = self.F.at
        if a.hh is not b.hh and abs(z[a.n][2]-z[b.n][2])+abs(z[a.n][3]-z[b.n][3]) < 45:
            s |= {'a:next', 'b:next'}
        else:
            s -= {'a:next', 'b:next'}
        return s, v

    def add(self, kind, a, b, found):
        s, v, *flip = found
        if flip and flip[0]:
            a, b = b, a
        if a.n in self.busy or b.n in self.busy:
            return
        rows = W.BETWEEN[kind]
        some = []
        r = Random(a.n*9973+b.n)
        for i, (cond, *lines) in enumerate(rows):
            if self.used.get((kind, i), 0) >= 42:           # two sheets each: no line in more than one of a hundred
                continue
            if not W.holds(cond, s, {'a': a.exact()}) or 'minor' in s and 'minor' not in cond and kind in ('sibling', 'school') or 'apart' in s:
                continue
            need = set(k[:-3] if k.endswith('_ko') else k for t in lines for k in W.names(t))-{'x'}
            if any(v.get(k) is None for k in need):
                continue
            strong = sum(1 for c in cond if not c.startswith('!'))
            some.append((self.used.get((kind, i), 0)*(.35 if strong else 1)-14*strong+22*r.random(), i, need))
        if not some:
            return
        _, i, need = min(some, key=lambda q: q[:2])
        self.used[kind, i] = self.used.get((kind, i), 0)+1
        n = len(self.pairs)
        out = {}
        for k in sorted(need):
            q = v[k]
            if k == 'firm':
                e = self.T.E[q]
                q = [e.en, W.term('signs', e.en, 'ko') if e.kind == 'shop' else e.ko]
            elif hasattr(q, 'exact'):
                q = [q.g, self.T.ko_name(q)[0]]
            out[k] = q
        self.pairs.append([kind, i, a.n, b.n, out])
        self.done.add((min(a.n, b.n), max(a.n, b.n)))
        self.of[a.n].append(n)
        self.of[b.n].append(n)
