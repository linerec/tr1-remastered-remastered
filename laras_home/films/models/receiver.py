"""The red telephone's receiver as her right hand holds it to her ear (receiver_upright.py, turned into the hand: held.py). Where it lies in the hand is measured
from her own arm in Natla's chair (to_ear: "receiver in the hand"), so that its one end is on her ear, the other before her mouth."""
import numpy as np

import held
import receiver_upright

SIDE = receiver_upright.SIDE
TURN = np.array([[-.7124, .1169, .6920], [.6511, -.2577, .7139], [.2618, .9591, .1075]])


def build(M):
    q, _ = np.linalg.qr(TURN)
    held.build(M, receiver_upright.build, q*np.sign(np.diag(q.T@TURN)), at=(-.0167, -.0224, -.0034))
