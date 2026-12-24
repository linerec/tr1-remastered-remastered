"""Nothing at all: a black chamber of forty metres nobody sees, for before_khamoon.film. What stands in it is lit by the film's own lamps."""
import numpy as np

from carpentry import Work

SIDE = 64
R = 20.


def build(S):
    S.material('nothing', colour=(0., 0., 0.), rough=1.)
    w = Work()
    for a, b, c, d in (((-R, 0, -R), (R, 0, -R), (R, 0, R), (-R, 0, R)), ((-R, R, -R), (R, R, -R), (R, R, R), (-R, R, R)), ((-R, 0, R), (R, 0, R), (R, R, R), (-R, R, R)),
                       ((-R, 0, -R), (R, 0, -R), (R, R, -R), (-R, R, -R)), ((R, 0, -R), (R, 0, R), (R, R, R), (R, R, -R)), ((-R, 0, -R), (-R, 0, R), (-R, R, R), (-R, R, -R))):
        w.quad(a, b, c, d, 'nothing', both=True)
    w.into_set(S, 'chamber', smooth_=0)
    S.inside(-R, -1, -R, R, R, R, 0.)
    S.stand_on(-30, -30, 30., np.zeros((3, 3)))
    S.sky(hour=0.)
