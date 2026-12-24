"""One woman for the prologue of the story, in what nobody has worn for a very long time: a long close dress of narrow bronze
scales held by a cord round the neck, a belt and a band round each arm, barefoot. The body is one of the pack's; the dress is cut here: round
the trunk ring by ring, from the hips down as wide as they are, and there it hangs from the same joints as other skirts. It
needs no picture: the scales are print_() number 9 of the shaders, drawn as finely as somebody comes near."""
import hashlib
import pickle
from pathlib import Path

import numpy as np
from scipy import ndimage
from scipy.spatial import cKDTree

import people_atlas as A
import people_cloth as C
import people_cut as K
import people_dye as D
import people_layers as L
import people_tailor as J
import people_things as G
import rocketbox as X

NAME, BODY = 'Female_Gown', 'Sports_Female_01'
SCALES, PLAIN = 'scales', 'plate'                           # what the dress is of, and belt and bands
HEM, TOP, ROUND, STEP = .30, 1.328, 60, .021
HEAD, SKIN, HAIR = 'Female_Adult_17', '#e2c4b2', '#cfcabd'
WEAR = ('#a8743a', '#a8743a', '#a8743a', '#a8743a', '#c49050')          # dark bronze, and brighter where it is plain


def loose(m):
    """Triangles of a body that are no skin, by the islands of its picture: -1 skin, 0 what she came in where the dress hides it,
    1 the cups, which go on as the dress over its upper edge, 2 the cord that holds them round the neck."""
    k = A.pieces_of(m['uv'], m['t'])
    c = X.picture(BODY, 'body_color')[..., :3]
    h, w = c.shape[:2]
    b = np.random.default_rng(1).dirichlet((1, 1, 1), 12)
    uv = np.einsum('kb,tbx->ktx', b, m['uv'][m['t']]) % 1
    q = c[(uv[..., 1]*(h-1)).astype(int), (uv[..., 0]*(w-1)).astype(int)]
    pink = ((q[..., 0]-q[..., 1])/np.maximum(q[..., 0], .05) > .40) | (q[..., 2] > q[..., 1]*1.02)
    out = np.full(len(k), -1)
    for i in range(k.max()+1):
        t = m['t'][k == i]
        if pink[:, k == i].mean() > .5:
            y = m['v'][t][..., 1]
            out[k == i] = 2 if y.max() > 1.42 else 1 if y.max() > 1.33 else 0
    return out


def trunk(v, t, w, rows):
    """How far the body reaches each way round, at each height: rows x ROUND, and the middles. Below the hips as if both legs were
    in one stocking."""
    arm = w[:, J.ARMS].sum(1)
    t = t[arm[t].max(1) < .25]
    b = np.random.default_rng(3).dirichlet((1, 1, 1), 24)
    p = np.einsum('kb,tbx->ktx', b, v[t]).reshape(-1, 3)
    p = np.concatenate([p, v[np.unique(t)]])
    mid = np.array([ndimage.gaussian_filter1d(np.interp(rows, *zip(*[(y, (q[:, 2].min()+q[:, 2].max())/2) for y in np.arange(.32, 1.40, .02) for q in [p[np.abs(p[:, 1]-y) < .012]] if len(q) > 8])), 3)]).T
    # Below the hips it hangs straight down, wherever the calves are.
    hips = np.argmin(np.abs(rows-.86))
    mid[:hips] = mid[hips]
    way = np.arange(ROUND)*2*np.pi/ROUND
    r = np.zeros((len(rows), ROUND))
    for i, y in enumerate(rows):
        q = p[np.abs(p[:, 1]-y) < .016]
        x, z = q[:, 0], q[:, 2]-mid[i, 0]
        # Support of the hull each way, and from it how far the hull itself reaches.
        h = np.array([(x*np.sin(a)+z*np.cos(a)).max() for a in way])
        d = way[:, None]-way[None]
        c = np.cos(d)
        r[i] = np.where(c > .05, h[None]/np.maximum(c, .05), 9).min(1)
    return r, mid[:, 0], way


