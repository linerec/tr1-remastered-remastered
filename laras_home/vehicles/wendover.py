"""Wendover 2000 Four-Door Saloon (slot 139) & Westborough Hackney Taxi (slot 137) + burnt shell (slot 58).

Round 3 Blender Catmull-Clark subdivided upright early-1990s 3-box four-door family saloon:
  - Faithfully matches vart/art/wendover/ L1-L7 (L=1820, W_body=640, W_mirrors=716, H=562,
    WB=1120, Track=596, R_tyre=134, R_rim=92, sill h=76):
    * Crisp distinct 3-box saloon profile: gently sloping bonnet, upright-ish windscreen,
      long flatter saloon roof (z=-355..+115), crisp rear window, and separate horizontal boot deck.
    * Lower beltline (h=368) with tall airy 4-door side windows (h=370..532), crisp wide roof
      cant-rails (zero coupe bubble dome), bold black B-pillar, broad body-colour C-pillar with
      triangular quarterlight, and clearly visible front & rear door panel shut-lines.
    * Flat, full-width upright front face housing a 3D slatted chrome-rimmed grille squarely
      between flush clear rectangular headlamps & wrap-around amber corner indicators.
    * Continuous matte-black wrap-around bumper/door rub-strip (split at B-pillar), wrap-around
      tri-colour rear tail lamps, bright 5-spoke silver alloys & RHD saloon cockpit interior.
  - 32 depth-first bones (bone 31 amber TAXI roof sign populated ONLY on WBCAB.TRM, empty on WBSALOON.TRM).
"""
from __future__ import annotations

import math
from pathlib import Path
import tempfile
from typing import Dict, List, Optional, Tuple

import numpy as np

from common import (
    CarMesh,
    ClassicBuilder,
    P,
    SH_GLASS,
    SH_MATTE,
    SH_METAL,
    SH_PAINT,
    TEX_BODY,
    TEX_GLASS,
    TEX_INTERIOR,
    TEX_WHEEL,
    add_bare_scorched_rim,
    add_bolstered_seat,
    add_engine_bay_block,
    add_steering_wheel,
    add_wheel_assembly,
    bar_between,
    bevel_box,
    cylinder,
    grid_mesh,
    quad_patch,
    rot_axis,
    run_subsurf_hulls,
    surface_patch,
    tube_path,
)
from rig_manifest import WENDOVER_SALOON, WENDOVER_TAXI, VehicleRigSpec
from textures import BODY_UV, DAMAGE_UV, GLASS_LIGHTS_UV, INTERIOR_UV


def _uv_table() -> Dict[str, List[float]]:
    tbl = {k: list(v) for k, v in BODY_UV.items()}
    for k, v in GLASS_LIGHTS_UV.items():
        tbl[k] = list(v)
    return tbl


