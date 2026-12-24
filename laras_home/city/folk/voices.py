"""Who says what: no sentence goes round more than five times, and where one is dropped a word of one's own takes its place.

This runs over finished records with the reader the companion uses (townsfolk/sheets.py), so what is counted here is what is said.
"""
import re

from .persons import W, rnd
from townsfolk import matters as M, sheets                   # noqa: E402  (persons.py has put it on the path)

MOST = 5
SAME = 45                                      # a turn of phrase, whatever names are in it
NEWS = 80                                      # the news of a kind of matter, as neighbours tell it
PRONOUN = re.compile(r'\{\w+\.\w+\}')          # 'he' is no fact


class Live(sheets.Folk):
    """The records before they are a file."""

    def __init__(self, book, matters, pairs):
        self.head = {}
        self.n = len(book.rows)
        self.others, self.places, self.firms = book.others, [], book.firms()
        self.clubs, self.calls = {}, []
        from .works import TITLES, TRADES
        self.titles = {k: [t['en'], t['ko'], t['field'], t['look']] for k, t in TITLES.items()}
        self.trades = {k: [t['en'], t['ko'], t['days'], t['a'], t['b']] for k, t in TRADES.items()}
        self.rows, self.matters, self.pairs, self.same = book.rows, matters, pairs, {}

    def __getitem__(self, k):
        return self.rows[k]

    def everybody(self):
        return (self.rows[k] for k in range(self.n))


