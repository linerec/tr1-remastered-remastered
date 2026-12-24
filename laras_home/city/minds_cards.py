"""world/townsfolk/minds_cards.txt -> src/minds_cards.inl. The grammar stands at the head of the text file. Called by minds.py words."""
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent/'world')]
from townsfolk import words as W                            # noqa: E402

SRC = HERE.parent.parent/'src'
WHERE = ('walk', 'kerb', 'stop', 'sit', 'lean', 'stall', 'monument', 'phone', 'talk', 'table', 'shelf', 'line', 'counter', 'floor')      # the last five in a house
GROUPS = ('none', 'push', 'scare', 'crash', 'hurt', 'fun', 'kind', 'row', 'sad', 'odd', 'splash', 'steal', 'fire', 'death', 'queue', 'car', 'law')
PARTS = ('to', 'saw', 'heard')
MEET = ('glance', 'nudge', 'name', 'photo', 'child', 'knowall', 'disapproves', 'reporter')       # city_fame.h: Meeting, from 1
FIELDS = ('food', 'rest', 'toilet', 'company', 'fun', 'comfort', 'money', 'safety', 'joy', 'anger', 'fear', 'sorrow', 'shame', 'pride', 'fondness', 'surprise', 'stress', 'energy', 'agg', 'cou', 'war', 'tal', 'hum', 'neat', 'pat', 'tru', 'pri', 'wor',
          'age', 'hour', 'warm', 'rain', 'snow', 'fog', 'wind', 'dark', 'crowd', 'lara', 'wait', 'armed', 'wanted', 'known', 'admires', 'envies', 'fears_her', *('in_'+q for q in ('joy', 'anger', 'fear', 'sorrow', 'shame', 'pride', 'fondness', 'surprise')), 'courtesy', 'sign', 'step', 'seen', 'is', 'mood', 'why', 'by', 'to', 'day')
MASKS = {'mood': ('even', 'cheerful', 'tired', 'tense', 'cross', 'low', 'afraid', 'tender', 'proud', 'tipsy'), 'why': ('nothing', 'need', 'matter', 'deed', 'day', 'weather', 'town', 'ailment'),
         'by': ('baker', 'cakes', 'chippy', 'deli', 'curry', 'chinese', 'ices', 'toys', 'records', 'shoes', 'jeweller', 'books', 'outfitter', 'antiques', 'second_hand', 'video', 'electrical', 'florist', 'travel', 'wool', 'newsagent', 'butcher', 'cafe', 'furnisher', 'pub'),
         'to': ('none', 'work', 'school', 'shop', 'lunch', 'pub', 'home', 'see', 'market', 'rest', 'station'), 'day': ('mon', 'tue', 'wed', 'thu', 'fri', 'sat', 'sun')}
IS = ('woman', 'man', 'child', 'teen', 'adult', 'old', 'alone', 'company', 'umbrella', 'bag', 'dog', 'smoker', 'drinker', 'rovers', 'kids', 'small', 'late', 'stranger', 'foreign', 'knows', 'heardof', 'likes', 'fears', 'dislikes', 'riding', 'sunny', 'books', 'music', 'fan', 'envious', 'wary', 'police')
TIES = ('none', 'mate', 'child', 'parent', 'sibling', 'kin', 'house', 'love', 'friend', 'work', 'school', 'club', 'next', 'pub', 'keeper', 'custom', 'ex')
GAUGES = ('warmth', 'admiration', 'envy', 'trust', 'fear', 'wariness', 'respect', 'debt')     # city_relations.inl, Gauge
VERBS = ('on', 'stop', 'go', 'in', 'to', 'back', 'run')
PLACES = ('awning', 'bench', 'shop', 'cafe', 'pub', 'loo', 'phone', 'stall', 'quay', 'bakery', 'over')
LOOKS = ('ahead', '1', '2', '3', 'lara', 'it', 'up', 'down', 'back', 'away', 'round')


