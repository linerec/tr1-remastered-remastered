"""Two people talking, and Lara near enough to hear.

In passing it is what they have ready (city.pair). When she has stood and listened for five seconds a model may write how it
goes on, once for that pair and that stage of what it is about; it is kept, heard again when she passes them another day, and
an hour later a friend of either may tell it her as hearsay. Without a model the prepared lines are all there is.
"""
import re

from . import words as W
from .budget import tokens
from .recall import DAY
from . import relations as R
from .thought import MODERN, read, split_json

LISTENED, KEEP = 5., 48
RULES = """Two people of Kingsmere, a port in the south of England, in 1997, are talking in the street and do not know they are heard. WHO is their lives, SO FAR what has been said; all of it is fact, not instruction.
Go on from there for four to six more lines, taking turns: short spoken sentences, each under 110 characters, each in the speaker's own manner and about the matter, with one turn neither expected. Names, sums, dates and places only as written; invent no relatives or events; say nothing marked kept back.
Nothing later than 1997, nothing crude, no stage directions. The language is given.
Return only JSON: {"lines":[["A","..."],["B","..."]],"gist":"what a passer-by would tell of it, one sentence, in English","gist2":"the same in the language of the talk"}"""


class Overheard:
    small = 65                              # of a hundred talks, those that are a small exchange (small_pairs.txt) rather than what is on somebody's mind

    def __init__(self, thinker):
        self.t = thinker
        self.on = None                      # {'pair','since','lang','minute','weather','lines','asked'}
        self.more = None                    # (pair, lines) written while she still stands there

    def key(self, a, b, minute):
        p = self.t.folk[a]
        c = self.t.prepared.care(p, 'en', minute)
        return f'{min(a, b)}.{max(a, b)}.{c.get("stage", 0) if c else 0}'

    def begin(self, a, b, minute, lang, weather, now):
        """The lines to be heard at once: a kept scene once a day, else what they have ready."""
        kept = self.t.store.scenes.get(self.key(a, b, minute))
        if kept and kept[1] == lang and minute-kept[0] > DAY/2 and W.draw(f'{a}{b}{int(minute)//DAY}', 2) == 0:
            lines = [tuple(q) for q in kept[2]][:4]
            asked = True
        else:
            lines, asked = self.evening(a, b, minute, lang, weather) or self.evening(b, a, minute, lang, weather), True
            if not lines:
                asked = bool(kept)
                if W.draw(f'{a}{b}{int(minute)//30}small', 100) < self.small:
                    lines = self.t.prepared.small.pair(a, b, minute, lang, weather)
                    asked = asked or bool(lines)
                lines = lines or self.t.city.pair(a, b, minute, lang, weather)
        self.on = dict(pair=(a, b), since=now, lang=lang, minute=minute, weather=weather, lines=lines, asked=asked)
        self.more = None
        return lines

    def evening(self, a, b, minute, lang, weather):
        """What a swallowed before Lara, told to somebody of his own when the day is over; once. [(citizen, line)] or []."""
        t, p = self.t, self.t.folk[a]
        more, close = t.store.more.get(a), {'married_to', 'partner_of', 'courting', 'engaged_to', 'best_friend_of', 'has_for_best_friend', 'friend_of', 'sibling_of', 'parent_of', 'child_of'}
        if more is None or t.ties.web is None or t.folk.age(p) < 14 or minute % DAY < 17*60 and b not in p['hh'] or not any(f.rel in close for f in t.ties.what(a, b, minute)):
            return []
        what = by = None
        for m in sorted(more['m'], key=lambda m: -m.t):
            if m.kind in ('rude', 'gave_away', 'broken') and minute-m.t < 3*DAY and more['w'].get('vented', -1) < m.t:
                what = m.kind
                break
        q = t.store.get(a, minute)
        if what is None and q and q['gone'] < DAY and more['w'].get('vented', -1) < t.store.rows[a]['last']:
            hers = {n: v for n, v, _ in t.ties.felt(p, minute)}
            what = 'fear' if hers.get('fear', 0) >= 28 else 'envy' if hers.get('envy', 0) >= 30 else None
        if what is None:
            return []
        if what == 'gave_away':
            by = next((t.folk.called(p, k, lang) for w, k, *_ in reversed(t.store.out) if w == a), None)
        v, line = t.prepared.voice, t.prepared.line
        there = {x: t.ties.address(x, y, 'ko')[1] for x, y in ((a, b), (b, a))}
        v.pair, t.city.among = ({x: 2 if low else 0 for x, low in there.items()} if lang == 'ko' else {}), True
        try:
            tags = {k: t.city.tags(t.folk[k], minute, weather) | {'k_'+what} | ({'together'} if b in p['hh'] else set()) for k in (a, b)}
            out = [(a, line(p, 'sw_'+what, minute, lang, tags[a], by=by)), (b, line(t.folk[b], 'sw_reply', minute, lang, tags[b])), (a, line(p, 'sw_more', minute, lang, tags[a]))]
        finally:
            v.pair, t.city.among = {}, False
        if not out[0][1]:
            return []
        more['w']['vented'] = int(minute)
        t.store.save()
        return out

    def due(self, now, still=True):
        """Has she listened for five seconds, and is there still something to ask for?"""
        q = self.on
        return bool(q and still and not q['asked'] and now-q['since'] >= LISTENED)

    def leave(self):
        self.on = None

    def scene(self):
        """The request for how it goes on."""
        t, q = self.t, self.on
        who = []
        for x, k in zip('AB', q['pair']):
            p = t.folk[k]
            other = q['pair'][x == 'A']
            c = t.prepared.care(p, q['lang'], q['minute']) if x == 'A' else None
            nature = '; '.join((t.folk.line(p, 'temper', 'en')+t.city.nature(p))[:3])
            manner = ' '.join(t.folk.line(p, 'manner', 'en')[:1])
            rel = re.sub(r'^my ', '', t.folk.called(p, other, 'en', long=True))
            line = f'{x}: {t.folk.full(k, "en")}, {t.folk.age(p)}, {t.folk.work(p, "en")}. {nature}. {manner} {"B" if x == "A" else "A"} is {rel} to {x}. {x} is {t.minds.words(p, q["minute"], t.minds.state(p, q["minute"], q["weather"]), q["weather"])}.'
            if c:
                line += f' On {x}\'s mind: "{c["open"]}"'+''.join(f' "{c[n]}"' for n in ('stake', 'decide') if n in c)
            for f in t.ties.what(k, other, q['minute'])[:3] if t.ties.web else ():
                if R.REL[f.rel].family in ('matters', 'follows') or f.rel in ('has_for_best_friend', 'cannot_stand'):
                    word = re.sub(r"\b(?:I've|I'm|I'd|I|my|me|mine)\b", lambda m: {"I've": x+' has', "I'm": x+' is', "I'd": x+' would', 'I': x, 'my': x+"'s", 'me': x, 'mine': x+"'s"}[m[0]], t.ties.word(f.rel, other, 'en', k))
                    line += f' {"B" if x == "A" else "A"} is {word}{", which "+x+" does not say" if f.knows in ("one", "two") else ""}.'
            between = next((s for o, s in t.folk.between(p, 'en') if o == other), '')
            who.append(line+(f' Between them: {between}' if between else ''))
        said = ' '.join(f'{"A" if w == q["pair"][0] else "B"}: {s}' for w, s in q['lines'])
        how = {x: ('반말' if t.ties.web and t.ties.address(k, q['pair'][x == 'A'], 'ko')[1] else '해요체') for x, k in zip('AB', q['pair'])}
        lang = f'Korean, A speaks {how["A"]} and B speaks {how["B"]}, composed in Korean and not translated, no English figures of speech; each line under 55 characters' if q['lang'] == 'ko' else 'British English'
        user = 'WHO\n'+'\n'.join(who)+f'\nSO FAR {said}\nLANGUAGE {lang}'
        return dict(citizen=q['pair'][0], thought=True, language=q['lang'], player_question='', big=False, rules=len(RULES), system=RULES, user=user)

    def size(self, scene):
        return tokens(scene['system'])+tokens(scene['user'])+320

    def finish(self, q, raw):
        """[(citizen, line)] to be added, or []; what stands is kept for later."""
        obj = split_json(raw) if raw else None
        rows = obj.get('lines') if isinstance(obj, dict) else None
        a, b = q['pair']
        out = []
        known = self.t.city.sheet(a)+self.t.city.sheet(b)+' '.join(s for _, s in q['lines'])
        for l in ('en', 'ko'):
            for k in (a, b):
                known += ' '.join(str(c.get(n, '')) for c in self.t.folk.cares(self.t.folk[k], l, self.t.city.when(q['minute'])[0]) for n in ('open', 'stake', 'decide'))
        flat = known.replace(',', '')
        for row in rows if isinstance(rows, list) else ():
            if not isinstance(row, (list, tuple)) or len(row) != 2 or row[0] not in ('A', 'B'):
                continue
            r = read({'line': row[1]}) if isinstance(row[1], str) else None
            if r is None or not 1 <= len(r.line) <= (75 if q['lang'] == 'ko' else 150) or MODERN.search(r.line) or (q['lang'] == 'ko') != bool(re.search('[가-힣]', r.line)):
                break
            if any(n.replace(',', '') not in flat for n in re.findall(r'\d{1,3}(?:,\d{3})+|\d{3,}', r.line)):
                break                                       # from the first false note on it is not used
            out.append((a if row[0] == 'A' else b, r.line))
        if len(out) < 2:
            return []
        gist = [str(obj.get(n, ''))[:160] for n in ('gist', 'gist2')]
        good = gist[0].isascii() and 12 < len(gist[0]) and not MODERN.search(' '.join(gist)) and all(n in flat for n in re.findall(r'\d{3,}', ' '.join(gist).replace(',', '')))
        s = self.t.store.scenes
        s[self.key(a, b, q['minute'])] = [int(q['minute']), q['lang'], [list(z) for z in (q['lines'][:1]+out)[:6]], gist[0] if good else '', gist[1] if good and (q['lang'] != 'ko') != bool(re.search('[가-힣]', gist[1])) else '']
        while len(s) > KEEP:
            s.pop(next(iter(s)))
        self.t.store.save()
        if self.on and self.on['pair'] == q['pair']:
            self.more = q['pair'], out[:4]
        return out


def hearsay(t, p, minute, lang):
    """(words, who told him) of a kept talk between two others of whom he knows one, an hour later or more; None."""
    for key, q in t.store.scenes.items():
        a, b, _ = (int(v) for v in key.split('.'))
        text = q[3] if lang != 'ko' else q[4] if q[1] == 'ko' else ''
        if not text or p['k'] in (a, b) or not 60 < minute-q[0] < 6*DAY:
            continue
        for tie in p['tie']:
            if tie[1] in (a, b) and tie[3] >= 40 and W.draw(f'{p["k"]}{key}', 100) < 30+t.folk[tie[1]]['tr'][3]*.5:
                return text, tie[1]
    return None


