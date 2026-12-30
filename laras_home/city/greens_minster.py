"""Area 2: The Minster's Close (u=150..196, v=252..294).

Replaces the sterile 50 m south flagstone desert with a classic English cathedral close:
- Two broad formal turfed cathedral lawns (SURF updated to grass) bordered by sandstone kerbs,
  white timber chain posts, sagging iron chains, and cast-iron 'PLEASE KEEP OFF THE GRASS' plates;
- Sweeping edged gravel walks linking West Steps, South Porch, and Embankment (with walkable WWAY);
- Stately avenues of mature lime trees (with BODY trunks and seasonal wind sway);
- Historic churchyard enclosure with weathered leaning gravestones (3 styles) and Georgian table tombs;
- Canons' stone garden walls (with WALL physics) and arched oak garden doors (close_gate);
- Glazed gabled oak parish noticeboard, timber & stone benches along walks, litter bins,
  and warm heritage close lamps (with real LAMP night lights).
"""
import math
from random import Random

import numpy as np

import greens_kit as gk
from greens_ground import GroundMesh, K, S, resample_uv, yaw_along, yaw_facing
from greens_mesh import rgb

LEAF_FLAG = 0x10000
CLOSE_LAWN = ('grass', rgb(124, 154, 96))
CLOSE_LAWN_STRIPE = ('grass', rgb(142, 168, 112))
CLOSE_GRAVEL = ('gravel', rgb(214, 200, 174))


def _register_minster_models(ref):
    ref.register('greens_parish_notice', gk.parish_notice, near_m=32, far_m=110,
                 body_spec=('box', 'wood', -0.78, 0, -0.15, 0.78, 2.35, 0.15))
    ref.register('greens_keep_off', gk.keep_off, near_m=22, far_m=65, body_spec=None)
    ref.register('greens_chains_west', gk.chain_perimeter_mesh, near_m=32, far_m=105,
                 body_spec=None, half_l=11.75, half_w=6.45)
    ref.register('greens_chains_east', gk.chain_perimeter_mesh, near_m=32, far_m=105,
                 body_spec=None, half_l=10.75, half_w=6.05)
    ref.register('greens_gravestone_0', gk.gravestone, near_m=26, far_m=95,
                 body_spec=('box', 'stone', -0.34, 0, -0.08, 0.34, 1.12, 0.08), kind=0)
    ref.register('greens_gravestone_1', gk.gravestone, near_m=26, far_m=95,
                 body_spec=('box', 'stone', -0.40, 0, -0.08, 0.40, 1.0, 0.08), kind=1)
    ref.register('greens_gravestone_2', gk.gravestone, near_m=26, far_m=95,
                 body_spec=('box', 'stone', -0.32, 0, -0.18, 0.32, 1.08, 0.18), kind=2)
    ref.register('greens_table_tomb', gk.table_tomb, near_m=30, far_m=110,
                 body_spec=('box', 'stone', -1.08, 0, -0.52, 1.08, 1.0, 0.52))
    ref.register('greens_close_wall', gk.close_wall, near_m=42, far_m=160,
                 body_spec=('box', 'stone', 0.0, 0, -0.3, 6.0, 2.24, 0.3))
    ref.register('greens_close_gate', gk.close_gate, near_m=40, far_m=150,
                 body_spec=('box', 'wood', -1.12, 0, -0.32, 1.12, 2.72, 0.32))
    ref.register('greens_lime_tree', gk.lime_tree, near_m=42, far_m=185, flags=LEAF_FLAG,
                 body_spec=('tree', 0.28, 4.0))
    ref.register('greens_park_lamp', gk.park_lamp, near_m=34, far_m=140,
                 body_spec=('cylinder', 'steel', 0.16, 3.4))
    ref.register('greens_shrubbery', gk.shrubbery, near_m=32, far_m=125, flags=LEAF_FLAG,
                 body_spec=('cylinder', 'leaves', 1.2, 1.2))
    ref.register('greens_council_bed_sm', gk.council_bed, near_m=26, far_m=100,
                 body_spec=None, w=2.8, d=1.5, style=2)