def names(enum):
    """What city_people.h has in an enum, in small letters: {name: as C++ says it}"""
    text = re.sub(r'//[^\n]*', '', (SRC/'city_people.h').read_text(encoding='ascii'))
    body = re.search(r'enum '+enum+r' : uint8_t \{(.*?)\}', text, re.S)[1]
    head = 'Act' if enum == 'Act' else 'Manner'
    return {q[len(head):].lower(): 'city::'+q for q in re.findall(r'\b'+head+r'[A-Z]\w*', body)}


def fail(at, what):
    raise SystemExit(f'{at}: {what}')


def condition(w, at, roles):
    of = 0
    if re.match(r'[23]\.', w):
        of, w = int(w[0])-1, w[2:]
        if of >= roles:
            fail(at, f'nobody is number {of+1}: {w}')
    m = re.fullmatch(r'([a-z_]+)([<>=])(.+)', w)
    if not m:
        no = w.startswith('no') and w[2:] in IS
        k = w[2:] if no else w
        if k not in IS:
            fail(at, f'no such word: {w}')
        return of, 'is', 3 if no else 2, 1 << IS.index(k)
    field, op, v = m.groups()
    if op == '=':
        if field not in MASKS:
            fail(at, f'{field} has no names')
        bits = 0
        for q in v.split('|'):
            if q not in MASKS[field]:
                fail(at, f'{field} knows no {q}')
            bits |= 1 << MASKS[field].index(q)
        return of, field, 2, bits
    if field not in FIELDS or field in MASKS or field == 'is' or not re.fullmatch(r'-?\d*\.?\d+', v):
        fail(at, f'cannot compare {w}')
    return of, field, '<>'.index(op), int(float(v)*10) if field == 'seen' else int(v)      # seen: in tenths


def relations():
    """The names of relations.txt in the order of enum Rel."""
    text = (SRC/'city_relations.inl').read_text(encoding='ascii')
    text = text[text.index('kRelations['):]
    return re.findall(r'^    \{"(\w+)", \d', text[:text.index('\n};')], re.M)


def other(words, at, rels):
    """with/third: (how, ties, metres, close, relations any of, also any of, of the second to the third, gauges)"""
    w = words.split()
    how, ties, near, close = None, 0, 6, -101
    masks, nums = {'rel': 0, 'also': 0, '2.rel': 0}, []
    i = 0
    while i < len(w):
        if w[i] == 'company':
            how = 1
        elif w[i].startswith('tie='):
            how = 2
            for q in w[i][4:].split('|'):
                if q not in TIES:
                    fail(at, f'no such tie: {q}')
                ties |= 1 << TIES.index(q)
        elif w[i].partition('=')[0] in masks:
            key, _, names = w[i].partition('=')
            for q in names.split('|'):
                if q not in rels:
                    fail(at, f'relations.txt knows no {q}')
                masks[key] |= 1 << rels.index(q)
            how = 6
        elif re.fullmatch(r'(back\.)?([a-z]+)[<>]-?\d+', w[i]) and re.split(r'[<>]', w[i].replace('back.', ''))[0] in GAUGES:
            m = re.fullmatch(r'(back\.)?([a-z]+)([<>])(-?\d+)', w[i])
            nums.append((GAUGES.index(m[2]), '<>'.index(m[3]), int(bool(m[1])), int(m[4])))
            how = how or 6
        elif w[i] in ('foe', 'stranger'):
            how = 3 if w[i] == 'foe' else 4
        elif w[i] == 'near':
            i += 1
            near = int(w[i])
            how = how or 5                                  # anybody
        elif re.fullmatch(r'close[<>]\d+', w[i]):
            close = int(w[i][6:]) * (1 if w[i][5] == '>' else -1)
        else:
            fail(at, f'with whom? {w[i]}')
        i += 1
    if how is None or len(nums) > 3:
        fail(at, words)
    return how, ties, near, close, masks['rel'], masks['also'], masks['2.rel'], nums


