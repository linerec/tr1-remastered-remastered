"""Pack approved vart/art PNG sheets into 512x512 DX10 BC7_UNORM 6-mip .DDS textures.

Follows docs/VEHICLES.md Section 9.3 UV quadrant & rock=0 hero-colour fallback contract:
  - 1500.DDS: shared octahedral reflection environment map (shared/veh_env.png)
  - 1501..1505.DDS: Wendover 2000 & Taxi (body, wheel, glass_lights, interior, damage)
  - 1506..1510.DDS: Moorland 90 v2       (body, wheel, glass_lights, interior, damage)
  - 1511..1515.DDS: Aldwych GT / Special (body, wheel, glass_lights, interior, damage)
  - fx_flame, fx_smoke, fx_scorch: shared VFX .DDS + RGBA .PNG sheets
"""
from __future__ import annotations

import hashlib
import os
from pathlib import Path
import shutil
import struct
import subprocess
from typing import Dict, Tuple

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

SIZE = 512
MIPS = 6
EXPECTED_BC7_BYTES = 148 + sum((SIZE >> level) ** 2 for level in range(MIPS))  # 349,588
DEFAULT_TEXCONV = Path.home() / 'tools' / 'texconv' / 'texconv.exe'

# Deterministic UV sub-rects inside tex_body (512x512, normalized [u0, v0, u1, v1]):
# Q0 (u 0..0.5, v 0..0.5): primary painted panels (hero-baked, tinted by uVehTint in rock=1)
# Q1 (u 0.5..1, v 0..0.5): secondary roof/stripe paint (tinted by uVehRoofTint in rock=1)
# Q2 (u 0..0.5, v 0.5..1): untinted grille, lower intake, engine bay, trim & metal swatches
# Q3 (u 0.5..1, v 0.5..1): untinted blank UK plates & vehicle-specific accents
BODY_UV: Dict[str, Tuple[float, float, float, float]] = {
    'paint':        (0.03, 0.03, 0.47, 0.47),
    'roof_paint':   (0.53, 0.03, 0.97, 0.47),
    'grille':       (8 / 512, 264 / 512, 144 / 512, 352 / 512),
    'lower_intake': (8 / 512, 364 / 512, 144 / 512, 408 / 512),
    'engine':       (156 / 512, 264 / 512, 248 / 512, 356 / 512),
    'trim_tex':     (156 / 512, 368 / 512, 248 / 512, 408 / 512),
    'matte_black':  (8 / 512, 420 / 512, 44 / 512, 504 / 512),
    'satin_black':  (56 / 512, 420 / 512, 92 / 512, 504 / 512),
    'dark_grey':    (104 / 512, 420 / 512, 140 / 512, 504 / 512),
    'silver_metal': (152 / 512, 420 / 512, 192 / 512, 504 / 512),
    'chrome':       (204 / 512, 420 / 512, 248 / 512, 504 / 512),
    'plate_white':  (268 / 512, 268 / 512, 500 / 512, 322 / 512),
    'plate_yellow': (268 / 512, 338 / 512, 500 / 512, 392 / 512),
    'accent_main':  (268 / 512, 408 / 512, 440 / 512, 500 / 512),
    'accent_side':  (448 / 512, 408 / 512, 504 / 512, 500 / 512),
}

WHEEL_UV: Dict[str, Tuple[float, float, float, float]] = {
    'rim':      (0.015, 0.015, 0.485, 0.485),
    'brake':    (0.515, 0.015, 0.985, 0.485),
    'tread':    (0.02, 0.52, 0.48, 0.98),
    'sidewall': (0.515, 0.515, 0.985, 0.985),
}

GLASS_LIGHTS_UV: Dict[str, Tuple[float, float, float, float]] = {
    'glass':         (0.015, 0.015, 0.485, 0.485),
    'glass_cracked': (0.515, 0.015, 0.985, 0.485),
    'headlamp':      (0.015, 0.515, 0.485, 0.985),
    'taillamp':      (0.515, 0.515, 0.985, 0.985),
}

INTERIOR_UV: Dict[str, Tuple[float, float, float, float]] = {
    'seat':    (0.02, 0.02, 0.48, 0.48),
    'gauges':  (0.52, 0.08, 0.98, 0.44),
    'dash':    (0.02, 0.52, 0.48, 0.98),
    'carpet':  (0.52, 0.52, 0.72, 0.98),
    'leather': (0.76, 0.52, 0.98, 0.98),
}

