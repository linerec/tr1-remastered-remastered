"""run.py fit_s_ground2 OLD NEW : Round 5 ground pass (setts/cobbles, grass/soil, ground_edge atlas, verge edging,
lawn edge/corner wear, road trench repairs/gullies/manholes, kerb & wall grit/leaves/weeds).

Reads OLD (e.g. m9/out), writes only changed city.tex and city.trc into NEW. Never depends on an earlier run of itself.
- Replaces existing city.tex layers for setts, cobbles, grass (both layers: grass_lawn_a, grass_rough_a), soil (soil_a).
- Appends ONE new 1024x1024 layer ('ground_edge', flags 32769) holding grit strip, leaf drift strip, kerb/wall weed &
  moss strips, and upright grass/weed tuft cards.
- Adds concrete verge edging along grass-to-paving boundaries, subdivides border grass triangles to encode organic
  edge/cut-corner bare-earth wear in UV.y, places 3D grass/weed tuft cards on urban verges and wall bases, adds
  rectangular trench repairs (procedural with glossy tar band + decals), fills kerb gully gaps to 25-40 m, adds
  manholes/cracks, and lays kerb/wall grit, dry leaf drifts under trees, and angle weeds/moss.
GROUND2_LOOK=FOLDER also writes the new pictures there as PNG."""
import math
import os
import struct
import sys
from collections import Counter, defaultdict
from pathlib import Path

import numpy as np
import shapely as sh
from PIL import Image, ImageDraw
from scipy import ndimage as ndi
from scipy.spatial import cKDTree

import addcar
import art
import facade
import textures
from pack import CHNK, FACADE, MESH, THING, VERTEX
from textures import N, encode, image
from traffic import LANE

TEXCONV = os.environ.get('TEXCONV') or os.path.expanduser(r'~\tools\texconv\texconv.exe')
PICTURES = 'build/street'
S = 1024.
M = 434.

# name: metres per picture, courses per picture (the shader knows the courses too: laid(), coursed()), seed
STONES = dict(setts=(1.12, 11, 31), cobbles=(1.30, 12, 47))
JOINT = np.array([0x3A, 0x39, 0x36], np.float32)/255
GRANITE = np.array([.156, .157, .159], np.float32)        # linear: #6E6F70, between slate #666A6E and buff #887F74
# Tar as the photographs have it: dusty grey (#4E5156 to #5D6064), not near black.
TONES = dict(asphalt=(1.16, 1.18, 1.21), asphalt_old=(1.06, 1.08, 1.12))

# Replacement photographed ground layers (existing layers in city.tex, zero layer growth).
NATURAL = {
    'grass': [
        ('job_s_pic_ground/art/grass_lawn_a.png', (.088, .112, .046), .078, .85, 1.40, .85, .99),
        ('job_s_pic_ground/art/grass_rough_a.png', (.094, .110, .048), .088, .80, 1.55, .86, .99),
    ],
    'soil': [
        ('job_s_pic_ground/art/soil_a.png', (.095, .072, .052), .038, .72, 1.20, .88, .98),
    ],
}

# Sub-regions inside the 1024x1024 'ground_edge' sheet (pixel boxes x0, y0, x1, y1, inclusive of 8 px zero-alpha gutters).
EDGE_CELLS = {
    'grit_strip': (0, 0, 512, 512),
    'leaf_strip': (512, 0, 1024, 512),
    'weed_strip': (0, 512, 512, 768),
    'moss_strip': (0, 768, 512, 1024),
    'tuft_grass': (512, 512, 1024, 768),
    'tuft_weed':  (512, 768, 1024, 1024),
}


def linear(a):
    return np.where(a <= .04045, a/12.92, ((a+.055)/1.055)**2.4)


def srgb(a):
    a = np.clip(a, 0, 1)
    return np.where(a <= .0031308, a*12.92, 1.055*a**(1/2.4)-.055)


def left2(v):
    return np.array([-v[1], v[0]], float)


def unit2(v):
    l = math.hypot(float(v[0]), float(v[1]))
    return np.asarray(v, float)/max(l, 1e-9)


def wrap_labels(stone):
    """Stones, numbered; a stone cut by the picture's edge is one stone on both sides."""
    lab, n = ndi.label(stone)
    parent = np.arange(n+1)

    def root(i):
        while parent[i] != i:
            parent[i] = parent[parent[i]]
            i = parent[i]
        return i
    for a, b in ((lab[0], lab[-1]), (lab[:, 0], lab[:, -1])):
        for x, y in zip(a, b):
            if x and y:
                rx, ry = root(x), root(y)
                if rx != ry:
                    parent[max(rx, ry)] = min(rx, ry)
    roots = np.array([root(i) for i in range(n+1)])
    _, inverse = np.unique(roots, return_inverse=True)
    return inverse[lab], inverse.max()


