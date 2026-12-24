"""Let down, taken in, resoled: clothes of the pack made into what people wore in 1997 without another picture. A coat goes to
the calf, a skirt nearly so, a court shoe loses its heel. The mesh is stretched where the garment hangs, and hangs then
from the joints people_things.py calls SKIRT, which the legs push and never come through."""
import numpy as np
from scipy.spatial import cKDTree

import people_cloth as C
import people_dye as D
import people_things as G

ARMS = [7, 8, 9, 10, 11, 12, 13, 15, 16, 17, 18, 19, 20, 21]
LENGTH = {                                                  # which part of a body, down to where, how much wider there
    'Medical_Male_03': (D.OUTER, .33, .20), 'Medical_Female_02': (D.OUTER, .36, .16), 'Female_Adult_09': (D.OUTER, .42, .12), 'Female_Adult_02': (D.LEGS, .27, .34), 'Business_Female_03': (D.LEGS, .31, .20),
    'Female_Adult_15': (D.LEGS, .29, .32), 'Female_Adult_11': (D.OUTER, .30, .34),
}
HEELS = {'Female_Adult_02': (.050, -.03, .06), 'Business_Female_03': (.070, -.02, .075)}     # how high, and where along the foot it begins and ends to fall


def part_of(m, ids):
    """Which garment each triangle and each corner is of; ids: the picture that says it."""
    h, w = ids.shape
    tri = np.zeros((len(m['t']), 8))
    for b in ((1/3, 1/3, 1/3), (.6, .2, .2), (.2, .6, .2), (.2, .2, .6)):
        uv = (m['uv'][m['t']]*np.array(b)[None, :, None]).sum(1)
        k = ids[np.clip((uv[:, 1]*h).astype(int), 0, h-1), np.clip((uv[:, 0]*w).astype(int), 0, w-1)]
        np.add.at(tri, (np.arange(len(tri)), k), 1)
    # A speck of another colour is no other garment: what lies round it decides.
    at = same_place(m['v'])
    for _ in range(4):
        votes = np.zeros((at.max()+1, 8))
        for c in range(3):
            np.add.at(votes, at[m['t'][:, c]], tri/tri.sum(1, keepdims=True))
        tri = tri/tri.sum(1, keepdims=True)*1.2+votes[at[m['t']]].sum(1)/np.maximum(votes[at[m['t']]].sum((1, 2))[:, None], 1e-6)
    votes = np.zeros((len(m['v']), 8))
    for c in range(3):
        np.add.at(votes, m['t'][:, c], tri)
    return tri.argmax(1), votes.argmax(1)


def same_place(v):
    _, at = np.unique(np.rint(v*5000).astype(int), axis=0, return_inverse=True)
    return at.ravel()


