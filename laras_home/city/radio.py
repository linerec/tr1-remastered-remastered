"""What is on the air: python -B -I run.py radio radio.txt ../../src/radio_words.inl

Reads radio.txt (its head tells the language of it), checks it and writes the C++ tables of citytape.cpp, ASCII only.
"""
import json
import re
import sys
from pathlib import Path

import words

KINDS = ['open', 'sign', 'talk', 'sky', 'road', 'ad']
DAYS = words.DAYS
AIR = ['rain', 'snow', 'fog', 'gale', 'hot', 'cold', 'dry', 'school']
SHIPS = ['blow', 'from', 'sees']
JAMS = ['queue', 'broken', 'works', 'closed', 'bridge', 'bus', 'ice']           # tape::Road, from 1 on
MONTH = words.BEFORE


def date(t):
    m, d = t.split('-')
    return MONTH[int(m)-1]+int(d)-1


def week(t):
    if t == 'all':
        return 127
    out = 0
    for x in t.split(','):
        out |= {'week': 31, 'end': 96}.get(x) or 1 << DAYS.index(x)
    return out


def read(path):
    voices, shows, rows, area, ships, bad = [], [], [], [], [], []
    jams, wish = [], []
    for no, raw in enumerate(open(path, encoding='utf-8').read().split('\n'), 1):
        line = raw.strip()
        if not line or line.startswith('#'):
            continue
        if line.count(' || ') == 2:                      # how it is said is for the recording (voices.py)
            line = line.rsplit(' || ', 1)[0]
        part = [x.strip() for x in line.split(' | ')]
        try:
            if line.startswith('voice '):
                en, ko = part[2].split(' || ')
                voices.append((part[0][6:], [float(x) for x in part[1].split()], en, ko))
                continue
            if line.startswith('show '):
                a, b = part[2].split('-')
                en, ko = part[4].split(' || ')
                shows.append((part[0][5:], week(part[1]), int(a), int(b), [v[0] for v in voices].index(part[3]), en, ko))
                continue
            if line.startswith('area '):
                area.append(tuple(line.split(' | ')[1].split(' || ')))
                continue
            head = line.split(' | ')[0].split()
            if head[0] == 'jam':
                jams.append((JAMS.index(head[1]), *[x.strip() for x in line.split(' | ', 1)[1].split(' || ')]))
                continue
            if head[0] == 'wish':
                wish.append((int(head[2]) if head[1] == 'before' else 6, *[x.strip() for x in line.split(' | ', 1)[1].split(' || ')]))
                continue
            if head[0] in SHIPS:
                ships.append((SHIPS.index(head[0]), head[1], *line.split(' | ')[1].split(' || ')))
                continue
            more = line.startswith('+')
            text = line[1:].strip() if more else line.split(' | ', 1)[1]
            en, ko = [x.strip() for x in text.split(' || ')]
            say = -1
            m = re.match(r'(\w+): ', en)
            if m and m[1] in [v[0] for v in voices]:
                say = [v[0] for v in voices].index(m[1])
                en = en[m.end():]
                k = re.match(r'(\w+): ', ko)
                if not k or k[1] != m[1]:
                    raise ValueError('the Korean has another voice')
                ko = ko[k.end():]
            if more:
                rows.append((*rows[-1][:8], say, en, ko, 1))
                continue
            kind, first, last, days, air, h0, h1 = KINDS.index(head[0]), 0, 364, 127, 0, 0, 24
            for t in head[1:]:
                if re.match(r'\d\d-\d\d', t):
                    a, _, b = t.partition('..')
                    first, last = date(a), date(b or a)
                elif re.match(r'\d+-\d+h$', t):
                    h0, h1 = map(int, t[:-1].split('-'))
                elif t in AIR:
                    air |= 1 << AIR.index(t)
                else:
                    days = week(t)
            rows.append((len(shows)-1, kind, first, last, days, air, h0, h1, say, en, ko, 0))
        except (ValueError, IndexError) as e:
            bad.append('line %d: %s (%s)' % (no, line[:70], e))
    return voices, shows, rows, area, ships, jams, wish, bad


