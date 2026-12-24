"""A film's own motions: for the townspeople of people.trp (NAME.motions -> NAME.ppl), and rows_of() for the game's own figures.

    run.py people_film NAME.motions OUT_FOLDER WORK_FOLDER        WORK_FOLDER as for people97.py

A line of NAME.motions, # a comment:

    clip  FOLDER/CLIP/TAKE  from  to  man|woman  [loop] [free] [air] [mirror]

FOLDER is a job folder of Kimodo's (its takes lie in raw/), from TRR_FILM_TAKES or whole; from and to in seconds, - for the
end. A clip happens once and stays as it ended; `loop`: it goes round, its end led into its beginning (for what stays in
one place). The soles are on the ground and the card keeps shoes where they step; `free`: it does not (lying, kneeling,
sitting), but nothing sinks into the ground; `air`: nothing is touched (climbing, hanging, falling). How far somebody gets is
not in the pose: people_went() says it, and whoever moves him adds it.
The file, src/city_people.cpp reads it: "PPL1", clips, rows, 0; clips of 64 bytes; rows of 32 x 4 numbers of 16 bits.
"""
import os
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent.parent/'city'))
CLIP = np.dtype([('name', 'S40'), ('row', '<u4'), ('rows', '<u4'), ('fps', '<f4'), ('way', '<f4'), ('flags', '<u4'), ('pad', '<u4')])
ROUND, FREE = 1, 2
ROOM = 2091                                                 # rows people.trp leaves


def rows_of(P, R):
    """Pieces of one of the game's figures for modelkit's Model.clip: P frames x n x 3 places, R frames x n x 3 x 3 turns, both in
    the level (units, y down). Returns frames x (n + 1) x 7: the root, which stays, then each piece in the root's axes."""
    from scipy.spatial.transform import Rotation
    n, k = P.shape[:2]
    out = np.zeros((n, k+1, 7))
    out[:, 0, 6] = 1
    out[:, 1:, :3] = P*[1, -1, 1]/434
    q = Rotation.from_matrix(np.asarray(R, float).reshape(-1, 3, 3)).as_quat().reshape(n, k, 4)*[-1, 1, -1, 1]
    for i in range(1, n):                                   # neighbours on the same side
        q[i] *= np.where((q[i]*q[i-1]).sum(-1, keepdims=True) < 0, -1, 1)
    out[:, 1:, 3:] = q
    return out


def led_round(M, q, h, over=12):
    """The end goes over into the beginning."""
    over = min(over, len(q)//3)
    k = (np.arange(over)+.5)/over
    k = k*k*(3-2*k)
    n = len(q)-over
    a, b = q[:n].copy(), h[:n].copy()
    a[:over] = M.mix(q[n:], q[:over], k[:, None, None])
    b[:over] = h[n:]*(1-k[:, None])+h[:over]*k[:, None]
    return M.smooth_signs(a), b


def one(line, bodies, soma, work, say=print):
    import people_acts as A
    import people_ground as E
    import people_motion as M
    name, where, start, end, sex, *how = line.split()
    folder, clip, take = where.rsplit('/', 2)
    q, h, _ = M.load(Path(os.environ.get('TRR_FILM_TAKES', '.'))/folder/'raw'/f'{clip}_{take}.npz', soma)
    a, b = int(float(start)*M.FPS), len(q) if end == '-' else int(float(end)*M.FPS)
    q, h = q[a:b], h[a:b]
    q, h = M.turned(q, h-h[0]*[1, 0, 1], -M.heading(q)[0])
    body = bodies[sex]
    g, _ = soma.pose(M.matrix(q), h)
    q = M.smooth_signs(M.quat(body.turns(np.einsum('fnij,njk->fnik', g, M.biped(soma, body)))))
    k = M.leg_of(body)/M.leg_of(soma)
    h = h*k+[0, body.ankle-soma.j[24, 1]*k, 0]+body.j[0]-body.j[[22, 26]].mean(0)-(soma.j[0]-soma.j[[22, 26]].mean(0))*k
    if 'mirror' in how:
        q, h = A.mirrored(body, q, h)
    f = A.flesh(sex, body, work)
    if 'air' not in how:
        if 'free' not in how:
            h = E.on_ground(f, q, h)
        q, h = E.keep_out(f, q, h, (0, 1, 0), 0., 3)
    q, h, went = A.stepped(q, h)
    if 'loop' in how:
        q, h = led_round(M, q, h)
        went = went[:len(q)]*0
    q, h, fps = M.fewest(body, q, h, 'loop' in how)
    t = np.linspace(0, len(went)-1, len(q))
    went = np.stack([np.interp(t, np.arange(len(went)), e) for e in went.T], 1)
    way = max(4., np.abs(went[:, :2]).max()*1.01)
    r = np.zeros((len(q), 32, 4))
    r[:, :30], r[:, 30, :3], r[:, 31, :2] = q, body.kept(h)/2, went[:, :2]/way
    say(f'{name:20s} {sex:5s} {len(q):4d} rows, {fps:4.1f} a second, {len(q)/fps:.1f} s, goes {went[-1, 0]:+.2f} m ahead, {went[-1, 1]:+.2f} to the right')
    return name, r, fps, way, (ROUND if 'loop' in how else 0) | (FREE if 'free' in how or 'air' in how else 0)


def build(source, out, work, say=print):
    import people_motion as M
    import rocketbox as X
    man = M.Body(X.avatar(M.FIGURES['man'], work))
    bodies = dict(man=man, woman=M.Body(X.avatar(M.FIGURES['woman'], work), man))
    soma = M.Rig(M.B.base())
    lines = [e.split('#')[0].strip() for e in Path(source).read_text(encoding='utf-8').splitlines()]
    made = [one(e, bodies, soma, work, say) for e in lines if e]
    clips = np.zeros(len(made), CLIP)
    n = 0
    for c, (name, r, fps, way, flags) in zip(clips, made):
        assert len(name) < 40, name
        c['name'], c['row'], c['rows'], c['fps'], c['way'], c['flags'] = name.encode(), n, len(r), fps, way, flags
        n += len(r)
    assert len({e[0] for e in made}) == len(made), 'two of one name'
    assert n <= ROOM, f'{n} rows, {ROOM} there are: shorter clips, or fewer'
    rows = np.rint(np.clip(np.concatenate([e[1] for e in made]), -1, 1)*32767).astype('<i2')
    to = Path(out)/(Path(source).stem+'.ppl')
    to.parent.mkdir(parents=True, exist_ok=True)
    to.write_bytes(b'PPL1'+np.array([len(clips), n, 0], '<u4').tobytes()+clips.tobytes()+rows.tobytes())
    say(f'{to.name}: {len(clips)} motions, {n} of {ROOM} rows, {to.stat().st_size} bytes')


if __name__ == '__main__':
    build(*sys.argv[1:4])