def _chain_perimeter(ref, model_name, cu, cv, half_l_m, half_w_m, deg):
    """Place batched chain-and-post perimeter + 'PLEASE KEEP OFF THE GRASS' plates around a cathedral lawn."""
    ref.place(model_name, cu, cv, yaw=deg, drop=False, category='minster_chains')
    a = math.radians(deg)
    ca, sa = math.cos(a), math.sin(a)
    for side_z in (-1.0, 1.0):
        lz = side_z * (half_w_m + 0.15)
        mu = cu - lz * sa * K
        mv = cv + lz * ca * K
        ou, ov = -side_z * sa, side_z * ca
        ref.place('greens_keep_off', mu, mv, yaw=yaw_facing(ou, ov), category='minster_signs')


def apply(ref):
    rng = Random(199702)
    _register_minster_models(ref)

    # Minster sits centered at (172, 276) rotated +14 deg; south apron is u=156..190, v=255..268.
    # Avoid existing nods: nod_faced_wall@158.2,265.2, nod_pram@184.8,258.2, nod_spectacles@185.0,258.0
    deg = 14.0
    a = math.radians(deg)
    ca, sa = math.cos(a), math.sin(a)

    # Two grand formal cathedral lawns on the south apron flanking the central South Porch walk:
    # West lawn (formal cathedral green with lime trees & chains) and East churchyard lawn (gravestones & table tombs)
    west_lawn = (165.0, 261.5, 11.5, 6.2)   # (cu, cv, half_l_m, half_w_m)
    east_lawn = (179.5, 264.8, 10.5, 5.8)
    north_lawn = (174.5, 287.8, 9.5, 3.2)   # quiet narrow green along the north choir side

    # Gravel walks framing the Close
    walk_ew = resample_uv([(156.0, 255.8), (171.5, 259.6), (186.5, 263.2)], 1.6)
    walk_ns = resample_uv([(172.8, 257.2), (172.2, 263.2), (171.0, 268.0)], 1.4)
    walk_south_porch = resample_uv([(158.5, 266.2), (171.0, 268.5), (185.0, 271.5)], 1.6)

    cu0, cv0 = 172.0, 264.0
    gm_f = GroundMesh(ref.terrain, cu0, cv0, fine=True)
    gm_c = GroundMesh(ref.terrain, cu0, cv0, fine=False)
    for gm in (gm_f, gm_c):
        # Sweeping gravel walks
        gm.path(walk_ew, 1.35, CLOSE_GRAVEL, 'sandstone', 0.14, 0.032)
        gm.path(walk_ns, 1.45, CLOSE_GRAVEL, 'sandstone', 0.14, 0.036)
        gm.path(walk_south_porch, 1.25, CLOSE_GRAVEL, 'sandstone', 0.14, 0.032)

        # Formal striped cathedral lawns with sandstone kerb borders
        for lu, lv, hl, hw in (west_lawn, east_lawn, north_lawn):
            gm.rect_patch(lu, lv, hl, hw, deg, CLOSE_LAWN, lift_m=0.045, grid_m=2.6,
                          border_mat='sandstone', border_w_m=0.22, border_h_m=0.055)
            # Subtle cathedral close mown stripes
            n_st = max(2, int(round(2 * hw / 2.2)))
            sw = (2 * hw) / n_st
            for i in range(1, n_st, 2):
                off = -hw + (i + 0.5) * sw
                gm.rect_patch(lu - off * K * sa, lv + off * K * ca, hl - 0.3, sw * 0.45, deg,
                              CLOSE_LAWN_STRIPE, lift_m=0.052, grid_m=3.2)

    ref.register_ground('greens_ground_minster', gm_f, gm_c, near_m=75, far_m=280)
    ref.place('greens_ground_minster', cu0, cv0, yaw=0.0, fixed_y=gm_f.y0, far_m=280, category='minster_ground')

    # Update SURF to grass under the cathedral lawns and gravel under the walks
    for lu, lv, hl, hw in (west_lawn, east_lawn, north_lawn):
        ref.terrain.paint_rect_surf(lu, lv, hl * K, hw * K, deg, 3)  # grass
    ref.terrain.paint_strip_surf(walk_ew, 0.6, 2)
    ref.terrain.paint_strip_surf(walk_ns, 0.65, 2)

    # Add walkable WWAY paths across the Close
    w_ew = ref.walks.add_path(walk_ew, kind=3, zone=0, half_w_m=1.2, label='Minster Close south gravel walk')
    w_ns = ref.walks.add_path(walk_ns, kind=3, zone=0, half_w_m=1.3, label='Minster Close South Porch walk')
    ref.walks.add_path(walk_south_porch, kind=3, zone=0, half_w_m=1.1, label='Minster Close nave walk')

    # Batched low white chain posts, sagging black iron chains & 'PLEASE KEEP OFF THE GRASS' plates
    _chain_perimeter(ref, 'greens_chains_west', west_lawn[0], west_lawn[1], west_lawn[2] + 0.25, west_lawn[3] + 0.25, deg)
    _chain_perimeter(ref, 'greens_chains_east', east_lawn[0], east_lawn[1], east_lawn[2] + 0.25, east_lawn[3] + 0.25, deg)

    # Mature lime trees framing the Close lawns (with BODY trunks!)
    for tu, tv, sc in (
        (161.2, 260.4, 1.15), (168.5, 262.2, 1.2), (165.0, 263.8, 1.05),
        (177.0, 266.2, 1.15), (183.5, 266.0, 1.1), (159.2, 263.0, 1.0),
        (171.0, 288.2, 1.05), (178.0, 289.2, 1.1),
    ):
        if ref.terrain.clear_box(tu, tv, 0.7):
            ref.place('greens_lime_tree', tu, tv, yaw=rng.uniform(0, 360), scale=sc, category='minster_trees')

    # Historic Churchyard on the East Lawn: Georgian table tombs & weathered leaning gravestones
    for t_i, (tu, tv, ty) in enumerate((
        (177.2, 263.8, deg + 2), (181.2, 264.6, deg - 3), (179.4, 266.4, deg + 1),
    )):
        if ref.terrain.clear_box(tu, tv, 0.6):
            ref.place('greens_table_tomb', tu, tv, yaw=ty, category='minster_tombs')

    # Rows of weathered headstones (3 styles, subtle aged lean via slight yaw/scale variation)
    for row in range(3):
        for col in range(5):
            lx = -7.5 + col * 3.6 + rng.uniform(-0.35, 0.35)
            lz = -3.4 + row * 3.1 + rng.uniform(-0.3, 0.3)
            gu = east_lawn[0] + (lx * ca - lz * sa) * K
            gv = east_lawn[1] + (lx * sa + lz * ca) * K
            # Keep clear of the 3 table tombs
            if any(math.hypot(gu - x, gv - y) < 1.3 for x, y in ((177.2, 263.8), (181.2, 264.6), (179.4, 266.4))):
                continue
            if ref.terrain.clear_box(gu, gv, 0.3):
                kind = (row * 5 + col) % 3
                ref.place(f'greens_gravestone_{kind}', gu, gv, yaw=deg + 180 + rng.uniform(-9, 9),
                          scale=rng.uniform(0.9, 1.12), category='minster_graves')

    # Canons' stone garden walls with arched oak gates running PARALLEL to the Close walks along the
    # quiet north-west and north-east flanks of the Close (keeping all east-west pedestrian WWAYs 100% open!)
    # North-west canons' garden wall framing the west cathedral lawn & canons' houses (u=159.5..165.0, v=264.6..266.0)
    w_a = (159.2, 264.6)
    wyaw = deg
    dir_w = np.array([ca, sa], float)
    ref.place('greens_close_wall', w_a[0], w_a[1], yaw=wyaw, scale=0.85, category='minster_walls')
    ref.add_wall(w_a, (w_a[0] + dir_w[0] * 5.1 * K, w_a[1] + dir_w[1] * 5.1 * K), 0.3, 0, 2.24, 'stone')
    gate_w = (w_a[0] + dir_w[0] * 6.22 * K, w_a[1] + dir_w[1] * 6.22 * K)
    ref.place('greens_close_gate', gate_w[0], gate_w[1], yaw=wyaw, category='minster_walls')
    w_a2 = (w_a[0] + dir_w[0] * 7.34 * K, w_a[1] + dir_w[1] * 7.34 * K)
    ref.place('greens_close_wall', w_a2[0], w_a2[1], yaw=wyaw, scale=0.85, category='minster_walls')
    ref.add_wall(w_a2, (w_a2[0] + dir_w[0] * 5.1 * K, w_a2[1] + dir_w[1] * 5.1 * K), 0.3, 0, 2.24, 'stone')

    # North-east canons' garden wall framing the churchyard & east close (u=176.2..182.2, v=267.8..269.3)
    e_a = (176.2, 267.8)
    eyaw = deg
    dir_e = np.array([ca, sa], float)
    ref.place('greens_close_wall', e_a[0], e_a[1], yaw=eyaw, scale=0.85, category='minster_walls')
    ref.add_wall(e_a, (e_a[0] + dir_e[0] * 5.1 * K, e_a[1] + dir_e[1] * 5.1 * K), 0.3, 0, 2.24, 'stone')
    gate_e = (e_a[0] + dir_e[0] * 6.22 * K, e_a[1] + dir_e[1] * 6.22 * K)
    ref.place('greens_close_gate', gate_e[0], gate_e[1], yaw=eyaw, category='minster_walls')
    e_a2 = (e_a[0] + dir_e[0] * 7.34 * K, e_a[1] + dir_e[1] * 7.34 * K)
    ref.place('greens_close_wall', e_a2[0], e_a2[1], yaw=eyaw, scale=0.85, category='minster_walls')
    ref.add_wall(e_a2, (e_a2[0] + dir_e[0] * 5.1 * K, e_a2[1] + dir_e[1] * 5.1 * K), 0.3, 0, 2.24, 'stone')

    # Glazed oak Parish Noticeboard beside the South Porch entrance walk
    ref.place('greens_parish_notice', 170.5, 258.5, yaw=yaw_facing(0.3, -1.0), category='minster_signs')

    # Timber & stone benches along the gravel walks + litter bins + flower beds near porch
    for bu, bv, fdx, fdz, kind in (
        (163.5, 257.0, -0.25, 1.0, 'bench'),
        (167.5, 258.0, -0.25, 1.0, 'bench_stone'),
        (177.2, 260.4, -0.25, 1.0, 'bench'),
        (181.8, 261.5, -0.25, 1.0, 'bench_stone'),
        (166.5, 267.4, 0.25, -1.0, 'bench'),
        (178.0, 269.6, 0.25, -1.0, 'bench'),
    ):
        if ref.terrain.clear_box(bu, bv, 0.45):
            fy = yaw_facing(fdx, fdz)
            ref.place(kind, bu, bv, yaw=fy, category='minster_benches')
            ref.walks.add_bench_place(bu, bv, fy, w_ew, zone=0)

    for ku, kv in ((170.0, 257.6), (174.5, 259.2), (160.5, 265.2)):
        if ref.terrain.clear_box(ku, kv, 0.3):
            ref.place('bin_street', ku, kv, yaw=0, tint=rgb(32, 42, 38), category='minster_bins')

    # Warm heritage Close lamps lighting the gravel walks & South Porch at dusk/night
    for lu, lv in (
        (160.2, 256.8), (169.8, 259.2), (174.6, 260.4), (183.5, 262.6),
        (170.2, 266.8), (173.8, 267.6), (162.0, 266.6),
    ):
        if ref.terrain.clear_box(lu, lv, 0.35):
            ref.place('greens_park_lamp', lu, lv, yaw=0, category='minster_lamps')
            ref.add_lamp(lu, lv, h_m=3.15, reach_m=22.0, col=(1.0, 0.78, 0.42), power=1.15)
