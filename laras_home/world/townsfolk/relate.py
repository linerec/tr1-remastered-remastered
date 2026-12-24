"""What people are to one another, as it comes into a talk: relations.py asked by somebody who has to say something.

    ties.asked(p, minute, lang, text)       "do you know X", "what is X to you", "tell X": a Reply without a model, or None
    ties.block(p, minute, lang, text, near) at most eight facts for a request, at most 150 tokens, each with what he does with it
    ties.false(p, line, lang, minute)       the relation in a model's line that is none; its sentence is struck out
    ties.gives_away(p, minute, lang, text)  Lara tells him what somebody keeps from him
    ties.lara(p, minute)                    what he feels for her: the picture he had of her, and what has come of it
    ties.address(a, b, lang)                how a calls b, and whether he speaks plainly to him

say, hint, hide: from who knows of a fact and how far he trusts Lara. Nothing here is asked of a model and nothing is guessed:
a relation that does not stand in relations.txt has no words here either.
"""
import marshal
import os
import re
import subprocess
import sys
from typing import NamedTuple

from . import kin_ko, korean as K, matters as M, relations as R, sheets, words as W
from .budget import tokens
from .ko import particles
from .mind import BESIDE, PLAIN, SIGN
from .recall import DAY, Moment, near, stems

SAY, HINT, HIDE = 'say', 'hint', 'hide'
FACTS, ROOM = 8, 150                    # of a talk, and the tokens they may take
AGG, COU, WAR, TAL, HUM, NEAT, PAT, TRU, PRI, WOR = range(10)
QUIET = {'knows_trouble_of', 'has_trouble_known_by', 'friend_of', 'knows_of', 'is_known_to'}     # the first goes by hearsay, friend_of is said once
ONCE = {'best_friend_of': ('my friend', '제 친구'), 'friend_of': ('a friend of mine', '제 친구'), 'has_for_best_friend': ('my best friend', '제 제일 친한 친구'), 'half_sibling_of': None}        # as one says it to a stranger
THIRD = {'colleague_of': ('workmate', 'workmate', '직장 동료'), 'next_door_to': ('next-door neighbour', 'next-door neighbour', '옆집 사람'), 'partner_of': ('partner', 'partner', '같이 사는 사람'),
         'has_for_best_friend': ('best friend', 'best friend', '제일 친한 친구'), 'school_with': ('old schoolfriend', 'old schoolfriend', '학교 동창'), 'serves': ('regular', 'regular', '단골손님'),
         'teacher_of': ('pupil', 'pupil', '학생'), 'master_of': ('apprentice', 'apprentice', '수습생'), 'clubmate_of': ('friend from the club', 'friend from the club', '모임 친구'),
         'engaged_to': ('intended', 'intended', '약혼자')}         # somebody else's: 'my wife's workmate'
SINCE = {'courting': ("We've been going out since {y}.", '{y}년부터 만났어요.'), 'colleague_of': ("We've worked together since {y}.", '{y}년부터 같이 일했어요.'), 'next_door_to': ("We've been neighbours since {y}.", '{y}년부터 이웃이에요.')}
BAD = {'fell_out_with', 'cannot_stand', 'at_odds_with', 'blames', 'is_blamed_by', 'rival_of', 'sides_against', 'must_work_beside', 'awkward_with', 'disapproves_of', 'envies', 'was_let_down_by', 'was_wronged_by', 'presses', 'is_pressed_by', 'is_owed_by'}
APART = {'fell_out_with', 'cannot_stand', 'at_odds_with', 'blames'}

KNOW = re.compile(r"\b(?:do|did|d'you) (?:you )?know\b|\bwho(?:'s| is| was)\b|\bto you\b|how do you know|are you (?:related|friends|married) (?:to|with)|know (?:a |an )?(?:man|woman|somebody|someone) called"
                  r"|아세요|알아요|알아\?|아시나요|아십니까|아시는|아는 사(?:이|람)|누구(?:예요|세요|야|죠|인가요)|누군(?:데|지)|(?:무슨|어떤) (?:사이|관계|사람|분)|친하(?:세요|신가|게)|친해요", re.I)
THINK = re.compile(r"think of\b|what(?:'s| is) .+ like\b|do you (?:like|trust|get on with|get along with)\b|어때요|어떤 (?:사람|분)|어떻게 생각|믿을 ?만|좋아하세요|사이(?:가|는)? ?(?:좋|안 좋|어때)", re.I)
TELL = re.compile(r"\b(?:tell|remind)\s+(?!me\b|us\b)|\bsay (?:hello|hi|sorry|thank you|thanks|goodbye) to\b|\bgive .{2,40} (?:my (?:regards|love|best)|a message)|\bpass .{2,40} on to\b|\blet .{2,40} know\b|전해 ?(?:주|달|줘)|안부|(?:한테|에게|께) ?(?:말|얘기|말씀) ?(?:좀 )?(?:해|전해) ?(?:주|줘)", re.I)
MESSAGE = [('sorry', r'sorry|apolog|미안|죄송|사과'), ('thanks', r'thank|grateful|고마|고맙|감사'), ('come', r'\bmeet|\bcome\b|\bsee (?:me|her)|look(?:ing)? for|만나|보자|찾아|들르|오라'), ('hello', r'hello|\bhi\b|regards|love|안부|인사')]
MESSAGE = [(k, re.compile(v, re.I)) for k, v in MESSAGE]

