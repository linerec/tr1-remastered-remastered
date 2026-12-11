"""Overlay room numbers/outlines on a Blender top view. usage: label.py <game> <file> <png> <mnx> <mny> <mxx> <mxy>"""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import read_level, GAME
from PIL import Image, ImageDraw
g, f, png = sys.argv[1:4]
mnx, mny, mxx, mxy = map(float, sys.argv[4:8])
L = read_level(os.path.join(GAME, g, 'DATA', f))
im = Image.open(png).convert('RGB'); dr = ImageDraw.Draw(im)
size = max(mxx - mnx, mxy - mny); res = im.size[0] * size / (mxx - mnx)
P = lambda X, Y: ((X - mnx) / size * res, (mxy - Y) / size * res)
for ri, r in enumerate(L.rooms):
    x0, y0 = P(r.x / 1024, (r.z / 1024) + r.nz); x1, y1 = P(r.x / 1024 + r.nx, r.z / 1024)
    dr.rectangle([x0, y0, x1, y1], outline=(255, 255, 255) if r.alt == -1 else (255, 90, 90))
    dr.text((x0 + 3, y0 + 2), str(ri), fill=(255, 255, 0))
im.save(png.replace('.png', '_lab.png'))
