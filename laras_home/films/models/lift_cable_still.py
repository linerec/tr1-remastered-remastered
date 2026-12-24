"""lift_cable from far away: from the quay to the sheave over the platform (tern_mast.py), a little thicker than it is, or nobody would see it."""
from carpentry import Work
from lift_cable import wire

SIDE = 64


def build(M):
    wire(M)
    w = Work()
    w.tube([(0, -118.2+i*6.3, 0) for i in range(21)], .024, 'wire', sides=8)
    w.into_model(M, smooth_=60)
