"""Aldwych GT & Aldwych Special — Round 2 Blender Catmull-Clark subdivided long-nosed GT coupé.

Faithfully matches vart/art/aldwych_gt/ L1-L7 (L=1790, W=856, H=548, WB=1060, Track=710, R_tyre=148):
  - Flowing front-engine long nose, gently arched sculpted front fenders, softly rounded fastback
    cabin peaking at z=-180 / h=548, coke-bottle waist, blistered rear haunches & subtle ducktail.
  - 28 depth-first bones (glass_rear=16 under lifting hatch=15; motorsport rear wing on bone 27).
  - Unbroken Catmull-Clark smooth normals preserved across all panel shut-lines; surface-projected
    teardrop headlamps, bonnet vents, oval grille/ducts, twin round tail lamps & flush Q1 stripes.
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
    orient_outward,
    quad_patch,
    rot_axis,
    run_subsurf_hulls,
    surface_patch,
    tube_path,
)
from rig_manifest import ALDWYCH_GT
from textures import BODY_UV, DAMAGE_UV, GLASS_LIGHTS_UV, INTERIOR_UV


def _uv_table() -> Dict[str, List[float]]:
    tbl = {k: list(v) for k, v in BODY_UV.items()}
    for k, v in GLASS_LIGHTS_UV.items():
        tbl[k] = list(v)
    return tbl


def _make_stripe_grid(z0: float, z1: float, nz: int, x_off: float, hw: float, h_est: float) -> List[List[List[float]]]:
    """Generate a smooth longitudinal stripe grid to be projected flush onto the subdivided hull."""
    zs = np.linspace(z0, z1, nz)
    xs = [x_off - hw, x_off, x_off + hw]
    return [[[float(x), float(h_est), float(z)] for x in xs] for z in zs]


def hull_spec() -> dict:
    """Blueprint-traced Catmull-Clark quad cage, arches, window cuts & flush surface projections for Aldwych GT."""
    # Cross-section ring has K=9 points on +X half (bottom center -> sill -> lower flank -> hip ->
    # upper shoulder -> mid-upper/glass -> roof rail -> top center). Mirrored across X=0 automatically.
    # Coordinates compensate ~2.5% for Catmull-Clark smooth contraction so final hull hugs L2 blueprint!
    stations = [
        # z,      pts: [bot_c,     sill_in,     sill_out,    lo_flank,    hip,         belt,        mid_up,      rail,        top_c],     crease, z_curve
        dict(z=-882, crease=0.15, z_curve=[14, 14, 12, 8, 6, 4, 2, 0, -4], pts=[
            [0, 88], [160, 88], [268, 96], [312, 165], [336, 250], [326, 336], [285, 372], [210, 386], [0, 392]]),
        dict(z=-832, crease=0.25, z_curve=[0, 0, 0, 0, 0, 0, 0, -4, -6], pts=[
            [0, 74], [220, 74], [340, 82], [382, 165], [402, 258], [388, 348], [344, 388], [250, 404], [0, 412]]),
        dict(z=-735, crease=0.0, pts=[
            [0, 62], [275, 62], [385, 70], [418, 162], [430, 260], [414, 355], [346, 400], [238, 424], [0, 434]]),
        dict(z=-625, crease=0.0, pts=[
            [0, 52], [295, 52], [402, 62], [434, 165], [444, 265], [422, 368], [340, 422], [248, 456], [0, 470]]),
        dict(z=-525, crease=0.0, pts=[
            [0, 50], [300, 50], [408, 60], [438, 168], [448, 272], [424, 376], [336, 444], [262, 488], [0, 504]]),
        dict(z=-405, crease=0.0, pts=[
            [0, 50], [295, 50], [404, 60], [430, 168], [440, 272], [416, 378], [336, 468], [272, 526], [0, 546]]),
        dict(z=-265, crease=0.0, pts=[
            # Subtle coke-bottle waist tuck & lower side-scoop scallop ahead of rear wheel!
            [0, 50], [288, 50], [392, 60], [404, 168], [424, 272], [408, 378], [340, 482], [276, 548], [0, 568]]),
        dict(z=-155, crease=0.0, pts=[
            [0, 50], [286, 50], [390, 60], [412, 168], [420, 270], [406, 376], [344, 484], [278, 554], [0, 574]]),
        dict(z=-35, crease=0.0, pts=[
            [0, 50], [288, 50], [392, 60], [416, 166], [422, 268], [408, 374], [346, 476], [274, 544], [0, 564]]),
        dict(z=105, crease=0.0, z_curve=[0, 0, 0, 0, 0, 0, 12, 22, 32], pts=[
            [0, 50], [292, 50], [398, 60], [422, 164], [428, 264], [412, 372], [352, 434], [286, 472], [0, 488]]),
        dict(z=260, crease=0.0, z_curve=[0, 0, 0, 0, 0, 0, 18, 26, 36], pts=[
            # Windscreen base / long front-engine GT bonnet starts cleanly here!
            [0, 50], [298, 50], [404, 60], [428, 162], [434, 260], [418, 364], [362, 384], [250, 388], [0, 392]]),
        dict(z=400, crease=0.0, pts=[
            [0, 50], [302, 50], [410, 60], [436, 162], [442, 260], [422, 356], [360, 376], [235, 376], [0, 382]]),
        dict(z=530, crease=0.0, pts=[
            # Front axle apex: gently arched flowing front fender humps flanking sculpted bonnet!
            [0, 50], [304, 50], [412, 60], [440, 162], [445, 258], [422, 352], [358, 370], [225, 362], [0, 368]]),
        dict(z=655, crease=0.0, pts=[
            [0, 52], [296, 52], [402, 62], [430, 158], [432, 250], [406, 330], [338, 344], [210, 338], [0, 342]]),
        dict(z=765, crease=0.0, z_curve=[0, 0, 0, 0, 0, -4, -8, -10, -10], pts=[
            [0, 54], [272, 54], [372, 64], [396, 148], [398, 228], [368, 286], [298, 298], [185, 298], [0, 302]]),
        dict(z=852, crease=0.10, z_curve=[6, 6, 4, 2, -2, -8, -14, -18, -20], pts=[
            [0, 62], [215, 62], [308, 72], [336, 138], [338, 198], [308, 236], [242, 246], [148, 248], [0, 252]]),
        dict(z=890, crease=0.15, z_curve=[14, 14, 12, 8, 2, -6, -12, -16, -18], pts=[
            [0, 80], [140, 80], [220, 88], [248, 138], [250, 178], [222, 200], [170, 206], [105, 208], [0, 210]]),
    ]

    # Exact wheel arches carved out of subdivided hull
    arches = [
        dict(z=530.0, h=148.0, r=170.0, shape='round', min_x=240.0, sill_h=52.0),
        dict(z=-530.0, h=148.0, r=174.0, shape='round', min_x=240.0, sill_h=52.0),
    ]

    # Crisp localized bisect cuts for windows & moveable panel shut-lines!
    bisect_planes = [
        # Front & rear bumper separation planes (lower nose/tail only!)
        dict(pt=(0, 150, 742), no=(0, 0, 1), box=(-460, 460, 0, 262, 700, 790)),
        dict(pt=(0, 252, 815), no=(0, 1, 0), box=(-460, 460, 210, 295, 720, 910)),
        dict(pt=(0, 160, -755), no=(0, 0, 1), box=(-460, 460, 0, 285, -805, -710)),
        dict(pt=(0, 278, -825), no=(0, 1, 0), box=(-460, 460, 240, 315, -910, -735)),
        # Coupé door shut lines (z=-284 rear edge matching L2 blueprint B-pillar, z=+265 front edge)
        dict(pt=(0, 250, 265), no=(0, 0, 1), box=(-460, 460, 50, 405, 225, 305)),
        dict(pt=(0, 250, -284), no=(0, 0, 1), box=(-460, 460, 50, 520, -324, -244)),
        # Bonnet side cuts (|x| = 295) & rear cowl cut (z = 290)
        dict(pt=(0, 370, 292), no=(0, 0, 1), box=(-325, 325, 340, 420, 260, 330)),
        dict(pt=(288, 340, 560), no=(1, 0, 0), box=(250, 330, 230, 415, 285, 865)),
        dict(pt=(-288, 340, 560), no=(1, 0, 0), box=(-330, -250, 230, 415, 285, 865)),
        # Lifting fastback hatch cuts (z = -318 roof header, |x| = 255 side rails)
        dict(pt=(0, 520, -318), no=(0, 0, 1), box=(-280, 280, 460, 565, -355, -280)),
        dict(pt=(252, 460, -560), no=(1, 0, 0), box=(215, 295, 370, 540, -840, -310)),
        dict(pt=(-252, 460, -560), no=(1, 0, 0), box=(-295, -215, 370, 540, -840, -310)),
        # Exact blueprint side-window beltline (h=374), header (h=514) & angled A-pillar / teardrop quarter cuts!
        dict(pt=(0, 374, -80), no=(0, 1, 0), box=(-450, 450, 348, 408, -320, 180)),
        dict(pt=(0, 514, -120), no=(0, 1, 0), box=(-350, 350, 488, 550, -340, 40)),
        # Angled A-pillar cut on side coupé door glass (h=374,z=138 -> h=514,z=-52) + mirror clip z=+74
        dict(pt=(0, 374, 138), no=(0, -0.805, -0.593), box=(-440, 440, 366, 526, -72, 165)),
        dict(pt=(0, 415, 74), no=(0, 0, 1), box=(-440, 440, 366, 460, 48, 102)),
        # Crisp narrow B-pillar split matching L2 blueprint (z=-292 front edge, z=-310 rear edge)
        dict(pt=(0, 450, -292), no=(0, 0, 1), box=(-440, 440, 370, 525, -314, -270)),
        dict(pt=(0, 450, -310), no=(0, 0, 1), box=(-440, 440, 370, 525, -332, -288)),
        # Teardrop rear quarter-window sloped bottom (h=396,z=-310 -> h=430,z=-468) & top (h=504,z=-310 -> h=444,z=-468)!
        dict(pt=(0, 396, -310), no=(0, 0.978, 0.210), box=(-440, 440, 378, 458, -485, -292)),
        dict(pt=(0, 504, -310), no=(0, -0.935, 0.355), box=(-440, 440, 428, 520, -485, -292)),
        # Crisp angled windscreen left/right A-pillar cuts (ax=324,h=386 -> ax=256,h=530)
        dict(pt=(324, 386, 130), no=(-0.904, -0.427, 0), box=(225, 360, 376, 542, -60, 295)),
        dict(pt=(-324, 386, 130), no=(0.904, -0.427, 0), box=(-360, -225, 376, 542, -60, 295)),
        # Crisp fastback rear glass left/right & bottom cuts (|x|=238, h=405)
        dict(pt=(238, 465, -550), no=(1, 0, 0), box=(208, 272, 395, 540, -790, -315)),
        dict(pt=(-238, 465, -550), no=(1, 0, 0), box=(-272, -208, 395, 540, -790, -315)),
        dict(pt=(0, 408, -760), no=(0, 1, 0), box=(-260, 260, 385, 435, -805, -715)),
    ]

    # Greenhouse window aperture rules (carved & recessed directly out of subdivided hull!)
    # The doors' outline: over the sill, along the belt, and before the glass the sail with the mirror (see moorland90.py).
    door = [(-284.0, 80.0), (265.0, 80.0), (265.0, 374.0), (150.0, 374.0), (74.0, 430.0), (74.0, 374.0), (-284.0, 374.0)]
    bisect_planes += [
        dict(pt=(0, 374, 220), no=(0, 1, 0), box=(-460, 460, 340, 412, 140, 300)),
        dict(pt=(0, 374, 150), no=(0, -0.593, -0.805), box=(-460, 460, 366, 470, 40, 200)),
        dict(pt=(0, 80, 0), no=(0, 1, 0), box=(-460, 460, 52, 175, -330, 310)),
        dict(pt=(300, 400, 110), no=(1, 0, 0), box=(255, 350, 366, 450, 40, 200)),
        dict(pt=(-300, 400, 110), no=(1, 0, 0), box=(-350, -255, 366, 450, 40, 200)),
    ]

    window_rules = [
        # Steeply raked curved windscreen (bone 21 -> cloned to bone 22 cracked!) with razor-sharp A-pillars!
        dict(bone=21, seal_bone=0, map_mode='xh', ax=(0, 340), h=(386, 526), z=(-45, 288), nz_min=0.32,
             sym_planes=[(324.0, 386.0, 0.0, -0.904, -0.427, 0.0)]),
        # Lifting curved fastback rear glass (bone 16, child of boot=15!)
        dict(bone=16, seal_bone=15, map_mode='xh', ax=(0, 238), h=(408, 524), z=(-775, -326), nz_max=-0.12),
        # Curved frameless coupé door glass (left=11, right=13) aligned to exact L2 blueprint bounds!
        dict(bone=11, seal_bone=10, x=(-440, -245), h=(374, 514), z=(-292, 74), nax_min=0.50,
             sym_planes=[(0.0, 374.0, 138.0, 0.0, -0.805, -0.593)]),
        dict(bone=13, seal_bone=12, x=(245, 440), h=(374, 514), z=(-292, 74), nax_min=0.50,
             sym_planes=[(0.0, 374.0, 138.0, 0.0, -0.805, -0.593)]),
        # Teardrop rear quarter windows behind doors (bone 0; tapered top & rising bottom!)
        dict(bone=0, seal_bone=0, ax=(245, 440), h=(394, 506), z=(-472, -310), nax_min=0.50,
             sym_planes=[
                 (0.0, 396.0, -310.0, 0.0, 0.978, 0.210),
                 (0.0, 504.0, -310.0, 0.0, -0.935, 0.355),
             ]),
    ]

    # Moveable panel bone rules (evaluated in order; first match wins!)
    panel_rules = [
        # Front bumper (bone 17)
        dict(bone=17, z=(742, 920), h=(0, 252), uv_key='paint', ao=True, backface_dark=False),
        # Rear bumper (bone 18)
        dict(bone=18, z=(-920, -755), h=(0, 278), uv_key='paint', ao=True, backface_dark=False),
        # Vented sculpted long bonnet (bone 14)
        dict(bone=14, ax=(0, 288), z=(292, 872), h=(245, 430), nh_min=0.35, uv_key='paint', ao=True, backface_dark=True),
        # Lifting fastback hatch frame (bone 15)
        dict(bone=15, ax=(0, 252), z=(-842, -318), h=(370, 565), nh_min=0.25, uv_key='paint', ao=True, backface_dark=True),
        # Front wings (bones 19 left, 20 right)
        dict(bone=19, x=(-460, -260), z=(265, 865), h=(55, 410), uv_key='paint', ao=True, backface_dark=False),
        dict(bone=20, x=(260, 460), z=(265, 865), h=(55, 410), uv_key='paint', ao=True, backface_dark=False),
        # Narrow matte-black B-pillar divider between door glass & teardrop quarterlight!
        dict(bone=0, ax=(245, 440), z=(-310, -292), h=(374, 516), uv_key='matte_black', shader=0, ao=False),
        # Long coupé doors (bones 10 left, 12 right)
        dict(bone=10, x=(-460, -300), outline=door, h=(75, 440), uv_key='paint', ao=True, backface_dark=True, back_offset=14.0, fold=14.0, sill=(88.0, 110.0)),
        dict(bone=12, x=(300, 460), outline=door, h=(75, 440), uv_key='paint', ao=True, backface_dark=True, back_offset=14.0, fold=14.0, sill=(88.0, 110.0)),
        # Dark underbody floorpan (bone 0, downward facing ONLY!)
        dict(bone=0, h=(0, 72), nh_max=-0.55, uv_key='matte_black', shader=0, ao=False),
    ]

    # Surface-projected flush patches via BVHTree.find_nearest (0.0 mm gap on compound curves!)
    projected_patches: List[dict] = []

    # 1. Crystal-clear domed teardrop glass lens cover (SH_GLASS) + smooth 3D dark rubber teardrop bezel ring
    #    over REAL 3D recessed twin-projector buckets (hiding any carved polygon step completely!)
    hu0, hv0, hu1, hv1 = GLASS_LIGHTS_UV['headlamp']
    for s, b_lt in ((-1, 23), (1, 24)):
        ang = math.radians(-16.0)
        ca, sa = math.cos(ang), math.sin(ang)
        # Smooth annular matte-black rubber perimeter bezel ring around the teardrop opening (r in 0.85..1.04)
        g_rim = []
        for rf in (0.85, 0.94, 1.04):
            row = []
            for th in np.linspace(0.0, math.tau, 19):
                du = rf * math.cos(th)
                dv = rf * math.sin(th)
                lu = 82.0 * dv
                taper = 1.0 - 0.14 * dv
                lv = 55.0 * taper * du
                z = 756.0 + lu * ca - lv * sa
                ax = 294.0 + lu * sa + lv * ca
                h_est = 382.0 - 0.52 * (z - 675.0)
                row.append([float(s * ax), float(h_est), float(z)])
            g_rim.append(row)
        projected_patches.append(dict(
            grid=g_rim, bone=b_lt, layer=TEX_BODY, shader=SH_MATTE, rgb=[18, 20, 24],
            uv_rect=list(BODY_UV['matte_black']), lift=2.6, ao_rect=None,
        ))
        # Squircular-to-disc crystal-clear domed teardrop lens cover (SH_GLASS blended!)
        g_rect = []
        for vf in np.linspace(-1.0, 1.0, 9):
            row = []
            for uf in np.linspace(-1.0, 1.0, 9):
                du = uf * math.sqrt(max(0.0, 1.0 - 0.5 * vf * vf))
                dv = vf * math.sqrt(max(0.0, 1.0 - 0.5 * uf * uf))
                lu = 81.0 * dv
                taper = 1.0 - 0.14 * dv
                lv = 54.0 * taper * du
                z = 756.0 + lu * ca - lv * sa
                ax = 294.0 + lu * sa + lv * ca
                h_est = 382.0 - 0.52 * (z - 675.0)
                row.append([float(s * ax), float(h_est), float(z)])
            g_rect.append(row)
        projected_patches.append(dict(
            grid=g_rect, bone=b_lt, layer=TEX_GLASS, shader=SH_GLASS, rgb=[214, 222, 230],
            uv_rect=[hu0, hv0, hu1, hv1],
            flip_u=(s > 0), lift=2.4, dome=6.2, ao_rect=None,
        ))

    # 2. Flush dark wide oval intercooler grille + sleek low brake ducts on front bumper (bone 17)!
    g_gr = [[[float(x), float(h), 915.0] for x in np.linspace(-186, 186, 11)] for h in np.linspace(88, 168, 5)]
    projected_patches.append(dict(
        grid=g_gr, bone=17, layer=TEX_BODY, shader=SH_MATTE, rgb=[16, 18, 22],
        uv_rect=list(BODY_UV['matte_black']), lift=4.2, ao_rect=None,
    ))
    for s in (-1, 1):
        g_dk = [[[float(s * (218 + 94 * u)), float(92 + 54 * v), 895.0] for u in np.linspace(0, 1, 5)]
                for v in np.linspace(0, 1, 4)]
        projected_patches.append(dict(
            grid=g_dk, bone=17, layer=TEX_BODY, shader=SH_MATTE, rgb=[16, 18, 22],
            uv_rect=list(BODY_UV['matte_black']), lift=4.0, ao_rect=None,
        ))

    # 3. Flush twin angled bonnet heat-extractor vent grilles (bone 14)!
    for s in (-1, 1):
        g_vt = [[[float(s * (128 + 68 * u + 12 * v)), 410.0, float(468 + 148 * v)] for u in np.linspace(0, 1, 5)]
                for v in np.linspace(0, 1, 6)]
        projected_patches.append(dict(
            grid=g_vt, bone=14, layer=TEX_BODY, shader=SH_MATTE, rgb=[22, 24, 28],
            uv_rect=list(BODY_UV['matte_black']), lift=3.2, ao_rect=None,
        ))

    # 4. Flush dark smoked full-width rear light band (bone 0) + sleek dark rear plate recess (bone 18)!
    g_rb = [[[float(x), float(h), -915.0] for x in np.linspace(-358, 358, 13)] for h in np.linspace(282, 364, 5)]
    projected_patches.append(dict(
        grid=g_rb, bone=0, layer=TEX_BODY, shader=SH_MATTE, rgb=[20, 22, 26],
        uv_rect=list(BODY_UV['matte_black']), lift=3.6, ao_rect=None,
    ))
    g_pl = [[[float(x), float(h), -915.0] for x in np.linspace(-112, 112, 5)] for h in np.linspace(198, 244, 3)]
    projected_patches.append(dict(
        grid=g_pl, bone=18, layer=TEX_BODY, shader=SH_MATTE, rgb=[24, 28, 38],
        uv_rect=list(BODY_UV['satin_black']), lift=3.2, ao_rect=None,
    ))

    # 5. Flush Q1 twin racing stripes (Aldwych Special gold; invisible Midnight Blue on GT!)
    for sx in (-1.0, 1.0):
        # Bonnet stripe (bone 14)
        projected_patches.append(dict(
            grid=_make_stripe_grid(302.0, 845.0, 15, sx * 52.0, 32.0, 420.0),
            bone=14, layer=TEX_BODY, shader=SH_PAINT, rgb=list(ALDWYCH_GT.hero_roof_paint),
            uv_rect=list(BODY_UV['roof_paint']), lift=0.8, ao_rect=list(BODY_UV['roof_paint']),
        ))
        # Roof stripe (bone 0)
        projected_patches.append(dict(
            grid=_make_stripe_grid(-312.0, -55.0, 9, sx * 52.0, 32.0, 580.0),
            bone=0, layer=TEX_BODY, shader=SH_PAINT, rgb=list(ALDWYCH_GT.hero_roof_paint),
            uv_rect=list(BODY_UV['roof_paint']), lift=0.8, ao_rect=list(BODY_UV['roof_paint']),
        ))
        # Rear ducktail deck stripe (bone 15)
        projected_patches.append(dict(
            grid=_make_stripe_grid(-835.0, -775.0, 4, sx * 52.0, 32.0, 430.0),
            bone=15, layer=TEX_BODY, shader=SH_PAINT, rgb=list(ALDWYCH_GT.hero_roof_paint),
            uv_rect=list(BODY_UV['roof_paint']), lift=0.8, ao_rect=list(BODY_UV['roof_paint']),
        ))

    return dict(
        subsurf_levels=2,
        rear_tip_z=-900.0,
        front_tip_z=900.0,
        stations=stations,
        long_creases=[0.0, 0.25, 0.35, 0.0, 0.0, 0.15, 0.0, 0.0, 0.0],
        arches=arches,
        bisect_planes=bisect_planes,
        window_rules=window_rules,
        panel_rules=panel_rules,
        default_panel=dict(bone=0, layer=TEX_BODY, shader=SH_PAINT, uv_key='paint', ao=True),
        uv_table=_uv_table(),
        clean_windscreen_bone=21,
        cracked_windscreen_bone=22,
        window_recess=5.5,
        headlamp_pockets=[
            dict(cx=294.0, cz=756.0, rx=46.0, rz=72.0, angle_deg=-16.0, taper=0.14,
                 nh_min=0.25, depth=32.0, bone_left=23, bone_right=24, uv_key='matte_black'),
        ],
        projected_patches=projected_patches,
    )


def _add_arch_tubs_and_lips(cm: CarMesh, rgb_body: Tuple[int, int, int]) -> None:
    """Add watertight dark inner wheel-well tubs (bone 0) and sleek curved wheel-arch eyebrows."""
    for s in (-1, 1):
        for az, r_arch, b_lip in ((530.0, 170.0, 19 if s < 0 else 20), (-530.0, 174.0, 0)):
            thetas = np.linspace(math.pi * 1.08, -math.pi * 0.08, 18)
            outer_r, inner_r = [], []
            lip_a, lip_b = [], []
            for th in thetas:
                zp = az + r_arch * math.cos(th)
                hp = max(54.0, 148.0 + r_arch * math.sin(th))
                xo = 424.0 if az > 0 else 426.0
                outer_r.append(P(s * (xo - 6.0), hp, zp))
                inner_r.append(P(s * (xo - 175.0), hp - 8.0, zp))
                lip_a.append(P(s * (xo + 5.0), hp + 6.0 * math.sin(th), zp + 6.0 * math.cos(th)))
                lip_b.append(P(s * (xo - 8.0), hp, zp))
            Vt, Ft, UVt = grid_mesh([np.array(outer_r), np.array(inner_r)], closed_u=False, uv_rect=BODY_UV['matte_black'])
            cm.add((Vt, np.vstack([Ft, Ft[:, ::-1]]), np.vstack([UVt, UVt[:, ::-1, :]])),
                   0, TEX_BODY, SH_MATTE, (22, 24, 28), ao_rect=BODY_UV['matte_black'], crease=45.0)
            Vl, Fl, UVl = grid_mesh([np.array(lip_a), np.array(lip_b)], closed_u=False, uv_rect=BODY_UV['paint'])
            n_l = np.cross(Vl[Fl[:, 1]] - Vl[Fl[:, 0]], Vl[Fl[:, 2]] - Vl[Fl[:, 0]]).sum(axis=0)
            if float(n_l[0] * s) < 0:
                Fl = Fl[:, ::-1]; UVl = UVl[:, ::-1, :]
            cm.add((Vl, Fl, UVl), b_lip, TEX_BODY, SH_PAINT, rgb_body, ao_rect=BODY_UV['paint'], crease=42.0)


def build_aldwych_gt(hull_data: Optional[Dict[str, np.ndarray]] = None) -> Tuple[CarMesh, ClassicBuilder]:
    """Assemble complete Round 2 Aldwych GT / Special (subdivided hull + sculpted details + Classic)."""
    spec = ALDWYCH_GT
    if hull_data is None:
        with tempfile.TemporaryDirectory() as td:
            hull_data = run_subsurf_hulls({'aldwych_gt': hull_spec()}, Path(td))['aldwych_gt']

    cm = CarMesh(spec, is_wreck=False)
    cb = ClassicBuilder(spec, is_wreck=False)

    rgb_body = spec.hero_paint
    rgb_trim = (24, 26, 30)
    rgb_oxblood = (122, 42, 40)
    rgb_int = (38, 40, 44)

    # 1. Silky-smooth Blender Catmull-Clark subdivided body hull (with unbroken smooth normals!)
    cm.add_hull_data(hull_data, rgb_body)
    _add_arch_tubs_and_lips(cm, rgb_body)

    # 1b. Real 3D Twin-Projector Chrome Headlamp Barrels & Bulbs inside the recessed teardrop buckets (bones 23/24)!
    for s, b_lt in ((-1, 23), (1, 24)):
        lamp_axis = (0.0, -0.22, 0.975)
        # Outer main low-beam projector (larger chrome dish + convex glossy bulb seated inside bucket!)
        p_out = (s * 298.0, 290.0, 738.0)
        cm.add(cylinder(p_out, lamp_axis, 21.5, 30.0, n=14, uv_rect=BODY_UV['chrome']),
               b_lt, TEX_BODY, SH_METAL, (230, 234, 240))
        cm.add(cylinder((p_out[0], p_out[1] + 4.0, p_out[2] + 15.0), lamp_axis, 15.0, 9.0, n=14,
                        uv_rect=BODY_UV['silver_metal']), b_lt, TEX_BODY, SH_METAL, (246, 250, 255))
        ang_r = np.linspace(0.0, math.tau, 14, endpoint=False)
        ring_o = [(p_out[0] + 20.5 * math.cos(a), p_out[1] + 20.5 * math.sin(a) + 3.0, p_out[2] + 15.5) for a in ang_r]
        cm.add(tube_path(ring_o, 2.8, n=6, closed_path=True, caps=False, uv_rect=BODY_UV['chrome']),
               b_lt, TEX_BODY, SH_METAL, (236, 240, 246))
        # Inner high-beam projector barrel (slightly smaller, forward-inner inside teardrop bucket)
        p_in = (s * 270.0, 272.0, 774.0)
        cm.add(cylinder(p_in, lamp_axis, 17.5, 26.0, n=14, uv_rect=BODY_UV['chrome']),
               b_lt, TEX_BODY, SH_METAL, (228, 232, 238))
        cm.add(cylinder((p_in[0], p_in[1] + 3.0, p_in[2] + 12.5), lamp_axis, 11.8, 8.0, n=12,
                        uv_rect=BODY_UV['silver_metal']), b_lt, TEX_BODY, SH_METAL, (246, 250, 255))
        ring_i = [(p_in[0] + 17.0 * math.cos(a), p_in[1] + 17.0 * math.sin(a) + 2.5, p_in[2] + 13.5) for a in ang_r]
        cm.add(tube_path(ring_i, 2.5, n=6, closed_path=True, caps=False, uv_rect=BODY_UV['chrome']),
               b_lt, TEX_BODY, SH_METAL, (236, 240, 246))
        # Subtle lower sidelight/turn-signal lens inside forward teardrop tip
        cm.add(cylinder((s * 290.0, 254.0, 796.0), lamp_axis, 8.2, 11.0, n=10, uv_rect=BODY_UV['silver_metal']),
               b_lt, TEX_BODY, SH_METAL, (224, 228, 232))

    # 2. Sculpted aerodynamic teardrop wing mirrors on curved stalks (bones 10 left, 12 right; outer +-434 matches L2!)
    for s, b_door in ((-1, 10), (1, 12)):
        cm.add(bar_between((s * 384, 368, 146), (s * 408, 396, 132), 8.0, n=8, uv_rect=BODY_UV['paint']),
               b_door, TEX_BODY, SH_PAINT, rgb_body, ao_rect=BODY_UV['paint'])
        cm.add(bevel_box((s * 412, 404, 126), (44, 30, 38), bevel=11, uv_rect=BODY_UV['paint']),
               b_door, TEX_BODY, SH_PAINT, rgb_body, ao_rect=BODY_UV['paint'])
        cm.add(quad_patch([
            (s * 394, 392, 106), (s * 430, 392, 106), (s * 430, 416, 106), (s * 394, 416, 106),
        ], normal_hint_tr=(0, 0, -1), uv_rect=BODY_UV['chrome']), b_door, TEX_BODY, SH_METAL, (195, 200, 206))
        # Recessed oval door handle + inner leather door card
        cm.add(bevel_box((s * 412, 344, -220), (10, 20, 52), bevel=5, uv_rect=BODY_UV['matte_black']),
               b_door, TEX_BODY, SH_MATTE, rgb_trim)
        cm.add(bevel_box((s * 362, 220, 10), (16, 210, 460), bevel=4, uv_rect=INTERIOR_UV['dash']),
               b_door, TEX_INTERIOR, SH_MATTE, rgb_int)
        cm.add(bevel_box((s * 352, 245, 10), (10, 74, 420), bevel=4, uv_rect=INTERIOR_UV['seat']),
               b_door, TEX_INTERIOR, SH_MATTE, rgb_oxblood)

    # 3. Side fender strake vents (bones 19, 20) & dark side scoop intake mesh (bone 0)
    for s, b_w in ((-1, 19), (1, 20)):
        cm.add(bevel_box((s * 424, 294, 330), (10, 14, 72), bevel=3, uv_rect=BODY_UV['matte_black']),
               b_w, TEX_BODY, SH_MATTE, rgb_trim)
        cm.add(bevel_box((s * 427, 294, 330), (6, 4.5, 64), uv_rect=BODY_UV['chrome']),
               b_w, TEX_BODY, SH_METAL, (205, 210, 216))
        cm.add(bevel_box((s * 392, 204, -278), (38, 142, 42), bevel=8, rot=rot_axis((0, 1, 0), -s * 18.0),
                         uv_rect=BODY_UV['matte_black']), 0, TEX_BODY, SH_MATTE, rgb_trim)

    # 4. Sleek front carbon splitter lip (bone 17) + dark carbon 4-fin rear diffuser + dual chrome exhaust (bone 18)!
    cm.add(bevel_box((0, 58, 848), (645, 14, 105), bevel=5, uv_rect=BODY_UV['matte_black']),
           17, TEX_BODY, SH_MATTE, rgb_trim)
    cm.add(bevel_box((0, 96, -860), (510, 62, 54), bevel=10, uv_rect=BODY_UV['trim_tex']),
           18, TEX_BODY, SH_MATTE, rgb_trim)
    for fx in (-205.0, -70.0, 70.0, 205.0):
        cm.add(bevel_box((fx, 92, -874), (12, 56, 44), bevel=3, uv_rect=BODY_UV['matte_black']),
               18, TEX_BODY, SH_MATTE, rgb_trim)
    for sx in (-1, 1):
        cm.add(cylinder((sx * 292.0, 114.0, -868.0), (0, 0, -1), 24.0, 54.0, n=14, uv_rect=BODY_UV['chrome']),
               18, TEX_BODY, SH_METAL, (212, 216, 222))
        cm.add(cylinder((sx * 292.0, 114.0, -888.0), (0, 0, -1), 17.0, 18.0, n=12, uv_rect=BODY_UV['matte_black']),
               18, TEX_BODY, SH_MATTE, (16, 18, 20))

    # 5. Twin round smoked crimson/amber rear tail lamp pods (bones 25 left, 26 right; proud of smoked band!)
    tu0, tv0, tu1, tv1 = GLASS_LIGHTS_UV['taillamp']
    for s, b_lt in ((-1, 25), (1, 26)):
        for xo, u_sub in ((218.0, (0.34, 0.62)), (306.0, (0.66, 0.94))):
            z_pod = -888.0 if xo < 260.0 else -880.0
            cm.add(cylinder((s * xo, 322.0, z_pod), (0, 0, -1), 35.0, 26.0, n=16, uv_rect=BODY_UV['matte_black']),
                   b_lt, TEX_BODY, SH_MATTE, rgb_trim)
            ua = tu0 + u_sub[0] * (tu1 - tu0)
            ub = tu0 + u_sub[1] * (tu1 - tu0)
            va, vb = tv0 + 0.34 * (tv1 - tv0), tv0 + 0.68 * (tv1 - tv0)
            uc, vc = 0.5 * (ua + ub), 0.5 * (va + vb)
            ru, rv = 0.48 * (ub - ua), 0.48 * (vb - va)
            n_c = 14
            ang = np.linspace(0.0, math.tau, n_c, endpoint=False)
            z_lens = z_pod - 14.0
            c_pt = P(s * xo, 322.0, z_lens)
            ring = [P(s * xo + 30.0 * math.cos(a), 322.0 + 30.0 * math.sin(a), z_lens) for a in ang]
            Vc = np.vstack([c_pt[None, :], np.array(ring)])
            Fc, UVc = [], []
            for ii in range(n_c):
                jj = (ii + 1) % n_c
                Fc.append((0, jj + 1, ii + 1))
                UVc.append([
                    (uc, vc),
                    (uc + ru * math.cos(ang[jj]), vc - rv * math.sin(ang[jj])),
                    (uc + ru * math.cos(ang[ii]), vc - rv * math.sin(ang[ii])),
                ])
            Fc_a = np.array(Fc, dtype=np.int32)
            UVc_a = np.array(UVc, dtype=np.float32)
            if float(np.cross(Vc[Fc_a[:, 1]] - Vc[Fc_a[:, 0]], Vc[Fc_a[:, 2]] - Vc[Fc_a[:, 0]]).sum(axis=0)[2]) > 0:
                Fc_a = Fc_a[:, ::-1]; UVc_a = UVc_a[:, ::-1, :]
            cm.add((Vc, Fc_a, UVc_a), b_lt, TEX_GLASS, SH_PAINT, (196, 36, 32), crease=45.0)

    # 6. Complete Low-Slung RHD Oxblood Leather & Carbon Sports Cockpit + Engine Bay (bones 0, 1)
    cm.add(bevel_box((0, 74, -20), (690, 16, 660), uv_rect=INTERIOR_UV['carpet']), 0, TEX_INTERIOR, SH_MATTE, (32, 34, 38))
    cm.add(bevel_box((0, 305, 195), (690, 90, 138), bevel=14, uv_rect=INTERIOR_UV['dash']), 0, TEX_INTERIOR, SH_MATTE, rgb_int)
    cm.add(bevel_box((0, 266, 175), (670, 32, 114), bevel=8, uv_rect=INTERIOR_UV['seat']), 0, TEX_INTERIOR, SH_MATTE, rgb_oxblood)
    cm.add(bevel_box((172, 344, 168), (218, 60, 92), bevel=14, uv_rect=INTERIOR_UV['dash']), 0, TEX_INTERIOR, SH_MATTE, rgb_int)
    cm.add(quad_patch([
        (78, 360, 120), (266, 360, 120), (266, 304, 120), (78, 304, 120),
    ], normal_hint_tr=(0, 0, -1), uv_rect=INTERIOR_UV['gauges']), 0, TEX_INTERIOR, SH_MATTE, (220, 224, 228))
    cm.add(bevel_box((0, 188, -10), (140, 152, 500), bevel=12, uv_rect=INTERIOR_UV['dash']), 0, TEX_INTERIOR, SH_MATTE, rgb_int)
    cm.add(bar_between((0, 260, 82), (0, 308, 74), 6.0, n=6, uv_rect=BODY_UV['chrome']), 0, TEX_BODY, SH_METAL, (205, 210, 216))
    cm.add(cylinder((0, 316, 72), (0, -1, 0), 13.0, 18.0, n=10, uv_rect=BODY_UV['chrome']), 0, TEX_BODY, SH_METAL, (210, 214, 220))
    for px in (110, 166, 220):
        cm.add(bevel_box((px, 165, 255), (22, 46, 8), bevel=2, rot=rot_axis((1, 0, 0), 25.0), uv_rect=BODY_UV['silver_metal']),
               0, TEX_BODY, SH_METAL, (186, 190, 196))
    cm.add(bar_between((172, 312, 200), (172, 335, 110), 15.0, n=8, uv_rect=INTERIOR_UV['dash']), 0, TEX_INTERIOR, SH_MATTE, rgb_int)
    add_steering_wheel(cm, cb, 1, spec.bones[1].pivot, spec.steering_axis, radius=70.0, spokes=3)
    for sx in (-172.0, 172.0):
        add_bolstered_seat(cm, 0, sx, 112.0, -95.0, 218.0, 225.0, 255.0, rgb_oxblood, sport=True, recline_deg=22.0)
    cm.add(bevel_box((0, 494, 30), (86, 22, 14), bevel=5, uv_rect=BODY_UV['matte_black']), 0, TEX_BODY, SH_MATTE, rgb_trim)
    add_engine_bay_block(cm, 0, 310.0, 810.0, 320.0, 78.0, 290.0)
    cm.add(bevel_box((0, 265, -560), (630, 18, 490), uv_rect=INTERIOR_UV['carpet']), 0, TEX_INTERIOR, SH_MATTE, (34, 36, 40))

    # 7. Four Deep-Dish Multi-Spoke Alloy Wheels & Wide Low-Profile Tyres (bones 2..9)
    for idx, (cx, ch, cz, side, w_tyre) in enumerate([
        (-355.0, 148.0, 530.0, -1, 126.0),
        (355.0, 148.0, 530.0, 1, 126.0),
        (-355.0, 148.0, -530.0, -1, 138.0),
        (355.0, 148.0, -530.0, 1, 138.0),
    ]):
        add_wheel_assembly(
            cm, cb, (cx, ch, cz), side, 148.0, 106.0, w_tyre,
            rim_bone=2 + idx * 2, tyre_bone=3 + idx * 2, style='aldwych_gt',
        )

    # 8. Optional Sculpted Motorsport Rear Wing (bone 27, Aldwych Special!)
    wx = np.linspace(-378.0, 378.0, 13)
    prof = [(-58.0, 0.0), (-26.0, 10.0), (10.0, 11.0), (46.0, 3.0), (58.0, -5.0), (16.0, -9.0), (-28.0, -5.0)]
    w_rings = [np.array([P(x, 514.0 + dh - 8.0 * ((x / 378.0) ** 2), -828.0 + dz) for dz, dh in prof]) for x in wx]
    Vwg, Fwg, UVwg = grid_mesh(w_rings, closed_u=True, cap0=True, cap1=True, uv_rect=BODY_UV['paint'])
    Vwg, Fwg, UVwg = orient_outward(Vwg, Fwg, UVwg, inside=P(0, 514.0, -828.0))
    cm.add((Vwg, Fwg, UVwg), 27, TEX_BODY, SH_PAINT, rgb_body, ao_rect=BODY_UV['paint'], crease=36.0)
    for sx in (-1, 1):
        cm.add(bevel_box((sx * 380.0, 506.0, -830.0), (14.0, 78.0, 140.0), bevel=4.0, uv_rect=BODY_UV['paint']),
               27, TEX_BODY, SH_PAINT, rgb_body, ao_rect=BODY_UV['paint'])
        cm.add(bar_between((sx * 182.0, 396.0, -792.0), (sx * 192.0, 510.0, -828.0), 10.0, n=8, uv_rect=BODY_UV['satin_black']),
               27, TEX_BODY, SH_MATTE, rgb_trim)
        cm.add(bar_between((sx * 182.0, 396.0, -836.0), (sx * 192.0, 508.0, -844.0), 8.5, n=8, uv_rect=BODY_UV['satin_black']),
               27, TEX_BODY, SH_MATTE, rgb_trim)

    # 9. Classic PHD Low-Poly Meshes (<= 2,200 tris total, bone-local!)
    cb.add_box(0, (0, 210, -15), (785, 220, 1660), rgb_body)
    cb.add_box(0, (0, 455, -195), (565, 185, 620), rgb_body)
    for s, bd, bg in ((-1, 10, 11), (1, 12, 13)):
        cb.add_box(bd, (s * 395, 225, 10), (24, 240, 500), rgb_body)
        cb.add_box(bg, (s * 340, 445, -15), (10, 175, 420), (110, 134, 144))
    cb.add_box(14, (0, 330, 575), (600, 36, 540), rgb_body)
    cb.add_box(15, (0, 460, -565), (540, 28, 520), rgb_body, rot=rot_axis((1, 0, 0), -18.0))
    cb.add_box(16, (0, 465, -550), (495, 16, 445), (110, 134, 144), rot=rot_axis((1, 0, 0), -18.0))
    cb.add_box(17, (0, 155, 835), (805, 145, 115), rgb_body)
    cb.add_box(18, (0, 175, -840), (815, 155, 115), rgb_body)
    for s, bw, bh, bt in ((-1, 19, 23, 25), (1, 20, 24, 26)):
        cb.add_box(bw, (s * 365, 245, 560), (110, 180, 540), rgb_body)
        cb.add_box(bh, (s * 295, 285, 760), (125, 38, 140), (218, 224, 232))
        cb.add_box(bt, (s * 270, 322, -878), (170, 70, 24), (196, 36, 32))
    cb.add_box(21, (0, 460, 140), (630, 195, 20), (110, 134, 144), rot=rot_axis((1, 0, 0), 54.0))
    cb.add_box(22, (0, 460, 140), (630, 195, 20), (185, 192, 198), rot=rot_axis((1, 0, 0), 54.0))
    cb.add_box(27, (0, 514, -828), (760, 22, 118), rgb_body)

    return cm, cb


def build_aldwych_gt_wreck() -> Tuple[CarMesh, ClassicBuilder]:
    """Compatible 28-bone padded burnt-out Aldwych GT shell (bone 0 only, matching Round 2 silhouette)."""
    spec = ALDWYCH_GT
    cm = CarMesh(spec, is_wreck=True)
    cb = ClassicBuilder(spec, is_wreck=True)
    drop = 42.0  # drops onto bare 106-u rims
    rgb_char = (50, 44, 40)
    rgb_rust = (110, 62, 36)
    u_char, u_rust = DAMAGE_UV['charred'], DAMAGE_UV['rusted']
    rng = np.random.default_rng(60)

    # 1. Four bare scorched rims
    for cx, cz, s in ((-355, 530, -1), (355, 530, 1), (-355, -530, -1), (355, -530, 1)):
        add_bare_scorched_rim(cm, cb, (cx, 106.0, cz), s, 106.0, 128.0)

    # 2. Low gutted floorpan, scorched rocker sills & bent front/rear crash frames
    cm.add(bevel_box((0, 74 - drop, 0), (740, 28, 1620), bevel=5, uv_rect=u_char), 0, 1, SH_MATTE, rgb_char)
    for s in (-1, 1):
        cm.add(bevel_box((s * 380, 88 - drop, 10), (64, 42, 810), bevel=6, uv_rect=u_rust), 0, 1, SH_MATTE, rgb_rust)
    cm.add(bevel_box((0, 155 - drop, 845), (735, 46, 42), bevel=4, rot=rot_axis((0, 1, 0), -3.5), uv_rect=u_rust), 0, 1, SH_MATTE, rgb_rust)
    cm.add(bevel_box((0, 168 - drop, -855), (755, 48, 42), bevel=4, uv_rect=u_char), 0, 1, SH_MATTE, rgb_char)
    cm.add(bevel_box((0, 162 - drop, 798), (415, 112, 34), bevel=4, uv_rect=u_char), 0, 1, SH_MATTE, rgb_char)

    # 3. Charred curved front wings & rear haunches with open circular wheel arches
    def _w_h(z: float) -> float:
        if z > 270.0:
            t = min(1.0, (z - 270.0) / 600.0)
            return 374.0 - 145.0 * (t ** 1.45)
        return 386.0 - 12.0 * max(0.0, (-400.0 - z) / 480.0)

    for s in (-1, 1):
        for z_a, z_b, az in ((265.0, 845.0, 530.0), (-865.0, -245.0, -530.0)):
            thetas = np.linspace(math.pi * 0.98, math.pi * 0.02, 15)
            arch_pts = [(az + 168.0 * math.cos(th), max(64.0 - drop, 148.0 - drop + 168.0 * math.sin(th))) for th in thetas]
            bot_curve = [(z_a, 64.0 - drop)] + arch_pts + [(z_b, 64.0 - drop)]
            rings = []
            for fr in (0.0, 0.5, 1.0):
                ring = []
                for zp, hb in bot_curve:
                    ht = _w_h(zp) - drop
                    hp = hb + (ht - hb) * fr + float(rng.uniform(-4.0, 4.0))
                    xp = 418.0 - 65.0 * max(0.0, (zp - 640.0) / 260.0) ** 1.6 - 50.0 * max(0.0, (-680.0 - zp) / 215.0) ** 1.6
                    ring.append(P(s * (xp + float(rng.uniform(-4.0, 4.0))), hp, zp))
                rings.append(np.array(ring))
            Vp, Fp, UVp = grid_mesh(rings, closed_u=False, uv_rect=u_rust if az > 0 else u_char)
            if float(np.cross(Vp[Fp[:, 1]] - Vp[Fp[:, 0]], Vp[Fp[:, 2]] - Vp[Fp[:, 0]]).sum(axis=0)[0] * s) < 0:
                Fp = Fp[:, ::-1]; UVp = UVp[:, ::-1, :]
            cm.add((Vp, np.vstack([Fp, Fp[:, ::-1]]), np.vstack([UVp, UVp[:, ::-1, :]])),
                   0, 1, SH_MATTE, rgb_rust if az > 0 else rgb_char, crease=48.0)

        # Open fastback pillars (A-pillar & curved fastback C-pillar)
        cm.add(bar_between((s * 365, 372 - drop, 268), (s * 268, 534 - drop, -30), 16.0, n=8, uv_rect=u_rust), 0, 1, SH_MATTE, rgb_rust)
        cm.add(tube_path([
            (s * 268, 534 - drop, -30), (s * 270, 542 - drop, -165), (s * 262, 514 - drop, -340),
            (s * 255, 456 - drop, -530), (s * 290, 396 - drop, -740),
        ], 16.0, n=8, uv_rect=u_char), 0, 1, SH_MATTE, rgb_char)
        for az in (-530.0, 530.0):
            cm.add(cylinder((s * 275, 185 - drop, az), (0, -1, 0), 22.0, 175.0, n=8, uv_rect=u_rust), 0, 1, SH_MATTE, rgb_rust)
            cm.add(bar_between((s * 165, 112, az), (s * 335, 106, az), 14.0, n=8, uv_rect=u_char), 0, 1, SH_MATTE, rgb_char)

    # 4. Heat-warped sagging burnt coupé roof + crumpled burnt bonnet!
    rx = np.linspace(-268.0, 268.0, 11)
    rz = np.linspace(-340.0, -30.0, 11)
    r_grid = np.zeros((len(rz), len(rx), 3), dtype=np.float64)
    for i, z in enumerate(rz):
        for j, x in enumerate(rx):
            sag = -14.0 * (1.0 - (x / 268.0) ** 2) * (1.0 - ((z + 185.0) / 160.0) ** 2)
            r_grid[i, j] = (x, 546.0 - 16.0 * (x / 268.0) ** 2 - drop + sag + float(rng.uniform(-4.0, 4.0)), z)
    cm.add(surface_patch(r_grid, normal_hint_tr=(0, -1, 0), uv_rect=u_rust, thick_vec_tr=(0, 12.0, 0)),
           0, 1, SH_MATTE, rgb_rust, crease=48.0)

    bz_w = np.linspace(305.0, 835.0, 11)
    bx_w = np.linspace(-280.0, 280.0, 11)
    bw_grid = np.zeros((len(bz_w), len(bx_w), 3), dtype=np.float64)
    for i, z in enumerate(bz_w):
        for j, x in enumerate(bx_w):
            buckle = 14.0 * math.sin((z - 305.0) / 75.0) * math.cos(x / 115.0)
            bw_grid[i, j] = (x, _w_h(float(z)) - drop + 6.0 + buckle + float(rng.uniform(-4.0, 4.0)), float(z))
    cm.add(surface_patch(bw_grid, normal_hint_tr=(0, -1, 0), uv_rect=u_rust, thick_vec_tr=(0, 10.0, 0)),
           0, 1, SH_MATTE, rgb_rust, crease=48.0)

    # 5. Burned twin-turbo engine, firewall, dash shell & gutted bucket seat frames
    cm.add(bevel_box((0, 215 - drop, 560), (345, 168, 345), bevel=12, uv_rect=u_char), 0, 1, SH_MATTE, rgb_char)
    for sx in (-1, 1):
        cm.add(tube_path([(sx * 115, 275 - drop, 415), (sx * 165, 298 - drop, 575), (sx * 145, 222 - drop, 755)],
                         17.0, n=8, uv_rect=u_rust), 0, 1, SH_MATTE, rgb_rust)
        cm.add(bevel_box((sx * 265, 215 - drop, 560), (140, 140, 420), bevel=10, uv_rect=u_char), 0, 1, SH_MATTE, rgb_char)
    cm.add(bevel_box((0, 240 - drop, 290), (705, 210, 26), uv_rect=u_rust), 0, 1, SH_MATTE, rgb_rust)
    cm.add(bevel_box((0, 290 - drop, 195), (680, 72, 118), bevel=8, uv_rect=u_char), 0, 1, SH_MATTE, rgb_char)
    cm.add(bevel_box((0, 178 - drop, -10), (138, 138, 490), bevel=10, uv_rect=u_char), 0, 1, SH_MATTE, rgb_char)
    for sx in (-172.0, 172.0):
        for dx in (-82.0, 82.0):
            cm.add(bar_between((sx + dx, 122 - drop, -10), (sx + dx, 130 - drop, -170), 8.5, n=7, uv_rect=u_char), 0, 1, SH_MATTE, rgb_char)
            cm.add(bar_between((sx + dx, 130 - drop, -170), (sx + dx, 390 - drop, -265), 8.5, n=7, uv_rect=u_rust), 0, 1, SH_MATTE, rgb_rust)
        for frac in (0.15, 0.45, 0.75, 1.0):
            cm.add(bar_between((sx - 82, 130 + 260 * frac - drop, -170 - 95 * frac),
                               (sx + 82, 130 + 260 * frac - drop, -170 - 95 * frac), 7.5, n=6, uv_rect=u_rust), 0, 1, SH_MATTE, rgb_rust)
    cm.add(bevel_box((0, 250 - drop, -560), (630, 22, 495), uv_rect=u_char), 0, 1, SH_MATTE, rgb_char)
    cm.add(bevel_box((0, 280 - drop, -860), (725, 128, 24), uv_rect=u_rust), 0, 1, SH_MATTE, rgb_rust)
    cm.add(bar_between((172, 295 - drop, 195), (172, 320 - drop, 110), 14.0, n=8, uv_rect=u_char), 0, 1, SH_MATTE, rgb_char)
    ang = np.linspace(0.0, math.tau, 16, endpoint=False)
    sw_pts = [(172.0 + 66.0 * math.cos(a), 320.0 - drop + 58.0 * math.sin(a), 110.0 + 24.0 * math.sin(a)) for a in ang]
    cm.add(tube_path(sw_pts, 7.5, n=8, closed_path=True, caps=False, uv_rect=u_rust), 0, 1, SH_MATTE, rgb_rust)
    for az in (-530.0, 530.0):
        cm.add(cylinder((0, 110.0, az), (1, 0, 0), 22.0, 650.0, n=10, uv_rect=u_char), 0, 1, SH_MATTE, rgb_char)

    # Classic burnt shell (bone 0 only!)
    cb.add_box(0, (0, 195, -10), (775, 205, 1650), rgb_char)
    cb.add_box(0, (0, 425, -195), (545, 165, 580), rgb_rust)
    return cm, cb


if __name__ == '__main__':
    for label, fn in [('intact', build_aldwych_gt), ('wreck', build_aldwych_gt_wreck)]:
        cm, cb = fn()
        D = cm.finalize()
        print(f'aldwych_gt {label:6s}: HD tris={len(D["F"]):6d} verts={len(D["V"]):6d} bones_used={sorted(set(int(b) for b in D["bone"]))}')
