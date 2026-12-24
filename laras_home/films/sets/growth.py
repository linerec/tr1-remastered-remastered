"""What grows in the films' sets: reeds and grass by the blade, old pines the wind has bent, low scrub."""
import math

import numpy as np

from shapes import Bag, spline                              # noqa: F401


def reed(seed, high=1.5, blades=16, wide=.011, lean=.55, spread=.10, green=.25):
    """a clump of long hill grass: every blade three pieces, some with an ear. Colours as light 0..1"""
    r = np.random.default_rng(seed); V, F, U, C = [], [], [], []
    for k in range(blades):
        a = r.random()*6.283; b = r.random()*6.283; q = np.array([math.cos(a), 0, math.sin(a)])*spread*r.random()**.5; tone = np.array((.155, .118, .042)) if r.random() > green else np.array((.070, .082, .026)); tone = tone*r.uniform(.7, 1.25)
        h = high*(.55+.5*r.random()); l = lean*h*(.2+.8*r.random()); d = np.array([math.cos(b), 0, math.sin(b)]); s = np.array([-d[2], 0, d[0]])*wide*(.7+.6*r.random())
        base = len(V); t_ = (0, .4, .75, 1.)
        for t in t_:
            c = q+d*l*t**2.1+np.array([0, h*(t-.12*t**3), 0]); w = s*(1-t**1.7)
            V += [c-w, c+w] if t < 1 else [c]
            C += [tone*(.22+.95*t)]*(2 if t < 1 else 1)
        F += [(base, base+1, base+3), (base, base+3, base+2), (base+2, base+3, base+5), (base+2, base+5, base+4), (base+4, base+5, base+6)]
        if r.random() < .35:
            c = V[-1]; g = c-V[-3]; g = g/np.linalg.norm(g); e = s/wide*.0055; m = len(V); V += [c-g*.02, c+g*.05-e, c+g*.05+e, c+g*.17]; C += [np.array((.21, .155, .070))]*4; F += [(m, m+1, m+2), (m+1, m+3, m+2)]
    return np.array(V), np.array(F), np.zeros((len(V), 2)), np.array(C)


def pine(B, seed, high=7.5, lean=1.5):
    """an old pine the wind has bent: a trunk in two turns, flat clouds of needles"""
    r = np.random.default_rng(seed); t, _ = spline([(0, -.3, 0), (.25*lean, high*.22, .1), (-.35*lean, high*.45, -.1), (.15*lean, high*.66, .1), (.95*lean, high*.80, .0), (1.5*lean, high*.88, .1)], .25)
    n = len(t); B.tube('bark', t, .26*(1-np.linspace(0, 1, n))**.8+.05, 10, metres=1.2)
    pads = []
    for k, (f, side, l) in enumerate(((.45, -1, 2.1), (.52, 1, 1.6), (.63, -1, 2.6), (.72, 1, 1.5), (.80, -1, 1.9), (.88, 1, 1.4), (.97, 1, 1.2), (.99, -1, 1.2))):
        a = t[int(f*(n-1))]; d = np.array([side*l, .28*l*r.uniform(.2, 1), r.uniform(-.9, .9)]); q = np.array([a+d*u+np.array([0, .22*math.sin(u*3.1), 0]) for u in np.linspace(0, 1, 7)]); B.tube('bark', q, np.linspace(.085, .025, 7), 7, metres=1.)
        pads += [(q[-1], 1.25), (q[4]+(0, .16, r.uniform(-.5, .5)), .95), (q[-1]+(side*.7, .10, r.uniform(-.6, .6)), .8)]
    V, F, C = [], [], []
    for c, s in pads:                                       # tufts of needles, thin and level
        for _ in range(int(190*s*s)):
            a, q = r.random()*6.283, s*math.sqrt(r.random()); p = c+(q*math.cos(a)*1.25, .20*s*(1-(q/s)**2)*r.random()+.03, q*math.sin(a))
            for _ in range(5):
                b, e = r.random()*6.283, r.uniform(.1, 1.1); d = np.array([math.cos(b)*math.cos(e), math.sin(e), math.sin(b)*math.cos(e)])*r.uniform(.13, .24); w = np.array([-math.sin(b), 0, math.cos(b)])*.010; k = len(V); V += [p-w, p+w, p+d]; F.append((k, k+1, k+2)); C += [(.10, .13, .07)]*2+[(.18, .22, .10)]
    B._put('blade', V, F, np.zeros((len(V), 2)), np.array(C))


def scrub(seed, r0=.55, n=260):
    """a low thorny bush: a cushion of small leaves on a few twigs"""
    r = np.random.default_rng(seed); V, F, C = [], [], []
    for _ in range(n):
        a, e = r.random()*6.283, math.asin(r.random()); q = r0*(.62+.40*r.random()); p = np.array([math.cos(a)*math.cos(e)*q*1.15, math.sin(e)*q*.80+.04, math.sin(a)*math.cos(e)*q*1.15]); b = r.random()*6.283; d = np.array([math.cos(b), r.uniform(-.2, .8), math.sin(b)]); d /= np.linalg.norm(d); w = np.cross(d, (.3, 1, .2)); w /= np.linalg.norm(w); l = r.uniform(.05, .10); k = len(V); t = np.array((.050, .066, .024))*r.uniform(.6, 1.6)*(.45+.75*p[1]/r0)
        V += [p, p+d*l*.5+w*l*.22, p+d*l, p+d*l*.5-w*l*.22]; F += [(k, k+1, k+2), (k, k+2, k+3)]; C += [t]*4
    return np.array(V), np.array(F), np.zeros((len(V), 2)), np.array(C)
