"""A knee and an elbow turned the wrong way come out right, hand and foot where they were; what is right is left alone."""
import numpy as np

import limbs as L

OFF = np.zeros((30, 3))
for i, v in {1: (0, .1, 0), 2: (0, .12, 0), 3: (0, .12, 0), 4: (0, .2, 0), 5: (0, .1, 0), 6: (.05, .15, 0), 7: (.13, 0, 0), 8: (0, -.28, 0), 9: (0, -.25, 0), 10: (0, -.09, 0), 11: (0, -.05, 0), 12: (0, -.03, .03),
             13: (0, -.03, 0), 14: (-.05, .15, 0), 15: (-.13, 0, 0), 16: (0, -.28, 0), 17: (0, -.25, 0), 18: (0, -.09, 0), 19: (0, -.05, 0), 20: (0, -.03, .03), 21: (0, -.03, 0),
             22: (.1, -.05, 0), 23: (0, -.42, 0), 24: (0, -.41, 0), 25: (0, -.08, .13), 26: (-.1, -.05, 0), 27: (0, -.42, 0), 28: (0, -.41, 0), 29: (0, -.08, .13)}.items():
    OFF[i] = v
HINGE = [np.array([1., 0, 0])]*2+[np.array([-1., 0, 0])]*2
turn = lambda axis, deg: np.append(np.array(axis, float)*np.sin(np.radians(deg)/2), np.cos(np.radians(deg)/2))


def rows(n=1, **bends):
    q = np.zeros((n, 32, 4))
    q[..., 3] = 1
    for k, v in bends.items():
        q[:, int(k[1:])] = v
    return q


def test():
    good = rows(5, j22=turn((1, 0, 0), -20), j23=turn((1, 0, 0), 45), j8=turn((-1, 0, 0), 60), j16=turn((-1, 0, 0), 20))
    assert np.abs(L.mend(good, OFF, HINGE)-good).max() == 0
    for joint, axis, deg, end in ((23, (1, 0, 0), -30, 24), (8, (-1, 0, 0), -35, 9), (27, (0, 0, 1), 25, 28), (16, (0, 0, 1), 40, 17)):
        bad = rows(3, **{f'j{joint}': turn(axis, deg)})
        assert L.faults(bad, OFF, HINGE).max() > 10
        done = L.mend(bad, OFF, HINGE)
        assert L.faults(done, OFF, HINGE).max() < .6, joint
        (g, p), (h, r) = L.pose(bad, OFF), L.pose(done, OFF)
        assert np.abs(p[:, end]-r[:, end]).max() < .012 and np.abs(g[:, end]-h[:, end]).max() < 1e-6, joint
        assert np.isfinite(done).all()
    ang = np.array([170., 178, -178, -170, 20])             # over what is straight ahead without a jump
    much = L.one_way(ang, 95, np.zeros(5, int))
    assert np.abs(np.diff(much[:4])).max() < 10 and much[4] == 0


if __name__ == '__main__':
    test()
    print('limbs: ok')
