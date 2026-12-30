"""An open talk (live.py) with somebody whom the town's book does not have.

Guest: he is in town on a special occasion. His life is what stands written for him: the rows of his [chat] in the quest files and
his part of small_guests.txt. The game says which rows hold today, so nothing gets out early.
Neighbour: one of the people round Lara's house. His life is in residents.json and biographies/, his day and what he has seen and
heard in residents.Resident.describe(). What the two of them have said and what he has made of it stays with him (Store.apart).
"""
import re
from functools import lru_cache
from pathlib import Path

from . import live, matters as M, sheets, wills, words
from .city import MODERN
from .spoilers import spoils
from .thought import safe_keep, strange

HERE = Path(__file__).resolve().parents[1]                  # laras_home/world
LEVEL = {'formal': '하십시오체(-습니다)', 'polite': '해요체', 'plain': '윗사람이 하는 점잖은 반말(-아/어, -지, -네)', 'old': '나이 든 사람의 하오체 섞인 말(-오, -소, -구려)'}
KIND = {'name': 'Your name', 'doing': 'What you are doing here', 'life': 'Your life', 'lara': 'Whether you know her', 'any': 'As you put off other questions'}

# The game still has to offer each. Nobody behind a stall leaves his occasion to lead her across town.
OCCASION = frozenset('show_spot come_closer work_on act_it_out walk_off_hurt storm_off share_chips write_to_her take_her_picture picture_together play_for_her tell_a_joke teach_her call_friend ask_a_passer tell_the_others stand_up_for_her'.split())
OCCASION = OCCASION | wills.QUARREL | wills.FOND
PARISH = OCCASION | frozenset('walk_with take_her_there sit_with_her out_of_the_rain turn_back_again fetch_tea hold_umbrella lend_umbrella coat_round_her see_to_her draw_a_map give_her_a_find brush_her_off swap_stories take_her_to_him'.split())


def folders():
    """Where the quest files lie: beside the game's own, or in the tree."""
    return [d for d in (HERE.parents[1]/'trr_quests', HERE.parent/'quests') if d.is_dir()]


@lru_cache(1)
def chats():
    """{npc: {'hello': [(en, ko)], 'row': [(ask en, answer en, ask ko, answer ko)], 'bye': [...]}}, in the game's order; a scene has no answer."""
    out = {}
    for folder in folders():
        for main in sorted(folder.glob('*.quest')):
            if main.name.endswith('.ko.quest'):
                continue
            ko = main.with_name(main.name[:-6]+'.ko.quest')
            told = _read(ko) if ko.exists() else {}
            for npc, q in _read(main).items():
                own, both = told.get(npc, {}), {}
                for kind, rows in q.items():
                    more = own.get(kind, [])
                    both[kind] = [tuple(r)+tuple(more[i] if i < len(more) and len(more[i]) == len(r) else r) for i, r in enumerate(rows)]
                out.setdefault(npc, both)
        if out:
            break
    return out


def _read(path):
    """The words of every [chat] of one file, without its conditions."""
    lang, out, at = path.name.endswith('.ko.quest'), {}, None
    for row in path.read_text(encoding='utf-8-sig').splitlines():
        row = row.strip()
        if row.startswith('['):
            m = re.match(r'\[chat\s+(\w+)\]', row)
            at = out.setdefault(m[1].lower(), {'hello': [], 'row': [], 'bye': []}) if m else None
        elif at is not None and '=' in row and not row.startswith(';'):
            key, _, v = row.partition('=')
            key, p = key.strip(), [x.strip() for x in v.split('|')]
            if key in ('hello', 'bye'):
                at[key].append((p[-1],))
            elif key == 'ask':
                at['row'].append((p[-2], p[-1]) if len(p) > 1 else (p[0], ''))
            elif key == 'scene':
                at['row'].append((p[-1], ''))
    return out


