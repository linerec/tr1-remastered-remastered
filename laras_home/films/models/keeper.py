"""The witness of prison.film, one of her own making: taller than a man, bent, in a sack of undyed cloth with a deep hood; three long
fingers of black stone, and under the hood nothing but a lamp for an eye. On the pack's 30 joints as rulers.py. Spot: eye."""
import math
import os
import sys

import numpy as np

import elders
import rulers
from art4 import art, grey
from elders import B, Figure, ease
from modelkit import BOTH_SIDES, GLOW
from pour import Pour, four, rows
from shapes import Bag

SIDE = 1024
SCALE = 1.26


def build(M):
    os.environ.setdefault('TRR_ROCKETBOX', 'build/rocketbox')
    sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'city'))
    import rocketbox as X
    a = X.avatar(rulers.BODY, 'build/people')
    f = Figure(a, 133)
    j = a['j']
    c = art('mantle_cloth')
    g = grey(c)
    worn = rulers.tiling(1024, 61, 2.0, 1, 40)
    sack = np.array([.30, .255, .19], np.float32)*(.72+.5*g[..., None])*(1+.12*worn[..., None])
    pics = dict(sack=dict(colour=np.clip(sack, 0, 1), high=g, rough=.95, relief=.003, metres=.8))
    mats = dict(stone=dict(colour=(.030, .028, .032), rough=.30), rope=dict(colour=(.20, .14, .08), rough=.9), hollow=dict(colour=(.004, .004, .004), rough=.95, flags=BOTH_SIDES))
    pics['sack']['flags'] = BOTH_SIDES
    ys, G = f.shell('sack', (1, 1, 1), f.neck+.02, .06, off=.045, flare=.10, fold=1.5, metres=.8)
    f.belt(ys, G, 'rope', (1, 1, 1), .016, .020)
    for s in ('L', 'R'):
        f.sleeve(s, 'sack', (1, 1, 1), (.105, .096, .10, .13), .7, .96, .8)
        f.shoe(s, 'stone', (1, 1, 1))
        # a hand of stone: a palm and three fingers, each of three joints, as long as a forearm's half
        wr, fi, th = j[B[s+' Hand']], j[B[s+' Finger2']], j[B[s+' Finger0']]
        d = (fi-wr)/np.linalg.norm(fi-wr)
        side = th-wr
        side -= d*(side@d)
        side /= np.linalg.norm(side)
        up = np.cross(d, side)
        H = Bag()
        H.tube('stone', [wr-d*.05, wr+d*.02, wr+d*.10], [.030, .040, .034], 12)
        for k, (q, bend) in enumerate(((-.030, .05), (0, 0), (.034, .06))):
            p0 = wr+d*.085+side*q
            p1 = p0+d*.085+side*q*.5
            p2 = p1+d*.080+side*q*.2-up*.012
            p3 = p2+d*.075-up*.034
            H.tube('stone', [p0, p1, p2, p3], [.016, .0145, .012, .004], 9)
            for p in (p1, p2):
                H.lathe('stone', [(0, -.015), (.0165, 0), (0, .015)], 10, at=p)
        for m, (V, F, U, C) in H.out().items():
            W = np.zeros((len(V), 30))
            t = ease(((V-wr)@d-.10)/.06)
            W[:, B[s+' Hand']] = 1-t
            W[:, B[s+' Finger2']] = t
            f.parts.append((V, F, U, C, m, W))
    head = j[B['Head']]
    face = (a['face']['LEye']+a['face']['REye'])/2 if 'LEye' in a.get('face', {}) else head+(0, .08, .09)
    skull = face+np.array([0, .035, -.088])
    R = Bag()
    # the hood: rings from its rim (forward and down) back over the crown to the nape
    G = []
    ang = np.linspace(-2.45, 2.45, 33)
    for t in np.linspace(0, 1, 15):
        z = .165-.33*t
        r = .125+.030*math.sin(math.pi*min(t*1.25, 1))-.055*t**3
        drop = -.035*(1-t)**2-.02*t
        row = [skull+np.array([r*.92*math.sin(e)*(1+.05*math.cos(e)), .015+drop+r*1.18*math.cos(e)-(.045 if abs(e) > 2 else 0), z-.030*(1-math.cos(e))*(1-t)+.012*math.sin(e*6+t*5)]) for e in ang]
        G.append(row)
    G = np.array(G)
    R.grid('sack', G, metres=.8)
    R.grid('hollow', np.array([[skull+(p-skull)*np.array([.93, .94, .97]) for p in row] for row in G]), metres=.8)
    R.lathe('hollow', [(0, -.17), (.070, -.15), (.092, -.06), (.094, .02), (.080, .08), (.045, .115), (0, .125)], 20, at=skull+np.array([0, 0, -.012]))
    eye = skull+np.array([0, .018, .104])
    R.lathe('edge', [(.020, -.004), (.027, 0), (.020, .006)], 20, at=eye, axis='z')
    # the hood falls on to the shoulders
    P = []
    o = np.array([0, f.neck, f.c.axis(f.neck)[1]])
    for t in np.linspace(0, 1, 9):
        e = np.linspace(0, 2*math.pi, 40, endpoint=False)
        P.append(np.stack([o[0]+(.095+.145*t)*np.sin(e), o[1]+.055-.17*t**1.5-.04*t*np.cos(e)**2+.008*np.sin(e*7+t*4), o[2]+(.100+.075*t)*np.cos(e)], 1))
    P = np.array(P)
    W = np.zeros((P.shape[0]*40, 30))
    W[:, B['Spine2']] = 1
    f.add(P, W, 'sack', (.9, .9, .9), .8)
    mats['edge'] = rulers.MATS['edge']
    f.rigid(R, 'Head')
    k = SCALE
    S = np.diag([-1., 1, 1])
    parent = list(X.PARENT)
    jj = j*[-1, 1, 1]*k
    M.bones([n.replace(' ', '_') for n in B], parent, rows((S@a['r']@S)[None], jj[None], parent)[0])
    P_ = Pour(M, mats, pics)
    for V, F, U, C, m, W in f.parts:
        P_.mesh(V*[-1, 1, 1]*k, np.asarray(F)[:, ::-1], U, C, m, bones=four(W), split=62.)
    M.material('lamp', colour=(1., .60, .22), emit=5., flags=GLOW | BOTH_SIDES)
    a_ = np.linspace(0, 2*math.pi, 17)[:-1]
    e = eye*[-1, 1, 1]
    V = np.concatenate([[e+(0, 0, .009)], e+np.stack([.0205*np.cos(a_), .0205*np.sin(a_), .002+0*a_], 1)])*k
    F = np.array([(0, 1+i, 1+(i+1) % 16) for i in range(16)])
    w = np.zeros((17, 30))
    w[:, B['Head']] = 1
    M.mesh(V, np.concatenate([F, F[:, ::-1]]), 'lamp', bones=four(w))
    i = B['Head']
    r = (S@a['r']@S)[i]
    M.spot('eye', 'Head', r.T@((eye+np.array([0, 0, .03]))*[-1, 1, 1]*k-jj[i]))
    at = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'moves', 'keeper.npz')
    if os.path.exists(at):
        z = np.load(at)
        for c in z.files:
            if not c.endswith('_loop'):
                M.clip(c, z[c], 30., c+'_loop' in z.files)
