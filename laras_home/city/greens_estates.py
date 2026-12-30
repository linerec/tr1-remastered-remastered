"""Area 5: Council Estates (West Larch Estate, West Mid Estate, South-East Estate) &
1930s Suburbs (South-West & North-West semi-detached gardens).

Data-driven from FACD / GRID door positions and existing `hedge` placements:
- Drapes paved/concrete garden walkways straight from EVERY estate & suburban door across the grass
  to the street pavement (opening gaps in overlapping front hedges automatically so walkers never
  pass through hedge walls, and installing 1930s brick-pier timber garden gates at suburban openings);
- Dresses council estate greens with concrete drying greens (rotary dryers + washing lines strung
  with 1997 clothes), brick/corrugated lock-up garage courts with tarmac aprons, 'NO BALL GAMES'
  and council estate nameboards ('LARCH COURT', 'OAKFIELD ESTATE', 'ALDER CLOSE'), young staked
  saplings (with BODY trunks + seasonal crowns), worn earth lawn-corner shortcuts, estate benches,
  bins, warm walkway lamps (LAMP), and connected WWAY estate footpaths;
- Dresses suburban front gardens with front flower beds, staked young trees, and worn lawn corners.
"""
import math
from random import Random

import numpy as np

import facade
import greens_kit as gk
from greens_ground import FACD, GroundMesh, K, M, S, yaw_along, yaw_facing
from greens_mesh import rgb

LEAF_FLAG = 0x10000

# (name, u0, u1, v0, v1, is_estate)
ZONES = [
    ('est_larch', 4.0, 62.0, 56.0, 148.0, True),
    ('est_west_mid', 62.0, 118.0, 96.0, 148.0, True),
    ('est_se', 208.0, 276.0, 6.0, 66.0, True),
    ('sub_sw', 52.0, 196.0, 6.0, 66.0, False),
    ('sub_nw', 4.0, 120.0, 355.0, 464.0, False),
]


def _register_estate_models(ref):
    ref.register('greens_no_ball_games', gk.no_ball_games, near_m=36, far_m=140,
                 body_spec=('cylinder', 'steel', 0.06, 2.0))
    ref.register('greens_estate_larch', gk.estate_sign, near_m=42, far_m=170,
                 body_spec=('box', 'steel', -0.75, 0, -0.06, 0.75, 1.65, 0.06), title='LARCH COURT')
    ref.register('greens_estate_oakfield', gk.estate_sign, near_m=42, far_m=170,
                 body_spec=('box', 'steel', -0.75, 0, -0.06, 0.75, 1.65, 0.06), title='OAKFIELD ESTATE')
    ref.register('greens_estate_alder', gk.estate_sign, near_m=42, far_m=170,
                 body_spec=('box', 'steel', -0.75, 0, -0.06, 0.75, 1.65, 0.06), title='MEADOW COURT')
    ref.register('greens_young_tree', gk.young_tree, near_m=38, far_m=150, flags=LEAF_FLAG,
                 body_spec=('tree', 0.14, 2.2))
    ref.register('greens_garden_gate', gk.garden_gate, near_m=30, far_m=110, body_spec=None)
    ref.register('greens_dryer', gk.dryer, near_m=35, far_m=130,
                 body_spec=('cylinder', 'steel', 0.12, 1.95))
    ref.register('greens_washing', gk.washing, near_m=38, far_m=140,
                 body_spec=('box', 'wood', -2.05, 0, -0.08, 2.05, 1.95, 0.08))
    ref.register('greens_garage_row', gk.garage_row, near_m=58, far_m=240,
                 body_spec=('box', 'stone', 0.0, 0, -5.5, 15.6, 2.48, 0.05), n=6)
    ref.register('greens_council_bed_sm', gk.council_bed, near_m=30, far_m=115,
                 body_spec=None, w=2.4, d=1.3, style=0)
    ref.register('greens_park_lamp', gk.park_lamp, near_m=44, far_m=175,
                 body_spec=('cylinder', 'steel', 0.14, 3.4))


