"""The long staff of the old country's guards, for before_khamoon.film: 0 where the hand holds it, upright along +y."""
from carpentry import Work

SIDE = 128


def build(M):
    M.material('wood', (.05, .03, .015), rough=.5)
    M.material('gold', (.80, .50, .12), rough=.3, metal=.9)
    w = Work()
    w.tube([(0, -1.15, 0), (0, 1.35, 0)], .017, 'wood', sides=8)
    w.lathe([(.02, 1.30), (.05, 1.36), (.03, 1.44), (.09, 1.62), (.055, 1.80), (0, 1.98)], 'gold', sides=6)
    w.lathe([(.02, -1.16), (.026, -1.12), (.018, -1.0)], 'gold', sides=8)
    w.into_model(M)
