"""Who is what to whom: relations.txt read, the facts of a town found in kingsmere.folk, packed for the game, and reckoned with.

    from townsfolk import relations
    web = relations.Web(folk)                   # half a second; folk is sheets.Folk
    web.facts(k)                                # [Fact], the most telling first
    web.what(a, b)                              # the facts from a to b
    web.stance(a, b)                            # what a feels for b: Feel, eight gauges
    relations.REL['owes'].inverse               # 'is_owed_by'

A fact is said of the one who holds it: Fact(rel='owes', to=17) among the facts of 5 means '5 owes 17'. The same fact stands with 17 as
'is_owed_by' 5. What a feels for b stands with a and may be another thing than what b feels for a.

`python -B -I relations.py ../../../src/city_relations.inl` writes the names, words, numbers and rules for the game.

Not kept but found, by whoever asks: friend_of (whoever he feels 45 and more for, outside the family: he may think so and she not), but for the ties that are nothing else; and
the game's table has no knows_trouble_of, which the talk has from 'know'.

REL in citizens.dat: eight bytes a fact, sorted by the one it is said of, then by the number itself, so that all there is between two people
stands together and is found by halving. From the top:
    to 14 | rel 8 | warmth + 100, 8 | since - 1880, 7 | knows 2 | kind of cause 2 | cause 14 | word 9
warmth is that of the one who holds the fact and the same in every row of the pair. Cause: 0 as it is written (kin, neighbours, the diary),
1 a matter and its number, 2 something that happened (since is its year), 3 a rule and its number. word: of the family, what the holder calls
the other in Korean (kin_ko.py; KINW has the words from 1 on).
"""
import re
import struct
import zlib
from collections import defaultdict, namedtuple
from pathlib import Path

from . import figures, kin_ko, words as W

GAUGES = ('warmth', 'admiration', 'envy', 'trust', 'fear', 'wariness', 'respect', 'debt')
Feel = namedtuple('Feel', GAUGES)
FAMILIES = ('kin', 'house', 'work', 'affection', 'matters', 'past', 'follows')
ADDS = ('matters', 'follows')                               # these change what there is; the others are what there is to begin with
KNOWS = ('all', 'circle', 'two', 'one')
CLASSES = ('Person', 'Resident', 'Adult', 'Child', 'Dead', 'Figure')
GIVEN, MATTER, EVENT, RULE = range(4)
Fact = namedtuple('Fact', 'rel to since until because knows warmth')
Rule = namedtuple('Rule', 'name id when to said')            # when: [(yes or no, word, kind of matter or '', arguments)]; to: the relation from a to b
Relation = namedtuple('Relation', 'name id inverse family frm to knows long never feel words call')
AGG, COU, WAR, TAL, HUM, NEAT, PAT, TRU, PRI, WOR = range(10)


def _eight(text, where):
    v = [int(q) for q in text.split()]
    if len(v) != 8 or not all(-100 <= q <= 100 for q in v):
        raise ValueError(f'{where}: eight numbers wanted')
    return Feel(*v)


def _words(text, where):
    """'is' of one side: {'en': (of a woman, of a man), 'ko': ...}"""
    en, ko = W._two(text, where)
    two = lambda t: tuple(q.strip() for q in t.split('~')) if '~' in t else (t, t)
    return {'en': two(en), 'ko': two(ko)}


LOOKED_UP = {'same_firm': 2, 'grown': 1, 'child': 1, 'near': 2, 'younger': 3, 'many': 3, 'worked_together': 2, 'same_matter': 2}


def _when(text, where):
    out = []
    for part in (q.strip() for q in text.split('&')):
        m = re.fullmatch(r'(not )?(\w+)(?::(\w+))?\(([^)]*)\)', part)
        if not m:
            raise ValueError(f'{where}: {part}')
        out.append((not m[1], m[2], m[3] or '', tuple(q.strip() for q in m[4].split(','))))
    return out


