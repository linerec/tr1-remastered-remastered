"""bake.py PEOPLE.TRP OUTPUT_FOLDER TAKES.NPZ [SIDE]. No changes to rooms or to the town."""
from pathlib import Path
import struct
import sys
import numpy as np
from kit import Mesh, paint
from tailor import empty
from rat import rat
from brolly import umbrella, folded
from fish import long_fish, hide
from inspector import inspector, plate, offer
from motion import selected


def bake(people,folder,takes,side="512"):
    side=int(side)
    assert side in (256,512)
    mesh = [rat(), empty(), umbrella(), long_fish(), inspector(), plate(), offer(), folded()]
    v, i, table = bytearray(), bytearray(), bytearray()
    for m in mesh:
        a,b = m.bytes(len(v)//32)
        table += struct.pack('<II',len(i)//4,len(b)//4)
        v += a
        i += b
        print(len(m.v),'vertices',len(m.i)//3,'triangles')
    clips = selected(people,takes)
    dst = Path(folder)/'beasts.trp'
    with dst.open('wb') as f:
        f.write(struct.pack('<8s4I',b'TRBEAS04',len(v)//32,len(i)//4,len(clips),side))
        f.write(table+v+i)
        f.write(paint(side).tobytes())
        f.write(hide(side).tobytes())
        for pose,fps in clips:
            f.write(struct.pack('<If',len(pose),fps))
            f.write(pose[:,:,:3].astype('<f4').tobytes())


if __name__ == '__main__':
    bake(*sys.argv[1:])
