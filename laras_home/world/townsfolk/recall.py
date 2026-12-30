"""What the people of Kingsmere keep of Lara: moments with a feeling and a weight, how they stand to her, what was promised.

A moment is a short row of numbers and codes; the words are made when they are needed. Only the one line a model wrote for
somebody to remember is kept as words, and never if it holds a word of hers that he did not have (thought.py: safe_keep).
Fading follows Westborough (src/town_memory.h): ordinary things in detail for two hours and a day in outline, strong ones a day
and a week, a day more for each time they come again and for a temper that dwells on them, a faint impression to the fourteenth
day, then nothing but how he stands to her. Depth is reckoned from the age when somebody asks; nothing is ticked.
"""
import json
import re
from pathlib import Path

from . import words as W
from .city import FIRST, Memory, SMALL
from .sheets import date_of

DAY = 1440
DETAIL, OUTLINE, FAINT, GONE = range(4)
# kind: (strong, weight, feeling usually, as he would think of it: in detail, in outline, faint). {t} the topic, {n} how often.
KINDS = {
    'talk': (0, 26, 'joy', 'she asked about {t}', 'you talked about {t}{n}', 'you have spoken with her, about nothing much'),
    'opened': (0, 44, 'fondness', 'you told her what is worrying you, {t}', 'you told her about {t}{n}', 'you once told her your troubles'),
    'secret': (1, 82, 'shame', 'you told her what nobody knows, about {t}', 'she knows what you keep back about {t}', 'she knows something of yours'),
    'comfort': (1, 58, 'fondness', 'she was kind about {t}', 'she was kind to you about {t}{n}', 'she was kind to you once'),
    'thanks': (0, 30, 'joy', 'she thanked you', 'she thanked you{n}', 'she has manners'),
    'sorry': (0, 40, 'fondness', 'she said she was sorry', 'she apologised{n}', 'she apologised once'),
    'rude': (1, 60, 'anger', 'she was rude to you', 'she was rude to you{n}', 'she was rude to you once'),
    'advice': (1, 60, 'surprise', 'she told you what she would do about {t}', 'she gave you advice about {t}{n}', 'she once gave you advice'),
    'decided': (1, 88, 'pride', 'talking to her settled it: {t}, {c}', 'you made up your mind about {t} after talking to her: {c}', 'she helped you make up your mind once'),
    'she_promised': (1, 62, 'joy', 'she promised {c}', 'she promised {c}', 'she promised you something'),
    'you_promised': (1, 60, 'pride', 'you promised her {c}', 'you promised her {c}', 'you promised her something'),
    'kept': (1, 80, 'fondness', 'she came when she said she would', 'she keeps her word: she came when she said', 'she kept her word'),
    'broken': (1, 78, 'sorrow', 'she said she would come and did not', 'you waited and she did not come{n}', 'she let you down once'),
    'helped': (1, 88, 'fondness', 'she helped you, over {t}', 'she helped you over {t}{n}', 'she helped you once'),
    'hurt': (1, 90, 'fear', 'she hurt you', 'she hurt you{n}', 'she hurt you once'),
    'night': (1, 40, 'sorrow', 'you lay awake over {t}', 'you have slept badly over {t}', 'you slept badly for a time'),
    'overheard': (0, 34, 'surprise', '{c}', '{c}', 'you overheard something'),
    'gave_away': (1, 92, 'anger', 'she told {c} what you had told only her', 'she gave away to {c} what you had told her', 'she gave away something of yours once'),
    'walked_off': (1, 58, 'anger', 'she walked off while you were still speaking to her, without a word', 'she walked off and left you standing in the middle of a sentence{n}', 'she once walked off in the middle of a talk with you'),
    'broke_off': (0, 28, 'surprise', 'she ended your talk before you had answered her', 'she ended your talk before you had answered{n}', 'she was in a hurry once'),
    'did': (1, 72, 'fondness', 'you {c}', 'you {c}{n}', 'you spent some time together'),
}
CODES = list(KINDS)
CHOICE = {'come': 'to come back', 'bring': 'to bring you something', 'help': 'to help you', 'ask': 'to ask somebody for you', 'quiet': 'to keep it to herself', 'find': 'to find something out', 'write': 'to write', 'tell': 'to tell somebody', 'ring': 'to ring somebody', 'go': 'to go somewhere'}
BENDS = ('joy', 'anger', 'fear', 'sorrow', 'shame', 'pride', 'fondness', 'surprise')
KIN = {'joy': {'fondness', 'pride', 'surprise'}, 'fondness': {'joy', 'pride'}, 'pride': {'joy'}, 'anger': {'shame', 'fear'}, 'fear': {'anger', 'sorrow'}, 'sorrow': {'shame', 'fear'}, 'shame': {'sorrow', 'anger'}, 'surprise': {'joy', 'fear'}}
RELATED = [{'issue', 'more', 'help'}, {'family', 'home', 'past'}, {'work', 'tip', 'doing'}, {'heard', 'told', 'today'}, {'lara', 'hello', 'promise'}]
SCALES = ('trust', 'liking', 'respect', 'fear', 'debt')


