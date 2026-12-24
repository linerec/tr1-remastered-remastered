"""Binoculars for the guard of before_mines.film. 0 between his palms, he looks along +z."""
from carpentry import Work

SIDE = 128


def build(M):
    M.material('black', (.018, .018, .019), rough=.55)
    M.material('glass', (.03, .02, .05), rough=.05)
    w = Work()
    for s in (-1, 1):
        w.lathe([(0, -.07), (.017, -.07), (.019, -.055), (.020, -.01), (.026, .01), (.030, .06), (.031, .085), (.026, .085), (.026, .078)], 'black', sides=18, at=(s*.036, 0, 0), pitch=-90)
        w.lathe([(.026, .078), (0, .080)], 'glass', sides=18, at=(s*.036, 0, 0), pitch=-90)
    w.box((-.03, -.008, -.03), (.03, .010, .03), 'black', bevel=.003)
    w.into_model(M)
