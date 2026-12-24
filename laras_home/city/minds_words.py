"""world/townsfolk/minds_words.txt and minds_deeds.txt -> src/minds_words.inl, src/minds_deeds.inl: ASCII tables any compiler reads. Called by minds.py words."""
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent/'world')]
import words                                                # noqa: E402
from townsfolk import words as W                            # noqa: E402
from small_words import formal                              # noqa: E402  the one rule for the formal level

SRC = HERE.parent.parent/'src'
FEEL = ('Joy', 'Anger', 'Fear', 'Sorrow', 'Shame', 'Pride', 'Fondness', 'Surprise')
WHERE = ('work', 'school', 'home', 'shop', 'street')
WHO = ('any', 'smile', 'back', 'clock', 'kids', 'small', 'dog', 'garden', 'pub', 'rovers', 'alone', 'widow', 'night', 'old', 'child', 'teen', 'woman', 'man', 'bets', 'books', 'music', 'car')


def feelings(parts, where):
    """'Joy+20 Anger-10' -> pairs, at most two."""
    out = []
    for q in parts:
        m = re.fullmatch(r'([A-Z][a-z]+)([+-]\d+)', q)
        if not m or m[1] not in FEEL:
            raise SystemExit(f'{where}: no such feeling: {q}')
        out.append((FEEL.index(m[1]), int(m[2])))
    if len(out) > 2:
        raise SystemExit(f'{where}: two feelings at most')
    return out+[(0, 0)]*(2-len(out))


def table(f, name, rows, kind='Said'):
    f.write(f'const {kind} {name}[] = {{\n')
    for r in rows:
        f.write('    {'+r+'},\n')
    f.write('};\n')


GROUPS = ('none', 'push', 'scare', 'crash', 'hurt', 'fun', 'kind', 'row', 'sad', 'odd', 'splash', 'steal', 'fire', 'death', 'queue', 'car', 'law')
# Who speaks the lines of `watch` and `street`. On duty the uniform speaks: a constable is formal whatever he is at home. The others keep their own
# level. What is not here is said to nobody (he mutters it) or is not said at all (the action key, the night at the station, the paper).
UNIFORM = ('hello', 'stop', 'run', 'guns', 'off', 'down', 'warn', 'fine', 'fine_car', 'arrest', 'crowd', 'ask')
OWN = ('saw', 'saw_car', 'room', 'there', 'gone', 'thanks_bag', 'thanks_purse', 'thanks_coin', 'dry', 'dry_bye')
SCALES = ('trust', 'liking', 'respect', 'fear', 'debt', 'admiration', 'envy', 'wariness')


