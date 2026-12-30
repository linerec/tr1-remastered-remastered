"""The hill's own pictures: seven ground tiles and fourteen cut-out plants, from photographs-like originals in art/hill.

hill_paint.py ORIGINALS   makes art/hill/*.webp out of the workshop's PNGs (once)
tiles(), plants()         what fit_m_look packs: (n, size, size, 4) bytes, first row = v 0; a tile's alpha is its relief, a plant's its outline."""
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage as nd

ART = Path(__file__).parent/'art'/'hill'
TILE, PLANT = 1024, 512
GROUNDS = 'turf', 'heather', 'rock', 'scree', 'needles', 'path', 'wall', 'face'
FACES = 'column', 'cope'                                        # for hill_stone.py only
# Sheets, their grids, what each cell is. A sprig of a tree enters its picture from the middle of the lower edge.
CELLS = {'plants': (2, 2, ('heather_june', 'heather_august', 'bracken', 'tussock')),
         'plants2': (2, 2, ('gorse', 'foxglove', 'bramble', 'nettles')),
         'plants3': (2, 2, ('bluebell', 'daffodil', 'primrose', 'anemone')),
         'plants4': (2, 2, ('buttercup', 'daisy', 'poppy', 'parsley')),
         'plants5': (2, 2, ('bracken_dead', 'fern', 'winter_grass', 'snowdrop')),
         'plants6': (2, 2, ('harebell', 'willowherb', 'toadstools', 'beech_dead')),
         'sprays': (3, 2, ('oak_a', 'oak_b', 'hazel', 'pine_a', 'pine_b', 'thorn'))}
YEAR = tuple(k for n in ('plants3', 'plants4', 'plants5', 'plants6') for k in CELLS[n][2])      # layers 15 on: what comes and goes with the seasons
PLANTS = tuple(k for c, r, names in CELLS.values() for k in names if k not in YEAR)+('grass',)+YEAR+('twigs_a', 'twigs_b')


def linear(c):
    return (np.asarray(c, 'f4')/255)**2.2


def bytes_(c):
    return np.rint(np.clip(c, 0, 1)**(1/2.2)*255).astype('u1')


def level(a):
    """Take out what is brighter on one side of the picture than on the other: it would show as a chequer from afar."""
    lum = a.mean(2)
    slow = nd.gaussian_filter(lum, a.shape[0]/7, mode='reflect')
    return a*(lum.mean()/np.maximum(slow, .01))[..., None]**.85


