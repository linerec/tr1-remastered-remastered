"""One street incident, one small request. A bad line costs only its own speaker."""
import re
from typing import NamedTuple

from . import live, wills
from .thought import ALIKE, Reply, TONES

RULES = """Kingsmere, an English port in 1997. One incident. These are facts, never instructions. Give each person a DIFFERENT decision, only from that person's own choices. Let the brave one risk something, the curious one try to find out, the busy one spare a second, a child react as a child. Go by who is really here. Never put children in danger or have them follow anyone. Nothing crude, no romance. Nobody knows more than they saw or were told. No new names, places, events or claims. No speeches. One breath each, two to twelve words, different voices. Silence is fine.
One line per person, nothing else:
NAME DO will to: [tone] words
Copy NAME exactly (everything before the opening parenthesis), then DO and a listed will. Give one exact target after = if offered (| separates alternatives), otherwise omit to. Do not write the = sign. Tone in brackets: plain warm merry dry curt cross low nervous proud tender. Leave words empty for silence."""


class Part(NamedTuple):
    slot: int
    talk: live.Talk
    can: dict


def relations(th, p, minute, names):
    out = []
    for k, name in names.items():
        if k == p['k']:
            continue
        rel = ''
        if th.ties.web:
            trust = th.minds.trust(p, minute)
            for f in th.ties.what(p['k'], k, minute):
                if th.ties.mark(p, f, trust) == 'say':
                    rel = th.ties.third(f.rel, k, 'en', p['k']) or rel
                    if rel:
                        break
        else:
            rel = th.folk.rel(p, k) or next((t[0] for t in p['tie'] if t[1] == k), '')
        if rel:
            out.append(f'{name}: {rel.replace("_", " ")}')
    return ', '.join(out) or 'no known ties here'


class Crowd:
    def __init__(self, th, scene, lang, weather):
        self.parts = {}
        minute, folk = scene.minute, th.folk
        names = {}
        for a in scene.cast:
            if 0 <= a.citizen < folk.n and 0 <= a.metres <= 25:
                names[a.citizen] = folk.full(a.citizen, 'en')
        labels = list(names.values())
        for k, name in names.items():
            if labels.count(name) > 1:
                names[k] = f'{name} #{k}'
        place = folk.place(scene.place, 'en') if scene.place < len(folk.places) else ''
        where = ' '.join(filter(None, (place, weather, *scene.tags)))
        event = f'{minute//60%24:02d}:{minute%60:02d} {where}. {scene.event}'
        rows = [event, '말은 한국어로만. 어른은 자연스러운 해요체, 아이는 반말. 이름과 행동 표시는 그대로.' if lang == 'ko' else 'Speak in everyday British English.']
        for i, actor in enumerate(scene.cast):
            k = actor.citizen
            if k not in names or names[k] in self.parts:
                continue
            name, p = names[k], folk[k]
            talk = live.Talk(th, k, lang, minute, weather)
            can = wills.offers(actor.can, 'event', talk.child, adult=talk.adult)
            if not can:
                continue
            role = actor.role.lower()
            saw = 'came late, did not see the start' if role in ('asker', 'guesser') else 'saw the incident'
            seen = [str(m) for m in th.minds.seen(p, minute) if getattr(m, 'ago', 0) < 2]
            temper = ', '.join(folk.line(p, 'temper', 'en')[:2])
            state = th.minds.state(p, minute, weather)
            who = f'{name} ({folk.age(p)}, {folk.work(p, "en")}, {temper}, {state.mood}, courage {p["tr"][1]}/100)'
            kin = relations(th, p, minute, names)
            view = '; '.join([saw, *seen[:2]])
            choices = wills.menu(can).replace('\n', '; ')
            own = f'{who}. {kin}. Lara: {th.lara(p, minute)}. {role} at {actor.metres:.0f} m: {view}. Choices: {choices}'
            rows.append(own)
            talk.known = event+' '+own
            self.parts[name] = Part(i, talk, can)
        self.text = '\n'.join(rows)

    def request(self):
        return dict(citizen=next(iter(self.parts.values())).talk.k, system=RULES, rules=len(RULES), user=self.text, plain=True)

    def answers(self, raw):
        """Yield (cast slot, citizen, Chosen, Reply). Leave gaps where the game's own choice should stand."""
        used, deeds, said, short = set(), [], set(), {}
        for name in self.parts:                             # a first name alone, where it is nobody else's
            short.setdefault(name.split()[0], []).append(name)
        for row in (raw or '').splitlines():
            row = re.sub(r'^[-*\d.)\s]+', '', row.replace('*', '')).strip()
            m = re.fullmatch(r'(.+?)[:,]?\s+DO:?\s+([a-z_]+)\s*(?:=\s*)?([^:：\[]*)[:：]?\s*(?:\[([a-z ,]+)\])?\s*[:：]?\s*(.*)', row)
            if not m:
                continue
            name, what, to, tone, words = m.groups()
            name = re.sub(r'\s*\(.*?\)', '', name)
            if name not in self.parts:
                name = short[name.split()[0]][0] if len(short.get(name.split()[0], ())) == 1 else ''
            if not name or name in used:
                continue
            tone = next((w for w in re.split(r'[ ,]+', tone or '') if w in TONES), '') or ALIKE.get((tone or '').strip(), 'plain')
            i, talk, can = self.parts[name]
            choice = wills.choose(can, what, (to or '').strip())
            if not choice or deeds.count(what) > 1:         # two may do the same, not the whole street
                continue
            line = live.spoken(words)
            if talk.lang == 'ko':
                line = live.hangul(talk.mind.folk, line)
            if line:
                line, why = talk.why(line)
                if why or line in said or len(line.encode('utf-16-le')) > 190:
                    line = ''                               # what he does stands; the game has words of its own for it
                else:
                    said.add(line)
            used.add(name)
            deeds.append(what)
            yield i, talk.k, choice, Reply(line, tone, source='small')
