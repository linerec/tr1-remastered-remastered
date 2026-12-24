"""the dark at the far end of the caves' passage, for the pictures that look in from outside: the level's own back wall stands there in its haze, a lighter
square between my darker walls (DIRECTOR). It stands 21 m behind the threshold, behind the wolves' eyes and whoever goes in, and only while the film plays."""
import numpy as np


def build(M):
    from modelkit import BOTH_SIDES
    M.material('dark', colour=(.006, .006, .007), rough=1., flags=BOTH_SIDES)
    V = np.array([(-3.70, -.05, 0), (3.70, -.05, 0), (3.70, 7.25, 0), (-3.70, 7.25, 0)], float)
    M.mesh(V, np.array([(0, 2, 1), (0, 3, 2)]), 'dark', smooth_=0)
