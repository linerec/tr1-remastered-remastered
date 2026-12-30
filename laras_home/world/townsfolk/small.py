"""Small talk without a model: small.txt, small_town.txt and small_news.txt say what is asked and what is said to it, small_jobs.txt
what a trade is and how it goes, small_back.txt what somebody asks her in return. The C++ side has the same tables and the same
rules (world/small_words.py, src/city_small.cpp): what is changed in matched(), holds or the choice of a line here is changed there.
"""
import datetime as dt
import math
import re
from collections import deque
from typing import NamedTuple

from . import sheets, words as W
from .city import BACK, HOME, LUNCH, MARKET, NUM, PUB, REST, SCHOOL, SEE, SHOP, SMALL, STATION, WORK
from .ko import of_you, particles

DAY = 1440
WARM = ('0000110001333312332222233332212233333333444223343444444433444334444445544'
        '5444444444455444555444555665555454433445534655678764333455556668766445567'
        '6577767778777777665556655566554555555557788877777776788888777778767767789'
        '9998988898898787777776777767666777665566685666666666767656665665444445577'
        '4444444433344444544434444455554433333334432112334445433321333333455323343')      # src/year_air.h, how warm each day gets
KEEP = 90                                                   # so many of the last answers in the street are not said again if there is another
OFTEN = 26                                                  # of a hundred answers that could lead up to a question back, how many do


class Topic(NamedTuple):
    key: str
    tone: str
    act: str
    to: str                                                 # another answer that exists: a card of prepared.py
    en: list                                                # [(terms that must all be there, those that must not, whole)]
    ko: list
    rows: list                                              # [(conditions, English, Korean, slots of the English, of the Korean)]


def _terms(text, ko):
    """'a, b+c, =whole, !not, d!e' -> ([(terms, nots, whole)], [never])"""
    out, never = [], []
    for alt in text.split(','):
        alt = alt.strip()
        if not alt:
            continue
        if alt[0] == '!':
            never.append(alt[1:])
            continue
        whole = alt[0] == '='
        head, *nots = alt.lstrip('=').split('!')
        out.append((tuple(t.strip() for t in head.split('+')), tuple(nots), whole))
    return [(a, b+tuple(never), c) for a, b, c in out]


def _row(text, where, key):
    cond, _, both = text.partition('|')
    en, ko = W._two(both, f'{where} {key}')
    rest = [c for c in cond.split() if c[-1] != '}']
    need = tuple(c.strip('{}') for c in cond.split() if c[0] == '{')
    without = tuple(c.strip('!{}') for c in cond.split() if c[:2] == '!{')
    return tuple(rest), en, ko, tuple(dict.fromkeys(need+tuple(W.names(en)))), tuple(dict.fromkeys(need+tuple(W.names(ko)))), without


def _read():
    out = {}
    for name in ('small.txt', 'small_town.txt', 'small_news.txt', 'small_greet.txt', 'small_hints.txt', 'small_touch.txt', 'small_car.txt'):
        cur = None
        for no, row in W._rows(name):
            if row.startswith('=='):
                head, _, tail = row[2:].partition('|')
                key, _, to = (z.strip() for z in head.partition('->'))
                tone, act = (tail.split()+['', ''])[:2]
                if key in out:
                    raise ValueError(f'{name} {no}: {key} twice')
                cur = out[key] = Topic(key, tone, act, to, [], [], [])
            elif re.match(r'(en|ko) ', row):
                getattr(cur, row[:2]).extend(_terms(row[3:], row[:2] == 'ko'))
            else:
                cur.rows.append(_row(row, f'{name} {no}', cur.key))
    return out


def _read_jobs():
    say, rows = {}, {}
    cur = ()
    for no, row in W._rows('small_jobs.txt'):
        if row.startswith('=='):
            cur = row[2:].split()
        elif row.startswith('say '):
            for t in cur:
                say[t] = _row(row[3:], f'small_jobs {no}', t)
        else:
            for t in cur:
                rows.setdefault(t, []).append(_row(row, f'small_jobs {no}', t))
    return say, rows


class Back(NamedTuple):
    key: str
    after: tuple
    cond: tuple
    ask: list
    says: dict                                              # mark: (English, Korean)
    then: dict                                              # mark: rows
    later: dict                                             # mark: rows


def _read_back():
    out, cur, into = {}, None, None
    for no, row in W._rows('small_back.txt'):
        if row.startswith('=='):
            key, after, cond = (z.strip() for z in row[2:].split('|'))
            cur = out[key] = Back(key, tuple(after.split()), tuple(cond.split()), [], {}, {}, {})
            into = cur.ask
        elif row[0] in '><':
            mark, _, text = row[1:].partition('|')
            mark = mark.strip()
            if row[0] == '>':
                cur.says[mark] = W._two(text, f'small_back {no}')
                into = cur.then.setdefault(mark, [])
            else:
                into = cur.later.setdefault(mark, [])
                into.append(((),)+W._two(text, f'small_back {no}')+((), (), ()))
        else:
            into.append(_row(row, f'small_back {no}', cur.key))
    return out


class Exchange(NamedTuple):
    key: str
    cond: tuple
    need: tuple                                             # slots without which it is not said
    lines: list                                             # [(who: 0 A, 1 B; English, Korean)]


def _read_pairs():
    out, seen = [], set()
    for no, row in W._rows('small_pairs.txt'):
        if row.startswith('=='):
            key, _, cond = row[2:].partition('|')
            key, cond = key.strip(), cond.split()
            if key in seen:
                raise ValueError(f'small_pairs {no}: {key} twice')
            seen.add(key)
            out.append(Exchange(key, tuple(c for c in cond if c[-1] != '}'), tuple(c.strip('{}') for c in cond if c[-1] == '}'), []))
        else:
            who, _, both = row.partition('|')
            out[-1].lines.append(('AB'.index(who.strip()),)+W._two(both, f'small_pairs {no}'))
    for q in out:
        used = {n for _, en, ko in q.lines for n in W.names(en)+W.names(ko)}-{'did'}
        assert 2 <= len(q.lines) <= 5 and used <= set(q.need) and set(q.need)-{'did'} <= used, q.key
    return out


# What two are to each other, for small_pairs.txt: the first of these that one of the facts between them says. parent: A is B's.
TWO = {'spouse': 'married_to partner_of', 'cool': 'fell_out_with cannot_stand is_disliked_by at_odds_with blames is_blamed_by awkward_with', 'parent': 'parent_of step_parent_of', 'child': 'child_of step_child_of', 'sibling': 'sibling_of half_sibling_of',
       'kin': 'grandparent_of grandchild_of uncle_of nephew_of cousin_of parent_in_law_of child_in_law_of sibling_in_law_of', 'sweet': 'engaged_to courting', 'friend': 'best_friend_of has_for_best_friend friend_of school_with shared_rooms_with served_with clubmate_of',
       'work': 'boss_of works_under master_of apprentice_of colleague_of knows_through_work must_work_beside', 'next': 'next_door_to lives_with'}