def check(voices, shows, rows, area, ships, jams, wish, bad):
    if [j[0] for j in jams] != [i//2 for i in range(2*len(JAMS))]:
        bad.append('two lines for every kind of jam, in this order: '+' '.join(JAMS))
    if [w[0] for w in wish] != [0, 1, 2, 3, 4, 5, 6, 6, 6]:
        bad.append('a line before each of the six records, and three after')
    for v, _, en, ko in voices:
        if not en or not ko:
            bad.append('voice '+v)
    for s, sh in enumerate(shows):
        have = {r[1] for r in rows if r[0] == s}
        if sh[0] not in ('any', 'small') and not {0, 1, 2} <= have:
            bad.append('show %s has no %s' % (sh[0], [KINDS[k] for k in (0, 1, 2) if k not in have]))
        if not [r for r in rows if r[0] == s and r[1] == 0 and r[3]-r[2] == 364 and r[4] == 127 and not r[5]] and sh[0] != 'any':
            bad.append('show %s: no opening for any day' % sh[0])
    for d in range(7):
        for h in range(24):
            if not [s for s in shows if s[0] != 'any' and s[1] >> d & 1 and s[2] <= h < s[3]]:
                bad.append('nothing is on: %s %d' % (DAYS[d], h))
    for kind, need in (('sky', AIR[:7]), ('road', []), ('ad', [])):
        mine = [r for r in rows if r[1] == KINDS.index(kind)]
        for a in need:
            if sum(1 for r in mine if r[5] >> AIR.index(a) & 1) < 2:
                bad.append('%s: too little for %s' % (kind, a))
        if len(mine) < 4:
            bad.append('too few of '+kind)
    for r in rows:
        en, ko = r[9], r[10]
        if len(en) > 235:
            bad.append('too long to be said: '+en[:60])
        if not re.search('[가-힣]', ko):
            bad.append('no Korean: '+en[:50])
        if re.search('[^ -~]', en):
            bad.append('a letter the voice cannot say: '+en[:50])
    if len(area) != 6 or {(k, w) for k, w, *_ in ships} < {(1, x) for x in 'nesw'} | {(2, x) for x in ('fair', 'rain', 'fog', 'snow')}:
        bad.append('the ships are not told enough')
    return bad


def main(src, out):
    voices, shows, rows, area, ships, jams, wish, bad = read(src)
    bad = check(voices, shows, rows, area, ships, jams, wish, bad)
    streets = json.loads((Path(__file__).resolve().parent.parent/'world/townsfolk/terms.json').read_text(encoding='utf-8'))['streets']
    for b in bad:
        print('radio:', b)
    if bad:
        raise SystemExit(1)
    q = words.quote
    # Shows for a certain day go before those for every day, `any` is the last.
    with open(out, 'w', encoding='ascii', newline='\n') as f:
        f.write('// Written by laras_home/city/radio.py from radio.txt. Do not edit.\n#ifdef RADIO_VOICES\n')
        for _, n, en, ko in voices:
            f.write('{{%sf, %sf, %sf, %sf}, %s, %s},\n' % (*(repr(x) if '.' in repr(x) else repr(x)+'.' for x in n), q(en), q(ko)))
        f.write('#endif\n#ifdef RADIO_SHOWS\n// days, from, to, voice, name\n')
        for _, d, a, b, v, en, ko in shows:
            f.write('{%d, %d, %d, %d, %s, %s},\n' % (d, a, b, v, q(en), q(ko)))
        f.write('#endif\n#ifdef RADIO_ROWS\n// show, kind, first day, last, days of the week, air, from, to, voice, the words, goes on\n')
        for r in rows:
            f.write('{%d, %d, %d, %d, %d, %d, %d, %d, %d,\n    %s,\n    %s, %d},\n' % (*r[:9], q(r[9]), q(r[10]), r[11]))
        f.write('#endif\n#ifdef RADIO_AREAS\n')
        for en, ko in area:
            f.write('{%s, %s},\n' % (q(en), q(ko)))
        f.write('#endif\n#ifdef RADIO_SHIPS\n')
        for k, w, en, ko in ships:
            f.write("{%d, %s, %s, %s},\n" % (k, w if w.isdigit() else "'%s'" % {'fair': 'f', 'rain': 'r', 'fog': 'g', 'snow': 's'}.get(w, w), q(en), q(ko)))
        f.write('#endif\n#ifdef RADIO_JAMS\n')
        for _, en, ko in jams:
            f.write('{%s, %s},\n' % (q(en), q(ko)))
        f.write('#endif\n#ifdef RADIO_WISHES\n')
        for _, en, ko in wish:
            f.write('{%s, %s},\n' % (q(en), q(ko)))
        f.write('#endif\n#ifdef RADIO_STREETS\n')
        for en, ko in streets.items():
            f.write('{"%s", %s},\n' % (en, q(ko)))
        f.write('#endif\n')
    print(len(shows), 'programmes,', len(rows), 'lines,', len(voices), 'voices')


if __name__ == '__main__':
    main(*sys.argv[1:])
