"""The coast: a footpath from the churchyard over the downs to the cliffs, the cove and the sea at golden hour.

This first part is the test bed: water layers (record type 1) laid in the east field so that
their parameters can be read off in game, and the sky calibration.
"""
import json
import math
import os

import numpy as np

import country
from country import S, VDT, Y

HERE = os.path.dirname(os.path.abspath(__file__))
GAME = os.environ.get('TR123_GAME') or r'C:\Program Files (x86)\Steam\steamapps\common\Tomb Raider I-III Remastered'   # the game folder (build.ps1 reads TR123_GAME too)

# textures the coast needs that GYM lacks: key -> source file (DDS copied as is, PNG converted)
TEXSRC = {
    'sea_a': os.path.join(GAME, '3', 'TEX', '226.DDS'),
    'sea_b': os.path.join(GAME, '3', 'TEX', '227.DDS'),
    'sea_n': os.path.join(GAME, '3', 'TEX', '1218.DDS'),
    'surf_a': os.path.join(GAME, '3', 'TEX', '3104.DDS'),
    'surf_b': os.path.join(GAME, '3', 'TEX', '3106.DDS'),
    'sand': os.path.join(GAME, '3', 'TEX', '232.DDS'),          # TR3 Coastal Village: sand
    'rock': os.path.join(GAME, '3', 'TEX', '267.DDS'),          # blue-grey cliff rock
    'rock2': os.path.join(GAME, '3', 'TEX', '268.DDS'),
}

BLEND_TYPES = {1}                   # records whose triangles go in the third (blended) index range


def vtx(room_x0, room_z0, pts, normal, layer, uvs, l, c):
    """VDT vertices of triangles (0,1,2), (0,2,3) of a quad; l, c: (r, g, b) or scalars"""
    v = np.zeros(6, VDT)
    for j, k in enumerate((0, 1, 2, 0, 2, 3)):
        x, y, z = pts[k]
        v[j]['p'][:3] = (int(round(x - room_x0)), int(round(y)), int(round(z - room_z0)))
        v[j]['n'][:3] = np.clip(np.round(np.asarray(normal) * 127 + 127), 0, 254)
        v[j]['n'][3] = layer
        v[j]['l'][:3] = l; v[j]['c'][:3] = c
        v[j]['l'][3] = uvs[k][0]; v[j]['c'][3] = uvs[k][1]
    return v


def flat_patch(r, layer, x0, z0, x1, z1, y, T, l, c, uv_v=None):
    """a flat horizontal patch (seen from above) cut in T-sized cells; uv_v=(v0, v1) maps v across each cell"""
    out = []
    for xa in np.arange(x0, x1, T):
        for za in np.arange(z0, z1, T):
            xb, zb = min(xa + T, x1), min(za + T, z1)
            u0, u1 = 0, int(round((xb - xa) / T * 255))
            if uv_v is None:
                v0, v1 = 0, int(round((zb - za) / T * 255))
            else:
                v0, v1 = uv_v
            pts = [(xa, y, zb), (xb, y, zb), (xb, y, za), (xa, y, za)]
            uvs = [(u0, v0), (u1, v0), (u1, v1), (u0, v1)]
            out.append(vtx(r['x0'], r['z0'], pts, (0.0, -1.0, 0.0), layer, uvs, l, c))
    return np.concatenate(out)


