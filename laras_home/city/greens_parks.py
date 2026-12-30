"""Area 1: Queen's Park, Abbey Meadows, Northfield Green, St Agnes Green, Alder Green, Castle Mound, Weir Park green.

Builds tar and gravel paths with stone edging from gate to gate, worn shortcuts, mown stripes, duck ponds with real
edges and reeds, Victorian bandstand with deckchairs, bowling green with club hut, fenced tennis court with sagging net,
fenced playground (swings, slide, roundabout on rubber tiles), formal rose garden with arches, council flower beds,
shrubberies, mixed big old trees (lime, willow, existing tree_a/b/c with BODY), benches, bins, Victorian park lamps
(with real LAMP lights), park keeper's hut, gate piers, open iron gates, borough notices, goal posts with bare earth,
daisy/long-grass tufts under trees, mole hills, and walkable WWAY paths.
"""
import math
from random import Random

import numpy as np

import bodies
import greens_kit as gk
from greens_ground import (
    GroundMesh, K, M, S, resample_uv, smooth_uv, yaw_along, yaw_facing,
)
from greens_mesh import rgb

LEAF_FLAG = 0x10000  # wind sway + seasonal autumn/winter colour & leaf fall (city_shaders.h)
MOWN_LIGHT = ('grass', rgb(156, 178, 122))
MOWN_DARK = ('grass', rgb(118, 146, 94))
TAR_PATH = ('asphalt_old', rgb(158, 156, 152))
GRAVEL_PATH = ('gravel', rgb(212, 198, 172))
SOIL_WORN = ('soil', rgb(162, 138, 108))
COURT_GREEN = ('asphalt', rgb(72, 114, 78))
BOWLS_A = ('grass', rgb(112, 152, 88))
BOWLS_B = ('grass', rgb(134, 170, 104))
PARK_GREEN_TINT = rgb(36, 74, 48)
TREE_TINTS = (rgb(255, 255, 255), rgb(235, 245, 215), rgb(248, 238, 206), rgb(218, 236, 224))


def _register_park_models(ref):
    ref.register('greens_bandstand', gk.bandstand, near_m=55, far_m=240,
                 body_spec=('cylinder', 'brick', 4.3, 4.5))
    ref.register('greens_bandstand_chairs', gk.bandstand_chairs, near_m=32, far_m=110, body_spec=None)
    ref.register('greens_swings', gk.swings, near_m=38, far_m=130,
                 body_spec=('box', 'steel', -2.1, 0, -1.0, 2.1, 2.5, 1.0))
    ref.register('greens_slide', gk.slide, near_m=38, far_m=130,
                 body_spec=('box', 'steel', -0.45, 0, -3.3, 0.45, 2.9, 1.7))
    ref.register('greens_roundabout_play', gk.roundabout_play, near_m=35, far_m=120,
                 body_spec=('cylinder', 'steel', 1.25, 1.05))
    ref.register('greens_play_fence', gk.play_fence, near_m=34, far_m=120,
                 body_spec=('box', 'steel', 0.0, 0, -0.05, 2.5, 1.02, 0.05))
    ref.register('greens_tennis_net', gk.tennis_net, near_m=42, far_m=150,
                 body_spec=('box', 'steel', -6.4, 0, -0.06, 6.4, 1.08, 0.06))
    ref.register('greens_court_fence', gk.court_fence, near_m=45, far_m=180,
                 body_spec=('box', 'steel', 0.0, 0, -0.06, 3.0, 2.8, 0.06))
    ref.register('greens_bowls_hut', gk.bowls_hut, near_m=50, far_m=210,
                 body_spec=('box', 'wood', -3.2, 0, -2.2, 3.2, 3.8, 3.6))
    ref.register('greens_keeper_hut', gk.keeper_hut, near_m=45, far_m=180,
                 body_spec=('box', 'brick', -1.7, 0, -1.4, 1.7, 3.2, 1.4))
    ref.register('greens_gate_pier', gk.gate_pier, near_m=42, far_m=160,
                 body_spec=('box', 'brick', -0.36, 0, -0.36, 0.36, 2.3, 0.36))
    ref.register('greens_gate_open', gk.gate_open, near_m=38, far_m=140, body_spec=None)
    ref.register('greens_rose_arch', gk.rose_arch, near_m=36, far_m=130, flags=LEAF_FLAG, body_spec=None)
    ref.register('greens_council_bed_0', gk.council_bed, near_m=36, far_m=140, body_spec=None, style=0)
    ref.register('greens_council_bed_1', gk.council_bed, near_m=36, far_m=140, body_spec=None, style=1)
    ref.register('greens_council_bed_sm', gk.council_bed, near_m=32, far_m=120, body_spec=None, w=2.8, d=1.5, style=2)
    ref.register('greens_shrubbery', gk.shrubbery, near_m=42, far_m=160, flags=LEAF_FLAG,
                 body_spec=('cylinder', 'leaves', 1.2, 1.2))
    ref.register('greens_willow_tree', gk.willow_tree, near_m=55, far_m=240, flags=LEAF_FLAG,
                 body_spec=('tree', 0.36, 3.6))
    ref.register('greens_lime_tree', gk.lime_tree, near_m=55, far_m=240, flags=LEAF_FLAG,
                 body_spec=('tree', 0.28, 4.0))
    ref.register('greens_young_tree', gk.young_tree, near_m=38, far_m=140, flags=LEAF_FLAG,
                 body_spec=('tree', 0.14, 2.0))
    ref.register('greens_daisy_tuft', gk.daisy_tuft, near_m=26, far_m=80, body_spec=None)
    ref.register('greens_reed_clump', gk.reed_clump, near_m=30, far_m=100, flags=LEAF_FLAG, body_spec=None)
    ref.register('greens_park_lamp', gk.park_lamp, near_m=42, far_m=170,
                 body_spec=('cylinder', 'steel', 0.16, 3.4))
    ref.register('greens_goal_posts', gk.goal_posts, near_m=45, far_m=180,
                 body_spec=('fixed_parts', 'wood', [
                     bodies.box(-2.82 * M, 0, -0.07 * M, -2.68 * M, 2.25 * M, 0.07 * M),
                     bodies.box(2.68 * M, 0, -0.07 * M, 2.82 * M, 2.25 * M, 0.07 * M),
                 ]))
    ref.register('greens_mole_hill', gk.mole_hill, near_m=20, far_m=55, body_spec=None)
    for key, title in (
        ('greens_notice_queens', "QUEEN'S PARK"),
        ('greens_notice_abbey', 'ABBEY MEADOWS'),
        ('greens_notice_northfield', 'NORTHFIELD GREEN'),
        ('greens_notice_stagnes', 'ST AGNES GREEN'),
        ('greens_notice_alder', 'ALDER GREEN'),
        ('greens_notice_castle', 'CASTLE MOUND'),
        ('greens_notice_weir', 'WEIR PARK'),
    ):
        ref.register(key, gk.notice, near_m=36, far_m=120,
                     body_spec=('box', 'steel', -0.68, 0, -0.08, 0.68, 2.02, 0.08), title=title)


