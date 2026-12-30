"""run.py room_proof OLD NEW FOLDER. Paired measured sections from the two split files, in metres."""
import math
import sys
from pathlib import Path

import numpy as np
from numba import njit
from PIL import Image, ImageDraw, ImageFont

import deep_split
import lotsof
import rooms
from fit_rooms import span
from room_sweep import scene

W, H = 672, 400


def views(house):
    side = -1 if house[b'kitchen']['door'] > 0 else 1
    return [
        ('sovereign', 'Circle stair and head landing', (9.375, 1.71, -10.25), (.13, .13, 1), 6.35, 1.29),
        ('kitchen', 'Linen cupboard on the return', (side*(house[b'kitchen']['w']/2-.03), 3.66, -4.465), (-side, .12, .18), 3.43, 1.1),
        ('ku_spiral', 'Head of the spiral stair', (0, 9.68, -.60), (0, .12, -1), 4.8, 1.41),
        ('ku_h0', 'Behind the ticket grille', (-3.25, 1.24, -6.65), (0, .18, 1), 4.65, 1.13),
        ('ku_p0', 'Stair door from the platform', (1.72, 1.17, -2.1), (0, .07, -1), 4.4, 1.7),
        ('ku_p1', 'Tunnel collar and signals', (13.44, 1.58, -12.22), (-1, .065, .12), 8.55, 3.5),
        ('ku_p1', 'The fire buckets', (3.39, .295, -6.41), (0, .18, -1), 1.38, .71),
        ('sjomannskirke', 'Books and shelf brackets', (2.58, .37, -4.48), (-.4, .24, 1), 1.86, .52),
        ('crossed_keys', 'Bottle rail and shelf', (5.05, .31, -9.42), (-1, .175, .25), 1.22, .26),
        ('old_dock', 'Lower shelf of the cooler', (-2.329, .32, -4.74), (1, .16, .25), 1.24, .255),
        ('lucky_tide', 'Prizes on the crane tray', (3.13, .949, -3.43), (.09, .12, 1), 1.33, .385),
        ('lucky_tide', 'Bracket under the change tub', (-2.93, .718, -5.37), (1, .13, .15), .63, .23),
        ('police_desk', 'Umbrellas in the stand', (3.85, .61, -1.07), (-.19, .11, -1), 2.21, .12),
        ('tollivers', 'Balls in the basket', (-1.18, .24, -1.70), (.1, .27, 1), .93, .131),
        ('penningtons', 'Mixer at floor level', (-2.02, .23, -5.64), (1, .08, .15), 1.28, .73),
        ('grand_hotel', 'Lemon cake on the trolley', (5.602, .858, -10.353), (1, .16, .10), .57, .223),
        ('arch_pianos', 'Brick vault  /  UV grid', (2.89, 6.569, -6.288), (-.72, -.70, 0), 1.6, .6),
        ('ku_car', 'Seat edge  /  UV grid', (-.692, .966, -5.139), (0, .29, 1), .71, .33),
        ('kd_ride', 'Car upholstery  /  UV grid', (-1.059, .878, -.619), (0, .32, -1), .71, .33),
        ('sovereign', 'Covings at the ceiling  /  open seam', (10.4, 6.656, -18.8), (-1, -.08, .12), 1.8, 1.05),
    ]


def load(src):
    _, sec = deep_split.read(src/'rooms.trr')
    _, deep = deep_split.read(src/'deep.trr')
    return (np.frombuffer(sec['PLAN'][1], rooms.PLAN), np.frombuffer(sec['DRAW'][1], rooms.DRAW),
            np.frombuffer(sec['MODL'][1], rooms.MODEL), np.frombuffer(sec['COPY'][1], rooms.COPY), (sec, deep))


def extract(name, data):
    plan, draw, model, copies, both = data
    i = plan['name'].tolist().index(name.encode())
    p = plan[i]
    sec = both[p['pad']]
    v = np.frombuffer(sec['VERT'][1], rooms.VERTEX)
    index = np.frombuffer(sec['INDX'][1], '<u4')
    _, direct, t, slots, bounds, names, ends = scene(i, (p, draw, model, copies), (v, index))
    parts = [direct]
    for j in slots:
        r = model[copies[j]['model']]
        parts.append((index[span(r['first'], r['count'])]+r['base']).reshape(-1, 3))
    f = v[np.concatenate(parts)]
    for j, slot in enumerate(slots):
        block = f[ends[j+1]:ends[j+2]]
        tint = int(copies[slot]['tint'])
        if tint:
            block['c'][block['m'] & 2048 != 0] = [tint & 255, (tint >> 8) & 255, (tint >> 16) & 255, 255]
    return t, f


