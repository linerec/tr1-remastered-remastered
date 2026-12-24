"""The nine thousand of Kingsmere at the companion's desk: a question from the game goes to a model or to the built-in answers.

townsfolk/city.py knows who they are and what they would say. This file only keeps the queue: one question at a time, a request
to the provider outside the lock, the same limit of requests as Westborough, and the built-in answer when anything goes wrong.
"""
import os
from pathlib import Path
from typing import NamedTuple

HERE = Path(__file__).resolve().parent
WEATHER = ((4, 'rain'), (8, 'fog'), (16, 'snow'))
ASK, LISTEN = 1, 2


class Request(NamedTuple):
    serial: int
    citizen: int
    minute: int
    place: int = 0xffffffff
    partner: int = 0xffffffff
    flags: int = ASK
    text: str = ''

    @property
    def weather(self):
        return ', '.join(w for bit, w in WEATHER if self.flags & bit)


class Answer(NamedTuple):
    serial: int
    citizen: int
    source: int                     # 1 built in, 2 the model
    trust: int
    name: str
    lines: tuple                    # ((citizen, text), ...)


def folk_file(path=None):
    """kingsmere.folk: named, in TRR_CITY_FOLK, beside the words, or beside the city's file."""
    for p in (path, os.getenv('TRR_CITY_FOLK'), HERE/'townsfolk'/'kingsmere.folk', HERE.parent/'city'/'kingsmere.folk', HERE.parent.parent/'trr_city'/'kingsmere.folk', HERE.parent.parent/'kingsmere.folk'):
        if p and Path(p).is_file():
            return Path(p)
    return None


def memory_file():
    base = os.getenv('LOCALAPPDATA')
    return Path(base)/'TRR-Home'/'kingsmere_talks.json' if base else None


class Desk:
    def __init__(self, path, director=None, memory=None):
        from townsfolk.city import City                     # a second of reading, only for those who have a city
        self.city = City(path, memory)
        self.director = director                            # its provider, its limit, its one worker
        self.pending = None
        self.done = 0
        self.answer = None
        self.lang = 'en'

    def __len__(self):
        return self.city.folk.n

    def provider(self):
        d = self.director
        return d.provider if d is not None and d.provider and d.calls < d.limit else None

    def built_in(self, r, lang):
        line = self.city.answer(r.citizen, r.minute, lang, r.text, r.weather, r.place if r.place < len(self.city.folk.places) else None)
        return self.reply(r, lang, line, False)

    def reply(self, r, lang, line, ai):
        p = self.city.folk[r.citizen]
        self.answer = Answer(r.serial, r.citizen, 2 if ai else 1, self.city.trust(p, r.minute), self.city.folk.full(r.citizen, lang), ((r.citizen, line),))
        self.done = r.serial
        return self.answer

    def step(self, r, lang, now):
        """The answer that is ready, or None. Called with every sample."""
        if self.pending:
            future, asked, scene, tongue = self.pending
            if r is None or r.serial != asked.serial:       # she has walked on
                self.pending = None
            elif future.done():
                self.pending = None
                try:
                    result = future.result()
                    line = result[0]['line'] if result else ''
                except Exception:                           # noqa: BLE001  whatever it was, there is an answer without it
                    line = ''
                line, ai = self.city.settle(asked.citizen, asked.minute, tongue, asked.text, line, scene)
                if self.director is not None:
                    self.director.ai_lines = getattr(self.director, 'ai_lines', 0)+bool(ai)
                return self.reply(asked, tongue, line, ai)
            else:
                return None
        if r is None or not r.serial or r.serial == self.done or not 0 <= r.citizen < len(self):
            return None
        if r.flags & LISTEN:
            if not 0 <= r.partner < len(self) or r.partner == r.citizen:
                return None
            lines = tuple(self.city.pair(r.citizen, r.partner, r.minute, lang, r.weather))
            self.done = r.serial
            self.answer = Answer(r.serial, r.citizen, 1, 0, self.city.folk.full(r.citizen, lang), lines[:4])
            return self.answer
        text = r.text.strip()
        if not text or not text.isprintable() or len(text) > 240:
            return None
        provider = self.provider()
        if provider is None:
            return self.built_in(r, lang)
        if self.director.pending:                           # Westborough is speaking: it is not long
            return None
        scene = self.city.scene(r.citizen, r.minute, lang, text, r.weather, r.place)
        scene['system'], scene['user'] = self.city.prompt(scene)
        self.director.calls += 1
        self.pending = self.director.executor.submit(provider, scene), r, scene, lang
        return None
