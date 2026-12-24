"""The town written down: one record for everybody, one file for the companion (sheets) and one for the game (citizens.dat)."""
import datetime as dt
import json
import math
import struct
import zlib
from pathlib import Path

from . import atlas, outings
from .atlas import KINDS, S
from .lives import NOW
from .before import Before
from .between import Between
from .persons import CLUBS, TRAITS, W, rnd
from .works import HOUSES, TITLES, TRADES

HERE = Path(__file__).resolve().parent
LEDGER = HERE/'ledger.json'

# How Lara is spoken to: English, Korean.
CALLS = [('miss', '아가씨'), ('love', '아가씨'), ('my dear', '아가씨'), ('madam', '손님'), ('', '저기요'), ('miss', '선생님'), ('miss', '누나'), ('miss', '언니'), ('dear', '새댁'), ('mate', '저기요')]


class Book:
    def __init__(self, folk, cares, weeks, net, bound, written=None, say=lambda *a: None):
        self.told = {}
        self.F, self.C, self.K, self.T, self.P = folk, cares, weeks, folk.T, folk.P
        self.net, self.bound = net, bound
        self.written = written or {}
        self.number()
        self.others = {}
        self.rows = {}
        self.old = Before(folk, cares.M)
        self.B = Between(folk, cares.busy)
        for p in folk.L:
            self.rows[self.k[p.n]] = self.record(p)
        self.places = self.name_places()
        self.matters = [self.fact(m) for m in cares.M.list]
        self.pairs = [[kind, i, self.k[a], self.k[b], v] for kind, i, a, b, v in self.B.pairs]
        from .voices import Live, Voices
        self.live = Live(self, self.matters, self.pairs)
        Voices(self, self.live, {self.k[p.n]: self.told[p.n] for p in folk.L}, say)

    def fact(self, m):
        """A matter with the town's numbers in it."""
        q = {k: v for k, v in m.items() if k != 'p'}
        q['p'] = {k: self.ref(v) if isinstance(v, int) else v for k, v in m['p'].items()}
        return q

    def voice_of(self, p):
        """The people and years one brings up without being asked: for the tails of stuff.txt."""
        F, T, P, by = self.F, self.T, self.P, self.C.by
        t = set(F.tags[p.n])
        out = {}
        put = lambda k, n: out.__setitem__(k, self.k[n]) if n is not None and n in self.k else None
        tie = sorted(F.tie[p.n].items(), key=lambda q: (-q[1][2], q[0]))
        f = next((n for n, v in tie if v[2] >= 40 and v[0] != 'next'), None)
        put('f', f)
        if f is not None:
            out['fy'] = F.tie[p.n][f][1]
        put('g', next((n for n in F.near[p.n] if n != f and n in by and by[n].exact() > 24 and by[n].hh is not p.hh), None))
        if p.job and T.E[p.job[0]].kind != 'none':
            put('w', next((n for n in sorted(T.E[p.job[0]].staff, key=lambda n: rnd('w', p.n, n)) if n not in (p.n, f) and n in by and by[n].exact() > 18 and by[n].hh is not p.hh), None))
            e = T.E[p.job[0]]
            out['firm'] = [e.en, W.term('signs', e.en, 'ko') if e.kind == 'shop' else e.ko]
        m = T.mate(p)
        if m is not None and m.hh is p.hh:
            put('mate', m.n)
        kids = [k for k in p.kids if k in by]
        put('small', next((k for k in kids if 2 <= P[k].exact() < 5 and P[k].hh is p.hh), None))
        put('kid', next((k for k in kids if 5 <= P[k].exact() < 16 and P[k].hh is p.hh), None))
        put('grown', next((k for k in kids if P[k].exact() >= 18 and P[k].hh is not p.hh), None))
        up = next((k for k in (p.mo, p.fa) if k in by and by[k].hh is p.hh), None)
        put('any', m.n if m is not None and m.hh is p.hh else up if up is not None else next((k for k in kids if P[k].hh is p.hh and P[k].exact() > 5), None))
        late = next((q[0] for q in reversed(p.mates) if q[4] == 'd'), None)
        if late is not None:
            out['late'] = self.ref(late)
            t.add('yr_wid')
        for tag, kinds in (('yr_laid', ('laid_off', 'shut')), ('yr_strike', ('strike',)), ('yr_came', ('came',)), ('yr_war', ('war2', 'bombed', 'evac'))):
            e = next(((y, k) for y, kind, k in reversed(p.ev) if kind in kinds and y < 1994), None)
            if e is None or tag == 'yr_strike' and e[1].get('scab') or tag == 'yr_came' and ('gen1' not in t or p.age(e[0]) < 17) or rnd('yr', tag, p.n) < .3:
                continue
            t.add(tag)
            out['y0'] = e[0]
            if tag == 'yr_laid':
                z = T.E[e[1]['e']]
                out['firm0'] = [z.en, W.term('signs', z.en, 'ko') if z.kind == 'shop' else z.ko]
            break
        out['street'], out['street2'] = self.C.M.street(p), list(self.next_street(p))
        out['addr'] = [F.address(p.hh.unit, 'en'), F.address(p.hh.unit, 'ko')]
        self.told[p.n] = t
        return out

    def next_street(self, p):
        """A street round the corner."""
        if not hasattr(self, '_mid'):
            self._mid = []
            for name, _, line, *_ in [list(s)+[0] for s in self.T.plan['streets']]:
                self._mid.append((name, line[len(line)//2]))
        _, _, x, z, a = self.F.at[p.n]
        own = self.F.streets[a[1]] if a[0] in 'hfo' else ''
        near = sorted((math.dist((x, z), q), name) for name, q in self._mid if name != own)[:4]
        name = near[int(rnd('ns', p.n)*len(near))][1]
        return name, W.term('streets', name, 'ko')

    # ------------------------------------------------------------------------------------------------ numbers for life
    def number(self):
        old = json.loads(LEDGER.read_text(encoding='utf8')) if LEDGER.exists() else {}
        key = lambda p: p.key or f'{p.g} {p.s} {p.born}.{p.day}'
        n = len(self.F.L)
        self.k, used = {}, set()
        for p in self.F.L:
            v = old.get(key(p))
            if v is None and p.n in self.F.was:
                v = old.get(f'{self.F.was[p.n]} {p.s} {p.born}.{p.day}')
            if v is None:
                v = old.get(getattr(self.F.T, 'was', {}).get(p.n))
            if v is not None and v < n and v not in used:
                self.k[p.n] = v
                used.add(v)
        left = [v for v in range(n) if v not in used]
        rest = sorted((p for p in self.F.L if p.n not in self.k), key=lambda p: rnd('number', key(p)))
        for p, v in zip(rest, left):
            self.k[p.n] = v
        self.ledger = {key(p): self.k[p.n] for p in self.F.L}
        assert len(set(self.k.values())) == n and len(self.ledger) == n

    def save_ledger(self):
        rows = sorted(self.ledger.items(), key=lambda q: q[1])
        with open(LEDGER, 'w', encoding='utf8', newline='\n') as f:
            f.write('{\n'+',\n'.join(f'{json.dumps(a, ensure_ascii=False)}: {b}' for a, b in rows)+'\n}\n')

    def ref(self, n):
        """A citizen's number, or 'o12' for somebody who is dead or gone."""
        if n is None or n < 0:
            return None
        if n in self.k:
            return self.k[n]
        key = f'o{n}'
        if key not in self.others:
            p = self.P[n]
            g, s = self.T.ko_name(p)
            self.others[key] = [p.g, p.s, g, s, p.sex, p.born, p.died, p.why, p.out[1] if p.out and not p.died else '', p.out[0] if p.out else 0]
        return key

    # ------------------------------------------------------------------------------------------------ the record
    def kin(self, p):
        P, T = self.P, self.T
        out, seen = [], {p.n}
        self.side = {}                                      # grandparents and grandchildren who are not in the file: over a mother (daughter) or a father (son)

        def add(rel, n):
            if n is not None and n >= 0 and n not in seen:
                seen.add(n)
                out.append([rel, self.ref(n)])
        she = lambda n, f, m: f if P[n].sex == 'f' else m
        for q in reversed(p.mates):
            o = q[0]
            if not q[2]:
                add('partner' if q[3] == 'c' else she(o, 'wife', 'husband'), o)
            elif q[4] == 'd':
                add('late_wife' if P[o].sex == 'f' else 'late_husband', o)
            else:
                add('ex_wife' if q[3] == 'm' and P[o].sex == 'f' else 'ex_husband' if q[3] == 'm' else 'ex', o)
        add('mother', p.mo)
        add('father', p.fa)
        for q in sorted(T.siblings(p), key=lambda q: q.born):
            if q.died and q.died-q.born < 1:
                continue
            half = (p.mo, p.fa) != (q.mo, q.fa)             # the same from both sides
            add(('half_' if half else '')+she(q.n, 'sister', 'brother'), q.n)
        for k in p.kids:
            if not (P[k].died and P[k].died-P[k].born < 1):
                add(she(k, 'daughter', 'son'), k)
        for k in p.kids:
            for g in P[k].kids:
                if not P[g].died:
                    add(she(g, 'granddaughter', 'grandson'), g)
                    if g not in self.k:
                        self.side[self.ref(g)] = P[k].sex
        m = T.mate(p)
        for k in (p.mo, p.fa):
            if k >= 0:
                for g in (P[k].mo, P[k].fa):
                    if g >= 0 and (g in self.k or p.exact() < 40):
                        add(she(g, 'grandmother', 'grandfather'), g)
                        if g not in self.k:
                            self.side[self.ref(g)] = P[k].sex
                n = 0
                for a in T.siblings(P[k]):
                    if a.n in self.k and n < 2:
                        add(she(a.n, 'aunt', 'uncle'), a.n)
                        n += 1
                        for c in a.kids[:2]:
                            if c in self.k:
                                add('cousin', c)
                if p.exact() < 18 and P[k].hh is p.hh:
                    x = T.mate(P[k])
                    if x is not None and x.n not in (p.mo, p.fa) and x.hh is p.hh:
                        add('stepfather' if x.sex == 'm' else 'stepmother', x.n)
        if m is not None:
            for k in (m.mo, m.fa):
                if k in self.k:
                    add(she(k, 'mother_in_law', 'father_in_law'), k)
            for k in m.kids:
                if k not in p.kids and k in self.k and P[k].hh is p.hh:
                    add(she(k, 'stepdaughter', 'stepson'), k)
        return out[:26]

    def voice(self, p):
        """Level of Korean, how Lara is addressed."""
        a, t = p.exact(), self.F.tags[p.n]
        r = rnd('voice', p.n)
        f = self.F.main_field(p) if not p.job else TITLES[p.job[1]]['field']
        if a < 13:
            return 0, 6 if p.sex == 'm' else 7
        if a < 20:
            return 0, 6 if p.sex == 'm' and r < .6 else 7 if p.sex == 'f' and r < .7 else 4
        lv = 0
        if a >= 72 and r < (.62 if p.sex == 'm' else .5) and 'gen1' not in t:
            lv = 2
        elif p.sex == 'm' and a > 34 and (f in ('policing', 'customs', 'security', 'banking', 'law', 'hotels', 'church', 'funerals', 'morse', 'sea_rescue', 'council', 'pilotage') and r < .8 or 'pri+' in t and r < .45 or r < .10) or f in ('policing', 'hotels') and r < .7:
            lv = 1
        if lv == 1:
            return 1, 3 if f in ('hotels', 'banking', 'shop', 'law', 'insurance') else 0
        if a >= 60:
            return lv, 1 if r < .35 else 2 if r < .7 else 8 if p.sex == 'f' and r > .93 else 0
        if f in ('shop', 'market', 'pubs', 'hair', 'catering', 'taxis', 'buses') and a > 30:
            return lv, 1 if r < .6 else 3
        if 'edu3' in t:
            return lv, 5 if r < .5 else 0
        return lv, 1 if a > 38 and r < .4 and 'gen1' not in t else 9 if p.sex == 'm' and a < 34 and r < .4 else 0 if r < .75 else 4

    def record(self, p):
        F, T = self.F, self.T
        st = F.status(p)
        g, s = T.ko_name(p)
        q = dict(k=self.k[p.n], g=p.g, s=p.s, gk=g, sk=s, sex=p.sex, b=(dt.date(p.born, 1, 1)+dt.timedelta(p.day)).isoformat(), org=p.org, gen=p.gen, f=p.faith, st=st)
        if p.maid:
            q['maid'] = p.maid
        if p.mixed:
            q['mix'] = p.mixed
        if p.came:
            q['came'] = [p.came[0], p.came[1], p.came[2]]
        i = p.hh.unit
        q['ad'], q['adk'] = F.address(i, 'en'), F.address(i, 'ko')
        q['unit'], q['since'] = T.U[i][0], max(p.hh.since, p.homes[-1][1] if p.homes else 0, p.born)
        q['st_no'] = F.at[p.n][0]
        q['hh'] = [self.k[o.n] for o in p.hh.who if o is not p]
        if p.homes and p.homes[0][2] == 'born' and p.homes[0][0] is not None and p.homes[0][0] >= 0:
            q['born_at'] = [F.address(p.homes[0][0], 'en'), F.address(p.homes[0][0], 'ko')]
        if p.job:
            e = T.E[p.job[0]]
            q['job'] = [p.job[0], p.job[1], p.job[2], F.hours.get(p.n) or '', self.K.pace[p.n]]
        q['past'] = [[j[0], j[1], j[2], j[3], j[4]] for j in p.jobs if j[3]-j[2] >= 1][-6:]
        q['sch'] = [[a, b, c] for a, b, c in p.sch if a]
        if p.mo >= 0 or p.fa >= 0:
            q['up'] = [[self.work_when(k, p.born+8) for k in (p.fa, p.mo)], len([1 for z in T.siblings(p)]), sum(1 for z in T.siblings(p) if (z.born, z.n) < (p.born, p.n))]
        q['kin'] = self.kin(p)
        q['ev'] = []
        first, bp = self.old.rows(p)
        if bp:
            q['bp'] = bp
        if p.n in self.C.M.far:
            q['far'] = [[rel, en, ko, sex, born] for rel, en, ko, sex, born in self.C.M.far[p.n]]
        rows = sorted([(e[0], 0 if e[2]['q'][1] >= 0 else 2, i, e) for i, e in enumerate(first)]+[(e[0], 1, i, e) for i, e in enumerate(F.years(p, len(first)))], key=lambda z: z[:3])
        for y, kind, k in (z[3] for z in rows):
            k = dict(k)
            if 'o' in k:
                k['o'] = self.ref(k['o'])
            q['ev'].append([y, kind, k])
        if self.side:
            q['side'] = {str(r): x for r, x in self.side.items() if [str(r)] and any(z == r for _, z in q['kin'])}
        q['tr'] = F.tr[p.n]
        a = p.exact()
        for name, n in (('manner', 1+(rnd('m2', p.n) < .5)), ('temper', 1), ('habit', 1+(a > 12)), ('taste', 1+(rnd('t2', p.n) < .6)), ('pocket', 2 if a > 5 else 1), ('belief', 1 if a < 16 else 1+(rnd('b2', p.n) < .5)), ('want', 1), ('fear', 1), ('regret', 1 if a > 8 else 0), ('proud', 1)):
            if a >= 3 and n:
                q[name] = F.pick(name, p, n)
        f = F.main_field(p)
        if f and f in W.TRADES and a >= 16:
            rows = W.TRADES[f]
            self.tips = getattr(self, 'tips', {})
            i = min(range(len(rows)), key=lambda i: (self.tips.get((f, i), 0), rnd('tip', p.n, i)))
            if self.tips.get((f, i), 0) < 80:
                q['tip'] = [f, i]
                all_ = [(j[3]-j[2]+1, j[1]) for j in p.jobs]+([(NOW-p.job[2]+1, p.job[1])] if p.job else [])
                if all_ and TITLES[all_[-1][1]]['field'] != f:          # it is of a trade he has left
                    q['tip_was'] = max(z for z in all_ if TITLES[z[1]]['field'] == f)[1]
                self.tips[f, i] = self.tips.get((f, i), 0)+1
        years = sum(j[3]-j[2] for j in p.jobs if TITLES[j[1]]['field'] == f)+(NOW-p.job[2] if p.job and TITLES[p.job[1]]['field'] == f else 0)
        if f:
            q['field'] = [f, years]
        purse = max(o.status for o in p.hh.who)
        q['money'] = 0 if purse < 1.6 else 1 if purse < 2.2 else 2 if purse < 3.3 else 3 if purse < 4.3 else 4
        q['ill'] = [h for h, _ in p.health]+[t for t in ('smoker',) if t in F.tags[p.n]]
        q['hob'] = sorted(t for t in F.tags[p.n] if t in HOBBY_WORDS)
        q['club'] = F.club.get(p.n, [])
        q['tie'] = [[t[0], self.k[n], t[1], t[2]] for n, t in sorted(F.tie[p.n].items(), key=lambda z: -z[1][2])[:9]]
        q['iss'] = [[key, role, self.k.get(o) if o is not None else None, picks, shift, self.ref(kin)] for key, role, o, picks, shift, kin in self.C.has.get(p.n, [])]
        q['know'] = [[self.k[n], what, int(true), self.k.get(src, -1)] for n, what, true, src in self.C.know.get(p.n, [])]
        q['mat'] = [list(z) for z in self.C.M.has[p.n]]
        q['btw'] = self.B.of[p.n]
        q['say'] = self.voice_of(p)
        q['vo'] = list(self.voice(p))
        q['look'] = self.look(p, st)
        q['pace'] = self.K.pace[p.n]
        if p.hh.n in self.K.minder and a < 8:
            q['mind'] = self.k[self.K.minder[p.hh.n]]
        q['meet'] = [[d, round(h, 2), what, [self.k[o] for o in who]] for d, h, what, who in sorted(set((d, round(h, 2), w, tuple(o)) for d, h, w, o in self.K.meet.get(p.n, [])))][:10]
        if p.n in self.K.local and self.K.local[p.n] is not None:
            q['pub'] = self.K.local[p.n]
        q['wk'] = [self.lines(p, d) for d in range(8)]
        sp = {str(v): self.lines(p, v) for v in outings.BASE if (p.n, v) in self.K.day}         # a home match, August: only whose day is another
        if sp:
            q['sp'] = sp
        if p.n in self.K.roster:
            q['post'] = list(self.K.roster[p.n][:2])
        if p.key:
            q['key'] = p.key
            q.update(self.written.get(p.key, {}))
        return q

    def lines(self, p, d):
        return [[m, place, why, flags, self.k[lead] if lead >= 0 else -1, [self.k[o] for o in follow]] for m, place, why, flags, lead, follow in self.K.day[p.n, d]]

    def work_when(self, n, y):
        if n is None or n < 0:
            return None
        p = self.P[n]
        for j in p.jobs+([p.job+(NOW, '')] if p.job else []):
            if j[2] <= y+2 and j[3] >= y-2:
                return j[1]
        return None

    def look(self, p, st):
        """[kind when about his own business, kind on the way to work or school] for people_look()."""
        a, f = p.exact(), p.sex == 'f'
        own = ('girl' if f else 'boy') if a < 13 else ('teengirl' if f else 'teenboy') if a < 18 else ('youngwoman' if f else 'youngman') if a < 31 else ('oldwoman' if f else 'oldman') if a > 64 else ('woman' if f else 'man')
        work = own
        if st in ('school',) and a < 17:
            work = 'schoolgirl' if f else 'schoolboy'
        elif p.job:
            w = TITLES[p.job[1]]['look']
            work = {'office': 'officewoman' if f else 'officeman', 'police': 'policewoman' if f else 'police', 'warden': 'wardenwoman' if f else 'warden', 'docker': 'docker' if not f else own, 'builder': 'builder' if not f else own}.get(w, own)
            if p.job[1] in ('security', 'guard_train'):
                work = own
        return [own, work]

    # ------------------------------------------------------------------------------------------------ places by name
    def name_places(self):
        """[kind, English, Korean, street, u, v] of every place of the net."""
        T, pr = self.T, self.T.plan['premises']
        find = [(s[0], s[2]) for s in T.plan['streets']]
        import numpy as np
        pts = np.array([(x, z, i) for i, (n, line) in enumerate(find) for x, z in dense(line)])
        out = []
        label = {}
        for key, refs in sorted(T.site.items(), key=lambda q: 'faith' in HOUSES.get(q[0], {})):          # a congregation above a shop is what people call the door
            e = T.E[key]
            for q in refs:
                if q in self.bound and key not in ('away',):
                    if e.kind == 'shop':
                        label[self.bound[q]] = (e.en, W.term('signs', e.en, 'ko'), key)
                    else:
                        label[self.bound[q]] = (e.en, e.ko, key)
        for t, (x, z, ident) in enumerate(T.towers):
            from .persons import BLOCKS
            q = self.bound.get(ident if ident[0] == 'p' else ('h', ident[1]))
            label[q] = (BLOCKS[t % len(BLOCKS)], W.term('blocks', BLOCKS[t % len(BLOCKS)], 'ko'), '')
        names = {'bench': ('a bench', '벤치'), 'stop': ('the bus stop', '버스 정류장'), 'stall': ('a market stall', '시장 좌판'), 'quay': ('the railings', '물가 난간'), 'monument': ('the monument', '기념비'), 'phone': ('the phone box', '공중전화'), 'post': ('the postbox', '우체통'),
                 'news': ('the news stand', '신문 가판대'), 'edge': ('the road out of town', '도시 밖으로 나가는 길'), 'grass': ('the grass', '잔디밭'), 'home': ('a house', '집'), 'cafe': ('a cafe table', '카페 야외석'), 'works': ('a workshop', '작업장'), 'office': ('an office', '사무실'),
                 'shop': ('a shop', '가게'), 'pub': ('a pub', '술집'), 'school': ('the school', '학교'), 'church': ('the Minster', '대성당'), 'station': ('the station', '역'), 'hall': ('City Hall', '시청')}
        parks = [('Queen\'s Park', '퀸스 공원', 309, 397, 30), ('Abbey Meadows', '애비 메도스', 92, 266, 25), ('Northfield Green', '노스필드 그린', 207, 416, 14), ('St Agnes Green', '세인트애그니스 그린', 107, 170, 14), ('Alder Green', '올더 그린', 102, 392, 14),
                 ('Castle Mound', '성터', 168, 317, 16), ('Market Place', '장터', 198, 295, 15), ('Exchange Square', '거래소 광장', 266, 341, 17), ('the Pleasure Beach', '부두 놀이터', 329, 88, 18), ('Minster Close', '대성당 마당', 172, 276, 20)]
        for i, q in enumerate(self.net):
            u, v = float(q['x'])/S, float(q['z'])/S
            kind = KINDS[q['kind']]
            j = int(np.argmin((pts[:, 0]-u)**2+(pts[:, 1]-v)**2))
            street = find[int(pts[j, 2])][0]
            en, ko, key = label.get(i, names[kind]+('',))
            for a, b, x, z, r in parks:
                if q['kind'] > 9 and math.dist((x, z), (u, v)) < r:
                    street = a
                    break
            out.append([kind, en, ko, street, round(u, 1), round(v, 1), key])
        return out

    # ------------------------------------------------------------------------------------------------ the companion's file
    def firms(self):
        out = {}
        for key, e in self.T.E.items():
            h = HOUSES.get(key, {})
            k = [e.en, e.ko if e.kind != 'shop' else W.term('signs', e.en, 'ko'), h.get('full', e.en), h.get('fullko', e.ko if e.kind != 'shop' else W.term('signs', e.en, 'ko'))]
            out[key] = k+[e.trade, len([n for n in e.staff if n in self.k]), e.kind, e.open]
        return out

    def save(self, path):
        """'KMF1', length and block: one packed table, then the people forty at a time."""
        from .persons import CLUBS
        n = len(self.rows)
        pack = lambda v: zlib.compress(json.dumps(v, ensure_ascii=False, separators=(',', ':')).encode(), 9)
        parts = []
        for i in range(0, n, 40):
            parts.append(pack([self.rows[k] for k in range(i, min(n, i+40))]))
        head = pack(dict(n=n, calendar=outings.calendar(), bases=[b for _, b in outings.SPECIAL], matters=self.matters, pairs=self.pairs, others=self.others, places=self.places, firms=self.firms(), clubs={c[0]: [c[2], c[3], c[4], c[5], c[6], len(self.F.members[c[0]])] for c in CLUBS},
                         titles={k: [t['en'], t['ko'], t['field'], t['look']] for k, t in TITLES.items()}, trades={k: [t['en'], t['ko'], t['days'], t['a'], t['b']] for k, t in TRADES.items()},
                         streets=[[s[0], s[2]] for s in self.T.plan['streets']], calls=CALLS, sizes=[len(p) for p in parts]))
        with open(path, 'wb') as f:
            f.write(struct.pack('<4sI', b'KMF1', len(head))+head+b''.join(parts))


def dense(line, step=1.5):
    out = []
    for (a, b), (c, d) in zip(line, line[1:]):
        n = max(1, int(math.dist((a, b), (c, d))/step))
        out += [(a+(c-a)*i/n, b+(d-b)*i/n) for i in range(n)]
    out.append(tuple(line[-1]))
    return out


HOBBY_WORDS = {'crossword', 'cinema_goer', 'walker', 'books', 'records', 'gardening', 'baking', 'computers_h', 'photography_h', 'birds', 'models', 'cycling', 'sewing', 'guitar', 'television', 'skateboard', 'games', 'football', 'swimming_h', 'drawing', 'snooker', 'cards',
               'rovers', 'dog', 'bets', 'pub', 'car', 'churchgoer', 'tea', 'smoker'}
