"""Moorland 90 Short-Wheelbase 3-Door 4x4 Utility Wagon (slot 140) + burnt shell (slot 59).

Round 2 Blender Catmull-Clark subdivided true short-wheelbase 3-door "90":
  - Faithfully matches vart/art/moorland90/ L1-L7 (L=1760 including spare wheel z=-906..+850,
    short body z=-745..+795, W_slab=748, W_flares=816, W_mirrors=864, H_roof=882, H_rack=950,
    WB=1060, ax=+-530, Track=676, R_tyre=182, R_rim=116, sill h=174).
  - Strictly 3-door "90" architecture: ONLY two upright front side doors (z=-125..+295), ZERO
    rear passenger doors / C-pillar, ONE wide sliding rear side window (z=-690..-175) with center
    mullion, short 215-u rear overhang, flat vertical rear wall with left-hinged tailgate (bone 15)
    + full-size spare wheel (bone 17) + dual vertical rear-corner quarter windows.
  - Raised central power-bulge bonnet sculpted seamlessly into the subdivided hull, rounded classic
    roof cant-rails (solid Estate Green, NO alpine windows), flat slatted expedition roof rack
    (bone 28), matte-black 3-slat grille fascia with flush square headlamps & vertical amber
    indicators, chamfered front bumper + A-bar + silver bash plate, angular trapezoidal matte-black
    wheel-arch flares, front & rear mudflaps, and 5-spoke dark gunmetal off-road wheels.
  - 29 depth-first bones (glass_rear=16 & spare_wheel=17 parented to boot=15; roof_rack=28 on 0).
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
from rig_manifest import MOORLAND90
from textures import BODY_UV, DAMAGE_UV, GLASS_LIGHTS_UV, INTERIOR_UV


def _uv_table() -> Dict[str, List[float]]:
    tbl = {k: list(v) for k, v in BODY_UV.items()}
    for k, v in GLASS_LIGHTS_UV.items():
        tbl[k] = list(v)
    return tbl


def hull_spec() -> dict:
    """Blueprint-traced Catmull-Clark quad cage for short-wheelbase 3-door Moorland 90."""
    # Cross-section ring K=9 on +X half:
    # [0:bot_c, 1:sill_in, 2:sill_out, 3:mid_slab, 4:waist_lip, 5:belt_top, 6:upper_wall, 7:cant_rail, 8:top_c]
    # Crisp-yet-beveled classic utility creases; raised central power-bulge bonnet at z=+315..+788!
    stations = [
        # Flat vertical rear body wall at z = -745 (short 215-u rear overhang behind axle -530!)
        dict(z=-746, crease=0.68, pts=[
            [0, 198], [260, 198], [356, 206], [372, 385], [372, 548], [362, 566], [338, 818], [285, 876], [0, 886]]),
        dict(z=-690, crease=0.0, pts=[
            [0, 184], [275, 184], [368, 194], [378, 385], [378, 550], [368, 568], [342, 822], [288, 880], [0, 890]]),
        # Rear quarter over rear axle (z = -530) & wide sliding rear side window bay (-690..-175)
        dict(z=-530, crease=0.0, pts=[
            [0, 174], [280, 174], [370, 182], [380, 385], [380, 552], [368, 570], [342, 828], [288, 892], [0, 902]]),
        dict(z=-320, crease=0.0, pts=[
            [0, 174], [280, 174], [370, 182], [380, 385], [380, 552], [368, 570], [342, 828], [288, 892], [0, 902]]),
        # B-pillar & upright front doors (z = -125..+295)
        dict(z=-125, crease=0.0, pts=[
            [0, 174], [280, 174], [370, 182], [380, 385], [380, 552], [368, 570], [342, 828], [288, 892], [0, 902]]),
        dict(z=65, crease=0.0, pts=[
            [0, 174], [280, 174], [370, 182], [380, 385], [380, 552], [368, 570], [342, 828], [288, 890], [0, 900]]),
        # Top of raked windscreen header (z = +178)
        dict(z=182, crease=0.38, z_curve=[0, 0, 0, 0, 0, 0, 12, 6, 4], pts=[
            [0, 174], [280, 174], [370, 182], [380, 385], [380, 552], [368, 570], [344, 816], [286, 864], [0, 872]]),
        # Windscreen cowl / base of front wing & raised central power-bulge bonnet (z = +302)
        dict(z=304, crease=0.35, pts=[
            [0, 174], [280, 174], [370, 182], [380, 385], [380, 550], [364, 560], [238, 564], [202, 594], [0, 598]]),
        # Front wing & sculpted raised power-bulge bonnet (z = +465, +635, +755)
        dict(z=465, crease=0.0, pts=[
            [0, 174], [280, 174], [370, 182], [380, 385], [380, 548], [362, 558], [232, 560], [194, 588], [0, 592]]),
        dict(z=635, crease=0.0, pts=[
            [0, 180], [278, 180], [368, 188], [378, 382], [378, 544], [358, 554], [220, 554], [182, 574], [0, 578]]),
        dict(z=755, crease=0.22, pts=[
            [0, 198], [272, 198], [362, 206], [372, 378], [372, 536], [348, 546], [212, 544], [174, 556], [0, 560]]),
        # Upright slightly beveled front grille bulkhead at z = +795
        dict(z=794, crease=0.68, pts=[
            [0, 218], [262, 218], [350, 226], [362, 376], [362, 524], [336, 534], [206, 532], [166, 538], [0, 540]]),
    ]

    # Angular trapezoidal Defender wheel-arch cutouts!
    arches = [
        dict(z=530.0, h=182.0, r=204.0, shape='trapezoid', min_x=230.0, sill_h=174.0),
        dict(z=-530.0, h=182.0, r=204.0, shape='trapezoid', min_x=230.0, sill_h=174.0),
    ]

    bisect_planes = [
        # ONLY two front side door shut lines: rear B-pillar z = -125, front A-pillar z = +295!
        dict(pt=(0, 450, 295), no=(0, 0, 1), box=(-400, 400, 170, 575, 260, 330)),
        dict(pt=(0, 500, -125), no=(0, 0, 1), box=(-400, 400, 170, 860, -160, -90)),
        # Bonnet cowl & raised-bulge wing shut lines (z = +315, |x| = 235)
        dict(pt=(0, 575, 315), no=(0, 0, 1), box=(-265, 265, 535, 615, 280, 350)),
        dict(pt=(235, 555, 555), no=(1, 0, 0), box=(200, 270, 515, 610, 305, 805)),
        dict(pt=(-235, 555, 555), no=(1, 0, 0), box=(-270, -200, 515, 610, 305, 805)),
        # Rear left-hinged vertical tailgate seams (|x| = 225, h = 250, h = 835 at z = -745)
        dict(pt=(225, 540, -745), no=(1, 0, 0), box=(190, 260, 235, 850, -785, -705)),
        dict(pt=(-225, 540, -745), no=(1, 0, 0), box=(-260, -190, 235, 850, -785, -705)),
        dict(pt=(0, 250, -745), no=(0, 1, 0), box=(-245, 245, 215, 285, -785, -705)),
        dict(pt=(0, 835, -745), no=(0, 1, 0), box=(-245, 245, 800, 870, -785, -705)),
        # Crisp beltline & side window frame cuts matching L2 blueprint exactly (h=574..758; windscreen keeps 582..804!)
        dict(pt=(0, 576, -200), no=(0, 1, 0), box=(-390, 390, 548, 608, -735, 240)),
        dict(pt=(0, 758, -200), no=(0, 1, 0), box=(-375, 375, 732, 788, -735, 210)),
        dict(pt=(0, 582, 245), no=(0, 1, 0), box=(-350, 350, 556, 610, 175, 320)),
        dict(pt=(0, 804, 210), no=(0, 1, 0), box=(-350, 350, 778, 834, 145, 260)),
        # Crisp angled A-pillar side window cut (h=574,z=201 -> h=758,z=108) & front door rear edge (z=-104)
        dict(pt=(0, 574, 201), no=(0, -0.451, -0.892), box=(-395, 395, 562, 774, 85, 230)),
        dict(pt=(0, 665, -104), no=(0, 0, 1), box=(-390, 390, 564, 774, -134, -76)),
        # Crisp windscreen left/right vertical pillar cuts (|x| = 312)
        dict(pt=(312, 700, 235), no=(1, 0, 0), box=(280, 355, 575, 825, 145, 325)),
        dict(pt=(-312, 700, 235), no=(1, 0, 0), box=(-355, -280, 575, 825, 145, 325)),
        # Single wide rear sliding window vertical edges matching L2 blueprint (z=-686..-232!)
        dict(pt=(0, 665, -232), no=(0, 0, 1), box=(-390, 390, 564, 774, -262, -202)),
        dict(pt=(0, 665, -686), no=(0, 0, 1), box=(-390, 390, 564, 774, -716, -656)),
        # Crisp rear tailgate window & twin vertical corner quarter-window cuts (z = -745)
        dict(pt=(0, 608, -745), no=(0, 1, 0), box=(-350, 350, 585, 635, -780, -710)),
        dict(pt=(0, 808, -745), no=(0, 1, 0), box=(-350, 350, 785, 835, -780, -710)),
        dict(pt=(192, 708, -745), no=(1, 0, 0), box=(165, 220, 595, 825, -780, -710)),
        dict(pt=(-192, 708, -745), no=(1, 0, 0), box=(-220, -165, 595, 825, -780, -710)),
        dict(pt=(248, 708, -745), no=(1, 0, 0), box=(228, 272, 595, 825, -780, -710)),
        dict(pt=(-248, 708, -745), no=(1, 0, 0), box=(-272, -228, 595, 825, -780, -710)),
        dict(pt=(318, 708, -745), no=(1, 0, 0), box=(292, 345, 595, 825, -780, -710)),
        dict(pt=(-318, 708, -745), no=(1, 0, 0), box=(-345, -292, 595, 825, -780, -710)),
    ]

    # The doors' own outline above and below those two shut lines: under the gutter, down the windscreen pillar at the slope of the glass,
    # along the belt to the hinge post, and over the sill. Without a cut whole triangles go to one side or the other, and the edge has teeth.
    door = [(-125.0, 196.0), (295.0, 196.0), (295.0, 576.0), (246.0, 576.0), (246.0-236.0*0.5056, 812.0), (-125.0, 812.0)]
    bisect_planes += [
        dict(pt=(0, 812, 0), no=(0, 1, 0), box=(-400, 400, 740, 885, -230, 235)),
        dict(pt=(0, 576, 246), no=(0, -0.451, -0.892), box=(-400, 400, 540, 880, 70, 345)),
        dict(pt=(0, 576, 270), no=(0, 1, 0), box=(-400, 400, 540, 615, 200, 345)),
        dict(pt=(0, 196, 85), no=(0, 1, 0), box=(-400, 400, 168, 300, -230, 400)),
    ]

    window_rules = [
        # Upright raked flat-ish windscreen (bone 22 -> cloned to bone 23 cracked!)
        dict(bone=22, seal_bone=0, map_mode='xh', ax=(0, 312), h=(582, 804), z=(165, 312), nz_min=0.45),
        # ONLY TWO front side door windows (left=11, right=13) aligned to exact L2 blueprint bounds!
        dict(bone=11, seal_bone=10, x=(-390, -295), h=(576, 758), z=(-104, 205), nax_min=0.65,
             sym_planes=[(0.0, 574.0, 201.0, 0.0, -0.451, -0.892)]),
        dict(bone=13, seal_bone=12, x=(295, 390), h=(576, 758), z=(-104, 205), nax_min=0.65,
             sym_planes=[(0.0, 574.0, 201.0, 0.0, -0.451, -0.892)]),
        # ONE single wide rear sliding side window per side (bone 0, z=-686..-232, h=576..758 — NO C-pillar!)
        dict(bone=0, seal_bone=0, ax=(295, 390), h=(576, 758), z=(-686, -232), nax_min=0.65),
        # Wide rear tailgate window (bone 16, child of boot=15!)
        dict(bone=16, seal_bone=15, map_mode='xh', ax=(0, 192), h=(608, 808), z=(-775, -715), nz_max=-0.65),
        # Twin tall narrow rear-corner vertical quarter windows flanking tailgate (bone 0!)
        dict(bone=0, seal_bone=0, map_mode='xh', ax=(248, 318), h=(608, 808), z=(-775, -715), nz_max=-0.65),
    ]

    panel_rules = [
        # Raised central power-bulge bonnet (bone 14)
        dict(bone=14, ax=(0, 235), z=(315, 795), h=(525, 625), nh_min=0.40, uv_key='paint', ao=True, backface_dark=True),
        # Left-hinged vertical tailgate (bone 15)
        dict(bone=15, ax=(0, 225), z=(-775, -715), h=(250, 835), nz_max=-0.55, uv_key='paint', ao=True, backface_dark=True),
        # Front wings flanking bonnet (bones 20 left, 21 right)
        dict(bone=20, x=(-400, -225), z=(295, 805), h=(170, 580), uv_key='paint', ao=True, backface_dark=False),
        dict(bone=21, x=(225, 400), z=(295, 805), h=(170, 580), uv_key='paint', ao=True, backface_dark=False),
        # ONLY two front side doors (bones 10 left, 12 right; z = -125..+295)
        dict(bone=10, x=(-400, -295), outline=door, h=(174, 842), uv_key='paint', ao=True, backface_dark=True, back_offset=14.0, fold=14.0, sill=(205.0, 110.0)),
        dict(bone=12, x=(295, 400), outline=door, h=(174, 842), uv_key='paint', ao=True, backface_dark=True, back_offset=14.0, fold=14.0, sill=(205.0, 110.0)),
        # Roof canopy (Q1 roof_paint so Coastguard Navy livery tints contrasting pale roof while Estate Green stays green!)
        dict(bone=0, h=(828, 910), z=(-750, 200), nh_min=0.35, uv_key='roof_paint', ao=True, backface_dark=False),
        # Underbody floor pan matte black
        dict(bone=0, h=(0, 185), nh_max=-0.55, uv_key='matte_black', shader=0, ao=False, backface_dark=False),
    ]

    # Flush surface-projected front fascia & rear corner details
    projected_patches: List[dict] = []
    # Full-width matte-black front grille surround fascia (bone 0)
    fg_g = [[[float(x), float(h), 806.0] for x in np.linspace(-354.0, 354.0, 9)] for h in np.linspace(376.0, 514.0, 4)]
    projected_patches.append(dict(
        grid=fg_g, bone=0, layer=TEX_BODY, shader=SH_MATTE, rgb=[28, 30, 34],
        uv_rect=list(BODY_UV['matte_black']), lift=4.5,
    ))
    # Central 3-slat matte grille core (bone 0)
    gc_g = [[[float(x), float(h), 808.0] for x in np.linspace(-205.0, 205.0, 7)] for h in np.linspace(388.0, 504.0, 4)]
    projected_patches.append(dict(
        grid=gc_g, bone=0, layer=TEX_BODY, shader=SH_MATTE, rgb=[34, 36, 40],
        uv_rect=list(BODY_UV['grille']), lift=7.0,
    ))
    # Flush rounded-square clear headlamps + vertical amber indicators (bones 24 FL, 25 FR)
    for s, b_lt in ((-1, 24), (1, 25)):
        hl_g = [[[float(s * xf), float(h), 808.0] for xf in np.linspace(232.0, 348.0, 5)] for h in np.linspace(410.0, 496.0, 4)]
        projected_patches.append(dict(
            grid=hl_g, bone=b_lt, layer=TEX_GLASS, shader=SH_GLASS, rgb=[228, 232, 236],
            uv_rect=list(GLASS_LIGHTS_UV['headlamp']), lift=8.5, flip_u=(s < 0),
        ))
    # Vertical stacked rectangular rear light clusters (bones 26 RL, 27 RR)
    for s, b_rl in ((-1, 26), (1, 27)):
        tl_g = [[[float(s * xf), float(h), -756.0] for xf in np.linspace(322.0, 362.0, 3)] for h in np.linspace(312.0, 502.0, 5)]
        projected_patches.append(dict(
            grid=tl_g, bone=b_rl, layer=TEX_GLASS, shader=SH_GLASS, rgb=[205, 58, 32],
            uv_rect=list(GLASS_LIGHTS_UV['taillamp']), lift=6.5, flip_u=(s > 0),
        ))

    return dict(
        stations=stations,
        rear_tip_z=-750.0,
        front_tip_z=800.0,
        # Crisp-yet-smoothly-beveled classic utility body creases (waist lip & flat roof edge gently softened!)
        long_creases=[0.0, 0.45, 0.45, 0.0, 0.45, 0.35, 0.25, 0.15, 0.0],
        long_crease_z_ranges={'6': [295.0, 800.0], '7': [295.0, 800.0]},
        subsurf_levels=2,
        arches=arches,
        bisect_planes=bisect_planes,
        window_rules=window_rules,
        panel_rules=panel_rules,
        default_panel=dict(bone=0, layer=TEX_BODY, shader=SH_PAINT, uv_key='paint', ao=True),
        uv_table=_uv_table(),
        clean_windscreen_bone=22,
        cracked_windscreen_bone=23,
        window_recess=5.5,
        projected_patches=projected_patches,
    )


def build_moorland90(prebuilt_hull: Optional[dict] = None) -> Tuple[CarMesh, ClassicBuilder]:
    """Assemble Round 2 short-wheelbase 3-door Moorland 90."""
    spec = MOORLAND90
    cm = CarMesh(spec, is_wreck=False)
    cb = ClassicBuilder(spec, is_wreck=False)

    rgb_body = spec.hero_paint
    rgb_roof = spec.hero_roof_paint
    rgb_trim = (30, 32, 36)
    rgb_silver = (178, 182, 186)
    rgb_int = (56, 58, 64)

    # --- 1. Subdivided Short-Wheelbase 3-Door Body Hull (Blender 4.4.1 Catmull-Clark Level 2) ---
    if prebuilt_hull is None:
        with tempfile.TemporaryDirectory(prefix='m90_hull_') as td:
            prebuilt_hull = run_subsurf_hulls({'moorland90': hull_spec()}, Path(td))['moorland90']
    cm.add_hull_data(prebuilt_hull, rgb_body)

    # --- 2. Angular Trapezoidal Matte-Black Wheel-Arch Flares & Dark Inner Wheel-Well Tubs ---
    for s in (-1, 1):
        for az, b_flare in ((530.0, 20 if s < 0 else 21), (-530.0, 0)):
            r = 204.0
            # Angular trapezoidal Defender eyebrow flare protruding cleanly out to +-414!
            flare_pts = [
                (s * 412.0, 184.0, az - r * 1.05),
                (s * 414.0, 336.0, az - r * 0.72),
                (s * 414.0, 386.0, az - r * 0.44),
                (s * 414.0, 386.0, az + r * 0.44),
                (s * 414.0, 336.0, az + r * 0.72),
                (s * 412.0, 184.0, az + r * 1.05),
            ]
            # Extruded trapezoidal arch flare band (inner edge hugs slab +-372, outer edge +-408!)
            r_in = np.array([P(s * 370.0, h + 14.0, z) for _, h, z in flare_pts])
            r_out = np.array([P(x, h + 6.0, z) for x, h, z in flare_pts])
            r_bot = np.array([P(x, h - 14.0, z) for x, h, z in flare_pts])
            r_tub = np.array([P(s * 225.0, h - 10.0, z) for _, h, z in flare_pts])
            Vf, Ff, UVf = grid_mesh([r_in, r_out, r_bot, r_tub], closed_u=False, uv_rect=BODY_UV['matte_black'])
            nf = np.cross(Vf[Ff[:, 1]] - Vf[Ff[:, 0]], Vf[Ff[:, 2]] - Vf[Ff[:, 0]]).sum(axis=0)
            if float(nf[0] * s) < 0:
                Ff = Ff[:, ::-1]
                UVf = UVf[:, ::-1, :]
            cm.add((Vf, np.vstack([Ff, Ff[:, ::-1]]), np.vstack([UVf, UVf[:, ::-1, :]])),
                   b_flare, TEX_BODY, SH_MATTE, rgb_trim, ao_rect=BODY_UV['matte_black'], crease=30.0)

        # Big square matte-black rear mudflaps & front mudflaps (huge Rear & Side silhouette feature!)
        cm.add(bevel_box((s * 328.0, 140.0, -736.0), (144.0, 166.0, 12.0), bevel=2.5, uv_rect=BODY_UV['matte_black']),
               0, TEX_BODY, SH_MATTE, rgb_trim)
        cm.add(bevel_box((s * 332.0, 144.0, 336.0), (132.0, 138.0, 10.0), bevel=2.0, uv_rect=BODY_UV['matte_black']),
               0, TEX_BODY, SH_MATTE, rgb_trim)

    # --- 3. Four Chunky All-Terrain Tyres & 5-Spoke Dark Gunmetal Wheels (bones 2..9) ---
    for idx, (cx, cz, side) in enumerate([
        (-338.0, 530.0, -1), (338.0, 530.0, 1), (-338.0, -530.0, -1), (338.0, -530.0, 1),
    ]):
        add_wheel_assembly(
            cm, cb, (cx, 182.0, cz), side, 182.0, 116.0, 134.0,
            rim_bone=2 + idx * 2, tyre_bone=3 + idx * 2, style='moorland90',
        )

    # --- 4. Front Matte-Black 3-Slat Grille Bars, Chamfered Bumper, A-Bar & Silver Bash Plate ---
    # 3 crisp raised horizontal matte-black grille slats across front opening (bone 0)
    for gh in (406.0, 446.0, 486.0):
        cm.add(bevel_box((0, gh, 804.0), (402.0, 16.0, 16.0), bevel=3.0, uv_rect=BODY_UV['satin_black']),
               0, TEX_BODY, SH_MATTE, rgb_trim)
    # Chamfered matte-black front steel bumper (bone 18, protruding cleanly to z = +848!)
    cm.add(bevel_box((0, 282.0, 822.0), (792.0, 62.0, 54.0), bevel=8.0, uv_rect=BODY_UV['matte_black']),
           18, TEX_BODY, SH_MATTE, rgb_trim)
    # Flush rectangular fog lamps & chunky tow D-shackle brackets on front bumper (bone 18)
    for sx in (-1, 1):
        cm.add(bevel_box((sx * 298.0, 282.0, 850.0), (62.0, 28.0, 8.0), bevel=2.0, uv_rect=GLASS_LIGHTS_UV['headlamp']),
               18, TEX_GLASS, SH_GLASS, (226, 230, 236))
        cm.add(bevel_box((sx * 164.0, 274.0, 854.0), (26.0, 44.0, 22.0), bevel=4.0, uv_rect=BODY_UV['dark_grey']),
               18, TEX_BODY, SH_MATTE, (58, 62, 68))
    # Trapezoidal matte-black tubular A-bar rising from front bumper (bone 18)
    abar_pts = [
        (-196.0, 304.0, 834.0),
        (-142.0, 392.0, 844.0),
        (142.0, 392.0, 844.0),
        (196.0, 304.0, 834.0),
    ]
    cm.add(tube_path(abar_pts, 13.5, n=8, caps=True, uv_rect=BODY_UV['satin_black']),
           18, TEX_BODY, SH_MATTE, rgb_trim)
    cm.add(bar_between((-164.0, 344.0, 840.0), (164.0, 344.0, 840.0), 10.0, n=7, uv_rect=BODY_UV['satin_black']),
           18, TEX_BODY, SH_MATTE, rgb_trim)
    # Brushed silver ribbed front sump bash/skid plate curving underneath bumper (bone 18, intuitive x,h,z!)
    skid_pts = np.array([
        [(-232.0, 250.0, 818.0), (0.0, 250.0, 824.0), (232.0, 250.0, 818.0)],
        [(-225.0, 192.0, 772.0), (0.0, 192.0, 776.0), (225.0, 192.0, 772.0)],
        [(-216.0, 170.0, 668.0), (0.0, 170.0, 672.0), (216.0, 170.0, 668.0)],
    ])
    cm.add(surface_patch(skid_pts, normal_hint_tr=(0, 0.7, 0.7), uv_rect=BODY_UV['accent_main'], thick_vec_tr=(0, -10.0, -6.0)),
           18, TEX_BODY, SH_METAL, rgb_silver)
    cb.add_box(18, (0, 285, 822), (795, 76, 62), rgb_trim)

    # --- 5. Rear Heavy Crossmember Bumper, Tow Pintle, Exhaust & Tailgate Spare Wheel ---
    cm.add(bevel_box((0, 250.0, -764.0), (776.0, 64.0, 42.0), bevel=6.0, uv_rect=BODY_UV['matte_black']),
           19, TEX_BODY, SH_MATTE, rgb_trim)
    cm.add(bevel_box((0, 224.0, -782.0), (88.0, 56.0, 34.0), bevel=5.0, uv_rect=BODY_UV['dark_grey']),
           19, TEX_BODY, SH_MATTE, (54, 58, 62))
    cm.add(cylinder((-328.0, 196.0, -748.0), (0, 0, -1), 16.0, 52.0, n=10, uv_rect=BODY_UV['chrome']),
           0, TEX_BODY, SH_METAL, (195, 200, 206))
    cb.add_box(19, (0, 250, -764), (776, 64, 42), rgb_trim)

    # External matte-black tailgate hinges (left edge x=-224, bone 15) + rear plate mount
    for hh in (350.0, 565.0, 770.0):
        cm.add(bevel_box((-226.0, hh, -752.0), (26.0, 28.0, 14.0), bevel=2.5, uv_rect=BODY_UV['matte_black']),
               15, TEX_BODY, SH_MATTE, rgb_trim)
    # Full-size rear spare wheel mounted on tailgate (bone 17, child of boot=15! spans z = -898..-758)
    # Tyre lies in XY plane facing -Z (rear)!
    sp_center = (0.0, 492.0, -828.0)
    sp_tyre_r = 184.0
    sp_rim_r = 114.0
    sp_w = 138.0
    # Chunky spare tyre carcass (revolved around Z axis!)
    n_sp = 22
    th_sp = np.linspace(0.0, math.tau, n_sp, endpoint=False)
    prof_sp = [
        (sp_rim_r, -sp_w * 0.44),
        (sp_rim_r + 22.0, -sp_w * 0.50),
        (sp_tyre_r - 12.0, -sp_w * 0.49),
        (sp_tyre_r, -sp_w * 0.36),
        (sp_tyre_r,  sp_w * 0.36),
        (sp_tyre_r - 12.0,  sp_w * 0.49),
        (sp_rim_r + 22.0,  sp_w * 0.50),
        (sp_rim_r,  sp_w * 0.44),
    ]
    sp_rings = []
    for r_p, dz_p in prof_sp:
        sp_rings.append(np.array([P(r_p * math.cos(a), 492.0 + r_p * math.sin(a), -828.0 + dz_p) for a in th_sp]))
    Vsp, Fsp, UVsp = grid_mesh(sp_rings, closed_u=True, uv_rect=(0.02, 0.52, 0.48, 0.98))
    cm.add((Vsp, Fsp, UVsp), 17, TEX_WHEEL, SH_MATTE, (32, 34, 38), crease=36.0)
    # Deep-dish 5-spoke spare rim facing -Z (bone 17)
    cm.add(cylinder((0.0, 492.0, -834.0), (0, 0, -1), sp_rim_r, 44.0, n=18, uv_rect=(0.015, 0.015, 0.485, 0.485)),
           17, TEX_WHEEL, SH_METAL, (96, 100, 106))
    for k in range(5):
        ang_k = k * math.tau / 5.0 + 0.3
        cm.add(bar_between((0.0, 492.0, -856.0),
                           (sp_rim_r * 0.85 * math.cos(ang_k), 492.0 + sp_rim_r * 0.85 * math.sin(ang_k), -862.0),
                           17.0, n=6, uv_rect=(0.015, 0.015, 0.485, 0.485)),
               17, TEX_WHEEL, SH_METAL, (108, 112, 118))
    cm.add(cylinder((0.0, 492.0, -854.0), (0, 0, -1), 32.0, 26.0, n=12, uv_rect=(0.015, 0.015, 0.485, 0.485)),
           17, TEX_WHEEL, SH_METAL, (88, 92, 98))
    # Tailgate carrier bracket behind spare
    cm.add(cylinder((0.0, 492.0, -764.0), (0, 0, -1), 54.0, 56.0, n=10, uv_rect=BODY_UV['matte_black']),
           15, TEX_BODY, SH_MATTE, rgb_trim)
    cb.add_box(17, (0, 492, -828), (350, 350, 136), rgb_trim)

    # --- 6. Front Doors Hardware: Upright Rectangular Mirrors (+-432!), External Hinges, Handles & Rear Mullion ---
    for s, b_door in ((-1, 10), (1, 12)):
        # Upright rectangular black wing mirror on tubular arm (h = 560..640 matching Front/Rear L2!)
        cm.add(bar_between((s * 366.0, 558.0, 255.0), (s * 412.0, 572.0, 244.0), 7.5, n=6, uv_rect=BODY_UV['matte_black']),
               b_door, TEX_BODY, SH_MATTE, rgb_trim)
        cm.add(bar_between((s * 412.0, 572.0, 244.0), (s * 412.0, 608.0, 244.0), 7.5, n=6, uv_rect=BODY_UV['matte_black']),
               b_door, TEX_BODY, SH_MATTE, rgb_trim)
        cm.add(bevel_box((s * 416.0, 600.0, 242.0), (34.0, 82.0, 24.0), bevel=5.5, uv_rect=BODY_UV['matte_black']),
               b_door, TEX_BODY, SH_MATTE, rgb_trim)
        cm.add(quad_patch([
            (s * 402, 564, 229), (s * 430, 564, 229), (s * 430, 636, 229), (s * 402, 636, 229),
        ], normal_hint_tr=(0, 0, -1), uv_rect=BODY_UV['chrome']), b_door, TEX_BODY, SH_METAL, (196, 200, 206))
        # Exposed external matte-black door hinges & utility grab handle
        for hh in (285.0, 498.0):
            cm.add(bevel_box((s * 380.0, hh, 282.0), (14.0, 26.0, 32.0), bevel=2.5, uv_rect=BODY_UV['matte_black']),
                   b_door, TEX_BODY, SH_MATTE, rgb_trim)
        cm.add(bevel_box((s * 382.0, 472.0, -68.0), (14.0, 20.0, 62.0), bevel=3.5, uv_rect=BODY_UV['matte_black']),
               b_door, TEX_BODY, SH_MATTE, rgb_trim)
        # Side wing amber repeater indicator & side intake vent on front wing (bones 20/21)
        b_wing = 20 if s < 0 else 21
        cm.add(bevel_box((s * 378.0, 496.0, 680.0), (10.0, 14.0, 30.0), bevel=2.5, uv_rect=GLASS_LIGHTS_UV['taillamp']),
               b_wing, TEX_GLASS, SH_GLASS, (226, 138, 22))
        cm.add(bevel_box((s * 376.0, 488.0, 368.0), (10.0, 58.0, 52.0), bevel=2.0, uv_rect=BODY_UV['grille']),
               b_wing, TEX_BODY, SH_MATTE, rgb_trim)
        # Vertical matte-black sliding divider mullion in middle of wide rear side window (bone 0, z=-463!)
        cm.add(bar_between((s * 356.0, 578.0, -463.0), (s * 342.0, 758.0, -463.0), 6.5, n=6, uv_rect=BODY_UV['matte_black']),
               0, TEX_BODY, SH_MATTE, rgb_trim)
        # Classic proxies for opening front doors & wings
        cb.add_box(b_door, (s * 365, 510, 85), (36, 620, 415), rgb_body)
        cb.add_box(b_wing, (s * 330, 380, 545), (120, 340, 490), rgb_body)

    # Windscreen wipers
    for wx in (-125.0, 125.0):
        cm.add(bar_between((wx - 75.0, 594.0, 294.0), (wx + 85.0, 608.0, 286.0), 3.5, n=5, uv_rect=BODY_UV['matte_black']),
               0, TEX_BODY, SH_MATTE, rgb_trim)

    # --- 7. Flat Slatted Matte-Black Expedition Roof Rack (bone 28, h = 886..938, z = -732..+95) ---
    rack_hw = 296.0
    rack_z0, rack_z1 = -732.0, 95.0
    rack_h_base = 888.0
    rack_h_top = 936.0
    for sx in (-1, 1):
        # Lower horizontal perimeter rail & stepped upper perimeter basket rail (tapers slightly at front!)
        cm.add(bar_between((sx * rack_hw, rack_h_base, rack_z0), (sx * rack_hw, rack_h_base, rack_z1), 11.5, n=7,
                           uv_rect=BODY_UV['satin_black']), 28, TEX_BODY, SH_MATTE, rgb_trim)
        top_pts = [
            (sx * rack_hw, rack_h_top, rack_z0 + 8.0),
            (sx * rack_hw, rack_h_top, -35.0),
            (sx * rack_hw, rack_h_base + 14.0, rack_z1 - 12.0),
        ]
        cm.add(tube_path(top_pts, 8.5, n=7, caps=True, uv_rect=BODY_UV['satin_black']),
               28, TEX_BODY, SH_MATTE, rgb_trim)
        # Vertical stanchions connecting lower & upper rails
        for sz in (-715.0, -485.0, -255.0, -35.0):
            cm.add(bar_between((sx * rack_hw, rack_h_base, sz), (sx * rack_hw, rack_h_top, sz), 7.0, n=6,
                               uv_rect=BODY_UV['satin_black']), 28, TEX_BODY, SH_MATTE, rgb_trim)
        # 3 chunky gutter-clamp roof legs per side (matching L1 & L2!)
        for lz in (-685.0, -310.0, 52.0):
            cm.add(bar_between((sx * 336.0, 822.0, lz), (sx * rack_hw, rack_h_base, lz), 10.0, n=6,
                               uv_rect=BODY_UV['matte_black']), 28, TEX_BODY, SH_MATTE, rgb_trim)
            cm.add(bevel_box((sx * 338.0, 824.0, lz), (18.0, 26.0, 26.0), bevel=2.0, uv_rect=BODY_UV['matte_black']),
                   28, TEX_BODY, SH_MATTE, rgb_trim)
    # 7 flat expedition cross-slats + front & rear upper horizontal tie-bars (solid front/rear silhouette!)
    for zs in np.linspace(rack_z0 + 12.0, rack_z1 - 12.0, 7):
        cm.add(bevel_box((0, rack_h_base, float(zs)), (rack_hw * 2.0, 14.0, 26.0), bevel=2.0, uv_rect=BODY_UV['satin_black']),
               28, TEX_BODY, SH_MATTE, rgb_trim)
    cm.add(bar_between((-rack_hw, rack_h_top, rack_z0 + 8.0), (rack_hw, rack_h_top, rack_z0 + 8.0), 9.0, n=7,
                       uv_rect=BODY_UV['satin_black']), 28, TEX_BODY, SH_MATTE, rgb_trim)
    cm.add(bar_between((-rack_hw, rack_h_top, -35.0), (rack_hw, rack_h_top, -35.0), 9.0, n=7,
                       uv_rect=BODY_UV['satin_black']), 28, TEX_BODY, SH_MATTE, rgb_trim)
    # Front fairing bar between rack lower & upper rails matching Front Elevation silhouette
    cm.add(bevel_box((0, 0.5 * (rack_h_base + rack_h_top), -32.0), (rack_hw * 1.94, 24.0, 14.0), bevel=2.0,
                     uv_rect=BODY_UV['satin_black']), 28, TEX_BODY, SH_MATTE, rgb_trim)
    cb.add_box(28, (0, 922, -318), (628, 48, 825), rgb_trim)

    # --- 8. Ladder Frame, Live Axles, Engine Bay & Upright RHD 3-Door Utility Interior ---
    for sx in (-1, 1):
        cm.add(bevel_box((sx * 188.0, 212.0, 15.0), (48.0, 58.0, 1460.0), bevel=4.0, uv_rect=BODY_UV['matte_black']),
               0, TEX_BODY, SH_MATTE, rgb_trim)
    for az in (-530.0, 530.0):
        cm.add(cylinder((0, 182.0, az), (1, 0, 0), 30.0, 620.0, n=10, uv_rect=BODY_UV['matte_black']),
               0, TEX_BODY, SH_MATTE, rgb_trim)
        cm.add(cylinder((44.0, 182.0, az), (0, 0, 1), 54.0, 86.0, n=10, uv_rect=BODY_UV['dark_grey']),
               0, TEX_BODY, SH_MATTE, (54, 58, 62))
    add_engine_bay_block(cm, 0, 325.0, 760.0, 240.0, 225.0, 520.0)
    # Firewall & cabin floorpan
    cm.add(bevel_box((0, 375.0, 304.0), (695.0, 320.0, 24.0), uv_rect=BODY_UV['matte_black']),
           0, TEX_BODY, SH_MATTE, rgb_trim)
    cm.add(bevel_box((0, 228.0, -210.0), (690.0, 24.0, 1020.0), uv_rect=INTERIOR_UV['carpet']),
           0, TEX_INTERIOR, SH_MATTE, rgb_int)
    # Upright utility dashboard & RHD gauge pod
    cm.add(bevel_box((0, 528.0, 242.0), (675.0, 96.0, 102.0), bevel=8.0, uv_rect=INTERIOR_UV['dash']),
           0, TEX_INTERIOR, SH_MATTE, rgb_int)
    cm.add(bevel_box((178.0, 576.0, 226.0), (175.0, 34.0, 74.0), bevel=6.0, uv_rect=INTERIOR_UV['dash']),
           0, TEX_INTERIOR, SH_MATTE, rgb_int)
    cm.add(quad_patch([
        (248, 582, 188), (108, 582, 188), (108, 534, 192), (248, 534, 192),
    ], normal_hint_tr=(0, 0, -1), uv_rect=INTERIOR_UV['gauges']), 0, TEX_INTERIOR, SH_MATTE, (148, 168, 178))
    # Transmission tunnel, gearstick & transfer lever
    cm.add(bevel_box((0, 315.0, 105.0), (118.0, 145.0, 330.0), bevel=8.0, uv_rect=INTERIOR_UV['dash']),
           0, TEX_INTERIOR, SH_MATTE, rgb_int)
    cm.add(bar_between((0, 385.0, 138.0), (0, 488.0, 118.0), 7.5, n=6, uv_rect=INTERIOR_UV['dash']),
           0, TEX_INTERIOR, SH_MATTE, rgb_int)
    # RHD steering wheel on bone 1 (pivot (180, -565, 165))
    add_steering_wheel(cm, cb, 1, spec.bones[1].pivot, spec.steering_axis, radius=72.0, spokes=3)
    # Two upright front seats + inward-facing rear cargo wheelboxes & side benches (classic 90!)
    add_bolstered_seat(cm, 0, 180.0, 265.0, -5.0, 185.0, 195.0, 345.0, rgb_int, sport=False, recline_deg=11.0)
    add_bolstered_seat(cm, 0, -180.0, 265.0, -5.0, 185.0, 195.0, 345.0, rgb_int, sport=False, recline_deg=11.0)
    for sx in (-1, 1):
        cm.add(bevel_box((sx * 268.0, 315.0, -455.0), (156.0, 145.0, 520.0), bevel=6.0, uv_rect=INTERIOR_UV['carpet']),
               0, TEX_INTERIOR, SH_MATTE, rgb_int)
        cm.add(bevel_box((sx * 252.0, 405.0, -455.0), (124.0, 38.0, 460.0), bevel=6.0, uv_rect=INTERIOR_UV['seat']),
               0, TEX_INTERIOR, SH_MATTE, rgb_int)
    # Dark interior roof lining & rearview mirror
    cm.add(bevel_box((0, 856.0, -295.0), (570.0, 16.0, 860.0), bevel=4.0, uv_rect=INTERIOR_UV['carpet']),
           0, TEX_INTERIOR, SH_MATTE, rgb_int)
    cm.add(bevel_box((0, 786.0, 192.0), (74.0, 24.0, 14.0), bevel=3.0, uv_rect=BODY_UV['matte_black']),
           0, TEX_BODY, SH_MATTE, rgb_trim)

    # --- 9. Classic Chassis & Moveable Panel Low-Poly Proxies ---
    cb.add_box(0, (0, 365, 25), (740, 345, 1520), rgb_body)
    cb.add_box(0, (0, 715, -280), (685, 310, 920), rgb_roof)
    cb.add_box(14, (0, 565, 550), (465, 42, 470), rgb_body)
    cb.add_box(15, (0, 540, -745), (445, 580, 36), rgb_body)

    return cm, cb


def build_moorland90_wreck() -> Tuple[CarMesh, ClassicBuilder]:
    """Build compatible 29-bone padded burnt-out short-wheelbase 3-door Moorland 90 shell (bone 0 only)."""
    spec = MOORLAND90
    cm = CarMesh(spec, is_wreck=True)
    cb = ClassicBuilder(spec, is_wreck=True)
    drop = 66.0  # drops onto bare 116-u rims (tyre_r 182 -> rim_r 116)
    rgb_char = (52, 46, 42)
    rgb_rust = (106, 60, 36)
    u_char = DAMAGE_UV['charred']
    u_rust = DAMAGE_UV['rusted']
    rng = np.random.default_rng(59)

    # 1. Four bare scorched steel rims (bone 0)
    for cx, cz, s in ((-338, 530, -1), (338, 530, 1), (-338, -530, -1), (338, -530, 1)):
        add_bare_scorched_rim(cm, cb, (cx, 116.0, cz), s, 116.0, 128.0)

    # 2. Scorched ladder frame, live axles, diffs & bent steel bumper crossmembers (short z=-745..+795!)
    for sx in (-1, 1):
        cm.add(bevel_box((sx * 188, 212 - drop, 15), (50, 62, 1460), bevel=5, uv_rect=u_char), 0, 1, SH_MATTE, rgb_char)
        cm.add(bevel_box((sx * 352, 198 - drop, 60), (48, 42, 540), bevel=4, uv_rect=u_rust), 0, 1, SH_MATTE, rgb_rust)
    for az in (-530.0, 530.0):
        cm.add(cylinder((0, 116, az), (1, 0, 0), 32.0, 620.0, n=10, uv_rect=u_char), 0, 1, SH_MATTE, rgb_char)
        cm.add(cylinder((44, 116, az), (0, 0, 1), 56.0, 88.0, n=10, uv_rect=u_rust), 0, 1, SH_MATTE, rgb_rust)
    cm.add(bevel_box((0, 265 - drop, 818), (775, 54, 48), bevel=6, rot=rot_axis((0, 0, 1), 2.5), uv_rect=u_rust), 0, 1, SH_MATTE, rgb_rust)
    cm.add(bevel_box((0, 245 - drop, -762), (765, 52, 46), bevel=6, uv_rect=u_char), 0, 1, SH_MATTE, rgb_char)
    cm.add(bevel_box((0, 425 - drop, 788), (725, 155, 22), uv_rect=u_char), 0, 1, SH_MATTE, rgb_char)

    # 3. Charred short-wheelbase slab fenders & rear quarter tubs with trapezoidal arch cutouts!
    for s in (-1, 1):
        for z_a, z_b, az in ((295.0, 792.0, 530.0), (-745.0, -125.0, -530.0)):
            r = 200.0
            arch_pts = [
                (az - r * 1.02, 185.0 - drop),
                (az - r * 0.62, 182.0 - drop + r * 0.94),
                (az + r * 0.62, 182.0 - drop + r * 0.94),
                (az + r * 1.02, 185.0 - drop),
            ]
            bot_curve = [(z_a, 185.0 - drop)] + arch_pts + [(z_b, 185.0 - drop)]
            rings = []
            for fr in (0.0, 0.5, 1.0):
                ring = []
                for zp, hb in bot_curve:
                    hp = hb + (548.0 - drop - hb) * fr + float(rng.uniform(-3.5, 3.5))
                    xp = 374.0 + float(rng.uniform(-4.0, 4.0))
                    ring.append(P(s * xp, hp, zp))
                rings.append(np.array(ring))
            Vp, Fp, UVp = grid_mesh(rings, closed_u=False, uv_rect=u_rust if az > 0 else u_char)
            n_p = np.cross(Vp[Fp[:, 1]] - Vp[Fp[:, 0]], Vp[Fp[:, 2]] - Vp[Fp[:, 0]]).sum(axis=0)
            if float(n_p[0] * s) < 0:
                Fp = Fp[:, ::-1]
                UVp = UVp[:, ::-1, :]
            cm.add((Vp, np.vstack([Fp, Fp[:, ::-1]]), np.vstack([UVp, UVp[:, ::-1, :]])),
                   0, 1, SH_MATTE, rgb_rust if az > 0 else rgb_char, crease=48.0)

        # Open 3-door cabin pillars (A, B, D pillars + upper rails, ALL windows & doors gone!)
        cm.add(bar_between((s * 364, 555 - drop, 298), (s * 336, 828 - drop, 178), 20.0, n=7, uv_rect=u_rust), 0, 1, SH_MATTE, rgb_rust)
        cm.add(bar_between((s * 364, 555 - drop, -125), (s * 336, 828 - drop, -125), 20.0, n=7, uv_rect=u_char), 0, 1, SH_MATTE, rgb_char)
        cm.add(bar_between((s * 364, 555 - drop, -738), (s * 336, 825 - drop, -738), 26.0, n=7, uv_rect=u_rust), 0, 1, SH_MATTE, rgb_rust)
        cm.add(bar_between((s * 336, 828 - drop, 178), (s * 336, 825 - drop, -738), 18.0, n=7, uv_rect=u_char), 0, 1, SH_MATTE, rgb_char)
        cm.add(bevel_box((s * 295, 395 - drop, -740), (140, 290, 26), bevel=5, uv_rect=u_char), 0, 1, SH_MATTE, rgb_char)
        cm.add(bevel_box((s * 268, 315 - drop, -455), (156, 140, 520), bevel=5, uv_rect=u_rust), 0, 1, SH_MATTE, rgb_rust)

    # 4. Heat-warped short-wheelbase flat burnt roof skin
    rx = np.linspace(-338.0, 338.0, 11)
    rz = np.linspace(-742.0, 178.0, 13)
    r_grid = np.zeros((len(rz), len(rx), 3), dtype=np.float64)
    for i, z in enumerate(rz):
        for j, x in enumerate(rx):
            ax = abs(x)
            drop_x = 0.0 if ax < 280.0 else 36.0 * (((ax - 280.0) / 58.0) ** 1.6)
            sag = -16.0 * (1.0 - (x / 340.0) ** 2) * (1.0 - ((z + 282.0) / 465.0) ** 2)
            r_grid[i, j] = (x, 878.0 - drop - drop_x + sag + float(rng.uniform(-4.0, 4.0)), z)
    cm.add(surface_patch(r_grid, normal_hint_tr=(0, -1, 0), uv_rect=u_rust, thick_vec_tr=(0, 14.0, 0)),
           0, 1, SH_MATTE, rgb_rust, crease=48.0)

    # 5. Collapsed warped expedition roof rack sagging onto the burnt roof
    for sx in (-1, 1):
        pts = [
            (sx * 314, 888 - drop, 88),
            (sx * 302, 906 - drop, -180),
            (sx * 320, 874 - drop, -470),
            (sx * 308, 902 - drop, -720),
        ]
        cm.add(tube_path(pts, 8.5, n=7, uv_rect=u_char), 0, 1, SH_MATTE, rgb_char)
        for lz in (-685.0, -310.0, 52.0):
            cm.add(bar_between((sx * 336, 825 - drop, lz), (sx * 310, 886 - drop, lz + 14.0), 8.0, n=6, uv_rect=u_rust),
                   0, 1, SH_MATTE, rgb_rust)
    for k, zs in enumerate(np.linspace(-710.0, 80.0, 7)):
        dip = -16.0 if k in (2, 3, 4) else -4.0
        cm.add(bar_between((-310, 892 - drop + dip, float(zs)), (310, 896 - drop + dip * 0.7, float(zs) + 10.0),
                           8.5, n=6, uv_rect=u_rust), 0, 1, SH_MATTE, rgb_rust)

    # 6. Burned diesel engine, firewall, dash, bare seat frames & suspension
    cm.add(bevel_box((0, 365 - drop, 545), (345, 205, 355), bevel=12, uv_rect=u_char), 0, 1, SH_MATTE, rgb_char)
    cm.add(bevel_box((0, 385 - drop, 304), (695, 295, 26), uv_rect=u_rust), 0, 1, SH_MATTE, rgb_rust)
    cm.add(bevel_box((0, 515 - drop, 240), (675, 92, 92), bevel=6, uv_rect=u_char), 0, 1, SH_MATTE, rgb_char)
    cm.add(bevel_box((0, 228 - drop, -210), (690, 22, 1020), uv_rect=u_char), 0, 1, SH_MATTE, rgb_char)
    for sx in (-178.0, 178.0):
        for dx in (-82.0, 82.0):
            cm.add(bar_between((sx + dx, 275 - drop, 75), (sx + dx, 285 - drop, -75), 8.5, n=7, uv_rect=u_char), 0, 1, SH_MATTE, rgb_char)
            cm.add(bar_between((sx + dx, 285 - drop, -75), (sx + dx, 570 - drop, -135), 8.5, n=7, uv_rect=u_rust), 0, 1, SH_MATTE, rgb_rust)
        for frac in (0.2, 0.5, 0.8, 1.0):
            cm.add(bar_between((sx - 82, 285 + 285 * frac - drop, -75 - 60 * frac),
                               (sx + 82, 285 + 285 * frac - drop, -75 - 60 * frac), 7.5, n=6, uv_rect=u_rust), 0, 1, SH_MATTE, rgb_rust)
    cm.add(bar_between((180, 520 - drop, 240), (180, 558 - drop, 162), 13.0, n=8, uv_rect=u_char), 0, 1, SH_MATTE, rgb_char)
    ang = np.linspace(0.0, math.tau, 16, endpoint=False)
    sw_pts = [(180.0 + 72.0 * math.cos(a), 558.0 - drop + 60.0 * math.sin(a), 162.0 + 36.0 * math.sin(a)) for a in ang]
    cm.add(tube_path(sw_pts, 7.5, n=8, closed_path=True, caps=False, uv_rect=u_rust), 0, 1, SH_MATTE, rgb_rust)
    for sx in (-1, 1):
        cm.add(bar_between((sx * 225, 405 - drop, -685), (sx * 225, 405 - drop, -225), 8.0, n=6, uv_rect=u_rust), 0, 1, SH_MATTE, rgb_rust)
        cm.add(bar_between((sx * 315, 495 - drop, -685), (sx * 315, 495 - drop, -225), 8.0, n=6, uv_rect=u_char), 0, 1, SH_MATTE, rgb_char)
        for z_leg in (-640, -455, -270):
            cm.add(bar_between((sx * 225, 405 - drop, z_leg), (sx * 315, 495 - drop, z_leg), 7.5, n=6, uv_rect=u_rust), 0, 1, SH_MATTE, rgb_rust)
        for az in (-530.0, 530.0):
            cm.add(cylinder((sx * 240, 225 - drop, az), (0, -1, 0), 25.0, 155.0, n=10, uv_rect=u_rust), 0, 1, SH_MATTE, rgb_rust)
            cm.add(bar_between((sx * 165, 118, az), (sx * 315, 116, az), 13.0, n=8, uv_rect=u_char), 0, 1, SH_MATTE, rgb_char)
        cm.add(bevel_box((sx * 265, 355 - drop, 540), (130, 165, 400), bevel=10, uv_rect=u_rust), 0, 1, SH_MATTE, rgb_rust)
        cm.add(tube_path([(sx * 115, 415 - drop, 380), (sx * 168, 438 - drop, 535), (sx * 140, 365 - drop, 700)],
                         15.0, n=8, uv_rect=u_char), 0, 1, SH_MATTE, rgb_char)
    for sh in (395, 440, 485):
        cm.add(bevel_box((0, sh - drop, 794), (365, 14, 14), bevel=2, uv_rect=u_rust), 0, 1, SH_MATTE, rgb_rust)

    # Classic burnt shell (bone 0 only!)
    cb.add_box(0, (0, 325, 25), (735, 310, 1510), rgb_char)
    cb.add_box(0, (0, 650, -280), (675, 290, 910), rgb_rust)

    return cm, cb


if __name__ == '__main__':
    with tempfile.TemporaryDirectory(prefix='m90_test_') as td:
        hulls = run_subsurf_hulls({'moorland90': hull_spec()}, Path(td))
        for label, fn in [('intact', lambda: build_moorland90(hulls['moorland90'])), ('wreck', build_moorland90_wreck)]:
            cm, cb = fn()
            D = cm.finalize()
            print(f'moorland90 {label:6s}: HD tris={len(D["F"]):6d} verts={len(D["V"]):6d} bones_used={sorted(set(D["bone"].tolist()))}')