def tube(r, mid, rows, way):
    n, k = r.shape
    v = np.stack([r*np.sin(way), np.repeat(rows[:, None], k, 1), r*np.cos(way)+mid[:, None]], 2).reshape(-1, 3)
    i, j = np.mgrid[0:n-1, 0:k]
    a, b, c, d = i*k+j, i*k+(j+1) % k, (i+1)*k+j, (i+1)*k+(j+1) % k
    return v, np.concatenate([np.stack([a, b, c], -1).reshape(-1, 3), np.stack([b, d, c], -1).reshape(-1, 3)])     # rows go up


def bound(v, skin, near=5):
    """Weights of the skin under it."""
    e, i = cKDTree(skin['v']).query(v, k=near)
    k = 1/np.maximum(e, .004)
    w = (skin['w'][i]*k[..., None]).sum(1)
    return w/w.sum(1, keepdims=True)


def piece(v, t, w, of, moves):
    w = np.pad(w, ((0, 0), (0, G.SLOTS-w.shape[1])))
    return dict(v=v, t=t, n=C.normals(v, t), uv=np.full((len(v), 2), .5), w=w, g=np.full(len(v), 1.), moves={k: np.zeros((len(v), 3)) for k in moves}, of=of)


def dress(a, m):
    """m: the bare body. Returns what is left of it and the pieces of the dress."""
    j, moves = a['j'], m['moves']
    own = loose(m)
    skin = dict(m, t=m['t'][own < 0])
    rows = np.arange(HEM, TOP+STEP/2, STEP)
    r, mid, way = trunk(m['v'], m['t'], m['w'], rows)
    waist = j[22:30, 1].max()+.03
    for i in range(len(rows)-2, -1, -1):                    # from the hips it falls, a little closer towards the knee, wider at the hem
        if rows[i] < waist-.07:
            r[i] = np.maximum(r[i], r[i+1]*(1-.0052*C.ease(rows[i], .52, .70)+.0100*(1-C.ease(rows[i], .34, .56))))
    r = ndimage.gaussian_filter(np.pad(r, ((3, 3), (0, 0)), 'edge'), (1.1, .9), mode=('nearest', 'wrap'))[3:-3]
    r += .009+.004*C.ease(waist-rows, 0, .2)[:, None]
    v, t = tube(r, mid, rows, way)
    w = np.pad(bound(v, skin), ((0, 0), (0, G.SLOTS-skin['w'].shape[1])))
    hang = C.ease(waist-v[:, 1], .02, .26)
    left, front = C.ease(v[:, 0], -.11, .11), C.ease(v[:, 2]-mid.mean(), -.06, .06)
    new = np.zeros_like(w)
    new[:, 0] = 1-hang
    for (side, face), slot in G.SKIRT.items():
        new[:, slot] = hang*(left if side == 'Left' else 1-left)*(front if face == 'front' else 1-front)
    low = C.ease(waist+.05-v[:, 1], 0, .06)[:, None]
    w = w*(1-low)+new*low
    out = [piece(v, t, w, SCALES, moves)]
    # Under the arms its edge dips.
    dip = TOP-.082*np.abs(np.sin(np.arctan2(v[:, 0], v[:, 2]-.0)))**3
    out[0]['v'][:, 1] = np.where(v[:, 1] > 1.18, 1.18+(v[:, 1]-1.18)*(dip-1.18)/(TOP-1.18), v[:, 1])
    for k, of in ((1, SCALES), (2, PLAIN)):
        q = K.take(dict(m, shapes=moves), m['t'][own == k])
        out.append(dict(piece(q['v']+q['n']*.0015, q['t'], q['w'][:, :m['w'].shape[1]], of, moves), n=q['n']))
    # The belt: over dress and seam; bands round the arms, straight to the bone.
    q = np.array([np.interp(y, rows, r[:, c])+o for y, o in ((1.018, .002), (1.020, .0055), (1.045, .0065), (1.070, .0055), (1.072, .002)) for c in range(ROUND)]).reshape(5, ROUND)
    y = np.array([1.018, 1.020, 1.045, 1.070, 1.072])
    v, t = tube(q, np.interp(y, rows, mid), y, way)
    out.append(piece(v, t, bound(v, skin), PLAIN, moves))
    for up, low in ((7, 8), (15, 16)):
        axis = (j[low]-j[up])/np.linalg.norm(j[low]-j[up])
        side = np.cross(axis, [0, 0, 1.])
        side /= np.linalg.norm(side)
        B = np.stack([side, np.cross(axis, side)])
        mine = skin['w'][:, [up, low]].sum(1) > .6
        p = m['v'][mine]-j[up]
        at = p@axis
        here, half = .115, .021
        ring = p[np.abs(at-here) < .030]
        c = ring@B.T
        o = (c.max(0)+c.min(0))/2
        th = np.arange(28)*2*np.pi/28
        far = np.array([((c-o)@[np.cos(z), np.sin(z)]).max() for z in th])
        far = ndimage.gaussian_filter1d(far, 1., mode='wrap')+.0035
        v = np.concatenate([j[up]+axis*(here+h)+((o+np.stack([np.cos(th), np.sin(th)], 1)*(far+e)[:, None])@B) for h, e in ((-half, -.002), (-half+.001, .002), (0, .0032), (half-.001, .002), (half, -.002))])
        i, k = np.mgrid[0:4, 0:28]
        e, f, u, d = i*28+k, i*28+(k+1) % 28, (i+1)*28+k, (i+1)*28+(k+1) % 28
        t = np.concatenate([np.stack([e, f, u], -1).reshape(-1, 3), np.stack([f, d, u], -1).reshape(-1, 3)])
        n = C.normals(v, t)
        if ((v-(j[up]+axis*here+o@B))*n).sum() < 0:
            t = t[:, ::-1]
        out.append(piece(v, t, bound(v, skin), PLAIN, moves))
    v, arm = skin['v'], skin['w'][:, J.ARMS].sum(1)
    hid = (v[:, 1] > HEM+.11) & (v[:, 1] < TOP-.075) & (arm < .3)
    return dict(skin, t=skin['t'][~hid[skin['t']].all(1)]), out


