"""One layer of the pictures and the meshes that use it: a body or two, or a head with its hair."""
import hashlib
import pickle
from pathlib import Path

import numba as nb
import numpy as np
from scipy import ndimage
from scipy.spatial import cKDTree

import people_atlas as A
import people_cloth as C
import people_cut as K
import people_dye as D
import people_face as F
import people_press as P
import people_tailor as J
import people_things as G
import people_wardrobe as R
import rocketbox as X

BODY_SIZES, HEAD_SIZES, HAIR_SIZES = (5200, 1500, 360, 70), (3700, 1000, 200, 36), (2400, 620, 150)
HOODS = {'Male_Adult_18'}
CUTS = ('long', 'school')                                   # people_tailor.py makes them
OVER = {'Female_Adult_06': ('Female_Adult_06', 'Medical_Female_02', 'Female_Adult_09', 'Medical_Female_03')}
MOVES = ('AU_45_Blink', 'AK_25_JawOpen', 'AA_VI_13_O', 'smile', 'AU_04_BrowLowerer', 'AU_01_InnerBrowRaiser', 'AU_02_OuterBrowRaiser', 'tight',
         'AU_05_UpperLidRaiser', 'sneer'), ('AU_61_EyesTurnLeft', 'AU_63_EyesUp')


# ------------------------------------------------------------------------------------------------- where little sky gets in
@nb.njit(cache=True)
def _depth(p, t, n, z):
    for k in range(len(t)):
        a, b, c = p[t[k, 0]], p[t[k, 1]], p[t[k, 2]]
        d = (b[0]-a[0])*(c[1]-a[1])-(c[0]-a[0])*(b[1]-a[1])
        if abs(d) < 1e-12:
            continue
        for j in range(max(0, int(min(a[1], b[1], c[1]))), min(n-1, int(max(a[1], b[1], c[1])))+1):
            for i in range(max(0, int(min(a[0], b[0], c[0]))), min(n-1, int(max(a[0], b[0], c[0])))+1):
                px, py = i+.5, j+.5
                u = ((b[0]-px)*(c[1]-py)-(c[0]-px)*(b[1]-py))/d
                v = ((c[0]-px)*(a[1]-py)-(a[0]-px)*(c[1]-py))/d
                if u < 0 or v < 0 or u+v > 1:
                    continue
                e = u*a[2]+v*b[2]+(1-u-v)*c[2]
                if e > z[j, i]:
                    z[j, i] = e


def open_sky(v, n, t, asked=None, rays=72, size=420):
    """For each corner (of asked, or all) how much of the sky over its own surface it sees, 0..1."""
    q, m = (v, n) if asked is None else asked
    got, all_ = np.zeros(len(q)), np.zeros(len(q))
    g = (1+5**.5)/2
    lo, hi = v.min(0)-.02, v.max(0)+.02
    mid, r = (lo+hi)/2, np.linalg.norm(hi-lo)/2
    for i in range(rays):
        y = 1-2*(i+.5)/rays
        if y < -.35:
            continue
        a = 2*np.pi*i/g
        d = np.array([np.cos(a)*np.sqrt(1-y*y), y, np.sin(a)*np.sqrt(1-y*y)])
        x = np.cross(d, [0, 0, 1.] if abs(d[2]) < .9 else [1., 0, 0])
        x /= np.linalg.norm(x)
        B = np.stack([x, np.cross(d, x), d])
        p = (v-mid)@B.T
        p[:, :2] = (p[:, :2]/r*.5+.5)*size
        z = np.full((size, size), -1e9)
        _depth(p, t, size, z)
        w = np.maximum(m@d, 0)*(1.15 if y > 0 else .55)
        e = (q+m*.006-mid)@B.T
        ij = np.clip((e[:, :2]/r*.5+.5)*size, 0, size-1).astype(int)
        got += w*(e[:, 2] > z[ij[:, 1], ij[:, 0]]-.007)
        all_ += w
    return got/np.maximum(all_, 1e-6)


