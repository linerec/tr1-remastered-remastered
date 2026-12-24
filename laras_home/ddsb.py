import sys, os
from PIL import Image
here = os.path.dirname(os.path.abspath(__file__))
ims = []
for i in sys.argv[1:]:
    p = os.path.join(here, 'build', 'TEX', f'{i}.DDS')
    if not os.path.exists(p): p = os.path.join(r'C:\Program Files (x86)\Steam\steamapps\common\Tomb Raider I-III Remastered\1\TEX', f'{i}.DDS')
    try: im = Image.open(p).convert('RGB').resize((256, 256))
    except Exception as e: print(i, e); im = Image.new('RGB', (256, 256), (255, 0, 255))
    ims.append(im)
o = Image.new('RGB', (256 * len(ims), 256))
for k, im in enumerate(ims): o.paste(im, (k * 256, 0))
o.save(os.path.join(here, 'out', 'ddsb.png')); print('ok')
