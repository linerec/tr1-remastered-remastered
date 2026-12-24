"""The building site's tower crane, for the version in which no helicopter flies (`modern.film`, crane): a yellow lattice mast on a ballast frame, a jib of 38 m, trolley and hook, a cabin, lamps.
Origin: the mast's foot. Bones: slew (turns about y at the top), trolley (goes out along the jib, +z), hook (hangs below it), line (its two falls, scaled by the clip through the hook's place)."""
import math
import os
import sys

import numpy as np

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import pictures as pic                                      # noqa: E402
from shapes import Bag, lin                                 # noqa: E402

HIGH, OUT, BACK = 42., 40., 12.
LOOP = 2.25                                                 # from the hook's eye down to the loop her foot stands in
Y, G = 'crane_yellow', 'crane_grey'


def lattice(B, a, b, w, bay, r=.05, rb=.028, up=None):
    """four booms with zigzag bracing from a to b, w across"""
    a, b = np.asarray(a, float), np.asarray(b, float); L = np.linalg.norm(b-a); z = (b-a)/L; x = np.cross(up or (0, 1, 0), z) if abs(z[1]) < .9 else np.array([1., 0, 0]); x /= np.linalg.norm(x); y = np.cross(z, x); c = [(x*sx+y*sy)*w/2 for sx, sy in ((-1, -1), (1, -1), (1, 1), (-1, 1))]; n = max(1, int(round(L/bay)))
    for q in c: B.tube(Y, [a+q, b+q], r, 6)
    for i in range(n):
        p0, p1 = a+z*L*i/n, a+z*L*(i+1)/n
        for k in range(4):
            q0, q1 = c[k], c[(k+1) % 4]; B.tube(Y, [p0+q0, p0+q1], rb, 5); B.tube(Y, [p0+(q0 if (i+k) % 2 else q1), p1+(q1 if (i+k) % 2 else q0)], rb, 5)


def build_parts():
    M = Bag(); lattice(M, (0, .9, 0), (0, HIGH, 0), 1.5, 1.5, .075, .035)
    for s in (-1, 1): M.box(G, (-2.6, .25, s*2.0-.18), (2.6, .75, s*2.0+.18)); M.box(G, (s*2.0-.18, .25, -2.6), (s*2.0+.18, .75, 2.6)); M.box('ballast', (s*1.55-.55, .75, -1.9), (s*1.55+.55, 1.75, 1.9))
    for x in (-1, 1):
        for z in (-1, 1): M.tube(Y, [(x*2.0, .75, z*2.0), (x*.75, 4.2, z*.75)], .06, 6)
    for k in range(int(HIGH/.32)): M.tube(G, [(-.18, 1.2+k*.32, .62), (.18, 1.2+k*.32, .62)], .014, 5)
    S = Bag(); S.lathe(G, [(0, -.35), (.95, -.35), (1.0, -.1), (.85, .1), (0, .1)], 24); lattice(S, (0, .1, 0), (0, 5.2, 0), 1.2, 1.2, .06, .03)
    # jib: a triangle in section, tie bars from the head, counter jib with its blocks
    n = int(OUT/1.5); P = [(-.6, 1.0), (.6, 1.0), (0, 2.05)]
    for x, y in P: S.tube(Y, [(x, y, .6), (x, y if y < 2 else 2.05, OUT)], .05, 6)
    for i in range(n):
        z0, z1 = .6+(OUT-.6)*i/n, .6+(OUT-.6)*(i+1)/n; zm = (z0+z1)/2; S.tube(Y, [(-.6, 1.0, z0), (.6, 1.0, z0)], .026, 5)
        for x in (-.6, .6): S.tube(Y, [(x, 1.0, z0), (0, 2.05, zm)], .026, 5); S.tube(Y, [(0, 2.05, zm), (x, 1.0, z1)], .026, 5)
        S.tube(Y, [(-.6, 1.0, z0), (.6, 1.0, z1)], .022, 5)
    lattice(S, (0, 1.45, -.6), (0, 1.45, -BACK), 1.0, 1.4, .05, .026); S.box('ballast', (-.8, -.6, -BACK+.2), (.8, 1.1, -BACK+2.6)); S.box(G, (-.7, 1.05, -BACK+3.2), (.7, 1.9, -BACK+5.6))
    for z in (OUT*.38, OUT*.82, -BACK+.5): S.tube(G, [(0, 5.2, 0), (0, 2.05 if z > 0 else 1.95, z)], .022, 5)
    S.box('crane_cab', (.75, -.9, .5), (1.95, .95, 2.0)); S.box('crane_glass', (.80, -.35, 2.0), (1.90, .80, 2.03)); S.box('crane_glass', (1.95, -.30, .75), (1.98, .75, 1.85))
    for z in (OUT-.2, OUT*.5): S.box('crane_lamp', (-.22, .72, z-.16), (.22, .86, z+.16))
    S.lathe('crane_red', [(0, 0), (.10, .02), (.11, .16), (0, .22)], 10, at=(0, 5.25, 0)); S.lathe('crane_red', [(0, 0), (.08, .02), (.09, .14), (0, .18)], 10, at=(0, 2.08, OUT))
    T = Bag(); T.box(G, (-.62, -.16, -.5), (.62, .02, .5)); [T.lathe(G, [(0, -.05), (.20, -.05), (.17, 0), (.20, .05), (0, .05)], 14, at=(x, -.24, 0), axis='x') for x in (-.16, .16)]
    H = Bag(); H.box('block_paint', (-.20, -.10, -.09), (.20, .42, .09)); a = np.linspace(-1.2, 3.6, 18); H.tube(G, [(0, -.10, 0), (0, -.24, 0)]+[(.13*math.sin(q), -.38-.13*math.cos(q)*-1*-1, 0) for q in a], .032, 8)
    t = np.linspace(0, 1, 14); H.tube('hemp', [(0, -.40-(LOOP-.45)*q, 0) for q in t], .017, 7); a = np.linspace(0, 2*math.pi, 22); H.tube('hemp', [(0, -.40-LOOP+.24+.24*math.cos(q), .085*math.sin(q)) for q in a], .017, 7)
    return dict(mast=M, slew=S, trolley=T, hook=H), {}