# ------------------------------------------------------------------------------------------------- meshes
def sizes(m, counts, zone, moves=None, keep=.12):
    """A mesh in fewer and fewer triangles: v n uv w ao t zone, and the moves of the face for the first two."""
    a = np.concatenate([m['n']*keep, m['uv']*.5, (zone[:, None] == np.arange(3))*.05], 1)
    rim = np.abs(m['g']) < 1e-5 if 'g' in m else None
    out, faces = [], []
    for k, c in enumerate(counts):
        t = m['t']
        lock = rim if k < 2 else None                       # the cut stays where it is
        if len(t) > c:
            for ease, o in ((1, 0), (.3, 0), (.1, 0), (.1, 32)):
                t = C.fewer(m['v'], m['t'], a*ease, 1., c, options=o, lock=lock)
                if len(t) <= c*1.25:
                    break
        u = np.unique(t)
        out.append(G.take(m['v'], m['n'], m['uv'], m['w'], m['ao'], t, zone))
        if moves is not None and k < 2:
            faces.append(moves[u])
    return (out, faces) if moves is not None else out


def isles_of(uv, t, of, k, own=None, fix=None):
    p = A.pieces_of(uv, t) if own is None else own
    return [dict(uv=uv, t=t[p == i], k=k, of=of, **(dict(fix=fix[i]) if fix and i in fix else {})) for i in range(p.max()+1)]


def relaid(m, sheet, first, n):
    """The mesh with its corners where the islands first..first+n of a sheet went."""
    uv, seen = m['uv'].copy(), np.zeros(len(m['uv']), bool)
    for i in range(first, first+n):
        u = np.unique(sheet.items[i]['t'])
        assert not seen[u].any()
        seen[u] = True
        uv[u] = sheet.move(i, m['uv'][u])
    return dict(m, uv=np.clip(uv, 0, 1))


