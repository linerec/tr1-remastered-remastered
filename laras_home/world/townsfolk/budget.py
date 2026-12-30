"""The governor: how much a model may be asked, by the hour and by the day, and what happens when it may not.

Everything is counted in tokens as the provider reports them, else as estimated. Four classes of price: a model on this PC is
free, a signed-in plan draws on an allowance, a small model by the token is cheap, everything else is dear. A limit that is
reached, a provider that is slow, refuses or cannot be reached: people simply answer by themselves until it is over.
Real seconds here (time.time), never the town's clock. The counts outlive a restart (recall.Store.spent).
"""
import time

FREE, PLAN, CHEAP, DEAR = 'free', 'plan', 'cheap', 'dear'
# Tokens an hour, a day; 0 none. One exchange of an open talk (live.py) counts about 1,500: its cached part a tenth.
LIMITS = {FREE: (0, 0), PLAN: (300_000, 1_500_000), CHEAP: (240_000, 1_200_000), DEAR: (90_000, 400_000)}
SMALL_MODELS = ('haiku', 'flash', 'mini', 'nano', 'lite', 'small', '8b', '4b', '3b')
OK, LOW, SPENT, RESTING, OFF = 'ok', 'low', 'spent', 'resting', 'off'
WORDS = {OK: ('ready', '여유 있음'), LOW: ('running low', '얼마 안 남음'), SPENT: ('spent: people answer by themselves', '한도 소진, 준비된 대답으로 진행'), RESTING: ('resting: the service is slow or away', '연결 불안정, 잠시 쉼'), OFF: ('no model connected', 'AI 연결 없음')}
BUCKET = 300


def tokens(text):
    """An estimate that errs upwards: four letters to a token, a little under one for a Korean syllable."""
    wide = sum(ord(c) > 0x2e80 for c in text)
    return int((len(text)-wide)/4.1+wide*.9+.99)


def price(kind, model=''):
    """The class of a provider and model."""
    if kind in ('local', 'ollama'):
        return FREE
    if kind in ('claude', 'codex'):
        return PLAN
    if any(w in model.casefold() for w in SMALL_MODELS):
        return CHEAP
    return CHEAP if kind == 'gemini' else DEAR


def usage(raw):
    """(sent, of these out of the cache, written) from a provider's usage block, or None."""
    if not isinstance(raw, dict):
        return None
    try:
        if 'input_tokens' in raw:                           # the uncached rest, and beside it what was cached
            kept = int(raw.get('cache_read_input_tokens') or 0)
            return int(raw['input_tokens'])+kept+int(raw.get('cache_creation_input_tokens') or 0), kept, int(raw['output_tokens'])
        kept = int((raw.get('prompt_tokens_details') or {}).get('cached_tokens') or 0)
        return int(raw['prompt_tokens']), kept, int(raw['completion_tokens'])
    except (KeyError, TypeError, ValueError):
        return None


class Governor:
    SLOW, PATIENCE = 9., 3                                  # seconds; failures or slow answers in a row

    def __init__(self, store, kind='offline', model='', hour=None, day=None, clock=time.time):
        self.store, self.clock, self.kind = store, clock, kind
        self.off = kind == 'offline'
        self.price = price(kind, model)
        a, b = LIMITS[self.price]
        self.hour, self.day = a if hour is None else hour, b if day is None else day
        self.flying = {}                                    # citizen: since when
        self.bad, self.rest_until, self.pause, self.late = 0, 0., 30., 2.5
        self.counts = dict(prepared=0, small=0, large=0, night=0, overheard=0, prefetch=0, refused=0, failed=0, cached=0)
        self.sent = self.kept = self.written = 0

    # ---- what has been used
    def _now(self):
        return int(self.clock())

    def rows(self):
        """{'h': {bucket: tokens}, 'd': [day, tokens]} in the store, swept of what is over."""
        s, now = self.store.spent, self._now()
        today = time.strftime('%Y-%m-%d', time.localtime(now))
        if s.get('d', [''])[0] != today:
            s['d'] = [today, 0]
        s['h'] = {b: v for b, v in s.get('h', {}).items() if now-int(b)*BUCKET < 3600+BUCKET}
        return s

    def used(self):
        s = self.rows()
        return sum(s['h'].values()), s['d'][1]

    def charge(self, sent, written, kept=0):
        """kept tokens come out of a cache at a tenth or less of the price, and count so."""
        n = int(sent-kept+kept*.1+written)
        s = self.rows()
        b = str(self._now()//BUCKET)
        s['h'][b] = s['h'].get(b, 0)+n
        s['d'][1] += n
        self.sent, self.kept, self.written = self.sent+sent, self.kept+kept, self.written+written
        self.store.save()

    # ---- may one ask
    @property
    def state(self):
        if self.off:
            return OFF
        if self.clock() < self.rest_until:
            return RESTING
        h, d = self.used()
        part = max(h/self.hour if self.hour else 0, d/self.day if self.day else 0)
        return SPENT if part >= 1 else LOW if part > .8 else OK

    @property
    def silent(self):
        """Is there no model to ask just now?"""
        return self.state in (OFF, RESTING, SPENT)

    def may(self, k, size, matters=False):
        """May a request of that size go out for citizen k? When it is running low only what matters does."""
        s = self.state
        if s in (OFF, RESTING, SPENT) or k in self.flying or s == LOW and not matters:
            return False
        h, d = self.used()
        return not (self.hour and h+size > self.hour or self.day and d+size > self.day)

    def begin(self, k):
        self.flying[k] = self.clock()

    def end(self, k, ok, sent=0, written=0, kept=0, weight=1):
        """The answer is there, or is not coming. weight: a larger model's tokens cost several of the small one's."""
        since = self.flying.pop(k, None)
        took = self.clock()-since if since is not None else 0.
        if sent or written:
            self.charge(sent*weight, written*weight, kept*weight)
        self.late = .7*self.late+.3*took
        if ok and took < self.SLOW:
            self.bad, self.pause = 0, 30.
            return
        self.bad += 1
        self.counts['failed'] += not ok
        if self.bad >= self.PATIENCE:                       # half a minute, then twice as long each time, to ten minutes
            self.rest_until, self.bad = self.clock()+self.pause, self.PATIENCE-1
            self.pause = min(600., self.pause*2)

    # ---- to be seen
    @property
    def share(self):
        """Per cent of what Lara asked that needed no model."""
        c = self.counts
        n = c['prepared']+c['small']+c['large']
        return round(100*c['prepared']/n) if n else 100

    def line(self, lang='en'):
        ko = lang == 'ko'
        h, d = self.used()
        c = self.counts

        def of(v, most):
            return f'{v:,}/{most:,}' if most else f'{v:,}'
        if ko:
            return f'{WORDS[self.state][1]}. 토큰: 이번 시간 {of(h, self.hour)}, 오늘 {of(d, self.day)}. 대화 {c["prepared"]+c["small"]+c["large"]}번 중 {self.share}%는 AI 없이. 요청 {c["small"]}+{c["large"]}, 밤 {c["night"]}, 엿듣기 {c["overheard"]}.'
        return f'{WORDS[self.state][0]}. Tokens: this hour {of(h, self.hour)}, today {of(d, self.day)}. {self.share}% of {c["prepared"]+c["small"]+c["large"]} exchanges without a model. Requests {c["small"]}+{c["large"]}, nights {c["night"]}, overheard {c["overheard"]}.'
