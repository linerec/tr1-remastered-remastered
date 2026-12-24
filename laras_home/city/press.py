"""The Courier's and the studio's words: python -B -I run.py press press.txt interview.txt ../../src/press_words.inl

press.txt: key | English | Korean, each written for itself; here it is checked and becomes C++ tables, ASCII only.
"""
import re

import words

SIX = [str(i) for i in range(6)]


def read(path):
    out = {}
    for no, raw in enumerate(open(path, encoding='utf-8').read().split('\n'), 1):
        line = raw.strip()
        if not line or line.startswith('#'):
            continue
        part = [x.strip() for x in line.split(' | ')]
        if len(part) != 3 or part[0] in out or not re.search('[\uac00-\ud7a3]', part[2]) or re.search('[^ -~]', part[1]):
            raise SystemExit('press.txt, line %d: %s' % (no, line[:70]))
        out[part[0]] = part[1:]
    return out


CHAPTERS = 'peru greece egypt atlantis cat hive wall venice rig tibet xian home mask vegas india pacific london nevada antarctica hallows artifact'.split()


def date(t):
    m, d = t.split('-')
    return words.BEFORE[int(m)-1]+int(d)-1


def pair(t):
    en, _, ko = [x.strip() for x in t.partition('||')]
    if not en or not re.search('[\uac00-\ud7a3]', ko) or re.search('[^ -~]', en):
        raise ValueError(t[:50])
    return en, ko


def interviews(path):
    """[(key, chapter or -1, first day, last, least step, most, (en, ko), [((en, ko), (en, ko)) x 3])], and the small talk."""
    ask, small = [], {'hello': [], 'gate': [], 'bye': [], 'later': []}
    for no, raw in enumerate(open(path, encoding='utf-8').read().split('\n'), 1):
        line = raw.strip()
        if not line or line.startswith('#'):
            continue
        try:
            head, rest = [x.strip() for x in re.split(r' \|(?: |$)', line, maxsplit=1)]
            if head in small:
                small[head].append(pair(rest))
            elif head == 'a':
                a, b = re.split(r' \| ', rest, maxsplit=1)
                a, b = pair(a), pair(b)
                if len(a[0]) > 78 or len(a[1]) > 60 or len(b[0]) > 230 or len(b[1]) > 140:
                    raise ValueError('too long: %d %d %d %d' % (len(a[0]), len(a[1]), len(b[0]), len(b[1])))
                ask[-1][7].append((a, b))
            else:
                key = head.split()[1]
                tag, text = [x.strip() for x in re.split(r'\| ', rest, maxsplit=1)]
                q = [key, -1, 0, 364, 0, 9, pair(text), []]
                if len(q[6][0]) > 200 or len(q[6][1]) > 110:
                    raise ValueError('question too long')
                if tag in CHAPTERS:
                    q[1] = CHAPTERS.index(tag)
                elif tag.startswith('step ..'):
                    q[5] = int(tag[7:])
                elif tag.startswith('step '):
                    q[4] = int(tag[5:])
                elif tag:
                    a, b = tag.split('..')
                    q[2], q[3] = date(a), date(b)
                ask.append(q)
        except (ValueError, IndexError) as e:
            raise SystemExit('interview.txt, line %d: %s (%s)' % (no, line[:60], e))
    for q in ask:
        if len(q[7]) != 3:
            raise SystemExit('interview.txt: %s has %d answers' % (q[0], len(q[7])))
    if len(ask) > 32 or min(map(len, small.values())) < 1:
        raise SystemExit('interview.txt: too many questions, or nothing to say hello with')
    return ask, small


def main(src, asked, out):
    w = read(src)
    ask, small = interviews(asked)
    table = {'CHOOSE': [a+'.'+b for a in ('choose', 'chosen') for b in 'abc'],
             'RECORDS': [a+'.'+i for i in SIX for a in ('record', 'by')],
             'SAYINGS': [a+'.'+i for i in SIX for a in ('say', 'print', 'mend')],
             'BOXES': ['box.words', 'box.mend']}
    left = set(w)-{k for v in table.values() for k in v}
    if left:
        raise SystemExit('press.txt: nobody asks for '+', '.join(sorted(left)))
    with open(out, 'w', encoding='ascii', newline='\n') as f:
        f.write('// Written by laras_home/city/press.py from press.txt. Do not edit.\n')
        for name, keys in table.items():
            f.write('#ifdef PRESS_%s\n' % name)
            for k in keys:
                f.write('{%s,\n    %s},\n' % (words.quote(w[k][0]), words.quote(w[k][1])))
            f.write('#endif\n')
        q = words.quote
        f.write('#ifdef PRESS_QUESTIONS\n// chapter, first day, last, least step, most, the question, three answers and what is made of them\n')
        for _, c, a, b, s0, s1, t, three in ask:
            f.write('{%d, %d, %d, %d, %d, {%s, %s}, {\n' % (c, a, b, s0, s1, q(t[0]), q(t[1])))
            for x, y in three:
                f.write('    {{%s, %s},\n     {%s, %s}},\n' % (q(x[0]), q(x[1]), q(y[0]), q(y[1])))
            f.write('}},\n')
        f.write('#endif\n')
        for name, rows in small.items():
            f.write('#ifdef PRESS_%s\n' % name.upper())
            for en, ko in rows:
                f.write('{%s, %s},\n' % (q(en), q(ko)))
            f.write('#endif\n')
    print(len(w), 'lines,', len(ask), 'questions')


if __name__ == '__main__':
    import sys
    main(*sys.argv[1:])
