"""The marked days of 1997: python -B -I run.py days ../../src/year_days.txt ../../src/year_days.inl

The text file is the source (UTF-8, English || Korean); the C++ table made from it is ASCII, so any compiler reads it.
"""
import sys

import words


def main(src, out):
    rows = []
    for no, raw in enumerate(open(src, encoding='utf-8').read().split('\n'), 1):
        line = raw.strip()
        if not line or line.startswith('#'):
            continue
        en, ko = line.split('||')
        when, name, note = [x.strip() for x in en.split('|')]
        a, _, b = when.partition('-')
        first = words.day(a)
        last = words.day(b) if b else first
        if last < first or (rows and first < rows[-1][0]):
            raise SystemExit('line %d is out of order' % no)
        rows.append((first, last, name, note, ko.strip()))
    with open(out, 'w', encoding='ascii', newline='\n') as f:
        f.write('// Written by laras_home/city/days.py from year_days.txt. Day from, day to, name, pencil, Korean pencil.\n')
        for a, b, name, note, ko in rows:
            f.write('{%d, %d, %s,\n    %s,\n    %s},\n' % (a, b, words.quote(name), words.quote(note), words.quote(ko)))
    print(len(rows), 'days')


if __name__ == '__main__':
    main(*sys.argv[1:])
