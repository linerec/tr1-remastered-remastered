import re
import os
p = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'trg_obj.py')
s = open(p, encoding='utf-8').read()
s = s.replace("L = read_level(os.path.join(GAME, g, 'DATA', f'{lv}.{ext}'))\nT = read_trg(os.path.join(GAME, g, 'DATA', f'{lv}.TRG'), False)",
"BUILD = os.environ.get('BUILD')  # folder with a built level (and TEX\\\\ with extra DDS)\nDATA = BUILD or os.path.join(GAME, g, 'DATA')\nL = read_level(os.path.join(DATA, f'{lv}.{ext}'))\nT = read_trg(os.path.join(DATA, f'{lv}.TRG'), False)")
s = s.replace("out = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'out', f'obj_{g}_{lv}')",
"out = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'out', f'obj_{g}_{lv}' + ('_build' if BUILD else ''))")
s = s.replace("        src = os.path.join(GAME, g, 'TEX', f'{tid}.DDS')\n",
"        src = os.path.join(GAME, g, 'TEX', f'{tid}.DDS')\n        if BUILD and os.path.exists(os.path.join(BUILD, 'TEX', f'{tid}.DDS')):\n            src = os.path.join(BUILD, 'TEX', f'{tid}.DDS')\n")
open(p, 'w', encoding='utf-8').write(s)
print(s.count('BUILD'))
