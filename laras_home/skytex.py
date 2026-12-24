import os
from PIL import Image
G = r'C:\Program Files (x86)\Steam\steamapps\common\Tomb Raider I-III Remastered'
here = os.path.dirname(os.path.abspath(__file__))
rows = [('1', [2019, 2020, 2023, 2021, 2022, 2024]), ('2', [2258, 2259, 2262, 2260, 2261, 2263])]
o = Image.new('RGB', (6 * 200, 2 * 200))
for r, (g, ids) in enumerate(rows):
    for c, i in enumerate(ids):
        try: im = Image.open(os.path.join(G, g, 'TEX', f'{i}.DDS')).convert('RGB').resize((200, 200))
        except Exception as e: print(g, i, e); im = Image.new('RGB', (200, 200), (255, 0, 255))
        o.paste(im, (c * 200, r * 200))
o.save(os.path.join(here, 'out', 'skytex.png'))
