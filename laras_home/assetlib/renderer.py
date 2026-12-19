"""Fast studio-quality 3D software rasterizer for classic & HD Tomb Raider thumbnails.

Uses hybrid vectorized NumPy rasterization:
- Micro-triangles (bbox <= 2x2 px) are splatted in a single vectorized depth-sorted NumPy pass.
- Larger triangles are rasterized with exact barycentric interpolation, z-buffering,
  textured sampling (classic 8/16-bit tiles or HD BC7 DDS), alpha cutout, and 3-point lighting.
"""
from __future__ import annotations

from functools import lru_cache
import math
from pathlib import Path
from typing import Any

import numpy as np
from PIL import Image, ImageDraw

from .readers import Level, TrmModel

THUMB_SIZE = 192

# Subtle dark studio vertical gradient background
_BG_CACHE: dict[int, np.ndarray] = {}


def make_backdrop(size: int = THUMB_SIZE, accent: tuple[int, int, int] = (34, 42, 56)) -> np.ndarray:
    if size in _BG_CACHE and accent == (34, 42, 56):
        return _BG_CACHE[size].copy()
    y = np.linspace(0.0, 1.0, size, dtype=np.float32)[:, None]
    x = np.linspace(-1.0, 1.0, size, dtype=np.float32)[None, :]
    rad = np.clip(1.0 - 0.32 * (x * x + (y - 0.45) ** 2), 0.65, 1.0)
    top = np.array([22.0, 27.0, 36.0], dtype=np.float32)
    bot = np.array(accent, dtype=np.float32)
    bg = (top * (1.0 - y[..., None]) + bot * y[..., None]) * rad[..., None]
    out = np.clip(bg, 0, 255).astype(np.uint8)
    if accent == (34, 42, 56):
        _BG_CACHE[size] = out
    return out.copy()


@lru_cache(maxsize=512)
def load_dds_rgba(path_str: str, max_dim: int = 256) -> np.ndarray | None:
    """Load a DDS texture via Pillow as (H, W, 4) uint8 RGBA, downscaled for thumbnail speed."""
    p = Path(path_str)
    if not p.is_file():
        return None
    try:
        im = Image.open(p).convert('RGBA')
        if im.width > max_dim or im.height > max_dim:
            im = im.resize((max_dim, max_dim), Image.BILINEAR)
        return np.asarray(im, dtype=np.uint8)
    except Exception:
        return None


def _view_rotation(yaw_deg: float = 152.0, pitch_deg: float = 18.0) -> np.ndarray:
    """View rotation for TR coordinates (+X right, +Y down, +Z forward/front of model).
    Camera sits at -Z looking toward +Z, with -Y up.
    yaw=152 deg turns the +Z front face to face the camera at a flattering 3/4 angle.
    pitch=+18 deg elevates the camera above the object looking slightly downward.
    """
    yr = math.radians(yaw_deg)
    pr = math.radians(pitch_deg)
    cy, sy = math.cos(yr), math.sin(yr)
    cp, sp = math.cos(pr), math.sin(pr)
    ry = np.array([[cy, 0.0, sy], [0.0, 1.0, 0.0], [-sy, 0.0, cy]], dtype=np.float32)
    rx = np.array([[1.0, 0.0, 0.0], [0.0, cp, -sp], [0.0, sp, cp]], dtype=np.float32)
    return rx @ ry