@lru_cache(1)
def cards():
    """{npc: (how he speaks, [(kind, en, ko)])}"""
    out, at = {}, None
    for no, row in words._rows('small_guests.txt'):
        if row.startswith('=='):
            who, how = row[2:].split()
            at = out.setdefault(who, (how, []))[1] if who != '*' else []
        elif at is not None:
            kind, _, both = row.partition('|')
            at.append((kind.strip(), *words._two(both, f'small_guests {no}')))
    return out


def lines(npc, lang, holds):
    """What stands written for him. holds: the numbers of the rows that hold now, as the game counts them."""
    ko, out = lang == 'ko', []
    for kind, en, own in cards().get(npc, ('', []))[1]:
        if kind in KIND:
            out.append(f'{KIND[kind]}: "{own if ko else en}"')
    q = chats().get(npc)
    for i, r in enumerate(q['row'] if q else ()):
        ask, answer = r[2:] if ko else r[:2]
        if i in holds and answer:
            out.append(f'Asked "{ask}" you say: "{answer}"')
    return out


class Guest(live.Talk):
    """A talk with somebody whom the town's book does not know."""
    allowed = OCCASION

    def __init__(self, mind, npc, k, name, lang, minute, weather='', holds=(), before=()):
        self.mind, self.npc, self.k, self.name, self.lang, self.p = mind, npc, k, name, lang, None
        self.minute, self.weather, self.place = minute, weather, None
        self.holds = frozenset(holds)
        before = before if isinstance(before, dict) else {}
        self.before, self.kept, self.owned = [tuple(r) for r in before.get('last', ())], [], []
        self.past = [f'You remember of her: {"; ".join(before["keep"])}.'] if before.get('keep') else []
        if before.get('did'):
            self.past.append(f'BETWEEN YOU: you {before["did"][-1]}. Bring it up in your own way.')
        self.deeds = []
        self.past += [f'You have told her before, and it stays so: {"; ".join(before["own"])}.'] if before.get('own') else []
        self.left = list(before.get('left', ()))            # (walked, times, minute): she has gone in the middle of a talk
        if self.left and 0 <= minute-self.left[2] < 5*1440:
            self.past.append(live.left_words(bool(self.left[0]), self.left[1], live.ago(minute, self.left[2])))
        self.cut = None
        self.begin()

    def sheet(self):
        most, less = live.MOST[self.lang]
        how = cards().get(self.npc, ('polite', []))[0]
        if self.lang == 'ko':
            speak = f'한국어로만 말함. 말투: {LEVEL[how]}, 아래 대사와 똑같은 사람으로 들리게. SAY 한 줄은 {most}자 안. LARA 한 줄은 34자 안, 해요체. SILENT와 BYE는 {less}자 안. KEEP과 TOLD 두 줄만은 영어로 씀.'
        else:
            speak = live.SPEAK['en'].format(most=most, less=less)
        return '\n'.join([
            f'You are not one of the town\'s people but somebody who turns up in Kingsmere now and then: {self.name}. The lines below are yours. They show who you are, how you speak, what you find worth saying and what you know; you are in earnest about all of it, and never explain a joke.',
            *lines(self.npc, self.lang, self.holds),
            'Go on in exactly this voice and out of this life, but do not say one of these lines again word for word unless she asks that very thing. What they leave open you do not tell her: put her off in your own way. You have no errand, clue, date or meeting for her beyond them.',
            'SPEAK. '+speak])

    def town(self):
        return live.SHEN  # DAGGER shen

    def minute_lines(self, text):
        if self.turns:
            return []
        d, m = sheets.date_of(self.mind.city.when(self.minute)[0]), int(self.minute)
        rows = [f'NOW {sheets.WEEKDAYS[d.weekday()][0]} {d.day} {M.MONTHS[d.month-1]}, {m//60 % 24:02d}:{m % 60:02d}{", "+self.weather if self.weather else ""}.']
        if self.before:
            rows.append('LAST TIME you two said: '+' '.join(f'{who}: "{said}"' for who, said in self.before[-6:]))
        return rows+self.past

    def record(self, text):
        return ''

    def remember_deed(self, minute, memory):
        self.deeds.append(memory)

    def remember(self, book):
        """What he will know of this talk the next time, into the store's book."""
        q = book.setdefault(self.npc, {})
        q['last'] = [list(r) for r in (list(self.before)+self.log)[-6:]]
        for name, new in (('keep', self.kept), ('own', self.owned), ('did', self.deeds)):
            if new:
                q[name] = (q.get(name, [])+new)[-10:]
        if self.cut is not None:
            q['left'] = [int(self.cut), (self.left[1] if self.left and self.left[0] == int(self.cut) else 0)+1, int(self.minute)]
        elif self.turns:                                    # they have talked since, and it has been said
            q.pop('left', None)

    def broken(self, walked, heard=0):
        for b in self.beats[:heard]:
            self.hears(b.line)
        self.log.append(('She', '(walked off while you were still speaking)' if walked else '(ended the talk before you had answered)'))
        self.cut = walked

    def why(self, line):
        bare = self.mind.prepared.bare
        if any(bare(line) == bare(s) for s in self.said):
            return '', 'you have said that already'
        why = self.fault(line)
        if not why:
            return line, ''
        rows = [s for s in re.split(r'(?<=[.?!…])\s+', line) if s]
        keep = ' '.join(s for s in rows if not self.fault(s))
        return (keep, '') if len(rows) > 1 and len(keep) >= 12 and why != 'language' else ('', why)

    def fault(self, line):
        ko = self.lang == 'ko'
        if not line.isprintable() or len(line) > (190 if ko else 330):
            return 'too long for the street'
        if ko != bool(re.search('[가-힣]', line)):
            return 'language'
        if MODERN.search(line):
            return 'not 1997'
        if re.search(r'[{}<>\[\]]|"\w+":', line):
            return 'not a spoken line'
        if spoils(line, self.mind.finished, self.known):
            return 'what she has not done yet'
        return strange(line, self.lang, self.known, 45)

    def end_turn(self, source='small'):
        if self.beats and self.text:
            keep = safe_keep(self.keep[:110], self.text, self.known)
            self.kept += [keep] if keep else []
            self.owned += [self.told[:110]] if self.told and self.told.isascii() and not MODERN.search(self.told) else []
        return None


