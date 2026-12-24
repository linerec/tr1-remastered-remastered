"""Which room owns which block of the new country, the doors between them, and what of the old level stays."""
import numpy as np

S, Y, SKY, BED_Y = 1024, 2560, -24576, 10240
WALL = [0, 65535, 255, -127, 255, -127]
CITY, WATER, WINGS = 253, 179, 104
KEEP = [*range(0, 102), *range(105, 119), 144, 145, 153, 154, 162, 163, 171, 172, *range(179, 186), CITY]
SEA_ROOMS = (92, 93, 94, 95, 96, 145, 154, 163, 172, 184, 185)

# Plots of the new country: {room: (x0, z0, x1, z1)}. North of z 248 every number keeps the place it had.
PLOTS = {}


def plots():
    if PLOTS:
        return PLOTS
    rows = (10, 40, 67, 97, 127, 157, 187, 217, 248)
    west = (249, 250, 251, 252, 200, 201, 202, 203, 204, 205, 206, 207, 208, 209, 210, 198)
    for k, r in enumerate(west):
        j, i = divmod(k, 2)
        PLOTS[r] = (-48, -18)[i], rows[j], (-18, 12)[i], rows[j+1]
    PLOTS[102], PLOTS[103] = (12, 10, 27, 40), (12, 40, 27, 67)
    PLOTS[119], PLOTS[120], PLOTS[199] = (12, 67, 42, 97), (42, 67, 71, 97), (71, 76, 100, 97)
    PLOTS[121], PLOTS[122], PLOTS[123] = (12, 97, 42, 128), (42, 97, 71, 128), (71, 97, 100, 128)
    pool = iter((124, 125, 126, 127, 128, 129, 130, 131, 132, 133, 134, 135, 136, 137, 138, 141, 142, 143, 146, 147, 148, 149, 150, 151))
    xs = (12, 42, 72, 102, 132, 150, 166)
    for z, z1 in ((128, 158), (158, 188), (188, 218), (218, 248)):
        for x, x1 in zip(xs, xs[1:]):
            PLOTS[next(pool)] = x, z, x1, z1
    PLOTS[139], PLOTS[140] = (166, 128, 188, 152), (188, 128, 210, 152)
    old = {}
    for j, r in enumerate((173, 186, 188, 190, 192, 194, 196)):
        old[r], old[r+1] = (12, 248+30*j), (42, 248+30*j)
    for j in range(7):
        old[211+2*j], old[212+2*j] = (-48, 248+30*j), (-18, 248+30*j)
        for i in range(3):
            old[(175 if j == 0 else 225+3*(j-1))+i] = 72+30*i, 248+30*j
    for i, r in enumerate(range(243, 249)):
        old[r] = -18+30*i, 458
    old[197] = 42, 428
    for r, (x, z) in old.items():
        PLOTS[r] = x, z, x+30, z+30
    PLOTS[152] = -48, 458, -18, 488
    for k, r in enumerate((156, 157, 158, 159, 160, 161, 164)):                # off the cliffs: nobody walks there, the chalk leans out into them
        PLOTS[r] = 162, 278+30*k, 190, 308+30*k
    PLOTS[178], PLOTS[155] = (162, 248, 190, 278), (190, 248, 212, 278)
    return PLOTS


def stubs():
    """Numbers nobody needs now. They stay in the level as closed rooms of one block."""
    return [r for r in range(CITY) if r not in KEEP and r not in plots() and r != WINGS]


def owners():
    """{(x, z): room} of the new country."""
    out = {}
    for r, (x0, z0, x1, z1) in plots().items():
        for x in range(x0, x1):
            for z in range(z0, z1):
                assert (x, z) not in out, (x, z, r, out[x, z])
                out[x, z] = r
    return out


if __name__ == '__main__':
    p = plots()
    print(len(p), 'rooms of country,', len(stubs()), 'spare:', stubs(), len(owners()), 'blocks')
    assert max(max(b[2]-b[0], b[3]-b[1]) for b in p.values()) <= 31
