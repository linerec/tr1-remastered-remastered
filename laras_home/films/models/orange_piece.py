"""One piece of the orange between the fingers of her right hand, for before_khamoon.film (held.py's axes: y up the forearm, the palm looks to -x)."""
import math

import numpy as np

from carpentry import Work

SIDE = 64


def build(M):
    M.material('fruit', (.93, .50, .16), rough=.34)
    w = Work()
    u = np.linspace(0, math.pi, 13)
    r = .0085*np.sin(u)**.6+.0004
    w.tube(np.stack([-.014-.008*np.sin(u), -.058+.017*np.cos(u), .016+0*u], 1), r, 'fruit', sides=9)
    w.into_model(M, smooth_=60)
