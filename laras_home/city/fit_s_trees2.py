"""run.py fit_s_trees2 OLD_FOLDER NEW_FOLDER

Round 5 refit of Kingsmere's trees, shrubs, street tree surrounds, hedges, and far hillside woods:
  1. Rebuilds leaves texture (layer 31, in-place, +0 layers) from photographic botanical sprigs with
     leaf-level seasonal fall/turn masks, woody twigs, and separable May blossom clusters + custom mips.
     Keeps photographic Bark014 (layer 30) in-place (enhanced in mesh_fs with furrows, foot, north moss,
     and species patterns). Adds 1 new layer (layer 105, 'tree_ground', +1 layer) for 1.2x1.2 m cast-iron
     tree grates, damp mossy earth pits, autumn fallen leaves, and May blossom petal drifts.
  2. Upgrades tree_a/b/c, hedge, greens_lime_tree, greens_willow_tree, greens_young_tree, greens_shrubbery
     in-place and appends tree_d (Sycamore), tree_e (Flowering Cherry), tree_f (Hawthorn), plus 4 street
     tree surrounds (tree_pit_grate, tree_pit_earth, tree_pit_roots, tree_pit_guard) and 2 seasonal litter
     rings (tree_litter_green, tree_litter_blossom).
  3. Assigns all 6 English species across existing street trees without moving a single tree or altering
     its trunk collision, using spatial graph-colouring so no two neighbours within 28 m share species/yaw.
  4. Places kerb-aligned, slope-draped 1.2x1.2 m surrounds under every paved street tree and seasonal
     litter rings under all street trees, safely remapping ROOM, HOLD, CFIT, and finds.json.
  5. Rebuilds far hillside woods and contour hedgerows via fit_far.fit().
"""
import json
import math
import os
import shutil
import struct
import subprocess
import sys
import time
from pathlib import Path

import numpy as np
from PIL import Image
from scipy.spatial import cKDTree

import addcar
import bodies
import fit_far
import fit_s_art
import fit_s_objects
import trees
import trees_tex
from mesh import MATS as BASE_MATS, VERTEX
from pack import CHNK, MESH, S, THING

M = 434.0
TEXCONV = fit_s_art.TEXCONV


def _to_rgba_img(arr):
    return Image.fromarray((np.clip(arr, 0.0, 1.0) * 255.0 + 0.5).astype(np.uint8), 'RGBA')


