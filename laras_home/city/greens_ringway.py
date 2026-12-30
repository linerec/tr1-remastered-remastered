"""Area 3: Ringway dual carriageway, all 7 roundabouts, pedestrian footbridges, and all town gateways.

Data-driven directly from TLAN / TPNT / TJCT / TXNG in city.trc:
- Raised kerbed central reservation + double-sided Armco crash barriers strictly centred on the double
  white line via perpendicular projection between facing inner lanes (breaking cleanly at junctions,
  roundabouts, and level crossings, with narrow BODY so cars never touch it);
- Outer Armco crash barriers on exposed verges, white reflector verge posts, and painted UK lane arrows;
- All 7 roundabouts: black-and-white chevron boards facing every incoming approach, illuminated blue
  keep-left bollards placed cleanly on central splitter noses or island kerbs (never in a live lane!),
  UK green/blue advance direction signs with invented Kingsmere place names, and planted islands;
- 40 mph speed signs along Ringway, lay-bys with blue 'P LAY-BY' signs;
- Concrete pedestrian footbridges with parallel verge return stairs, walkable PLAT decks/stairs & WWAY
  paths over Ringway;
- Town boundary gateways (A37/Kingsway v=0 + North Rd, Abbey Rd, St Agnes Rd, Alder Rd, Mercer Rd,
  Wharf Rd): 'WELCOME TO KINGSMERE' twin-town boards in clear sightlines, 30/40/NSL speed roundels,
  'MERE FUELS' 1997 filling station price board, hawthorn hedges, five-bar galvanised field gates,
  and white verge reflector posts.
"""
import math
from random import Random

import numpy as np

import bodies
import greens_kit as gk
from greens_ground import (
    GroundMesh, K, M, S, TJCT, TLAN, TPNT, TXNG, resample_uv, yaw_along, yaw_facing,
)
from greens_mesh import rgb

LEAF_FLAG = 0x10000

DIR_SIGNS = {
    'a37_out': ('green', (('A37', 'Brackenford 14'), ('', 'Easterby 9'), ('', 'Marsh End 6'))),
    'a37_in': ('green', (('A37', 'Town Centre'), ('', 'Harbour & Docks'), ('', 'Sea Front'))),
    'weir': ('green', (('A37', 'Ringway North'), ('', 'Weir Park'), ('', 'Station'))),
    'abbey': ('green', (('A37', 'Ringway'), ('', 'Abbey Meadows'), ('', 'Town Centre'))),
    'north': ('green', (('A37', 'Brackenford'), ('', 'Northfield'), ('', 'Docks'))),
    'alder': ('green', (('A37', 'Ringway West'), ('', 'Alder End'), ('', 'Town Centre'))),
    'docks': ('blue', (('', 'Kingsmere Docks'), ('', 'Night Star Ferries'), ('', 'The Port'))),
    'centre': ('blue', (('', 'Kingsmere Central'), ('', 'Market Square'), ('', 'Sea Front'))),
}


def _nearest_on_polyline(pt, poly):
    """Exact perpendicular nearest point on polyline `poly` (N, 2) to `pt` (2,). Returns (closest_pt, dist)."""
    a = poly[:-1]
    b = poly[1:]
    ab = b - a
    ab2 = np.sum(ab * ab, axis=1)
    ab2 = np.where(ab2 > 1e-9, ab2, 1.0)
    t = np.clip(np.sum((pt - a) * ab, axis=1) / ab2, 0.0, 1.0)
    proj = a + ab * t[:, None]
    d2 = np.sum((proj - pt) ** 2, axis=1)
    i = int(np.argmin(d2))
    return proj[i], float(math.sqrt(d2[i]))