def rest(d):
    at = dict(mast=(0, 0, 0), slew=(0, HIGH, 0), trolley=(0, HIGH+.98, 24.), hook=(0, HIGH-12., 24.)); return [(V+np.array(at[p]), N, F, U, C, m) for p, q in d.items() for V, N, F, U, C, m in q]


def build(M):
    from pour import Pour
    parts, pics = build_parts(); P = Pour(M, MATS, pics); M.bone('slew', 'root', (0, HIGH, 0)); M.bone('trolley', 'slew', (0, .98, 24.)); M.bone('hook', 'trolley', (0, -12., 0)); P.bag(parts['mast']); P.bag(parts['slew'], 'slew', (0, HIGH, 0)); P.bag(parts['trolley'], 'trolley', (0, HIGH+.98, 24.)); P.bag(parts['hook'], 'hook', (0, HIGH-11.02, 24.))
    M.spot('sheave', 'trolley', (0, -.24, 0)); M.spot('eye', 'hook', (0, -.40, 0)); M.spot('block', 'hook', (0, .40, 0)); M.spot('lamp', 'slew', (0, .7, 19.)); at = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'moves', 'crane.npz')
    if os.path.exists(at):
        z = np.load(at)
        for k in z.files: M.clip(k, z[k], 30.)


MATS = dict(block_paint=dict(colour=lin(84, 20, 15), rough=.6), hemp=dict(colour=lin(140, 112, 70), rough=.9), crane_yellow=dict(colour=lin(206, 146, 22), rough=.5), crane_grey=dict(colour=lin(88, 90, 92), rough=.55, metal=.3), ballast=dict(colour=lin(140, 138, 132), rough=.95), crane_cab=dict(colour=lin(214, 208, 190), rough=.45), crane_glass=dict(colour=(.01, .014, .018), rough=.07),
            crane_lamp=dict(colour=(1., .96, .85), rough=.4, glow=3.), crane_red=dict(colour=(.75, .04, .02), rough=.35, glow=.6))
