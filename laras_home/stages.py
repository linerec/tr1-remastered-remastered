"""The rooms of Kingsmere in which scenes of Lara's Home play: their own metres against the level's units.

A talk of a .reel file with the line `stage kettle` gives its marks and its world cameras in metres of that room;
cinema.py writes them into the quest in the level's own blocks. When the house moves, stages.json changes and
nothing else.
"""
import json
import math
from pathlib import Path

BLOCK, METRE = 1024., 434.


class Stage:
    def __init__(self, name, row):
        self.name, self.row = name, row
        self.x, self.z = row['origin']
        a, b = row['along']
        n = math.hypot(a, b)
        self.a = (a/n, b/n)                     # x of the room in the level
        self.o = (b/n, -a/n)                    # and its z, out of the front
        self.out = math.degrees(math.atan2(*self.o))
        self.floor = row['floor']

    def units(self, x, z):
        return (self.x+METRE*(x*self.a[0]+z*self.o[0]), self.z+METRE*(x*self.a[1]+z*self.o[1]))

    def blocks(self, x, z):
        return tuple(v/BLOCK for v in self.units(x, z))

    def yaw(self, turn):
        return math.remainder(self.out-turn, 360.)

    def height(self, y):
        return self.floor-METRE*y

    def room(self, u, v):
        """Level blocks back into metres."""
        dx, dz = (u*BLOCK-self.x)/METRE, (v*BLOCK-self.z)/METRE
        return dx*self.a[0]+dz*self.a[1], dx*self.o[0]+dz*self.o[1]

    def mark(self, key):
        f, x, z, turn = key
        return (f, *self.blocks(x, z), self.yaw(turn))

    def eye(self, v):
        """x y z of an eye and of what it looks at."""
        out = []
        for i in (0, 3):
            u, w = self.blocks(v[i], v[i+2])
            out += [u, self.height(v[i+1]), w]
        return tuple(out)


def load(path=None):
    path = path or Path(__file__).resolve().parent/'stages.json'
    return {k: Stage(k, v) for k, v in json.loads(Path(path).read_text('utf8')).items()}
