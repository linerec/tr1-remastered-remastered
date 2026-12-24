"""The goods lift's cable outside of Tern Tower as she holds it, for before_folly.film: 0 her palm, strands where the lens is near, 2.6 m down, 30 m up."""
import math

import numpy as np

from carpentry import Work

SIDE = 64


def wire(M):
    M.material('wire', (.17, .17, .18), rough=.38, metal=.8)


def build(M):
    wire(M)
    w = Work()
    y = np.arange(-2.6, 5., .035)
    for k in range(6):
        t = k*math.tau/6+y/.5*math.tau*2.2
        w.tube(np.stack([.0125*np.cos(t), y, .0125*np.sin(t)], 1), .0072, 'wire', sides=5, cap=False)
    w.tube([(0, 5., 0), (0, 30., 0)], .0195, 'wire', sides=8)
    w.into_model(M, smooth_=60)