# Words a model may use for a relation, and what must stand in the facts for them: (relations, sex of the other).
_W = {'married_to partner_of widow_of|f': 'wife|아내|집사람|와이프', 'married_to partner_of widow_of|m': 'husband|남편|바깥양반|신랑', 'parent_of step_parent_of|f': 'daughter|stepdaughter|girl|딸|딸아이', 'parent_of step_parent_of|m': 'son|stepson|boy|아들',
      'child_of step_child_of|f': 'mother|mum|mam|stepmother|어머니|엄마|새엄마|새어머니', 'child_of step_child_of|m': 'father|dad|stepfather|아버지|아빠|새아빠|새아버지', 'sibling_of half_sibling_of|f': 'sister|half-sister|누나|언니|여동생', 'sibling_of half_sibling_of|m': 'brother|half-brother|형|오빠|남동생',
      'sibling_of half_sibling_of|': '동생', 'grandchild_of|f': 'gran|nan|grandmother|grandma|할머니', 'grandchild_of|m': 'grandad|grandfather|grandpa|할아버지', 'grandparent_of|f': 'granddaughter|손녀', 'grandparent_of|m': 'grandson|손자', 'grandparent_of|': '손주',
      'nephew_of|f': 'aunt|auntie|이모|고모|숙모', 'nephew_of|m': 'uncle|삼촌|외삼촌', 'uncle_of|f': 'niece|조카딸', 'uncle_of|m': 'nephew', 'uncle_of|': '조카', 'cousin_of|': 'cousin|사촌', 'child_in_law_of|f': 'mother-in-law|시어머니|장모님|장모', 'child_in_law_of|m': 'father-in-law|시아버지|장인|장인어른',
      'parent_in_law_of|f': 'daughter-in-law|며느리', 'parent_in_law_of|m': 'son-in-law|사위', 'ex_of|f': 'ex-wife|전처|전부인', 'ex_of|m': 'ex-husband|전남편', 'works_under apprentice_of|': 'boss|gaffer|manager|foreman|사장님|상사', 'lodges_with|': 'landlord|landlady|집주인', 'landlord_of|': 'lodger|하숙인|하숙생',
      'courting engaged_to|f': 'girlfriend|fiancée|fiancee|여자 친구|약혼녀', 'courting engaged_to|m': 'boyfriend|fiancé|fiance|남자 친구|약혼자', 'next_door_to|': 'neighbour|neighbor|이웃', 'best_friend_of has_for_best_friend|': 'best friend|단짝',
      'pupil_of taught_by|': 'teacher|선생님', 'friend_of best_friend_of has_for_best_friend school_with clubmate_of colleague_of countryman_of served_with next_door_to shared_rooms_with courting|': 'friend|mate|pal|친구'}
CLAIM = {w: (tuple(key.split('|')[0].split()), key.split('|')[1]) for key, row in _W.items() for w in row.split('|')}
_ALL = '|'.join(sorted((re.escape(w) for w in CLAIM), key=len, reverse=True))
_EN = '|'.join(sorted((re.escape(w) for w in CLAIM if w.isascii() or 'é' in w), key=len, reverse=True))
_KO = '|'.join(sorted((re.escape(w) for w in CLAIM if not w.isascii() and 'é' not in w), key=len, reverse=True))
MY = re.compile(rf"\b[Mm]y (?:late |old |own |poor |eldest |youngest |big |little |older |younger |best )?({_EN})(?![\w-])(?:,? ([A-Z][a-z]+(?:-[a-z]+)?))?")
IS_MY = re.compile(rf"\b([A-Z][a-z]+)(?:'s| is| was) my (?:late |old |own |eldest |youngest |big |little |older |younger |best )?({_EN})(?![\w-])")
THEIR = re.compile(rf"\b([A-Z][a-z]+)'s (?:late |old |eldest |youngest |big |little |older |younger )?({_EN})(?![\w-])")
MINE = re.compile(rf"(?<![가-힣])(?:제|저희|우리|내|울) (?:큰|작은|막내|돌아가신 )?({_KO})(?!(?!이에|이라|이고|이었|입니|이죠|인데|이야|이지|한테|이랑|에게|하고|께서)[가-힣]{{2}})(?: ([가-힣]{{2,5}}?)(?=(?:이|가|은|는|을|를|한테|이랑|랑|도|네|하고)?[\s.,?!]|$))?")
IS_MINE = re.compile(rf"([가-힣]{{2,5}}?)(?:은|는|이|가) (?:제|저희|우리|내) ({_KO})(?!(?!이에|이라|이고|이었|입니|이죠|인데|이야|이지|한테|이랑|에게|하고|께서)[가-힣]{{2}})")
SKIP = {'Lara', 'Croft', 'God', 'Christ', 'That', 'This', 'It', 'He', 'She', 'What', 'There', 'Who', 'Here'}


def F_age(p, folk):
    return folk.age(p)


class Step(NamedTuple):
    """Somebody between him and the one asked about: a holds rel to b."""
    a: int
    rel: str
    b: int


HOLDS = ('n', 'P', 'of', 'close', 'warm', 'gone', 'over', 'age', 'called')
KEEP = ('k', 'tr', 'tie', 'st', 'vis', 'sex', 'b', 'side', 'kin', 'hob', 'money')      # of a person; the diaries stay in the file


def reckon(path):
    """The relations of a whole town in plain dicts and lists: what a talk needs of relations.Web."""
    web = R.Web(sheets.Folk(path))
    web.P = [{a: p[a] for a in KEEP if a in p} for p in web.P]
    web.gone = [dict(g) for g in web.gone]
    web.called = {}
    for k in range(web.n):
        g, s, gk, sk, *_ = web.F.bare(k)
        for name in {sheets.whole(g, s, gk, sk, False).casefold(), sheets.whole(g, s, gk, sk, True)}:
            web.called.setdefault(name, []).append(k)
    return {a: getattr(web, a) for a in HOLDS}