def deeds():
    """minds_deeds.txt -> src/minds_deeds.inl"""
    q, rows, now, again = words.quote, [], None, {'good': [], 'bad': []}
    for no, row in W._rows('minds_deeds.txt'):
        at = f'minds_deeds {no}'
        if row.startswith('=='):
            name, _, rest = row[2:].partition('|')
            p = rest.split()
            v = dict(zip(p[::2], p[1::2]))
            now = {'name': name.strip(), 'v': v, 'to': ([], {}), 'saw': ([], {}), 'told': ([], {}), 'line': {}, 'me': [], 'kid': [], 'own': []}
            if v['group'] not in GROUPS or v['lasts'] not in ('day', 'vivid') or int(v['see']) > 255 or int(v['hear']) > 255:
                raise SystemExit(f'{at}: {row}')
            rows.append(now)
            continue
        head, _, rest = row.partition(' ')
        if head == 'again':
            which, _, rest = rest.partition(' ')
            again[which].append(W._two(rest, at))
            continue
        if head in ('to', 'saw', 'told'):
            a, _, b = rest.partition('|')
            feel, bond = [], {}
            for w in a.split():
                feel += feelings([w], at)[:1]
            for w in b.split():
                m = re.fullmatch(r'([a-z]+)([+-]\d+)', w)
                if not m or m[1] not in SCALES:
                    raise SystemExit(f'{at}: no such scale: {w}')
                bond[m[1]] = int(m[2])
            if len(feel) > 3:
                raise SystemExit(f'{at}: three feelings at most')
            now[head] = (feel, bond)
        elif head in ('me', 'kid', 'own'):
            now[head].append(W._two(rest, at))
            if len(now[head]) > (6 if head == 'me' else 1):
                raise SystemExit(f'{at}: too many of {head}')
        elif head.isdigit() and int(head) < 4:
            now['line'][int(head)] = W._two(rest, at)
        else:
            raise SystemExit(f'{at}: {row[:50]}')
    # What somebody says to her, with its formal Korean beside it if that is another. A child has none, and what is not said to her has none.
    spoken = lambda z, to_her: q(z[0])+', '+q(z[1])+', '+(q(formal(z[1])) if to_her and formal(z[1]) != z[1] else 'nullptr')
    pairs = lambda f: '{'+', '.join('{%d, %d}' % z for z in f+[(0, 0)]*(3-len(f)))+'}'
    with open(SRC/'minds_deeds.inl', 'w', encoding='ascii', newline='\n') as f:
        f.write('// Written by laras_home/city/minds.py words from world/townsfolk/minds_deeds.txt: name, metres seen and heard, size, news, vivid,\n// group; what the one it is done to, who sees it and who is told feels; what each makes of Lara; what is said of it; what he says to her face himself (six, English, Korean, and\n// the Korean of whoever speaks formally, null: the same), a child instead, and its name as a reason.\n')
        f.write('enum Group : uint8_t { '+', '.join('G_'+g for g in GROUPS)+', Groups };\n')
        table(f, 'kDeed', [f'"{r["name"]}", {r["v"]["see"]}, {r["v"]["hear"]}, {r["v"]["size"]}, {r["v"]["news"]}, {str(r["v"]["lasts"] == "vivid").lower()}, G_{r["v"]["group"]},\n     {{{", ".join(pairs(r[k][0]) for k in ("to", "saw", "told"))}}},\n     '
              + '{'+', '.join('{'+', '.join(str(r[k][1].get(s, 0)) for s in SCALES)+'}' for k in ('to', 'saw', 'told'))+'},\n     {'
              + ', '.join('{'+q(r['line'][i][0])+', '+q(r['line'][i][1])+'}' if i in r['line'] else '{nullptr, nullptr}' for i in range(4))+'},\n     {'
              + ', '.join('{'+spoken(z, i < 6)+'}' if z else '{nullptr, nullptr, nullptr}' for i, z in enumerate((r['me']+[None]*6)[:6]+(r['kid'] or [None])+(r['own'] or [None])))+'}' for r in rows], 'DeedRow')
        for k in ('good', 'bad'):
            table(f, 'kAgain'+k.capitalize(), [spoken(z, True) for z in again[k]], 'Spoken')
    print(len(rows), 'deeds')