class Voices:
    def __init__(self, book, live, tags, say=lambda *a: None):
        self.F, self.tags, self.used, self.heard = live, tags, {}, {'en': {}, 'ko': {}}
        order = sorted(live.rows, key=lambda k: rnd('voice', k))
        for k in order:
            self.years(live.rows[k])
        for k in order:
            p = live.rows[k]
            for row in p['mat']:
                self.matter(p, row)
        for k in order:
            live.rows[k]['know'] = [row for row in live.rows[k]['know'] if self.hearsay(live.rows[k], row) is not False]
        n = sum(1 for lang in self.heard.values() for c in lang.values() if c > MOST)
        say(f'{sum(map(len, self.heard.values()))} sentences of matters, {n} of them said by more than {MOST}')

    def ration(self, p, m, i, role, reach, about=None):
        """Which sentences of a line this one leaves out: bits, English from 0, Korean from 8."""
        q = M.LINE[m['k']][i]
        mask = 0
        for lang, text, at in (('en', q[5], 0), ('ko', q[6], 8)):
            keep = 0
            parts = M.units(text)
            worst = []
            tail = True                                     # nothing after it leans on it
            for j, s in reversed(list(enumerate(parts))):
                try:
                    said = M.tell(self.F, p, m, s, lang, role, reach, about=about)
                except KeyError:
                    said = s
                n = self.heard[lang].get(said, 0)
                key = (lang, m['k'], i, j)
                bare = not any(q in m['t'] or q in m['n'] or q in m['m'] or q in m['d'] for q in (z.replace('_ko', '') for z in W.names(s)))
                if j and (n >= MOST and '{' not in PRONOUN.sub('', s) or tail and bare and self.used.get(key, 0) >= SAME):
                    mask |= 1 << at+j
                    worst.append((0, n, j, said))
                else:
                    self.heard[lang][said] = n+1
                    self.used[key] = self.used.get(key, 0)+1
                    keep += 1
                    tail = False
            if not keep and worst:                          # somebody has to say it
                _, n, j, said = min(worst)
                mask &= ~(1 << at+j)
                self.heard[lang][said] = n+1
        return mask

    def matter(self, p, row):
        mid, role = row[:2]
        m = self.F.matters[mid]
        drops, tails = {}, {}
        for stage in range(len(m['at'])+1):
            for reach in 'osdct':
                z = M.pick(m, mid, role, stage, reach)
                if z is None or z[0] in drops:
                    continue
                drops[z[0]] = self.ration(p, m, z[0], role, reach)
            z = M.pick(m, mid, role, stage, 'o')
            if z is not None and z[1][1] == stage and (drops[z[0]] or stage == 0):
                t = self.tail(p, m, mid, stage)
                if t is not None:
                    tails[stage] = t
        row[2:] = [[v for i, d in sorted(drops.items()) if d for v in (i, d)], [v for s, t in sorted(tails.items()) for v in (s, t)]]

    def tail(self, p, m, mid, stage):
        child = self.F.age(p) < 16
        sec = 'tail.child' if child else 'tail'
        have = p['say']
        busy = {v for v in m['p'].values() if not isinstance(v, list)}
        tags = set(self.tags[p['k']])
        for name, cond in (('f', 'friend'), ('g', 'near'), ('w', 'mate')):
            if have.get(name) is not None and have[name] not in busy:
                tags.add(cond)
        some = []
        for i, q in enumerate(W.STUFF[sec]):
            if not W.holds(q[0], tags, {'a': self.F.age(p)}) or i in [t for r in p['mat'] for t in (r[3][1::2] if len(r) > 3 else [])]:
                continue
            need = set(W.names(q[1]+q[2]))
            if any(n in ('f', 'g', 'w', 'mate', 'kid', 'small', 'grown', 'any', 'late') and (have.get(n) is None or have[n] in busy) for n in need if n != 'k') or 'k' in need and have.get(self.F.house(q[0])) in busy | {None}:
                continue
            if any(n not in have and n not in ('k', 'age') for n in need):
                continue
            if self.used.get((sec, i), 0) < 60:
                some.append((self.used.get((sec, i), 0)*(.7 if len(q[0]) > 1 else 1)+25*rnd('tail', p['k'], mid, stage, i), i, q))
        for _, i, q in sorted(some, key=lambda z: z[:2])[:8]:
            text = [self.F.tail(p, sec, i, lang) for lang in ('en', 'ko')]
            parts = [M.sentences(t) for t in text]
            if all(self.heard[lang].get(s, 0) < MOST for lang, some_ in zip(('en', 'ko'), parts) for s in some_):
                for lang, some_ in zip(('en', 'ko'), parts):
                    for s in some_:
                        self.heard[lang][s] = self.heard[lang].get(s, 0)+1
                self.used[sec, i] = self.used.get((sec, i), 0)+1
                return i
        return None

    def years(self, p):
        """Which words each of his years is told in. A turn that stays in the mind goes to five people in the town, any other to
        no more than sixty; the rest say it plainly, and with something else that is true of that year."""
        F = self.F
        done = set()
        for e in p['ev']:
            y, kind, k = e
            if kind in ('own', 'b4'):
                continue
            name = {'came': 'came_'+k.get('why', 'work'), 'eleven': 'eleven_ok' if k.get('ok') else 'eleven_no', 'parted': 'parted_'+k.get('why', 'grew_apart')}.get(kind, kind)
            if kind == 'came' and name not in W.EVENTS:
                name = 'came_work'
            if kind == 'war2' and k.get('pow'):
                name = 'war2_pow'
            if kind == 'strike' and k.get('scab'):
                name = 'strike_scab'
            if kind == 'bought' and not any(r in sheets.WED for r, _ in p['kin']):
                name = 'bought_solo'
            rows = W.EVENTS.get(name)
            if not rows:
                continue
            v = {'age': k.get('age', 15), 'age_then': y-int(p['b'][:4]), 'n': k.get('n', 0)}
            if p.get('sch'):
                v['sch'] = 1
            ok = F.ways(p, name, v, y)
            top = lambda i: 5 if 'rare' in rows[i][0] else 60
            own = [i for i in ok if 'plain' not in rows[i][0] and self.used.get((name, i), 0) < top(i) and not ('rare' in rows[i][0] and 'rare' in done)]
            if own and rnd('yr', p['k'], y, kind) < .75:
                i = min(own, key=lambda i: (self.used.get((name, i), 0)/top(i)+.5*rnd('yw', p['k'], y, name, i)))
            else:
                plain = [i for i, q in enumerate(rows) if 'plain' in q[0] and ('sch' in v or '{sch' not in q[1])] or ok
                i = min(plain, key=lambda i: (self.used.get((name, i), 0), i))
            self.used[name, i] = self.used.get((name, i), 0)+1
            k['r'] = i
            if 'rare' in rows[i][0]:
                done.add('rare')
            if 'plain' in rows[i][0] and rnd('yx', p['k'], y, kind) < .8:
                some = [c for c in F.details(p, y, kind) if (c if c < 9 else c//100*100+9) not in done]
                if some:
                    c = min(some, key=lambda c: (c == 0, rnd('yd', p['k'], y, c)))
                    done.add(c if c < 9 else c//100*100+9)
                    k['x'] = c

    def hearsay(self, p, row):
        """What he has heard of somebody, and what he makes of it, if anything. False: that story has been round enough."""
        about, what = row[:2]
        if not isinstance(what, list):
            if isinstance(what, str) and what[1:].isdigit():
                n = self.used.get(('rumour', what), 0)
                self.used['rumour', what] = n+1
                return n < NEWS
            return
        if isinstance(what[0], str):
            return
        mid, role = what
        m = self.F.matters[mid]
        z = M.pick(m, mid, role, 0, 'h')
        if z is not None:
            n = self.used.get(('news', m['k'], z[0]), 0)
            if n >= NEWS:
                return False
            self.used['news', m['k'], z[0]] = n+1
        drops = {}
        for stage in range(len(m['at'])+1):
            z = M.pick(m, mid, role, stage, 'h')
            if z is not None and z[0] not in drops:
                drops[z[0]] = self.ration(p, m, z[0], 'h', 'h', about=about)
        view = []
        luck = rnd('vw', p['k'], about, mid)
        if luck > .38:
            a = self.F.age(p)
            tie = next((t for t in p['tie'] if t[1] == about), None)
            kin = any(ref == about for _, ref in p['kin'])
            tags = set(self.tags[p['k']]) | {'k:'+m['k']} | {'hob:'+h for h in p.get('hob', ())} | ({'rel:family'} if kin else {'rel:'+tie[0]} if tie else set())
            some = []
            if role == 'a' and (a > 15 or m['k'] in ('lost_toy', 'move_up', 'saving', 'broke_it', 'team', 'nan')):
                some += [(self.used.get(('side', m['k'], i), 0), 1, ['s', i]) for i in range(len(W.SIDE.get(m['k'], ())))]
            for i, (cond, en, _) in enumerate(W.BECAUSE):
                if a < 16 and 'a<16' not in cond:
                    continue
                year = []
                rest = []
                for c in cond:
                    if c.startswith('ev:'):
                        year = [e[0] for e in p['ev'] if e[1] in [z[3:] for z in c.split('/')] and a-(1997-e[0]) > 14]
                        if not year:
                            break
                    else:
                        rest.append(c)
                else:
                    if '{yr}' in en:
                        year = [tie[2]] if tie else []
                        if not year or 1997-year[0] < 3:
                            continue
                    if W.holds(rest, tags, {'a': a}):
                        some.append((self.used.get(('because', i), 0), 0 if year or any(c[:5] in ('field', 'rel:s', 'rel:f') for c in rest) else 2, ['b', i]+year[:1]))
            some = [q for q in some if q[0] < 40]
            some.sort(key=lambda q: q[0]/40+.25*q[1]+.9*rnd('vo', p['k'], mid, str(q[2])))
            for q in some[:1]:
                view.append(q[2])
            if luck > .86:                                  # one who says what he would do, and why
                view += next(([q[2]] for q in some[1:] if view and q[2][0] != view[0][0]), [])
            view.sort(key=lambda q: q[0] != 's')
            for q in view:
                key = ('side', m['k'], q[1]) if q[0] == 's' else ('because', q[1])
                self.used[key] = self.used.get(key, 0)+1
        row[4:] = [view, [v for j, d in sorted(drops.items()) if d for v in (j, d)]]
        return True
