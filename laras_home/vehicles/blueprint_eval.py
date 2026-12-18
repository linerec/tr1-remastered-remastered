"""Orthographic silhouette IoU evaluator & L1 body-colour verifier against vart/art blueprints.

Extracts pixel-accurate binary silhouette masks from {wendover,moorland90,aldwych_gt}_L2_ortho.png
(excluding pale gridlines, ground baselines, and dimension arrows/text while preserving mirrors,
roof racks, and spare wheels), extracts smooth 1D envelope curves for Blender hull sculpting,
and computes objective orthographic IoU (target >= 0.90 per view) and L1 painted body RGB deltas.
"""
from __future__ import annotations

from collections import deque
import json
from pathlib import Path
from typing import Dict, List, Optional, Tuple

import numpy as np
from PIL import Image


# Exact (x0, y0, x1, y1) view ROIs and ground-baseline y cutoffs on 1152x864 L2_ortho.png sheets.
# Normalized by image size so it also scales cleanly if resolution changes.
VIEW_ROIS: Dict[str, Dict[str, Tuple[Tuple[float, float, float, float], Optional[float]]]] = {
    'wendover': {
        'top':   ((248 / 1152, 86 / 864, 904 / 1152, 336 / 864), None),
        'side':  ((248 / 1152, 336 / 864, 904 / 1152, 545 / 864), 539 / 864),
        'front': ((195 / 1152, 584 / 864, 488 / 1152, 795 / 864), 790 / 864),
        'rear':  ((665 / 1152, 584 / 864, 954 / 1152, 795 / 864), 790 / 864),
    },
    'moorland90': {
        'front': ((175 / 1152, 74 / 864, 446 / 1152, 368 / 864), 363 / 864),
        'rear':  ((708 / 1152, 70 / 864, 982 / 1152, 368 / 864), 363 / 864),
        'side':  ((74 / 1152, 466 / 864, 560 / 1152, 732 / 864), 727 / 864),
        'top':   ((604 / 1152, 498 / 864, 1076 / 1152, 742 / 864), None),
    },
    'aldwych_gt': {
        'top':   ((188 / 1152, 52 / 864, 412 / 1152, 468 / 864), None),
        'side':  ((566 / 1152, 200 / 864, 1074 / 1152, 360 / 864), 354 / 864),
        'front': ((128 / 1152, 516 / 864, 466 / 1152, 734 / 864), 728 / 864),
        'rear':  ((654 / 1152, 516 / 864, 994 / 1152, 734 / 864), 728 / 864),
    },
}


def _dilate(mask: np.ndarray, r: int = 1) -> np.ndarray:
    h, w = mask.shape
    out = mask.copy()
    for dy in range(-r, r + 1):
        for dx in range(-r, r + 1):
            if dx == 0 and dy == 0:
                continue
            y0s, y1s = max(0, -dy), min(h, h - dy)
            x0s, x1s = max(0, -dx), min(w, w - dx)
            out[y0s + dy:y1s + dy, x0s + dx:x1s + dx] |= mask[y0s:y1s, x0s:x1s]
    return out


def _erode(mask: np.ndarray, r: int = 1) -> np.ndarray:
    return ~_dilate(~mask, r)


def _flood_outside(barrier: np.ndarray) -> np.ndarray:
    h, w = barrier.shape
    vis = np.zeros((h, w), dtype=bool)
    dq: deque = deque()
    for x in range(w):
        for y in (0, h - 1):
            if not barrier[y, x] and not vis[y, x]:
                vis[y, x] = True
                dq.append((y, x))
    for y in range(h):
        for x in (0, w - 1):
            if not barrier[y, x] and not vis[y, x]:
                vis[y, x] = True
                dq.append((y, x))
    while dq:
        y, x = dq.popleft()
        if y > 0 and not vis[y - 1, x] and not barrier[y - 1, x]:
            vis[y - 1, x] = True
            dq.append((y - 1, x))
        if y + 1 < h and not vis[y + 1, x] and not barrier[y + 1, x]:
            vis[y + 1, x] = True
            dq.append((y + 1, x))
        if x > 0 and not vis[y, x - 1] and not barrier[y, x - 1]:
            vis[y, x - 1] = True
            dq.append((y, x - 1))
        if x + 1 < w and not vis[y, x + 1] and not barrier[y, x + 1]:
            vis[y, x + 1] = True
            dq.append((y, x + 1))
    return vis


def _largest_cc(mask: np.ndarray) -> np.ndarray:
    h, w = mask.shape
    vis = np.zeros((h, w), dtype=bool)
    best: List[Tuple[int, int]] = []
    for y in range(h):
        for x in np.flatnonzero(mask[y] & ~vis[y]):
            if vis[y, x]:
                continue
            comp: List[Tuple[int, int]] = []
            dq = deque([(y, int(x))])
            vis[y, x] = True
            while dq:
                cy, cx = dq.popleft()
                comp.append((cy, cx))
                for ny, nx in ((cy - 1, cx), (cy + 1, cx), (cy, cx - 1), (cy, cx + 1)):
                    if 0 <= ny < h and 0 <= nx < w and mask[ny, nx] and not vis[ny, nx]:
                        vis[ny, nx] = True
                        dq.append((ny, nx))
            if len(comp) > len(best):
                best = comp
    out = np.zeros((h, w), dtype=bool)
    if best:
        ys, xs = zip(*best)
        out[ys, xs] = True
    return out