class Moment:
    """One thing remembered. t minute, topic a code of city.ASK or m:claim, feel and strength, n times, c a code or a line."""
    __slots__ = ('t', 'kind', 'topic', 'feel', 'strength', 'weight', 'n', 'c', 'told')

    def __init__(self, t, kind, topic='', feel='', strength=40, weight=None, n=1, c='', told=0):
        self.t, self.kind, self.topic = int(t), kind, topic
        self.feel, self.strength = feel or KINDS[kind][2], int(strength)
        self.weight = int(KINDS[kind][1] if weight is None else weight)
        self.n, self.c, self.told = n, c, told

    def row(self):
        q = [self.t, CODES.index(self.kind), self.topic, BENDS.index(self.feel), self.strength, self.weight, self.n, self.c, self.told]
        while q[-1] in ('', 0) or len(q) == 7 and q[-1] == 1:
            q.pop()
        return q

    @classmethod
    def read(cls, q):
        q = list(q)+[None]*(9-len(q))
        return cls(q[0], CODES[q[1]], q[2] or '', BENDS[q[3] or 0], q[4] or 0, q[5] or 0, q[6] or 1, q[7] or '', q[8] or 0)

    @property
    def strong(self):
        return KINDS[self.kind][0] or self.strength >= 70


def dwells(m, tr):
    """Days more for a temper that does not let such a thing go (Interests::emphasis)."""
    agg, cou, war, pri, wor = tr[0], tr[1], tr[2], tr[8], tr[9]
    n = min(3, m.n-1)+min(3, m.told)
    if m.feel in ('anger', 'shame'):
        n += 2*(agg >= 60)+(pri >= 70)
    if m.feel in ('fear', 'sorrow'):
        n += 2*(wor >= 65)+(cou < 40)
    if m.feel in ('fondness', 'joy', 'pride'):
        n += 2*(war >= 75)+(war >= 60)
    return n


def depth(m, now, tr):
    age = now-m.t
    if age < 0 or age >= 14*DAY:
        return GONE
    if age >= DAY*min(14, (7 if m.strong else 1)+dwells(m, tr)):
        return FAINT
    return OUTLINE if age >= (DAY if m.strong else 120) else DETAIL


def recency(m, now, tr):
    """1 now, a half after a day for ordinary things, after four for strong ones; coming again and dwelling stretch it."""
    half = DAY*(4 if m.strong else 1)*(1+.35*dwells(m, tr))
    return .5**(max(0, now-m.t)/half)


