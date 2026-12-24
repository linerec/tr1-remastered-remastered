"""Watch what the traffic and the people did, from above.

    city_traffic_test CITY.trc record RUN.bin 10 8.4 215 270 6         writes a run down, every sixth step
    python -B -I run.py replay CITY.trc RUN.bin OUT.mp4 [u,v,half,title ...]
    python -B -I run.py replay CITY.trc RUN.bin OUT.png SECOND u,v,half

One tile for every place (its middle and half its width, in blocks). FFMPEG names the encoder if it is not on the path.
"""
import math
import os
import struct
import subprocess
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont

import lanes as LN
import medial
import walks as WK
from growth import SIZE
from traffic import File

S = 1024.
TILE = 640
CAR = np.dtype([('x', '<f4'), ('z', '<f4'), ('yaw', '<f4'), ('front', '<f4'), ('rear', '<f4'), ('half', '<f4'), ('speed', '<f4'), ('tint', '<u4'), ('id', '<u4'),
                ('kind', 'u1'), ('doing', 'u1'), ('lamps', 'u1'), ('blink', 'u1')])
MAN = np.dtype([('x', '<f4'), ('z', '<f4'), ('yaw', '<f4'), ('speed', '<f4'), ('look', '<u4'), ('doing', 'u1'), ('mood', 'u1'), ('extra', '<u2')])
# Away, Walk, Hurry, Run, Stand, WaitKerb, Queue, Sit, Lie, Lean, Talk, Browse, Call, Gape, Cower, Board
DOING = [(0, 0, 0), (40, 60, 120), (90, 40, 150), (230, 0, 0), (90, 90, 90), (240, 130, 0), (170, 0, 200), (0, 130, 40), (0, 160, 90), (0, 110, 170), (200, 60, 120), (130, 90, 0),
         (0, 150, 150), (255, 80, 80), (120, 0, 0), (255, 0, 255)]


def frames(path):
    raw = open(path, 'rb').read()
    at = 0
    while at+16 <= len(raw):
        t, hour, cars, men = struct.unpack_from('<ffII', raw, at)
        at += 16
        c = np.frombuffer(raw, CAR, cars, at)
        at += CAR.itemsize*cars
        m = np.frombuffer(raw, MAN, men, at)
        at += MAN.itemsize*men
        n, = struct.unpack_from('<I', raw, at)
        lit = np.frombuffer(raw, 'u1', 6*n, at+4).reshape(n, 6)
        at += 4+6*n
        yield t, hour, c, m, lit


