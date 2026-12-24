"""The post office and the Refreshment Room: a card out of its rack, a bite of a sandwich that has curled. Everything is
computed. The rest of what one hears there (slot, scale, flap board, urn ...) is in SOUND's file."""
import numpy as np

from sound_kit import bp, sound
from sound_short import SR, burst, late, t_


@sound('pr_card', 4, level=-19, near=1, reach=10, bend=.06)
def pr_card(r, i):
    """A card is flicked out of a rack."""
    n = int(.12*SR)
    t = t_(n)
    x = bp(r.standard_normal(n), SR, 1600, 7000)*np.exp(-((t-.03)/.018)**2)*.7
    return late(x, burst(r, int(.08*SR), 1200, 5200, .004), .045), SR


@sound('rf_bite', 3, level=-20, near=1, reach=8, bend=.05)
def rf_bite(r, i):
    """Bread that was toast by nature, if not by intent."""
    x = np.zeros(int(.6*SR))
    for k in range(9):
        x = late(x, burst(r, int(.03*SR), 900, 6500, .003)*r.uniform(.3, 1.), .02+.018*k+.02*r.random())
    for k in range(3):
        x = late(x, burst(r, int(.05*SR), 400, 2600, .010)*.35, .30+.09*k)
    return x, SR