DAMAGE_UV: Dict[str, Tuple[float, float, float, float]] = {
    'scratched': (0.02, 0.02, 0.48, 0.48),
    'dented':    (0.52, 0.02, 0.98, 0.48),
    'charred':   (0.02, 0.52, 0.48, 0.98),
    'rusted':    (0.52, 0.52, 0.98, 0.98),
}


def find_texconv(explicit: str | Path | None = None) -> Path:
    for cand in (explicit, os.environ.get('TEXCONV'), DEFAULT_TEXCONV, Path.home() / 'tools/texconv/texconv.exe'):
        if cand:
            p = Path(cand)
            if p.is_file():
                return p
    found = shutil.which('texconv')
    if found:
        return Path(found)
    raise FileNotFoundError('texconv.exe not found')


def verify_bc7_dds(path: Path) -> bytes:
    """Verify exact 512x512 DX10 BC7_UNORM 6-mip (349,588 bytes) DDS header and length."""
    data = path.read_bytes()
    if (
        len(data) != EXPECTED_BC7_BYTES
        or data[:4] != b'DDS '
        or data[84:88] != b'DX10'
        or struct.unpack_from('<II', data, 12) != (SIZE, SIZE)
        or struct.unpack_from('<I', data, 28)[0] != MIPS
        or struct.unpack_from('<IIII', data, 128) != (98, 3, 0, 1)
    ):
        raise ValueError(
            f'{path.name}: invalid BC7 DDS (len={len(data)}, expected={EXPECTED_BC7_BYTES})'
        )
    return data


def _convert_png_to_bc7(
    png_path: Path,
    dds_dir: Path,
    texconv: Path,
    work_tmp: Path,
) -> Path:
    dds_dir.mkdir(parents=True, exist_ok=True)
    work_tmp.mkdir(parents=True, exist_ok=True)
    env = os.environ.copy()
    env['TEMP'] = str(work_tmp)
    env['TMP'] = str(work_tmp)
    cmd = [
        str(texconv),
        '-nologo',
        '-y',
        '-f', 'BC7_UNORM',
        '-m', str(MIPS),
        '-o', str(dds_dir),
        str(png_path),
    ]
    subprocess.run(cmd, check=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE, env=env)
    # texconv writes uppercase/lowercase .DDS matching stem.
    out_dds = dds_dir / f'{png_path.stem}.DDS'
    if not out_dds.is_file():
        alt = dds_dir / f'{png_path.stem}.dds'
        if alt.is_file():
            alt.rename(out_dds)
    verify_bc7_dds(out_dds)
    return out_dds


def _paste_padded(dst: np.ndarray, patch: np.ndarray, x0: int, y0: int, x1: int, y1: int, pad: int = 3) -> None:
    """Resize patch into [y0:y1, x0:x1] and extrude border pixels by `pad` to prevent BC7 mip bleed."""
    w, h = x1 - x0, y1 - y0
    im = Image.fromarray(patch).resize((w, h), Image.LANCZOS)
    arr = np.asarray(im, dtype=np.uint8)
    dst[y0:y1, x0:x1, :arr.shape[2]] = arr
    if arr.shape[2] == 3:
        dst[y0:y1, x0:x1, 3] = 255
    H, W = dst.shape[:2]
    for k in range(1, pad + 1):
        if y0 - k >= 0:
            dst[y0 - k, x0:x1] = dst[y0, x0:x1]
        if y1 - 1 + k < H:
            dst[y1 - 1 + k, x0:x1] = dst[y1 - 1, x0:x1]
    for k in range(1, pad + 1):
        ya, yb = max(0, y0 - pad), min(H, y1 + pad)
        if x0 - k >= 0:
            dst[ya:yb, x0 - k] = dst[ya:yb, x0]
        if x1 - 1 + k < W:
            dst[ya:yb, x1 - 1 + k] = dst[ya:yb, x1 - 1]