def _find_fence_gates(ref, u0, u1, v0, v1):
    """Detect real perimeter gate gaps directly from fence_park things in city.trc."""
    fp = ref.existing_prop('fence_park')
    if fp is None:
        return []
    th = ref.th
    u, v = th['p'][:, 0] / S, th['p'][:, 2] / S
    m = (th['far'] > 0) & (th['mesh'] == fp) & (u > u0) & (u < u1) & (v > v0) & (v < v1)
    if m.sum() < 8:
        return []
    pts = np.stack([u[m], v[m]], 1)
    ctr = pts.mean(0)
    ang = np.arctan2(pts[:, 1] - ctr[1], pts[:, 0] - ctr[0])
    pts = pts[np.argsort(ang)]
    gates = []
    for i in range(len(pts)):
        a, b = pts[i], pts[(i + 1) % len(pts)]
        d = float(np.hypot(*(b - a)))
        if 2.2 < d < 12.0:
            mid = (a + b) * 0.5
            # Tangential direction along fence and inward normal toward park centre
            t = (b - a) / max(d, 1e-6)
            n = np.array([-t[1], t[0]])
            if np.dot(n, ctr - mid) < 0:
                n = -n
            gates.append((mid, a, b, t, n))
    return gates


def _existing_obstacles(ref, u0, u1, v0, v1):
    """Collect positions of existing trees, fountains, nods, and plots in a box to avoid collisions."""
    th = ref.th
    u, v = th['p'][:, 0] / S, th['p'][:, 2] / S
    m = (th['far'] > 0) & (u > u0) & (u < u1) & (v > v0) & (v < v1)
    pts = []
    for i in np.flatnonzero(m):
        mi = int(th[i]['mesh']) - ref.first_prop
        if 0 <= mi < len(ref.names):
            nm = ref.names[mi].split('.')[0]
            if nm.startswith(('tree', 'nod_', 'plot_', 'fountain', 'boat_', 'castle', 'bench', 'bed')):
                r = 2.6 if nm in ('fountain', 'castle', 'boat_shed') else (1.3 if nm.startswith(('tree', 'nod_')) else 0.9)
                pts.append((float(u[i]), float(v[i]), r, nm))
    return pts


def _free_from(u, v, obs, extra_r=0.0):
    for ou, ov, r, _ in obs:
        if math.hypot(u - ou, v - ov) < r + extra_r:
            return False
    return True


def _place_gate_furniture(ref, gates, notice_key, obs):
    """Place brick gate piers flush with gate leaves (3.6 m opening = +-0.82 blocks), infill rails, open gates, bin, notice."""
    for idx, (mid, a, b, t, n) in enumerate(gates):
        half_gap = float(np.hypot(*(b - a))) * 0.5
        pier_off = min(0.82, half_gap * 0.85)
        fyaw_fence = yaw_along(t[0], t[1])
        for sgn in (-1.0, 1.0):
            pu, pv = mid[0] + t[0] * pier_off * sgn, mid[1] + t[1] * pier_off * sgn
            ref.place('greens_gate_pier', pu, pv, yaw=fyaw_fence, category='park_gates')
            # Close any gap between old fence end and the brick pier with a matching fence_park section
            extra = half_gap - pier_off - 0.2
            if extra > 0.3:
                iu = mid[0] + t[0] * (pier_off + extra * 0.5) * sgn
                iv = mid[1] + t[1] * (pier_off + extra * 0.5) * sgn
                ref.place('fence_park', iu, iv, yaw=fyaw_fence, scale=min(1.15, extra), category='park_gates')
        # Open iron gates facing outward (-n), folding inward (+n)
        ref.place('greens_gate_open', mid[0], mid[1], yaw=yaw_facing(-n[0], -n[1]), category='park_gates')
        # Noticeboard just inside the gate on the right side, facing arriving visitors (-n)
        nu, nv = mid[0] + t[0] * (pier_off + 0.95) + n[0] * 1.15, mid[1] + t[1] * (pier_off + 0.95) + n[1] * 1.15
        if ref.terrain.clear_box(nu, nv, 0.4):
            ref.place(notice_key, nu, nv, yaw=yaw_facing(-n[0], -n[1]), category='park_notices')
            obs.append((nu, nv, 1.0, 'notice'))
        # Litter bin on the opposite side inside the gate
        bu, bv = mid[0] - t[0] * (pier_off + 0.75) + n[0] * 1.0, mid[1] - t[1] * (pier_off + 0.75) + n[1] * 1.0
        if ref.terrain.clear_box(bu, bv, 0.35):
            ref.place('bin_street', bu, bv, yaw=yaw_facing(-n[0], -n[1]), tint=PARK_GREEN_TINT, category='park_bins')
            obs.append((bu, bv, 0.7, 'bin'))


