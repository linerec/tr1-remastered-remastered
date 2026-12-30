"""Compile townsfolk/wills.txt. Run with python -B -I wills_words.py."""
import json
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent/'city'))
import minds_cards as cards

WHEN = 'talk event own town'.split()
WHO = 'adult teen child old'.split()
TRADES = 'nurse doctor constable busker docker sailor soldier publican fireman keeper sweeper vicar'.split()
TARGET = 'none her it him place bench shelter cafe pub kiosk phone stall rail sea busker shop stop door spot away friend family crowd passer constable doctor church view'.split()
OTHER = 'friend family passer constable doctor crowd'.split()
ITEM = 'none tea chips ice bandage umbrella coat map note flower keepsake photograph'.split()
EXTRA = 'wet hurt lost loaded stunt mine hers down warm cold camera sit dog_lost'.split()
NUMBER = 'ease bond debt hurry hours temper'.split()
OPS = dict(go='T', run='T', near='TM', lead='T', beside='N', sit='T', act='AN', face='T',
           say='', say2='', give='I', pay='N', ask='N', call='W', tell='W', back='', leave='')
OPS.update({'in': 'TN', 'with': 'WN'})
OPS.update(dict.fromkeys('shove slap fight arm hand hug cheek'.split(), ''))
MARKS = 'trust liking respect fear debt mood heal'.split()
ACTS = {v.split('Act', 1)[1]: v for v in cards.names('Act').values()}
for short, full in dict(Angry='TalkAngry', Excited='TalkExcited', Sure='TalkSure', Hear='Listen', LookAt='Watch').items():
    ACTS[short] = ACTS[full]
DEEDS = [row.split()[1] for _, row in cards.W._rows('minds_deeds.txt') if row.startswith('== ')]


def check(ok, at, what):
    if not ok:
        cards.fail(at, what)


def mask(words, choices, at):
    bits = 0
    for w in words:
        check(w in choices, at, 'unknown '+w)
        bit = 1 << choices.index(w)
        check(not bits & bit, at, 'duplicate '+w)
        bits |= bit
    check(bits, at, 'missing name')
    return bits


def condition(w, at):
    if w.startswith('ev:'):
        return 'C_event', 2, mask(w[3:].split('|'), cards.GROUPS, at)
    if w in EXTRA:
        return 'C_'+w, 1, 0
    m = re.fullmatch(r'(near:)?([a-z_]+)([<>])(-?\d+)', w)
    if m:
        prefix, key, op, n = m.groups()
        if prefix or key in ('friend', 'family', 'passer', 'kids'):
            check(op == '<' and int(n) > 0 and (not prefix or key in TARGET[5:19]+['church', 'view']), at, w)
            return 'C_kids' if key == 'kids' else 'C_near+T_'+key, 0, int(n)
        if key in NUMBER:
            return 'C_'+key, '<>'.index(op), int(n)
    _, key, op, n = cards.condition(w, at, 1)
    return cards.FIELDS.index(key), op, n


def steps(line, at):
    result = []
    for s in line.split('>'):
        words = s.split()
        check(words and words[0] in OPS and len(words) == 1+len(OPS[words[0]]), at, s)
        op = words[0]
        arg = n = 0
        for kind, w in zip(OPS[op], words[1:]):
            if kind in 'TW':
                choices = OTHER if kind == 'W' else TARGET[1:]
                check(w in choices or op == 'with' and w == 'him', at, s)
                arg = 'T_'+w
            elif kind == 'A':
                check(w in ACTS, at, 'unknown act '+w)
                arg = ACTS[w]
            elif kind == 'I':
                check(w in ITEM[1:], at, 'unknown item '+w)
                arg = 'I_'+w
            else:
                check(re.fullmatch(r'\d+(\.\d+)?' if kind == 'M' else r'\d+', w) and 0 < float(w) <= 600, at, s)
                n = str(float(w))+'f'
        result.append((op, arg, n))
    check(all(q[0] != 'leave' for q in result[:-1]), at, 'step after leave')
    return result


