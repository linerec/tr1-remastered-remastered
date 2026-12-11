import sys, os
from PIL import Image, ImageDraw
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import GAME
ids = sys.argv[2:]; out = sys.argv[1]
o = Image.new('RGB', (3 * 300, ((len(ids) + 2) // 3) * 300), (40, 40, 40))
for k, i in enumerate(ids):
    im = Image.open(os.path.join(GAME, '1', 'TEX', '%s.DDS' % i)).convert('RGB').resize((280, 280))
    o.paste(im, ((k % 3) * 300 + 10, (k // 3) * 300 + 10))
    ImageDraw.Draw(o).text(((k % 3) * 300 + 14, (k // 3) * 300 + 12), i, fill=(255, 0, 0))
o.save(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'out', out))