def shoulders(shop, a, stump):
    """The neck under the cut with the tops of the shoulders: here they are of one skin with the head, and as far out as they are
    apart() takes them for hair that hangs down."""
    v = shop.rings.lead(BODY, a['v'])
    t = a['t'][a['part'][a['t'][:, 0]] == 1]
    c = v[t].mean(1)
    b = np.random.default_rng(5).dirichlet((1, 1, 1), 40)      # the skin that is there already, close enough to say so
    there = np.concatenate([np.einsum('kb,tbx->ktx', b, stump['v'][stump['t']]).reshape(-1, 3), stump['v']])
    under = shop.rings.neck['woman'].over(v)[t].min(1) < -.001
    near = cKDTree(there)
    seen = near.query(np.einsum('kb,tbx->tkx', b, v[t]))[0]    # not by its middle: a long one can lie on skin there and span a gap
    lost = under & (np.abs(c[:, 0]) < .3) & ((seen > .0045).mean(1) > .04)
    if not lost.any():
        return stump
    q = K.take(dict(a, v=v), t[lost])
    q['v'] = q['v']-q['n']*(.0014*(near.query(q['v'])[0] < .0045))[:, None]      # what is there already lies on top
    return K.joined(stump, dict(q, w=q['w'][:, :stump['w'].shape[1]], g=np.full(len(q['v']), .05)))


