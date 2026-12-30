"""run.py fit_j_dark OLD NEW. The last stretches home."""
import sys
from pathlib import Path

import numpy as np

import addcar
from fit_j_lantern import Lamps, M, S, occupancy
from fit_s_night import world_of
from pack import CHNK, THING


# Mesh, scale, light colour. Shorter arms in the yards beside the warehouses.
QUAY = 'lamp_quay', 1, (.83, .93, 1)
ESTATE = 'greens_park_lamp', 1.12, (1, .56, .21)
YARD = 'lamp_tall', .70, (1, .51, .14)
GATE = 'lamp_old', 1, (1, .62, .28)
PARK = 'greens_park_lamp', 1, (1, .74, .41)
SEA = 'greens_park_lamp', 1, (.88, .96, 1)
OLD = 'lamp_old', 1, (1, .78, .48)
CORNER = 'lamp_old', .63, (1, .78, .48)

# Surveyed pavement edges in blocks, yaw in degrees, reach in metres, power.
# A single row along the water serves several walks over the same apron.
STANDS = {
    QUAY: [
        (480.8698, 383.7993, 86, 15, 1.07),
        (480.7493, 370.6026, 262, 17, 1.24),
        (477.4212, 357.8416, 79, 17, 1.24),
        (475.3308, 345.1441, 240, 13, 1.52),
        (462.9700, 342.1766, 9, 17, 1.24),
        (451.0634, 342.1540, 122, 17, 1.24),
        (453.8639, 299.8835, 223, 17, 1.24),
        (443.0367, 296.1693, 33, 17, 1.24),
        (432.9315, 289.2345, 217, 17, 1.24),
        (319.4858, 258.8300, 242, 20, 1.53),
        (333.2585, 262.9976, 189, 19, 1.46),
        (347.1001, 265.3439, 207, 15, 1.13),
        (376.7924, 275.1301, 27, 17, 1.24),
        (366.1192, 268.0258, 231, 17, 1.24),
        (357.5015, 259.3957, 232, 17, 1.24),
        (454.4736, 322.9785, 202, 17, 1.24),
        (447.5679, 313.5595, 61, 18, 1.36),
        (436.3864, 314.6980, 181, 17, 1.24),
        (479.9531, 304.4029, 300, 17, 1.24),
        (327.7865, 193.2107, 162, 11, 1.48),
        (342.0009, 194.9726, 14, 9.6, 1.84),
        (406.3036, 280.6155, 12, 17, 1.24),
        (419.2979, 281.8848, 197, 17, 1.24),
        (79.4070, 221.8156, 344, 18, 1.3),
        (367.3400, 321.4105, 72, 17, 1.24),
        (100.8796, 218.7928, 355, 17, 1.24),
        (466.6140, 298.4830, 207, 17, 1.24),
        (458.6002, 311.1217, 340, 20, 1.56),
        (465.9856, 321.6657, 270, 19, 1.45),
        (477.9001, 318.7327, 288, 17, 1.24),
        (469.6757, 310.3186, 120, 14, 1.17),
    ],
    ESTATE: [
        (138.0185, 505.9025, 358, 13, 1.04),
        (152.0871, 505.5326, 358, 12, 1.03),
        (164.7853, 505.3630, 357, 12, 0.92),
        (6.9012, 396.8667, 275, 12, 0.92),
        (6.5651, 385.0554, 90, 10, 0.79),
        (26.1460, 123.4520, 149, 8, 1.49),
        (13.9393, 130.1994, 149, 12, 0.92),
        (53.3704, 505.3812, 1, 12, 0.92),
        (65.5025, 505.4349, 0, 12, 0.92),
        (77.4513, 6.5651, 180, 12, 0.92),
        (6.5651, 431.2405, 90, 10, 0.67),
        (20.1217, 505.6102, 3, 11, 0.8),
        (184.7588, 38.9415, 196, 12, 0.92),
        (55.9913, 393.4583, 188, 12, 0.92),
        (15.1020, 483.2488, 270, 12, 0.92),
        (150.0271, 24.2828, 155, 12, 0.92),
        (119.6630, 6.8355, 182, 12, 0.92),
        (19.5076, 472.4004, 319, 12, 0.92),
        (103.9506, 478.5281, 170, 12, 0.92),
        (33.7494, 472.3474, 70, 12, 0.92),
        (182.8064, 6.2382, 178, 12, 0.92),
    ],
    YARD: [
        (351.8906, 478.5023, 96, 15, 1.33),
        (312.7324, 501.4747, 25, 17, 1.52),
        (450.5377, 499.1961, 197, 17, 1.52),
        (300.8506, 481.2359, 269, 17, 1.52),
        (365.3531, 282.0182, 216, 17, 1.52),
        (367.0622, 498.2490, 268, 17, 1.52),
        (237.1641, 485.6581, 176, 17, 1.52),
        (314.8551, 484.0313, 79, 17, 1.52),
        (244.4308, 497.7804, 188, 17, 1.52),
        (343.8062, 276.7275, 108, 17, 1.52),
    ],
    GATE: [
        (299.7998, 499.0510, 179, 14, 1.18),
        (354.8617, 275.7122, 41, 14, 1.18),
    ],
    SEA: [
        (244.7315, 37.6504, 68, 6.95, 1.58),
    ],
    PARK: [
        (318.5299, 396.8717, 180, 5.25, 0.71),
        (330.9895, 402.5514, 114, 12, 1),
        (105.6129, 255.9524, 56, 11, 0.89),
        (307.5367, 414.9366, 180, 9, 0.77),
        (383.9376, 374.5082, 26, 11, 0.89),
        (317.9165, 269.9986, 276, 9.8, 0.82),
    ],
    OLD: [
        (318.1777, 283.1867, 297, 14, 1.22),
        (107.7021, 242.9036, 0, 14, 1.22),
        (93.5018, 243.0404, 141, 14, 1.22),
        (8.8327, 248.4954, 153, 14, 1.22),
        (268.8530, 341.4162, 323, 9.45, 1.79),
        (8.7307, 287.5845, 119, 14, 1.22),
        (260.1379, 436.6819, 175, 15, 1.31),
        (5.2814, 300.6032, 85, 14, 1.22),
    ],
    # Keep the pool inside the little forecourt, off the facing wall.
    CORNER: [
        (163.7517, 344.9764, 225, 4.04, 3.9),
    ],
}