STOP = set('''the and you your yours for are was were what who how why when where that this with have has had did does about from they them their there here
would could should will can not but his her she him its it's i'm been being any some all just very much more than then into out over
그 이 저 것 거 좀 더 왜 뭐 어떻게 무슨 정말 지금 요즘 제가 저는 나는 우리 있어요 없어요 하세요 그래요 해요 했어요 아니 그럼 그런데 이제 오늘'''.split())
_PART = re.compile(r'(?:께서는|에게서|한테서|이라면|이라고|에서는|으로는|까지는|부터는|에서|에게|한테|으로|이랑|까지|부터|처럼|보다|마다|이요|예요|이에요|인가요|나요|은요|는요|[은는이가을를의에도로와과랑요])$')


def stems(text):
    """The words worth comparing: English above three letters without their endings, Korean without the particle."""
    out = set()
    for w in re.findall(r"[a-z][a-z']+|[가-힣]+|\d[\d,.]*", str(text).casefold()):
        if w in STOP:
            continue
        if w[0].isdigit():
            out.add(w.replace(',', '').strip('.'))
        elif w.isascii():
            w = w.replace("'s", '').replace("'", '')
            if len(w) > 2 and w not in STOP:
                out.add(re.sub(r'(?:ing|ed|es|s)$', '', w) if len(w) > 4 else w)
        else:
            z = _PART.sub('', w)
            z = z if len(z) > 1 else w
            if len(z) > 1 and z not in STOP:
                out.add(z[:4])
    return out


def near(a, b):
    """0 to 1: how much of the shorter list of words is in the longer; two Korean words that begin alike count."""
    if not a or not b:
        return 0.
    if len(a) > len(b):
        a, b = b, a
    hit = sum(1. if w in b else .7 if any(len(w) > 1 and len(v) > 1 and not w.isascii() and w[:2] == v[:2] for v in b) else 0. for w in a)
    return hit/len(a)


def related(a, b):
    """1 the same subject, .6 one of the same family, 0 nothing to do with each other."""
    if not a or not b:
        return 0.
    if a == b or a == 'issue' and b.startswith('m:') or b == 'issue' and a.startswith('m:'):
        return 1.
    a, b = ('issue' if a.startswith('m:') else a), ('issue' if b.startswith('m:') else b)
    return .6 if any(a in g and b in g for g in RELATED) else 0.


def score(m, now, tr, topic='', asked=(), words=(), mood=''):
    """recency x weight x relevance x mood."""
    if depth(m, now, tr) == GONE:
        return 0.
    relevance = max(.3, related(topic, m.topic), near(set(asked), set(words)) if asked and words else 0.)
    if not topic and not asked:
        relevance = .6
    bent = 1.35 if mood and mood == m.feel else 1.15 if mood and mood in KIN[m.feel] else .85 if mood else 1.
    return recency(m, now, tr)*(.2+.8*m.weight/100)*relevance*bent


