"""The practice floor of the stage editor: a level floor with lines every ten centimetres, every half metre and every metre, so that a foot
that slides or floats is seen at once. Not part of the game.

    py.sh tools/stage/floor.py build/street/stageview/films/sets
"""
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE.parents[1]/'laras_home'/'films')]
import setkit                                                                # noqa: E402

SIDE = 1024


def lines(every, wide, n=SIDE, metres=2.):
    x = np.arange(n)*metres/n
    d = np.abs((x+every/2) % every-every/2) < wide/2
    return d[:, None] | d[None]


def build(S):
    c = np.full((SIDE, SIDE, 3), .30, np.float32)
    for every, wide, tone in ((.1, .002, .25), (.5, .006, .17), (1., .014, .60)):
        c[lines(every, wide)] = tone
    S.material('practice', colour=c, rough=.9, metres=2.)
    S.mesh('floor', np.array([(-60, 0, -60), (60, 0, -60), (60, 0, 60), (-60, 0, 60)], float), np.array([(0, 1, 2), (0, 2, 3)]), 'practice')
    S.put('floor', 0, 0, 0)
    S.stand_on(-60, -60, 60., np.zeros((3, 3)))
    S.sky(hour=11.)


if __name__ == '__main__':
    S = setkit.Set('practice', SIDE)
    build(S)
    S.write(Path(sys.argv[1])/'practice')