class Shop:
    """The avatars, cut apart; what is worked out is kept in the work folder under a name that changes with this code."""

    def __init__(self, work, names):
        self.work = Path(work)
        self.names = sorted(set(names) | set(K.FULL.values()) | set(F.BALD.values()))
        self.a = {n: X.avatar(n, work) for n in self.names}
        self.rings = K.Rings(self.a)
        import inspect
        here = Path(__file__).parent
        text = lambda *q: ''.join(inspect.getsource(f) for f in q)
        shared = ' '.join(self.names)+text(open_sky, sizes, isles_of, relaid, Shop.apart, Shop.face)+''.join((here/f'{f}.py').read_text() for f in ('people_atlas', 'people_cut', 'people_face', 'rocketbox'))
        cloth = ''.join((here/f'{f}.py').read_text() for f in ('people_dye', 'people_tailor'))
        self.mark = {k: hashlib.sha1((shared+t).encode()).hexdigest()[:10] for k, t in dict(
            head=text(Shop.head, parted, face_moves, few_cards), body=cloth+text(Shop.bodies, under_skirt), gear=cloth+(here/'people_gear.py').read_text()).items()}
        self.recipe = lambda key: hashlib.sha1(repr([(b, R.BODIES.get(b.split('+')[0]), R.PLAIN.get(b.split('+')[0])) for b in key.split('|')]).encode()).hexdigest()[:6]

    def kept(self, key, make):
        what, _, who = key.partition('.')
        mark = self.mark[what]+(self.recipe(who) if what == 'body' else '')
        key = key.split('|')[0]
        p = self.work/'layers'/f'{key}.{mark}.pkl'
        if p.exists():
            return pickle.load(open(p, 'rb'))
        q = make()
        p.parent.mkdir(exist_ok=True)
        for old in p.parent.glob(f'{key}.*.pkl'):
            old.unlink()
        pickle.dump(q, open(p, 'wb'), 4)
        return q

    def apart(self, name):
        fam = K.family(name)
        return K.apart(self.a[name], self.rings, self.a[K.FULL[fam]], name in ('Female_Adult_06', 'Female_Child_02'))

    def face(self, name, p=None):
        fam = K.family(name)
        p = p or self.apart(name)
        return F.Face(self.a[name], p['head'], self.rings.neck[fam], F.bare_head(self.a[F.BALD[fam]])).wash()

    # ---------------------------------------------------------------------------------------------- a head
    def head(self, name, old=None, kin=(), much=1.):
        """kin: (whose bones a cousin has under the same skin, how much of them)."""
        a, p = self.a[name], self.apart(name)
        if name in OVER:                                    # a scarf lies over whatever coat it is worn with
            under = K.Under([self.a[n] for n in OVER[name]], True)
            for k in ('head', 'cards'):
                if k in p:
                    m = p[k]
                    low = C.ease(a['j'][4, 1]+.02-m['v'][:, 1], 0, .05)[:, None]
                    m['v'] = m['v']+(under.over(m['v'], m['t'], .012 if k == 'head' else .014, 8)-m['v'])*low
        f = self.face(name, p)
        if old:
            f.age(self.face(old), much)
        m = p['head']
        items = []
        weight = {F.SKIN: 1., F.EYE: 1.5, F.MOUTH: .55, F.HAIR: .70}
        own = np.zeros(len(m['t']), int)
        n = 0
        for i in range(f.isle.max()+1):
            for tag in np.unique(f.tag[f.isle == i]):
                q = (f.isle == i) & (f.tag == tag)
                own[q] = n
                n += 1
                items.append(dict(uv=m['uv'], t=m['t'][q], k=weight[int(tag)], of='head', tag=int(tag)))
        big = int(np.argmax([np.prod(np.ptp(i['uv'][i['t'].ravel()], axis=0)) for i in items]))
        wide = np.ptp(items[big]['uv'][items[big]['t'].ravel(), 0])
        items[big]['fix'] = min(1.02, .975/wide)
        # Corners that belong to two items get one each.
        m, items = parted(m, items)
        cards = p.get('cards')
        k0 = len(items)
        if cards is not None:
            items += isles_of(cards['uv'], cards['t'], 'cards', .48)
        sheet = A.Sheet(items, 1024)
        light = np.where(np.isin(f.kind, (F.EYE, F.MOUTH))[..., None], f.c, f.w/4)
        pictures = {'head': np.dstack([light, f.mask])}
        flat = {'head': f.n}
        if cards is not None:
            q = f.washed_cards
            pictures['cards'] = np.dstack([P.smaller(q, 1024)[..., :3]/4, P.smaller(q, 1024)[..., 3]]) if q.shape[0] == q.shape[1] else np.dstack([q[..., :3]/4, q[..., 3]])
            c = pictures['cards']
            h = ndimage.gaussian_filter(np.sqrt(c[..., :3].mean(-1)), 1.2)
            flat['cards'] = np.clip(np.stack([.5-np.gradient(h, axis=1)*2.2, .5+np.gradient(h, axis=0)*2.2], -1), 0, 1).astype(np.float32)
        colour = sheet.bake(pictures)
        colour[..., :3] = np.sqrt(np.clip(colour[..., :3], 0, 1))
        normal = sheet.bake(flat, size=512)
        is_card = np.isin(sheet.own, np.arange(k0, len(items)))
        head = relaid(m, sheet, 0, k0)
        zone = np.zeros(len(head['v']), int)
        for i, it in enumerate(items[:k0]):
            zone[np.unique(it['t'])] = {F.EYE: 1, F.MOUTH: 2}.get(int(it['tag']), 0)
        ball = zone == 1
        # Shade under the chin and in the ears; the figure's own body stands under the head for it.
        sv = np.concatenate([p['head']['v'], a['v']])
        st = np.concatenate([p['head']['t'], a['t'][a['part'][a['t'][:, 0]] == 0]+len(p['head']['v'])])
        head['ao'] = np.clip(open_sky(sv, None, st, (head['v'], head['n'])), .12, 1)
        head['ao'][ball] = np.maximum(head['ao'][ball], .75)
        out = dict(name=name, colour=colour, normal=normal, cards=is_card, skin=f.skin, hair=f.hair, bald=f.bald, fam=K.family(name))
        out['head'], out['moves'] = sizes(head, HEAD_SIZES, zone, face_moves(head['moves'], ball))
        out['kin'] = []
        f.m = m                                             # corners are doubled now
        for other, share in kin:
            v, n = F.like(dict(head, uv=m['uv']), f, self.face(other), share)
            out['kin'].append(sizes(dict(head, v=v, n=n), HEAD_SIZES, zone, face_moves(head['moves'], ball)))
        if cards is not None:
            cards = relaid(cards, sheet, k0, len(items)-k0)
            # Cards shade as the head under them does, or each would show as a pane of its own.
            i = cKDTree(p['head']['v']).query(cards['v'], k=6)[1]
            n_ = p['head']['n'][i].mean(1)
            out_ = cards['v']-p['head']['v'][i].mean(1)
            q = n_/np.maximum(np.linalg.norm(n_, axis=1, keepdims=True), 1e-6)*.8+out_/np.maximum(np.linalg.norm(out_, axis=1, keepdims=True), 1e-6)*.2
            cards['n'] = q/np.maximum(np.linalg.norm(q, axis=1, keepdims=True), 1e-6)
            cards['ao'] = np.clip(.45+.55*open_sky(sv, None, st, (cards['v']+cards['n']*.006, cards['n'])), .2, 1)
            out['hair_mesh'] = few_cards(cards, HAIR_SIZES)
        return out

    # ---------------------------------------------------------------------------------------------- a body, or two
    def bodies(self, names):
        items, meshes, cloths = [], [], {}
        for key in names:
            name, _, how = key.partition('+')
            if how in CUTS:                                 # the same cloth, let down or resoled
                continue
            r = R.BODIES[name]
            if how == 'plain':
                r = dict(r, clean=[*r['clean'], *R.PLAIN[name]], more={k: v for k, v in r['more'].items() if k != 'asis'})
            a, p = self.a[name], self.apart(name)
            cloth = D.Cloth(a)
            R.tidy(cloth, r)
            ids = R.find(cloth, r)
            if r['more'].get('bands'):                      # its white bands left their light on the blue beside them
                ids, at = D.hemmed(ids, cloth.seen)
                w, born = D.washed(cloth.c, ids, cloth.seen, hue=.0)
                w = w[at]
            else:
                w, born = D.washed(cloth.c, ids, cloth.seen)
                if r['edge']:
                    ids, at = D.hemmed(ids, cloth.seen, r['edge'], (D.OUTER, D.INNER))
                    w = np.where((ids == D.OUTER)[..., None], w[at], w)
            m = p['body']
            if name in HOODS:                               # room for hair
                m['v'] = m['v']+m['n']*(.010*C.ease(m['v'][:, 1], a['j'][5, 1]+.02, a['j'][5, 1]+.10))[:, None]
            t = m['t'][~(R.dropped(a, r) | under_skirt(a))]
            m = dict(m, t=t)
            q = isles_of(m['uv'], m['t'], key, 1.)
            at = len(items)
            items += q
            meshes.append((key, 'body', m, at, len(q)))
            cloths[key] = cloth, ids, w, born, a
            if 'stump' in p:
                f = self.face(name, p)
                q = isles_of(p['stump']['uv'], p['stump']['t'], key+'/neck', .42)
                at = len(items)
                items += q
                meshes.append((key, 'neck', p['stump'], at, len(q)))
                clean = K.FULL[K.family(name)]
                cloths[key+'/neck'] = f, f.below(p['stump'], self.face(clean) if clean != name else None)
        sheet = A.Sheet(items, 1024)
        light, parts, flat = {}, {}, {}
        for key, c in cloths.items():
            if key.endswith('/neck'):
                f, w = c
                light[key] = np.dstack([w/4, np.full(w.shape[:2], .3, np.float32)])
                parts[key] = np.full((8, 8), D.SKIN)
                flat[key] = f.n
            else:
                cloth, ids, w, born, a = c
                washed = np.isin(ids, list(born))[..., None]
                light[key] = np.dstack([np.where(washed, w/4, cloth.c), cloth.g])
                parts[key] = ids
                flat[key] = cloth.n
        colour = sheet.bake(light)
        colour[..., :3] = np.sqrt(np.clip(colour[..., :3], 0, 1))
        out = dict(colour=colour, normal=sheet.bake(flat, size=512), parts=sheet.bake(parts, 'kind', 512).astype('u1'), bodies={}, scale=sheet.scale)
        for key in names:
            base, _, how = key.partition('+')
            base = base if how in CUTS else key
            a = cloths[base][4]
            ms = []
            for k, what, m, at, n in meshes:
                if k == base:
                    if what == 'body' and base in J.LENGTH and (how == 'long' or J.LENGTH[base][0] == D.LEGS or base == 'Female_Adult_11'):
                        m = J.longer(m, cloths[base][1], base, a['j'], how == 'long')
                    if what == 'body' and how == 'school':
                        m = J.flat_shoes(m, cloths[base][1], a['j'], base)
                    ms.append(relaid(m, sheet, at, n))
            wide = max(m['w'].shape[1] for m in ms)
            m = K.joined(*[dict(m, w=np.pad(m['w'], ((0, 0), (0, wide-m['w'].shape[1])))) for m in ms])
            v, t = a['v'], a['t'][np.isin(a['part'][a['t'][:, 0]], (0, 1))]
            if how in CUTS:                                 # its own hem shades it now, and the old head
                h = a['t'][a['part'][a['t'][:, 0]] == 1]
                v, t = np.concatenate([m['v'], a['v']]), np.concatenate([m['t'], h+len(m['v'])])
            m['ao'] = np.clip(open_sky(v, None, t, (m['v'], m['n'])), .10, 1)
            zone = np.zeros(len(m['v']), int)
            out['bodies'][key] = dict(mesh=sizes(m, BODY_SIZES, zone), born=cloths[base][3], skin=cloths[base][3].get(D.SKIN), fam=K.family(base))
        return out


