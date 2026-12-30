"""Room 86. The plots reserve their cells until the grounds and the scenery have been laid out."""
import struct

import church
import country


def open_plots(land):
    for x, z in church.GRAVES:
        tile = land.sector(86, x, z)
        if tile[3] != -127 or tile[0]:
            raise ValueError(f'Expected a reserved grave plot at {x}, {z}')
        # Across each row the grass has exactly the same plane, including the tilt at the south wall.
        for dx, dz in ((0, 1), (1, 0), (-1, 0), (0, -1)):
            other = land.sector(86, x+dx, z+dz)
            if other[3] != -127 and all(country.H(x+a, z+b) == country.H(x+a+dx, z+b+dz)
                                        for a in (0, 1) for b in (0, 1)):
                tile[:] = other
                break
        else:
            raise ValueError(f'No matching ground at {x}, {z}')


def part():
    """Boxes straight from the builder. Keep the steps and cross arms at their own heights."""
    data = bytearray()

    class Stones:
        def box(self, mat, x0, x1, top, bottom, z0, z1, **kwargs):
            data.extend(struct.pack('<6i', *map(round, (x0, x1, top, bottom, z0, z1))))

    for k, (x, z) in enumerate(church.GRAVES):
        church.headstone(Stones(), x, z, cross=k % 4 == 1)
    return b'YARD'+struct.pack('<I', len(data))+data