def _register_ringway_models(ref):
    # 8.0 m double-sided central reservation bays (halves instance count while keeping exact visual detail!)
    ref.register('greens_central_barrier', gk.central_barrier, near_m=32, far_m=145,
                 body_spec=('box', 'steel', 0.0, 0, -0.26, 8.0, 0.72, 0.26), l=8.0)
    ref.register('greens_crash_barrier', gk.crash_barrier, near_m=28, far_m=125,
                 body_spec=('box', 'steel', 0.0, 0, -0.14, 8.0, 0.66, 0.08), l=8.0)
    ref.register('greens_chevron', gk.chevron, near_m=32, far_m=135,
                 body_spec=('box', 'steel', -1.2, 0, -0.06, 1.2, 1.62, 0.06))
    ref.register('greens_keep_left', gk.keep_left, near_m=28, far_m=115,
                 body_spec=('box', 'plastic', -0.20, 0, -0.20, 0.20, 0.96, 0.20))
    ref.register('greens_verge_post', gk.verge_post, near_m=22, far_m=85, body_spec=None)
    ref.register('greens_speed_30', gk.speed_sign, near_m=30, far_m=125,
                 body_spec=('cylinder', 'steel', 0.06, 2.35), limit=30)
    ref.register('greens_speed_40', gk.speed_sign, near_m=30, far_m=125,
                 body_spec=('cylinder', 'steel', 0.06, 2.35), limit=40)
    ref.register('greens_speed_nsl', gk.speed_sign, near_m=30, far_m=125,
                 body_spec=('cylinder', 'steel', 0.06, 2.35), limit=0)
    ref.register('greens_welcome', gk.welcome, near_m=45, far_m=200,
                 body_spec=('box', 'steel', -1.6, 0, -0.08, 1.6, 3.3, 0.08))
    ref.register('greens_price_board', gk.price_board, near_m=45, far_m=200,
                 body_spec=('box', 'steel', -0.85, 0, -0.15, 0.85, 5.04, 0.15))
    ref.register('greens_field_gate', gk.field_gate, near_m=32, far_m=140,
                 body_spec=('box', 'steel', 0.0, 0, -0.1, 3.7, 1.36, 0.1))
    ref.register('greens_layby_sign', gk.layby_sign, near_m=30, far_m=125,
                 body_spec=('cylinder', 'steel', 0.06, 2.4))
    # Footbridge with parallel verge return stairs (span=25.0 m -> piers at +-12.5 m & 0.0 m; stairs along +z)
    ref.register('greens_footbridge', gk.footbridge, near_m=55, far_m=260,
                 body_spec=('fixed_parts', 'stone', [
                     bodies.box(-12.85 * M, 0, -0.58 * M, -12.15 * M, 5.4 * M, 0.58 * M),
                     bodies.box(-0.32 * M, 0, -0.32 * M, 0.32 * M, 5.4 * M, 0.32 * M),
                     bodies.box(12.15 * M, 0, -0.58 * M, 12.85 * M, 5.4 * M, 0.58 * M),
                 ]), span=25.0, high=5.4)
    for key, (kind, lines) in DIR_SIGNS.items():
        ref.register(f'greens_dir_{key}', gk.direction_sign, near_m=40, far_m=175,
                     body_spec=('box', 'steel', -1.6, 0, -0.08, 1.6, 3.4, 0.08), kind=kind, lines=lines)
    ref.register('greens_shrubbery', gk.shrubbery, near_m=32, far_m=125, flags=LEAF_FLAG,
                 body_spec=('cylinder', 'leaves', 1.2, 1.2))
    ref.register('greens_council_bed_sm', gk.council_bed, near_m=26, far_m=100,
                 body_spec=None, w=2.8, d=1.5, style=0)
    ref.register('greens_lime_tree', gk.lime_tree, near_m=42, far_m=185, flags=LEAF_FLAG,
                 body_spec=('tree', 0.28, 4.0))