def _read():
    """(REL {name: Relation}, MATTERS {kind: [(a, name, b, until endings, from endings, knows or None)]}, NAMED rows, RULES, CHECKS, TOLD {kind: [(who, name, whom)]})"""
    blocks, matters, named, rules, checks, told, cur, sec = [], {}, [], [], [], {}, None, None
    for no, row in W._rows('relations.txt'):
        at = f'relations {no}'
        if row.startswith('=='):
            head = [q.strip() for q in row[2:].split('|')]
            names = [q.strip() for q in head[0].split(' / ')]
            frm, to = head[2].split()
            cur = dict(names=names, family=head[1], frm=frm, to=to, knows=head[3], long=head[4], never=[], at=at)
            if head[1] not in FAMILIES or frm not in CLASSES or to not in CLASSES or head[3] not in KNOWS or head[4] not in ('life', 'since', 'while'):
                raise ValueError(f'{at}: {row}')
            blocks.append(cur)
        elif row.startswith('['):
            sec, cur = row[1:-1], None
        elif cur is not None:
            word, _, rest = row.partition(' ')
            if word == 'never':
                cur['never'] = rest.split()
            elif word in ('feel', 'is', 'call'):
                cur[word] = [q.strip() for q in rest.split(' / ')]
            else:
                raise ValueError(f'{at}: what is {word}')
        elif sec == 'matters':
            kind, _, rest = row.partition('|')
            rows = matters.setdefault(kind.strip(), [])
            for part in filter(None, (q.strip() for q in rest.split(';'))):
                m = re.fullmatch(r'(\w+) (\w+) (\w+)((?: \[[^\]]+\])*)', part)
                if not m:
                    raise ValueError(f'{at}: {part}')
                more = dict((q.split()[0], q.split()[1:]) for q in re.findall(r'\[([^\]]+)\]', m[4]))
                if set(more) - {'until', 'from', 'knows'}:
                    raise ValueError(f'{at}: {part}')
                rows.append((m[1], m[2], m[3], tuple(more.get('until', ())), tuple(more.get('from', ())), more.get('knows', [None])[0]))
        elif sec == 'rules':
            name, what, said = (q.strip() for q in re.split(r'(?<!\|)\|(?!\|)', row))
            when, _, then = what.partition('=>')
            then = _when(then, at)[0]
            if then[3] != ('a', 'b'):
                raise ValueError(f'{at}: a rule says something of a and b')
            rules.append(Rule(name, len(rules), _when(when, at), then[1], W._two(said, at)))
        elif sec == 'told':
            kind, _, rest = row.partition('|')
            told[kind.strip()] = [tuple(q.split()) for q in rest.split(';')]
        elif sec == 'checks':
            name, when, wrong = (q.strip() for q in row.split('|'))
            checks.append((name, _when(when, at), wrong))
        elif sec == 'named':
            which, name, said = (q.strip() for q in re.split(r'(?<!\|)\|(?!\|)', row))
            which = tuple((q.split(':')[0], int(q.split(':')[1]) if ':' in q else 25 if q == 'trust-' else 30) for q in which.split())
            if any(q.rstrip('-') not in GAUGES for q, _ in which):
                raise ValueError(f'{at}: {which}')
            named.append((which, W._two(name, at), W._two(said, at)))
    rel = {}
    for b in blocks:
        n, at = b['names'], b['at']
        two = len(n) == 2
        for i, name in enumerate(n):
            side = lambda key: b[key][i] if len(b[key]) > 1 else b[key][0]
            if name in rel:
                raise ValueError(f'{at}: {name} twice')
            if two and any(len(b[key]) != 2 for key in ('feel', 'is')):
                raise ValueError(f'{at}: both sides wanted')
            rel[name] = Relation(name, len(rel), n[1-i] if two else name, b['family'], (b['frm'], b['to'])[i] if two else b['frm'], (b['to'], b['frm'])[i] if two else b['to'], b['knows'], b['long'],
                                 set(b['never']), _eight(side('feel'), at), _words(side('is'), at), tuple(side('call').split()))
    if len(rel) > 255:
        raise ValueError('more names than eight bits hold')
    for name, r in rel.items():                             # what excludes another is excluded by it
        for q in r.never:
            if q not in rel:
                raise ValueError(f'relations: {name} never {q}: who is that')
    for name, r in list(rel.items()):
        for q in list(r.never):
            rel[q].never.add(name)
            rel[r.inverse].never.add(rel[q].inverse)
            rel[rel[q].inverse].never.add(r.inverse)
    for kind, rows in matters.items():
        for a, name, b, until, start, knows in rows:
            if name not in rel or knows is not None and knows not in KNOWS:
                raise ValueError(f'relations: matter {kind}: {name}')
    for name, when, to in [(r.name, r.when, r.to) for r in rules]+[(c[0], c[1], None) for c in checks]:
        for _, word, kind, args in when:
            if word not in rel and LOOKED_UP.get(word) != len(args) or kind and kind not in matters or to is not None and to not in rel:
                raise ValueError(f'relations: {name}: {word}({",".join(args)})')
    for kind, rows in told.items():
        for row in rows:
            if kind != '*' and kind not in matters or len(row) != 3 or row[1] not in rel or not {row[0], row[2]} <= {'hid', 'from', 'a', 'b', 'c'}:
                raise ValueError(f'relations: told {kind}: {row}')
    return rel, matters, named, rules, checks, told


REL, MATTERS, NAMED, RULES, CHECKS, TOLD = _read()
BY_ID = list(REL)
FRIENDLY = 45                                               # src/city_citizens.cpp kFriendly
LAST_KIN = 1+max(r.id for r in REL.values() if r.family == 'kin')
UNKEPT = ('knows_trouble_of', 'has_trouble_known_by')

# What the lists of kingsmere.folk call it: the relation of the one whose sheet it is to the other. 'mother': the other is his mother.
KIN = {'wife': 'married_to', 'husband': 'married_to', 'partner': 'partner_of', 'ex_wife': 'ex_of', 'ex_husband': 'ex_of', 'ex': 'ex_of', 'mother': 'child_of', 'father': 'child_of', 'son': 'parent_of', 'daughter': 'parent_of',
       'stepmother': 'step_child_of', 'stepfather': 'step_child_of', 'stepson': 'step_parent_of', 'stepdaughter': 'step_parent_of', 'brother': 'sibling_of', 'sister': 'sibling_of', 'half_brother': 'half_sibling_of', 'half_sister': 'half_sibling_of',
       'grandmother': 'grandchild_of', 'grandfather': 'grandchild_of', 'grandson': 'grandparent_of', 'granddaughter': 'grandparent_of', 'aunt': 'nephew_of', 'uncle': 'nephew_of', 'cousin': 'cousin_of',
       'mother_in_law': 'child_in_law_of', 'father_in_law': 'child_in_law_of', 'late_wife': 'widow_of', 'late_husband': 'widow_of'}