def lay(name, row, size, courses, seed):
    with Image.open(Path(PICTURES)/row['a']) as im:
        a = np.asarray(im.convert('RGB').resize((N, N), Image.LANCZOS), np.float32)/255
    lin = linear(a)
    y = lin@np.array([.213, .715, .072], np.float32)
    fine = ndi.gaussian_filter(y, 2., mode='wrap')
    round_ = ndi.gaussian_filter(y, 26., mode='wrap')
    ratio = fine/np.maximum(round_, 1e-4)
    joint = np.clip((.80-ratio)/.25, 0, 1)
    stone = joint < .5
    stone = ndi.binary_opening(stone, iterations=2)
    stone = ndi.binary_fill_holes(stone)
    lab, n = wrap_labels(stone)
    big = ndi.sum(np.ones_like(y), lab, np.arange(n+1))
    small = big < (N/courses)**2*.25
    small[0] = True
    stone &= ~small[lab]
    lab[~stone] = 0
    joint = np.maximum(joint, ndi.gaussian_filter((~stone).astype(np.float32), .8, mode='wrap'))
    joint = np.clip(joint, 0, 1)
    inner = ndi.distance_transform_edt(np.pad(stone, N//8, mode='wrap'))[N//8:-(N//8), N//8:-(N//8)]
    joint *= 1-np.clip((inner-2.)/4., 0, 1)
    rng = np.random.default_rng(seed)
    k = lab.max()+1
    light = np.clip(np.exp(rng.normal(0, .13, k)), .74, 1.30)
    warm = np.clip(rng.normal(0, 1, k), -2, 2)
    tint = np.stack([1+.034*warm, 1+.004*warm, 1-.040*warm], 1)*light[:, None]
    mean = ndi.sum(y, lab, np.arange(k))/np.maximum(ndi.sum(np.ones_like(y), lab, np.arange(k)), 1)
    mean[0] = 1
    detail = np.clip(y/np.maximum(mean[lab], 1e-4), .72, 1.5)**.6
    chroma = 1+(lin/np.maximum(y[..., None], 1e-4)-1)*.30
    arris = np.clip(inner/7., 0, 1)
    c_stone = GRANITE*tint[lab]*(detail*(.80+.20*arris))[..., None]*chroma
    jmean = np.average(fine, weights=joint+1e-6)
    grit = np.clip((fine/max(jmean, 1e-4))**.5, .6, 1.5)
    c_joint = linear(JOINT)*grit[..., None]
    c = c_stone*(1-joint[..., None])+c_joint*joint[..., None]
    pitch = N/courses
    profile = joint.mean(1)
    best = max(np.arange(0, pitch, .5), key=lambda f: np.interp((f+np.arange(courses)*pitch) % N, np.arange(N), profile).sum())
    shift = -int(round(best))
    found = np.interp((best+np.arange(courses)*pitch) % N, np.arange(N), profile)
    print(name, n, 'stones found', int(stone.sum()*100/N/N), '% stone; course joints', found.round(2), 'between', profile.mean().round(2), flush=True)
    high = (1-joint)*(.70+.30*np.clip(inner/15., 0, 1))+.05*(detail-1)*(1-joint)
    high = ndi.gaussian_filter(np.clip(high, 0, 1), 1.2, mode='wrap')
    shape = textures.bumps(high, 1.25, .8, .5+.5*high)
    shape[..., 2] = np.clip(.60+.18*(1-detail)*(1-joint)+.34*joint, .4, .97)
    c = np.roll(c, shift, 0)
    shape = np.roll(shape, shift, 0)
    rgba = np.dstack([srgb(c), np.ones((N, N), np.float32)])
    lin_mean = c.mean((0, 1))
    print(name, 'linear mean', lin_mean.round(3), 'stones', (c_stone[stone]).mean(0).round(3), 'joint', c_joint[joint > .8].mean(0).round(3), flush=True)
    return rgba, shape


def grade_ground(rel_path, albedo, contrast, saturation, bump, rough):
    """Grade a seamless photographed ground texture cleanly into RGBA + shape."""
    with Image.open(Path(PICTURES)/rel_path) as im:
        a = np.asarray(im.convert('RGB').resize((N, N), Image.LANCZOS), np.float32)/255
    row = dict(name=Path(rel_path).stem, albedo=list(albedo), contrast=contrast, saturation=saturation)
    c = art.grade(a, row)
    art.close(c)
    grey = c@np.array([.30, .55, .15], np.float32)
    fine = ndi.gaussian_filter(grey, 1.0, mode='wrap') - ndi.uniform_filter(grey, 48, mode='wrap')
    high = np.clip(.74 + fine/(4.5*max(fine.std(), 1e-3)), 0, 1)
    top, low = rough
    shape = textures.bumps(high, bump, .8, .52+.48*high)
    shape[..., 2] = low + (top - low)*high
    art.close(shape)
    return np.dstack([np.clip(c, 0, 1), np.ones((N, N), np.float32)]), shape


def _smooth_noise(h, w, rng, scales):
    out = np.zeros((h, w), np.float32)
    tot = 0.
    for sig, amp in scales:
        n = rng.standard_normal((h, w)).astype(np.float32)
        n = ndi.gaussian_filter(n, sig, mode='nearest')
        n /= max(float(n.std()), 1e-5)
        out += n*amp
        tot += amp
    return np.clip(.5 + .22*out/max(tot, 1e-5), 0, 1)


def _load_rgba(rel_path, size=None):
    with Image.open(Path(PICTURES)/rel_path) as im:
        im = im.convert('RGBA')
        if size is not None:
            im = im.resize(size, Image.LANCZOS)
        return np.asarray(im, np.float32)/255


def _straighten_diagonal(rel_path, angle_deg, out_w, out_h, pad_y=0.05):
    """Rotate a diagonal RGBA decal so its strip runs horizontally and crop cleanly to out_w x out_h."""
    with Image.open(Path(PICTURES)/rel_path) as im:
        im = im.convert('RGBA')
        arr = np.asarray(im, np.float32)/255
        c, a = art.bleed(arr[..., :3], arr[..., 3])
        im_b = Image.fromarray((np.clip(np.dstack([c, a]), 0, 1)*255).astype(np.uint8), 'RGBA')
        rot = im_b.rotate(angle_deg, resample=Image.BICUBIC, expand=True)
        ra = np.asarray(rot, np.float32)/255
        mask = ra[..., 3] > 0.12
        ys = np.flatnonzero(mask.any(axis=1))
        xs = np.flatnonzero(mask.any(axis=0))
        y0, y1 = int(ys[0]), int(ys[-1])+1
        x0, x1 = int(xs[0]), int(xs[-1])+1
        my = int((y1 - y0)*pad_y)
        y0, y1 = max(0, y0 - my), min(ra.shape[0], y1 + my)
        crop = rot.crop((x0, y0, x1, y1)).resize((out_w, out_h), Image.LANCZOS)
        out = np.asarray(crop, np.float32)/255
        c2, a2 = art.bleed(out[..., :3], out[..., 3])
        u = np.linspace(0, 1, out_w, dtype=np.float32)[None, :]
        end_fade = np.clip(np.minimum(u/.05, (1.-u)/.05), 0, 1)
        return c2, np.clip(a2*end_fade, 0, 1)


def _make_grit_strip(w, h):
    """Axis-aligned gutter/wall grit & sand drift strip designed for alpha-test cutout (c.a >= 0.33)."""
    rng = np.random.default_rng(501)
    soil = _load_rgba('job_s_pic_ground/art/soil_a.png', (w, w))[..., :3]
    gravel = _load_rgba('job_s_cx_ground/art/gravel_b.png', (w, w))[..., :3]
    leaves = _load_rgba('job_s_pic_ground/art/leaves_floor_a.png', (w, w))[..., :3]
    grit_mix = _smooth_noise(h, w, rng, [(28, 1.0), (8, 0.7), (2, 0.4)])
    s_crop = soil[:h, :w]
    g_crop = gravel[:h, :w]
    g_gray = g_crop.mean(2, keepdims=True)
    g_crop = g_gray + (g_crop - g_gray)*0.40
    c = s_crop*(1. - grit_mix[..., None])*0.85 + g_crop*grit_mix[..., None]*0.88
    c = c*np.array([.98, .97, .94], np.float32) + .05
    l_crop = leaves[:h, :w]
    warmth = (l_crop[..., 0] - l_crop[..., 2])
    leaf_mask = np.clip((warmth - .08)/.10, 0, 1)
    leaf_zone = np.clip((_smooth_noise(h, w, rng, [(22, 1.0), (6, 0.6)]) - .56)/.16, 0, 1)
    lm = leaf_mask*leaf_zone
    c = c*(1. - lm[..., None]*0.82) + l_crop*np.array([.86, .82, .76], np.float32)*(lm[..., None]*0.82)
    y = np.linspace(0, 1, h, dtype=np.float32)[:, None]
    x = np.linspace(0, 1, w, dtype=np.float32)[None, :]
    arch = np.maximum(0., np.sin(np.pi*np.clip((x - .03)/.94, 0, 1)))**0.55
    n_wave = _smooth_noise(h, w, rng, [(48, 1.0), (16, 0.75), (5, 0.55)])
    n_pebble = _smooth_noise(h, w, rng, [(2.2, 1.0), (0.9, 0.9)])
    reach = (.14 + .62*n_wave)*arch
    dist = y - reach
    field = -dist*3.2 + (n_pebble - .48)*1.55
    a = np.clip((field + .18)/.24, 0, 1)
    specks = np.clip((n_pebble - .68 - np.maximum(0., dist)*1.35)/.08, 0, 1) * (y < .94) * (arch > .18)
    a = np.maximum(a, specks)
    border = (x > .015) & (x < .985) & (y > .008) & (y < .985)
    a = np.where(border, a, 0.).astype(np.float32)
    c *= (0.74 + 0.28*np.clip(y/.40, 0, 1))[..., None]
    c = np.clip(c, 0, 1)
    return art.bleed(c, a)


def _make_leaf_strip(w, h):
    """Axis-aligned dry leaf drift strip with crisp whole-leaf alpha-test silhouettes (no ghost fades)."""
    rng = np.random.default_rng(502)
    c_drift, a_drift = _straighten_diagonal('job_s_cx_ground/art/leaves_drift.png', 45., w, int(h*.70), pad_y=0.05)
    a_drift = np.clip((a_drift - .18)/.35, 0, 1)
    g = c_drift.mean(2, keepdims=True)
    c_drift = np.clip((g + (c_drift - g)*0.76)*np.array([.93, .90, .85], np.float32), 0, 1)
    canvas_c = np.zeros((h, w, 3), np.float32)
    canvas_a = np.zeros((h, w), np.float32)
    hh = c_drift.shape[0]
    y_off = int(h*.03)
    canvas_c[y_off:y_off+hh] = c_drift
    canvas_a[y_off:y_off+hh] = a_drift
    few = _load_rgba('job_s_cx_ground/art/leaves_few.png', (256, 256))
    fc, fa = art.bleed(few[..., :3], few[..., 3])
    fa = np.clip((fa - .20)/.35, 0, 1)
    fg = fc.mean(2, keepdims=True)
    fc = np.clip((fg + (fc - fg)*0.65)*np.array([.84, .78, .70], np.float32), 0, 1)
    few_im = Image.fromarray((np.clip(np.dstack([fc, fa]), 0, 1)*255).astype(np.uint8), 'RGBA')
    boxes = [(8, 8, 178, 178), (148, 88, 254, 202), (42, 152, 158, 252), (138, 182, 244, 254)]
    leaves_im = [few_im.crop(b) for b in boxes]
    for k in range(30):
        li = leaves_im[int(rng.integers(0, len(leaves_im)))]
        sc = float(rng.uniform(0.32, 0.56))
        ang = float(rng.uniform(0, 360))
        lrot = li.resize((max(16, int(li.width*sc)), max(16, int(li.height*sc))), Image.LANCZOS).rotate(ang, resample=Image.BICUBIC, expand=True)
        la = np.asarray(lrot, np.float32)/255
        la[..., 3] = np.clip((la[..., 3] - .20)/.35, 0, 1)
        lh, lw = la.shape[:2]
        if k < 12:
            cx = int(rng.uniform(w*0.08, w*0.92)) - lw//2
            cy = int(rng.uniform(h*0.06, h*0.42)) - lh//2
        else:
            cx = int(rng.uniform(w*0.10, w*0.90)) - lw//2
            cy = int(rng.uniform(h*0.44, h*0.86)) - lh//2
        if cx < 4 or cy < 4 or cx+lw > w-4 or cy+lh > h-4:
            continue
        sa = la[..., 3]
        oa = canvas_a[cy:cy+lh, cx:cx+lw]
        na = sa + oa*(1. - sa)
        m = na > 1e-4
        canvas_c[cy:cy+lh, cx:cx+lw][m] = (la[..., :3][m]*sa[m, None] + canvas_c[cy:cy+lh, cx:cx+lw][m]*oa[m, None]*(1. - sa[m, None]))/na[m, None]
        canvas_a[cy:cy+lh, cx:cx+lw] = na
    return art.bleed(np.clip(canvas_c, 0, 1), np.clip(canvas_a, 0, 1))


def _make_tuft_card(w, h, broadleaf=False, seed=601):
    """Upright grass & weed tuft silhouette card (rooted at y=h-1, blade tips pointing up toward y=0)."""
    rng = np.random.default_rng(seed)
    grass_tex = _load_rgba('job_s_pic_ground/art/grass_rough_a.png', (512, 512))[..., :3]
    W, H = w*2, h*2
    mask_im = Image.new('L', (W, H), 0)
    shade_im = Image.new('L', (W, H), 128)
    straw_im = Image.new('L', (W, H), 0)
    md = ImageDraw.Draw(mask_im)
    sd = ImageDraw.Draw(shade_im)
    td = ImageDraw.Draw(straw_im)
    n_blades = 210 if not broadleaf else 130
    clump_c = rng.uniform(0.16, 0.84, 5)
    for b in range(n_blades):
        cc = clump_c[b % len(clump_c)]
        bx = float(np.clip(rng.normal(cc, 0.13), 0.05, 0.95))*W
        env = math.sin(math.pi*(bx/W))**0.55
        tall = (b % 3 != 0)
        bh = float(rng.uniform(0.42 if tall else 0.18, 0.92 if tall else 0.45))*H*env
        bw = float(rng.uniform(6.5, 13.5))
        lean = float(rng.normal((bx/W - cc)*1.5, 0.40))*bh*0.65
        bend = float(rng.normal(0, 0.24))*bh
        pts_l, pts_r = [], []
        for s in np.linspace(0, 1, 8):
            cx = bx + lean*s + bend*(s*s)
            cy = H - 1 - bh*s
            hw = bw*0.5*(1.0 - 0.86*(s**1.15))
            pts_l.append((cx - hw, cy))
            pts_r.append((cx + hw, cy))
        poly = pts_l + pts_r[::-1]
        md.polygon(poly, fill=255)
        sd.polygon(poly, fill=int(np.clip(rng.normal(132, 34), 58, 225)))
        if rng.random() < 0.25:
            td.polygon(poly, fill=int(rng.uniform(140, 255)))
    alpha = np.asarray(mask_im.resize((w, h), Image.LANCZOS), np.float32)/255
    shade = np.asarray(shade_im.resize((w, h), Image.LANCZOS), np.float32)/128.
    straw = np.asarray(straw_im.resize((w, h), Image.LANCZOS), np.float32)/255.
    y = np.linspace(0, 1, h, dtype=np.float32)[:, None]
    tex = grass_tex[:h, :w]
    base = np.array([.27, .34, .16], np.float32) if not broadleaf else np.array([.24, .32, .15], np.float32)
    tex_lum = tex.mean(2, keepdims=True)
    detail = np.clip(tex/np.maximum(tex_lum, .05), .75, 1.28)*(0.78 + 0.44*tex_lum/max(float(tex_lum.mean()), .05))
    c = base*detail*shade[..., None]
    straw_col = np.array([.48, .42, .25], np.float32)*shade[..., None]
    c = c*(1. - straw[..., None]*0.75) + straw_col*(straw[..., None]*0.75)
    root_ao = 0.56 + 0.50*(1. - y**1.5)
    c = np.clip(c*root_ao[..., None], 0, 1)
    if broadleaf:
        wc, wa = _straighten_diagonal('job_s_cx_ground/art/weeds_joint.png', 45., w, int(h*0.95), pad_y=0.02)
        wa = np.clip((wa - .22)/.35, 0, 1)
        wh = wc.shape[0]
        src = wc[:int(wh*0.72)]
        sa = wa[:int(wh*0.72)]
        sh_h = src.shape[0]
        y0 = h - sh_h
        na = sa + alpha[y0:h]*(1. - sa)
        m = na > 1e-4
        c[y0:h][m] = (src[m]*sa[m, None] + c[y0:h][m]*alpha[y0:h][m, None]*(1. - sa[m, None]))/na[m, None]
        alpha[y0:h] = na
    for _ in range(4):
        fx = int(rng.uniform(w*0.18, w*0.82))
        fy = int(rng.uniform(h*0.34, h*0.66))
        if alpha[fy, fx] > 0.5:
            rr = 3 if not broadleaf else 4
            yy, xx = np.ogrid[-rr:rr+1, -rr:rr+1]
            disk = xx*xx + yy*yy <= rr*rr
            fcol = np.array([.74, .72, .62], np.float32) if not broadleaf else np.array([.76, .64, .18], np.float32)
            c[fy-rr:fy+rr+1, fx-rr:fx+rr+1][disk] = fcol
            alpha[fy-rr:fy+rr+1, fx-rr:fx+rr+1][disk] = np.maximum(alpha[fy-rr:fy+rr+1, fx-rr:fx+rr+1][disk], 0.95)
    alpha = np.clip((alpha - .12)/.38, 0, 1)
    c, a = art.bleed(c, alpha)
    return c, a


def _mute_srgb(rgb, lin_scale, sat=0.80):
    """Tone down bright photo decals in linear space so they match the town's natural linear albedos."""
    lin = linear(np.clip(rgb, 0, 1))
    y = (lin@np.array([.213, .715, .072], np.float32))[..., None]
    lin = y + (lin - y)*sat
    lin = lin*np.asarray(lin_scale, np.float32)
    return srgb(lin)


def build_ground_edge():
    """Build ONE 1024x1024 RGBA colour + shape atlas ('ground_edge') with 8 px transparent gutters."""
    col = np.zeros((N, N, 4), np.float32)
    shp = np.zeros((N, N, 4), np.float32)
    shp[..., 0], shp[..., 1], shp[..., 2], shp[..., 3] = .5, .5, .86, 1.0
    g = 8

    def paste(key, rgb, a, bump=0.75, rough=0.86):
        x0, y0, x1, y1 = EDGE_CELLS[key]
        w, h = x1 - x0 - 2*g, y1 - y0 - 2*g
        assert rgb.shape[:2] == (h, w) and a.shape == (h, w), (key, rgb.shape, (h, w))
        grey = rgb@np.array([.30, .55, .15], np.float32)
        high = np.clip(.76 + (grey - ndi.gaussian_filter(grey, 3.))*1.6, .2, 1.)
        s = textures.bumps(high, bump, rough, .72 + .28*high)
        s[..., 2] = rough
        pad_c = np.pad(rgb, ((g, g), (g, g), (0, 0)), mode='edge')
        pad_a = np.pad(a, ((g, g), (g, g)), mode='constant', constant_values=0.)
        pad_s = np.pad(s, ((g, g), (g, g), (0, 0)), mode='edge')
        col[y0:y1, x0:x1, :3] = pad_c
        col[y0:y1, x0:x1, 3] = pad_a
        shp[y0:y1, x0:x1] = pad_s

    c, a = _make_grit_strip(512 - 2*g, 512 - 2*g)
    paste('grit_strip', _mute_srgb(c, (.80, .80, .78), sat=0.75), a, bump=0.95, rough=0.92)
    c, a = _make_leaf_strip(512 - 2*g, 512 - 2*g)
    paste('leaf_strip', _mute_srgb(c, (.76, .74, .70), sat=0.82), a, bump=0.85, rough=0.78)
    c, a = _straighten_diagonal('job_s_cx_ground/art/weeds_joint.png', 45., 512 - 2*g, 256 - 2*g, pad_y=0.04)
    paste('weed_strip', _mute_srgb(c, (.42, .44, .36), sat=0.68), a, bump=0.70, rough=0.84)
    c, a = _straighten_diagonal('job_s_cx_ground/art/moss_edge.png', -38., 512 - 2*g, 256 - 2*g, pad_y=0.04)
    paste('moss_strip', _mute_srgb(c, (.46, .48, .38), sat=0.70), a, bump=0.75, rough=0.90)
    c, a = _make_tuft_card(512 - 2*g, 256 - 2*g, broadleaf=False, seed=601)
    paste('tuft_grass', _mute_srgb(c, (.58, .62, .52), sat=0.76), a, bump=0.45, rough=0.86)
    c, a = _make_tuft_card(512 - 2*g, 256 - 2*g, broadleaf=True, seed=602)
    paste('tuft_weed', _mute_srgb(c, (.48, .50, .42), sat=0.70), a, bump=0.45, rough=0.84)
    return col, shp


# ------------------------------------------------------------------------------------------------- geometry & decals

def _tri_planes(p):
    """Return (origin_xz, origin_y, normal) for world-space triangles (N, 3, 3)."""
    n = np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0])
    sgn = np.where(n[:, 1] >= 0, 1., -1.)
    l = np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-8)
    n = n * (sgn[:, None] / l)
    return p[:, 0, [0, 2]], p[:, 0, 1], n