def _extract_doors(ref):
    """Extract all ground-floor residential doors (u, v, nx, nz, kind) directly from FACD & GRID."""
    facd = np.frombuffer(ref.sec[b'FACD'], FACD)
    grid = np.frombuffer(ref.sec[b'GRID'], '<u2')
    want = {n: i for i, n in enumerate(facade.NAMES)}
    door_ids = {want[n]: n for n in ('house_door', 'lobby_door', 'timber_door', 'grand_door') if n in want}
    out = []
    for q in facd:
        if q['rows'] != 1:
            continue
        cells = grid[q['grid']:q['grid'] + q['cols']]
        along = q['along']
        nrm = np.array([along[1], -along[0]], float)
        nl = max(float(np.hypot(*nrm)), 1e-6)
        nrm /= nl
        for i, c in enumerate(cells):
            nm = door_ids.get(int(c))
            if nm:
                tt = (i + 0.5) * q['cell'][0] / S
                u = float(q['o'][0] / S + along[0] * tt)
                v = float(q['o'][2] / S + along[1] * tt)
                out.append((nm, u, v, float(nrm[0]), float(nrm[1])))
    return out


def _ray_to_pavement(t, u, v, nx, nz, max_b=13.0):
    """March outward from door (u, v) along (nx, nz) across grass until hitting street paving/road."""
    # Start just outside the threshold (0.35 blocks)
    step = 0.25
    d = 0.35
    saw_grass = False
    while d <= max_b:
        pu, pv = u + nx * d, v + nz * d
        if not (2.0 < pu < 510.0 and 2.0 < pv < 510.0):
            return None
        if t.is_built(pu, pv) and d > 0.8:
            return None
        if t.is_water(pu, pv):
            return None
        if t.is_grass(pu, pv):
            saw_grass = True
        elif saw_grass and not t.is_built(pu, pv):
            # Reached paving or road kerb! Extend 0.35 blocks onto paving so path meets seamlessly
            return (pu + nx * 0.25, pv + nz * 0.25, d)
        d += step
    # For deep estate tower lobbies surrounded by wide lawn, extend a clean 8-block spine out onto the green
    if saw_grass:
        return (u + nx * 5.5, v + nz * 5.5, 5.5)
    return None


