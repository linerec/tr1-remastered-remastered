"""The shot flask in Lara's left hand (telephone.film): palm and fingers round its far broad side, thumb up, so that the hole stands free
over the first finger and she can look through it. In the axes of `hold`: y up the forearm, z the thumb's side, the left palm looks to +x."""
import numpy as np

import held
from modelkit import load

SIDE = 512
TURN = np.array([[0, 0, 1], [1, 0, 0], [0, 1, 0]], float)      # its broad side to the palm, its neck to the thumb
HOLE = np.array([.036, .010, .040])                             # where the middle of the hole is, from the palm


def build(M):
    flask = load('shot_flask', 'models')
    shift = HOLE-TURN@np.array([0, flask.AT, 0])
    mesh, spot = M.mesh, M.spot
    M.mesh = lambda V, *a, **k: mesh(np.asarray(V, float)+shift, *a, **k)
    M.spot = lambda name, bone='root', at=(0, 0, 0): spot(name, bone, tuple(np.asarray(at, float)+shift))
    held.build(M, flask.build, TURN)
