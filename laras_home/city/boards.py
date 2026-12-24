"""The boards of the year in Korean: python -B run.py boards ../../src/year_boards.txt ../../src/year_boards.inl"""
import sys

import words


def main(src, out):
    rows = []
    for line in open(src, encoding='utf-8').read().split('\n'):
        if line.strip() and not line.startswith('#'):
            en, ko = line.rsplit('||', 1)
            rows.append((en.strip(), ko.strip()))
    with open(out, 'w', encoding='ascii', newline='\n') as f:
        f.write('// Written by laras_home/city/boards.py from year_boards.txt. What a board says, and that in Korean.\n')
        for en, ko in rows:
            f.write('{%s,\n    %s},\n' % (words.quote(en), words.quote(ko)))
    print(len(rows), 'boards')


if __name__ == '__main__':
    main(*sys.argv[1:])