def _dress_path(ref, pts, obs, bench_every=12.0, lamp_every=11.0, zone=0, way_id=-1, rng=None, bins=True):
    """Place benches facing onto a park path, bins beside benches, and Victorian park lamps with LAMP lights."""
    p = resample_uv(pts, 1.0)
    if len(p) < 3:
        return
    if rng is None:
        rng = Random(42)
    s_acc = 0.0
    next_bench = 4.5
    next_lamp = 3.5
    side_flip = 1
    for i in range(1, len(p) - 1):
        seg = float(np.hypot(*(p[i] - p[i - 1])))
        s_acc += seg
        d = p[i + 1] - p[i - 1]
        l = max(float(np.hypot(*d)), 1e-6)
        n = np.array([-d[1] / l, d[0] / l])
        if s_acc >= next_bench:
            next_bench += bench_every
            side_flip = -side_flip
            off = 1.05 * side_flip
            bu, bv = float(p[i, 0] + n[0] * off), float(p[i, 1] + n[1] * off)
            if ref.terrain.clear_box(bu, bv, 0.55) and _free_from(bu, bv, obs, 0.9):
                # Face bench INWARD toward the path (-n * side_flip)
                fyaw = yaw_facing(-n[0] * side_flip, -n[1] * side_flip)
                ref.place('bench', bu, bv, yaw=fyaw, category='park_benches')
                obs.append((bu, bv, 1.1, 'bench'))
                if way_id >= 0:
                    ref.walks.add_bench_place(bu, bv, fyaw, way_id, zone=zone)
                if bins and rng.random() < 0.55:
                    du, dv = d[0] / l, d[1] / l
                    ku, kv = bu + du * 0.85, bv + dv * 0.85
                    if ref.terrain.clear_box(ku, kv, 0.35) and _free_from(ku, kv, obs, 0.5):
                        ref.place('bin_street', ku, kv, yaw=fyaw, tint=PARK_GREEN_TINT, category='park_bins')
                        obs.append((ku, kv, 0.6, 'bin'))
        if s_acc >= next_lamp:
            next_lamp += lamp_every
            sgn = -side_flip
            lu, lv = float(p[i, 0] + n[0] * (0.95 * sgn)), float(p[i, 1] + n[1] * (0.95 * sgn))
            if ref.terrain.clear_box(lu, lv, 0.4) and _free_from(lu, lv, obs, 0.8):
                ref.place('greens_park_lamp', lu, lv, yaw=yaw_facing(-n[0] * sgn, -n[1] * sgn), category='park_lamps')
                ref.add_lamp(lu, lv, h_m=3.15, reach_m=21.0, col=(1.0, 0.80, 0.46), power=1.1)
                obs.append((lu, lv, 0.75, 'lamp'))


def _mown_stripes(g, cu, cv, half_l_m, half_w_m, deg, stripe_w_m=2.6):
    """Add alternating subtle light/dark freshly mown municipal lawn stripes."""
    a = math.radians(deg)
    ca, sa = math.cos(a), math.sin(a)
    n_stripes = max(2, int(round(2.0 * half_w_m / stripe_w_m)))
    sw = (2.0 * half_w_m) / n_stripes
    for i in range(n_stripes):
        if i % 2 == 0:
            continue
        off_m = -half_w_m + (i + 0.5) * sw
        su = cu - off_m * K * sa
        sv = cv + off_m * K * ca
        g.rect_patch(su, sv, half_l_m, sw * 0.48, deg, MOWN_LIGHT, lift_m=0.016, grid_m=4.5)


def _place_fence_ring(ref, cu, cv, half_l_m, half_w_m, deg, fence_name, bay_m, gate_side=0, category='park_fences'):
    """Place a rectangular fence perimeter (tennis court or playground) with an open doorway gap on gate_side."""
    a = math.radians(deg)
    ca, sa = math.cos(a), math.sin(a)
    def uv(lx, lz):
        return (cu + (lx * ca - lz * sa) * K, cv + (lx * sa + lz * ca) * K)
    corners = [(-half_l_m, -half_w_m), (half_l_m, -half_w_m), (half_l_m, half_w_m), (-half_l_m, half_w_m)]
    for side in range(4):
        p0, p1 = corners[side], corners[(side + 1) % 4]
        length = math.hypot(p1[0] - p0[0], p1[1] - p0[1])
        n_bays = max(1, int(round(length / bay_m)))
        step = length / n_bays
        dx, dz = (p1[0] - p0[0]) / length, (p1[1] - p0[1]) / length
        u0, v0 = uv(*p0)
        u1, v1 = uv(*p1)
        fyaw = yaw_along(u1 - u0, v1 - v0)
        for i in range(n_bays):
            if side == gate_side and i == n_bays // 2:
                continue  # open entrance bay!
            au, av = uv(p0[0] + dx * i * step, p0[1] + dz * i * step)
            ref.place(fence_name, au, av, yaw=fyaw, scale=step / bay_m, category=category)


def _scatter_lawn_life(ref, rng, box_uv, obs, n_daisies=24, n_moles=10, n_shrubs=6, n_trees=6):
    """Place daisy/long-grass tufts under existing trees, mole hills, shrubberies, and mixed specimen trees."""
    u0, u1, v0, v1 = box_uv
    # Long grass & daisies directly under existing park trees
    tree_pts = [(ou, ov) for ou, ov, _, nm in obs if nm.startswith('tree')]
    for tu, tv in tree_pts[:n_daisies]:
        for _ in range(2):
            ang = rng.uniform(0, math.tau)
            rad = rng.uniform(0.55, 1.35)
            du, dv = tu + rad * math.cos(ang), tv + rad * math.sin(ang)
            if u0 < du < u1 and v0 < dv < v1 and ref.terrain.is_grass(du, dv):
                ref.place('greens_daisy_tuft', du, dv, yaw=rng.uniform(0, 360),
                          scale=rng.uniform(0.8, 1.2), category='park_daisies')
    # Mole hills in quiet lawn corners
    placed = 0
    for _ in range(n_moles * 6):
        if placed >= n_moles:
            break
        mu, mv = rng.uniform(u0 + 2, u1 - 2), rng.uniform(v0 + 2, v1 - 2)
        if ref.terrain.is_grass(mu, mv) and _free_from(mu, mv, obs, 1.5):
            ref.place('greens_mole_hill', mu, mv, yaw=rng.uniform(0, 360), scale=rng.uniform(0.85, 1.3), category='park_moles')
            placed += 1
    # Shrubberies around edges
    placed = 0
    for _ in range(n_shrubs * 8):
        if placed >= n_shrubs:
            break
        su, sv = rng.uniform(u0 + 2, u1 - 2), rng.uniform(v0 + 2, v1 - 2)
        if ref.terrain.is_grass(su, sv) and ref.terrain.clear_box(su, sv, 1.1) and _free_from(su, sv, obs, 2.2):
            ref.place('greens_shrubbery', su, sv, yaw=rng.uniform(0, 360), scale=rng.uniform(0.85, 1.25), category='park_shrubs')
            obs.append((su, sv, 1.4, 'shrub'))
            placed += 1
    # Mixed big old trees (lime_tree + existing tree_a/b/c, all with BODY!)
    placed = 0
    for _ in range(n_trees * 8):
        if placed >= n_trees:
            break
        tu, tv = rng.uniform(u0 + 3, u1 - 3), rng.uniform(v0 + 3, v1 - 3)
        if ref.terrain.is_grass(tu, tv) and ref.terrain.clear_box(tu, tv, 1.4) and _free_from(tu, tv, obs, 3.2):
            kind = rng.choice(('greens_lime_tree', 'tree_a', 'tree_b', 'tree_c'))
            ref.place(kind, tu, tv, yaw=rng.uniform(0, 360), scale=rng.uniform(0.95, 1.35),
                      tint=rng.choice(TREE_TINTS), category='park_trees')
            obs.append((tu, tv, 2.2, 'tree_new'))
            placed += 1