def layer(work, shop=None):
    """As Shop.bodies() gives one: a picture (hers, washed; two spots for the bronze) and the mesh."""
    here = Path(__file__)
    mark = hashlib.sha1(''.join((here.parent/f'{f}.py').read_text() for f in ('people_gown', 'people_layers', 'people_cut', 'people_atlas', 'people_dye', 'people_cloth')).encode()).hexdigest()[:10]
    keep = Path(work)/'layers'/f'gown.{mark}.pkl'
    if keep.exists():
        return pickle.load(open(keep, 'rb'))
    shop = shop or L.Shop(work, {BODY})
    a, p = shop.a[BODY], shop.apart(BODY)
    p['stump'] = shoulders(shop, a, p['stump'])
    cloth = D.Cloth(a)
    ids = np.full(cloth.seen.shape, D.SKIN)
    pink = ndimage.binary_dilation(cloth.c[..., 0]-cloth.c[..., 1] > .20, iterations=3)
    w, born = D.washed(cloth.c, ids, cloth.seen & ~pink)
    w = np.where(pink[..., None], 1., w)
    bare, parts = dress(a, p['body'])
    items = L.isles_of(bare['uv'], bare['t'], BODY, 1.)
    n = len(items)
    f = shop.face(BODY, p)
    items += L.isles_of(p['stump']['uv'], p['stump']['t'], 'neck', .42)
    n2 = len(items)
    spot = np.array([[0, 0], [1, 0], [1, 1], [0, 1.]])
    items += [dict(uv=spot, t=np.array([[0, 1, 2], [0, 2, 3]]), k=.05, of=o) for o in (SCALES, PLAIN)]
    sheet = A.Sheet(items, 1024)
    flat = np.full((8, 8, 2), .5, np.float32)
    even = np.dstack([np.full((8, 8, 3), .25, np.float32), np.full((8, 8), .9, np.float32)])
    colour = sheet.bake({BODY: np.dstack([w/4, cloth.g]), 'neck': np.dstack([f.below(p['stump'])/4, np.full(f.n.shape[:1]*2, .3, np.float32)[:w.shape[0], :w.shape[1]] if f.n.shape[0] == w.shape[0] else np.full(f.below(p['stump']).shape[:2], .3, np.float32)]), SCALES: even, PLAIN: even})
    colour[..., :3] = np.sqrt(np.clip(colour[..., :3], 0, 1))
    normal = sheet.bake({BODY: cloth.n, 'neck': f.n, SCALES: flat, PLAIN: flat}, size=512)
    kinds = sheet.bake({BODY: ids, 'neck': np.full((8, 8), D.SKIN), SCALES: np.full((8, 8), D.OUTER), PLAIN: np.full((8, 8), D.TRIM)}, 'kind', 512).astype('u1')
    ms = [L.relaid(bare, sheet, 0, n), L.relaid(p['stump'], sheet, n, n2-n)]
    for q in parts:
        q['uv'][:] = sheet.move(n2+(q['of'] == PLAIN), np.array([.5, .5]))
        ms.append(q)
    wide = max(m['w'].shape[1] for m in ms)
    m = K.joined(*[dict(q, w=np.pad(q['w'], ((0, 0), (0, wide-q['w'].shape[1])))) for q in ms])
    h = a['t'][a['part'][a['t'][:, 0]] == 1]
    m['ao'] = np.clip(L.open_sky(np.concatenate([m['v'], a['v']]), None, np.concatenate([m['t'], h+len(m['v'])]), (m['v'], m['n'])), .10, 1)
    zone = np.zeros(len(m['v']), int)
    out = dict(colour=colour, normal=normal, parts=kinds, scale=sheet.scale, bodies={NAME: dict(mesh=L.sizes(m, (7400, 2200, 420, 80), zone), born=born, skin=born.get(D.SKIN), fam='woman')}, whole=m)
    keep.parent.mkdir(exist_ok=True)
    for old in keep.parent.glob('gown.*.pkl'):
        old.unlink()
    pickle.dump(out, open(keep, 'wb'), 4)
    return out


def ancient(m, r):
    """The one look: tall, ageless, pale ash hair close to the head."""
    m.add(r, NAME, HEAD, ('stroll',), WEAR, SKIN, HAIR, tall=1.085, build=-.25, legs=1.02, cards=False, mien=0., prints=(9, 0))
    return True
