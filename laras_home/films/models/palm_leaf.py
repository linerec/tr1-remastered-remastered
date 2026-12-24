"""What is left of the island: a leaf 1.15 m long. It hangs over the rail of the yacht; Lara gives it to the purser. Held at its foot."""
import numpy as np

from modelkit import BOTH_SIDES
from setkit import load

SIDE = 256
isle = load('island')


def build(M):
    M.material('leaf', colour=(.21, .25, .085), rough=.6, flags=BOTH_SIDES)
    V, F, T = isle.frond(np.random.default_rng(5), np.zeros(3), np.pi/2, .30, 1.15, .36)
    M.mesh(V, F, 'leaf', smooth_=0)
    M.spot('grip', at=(0, 0, .03))
