"""From lives to persons: what ninety years made of everybody who is left on 29 March 1997.

Traits follow from the history (and a little from the parents), friends from desks, streets and pews that were shared,
cares from the situation; lines are drawn from world/townsfolk's lists so that no phrase goes round more than it must.
"""
import datetime as dt
import math
import re
import sys
import zlib
from pathlib import Path
from random import Random

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent.parent/'world'))
from townsfolk import words as W                             # noqa: E402

from .lives import FAITH, NOW, OUTSIDE, TODAY, VANISHED, well_known      # noqa: E402
from .rooms import ROOMS
from .works import HOUSES, TITLES                            # noqa: E402

DAY0 = dt.date(1997, 1, 1)
TRAITS = ('agg', 'cou', 'war', 'tal', 'hum', 'neat', 'pat', 'tru', 'pri', 'wor')
BLOCKS = ['Lapwing House', 'Dunlin House', 'Redshank House', 'Godwit House', 'Turnstone House', 'Avocet House', 'Larch House', 'Alder House', 'Jubilee House', 'Festival House',
          'Coronation House', 'Hope House', 'Prudence House', 'Temperance House', 'Fairway House', 'Beacon House']
LOFTS = ['the Wedge, Dock Road', 'Old Dock Wharf', 'Eastern Granary', 'Custom Point']
LANES = [('Church Lane', '처치 레인'), ('Shore Road', '쇼어 로드'), ('Mill Row', '밀 로'), ('The Green', '더 그린'), ('Station Lane', '스테이션 레인')]
BOATS = [('Dabchick', '댑칙호'), ('Perseverance', '퍼서비어런스호'), ('Old Maud', '올드모드호'), ('Lapwing', '랩윙호'), ('Second Wind', '세컨드윈드호'), ('Tilly B', '틸리비호'), ('Heron', '헤론호'), ('No Hurry', '노허리호'), ('Marigold', '메리골드호')]
# Clubs: key, tag, name, Korean, weekday (0 Monday), from, to, (kind or house) it meets at, ages, share of women, how many
CLUBS = [
    ('band', 'band', 'the Harbour Band', '항구 악단', 1, 19.5, 21.5, 'mission', (12, 80), .25, 26),
    ('minster_choir', 'choir', 'the Minster choir', '대성당 성가대', 2, 18.5, 20., 'minster', (9, 75), .6, 34), ('chapel_choir', 'choir', 'the Chapel Road choir', '채플 로드 성가대', 3, 19.5, 21., 'chapel', (16, 80), .65, 26),
    ('ringers', 'bells', 'the Minster ringers', '대성당 종치기 모임', 4, 19.5, 21., 'minster', (14, 75), .35, 12), ('players', 'drama', 'the Kingsmere Players', '킹스미어 극단', 3, 19.5, 22., 'theatre', (17, 78), .58, 26),
    ('harriers', 'running', 'the Mere Harriers', '미어 달리기 모임', 2, 18.5, 20., 'castle', (16, 62), .35, 44), ('allotments', 'allotment', 'the Allotment Road society', '얼롯먼트 로드 텃밭 모임', 5, 9., 12., 'allotment', (28, 84), .3, 60),
    ('bowls', 'bowls', 'the Abbey Meadows bowls club', '애비 메도스 론볼링 모임', 1, 14., 17., 'meadows', (50, 88), .4, 40), ('bingo', 'bingo', 'the bingo at the Pavilion', '파빌리온 빙고', 4, 19., 21.5, 'pier', (30, 88), .82, 80),
    ('scouts', 'scouts', 'the St Agnes scouts and guides', '세인트애그니스 스카우트', 3, 18.5, 20., 'stagnes', (7, 15), .45, 54), ('youth', 'youth', 'the Friday youth club', '금요일 청소년 모임', 4, 19., 21.5, 'inkerman', (12, 17), .5, 70),
    ('swim', 'swimming', 'the swimming club', '수영 모임', 0, 17.5, 18.75, 'baths', (7, 17), .52, 46), ('juniors', 'juniors', 'the Abbey juniors', '애비 유소년 축구단', 6, 10., 12., 'meadows', (8, 16), .15, 60),
    ('stitch', 'knitting', 'the Tuesday stitchers', '화요일 바느질 모임', 1, 14., 16., 'chapel', (40, 90), .98, 36), ('history', 'history', 'the History Society', '향토사 모임', 0, 19.5, 21., 'library', (35, 85), .45, 30),
    ('dancers', 'dancing', 'the Saturday tea dance', '토요일 무도회', 5, 14.5, 17., 'pier', (45, 85), .58, 44), ('step', 'gym', 'step class at the Baths', '수영장 스텝 운동반', 1, 18., 19., 'baths', (18, 55), .85, 44),
    ('anglers', 'fishing_rod', 'the Mole anglers', '방파제 낚시 모임', 6, 7., 11., 'mole', (14, 80), .06, 40), ('chess', 'chess', 'the chess club', '체스 모임', 3, 19., 21.5, 'library', (12, 85), .15, 20),
    ('toddlers', 'toddlers', 'mothers and toddlers', '엄마와 아기 모임', 1, 10., 11.75, 'chapel', (19, 44), .96, 40), ('day', 'daycentre', 'the day centre', '복지관', 2, 10.5, 15., 'mission', (70, 101), .66, 60),
    ('ballet', 'ballet', 'Saturday ballet', '토요일 발레 교실', 5, 10., 11., 'theatre', (5, 14), .93, 30), ('evening', 'evening_class', 'the Wednesday evening class', '수요일 야간 수업', 2, 19., 21., 'college', (19, 70), .55, 50),
    ('english', 'english_class', 'the English class', '영어 수업', 2, 10., 12., 'college', (22, 70), .6, 30)]
