"""The two telephone boxes of the High Street make room for the counter of Tide Tables: they stood between the customer
and everybody's view of the goods.

run.py fit_j_phones OLD NEW
"""
import sys
from pathlib import Path

import numpy as np

from toykit import Toys, M

BOXES = ('high_phone.109','high_phone.110')
ALONG = -5.4                               # metres down the street, past the lamp, before the jeweller's window


def road(town, x, z):
    return bool(town.surf[int(x//256),int(z//256)]&8)


def kerb(town, x, z, far=4*M):
    """The nearest edge of the carriageway to the east."""
    for e in np.arange(-.5*M,far,8.):
        if road(town,x+e,z):
            return x+e
    raise ValueError('no kerb within reach')


def lean(town, x, z):
    """How the kerb runs there: its easting for each step of northing."""
    n = np.arange(-1.5,1.6,.25)*M
    return np.polyfit(n,[kerb(town,x,z+q) for q in n],1)[0]


def fit(old, new):
    town = Toys(old)
    for name in BOXES:
        i, = np.flatnonzero(town.things['mesh']==town.names.index(name)+town.head[3])
        box = town.things[i]
        x,y,z = map(float,box['p'])
        room = kerb(town,x,z)-x
        to = z+ALONG*M
        at = kerb(town,x,to)-room
        turn = np.arctan(lean(town,at,to))-np.arctan(lean(town,x,z))
        up = y-town.ground(x,z)
        box['p'] = at,town.ground(at,to)+up,to
        box['yaw'] = int(round(int(box['yaw'])+turn*32768/np.pi))%65536
        print(name,'kerb %.2f m off, %.2f m east, %.2f m north, turned %.1f degrees, up %.1f'%(room/M,(at-x)/M,(to-z)/M,np.degrees(turn),up))
        near = np.hypot(town.things['p'][:,0]-at,town.things['p'][:,2]-to)
        near[i] = np.inf
        for k in np.flatnonzero(near<1.1*M):
            mesh = int(town.things['mesh'][k])-town.head[3]
            print('   beside it:',town.names[mesh] if 0<=mesh<len(town.names) else mesh,'%.2f m'%(near[k]/M))
    town.save(new)


if __name__ == '__main__':
    fit(*map(Path,sys.argv[1:]))
