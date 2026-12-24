"""The red telephone's receiver, for before_folly.film: 0 in the palm that holds it, the ear's end up (+y), the mouth's end down, both turned to -z."""
import numpy as np

from carpentry import Work

SIDE = 128


def build(M):
    M.material('red', (.52, .012, .010), rough=.16)
    M.material('holes', (.05, .004, .004), rough=.5)
    w = Work()
    a = np.linspace(-1, 1, 15)
    w.tube(np.stack([0*a, a*.092, .012*(1-a*a)], 1), .0125+.004*a*a, 'red', sides=12)
    for s in (-1, 1):
        w.lathe([(0, -.004), (.026, -.004), (.030, .004), (.026, .024), (0, .028)], 'red', sides=22, at=(0, s*.088, .014), pitch=90)
        w.lathe([(.018, .0285), (0, .0290)], 'holes', sides=18, at=(0, s*.088, .014), pitch=90)
    t = np.linspace(0, 1, 60)                                # the curly cord, a little of it
    w.tube(np.stack([.008*np.cos(t*75), -.10-.16*t, .02+.05*t+.008*np.sin(t*75)], 1), .0022, 'red', sides=5)
    w.into_model(M, smooth_=50)
