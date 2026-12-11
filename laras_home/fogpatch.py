"""Test tool: scale the haze of build/GYM.TRG's global 40-byte records (AABB, rgb, distance).
Args: rgb_scale [distance]. Prints the records before and after."""
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
p = os.path.join(HERE, 'build', 'GYM.TRG')
b = bytearray(open(p, 'rb').read())
nsec = struct.unpack_from('<I', b, 4)[0]
o = 8 + nsec * 24
c1 = struct.unpack_from('<b', b, o + 26)[0]
o += 28
sc = float(sys.argv[1])
dist = float(sys.argv[2]) if len(sys.argv) > 2 else None
for k in range(c1):
    r = o + k * 40
    box = struct.unpack_from('<6i', b, r)
    f = struct.unpack_from('<4f', b, r + 24)
    nf = [f[0] * sc, f[1] * sc, f[2] * sc, dist if dist is not None else f[3]]
    struct.pack_into('<4f', b, r + 24, *nf)
    print(k, box, f, '->', nf)
open(p, 'wb').write(bytes(b))
