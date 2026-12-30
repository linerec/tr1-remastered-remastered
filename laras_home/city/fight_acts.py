"""Blows, wounds, fear and fondness: the bank "fight" of people.trp. run.py fight_acts OLD NEW
FNAM: names, 32 bytes each. FSET: one Set for a man and one for a woman of each name, `how` 1 on and on, 2 once. Its clips and rows
stand behind the others; the row of joint 31 says how far whoever moves them has to go (ahead, right), over the whole clip.
Everything that was there stays as it was. TRR_FIGHT_TAKES: the folder of name_take.npz.
The motions are takes of NVIDIA Kimodo, chosen by eye and by measure; nobody typed a keyframe.
"""
import os
import sys
from pathlib import Path

import numpy as np
from scipy.ndimage import gaussian_filter1d, maximum_filter1d
from scipy.spatial.transform import Rotation

import beach_acts as B
import deep_acts as D
import limbs as L
import people97 as P
import people_acts as A
import people_motion as M

# name, take, first and past the last frame at 30 a second, how it goes, how it ends
#   how: once; loop (on the spot); walk (round, and gets somewhere). ends: stand (goes over into standing), as (as the take has it)
from fight_cuts import CUTS

RADIUS = np.full(30, .035)                                  # how thick he is round each joint, for lying on the ground
for joints, r in (((0,), .105), ((1, 2, 3), .10), ((4,), .06), ((5,), .085), ((6, 14), .06), ((7, 15), .05), ((8, 16), .042), ((22, 26), .09), ((23, 27), .058), ((24, 28), .05), ((25, 29), .025)):
    RADIUS[list(joints)] = r