def rasterize_triangles(
    pos: np.ndarray,                 # (nt, 3, 3) float32
    nrm: np.ndarray,                 # (nt, 3, 3) float32
    uv: np.ndarray,                  # (nt, 3, 2) float32 normalized [0..1]
    tex_idx: np.ndarray,             # (nt,) int32 index into textures list (-1 = use flat_col)
    textures: list[np.ndarray | None],  # list of (H, W, 4) uint8 RGBA
    flat_col: np.ndarray | None = None,  # (nt, 3) uint8 RGB
    vert_tint: np.ndarray | None = None, # (nt, 3, 3) float32 RGB multiplier (default 1)
    cutout_mask: np.ndarray | None = None,  # (nt,) bool whether to alpha-test texture
    size: int = THUMB_SIZE,
    yaw_deg: float = 152.0,
    pitch_deg: float = 18.0,
) -> Image.Image:
    """Render triangles to a 192x192 studio thumbnail Image."""
    img = make_backdrop(size)
    if len(pos) == 0:
        return Image.fromarray(img)

    # Guard against NaN/Inf
    finite = np.isfinite(pos).all(axis=(1, 2))
    if not np.all(finite):
        pos = pos[finite]
        nrm = nrm[finite]
        uv = uv[finite]
        tex_idx = tex_idx[finite]
        if flat_col is not None:
            flat_col = flat_col[finite]
        if vert_tint is not None:
            vert_tint = vert_tint[finite]
        if cutout_mask is not None:
            cutout_mask = cutout_mask[finite]
    if len(pos) == 0:
        return Image.fromarray(img)

    # Rotate into camera space
    R = _view_rotation(yaw_deg, pitch_deg)
    P = pos @ R.T                     # (nt, 3, 3)
    N = nrm @ R.T                     # (nt, 3, 3)

    # Auto-frame bounding box (robust to extreme outlier vertices if > 50 tris)
    flat_p = P.reshape(-1, 3)
    if len(flat_p) > 200:
        lo = np.percentile(flat_p, 0.5, axis=0)
        hi = np.percentile(flat_p, 99.5, axis=0)
        if np.max(hi - lo) < 1e-3:
            lo, hi = flat_p.min(0), flat_p.max(0)
    else:
        lo, hi = flat_p.min(0), flat_p.max(0)

    center = 0.5 * (lo + hi)
    span_x = float(hi[0] - lo[0])
    span_y = float(hi[1] - lo[1])
    span = max(span_x, span_y, 1.0)
    margin = size * 0.10
    scale = (size - 2.0 * margin) / span

    sx = (P[:, :, 0] - center[0]) * scale + size * 0.5
    sy = (P[:, :, 1] - center[1]) * scale + size * 0.5
    sz = P[:, :, 2] - center[2]

    # 3-point studio lighting (key upper-left-front, fill right, hemisphere ambient)
    key_dir = np.array([-0.42, -0.58, -0.70], dtype=np.float32)
    key_dir /= np.linalg.norm(key_dir)
    fill_dir = np.array([0.65, -0.25, -0.71], dtype=np.float32)
    fill_dir /= np.linalg.norm(fill_dir)

    # Use geometric face normal when vertex normal is near-zero
    fn = np.cross(P[:, 1] - P[:, 0], P[:, 2] - P[:, 0])
    fn_len = np.linalg.norm(fn, axis=1, keepdims=True)
    fn_u = np.where(fn_len > 1e-5, fn / np.maximum(fn_len, 1e-5), np.array([[0.0, -1.0, 0.0]], np.float32))
    n_len = np.linalg.norm(N, axis=2, keepdims=True)
    N_use = np.where(n_len > 0.1, N / np.maximum(n_len, 1e-5), fn_u[:, None, :])

    # Two-sided diffuse lighting so inverted/single-sided TR faces still illuminate richly
    kd = np.abs(np.sum(N_use * key_dir[None, None, :], axis=2))
    fd = np.abs(np.sum(N_use * fill_dir[None, None, :], axis=2))
    up_hemi = 0.5 - 0.5 * np.clip(N_use[:, :, 1], -1.0, 1.0)  # -Y is up
    shade = np.clip(0.34 + 0.58 * kd + 0.22 * fd + 0.16 * up_hemi, 0.28, 1.32)  # (nt, 3)

    # Screen-space bounding boxes
    x0_all = np.clip(np.floor(sx.min(1)).astype(np.int32), 0, size - 1)
    x1_all = np.clip(np.ceil(sx.max(1)).astype(np.int32), 0, size - 1)
    y0_all = np.clip(np.floor(sy.min(1)).astype(np.int32), 0, size - 1)
    y1_all = np.clip(np.ceil(sy.max(1)).astype(np.int32), 0, size - 1)

    in_frame = (sx.max(1) >= 0) & (sx.min(1) < size) & (sy.max(1) >= 0) & (sy.min(1) < size)
    bw = x1_all - x0_all
    bh = y1_all - y0_all
    # Micro triangles (<= 2x2 px) -> super fast vectorized centroid splat
    micro_mask = in_frame & (bw <= 2) & (bh <= 2)
    large_mask = in_frame & ~micro_mask

    zb = np.full((size, size), 1e30, dtype=np.float32)

    # ---- Pass 1: Vectorized micro-triangle splat (painter's order back-to-front) ----
    if np.any(micro_mask):
        mi = np.where(micro_mask)[0]
        cx = np.clip(np.rint(sx[mi].mean(1)).astype(np.int32), 0, size - 1)
        cy = np.clip(np.rint(sy[mi].mean(1)).astype(np.int32), 0, size - 1)
        cz = sz[mi].mean(1)
        order = np.argsort(-cz)  # far to near
        mi = mi[order]
        cx = cx[order]
        cy = cy[order]
        cz = cz[order]

        c_u = uv[mi, :, 0].mean(1)
        c_v = uv[mi, :, 1].mean(1)
        c_sh = shade[mi].mean(1)
        c_ti = tex_idx[mi]

        rgb = np.full((len(mi), 3), 180.0, dtype=np.float32)
        keep_splat = np.ones(len(mi), dtype=bool)
        if flat_col is not None:
            flat_m = c_ti < 0
            if np.any(flat_m):
                rgb[flat_m] = flat_col[mi[flat_m]].astype(np.float32)

        for tid in np.unique(c_ti):
            tid_i = int(tid)
            if tid_i < 0 or tid_i >= len(textures) or textures[tid_i] is None:
                continue
            tex = textures[tid_i]
            th, tw = tex.shape[:2]
            m = c_ti == tid_i
            iu = np.clip((c_u[m] * tw).astype(np.int32), 0, tw - 1)
            iv = np.clip((c_v[m] * th).astype(np.int32), 0, th - 1)
            samp = tex[iv, iu]
            rgb[m] = samp[:, :3].astype(np.float32)
            if cutout_mask is not None:
                cm_m = cutout_mask[mi[m]]
                if np.any(cm_m):
                    m_idx = np.where(m)[0]
                    keep_splat[m_idx[cm_m & (samp[:, 3] < 96)]] = False

        if vert_tint is not None:
            rgb *= vert_tint[mi].mean(1)
        rgb = np.clip(rgb * c_sh[:, None], 0, 255).astype(np.uint8)

        if np.any(keep_splat):
            cx, cy, cz, rgb = cx[keep_splat], cy[keep_splat], cz[keep_splat], rgb[keep_splat]
            # Write back-to-front (painter's order guarantees nearest wins)
            zb[cy, cx] = cz
            img[cy, cx] = rgb

    # ---- Pass 2: Exact barycentric rasterization for larger triangles ----
    large_idx = np.where(large_mask)[0]
    if len(large_idx):
        # Cap degenerate extreme triangles
        xs0, xs1, xs2 = sx[large_idx, 0], sx[large_idx, 1], sx[large_idx, 2]
        ys0, ys1, ys2 = sy[large_idx, 0], sy[large_idx, 1], sy[large_idx, 2]
        denoms = (ys1 - ys2) * (xs0 - xs2) + (xs2 - xs1) * (ys0 - ys2)
        valid = np.abs(denoms) > 1e-4

        for loc_k in np.where(valid)[0]:
            ti = int(large_idx[loc_k])
            x0, x1 = int(x0_all[ti]), int(x1_all[ti])
            y0, y1 = int(y0_all[ti]), int(y1_all[ti])
            inv_d = 1.0 / float(denoms[loc_k])

            gx = np.arange(x0, x1 + 1, dtype=np.float32)[None, :] + 0.5
            gy = np.arange(y0, y1 + 1, dtype=np.float32)[:, None] + 0.5
            ax, bx, cx_v = float(xs0[loc_k]), float(xs1[loc_k]), float(xs2[loc_k])
            ay, by, cy_v = float(ys0[loc_k]), float(ys1[loc_k]), float(ys2[loc_k])

            w0 = ((by - cy_v) * (gx - cx_v) + (cx_v - bx) * (gy - cy_v)) * inv_d
            w1 = ((cy_v - ay) * (gx - cx_v) + (ax - cx_v) * (gy - cy_v)) * inv_d
            w2 = 1.0 - w0 - w1
            m = (w0 >= -1e-3) & (w1 >= -1e-3) & (w2 >= -1e-3)
            if not np.any(m):
                continue

            z = w0 * sz[ti, 0] + w1 * sz[ti, 1] + w2 * sz[ti, 2]
            sub_z = zb[y0:y1 + 1, x0:x1 + 1]
            m &= z < sub_z
            if not np.any(m):
                continue

            w0m, w1m, w2m = w0[m], w1[m], w2[m]
            t_slot = int(tex_idx[ti])
            if 0 <= t_slot < len(textures) and textures[t_slot] is not None:
                tex = textures[t_slot]
                th, tw = tex.shape[:2]
                u = w0m * uv[ti, 0, 0] + w1m * uv[ti, 1, 0] + w2m * uv[ti, 2, 0]
                v = w0m * uv[ti, 0, 1] + w1m * uv[ti, 1, 1] + w2m * uv[ti, 2, 1]
                iu = np.clip((u * tw).astype(np.int32), 0, tw - 1)
                iv = np.clip((v * th).astype(np.int32), 0, th - 1)
                samp = tex[iv, iu]
                if cutout_mask is not None and bool(cutout_mask[ti]):
                    opaque = samp[:, 3] >= 96
                    if not np.any(opaque):
                        continue
                    if not np.all(opaque):
                        ys_m, xs_m = np.where(m)
                        ys_m, xs_m = ys_m[opaque], xs_m[opaque]
                        w0m, w1m, w2m = w0m[opaque], w1m[opaque], w2m[opaque]
                        rgb_m = samp[opaque, :3].astype(np.float32)
                        sh_m = w0m * shade[ti, 0] + w1m * shade[ti, 1] + w2m * shade[ti, 2]
                        if vert_tint is not None:
                            vt = (w0m[:, None] * vert_tint[ti, 0] + w1m[:, None] * vert_tint[ti, 1]
                                  + w2m[:, None] * vert_tint[ti, 2])
                            rgb_m *= vt
                        col_out = np.clip(rgb_m * sh_m[:, None], 0, 255).astype(np.uint8)
                        sub_z[ys_m, xs_m] = z[ys_m, xs_m]
                        img[y0:y1 + 1, x0:x1 + 1][ys_m, xs_m] = col_out
                        continue
                rgb_m = samp[:, :3].astype(np.float32)
            elif flat_col is not None:
                rgb_m = np.broadcast_to(flat_col[ti].astype(np.float32), (len(w0m), 3)).copy()
            else:
                rgb_m = np.full((len(w0m), 3), 175.0, dtype=np.float32)

            sh_m = w0m * shade[ti, 0] + w1m * shade[ti, 1] + w2m * shade[ti, 2]
            if vert_tint is not None:
                vt = (w0m[:, None] * vert_tint[ti, 0] + w1m[:, None] * vert_tint[ti, 1]
                      + w2m[:, None] * vert_tint[ti, 2])
                rgb_m *= vt
            col_out = np.clip(rgb_m * sh_m[:, None], 0, 255).astype(np.uint8)
            sub_z[m] = z[m]
            img[y0:y1 + 1, x0:x1 + 1][m] = col_out

    return Image.fromarray(img)


