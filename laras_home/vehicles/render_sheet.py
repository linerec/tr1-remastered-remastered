"""Blender 4.4.1 headless comparison contact-sheet & orthographic silhouette renderer for exported .TRM models.

Loads actual exported .TRM binary geometry + packed textures from <bundle_dir>, reconstructs
the multi-shader clear-coat paint / metallic / translucent glass / matte / wreck materials
(with exact uVehTint, uVehRoofTint, uVehRimTint livery tinting, automotive cyclorama studio
lighting, realistic progressive L6 scrape/dent/crumple damage, and bone posing from manifest.json),
renders ALL 7 layers (L1..L7), optionally exports transparent-background orthographic silhouettes
and L1 hero renders for objective IoU + colour evaluation, and composites side-by-side comparison
contact sheets against <art_root> into <out_dir>/{wendover,moorland90,aldwych_gt}_compare.png.

Pure Blender 4.4.1 built-in Python (bpy + numpy + zlib; zero external packages required).

Usage:
  blender -b --factory-startup --python laras_home/vehicles/render_sheet.py -- \
      <bundle> <art_root> <out_dir> [mirror_dir] [--eval-dir <dir>] [--eval-only] [--vehicles wendover,...]
"""
from __future__ import annotations

import json
import math
from pathlib import Path
import shutil
import struct
import sys
import zlib
from typing import Dict, List, Optional, Sequence, Tuple

import bpy
from mathutils import Vector
import numpy as np

# TR1 -> Blender scale (1820 TRu -> ~4.04 m)
SCALE = 1.0 / 450.0


# ---------------------------------------------------------------------------
# Pure-Python/NumPy PNG I/O, resampling & crisp 5x7 HUD text (zero PIL needed)
# ---------------------------------------------------------------------------

_FONT_5X7: Dict[str, Tuple[str, ...]] = {
    ' ': ('00000', '00000', '00000', '00000', '00000', '00000', '00000'),
    '.': ('00000', '00000', '00000', '00000', '00000', '01100', '01100'),
    ',': ('00000', '00000', '00000', '00000', '00000', '00110', '01100'),
    ':': ('00000', '01100', '01100', '00000', '01100', '01100', '00000'),
    '-': ('00000', '00000', '00000', '11111', '00000', '00000', '00000'),
    '+': ('00000', '00100', '00100', '11111', '00100', '00100', '00000'),
    '/': ('00001', '00010', '00010', '00100', '01000', '01000', '10000'),
    '|': ('00100', '00100', '00100', '00100', '00100', '00100', '00100'),
    '=': ('00000', '00000', '11111', '00000', '11111', '00000', '00000'),
    '(': ('00010', '00100', '01000', '01000', '01000', '00100', '00010'),
    ')': ('01000', '00100', '00010', '00010', '00010', '00100', '01000'),
    '&': ('01100', '10010', '10100', '01000', '10101', '10010', '01101'),
    '_': ('00000', '00000', '00000', '00000', '00000', '00000', '11111'),
    '0': ('01110', '10001', '10011', '10101', '11001', '10001', '01110'),
    '1': ('00100', '01100', '00100', '00100', '00100', '00100', '01110'),
    '2': ('01110', '10001', '00001', '00110', '01000', '10000', '11111'),
    '3': ('11110', '00001', '00001', '01110', '00001', '00001', '11110'),
    '4': ('00010', '00110', '01010', '10010', '11111', '00010', '00010'),
    '5': ('11111', '10000', '11110', '00001', '00001', '10001', '01110'),
    '6': ('01110', '10000', '11110', '10001', '10001', '10001', '01110'),
    '7': ('11111', '00001', '00010', '00100', '01000', '01000', '01000'),
    '8': ('01110', '10001', '10001', '01110', '10001', '10001', '01110'),
    '9': ('01110', '10001', '10001', '01111', '00001', '00001', '01110'),
    'A': ('01110', '10001', '10001', '11111', '10001', '10001', '10001'),
    'B': ('11110', '10001', '10001', '11110', '10001', '10001', '11110'),
    'C': ('01110', '10001', '10000', '10000', '10000', '10001', '01110'),
    'D': ('11110', '10001', '10001', '10001', '10001', '10001', '11110'),
    'E': ('11111', '10000', '10000', '11110', '10000', '10000', '11111'),
    'F': ('11111', '10000', '10000', '11110', '10000', '10000', '10000'),
    'G': ('01110', '10001', '10000', '10111', '10001', '10001', '01110'),
    'H': ('10001', '10001', '10001', '11111', '10001', '10001', '10001'),
    'I': ('01110', '00100', '00100', '00100', '00100', '00100', '01110'),
    'J': ('00111', '00010', '00010', '00010', '10010', '10010', '01100'),
    'K': ('10001', '10010', '10100', '11000', '10100', '10010', '10001'),
    'L': ('10000', '10000', '10000', '10000', '10000', '10000', '11111'),
    'M': ('10001', '11011', '10101', '10101', '10001', '10001', '10001'),
    'N': ('10001', '11001', '10101', '10011', '10001', '10001', '10001'),
    'O': ('01110', '10001', '10001', '10001', '10001', '10001', '01110'),
    'P': ('11110', '10001', '10001', '11110', '10000', '10000', '10000'),
    'Q': ('01110', '10001', '10001', '10001', '10101', '10010', '01101'),
    'R': ('11110', '10001', '10001', '11110', '10100', '10010', '10001'),
    'S': ('01111', '10000', '10000', '01110', '00001', '00001', '11110'),
    'T': ('11111', '00100', '00100', '00100', '00100', '00100', '00100'),
    'U': ('10001', '10001', '10001', '10001', '10001', '10001', '01110'),
    'V': ('10001', '10001', '10001', '10001', '10001', '01010', '00100'),
    'W': ('10001', '10001', '10001', '10101', '10101', '11011', '10001'),
    'X': ('10001', '10001', '01010', '00100', '01010', '10001', '10001'),
    'Y': ('10001', '10001', '01010', '00100', '00100', '00100', '00100'),
    'Z': ('11111', '00001', '00010', '00100', '01000', '10000', '11111'),
}


def load_image_rgba(path: Path) -> np.ndarray:
    """Load any PNG into top-down (H, W, 4) uint8 RGBA via bpy.data.images."""
    img = bpy.data.images.load(str(path), check_existing=False)
    w, h = img.size[0], img.size[1]
    px = np.empty(w * h * 4, dtype=np.float32)
    img.pixels.foreach_get(px)
    bpy.data.images.remove(img)
    arr = np.clip(np.rint(px.reshape(h, w, 4) * 255.0), 0, 255).astype(np.uint8)
    return np.ascontiguousarray(arr[::-1])


def load_image_rgb(path: Path) -> np.ndarray:
    return np.ascontiguousarray(load_image_rgba(path)[:, :, :3])


def _png_chunk(tag: bytes, data: bytes) -> bytes:
    return struct.pack('>I', len(data)) + tag + data + struct.pack('>I', zlib.crc32(tag + data) & 0xFFFFFFFF)


def save_png(path: Path, arr: np.ndarray) -> None:
    """Write top-down uint8 (H, W, 3) RGB or (H, W, 4) RGBA array as a valid PNG."""
    h, w, c = arr.shape
    assert c in (3, 4) and arr.dtype == np.uint8
    color_type = 2 if c == 3 else 6
    raw_rows = np.concatenate([np.zeros((h, 1), dtype=np.uint8), arr.reshape(h, w * c)], axis=1)
    comp = zlib.compress(raw_rows.tobytes(), level=6)
    ihdr = struct.pack('>IIBBBBB', w, h, 8, color_type, 0, 0, 0)
    data = b'\x89PNG\r\n\x1a\n' + _png_chunk(b'IHDR', ihdr) + _png_chunk(b'IDAT', comp) + _png_chunk(b'IEND', b'')
    path.write_bytes(data)


