"""run.py fit_x_air OLD NEW: air.map, where the wind finds something to carry (src/airborne.cpp). After everything that plants or fells a tree.

A square of 1024 blocks from the town's corner, a cell a block. Four bytes a cell: crowns that lose leaves in autumn, crowns in blossom, how far the
ground stands out of the land around it (snow smokes there), grass. Then the height of the ground in metres over the town's zero, half floats."""
import struct, sys
from pathlib import Path
import numpy as np
import scipy.ndimage as nd
sys.path.insert(0, str(Path(__file__).resolve().parent))
import addcar

THING = np.dtype([('p', '<f4', 3), ('yaw', '<u2'), ('scale', '<u2'), ('mesh', '<u2'), ('flags', '<u2'), ('tint', '<u4'), ('seed', '<u4'), ('far', '<f4')])
N = 1024
# crown radius in blocks at scale 1, share of the leaves that fall, blossom
TOWN = dict(tree_a=(1.9, 1, 0), tree_b=(1.9, 1, 0), tree_c=(1.6, .8, 0), tree_d=(1.8, 1, 0), tree_e=(1.7, .8, 1), tree_f=(1.6, .7, .7),
            greens_lime_tree=(2.1, 1, 0), greens_willow_tree=(2, .8, 0), greens_young_tree=(1, .8, 0))


def splat(x, z, w):
    m = np.zeros((N, N), 'f')
    ok = (x >= 0) & (x < N) & (z >= 0) & (z < N)
    np.add.at(m, (x[ok].astype(int), z[ok].astype(int)), w[ok])
    return m


