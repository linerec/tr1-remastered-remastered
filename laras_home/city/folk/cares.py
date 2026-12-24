"""What is on their minds: a matter with something at stake for everybody (matters.py), here and there a small care on top, and
what people know of each other or think they know."""
from random import Random

from .matters import Matters
from .persons import W, rnd
from townsfolk import matters as M                           # noqa: E402  (persons.py has put it on the path)

ODD = [('apart', 'emigrate'), ('apart', 'baby_due'), ('apart', 'underfoot'), ('wedding', 'mixed_match'), ('hip', 'marathon'), ('job_hunt', 'second_job'), ('windfall', 'windfall_not'), ('quitting', 'quiet_bottle'), ('first_flat', 'emigrate'), ('young_love', 'small_ads')]
# A small care that says the same as a matter, or what the matter would deny.
SAME = {'cut': {'yard', 'council_cuts', 'power_close', 'headsets', 'biscuit_line', 'marshend_move', 'last_months', 'promotion'}, 'rival': {'promotion'}, 'last_day': {'last_months', 'underfoot'}, 'lease': {'shop_lease', 'superstore'}, 'takings': {'shop_lease', 'superstore'}, 'seek': {'job_hunt', 'second_job', 'promotion'},
        'parent_care': {'wandering', 'stroke', 'day_centre'}, 'rift': {'brother_rang', 'not_asked'}, 'estate': {'will', 'ashes'}, 'wedding2': {'wedding', 'mixed_match'}, 'due': {'baby_due', 'new_baby'}, 'custody': {'weekends', 'maintenance', 'moving_away'}, 'strain': {'apart', 'wedding'}, 'match2': {'mixed_match', 'wedding'},
        'going': {'nest', 'results', 'a_levels'}, 'back_again': {'nest'}, 'leaving': {'emigrate', 'transfer'}, 'shares2': {'windfall', 'windfall_not'}, 'visa': {'papers', 'remit'}, 'back_home': {'remit', 'no_letter'}, 'arrears': {'transfer', 'damp', 'windfall'}, 'offer': {'transfer', 'damp', 'lift'}, 'wall2': {'party_wall'},
        'loan': {'lent_money'}, 'tick': {'betting', 'syndicate'}, 'operation': {'hip', 'bad_back', 'marathon'}, 'big_house': {'day_centre', 'spare_key', 'first_year'}, 'pension': {'windfall'}, 'fees': {'window_seat', 'day_centre'}, 'exams': {'teen_exams', 'a_levels', 'results'}, 'first_job': {'job_hunt', 'saturday_job'},
        'move_up': {'big_school', 'best_friend', 'moving_away'}, 'adopted': {'found_mother'}, 'start_up': {'second_job', 'transfer'}, 'blame': {'till_short', 'promotion'}, 'street': set(), 'nights': {'night_worker', 'ward_nights'}, 'broke_it': {'window'}}


