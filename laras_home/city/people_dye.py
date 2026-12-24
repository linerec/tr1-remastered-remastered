"""Finds out what each spot of an avatar's picture belongs to, washes the colour out so that a look can dye it, and paints
out lettering, badges and makers' marks.

Parts: 0 stays as painted, 1 outer garment, 2 what shows under it, 3 trousers or skirt, 4 shoes, 5 trimmings, 6 bare skin,
7 leather and metal as painted.
"""
import numpy as np
from scipy import ndimage

import people_atlas as A
import people_press as P
import rocketbox as X

ASIS, OUTER, INNER, LEGS, SHOES, TRIM, SKIN, STRAP = range(8)
SIZE = 1024
FOOT, HAND, LEG = [24, 25, 28, 29], [9, 10, 11, 12, 13, 17, 18, 19, 20, 21], [22, 23, 26, 27]


def lab(c):
    """Of light: close to how different colours look."""
    m = np.array([[.4122, .5363, .0514], [.2119, .6807, .1074], [.0883, .2817, .6300]], np.float32)
    q = np.cbrt(np.maximum(c@m.T, 0))
    return q@np.array([[.2105, .7936, -.0041], [1.9780, -2.4286, .4506], [.0259, .7828, -.8087]], np.float32).T


class Cloth:
    """An avatar's body picture and where every spot of it lies on the body."""

    def __init__(self, a):
        self.a = a
        self.t = a['t'][a['part'][a['t'][:, 0]] == 0]
        self.c = P.smaller(P.linear(X.picture(a['name'], 'body_color')[..., :3]), SIZE)
        s = X.picture(a['name'], 'body_specular')
        self.g = P.smaller(s[..., 0], SIZE)
        self.n = X.picture(a['name'], 'body_normal')[..., :2]
        self.tri, self.bar = A.cover(a['uv'], self.t, SIZE)
        isle = A.pieces_of(a['uv'], self.t)
        own = np.where(self.tri >= 0, self.tri, -1)
        self.own = A._spread(own.copy())
        k = self.t[self.own]
        b = np.where((self.tri >= 0)[..., None], self.bar, 1/3)
        self.p = (a['v'][k]*b[..., None]).sum(2).astype(np.float32)
        self.nz = (a['n'][k]*b[..., None]).sum(2)[..., 2]
        w = a['w']
        self.w = {n: (w[:, i].sum(1)[k]*b).sum(2) for n, i in dict(foot=FOOT, hand=HAND, leg=LEG, arm=[7, 8, 15, 16], fore=[8, 16], calf=[23, 27]).items()}
        self.isle = isle[self.own]
        self.seen = self.tri >= 0
        # Which islands are legs, which the rest.
        n = isle.max()+1
        area = np.bincount(self.isle[self.seen], minlength=n)+1e-9
        mean = lambda q: np.bincount(self.isle[self.seen], q[self.seen], n)/area
        self.legs = mean(self.w['leg']) > .42
        self.isle_y = mean(self.p[..., 1])
        self.l = lab(ndimage.gaussian_filter(self.c, (1.2, 1.2, 0)))

    def patch(self, x, y, side, r=.016):
        """The spots round a place seen from the front ('f') or the back ('b'), a hand's breadth at most from the surface."""
        j = self.a['j']
        d = np.hypot(self.p[..., 0]-x, self.p[..., 1]-y)
        m = self.seen & (d < r) & ((self.nz > .15) if side == 'f' else (self.nz < -.15))
        if m.sum() < 20:
            m = self.seen & (d < r*2.5) & ((self.nz > 0) if side == 'f' else (self.nz < 0))
        z = self.p[..., 2][m]
        if len(z):                                          # the outermost layer
            keep = z > z.max()-.03 if side == 'f' else z < z.min()+.03
            q = np.zeros_like(m)
            q[m] = keep
            m = q
        return m

    def tone(self, m):
        q = self.l[m]
        c = np.median(q, 0)
        s = np.maximum(np.median(np.abs(q-c), 0)*1.6, [.035, .012, .012])
        return c, s


