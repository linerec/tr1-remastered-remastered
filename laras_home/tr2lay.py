import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trg import read_trg
from trlev import GAME
from PIL import Image
TB = read_trg(os.path.join(GAME, '2', 'DATA', 'ASSAULT.TRG'), False)
ims = []
for l in (33, 41, 55):
    i = TB['ids'][l - 1]; print('TR2 layer', l, '-> id', i)
    p = os.path.join(GAME, '2', 'TEX', f'{i}.DDS')
    try: ims.append(Image.open(p).convert('RGB').resize((256, 256)))
    except Exception as e: print('  ', e); ims.append(Image.new('RGB', (256, 256), (255, 0, 255)))
o = Image.new('RGB', (256 * len(ims), 256))
for k, im in enumerate(ims): o.paste(im, (k * 256, 0))
o.save(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'out', 'tr2lay.png'))