class FloorDeck:
    """Fast world-unit (x, z) triangle spatial index with exact plane height lookup."""
    def __init__(self, pts, mats):
        self.p = pts
        self.mat = mats
        self.polys = sh.polygons(pts[:, :, [0, 2]])
        self.tree = sh.STRtree(self.polys)
        self.o_xz, self.o_y, self.n = _tri_planes(pts)

    def height_at(self, xy, idx=None):
        if idx is None:
            idx = self.tree.nearest(sh.points(xy))
        o_xz, o_y, n = self.o_xz[idx], self.o_y[idx], self.n[idx]
        ny = np.where(np.abs(n[:, 1]) < 1e-5, 1., n[:, 1])
        return o_y - np.sum((xy - o_xz)*n[:, [0, 2]], axis=-1)/ny

    def clip_quad(self, quad_poly, allow_mats, min_frac=0.35, min_area=120.):
        """Clip a shapely quad (world xz) to deck triangles of allowed materials.
        Returns list of (points_xyz, normal) polygons, plus total covered area."""
        hits = self.tree.query(quad_poly, predicate='intersects')
        pieces, tot = [], 0.
        for i in hits:
            if self.mat[i] not in allow_mats:
                continue
            if self.n[i, 1] < 0.96:
                continue
            part = self.polys[i].intersection(quad_poly)
            if part.is_empty:
                continue
            geoms = list(part.geoms) if hasattr(part, 'geoms') else [part]
            for g in geoms:
                if g.geom_type != 'Polygon' or g.area < min_area:
                    continue
                xz = np.asarray(g.exterior.coords)[:-1]
                if len(xz) < 3:
                    continue
                ny = max(float(self.n[i, 1]), 1e-5)
                y = self.o_y[i] - ((xz - self.o_xz[i]) @ self.n[i, [0, 2]])/ny
                pieces.append((np.column_stack((xz[:, 0], y, xz[:, 1])), self.n[i]))
                tot += g.area
        if tot < quad_poly.area * min_frac:
            return [], 0.
        return pieces, tot