def resize_rgb(img: np.ndarray, dst_w: int, dst_h: int) -> np.ndarray:
    """Crisp bilinear/box-filtered RGB resize using pure NumPy."""
    src_h, src_w, _ = img.shape
    if src_w == dst_w and src_h == dst_h:
        return img.copy()
    cur = img.astype(np.float32)
    while cur.shape[0] >= dst_h * 2 and cur.shape[1] >= dst_w * 2:
        h2 = (cur.shape[0] // 2) * 2
        w2 = (cur.shape[1] // 2) * 2
        cur = 0.25 * (
            cur[0:h2:2, 0:w2:2] + cur[1:h2:2, 0:w2:2] +
            cur[0:h2:2, 1:w2:2] + cur[1:h2:2, 1:w2:2]
        )
    sh, sw, _ = cur.shape
    ys = np.linspace(0.0, max(0, sh - 1), dst_h, dtype=np.float32)
    xs = np.linspace(0.0, max(0, sw - 1), dst_w, dtype=np.float32)
    y0 = np.floor(ys).astype(np.int32)
    x0 = np.floor(xs).astype(np.int32)
    y1 = np.minimum(y0 + 1, sh - 1)
    x1 = np.minimum(x0 + 1, sw - 1)
    wy = (ys - y0)[:, None, None]
    wx = (xs - x0)[None, :, None]
    top = cur[y0][:, x0] * (1.0 - wx) + cur[y0][:, x1] * wx
    bot = cur[y1][:, x0] * (1.0 - wx) + cur[y1][:, x1] * wx
    out = top * (1.0 - wy) + bot * wy
    return np.clip(np.rint(out), 0, 255).astype(np.uint8)


def fit_box(img: np.ndarray, w: int, h: int, bg: Tuple[int, int, int] = (232, 235, 240)) -> np.ndarray:
    canvas = np.empty((h, w, 3), dtype=np.uint8)
    canvas[:, :] = bg
    sh, sw, _ = img.shape
    sc = min(w / max(1, sw), h / max(1, sh))
    nw, nh = max(1, int(round(sw * sc))), max(1, int(round(sh * sc)))
    resized = resize_rgb(img, nw, nh)
    y0 = (h - nh) // 2
    x0 = (w - nw) // 2
    canvas[y0:y0 + nh, x0:x0 + nw] = resized
    return canvas


def draw_rect(canvas: np.ndarray, x0: int, y0: int, x1: int, y1: int, rgb: Tuple[int, int, int]) -> None:
    h, w, _ = canvas.shape
    xa, xb = max(0, x0), min(w, x1)
    ya, yb = max(0, y0), min(h, y1)
    if xa < xb and ya < yb:
        canvas[ya:yb, xa:xb] = rgb


def draw_text(canvas: np.ndarray, x: int, y: int, text: str, rgb: Tuple[int, int, int], scale: int = 2) -> None:
    h, w, _ = canvas.shape
    cx = x
    for ch in text.upper():
        glyph = _FONT_5X7.get(ch, _FONT_5X7[' '])
        for ry, row in enumerate(glyph):
            for rx, bit in enumerate(row):
                if bit == '1':
                    ya = y + ry * scale
                    xa = cx + rx * scale
                    if 0 <= ya < h and 0 <= xa < w:
                        canvas[ya:min(h, ya + scale), xa:min(w, xa + scale)] = rgb
        cx += 6 * scale


def tile_grid(
    images: Sequence[np.ndarray],
    cols: int,
    rows: int,
    cell_w: int,
    cell_h: int,
    labels: Optional[Sequence[str]] = None,
    pad: int = 6,
) -> np.ndarray:
    W = cols * cell_w + (cols + 1) * pad
    H = rows * cell_h + (rows + 1) * pad
    out = np.empty((H, W, 3), dtype=np.uint8)
    out[:, :] = (222, 226, 232)
    for idx, im in enumerate(images):
        r, c = divmod(idx, cols)
        x = pad + c * (cell_w + pad)
        y = pad + r * (cell_h + pad)
        out[y:y + cell_h, x:x + cell_w] = fit_box(im, cell_w, cell_h)
        if labels and idx < len(labels) and labels[idx]:
            txt = labels[idx]
            tw = len(txt) * 12 + 14
            draw_rect(out, x + 4, y + 4, x + 4 + tw, y + 26, (20, 24, 32))
            draw_text(out, x + 10, y + 8, txt, (242, 246, 252), scale=2)
    return out


# ---------------------------------------------------------------------------
# TRM binary parser & Blender Cycles automotive photography studio setup
# ---------------------------------------------------------------------------

def tr_to_bl_pt(p: Sequence[float]) -> Vector:
    return Vector((float(p[0]) * SCALE, float(p[2]) * SCALE, -float(p[1]) * SCALE))


def parse_trm(path: Path) -> dict:
    raw = path.read_bytes()
    assert raw[:4] == b'TRM\x02', f'Not TRM\\x02: {path}'
    n_sh = struct.unpack_from('<I', raw, 4)[0]
    shaders = []
    for i in range(n_sh):
        kind, *vals = struct.unpack_from('<I4f6I', raw, 8 + i * 44)
        shaders.append(dict(
            slot=i, kind=kind,
            solid_start=vals[4], solid_count=vals[5],
            blended_start=vals[6], blended_count=vals[7],
        ))
    off = 8 + 44 * n_sh
    n_tex = struct.unpack_from('<I', raw, off)[0]
    tex_ids = list(struct.unpack_from(f'<{n_tex}H', raw, off + 4))
    off += 4 + 2 * n_tex
    if off % 4:
        off += 4 - (off % 4)
    n_anim = struct.unpack_from('<I', raw, off)[0]
    off += 4 + 48 * n_anim
    n_ix, n_v = struct.unpack_from('<II', raw, off)
    off += 8
    ix = np.frombuffer(raw, dtype='<u2', count=n_ix, offset=off).copy()
    off += 2 * n_ix
    if off % 4:
        off += 4 - (off % 4)
    vdtype = np.dtype([('p', '<3f4'), ('n', '4u1'), ('g', '3u1'), ('u', 'u1'), ('w', '3u1'), ('v', 'u1')])
    verts = np.frombuffer(raw, dtype=vdtype, count=n_v, offset=off).copy()

    tris_list, sh_list, blend_list = [], [], []
    for sh in shaders:
        if sh['solid_count'] > 0:
            s0, s1 = sh['solid_start'], sh['solid_start'] + sh['solid_count']
            t = ix[s0:s1].reshape(-1, 3)
            tris_list.append(t)
            sh_list.append(np.full(len(t), sh['kind'], dtype=np.int32))
            blend_list.append(np.zeros(len(t), dtype=np.uint8))
        if sh['blended_count'] > 0:
            b0, b1 = sh['blended_start'], sh['blended_start'] + sh['blended_count']
            t = ix[b0:b1].reshape(-1, 3)
            tris_list.append(t)
            sh_list.append(np.full(len(t), sh['kind'], dtype=np.int32))
            blend_list.append(np.ones(len(t), dtype=np.uint8))

    tris_trm = np.concatenate(tris_list, axis=0)
    tris = tris_trm[:, ::-1]
    sh_kind = np.concatenate(sh_list, axis=0)
    is_blend = np.concatenate(blend_list, axis=0)

    pos_tr = verts['p'].astype(np.float64)
    norm_tr = (verts['n'][:, :3].astype(np.float64) - 127.0) / 126.0
    norm_tr /= np.maximum(np.linalg.norm(norm_tr, axis=1, keepdims=True), 1e-6)
    layer = verts['n'][:, 3].astype(np.int32)
    bone = verts['g'][:, 0].astype(np.int32)
    uv_trm = np.stack([verts['u'].astype(np.float32) / 255.0, verts['v'].astype(np.float32) / 255.0], axis=1)

    return dict(
        pos_tr=pos_tr, norm_tr=norm_tr, layer=layer, bone=bone,
        uv_trm=uv_trm, tris=tris, sh_kind=sh_kind, is_blend=is_blend, tex_ids=tex_ids,
    )


def _rot_tr(axis_tr: Sequence[float], deg: float) -> np.ndarray:
    ax = np.asarray(axis_tr, dtype=np.float64)
    ax = ax / max(1e-9, float(np.linalg.norm(ax)))
    a = math.radians(deg)
    c, s = math.cos(a), math.sin(a)
    x, y, z = ax
    return np.array([
        [c + x * x * (1 - c), x * y * (1 - c) - z * s, x * z * (1 - c) + y * s],
        [y * x * (1 - c) + z * s, c + y * y * (1 - c), y * z * (1 - c) - x * s],
        [z * x * (1 - c) - y * s, z * y * (1 - c) + x * s, c + z * z * (1 - c)],
    ], dtype=np.float64)


def compute_bone_transforms(
    bones_meta: Sequence[dict],
    rot_deg: Optional[Dict[int, Tuple[Tuple[float, float, float], float]]] = None,
    explode: Optional[Dict[int, Tuple[float, float, float]]] = None,
) -> Tuple[List[np.ndarray], List[np.ndarray]]:
    rot_deg = rot_deg or {}
    explode = explode or {}
    n = len(bones_meta)
    piv = [np.array(b['pivot'], dtype=np.float64) for b in bones_meta]
    R_w: List[np.ndarray] = [np.eye(3)] * n
    P_w: List[np.ndarray] = [np.zeros(3)] * n
    for i, b in enumerate(bones_meta):
        p = int(b['parent'])
        ex = np.array(explode.get(i, (0.0, 0.0, 0.0)), dtype=np.float64)
        R_loc = _rot_tr(*rot_deg[i]) if i in rot_deg else np.eye(3)
        if p < 0:
            P_w[i] = piv[i] + ex
            R_w[i] = R_loc
        else:
            P_w[i] = P_w[p] + R_w[p] @ (piv[i] - piv[p]) + ex
            R_w[i] = R_w[p] @ R_loc
    return R_w, P_w


def _tint_body_rgba(
    src_rgba: np.ndarray,
    hero_paint: Tuple[int, int, int],
    hero_roof: Tuple[int, int, int],
    paint_rgb: Optional[Tuple[int, int, int]] = None,
    roof_rgb: Optional[Tuple[int, int, int]] = None,
    damage_wear: float = 0.0,
) -> np.ndarray:
    arr = src_rgba.astype(np.float32).copy()

    def _recolor(q: np.ndarray, _src_rgb: Tuple[int, int, int], dst_rgb: Tuple[int, int, int]) -> np.ndarray:
        lum = 0.299 * q[..., 0] + 0.587 * q[..., 1] + 0.114 * q[..., 2]
        ref_lum = max(24.0, float(np.percentile(lum, 82)))
        gain = np.clip(lum / ref_lum, 0.65, 1.08)[..., None]
        out = q.copy()
        out[..., :3] = np.clip(gain * np.array(dst_rgb, dtype=np.float32)[None, None, :], 0.0, 255.0)
        return out

    if paint_rgb is not None:
        arr[:256, :256] = _recolor(arr[:256, :256], hero_paint, paint_rgb)
    if roof_rgb is not None:
        arr[:256, 256:] = _recolor(arr[:256, 256:], hero_roof, roof_rgb)

    if damage_wear > 0.0:
        rng = np.random.default_rng(42)
        yy = np.linspace(0.0, 1.0, 256, dtype=np.float32)[:, None, None]
        grime = np.clip((yy - 0.50) * 1.4 * damage_wear, 0.0, 0.55)
        mud = np.array([96.0, 82.0, 66.0], dtype=np.float32)[None, None, :]
        noise = rng.uniform(-1.0, 1.0, (256, 512, 1)).astype(np.float32)
        arr[:256, :, :3] = np.clip(arr[:256, :, :3] * (1.0 - grime) + mud * grime + noise * (10.0 * damage_wear), 0.0, 255.0)

    return arr.astype(np.uint8)


def _tint_wheel_rgba(src_rgba: np.ndarray, rim_rgb: Optional[Tuple[int, int, int]]) -> np.ndarray:
    if rim_rgb is None:
        return src_rgba.copy()
    arr = src_rgba.astype(np.float32).copy()
    q0 = arr[:256, :256]
    lum = (0.299 * q0[..., 0] + 0.587 * q0[..., 1] + 0.114 * q0[..., 2]) / 185.0
    q0[..., :3] = np.clip(lum[..., None] * np.array(rim_rgb, dtype=np.float32)[None, None, :], 0.0, 255.0)
    arr[:256, :256] = q0
    return arr.astype(np.uint8)


def _setup_scene() -> None:
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.render.engine = 'CYCLES'
    scene.cycles.device = 'CPU'
    scene.cycles.samples = 22
    scene.cycles.use_adaptive_sampling = True
    scene.cycles.adaptive_threshold = 0.025
    scene.cycles.max_bounces = 4
    scene.cycles.diffuse_bounces = 2
    scene.cycles.glossy_bounces = 2
    scene.cycles.transparent_max_bounces = 6
    scene.cycles.transmission_bounces = 2
    scene.cycles.use_denoising = True
    scene.render.image_settings.file_format = 'PNG'
    scene.render.image_settings.color_mode = 'RGBA'
    vts = [e.identifier for e in scene.view_settings.bl_rna.properties['view_transform'].enum_items]
    scene.view_settings.view_transform = 'AgX' if 'AgX' in vts else 'Filmic'
    scene.view_settings.look = 'None'
    scene.view_settings.exposure = 0.18

    # Pro Automotive Cyclorama Studio World:
    # - Camera rays see clean light-grey studio sweep (0.76, 0.77, 0.78) matching vart/art L1 backdrop!
    # - Reflection rays see dark studio walls (0.09..0.14) + controlled overhead softbox canopy (0.85)
    #   so deep navy/green/blue car paints stay rich & saturated with sleek clearcoat highlights!
    world = bpy.data.worlds.new('StudioWorld')
    scene.world = world
    world.use_nodes = True
    nt = world.node_tree
    nt.nodes.clear()
    out = nt.nodes.new('ShaderNodeOutputWorld')
    lp = nt.nodes.new('ShaderNodeLightPath')
    mix_sh = nt.nodes.new('ShaderNodeMixShader')

    bg_cam = nt.nodes.new('ShaderNodeBackground')
    bg_cam.inputs['Color'].default_value = (0.74, 0.75, 0.77, 1.0)
    bg_cam.inputs['Strength'].default_value = 0.90

    tc = nt.nodes.new('ShaderNodeTexCoord')
    sep = nt.nodes.new('ShaderNodeSeparateXYZ')
    ramp = nt.nodes.new('ShaderNodeValToRGB')
    elts = ramp.color_ramp.elements
    elts[0].position = 0.05
    elts[0].color = (0.06, 0.07, 0.09, 1.0)
    elts[1].position = 0.68
    elts[1].color = (0.14, 0.15, 0.18, 1.0)
    e2 = ramp.color_ramp.elements.new(0.79)
    e2.color = (0.58, 0.60, 0.62, 1.0)
    e3 = ramp.color_ramp.elements.new(0.96)
    e3.color = (0.76, 0.78, 0.80, 1.0)

    bg_env = nt.nodes.new('ShaderNodeBackground')
    bg_env.inputs['Strength'].default_value = 0.58

    nt.links.new(tc.outputs['Generated'], sep.inputs['Vector'])
    nt.links.new(sep.outputs['Z'], ramp.inputs['Fac'])
    nt.links.new(ramp.outputs['Color'], bg_env.inputs['Color'])
    nt.links.new(lp.outputs['Is Camera Ray'], mix_sh.inputs['Fac'])
    nt.links.new(bg_env.outputs['Background'], mix_sh.inputs[1])
    nt.links.new(bg_cam.outputs['Background'], mix_sh.inputs[2])
    nt.links.new(mix_sh.outputs['Shader'], out.inputs['Surface'])

    bpy.ops.mesh.primitive_plane_add(size=26.0, location=(0.0, 0.0, -0.002))
    ground = bpy.context.active_object
    ground.name = 'StudioGround'
    gmat = bpy.data.materials.new('GroundMat')
    gmat.use_nodes = True
    gnt = gmat.node_tree
    gnt.nodes.clear()
    g_out = gnt.nodes.new('ShaderNodeOutputMaterial')
    g_lp = gnt.nodes.new('ShaderNodeLightPath')
    g_mix = gnt.nodes.new('ShaderNodeMixShader')
    # Camera & diffuse rays see clean studio sweep floor with crisp car shadow;
    # Glossy reflection rays see dark charcoal studio floor so lower doors NEVER turn chalky grey!
    g_vis = gnt.nodes.new('ShaderNodeBsdfPrincipled')
    g_vis.inputs['Base Color'].default_value = (0.72, 0.73, 0.75, 1.0)
    g_vis.inputs['Roughness'].default_value = 0.88
    if 'Specular IOR Level' in g_vis.inputs:
        g_vis.inputs['Specular IOR Level'].default_value = 0.08
    g_refl = gnt.nodes.new('ShaderNodeBsdfDiffuse')
    g_refl.inputs['Color'].default_value = (0.04, 0.045, 0.055, 1.0)
    gnt.links.new(g_lp.outputs['Is Glossy Ray'], g_mix.inputs['Fac'])
    gnt.links.new(g_vis.outputs['BSDF'], g_mix.inputs[1])
    gnt.links.new(g_refl.outputs['BSDF'], g_mix.inputs[2])
    gnt.links.new(g_mix.outputs['Shader'], g_out.inputs['Surface'])
    ground.data.materials.append(gmat)

    # Focused automotive studio overhead softbox + balanced front/side sculpting lights
    lights = [
        ('OverheadSoftbox', (0.0, 0.1, 5.9), (0, 0, 0), 610.0, 5.2, (1.0, 1.0, 1.0)),
        ('FrontKey',        (4.0, 4.4, 3.2), (58, 0, 140), 540.0, 3.2, (1.0, 0.99, 0.97)),
        ('LeftKey',         (-4.0, 4.2, 3.2), (58, 0, -140), 500.0, 3.2, (0.98, 0.99, 1.0)),
        ('RearRim',         (0.0, -5.6, 3.5), (56, 0, 0), 460.0, 3.8, (0.98, 0.99, 1.0)),
    ]
    for name, loc, rot_d, energy, size, col in lights:
        ldata = bpy.data.lights.new(name, type='AREA')
        ldata.energy = energy
        ldata.size = size
        ldata.color = col
        lobj = bpy.data.objects.new(name, ldata)
        lobj.location = loc
        lobj.rotation_euler = tuple(math.radians(a) for a in rot_d)
        scene.collection.objects.link(lobj)

    cam_data = bpy.data.cameras.new('MainCam')
    cam_obj = bpy.data.objects.new('MainCam', cam_data)
    scene.collection.objects.link(cam_obj)
    scene.camera = cam_obj


def _make_material(
    name: str,
    img_path: Path,
    sh_kind: int,
    is_blend: bool,
    is_wreck: bool,
    damage_stage: int = 0,
) -> bpy.types.Material:
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new('ShaderNodeOutputMaterial')
    tex = nt.nodes.new('ShaderNodeTexImage')
    bl_img = bpy.data.images.load(str(img_path), check_existing=False)
    bl_img.pack()
    tex.image = bl_img
    tex.extension = 'EXTEND'

    if is_blend:
        # Realistic dark smoky automotive glass (shows interior faintly without milky sky glare;
        # stays crystal-clear on low-alpha headlamp polycarbonate covers!).
        bsdf = nt.nodes.new('ShaderNodeBsdfPrincipled')
        bsdf.inputs['Roughness'].default_value = 0.04
        bsdf.inputs['Metallic'].default_value = 0.02
        if 'Specular IOR Level' in bsdf.inputs:
            bsdf.inputs['Specular IOR Level'].default_value = 0.24
        if 'Coat Weight' in bsdf.inputs:
            bsdf.inputs['Coat Weight'].default_value = 0.28
            bsdf.inputs['Coat Roughness'].default_value = 0.02
        transp = nt.nodes.new('ShaderNodeBsdfTransparent')
        # Mild smoked green-grey transmission tint keeps dark cabin glass rich without blocking headlamp interiors
        transp.inputs['Color'].default_value = (0.58, 0.65, 0.64, 1.0)
        mix = nt.nodes.new('ShaderNodeMixShader')
        mul = nt.nodes.new('ShaderNodeMath')
        mul.operation = 'MULTIPLY'
        # Keep cracked windscreen spiderweb super crisp and visible!
        mul.inputs[1].default_value = 1.0 if damage_stage >= 2 else 0.86
        nt.links.new(tex.outputs['Color'], bsdf.inputs['Base Color'])
        nt.links.new(tex.outputs['Alpha'], mul.inputs[0])
        nt.links.new(mul.outputs['Value'], mix.inputs['Fac'])
        nt.links.new(transp.outputs['BSDF'], mix.inputs[1])
        nt.links.new(bsdf.outputs['BSDF'], mix.inputs[2])
        nt.links.new(mix.outputs['Shader'], out.inputs['Surface'])
    else:
        bsdf = nt.nodes.new('ShaderNodeBsdfPrincipled')
        color_out = tex.outputs['Color']

        # Progressive L6 procedural world-space scrape, chipped primer, mud & scorch streaks!
        if (not is_wreck) and damage_stage >= 1 and sh_kind in (0, 14):
            geom = nt.nodes.new('ShaderNodeNewGeometry')
            mapping = nt.nodes.new('ShaderNodeMapping')
            # Stretch noise sharply along car length (Blender Y) to form realistic road scrape streaks!
            mapping.inputs['Scale'].default_value = (1.6, 0.28, 12.0)
            nt.links.new(geom.outputs['Position'], mapping.inputs['Vector'])

            noise = nt.nodes.new('ShaderNodeTexNoise')
            noise.inputs['Scale'].default_value = 3.8 if damage_stage == 1 else 4.6
            noise.inputs['Detail'].default_value = 9.0
            noise.inputs['Roughness'].default_value = 0.65
            nt.links.new(mapping.outputs['Vector'], noise.inputs['Vector'])

            # Mask scrapes to front bumper corner, front right flank & lower body
            sep = nt.nodes.new('ShaderNodeSeparateXYZ')
            nt.links.new(geom.outputs['Position'], sep.inputs['Vector'])
            h_ramp = nt.nodes.new('ShaderNodeMapRange')
            h_ramp.clamp = True
            h_ramp.inputs['From Min'].default_value = 0.08
            h_ramp.inputs['From Max'].default_value = 0.68 if damage_stage == 1 else 1.15
            h_ramp.inputs['To Min'].default_value = 1.0
            h_ramp.inputs['To Max'].default_value = 0.0 if damage_stage == 1 else 0.22
            nt.links.new(sep.outputs['Z'], h_ramp.inputs['Value'])

            y_ramp = nt.nodes.new('ShaderNodeMapRange')
            y_ramp.clamp = True
            y_ramp.inputs['From Min'].default_value = -0.6
            y_ramp.inputs['From Max'].default_value = 1.65
            y_ramp.inputs['To Min'].default_value = 0.20
            y_ramp.inputs['To Max'].default_value = 1.0
            nt.links.new(sep.outputs['Y'], y_ramp.inputs['Value'])

            mask_mul = nt.nodes.new('ShaderNodeMath')
            mask_mul.operation = 'MULTIPLY'
            nt.links.new(h_ramp.outputs['Result'], mask_mul.inputs[0])
            nt.links.new(y_ramp.outputs['Result'], mask_mul.inputs[1])

            n_mul = nt.nodes.new('ShaderNodeMath')
            n_mul.operation = 'MULTIPLY'
            nt.links.new(noise.outputs['Fac'], n_mul.inputs[0])
            nt.links.new(mask_mul.outputs['Value'], n_mul.inputs[1])

            scuff_ramp = nt.nodes.new('ShaderNodeValToRGB')
            se = scuff_ramp.color_ramp.elements
            if damage_stage == 1:
                se[0].position = 0.39
                se[0].color = (0.0, 0.0, 0.0, 1.0)
                se[1].position = 0.56
                se[1].color = (0.78, 0.78, 0.78, 1.0)
                scuff_col = (0.52, 0.50, 0.46, 1.0)  # gritty paint-transfer scrapes + road dust
            elif damage_stage == 2:
                se[0].position = 0.36
                se[0].color = (0.0, 0.0, 0.0, 1.0)
                se[1].position = 0.55
                se[1].color = (0.85, 0.85, 0.85, 1.0)
                scuff_col = (0.38, 0.40, 0.44, 1.0)  # bare metal / primer crash scrapes
            else:
                se[0].position = 0.28
                se[0].color = (0.0, 0.0, 0.0, 1.0)
                se[1].position = 0.50
                se[1].color = (0.90, 0.90, 0.90, 1.0)
                scuff_col = (0.10, 0.09, 0.08, 1.0)  # heavy dark soot/scorch & deep gouges!
            nt.links.new(n_mul.outputs['Value'], scuff_ramp.inputs['Fac'])

            mix_col = nt.nodes.new('ShaderNodeMix')
            mix_col.data_type = 'RGBA'
            mix_col.inputs['B'].default_value = scuff_col
            nt.links.new(scuff_ramp.outputs['Color'], mix_col.inputs['Factor'])
            nt.links.new(color_out, mix_col.inputs['A'])
            color_out = mix_col.outputs['Result']

            # Roughen scraped areas so scuffs kill clearcoat gloss!
            r_mix = nt.nodes.new('ShaderNodeMapRange')
            r_mix.clamp = True
            r_mix.inputs['From Min'].default_value = 0.0
            r_mix.inputs['From Max'].default_value = 1.0
            r_mix.inputs['To Min'].default_value = 0.20 if sh_kind == 14 else 0.72
            r_mix.inputs['To Max'].default_value = 0.92
            nt.links.new(scuff_ramp.outputs['Color'], r_mix.inputs['Value'])
            nt.links.new(r_mix.outputs['Result'], bsdf.inputs['Roughness'])

        nt.links.new(color_out, bsdf.inputs['Base Color'])
        if is_wreck:
            bsdf.inputs['Roughness'].default_value = 0.92
            bsdf.inputs['Metallic'].default_value = 0.06
        elif sh_kind == 14:
            bsdf.inputs['Metallic'].default_value = 0.15
            if not bsdf.inputs['Roughness'].is_linked:
                bsdf.inputs['Roughness'].default_value = 0.22
            if 'Specular IOR Level' in bsdf.inputs:
                bsdf.inputs['Specular IOR Level'].default_value = 0.36
            if 'Coat Weight' in bsdf.inputs:
                bsdf.inputs['Coat Weight'].default_value = 0.42 if damage_stage == 0 else (0.28 if damage_stage == 1 else 0.16)
                bsdf.inputs['Coat Roughness'].default_value = 0.09 if damage_stage == 0 else 0.20
        elif sh_kind == 3:
            bsdf.inputs['Metallic'].default_value = 0.56
            bsdf.inputs['Roughness'].default_value = 0.24
        else:
            bsdf.inputs['Metallic'].default_value = 0.04
            if not bsdf.inputs['Roughness'].is_linked:
                bsdf.inputs['Roughness'].default_value = 0.76
        nt.links.new(bsdf.outputs['BSDF'], out.inputs['Surface'])
    return mat


def _apply_3d_crumple(pos_tr: np.ndarray, v_bones: np.ndarray, bones_meta: Sequence[dict], strength: float) -> np.ndarray:
    """Apply realistic 3D crash crumpling (buckled bonnet, pushed front-right nose & dented right door)."""
    p = pos_tr.copy()
    if strength <= 0.0:
        return p
    kind_by_bone = {b['index']: b['kind'] for b in bones_meta}
    # Identify bonnet, front bumper, front-right wing, front-right door vertices
    bon_ids = {b['index'] for b in bones_meta if b['kind'] == 'bonnet'}
    bf_ids = {b['index'] for b in bones_meta if b['kind'] == 'bumper' and b['pivot'][2] > 0}
    wfr_ids = {b['index'] for b in bones_meta if b['name'] in ('wing_fr', 'door_fr')}

    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    # 1. Bonnet V-buckle upward & front nose compression (TR1 -Y is UP!)
    m_bon = np.isin(v_bones, list(bon_ids))
    if np.any(m_bon):
        zb = z[m_bon]
        z0, z1 = float(zb.min()), float(zb.max())
        u = (zb - z0) / max(1.0, z1 - z0)
        xb = x[m_bon]
        # Dramatic crease buckle peaking around u = 0.65 (front-middle of bonnet!)
        ridge = np.exp(-((u - 0.62) / 0.22) ** 2) * np.exp(-((xb - 45.0) / 210.0) ** 2)
        dent_lip = np.clip((u - 0.75) / 0.25, 0.0, 1.0) * np.exp(-((xb - 140.0) / 180.0) ** 2)
        ripple = np.sin(xb * 0.032) * np.cos(zb * 0.025) * 14.0
        p[m_bon, 1] += (-54.0 * ridge + 26.0 * dent_lip + ripple) * strength
        p[m_bon, 2] -= (38.0 * dent_lip) * strength

    # 2. Front bumper corner crumple inward (+X right front corner pushed back & dented)
    m_bf = np.isin(v_bones, list(bf_ids))
    if np.any(m_bf):
        xf = x[m_bf]
        zf = z[m_bf]
        w_imp = np.exp(-((xf - 165.0) / 165.0) ** 2)
        p[m_bf, 2] -= (48.0 * w_imp + 12.0 * np.sin(xf * 0.04)) * strength
        p[m_bf, 1] += (18.0 * w_imp) * strength

    # 3. Right front door & wing side impact denting (pushed inward along -X!)
    m_side = np.isin(v_bones, list(wfr_ids))
    if np.any(m_side):
        ys = -y[m_side]
        zs = z[m_side]
        # Localized side crunch in middle of right front door & front right fender!
        d_door = np.exp(-((zs - 85.0) / 155.0) ** 2) * np.exp(-((ys - 280.0) / 130.0) ** 2)
        d_wing = np.exp(-((zs - 690.0) / 140.0) ** 2) * np.exp(-((ys - 290.0) / 135.0) ** 2)
        crease = (np.sin(zs * 0.038) * 10.0) * (d_door + d_wing)
        p[m_side, 0] -= (44.0 * d_door + 36.0 * d_wing + crease) * strength

    return p


def _build_car_object(
    trm: dict,
    bones_meta: Sequence[dict],
    png_map: Dict[int, Path],
    *,
    is_wreck: bool = False,
    hidden_bones: Sequence[int] = (),
    rot_deg: Optional[Dict[int, Tuple[Tuple[float, float, float], float]]] = None,
    explode: Optional[Dict[int, Tuple[float, float, float]]] = None,
    damage_stage: int = 0,
    crumple: float = 0.0,
) -> bpy.types.Object:
    hidden = set(hidden_bones)
    R_w, P_w = compute_bone_transforms(bones_meta, rot_deg=rot_deg, explode=explode)
    pivs = [np.array(b['pivot'], dtype=np.float64) for b in bones_meta]

    pos_tr = _apply_3d_crumple(trm['pos_tr'], trm['bone'], bones_meta, crumple)
    norm_tr = trm['norm_tr'].copy()
    v_bones = trm['bone']
    for b_idx in range(len(bones_meta)):
        m = v_bones == b_idx
        if not np.any(m):
            continue
        pos_tr[m] = (pos_tr[m] - pivs[b_idx]) @ R_w[b_idx].T + P_w[b_idx]
        norm_tr[m] = norm_tr[m] @ R_w[b_idx].T

    pos_bl = np.stack([pos_tr[:, 0] * SCALE, pos_tr[:, 2] * SCALE, -pos_tr[:, 1] * SCALE], axis=1)
    norm_bl = np.stack([norm_tr[:, 0], norm_tr[:, 2], -norm_tr[:, 1]], axis=1)
    norm_bl /= np.maximum(np.linalg.norm(norm_bl, axis=1, keepdims=True), 1e-6)

    tris = trm['tris']
    tri_bones = v_bones[tris[:, 0]]
    keep = np.array([int(b) not in hidden for b in tri_bones], dtype=bool)
    tris = tris[keep]
    sh_kind = trm['sh_kind'][keep]
    is_blend = trm['is_blend'][keep]
    tri_layer = trm['layer'][tris[:, 0]]

    used_v, inv = np.unique(tris.reshape(-1), return_inverse=True)
    tris_local = inv.reshape(-1, 3)
    V_use = pos_bl[used_v]
    N_use = norm_bl[used_v]
    UV_use = trm['uv_trm'][used_v]

    mesh = bpy.data.meshes.new('CarMesh')
    mesh.from_pydata(V_use.tolist(), [], tris_local.tolist())

    uv_layer = mesh.uv_layers.new(name='UVMap')
    loop_vi = tris_local.reshape(-1)
    uv_flat = np.empty((len(loop_vi), 2), dtype=np.float32)
    uv_flat[:, 0] = UV_use[loop_vi, 0]
    uv_flat[:, 1] = 1.0 - UV_use[loop_vi, 1]
    uv_layer.data.foreach_set('uv', uv_flat.reshape(-1))

    mat_slots: Dict[Tuple[int, int, int], int] = {}
    tex_ids = trm['tex_ids']
    mat_indices = np.zeros(len(tris_local), dtype=np.int32)
    for fi in range(len(tris_local)):
        lay = int(tri_layer[fi])
        tid = tex_ids[max(0, min(len(tex_ids) - 1, lay - 1))]
        key = (tid, int(sh_kind[fi]), int(is_blend[fi]))
        slot = mat_slots.get(key)
        if slot is None:
            slot = len(mat_slots)
            mat_slots[key] = slot
            mat = _make_material(
                f'M_{tid}_{key[1]}_{key[2]}_{damage_stage}',
                png_map[tid], key[1], bool(key[2]), is_wreck, damage_stage=damage_stage,
            )
            mesh.materials.append(mat)
        mat_indices[fi] = slot
    mesh.polygons.foreach_set('material_index', mat_indices)
    mesh.polygons.foreach_set('use_smooth', [True] * len(mesh.polygons))

    # When 3D crumpling is applied, recompute crisp deformed normals so dents catch light dramatically!
    if crumple <= 0.0:
        loop_normals = N_use[loop_vi]
        mesh.normals_split_custom_set(loop_normals.tolist())
    mesh.update()

    obj = bpy.data.objects.new('Vehicle', mesh)
    bpy.context.scene.collection.objects.link(obj)
    return obj


def _build_glass_id_object(
    trm: dict,
    bones_meta: Sequence[dict],
    hidden_bones: Sequence[int] = (),
    side_only: bool = False,
) -> bpy.types.Object:
    """Build an exact Holdout/Emissive mask object: cabin glass = white emissive, all other parts = Holdout."""
    hidden = set(hidden_bones)
    excl_kinds = {'light', 'bumper', 'wing'}
    if side_only:
        excl_kinds |= {'glass_front', 'glass_front_cracked', 'glass_rear'}
    excl_bones = {b['index'] for b in bones_meta if b['kind'] in excl_kinds}
    pos_tr = trm['pos_tr']
    pos_bl = np.stack([pos_tr[:, 0] * SCALE, pos_tr[:, 2] * SCALE, -pos_tr[:, 1] * SCALE], axis=1)
    v_bones = trm['bone']
    tris = trm['tris']
    tri_bones = v_bones[tris[:, 0]]
    keep = np.array([int(b) not in hidden for b in tri_bones], dtype=bool)
    tris = tris[keep]
    is_blend = trm['is_blend'][keep]
    tri_bones_k = tri_bones[keep]

    used_v, inv = np.unique(tris.reshape(-1), return_inverse=True)
    tris_local = inv.reshape(-1, 3)
    mesh = bpy.data.meshes.new('CarGlassMaskMesh')
    mesh.from_pydata(pos_bl[used_v].tolist(), [], tris_local.tolist())

    m_hold = bpy.data.materials.new('HoldoutMat')
    m_hold.use_nodes = True
    nt_h = m_hold.node_tree
    nt_h.nodes.clear()
    nt_h.links.new(nt_h.nodes.new('ShaderNodeHoldout').outputs['Holdout'],
                   nt_h.nodes.new('ShaderNodeOutputMaterial').inputs['Surface'])

    m_emit = bpy.data.materials.new('GlassEmitMat')
    m_emit.use_nodes = True
    nt_e = m_emit.node_tree
    nt_e.nodes.clear()
    em = nt_e.nodes.new('ShaderNodeEmission')
    em.inputs['Color'].default_value = (1.0, 1.0, 1.0, 1.0)
    nt_e.links.new(em.outputs['Emission'], nt_e.nodes.new('ShaderNodeOutputMaterial').inputs['Surface'])

    mesh.materials.append(m_hold)
    mesh.materials.append(m_emit)
    # Only cabin glass (or strictly side-elevation windows when side_only=True) emits white; body/pillars occlude!
    is_cabin_glass = (is_blend == 1) & np.array([int(b) not in excl_bones for b in tri_bones_k], dtype=bool)
    mesh.polygons.foreach_set('material_index', is_cabin_glass.astype(np.int32))
    mesh.update()
    obj = bpy.data.objects.new('VehicleGlassMask', mesh)
    bpy.context.scene.collection.objects.link(obj)
    return obj


def _clear_vehicles() -> None:
    scene = bpy.context.scene
    for obj in list(scene.objects):
        if obj.name.startswith('Vehicle'):
            bpy.data.objects.remove(obj, do_unlink=True)
    for mesh in list(bpy.data.meshes):
        if mesh.users == 0:
            bpy.data.meshes.remove(mesh)
    for mat in list(bpy.data.materials):
        if mat.users == 0:
            bpy.data.materials.remove(mat)
    for img in list(bpy.data.images):
        if img.users == 0:
            bpy.data.images.remove(img)


def _aim_camera(
    eye: Tuple[float, float, float],
    target: Tuple[float, float, float],
    *,
    lens: float = 62.0,
    ortho_scale: Optional[float] = None,
    top_roll_rad: float = -math.pi * 0.5,
) -> None:
    cam = bpy.context.scene.camera
    cam.location = Vector(eye)
    direction = Vector(target) - Vector(eye)
    if abs(direction.normalized().z) > 0.99:
        cam.rotation_euler = (0.0, 0.0, top_roll_rad)
    else:
        cam.rotation_euler = direction.to_track_quat('-Z', 'Y').to_euler()
    if ortho_scale is not None:
        cam.data.type = 'ORTHO'
        cam.data.ortho_scale = ortho_scale
    else:
        cam.data.type = 'PERSP'
        cam.data.lens = lens


def _render_to_rgba(tmp_png: Path, width: int, height: int, samples: int = 20, transparent: bool = False) -> np.ndarray:
    scene = bpy.context.scene
    ground = bpy.data.objects.get('StudioGround')
    if ground is not None:
        ground.hide_render = transparent
    scene.render.film_transparent = transparent
    scene.render.resolution_x = width
    scene.render.resolution_y = height
    scene.cycles.samples = samples
    scene.render.filepath = str(tmp_png)
    bpy.ops.render.render(write_still=True)
    if ground is not None:
        ground.hide_render = False
    scene.render.film_transparent = False
    return load_image_rgba(tmp_png)


def _render_to_rgb(tmp_png: Path, width: int, height: int, samples: int = 20) -> np.ndarray:
    return np.ascontiguousarray(_render_to_rgba(tmp_png, width, height, samples=samples, transparent=False)[:, :, :3])


def _render_vehicle_sheet(
    vid: str,
    manifest: dict,
    bundle_dir: Path,
    art_dir: Path,
    tmp_dir: Path,
    *,
    eval_dir: Optional[Path] = None,
    eval_only: bool = False,
) -> Optional[np.ndarray]:
    models = {m['key']: m for m in manifest['models']}
    m_intact = models[vid]
    m_wreck = models[f'{vid}_wreck']
    m_taxi = models['wendover_taxi'] if vid == 'wendover' else None

    trm_intact = parse_trm(bundle_dir / m_intact['trm_rel'])
    trm_wreck = parse_trm(bundle_dir / m_wreck['trm_rel'])
    trm_taxi = parse_trm(bundle_dir / m_taxi['trm_rel']) if m_taxi else None

    base_pngs: Dict[int, Path] = {}
    for tid in m_intact['tex_ids']:
        base_pngs[tid] = bundle_dir / 'PNG' / f'{tid}.png'
    for tid in m_wreck['tex_ids']:
        base_pngs[tid] = bundle_dir / 'PNG' / f'{tid}.png'

    bones = m_intact['bones']
    dims = m_intact['dimensions']
    bone_by_name = {b['name']: b for b in bones}
    cracked_idx = next(b['index'] for b in bones if b['name'] == 'glass_front_cracked')
    clean_ws_idx = next(b['index'] for b in bones if b['name'] == 'glass_front')
    extra_idx = next((b['index'] for b in bones if b['kind'] in ('roof_extra', 'roof_rack')), None)

    hero_lv = m_intact['liveries'][0]
    hero_paint = tuple(hero_lv['paint'])
    if vid == 'wendover':
        hero_roof = (222, 212, 178)
    elif vid == 'moorland90':
        hero_roof = (68, 96, 66)
    else:
        hero_roof = hero_paint

    body_tid = m_intact['tex_ids'][0]
    wheel_tid = m_intact['tex_ids'][1]
    body_src_rgba = load_image_rgba(base_pngs[body_tid])
    wheel_src_rgba = load_image_rgba(base_pngs[wheel_tid])
    tmp_png = tmp_dir / f'{vid}_frame.png'

    def _default_hidden(show_extra: bool) -> List[int]:
        h = [cracked_idx]
        if extra_idx is not None and not show_extra:
            h.append(extra_idx)
        return h

    def _livery_pngs(tag: str, paint_rgb, roof_rgb=None, rim_rgb=None, wear: float = 0.0) -> Dict[int, Path]:
        pmap = dict(base_pngs)
        b_out = tmp_dir / f'{vid}_{tag}_body.png'
        save_png(b_out, _tint_body_rgba(body_src_rgba, hero_paint, hero_roof, paint_rgb, roof_rgb, wear))
        pmap[body_tid] = b_out
        if rim_rgb is not None:
            w_out = tmp_dir / f'{vid}_{tag}_wheel.png'
            save_png(w_out, _tint_wheel_rgba(wheel_src_rgba, rim_rgb))
            pmap[wheel_tid] = w_out
        return pmap

    cz = dims['height'] * 0.44 * SCALE
    default_extra = (vid == 'moorland90')

    # Exact camera azimuth, low heroic height & 64mm studio focal length matching vart/art L1 concepts!
    # (+X,+Y) -> nose right / right side visible (Wendover F34)
    # (-X,+Y) -> nose left  / left side visible  (Moorland F34, Aldwych F34)
    # (+X,-Y) -> nose right / right side visible (Wendover R34, Aldwych R34)
    # (-X,-Y) -> nose left  / left side visible  (Moorland R34)
    f_sx = 1.0 if vid == 'wendover' else -1.0
    r_sx = -1.0 if vid == 'moorland90' else 1.0
    dist_x = 5.05 if vid != 'moorland90' else 5.25
    dist_y = 5.60 if vid != 'moorland90' else 5.70
    eye_z = cz + (0.44 if vid != 'moorland90' else 0.48)
    cam_f34 = ((f_sx * dist_x, dist_y, eye_z), (0.0, 0.0, cz))
    cam_r34 = ((r_sx * dist_x, -dist_y, eye_z), (0.0, 0.0, cz))

    # --- L1: Front 3/4 & Rear 3/4 ---
    _clear_vehicles()
    _build_car_object(trm_intact, bones, base_pngs, hidden_bones=_default_hidden(default_extra))
    _aim_camera(*cam_f34, lens=64.0)
    l1_front = _render_to_rgb(tmp_png, 540, 360, samples=26)
    _aim_camera(*cam_r34, lens=64.0)
    l1_rear = _render_to_rgb(tmp_png, 540, 360, samples=26)
    if eval_dir is not None:
        eval_dir.mkdir(parents=True, exist_ok=True)
        save_png(eval_dir / f'{vid}_l1_front34.png', l1_front)
        save_png(eval_dir / f'{vid}_l1_rear34.png', l1_rear)

    # --- Exact Transparent-Background Orthographic Silhouettes for Objective Blueprint IoU Gate ---
    os_side = (dims['front'] + dims['rear']) * SCALE * 1.18
    os_end = max(dims['half_width'] * 2, dims['height']) * SCALE * 1.28
    if eval_dir is not None:
        _aim_camera((8.0, 0.0, cz), (0.0, 0.0, cz), ortho_scale=os_side)
        save_png(eval_dir / f'{vid}_ortho_side.png', _render_to_rgba(tmp_png, 512, 320, samples=4, transparent=True))
        _aim_camera((0.0, 0.0, 9.0), (0.0, 0.0, cz), ortho_scale=os_side, top_roll_rad=-math.pi * 0.5)
        save_png(eval_dir / f'{vid}_ortho_top.png', _render_to_rgba(tmp_png, 512, 320, samples=4, transparent=True))
        _aim_camera((0.0, 8.0, cz), (0.0, 0.0, cz), ortho_scale=os_end)
        save_png(eval_dir / f'{vid}_ortho_front.png', _render_to_rgba(tmp_png, 384, 384, samples=4, transparent=True))
        _aim_camera((0.0, -8.0, cz), (0.0, 0.0, cz), ortho_scale=os_end)
        save_png(eval_dir / f'{vid}_ortho_rear.png', _render_to_rgba(tmp_png, 384, 384, samples=4, transparent=True))
        # Exact Holdout cabin-glass masks for Round 3 side glass IoU (side windows only) + Aldwych L1 glass darkness (all cabin glass)!
        _clear_vehicles()
        _build_glass_id_object(trm_intact, bones, hidden_bones=_default_hidden(default_extra), side_only=True)
        _aim_camera((8.0, 0.0, cz), (0.0, 0.0, cz), ortho_scale=os_side)
        save_png(eval_dir / f'{vid}_ortho_side_glass.png', _render_to_rgba(tmp_png, 512, 320, samples=4, transparent=True))
        if vid == 'aldwych_gt':
            _clear_vehicles()
            _build_glass_id_object(trm_intact, bones, hidden_bones=_default_hidden(default_extra), side_only=False)
            _aim_camera(*cam_f34, lens=64.0)
            save_png(eval_dir / f'{vid}_l1_front34_glass.png', _render_to_rgba(tmp_png, 540, 360, samples=4, transparent=True))
            _aim_camera(*cam_r34, lens=64.0)
            save_png(eval_dir / f'{vid}_l1_rear34_glass.png', _render_to_rgba(tmp_png, 540, 360, samples=4, transparent=True))
        if not eval_only:
            _clear_vehicles()
            _build_car_object(trm_intact, bones, base_pngs, hidden_bones=_default_hidden(default_extra))
    if eval_only:
        return None

    our_l1 = tile_grid([l1_front, l1_rear], 2, 1, 540, 360, ['TRM FRONT 3/4', 'TRM REAR 3/4'])

    # --- L2: 4 Orthographics + Dimension Labels ---
    _aim_camera((8.0, 0.0, cz), (0.0, 0.0, cz), ortho_scale=os_side * 1.06)
    o_side = _render_to_rgb(tmp_png, 520, 270, samples=16)
    _aim_camera((0.0, 8.0, cz), (0.0, 0.0, cz), ortho_scale=os_end * 1.08)
    o_front = _render_to_rgb(tmp_png, 340, 270, samples=16)
    _aim_camera((0.0, 0.0, 9.0), (0.0, 0.0, cz), ortho_scale=os_side * 1.06, top_roll_rad=-math.pi * 0.5)
    o_top = _render_to_rgb(tmp_png, 520, 270, samples=16)
    _aim_camera((0.0, -8.0, cz), (0.0, 0.0, cz), ortho_scale=os_end * 1.08)
    o_rear = _render_to_rgb(tmp_png, 340, 270, samples=16)
    dim_txt = f"L={dims['front']+dims['rear']} W={dims['half_width']*2} H={dims['height']} WB={dims['wheelbase']}"
    our_l2 = tile_grid(
        [o_side, o_front, o_top, o_rear], 2, 2, 460, 260,
        [f'SIDE ({dim_txt})', 'FRONT ORTHO', 'TOP PLAN', 'REAR ORTHO'],
    )

    # --- L3: Exploded Parts & Hinges ---
    ex_map: Dict[int, Tuple[float, float, float]] = {}
    rot_map: Dict[int, Tuple[Tuple[float, float, float], float]] = {}
    for b in bones:
        i, kind = b['index'], b['kind']
        px, _py, pz = b['pivot']
        if kind == 'door':
            rot_map[i] = (tuple(b['hinge_axis']), b['open_deg'] * 0.85)
            ex_map[i] = (math.copysign(125.0, px), 0.0, 0.0)
        elif kind == 'bonnet':
            rot_map[i] = (tuple(b['hinge_axis']), b['open_deg'] * 0.90)
            ex_map[i] = (0.0, -75.0, 75.0)
        elif kind == 'boot':
            rot_map[i] = (tuple(b['hinge_axis']), b['open_deg'] * 0.85)
            ex_map[i] = (0.0, -50.0, -90.0)
        elif kind == 'bumper':
            ex_map[i] = (0.0, 0.0, 175.0 if pz > 0 else -175.0)
        elif kind == 'wing':
            ex_map[i] = (math.copysign(145.0, px), -20.0, 40.0)
        elif kind == 'rim':
            ex_map[i] = (math.copysign(175.0, px), 45.0, 0.0)
        elif kind in ('roof_extra', 'roof_rack'):
            ex_map[i] = (0.0, -165.0, 0.0)
        elif kind == 'light':
            ex_map[i] = (math.copysign(55.0, px), -18.0, 85.0 if pz > 0 else -85.0)
    _clear_vehicles()
    _build_car_object(trm_intact, bones, base_pngs, hidden_bones=[cracked_idx], rot_deg=rot_map, explode=ex_map)
    _aim_camera((5.2, 5.5, 2.35), (0.0, 0.0, cz + 0.15), lens=48.0)
    l3_f = _render_to_rgb(tmp_png, 540, 360, samples=18)
    _aim_camera((-5.2, -5.5, 2.35), (0.0, 0.0, cz + 0.15), lens=48.0)
    l3_r = _render_to_rgb(tmp_png, 540, 360, samples=18)
    our_l3 = tile_grid([l3_f, l3_r], 2, 1, 540, 360, ['EXPLODED FRONT 3/4', 'EXPLODED REAR 3/4'])

    # --- L4: Interior Visibility (Through Glass + Open RHD Driver Door) ---
    _clear_vehicles()
    _build_car_object(trm_intact, bones, base_pngs, hidden_bones=_default_hidden(default_extra))
    _aim_camera((1.65, 2.65, cz + 0.68), (0.15, 0.12, cz - 0.02), lens=50.0)
    l4_glass = _render_to_rgb(tmp_png, 540, 360, samples=22)
    d_fr = bone_by_name['door_fr']
    _clear_vehicles()
    _build_car_object(
        trm_intact, bones, base_pngs,
        hidden_bones=_default_hidden(default_extra),
        rot_deg={d_fr['index']: (tuple(d_fr['hinge_axis']), d_fr['open_deg'])},
    )
    _aim_camera((2.35, -0.55, cz + 0.42), (0.05, 0.35, cz - 0.05), lens=42.0)
    l4_open = _render_to_rgb(tmp_png, 540, 360, samples=22)
    our_l4 = tile_grid([l4_glass, l4_open], 2, 1, 540, 360, ['THROUGH-GLASS CABIN', 'OPEN RHD DOOR COCKPIT'])

    # --- L5: 6 Detail Close-Ups ---
    _clear_vehicles()
    _build_car_object(trm_intact, bones, base_pngs, hidden_bones=_default_hidden(True))
    w_fr = tr_to_bl_pt(bone_by_name['rim_fr']['pivot'])
    hl_fr = tr_to_bl_pt(bone_by_name['light_fr']['pivot'])
    tl_rl = tr_to_bl_pt(bone_by_name['light_rl']['pivot'])
    nose = Vector((0.0, dims['front'] * SCALE, dims['height'] * 0.42 * SCALE))
    mir_targets = {
        'wendover':   Vector((342.0 * SCALE, 268.0 * SCALE, 396.0 * SCALE)),
        'moorland90': Vector((416.0 * SCALE, 242.0 * SCALE, 632.0 * SCALE)),
        'aldwych_gt': Vector((444.0 * SCALE, 150.0 * SCALE, 412.0 * SCALE)),
    }
    mir_p = mir_targets[vid]

    d_shots: List[Tuple[str, Tuple[float, float, float], Tuple[float, float, float], float]] = [
        ('1. WHEEL', (w_fr.x + 1.05, w_fr.y + 0.32, w_fr.z + 0.12), (w_fr.x, w_fr.y, w_fr.z), 55.0),
        ('2. HEADLAMP', (hl_fr.x + 0.55, hl_fr.y + 0.95, hl_fr.z + 0.25), (hl_fr.x, hl_fr.y, hl_fr.z), 60.0),
        ('3. TAILLAMP', (tl_rl.x - 0.55, tl_rl.y - 0.95, tl_rl.z + 0.22), (tl_rl.x, tl_rl.y, tl_rl.z), 60.0),
        ('4. GRILLE', (0.45, nose.y + 1.35, nose.z + 0.12), (0.0, nose.y, nose.z), 55.0),
        ('5. MIRROR', (mir_p.x + 0.72, mir_p.y + 0.55, mir_p.z + 0.18), (mir_p.x - 0.08, mir_p.y - 0.10, mir_p.z - 0.04), 52.0),
    ]
    d_imgs: List[np.ndarray] = []
    if vid == 'wendover':
        for _lbl, eye, tgt, fl in d_shots:
            _aim_camera(eye, tgt, lens=fl)
            d_imgs.append(_render_to_rgb(tmp_png, 340, 240, samples=16))
        _clear_vehicles()
        taxi_pmap = _livery_pngs('taxi_d6', (26, 28, 32), (222, 212, 178), (38, 40, 44))
        _build_car_object(trm_taxi, m_taxi['bones'], taxi_pmap, hidden_bones=[cracked_idx])
        ts = tr_to_bl_pt(bone_by_name['roof_extra']['pivot'])
        _aim_camera((ts.x + 0.72, ts.y + 0.95, ts.z + 0.38), (ts.x, ts.y, ts.z + 0.02), lens=55.0)
        d_imgs.append(_render_to_rgb(tmp_png, 340, 240, samples=16))
        d_labels = [s[0] for s in d_shots] + ['6. TAXI SIGN']
    elif vid == 'moorland90':
        sp = tr_to_bl_pt(bone_by_name['spare_wheel']['pivot'])
        d_shots.append(('6. SPARE + RACK', (sp.x - 1.25, sp.y - 1.55, sp.z + 0.55), (0.0, sp.y + 0.35, sp.z + 0.25), 45.0))
        for _lbl, eye, tgt, fl in d_shots:
            _aim_camera(eye, tgt, lens=fl)
            d_imgs.append(_render_to_rgb(tmp_png, 340, 240, samples=16))
        d_labels = [s[0] for s in d_shots]
    else:
        rear_low = Vector((0.0, -dims['rear'] * SCALE, 0.35))
        d_shots.append(('6. DIFFUSER + WING', (1.15, rear_low.y - 1.65, rear_low.z + 0.45), (0.0, rear_low.y, rear_low.z + 0.30), 48.0))
        for _lbl, eye, tgt, fl in d_shots:
            _aim_camera(eye, tgt, lens=fl)
            d_imgs.append(_render_to_rgb(tmp_png, 340, 240, samples=16))
        d_labels = [s[0] for s in d_shots]
    our_l5 = tile_grid(d_imgs, 3, 2, 340, 240, d_labels)

    # --- L6: 5 Unmistakably Distinct Progressive Damage States + Burnt Wreck TRM ---
    l6_imgs: List[np.ndarray] = []
    cam_l6 = ((dist_x, dist_y, eye_z + 0.08), (0.0, 0.0, cz))
    # State 1: Factory intact
    _clear_vehicles()
    _build_car_object(trm_intact, bones, base_pngs, hidden_bones=_default_hidden(default_extra))
    _aim_camera(*cam_l6, lens=60.0)
    l6_imgs.append(_render_to_rgb(tmp_png, 360, 250, samples=18))

    # State 2: Visibly scraped bumper corner, scuffed lower flank & dusty grime
    pm_s2 = _livery_pngs('dmg2', hero_paint, hero_roof, wear=0.65)
    _clear_vehicles()
    _build_car_object(trm_intact, bones, pm_s2, hidden_bones=_default_hidden(default_extra), damage_stage=1)
    _aim_camera(*cam_l6, lens=60.0)
    l6_imgs.append(_render_to_rgb(tmp_png, 360, 250, samples=18))

    # State 3: Visibly crumpled bonnet + dented door/bumper + bright white spiderweb cracked windscreen + broken headlamp
    bf_i = bone_by_name['bumper_f']['index']
    hl_i = bone_by_name['light_fr']['index']
    pm_s3 = _livery_pngs('dmg3', hero_paint, hero_roof, wear=0.85)
    _clear_vehicles()
    h3 = [clean_ws_idx, hl_i] + ([extra_idx] if extra_idx is not None and not default_extra else [])
    _build_car_object(
        trm_intact, bones, pm_s3, hidden_bones=h3,
        rot_deg={bf_i: ((0, 0, 1), 8.5)}, damage_stage=2, crumple=0.72,
    )
    _aim_camera(*cam_l6, lens=60.0)
    l6_imgs.append(_render_to_rgb(tmp_png, 360, 250, samples=18))

    # State 4: Heavy damage (popped buckled bonnet, open dented door, missing bumper/wing/tyre/door glass, scorched)
    bon_b = bone_by_name['bonnet']
    wfr_i = bone_by_name['wing_fr']['index']
    tfr_i = bone_by_name['tyre_fr']['index']
    dfr_gl = bone_by_name['glass_door_fr']['index']
    h4 = [clean_ws_idx, bf_i, wfr_i, hl_i, tfr_i, dfr_gl] + ([extra_idx] if extra_idx is not None and not default_extra else [])
    _clear_vehicles()
    _build_car_object(
        trm_intact, bones, pm_s3, hidden_bones=h4,
        rot_deg={
            bon_b['index']: (tuple(bon_b['hinge_axis']), bon_b['open_deg'] * 0.72),
            d_fr['index']: (tuple(d_fr['hinge_axis']), d_fr['open_deg'] * 0.58),
        },
        damage_stage=3, crumple=1.0,
    )
    _aim_camera(*cam_l6, lens=60.0)
    l6_imgs.append(_render_to_rgb(tmp_png, 360, 250, samples=18))

    # State 5: Exported burnt-out *_WRECK.TRM shell
    _clear_vehicles()
    _build_car_object(trm_wreck, m_wreck['bones'], base_pngs, is_wreck=True)
    _aim_camera(*cam_l6, lens=60.0)
    l6_imgs.append(_render_to_rgb(tmp_png, 360, 250, samples=18))
    our_l6 = tile_grid(
        l6_imgs, 3, 2, 360, 250,
        ['1. INTACT', '2. SCRAPED', '3. DENTED+CRACKED', '4. HEAVY DMG', f'5. {m_wreck["model_name"]}'],
    )

    # --- L7: Full Livery Lineup ---
    l7_imgs: List[np.ndarray] = []
    l7_labels: List[str] = []
    for lv in m_intact['liveries']:
        lv_id = lv['id']
        use_taxi = (vid == 'wendover' and lv_id == 'hackney')
        trm_use = trm_taxi if use_taxi else trm_intact
        bones_use = m_taxi['bones'] if use_taxi else bones
        pm_lv = _livery_pngs(
            f'lv_{lv_id}',
            tuple(lv['paint']),
            tuple(lv['roof_paint']) if lv['roof_paint'] else None,
            tuple(lv['rim_paint']) if lv['rim_paint'] else None,
        )
        _clear_vehicles()
        _build_car_object(trm_use, bones_use, pm_lv, hidden_bones=_default_hidden(bool(lv['show_extra'])))
        _aim_camera(*cam_f34, lens=64.0)
        l7_imgs.append(_render_to_rgb(tmp_png, 360, 250, samples=18))
        l7_labels.append(lv['name'])
    cols_l7 = 3 if len(l7_imgs) >= 5 else 2
    rows_l7 = math.ceil(len(l7_imgs) / cols_l7)
    our_l7 = tile_grid(l7_imgs, cols_l7, rows_l7, 360, 250, l7_labels)

    # --- Composite Master 7-Row Side-by-Side Comparison Sheet ---
    art_l1 = tile_grid([
        load_image_rgb(art_dir / f'{vid}_L1_front34.png'),
        load_image_rgb(art_dir / f'{vid}_L1_rear34.png'),
    ], 2, 1, 540, 360, ['CONCEPT FRONT 3/4', 'CONCEPT REAR 3/4'])

    rows_data = [
        ('L1: HERO 3/4 VIEWS',           art_l1,                                               our_l1, 420),
        ('L2: ORTHOGRAPHICS & SCALE',    load_image_rgb(art_dir / f'{vid}_L2_ortho.png'),      our_l2, 520),
        ('L3: EXPLODED PARTS & HINGES',  load_image_rgb(art_dir / f'{vid}_L3_exploded.png'),   our_l3, 420),
        ('L4: INTERIOR VISIBILITY',      load_image_rgb(art_dir / f'{vid}_L4_interior.png'),   our_l4, 420),
        ('L5: DETAIL CLOSE-UPS',         load_image_rgb(art_dir / f'{vid}_L5_details.png'),    our_l5, 500),
        ('L6: DAMAGE & BURNT WRECK TRM', load_image_rgb(art_dir / f'{vid}_L6_damage.png'),     our_l6, 520),
        ('L7: LIVERIES & VARIANTS',      load_image_rgb(art_dir / f'{vid}_L7_liveries.png'),   our_l7, 520),
    ]

    col_w = 1120
    margin = 20
    header_h = 62
    row_hdr = 34
    total_w = margin * 3 + col_w * 2
    total_h = header_h + sum(row_hdr + rh + margin for _, _, _, rh in rows_data) + margin

    sheet = np.empty((total_h, total_w, 3), dtype=np.uint8)
    sheet[:, :] = (24, 28, 34)
    draw_rect(sheet, 0, 0, total_w, header_h, (14, 18, 24))
    title = (
        f"{m_intact['model_name']}.TRM + {m_wreck['model_name']}.TRM | "
        f"HD={m_intact['hd_tris']} TRIS ({m_intact['bone_count']} BONES) "
        f"WRECK={m_wreck['hd_tris']} TRIS | LEFT: CONCEPT VS RIGHT: TRM RENDER"
    )
    draw_text(sheet, margin, 22, title, (242, 246, 252), scale=2)

    y = header_h + 8
    for label, left_im, right_im, rh in rows_data:
        draw_rect(sheet, margin, y, total_w - margin, y + row_hdr - 2, (40, 48, 60))
        draw_text(sheet, margin + 12, y + 9, f'{label} - CONCEPT ART', (232, 238, 246), scale=2)
        draw_text(sheet, margin * 2 + col_w + 12, y + 9, f'{label} - EXPORTED TRM RENDER', (145, 224, 255), scale=2)
        y += row_hdr
        sheet[y:y + rh, margin:margin + col_w] = fit_box(left_im, col_w, rh, bg=(236, 238, 242))
        x_r = margin * 2 + col_w
        sheet[y:y + rh, x_r:x_r + col_w] = fit_box(right_im, col_w, rh, bg=(236, 238, 242))
        y += rh + margin

    return sheet


def main() -> int:
    argv = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
    pos_args: List[str] = []
    eval_dir: Optional[Path] = None
    eval_only = False
    vids = ['wendover', 'moorland90', 'aldwych_gt']
    i = 0
    while i < len(argv):
        a = argv[i]
        if a == '--eval-dir' and i + 1 < len(argv):
            eval_dir = Path(argv[i + 1]).resolve()
            i += 2
        elif a == '--eval-only':
            eval_only = True
            i += 1
        elif a == '--vehicles' and i + 1 < len(argv):
            vids = [v.strip() for v in argv[i + 1].split(',') if v.strip()]
            i += 2
        else:
            pos_args.append(a)
            i += 1

    if len(pos_args) < 3:
        raise SystemExit(
            'Usage: blender -b --factory-startup --python render_sheet.py -- '
            '<bundle> <art_root> <out_dir> [mirror_dir] [--eval-dir <dir>] [--eval-only]'
        )
    bundle_dir = Path(pos_args[0]).resolve()
    art_root = Path(pos_args[1]).resolve()
    out_dir = Path(pos_args[2]).resolve()
    mirror_dir = Path(pos_args[3]).resolve() if len(pos_args) >= 4 else None

    out_dir.mkdir(parents=True, exist_ok=True)
    if mirror_dir is not None:
        mirror_dir.mkdir(parents=True, exist_ok=True)
    tmp_dir = out_dir / '_render_tmp'
    tmp_dir.mkdir(exist_ok=True)

    manifest = json.loads((bundle_dir / 'manifest.json').read_text(encoding='utf-8'))
    _setup_scene()

    for vid in vids:
        print(f'Rendering {"eval-only" if eval_only else "L1-L7 comparison sheet"} for {vid}...')
        sheet = _render_vehicle_sheet(
            vid, manifest, bundle_dir, art_root / vid, tmp_dir,
            eval_dir=eval_dir, eval_only=eval_only,
        )
        if sheet is not None:
            out_path = out_dir / f'{vid}_compare.png'
            save_png(out_path, sheet)
            print(f'  Saved {out_path} ({sheet.shape[1]}x{sheet.shape[0]}, {out_path.stat().st_size} B)')
            if mirror_dir is not None and mirror_dir != out_dir:
                shutil.copy2(out_path, mirror_dir / out_path.name)

    shutil.rmtree(tmp_dir, ignore_errors=True)
    print('render_sheet PASS')
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
