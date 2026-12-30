"""Short roof stages for sweeping, re-leading and servicing the tank lids."""
from math import atan2, degrees
from joy_station import *

# LINES, 22:51. Two feet positions and missing reach in metres.
crossings = (
    (371721, 1188, 344379, 371721, 916, 346983, 0.41),
    (231348, 7946, 363732, 231422, 7946, 360740, 1.7),
    (399007, 50426, 392202, 399416, 50255, 394711, 0.41),
    (289440, 11663, 358337, 292151, 11982, 359256, 1.94),
    (296507, 12431, 344557, 297616, 12224, 342030, 0.86),
    (279211, 7408, 323791, 276716, 7807, 322432, 2.05),
    (281347, 12683, 370910, 279302, 12620, 372379, 0.51),
    (284607, 10662, 420222, 286028, 11076, 422411, 1.55),
    (221323, 12269, 367949, 223285, 12147, 366170, 0.72),
    (377704, 1625, 372193, 375891, 1386, 374774, 1.72),
    (274642, 14116, 398685, 274420, 14116, 395944, 1.13),
    (272769, 10296, 453747, 274919, 10499, 452987, 0.39),
    (410781, 1548, 346983, 409479, 955, 344379, 0.72),
    (268245, 8221, 374550, 271026, 8461, 373212, 2.31),
    (289695, 13884, 330057, 288868, 14412, 327878, 1.17),
    (212911, 9117, 354744, 213744, 9134, 357506, 1.47),
    (225670, 5260, 427590, 225205, 5624, 425192, 1.06),
    (313936, 10718, 335606, 314867, 11246, 337500, 0.66),
    (298921, 12354, 310684, 297315, 12882, 309305, 0.68),
    (299371, 10046, 448486, 298221, 10154, 446063, 1.15),
    (308931, 11196, 363455, 311166, 11196, 364899, 0.93),
    (250196, 12598, 384718, 251694, 12575, 382859, 0.27),
    (286248, 9044, 459041, 288719, 9367, 458742, 1.09),
    (308675, 12424, 326286, 306452, 12424, 325056, 0.65),
    (317374, 13542, 319698, 319928, 13627, 319740, 0.82),
)


def landing(length):
    m = model()
    # Local x is out over the gap. Narrow iron toes go back beside the stack.
    for j in range(5):
        z = (j-2)*.245
        m.box(.14, -.069, z-.118, length, 0, z+.118, 'boards' if j%2 else 'planks')
    for z in (-.46, .46):
        m.box(-.45, -.156, z-.042, length+.02, -.07, z+.042, 'steel')
        m.bars((-.18, -.86, z), (length*.78, -.15, z), .068, 'rust')
        m.box(-.22, -.89, z-.064, -.14, -.11, z+.064, 'steel')
        for x in (.22, length-.13):
            m.lathe([(.026, .001), (.026, .014)], 5, 'steel', (x, 0, z))
    m.box(length-.057, -.136, -.62, length+.017, .012, .62, red)
    return m


def repairs(w):
    k = w.k
    for x, y, z, u, h, v, short in crossings:
        a, b = np.array([x, y, z]), np.array([u, h, v], float)
        # Traffic, tree canopy and the moving liner's berth are not masonry.
        if h < 2000 or k.surf[int(u/256), int(v/256)] & 8:
            continue
        d = unit((a-b)*[1, 0, 1])
        half = np.cross(Y, d)*.61*M
        length = next(t for t in (1., 1.5, 2., 2.5, 2.85) if t >= short+.39)
        name = 'stage_'+str(round(length*100))
        b += Y*22
        tip = b+d*length*M
        w.put(name, b, None if name in w.library else landing(length), degrees(atan2(d[2], d[0])), far=84)
        w.wall(b+.14*d*M, tip, 1.22, .078, 10)
        w.hold(tip-half, tip+half, holds.LEDGE, d[[0, 2]], flags=1, room=2.3)