def parts(cloth, seeds, bare=(), boot=0., hem=.62, asis=(), belt=True, bands=False, sleeves=0, inside=0., neck=.16, force=(), shoes=SHOES):
    """seeds: what to look for on trunk and arms: (part, x, y, side) on the body, (part, u, v) in the picture as 440ths, or
    (part, '#rrggbb'). bare: 'fore', 'arm', 'calf' (below hem), 'neck', 'foot' where skin shows. boot: up to where it is
    one. asis: boxes in which whatever stands out from the cloth stays as painted. sleeves: the arms are of that part.
    inside: parts 2 and 5 lie no further from the middle than this. neck: skin there no further. force: (part, box). bands: a coloured jacket with grey bands (2) and black yokes (5): what has no hue is one of them."""
    out = np.zeros((SIZE, SIZE), np.int64)
    leg = cloth.legs[cloth.isle]
    n = cloth.isle.max()+1
    shoe = (np.bincount(cloth.isle[cloth.seen], cloth.w['foot'][cloth.seen], n)/np.maximum(np.bincount(cloth.isle[cloth.seen], minlength=n), 1) > .4)[cloth.isle]
    arm = cloth.w['arm']+cloth.w['fore']+cloth.w['hand'] > .30
    leg &= ~arm
    trunk = ~leg & ~shoe
    tones = {}
    for q in seeds:
        if len(q) == 2:
            c = P.linear(np.array([int(q[1][i:i+2], 16) for i in (1, 3, 5)], np.float32)/255)
            tones.setdefault(q[0], []).append((lab(c[None])[0], np.array([.05, .016, .016])))
            continue
        if len(q) == 3:
            yy, xx = np.mgrid[0:SIZE, 0:SIZE]
            m = np.hypot(xx-q[1]*SIZE/440, yy-q[2]*SIZE/440) < 11
        else:
            m = cloth.patch(*q[1:])
        if m.any():
            tones.setdefault(q[0], []).append(cloth.tone(m))
    names = list(tones)
    far = np.stack([np.min([(((cloth.l-c)/s)**2).sum(-1) for c, s in tones[k]], 0) for k in names], -1)
    far = ndimage.gaussian_filter(np.minimum(far, 400), (1.5, 1.5, 0))
    pick = np.array(names)[far.argmin(-1)]
    if inside:
        k = (np.abs(cloth.p[..., 0]) > inside) | (cloth.nz < -.1) & (cloth.p[..., 1] < cloth.a['j'][4, 1])
        pick[k & np.isin(pick, (INNER, TRIM))] = OUTER
    if bands:
        q = ndimage.gaussian_filter(cloth.c, (1.5, 1.5, 0))
        hue = (q.max(-1)-q.min(-1))/np.maximum(q.max(-1), .004)
        bright = q.mean(-1)
        pick = np.where(hue > .55, OUTER, np.where(bright > .10, INNER, TRIM))
    out[trunk] = pick[trunk]
    if sleeves:
        q = cloth.w['arm']+cloth.w['fore']
        q = np.bincount(cloth.isle[cloth.seen], q[cloth.seen], n)/np.maximum(np.bincount(cloth.isle[cloth.seen], minlength=n), 1)
        k = trunk & (q > .45)[cloth.isle]                   # sleeves are islands of their own
        out[k & (out != SKIN)] = sleeves
    out[leg] = LEGS
    if belt and leg.any():
        c, s = cloth.tone(leg & cloth.seen & (cloth.p[..., 1] > .5))
        off = (((cloth.l-c)/np.maximum(s*2.2, [.09, .03, .03]))**2).sum(-1) > 6
        off = ndimage.median_filter(off.astype('u1'), 7) > 0
        out[leg & off & (cloth.p[..., 1] > cloth.a['j'][0, 1]*1.075)] = STRAP
    foot = shoe
    if boot:                                                # where the boot ends its colour says
        y, calf = cloth.p[..., 1], (cloth.w['calf']+cloth.w['foot'] > .5) & cloth.seen
        a, b = cloth.tone(calf & (y > .06) & (y < boot*.7)), cloth.tone(calf & (y > boot+.07) & (y < boot+.20))
        d = [ndimage.gaussian_filter((((cloth.l-c)/s_)**2).sum(-1), 2) for c, s_ in (a, b)]
        foot = foot | (cloth.w['calf']+cloth.w['foot'] > .5) & ((y < boot*.6) | (y < boot+.07) & (d[0] < d[1]))
    out[foot] = shoes
    hand = cloth.w['hand'] > .5
    skin = cloth.tone(hand & cloth.seen)
    q = np.bincount(cloth.isle[cloth.seen], cloth.w['hand'][cloth.seen], n)/np.maximum(np.bincount(cloth.isle[cloth.seen], minlength=n), 1)
    bare_hand = (q > .55)[cloth.isle]                       # an island that is nothing but a hand
    near = (((cloth.l-skin[0])/np.maximum(skin[1], [.075, .016, .016]))**2).sum(-1) < 14
    near = ndimage.median_filter(near.astype('u1'), 9) > 0
    where = np.zeros_like(near)
    for b in bare:
        where |= dict(fore=trunk & (cloth.w['fore'] > .3), arm=trunk & (cloth.w['arm'] > .3), calf=~trunk & (cloth.p[..., 1] < hem) & ~shoe,
                      neck=trunk & (cloth.p[..., 1] > cloth.a['j'][3, 1]-.02) & (np.abs(cloth.p[..., 0]) < neck) & (cloth.nz > -.2), foot=shoe)[b]
    out[near & where] = SKIN
    out[hand & (near | bare_hand)] = SKIN
    for x0, y0, x1, y1 in asis:
        yy, xx = np.mgrid[0:SIZE, 0:SIZE]/SIZE
        m = (xx > x0) & (xx < x1) & (yy > y0) & (yy < y1)
        c, s = cloth.tone(cloth.patch(0, cloth.a['j'][3, 1], 'b', .04))
        out[m & ((((cloth.l-c)/np.maximum(s*2, [.08, .03, .03]))**2).sum(-1) > 6)] = ASIS
    for k, x0, y0, x1, y1 in force:
        out[int(y0*SIZE/1000):int(y1*SIZE/1000), int(x0*SIZE/1000):int(x1*SIZE/1000)] = k
    # Specks go to what is round them.
    for k in np.unique(out):
        l, n = ndimage.label(out == k)
        small = np.bincount(l.ravel())
        small = np.flatnonzero(small < 260)[0 if small[0] < 260 else 0:]
        m = np.isin(l, small[small > 0])
        if m.any():
            near_ = ndimage.distance_transform_edt(m, return_distances=False, return_indices=True)
            out[m] = out[near_[0][m], near_[1][m]]
    best, top = out.copy(), np.zeros(out.shape, np.float32)
    for k in np.unique(out):
        q = ndimage.uniform_filter((out == k).astype(np.float32), 5)
        m = q > top
        best[m], top[m] = k, q[m]
    return best


