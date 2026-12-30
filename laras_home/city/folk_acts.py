"""What people do in winter, at night and far off: more of the banks "beach" and "fight" of people.trp. run.py folk_acts OLD NEW
Every piece stands twice: by its number behind the acts at the sea (enum Beach of city_people.h, in the order of NAMES), for
who is put on a stage, and by its name in FNAM, for who is played by name. Clips and rows stand behind the others and are there
once. TRR_FOLK_TAKES: the folder of name_take.npz. The motions are takes of NVIDIA Kimodo, chosen by eye and by measure;
nobody typed a keyframe.
"""
import os
import sys
from pathlib import Path

import numpy as np

import deep_acts as D
import fight_acts as F
import people97 as P
import people_acts as A
import people_motion as M
from folk_cuts import CUTS, NAMES


def refit(old, new):
    folder = Path(os.environ.get('TRR_FOLK_TAKES', Path(__file__).resolve().parents[3]/'job_joy/takes5/raw'))
    if not M.B.SKIN.exists():
        M.B.SKIN = Path(os.environ.get('TRR_PEOPLE_SKIN', Path(__file__).resolve().parents[4]/'city_people/skin_standard.npz'))
    data = D.sections(old/'people.trp')
    there = [bytes(x).rstrip(b'\0').decode() for x in data[b'FNAM'].reshape(-1, 32)]
    if NAMES[0] in there:
        print('they are in there already'); return
    bodies, hinge = D.read_bank(data)
    reel = M.Reel(folder, dict(zip(('man', 'woman'), bodies)))
    sets = np.zeros((len(NAMES), 2), A.SET)
    first = len(data[b'CLIP'])
    for cut in CUTS:
        q, h, way = F.source(folder, reel.soma, cut)
        for sex, body in enumerate(bodies):
            b, worst = F.piece(cut, body, reel.soma, hinge, q.copy(), h.copy(), way)
            s = sets[NAMES.index(cut[0]), sex]
            s['clip'][s['n']] = first+reel.add((cut[0], cut[1], sex), b, body)
            s['n'] += 1; s['how'], s['own'] = 2 if cut[4] == 'once' else 1, 1
        print(f'{cut[0]:12s} {cut[1]} {len(b["q"]):4d} rows, turns {worst:4.1f}, goes '+('-' if b['went'] is None else f'{b["went"][-1][0]:.2f} {b["went"][-1][1]:.2f} m in {(len(b["q"])-1)/M.FPS:.2f} s'), flush=True)
    assert (sets['n'] > 0).all()
    rows, clips = reel.done(P.CLIP)
    clips['row'] += len(data[b'MOVE'])//32
    assert int(clips[-1]['row'])+len(reel.rows[-1])+2091 <= 131072, 'the picture is full'
    more = ((b'MOVE', rows), (b'CLIP', clips), (b'BSET', sets.reshape(-1)), (b'FSET', sets.reshape(-1)), (b'FNAM', np.array([n.encode() for n in NAMES], 'S32').view('u1')))
    changes = {t: np.concatenate([data[t], e.reshape(-1).view(data[t].dtype)]) for t, e in more}
    new.mkdir(parents=True, exist_ok=True)
    out = new/'people.trp'
    assert out.resolve() != (old/'people.trp').resolve()
    if out.exists():
        out.unlink()                                        # it may be a hard link of the old one
    P.write(out, [(t, changes.get(t, a)) for t, a in data.items()])
    check = D.sections(out)
    for t, a in data.items():
        assert check[t][:len(a)].tobytes() == a.tobytes(), t
    print(f'Folk: {len(NAMES)} names, {len(clips)} clips, {len(rows)} rows more, {len(data[b"MOVE"])//32+len(rows)} of {131072-2091}')


if __name__ == '__main__':
    refit(Path(sys.argv[1]), Path(sys.argv[2]))
