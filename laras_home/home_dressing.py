"""StreetDressing.finish inputs. Ground geometry is rebuilt by the DLL."""
import struct

from home_rooms import Level
from trg import read_trg


def recipe(compiler):
    base = compiler.stage/'DATA'
    rooms = Level(base/'GYM.PHD').rooms
    t = read_trg(base/'GYM.TRG', False)
    ni, nv = struct.unpack_from('<II', t['blob'])
    layers = [t['ids'].index(i)+1 for i in (6100, 6101, 3041, 592)]
    records = []
    for i, shadows in compiler.street_shadows.items():
        room = rooms[i]
        for f in struct.iter_unpack('<i4f6i', t['rooms'][i]['r44']):
            if f[0] == 0 and f[6]:
                # Source ranges, world origin, yard retile flag and elliptical
                # footprints. No vertex attributes or triangle indices.
                records.append(struct.pack('<6IiiII', *f[5:], room.x, room.z, int(i == 186), len(shadows))
                               + b''.join(struct.pack('<5d', *s) for s in shadows))
    return struct.pack('<4s7I', b'DRS1', ni, nv, *layers, len(records))+b''.join(records)
