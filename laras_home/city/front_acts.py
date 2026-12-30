"""The seven takes for the front, after the station acts. No existing clip number changes."""
import os
from pathlib import Path
import numpy as np
import deep_acts as D
import people_motion as M
import people_acts as A
import people97 as P
import limbs as L

CUTS = [('chips', 2), ('cast', 4), ('point', 3), ('photo', 4), ('count', 1), ('paint', 11), ('hat', 0)]
FIRST = 223


def grips(name, body, hinge, b):
    q,h = b['q'],b['hips']
    if name == 'chips':
        q,h = A.mirrored(body,q,h)
    g,p = body.pose(M.matrix(q),h)
    hands = [p[:,j]+g[:,j]@body.grip[i] for i,j in enumerate((9,17))]
    goals = D.planted(name,body,q,h)
    def grip(i,at,follow=0.):
        j = (9,17)[i]
        d = hands[i]-hands[i].mean(0)
        goals[j] = p[:,j]+np.asarray(at)+follow*d-hands[i],g[:,j]
    if name == 'chips':
        grip(0,(.145,.815,.35))
    elif name == 'cast':
        grip(0,(.027,1.13,.43),.26)
        grip(1,(-.077,1.06,.36),.23)
    elif name == 'point':
        grip(0,(.19,1.13,.5),.08)
    elif name == 'photo':
        for i in range(2):
            grip(i,p[:,5]+[.065-i*.14,-.002,.192],.16)
    elif name == 'paint':
        grip(1,(-.14,1.13,.4),(.65,.39,.1))
    q = D.hinge_fit(body,hinge,q,h,goals)
    b['q'],b['hips'] = M.smooth_signs(L.mend(q,body.off,hinge)),h
    assert np.isfinite(b['q']).all()
    return b


def refit(old,new):
    folder = Path(os.environ.get('TRR_FRONT_TAKES',Path(__file__).resolve().parents[3]/'job_q_life/takes/raw'))
    if not M.B.SKIN.exists():
        M.B.SKIN = Path(os.environ.get('TRR_PEOPLE_SKIN',Path(__file__).resolve().parents[4]/'city_people/skin_standard.npz'))
    data = D.sections(old/'people.trp')
    info = data[b'INFO'].view('<u4').copy()
    start,manners = map(int,info[3:5])
    if start == FIRST+len(CUTS):
        return
    assert start == FIRST and len(data[b'SETS']) == start*manners*2
    D.CHAIR.add('front_chips')
    bodies,hinge = D.read_bank(data)
    reel = M.Reel(folder,dict(zip(('man','woman'),bodies)))
    sets = np.zeros((len(CUTS),manners,2),A.SET)
    for i,(name,take) in enumerate(CUTS):
        key = 'front_'+name
        q,h = D.source(folder,reel.soma,(key,None,take,0,300))
        for sex,body in enumerate(bodies):
            b = D.piece(key,body,reel.soma,hinge,q,h)
            b = grips(name,body,hinge,b)
            s = sets[i,:,sex]
            s['clip'][:,0] = len(data[b'CLIP'])+reel.add((key,sex),b,body)
            s['n'],s['how'],s['rest'] = 1,1,0
    rows,clips = reel.done(P.CLIP)
    clips['row'] += len(data[b'MOVE'])//32
    assert int(clips[-1]['row'])+len(reel.rows[-1])+2091 <= 131072
    info[3] += len(CUTS)
    changes = {b'INFO':info}
    for tag,extra in ((b'MOVE',rows),(b'CLIP',clips),(b'SETS',sets)):
        changes[tag] = np.concatenate([data[tag],extra.reshape(-1).view(data[tag].dtype)])
    P.write(new/'people.trp',[(tag,changes.get(tag,a)) for tag,a in data.items()])
    check = D.sections(new/'people.trp')
    for tag,a in data.items():
        assert check[tag][:len(a)].tobytes() == (info if tag==b'INFO' else a).tobytes()
    print('Front:',len(clips),'new clips,',len(rows),'rows. Prefixes verified.')


if __name__ == '__main__':
    import sys
    target = Path(sys.argv[2])
    target.mkdir(parents=True,exist_ok=True)
    refit(Path(sys.argv[1]),target)