def hull_spec(taxi: bool = False) -> dict:
    """Blueprint-traced Catmull-Clark quad cage for an upright early-1990s 3-box four-door family saloon."""
    # Cross-section ring K=9 on +X half:
    # [0:bot_c, 1:sill_in, 2:sill_out, 3:lo_flank, 4:rub_waist, 5:belt_ledge, 6:mid_glass, 7:roof_rail, 8:top_c]
    # Crisp saloon shoulder crease at idx 5 (h=368) and crisp flatter roof cant-rail at idx 7 (x=242, h=548)
    # prevent Catmull-Clark from turning the greenhouse into a bubble coupe dome!
    stations = [
        # Upright flat rear fascia & separate horizontal 3-box boot deck (z = -898..-635)
        dict(z=-898, crease=0.52, z_curve=[6, 6, 4, 2, 0, -2, -3, -4, -4], pts=[
            [0, 128], [168, 128], [254, 134], [282, 198], [286, 246], [278, 336], [256, 386], [206, 394], [0, 396]]),
        dict(z=-845, crease=0.32, pts=[
            [0, 102], [216, 102], [298, 108], [314, 184], [318, 246], [310, 344], [296, 396], [248, 404], [0, 408]]),
        # Crisp 3-box rear boot/C-pillar junction (z = -638, crease=0.65 -> unmistakable flat boot deck!)
        dict(z=-638, crease=0.65, pts=[
            [0, 78], [244, 78], [308, 86], [318, 174], [322, 246], [314, 362], [300, 404], [254, 410], [0, 414]]),
        # Clean C-pillar / flat-sloped rear window mid-station (z = -500)
        dict(z=-500, crease=0.0, pts=[
            [0, 74], [246, 74], [310, 82], [320, 174], [324, 246], [314, 366], [284, 444], [248, 482], [0, 492]]),
        # Long, wide, flatter 4-door saloon roof (z = -355..-120..+112; crisp cant-rails, zero bubble!)
        # Tumblehome roof_rail X=228 matches L2 Front Elevation silhouette >= 0.915!
        dict(z=-355, crease=0.52, pts=[
            [0, 74], [244, 74], [308, 82], [318, 174], [322, 246], [314, 368], [276, 456], [228, 544], [0, 554]]),
        dict(z=-120, crease=0.0, pts=[
            [0, 74], [244, 74], [308, 82], [318, 174], [322, 246], [314, 368], [276, 456], [228, 546], [0, 556]]),
        dict(z=112, crease=0.52, pts=[
            [0, 74], [246, 74], [310, 82], [320, 174], [324, 246], [314, 366], [276, 454], [228, 538], [0, 548]]),
        # Fairly upright crisp A-pillar / windscreen mid-station (z = +240)
        dict(z=240, crease=0.0, pts=[
            [0, 74], [248, 74], [310, 82], [320, 172], [324, 244], [314, 362], [282, 422], [238, 464], [0, 474]]),
        # Crisp 3-box windscreen cowl / base of saloon bonnet (z = +368, crease=0.65!)
        dict(z=368, crease=0.65, pts=[
            [0, 74], [248, 74], [310, 82], [320, 170], [324, 242], [314, 356], [294, 386], [232, 394], [0, 400]]),
        # Full-width gently sloping bonnet & softly rounded early-1990s front wings (z = +550, +725, +838)
        dict(z=550, crease=0.0, pts=[
            [0, 74], [248, 74], [310, 82], [322, 170], [326, 238], [314, 336], [294, 362], [222, 368], [0, 374]]),
        dict(z=725, crease=0.0, pts=[
            [0, 82], [240, 82], [302, 90], [316, 166], [320, 230], [308, 314], [284, 336], [216, 340], [0, 344]]),
        dict(z=838, crease=0.22, pts=[
            [0, 88], [224, 88], [288, 96], [304, 162], [308, 222], [296, 290], [270, 308], [202, 312], [0, 316]]),
        # Sleek flat-faced early-1990s front fascia with softly rounded corners (ZERO tall boxy face!)
        dict(z=886, crease=0.48, z_curve=[10, 10, 6, 2, 0, -4, -6, -8, -8], pts=[
            [0, 102], [180, 102], [250, 110], [276, 162], [282, 218], [272, 276], [244, 288], [182, 292], [0, 294]]),
    ]

    arches = [
        dict(z=560.0, h=134.0, r=152.0, shape='round', min_x=195.0, sill_h=74.0),
        dict(z=-560.0, h=134.0, r=154.0, shape='round', min_x=195.0, sill_h=74.0),
    ]

    bisect_planes = [
        # Front & rear bumper separation seams
        dict(pt=(0, 150, 755), no=(0, 0, 1), box=(-365, 365, 0, 238, 715, 795)),
        dict(pt=(0, 230, 830), no=(0, 1, 0), box=(-365, 365, 195, 268, 735, 920)),
        dict(pt=(0, 160, -765), no=(0, 0, 1), box=(-365, 365, 0, 255, -805, -725)),
        dict(pt=(0, 244, -840), no=(0, 1, 0), box=(-365, 365, 208, 282, -925, -745)),
        # Four-door vertical shut lines (front z=+345, B-pillar z=-90, rear z=-398)
        dict(pt=(0, 250, 345), no=(0, 0, 1), box=(-365, 365, 70, 395, 310, 380)),
        dict(pt=(0, 300, -90), no=(0, 0, 1), box=(-365, 365, 70, 560, -125, -55)),
        dict(pt=(0, 250, -398), no=(0, 0, 1), box=(-365, 365, 70, 395, -432, -364)),
        # Bonnet cowl & side seams (z=+368, |x|=264)
        dict(pt=(0, 392, 368), no=(0, 0, 1), box=(-295, 295, 355, 430, 332, 402)),
        dict(pt=(264, 345, 610), no=(1, 0, 0), box=(230, 298, 230, 415, 358, 895)),
        dict(pt=(-264, 345, 610), no=(1, 0, 0), box=(-298, -230, 230, 415, 358, 895)),
        # Boot lid seams (z=-638, |x|=262)
        dict(pt=(0, 410, -638), no=(0, 0, 1), box=(-295, 295, 375, 445, -672, -604)),
        dict(pt=(262, 355, -770), no=(1, 0, 0), box=(228, 298, 240, 430, -915, -628)),
        dict(pt=(-262, 355, -770), no=(1, 0, 0), box=(-298, -228, 240, 430, -915, -628)),
        # Exact blueprint beltline (h=368) & saloon window top header (h=526) matching L2 side glass mask!
        dict(pt=(0, 368, -100), no=(0, 1, 0), box=(-355, 355, 342, 396, -575, 340)),
        dict(pt=(0, 526, -120), no=(0, 1, 0), box=(-280, 280, 500, 556, -420, 155)),
        # Bold slightly forward-leaning B-pillar matching L2 blueprint exact edges!
        # Front face (rear of front glass): (h=368,z=-58)->(h=526,z=-84); rear face (front of rear glass): (h=368,z=-104)->(h=526,z=-118)
        dict(pt=(0, 368, -58), no=(0, 0.162, 0.987), box=(-340, 340, 362, 534, -105, -35)),
        dict(pt=(0, 368, -104), no=(0, -0.088, -0.996), box=(-340, 340, 362, 534, -142, -80)),
        # Crisp front door mirror sail vertical clip at z=+228
        dict(pt=(0, 410, 228), no=(0, 0, 1), box=(-340, 340, 362, 455, 204, 254)),
        # Slanted rear-door / C-pillar quarterlight divider matching L2 blueprint exact bounds!
        # Rear door rear edge: (h=368,z=-432)->(h=526,z=-332); quarterlight front edge: (h=368,z=-462)->(h=526,z=-352)
        dict(pt=(0, 368, -432), no=(0, -0.535, 0.845), box=(-345, 345, 360, 534, -460, -305)),
        dict(pt=(0, 368, -462), no=(0, 0.571, -0.821), box=(-345, 345, 360, 534, -490, -325)),
        # Crisp angled A-pillar cut on front door glass (h=368,z=298 -> h=526,z=100)
        dict(pt=(0, 368, 298), no=(0, -0.782, -0.624), box=(-345, 345, 360, 534, 72, 315)),
        # Crisp angled C-pillar trailing cut on rear quarterlight (h=378,z=-558 -> h=518,z=-374)
        dict(pt=(0, 378, -558), no=(0, -0.796, 0.605), box=(-345, 345, 366, 530, -580, -350)),
        # Crisp angled windscreen left/right A-pillar cuts (ax=266,h=378 -> ax=208,h=524)
        dict(pt=(266, 378, 235), no=(-0.929, -0.369, 0), box=(180, 304, 368, 534, 95, 368)),
        dict(pt=(-266, 378, 235), no=(0.929, -0.369, 0), box=(-304, -180, 368, 534, 95, 368)),
        # Crisp angled rear glass left/right C-pillar cuts (ax=262,h=402 -> ax=208,h=524)
        dict(pt=(262, 402, -490), no=(-0.914, -0.405, 0), box=(180, 304, 392, 534, -638, -335)),
        dict(pt=(-262, 402, -490), no=(0.914, -0.405, 0), box=(-304, -180, 392, 534, -638, -335)),
        # Crisp rear glass bottom cut at boot deck (h = 404)
        dict(pt=(0, 404, -620), no=(0, 1, 0), box=(-295, 295, 384, 428, -650, -570)),
    ]

    # The doors' outlines: over the sill, up the shut lines, along the pillars at the slope of the glass, under the gutter (see moorland90.py).
    front = [(-90.0, 90.0), (345.0, 90.0), (345.0, 368.0), (320.0, 368.0), (320.0-168.0*1.253, 536.0), (-90.0, 536.0)]
    rear = [(-90.0, 90.0), (-90.0, 536.0), (-462.0+168.0*0.6955, 536.0), (-462.0, 368.0), (-398.0, 368.0), (-398.0, 90.0)]
    bisect_planes += [
        dict(pt=(0, 536, 0), no=(0, 1, 0), box=(-365, 365, 490, 575, -430, 200)),
        dict(pt=(0, 368, 320), no=(0, -0.782, -0.624), box=(-365, 365, 360, 560, 70, 372)),
        dict(pt=(0, 368, 330), no=(0, 1, 0), box=(-365, 365, 345, 395, 290, 372)),
        dict(pt=(0, 368, -462), no=(0, 0.571, -0.821), box=(-365, 365, 500, 560, -420, -300)),
        dict(pt=(0, 90, 0), no=(0, 1, 0), box=(-365, 365, 60, 190, -440, 385)),
    ]

    window_rules = [
        # Upright-ish curved windscreen (bone 24 -> cloned to bone 25 cracked!)
        dict(bone=24, seal_bone=0, map_mode='xh', ax=(0, 280), h=(388, 524), z=(112, 364), nz_min=0.35,
             sym_planes=[(266.0, 378.0, 0.0, -0.929, -0.369, 0.0)]),
        # Separate raked rear window above flat boot deck (bone 26)
        dict(bone=26, seal_bone=0, map_mode='xh', ax=(0, 280), h=(404, 524), z=(-634, -352), nz_max=-0.32,
             sym_planes=[(262.0, 402.0, 0.0, -0.914, -0.405, 0.0)]),
        # Tall airy front door windows (left=11, right=13; z=-84..+228, h=368..526!)
        dict(bone=11, seal_bone=10, x=(-335, -205), h=(368, 526), z=(-88, 228), nax_min=0.55,
             sym_planes=[
                 (0.0, 368.0, 298.0, 0.0, -0.782, -0.624),
                 (0.0, 368.0, -58.0, 0.0, 0.162, 0.987),
             ]),
        dict(bone=13, seal_bone=12, x=(205, 335), h=(368, 526), z=(-88, 228), nax_min=0.55,
             sym_planes=[
                 (0.0, 368.0, 298.0, 0.0, -0.782, -0.624),
                 (0.0, 368.0, -58.0, 0.0, 0.162, 0.987),
             ]),
        # Tall airy rear door windows (left=15, right=17; exact L2 blueprint slanted rear edge!)
        dict(bone=15, seal_bone=14, x=(-335, -205), h=(368, 526), z=(-438, -100), nax_min=0.55,
             sym_planes=[
                 (0.0, 368.0, -104.0, 0.0, -0.088, -0.996),
                 (0.0, 368.0, -432.0, 0.0, -0.535, 0.845),
             ]),
        dict(bone=17, seal_bone=16, x=(205, 335), h=(368, 526), z=(-438, -100), nax_min=0.55,
             sym_planes=[
                 (0.0, 368.0, -104.0, 0.0, -0.088, -0.996),
                 (0.0, 368.0, -432.0, 0.0, -0.535, 0.845),
             ]),
        # Crisp triangular rear C-pillar quarterlights behind slanted divider (bone 0; exact L2 bounds!)
        dict(bone=0, seal_bone=0, ax=(205, 335), h=(376, 520), z=(-564, -345), nax_min=0.55,
             sym_planes=[
                 (0.0, 368.0, -462.0, 0.0, 0.571, -0.821),
                 (0.0, 378.0, -558.0, 0.0, -0.796, 0.605),
             ]),
    ]

    roof_uv = 'roof_paint' if taxi else 'paint'
    panel_rules = [
        # Front bumper (bone 20)
        dict(bone=20, z=(755, 930), h=(0, 224), uv_key='paint', ao=True, backface_dark=False),
        # Rear bumper (bone 21)
        dict(bone=21, z=(-930, -765), h=(0, 244), uv_key='paint', ao=True, backface_dark=False),
        # Gently sloping saloon bonnet (bone 18)
        dict(bone=18, ax=(0, 264), z=(368, 898), h=(280, 425), nh_min=0.35, uv_key='paint', ao=True, backface_dark=True),
        # Separate horizontal 3-box boot lid (bone 19)
        dict(bone=19, ax=(0, 262), z=(-925, -638), h=(244, 435), uv_key='paint', ao=True, backface_dark=True),
        # Front wings (bones 22/23)
        dict(bone=22, x=(-365, -225), z=(345, 895), h=(70, 405), uv_key='paint', ao=True, backface_dark=False),
        dict(bone=23, x=(225, 365), z=(345, 895), h=(70, 405), uv_key='paint', ao=True, backface_dark=False),
        # Bold matte-black B-pillar (sits cleanly between front & rear side glass!)
        dict(bone=10, x=(-350, -200), z=(-90, -54), h=(368, 528), uv_key='matte_black', shader=0, ao=False),
        dict(bone=12, x=(200, 350), z=(-90, -54), h=(368, 528), uv_key='matte_black', shader=0, ao=False),
        dict(bone=14, x=(-350, -200), z=(-120, -90), h=(368, 528), uv_key='matte_black', shader=0, ao=False),
        dict(bone=16, x=(200, 350), z=(-120, -90), h=(368, 528), uv_key='matte_black', shader=0, ao=False),
        # Slanted matte-black rear-door / quarterlight divider bar
        dict(bone=14, x=(-350, -200), z=(-470, -325), h=(368, 526), uv_key='matte_black', shader=0, ao=False,
             sym_planes=[(0.0, 368.0, -432.0, 0.0, 0.535, -0.845), (0.0, 368.0, -462.0, 0.0, -0.571, 0.821)]),
        dict(bone=16, x=(200, 350), z=(-470, -325), h=(368, 526), uv_key='matte_black', shader=0, ao=False,
             sym_planes=[(0.0, 368.0, -432.0, 0.0, 0.535, -0.845), (0.0, 368.0, -462.0, 0.0, -0.571, 0.821)]),
        # Front doors (bones 10/12; Hackney upper frames get cream Q1 roof paint!)
        dict(bone=10, x=(-365, -200), outline=front, h=(374, 558), uv_key=roof_uv, ao=True, backface_dark=True, back_offset=14.0, fold=14.0, sill=(98.0, 110.0)),
        dict(bone=12, x=(200, 365), outline=front, h=(374, 558), uv_key=roof_uv, ao=True, backface_dark=True, back_offset=14.0, fold=14.0, sill=(98.0, 110.0)),
        dict(bone=10, x=(-365, -200), outline=front, h=(72, 374), uv_key='paint', ao=True, backface_dark=True, back_offset=14.0, fold=14.0, sill=(98.0, 110.0)),
        dict(bone=12, x=(200, 365), outline=front, h=(72, 374), uv_key='paint', ao=True, backface_dark=True, back_offset=14.0, fold=14.0, sill=(98.0, 110.0)),
        # Rear doors (bones 14/16)
        dict(bone=14, x=(-365, -200), outline=rear, h=(374, 558), uv_key=roof_uv, ao=True, backface_dark=True, back_offset=14.0, fold=14.0, sill=(98.0, 110.0)),
        dict(bone=16, x=(200, 365), outline=rear, h=(374, 558), uv_key=roof_uv, ao=True, backface_dark=True, back_offset=14.0, fold=14.0, sill=(98.0, 110.0)),
        dict(bone=14, x=(-365, -200), outline=rear, h=(72, 374), uv_key='paint', ao=True, backface_dark=True, back_offset=14.0, fold=14.0, sill=(98.0, 110.0)),
        dict(bone=16, x=(200, 365), outline=rear, h=(72, 374), uv_key='paint', ao=True, backface_dark=True, back_offset=14.0, fold=14.0, sill=(98.0, 110.0)),
        # Roof & broad C-pillars on chassis (bone 0 -> cream Q1 on taxi, hero Q0 on saloon!)
        dict(bone=0, h=(376, 580), z=(-638, 368), uv_key=roof_uv, ao=True, backface_dark=False),
        # Underbody floor pan matte black
        dict(bone=0, h=(0, 82), nh_max=-0.55, uv_key='matte_black', shader=0, ao=False, backface_dark=False),
    ]

    # Flush surface-projected details hugging the upright early-1990s front/rear fascia & flanks!
    projected_patches: List[dict] = []

    # 1. Flush sleek rectangular clear headlamps + wrap-around bright orange corner indicators (bones 27 FL, 28 FR)
    for s, b_light in ((-1, 27), (1, 28)):
        hl_g = []
        for h in np.linspace(228.0, 282.0, 5):
            row = []
            for t in np.linspace(0.0, 1.0, 8):
                # Flat across front headlamp face (|x|=126..256 at z~892), then wraps cleanly onto corner (|x|=314, z=795)
                if t <= 0.66:
                    u = t / 0.66
                    xf = 126.0 + 130.0 * u
                    zf = 898.0 - 12.0 * (u ** 2.0)
                else:
                    u = (t - 0.66) / 0.34
                    ang = u * math.pi * 0.48
                    xf = 256.0 + 58.0 * math.sin(ang)
                    zf = 886.0 - 82.0 * (1.0 - math.cos(ang))
                row.append([float(s * xf), float(h), float(zf)])
            hl_g.append(row)
        projected_patches.append(dict(
            grid=hl_g, bone=b_light, layer=TEX_GLASS, shader=SH_PAINT, rgb=[228, 232, 238],
            uv_rect=list(GLASS_LIGHTS_UV['headlamp']), lift=3.8, flip_u=(s < 0),
        ))
        # Lower bumper recessed white fog lamp (bone 20)
        fog_g = [[[float(s * xf), float(h), 892.0] for xf in np.linspace(168.0, 240.0, 3)] for h in np.linspace(112.0, 144.0, 3)]
        projected_patches.append(dict(
            grid=fog_g, bone=20, layer=TEX_GLASS, shader=SH_PAINT, rgb=[220, 226, 232],
            uv_rect=list(GLASS_LIGHTS_UV['headlamp']), lift=3.2,
        ))

    # 2. Sleek upright recessed matte-black front grille cavity (bone 0; refined 3D chrome trim & 3 slats added below!)
    gr_g = [[[float(x), float(h), 898.0] for x in np.linspace(-122.0, 122.0, 6)] for h in np.linspace(230.0, 280.0, 4)]
    projected_patches.append(dict(
        grid=gr_g, bone=0, layer=TEX_BODY, shader=SH_MATTE, rgb=[20, 22, 26],
        uv_rect=list(BODY_UV['matte_black']), lift=2.6,
    ))

    # 3. Front lower valance air dam & black front licence plate panel (bone 20)
    in_g = [[[float(x), float(h), 894.0] for x in np.linspace(-152.0, 152.0, 5)] for h in np.linspace(98.0, 140.0, 3)]
    projected_patches.append(dict(
        grid=in_g, bone=20, layer=TEX_BODY, shader=SH_MATTE, rgb=[20, 22, 26],
        uv_rect=list(BODY_UV['matte_black']), lift=3.0,
    ))
    fp_g = [[[float(x), float(h), 900.0] for x in np.linspace(-108.0, 108.0, 4)] for h in np.linspace(150.0, 190.0, 3)]
    projected_patches.append(dict(
        grid=fp_g, bone=20, layer=TEX_BODY, shader=SH_MATTE, rgb=[22, 24, 28],
        uv_rect=list(BODY_UV['matte_black']), lift=3.6,
    ))

    # 4. Continuous matte-black wrap-around bumper & door rub-strip (split cleanly at 4-door shut lines!)
    f_rub = []
    for h in (194.0, 214.0):
        row = []
        for t in np.linspace(-1.0, 1.0, 11):
            ang = t * math.pi * 0.45
            row.append([float(318.0 * math.sin(ang)), float(h), float(765.0 + 138.0 * math.cos(ang))])
        f_rub.append(row)
    projected_patches.append(dict(
        grid=f_rub, bone=20, layer=TEX_BODY, shader=SH_MATTE, rgb=[32, 34, 38],
        uv_rect=list(BODY_UV['matte_black']), lift=4.5,
    ))
    r_rub = []
    for h in (206.0, 226.0):
        row = []
        for t in np.linspace(-1.0, 1.0, 11):
            ang = t * math.pi * 0.45
            row.append([float(318.0 * math.sin(ang)), float(h), float(-775.0 - 138.0 * math.cos(ang))])
        r_rub.append(row)
    projected_patches.append(dict(
        grid=r_rub, bone=21, layer=TEX_BODY, shader=SH_MATTE, rgb=[32, 34, 38],
        uv_rect=list(BODY_UV['matte_black']), lift=4.5,
    ))
    for s, b_df, b_dr, b_wf in ((-1, 10, 14, 22), (1, 12, 16, 23)):
        # Crisp 6-u break right at B-pillar door seam z=-90 and rear door seam z=-398!
        for b_id, z0, z1, nz in ((b_df, -86.0, 340.0, 5), (b_dr, -394.0, -94.0, 5), (b_wf, 350.0, 420.0, 3), (0, -764.0, -692.0, 3)):
            s_rub = [[[float(s * 332.0), float(h), float(z)] for z in np.linspace(z0, z1, nz)] for h in (194.0, 214.0)]
            projected_patches.append(dict(
                grid=s_rub, bone=b_id, layer=TEX_BODY, shader=SH_MATTE, rgb=[32, 34, 38],
                uv_rect=list(BODY_UV['matte_black']), lift=4.2,
            ))

    # 5. Crisp upright wrap-around tri-colour rectangular rear tail lamps (bones 29 RL, 30 RR)
    for s, b_rl in ((-1, 29), (1, 30)):
        tl_g = []
        for h in np.linspace(264.0, 338.0, 5):
            row = []
            for t in np.linspace(0.0, 1.0, 8):
                if t <= 0.68:
                    u = t / 0.68
                    xf = 120.0 + 138.0 * u
                    zf = -910.0 + 12.0 * (u ** 2.0)
                else:
                    u = (t - 0.68) / 0.32
                    ang = u * math.pi * 0.46
                    xf = 258.0 + 58.0 * math.sin(ang)
                    zf = -898.0 + 78.0 * (1.0 - math.cos(ang))
                row.append([float(s * xf), float(h), float(zf)])
            tl_g.append(row)
        projected_patches.append(dict(
            grid=tl_g, bone=b_rl, layer=TEX_GLASS, shader=SH_PAINT, rgb=[205, 58, 36],
            uv_rect=list(GLASS_LIGHTS_UV['taillamp']), lift=3.8, flip_u=(s < 0),
        ))

    # 6. Recessed matte-black rear licence plate panel between tail lamps (bone 19)
    rp_g = [[[float(x), float(h), -912.0] for x in np.linspace(-110.0, 110.0, 4)] for h in np.linspace(266.0, 330.0, 3)]
    projected_patches.append(dict(
        grid=rp_g, bone=19, layer=TEX_BODY, shader=SH_MATTE, rgb=[22, 24, 28],
        uv_rect=list(BODY_UV['matte_black']), lift=3.6,
    ))

    return dict(
        stations=stations,
        rear_tip_z=-910.0,
        front_tip_z=902.0,
        # Crisp 1990s saloon shoulder ledge (idx 5, softens ahead of front axle!) & crisp roof cant-rail (idx 7)!
        long_creases=[0.0, 0.30, 0.22, 0.0, 0.0, 0.54, 0.0, 0.56, 0.0],
        long_crease_z_ranges={'5': [-850.0, 580.0], '7': [-580.0, 320.0]},
        subsurf_levels=2,
        arches=arches,
        bisect_planes=bisect_planes,
        window_rules=window_rules,
        panel_rules=panel_rules,
        default_panel=dict(bone=0, layer=TEX_BODY, shader=SH_PAINT, uv_key='paint', ao=True),
        uv_table=_uv_table(),
        clean_windscreen_bone=24,
        cracked_windscreen_bone=25,
        window_recess=4.5,
        projected_patches=projected_patches,
    )


