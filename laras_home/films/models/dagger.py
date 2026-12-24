"""The dagger, our own: a hand and a half long, a broad steel blade with one hollow, a guard of two bronze clouds, a grip of red cord, at the end a small beast that bites a jade ball. Point along +y, the hand at 0 0 0."""
import math
import os
import sys

import numpy as np

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
from sculpt import Clay                                     # noqa: E402
from shapes import Bag, lin                                 # noqa: E402


def build_parts():
    B = Bag(); y = np.array([.075, .10, .17, .24, .285, .315]); w = np.array([.017, .021, .023, .020, .012, .0]); G = np.array([[(-w[i], y[i], 0), (-w[i]*.55, y[i], .0040), (0, y[i], .0022), (w[i]*.55, y[i], .0040), (w[i], y[i], 0), (w[i]*.55, y[i], -.0040), (0, y[i], -.0022), (-w[i]*.55, y[i], -.0040)] for i in range(6)]); B.grid('blade_steel', G, close=True)
    c = Clay()
    for s in (-1, 1): t = np.linspace(0, 1, 9); a = t*4.4; r = .020*(1-t*.62); c.line([(s*(.012+.022*u+q*math.sin(b)), .064+.012*u+q*math.cos(b)-.012, 0) for u, q, b in zip(t, r, a)], .0062*(1-t*.35), .004)
    c.ball((0, .066, 0), (.022, .011, .010), .006); c.ball((0, .074, 0), (.012, .010, .008), .004)
    c.cone((0, -.052, 0), (0, -.066, .003), .011, .013, .004); c.ball((0, -.074, .004), (.0135, .012, .016), .006); c.cone((0, -.078, .012), (0, -.082, .030), .009, .0065, .005); c.cone((0, -.070, .014), (0, -.066, .031), .0075, .005, .004)
    for s in (-1, 1): c.ball((s*.007, -.066, .014), (.0035, .003, .004), .002); c.line([(s*.007, -.066, .002), (s*.012, -.070, -.012), (s*.009, -.080, -.022)], (.0042, .003, .001), .003)
    V, F = c.mesh(.0022); B.tri('bronze_bright', V, F); B.lathe('jade', [(.0068*math.sin(a), -.0068*math.cos(a)) for a in np.linspace(0, math.pi, 10)], 14, at=(0, -.0745, .0305))
    for k in range(15): h = -.046+k*.0070; r = .0112+.0016*math.sin(math.pi*k/14); B.tube('cord', [(r*math.cos(a), h+.0022*math.sin(a), r*.86*math.sin(a)) for a in np.linspace(0, 2*math.pi, 14, endpoint=False)], .0038, 6, close=True)
    return {'body': B}, {}


MATS = dict(blade_steel=dict(colour=(.55, .56, .58), rough=.22, metal=.95), bronze_bright=dict(colour=lin(206, 150, 62), rough=.30, metal=.92), jade=dict(colour=(.03, .22, .12), rough=.10), cord=dict(colour=lin(122, 22, 18), rough=.8))


def build(M):
    from pour import Pour
    parts, pics = build_parts(); Pour(M, MATS, pics).bag(parts['body']); M.spot('point', 'root', (0, .315, 0))
