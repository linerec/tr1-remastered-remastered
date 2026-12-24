"""How somebody of Kingsmere is at a minute: needs, feelings, what he thinks of Lara. The one seam to the game's minds.

The game reckons all this itself (src/city_mind.h) and sends it for the few people near her (thoughtwire.py: feed). Without the
game, or before its answer is there, a twin of the same idea reckons it here from the diary, the temper, the matter on his
mind, the date and the weather, and from traces that fade: nothing is ticked, asked twice it is the same.
Everything else in this folder asks Minds and nobody else.
"""
from typing import NamedTuple

from . import matters as M, sheets, words as W

# The order is the contract's: city_mind.h Need, Feeling, Mood, DeedKind.
NEEDS = 'food rest toilet company fun comfort money safety'.split()
FEELS = 'joy anger fear sorrow shame pride fondness surprise'.split()
MOODS = 'even cheerful tired tense cross low afraid tender proud tipsy'.split()
DEEDS = '''none shove shot crash knocked_down help gift theft rescue dance in_harbour fight quarrel kindness insult praise threat promise
promise_kept promise_broken confided talked ignored splashed near_miss broke stunt swim tears embrace collapse fire good_news bad_news returned paid
bought asked stared weapon trespass animal killed revealed signed refused'''.split()
HOME, WORK, SCHOOL, SHOP, LUNCH, PUB, BACK, SEE, MARKET, REST, STATION = range(11)
FIRST, DAY = 87, 1440
HEAVY = {'docks', 'shipbuilding', 'building', 'fishing', 'farming', 'engineering', 'welding', 'joinery'}
HALF = dict(joy=300, anger=420, fear=260, sorrow=1300, shame=1100, pride=700, fondness=2600, surprise=45)     # minutes until half of it is gone
MONEYED = {'arrears', 'due', 'loan', 'tick', 'offer', 'pension', 'takings', 'lease', 'seek', 'back_home', 'visa'}


SERVE = {'shop', 'nursing', 'care', 'teaching', 'policing', 'hotel', 'pubs', 'buses', 'railway', 'offices', 'civic', 'church', 'food', 'hair', 'market'}
# How hard a feeling is held back: envy and hatred hardest, delight hardly.
HELD = dict(envy=1.5, hatred=1.25, anger=1.15, wariness=1.1, sorrow=.95, fear=.8, shame=.85, admiration=.75, pride=.75, fondness=.7, warmth=.7, joy=.6, surprise=.5)
SIGN, PLAIN, BESIDE = 8, 20, 62         # from here on it is a sign, plain to see, past holding


class State(NamedTuple):
    need: tuple
    feel: tuple
    stress: int = 0
    energy: int = 100
    mood: str = 'even'
    why: str = ''                       # in English, what is behind it
    asleep: bool = False

    def __getitem__(self, name):
        return self.need[NEEDS.index(name)] if name in NEEDS else self.feel[FEELS.index(name)] if name in FEELS else tuple.__getitem__(self, name)


class Bond(NamedTuple):
    """Towards Lara. trust and the rest are what has moved, -100 to 100; 0 is how he meets any stranger."""
    trust: int = 0
    liking: int = 0
    respect: int = 0
    fear: int = 0
    debt: int = 0                       # above 0: he owes her
    talks: int = 0
    last: float = -1
    admiration: object = None           # from the game, with the picture he had of her in all of them; None: reckoned in relate.py
    envy: int = 0
    wariness: int = 0
    fame: float = 0.


class Seen(str):
    """A thing remembered, in words for an actor; and as it was, in both languages, for his own mouth."""
    def __new__(cls, words, en='', ko='', source=0, depth=0, feel=0, ago=0.):
        z = str.__new__(cls, words)
        z.en, z.ko, z.source, z.depth, z.feel, z.ago = en, ko, source, depth, feel, ago
        return z


class News(NamedTuple):
    en: str
    ko: str
    source: str = ''                    # who told him, as he calls him; '' his own eyes or ears
    source_ko: str = ''
    when: float = 0
    lara: bool = False                  # it is about her


def clamp(v, lo=0, hi=100):
    return int(max(lo, min(hi, v)))


