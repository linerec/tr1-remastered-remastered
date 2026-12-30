"""The second small block between the game and the companion: minds one way, thoughts the other (src/city_thought.h).

The game writes who is near Lara and how they are: State, Bond, News and memories of minds:: for the one she speaks to and at
most six candidates. The companion writes first words and the three questions for each of them, how an answer looks and sounds,
what it has moved, who will wait where, and the governor's counts for the menu. The companion makes the block and holds it only
as long as it runs; both sides use the lock of bridge.py. A game that does not know the block simply never fills it in.
"""
import mmap
import struct
from typing import NamedTuple

TAG = r'Local\TRR.Home.World.v9.thought'
MAGIC, NEAR = 0x33485454, 7                                 # 'TTH3'; [0] the one she speaks to, then the candidates
NOBODY = 0xffffffff
WORDS = struct.Struct('<160s160s')                          # English, Korean: 80 characters each
ASK = struct.Struct('<6IfI')                                # magic, tick, minute, flags, two overheard, seconds listened, the chapters she has finished (fame::finished)
MIND = struct.Struct('<If8B8B4B5bBHf3bB')                      # citizen, score, needs, feelings, stress energy mood why, bond, talks, minutes since
SEEN = struct.Struct('<f4B320s')                            # minutes ago, source, depth, feeling, strength, words
NEWS = struct.Struct('<fI4B320s')                           # minutes ago, from (number + 1), hops, about Lara, twist, 0, words
FAME = struct.Struct('<804s380s256s')                       # fame::facts, what he has heard, the first thing he says to her
ON, ONS = struct.Struct('<20sI'), 16                        # an occasion with somebody in the street now, the place he is nearest to
PERSON = MIND.size+320+4*SEEN.size+2*NEWS.size+FAME.size
AT_ON = ASK.size+NEAR*PERSON
AT_FRAME = AT_ON+ONS*ON.size
FRAME = struct.Struct('<II512s384s192s192s192s160s160s160s')
ASKS = AT_FRAME+FRAME.size
READY = struct.Struct('<II256s192s192s192s')                # citizen, language 0 en 1 ko, +256 she knows his name; first words, three questions
SHOWN = struct.Struct('<II12B4h')                           # serial, citizen, act then hear manner mien felt look next tone tells source state, voice
LINE = struct.Struct('<I384s')
MOVED = struct.Struct('<I5b3B8BfI')                         # citizen, scales, deed, promise, outcome, feelings, due, matter
WAIT = struct.Struct('<5I')                                 # citizen, from, to, place, why
BUDGET = struct.Struct('<8I')                               # state, hour, most, day, most, requests, share without a model, price class
GIVE = struct.Struct('<4I')                                 # magic, owner, moved so far, spare
MOVES, WAITS = 16, 16
AT_READY = ASKS+GIVE.size
AT_SHOWN = AT_READY+NEAR*READY.size
AT_BEAT = AT_SHOWN+SHOWN.size
AT_BREATH = AT_BEAT+SHOWN.size
AT_MORE = AT_BREATH+64                                      # a pair, a serial, spare; then four lines
AT_MOVED = AT_MORE+16+4*LINE.size
AT_WAIT = AT_MOVED+MOVES*MOVED.size
AT_BUDGET = AT_WAIT+WAITS*WAIT.size
SIZE = AT_BUDGET+BUDGET.size
assert PERSON == 3780 and FRAME.size == 1960 and ASKS == 28836 and SIZE == 37220
SLEEPING, LISTENING, WET, FOG, SNOW, KOREAN = 1, 2, 4, 8, 16, 32
HEARD = 64                                                  # times 1, 2, 4: what of her open car has gone round the town (small.HEARD)
TONES = 'plain warm merry dry curt cross low nervous proud tender'.split()
STATES = 'off ok low spent resting'.split()
PRICES = 'free plan cheap dear'.split()
WHY = dict(promise=1, seek=2, bring=3, avoid=4)
OUTCOMES = {'': 0, 'helped': 1, 'not_helped': 2, 'harmed': 3}


def wide(text, n):
    return text.encode('utf-16-le')[:n-2]


def text_of(raw):
    s = raw.decode('utf-16-le', 'replace').partition('\0')[0].strip()
    return s if s.isprintable() else ''


class Sample(NamedTuple):
    tick: int
    minute: int
    flags: int
    pair: tuple
    listened: float
    people: list                        # [(citizen, score, State, Bond, [memories], [News])]
    finished: int = 1 << 21             # chapters of the games Lara has finished, a bit each
    on: list = []                       # [(occasion, place)]: who is in town today, for small_hints.txt
    fame: dict = {}                     # {citizen: (1 no name, 2 the name, 3 the face; facts, what he has heard, the first thing he says)}
    car: dict = {}                      # {citizen: bits of small.CAR}, of her open car
    frame: object = None