# ---------------------------------------------------------------------------
# High-level thumbnail renderers by asset type
# ---------------------------------------------------------------------------

def render_classic_tris(
    L: Level,
    tri_dict: dict[str, Any],
    tile_cache: dict[int, np.ndarray] | None = None,
    size: int = THUMB_SIZE,
    yaw_deg: float = 152.0,
    pitch_deg: float = 18.0,
) -> Image.Image:
    """Render classic triangulated mesh dict (from mesh_ops.triangulate_classic_mesh)."""
    pos = tri_dict['pos']
    if len(pos) == 0:
        return Image.fromarray(make_backdrop(size))
    tiles_needed = sorted(int(t) for t in np.unique(tri_dict['tile']) if t >= 0)
    tmap = {t: i for i, t in enumerate(tiles_needed)}
    tex_list: list[np.ndarray | None] = []
    for t in tiles_needed:
        if tile_cache is not None and t in tile_cache:
            tex_list.append(tile_cache[t])
        elif t < L.ntiles:
            arr = L.tile_rgba(t)
            if tile_cache is not None:
                tile_cache[t] = arr
            tex_list.append(arr)
        else:
            tex_list.append(None)
    remapped = np.full(len(pos), -1, dtype=np.int32)
    for orig_t, slot in tmap.items():
        remapped[tri_dict['tile'] == orig_t] = slot
    uv_norm = tri_dict['uv'] / 256.0
    cutout = np.ones(len(pos), dtype=bool)
    return rasterize_triangles(
        pos=pos, nrm=tri_dict['nrm'], uv=uv_norm,
        tex_idx=remapped, textures=tex_list,
        flat_col=tri_dict['col'], cutout_mask=cutout,
        size=size, yaw_deg=yaw_deg, pitch_deg=pitch_deg,
    )