def _strip_thin_lines(fg: np.ndarray, min_run: int = 18) -> np.ndarray:
    """Strip isolated 1-2px drafting/dimension lines that span empty air."""
    h, w = fg.shape
    out = fg.copy()
    for y in range(2, h - 2):
        thin_h = fg[y] & (~fg[y - 2]) & (~fg[y + 2])
        xs = np.flatnonzero(thin_h)
        if len(xs) >= min_run:
            splits = np.where(np.diff(xs) > 2)[0] + 1
            for run in np.split(xs, splits):
                if len(run) >= min_run:
                    out[y - 1:y + 2, run[0]:run[-1] + 1] &= (~thin_h[run[0]:run[-1] + 1])[None, :]
                    out[y, run[0]:run[-1] + 1] = False
    for x in range(2, w - 2):
        thin_v = out[:, x] & (~out[:, x - 2]) & (~out[:, x + 2])
        ys = np.flatnonzero(thin_v)
        if len(ys) >= min_run:
            splits = np.where(np.diff(ys) > 2)[0] + 1
            for run in np.split(ys, splits):
                if len(run) >= min_run:
                    out[run[0]:run[-1] + 1, x] = False
    return out


def extract_view_mask(
    img_rgb: np.ndarray,
    vid: str,
    view: str,
) -> Tuple[np.ndarray, Tuple[int, int, int, int]]:
    """Return tight binary silhouette mask (normalized to horizontal nose-right for top/side) and ROI box."""
    H, W = img_rgb.shape[:2]
    (fx0, fy0, fx1, fy1), fgy = VIEW_ROIS[vid][view]
    x0, y0, x1, y1 = int(round(fx0 * W)), int(round(fy0 * H)), int(round(fx1 * W)), int(round(fy1 * H))
    roi = img_rgb[y0:y1, x0:x1]
    gray = 0.299 * roi[:, :, 0] + 0.587 * roi[:, :, 1] + 0.114 * roi[:, :, 2]
    sat = roi.max(axis=2).astype(np.float32) - roi.min(axis=2).astype(np.float32)

    if vid == 'aldwych_gt':
        # Dark ink car outline (< 162) vs faint grey grid & dimension leader lines (> 170)
        fg = (gray < 162) | (sat > 22)
        if fgy is not None:
            cut_local = int(round(fgy * H)) - y0
            fg[max(0, cut_local):, :] = False
        barrier = _dilate(fg, 2)
        filled = ~_flood_outside(barrier)
        core = _erode(filled, 2)
        mask = _largest_cc(core)
        # Drop any 1-2px horizontal dimension leader sticking past roof top/side
        for ry in range(min(12, mask.shape[0])):
            if mask[ry].sum() > 0 and ry + 3 < mask.shape[0]:
                mask[ry] &= mask[ry + 3]
        mask = _largest_cc(mask)
    else:
        fg = (gray < 192) | (sat > 18)
        if fgy is not None:
            cut_local = int(round(fgy * H)) - y0
            fg[max(0, cut_local):, :] = False
        fg = _strip_thin_lines(fg, min_run=18)
        barrier = _dilate(fg, 1)
        filled = ~_flood_outside(barrier)
        core = _erode(filled, 1)
        mask = _largest_cc(core)

    ys, xs = np.nonzero(mask)
    bx0, bx1 = int(xs.min()), int(xs.max())
    by0, by1 = int(ys.min()), int(ys.max())
    tight = mask[by0:by1 + 1, bx0:bx1 + 1]

    # Normalize Top Plan orientation so ALL 3 vehicles have nose pointing RIGHT (+X in image, matching Side!)
    if view == 'top':
        if vid == 'aldwych_gt':
            # Aldwych top plan has nose at bottom (y=max) -> rotate 90 deg CCW so nose points RIGHT!
            tight = np.rot90(tight, k=1)
        elif vid == 'moorland90':
            # Moorland top plan has nose at LEFT (spare wheel on right!) -> flip horizontally so nose points RIGHT!
            tight = tight[:, ::-1].copy()

    return tight, (x0 + bx0, y0 + by0, x0 + bx1, y0 + by1)


def extract_all_masks(art_root: Path) -> Dict[str, Dict[str, np.ndarray]]:
    out: Dict[str, Dict[str, np.ndarray]] = {}
    for vid in ('wendover', 'moorland90', 'aldwych_gt'):
        arr = np.asarray(Image.open(art_root / vid / f'{vid}_L2_ortho.png').convert('RGB'), dtype=np.uint8)
        out[vid] = {}
        for view in ('side', 'top', 'front', 'rear'):
            mask, _ = extract_view_mask(arr, vid, view)
            out[vid][view] = mask
    return out


