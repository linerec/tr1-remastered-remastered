"""Open talks between the game and a model: the block they share (src/city_dialogue.h), and who sees to it.

The game writes a Word: which talk, whose turn, her words, what is about them. TalkDesk opens a line for the talk (talkline.py),
lets townsfolk.live hold every line against the record while it is still being written, and puts into Live what stands: up to four
beats of his with how he looks, three things she might say next, what he adds when she is silent, his goodbye, whether he goes.
world.py calls step() a dozen times a second; the model writes on a thread of its own, so nothing else ever waits for it, and no
request in the background can keep it waiting. The game answers by its own tables whenever nothing comes.
"""
import mmap
import struct
import threading
import time
from types import SimpleNamespace
from typing import NamedTuple

import thoughtwire
from talkline import Lines
from townsfolk import budget, guests, live, scenes
from townsfolk.prepared import Reply

TAG = r'Local\TRR.Home.World.v9.talk'
MAGIC = 0x314b4c54                                          # 'TLK1'
WORD = struct.Struct('<8I192s32s40s512s512s160s1024s96s')   # numbers, tags, purpose, event, her words, table, deed, can, did
CHOSEN = struct.Struct('<24s48sI')                         # name, to, beat (from zero)
ACTOR = struct.Struct('<If16s512s')                        # citizen, metres, role, can
SCENE = struct.Struct('<5I128s320s')                       # magic, serial, minute, place, flags, tags, event; then four Actor
DOES = struct.Struct('<I76s28s192s')                       # citizen, Chosen, Shown, line
ANSWERED = struct.Struct('<4I')                            # magic, serial, state, spare; then four Does
LIVE = struct.Struct('<12I')                                # magic, owner, can, talk, turn, state, next, beats, rows, the place she wants to get to (number + 1), what she has said to his request (1 yes 2 no), spare
AT_LIVE = WORD.size
AT_HOW = AT_LIVE+LIVE.size
AT_BEAT = AT_HOW+6*thoughtwire.SHOWN.size                   # four beats, what he adds, his goodbye
AT_ROW = AT_BEAT+6*384
AT_WILL = AT_ROW+3*160
AT_SCENE = AT_WILL+2*CHOSEN.size
AT_CAST = AT_SCENE+SCENE.size
AT_ANSWERED = AT_CAST+4*ACTOR.size
AT_DOES = AT_ANSWERED+ANSWERED.size
SIZE = AT_DOES+4*DOES.size
assert (AT_LIVE, AT_SCENE, AT_ANSWERED, SIZE) == (2600, 5752, 8364, 9580)
# FIRST: he has spoken to her; SILENT: he has said what he had ready; BEFORE: somebody stands before her, no talk yet; INSTEAD: the
# table's line was heard in the place of the last turn's, else it came beside it; GUEST: somebody of an occasion (guests.py): event
# is his name in the quest files, tags the rows of his that hold now, deed what he is called; citizen is ALIEN if the town's book does not have him.
# HOME, beside GUEST: one of the people round the house, whom residents.json has; turn 0 is his to open, tags are those below
# WALKED and BROKE stand without ON, for a second and a half after a talk: she has walked away from him while he was thinking or speaking;
# she has ended it before he had answered.
KOREAN, ON, FIRST, SILENT, TYPED, BEFORE, INSTEAD, GUEST, HOME, WALKED, BROKE = 1, 2, 4, 8, 16, 32, 64, 128, 256, 512, 1024
ALIEN = 0xff00
NOTHING, WRITING, WHOLE, FAILED = range(4)

TAGS = {'walking': 'You were walking past on your way somewhere, and she has stopped you.', 'hurry': 'You are in a hurry.', 'wet': 'She is dripping wet from head to foot.', 'hurt': 'She is hurt, and one can see it.',
        'working': 'You are at work, and there is something to be done.', 'keeper': 'You stand behind your counter; she has come in as a customer may.', 'carrying': 'You have your arms full.', 'reading': 'You were reading.', 'child': 'You have a child by the hand.',
        'drunk': 'You have had a few.', 'oncar': 'She is standing on the roof of a car.', 'stop': 'You are waiting for the bus.', 'bench': 'You are sitting on a bench.', 'queue': 'You are standing in a queue.', 'counter': 'You are at a counter.',
        'pub': 'You are in the pub.', 'shelter': 'You are standing out of the rain.', 'lift': 'You are in a lift with her.', 'train': 'You are sitting in the underground.', 'again': 'She has stopped you a second time within a minute.',
        'photo': 'Somebody has his camera out.', 'dark': 'It is dark already.'}
