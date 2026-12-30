"""Refit either cut in a trr_films folder. Keep fitted takes, paths and audio."""
from pathlib import Path
import re
import sys


def study(text):
    shot = 0
    out = []
    # Keep the same rain on the glass in reverse angles and long shots.
    wet = False
    for line in text.splitlines():
        if line.startswith('shot '):
            shot = int(line.split()[1])
            wet = shot not in (1, 90)
        if line == '  pane .7' and shot == 90:
            line = '  if rain\n    pane .7\n  end'
        if wet and line.strip().startswith('when '):
            out.append(line)
            out.extend(('  if rain', '    pane .7', '  end'))
            wet = False
            continue
        if shot in (3, 4, 91) and re.match(r'\s*hold lara right (two_fingers|none)\b', line):
            continue
        if line.startswith('# The window seat:'):
            line = line.replace('three arched windows', 'two arched windows')
        if line.startswith('# The rucksack is still buckled.'):
            line = '# The rucksack is still buckled. The book settles on her face.'
        line = line.replace('4  she takes aim all the same', '4  she sleeps through another ring')
        if shot in (90, 1) and 'cam 0 world 2.6' in line:
            # The nearer of the two upper lights, not the central mullion.
            line = line.replace('-7.05 2.30 6.86', '-7.05 2.13 6.65').replace('-7.05 2.16 6.84', '-7.05 2.13 6.65')
        if shot == 1 and 'focus .5 > 1.5 .8' in line:
            line = '  focus 1.48 > 1.98 .45'
        if shot == 4 and 'cam 0 world' in line:
            line = '  cam 0 world 1.48 -3.86 1.29 4.10 -4.98 .77 4.79 > -3.94 1.27 4.14 -4.99 .77 4.79'
        if shot == 4 and line.strip().startswith('focus '):
            line = '  focus 1.30 > 1.22 .36'
        out.append(line)
    rain = '  if rain\n    pane .7\n  end\n'
    return ('\n'.join(out)+'\n').replace(rain+rain, rain)


def refit(old, new):
    name = 'telephone.film'
    folder = Path(new)
    folder.mkdir(parents=True, exist_ok=True)
    source = (Path(old)/name).read_text('utf8')
    if 'film telephone' not in source:
        raise ValueError('Expected the study film')
    (folder/name).write_text(study(source), encoding='utf8', newline='\n')
    prologue = Path(old)/'prologue.film'
    if prologue.exists():
        (folder/prologue.name).write_text(reveal(prologue.read_text('utf8')), encoding='utf8', newline='\n')


def reveal(text):
    # Hold the actual first frame as she becomes visible, before the rise.
    return text.replace('act her film_rise at 2200\nhide her',
                        'act her film_rise at 2100 speed 0\nact her film_rise at 2200 blend 0\nhide her')


if __name__ == '__main__':
    refit(*sys.argv[1:])