def _place_footbridge(ref, cu, cv, road_dx, road_dz, label):
    """Place a parallel-stair concrete pedestrian footbridge perpendicular across Ringway, with PLAT & WWAY."""
    l = max(math.hypot(road_dx, road_dz), 1e-6)
    rdx, rdz = road_dx / l, road_dz / l
    # Local +x spans across the carriageway (nx, nz); local +z (stairs) runs along (sin a, -cos a) = (rdx, rdz)!
    # Check: yaw_along(nx, nz) has cos a = nx, sin a = nz -> local +z = (nz, -nx).
    # Choose nx = -rdz, nz = rdx -> local +z = (rdx, rdz) = parallel to carriageway!
    nx, nz = -rdz, rdx
    byaw = yaw_along(nx, nz)
    half_b = 12.5 * K  # 12.5 m = 5.30 blocks (places piers cleanly on outer verges outside both carriageways!)
    base_y = min(ref.terrain.y(cu + nx * half_b, cv + nz * half_b, drop=False),
                 ref.terrain.y(cu - nx * half_b, cv - nz * half_b, drop=False))
    ref.place('greens_footbridge', cu, cv, yaw=byaw, fixed_y=base_y, far_m=340, category='ringway_footbridge')

    # Walkable PLAT: main span deck + parallel stair flights along (rdx, rdz) from z=1.2 m to z=10.2 m
    top_y = base_y + 5.92 * M
    a_deck = (cu - nx * half_b, cv - nz * half_b)
    b_deck = (cu + nx * half_b, cv + nz * half_b)
    z_top_b, z_bot_b = 1.2 * K, 10.2 * K
    a_st_top = (a_deck[0] + rdx * z_top_b, a_deck[1] + rdz * z_top_b)
    a_st_bot = (a_deck[0] + rdx * z_bot_b, a_deck[1] + rdz * z_bot_b)
    b_st_top = (b_deck[0] + rdx * z_top_b, b_deck[1] + rdz * z_top_b)
    b_st_bot = (b_deck[0] + rdx * z_bot_b, b_deck[1] + rdz * z_bot_b)
    ref.add_plat(a_deck, top_y, b_deck, top_y, half_m=1.15, thick_m=0.45, surface=1)
    ref.add_plat(a_st_bot, base_y, a_st_top, top_y, half_m=1.0, thick_m=0.35, surface=1)
    ref.add_plat(b_st_top, top_y, b_st_bot, base_y, half_m=1.0, thick_m=0.35, surface=1)
    # Connect WWAY path cleanly up one verge stair, across deck, down opposite verge stair
    ref.walks.add_path([a_st_bot, a_deck, (cu, cv), b_deck, b_st_bot],
                       kind=3, zone=11, half_w_m=0.95, snap_r=8.5, label=label)
    ref.add_lamp(cu, cv, h_m=7.4, reach_m=24.0, col=(1.0, 0.72, 0.30), power=1.1)