def _paint_quadrant(
    hero_rgb: Tuple[int, int, int],
    reflect_alpha: float,
    seed: int,
    flake_strength: float = 0.035,
) -> np.ndarray:
    """Generate a 256x256 smooth metallic paint quadrant with subtle micro-flake & vertical AO ramp.

    Top (v -> 0.03) = bright clear-coat (ao = 1.0); bottom (v -> 0.47) = deep crevice shade (ao = 0.0).
    Uniform neutral hue so Shader 14 + uVehTint/uVehRoofTint tint cleanly to any livery.
    """
    rng = np.random.default_rng(seed)
    h, w = 256, 256
    v = np.linspace(0.0, 1.0, h, dtype=np.float32)[:, None]
    # Keep flat margin on top/bottom 8 px for clean mip clamping.
    ao = np.clip(1.0 - (v - 0.03) / 0.94, 0.0, 1.0)
    shade = 0.70 + 0.38 * (ao ** 0.85)  # 1.08 at sunlit top -> 0.70 in deep wheel/sill crevice
    # Subtle fine metallic flake + soft rolling clear-coat micro-variation.
    fine = (rng.random((h, w)).astype(np.float32) - 0.5) * 2.0 * flake_strength
    sparkle = (rng.random((h, w)).astype(np.float32) ** 8) * flake_strength * 2.2
    mod = np.clip(shade + fine + sparkle, 0.20, 1.15)
    base = np.array(hero_rgb, dtype=np.float32)[None, None, :]
    rgb = np.clip(base * mod[:, :, None], 0, 255).astype(np.uint8)
    # Alpha = Shader 14 Fresnel mirror share (drops in deep occluded crevices).
    alpha = np.clip(255.0 * reflect_alpha * (0.20 + 0.80 * ao), 12, 230).astype(np.uint8)
    out = np.empty((h, w, 4), dtype=np.uint8)
    out[:, :, :3] = rgb
    out[:, :, 3] = alpha
    return out


def _swatch_block(
    rgb: Tuple[int, int, int],
    alpha_val: int,
    seed: int,
    grain: float = 4.0,
) -> np.ndarray:
    """Create a 96x48 vertical AO-graded untinted material swatch (rubber, satin steel, chrome)."""
    rng = np.random.default_rng(seed)
    h, w = 92, 44
    v = np.linspace(0.0, 1.0, h, dtype=np.float32)[:, None]
    ao = np.clip(1.0 - (v - 0.04) / 0.92, 0.0, 1.0)
    shade = 0.42 + 0.62 * ao
    noise = (rng.random((h, w)).astype(np.float32) - 0.5) * 2.0 * grain
    base = np.array(rgb, dtype=np.float32)[None, None, :]
    out = np.empty((h, w, 4), dtype=np.uint8)
    out[:, :, :3] = np.clip(base * shade[:, :, None] + noise[:, :, None], 0, 255).astype(np.uint8)
    out[:, :, 3] = int(alpha_val)
    return out


def _draw_taxi_sign_panel() -> Tuple[np.ndarray, np.ndarray]:
    """Draw clean unbranded glowing amber TAXI roof sign face + amber side swatch."""
    w, h = 172, 92
    # Warm glowing amber translucent housing gradient (brighter inside from bulb).
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    nx = (xx - w * 0.5) / (w * 0.5)
    ny = (yy - h * 0.5) / (h * 0.5)
    glow = np.exp(-(nx * nx * 0.65 + ny * ny * 0.9))
    base = np.array([224.0, 148.0, 26.0])
    hot = np.array([255.0, 214.0, 88.0])
    rgb = np.clip(base[None, None, :] * (1 - glow[:, :, None] * 0.7) + hot[None, None, :] * (glow[:, :, None] * 0.7), 0, 255)
    im = Image.fromarray(rgb.astype(np.uint8), 'RGB')
    draw = ImageDraw.Draw(im)
    # Subtle dark bevel border at bottom gasket.
    draw.rectangle([0, h - 7, w - 1, h - 1], fill=(24, 24, 26))
    draw.rectangle([0, 0, w - 1, 3], fill=(185, 118, 22))
    # Crisp geometric vector 'TAXI' lettering (zero external font dependencies).
    ink = (18, 18, 20)
    y0, y1 = 18, 70
    ym = (y0 + y1) // 2
    t = 9  # stroke thickness
    # T (x = 18..50)
    draw.rectangle([18, y0, 50, y0 + t], fill=ink)
    draw.rectangle([30, y0, 39, y1], fill=ink)
    # A (x = 56..90)
    draw.polygon([(56, y1), (70, y0), (77, y0), (91, y1), (81, y1), (73.5, y0 + 14), (66, y1)], fill=ink)
    draw.rectangle([63, ym + 4, 84, ym + 12], fill=ink)
    # X (x = 97..131)
    draw.polygon([(97, y0), (107, y0), (131, y1), (121, y1)], fill=ink)
    draw.polygon([(121, y0), (131, y0), (107, y1), (97, y1)], fill=ink)
    # I (x = 140..151)
    draw.rectangle([140, y0, 151, y1], fill=ink)
    face = np.zeros((h, w, 4), dtype=np.uint8)
    face[:, :, :3] = np.asarray(im, dtype=np.uint8)
    face[:, :, 3] = 160
    # Amber side/top housing strip.
    side = np.zeros((92, 56, 4), dtype=np.uint8)
    side[:, :, :3] = np.array([236, 166, 36], dtype=np.uint8)
    side[84:, :, :3] = np.array([24, 24, 26], dtype=np.uint8)
    side[:, :, 3] = 160
    return face, side


