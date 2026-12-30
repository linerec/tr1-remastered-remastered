"""The signalman's five drawings, one on every leaf of his log, taken from the rooms as they are built.
run.py stage_sketch PAIR/rooms.trr OUTDIR [N ...]     kt_sketchN.png, ink on nothing, 560 x 252
Each is a cut through the next section, looked at from one side. The outlines are those of the real walls and iron;
what is true no longer (the bridge that has fallen, the ladder that is gone) is drawn in by name below."""
from pathlib import Path
import math
import sys

import numba
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

import deep_split
import rooms

W, H, S = 560, 252, 4
PEN = (48, 48, 53)
# room, side looked along, how far in the near wall is cut away, what must be in the picture (across, up) or None,
# things that are no longer so (polylines in metres across and up), words (text, across, up), smallest thing drawn
VIEWS = {
    1: dict(name='kc_shed', side='-z', cut=13.2, frame=(-32, -2, 32, 17.2)),
    2: dict(name='kc_storm', side='-z', cut=9.2, frame=(-30.5, -10.4, 30.5, 22)),
    3: dict(name='kc_clerk', side='-z', cut=7.5, frame=(-14.8, -1.2, 14.8, 4.4), least=.3),
    4: dict(name='kc_lock', side='-z', cut=8.5, frame=(-21, -.6, 21, 14.6)),
    5: dict(name='kc_throat', side='-z', cut=9.5, frame=(-32, -1.2, 30.5, 10.2), least=.5)}


@numba.njit(cache=True)
def fill(p, tri, tag, w, h, depth, normal, who):
    for t in range(len(tri)):
        a, b, c = p[tri[t, 0]], p[tri[t, 1]], p[tri[t, 2]]
        area = (b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0])
        if abs(area) < 1e-9:
            continue
        n = np.array([(b[1]-a[1])*(c[2]-a[2])-(b[2]-a[2])*(c[1]-a[1]), (b[2]-a[2])*(c[0]-a[0])-(b[0]-a[0])*(c[2]-a[2]), area])
        n /= math.sqrt(n[0]**2+n[1]**2+n[2]**2)
        x0, x1 = max(0, math.floor(min(a[0], b[0], c[0]))), min(w-1, math.ceil(max(a[0], b[0], c[0])))
        y0, y1 = max(0, math.floor(min(a[1], b[1], c[1]))), min(h-1, math.ceil(max(a[1], b[1], c[1])))
        for y in range(y0, y1+1):
            for x in range(x0, x1+1):
                u = ((x-a[0])*(c[1]-a[1])-(y-a[1])*(c[0]-a[0]))/area
                v = ((b[0]-a[0])*(y-a[1])-(b[1]-a[1])*(x-a[0]))/area
                if u < 0 or v < 0 or u+v > 1:
                    continue
                z = a[2]+u*(b[2]-a[2])+v*(c[2]-a[2])
                if 0 < z < depth[y, x]:
                    depth[y, x] = z
                    normal[y, x] = n
                    who[y, x] = tag[t]


def corners_of(sec, name, least):
    """Every triangle of a room in its own metres: walls, and copies of at least that radius."""
    plan = np.frombuffer(sec['PLAN'][1], rooms.PLAN)
    model, copies = np.frombuffer(sec['MODL'][1], rooms.MODEL), np.frombuffer(sec['COPY'][1], rooms.COPY)
    vert, index = np.frombuffer(sec['VERT'][1], rooms.VERTEX), np.frombuffer(sec['INDX'][1], '<u4')
    i = [q.decode() for q in plan['name']].index(name)
    some = []

    def take(first, count, base):
        t = index[first:first+count].astype(np.int64)+base
        return vert['p'][t]/1000.
    for d in np.frombuffer(sec['DRAW'][1], rooms.DRAW):
        if d['room'] == i:
            some.append(take(d['first'], d['count'], d['base']))
    for c in copies[copies['room'] == i]:
        m = model[c['model']]
        if m['r']*c['scale'] < least:
            continue
        p = take(m['first'], m['count'], m['base'])*c['scale']
        q, w = c['q'][:3].astype(float), float(c['q'][3])
        p = p+2*np.cross(q, np.cross(q, p)+w*p)
        some.append(p+c['p'])
    return some, plan[i]


