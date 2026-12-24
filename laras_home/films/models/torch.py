"""A torch as carried in the hand at 0 0 0, the flame at 0 .52 0."""
import os
import sys

import numpy as np

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import pictures as pic                                      # noqa: E402
from shapes import Bag                                      # noqa: E402

FLAME = (0., .50, 0.)
SIDE = 256


def build_parts():
    B = Bag(); B.lathe('torch_wood', [(0, -.34), (.016, -.34), (.020, .0), (.026, .28), (.040, .32), (.047, .42), (.040, .47), (0, .48)], 14, metres=.5)
    for h in (.31, .36, .41): B.tube('torch_cloth', [(.045*np.cos(a), h+.006*np.sin(a), .045*np.sin(a)) for a in np.linspace(0, 2*np.pi, 16, endpoint=False)], .010, 6, close=True)
    return {'body': B}, {'torch_wood': pic.timber(66, (70, 48, 32), None)}


MATS = dict(torch_cloth=dict(colour=(.02, .014, .010), rough=.95))


def build(M):
    from pour import Pour
    parts, pics = build_parts(); Pour(M, MATS, pics).bag(parts['body']); M.spot('flame', 'root', FLAME)