def build_tex_body(vehicle_id: str, src_png: Path, hero_rgb: Tuple[int, int, int], roof_rgb: Tuple[int, int, int]) -> Image.Image:
    """Assemble 512x512 RGBA tex_body conforming strictly to Section 9.3's UV quadrant contract."""
    src = np.asarray(Image.open(src_png).convert('RGB'), dtype=np.uint8)
    H, W = src.shape[:2]
    assert H == W == 1024, (src_png, src.shape)

    out = np.zeros((SIZE, SIZE, 4), dtype=np.uint8)
    out[:, :, :3] = 28
    out[:, :, 3] = 255

    # Q0 (0..256, 0..256): Hero-baked primary paint (Shader 14 clear-coat + vertical BVH AO ramp).
    refl = {'wendover': 0.46, 'moorland90': 0.34, 'aldwych_gt': 0.52}[vehicle_id]
    flake = {'wendover': 0.032, 'moorland90': 0.022, 'aldwych_gt': 0.040}[vehicle_id]
    seed = {'wendover': 101, 'moorland90': 202, 'aldwych_gt': 303}[vehicle_id]
    out[0:256, 0:256] = _paint_quadrant(hero_rgb, refl, seed, flake)

    # Q1 (256..512, 0..256): Secondary roof/stripe paint (tinted by uVehRoofTint).
    roof_refl = 0.34 if vehicle_id == 'moorland90' else 0.46
    out[0:256, 256:512] = _paint_quadrant(roof_rgb, roof_refl, seed + 17, flake * 0.8)

    # Q2 (0..256, 256..512): Untinted grilles, lower intake, engine bay, trim & metal swatches.
    if vehicle_id == 'wendover':
        grille_crop = src[115:255, 520:1012]      # 4-slat dark grille with chrome surround
        intake_crop = src[340:465, 525:1005]      # lower intake mesh
        engine_crop = src[820:1020, 20:500]       # under-bonnet inline-4 engine bay
        trim_crop = src[515:645, 35:495]          # matte black rubber rub-strip
        plate_w = src[540:655, 535:995]
        plate_y = src[675:795, 535:995]
        accent_a, accent_b = _draw_taxi_sign_panel()
    elif vehicle_id == 'moorland90':
        grille_crop = src[245:372, 628:905]       # 3-slat matte-black front grille centre
        intake_crop = src[372:492, 635:895]       # lower radiator vent mesh
        engine_crop = src[775:1015, 18:430]       # under-bonnet diesel engine bay
        trim_crop = src[525:635, 35:370]          # matte-black wheel-arch flare texture
        plate_w = src[520:605, 570:962]
        plate_y = src[615:700, 570:962]
        accent_a = src[860:1010, 520:1010]        # brushed silver ribbed skid-plate bash guard
        accent_b = src[715:845, 520:1010]         # stone-grey contrast swatch
    else:  # aldwych_gt
        grille_crop = src[10:250, 525:1010]       # black honeycomb intercooler grille
        intake_crop = src[270:380, 625:905]       # intercooler core fins
        engine_crop = src[855:1015, 255:505]      # twin-turbo engine plumbing & intercoolers
        trim_crop = src[515:635, 10:495]          # carbon-weave rear diffuser
        plate_w = src[522:626, 522:1012]
        plate_y = src[642:752, 522:1012]
        accent_a = src[778:912, 945:1018]         # dark carbon fibre weave
        accent_b = src[778:1010, 520:920]         # green & gold stripe accent

    _paste_padded(out, grille_crop, 8, 264, 144, 352, pad=3)
    _paste_padded(out, intake_crop, 8, 364, 144, 408, pad=3)
    _paste_padded(out, engine_crop, 156, 264, 248, 356, pad=3)
    _paste_padded(out, trim_crop, 156, 368, 248, 408, pad=3)

    # Untinted AO-graded swatches along bottom of Q2.
    _paste_padded(out, _swatch_block((30, 32, 35), 255, seed + 1, grain=3.5), 8, 420, 44, 504, pad=2)
    _paste_padded(out, _swatch_block((44, 47, 52), 255, seed + 2, grain=3.0), 56, 420, 92, 504, pad=2)
    _paste_padded(out, _swatch_block((74, 78, 84), 255, seed + 3, grain=3.5), 104, 420, 140, 504, pad=2)
    _paste_padded(out, _swatch_block((178, 182, 186), 175, seed + 4, grain=4.0), 152, 420, 192, 504, pad=2)
    _paste_padded(out, _swatch_block((214, 218, 224), 228, seed + 5, grain=1.5), 204, 420, 248, 504, pad=2)

    # Q3 (256..512, 256..512): Blank UK plates & accents.
    _paste_padded(out, plate_w, 268, 268, 500, 322, pad=3)
    _paste_padded(out, plate_y, 268, 338, 500, 392, pad=3)
    _paste_padded(out, accent_a, 268, 408, 440, 500, pad=3)
    _paste_padded(out, accent_b, 448, 408, 504, 500, pad=3)

    return Image.fromarray(out, 'RGBA')


