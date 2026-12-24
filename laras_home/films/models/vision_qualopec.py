"""FILM4's qualopec (rulers.py) with what he does in before_khamoon.film (moves/vision_qualopec.npz)."""
import os

import numpy as np

import rulers

SIDE = 512


def build(M):
    rulers.model(M, 'qualopec')
    z = np.load(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'moves', 'vision_qualopec.npz'))
    for c in z.files:
        if not c.endswith('_loop'):
            M.clip(c, z[c], 30., c+'_loop' in z.files)
