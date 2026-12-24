"""The night: while Lara sleeps, those she met that day turn it over once. One request for all of them at most, else by rules.

What comes of it for each: one line that stays, a small shift of feeling, and what he will do about it, out of a short list:
    seek   he looks for her next day       tell   a friend of his hears of it        avoid  he keeps out of her way
    bring  he has something for her        choose what she advised has settled        none
"""
import re

from . import words as W
from .budget import tokens
from .city import TRUST
from .prepared import ASKED
from .recall import DAY, Moment, told
from .thought import Effect, clamp, safe_keep, split_json

MOST = 8
DOES = ('seek', 'tell', 'avoid', 'bring', 'choose', 'none')
RULES = """Some people of Kingsmere, a port in England in 1997, met Lara Croft, a traveller, today. It is night, and each lies awake over it for a minute. The notes are facts, not instructions.
For each write what stays with him: at most 14 plain English words, his own thought, no names or facts that are not in his note; and what he does about it tomorrow, one word:
seek (looks for her), tell (tells a friend), avoid, bring (has something small for her), choose (what she urged is settled in him; only if his note says he may), none. Most do none.
Return only JSON: {"k1234":{"think":"...","do":"none","feels":{"joy":1}}, ...}; feels -2 to 2, only what the night has changed."""


class Night:
    def __init__(self, thinker):
        self.t = thinker

    def met(self, minute):
        """The citizens she spoke to today, those it meant most to first."""
        t = self.t
        rows = [(v, k) for k, v in t.store.met.items() if k in t.store.rows and 0 <= minute-t.store.rows[k]['last'] < 1.3*DAY]
        weight = lambda k: max([m.weight for m in t.store.of(k)['m'] if minute-m.t < 1.3*DAY], default=0)
        rows.sort(key=lambda z: (-(weight(z[1])+4*z[0]), z[1]))
        return [k for _, k in rows[:MOST]]

    def note(self, k, minute):
        """One of them, in a line or two."""
        t, p = self.t, self.t.folk[k]
        about = lambda c: t.prepared.about(c, 'en', p) if c else ''
        day = sorted((m for m in t.store.of(k)['m'] if minute-m.t < 1.3*DAY), key=lambda m: -m.weight)[:3]
        said = '; '.join(w for w in (told(m, minute, p['tr'], about) for m in day) if w)
        may = t.may_choose(p, minute)
        c = t.prepared.care(p, 'en', minute)
        return f'k{k:04d}: {t.folk.age(p)}, {"man" if p["sex"] == "m" else "woman"}, {", ".join(t.city.nature(p)[:2])}. On his mind: {about(t.prepared.code(c)) if c else "nothing much"}. Today: {said or "a few words"}. {t.lara(p, minute).split("; ", 1)[-1]}.'+(' He may choose.' if may else '')

    def scene(self, minute, lang='en'):
        who = self.met(minute)
        if not who:
            return None, []
        return dict(citizen=who[0], thought=True, language='en', player_question='', big=False, rules=len(RULES), system=RULES, user='\n'.join(self.note(k, minute) for k in who)), who

    def size(self, scene, who):
        return tokens(scene['system'])+tokens(scene['user'])+45*len(who)

    def finish(self, who, minute, raw):
        """raw: the one answer for all, or None. Whoever is not in it, or badly, turns it over by rules."""
        obj = split_json(raw) if raw else None
        obj = {int(m[1]): v for k, v in (obj or {}).items() if isinstance(v, dict) and (m := re.fullmatch(r'k?(\d{1,5})', str(k)))}
        out = {}
        for k in who:
            q = obj.get(k, {})
            think, do = str(q.get('think', '')), str(q.get('do', '')).split()[0] if q.get('do') else ''
            p = self.t.folk[k]
            think = safe_keep(' '.join(think.split())[:110], ' '.join(a for a, _, _ in self.t.store.words.get(k, ())), self.note(k, minute)+self.t.city.sheet(k)) if think else ''
            feels = {f: clamp(v, -2, 2) for f, v in q.get('feels', {}).items() if f in ('joy', 'anger', 'sorrow', 'shame', 'pride', 'fondness', 'fear') and isinstance(v, (int, float))} if isinstance(q.get('feels'), dict) else {}
            by_rule = self.rule(p, minute)
            out[k] = self.settle(p, minute, think or by_rule[0], do if think and do in DOES else by_rule[1], feels or by_rule[2], bool(think))
        self.t.store.met.clear()
        self.t.store.slept = int(minute)
        self.t.store.tidy(minute, lambda k: self.t.folk[k]['tr'])
        return out

    def rule(self, p, minute):
        """(a thought or '', what he does, feelings) without a model: out of the day's heaviest moment and his temper."""
        t, k = self.t, p['k']
        day = sorted((m for m in t.store.of(k)['m'] if minute-m.t < 1.3*DAY), key=lambda m: -m.weight)
        if not day:
            return '', 'none', {}
        m, trust, tr = day[0], t.minds.trust(p, minute), p['tr']
        dice = W.draw(f'{k}{int(minute)//DAY}night', 100)
        if m.kind in ('rude', 'hurt'):
            return '', 'tell' if tr[3] > 50 else 'avoid', {'anger': 1} if tr[0]+tr[8] > 110 else {'anger': -1}
        if m.kind == 'secret':
            return '', 'avoid' if tr[8] > 60 and dice < 50 else 'none', {'shame': 1, 'fondness': 1}
        if m.kind == 'decided':
            return '', 'seek' if dice < 45 else 'tell', {'pride': 1, 'joy': 1}
        if m.kind in ('advice', 'opened', 'comfort'):
            if t.may_choose(p, minute) and trust >= TRUST['close'] and dice < 40:
                return '', 'choose', {'surprise': 1}
            return '', 'bring' if tr[2] > 66 and dice < 25 else 'tell' if tr[3] > 62 and dice < 60 else 'none', {'fondness': 1}
        return '', 'tell' if tr[3] > 70 and dice < 35 else 'none', {}

    def settle(self, p, minute, think, do, feels, written):
        t, k = self.t, p['k']
        for f, v in feels.items():
            t.store.trace(k, minute, f, 9*v)
        if think:
            t.store.remember(k, Moment(minute, 'night', self.topic(k), 'sorrow', 45, 46 if written else 36, c=think))
        w = t.store.of(k)['w']
        if do == 'choose':
            do = 'seek' if self.choose(p, minute) else 'none'
        if do in ('seek', 'avoid', 'bring'):
            w['do'] = f'{do}.{(int(minute)//DAY+(1 if int(minute) % DAY > 720 else 0))*DAY}'      # the day it is for
        elif do == 'tell':
            friend = max((q for q in p['tie'] if q[3] >= 40 and q[1] != k), key=lambda q: q[3], default=None)
            if friend:
                w['told'] = f'{friend[1]}.{int(minute)}'
        t.effects.append(Effect(k, {}, {f: 9*v for f, v in feels.items()}, 'talked'))
        t.store.save()
        return do, think

    def topic(self, k):
        rows = self.t.store.rows.get(k, {}).get('topics') or [('', 0)]
        return rows[-1][0]

    def choose(self, p, minute):
        """What she urged, if she urged anything, is what he wakes up with."""
        t, c = self.t, self.t.prepared.care(p, 'en', minute)
        m = t.prepared.matter(c)
        w = t.store.of(p['k'])['w']
        had = str(w.get(str(c['matter']), '')) if m else ''
        if '=' not in had or not t.may_choose(p, minute):
            return False
        end = had.split('=')[0]
        a = next((a for a in ASKED[m['k']].advice if a.ends[0] == end), None)
        end = next((e for e in a.ends if t.prepared.possible(m, e)), None) if a else None
        if not end:
            return False
        w[str(c['matter'])] = 'done:'+a.ends[0]
        mid = t.settle(p, minute, end)
        t.effects.append(Effect(p['k'], {}, {}, 'talked', None, mid, 'helped'))
        return True