def main():
    deeds()
    says = {k: {} for k in ('mood', 'need', 'feel', 'gauge', 'scale')}
    panel, tell, way, watch, street = [], [], [], {}, {}
    matters, small, why = [('own', 'something of their own', '혼자 품은 고민')], [], []
    for no, row in W._rows('minds_words.txt'):
        head, _, text = row.partition('|')
        en, ko = W._two(text, f'minds_words {no}')
        kind, *rest = head.split()
        if kind in says:
            says[kind][int(rest[0])] = (en, ko)
        elif kind == 'matter':
            if rest[0] in [q[0] for q in matters]:
                raise SystemExit(f'minds_words {no}: {rest[0]} twice')
            matters.append((rest[0], en, ko))
        elif kind == 'small':
            where, who, *rest = rest
            money = 'Money' in rest
            hours = float(rest[rest.index('hours')+1])
            pair = feelings([q for q in rest[:rest.index('hours')] if q != 'Money'], f'minds_words {no}')
            small.append((WHERE.index(where), sum(1 << WHO.index(q) for q in who.split(',')), pair, hours, money, en, ko))
        elif kind in ('panel', 'tell', 'way'):
            {'panel': panel, 'tell': tell, 'way': way}[kind].append((rest[0], en, ko))
        elif kind in ('watch', 'street'):
            {'watch': watch, 'street': street}[kind].setdefault(rest[0], []).append((en, ko))
        elif kind == 'why':
            why.append((rest[0], en, ko))
        else:
            raise SystemExit(f'minds_words {no}: {row[:50]}')
    q = words.quote
    with open(SRC/'minds_words.inl', 'w', encoding='ascii', newline='\n') as f:
        f.write('// Written by laras_home/city/minds.py words from world/townsfolk/minds_words.txt.\n')
        for kind, name in (('mood', 'kMoodSaid'), ('need', 'kNeedSaid'), ('feel', 'kFeelSaid'), ('gauge', 'kGaugeSaid'), ('scale', 'kScaleSaid')):
            rows = says[kind]
            if sorted(rows) != list(range(len(rows))):
                raise SystemExit(f'{kind}: a number is missing')
            table(f, name, [f'{q(rows[i][0])}, {q(rows[i][1])}' for i in range(len(rows))])
        f.write('enum PanelKey : uint8_t { '+', '.join('L_'+k for k, *_ in panel)+', kPanelKeys };\n')
        for rows, letter, name in ((tell, 'T', 'kTellSaid'), (way, 'G', 'kWaySaid')):
            f.write('enum '+('Tell' if letter == 'T' else 'Way_')+'Key : uint8_t { '+', '.join(f'{letter}_{k}' for k, *_ in rows)+f', k{"Tell" if letter == "T" else "Way"}Keys }};\n')
            table(f, name, [f'{q(a)}, {q(b)}' for _, a, b in rows])
        table(f, 'kPanelSaid', [f'{q(a)}, {q(b)}' for _, a, b in panel])
        table(f, 'kMatterSaid', [f'{q(a)}, {q(b)}' for _, a, b in matters])
        f.write('enum WhyKey : uint8_t { '+', '.join('Y_'+k for k, *_ in why)+', kWhyKeys };\n')
        table(f, 'kWhySaid', [f'{q(a)}, {q(b)}' for _, a, b in why])
        f.write('// Where, who (bits), two feelings and how much, hours it stays, about money, the words.\n')
        table(f, 'kSmall', [f'{w}, 0x{who:x}, {{{a[0]}, {a[1]}}}, {{{b[0]}, {b[1]}}}, {h:.1f}f, {str(m).lower()}, {q(en)}, {q(ko)}' for w, who, (a, b), h, m, en, ko in small], 'Small')
    for name, rows_of, whose in (('watch', watch, 'city_watch.cpp: what the police, the ambulance people and those they ask say'), ('street', street, 'city_trifle.cpp: what is said when she helps, and what the action key offers')):
        with open(SRC/(name+'_words.inl'), 'w', encoding='ascii', newline='\n') as f:
            f.write(f'// Written by laras_home/city/minds.py words from world/townsfolk/minds_words.txt, {name}. {whose}.\n')
            f.write('enum Key : uint8_t { '+', '.join('K_'+k for k in rows_of)+', Keys };\n')
            first, at = [], 0
            for rows in rows_of.values():
                first.append(at)
                at += len(rows)
            f.write('constexpr uint8_t kFirst[Keys + 1] = {'+', '.join(map(str, first+[at]))+'};\n')
            high = lambda k, ko: q(formal(ko)) if k in UNIFORM+OWN and formal(ko) != ko else 'nullptr'
            f.write('constexpr bool kUniform[Keys] = {'+', '.join(str(k in UNIFORM).lower() for k in rows_of)+'};        // formal whoever it is\n')
            table(f, 'kSaid', [f'{q(a)}, {q(b)}, {high(k, b)}' for k, rows in rows_of.items() for a, b in rows], 'Two')
    lost = [k for k in UNIFORM+OWN if k not in watch and k not in street]
    if lost:
        raise SystemExit(f'minds_words: nobody says {lost}')
    print(len(matters), 'matters,', len(small), 'small things,', len(why), 'reasons')
    return 0
