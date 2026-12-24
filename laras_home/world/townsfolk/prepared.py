"""Answers that cost nothing: the three questions Lara is offered, what is said to them, and typed questions known again.

Every answer is made of the person's own lines (sheets.py, matters.txt), in his manner, as he stands to her and as he feels at
that minute; asked.txt has the questions for each matter and the advice she can give, common.txt first words and the rest.
A Card is one question; Reply is what comes back, in the shape a model answers in, so both go the same way afterwards.
"""
import re
from typing import NamedTuple

from . import korean as K, matters as M, sheets, small as S, words as W
from .city import ASK, NUM, SCHOOL, SMALL, TRUST, WORK, topic as topic_of
from .ko import particles
from .mind import PLAIN
from .recall import KO_DAY, day_word, near, stems, when_of

DAY = 1440


class Asked:
    """One matter of asked.txt."""
    def __init__(self, about):
        self.about, self.ask, self.advice = about, {}, []


class Advice(NamedTuple):
    ends: tuple
    words: tuple
    say: tuple                          # English, Korean
    moved: tuple


class Card(NamedTuple):
    id: str                             # m:claim:s@0   m:claim:+took   i:own0:o@0   c:work
    text: str                           # what Lara says
    topic: str = ''


HER_NAME = re.compile(r'\bcroft\b|크로프트', re.I)
HER_ASKED = re.compile(r"(?:know|heard of|who is|who's) .{0,14}\bcroft\b|크로프트.{0,12}(?:아세|알아|아십|들어 ?보|누구)", re.I)
ABOUT_ME = re.compile(r'\b(?:about|of|read) (?:me|my)\b|(?:제|내|저에 대한|저에 대해서?|나에 대한) ?(?:얘기|이야기|소문|모험|탐험|여행|책|뭐)', re.I)
HER_DEEDS = re.compile(r'heard|adventure|travel|tomb|book|done|들어|얘기|소문|모험|탐험|여행|책', re.I)
CAME = re.compile(r'brings? you|you come here|you doing here|come to (?:kingsmere|town)|어떻게 오|왜 오|뭐 하러 오', re.I)          # asked of somebody who does not live here
FROM_HERE = re.compile('고향|여기서 (?:태어|자라|나)|여기 (?:사람|토박이)|from here|born here|grow up here|grown up here', re.I)
NAME_PLEASE = re.compile('sign something|사인 하나')


class Reply(NamedTuple):
    line: str
    tone: str = 'plain'
    act: str = ''
    feels: dict = {}
    tells: int = 0
    promise: dict = None
    next: str = 'stay'
    keep: str = ''
    source: str = 'card'                # card, common, fact, cache, small, large, spent
    id: str = ''
    decided: str = ''                   # an ending, if this has settled it


def _read_asked():
    out, cur = {}, None
    for no, row in W._rows('asked.txt'):
        parts = re.split(r' \| ', row)
        where = f'asked {no}'
        if row.startswith('=='):
            cur = out[parts[0][2:].strip()] = Asked(W._two(parts[1], where))
        elif row.startswith('+'):
            cur.advice.append(Advice(tuple(parts[0][1:].split('/')), tuple(w.strip() for w in parts[1].split(',')), W._two(parts[2], where), W._two(parts[3], where)))
        else:
            cur.ask[parts[0]] = W._two(parts[1], where)
    return out


def _read_common():
    out, sec = {}, None
    for no, row in W._rows('common.txt'):
        if row.startswith('['):
            sec = out.setdefault(row[1:-1], [])
            continue
        cond, _, text = row.partition('|')
        sec.append((cond.split(),)+W._two(text, f'common {no}'))
    return out


ASKED, COMMON = _read_asked(), _read_common()
REACH = {'o': 'open', 's': 'stake', 'd': 'decide', 'c': 'close', 't': 'trust'}
# How the built-in answers of city.py are asked for.
CANON = {'name': ('What is your name?', '이름이 뭐예요?'), 'work': ('What do you do for a living?', '직업이 뭐예요?'), 'past': ('Where did you grow up?', '어디서 자랐어요?'),
         'family': ('Have you any family?', '가족은요?'), 'like': ('What do you like doing?', '취미가 뭐예요?'), 'heard': ('Heard any gossip?', '들은 소문 있어요?'),
         'today': ("What's on today?", '오늘 행사 있어요?'), 'doing': ('What are you doing?', '지금 뭐 하세요?'), 'lara': ('Do you remember me?', '저 기억하세요?'),
         'told': ('Who told you?', '누가 그래요?'), 'home': ('Where do you live?', '어디 사세요?'), 'bye': ('Goodbye.', '안녕히 가세요.')}
# More that people ask, and what of his record answers it: (section of common.txt, or a topic of city.ASK; the words).
MORE = [
    ('job_like', r"(?:like|enjoy|happy (?:in|with|at)) (?:your|the|that) (?:job|work|trade)|hard work|(?:일|직장|학교)[은이가]? ?(?:재밌|재미있|좋|힘들|할 만|마음에)|일하는 거 (?:좋|힘들)"),
    ('job_long', r"how long have you (?:worked|been (?:a|at|working|there|doing))|(?:일한|일하신|다닌|다니신|하신) ?(?:지|게)? ?(?:얼마나|오래|몇 년)"),
    ('home_long', r"how long have you lived|lived (?:here|there) long|(?:산|사신) ?(?:지|게) ?(?:얼마나|오래|몇 년)|오래 (?:사셨|살았|사신)"),
    ('family', r"how old (?:are|is) your (?:children|kids|son|daughter|boy|girl)s?|(?:are you|you) married|(?:애|아이|자녀)(?:들|분들)?[은이가]? ?(?:몇 살|있)|결혼하셨|결혼했"),
    ('like', r"(?:do|do you do) for fun|days? off|쉬는 날|주말엔 뭐|주말에 뭐|심심할 때"),
    ('pocket', r"in your (?:pockets?|bag|hand)|주머니|가방에 뭐|손에 든"),
    ('of_lara', r"(?:scared|afraid|frightened) of me|think of me|(?:제가|내가|절|저를) ?(?:무서|어때|어떻게 (?:생각|보))|저 어때"),
    ('fear', r"(?:scared|afraid|frightened) of\b|what (?:scares|frightens)|(?:제일|가장|뭐가|뭘)? ?무서(?:운 (?:게|거|것)|워하|우세)|겁나는 (?:게|거)"),
    ('want', r"(?:your|any) (?:dream|wish)|what do you want (?:most|from life)|if you could have|소원|꿈이 (?:뭐|있)|바라는 (?:게|거|것)|제일 갖고 싶"),
    ('regret', r"\bregrets?\b|do (?:it )?differently|후회"),
    ('proud', r"\bproud(?:est)? of|자랑(?:스러|할|거리)|뿌듯"),
    ('lara', r"who i am\b|heard (?:of|about|anything about) me\b|제가 누군지|(?:제|내) (?:얘기|소문|이름)"),
    ('doing', r"where are you (?:going|off|headed)|waiting for (?:someone|somebody|anyone)|누구 ?기다|기다리는 사람"),
    ('help', r"what are you going to do|what(?:'ll| will) you do|what happens now|어떻게 하(?:실|려|시려)|어쩌(?:실|시려|려)"),
    ('issue', r"^(?:is )?everything (?:ok|all right|okay)|^you look (?:worried|sad|tired|upset|cross|happy|pleased)|표정이|안색이|얼굴이 (?:안 좋|어두)|피곤해 보"),
    ('praise', r"you look (?:nice|lovely|good|smart|well)\b|\b(?:i like|nice|lovely|what a (?:nice|lovely|beautiful|smart)) (?:your )?(?:coat|hat|shoes|jacket|dress|scarf|tie|umbrella|dog|hair|bag|smile)|(?:외투|옷|모자|신발|구두|코트|목도리|가방|머리|우산|개)[가이은는]? ?(?:참 |정말 |진짜 )?(?:예쁘|예뻐|멋지|멋있|좋|귀엽|잘 어울)"),
]
MORE = [(k, re.compile(v, re.I)) for k, v in MORE]
ASKING = re.compile(r'\b(?:who|what|why|how|when|where|which)\b|누구|누가|뭐|뭘|무엇|무슨|왜|어떻게|언제|어디|어느|얼마', re.I)
ENDING = re.compile(r'^(?:하|으|이|있|되|돼|해|했|계|시|셨|드리|보|주)*(?:세요|셨어요|신가요|어요|아요|예요|이에요|해요|나요|네요|까요|죠|지요|습니까|거예요|었어요|았어요|은요|는요|도요|이요|요|어|아|지|냐|니|야)$')
LIGHT = {'team', 'broke_it', 'saving', 'lost_toy', 'move_up', 'nan', 'club_room', 'old_flame', 'night_class'}      # nobody's roof hangs on it
GAIN = {'o': dict(trust=1), 's': dict(trust=1), 'd': dict(trust=2), 'c': dict(trust=2, fondness=1), 't': dict(trust=2, fondness=1)}
MOOD_TONE = {'angry': 'cross', 'scared': 'nervous', 'tired': 'low', 'cheerful': 'merry'}
FILL = stems('please sorry excuse me sir madam then well tell know think here there now today really actually hello thanks usually these those also living something anything everything someone going '
             '혹시 실례 저기 그냥 정말 진짜 많이 조금 지금 요즘 오늘 여기 거기 선생님 아저씨 아주머니 말해 알려 주세요 궁금 어때 당신 그러면 아까 보통 원래 여기서 하나 있을까 싶어')


