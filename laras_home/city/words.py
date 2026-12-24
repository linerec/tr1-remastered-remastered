"""What Kingsmere says: python -B -I run.py words ../../src/exchange_words.txt ../../src/exchange_words.inl

The text file is the source (UTF-8, English || Korean); the C++ table made from it is ASCII, so any compiler reads it.
"""
import re
import sys

DAYS = ['mon', 'tue', 'wed', 'thu', 'fri', 'sat', 'sun']
BEFORE = [0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334]


def quote(s):
    out = ''
    for c in s.strip():
        o = ord(c)
        if c in '"\\':
            out += '\\'+c
        elif 32 <= o < 127:
            out += c
        elif o < 0x10000:
            out += '\\u%04x' % o
        else:
            raise ValueError(s)
    return 'L"%s"' % out


def half(t):
    h, _, m = t.partition(':')
    return int(round((float(h)+(int(m)/60 if m else 0))*2))


def day(t):
    m, d = t.split('/')
    return BEFORE[int(m)-1]+int(d)-1


def week(t):
    return sum(1 << DAYS.index(x) for x in t.split(','))


def main(src, out):
    people, talks, turns, rings = [], [], [], []
    owner = None
    names = {}
    for no, raw in enumerate(open(src, encoding='utf-8').read().split('\n'), 1):
        line = raw.strip()
        if not line or line.startswith('#'):
            continue
        try:
            if line.startswith('== '):
                f = [x.strip() for x in line[3:].split('|')]
                a = f[0].split()
                if a[0] in ('ring', 'note'):
                    rings.append((a[0], a[1]))
                    owner = -len(rings)
                    continue
                hours = []
                for h in f[5].split(';'):
                    if h.strip():
                        w, t = h.split()
                        lo, hi = t.split('-')
                        hours.append((week(w), half(lo), half(hi)))
                assert len(hours) <= 4
                busy = re.search(r'busy=([\d.]+)', f[6] if len(f) > 6 else '')
                people.append((int(a[0]), a[1], f[1], f[2], int(f[3] or 0), [float(x) for x in f[4].split()], hours, 'machine' in (f[6] if len(f) > 6 else ''),
                               float(busy.group(1)) if busy else 0.))
                owner = len(people)-1
            elif line.startswith('--'):
                t = dict(owner=owner, d0=0, d1=364, h0=0, h1=96, week=127, need='', no='', set='', once=0, machine=0, first=len(turns), n=0)
                for w in line[2:].split():
                    k, _, v = w.partition('=')
                    if k == 'days':
                        t['d0'], t['d1'] = map(day, v.split('-'))
                    elif k == 'hours':
                        t['h0'], t['h1'] = (int(round(float(x)*4)) for x in v.split('-'))
                    elif k == 'week':
                        t['week'] = week(v)
                    elif k in ('need', 'set'):
                        t[k] = v
                    elif k == 'not':
                        t['no'] = v
                    elif k in ('once', 'machine'):
                        t[k] = 1
                    else:
                        raise ValueError(k)
                talks.append(t)
            else:
                who, text = line[0], line[1:].strip()
                en, ko = [x.strip() for x in text.split('||')][:2]        # the third is how it is said: voices.py
                assert who in 'KLS' and en and ko and all(ord(c) < 127 for c in en), line
                assert re.findall(r'{\w+}', en) == re.findall(r'{\w+}', ko) or '{part}' in en, line
                turns.append((who, en, ko))
                talks[-1]['n'] += 1
                names.setdefault(talks[-1]['owner'], 0)
        except Exception as e:
            raise SystemExit(f'{src}:{no}: {e!r}: {line}')
    flags = sorted({t[k] for t in talks for k in ('need', 'no', 'set') if t[k]})
    with open(out, 'w', newline='\n', encoding='ascii') as f:
        f.write('// Written by laras_home/city/words.py from exchange_words.txt. Do not edit.\n')
        f.write('const PersonRow kPerson[] = {\n')
        for n, kind, name, street, door, voice, hours, machine, busy in people:
            h = ', '.join('{%d, %d, %d}' % x for x in hours)
            f.write('    {%d, Kind::%s, %s, "%s", %d, {%s}, {%s}, %s, %sf},\n' % (n, kind.capitalize(), quote(name), street.replace("'", "\\'"), door,
                    ', '.join('%sf' % repr(x) for x in voice), h, 'true' if machine else 'false', repr(busy)))
        f.write('};\nconst TalkRow kTalk[] = {\n')
        for t in talks:
            fl = ['Flag::'+(t[k] or 'None') for k in ('need', 'no', 'set')]
            f.write('    {%d, %d, %d, %d, %d, %d, %s, %s, %d, %d},\n' % (t['owner'], t['d0'], t['d1'], t['h0'], t['h1'], t['week'], ', '.join(fl),
                    'true' if t['once'] else 'false', t['first'], t['n'] | (256 if t['machine'] else 0)))
        f.write('};\nconst TurnRow kTurn[] = {\n')
        for who, en, ko in turns:
            f.write("    {'%s', %s,\n     %s},\n" % (who, quote(en), quote(ko)))
        f.write('};\n')
        for kind in ('ring', 'note'):
            f.write('// %ss: %s\n' % (kind, ', '.join('%d %s' % (-i-1, n) for i, (k, n) in enumerate(rings) if k == kind)))
    print(len(people), 'people', len(talks), 'talks', len(turns), 'lines; flags', flags)
    print([(-i-1, r) for i, r in enumerate(rings)])


if __name__ == '__main__':
    main(*sys.argv[1:3])
