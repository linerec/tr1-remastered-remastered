"""Extract only SAND. Use heavy.sh and py.sh, passing city.trc and a new output path.

Run the beach_day_test executable with that output file and the word room.
The default is 30 frames a second. An extra argument gives the quick 1 Hz pass.
"""
from pathlib import Path
import struct
import sys
import numpy as np


def extract(source, target):
    with source.open('rb') as f:
        header = f.read(32)
        assert header[:8] == b'TRCITY01'
        count = struct.unpack_from('<I', header, 8)[0]
        for _ in range(count):
            tag, stride, start, size = struct.unpack('<4sIQQ', f.read(24))
            if tag == b'SAND':
                break
        else:
            raise ValueError('SAND missing')
        assert stride == 2 and size == 193*1025*2
        f.seek(start)
        grid = np.frombuffer(f.read(size), '<i2').reshape(193, 1025)
    # Test bed begins at u=330, v=0 and runs out into deep water.
    bed = np.full((800, 201), -4260, dtype='<f4')
    bed[:, :185] = grid[8:, :800].T
    with target.open('xb') as out:
        bed.tofile(out)


if __name__ == '__main__':
    extract(*map(Path, sys.argv[1:3]))
