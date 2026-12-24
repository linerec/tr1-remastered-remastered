"""Who the citizens are: kingsmere.folk read, and every record put into words, English or Korean, for any day of the year.

A record keeps numbers and years (laras_home/city/folk/book.py writes it). Two people who shared something hold the same
number, so they tell it from their own sides and cannot disagree about when.
"""
import datetime as dt
import json
import re
import struct
import zlib
from pathlib import Path

from . import matters as M, words as W
from .ko import level, particles

NOW = W.FIRST_DAY
WEEKDAYS = (('Monday', '월요일'), ('Tuesday', '화요일'), ('Wednesday', '수요일'), ('Thursday', '목요일'), ('Friday', '금요일'), ('Saturday', '토요일'), ('Sunday', '일요일'))
REL = {'wife': ('my wife', '아내'), 'husband': ('my husband', '남편'), 'partner': ('my partner', '같이 사는'), 'late_wife': ('my late wife', '먼저 간 아내'), 'late_husband': ('my late husband', '먼저 간 남편'), 'ex_wife': ('my ex-wife', '전처'), 'ex_husband': ('my ex-husband', '전남편'), 'ex': ('my ex', '전에 사귀던'),
       'mother': ('my mother', '어머니'), 'father': ('my father', '아버지'), 'daughter': ('my daughter', '딸'), 'son': ('my son', '아들'), 'granddaughter': ('my granddaughter', '손녀'), 'grandson': ('my grandson', '손자'), 'grandmother': ('my gran', '할머니'), 'grandfather': ('my grandad', '할아버지'),
       'cousin': ('my cousin', '사촌'), 'stepfather': ('my stepdad', '새아버지'), 'stepmother': ('my stepmum', '새어머니'), 'stepson': ('my stepson', '의붓아들'), 'stepdaughter': ('my stepdaughter', '의붓딸'), 'aunt': ('my aunt', '이모'), 'uncle': ('my uncle', '삼촌')}
MONEY = [('Counts every pound and is behind with one bill.', '한 푼이 아쉽고 밀린 고지서가 있다.'), ('Manages, with nothing over.', '빠듯하게 꾸려 간다.'), ('Gets by comfortably enough.', '그럭저럭 살 만하다.'), ('Comfortable.', '넉넉한 편이다.'), ('Well off, and quiet about it.', '부유하지만 티를 안 낸다.')]
ILL = {'ulcer': ('an old ulcer', '위궤양 병력'), 'chest': ('a bad chest', '폐가 약함'), 'nerves': ('trouble with nerves', '신경이 예민함'), 'back': ('a bad back', '허리가 안 좋음'), 'heart': ('a heart that needs watching', '심장을 조심해야 함'), 'deaf': ('hard of hearing', '귀가 어두움'), 'smoker': ('smokes', '흡연')}
HOBBY = {'crossword': ('crosswords', '십자말풀이'), 'cinema_goer': ('the pictures', '영화'), 'walker': ('long walks', '오래 걷기'), 'books': ('reading', '독서'), 'records': ('records', '음반'), 'gardening': ('gardening', '정원 가꾸기'), 'baking': ('baking', '빵 굽기'), 'computers_h': ('computers', '컴퓨터'), 'photography_h': ('taking photographs', '사진'),
         'birds': ('birdwatching', '새 관찰'), 'models': ('model making', '모형 만들기'), 'cycling': ('cycling', '자전거'), 'sewing': ('sewing', '바느질'), 'guitar': ('the guitar', '기타'), 'television': ('television', '텔레비전'), 'skateboard': ('skateboarding', '스케이트보드'), 'games': ('computer games', '게임'), 'football': ('playing football', '축구하기'),
         'swimming_h': ('swimming', '수영'), 'drawing': ('drawing', '그림 그리기'), 'snooker': ('snooker', '당구'), 'cards': ('cards', '카드놀이'), 'rovers': ('City Rovers', '시티 로버스 응원'), 'dog': ('the dog', '개 키우기'), 'bets': ('a flutter on the horses', '경마')}
SOCIAL = {'friend': ('from round here', '동네 친구'), 'school': ('from school', '학교 친구'), 'work': ('from work', '직장 동료'), 'club': ('from the club', '모임 친구'), 'home': ('from back home', '고향 사람'), 'next': ('from our street', '이웃'), 'love': ('', '사귀는')}
SERVICE = {'minster': ('the Minster', '대성당'), 'starofsea': ('Mass at Star of the Sea', '성모 성당 미사'), 'chapel': ('chapel', '감리교회 예배'), 'livingstone': ('the Living Stone', '리빙 스톤 교회 예배'), 'gurdwara': ('the gurdwara', '구르드와라'), 'mosque': ('Friday prayers', '금요 예배')}
FLOOR = [('ground floor', '일'), ('first floor', '이'), ('second floor', '삼'), ('third floor', '사'), ('fourth floor', '오'), ('fifth floor', '육'), ('sixth floor', '칠'), ('seventh floor', '팔'), ('eighth floor', '구')]
GONE = 'o'
HOME, REST, BACK, BUS = 0, 9, 6, 10                  # purposes of weeks.py
MASTERS = {'teacher', 'infant', 'head', 'lecturer', 'doctor', 'gp', 'dentist', 'vet'}        # nobody in Korean calls these 'Mr'


class Kin:
    """As much of relations.Web as kin_ko.py asks for, out of the sheets alone."""
    class Ages:
        def __init__(self, folk):
            self.f = folk

        def __getitem__(self, n):
            return 1997-int(self.f[n]['b'][:4])

    def __init__(self, folk):
        self.P = self.F = folk
        self.age = Kin.Ages(folk)

    def word(self, a, b, name):
        from . import kin_ko
        return kin_ko.word(self, a, b, name)

    def marriage(self, a, b):
        from . import kin_ko
        return kin_ko.by_marriage(self, a, b)


def whole(g, s, gk, sk, ko):
    """A name in full; Kim Tae-young and Lai Kwok-wai have the family first."""
    if '-' in g and s:
        return (sk+gk if len(sk) == 1 else f'{sk} {gk}') if ko else f'{s} {g}'
    return f'{gk} {sk}' if ko else f'{g} {s}'


def wet(k, half):
    """Whether the one who leads there gives up a bench in the rain; half: of the minute he would set out. The same in city_citizens.cpp."""
    x = (k*2654435761 ^ (half*40503+7)*2246822519) & 0xffffffff
    x = (x ^ x >> 15)*2246822519 & 0xffffffff
    return ((x ^ x >> 13) >> 8 & 255) < 218


def date_of(day):
    """The date of a day of 1997; the game's year begins again when it is over."""
    return W.NEW_YEAR+dt.timedelta(day % 365)


def clock(h, ko=False):
    m = int(round(h*60)) % 1440
    return f'{m//60}:{m % 60:02d}'


# Where people go together (city/folk/outings.py).
OUT = {'film': ('the pictures', '영화 보기'), 'supper': ('out to eat', '저녁 외식'), 'bar': ('a drink', '한잔'), 'walk': ('a walk', '산책'), 'cafe': ('a cup of tea in town', '시내에서 차 한잔'),
       'tea': ('tea at the Grand', '그랜드 호텔에서 차 한잔'), 'town': ('in town', '시내 구경')}


