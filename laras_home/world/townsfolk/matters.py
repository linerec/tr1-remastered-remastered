"""What is at stake for somebody this year: one matter, told by everybody it touches, each from his own side.

The facts of a matter stand once in kingsmere.folk (folk/matters.py finds them); matters.txt has the words. So two sisters
cannot disagree about the price of the house, only about the house.
"""
import re

from . import words as W
from .ko import particles

LINE = {}                   # key: [(role, stage, ending, reach, mood, en, ko)]
_NEED = re.compile(r'\{([A-Za-z_0-9]+)(?:\.\w+)?\}')
_CUT = re.compile(r'(?<=[.!?])(?=\s+[^\s])')
MONTHS = 'January February March April May June July August September October November December'.split()


def _read():
    key = None
    for no, row in W._rows('matters.txt'):
        if row.startswith('=='):
            key = row[2:].strip()
            LINE[key] = []
            continue
        head, _, text = row.partition('|')
        role, stage, reach, *mood = head.split()
        stage, _, end = stage.partition('/')
        if role not in 'abck' or reach not in 'osdcth' or not stage.isdigit():
            raise ValueError(f'matters {no}: {row[:60]}')
        en, ko = ('', '') if text.strip() == '-' else W._two(text, f'matters {no}')
        LINE[key].append((role, int(stage), end, reach, mood[0] if mood else 'calm', en, ko))


_read()


def sentences(text):
    out, at = [], 0
    for m in _CUT.finditer(text):
        out.append(text[at:m.start()].strip())
        at = m.start()
    out.append(text[at:].strip())
    # A quotation is not torn in two.
    glued = []
    for q in out:
        if glued and (glued[-1].count("'") % 2 == 1 and re.search(r"(^|\s)'", glued[-1]) and q.count("' ")+q.endswith("'")+q.count("',") or glued[-1].count('‘') > glued[-1].count('’')):
            glued[-1] += ' '+q
        else:
            glued.append(q)
    return glued


def units(text):
    """The sentences of a line, the first ones together until it is clear what is being talked of."""
    out = []
    for s in sentences(text):
        if out and len(out) == 1 and (out[0].count('{') < 2 or len(out[0]) < 40) and len(out[0]) < 90:
            out[0] += ' '+s
        else:
            out.append(s)
    return out


def stage_of(m, day):
    return sum(day >= t for t in m['at'])


def have(m, text, extra=()):
    """Are all the names in a line known for this matter?"""
    for q in _NEED.findall(text):
        k = q[:-3] if q.endswith('_ko') else q
        if k.lower() not in m['p'] and k not in m['t'] and k not in m['n'] and k not in m['m'] and k not in m['d'] and k not in extra and k not in ('o', 'age'):
            return False
    return True


def rows(m, role, stage, reach):
    """[(number of the line, row)] for a role as things stand; what is no longer true is not told."""
    L = LINE[m['k']]
    ok = [(i, q) for i, q in enumerate(L) if q[0] == role and q[3] == reach and q[1] <= stage and q[2] in ('', m['e']) and have(m, q[5]+q[6])]
    if not ok:
        return []
    top = max(q[1] for _, q in ok)
    if reach in 'sdct' and top < stage:
        spoken = [q[1] for q in L if q[0] == role and q[3] == 'o' and top < q[1] <= stage and q[2] in ('', m['e'])]
        if spoken:                                          # there is news since
            return []
    ok = [z for z in ok if z[1][1] == top]
    return ok if ok[0][1][5] else []


def pick(m, mid, role, stage, reach):
    ok = rows(m, role, stage, reach)
    return ok[W.draw(f'{mid}{role}{stage}{reach}', len(ok))] if ok else None


def pounds(v, ko):
    if isinstance(v, float) and v != int(v):
        a, b = divmod(int(round(v*100)), 100)
        if not a:
            return f'{b}펜스' if ko else f'{b}p'
        return f'{a:,}파운드 {b}펜스' if ko else f'£{a:,}.{b:02d}'
    return f'{int(v):,}파운드' if ko else f'£{int(v):,}'


def date(day, ko):
    d = W.NEW_YEAR+W.dt.timedelta(day)
    if ko:
        return ('작년 ' if d.year < 1997 else '내년 ' if d.year > 1997 else '')+f'{d.month}월 {d.day}일'
    return f'{d.day} {MONTHS[d.month-1]}'+(' last year' if d.year < 1997 else '')


def values(folk, p, m, lang, role, reach):
    """{name: words} for a line, spoken by p. role 'h': a neighbour speaks about somebody."""
    ko = lang == 'ko'
    out = {}
    for k, q in m['t'].items():
        w = q[1 if ko else 0]
        if role != 'a' and not ko and k != 'mine':          # 'mine' is the child's own sentence
            his = folk.gendered(m['p']['a'])['his']
            w = re.sub(r'\bmy\b', his, w)
            if role == 'h':
                w = re.sub(r'\bour\b', 'their', w)
        out[k] = out[k+'_ko'] = w
    for k, v in m['n'].items():
        out[k] = str(v)
    for k, v in m['m'].items():
        out[k] = pounds(v, ko)
    for k, v in m['d'].items():
        out[k] = date(v, ko)
    return out


def tell(folk, p, m, text, lang, role, reach='o', about=None, long=True, extra=None, met=()):
    """A line in words. about: the one a neighbour talks of."""
    ko = lang == 'ko'
    v = values(folk, p, m, lang, role, reach)
    if extra:
        v.update(extra)
    seen = set()

    def put(z):
        head, _, part = z[1].partition('.')
        name = head[:-3] if head.endswith('_ko') else head
        ref = about if name.lower() == 'o' else m['p'].get(name)
        if ref is not None and name not in v:
            if part:
                w = folk.gendered(ref).get(part.lower()) or folk.gendered(ref)['him']+'self'
                return w.capitalize() if part[0].isupper() else w
            first = name not in seen and name not in met
            seen.add(name)
            if m['k'] in ('match2', 'wedding2') and name in 'bc' and ref != p['k'] and isinstance(ref, int) and role in 'abc':
                q = folk.bare(ref)                          # the young pair is Tom and Abena to everybody in it
                return q[2] if ko else q[0]
            return folk.called(p, ref, lang, long=long and first and role != 'h', owner=m['p'].get('a') if role == 'h' else role)
        if head in v:
            return v[head]
        if head == 'age':
            return str(folk.age(p))
        raise KeyError(f'{head} in {text[:50]}')
    for _ in range(3):
        if '{' not in text:
            break
        text = re.sub(r'\{([A-Za-z_0-9.]+)\}', put, text)
    if ko:
        if p['vo'][0] == 1:                                 # a bare noun at the end of a sentence, formally (korean.py)
            text = re.sub(r'\[이요\](?=[.!])', '입니다', text)
        return particles(text)
    return tidy(re.sub(r"'s (?:his|her|their) (?=mother|father|brother|sister)", "'s ", text) if role == 'h' else text)


def tidy(text):
    text = re.sub(r"(^|[.!?] )(['‘]?)([a-z])", lambda m: m[1]+m[2]+m[3].upper(), text)
    text = re.sub(r'\b([Oo])n ((?!The )[A-Z]\w+ House)\b', lambda m: ('In ' if m[1] == 'O' else 'in ')+m[2], text)
    text = re.sub(r'\b([Aa]) (?=[aeiouAEIOU])(?!uni|use|one\b|eu|Uni)', r'\1n ', text)
    return re.sub(r'  +', ' ', text)
