"""Check the kit against the actual WORK and USES formats. No bake."""
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1]/'laras_home'/'city'))
import rooms
from room_kit import HANDS, RoomKit

k = RoomKit(None)
with k.at(2, 5, 7, turn=90):
    k.pool('well', -2, -1, 2, 1, -4, 0)
    k.crumble('slab', -1, -2, 1, 2, 1)
    k.flow(-2, -1, 2, 1, -4, 0, 1.6, 0)
    k.rough(0, 0, 3, 0, 4, 7)
    k.slope((0, 2, 0), (0, 0, 2), 1)
    k.grip('LEDGE', (0, 0, 0), (1, 0, 0), flags=HANDS | 1)
    k.work('door', 'SLIDE', (0, 0, 0, 1, 2, 1), (0, 0, 0), (0, 2, 0), (3, 9))
    k.work('bob', 'SWING', (0, -1, 0, 1, 0, 1), (0, 0, 0), 2, (4, 5))
a = np.array([(name.encode(), 95, *v) for name, *v in k.works], rooms.WORK)
assert a.itemsize == 100 and rooms.most_rooms() >= 96
assert a['kind'].tolist() == [3, 4, 5, 6, 7, 0, 2]
assert a['lo'][0][1] == 1 and a['a'][0][1] == 5
assert np.allclose(a['a'][1], (2, 6, 7)) and a['seconds'][1] == np.float32(1.1)
assert len(k.floors) == 2 and k.floors[0][0][1] == 1 and k.floors[1][0][1] == 7
assert np.allclose(a['axis'][2], (1.6, 0, 0)) and np.isclose(a['yaw'][2], np.pi/2)
assert tuple(a['seconds'][-2:]) == (3, 4) and tuple(a['length'][-2:]) == (9, 2) and a['axis'][-1][0] == 5
assert k.grips[0][4] == HANDS
for i in range(6):
    k.neck('kc_shelter'+(f'#{i+1}' if i else ''))
assert len(set(rooms.use_name(n) for n, *_ in k.uses)) == 6
assert rooms.use_name('neck_kc_shelter#2') == b'n2_kc_shelter'
try:
    k.neck('kc_x')
    raise AssertionError('seventh neck')
except ValueError:
    pass
print('PASS city_wild_kit')
