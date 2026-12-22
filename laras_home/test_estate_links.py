"""Regression checks for a finished Home. Pass the directory containing GYM.PHD."""
from pathlib import Path
import struct
import sys

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import estate_links as links
import route_manor as route
import surface_map
import trg
import trlev
from westborough import S


def check(data):
    level = trlev.read_level(data/'GYM.PHD')
    hd = trg.read_trg(data/'GYM.TRG', False)
    assert len(level.rooms) in (200, 253)
    surface_map.validate_srf((data/'GYM.SRF').read_bytes(), level)

    def corners(i, x, z):
        r = level.rooms[i]
        result = route.sector_tilt_and_corners(level, r, x-r.x//S, z-r.z//S)
        assert result is not None, (i,x,z)
        return result

    def seam(i, j, x, z, dx, dz):
        for a,b,u,v in ((i,j,x+dx,z+dz),(j,i,x,z)):
            r = level.rooms[a]
            assert any(p['room'] == b for p in r.portals)
            assert route.sector_portal_target(level,r,u-r.x//S,v-r.z//S) == b
        left, right = corners(i,x,z), corners(j,x+dx,z+dz)
        assert (left[1::2] == right[::2] if dx else left[2:] == right[:2]), (i,j,x,z)

    for z in (99,100):
        seam(123,180,99,z,1,0)
        for x in range(100,105):
            assert corners(180,x,z)[1::2] == corners(180,x+1,z)[::2]
    for x in (141,142):
        seam(88,181,x,91,0,1)
        for z in range(92,97):
            assert corners(181,x,z)[2:] == corners(181,x,z+1)[:2]
    for z in range(109,114):
        seam(181 if z<111 else 183,184,147,z,1,0)
    for x in range(148,151):
        seam(184,138,x,127,0,1)
        for z in range(109,127):
            assert corners(184,x,z)[2:] == corners(184,x,z+1)[:2]
    for x in range(148,165):
        for z in range(110,114):
            corners(184,x,z)
    assert [corners(122,x,98)[0] for x in range(59,65)] == [9,8,7,7,8,9]

    ni,nv = struct.unpack_from('<II',hd['blob'])
    ix = np.frombuffer(hd['blob'],'<u4',ni,8)
    assert ix.max() < nv
    vertices = trg.read_vertices(hd['blob'])
    ids = np.array([0,*hd['ids'],0,0,0,0])
    for i in (88,120,138,180,181,183):
        r = level.rooms[i]
        rec = links.exterior.PACK.unpack_from(hd['rooms'][i]['r44'])
        t = ix[rec[5]:rec[5]+rec[6]].reshape(-1,3)
        p = vertices['p'][t,:3].astype(np.int32)+[r.x,0,r.z]
        mat = ids[vertices['n'][t[:,0],3]]
        x,_,z = p.mean(1).T // S
        if i in (88, 181):
            lane = (133 <= x) & (x < 141) & (83 <= z) & (z < 85)
            if i == 88:
                assert np.count_nonzero(lane & (mat == 1103)) == 16 * 32
            else:
                assert not (lane & (mat == 3041)).any()
        if i == 120:
            # Later batches of lamps and shop detail used to delete this strip.
            field = set(zip(x[mat==3041],z[mat==3041]))
            if len(level.rooms)==253:
                # Beyond the old boundary the grass is now owned by the
                # actual floor rooms, including the two corners at z=70.
                for j in (200,201,251,252):
                    nr=level.rooms[j]
                    first=links.exterior.PACK.unpack_from(hd['rooms'][j]['r44'])
                    tri=ix[first[5]:first[5]+first[6]].reshape(-1,3)
                    pos=vertices['p'][tri,:3].astype(np.int32)+[nr.x,0,nr.z]
                    turf=ids[vertices['n'][tri[:,0],3]]==3041
                    u,_,w=pos[turf].mean(1).T//S
                    field.update(zip(u,w))
            assert all((u,v) in field for u in range(-19,12) for v in range(67,83))
        elif i == 138:
            assert not links.discard(i,p,mat,False).any()
        else:
            assert not ((mat==3041) & links.paved(x,z)).any(), i
    # No All Hallows floor over the churchyard and no single-sided
    # interiors between the headstones. Inspect all three index runs.
    room = level.rooms[86]
    for rec in links.exterior.PACK.iter_unpack(hd['rooms'][86]['r44']):
        t = ix[rec[5]:rec[5]+sum(rec[6::2])].reshape(-1, 3)
        p = vertices['p'][t, :3].astype(np.int32) + [room.x, 0, room.z]
        x,y,z = p.mean(1).T
        tex = ids[vertices['n'][t[:, 0], 3]]
        yard = (x > 121600) & (x < 125200) & (z > 88900) & (z < 92500)
        assert not (yard & (tex == 1201) & (y == -2304)).any()
        assert not (yard & (tex == 6505)).any()
    print('ALL PASS')


if __name__ == '__main__':
    check(Path(sys.argv[1]))