class Minds:
    def __init__(self, city, store):
        self.city, self.folk, self.store = city, city.folk, store
        self.live = {}                  # citizen: (minute, State, Bond, [memory in words], [News]) as the game sent them
        self.kept = {}                  # (citizen, day): his meals and hours
        self.near = []                  # [(citizen, score)] candidates, best first
        self.about = lambda code, lang, p: ''       # a topic in words: prepared.py gives it

    # ------------------------------------------------------------------------------------------------ from the game
    def feed(self, k, minute, state=None, bond=None, memories=(), news=()):
        self.live[k] = (minute, state, bond, list(memories), list(news))
        if len(self.live) > 24:
            self.live.pop(min(self.live, key=lambda z: self.live[z][0]))

    def told(self, k, minute, at):
        """What the game last said of him, if it is not old."""
        q = self.live.get(k)
        return q[at] if q and abs(minute-q[0]) < 12 and q[at] is not None else None

    def state(self, p, minute, weather=''):
        return self.told(p['k'], minute, 1) or self.reckon(p, minute, weather)

    def bond(self, p, minute):
        return self.told(p['k'], minute, 2) or self.store.bond(p['k'])

    def trust(self, p, minute):
        """0 to 100, where 58 is a friend and 76 somebody who may know the rest."""
        return clamp(self.city.base(p)+self.bond(p, minute).trust)

    def seen(self, p, minute):
        """[words] of what he has seen, heard and been told, from the game."""
        return self.told(p['k'], minute, 3) or []

    def news(self, p, minute, lang='en'):
        """[News] that has reached him: the game's if it is there, else what goes along his ties about Lara."""
        rows = self.told(p['k'], minute, 4)
        if rows:
            return rows
        q = self.gossip(p, minute)
        if q is None:
            return []
        src, what = q
        en, ko = (self.folk.called(p, src, l) for l in ('en', 'ko'))
        return [News(f'{en} says Lara was asking about {self.city.about(what, "en")}', f'{ko} 말로는 {self.city.about(what, "ko")} 묻고 다니셨다던데요.', en, ko, minute, True)]

    def gossip(self, p, minute):
        """(who told him, about what she had asked): the same rule as City.wind, along real ties, not within the hour."""
        for t in p['tie']+[['kin', r, 0, 80] for _, r in p['kin'] if isinstance(r, int)]:
            q = self.store.get(t[1], minute)
            who, _, at = str(self.store.more.get(t[1], {}).get('w', {}).get('told', '')).partition('.')
            if at and who == str(p['k']) and q and q['topics'] and 300 < minute-int(at) < 5*DAY:
                return t[1], q['topics'][-1][0]             # he lay awake over it and has told this one (night.py)
            if q and 60 < q['gone'] < 5*DAY and q['topics'] and t[3] >= 40:
                if W.draw(f'{p["k"]}{t[1]}{q["last"]}', 100) < 25+self.folk[t[1]]['tr'][3]*.6:
                    return t[1], q['topics'][-1][0]
        return None

    # ------------------------------------------------------------------------------------------------ manners
    def courtesy(self, p):
        """0 to 100, reckoned from temper, age and trade: 73 in the middle, 86 in 100 of them at 60 and more, one in 100 under 45."""
        if p.get('civ'):                                    # reckoned with the rest of him, and for the rude there is a reason in his life
            return float(p['civ'][0])
        t, age, lot = p['tr'], self.folk.age(p), W.draw(f'{p["k"]}manners1', 1000)/1000+W.draw(f'{p["k"]}manners2', 1000)/1000-1
        return max(6., min(97., 71+1.55*(.24*(t[6]-50)+.2*(t[2]-50)-.3*(t[0]-50)+.12*(t[5]-50)+.08*(t[8]-50))+(5 if age > 60 else -7 if age < 20 else 0)+(5 if (p.get('field') or [''])[0] in SERVE else 0)+9*lot))

    def shown(self, p, feel, amount, minute=None, own=0.):
        """What anybody could see of an amount of a feeling. own: 1 among his own people, less with a stranger he trusts."""
        s = self.told(p['k'], minute, 1) if minute is not None else None
        hold = (18+.62*self.courtesy(p))*HELD.get(feel, 1)*(1-.35*own)*(1-.2*(s is not None and s['rest'] >= 68))*(1-.45*(s is not None and s.mood == 'tipsy'))
        if self.folk.age(p) < 13:                           # children hold back less, and what is good not at all
            hold *= .45 if feel in ('admiration', 'joy', 'fondness', 'warmth', 'surprise') else .75
        if amount <= hold:
            return .27*amount
        return min(100., .27*hold+(amount-hold)*(1+.03*max(0, amount-85)))

    def manners(self, p, t):
        """Conditions of lines, as far as he lets them be seen by a stranger: hook of City.tags."""
        c = self.courtesy(p)
        if c < 45:
            return t | {'blunt'}
        return t-({'agg+', 'tru-', 'pat-'} if c >= 60 else {'agg+'})

    # ------------------------------------------------------------------------------------------------ the twin
    def rhythm(self, p, d):
        """(woke, [hours he ate], leaves, home, bed) of a day of the year."""
        key = p['k'], d
        if key in self.kept:
            return self.kept[key]
        a, rows = self.folk.age(p, d), self.folk.week(p, d)
        out = [q for q in rows if q[2] not in (HOME, BACK)]
        leave = out[0][0]/60 if out else 10.
        late = self.folk.plan(d) >= 5
        woke = min(leave-1.1, 8.2 if late else 6.6 if a > 65 else 7.4) if leave < 15 else min(9.5, leave-3) if any(q[2] == WORK for q in out) else 7.8
        woke = max(4.2, woke+W.draw(f'{p["k"]}{d}woke', 50)/100-.25)
        meals = []
        if not (p['money'] == 0 and p['st'] == 'work' and W.draw(f'{p["k"]}{d}breakfast', 3) == 0):
            meals.append(woke+.4)
        lunch = next((q[0]/60 for q in rows if q[2] == LUNCH), None)
        meals.append(lunch+.35 if lunch else 12.3 if p['st'] in ('school', 'student') else 12.7)
        home = next((q[0]/60 for q in rows if q[2] in (HOME, BACK) and q[0] >= 15.5*60), 17.)
        meals.append(max(17.2, min(20.5, home+.6)))
        bed = max(home+1, 20. if a < 12 else 22.3 if a > 70 or a < 17 else 23.3)
        if len(self.kept) > 400:
            self.kept.clear()
        self.kept[key] = woke, meals, leave, home, bed
        return self.kept[key]

    def reckon(self, p, minute, weather=''):
        F = self.folk
        d, h, _ = self.city.when(minute)
        a, t = F.age(p, d), p['tr']
        now, before, after, there = self.city.position(p, minute)
        woke, meals, leave, home, bed = self.rhythm(p, d)
        rows = F.week(p, d)
        why, out = now[2], now[2] not in (HOME, BACK) or not there
        ate = max([m for m in meals if m <= h], default=-5.)
        food = 6+(h-ate)*13.5*(1.2 if a < 16 else .85 if a > 75 else 1.)*(1.1 if p.get('field') and p['field'][0] in HEAVY else 1.)
        if why == PUB and there:
            food -= 12
        up = max(0., h-woke) if h >= woke else max(0., h+24-woke)
        worked = sum(max(0., min(h, (rows[i+1][0]/60 if i+1 < len(rows) else 28))-q[0]/60) for i, q in enumerate(rows) if q[2] in (WORK, SCHOOL) and q[0]/60 < h)
        matter, stress, m_feel, m_words = self.weight(p, d)
        rest = 4.1*up+worked*(2.4 if p.get('field') and p['field'][0] in HEAVY else 1.1)+(9 if stress > 55 else 0)+(8 if a > 70 else 0)-(10 if why == REST else 0)
        # Since he was last where there is one: the end of that stay, not its beginning.
        relief = max([min(h, rows[i+1][0]/60) if i+1 < len(rows) else h for i, q in enumerate(rows) if q[2] in (HOME, BACK, WORK, LUNCH, PUB, SCHOOL) and q[0]/60 <= h], default=4.)
        toilet = 6+(h-relief)*20+(24 if why == PUB and there else 0)+(8 if a > 70 else 0)
        single = not p['hh'] and p['st'] not in ('work', 'school', 'student')
        company = (30+.4*t[3]+min(20, up*2) if single else 12+.12*t[3])-(18 if now[4] >= 0 or now[5] else 0)
        fun = 14+worked*6.5+(20 if why == STATION else 0)-(25 if why in (PUB, MARKET, SEE) else 0)
        wet = 'rain' in weather or 'snow' in weather
        cold = 14 if sheets.date_of(d).month in (1, 2, 3, 11, 12) else 0
        comfort = 8+(cold+(38 if wet else 0) if out else 0)+(14 if set(p['ill']) & {'back', 'chest', 'heart'} else 0)+(8 if a > 70 else 0)
        left = self.payday(d)
        money = (68, 46, 24, 9, 3)[min(4, p['money'])]+(left if p['money'] < 3 and p['st'] == 'work' else 0)+(14 if matter in MONEYED else 0)
        dark = h > 19.5 or h < 6.5
        safety = 5+(22 if dark and out else 0)*(1.3-t[1]/100)+max(0, 40-t[1])*.3
        need = tuple(clamp(v) for v in (food, rest, toilet, company, fun, comfort, money if a > 15 else 5, safety))
        feel = dict.fromkeys(FEELS, 0)
        feel['joy'] = 10+.22*t[4]+(12 if why in (PUB, MARKET, SEE) else 0)
        feel['fondness'] = .12*t[2]
        feel['pride'] = .1*t[8]
        for f, v in m_feel.items():
            feel[f] += v
        traces = self.store.traces(p['k'], minute, t)
        for f, v in traces.items():
            feel[f] += v
        feel = tuple(clamp(feel[f]) for f in FEELS)
        s = State(need, feel, clamp(stress), clamp(100-rest), asleep=h > bed+.5 or h < woke-.2)
        tipsy = why == PUB and there and a > 17 and h-now[0]/60 > 1.4
        return s._replace(mood='tipsy' if tipsy else self.mood(s, t), why=m_words)

    @staticmethod
    def payday(d):
        """0 to 22: how far the last Friday of the month is."""
        q = sheets.date_of(d)
        return min(22, max(0, 28-q.day)) if q.day > 6 else 0

    def weight(self, p, d):
        """(key, stress 0..100, {feeling: amount}, English words) of what is on his mind on that day."""
        key, feel, stress, words = '', {}, 8+.22*p['tr'][9], ''
        rows = self.folk.cares(p, 'en', d)
        if rows:
            c = rows[0]
            key = c['key']
            mood = c.get('mood', 'calm')
            feel = {'angry': {'anger': 34}, 'scared': {'fear': 40}, 'tired': {'sorrow': 30}, 'wary': {'fear': 16}, 'cheerful': {'joy': 34}, 'calm': {'joy': 6}}.get(mood, {})
            stress += {'angry': 22, 'scared': 32, 'tired': 18, 'wary': 16, 'calm': 4}.get(mood, 0)
            if 'matter' in c and c.get('decide'):
                m = self.folk.matters[c['matter']]
                to = min((v-d for v in m['d'].values() if v >= d), default=99)
                if to <= 21:
                    stress += (21-to)*1.7
            words = 'about '+self.about('m:'+key, 'en', p) if 'matter' in c else ''
        return key, min(100, stress), feel, words

    @staticmethod
    def mood(s, t):
        food, rest = s['food'], s['rest']
        if s['fear'] > 58:
            return 'afraid'
        if s['anger'] > 46 or (food > 78 and rest > 60 and t[0] > 58):
            return 'cross'
        if s['sorrow'] > 42:
            return 'low'
        if rest > 72:
            return 'tired'
        if s.stress > 62:
            return 'tense'
        if s['fondness'] > 48:
            return 'tender'
        if s['pride'] > 48:
            return 'proud'
        if s['joy'] > 48:
            return 'cheerful'
        return 'even'

    # ------------------------------------------------------------------------------------------------ in words
    def words(self, p, minute, s, weather=''):
        """The state as one would tell it to an actor, in English: the most pressing first, nothing that does not show."""
        d, h, _ = self.city.when(minute)
        woke, meals, *_ = self.rhythm(p, d)
        told = self.told(p['k'], minute, 1) is not None
        out = []
        if s.asleep:
            out.append('up when you should be asleep')
        elif s['rest'] >= 66:
            out.append('tired out'+('' if told else f', up since {self.oclock(woke)}'))
        elif s['rest'] >= 52:
            out.append('getting tired')
        if s['food'] >= 72:
            ate = max([m for m in meals if m <= h], default=0)
            out.append('hungry'+('' if told else ', no breakfast in you' if not ate else ', nothing since '+('breakfast' if ate < 11 else 'dinner-time' if ate < 16 else 'tea')))
        elif s['food'] >= 56:
            out.append('ready for something to eat')
        if s['toilet'] >= 74:
            out.append('wanting to get to a lavatory and not saying so')
        if s['comfort'] >= 55:
            out.append('wet and cold' if 'rain' in weather else 'cold and aching' if p['ill'] else 'cold')
        if s['company'] >= 62:
            out.append('short of company, glad to be spoken to')
        if s['fun'] >= 66:
            out.append('bored')
        if s['money'] >= 76:
            out.append('counting pennies')
        if s['safety'] >= 40:
            out.append('uneasy out here in the dark' if h > 19.5 or h < 6.5 else 'on your guard')
        out = out[:3]
        f = max(FEELS, key=lambda n: s[n]*(.7 if n in ('joy', 'fondness', 'pride') else 1))
        word = {'joy': 'in good heart', 'anger': 'angry', 'fear': 'anxious', 'sorrow': 'low', 'shame': 'ashamed', 'pride': 'proud', 'fondness': 'soft-hearted today', 'surprise': 'taken aback'}[f]
        strong = s[f] >= (44 if f == 'joy' else 34 if f in ('anger', 'fear', 'sorrow') else 46)
        if strong:
            hers = f in ('anger', 'fear', 'sorrow', 'shame') or f == 'joy' and self.weight(p, d)[2].get('joy', 0) > 20
            out.append(word+(' '+s.why if s.why and hers else ''))
        elif s.stress >= 48:
            out.append('on edge'+(' '+s.why if s.why else ''))
        if s.mood == 'tipsy':
            out.append('one drink past careful')
        return '; '.join(out) or 'much as usual, nothing pressing'

    @staticmethod
    def oclock(h):
        names = 'twelve one two three four five six seven eight nine ten eleven'.split()
        n, half = int(h) % 12, h % 1 >= .5
        return ('half past ' if half else '')+names[n]

    def tags(self, p, minute, s, weather=''):
        """The state as conditions of common.txt."""
        t = {'cross': {'cross'}, 'low': {'low'}, 'cheerful': {'merry'}, 'afraid': {'afraid'}, 'tense': {'tense'}, 'tender': {'tender'}, 'tired': {'tired'}, 'proud': {'merry'}, 'tipsy': {'merry'}}.get(s.mood, set())
        t = set(t)
        if 'fog' in weather:
            t.add('fog')
        for name, tag, at in (('food', 'hungry', 74), ('rest', 'tired', 68), ('company', 'lonely', 62), ('fun', 'bored', 66), ('money', 'broke', 76)):
            if s[name] >= at:
                t.add(tag)
        now, _, after, there = self.city.position(p, minute)
        if 'rain' in weather and (now[2] not in (HOME, BACK, WORK, SHOP, LUNCH, PUB, SCHOOL) or not there):
            t.add('wet')
        if after is not None and after[2] in (WORK, SCHOOL, STATION, SEE) and 0 <= after[0]-(int(minute) % DAY or DAY) < 25 or not there and now[2] in (WORK, SCHOOL, STATION):
            t.add('hurry')
        if there:
            t |= {SHOP: {'indoors'}, LUNCH: {'indoors'}, PUB: {'indoors', 'pubs'}}.get(now[2], set())
            if now[2] == WORK and p.get('job') and self.folk.firms.get(p['job'][0], [0]*5)[4] and p.get('field') and p['field'][0] in ('shop', 'market', 'hair', 'food'):
                t |= {'indoors', 'shop'}
        else:
            t.add('street')
        return t