def under_skirt(a):
    """Which triangles of the body lie out of sight up a skirt: the tops of legs that would come through it in a stride."""
    v, hip = a['v'], a['j'][22:30, 1].max()
    t = a['t'][a['part'][a['t'][:, 0]] == 0]
    m = v[t]
    front = (m[..., 0].min(1) < 0) & (m[..., 0].max(1) > 0) & (m[..., 2].mean(1) > 0)
    hem = m[front][..., 1].mean(1).min()
    if hem > .75*hip:
        return np.zeros(len(t), bool)
    dark = open_sky(v, None, a['t'][np.isin(a['part'][a['t'][:, 0]], (0, 1))], (v, a['n']))[t].max(1) < .06
    return dark & (m[..., 1].min(1) > hem+.05) & (m[..., 1].max(1) < hip-.02)


def parted(m, items):
    """Corners used by two items are doubled so that each lies in one picture place."""
    keep, new, at = [], [], 0
    for it in items:
        u = np.unique(it['t'])
        back = np.zeros(len(m['v']), int)
        back[u] = np.arange(len(u))+at
        new.append(dict(it, t=back[it['t']]))
        keep.append(u)
        at += len(u)
    k = np.concatenate(keep)
    q = {x: m[x][k] for x in ('v', 'n', 'uv', 'w', 'g')}
    q['moves'] = {n: d[k] for n, d in m['moves'].items()}
    q['t'] = np.concatenate([i['t'] for i in new])
    for i in new:
        i['uv'] = q['uv']
    return q, new


