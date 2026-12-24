"""Contact sheet of a level's HD textures: python texsheet.py LEVEL [out.png] (LEVEL may be 'build')."""
import os
import sys

from PIL import Image, ImageDraw

from trg import read_trg

G = r'C:\Program Files (x86)\Steam\steamapps\common\Tomb Raider I-III Remastered\1'
HERE = os.path.dirname(os.path.abspath(__file__))
lv = sys.argv[1]
p = os.path.join(HERE, 'build', 'GYM.TRG') if lv == 'build' else os.path.join(G, 'DATA', lv + '.TRG')
ids = read_trg(p, False)['ids']
C, TS = 16, 112
rows = (len(ids) + C - 1) // C
im = Image.new('RGB', (C * TS, rows * (TS + 14)), (30, 30, 30))
d = ImageDraw.Draw(im)
for k, i in enumerate(ids):
    x, y = (k % C) * TS, (k // C) * (TS + 14)
    try:
        t = Image.open(os.path.join(G, 'TEX', f'{i}.DDS'))
        mode = t.mode
        t = t.convert('RGB').resize((TS - 4, TS - 4))
        im.paste(t, (x + 2, y + 2))
    except Exception:
        mode = '?'
    d.text((x + 2, y + TS), f'{k + 1}:{i} {mode}', fill=(255, 255, 0))
out = sys.argv[2] if len(sys.argv) > 2 else os.path.join(HERE, 'out', f'tex_{lv}.png')
im.save(out)
print(out, len(ids))
