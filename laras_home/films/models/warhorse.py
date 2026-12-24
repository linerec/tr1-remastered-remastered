"""Horses and riders of `ancient.film` as they stand against the evening: small steppe horses, men in helmet and lamellar. Clay, no bones: they stand."""
import math
import os
import sys

import numpy as np

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
from sculpt import Clay                                     # noqa: E402
from shapes import Bag, lin                                      # noqa: E402


def horse(B, seed, m='hide', head=0., s=.070):
    """shoulders 1.42 m, looks along +z; head 0 up .. 1 grazing"""
    r = np.random.default_rng(seed); c = Clay(); w = lambda a: r.uniform(-a, a)
    c.ball((0, 1.10, -.05), (.30, .33, .68), .2); c.ball((0, 1.14, -.58), (.285, .32, .36), .2); c.ball((0, 1.12, .50), (.235, .34, .30), .2); c.ball((0, 1.38, .36), (.10, .13, .30), .15)
    neck = np.array([0, 1.92-1.15*head, 1.04+.10*head]); c.cone((0, 1.22, .55), neck, .235, .115, .14); c.cone((0, 1.30, .50), neck+(0, .05, -.10), .15, .07, .12)
    d = np.array([0, -.62-.3*head, .78-.45*head]); d /= np.linalg.norm(d); n = neck+d*.52; c.cone(neck+(0, .02, .02), n, .125, .070, .08); c.ball(neck+d*.15+(0, -.03, 0), (.075, .13, .13), .06); c.ball(n, (.06, .055, .06), .04)
    c.both(lambda c: c.cone(neck+(-.055, .08, -.03), neck+(-.075, .23, -.03), .035, .008, .02))
    for x, z, hind in ((-.17, .52, 0), (.17, .52+w(.08), 0), (-.17, -.66, 1), (.17, -.66+w(.10), 1)):
        o = w(.06)
        if hind: p = [(x, 1.02, z), (x*1.05, .70, z+.10), (x, .46, z-.10+o), (x, .12, z-.06+o), (x, .03, z+.02+o)]; q = (.20, .115, .062, .045, .062)
        else: p = [(x, .98, z), (x, .72, z-.02), (x, .43, z+.02+o), (x, .12, z+o), (x, .03, z+.07+o)]; q = (.15, .10, .062, .042, .060)
        c.line(p, q, .06)
    V, F = c.mesh(s); B.tri(m, V, F, np.zeros((len(V), 2)))
    # mane, tail, harness
    t = np.linspace(0, 1, 9)[:, None]; a, b = np.array([0, 1.52, .42]), neck+(0, .16, -.03); P = a+(b-a)*t; B.grid(m, np.stack([P+(.02, .02, 0), P+(.13, -.10, -.10), P+(.15, -.26, -.10)], 1), tint=(.4, .4, .4)); B.grid(m, np.stack([P+(-.02, .02, 0), P+(-.10, -.06, -.08)], 1), tint=(.4, .4, .4))
    u = np.linspace(0, 1, 8); q = np.stack([.10*np.sin(u*3+seed), 1.28-.95*u**1.3, -.90-.24*np.sin(u*2.2)], 1); B.tube(m, q, .02+.075*np.sin(np.clip(u*2.6, 0, 3.1))**.8, 7, tint=(.4, .4, .4)); B.lathe('strap', [(.0, -.04), (.055, -.01), (0, .06)], 8, at=(0, 1.02, .82))
    return neck


