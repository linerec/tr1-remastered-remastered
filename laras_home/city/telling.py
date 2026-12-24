"""What is said in the year: python -B run.py telling ../../src/year_words.txt ../../src/year_words.inl

The text file is the source (UTF-8, English || Korean); the C++ table made from it is ASCII.
"""
import sys

import words


def main(src, out):
    rows = []
    for no, raw in enumerate(open(src, encoding='utf-8').read().split('\n'), 1):
        line = raw.strip()
        if not line or line.startswith('#'):
            continue
        head, ko = line.split('||')
        key, voice, who, en = [x.strip() for x in head.split('|')]
        name, _, name_ko = [x.strip() for x in who.partition(',')]
        hz, size, pace = [float(x) for x in voice.split()]
        if any(r[0] == key for r in rows):
            raise SystemExit('line %d: %s is there already' % (no, key))
        if len(en) > 200:
            raise SystemExit('line %d is too long to be said' % no)
        rows.append((key, hz, size, pace, name, name_ko, en, ko.strip()))
    with open(out, 'w', encoding='ascii', newline='\n') as f:
        f.write('// Written by laras_home/city/telling.py from year_words.txt. Key, voice (hertz, throat, pace), who, Korean, what, Korean.\n')
        for r in rows:
            f.write('{"%s", %sf, %sf, %sf, %s, %s,\n    %s,\n    %s},\n' % ((r[0],)+tuple(repr(x) for x in r[1:4])+tuple(words.quote(x) for x in r[4:])))
    print(len(rows), 'lines')


if __name__ == '__main__':
    main(*sys.argv[1:])