# Who of residents.json is about, round the house and in the parish; the others were of the streets that stood there before the town.
AROUND = ('winston', 'foreman', 'vicar', 'parish_couple_a', 'parish_couple_b', 'parish_reader', 'parish_farmer', 'parish_elder', 'parish_neighbour',
          'parish_walker', 'parish_friend', 'parish_prayer', 'parish_regular')
PLACE = {'winston': 'You are at Croft Manor or on its grounds.', 'foreman': 'You are at your building site behind the manor, by the piece of old wall that leads into the hill.'}


def about(director, npc):
    """What his own record says of him just now: residents.Resident.describe(), or {} if he is not among those she has near her."""
    for key, p in getattr(director, 'near', {}).items():
        if key[0] == npc:
            return director.actors[key].describe(p, 480+director.tick//90)
    return {}


class Neighbour(Guest):
    """One of the people round Lara's house. now: about()."""
    allowed = PARISH

    def __init__(self, mind, npc, k, name, lang, minute, weather='', now=None, before=()):
        import residents                                    # (it is the companion's own module, beside this folder)
        self.book, self.now = residents, now or {}
        super().__init__(mind, npc, k, name, lang, minute, weather, (), before)
        self.adult = residents.BIOGRAPHIES[npc]['age'] >= 18

    def opens(self):
        """His first words are wanted: she has walked up to him."""
        him = 'Madam has come up to you.' if self.npc == 'winston' else 'She has come up to you and stopped. You know who she is: the lady of the manor.'
        return (him+' She has not said yet what she wants. Your first words to her: one SAY, short, out of what you are just doing or what stands between you two. '
                'LARA: three things she might really want of this very person here and now (what he is doing, what he knows, what he has just said), never "how are you".')

    def life(self):
        b, npc, lang = self.book, self.npc, self.lang
        c, bio, job = b.CAST[npc], b.background(npc, lang), b.knowledge.career(npc)
        knows = b.LORE.get(npc, '')
        if self.mind.finished & 1:                          # she has been to Peru since
            knows = knows.replace('This is before the first trip to Peru. ', '')
        names = lambda k: f'{b.speech.display_name(k, lang)} ({b.CAST[k]["name"]}, {b.CAST[k]["role"]})' if lang == 'ko' else f'{b.CAST[k]["name"]} ({b.CAST[k]["role"]})'
        q = self.now
        rows = [f'You are {b.speech.display_name(npc, lang)}, {bio["age"]}, {c["role"]}, {c["gender"]}. {c["personality"]} What matters most to you: {bio["values_most"]}. {PLACE.get(npc, "You are in the parish, by the old church near the manor.")}',
                f'On your mind today: {c["goal"]}',
                f'Your work: {job["field"]}, {job["years"]} years of it.' if job.get('years') else '',
                knows,
                'In your own words: '+' '.join(f'"{bio[f]}"' for f in ('job', 'temperament', 'past')),
                'You all know one another here: '+'; '.join(names(k) for k in AROUND if k != npc and k in b.CAST)+'.',
                'Lara Croft lives at Croft Manor with Winston, her butler, alone. The port of Kingsmere lies beyond the hill; the number 9 bus goes there from her gate.']
        if q:
            rows.append(f'Just now: {q["business"]}, {q["movement"]}. You are {q["state"]}. How far you trust her: {q["trust"]} of 100. How rested you are: {q["energy"]} of 100.')
            if q['recent_events']:
                rows.append('Between you and her lately, the newest last: '+', '.join(q['recent_events'])+' (hit: she has hurt you; witness, alarm: you were frightened).')
            for name, words in (('observations', 'You have seen or heard'), ('neighbours', 'From the neighbours')):
                if q[name]:
                    rows.append(f'{words}: {str(q[name])[:700]}')
        return [r for r in rows if r]

    def matter(self):
        """What a quest has him know just now, in the game's own words: he may tell it, and must not add to it."""
        rows = []
        p = next((p for key, p in getattr(self.mind, 'around', {}).items() if key[0] == self.npc), None)
        for card in getattr(p, 'quests', ()):
            rows.append(f'If she asks about "{card.cue.split("|")[0]}" you know this and tell her, but nothing beyond it: '+' '.join(f'"{s}"' for s in card.lines if s))
        return rows

    def sheet(self):
        most, less = live.MOST[self.lang]
        how = self.now.get('speech') or self.book.speech.profile(self.npc, self.lang)
        call = how.get('address')
        manner = '. '.join(str(how[f]).rstrip('.') for f in ('register', 'cadence', 'habit') if how.get(f))
        if self.lang == 'ko':
            speak = (f'한국어로만 말함. 말투: {manner}. '+(f'라라를 "{call}"(이)라고 부르되 매번 부르지 않음. ' if call else '')+'한국 사람이 정말로 하는 말로 짧고 입에 붙게, 영어를 옮긴 말투와 "당신" 금지. '
                     f'SAY 한 줄은 {most}자 안. LARA 한 줄은 34자 안, 해요체. SILENT와 BYE는 {less}자 안. KEEP과 TOLD 두 줄만은 영어로 씀.')
        else:
            speak = live.SPEAK['en'].format(most=most, less=less)+f' {manner}.'
        return '\n'.join([*self.life(), *self.matter(), 'SPEAK. '+speak])
