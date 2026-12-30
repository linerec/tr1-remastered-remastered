"""fit_j_rails.py : rails beside a high floor are solid. The physics leaves thin strips high above the ground out (gutters, wires);
so did it with the rails of galleries, gantries and the viaduct, and whoever leant on one fell through it. Here every strip of a
rail's height that stands at the edge of a raised floor (PLAT) gets the mark 256 in its matter, and is kept.
    run.py fit_j_rails OLD NEW"""
import sys
from pathlib import Path

import numpy as np

import addcar
from bodies import WALL

M, MARK = 434., 256


def beside(sec):
    """The rows of WALL which the physics would leave out and which guard a raised floor."""
    w = np.frombuffer(sec[b'WALL'], WALL)
    g = np.frombuffer(sec[b'HGHT'], '<i2')
    n = int(round(len(g)**.5))
    g = g.reshape(n, n)
    mid = ((w['a']+w['b'])/2).astype(float)
    i, j = (np.clip((mid[:, k]/512).astype(int), 0, n-1) for k in (0, 1))
    low, high = w['low'].astype(float), (w['high']-w['low'])/M
    some = np.nonzero((w['half'] < 54.25) & (low > g[j, i].astype(float)+900) & (high > .6) & (high < 1.7))[0]
    p = np.frombuffer(sec[b'PLAT'], '<f4').reshape(-1, 12).astype(float)
    a, b, half = p[:, :3], p[:, 3:6], p[:, 6]
    d = (b-a)[:, [0, 2]]
    dd = np.maximum(1, (d*d).sum(1))
    out = []
    for r in some:
        for f in (.5, .15, .85):                    # a long one may guard only a part of its length
            q = w['a'][r]*(1-f)+w['b'][r]*f
            t = np.clip(((q-a[:, [0, 2]])*d).sum(1)/dd, 0, 1)
            away = np.hypot(*(q-a[:, [0, 2]]-d*t[:, None]).T)-half
            y = a[:, 1]+(b[:, 1]-a[:, 1])*t
            if ((np.abs(y-low[r]) < .6*M) & (away < .45*M)).any():
                out.append(r)
                break
    return np.array(out, int)


def reach(sec, rows):
    """A floor that ends a foot or two before the rail across its end goes on to the rail: one fell between the two."""
    w = np.frombuffer(sec[b'WALL'], WALL)
    p = np.frombuffer(sec[b'PLAT'], '<f4').reshape(-1, 12).copy()
    q = p.astype(float)
    done = {}
    for r in rows:
        c, along = ((w['a'][r]+w['b'][r])/2).astype(float), (w['b'][r]-w['a'][r]).astype(float)
        along /= np.hypot(*along)
        for e, o in ((0, 3), (3, 0)):
            d = (q[:, e:e+3]-q[:, o:o+3])[:, [0, 2]]
            long = np.maximum(1e-3, np.hypot(*d.T))
            d /= long[:, None]
            v = c-q[:, [e, e+2]]
            out, side = (v*d).sum(1), np.abs(v[:, 0]*d[:, 1]-v[:, 1]*d[:, 0])
            for i in np.nonzero((np.abs(q[:, e+1]-w['low'][r]) < .3*M) & (np.abs(d@along) < .05) & (side < q[:, 6]) & (out > .25*M) & (out < .8*M))[0]:
                # no other floor may carry on there
                if any(np.hypot(*(q[j, [a, a+2]]-q[i, [e, e+2]])) < 9 and abs(q[j, a+1]-q[i, e+1]) < .6*M for j in range(len(q)) if j != i for a in (0, 3)):
                    continue
                done[int(i), e] = max(out[i], done.get((int(i), e), 0))
    for (i, e), far in done.items():
        o = 3-e
        d = q[i, e:e+3]-q[i, o:o+3]
        p[i, e:e+3] = q[i, e:e+3]+d/np.hypot(d[0], d[2])*far
        print('floor', i, 'goes on by %.2f m' % (far/M), 'at %.2f %.2f' % (q[i, e]/1024, q[i, e+2]/1024))
    sec[b'PLAT'] = p.tobytes()


def fit(old, new):
    head, order, sec = addcar.load(str(old/'city.trc'))
    rows = beside(sec)
    w = np.frombuffer(sec[b'WALL'], WALL).copy()
    assert (w['matter'] < MARK).all() and 300 < len(rows) < 900, len(rows)
    w['matter'][rows] |= MARK
    sec[b'WALL'] = w.tobytes()
    reach(sec, rows)
    addcar.save(str(new/'city.trc'), head, order, sec)
    print('rails made solid', len(rows), 'length %.0f m' % (np.hypot(*(w['b']-w['a'])[rows].T).sum()/M))


if __name__ == '__main__':
    fit(*map(Path, sys.argv[1:]))