def ink(name, side, cut, frame, gone=(), words=(), least=.7, seed=0):
    some, plan = corners_of(SEC, name, least)
    across, along = {'z': (0, 2), 'x': (2, 0), 'y': (0, 1)}[side[-1]]
    way = -1 if side[0] == '-' else 1
    up = 2 if side[-1] == 'y' else 1
    p = np.concatenate(some)
    if up == 2:                                              # a plan: from above, the way in at the foot of the sheet
        p = p*(1, 1, -1)
    tag = np.concatenate([np.full(len(q)//3, k, np.int32) for k, q in enumerate(some)])
    x0, y0, x1, y1 = frame or (p[:, across].min(), p[:, up].min(), p[:, across].max(), p[:, up].max())
    k = min((W-26)*S/(x1-x0), (H-22)*S/(y1-y0))
    mx, my = (W*S-k*(x1-x0))/2, (H*S-k*(y1-y0))/2
    turn = 1 if side in ('-z', 'x', '-y') else -1            # a room's x, y, z are right-handed
    at = lambda x, y: ((mx+k*(x-x0) if turn > 0 else W*S-mx-k*(x-x0)), H*S-my-k*(y-y0))
    q = np.stack([*at(p[:, across], p[:, up]), (p[:, along]*way-cut)], 1)
    shape = H*S, W*S
    depth, normal, who = np.full(shape, 1e9), np.zeros((*shape, 3)), np.full(shape, -1, np.int32)
    fill(q, np.arange(len(q)).reshape(-1, 3), tag, W*S, H*S, depth, normal, who)
    far = np.where(depth > 1e8, 200., depth)
    heavy, light = np.zeros(shape, bool), np.zeros(shape, bool)
    for a in (0, 1):
        jump = np.abs(np.diff(far, axis=a, append=np.take(far, [-1], a)))
        fold = 1-(normal*np.roll(normal, -1, a)).sum(-1)
        heavy |= jump > .55
        light |= (fold > .25) & (jump <= .55) & (far < 199)
    g = np.random.default_rng(700+seed)

    def cloud(step):
        n = g.normal(0, 1, (shape[0]//step+3, shape[1]//step+3)).astype(np.float32)
        n = Image.fromarray(n).resize((shape[1]+2*step, shape[0]+2*step), Image.BICUBIC)
        return np.asarray(n)[step:step+shape[0], step:step+shape[1]]
    thick = lambda m, r: np.asarray(Image.fromarray((m*255).astype(np.uint8)).filter(ImageFilter.MaxFilter(r)), float)/255
    pen = np.maximum(thick(heavy, 7), .55*thick(light, 3))
    # He shades what lies deep with slanting strokes, never quite parallel.
    y, x = np.mgrid[:shape[0], :shape[1]]
    slant = (x+y*.82+9*cloud(150)) % 31
    deep = (far > np.percentile(far[far < 199], 74)) & (far < 199)
    solid = far > 199
    pen = np.maximum(pen, .34*(slant < 3)*deep)
    pen = np.maximum(pen, .27*((x-y*.6+7*cloud(170)) % 43 < 3)*solid)
    im = Image.fromarray((np.clip(pen, 0, 1)*255).astype(np.uint8))
    d = ImageDraw.Draw(im)
    for line in gone:
        pts = [at(*q) for q in line]
        far_ = [pts[0]]
        for a, b in zip(pts, pts[1:]):                       # no ruler
            n = max(2, int(math.dist(a, b)/60))
            far_ += [(a[0]+(b[0]-a[0])*j/n+g.normal(0, 2.4), a[1]+(b[1]-a[1])*j/n+g.normal(0, 2.4)) for j in range(1, n+1)]
        d.line(far_, 255, 9, joint='curve')
    from room_paint import font
    for text, u, v in words:
        f = font('hand', 19*S)
        d.text(at(u, v), text, 255, font=f, anchor='mm', stroke_width=1)
    a = np.asarray(im, float)/255
    # The nib wanders and runs dry.
    dx, dy = 3.1*cloud(60)+1.1*cloud(17), 3.1*cloud(60)+1.1*cloud(17)
    a = a[np.clip(y+dy, 0, shape[0]-1).astype(int), np.clip(x+dx, 0, shape[1]-1).astype(int)]
    a *= np.clip(.86+.2*cloud(41), .35, 1)
    edge = np.minimum.reduce([x, y, shape[1]-1-x, shape[0]-1-y])
    a *= np.clip(edge/(9*S), 0, 1)
    alpha = Image.fromarray((np.clip(a, 0, 1)*255).astype(np.uint8)).resize((W, H), Image.LANCZOS)
    out = Image.new('RGBA', (W, H), PEN+(0,))
    out.putalpha(alpha)
    return out


if __name__ == '__main__':
    _, SEC = deep_split.read(sys.argv[1])
    dst = Path(sys.argv[2])
    dst.mkdir(parents=True, exist_ok=True)
    for n in map(int, sys.argv[3:] or VIEWS):
        ink(**VIEWS[n], seed=n).save(dst/f'kt_sketch{n}.png')
        print('kt_sketch', n, VIEWS[n]['name'], flush=True)
