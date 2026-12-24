"""The words of the town: events.txt, issues.txt, selves.txt, trades.txt and terms.json, read once.

A person's record holds numbers of lines, never the lines, so a better line reaches everybody at once.
"""
import datetime as dt
import json
import re
import zlib
from pathlib import Path

HERE = Path(__file__).resolve().parent
TERMS = json.loads((HERE/'terms.json').read_text(encoding='utf8'))
NEW_YEAR = dt.date(1997, 1, 1)
FIRST_DAY = dt.date(1997, 3, 29)


FIRST = ('msg_', 'away', 'hates', 'betrayed', 'awe', 'afraid', 'hate_held', 'sour_held', 'fear_held')     # THOUGHT: conditions of first words that come before all others


def _rows(name):
    for no, row in enumerate((HERE/name).read_text(encoding='utf8').split('\n'), 1):
        row = row.strip()
        if row and not row.startswith('#'):
            yield no, row


def _two(text, where):
    en, sep, ko = text.partition('||')
    if not sep or not en.strip() or not ko.strip():
        raise ValueError(f'{where}: two languages wanted: {text[:60]}')
    return en.strip(), ko.strip()


def read_selves():
    out, sec = {}, None
    for no, row in _rows('selves.txt'):
        if row.startswith('['):
            sec = out.setdefault(row[1:-1], [])
            continue
        cond, _, text = row.partition('|')
        sec.append((cond.split(),)+_two(text, f'selves {no}'))
    return out


def read_stuff():
    """{list: [(conditions, English, Korean)]}, and the miles to the towns."""
    out, miles, sec = {}, {}, None
    for no, row in _rows('stuff.txt'):
        if row.startswith('['):
            sec = out.setdefault(row[1:-1], [])
            continue
        cond, _, text = row.partition('|')
        if text.count('||') == 2:
            text, _, far = text.rpartition('||')
            miles[text.partition('||')[0].strip()] = int(far)
        sec.append((cond.split(),)+_two(text, f'stuff {no}'))
    return out, miles


def names(text):
    """The names in curly brackets of a line."""
    return [q.partition('.')[0] for q in re.findall(r'\{([^}]+)\}', text)]


def read_between():
    """{kind: [(conditions, English 1, Korean 1, English 2, Korean 2)]}"""
    out, sec, half = {}, None, None
    for no, row in _rows('between.txt'):
        if row.startswith('['):
            sec = out.setdefault(row[1:-1], [])
        elif row.startswith('>'):
            sec.append(half+_two(row[1:], f'between {no}'))
            half = None
        else:
            if half is not None:
                raise ValueError(f'between {no}: no second side')
            cond, _, text = row.partition('|')
            half = (cond.split(),)+_two(text, f'between {no}')
    return out


def read_before():
    """[{'at', 'org', 'name', 'born', 'came', 'places', 'rows', 'stay'}]: the years elsewhere."""
    out = []
    span = lambda s: tuple(int(q) for q in s.strip().split('-'))
    for no, row in _rows('before.txt'):
        if row.startswith('= '):
            head, born, came, places = (q.strip() for q in row[2:].split('|'))
            org, _, name = head.partition(' ')
            out.append(dict(at=len(out), org=org, name=name, born=span(born), came=span(came), places=_places(places), rows=[], stay=None))
            continue
        head, _, text = row.partition('|')
        two = _two(text, f'before {no}')
        if head.strip() == 'stay':
            out[-1]['stay'] = two
            continue
        when, *ages = head.split()
        m = re.fullmatch(r'(\d+)-(\d+)([mf]?)', ages[0]) if ages else None
        out[-1]['rows'].append((when, int(m[1]) if m else 3, int(m[2]) if m else 99, m[3] if m else '')+two)
    return out


def _places(text):
    """'a farm near X~X 농장,Lodz~우치': a comma parts two only after Korean."""
    out = []
    for q in re.split(r'(?<=[가-힣0-9]),', text):
        en, _, ko = q.partition('~')
        out.append((en.strip(), ko.split('~')[0].strip()))
    return out


def read_trades():
    out = {}
    for no, row in _rows('trades.txt'):
        field, _, text = row.partition('|')
        out.setdefault(field.strip(), []).append(_two(text, f'trades {no}'))
    return out


def read_events():
    out = {}
    for no, row in _rows('events.txt'):
        kind, cond, text = (q.strip() for q in row.split('|', 2))
        out.setdefault(kind, []).append((cond.split(),)+_two(text, f'events {no}'))
    return out


def read_years():
    """{year: (English, Korean)}: what happened in the town."""
    out = {}
    for no, row in _rows('years.txt'):
        y, _, text = row.partition(' ')
        out[int(y)] = _two(text, f'years {no}')
    return out