# Face of the wall, height above datum in metres, bearing of the bracket.
BRACKETS = [
    (438.64194, 497.99283, 3.594, 172.49625),
    (277.90390, 499.36798, 3.196, 180),
    (355.67102, 489.64597, 3.423, -1.5254755),
    (275.83066, 487.65070, 3.196, 0),
]


def put(k, kind, x, z, yaw, scale=1, y=None, far=45):
    t = np.zeros(1, THING)[0]
    mesh = k.head[3]+k.names.index(kind)
    t['mesh'] = mesh
    t['p'] = x, k.ground(x, z)-6 if y is None else y, z
    t['yaw'] = round(yaw*65536/360) % 65536
    t['scale'] = round(scale*4096)
    t['seed'] = (round(x)*73856093 ^ round(z)*19349663) & 0xffffff
    t['tint'] = 0xffffffff
    t['far'] = far*M
    if kind in ('lamp_old', 'lamp_tall'):
        old = k.things[(k.things['mesh'] == mesh) & (k.things['far'] > 0)]
        t['tint'] = old[0]['tint']
    k.props.append(t)
    return t


def light(k, t, reach, power, colour):
    p = world_of(t, k.pane(t['mesh']))
    # Positive power follows the photocell. Half a unit suppresses the halo
    # billboard only. The emissive glass and the pool on the flags remain.
    return [*p, int(reach*M)+.5, *colour, power]


def streets(k):
    lamps = []
    for (kind, scale, colour), places in STANDS.items():
        for u, v, yaw, reach, power in places:
            t = put(k, kind, u*S, v*S, yaw, scale, far=185)
            lamps.append(light(k, t, reach, power, colour))
    for u, v, height, yaw in BRACKETS:
        a = np.radians(yaw)
        x = u*S+.175*M*np.sin(a)
        z = v*S-.175*M*np.cos(a)
        t = put(k, 'high_lamp.4', x, z, yaw, y=height*M, far=105)
        lamps.append(light(k, t, 11.5, .92, (1, .66, .33)))
    return lamps