TWO = {k: tuple(v.split()) for k, v in TWO.items()}
OLD = TWO['parent']+TWO['child']+TWO['sibling']+TWO['kin']+('best_friend_of', 'has_for_best_friend', 'school_with')     # who stay as they were, also when they have fallen out


def plainly(two, a, b, old):
    """Which of two people of ages a and b leaves out the -yo when they speak Korean to each other: (A, B). As src/city_small.cpp has it."""
    d = a-b
    if two in ('spouse', 'sibling', 'sweet') or two == 'cool' and old:
        return True, True
    if two == 'parent':
        return True, False
    if two == 'kin':
        return d >= -8, d <= 8
    if two == 'friend' and abs(d) < 5:
        return True, True
    if two in ('friend', 'work') and old or two == 'work':
        return d >= (5 if old else 20), -d >= (5 if old else 20)
    return a > 64 and b < 35, b > 64 and a < 35

TOPICS, (JOB, JOBS), BACKS, PAIRS = _read(), _read_jobs(), _read_back(), _read_pairs()
LEAD = {row.partition('|')[0].strip(): W._two(row.partition('|')[2], f'small_lead {no}') for no, row in W._rows('small_lead.txt')}
# Topics that somebody in town on an occasion is an answer to, and in how many cases of a hundred he is told of.
# What he is, whatever the hour.
STANDS = {'married', 'haskids', 'worker', 'retired', 'school', 'home', 'idle', 'tot', 'sick', 'hasmate', 'single', 'widow', 'kidsn', 'child', 'grown', 'visitor', 'local', 'student', 'trip', 'commuter', 'rep', 'ferry', 'coach', 'firsttalk', 'never', 'unheard', 'blunt', 'minor', 'adult', 'm', 'f'}
# Her open car (small_car.txt), as the game says it: bits of thoughtwire's word on a citizen, and of the flags.
CAR = (1, 'car_saw'), (2, 'car_said'), (4, 'car_told'), (8, 'car_here')
HEARD = (1, 'heard_ear'), (2, 'heard_law'), (4, 'heard_rival')
HINTS = {'news': 45, 'famous_for': 60, 'where_go': 60, 'she_bored': 60, 'offer_help': 100}
# What they had talked about, said on another day; what is not in here was not worth it.
ABOUT = {'today_did': ('the day', '하루 지낸'), 'yesterday': ('the day before', '전날'), 'tomorrow': ('the next day', '다음 날'), 'weekend': ('weekends', '주말'), 'wakes': ('getting up', '잠'), 'eaten': ('dinner', '밥'), 'tonight': ('the evening', '저녁'),
         'music': ('music', '음악'), 'dance': ('dancing', '춤'), 'telly': ('the television', '텔레비전'), 'film': ('the pictures', '영화'), 'book': ('books', '책'), 'paper': ('the paper', '신문'), 'computer': ('computers', '컴퓨터'), 'sport': ('exercise', '운동'),
         'rovers': ('the football', '축구'), 'food': ('food', '음식'), 'tea': ('tea', '차 마시는'), 'drink': ('the pub', '술'), 'smoke': ('smoking', '담배'), 'sweets': ('sweets', '과자'), 'pets': ('animals', '동물'), 'garden': ('the garden', '정원'), 'car': ('cars', '차'),
         'bus': ('the buses', '버스'), 'train': ('the trains', '기차'), 'sea': ('the sea', '바다'), 'travel': ('holidays', '여행'), 'shopping': ('prices', '물가'), 'bets': ('the lottery', '복권'), 'clothes': ('clothes', '옷'), 'fine_day': ('the weather', '날씨'),
         'rainy': ('the rain', '비'), 'sky_why': ('the weather', '날씨'), 'hot': ('the heat', '더위'), 'seasons': ('the seasons', '계절'), 'work_how': ('work', '일'), 'pay': ('money', '월급'), 'boss': ('the people at work', '직장'), 'other_job': ('other jobs', '다른 일'),
         'town_like': ('the town', '동네'), 'famous_for': ('the sights', '구경거리'), 'where_go': ('where to go', '갈 만한 데'), 'where_eat': ('where to eat', '맛집'), 'council': ('the council', '시청'), 'election': ('the election', '선거'), 'yard_shut': ('the yard', '조선소'),
         'neighbours': ('the neighbours', '이웃'), 'superstore': ('the superstore', '대형 마트'), 'old_town': ('the old days', '옛날'), 'war': ('the war', '전쟁'), 'how_met': ('how they met', '만난'), 'friends_have': ('friends', '친구'), 'birthday': ('birthdays', '생일'),
         'children_like': ('children', '애들'), 'happy': ('being happy', '행복'), 'believe': ('church', '교회'), 'ghost': ('ghosts', '유령'), 'treasure': ('treasure', '보물'), 'museum': ('the museum', '박물관'), 'comet': ('the sky', '하늘'), 'princess': ('the Princess', '왕세자빈'),
         'school': ('school', '학교'), 'grow_up': ('what one wants to be', '장래'), 'play': ('playing', '노는'), 'seen_you': ('the television', '텔레비전'), 'my_book': ('your book', '쓰신 책'), 'guns': ('guns', '총'), 'i_travel': ('your travels', '여행'), 'my_house': ('your house', '저택'),
         'news': ('the news', '동네 소식')}
# A pastime as one says it, not as it stands in a list.
DO = {'crossword': ('I do crosswords.', '십자말풀이 해요.'), 'cinema_goer': ('I go to the pictures.', '영화 보러 가요.'), 'walker': ('I go for long walks.', '오래 걸어요.'), 'books': ('I read.', '책 읽어요.'), 'records': ('I play records.', '음반 들어요.'), 'gardening': ('I garden.', '정원 가꿔요.'), 'baking': ('I bake.', '빵 구워요.'),
      'computers_h': ('I tinker with computers.', '컴퓨터 만져요.'), 'photography_h': ('I take photographs.', '사진 찍으러 다녀요.'), 'birds': ('I watch birds.', '새 보러 다녀요.'), 'models': ('I make models.', '모형 만들어요.'), 'cycling': ('I go out on the bike.', '자전거 타요.'), 'sewing': ('I sew.', '바느질해요.'), 'guitar': ('I play the guitar.', '기타 쳐요.'),
      'television': ('I watch television.', '텔레비전 봐요.'), 'skateboard': ('I go skateboarding.', '스케이트보드 타요.'), 'games': ('I play computer games.', '컴퓨터 게임 해요.'), 'football': ('I play football.', '축구 해요.'), 'swimming_h': ('I swim.', '수영해요.'), 'drawing': ('I draw.', '그림 그려요.'), 'snooker': ('I play snooker.', '당구 쳐요.'),
      'cards': ('I play cards.', '카드 쳐요.'), 'rovers': ('I follow Rovers.', '로버스 응원하러 다녀요.'), 'dog': ('I walk the dog.', '개 산책시켜요.'), 'bets': ('I have a flutter on the horses.', '경마 좀 해요.')}
