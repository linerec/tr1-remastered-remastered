"""The heads: which spots are skin and which hair, both washed of their colour so that a look can have its own; the neck
led to one tone at the cut; older skin for a younger face."""
import numpy as np
from scipy import ndimage

import people_atlas as A
import people_cloth as C
import people_cut as K
import people_dye as D
import people_press as P
import rocketbox as X

SIZE = 1024
SKIN, EYE, MOUTH, HAT, HAIR = range(5)
# Whose heads come with a cap or a scarf: it takes the hair's place, and the hair's colour is its own.
CAPS = {'Wood_Male_01', 'Male_Adult_17', 'Female_Adult_06', 'Female_Child_02', 'Male_Adult_15', 'Security_Male_01', 'Police_Male_03'}
BEARDS = {'Male_Adult_04', 'Male_Adult_05', 'Male_Adult_06', 'Male_Adult_10', 'Police_Male_07', 'Sports_Male_01', 'Medical_Male_03'}
FRINGED = {'Female_Adult_14', 'Female_Adult_12', 'Female_Adult_03', 'Business_Female_03', 'Male_Child_01', 'Male_Adult_01'}      # hair down to the brows
LOOSE = {'Business_Female_02', 'Female_Party_01'}                     # fair hair beside a fair face: only its shape tells
SLEEK = {'Female_Child_01'}                                 # combed back from a high brow, and as light as it in places
BALD = {'man': 'Business_Male_04', 'woman': 'Female_Adult_17', 'boy': 'Male_Child_02', 'girl': 'Female_Child_01'}


def bare_head(a):
    """What hair stands out from: the corners and normals of a head without any."""
    m = (a['part'] == 1) & (np.linalg.norm(a['v']-a['face']['LEye'], axis=1) > .018) & (np.linalg.norm(a['v']-a['face']['REye'], axis=1) > .018)
    m &= a['v'][:, 1] < a['j'][5, 1]+.3
    if K.family(a['name']) in ('woman', 'girl'):            # the knot or tail is no head
        m &= a['v'][:, 2] > a['j'][5, 2]-.105*(1 if K.family(a['name']) == 'woman' else .85)
    return a['v'][m], a['n'][m], a['j'][5]


def evened(c, a, wide, much=.8):
    """What to multiply washed hair by so that its mean is one everywhere: a says where it is."""
    y = c@np.array([.2126, .7152, .0722], np.float32)
    a = np.asarray(a, np.float32)
    low = (ndimage.gaussian_filter(y*a, wide)+1e-3)/(ndimage.gaussian_filter(a, wide)+1e-3)
    mean = (y*a).sum()/max(a.sum(), 1)
    return np.clip(np.where(a.sum() > 50, (1/np.maximum(low, .08))**much*np.maximum(mean, .08)**(much-1), 1.), .3, 4.)[..., None].astype(np.float32)


def isles(uv, t, nose):
    """A tag for every triangle of a head by where the pack always puts things in the picture."""
    k = A.pieces_of(uv, t)
    tag = np.full(len(t), HAIR)
    n = k.max()+1
    big = np.bincount(k[nose], minlength=n).argmax()
    for i in range(n):
        m = k == i
        u = uv[t[m]].reshape(-1, 2)
        lo, hi = u.min(0), u.max(0)
        if i == big:
            tag[m] = SKIN
        elif lo[0] > .18 and hi[0] < .36 and lo[1] > .84:
            tag[m] = EYE
        elif hi[0] < .24 and lo[1] > .55:
            tag[m] = MOUTH
    return tag, k