class Store(Memory):
    """city.Memory with a past: the same questions answered (get, turns, talked), and moments, scales, promises, courses beside them."""
    MOMENTS, TRACES, SIZE = 14, 8, 300_000

    def __init__(self, path=None):
        self.more = {}                      # citizen: {'b': [five scales], 'm': [Moment], 'x': traces, 'p': promises, 'w': swayed}
        self.courses, self.scenes, self.answers, self.spent = {}, {}, {}, {}
        self.met, self.slept, self.changed = {}, 0, False
        self.apart = {}                                     # talks with those whom the town's book does not have (guests.py), by name
        self.out = []                                       # [whose matter, who was told, number, minute, when it comes back to him]
        super().__init__(None)
        self.path = Path(path) if path else None
        if self.path and self.path.exists():
            self.read()

    # ------------------------------------------------------------------------------------------------ on disk
    def read(self):
        try:
            raw = json.loads(self.path.read_text(encoding='utf8'))
            for k, q in raw.get('talks', {}).items():
                self.rows[int(k)] = dict(n=int(q['n']), last=int(q['last']), trust=max(0, min(100, int(q['trust']))), topics=[(str(a), int(b)) for a, b in q['topics']][-self.TOPICS:], **({'prev': int(q['prev'])} if 'prev' in q else {}))
            for k, q in raw.get('more', {}).items():
                self.more[int(k)] = {'b': [int(v) for v in q.get('b', [0]*5)], 'm': [Moment.read(r) for r in q.get('m', ())], 'x': [tuple(r) for r in q.get('x', ())], 'p': [dict(r) for r in q.get('p', ())], 'w': dict(q.get('w', {})), 's': list(q.get('s', ()))}
            self.courses = {str(a): str(b) for a, b in raw.get('courses', {}).items()}
            self.scenes = dict(raw.get('scenes', {}))
            self.answers = dict(raw.get('answers', {}))
            self.spent = dict(raw.get('spent', {}))
            self.slept = int(raw.get('slept', 0))
            self.apart = {str(a): {str(b): [[str(x) for x in r] if isinstance(r, list) else str(r) for r in v] for b, v in q.items()} for a, q in raw.get('apart', {}).items()}
            self.out = [[int(v) for v in q] for q in raw.get('out', ())]
        except (ValueError, KeyError, TypeError, IndexError, OSError):
            self.rows, self.more = {}, {}                   # an unreadable file is no memory, not a fault

    def pack(self):
        more = {}
        for k, q in self.more.items():
            z = {'b': q['b'], 'm': [m.row() for m in q['m']], 'x': q['x'], 'p': q['p'], 'w': q['w'], 's': q['s']}
            more[k] = {a: b for a, b in z.items() if b and b != [0]*5}
        rows = {k: dict(q, topics=[list(t) for t in q['topics']]) for k, q in self.rows.items()}
        return json.dumps({'v': 2, 'talks': rows, 'more': more, 'courses': self.courses, 'scenes': self.scenes, 'answers': self.answers, 'spent': self.spent, 'apart': self.apart, 'slept': self.slept, 'out': self.out}, separators=(',', ':'), ensure_ascii=False)

    def bounded(self):
        """The file as it is written: never above SIZE; what is lightest and oldest goes first."""
        text = self.pack()
        while len(text.encode()) > self.SIZE:
            if len(self.answers) > 20:
                for a in list(self.answers)[:len(self.answers)//2]:
                    self.answers.pop(a)
            elif len(self.scenes) > 12:
                for a in list(self.scenes)[:len(self.scenes)//2]:
                    self.scenes.pop(a)
            else:
                rank = sorted(self.rows, key=lambda k: (self.important(k), self.rows[k]['last']))
                if not rank:
                    break
                for k in rank[:max(1, len(rank)//8)]:
                    self.rows.pop(k, None)
                    self.more.pop(k, None)
            text = self.pack()
        return text

    def save(self):
        self.changed = True

    def flush(self):
        """Written when it has changed and somebody says so (every few seconds, and at the end)."""
        if not self.path or not self.changed:
            return False
        try:
            self.path.parent.mkdir(parents=True, exist_ok=True)
            tmp = self.path.with_suffix('.new')
            tmp.write_text(self.bounded(), encoding='utf8', newline='\n')
            tmp.replace(self.path)
            self.changed = False
        except OSError:
            self.path = None
        return True

    # ------------------------------------------------------------------------------------------------ people
    def of(self, k):
        return self.more.setdefault(k, {'b': [0]*5, 'm': [], 'x': [], 'p': [], 'w': {}, 's': []})

    def important(self, k):
        q = self.more.get(k)
        if q is None:
            return 0
        return (9 if any(p['st'] == 'open' for p in q['p']) else 0)+max([m.weight/20 for m in q['m']], default=0)+sum(abs(v) for v in q['b'])/20

    def get(self, k, minute):
        q = super().get(k, minute)
        if q is not None and k in self.more:
            q['trust'] = max(0, min(100, self.rows[k]['trust']+self.more[k]['b'][0]))
        return q

    def talked(self, k, minute, what, base, said=None):
        """A turn of talk has happened. The scales are moved by change(), not here: a question alone earns nothing."""
        q = self.rows.get(k)
        if q is None or q['last'] > minute:
            q = self.rows[k] = dict(n=0, last=minute, trust=base, topics=[])
        fresh = not (minute-q['last'] < 20 and q['n'])
        if fresh and q['n']:
            q['prev'] = q['last']                           # when they had spoken before this talk
        q['n'] += fresh
        q['last'] = minute
        if what not in ('hello', 'bye', 'thanks', 'other', 'more'):
            q['topics'] = ([t for t in q['topics'] if t[0] != what]+[(what, minute)])[-self.TOPICS:]
        if said:
            self.words.setdefault(k, []).append((said[0], said[1], minute))
        if len(self.rows) > self.PEOPLE:
            low = min((z for z in self.rows if z != k), key=lambda z: (self.important(z), self.rows[z]['last']))
            self.rows.pop(low)
            self.more.pop(low, None)
        self.save()
        return fresh

    def bond(self, k):
        from .mind import Bond
        q, r = self.more.get(k), self.rows.get(k)
        return Bond(*(q['b'] if q else [0]*5), r['n'] if r else 0, r['last'] if r else -1)

    def change(self, k, **by):
        """trust=+3, liking=-2 ...; -100 to 100."""
        b = self.of(k)['b']
        for name, v in by.items():
            i = SCALES.index(name)
            b[i] = int(max(-100, min(100, b[i]+v)))
        self.save()

    # ------------------------------------------------------------------------------------------------ feelings that fade
    def trace(self, k, minute, feel, amount):
        """amount: -60 to 60 of a feeling, fading by its own half-life."""
        x = self.of(k)['x']
        x.append((int(minute), feel, int(max(-60, min(60, amount)))))
        del x[:-self.TRACES]
        self.save()

    def traces(self, k, minute, tr):
        from .mind import HALF
        out = {}
        q = self.more.get(k)
        for t, f, v in q['x'] if q else ():
            age = minute-t
            if age < 0:
                continue
            half = HALF[f]
            if f in ('anger', 'shame'):
                half *= 1+max(0, tr[0]+tr[8]-110)/30        # those who bear a grudge
            elif f in ('fear', 'sorrow'):
                half *= 1+max(0, tr[9]-55)/45
            left = v*.5**(age/half)
            if abs(left) >= 1.5:
                out[f] = out.get(f, 0)+left
        return out

    # ------------------------------------------------------------------------------------------------ moments
    def remember(self, k, m):
        """Something of the same kind about the same thing within the hour is one moment; after that it has come again."""
        q = self.of(k)['m']
        for z in q:
            if z.kind == m.kind and z.topic == m.topic and (z.c == m.c or m.t-z.t < 60 and not m.strong):
                if m.t-z.t >= 60:
                    z.n = min(99, z.n+1)
                z.t, z.strength, z.weight = m.t, max(z.strength, m.strength), max(z.weight, m.weight)
                z.feel, z.c = m.feel, m.c or z.c
                break
        else:
            q.append(m)
        if len(q) > self.MOMENTS:
            q.remove(min(q, key=lambda z: z.weight*.5**((m.t-z.t)/(4*DAY if z.strong else DAY))))
        self.save()

    def together(self, k, minute, tr):
        """His last deed for her, even when the previous talk was only a minute ago."""
        deeds = (m for m in reversed(self.more.get(k, {}).get('m', ())) if m.kind == 'did' and depth(m, minute, tr) <= OUTLINE)
        last = max(deeds, key=lambda m: m.t, default=None)
        return f'{ago(minute, last.t)} you {last.c}' if last else ''

    def tidy(self, now, tr_of):
        """Drop what is gone, and the words of what has faded: called at night, or before writing."""
        for k in list(self.more):
            q, tr = self.more[k], tr_of(k)
            q['m'] = [m for m in q['m'] if depth(m, now, tr) != GONE]
            for m in q['m']:
                if depth(m, now, tr) == FAINT and m.kind == 'talk':
                    m.c = ''
            q['x'] = [x for x in q['x'] if now-x[0] < 5*DAY]
            q['p'] = [p for p in q['p'] if p['st'] == 'open' or now-p['due'] < 14*DAY]
        self.save()

    # ------------------------------------------------------------------------------------------------ promises
    def promise(self, k, by, what, now, due, until, word):
        """by 'her' or 'me'; due..until minutes; word: 'Tuesday', as it was agreed on. Two open ones at most."""
        q = self.of(k)['p']
        for p in q:
            if p['by'] == by and p['what'] == what and p['st'] == 'open':
                p.update(due=int(due), till=int(until), word=word, made=int(now))
                break
        else:
            q.append(dict(by=by, what=what, made=int(now), due=int(due), till=int(until), word=word, st='open'))
        q[:] = [p for p in q if p['st'] != 'open'][-2:]+[p for p in q if p['st'] == 'open'][-2:]
        self.save()

    def promises(self, k, by='her', st='open'):
        q = self.more.get(k)
        return [p for p in q['p'] if p['by'] == by and p['st'] == st] if q else []

    def waiting(self, minute):
        """[(citizen, promise)] who look out for her at this minute."""
        return [(k, p) for k in self.more for p in self.promises(k) if p['what'] in ('come', 'bring', 'help', 'ask', 'find') and p['due'] <= minute <= p['till']]


def when_of(text, minute):
    """(from, to, word) in minutes for 'Tuesday', 'tomorrow evening', '화요일에', '내일'; None if no time is named."""
    q = str(text).casefold()
    day, now = divmod(int(minute), DAY)
    if now < 240:
        day -= 1
    week = (day+5) % 7                                      # the first day is a Saturday
    names = ['monday 월요일', 'tuesday 화요일', 'wednesday 수요일', 'thursday 목요일', 'friday 금요일', 'saturday 토요일', 'sunday 일요일']
    part = next((p for p in ((r'morning|아침|오전', 7*60, 12*60+30), (r'afternoon|오후|점심|dinner', 12*60, 17*60+30), (r'evening|tonight|night|저녁|밤', 17*60, 23*60+30)) if re.search(p[0], q)), None)
    n = next((i for i, s in enumerate(names) if any(re.search(rf'\b{w}s?\b' if w.isascii() else w, q) for w in s.split())), None)
    word = None
    if n is not None:
        ahead = (n-week) % 7 or 7
        if re.search(r'next week|다음 ?주', q) and ahead < 7-week:
            ahead += 7
        word = names[n].split()[0].capitalize()
    elif re.search(r'day after tomorrow|모레', q):
        ahead, word = 2, 'the day after tomorrow'
    elif re.search(r'tomorrow|내일', q):
        ahead, word = 1, 'tomorrow'
    elif m := re.search(r'in (two|three|four|five|\d) days|(\d|이틀|사흘|나흘)(?:일)? ?(?:뒤|후|있다가)', q):
        v = m[1] or m[2]
        ahead = {'two': 2, 'three': 3, 'four': 4, 'five': 5, '이틀': 2, '사흘': 3, '나흘': 4}.get(v) or int(v)
        word = names[(week+ahead) % 7].split()[0].capitalize()
    elif re.search(r'next week|다음 ?주', q):
        lo = day+(7-week)
        return lo*DAY+420, (lo+6)*DAY+1410, 'next week'
    elif re.search(r'weekend|주말', q):
        lo = day+((5-week) % 7 or 7)
        return lo*DAY+420, (lo+1)*DAY+1410, 'the weekend'
    elif re.search(r'later|tonight|this (?:evening|afternoon)|today|이따|오늘', q):
        lo = max(now, part[1] if part else now+30)
        return day*DAY+lo, day*DAY+1439+180, 'later today'
    elif m := re.search(r'\bthe (\d{1,2})(?:st|nd|rd|th)\b|\b(\d{1,2})(?:st|nd|rd|th)?(?: of)? (jan|feb|mar|apr|may|jun|jul|aug|sep|oct|nov|dec)[a-z]*|(?:(\d{1,2})월 ?)?(\d{1,2})일(?!곱)', q):
        today = date_of(FIRST+day)
        d = int(m[1] or m[2] or m[5])
        month = 'jan feb mar apr may jun jul aug sep oct nov dec'.split().index(m[3])+1 if m[3] else int(m[4] or 0)
        ahead = next((n for n in range(1, 330) if (z := date_of(FIRST+day+n)).day == d and month in (0, z.month)), None)
        if ahead is None or today.day == d and month in (0, today.month):
            return None
        z = date_of(FIRST+day+ahead)
        word = f'{z.day} {z:%B}'
    else:
        return None
    lo, hi = (part[1], part[2]) if part else (420, 1410)
    return (day+ahead)*DAY+lo, (day+ahead)*DAY+hi, word


KO_DAY = {'monday': '월요일', 'tuesday': '화요일', 'wednesday': '수요일', 'thursday': '목요일', 'friday': '금요일', 'saturday': '토요일', 'sunday': '일요일', 'tomorrow': '내일', 'the day after tomorrow': '모레', 'next week': '다음 주', 'the weekend': '주말', 'later today': '오늘 이따', 'soon': '조만간'}


def day_word(p, minute, lang):
    """'today' on the day itself, else the word they agreed on; 'tomorrow' becomes the day's name the day after."""
    d0, d1 = p['due']//DAY, int(minute)//DAY
    if p['word'] in ('next week', 'the weekend', 'soon') and d0 != d1:
        w = p['word']
    elif d0-d1 > 6 or d1-d0 > 6:                            # no week day tells that any more
        z = date_of(FIRST+d0)
        return f'{z.month}월 {z.day}일' if lang == 'ko' else f'on {z.day} {z:%B}'
    elif d0 == d1:
        return 'today' if lang != 'ko' else '오늘'
    else:
        w = 'Monday Tuesday Wednesday Thursday Friday Saturday Sunday'.split()[(d0+5) % 7]
        if d1-d0 == 1:
            return 'yesterday' if lang != 'ko' else '어제'
        if d0-d1 == 1:
            return 'tomorrow' if lang != 'ko' else '내일'
    return KO_DAY[w.lower()] if lang == 'ko' else w


def told(m, now, tr, about):
    """The moment in words for an actor, as deep as it still goes. about: topic -> words."""
    d = depth(m, now, tr)
    if d == GONE:
        return ''
    detail, outline, faint = KINDS[m.kind][3:]
    if d == FAINT:
        return faint
    line = m.c if m.kind in ('talk', 'night') and ' ' in m.c else ''
    if d == DETAIL and line:
        return line
    if m.strong and line:
        return line
    text = detail if d == DETAIL else outline
    many = '' if m.n < 2 else ', twice' if m.n == 2 else f', {SMALL[m.n] if m.n < len(SMALL) else "many"} times'
    if m.kind == 'overheard' or m.kind in ('she_promised', 'you_promised') and ' ' in m.c:
        return m.c
    return text.format(t=about(m.topic) or 'this and that', n=many, c=CHOICE.get(m.c, m.c))


def ago(now, t):
    """How long since, for an actor."""
    gone = now-t
    if gone < 90:
        return 'just now'
    n = int(now)//DAY-int(t)//DAY
    return 'earlier today' if n < 1 else 'yesterday' if n == 1 else f'{SMALL[n]} days ago' if n < 14 else 'a while ago'


assert W
