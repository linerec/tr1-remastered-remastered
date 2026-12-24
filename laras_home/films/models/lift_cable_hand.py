"""lift_cable with her weight on it, for shots 10 and 12 of before_folly.film: 0 her feet's height, straight down to her palm (2.05 m), then it gives way and
lies outside before her shoulder and hip (the clips f_hang, f_hang_free, measured by rope12.py: straight, it ran up to 13 cm deep through her chest).
"""
import math

import numpy as np

from carpentry import Work
from lift_cable import wire

SIDE = 64
HAND, CHEST, HIP, KNEE = 2.05, 1.65, 1.10, .85
SIDE_ = .085                                                 # to her right as well, or the lens below her sees it across her eye


def soft(a):
    a = np.clip(a, 0, 1)
    return a*a*(3-2*a)


def ahead(y):
    """How far the cable is led forward at height y, metres."""
    return .075*soft((HAND-y)/(HAND-CHEST))+.055*soft((HIP-y)/(HIP-KNEE))


def build(M):
    wire(M)
    w = Work()
    y = np.arange(-2.6, 5., .035)
    for k in range(6):
        t = k*math.tau/6+y/.5*math.tau*2.2
        w.tube(np.stack([.0125*np.cos(t)+SIDE_*soft((HAND-y)/.42), y, .0125*np.sin(t)+ahead(y)], 1), .0072, 'wire', sides=5, cap=False)
    w.tube([(0, 5., 0), (0, 30., 0)], .0195, 'wire', sides=8)
    w.into_model(M, smooth_=60)