def action(words, at, roles, acts, manners):
    w = words.split()
    verb, act, manner, look, to = w.pop(0), 'kActNone', '0xFF', 0, 0
    if verb not in VERBS:
        fail(at, f'no such verb: {verb}')
    if verb in ('go', 'in'):
        if not w or w[0] not in PLACES:
            fail(at, f'where to? {words}')
        to = PLACES.index(w.pop(0))
    elif verb == 'to':                                      # up to one of them, to where it happened, to her
        q = w.pop(0)
        to = {'it': 0, 'lara': 9}.get(q) if not q.isdigit() else int(q)
        if to is None or to > roles and to != 9:
            fail(at, words)
    while w:
        q = w.pop(0)
        if q == 'at':
            if not w or w[0] not in LOOKS or w[0].isdigit() and int(w[0]) > roles:
                fail(at, f'at what? {words}')
            look = LOOKS.index(w.pop(0))
        elif q[0] == '+':
            if q[1:] not in manners:
                fail(at, f'no such manner: {q}')
            manner = manners[q[1:]]
        elif q in acts:
            act = acts[q]
        else:
            fail(at, f'no such act: {q}')
    if verb == 'stop' and act == 'kActNone':
        fail(at, f'stops, and does what? {words}')
    return f'{{{VERBS.index(verb)}, {act}, {manner}, {look}, {to}}}'


