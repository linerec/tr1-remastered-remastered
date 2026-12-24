"""Winston's post on the hall table: python -B -I run.py post post.txt ../../src/post_words.inl

post.txt is the source (its head tells how it is written); here it is checked and becomes a C++ table, ASCII only.
"""
import re
import sys

import words

KINDS = ['letter', 'typed', 'card', 'bill', 'invitation', 'child', 'parcel']
CHAPTERS = 'peru greece egypt atlantis cat hive wall venice rig tibet xian home mask vegas india pacific london nevada antarctica hallows artifact'.split()


def date(t):
    m, d = t.split('-')
    return words.BEFORE[int(m)-1]+int(d)-1


def pair(t):
    en, _, ko = [x.strip() for x in t.partition('||')]
    if not en or not ko or re.search('[^ -~£]', en):
        raise ValueError(t[:60])
    return en, ko


def read(path):
    out = []
    for no, raw in enumerate(open(path, encoding='utf-8').read().split('\n'), 1):
        line = raw.strip()
        if not line or line.startswith('#'):
            continue
        try:
            if line.startswith('== '):
                key, kind, when, who = [x.strip() for x in re.split(r'\s*(?<!\|)\|(?!\|)\s*', line[3:], maxsplit=3)]
                q = dict(key=key, kind=KINDS.index(kind), chapter=-1, first=0, last=364, step=0, who=pair(who), text=[], note=None)
                if when in CHAPTERS:
                    q['chapter'] = CHAPTERS.index(when)
                elif when.startswith('step '):
                    q['step'] = int(when[5:])
                elif when:
                    q['first'], q['last'] = map(date, when.split('..'))
                out.append(q)
            elif line.startswith('- '):
                out[-1]['note'] = pair(line[2:])
            else:
                out[-1]['text'].append(pair(line))
        except (ValueError, IndexError) as e:
            raise SystemExit('post.txt, line %d: %s (%s)' % (no, line[:60], e))
    return out


def main(src, out):
    all_ = read(src)
    bad = []
    if len(all_) > 64 or len({q['key'] for q in all_}) != len(all_):
        bad.append('too many letters, or two with one name')
    for q in all_:
        for i in (0, 1):
            n = sum(len(t[i]) for t in q['text'])
            if not q['text'] or len(q['text']) > 4 or n > (400, 230)[i]:
                bad.append('%s: %d lines, %d letters' % (q['key'], len(q['text']), n))
    if sum(1 for q in all_ if q['chapter'] < 0 and not q['step'] and q['last']-q['first'] == 364) < 12:
        bad.append('too few for any day')
    for b in bad:
        print('post:', b)
    if bad:
        raise SystemExit(1)
    q_ = words.quote
    with open(out, 'w', encoding='ascii', newline='\n') as f:
        f.write('// Written by laras_home/city/post.py from post.txt. Do not edit.\n// kind, chapter, first day, last, step, from whom, up to four paragraphs, what Winston has pencilled under it\n')
        for q in all_:
            text = [('{%s,\n     %s}' % (q_(a), q_(b))) for a, b in q['text']]+['{L"", L""}']*(4-len(q['text']))
            note = q['note'] or ('', '')
            f.write('{%d, %d, %d, %d, %d, {%s, %s}, {%s},\n    {%s, %s}},          // %s\n' % (q['kind'], q['chapter'], q['first'], q['last'], q['step'], q_(q['who'][0]), q_(q['who'][1]),
                                                                                    ',\n    '.join(text), q_(note[0]), q_(note[1]), q['key']))
    print(len(all_), 'letters')


if __name__ == '__main__':
    main(*sys.argv[1:])