def make(src):
    head, order, sec = addcar.load(str(src/'city.trc'))
    names = sec[b'PNAM'].decode().split('\0')
    th = np.frombuffer(sec[b'THNG'], THING)
    which = th['mesh'].astype(int)-head[3]
    leaf = np.zeros((N, N), 'f'); pink = np.zeros((N, N), 'f'); count = 0
    for name, (r, fall, bloom) in TOWN.items():
        if name not in names:
            continue
        t = th[which == names.index(name)]
        if not len(t):
            continue
        count += len(t); s = t['scale']/4096.; x, z = t['p'][:, 0]/1024, t['p'][:, 2]/1024
        area = np.pi*(r*s)**2
        m = splat(x, z, area)
        m = nd.gaussian_filter(m, r*.62)
        # fit_x_bloom writes a tree's kind into its colour: 5 the pink cherry, 6 the white thorn, whatever it was before
        kind = np.where(t['tint'] >> 28 == 0xD, t['tint'] >> 24 & 15, 0)
        if kind.any():
            flower = nd.gaussian_filter(splat(x, z, area*np.isin(kind, (5, 6))), r*.62); leaf += m*fall; pink += np.where(flower > 0, flower, m*bloom*(not kind.all()))
        else:
            leaf += m*fall; pink += m*bloom
    surf = np.frombuffer(sec[b'SURF'], 'u1'); w = int(len(surf)**.5); surf = surf.reshape(w, w)
    size = head[1]; k = w//size                                    # cells of SURF a block
    grass = ((surf & 7) == 3).reshape(size, k, size, k).mean((1, 3)).astype('f')
    if size < N:
        grass = np.pad(grass, ((0, N-size), (0, N-size)))
    hg = np.frombuffer(sec[b'HGHT'], '<i2'); w = int(len(hg)**.5); hg = hg.reshape(w, w).astype('f')/434
    land = hg[::(w-1)//size, ::(w-1)//size][:N, :N]
    if size < N:
        land = np.pad(land, ((0, N-size), (0, N-size)), 'edge')
    if b'HILL' in sec:                                              # the hill and all north of the town: a field of its own, half blocks
        a = struct.unpack_from('<8i', sec[b'HILL']); up = np.frombuffer(sec[b'HILL'], '<f4', offset=32).reshape(a[2], a[3])/434
        land = land.copy(); part = up[:-1:2, :-1:2]; land[a[0]:a[0]+part.shape[0], a[1]//2:a[1]//2+part.shape[1]] = part
    if (src/'hill.look').exists():
        with (src/'hill.look').open('rb') as f:
            h = f.read(120); g, n = struct.unpack('<I', h[8:12])[0], struct.unpack('<I', h[16:20])[0]
            f.seek(120+20*g*g); rows = np.fromfile(f, '<f4', 8*n).reshape(n, 8)
        x, z, s, kind = rows[:, 0]/1024, rows[:, 2]/1024, rows[:, 3]/4096, rows[:, 6]
        r = 1.9*np.minimum(s, 1.4)
        broad = kind < 4
        leaf += nd.gaussian_filter(splat(x, z, np.pi*r*r*broad), 1.2)
        print('wood', int(broad.sum()), 'of', n, 'kinds', np.bincount(np.maximum(kind, 0).astype(int)).tolist())
    out = np.zeros((N, N, 4), 'f')
    out[..., 0] = 1-np.exp(-1.3*leaf); out[..., 1] = 1-np.exp(-1.6*pink)
    crest = sum(np.maximum(land-nd.gaussian_filter(land, s), 0)/m for s, m in ((3, 2.2), (9, 6.), (24, 16.)))/1.6
    out[..., 2] = np.clip(crest, 0, 1)*np.clip((land-60)/30, 0, 1)             # quays and steps are no ridges; out[..., 3] = grass
    print('street trees', count, 'crowns', out[..., 0].mean((0, 1)).round(4), 'blossom cells', int((out[..., 1] > .1).sum()), 'land', land.min().round(1), land.max().round(1))
    # turned: a row of the picture runs along the town's z
    return (out*255+.5).astype('u1').transpose(1, 0, 2), land.T.astype('<f2')


def art(size=256):
    """Sixteen leaves and sixteen petals and downs, cut out of their magenta; under the cut the colour goes on, so that the small pictures have no rim."""
    from PIL import Image
    out = []
    for name in ('leaves', 'petals'):
        im = Image.open(Path(__file__).resolve().parent/'art/air'/(name+'.webp')).convert('RGB'); w = im.width//4
        for i in range(16):
            c = np.asarray(im.crop((i % 4*w, i//4*w, i % 4*w+w, i//4*w+w)), 'f')/255
            # how much magenta: red and blue over green, against what the thing itself may have (a pink petal has green too)
            m = np.clip((np.minimum(c[..., 0], c[..., 2])-c[..., 1])/.92, 0, 1); a = np.clip((1-m-.06)/.88, 0, 1)
            if name == 'petals': a = np.clip((1-m-.08)/.62, 0, 1)
            k = c-(1-a)[..., None]*np.array([1, 0, 1]); k = np.clip(k/np.maximum(a, .25)[..., None], 0, 1)
            k = np.where((a > .97)[..., None], c, k)
            if name == 'leaves': k[..., 2] = np.minimum(k[..., 2], np.maximum(k[..., 1]*1.05, .05))
            else: k[..., 1] = np.maximum(k[..., 1], .72*np.minimum(k[..., 0], k[..., 2]))
            solid = a > .75; near = nd.distance_transform_edt(~solid, return_distances=False, return_indices=True); k = np.where((a > .85)[..., None], k, k[tuple(near)])
            y, x = np.nonzero(a > .4); cy, cx = (y.min()+y.max())/2, (x.min()+x.max())/2; half = max(np.ptp(y), np.ptp(x))/2*1.06
            box = (cx-half, cy-half, cx+half, cy+half)
            rgb = Image.fromarray((k*255+.5).astype('u1')).transform((size, size), Image.EXTENT, box, Image.BICUBIC); al = Image.fromarray((a*255+.5).astype('u1'))
            al = al.transform((size, size), Image.EXTENT, box, Image.BICUBIC)
            out.append(np.dstack((np.asarray(rgb), np.asarray(al)))[::-1])
    return b'KMSLEAF1'+struct.pack('<2I', size, len(out))+np.stack(out).tobytes()


def fit(old, new):
    new.mkdir(exist_ok=True, parents=True)
    a, b = make(old)
    (new/'leaves.art').write_bytes(art())
    (new/'air.map').write_bytes(b'KMSAIR01'+struct.pack('<2I', N, 434)+a.tobytes()+b.tobytes())


if __name__ == '__main__':
    fit(*map(Path, sys.argv[1:]))