def _build_queens_park(ref, rng):
    """Queen's Park (u=280..342, v=366..424): full Victorian municipal park layout."""
    u0, u1, v0, v1 = 278.0, 344.0, 366.0, 424.0
    obs = _existing_obstacles(ref, u0, u1, v0, v1)
    gates = _find_fence_gates(ref, u0, u1, v0, v1)
    # Locate central fountain dynamically
    f_id = ref.existing_prop('fountain')
    fu, fv = 308.9, 393.2
    if f_id is not None:
        m = (ref.th['mesh'] == f_id) & (ref.th['p'][:, 0] / S > u0) & (ref.th['p'][:, 0] / S < u1) & (ref.th['p'][:, 2] / S > v0)
        if m.any():
            fu = float(ref.th['p'][m, 0][0] / S)
            fv = float(ref.th['p'][m, 2][0] / S)

    _place_gate_furniture(ref, gates, 'greens_notice_queens', obs)

    # Reserve clearings for hero features so random scatter never collides with them
    band_uv = (303.5, 381.0)
    pond_uv = (330.0, 391.5)
    bowls_uv = (295.0, 376.0)
    tennis_uv = (315.5, 411.5)
    play_uv = (320.0, 377.5)
    rose_uv = (318.5, 397.5)
    keeper_uv = (326.5, 405.5)
    goal_uv = (292.0, 396.5)
    for (xu, xv, rad) in (
        (*band_uv, 4.5), (*pond_uv, 4.2), (*bowls_uv, 4.8), (*tennis_uv, 5.0),
        (*play_uv, 4.2), (*rose_uv, 4.0), (*keeper_uv, 2.5), (*goal_uv, 3.2), (fu, fv, 4.8),
    ):
        obs.append((xu, xv, rad, 'reserved'))

    # Build terrain-draped surface mesh for Queen's Park (fine & far)
    gm_f = GroundMesh(ref.terrain, fu, fv, fine=True)
    gm_c = GroundMesh(ref.terrain, fu, fv, fine=False)
    for gm in (gm_f, gm_c):
        # Subtle mown stripes across open lawns
        _mown_stripes(gm, 304.0, 392.0, 22.0, 16.0, 18.0, 2.8)
        _mown_stripes(gm, 318.0, 389.0, 14.0, 12.0, 18.0, 2.8)

        # Central circular gravel plaza around the Victorian fountain
        gm.disc_patch(fu, fv, 7.6, 7.6, 0.0, GRAVEL_PATH, lift_m=0.036, rings=3, segs=28,
                      rim_mat='sandstone', rim_w_m=0.22, rim_h_m=0.04)

        # Sweeping tar paths with granite kerb edging from EVERY gate into the central fountain plaza
        for mid, a, b, t, n in gates:
            entry = mid + n * 0.4
            to_c = np.array([fu - entry[0], fv - entry[1]])
            dist = float(np.hypot(*to_c))
            if dist > 4.0:
                u_dir = to_c / dist
                perp = np.array([-u_dir[1], u_dir[0]])
                bend = (entry + np.array([fu, fv])) * 0.5 + perp * (dist * 0.08)
                end_pt = np.array([fu, fv]) - u_dir * (7.2 * K)
                curve = smooth_uv([mid - n * 0.4, entry, bend, end_pt], step=1.4)
                gm.path(curve, half_w_m=1.25, mat=TAR_PATH, edge_mat='kerb', edge_w_m=0.14, lift_m=0.04)

        # Full gravel perimeter loop walk winding past all 5 gates & attractions
        loop_pts = smooth_uv([
            (283.5, 377.5), (295.0, 371.0), (316.0, 371.0), (330.0, 381.0),
            (334.0, 395.0), (324.5, 412.0), (305.0, 415.5), (288.0, 413.0), (283.0, 396.0),
        ], step=1.8, closed=True)
        gm.path(loop_pts, half_w_m=1.05, mat=GRAVEL_PATH, edge_mat='sandstone', edge_w_m=0.12, lift_m=0.038)

        # Branch paths stopping cleanly at the edges of the Rose Garden terrace (no kerb cutting across terrace)
        gm.path([(fu + 2.9, fv + 1.3), (316.5, 397.5)], 0.95, GRAVEL_PATH, 'sandstone', 0.12, 0.04)
        gm.path([(323.0, 396.5), (326.5, 394.0)], 0.95, GRAVEL_PATH, 'sandstone', 0.12, 0.04)
        # Paved yorkstone terrace framing the Rose Garden and existing nod_stair_statues
        gm.rect_patch(319.8, 397.5, 7.4, 5.2, 0.0, ('yorkstone', rgb(206, 194, 170)),
                      lift_m=0.052, grid_m=2.5, border_mat='sandstone', border_w_m=0.22, border_h_m=0.04)
        # Octagonal gravel apron around the Bandstand
        gm.disc_patch(*band_uv, 6.2, 6.2, 0.0, GRAVEL_PATH, lift_m=0.038, rings=2, segs=16,
                      rim_mat='sandstone', rim_w_m=0.2, rim_h_m=0.04)

        # Duck Pond: dark soil bed + shimmering water + raised stone coping rim
        gm.disc_patch(*pond_uv, 5.6, 4.0, -18.0, 'water', lift_m=0.035, rings=3, segs=24,
                      rim_mat='sandstone', rim_w_m=0.45, rim_h_m=0.16)

        # Bowling Green: flat manicured striped turf + recessed timber ditch + sandstone walk
        gm.rect_patch(*bowls_uv, 6.8, 6.8, 0.0, BOWLS_A, lift_m=0.042, grid_m=2.8,
                      border_mat=('wood', rgb(82, 58, 38)), border_w_m=0.35, border_h_m=0.04)
        for s_i in range(6):
            if s_i % 2:
                gm.rect_patch(bowls_uv[0], bowls_uv[1] + (-5.6 + (s_i + 0.5) * 1.86) * K,
                              6.4, 0.9, 0.0, BOWLS_B, lift_m=0.048, grid_m=3.5)

        # Tennis Court: dark green tarmac court + crisp white singles/doubles/service lines
        tc_u, tc_v, tc_deg = tennis_uv[0], tennis_uv[1], -10.0
        gm.rect_patch(tc_u, tc_v, 9.2, 4.8, tc_deg, COURT_GREEN, lift_m=0.042, grid_m=3.0,
                      border_mat='kerb', border_w_m=0.16, border_h_m=0.03)
        a = math.radians(tc_deg)
        ca, sa = math.cos(a), math.sin(a)
        def t_uv(lx, lz):
            return (tc_u + (lx * ca - lz * sa) * K, tc_v + (lx * sa + lz * ca) * K)
        # Outer doubles court 16.4 x 7.4 m, singles 16.4 x 5.6 m, service line +-4.4 m, centre service line
        for lx0, lz0, lx1, lz1 in (
            (-8.2, -3.7, 8.2, -3.7), (-8.2, 3.7, 8.2, 3.7), (-8.2, -3.7, -8.2, 3.7), (8.2, -3.7, 8.2, 3.7),
            (-8.2, -2.8, 8.2, -2.8), (-8.2, 2.8, 8.2, 2.8), (-4.4, -2.8, -4.4, 2.8), (4.4, -2.8, 4.4, 2.8),
            (-4.4, 0.0, 4.4, 0.0),
        ):
            gm.line_mark(t_uv(lx0, lz0), t_uv(lx1, lz1), 0.045, 'paintline', lift_m=0.052)

        # Park Keeper's Hut gravel yard
        gm.rect_patch(*keeper_uv, 3.2, 2.6, 20.0, GRAVEL_PATH, lift_m=0.036, grid_m=2.5)

        # Worn earth shortcuts across the grass + bare earth in front of goal posts
        gm.worn_path([(286.0, 381.0), (294.0, 387.0), (302.0, 391.5)], half_w_m=0.52, mat=SOIL_WORN)
        gm.worn_path([(314.0, 374.0), (317.0, 383.0), (313.5, 390.0)], half_w_m=0.50, mat=SOIL_WORN)
        gm.worn_path([(292.0, 409.0), (301.0, 405.0), (306.5, 397.5)], half_w_m=0.48, mat=SOIL_WORN)
        gm.disc_patch(goal_uv[0] + 0.5, goal_uv[1], 2.6, 1.8, 0.0, SOIL_WORN, lift_m=0.025, rings=2, segs=12)

    ref.register_ground('greens_ground_queens', gm_f, gm_c, near_m=80, far_m=320)
    ref.place('greens_ground_queens', fu, fv, yaw=0.0, fixed_y=gm_f.y0, far_m=320, category='park_ground')

    # Update SURF bytes for paths & pond + add walkable WWAY network
    loop_pts = smooth_uv([
        (283.5, 377.5), (295.0, 371.0), (316.0, 371.0), (330.0, 381.0),
        (334.0, 395.0), (324.5, 412.0), (305.0, 415.5), (288.0, 413.0), (283.0, 396.0),
    ], step=2.2, closed=True)
    ref.terrain.paint_strip_surf(loop_pts, 0.55, 2)  # gravel
    ref.terrain.paint_disc_surf(*pond_uv, 5.2 * K, 3.6 * K, -18.0, 6)  # water
    # Walkable WWAY loop segments & gate-to-fountain spokes
    wid_loop = ref.walks.add_path(loop_pts[:len(loop_pts) // 2 + 1], kind=3, zone=5, half_w_m=0.9, label="Queen's Park south-east loop")
    wid_loop2 = ref.walks.add_path(loop_pts[len(loop_pts) // 2:], kind=3, zone=5, half_w_m=0.9, label="Queen's Park north-west loop")
    _dress_path(ref, loop_pts, obs, bench_every=11.0, lamp_every=10.5, zone=5, way_id=wid_loop, rng=rng)
    for mid, a, b, t, n in gates:
        spoke = resample_uv([mid, (fu, fv)], 2.0)
        # Stop outside fountain rim
        d = np.hypot(fu - mid[0], fv - mid[1])
        if d > 4.0:
            end = np.array([fu, fv]) - (np.array([fu, fv]) - mid) / d * (7.2 * K)
            pts_sp = resample_uv([mid, end], 2.0)
            ref.terrain.paint_strip_surf(pts_sp, 0.6, 0)  # tar
            wid = ref.walks.add_path(pts_sp, kind=3, zone=5, half_w_m=1.1, label="Queen's Park gate walk")
            _dress_path(ref, pts_sp, obs, bench_every=12.0, lamp_every=10.0, zone=5, way_id=wid, rng=rng)
    ref.walks.add_path([(fu + 2.6, fv + 1.0), (318.5, 397.5), (326.0, 394.5)], kind=3, zone=5, half_w_m=0.9, label="Queen's Park rose garden walk")

    # Place hero 3D park structures
    # 1. Bandstand + Deckchairs + Warm bandstand lamp (deckchairs on the open lawn to the east, clear of SW tar path)
    byaw = yaw_facing(1.0, 0.55)
    ref.place('greens_bandstand', *band_uv, yaw=byaw, category='park_bandstand')
    ref.add_lamp(band_uv[0], band_uv[1], h_m=3.9, reach_m=24.0, col=(1.0, 0.85, 0.55), power=1.4)
    bd = np.array([1.0, 0.55]) / math.hypot(1.0, 0.55)
    ref.place('greens_bandstand_chairs', band_uv[0] + bd[0] * 3.8, band_uv[1] + bd[1] * 3.8, yaw=byaw, category='park_bandstand')

    # 2. Duck Pond reeds & weeping willow
    for ang_deg in (20, 75, 145, 210, 290, 340):
        ar = math.radians(ang_deg)
        ru = pond_uv[0] + math.cos(ar) * (5.2 * K)
        rv = pond_uv[1] + math.sin(ar) * (3.7 * K)
        ref.place('greens_reed_clump', ru, rv, yaw=ang_deg, scale=rng.uniform(0.85, 1.25), category='park_pond')
    ref.place('greens_willow_tree', pond_uv[0] + 2.8, pond_uv[1] + 1.4, yaw=35, scale=1.15, category='park_trees')
    ref.place('bench', pond_uv[0] - 2.9, pond_uv[1] + 1.2, yaw=yaw_facing(1, -0.4), category='park_benches')

    # 3. Bowling Green & Club Hut + spectators' benches
    ref.place('greens_bowls_hut', bowls_uv[0] - 3.6, bowls_uv[1], yaw=yaw_facing(1, 0), category='park_bowls')
    ref.add_lamp(bowls_uv[0] - 2.5, bowls_uv[1], h_m=2.7, reach_m=18.0, col=(1.0, 0.82, 0.50), power=1.0)
    for dz in (-1.6, 1.6):
        ref.place('bench', bowls_uv[0] + 3.4, bowls_uv[1] + dz, yaw=yaw_facing(-1, 0), category='park_benches')

    # 4. Tennis Court: sagging net + 2.75 m chain-link fence perimeter
    ref.place('greens_tennis_net', *tennis_uv, yaw=yaw_along(-math.sin(math.radians(-10.0)), math.cos(math.radians(-10.0))), category='park_tennis')
    _place_fence_ring(ref, tennis_uv[0], tennis_uv[1], 9.4, 5.0, -10.0, 'greens_court_fence', 3.0, gate_side=0, category='park_tennis')

    # 5. Children's Playground: swings, slide, roundabout inside green bow-top fence
    ref.place('greens_swings', play_uv[0] - 1.5, play_uv[1] + 0.5, yaw=0.0, category='park_play')
    ref.place('greens_slide', play_uv[0] + 1.5, play_uv[1] + 0.6, yaw=180.0, category='park_play')
    ref.place('greens_roundabout_play', play_uv[0] + 0.2, play_uv[1] - 1.1, yaw=25.0, category='park_play')
    _place_fence_ring(ref, play_uv[0], play_uv[1], 7.0, 5.0, 0.0, 'greens_play_fence', 2.5, gate_side=2, category='park_play')
    ref.place('bench', play_uv[0] - 2.2, play_uv[1] + 2.6, yaw=yaw_facing(0, -1), category='park_benches')
    ref.place('bin_street', play_uv[0] + 1.5, play_uv[1] + 2.6, yaw=0, tint=PARK_GREEN_TINT, category='park_bins')

    # 6. Formal Rose Garden: rose arches + 4 symmetrical council beds
    for x_off in (-2.4, -0.6, 1.2):
        ref.place('greens_rose_arch', rose_uv[0] + x_off, rose_uv[1], yaw=90.0, category='park_roses')
    for dx, dz in ((-1.8, -1.6), (0.6, -1.6), (-1.8, 1.6), (0.6, 1.6)):
        ref.place('greens_council_bed_sm', rose_uv[0] + dx, rose_uv[1] + dz, yaw=0.0, category='park_beds')

    # 7. Park Keeper's Hut + Goal Posts + Council Flower Beds around central lawn + Avenue Lime Trees
    ref.place('greens_keeper_hut', *keeper_uv, yaw=yaw_facing(-1, -1), category='park_keeper')
    ref.place('greens_goal_posts', *goal_uv, yaw=yaw_facing(1, 0), category='park_goals')
    for i, (bu, bv, by) in enumerate((
        (308.9, 385.5, 0), (308.9, 401.0, 0), (300.5, 393.2, 90), (316.0, 391.5, 70),
        (287.0, 384.0, 20), (313.0, 372.5, -10),
    )):
        if _free_from(bu, bv, obs, 1.0):
            ref.place(f'greens_council_bed_{i % 2}', bu, bv, yaw=by, category='park_beds')
            obs.append((bu, bv, 1.5, 'bed'))
    # Avenue of stately lime trees framing the south-west promenade
    for t_i in range(4):
        frac = (t_i + 0.6) / 4.2
        lu = 282.5 + (fu - 282.5) * frac
        lv = 377.5 + (fv - 377.5) * frac
        for sgn in (-1, 1):
            tu, tv = lu - 0.55 * sgn * 3.0, lv + 0.83 * sgn * 3.0
            if ref.terrain.is_grass(tu, tv) and _free_from(tu, tv, obs, 2.2):
                ref.place('greens_lime_tree', tu, tv, yaw=rng.uniform(0, 360), scale=rng.uniform(0.95, 1.15), category='park_trees')
                obs.append((tu, tv, 2.0, 'tree_ave'))

    _scatter_lawn_life(ref, rng, (u0 + 4, u1 - 4, v0 + 4, v1 - 4), obs, n_daisies=28, n_moles=14, n_shrubs=9, n_trees=7)


def _build_abbey_meadows(ref, rng):
    """Abbey Meadows (u=68..112, v=246..284): distinct riverside meadow with willow avenue, pond, goals, walks."""
    u0, u1, v0, v1 = 68.0, 113.0, 246.0, 285.0
    obs = _existing_obstacles(ref, u0, u1, v0, v1)
    gates = _find_fence_gates(ref, u0, u1, v0, v1)
    _place_gate_furniture(ref, gates, 'greens_notice_abbey', obs)

    fu, fv = 92.0, 263.9
    pond_uv = (101.5, 255.0)
    goal_a = (84.0, 277.5)
    goal_b = (97.5, 277.5)
    for xu, xv, rad in ((*pond_uv, 3.8), (*goal_a, 2.8), (*goal_b, 2.8), (fu, fv, 4.2)):
        obs.append((xu, xv, rad, 'reserved'))

    river_walk = smooth_uv([(70.5, 263.0), (76.0, 256.5), (82.0, 252.8), (92.0, 251.5), (103.0, 252.5), (108.0, 260.0), (106.0, 273.0), (96.0, 281.0), (91.3, 283.2)], step=1.8)
    cross_walk = smooth_uv([(70.5, 263.0), (83.0, 264.0), (fu - 2.6, fv)], step=1.6)
    north_walk = smooth_uv([(fu, fv + 2.6), (91.5, 274.0), (91.3, 283.2)], step=1.6)

    gm_f = GroundMesh(ref.terrain, fu, fv, fine=True)
    gm_c = GroundMesh(ref.terrain, fu, fv, fine=False)
    for gm in (gm_f, gm_c):
        _mown_stripes(gm, 90.0, 276.0, 14.0, 8.0, 0.0, 2.6)
        gm.disc_patch(fu, fv, 6.4, 6.4, 0.0, GRAVEL_PATH, lift_m=0.036, rings=2, segs=24,
                      rim_mat='sandstone', rim_w_m=0.2, rim_h_m=0.04)
        gm.path(river_walk, 1.1, GRAVEL_PATH, 'sandstone', 0.12, 0.04)
        gm.path(cross_walk, 1.0, TAR_PATH, 'kerb', 0.12, 0.04)
        gm.path(north_walk, 1.0, TAR_PATH, 'kerb', 0.12, 0.04)
        gm.worn_path([(82.0, 253.5), (86.0, 259.0), (90.0, 262.0)], 0.5, SOIL_WORN)
        gm.worn_path([(96.0, 266.0), (101.0, 270.0), (105.0, 272.0)], 0.48, SOIL_WORN)
        # Riverside lily pond
        gm.disc_patch(*pond_uv, 4.6, 3.3, 15.0, 'water', lift_m=0.034, rings=2, segs=20,
                      rim_mat='sandstone', rim_w_m=0.38, rim_h_m=0.14)
        # Bare earth by both meadow goal posts
        gm.disc_patch(goal_a[0] + 0.6, goal_a[1], 2.4, 1.7, 0.0, SOIL_WORN, lift_m=0.024, rings=2, segs=12)
        gm.disc_patch(goal_b[0] - 0.6, goal_b[1], 2.4, 1.7, 0.0, SOIL_WORN, lift_m=0.024, rings=2, segs=12)

    ref.register_ground('greens_ground_abbey', gm_f, gm_c, near_m=70, far_m=280)
    ref.place('greens_ground_abbey', fu, fv, yaw=0.0, fixed_y=gm_f.y0, far_m=280, category='park_ground')
    ref.terrain.paint_strip_surf(river_walk, 0.55, 2)
    ref.terrain.paint_disc_surf(*pond_uv, 4.2 * K, 3.0 * K, 15.0, 6)

    w1 = ref.walks.add_path(river_walk, kind=3, zone=1, half_w_m=1.0, label='Abbey Meadows riverside walk')
    w2 = ref.walks.add_path(cross_walk, kind=3, zone=1, half_w_m=0.95, label='Abbey Meadows west walk')
    w3 = ref.walks.add_path(north_walk, kind=3, zone=1, half_w_m=0.95, label='Abbey Meadows north walk')
    _dress_path(ref, river_walk, obs, bench_every=10.0, lamp_every=10.5, zone=1, way_id=w1, rng=rng)
    _dress_path(ref, north_walk, obs, bench_every=11.0, lamp_every=10.0, zone=1, way_id=w3, rng=rng)

    # Weeping willows along the riverbank & pond + reeds
    for wu, wv in ((85.5, 249.5), (95.5, 249.2), (104.5, 253.5), (75.5, 254.0)):
        if ref.terrain.clear_box(wu, wv, 0.9):
            ref.place('greens_willow_tree', wu, wv, yaw=rng.uniform(0, 360), scale=rng.uniform(0.95, 1.2), category='park_trees')
            obs.append((wu, wv, 2.2, 'willow'))
    for ang_deg in (30, 120, 210, 300):
        ar = math.radians(ang_deg)
        ref.place('greens_reed_clump', pond_uv[0] + math.cos(ar) * 4.3 * K, pond_uv[1] + math.sin(ar) * 3.1 * K,
                  yaw=ang_deg, category='park_pond')
    # Goal posts facing each other on the north meadow kickabout pitch
    ref.place('greens_goal_posts', *goal_a, yaw=yaw_facing(1, 0), category='park_goals')
    ref.place('greens_goal_posts', *goal_b, yaw=yaw_facing(-1, 0), category='park_goals')
    # Council flower beds near the fountain & boat-shed approach
    for i, (bu, bv, by) in enumerate(((87.5, 260.0, 25), (96.5, 268.0, -20), (77.0, 266.0, 0))):
        if _free_from(bu, bv, obs, 1.2):
            ref.place(f'greens_council_bed_{i % 2}', bu, bv, yaw=by, category='park_beds')
            obs.append((bu, bv, 1.4, 'bed'))
    _scatter_lawn_life(ref, rng, (u0 + 3, u1 - 3, v0 + 3, v1 - 3), obs, n_daisies=22, n_moles=10, n_shrubs=7, n_trees=5)


def _build_village_green(ref, rng, name, notice_key, ctr, paths, beds, lamps_extra, box_uv, zone=1):
    """Build Northfield Green, St Agnes Green, Alder Green, or Weir Park Green."""
    cu, cv = ctr
    obs = _existing_obstacles(ref, *box_uv)
    gm_f = GroundMesh(ref.terrain, cu, cv, fine=True)
    gm_c = GroundMesh(ref.terrain, cu, cv, fine=False)
    for gm in (gm_f, gm_c):
        _mown_stripes(gm, cu, cv, 10.0, 8.0, 12.0, 2.5)
        for p in paths:
            gm.path(p, 0.95, GRAVEL_PATH, 'sandstone', 0.12, 0.038)
        gm.disc_patch(cu, cv, 2.8, 2.8, 0.0, GRAVEL_PATH, lift_m=0.04, rings=2, segs=16,
                      rim_mat='sandstone', rim_w_m=0.16, rim_h_m=0.03)
        if len(paths) >= 2:
            gm.worn_path([paths[0][0], (cu + 2.0, cv - 1.5), paths[-1][-1]], 0.45, SOIL_WORN)
    ref.register_ground(f'greens_ground_{name}', gm_f, gm_c, near_m=55, far_m=220)
    ref.place(f'greens_ground_{name}', cu, cv, yaw=0.0, fixed_y=gm_f.y0, far_m=220, category='park_ground')

    for p in paths:
        ref.terrain.paint_strip_surf(p, 0.5, 2)
        wid = ref.walks.add_path(p, kind=3, zone=zone, half_w_m=0.85, label=f'{name} walk')
        _dress_path(ref, p, obs, bench_every=8.5, lamp_every=9.5, zone=zone, way_id=wid, rng=rng)
    # Noticeboard at entry
    entry = paths[0][0]
    nu, nv = entry[0] + 0.8, entry[1] + 0.8
    if ref.terrain.clear_box(nu, nv, 0.4):
        ref.place(notice_key, nu, nv, yaw=yaw_facing(entry[0] - cu, entry[1] - cv), category='park_notices')
    for i, (bu, bv, by) in enumerate(beds):
        if ref.terrain.clear_box(bu, bv, 0.8) and _free_from(bu, bv, obs, 1.0):
            ref.place('greens_council_bed_sm', bu, bv, yaw=by, category='park_beds')
            obs.append((bu, bv, 1.2, 'bed'))
    for lu, lv in lamps_extra:
        if ref.terrain.clear_box(lu, lv, 0.4):
            ref.place('greens_park_lamp', lu, lv, yaw=0, category='park_lamps')
            ref.add_lamp(lu, lv, h_m=3.15, reach_m=20.0, col=(1.0, 0.80, 0.46), power=1.1)
    _scatter_lawn_life(ref, rng, box_uv, obs, n_daisies=12, n_moles=5, n_shrubs=4, n_trees=3)


def _build_castle_mound(ref, rng):
    """Castle Mound (u=156..180, v=305..329): steep mound gravel spiral walk, benches, notice, lamps, shrubs."""
    cu, cv = 168.0, 317.0
    obs = _existing_obstacles(ref, 154.0, 182.0, 303.0, 331.0)
    # Winding hill-hugging path around the south/west/north slopes of Castle Mound (outside castle keep walls)
    spiral = smooth_uv([
        (158.0, 307.0), (156.5, 314.0), (158.5, 322.5), (165.0, 327.0),
        (174.0, 326.5), (179.0, 320.0), (178.0, 311.5), (171.0, 306.5), (162.5, 306.5),
    ], step=1.4, closed=True)
    approach_sw = smooth_uv([(155.5, 304.8), (156.8, 306.0), (158.0, 307.0)], step=1.2)
    gm_f = GroundMesh(ref.terrain, cu, cv, fine=True)
    gm_c = GroundMesh(ref.terrain, cu, cv, fine=False)
    for gm in (gm_f, gm_c):
        gm.path(spiral, 0.9, GRAVEL_PATH, 'sandstone', 0.12, 0.045, step=1.2)
        gm.path(approach_sw, 0.95, GRAVEL_PATH, 'sandstone', 0.12, 0.045, step=1.2)
        gm.worn_path([(171.0, 306.5), (168.5, 311.0), (165.0, 312.5)], 0.45, SOIL_WORN, step=1.2)
    ref.register_ground('greens_ground_castle', gm_f, gm_c, near_m=55, far_m=220)
    ref.place('greens_ground_castle', cu, cv, yaw=0.0, fixed_y=gm_f.y0, far_m=220, category='park_ground')
    ref.terrain.paint_strip_surf(spiral, 0.45, 2)
    w1 = ref.walks.add_path(spiral[:len(spiral) // 2 + 1], kind=3, zone=0, half_w_m=0.8, label='Castle Mound west slope walk')
    w2 = ref.walks.add_path(spiral[len(spiral) // 2:], kind=3, zone=0, half_w_m=0.8, label='Castle Mound east slope walk')
    _dress_path(ref, spiral, obs, bench_every=11.0, lamp_every=12.0, zone=0, way_id=w1, rng=rng)
    ref.place('greens_notice_castle', 157.5, 306.2, yaw=yaw_facing(-1, -1), category='park_notices')
    _scatter_lawn_life(ref, rng, (155.0, 181.0, 304.0, 330.0), obs, n_daisies=16, n_moles=6, n_shrubs=6, n_trees=2)


def apply(ref):
    rng = Random(199701)
    _register_park_models(ref)
    _build_queens_park(ref, rng)
    _build_abbey_meadows(ref, rng)

    # Northfield Green (keep clear of plot_* allotment at 211..217, 412..416)
    _build_village_green(
        ref, rng, 'northfield', 'greens_notice_northfield', (206.0, 412.5),
        [smooth_uv([(202.0, 405.5), (206.0, 412.5), (208.0, 422.5)], 1.6),
         smooth_uv([(201.5, 415.0), (206.0, 412.5), (210.5, 410.5)], 1.6)],
        [(204.2, 409.5, 20), (208.5, 417.5, -15)],
        [(205.5, 418.0)], (200.5, 211.0, 404.0, 425.0), zone=1,
    )
    # St Agnes Green (98..114, 160..182)
    _build_village_green(
        ref, rng, 'stagnes', 'greens_notice_stagnes', (106.0, 170.0),
        [smooth_uv([(100.5, 162.5), (106.0, 170.0), (112.0, 179.0)], 1.6),
         smooth_uv([(100.0, 174.0), (106.0, 170.0), (112.0, 165.0)], 1.6)],
        [(103.5, 167.5, 15), (108.5, 174.0, -25)],
        [(105.5, 175.0)], (99.0, 113.5, 161.0, 181.0), zone=1,
    )
    # Alder Green (92..112, 384..402)
    _build_village_green(
        ref, rng, 'alder', 'greens_notice_alder', (101.5, 392.5),
        [smooth_uv([(94.0, 387.5), (101.5, 392.5), (109.5, 396.0)], 1.6),
         smooth_uv([(96.5, 399.0), (101.5, 392.5), (106.0, 386.5)], 1.6)],
        [(98.5, 390.5, 10), (104.5, 395.0, -20)],
        [(101.0, 396.5)], (93.0, 111.0, 385.0, 401.0), zone=1,
    )
    # Weir Park Green (42..53, 125..142 — green beside Weir Park roundabout & stadium)
    _build_village_green(
        ref, rng, 'weir', 'greens_notice_weir', (47.5, 134.0),
        [smooth_uv([(43.0, 126.5), (47.5, 134.0), (52.0, 141.0)], 1.6),
         smooth_uv([(42.5, 138.0), (47.5, 134.0), (52.5, 130.0)], 1.6)],
        [(45.5, 131.0, 20), (49.5, 137.0, -15)],
        [(47.5, 138.5)], (41.5, 53.5, 125.0, 142.0), zone=11,
    )
    if ref.terrain.is_grass(48.5, 130.5):
        ref.place('greens_goal_posts', 48.5, 130.5, yaw=yaw_facing(-1, 0), category='park_goals')

    _build_castle_mound(ref, rng)