class Tile:
    def __init__(self, f, u, v, half, title=''):
        self.f, self.x0, self.z0, self.k, self.title = f, u-half, v-half, TILE/(2*half), title
        k = self.k
        face = np.frombuffer(f.sec[b'SURF'], 'u1').reshape(4*SIZE, 4*SIZE)
        i = np.clip(((np.arange(TILE)+.5)/k+self.x0)*4, 0, 4*SIZE-1).astype(int)
        j = np.clip(((TILE-np.arange(TILE)-.5)/k+self.z0)*4, 0, 4*SIZE-1).astype(int)
        a = face[i][:, j].T
        pic = np.full((TILE, TILE, 3), (226, 220, 206), np.uint8)
        pic[(a & 7) == 3] = (176, 198, 150)
        pic[(a & 7) == 6] = (128, 164, 192)
        pic[(a & 8) > 0] = (118, 118, 124)
        im = Image.fromarray(pic)
        d = ImageDraw.Draw(im)
        prism = np.frombuffer(f.sec[b'PRSM'], np.dtype([('first', '<u4'), ('count', '<u4'), ('low', '<f4'), ('high', '<f4')]))
        ring = np.frombuffer(f.sec[b'RING'], '<f4').reshape(-1, 2)/S
        for q in prism:
            p = ring[q['first']:q['first']+q['count']]
            if self.seen(p):
                d.polygon([self.at(x) for x in p], fill=(196, 170, 154), outline=(150, 124, 108))
        for g, at in WK.standing(f.sec):
            if self.seen(at[None]):
                d.polygon([self.at(q) for q in g.exterior.coords], fill=(92, 104, 122), outline=(60, 66, 80))
        for x in f.TXNG:
            at, t = np.array([x['x'], x['z']])/S, np.array([x['dx'], x['dz']])
            n = np.array([-t[1], t[0]])
            if not self.seen(at[None]):
                continue
            a, b = at+n*x['left']/S, at-n*x['right']/S
            if x['kind'] == 1:
                m = max(3, int(np.linalg.norm(b-a)/.6))
                for i in range(m):
                    if i % 2 == 0:
                        p, q = a+(b-a)*i/m, a+(b-a)*(i+1)/m
                        d.polygon([self.at(p+t*.5), self.at(q+t*.5), self.at(q-t*.5), self.at(p-t*.5)], fill=(240, 240, 240))
            elif x['kind'] == 2:
                for s in (-.5, .5):
                    d.line([self.at(a+t*s), self.at(b+t*s)], fill=(220, 220, 220), width=1)
        self.lines = []
        for i, l in enumerate(f.TLAN):
            p = f.lane(i)
            if not self.seen(p) or l['kind'] != 0:
                continue
            if l['facing'] >= 0:
                q = f.lane(l['facing'])[::-1]
                r = LN.resample(p, 1.)
                near = np.array([q[np.linalg.norm(q-z, axis=1).argmin()] for z in r])
                mid = (r+LN.resample(near, .5)[np.linspace(0, len(LN.resample(near, .5))-1, len(r)).astype(int)])/2 if len(near) > 2 else r
                for a, b in zip(mid[:-1:2], mid[1::2]):
                    d.line([self.at(a), self.at(b)], fill=(200, 200, 200), width=1)
            nxt = f.into(i)
            if len(nxt) and not l['flags'] & 4:
                e = p[-1]-p[-2]
                e /= max(np.linalg.norm(e), 1e-6)
                n = np.array([-e[1], e[0]])*.75
                turn = f.TLAN[nxt[0]]
                self.lines.append((self.at(p[-1]+n), self.at(p[-1]-n), int(turn['joint']) if turn['control'] == 2 else -1, int(turn['stage'])))
        self.base = im
        try:
            self.font = ImageFont.truetype('arial.ttf', 17)
        except OSError:
            self.font = ImageFont.load_default()

    def at(self, p):
        return ((p[0]-self.x0)*self.k, TILE-(p[1]-self.z0)*self.k)

    def seen(self, p):
        w = TILE/self.k
        return p[:, 0].max() > self.x0 and p[:, 0].min() < self.x0+w and p[:, 1].max() > self.z0 and p[:, 1].min() < self.z0+w

    def draw(self, t, hour, cars, men, lit):
        im = self.base.copy()
        d = ImageDraw.Draw(im)
        for a, b, joint, stage in self.lines:
            col = (235, 235, 235) if joint < 0 else ((220, 30, 30), (255, 120, 0), (30, 190, 60), (255, 190, 0))[lit[joint][stage]] if stage < 5 else (235, 235, 235)
            d.line([a, b], fill=col, width=3)
        w = TILE/self.k
        for part in (men, cars):
            x, z = part['x']/S-self.x0, part['z']/S-self.z0
            part = part[(x > -3) & (x < w+3) & (z > -3) & (z < w+3)]
            if part.dtype == MAN:
                r = max(1.6, .13*self.k)
                for q in part:
                    x, y = self.at((q['x']/S, q['z']/S))
                    d.ellipse([x-r, y-r, x+r, y+r], fill=DOING[q['doing']])
                    d.line([(x, y), (x+math.sin(q['yaw'])*r*1.7, y-math.cos(q['yaw'])*r*1.7)], fill=(0, 0, 0))
                continue
            for q in part:
                at = np.array([q['x'], q['z']])/S
                h = np.array([math.sin(q['yaw']), math.cos(q['yaw'])])
                n = np.array([-h[1], h[0]])
                f, r, b = q['front']/S, q['rear']/S, q['half']/S
                tint = int(q['tint'])
                col = (tint & 255, tint >> 8 & 255, tint >> 16 & 255)
                box = [self.at(at+h*f*.92+n*b*.8), self.at(at+h*f*.92-n*b*.8), self.at(at+h*f*.7-n*b), self.at(at-h*r-n*b), self.at(at-h*r+n*b), self.at(at+h*f*.7+n*b)]
                d.polygon(box, fill=col, outline=(20, 20, 20))
                if q['kind'] != 6:
                    d.polygon([self.at(at+h*f*.42+n*b*.75), self.at(at+h*f*.42-n*b*.75), self.at(at+h*f*.16-n*b*.7), self.at(at+h*f*.16+n*b*.7)], fill=(60, 70, 84))
                else:
                    d.line([self.at(at+h*f*.9), self.at(at-h*r*.9)], fill=(230, 224, 190), width=2)
                e = max(1.2, .07*self.k)

                def lamp(p, c):
                    x, y = self.at(p)
                    d.ellipse([x-e, y-e, x+e, y+e], fill=c)
                if q['lamps'] & 4:
                    for s in (-1, 1):
                        lamp(at-h*r+n*b*s*.8, (255, 0, 0))
                for bit, s in ((1, 1), (2, -1)):
                    if q['lamps'] & bit and q['blink']:
                        lamp(at-h*r+n*b*s, (255, 170, 0))
                        lamp(at+h*f*.8+n*b*s, (255, 170, 0))
                if q['lamps'] & 8:
                    lamp(at-h*r, (255, 255, 255))
                if q['lamps'] & 32:
                    lamp(at, (0, 60, 255) if q['blink'] else (120, 160, 255))
        d.rectangle([0, 0, 330, 24], fill=(255, 255, 255))
        d.text((6, 2), f'{self.title}  {int(hour):02d}:{int(hour*60)%60:02d}  {int(t)//60}:{int(t)%60:02d}', fill=(0, 0, 0), font=self.font)
        return im