WHY = {'autograph': 'You admire her; it cost you some courage to walk up to her, and you want her autograph.', 'photograph': 'You admire her and would like a photograph with her.', 'is_it_you': 'You think you know her face, but are not sure from where.',
       'are_you_ok': 'You have seen what happened to her and want to know if she is all right.', 'offer_dry': 'She is dripping wet and you want to help.', 'why_did_you': 'You have just watched her do that, and you must know why.',
       'sit_down': 'She looks hurt; you want her to sit down.', 'come_down': 'She stood somewhere high up and you were frightened for her.', 'put_it_away': 'She had a gun in her hand in the open street.', 'scold': 'You do not hold with what she has just done, and you tell her so.',
       'that_is_mine': 'What she is meddling with is yours.', 'stop_that': 'She keeps doing that, and you have had enough of it.', 'can_i_help': 'She looks lost and you want to help.', 'thank': 'You owe her thanks.', 'praise': 'You have seen what she did, and it was good.',
       'tell_her': 'You have news you think she should have.', 'ask_her_help': 'You have a worry and think she could help.', 'ask_her_way': 'You are a visitor and have lost your way.', 'take_it_up': 'She has wronged you, and you take it up with her.',
       'you_said': 'What she has told you and what she has told somebody else do not go together.', 'say_hello': 'You know her a little and like her.', 'give_room': 'Somebody is lying hurt and she stands in the way of those who help.',
       'who_saw': 'Something has happened and you ask who saw it.', 'calm_down': 'People are upset and you want it quiet.', 'whose_child': 'A child stands there alone and you want to know whose it is.'}

# The thing in the fog (the game's sea_play.inl says who knows what): sea_PS_HHMM, piece and what he says of it, as in sea_tale.h; the hour of the tide.
SEA = (('to see it you go right out to the end of the mole, past the lighthouse, and look where there is nothing', 'it is the far end of the pier, the last railing, where the anglers will not stand any more',
        'it is the old lifeboat slip, where it runs down into the water', 'it is the foot of the last steps down to the beach, past the putting green, with the town behind you',
        'it is by the net lofts, where the quay is lowest and nobody ties up at night'),
       ('it comes the hour before it gets light, never after', 'it comes after the last bus, midnight till two', 'it comes just when the lamps come on along the front',
        'it comes when the tide turns in the dark, tonight at about {}'),
       ('you have to stand quite still and look out until it has looked at you', 'you have to pay it: a coin in the water', 'you have to turn your back on the sea and wait till the gulls stop',
        'you have to walk the last bit, never run', 'you have to knock three times, slowly, and wait for the fourth', 'when the fog horn is done you have to call back'))


def sea(tags):
    t = next((t for t in tags if t.startswith('sea_')), '')
    if t == 'sea_later':
        return 'The thing in the fog, the Landlord ("집주인" in Korean), has just been. If she asks, you only say: not now, leave it a few days.'
    if t == 'sea_quay':
        return 'If she asks about something in the fog: you keep away from the water; she should ask those who are out by the sea in all weathers.'
    if t == 'sea_none':
        return 'If she asks about something in the fog: fog, mostly. You do not hold with that talk.'
    b = t.split('_')
    if len(b) < 3 or len(b[1]) != 2 or not (b[1] + b[2]).isdigit() or len(b[2]) != 4 or int(b[1][0]) > 2 or int(b[1][1]) >= len(SEA[int(b[1][0])]):
        return ''
    piece = SEA[int(b[1][0])][int(b[1][1])].format(f'{(int(b[2][:2]) + 11) % 12 + 1}.{b[2][2:]}')
    old = 'Along this shore an old thing is told: when the fog stands, something very large walks out there. People call it the Landlord ("집주인" in Korean). You half believe it and lower your voice over it. '
    if b[-1] == 'told':
        return old + f'You have told her already the one thing you know: {piece}. More you do not know.'
    return old + (f'The one thing you know of it: {piece}. If the talk touches the sea, the fog, the night, the harbour or what is new here, let it slip once, in your own words, naming the Landlord and exactly that; '
                  'otherwise leave it. You know nothing else of it: not the rest of how it is done, and say so if she asks; others by the water may.')


