"""The desk of Kingsmere with a mind behind it: citizens.Desk, and what lies between a question and its answer.

world.py calls step() a dozen times a second with the question the game shows, or None. Between questions the desk gets ready
for the few people she may speak to, listens in on two who talk, lets a night go by, and keeps the store. One request is out at
any time, for whoever it is; nobody waits for it but the one who was asked, and he has a breath and a look for that.

In the companion's window:  @k04217 question    1 2 3 (one of the three offered)    /budget    /night    /mind @k04217
"""
import re
import threading
import time

import citizens
import thoughtwire
from townsfolk import budget, overheard
from townsfolk.night import Night
from townsfolk.recall import Store
from townsfolk.prepared import night_does
from townsfolk.thought import Job, Reply, Thinker

WAITED = 3.                                                 # real seconds a candidate stands there before prefetching may think of him
# Real seconds after which one who waits for a model says something, says something more, and answers without it: nobody stands there and is silent.
PATIENCE = (2.6, 6., 11.)


def memory_file():
    """Beside the talks of citizens.py, whose file it can read."""
    p = citizens.memory_file()
    return p.with_name('kingsmere_minds.json') if p else None


class Desk(citizens.Desk):
    def __init__(self, path, director=None, memory=None, kind='offline', large=None, hour=None, day=None, prefetch=False, wire=None, clock=time.time):
        store = Store(memory)
        super().__init__(path, director, store)
        provider = director.provider if director is not None else None
        self.gov = budget.Governor(store, kind if provider else 'offline', getattr(provider, 'model', ''), hour, day, clock)
        self.store = store
        self.mind = Thinker(self.city, store, self.gov)
        self.mind.large, self.mind.prefetch = large is not None, prefetch
        self.large = large
        self.night, self.pairs = Night(self.mind), overheard.Overheard(self.mind)
        self.mind.prepared.scene_heard = lambda p, minute, lang: overheard.hearsay(self.mind, p, minute, lang)
        self.frame = None
        self.wire = wire
        if wire is not None:                                # two seconds, beside the first talk
            threading.Thread(target=self.mind.ties.load, daemon=True).start()
        self.shape = self.beat = None                       # how the last answer looks, and the breath before it
        self.minute = self.saved = self.swept = 0
        self.near, self.since, self.listening, self.asleep, self.brief_at = [], {}, None, False, 0
        self.flags, self.now_asked = 0, None
        self.item = None                                    # the citizen the companion's window is speaking to
        self.gave = None
        self.asked_at, self.breaths, self.now = 0., 0, 0.

    # ------------------------------------------------------------------------------------------------ requests
    def busy(self):
        return self.pending is not None or self.director is None or self.director.pending is not None

    def allowed(self, k, size, matters=False):
        return self.provider() is not None and not self.busy() and self.gov.may(k, size, matters)

    def send(self, kind, k, scene, what, big=False):
        """Hand a request to the one worker. what is given back with the answer."""
        scene['thought'] = True
        provider = self.large if big and self.large else self.provider()
        self.director.calls += 1
        self.gov.begin(k)
        self.gov.counts[kind] = self.gov.counts.get(kind, 0)+(kind in ('night', 'overheard', 'prefetch', 'scene'))
        self.pending = self.director.executor.submit(provider, scene), kind, k, scene, what

    @staticmethod
    def raw(future):
        try:
            result = future.result()
            return result[0]['raw'] if result else None
        except Exception:                                   # noqa: BLE001  whatever it was, there is an answer without it
            return None

    def landed(self, lang):
        """What the worker brought, given to whom it is for. An Answer if she still stands there."""
        future, kind, k, scene, what = self.pending
        self.pending = None
        raw, used = self.raw(future), budget.usage(scene.get('used'))
        if kind == 'talk':
            r, job = what
            if self.gone(r):                                # she has walked on: paid for, so it is kept for another day
                self.mind.finish_late(job, raw, used)
                return None
            reply = self.mind.finish(job, raw, used)
            if self.director is not None:
                self.director.ai_lines = getattr(self.director, 'ai_lines', 0)+(reply.source in ('small', 'large'))
            return self.said(r, job.lang, reply)
        sent, kept, written = used or (budget.tokens(scene['system'])+budget.tokens(scene['user']) if raw else 0, 0, budget.tokens(raw) if raw else 0)
        self.gov.end(k, bool(raw), sent, written, kept)
        if kind == 'scene':
            what(raw)
        elif kind == 'overheard':
            if self.pairs.finish(what, raw) and self.pairs.more and self.wire:
                self.wire.more(self.done, *self.pairs.more)
        elif kind == 'night':
            who, minute = what
            self.night.finish(who, minute, raw)
        elif kind == 'prefetch' and raw:
            self.mind.first_line(k, what, raw)
        return None

    def gone(self, r):
        return self.now_asked is None or self.now_asked.serial != r.serial or r.serial == self.done

    # ------------------------------------------------------------------------------------------------ every sample
    def step(self, r, lang, now):
        """The answer that is ready, or None."""
        self.now_asked = r
        self.lang, self.now = lang, now
        if self.wire:
            self.exchange(lang, now)
        if r is not None and r.minute:
            self.minute = r.minute
        answer = self.landed(lang) if self.pending and self.pending[0].done() else None
        if answer:
            return answer
        fresh = r is not None and r.serial and r.serial != self.done and 0 <= r.citizen < len(self)
        waiting = self.pending is not None and self.pending[1] == 'talk' and r is not None and self.pending[4][0].serial == r.serial
        if waiting and fresh:
            return self.wait(r, lang, now)
        if fresh and not waiting:
            return self.listen(r, lang, now) if r.flags & citizens.LISTEN else self.ask(r, lang)
        if not waiting:
            self.background(lang, now, r is not None and bool(r.flags & citizens.LISTEN))
        return None

    def wait(self, r, lang, now):
        """While a model writes: he thinks aloud, looks away, and after a while he answers by himself. What comes later is kept for another day."""
        job, since = self.pending[4][1], now-self.asked_at
        p = self.city.folk[r.citizen]
        if since >= PATIENCE[2]:
            if 'frame' in job.scene:
                return self.said(r, lang, Reply(job.scene['frame']['line']))
            here = job.place if job.place is not None and 0 <= job.place < len(self.city.folk.places) else None
            self.gov.counts['waited'] = self.gov.counts.get('waited', 0)+1
            return self.said(r, lang, self.mind.done(p, job.minute, lang, job.text, self.mind.alone(p, job.minute, lang, job.text, job.weather, here), job.weather))
        n = sum(since >= t for t in PATIENCE[:2])
        if n > self.breaths and self.wire:
            self.breaths = n
            line = self.mind.prepared.small.line(p, ('think', 'think_on')[n-1], r.minute, lang, r.weather)
            shown = self.mind.shape(p, r.minute, Reply('', 'plain', ('think', 'look_away')[n-1]), r.weather)
            if line:
                self.beat = line, shown
                self.wire.beat(r.serial, r.citizen, shown, Reply(''), line)
        return None

    def ask(self, r, lang):
        text = ' '.join(r.text.split())
        if not text or not text.isprintable() or len(text) > 240:
            return None
        self.pairs.leave()
        place = r.place if r.place < len(self.city.folk.places) else None
        k = r.citizen
        self.gov.off = self.gov.kind == 'offline' or self.provider() is None        # the owner's own limit of requests is a limit too
        blocked = self.busy()
        if blocked:
            self.gov.flying.setdefault(k, self.gov.clock())
        if self.frame and (self.frame['serial'], self.frame['citizen']) == (r.serial, k):
            got = Reply(self.frame['line']) if blocked else self.mind.panel(r, lang, self.frame)
        else:
            got = self.mind.plan(k, r.minute, lang, text, r.weather, place)
        if blocked and (self.pending is None or self.pending[2] != k):
            self.gov.flying.pop(k, None)
        if isinstance(got, Job):
            p = self.city.folk[k]
            breath, act = self.mind.prepared.beat(p, r.minute, lang)
            shown = self.mind.shape(p, r.minute, Reply('', 'plain', act), r.weather)
            self.beat = breath, shown
            if self.wire:
                self.wire.beat(r.serial, k, shown, Reply(''), breath)
            self.asked_at, self.breaths = self.now, 0
            self.send('talk', k, got.scene, (r, got), got.big)
            return None
        return self.said(r, lang, got)

    def said(self, r, lang, reply):
        """The Answer for the wire, and beside it how it looks, what comes next, what it has moved."""
        p = self.city.folk[r.citizen]
        self.shape = self.mind.shape(p, r.minute, reply, r.weather)
        self.gave = reply
        framed = self.frame and self.frame['serial'] == r.serial
        if not framed:
            self.mind.prepared.suggest(p, r.minute, lang, r.weather)
        if self.wire:
            self.wire.shown(r.serial, r.citizen, self.shape, reply)
            if framed:
                self.wire.ready([(r.citizen, lang, reply.line, [text for _, text in self.frame['rows']])])
            else:
                self.offer(lang, first=r.citizen)
        self.item = r.citizen
        self.done = r.serial
        self.answer = citizens.Answer(r.serial, r.citizen, 2 if reply.source in ('small', 'large') else 1, self.mind.minds.trust(p, r.minute), self.city.folk.full(r.citizen, lang), ((r.citizen, reply.line),))
        return self.answer

    def built_in(self, r, lang):
        return self.said(r, lang, self.mind.plan(r.citizen, r.minute, lang, r.text, r.weather, None))

    def listen(self, r, lang, now):
        """Two of them: what they have ready; the rest is background()'s, if she stays."""
        if not 0 <= r.partner < len(self) or r.partner == r.citizen:
            return None
        lines = tuple(self.pairs.begin(r.citizen, r.partner, r.minute, lang, r.weather, now))
        self.done = r.serial
        self.answer = citizens.Answer(r.serial, r.citizen, 1, 0, self.city.folk.full(r.citizen, lang), lines[:4])
        return self.answer

    # ------------------------------------------------------------------------------------------------ between questions
    def background(self, lang, now, listening):
        """At most one small thing each time, so a question never waits for it."""
        if self.minute-self.swept >= 30 or self.minute < self.swept:
            self.swept = self.minute
            self.mind.day_over(self.minute)
            if self.wire:
                self.wire.waits(self.plans())
            return
        on = self.pairs.on
        if on and self.pairs.due(now, listening or self.listening == on['pair']):
            scene = self.pairs.scene()
            if self.allowed(self.pairs.on['pair'][0], self.pairs.size(scene)):
                self.pairs.on['asked'] = True
                self.send('overheard', self.pairs.on['pair'][0], scene, dict(self.pairs.on))
                return
            self.pairs.on['asked'] = True                   # not now, and not every tenth of a second again
        if self.near and now-self.brief_at > .3:
            self.brief_at = now
            k = min(self.near, key=lambda k: self.mind.briefs.get(k, {'minute': -9})['minute'])
            self.mind.brief(k, self.minute, lang, self.weather())
            if self.wire:
                self.offer(lang)
            self.maybe_prefetch(lang, now)
        if now-self.saved > 5:
            self.saved = now
            self.store.flush()

    def maybe_prefetch(self, lang, now):
        """Only if the owner has said so: the best candidate's first words written before she speaks. About 1,150 tokens each time."""
        if not self.mind.prefetch or not self.near:
            return
        k = self.near[0]
        q = self.mind.briefs.get(k)
        if q and not q.get('written') and now-self.since.get(k, now) > WAITED and self.allowed(k, budget.tokens(q['scene']['system'])+budget.tokens(q['scene']['user'])+120):
            q['written'] = True
            self.send('prefetch', k, self.mind.first_scene(k, self.minute, lang, self.weather()), (self.minute, lang))

    def weather(self):
        return ', '.join(w for bit, w in citizens.WEATHER if self.flags & bit)

    def exchange(self, lang, now):
        """What the game has said since last time: who is near and how they are, whether she sleeps, whom she listens to."""
        s = self.wire.sample()
        if s is None:
            return
        self.frame = s.frame
        self.minute, self.flags = s.minute, s.flags
        self.mind.finished = s.finished
        self.mind.her.update(s.fame)
        self.mind.prepared.small.on = s.on
        self.mind.prepared.small.car.update(s.car)
        self.mind.prepared.small.car_talk = s.flags//thoughtwire.HEARD & 7
        m, near = self.mind.minds, []
        for i, (k, score, state, bond, seen, news) in enumerate(s.people):
            if k >= len(self):
                continue
            rows = []
            for n, who in news:
                p = self.city.folk[k]
                name = [self.city.folk.called(p, who, l) for l in ('en', 'ko')] if 0 <= who < len(self) else ['', '']
                rows.append(n._replace(source=name[0], source_ko=name[1]))
            m.feed(k, s.minute, state, bond, seen, rows)
            if i or k not in near:
                near.append(k)
        near = list(dict.fromkeys(near))[:Thinker.PEOPLE+1]
        for k in near:
            self.since.setdefault(k, now)
        self.since = {k: v for k, v in self.since.items() if k in near}
        self.near = near
        self.mind.ties.earshot = near[:7]
        self.listening = s.pair if s.flags & thoughtwire.LISTENING else None
        asleep = bool(s.flags & thoughtwire.SLEEPING)
        if asleep and not self.asleep:
            self.sleep(lang)
        self.asleep = asleep
        self.wire.effects([e for e in self.mind.effects if e.deed not in ('promise_kept', 'promise_broken')])     # the game counts those itself, from promised() and talked()
        self.mind.effects = []
        self.wire.budget(self.gov)

    def offer(self, lang, first=None):
        """First words and three questions for everybody near, the one she speaks to on top."""
        rows = []
        for k in dict.fromkeys(([first] if first is not None else [])+self.near):
            cards = self.mind.prepared.offered.get(k)
            q = self.mind.briefs.get(k)
            named = k in self.mind.store.more and 'named' in self.mind.store.of(k)['w']
            if cards or q or named:
                rows.append((k, lang, q['first'].line if q else '', [c.text for c in cards or (q['cards'] if q else ())], named))
        self.wire.ready(rows)

    def plans(self):
        """Who will look out for her: promises first, then what a night has decided."""
        rows = [(k, a, b, place, 'promise') for k, a, b, place in self.mind.waits(self.minute)]
        for k in self.store.more:
            do = night_does(self.store, k, self.minute)
            if do in ('seek', 'bring', 'avoid'):
                rows.append((k, self.minute, self.minute//1440*1440+1300, 0, do))
        return rows

    def sleep(self, lang='en'):
        """She lies down: one request for all she met today, else each by rules. True if a model is asked."""
        scene, who = self.night.scene(self.minute, lang)
        if not who:
            return False
        if self.allowed(who[0], self.night.size(scene, who), True):
            self.send('night', who[0], scene, (who, self.minute))
            return True
        self.night.finish(who, self.minute, None)
        return False

    def close(self):
        self.store.flush()
        if self.wire:
            self.wire.close()

    # ------------------------------------------------------------------------------------------------ the companion's window
    def command(self, text, lang, minute=None):
        """A line typed there that is the desk's: what to print, or None if it is not."""
        ko = lang == 'ko'
        if text in ('/budget', '/사용량'):
            return self.gov.line(lang)
        if text in ('/night', '/밤'):
            n = len(self.night.met(self.minute))
            self.sleep(lang)
            return f'{n}명이 하루를 되새깁니다.' if ko else f'{n} people turn the day over.'
        m = re.fullmatch(r'/(?:mind|마음)(?: @?k(\d{1,5}))?', text)
        if m:
            k = int(m[1]) if m[1] else self.item
            if k is None or k >= len(self):
                return '예시  /마음 @k04217' if ko else 'For example  /mind @k04217'
            p = self.city.folk[k]
            s = self.mind.minds.state(p, self.minute)
            who = f'k{k:05d} {self.city.folk.full(k, lang)}'
            return f'{who}: {self.mind.minds.words(p, self.minute, s)}. {self.mind.lara(p, self.minute)}. '+' / '.join(self.mind.memories(p, self.minute, n=6))
        if text in ('1', '2', '3') and self.item is not None:
            cards = self.mind.prepared.offered.get(self.item, ())
            if int(text) <= len(cards):
                return '@k%05d %s' % (self.item, cards[int(text)-1].text)
        return None

    def cards(self, k):
        """The three questions as they are shown in the window."""
        return '    '.join(f'{i+1}  {c.text}' for i, c in enumerate(self.mind.prepared.offered.get(k, ())))

