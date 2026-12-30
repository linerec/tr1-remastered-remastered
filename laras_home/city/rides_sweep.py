"""Inventory of moving machinery and candidates in the above-ground city.
BODY is a first check only; TOPS, PRSM and code-owned motions need separate
inspection. Coordinates are blocks. One line per actual instance."""
from collections import Counter
import re
import struct
import sys
from pathlib import Path


def sweep(folder, dst):
    with (folder/'city.trc').open('rb') as f:
        n,_,_,base,_,_=struct.unpack('<6I',f.read(32)[8:])
        table={}
        for i in range(n):
            name,stride,at,size=struct.unpack('<4sIQQ',f.read(24))
            table[name]=(at,size)
        def read(tag):
            at,size=table[tag]
            f.seek(at)
            return f.read(size)
        names=read(b'PNAM').decode().split('\0')
        body=read(b'BODY')
        bobs=read(b'BOBS')
        mesh=read(b'MESH')
        counts=Counter()
        candidates=re.compile('wheel_|galloper|helter|crane|bridge|ferry|turntable|swing|windmill|mill_sail|tram|weather|vane|lift|roundabout|bus_|bus[0-9]|^bus$|lock_gate|rotor|propeller|turbine|boat|^nod_(scarf|bag|top|red_balloon|wedding_dress|spout|lantern|tv_picture|crow)')
        with dst.open('w',newline='\n') as stream:
            stream.write('THNG\tmodel\tu\tv\tmetres\tBOBS\tBODY\ttriangles\tfront\n')
            for j,(x,y,z,yaw,scale,kind,flags,tint,seed,reach) in enumerate(struct.iter_unpack('<3f4H2If',read(b'THNG'))):
                name=names[kind-base]
                if reach<=0 or not (flags&0x4000 or candidates.search(name)):
                    continue
                move='static'
                if flags&0x4000:
                    move=['swell','turn','hang','rail'][struct.unpack_from('<I',bobs,seed*32)[0]]
                u,v=x/1024,z/1024
                front=95<=u<=443 and 48<=v<=119
                tri=struct.unpack_from('<I',mesh,kind*64+36)[0]//3
                solid=body[(kind-base)*48]
                counts[name,move,solid,tri,front]+=1
                stream.write(f'{j}\t{name}\t{u:.2f}\t{v:.2f}\t{y/434:.1f}\t{move}\t{solid}\t{tri}\t{int(front)}\n')
        for k,value in sorted(counts.items()):
            print(value,*k)


if __name__=='__main__':
    sweep(Path(sys.argv[1]),Path(sys.argv[2]))