def face_moves(s, eye):
    s = dict(s)
    none = np.zeros((len(eye), 3))
    # So much of each that lips stay closed over half a smile and part at a whole one.
    s['smile'] = s.get('AU_12_LipCornerPuller', none)+.6*s.get('AU_06_CheekRaiser', none)+.35*s.get('HB_07_MouthSmile', none)
    s['tight'] = s.get('AU_15_LipCornerDepressor', none)+.8*s.get('AA_VI_01_PP', none)         # corners down, lips pressed together
    s['sneer'] = s.get('AU_09_NoseWrinkler', none)+.6*s.get('AU_10_UpperLipRaiser', none)
    d = np.stack([s.get(k, none) for k in MOVES[0]], 1)
    e = np.stack([s.get(k, none) for k in MOVES[1]], 1)/.45           # the shapes turn the eyes by about so much
    d[eye] = 0
    d[eye, :2] = e[eye]
    return d


def few_cards(m, counts):
    """Hair cards in three sizes: smaller ones leave out the small cards and simplify the rest."""
    at = K.welded(m['v'], m['t'])
    l = C.pieces(at[m['t']], at.max()+1)[at][m['t'][:, 0]]
    v = m['v'][m['t']]
    size = np.linalg.norm(np.cross(v[:, 1]-v[:, 0], v[:, 2]-v[:, 0]), axis=1)
    area = np.bincount(l, size)
    order = np.argsort(-area)
    share = np.cumsum(area[order])/area.sum()
    zone = np.zeros(len(m['v']), int)
    out = []
    for k, c in enumerate(counts):
        q = order[:np.searchsorted(share, (1., .96, .86)[k])+1]
        t = m['t'][np.isin(l, q)]
        a = np.concatenate([m['n']*.05, m['uv']*.3], 1)
        if len(t) > c:
            s = C.fewer(m['v'], t, a, 1., c)
            if len(s) > c*1.3:
                s = C.fewer(m['v'], t, a*.2, 1., c)
            t = s
        out.append(G.take(m['v'], m['n'], m['uv'], m['w'], m['ao'], t, zone))
    return out