def _pad_white_bg_quadrant(quad: np.ndarray, fill_rgb: Tuple[int, int, int], white_thresh: int = 232) -> np.ndarray:
    """Replace bright neutral white studio backdrop around circular wheels/discs to prevent white mip halos."""
    q = quad.copy()
    lum = q.mean(axis=2)
    sat = q.max(axis=2) - q.min(axis=2)
    h, w = q.shape[:2]
    yy, xx = np.mgrid[0:h, 0:w]
    r = np.hypot((xx - w * 0.5) / (w * 0.5), (yy - h * 0.5) / (h * 0.5))
    # Only flood/mask neutral near-white pixels outside central hub or near outer corners.
    bg = (lum > white_thresh) & (sat < 14) & ((r > 0.90) | (r < 0.0))
    # Also flood-fill from outer corners to catch white backdrop cleanly without hitting bright spokes.
    from collections import deque
    visited = np.zeros((h, w), dtype=bool)
    dq = deque()
    for sx, sy in ((0, 0), (w - 1, 0), (0, h - 1), (w - 1, h - 1), (w // 2, 0), (w // 2, h - 1)):
        if lum[sy, sx] > white_thresh - 10 and sat[sy, sx] < 18:
            visited[sy, sx] = True
            dq.append((sy, sx))
    while dq:
        cy, cx = dq.popleft()
        for ny, nx in ((cy - 1, cx), (cy + 1, cx), (cy, cx - 1), (cy, cx + 1)):
            if 0 <= ny < h and 0 <= nx < w and not visited[ny, nx]:
                if lum[ny, nx] > white_thresh - 18 and sat[ny, nx] < 20:
                    visited[ny, nx] = True
                    dq.append((ny, nx))
    bg |= visited
    # Soft 1-px erosion/dilation halo cleanup
    q[bg] = np.array(fill_rgb, dtype=np.uint8)
    return q


def build_tex_wheel(vehicle_id: str, src_png: Path) -> Image.Image:
    """Pack 512x512 RGBA tex_wheel with dark mip-safe corner padding and metallic rim alpha."""
    im = Image.open(src_png).convert('RGB').resize((SIZE, SIZE), Image.LANCZOS)
    rgb = np.asarray(im, dtype=np.uint8).copy()

    # Replace studio white background around circular rim (Q0), brake disc (Q1), and tyre sidewall (Q3).
    rim_fill = (68, 72, 76) if vehicle_id == 'moorland90' else (112, 116, 122)
    rgb[0:256, 0:256] = _pad_white_bg_quadrant(rgb[0:256, 0:256], rim_fill, white_thresh=228)
    rgb[0:256, 256:512] = _pad_white_bg_quadrant(rgb[0:256, 256:512], (52, 54, 58), white_thresh=224)
    # Tyre sidewall has white outside AND white inside hole (wide on low-profile GT tyres!).
    sw = _pad_white_bg_quadrant(rgb[256:512, 256:512], (30, 32, 35), white_thresh=195)
    # Replace ALL neutral studio-white background pixels inside Q3 sidewall ring with dark rubber.
    sw_lum = sw.mean(axis=2)
    sw_sat = sw.max(axis=2) - sw.min(axis=2)
    sw[(sw_lum > 135) & (sw_sat < 26)] = (30, 32, 35)
    rgb[256:512, 256:512] = sw

    alpha = np.full((SIZE, SIZE), 255, dtype=np.uint8)
    # Q0 rim face uses Shader 3 metallic reflection -> alpha ~0.68 (174).
    alpha[0:256, 0:256] = 152 if vehicle_id == 'moorland90' else 178
    # Q1 brake disc -> subtle metallic alpha.
    alpha[0:256, 256:512] = 135
    out = np.dstack([rgb, alpha])
    return Image.fromarray(out, 'RGBA')


def build_tex_glass_lights(vehicle_id: str, src_png: Path) -> Image.Image:
    """Pack 512x512 RGBA tex_glass_lights with real alpha transparency on Q0/Q1 glass."""
    im = Image.open(src_png).convert('RGB').resize((SIZE, SIZE), Image.LANCZOS)
    rgb = np.asarray(im, dtype=np.uint8).copy()
    alpha = np.full((SIZE, SIZE), 255, dtype=np.uint8)

    # Q0 (0..256, 0..256): Dark smoky automotive tinted glass (alpha ~0.31 clear pane, 0.94 black frit border).
    # Dark base RGB (24..36) ensures shallow-raked fastback glass reads rich dark smoked (never milky white!).
    q0 = rgb[0:256, 0:256].astype(np.float32)
    lum0 = q0.mean(axis=2)
    frit_mask = np.clip((115.0 - lum0) / 55.0, 0.0, 1.0)
    a0 = 80.0 * (1.0 - frit_mask) + 242.0 * frit_mask  # 0.31 clear smoked -> 0.95 frit
    dark_tint = np.array([34.0, 44.0, 48.0], dtype=np.float32)[None, None, :]
    q0_clear = dark_tint * (0.78 + 0.22 * np.clip(lum0[:, :, None] / 200.0, 0.4, 1.1))
    q0_adj = q0 * frit_mask[:, :, None] + q0_clear * (1.0 - frit_mask[:, :, None])
    rgb[0:256, 0:256] = np.clip(q0_adj, 0, 255).astype(np.uint8)
    alpha[0:256, 0:256] = np.clip(a0, 74, 246).astype(np.uint8)

    # Q1 (256..512, 0..256): High-contrast spiderweb cracked windscreen (clear ~0.36, bright icy fractures ~0.92).
    q1 = rgb[0:256, 256:512].astype(np.float32)
    lum1 = q1.mean(axis=2)
    frit1 = np.clip((85.0 - lum1) / 45.0, 0.0, 1.0)
    blur1 = np.asarray(
        Image.fromarray(rgb[0:256, 256:512]).convert('L').filter(ImageFilter.GaussianBlur(radius=4.0)),
        dtype=np.float32,
    )
    crack_hi = np.clip((lum1 - blur1 - 4.0) / 22.0, 0.0, 1.0)
    crack_bright = np.clip((lum1 - 184.0) / 34.0, 0.0, 1.0)
    # Reinforce with crisp procedural radial impact spiderweb over passenger-center windscreen
    web_im = Image.new('L', (256, 256), 0)
    wdraw = ImageDraw.Draw(web_im)
    cx, cy = 148, 128
    import math as _m
    for k in range(18):
        ang = k * _m.tau / 18.0 + (0.14 if k % 2 else -0.08)
        r_end = 112 if k % 3 == 0 else 86
        pts = [(cx, cy)]
        for step in (0.28, 0.58, 0.82, 1.0):
            ang_j = ang + 0.10 * _m.sin(k * 2.7 + step * 5.0)
            pts.append((cx + r_end * step * _m.cos(ang_j), cy + r_end * step * _m.sin(ang_j)))
        wdraw.line(pts, fill=245, width=2 if k % 3 == 0 else 1)
    for ring_r in (16, 34, 56, 80):
        rpts = []
        for k in range(19):
            ang = k * _m.tau / 18.0
            rr = ring_r * (0.90 + 0.18 * _m.sin(k * 1.9 + ring_r))
            rpts.append((cx + rr * _m.cos(ang), cy + rr * _m.sin(ang)))
        wdraw.line(rpts, fill=220, width=1)
    wdraw.ellipse((cx - 10, cy - 10, cx + 10, cy + 10), fill=255)
    web_arr = np.asarray(web_im, dtype=np.float32) / 255.0

    crack_mask = np.clip(np.maximum(np.maximum(crack_hi, crack_bright), web_arr) * (1.0 - frit1), 0.0, 1.0)
    # Tint glass cool-dark behind bright frosty-white cracks so fracture pattern reads unmistakably!
    q1_glass = q1 * 0.45 + np.array([92.0, 108.0, 118.0])[None, None, :] * 0.55
    q1_out = q1_glass * (1.0 - crack_mask[:, :, None]) + np.array([242.0, 246.0, 252.0])[None, None, :] * crack_mask[:, :, None]
    q1_out = q1_out * (1.0 - frit1[:, :, None]) + q1 * frit1[:, :, None]
    rgb[0:256, 256:512] = np.clip(q1_out, 0, 255).astype(np.uint8)
    a1 = 92.0 + 150.0 * crack_mask
    a1 = a1 * (1.0 - frit1) + 244.0 * frit1
    alpha[0:256, 256:512] = np.clip(a1, 88, 248).astype(np.uint8)

    # Q2 (0..256, 256..512): Headlamp lens.
    # On Aldwych GT, Q2 serves as the crystal-clear curved polycarbonate cover over real 3D recessed twin-projector
    # lamps (clear low-alpha center + crisp thin dark gasket perimeter!).
    if vehicle_id == 'aldwych_gt':
        yy, xx = np.mgrid[0:256, 0:256].astype(np.float32)
        ru = (xx - 127.5) / 118.0
        rv = (yy - 127.5) / 118.0
        rad = np.hypot(ru, rv)
        rim = np.clip((rad - 0.85) / 0.12, 0.0, 1.0)
        # Crystal-clear glossy glass cover (alpha 32 in center -> 244 black rubber teardrop bezel at edge!)
        cover_rgb = np.array([204.0, 212.0, 220.0], dtype=np.float32)[None, None, :] * (1.0 - rim[:, :, None]) + \
                    np.array([18.0, 20.0, 24.0], dtype=np.float32)[None, None, :] * rim[:, :, None]
        rgb[256:512, 0:256] = np.clip(cover_rgb, 0, 255).astype(np.uint8)
        alpha[256:512, 0:256] = np.clip(32.0 * (1.0 - rim) + 244.0 * rim, 30, 246).astype(np.uint8)
    else:
        alpha[256:512, 0:256] = 152  # Shader 14 glass lens sheen

    # Q3 (256..512, 256..512): Tail lamp cluster.
    alpha[256:512, 256:512] = 128

    return Image.fromarray(np.dstack([rgb, alpha]), 'RGBA')


def build_tex_passthrough(src_png: Path, alpha_val: int = 255) -> Image.Image:
    im = Image.open(src_png).convert('RGB').resize((SIZE, SIZE), Image.LANCZOS)
    rgb = np.asarray(im, dtype=np.uint8)
    alpha = np.full((SIZE, SIZE), alpha_val, dtype=np.uint8)
    return Image.fromarray(np.dstack([rgb, alpha]), 'RGBA')


def build_fx_flame(src_png: Path) -> Image.Image:
    im = Image.open(src_png).convert('RGB').resize((SIZE, SIZE), Image.LANCZOS)
    rgb = np.asarray(im, dtype=np.uint8)
    mx = rgb.max(axis=2).astype(np.float32)
    alpha = np.clip((mx - 4.0) / 220.0 * 255.0, 0, 255).astype(np.uint8)
    return Image.fromarray(np.dstack([rgb, alpha]), 'RGBA')


def build_fx_smoke(src_png: Path) -> Image.Image:
    """Convert 2x2 charcoal-backdrop smoke sheet into clean soft-alpha RGBA sprites."""
    im = Image.open(src_png).convert('RGB').resize((SIZE, SIZE), Image.LANCZOS)
    rgb = np.asarray(im, dtype=np.float32)
    alpha = np.zeros((SIZE, SIZE), dtype=np.float32)
    for qy in (0, 256):
        for qx in (0, 256):
            q = rgb[qy:qy + 256, qx:qx + 256]
            # Sample uniform charcoal border around quadrant perimeter.
            border = np.concatenate([q[0, :], q[-1, :], q[:, 0], q[:, -1]], axis=0)
            bg = np.median(border, axis=0)
            diff = np.linalg.norm(q - bg[None, None, :], axis=2)
            # Radial window ensures zero clipped hard edges at quadrant boundaries.
            yy, xx = np.mgrid[0:256, 0:256].astype(np.float32)
            r = np.maximum(np.abs(xx - 127.5), np.abs(yy - 127.5)) / 127.5
            win = np.clip((0.97 - r) / 0.14, 0.0, 1.0)
            # Q2 (dense black oil smoke) is darker than bg, others are brighter -> diff catches all 4!
            scale = 34.0 if (qy == 256 and qx == 0) else 46.0
            a = np.clip((diff - 4.5) / scale, 0.0, 1.0) ** 0.85 * win
            alpha[qy:qy + 256, qx:qx + 256] = a
    out = np.dstack([np.clip(rgb, 0, 255).astype(np.uint8), np.clip(alpha * 255.0, 0, 255).astype(np.uint8)])
    return Image.fromarray(out, 'RGBA')


def pack_all_textures(
    art_root: Path,
    out_bundle: Path,
    texconv: Path | None = None,
) -> Dict[str, Dict[str, object]]:
    """Build all 16 vehicle DDS (1500..1515.DDS) + 3 shared VFX DDS/PNG sheets."""
    from rig_manifest import ALDWYCH_GT, ENV_DDS_ID, MOORLAND90, WENDOVER_SALOON

    exe = find_texconv(texconv)
    tex_dir = out_bundle / 'TEX'
    png_dir = out_bundle / 'PNG'
    vfx_dir = out_bundle / 'VFX'
    tmp_dir = out_bundle / '_tmp_tex'
    for d in (tex_dir, png_dir, vfx_dir, tmp_dir):
        d.mkdir(parents=True, exist_ok=True)

    records: Dict[str, Dict[str, object]] = {}

    def emit(key: str, stem: str, img: Image.Image, target_dds_dir: Path, keep_png_dir: Path) -> None:
        png_path = keep_png_dir / f'{stem}.png'
        img.save(png_path, format='PNG')
        dds_path = _convert_png_to_bc7(png_path, target_dds_dir, exe, tmp_dir)
        data = dds_path.read_bytes()
        records[key] = {
            'dds': str(dds_path.relative_to(out_bundle)).replace('\\', '/'),
            'png': str(png_path.relative_to(out_bundle)).replace('\\', '/'),
            'bytes': len(data),
            'sha256': hashlib.sha256(data).hexdigest(),
        }

    # 1. Shared octahedral reflection map: 1500.DDS
    env_img = build_tex_passthrough(art_root / 'shared' / 'veh_env.png', alpha_val=255)
    emit(str(ENV_DDS_ID), str(ENV_DDS_ID), env_img, tex_dir, png_dir)

    # 2. Vehicle textures (1501..1515.DDS)
    # Slightly lifted hero colours so Shader 14 clear-coat matches L1 luminance in-engine and in Blender.
    hero_calib = {
        'wendover':   ((46, 60, 84), (222, 212, 178)),
        'moorland90': ((124, 154, 114), (124, 154, 114)),
        'aldwych_gt': ((36, 52, 86), (36, 52, 86)),
    }
    for spec in (WENDOVER_SALOON, MOORLAND90, ALDWYCH_GT):
        vid = spec.id
        vdir = art_root / vid
        h_body, h_roof = hero_calib[vid]
        tids = spec.tex_ids
        emit(str(tids['body']), str(tids['body']),
             build_tex_body(vid, vdir / f'{vid}_tex_body.png', h_body, h_roof), tex_dir, png_dir)
        emit(str(tids['wheel']), str(tids['wheel']),
             build_tex_wheel(vid, vdir / f'{vid}_tex_wheel.png'), tex_dir, png_dir)
        emit(str(tids['glass_lights']), str(tids['glass_lights']),
             build_tex_glass_lights(vid, vdir / f'{vid}_tex_glass_lights.png'), tex_dir, png_dir)
        emit(str(tids['interior']), str(tids['interior']),
             build_tex_passthrough(vdir / f'{vid}_tex_interior.png', 255), tex_dir, png_dir)
        emit(str(tids['damage']), str(tids['damage']),
             build_tex_passthrough(vdir / f'{vid}_tex_damage.png', 255), tex_dir, png_dir)

    # 3. Shared VFX textures (fx_flame, fx_smoke, fx_scorch) -> both DDS & PNG
    emit('fx_flame', 'fx_flame', build_fx_flame(art_root / 'shared' / 'fx_flame.png'), vfx_dir, vfx_dir)
    emit('fx_smoke', 'fx_smoke', build_fx_smoke(art_root / 'shared' / 'fx_smoke.png'), vfx_dir, vfx_dir)
    emit('fx_scorch', 'fx_scorch', build_tex_passthrough(art_root / 'shared' / 'fx_scorch.png', 255), vfx_dir, vfx_dir)

    shutil.rmtree(tmp_dir, ignore_errors=True)
    return records


if __name__ == '__main__':
    import sys
    if len(sys.argv) < 3:
        raise SystemExit('Usage: textures.py <art_root> <out_dir> [texconv_exe]')
    art = Path(sys.argv[1])
    out = Path(sys.argv[2])
    tc = Path(sys.argv[3]) if len(sys.argv) > 3 else DEFAULT_TEXCONV
    recs = pack_all_textures(art, out, texconv=tc)
    print(f'textures PASS: {len(recs)} BC7 DDS files ({EXPECTED_BC7_BYTES} B each)')