# With these he wants something she can grant or refuse.
ASKS = ('autograph', 'photograph', 'offer_dry', 'sit_down', 'come_down', 'put_it_away', 'stop_that', 'can_i_help', 'ask_her_help', 'ask_her_way', 'give_room')


class Word(NamedTuple):
    talk: int
    turn: int
    citizen: int
    flags: int
    heard: int
    minute: int
    place: int
    tags: tuple
    purpose: str
    event: str
    text: str
    table: str
    deed: str
    can: str = ''
    did: str = ''


class Actor(NamedTuple):
    citizen: int
    metres: float
    role: str
    can: str


class Scene(NamedTuple):
    serial: int
    minute: int
    place: int
    flags: int
    tags: tuple
    event: str
    cast: tuple


def narrow(raw):
    return raw.partition(b'\0')[0].decode('utf8', 'replace')


def read_scene(data):
    magic, serial, minute, place, flags, tags, event = SCENE.unpack_from(data)
    if magic != MAGIC or not serial or minute >= 1 << 24:
        return None
    cast = []
    for i in range(4):
        k, metres, role, can = ACTOR.unpack_from(data, SCENE.size+i*ACTOR.size)
        cast.append(Actor(k, metres, narrow(role), narrow(can)))
    return Scene(serial, minute, place, flags, tuple(narrow(tags).split()), thoughtwire.text_of(event), tuple(cast))


def chosen(w):
    return CHOSEN.pack(w.name.encode(), w.to.encode(), w.beat)


def holds(w):
    return {int(t[1:]) for t in w.tags if t[:1] == 'a' and t[1:].isdigit()}


def read_word(data):
    magic, talk, turn, k, flags, heard, minute, place, tags, purpose, event, text, table, deed, can, did = WORD.unpack_from(data, 0)
    if magic != MAGIC or minute >= 1 << 24 or k != thoughtwire.NOBODY and k >= 0x10000:
        return None
    return Word(talk, turn, k, flags, heard, minute, place, tuple(narrow(tags).split()), narrow(purpose), narrow(event),
                *map(thoughtwire.text_of, (text, table, deed)), narrow(can), narrow(did))


class TalkWire:
    def __init__(self, channel=None, owner=1, buf=None):
        self.channel, self.owner = channel, owner
        self.buf = mmap.mmap(-1, SIZE, tagname=TAG, access=mmap.ACCESS_WRITE) if buf is None else buf
        self.buf[:] = bytes(SIZE)
        self.last = None

    locked = thoughtwire.Wire.locked

    def word(self):
        data = self.locked(lambda: bytes(self.buf[:WORD.size]))
        return read_word(data) if data else None

    def scene(self, last):
        def new():
            magic, serial = struct.unpack_from('<II', self.buf, AT_SCENE)
            if magic == MAGIC and serial and serial != last:
                return bytes(self.buf[AT_SCENE:AT_ANSWERED])
        data = self.locked(new)
        return read_scene(data) if data else None

    def answer(self, serial, state, cast):
        raw = ANSWERED.pack(MAGIC, serial, state, 0)
        empty = DOES.pack(thoughtwire.NOBODY, b'', b'', b'')
        raw += b''.join(cast.get(i, empty) for i in range(4))

        def put():
            if struct.unpack_from('<II', self.buf, AT_SCENE) == (MAGIC, serial):
                self.buf[AT_ANSWERED:SIZE] = raw
            return True
        return self.locked(put)

    def give(self, can, talk=0, turn=0, state=NOTHING, nxt='stay', beats=(), rows=(), silent=None, bye=None, goal=-1, settled='', will=()):
        """beats, silent, bye: (line, SHOWN packed). Written only if it is not what stands there already."""
        how, words = b'', b''
        for q in (list(beats)[:4]+[None]*4)[:4]+[silent, bye]:
            how += q[1] if q else bytes(thoughtwire.SHOWN.size)
            words += thoughtwire.wide(q[0], 384).ljust(384, b'\0') if q else bytes(384)
        raw = LIVE.pack(MAGIC, self.owner, int(can), talk, turn, state, ('stay', 'go', 'along').index(nxt), len(beats[:4]), len(rows[:3]), goal+1, ('', 'yes', 'no').index(settled), 0)+how+words
        raw += b''.join(thoughtwire.wide(r, 160).ljust(160, b'\0') for r in (list(rows)+['']*3)[:3])
        raw += b''.join(chosen(w) for w in will[:2]).ljust(2*CHOSEN.size, b'\0')
        if raw != self.last:
            def put():
                self.buf[AT_LIVE:AT_SCENE] = raw
                return True
            if self.locked(put):
                self.last = raw

    def close(self):
        self.locked(lambda: self.buf.__setitem__(slice(0, SIZE), bytes(SIZE)))
        if isinstance(self.buf, mmap.mmap):
            self.buf.close()