class Folk:
    def __init__(self, path):
        self.path = path
        raw = Path(path).read_bytes()
        tag, n = struct.unpack_from('<4sI', raw)
        if tag != b'KMF1' or 8+n > len(raw):
            raise ValueError('Not a file of the people of Kingsmere')
        self.head = json.loads(zlib.decompress(raw[8:8+n]))
        self.n = self.head['n']
        self.others, self.places, self.firms, self.clubs = (self.head[k] for k in ('others', 'places', 'firms', 'clubs'))
        self.titles, self.trades, self.calls = self.head['titles'], self.head['trades'], self.head['calls']
        self.matters, self.pairs = self.head['matters'], self.head['pairs']
        self.raw, self.at = raw, [8+n]
        for s in self.head['sizes']:
            self.at.append(self.at[-1]+s)
        if self.at[-1] != len(raw):
            raise ValueError('The file of the people of Kingsmere is cut short')
        self.block, self.keep, self.same = {}, 60, {}
        self.spoken = self.hails = None                     # THOUGHT: korean.Voice.matter and korean.hails, if somebody has one

    def __getitem__(self, k):
        i = k//40
        if not 0 <= k < self.n:
            raise KeyError(k)
        if i not in self.block:
            if len(self.block) >= self.keep:
                self.block.pop(next(iter(self.block)))
            self.block[i] = json.loads(zlib.decompress(self.raw[self.at[i]:self.at[i+1]]))
        return self.block[i][k % 40]

    def everybody(self):
        for i in range(0, self.n, 40):
            yield from json.loads(zlib.decompress(self.raw[self.at[i//40]:self.at[i//40+1]]))

    # ------------------------------------------------------------------------------------------------ names
    def bare(self, ref):
        """(given, family, given in Korean, family in Korean, sex, year of birth) of a number or an 'o..'."""
        if isinstance(ref, str):
            q = self.others[ref]
            return q[0], q[1], q[2], q[3], q[4], q[5]
        if isinstance(ref, list):                           # one of the family who stayed in the old country
            return ref[1], '', ref[2], '', ref[3], ref[4]
        q = self[ref]
        return q['g'], q['s'], q['gk'], q['sk'], q['sex'], int(q['b'][:4])

    def full(self, ref, lang):
        return whole(*self.bare(ref)[:4], lang == 'ko')

    def rel(self, p, ref):
        return next((r for r, k in p['kin'] if k == ref), None)

    def mister(self, ref, lang, child=False):
        g, s, gk, sk, sex, born = self.bare(ref)
        a = 1997-born
        trade = None if isinstance(ref, str) else (self[ref].get('job') or (0, None))[1]
        if lang == 'ko':
            if trade in MASTERS:
                return sk+' 선생님'
            if child:
                return sk+(' 할아버지' if sex == 'm' else ' 할머니') if a > 62 else sk+(' 아저씨' if sex == 'm' else ' 아주머니')
            return sk+' 씨'
        if trade in ('doctor', 'gp'):
            return 'Dr '+s
        if sex == 'm':
            return 'Mr '+s
        if isinstance(ref, str):
            return 'Mrs '+s
        q = self[ref]
        wed = any(r in ('husband', 'late_husband', 'ex_husband') for r, _ in q['kin'])
        return ('Mrs ' if wed else 'Miss ' if a < 26 or a > 48 else 'Ms ')+s

    def far(self, p, q, lang, long, owner):
        """A relative overseas, as his own people say it, their children, or the neighbours."""
        ko = lang == 'ko'
        _, en, name, sex, born, rel = q
        word = name if ko else en
        if rel in ('mother', 'father'):
            if owner == 'k':
                return ('할머니' if rel == 'mother' else '할아버지') if ko else 'my gran' if rel == 'mother' else 'my grandad'
            if ko:
                return {'mother': '어머니', 'father': '아버지'}[rel]
            return ('my ' if owner in ('a', 'b', None) else self.gendered(owner)['his']+' ')+rel
        if rel in ('brother', 'sister') and (long or owner not in ('a', 'b', 'k', None)):
            if ko:
                mine = int(p['b'][:4])
                if owner not in ('a', 'b', 'k', None):
                    return ('형제 ' if rel == 'brother' else '누이 ')+word
                if owner == 'k':
                    return word+(' 삼촌' if rel == 'brother' else ' 고모')
                old = born < mine
                return (('형' if p['sex'] == 'm' else '오빠') if rel == 'brother' and old else ('누나' if p['sex'] == 'm' else '언니') if old else '남동생' if rel == 'brother' else '여동생')+' '+word
            if owner == 'k':
                return ('my uncle ' if rel == 'brother' else 'my aunt ')+word
            return ('my ' if owner in ('a', 'b', None) else self.gendered(owner)['his']+' ')+rel+' '+word
        return word

    def called(self, p, ref, lang, long=False, owner=None):
        """How p speaks of somebody: short ('Frank', 'Mr Kettle') or with what he is to him ('my husband Frank')."""
        ko = lang == 'ko'
        if isinstance(ref, list):
            return self.far(p, ref, lang, long, owner)
        if ref == p['k']:
            return '저' if ko else 'me'
        g, s, gk, sk, sex, born = self.bare(ref)
        name = (gk or sk[1:]) if ko else g
        rel = self.rel(p, ref)
        if name in self.twice(p, ko) and not (ko and rel):
            name = whole(g, s, gk, sk, ko)
        mine = int(p['b'][:4])
        if rel:
            half = rel.replace('half_', '')
            if half in ('brother', 'sister'):
                if ko:
                    old = born < mine
                    word = ('형' if p['sex'] == 'm' else '오빠') if half == 'brother' and old else ('누나' if p['sex'] == 'm' else '언니') if old else '남동생' if half == 'brother' else '여동생'
                    return f'{word} {name}' if long else word if old else name     # nobody calls an elder brother by his name
                return f'my {half} {name}' if long else name
            if half in ('mother', 'father', 'grandmother', 'grandfather', 'stepfather', 'stepmother'):
                young = 1997-mine < 20
                if ko:
                    return {'mother': '엄마', 'father': '아빠'}.get(half, REL[half][1]) if young else REL[half][1]
                if half in ('mother', 'father'):
                    return ('my ' if long else '')+({'mother': 'mum', 'father': 'dad'}[half] if long else {'mother': 'Mum', 'father': 'Dad'}[half]) if 1997-mine < 45 else ('my ' if long else 'my ')+half
                return REL[half][0]
            if half in ('mother_in_law', 'father_in_law'):
                w = half[:6]
                if ko:
                    return ('시' if p['sex'] == 'f' else '장')+({'mother': '어머니', 'father': '아버지'}[w] if p['sex'] == 'f' else {'mother': '모님', 'father': '인어른'}[w])
                return f'my {w}-in-law'
            if half in ('aunt', 'uncle'):
                return f'{name} {REL[half][1]}' if ko else ('my ' if long else '')+(REL[half][0][3:] if long else half.capitalize())+' '+name
            a, b = REL[half]
            if ko and half in ('wife', 'husband'):
                return b
            if long:
                return f'{b} {name}' if ko else f'{a} {name}'
            return name
        if isinstance(ref, int) and ref in p['hh']:
            return self.under_one_roof(p, ref, name, ko) if long else name
        child = 1997-mine < 18 and 1997-born >= 18
        t = next((t for t in p['tie'] if t[1] == ref), None)
        near = t is not None and (t[3] >= 40 or t[0] in ('school', 'work', 'club', 'home'))
        if child or not near and 1997-born >= 18:
            word = self.mister(ref, lang, child)
            if long and t is not None and t[0] == 'next':
                return '옆집 '+word if ko else word+' next door'
            return word
        if long and t is not None:
            if t[0] == 'next':
                return f'옆집 {name}' if ko else f'{name} next door'
            if t[0] == 'love':
                return ('여자 친구 ' if sex == 'f' else '남자 친구 ')+name if ko else ('my girlfriend ' if sex == 'f' else 'my boyfriend ')+name
            a, b = SOCIAL[t[0]]
            return (f'친구 {name}' if t[3] >= 55 else f'{b} {name}') if ko else (f'my friend {name}' if t[3] >= 55 else f'{name} {a}')
        return name

    def under_one_roof(self, p, ref, name, ko):
        """Somebody he lives with who is neither wife nor child: his son's wife, his sister's boy, or the one with the other bedroom."""
        a, girl, kin = p['k'], self[ref]['sex'] == 'f', lambda n, *w: [r for q, r in self[n]['kin'] if q in w and isinstance(r, int)]
        K = Kin(self)
        for c in kin(a, 'son', 'daughter', 'stepson', 'stepdaughter'):
            if ref in kin(c, 'wife', 'husband'):
                return (K.word(a, ref, 'parent_in_law_of') or ('며느리' if girl else '사위')).replace('우리 ', '')+' '+name if ko else f'my {"daughter" if girl else "son"}-in-law {name}'
            if ref in kin(c, 'partner'):
                return f'{self.bare(c)[2]}[이랑] 같이 사는 {name}' if ko else f"our {self.bare(c)[0]}'s {name}"
        for s in kin(a, 'brother', 'sister', 'half_brother', 'half_sister'):
            if ref in kin(s, 'son', 'daughter'):
                return f'조카 {name}' if ko else f'my {"niece" if girl else "nephew"} {name}'
        w = K.marriage(a, ref)
        if w:
            return w.replace('우리 ', '').replace('제 ', '') if ko else f'my {"sister" if girl else "brother"}-in-law {name}'
        for m in kin(a, 'wife', 'husband', 'partner'):
            if ref in kin(m, 'son', 'daughter'):
                return f'{name}' if ko else f"my {'wife' if self[m]['sex'] == 'f' else 'husband'}'s {'girl' if girl else 'boy'} {name}" if m not in kin(a, 'partner') else f"{self.bare(m)[0]}'s {'girl' if girl else 'boy'} {name}"
        his, hers = 1997-int(p['b'][:4]), 1997-int(self[ref]['b'][:4])
        if his < 17 < hers:
            return f'저를 돌봐 주는 {name}' if ko else f'{name}, who looks after me'
        if min(his, hers) < 17:
            return name
        if max(his, hers) < 45:
            return f'한집에 사는 {name}' if ko else f'my flatmate {name}'
        return f'건넌방에 사는 {name}' if ko else f'{name} across the landing'

    def twice(self, p, ko):
        """Given names of which this person knows more than one."""
        key = p['k'], ko
        if key not in self.same:
            if len(self.same) > 3000:
                self.same.clear()
            seen, two = set(), set()
            for ref in [r for _, r in p['kin'] if isinstance(r, int) or not self.others[r][6]]+[t[1] for t in p['tie']]:
                n = self.bare(ref)[2 if ko else 0]
                (two if n in seen else seen).add(n)
            self.same[key] = two
        return self.same[key]

    def gendered(self, ref):
        m = self.bare(ref)[4] == 'm'
        return {'he': 'he' if m else 'she', 'him': 'him' if m else 'her', 'his': 'his' if m else 'her', 'hers': 'his' if m else 'hers'}

    # ------------------------------------------------------------------------------------------------ filling in
    def fill(self, p, text, lang, day=87, **k):
        """{names} and the particles after them. k: ref= the other one, kin= somebody of the family, and plain words."""
        ko = lang == 'ko'

        def put(m):
            key = m[1]
            head, _, part = key.partition('.')
            if head in ('a', 'b', 'A', 'B', 'o', 'O') and ('ref' in k or 'kin' in k):
                ref = k.get('kin') if head in 'oO' and k.get('kin') is not None else k.get('ref')
                if ref is not None:
                    if part:
                        w = self.gendered(ref)[part.lower()]
                        return w.capitalize() if part[0].isupper() else w
                    return self.called(p, ref, lang, long=head in 'ABO')
            if key in k:
                return str(k[key])
            if key == 'age':
                return str(self.age(p, day))
            if key == 'age5':
                return str(self.age(p, day)+5)
            raise KeyError(f'{key} in {text[:50]}')
        text = re.sub(r'\{([A-Za-z_0-9.]+)\}', put, text)
        if ko:
            return particles(text)
        text = re.sub(r'(^|[.!?] )(my|a|the|he|she|on|in) ', lambda m: m[1]+m[2].capitalize()+' ', text)
        return text

    def age(self, p, day=87):
        b = dt.date.fromisoformat(p['b'])
        d = date_of(day)
        return d.year-b.year-((d.month, d.day) < (b.month, b.day))

    def tags(self, p, day=87):
        """Enough of the conditions of events.txt."""
        out = {p['sex']}
        if p.get('job'):
            out.add('title:'+p['job'][1])
        if p.get('field'):
            out.add('field:'+p['field'][0])
        return out

    def firm(self, key, lang, long=False):
        f = self.firms.get(key)
        if not f:
            return key
        return f[(3 if long else 1) if lang == 'ko' else (2 if long else 0)]

    # ------------------------------------------------------------------------------------------------ a life in sentences
    def event(self, p, row, lang):
        """One of his years, told by himself."""
        y, kind, k = row
        if kind == 'own':                                   # written by hand
            return k['ko' if lang == 'ko' else 'en']
        ko = lang == 'ko'
        i = 1 if ko else 0
        v = {'y': y, 'n': k.get('n', 0), 'age': k.get('age', 15), 'age_then': y-int(p['b'][:4]), 'crowd': k.get('crowd', 0)}
        name = kind
        if p.get('sch'):
            v['sch'], v['sch_ko'] = self.firm(p['sch'][-1][0], 'en'), self.firm(p['sch'][-1][0], 'ko')
        if kind == 'b4':
            return self.earlier(p, k, lang)
        if kind == 'came':
            name = 'came_'+k.get('why', 'work')
            if name not in W.EVENTS:
                name = 'came_work'
            frm = k.get('frm', '')
            v['frm'] = W.TERMS['origins'][frm][0] if frm in W.TERMS['origins'] else frm
            v['frm_ko'] = W.TERMS['origins'][frm][1] if frm in W.TERMS['origins'] else W.term('places', frm, 'ko')
        elif kind == 'eleven':
            name = 'eleven_ok' if k.get('ok') else 'eleven_no'
        elif kind == 'parted':
            name = 'parted_'+k.get('why', 'grew_apart')
        elif kind == 'war2' and k.get('pow'):
            name = 'war2_pow'
        elif kind == 'strike' and k.get('scab'):
            name = 'strike_scab'
        elif kind == 'bought' and not any(r in WED for r, _ in p['kin']):
            name = 'bought_solo'
        if 'at' in k:
            v['at'] = W.TERMS['war_f'].get(k['at'], k['at']) if kind == 'war_f' else k['at']
            v['at_ko'] = W.term('places', k['at'], 'ko')
        if 'st' in k:
            m = re.match(r'(\d+\w?) (.+)', k['st'])         # a house, or a street
            st = W.term('streets' if (m[2] if m else k['st']) in W.TERMS['streets'] else 'blocks', m[2] if m else k['st'], lang)
            v['st'] = (st if not m else f'{st} {m[1]}번지' if ko else f'{m[1]} {st}')
        if 'e' in k:
            v['e'], v['e_ko'] = self.firm(k['e'], 'en'), self.firm(k['e'], 'ko')
        if 't' in k and k['t'] in self.titles:
            v['t'], v['t_ko'] = self.titles[k['t']][0], self.titles[k['t']][1]
        if 'why' in k and kind not in ('came', 'parted'):
            v['why'], v['why_ko'] = W.TERMS['why'].get(k['why'], ['It was sudden', '갑작스러웠어요'])
        if 'how' in k:
            v['how'], v['how_ko'] = W.TERMS['how'].get(k['how'], W.TERMS['how'][''])
        ref = k.get('o')
        if ref is not None:
            g, _, gk, _, sex, born = self.bare(ref)
            v['o1'] = gk if ko else g
            if v.get('why') and sex == 'f' and not ko:
                v['why'] = re.sub(r'\bHe\b', 'She', v['why'])
            if kind == 'lost_sib':
                r = 'brother' if sex == 'm' else 'sister'
                old = born < int(p['b'][:4])
                v['kid'], v['kid_ko'] = r, ('형' if p['sex'] == 'm' else '오빠') if r == 'brother' and old else ('누나' if p['sex'] == 'm' else '언니') if old else '동생'
            elif kind == 'lost_child':
                v['kid'], v['kid_ko'] = ('son', '아들') if sex == 'm' else ('daughter', '딸')
            if kind == 'sib_away':
                q = self.others.get(ref) if isinstance(ref, str) else None
                v['where'] = q[8] if q else 'Australia'
                v['where_ko'] = W.term('places', v['where'], 'ko')
        if 'r' in k:                                        # folk/voices.py has shared the words out
            rows = [W.EVENTS[name][k['r']]]
        else:
            rows = [W.EVENTS[name][i] for i in self.ways(p, name, v, y)] or [([], '', '')]
        before = sum(1 for z in p['ev'] if z[1] == kind and z is not row and z[0] <= y)        # never the same words twice
        q = rows[(W.draw(f'{p["k"]}{kind}', len(rows))+before) % len(rows)]
        if ref is not None and self.rel(p, ref) is None:
            v['o'] = (self.mister(ref, lang) if kind in ('spoke_for', 'took_over', 'raised_by') and 1997-self.bare(ref)[5] > 30 else v['o1'])
        elif ref is not None:
            v['o'] = self.called(p, ref, lang, long=kind in ('widowed', 'spoke_for', 'took_over', 'raised_by', 'took_in', 'moved_in_with', 'sib_away', 'sent_for'))
            if True:
                v['o'] = re.sub(r'^my late |^먼저 간 ', 'my ' if not ko else '', v['o'])
        text = self.fill(p, q[1+i], lang, **v)
        return text+' '+self.detail(p, y, k['x'], lang) if 'x' in k else text

    def ways(self, p, name, v, y):
        """The lines of events.txt that would do for a year: their numbers."""
        num = {'a': self.age(p), 'age': v['age'], 'age_then': v['age_then'], 'y': y, 'n': v['n']}
        rows = W.EVENTS.get(name, ())
        ok = [i for i, q in enumerate(rows) if W.holds([c for c in q[0] if c not in ('plain', 'rare')], self.tags(p), num) and ('sch' in v or '{sch' not in q[1])]
        return [i for i in ok if [c for c in rows[i][0] if c not in ('plain', 'rare')]] or ok or list(range(len(rows)))

    def details(self, p, y, kind):
        """What else can be said of a year of his out of the record: [code]."""
        out = []
        age = y-int(p['b'][:4])
        if age > 4 and y < 1997 and kind not in ('left_school', 'eleven', 'born', 'evac', 'came'):
            out.append(0)
        if kind not in ('left_school', 'eleven', 'laid_off', 'shut', 'retired', 'own_shop', 'took_over', 'spoke_for', 'trade_gone', 'born', 'came', 'worn_out', 'strike', 'ns', 'war2', 'war_f', 'evac', 'lottery'):
            for i, j in enumerate(p.get('past', ())):
                if j[2] < y < j[3]:
                    out.append(10+i)
            if p.get('job') and p['job'][2] < y:
                out.append(9)
        if y in W.YEARS and kind not in ('storm', 'freeze', 'flood', 'jubilee', 'coronation', 'last_tram', 'bombed', 'evac', 'war2', 'war1', 'war_f', 'lottery', 'laid_off', 'shut', 'came', 'born'):
            out.append(1)
        for i, (r, ref) in enumerate(p['kin']):
            if not isinstance(ref, int):
                continue
            q = self[ref]
            n = y-int(q['b'][:4])
            if r in ('son', 'daughter') and 1 < n < 16 and kind not in ('wed', 'together', 'born', 'came'):
                out.append(100+i)
            if r == 'mother' and kind == 'father' or r == 'father' and kind == 'mother':
                out.append(200+i)
        w = next((e for e in p['ev'] if e[1] == 'wed'), None)
        if w and y-w[0] > 1 and kind not in ('widowed', 'parted', 'wed', 'together', 'born', 'came') and any(r in ('husband', 'wife') for r, _ in p['kin']):
            out.append(2)
        if 1997-y > 4 and not (kind in ('wed', 'together') and not any(r in ('husband', 'wife', 'partner') for r, _ in p['kin'])) and kind in ('wed', 'together', 'widowed', 'father', 'mother', 'share', 'own_shop', 'took_over', 'stopped_smoking', 'stopped_drinking', 'allotment'):
            out.append(3)
        return out

    def detail(self, p, y, code, lang):
        ko = lang == 'ko'
        if code == 0:
            n = y-int(p['b'][:4])
            return f'{n}살 때였죠.' if ko else f'I was {n}.'
        if code == 1:
            return f'{W.YEARS[y][1]} 해였어요.' if ko else f'That was the year {W.YEARS[y][0]}.'
        if code == 2:
            w = next(e for e in p['ev'] if e[1] == 'wed')
            ref = next(ref for r, ref in p['kin'] if r in ('husband', 'wife'))
            return particles(f'{self.called(p, ref, "ko")}[과] 결혼한 지 {y-w[0]}년째였죠.') if ko else f'{self.called(p, ref, "en")} and I had been married {y-w[0]} years.'
        if code == 3:
            return f'벌써 {1997-y}년이네요.' if ko else f"That's {1997-y} years."
        if code == 9 or 10 <= code < 100:
            j = p['job'] if code == 9 else p['past'][code-10]
            t = self.titles[j[1]]
            own = j[0] in ('own', 'away', 'sea', 'service')
            if ko:
                return particles(f'그때 {t[1]}[이었어요].' if own else f'그때 {self.firm(j[0], "ko")}에서 {t[1]}[으로] 일했죠.')
            return f'I was {"an" if t[0][0] in "aeiou" else "a"} {t[0]} then'+('.' if own else f', at {self.firm(j[0], "en")}.')
        ref = p['kin'][code % 100][1]
        if code < 200:
            n = y-int(self[ref]['b'][:4])
            return particles(f'{self.called(p, ref, "ko")}[이] {n}살이었어요.') if ko else M.tidy(f'{self.called(p, ref, "en")} was {n if n > 12 else SMALL[n]}.')
        q = self[ref]
        w = 'mother' if q['sex'] == 'f' else 'father'
        if q['ad'] == p['ad']:
            return f'{"어머니" if w == "mother" else "아버지"}는 저희랑 사세요.' if ko else f'My {w} lives with us.'
        return f'{"어머니" if w == "mother" else "아버지"}는 {q["adk"]}에 사세요.' if ko else f"My {w}'s at {q['ad']}."

    def earlier(self, p, k, lang):
        """A year before he came here."""
        ko = lang == 'ko'
        t = W.BEFORE[k['q'][0]]
        row = t['stay'] if k['q'][1] < 0 else t['rows'][k['q'][1]][4:6]
        v = {'age': k['age']}
        for name, key in (('place', 'pl'), ('frm', 'frm'), ('f1', 'f1'), ('m1', 'm1')):
            if key in k:
                v[name], v[name+'_ko'] = k[key][1 if ko else 0], k[key][1]
        if 'sis' in k:
            v['sis'] = k['sis']
        return M.tidy(self.fill(p, row[1 if ko else 0], lang, **v)) if not ko else self.fill(p, row[1], lang, **v)

    def childhood(self, p, lang):
        """Where he grew up and among whom, from the record."""
        if 'own_up' in p:
            return p['own_up'][1 if lang == 'ko' else 0]
        ko = lang == 'ko'
        up = p.get('up')
        a = self.age(p)
        out = []
        if p.get('born_at'):
            st = p['born_at'][1 if ko else 0]
            st = st if ko else re.sub(r'^Flat \d+, ', '', st)
            out.append((f'{st}에서 태어났어요.' if ko else f'Born {st}.' if st.startswith('over ') else f'Born at {st}.'))
        elif p.get('came') and p['came'][1] != 'post':
            c = p['came']
            frm = W.TERMS['origins'].get(c[2])
            place = (frm[1] if ko else frm[0]) if frm else W.term('places', c[2], lang)
            if p.get('bp') and p['bp'][0] not in ('the village', 'a town a long way inland'):
                place = p['bp'][1 if ko else 0]
            if place:
                out.append(f'{place}에서 태어나 {c[0]}년에 왔어요.' if ko else f'Born in {place}; came in {c[0]}.')
        if up:
            f, m = (self.titles[t][1 if ko else 0] if t else None for t in up[0])
            n, older = up[1], up[2]
            is_ = a < 18
            if f and f != m:
                out.append(f'아버지는 {f}[이었어요].' if ko and not is_ else f'아빠는 {f}[이에요].' if ko else f'Father {"is" if is_ else "was"} a {f}.' if f[0] not in 'aeiou' else f'Father {"is" if is_ else "was"} an {f}.')
            if m and m not in ('homeless',):
                out.append(f'어머니는 {m}[이었어요].' if ko and not is_ else f'엄마는 {m}[이에요].' if ko else f'Mother {"is" if is_ else "was"} a{"n" if m[0] in "aeiou" else ""} {m}.')
            if n:
                last = older == n
                first = older == 0
                num = n+1
                out.append((f'{num}남매 중 {"맏이" if first else "막내" if last else ["", "둘째", "셋째", "넷째", "다섯째", "여섯째", "일곱째", "여덟째", "아홉째", "열째"][min(older, 9)]}[이에요].' if ko else f'{"Eldest" if first else "Youngest" if last else ["", "Second", "Third", "Fourth", "Fifth", "Sixth", "Seventh", "Eighth", "Ninth", "Tenth"][min(older, 9)]} of {num}.'))
            elif n == 0:
                out.append('외동이에요.' if ko else 'An only child.')
        for s in p['sch'][:2]:
            if s[0] in self.firms:
                out.append(f'{self.firm(s[0], lang)}에 {"다녀요" if not s[2] else "다녔어요"}.' if ko else f'{"Goes" if not s[2] else "Went"} to {self.firm(s[0], lang)}.')
        return particles(' '.join(out)) if ko else ' '.join(out)

    def work(self, p, lang, day=87):
        """What he does, in half a sentence: ('fitter at Straker's Yard', since)."""
        ko = lang == 'ko'
        if 'own_work' in p:
            return p['own_work'][1 if ko else 0]
        if p.get('job'):
            key, t, y = p['job'][:3]
            title = self.titles[t][1 if ko else 0]
            if not ko and p['sex'] == 'f':
                title = {'postman': 'postwoman', 'barman': 'barmaid', 'dustman': 'binwoman', 'fireman': 'firefighter', 'milkman': 'milk lady', 'ambulanceman': 'ambulance driver', 'storeman': 'storewoman', 'waiter': 'waitress', 'clergyman': 'priest'}.get(title, title)
            if not ko and p['sex'] == 'm':
                title = {'home help': 'home help', 'dinner lady': 'dinner man'}.get(title, title)
            f = self.firms.get(key)
            if key == 'own':
                return f'혼자 일하는 {title}' if ko else f'{title}, on {"his" if p["sex"] == "m" else "her"} own account'
            if key == 'sea':
                return f'{title}, 지금은 상륙 휴가 중' if ko else f'{title}, home on leave'
            if key == 'away':
                return f'다른 도시로 통근하는 {title}' if ko else f'{title}, travels to work out of town'
            if f and f[4]:
                tr = self.trades[f[4]]
                where = f'{f[1]}({tr[1]})' if ko else f"{f[0]} ({tr[0]})"
                return f'{where} {title}' if ko else f'{title} at {where}'
            return f'{f[3]} {title}' if ko else f'{title} at {f[0]}'
        st = p['st']
        if st in ('school', 'student') and p['sch'] and not p['sch'][-1][2]:
            s = self.firm(p['sch'][-1][0], lang)
            return f'{s} 학생' if ko else f'pupil at {s}'
        last = p['past'][-1] if p['past'] else None
        was = ''
        if last and last[1] in self.titles:
            was = self.titles[last[1]][1 if ko else 0]
        words = {'tot': ('too small for school', '아직 어려서 학교는 안 다님'), 'school': ('at school', '학생'), 'student': ('student at the Technical College', '기술 전문학교 학생'), 'retired': ('retired', '은퇴'), 'home': ('at home, runs the house', '집안 살림'), 'sick': ('signed off work', '병가 중'),
                 'idle': ('out of work', '구직 중')}[st][1 if ko else 0]
        if was and st in ('retired', 'idle', 'sick'):
            return f'{words}, 전에는 {was}' if ko else f'{words}, was a{"n" if was[0] in "aeiou" else ""} {was}'
        return words

    # ------------------------------------------------------------------------------------------------ what is on his mind
    def stage(self, p, row, reach, lang, day, back=False):
        """(line, mood) of a care as it stands on a day of the year; reach o, c or t. None if there is none of that depth."""
        key, role, other, picks, shift, kin = row
        if key == 'own':
            rows = [q for q in p['own_issue'][other or 0]['line'] if q[1] == reach]
            now = [q for q in rows if q[0] <= day] or (rows[:1] if not back else [])
            if not now:
                return None
            q = now[-1]
            news = [z for z in p['own_issue'][other or 0]['line'] if z[1] == 'o' and q[0] < z[0] <= day]
            if reach in 'sd' and news:                      # settled, or changed
                return None
            text = q[4 if lang == 'ko' else 3]
            if lang == 'ko' and reach == 'o' and self.hails and p.get('vis'):       # THOUGHT: where he is from
                text = self.hails(p, text)
            return text, q[2], q[0]
        q = W.ISSUES.get(key)
        if q is None:
            return None
        rows = [(s if fixed else s+shift, i, mood, en, ko) for i, (r, s, fixed, d, mood, en, ko) in enumerate(q.line) if r == role and d == reach]
        if not rows:
            return None
        rows.sort(key=lambda z: (z[0], z[1]))
        began = [z for z in rows if z[0] <= day]
        if not began and reach != 'o':
            return None
        now = began[-1][0] if began else rows[0][0]
        same = [z for z in rows if z[0] == now]
        z = same[W.draw(f'{p["k"]}{key}{now}', len(same))]
        v = {}
        for name, i in picks.items():
            a, b = q.pick[name][i]
            v[name], v[name+'_ko'] = a, b
        if '{block' in z[3]+z[4] or '{floor' in z[3]+z[4]:
            m = re.match(r'(\d+) (.+)', p['ad'])
            fl = max(0, min(8, int(m[1])//10-1)) if m else 0
            v.update(block=m[2] if m else 'our block', block_ko=W.term('blocks', m[2], 'ko') if m else '우리 동', floor=FLOOR[fl][0], floor_ko=FLOOR[fl][1])
        if '{lost' in z[3]+z[4] or '{he}' in z[3]:
            ref = next((k for r, k in p['kin'] if r in ('late_wife', 'late_husband')), None)
            if ref is not None:
                v.update(lost=self.bare(ref)[0], lost_ko=self.bare(ref)[2], he=self.gendered(ref)['he'])
            else:
                v.update(lost='my other half', lost_ko='그이', he='he')
        text = z[4 if lang == 'ko' else 3]
        return self.fill(p, text, lang, day, ref=other, kin=kin, **v), z[2], z[0]

    def cares(self, p, lang, day, whole=False):
        """[{'key', 'open', 'stake', 'decide', 'close', 'trust', 'mood', 'since', 'other'}] as they stand: what matters, then what bothers."""
        out = []
        for row in p.get('mat', ()):
            q = self.matter(p, row, lang, day, whole)
            if q:
                out.append(q)
        for row in p['iss']:
            q = {'key': row[0], 'other': row[2] if row[0] != 'own' else None}
            for reach, name in (('o', 'open'), ('s', 'stake'), ('d', 'decide'), ('c', 'close'), ('t', 'trust')):
                if reach in 'sd' and row[0] != 'own':
                    continue
                s = self.stage(p, row, reach, lang, day)
                if s:
                    q[name] = s[0]
                    if reach == 'o' or 'mood' not in q:
                        q['mood'] = s[1]
                        q['since'] = s[2]
            out.append(q)
        return out

    def levers(self, p, lang, day=87):
        """What a talk with Lara, or her help, could change in what is on his mind: [{'matter': number or None, 'key', 'verb', 'trust',
        'does', 'ending', 'after', 'feels': {name: change}, 'until': day of the year}], for his matters in order. 'ending' is one of
        the kind's endings (matter['e']), or '' where it only changes how he bears it."""
        out, i = [], 1 if lang == 'ko' else 0
        for mid, role, *_ in p.get('mat', ()):
            m = self.matters[mid]
            if role != 'a' or not m['at'] or day >= m['at'][0]:         # only the one it is about, and only while it is open
                continue
            v = M.values(self, p, m, lang, 'b', 'o')
            names = {k: self.first(r, lang) for k, r in m['p'].items() if r is not None}

            def put(z, m=m, v=v, names=names):
                head, _, part = z[1].partition('.')
                name = head[:-3] if head.endswith('_ko') else head
                if name in names:
                    return self.gendered(m['p'][name]).get(part, names[name]) if part else names[name]
                return v[head] if head in v else v[head+'_ko'] if head+'_ko' in v and lang == 'ko' else v[name]
            for q in W.LEVERS.get(m['k'], W.LEVERS['*']):
                try:
                    a, b = (re.sub(r'\{([A-Za-z_0-9.]+)\}', put, q[w][i]) for w in ('does', 'after'))
                except KeyError:
                    continue                                # it speaks of somebody who is not in this one
                a, b = (particles(t) if lang == 'ko' else M.tidy(t) for t in (a, b))
                out.append(dict(matter=mid, key=m['k'], verb=q['verb'], trust=q['trust'], does=a, ending=q['ending'], after=b, feels=q['feels'], until=m['at'][0]))
        if p.get('own_issue'):
            dates = sorted(z[0] for z in p['own_issue'][0]['line'] if z[1] == 'o' and z[0] > 87)
            if not dates or day < dates[0]:
                me = self.first(p['k'], lang)
                for q in p.get('own_help') or W.LEVERS['*'][:1 if p.get('vis') else 9]:
                    a, b = (re.sub(r'\{a(?:\.(\w+))?\}', lambda z: self.gendered(p['k'])[z[1]] if z[1] else me, q[w][i]) for w in ('does', 'after'))
                    a, b = (particles(t) if lang == 'ko' else M.tidy(t) for t in (a, b))
                    out.append(dict(matter=None, key='own', verb=q['verb'], trust=q['trust'], does=a, ending='', after=b, feels=q['feels'], until=dates[0] if dates else 365))
        return out

    def first(self, ref, lang):
        q = self.bare(ref)
        return q[2] if lang == 'ko' else q[0]

    def company(self, p, day, minute):
        """Who is with him at a minute of the timetable's day `day` (0..7): (number, how), nearest first; how: 'walk' he goes with them,
        'home' of the house, else the kind of the tie ('work', 'friend' ...), where both are at the same place."""
        rows = self.rows(p, day)
        i = max((i for i, r in enumerate(rows) if r[0] <= minute), default=0)
        row, out = rows[i], []
        going = [w for w in ([row[4]] if row[4] >= 0 else [])+list(row[5])]
        if row[4] >= 0:                                     # those who follow the same one
            q = next((r for r in self.rows(self[row[4]], day) if r[0] == row[0]), None)
            going += [w for w in (q[5] if q else ()) if w != p['k']]
        out += [(w, 'walk') for w in going]
        seen = {w for w, _ in out} | {p['k']}
        for ref, how in [(o, 'home') for o in p['hh']]+[(t[1], t[0]) for t in p['tie']]:
            if ref in seen:
                continue
            z = self.rows(self[ref], day)
            r = z[max((j for j, r in enumerate(z) if r[0] <= minute), default=0)]
            if r[1] == row[1]:
                seen.add(ref)
                out.append((ref, how))
        return out

    def matter(self, p, row, lang, day, whole=False):
        """A matter of matters.txt from his side. whole: every sentence, for a reader; else as he says it in the street."""
        mid, role = row[:2]
        m = self.matters[mid]
        stage = M.stage_of(m, day)
        drops = dict(zip(row[2][::2], row[2][1::2])) if len(row) > 2 and not whole else {}
        tails = dict(zip(row[3][::2], row[3][1::2])) if len(row) > 3 else {}
        others = [r for n, r in m['p'].items() if isinstance(r, int) and r != p['k']]
        out = {'key': m['k'], 'matter': mid, 'role': role, 'stage': stage, 'other': others[0] if others else None, 'people': others}
        met = ()
        for reach, name in (('o', 'open'), ('s', 'stake'), ('d', 'decide'), ('c', 'close'), ('t', 'trust')):
            z = M.pick(m, mid, role, stage, reach)
            if z is None:
                continue
            i, q = z
            out[name] = self.matter_line(p, m, i, lang, role, reach, drops, met=met)
            met += tuple(W.names(q[5]))
            if reach == 'o':
                out['mood'] = q[4]
                out['since'] = m['at'][q[1]-1] if q[1] else 0
                if q[1] in tails and not whole:
                    out['open'] += ' '+self.tail(p, 'tail.child' if self.age(p) < 16 else 'tail', tails[q[1]], lang)
        return out if 'open' in out else None

    def matter_line(self, p, m, i, lang, role, reach, drops, about=None, met=()):
        q = M.LINE[m['k']][i]
        gone = drops.get(i, 0) >> (8 if lang == 'ko' else 0) & 255
        text = ' '.join(s for j, s in enumerate(M.units(q[6 if lang == 'ko' else 5])) if not gone >> j & 1)
        text = self.spoken and lang == 'ko' and self.spoken(m, q, p['k']) or text      # THOUGHT: korean.py
        return M.tell(self, p, m, text, lang, role, reach, about=about, met=met)

    @staticmethod
    def house(cond):
        """Which of the house a tail speaks of."""
        return next((k for c, k in (('hasmate', 'mate'), ('smallkid', 'small'), ('kids', 'kid'), ('grown', 'grown')) if c in cond), 'any')

    def tail(self, p, sec, i, lang):
        q = W.STUFF[sec][i]
        have = p['say']
        people = {k: v for k, v in have.items() if k in ('f', 'g', 'w', 'mate', 'kid', 'small', 'grown', 'any', 'late')}
        people['k'] = have.get(self.house(q[0]))
        m = {'k': '', 'p': {**people, 'a': p['k']}, 't': {k: v for k, v in have.items() if isinstance(v, list) and k not in people}, 'n': {k: v for k, v in have.items() if isinstance(v, int) and k not in people}, 'm': {}, 'd': {}}
        return M.tell(self, p, m, q[2 if lang == 'ko' else 1], lang, 'a', 'o', long=False)

    def between(self, p, lang):
        """[(number, sentence)]: what stands between him and those who count."""
        out = []
        for i in p.get('btw', ()):
            kind, row, a, b, v = self.pairs[i]
            first = a == p['k']
            q = W.BETWEEN[kind][row]
            text = q[(1 if first else 3)+(lang == 'ko')]
            x = b if first else a
            m = {'k': '', 'p': {'x': x, 'a': p['k']}, 't': {k: z for k, z in v.items() if isinstance(z, list)}, 'n': {k: z for k, z in v.items() if isinstance(z, int)}, 'm': {}, 'd': {}}
            out.append((x, M.tell(self, p, m, text, lang, 'a', 'o', long=False)))
        for x, en, ko in p.get('own_btw', ()):
            out.append((x, ko if lang == 'ko' else en))
        return out

    def line(self, p, sec, lang):
        """His own lines of selves.txt."""
        if 'own_'+sec in p:
            q = p['own_'+sec]
            return [q[1 if lang == 'ko' else 0]] if isinstance(q[0], str) else [z[1 if lang == 'ko' else 0] for z in q]
        out = [W.SELVES[sec][i][2 if lang == 'ko' else 1] for i in p.get(sec, ()) if i < len(W.SELVES[sec])]
        if lang == 'en':
            he, his = ('he', 'his') if p['sex'] == 'm' else ('she', 'her')
            out = [re.sub(r'\bhis or her\b', his, re.sub(r'\bhe or she\b', he, q)) for q in out]
        return out

    def tip(self, p, lang):
        if 'own_tip' in p:
            return p['own_tip'][1 if lang == 'ko' else 0]
        if p.get('tip'):
            return W.TRADES[p['tip'][0]][p['tip'][1]][1 if lang == 'ko' else 0]
        return ''

    def head_street(self, i):
        return self.head['streets'][i][0] if 'streets' in self.head else 'the street'

    def view(self, p, m, about, view, stage, lang):
        """What he thinks of it: ['s', row] what he would do, while nothing is decided; ['b', row, year] what he knows of such things."""
        i = 1 if lang == 'ko' else 0
        if view[0] == 's':
            if stage:
                return ''
            text = W.SIDE[m['k']][view[1]][i]
        else:
            text = W.BECAUSE[view[1]][1+i]
        n = {'y': view[2], 'yr': view[2]} if len(view) > 2 else {}
        return ' '+M.tell(self, p, {'k': '', 'p': {'a': about}, 't': {}, 'n': n, 'm': {}, 'd': {}}, text, lang, 'h', 'h', about=about)

    def rumours(self):
        if not hasattr(self, '_rum'):
            self._rum = [W._two(row, 'rumours') for _, row in W._rows('rumours.txt')]
        return self._rum

    def knows(self, p, lang, day):
        """[(about, sentence, true, from)] of what he has seen or been told of others."""
        out = []
        for about, what, true, src, *rest in p.get('know', ()):
            if isinstance(what, list) and isinstance(what[0], str):     # written by hand
                out.append((about, what[1 if lang == 'ko' else 0], true, src))
                continue
            if isinstance(what, list):                      # a matter, told by a neighbour with what he thinks of it
                m = self.matters[what[0]]
                z = M.pick(m, what[0], what[1], M.stage_of(m, day), 'h')
                if z is None:
                    continue
                more = rest[1] if len(rest) > 1 else []
                text = self.matter_line(p, m, z[0], lang, 'h', 'h', dict(zip(more[::2], more[1::2])), about=about)
                for view in rest[0] if rest and isinstance(rest[0], list) and not (self.spoken and lang == 'ko') else ():     # THOUGHT: one thing at a time
                    text += self.view(p, m, about, view, M.stage_of(m, day), lang)
                if rest and isinstance(rest[0], int) and not (self.spoken and lang == 'ko'):
                    o = self[about]
                    street = [o['ad'], o['adk']] if o['st_no'] < 0 else [self.head_street(o['st_no']), W.term('streets', self.head_street(o['st_no']), 'ko')]
                    op = W.STUFF['opinion'][rest[0]]
                    text += ' '+M.tell(self, p, {'k': '', 'p': {'a': about}, 't': {'ostreet': street}, 'n': {}, 'm': {}, 'd': {}}, op[2 if lang == 'ko' else 1], lang, 'h', 'h', about=about)
                out.append((about, text, true, src))
                continue
            q = self.rumours()[int(what[1:])]
            out.append((about, self.fill(p, q[1 if lang == 'ko' else 0], lang, ref=about), bool(true), src))
        return out

    # ------------------------------------------------------------------------------------------------ the week
    def plan(self, day):
        """Which of the eight days of the timetable a date uses."""
        d = date_of(day)
        w = d.weekday()
        if (d.month, d.day) in BANK:
            return 6
        if w < 5 and any(a <= (d.month, d.day) <= b for a, b in HOLIDAYS):
            return 7
        return w

    def week(self, p, day):
        """His day on a date, as src/city_citizens.cpp has it: one of the eight of the week, on a home match or in August another for some of
        them; and in foul weather nobody sits on a bench."""
        cal = self.head.get('calendar')
        if not cal:
            return p['wk'][self.plan(day)]
        v = cal[day % 365]
        return self.rows(p, v)

    def rows(self, p, v):
        plan = v & 127
        rows = p.get('sp', {}).get(str(plan)) or p['wk'][self.head['bases'][plan-8] if plan > 7 else plan]
        if not v & 128:
            return rows
        out = []
        for q in rows:
            n = len(out)
            while n and out[n-1][2] == BUS:
                n -= 1
            if q[2] == REST and not q[3] & 1 and wet(q[4] if q[4] >= 0 else p['k'], int(round(q[0]/2))):
                del out[n:]                                 # nor does anybody take the bus to it
                continue
            if n and q[2] in (HOME, BACK) and out[n-1][1] == q[1] and (n < len(out) or not q[5] and q[4] < 0):
                del out[n:]
                continue
            out.append(q)
        return out

    def doing(self, p, day, hour):
        """The line of his day at that hour, and the one before and after: ((minute, place, why, flags, lead, with), ...)."""
        rows = self.week(p, day)
        m = hour*60
        if m < 240:
            m += 1440
        i = max((i for i, q in enumerate(rows) if q[0] <= m), default=0)
        after = next((q for q in rows[i+1:] if q[2] != BUS), None)       # the bus is only the way there
        return (rows[i-1] if i else None), rows[i], after

    def place(self, i, lang, day=None):
        """'Regal Shoes on Cheap Street'."""
        kind, en, ko, street, u, v, key = self.places[i]
        st = W.term('streets', street, lang)
        if lang == 'ko':
            return f'{st} {ko}' if not (key and key[0] not in 'sw') else ko
        if key and key[0] not in 'sw':
            return en
        return f'{en} on {st}' if street not in ("Queen's Park", 'Abbey Meadows', 'Northfield Green', 'St Agnes Green', 'Alder Green', 'Castle Mound', 'Market Place', 'Exchange Square', 'the Pleasure Beach', 'Minster Close') else f'{en} at {st}'

    def meets(self, p, lang):
        """Who is met where, by the week."""
        ko = lang == 'ko'
        out = []
        for d, h, what, who in p.get('meet', ()):
            day = WEEKDAYS[min(d, 6)][1 if ko else 0]
            if d == 7:
                continue
            if what.startswith('club.'):
                c = self.clubs[what[5:]]
                out.append(f'{day} {clock(h)} {c[1]}' if ko else f'{day} {clock(h)}: {c[0]}')
            elif what.startswith('service.'):
                s = SERVICE.get(what[8:], ('church', '예배'))
                out.append(f'{day} {clock(h)} {s[1]}' if ko else f'{day} {clock(h)}: {s[0]}')
            elif what == 'pub':
                name = self.places[p['pub']] if 'pub' in p else None
                out.append((f'{day} 밤 {name[2]}' if ko else f'{day} night: {name[1]}') if name else day)
            elif what.startswith('out.') and who:
                n = self.called(p, who[0], lang, long=True)
                with_ = OUT.get(what[4:], OUT['walk'])
                out.append(particles(f'{day} {n}[이랑] {with_[1]}') if ko else f'{day} {clock(h)}: {with_[0]} with {n}'+(f' and {len(who)-1} more' if len(who) > 1 else ''))
            elif what == 'visit':
                n = self.called(p, who[0], lang, long=True)
                out.append(particles(f'{day} {n}[을] 만남') if ko else f'{day} {clock(h)}: sees {n}')
        return out

    # ------------------------------------------------------------------------------------------------ to read
    def page(self, k, lang='ko', day=87):
        p = self[k]
        ko = lang == 'ko'
        i = 1 if ko else 0
        t = lambda en, k_: k_ if ko else en
        L = [f'k{k:05d}  {self.full(k, lang)}'+(f'  ({self.full(k, "en")})' if ko else '')+('  *' if 'key' in p else '')]
        b = dt.date.fromisoformat(p['b'])
        L.append(t(f'{"Man" if p["sex"] == "m" else "Woman"}, {self.age(p, day)}, born {b.day}.{b.month}.{b.year}; {W.term("faiths", p["f"], "en")}', f'{"남" if p["sex"] == "m" else "여"}, {self.age(p, day)}세, {b.year}년 {b.month}월 {b.day}일생, {W.term("faiths", p["f"], "ko")}'))
        L.append(t('Home: ', '집: ')+p['adk' if ko else 'ad']+t(f', since {p["since"]}', f' ({p["since"]}년부터)'))
        L.append(t('Work: ', '일: ')+self.work(p, lang)+(t(f', since {p["job"][2]}', f' ({p["job"][2]}년부터)') if p.get('job') else ''))
        if p['past']:
            L.append(t('Before: ', '전에: ')+', '.join(f'{self.titles[j[1]][i]} ({self.firm(j[0], lang)}, {j[2]}-{j[3]})' for j in p['past']))
        L.append(t('Family: ', '가족: ')+'; '.join(self.kin_line(p, r, ref, lang) for r, ref in p['kin']))
        L.append(t('Friends: ', '아는 사람: ')+'; '.join(self.called(p, q[1], lang, long=True)+f' k{q[1]:05d}' for q in p['tie']))
        L.append(t('Grew up: ', '자란 얘기: ')+self.childhood(p, lang))
        L.append(t('Years:', '살아온 해:'))
        L += [f'  {q[0]}  {self.event(p, q, lang)}' for q in p['ev']]
        L.append(t('Is: ', '성격: ')+' / '.join(self.line(p, 'temper', lang))+'   '+' '.join(f'{a}{v}' for a, v in zip(('agg', 'cou', 'war', 'tal', 'hum', 'neat', 'pat', 'tru', 'pri', 'wor'), p['tr'])))
        L.append(t('Speaks: ', '말씨: ')+' '.join(self.line(p, 'manner', lang)))
        for sec, a, b_ in (('habit', 'Habits: ', '버릇: '), ('taste', 'Likes: ', '좋아하는 것: '), ('pocket', 'Pockets: ', '주머니: '), ('belief', 'Thinks: ', '생각: '), ('want', 'Wants: ', '바라는 것: '), ('fear', 'Afraid of: ', '무서운 것: '), ('regret', 'Sorry about: ', '후회: '), ('proud', 'Proud: ', '자랑: ')):
            q = self.line(p, sec, lang)
            if q:
                L.append(t(a, b_)+' / '.join(q))
        if self.tip(p, lang):
            L.append(t('Knows: ', '일의 요령: ')+self.tip(p, lang))
        L.append(t('Money: ', '형편: ')+MONEY[p['money']][i]+('  '+t('Health: ', '건강: ')+', '.join(ILL[h][i] for h in p['ill']) if p['ill'] else ''))
        L.append(t('Pastimes: ', '취미: ')+', '.join([HOBBY[h][i] for h in p['hob'] if h in HOBBY]+[self.clubs[c][i] for c in p['club']]))
        L.append(t('Week: ', '한 주: ')+'; '.join(self.meets(p, lang)))
        L.append(t('Today, ', '오늘, ')+WEEKDAYS[date_of(day).weekday()][i]+': '+' > '.join(f'{q[0]//60 % 24}:{q[0] % 60:02d} {self.place(q[1], lang) if q[2] not in (0, 6) else t("home", "집")}' for q in self.week(p, day)))
        L.append(t('Between them:', '사이에 있는 것:'))
        L += [f'  {self.called(p, x, lang, long=True)} k{x:05d}: {s}' for x, s in self.between(p, lang)]
        L.append(t('On the mind:', '요즘 일:'))
        for c in self.cares(p, lang, day):
            L.append('  - '+c.get('open', ''))
            for name, a, b_ in (('stake', 'at stake: ', '걸린 것: '), ('decide', 'to decide: ', '정해야 할 것: '), ('close', 'to a friend: ', '친구에게: '), ('trust', 'only if trusted: ', '믿는 사람에게만: ')):
                if name in c:
                    L.append('      '+t(a, b_)+c[name])
        for about, text, true, src in self.knows(p, lang, day):
            L.append(t('Heard: ', '들은 말: ')+text+('' if true else t('  (not so)', '  (사실 아님)'))+(t(f'  from {self.called(p, src, "en")}', f'  ({self.called(p, src, "ko")}에게서)') if src is not None and src >= 0 else ''))
        return '\n'.join(L)

    def kin_line(self, p, r, ref, lang):
        ko = lang == 'ko'
        q = self.bare(ref)
        name = f'{q[2]} {q[3]}' if ko else f'{q[0]} {q[1]}'
        w = r.replace('half_', '')
        if w in REL:
            word = REL[w][1 if ko else 0].replace('my ', '')
        elif w in ('brother', 'sister'):
            word = {'brother': '남자 형제', 'sister': '여자 형제'}[w] if ko else w
        else:
            word = {'mother_in_law': '배우자의 어머니', 'father_in_law': '배우자의 아버지'}[w] if ko else w.replace('_', '-')
        if isinstance(ref, str):
            o = self.others[ref]
            tail = f'{o[5]}-{o[6]}' if o[6] else f'{o[5]}, '+(W.term('places', o[8], 'ko') if ko else o[8]) if o[8] else f'{o[5]}'
        else:
            tail = f'{self.age(self[ref])}, k{ref:05d}'
        return f'{word} {name} ({tail})'


SMALL = 'no one two three four five six seven eight nine ten eleven twelve'.split()
WED = {'husband', 'wife', 'partner', 'late_husband', 'late_wife', 'ex_husband', 'ex_wife', 'ex'}
BANK = {(1, 1), (3, 28), (3, 31), (5, 5), (5, 26), (8, 25), (12, 25), (12, 26)}
HOLIDAYS = [((1, 1), (1, 6)), ((2, 17), (2, 21)), ((3, 27), (4, 11)), ((5, 26), (5, 30)), ((7, 24), (9, 2)), ((10, 27), (10, 31)), ((12, 20), (12, 31))]