def details(k):
    # The coping is part of a scaled wall on the north walk.
    wall = k.prop('obj2_wall_garden_0', 151.1619, 506.6235)
    x, y, z = world_of(wall, (.77*M, 1.12*M, 0))
    put(k, 'nod_black_cat', x, z, 0, y=y)

    # Offsets from the foot of each post, in metres.
    put(k, 'goods3_bucket', 475.3308*S+.72*M, 345.1441*S, 50)
    put(k, 'nod_tricycle', 26.1460*S-.58*M, 123.4520*S-1.00*M, 14)
    put(k, 'high_bucket.49', 330.9895*S-.7*M, 402.5514*S, 90)
    put(k, 'nod_lamp_umbrella', 268.8530*S, 341.4162*S, 104)
    put(k, 'nod_hat_bag', 260.1379*S, 436.6819*S-.72*M, 0)
    # A hand lamp left on the early milk round.
    t = put(k, 'night_lamp', 6.5651*S-.65*M, 431.2405*S+.40*M, 30)
    return light(k, t, 2.65, .38, (1, .43, .12))


def check(k, lamps):
    before, after = occupancy(k.old_lights), occupancy(np.vstack((k.old_lights, lamps)))
    changed = after > before
    print('squares gaining light', changed.sum(), 'busiest of those', after[changed].max())
    if np.any(changed & (after > 21)):
        raise ValueError(('keep two guest slots', np.argwhere(changed & (after > 21))))

    # Exclude even the plan of each playable interior, at every height.
    rooms = np.frombuffer(k.sec[b'ROOM'], 'S16,3f,2f,3f,9i')
    along = rooms['f2']
    across = along[:, ::-1]*[1, -1]
    width, depth, _ = rooms['f3'].T*M
    for x, _, z, reach in lamps[:, :4]:
        d = [x, z]-rooms['f1'][:, ::2]
        u = np.maximum(0, abs((d*along).sum(1))-width/2)
        v = (d*across).sum(1)
        if np.any(np.hypot(u, v-v.clip(-depth, 0)) <= reach):
            raise ValueError(('light reaches room', x/S, z/S))


def save(k, dest, lamps):
    # Give these small props a single spare GDS3 draw span. Prefer an empty
    # chunk near the middle. Only pad the prop test in gather, never the
    # ground sphere (that would also draw distant streets behind the eye).
    chunks = np.frombuffer(k.sec[b'CHNK'], CHNK).copy()
    spans = np.frombuffer(k.sec[b'GDS3'], '<u4').reshape(-1, 2).copy()
    free = np.flatnonzero(spans[:, 1] == 0)
    if not len(free):
        raise ValueError('no free GDS3 span')
    load = chunks['things'][free, 1]+chunks['cells'][free, 1]
    distance = np.linalg.norm(chunks['c'][free][:, ::2]-256*S, axis=1)
    j = free[np.lexsort((distance, load))[0]]
    c = chunks[j]
    rows = k.props
    for t in rows:
        mesh = k.kinds[t['mesh']]
        centre = np.array(world_of(t, mesh['c']))
        radius = float(mesh['r'])*int(t['scale'])/4096+2
        pad = np.linalg.norm(c['c']-centre)+radius-c['r']
        c['pad'] = max(int(c['pad']), int(np.ceil(pad)))
    spans[j] = len(k.things), len(rows)
    k.sec[b'GDS3'] = spans.tobytes()
    k.sec[b'CHNK'] = chunks.tobytes()
    k.sec[b'THNG'] += np.array(rows, THING).tobytes()
    k.sec[b'LAMP'] += lamps.tobytes()
    print('added', len(rows), 'things in one span and', len(lamps), 'lights')
    dest.mkdir(parents=True, exist_ok=True)
    addcar.save(str(dest/'city.trc'), k.head, k.order, k.sec)


def main(src, dest):
    if Path(src).resolve() == Path(dest).resolve():
        raise ValueError('use a separate output directory')
    k = Lamps(src)
    lamps = np.array([*streets(k), details(k)], '<f4')
    check(k, lamps)
    save(k, Path(dest), lamps)


if __name__ == '__main__':
    main(*sys.argv[1:])