def rider(B, seed, s=.055, banner=False):
    """sits on the horse above; spear upright in the right hand"""
    r = np.random.default_rng(seed); c = Clay(); w = lambda a: r.uniform(-a, a); L = w(.05); y = 1.44
    c.ball((L*.3, y+.02, -.02), (.21, .16, .20), .10); c.cone((L*.3, y, -.02), (L, y+.50, -.03+w(.04)), .17, .205, .08); c.ball((L, y+.44, -.02), (.25, .16, .165), .08)
    h = np.array([L*1.1, y+.80, .02]); c.cone((L, y+.52, -.02), h, .075, .075, .05); c.ball(h+(0, .03, .01), (.095, .125, .115), .04)
    def limb(c): c.line([(-.14, y, .02), (-.33, y-.18, .34), (-.36, y-.62, .20), (-.36, y-.70, .36)], (.115, .085, .055, .045), .05)
    c.both(limb); hand = np.array([.36, y+.18, .34]); c.line([(.24+L, y+.47, -.02), (.37, y+.20, .04), hand], (.085, .06, .045), .05); c.line([(-.24+L, y+.47, -.02), (-.33, y+.16, .06), (-.10, y+.13, .36)], (.085, .06, .045), .05)
    V, F = c.mesh(s); B.tri('harness', V, F, np.zeros((len(V), 2)))
    # helmet with its neck guard and spike, shoulder pieces, skirt of plates, saddle
    B.lathe('harness', [(.15, .02), (.135, .06), (.118, .15), (.075, .215), (.022, .25), (.012, .33), (0, .345)], 14, at=h); B.lathe('harness', [(.175, -.14), (.150, -.03), (.135, .05)], 14, at=h+(0, 0, -.015)); B.tube('plume', [h+(0, .33, 0), h+(0, .40, -.02), h+(.02, .43, -.12), h+(.03, .36, -.22)], (.012, .035, .03, .004), 7)
    for x in (-1, 1):
        t = np.linspace(-.9, .9, 5); G = np.array([[(L+x*(.22+.07*k+.02*math.cos(a)), y+.55-.075*k, .13*math.sin(a)*(1+.15*k)) for a in t] for k in range(5)]); B.grid('harness', G)
        G = np.array([[(x*(.17+.13*k), y+.06-.15*k, z) for z in (-.20, .0, .24)] for k in range(3)]); B.grid('harness', G)
    B.grid('strap', np.array([[(.42*math.sin(a), 1.02+.40*math.cos(a)+.03*(abs(z) > .2), z*1.4-.05) for a in np.linspace(-1.1, 1.1, 9)] for z in (-.28, -.2, 0, .2, .28)]))
    a = np.array([w(.05), 1, w(.05)]); a /= np.linalg.norm(a); f, t = hand-a*1.2, hand+a*(2.0 if not banner else 3.0); B.tube('shaft', [f, t], .016, 6); spearhead(B, t, a)
    B.tube('strap', [(-.10, y+.13, .36), (-.12, 1.40, .75), (-.08, 1.45, 1.16)], .010, 5)
    return hand, t, a


def spearhead(B, t, a):
    P = np.array([t+a*h+0 for h in (0, .05, .16, .34)]); B.tube('blade_steel', P, (.018, .040, .032, .002), 6); B.tube('plume', [t+a*.03, t-a*.05, t-a*.14], (.02, .05, .045), 7)


def foot_soldier(B, seed, s=.055, pose='stand'):
    """one who stands far off, spear upright, round shield on the back or a sword at the belt"""
    r = np.random.default_rng(seed); c = Clay(); w = lambda a: r.uniform(-a, a); L = w(.03)
    c.line([(-.10, .86, 0), (-.13, .46, .03+w(.03)), (-.14, .10, -.02), (-.15, .05, .12)], (.105, .07, .05, .045), .05); c.line([(.10, .86, 0), (.14, .46, .04+w(.04)), (.15, .10, .02), (.17, .05, .16)], (.105, .07, .05, .045), .05)
    c.ball((0, .92, 0), (.18, .15, .15), .08); c.cone((0, .95, 0), (L, 1.36, 0), .15, .19, .08); c.ball((L, 1.34, 0), (.24, .14, .15), .08); h = np.array([L, 1.63, .03]); c.cone((L, 1.42, 0), h, .07, .07, .05); c.ball(h+(0, .03, 0), (.09, .12, .11), .04)
    hand = np.array([.36, 1.12, .20]); c.line([(.22, 1.37, 0), (.36, 1.10, -.04), hand], (.08, .058, .042), .05); c.line([(-.22, 1.37, 0), (-.31, 1.08, -.02), (-.24, .92, .16)], (.08, .058, .042), .05)
    V, F = c.mesh(s); B.tri('harness', V, F, np.zeros((len(V), 2)))
    B.lathe('harness', [(.15, .02), (.135, .06), (.118, .15), (.075, .215), (.022, .25), (.012, .33), (0, .345)], 12, at=h); B.lathe('harness', [(.175, -.14), (.150, -.03), (.135, .05)], 12, at=h+(0, 0, -.015)); B.lathe('harness', [(.30, .58), (.25, .78), (.185, .98)], 14, at=(0, 0, 0))
    a = np.array([w(.03), 1, w(.03)]); a /= np.linalg.norm(a); B.tube('shaft', [hand-a*1.12, hand+a*1.7], .015, 6); spearhead(B, hand+a*1.7, a)


def build_parts():
    B = Bag(); horse(B, 1); rider(B, 1); C = Bag(); horse(C, 2, head=.8); B.add(C, at=(2.2, 0, 0)); D = Bag(); foot_soldier(D, 3); B.add(D, at=(-1.8, 0, .4)); return {'body': B}, {}


MATS = dict(hide=dict(colour=lin(74, 52, 36), rough=.7), harness=dict(colour=lin(78, 60, 46), rough=.5), strap=dict(colour=lin(60, 24, 18), rough=.6), plume=dict(colour=lin(150, 26, 20), rough=.8), shaft=dict(colour=lin(70, 46, 30), rough=.6), blade_steel=dict(colour=lin(180, 180, 184), rough=.3, metal=.9))
