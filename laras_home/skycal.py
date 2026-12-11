"""A calibration panorama (equirectangular, full sphere, 4096 x 2048) for the sky dome: elevation lines every
3 degrees (0 red, labelled), azimuth lines every 15 degrees (labelled; 0 = +z, 90 = +x).
Writes out/sky/cal.png"""
import os

import numpy as np
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
W, H = 4096, 2048
el = 90 - (np.arange(H) + 0.5) / H * 180
img = np.zeros((H, W, 3), float)
sky = np.clip((el - 0) / 60, 0, 1)[:, None]
img[:] = (np.array([0.75, 0.82, 0.9])[None, :] * (1 - sky) + np.array([0.25, 0.4, 0.75])[None, :] * sky)[:, None, :]
below = el < 0
img[below] = np.array([0.2, 0.3, 0.25])
im = Image.fromarray((img * 255).astype(np.uint8))
d = ImageDraw.Draw(im)
font = ImageFont.truetype(r'C:\Windows\Fonts\arialbd.ttf', 34)
small = ImageFont.truetype(r'C:\Windows\Fonts\arial.ttf', 22)
row = lambda e: (90 - e) / 180 * H
col = lambda a: (a + 180) / 360 * W
for e in range(-30, 61, 3):
    y = row(e)
    d.line([(0, y), (W, y)], fill=(255, 0, 0) if e == 0 else (255, 255, 255), width=5 if e == 0 else 1)
    for a in range(-180, 180, 45):
        d.text((col(a) + 8, y - 26), '%+d' % e, fill=(255, 255, 0), font=small)
for a in range(-180, 180, 15):
    x = col(a)
    d.line([(x, 0), (x, H)], fill=(255, 255, 255), width=3 if a % 90 == 0 else 1)
    name = {0: 'N +z', 90: 'E +x', -90: 'W -x', -180: 'S -z'}.get(a, '')
    for e in (20, -12, 45):
        d.text((x + 6, row(e)), '%d %s' % (a, name), fill=(255, 255, 255), font=font)
os.makedirs(os.path.join(HERE, 'out', 'sky'), exist_ok=True)
im.save(os.path.join(HERE, 'out', 'sky', 'cal.png'))
print('ok')