def longer(m, ids, name, j, down=True):
    """A coat or a skirt let down to its new hem; or as it is, but hanging from its own joints."""
    part, hem, wide = LENGTH[name]
    v, w = m['v'].copy(), np.concatenate([m['w'], np.zeros((len(m['v']), G.SLOTS-m['w'].shape[1]))], 1)
    tri, own = part_of(m, ids)
    waist = j[22:30, 1].max()+.03
    mine = np.zeros(len(v), bool)
    mine[m['t'][tri == part]] = True
    mine &= w[:, ARMS].sum(1) < .3
    for _ in range(3):                                      # a pocket or a seam of another tone lies in the same surface
        i = np.flatnonzero(mine & (v[:, 1] < waist+.05))
        o = np.flatnonzero(~mine & (v[:, 1] < waist+.05) & (w[:, ARMS].sum(1) < .3))
        if not len(o):
            break
        e, k = cKDTree(v[i]).query(v[o], k=3)
        off = np.abs(((v[o][:, None]-v[i[k]])*m['n'][i[k]]).sum(2)).max(1)
        face = (m['n'][o][:, None]*m['n'][i[k]]).sum(2)
        mine[o[(e[:, 0] < .05) & (own[o] != D.SKIN) & (off < .007) & (face.min(1) > .75) | (e[:, 0] < .06) & (off < .022) & (face.max(1) < -.5)]] = True      # and its lining
    at = same_place(v)                                      # corners that lie together stay together
    mine = (np.bincount(at, mine)[at] > 0) & (v[:, 1] < waist)
    old = v[mine, 1].min()
    if not down:
        hem, wide = old, .03
    far = (waist-v[:, 1])/(waist-old)                       # 0 at the waist, 1 at the hem
    mid = np.array([0, 0, v[mine][:, 2].mean()])
    s = np.where(mine, np.clip(far, 0, 1), 0)
    k = (waist-hem)/(waist-old)
    v[:, 1] = np.where(mine, waist-(waist-v[:, 1])*k, v[:, 1])
    grow = 1+wide*s**1.3
    v[:, 0] = v[:, 0]*grow
    v[:, 2] = mid[2]+(v[:, 2]-mid[2])*grow
    n = m['n'].copy()
    n[mine, 1] /= k
    n[mine] /= np.maximum(np.linalg.norm(n[mine], axis=1, keepdims=True), 1e-6)
    left = C.ease(v[:, 0], -.11, .11)
    front = C.ease(v[:, 2]-mid[2], -.06, .06)
    hang = C.ease(waist-v[:, 1], .02, .26)
    new = np.zeros_like(w)
    new[:, 0] = 1-hang
    for (side, face), slot in G.SKIRT.items():
        new[:, slot] = hang*(left if side == 'Left' else 1-left)*(front if face == 'front' else 1-front)
    w = np.where(mine[:, None], new, w)
    # The legs inside: where nobody sees them they are left out.
    t = m['t']
    inside = (tri != part) & (v[t][..., 1].min(1) > hem+.10) & (v[t][..., 1].max(1) < waist-.10) if part == D.LEGS or name == 'Female_Adult_11' else np.zeros(len(t), bool)
    inside &= w[t][:, :, ARMS].sum((1, 2)) < .5
    return dict(m, v=v, n=n, w=w, t=t[~inside])


def flat_shoes(m, ids, j, name):
    """A foot let down from its heel. The pack's women all have their ankles in one place whatever they stand on, so the
    foot under it is lengthened by what the heel was high, and the heel itself goes into the sole. Toes are covered."""
    high, breast, ball = HEELS[name]
    v, uv = m['v'].copy(), m['uv'].copy()
    tri, own = part_of(m, ids)
    ahead = (j[25]-j[24])*[1, 0, 1]
    ahead /= np.linalg.norm(ahead)
    side = np.where(v[:, :1] > 0, 1, -1)
    along = ((v*np.hstack([side, side*0+1, side*0+1]))-j[24])@ahead
    up = high*(1-C.ease(along, breast, ball))
    v[:, 1] = np.where(v[:, 1] < .30, np.maximum(v[:, 1]-up*(1-C.ease(v[:, 1], high+.055, .25)), np.minimum(v[:, 1], 0)), v[:, 1])
    t = m['t'].copy()
    toes = (tri == D.SKIN) & (along[t].min(1) > .10) & (m['v'][t][..., 1].max(1) < .032)
    out = dict(m, v=v, t=t)
    if toes.any():
        shoe = np.flatnonzero((own == D.SHOES) & (along > .10) & (m['v'][:, 1] > .02) & (m['v'][:, 1] < .04))
        c = t[toes].ravel()
        for k in ('v', 'n', 'w'):
            out[k] = np.concatenate([out[k], out[k][c]])
        out['uv'] = np.concatenate([uv, np.repeat(uv[shoe[:1]], len(c), 0)])
        if 'g' in m:
            out['g'] = np.concatenate([m['g'], m['g'][c]])
        if m.get('moves'):
            out['moves'] = {k: np.concatenate([d, d[c]]) for k, d in m['moves'].items()}
        t[toes] = np.arange(len(c)).reshape(-1, 3)+len(v)
    return out