class Cares:
    SMALL = 5                                               # nobody hears the same small care from more than five people

    def __init__(self, folk, busy=(), say=lambda *a: None):
        """busy: numbers of people whose cares are written by hand."""
        self.F, self.T, self.P = folk, folk.T, folk.P
        self.by = {p.n: p for p in folk.L}
        self.busy = set(busy)
        self.M = Matters(folk, busy, say)
        self.has = {p.n: [] for p in folk.L}                # n: [key, role, other, {pick}, shift, kin]
        self.count = {k: 0 for k in W.ISSUES}
        self.odd = {}
        for a, b in ODD:
            self.odd.setdefault(a, set()).add(b)
            self.odd.setdefault(b, set()).add(a)
        self.r = Random(1997)
        self.give()
        self.hear()

    def rel(self, p, how):
        """The people who are that to him."""
        T, P = self.T, self.P
        ok = lambda n: n in self.by and n not in self.busy
        if how == 'spouse':
            m = T.mate(p)
            return [m.n] if m is not None and ok(m.n) and m.hh is p.hh else []
        if how == 'child':
            return [k for k in p.kids if ok(k)]
        if how == 'parent':
            return [k for k in (p.mo, p.fa) if k >= 0 and ok(k)]
        if how == 'sibling':
            return [q.n for q in T.siblings(p) if ok(q.n)]
        if how == 'neighbour':
            return [n for n in self.F.near[p.n][:4] if ok(n) and self.P[n].hh is not p.hh]
        if how == 'workmate':
            if not p.job or T.E[p.job[0]].kind == 'none':
                return []
            return sorted(n for n in T.E[p.job[0]].staff if n != p.n and ok(n))
        if how == 'friend':
            return sorted(n for n, t in self.F.tie[p.n].items() if t[2] >= 40 and ok(n))
        return []

    def fits(self, p, cond):
        return W.holds(cond, self.F.tags[p.n], {'a': p.exact()})

    def clash(self, n, key):
        mine = {q[0] for q in self.has[n]}
        return key in mine or bool(mine & self.odd.get(key, set())) or bool(mine) or any(key in SAME.get(self.M.list[i]['k'], ()) for i, _ in self.M.has[n])

    def kin_away(self, p, what):
        T, P = self.T, self.P
        if what == 'sib_away':
            pool = [q for q in T.siblings(p) if not q.died and q.out and q.out[2] != 'studies']
        else:
            pool = [P[k] for k in p.kids if not P[k].died and P[k].out and P[k].sex == 'm' and 18 < P[k].exact() < 38]
        return self.r.choice(pool).n if pool else None

    def put(self, p, key):
        q = W.ISSUES[key]
        if min(q.most, self.SMALL) <= self.count[key] or self.clash(p.n, key):
            return False
        other = kin = None
        if q.rel:
            how = q.rel
            pool = self.rel(p, how) if how != 'club' else [n for k in self.F.club.get(p.n, ()) for n in self.F.members[k] if n != p.n and n not in self.busy and 'club:'+q.b[0] in self.F.tags[n]]
            cond = q.b if how != 'club' else []
            pool = [n for n in pool if self.fits(self.by[n], cond) and not self.clash(n, key)]
            if key == 'wedding':
                pool = [n for n in pool if not self.by[n].mates[-1][3] == 'm']
            if not pool:
                return False
            other = min(pool, key=lambda n: (len(self.has[n]), rnd(key, p.n, n)))
        if q.kin:
            kin = self.kin_away(p, q.kin)
            if kin is None:
                return False
        picks = {k: self.r.randrange(len(v)) for k, v in q.pick.items()}
        shift = self.r.randrange(-9, 10)
        self.has[p.n].append([key, 'a', other, picks, shift, kin])
        if other is not None:
            self.has[other].append([key, 'b', p.n, picks, shift, None])
        self.count[key] += 1
        return True

    def give(self):
        """The small ones: to those whose matter leaves them room for it."""
        people = [p for p in self.F.L if p.n not in self.busy and p.exact() >= 3]
        self.r.shuffle(people)
        people.sort(key=lambda p: len(self.M.has[p.n]))
        for key in sorted(W.ISSUES, key=lambda k: -W.ISSUES[k].w):
            pool = [p for p in people if not self.has[p.n] and self.fits(p, W.ISSUES[key].a)]
            for p in pool:
                if self.count[key] >= min(W.ISSUES[key].most, self.SMALL):
                    break
                self.put(p, key)

    # ------------------------------------------------------------------------------------------------ hearsay
    def hear(self):
        """know[n]: [(about, what, true, from)]: what is [matter, role], told as a neighbour tells it, or 'r7' for a tale that is not so."""
        F = self.F
        rum = sum(1 for _ in W._rows('rumours.txt'))
        told = {k: {q[0] for q in L if q[3] == 'h'} for k, L in M.LINE.items()}
        self.know = {p.n: [] for p in F.L}
        for i, m in enumerate(self.M.list):                 # who has a part in it knows it
            if 'a' not in told[m['k']]:
                continue
            named = {name for name in m['p'] if any(q[3] == 'h' and '{'+name in q[5] for q in M.LINE[m['k']])}
            for name, n in sorted(m['p'].items()):
                if name not in 'ab' and name not in named and isinstance(n, int) and n in self.know and n not in self.busy and all(z[0] != i for z in self.M.has[n]) and len(self.know[n]) < 2 and self.by[n].exact() > 5:
                    self.know[n].append((m['p']['a'], [i, 'a'], True, -1))
        for p in F.L:
            r = Random(p.n*17+3)
            a = p.exact()
            if a < 6 or p.n in self.busy:
                continue
            circle = sorted(F.tie[p.n], key=lambda n: (-F.tie[p.n][n][2], n))
            kin = [q.n for q in F.T.siblings(p) if q.n in self.by]+[k for k in list(p.kids)+[p.mo, p.fa] if k in self.by]
            pool = [n for n in circle+kin if n in self.by and self.P[n].hh is not p.hh and (a >= 16 or self.by[n].exact() < 16)]
            r.shuffle(pool)
            out = self.know[p.n]
            mine = {z[0] for z in self.M.has[p.n]} | {q[1][0] for q in out}
            for n in pool[:6]:
                q = self.by[n]
                if len(out) >= 4 or any(z[0] == n for z in out):
                    continue
                other = [m for m in pool if m != n]
                src = r.choice(other) if other and r.random() < .45 else n
                if a >= 14 and r.random() < .14 and q.exact() >= 20:
                    out.append((n, 'r%d' % r.randrange(rum), False, r.choice(other) if other else -1))
                    continue
                rows = [z for z in self.M.has[n] if z[1] in told[self.M.list[z[0]]['k']] and z[0] not in mine and p.n not in self.M.list[z[0]]['p'].values()]
                if n in self.busy or not rows:
                    continue
                z = r.choice(rows)
                mine.add(z[0])
                out.append((n, [z[0], z[1]], True, src if src != n else -1))