class TalkDesk:
    SPARE = 600.                                            # seconds after a talk that a line is kept ready for the next

    def __init__(self, desk, lines, wire, clock=time.monotonic):
        self.desk, self.lines, self.wire, self.clock = desk, lines, wire, clock
        self.talk = self.line = self.word = None
        self.no, self.turn = 0, -1                          # the talk and the turn that are being seen to
        self.job, self.why = None, ''                       # what the thread is writing into
        self.state, self.spoke, self.new = NOTHING, -1e9, None
        self.serial, self.answer = 0, None
        self.beats, self.silent, self.bye = [], None, None

    @property
    def writing(self):
        return self.job is not None

    def able(self):
        """A signed-in plan and a model on this PC are watched by their tokens alone; with a key a talk is one request of the owner's limit."""
        d = self.desk
        if d.director is None or d.director.provider is None or d.gov.silent:
            return False
        return d.gov.price in (budget.FREE, budget.PLAN) or bool(self.no) or d.director.calls < d.director.limit

    # ------------------------------------------------------------------------------------------------ the line
    def send(self, text):
        line, job = self.line, SimpleNamespace(text='', over=None, why='', size=budget.tokens(text))

        def work():
            try:
                whole = line.say(text, lambda t: setattr(job, 'text', t))
                job.text, job.over = whole, True
            except Exception as e:                          # noqa: BLE001  whatever it was, the game has its own answer
                job.why, job.over = str(e) or type(e).__name__, False
        self.job, self.state = job, WRITING
        self.desk.gov.begin(self.word.citizen)
        threading.Thread(target=work, daemon=True).start()

    def how(self, w):
        if w.flags & GUEST and not w.flags & HOME:          # one of the town's people with a part in an occasion: that is his too
            own = guests.lines(w.event, 'ko' if w.flags & KOREAN else 'en', holds(w)) if w.citizen != ALIEN and self.turn == w.turn and not self.talk.turns else []
            return ['These lines are yours as well, they are what you are here for today; do not say one again word for word unless she asks that very thing: '+' '.join(own)] if own else []
        facts = [TAGS[t] for t in w.tags if t in TAGS]
        if w.deed:
            facts.append(f'You have just seen this, both of you: {w.deed}.')
        if tale := sea(w.tags):
            facts.append(tale)
        return facts

    def begin(self, w):
        lang = 'ko' if w.flags & KOREAN else 'en'
        self.no, self.turn = w.talk, w.turn
        place = w.place if w.place < len(self.desk.city.folk.places) else None
        before, opens = self.desk.store.apart.get(w.event, ()), ''
        if w.flags & HOME:
            self.desk.mind.around = getattr(self.desk.director, 'near', {})
            self.talk = guests.Neighbour(self.desk.mind, w.event, w.citizen, w.deed or w.event, lang, w.minute, self.desk.weather(), guests.about(self.desk.director, w.event), before)
            opens = self.talk.opens()
        elif w.citizen == ALIEN:
            self.talk = guests.Guest(self.desk.mind, w.event, w.citizen, w.deed or w.event, lang, w.minute, self.desk.weather(), holds(w), before)
        else:
            self.talk = live.Talk(self.desk.mind, w.citizen, lang, w.minute, self.desk.weather(), place)
            if w.flags & GUEST:
                self.talk.allowed = guests.OCCASION
        self.talk.wants = bool(w.flags & FIRST and w.purpose in ASKS)
        self.line = self.lines.open(live.RULES)
        self.desk.director.calls += self.desk.gov.price not in (budget.FREE, budget.PLAN)
        self.clear()
        if w.turn == 0:
            self.send(self.talk.open(WHY.get(w.purpose, 'You have spoken to her first.') if w.flags & FIRST else opens, w.text if w.flags & FIRST else '', self.how(w), w.can, w.did))
        else:
            self.send(self.talk.turn(w.text, table=w.table, facts=self.how(w), instead=False, can=w.can, did=w.did))

    def clear(self):
        self.beats, self.silent, self.bye = [], None, None

    def go_on(self, w):
        """Her next words, on the line that is open; on a new one if that has broken."""
        self.turn = w.turn
        if self.line is None or getattr(self.line, 'shut', False) or not getattr(self.line, 'alive', True):
            self.line = self.lines.open(live.RULES)
            self.talk.reopen()
        self.clear()
        news = [TAGS['wet']] if 'wet' in w.tags and 'wet' not in (self.word.tags if self.word else ()) else []
        self.word = w
        self.send(self.talk.turn(w.text, w.minute, self.desk.weather(), news, bool(w.flags & SILENT), w.table, self.how(w), bool(w.flags & INSTEAD), w.can, w.did))

    def finish(self, w=None):
        """w: the game's last word on this talk, if it has one: she may have gone in the middle of it."""
        if self.line is not None:
            self.line.close()                               # and nothing more is written, or paid for
        how = w.flags & (WALKED | BROKE) if w is not None and w.talk == self.no else 0
        if self.job is not None and self.talk is not None:  # what he said is said
            self.desk.gov.end(self.talk.k, True, self.job.size, budget.tokens(self.job.text))
            if not how:
                self.talk.end_turn()
        if how and self.talk is not None:
            self.talk.broken(bool(how & WALKED), w.heard if w.turn == self.turn else 0)
            self.desk.item = self.talk.k
        if isinstance(self.talk, guests.Guest):
            self.talk.remember(self.desk.store.apart)
            self.desk.store.save()
        self.talk = self.line = self.job = None
        self.no, self.turn, self.state = 0, -1, NOTHING
        self.clear()
        self.spoke = self.clock()
        self.desk.store.flush()

    # ------------------------------------------------------------------------------------------------ one incident
    def incident(self):
        """One question on the small desk. Its answer never blocks a talk or overwrites a later incident."""
        if self.answer and self.wire.answer(*self.answer):
            self.answer = None
        scene = self.wire.scene(self.serial)
        if scene is None:
            return
        self.serial = scene.serial
        self.answer = scene.serial, FAILED, {}
        d = self.desk
        if not scene.event or not d.allowed(-1, 0):
            return
        weather = d.weather()
        crowd = scenes.Crowd(d.mind, scene, 'ko' if scene.flags & KOREAN else 'en', weather)
        if not crowd.parts:
            return
        req = crowd.request()
        if not d.allowed(-1, budget.tokens(req['system'])+budget.tokens(req['user'])+300):
            return

        def landed(raw):
            if self.serial != scene.serial:
                return
            self.answer = scene.serial, FAILED, {}
            cast = {}
            for i, k, what, reply in crowd.answers(raw):
                shape = d.mind.shape(d.mind.folk[k], scene.minute, reply, weather)
                how = thoughtwire.pack_shown(scene.serial, k, shape, reply)
                cast[i] = DOES.pack(k, chosen(what), how, thoughtwire.wide(reply.line, 192))
            if cast:
                self.answer = scene.serial, WHOLE, cast

        # The crowd has its own governor key. A talk with one of them may open in the meantime.
        d.send('scene', -1, req, landed)
        self.answer = scene.serial, WRITING, {}

    # ------------------------------------------------------------------------------------------------ every sample
    def shown(self, beat):
        d, t = self.desk, self.talk
        if t.p is None:                                     # his face is the game's affair
            return beat.line, bytes(thoughtwire.SHOWN.size)
        r = Reply(beat.line, beat.tone, beat.act, source='small')
        return beat.line, thoughtwire.pack_shown(self.no, t.k, d.mind.shape(t.p, t.minute, r, t.weather), r)

    def take(self, final):
        for kind, x in self.talk.feed(self.job.text, final):
            if kind == 'say':
                self.beats.append(self.shown(x))
            elif kind == 'silent':
                self.silent = self.shown(x)
            elif kind == 'bye':
                self.bye = self.shown(x)

    def landed(self):
        """The model has written its last word of this turn, or has failed."""
        job, t = self.job, self.talk
        good = job.over
        if good:
            self.take(True)
        else:
            self.why = job.why
        self.job = None
        sent, kept, written = getattr(self.line, 'used', None) or (job.size if good else 0, 0, budget.tokens(job.text) if good else 0)
        self.desk.gov.end(t.k, bool(good), sent, written, kept)
        if not good:
            if self.line is not None:
                self.line.close()
                self.line = None
        elif not t.beats and t.first_why and not t.tried:   # his answer could not stand: once more, and he is told why
            self.send(t.again())
            return
        ok = good and (t.beats or t.rows and not t.text)
        self.state = WHOLE if ok else FAILED
        if ok:
            t.end_turn()
            self.desk.item = t.k
            if self.desk.director is not None:
                self.desk.director.ai_lines = getattr(self.desk.director, 'ai_lines', 0)+1

    def step(self):
        """True while a model writes."""
        self.incident()
        w = self.wire.word()
        if self.talk and w and w.talk == self.no and w.citizen == self.talk.k:
            self.talk.notice(w.did, w.minute)
        able = self.able()
        if w is None or not w.flags & ON or not w.talk:
            if self.no:
                self.finish(w)
            if able and (w is not None and w.flags & BEFORE or self.clock()-self.spoke < self.SPARE):
                self.lines.warm(live.RULES)
            else:
                self.lines.rest()
            self.wire.give(able)
            return self.writing
        if self.no and w.talk != self.no:
            self.finish()
        if self.writing:
            if self.job.over is not None:
                self.landed()
            elif self.job.text:
                self.take(False)
        elif w.talk != self.no:
            now = self.clock()                              # who he is to her comes by the other block: a moment for that
            if self.new is None or self.new[0] != w.talk:
                self.new = w.talk, now
            if w.citizen not in self.desk.near and w.citizen != ALIEN and now-self.new[1] < .5:
                return False
            if able and (w.citizen < len(self.desk) or w.citizen == ALIEN and w.flags & GUEST):
                self.word = w
                try:
                    self.begin(w)
                except Exception as e:                      # noqa: BLE001
                    self.why, self.no, self.turn, self.state = str(e), w.talk, w.turn, FAILED
            else:
                self.no, self.turn, self.state = w.talk, w.turn, FAILED
        elif w.turn != self.turn:
            if able and self.talk is not None:
                try:
                    self.go_on(w)
                except Exception as e:                      # noqa: BLE001
                    self.why, self.turn, self.state = str(e), w.turn, FAILED
            else:
                self.turn, self.state = w.turn, FAILED
        t = self.talk
        self.wire.give(able, self.no, self.turn, self.state, t.next if t else 'stay', self.beats, t.rows if t else (), self.silent, self.bye, t.goal if t else -1, t.settled if t else '',
                       t.will if t and self.state != FAILED else ())
        return self.writing

    def close(self):
        if self.line is not None:
            self.line.close()
        self.lines.close()
        self.wire.close()


def make(desk, provider, model, channel, owner):
    """A TalkDesk for that provider, or None if it cannot hold a talk. model: only if the owner has chosen one."""
    if provider is None:
        return None
    lines = Lines(provider, model)
    return TalkDesk(desk, lines, TalkWire(channel, owner)) if lines.kind else None