def like(m, f, o, much=.9):
    """A face with the bones of another: m, the corners of head f, moved to where head o has the same spot of the picture (the
    pack paints every nose in the same place). Eyes, brow, ears, crown and neck stay, so lids, hair, hats and collars fit."""
    fa, fb = f.a['face'], o.a['face']
    ea, eb = (fa['LEye']+fa['REye'])/2, (fb['LEye']+fb['REye'])/2
    k = np.linalg.norm(fa['LEye']-fa['REye'])/np.linalg.norm(fb['LEye']-fb['REye'])
    n = f.p.shape[0]
    ij = np.clip((f.m['uv']*n).astype(int), 0, n-1)
    on = (f.kind[ij[:, 1], ij[:, 0]] == SKIN) & o.seen[ij[:, 1], ij[:, 0]] & (o.kind[ij[:, 1], ij[:, 0]] == SKIN)
    x = ndimage.map_coordinates
    at = (f.m['uv']*n-.5).T[::-1]
    v = m['v']
    there = np.stack([x(o.p[..., c], at, order=1, mode='nearest') for c in range(3)], 1)
    d = (there-eb)*k+ea-v
    r = v-ea
    keep = C.ease(np.minimum(np.linalg.norm(v-fa['LEye'], axis=1), np.linalg.norm(v-fa['REye'], axis=1)), .015, .034)
    keep = keep*(1-C.ease(r[:, 1], .012, .040))*C.ease(r[:, 2], -.085, -.050)*C.ease(f.m['g'], .004, .035)
    long = np.linalg.norm(d, axis=1)
    d *= (keep*on*np.minimum(1, .022/np.maximum(long, 1e-6))*much)[:, None]
    # Corners at one place go together, and their neighbours a little.
    _, one = np.unique(np.rint(v*5000).astype(int), axis=0, return_inverse=True)
    one = one.ravel()
    q = np.zeros((one.max()+1, 3))
    np.add.at(q, one, d)
    hits = np.bincount(one, on)
    q /= np.maximum(hits, 1)[:, None]
    q = C.relax(q, one[m['t']], 3)
    d = q[one]*on[:, None]
    inside = f.kind[ij[:, 1], ij[:, 0]] == MOUTH            # teeth and tongue go with the lips
    lips = on & (np.linalg.norm(v-(fa['LMouthCorner']+fa['RMouthCorner'])/2, axis=1) < .03)
    if inside.any() and lips.any():
        d[inside] = d[lips].mean(0)
    w = v+d
    flat = lambda p: C.normals(p, m['t'])
    a = m['n']+(flat(w)-flat(v))
    return w, a/np.maximum(np.linalg.norm(a, axis=1, keepdims=True), 1e-6)