def build_wendover(taxi: bool = False, prebuilt_hull: Optional[dict] = None) -> Tuple[CarMesh, ClassicBuilder]:
    """Build Wendover 2000 saloon (taxi=False) or Westborough Hackney Taxi (taxi=True)."""
    spec: VehicleRigSpec = WENDOVER_TAXI if taxi else WENDOVER_SALOON
    cm = CarMesh(spec, is_wreck=False)
    cb = ClassicBuilder(spec, is_wreck=False)

    rgb_body = spec.hero_paint
    rgb_roof = spec.hero_roof_paint if taxi else spec.hero_paint
    rgb_trim = (30, 32, 36)
    rgb_chrome = (212, 216, 222)
    rgb_int = (58, 60, 66)

    # --- 1. Subdivided Upright Early-1990s 3-Box Saloon Hull (Catmull-Clark Level 2) ---
    if prebuilt_hull is None:
        with tempfile.TemporaryDirectory(prefix='wendover_hull_') as td:
            res = run_subsurf_hulls({spec.id: hull_spec(taxi=taxi)}, Path(td))
            prebuilt_hull = res[spec.id]
    cm.add_hull_data(prebuilt_hull, rgb_body)

    # --- 2. Watertight Dark Inner Wheel-Well Tubs & Subtle Arch Eyebrow Lips (bone 0) ---
    for s in (-1, 1):
        for cz, r_arch, b_lip in ((560.0, 152.0, 22 if s < 0 else 23), (-560.0, 154.0, 0)):
            ang = np.linspace(math.pi * 1.03, -math.pi * 0.03, 15)
            tub_rings = []
            for x_in in (s * 200.0, s * 318.0):
                tub_rings.append(np.array([P(x_in, max(78.0, 134.0 + r_arch * math.sin(a)), cz + r_arch * math.cos(a)) for a in ang]))
            Vt, Ft, UVt = grid_mesh(tub_rings, closed_u=False, uv_rect=BODY_UV['matte_black'])
            nt = np.cross(Vt[Ft[:, 1]] - Vt[Ft[:, 0]], Vt[Ft[:, 2]] - Vt[Ft[:, 0]]).sum(axis=0)
            if float(nt[1]) < 0:
                Ft = Ft[:, ::-1]
                UVt = UVt[:, ::-1, :]
            cm.add((Vt, Ft, UVt), 0, TEX_BODY, SH_MATTE, rgb_trim, ao_rect=BODY_UV['matte_black'])
            lip_pts = [(s * 324.0, max(82.0, 134.0 + (r_arch + 4.0) * math.sin(a)), cz + (r_arch + 4.0) * math.cos(a)) for a in ang]
            cm.add(tube_path(lip_pts, 5.0, n=6, caps=True, uv_rect=BODY_UV['paint']),
                   b_lip, TEX_BODY, SH_PAINT, rgb_body, ao_rect=BODY_UV['paint'])

    # --- 3. Four Detailed 5-Spoke Silver Alloy Wheels (bones 2..9) ---
    wheels = [
        (2, 3, -298.0, 560.0, -1),
        (4, 5,  298.0, 560.0,  1),
        (6, 7, -298.0, -560.0, -1),
        (8, 9,  298.0, -560.0,  1),
    ]
    for b_rim, b_tyre, cx, cz, side in wheels:
        add_wheel_assembly(
            cm, cb, (cx, 134.0, cz), side, 134.0, 92.0, 70.0,
            rim_bone=b_rim, tyre_bone=b_tyre, style='wendover',
        )

    # --- 4. Sleek Flat Upright Front Slatted Chrome-Rimmed Grille (bone 0) ---
    # Refined bright 3D chrome bezel frame around upright front grille opening (h=230..280, |x|<=124, z=894)!
    z_gr = 895.0
    cm.add(bevel_box((0.0, 281.0, z_gr), (252.0, 4.5, 8.0), bevel=0.0, uv_rect=BODY_UV['chrome']),
           0, TEX_BODY, SH_METAL, rgb_chrome)
    cm.add(bevel_box((0.0, 229.0, z_gr), (252.0, 4.5, 8.0), bevel=0.0, uv_rect=BODY_UV['chrome']),
           0, TEX_BODY, SH_METAL, rgb_chrome)
    for sx in (-1, 1):
        cm.add(bevel_box((sx * 124.0, 255.0, z_gr), (4.5, 56.0, 8.0), bevel=0.0, uv_rect=BODY_UV['chrome']),
               0, TEX_BODY, SH_METAL, rgb_chrome)
    # 3 crisp matte-black horizontal slats recessed slightly inside the chrome bezel frame
    for gh in (242.0, 255.0, 268.0):
        cm.add(bevel_box((0.0, gh, z_gr - 2.0), (242.0, 4.2, 9.0), bevel=0.0, uv_rect=BODY_UV['matte_black']),
               0, TEX_BODY, SH_MATTE, rgb_trim)
    # Thin dark headlamp divider vertical trim between clear lamp and amber corner indicator
    for sx in (-1, 1):
        cm.add(bevel_box((sx * 255.0, 255.0, 888.0), (3.5, 54.0, 8.0), bevel=0.0, uv_rect=BODY_UV['matte_black']),
               27 if sx < 0 else 28, TEX_BODY, SH_MATTE, rgb_trim)

    # --- 5. Wing Mirrors, Flush Door Handles, Visible 4-Door Cut Lines & Window Surrounds ---
    for s, b_df, b_dr in ((-1, 10, 14), (1, 12, 16)):
        # Sculpted aerodynamic wing mirror at A-pillar sail corner (outer +-360 matching Front/Rear!)
        cm.add(bar_between((s * 306.0, 366.0, 294.0), (s * 336.0, 380.0, 272.0), 8.0, n=6, uv_rect=BODY_UV['matte_black']),
               b_df, TEX_BODY, SH_MATTE, rgb_trim)
        cm.add(bevel_box((s * 344.0, 384.0, 268.0), (42.0, 28.0, 46.0), bevel=7.0,
                         rot=rot_axis((0, 1, 0), s * 10.0), uv_rect=BODY_UV['paint']),
               b_df, TEX_BODY, SH_PAINT, rgb_body, ao_rect=BODY_UV['paint'])
        cm.add(quad_patch([
            (s * 326, 374, 244), (s * 362, 374, 244), (s * 362, 394, 244), (s * 326, 394, 244),
        ], normal_hint_tr=(0, 0, -1), uv_rect=BODY_UV['chrome']), b_df, TEX_BODY, SH_METAL, rgb_chrome)

        # Flush recessed matte-black pull door handles (front & rear doors)
        cm.add(bevel_box((s * 319.0, 326.0, -38.0), (9.0, 16.0, 48.0), bevel=2.5, uv_rect=BODY_UV['matte_black']),
               b_df, TEX_BODY, SH_MATTE, rgb_trim)
        cm.add(bevel_box((s * 319.0, 326.0, -352.0), (9.0, 16.0, 48.0), bevel=2.5, uv_rect=BODY_UV['matte_black']),
               b_dr, TEX_BODY, SH_MATTE, rgb_trim)

        # Crisp matte-black window beltline rubber weatherstrip seated cleanly right below the h=368 glass edge!
        cm.add(bar_between((s * 314.0, 364.5, 240.0), (s * 314.0, 364.5, -545.0), 3.2, n=5, uv_rect=BODY_UV['matte_black']),
               0, TEX_BODY, SH_MATTE, rgb_trim)

        # VISIBLE 4-DOOR PANEL CUT LINES (dark recessed hairline shut lines so all 4 doors read crisply in L1!):
        # (a) Front door leading vertical shut-line (z = +345)
        cm.add(bar_between((s * 321.0, 94.0, 345.0), (s * 315.0, 370.0, 345.0), 2.4, n=4, uv_rect=BODY_UV['matte_black']),
               b_df, TEX_BODY, SH_MATTE, (14, 16, 20))
        # (b) Center B-pillar 4-door vertical shut-line (z = -90, sill to beltline!)
        cm.add(bar_between((s * 321.0, 94.0, -90.0), (s * 315.0, 370.0, -90.0), 2.6, n=4, uv_rect=BODY_UV['matte_black']),
               b_df, TEX_BODY, SH_MATTE, (14, 16, 20))
        # (c) Rear door trailing shut-line curving cleanly around front of rear wheel arch!
        r_cut = [
            (s * 315.0, 370.0, -398.0),
            (s * 321.0, 295.0, -398.0),
            (s * 321.0, 228.0, -404.0),
            (s * 319.0, 160.0, -412.0),
            (s * 313.0, 94.0,  -396.0),
        ]
        cm.add(tube_path(r_cut, 2.5, n=4, caps=True, uv_rect=BODY_UV['matte_black']),
               b_dr, TEX_BODY, SH_MATTE, (14, 16, 20))

        # Classic proxies for opening doors & wings
        cb.add_box(b_df, (s * 315, 280, 128), (36, 360, 430), rgb_body)
        cb.add_box(b_dr, (s * 315, 280, -244), (36, 360, 306), rgb_body)
        cb.add_box(22 if s < 0 else 23, (s * 312, 250, 595), (56, 220, 490), rgb_body)

    # Twin black windscreen wipers at cowl base
    for wx in (-125.0, 115.0):
        cm.add(bar_between((wx - 70.0, 400.0, 348.0), (wx + 85.0, 408.0, 332.0), 3.2, n=5, uv_rect=BODY_UV['matte_black']),
               0, TEX_BODY, SH_MATTE, rgb_trim)

    # Front chin black lip spoiler & single chrome rear-left exhaust tailpipe
    cm.add(bevel_box((0, 92.0, 868.0), (545.0, 14.0, 44.0), bevel=3.5, uv_rect=BODY_UV['matte_black']),
           20, TEX_BODY, SH_MATTE, rgb_trim)
    cm.add(cylinder((-215.0, 108.0, -876.0), (0, 0, -1), 14.0, 58.0, n=12, uv_rect=BODY_UV['chrome']),
           0, TEX_BODY, SH_METAL, rgb_chrome)

    # --- 6. Underbody Floorpan, Firewall & Engine Bay (exposed when bonnet pops!) ---
    cm.add(bevel_box((0, 98.0, -20.0), (585.0, 24.0, 1520.0), bevel=0.0, uv_rect=BODY_UV['matte_black']),
           0, TEX_BODY, SH_MATTE, rgb_trim)
    add_engine_bay_block(cm, 0, 385.0, 825.0, 260.0, 102.0, 305.0)
    cm.add(bevel_box((0, 235.0, 368.0), (590.0, 235.0, 24.0), uv_rect=BODY_UV['matte_black']),
           0, TEX_BODY, SH_MATTE, rgb_trim)
    cm.add(bevel_box((0, 210.0, 848.0), (520.0, 155.0, 22.0), uv_rect=BODY_UV['matte_black']),
           0, TEX_BODY, SH_MATTE, rgb_trim)

    # --- 7. RHD Saloon Cockpit Interior (clearly visible through tall dark-tinted saloon windows!) ---
    cm.add(bevel_box((0, 336.0, 275.0), (590.0, 90.0, 118.0), bevel=0.0, uv_rect=INTERIOR_UV['dash']),
           0, TEX_INTERIOR, SH_MATTE, rgb_int)
    cm.add(bevel_box((155.0, 382.0, 255.0), (175.0, 34.0, 78.0), bevel=0.0, uv_rect=INTERIOR_UV['dash']),
           0, TEX_INTERIOR, SH_MATTE, rgb_int)
    cm.add(quad_patch([
        (225, 390, 214), (88, 390, 214), (88, 342, 218), (225, 342, 218),
    ], normal_hint_tr=(0, 0, -1), uv_rect=INTERIOR_UV['gauges']), 0, TEX_INTERIOR, SH_MATTE, (145, 165, 175))
    cm.add(bevel_box((0, 198.0, 20.0), (105.0, 118.0, 520.0), bevel=0.0, uv_rect=INTERIOR_UV['dash']),
           0, TEX_INTERIOR, SH_MATTE, rgb_int)
    cm.add(bar_between((0, 255.0, 130.0), (0, 316.0, 115.0), 6.5, n=6, uv_rect=INTERIOR_UV['dash']),
           0, TEX_INTERIOR, SH_MATTE, rgb_int)
    add_steering_wheel(cm, cb, 1, spec.bones[1].pivot, spec.steering_axis, radius=64.0, spokes=3)
    # Two front seats & rear 3-place saloon bench (headrests visible through tall saloon windows!)
    add_bolstered_seat(cm, 0, 152.0, 135.0, -25.0, 178.0, 195.0, 232.0, rgb_int, sport=False, recline_deg=17.0)
    add_bolstered_seat(cm, 0, -152.0, 135.0, -25.0, 178.0, 195.0, 232.0, rgb_int, sport=False, recline_deg=17.0)
    cm.add(bevel_box((0, 185.0, -330.0), (535.0, 74.0, 190.0), bevel=0.0, uv_rect=INTERIOR_UV['seat']),
           0, TEX_INTERIOR, SH_MATTE, rgb_int)
    cm.add(bevel_box((0, 310.0, -432.0), (535.0, 188.0, 58.0), bevel=0.0,
                     rot=rot_axis((1, 0, 0), -17.0), uv_rect=INTERIOR_UV['seat']),
           0, TEX_INTERIOR, SH_MATTE, rgb_int)
    cm.add(bevel_box((0, 392.0, -535.0), (525.0, 22.0, 165.0), bevel=0.0, uv_rect=INTERIOR_UV['carpet']),
           0, TEX_INTERIOR, SH_MATTE, rgb_int)
    cm.add(bevel_box((0, 536.0, -120.0), (445.0, 14.0, 445.0), bevel=0.0, uv_rect=INTERIOR_UV['carpet']),
           0, TEX_INTERIOR, SH_MATTE, rgb_int)
    cm.add(bevel_box((0, 504.0, 165.0), (68.0, 20.0, 14.0), bevel=0.0, uv_rect=BODY_UV['matte_black']),
           0, TEX_BODY, SH_MATTE, rgb_trim)

    # --- 8. Westborough Hackney Taxi Illuminated Amber TAXI Roof Sign (bone 31, taxi=True ONLY!) ---
    if taxi:
        cm.add(bevel_box((0, 566.0, 45.0), (226.0, 14.0, 82.0), bevel=3.5, uv_rect=BODY_UV['matte_black']),
               31, TEX_BODY, SH_MATTE, rgb_trim)
        cm.add(bevel_box((0, 594.0, 45.0), (212.0, 44.0, 64.0), bevel=7.0, uv_rect=BODY_UV['accent_main']),
               31, TEX_BODY, SH_PAINT, (242, 174, 38))
        # Forward-reading & rear-reading TAXI legend panels cleanly above plinth bevel
        au0, av0, au1, av1 = BODY_UV['accent_main']
        cm.add(quad_patch([
            (92, 614, 76), (-92, 614, 76), (-102, 578, 82), (102, 578, 82),
        ], normal_hint_tr=(0, -0.22, 0.97), uv_rect=(au0, av0, au1, av1)), 31, TEX_BODY, SH_PAINT, (242, 174, 38))
        cm.add(quad_patch([
            (-92, 614, 14), (92, 614, 14), (102, 578, 8), (-102, 578, 8),
        ], normal_hint_tr=(0, -0.22, -0.97), uv_rect=(au0, av0, au1, av1)), 31, TEX_BODY, SH_PAINT, (242, 174, 38))
        cb.add_box(31, (0, 594, 45), (222, 48, 76), (242, 174, 38))

    # --- 9. Classic Low-Poly Proxies for Moveable Panels & Chassis ---
    cb.add_box(0, (0, 220, -10), (635, 240, 1640), rgb_body)
    cb.add_box(0, (0, 455, -120), (540, 210, 620), rgb_roof)
    cb.add_box(18, (0, 355, 615), (520, 36, 485), rgb_body)
    cb.add_box(19, (0, 350, -770), (520, 90, 260), rgb_body)
    cb.add_box(20, (0, 155, 835), (640, 130, 130), rgb_body)
    cb.add_box(21, (0, 165, -845), (640, 130, 130), rgb_body)

    return cm, cb


