"""The site's notice off the tower's door, while Lara has it in her hand (`modern.film`, the last shot). 0 0 0: the middle of its upper edge; read from +z. Clip `with_her`: as it goes in her hand, seen from the sill, looking into the house. See towerdoor.py."""
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pictures as pic                                      # noqa: E402
import towerdoor                                            # noqa: E402

SIDE = 512


def build(M, glow=0.):
    from pour import Pour
    c, m = pic.sheet(towerdoor.board(), *towerdoor.NOTICE, 1024); P = Pour(M, towerdoor.MATS, {'board': dict(colour=c, rough=.5, glow=glow)}); P.bag(towerdoor.notice(m)); z = np.load(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'moves', 'notice.npz')); M.clip('with_her', z['with_her'], 30.); M.clip('hangs', np.repeat(z['with_her'][z['held'][1]:z['held'][1]+1], 2, 0), 30., loop=True)      # on its nail