class Face:
    """A head's picture, and where every spot of it lies."""

    def __init__(self, a, head, neck, bald):
        """bald: bare_head() of the family."""
        self.a, self.m, self.neck = a, head, neck
        self.c = P.smaller(P.linear(X.picture(a['name'], 'head_color')[..., :3]), SIZE)
        q = X.picture(a['name'], 'opacity_color')
        self.cards = None if q is None else np.dstack([P.linear(q[..., :3]), q[..., 3]])
        self.n = X.picture(a['name'], 'head_normal')[..., :2]
        t = head['t']
        mid = head['v'][t].mean(1)
        self.tag, self.isle = isles(head['uv'], t, np.linalg.norm(mid-a['face']['MNose'], axis=1) < .02)
        ball = np.minimum(np.linalg.norm(mid-a['face']['LEye'], axis=1), np.linalg.norm(mid-a['face']['REye'], axis=1)) < .0165
        self.tag[ball & (self.tag != SKIN)] = EYE
        tri, bar = A.cover(head['uv'], t, SIZE)
        self.seen = tri >= 0
        own = A._spread(tri.copy())
        k = t[own]
        b = np.where(self.seen[..., None], bar, 1/3)
        self.p = (head['v'][k]*b[..., None]).sum(2)
        self.g = (head['g'][k]*b).sum(2)
        self.kind = self.tag[own]
        from scipy.spatial import cKDTree
        bv, bn, bj = bald
        q = self.p.reshape(-1, 3)-a['j'][5]+bj
        _, i = cKDTree(bv).query(q, k=3)
        self.out = ((q[:, None]-bv[i])*bn[i]).sum(-1).mean(1).reshape(self.g.shape)     # how far it stands off a bare head
        self.l = D.lab(ndimage.gaussian_filter(self.c, (1.5, 1.5, 0)))

    def near(self, name, r):
        return self.seen & (self.kind == SKIN) & (np.linalg.norm(self.p-self.a['face'][name], axis=-1) < r)

    def wash(self):
        """c washed, 1 where skin and 0 where hair, and the two means."""
        j, f = self.a['j'], self.a['face']
        eye = (f['LEye']+f['REye'])/2
        size = np.linalg.norm(j[5]-j[4])/.069                # against a man's
        cheek = self.near('LCheek', .022*size) | self.near('RCheek', .022*size)
        brow = self.seen & (self.kind == SKIN) & (np.abs(self.p[..., 0]) < .025*size) & (np.abs(self.p[..., 1]-eye[1]-.042*size) < .012*size) & (self.p[..., 2] > eye[2]-.02)
        skin = np.median(self.c[cheek], 0)
        tone = np.median(self.l[cheek | brow], 0)
        y, z = self.p[..., 1]-eye[1], self.p[..., 2]-eye[2]
        # Where a hairline can be: high over the brow, down in front of the ear, round to the nape.
        line = np.interp(z, np.array([-.16, -.10, -.075, -.045, -.015, .02])*size, np.array([-.075, -.055, -.01, .012, .045, .062])*size)
        over = y-line
        main = self.kind == SKIN
        crown = self.seen & main & (over > .045*size) & (y > .03*size)
        hair, bald = None, True
        capped = self.a['name'] in CAPS
        if crown.sum() > 200 and not capped:
            hair = np.median(self.c[crown], 0)
            d = np.median(self.l[crown], 0)-tone
            bald = np.abs(d[0])*.8+np.hypot(d[1], d[2])*3 < .085
        more = self.seen & (self.kind == HAIR)
        if bald and more.sum() > 2000:                      # a shaven crown under a scarf is none
            hair, bald = np.median(self.c[more], 0), False
        mask = np.ones(self.c.shape[:2], np.float32)
        if capped:
            mask[self.kind == HAIR] = 0
        elif not bald:
            d = D.lab(hair[None])[0]-tone
            s = ((self.l-tone)*d*[1, 3, 3]).sum(-1)/(d*d*[1, 3, 3]).sum()
            may = C.ease(over, -.030*size, .012*size)
            sure = C.ease(over, .028*size, .060*size)
            clear = np.clip((np.linalg.norm(d*[1, 3, 3])-.12)/.10, 0, 1)        # fair hair on fair skin says little
            h = may*C.ease(ndimage.gaussian_filter(s, .8), .06, .80)
            h = np.maximum(h, sure*np.maximum(1-clear, C.ease(ndimage.gaussian_filter(s, 6), .25, .55)))
            if self.a['name'] in SLEEK:
                h = np.maximum(h, C.ease(over, .014*size, .034*size)*C.ease(ndimage.gaussian_filter(s, 3), -.25, .10))
            # Beside the face and below, what stands out is hair, and what has its colour.
            s1 = ndimage.gaussian_filter(s, .8)
            face = (np.abs(self.p[..., 0]) < .058*size) & (z > -.050*size) & (over < 0)
            off = C.ease(self.out, .0065*size, .0125*size)*~face
            h = np.maximum(h, off*(1. if self.a['name'] in LOOSE else np.maximum(1-clear, C.ease(s1, .0, .4))))
            low = .012 if self.a['name'] in FRINGED else .030
            h = np.maximum(h, clear*C.ease(s1, .35, .85)*(~face | (y > low*size))*(self.g > .012))
            for q in ('LOuterEyebrow', 'LInnerEyebrow', 'ROuterEyebrow', 'RInnerEyebrow'):
                h = np.maximum(h, clear*C.ease(s1, .15, .8)*(np.linalg.norm(self.p-f[q], axis=-1) < .017*size))
            if self.a['name'] in BEARDS:
                m = f['MNose'][1]-.020*size
                lips = np.hypot(self.p[..., 0]/(.029*size), (self.p[..., 1]-(f['LMouthCorner'][1]+.002))/(.0095*size)) < 1
                h = np.maximum(h, clear*C.ease(s1, .15, .8)*(self.p[..., 1] < m)*~lips*(self.g > .01))
            mask = np.where(main, 1-h, mask)
            mask[self.kind == HAIR] = 0
        if hair is None:
            hair = skin*.3
        self.skin, self.hair, self.mask, self.bald = skin, hair, mask.astype(np.float32), bald
        lum = lambda q: (q@np.array([.2126, .7152, .0722], np.float32))
        eps = .010
        both = mask[..., None]*skin+(1-mask[..., None])*hair
        each, grey = (self.c+eps)/(both+eps), ((lum(self.c)+eps)/(lum(both)+eps))[..., None]
        k = .35+.45*mask[..., None]                         # hair keeps less of its own hues
        as_skin = each*k+grey*(1-k)
        # At the cut every neck is of one tone; what is finer than that stays.
        m = (main & self.seen).astype(np.float32)
        low = ndimage.gaussian_filter(as_skin*m[..., None], (22, 22, 0))/np.maximum(ndimage.gaussian_filter(m, 22), 1e-3)[..., None]
        w = (1-C.ease(np.abs(self.g), .008, .050))[..., None]*(self.kind == SKIN)[..., None]
        self.neck_tone = w
        out = as_skin*(1-w+w*NECK/np.maximum(low, .40))
        out = out*(1+(evened(out, (1-mask)*(self.seen & (self.kind != EYE) & (self.kind != MOUTH)), 22, .55)-1)*(1-mask[..., None]))
        out = np.where(((self.kind == EYE) | (self.kind == MOUTH))[..., None], self.c, out)
        # Skin between the hairs of a beard or a brow is no lighter hair.
        thin = ((y < .030*size) & (z > -.050*size) & main)[..., None]*(1-mask[..., None])
        out = np.where(thin > 0, np.minimum(out, 1.5/np.maximum(thin, .15)), out)
        self.w = np.clip(out, 0, 4).astype(np.float32)
        if self.cards is not None:
            c = self.cards[..., :3]
            q = (c+eps)/(hair+eps)*.35+((lum(c)+eps)/(lum(hair)+eps))[..., None]*.65
            # Dark roots and lit tips are a hairdresser's; in another colour they would look like tinted glass.
            a = self.cards[..., 3]
            q = q*evened(q, a, 26)
            a = np.clip((a-.14)/.72, 0, 1)
            self.washed_cards = np.dstack([np.clip(q, 0, 4), a]).astype(np.float32)
        return self


    def below(self, stump, clean=None):
        """The neck under the cut, washed as the rest is; it goes with the body. clean: a face of the family whose neck
        has no hair painted on it, for where this one has."""
        tri, bar = A.cover(stump['uv'], stump['t'], SIZE)
        seen = tri >= 0
        own = A._spread(tri.copy())
        b = np.where(seen[..., None], bar, 1/3)
        g = (stump['g'][stump['t'][own]]*b).sum(2)
        lum = lambda q: (q@np.array([.2126, .7152, .0722], np.float32))
        eps = .010
        wash = lambda f: (f.c+eps)/(f.skin+eps)*.8+((lum(f.c)+eps)/(lum(f.skin)+eps))[..., None]*.2
        w = wash(self)
        if clean is not None:
            dirt = 1-C.ease(ndimage.gaussian_filter(ndimage.minimum_filter(lum(w), 5), 4), .42, .72)
            w = w*(1-dirt[..., None])+wash(clean)*dirt[..., None]
        m = seen.astype(np.float32)
        low = ndimage.gaussian_filter(w*m[..., None], (22, 22, 0))/np.maximum(ndimage.gaussian_filter(m, 22), 1e-3)[..., None]
        k = (1-C.ease(np.abs(g), .008, .050))[..., None]
        return np.clip(w*(1-k+k*NECK/np.maximum(low, .40)), 0, 4).astype(np.float32)

    def marks(self):
        """Where eyes, nose, mouth and ears are in the picture."""
        out = []
        m = self.tag == SKIN
        u = np.unique(self.m['t'][m])
        for k in ('LEye', 'REye', 'MNose', 'LMouthCorner', 'RMouthCorner', 'MBottomLip', 'LCheek', 'RCheek', 'LOuterEyebrow', 'ROuterEyebrow', 'MMiddleEyebrow', 'LMasseter', 'RMasseter'):
            d = np.linalg.norm(self.m['v'][u]-self.a['face'][k], axis=1)
            i = np.argsort(d)[:4]
            out.append((self.m['uv'][u][i]/d[i, None]).sum(0)/(1/d[i]).sum())
        return np.array(out)

    def age(self, old, much=1.):
        """Takes over the lines and spots of an older face, bent so that its eyes lie on these."""
        from scipy.interpolate import RBFInterpolator
        a, b = self.marks(), old.marks()
        rim = np.array([[0, 0], [1, 0], [0, .6], [1, .6], [.5, 0], [.5, .72]])
        f = RBFInterpolator(np.concatenate([a, rim]), np.concatenate([b, rim]), kernel='thin_plate_spline')
        n = 128
        y, x = np.mgrid[0:n+1, 0:n+1]/n
        q = f(np.stack([x.ravel(), y.ravel()], 1)).reshape(n+1, n+1, 2)
        full = lambda size: np.stack([ndimage.zoom(q[..., i], (size/(n+1)), order=1, grid_mode=True, mode='nearest') for i in (1, 0)])
        lum = lambda c: c@np.array([.2126, .7152, .0722], np.float32)
        fine = np.log(np.maximum(old.w, .05))
        fine = fine-ndimage.gaussian_filter(fine, (9, 9, 0))
        fine *= ndimage.gaussian_filter((old.mask > .9).astype(np.float32), 3)[..., None]
        at = full(SIZE)*SIZE-.5
        moved = np.stack([ndimage.map_coordinates(fine[..., i], at, order=1, mode='nearest') for i in range(3)], -1)
        near = np.min(np.linalg.norm(self.p[:, :, None]-np.array([self.a['face'][k] for k in ('LEye', 'REye')]), axis=-1), -1)
        k = (self.kind == SKIN)*(self.mask > .5)*np.clip((near-.004)/.010, 0, 1)
        self.w = np.clip(self.w*np.exp(np.clip(moved, -.5, .4)*k[..., None]*much), 0, 4).astype(np.float32)
        big = old.n-.5
        big = big-ndimage.gaussian_filter(big, (24, 24, 0))
        s = self.n.shape[0]
        at = full(s)*s-.5
        k = ndimage.zoom(k.astype(np.float32), s/SIZE, order=1, grid_mode=True, mode='nearest')
        self.n = self.n+np.stack([ndimage.map_coordinates(big[..., i], at, order=1, mode='nearest') for i in range(2)], -1)*k[..., None]*much*1.15
        return self


NECK = .86                                                  # of the face's light


def rooted(c, washed):
    """As the renderer keeps it: root of a quarter of what is washed, root of what is not."""
    return np.sqrt(np.clip(np.where(washed, c/4, c), 0, 1))
