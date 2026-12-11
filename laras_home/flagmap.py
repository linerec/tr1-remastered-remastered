import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import read_level, GAME
here = os.path.dirname(os.path.abspath(__file__))
import build_home as bh
B = read_level(os.path.join(GAME, '2', 'DATA', 'ASSAULT.TR2'))
nA = 19
for k, e in enumerate(bh.EX):
    r = B.rooms[e]
    print('TR2 %2d -> %2d  flags %#06x' % (e, nA + k, r.flags & 0xffff))