def main(city, run, out, *places):
    f = File(city)
    if out.endswith('.png'):
        second, places = float(places[0]), places[1:]
    tiles = []
    for p in places:
        u, v, half, *title = p.split(',')
        tiles.append(Tile(f, float(u), float(v), float(half), ' '.join(title)))
    cols = 1 if len(tiles) == 1 else 2
    rows = (len(tiles)+cols-1)//cols

    def sheet(frame):
        im = Image.new('RGB', (cols*TILE, rows*TILE))
        for i, t in enumerate(tiles):
            im.paste(t.draw(*frame), (i % cols*TILE, i//cols*TILE))
        return im
    if out.endswith('.png'):
        for frame in frames(run):
            if frame[0] >= second:
                sheet(frame).save(out)
                return
        raise SystemExit('the run is shorter than that')
    rate = os.environ.get('RATE', '20')
    enc = subprocess.Popen([os.environ.get('FFMPEG', 'ffmpeg'), '-loglevel', 'error', '-y', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', f'{cols*TILE}x{rows*TILE}', '-r', rate, '-i', '-',
                            '-c:v', 'libx264', '-pix_fmt', 'yuv420p', '-crf', '24', '-preset', 'veryfast', out], stdin=subprocess.PIPE)
    n = 0
    for frame in frames(run):
        enc.stdin.write(sheet(frame).tobytes())
        n += 1
    enc.stdin.close()
    if enc.wait():
        raise SystemExit('the encoder failed')
    print(n, 'frames')


if __name__ == '__main__':
    main(*sys.argv[1:])
