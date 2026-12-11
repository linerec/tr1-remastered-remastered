import sys, os
import numpy as np
from PIL import Image
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import GAME
out = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'out', sys.argv[1])
ims = []
for i in sys.argv[2:]:
    a = np.asarray(Image.open(os.path.join(GAME, '1', 'TEX', '%s.DDS' % i)).convert('RGBA'))[:, :, 3]
    rows = a.mean(1)
    print(i, 'alpha min %d mean %.1f' % (a.min(), a.mean()), 'row means top..bottom:', ' '.join('%d' % rows[k] for k in range(0, 512, 32)))
    ims.append(Image.fromarray(a).convert('RGB').resize((200, 200)))
o = Image.new('RGB', (200 * len(ims), 200))
for k, im in enumerate(ims): o.paste(im, (k * 200, 0))
o.save(out)