def render_trm_hd(
    trm: TrmModel,
    tex_dir: Path,
    size: int = THUMB_SIZE,
    yaw_deg: float = 152.0,
    pitch_deg: float = 18.0,
) -> Image.Image:
    """Render a Remastered .TRM model with its BC7 DDS textures."""
    if trm.is_dummy or len(trm.indices) < 3 or len(trm.positions) == 0:
        return Image.fromarray(make_backdrop(size))
    tri = trm.indices[:(len(trm.indices) // 3) * 3].reshape(-1, 3)
    pos = trm.positions[tri]
    nrm = trm.normals[tri]
    uv = trm.uvs[tri]
    # TRM vertex layer byte is 1-based into tex_ids (0 = untextured/first)
    lay = trm.layers[tri[:, 0]].astype(np.int32) - 1
    if len(trm.tex_ids) > 0:
        lay = np.where((lay >= 0) & (lay < len(trm.tex_ids)), lay, 0)
    else:
        lay = np.full(len(tri), -1, dtype=np.int32)
    textures = [load_dds_rgba(str(tex_dir / f'{tid}.DDS')) for tid in trm.tex_ids]
    # Apply alpha cutout only for textures that aren't TR3 low-alpha mask textures
    cutout = np.zeros(len(tri), dtype=bool)
    for slot, tx in enumerate(textures):
        if tx is not None:
            mean_a = float(tx[:, :, 3].mean())
            min_a = int(tx[:, :, 3].min())
            if min_a < 32 and mean_a > 90.0:
                cutout[lay == slot] = True
    return rasterize_triangles(
        pos=pos, nrm=nrm, uv=uv, tex_idx=lay, textures=textures,
        cutout_mask=cutout, size=size, yaw_deg=yaw_deg, pitch_deg=pitch_deg,
    )


def render_trg_parts_hd(
    parts: list[dict[str, Any]],
    tex_dir: Path,
    size: int = THUMB_SIZE,
    yaw_deg: float = 148.0,
    pitch_deg: float = 22.0,
) -> Image.Image:
    """Render extracted TRG HD parts (static meshes or building/terrain kits)."""
    pos_l, nrm_l, uv_l, tidx_l, tint_l, cut_l = [], [], [], [], [], []
    dds_to_slot: dict[int, int] = {}
    textures: list[np.ndarray | None] = []

    def get_slot(did: int) -> int:
        if did not in dds_to_slot:
            dds_to_slot[did] = len(textures)
            textures.append(load_dds_rgba(str(tex_dir / f'{did}.DDS')))
        return dds_to_slot[did]

    for part in parts:
        V = part['verts']
        I = part['indices']
        local_dds = part['dds_ids']
        if len(I) < 3 or len(V) == 0:
            continue
        tri = I[:(len(I) // 3) * 3].reshape(-1, 3)
        P = V['p'][tri, :3].astype(np.float32)
        N = (V['n'][tri, :3].astype(np.float32) - 127.0) / 127.0
        U = V['l'][tri, 3].astype(np.float32) / 255.0
        Vv = V['c'][tri, 3].astype(np.float32) / 255.0
        UV = np.stack([U, Vv], axis=-1)

        # Map 1-based local layer -> global texture slot
        lay_raw = V['n'][tri[:, 0], 3]
        slot_arr = np.full(len(tri), -1, dtype=np.int32)
        for lv in np.unique(lay_raw):
            lvi = int(lv)
            if 1 <= lvi <= len(local_dds):
                slot_arr[lay_raw == lv] = get_slot(local_dds[lvi - 1])

        # Gentle vertex color tint (avoid pitch-black baked room shadows in catalog thumbs)
        v_col = V['c'][tri, :3].astype(np.float32) / 128.0
        v_lgt = V['l'][tri, :3].astype(np.float32) / 128.0
        tint = np.clip(0.55 + 0.45 * np.clip(v_col * 0.7 + v_lgt * 0.5, 0.3, 1.3), 0.65, 1.25)

        is_cut = part.get('pass', 0) == 1 or part.get('rtype', 0) in (7, 8)
        pos_l.append(P)
        nrm_l.append(N)
        uv_l.append(UV)
        tidx_l.append(slot_arr)
        tint_l.append(tint)
        cut_l.append(np.full(len(tri), is_cut, dtype=bool))

    if not pos_l:
        return Image.fromarray(make_backdrop(size))

    cut_all = np.concatenate(cut_l, axis=0)
    tidx_all = np.concatenate(tidx_l, axis=0)
    # Guard TR3 facade textures whose alpha is a mask (mean < 90)
    for slot, tx in enumerate(textures):
        if tx is not None and float(tx[:, :, 3].mean()) < 70.0:
            cut_all[tidx_all == slot] = False

    return rasterize_triangles(
        pos=np.concatenate(pos_l, axis=0),
        nrm=np.concatenate(nrm_l, axis=0),
        uv=np.concatenate(uv_l, axis=0),
        tex_idx=tidx_all,
        textures=textures,
        vert_tint=np.concatenate(tint_l, axis=0),
        cutout_mask=cut_all,
        size=size,
        yaw_deg=yaw_deg,
        pitch_deg=pitch_deg,
    )


def render_sprite_thumb(pixels_rgba: np.ndarray, size: int = THUMB_SIZE) -> Image.Image:
    """Render a sprite RGBA array centered on the studio backdrop."""
    bg = Image.fromarray(make_backdrop(size)).convert('RGBA')
    if pixels_rgba.size == 0:
        return bg.convert('RGB')
    sp = Image.fromarray(pixels_rgba, 'RGBA')
    max_s = int(size * 0.78)
    scale = min(max_s / max(sp.width, 1), max_s / max(sp.height, 1))
    nw = max(1, int(round(sp.width * scale)))
    nh = max(1, int(round(sp.height * scale)))
    sp_r = sp.resize((nw, nh), Image.NEAREST if scale >= 1.5 else Image.LANCZOS)
    bg.alpha_composite(sp_r, ((size - nw) // 2, (size - nh) // 2))
    return bg.convert('RGB')


def render_texset_collage(images: list[Image.Image], size: int = THUMB_SIZE) -> Image.Image:
    """Render a 4x4 grid collage of representative texture pages."""
    bg = Image.fromarray(make_backdrop(size))
    if not images:
        return bg
    grid = 4 if len(images) >= 9 else (3 if len(images) >= 4 else 2)
    pad = 4
    cell = (size - pad * (grid + 1)) // grid
    picks = images[:grid * grid]
    for k, im in enumerate(picks):
        r, c = divmod(k, grid)
        thumb = im.convert('RGB').resize((cell, cell), Image.BILINEAR)
        bg.paste(thumb, (pad + c * (cell + pad), pad + r * (cell + pad)))
    return bg


def render_placeholder(label: str, size: int = THUMB_SIZE) -> Image.Image:
    """Clean studio placeholder when only classic or only HD exists."""
    im = Image.fromarray(make_backdrop(size, accent=(28, 32, 42)))
    d = ImageDraw.Draw(im)
    d.rectangle((14, 14, size - 15, size - 15), outline=(65, 76, 94), width=1)
    d.text((24, size // 2 - 8), label[:20], fill=(140, 152, 174))
    return im
