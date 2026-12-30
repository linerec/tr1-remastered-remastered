"""What people do at the sea: enum Beach of city_people.h, in its order. run.py beach_acts OLD NEW
Section BSET of people.trp (one Set for a man and one for a woman of each) with its clips and rows; everything that was there
stays as it was, so an older program plays the old acts out of the same file. TRR_BEACH_TAKES: the folder of name_take.npz.
The motions are takes of NVIDIA Kimodo, chosen by eye and by measure; nobody typed a keyframe.
"""
import os
import sys
from pathlib import Path

import numpy as np
from scipy.ndimage import gaussian_filter1d
from scipy.spatial.transform import Rotation

import deep_acts as D
import limbs as L
import people97 as P
import people_acts as A
import people_motion as M

# name, how the body meets the ground, take, first and past the last frame at 30 a second
CUTS = [
    ('dig', 'kneel', 25, 0, 177), ('pat', 'kneel', 22, 3, 168), ('scoop', 'kneel', 20, 3, 147), ('spade', 'stand', 3, 57, 168),
    ('paddle', 'free', 7, 0, 147), ('cold', 'stand', 4, 12, 135), ('splash', 'free', 2, 0, 110), ('hopwave', 'free', 6, 0, 80),
    ('throw', 'free', 5, 0, 87), ('catch', 'free', 7, 0, 87), ('kick', 'free', 24, 40, 119), ('bowl', 'free', 7, 0, 100),
    ('bat', 'free', 6, 0, 85), ('racket', 'free', 2, 0, 95), ('kite', 'stand', 1, 21, 171), ('towel', 'stand', 4, 0, 147),
    ('dry', 'stand', 0, 24, 132), ('mallet', 'stand', 3, 24, 108), ('unfold', 'stand', 27, 0, 147), ('ice', 'stand', 2, 0, 195),
    ('skim', 'free', 0, 0, 112), ('telescope', 'stand', 0, 3, 153), ('shade', 'stand', 5, 0, 156), ('gust', 'stand', 5, 0, 177),
    ('breast', 'prone', 0, 45, 147), ('crawl', 'prone', 35, 48, 159), ('tread', 'tread', 0, 39, 171), ('floatback', 'back', 3, 3, 177),
    ('sitback', 'floor', 3, 0, 237), ('knees', 'hug', 3, 0, 237), ('recline', 'deck', 4, 0, 240), ('crab', 'kneel', 7, 0, 177),
    ('detector', 'stand', 6, 3, 192), ('row', 'hug', 22, 0, 153), ('winch', 'stand', 22, 12, 147), ('haul', 'stand', 0, 0, 177),
    ('strum', 'floor', 2, 0, 195), ('beckon', 'stand', 6, 0, 80),
    ('astride', 'saddle', 42, 0, 210), ('horn', 'stand', 33, 87, 207), ('hoist', 'stand', 33, 0, 228), ('gaze', 'stand', 36, 6, 177), ('cheer', 'stand', 33, 15, 129),
]
ONCE = {'throw', 'catch', 'kick', 'bowl', 'bat', 'racket', 'skim', 'beckon', 'hopwave', 'splash', 'unfold'}
HOW = {c[0]: c[1] for c in CUTS}
LYING = {'prone', 'back'}
DECK = 25


def eased(q, h, most=22.):
    """The flick of a throw takes a frame or two more, where a joint would turn farther than the bank can hold in one."""
    turn = np.degrees(2*np.arccos(np.clip(abs((q[1:]*q[:-1]).sum(-1)), 0, 1))).max(1)
    at = np.r_[0, np.cumsum(np.maximum(1, turn/most))]
    n = int(np.ceil(at[-1]))+1
    if n == len(q):
        return q, h
    x = np.interp(np.linspace(0, at[-1], n), at, np.arange(len(q)))
    i = np.minimum(x.astype(int), len(q)-2); f = (x-i)[:, None]
    b = q[i+1]*np.where((q[i]*q[i+1]).sum(-1, keepdims=True) < 0, -1, 1)
    return L.unit(q[i]*(1-f[..., None])+b*f[..., None]), h[i]*(1-f)+h[i+1]*f