HOBBIES = [('crossword', 3, 40, 99), ('cinema_goer', 5, 13, 70), ('walker', 5, 25, 85), ('books', 5, 9, 99), ('records', 3, 14, 60), ('gardening', 4, 35, 90), ('baking', 3, 25, 85), ('computers_h', 2, 10, 45), ('photography_h', 1.5, 16, 75), ('birds', 1.5, 10, 85),
           ('models', 1.5, 9, 80), ('cycling', 2, 8, 65), ('sewing', 2, 25, 85), ('guitar', 2, 13, 50), ('television', 6, 5, 99), ('skateboard', 1.5, 9, 17), ('games', 3, 7, 28), ('football', 4, 6, 35), ('swimming_h', 2, 7, 70), ('drawing', 2, 5, 80), ('snooker', 2, 15, 65), ('cards', 2, 35, 90)]
NOT_NAMES = {'George Orwell', 'Thomas Hardy', 'George Harrison', 'Robert Plant', 'David Gower', 'Thomas Becket', 'George Best', 'Michael Drake', 'Francis Drake', 'Nick Drake', 'James Cook', 'George Eliot', 'Peter Pan', 'Ruth Ellis', 'Jimmy Hill',
             'Charles Barkley', 'Simon Templar', 'Alan Sugar', 'Paul Weller', 'Arthur Miller', 'Peter Gabriel', 'Jonathan Swift', 'Taylor Swift', 'Christopher Wren', 'Laura Kuenssberg', 'David Essex', 'John Prescott', 'Edward Heath', 'Dennis Potter',
             'Rupert Murdoch', 'Mary Berry', 'Fiona Bruce', 'Philip Larkin', 'Florence Nightingale', 'Julian Barnes', 'Ivor Novello', 'Colin Cowdrey', 'Geoffrey Household', 'Lionel Messi', 'Ian Fleming', 'David Hume', 'Frances Partridge', 'Bernard Manning',
             'Dick Emery', 'Benny Hill', 'Mohammed Ali', 'Muhammad Ali', 'Thomas Tallis', 'Mick Jagger', 'George Foreman', 'Anthony Hopkins', 'Rod Stewart', 'James Mason', 'Paul Simon', 'Michael Palin', 'Alan Partridge', 'Sidney Carton', 'David Copperfield', 'Oliver Twist', 'Martin Luther'}


def rnd(*k):
    return zlib.crc32(':'.join(map(str, k)).encode())/4294967296.