_RANGE = re.compile(r'(\d\d)-(\d\d)(?:\.\.(\d\d)-(\d\d))?')


# words that ask about a thing without asking anything more of it
USUAL = tuple('좋아 좋네 즐겨 보세 봐요 봤어 보셨 읽어 읽으 키우 마시 마셔 드시 드세 피우 피워 자주 많이 요즘 어때 어땠 어떤 어떠 언제 와요 오네 오나 가요 가세 있어 있으 있나 하세 해요 했어 하셨 됐어 받아 들었 들으 났어 지냈 이래 재밌 재미 있을 어디 혹시 여기 여긴 제일 보통 '
              'like follow enjoy watch have got any much many often ever go come been what about think good nice look play'.split())


def holds(cond, tags, num):
    """words.holds, and MM-DD..MM-DD of the year."""
    rest = []
    for c in cond:
        m = _RANGE.fullmatch(c)
        if m:
            a = int(m[1])*100+int(m[2])
            b = int(m[3])*100+int(m[4]) if m[3] else a
            if not a <= num['md'] <= b:
                return False
        else:
            rest.append(c)
    return W.holds(rest, tags, num)


def bare(question, ko):
    """The question as the tables see it: Korean without spaces, English in words with a space at either end."""
    q = question.casefold()
    if ko:
        return re.sub(r'[^0-9a-z가-힣ㄱ-ㅎㅏ-ㅣ?]', '', q)
    return ' '+' '.join(re.sub(r"[^0-9a-z' ]", ' ', q.replace('’', "'").replace('-', ' ')).split())+' '


def _in(term, q, ko):
    if ko:
        return term in q
    return ' '+term[:-1] in q if term.endswith('*') else f' {term} ' in q


def matched(question, lang):
    """(Topic, how much of the question it explains, is it short enough to be nothing else) or (None, 0, False)."""
    ko = lang == 'ko'
    q = bare(question, ko)
    plain = q.rstrip('?') if ko else q.strip()
    best, top = 0, None
    for t in TOPICS.values():
        for terms, nots, whole in (t.ko if ko else t.en):
            if whole:
                n = 99 if plain == terms[0] else 0
            else:
                n = sum(len(z)*(2 if ko else 1) for z in terms) if all(_in(z, q, ko) for z in terms) else 0
            if t.to:
                n /= 2                                      # 'tell me about the war' is about the war
            if n > best and not any(_in(z, q, ko) for z in nots):
                best, top = n, t
    if top is None:
        return None, 0, False
    size = len(plain)*2 if ko else len(plain)
    return top, best, best == 99 or (size <= 34 if ko else plain.count(' ') < 8) or best*2.8 >= size


# ---- the Rovers: src/city_mind.cpp kTown and saturday(), src/year_show.cpp kMatch
BIG = {105: 1, 122: 1, 130: 1, 136: 1, 260: 1, 286: -1, 359: 1}
KICK = {105: 19.75, 136: 15., 260: 19.75}


def _mix(v):
    v ^= v >> 16
    v = v*0x7feb352d & 0xffffffff
    v ^= v >> 15
    v = v*0x846ca68b & 0xffffffff
    return v ^ v >> 16


def saturday(doy):
    """1 won, -1 lost, 0 drawn or not playing."""
    if (W.NEW_YEAR+dt.timedelta(doy)).weekday() != 5 or 130 < doy < 220 or doy in (122, 136, 248):
        return 0
    r = float(_mix((doy*0x9e3779b1 & 0xffffffff) ^ (0x20*0x85ebca6b & 0xffffffff) ^ 0x3c6ef372) >> 8)/16777216
    return 1 if r < (.2 if 220 < doy < 320 else .36) else -1 if r < .72 else 0


def match(doy):
    """None if there is none that day, else how it ends (0 drawn)."""
    if doy in BIG:
        return BIG[doy]
    if (W.NEW_YEAR+dt.timedelta(doy)).weekday() == 5 and not 130 < doy < 220 and doy != 248:
        return saturday(doy)
    return None


class Tags(set):
    """The conditions that hold, and what he would say of his own worry if that is what one sees in him."""
    own = None


def _read_ask():
    out = []
    for no, row in W._rows('small_ask.txt'):
        head, _, text = row.partition('|')
        key, *cond = head.split()
        out.append((key, tuple(cond))+W._two(text, f'small_ask {no}'))
    return out


ASKS = _read_ask()