def source(folder, soma, cut):
    """As deep_acts.source; who swims is turned by where his head is, and does not get ahead by himself."""
    name, how, take, a, b = cut
    if how not in LYING and how != 'tread':
        q, h = D.source(folder, soma, (name, None, take, a, b))
        if how == 'deck':                               # an upright chair's sitter, tipped back whole into the sling
            tip = Rotation.from_euler('x', -DECK, degrees=True).as_matrix()
            q[:, 0] = M.quat(tip@M.matrix(q)[:, 0])
            q = M.bearing(soma, M.smooth_signs(q), h, 6)
        return eased(q, h) if name in ONCE else (q, h)
    q, h, touch = M.load(folder/f'{name}_{take}.npz', soma)
    q, h, touch = q[a:b], h[a:b].copy(), touch[a:b]
    t = np.arange(len(h))
    for k in (0, 2):                                    # the way gone, as a line
        h[:, k] -= np.polyval(np.polyfit(t, h[:, k], 1), t)
    if how in LYING:
        _, p = soma.pose(M.matrix(q), h)
        d = np.median(p[:, 5]-p[:, 0], 0)
        q, h = M.turned(q, h, -np.arctan2(d[0], d[2]))
    else:
        q, h = M.turned(q, h, -np.angle(np.exp(1j*M.heading(q)).mean()))
    over = min(32, len(q)//4)
    q, h, _ = M.close(q, h, touch, over, len(q)-over, over)
    q, h = M.even(q, h, max(4*D.FPS, round(len(q)*D.FPS/M.FPS)))
    q = M.smooth_signs(q)
    s = lambda x: gaussian_filter1d(x, 1.35, axis=0, mode='wrap')
    return L.unit(s(q)), s(h)


level = D.planted


def planted(name, body, q, h):
    """Where the feet are held to. The way of the old acts for who stands; the take's own feet, never under the ground, else."""
    how = HOW.get(name)
    if how == 'saddle':                                 # the place is the seat; the feet hang
        return {}
    if how in (None, 'stand', 'chair', 'hug'):
        return level(name, body, q, h)
    g, p = body.pose(M.matrix(q), h)
    if how in LYING or how == 'tread':
        joint, want = {'prone': (3, -.07), 'back': (3, -.10), 'tread': (5, .07)}[how]
        h[:, 1] += want-p[:, joint, 1].mean()           # the place in the town is the water's surface
        return {}
    low = np.full(len(h), 9.)
    for a, b, c, toe in M.LEGS:
        low = np.minimum(low, np.minimum(p[:, c, 1]-body.j[c, 1], p[:, toe, 1]-body.j[toe, 1]))
        if how == 'kneel':
            low = np.minimum(low, p[:, b, 1]-.062)
    if how != 'floor':
        h[:, 1] -= np.percentile(low, 12 if how in ('free', 'deck') else 30)
        g, p = body.pose(M.matrix(q), h)
    goals = {}
    for a, b, c, toe in M.LEGS:
        goal, turn = p[:, c].copy(), g[:, c]
        under = np.maximum(0, np.maximum(body.j[c, 1]*(.62 if how in ('floor', 'kneel') else 1)-goal[:, 1], .02-(goal[:, 1]+(turn@body.off[toe])[:, 1])))
        goal[:, 1] += gaussian_filter1d(under, 1.5, mode='nearest' if name in ONCE else 'wrap')
        goals[c] = goal, turn
    return goals


def refit(old, new):
    folder = Path(os.environ.get('TRR_BEACH_TAKES', Path(__file__).resolve().parents[3]/'job_b_moves/takes'))
    if not M.B.SKIN.exists():
        M.B.SKIN = Path(os.environ.get('TRR_PEOPLE_SKIN', Path(__file__).resolve().parents[4]/'city_people/skin_standard.npz'))
    data = D.sections(old/'people.trp')
    if b'BSET' in data:
        print('the beach is in there already'); return
    D.ONCE |= ONCE
    D.CHAIR |= {n for n, w in HOW.items() if w == 'chair'}
    D.FLOOR |= {n for n, w in HOW.items() if w in ('floor', 'hug', 'saddle')}
    D.planted = planted
    bodies, hinge = D.read_bank(data)
    reel = M.Reel(folder, dict(zip(('man', 'woman'), bodies)))
    sets = np.zeros((len(CUTS), 2), A.SET)
    first = len(data[b'CLIP'])
    for i, cut in enumerate(CUTS):
        q, h = source(folder, reel.soma, cut)
        for sex, body in enumerate(bodies):
            b = D.piece(cut[0], body, reel.soma, hinge, q.copy(), h.copy())
            s = sets[i, sex]
            s['clip'][0] = first+reel.add((cut[0], sex), b, body)
            s['n'], s['how'], s['rest'], s['own'] = 1, 2 if cut[0] in ONCE else 1, 0, 1
        print(cut[0], len(q), flush=True)
    rows, clips = reel.done(P.CLIP)
    clips['row'] += len(data[b'MOVE'])//32
    assert int(clips[-1]['row'])+len(reel.rows[-1])+2091 <= 131072
    changes = {t: np.concatenate([data[t], e.reshape(-1).view(data[t].dtype)]) for t, e in ((b'MOVE', rows), (b'CLIP', clips))}
    new.mkdir(parents=True, exist_ok=True)
    out = new/'people.trp'
    assert out.resolve() != (old/'people.trp').resolve()
    P.write(out, [(t, changes.get(t, a)) for t, a in data.items()]+[(b'BSET', sets.reshape(-1))])
    check = D.sections(out)
    for t, a in data.items():
        assert check[t][:len(a)].tobytes() == a.tobytes(), t
    print(f'Beach: {len(CUTS)} acts, {len(clips)} clips, {len(rows)} rows')


if __name__ == '__main__':
    refit(Path(sys.argv[1]), Path(sys.argv[2]))