def night_does(store, k, minute):
    """What he meant to do about her when he last lay awake (night.py): 'seek', 'avoid', 'bring' on that day and the next, else ''."""
    do, _, day = str(store.more.get(k, {}).get('w', {}).get('do', '')).partition('.')
    return do if day and 0 <= minute-int(day) < 2*DAY else ''


class Prepared:
    def __init__(self, city, minds, store):
        self.city, self.folk, self.minds, self.store = city, city.folk, minds, store
        minds.about = self.about
        city.manners = minds.manners
        self.voice = city.spoken = K.Voice(city, minds, store)
        self.voice.about = self.about
        self.plain = {}
        self.ties = None                                    # relate.Ties
        self.scene_heard = lambda p, minute, lang: None      # overheard.py: what has gone round of a talk between two others
        self.offered = {}                   # citizen: the cards she can see
        self.her = {}
        self.small = S.Small(self)
        self.voice.trade = self.small.work
        self.talk = {}                      # citizen: the talk going on

    # ------------------------------------------------------------------------------------------------ the talk going on
    def going(self, k, minute):
        q = self.talk.get(k)
        if q is None or not 0 <= minute-q['at'] < 25:
            q = self.talk[k] = {'at': minute, 'since': minute, 'ids': [], 'mood': False, 'turns': 0, 'left': False, 'gain': 0}
            if len(self.talk) > 40:
                self.talk.pop(min(self.talk, key=lambda z: self.talk[z]['at']))
        return q

    def telling(self, k, minute):
        """Is he in the middle of something of his own, so that 'and then?' goes on with it?"""
        ids = self.going(k, minute)['ids']
        return bool(ids) and ids[-1][0] in 'mi'

    @staticmethod
    def leaves(p):
        """Is he gone tomorrow? Then nobody can come back to him."""
        return p.get('vis') in ('trip', 'coach', 'driver')

    def known(self, k):
        """The cards he has answered, ever: codes with the stage of the matter, so that a new stage can be asked about."""
        return self.store.of(k)['s'] if k in self.store.more else []

    def note(self, k, minute, id_):
        g = self.going(k, minute)
        g['at'] = minute
        g['ids'].append(id_)
        s = self.store.of(k)['s']
        if id_ in s:
            s.remove(id_)
        s.append(id_)
        del s[:-20]

    # ------------------------------------------------------------------------------------------------ one line out of many
    def tags(self, p, minute, weather='', state=None):
        """Everything common.txt can ask for."""
        s = state or self.minds.state(p, minute, weather)
        k = p['k']
        self.voice.level(p, minute)                         # how he speaks to her, before anything is said
        t = self.city.tags(p, minute, weather)-{'knows', 'rain'} | self.minds.tags(p, minute, s, weather)
        if p.get('vis'):
            t.add('visitor')
        b, trust = self.minds.bond(p, minute), self.minds.trust(p, minute)
        if trust >= TRUST['close']:
            t.add('friend')
        if b.liking >= 25:
            t.add('fond')
        if b.liking <= -18 or b.trust <= -20:
            t = t-{'friend'} | {'sour'}
        if b.fear >= 25:
            t.add('wary')
        if b.debt >= 15:
            t.add('owes')
        q = self.store.get(k, minute)
        if q is None:
            t.add('never')
        else:
            gone = q['gone']
            t.add('now' if gone < 20 else 'faded' if q['faded'] else 'today' if gone < 1200 else 'days')
        more = self.store.more.get(k, {})
        for z in more.get('p', ()):
            if z['by'] == 'her' and z['st'] == 'open' and z['due'] <= minute <= z['till']:
                t.add('due')
            elif z['by'] == 'her' and not z.get('said') and (z['st'] == 'broken' or z['st'] == 'open' and z['till'] < minute):
                t.add('broken')
        if any(m.kind == 'decided' and not m.told and minute-m.t > 300 for m in more.get('m', ())):
            t.add('moved')
        own = max(0., min(1., (trust-50)/30))
        for tag, feel, amount in (('cross', 'anger', max(46, s['anger'])), ('sour', 'anger', 20-1.4*min(0, b.liking)), ('wary', 'fear', b.fear), ('low', 'sorrow', max(44, s['sorrow'])), ('afraid', 'fear', s['fear'])):
            if tag in t and self.minds.shown(p, feel, amount, minute, own) < PLAIN:
                t = t-{tag} | {tag+'_held'}                 # felt, and not shown
        if self.ties:
            t |= self.ties.towards(p, minute)
            msg = self.ties.word_from(k, minute)
            if msg:
                t.add('msg_'+msg[1])
        if 'away' in more.get('w', {}):
            t.add('away')
        if q is None and any(n.lara and n.source for n in self.minds.news(p, minute)):
            t.add('news')
        do = night_does(self.store, k, minute)
        if do:
            t.add(do)
        c = self.care(p, 'en', minute)
        if c and q and c.get('stage'):
            mine = [i for i in self.known(k) if i.startswith(self.code(c)+':')]
            if mine and not any(i.endswith(f'@{c["stage"]}') for i in mine):
                t.add('news_matter')
        return t

    def line(self, p, sec, minute, lang, tags, **v):
        """The line of common.txt that fits best and was not just heard; in Korean spoken.txt's."""
        F, a = self.folk, self.folk.age(p)
        if lang == 'ko':
            text = self.voice.say(p, sec, minute, tags=tags, **v)
            if text is not None:
                return text
        some, i_ = [], 2 if lang == 'ko' else 1
        for i, q in enumerate(COMMON[sec]):
            if not W.holds(q[0], tags, {'a': a}) or any(v.get(z) in (None, '') for z in W.names(q[i_]) if z != 'call'):
                continue
            some.append((3.4*((sec, i) in self.city.lately)-1.1*sum(4 if c.startswith(W.FIRST) else 1 for c in q[0] if not c.startswith('!'))+1.2*W.draw(f'{p["k"]}{sec}{i}{int(minute)//30}', 1000)/1000, i))
        if not some:
            return ''
        i = min(some)[1]
        self.city.lately.append((sec, i))
        v = dict(v, call=F.calls[p['vo'][1]][i_-1])
        return self.finish(p, re.sub(r'\{([a-zA-Z_.]+)\}', lambda m: str(v[m[1]]), COMMON[sec][i][i_]), lang)

    @staticmethod
    def finish(p, text, lang):
        if lang == 'ko':
            return K.register(particles(K.levels_ko.subject(text)), p['vo'][0])
        text = re.sub(r', (?=[.?!])', '', text)
        return M.tidy(re.sub(r'(?<!\.)([.?!])\.(?!\.)', r'\1', re.sub(r'^, ', '', text)))

    # ------------------------------------------------------------------------------------------------ what is on his mind
    def cares(self, p, lang, minute):
        return self.folk.cares(p, lang, self.city.when(minute)[0])

    def care(self, p, lang, minute):
        rows = self.cares(p, lang, minute)
        return rows[0] if rows else None

    @staticmethod
    def code(c, i=0):
        return 'm:'+c['key'] if 'matter' in c else f'i:{c["key"]}{i if c["key"] == "own" else ""}'

    def matter(self, c):
        return self.folk.matters[c['matter']] if c and 'matter' in c else None

    def about(self, code, lang='en', p=None):
        """A topic in words: 'the claim'."""
        ko = lang == 'ko'
        if code.startswith('m:') and code[2:] in ASKED:
            text = K.MATTER.get(code[2:], {}).get('~') if ko else None
            text = text or ASKED[code[2:]].about[ko]
            row = next((r for r in p.get('mat', ()) if self.folk.matters[r[0]]['k'] == code[2:]), None) if p else None
            if row and row[1] != 'a':                       # somebody else's, seen from beside it
                who = self.name(p, self.folk.matters[row[0]]['p']['a'], ko)
                return who+' 일' if ko else 'the business with '+who
            if '{' not in text:
                return text
            text = self.hers(p, self.folk.matters[row[0]], text, lang) if row else '{'
            return re.sub(r'^(?:The|An?)\b', lambda z: z[0].lower(), text) if '{' not in text else '그 일' if ko else 'it'
        if code.startswith('i:'):
            return '그 일' if ko else 'what is on your mind'
        if code in S.ABOUT:
            return S.ABOUT[code][ko]
        if code in ('issue', 'help', 'more', ''):
            return '사는 얘기' if ko else 'how things are'
        if code == 'tip':
            return '하는 일' if ko else 'your trade'
        return re.sub('[을를]$', '', self.city.about(code, lang)) if ko else self.city.about(code, lang)

    def hers(self, p, m, text, lang):
        """A line of asked.txt in Lara's mouth: 'your wife', '제프리 씨'."""
        ko, F = lang == 'ko', self.folk
        v = {k: re.sub(r'\b(?:my|our)\b', 'your', str(w)) for k, w in M.values(F, p, m, lang, 'a', 'o').items()}

        def put(z):
            head, _, part = z[1].partition('.')
            ref = m['p'].get(head)
            if ref is None:
                return v[head] if head in v else z[0]
            if part:
                w = F.gendered(ref)[part.lower()]
                return w.capitalize() if part[0].isupper() else w
            return self.name(p, ref, ko)
        text = re.sub(r'\{([A-Za-z_0-9.]+)\}', put, text)
        return particles(text) if ko else M.tidy(text)

    def spoken(self, p, m, mark):
        """What Lara says about it in Korean; to a child in plain speech."""
        d = K.MATTER.get(m['k'], {})
        return (d.get(mark+'<') if self.folk.age(p) < 16 else None) or d.get(mark)

    def name(self, p, ref, ko):
        """How Lara speaks to him of somebody of his."""
        F = self.folk
        young = F.age(p) < (16 if ko else 18)
        if isinstance(ref, list):
            return {'mother': ('your mother', '어머님'), 'father': ('your father', '아버님')}.get(ref[5], (ref[1], ref[2]))[ko]
        g, _, gk, _, _, born = F.bare(ref)
        rel = (F.rel(p, ref) or '').replace('half_', '')
        words = {'mother': ('your mum' if young else 'your mother', '엄마' if young else '어머님'), 'father': ('your dad' if young else 'your father', '아빠' if young else '아버님'),
                 'mother_in_law': ('your mother-in-law', '시어머님' if p['sex'] == 'f' else '장모님'), 'father_in_law': ('your father-in-law', '시아버님' if p['sex'] == 'f' else '장인어른'),
                 'grandmother': ('your gran', '할머니'), 'grandfather': ('your grandad', '할아버지'), 'wife': ('your wife', '아내분'), 'husband': ('your husband', '남편분')}.get(rel)
        if words:
            return words[ko]
        if 1997-born < 18:
            return gk if ko else g
        if rel or not isinstance(ref, int) or any(t[1] == ref and (t[3] >= 40 or t[0] != 'next') for t in p['tie']):
            return gk+' 씨' if ko else g
        return F.mister(ref, 'ko' if ko else 'en')

    def steps(self, p, c, lang, i=0):
        """The cards about a care that he has an answer to, in the order one would ask them."""
        code, m, stage, ko = self.code(c, i), self.matter(c), c.get('stage', 0), lang == 'ko'
        out = []
        for r in 'osdct':
            if REACH[r] not in c:
                continue
            text = ''
            if r != 'o' and m and c['role'] == 'a' and not stage and r in ASKED[m['k']].ask:
                text = self.hers(p, m, ko and self.spoken(p, m, '?'+r) or ASKED[m['k']].ask[r][ko], lang)
            if r != 'o' and (not text or '{' in text):      # not a matter of his own, or it lacks somebody
                a, sec = self.folk.age(p), 'ask_b' if m and c['role'] != 'a' else 'ask_i'
                q = max((z for z in K.SAY[sec] if z[0][0] == r and W.holds(z[0][1:], set(), {'a': a})), key=lambda z: len(z[0]))[1] if ko else next(q for q in COMMON[sec] if q[0] == [r])[1]
                a = m['p'].get('a') if m else None
                q = q.replace('{a}', self.name(p, a, ko) if a is not None else '')
                text = particles(q) if ko else M.tidy(q)
            out.append(Card(f'{code}:{r}@{stage}', text, code))
        return out

    def choices(self, p, c, lang):
        """The advice she can give him about it: only while it is open, only what is his to choose and what the facts allow."""
        m = self.matter(c)
        if m is None or c['role'] != 'a' or c.get('stage', 0) or 'decide' not in c or str(self.store.more.get(p['k'], {}).get('w', {}).get(str(c['matter']), '')).startswith('done'):
            return []
        ko = lang == 'ko'
        return [Card(f'm:{m["k"]}:+{a.ends[0]}', self.hers(p, m, ko and self.spoken(p, m, '+'+a.ends[0]) or a.say[ko], lang), f'm:{m["k"]}') for a in self.ways(m)]

    def ways(self, m):
        """The advice of asked.txt that fits this matter: the ending has its facts, and so have her words and his."""
        return [a for a in ASKED[m['k']].advice if any(self.possible(m, e) for e in a.ends) and M.have(m, ' '.join(a.say+a.moved))]

    @staticmethod
    def possible(m, end):
        """Has every line of that ending the facts it needs?"""
        L = [q for q in M.LINE[m['k']] if q[2] == end and q[3] == 'o' and q[0] == 'a']
        at = {q[1] for q in L}
        return 1 in at and all(any(M.have(m, z[5]+z[6]) for z in L if z[1] == s) for s in at)

    # ------------------------------------------------------------------------------------------------ the three questions
    def suggest(self, p, minute, lang, weather='', state=None):
        """[Card, Card, Card]: about what is on his mind, about him, about the town or the two of them."""
        k, ko, tags = p['k'], lang == 'ko', self.tags(p, minute, weather, state)
        his = self.small.answers(k, minute, lang)           # he has asked her something: what she can say to that
        if his:
            self.offered[k] = his
            return his
        asked, now = set(self.known(k)), self.going(k, minute)['ids']
        seed, trust = f'{k}{len(now)}{int(minute)//DAY}', self.minds.trust(p, minute)
        out = self.asks(p, 'sorry', lang, tags)[:1] if 'broken' in tags and 'c:sorry' not in now else []
        for i, c in enumerate(self.cares(p, lang, minute)[:2]):
            code, stage, m = self.code(c, i), c.get('stage', 0), self.matter(c)
            steps = self.steps(p, c, lang, i)
            seen = {q.id for q in steps if q.id in asked}
            if not seen:
                if stage and m and c['role'] == 'a' and any(z.startswith(code+':') for z in asked):
                    out.append(Card(f'{code}:o@{stage}', self.hers(p, m, ko and self.spoken(p, m, '?n') or ASKED[m['k']].ask['n'][ko], lang), code))
                elif i == 0:
                    seen_ = {'cheerful': {'merry'}, 'angry': {'cross'}, 'scared': {'afraid', 'tense', 'low'}, 'tired': {'low', 'tense'}, 'wary': {'tense'}}.get(c.get('mood'), set())
                    out += [q._replace(id=f'{code}:o@{stage}', topic=code) for q in self.asks(p, 'issue', lang, tags-({'merry', 'cross', 'afraid', 'tense', 'low', 'tired'}-seen_))[:1]]
                break
            left = [q for q in steps if q.id not in asked and q.text and (q.id.rpartition(':')[2][0] != 't' or trust >= 40)]
            advice = [q for q in self.choices(p, c, lang) if q.id not in now] if any(z.rpartition(':')[2][0] == 'd' for z in seen) and trust >= 18 else []
            out += left[:1]+advice[:2 if not left else 1]
            if left or advice:
                break
        # The trade before the tricks of it.
        life = [w for w in ('work', 'tip', 'past', 'family', 'like') if f'c:{w}' not in now and not (w == 'like' and not self.folk.line(p, 'taste', lang) and not any(h in sheets.HOBBY for h in p['hob'])) and not (w == 'tip' and ('c:work' not in asked or not self.folk.tip(p, lang))) and not (w == 'work' and ('c:work' in asked or p['st'] == 'tot'))]
        fresh = [w for w in life if f'c:{w}' not in asked] or life
        town = [w for w in ('told', 'lara', 'promise', 'heard', 'today', 'doing') if f'c:{w}' not in now]
        drop = {'promise'} if self.leaves(p) or self.store.promises(k) or len(now) < 2 or trust < 20 else set()
        drop |= set() if now and now[-1] == 'c:heard' else {'told'}
        drop |= set() if {'days', 'faded'} & tags and not now else {'lara'}
        town = [w for w in town if w not in drop]
        if town and town[0] not in ('told', 'lara'):
            at = W.draw(seed+'town', len(town))
            town = town[at:]+town[:at]
        if 'promise' in town and trust >= 34 and len(now) > 2:
            town.remove('promise')
            town.insert(0, 'promise')
        at = W.draw(seed+'life', len(fresh)) if fresh else 0
        shown = self.going(k, minute).setdefault('shown', {})
        light = self.small.question(p, minute, lang, weather, tags) if W.draw(seed+'light', 100) < (62 if now else 34) else None
        for pool in (fresh[at:]+fresh[:at], ['light'] if light else town, town, fresh, town, life, [w for w in ('name', 'home', 'doing', 'today') if f'c:{w}' not in now], ['name'], ['bye']):
            for w in sorted(pool, key=lambda w: shown.get(w, 0) > 1):      # not the same one offered for ever
                q = [light] if w == 'light' and len(out) < 3 else self.asks(p, w, lang, tags | ({'heardnow'} if w == 'told' else set()))[:1] if len(out) < 3 else ()
                if q and all(q[0].id != z.id for z in out):
                    out += q
                    shown[w] = shown.get(w, 0)+1
                    break
        self.offered[k] = out[:3]
        return self.offered[k]

    def asks(self, p, what, lang, tags):
        """The question of [ask] for a topic, the most fitting first."""
        a = self.folk.age(p)
        rows = K.SAY['ask'] if lang == 'ko' else [(q[0], q[1]) for q in COMMON['ask']]
        some = [(-len(q[0]), W.draw(f'{p["k"]}{what}{i}', 97), i) for i, q in enumerate(rows) if q[0][0] == what and W.holds(q[0][1:], tags, {'a': a})]
        if lang == 'ko' and a < 16:                         # to a child she does not speak as to a grown man
            some = [q for q in some if 'a<16' in rows[q[2]][0]] or some
        return [Card(f'c:{what}', rows[i][1], what) for _, _, i in sorted(some)]

    # ------------------------------------------------------------------------------------------------ typed questions known again
    @staticmethod
    def bare(text):
        return re.sub(r'[\s?!.,…]+', ' ', text.casefold()).strip()

    def lines(self, lang):
        if lang not in self.plain:
            self.plain[lang] = {self.bare(x): c[0] for c, x in reversed(K.SAY['ask'] if lang == 'ko' else [(q[0], q[1]) for q in COMMON['ask']])}
        return self.plain[lang]

    def match(self, p, minute, lang, question):
        """The Card a typed question comes to, or None. Sure rather than clever: what is not plainly one of them goes on."""
        q = question.strip()
        for c in self.offered.get(p['k'], ()):
            if self.bare(q) == self.bare(c.text):
                return c
        if re.search(r'도와 ?주|도와 ?줘|\bhelp me\b|need (?:some |your )?help', q, re.I):
            return None                                     # she asks for herself
        plain = self.lines(lang).get(self.bare(q))          # one of the questions of the cards, only not on a card just now
        t = S.matched(q, lang)[0]
        if plain == 'issue' and t and t.key in S.Small.SHOWN:
            return None                                     # how he looks: small.py knows whether his worry is behind it
        if plain and plain not in ('issue', 'hello', 'promise', 'told', 'sorry'):
            return Card('c:'+plain, q, plain)
        care = self.care(p, lang, minute)
        if care is None:
            return None
        steps, code = self.steps(p, care, lang), self.code(care)
        told = {z.split('@')[0] for z in self.known(p['k'])}
        said, what = stems(q), 'issue' if plain == 'issue' else topic_of(q)
        if code+':o' in told and what not in ('bye', 'hello', 'thanks', 'sorry', 'time'):
            got = self.advice_in(p, care, lang, q)
            if got:
                return got
            best = max(((near(said, stems(c.text)), c) for c in steps if c.text), key=lambda z: z[0], default=(0, None))
            if best[0] >= .74 and len(said) >= 2:
                return best[1]
        if what == 'more' and not self.telling(p['k'], minute):
            return None
        if what in ('issue', 'more', 'help') and (plain == 'issue' or self.sure(q, what)):
            if what == 'issue' and code+':o' not in told:
                return steps[0] if steps else None
            seen, telling_ = {z.split('@')[0] for z in self.going(p['k'], minute)['ids']}, self.telling(p['k'], minute)
            left = [c for c in steps if c.id.split('@')[0] not in seen]
            if what in ('issue', 'more') and not [c for c in left if c.id.rpartition(':')[2][0] in ('osd' if what == 'issue' else 'osdc')]:
                return Card('c:that_is_all', q, code)
            if what == 'help' and re.search(r'도와|도울|can i (?:help|do)|anything i can|let me help', q, re.I) and (not left or not telling_):
                return None
            if what == 'help':
                left = [c for c in left if c.id.rpartition(':')[2][0] == 'd'] or left
            return left[0]._replace(text=q) if left else Card('c:closed', q, code)
        return None

    def advice_in(self, p, care, lang, q):
        """Typed advice, by its words: 'sign it', '서명하세요'; a question is not advice."""
        m = self.matter(care)
        if m is None or re.search(r'\?|까요|나요|어요\?|세요\?', q) or len(q) > 90:
            return None
        low = q.casefold()
        no = bool(re.search(r"\b(?:don't|do not|not|never)\b|하지 ?마|지 ?마(?:세요|요)|지 ?말", low))
        for card in self.choices(p, care, lang):
            a = next(z for z in ASKED[m['k']].advice if z.ends[0] == card.id.rpartition('+')[2])
            for w in a.words:
                if '{' not in w and w.isascii() == (lang != 'ko') and (re.search(rf'\b{re.escape(w)}\b', low) if w.isascii() else w in low):
                    if no == bool(re.search(r"\b(?:don't|not)\b|하지|지 마", w)):
                        return card
        return None

    @staticmethod
    def sure(question, what):
        """Is there nothing in the question beyond that topic? 'What do you do' yes; 'what do you do when it rains' no."""
        q = question.strip()
        rx = next((r for k, r in ASK if k == what), None)
        m = rx.search(q) if rx else None
        if m is None:
            return False
        rest = q[:m.start()]+' '+q[m.end():]
        left = {w for w in stems(rest)-stems(m[0])-FILL if not ENDING.match(w)}
        also = [k for k, r in ASK if k not in (what, 'more', 'hello', 'issue', 'like', 'heard') and r.search(rest)]
        if what in ('hello', 'bye', 'thanks', 'time', 'sorry', 'weather') and ASKING.search(rest):
            return False                                    # 'when it rains, what do the boats do': that is no word about the weather
        room = 2 if what in ('hello', 'bye', 'thanks', 'time', 'sorry', 'weather') else 1 if what in ('way', 'heard', 'today', 'doing', 'name') else 0
        return not also and len(left) <= room and len(q) < 60

    def more(self, p, minute, lang, question, weather='', here=None):
        """A Reply to one of MORE, or None: only a short question with nothing else in it, and only if he has something to say."""
        q = question.strip()
        what, m = next(((k, m) for k, rx in MORE if (m := rx.search(q))), (None, None))
        if what is None or len(q) > 70:
            return None
        left = {w for w in stems(q[:m.start()]+' '+q[m.end():])-FILL if not ENDING.match(w)}
        if len(left) > 1:
            return None
        k, F = p['k'], self.folk
        g, tags = self.going(k, minute), self.tags(p, minute, weather)
        if what in CANON or what in ('issue', 'help'):
            asks = {'issue': ('Is something the matter?', '무슨 걱정 있어요?'), 'help': ('What will you do?', '어떻게 할 거예요?')}
            card = self.match(p, minute, lang, asks[what][lang == 'ko']) if what in asks else Card('c:'+what, q, what)
            return self.answer(p, minute, lang, card, weather, here) if card else None
        id_ = 'c:'+what
        if what in ('fear', 'want', 'regret', 'proud', 'pocket') and not F.line(p, what, lang) or id_ in g['ids'] and what not in ('praise', 'of_lara', 'pocket'):
            return None
        job = p.get('job')
        rows = F.line(p, what, lang) if what in ('fear', 'want', 'regret', 'proud', 'pocket') else []
        said = rows[g['turns'] % len(rows)] if rows else None
        if said and what == 'pocket':
            said = said.rstrip('.')
        elif said:                                          # these are written as notes: 'the cellar'
            said = said[0].upper()+said[1:]+('' if said[-1] in '.!?' else '.')
        line = self.line(p, what, minute, lang, tags, since=job[2] if job else None, n=(1997-job[2]) or None if job else None, hsince=p.get('since'), tip=F.tip(p, lang) or None, **({what: said} if said else {}))
        if not line:
            return None
        self.note(k, minute, id_)
        tone = {'praise': 'warm', 'proud': 'proud', 'fear': 'nervous', 'regret': 'low', 'want': 'warm', 'pocket': 'merry'}.get(what)
        own = self.tone(p, tags)
        return Reply(line, own if own == 'curt' or not tone else tone, {'regret': 'look_away', 'fear': 'face', 'pocket': 'note', 'praise': 'dust'}.get(what, ''), {'praise': dict(joy=1, fondness=1), 'regret': dict(trust=1), 'fear': dict(trust=1), 'proud': dict(pride=1)}.get(what, {}), int(what in ('fear', 'regret', 'want')), source='common', id=id_)

    # ------------------------------------------------------------------------------------------------ anything of his that a question touches
    def lore(self, p, minute, lang):
        """[(topic, sentence)]: whatever he could say out of his record to anybody."""
        F, d = self.folk, self.city.when(minute)[0]
        out = [('past', F.childhood(p, lang))]+[('past', F.event(p, q, lang)) for q in p['ev']]
        for sec in ('taste', 'belief', 'habit', 'proud', 'want', 'regret', 'fear'):
            out += [('like', s) for s in F.line(p, sec, lang)]
        out += [('family', s) for _, s in F.between(p, lang)]+[('heard', q[1]) for q in F.knows(p, lang, d)]
        if F.tip(p, lang):
            out.append(('tip', F.tip(p, lang)))
        return [(t, s) for t, s in out if s]

    def fact(self, p, minute, lang, question):
        """(how well, topic, sentence): the sentence of his that a question touches most."""
        q = stems(question)-FILL
        if not q:
            return 0., '', ''
        rows = [(t, s, stems(s)) for t, s in self.lore(p, minute, lang)]
        many = {w: 1+sum(w in z for _, _, z in rows) for w in q}
        whole = sum(1/many[w] for w in q)
        best = (0., '', '')
        for t, s, z in rows:
            hit = sum((1 if w in z else .7 if not w.isascii() and any(v[:2] == w[:2] and len(v) > 1 for v in z) else 0)/many[w] for w in q)/whole
            if hit > best[0]:
                best = (hit, t, s)
        return best

    # ------------------------------------------------------------------------------------------------ what he says
    def tone(self, p, tags, mood='calm'):
        if 'sour' in tags:
            return 'curt'
        if mood in MOOD_TONE:
            return MOOD_TONE[mood] if MOOD_TONE[mood] != 'cross' or 'blunt' in tags or 'friend' in tags else 'dry'     # he tells it evenly to a stranger
        if 'cross' in tags:
            return 'curt'
        if {'tired', 'low'} & tags:
            return 'low'
        tr = p['tr']
        return 'dry' if tr[4] >= 64 else 'warm' if tr[2] >= 64 or 'friend' in tags else 'curt' if tr[3] <= 34 else 'plain'

    def answer(self, p, minute, lang, card, weather='', here=None, state=None):
        """Reply to a card."""
        k, ko = p['k'], lang == 'ko'
        tags, g = self.tags(p, minute, weather, state), self.going(k, minute)
        trust = self.minds.trust(p, minute)
        kind, _, rest = card.id.partition(':')
        if kind == 'a':
            r = self.small.told(p, minute, lang, card, weather)
        elif kind == 't':
            r = self.small.said(p, minute, lang, rest, card.text, weather, here, tags) or Reply(self.small.line(p, 'dont_know', minute, lang, weather, here, tags) or self.city.say(p, 'other', minute, lang, weather), self.tone(p, tags), 'shrug')
        elif card.id == 'c:that_is_all':
            r = Reply(self.small.line(p, 'that_is_all', minute, lang, weather, here, tags), self.tone(p, tags), 'shrug')
        elif card.id == 'c:closed':
            r = Reply(self.city.say(p, 'closed', minute, lang, weather), 'curt', 'no')
        elif kind in 'mi':
            step = rest.rpartition(':')[2]
            r = self.advised(p, minute, lang, step[1:], tags, trust) if step[0] == '+' else self.step(p, minute, lang, card, step[0], tags, trust, weather)
        elif rest == 'promise' and self.leaves(p):
            r = Reply(self.line(p, 'not_here', minute, lang, tags), 'warm' if 'war+' in tags else 'plain', 'shrug')
        elif rest == 'promise':
            due, till, word = when_of('tomorrow', minute)
            r = Reply(self.line(p, 'promise_yes', minute, lang, tags, word=KO_DAY[word] if ko else word), 'warm' if 'war+' in tags else 'plain', 'yes', dict(trust=1, joy=1), 0, dict(by='her', what='come', due=due, till=till, word=word))
        elif rest == 'sorry':
            for z in self.store.of(k)['p']:
                z['said'] = 1
            r = Reply(self.city.say(p, 'sorry', minute, lang, weather), 'warm' if 'war+' in tags else 'plain', 'shrug' if 'tru-' in tags else 'yes', dict(trust=2, anger=-2, sorrow=-1))
        elif rest == 'tip':
            tip = self.folk.tip(p, lang)
            r = Reply(K.register(tip, p['vo'][0]) if ko else tip, 'proud', 'note', dict(pride=1, trust=1))
        elif rest == 'hello':
            r = self.opening(p, minute, lang, weather, tags)
        else:
            r = self.common(p, minute, lang, rest, card.text if rest not in CANON or rest == 'past' and (FROM_HERE.search(card.text) or CAME.search(card.text)) else CANON[rest][ko], weather, here, tags)
        if card.id in g['ids'] and (kind in 'mi' and '+' not in card.id or rest in ('today', 'work', 'home', 'name', 'age', 'family')) and r.act != 'no':
            short = next((s for s in M.sentences(r.line) if s[-1] != '?'), r.line) if kind == 'c' else self.first(r.line)
            if rest == 'name':
                short = self.finish(p, self.folk.full(k, lang)+('[이에요].' if ko else '.'), lang)
            text = self.line(p, 'again', minute, lang, tags, short=short) if len(short) < (44 if ko else 90) else self.line(p, 'again_long', minute, lang, tags)
            r = r._replace(line=text or r.line, feels={}, act='shrug')
        if g['ids'][-1:] != [card.id]:
            self.note(k, minute, card.id)
        return self.coloured(p, minute, lang, r._replace(id=card.id), tags, g)

    def twice(self, p, minute, lang, r):
        """The same words a second time in one talk, because she asked for the same in other words: he says so."""
        said = [self.bare(b) for _, b, _ in self.store.words.get(p['k'], ())]
        line = self.bare(r.line)
        if not said or len(line) < 9 or r.id in ('c:hello', 'c:bye', 'c:thanks', 'c:sorry', 'c:gone', 'c:rude', 'c:promise') or not any(line in b or b in line and len(b) > .6*len(line) for b in said):
            return r
        tags = self.tags(p, minute)
        short = next((s for s in M.sentences(r.line) if s[-1] != '?'), r.line)
        text = self.line(p, 'again', minute, lang, tags, short=short) if len(short) < (32 if lang == 'ko' else 70) else self.line(p, 'again_long', minute, lang, tags)
        if not text or self.bare(text) in said:
            text = self.small.line(p, 'that_is_all', minute, lang)
        return r._replace(line=text or r.line, feels={}, act='shrug')

    @staticmethod
    def first(text):
        """The last sentence that says something: what one repeats."""
        rows = [s for s in M.sentences(text) if len(s) > 3]
        return rows[-1] if rows else text

    def step(self, p, minute, lang, card, r, tags, trust, weather):
        rows = self.cares(p, lang, minute)
        c = next((c for i, c in enumerate(rows) if self.code(c, i) == card.topic), rows[0] if rows else None)
        if c is None:
            return Reply(self.city.say(p, 'no_issue', minute, lang, weather))
        need = {'c': TRUST['close'], 't': TRUST['trust']}.get(r, 0)
        if REACH[r] not in c or trust < need:
            return Reply(self.city.say(p, 'closed', minute, lang, weather), 'curt', 'no', dict(trust=1) if trust >= need-12 else {})
        if 'matter' in c and c['role'] != 'a' and r in 'os' and str(c['matter']) in self.store.more.get(p['k'], {}).get('w', {}).get('knows', '').split():
            a = self.matter(c)['p']['a']                    # it has been told him what the other kept from him
            return Reply(self.line(p, 'now_knows', minute, lang, tags, a=self.folk.called(p, a, lang, long=True)), 'low', 'look_away', dict(trust=1), 2)
        tone, ko_ = self.tone(p, tags, c.get('mood', 'calm') if r in 'osd' else 'tired'), lang == 'ko'
        if lang == 'ko':
            c = dict(c, **{REACH[r]: self.own_words(p, c, r)})
        glad = not ko_ and r == 'o' and c.get('mood') in ('cheerful', 'proud', 'merry')      # good news is told without a sigh
        line = c[REACH[r]] if glad else self.city.say(p, 'issue', minute, lang, weather, issue=c[REACH[r]]) if r == 'o' else self.city.say(p, 'deeper', minute, lang, weather, more=c[REACH[r]])
        if r == 'o' and c.get('stage') and 'matter' in c and not any(z.startswith(card.topic+':') for z in self.known(p['k'])):
            line = self.led(p, c, lang, line if ko_ else c[REACH[r]], minute)
        return Reply(line, tone, {'o': '', 's': 'think', 'd': 'shrug', 'c': 'look_round', 't': 'face'}[r], dict(GAIN[r], **({'sorrow': -1} if tone == 'low' else {})), {'c': 2, 't': 3}.get(r, 1))

    def led(self, p, c, lang, line, minute):
        """What it is about first, then how it stands."""
        m, ko = self.matter(c), int(lang == 'ko')
        mine = c['role'] == 'a'
        q = S.LEAD.get(m['k'] if mine else 'other')
        if q is None or not mine:                           # somebody else's he tells with the name in it
            return line
        try:
            text = M.tell(self.folk, p, m, q[ko], lang, c['role'], 'o', long=True)
        except (KeyError, AttributeError, TypeError):
            return line
        if '{' in text:
            return line
        text = self.voice.finish(p, text) if ko else M.tidy(text)
        for w in re.findall(r'(?:아들|딸|남동생|여동생|언니|누나|형|오빠|친구|옆집|동료|손녀|손자|조카) [가-힣]+?(?=[이가은는을를랑한도네의와과] |[이가은는을를]$|랑 |이랑 |한테 | 얘긴데)', text) if ko else ():
            line = line.replace(w, w.split()[-1])           # who it is has been said
        for w in re.findall(r'\b(?:[Mm]y|[Oo]ur) (?:\w+ ){1,2}?(?=[A-Z])[A-Z][a-z]+(?: [A-Z][a-z]+)?', text) if not ko else ():
            line = line.replace(w[0].upper()+w[1:], re.search(r'[A-Z][a-z]+', w[1:])[0]).replace(w[0].lower()+w[1:], re.search(r'[A-Z][a-z]+', w[1:])[0])
        self.going(p['k'], minute)['led'] = True
        room = 92 if ko else 190
        if len(text)+1+len(line) > room:
            line = M.sentences(line)[0]
        return text+' '+line if len(text)+1+len(line) <= room+8 else line

    def own_words(self, p, c, r):
        """What he says of it, not more than two sentences."""
        m = self.matter(c)
        return self.voice.short(c[REACH[r]], 100 if m else 70)

    def advised(self, p, minute, lang, end, tags, trust):
        """Her advice: what carries it is trust, how proud he is, and whether he was leaning that way already."""
        ko, k = lang == 'ko', p['k']
        c = self.care(p, lang, minute)
        m = self.matter(c)
        if m is None or c.get('stage', 0):
            return Reply(self.line(p, 'sway_late', minute, lang, tags), 'plain', 'shrug')
        a = next(z for z in ASKED[m['k']].advice if z.ends[0] == end)
        moved = M.tell(self.folk, p, m, ko and K.MATTER.get(m['k'], {}).get('>'+end) or a.moved[ko], lang, 'a', 'o', long=False)
        moved = K.register(moved, p['vo'][0]) if ko else moved
        w, key = self.store.of(k)['w'], str(c['matter'])
        if str(w.get(key, '')).startswith('done:'):
            return Reply(self.line(p, 'sway_done', minute, lang, tags), 'plain', 'yes' if w[key] == 'done:'+end else 'no')
        if m['e'] in a.ends:                                # what he would have done anyway
            w[key] = 'done:'+end
            return Reply(self.line(p, 'sway_same', minute, lang, tags)+('' if ko else ' '+self.last(moved)), 'warm', 'yes', dict(trust=2, joy=1), 1, decided=end)
        got = float(w[key].split('=')[1]) if str(w.get(key, '')).startswith(end+'=') else 0.
        got += self.push(trust, self.minds.bond(p, minute).respect)
        if got >= self.need(p, c):
            w[key] = 'done:'+end
            return Reply(moved, 'plain' if 'pri+' in tags else 'warm', 'yes', dict(trust=2, pride=1, surprise=1), 2, decided=end)
        w[key] = f'{end}={got:.2f}'
        return Reply(self.line(p, 'sway_no', minute, lang, tags), self.tone(p, tags), 'think', dict(trust=1), 0)

    def knows_her(self, p):
        """3 he would know her face, 2 only the name, 1 not even that: from the game (fame::knows), or by what he watches and reads."""
        h = self.her.get(p['k'])
        if h:
            return h[0]
        e = self.ties.fame(p) if self.ties else 0
        return 3 if e >= .5 else 2 if e >= .28 else 1

    def who_is_she(self, p, minute, lang, question, tags):
        """'Do you know me?', 'Have you heard of Lara Croft?' to somebody she has never spoken to."""
        n, h, by_name = self.knows_her(p), self.her.get(p['k']), HER_NAME.search(question)
        if n == 2 and by_name and h and h[2]:               # he does not see that it is she
            return self.voice.finish(p, h[2]) if lang == 'ko' else h[2]
        return self.line(p, 'her_face' if n == 3 else 'her_unheard' if by_name and n == 1 else 'her_name' if by_name else 'her_none', minute, lang, tags)

    @staticmethod
    def push(trust, respect=0):
        return .55+trust/70+max(0, respect)/90

    def need(self, p, c):
        """How much it takes: a proud, mistrustful one several talks, an open one a talk or two; nothing that weighs is settled
        with somebody first met today."""
        r = self.store.rows.get(p['k'])
        new = (r['n'] if r else 1) < 2 and c['key'] not in LIGHT and (r['trust'] if r else 0)+self.store.of(p['k'])['b'][0] < TRUST['close']
        return 1.5+p['tr'][8]/60-p['tr'][7]/110+(.9 if new else 0)

    @staticmethod
    def last(text):
        """All but the first sentence, which takes up her words."""
        rows = M.sentences(text)
        return ' '.join(rows[1:]) if len(rows) > 1 else text

    def common(self, p, minute, lang, what, question, weather='', here=None, tags=None):
        """One of the built-in answers of city.py, in the shape of the rest."""
        tags = self.tags(p, minute, weather) if tags is None else tags
        k, ko = p['k'], lang == 'ko'
        if what == 'hello':
            if 'c:hello' not in self.going(k, minute)['ids']:
                return self.opening(p, minute, lang, weather, tags)
            line = self.small.line(p, 'greet_again', minute, lang, weather, here, tags)
            if line:
                return Reply(line, self.tone(p, tags), 'yes', source='common', id='c:hello')
        n = len(self.store.words.get(k, ()))
        q_ = self.store.get(k, minute)
        never = q_ is None or q_['n'] == 1 and q_['gone'] < 20      # not before this talk
        just = q_ is not None and never
        asked = CANON['like'][ko] if what == 'like' and topic_of(question) != 'like' else question      # 'what do you do on your days off' is not 'what are you doing'
        line = self.city.answer(k, minute, lang, asked, weather, here)
        del self.store.words.get(k, [])[n:]                 # thought.py notes the turn itself, with what she really said
        talk = self.scene_heard(p, minute, lang) if what == 'heard' and W.draw(f'{k}{int(minute)//30}heard', 100) < 55 else None
        if talk:                                            # two others were overheard; it has gone round
            line = self.city.say(p, 'heard', minute, lang, weather, hear=talk[0]) or line
            self.city.last[k] = {'topic': 'heard', 'deep': 0, 'src': (talk[1], None)}
        if what == 'lara' and never:
            line = (self.small.line(p, 'just_met', minute, lang, weather, here, tags) if just and re.search(r'기억|만난 적|remember|met before', question, re.I) else '') or self.who_is_she(p, minute, lang, question, tags) or line
        if p.get('vis') and what == 'past' and FROM_HERE.search(question):
            line = ('아뇨, ' if ko else 'No. ')+self.common(p, minute, lang, 'home', CANON['home'][ko], weather, here, tags).line
        elif p.get('vis') and what == 'past' and CAME.search(question):
            line = self.small.line(p, 'came_here', minute, lang, weather, here, tags) or line
        if ko and what == 'weather' and 'rain' in weather and re.search('좋|맑|화창', question):
            line = self.voice.say(p, 'weather_wrong', minute, tags=tags) or line
        last = next(iter(self.going(k, minute)['ids'][-1:]), '')
        if what == 'told' and last not in ('c:heard', 't:news') and last[:1] not in ('m', 'i', 'r') or what == 'more' and not self.telling(k, minute):
            line = self.small.line(p, 'what_now', minute, lang, weather, here, tags) or line      # 'who says so?' before anything has been said
        if what == 'told' and last[:1] in ('m', 'i'):
            c = self.care(p, lang, minute)
            if c and c.get('role', 'a') != 'a' and last[:1] == 'm':       # it is somebody else's
                line = self.small.line(p, 'from_them', minute, lang, weather, here, tags) or line
            elif ko:
                line = self.voice.say(p, 'told_own', minute)
        news = what == 'heard' and not talk and not self.small.timeless and self.small.hint(p, minute, lang, weather, here, tags, often=40) or what == 'heard' and not talk and not self.small.timeless and (not self.folk.knows(p, lang, self.city.when(minute)[0]) or W.draw(f'{k}{int(minute)//30}news', 100) < 48) and self.small.line(p, 'news', minute, lang, weather, here, tags)
        if news:                                            # the town's rather than his own
            line = news
            self.city.last[k] = {'topic': 'heard', 'deep': 0, 'src': None}
        if what == 'today' and not self.city.event(self.city.when(minute)[2], lang, plain=True):
            line = self.small.hint(p, minute, lang, weather, here, tags, often=30) or (W.draw(f'{k}{int(minute)//30}today', 100) < 45 and self.small.line(p, 'news', minute, lang, weather, here, tags)) or self.small.line(p, 'today_plain', minute, lang, weather, here, tags) or line
        if what == 'work' and not p.get('vis') and 'own_work' not in p:
            line = self.small.line(p, 'trade', minute, lang, weather, here, tags) or line
        if what == 'weather':
            line = self.small.line(p, 'rainy' if 'rain' in weather else 'sky_why', minute, lang, weather, here, tags) or line
        if what == 'other':
            line = self.small.line(p, 'dont_know', minute, lang, weather, here, tags) or line
        if ko and what == 'heard' and not news and self.folk.knows(p, lang, self.city.when(minute)[0]):
            line = self.voice.short(line, 80)
        if what == 'doing' and not self.small.timeless and W.draw(f'{k}{int(minute)//30}doing', 100) < 65:
            line = self.small.line(p, 'doing', minute, lang, weather, here, tags) or line
        if what == 'like' and not re.search(r'believe|think of|생각하세요|믿', question):
            line = self.small.line(p, 'free_time', minute, lang, weather, here, tags) or self.likes(p, minute, lang, tags) or line
        if what in ('bye', 'thanks'):
            line = self.small.line(p, 'farewell' if what == 'bye' else 'you_thank', minute, lang, weather, here, tags) or line
        if what == 'past' and not p.get('vis') and ('c:past' not in self.known(k) or re.search(r'고향|태어|from here|born', question)):
            line = self.grew(p, lang) or line               # where he comes from first; the years after that
            if FROM_HERE.search(question):
                here_ = not p.get('bp') and not p.get('came')
                line = (('네, ' if here_ else '아뇨, ') if ko else 'Yes. ' if here_ else 'No. ')+line
        elif ko and what in ('past', 'like', 'family') and not p.get('vis'):
            line = self.voice.short(line, 70)
        own = self.tone(p, tags)
        tone = own if own in ('curt', 'low') else {'hello': 'warm', 'thanks': 'warm', 'bye': 'warm', 'past': 'warm', 'like': 'merry', 'heard': 'dry', 'told': 'dry'}.get(what, own)
        act = {'way': 'point', 'bye': 'wave', 'thanks': 'yes', 'time': 'time', 'weather': 'up', 'heard': 'look_round', 'lara': 'think', 'past': 'think', 'name': 'yes', 'other': 'shrug'}.get(what, '')
        feels = {'thanks': dict(joy=1, trust=1), 'sorry': dict(trust=1, anger=-2), 'past': dict(joy=1, trust=1), 'like': dict(joy=1), 'family': dict(fondness=1)}.get(what, {})
        return Reply(line, tone, act, feels, int(what in ('home', 'family', 'past')), None, 'go' if what == 'bye' else 'stay', source='common', id='c:'+what)

    def likes(self, p, minute, lang, tags):
        i = int(lang == 'ko')
        hob = [sheets.HOBBY[h][i] for h in p['hob'] if h in sheets.HOBBY]
        taste = self.folk.line(p, 'taste', lang)
        at = self.going(p['k'], minute)['turns']
        up = lambda s: s[0].upper()+s[1:]
        return self.line(p, 'likes', minute, lang, tags, hobby=up(hob[at % len(hob)]) if hob else None, more=hob[1] if len(hob) > 1 else None, taste=taste[at % len(taste)] if taste else None)

    def grew(self, p, lang):
        """Where he grew up, as one says it: the record has it in notes."""
        text = self.folk.childhood(p, lang)
        rows = [s for s in M.sentences(text) if s]
        if not rows and lang == 'en':
            c = p.get('came')
            town = W.term('places', c[2], 'en') if c and c[1] == 'post' else ''
            return (f'I came from {town} in {c[0]}, for the work.' if town[:1].isupper() else f'I came over in {c[0]}, for the work.') if town else f"I've lived here since {p['since']}."
        if 'own_up' in p or not rows and lang == 'en':
            return text
        if lang == 'ko':
            return K.register(self.voice.grew(p), p['vo'][0])
        young = self.folk.age(p) < 18
        out = []
        for s in rows:
            for a, b in ((r'^Born', 'I was born'), (r'^Father (is|was)', r"My dad \1" if young else r'My father \1'), (r'^Mother (is|was)', r'My mum \1' if young else r'My mother \1'), (r'^(Youngest|Eldest) of', lambda m: f"I'm the {m[1].lower()} of"), (r'^(Second|Third|Fourth|Fifth|Sixth|Seventh|Eighth|Ninth|Tenth) of', lambda m: f"I'm the {m[1].lower()} of"),
                         (r'^An only child', "I'm an only child"), (r'^Went to', 'I went to'), (r'^Goes to', 'I go to')):
                s = re.sub(a, b, s)
            out.append(re.sub(r'(?<= of )(\d+)(?=\.)', lambda m: SMALL[int(m[1])] if int(m[1]) < len(SMALL) else m[1], s))
        text = ' '.join(out[:3])
        text = re.sub(r'; came in (\d{4})', r', and came here in \1', text)
        return re.sub(r'I (went|go) to ([^.]+)\. I (?:went|go) to ', r'I \1 to \2, and then ', text)

    def coloured(self, p, minute, lang, r, tags, g):
        """Once in a talk the state gets a word of its own, if there is room and the answer is not a grave one."""
        g['turns'] += 1
        if {'cross_held', 'sour_held', 'hate_held'} & tags and r.source != 'small' and r.id != 'c:heard' and (lang == 'ko' or r.id[:1] not in 'mi' and r.id not in ('c:past', 'c:like', 'c:work')):     # it shows only in this: a shorter answer, an eye to the clock
            rows = M.sentences(r.line)
            return r._replace(line=rows[0] if len(rows[0]) > 13 and not g.pop('led', False) or len(rows) < 2 else ' '.join(rows[:2]), act=r.act or 'time', tone='plain' if r.tone in ('warm', 'merry', 'curt') else r.tone)
        if r.id in ('c:bye', 'c:rude') or lang == 'ko' and W.draw(f'{p["k"]}{int(minute)}colour', 100) >= 45:
            return r
        if g['mood'] or g['turns'] < 2 or len(r.line) > (58 if lang == 'ko' else 120) or r.tells >= 2 or r.next == 'go' or W.draw(f'{p["k"]}{int(minute)}{g["turns"]}', 100) >= 45:
            return r
        woke = self.minds.rhythm(p, self.city.when(minute)[0])[0]
        after = self.city.position(p, minute)[2]

        def hour(v):
            return f'{NUM[int(v) % 12 or 12]} 시' if lang == 'ko' else self.minds.oclock(v)
        line = self.line(p, 'mood', minute, lang, tags-({'friend'} if r.id[:1] not in 'mi' else set()), wake=hour(woke), next=hour(after[0]/60) if after is not None and after[2] in (WORK, SCHOOL) else None)
        g['mood'] = bool(line)
        return r._replace(line=r.line+' '+line) if line else r

    # ------------------------------------------------------------------------------------------------ first words, a breath, a way of going
    def opening(self, p, minute, lang, weather='', tags=None, peek=False):
        """What he says when she stops before him and has not asked anything yet."""
        k, ko = p['k'], lang == 'ko'
        tags = tags or self.tags(p, minute, weather)
        q = self.store.get(k, minute)
        word = src = topic = None
        for z in self.store.more[k]['p'] if k in self.store.more else ():
            if z['by'] == 'her' and (z['st'] == 'open' or z['st'] == 'broken' and not z.get('said')):
                word = day_word(z, minute, lang)
                if ko and word not in ('오늘', '어제', '내일', '모레'):
                    word += '에'
        n = next((n for n in self.minds.news(p, minute, lang) if n.lara and n.source), None)
        if n:
            src = n.source_ko if ko else n.source
        if q:
            t = [z[0] for z in q['topics'] if z[0] != 'lara']
            topic = self.about(t[-1], lang, p) if t else None
            if ko:
                topic = K.talk_of(topic) if t and t[-1] not in K.PLAIN_TALK else None
        by = None
        msg = self.ties.word_from(k, minute) if self.ties else None
        if msg:
            src = self.folk.called(p, msg[0], lang)
        if 'away' in tags:
            by = self.folk.called(p, int(self.store.more[k]['w']['away']), lang)
        c = self.care(p, lang, minute)
        matter = self.about(self.code(c), lang, p) if c else None
        if 'news_matter' in tags:
            topic = matter
        keep, keep_ = list(self.city.lately), list(self.small.lately)
        shows = {'news', 'hungry', 'tired', 'hurry', 'cross', 'low', 'merry', 'tense', 'afraid', 'wet', 'lonely', 'bored', 'shop', 'pubs', 'tender', 'fan', 'envious', 'fan_held', 'envy_held'} & tags
        if shows <= {'hungry', 'tired', 'wet', 'merry'} and W.draw(f'{k}{int(minute)//DAY}shows', 100) >= 45:
            shows = set()                                   # not everybody says how he is to a stranger
        told = any(z.startswith('msg_') for z in tags) or {'away', 'hates', 'betrayed', 'awe', 'afraid', 'hate_held', 'fear_held', 'sour_held'} & tags
        line = '' if 'now' in tags or 'never' in tags and not shows and not told else self.line(p, 'open', minute, lang, tags, word=word, by=by, src=src, topic=topic, matter=matter, ago=self.city.ago(q['gone'], lang) if q else None)
        h = self.her.get(k)
        if h and h[3] and self.folk.age(p) > 13 and 'never' in tags and 'now' not in tags and {'fan', 'tv', 'envious'} & tags and not told-{'awe'} and h[3] not in self.small.lately:
            line = self.voice.finish(p, h[3]) if ko else h[3]      # what one says to her at this stage of her fame, but not one after the other
            self.small.lately.append(h[3])
        mine = None if told or 'now' in tags or 'never' in tags or {'due', 'broken', 'sour', 'cross', 'news_matter'} & tags or W.draw(f'{k}{int(minute)//DAY}mine', 100) >= 60 else self.small.remembers(p, minute, lang)
        if mine:                                            # what she once answered him
            line = mine[1]
            if not peek:
                self.store.more[k]['w'][mine[0]] = '-'+self.store.more[k]['w'][mine[0]]
        if not line and 'now' not in tags and not told and W.draw(f'{k}{int(minute)//DAY}deed', 100) < 70 and {'saw_good', 'saw_bad', 'told_of'} & self.small.tags(p, minute, lang, weather, tags):
            line = self.small.line(p, 'deed_seen', minute, lang, weather, None, tags)      # what she has been up to is what comes to his mind
        full, met, car = self.small.tags(p, minute, lang, weather, tags), self.small.meets.get(k, (-1, 0)), False
        met = met if met[0] == int(minute)//DAY else (int(minute)//DAY, 0)
        if 'fifth' in full and 'now' not in tags and not told:                 # the fifth time in a day there is nothing left to say, and a nod says it
            line = self.small.line(p, 'greet_nod', minute, lang, weather, None, tags) or line
        elif not line and not met[1] and 'now' not in tags and not told and {'car_here', 'car_saw', 'car_told'} & full and W.draw(f'{k}{int(minute)//DAY}car', 100) < 55:
            line = self.small.line(p, 'car_hello', minute, lang, weather, None, tags)
            car = bool(line)
        line = line or self.small.line(p, 'greet', minute, lang, weather, None, tags) or self.city.say(p, 'hello', minute, lang, weather)
        if not peek:                                        # this one counts from the next on
            self.small.meets[k] = (met[0], met[1]+1)
        if peek:
            self.city.lately.clear()
            self.city.lately.extend(keep)
            self.small.lately.clear()
            self.small.lately.extend(keep_)
        tone = 'cross' if 'hates' in tags or 'away' in tags and 'blunt' in tags else 'nervous' if {'afraid', 'awe'} & tags else 'low' if 'betrayed' in tags else 'curt' if {'sour', 'cross'} & tags else 'plain' if {'away', 'broken', 'hate_held', 'fear_held', 'sour_held'} & tags else 'warm' if {'friend', 'due', 'fond'} & tags else self.tone(p, tags)
        if line[:1] == '(':
            return Reply(line, tone, 'nod', source='common', id='c:hello')
        r = Reply(line, tone, 'ask_name' if NAME_PLEASE.search(line) else 'wave' if {'friend', 'due'} & tags else '' if 'sour' in tags else 'yes', source='common', id='c:hello')
        return self.small.back(p, minute, lang, 'car_hello', r, dict(self.going(k, minute)) if peek else self.going(k, minute), tags, weather, 34) if car else r

    def beat(self, p, minute, lang):
        """While somebody writes: a breath and a look."""
        return self.line(p, 'beat', minute, lang, self.city.tags(p, minute)) or '…', 'think'

    def leave(self, p, minute, lang, weather=''):
        return self.line(p, 'leave', minute, lang, self.tags(p, minute, weather))