def apply(ref):
    rng = Random(199703)
    _register_ringway_models(ref)

    tlan = np.frombuffer(ref.sec[b'TLAN'], TLAN)
    tpnt = np.frombuffer(ref.sec[b'TPNT'], TPNT)
    tjct = np.frombuffer(ref.sec[b'TJCT'], TJCT)
    txng = np.frombuffer(ref.sec[b'TXNG'], TXNG)

    cross_pts = np.array([[x['x'] / S, x['z'] / S] for x in txng], float) if len(txng) else np.zeros((0, 2))
    jct_pts = np.array([[j['x'] / S, j['z'] / S, j['r'] / S] for j in tjct], float) if len(tjct) else np.zeros((0, 3))

    # ------------------------------------------------------------------ 1. Ringway central barrier (strictly centred on double white line!)
    seen_pairs = set()
    arrow_chunks = []
    footbridge_spots = []
    speed_done = []

    for i, l in enumerate(tlan):
        # Dual carriageway inner lanes: rank == 5, kind == 0, facing >= 0, left >= 0, right == -1
        if l['kind'] != 0 or l['rank'] != 5 or l['facing'] < 0:
            continue
        pair = (min(i, int(l['facing'])), max(i, int(l['facing'])))
        if pair in seen_pairs:
            continue
        seen_pairs.add(pair)
        f = tlan[int(l['facing'])]
        pa = tpnt[l['first']:l['first'] + l['count']]
        pb = tpnt[f['first']:f['first'] + f['count']]
        if len(pa) < 2 or len(pb) < 2:
            continue

        qa = resample_uv(np.stack([pa['x'] / S, pa['z'] / S], 1), 3.39)  # 8.0 m bays (halves draw count!)
        qb_poly = np.stack([pb['x'] / S, pb['z'] / S], 1)
        if len(qa) < 2:
            continue

        # Perpendicular nearest-point match from every sample on qa to polyline qb_poly
        # Guarantees mathematical centring on the double white line even when lane lengths differ on curves!
        mids = []
        valid = []
        qb_match = []
        for p in qa:
            q, dist = _nearest_on_polyline(p, qb_poly)
            mids.append((p + q) * 0.5)
            qb_match.append(q)
            valid.append(1.7 <= dist <= 3.6)
        mids = np.asarray(mids, float)
        qb_match = np.asarray(qb_match, float)

        for k in range(len(mids) - 1):
            if not (valid[k] and valid[k + 1]):
                continue
            p0, p1 = mids[k], mids[k + 1]
            cm = (p0 + p1) * 0.5
            seg_b = float(np.hypot(*(p1 - p0)))
            if seg_b < 1.2 or seg_b > 5.0:
                continue
            # Clear of junctions/roundabouts (r + 3.5 blocks) and crossings (2.8 blocks)
            if len(jct_pts) and (np.hypot(jct_pts[:, 0] - cm[0], jct_pts[:, 1] - cm[1]) < jct_pts[:, 2] + 3.5).any():
                continue
            if len(cross_pts) and (np.hypot(cross_pts[:, 0] - cm[0], cross_pts[:, 1] - cm[1]) < 2.8).any():
                continue
            byaw = yaw_along(p1[0] - p0[0], p1[1] - p0[1])
            ref.place('greens_central_barrier', p0[0], p0[1], yaw=byaw, scale=(seg_b / K) / 8.0,
                      drop=True, category='ringway_barriers')

            d = (p1 - p0) / seg_b
            nrm = np.array([-d[1], d[0]])
            # White highway verge reflector posts every 2nd 8 m bay
            if k % 2 == 1:
                for sgn in (-1.0, 1.0):
                    vu, vv = cm[0] + nrm[0] * 5.6 * sgn, cm[1] + nrm[1] * 5.6 * sgn
                    if ref.terrain.clear_box(vu, vv, 0.35, no_built=True, no_road=True, no_water=True):
                        ref.place('greens_verge_post', vu, vv, yaw=yaw_facing(-d[0] * sgn, -d[1] * sgn),
                                  drop=False, category='ringway_verge')
            # Outer Armco crash barriers on exposed grass verges
            if 1 <= k <= len(mids) - 2:
                for sgn in (-1.0, 1.0):
                    bu, bv = p0[0] + nrm[0] * 5.35 * sgn, p0[1] + nrm[1] * 5.35 * sgn
                    if (ref.terrain.clear_box(bu, bv, 0.65, no_built=True, no_road=True, no_water=True)
                            and ref.terrain.is_grass(bu + nrm[0] * 0.6 * sgn, bv + nrm[1] * 0.6 * sgn)):
                        ref.place('greens_crash_barrier', bu, bv, yaw=byaw if sgn > 0 else (byaw + 180.0) % 360.0,
                                  scale=(seg_b / K) / 8.0, drop=False, category='ringway_outer_barriers')

            # Lane arrows, 40 mph repeater signs, and footbridge candidates on long straight stretches
            if k == len(mids) // 2 and len(mids) >= 4:
                ang_deg = math.degrees(math.atan2(d[1], d[0]))
                arrow_chunks.append((float(qa[k, 0]), float(qa[k, 1]), ang_deg))
                arrow_chunks.append((float(qb_match[k, 0]), float(qb_match[k, 1]), (ang_deg + 180.0) % 360.0))
                if all(math.hypot(cm[0] - sx, cm[1] - sy) > 48.0 for sx, sy in speed_done):
                    for sgn in (-1.0, 1.0):
                        su, sv = cm[0] + nrm[0] * 5.6 * sgn, cm[1] + nrm[1] * 5.6 * sgn
                        if ref.terrain.clear_box(su, sv, 0.45):
                            ref.place('greens_speed_40', su, sv,
                                      yaw=yaw_facing(-d[0] * sgn, -d[1] * sgn), drop=False, category='ringway_signs')
                    speed_done.append((float(cm[0]), float(cm[1])))
            # Any valid straight stretch segment whose two verge landing pads are free of buildings
            if len(mids) >= 5 and k % 2 == 1 and 1 <= k <= len(mids) - 2:
                ok = True
                for sgn in (-1.0, 1.0):
                    for s_step in (0.0, 2.2, 4.4):
                        pu = cm[0] + nrm[0] * 5.3 * sgn + d[0] * s_step
                        pv = cm[1] + nrm[1] * 5.3 * sgn + d[1] * s_step
                        if not ref.terrain.clear_box(pu, pv, 0.85, no_built=True, no_road=False, no_water=True):
                            ok = False
                            break
                    if not ok:
                        break
                if ok:
                    footbridge_spots.append((float(cm[0]), float(cm[1]), float(d[0]), float(d[1])))

    # Place 3 concrete pedestrian footbridges (Weir Park West, South Ringway, North Ringway)
    fb_chosen = []
    preferred = [
        (54.5, 184.0, 'Ringway West footbridge (Weir Park)'),
        (178.0, 55.0, 'Ringway South footbridge'),
        (278.0, 457.0, 'Ringway North footbridge'),
    ]
    for pu, pv, lbl in preferred:
        if not footbridge_spots:
            break
        best = min(footbridge_spots, key=lambda s: math.hypot(s[0] - pu, s[1] - pv))
        if math.hypot(best[0] - pu, best[1] - pv) < 60.0 and all(math.hypot(best[0] - c[0], best[1] - c[1]) > 50.0 for c in fb_chosen):
            _place_footbridge(ref, best[0], best[1], best[2], best[3], lbl)
            fb_chosen.append(best)

    # Lay-bys with blue 'P LAY-BY' sign & bin
    for lu, lv, dx, dz in ((56.0, 236.0, 0.0, 1.0), (268.0, 454.0, 1.0, 0.0)):
        nrm = np.array([-dz, dx])
        for sgn in (1.0, -1.0):
            su, sv = lu + nrm[0] * 6.0 * sgn, lv + nrm[1] * 6.0 * sgn
            if ref.terrain.clear_box(su, sv, 1.2):
                ref.place('greens_layby_sign', su - dx * 2.5, sv - dz * 2.5, yaw=yaw_facing(-dx, -dz), category='ringway_layby')
                ref.place('bin_street', su + dx * 0.5, sv + dz * 0.5, yaw=0, tint=rgb(28, 46, 38), category='ringway_layby')
                break

    # Bake lane arrows into regional ground meshes
    quad_arrows = {}
    for au, av, adeg in arrow_chunks:
        key = (int(au) // 128, int(av) // 128)
        quad_arrows.setdefault(key, []).append((au, av, adeg))
    for (qx, qz), lst in quad_arrows.items():
        cu = float(np.mean([p[0] for p in lst]))
        cv = float(np.mean([p[1] for p in lst]))
        gm_f = GroundMesh(ref.terrain, cu, cv, fine=True)
        gm_c = GroundMesh(ref.terrain, cu, cv, fine=False)
        for gm in (gm_f, gm_c):
            for au, av, adeg in lst:
                gm.arrow(au, av, adeg, length_m=3.6, mat='paintline', lift_m=0.045, drop=True)
        nm = f'greens_rw_arrows_{qx}_{qz}'
        ref.register_ground(nm, gm_f, gm_c, near_m=80, far_m=240)
        ref.place(nm, cu, cv, yaw=0.0, fixed_y=gm_f.y0, far_m=240, category='ringway_arrows')

    # ------------------------------------------------------------------ 2. All 7 Roundabouts (TJCT kind == 1)
    rbt_sign_map = [
        (433.7, 420.2, 'docks'),
        (206.8, 61.4, 'a37_in'),
        (199.6, 459.8, 'north'),
        (51.9, 301.1, 'abbey'),
        (85.2, 396.2, 'alder'),
        (245.0, 299.0, 'centre'),
        (55.5, 150.9, 'weir'),
    ]
    for ji, j in enumerate(tjct):
        if j['kind'] != 1:
            continue
        ju, jv, jr = float(j['x'] / S), float(j['z'] / S), float(j['r'] / S)
        sign_key = min(rbt_sign_map, key=lambda s: math.hypot(s[0] - ju, s[1] - jv))[2]

        # Planted central island with circular sandstone kerb
        gm_f = GroundMesh(ref.terrain, ju, jv, fine=True)
        gm_c = GroundMesh(ref.terrain, ju, jv, fine=False)
        for gm in (gm_f, gm_c):
            gm.disc_patch(ju, jv, 9.2, 9.2, 0.0, ('grass', rgb(118, 152, 94)), lift_m=0.055, rings=3, segs=28,
                          rim_mat='kerb', rim_w_m=0.35, rim_h_m=0.10, drop=False)
            gm.disc_patch(ju, jv, 4.6, 4.6, 0.0, 'soil', lift_m=0.09, rings=2, segs=18,
                          rim_mat='sandstone', rim_w_m=0.2, rim_h_m=0.06, drop=False)
        nm_is = f'greens_rbt_island_{ji}'
        ref.register_ground(nm_is, gm_f, gm_c, near_m=70, far_m=280)
        ref.place(nm_is, ju, jv, yaw=0.0, fixed_y=gm_f.y0, far_m=280, category='rbt_islands')

        ref.place('greens_lime_tree', ju, jv, yaw=rng.uniform(0, 360), scale=0.88, drop=False, category='rbt_plants')
        for k in range(3):
            ang = k * math.tau / 3.0 + 0.4
            ref.place('greens_shrubbery', ju + math.cos(ang) * 1.45, jv + math.sin(ang) * 1.45,
                      yaw=rng.uniform(0, 360), scale=0.85, drop=False, category='rbt_plants')
            ang2 = ang + math.pi / 3.0
            ref.place('greens_council_bed_sm', ju + math.cos(ang2) * 2.55, jv + math.sin(ang2) * 2.55,
                      yaw=math.degrees(ang2) + 90.0, drop=False, category='rbt_plants')

        # Collect distinct approach arms into this roundabout
        app_arms = []
        for li, l in enumerate(tlan):
            if l['kind'] != 0 or l['joint'] != ji:
                continue
            pts = tpnt[l['first']:l['first'] + l['count']]
            if len(pts) < 2:
                continue
            end_u, end_v = float(pts[-1]['x'] / S), float(pts[-1]['z'] / S)
            d = np.array([end_u - ju, end_v - jv])
            dl = max(float(np.hypot(*d)), 1e-6)
            d /= dl
            if any(d[0] * o[0] + d[1] * o[1] > 0.91 for o, _, _ in app_arms):
                continue
            app_arms.append((d, pts, l))

        for d, pts, l in app_arms:
            # 1. Black-and-white chevron board on the central island rim directly facing this incoming arm
            cu, cv = ju + d[0] * 3.55, jv + d[1] * 3.55
            ref.place('greens_chevron', cu, cv, yaw=yaw_facing(d[0], d[1]), drop=False, category='rbt_chevrons')

            # 2. White & blue illuminated keep-left bollard on the central island kerb nose OR dual-carriageway
            # median splitter nose (NEVER inside a moving traffic lane!)
            placed_kl = False
            if l['facing'] >= 0:
                f = tlan[int(l['facing'])]
                pb = tpnt[f['first']:f['first'] + f['count']]
                if len(pb) >= 2:
                    p_end = np.array([float(pts[-1]['x'] / S), float(pts[-1]['z'] / S)])
                    qb_poly = np.stack([pb['x'] / S, pb['z'] / S], 1)
                    q_near, dist = _nearest_on_polyline(p_end, qb_poly)
                    if 1.8 <= dist <= 3.6:
                        nose = (p_end + q_near) * 0.5 + d * 1.4
                        ref.place('greens_keep_left', nose[0], nose[1], yaw=yaw_facing(d[0], d[1]),
                                  drop=True, category='rbt_bollards')
                        placed_kl = True
            if not placed_kl:
                # Safe island-kerb keep-left bollard just right of the chevron board (on the raised kerb, 0% in lane!)
                verge_n = np.array([d[1], -d[0]])
                ku, kv = ju + d[0] * 3.85 + verge_n[0] * 1.35, jv + d[1] * 3.85 + verge_n[1] * 1.35
                ref.place('greens_keep_left', ku, kv, yaw=yaw_facing(d[0], d[1]), drop=False, category='rbt_bollards')

            # 3. UK Green/Blue advance direction sign on left verge (verge_n = (d[1], -d[0])) facing arriving drivers
            verge_n = np.array([d[1], -d[0]])
            for back in (15.5, 13.0, 18.0):
                for off in (5.4, 4.4, 6.2):
                    su = ju + d[0] * (jr + back) + verge_n[0] * off
                    sv = jv + d[1] * (jr + back) + verge_n[1] * off
                    if 4 < su < 508 and 4 < sv < 508 and ref.terrain.clear_box(su, sv, 0.7):
                        ref.place(f'greens_dir_{sign_key}', su, sv, yaw=yaw_facing(d[0], d[1]),
                                  drop=False, category='rbt_signs')
                        break
                else:
                    continue
                break

    # ------------------------------------------------------------------ 3. Town Boundary Gateways (A37 v=0 + outer main roads)
    # Primary southern gateway: Kingsway / A37 (u~200..206, v=0..25)
    # Place WELCOME TO KINGSMERE cleanly in view of BOTH edge_a37_in (204, 2) and cr_edge (203, -4)!
    ref.place('greens_welcome', 198.0, 12.5, yaw=yaw_facing(0.22, -0.97), drop=False, category='gateway_welcome')
    ref.place('greens_welcome', 198.2, 2.2, yaw=yaw_facing(0.18, -0.98), drop=False, category='gateway_welcome')
    # Pair of 30 mph speed signs entering town at v=16.0 facing South, and NSL signs leaving town at v=5.0 facing North
    ref.place('greens_speed_30', 197.8, 16.0, yaw=yaw_facing(0, -1), drop=False, category='gateway_speed')
    ref.place('greens_speed_30', 207.8, 16.0, yaw=yaw_facing(0, -1), drop=False, category='gateway_speed')
    ref.place('greens_speed_nsl', 207.8, 5.0, yaw=yaw_facing(0, 1), drop=False, category='gateway_speed')
    ref.place('greens_speed_nsl', 197.6, 5.0, yaw=yaw_facing(0, 1), drop=False, category='gateway_speed')
    # Advance green A37 direction signs entering and leaving Kingsmere
    ref.place('greens_dir_a37_in', 197.2, 22.0, yaw=yaw_facing(0.12, -0.99), drop=False, category='gateway_signs')
    ref.place('greens_dir_a37_out', 208.8, 20.0, yaw=yaw_facing(-0.12, 0.99), drop=False, category='gateway_signs')
    # MERE FUELS 1997 filling station price totem (white body, green header, glowing amber prices!)
    ref.place('greens_price_board', 209.6, 15.5, yaw=yaw_facing(-0.45, -0.89), drop=False, category='gateway_fuels')
    ref.add_lamp(209.2, 15.0, h_m=4.6, reach_m=18.0, col=(1.0, 0.85, 0.58), power=1.0)
    # Five-bar galvanised field gates & rural boundary hedges on both verges
    for gu, gv, gy in ((194.2, 2.2, 0.0), (210.5, 2.4, 180.0), (194.0, 9.5, 85.0)):
        if ref.terrain.clear_box(gu, gv, 0.6):
            ref.place('greens_field_gate', gu, gv, yaw=gy, drop=False, category='gateway_gates')
    for hv in (2.5, 4.0, 6.8, 8.5, 12.5, 14.0):
        for hu in (195.0, 209.8):
            if ref.terrain.clear_box(hu, hv, 0.45):
                ref.place('hedge', hu, hv, yaw=90.0, scale=0.95, drop=False, category='gateway_hedges')
    for vv in range(2, 44, 4):
        for vu, fz in ((197.4, -1), (207.8, 1)):
            if ref.terrain.clear_box(vu, vv, 0.3):
                ref.place('greens_verge_post', vu, vv, yaw=yaw_facing(0, fz), drop=False, category='ringway_verge')

    # Other major outer town gateways
    outer_gateways = [
        (204.2, 503.0, 0.0, -1.0, 'north', 40),
        (7.5, 310.5, 1.0, -0.15, 'abbey', 40),
        (7.5, 149.8, 1.0, 0.08, 'weir', 40),
        (37.5, 503.0, 0.22, -0.97, 'alder', 40),
        (475.0, 503.0, -0.1, -0.99, 'docks', 40),
        (319.0, 7.5, 0.05, 1.0, 'a37_in', 30),
    ]
    for gu, gv, idx, idz, skey, lim in outer_gateways:
        lvx, lvz = -idz, idx
        rvx, rvz = idz, -idx
        wu, wv = gu + lvx * 4.8, gv + lvz * 4.8
        if ref.terrain.clear_box(wu, wv, 0.7):
            ref.place('greens_welcome', wu, wv, yaw=yaw_facing(-idx, -idz), drop=False, category='gateway_welcome')
        sp_key = 'greens_speed_30' if lim == 30 else 'greens_speed_40'
        for sgn, (vx, vz) in ((1, (lvx, lvz)), (-1, (rvx, rvz))):
            su, sv = gu + idx * 4.5 + vx * 4.2, gv + idz * 4.5 + vz * 4.2
            if ref.terrain.clear_box(su, sv, 0.45):
                ref.place(sp_key, su, sv, yaw=yaw_facing(-idx, -idz), drop=False, category='gateway_speed')
        du, dv = gu + idx * 9.5 + lvx * 4.8, gv + idz * 9.5 + lvz * 4.8
        if ref.terrain.clear_box(du, dv, 0.7):
            ref.place(f'greens_dir_{skey}', du, dv, yaw=yaw_facing(-idx, -idz), drop=False, category='gateway_signs')
        fgu, fgv = gu + rvx * 5.6, gv + rvz * 5.6
        if ref.terrain.clear_box(fgu, fgv, 0.8):
            ref.place('greens_field_gate', fgu, fgv, yaw=yaw_along(idx, idz), drop=False, category='gateway_gates')
