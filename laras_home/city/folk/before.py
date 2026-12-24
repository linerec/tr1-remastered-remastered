"""The years before Kingsmere: for everybody who came, where he was a child, what went over the place, who stayed."""
import re
from random import Random

from .lives import NOW
from .persons import W


class Before:
    def __init__(self, folk, matters):
        self.F, self.T, self.P, self.M = folk, folk.T, folk.P, matters
        self.used = {}

    def root(self, p):
        """The one of the family whose track they all share."""
        P = self.P
        for k in (p.mo, p.fa):
            if k >= 0 and P[k].came and p.came and P[k].came[0] <= p.came[0] and P[k].org == p.org:
                return self.root(P[k])
        m = [q for q in p.mates if P[q[0]].came and p.came and P[q[0]].org == p.org and q[1] <= max(p.came[0], P[q[0]].came[0])]
        if m and m[0][0] < p.n and not any(P[k].came for k in (P[m[0][0]].mo, P[m[0][0]].fa) if k >= 0):
            return P[m[0][0]]
        return p

    def track(self, p):
        q = self.root(p)
        town = p.org in ('british', 'scottish', 'welsh')
        kind = 'town' if town else p.org
        rows = [t for t in W.BEFORE if t['org'] == kind and t['born'][0] <= q.born <= t['born'][1] and t['came'][0] <= p.came[0] <= t['came'][1]]
        if town:
            frm = p.came[2]
            same = [t for t in rows if t['name'] == frm] or [t for t in rows if t['name'] == ('village' if frm in W.TERMS['places'] and frm in VILLAGE else 'other')]
            rows = same
        if not rows:
            rows = [t for t in W.BEFORE if t['org'] == kind and t['name'] not in ('village', 'other')] if not town else []
        if not rows:
            return None, q
        return rows[int(Random(q.n*13+5).random()*len(rows))], q

    def rows(self, p):
        """([[year, 'b4', {...}]], birthplace [en, ko])."""
        if not p.came or p.came[1] == 'with' and p.age(p.came[0]) < 4:
            return [], None
        t, q = self.track(p)
        if t is None:
            return [], None
        came, r = p.came[0], Random(p.n*7+1)
        place = t['places'][int(Random(q.n*3+2).random()*len(t['places']))]
        rows, seen = [], 0
        for i, (when, lo, hi, sex, en, ko) in enumerate(t['rows']):
            y = p.born+int(when[1:]) if when[0] == '+' else int(when)
            a = y-p.born
            if self.used.get((t['at'], i), 0) >= (5 if 'nineteen' in en else 70):
                continue
            if y > came or y == came and when[0] == '+' or not lo <= a <= hi or sex and p.sex != sex or a < 3:
                continue
            rows.append((0 if when[0] != '+' else 1, r.random(), y, i, a))
        most = 4 if p.org not in ('british', 'scottish', 'welsh') else 3
        rows = sorted(rows)[:most]
        out = [[y, 'b4', {'q': [t['at'], i], 'age': a}] for _, _, y, i, a in sorted(rows, key=lambda z: (z[2], z[3]))]
        for e in out:
            self.used[t['at'], e[2]['q'][1]] = self.used.get((t['at'], e[2]['q'][1]), 0)+1
        if t['stay'] and self.used.get((t['at'], -1), 0) < 70 and p.age(came) > 9 and (p is q or len(out) < 3 or r.random() < .5):
            out.append([came, 'b4', {'q': [t['at'], -1], 'age': p.age(came)}])
            self.used[t['at'], -1] = self.used.get((t['at'], -1), 0)+1
        frm = p.came[2]
        for e in out:
            k = e[2]
            k['pl'] = list(place)
            if frm:
                w = W.TERMS['origins'].get(frm)
                k['frm'] = [w[0], w[1]] if w else [frm, W.term('places', frm, 'ko')]
            lines = t['stay'] if k['q'][1] < 0 else t['rows'][k['q'][1]][4:6]
            for name, rel in (('f1', 'sister'), ('m1', 'brother')):
                if '{'+name+'}' in lines[0]+lines[1]:
                    x = self.person(q, rel, lines[0])
                    k[name] = [x[1], x[2]]
                    if not re.search(r'sister|brother|cousin|uncle|son |neighbour', lines[0]):     # say who that is
                        k[name] = [f'my {rel} {x[1]}', ('여동생 ' if rel == 'sister' else '남동생 ')+x[2]]
            if '{sis}' in lines[0]:
                k['sis'] = NOW-self.M.relative(q, 'sister')[4]
        return out, list(place)

    def person(self, q, rel, line):
        if any(w in line for w in ('cousin', 'neighbour', 'son {', 'uncle')) or q.org in ('british', 'scottish', 'welsh'):
            r = Random(q.n*5+len(line))
            sex = 'f' if rel == 'sister' else 'm'
            sibs = [s for s in self.T.siblings(q) if s.sex == sex and not s.died and s.out]
            org = q.org if q.org not in ('scottish', 'welsh') else 'british'
            g = self.T.given(org, sex, q.born+(r.randrange(-6, 7) if 'son {' not in line else 24), (q.g,)) if not sibs or 'cousin' in line else sibs[0].g
            return ['x', g, self.T.ko.get((org, sex, g), g)]
        return self.M.relative(q, rel)


VILLAGE = {'Marsh End', 'Westborough', 'Shipley Halt', 'St Orrin', 'Upper Barrow', 'Netherfold', 'Coldharbour'}