def _build_door_paths_and_gates(ref, rng):
    """Drape paved front paths from every estate & suburban door, open hedge gaps, and add garden gates & beds."""
    doors = _extract_doors(ref)
    t = ref.terrain
    hedge_mi = ref.existing_prop('hedge')
    hedge_idx = np.where(ref.th['mesh'] == hedge_mi)[0] if hedge_mi is not None else np.zeros(0, int)
    hedge_uv = np.array([[ref.th[i]['p'][0] / S, ref.th[i]['p'][2] / S] for i in hedge_idx], float) if len(hedge_idx) else np.zeros((0, 2))
    hidden_hedges = set()

    # Bucket paths by 64x64 tile so every GroundMesh stays tight & int16-precise
    tile_paths = {}  # (tx, tz) -> list of (p0, p1, half_w_m, mat)
    placed_beds = []
    placed_gates = []

    for nm, u, v, nx, nz in doors:
        zmatch = None
        for zn, u0, u1, v0, v1, is_est in ZONES:
            if u0 <= u <= u1 and v0 <= v <= v1:
                zmatch = (zn, is_est)
                break
        if zmatch is None:
            continue
        zn, is_est = zmatch
        if not t.is_grass(u + nx * 0.9, v + nz * 0.9):
            continue
        hit = _ray_to_pavement(t, u, v, nx, nz, max_b=14.0 if is_est else 10.5)
        if hit is None:
            continue
        eu, ev, dist_b = hit
        if dist_b < 0.75:
            continue
        p0 = (u + nx * 0.25, v + nz * 0.25)
        p1 = (eu, ev)
        key = (int(u) // 64, int(v) // 64)
        hw = 0.85 if (is_est and nm == 'lobby_door') else 0.56
        mat = 'concrete' if is_est else 'paving'
        tile_paths.setdefault(key, []).append((p0, p1, hw, mat))
        ref.counts['estate_suburb_paths'] += 1

        # Open overlapping front hedge segments & place suburban 1930s brick-pier timber garden gate!
        if len(hedge_uv):
            # Project hedges onto segment p0->p1
            ab = np.array([p1[0] - p0[0], p1[1] - p0[1]], float)
            abl2 = max(float(ab[0] * ab[0] + ab[1] * ab[1]), 1e-6)
            ap = hedge_uv - np.array(p0)
            tt = np.clip((ap[:, 0] * ab[0] + ap[:, 1] * ab[1]) / abl2, 0.0, 1.0)
            proj = np.array(p0) + tt[:, None] * ab
            d2 = np.sum((hedge_uv - proj) ** 2, axis=1)
            hits = np.where(d2 < 0.82 ** 2)[0]
            gate_pt = None
            for hi in hits:
                th_i = int(hedge_idx[hi])
                if th_i not in hidden_hedges:
                    ref.th[th_i]['far'] = 0.0
                    hidden_hedges.add(th_i)
                    ref.counts['hedges_opened'] += 1
                if gate_pt is None:
                    gate_pt = (float(proj[hi, 0]), float(proj[hi, 1]))
            if not is_est and gate_pt is not None and all(math.hypot(gate_pt[0] - gx, gate_pt[1] - gy) > 2.0 for gx, gy in placed_gates):
                if rng.random() < 0.65:
                    ref.place('greens_garden_gate', gate_pt[0], gate_pt[1],
                              yaw=yaw_facing(nx, nz), drop=False, category='suburb_gates')
                    placed_gates.append(gate_pt)

        # Suburban front-garden flower bed neatly tucked beside the front path
        if not is_est and dist_b >= 2.2:
            side_x, side_z = -nz, nx
            bu = p0[0] + nx * (dist_b * 0.45) + side_x * 1.25
            bv = p0[1] + nz * (dist_b * 0.45) + side_z * 1.25
            if t.is_grass(bu, bv) and t.clear_box(bu, bv, 0.65) and all(math.hypot(bu - x, bv - y) > 4.5 for x, y in placed_beds):
                if rng.random() < 0.35:
                    ref.place('greens_council_bed_sm', bu, bv, yaw=yaw_along(side_x, side_z),
                              drop=False, category='suburb_beds')
                    placed_beds.append((bu, bv))

    # Build regional GroundMeshes for all draped estate & suburb front walkways
    for (tx, tz), plist in tile_paths.items():
        cu = float(np.mean([(a[0] + b[0]) * 0.5 for a, b, _, _ in plist]))
        cv = float(np.mean([(a[1] + b[1]) * 0.5 for a, b, _, _ in plist]))
        gm_f = GroundMesh(t, cu, cv, fine=True)
        gm_c = GroundMesh(t, cu, cv, fine=False)
        for gm in (gm_f, gm_c):
            for p0, p1, hw, mat in plist:
                gm.path([p0, p1], hw, mat, edge_mat='kerb', edge_w_m=0.09, lift_m=0.036, step=1.8, drop=False)
        nm = f'greens_door_paths_{tx}_{tz}'
        ref.register_ground(nm, gm_f, gm_c, near_m=55, far_m=180)
        ref.place(nm, cu, cv, yaw=0.0, fixed_y=gm_f.y0, far_m=180, category='door_path_meshes')


def _find_open_grass_pockets(t, u0, u1, v0, v1, radius, step=3.5, min_sep=14.0):
    """Find well-separated open grass pockets inside [u0,u1]x[v0,v1] clear of buildings, roads, water."""
    pts = []
    for u in np.arange(u0 + radius, u1 - radius, step):
        for v in np.arange(v0 + radius, v1 - radius, step):
            if t.is_grass(u, v) and t.clear_box(u, v, radius):
                if all(math.hypot(u - x, v - y) >= min_sep for x, y in pts):
                    pts.append((float(u), float(v)))
    return pts


def _dress_council_estates(ref, rng):
    """Drying greens, lock-up garage courts, NO BALL GAMES signs, estate boards, staked saplings, worn corners, WWAY."""
    t = ref.terrain
    estate_defs = [
        ('larch', 6.0, 60.0, 58.0, 145.0, 'greens_estate_larch', (32.0, 108.0)),
        ('west_mid', 62.0, 116.0, 98.0, 146.0, 'greens_estate_alder', (85.0, 122.0)),
        ('se', 210.0, 274.0, 8.0, 64.0, 'greens_estate_oakfield', (236.0, 34.0)),
    ]
    for tag, u0, u1, v0, v1, sign_model, (hu, hv) in estate_defs:
        # Sort pockets by closeness to the estate's central green so drying greens, garages & signs sit in the visual heart!
        big_pockets = sorted(_find_open_grass_pockets(t, u0, u1, v0, v1, radius=4.2, step=3.0, min_sep=16.0),
                             key=lambda p: math.hypot(p[0] - hu, p[1] - hv))
        med_pockets = sorted(_find_open_grass_pockets(t, u0, u1, v0, v1, radius=2.6, step=3.0, min_sep=10.5),
                             key=lambda p: math.hypot(p[0] - hu, p[1] - hv))
        used = []

        gm_f = GroundMesh(t, (u0 + u1) * 0.5, (v0 + v1) * 0.5, fine=True)
        gm_c = GroundMesh(t, (u0 + u1) * 0.5, (v0 + v1) * 0.5, fine=False)
        has_ground = False

        # Place up to 2 lock-up garage courts per estate
        n_gar = 0
        for pu, pv in big_pockets:
            if n_gar >= 2:
                break
            # Check room for 15.6 m wide x 9 m deep (garage + tarmac forecourt)
            if t.clear_box(pu, pv, 4.4) and t.clear_box(pu + 3.0, pv, 3.0):
                gyaw = 0.0 if tag != 'se' else 180.0
                # Shift origin so the 15.6 m row (x=0..15.6 m = 0..6.6 b) centres on (pu, pv)
                dx = -3.3 if gyaw == 0.0 else 3.3
                ref.place('greens_garage_row', pu + dx, pv, yaw=gyaw, drop=False, category='estate_garages')
                # Tarmac forecourt apron in front of garage doors (local +z -> world -v for yaw=0, +v for yaw=180)
                fv = pv - 2.6 if gyaw == 0.0 else pv + 2.6
                for gm in (gm_f, gm_c):
                    gm.rect_patch(pu, fv, 8.2, 4.2, 0.0, 'asphalt_old', lift_m=0.036, grid_m=4.0,
                                  border_mat='kerb', border_w_m=0.14, border_h_m=0.04, drop=False)
                has_ground = True
                used.append((pu, pv))
                n_gar += 1

        # Place 2-3 drying greens (concrete pad + 2 rotary dryers + 1 washing line + approach path) per estate
        n_dry = 0
        for pu, pv in big_pockets + med_pockets:
            if n_dry >= 3:
                break
            if any(math.hypot(pu - x, pv - y) < 12.0 for x, y in used):
                continue
            if not t.clear_box(pu, pv, 2.8):
                continue
            for gm in (gm_f, gm_c):
                gm.rect_patch(pu, pv, 4.6, 3.2, 0.0, 'concrete', lift_m=0.035, grid_m=3.5,
                              border_mat='kerb', border_w_m=0.12, border_h_m=0.03, drop=False)
                # Worn earth shortcut path leading diagonally off the drying green across the lawn
                gm.worn_path([(pu - 4.5, pv - 2.8), (pu - 1.5, pv - 1.0), (pu + 1.5, pv + 1.2), (pu + 4.8, pv + 2.8)],
                             half_w_m=0.45, lift_m=0.028)
            has_ground = True
            ref.place('greens_dryer', pu - 1.1, pv - 0.5, yaw=rng.uniform(0, 90), drop=False, category='estate_drying')
            ref.place('greens_dryer', pu + 1.1, pv - 0.5, yaw=rng.uniform(0, 90), drop=False, category='estate_drying')
            ref.place('greens_washing', pu, pv + 0.85, yaw=rng.uniform(-10, 10), drop=False, category='estate_drying')
            # Add estate walkway lamp & bin beside the drying green
            ref.place('greens_park_lamp', pu + 2.4, pv - 1.6, yaw=0.0, drop=False, category='estate_lamps')
            ref.add_lamp(pu + 2.4, pv - 1.6, h_m=3.4, reach_m=20.0, col=(1.0, 0.78, 0.44), power=1.1, drop=False)
            ref.place('bin_street', pu - 2.2, pv - 1.5, yaw=0.0, tint=rgb(28, 46, 38), drop=False, category='estate_furniture')
            used.append((pu, pv))
            n_dry += 1

        # Add estate footpath spine + WWAY across the main green linking pockets
        if len(used) >= 2:
            for gm in (gm_f, gm_c):
                gm.path([used[0], used[1]], 0.95, 'concrete', edge_mat='kerb', edge_w_m=0.10, lift_m=0.038, drop=False)
            has_ground = True
            ref.walks.add_path([used[0], used[1]], kind=3, zone=11, half_w_m=0.95, snap_r=10.0,
                               label=f'{tag.upper()} Estate green footpath')

        if has_ground:
            nm = f'greens_estate_ground_{tag}'
            ref.register_ground(nm, gm_f, gm_c, near_m=65, far_m=210)
            ref.place(nm, (u0 + u1) * 0.5, (v0 + v1) * 0.5, yaw=0.0, fixed_y=gm_f.y0, far_m=210, category='estate_ground')

        # Place estate nameboard, NO BALL GAMES signs, benches, and staked young trees across remaining lawn pockets
        sign_placed = False
        nbg_count = 0
        for pu, pv in med_pockets:
            if any(math.hypot(pu - x, pv - y) < 5.5 for x, y in used):
                continue
            if not sign_placed:
                ref.place(sign_model, pu, pv, yaw=yaw_facing(1, 0) if tag != 'se' else yaw_facing(0, 1),
                          drop=False, category='estate_signs')
                sign_placed = True
                used.append((pu, pv))
            elif nbg_count < 3:
                ref.place('greens_no_ball_games', pu, pv, yaw=rng.uniform(0, 360), drop=False, category='estate_signs')
                ref.place('bench', pu + 1.4, pv + 0.6, yaw=rng.uniform(0, 360), drop=False, category='estate_furniture')
                nbg_count += 1
                used.append((pu, pv))
            else:
                # Staked young sapling with BODY trunk + seasonal leaves
                ref.place('greens_young_tree', pu, pv, yaw=rng.uniform(0, 360), scale=rng.uniform(0.9, 1.15),
                          drop=False, category='estate_trees')
                used.append((pu, pv))


def _dress_suburb_greens(ref, rng):
    """Suburban worn lawn corners and staked young street/garden saplings across SW & NW 1930s suburbs."""
    t = ref.terrain
    for tag, u0, u1, v0, v1 in (('sw', 54.0, 194.0, 8.0, 64.0), ('nw', 6.0, 118.0, 358.0, 462.0)):
        pockets = _find_open_grass_pockets(t, u0, u1, v0, v1, radius=1.8, step=4.0, min_sep=13.0)
        gm_f = GroundMesh(t, (u0 + u1) * 0.5, (v0 + v1) * 0.5, fine=True)
        gm_c = GroundMesh(t, (u0 + u1) * 0.5, (v0 + v1) * 0.5, fine=False)
        worn_count = 0
        for idx, (pu, pv) in enumerate(pockets[:32]):
            if idx % 3 == 0:
                ref.place('greens_young_tree', pu, pv, yaw=rng.uniform(0, 360), scale=rng.uniform(0.9, 1.15),
                          drop=False, category='suburb_trees')
            elif idx % 3 == 1 and worn_count < 8:
                # Worn earth corner patch where residents cut across lawn corners
                ang = rng.uniform(0, math.pi)
                ca, sa = math.cos(ang), math.sin(ang)
                for gm in (gm_f, gm_c):
                    gm.worn_path([(pu - ca * 1.8, pv - sa * 1.8), (pu, pv), (pu + ca * 1.8, pv + sa * 1.8)],
                                 half_w_m=0.40, lift_m=0.026)
                worn_count += 1
        if worn_count > 0:
            nm = f'greens_suburb_worn_{tag}'
            ref.register_ground(nm, gm_f, gm_c, near_m=55, far_m=170)
            ref.place(nm, (u0 + u1) * 0.5, (v0 + v1) * 0.5, yaw=0.0, fixed_y=gm_f.y0, far_m=170, category='suburb_worn')


def apply(ref):
    rng = Random(199705)
    _register_estate_models(ref)
    _build_door_paths_and_gates(ref, rng)
    _dress_council_estates(ref, rng)
    _dress_suburb_greens(ref, rng)
