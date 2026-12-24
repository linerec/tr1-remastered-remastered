"""The figure NVIDIA Kimodo's takes were made for: the 77 joints of skin_standard.npz of its code (Apache-2.0,
../motions/NOTICE.md), of which people_motion.py turns 30. Metres, y up, looking along +z, arms half lowered."""
import os
from pathlib import Path

import numpy as np

SKIN = Path(os.environ.get('TRR_PEOPLE_SKIN', 'skin_standard.npz'))
BONES = ['Hips', 'Spine1', 'Spine2', 'Chest', 'Neck1', 'Head',
         'LeftShoulder', 'LeftArm', 'LeftForeArm', 'LeftHand', 'LeftFingers', 'LeftTips', 'LeftThumb', 'LeftThumbTip',
         'RightShoulder', 'RightArm', 'RightForeArm', 'RightHand', 'RightFingers', 'RightTips', 'RightThumb', 'RightThumbTip',
         'LeftLeg', 'LeftShin', 'LeftFoot', 'LeftToeBase', 'RightLeg', 'RightShin', 'RightFoot', 'RightToeBase']
PARENT = [-1, 0, 1, 2, 3, 4, 3, 6, 7, 8, 9, 10, 9, 12, 3, 14, 15, 16, 17, 18, 17, 20, 0, 22, 23, 24, 0, 26, 27, 28]


class Figure:
    """Where the joints are and how each is turned at rest."""

    def __init__(self, joints, names, rest):
        self.j, self.names, self.rest = joints, names, rest
        self.ix = {n: i for i, n in enumerate(names)}

    def at(self, name):
        return self.j[self.ix[name]]


def base():
    d = np.load(SKIN)
    m = d['bind_rig_transform'].astype(float)
    return Figure(m[:, :3, 3].copy(), [str(n) for n in d['rig_joint_names']], m[:, :3, :3].copy())
