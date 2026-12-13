"""Offline proof of the built NPC poses and routes. Usage: python -I npcpreview.py OUTPUT_DIR.

Reads the actual PHD frames and meshes, with classic textures. Pew cutaways expose the feet and knees;
the congregation view keeps the full panels. This cannot verify the game's HD skinning or quest runtime.
"""
import math
import os
from pathlib import Path
import struct
import sys

import numpy as np
from PIL import Image, ImageDraw

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import church
import interior
from npcanim import frame_at, posed, rotation, SEAT_BASES, SEAT_HEIGHTS
from objimport import AnimSet
from people import SEATED, VICAR, WALKERS, WALK_ANIMS, floor_at, furniture
from trlev import read_level

HERE = Path(__file__).resolve().parent


class Preview:
    def __init__(self, L):
        self.L, self.S = L, AnimSet(L)
        self.palette = np.minimum(np.frombuffer(L.palette, np.uint8).reshape(256, 3).astype(int) * 4, 255)
        self.tiles = [np.frombuffer(t, np.uint8).reshape(256, 256) for t in L.tiles8]

    def model(self, oid, idle, position=(0, 0, 0), yaw=0, key=0):
        m = next(m for m in self.S.movs if m[0] == oid)
        off, ang = frame_at(self.S, m, idle, key)
        out, R = [], rotation((0, yaw, 0))
        for V, faces in posed(self.L, self.S, m, off, ang):
            for kind, ids, tex in faces:
                if kind[0] == 't':
                    _, tile, uv = self.L.objtex[tex & 0x7fff]
                    material = (tile & 0x7fff, np.array([[p[1], p[3]] for p in uv[:len(ids)]]))
                else:
                    material = tuple(self.palette[tex & 255])
                out.append((V[ids] @ R.T + position, material))
        return out

    def render(self, polys, yaw, tilt=0, size=(440, 440), span=None):
        w, h = size
        R = rotation((tilt, yaw, 0))
        transformed = [(P @ R, mat) for P, mat in polys]
        V = np.concatenate([P for P, _ in transformed])
        lo, hi = V.min(0), V.max(0)
        scale = min((w - 36) / (hi[0] - lo[0]), (h - 50) / (hi[1] - lo[1]))
        if span:
            scale = min((w - 36) / span[0], (h - 50) / span[1])
        centre = (hi + lo) / 2
        im = np.full((h, w, 3), (231, 233, 229), np.uint8)
        depth = np.full((h, w), -1e20)
        for P, material in transformed:
            screen = (P[:, :2] - centre[:2]) * scale + [w / 2, h / 2 + 10]
            for tri in ((0, 1, 2), (0, 2, 3)) if len(P) == 4 else ((0, 1, 2),):
                ix = list(tri)
                xs, ys, zs = screen[ix, 0], screen[ix, 1], P[ix, 2]
                x0, x1 = max(0, int(xs.min())), min(w - 1, math.ceil(xs.max()))
                y0, y1 = max(0, int(ys.min())), min(h - 1, math.ceil(ys.max()))
                if x0 > x1 or y0 > y1:
                    continue
                det = (ys[1] - ys[2]) * (xs[0] - xs[2]) + (xs[2] - xs[1]) * (ys[0] - ys[2])
                if abs(det) < 1e-6:
                    continue
                xx, yy = np.meshgrid(np.arange(x0, x1 + 1) + .5, np.arange(y0, y1 + 1) + .5)
                a = ((ys[1] - ys[2]) * (xx - xs[2]) + (xs[2] - xs[1]) * (yy - ys[2])) / det
                b = ((ys[2] - ys[0]) * (xx - xs[2]) + (xs[0] - xs[2]) * (yy - ys[2])) / det
                c = 1 - a - b
                zz = a * zs[0] + b * zs[1] + c * zs[2]
                sub = depth[y0:y1 + 1, x0:x1 + 1]
                mask = (a >= 0) & (b >= 0) & (c >= 0) & (zz > sub)
                if len(material) == 2:
                    tile, uv = material
                    u = a * uv[ix[0], 0] + b * uv[ix[1], 0] + c * uv[ix[2], 0]
                    v = a * uv[ix[0], 1] + b * uv[ix[1], 1] + c * uv[ix[2], 1]
                    pix = self.tiles[tile][np.clip(v.astype(int), 0, 255), np.clip(u.astype(int), 0, 255)]
                    mask &= pix != 0
                    colour = self.palette[pix]
                else:
                    colour = np.broadcast_to(np.array(material), (*zz.shape, 3))
                im[y0:y1 + 1, x0:x1 + 1][mask] = colour[mask]
                sub[mask] = zz[mask]
        return Image.fromarray(im)