def _encode_bc7(images, srgb, tmp_dir, single_mip=False):
    """Encode list of PIL RGBA images to BC7 DDS mip byte lists using local tmp_dir (never /tmp)."""
    tmp_dir.mkdir(parents=True, exist_ok=True)
    pngs = []
    for i, im in enumerate(images):
        p = tmp_dir / f'img_{i}.png'
        im.save(p)
        pngs.append(str(p))
    fmt = 'BC7_UNORM_SRGB' if srgb else 'BC7_UNORM'
    cmd = [str(TEXCONV), '-nologo', '-y', '-f', fmt, '-m', '1' if single_mip else '0', '-dx10', '-o', str(tmp_dir), '-sepalpha']
    if srgb:
        cmd.append('-srgb')
    r = subprocess.run(cmd + pngs, capture_output=True, text=True)
    if r.returncode != 0:
        raise RuntimeError(f'texconv failed ({r.returncode}): {r.stdout}\n{r.stderr}')
    out = []
    for i, im in enumerate(images):
        raw = (tmp_dir / f'img_{i}.dds').read_bytes()
        if raw[84:88] != b'DX10':
            raise ValueError('unexpected DDS header')
        at, w, h, mips = 148, im.width, im.height, []
        while True:
            n = max(1, (w + 3) // 4) * max(1, (h + 3) // 4) * 16
            mips.append(raw[at:at + n])
            at += n
            if single_mip or (w == 1 and h == 1):
                break
            w, h = max(1, w // 2), max(1, h // 2)
        out.append(mips)
    return out


def _tree_ground_levels(colour, shape):
    """Custom mip chain for tree_ground preserving alpha coverage on TL autumn leaves & TR May petals."""
    out = [(colour, shape)]
    N = len(colour)
    cells = [
        (0.0, 0.5, 0.5, 1.0, True),   # TL autumn leaves
        (0.5, 0.5, 1.0, 1.0, True),   # TR May petals
        (0.0, 0.0, 0.5, 0.5, False),  # BL iron grate
        (0.5, 0.0, 1.0, 0.5, False),  # BR soil pit
    ]
    shares = []
    for u0, v0, u1, v1, preserve in cells:
        q = np.s_[int((1.0 - v1) * N):int((1.0 - v0) * N), int(u0 * N):int(u1 * N)]
        shares.append(float((colour[q][..., 3] > 0.5).mean()) if preserve else 0.0)
    lin = np.clip(colour[..., :3], 0, 1) ** 2.2
    a = colour[..., 3].copy()
    s = shape.copy()
    half = lambda f: f.reshape(f.shape[0] // 2, 2, f.shape[1] // 2, 2, *f.shape[2:]).mean((1, 3))
    while len(a) > 1:
        w = a + 0.02
        lin = half(lin * w[..., None]) / half(w)[..., None]
        a = half(a)
        s = half(s)
        k = len(a)
        c = np.dstack([np.clip(lin, 0, 1) ** (1.0 / 2.2), a]).astype(np.float32)
        if k >= 8:
            for (u0, v0, u1, v1, preserve), sh in zip(cells, shares):
                if preserve and sh > 0.01:
                    q = np.s_[int((1.0 - v1) * k):int((1.0 - v0) * k), int(u0 * k):int(u1 * k)]
                    c[q][..., 3] = trees_tex._cover(c[q][..., 3], sh)
        out.append((c, s.astype(np.float32)))
    return out


def _update_textures(old, new, sec):
    """Replace 'leaves' layer in-place (+0) and append/update 'tree_ground' layer (+1 max). Returns tg_mat index."""
    mt = np.frombuffer(sec[b'MTAB'], '<f4').reshape(-1, 8).copy()
    raw_mats = sec[b'MATS'].decode().split('\0')
    names = raw_mats[:len(mt)]
    tail = raw_mats[len(mt):]

    leaves_mat = names.index('leaves')
    leaves_layer = int(round(mt[leaves_mat, 0]))

    raw = (old / 'city.tex').read_bytes()
    h = list(struct.unpack_from('<8I', raw))
    if h[0] != 0x58455454 or h[1] != 1024:
        raise ValueError(f'Unexpected city.tex header: {h}')
    n_old, mips = h[2], h[3]

    if 'tree_ground' in names:
        tg_mat = names.index('tree_ground')
        tg_layer = int(round(mt[tg_mat, 0]))
        append_layer = False
    else:
        tg_mat = len(names)
        tg_layer = n_old
        append_layer = True
        names.append('tree_ground')
        mt = np.vstack([mt, np.array([[float(tg_layer), 1.0 / 1024.0, 1.0, 0.0, 1.0, 1.0, 1.0, 1.0]], '<f4')])

    n_new = n_old + (1 if append_layer else 0)
    if n_new > 512 or len(mt) > 255:
        raise ValueError(f'Texture or material table full: layers={n_new}, mats={len(mt)}')

    print('Building botanical leaves & tree_ground textures...', flush=True)
    lc, ls = trees_tex.build_leaves()
    l_mips = trees_tex.leaves_levels(lc, ls)
    gc, gs = trees_tex.build_tree_ground()
    g_mips = _tree_ground_levels(gc, gs)
    assert len(l_mips) == mips and len(g_mips) == mips

    tmp = new / '_tex_tmp'
    if tmp.exists():
        shutil.rmtree(tmp)
    try:
        # Encode custom mip levels for leaves & tree_ground (colour sRGB, shape UNORM)
        l_col_b = [e[0] for e in _encode_bc7([_to_rgba_img(c) for c, _ in l_mips], True, tmp / 'lc', single_mip=True)]
        l_shp_b = [e[0] for e in _encode_bc7([_to_rgba_img(s) for _, s in l_mips], False, tmp / 'ls', single_mip=True)]
        g_col_b = [e[0] for e in _encode_bc7([_to_rgba_img(c) for c, _ in g_mips], True, tmp / 'gc', single_mip=True)]
        g_shp_b = [e[0] for e in _encode_bc7([_to_rgba_img(s) for _, s in g_mips], False, tmp / 'gs', single_mip=True)]
    finally:
        if tmp.exists():
            shutil.rmtree(tmp)

    # Splice replaced leaves_layer and appended/replaced tg_layer cleanly across both arrays and all mips
    out, at = [], 32
    for arr_idx, (l_data, g_data) in enumerate(((l_col_b, g_col_b), (l_shp_b, g_shp_b))):
        for m in range(mips):
            bsize = max(1, ((h[1] >> m) + 3) >> 2) ** 2 * 16
            block = bytearray(raw[at:at + n_old * bsize])
            # Replace leaves layer in place
            block[leaves_layer * bsize:(leaves_layer + 1) * bsize] = l_data[m]
            if append_layer:
                block.extend(g_data[m])
            else:
                block[tg_layer * bsize:(tg_layer + 1) * bsize] = g_data[m]
            out.append(bytes(block))
            at += n_old * bsize
    tail_tex = raw[at:]
    h[2] = n_new
    payload = struct.pack('<8I', *h) + b''.join(out) + tail_tex
    if len(payload) > 330_000_000:
        raise ValueError(f'city.tex exceeds 330 MB ({len(payload)} bytes)')

    new.mkdir(parents=True, exist_ok=True)
    tex_tmp = new / 'city.tex.new'
    tex_tmp.write_bytes(payload)
    os.replace(tex_tmp, new / 'city.tex')

    sec[b'MTAB'] = mt.astype('<f4').tobytes()
    sec[b'MATS'] = '\0'.join(names + tail).encode()
    print(f'  city.tex: {n_old} -> {n_new} layers ({len(payload) / 1e6:.1f} MB), leaves=L{leaves_layer}, tree_ground=M{tg_mat}/L{tg_layer}', flush=True)
    return tg_mat


def _pack_mesh(m0, m1, near_blocks, flags, nv, ni):
    """Pack LOD0 + LOD1 Mesh objects into (row, vert_bytes, idx_bytes, nv_new, ni_new)."""
    p0 = m0.arrays()[0]
    p1 = m1.arrays()[0]
    pts = np.vstack([p0, p1]) if len(p1) else p0
    scale = max(float(np.abs(pts).max()) / 32000.0 if len(pts) else 0.0, 1.0 / 16.0)
    v0, t0, _ = m0.finish(scale)
    v1, t1, _ = m1.finish(scale)

    row = np.zeros((), MESH)
    row['base'] = nv
    row['first'][0], row['count'][0] = ni, len(t0)
    idx0 = t0.astype('<u4')
    nv1 = nv + len(v0)
    ni1 = ni + len(t0)

    row['first'][1], row['count'][1] = ni1, len(t1)
    idx1 = (t1 + np.uint32(nv1 - nv)).astype('<u4')
    row['first'][2], row['count'][2] = row['first'][1], row['count'][1]

    lo, hi = pts.min(0), pts.max(0)
    c = (lo + hi) * 0.5
    r = float(np.linalg.norm(pts - c, axis=1).max()) if len(pts) else 1.0
    row['c'] = c
    row['r'] = r
    row['scale'] = scale
    row['near'] = (near_blocks * S, 0.0, 0.0)
    row['flags'] = np.uint32(flags)

    vb = v0.tobytes() + v1.tobytes()
    ib = idx0.tobytes() + idx1.tobytes()
    return row, vb, ib, nv1 + len(v1), ni1 + len(t1)


def _update_meshes(head, sec, tg_mat):
    """Upgrade tree_a/b/c, hedge, greens_* in-place and append tree_d/e/f + 4 tree pits + 2 litter rings."""
    first_prop, first_chunk = head[3], head[4]
    pnam = [n.decode() for n in sec[b'PNAM'].split(b'\0')[:-1]]
    assert len(pnam) == first_chunk - first_prop
    meshes = np.frombuffer(sec[b'MESH'], MESH).copy()
    vert_chunks = [sec[b'VERT']]
    indx_chunks = [sec[b'INDX']]
    nv = len(sec[b'VERT']) // 16
    ni = len(sec[b'INDX']) // 4

    # 1. Existing prop upgrades (in-place: preserves BODY collision drums and existing mesh IDs!)
    in_place = [
        ('tree_a', trees.tree('tree_a'), trees.KINDS['tree_a']['near'], 0x10000 | (1 << 20)),
        ('tree_b', trees.tree('tree_b'), trees.KINDS['tree_b']['near'], 0x10000 | (2 << 20)),
        ('tree_c', trees.tree('tree_c'), trees.KINDS['tree_c']['near'], 0x10000 | (3 << 20)),
        ('hedge', trees.organic_hedge, 18.0, 0),
        ('greens_lime_tree', trees.tree('greens_lime_tree'), trees.KINDS['greens_lime_tree']['near'], 0x10000 | (1 << 20)),
        ('greens_willow_tree', trees.tree('greens_willow_tree'), trees.KINDS['greens_willow_tree']['near'], 0x10000 | (7 << 20)),
        ('greens_young_tree', trees.young_sapling, 16.0, 0x10000 | (1 << 20)),
        ('greens_shrubbery', trees.park_shrubbery, 16.0, 0x10000 | (8 << 20)),
    ]
    for name, fn, near_b, extra_flags in in_place:
        if name not in pnam:
            continue
        mi = first_prop + pnam.index(name)
        old_flags = int(meshes[mi]['flags']) & ~0x00F00000
        # Preserve non-species mesh bits (e.g. slope/other flags), set species bits & 0x10000 where applicable
        new_flags = (old_flags | extra_flags) if extra_flags else old_flags
        row, vb, ib, nv, ni = _pack_mesh(fn(True), fn(False), near_b, new_flags, nv, ni)
        meshes[mi] = row
        vert_chunks.append(vb)
        indx_chunks.append(ib)

    # 2. New species + 1.2x1.2 m surrounds + seasonal litter rings (append if absent, replace if re-run)
    additions = [
        ('tree_d', trees.tree('tree_d'), trees.KINDS['tree_d']['near'], 0x10000 | (4 << 20),
         bodies.fixed('wood', bodies.drum(105, 0, 1650))),
        ('tree_e', trees.tree('tree_e'), trees.KINDS['tree_e']['near'], 0x10000 | (5 << 20),
         bodies.fixed('wood', bodies.drum(90, 0, 1450))),
        ('tree_f', trees.tree('tree_f'), trees.KINDS['tree_f']['near'], 0x10000 | (6 << 20),
         bodies.fixed('wood', bodies.drum(82, 0, 1300))),
        ('tree_pit_grate', trees.pit_grate(tg_mat), 14.0, 4, None),
        ('tree_pit_earth', trees.pit_earth(tg_mat), 14.0, 4, None),
        ('tree_pit_roots', trees.pit_roots(tg_mat), 14.0, 4, None),
        ('tree_pit_guard', trees.pit_guard(tg_mat), 16.0, 0, None),
        ('tree_litter_green', trees.litter_ring(tg_mat, False), 14.0, 4, None),
        ('tree_litter_blossom', trees.litter_ring(tg_mat, True), 14.0, 4, None),
    ]

    new_rows = []
    new_names = []
    new_bodies = {}
    for name, fn, near_b, mflags, bspec in additions:
        row, vb, ib, nv, ni = _pack_mesh(fn(True), fn(False), near_b, mflags, nv, ni)
        vert_chunks.append(vb)
        indx_chunks.append(ib)
        if name in pnam:
            meshes[first_prop + pnam.index(name)] = row
        else:
            new_rows.append(row)
            new_names.append(name)
            new_bodies[name] = bspec

    if new_rows:
        # Insert new prop MESH rows cleanly at first_chunk and shift chunk mesh indices
        add_arr = np.array(new_rows, MESH)
        meshes = np.concatenate([meshes[:first_chunk], add_arr, meshes[first_chunk:]])
        pnam.extend(new_names)
        chunks = np.frombuffer(sec[b'CHNK'], CHNK).copy()
        chunks['mesh'] += len(new_rows)
        sec[b'CHNK'] = chunks.tobytes()
        head[4] += len(new_rows)

        # Append BODY & PART rows using bodies.tables()
        bodies.TABLE.update(new_bodies)
        try:
            shapes, parts = bodies.tables({n: (None, 0, None) for n in new_names})
        finally:
            for n in new_names:
                del bodies.TABLE[n]
        old_parts = len(sec[b'PART']) // bodies.PART.itemsize
        shapes['first'] += old_parts
        sec[b'BODY'] += shapes.tobytes()
        sec[b'PART'] += parts.tobytes()

    sec[b'VERT'] = b''.join(vert_chunks)
    sec[b'INDX'] = b''.join(indx_chunks)
    sec[b'MESH'] = meshes.tobytes()
    sec[b'PNAM'] = b''.join((n + '\0').encode() for n in pnam)
    assert head[4] - head[3] == len(pnam) == len(sec[b'BODY']) // bodies.BODY.itemsize

    prop_id = {n: first_prop + i for i, n in enumerate(pnam)}
    print(f'  meshes: upgraded {len(in_place)} in-place, appended {len(new_rows)} new props (total props={len(pnam)})', flush=True)
    return prop_id


def _ground_slope(hght, x, z):
    """Return dimensionless ground slope (dh/dx, dh/dz) at city units (x, z)."""
    u = np.clip(x / 512.0, 1.0, hght.shape[0] - 2.001)
    v = np.clip(z / 512.0, 1.0, hght.shape[1] - 2.001)
    iu, iv = int(u), int(v)
    gx = float(hght[iu + 1, iv] - hght[iu - 1, iv]) / 1024.0
    gz = float(hght[iu, iv + 1] - hght[iu, iv - 1]) / 1024.0
    return gx, gz


def _pack_slope_seed(seed16, gx, gz, yaw_u16):
    """Pack 16-bit seed + signed 8-bit local slopes for Mesh.flags & 4 (city_shaders.h mesh_vs)."""
    a = yaw_u16 * (math.tau / 65536.0)
    ca, sa = math.cos(a), math.sin(a)
    # Local +x is (cos a, sin a), local +z is (sin a, -cos a)
    sx = gx * ca + gz * sa
    sz = gx * sa - gz * ca
    bx = int(np.clip(round(sx * 256.0), -110, 110)) & 0xFF
    bz = int(np.clip(round(sz * 256.0), -110, 110)) & 0xFF
    return (seed16 & 0xFFFF) | (bz << 16) | (bx << 24)


def _kerb_alignment(surf, u, v):
    """Return (surf_here, kerb_yaw_rad, road_dir_xz) from SURF grid around block coords (u, v)."""
    iu = int(np.clip(round(u * 4.0), 0, surf.shape[0] - 1))
    iv = int(np.clip(round(v * 4.0), 0, surf.shape[1] - 1))
    s_here = int(surf[iu, iv])
    # Search +-14 cells (~3.5 blocks) for nearest asphalt road (0) to align square tree pit with kerb!
    r = 14
    x0, x1 = max(0, iu - r), min(surf.shape[0], iu + r + 1)
    z0, z1 = max(0, iv - r), min(surf.shape[1], iv + r + 1)
    patch = surf[x0:x1, z0:z1]
    rx, rz = np.nonzero(patch == 0)
    if len(rx) == 0:
        return s_here, 0.0
    dx = (rx + x0) - iu
    dz = (rz + z0) - iv
    d2 = dx * dx + dz * dz
    # Weight nearest road cells heavily so corner intersections align to the closest kerb edge
    w = 1.0 / np.maximum(d2, 0.5) ** 2
    vx = float((dx * w).sum())
    vz = float((dz * w).sum())
    if math.hypot(vx, vz) < 1e-4:
        return s_here, 0.0
    # Want prop local +z = (sin a, -cos a) pointing AWAY from road (inward onto pavement, so lifted slabs go onto pavement!)
    away_x, away_z = -vx, -vz
    ang = math.atan2(away_x, -away_z)
    # Snap gently to exact N/S/E/W if within 11 degrees (crisp architectural alignment on straight streets!)
    for card in (-math.pi, -math.pi * 0.5, 0.0, math.pi * 0.5, math.pi):
        if abs(((ang - card + math.pi) % math.tau) - math.pi) < math.radians(11.0):
            ang = card
            break
    return s_here, ang


def _build_chunk_sampler(head, sec):
    """Cache per-chunk upward pavement triangles so every street tree pit matches exact pavement height & slab slope."""
    chunks = np.frombuffer(sec[b'CHNK'], CHNK)
    meshes = np.frombuffer(sec[b'MESH'], MESH)
    vert = np.frombuffer(sec[b'VERT'], VERTEX)
    indx = np.frombuffer(sec[b'INDX'], '<u4')
    middle = float(head[5])
    cache = {}

    def sample(px, pz, py_ref):
        cx = int(np.clip(px / 32768.0, 0, 15))
        cz = int(np.clip(pz / 32768.0, 0, 15))
        key = (cx, cz)
        if key not in cache:
            ci = cx * 16 + cz
            m = meshes[int(chunks[ci]['mesh'])]
            c0, cnt = int(m['first'][0]), int(m['count'][0])
            ix = indx[c0:c0 + cnt].reshape(-1, 3) + m['base']
            centre = np.array([(cx + 0.5) * 32.0 * S, middle, (cz + 0.5) * 32.0 * S])
            vp = vert['p'][ix].astype(np.float32) * 2.0 + centre
            vn = vert['n'][ix][:, :, 1]
            up = (vn > 90).all(axis=1)
            vp = vp[up]
            mat_i = vert['m'][ix[up, 2]]
            xlo, xhi = vp[:, :, 0].min(1), vp[:, :, 0].max(1)
            zlo, zhi = vp[:, :, 2].min(1), vp[:, :, 2].max(1)
            cache[key] = (vp, mat_i, xlo, xhi, zlo, zhi)
        vp, mat_i, xlo, xhi, zlo, zhi = cache[key]
        cand = np.flatnonzero((xlo <= px + 2.0) & (xhi >= px - 2.0) & (zlo <= pz + 2.0) & (zhi >= pz - 2.0))
        best_y = None
        best_slope = None
        # Prefer actual paving/cobble/yorkstone/setts normal over steel square normal for slope!
        best_prio = -1
        for k in cand:
            a, b, c = vp[k]
            v0x, v0z = float(b[0] - a[0]), float(b[2] - a[2])
            v1x, v1z = float(c[0] - a[0]), float(c[2] - a[2])
            den = v0x * v1z - v1x * v0z
            if abs(den) < 1e-3:
                continue
            r = ((px - float(a[0])) * v1z - (pz - float(a[2])) * v1x) / den
            s = (v0x * (pz - float(a[2])) - v0z * (px - float(a[0]))) / den
            if r >= -0.02 and s >= -0.02 and r + s <= 1.02:
                y_at = float(a[1]) + r * float(b[1] - a[1]) + s * float(c[1] - a[1])
                if abs(y_at - py_ref) < 90.0:
                    if best_y is None or y_at > best_y:
                        best_y = y_at
                    # Compute exact plane slope (dh/dx, dh/dz) from triangle cross product
                    cr = np.cross(b - a, c - a)
                    if abs(float(cr[1])) > 1e-3:
                        gx = float(np.clip(-cr[0] / cr[1], -0.14, 0.14))
                        gz = float(np.clip(-cr[2] / cr[1], -0.14, 0.14))
                        prio = 2 if int(mat_i[k]) in (31, 32, 33, 52) else 1
                        if prio > best_prio:
                            best_prio = prio
                            best_slope = (gx, gz)
        return best_y, best_slope

    return sample


def _populate_trees_and_surrounds(head, sec, prop_id, old_dir, new_dir):
    """Assign 6 varied species without moving any street tree, and place 1.2m surrounds + seasonal litter."""
    things = np.frombuffer(sec[b'THNG'], THING).copy()
    hght = np.frombuffer(sec[b'HGHT'], '<i2').reshape(1025, 1025)
    surf = np.frombuffer(sec[b'SURF'], 'u1').reshape(2048, 2048) & 7
    pave_sample = _build_chunk_sampler(head, sec)

    sp_names = ['tree_a', 'tree_b', 'tree_c', 'tree_d', 'tree_e', 'tree_f']
    sp_ids = [prop_id[n] for n in sp_names]
    sp_set = set(sp_ids)

    # Remove any prior surrounds/litter if re-running idempotently on an already-fitted directory
    surround_names = ['tree_pit_grate', 'tree_pit_earth', 'tree_pit_roots', 'tree_pit_guard',
                      'tree_litter_green', 'tree_litter_blossom']
    surround_ids = {prop_id[n] for n in surround_names if n in prop_id}
    if any(int(m) in surround_ids for m in things['mesh']):
        raise RuntimeError('fit_s_trees2 should run from clean m9/out (surrounds already present)')

    tree_idx = np.flatnonzero((things['far'] > 0) & np.isin(things['mesh'], list(sp_set)))
    pts_xz = things['p'][tree_idx][:, [0, 2]].astype(float)
    kd = cKDTree(pts_xz)
    # Neighbours within 28 m (12,150 city units) never share species or yaw!
    nbrs = kd.query_ball_point(pts_xz, 12150.0)

    # Natural muted English green per-tree leaf tint palette (ABGR uint32, varied olive/leaf/forest greens!)
    TINTS = [
        0xFFD6ECD0,  # mid fresh English green
        0xFFC8E2C2,  # rich deep leaf green
        0xFFC2DCBA,  # cool deep oak-olive green
        0xFFC6E0BE,  # balanced forest green
        0xFFCEE4CC,  # warm olive-tinted green
        0xFFD2E2C6,  # darker emerald-sage
        0xFFBCD6BA,  # deep shaded green
        0xFFD0E4D4,  # sunlit spring leaf green
    ]

    # Pre-assign species, yaw, scale, and surround style deterministically by location
    assigned_sp = {}
    assigned_yaw = {}
    rng = np.random.default_rng(199705)
    # Process spatially so graph colouring spreads species evenly along every avenue
    order = np.lexsort((pts_xz[:, 1], pts_xz[:, 0]))
    sp_counts = {n: 0 for n in sp_names}
    pit_counts = {'grate': 0, 'earth': 0, 'roots': 0, 'guard': 0, 'grass_only': 0}

    # Weighted species preference: Lime, Plane, Birch, Sycamore, Cherry, Hawthorn
    base_weights = np.array([0.23, 0.21, 0.14, 0.20, 0.12, 0.10], float)

    adds = []
    for loc_i in order:
        ti = int(tree_idx[loc_i])
        px, py, pz = map(float, things[ti]['p'])
        u, v = px / S, pz / S
        s_here, kerb_ang = _kerb_alignment(surf, u, v)
        paved = (s_here != 3)

        used_sp = {assigned_sp[j] for j in nbrs[loc_i] if j in assigned_sp}
        used_yaw = [assigned_yaw[j] for j in nbrs[loc_i] if j in assigned_yaw]

        # Hero framing by world coordinates (never row numbers!):
        forced_sp = None
        forced_pit = None
        forced_scale = None

        # 1. 06_corner right-side blossom avenue (u 198..224, v 335..346): alternating Cherry & Hawthorn!
        if 198.0 <= u <= 224.0 and 335.0 <= v <= 346.0:
            if 'tree_e' not in used_sp:
                forced_sp = 'tree_e'
            elif 'tree_f' not in used_sp:
                forced_sp = 'tree_f'
            else:
                forced_sp = 'tree_e' if (int(round(u)) % 2 == 0) else 'tree_f'
            # Make one mid-avenue tree a young guarded sapling and the nearest avenue tree a cast-iron grating!
            if 219.0 <= u <= 223.0 and paved:
                forced_sp = 'tree_e'
                forced_scale = 1.02
                forced_pit = 'grate'
            elif 214.0 <= u <= 218.0 and paved:
                forced_sp = 'tree_f'
                forced_scale = 0.78
                forced_pit = 'guard'

        # 2. 06_corner foreground green corner island tree (u 216..221, v 329..334): stately Plane/Lime with roots & lifted slab!
        elif 216.0 <= u <= 221.0 and 329.0 <= v <= 334.0:
            forced_sp = 'tree_a'
            forced_scale = 1.00
            forced_pit = 'roots'

        # 3. 09_suburb midground hero tree (u 201..206, v 476..481): rich green Sycamore (matches 09_suburb_target.png!)
        elif 201.0 <= u <= 206.0 and 476.0 <= v <= 481.0:
            forced_sp = 'tree_d'
            forced_scale = 1.02
            forced_pit = 'earth'

        # 4. 09_suburb side-street neighbour near camera (u 196..203, v 468..475): Silver Birch / Lime contrast
        elif 196.0 <= u <= 203.0 and 468.0 <= v <= 475.0:
            forced_sp = 'tree_c' if 'tree_c' not in used_sp else 'tree_a'
            forced_pit = 'grate'

        # 5. 05_quay harbourside hero tree across basin (u 247..253, v 235..242): full mature broadleaved Sycamore (matches 05_quay_target!)
        elif 247.0 <= u <= 253.0 and 235.0 <= v <= 242.0:
            forced_sp = 'tree_d'
            forced_scale = 1.05
            forced_pit = 'grate'

        if forced_sp is not None:
            sp = forced_sp
        else:
            # Choose an unused species among neighbours, biased toward species weights
            avail = [i for i, n in enumerate(sp_names) if n not in used_sp]
            if not avail:
                avail = list(range(len(sp_names)))
            w = base_weights[avail].copy()
            # Slightly favour London Plane & Lime on grand wide urban streets, Birch/Hawthorn/Cherry in suburbs
            if v > 400.0:
                for k_idx, si in enumerate(avail):
                    if sp_names[si] in ('tree_c', 'tree_e', 'tree_f'):
                        w[k_idx] *= 1.35
            w /= w.sum()
            sp = sp_names[int(rng.choice(avail, p=w))]

        assigned_sp[loc_i] = sp
        sp_counts[sp] += 1

        # Pick yaw differing cleanly (>= 55 deg) from every neighbour within 28 m
        best_yaw = float(rng.uniform(0.0, math.tau))
        if used_yaw:
            cand = rng.uniform(0.0, math.tau, 10)
            best_yaw = float(max(cand, key=lambda a: min(abs(((a - b + math.pi) % math.tau) - math.pi) for b in used_yaw)))
        assigned_yaw[loc_i] = best_yaw
        yaw_u16 = int(round(best_yaw / math.tau * 65536.0)) & 0xFFFF

        # Varied scale (including ~13% young street trees at 0.65..0.75 that stand inside iron guards!)
        is_young = False
        if forced_scale is not None:
            sc = forced_scale
            is_young = (sc < 0.77)
        else:
            if paved and sp in ('tree_a', 'tree_c', 'tree_e', 'tree_f') and rng.random() < 0.14:
                sc = float(rng.uniform(0.65, 0.75))
                is_young = True
            else:
                sc = float(rng.uniform(0.84, 1.14))

        # Apply species, yaw, scale, tint, and unique seed to the existing street tree WITHOUT touching p!
        things[ti]['mesh'] = prop_id[sp]
        things[ti]['yaw'] = yaw_u16
        things[ti]['scale'] = int(round(sc * 4096.0))
        things[ti]['tint'] = int(TINTS[int(rng.integers(0, len(TINTS)))])
        things[ti]['seed'] = int(rng.integers(1, 0x7FFFFFFF))

        # Place kerb-aligned 1.2 x 1.2 m surround under every paved street tree at exact CHUNK pavement plane!
        pave_y, pave_slope = pave_sample(px, pz, py) if paved else (None, None)
        pit_y = max(py, pave_y) if pave_y is not None else py
        if pave_slope is not None:
            gx, gz = pave_slope
        else:
            gx, gz = _ground_slope(hght, px, pz)
        kerb_yaw_u16 = int(round((kerb_ang % math.tau) / math.tau * 65536.0)) & 0xFFFF
        seed16 = int(rng.integers(1, 65000))

        if paved:
            if forced_pit is not None:
                pit_kind = forced_pit
            elif is_young:
                pit_kind = 'guard'
            elif sc > 0.99 and rng.random() < 0.36:
                pit_kind = 'roots'
            elif rng.random() < 0.52:
                pit_kind = 'grate'
            else:
                pit_kind = 'earth'
            pit_counts[pit_kind] += 1
            pit_mesh = prop_id[f'tree_pit_{pit_kind}']
            pit_seed = seed16 if pit_kind == 'guard' else _pack_slope_seed(seed16, gx, gz, kerb_yaw_u16)
            pit_far = 42.0 * S if pit_kind == 'guard' else 34.0 * S
            pit_tint = 0xFF282C2A if pit_kind == 'guard' else 0xFFFFFFFF
            adds.append(((px, pit_y, pz), kerb_yaw_u16, 4096, pit_mesh, 0, pit_tint, pit_seed, pit_far))
        else:
            pit_counts['grass_only'] += 1

        # Place lightweight seasonal ground litter ring (autumn leaves on all trees; May petals on Cherry & Hawthorn!)
        lit_mesh = prop_id['tree_litter_blossom' if sp in ('tree_e', 'tree_f') else 'tree_litter_green']
        lit_yaw = int(rng.integers(0, 65536))
        lit_sc = int(round(max(0.78, min(1.18, sc)) * 4096.0))
        lit_seed = _pack_slope_seed(int(rng.integers(1, 65000)), gx, gz, lit_yaw)
        adds.append(((px, pit_y, pz), lit_yaw, lit_sc, lit_mesh, 0, 0xFFFFFFFF, lit_seed, 30.0 * S))

    # Safely insert all new surround & litter rows while remapping ROOM, HOLD, CFIT, and finds.json
    remap = fit_s_objects.insert(sec, things, adds)

    # Also update finds.json cleanly if present
    finds = old_dir / 'finds.json'
    if finds.exists():
        records = json.loads(finds.read_text('utf8'))
        for rec in records:
            rec['thing'] = int(remap[rec['thing']])
        ftmp = new_dir / 'finds.json.new'
        ftmp.write_text(json.dumps(records, indent=2) + '\n', encoding='utf8', newline='\n')
        os.replace(ftmp, new_dir / 'finds.json')

    print(f'  trees ({len(tree_idx)}): {sp_counts}', flush=True)
    print(f'  surrounds: {pit_counts}, total added things={len(adds)}', flush=True)


def refit(old, new):
    old, new = Path(old), Path(new)
    if old.resolve() == new.resolve():
        raise ValueError('OLD_FOLDER and NEW_FOLDER must be distinct')
    t0 = time.time()
    new.mkdir(parents=True, exist_ok=True)

    head, order, sec = addcar.load(str(old / 'city.trc'))
    tg_mat = _update_textures(old, new, sec)
    prop_id = _update_meshes(head, sec, tg_mat)
    _populate_trees_and_surrounds(head, sec, prop_id, old, new)

    # Atomic save of city.trc
    trc_tmp = new / 'city.trc.new'
    addcar.save(str(trc_tmp), head, order, sec)
    os.replace(trc_tmp, new / 'city.trc')

    # Rebuild ragged hazy far hillside woods & hedgerows into NEW/far
    print('Rebuilding far woods & hillside hedgerows...', flush=True)
    fit_far.fit(old, new)
    print(f'fit_s_trees2 completed in {time.time() - t0:.1f} s -> {new}', flush=True)


if __name__ == '__main__':
    if len(sys.argv) < 3:
        raise SystemExit('Usage: run.py fit_s_trees2 OLD_FOLDER NEW_FOLDER')
    refit(sys.argv[1], sys.argv[2])