def source(folder, soma, cut):
    name, take, a, b, how, ends = cut
    q, h, touch = M.load(folder/f'{name}_{take}.npz', soma)
    b = min(b, len(q))
    q, h, touch = q[a:b], h[a:b].copy(), touch[a:b]
    if how == 'walk':
        go = h[-1]-h[0]
        q, h = M.turned(q, h, -np.arctan2(go[0], go[2]))
    elif how == 'loop':
        q, h = M.turned(q, h, -np.angle(np.exp(1j*M.heading(q)).mean()))
    else:
        q, h = M.turned(q, h, -np.angle(np.exp(1j*M.heading(q[:4])).mean()))
    h -= h[0]*[1, 0, 1]
    way = None
    if how == 'walk':
        t = np.arange(len(h))
        v = np.polyfit(t, h[:, 2], 1)[0]
        h[:, 0] -= np.polyval(np.polyfit(t, h[:, 0], 1), t)
        h[:, 2] -= np.polyval(np.polyfit(t, h[:, 2], 1), t)
        over = min(24, len(q)//4)
        q, h, _ = M.close(q, h, touch, over, len(q)-over, over)
        way = v*np.arange(len(q))[:, None]*[0, 0, 1.]
    elif how == 'loop':
        h -= h.mean(0)*[1, 0, 1]
        over = min(32, len(q)//4)
        q, h, _ = M.close(q, h, touch, over, len(q)-over, over)
    q = M.smooth_signs(q)
    mode, wide = ('nearest', .7) if how == 'once' else ('wrap', 1.3)
    s = lambda x: gaussian_filter1d(x, wide, axis=0, mode=mode)
    q, h = L.unit(s(q)), s(h)
    if how == 'once':
        n = len(q)
        q, h = B.eased(q, h)
        way = gaussian_filter1d(h, 2.5, axis=0, mode='nearest')*[1, 0, 1]
        way -= way[0]
        h = h-way
    return q, h, way


def ground(body, q, h, how):
    """Nothing of him under the ground: who lies rests on what he is thick there. The feet of who stands stay where the take has them."""
    g, p = body.pose(M.matrix(q), h)
    lift = (RADIUS[:p.shape[1]]-p[:, :30, 1])[:, :]
    foot = [c for leg in M.LEGS for c in leg[2:]]
    for c in foot:
        lift[:, c] = body.j[c, 1]*.8-p[:, c, 1]
    upright = p[:, 0, 1] > .62*body.j[0, 1]
    need = np.where(upright, lift[:, foot].max(1), lift.max(1))
    need = np.where(upright, np.clip(need, -.06, .2), np.clip(need, -.12, .3))
    need = gaussian_filter1d(need, 3, mode='nearest' if how == 'once' else 'wrap')
    h[:, 1] += need
    g, p = body.pose(M.matrix(q), h)
    if how == 'once':                                       # a fast fall: the smoothing above leaves him in the ground for a moment
        deep = np.maximum(0, (RADIUS*.7-p[:, :30, 1]).max(1))*(p[:, 0, 1] < .8*body.j[0, 1])
        h[:, 1] += gaussian_filter1d(maximum_filter1d(deep, 9), 2, mode='nearest')
        g, p = body.pose(M.matrix(q), h)
    goals = {}
    for a, b, c, toe in M.LEGS:
        goal, turn = p[:, c].copy(), g[:, c]
        under = np.maximum(0, np.maximum(body.j[c, 1]*.62-goal[:, 1], .02-(goal[:, 1]+(turn@body.off[toe])[:, 1])))
        goal[:, 1] += gaussian_filter1d(under, 1.2, mode='nearest' if how == 'once' else 'wrap')
        goals[c] = goal, turn
    return goals if upright.mean() > .1 else None           # who only lies keeps his legs as the take has them


def piece(cut, body, soma, hinge, source_q, source_h, way):
    name, _, _, _, how, ends = cut
    loop = how != 'once'
    g, _ = soma.pose(M.matrix(source_q), source_h)
    q = M.smooth_signs(M.quat(body.turns(g@M.biped(soma, body))))
    k = M.leg_of(body)/M.leg_of(soma)
    h = source_h*k+[0, body.ankle-soma.j[24, 1]*k, 0]
    h += (body.j[0]-body.j[[22, 26]].mean(0)-(soma.j[0]-soma.j[[22, 26]].mean(0))*k)*[1, 1, 1]
    if ends == 'stand':
        t = len(q)-1-np.arange(len(q))
        f = M.smoothstep(np.minimum(1, t/16))
        q = M.mix(np.broadcast_to(body.still[None, :30], q.shape).copy(), q, f[:, None, None])
        h = h*f[:, None]+body.still[30, :3]*2*body.like*(1-f[:, None])
    goals = ground(body, q, h, how)
    if goals is not None:
        q = D.hinge_fit(body, hinge, q, h, goals)
    g, p = body.pose(M.matrix(q), h)
    for hand in (9, 17):
        u, v = L.unit(p[:, hand]-p[:, hand-1]), L.unit(p[:, hand+1]-p[:, hand])
        angle = np.arccos(np.clip(L.dot(u, v)[:, 0], -1, 1))
        turn = L.about(L.unit(np.cross(v, u)), np.maximum(0, angle-np.radians(L.WRIST-3)))
        q[:, hand] = M.quat(g[:, hand-1].transpose(0, 2, 1)@turn@g[:, hand])
    q = M.smooth_signs(L.mend(q, body.off, hinge))
    for j in (24, 28):                                      # a foot that is dragged lies on either side of straight: it goes over slowly
        step = np.degrees(2*np.arccos(np.clip(abs((q[1:, j]*q[:-1, j]).sum(-1)), 0, 1)))
        if step.max() > 24:
            rest = q[np.argmin(np.r_[step, 0]), j]
            f = gaussian_filter1d(maximum_filter1d((np.r_[step, step[-1]] > 14).astype(float), 21), 5)[:, None]
            q[:, j] = L.unit(gaussian_filter1d(M.mix(q[:, j], np.broadcast_to(rest, q[:, j].shape), np.minimum(1, f*1.2)), 1.5, axis=0, mode='nearest' if how == 'once' else 'wrap'))
    for j in (23, 27):                                      # a knee that is all but straight in the crawl
        for _ in range(4):
            step = np.degrees(2*np.arccos(np.clip(abs((q[1:, j]*q[:-1, j]).sum(-1)), 0, 1)))
            if step.max() < 20:
                break
            f = np.minimum(1, gaussian_filter1d(maximum_filter1d((np.r_[step, step[-1]] > 14).astype(float), 13), 3)*1.2)[:, None]
            s = M.smooth_signs(q[:, j:j+1])[:, 0]
            q[:, j] = L.unit(s*(1-f)+f*gaussian_filter1d(s, 3, axis=0, mode='nearest' if how == 'once' else 'wrap'))
    q = M.smooth_signs(q)
    if not loop:                                            # the last word: nothing of him in the ground
        p = body.pose(M.matrix(q), h)[1]
        deep = np.maximum(0, .02-p[:, :30, 1].min(1))
        if deep.max() > .02:
            h[:, 1] += np.maximum(deep, gaussian_filter1d(maximum_filter1d(deep, 7), 2, mode='nearest'))
    worst = np.degrees(2*np.arccos(np.clip((q[1:]*q[:-1]).sum(-1).min(), 0, 1)))
    went = np.stack([way[:, 2], -way[:, 0], 0*way[:, 0]], 1)*k if way is not None else None
    if loop:                                                # as the other loops: the first half second once more behind the last
        n = int(M.FPS*A.FADE)+1
        ix = np.arange(len(q)+n) % len(q)
        if went is not None:
            went = went[ix]+np.outer(np.arange(len(q)+n)//len(q), went[-1]+went[1]-went[0])
        q, h = M.smooth_signs(q[ix]), h[ix]
        worst = np.degrees(2*np.arccos(np.clip((q[1:]*q[:-1]).sum(-1).min(), 0, 1)))
    if went is not None and np.max(abs(went)) >= 4:         # row 31 holds four metres: a run stays on the spot, whoever plays it goes at this pace
        print(f'  {name}: on the spot, {abs(went[-1][0])/(len(went)-1)*M.FPS:.2f} m/s')
        went = None
    assert np.isfinite(q).all() and np.max(abs(h)) < 2, name
    return dict(q=q, hips=h, kind='o', step=0., beats=1, fps=M.FPS, went=went), worst


def refit(old, new):
    folder = Path(os.environ.get('TRR_FIGHT_TAKES', Path(__file__).resolve().parents[3]/'job_f_moves/takes'))
    if not M.B.SKIN.exists():
        M.B.SKIN = Path(os.environ.get('TRR_PEOPLE_SKIN', Path(__file__).resolve().parents[4]/'city_people/skin_standard.npz'))
    data = D.sections(old/'people.trp')
    if b'FNAM' in data:
        print('the fight bank is in there already'); return
    bodies, hinge = D.read_bank(data)
    reel = M.Reel(folder, dict(zip(('man', 'woman'), bodies)))
    names = sorted({c[0] for c in CUTS}, key=[c[0] for c in CUTS].index)
    sets = np.zeros((len(names), 2), A.SET)
    first = len(data[b'CLIP'])
    for i, cut in enumerate(CUTS):
        q, h, way = source(folder, reel.soma, cut)
        for sex, body in enumerate(bodies):
            b, worst = piece(cut, body, reel.soma, hinge, q.copy(), h.copy(), way)
            s = sets[names.index(cut[0]), sex]
            s['clip'][s['n']] = first+reel.add((cut[0], cut[1], sex), b, body)
            s['n'] += 1; s['how'], s['own'] = 2 if cut[4] == 'once' else 1, 1
        print(f'{cut[0]:12s} {cut[1]} {len(b["q"]):4d} rows, turns {worst:4.1f}, goes '+('-' if b['went'] is None else f'{b["went"][-1][0]:.2f} {b["went"][-1][1]:.2f}'), flush=True)
    rows, clips = reel.done(P.CLIP)
    clips['row'] += len(data[b'MOVE'])//32
    assert int(clips[-1]['row'])+len(reel.rows[-1])+2091 <= 131072, 'the picture is full'
    changes = {t: np.concatenate([data[t], e.reshape(-1).view(data[t].dtype)]) for t, e in ((b'MOVE', rows), (b'CLIP', clips))}
    new.mkdir(parents=True, exist_ok=True)
    out = new/'people.trp'
    assert out.resolve() != (old/'people.trp').resolve()
    if out.exists():
        out.unlink()                                        # it may be a hard link of the old one
    P.write(out, [(t, changes.get(t, a)) for t, a in data.items()]+[(b'FNAM', np.array([n.encode() for n in names], 'S32').view('u1')), (b'FSET', sets.reshape(-1))])
    check = D.sections(out)
    for t, a in data.items():
        assert check[t][:len(a)].tobytes() == a.tobytes(), t
    print(f'Fight: {len(names)} names, {len(clips)} clips, {len(rows)} rows of {131072}')


if __name__ == '__main__':
    refit(Path(sys.argv[1]), Path(sys.argv[2]))