def read(rows):
    out = {}
    for no, row in rows:
        at = f'wills.txt:{no}'
        key, _, v = row.partition(' ')
        if key == '==':
            parts = [x.strip() for x in v.split('|', 2)]
            check(len(parts) == 3, at, row)
            name, when, tail = parts
            check(re.fullmatch('[a-z][a-z_0-9]{0,22}', name) and name not in out, at, name)
            m = re.fullmatch(r'(.+?)\s*\|\s*w (\d+) rest (\d+)', tail)
            check(m and 0 < int(m[2]) < 256 and int(m[3]) < 65536, at, tail)
            who, _, trades = m[1].partition(':')
            head = (mask(when.split(), WHEN, at), mask(WHO if who == 'all' else who.split(), WHO, at),
                    mask(trades.split('|'), TRADES, at) if trades else 0, int(m[2]), int(m[3]))
            out[name] = r = dict(head=head, at=at, a=[], b=[])
            continue
        check(out and v and (key not in r or key in ('a', 'b')), at, row)
        if key == 'for':
            r[key] = v
        elif key == 'if':
            r[key] = [condition(w, at) for w in v.split()]
        elif key in ('do', 'else'):
            r[key] = steps(v, at)
        elif key == 'marks':
            marks = {}
            for token in v.split():
                if token.startswith('deed:'):
                    check(token[5:] in DEEDS and 'deed' not in marks, at, token)
                    marks['deed'] = DEEDS.index(token[5:])
                else:
                    m = re.fullmatch(r'([a-z]+)([+-]\d+)', token)
                    check(m and m[1] in MARKS and m[1] not in marks and abs(int(m[2])) <= 100, at, token)
                    marks[m[1]] = int(m[2])
            r[key] = [marks.get(k, 0) for k in MARKS+['deed']]
        else:
            pair = [x.strip() for x in v.split('||')]
            check(key in ('a', 'b', 'row', 'row-') and len(pair) == 2 and all(pair), at, row)
            r.setdefault(key, []).append(tuple('L'+json.dumps(x) for x in pair))
    for name, r in out.items():
        check('for' in r and 'do' in r, r['at'], name)
        if any(op in ('shove', 'slap', 'fight', 'arm', 'hand', 'hug', 'cheek') for op, _, _ in r['do']):
            check(r['head'][0] == 1 and not r['head'][1] & 6, r['at'], 'adult talk only')
            prior = []
            for op, _, _ in r['do']:
                if op in ('arm', 'hand', 'hug', 'cheek'):
                    check('ask' in prior, r['at'], 'contact without consent')
                prior.append(op)
        for op, arg, n in r['do']+r.get('else', []):
            for key in {'ask': ('row', 'row-'), 'say': ('a',), 'say2': ('b',)}.get(op, []):
                check(r.get(key), r['at'], op+' without '+key)
    check(0 < len(out) < 256, 'wills.txt', 'bad count')
    return out


def emit(rows):
    def braces(xs):
        return '{'+', '.join(map(str, xs))+'}'
    def enum(prefix, keys):
        return 'enum { '+', '.join(prefix+k for k in keys)+' };'
    yield '// Written by laras_home/world/wills_words.py. Indices follow wills.txt.'
    yield enum('W_', list(rows)+['count'])
    yield enum('T_', TARGET+['count'])
    yield enum('I_', ITEM)
    yield enum('O_', OPS)
    yield enum('C_', [f'cards = {len(cards.FIELDS)}', 'event', 'kids']+EXTRA+NUMBER+['near'])
    yield 'enum { '+', '.join(f'Job_{t} = {1<<i}' for i, t in enumerate(TRADES))+' };'
    tables = dict(Test=[], Step=[], Line=[], Will=[])
    for name, r in rows.items():
        fields = [json.dumps(name), *r['head']]
        for key, table in zip(('if', 'do', 'else', 'a', 'b', 'row', 'row-'), ('Test', 'Step', 'Step', 'Line', 'Line', 'Line', 'Line')):
            a = tables[table]
            values = r.get(key, [])
            fields.append(braces([len(a), len(values)]))
            for q in values:
                a.append(braces(['O_'+q[0], *q[1:]] if table == 'Step' else q))
        fields.append(braces(r.get('marks', [])))
        tables['Will'].append(braces(fields))
    for kind, lines in tables.items():
        yield f'constexpr {kind} k{kind}[] = {{'
        for line in lines:
            yield '    '+line+','
        yield '};'


def rude_words():
    header = (cards.SRC/'city_fight.h').read_text(encoding='ascii')
    rows = header.split('rude_words[] = {', 1)[1].split('};', 1)[0]
    yield '# Generated by wills_words.py from fight::Rude in src/city_fight.h.'
    yield 'import re'
    for kind in ('Threatened', 'Insulted', 'Mocked'):
        terms = []
        for word in re.findall(r'\{'+kind+r',L("[^"]+")\}', rows):
            s = json.loads(word)
            if s[0].isascii():
                s = r'\b'+re.escape(s.rstrip('*'))+('' if s.endswith('*') else r'\b')
            terms.append(s)
        if not terms:
            raise ValueError('missing Rude words for '+kind)
        yield kind+' = '+ascii('|'.join(terms))
    yield 'RUDE = re.compile(Insulted+"|"+Mocked, re.I | re.ASCII)'
    yield 'THREAT = re.compile(Threatened, re.I | re.ASCII)'


if __name__ == '__main__':
    (HERE/'townsfolk'/'rude.py').write_text('\n'.join(rude_words())+'\n', encoding='ascii', newline='\n')
    rows = read(cards.W._rows('wills.txt'))
    (cards.SRC/'city_wills.inl').write_text('\n'.join(emit(rows))+'\n', encoding='ascii', newline='\n')
    print(len(rows), 'wills', sum(len(r[k]) for r in rows.values() for k in ('a', 'b')), 'lines')
