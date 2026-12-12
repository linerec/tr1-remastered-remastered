import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import *
for g, name in (('1','GYM.PHD'),('2','ASSAULT.TR2'),('3','HOUSE.TR2')):
    L = read_level(os.path.join(GAME, g, 'DATA', name))
    nsec = sum(r.nz*r.nx for r in L.rooms)
    print(name, 'ver', L.ver, 'rooms', len(L.rooms), 'tiles', L.ntiles, 'objtex', len(L.objtex), 'sectors', nsec,
          'boxes', len(L.boxes), 'items', len(L.items), 'statics', len(L.staticmeshes), 'fd', len(L.floordata), 'tail', len(L.tail))
    ids, lay = read_tex(os.path.join(GAME, g, 'DATA', name.split('.')[0]+'.TEX'))
    print('  TEX ids', len(ids), ids[:5], '...', ids[-3:], 'layers', len(lay))
    xs=[r.x for r in L.rooms]; zs=[r.z for r in L.rooms]
    print('  x', min(xs), max(r.x+r.nx*1024 for r in L.rooms), 'z', min(zs), max(r.z+r.nz*1024 for r in L.rooms))