class Persons:
    def __init__(self, town, seed=97, say=lambda *a: None, written=None):
        self.T, self.say, self.r = town, say, Random(seed)
        self.plan = town.plan
        self.streets = [s[0] for s in self.plan['streets']]
        self.written = written or {}
        self.P = town.P
        self.L = [p for p in self.P if p.here and not p.died]
        self.rename()
        self.used = {}
        self.pairs()
        self.tags = {p.n: self.tag(p) for p in self.L}
        self.clubs()
        self.friends()
        for p in self.L:
            self.traits(p)
        for p in self.L:
            self.tags[p.n] |= self.trait_tags(p)
        self.rows = {}

    # ------------------------------------------------------------------------------------------------ names
    def rename(self):
        """No famous names; nobody shares one."""
        fixed = getattr(self.T, 'fixed', set())             # whoever is written by hand, and his family, is called what the file says
        both = lambda p: {f'{p.g} {p.s}', ' '.join(self.T.ko_name(p))}          # Joan and Joanne are one name in Korean
        seen = set().union(*(both(p) for p in self.L if p.n in fixed)) if fixed else set()
        for p in self.L:
            if p.n in fixed:
                continue
            q = f'{p.g} {p.s}'
            n = 0
            while q in NOT_NAMES or both(p) & seen:
                n += 1
                pool = p.org if (p.org, p.sex, p.g) in self.T.ko or n > 40 else 'british'
                if n > 40:                                   # a small stock of names: a neighbour's will do
                    pool = {'somali': 'yemeni', 'yemeni': 'somali', 'kurdish': 'turkish', 'bosnian': 'turkish', 'tamil': 'gujarati'}.get(pool, pool)
                p.g = self.T.given(pool, p.sex, p.born, (p.g,))
                q = f'{p.g} {p.s}'
                if n > 90:
                    break
            seen |= both(p)
        # Whoever is called like somebody well known. With dice of his own, so that nobody else becomes another for it; and he keeps his number.
        self.was = {}
        mine = {p.n for p in self.L}
        for p in self.P:
            if p.n in fixed or not well_known(p.g, p.s):
                continue
            old, dice, self.T.r = p.g, self.T.r, Random(zlib.crc32(f'{p.g} {p.s} {p.n}'.encode()))
            for n in range(99):
                pool = p.org if n < 40 and (p.org, p.sex, p.g) in self.T.ko else 'british' if n < 40 or p.org not in self.T.names else p.org
                p.g = self.T.given(pool, p.sex, p.born, (p.g, old))
                if not well_known(p.g, p.s) and f'{p.g} {p.s}' not in NOT_NAMES and (p.n not in mine or not both(p) & seen):
                    break
            self.T.r = dice
            self.was[p.n] = old
            if p.n in mine:
                seen |= both(p)

    # ------------------------------------------------------------------------------------------------ doors
    def where(self, i):
        """(street number or -1, house number, x, z, how it is written) of a unit."""
        u = self.T.U[i]
        a = u[5]
        if a[0] == 'h':
            zone, x, z, st, n, room, hx, hz = self.plan['homes'][a[1]]
            j, k = a[2], a[3]
            if zone == 'suburb' and j == 1:
                n += 2 if (st, n+2) not in self.taken else 0
                return st, n, x, z, ('h', st, n, '' if n != self.plan['homes'][a[1]][4] else 'a')
            if j < 0 or k == 1:
                return st, n, x, z, ('h', st, n, '')
            if k == 2:
                return st, n, x, z, ('h', st, n, 'a' if j else '')
            return st, n, x, z, ('f', st, n, j+1)
        if a[0] == 't':
            fl = a[2]//6
            return -1, a[1]*1000+a[2], u[6], u[7], ('t', a[1], (fl+1)*10+a[2] % 6+1, fl)
        if a[0] == 'l':
            return -1, 90000+a[1]*1000+a[2], u[6], u[7], ('l', a[1], (a[2]//4+1)*10+a[2] % 4+1, a[2]//4)
        if a[0] == 'o':
            p = self.plan['premises'][a[1]]
            return p[4], p[5], p[2], p[3], ('o', p[4], p[5], p[6])
        if a[0] == 'x':
            return -1, 200000+a[1]*1000+a[2]*2, u[6], u[7], ('x', a[1], a[2]//5+1+(a[2] % 5)*9, a[2] % 5)
        if a[0] == 'v':
            return -1, 300000+a[1]*1000+a[2], u[6], u[7], ('v', a[1], a[2], 0)
        if a[0] == 'g':
            return -1, 420000+a[1], u[6], u[7], ('g', a[1])
        if a[0] == 'r':
            return -1, 410000+list(ROOMS).index(a[1]), u[6], u[7], ('r', a[1])
        return -1, 400000+{'c': 0, 'b': 5000, 'm': 6000}[a[0]]+(a[1]*100+a[2] if a[0] == 'c' else a[1]), u[6], u[7], (a[0],)+tuple(a[1:])

    def address(self, i, lang):
        """The unit as the town writes it."""
        kind, *v = self.where(i)[4]
        ko = lang == 'ko'
        st = lambda k: W.term('streets', self.streets[k], lang)
        if kind == 'h':
            return f'{st(v[0])} {v[1]}{v[2]}번지' if ko else f'{v[1]}{v[2]} {st(v[0])}'
        if kind == 'f':
            return f'{st(v[0])} {v[1]}번지 {v[2]}호' if ko else f'Flat {v[2]}, {v[1]} {st(v[0])}'
        if kind == 't':
            b = BLOCKS[v[0] % len(BLOCKS)]
            return f'{W.term("blocks", b, lang)} {v[1]}호' if ko else f'{v[1]} {b}'
        if kind == 'l':
            return f'{W.term("blocks", LOFTS[v[0]], lang)} {v[1]}호' if ko else f'{v[1]}, {LOFTS[v[0]]}'
        if kind == 'o':
            return f'{st(v[0])} {v[1]}번지 {W.term("signs", v[2], lang)} 위층' if ko else f'over {v[2]}, {v[1]} {st(v[0])}'
        if kind == 'x':
            a, b = LANES[v[2]]
            return f'{W.term("places", OUTSIDE[v[0]][0], lang)} {b} {v[1]}번지' if ko else f'{v[1]} {a}, {OUTSIDE[v[0]][0]}'
        if kind == 'g':
            return f'그랜드 호텔 {v[0]}호실' if ko else f'room {v[0]}, the Grand Hotel'
        if kind == 'r':
            return ROOMS[v[0]][1 if ko else 0]
        if kind == 'c':
            b = ('Belvedere House', 'Larchmount')[v[0]]
            return W.term('blocks', b, lang)+(f' {v[1]+1}호실' if ko else '') if ko else f'room {v[1]+1}, {b}'
        if kind == 'b':
            return f'애비 메도스에 묶인 거룻배 {BOATS[v[0]][1]}' if ko else f'the houseboat {BOATS[v[0]][0]}, Abbey Meadows'
        if kind == 'm':
            return f'선원 쉼터 {v[0]+1}호실' if ko else f"room {v[0]+1}, the Seamen's Rest"
        return f'{W.term("streets", VANISHED[v[0]], lang)}' if ko else VANISHED[v[0]]

    def pairs(self):
        """Who lives next to whom."""
        self.taken = {(h[3], h[4]) for h in self.plan['homes']} | {(p[4], p[5]) for p in self.plan['premises']}
        self.at = {}
        for p in self.L:
            self.at[p.n] = self.where(p.hh.unit)
        rows = {}
        for p in self.L:
            st, n, x, z, a = self.at[p.n]
            key = ('s', st, n % 2) if st >= 0 else ('b', n//1000)
            rows.setdefault(key, {}).setdefault((n, a), []).append(p.n)
        self.near = {}
        for key, doors in rows.items():
            order = sorted(doors)
            for i, q in enumerate(order):
                close = [n for j in range(max(0, i-2), min(len(order), i+3)) if j != i and abs(order[j][0]-q[0]) <= 6 for n in doors[order[j]]]
                for n in doors[q]:
                    self.near[n] = close

    # ------------------------------------------------------------------------------------------------ what one is
    def status(self, p):
        a = p.exact()
        if a < 5 and not (p.sch and a >= 4):
            return 'tot'
        if p.job:
            return 'work'
        if a <= 16 and p.sch and not p.sch[-1][2] or a < 16:
            return 'school'
        if p.sch and not p.sch[-1][2]:
            return 'student'
        if a >= 60:
            return 'retired'
        if a <= 21 and p.edu >= 2 and rnd('st', p.n) < .7 or any(e[1] == 'university' and e[2].get('y1', 0) >= NOW for e in p.ev):
            return 'student'
        if any(e[1] == 'worn_out' for e in p.ev):
            return 'sick'
        if self.T.wants(p, NOW) and not (p.sex == 'f' and rnd('hw', p.n) < .3):
            return 'idle'
        if p.sex == 'f' and (any(self.P[k].exact() < 16 and self.P[k].here and not self.P[k].died for k in p.kids) or a > 45 and self.T.mate(p) is not None):
            return 'home'
        return 'idle'

    def main_field(self, p):
        """The trade that made him."""
        span = {}
        for j in p.jobs+([p.job+(NOW, '')] if p.job else []):
            f = TITLES[j[1]]['field']
            span[f] = span.get(f, 0)+j[3]-j[2]+1
        return max(sorted(span), key=lambda f: span[f]) if span else ''

    def tag(self, p):
        r = Random(p.n*7919+11)
        P, T = self.P, self.T
        a = p.exact()
        s = {p.sex}
        st = self.status(p)
        s.add({'work': 'worker'}.get(st, st))
        if st == 'school':
            s |= {'student' if a >= 16 else 'pupil', 'primary' if a < 11 else 'secondary'}
        if a < 11 and a >= 5:
            s.add('primary')
        f = self.main_field(p)
        if f:
            s |= {f, 'was:'+f}
        for j in p.jobs:
            if j[3]-j[2] >= 5:
                s.add('was:'+TITLES[j[1]]['field'])
        self.hours = getattr(self, 'hours', {})
        if p.job:
            e, t = T.E[p.job[0]], TITLES[p.job[1]]
            s |= {'emp:'+p.job[0], 'title:'+p.job[1], 'field:'+t['field'], t['field']}
            if e.trade:
                s.add('trade:'+e.trade)
            h = t['hours']
            self.hours[p.n] = h[int(r.random()*len(h))] if p.job[1] not in ('stoker', 'security') else r.choice(h)
            if self.hours[p.n] == 'night':
                s.add('night')
        if p.faith:
            s.add(p.faith)
            if p.faith in ('church', 'chapel', 'catholic', 'pentecostal', 'orthodox') and r.random() < (.25 if a < 60 else .5):
                s.add('churchgoer')
                if p.faith == 'chapel':
                    s.add('chapel_goer')
        else:
            s.add('nofaith')
        s.add(p.org)
        if p.came and p.org not in ('british', 'scottish', 'welsh'):
            s.add('gen1')
            if p.org not in ('jamaican', 'islands', 'irish', 'antipodean'):
                s.add('esl')
            if p.came[0] >= 1985:
                s.add('late')
        elif p.org not in ('british', 'scottish', 'welsh'):
            s.add('gen2')
        if p.came and p.org in ('scottish', 'irish', 'welsh') and a > 20:
            s.add(p.org+'_born')
            s.discard('gen1')
        m = T.mate(p)
        if m is not None and m.here and not m.died:
            s.add('hasmate')
        else:
            s.add('single')
        if p.mates and p.mates[-1][4] == 'd' and m is None:
            s.add('widow')
            if p.mates[-1][2] >= 1995:
                s.add('widow_new')
        home = [P[k] for k in p.kids if P[k].here and not P[k].died and P[k].hh is p.hh]
        out = [P[k] for k in p.kids if not P[k].died and P[k].hh is not p.hh]
        for k in home:
            ka = k.exact()
            if ka < 16:
                s.add('kids')
                if k.sch and not k.sch[-1][2]:
                    s.add('kids:'+k.sch[-1][0])
            if ka < 5:
                s.add('smallkid')
            if ka < 1:
                s.add('baby')
            if 12 < ka < 19:
                s.add('teen')
        if not p.kids or all(P[k].died for k in p.kids):
            s.add('nokids')
        if any(k.exact() >= 18 for k in home+out):
            s.add('grown')
        if any(k.exact() < 16 for k in out):
            s.add('kids_away')
        if any(P[g].exact() >= 0 and not P[g].died for k in p.kids for g in P[k].kids):
            s.add('grand')
        sibs = [q for q in T.siblings(p) if not q.died]
        if sibs:
            s.add('sibs')
        if any(q.out for q in sibs):
            s.add('sib_away')
        if any(q.exact() < 1 and q.hh is p.hh for q in sibs):
            s.add('sibbaby')
        if a < 18 and p.mo >= 0:
            x = T.mate(P[p.mo])
            if x is not None and P[p.mo].hh is p.hh and x.n != p.fa and x.here:
                s.add('stepfam')
        if p.mo < 0 and p.fa < 0 and 28 < a < 56 and p.org == 'british' and rnd('ad', p.n) < .03:
            s.add('adopted')
        u = T.U[p.hh.unit]
        s.add({'semi': 'house', 'loft': 'flat', 'over': 'flat'}.get(u[0], u[0]))
        purse = max(q.status for q in p.hh.who)
        if u[0] in ('house', 'semi', 'village') and purse > 2.5 and a > 21:
            s.add('owner')
        s |= {'poor', 'poorish'} if purse < 1.6 else {'poorish'} if purse < 2.2 else {'rich'} if purse > 4.2 else set()
        if 2.2 <= p.status < 4.2:
            s.add('status3')
        s.add('edu%d' % p.edu)
        if any(e[1] == 'left_school' and e[2].get('age', 16) < 16 for e in p.ev):
            s.add('left15')
        for e in p.ev:
            s.add('ev:'+e[1])
            if e[1] == 'strike' and e[2].get('scab'):
                s.add('ev:strike_scab')
        for h, y in p.health:
            s |= {h, 'health:'+h}
        z = self.at[p.n][3]
        s.add('south' if z < 235 else 'north')
        if p.job and p.job[0] in T.E:
            e = T.E[p.job[0]]
            if math.dist((e.x, e.z), (201, 262)) < 42:
                s.add('near:old')
            if (e.z < 235) != (z < 235):
                s.add('near:south')
        # habits that cost money
        if a >= 18:
            sm = .30 if a < 65 else .18
            if r.random() < sm*(1.35 if 'poorish' in s else .8) and 'stopped_smoking' not in {e[1] for e in p.ev}:
                s.add('smoker')
            if a >= 18 and p.faith not in ('muslim',) and 'stopped_drinking' not in {e[1] for e in p.ev}:
                if r.random() < (.62 if p.sex == 'm' else .38)*(1 if a < 60 else .6):
                    s |= {'pub', 'drinker'}
                elif r.random() < .7:
                    s.add('drinker')
            if r.random() < (.17 if p.sex == 'm' else .05) and p.faith not in ('muslim',):
                s.add('bets')
            if a >= 18 and r.random() < (.12 if purse < 1.6 else .42 if purse < 2.4 else .68)*(1.1 if p.sex == 'm' else .78)*(1 if a < 72 else .4):
                s.add('car')
        if r.random() < (.30 if p.sex == 'm' else .08) and a > 6:
            s.add('rovers')
        if r.random() < .72:
            s.add('tea')
        return s

    def trait_tags(self, p):
        t = self.tr[p.n]
        return {n+('+' if v >= 62 else '-') for n, v in zip(TRAITS, t) if v >= 62 or v <= 38}

    # ------------------------------------------------------------------------------------------------ company
    def clubs(self):
        r = self.r
        self.club = {}
        self.members = {}
        for key, tag, en, ko, day, a, b, at, ages, women, n in CLUBS:
            pool = [p for p in self.L if ages[0] <= p.exact() <= ages[1] and self.T.U[p.hh.unit][0] not in ('care', 'mission')]
            if key == 'toddlers':
                pool = [p for p in pool if 'smallkid' in self.tags[p.n] and 'worker' not in self.tags[p.n]]
            if key == 'day':
                pool = [p for p in pool if 'single' in self.tags[p.n]]
            if key == 'english':
                pool = [p for p in pool if 'gen1' in self.tags[p.n] and 'late' in self.tags[p.n]]
            if key in ('minster_choir', 'ringers'):
                pool = [p for p in pool if p.faith in ('church', '') and 'gen1' not in self.tags[p.n]]
            if key == 'chapel_choir':
                pool = [p for p in pool if p.faith in ('chapel', 'pentecostal', '')]
            if key == 'juniors':
                pool = [p for p in pool if p.sex == 'm' or rnd('jf', p.n) < .1]
            r.shuffle(pool)
            pool.sort(key=lambda p: (len(self.club.get(p.n, ())), 0 if ('ev:band' in self.tags[p.n] and key == 'band' or 'ev:marathon' in self.tags[p.n] and key == 'harriers' or 'ev:allotment' in self.tags[p.n] and key == 'allotments' or
                                                                         'ev:voice' in self.tags[p.n] and tag == 'choir' or 'ev:stage' in self.tags[p.n] and key == 'players') else 1))
            f, m = [p for p in pool if p.sex == 'f'], [p for p in pool if p.sex == 'm']
            got = f[:int(round(n*women))]+m[:n-int(round(n*women))]
            self.members[key] = [p.n for p in got]
            for p in got:
                self.club.setdefault(p.n, []).append(key)
                self.tags[p.n] |= {tag, 'club:'+tag, 'club:'+key}
        for p in self.L:
            a = p.exact()
            rows = [h for h in HOBBIES if h[2] <= a <= h[3]]
            k = 1 if a < 5 else 2 if rnd('hb', p.n) < .7 else 1
            got = set()
            for _ in range(k if rows else 0):
                got.add(r.choices(rows, [h[1] for h in rows])[0][0])
            self.tags[p.n] |= got
            if a > 15 and rnd('dog', p.n) < .16 and p is self.T.head(p.hh) and self.T.U[p.hh.unit][0] not in ('care', 'mission', 'loft'):
                for q in p.hh.who:
                    self.tags[q.n].add('dog')

    @staticmethod
    def here_since(p):
        return max(p.hh.since, p.homes[-1][1] if p.homes else 0, p.born)

    def friends(self):
        """Ties: {n: {other: [kind, since, warmth]}} both ways."""
        r, T = self.r, self.T
        self.tie = {p.n: {} for p in self.L}
        cls, desk = {}, {}
        for p in self.L:
            if p.sch:
                cls.setdefault((p.sch[-1][0], p.born), []).append(p)
            for j in p.jobs+([p.job+(NOW, '')] if p.job else []):
                if T.E[j[0]].kind != 'none':
                    desk.setdefault(j[0], []).append((p, j[2], j[3]))
        by_org = {}
        for p in self.L:
            if p.org not in ('british', 'scottish', 'welsh'):
                by_org.setdefault(p.org, []).append(p)
        order = list(self.L)
        r.shuffle(order)
        kin = {p.n: {q.n for q in T.siblings(p)} | set(p.kids) | {p.mo, p.fa} | {m[0] for m in p.mates} for p in self.L}

        def tie(a, b, kind, since, warm):
            if a.n == b.n or b.n in self.tie[a.n] or b.n in kin[a.n] or a.n in kin[b.n]:
                return False
            self.tie[a.n][b.n] = [kind, since, warm]
            self.tie[b.n][a.n] = [kind, since, warm]
            return True
        for p in order:
            a = p.exact()
            if a < 3:
                continue
            want = (1 if a < 5 else 3 if a < 18 else 2+(rnd('fr', p.n) < .5)+('tal+' in self.tags[p.n]))-sum(1 for t in self.tie[p.n].values() if t[0] in ('school', 'work', 'friend', 'club', 'home'))
            pool = []
            if p.sch:
                for d in ((0,) if a < 18 else (0, 0, 1, -1)):
                    pool += [(q, 'school', max(p.sch[-1][1], q.sch[-1][1] if q.sch else 0)) for q in cls.get((p.sch[-1][0], p.born+d), ())]
            for j in p.jobs[-3:]+([p.job+(NOW, '')] if p.job else []):
                mates = desk.get(j[0], ())
                pool += [(q, 'work', max(j[2], y0)) for q, y0, y1 in (r.sample(mates, min(10, len(mates))) if mates else ()) if min(j[3], y1)-max(j[2], y0) >= 2 or p.job and j[0] == p.job[0]]
            for k in self.club.get(p.n, ()):
                pool += [(self.P[n], 'club', max(NOW-9, p.born+8)) for n in r.sample(self.members[k], min(6, len(self.members[k])))]
            if p.org in by_org:
                pool += [(q, 'home', max(p.came[0] if p.came else p.born+6, q.came[0] if q.came else q.born+6)) for q in r.sample(by_org[p.org], min(8, len(by_org[p.org])))]
            pool += [(self.P[n], 'next', max(self.here_since(p), self.here_since(self.P[n]))) for n in self.near[p.n] if rnd('nx', p.n, n) < .5]
            pool = [q for q in pool if q[0].n != p.n and abs(q[0].exact()-a) < (3 if a < 18 else 16) and q[0].exact() > 2 and (a >= 18) == (q[0].exact() >= 18)]
            r.shuffle(pool)
            pool.sort(key=lambda q: abs(q[0].exact()-a)*.12+(0 if q[0].sex == p.sex else .9)+r.random()*2)
            for q, kind, since in pool:
                if want <= 0:
                    break
                if sum(1 for t in self.tie[q.n].values() if t[2] > 40) > 5:
                    continue
                if tie(p, q, kind, since, 50+r.randrange(45)):
                    want -= 1
        for p in order:                                     # and faces one nods to
            a = p.exact()
            if a < 6:
                continue
            for n in self.near[p.n][:3]:
                q = self.P[n]
                if q.exact() > 15 and a > 15 and rnd('nd', min(p.n, n), max(p.n, n)) < .55:
                    tie(p, q, 'next', max(self.here_since(p), self.here_since(q)), 15+r.randrange(40))
            if p.job and T.E[p.job[0]].kind != 'none':
                mates = [self.P[n] for n in T.E[p.job[0]].staff if n != p.n and self.P[n].here and not self.P[n].died]
                for q in r.sample(mates, min(2, len(mates))):
                    if len(self.tie[q.n]) < 9:
                        tie(p, q, 'work', max(p.job[2], q.job[2]), 15+r.randrange(45))

    # ------------------------------------------------------------------------------------------------ character
    EFFECT = {'evac': {'tru': -5, 'cou': 4}, 'bombed': {'cou': 6, 'wor': 5}, 'war2': {'cou': 9, 'neat': 7, 'tal': -4}, 'ns': {'neat': 6}, 'father': {}, 'raised_by': {'tru': -7, 'pri': 5}, 'eleven': {}, 'laid_off': {'tru': -6, 'wor': 6}, 'shut': {'wor': 4, 'pri': 3},
              'long_idle': {'wor': 7, 'pri': -5}, 'strike': {'agg': 3, 'cou': 3}, 'widowed': {'wor': 3, 'war': 2}, 'parted': {'tru': -7, 'hum': 3}, 'lost_child': {'wor': 8, 'war': 4, 'tal': -4}, 'burgled': {'tru': -8, 'wor': 5}, 'rescue': {'cou': 10}, 'band': {'war': 3},
              'court': {'agg': 5, 'tru': -3}, 'nerves': {'wor': 14, 'cou': -6}, 'pools': {'tru': -6}, 'found_faith': {'war': 6, 'pat': 6}, 'open_uni': {'pri': 6}, 'university': {'pri': 5}, 'share': {'tru': 2}, 'came': {'cou': 5}, 'took_in': {'war': 6, 'pat': 4},
              'stage': {'tal': 8}, 'stopped_drinking': {'pat': 5, 'hum': 3}, 'flood': {'neat': -2}, 'deaf': {'tal': 5, 'pat': -4}, 'repossessed': {'wor': 8, 'pri': -6}, 'cleared': {'tru': -3}}
    WORK = {'nursing': {'war': 9, 'pat': 7}, 'care': {'war': 9, 'pat': 9}, 'teaching': {'pat': 8, 'tal': 5}, 'policing': {'cou': 9, 'tru': -9}, 'security': {'tru': -8}, 'pubs': {'tal': 10, 'hum': 6}, 'market': {'tal': 11, 'agg': 3}, 'shop': {'war': 3, 'neat': 3}, 'hair': {'tal': 9, 'war': 3},
            'docks': {'agg': 5, 'cou': 5}, 'shipbuilding': {'agg': 3, 'cou': 4}, 'fishing': {'cou': 10, 'tal': -6}, 'the_sea': {'cou': 8, 'neat': 6}, 'buses': {'pat': -3, 'tal': 3}, 'taxis': {'tal': 8, 'tru': -4}, 'law': {'pri': 6, 'neat': 6, 'tru': -4}, 'banking': {'neat': 7}, 'council': {'pat': 5, 'neat': 5},
            'telephone_sales': {'tal': 6, 'tru': -3}, 'computers': {'tal': -7, 'neat': 4}, 'gardening': {'pat': 9, 'tal': -4}, 'firefighting': {'cou': 13}, 'medicine': {'pri': 6, 'cou': 4}, 'church': {'war': 7, 'pat': 7}, 'refuse': {'hum': 5}, 'haulage': {'tal': -3}, 'social_work': {'pat': 6, 'war': 6}}

    def traits(self, p, _busy=None):
        """Ten numbers: a third from the parents, the rest what happened, and a remainder nobody can explain."""
        self.tr = getattr(self, 'tr', {})
        if p.n in self.tr:
            return self.tr[p.n]
        busy = _busy or set()
        busy.add(p.n)
        base = [50.]*10
        up = [self.traits(self.P[k], busy) for k in (p.mo, p.fa) if k >= 0 and k not in busy and self.P[k].exact() < 200]
        for i in range(10):
            g = 50+(Random(p.n*31+i).gauss(0, 17))
            base[i] = g if not up else .67*g+.33*sum(u[i] for u in up)/len(up)+(0 if g > 50 else 0)
        a = p.exact() if not p.died else p.died-p.born
        add = dict.fromkeys(TRAITS, 0.)
        for e in p.ev:
            for k, v in self.EFFECT.get(e[1], {}).items():
                add[k] += v
        f = self.main_field(p)
        for k, v in self.WORK.get(f, {}).items():
            add[k] += v
        n = len(self.T.siblings(p))
        if n and all(q.born > p.born for q in self.T.siblings(p)):
            add['neat'] += 5; add['wor'] += 3; add['pat'] += 2
        elif n > 3:
            add['tal'] += 4; add['hum'] += 3
        elif not n:
            add['tal'] -= 3; add['pri'] += 3
        if a < 13:
            add['tru'] += 13; add['agg'] -= 5; add['pat'] -= 10; add['tal'] += 4
        elif a < 20:
            add['pat'] -= 9; add['pri'] += 7; add['wor'] += 4; add['neat'] -= 6
        elif a > 68:
            add['cou'] += 3; add['tal'] += 5; add['pat'] += 4; add['tru'] -= 2
        if p.status < 1.6:
            add['wor'] += 6
        out = [int(max(4, min(96, base[i]+add[k]))) for i, k in enumerate(TRAITS)]
        self.tr[p.n] = out
        return out

    # ------------------------------------------------------------------------------------------------ lines
    SHARE = {'want': .62, 'fear': .55, 'regret': .5, 'proud': .6, 'taste': .8, 'pocket': .8, 'belief': .66, 'temper': .55}

    def pick(self, sec, p, n=1, table=None, extra=''):
        """Lines that fit, the least used first; those that ask for something particular before those that ask for nothing."""
        rows = table or W.SELVES[sec]
        if table is None and rnd('has', sec, p.n) > self.SHARE.get(sec, 1):
            return []
        tags, num = self.tags[p.n], {'a': p.exact()}
        some = []
        young = num['a'] < 13 and table is None              # a child has lines of its own, not a grown-up's with a small voice
        for i, q in enumerate(rows):
            if W.holds(q[0], tags, num) and (not young or any(c.startswith('a<') for c in q[0])):
                use = self.used.get((sec, i), 0)
                if table is None and use >= 80:              # rather nothing than what everybody has
                    continue
                special = sum(1 for c in q[0] if not c.startswith('a'))
                some.append((use*(.35 if special else 1.)+30*rnd(sec, p.n, i)-9*special, i))
        some.sort()
        got = [i for _, i in some[:n]]
        for i in got:
            self.used[sec, i] = self.used.get((sec, i), 0)+1
        return got

    # ------------------------------------------------------------------------------------------------ years that count
    WEIGHT = {'father': 5, 'mother': 5, 'lost_child': 9, 'lost_sib': 6, 'raised_by': 9, 'took_in': 5, 'widowed': 9, 'wed': 7, 'together': 5, 'parted': 7, 'evac': 8, 'bombed': 9, 'war1': 9, 'war2': 9, 'war_f': 8, 'ns': 6, 'freeze': 3, 'flood': 4, 'storm': 2.5, 'cleared': 6, 'last_tram': 3, 'coronation': 3,
              'jubilee': 3, 'strike': 5, 'spoke_for': 4, 'laid_off': 8, 'shut': 8, 'trade_gone': 6, 'worn_out': 7, 'long_idle': 6, 'retired': 5, 'own_shop': 8, 'took_over': 8, 'came': 9, 'university': 6, 'open_uni': 6, 'night_school': 4, 'eleven': 5, 'scholarship': 6, 'left_school': 2.4, 'parents_parted': 7,
              'sib_away': 5, 'moved_in_with': 6, 'care': 7, 'bought': 3.5, 'repossessed': 8, 'sent_for': 7, 'share': 1.5, 'pools': 6, 'rescue': 6, 'band': 4, 'nerves': 5, 'heart': 6, 'stopped_drinking': 6, 'court': 4, 'trial': 5, 'burgled': 3, 'lottery': 4, 'found_faith': 4, 'lost_faith': 3.5, 'marathon': 4,
              'stage': 3.5, 'voice': 4, 'garden_cup': 3, 'allotment': 3, 'boat_own': 4, 'pigeons': 4, 'fell_in': 3, 'swimming_cup': 4, 'school_play': 3.5, 'deaf': 4, 'back': 3, 'chest': 4, 'ulcer': 2.5, 'broken_leg': 2, 'dog': 2, 'tattoo': 2.5, 'driving': 2, 'first_flight': 2, 'picture_paper': 2.5, 'bonds': 3, 'stopped_smoking': 2}

    def years(self, p, before=0):
        """Four to eight events, in order, with everything needed to tell them. before: how many are told of an earlier place."""
        a = p.exact()
        most = 1 if a < 5 else 3 if a < 11 else 4 if a < 18 else 5 if a < 30 else 7 if a < 60 else 8
        most = max(3, most-before//2) if before else most
        rows = []
        seen = {}
        for i, (y, kind, k) in enumerate(p.ev):
            w = self.WEIGHT.get(kind, 2)*(1+.5*rnd('ev', p.n, i))
            if kind in seen and kind not in ('lost_sib', 'lost_child', 'laid_off', 'strike'):
                w *= .35
            if kind in ('storm', 'freeze', 'flood', 'jubilee', 'coronation') and rnd('evs', p.n) < .3:
                w *= .5
            seen[kind] = 1
            rows.append((w, y, i, kind, k))
        rows.sort(key=lambda q: -q[0])
        if not rows and p.homes and p.homes[0][2] == 'born' and p.homes[0][0] is not None and p.homes[0][0] >= 0:
            rows = [(1, p.born, 0, 'born', {'st': re.sub(r'^Flat \d+, |^over [^,]+, ', '', self.address(p.homes[0][0], 'en'))})]
        got = sorted(rows[:most], key=lambda q: (q[1], q[2]))
        out = []
        for w, y, i, kind, k in got:
            q = {}
            for name in ('at', 'age', 'e', 't', 'n', 'how', 'why', 'st', 'frm', 'pow', 'scab', 'ok', 'y1'):
                if name in k and k[name] is not None:
                    q[name] = k[name]
            if 'st' in q and isinstance(q['st'], int):
                q['st'] = self.streets[q['st']]
            if 'o' in k:
                q['o'] = k['o']
            if 'a' in k:
                q['crowd'] = len(self.T.affairs[k['a']]['who'])-1
            out.append([y, kind, q])
        return out
