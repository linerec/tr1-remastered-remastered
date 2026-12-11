"""Contact sheet of HD texture layers of the build (alpha over a checker). Args: out.png layer [layer ...]"""
import sys, os
from PIL import Image, ImageDraw
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trg import read_trg
from trlev import GAME

here = os.path.dirname(os.path.abspath(__file__))
T = read_trg(os.path.join(here, 'build', 'GYM.TRG'), False)
out = sys.argv[1]; lays = [int(a) for a in sys.argv[2:]]
C = int(os.environ.get("LS_C", 4)); P = int(os.environ.get("LS_P", 240))
o = Image.new('RGB', (C * (P + 10), ((len(lays) + C - 1) // C) * (P + 26)), (40, 40, 40))
chk = Image.new('RGB', (P, P))
for y in range(0, P, 16):
    for x in range(0, P, 16):
        chk.paste((200, 0, 200) if (x + y) // 16 % 2 else (90, 0, 90), (x, y, x + 16, y + 16))
for k, l in enumerate(lays):
    i = T['ids'][l - 1] if 0 < l <= len(T['ids']) else None
    p = None
    for d in (os.path.join(here, 'build', 'TEX'), os.path.join(GAME, '1', 'TEX')):
        if i is not None and os.path.exists(os.path.join(d, f'{i}.DDS')):
            p = os.path.join(d, f'{i}.DDS'); break
    x, y = (k % C) * (P + 10) + 5, (k // C) * (P + 26) + 20
    if p:
        im = Image.open(p).convert('RGBA')
        w, h = im.size
        im = im.resize((P, P))
        bg = chk.copy(); bg.paste(im, (0, 0), im)
        o.paste(bg, (x, y))
        txt = f'L{l} id{i} {w}x{h}'
    else:
        txt = f'L{l} id{i} missing'
    ImageDraw.Draw(o).text((x, y - 15), txt, fill=(255, 255, 0))
o.save(os.path.join(here, 'out', out)); print(os.path.join(here, 'out', out))
