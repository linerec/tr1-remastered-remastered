"""Print a room's sector grid: floor clicks (y/256, '#' wall), box ('.' none), north up.
Args: room [build|backup]."""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import read_level
from build_home import fd_parse

here = os.path.dirname(os.path.abspath(__file__))
r = int(sys.argv[1]); w = sys.argv[2] if len(sys.argv) > 2 else 'build'
L = read_level(os.path.join(here, w, 'GYM.PHD'))
rm = L.rooms[r]
print('room', r, 'x0', rm.x, 'z0', rm.z, 'nx', rm.nx, 'nz', rm.nz, ' cells: floor clicks [fd funcs] ; columns = x sectors')
print('      ' + ''.join('%9d' % ix for ix in range(rm.nx)))
for iz in range(rm.nz - 1, -1, -1):
    row = []
    for ix in range(rm.nx):
        s = rm.sectors[ix * rm.nz + iz]
        f = ''.join(('P%d' % d[0]) if (w & 0x1F) == 1 else {2: 'f', 3: 'c', 4: 'T', 5: 'K'}.get(w & 0x1F, '?') for w, d in fd_parse(L.floordata, s[0]))
        if s[2] != 255:
            f += 'v'
        if s[3] == -127:
            row.append(('   #%-5s' % f) if f else '     #   ')
            continue
        row.append('%4d%-5s' % (s[3], f))
    print('%5d ' % (rm.z + iz * 1024) + ''.join(row))