class Small:
    def __init__(self, prepared):
        self.p = prepared
        self.city, self.folk, self.minds, self.store = prepared.city, prepared.folk, prepared.minds, prepared.store
        self.lately = deque(maxlen=KEEP)
        self.timeless = False                               # for citizens.dat, whose lines stand there all year: nothing that is so only at one hour
        self.on, self.hinted, self.there = [], {}, -1       # who is in town on an occasion: [(id, place)]; when she was told of him; the one spoken of
        self.paired = deque(maxlen=24)                      # exchanges overheard
        self.shown = deque(maxlen=24)                       # what she has lately been offered to ask, whomever
        self.near = {}
        self.meets = {}                                     # {citizen: (day, how often she has greeted him on it)}
        self.car, self.car_talk = {}, 0                     # her open car: the game's word on who has seen it (CAR), and what of it has gone round (HEARD)

    # ------------------------------------------------------------------------------------------------ what holds just now
    def day(self, p, minute):
        """Tags of his timetable: did_, now_, to_, tom_, yes_."""
        F, t = self.folk, set()
        d, h, _ = self.city.when(minute)
        now, before, after, there = self.city.position(p, minute)
        word = {WORK: 'work', SCHOOL: 'school', SHOP: 'shop', LUNCH: 'shop', PUB: 'pub', SEE: 'see', MARKET: 'market', REST: 'rest', STATION: 'station'}
        kind = F.places[now[1]][0]
        if now[2] in word:
            t.add(('now_' if there else 'to_')+word[now[2]])
        if there and kind in ('stop', 'station'):
            t.add('at_'+kind)
        rows = p['wk'][F.plan(d)]
        done = [q for i, q in enumerate(rows) if q[2] in word and i+1 < len(rows) and rows[i+1][0]/60 <= h]
        for q in done:
            t.add('did_'+word[q[2]])
        if 'now_work' in t:
            t.discard('did_work')
        if not done and not t & {'now_work', 'now_school', 'now_shop', 'now_see', 'now_market'}:
            t.add('did_none')
        for tag, dd in (('yes', d-1), ('tom', d+1)):
            why = {q[2] for q in p['wk'][F.plan(dd)]}
            t.add(tag+('_work' if WORK in why else '_school' if SCHOOL in why else '_free'))
        return t

    def tags(self, p, minute, lang, weather, tags=None):
        F, k = self.folk, p['k']
        t = set(tags if tags is not None else self.p.tags(p, minute, weather)) | self.day(p, minute)
        q = self.store.get(k, minute)
        t -= {'today', 'days', 'faded', 'firsttalk'}       # when they spoke before this talk
        if q is None or q['gone'] < 20 and not q.get('prev'):
            t.add('firsttalk')
        else:
            gone = minute-(q['last'] if q['gone'] >= 20 else q['prev'])
            t.add('today' if gone < 1200 else 'days' if gone < 7*DAY else 'faded')
        a, (d, h, _) = F.age(p), self.city.when(minute)
        doy, hour = d % 365, int(minute) % DAY/60
        t |= {'h_'+z for z in p['hob']} | {'ill_'+z for z in p['ill'] if z != 'smoker'}
        if set(p['ill'])-{'smoker', 'ulcer', 'deaf'}:
            t.add('ill')
        t |= {'child' if a < 18 else 'grown', 'visitor' if p.get('vis') else 'local', f'lv{p["vo"][0]}'} | ({p['vis']} if p.get('vis') else set())
        g = self.p.going(k, minute)
        if any(i != 'c:hello' for i in g['ids']):
            t.add('talking')
        for w in ('rain', 'fog', 'snow'):
            if w in weather:
                t.add(w)
        if not t & {'rain', 'snow', 'fog'}:
            t.add('dry')
        if WARM[doy] >= '8' and not t & {'rain', 'fog', 'snow'}:
            t.add('hot')
        t.add('morning' if 4 <= hour < 11.5 else 'later')
        if hour >= 21 or hour < 5.5:
            t.add('night')
        ate = max([m for m in self.minds.rhythm(p, d)[1] if m <= h], default=-9)
        if h-ate < 4.5:
            t.add('ate')
        date = sheets.date_of(doy)
        if date.weekday() == 4 and (date+dt.timedelta(7)).month != date.month:
            t.add('payday')
        if date.weekday() > 4:
            t.add('weekend')
        if F.plan(doy) == 7:
            t.add('holiday')
        if date.weekday() in (2, 4, 5):
            t.add('marketday')
        # the match: how the last one of these three days ended; today's before it is over, tomorrow's
        over = KICK.get(doy, 15.)+1.8
        for back in range(3):
            r = match((doy-back) % 365)
            if r is not None and (back or hour >= over):
                t.add('won' if r > 0 else 'lost' if r < 0 else 'drew')
                break
        if match(doy) is not None and hour < over:
            t.add('matchday')
        if match((doy+1) % 365) is not None:
            t.add('tom_match')
        if match((doy-1) % 365) is not None:
            t.add('yes_match')
        if 136 < doy < 220:
            t.add('offseason')
        n = self.p.knows_her(p)
        t.add(('', 'unheard', 'hername', 'knowsher')[n])
        kin = {r for r, _ in p['kin']}
        if kin & {'wife', 'husband'}:
            t.add('married')
        if 'kidsn' in t:                                    # city.tags(): of any age
            t.add('haskids')
        if self.kidsmall(p):
            t.add('kidsn')
        else:
            t.discard('kidsn')
        z = self.deed(p, minute)
        if z:
            t.add('saw_good' if z[3] else 'saw_bad')
        elif self.told_of(p, minute):
            t.add('told_of')
        club = next((c for c in p.get('club', ()) if c in F.clubs and F.clubs[c][2] == date.weekday() and F.clubs[c][3] > max(hour, 15)), None) if not p.get('vis') else None
        if club:
            t.add('club_tonight')
        met = self.meets.get(k, (-1, 0))
        if met[0] == int(minute)//DAY:
            t |= {'third'} if 2 <= met[1] < 4 else {'third', 'fifth'} if met[1] > 3 else set()
        at, there = self.city.position(p, minute)[0::3]
        if at[2] == BACK and not there:
            t.add('going_home')
        # her open car, and what he is to it
        title = self.title(p)
        for tag, some in (('ears', ('mechanic', 'bus_mechanic', 'lifeboat')), ('constable', ('constable', 'sergeant'))):
            if title in some:
                t.add(tag)
        if 24 < a < 72 and 'car' in p['hob'] and not p.get('vis') and not t & {'ears', 'constable'} and p['money'] >= 3:
            t.add('rich')
        if a > 43 and not p.get('vis') and (p['came'][0] if p.get('came') else 0) < 1955:
            t.add('by61')
        t |= {tag for bit, tag in CAR if self.car.get(k, 0) & bit} | {tag for bit, tag in HEARD if self.car_talk & bit}
        if self.timeless:
            t = {z for z in t if z[-1] in '+-' or z[:2] in ('h_', 'lv') or z[:3] == 'ill' or z in STANDS}
        return t

    def hers(self, p, en, ko):
        """What Lara did, said to her: ('you rode through the market', '장터를 뚫고 달리셨'); None if she is not the one."""
        k = of_you(ko)
        for n in (self.folk.full(p['k'], 'ko'), p['gk']):   # it was done to himself
            k = re.sub(n+'(?:을|를)(?= )', '저를', re.sub(n+'한테', '저한테', re.sub(n+'(?:의|네)?(?= )', '제', re.sub(n+'(?:이랑|랑|과)(?= )', '저랑', k))) if '가' <= n[0] else k)
        for n in (self.folk.full(p['k'], 'en'), p['g']):
            en = re.sub(rf"\b{re.escape(n)}\b", 'me', re.sub(rf"\b{re.escape(n)}'s\b", 'my', en))
        if not en.startswith('Lara ') or not k:
            return None
        e = re.sub(r"\bLara's\b", 'your', re.sub(r'^Lara (is|was)\b', lambda m: 'you '+{'is': 'are', 'was': 'were'}[m[1]], en))
        return re.sub(r'^Lara\b', 'you', e), k

    def deed(self, p, minute):
        """(English, Korean, when, is it a good one) of the last thing he saw her do with his own eyes, within three days."""
        for z in self.minds.seen(p, minute):
            if getattr(z, 'ko', '') and z.source == 0 and z.depth < 3 and z.ago < 3*DAY:
                q = self.hers(p, z.en, z.ko)
                if q:
                    return q[0], q[1], z.ago, z.feel in (0, 5, 6, 7)       # minds::Feeling: joy, pride, fondness, surprise
        return None

    def told_of(self, p, minute):
        """(English, Korean, who told him in both) of what he has been told she did."""
        for z in self.minds.news(p, minute):
            if z.lara and z.source:
                q = self.hers(p, z.en, z.ko)
                if q:
                    return q[0], q[1], z.source, z.source_ko
        return None

    def third(self, p, minute, lang):
        """What she did as he tells it to somebody else: (whole sentence, the same before -daeyo or 'they say'); the first for what he saw, the
        second for what he was told; '' each if there is nothing."""
        out = ['', '']
        who = ('Miss Croft', '크로프트 씨가') if self.p.knows_her(p) > 1 else ('Some woman', '웬 여자가')
        for i, rows in enumerate(([z for z in self.minds.seen(p, minute) if getattr(z, 'ko', '') and z.source == 0 and z.depth < 3 and z.ago < 3*DAY], [z for z in self.minds.news(p, minute) if z.lara and z.source])):
            for z in rows:
                if of_you(z.ko) and z.en.startswith('Lara ') and not any(n in z.ko for n in (self.folk.full(p['k'], 'ko'), p['gk'])):
                    ko = who[1]+re.sub(r'^라라[가는]', '', z.ko.rstrip('.'))[:-1]
                    out[i] = (ko if i else ko+'어요') if lang == 'ko' else who[0]+z.en.rstrip('.')[4:]
                    break
        return out

    def pair(self, a, b, minute, lang, weather=''):
        """[(citizen, line)] of two who stand and talk, out of small_pairs.txt; [] if nothing fits. a and b may change places."""
        F, t, i, ko = self.folk, self.p.ties, int(lang == 'ko'), lang == 'ko'
        if t is None or t.web is None or min(F.age(F[a]), F.age(F[b])) < 14:
            return []
        rel = {f.rel for f in t.what(a, b, minute)}
        two = next((k for k, v in TWO.items() if rel & set(v)), 'known')
        if two == 'child':
            a, b, two = b, a, 'parent'
        p, q = F[a], F[b]
        v = self.p.voice
        low = plainly(two, F.age(p), F.age(q), any(r in rel for r in OLD))
        v.pair, self.city.among = ({a: 2*low[0], b: 2*low[1]} if ko else {}), True
        try:
            tags = self.tags(p, minute, lang, weather) | {two}
            if self.p.knows_her(q) == 3:
                tags.add('knowsher')
            d, _, real = self.city.when(minute)
            date = sheets.date_of(real)
            num = {'a': min(F.age(p), F.age(q)), 'd': real % 365, 'h': int(minute) % DAY//60, 'md': date.month*100+date.day}
            full, some = {}, []
            for n, x in enumerate(PAIRS):
                if not holds(x.cond, tags, num) or two == 'cool' and 'cool' not in x.cond:
                    continue
                special = sum(1 for c in x.cond if c != 'grown' and c[0] != '!' and not re.match(r'[ahd][<>]', c))+2*len(x.need)
                some.append((3.4*(x.key in self.paired)-.6*min(special, 3)+2*W.draw(f'{a}{b}{n}{int(minute)//90}pair', 1000)/1000, n))
            for _, n in sorted(some):
                x = PAIRS[n]
                for z in x.need:
                    if z not in full:
                        full.update(self.said_of(p, b, z, minute, lang, weather, tags))
                if not all(full.get(z) for z in x.need):
                    continue
                self.paired.append(x.key)
                out = []
                for who, *text in x.lines:
                    line = re.sub(r'\{(\w+)\}', lambda m: full[m[1]], text[i])
                    out.append(((a, b)[who], self.finish((p, q)[who], line, lang) if ko else line))
                return out
        finally:
            v.pair, self.city.among = {}, False
            for x in (p, q):
                if 'vo0' in x:
                    v.level(x, minute)
        return []

    def said_of(self, p, b, name, minute, lang, weather, tags):
        """{slot: words} for an exchange: the town's news, who is in town, what she did, what is on his mind."""
        if name in ('did', 'did_'):
            return dict(zip(('did', 'did_'), self.third(p, minute, lang)))
        if name == 'carsrc':                                # who of his has seen it only the game knows
            return {}
        if name == 'news':
            return {name: self.pick(p, ('news',), [r for r in TOPICS['news'].rows if any(c[0] in '01' or re.match(r'd[<>]|won|lost|drew', c) for c in r[0])], minute, lang, None, tags)}        # not 'nothing much'
        if name == 'hint':
            for i, place in sorted(self.on, key=lambda q: W.draw(f'{p["k"]}{b}{int(minute)//DAY}{q[0]}', 1000)):
                if 'hint_'+i in TOPICS:
                    self.there = place
                    return {name: self.pick(p, ('hint_'+i,), TOPICS['hint_'+i].rows, minute, lang, None, tags-{'knowsher'})}
            return {}
        c = next((c for c in self.folk.cares(p, lang, self.city.when(minute)[0]) if b not in c.get('people', ())), None) if b not in p['hh'] else None     # not what is between the two of them, or what the house knows
        short = lambda text: self.p.voice.short(text, 80) if lang == 'ko' else text
        return {'issue': short(c['open']), 'decide': short(c.get('decide') or '')} if c else {}

    def hint(self, p, minute, lang, weather='', here=None, tags=None, favour=False, often=100):
        """Of somebody who is in town today on a special occasion (small_hints.txt): his words, or '' if there is nobody, or she has been told."""
        k = p['k']
        if not self.on or W.draw(f'{k}{int(minute)//30}hint{favour}', 100) >= often:
            return ''
        now = self.p.going(k, minute)['ids']
        for i, place in sorted(self.on, key=lambda q: W.draw(f'{k}{int(minute)//DAY}{q[0]}', 1000)):
            key = 'hint_'+i
            if key not in TOPICS or 't:'+key in now or minute-self.hinted.get(key, -9999) < 240 or favour and TOPICS[key].act != 'favour':
                continue
            self.there = place
            line = self.line(p, key, minute, lang, weather, here, tags)
            if line:
                self.hinted[key] = minute
                self.p.note(k, minute, 't:'+key)
                return line
        return ''

    def in_town(self, p, minute):
        """The same as one English sentence for a model, '' if there is nobody."""
        for i, place in sorted(self.on, key=lambda q: W.draw(f'{p["k"]}{int(minute)//DAY}{q[0]}', 1000)):
            if 'hint_'+i in TOPICS:
                self.there = place
                return self.pick(p, ('hint_'+i,), TOPICS['hint_'+i].rows, minute, 'en', None, {'grown'})
        return ''

    def kidsmall(self, p):
        return any(r in ('son', 'daughter') and not (isinstance(k, str) and (self.folk.others[k][6] or self.folk.others[k][8] not in ('', None))) and 1997-self.folk.bare(k)[5] < 17 for r, k in p['kin'])

    def place(self, p, minute, word, here):
        """The nearest of a trade, by its name: ('chippy', ...)."""
        F = self.folk
        now = here if here is not None else self.city.position(p, minute)[0][1]
        key = word, now
        if key not in self.near:
            u, v = F.places[now][4:6]
            rows = [(math.dist(q[4:6], (u, v)), i) for i, q in enumerate(F.places) if q[6] in F.firms and F.firms[q[6]][4] == word]
            if len(self.near) > 300:
                self.near.clear()
            self.near[key] = min(rows)[1] if rows else None
        return self.near[key]

    def slot(self, p, name, minute, lang, here, tags):
        """What stands for {name}, or None."""
        F, i, ko = self.folk, int(lang == 'ko'), lang == 'ko'
        if name == 'there':                                 # of one who is in town on an occasion
            s = F.places[self.there][3] if 0 <= self.there < len(F.places) else None
            return W.term('streets', s, lang) if s else None
        if name in ('chippy', 'cafe', 'pub'):
            n = self.place(p, minute, name, here)
            return None if n is None else F.places[n][1+i]
        d, h, real = self.city.when(minute)
        if name == 'wake':
            v = self.minds.rhythm(p, d)[0]
            return (f'{NUM[int(v) % 12 or 12]} 시'+(' 반' if v % 1 >= .5 else '')) if ko else self.minds.oclock(v)
        if name == 'off':
            after = self.city.position(p, minute)[2]
            if after is None or 'now_work' not in tags:
                return None
            v = after[0]/60
            return (f'{NUM[int(v) % 12 or 12]} 시'+(' 반' if v % 1 >= .5 else '')) if ko else self.minds.oclock(v)
        if name == 'been':
            q = next((q for q in reversed(p['wk'][F.plan(d)]) if q[2] == SEE and q[0]/60 < h-.5 and F.places[q[1]][6]), None)
            return F.places[q[1]][1+i] if q else None
        if name == 'here':
            n = here if here is not None else self.city.position(p, minute)[0][1]
            s = F.places[n][3]
            return W.term('streets', s, lang) if s else None
        if name in ('club', 'club_ko'):
            if 'club_tonight' not in tags:
                return None
            w = sheets.date_of(d).weekday()
            c = next((c for c in p['club'] if c in F.clubs and F.clubs[c][2] == w), None)
            return F.clubs[c][int(name == 'club_ko')] if c else None
        if name == 'friend':
            q = next((q for q in sorted(p['tie'], key=lambda q: -q[3]) if q[0] in ('friend', 'school', 'work', 'home') and q[3] >= 55), None)
            return F.called(p, q[1], lang) if q else None
        if name == 'tale':
            return (self.p.her.get(p['k']) or (0, '', '', ''))[2] or None
        if name == 'date':
            q = sheets.date_of(real)
            return f'{q.month}월 {q.day}일 {sheets.WEEKDAYS[q.weekday()][1]}' if ko else f'{sheets.WEEKDAYS[q.weekday()][0]}, the {q.day}{"th" if 10 < q.day < 14 else {1: "st", 2: "nd", 3: "rd"}.get(q.day % 10, "th")}'
        if name == 'a1':
            n = F.age(p)+1
            return (NUM[n]+' ' if n < 20 else n) if ko else n
        if name == 'sis':
            return '언니' if p['sex'] == 'f' else '누나'
        if name in ('saw', 'when_', 'told_', 'src'):
            z = self.deed(p, minute) if name in ('saw', 'when_') else self.told_of(p, minute)
            if not z:
                return None
            if name in ('saw', 'told_'):
                return z[i]
            if name == 'src':
                return z[2+i]
            return ('아까' if z[2] < 600 else '어제' if z[2] < 1900 else '며칠 전에') if ko else ('just now' if z[2] < 60 else 'earlier' if z[2] < 600 else 'yesterday' if z[2] < 1900 else 'the other day')
        if name == 'last':
            w = [b for _, b, _ in self.store.words.get(p['k'], ())]
            return self.p.first(w[-1]) if w and 'talking' in tags else None
        if name == 'work':
            return self.pick(p, ('job',), JOBS.get(self.title(p), ()), minute, lang, here, tags) if self.title(p) else None
        if name == 'trade':
            return self.work(p, lang)
        if name == 'past':
            return self.was(p, lang)
        if name in ('do', 'do2'):
            some = [z for z in p['hob'] if z in DO and not (F.age(p) < 14 and z in ('bets', 'rovers', 'records'))]
            n = W.draw(f'{p["k"]}{int(minute)//DAY}do', len(some)) if some else 0
            return None if len(some) < 1+(name == 'do2') else DO[some[(n+(name == 'do2')) % len(some)]][i]
        if name in ('since', 'n'):
            j = p.get('job')
            n = 1997-j[2] if j else 0
            return None if not j else j[2] if name == 'since' else None if not n else SMALL[n].capitalize() if not ko and n < len(SMALL) else n
        if name == 'age':
            return F.age(p)
        if name == 'school':
            return F.firm(p['sch'][-1][0], lang) if p.get('sch') and not p['sch'][-1][2] else None
        if name == 'own':
            return tags.own if isinstance(tags, Tags) else None
        if name == 'firm':
            j = p.get('job')
            return F.firm(j[0], lang) if j and j[0] not in ('own', 'away', 'sea') else None
        return None

    @staticmethod
    def title(p):
        return p['job'][1] if p.get('job') else None

    def pick(self, p, key, rows, minute, lang, here, tags, said=()):
        """One line out of many, as it is written with everything filled in; '' if none fits."""
        ko, k = lang == 'ko', p['k']
        d, _, real = self.city.when(minute)
        date = sheets.date_of(real)
        num = {'a': self.folk.age(p), 'd': real % 365, 'h': int(minute) % DAY//60, 'md': date.month*100+date.day, 'n': 1997-p['job'][2] if p.get('job') else 0}
        if self.timeless:
            num.update(d=float('nan'), h=float('nan'), md=float('nan'))
        some, full = [], {}
        young = num['a'] < 14 and any(any(c.startswith('a<') for c in q[0]) for q in (TOPICS[key[0]].rows if key[0] in TOPICS else rows))
        for i, (cond, en, kor, s_en, s_ko, none) in enumerate(rows):
            if not holds(cond, tags, num) or key[0] == 'news' and 'visitor' in tags and 'visitor' not in cond:       # who came this morning has no news of the town
                continue
            need = s_ko if ko else s_en
            for z in need+none:
                if z not in full:
                    full[z] = self.slot(p, z, minute, lang, here, tags)
            if any(full[z] in (None, '') for z in need) or any(full[z] not in (None, '') for z in none) or (kor if ko else en) in said:
                continue
            for_him = any(c.startswith('a<') and int(c[2:]) <= 20 or c in ('school', 'tot') for c in cond)
            special = sum(1 for c in cond if not c.startswith('!') and not re.match(r'[dh][<>]', c))+(2 if any(_RANGE.fullmatch(c) for c in cond) else 0)
            some.append((3.4*((kor if ko else en) in self.lately)-.75*min(special, 3)+2*W.draw(f'{k}{key[0]}{i}{int(minute)//DAY if len(rows) > 14 else 0}', 1000)/1000, i, for_him))
        if young:
            some = [q for q in some if q[2]]                # what was written for grown people is not put into a child's mouth
        if not some:
            return ''
        i = min(some)[1]
        self.lately.append(rows[i][2 if ko else 1])
        text = re.sub(r'\{([a-z_0-9]+)\}', lambda m: str(full.get(m[1], full.get(re.sub('_ko$', '', m[1])))), rows[i][2 if ko else 1])
        return particles(text) if ko else re.sub(r'(^|[.!?] )([a-z])', lambda m: m[1]+m[2].upper(), text)

    def question(self, p, minute, lang, weather='', tags=None):
        """Card or None: something light she could ask him, which fits him and the hour and was not on the rows a minute ago."""
        from .prepared import Card
        t, k = self.tags(p, minute, lang, weather, tags), p['k']
        d, _, real = self.city.when(minute)
        num = {'a': self.folk.age(p), 'd': real % 365, 'h': int(minute) % DAY//60, 'md': 0}
        if not t.intersection({'at_stop', 'at_bench', 'in_queue', 'at_counter', 'in_pub', 'shelter', 'in_lift', 'on_train'}):
            return None
        now, some = self.p.going(k, minute)['ids'], {}
        for i, (key, cond, en, ko) in enumerate(ASKS):
            if key not in {'bus', 'train', 'fine_day', 'rainy', 'sky_why', 'hot', 'town_like', 'famous_for', 'where_go', 'where_eat'}:
                continue
            child = any(c == 'a<16' or c == 'a<14' or c == 'a<13' or c == 'a<18' for c in cond)
            if 't:'+key in now or not holds(cond, t, num) or lang == 'ko' and num['a'] < 16 and not child and any(q[0] == key and 'a<16' in q[1] for q in ASKS) or num['a'] < 16 and not child and lang == 'ko':
                continue
            v = 2.6*(key in self.shown)-.55*min(2, sum(1 for c in cond if not re.match(r'!|[ahd][<>]', c)))+1.5*W.draw(f'{k}{i}{int(minute)//20}ask', 1000)/1000
            if key not in some or v < some[key][0]:
                some[key] = (v, i)
        if not some:
            return None
        i = min(some.values())[1]
        self.shown.append(ASKS[i][0])
        return Card('t:'+ASKS[i][0], ASKS[i][2+int(lang == 'ko')], ASKS[i][0])

    # ------------------------------------------------------------------------------------------------ an answer
    SHOWN = {'look_sad': {'scared', 'tired', 'angry', 'wary'}, 'look_angry': {'angry'}, 'look_tired': {'tired', 'scared'}, 'look_happy': {'cheerful'}, 'all_right': {'scared', 'tired', 'angry'}}

    def worry(self, p, key, minute, lang):
        """(card of prepared.py, his words) if what she sees in his face is a matter of his that he has not told her yet."""
        c = self.p.care(p, lang, minute)
        if c is None or c.get('mood') not in self.SHOWN.get(key, ()) or W.draw(f'{p["k"]}{int(minute)//DAY}{key}shown', 100) >= (75 if key != 'all_right' else 35):
            return None
        if c.get('stage') and 'matter' not in c:            # how something ended that nobody here has the beginning of
            return None
        steps = self.p.steps(p, c, lang)
        if not steps or steps[0].id in self.p.known(p['k']):
            return None
        text = self.p.own_words(p, c, 'o') if lang == 'ko' else c['open']
        return steps[0], self.p.led(p, c, lang, text, minute) if c.get('stage') and 'matter' in c else text        # an outcome with its beginning

    @staticmethod
    def over(question, t, lang):
        """What is asked beyond the topic: 'do you dream of the sea' is no question about the sea."""
        from .prepared import ENDING, FILL, stems
        ko, own = lang == 'ko', set()
        for terms, _, _ in (t.ko if ko else t.en):
            own |= {z.rstrip('*') for z in terms}
        def his(w):
            return any(w in z or z in w for z in own) if ko else any(w in z.split() or z.startswith(w) for z in own)
        return {w for w in stems(question)-FILL if not w.startswith(USUAL) and not ENDING.match(w) and not his(w)}

    def reply(self, p, minute, lang, question, weather='', here=None, sure=True, tags=None, strict=False):
        """A Reply out of the tables, or None. sure: only if the question can hardly mean anything else; strict: there is a model for whatever is more than that."""
        from .prepared import Card, Reply
        t, _, plain = matched(question, lang)
        if t is None or sure and not plain or strict and self.over(question, t, lang):
            return None
        if t.to:
            card = Card('c:'+t.to, question, t.to)
            return self.p.answer(p, minute, lang, card, weather, here)
        return self.said(p, minute, lang, t.key, question, weather, here, tags)

    def said(self, p, minute, lang, key, question, weather='', here=None, tags=None):
        """The Reply to a topic that has been found; None if he has nothing to say to it."""
        from .prepared import Reply
        t, g = TOPICS[key], self.p.going(p['k'], minute)
        his = self.worry(p, t.key, minute, lang)
        if his:
            all_ = Tags(self.tags(p, minute, lang, weather, tags))
            all_.own = his[1]
            line = self.pick(p, ('does_it_show',), TOPICS['does_it_show'].rows, minute, lang, here, all_)
            if line:
                self.p.note(p['k'], minute, his[0].id)
                return Reply(self.finish(p, line, lang), self.p.tone(p, all_, 'calm'), 'look_away', dict(trust=1), 1, source='common', id=his[0].id)
        line = t.key in HINTS and self.hint(p, minute, lang, weather, here, tags, t.key == 'offer_help', HINTS[t.key]) or self.line(p, t.key, minute, lang, weather, here, tags)
        if not line:
            return None
        if g['ids'][-1:] != ['t:'+t.key]:
            self.p.note(p['k'], minute, 't:'+t.key)
        all_ = tags if tags is not None else self.p.tags(p, minute, weather)
        own = self.p.tone(p, all_)
        r = Reply(line, own if own in ('curt', 'low') or not t.tone else t.tone, t.act if t.act in ('think', 'look_round', 'look_away', 'point', 'time', 'up', 'shrug') and W.draw(f'{p["k"]}{minute}act', 3) else '', {'joy': 1} if t.tone in ('merry', 'warm') else {}, 0, source='common', id='t:'+t.key)
        return self.back(p, minute, lang, t.key, r, g, all_, weather)

    def line(self, p, key, minute, lang, weather='', here=None, tags=None):
        """What he says to one of the topics, finished; '' if nothing fits."""
        full = self.tags(p, minute, lang, weather, tags)
        said = {b for _, b, _ in self.store.words.get(p['k'], ())}
        text = ''
        rows = TOPICS[key].rows
        for _ in range(4):                                  # not a sentence he has said in this talk
            text = self.pick(p, (key,), rows, minute, lang, here, full)
            if not text:
                return ''
            done = self.finish(p, text, lang)
            if done not in said and not any(done in b for b in said):
                return done
            rows = [q for q in rows if self.finish(p, particles(q[2]) if lang == 'ko' else q[1], lang) != done]
        return ''

    def finish(self, p, text, lang):
        return self.p.voice.finish(p, text) if lang == 'ko' else self.p.finish(p, text, lang)

    def work(self, p, lang):
        """What he does, as he would say it; None if he has no trade the table knows."""
        q = JOB.get(self.title(p))
        if q is None or 'own_work' in p:
            return None
        key, i = p['job'][0], int(lang == 'ko')
        text = q[1+i]
        away = {'away': ('I go out of town for it. ', '일은 다른 도시로 다녀요. ')}.get(key, ('', ''))[i]
        if '{firm}' in text:
            firm = self.folk.firm(key, lang) if key not in ('own', 'away', 'sea') else ''
            if firm:
                text = text.replace('{firm}', firm)
            elif i:
                text = re.sub(r'\{firm\}(?:에서|, )? ?', '', text)
            else:
                text = re.sub(r',? ?(?:at|for|:)? \{firm\}', '', text)
        text = particles(text) if i else text
        return away+text

    def was(self, p, lang):
        """What he did longest, before he stopped: the same words as for one who still does it, put back in time."""
        F, i = self.folk, int(lang == 'ko')
        rows = sorted((j for j in p.get('past', ()) if j[1] in JOB), key=lambda j: j[2]-j[3])
        if not rows:
            return None
        key, title = rows[0][:2]
        text = re.match(r'[^.!?]+[.!?]', JOB[title][1+i])[0]
        firm = F.firm(key, lang) if key in F.firms and key not in ('own', 'away', 'sea') else ''
        if i:
            text = particles(text.replace('{firm}', firm) if firm else re.sub(r'\{firm\}(?:에서|, )? ?', '', text))
            m = re.match(r'(.*?)([가-힣])요\.$', text)
            if not m:
                return None
            head, c = m[1], m[2]
            if c == '예' or c == '에' and head.endswith('이'):
                return '예전엔 '+(head+'였어요.' if c == '예' else head+'었어요.')
            n = ord(c)-0xac00
            return '예전엔 '+head+('했' if c == '해' else chr(0xac00+n+20) if n % 28 == 0 else c+'었')+'어요.'
        text = text.replace('{firm}', firm) if firm else re.sub(r',? ?(?:at|for|:)? \{firm\}', '', text)
        for a, b in ((r"^I'm\b", 'I was'), (r"^I've (?:got )?", 'I had '), (r'^I am\b', 'I was')):
            if re.match(a, text):
                return re.sub(a, b, text)
        return re.sub(r'^I ', 'I used to ', text)

    # ------------------------------------------------------------------------------------------------ and what about you?
    def back(self, p, minute, lang, key, r, g, tags, weather='', more=0):
        """Now and then he asks her something in return: once in a talk, if he is that way inclined."""
        k = p['k']
        if g.get('back') or g.get('left') or len(r.line) > (58 if lang == 'ko' else 120) or {'hurry', 'cross', 'sour', 'wary', 'low', 'pat-', 'hates'} & tags or r.next != 'stay':
            return r
        kept = self.store.more.get(k, {}).get('w', {})
        rows = [b for b in BACKS.values() if (key in b.after or '*' in b.after) and 'b.'+b.key not in kept]
        if not rows:
            return r
        full = self.tags(p, minute, lang, weather, tags)
        num = {'a': self.folk.age(p), 'd': 0, 'h': 0, 'md': 0}
        rows = [b for b in rows if holds(b.cond, full, num)]
        often = OFTEN+more+(26 if 'tal+' in tags else 0)+(16 if 'war+' in tags or 'lonely' in tags else 0)-(20 if 'tal-' in tags else 0)
        if not rows or W.draw(f'{k}{int(minute)//30}{key}back', 100) >= often:
            return r
        b = rows[W.draw(f'{k}{int(minute)//DAY}', len(rows))]
        q = self.pick(p, ('?'+b.key,), b.ask, minute, lang, None, full)
        if not q:
            return r
        g['back'] = b.key
        g['asks'] = b.key
        return r._replace(line=r.line+' '+self.finish(p, q, lang))

    def answers(self, k, minute, lang):
        """The cards she can answer with while he waits for one."""
        from .prepared import Card
        key = self.p.going(k, minute).get('asks')
        if not key:
            return []
        return [Card(f'a:{key}:{m}', q[int(lang == 'ko')], 'back') for m, q in BACKS[key].says.items()]

    def told(self, p, minute, lang, card, weather=''):
        """She has answered him."""
        from .prepared import Reply
        _, key, mark = card.id.split(':')
        g = self.p.going(p['k'], minute)
        g.pop('asks', None)
        tags = self.tags(p, minute, lang, weather)
        text = self.pick(p, (f'>{key}{mark}',), BACKS[key].then[mark], minute, lang, None, tags)
        if not self.p.leaves(p) and len([z for z in self.store.of(p['k'])['w'] if z.startswith('b.')]) < 3:
            self.store.of(p['k'])['w']['b.'+key] = mark     # that much is remembered of her: which of the three it was
        self.p.note(p['k'], minute, card.id)
        return Reply(self.finish(p, text, lang) or '…', 'warm', 'yes', dict(joy=1, trust=1, fondness=1), 0, source='common', id='t:'+key)

    def remembers(self, p, minute, lang):
        """'You take it black, don't you?': another day, once."""
        w = self.store.more.get(p['k'], {}).get('w', {})
        for z, mark in w.items():
            if z.startswith('b.') and not str(mark).startswith('-') and z[2:] in BACKS:
                rows = BACKS[z[2:]].later.get(mark)
                if rows:
                    return z, self.finish(p, rows[0][2 if lang == 'ko' else 1], lang)
        return None