def hemmed(ids, seen, wide=5, parts=(OUTER, TRIM)):
    """Where two colours of one jacket meet, a line and no fringe; and for every spot near it, which one further in to be
    like."""
    a, b = parts
    both = ((ids == a) | (ids == b)) & seen
    k = ndimage.gaussian_filter((ids == b)*both.astype(np.float32), 4)/np.maximum(ndimage.gaussian_filter(both.astype(np.float32), 4), 1e-3)
    ids = np.where(both, np.where(k > .5, b, a), ids)
    y, x = np.indices(ids.shape)
    for p, q in (parts, parts[::-1]):
        m = (ids == p) & seen
        near = m & (ndimage.distance_transform_edt(~((ids == q) & seen)) <= wide)
        if near.any() and (m & ~near).any():
            i = ndimage.distance_transform_edt(~(m & ~near), return_distances=False, return_indices=True)
            y[near], x[near] = i[0][near], i[1][near]
    return ids, (y, x)


def washed(c, ids, seen, keep=(ASIS, STRAP), eps=.012, hue=.6):
    """Light and dark of each part round its own mean, and those means: c = washed*mean."""
    out, born = c.copy(), {}
    for k in np.unique(ids):
        if k in keep:
            continue
        m = ids == k
        q = c[m & seen]
        if len(q) < 30:
            continue
        lum = q@[.2126, .7152, .0722]
        lo, hi = np.quantile(lum, [.08, .92])
        mean = q[(lum >= lo) & (lum <= hi)].mean(0)
        born[int(k)] = mean
        each = (c[m]+eps)/(mean+eps)
        grey = ((c[m]@np.array([.2126, .7152, .0722], np.float32)+eps)/(mean@[.2126, .7152, .0722]+eps))[:, None]
        out[m] = np.clip(each*hue+grey*(1-hue), 0, 4)
    return out, born


def clean(im, box, shift, soft=6):
    """Paints a box over with the cloth beside it, shift texels away, so that its rim fits. box and shift in 0..1."""
    h, w = im.shape[:2]
    x0, y0, x1, y1 = (int(round(q*s)) for q, s in zip(box, (w, h, w, h)))
    dx, dy = int(round(shift[0]*w)), int(round(shift[1]*h))
    old = im[y0:y1, x0:x1].astype(np.float32)
    new = im[y0+dy:y1+dy, x0+dx:x1+dx].astype(np.float32)*(shift[0] != 0 or shift[1] != 0)       # no shift: smooth
    if old.ndim == 2:
        old, new = old[..., None], new[..., None]
    d = np.zeros_like(old)
    rim = np.zeros(old.shape[:2], bool)
    rim[:2], rim[-2:], rim[:, :2], rim[:, -2:] = True, True, True, True
    q = ndimage.gaussian_filter(old-new, (3, 3, 0)) if min(old.shape[:2]) > 12 else old-new
    d[rim] = q[rim]
    # What differs at the rim runs out evenly over the box: coarse first.
    for k in (32, 16, 8, 4, 2, 1):
        for _ in range(60):
            e = (np.roll(d, k, 0)+np.roll(d, -k, 0)+np.roll(d, k, 1)+np.roll(d, -k, 1))/4
            d = np.where(rim[..., None], q, e)
    r = new+d
    yy, xx = np.mgrid[0:r.shape[0], 0:r.shape[1]]
    a = np.clip(np.minimum.reduce([yy, xx, r.shape[0]-1-yy, r.shape[1]-1-xx])/max(2, soft*w/2048), 0, 1)[..., None]
    out = im.copy()
    r = old*(1-a)+r*a
    out[y0:y1, x0:x1] = r if im.ndim == 3 else r[..., 0]
    return out
