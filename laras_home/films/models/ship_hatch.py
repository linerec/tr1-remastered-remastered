"""The cover of the hatch of the SECOND WIND, for before_mines.film: 0 its hinge on the port side, the cover along +x. Clips lift (1.5 s) and shut (1.5 s)."""
from carpentry import Work

SIDE = 256


def build(M):
    M.material('white', (.70, .70, .67), rough=.35)
    M.material('blue', (.03, .10, .14), rough=.4)
    M.material('steel', (.55, .56, .58), rough=.25, metal=.8)
    M.bone('lid', at=(0, 0, 0))
    w = Work()
    w.box((-.05, .0, -1.10), (2.0, .11, 1.10), 'white', bevel=.05)
    w.box((.07, .10, -.98), (1.88, .17, .98), 'white', bevel=.03)
    w.box((.0, -.035, -1.04), (1.95, .0, 1.04), 'blue')
    for z in (-.5, .5):
        w.tube([(1.70, .16, z-.12), (1.70, .24, z-.12), (1.70, .24, z+.12), (1.70, .16, z+.12)], .012, 'steel', sides=6)
        w.box((-.10, -.06, z-.07), (.03, .06, z+.07), 'steel')
    w.into_model(M, bone='lid', smooth_=30)
    up = (0, 0, 1.)
    M.turns('lift', {'lid': [(0, 0, up), (.35, 6, up), (1.5, 104, up)]})
    M.turns('shut', {'lid': [(0, 104, up), (1.1, 12, up), (1.5, 0, up)]})
    M.spot('edge', 'lid', (1.95, .05, 0))