def read_views():
    """What one thinks of another's trouble: {kind: [(English, Korean)]}, [(conditions, English, Korean)]"""
    side, because, sec = {}, [], None
    for no, row in _rows('views.txt'):
        if row.startswith('['):
            head = row[1:-1].split()
            sec = side.setdefault(head[1], []) if head[0] == 'side' else because
            continue
        if sec is because:
            cond, _, text = row.partition('|')
            because.append((['/'.join('k:'+k for k in c[2:].split(',')) if c.startswith('k:') else c for c in cond.split()],)+_two(text, f'views {no}'))
        else:
            sec.append(_two(row, f'views {no}'))
    return side, because


FEELS = ('joy', 'anger', 'fear', 'sorrow', 'shame', 'pride', 'fondness', 'surprise')      # src/city_mind.h Feeling
VERBS = ('listen', 'word', 'speak', 'go', 'carry', 'money', 'find', 'work', 'keep', 'vouch')


def _feels(text, where):
    out = {}
    for q in text.split():
        m = re.fullmatch(r'([a-z]+)([+-]\d+)', q)
        if not m or m[1] not in FEELS+('trust',):
            raise ValueError(f'{where}: {q}')
        out[m[1]] = int(m[2])
    return out


def _lever(row, where):
    head, does, end, after, feels = (q.strip() for q in re.split(r'(?<!\|)\|(?!\|)', row))
    verb, trust = head.split()
    if verb not in VERBS:
        raise ValueError(f'{where}: {verb}')
    a, b = _two(does, where), _two(after, where)
    return dict(verb=verb, trust=int(trust), does=list(a), ending='' if end == '-' else end, after=list(b), feels=_feels(feels, where))


def read_levers():
    """{kind of matter: [{'verb', 'trust', 'does': [en, ko], 'ending', 'after': [en, ko], 'feels'}]}; '*' for any other."""
    out, sec = {}, None
    for no, row in _rows('levers.txt'):
        if row.startswith('=='):
            sec = out.setdefault(row[2:].strip(), [])
        else:
            sec.append(_lever(row, f'levers {no}'))
    return out


def yearday(mmdd):
    m, d = mmdd.split('-')
    return (dt.date(1997, int(m), int(d))-NEW_YEAR).days


class Issue:
    __slots__ = ('key', 'a', 'b', 'rel', 'w', 'most', 'line', 'pick', 'kin')

    def __init__(self, key):
        self.key, self.a, self.b, self.rel, self.w, self.most, self.line, self.pick, self.kin = key, [], [], '', 10., 9999, [], {}, ''

    def stages(self, role, reach):
        return [q for q in self.line if q[0] == role and q[3] == reach]


def read_issues():
    out, cur = {}, None
    for no, row in _rows('issues.txt'):
        if row.startswith('=='):
            parts = [q.strip() for q in row[2:].split('|')]
            cur = out[parts[0]] = Issue(parts[0])
            for q in parts[1:]:
                k, _, v = q.partition('=')
                if k == 'a':
                    cur.a = v.split()
                elif k == 'b':
                    cur.rel, _, c = v.partition(':')
                    cur.b = c.split()
                elif k == 'w':
                    cur.w = float(v)
                elif k == 'max':
                    cur.most = int(v)
                elif k == 'o':
                    cur.kin = v
                else:
                    raise ValueError(f'issues {no}: {k}')
            continue
        if row.startswith('$'):
            for q in row[1:].split(' | '):
                k, _, v = q.strip().partition('=')
                cur.pick[k] = [tuple(w.strip() for w in (z.split('~') if '~' in z else (z, z))) for z in re.split(r'\|' if '|' in v else ',', v)]
            continue
        head, _, text = row.partition('|')
        role, day, reach = head.split()
        fixed = day.endswith('!')
        reach, _, mood = reach.partition('~')
        if role not in 'ab' or reach not in ('o', 'c', 't'):
            raise ValueError(f'issues {no}: {row[:60]}')
        cur.line.append((role, yearday(day.rstrip('!')), fixed, reach, mood)+_two(text, f'issues {no}'))
    return out


SELVES, TRADES, EVENTS, ISSUES = read_selves(), read_trades(), read_events(), read_issues()
STUFF, STUFF_MILES = read_stuff()
BETWEEN, BEFORE = read_between(), read_before()
YEARS = read_years()
SIDE, BECAUSE = read_views()
LEVERS = read_levers()


def holds(cond, tags, num=None):
    """Conditions of the text files: a>40, words joined by /, ! for not. tags: a set; num: {'a': age, ...}."""
    for c in cond:
        m = re.fullmatch(r'([a-z_]+)([<>])(\d+)', c)
        if m:
            v = (num or {}).get(m[1])
            if v is None or not (v > int(m[3]) if m[2] == '>' else v < int(m[3])):
                return False
        elif c.startswith('!'):
            if c[1:] in tags:
                return False
        elif not any(q in tags for q in c.split('/')):
            return False
    return True


def draw(seed, n):
    """0..n-1, always the same for a seed."""
    return zlib.crc32(str(seed).encode()) % n if n else 0


def term(table, key, lang):
    v = TERMS[table].get(key)
    if v is None:
        return key
    if isinstance(v, list):
        return v[1 if lang == 'ko' else 0]
    return v if lang == 'ko' else key
