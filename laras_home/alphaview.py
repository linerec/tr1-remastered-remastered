import sys, os
import numpy as np
from PIL import Image
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import GAME
out = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'out')
ims = []
for i in sys.argv[1:]:
    im = Image.open(os.path.join(GAME, '1', 'TEX', '%s.DDS' % i)).convert('RGBA')
    a = np.asarray(im)[:, :, 3]
    print(i, im.size, 'alpha<32: %.2f' % (a < 32).mean(), 'alpha>224: %.2f' % (a > 224).mean())
    bg = Image.new('RGBA', im.size, (255, 0, 255, 255)); bg.alpha_composite(im)
    ims.append(bg.convert('RGB').resize((256, 256)))
o = Image.new('RGB', (256 * len(ims), 256))
for k, im in enumerate(ims): o.paste(im, (k * 256, 0))
o.save(os.path.join(out, 'alphaview.png'))