class GroundPass:
    """Town-wide round-5 ground geometry & decal pass (edging, lawn wear, tufts, repairs, gullies, kerb/wall debris)."""

    def __init__(self, head, sec, names):
        self.head = head
        self.sec = sec
        self.names = names
        self.ids = {n: i for i, n in enumerate(names)}
        self.mesh = np.frombuffer(sec[b'MESH'], MESH).copy()
        self.chunks = np.frombuffer(sec[b'CHNK'], CHNK).copy()
        self.ix = np.frombuffer(sec[b'INDX'], '<u4')
        self.vert = np.frombuffer(sec[b'VERT'], VERTEX).copy()
        self.surf = np.frombuffer(sec[b'SURF'], 'u1').reshape(2048, 2048)
        self.hght = np.frombuffer(sec[b'HGHT'], '<i2').reshape(1025, 1025)
        self.facd = np.frombuffer(sec[b'FACD'], FACADE)
        self.grid = np.frombuffer(sec[b'GRID'], '<u2')
        self.th = np.frombuffer(sec[b'THNG'], THING)
        self.pnam = sec[b'PNAM'].decode().split('\0')
        self.side = head[1]//head[2]
        self.mids = np.array([[(i+.5)*head[2]*S, head[5], (j+.5)*head[2]*S]
                              for i in range(self.side) for j in range(self.side)])
        self.chunk_kd = cKDTree(self.mids[:, [0, 2]])
        self.new = defaultdict(list)       # chunk_k -> list of (VERTEX array, tri_idx (M,3))
        self.drop = defaultdict(set)       # chunk_k -> set of local tri indices to replace (subdivided grass)
        self.stats = Counter()
        self.rng = np.random.default_rng(202605)

        # Decal UV boxes: name -> (mat_id, u0, v0_top, du, dv, default_size_units)
        self.taps = {}
        for name, page, xy, side_px, sz in art.prints():
            if page in self.ids:
                u0, v0 = (xy[0] + 8.5)/N, (xy[1] + 8.5)/N
                sp = (side_px - 17.)/N
                self.taps[name] = (self.ids[page], u0, v0, sp, sp, np.array(sz)*M)
        ge_id = self.ids['ground_edge']
        for name, (x0, y0, x1, y1) in EDGE_CELLS.items():
            self.taps[name] = (ge_id, (x0 + 8.5)/N, (y0 + 8.5)/N, (x1 - x0 - 17.)/N, (y1 - y0 - 17.)/N, np.array([M, M]))

        self._survey()

    def code_at(self, xy):
        i = np.clip((xy[..., 0]/256.).astype(int), 0, 2047)
        j = np.clip((xy[..., 1]/256.).astype(int), 0, 2047)
        return self.surf[i, j]

    def land_y(self, xy):
        u = np.clip(xy[..., 0]/512., 0, 1023.999)
        v = np.clip(xy[..., 1]/512., 0, 1023.999)
        i, j = u.astype(int), v.astype(int)
        a, b = u - i, v - j
        h = self.hght
        return ((1-a)*h[i, j] + a*h[i+1, j])*(1-b) + ((1-a)*h[i, j+1] + a*h[i+1, j+1])*b

    def _survey(self):
        ids = self.ids
        asph_set = {ids['asphalt'], ids['asphalt_old']}
        road_mats = {ids['asphalt'], ids['asphalt_old'], ids['setts']}
        pave_mats = {ids['paving'], ids['yorkstone'], ids['cobbles'], ids['setts'], ids['granite']}
        grass_id, kerb_id, paint_id, steel_id = ids['grass'], ids['kerb'], ids['paintline'], ids['steel']

        road_pts, road_m = [], []
        pave_pts, pave_m = [], []
        grass_pts, grass_m = [], []
        skin_polys = []
        paint_polys = []
        kerb_segs = {}
        patch_pts, gully_pts, cover_pts = [], [], []
        crack_pts = []
        sm0_id = ids.get('street_marks_0', -1)

        # Keep per-chunk grass triangle info for clean crack-free subdivision
        self.grass_chunks = {}

        for k, c in enumerate(self.chunks):
            m = self.mesh[c['mesh']]
            f, n = int(m['first'][0]), int(m['count'][0])
            if not n:
                continue
            tr_local = self.ix[f:f+n].reshape(-1, 3)
            tr = tr_local + m['base']
            v0 = self.vert[tr[:, 0]]
            vm = v0['m']
            ny = v0['n'][:, 1]
            p = self.vert[tr]['p'].astype(float)*2. + self.mids[k]

            # Asphalt / road triangles (split wheel-lane skins uv.y > 1.0 from host deck)
            is_asph = (ny > 110) & np.isin(vm, list(asph_set))
            if is_asph.any():
                uvy = self.vert[tr[is_asph]]['uv'][:, :, 1].mean(1)*(16./65535.) - 8.
                is_skin = (vm[is_asph] == ids['asphalt']) & (uvy > 1.0)
                is_patch = (vm[is_asph] == ids['asphalt']) & (uvy > -1.01) & (uvy <= 1.0)
                if is_skin.any():
                    skin_polys.append(p[is_asph][is_skin][:, :, [0, 2]])
                if is_patch.any():
                    patch_pts.append(p[is_asph][is_patch][:, :, [0, 2]].mean(1))
                host = ~is_skin & ~is_patch
                if host.any():
                    road_pts.append(p[is_asph][host])
                    road_m.append(vm[is_asph][host])

            # Setts on road vs paving (raised sett channel has ao <= 205, skip it for decals)
            is_setts = (ny > 115) & (vm == ids['setts']) & (v0['ao'] > 205)
            if is_setts.any():
                mid_s = p[is_setts][:, :, [0, 2]].mean(1)
                on_rd = (self.code_at(mid_s) & 8) != 0
                if on_rd.any():
                    road_pts.append(p[is_setts][on_rd])
                    road_m.append(vm[is_setts][on_rd])
                if (~on_rd).any():
                    pave_pts.append(p[is_setts][~on_rd])
                    pave_m.append(vm[is_setts][~on_rd])

            # Other paving
            is_pv = (ny > 115) & np.isin(vm, list(pave_mats - {ids['setts']}))
            if is_pv.any():
                pave_pts.append(p[is_pv])
                pave_m.append(vm[is_pv])

            # Grass
            is_gr = (ny > 100) & (vm == grass_id)
            if is_gr.any():
                gr_idx = np.flatnonzero(is_gr)
                grass_pts.append(p[gr_idx])
                grass_m.append(vm[gr_idx])
                self.grass_chunks[k] = (gr_idx, tr[gr_idx], p[gr_idx])

            # Paintlines
            is_pt = vm == paint_id
            if is_pt.any():
                paint_polys.append(p[is_pt][:, :, [0, 2]])

            # Existing steel gullies & covers
            is_st = vm == steel_id
            if is_st.any():
                uvy = v0['uv'][is_st, 1]*(16./65535.) - 8.
                gul = (uvy > -7.1) & (uvy < -5.0)
                cov = (uvy >= -5.0) & (uvy < -3.0)
                if gul.any():
                    gully_pts.append(p[is_st][gul][:, :, [0, 2]].mean(1))
                if cov.any():
                    cover_pts.append(p[is_st][cov][:, :, [0, 2]].mean(1))

            # Existing crack decals in street_marks_0 (cells 7, 8, 9)
            if sm0_id >= 0:
                is_sm0 = vm == sm0_id
                if is_sm0.any():
                    su = self.vert[tr[is_sm0]]['uv'].mean(1)*(16./65535.) - 8.
                    cx = np.clip((su[:, 0]*4).astype(int), 0, 3)
                    cy = np.clip(((1. - su[:, 1])*4).astype(int), 0, 3)
                    cell = cy*4 + cx
                    is_cr = np.isin(cell, [7, 8, 9])
                    if is_cr.any():
                        crack_pts.append(p[is_sm0][is_cr][:, :, [0, 2]].mean(1))

            # Kerb vertical risers
            is_kb = (vm == kerb_id) & (ny == 0)
            if is_kb.any():
                kp = p[is_kb][:, :, [0, 2]]
                kn = v0['n'][is_kb][:, [0, 2]].astype(float)/127.
                for tri_xz, nrm in zip(kp, kn):
                    # Extract the two distinct plan endpoints of this vertical riser triangle
                    pts_u = np.unique(np.rint(tri_xz/2.)*2., axis=0)
                    if len(pts_u) != 2:
                        continue
                    a, b = pts_u[0], pts_u[1]
                    if np.hypot(b[0]-a[0], b[1]-a[1]) < 40.:
                        continue
                    key = (tuple(a), tuple(b)) if (a[0], a[1]) <= (b[0], b[1]) else (tuple(b), tuple(a))
                    kerb_segs[key] = (a, b, unit2(nrm))

        self.road_deck = FloorDeck(np.concatenate(road_pts), np.concatenate(road_m))
        self.pave_deck = FloorDeck(np.concatenate(pave_pts), np.concatenate(pave_m))
        self.grass_deck = FloorDeck(np.concatenate(grass_pts), np.concatenate(grass_m))
        self.skin_tree = sh.STRtree(sh.polygons(np.concatenate(skin_polys))) if skin_polys else sh.STRtree([])
        self.paint_tree = sh.STRtree(sh.polygons(np.concatenate(paint_polys))) if paint_polys else sh.STRtree([])
        self.patch_kd = cKDTree(np.concatenate(patch_pts)) if patch_pts else None
        self.gully_pts = list(np.concatenate(gully_pts)) if gully_pts else []
        self.cover_pts = list(np.concatenate(cover_pts)) if cover_pts else []
        self.crack_kd = cKDTree(np.concatenate(crack_pts)) if crack_pts else None

        # Merge kerb risers into continuous polylines
        segs = [(a, b) for a, b, _ in kerb_segs.values()]
        self.kerb_runs = list(sh.get_parts(sh.line_merge(sh.multilinestrings(segs)))) if segs else []
        # Trees
        t_names = np.array([self.pnam[int(t['mesh'])-self.head[3]] if 0 <= int(t['mesh'])-self.head[3] < len(self.pnam) else '' for t in self.th])
        t_mask = np.char.startswith(t_names, 'tree_') & (self.th['far'] > 0)
        self.tree_xy = self.th['p'][t_mask][:, [0, 2]].astype(float)
        self.tree_kd = cKDTree(self.tree_xy) if len(self.tree_xy) else None

        # Doorway keep-out zones so we never put weeds/leaves across a door threshold
        f = self.facd
        door_polys = []
        door_mods = {i for i, n in enumerate(facade.NAMES) if 'door' in n}
        shop_mods = {i for i, n in enumerate(facade.NAMES) if 'shop' in n}
        for row in f:
            cols = int(row['cols'])
            if cols <= 0:
                continue
            mods = self.grid[row['grid']:][:cols]
            u = row['along'].astype(float)
            v = np.array([u[1], -u[0]])
            cw = float(row['cell'][0])
            o = row['o'][[0, 2]].astype(float)
            for j, md in enumerate(mods):
                if int(md) in door_mods:
                    is_shop = int(md) in shop_mods
                    c_pt = o + u*((j + .5 + (is_shop*(.5 - 281./2048.)))*cw)
                    quad = np.array([c_pt - u*300 - v*40, c_pt + u*300 - v*40, c_pt + u*300 + v*480, c_pt - u*300 + v*480])
                    door_polys.append(sh.Polygon(quad))
        self.door_tree = sh.STRtree(door_polys) if door_polys else sh.STRtree([])

        # Building footprints (PRSM) for detecting lawn-side wall bases
        pr = np.frombuffer(self.sec[b'PRSM'], [('first', '<u4'), ('count', '<u4'), ('lo', '<f4'), ('hi', '<f4')])
        ring = np.frombuffer(self.sec[b'RING'], '<f4').reshape(-1, 2)
        b_polys = [sh.Polygon(ring[int(r['first']):int(r['first'])+int(r['count'])])
                   for r in pr if r['count'] >= 3 and r['hi'] > r['lo'] + 280]
        self.wall_tree = sh.STRtree(b_polys) if b_polys else sh.STRtree([])
        print(f'survey: road={len(self.road_deck.p)} pave={len(self.pave_deck.p)} grass={len(self.grass_deck.p)} '
              f'kerb_runs={len(self.kerb_runs)} trees={len(self.tree_xy)}', flush=True)

    def _chunk_of(self, pt_xz):
        return int(self.chunk_kd.query(pt_xz)[1])

    def _emit_poly(self, pts, normal, mat_id, uv_float, ao=255, chunk_k=None, double_sided=False):
        if len(pts) < 3:
            return False
        k = self._chunk_of(pts.mean(0)[[0, 2]]) if chunk_k is None else chunk_k
        p = np.rint((pts - self.mids[k])/2.)
        if np.abs(p).max() > 32767:
            return False
        v = np.zeros(len(p), VERTEX)
        v['p'] = p
        n_norm = normal/max(float(np.linalg.norm(normal)), 1e-8)
        v['n'] = np.rint(n_norm*127.)
        v['ao'] = ao
        v['m'] = mat_id
        v['uv'] = np.rint(np.clip(uv_float/16. + .5, 0., 1.)*65535.)
        tri = np.array([(0, i, i+1) for i in range(1, len(p)-1)], dtype=np.int32)
        cr = np.cross(p[tri[:, 1]] - p[0], p[tri[:, 2]] - p[0]) @ n_norm
        tri[cr > 0] = tri[cr > 0, ::-1]
        valid = np.abs(cr) > .4
        if not valid.any():
            return False
        t = tri[valid]
        if double_sided:
            t = np.vstack([t, t[:, ::-1]])
        self.new[k].append((v, t))
        return True

    def _uv_of(self, tap_name, ab):
        """Map local [0,1]^2 coordinates ab (ab[:,1]=0 top of cell, 1 bottom) to vertex UV in [-8,8]."""
        mat_id, u0, v0, du, dv, _ = self.taps[tap_name]
        u = u0 + np.clip(ab[:, 0], 0., 1.)*du
        v = 1.0 - (v0 + np.clip(ab[:, 1], 0., 1.)*dv)
        return mat_id, np.column_stack((u, v))

    def _stamp_decal(self, tap_name, pos, along, across, w_u, h_u, deck, allow_mats,
                     lift=3., min_frac=0.40, flip_u=False, check_paint=False, tight_box=None):
        """Stamp an oriented decal quad clipped cleanly onto deck triangles."""
        c0 = pos - along*(w_u*.5)
        c1 = pos + along*(w_u*.5)
        q = np.array([c0, c1, c1 + across*h_u, c0 + across*h_u])
        quad = sh.Polygon(q)
        if check_paint and len(self.paint_tree.query(quad if tight_box is None else tight_box, predicate='intersects')):
            return False
        pieces, tot = deck.clip_quad(quad, allow_mats, min_frac=min_frac)
        if not pieces:
            return False
        # Height sanity check (never bridge a kerb drop)
        ys = np.concatenate([pts[:, 1] for pts, _ in pieces])
        if np.ptp(ys) > max(32., 0.18*max(w_u, h_u)):
            return False
        skin = 3. if (deck is self.road_deck and len(self.skin_tree.query(quad, predicate='intersects'))) else 0.
        ok = False
        for pts, nrm in pieces:
            xz = pts[:, [0, 2]]
            ab_u = ((xz - c0) @ along)/max(w_u, 1e-6)
            if flip_u:
                ab_u = 1.0 - ab_u
            ab_v = ((xz - c0) @ across)/max(h_u, 1e-6)
            mat_id, uv = self._uv_of(tap_name, np.column_stack((ab_u, ab_v)))
            p3 = pts.copy()
            p3[:, 1] += lift + skin
            if self._emit_poly(p3, nrm, mat_id, uv):
                ok = True
        if ok:
            self.stats['decal_' + tap_name] += 1
        return ok

    def _stamp_reinstatement(self, pos, along, across, w_u, h_u, allow_mats):
        """Stamp a procedural rectangular asphalt trench repair (tile=3 -> glossy dark bitumen band)."""
        hw, hh = w_u*.5, h_u*.5
        q = np.array([pos - along*hw - across*hh, pos + along*hw - across*hh,
                      pos + along*hw + across*hh, pos - along*hw + across*hh])
        quad = sh.Polygon(q)
        if len(self.paint_tree.query(quad.buffer(110.), predicate='intersects')):
            return False
        pieces, tot = self.road_deck.clip_quad(quad, allow_mats, min_frac=0.92)
        if not pieces:
            return False
        ys = np.concatenate([pts[:, 1] for pts, _ in pieces])
        if np.ptp(ys) > max(28., 0.14*max(w_u, h_u)):
            return False
        skin = 3. if len(self.skin_tree.query(quad, predicate='intersects')) else 0.
        asph_id = self.ids['asphalt']
        ok = False
        for pts, nrm in pieces:
            xz = pts[:, [0, 2]]
            # tile=3 maps local [-1, 1] x [-1, 1] directly into v_uv
            u = ((xz - pos) @ along)/max(hw, 1e-6)
            v = ((xz - pos) @ across)/max(hh, 1e-6)
            p3 = pts.copy()
            p3[:, 1] += 4. + skin
            if self._emit_poly(p3, nrm, asph_id, np.column_stack((u, v))):
                ok = True
        if ok:
            self.stats['road_reinstatements'] += 1
        return ok

    def _emit_tuft(self, tap_name, pos_xz, y, width_u, height_u, yaw, tilt=0.0, cross=True):
        """Emit a double-sided upright (or slightly tilted) grass/weed tuft card rooted 1.5 cm into ground."""
        angles = (yaw, yaw + math.pi*0.5 + self.rng.uniform(-0.3, 0.3)) if cross else (yaw,)
        ok = False
        for ang in angles:
            d = np.array([math.cos(ang), math.sin(ang)])
            side = np.array([-d[1], d[0]])
            hw = width_u*0.5
            p_bl = np.array([pos_xz[0] - d[0]*hw, y - 6., pos_xz[1] - d[1]*hw])
            p_br = np.array([pos_xz[0] + d[0]*hw, y - 6., pos_xz[1] + d[1]*hw])
            shift = side*(tilt*height_u)
            p_tr = np.array([pos_xz[0] + d[0]*hw + shift[0], y + height_u, pos_xz[1] + d[1]*hw + shift[1]])
            p_tl = np.array([pos_xz[0] - d[0]*hw + shift[0], y + height_u, pos_xz[1] - d[1]*hw + shift[1]])
            pts = np.array([p_bl, p_br, p_tr, p_tl])
            # ab.y = 1 at root bottom, 0 at blade tip top
            ab = np.array([[0., 1.], [1., 1.], [1., 0.], [0., 0.]])
            if self.rng.random() < 0.5:
                ab[:, 0] = 1. - ab[:, 0]
            mat_id, uv = self._uv_of(tap_name, ab)
            # Upward-biased normal so tufts blend naturally with sunlit ground and never turn dark
            nrm = np.array([side[0]*0.25, 0.94, side[1]*0.25])
            if self._emit_poly(pts, nrm, mat_id, uv, ao=245, double_sided=True):
                ok = True
        if ok:
            self.stats['tuft_' + tap_name] += 1
        return ok

    # --------------------------------------------------------------------------------------------- Pass 1: Verges & Lawns
    def verges_and_lawns(self):
        """Concrete edging kerb along grass-to-paving edges, subdivided bare-earth edge/cut-corner wear, and 3D tufts."""
        # 1. Extract exterior boundary edges of all grass triangles across town (quantized to 2 city units)
        g_pts = self.grass_deck.p
        e0 = np.rint(g_pts[:, [0, 1], :][:, :, [0, 2]]/2.)*2.
        e1 = np.rint(g_pts[:, [1, 2], :][:, :, [0, 2]]/2.)*2.
        e2 = np.rint(g_pts[:, [2, 0], :][:, :, [0, 2]]/2.)*2.
        edges = np.concatenate([e0, e1, e2], axis=0)  # (3N, 2, 2)
        # Canonical order per edge so shared interior edges cancel out
        swap = (edges[:, 0, 0] > edges[:, 1, 0]) | ((edges[:, 0, 0] == edges[:, 1, 0]) & (edges[:, 0, 1] > edges[:, 1, 1]))
        edges[swap] = edges[swap, ::-1]
        # Pack into structured view for fast unique count
        key = edges.reshape(-1, 4).astype(np.int64)
        _, first, cnt = np.unique(key, axis=0, return_index=True, return_counts=True)
        bd_edges = edges[first[cnt == 1]]
        lens = np.linalg.norm(bd_edges[:, 1] - bd_edges[:, 0], axis=1)
        bd_edges = bd_edges[lens > 25.]

        # Classify boundary edges: bordering paving vs bordering building walls
        mids = bd_edges.mean(axis=1)
        pave_hits = np.zeros(len(bd_edges), bool)
        pi, _ = self.pave_deck.tree.query(sh.points(mids), predicate='dwithin', distance=130.)
        pave_hits[pi] = True

        # Reject segments where grass lies on BOTH sides (e.g. a narrow garden path stamped over grass)
        pave_segs = []
        for idx in np.flatnonzero(pave_hits):
            a, b = bd_edges[idx]
            d = unit2(b - a)
            n = left2(d)
            m = (a + b)*0.5
            # Check both sides (140 units = 32 cm)
            s_pos = len(self.grass_deck.tree.query(sh.Point(m + n*140.), predicate='intersects')) > 0
            s_neg = len(self.grass_deck.tree.query(sh.Point(m - n*140.), predicate='intersects')) > 0
            if s_pos == s_neg:
                continue
            # Also skip if road lies immediately on the other side (road already has its own kerb!)
            pave_side = m - n*140. if s_pos else m + n*140.
            if (self.code_at(pave_side) & 8) != 0:
                continue
            # Ensure a real paving polygon lies on the non-grass side
            if len(self.pave_deck.tree.query(sh.Point(pave_side), predicate='dwithin', distance=180.)) == 0:
                continue
            pave_segs.append((a, b))

        verge_lines = list(sh.get_parts(sh.line_merge(sh.multilinestrings(pave_segs)))) if pave_segs else []
        print(f'verges: {len(pave_segs)} grass-paving edges -> {len(verge_lines)} polylines', flush=True)

        # 2. Detect convex cut-corners where paving wraps around a grass corner (like 10_backs & 04_station)
        cut_corners = []
        for line in verge_lines:
            if line.length < 300.:
                continue
            simp = line.simplify(120., preserve_topology=False)
            pts = np.asarray(simp.coords)
            closed = np.allclose(pts[0], pts[-1], atol=20.)
            verts = pts[:-1] if closed else pts
            nv = len(verts)
            if nv < 3:
                continue
            rng_i = range(nv) if closed else range(1, nv - 1)
            for i in rng_i:
                p_prev = verts[(i - 1) % nv]
                p_cur = verts[i]
                p_next = verts[(i + 1) % nv]
                v0 = unit2(p_cur - p_prev)
                v1 = unit2(p_next - p_cur)
                dot = float(np.clip(v0 @ v1, -1., 1.))
                turn = math.degrees(math.acos(dot))
                if turn < 24. or turn > 160.:
                    continue
                # Check if the interior bisector lands on grass and exterior lands on paving (convex grass corner!)
                bis = unit2(-v0 + v1)
                in_grass = len(self.grass_deck.tree.query(sh.Point(p_cur + bis*220.), predicate='intersects')) > 0
                out_pave = len(self.pave_deck.tree.query(sh.Point(p_cur - bis*220.), predicate='dwithin', distance=160.)) > 0
                if in_grass and out_pave:
                    cut_corners.append(p_cur)
        self.stats['lawn_cut_corners'] = len(cut_corners)

        # 3. Subdivide border grass triangles cleanly (edge-consistent -> zero T-junctions) and encode UV.y edgeWear
        verge_tree = sh.STRtree(verge_lines) if verge_lines else None
        corner_kd = cKDTree(cut_corners) if cut_corners else None
        if verge_tree is not None:
            self._subdivide_and_wear_grass(verge_lines, verge_tree, corner_kd)

        # 4. Build concrete/stone verge edging kerbs along verge_lines
        kerb_id = self.ids['kerb']
        for line in verge_lines:
            if line.length < 220.:
                continue
            coords = np.asarray(line.simplify(24., preserve_topology=False).coords)
            # Resample long spans so edging follows terrain slope smoothly
            pts_list = [coords[0]]
            for a, b in zip(coords[:-1], coords[1:]):
                seg_l = float(np.hypot(b[0]-a[0], b[1]-a[1]))
                n_sub = max(1, int(math.ceil(seg_l / 900.)))
                for s in range(1, n_sub + 1):
                    pts_list.append(a + (b - a)*(s/n_sub))
            pts = np.asarray(pts_list)
            # Compute smooth heights from grass & paving decks
            ys = self.grass_deck.height_at(pts)
            hw = 30.   # 6.9 cm half-width -> 13.8 cm precast stone/concrete edging block
            top_h = 24.  # 5.5 cm proud of paving/grass so edging reads clearly at street distance
            bot_h = -14.  # 3.2 cm buried into ground
            for i in range(len(pts) - 1):
                a, b = pts[i], pts[i+1]
                seg_l = float(np.hypot(b[0]-a[0], b[1]-a[1]))
                if seg_l < 35.:
                    continue
                mid = (a + b)*0.5
                # Skip if mid falls inside a building or road
                if (self.code_at(mid) & 24) != 0:
                    continue
                d = (b - a)/seg_l
                n = left2(d)
                # Number of precast edging stones (~65 cm each) encoded in UV.x; uv.y=1.5 selects paler edging tone in roadFinish
                stones = max(1., min(12., round((seg_l/M)/0.65)))
                u_end = 0.5*stones
                ya, yb = ys[i], ys[i+1]
                aL, aR = a + n*hw, a - n*hw
                bL, bR = b + n*hw, b - n*hw
                # Top face
                top_pts = np.array([[aL[0], ya+top_h, aL[1]], [bL[0], yb+top_h, bL[1]],
                                    [bR[0], yb+top_h, bR[1]], [aR[0], ya+top_h, aR[1]]])
                uv_top = np.array([[0., 1.5], [u_end, 1.5], [u_end, 1.5], [0., 1.5]])
                self._emit_poly(top_pts, np.array([0., 1., 0.]), kerb_id, uv_top, ao=245)
                # Left riser (+n)
                l_pts = np.array([[aL[0], ya+bot_h, aL[1]], [bL[0], yb+bot_h, bL[1]],
                                  [bL[0], yb+top_h, bL[1]], [aL[0], ya+top_h, aL[1]]])
                uv_side = np.array([[0., 1.5], [u_end, 1.5], [u_end, 1.5], [0., 1.5]])
                self._emit_poly(l_pts, np.array([n[0], 0., n[1]]), kerb_id, uv_side, ao=175)
                # Right riser (-n)
                r_pts = np.array([[bR[0], yb+bot_h, bR[1]], [aR[0], ya+bot_h, aR[1]],
                                  [aR[0], ya+top_h, aR[1]], [bR[0], yb+top_h, bR[1]]])
                self._emit_poly(r_pts, np.array([-n[0], 0., -n[1]]), kerb_id, uv_side, ao=175)
                self.stats['verge_edging_segs'] += 1

        # 5. Place 3D grass/weed tuft cards:
        #    (a) along grass-side wall bases (rank weeds/grass against gable & house plinths!)
        wall_hits = np.zeros(len(bd_edges), bool)
        wi, _ = self.wall_tree.query(sh.points(mids), predicate='dwithin', distance=240.)
        wall_hits[wi] = True
        for idx in np.flatnonzero(wall_hits & ~pave_hits):
            a, b = bd_edges[idx]
            seg_l = float(np.hypot(b[0]-a[0], b[1]-a[1]))
            d = (b - a)/max(seg_l, 1e-6)
            n = left2(d)
            m = (a + b)*0.5
            # Find grass side
            if len(self.grass_deck.tree.query(sh.Point(m + n*110.), predicate='intersects')) == 0:
                n = -n
            n_cards = max(1, int(seg_l / 240.))
            for j in range(n_cards):
                t = (j + self.rng.uniform(0.2, 0.8))/n_cards
                pt = a + (b - a)*t + n*self.rng.uniform(35., 115.)
                if len(self.grass_deck.tree.query(sh.Point(pt), predicate='intersects')) == 0:
                    continue
                y = float(self.grass_deck.height_at(pt[None])[0])
                yaw = math.atan2(d[1], d[0]) + self.rng.uniform(-0.35, 0.35)
                kind = 'tuft_weed' if self.rng.random() < 0.65 else 'tuft_grass'
                self._emit_tuft(kind, pt, y, self.rng.uniform(0.38, 0.56)*M, self.rng.uniform(0.11, 0.21)*M, yaw, tilt=0.18, cross=True)

        #    (b) along grass side of verge edging kerbs (skip worn bare-earth shortcut corners!)
        for line in verge_lines:
            if line.length < 300.:
                continue
            s = self.rng.uniform(180., 520.)
            while s < line.length - 120.:
                p0 = np.asarray(line.interpolate(max(0., s - 30.)).coords[0])
                p1 = np.asarray(line.interpolate(min(line.length, s + 30.)).coords[0])
                pc = np.asarray(line.interpolate(s).coords[0])
                if corner_kd is not None and corner_kd.query(pc)[0] < 560.:
                    s += self.rng.uniform(350., 680.)
                    continue
                d = unit2(p1 - p0)
                n = left2(d)
                if len(self.grass_deck.tree.query(sh.Point(pc + n*110.), predicate='intersects')) == 0:
                    n = -n
                pt = pc + n*self.rng.uniform(55., 135.)
                if len(self.grass_deck.tree.query(sh.Point(pt), predicate='intersects')) > 0 and self.rng.random() < 0.58:
                    y = float(self.grass_deck.height_at(pt[None])[0])
                    yaw = math.atan2(d[1], d[0]) + self.rng.uniform(-0.5, 0.5)
                    kind = 'tuft_weed' if self.rng.random() < 0.45 else 'tuft_grass'
                    self._emit_tuft(kind, pt, y, self.rng.uniform(0.32, 0.48)*M, self.rng.uniform(0.07, 0.14)*M, yaw, tilt=0.10, cross=True)
                s += self.rng.uniform(420., 880.)

        #    (c) scattered natural tuft clumps across urban lawns near paving/streets (breaking up flat green!)
        if verge_tree is not None:
            g_mids = self.grass_deck.p[:, :, [0, 2]].mean(1)
            near_p = np.zeros(len(g_mids), bool)
            ni, _ = verge_tree.query(sh.points(g_mids), predicate='dwithin', distance=10.*M)
            near_p[ni] = True
            v_ab = self.grass_deck.p[:, 1, [0, 2]] - self.grass_deck.p[:, 0, [0, 2]]
            v_ac = self.grass_deck.p[:, 2, [0, 2]] - self.grass_deck.p[:, 0, [0, 2]]
            areas_m2 = 0.5*np.abs(v_ab[:, 0]*v_ac[:, 1] - v_ab[:, 1]*v_ac[:, 0])/(M*M)
            for idx in np.flatnonzero(near_p & (areas_m2 > 0.25)):
                exp_n = areas_m2[idx]*0.20
                n_tufts = min(8, int(exp_n) + (1 if self.rng.random() < (exp_n % 1.0) else 0))
                if n_tufts <= 0:
                    continue
                tri = self.grass_deck.p[idx]
                for _ in range(n_tufts):
                    r1, r2 = self.rng.random(), self.rng.random()
                    if r1 + r2 > 1.:
                        r1, r2 = 1. - r1, 1. - r2
                    p3 = tri[0]*(1.-r1-r2) + tri[1]*r1 + tri[2]*r2
                    pxz = p3[[0, 2]]
                    if corner_kd is not None and corner_kd.query(pxz)[0] < 620.:
                        continue
                    clump = math.sin(pxz[0]*0.0041 + 1.3)*math.cos(pxz[1]*0.0037 - 0.7)
                    if clump < -0.30 and self.rng.random() < 0.75:
                        continue
                    kind = 'tuft_weed' if self.rng.random() < 0.28 else 'tuft_grass'
                    self._emit_tuft(kind, pxz, float(p3[1]), self.rng.uniform(0.36, 0.54)*M,
                                    self.rng.uniform(0.075, 0.14)*M, self.rng.uniform(0, math.tau), cross=True)

    def _subdivide_and_wear_grass(self, verge_lines, verge_tree, corner_kd):
        """Edge-consistent 2-pass subdivision of border grass triangles + vertex UV.y bare-earth wear encoding."""
        # Precompute dense sample points along verge_lines for ultra-fast KDTree distance queries
        edge_pts = []
        for line in verge_lines:
            n_s = max(2, int(math.ceil(line.length / 80.)))
            for t in np.linspace(0., line.length, n_s):
                edge_pts.append(line.interpolate(t).coords[0])
        if not edge_pts:
            return
        edge_kd = cKDTree(np.asarray(edge_pts))

        sub_tris_total = 0
        for k, (gr_idx, tr, pts_w) in self.grass_chunks.items():
            # Check which grass triangles in this chunk are near any verge_line
            lo = pts_w[:, :, [0, 2]].min(1)
            hi = pts_w[:, :, [0, 2]].max(1)
            boxes = sh.box(lo[:, 0] - 900., lo[:, 1] - 900., hi[:, 0] + 900., hi[:, 1] + 900.)
            near_mask = np.zeros(len(gr_idx), bool)
            ni, _ = verge_tree.query(boxes, predicate='intersects')
            near_mask[ni] = True
            if not near_mask.any():
                continue

            # Work in local vertex copies for ALL grass triangles in this chunk that are near a verge (plus immediate neighbors)
            # Mark all grass triangles in this chunk to split consistently:
            # Build list of triangles as (3, VERTEX) with world float positions
            v_arr = self.vert[tr]  # (M, 3) VERTEX
            p_arr = pts_w          # (M, 3, 3) float world

            # Perform 2 edge-consistent subdivision passes on grass triangles within 1200 units (~2.8 m) of verge
            cur_v = v_arr
            cur_p = p_arr
            cur_orig = gr_idx  # original local tri index or -1 if already split

            for pass_i in range(2):
                max_len = 520. if pass_i == 0 else 280.  # 1.2 m then 0.65 m
                # Quantized 2D vertex keys (2 city units)
                q = np.rint(cur_p[:, :, [0, 2]]/2.).astype(np.int64)
                # Find edges longer than max_len near a verge line or cut corner
                e_a = q[:, [0, 1, 2]]
                e_b = q[:, [1, 2, 0]]
                pa = cur_p[:, [0, 1, 2]]
                pb = cur_p[:, [1, 2, 0]]
                elens = np.linalg.norm(pb[:, :, [0, 2]] - pa[:, :, [0, 2]], axis=2)
                emids = ((pa + pb)*0.5)[:, :, [0, 2]]
                edists = edge_kd.query(emids.reshape(-1, 2))[0].reshape(-1, 3)
                cdists = corner_kd.query(emids.reshape(-1, 2))[0].reshape(-1, 3) if corner_kd is not None else np.full_like(edists, 1e9)
                want_split = (elens > max_len) & ((edists < 700.) | (cdists < 1150.))
                if not want_split.any():
                    break
                # Collect set of canonical quantized edges to split
                split_set = set()
                ti, ei = np.nonzero(want_split)
                for a_k, b_k in zip(e_a[ti, ei], e_b[ti, ei]):
                    ta, tb = (int(a_k[0]), int(a_k[1])), (int(b_k[0]), int(b_k[1]))
                    split_set.add((ta, tb) if ta <= tb else (tb, ta))

                # Split every triangle in this chunk that contains 1, 2, or 3 split edges
                new_v_list, new_p_list, new_orig_list = [], [], []
                for idx_t in range(len(cur_v)):
                    flags = []
                    for e in range(3):
                        ta = (int(e_a[idx_t, e, 0]), int(e_a[idx_t, e, 1]))
                        tb = (int(e_b[idx_t, e, 0]), int(e_b[idx_t, e, 1]))
                        flags.append(((ta, tb) if ta <= tb else (tb, ta)) in split_set)
                    ns = sum(flags)
                    if ns == 0:
                        new_v_list.append(cur_v[idx_t])
                        new_p_list.append(cur_p[idx_t])
                        new_orig_list.append(cur_orig[idx_t])
                        continue
                    if cur_orig[idx_t] >= 0:
                        self.drop[k].add(int(cur_orig[idx_t]))
                    vv = cur_v[idx_t]
                    pp = cur_p[idx_t]

                    def mid_v(i0, i1):
                        mv = vv[i0].copy()
                        mp = (pp[i0] + pp[i1])*0.5
                        mv['p'] = np.rint((mp - self.mids[k])/2.)
                        mv['ao'] = int((int(vv[i0]['ao']) + int(vv[i1]['ao']))//2)
                        n_avg = vv[i0]['n'].astype(float) + vv[i1]['n'].astype(float)
                        mv['n'] = np.rint(n_avg/max(np.linalg.norm(n_avg), 1e-6)*127.)
                        return mv, mp

                    if ns == 3:
                        m01, p01 = mid_v(0, 1)
                        m12, p12 = mid_v(1, 2)
                        m20, p20 = mid_v(2, 0)
                        for vt, pt in (([vv[0], m01, m20], [pp[0], p01, p20]),
                                       ([m01, vv[1], m12], [p01, pp[1], p12]),
                                       ([m20, m12, vv[2]], [p20, p12, pp[2]]),
                                       ([m01, m12, m20], [p01, p12, p20])):
                            new_v_list.append(np.array(vt, VERTEX))
                            new_p_list.append(np.array(pt, float))
                            new_orig_list.append(-1)
                    elif ns == 1:
                        e = flags.index(True)
                        i0, i1, i2 = e, (e + 1) % 3, (e + 2) % 3
                        m01, p01 = mid_v(i0, i1)
                        for vt, pt in (([vv[i0], m01, vv[i2]], [pp[i0], p01, pp[i2]]),
                                       ([m01, vv[i1], vv[i2]], [p01, pp[i1], pp[i2]])):
                            new_v_list.append(np.array(vt, VERTEX))
                            new_p_list.append(np.array(pt, float))
                            new_orig_list.append(-1)
                    else:  # ns == 2
                        e_un = flags.index(False)
                        # Unsplit edge is (i1, i2); split edges are (i0, i1) and (i2, i0)
                        i1, i2, i0 = e_un, (e_un + 1) % 3, (e_un + 2) % 3
                        m01, p01 = mid_v(i0, i1)
                        m20, p20 = mid_v(i2, i0)
                        for vt, pt in (([vv[i0], m01, m20], [pp[i0], p01, p20]),
                                       ([m01, vv[i1], vv[i2]], [p01, pp[i1], pp[i2]]),
                                       ([m01, vv[i2], m20], [p01, pp[i2], p20])):
                            new_v_list.append(np.array(vt, VERTEX))
                            new_p_list.append(np.array(pt, float))
                            new_orig_list.append(-1)
                cur_v = np.asarray(new_v_list, VERTEX)
                cur_p = np.asarray(new_p_list, float)
                cur_orig = np.asarray(new_orig_list, np.int64)

            # Now encode edgeWear (0..1) into UV.y for all modified / near-border grass triangles!
            # CRITICAL: zero-wear vertices MUST get uv[1]=32768 (v_uv.y=0.0), NOT 0 (-8.0), so linear interpolation works!
            flat_xz = cur_p[:, :, [0, 2]].reshape(-1, 2)
            de = edge_kd.query(flat_xz)[0]
            dc = corner_kd.query(flat_xz)[0] if corner_kd is not None else np.full(len(flat_xz), 1e9)
            w_edge = np.clip(1.0 - de/280., 0., 1.)*0.64          # 65 cm worn border strip
            w_corner = np.clip(1.0 - dc/920., 0., 1.)*1.00        # 2.1 m worn bare-earth shortcut corner
            wear = np.maximum(w_edge, w_corner).reshape(-1, 3)

            emit_mask = (cur_orig < 0) | (wear.max(axis=1) > 0.01)
            if not emit_mask.any():
                continue
            for idx_t in np.flatnonzero(emit_mask):
                if cur_orig[idx_t] >= 0:
                    self.drop[k].add(int(cur_orig[idx_t]))
                vt = cur_v[idx_t].copy()
                # Preserve uv[:,0] (vertex tint); encode wear cleanly into [0.0, 1.0] (32768..36864)
                for c_i in range(3):
                    wv = float(wear[idx_t, c_i])
                    vt[c_i]['uv'][1] = int(round((wv/16. + 0.5)*65535))
                self.new[k].append((vt, np.array([[0, 1, 2]], dtype=np.int32)))
                sub_tris_total += 1
        self.stats['grass_border_tris'] = sub_tris_total

    # --------------------------------------------------------------------------------------------- Pass 2: Tar repairs, gullies, manholes, cracks
    def roads(self):
        """Rectangular trench repairs with glossy tar band, kerb gullies every 25-40 m, manholes, and extra cracks."""
        asph_mats = {self.ids['asphalt'], self.ids['asphalt_old']}
        road_mats = {self.ids['asphalt'], self.ids['asphalt_old'], self.ids['setts']}
        tpnt = np.frombuffer(self.sec[b'TPNT'], '<f4').reshape(-1, 3)
        tlan = np.frombuffer(self.sec[b'TLAN'], LANE)

        # Track placed road features so nothing overlaps
        placed_pts = []
        if self.patch_kd is not None:
            placed_pts.extend(self.patch_kd.data.tolist())
        placed_pts.extend([list(p) for p in self.cover_pts])

        # Grid hash for fast dynamic spacing checks (4 m cells)
        used = defaultdict(list)
        for p in placed_pts:
            key = (int(p[0]//(4*M)), int(p[1]//(4*M)))
            used[key].append((np.array(p, float), 1.6*M))

        def is_clear(pos, rad):
            kx, kz = int(pos[0]//(4*M)), int(pos[1]//(4*M))
            for dx in (-1, 0, 1):
                for dz in (-1, 0, 1):
                    for q, r in used[(kx+dx, kz+dz)]:
                        if np.hypot(pos[0]-q[0], pos[1]-q[1]) < rad + r:
                            return False
            return True

        def mark_used(pos, rad):
            used[(int(pos[0]//(4*M)), int(pos[1]//(4*M)))].append((pos.copy(), rad))

        # 1. March along asphalt lanes (and sparse junction connectors) for trench repairs, manholes, and cracks
        for l in tlan:
            if (l['flags'] & 192) or l['length'] < 5.5*M:
                continue
            is_jct = bool(l['kind'])
            pts = tpnt[l['first']:][:l['count'], :2].astype(float)
            if len(pts) < 2:
                continue
            arc = np.r_[0., np.cumsum(np.linalg.norm(np.diff(pts, axis=0), axis=1))]
            total = float(arc[-1])
            if total < 5.5*M:
                continue

            def at(s_val):
                return np.array([np.interp(s_val, arc, pts[:, 0]), np.interp(s_val, arc, pts[:, 1])])

            s = self.rng.uniform(2.0, 6.5 if not is_jct else 9.0)*M
            while s < total - 1.8*M:
                pos = at(s)
                if (self.code_at(pos) & 15) != 8:
                    s += 4.*M
                    continue
                d = unit2(at(min(total, s + 60.)) - at(max(0., s - 60.)))
                n = left2(d)
                off = self.rng.uniform(-0.55, 0.55)*M
                c = pos + n*off
                roll = self.rng.random()
                if roll < 0.46:
                    # Rectangular trench repair (procedural with glossy tar overband)
                    if self.rng.random() < 0.72:
                        w_u = self.rng.uniform(1.8, 3.4)*M
                        h_u = self.rng.uniform(0.85, 1.55)*M
                        al, ac = d, n
                    else:
                        w_u = self.rng.uniform(2.1, 3.2)*M
                        h_u = self.rng.uniform(0.55, 0.85)*M
                        al, ac = n, -d
                    rad = 0.55*max(w_u, h_u)
                    if is_clear(c, rad):
                        if self._stamp_reinstatement(c, al, ac, w_u, h_u, asph_mats):
                            mark_used(c, rad)
                elif roll < 0.66:
                    # Photographic patch_trench or patch_square decal (street_marks_0)
                    if self.rng.random() < 0.55:
                        al = unit2(d + n) if self.rng.random() < 0.6 else unit2(n - d)
                        ac = left2(al)
                        sz = 2.2*M
                        if is_clear(c, 1.1*M):
                            core_dir = unit2(al - ac)
                            core_n = left2(core_dir)
                            tight = sh.Polygon([c - core_dir*1.0*M - core_n*.22*M, c + core_dir*1.0*M - core_n*.22*M,
                                                c + core_dir*1.0*M + core_n*.22*M, c - core_dir*1.0*M + core_n*.22*M])
                            if self._stamp_decal('patch_trench', c - ac*(sz*.5), al, ac, sz, sz,
                                                 self.road_deck, asph_mats, lift=4., min_frac=0.65,
                                                 check_paint=True, tight_box=tight):
                                mark_used(c, 1.1*M)
                    else:
                        sz = self.rng.uniform(0.82, 1.15)*M
                        if is_clear(c, sz*0.65):
                            if self._stamp_decal('patch_square', c - n*(sz*.5), d, n, sz, sz,
                                                 self.road_deck, asph_mats, lift=4., min_frac=0.92, check_paint=True):
                                mark_used(c, sz*0.65)
                elif roll < 0.82:
                    if is_clear(c, 0.7*M):
                        name = 'manhole_round' if self.rng.random() < 0.55 else 'manhole_square'
                        sz = (0.72 if name == 'manhole_round' else 0.80)*M
                        if self._stamp_decal(name, c - n*(sz*.5), d, n, sz, sz,
                                             self.road_deck, road_mats, lift=4., min_frac=0.95, check_paint=True):
                            mark_used(c, 1.2*M)
                            self.cover_pts.append(c)
                else:
                    if self.crack_kd is None or self.crack_kd.query(c)[0] > 11.*M:
                        name = self.rng.choice(['crack_1', 'crack_2', 'crack_web'])
                        sz = float(art.SMALL[name])*M
                        ang = self.rng.uniform(0, math.tau)
                        al = np.array([math.cos(ang), math.sin(ang)])
                        ac = left2(al)
                        if is_clear(c, sz*0.45):
                            if self._stamp_decal(name, c - ac*(sz*.5), al, ac, sz, sz,
                                                 self.road_deck, asph_mats, lift=3., min_frac=0.75, check_paint=True):
                                mark_used(c, sz*0.45)
                s += self.rng.uniform(8.0 if not is_jct else 14.0, 16.5 if not is_jct else 25.0)*M

        # 2. Ensure sunk gullies at asphalt kerbs every 25-40 m (filling gaps like 05_quay & 11_docks!)
        gul_grid = defaultdict(list)
        for p in self.gully_pts:
            gul_grid[(int(p[0]//(22*M)), int(p[1]//(22*M)))].append(np.asarray(p, float))

        def has_gully(pos, dist=22.*M):
            kx, kz = int(pos[0]//(22*M)), int(pos[1]//(22*M))
            for dx in (-1, 0, 1):
                for dz in (-1, 0, 1):
                    for q in gul_grid[(kx+dx, kz+dz)]:
                        if np.hypot(pos[0]-q[0], pos[1]-q[1]) < dist:
                            return True
            return False

        for line in self.kerb_runs:
            if line.length < 3.*M:
                continue
            s = self.rng.uniform(1.0, 4.0)*M
            while s < line.length - 0.8*M:
                p0 = np.asarray(line.interpolate(max(0., s - 80.)).coords[0])
                p1 = np.asarray(line.interpolate(min(line.length, s + 80.)).coords[0])
                pc = np.asarray(line.interpolate(s).coords[0])
                if np.hypot(p1[0]-p0[0], p1[1]-p0[1]) < 120.:
                    s += 2.*M
                    continue
                d = unit2(p1 - p0)
                n = left2(d)
                if (self.code_at(pc + n*140.) & 8) == 0:
                    n = -n
                if (self.code_at(pc + n*140.) & 8) == 0:
                    s += 3.*M
                    continue
                if has_gully(pc, 21.*M):
                    s += 4.*M
                    continue
                sz = 0.50*M
                if self._stamp_decal('gully', pc + n*18., d, n, sz, sz,
                                     self.road_deck, road_mats, lift=4., min_frac=0.85, check_paint=False):
                    gul_grid[(int(pc[0]//(22*M)), int(pc[1]//(22*M)))].append(pc)
                    s += self.rng.uniform(22., 34.)*M
                else:
                    s += 3.*M

    # --------------------------------------------------------------------------------------------- Pass 3: Kerb & Wall foot
    def kerb_and_wall_foot(self):
        """Grit, dry leaves in drifts under trees, and weeds/moss in the angle of kerbs and walls."""
        road_mats = {self.ids['asphalt'], self.ids['asphalt_old'], self.ids['setts']}
        pave_mats = {self.ids['paving'], self.ids['yorkstone'], self.ids['cobbles'], self.ids['setts'], self.ids['granite']}

        # 1. Foot of the kerb (both road gutter side and pavement back-of-kerb crack)
        for line in self.kerb_runs:
            if line.length < 1.5*M:
                continue
            s = self.rng.uniform(0.6, 2.0)*M
            while s < line.length - 0.8*M:
                p0 = np.asarray(line.interpolate(max(0., s - 90.)).coords[0])
                p1 = np.asarray(line.interpolate(min(line.length, s + 90.)).coords[0])
                pc = np.asarray(line.interpolate(s).coords[0])
                if np.hypot(p1[0]-p0[0], p1[1]-p0[1]) < 130.:
                    s += 1.6*M
                    continue
                d = unit2(p1 - p0)
                n = left2(d)
                if (self.code_at(pc + n*140.) & 8) == 0:
                    n = -n
                if (self.code_at(pc + n*140.) & 8) == 0:
                    s += 2.2*M
                    continue
                d_tree = float(self.tree_kd.query(pc)[0]) if self.tree_kd is not None else 1e9
                near_tree = d_tree < 10.5*M

                # Road-side gutter (hug kerb at +12 units out)
                placed_gutter = False
                if near_tree and self.rng.random() < 0.72:
                    w_u = self.rng.uniform(1.3, 2.1)*M
                    h_u = self.rng.uniform(0.48, 0.72)*M
                    placed_gutter = self._stamp_decal('leaf_strip', pc + n*10., d, n, w_u, h_u,
                                                      self.road_deck, road_mats, lift=3., min_frac=0.55,
                                                      flip_u=(self.rng.random() < 0.5))
                elif self.rng.random() < 0.08:
                    w_u = self.rng.uniform(1.1, 1.6)*M
                    h_u = self.rng.uniform(0.40, 0.58)*M
                    placed_gutter = self._stamp_decal('leaf_strip', pc + n*10., d, n, w_u, h_u,
                                                      self.road_deck, road_mats, lift=3., min_frac=0.55,
                                                      flip_u=(self.rng.random() < 0.5))

                if not placed_gutter and self.rng.random() < 0.52:
                    w_u = self.rng.uniform(1.3, 2.2)*M
                    h_u = self.rng.uniform(0.34, 0.48)*M
                    self._stamp_decal('grit_strip', pc + n*8., d, n, w_u, h_u,
                                      self.road_deck, road_mats, lift=3., min_frac=0.50,
                                      flip_u=(self.rng.random() < 0.5))

                # Kerb-gutter angle weeds / moss
                if self.rng.random() < 0.22:
                    w_u = self.rng.uniform(0.85, 1.25)*M
                    h_u = self.rng.uniform(0.22, 0.30)*M
                    kind = 'weed_strip' if self.rng.random() < 0.65 else 'moss_strip'
                    self._stamp_decal(kind, pc + n*6., d, n, w_u, h_u,
                                      self.road_deck, road_mats, lift=4., min_frac=0.50,
                                      flip_u=(self.rng.random() < 0.5))

                # Pavement-side back-of-kerb (kerb stone is ~31 cm wide -> back crack at pc - n*140)
                back_pt = pc - n*142.
                if near_tree and self.rng.random() < 0.55:
                    w_u = self.rng.uniform(1.2, 1.9)*M
                    h_u = self.rng.uniform(0.45, 0.68)*M
                    self._stamp_decal('leaf_strip', back_pt, -d, -n, w_u, h_u,
                                      self.pave_deck, pave_mats, lift=3., min_frac=0.50,
                                      flip_u=(self.rng.random() < 0.5))
                elif self.rng.random() < 0.16:
                    w_u = self.rng.uniform(0.80, 1.15)*M
                    h_u = self.rng.uniform(0.20, 0.28)*M
                    kind = 'weed_strip' if self.rng.random() < 0.60 else 'moss_strip'
                    self._stamp_decal(kind, back_pt, -d, -n, w_u, h_u,
                                      self.pave_deck, pave_mats, lift=3., min_frac=0.50,
                                      flip_u=(self.rng.random() < 0.5))
                s += self.rng.uniform(1.8, 3.4)*M

        # 2. Dry leaf drifts directly around street tree bases on paving
        for txy in self.tree_xy:
            if (self.code_at(txy) & 31) not in (0, 1, 2):
                continue
            for _ in range(int(self.rng.integers(2, 4))):
                ang = self.rng.uniform(0, math.tau)
                al = np.array([math.cos(ang), math.sin(ang)])
                ac = left2(al)
                off = al*self.rng.uniform(0.35, 1.45)*M + ac*self.rng.uniform(-0.6, 0.6)*M
                pt = txy + off
                w_u = self.rng.uniform(1.1, 1.8)*M
                h_u = self.rng.uniform(0.55, 0.85)*M
                self._stamp_decal('leaf_strip', pt, al, ac, w_u, h_u,
                                  self.pave_deck, pave_mats, lift=3., min_frac=0.55,
                                  flip_u=(self.rng.random() < 0.5))

        # 3. Foot of building walls (grit, leaves under trees, weeds & moss in the angle, skipping doors!)
        seen_walls = set()
        shop_door_mods = {i for i, n in enumerate(facade.NAMES) if ('shop' in n or 'door' in n)}
        for f in self.facd:
            cols, rows = int(f['cols']), int(f['rows'])
            if cols <= 0 or rows <= 0:
                continue
            w_tot = cols*float(f['cell'][0])
            if w_tot < 1.6*M:
                continue
            o = f['o'].astype(float)
            d = unit2(f['along'].astype(float))
            n = np.array([d[1], -d[0]])   # outward toward street
            mid_xz = o[[0, 2]] + d*(w_tot*0.5)
            # Only ground-level facades, deduplicated across stacked plinth/ground bands of the same wall
            if abs(o[1] - float(self.land_y(mid_xz))) > 300.:
                continue
            wkey = (int(round(mid_xz[0]/120.)), int(round(mid_xz[1]/120.)), int(round(d[0]*4.)), int(round(d[1]*4.)))
            if wkey in seen_walls:
                continue
            seen_walls.add(wkey)
            # Flank / non-shopfront walls (including gables with bricked-up windows) get richer wall-foot weathering
            cells = self.grid[f['grid']:][:cols*rows]
            blank = not any(int(c_m) in shop_door_mods for c_m in cells)

            s = self.rng.uniform(0.5, 1.4)*M
            while s < w_tot - 0.5*M:
                pc = o[[0, 2]] + d*s
                probe = pc + n*75.
                # Skip doors and roads
                if (self.code_at(probe) & 8) != 0 or len(self.door_tree.query(sh.Point(probe), predicate='dwithin', distance=240.)) > 0:
                    s += 1.6*M
                    continue
                d_tree = float(self.tree_kd.query(probe)[0]) if self.tree_kd is not None else 1e9
                near_tree = d_tree < 10.5*M

                # Check if paving/setts/cobbles sits at the wall foot (account for 10-16 cm brick plinths!)
                plinth = 58. if blank else 32.
                has_pave = len(self.pave_deck.tree.query(sh.Point(pc + n*(plinth + 55.)), predicate='dwithin', distance=130.)) > 0
                if not has_pave:
                    s += 2.2*M
                    continue

                # Grit at wall foot (hugs outer face of plinth)
                p_grit = 0.65 if blank else 0.30
                if self.rng.random() < p_grit:
                    w_u = self.rng.uniform(1.3, 2.2)*M
                    h_u = self.rng.uniform(0.38, 0.52)*M
                    self._stamp_decal('grit_strip', pc + n*plinth, d, n, w_u, h_u,
                                      self.pave_deck, pave_mats, lift=3., min_frac=0.45,
                                      flip_u=(self.rng.random() < 0.5))

                # Dry leaves in sheltered wall foot (especially near trees)
                p_leaf = 0.65 if near_tree else (0.20 if blank else 0.06)
                if self.rng.random() < p_leaf:
                    w_u = self.rng.uniform(1.2, 1.9)*M
                    h_u = self.rng.uniform(0.45, 0.68)*M
                    self._stamp_decal('leaf_strip', pc + n*(plinth + 6.), d, n, w_u, h_u,
                                      self.pave_deck, pave_mats, lift=3., min_frac=0.45,
                                      flip_u=(self.rng.random() < 0.5))

                # Weeds & moss tucked in the wall-to-paving angle
                p_weed = 0.52 if blank else 0.14
                if self.rng.random() < p_weed:
                    w_u = self.rng.uniform(0.85, 1.30)*M
                    h_u = self.rng.uniform(0.24, 0.34)*M
                    kind = 'weed_strip' if self.rng.random() < 0.62 else 'moss_strip'
                    ok = self._stamp_decal(kind, pc + n*(plinth - 4.), d, n, w_u, h_u,
                                           self.pave_deck, pave_mats, lift=4., min_frac=0.45,
                                           flip_u=(self.rng.random() < 0.5))
                    # Small upright weed tuft card growing out of the angle on blank/older walls
                    if ok and blank and self.rng.random() < 0.60:
                        tuft_pt = pc + n*(plinth + 18.)
                        y = float(self.pave_deck.height_at(tuft_pt[None])[0])
                        yaw = math.atan2(d[1], d[0])
                        self._emit_tuft('tuft_weed', tuft_pt, y, self.rng.uniform(0.34, 0.50)*M,
                                        self.rng.uniform(0.09, 0.17)*M, yaw, tilt=0.28, cross=False)
                s += self.rng.uniform(1.6 if blank else 2.2, 3.0 if blank else 4.0)*M

    def finish(self):
        """Merge dropped/replaced grass triangles and all appended chunk geometry into sec VERT/INDX/MESH/CHNK."""
        sec = self.sec
        v_parts = [self.vert.tobytes()]
        ix_parts = [sec[b'INDX']]
        nv = len(self.vert)
        ni = len(self.ix)
        added_tris = 0
        touched_chunks = 0

        for k in range(len(self.chunks)):
            group = self.new.get(k)
            drops = self.drop.get(k)
            if not group and not drops:
                continue
            touched_chunks += 1
            m = self.mesh[self.chunks[k]['mesh']]
            c = self.chunks[k]
            add_v = []
            add_t = []
            local_nv = nv
            if group:
                for row_v, tri_i in group:
                    add_t.append(tri_i.ravel().astype('<u4') + np.uint32(local_nv - int(m['base'])))
                    add_v.append(row_v)
                    local_nv += len(row_v)
                v_cat = np.concatenate(add_v)
                v_parts.append(v_cat.tobytes())
                nv = local_nv
                t_cat = np.concatenate(add_t)
                added_tris += len(t_cat)//3
                # Update chunk & mesh bounding sphere/height
                p_w = v_cat['p'].astype(float)*2. + self.mids[k]
                c['r'] = max(float(c['r']), float(np.linalg.norm(p_w - c['c'], axis=1).max()))
                c['low'] = min(float(c['low']), float(p_w[:, 1].min()))
                c['high'] = max(float(c['high']), float(p_w[:, 1].max()))
                m['r'] = max(float(m['r']), float(np.linalg.norm(p_w - self.mids[k] - m['c'], axis=1).max()))
            else:
                t_cat = np.zeros(0, '<u4')

            spans = {}
            for lod in range(3):
                start, cnt = int(m['first'][lod]), int(m['count'][lod])
                if (start, cnt) not in spans:
                    orig = self.ix[start:start+cnt].reshape(-1, 3)
                    if drops:
                        keep = np.ones(len(orig), bool)
                        d_arr = np.fromiter(drops, dtype=np.int64)
                        d_arr = d_arr[(d_arr >= 0) & (d_arr < len(orig))]
                        keep[d_arr] = False
                        orig = orig[keep]
                    tri = np.concatenate([orig.ravel(), t_cat]) if len(t_cat) else orig.ravel()
                    spans[start, cnt] = (ni, len(tri))
                    ni += len(tri)
                    ix_parts.append(tri.tobytes())
                m['first'][lod], m['count'][lod] = spans[start, cnt]

        sec[b'VERT'] = b''.join(v_parts)
        sec[b'INDX'] = b''.join(ix_parts)
        sec[b'MESH'] = self.mesh.tobytes()
        sec[b'CHNK'] = self.chunks.tobytes()
        print(f'ground2 geometry: touched {touched_chunks} chunks, +{nv - len(self.vert)} verts, +{added_tris} tris', flush=True)
        for k_s, val in sorted(self.stats.items()):
            print(f'  {k_s:26s}: {val}', flush=True)


def main(old, new):
    old, new = Path(old), Path(new)
    if old.resolve() == new.resolve():
        raise ValueError('distinct input and output required')
    head, order, sec = addcar.load(str(old/'city.trc'))
    mt = np.frombuffer(sec[b'MTAB'], '<f4').reshape(-1, 8).copy()
    names = sec[b'MATS'].decode().split('\0')
    tail = names[len(mt):]
    names = names[:len(mt)]
    rows = {r['name']: r for r in art.there(PICTURES)}
    raw = bytearray((old/'city.tex').read_bytes())
    h = list(struct.unpack_from('<8I', raw))
    if h[0] != 0x58455454 or h[1] != N:
        raise SystemExit('not this kind of city.tex')
    n, mips = h[2], h[3]
    look = os.environ.get('GROUND2_LOOK')

    # 1. Replace existing layers in city.tex (setts, cobbles, grass pair, soil)
    replace = []
    for name, (size, courses, seed) in STONES.items():
        i = art.number(sec, name)
        layer = int(mt[i, 0])
        if not int(mt[i, 7]) & art.BEDS or not 0 <= layer < n:
            raise SystemExit(name+' is not a photographed material in this town')
        c, s = lay(name, rows[name], size, courses, seed)
        if look:
            Path(look).mkdir(parents=True, exist_ok=True)
            image(c).save(Path(look)/(name+'_colour.png'))
            Image.fromarray((np.clip(s[..., 3], 0, 1)*255).astype(np.uint8)).save(Path(look)/(name+'_height.png'))
        replace.append((layer, c, s))
        mt[i, 1] = 1/(size*art.M)
        print(name, 'material', i, 'layer', layer, 'metres', size, 'stone', round(size/courses*100, 1), 'cm high', flush=True)
    for name, spec in NATURAL.items():
        i = art.number(sec, name)
        base_layer = int(mt[i, 0])
        for k, (rel, alb, con, sat, bump, rlo, rhi) in enumerate(spec):
            layer = base_layer + k
            if not 0 <= layer < n:
                raise SystemExit(f'{name}+{k} layer out of range')
            c, s = grade_ground(rel, alb, con, sat, bump, (rlo, rhi))
            replace.append((layer, c, s))
    for name, tone in TONES.items():
        mt[art.number(sec, name), 4:7] = tone

    # 2. Append ONE new layer 'ground_edge' (1024x1024 colour + shape = 2.8 MB)
    ge_c, ge_s = build_ground_edge()
    if look:
        Path(look).mkdir(parents=True, exist_ok=True)
        image(ge_c).save(Path(look)/'ground_edge_colour.png')
    if 'ground_edge' in names:
        ge_i = names.index('ground_edge')
        ge_layer = int(mt[ge_i, 0])
        replace.append((ge_layer, ge_c, ge_s))
        append = []
    else:
        ge_layer = n
        names.append('ground_edge')
        mt = np.vstack([mt, np.array([[ge_layer, 1., 1., 0., 1., 1., 1., 32769.]], '<f4')])
        append = [(ge_c, ge_s)]
    if len(mt) > 255 or n + len(append) > 512:
        raise SystemExit('city.tex/MTAB tables full')

    # 3. Encode & write city.tex atomically
    all_c = [image(c) for _, c, _ in replace] + [image(c) for c, _ in append]
    all_s = [image(s) for _, _, s in replace] + [image(s) for _, s in append]
    enc_c = encode(all_c, TEXCONV, True)
    enc_s = encode(all_s, TEXCONV, False)
    n_rep = len(replace)
    out_chunks = []
    at = 32
    for q in (enc_c, enc_s):
        for m_lvl in range(mips):
            size = max(1, (N >> m_lvl)+3 >> 2)**2*16
            slab = bytearray(raw[at:at+n*size])
            for idx, (layer, _, _) in enumerate(replace):
                p = q[idx][m_lvl]
                if len(p) != size:
                    raise ValueError('mip size')
                slab[layer*size:(layer+1)*size] = p
            out_chunks.append(bytes(slab))
            for idx in range(len(append)):
                out_chunks.append(q[n_rep+idx][m_lvl])
            at += n*size
    tail_tex = bytes(raw[at:])
    h[2] = n + len(append)
    payload = struct.pack('<8I', *h) + b''.join(out_chunks) + tail_tex
    if len(payload) > 330000000:
        raise ValueError('city.tex exceeds 330 MB')
    new.mkdir(parents=True, exist_ok=True)
    tmp_tex = new/'city.tex.part'
    tmp_tex.write_bytes(payload)
    os.replace(tmp_tex, new/'city.tex')
    print(f'city.tex: {h[2]} layers (added {len(append)}, replaced {n_rep}), {len(payload)>>20} MB', flush=True)

    # 4. Update MTAB/MATS and run geometry/decal passes into city.trc
    sec[b'MTAB'] = mt.astype('<f4').tobytes()
    sec[b'MATS'] = '\0'.join(names+tail).encode()
    gp = GroundPass(head, sec, names)
    gp.verges_and_lawns()
    gp.roads()
    gp.kerb_and_wall_foot()
    gp.finish()

    tmp_trc = new/'city.trc.part'
    addcar.save(str(tmp_trc), head, order, sec)
    os.replace(tmp_trc, new/'city.trc')
    print('fit_s_ground2 done.', flush=True)


if __name__ == '__main__':
    main(*sys.argv[1:3])