def decor(room, cutaway=False):
    out = []
    colours = {'oak': (139, 101, 65), 'panel': (100, 69, 44), 'linen': (224, 215, 190),
               'gold': (177, 146, 70), 'stone_base': (131, 133, 128)}
    for mat, pts, normal, tint, glow in room.quads:
        key = mat[1] if isinstance(mat, tuple) else mat
        if cutaway and key == 'panel':
            continue
        col = np.array(colours.get(key, (151, 144, 126)))
        light = .78 + .22 * abs(np.dot(normal, np.array([.3, -.8, .5])))
        out.append((np.array(pts), tuple(np.minimum(col * light, 255).astype(int))))
    return out


def pew():
    r = interior.Room('preview', 0, 0, 2, 1, -2048, 0)
    church.box_pew(r, 0, 1, 0)
    return r


def seated_sheets(P, out):
    # World +x faces the altar; put the model at the same offset inside its real box pew.
    bench = decor(pew(), cutaway=True)
    # Remove the next seat's back as well, so the front view can show the hands and knees.
    bench = [(V, m) for V, m in bench if V[:, 0].max() < 1024]
    bench.append((np.array([[0, church.F0, 0], [1024, church.F0, 0],
                            [1024, church.F0, 1024], [0, church.F0, 1024]]), (181, 179, 167)))
    for oid, base in SEAT_BASES.items():
        sheet = Image.new('RGB', (1320, 1380), '#e7e9e5')
        d = ImageDraw.Draw(sheet)
        for row, title in enumerate(('Upright', 'Quiet reading', 'Head bowed in prayer')):
            cushion = interior.Room('pad', 0, 0, 2, 1, -2048, 0)
            if SEAT_HEIGHTS[oid] > 227:
                church.seat_pad(cushion, .22 * 1024, .5 * 1024, SEAT_HEIGHTS[oid])
            polys = bench + decor(cushion) + P.model(oid, base + row * 2, (.22 * 1024, church.F0, .5 * 1024), 90)
            for col, (view, yaw) in enumerate((('Front', 90), ('Side', 0), ('Three-quarter', 45))):
                pic = P.render(polys, yaw, size=(440, 420))
                sheet.paste(pic, (col * 440, row * 460 + 32))
                d.text((col * 440 + 16, row * 460 + 12), f'{title} - {view} - object {oid}, idle {base + row * 2}', fill='#263b43')
        d.text((16, 1360), 'Actual built classic meshes and frames. Outer pew panels removed to expose seat, knees and floor.', fill='#263b43')
        sheet.save(out / f'seated_{oid}_variants.png')


def congregation(P, out):
    B = interior.Builder(None, None, lambda *a: None)
    church.build(B, 86)
    r = B.rooms['NV']
    # A roofless view of the seating, reading desk and altar end.
    polys = [(V, mat) for V, mat in decor(r) if V[:, 1].min() >= church.F0 - 1600]
    floor = np.array([[116*1024, church.F0, 80*1024], [124*1024, church.F0, 80*1024],
                      [124*1024, church.F0, 85*1024], [116*1024, church.F0, 85*1024]])
    polys.append((floor, (181, 179, 167)))
    for name, oid, x, z, idle in SEATED + [VICAR]:
        polys += P.model(oid, idle, (x*1024, church.F0, z*1024), -90 if name == 'vicar' else 90)
    pic = P.render(polys, 55, 30, size=(1600, 900))
    ImageDraw.Draw(pic).text((24, 20), 'Ten parishioners face east toward the altar; vicar faces west at the reading desk. Full pew panels.', fill='#263b43')
    pic.save(out / 'congregation.png')
    # Inspect the unarmed monk and open desk from three directions.
    desk = [(V, mat) for V, mat in decor(r) if 123*1024 < V[:, 0].min() and V[:, 0].max() < 124*1024
            and 81*1024 < V[:, 2].min() and V[:, 2].max() < 82*1024 and V[:, 1].min() > church.F0-800]
    _, oid, x, z, idle = VICAR
    desk += P.model(oid, idle, (x*1024, church.F0, z*1024), -90)
    sheet = Image.new('RGB', (1500, 650), '#e7e9e5')
    d = ImageDraw.Draw(sheet)
    for k, yaw in enumerate((-90, 0, -45)):
        sheet.paste(P.render(desk, yaw, size=(500, 610)), (k*500, 36))
        d.text((k*500+18, 16), f'Vicar: object {oid}, idle {idle}; folded empty hands', fill='#263b43')
    sheet.save(out / 'vicar.png')


