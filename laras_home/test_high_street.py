"""Verify the finished HD lens batches and driving surface against the layout."""
from collections import Counter
from pathlib import Path
import re
import struct
import sys

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import high_street as street
import surface_map
import trg


def check(folder):
    header = Path(__file__).resolve().parents[1]/'src'/'junctions.h'
    if header.exists():
        pairs = re.findall(r'[{]([0-9]+),([0-9]+)[}]', header.read_text(encoding='ascii'))
        assert tuple((int(x),int(z)) for x,z in pairs)==street.JUNCTIONS
    hd=trg.read_trg(folder/'GYM.TRG',False)
    blob=hd['blob']
    ni,nv=struct.unpack_from('<II',blob)
    indices=np.frombuffer(blob,'<u4',ni,8)
    v=np.frombuffer(blob,trg._DISK,nv,8+4*ni)
    found=Counter()
    for room in hd['rooms']:
        for t in struct.iter_unpack('<i4f6i',room['r44']):
            if t[0]!=7 or t[2]!=street.TAG: continue
            assert t[4]==965 and t[6]>0 and not (t[8] or t[10])
            batch=v[indices[t[5]:t[7]]]
            assert (batch['p'][:,3]==0).all()
            lamps=set(batch['l'][:,0])
            assert lamps in ({1,2,4},{8,16,32})
            found[int(t[3]),min(lamps)] += 1
    expected=Counter()
    for x,z in street.JUNCTIONS:
        for direction in (1,8):
            expected[(x*17+z*11)%780,direction]+=2
    assert found==expected
    surfaces=surface_map.read_srf(folder/'GYM.SRF')[1]
    for i in range(120,172):
        r=surfaces[i]
        for k,mat in enumerate(r['surfaces']):
            x=r['room_x']//1024+k//r['nz']
            z=r['room_z']//1024+k%r['nz']
            zone=street.kind(x,z)
            if zone in ('main','mews') and 0<k%r['nz']<r['nz']-1 and 0<k//r['nz']<r['nx']-1:
                expected=surface_map.SURF_ASPHALT if zone=='main' else surface_map.SURF_COBBLES
                assert mat==expected,(i,x,z,zone,mat)
    print('ALL PASS (11 crossings, 44 heads, carriageways and mews)')


if __name__=='__main__':
    check(Path(sys.argv[1]))