def from_child(path):
    """The same from relations_child.py; None if no process can be started, and then it is done here."""
    if getattr(sys, 'frozen', False) or not sys.executable:
        return None
    child = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'relations_child.py')
    try:
        r = subprocess.run([sys.executable, '-B', '-I', child, os.path.abspath(path)], stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, timeout=120,
                           creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
        got = marshal.loads(r.stdout) if r.returncode == 0 else None
    except (OSError, subprocess.SubprocessError, ValueError, EOFError, TypeError):
        return None
    return got if isinstance(got, dict) and set(got) == set(HOLDS) else None


class Ties:
    def __init__(self, prepared):
        self.prepared, self.city, self.folk = prepared, prepared.city, prepared.folk
        self.minds, self.store, self.voice = prepared.minds, prepared.store, prepared.voice
        self.earshot = []                                   # those who stand near, as the game sent them
        self.keep = {}
        prepared.ties = self.voice.ties = self

    # ------------------------------------------------------------------------------------------------ the web
    @property
    def web(self):
        """relations.Web, once load() is through; until then nothing here answers."""
        return getattr(self.folk, 'web', None)

    def load(self):
        """Some seconds, in a process of its own where one can be started, so that it may run beside the talk."""
        if self.web is None:
            got = from_child(self.folk.path) or reckon(self.folk.path)
            web = R.Web.__new__(R.Web)
            web.by = {}                                     # only the rules needed the index
            for name, value in got.items():
                setattr(web, name, value)
            web.F = self.folk                               # the endings of matters as they stand here
            self.folk.web = web
        return self.web

    def day(self, minute):
        return self.city.when(minute)[0]

    def facts(self, k, minute):
        """web.facts, without what has come out since."""
        key = k, self.day(minute), len(self.store.out)
        if key not in self.keep:
            if len(self.keep) > 400:
                self.keep.clear()
            out = {(q[0], q[1]) for q in self.store.out}    # (whose matter, who has been told)
            rows = []
            for f in self.web.facts(k, key[1]) if self.web and 0 <= k < self.folk.n else ():
                if f.because and f.because[0] == 'matter' and ((k, f.to) in out and f.rel == 'hides_from' or (f.to, k) in out and f.rel == 'is_kept_in_the_dark_by'):
                    continue
                rows.append(f)
            self.keep[key] = rows
        return self.keep[key]

    def what(self, a, b, minute):
        """What a is to b as a would list it: the telling ones first, friend_of only if there is nothing nearer."""
        rows = [f for f in self.facts(a, minute) if f.to == b and not self.unseen(f)]
        near_ = [f for f in rows if f.rel not in QUIET]
        return near_+[f for f in rows if f.rel == 'friend_of' and not any(R.REL[q.rel].family in ('kin', 'affection') for q in near_)]

    @staticmethod
    def unseen(f):
        """What only the other side of it knows: that somebody cannot stand him, or keeps something from him."""
        return f.knows == 'one' and R.REL[f.rel].id > R.REL[R.REL[f.rel].inverse].id

    def mark(self, p, f, trust):
        """What he does with a fact of his own before Lara."""
        if f.rel in BAD:                                    # nobody speaks ill of anybody to a stranger
            return SAY if trust >= 56 or self.minds.courtesy(p) < 45 else HINT if f.knows != 'one' or trust >= 48 else HIDE
        if f.knows == 'all':
            return SAY
        if f.knows == 'circle':
            return SAY if trust >= 28-(p['tr'][TAL]-50)*.25 else HINT
        if f.knows == 'two':
            return SAY if trust >= 58 else HINT if trust >= 42 else HIDE
        return SAY if trust >= 76 else HINT if trust >= 58 else HIDE

    def path(self, a, b, minute):
        """[Step] from a to b over at most two others, each step such as a could know of; [] if there is none."""
        mine = {}
        for f in self.facts(a, minute):
            if isinstance(f.to, int) and f.rel not in QUIET-{'friend_of'} and f.knows != 'one' and self.third(f.rel, f.to, 'en'):
                mine.setdefault(f.to, f.rel)
        if b in mine:
            return [Step(a, mine[b], b)]
        his = {}
        for f in self.facts(b, minute):
            back = R.REL[f.rel].inverse
            if isinstance(f.to, int) and f.rel not in QUIET-{'friend_of'} and f.knows in ('all', 'circle') and self.third(back, b, 'en') and (f.rel != 'friend_of' or self.web.friend(f.to, b)):
                his.setdefault(f.to, back)
        weigh = lambda *r: sum(R.REL[q].id for q in r)
        two = [(weigh(mine[x], his[x]), x) for x in mine if x in his and x != a]
        if any(mine[x] in ('married_to', 'partner_of') and his[x] == 'next_door_to' for _, x in two):
            return [Step(a, 'next_door_to', b)]             # my wife's neighbour is mine
        if two:
            x = min(two)[1]
            return [Step(a, mine[x], x), Step(x, his[x], b)]
        best = None
        for y in his:
            for f in self.facts(y, minute):
                back = R.REL[f.rel].inverse
                if f.to in mine and f.to != a and f.rel not in QUIET-{'friend_of'} and f.knows in ('all', 'circle') and self.third(back, y, 'en') and (f.rel != 'friend_of' or self.web.friend(f.to, y)):
                    v = weigh(mine[f.to], back, his[y])
                    if best is None or v < best[0]:
                        best = v, f.to, back, y
        return [Step(a, mine[best[1]], best[1]), Step(best[1], best[2], best[3]), Step(best[3], his[best[3]], b)] if best else []

    # ------------------------------------------------------------------------------------------------ in words
    def word(self, rel, to, lang, holder=None):
        """'my daughter', '제 딸': what `to` is to the one who holds the fact."""
        sex, born = (self.folk.bare(to)[4], self.folk.bare(to)[5]) if isinstance(to, (int, str)) else (to[3], to[4])
        if ONCE.get(rel):
            return ONCE[rel][lang == 'ko']
        if lang == 'ko' and R.REL[rel].family == 'kin' and isinstance(holder, int) and isinstance(to, (int, str)) and rel != 'widow_of':
            w = kin_ko.word(self.web, holder, to, rel)      # by sex, age and side of the family
            if w:
                return {'우리 어머니': '우리 엄마', '우리 아버지': '우리 아빠'}.get(w, w) if self.folk.age(self.folk[holder]) < 16 else w
        w = R.REL[rel].words[lang][sex == 'm']
        if lang == 'ko' and isinstance(holder, int) and self.folk.age(self.folk[holder]) < 16:
            w = {'제 어머니': '우리 엄마', '제 아버지': '우리 아빠', '제 할머니': '우리 할머니', '제 할아버지': '우리 할아버지', '제 이모': '우리 이모', '제 삼촌': '우리 삼촌'}.get(w, w)
        return w

    def third(self, rel, to, lang, holder=None):
        """'daughter', '딸': the same of somebody else's; '' where it cannot be said so."""
        if rel in THIRD:
            return THIRD[rel][2 if lang == 'ko' else (self.folk.bare(to)[4] if isinstance(to, (int, str)) else to[3]) == 'm']
        w = self.word(rel, to, lang, holder)
        if rel == 'friend_of' and lang == 'en':
            return 'friend'
        for cut in ('my ',) if lang == 'en' else ('제 ', '우리 ', '저희 '):
            if w.startswith(cut):
                return w[len(cut):]
        return w if lang == 'ko' and R.REL[rel].family == 'kin' and ' ' not in w else ''

    def chain(self, p, steps, lang):
        """'my neighbour Ann's daughter'; the last step says what the one asked about is."""
        x = self.folk.called(p, steps[0].b, lang, long=True)
        for s in steps[1:]:
            w = self.third(s.rel, s.b, lang, s.a)
            if lang == 'ko' and s.rel == 'has_for_best_friend':
                x += '[이랑]'
            x = f'{x} {w}' if lang == 'ko' else f"{x}'s {w}"
        return x

    def address(self, a, b, lang):
        """(how a calls b to his face, whether he speaks plainly): from what they are to each other and their ages."""
        F, p = self.folk, self.folk[a]
        f = next(iter(self.what(a, b, 0)), None)
        how, height = R.REL[f.rel].call if f else ('mister', 'high')
        older = F.bare(b)[5]-int(p['b'][:4])                # above nought: b is the younger
        child = 1997-int(p['b'][:4]) < 18
        low = height == 'low' or height == 'ages' and older >= -2 and not child or child and 1997-F.bare(b)[5] < 18
        if child and not (f and R.REL[f.rel].family == 'kin') and 1997-F.bare(b)[5] >= 18:
            how, low = 'mister', False
        if how == 'title' and f:
            return ({'works_under': 'boss', 'pupil_of': 'Sir' if F.bare(b)[4] == 'm' else 'Miss'}.get(f.rel, F.mister(b, lang)) if lang == 'en' else {'works_under': '사장님', 'pupil_of': '선생님'}.get(f.rel, F.mister(b, lang))), low
        if how == 'mister':
            return F.mister(b, lang, child), low and older > 25 and 1997-int(p['b'][:4]) > 60
        if lang == 'ko' and f and f.rel == 'married_to' and 1997-int(p['b'][:4]) >= 30:
            return '여보', True
        name = F.called(p, b, lang)
        if how == 'first' and F.rel(p, b) is None or f and f.rel in ('married_to', 'partner_of'):
            name = name if name.endswith(' 씨') or name.startswith(('Mr ', 'Mrs ', 'Miss ', 'Ms ')) else F.bare(b)[2 if lang == 'ko' else 0] or name
        return (re.sub(r'^my ', '', name) if lang == 'en' else name), low and not name.endswith(' 씨')

    # ------------------------------------------------------------------------------------------------ who is meant
    def whom(self, p, text, minute):
        """The one a question names: of his own circle, or anybody of the town by the full name. False: a name nobody has."""
        low, web = text.casefold(), self.web
        if web:                                             # a full name is that one and nobody else
            found = []
            for name in re.findall(r"(?=\b([a-z][a-z'-]+ [a-z][a-z'-]+)\b)", low):
                found += web.called.get(name, ())
            for run in re.findall(r'[가-힣]+(?: [가-힣]+)*', text):
                w = run.split(' ')
                for i in range(len(w)):
                    for name in (w[i], ' '.join(w[i:i+2]), ' '.join(w[i:i+3])):
                        found += web.called.get(name, ()) or web.called.get(re.sub(r'(?:이라는|라는|이랑|한테|에게|씨|[은는이가을를랑도와과께])$', '', name), ())
            found = [k for k in dict.fromkeys(found) if k != p['k']]
            if found:
                return min(found, key=lambda k: (len(self.path(p['k'], k, minute)) or 9, k)) if 1 < len(found) < 6 else found[0]
        got = self.city.whom(p, text)
        if got is not None and got is not False:
            return got
        word = next((m[1] for m in (re.search(rf"\byour (?:late |own )?({_EN})\b", text), re.search(rf"({_KO})(?:분|님)?(?:은|는|이|가|을|를|한테|께|이랑|랑|도|하고)", text)) if m), None)
        if word:
            refs = self.by_word(p, word, minute)
            if len(refs) == 1:
                return refs[0]
        return got

    def by_word(self, p, word, minute):
        """Those who are that to him: 'wife' -> [17]."""
        rels, sex = CLAIM[word]
        F, out = self.folk, []
        for f in self.facts(p['k'], minute):
            if f.rel in rels and (not sex or (F.bare(f.to)[4] if isinstance(f.to, (int, str)) else f.to[3]) == sex) and f.to not in out:
                out.append(f.to)
        return out

    # ------------------------------------------------------------------------------------------------ answers without a model
    def asked(self, p, minute, lang, text, Reply):
        """A Reply to a question about somebody, or None."""
        if self.web is None or len(text) > 140:
            return None
        tell = TELL.search(text)
        think = not tell and THINK.search(text)
        if not tell and not think and not KNOW.search(text):
            return None
        ref = self.whom(p, text, minute)
        if ref is None or ref is False or isinstance(ref, list):
            return None
        rest = [w for w in stems(text) if not any(w in str(z).casefold() or str(z).casefold() in w for z in self.folk.bare(ref)[:4] if z)]
        if not tell and len(rest) > 5:                      # more in it than that question: a model may have it
            return None
        self.city.last[p['k']] = dict(self.city.last.get(p['k']) or {}, who=ref)
        if tell:
            return self.message(p, minute, lang, text, ref, Reply)
        return self.opinion(p, minute, lang, ref, Reply) if think else self.relation(p, minute, lang, ref, Reply)

    def pieces(self, p, ref, lang):
        """{b}, {b.he} ... for a line about somebody."""
        F, v = self.folk, {'b': self.folk.called(p, ref, lang)}
        if lang == 'en':
            g = F.gendered(ref)
            v.update({'b.he': g['he'], 'b.his': g['his'], 'b.him': g['him'], 'b.He': g['he'].capitalize()})
        return v

    def put(self, p, text, lang, v):
        text = re.sub(r'\{([\w.]+)\}', lambda m: str(v.get(m[1], m[0])), text)
        return K.register(particles(K.levels_ko.subject(text)), p['vo'][0]) if lang == 'ko' else M.tidy(text)

    def relation(self, p, minute, lang, ref, Reply):
        """'Do you know X?' What X is to him, and one thing more if he may say it."""
        F, ko, k = self.folk, lang == 'ko', p['k']
        if ko:
            self.voice.level(p, minute)
        trust, v = self.minds.trust(p, minute), self.pieces(p, ref, lang)
        rows = [(f, self.mark(p, f, trust)) for f in self.what(k, ref, minute)] if isinstance(ref, int) else [(f, SAY) for f in self.facts(k, minute) if f.to == ref]
        first = next((f for f, m in rows if m == SAY), None)
        tags = self.prepared.tags(p, minute)
        if first is None and rows:                          # there is something, and he will not have it said
            return Reply(self.prepared.line(p, 'about_hush', minute, lang, tags, **{'b': v['b']}), 'plain', 'look_away', {'surprise': 1}, 0, source='common', id='r:hush')
        if first is None:
            steps = self.path(k, ref, minute) if isinstance(ref, int) else []
            if len(steps) == 2 and self.third(steps[1].rel, ref, lang):
                x = self.chain(p, steps, lang)
                line = f'{x}[이에요].' if ko else f"That's {x}."
                line = self.put(p, line, lang, v)+' '+self.prepared.line(p, 'about_far', minute, lang, tags)
            elif steps:
                line = self.prepared.line(p, 'about_ask', minute, lang, tags, x=F.called(p, steps[0].b, lang, long=True), him=F.gendered(steps[0].b)['him'])
            else:
                line = self.city.say(p, 'knows_not', minute, lang)
            return Reply(line, self.prepared.tone(p, tags), 'think' if steps else 'shrug', {}, 0, source='common', id='r:far' if steps else 'r:none')
        kin = R.REL[first.rel].family == 'kin'
        w = self.word(first.rel, ref, lang, k)
        line = f'{w}[이에요].' if ko else f"{F.gendered(ref)['he'].capitalize()}{' was' if first.rel == 'widow_of' else chr(39)+'s'} {w}."
        line = self.put(p, {'widow_of': f'{w}[이에요]. {self.dead(ref)}' if ko else line}.get(first.rel, line), lang, v)
        too = lambda f: self.prepared.line(p, 'is_too', minute, lang, {f.rel}, **v) or self.put(p, self.web.why(k, f, lang), lang, v)
        second = next((f for f, m in rows if f is not first and m == SAY and (R.REL[f.rel].family in ('matters', 'follows') or f.rel == 'cannot_stand') and too(f)), None)
        hint = next((f for f, m in rows if m == HINT and R.REL[f.rel].family in ('matters', 'follows') and f.rel not in QUIET), None)
        act, tone, feels, tells = 'yes', self.prepared.tone(p, tags), {}, 0
        if second:
            line += ' '+too(second)
            act, tells, feels = 'sigh' if second.rel in APART else '', 1, {'trust': 1}
        elif hint and W.draw(f'{k}{ref}{int(minute)//DAY}hint', 100) < 60:
            line += ' '+self.prepared.line(p, 'about_hint', minute, lang, tags)
            act = 'look_away'
        elif not kin and first.since:
            line += ' '+self.put(p, SINCE.get(first.rel, ("I've known {b.him} since {y}.", '{y}년부터 알고 지냈어요.'))[ko], lang, dict(v, y=first.since))
        elif isinstance(ref, int) and F.age(F[ref]) > 17 and F[ref].get('job') and not (R.REL[first.rel].family == 'work'):
            line += ' '+(self.put(p, self.voice.work(F[ref]), lang, v) if ko else f"{v['b.He']}'s {self.city.work_line(F[ref], 'en')}.")
        return Reply(line, 'warm' if kin and tone == 'plain' else tone, act, feels, tells, source='common', id='r:is')

    def dead(self, ref):
        y = self.folk.others[ref][6] if isinstance(ref, str) and ref in self.folk.others else None
        return f'{y}년에 먼저 갔어요.' if y else '먼저 갔어요.'

    def opinion(self, p, minute, lang, ref, Reply):
        """'What do you think of X?' The name of what he feels, as he would put it; the bad only to somebody he trusts, or if he cannot hold it."""
        ko, k = lang == 'ko', p['k']
        if ko:
            self.voice.level(p, minute)
        tags, v = self.prepared.tags(p, minute), self.pieces(p, ref, lang)
        if not isinstance(ref, int) or not any(f.to == ref for f in self.facts(k, minute)):
            return self.relation(p, minute, lang, ref, Reply)
        s = self.web.stance(k, ref, self.day(minute))
        q = R.named(s)
        bad = s.warmth < 0 or s.trust < -20 or s.envy >= 35 or s.fear >= 35
        free = self.minds.trust(p, minute) >= 58 or self.minds.courtesy(p) < 45
        if q is None or self.folk.age(p) < 14 and bad or bad and not free:
            return Reply(self.prepared.line(p, 'opinion_shy' if bad else 'opinion_even', minute, lang, tags, b=v['b']), 'plain', 'look_away' if bad else 'shrug', {}, 0, source='common', id='r:shy')
        rel = next(iter(self.what(k, ref, minute)), None)
        kin = bool(rel) and R.REL[rel.rel].family == 'kin'
        mine = bool(rel) and (rel.rel in ('parent_of', 'grandparent_of') or rel.rel == 'sibling_of' and self.folk.bare(ref)[5] > int(p['b'][:4]))
        if mine:
            v['b'] = ('우리 ' if ko else 'our ')+v['b']
        said = (mine and K.NAMED.get(q[1][0]+' mine') or F_age(p, self.folk) < 13 and K.NAMED.get(q[1][0]+' child') or kin and K.NAMED.get(q[1][0]+' kin') or K.NAMED.get(q[1][0])) if ko else None
        if ko and rel and (rel.rel in ('child_of', 'grandchild_of', 'child_in_law_of', 'step_child_of', 'nephew_of') or R.REL[rel.rel].call[0] in ('mister', 'title')):
            said = (said or '').replace('사람이에요', '분이에요') or None
        line = self.put(p, said or q[2][ko], lang, v)
        which = [n.rstrip('-') for n, _ in q[0]]
        tone = 'cross' if s.warmth < -30 else 'nervous' if 'fear' in which else 'low' if 'envy' in which else 'warm' if s.warmth >= 40 else 'dry'
        return Reply(line, tone, 'look_away' if bad else 'yes', {'trust': 1} if bad else {'fondness': 1}, 2 if bad else 1, source='common', id='r:think')

    def message(self, p, minute, lang, text, ref, Reply):
        """'Tell X ...': he says when he sees him; of her words only what kind they were is kept."""
        ko, k = lang == 'ko', p['k']
        if ko:
            self.voice.level(p, minute)
        tags, v = self.prepared.tags(p, minute), self.pieces(p, ref, lang)
        rows = self.what(k, ref, minute) if isinstance(ref, int) else []
        steps = self.path(k, ref, minute) if isinstance(ref, int) and not rows else []
        if not rows:
            line = self.prepared.line(p, 'about_ask', minute, lang, tags, x=self.folk.called(p, steps[0].b, lang, long=True), him=self.folk.gendered(steps[0].b)['him']) if steps else self.city.say(p, 'knows_not', minute, lang)
            return Reply(line, 'plain', 'shrug', {}, 0, source='common', id='r:tell_no')
        if any(f.rel in ('fell_out_with', 'cannot_stand') for f in rows):
            return Reply(self.prepared.line(p, 'tell_no', minute, lang, tags, b=v['b']), 'plain', 'look_away', {'anger': 1}, 1, source='common', id='r:tell_no')
        rel = {f.rel for f in rows}
        home = ref in p['hh'] or 'lives_with' in rel
        work = not home and rel & {'colleague_of', 'boss_of', 'works_under', 'master_of', 'apprentice_of'}
        how = 'home' if home else 'work' if work else 'next' if 'next_door_to' in rel else 'school' if rel & {'pupil_of', 'teacher_of'} or 'school_with' in rel and self.folk.age(p) < 18 else 'seen'
        what = next((n for n, rx in MESSAGE if rx.search(text)), 'other')
        due = {'home': (int(minute)//DAY)*DAY+19*60, 'work': (int(minute)//DAY+1)*DAY+12*60, 'school': (int(minute)//DAY+1)*DAY+10*60, 'next': minute+DAY//2}.get(how, minute+DAY*(1+W.draw(f'{k}{ref}{int(minute)//DAY}due', 3)))
        due = int(max(due, minute+60))
        forgets = W.draw(f'{k}{ref}{int(minute)//DAY}forgets', 100) < 14-(p['tr'][NEAT]-50)*.3
        if not forgets:
            self.store.of(ref)['w']['msg'] = [k, what, due]
        line = self.prepared.line(p, 'tell_yes', minute, lang, tags | {'to_'+how}, b=v['b'])
        promise = dict(by='me', what='tell', due=due, till=due+DAY, word='soon')
        return Reply(line, 'warm' if 'war+' in tags else 'plain', 'yes', {'trust': 1}, 0, promise, source='common', id='r:tell')

    def word_from(self, k, minute):
        """(who, what kind) of a message of hers that has reached him and that he has not spoken of; None."""
        q = self.store.more.get(k, {}).get('w', {}).get('msg')
        return (q[0], q[1]) if q and minute >= q[2] else None

    # ------------------------------------------------------------------------------------------------ what is kept from him
    def gives_away(self, p, minute, lang, text):
        """(whose secret, number of the matter) if she says to him what the other keeps from him and has told her; else None."""
        if self.web is None or len(stems(text)) < 2:
            return None
        k = p['k']
        for f in self.facts(k, minute):
            if f.rel != 'is_kept_in_the_dark_by' or not f.because or f.because[0] != 'matter' or f.to not in self.store.more:
                continue
            a, mid = self.folk[f.to], f.because[1]
            m = self.folk.matters[mid]
            told = {z.split('@')[0].rpartition(':')[2] for z in self.prepared.known(f.to) if z.startswith(f'm:{m["k"]}:') and '+' not in z}
            if not told or not self.named_in(p, f.to, text, minute):
                continue
            words, topic = set(), set()
            for l in ('en', 'ko'):
                c = next((c for c in self.folk.cares(a, l, self.day(minute)) if c.get('matter') == mid), None)
                for n, r in (('open', 'o'), ('stake', 's'), ('decide', 'd'), ('close', 'c'), ('trust', 't')):
                    if c and r in told and n in c:
                        words |= stems(c[n])
                topic |= stems(self.prepared.about('m:'+m['k'], l, a))
            hers = {w for w in stems(text) if w[0] != '씨' and not any(w in str(z).casefold() for z in self.folk.bare(f.to)[:4])}
            like = lambda w, z: w == z or len(w) > 3 and len(z) > 3 and w[:4] == z[:4] or not w.isascii() and w[:2] == z[:2]
            hit = [w for w in hers if any(like(w, z) for z in words | topic)]
            if hit and (len(hit) >= .3*len(hers) or any(like(w, z) for w in hit for z in topic)):
                return f.to, mid
        return None

    def named_in(self, p, ref, text, minute):
        g, s, gk, sk, *_ = self.folk.bare(ref)
        if re.search(rf'\b{re.escape(g)}\b', text, re.I) or gk and gk in text or sk and sk in text:
            return True
        return any(re.search(rf'\b(?:your|제|그쪽) (?:late |own )?{re.escape(w)}\b' if w.isascii() else re.escape(w)+r'(?:분|님)?(?:은|는|이|가|을|를|한테|께|이랑|랑|도|하고)', text, re.I) and ref in self.by_word(p, w, minute) for w in CLAIM)

    # ------------------------------------------------------------------------------------------------ Lara
    def fame(self, p):
        """How much of her he has seen before he sees her: 0 to 1. Television, the paper, books, the games of the young, his hours at home."""
        h, age = set(p['hob']), self.folk.age(p)
        if age < 4:
            return 0.
        e = .22+.48*('television' in h)+.14*(p['st'] in ('retired', 'home', 'idle'))+.12*('books' in h)+.1*('cinema_goer' in h)+.16*('games' in h)+.1*(age < 20)+W.draw(f'{p["k"]}fame', 100)/1000
        return max(0., min(1., e*(.55 if p.get('vis') else 1)))

    def lara(self, p, minute):
        """relations.Feel of him for Lara: what the picture makes with his temper, and what she has done since."""
        b = self.minds.bond(p, minute)
        if b.admiration is not None:                        # the game has reckoned it, deeds and all
            return R.Feel(b.liking, b.admiration, b.envy, b.trust, max(0, b.fear), b.wariness, max(0, b.respect), max(0, b.debt))
        t, e, age = p['tr'], self.fame(p), self.folk.age(p)
        r = lambda n: W.draw(f'{p["k"]}lara{n}', 1000)/1000-.5
        part = lambda v: 100*e*max(0., min(1., v))
        clip = R.clip
        admiration = part(.42+.0055*(t[COU]-50)+.0035*(t[WAR]-50)-.004*(t[PRI]-50)+.2*(age < 20)+.24*r('a'))+b.respect*.5
        envy = part(.08+.011*(t[PRI]-50)-.006*(t[WAR]-50)+.05*(2-p['money'])+.22*max(0., 1-abs(age-29)/30)+.2*r('e')) if age > 13 else 0
        return R.Feel(clip(part(.1+.006*(t[WAR]-50)+.15*(age < 16)+.12*r('w'))+b.liking), clip(admiration, 0), clip(envy, 0), clip(.3*part(.5+.01*(t[TRU]-50))+b.trust), clip(b.fear, 0),
                      clip(8+.35*(50-t[TRU])+.25*(t[WOR]-50)-.4*b.trust+.2*b.fear, 0), clip(8+b.respect, 0), clip(b.debt, 0))

    def felt(self, p, minute):
        """[(feeling, how much he feels, how much of it shows)] for Lara, the strongest first."""
        v, own = self.lara(p, minute), self.own(p, minute)
        rows = [('hatred', -v.warmth) if v.warmth < 0 else ('warmth', v.warmth), ('admiration', v.admiration), ('envy', v.envy), ('fear', v.fear), ('wariness', v.wariness)]
        return sorted(((n, a, self.minds.shown(p, n, a, minute, own)) for n, a in rows if a > 0), key=lambda q: -q[1])

    def own(self, p, minute):
        """0 to 1: how far she is one before whom he need not hold back. Trust makes it, and nothing else."""
        return max(0., min(1., (self.minds.trust(p, minute)-50)/30))

    def towards(self, p, minute):
        """Tags of what he feels for her, for the first words. Mostly it is held: fan_held, envy_held, fear_held, hate_held;
        only what is plain to see, past his manners, is fan, envious, afraid, awe, betrayed, hates."""
        if self.web is None:
            return set()
        v, t, seen = self.lara(p, minute), set(), {n: s for n, _, s in self.felt(p, minute)}
        plain = lambda n: seen.get(n, 0) >= PLAIN
        face = self.her.get(p['k'], (0,))[0]              # the game says whether he would know her; without it a guess
        if face == 3 or not face and (self.minds.bond(p, minute).fame or self.fame(p)) >= .5:
            t.add('tv')
        if v.warmth <= -45:
            t.add('hates' if plain('hatred') else 'hate_held')
        elif v.warmth <= -18 and v.admiration >= 25:
            t |= {'betrayed'} if plain('hatred') else {'hate_held', 'still_talks'}
        elif v.fear >= 28 and v.admiration >= 28:
            t.add('awe' if plain('fear') else 'fear_held')
        elif v.fear >= 28:
            t.add('afraid' if plain('fear') else 'fear_held')
        elif v.envy >= 30 and v.envy > v.admiration*.8:
            t.add('envious' if plain('envy') else 'envy_held')
        elif v.admiration >= 36:
            t.add('fan' if plain('admiration') else 'fan_held')
        if face in (1, 2) and self.store.get(p['k'], minute) is None:
            t -= {'fan', 'fan_held', 'envious', 'envy_held'}       # nobody envies a stranger with a plait
        return t

    SIGNS = {'anger': 'a shorter answer, an eye to the clock, still polite', 'hatred': 'a shorter answer, an eye to the clock, still polite', 'fear': 'half a step back, and very polite', 'envy': 'you are more polite than you need be', 'sorrow': 'a slower answer, a smile that does not last',
             'shame': 'your eyes go elsewhere', 'admiration': 'one look too many, and nothing said', 'wariness': 'polite, and you give little away'}

    def shows(self, p, minute, s):
        """What may be seen of the strongest thing he feels, in words for an actor; '' if he feels nothing much."""
        own = self.own(p, minute)
        rows = [(n, s[n], self.minds.shown(p, n, s[n], minute, own)) for n in ('anger', 'fear', 'sorrow', 'shame')]
        if self.web is not None:
            rows += [q for q in self.felt(p, minute) if q[0] in self.SIGNS]
        n, amount, seen = max(rows, key=lambda q: q[1]*(.8 if q[0] == 'wariness' else 1))
        if amount < 28:
            return ''
        if seen >= PLAIN:
            return f'the {n}, plainly, in decent words' if seen < BESIDE else f'the {n}: it is out before you can stop it'
        return self.SIGNS[n] if seen >= SIGN else 'nothing of it: even and polite'

    def two(self, p, minute):
        """[(gauge, amount)] the two strongest of what he feels for her that are worth showing."""
        v = self.lara(p, minute)
        rows = [(n, a) for n, a in zip(R.GAUGES, v) if n not in ('respect', 'debt', 'trust') and (abs(a) >= 30 if n != 'wariness' else a >= 42)]
        return sorted(rows, key=lambda q: -abs(q[1])*(.8 if q[0] == 'wariness' else 1))[:2]

    # ------------------------------------------------------------------------------------------------ for a request
    def block(self, p, minute, lang, text, room=ROOM):
        """The lines of a request about people: what he feels for Lara, those within earshot, the one she asks about."""
        if self.web is None:
            return []
        F, k, trust = self.folk, p['k'], self.minds.trust(p, minute)
        out, left = [], FACTS
        v = self.lara(p, minute)
        two = self.two(p, minute)
        if two:
            q = R.named(v)
            out.append('TOWARDS HER you feel '+', '.join(f'{n} {a}' for n, a in two)+(f': {q[1][0]}'.replace('{b.him}', 'her') if q else '')+('; you know her face from television' if self.fame(p) >= .5 and self.store.get(k, minute) is None else ''))
            left -= 1

        def name(ref):
            g = re.sub(r'^my ', '', F.called(p, ref, 'en'))
            if lang != 'ko':
                return g
            a, b = F.bare(ref)[2], F.called(p, ref, 'ko')
            return f'{g}={a}'+('' if a in b else f'/{b}')
        yours = lambda w: re.sub(r"\b(?:I was|I'm|I've|I'd|I|my|me|mine)\b", lambda m: {'I was': 'you were', "I'm": "you're", "I've": "you've", "I'd": "you'd", 'I': 'you', 'my': 'your', 'me': 'you', 'mine': 'yours'}[m[0]], w)

        def told(ref, most):
            rows = [(f, self.mark(p, f, trust)) for f in self.what(k, ref, minute)]
            keep = rows[:1]+[q for q in rows[1:] if R.REL[q[0].rel].family in ('matters', 'follows', 'affection')][:most-1]
            return [f'{yours(self.word(f.rel, ref, "en", k))} ({m})' for f, m in keep]
        ref = self.whom(p, text, minute) if text else None
        if isinstance(ref, int) and ref != k:
            rows = told(ref, 3)
            steps = [] if rows else self.path(k, ref, minute)
            if rows:
                s = R.named(self.web.stance(k, ref, self.day(minute)))
                out.append(f'ASKED ABOUT {name(ref)}: '+', '.join(rows)+(f'; you feel: {s[1][0]}' if s else ''))
                left -= len(rows)
            elif len(steps) == 2:
                out.append(f'ASKED ABOUT {name(ref)}: {self.chain(p, steps, "en")}; you hardly know {F.gendered(ref)["him"]}')
                left -= 2
            elif steps:
                out.append(f'ASKED ABOUT {name(ref)}: you do not know {F.gendered(ref)["him"]}; {F.called(p, steps[0].b, "en", long=True)} might')
                left -= 3
            else:
                out.append(f'ASKED ABOUT {name(ref)}: nobody you know')
        here = []
        for o in dict.fromkeys(self.earshot):
            if o in (k, ref) or left <= 0:
                continue
            rows = told(o, 2 if left > 1 else 1)
            if rows:
                here.append(f'{name(o)}, '+' and '.join(rows))
                left -= len(rows)
        if here:
            out.append('WITHIN EARSHOT '+'; '.join(here))
        while out and tokens('\n'.join(out)) > room:
            head, _, tail = out[-1].rpartition('; ')
            if head:
                out[-1] = head
            else:
                out.pop()
        return out

    # ------------------------------------------------------------------------------------------------ a model's line held against it
    def false(self, p, line, lang, minute):
        """What a line claims of a relation that is not so; '' if all of it stands."""
        if self.web is None:
            return ''
        F = self.folk

        def named(refs, name):
            return any(name in F.bare(r)[:4] or name == F.called(p, r, lang) for r in refs if isinstance(r, (int, str))) or any(name in map(str, r) for r in refs if isinstance(r, list))
        for m in (MY if lang == 'en' else MINE).finditer(line):
            word, name = m[1], m[2]
            refs = self.by_word(p, word, minute)+([] if CLAIM[word][0][0] not in ('child_of', 'married_to') else [f.to for f in self.facts(p['k'], minute) if f.rel in CLAIM[word][0] and self.sexed(f.to, CLAIM[word][1])])
            loose = word in ('friend', 'mate', 'pal', '친구', 'girl', 'boy', '선생님', 'teacher', 'boss', 'manager', 'foreman', '사장님', '상사', 'neighbour', 'neighbor', '이웃')
            if not refs and not loose and not self.listed(p, word, lang):
                return f'he has no {word}'
            if name and name not in SKIP and refs and not named(refs, name) and self.is_name(name):
                return f'{name} is not his {word}'
        for m in (IS_MY if lang == 'en' else IS_MINE).finditer(line):
            name, word = m[1], m[2]
            if name in SKIP or not self.is_name(name):
                continue
            refs = self.by_word(p, word, minute)
            if not named(refs, name):
                return f'{name} is not his {word}'
        for m in THEIR.finditer(line) if lang == 'en' else ():
            name, word = m[1], m[2]
            ref = next((r for r in [f.to for f in self.facts(p['k'], minute)] if isinstance(r, int) and name in F.bare(r)[:2]), None)
            if ref is not None and word not in ('friend', 'mate', 'pal', 'boy', 'girl') and not self.by_word(F[ref], word, minute) and not self.listed(F[ref], word, lang):
                return f'{name} has no {word}'
        return ''

    def sexed(self, ref, sex):
        return not sex or (self.folk.bare(ref)[4] if isinstance(ref, (int, str)) else ref[3]) == sex

    def listed(self, p, word, lang):
        """Does the diary speak of one, even if relations.py does not know him (somebody overseas, somebody long dead)?"""
        rels, sex = CLAIM[word]
        if any(R.KIN.get(q) in rels and self.sexed(ref, sex) for q, ref in p['kin']):
            return True
        text = ' '.join([self.folk.childhood(p, lang)]+[self.folk.event(p, q, lang) for q in p['ev']]+[str(c.get(n, '')) for c in self.folk.cares(p, lang, 87, whole=True) for n in ('open', 'stake', 'decide', 'close', 'trust')])
        return word in text

    def is_name(self, name):
        """Is it a name of somebody of the town, not just a word with a capital?"""
        if not hasattr(self.web, 'given'):
            self.web.given = {n for k in range(self.folk.n) for n in self.folk.bare(k)[:4] if n}
        return name in self.web.given