def extract_hull_curves(masks: Dict[str, np.ndarray], n_samples: int = 128) -> dict:
    """Extract normalized smooth 1D body curves directly from a car's 4 blueprint silhouette masks."""
    side = masks['side']
    top = masks['top']
    front = masks['front']
    rear = masks['rear']

    sh, sw = side.shape
    th, tw = top.shape
    fh, fw = front.shape
    rh, rw = rear.shape

    # Side top & bottom profile along normalized z in [0, 1] (0 = rear tail, 1 = front nose)
    zs = np.linspace(0.0, 1.0, n_samples)
    side_top = np.zeros(n_samples, dtype=np.float64)
    side_bot = np.zeros(n_samples, dtype=np.float64)
    for i, u in enumerate(zs):
        c = int(round(u * (sw - 1)))
        ys = np.flatnonzero(side[:, c])
        if len(ys):
            side_top[i] = (sh - 1 - int(ys.min())) / max(1.0, sh - 1)
            side_bot[i] = (sh - 1 - int(ys.max())) / max(1.0, sh - 1)

    # Top half-width profile along normalized z in [0, 1] (symmetrized, in units of half-top-height)
    top_hw = np.zeros(n_samples, dtype=np.float64)
    for i, u in enumerate(zs):
        c = int(round(u * (tw - 1)))
        ys = np.flatnonzero(top[:, c])
        if len(ys):
            top_hw[i] = 0.5 * (int(ys.max()) - int(ys.min()) + 1) / max(1.0, th)

    # Front & rear half-width vs normalized height h in [0, 1] (0 = ground, 1 = roof top)
    hs = np.linspace(0.0, 1.0, n_samples)
    front_hw = np.zeros(n_samples, dtype=np.float64)
    rear_hw = np.zeros(n_samples, dtype=np.float64)
    for i, v in enumerate(hs):
        rf = int(round((1.0 - v) * (fh - 1)))
        xs = np.flatnonzero(front[rf])
        if len(xs):
            front_hw[i] = 0.5 * (int(xs.max()) - int(xs.min()) + 1) / max(1.0, fw)
        rr = int(round((1.0 - v) * (rh - 1)))
        xs = np.flatnonzero(rear[rr])
        if len(xs):
            rear_hw[i] = 0.5 * (int(xs.max()) - int(xs.min()) + 1) / max(1.0, rw)

    return dict(
        side_shape=(sw, sh),
        top_shape=(tw, th),
        front_shape=(fw, fh),
        rear_shape=(rw, rh),
        side_h_over_l=sh / sw,
        top_w_over_l=th / tw,
        front_h_over_w=fh / fw,
        rear_h_over_w=rh / rw,
        side_top=side_top,
        side_bot=side_bot,
        top_hw=top_hw,
        front_hw=front_hw,
        rear_hw=rear_hw,
    )