def test_patches(hd, L, C):
    """append test water patches to the east field room's HD list"""
    r = [x for x in C.rooms if x['key'] == 'E2M'][0]
    lst = hd[r['index']]

    def add(rtype, params, V):
        lst.append((rtype, tuple(float(p) for p in params), V, np.arange(len(V), dtype=np.uint32)))

    def gy(x0, z0, x1, z1):
        xs = np.linspace(x0, x1, 9); zs = np.linspace(z0, z1, 9)
        X, Z = np.meshgrid(xs, zs)
        return float(Y(X, Z).min()) - 200
    B = lambda a: a * S
    # A: the TR3 Coastal Village sea as it is (four layers)
    x0, z0, x1, z1 = B(116), B(30), B(122), B(36); y = gy(x0, z0, x1, z1)
    add(1, (0, -0.3, 6e-05, 100), flat_patch(r, L['sea_a'], x0, z0, x1, z1, y, 2048, 59, (124, 164, 163)))
    add(1, (0, -0.35, 6e-05, 100), flat_patch(r, L['sea_b'], x0, z0, x1, z1, y + 5, 2048, 59, (124, 164, 153)))
    add(1, (-0.03, -0.015, 6e-05, 100), flat_patch(r, L['sea_n'], x0, z0, x1, z1, y - 5, 2048, 27, (84, 84, 84)))
    add(1, (0.025, 0.02, 6e-05, 100), flat_patch(r, L['sea_n'], x0, z0, x1, z1, y, 2048, 27, (84, 84, 84)))
    # B: the same with the last two parameters zero
    x0, z0, x1, z1 = B(123), B(30), B(129), B(36); y = gy(x0, z0, x1, z1)
    add(1, (0, -0.3, 0, 0), flat_patch(r, L['sea_a'], x0, z0, x1, z1, y, 2048, 59, (124, 164, 163)))
    add(1, (0, -0.35, 0, 0), flat_patch(r, L['sea_b'], x0, z0, x1, z1, y + 5, 2048, 59, (124, 164, 153)))
    add(1, (-0.03, -0.015, 0, 0), flat_patch(r, L['sea_n'], x0, z0, x1, z1, y - 5, 2048, 27, (84, 84, 84)))
    add(1, (0.025, 0.02, 0, 0), flat_patch(r, L['sea_n'], x0, z0, x1, z1, y, 2048, 27, (84, 84, 84)))
    # C: one layer, a large fourth parameter
    x0, z0, x1, z1 = B(116), B(38), B(122), B(44); y = gy(x0, z0, x1, z1)
    add(1, (0, -0.3, 6e-05, 2000), flat_patch(r, L['sea_a'], x0, z0, x1, z1, y, 2048, 59, (124, 164, 163)))
    # D: surf strips, the TR3 way: v 0..31 across a 1024 strip, u along it; scrolling toward +z
    x0, z0, x1, z1 = B(123), B(38), B(129), B(44); y = gy(x0, z0, x1, z1)
    for zz in range(int(z0), int(z1), 1024):
        add(1, (0.15, 0.25, 0.0001, 5), flat_patch(r, L['surf_a'], x0, zz, x1, zz + 1024, y, 1024, 200, (0, 0, 0), uv_v=(31, 0)))
        add(1, (-0.15, 0.25, 5e-05, 3), flat_patch(r, L['surf_b'], x0, zz, x1, zz + 1024, y - 4, 1024, 200, (0, 0, 0), uv_v=(31, 0)))
    # E: what the vertex channels do (static layer, 2 x 2 blocks each), from x 116 along z 46..48
    y = gy(B(116), B(46), B(130), B(48))
    tests = [(255, (255, 0, 0)), ((255, 0, 0), 255), (60, 255), (255, 60), (128, 128), (0, 255)]
    for k, (l, c) in enumerate(tests):
        xa = B(116 + 2 * k + (k > 0) * 0)
        add(1, (0, 0, 0, 0), flat_patch(r, L['sea_n'], xa, B(46), xa + B(2) - 128, B(48), y, 2048, l, c))
    # F: the same texture opaque (type 0) for reference
    add(0, (0, 0, 0, 0), flat_patch(r, L['sea_n'], B(128), B(46), B(130), B(48), y, 2048, 128, 128))


# ---------------------------------------------------------------- light, haze, sky
SKY = os.environ.get('SKY', os.path.join(HERE, 'out', 'sky', 'golden.png'))
_meta = os.path.splitext(SKY)[0] + '.json'
SUN_AZ = 70.0                       # the sun: azimuth from +z toward +x (degrees): over the sea, east-north-east
SUN_EL = json.load(open(_meta))['sun_el'] if os.path.exists(_meta) else 9.0
_a, _e = math.radians(SUN_AZ), math.radians(SUN_EL)
SUN_DIR = (math.cos(_e) * math.sin(_a), -math.sin(_e), math.cos(_e) * math.cos(_a))     # toward the sun, y down
SUN_RGB = (0.320, 0.308, 0.286)     # white: the gold goes by the hour (src/home_tone.h, which knows a level by exactly these)
FOG_RGB = (0.40, 0.33, 0.25)        # linear; a warm golden haze
SKY_AZ0, SKY_TOP, SKY_BOT = SUN_AZ, 90.0, -90.0   # the panorama's centre azimuth (the sun) and elevation range


def sky_tiles(dome, outdir):
    """bake the sky panorama into the dome's tiles: {old tile id: png path}"""
    from PIL import Image
    import skybake
    os.makedirs(outdir, exist_ok=True)
    img = np.asarray(Image.open(SKY).convert('RGB'), np.float32) / 255.0
    sample = skybake.equirect_sampler(img, SKY_AZ0, SKY_TOP, SKY_BOT)
    import farrange                                       # the far ranges and the Great Wall over them, west
    farrange.FOG_SRGB = tuple(float(c) ** (1 / 2.2) for c in FOG_RGB)
    sample = farrange.wrap(sample, SUN_AZ)
    out = {}
    for tid, a in dome.bake(sample).items():
        p = os.path.join(outdir, f'sky_{tid}.png')
        Image.fromarray(a).save(p)
        out[tid] = p
    return out
