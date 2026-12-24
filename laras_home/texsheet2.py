"""Contact sheet of HD textures by id (build\\TEX first, then the game's 1\\TEX), alpha over grey, labelled.
usage: python texsheet2.py id [id ...]   -> out\\texsheet2.png"""
import os
import sys

from PIL import Image, ImageDraw

here = os.path.dirname(os.path.abspath(__file__))
GAME_TEX = r'C:\Program Files (x86)\Steam\steamapps\common\Tomb Raider I-III Remastered\1\TEX'
ims = []
for i in sys.argv[1:]:
    im = None
    for d in (os.path.join(here, 'build', 'TEX'), GAME_TEX):
        p = os.path.join(d, f'{i}.DDS')
        if os.path.exists(p):
            try:
                im = Image.open(p).convert('RGBA').resize((256, 256))
            except Exception as e:      # noqa: BLE001
                print(i, 'unreadable', e)
            break
    if im is None:
        im = Image.new('RGBA', (256, 256), (255, 0, 255, 255))
    bg = Image.new('RGBA', (256, 256), (70, 70, 70, 255))
    bg.alpha_composite(im)
    ImageDraw.Draw(bg).text((4, 4), str(i), fill=(255, 255, 0, 255))
    ims.append(bg)
o = Image.new('RGBA', (256 * len(ims), 256))
for k, im in enumerate(ims):
    o.paste(im, (k * 256, 0))
o.save(os.path.join(here, 'out', 'texsheet2.png'))
print('ok')