def lines_of(raw):
    """The same of a text with line breaks; a line that is no text falls out."""
    text = raw.decode('utf-16-le', 'replace').split('\0')[0]
    return '\n'.join(w for w in (text_of(w.encode('utf-16-le')) for w in text.split('\n')) if w)


def read_ask(data):
    """What the game says, or None if it has said nothing yet."""
    from townsfolk.mind import Bond, MOODS, News, Seen, State
    magic, tick, minute, flags, a, b, listened, finished = ASK.unpack_from(data, 0)
    if magic != MAGIC or minute >= 1 << 24:
        return None
    people, fame, car = [], {}, {}
    for i in range(NEAR):
        at = ASK.size+i*PERSON
        k, score, *v = MIND.unpack_from(data, at)
        if k == NOBODY or k >= 0x10000 or max(v[:19]) > 100 or v[18] >= len(MOODS):
            continue
        why = data[at+MIND.size:at+MIND.size+320]
        state = State(tuple(v[0:8]), tuple(v[8:16]), v[16], v[17], MOODS[v[18]], text_of(why[:160]))
        since = v[27]
        bond = Bond(*(max(-100, min(100, q)) for q in v[20:25]), v[26], minute-since if since >= 0 else -1, *v[28:31], v[31]/100)
        if v[25] & 3 and v[25] < 64:
            car[k] = v[25] >> 2
            facts, tale, greet = FAME.unpack_from(data, ASK.size+(i+1)*PERSON-FAME.size)
            fame[k] = (v[25] & 3, lines_of(facts), text_of(tale), text_of(greet))
        seen, news = [], []
        at += MIND.size+320
        for j in range(4):
            ago, source, depth, feeling, strength, words = SEEN.unpack_from(data, at+j*SEEN.size)
            en = text_of(words[:160])
            if en:
                how = ('you saw', 'you heard', 'you were told', 'she told you', 'on the television news', 'in the Courier')[min(source, 5)]
                when = 'just now' if ago < 90 else 'earlier today' if ago < 1000 else f'{int(ago//1440) or 1} days ago'
                seen.append(Seen(f'{when} {how}: {en}' if depth < 3 else f'dimly, {how}: {en}', en, text_of(words[160:]), source, depth, feeling, ago))
        at += 4*SEEN.size
        for j in range(2):
            ago, who, hops, lara, _, _, words = NEWS.unpack_from(data, at+j*NEWS.size)
            en, ko = text_of(words[:160]), text_of(words[160:])
            if en:
                news.append((News(en, ko, '', '', minute-ago, bool(lara)), who-1 if who and who != NOBODY and hops else -1))
        people.append((k, score, state, bond, seen, news))
    on = [ON.unpack_from(data, AT_ON+i*ON.size) for i in range(ONS)]
    on = [(i.split(b'\0')[0].decode('ascii', 'replace'), place) for i, place in on if i[0]]
    serial, who, meta, line, *values = FRAME.unpack_from(data, AT_FRAME)
    frame = None
    if serial:
        fields = meta.partition(b'\0')[0].decode('ascii', 'replace').split('|')
        if len(fields) == 10 and text_of(line):
            situation, purpose, topic, opened, last, style, state, move, sources, offered = fields
            frame = dict(serial=serial, citizen=who, situation=situation, purpose=purpose, topic=topic,
                         open=opened, last=last, style=style, state=state, allowed=[move], line=text_of(line),
                         claims=list(zip(sources.split(), map(text_of, values[:3]))),
                         rows=list(zip(offered.split(), map(text_of, values[3:]))))
    return Sample(tick, minute, flags, (a, b), listened, people, finished, on, fame, car, frame)


def pack_ready(rows):
    """[(citizen, lang, first words, [three questions], whether she knows his name)], at most seven."""
    out = b''
    for k, lang, first, cards, *named in rows[:NEAR]:
        c = [wide(q, 192) for q in (list(cards)+['', '', ''])[:3]]
        out += READY.pack(k, int(lang == 'ko') | 256*bool(named and named[0]), wide(first, 256), *c)
    return out+READY.pack(NOBODY, 0, b'', b'', b'', b'')*(NEAR-min(NEAR, len(rows)))