TIE = {'love': 'courting', 'friend': 'friend_of', 'work': 'colleague_of', 'school': 'school_with', 'next': 'next_door_to', 'club': 'clubmate_of', 'home': 'countryman_of'}
EVENT_OF = {'spoke_for': 'got_the_job_through', 'took_over': 'took_over_from', 'took_in': 'took_in', 'raised_by': 'was_taken_in_by', 'share': 'shared_rooms_with'}
BOSSES = ('manager', 'bank_manager', 'manager_shop', 'landlord', 'shopkeeper', 'head', 'foreman_yard', 'skipper', 'sister', 'sergeant', 'team_lead')


def firms(p):
    """Where he works and has worked."""
    return {q[0] for q in p.get('past', ())} | ({p['job'][0]} if p.get('job') else set())


def rnd(*key):
    return (zlib.crc32(repr(key).encode()) & 0xffffffff)/4294967296.


clip = lambda v, lo=-100, hi=100: lo if v < lo else hi if v > hi else int(round(v))


class Web:
    """All the facts of a town, and what they feel for one another."""

    def __init__(self, folk):
        self.F, self.n = folk, folk.n
        self.P = [folk[k] for k in range(folk.n)]
        self.of = [dict() for _ in range(folk.n)]           # k: {(relation, to): (since, knows, kind of cause, cause)}
        self.warm = {}                                      # (a, b): what the ties and the two tempers make of it
        self.close = [dict() for _ in range(folk.n)]        # k: {to: the first of their relations that is not of this year}
        self.gone = [defaultdict(list) for _ in range(folk.n)]      # those who are not in the file: {'o12': [relation]}
        self.age = [folk.age(p) for p in self.P]
        self.known()
        self.matters()
        self.best()
        self.quiet()
        self.follow()

    # ------------------------------------------------------------------------------------------------ what is written
    def put(self, a, name, b, since=0, why=GIVEN, cause=0, knows=None):
        if a == b:
            return
        r = REL[name]
        knows = KNOWS.index(knows or r.knows)
        for x, q, y in ((a, r, b), (b, REL[r.inverse], a)):
            self.of[x].setdefault((q.id, y), (since, knows, why, cause))
            if q.family not in ADDS and q.id < self.close[x].get(y, 999) and not unaware(q):
                self.close[x][y] = q.id

    def known(self):
        P = self.P
        for k, p in enumerate(P):
            for word, ref in p['kin']:
                if word not in KIN:
                    raise ValueError(f'kin {word} is not in relations.py')
                if isinstance(ref, int):
                    self.put(k, KIN[word], ref)
                else:
                    self.gone[k][ref if isinstance(ref, str) else tuple(map(str, ref))].append(KIN[word])
            for kind, o, since, warm in p['tie']:
                self.put(k, 'knows_through_work' if kind == 'work' and not firms(p) & firms(P[o]) else TIE[kind], o, since)
                self.warm[k, o] = clip(4+.62*warm+18*(rnd('skew', k, o)-.5)+.14*(p['tr'][WAR]-50)-(12 if warm < 20 else 0), -40, 70)
        for k, p in enumerate(P):
            for o in p['hh']:
                if o != k and not any(y == o and BY_ID[r] not in ('courting',) and REL[BY_ID[r]].family in ('kin', 'affection') for r, y in self.of[k]):
                    self.put(k, 'lives_with', o)
            for y, kind, q, *_ in p['ev']:
                if kind in EVENT_OF and isinstance(q, dict) and isinstance(q.get('o'), int):
                    self.put(k, EVENT_OF[kind], q['o'], y, EVENT)
            for about, *_ in p.get('know', ()):
                if isinstance(about, int):
                    self.put(k, 'knows_trouble_of', about)
        self.work(P)

    def best(self):
        """Who is whose best friend, and whom one cannot stand; after the quarrels, which spoil both."""
        bad = {REL[n].id for n in ('fell_out_with', 'cannot_stand', 'blames', 'is_blamed_by')}
        count = defaultdict(int)
        for k, p in enumerate(self.P):
            spoilt = {y for r, y in self.of[k] if r in bad}
            for kind, o, since, warm in p['tie']:
                if o in spoilt and not self.kin(k, o):      # whatever they were to one another
                    self.warm[k, o] = min(self.warm[k, o], 20)
            mine = sorted(((self.warm[k, o], o) for kind, o, _, _ in p['tie'] if kind != 'love' and not self.kin(k, o)), reverse=True)
            for w, o in mine[:4]:
                if w > 47 and count[o] < 9 and o in self.close[k]:
                    count[o] += 1
                    self.put(k, 'has_for_best_friend', o)
                    break
        for k, p in enumerate(self.P):
            for kind, o, since, warm in p['tie']:
                if self.warm[k, o] <= 4 and self.age[k] > 15 and not self.kin(k, o) and not {REL['best_friend_of'].id, REL['has_for_best_friend'].id} & {r for r, y in self.of[k] if y == o}:
                    self.put(k, 'cannot_stand', o)

    def quiet(self):
        """What the other one mostly does not know: whom somebody looks up to, and of whom a few think more than they should."""
        P, some = self.P, 0
        alone = lambda k: not any(BY_ID[r] in ('married_to', 'partner_of', 'courting', 'engaged_to') for r, _ in self.of[k])
        for k, p in enumerate(P):
            t, mine = p['tr'], [(self.warm[k, o], o, kind) for kind, o, _, _ in p['tie'] if not self.kin(k, o) and self.warm[k, o] > 26]
            if 12 < self.age[k] < 45 and rnd('admires', k) < .10:
                up = [(P[o]['tr'][COU]+P[o]['tr'][NEAT]+w/2, o) for w, o, kind in mine if self.age[o] > self.age[k]+4 and kind in ('work', 'club', 'next', 'home') and P[o]['tr'][COU] > 54]
                if up:
                    self.put(k, 'admires', max(up)[1])
            if 21 < self.age[k] < 68 and alone(k) and rnd('heart', k) < .05 and some < 60:
                dear = [(w, o) for w, o, kind in mine if self.age[o] > 21 and abs(self.age[o]-self.age[k]) < 11 and P[o]['sex'] != p['sex'] and alone(o)]
                if dear:
                    some += 1
                    self.put(k, 'in_love_with', max(dear)[1])

    # ------------------------------------------------------------------------------------------------ rules and checks
    def index(self):
        """{relation: {a: {b}}}, friends among them."""
        by = {n: defaultdict(set) for n in REL}
        for k, rows in enumerate(self.of):
            for r, y in rows:
                by[BY_ID[r]][k].add(y)
        for a, others in enumerate(self.close):
            for b in others:
                if self.friend(a, b):
                    by['friend_of'][a].add(b)
        return by

    def test(self, word, args, bound):
        v = [bound.get(q, q) for q in args]
        P = self.P
        if word == 'grown':
            return self.age[v[0]] > 17
        if word == 'child':
            return self.age[v[0]] < 18
        if word == 'same_firm':
            x, y = P[v[0]].get('job'), P[v[1]].get('job')
            return bool(x and y and x[0] == y[0] and x[0] not in ('own', 'away', 'sea'))
        if word == 'worked_together':
            return bool(firms(P[v[0]]) & firms(P[v[1]]))
        if word == 'near':
            return v[1] in self.close[v[0]]
        if word == 'younger':
            return int(P[v[0]]['b'][:4])+int(v[2]) > int(P[v[1]]['b'][:4])
        if word == 'many':
            return len(self.by[v[0]].get(v[1], ())) > int(v[2])
        if word == 'same_matter':
            x, y = (self.of[v[0]].get((REL[n].id, v[1])) for n in ('hides_from', 'confides_in'))
            return x[2] == y[2] == MATTER and x[3] == y[3]
        raise ValueError(word)

    def solve(self, when, bound=None):
        """Every way the conditions can be met: {a, b, x}. They are taken as they stand, each narrowing the next."""
        def step(i, bound):
            if i == len(when):
                yield dict(bound)
                return
            yes, word, kind, args = when[i]
            if word in LOOKED_UP:
                if self.test(word, args, bound) == yes:
                    yield from step(i+1, bound)
                return
            u, v = args
            table, back = self.by[word], self.by[REL[word].inverse]
            fits = lambda x, y: not kind or (z := self.of[x].get((REL[word].id, y))) is not None and z[2] == MATTER and self.F.matters[z[3]]['k'] == kind
            if u in bound and v in bound:
                if (bound[v] in table.get(bound[u], ()) and fits(bound[u], bound[v])) == yes:
                    yield from step(i+1, bound)
            elif u in bound:
                for y in sorted(table.get(bound[u], ())):
                    if y not in bound.values() and fits(bound[u], y):
                        yield from step(i+1, {**bound, v: y})
            elif v in bound:
                for x in sorted(back.get(bound[v], ())):
                    if x not in bound.values() and fits(x, bound[v]):
                        yield from step(i+1, {**bound, u: x})
            else:
                for x in sorted(table):
                    for y in sorted(table[x]):
                        if fits(x, y):
                            yield from step(i+1, {**bound, u: x, v: y})
        yield from step(0, bound or {})

    def follow(self):
        """The rules, once each in their order: what one finds the next can use."""
        self.by = self.index()
        self.over = {}                                      # (a, relation, b): the x it went over
        self.found = defaultdict(int)
        for r in RULES:
            to = REL[r.to]
            for z in list(self.solve(r.when)):
                a, b = z['a'], z['b']
                if (to.id, b) in self.of[a] or to.never & {n for n in to.never if b in self.by[n].get(a, ())}:
                    continue
                self.put(a, r.to, b, 0, RULE, r.id)
                self.by[r.to][a].add(b)
                self.by[to.inverse][b].add(a)
                self.over[a, to.id, b] = z.get('x')
                self.found[r.name] += 1

    def check(self):
        """[(what is wrong, a, b)]: what cannot be."""
        out = []
        for a, rows in enumerate(self.of):
            have = defaultdict(set)
            for r, y in rows:
                have[y].add(BY_ID[r])
                if (REL[REL[BY_ID[r]].inverse].id, a) not in self.of[y]:
                    out.append((f'{BY_ID[r]} without its inverse', a, y))
            for y, names in have.items():
                for n in names:
                    for q in REL[n].never & names:
                        if n < q:
                            out.append((f'{n} and {q} at once', a, y))
        for a, rows in enumerate(self.of):
            for r, y in rows:
                if REL[BY_ID[r]].family == 'kin' and not kin_ko.word(self, a, y, BY_ID[r]):
                    out.append((f'{BY_ID[r]}: no Korean word for it', a, y))
        for name, when, wrong in CHECKS:
            if when[0][1] == 'many':
                rel, who, n = when[0][3]
                out += [(wrong, a, None) for a, y in self.by[rel].items() if len(y) > int(n)]
            else:
                out += [(wrong, z['a'], z.get('b')) for z in self.solve(when)]
        return out

    def strong(self, step=1, day=87):
        """(how many of the feelings between two who know each other are above 70 or below -40, those of them without a cause, how many pairs)"""
        n = far = none = 0
        for a in range(0, self.n, step):
            by = defaultdict(list)
            for (r, y), z in self.of[a].items():
                by[y].append((r, z))
            for y, facts in by.items():
                n += 1
                if any(v > 70 or v < -40 for v in self.stance(a, y, day)):
                    far += 1
                    none += not any(REL[BY_ID[r]].family in ADDS or z[2] != GIVEN for r, z in facts)
        return far, none, n

    def says(self, a, fact, lang='en'):
        """What the other one is to a, to stand after 'X is' or 'X[은]': 'my brother', '우리 형'."""
        r = REL[fact.rel]
        own = kin_ko.word(self, a, fact.to, r.name) if lang == 'ko' and r.family == 'kin' and not isinstance(fact.to, tuple) else None
        sex = self.P[fact.to]['sex'] if isinstance(fact.to, int) else self.F.bare(fact.to)[4] if isinstance(fact.to, str) else 'm'
        return own or r.words[lang][sex != 'f']

    def regard(self, k, figure, day=87):
        """What he feels for one of the famous (figures.FIGURES), before he has met them."""
        return Feel(*figures.regard(k, self.P[k], self.age[k], figure, day))

    def why(self, a, fact, lang='en'):
        """How a would say why it is so; '' where there is no rule to it."""
        if not fact.because or fact.because[0] != 'rule':
            return ''
        rule, i = RULES[fact.because[1]], 1 if lang == 'ko' else 0
        x = self.over.get((a, REL[fact.rel].id, fact.to))
        if rule.to != fact.rel or x is None and '{x}' in rule.said[i]:
            return ''
        who = {'b': fact.to, 'x': x}

        def put(m):
            name, _, part = m[1].partition('.')
            return self.F.gendered(who[name])[part] if part else self.F.first(who[name], lang)
        return re.sub(r'\{([a-z.A-Z]+)\}', put, rule.said[i])

    def kin(self, a, b):
        return self.close[a].get(b, 999) < LAST_KIN

    def friend(self, a, b):
        """Whether a would call b a friend."""
        return b in self.close[a] and not self.kin(a, b) and self.warmth(a, b) >= FRIENDLY

    def work(self, P):
        """One above everybody who has somebody above him, and a teacher to every child."""
        firm, school = defaultdict(list), defaultdict(list)
        for k, p in enumerate(P):
            if p.get('job') and 'vis' not in p:
                firm[p['job'][0]].append(k)
        for key, who in sorted(firm.items()):
            if key in ('own', 'away', 'sea', 'market'):
                continue
            top = [k for k in who if P[k]['job'][1] in BOSSES]
            teach = [k for k in who if P[k]['job'][1] in ('teacher', 'infant')]
            school[key] = teach
            for k in who:
                if top and k not in top:
                    b = top[int(rnd('boss', key, P[k]['job'][1], k//40)*len(top))]
                    self.put(b, 'boss_of', k, max(P[b]['job'][2], P[k]['job'][2]))
        for k, p in enumerate(P):
            if p['st'] == 'school' and p['sch'] and not p['sch'][-1][2] and school.get(p['sch'][-1][0]):
                t = school[p['sch'][-1][0]]
                self.put(t[self.age[k] % len(t)], 'teacher_of', k)
        self.before(P)
        self.trade(P)

    def before(self, P):
        """Who was in the forces with whom, and whose old teacher somebody is."""
        there = defaultdict(list)
        for k, p in enumerate(P):
            for y, kind, q, *_ in p['ev']:
                if kind in ('ns', 'war2') and isinstance(q, dict) and isinstance(q.get('at'), str):
                    there[kind, q['at'], y//2].append((y, k))
        for key, who in sorted(there.items()):
            for (y, a), (_, b) in zip(who[::2], who[1::2]):
                self.put(a, 'served_with', b, y, EVENT)
        taught = defaultdict(list)                          # school: [(from, to, teacher)]
        for k, p in enumerate(P):
            for key, title, a, b, *_ in list(p.get('past', ()))+([p['job'][:3]+[1997]] if p.get('job') else []):
                if title in ('teacher', 'infant', 'head'):
                    taught[key].append((a, b, k))
        count = defaultdict(int)
        for k, p in enumerate(P):
            if not 18 <= self.age[k] <= 58:
                continue
            for key, a, b in (q[:3] for q in p['sch'] if q[0] in taught):
                for since, until, t in taught[key]:
                    if since <= a+1 and until >= a+2 and t != k and self.age[t] > self.age[k]+9 and count[t] < 7 and rnd('taught', t, k) < .12:
                        count[t] += 1
                        self.put(t, 'taught', k, a+1, EVENT)
                        break

    def trade(self, P):
        """Two who keep the same sort of shop near enough to look in at each other's window."""
        keep = defaultdict(list)
        for k, p in enumerate(P):
            if p.get('job') and p['job'][1] in ('shopkeeper', 'landlord', 'butcher_a') and p['job'][0] in self.F.firms and len(self.F.firms[p['job'][0]]) > 4:
                at = next((q[1] for day in p['wk'][1:5] for q in day if q[2] == 1), None)
                if at is not None:
                    keep[self.F.firms[p['job'][0]][4]].append((k, self.F.places[at][4], self.F.places[at][5]))
        for kind, who in sorted(keep.items()):
            for a, x, z in who:
                near = min(((abs(x-u)+abs(z-v), b) for b, u, v in who if b != a and P[b]['job'][0] != P[a]['job'][0]), default=None)
                if near and near[0] < (60 if kind == 'pub' else 140):
                    self.put(a, 'competitor_of', near[1])

    # ------------------------------------------------------------------------------------------------ what this year has put between them
    def matters(self):
        """The rows of [matters], for everybody who is in the file. Whether one still holds on a day: holds()."""
        for i, m in enumerate(self.F.matters):
            for a, name, b, until, start, knows in MATTERS.get(m['k'], ()):
                x, y = m['p'].get(a), m['p'].get(b)
                if isinstance(x, int) and isinstance(y, int) and x != y:
                    if start and m['e'] not in start or name == 'would_leave' and self.P[y]['st'] == 'visitor':
                        continue
                    self.put(x, name, y, 0, MATTER, i, knows)

    def holds(self, name, matter, day):
        """Whether a fact out of a matter is still true, or true yet, on a day of the year."""
        m = self.F.matters[matter]
        inv = REL[name].inverse
        for a, q, b, until, start, _ in MATTERS.get(m['k'], ()):
            if q in (name, inv):
                last = m['at'][-1] if m['at'] else 999
                over = m['e'] in until and day >= (m['at'][0] if m['at'] else 999)
                early = m['e'] in start and day < (m['at'][0] if m['at'] else last)
                return not (over or early)
        return True

    # ------------------------------------------------------------------------------------------------ asking
    def warmth(self, a, b):
        """What a has for b, before this year's matters: from their tie, else from the first relation between them and a's temper."""
        if (a, b) in self.warm and not self.kin(a, b):
            return self.warm[a, b]
        base = self.close[a].get(b)
        if base is None:
            return 0
        w = REL[BY_ID[base]].feel.warmth
        return clip(w+16*(rnd('skew', a, b)-.5)+.14*(self.P[a]['tr'][WAR]-50), -40, 70)

    def facts(self, k, day=87):
        """Everything he is to anybody, the most telling first. `to` is a number, or the key of somebody who is not in the file."""
        out = []
        for (r, to), (since, knows, why, cause) in sorted(self.of[k].items()):
            name = BY_ID[r]
            if why == MATTER and not self.holds(name, cause, day):
                continue
            because = {GIVEN: None, MATTER: ('matter', cause), EVENT: ('event', since), RULE: ('rule', cause)}[why]
            out.append(Fact(name, to, since or None, None, because, KNOWS[knows], self.warmth(k, to)))
        out += [Fact('friend_of', o, self.of[k][r, o][0] or None, None, None, 'circle', self.warmth(k, o)) for o, r in self.close[k].items() if self.friend(k, o) and (REL['friend_of'].id, o) not in self.of[k]]
        out.sort(key=lambda q: REL[q.rel].id)
        for ref, names in self.gone[k].items():
            out += [Fact(n, ref, None, None, None, REL[n].knows, REL[n].feel.warmth) for n in names]
        return out

    def what(self, a, b, day=87):
        return [q for q in self.facts(a, day) if q.to == b]

    def stance(self, a, b, day=87):
        """What a feels for b on a day: the first relation there is to begin with, what the year has added, and a's own temper."""
        t = self.P[a]['tr']
        base = REL['friend_of'].id if self.friend(a, b) and self.close[a].get(b, 999) > REL['friend_of'].id else self.close[a].get(b)
        v = list(REL[BY_ID[base]].feel) if base is not None else [0, 0, 0, -4, 0, 16, 8, 0]
        lo, hi = -40, 70                                    # as far as anybody goes without a reason
        if base is not None:
            v[0] = self.warmth(a, b)
            if self.of[a].get((base, b), (0, 0, GIVEN))[2] != GIVEN:
                lo, hi = -100, 100
        for (r, y), (_, _, why, cause) in self.of[a].items():
            q = REL[BY_ID[r]]
            if y == b and q.family in ADDS and q.name not in UNKEPT and (why != MATTER or self.holds(q.name, cause, day)):
                v = [x+z for x, z in zip(v, q.feel)]
                lo, hi = -100, 100
        return Feel(*(max(lo, min(hi, x)) for x in temper(v, t)))

    # ------------------------------------------------------------------------------------------------ for the game
    def table(self):
        """(where the rows of each begin, the rows): what citizens.dat holds. Rows that say nothing the other side's does not are left out."""
        at, out = [], []
        self.words = ['']                                   # of the family, by number
        number = {'': 0}
        for k in range(self.n):
            at.append(len(out))
            rows = []
            for (r, to), (since, knows, why, cause) in self.of[k].items():
                q = REL[BY_ID[r]]
                if q.name in UNKEPT or unaware(q):
                    continue
                said = kin_ko.word(self, k, to, q.name) or '' if q.family == 'kin' else ''
                if said not in number:
                    number[said] = len(number)
                    self.words.append(said)
                rows.append(pack(to, r, self.warmth(k, to), since, knows, why, cause, number[said]))
            out += sorted(rows)
        at.append(len(out))
        return at, out


def unaware(q):
    """Is it the side that knows nothing of it? Whoever is loved in secret feels what he felt before."""
    return q.knows == 'one' and not any(q.feel) and q.id > REL[q.inverse].id


def temper(v, t):
    """The eight gauges as this temper has them; src/city_citizens.cpp does the same sum."""
    w, a, e, tr, f, c, r, d = v
    return Feel(clip(w), clip(a*(1-.006*(t[PRI]-50)), 0), clip(e*(1+.016*(t[PRI]-50)), 0), clip(tr+.35*(t[TRU]-50)), clip(f*(1-.013*(t[COU]-50)), 0),
                clip(c+.22*(50-t[TRU])+.1*(t[WOR]-50), 0), clip(r*(1+.004*(t[NEAT]-50)), 0), clip(d*(1+.005*(t[WOR]-50)), 0))


def named(v):
    """The one or two names of a mixture: [(English, Korean, how he would put it in English, in Korean)], nothing for next to nothing."""
    for which, name, said in NAMED:
        if all((-v[GAUGES.index(q[:-1])] if q.endswith('-') else v[GAUGES.index(q)]) >= n for q, n in which):
            return which, name, said
    return None


def pack(to, rel, warm, since, knows, why, cause, word=0):
    assert 0 <= to < 1 << 14 and 0 <= cause < 1 << 14 and 0 <= word < 512
    return to << 50 | rel << 42 | (warm+100) << 34 | max(0, min(127, since-1880) if since else 0) << 27 | knows << 25 | why << 23 | cause << 9 | word


def unpack(v):
    since = v >> 27 & 127
    return dict(to=v >> 50, rel=BY_ID[v >> 42 & 255], warmth=(v >> 34 & 255)-100, since=since+1880 if since else 0, knows=KNOWS[v >> 25 & 3], why=v >> 23 & 3, cause=v >> 9 & 16383, word=v & 511)


# ---------------------------------------------------------------------------------------------------- the header
def camel(name):
    return ''.join(q.capitalize() for q in name.split('_'))


def inl():
    quote = lambda t: 'L"'+''.join('\\u%04x' % ord(c) if ord(c) > 127 else '\\'+c if c in '"\\' else c for c in t)+'"'
    rows = lambda names, pre: ['    '+', '.join(pre+camel(n) for n in names[i:i+5])+',' for i in range(0, len(names), 5)]
    out = ['// Made by laras_home/world/townsfolk/relations.py from relations.txt: do not edit.',
           '// A relation is said of the one who holds the fact: ROwes among the rows of 5 with to 17 is "5 owes 17".', 'enum Rel : uint8_t {']
    out += rows(BY_ID, 'R')+['    RCount', '};', 'enum Rule : uint8_t {']+rows([r.name for r in RULES], 'Q')+['    QCount', '};']
    out += [f'enum {n} : uint8_t {{ '+', '.join(p+camel(q) for q in v)+(f', {p}Count' if p == 'G' else '')+' };' for n, p, v in (('Family', 'F', FAMILIES), ('Knows', 'Known', KNOWS), ('Cause', 'Cause', ('given', 'matter', 'event', 'rule')), ('Gauge', 'G', GAUGES))]
    out += ['// name, its inverse, family, who knows of it, what one who holds it feels for the other (or what it adds: FMatters, FFollows),',
            '// what the other is to him: "X is ...", of a woman, of a man, in English and Korean',
            'struct RelRow { const char* name; uint8_t inverse, family, knows; int8_t feel[GCount]; const wchar_t *her, *him, *her_ko, *his_ko; };',
            '// a rule: its name, what it finds, how he who has the fact would say why; {b} the other one, {x} the one it goes over',
            'struct RuleRow { const char* name; uint8_t to; const wchar_t *said, *said_ko; };',
            '// two feelings side by side and what one calls it: the gauges and from where on they count (below nought: + 16), 255 none; the first that fits',
            'struct Mixture { uint8_t a, from_a, b, from_b; const wchar_t *name, *name_ko, *said, *said_ko; };', '#ifdef CITY_RELATIONS_TABLES', 'const RelRow kRelations[RCount] = {']
    for n in BY_ID:
        r = REL[n]
        out.append(f'    {{"{n}", {REL[r.inverse].id}, {FAMILIES.index(r.family)}, {KNOWS.index(r.knows)}, {{{", ".join(map(str, r.feel))}}},')
        out.append(f'     {quote(r.words["en"][0])}, {quote(r.words["en"][1])},')
        out.append(f'     {quote(r.words["ko"][0])}, {quote(r.words["ko"][1])}}},')
    out += ['};', 'const RuleRow kRules[QCount] = {']
    for r in RULES:
        out += [f'    {{"{r.name}", {REL[r.to].id}, {quote(r.said[0])},', f'     {quote(r.said[1])}}},']
    LOOK = ['same_firm', 'grown', 'child', 'near']
    args = 'abx'
    out += ['};', '// The conditions of the rules, one after the other: a relation, or from 240 on what is looked up (same_firm, grown, child, near);',
            '// kind of matter it must come out of, or null; 0 a, 1 b, 2 x.', 'struct When { uint8_t rule, yes, what; const char* kind; uint8_t u, v; };', 'const When kWhen[] = {']
    for r in RULES:
        out.append('    '+' '.join(f'{{{r.id}, {int(yes)}, {240+LOOK.index(w) if w in LOOK else REL[w].id}, {chr(34)+kind+chr(34) if kind else "nullptr"}, {args.index(v[0])}, {args.index(v[-1])}}},' for yes, w, kind, v in r.when))
    out += ['};', '// What is between them once it is out: kind of matter ("*" any other), who, what, whom: 0 1 2 the roles a b c, 3 who hid it, 4 whom from.',
            'struct Out { const char* kind; uint8_t who, rel, whom; };', 'const Out kOut[] = {']
    role = {'a': 0, 'b': 1, 'c': 2, 'hid': 3, 'from': 4}
    out += [f'    {{"{kind}", {role[x]}, {REL[n].id}, {role[y]}}},' for kind, rows in TOLD.items() for x, n, y in rows]
    out += ['};', 'const Mixture kMixtures[] = {']
    for which, name, said in NAMED:
        g = [(GAUGES.index(q.rstrip('-'))+(16 if q.endswith('-') else 0), n) for q, n in which]+[(255, 0)]
        out += [f'    {{{g[0][0]}, {g[0][1]}, {g[1][0]}, {g[1][1]}, {quote(name[0])}, {quote(name[1])},', f'     {quote(said[0])},', f'     {quote(said[1])}}},']
    out += ['};', '#endif']
    F = figures.FIGURES
    out += ['// The famous (figures.txt), Lara first, and the roads by which one hears of them.', 'enum Figure : uint8_t { '+', '.join('Fig'+camel(q.key) for q in F)+', FigCount };',
            'enum Road : uint8_t { '+', '.join('Road'+camel(q) for q in figures.ROADS)+', RoadCount };',
            '// key, name, what one says of them after "X is"; how much of them there is by each road; to admire, envy, like, be wary of; how one speaks who likes them,',
            '// and one who does not', 'struct FigureRow { const char* key; const wchar_t *name, *name_ko, *what, *what_ko; double seen[RoadCount], feel[4]; const wchar_t *likes, *likes_ko, *not_, *not_ko; };',
            '// from a day of the year on there is more of them', 'struct Shown { uint8_t figure, road; int16_t day; double more; const wchar_t *what, *what_ko; };', '#ifdef CITY_RELATIONS_TABLES', 'const FigureRow kFigures[FigCount] = {']
    num = lambda v: f'{v:g}' if '.' in f'{v:g}' else f'{v:g}.'
    for q in F:
        out += [f'    {{"{q.key}", {quote(q.name[0])}, {quote(q.name[1])}, {quote(q.what[0])},', f'     {quote(q.what[1])},', f'     {{{", ".join(map(num, q.seen))}}}, {{{", ".join(map(num, q.feel))}}},']
        out += [f'     {quote(t)},' for side in q.says for t in side][:3]+[f'     {quote(q.says[1][1])}}},']
    out += ['};', '// How somebody takes news of Lara; the same names in the same order as city_fame.h Sort.', '#endif', 'enum Sort : uint8_t { '+', '.join('S'+camel(q) for q in figures.SORTS)+', SCount };', '#ifdef CITY_RELATIONS_TABLES', 'const Shown kShown[] = {']+[f'    {{Fig{camel(q.key)}, {road}, {day}, {num(more)}, {quote(what[0])},\n     {quote(what[1])}}},' for q in F for day, road, more, what in q.on]+['};', '#endif']
    return '\n'.join(out)+'\n'


if __name__ == '__main__':
    raise SystemExit('run it as: run.py relations [OUT.inl] in laras_home/city')