def build_wendover_wreck() -> Tuple[CarMesh, ClassicBuilder]:
    """Build compatible 32-bone padded burnt-out Wendover shell (all tris on bone 0, bones 1..31 empty)."""
    spec = WENDOVER_SALOON
    cm = CarMesh(spec, is_wreck=True)
    cb = ClassicBuilder(spec, is_wreck=True)
    drop = 42.0
    rgb_char = (54, 48, 44)
    rgb_rust = (108, 62, 38)
    u_char = DAMAGE_UV['charred']
    u_rust = DAMAGE_UV['rusted']
    rng = np.random.default_rng(58)

    for cx, cz, s in ((-298, 560, -1), (298, 560, 1), (-298, -560, -1), (298, -560, 1)):
        add_bare_scorched_rim(cm, cb, (cx, 92.0, cz), s, 92.0, 96.0)

    cm.add(bevel_box((0, 98 - drop, -10), (610, 28, 1600), bevel=5, uv_rect=u_char), 0, 1, SH_MATTE, rgb_char)
    for s in (-1, 1):
        cm.add(bevel_box((s * 314, 108 - drop, -40), (54, 44, 860), bevel=5, uv_rect=u_rust), 0, 1, SH_MATTE, rgb_rust)
    cm.add(bevel_box((0, 175 - drop, 862), (630, 44, 38), bevel=4, rot=rot_axis((0, 1, 0), 3.0), uv_rect=u_rust), 0, 1, SH_MATTE, rgb_rust)
    cm.add(bevel_box((0, 182 - drop, -875), (625, 42, 36), bevel=4, uv_rect=u_char), 0, 1, SH_MATTE, rgb_char)
    cm.add(bevel_box((0, 255 - drop, 825), (580, 125, 22), uv_rect=u_char), 0, 1, SH_MATTE, rgb_char)

    for s in (-1, 1):
        for z_a, z_b, az, h_top in ((345.0, 845.0, 560.0, 355.0), (-885.0, -402.0, -560.0, 385.0)):
            thetas = np.linspace(math.pi * 0.96, math.pi * 0.04, 13)
            arch_pts = [(az + 150.0 * math.cos(th), max(88.0 - drop, 134.0 - drop + 150.0 * math.sin(th))) for th in thetas]
            bot_curve = [(z_a, 88.0 - drop)] + arch_pts + [(z_b, 88.0 - drop)]
            rings = []
            for fr in (0.0, 0.5, 1.0):
                ring = []
                for zp, hb in bot_curve:
                    hp = hb + (h_top - drop - hb) * fr + float(rng.uniform(-3.5, 3.5))
                    taper = 1.0 - 0.12 * max(0.0, (abs(zp) - 660.0) / 240.0)
                    xp = (320.0 - 14.0 * fr) * taper + float(rng.uniform(-4.0, 4.0))
                    ring.append(P(s * xp, hp, zp))
                rings.append(np.array(ring))
            Vp, Fp, UVp = grid_mesh(rings, closed_u=False, uv_rect=u_rust if az > 0 else u_char)
            n_p = np.cross(Vp[Fp[:, 1]] - Vp[Fp[:, 0]], Vp[Fp[:, 2]] - Vp[Fp[:, 0]]).sum(axis=0)
            if float(n_p[0] * s) < 0:
                Fp = Fp[:, ::-1]
                UVp = UVp[:, ::-1, :]
            cm.add((Vp, np.vstack([Fp, Fp[:, ::-1]]), np.vstack([UVp, UVp[:, ::-1, :]])),
                   0, 1, SH_MATTE, rgb_rust if az > 0 else rgb_char, crease=48.0)

        cm.add(bar_between((s * 314, 368 - drop, 355), (s * 244, 540 - drop, 112), 16.0, n=8, uv_rect=u_rust), 0, 1, SH_MATTE, rgb_rust)
        cm.add(bar_between((s * 314, 128 - drop, -70), (s * 244, 546 - drop, -70), 16.0, n=8, uv_rect=u_char), 0, 1, SH_MATTE, rgb_char)
        cm.add(bar_between((s * 244, 546 - drop, -355), (s * 314, 392 - drop, -635), 22.0, n=8, uv_rect=u_rust), 0, 1, SH_MATTE, rgb_rust)
        cm.add(bar_between((s * 244, 540 - drop, 112), (s * 244, 546 - drop, -355), 15.0, n=8, uv_rect=u_char), 0, 1, SH_MATTE, rgb_char)
        for cz in (-560.0, 560.0):
            cm.add(cylinder((s * 235, 195 - drop, cz), (0, -1, 0), 20.0, 155.0, n=8, uv_rect=u_rust), 0, 1, SH_MATTE, rgb_rust)
            cm.add(bar_between((s * 145, 108, cz), (s * 290, 92, cz), 13.0, n=8, uv_rect=u_char), 0, 1, SH_MATTE, rgb_char)

    rx = np.linspace(-244.0, 244.0, 11)
    rz = np.linspace(-355.0, 112.0, 11)
    r_grid = np.zeros((len(rz), len(rx), 3), dtype=np.float64)
    for i, z in enumerate(rz):
        for j, x in enumerate(rx):
            sag = -14.0 * (1.0 - (x / 248.0) ** 2) * (1.0 - ((z + 120.0) / 240.0) ** 2)
            crown = 12.0 * (1.0 - (x / 248.0) ** 2)
            r_grid[i, j] = (x, 546.0 - drop + crown + sag + float(rng.uniform(-3.5, 3.5)), z)
    cm.add(surface_patch(r_grid, normal_hint_tr=(0, -1, 0), uv_rect=u_rust, thick_vec_tr=(0, 12.0, 0)),
           0, 1, SH_MATTE, rgb_rust, crease=45.0)

    cm.add(bevel_box((0, 225 - drop, 600), (310, 145, 315), bevel=10, uv_rect=u_char), 0, 1, SH_MATTE, rgb_char)
    cm.add(bevel_box((0, 250 - drop, 365), (595, 215, 24), uv_rect=u_rust), 0, 1, SH_MATTE, rgb_rust)
    cm.add(bevel_box((0, 322 - drop, 270), (585, 68, 105), bevel=7, uv_rect=u_char), 0, 1, SH_MATTE, rgb_char)
    for sx in (-152.0, 152.0):
        for dx in (-76.0, 76.0):
            cm.add(bar_between((sx + dx, 165 - drop, 75), (sx + dx, 172 - drop, -75), 8.5, n=7, uv_rect=u_char), 0, 1, SH_MATTE, rgb_char)
            cm.add(bar_between((sx + dx, 172 - drop, -75), (sx + dx, 395 - drop, -140), 8.5, n=7, uv_rect=u_rust), 0, 1, SH_MATTE, rgb_rust)
        for frac in (0.18, 0.48, 0.78, 1.0):
            cm.add(bar_between((sx - 76, 172 + 223 * frac - drop, -75 - 65 * frac),
                               (sx + 76, 172 + 223 * frac - drop, -75 - 65 * frac), 7.0, n=6, uv_rect=u_rust), 0, 1, SH_MATTE, rgb_rust)
        for zf in (-40.0, 15.0, 60.0):
            cm.add(bar_between((sx - 74, 168 - drop, zf), (sx + 74, 168 - drop, zf), 7.0, n=6, uv_rect=u_char), 0, 1, SH_MATTE, rgb_char)
    cm.add(bevel_box((0, 265 - drop, -635), (590, 165, 22), uv_rect=u_char), 0, 1, SH_MATTE, rgb_char)
    cm.add(bevel_box((0, 240 - drop, -885), (600, 145, 22), uv_rect=u_rust), 0, 1, SH_MATTE, rgb_rust)
    for cz in (-560.0, 560.0):
        cm.add(cylinder((0, 102.0, cz), (1, 0, 0), 20.0, 560.0, n=10, uv_rect=u_char), 0, 1, SH_MATTE, rgb_char)
    bz_w = np.linspace(375.0, 855.0, 9)
    bx_w = np.linspace(-255.0, 255.0, 9)
    bw_grid = np.zeros((len(bz_w), len(bx_w), 3), dtype=np.float64)
    for i, z in enumerate(bz_w):
        t = (z - 375.0) / (855.0 - 375.0)
        h_base = 398.0 - 84.0 * (t ** 1.15)
        for j, x in enumerate(bx_w):
            buckle = 12.0 * math.sin((z - 375.0) / 80.0) * math.cos(x / 110.0)
            bw_grid[i, j] = (x, h_base - drop + buckle + float(rng.uniform(-3.5, 3.5)), float(z))
    cm.add(surface_patch(bw_grid, normal_hint_tr=(0, -1, 0), uv_rect=u_rust, thick_vec_tr=(0, 9.0, 0)),
           0, 1, SH_MATTE, rgb_rust, crease=48.0)
    for z_rib in (-300, -180, -60, 60):
        cm.add(bevel_box((0, 532 - drop, z_rib), (465, 12, 16), bevel=2, uv_rect=u_char), 0, 1, SH_MATTE, rgb_char)
    for s in (-1, 1):
        cm.add(bevel_box((s * 235, 225 - drop, 600), (125, 140, 400), bevel=12, uv_rect=u_rust), 0, 1, SH_MATTE, rgb_rust)
        cm.add(tube_path([(s * 100, 285 - drop, 455), (s * 145, 305 - drop, 595), (s * 125, 248 - drop, 755)],
                         14.0, n=8, uv_rect=u_char), 0, 1, SH_MATTE, rgb_char)
    cm.add(bevel_box((0, 178 - drop, -335), (535, 38, 175), bevel=5, uv_rect=u_char), 0, 1, SH_MATTE, rgb_char)
    cm.add(bevel_box((0, 295 - drop, -435), (535, 175, 32), bevel=5, rot=rot_axis((1, 0, 0), -16.0), uv_rect=u_rust), 0, 1, SH_MATTE, rgb_rust)
    cm.add(bar_between((155, 315 - drop, 285), (155, 338 - drop, 200), 13.0, n=8, uv_rect=u_char), 0, 1, SH_MATTE, rgb_char)
    ang = np.linspace(0.0, math.tau, 16, endpoint=False)
    sw_pts = [(155.0 + 62.0 * math.cos(a), 338.0 - drop + 55.0 * math.sin(a), 200.0 + 24.0 * math.sin(a)) for a in ang]
    cm.add(tube_path(sw_pts, 7.0, n=8, closed_path=True, caps=False, uv_rect=u_rust), 0, 1, SH_MATTE, rgb_rust)

    cb.add_box(0, (0, 195, -10), (630, 210, 1640), rgb_char)
    cb.add_box(0, (0, 415, -120), (500, 180, 560), rgb_rust)

    return cm, cb


if __name__ == '__main__':
    with tempfile.TemporaryDirectory(prefix='wb_test_') as td:
        hulls = run_subsurf_hulls({'wendover': hull_spec(False), 'wendover_taxi': hull_spec(True)}, Path(td))
        for label, fn in [
            ('saloon', lambda: build_wendover(False, hulls['wendover'])),
            ('taxi', lambda: build_wendover(True, hulls['wendover_taxi'])),
            ('wreck', build_wendover_wreck),
        ]:
            cm, cb = fn()
            D = cm.finalize()
            print(f'wendover {label:6s}: HD tris={len(D["F"]):6d} verts={len(D["V"]):6d} bones_used={sorted(set(D["bone"].tolist()))}')