def compute_mask_iou(
    bp_mask: np.ndarray,
    model_mask: np.ndarray,
    *,
    align_bottom: bool = True,
    canvas_size: int = 384,
) -> Tuple[float, np.ndarray]:
    """Compute uniform-scale IoU between blueprint mask and rendered model ortho silhouette mask.

    Both masks are uniformly scaled (preserving exact aspect ratios! Zero non-uniform stretching!)
    so their horizontal widths (length for side/top, width for front/rear) align cleanly at exact
    scale, with bottom-alignment for ground views (side/front/rear) and center-alignment for top.
    Searches tiny +-4 px uniform shift/scale (+/-1.5%) to account for 1-px outline thickness,
    and returns (iou, rgb_diff_overlay).
    """
    def _place(m: np.ndarray, target_w: int, pad: int, bot_align: bool, dx: int = 0, dy: int = 0) -> np.ndarray:
        mh, mw = m.shape
        sc = target_w / max(1.0, mw)
        nh = max(1, int(round(mh * sc)))
        nw = max(1, int(round(mw * sc)))
        im = Image.fromarray((m.astype(np.uint8) * 255), mode='L').resize((nw, nh), Image.Resampling.BILINEAR)
        r = np.asarray(im) >= 128
        ch = max(canvas_size, nh + 2 * pad + 16)
        cw = canvas_size
        out = np.zeros((ch, cw), dtype=bool)
        x0 = (cw - nw) // 2 + dx
        y0 = (ch - pad - nh + dy) if bot_align else ((ch - nh) // 2 + dy)
        sx0, sy0 = max(0, -x0), max(0, -y0)
        dx0, dy0 = max(0, x0), max(0, y0)
        w_cp = min(nw - sx0, cw - dx0)
        h_cp = min(nh - sy0, ch - dy0)
        if w_cp > 0 and h_cp > 0:
            out[dy0:dy0 + h_cp, dx0:dx0 + w_cp] = r[sy0:sy0 + h_cp, sx0:sx0 + w_cp]
        return out

    pad = 24
    tw = canvas_size - 2 * pad
    bp_c = _place(bp_mask, tw, pad, align_bottom)
    best_iou = -1.0
    best_mc = None
    # Uniform scale alignment (matches blueprint scale precisely; allow tiny +-2% for outline stroke width)
    for sc_pct in (0.985, 1.000, 1.015):
        mw_t = int(round(tw * sc_pct))
        for dx in (-3, 0, 3):
            for dy in ((-2, 0, 2) if align_bottom else (-3, 0, 3)):
                mc = _place(model_mask, mw_t, pad, align_bottom, dx=dx, dy=dy)
                if mc.shape != bp_c.shape:
                    # Match exact canvas height
                    h_min = min(mc.shape[0], bp_c.shape[0])
                    mc_use = mc[-h_min:, :bp_c.shape[1]] if align_bottom else mc[:h_min, :bp_c.shape[1]]
                    bp_use = bp_c[-h_min:, :bp_c.shape[1]] if align_bottom else bp_c[:h_min, :bp_c.shape[1]]
                else:
                    mc_use, bp_use = mc, bp_c
                inter = int(np.logical_and(bp_use, mc_use).sum())
                union = int(np.logical_or(bp_use, mc_use).sum())
                iou = inter / max(1, union)
                if iou > best_iou:
                    best_iou = iou
                    best_mc = (bp_use, mc_use)

    bp_u, mc_u = best_mc
    diff = np.full((bp_u.shape[0], bp_u.shape[1], 3), 235, dtype=np.uint8)
    both = bp_u & mc_u
    only_bp = bp_u & (~mc_u)
    only_md = mc_u & (~bp_u)
    diff[both] = (54, 168, 86)       # green: exact overlap
    diff[only_bp] = (224, 62, 54)    # red: blueprint area missing from model
    diff[only_md] = (52, 118, 224)   # blue: model area outside blueprint
    return float(best_iou), diff


def _flood_from_seeds(barrier: np.ndarray, seeds: np.ndarray) -> np.ndarray:
    """4-connected flood fill inside non-barrier pixels starting from `seeds`."""
    h, w = barrier.shape
    vis = np.zeros((h, w), dtype=bool)
    dq: deque = deque()
    for y, x in zip(*np.nonzero(seeds & (~barrier))):
        vis[y, x] = True
        dq.append((int(y), int(x)))
    while dq:
        y, x = dq.popleft()
        if y > 0 and not vis[y - 1, x] and not barrier[y - 1, x]:
            vis[y - 1, x] = True
            dq.append((y - 1, x))
        if y + 1 < h and not vis[y + 1, x] and not barrier[y + 1, x]:
            vis[y + 1, x] = True
            dq.append((y + 1, x))
        if x > 0 and not vis[y, x - 1] and not barrier[y, x - 1]:
            vis[y, x - 1] = True
            dq.append((y, x - 1))
        if x + 1 < w and not vis[y, x + 1] and not barrier[y, x + 1]:
            vis[y, x + 1] = True
            dq.append((y, x + 1))
    return vis


def extract_bp_side_glass_mask(
    img_rgb: np.ndarray,
    vid: str,
) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
    """Extract tight side-elevation (body_mask, glass_mask, crop_rgb) from an L2 blueprint PNG."""
    body_mask, (bx0, by0, bx1, by1) = extract_view_mask(img_rgb, vid, 'side')
    crop = img_rgb[by0:by1 + 1, bx0:bx1 + 1]
    h, w = body_mask.shape
    r = crop[:, :, 0].astype(np.float32)
    g = crop[:, :, 1].astype(np.float32)
    b = crop[:, :, 2].astype(np.float32)
    lum = 0.299 * r + 0.587 * g + 0.114 * b
    hf = (h - 1 - np.arange(h, dtype=np.float32)[:, None]) / max(1.0, h - 1)
    uf = np.arange(w, dtype=np.float32)[None, :] / max(1.0, w - 1)

    if vid == 'wendover':
        # True navy body paint has b - g > 10; cyan-tinted glass (and seats seen behind glass!) has g - r >= 10, b - g < 10.
        navy = ((b - g) > 10.0) & (lum < 145.0)
        rubber_pillar = (lum < 92.0) & ((g - r) < 10.0)
        frame = rubber_pillar | (lum < 72.0) | navy | (~body_mask)
        gmask = np.zeros((h, w), dtype=bool)
        for s_list in (
            ((0.54, 0.80), (0.61, 0.70), (0.625, 0.69)),
            ((0.37, 0.82), (0.435, 0.74), (0.435, 0.69), (0.302, 0.72)),
            ((0.265, 0.77), (0.242, 0.71)),
        ):
            seeds = np.zeros((h, w), dtype=bool)
            for us, hs in s_list:
                sy, sx = int(round((1.0 - hs) * (h - 1))), int(round(us * (w - 1)))
                if 0 <= sy < h and 0 <= sx < w and not frame[sy, sx]:
                    seeds[sy, sx] = True
            pane = _flood_from_seeds(frame, seeds)
            gmask |= _erode(_dilate(pane, 2), 2) & (~navy) & (~rubber_pillar) & body_mask
        gmask &= (hf > 0.65) & (hf < 0.96)
    elif vid == 'moorland90':
        # True Estate Green paint has g - b > 9; tinted glass (and seats behind glass!) has neutral/cyan b >= g - 4.
        green = ((g - b) > 9.0) & (lum < 165.0)
        rubber = lum < 72.0
        frame = rubber | green | (~body_mask)
        gmask = np.zeros((h, w), dtype=bool)
        for s_list in (
            ((0.19, 0.71), (0.32, 0.71), (0.155, 0.64), (0.135, 0.64), (0.365, 0.64)),
            ((0.52, 0.71), (0.575, 0.64), (0.60, 0.64)),
        ):
            seeds = np.zeros((h, w), dtype=bool)
            for us, hs in s_list:
                sy, sx = int(round((1.0 - hs) * (h - 1))), int(round(us * (w - 1)))
                if 0 <= sy < h and 0 <= sx < w and not frame[sy, sx]:
                    seeds[sy, sx] = True
            pane = _flood_from_seeds(frame, seeds)
            gmask |= _erode(_dilate(pane, 2), 2) & (~green) & (~rubber) & body_mask
        gmask &= (hf > 0.59) & (hf < 0.82)
    else:  # aldwych_gt
        # Flood-fill cleanly inside the two closed dark-ink side window outlines (door glass + teardrop quarterlight)
        frame = (lum < 120.0) | (~body_mask)
        seeds = np.zeros((h, w), dtype=bool)
        for us, hs in ((0.44, 0.80), (0.30, 0.80)):
            sy, sx = int(round((1.0 - hs) * (h - 1))), int(round(us * (w - 1)))
            if 0 <= sy < h and 0 <= sx < w and not frame[sy, sx]:
                seeds[sy, sx] = True
        gmask = _flood_from_seeds(frame, seeds)
        gmask = _erode(_dilate(gmask, 1), 1) & (lum >= 82.0) & body_mask & (hf > 0.65) & (hf < 0.94)
    return body_mask, gmask, crop


def compute_aligned_glass_iou(
    bp_body: np.ndarray,
    bp_glass: np.ndarray,
    md_body: np.ndarray,
    md_glass: np.ndarray,
    canvas_size: int = 384,
) -> Tuple[float, np.ndarray]:
    """Align model side elevation to blueprint using the BODY silhouette, then measure GLASS mask IoU."""
    assert bp_body.shape == bp_glass.shape and md_body.shape == md_glass.shape

    def _place_pair(
        mb: np.ndarray, mg: np.ndarray, target_w: int, pad: int, dx: int = 0, dy: int = 0
    ) -> Tuple[np.ndarray, np.ndarray]:
        mh, mw = mb.shape
        sc = target_w / max(1.0, mw)
        nh = max(1, int(round(mh * sc)))
        nw = max(1, int(round(mw * sc)))
        rb = np.asarray(Image.fromarray((mb.astype(np.uint8) * 255), mode='L').resize((nw, nh), Image.Resampling.BILINEAR)) >= 128
        rg = np.asarray(Image.fromarray((mg.astype(np.uint8) * 255), mode='L').resize((nw, nh), Image.Resampling.BILINEAR)) >= 128
        ch = max(canvas_size, nh + 2 * pad + 16)
        cw = canvas_size
        ob = np.zeros((ch, cw), dtype=bool)
        og = np.zeros((ch, cw), dtype=bool)
        x0 = (cw - nw) // 2 + dx
        y0 = ch - pad - nh + dy
        sx0, sy0 = max(0, -x0), max(0, -y0)
        dx0, dy0 = max(0, x0), max(0, y0)
        w_cp = min(nw - sx0, cw - dx0)
        h_cp = min(nh - sy0, ch - dy0)
        if w_cp > 0 and h_cp > 0:
            ob[dy0:dy0 + h_cp, dx0:dx0 + w_cp] = rb[sy0:sy0 + h_cp, sx0:sx0 + w_cp]
            og[dy0:dy0 + h_cp, dx0:dx0 + w_cp] = rg[sy0:sy0 + h_cp, sx0:sx0 + w_cp]
        return ob, og

    pad = 24
    tw = canvas_size - 2 * pad
    bp_bc, bp_gc = _place_pair(bp_body, bp_glass, tw, pad)
    best_body_iou = -1.0
    best_pair = None
    for sc_pct in (0.985, 1.000, 1.015):
        mw_t = int(round(tw * sc_pct))
        for dx in (-3, 0, 3):
            for dy in (-2, 0, 2):
                mc_b, mc_g = _place_pair(md_body, md_glass, mw_t, pad, dx=dx, dy=dy)
                h_min = min(mc_b.shape[0], bp_bc.shape[0])
                b0, g0 = bp_bc[-h_min:, :canvas_size], bp_gc[-h_min:, :canvas_size]
                b1, g1 = mc_b[-h_min:, :canvas_size], mc_g[-h_min:, :canvas_size]
                inter = int(np.logical_and(b0, b1).sum())
                union = int(np.logical_or(b0, b1).sum())
                biou = inter / max(1, union)
                if biou > best_body_iou:
                    best_body_iou = biou
                    best_pair = (b0, g0, b1, g1)

    b0, g0, b1, g1 = best_pair
    g_inter = int(np.logical_and(g0, g1).sum())
    g_union = int(np.logical_or(g0, g1).sum())
    glass_iou = g_inter / max(1, g_union)

    diff = np.full((b0.shape[0], b0.shape[1], 3), 235, dtype=np.uint8)
    diff[b0 | b1] = (195, 200, 208)
    diff[g0 & g1] = (54, 168, 86)       # green: glass overlap
    diff[g0 & (~g1)] = (224, 62, 54)    # red: blueprint glass missing from model
    diff[g1 & (~g0)] = (52, 118, 224)   # blue: model glass outside blueprint glass
    return float(glass_iou), diff


def detect_moorland_roof_frac(body_mask: np.ndarray, crop_rgb: np.ndarray) -> float:
    """Detect Moorland 90's green cabin roof top fraction below the black expedition roof rack."""
    h, w = body_mask.shape
    c = int(round(0.34 * (w - 1)))
    r = crop_rgb[:, c, 0].astype(np.float32)
    g = crop_rgb[:, c, 1].astype(np.float32)
    b = crop_rgb[:, c, 2].astype(np.float32)
    # Estate Green painted roof has strictly higher green than BOTH red AND blue (excludes neutral/blue rack highlights)
    is_green = body_mask[:, c] & ((g - r) > 4.0) & ((g - b) > 3.0)
    ys = np.flatnonzero(is_green)
    if len(ys) == 0:
        return 0.92
    return float((h - 1 - int(ys.min())) / max(1.0, h - 1))


def measure_side_greenhouse(
    body_mask: np.ndarray,
    glass_mask: np.ndarray,
    vid: str,
    roof_height_override: Optional[float] = None,
) -> dict:
    """Measure beltline height fraction, roof height fraction, and windscreen/rear-window rake angles.

    - `beltline_frac`: height of the bottom of the side glass divided by total body height.
    - `window_top_frac`: height of the top of the side glass divided by total body height.
    - `roof_frac`: cabin roof height divided by total body height (`~1.00` on Wendover/Aldwych,
      `~0.91` on Moorland 90 where total height includes the expedition roof rack).
    - `ws_rake_deg` / `rw_rake_deg`: angle from vertical (degrees; 0=vertical, 60=steeply raked)
      fitted along the upper windscreen and rear-window side-elevation slope segments.
    """
    import math as _m

    h, w = body_mask.shape
    gy, gx = np.nonzero(glass_mask)
    if len(gy) == 0:
        return dict(beltline_frac=0.0, window_top_frac=0.0, roof_frac=0.0, ws_rake_deg=0.0, rw_rake_deg=0.0)

    # Beltline across central side-door span (exclude extreme front/rear corners of raked glass)
    u_lo, u_hi = (0.30, 0.56) if vid != 'moorland90' else (0.16, 0.52)
    mid_cols = (gx >= int(u_lo * w)) & (gx <= int(u_hi * w))
    gy_mid = gy[mid_cols] if np.any(mid_cols) else gy
    # Use 97th percentile of bottom y (lower edge of side glass) and 3rd percentile of top y (header)
    y_belt = float(np.percentile(gy_mid, 97))
    y_wtop = float(np.percentile(gy_mid, 3))
    beltline_frac = (h - 1 - y_belt) / max(1.0, h - 1)
    window_top_frac = (h - 1 - y_wtop) / max(1.0, h - 1)

    # Cabin roof height at center of cabin
    if roof_height_override is not None:
        roof_frac = float(roof_height_override)
    else:
        c_mid = int(round((0.40 if vid != 'moorland90' else 0.34) * (w - 1)))
        col = np.flatnonzero(body_mask[:, c_mid])
        roof_frac = (h - 1 - float(col.min())) / max(1.0, h - 1) if len(col) else 1.0

    def _fit_rake(u0: float, u1: float) -> float:
        xs, ys = [], []
        for c in range(max(0, int(round(u0 * (w - 1)))), min(w, int(round(u1 * (w - 1))) + 1)):
            col = np.flatnonzero(body_mask[:, c])
            if len(col):
                xs.append(float(c))
                ys.append(float(h - 1 - int(col.min())))
        if len(xs) < 4:
            return 0.0
        slope, _ = np.polyfit(np.asarray(xs), np.asarray(ys), 1)
        if abs(slope) < 1e-4:
            return 90.0
        return abs(_m.degrees(_m.atan2(1.0, abs(float(slope)))))

    if vid == 'wendover':
        ws_rake = _fit_rake(0.58, 0.70)
        rw_rake = _fit_rake(0.14, 0.27)
    elif vid == 'moorland90':
        ws_rake = _fit_rake(0.57, 0.67)
        rw_rake = 0.0  # Vertical flat tailgate rear wall
    else:  # aldwych_gt
        ws_rake = _fit_rake(0.52, 0.65)
        rw_rake = _fit_rake(0.09, 0.28)

    return dict(
        beltline_frac=round(beltline_frac, 4),
        window_top_frac=round(window_top_frac, 4),
        roof_frac=round(roof_frac, 4),
        ws_rake_deg=round(ws_rake, 2),
        rw_rake_deg=round(rw_rake, 2),
    )


def sample_aldwych_l1_glass_luma(
    img_rgb: np.ndarray,
    view: str,
    glass_id_mask: Optional[np.ndarray] = None,
) -> Tuple[float, int]:
    """Measure mean luminance (0..255) of Aldwych GT's cabin glass in an L1 3/4 view.

    For the rendered `.TRM` model, `glass_id_mask` is the exact pixel-accurate Cycles Holdout
    mask of rendered cabin glass triangles; for the concept photo, extracts the verified cabin
    glass pixels inside the greenhouse ROI (excluding deep blue body paint and studio background).
    """
    lum = (
        0.299 * img_rgb[:, :, 0].astype(np.float32)
        + 0.587 * img_rgb[:, :, 1].astype(np.float32)
        + 0.114 * img_rgb[:, :, 2].astype(np.float32)
    )
    if glass_id_mask is not None:
        m = glass_id_mask.astype(bool)
        if m.shape != lum.shape:
            m = np.asarray(
                Image.fromarray((m.astype(np.uint8) * 255), mode='L').resize((lum.shape[1], lum.shape[0]), Image.Resampling.NEAREST)
            ) >= 128
    else:
        h, w = lum.shape
        r = img_rgb[:, :, 0].astype(np.float32)
        b = img_rgb[:, :, 2].astype(np.float32)
        yy = np.arange(h, dtype=np.float32)[:, None] / max(1.0, h)
        xx = np.arange(w, dtype=np.float32)[None, :] / max(1.0, w)
        if view == 'front34':
            roi = (yy > 0.34) & (yy < 0.48) & (xx > 0.37) & (xx < 0.80)
        else:
            roi = (yy > 0.34) & (yy < 0.47) & (xx > 0.22) & (xx < 0.74)
        m = roi & ((b - r) < 14.0) & (lum > 22.0) & (lum < 175.0)
    cnt = int(m.sum())
    if cnt < 20:
        return 0.0, cnt
    return float(lum[m].mean()), cnt


def sample_painted_body_rgb(img_rgb: np.ndarray, vid: str) -> Tuple[np.ndarray, int]:
    """Sample mean RGB of the painted body panels in an L1 hero 3/4 concept or model render."""
    h, w, _ = img_rgb.shape
    crop = img_rgb[int(h * 0.22):int(h * 0.80), int(w * 0.12):int(w * 0.88)].astype(np.float32)
    lum = crop.mean(axis=2)
    if vid == 'wendover':
        # Midnight Navy: cool blue-dominant painted metal (excludes grey background, tyres, glass highlights)
        m = (crop[:, :, 2] > crop[:, :, 0] + 10.0) & (lum > 16.0) & (lum < 145.0)
    elif vid == 'moorland90':
        # Heritage Estate Green: green-dominant painted panels
        m = (crop[:, :, 1] > crop[:, :, 0] + 6.0) & (crop[:, :, 1] > crop[:, :, 2] + 6.0) & (lum > 18.0) & (lum < 155.0)
    else:
        # Aldwych GT Midnight Blue: rich deep blue metallic panels
        m = (crop[:, :, 2] > crop[:, :, 0] + 12.0) & (lum > 16.0) & (lum < 155.0)
    cnt = int(m.sum())
    if cnt < 50:
        return np.array([0.0, 0.0, 0.0]), cnt
    return crop[m].mean(axis=0), cnt


def _tight_alpha_crop(png_path: Path) -> Tuple[np.ndarray, Tuple[int, int, int, int], np.ndarray]:
    rgba = np.asarray(Image.open(png_path).convert('RGBA'), dtype=np.uint8)
    m = rgba[:, :, 3] >= 128
    ys, xs = np.nonzero(m)
    if len(ys) == 0:
        raise ValueError(f'Empty ortho silhouette: {png_path}')
    y0, y1, x0, x1 = int(ys.min()), int(ys.max()), int(xs.min()), int(xs.max())
    return m[y0:y1 + 1, x0:x1 + 1], (y0, y1, x0, x1), rgba[y0:y1 + 1, x0:x1 + 1, :3]


def evaluate_models_dir(art_root: Path, eval_dir: Path) -> dict:
    """Run all Round 2 + Round 3 objective concept-vs-model checks on a rendered `--eval-dir`."""
    bp_masks = extract_all_masks(art_root)
    report: dict = {'iou': {}, 'greenhouse': {}, 'colour': {}, 'aldwych_glass_luma': {}, 'all_pass': True}

    for vid in ('wendover', 'moorland90', 'aldwych_gt'):
        v_ious: Dict[str, float] = {}
        for vw in ('side', 'top', 'front', 'rear'):
            m_model, _, _ = _tight_alpha_crop(eval_dir / f'{vid}_ortho_{vw}.png')
            iou, _ = compute_mask_iou(bp_masks[vid][vw], m_model, align_bottom=(vw != 'top'))
            v_ious[vw] = round(iou, 4)
            if iou < 0.90:
                report['all_pass'] = False
        report['iou'][vid] = v_ious

        bp_img = np.asarray(Image.open(art_root / vid / f'{vid}_L2_ortho.png').convert('RGB'), dtype=np.uint8)
        bp_body, bp_glass, bp_crop = extract_bp_side_glass_mask(bp_img, vid)
        md_body, (y0, y1, x0, x1), md_crop = _tight_alpha_crop(eval_dir / f'{vid}_ortho_side.png')
        md_g_rgba = np.asarray(Image.open(eval_dir / f'{vid}_ortho_side_glass.png').convert('RGBA'), dtype=np.uint8)
        md_glass = (md_g_rgba[y0:y1 + 1, x0:x1 + 1, 3] >= 128) & (md_g_rgba[y0:y1 + 1, x0:x1 + 1, 0] >= 128) & md_body

        bp_rf = detect_moorland_roof_frac(bp_body, bp_crop) if vid == 'moorland90' else None
        md_rf = detect_moorland_roof_frac(md_body, md_crop) if vid == 'moorland90' else None
        bp_gh = measure_side_greenhouse(bp_body, bp_glass, vid, roof_height_override=bp_rf)
        md_gh = measure_side_greenhouse(md_body, md_glass, vid, roof_height_override=md_rf)
        g_iou, _ = compute_aligned_glass_iou(bp_body, bp_glass, md_body, md_glass)

        dbelt = abs(md_gh['beltline_frac'] - bp_gh['beltline_frac'])
        droof = abs(md_gh['roof_frac'] - bp_gh['roof_frac'])
        dws = abs(md_gh['ws_rake_deg'] - bp_gh['ws_rake_deg'])
        drw = abs(md_gh['rw_rake_deg'] - bp_gh['rw_rake_deg'])
        ok = (g_iou >= 0.80) and (dbelt <= 0.05) and (droof <= 0.05) and (dws <= 5.0) and (drw <= 5.0)
        if not ok:
            report['all_pass'] = False
        report['greenhouse'][vid] = dict(
            glass_iou=round(g_iou, 4), concept=bp_gh, model=md_gh,
            delta_beltline=round(dbelt, 4), delta_roof=round(droof, 4),
            delta_ws_rake_deg=round(dws, 2), delta_rw_rake_deg=round(drw, 2),
            passed=ok,
        )

        c_f = np.asarray(Image.open(art_root / vid / f'{vid}_L1_front34.png').convert('RGB'))
        c_r = np.asarray(Image.open(art_root / vid / f'{vid}_L1_rear34.png').convert('RGB'))
        m_f = np.asarray(Image.open(eval_dir / f'{vid}_l1_front34.png').convert('RGB'))
        m_r = np.asarray(Image.open(eval_dir / f'{vid}_l1_rear34.png').convert('RGB'))
        c_rgb, _ = sample_painted_body_rgb(c_f, vid)
        m_rgb, _ = sample_painted_body_rgb(m_f, vid)
        c_rgb_r, _ = sample_painted_body_rgb(c_r, vid)
        m_rgb_r, _ = sample_painted_body_rgb(m_r, vid)
        report['colour'][vid] = dict(
            concept_front_rgb=[round(float(x), 1) for x in c_rgb],
            model_front_rgb=[round(float(x), 1) for x in m_rgb],
            delta_front=round(float(np.linalg.norm(m_rgb - c_rgb)), 1),
            concept_rear_rgb=[round(float(x), 1) for x in c_rgb_r],
            model_rear_rgb=[round(float(x), 1) for x in m_rgb_r],
            delta_rear=round(float(np.linalg.norm(m_rgb_r - c_rgb_r)), 1),
        )

    for vw in ('front34', 'rear34'):
        c_im = np.asarray(Image.open(art_root / 'aldwych_gt' / f'aldwych_gt_L1_{vw}.png').convert('RGB'))
        m_im = np.asarray(Image.open(eval_dir / f'aldwych_gt_l1_{vw}.png').convert('RGB'))
        g_id_rgba = np.asarray(Image.open(eval_dir / f'aldwych_gt_l1_{vw}_glass.png').convert('RGBA'))
        g_id = (g_id_rgba[:, :, 3] >= 128) & (g_id_rgba[:, :, 0] >= 128)
        c_luma, c_px = sample_aldwych_l1_glass_luma(c_im, vw, None)
        m_luma, m_px = sample_aldwych_l1_glass_luma(m_im, vw, g_id)
        report['aldwych_glass_luma'][vw] = dict(
            concept_luma=round(c_luma, 1), model_luma=round(m_luma, 1),
            delta_luma=round(m_luma - c_luma, 1), concept_px=c_px, model_px=m_px,
        )
    return report


if __name__ == '__main__':
    import json
    import sys
    if len(sys.argv) < 2:
        raise SystemExit('Usage: blueprint_eval.py <art_root> [--eval-dir <dir> | <debug_out_dir>]')
    art = Path(sys.argv[1])
    if len(sys.argv) >= 4 and sys.argv[2] == '--eval-dir':
        rep = evaluate_models_dir(art, Path(sys.argv[3]))
        print(json.dumps(rep, indent=2))
        raise SystemExit(0 if rep['all_pass'] else 1)
    dbg = Path(sys.argv[2]) if len(sys.argv) > 2 else None
    if dbg:
        dbg.mkdir(parents=True, exist_ok=True)
    for vid in ('wendover', 'moorland90', 'aldwych_gt'):
        arr = np.asarray(Image.open(art / vid / f'{vid}_L2_ortho.png').convert('RGB'), dtype=np.uint8)
        overlay = arr.copy()
        masks = {}
        print(f'=== {vid} ===')
        for vw in ('side', 'top', 'front', 'rear'):
            m, (x0, y0, x1, y1) = extract_view_mask(arr, vid, vw)
            masks[vw] = m
            print(f'  {vw:5s}: {m.shape[1]:3d}x{m.shape[0]:3d} ratio={m.shape[0]/m.shape[1]:.4f} area={int(m.sum())}')
            if dbg:
                # Re-project normalized mask back onto overlay just for visual sanity
                m_disp = m
                if vw == 'top' and vid == 'aldwych_gt':
                    m_disp = np.rot90(m, k=-1)
                elif vw == 'top' and vid == 'moorland90':
                    m_disp = m[:, ::-1]
                sub = overlay[y0:y1 + 1, x0:x1 + 1].astype(np.float32)
                sub[m_disp] = sub[m_disp] * 0.52 + np.array([255.0, 42.0, 32.0]) * 0.48
                overlay[y0:y1 + 1, x0:x1 + 1] = sub.astype(np.uint8)
        if dbg:
            Image.fromarray(overlay).save(dbg / f'{vid}_verified_masks.png')
        l1f = np.asarray(Image.open(art / vid / f'{vid}_L1_front34.png').convert('RGB'), dtype=np.uint8)
        rgb, cnt = sample_painted_body_rgb(l1f, vid)
        print(f'  L1_front34 mean painted RGB: {rgb.round(1).tolist()} (px={cnt})')