@njit(cache=True)
def raster(t, near, colour, uv, grid, far):
    h, w = H*2, W*2
    img = np.empty((h, w, 3), np.uint8)
    img[:, :, 0] = 33
    img[:, :, 1] = 44
    img[:, :, 2] = 54
    depth = np.full((h, w), -1.e6)
    for j, tri in enumerate(t):
        a, b, c = tri
        x, y, z = a
        u, v, s = b-a
        r, l, q = c-a
        det = u*l-v*r
        if abs(det) < .005:
            continue
        for iy in range(max(0, int(min(y, b[1], c[1]))), min(h, int(max(y, b[1], c[1]))+1)):
            for ix in range(max(0, int(min(x, b[0], c[0]))), min(w, int(max(x, b[0], c[0]))+1)):
                f = ((ix-x)*l-(iy-y)*r)/det
                g = ((iy-y)*u-(ix-x)*v)/det
                if f < 0 or g < 0 or f+g > 1:
                    continue
                d = z+s*f+q*g
                if d > near or d < far or d <= depth[iy, ix]:
                    continue
                depth[iy, ix] = d
                if grid[j]:
                    m = 0
                    for k in range(2):
                        m += math.floor((uv[j, 0, k]*(1-f-g)+uv[j, 1, k]*f+uv[j, 2, k]*g)*15)
                    for k in range(3):
                        img[iy, ix, k] = (195, 162, 91)[k] if m%2 else (57, 104, 119)[k]
                else:
                    for k in range(3):
                        img[iy, ix, k] = colour[j, k]
    for y in range(10, h-10):
        for x in range(10, w-10):
            d = depth[y, x]
            if d < far:
                continue
            light = 1.
            for j in (2, 9):
                for i, k in ((j, 0), (-j, 0), (0, j), (0, -j)):
                    delta = depth[y+i, x+k]-d
                    if delta > j*1.2 or (j == 2 and delta < -7):
                        light *= .79 if j == 2 else .925
            for k in range(3):
                img[y, x, k] = int(img[y, x, k]*light)
    return img


def unit(v):
    return v/np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1.e-9)


def project(geo, spec):
    t, face = geo
    name, title, target, eye, width, near = spec
    z = unit(np.array(eye, 'f4'))
    x = unit(np.cross([0, 1, 0], z))
    y = np.cross(z, x)
    q = (t-np.array(target, 'f4'))@np.array([x, -y, z], 'f4').T
    ratio = W*2/width
    q *= ratio
    q += np.array([W, H, 0])
    lo, hi = q.min(1), q.max(1)
    m = face['m'][:, 0] & 1023
    keep = (lo[:, 0] < W*2) & (hi[:, 0] > 0) & (lo[:, 1] < H*2) & (hi[:, 1] > 0)
    keep &= (lo[:, 2] <= near*ratio) & (hi[:, 2] > -W*1.8) & (m != 4)
    if name == 'penningtons':
        keep &= (np.abs(t[:, :, 1]) > .015).any(1)
    q, face, m, t = q[keep], face[keep], m[keep], t[keep]
    n = unit(np.cross(t[:, 1]-t[:, 0], t[:, 2]-t[:, 0]))
    n *= np.where(n@z < 0, -1, 1)[:, None]
    lit = .53+.54*np.maximum(0, n@unit(z*.57-x*.5+y*.69))
    c = face['c'][:, 0, :3].astype('f4')
    c[m >= 256] *= [.73, .77, .78]
    c[np.isin(m, [23, 24, 70, 71])] *= [1., .81, .64]
    c[m == 66] *= [1, .85, .59]
    c[m == 49] *= [.81, .91, 1.]
    rgb = np.clip((c+9)*lit[:, None], 0, 255).astype('u1')
    grid = (m >= 512) & ('UV grid' in title)
    im = raster(q, near*ratio, rgb, face['uv'].astype('f4'), grid, -W*1.8)
    return Image.fromarray(im).resize((W, H), Image.Resampling.LANCZOS)


def label(draw, x, y, text, size=18, colour='#f0efe9', heavy=False):
    font = ImageFont.truetype('C:/Windows/Fonts/'+('segoeuib' if heavy else 'segoeui')+'.ttf', size)
    draw.text((x, y), text, font=font, fill=colour)


def main(old, new, out):
    out.mkdir(parents=True, exist_ok=True)
    rows = views({r['name']: r for r in lotsof.Town(old/'city.trc').get(b'ROOM', rooms.ROW)})
    data = load(old), load(new)
    for j in range(0, len(rows), 3):
        batch = rows[j:j+3]
        sheet = Image.new('RGB', (W*2+80, 114+len(batch)*(H+74)), '#12202b')
        d = ImageDraw.Draw(sheet)
        label(d, 26, 14, 'ROOMS     /     MEASURED SECTIONS', 20, '#d8b178', True)
        label(d, 26, 52, '01    Source', 20)
        label(d, 54+W, 52, '02    Refit', 20)
        label(d, W*2-170, 17, 'GEOMETRY ONLY      /      %02d' % (1+j//3), 15, '#a6bbc6')
        for k, spec in enumerate(batch):
            name, title, target, eye, width, near = spec
            y = 87+k*(H+74)
            d.line((26, y, W*2+53, y), fill='#48606e')
            label(d, 26, y+9, '%02d    %s' % (j+k+1, title), 20, heavy=True)
            label(d, 54+W, y+10, name+'     /     '+('%.2f m across' % width), 18, '#b3cbd5')
            for s in range(2):
                pic = project(extract(name, data[s]), spec)
                sheet.paste(pic, (26+(W+28)*s, y+47))
        path = out/('pair_%02d.png' % (1+j//3))
        sheet.save(path)
        print(path, flush=True)


if __name__ == '__main__':
    main(*map(Path, sys.argv[1:]))