def pack_shown(serial, k, shape, r, state=0):
    if shape is None:
        return bytes(SHOWN.size)
    speed, pitch, loud, pause = shape['voice']
    return SHOWN.pack(serial, k, shape['act'], shape['then'], shape['hear'], shape['manner'], shape['mien'], shape['felt'], shape['look'], ('stay', 'go', 'along').index(r.next),
                      TONES.index(r.tone) if r.tone in TONES else 0, r.tells, {'small': 2, 'large': 2}.get(r.source, 1), state, speed, pitch, loud, pause)


def pack_moved(e):
    from townsfolk.mind import DEEDS, FEELS
    from townsfolk.recall import SCALES
    clip = lambda v, lo, hi: int(max(lo, min(hi, v)))
    p = e.promise or {}
    kind = {'come': 'returned', 'bring': 'gift', 'help': 'help', 'ask': 'help', 'find': 'help'}.get(p.get('what'), 'promise_kept')
    return MOVED.pack(e.k, *(clip(e.scales.get(n, 0), -100, 100) for n in SCALES), DEEDS.index(e.deed if e.deed in DEEDS else 'talked'), DEEDS.index(kind) if p.get('by') == 'her' else 0, OUTCOMES.get(e.outcome, 0),
                      *(clip(e.feels.get(f, 0), 0, 100) for f in FEELS), float(p['due']) if p.get('by') == 'her' else float(e.to) if e.deed == 'revealed' else 0., e.matter & 0xffffffff)


class Wire:
    """The block, made by the companion. acquire and release are bridge.Channel's."""
    def __init__(self, channel=None, owner=1, buf=None):
        self.channel, self.owner = channel, owner
        self.buf = mmap.mmap(-1, SIZE, tagname=TAG, access=mmap.ACCESS_WRITE) if buf is None else buf
        self.buf[:] = bytes(SIZE)
        self.moved = 0
        self.last = None
        GIVE.pack_into(self.buf, ASKS, MAGIC, self.owner, 0, 0)

    def locked(self, what):
        if self.channel is None:
            return what()
        if not self.channel.acquire():
            return None
        try:
            return what()
        finally:
            self.channel.k.ReleaseMutex(self.channel.lock)

    def sample(self):
        """A Sample if the game has written since the last one, else None."""
        data = self.locked(lambda: bytes(self.buf[:ASKS]))
        s = read_ask(data) if data else None
        if s is None or self.last == s.tick:
            return None
        self.last = s.tick
        return s

    def put(self, at, raw):
        self.locked(lambda: self.buf.__setitem__(slice(at, at+len(raw)), raw))

    def ready(self, rows):
        self.put(AT_READY, pack_ready(rows))

    def shown(self, serial, k, shape, r):
        self.put(AT_SHOWN, pack_shown(serial, k, shape, r))

    def beat(self, serial, k, shape, r, breath):
        self.put(AT_BEAT, pack_shown(serial, k, shape, r)+wide(breath, 64).ljust(64, b'\0'))

    def more(self, serial, pair, lines):
        rows = [LINE.pack(k, wide(s, 384)) for k, s in lines[:4]]
        self.put(AT_MORE, struct.pack('<4I', *pair, serial, 0)+b''.join(rows)+LINE.pack(NOBODY, b'')*(4-len(rows)))

    def effects(self, rows):
        """Each into its place in the ring, then the count: the game takes what is new to it."""
        def write():
            for e in rows:
                at = AT_MOVED+self.moved % MOVES*MOVED.size
                self.buf[at:at+MOVED.size] = pack_moved(e)
                self.moved += 1
            GIVE.pack_into(self.buf, ASKS, MAGIC, self.owner, self.moved, 0)
        if rows:
            self.locked(write)

    def waits(self, rows):
        """[(citizen, from, to, place, why)]"""
        raw = b''.join(WAIT.pack(k, int(a), int(b), place, WHY[why]) for k, a, b, place, why in rows[:WAITS])
        self.put(AT_WAIT, raw+WAIT.pack(NOBODY, 0, 0, 0, 0)*(WAITS-min(WAITS, len(rows))))

    def budget(self, g):
        h, d = g.used()
        c = g.counts
        n = lambda v: min(0xffffffff, max(0, int(v)))
        self.put(AT_BUDGET, BUDGET.pack(STATES.index(g.state), n(h), n(g.hour), n(d), n(g.day), n(c['small']+c['large']+c['night']+c['overheard']), g.share, PRICES.index(g.price)))

    def close(self):
        self.locked(lambda: self.buf.__setitem__(slice(0, SIZE), bytes(SIZE)))
        if isinstance(self.buf, mmap.mmap):
            self.buf.close()