def main():
    acts, manners, rels = names('Act'), names('Manner'), relations()
    cards = []
    for no, row in W._rows('minds_cards.txt'):
        at = f'minds_cards {no}'
        if row.startswith('=='):
            q = [z.strip() for z in row[2:].split('|')]
            if len(q) != 3:
                fail(at, row)
            v = dict(zip(q[2].split()[::2], q[2].split()[1::2]))
            if set(v) - {'w', 'rest', 'apart', 'again'} or 'w' not in v:
                fail(at, q[2])
            where = []
            for z in q[1].split(','):
                z = z.strip()
                a, _, b = z.partition(':')
                if a == 'meet' and b in MEET:
                    where.append(len(WHERE)+len(PARTS)*len(GROUPS)+MEET.index(b))
                elif b:
                    if a not in PARTS or b not in GROUPS:
                        fail(at, f'where? {z}')
                    where.append(len(WHERE)+PARTS.index(a)*len(GROUPS)+GROUPS.index(b))
                elif a in WHERE:
                    where.append(WHERE.index(a))
                else:
                    fail(at, f'where? {z}')
            if q[0] in [c['name'] for c in cards]:
                fail(at, f'{q[0]} twice')
            cards.append({'name': q[0], 'at': at, 'where': where, 'w': float(v['w']), 'rest': int(v.get('rest', 40)), 'apart': int(v.get('apart', 30)), 'again': int(v.get('again', 90)), 'with': [], 'if': [], 'beats': []})
            continue
        c = cards[-1]
        roles = 1+len(c['with'])
        if row.startswith('with ') or row.startswith('third '):
            if row.startswith('third ') != (len(c['with']) == 1) or c['if'] or c['beats']:
                fail(at, 'with, then third, before everything else')
            c['with'].append(other(row.split(' ', 1)[1], at, rels))
        elif row.startswith('if '):
            if c['beats']:
                fail(at, 'if comes before the beats')
            c['if'] += [condition(w, at, roles) for w in row[3:].split()]
        else:
            m = re.match(r'(\d+)-(\d+) \|(.*)', row)
            if not m or int(m[1]) > int(m[2]) or int(m[2]) > 240:
                fail(at, row[:60])
            do = {}
            for part in m[3].split('|'):
                who, _, what = part.strip().partition(' ')
                if not who.isdigit() or not 1 <= int(who) <= roles or int(who) in do:
                    fail(at, f'who? {part}')
                do[int(who)] = action(what, at, roles, acts, manners)
            if 1 not in do:
                fail(at, 'the first one does something in every beat')
            c['beats'].append((int(m[1]), int(m[2]), [do.get(i+1, '{0, kActNone, 0xFF, 0, 0}') for i in range(3)]))
    for c in cards:
        if not c['beats'] or len(c['beats']) > 7 or len(c['if']) > 12:
            fail(c['at'], f'{c["name"]}: {len(c["beats"])} beats')
    n = len(WHERE)+len(PARTS)*len(GROUPS)+len(MEET)
    half = lambda m: '{'+', '.join(f'0x{m >> 64*k & (1 << 64)-1:x}' for k in range((len(rels)+63)//64))+'}'
    who = lambda q: f'{{{q[0]}, 0x{q[1]:x}, {q[2]}, {q[3]}, {half(q[4])}, {half(q[5])}, {half(q[6])}, {len(q[7])}, {{{", ".join("{%d, %d, %d, %d}" % z for z in q[7])}}}}}'
    with open(SRC/'minds_cards.inl', 'w', encoding='ascii', newline='\n') as f:
        f.write('// Written by laras_home/city/minds.py words from world/townsfolk/minds_cards.txt.\n')
        f.write('enum Where : uint8_t { '+', '.join('W_'+w for w in WHERE)+', W_deeds };         // then to, saw, heard for every group of deeds\n')
        f.write('enum Field : uint8_t { '+', '.join('F_'+w for w in FIELDS)+', Fields };\n')
        f.write('enum Is : uint32_t { '+', '.join(f'Is_{w} = 1u << {i}' for i, w in enumerate(IS))+' };\n')
        f.write('enum Spot : uint8_t { '+', '.join('Spot_'+w for w in PLACES)+' };\nenum Gaze : uint8_t { '+', '.join('Gaze_'+(w if not w.isdigit() else 'at'+w) for w in LOOKS)+' };\n')
        f.write(f'constexpr int Groups_ = {len(GROUPS)};\n')
        import minds
        f.write('constexpr int8_t kByTrade[] = {'+', '.join(str(MASKS['by'].index(t)) if t in MASKS['by'] else '-1' for t in minds.TRADES)+'};\n')
        f.write('constexpr Cond kCond[] = {\n')
        at_c = at_b = 0
        for c in cards:
            c['c'] = at_c
            at_c += len(c['if'])
            for of, field, op, v in c['if']:
                f.write(f'    {{{of}, F_{field}, {op}, {v}}},\n')
        f.write('    {0, 0, 0, 0}};\nconstexpr Beat kBeat[] = {\n')
        for c in cards:
            c['b'] = at_b
            at_b += len(c['beats'])
            for lo, hi, do in c['beats']:
                f.write(f'    {{{lo}, {hi}, {{{", ".join(do)}}}}},\n')
        f.write('};\n// name; weight, rest, apart, again; conditions, beats; how many it takes, and who the others are: how, ties, metres, closeness; relations: any of, and any of, of the second to the third; gauges\nconstexpr Card kCard[] = {\n    {"", 0, 0, 0, 0, 0, 0, 0, 0, 0, {}},\n')
        for c in cards:
            w = (c['with']+[(0, 0, 0, 0, 0, 0, 0, [])]*2)[:2]
            f.write(f'    {{"{c["name"]}", {c["w"]:.2f}f, {c["rest"]}, {c["apart"]}, {c["again"]}, {c["c"]}, {len(c["if"])}, {c["b"]}, {len(c["beats"])}, {1+len(c["with"])}, {{'+', '.join(who(q) for q in w)+'}},\n')
        order, first = [], []
        for w in range(n):
            first.append(len(order))
            order += [i+1 for i, c in enumerate(cards) if w in c['where']]
        first.append(len(order))
        f.write('};\nconstexpr uint16_t kBucket[] = {'+', '.join(map(str, order))+'};\nconstexpr uint16_t kFirst[] = {'+', '.join(map(str, first))+'};\n')
    by = [sum(1 for c in cards if len(c['with']) == i) for i in range(3)]
    print(len(cards), 'cards:', by[0], 'for one,', by[1], 'for two,', by[2], 'for three;', at_c, 'conditions,', at_b, 'beats')
    empty = [f'{PARTS[(w-len(WHERE))//len(GROUPS)]}:{GROUPS[(w-len(WHERE)) % len(GROUPS)]}' for w in range(len(WHERE), n-len(MEET)) if first[w] == first[w+1] and (w-len(WHERE)) % len(GROUPS)]
    if empty:
        print('no answer to', ' '.join(empty))
