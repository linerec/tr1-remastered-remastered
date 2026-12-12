"""Classic (PHD) mesh preview: a moveable's meshes (tree offsets, no rotations) or a static mesh, textured, front
(-z looking +z) and side views. Args: LEVEL obj:<id> | static:<id> [out.png]  (LEVEL: a TR1 level name, or 'build')"""
import os
import struct
import sys

import numpy as np
from PIL import Image, ImageDraw

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import read_level, GAME  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))


def load(lv):
    return read_level(os.path.join(HERE, 'build', 'GYM.PHD') if lv == 'build' else os.path.join(GAME, '1', 'DATA', lv + '.PHD'))


def parse_mesh(md, off):
    o = off
    cx, cy, cz = struct.unpack_from('<hhh', md, o); o += 6
    o += 4
    nv = struct.unpack_from('<h', md, o)[0]; o += 2
    V = np.array(struct.unpack_from('<%dh' % (nv * 3), md, o), float).reshape(-1, 3); o += nv * 6
    nn = struct.unpack_from('<h', md, o)[0]; o += 2
    o += nn * 6 if nn > 0 else -nn * 2
    faces = []
    for kind, n_idx, size in (('tq', 4, 10), ('tt', 3, 8), ('cq', 4, 10), ('ct', 3, 8)):
        n = struct.unpack_from('<h', md, o)[0]; o += 2
        for k in range(n):
            w = struct.unpack_from('<%dH' % (n_idx + 1), md, o + k * size)
            faces.append((kind, list(w[:n_idx]), w[n_idx]))
        o += n * size
    return V, faces


def mesh_list(L, spec):
    md = L.meshdata[1]
    ptr = struct.unpack('<%dI' % L.meshptrs[0], L.meshptrs[1])
    kind, i = spec.split(':'); i = int(i)
    out = []
    if kind == 'static':
        s = [s for s in L.staticmeshes if s[0] == i][0]
        out.append((parse_mesh(md, ptr[s[1]]), np.zeros(3)))
        return out
    n, raw = L.moveables
    mv = [struct.unpack_from('<IHHIIH', raw, k * 18) for k in range(n)]
    m = [m for m in mv if m[0] == i][0]
    tree = struct.unpack('<%di' % (L.meshtrees[0]), L.meshtrees[1])
    fr = L.frames[1]
    off = np.array(struct.unpack_from('<3h', fr, m[4] + 12), float)
    pos = off.copy()
    stack = []
    for k in range(m[1]):
        if k:
            fl, x, y, z = tree[m[3] + (k - 1) * 4: m[3] + k * 4]
            if fl & 1:
                pos = stack.pop()
            if fl & 2:
                stack.append(pos.copy())
            pos = pos + np.array([x, y, z], float)
        out.append((parse_mesh(md, ptr[m[2] + k]), pos.copy()))
    return out


def render(L, meshes, size=360):
    pal = np.clip(np.frombuffer(L.palette, np.uint8).reshape(256, 3).astype(int) * 4, 0, 255).astype(np.uint8)
    tiles = [Image.fromarray(pal[np.frombuffer(t, np.uint8).reshape(256, 256)]) for t in L.tiles8]
    alpha = [Image.fromarray(((np.frombuffer(t, np.uint8).reshape(256, 256) != 0) * 255).astype(np.uint8)) for t in L.tiles8]
    allv = np.concatenate([V + p for (V, f), p in meshes])
    views = []
    for ax_u, ax_v, ax_d, sgn in ((0, 1, 2, 1), (2, 1, 0, -1)):
        lo = allv.min(0); hi = allv.max(0)
        ext = max(hi[ax_u] - lo[ax_u], hi[ax_v] - lo[ax_v], 1)
        sc = (size - 20) / ext
        img = Image.new('RGB', (size, size), (60, 60, 70))
        polys = []
        for (V, F), p in meshes:
            W = V + p
            for kind, ids, t in F:
                P = W[ids]
                polys.append((P[:, ax_d].mean() * sgn, P, kind, ids, t))
        polys.sort(key=lambda e: -e[0])
        for _, P, kind, ids, t in polys:
            pts = [(10 + (q[ax_u] - lo[ax_u]) * sc, 10 + (q[ax_v] - lo[ax_v]) * sc) for q in P]
            if kind[0] == 'c':
                ImageDraw.Draw(img).polygon(pts, fill=tuple(int(c) for c in pal[t & 0xFF]))
                continue
            attr, tile, uv = L.objtex[t & 0x7FFF]
            tc = [(c[1], c[3]) for c in uv][:len(pts)]
            for tri in ((0, 1, 2), (0, 2, 3)) if len(pts) == 4 else ((0, 1, 2),):
                A = np.array([[pts[k][0], pts[k][1], 1] for k in tri], float)
                if abs(np.linalg.det(A)) < 1e-6:
                    continue
                cu = np.linalg.solve(A, [tc[k][0] for k in tri]); cv = np.linalg.solve(A, [tc[k][1] for k in tri])
                warped = tiles[tile & 0x7FFF].transform((size, size), Image.AFFINE, tuple(cu) + tuple(cv), Image.NEAREST)
                wa = alpha[tile & 0x7FFF].transform((size, size), Image.AFFINE, tuple(cu) + tuple(cv), Image.NEAREST)
                mask = Image.new('L', (size, size), 0)
                ImageDraw.Draw(mask).polygon([pts[k] for k in tri], fill=255)
                mask = Image.fromarray(np.minimum(np.array(mask), np.array(wa)))
                img.paste(warped, (0, 0), mask)
        views.append(img)
    out = Image.new('RGB', (size * 2 + 4, size), (0, 0, 0))
    out.paste(views[0], (0, 0)); out.paste(views[1], (size + 4, 0))
    return out, allv.min(0), allv.max(0)


if __name__ == '__main__':
    L = load(sys.argv[1])
    ms = mesh_list(L, sys.argv[2])
    img, lo, hi = render(L, ms)
    name = sys.argv[3] if len(sys.argv) > 3 else f'{sys.argv[1]}_{sys.argv[2].replace(":", "")}.png'
    img.save(os.path.join(HERE, 'out', 'mv', name))
    print(name, 'bounds', lo.astype(int).tolist(), hi.astype(int).tolist())