def walk_cycles(P, out):
    sheet = Image.new('RGB', (1200, 390*len(WALK_ANIMS)), '#e7e9e5')
    d = ImageDraw.Draw(sheet)
    for row, (oid, (_, loop, _, _, speed)) in enumerate(WALK_ANIMS.items()):
        m = next(m for m in P.S.movs if m[0] == oid)
        a = P.S.anims[m[5]+loop]
        for col in range(4):
            key = int((a[7] - a[6]) * col / 4 / a[1])
            pic = P.render(P.model(oid, loop, key=key), 90, size=(300, 350))
            sheet.paste(pic, (col * 300, row * 390 + 30))
            d.text((col * 300 + 12, row * 390 + 10), f'Object {oid}: walk {loop}, tick {key * a[1]}, speed {speed}', fill='#263b43')
    sheet.save(out / 'walk_cycles.png')


def plans(L, out):
    for title, rect, names in (
            ('town', (8, 23, 27, 53), ('villager', 'market_walker', 'lane_walker')),
            ('estate', (71, 35, 85, 43), ('gardener',)),
            ('churchyard', (111, 76, 122, 81), ('sexton',)),
            ('coast', (132, 81, 142, 87), ('coast_walker',))):
        x0,z0,x1,z1 = rect
        sc = min(34, 840/(z1-z0))
        w,h = math.ceil((x1-x0)*sc+100), math.ceil((z1-z0)*sc+100)
        im = Image.new('RGB', (max(w, 560),h), '#e7e9e5'); d=ImageDraw.Draw(im)
        def p(x,z): return (50+(x-x0)*sc,50+(z1-z)*sc)
        wanted = [v for v in WALKERS if v[0] in names]
        y = wanted[0][2]
        for x in range(x0,x1):
            for z in range(z0,z1):
                try:
                    ri,fl=floor_at(L,(x+.5)*1024,(z+.5)*1024,y,tolerance=2048)
                    col=(190,201,180)
                except AssertionError:
                    col=(73,85,90)
                d.rectangle((*p(x,z+1),*p(x+1,z)), fill=col, outline='#87958c')
        for what,xa,za,xb,zb in furniture():
            if xa<x1 and xb>x0 and za<z1 and zb>z0:
                d.rectangle((*p(xa,zb),*p(xb,za)),fill='#8e6450')
        for k,(name,oid,yy,route) in enumerate(wanted):
            col=('#b93c40','#167fb1','#6a40a0')[k%3]
            pts=[p(*r[:2]) for r in route]
            d.line(pts,fill=col,width=5)
            for px,py in pts: d.ellipse((px-5,py-5,px+5,py+5),fill=col)
            d.text((pts[0][0]+8,pts[0][1]-14),name,fill=col)
        for x in range(x0,x1+1,2): d.text((p(x,z1)[0]-4,33),str(x),fill='#263b43')
        for z in range(z0,z1+1,2): d.text((24,p(x0,z)[1]-5),str(z),fill='#263b43')
        d.text((18,12),f'{title}: x east, z north; routes go out and back',fill='#263b43')
        d.text((18,h-32),'Green: floor near route height. Brown: furniture / standing NPCs.',fill='#263b43')
        im.save(out/f'routes_{title}.png')


def models(P, out):
    """Every human object used by the quest, plus Lara; keep the native quest idle pose."""
    from itemcheck import sections
    entries = {0: ('Lara', 0)}
    for n in sections(HERE/'quests'/'home.quest', 'npc').values():
        oid = int(n['object'][0])
        if oid not in entries:
            entries[oid] = (n['name'][0], max(0, int(n.get('idle', ['0'])[0])))
    sheet = Image.new('RGB', (1500, math.ceil(len(entries)/6)*330), '#e7e9e5')
    d = ImageDraw.Draw(sheet)
    for i, (oid, (name, idle)) in enumerate(sorted(entries.items())):
        x, y = i%6*250, i//6*330
        pic = P.render(P.model(oid, idle), 0, size=(250, 290))
        sheet.paste(pic, (x, y+34))
        d.text((x+12,y+8), f'{oid}: {name}', fill='#263b43')
        d.text((x+12,y+22), f'native idle {idle}', fill='#263b43')
    sheet.save(out/'models.png')
    print('Human contact sheet:', len(entries), 'objects')


def main():
    out = Path(sys.argv[1]) if len(sys.argv)>1 else HERE/'out'/'npc'
    out.mkdir(parents=True, exist_ok=True)
    L=read_level(str(HERE/'build'/'GYM.PHD'))
    P=Preview(L)
    if '--models' in sys.argv:
        models(P,out)
        return
    seated_sheets(P,out)
    congregation(P,out)
    walk_cycles(P,out)
    plans(L,out)
    print('NPC proof pictures:',out)


if __name__ == '__main__':
    main()
