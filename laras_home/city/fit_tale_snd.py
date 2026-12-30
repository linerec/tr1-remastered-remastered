"""run.py fit_tale_snd NONE OUT BANK : the sounds of one story in a file of their own, OUT/<name>.snd.
BANK contains name_01.wav ... (48 kHz mono) and lies beside NAMES.md, whose first line is `# <name>.snd : ...` and whose rows are
name | takes | seconds | one, long or loop | level near reach | what is heard. Metres. The town reads every file named in city_ears.cpp (k_tales)."""
from pathlib import Path
import os
import re
import sys

import numpy as np

from fit_joy_snd import MS, RATE, level_take, loop, read, strike
from sound_fit_deep import encode, save
from sound_kit import GROUP


def pack(bank, dest):
    lines = (bank.parent/'NAMES.md').read_text(encoding='utf-8-sig').splitlines()
    out = re.match(r'# (\w+)\.snd', lines[0])[1]
    groups = {}
    for line in lines[1:]:
        row = [s.strip() for s in line.split('|')]
        if len(row) != 6 or row[3] not in ('one', 'long', 'loop'):
            continue
        name, count, _, kind, place, _ = row
        if name in groups or len(name.encode('ascii')) >= 24:
            raise ValueError(name)
        level, near, reach = map(float, place.split())
        g = np.zeros((), GROUP)
        g['name'], g['flags'] = name.encode(), int(kind == 'loop')
        g['level'], g['near'], g['reach'], g['bend'] = level, near, reach, 0 if kind == 'long' else .03
        cuts = []
        for i in range(1, int(count)+1):
            x = read(bank/f'{name}_{i:02}.wav')
            if kind == 'long':                          # a recording as it is: no edge is looked for
                cuts.append(x*(.89/abs(x).max()))
                continue
            x, loud = (loop if kind == 'loop' else strike)(x)
            cuts.append(level_take(x, loud, kind == 'loop'))
        gain = min(1., 1.65/max(abs(y).max() for y in cuts))
        rows = []
        for y in cuts:
            if kind == 'loop':                          # the file begins at a quiet crossing of the finished loop
                y = np.roll(y, -int(np.argmin(abs(y[:-1])+abs(y[1:]))))
            rows.append(encode(y*gain, RATE, ima=len(y) > 4000*MS))
        groups[name] = g, rows
    size = 32+sum(56+sum(32+len(d) for _, d in rows) for _, rows in groups.values())
    if size >= 24000000 or not 0 < len(groups) <= 64:
        raise ValueError(f'{out}.snd: {len(groups)} groups, {size} bytes')
    temp = dest/(out+'.snd.new')
    save(temp, groups)
    os.replace(temp, dest/(out+'.snd'))
    print(out+'.snd', len(groups), 'sounds', size, 'bytes')


if __name__ == '__main__':
    pack(Path(sys.argv[3]), Path(sys.argv[2]))
