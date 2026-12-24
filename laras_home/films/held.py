"""Models that lie in somebody's hand. `hold WHO right THING` puts a thing's 0 0 0 into the palm and gives it the hand's own axes (all figures alike):
y up the forearm to the elbow, z the thumb's side, the way a stick lies in the fist; for the right hand the palm looks to -x, for the left to +x.

    held.build(M, module.build, TOOL)     a thing built upright (y up, z ahead) is held by its body: up is the thumb, ahead away from the arm
    held.build(M, module.build, PHONE)    a receiver (+y the ear's end, both ends turned to -z) in the right hand, its ends to the palm's side"""
import numpy as np

TOOL = np.array([[1, 0, 0], [0, 0, -1], [0, 1, 0]], float)      # columns: where the thing's x, y and z go
PHONE = np.array([[0, 0, 1], [1, 0, 0], [0, 1, 0]], float)


def yaw(deg):
    a = np.radians(deg)
    return np.array([[np.cos(a), 0, np.sin(a)], [0, 1, 0], [-np.sin(a), 0, np.cos(a)]])


def build(M, make, turn, at=(0, 0, 0)):
    """make(M) as always, everything it says turned on the way in, and moved by `at` (the hand's axes). For models of one bone."""
    off = np.asarray(at, float)
    assert abs(np.linalg.det(turn)-1) < 1e-9
    mesh, shapes, spot = M.mesh, M.shapes, M.spot

    def mesh_(V, F, material, *a, N=None, **k):
        return mesh(np.asarray(V, float)@turn.T+off, F, material, *a, N=None if N is None else np.asarray(N, float)@turn.T, **k)
    M.mesh = mesh_
    M.shapes = lambda name, V, *a, **k: shapes(name, np.asarray(V, float)@turn.T+off, *a, **k)
    M.spot = lambda name, bone='root', at=(0, 0, 0): spot(name, bone, tuple(turn@np.asarray(at, float)+off))
    make(M)