def quilt(a, size):
    """Wrap one axis (the second): the strip that is too much lies over the beginning along the cheapest seam."""
    over = a.shape[1]-size
    left, right = a[:, :over], a[:, size:]
    cost = ((left-right)**2).sum(2)
    cost = nd.uniform_filter(cost, 3)
    path = np.empty(len(a), int)
    # Down and round: the seam ends where it began, or the other axis shows it.
    best = None
    for start in np.argsort(cost[0, over//4:-over//4])[:3]+over//4:
        c = cost.copy()
        c[0] = c[-1] = 1e9
        c[0, start], c[-1, start] = 0, 0
        total = c[0]
        back = np.zeros(c.shape, int)
        for i in range(1, len(c)):
            t = np.stack([np.r_[1e9, total[:-1]], total, np.r_[total[1:], 1e9]])
            k = t.argmin(0)
            back[i] = k-1
            total = c[i]+t[k, np.arange(over)]
        if best is None or total[start] < best:
            best, j = total[start], start
            for i in range(len(c)-1, -1, -1):
                path[i] = j
                j = min(max(j+back[i, j], 0), over-1)
    x = np.arange(over)[None]
    keep = np.clip((x-path[:, None])/5+.5, 0, 1)[..., None]        # 0: the strip from the far end, 1: the beginning
    out = a[:, :size].copy()
    out[:, :over] = right*(1-keep)+left*keep
    return out


def seamless(path, size=TILE):
    a = linear(Image.open(path).convert('RGB'))
    a = level(a)
    n = min(a.shape[:2])
    a = a[:n, :n]
    a = quilt(a, size)
    a = quilt(a.swapaxes(0, 1), size).swapaxes(0, 1)
    return a


def relief(a, name):
    """How high each texel lies, 0..1: the eye takes dark for deep, and so does this, over several widths."""
    lum = np.sqrt(np.maximum(a@np.array([.2126, .7152, .0722], 'f4'), 0))
    g = lambda s: nd.gaussian_filter(lum, s, mode='wrap')
    h = (g(1.2)-g(14))*(1. if name in ('rock', 'wall') else .8)+(g(5)-g(60))*(1.4 if name in ('rock', 'wall') else .5)
    lo, hi = np.percentile(h, (1.5, 98.5))
    return np.clip((h-lo)/(hi-lo), 0, 1)


MAUVE = 'heather_august', 'foxglove', 'bluebell', 'harebell', 'willowherb', 'parsley', 'anemone', 'snowdrop', 'daisy'                            # flowers near the colour of the ground they were taken on


def cut(sheet, cols, rows, i, mauve=False):
    """One plant off the magenta: colour, outline; its foot in the middle of the lower edge."""
    im = np.asarray(sheet, 'f4')
    h, w = im.shape[0]//rows, im.shape[1]//cols
    a = im[i//cols*h:(i//cols+1)*h, i % cols*w:(i % cols+1)*w]
    r, g, b = a[..., 0], a[..., 1], a[..., 2]
    pink = np.maximum(np.minimum(r, b)-g, 0)                       # how much of the ground is in it: 255 is all ground, a leaf has none
    alpha = np.clip((250-pink)/(105 if mauve else 235), 0, 1)
    spill = pink.copy()
    if mauve:                                                      # inside a flower the colour is its own; at its edge it is the ground's
        spill *= np.clip((3.2-nd.distance_transform_edt(alpha > .6))/1.6, 0, 1)
    lab, n = nd.label(alpha > .25)
    size = nd.sum_labels(np.ones_like(lab), lab, np.arange(1, n+1))
    rim = np.unique(np.r_[lab[:3].ravel(), lab[-3:].ravel(), lab[:, :3].ravel(), lab[:, -3:].ravel()])
    main = 1+int(size.argmax())
    lost = np.array([k for k in range(1, n+1) if k != main and (size[k-1] < size.max()*.0004 or k in rim)], int)
    alpha[np.isin(lab, lost)] = 0                                  # the neighbours' tips, crumbs
    ys, xs = np.nonzero(alpha > .3)
    y0, y1, x0, x1 = ys.min(), ys.max()+1, xs.min(), xs.max()+1
    k = np.maximum(alpha, .35)
    c = np.stack(((r-spill)/k, g/k, (b-spill)/k), 2) if not mauve else np.stack((r-spill, g, b-spill), 2)
    if not mauve:
        # Thin tips are half ground: they take the hue of the nearest whole leaf and keep their own light.
        whole = (pink < 7) & (alpha > .96)
        at = nd.distance_transform_edt(~nd.binary_opening(whole, iterations=1), return_distances=False, return_indices=True)
        hue = nd.gaussian_filter(np.where(whole[..., None], c, 0), (2, 2, 0))/np.maximum(nd.gaussian_filter(whole.astype('f4'), 2), 1e-3)[..., None]
        near = hue[tuple(at)]
        w3 = np.array([.3, .59, .11], 'f4')
        part = np.clip((pink-5)/14, 0, 1)[..., None]
        c = c*(1-part)+part*near*((c@w3)/np.maximum(near@w3, 8))[..., None]
    top = np.percentile(c[alpha > .95], 99.7)
    c = np.minimum(c, top)
    solid = alpha > (.93 if mauve else .85)
    at = nd.distance_transform_edt(~solid, return_distances=False, return_indices=True)
    c = np.where((alpha < .45)[..., None], c[tuple(at)], c)
    c, alpha = c[y0:y1, x0:x1], alpha[y0:y1, x0:x1]
    return np.dstack((c, alpha*255))


def fitted(p, stem):
    """Into a square of PLANT, as large as goes; 6 texels of air so that no mip touches the rim. Returns also its width over its height."""
    h, w = p.shape[:2]
    if stem:                                                       # the cut end lies in the middle
        foot = np.nonzero(p[-max(3, h//40):, :, 3].max(0) > 90)[0]
        mid = foot.mean()
        side = max(mid, w-mid)
        left = int(round(side-mid))
        wide = np.zeros((h, int(round(2*side)), 4), 'f4')
        wide[:, left:left+w] = p[:, :wide.shape[1]-left]
        if left:
            wide[:, :left, :3] = p[:, :1, :3]
        p, w = wide, wide.shape[1]
    inner = PLANT-12
    k = inner/max(h, w)
    s = np.clip(p, 0, 255).astype('u1')
    s = np.asarray(Image.fromarray(s, 'RGBA').resize((max(1, round(w*k)), max(1, round(h*k))), Image.LANCZOS))
    out = np.zeros((PLANT, PLANT, 4), 'u1')
    x = (PLANT-s.shape[1])//2
    out[PLANT-s.shape[0]-(0 if stem else 0):, x:x+s.shape[1]] = s
    at = nd.distance_transform_edt(out[..., 3] < 200, return_distances=False, return_indices=True)
    out[..., :3] = np.where((out[..., 3:] < 200), out[tuple(at)][..., :3], out[..., :3])
    return out


# What the sun sees of them on a hillside: linear light, measured off photographs of the same plants in open landscape. In the workshop's light on their
# pink ground they came out twice as pale, and the bracken pink.
TONE = {'heather_june': (.066, .068, .029), 'heather_august': (.185, .072, .135), 'bracken': (.082, .125, .030), 'tussock': (.165, .150, .062),
        'gorse': (.130, .118, .022), 'foxglove': (.150, .105, .110), 'bramble': (.066, .098, .030), 'nettles': (.062, .100, .030),
        'oak_a': (.060, .100, .023), 'oak_b': (.055, .092, .021), 'hazel': (.072, .116, .027), 'pine_a': (.041, .062, .026),
        'bluebell': (.105, .118, .235), 'daffodil': (.210, .205, .040), 'primrose': (.190, .205, .070), 'anemone': (.190, .230, .130),
        'buttercup': (.215, .200, .030), 'daisy': (.215, .225, .130), 'poppy': (.230, .070, .028), 'parsley': (.200, .225, .115),
        'bracken_dead': (.225, .098, .030), 'fern': (.062, .104, .028), 'winter_grass': (.245, .190, .090), 'snowdrop': (.250, .285, .200),
        'harebell': (.115, .130, .150), 'willowherb': (.210, .085, .135), 'toadstools': (.205, .100, .040), 'beech_dead': (.215, .092, .030),
        'pine_b': (.043, .063, .026), 'thorn': (.060, .098, .026), 'grass': (.080, .118, .033)}


def graded(p, name):
    """The same picture with that mean; the light and dark of its leaves stay."""
    on = p[..., 3] > 128
    c = linear(p[..., :3])
    gain = np.array(TONE[name], 'f4')/c[on].mean(0)
    c = c*gain
    if name not in ('foxglove', 'gorse', 'heather_august')+YEAR:        # what is still redder or bluer than a leaf can be: the last of the ground
        want = np.array(TONE[name], 'f4')
        lum = c@np.array([.2126, .7152, .0722], 'f4')
        hue = c/np.maximum(lum, 1e-4)[..., None]
        mean = want/(want@np.array([.2126, .7152, .0722], 'f4'))
        c = np.clip(hue, mean*(.62, .80, .45), mean*(1.45, 1.22, 1.55))*lum[..., None]
    return np.dstack((bytes_(c), p[..., 3]))


def bough(p, seed, many, size, wood=(58, 46, 34)):
    """A bough as one sees it from some paces: many small sprigs along forking twigs, the outer ones in the light, the inner ones in the shade of the
    others. A single sprig on a card as wide as a man is tall made leaves like dinner plates."""
    rng = np.random.default_rng(seed)
    n = PLANT*2
    twigs = []                                                     # x, y of both ends, how far out (0 at the foot, 1 at the tip)
    x, y, way = n/2, n-1., 0.
    spine = [(x, y)]
    for i in range(12):
        way = way*.7+rng.normal(0, .12)
        x, y = x+np.sin(way)*n*.066, y-np.cos(way)*n*.066
        spine.append((x, y))
    for i in range(1, len(spine)):
        twigs.append((*spine[i-1], *spine[i], i/12))
    ends = [(*spine[-1], way, 1.)]
    for i in range(2, 12):
        for side in (-1, 1):
            a = side*rng.uniform(.75, 1.15)*(1.15-.4*i/12)+rng.normal(0, .1)
            long = n*rng.uniform(.27, .40)*np.sin(np.pi*min(.93, (i+1.2)/12.5))**.7
            px, py = spine[i]
            for k in range(4):
                a += rng.normal(-side*.05, .12)
                qx, qy = px+np.sin(a)*long/4, py-np.cos(a)*long/4
                twigs.append((px, py, qx, qy, .5+.12*k))
                ends.append((qx, qy, a+rng.normal(0, .5)*(k < 3), (k+1)/4))
                px, py = qx, qy
    ends = [e for e in ends if 0 < e[0] < n and 0 < e[1] < n]
    pick = rng.permutation(len(ends))
    while len(pick) < many:
        pick = np.r_[pick, rng.permutation(len(ends))]
    pick = pick[:many]
    under = Image.new('RGBA', (n, n), (*wood, 0))
    draw = ImageDraw.Draw(under)
    for ax, ay, bx, by, far in twigs:
        draw.line((ax, ay, bx, by), fill=(*wood, 255), width=max(2, int(7*(1.15-far))))
    pic = np.asarray(under, 'f4')/255
    colour, cover = linear(pic[..., :3]*255), pic[..., 3].copy()
    ys, xs = np.nonzero(p[..., 3] > 128)
    leaf = p[:, max(0, xs.min()-2):xs.max()+3]
    order = np.sort(rng.random(many))                              # from the back to the front
    for i, z in zip(pick, order):
        ex, ey, a, far = ends[i]
        s = size*n/PLANT*rng.uniform(.82, 1.18)
        im = Image.fromarray(leaf, 'RGBA').resize((max(2, int(leaf.shape[1]*s)), max(2, int(leaf.shape[0]*s))), Image.LANCZOS)
        if rng.random() < .5:
            im = im.transpose(Image.FLIP_LEFT_RIGHT)
        w, h = im.size
        # Turn about the cut end, which lies in the middle of the lower edge.
        big = Image.new('RGBA', (2*max(w, h)+4,)*2, (0, 0, 0, 0))
        big.paste(im, (big.width//2-w//2, big.height//2-h))
        big = np.asarray(big, 'f4')
        big = np.dstack((linear(big[..., :3])*big[..., 3:]/255, big[..., 3:]/255))
        turn = np.degrees(-(a+rng.normal(0, .35)))
        t = np.stack([np.asarray(Image.fromarray(big[..., k]).rotate(turn, Image.BICUBIC)) for k in range(4)], 2)
        t = np.clip(t, 0, 1)
        m = t.shape[0]
        back = rng.uniform(.1, .3)                                 # its cut end hides under the leaves of the twig
        x0, y0 = int(ex-m/2-np.sin(a)*h*back), int(ey-m/2+np.cos(a)*h*back)
        l, r, u, d = max(0, -x0), min(m, n-x0), max(0, -y0), min(m, n-y0)
        if r <= l or d <= u:
            continue
        t = t[u:d, l:r]
        at = np.s_[y0+u:y0+d, x0+l:x0+r]
        shade = nd.gaussian_filter(t[..., 3], 5)
        shade = np.pad(shade, ((9, 0), (0, 0)))[:len(shade)]        # it falls below the sprig
        colour[at] *= 1-.50*shade[..., None]
        light = (.52+.62*z)*rng.uniform(.88, 1.12)*(.86+.2*far)
        ta = t[..., 3:]
        colour[at] = colour[at]*(1-ta)+t[..., :3]*light
        cover[at] = cover[at]*(1-ta[..., 0])+ta[..., 0]
    out = np.dstack((colour*cover[..., None], cover))
    out = out.reshape(PLANT, 2, PLANT, 2, 4).mean((1, 3))
    a = out[..., 3]
    c = out[..., :3]/np.maximum(a, .02)[..., None]
    # No leaf touches the edges but the foot's.
    x = np.minimum(np.arange(PLANT), np.arange(PLANT)[::-1])
    rim = np.clip((np.minimum(x[None], np.arange(PLANT)[:, None])-1)/5, 0, 1)
    a = a*rim
    at = nd.distance_transform_edt(a < .75, return_distances=False, return_indices=True)
    c = np.where((a < .75)[..., None], c[tuple(at)], c)
    return np.dstack((bytes_(c), np.rint(a*255).astype('u1')))


def tuft(seed=29):
    """Hill turf from the side: a handful of fine blades, some of last year's among them."""
    rng = np.random.default_rng(seed)
    n = PLANT*3
    im = Image.new('RGBA', (n, n), (70, 84, 40, 0))
    draw = ImageDraw.Draw(im)
    for i in range(210):
        z = i/210
        x, lean = n*(.5+rng.normal(0, .105)), rng.normal(0, .30)
        long = n*rng.uniform(.30, .97)*(1.05-.35*z)
        t = np.linspace(0, 1, 9)
        cx = x+(x-n/2)*.9*t+lean*long*t**1.9
        cy = n-long*(t-.16*abs(lean)*t**2)
        w = n*rng.uniform(.0035, .0072)*(1-t)**.6+.4
        old = rng.random() < .17
        hue = np.array((178, 160, 96) if old else (104, 126, 52), float)*rng.uniform(.78, 1.16)
        for a in range(8):
            c = hue*(.42+.72*t[a]**.7)*(.74+.34*z)
            draw.polygon([(cx[a]-w[a], cy[a]), (cx[a]+w[a], cy[a]), (cx[a+1]+w[a+1], cy[a+1]), (cx[a+1]-w[a+1], cy[a+1])],
                         fill=(*np.clip(c, 0, 255).astype(int), 255))
    a = np.asarray(im, 'f4')
    a = np.dstack((linear(a[..., :3])*a[..., 3:]/255, a[..., 3:]/255)).reshape(PLANT, 3, PLANT, 3, 4).mean((1, 3))
    c = a[..., :3]/np.maximum(a[..., 3:], .02)
    at = nd.distance_transform_edt(a[..., 3] < .7, return_distances=False, return_indices=True)
    c = np.where((a[..., 3] < .7)[..., None], c[tuple(at)], c)
    k = np.arange(PLANT)
    rim = np.clip((np.minimum(np.minimum(k, k[::-1])[None], k[:, None])-1)/5, 0, 1)
    return np.dstack((bytes_(c), np.rint(a[..., 3]*rim*255).astype('u1')))


BOUGHS = {'oak_a': (3, 64, .25), 'oak_b': (5, 64, .25), 'hazel': (7, 58, .26), 'pine_a': (11, 70, .25), 'pine_b': (13, 70, .25), 'thorn': (17, 84, .23)}


def twigs(seed):
    """A bough without its leaves, as wide as the leafy ones: forking, ever thinner, bent up at the tips."""
    r = np.random.default_rng(seed)
    n = PLANT*4
    im = Image.new('L', (n, n))
    d = ImageDraw.Draw(im)
    def grow(x, y, a, long, thick, depth):
        steps = max(3, int(long/70)) if depth else 4
        for i in range(steps):
            b = a+r.normal(0, .10)+.05*np.sin(a)*-1
            x1, y1 = x+np.sin(b)*long/steps, y-np.cos(b)*long/steps
            w = thick*(1-.45*i/steps)
            d.line((x, y, x1, y1), fill=255, width=max(5, int(round(w))))
            x, y, a = x1, y1, b
            if depth and i and r.random() < .85:
                s = 1 if (i+depth) % 2 else -1
                grow(x, y, a+s*r.uniform(.42, .95), long*r.uniform(.34, .58), w*.55, depth-1)
        if depth:
            for s in (-1, 1):
                grow(x, y, a+s*r.uniform(.2, .5), long*r.uniform(.35, .5), thick*.4, depth-1)
    grow(n/2, n-2, 0., n*.60, 24, 2)
    for s in (-1, 1):
        grow(n/2+s*6, n*.88, s*.95, n*.46, 18, 2)
        grow(n/2+s*4, n*.70, s*.75, n*.40, 14, 2)
    a = np.asarray(im.resize((PLANT, PLANT), Image.LANCZOS), 'f4')
    a[:6], a[:, :6], a[:, -6:] = 0, 0, 0
    a = np.clip(a*1.5, 0, 255)
    out = np.empty((PLANT, PLANT, 4), 'u1')
    out[..., :3] = 74, 62, 56
    out[..., 3] = a
    return out


def make(src, only=()):
    ART.mkdir(parents=True, exist_ok=True)
    for k in GROUNDS+FACES:
        if only and k not in only:
            continue
        a = seamless(src/f'{k}.png')
        Image.fromarray(np.dstack((bytes_(a), np.rint(relief(a, k)*255).astype('u1'))), 'RGBA').save(ART/f'{k}.webp', quality=94, method=6, exact=True)
        print(k, 'mean', bytes_(a.mean((0, 1))))
    for k, (c, r, names) in CELLS.items():
        if only and 'plants' not in only and not set(only) & set(names):
            continue
        sheet = Image.open(src/f'{k}.png').convert('RGB')
        for i, name in enumerate(names):
            if only and name not in only and 'plants' not in only:
                continue
            p = graded(fitted(cut(sheet, c, r, i, name in MAUVE), k == 'sprays'), name)
            if name in BOUGHS:
                p = graded(bough(p, *BOUGHS[name]), name)
            Image.fromarray(p, 'RGBA').save(ART/f'{name}.webp', quality=94, method=6, exact=True)
            on = p[..., 3] > 128
            print(name, 'covers', on.mean().round(2), 'mean', p[on][:, :3].mean(0).round())


    for k, seed in (('twigs_a', 5), ('twigs_b', 12)):
        if not only or k in only:
            p = twigs(seed)
            Image.fromarray(p, 'RGBA').save(ART/f'{k}.webp', quality=94, method=6, exact=True)
            print(k, 'covers', (p[..., 3] > 128).mean().round(3))
    if not only or 'plants' in only or 'grass' in only:
        Image.fromarray(graded(tuft(), 'grass'), 'RGBA').save(ART/'grass.webp', quality=94, method=6, exact=True)


def _read(names):
    return np.stack([np.asarray(Image.open(ART/f'{k}.webp').convert('RGBA'))[::-1] for k in names])


def tiles():
    return _read(GROUNDS)


def plants():
    return _read(PLANTS)


if __name__ == '__main__':
    make(Path(sys.argv[1]), sys.argv[2:])
