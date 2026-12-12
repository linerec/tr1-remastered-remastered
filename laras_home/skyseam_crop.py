"""Cut the 4096 x 4096 square around the panorama's wrap seam (rolled to the middle) for repair."""
import sys
import numpy as np
from PIL import Image
Image.MAX_IMAGE_PIXELS = None
src, out = sys.argv[1], sys.argv[2]
a = np.asarray(Image.open(src).convert('RGB'))
W = a.shape[1]
r = np.roll(a, W // 2, axis=1)
Image.fromarray(r[:, W // 2 - 2048:W // 2 + 2048]).save(out, quality=95)
print('ok', r.shape)
