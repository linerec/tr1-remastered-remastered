"""Area 4: Kingsmere Docks, Container Berth, South Quay, Night Star Ferry Terminal, The Port,
Harbour Mouth Quay, and Outer Breakwater / Mole.

Mends:
- Finding #6: Rebuilds broken container-ship mooring ropes (`warps_0`) in-place so all four
  heavy hawsers attach cleanly to the container ship's tapered hull fairleads and sag down to
  real Long Dock bollards (zero sky-pointing ropes); grounds all `straddle` carriers flush.
- Finding #18: Replaces decorative white seaside railings along Long Dock heavy container berth
  with industrial concrete wheel-guard coping (`greens_quay_coping_bar`) painted yellow/black.
- Finding #8, #14, #27, #37, #38, #49: Dresses Long Dock, South Quay, Ferry Terminal approach,
  The Port apron, and Lock with flush rails in concrete, painted marshalling bays & stencilled
  bay numbers (`BAY 1..6`, `CHECK IN`, `H.M. CUSTOMS`), dark oil stains, rain puddle hollows,
  stacked timber & shipping pallets in rows, road weighbridge, brick gatehouse + lifting barrier
  arm, palisade security fences + dock signs, rope coils beside bollards, and 20 m sodium
  floodlight towers (`LAMP`).
- Finding #13 & FROM_OTHERS (`ground | 37`, `objects | 7`, `things | 122`): Dresses barren 60 m
  Harbour Mouth quay (`316..354, 234..243`) and curved Outer Breakwater / Mole (`PLAT #121..#140`,
  `351..406, 151..181`) with safety lines, bollards + rope coils, quayside lamps (`LAMP`),
  benches, bins, harbour signage, and working quayside stacks.
"""
import math
from random import Random

import numpy as np

import greens_kit as gk
from greens_ground import GroundMesh, K, M, S, yaw_along, yaw_facing
from greens_mesh import Kit, rgb


def _register_dock_models(ref):
    ref.register('greens_dock_gatehouse', gk.dock_gatehouse, near_m=55, far_m=240,
                 body_spec=('box', 'stone', -1.85, 0, -1.45, 1.85, 3.0, 1.45))
    ref.register('greens_barrier_arm', gk.barrier_arm, near_m=45, far_m=180,
                 body_spec=('box', 'steel', -0.25, 0, -0.25, 0.25, 1.05, 0.25))
    ref.register('greens_weighbridge', gk.weighbridge, near_m=60, far_m=260,
                 body_spec=('box', 'stone', -1.65, 0, 2.15, 1.65, 2.75, 4.65))
    ref.register('greens_lamp_tower', gk.lamp_tower, near_m=80, far_m=420,
                 body_spec=('box', 'steel', -0.9, 0, -0.9, 0.9, 4.5, 0.9))
    ref.register('greens_timber_stack', gk.timber_stack, near_m=50, far_m=220,
                 body_spec=('box', 'wood', -3.1, 0, -1.2, 3.1, 2.0, 1.25))
    ref.register('greens_pallet_stack', gk.pallet_stack, near_m=38, far_m=150,
                 body_spec=('box', 'wood', -0.62, 0, -0.52, 0.62, 1.2, 0.52))
    ref.register('greens_rope_coil', gk.rope_coil, near_m=28, far_m=95, body_spec=None)
    ref.register('greens_dock_fence', gk.dock_fence, near_m=50, far_m=220,
                 body_spec=('box', 'steel', 0.0, 0, -0.08, 3.0, 2.55, 0.08))
    ref.register('greens_dock_sign', gk.dock_sign, near_m=48, far_m=190,
                 body_spec=('box', 'steel', -0.95, 0, -0.08, 0.95, 2.45, 0.08))
    ref.register('greens_ferry_sign', gk.dock_sign, near_m=48, far_m=190,
                 body_spec=('box', 'steel', -0.95, 0, -0.08, 0.95, 2.45, 0.08),
                 text=('NIGHT STAR FERRIES', 'VEHICLE CHECK-IN', 'H.M. CUSTOMS BEYOND'))
    ref.register('greens_harbour_sign', gk.dock_sign, near_m=48, far_m=190,
                 body_spec=('box', 'steel', -0.95, 0, -0.08, 0.95, 2.45, 0.08),
                 text=('KINGSMERE HARBOUR', 'OUTER MOLE & QUAY', 'DANGER DEEP WATER'))
    ref.register('greens_quay_coping_bar', gk.quay_coping_bar, near_m=50, far_m=210,
                 body_spec=('box', 'stone', 0.0, 0, -0.24, 4.0, 0.32, 0.24), l=4.0)


def _fix_warps_and_straddles(ref):
    """Fix container_ship mooring ropes (`warps_0`) to attach to tapered hull fairleads & real quay bollards."""
    cs_mi = ref.existing_prop('container_ship')
    bq_mi = ref.existing_prop('bollard_quay')
    if cs_mi is not None and bq_mi is not None:
        cs_rows = ref.th[ref.th['mesh'] == cs_mi]
        bq_rows = ref.th[ref.th['mesh'] == bq_mi]
        if len(cs_rows) and len(bq_rows):
            ship = cs_rows[0]
            su, sy, sv = float(ship['p'][0] / S), float(ship['p'][1] / M), float(ship['p'][2] / S)
            ang = float(ship['yaw']) * math.tau / 65536.0
            ca, sa = math.cos(ang), math.sin(ang)

            # Transform all Long Dock bollards into container_ship local coordinates (metres)
            # Forward shader transform: dx = ca*lx + sa*lz, dz = sa*lx - ca*lz
            # Inverse: lx = ca*dx + sa*dz, lz = sa*dx - ca*dz
            local_bq = []
            for b in bq_rows:
                bu, by, bv = float(b['p'][0] / S), float(b['p'][1] / M), float(b['p'][2] / S)
                dx, dz = (bu - su) / K, (bv - sv) / K
                lx = ca * dx + sa * dz
                lz = sa * dx - ca * dz
                if -105.0 <= lx <= 105.0 and -22.0 <= lz <= -10.0:
                    local_bq.append((lx, by - sy + 0.44, lz))

            # Fairlead points snapped strictly ONTO container_ship's actual tapered bow/stern hull gunwales!
            # Verified from container_ship vertex slices:
            #   x=71.5 -> hull z=-8.25, x=64.5 -> hull z=-10.10, x=-63.5 -> hull z=-12.55, x=-70.5 -> hull z=-12.25
            fairleads = [
                ((71.5, 11.1, -8.25), 88.0),    # bow head line -> forward bollard
                ((64.5, 10.9, -10.08), 51.0),   # bow spring line -> mid-forward bollard
                ((-63.5, 10.7, -12.48), -50.0), # stern spring line -> mid-aft bollard
                ((-70.5, 10.9, -12.18), -86.0), # stern line -> aft bollard
            ]
            lines = []
            for a, target_bx in fairleads:
                if local_bq:
                    b = min(local_bq, key=lambda q: abs(q[0] - target_bx))
                else:
                    b = (target_bx, 6.34, -14.7)
                lines.append((a, b))

            def build_warps(k):
                for a, b in lines:
                    pa, pb = np.array(a, float), np.array(b, float)
                    t = np.linspace(0.0, 1.0, 11 if k.fine else 5)[:, None]
                    dist = float(np.linalg.norm(pb - pa))
                    sag = min(1.35, 0.045 * dist + 0.20)
                    pts = pa + (pb - pa) * t - np.array([0.0, sag, 0.0]) * 4.0 * t * (1.0 - t)
                    k.tube(pts, 0.065, ('cloth', rgb(186, 170, 132)), 6 if k.fine else 3, cap=False)

            kf, kc = Kit(True, seed=77), Kit(False, seed=77)
            build_warps(kf)
            build_warps(kc)
            ref.replace_existing_mesh('warps_0', kf, kc, near_m=90.0, far_m=420.0)
            ref.counts['warps_fixed'] += len(lines)

    # Ground all straddle carriers flush onto terrain (mesh bottom is +0.016 m)
    st_mi = ref.existing_prop('straddle')
    if st_mi is not None:
        idx = np.where(ref.th['mesh'] == st_mi)[0]
        for i in idx:
            u, v = float(ref.th[i]['p'][0] / S), float(ref.th[i]['p'][2] / S)
            ref.th[i]['p'][1] = ref.terrain.y(u, v, drop=False) - 0.016 * M
            ref.counts['straddles_grounded'] += 1


def _replace_long_dock_railings(ref):
    """Hide flimsy white seaside railings on Long Dock container berth and replace with heavy wheel-guard coping."""
    rail_mi = ref.existing_prop('railing')
    if rail_mi is not None:
        idx = np.where(ref.th['mesh'] == rail_mi)[0]
        for i in idx:
            u, v = float(ref.th[i]['p'][0] / S), float(ref.th[i]['p'][2] / S)
            if 371.5 <= u <= 448.5 and 329.5 <= v <= 344.0:
                ref.th[i]['far'] = 0.0
                ref.counts['dock_railings_removed'] += 1

    # Place heavy concrete/yellow-black wheel-guard coping along Long Dock container berth edge
    p0 = np.array([373.2, 330.9], float)
    p1 = np.array([446.5, 342.5], float)
    d = p1 - p0
    L = float(np.hypot(*d))
    uvec = d / L
    yaw = yaw_along(uvec[0], uvec[1])
    bq_mi = ref.existing_prop('bollard_quay')
    bq_uv = np.array([[r['p'][0] / S, r['p'][2] / S] for r in ref.th[ref.th['mesh'] == bq_mi]]) if bq_mi is not None else np.zeros((0, 2))

    step = 4.2 * K  # 4.2 m spacing for 4.0 m coping bar
    s = 0.0
    while s + 4.0 * K <= L:
        pt = p0 + uvec * s
        mid = p0 + uvec * (s + 2.0 * K)
        # Skip segment if a bollard sits directly on top of it
        if not (len(bq_uv) and (np.hypot(bq_uv[:, 0] - mid[0], bq_uv[:, 1] - mid[1]) < 0.85).any()):
            ref.place('greens_quay_coping_bar', pt[0], pt[1], yaw=yaw, fixed_y=0.0,
                      category='dock_coping')
        s += step


def _dress_long_and_south_quays(ref, rng):
    """Long Dock container yard, South Quay, Ferry Terminal approach, and Lock quay aprons."""
    # Quay heading angle (~9.0 deg E-by-NE)
    deg = 9.0
    ca, sa = math.cos(math.radians(deg)), math.sin(math.radians(deg))
    nrm = (-sa, ca)  # landward north-north-west normal

    # 1. Long Dock & South Quay GroundMesh (anchored at 410, 326)
    gm_f = GroundMesh(ref.terrain, 410.0, 326.0, fine=True)
    gm_c = GroundMesh(ref.terrain, 410.0, 326.0, fine=False)
    for gm in (gm_f, gm_c):
        # Long Dock quay edge hazard strip + embedded rail tracks + painted marshalling bays (u=378..444, v=334..346)
        p_a = (374.0, 331.4)
        p_b = (446.0, 342.8)
        gm.line_mark(p_a, p_b, half_w_m=0.14, mat=('gloss', rgb(236, 192, 30)), lift_m=0.04, drop=False)
        for off_b in (1.4, 2.2, 8.8, 9.6):
            gm.line_mark((p_a[0] + nrm[0] * off_b, p_a[1] + nrm[1] * off_b),
                         (p_b[0] + nrm[0] * off_b, p_b[1] + nrm[1] * off_b),
                         half_w_m=0.09, mat=('steel', rgb(72, 74, 78)), lift_m=0.036, drop=False)
        # Marshalling bays & stencilled BAY 1..4 on Long Dock apron
        for bi, frac in enumerate((0.15, 0.38, 0.62, 0.84)):
            bu = 376.0 + frac * 68.0 + nrm[0] * 5.5
            bv = 331.7 + frac * 10.8 + nrm[1] * 5.5
            gm.rect_patch(bu, bv, 6.2, 2.3, deg, ('asphalt_old', rgb(98, 98, 96)), lift_m=0.025, grid_m=6.0,
                          border_mat='paintline', border_w_m=0.14, border_h_m=0.015, drop=False)
            gm.stencil(f'BAY {bi + 1}', bu, bv, deg, high_m=1.15, mat='paintline', lift_m=0.048, drop=False)
        # South Quay (v=308..318): crane rails, bays, oil patches, puddle hollows
        sq_a, sq_b = (376.0, 311.5), (442.0, 321.9)
        gm.line_mark(sq_a, sq_b, half_w_m=0.14, mat=('gloss', rgb(236, 192, 30)), lift_m=0.04, drop=False)
        for off_b in (-1.2, -2.0, -4.6, -5.4):
            gm.line_mark((sq_a[0] + nrm[0] * off_b, sq_a[1] + nrm[1] * off_b),
                         (sq_b[0] + nrm[0] * off_b, sq_b[1] + nrm[1] * off_b),
                         half_w_m=0.09, mat=('steel', rgb(72, 74, 78)), lift_m=0.036, drop=False)
        # Oil stains & puddle hollows on working concrete aprons
        for ou, ov, rx, rz, kind in (
            (385.0, 338.5, 2.2, 1.3, 'oil'), (406.0, 342.0, 2.8, 1.5, 'oil'), (426.0, 344.8, 2.0, 1.2, 'oil'),
            (395.0, 340.2, 3.0, 1.8, 'puddle'), (434.0, 345.5, 2.6, 1.5, 'puddle'),
            (388.0, 311.0, 2.4, 1.4, 'oil'), (418.0, 315.5, 2.6, 1.5, 'puddle'), (432.0, 317.8, 2.0, 1.2, 'oil'),
        ):
            mat = ('soot', rgb(54, 54, 52)) if kind == 'oil' else ('asphalt_old', rgb(72, 76, 80))
            gm.disc_patch(ou, ov, rx, rz, rng.uniform(0, 180), mat, lift_m=0.032, rings=2, segs=12, drop=False)
    ref.register_ground('greens_dock_aprons', gm_f, gm_c, near_m=90, far_m=300)
    ref.place('greens_dock_aprons', 410.0, 326.0, yaw=0.0, fixed_y=gm_f.y0, far_m=300, category='dock_markings')

    # 2. Night Star Ferry Terminal approach apron (u=360..418, v=290..303 — covers paint | 40 at 363.5 299.2)
    fg_f = GroundMesh(ref.terrain, 388.0, 296.0, fine=True)
    fg_c = GroundMesh(ref.terrain, 388.0, 296.0, fine=False)
    for gm in (fg_f, fg_c):
        # 4 painted ferry vehicle check-in lanes & stencils extending back to western ferry apron
        for li in range(5):
            off = -3.0 + li * 1.45
            a = (361.0 + nrm[0] * off, 294.5 + nrm[1] * off)
            b = (412.0 + nrm[0] * off, 298.7 + nrm[1] * off)
            gm.line_mark(a, b, half_w_m=0.09, mat='paintline', lift_m=0.042, drop=False)
        gm.rect_patch(365.0, 298.5, 5.5, 2.4, deg, 'asphalt_old', lift_m=0.025, grid_m=5.0,
                      border_mat='paintline', border_w_m=0.12, border_h_m=0.014, drop=False)
        gm.stencil('FERRY', 365.0, 298.5, deg, high_m=1.15, mat='paintline', lift_m=0.048, drop=False)
        gm.stencil('CHECK IN', 385.0, 295.0, deg, high_m=1.25, mat='paintline', lift_m=0.050, drop=False)
        gm.stencil('LANE 1', 399.0, 294.2, deg, high_m=0.95, mat=('gloss', rgb(246, 206, 36)), lift_m=0.050, drop=False)
        gm.stencil('LANE 2', 399.0, 297.2, deg, high_m=0.95, mat=('gloss', rgb(246, 206, 36)), lift_m=0.050, drop=False)
        for ou, ov in ((363.5, 299.2), (380.0, 296.5), (404.0, 299.2), (392.0, 293.5)):
            gm.disc_patch(ou, ov, 2.0, 1.2, 15.0, 'asphalt_old', lift_m=0.032, rings=2, segs=12, drop=False)
        gm.disc_patch(408.0, 296.5, 2.8, 1.7, 10.0, 'asphalt_old', lift_m=0.030, rings=2, segs=12, drop=False)
    ref.register_ground('greens_ferry_apron', fg_f, fg_c, near_m=90, far_m=280)
    ref.place('greens_ferry_apron', 388.0, 296.0, yaw=0.0, fixed_y=fg_f.y0, far_m=280, category='dock_markings')

    # Ferry approach gatehouse, barrier arm, palisade security fence, sign, pallets & floodlight tower
    if ref.terrain.clear_box(373.5, 297.5, 1.2):
        ref.place('greens_dock_gatehouse', 373.5, 297.5, yaw=yaw_facing(-ca, -sa), drop=False, category='dock_buildings')
        ref.place('greens_barrier_arm', 374.5, 294.5, yaw=yaw_along(nrm[0], nrm[1]), drop=False, category='dock_buildings')
    if ref.terrain.clear_box(372.5, 292.0, 0.45):
        ref.place('greens_ferry_sign', 372.5, 292.0, yaw=yaw_facing(-ca, -sa), drop=False, category='dock_signs')
    for fi in range(6):
        fu = 374.0 + fi * (3.0 * K) * ca
        fv = 301.2 + fi * (3.0 * K) * sa
        if ref.terrain.clear_box(fu, fv, 0.45):
            ref.place('greens_dock_fence', fu, fv, yaw=deg, drop=False, category='dock_fences')

    # Timber & pallet rows on South Quay and Long Dock working yards
    for tu, tv, ty in (
        (381.0, 307.5, deg), (392.0, 309.2, deg), (404.0, 311.1, deg), (424.0, 314.2, deg),
        (378.5, 344.5, deg), (391.0, 346.5, deg), (438.0, 353.5, deg),
    ):
        if ref.terrain.clear_box(tu, tv, 1.4):
            ref.place('greens_timber_stack', tu, tv, yaw=ty, drop=False, category='dock_cargo')
    for pu, pv in (
        (386.5, 308.4), (388.2, 308.7), (410.5, 312.1), (412.2, 312.4),
        (379.0, 299.5), (381.0, 299.8), (434.0, 348.5), (435.8, 348.8),
        (456.0, 326.0), (457.5, 326.5),
    ):
        if ref.terrain.clear_box(pu, pv, 0.65):
            ref.place('greens_pallet_stack', pu, pv, yaw=deg + rng.uniform(-12, 12), drop=False, category='dock_cargo')

    # 20 m sodium dock floodlight towers (Long Dock, South Quay, Ferry Terminal, Lock)
    for lu, lv, ly in (
        (382.0, 343.5, deg + 180), (416.0, 349.0, deg + 180), (446.0, 352.5, deg + 180),
        (396.0, 304.5, deg), (430.0, 309.5, deg),
        (390.0, 301.0, deg + 180), (457.0, 336.0, 270.0),
    ):
        if ref.terrain.clear_box(lu, lv, 1.0):
            ref.place('greens_lamp_tower', lu, lv, yaw=ly, drop=False, category='dock_towers')
            ref.add_lamp(lu, lv, h_m=20.0, reach_m=62.0, col=(1.0, 0.72, 0.30), power=2.2, drop=False)

    # Lock safety sign
    if ref.terrain.clear_box(454.5, 324.0, 0.8):
        ref.place('greens_dock_sign', 454.5, 324.0, yaw=yaw_facing(-1, 0), drop=False, category='dock_signs')


def _dress_port_apron(ref, rng):
    """The Port (u=434..486, v=386..464): weighbridge, gatehouse + barrier, security fence, bays, stacks, floodlights."""
    # Painted bays, oil stains & puddles on Port apron (440..482, 388..458)
    pm_f = GroundMesh(ref.terrain, 458.0, 424.0, fine=True)
    pm_c = GroundMesh(ref.terrain, 458.0, 424.0, fine=False)
    for gm in (pm_f, pm_c):
        for bi, (bu, bv, bdeg) in enumerate(((446.0, 438.0, 0.0), (476.0, 422.0, 90.0), (476.0, 438.0, 90.0))):
            gm.rect_patch(bu, bv, 6.5, 2.5, bdeg, ('asphalt_old', rgb(96, 96, 94)), lift_m=0.032, grid_m=6.0,
                          border_mat='paintline', border_w_m=0.14, border_h_m=0.015, drop=False)
            gm.stencil(f'BAY {bi + 5}', bu, bv, bdeg, high_m=1.1, mat='paintline', lift_m=0.052, drop=False)
        for ou, ov, kind in (
            (456.0, 437.0, 'oil'), (459.5, 439.5, 'puddle'), (448.0, 412.0, 'oil'),
            (474.0, 434.0, 'puddle'), (461.0, 452.0, 'oil'), (446.0, 390.0, 'puddle'),
        ):
            mat = ('soot', rgb(54, 54, 52)) if kind == 'oil' else ('asphalt_old', rgb(72, 76, 80))
            gm.disc_patch(ou, ov, 2.5, 1.5, rng.uniform(0, 180), mat, lift_m=0.036, rings=2, segs=12, drop=False)
    ref.register_ground('greens_port_apron', pm_f, pm_c, near_m=90, far_m=280)
    ref.place('greens_port_apron', 458.0, 424.0, yaw=0.0, fixed_y=pm_f.y0, far_m=280, category='dock_markings')

    # Road weighbridge on clear Port yard (447.0, 412.0)
    if ref.terrain.clear_box(447.0, 412.0, 2.2):
        ref.place('greens_weighbridge', 447.0, 412.0, yaw=90.0, drop=False, category='dock_buildings')
    # Port gatehouse + lifting barrier + dock sign at (438.0, 438.0) facing West toward Ringway roundabout
    if ref.terrain.clear_box(438.5, 438.0, 1.5):
        ref.place('greens_dock_gatehouse', 438.5, 438.0, yaw=yaw_facing(-1, 0), drop=False, category='dock_buildings')
        ref.place('greens_barrier_arm', 439.5, 435.5, yaw=270.0, drop=False, category='dock_buildings')
    if ref.terrain.clear_box(436.0, 439.5, 0.45):
        ref.place('greens_dock_sign', 436.0, 439.5, yaw=yaw_facing(-1, 0), drop=False, category='dock_signs')

    # Palisade security fence along Port north/east perimeter
    for fi in range(8):
        fu = 440.0 + fi * (3.0 * K)
        if ref.terrain.clear_box(fu, 386.5, 0.45):
            ref.place('greens_dock_fence', fu, 386.5, yaw=0.0, drop=False, category='dock_fences')
    for fi in range(10):
        fv = 408.0 + fi * (3.0 * K)
        if ref.terrain.clear_box(483.5, fv, 0.45):
            ref.place('greens_dock_fence', 483.5, fv, yaw=90.0, drop=False, category='dock_fences')

    # Timber & pallet rows + 20 m floodlight towers in The Port
    for tu, tv, ty in ((477.0, 412.0, 90.0), (477.0, 446.0, 90.0), (446.0, 390.0, 0.0), (461.0, 456.0, 0.0)):
        if ref.terrain.clear_box(tu, tv, 1.5):
            ref.place('greens_timber_stack', tu, tv, yaw=ty, drop=False, category='dock_cargo')
    for pu, pv in ((474.0, 416.0), (474.0, 418.0), (474.0, 443.0), (443.0, 439.5), (459.0, 449.5)):
        if ref.terrain.clear_box(pu, pv, 0.7):
            ref.place('greens_pallet_stack', pu, pv, yaw=rng.uniform(0, 360), drop=False, category='dock_cargo')
    for lu, lv, ly in ((444.0, 422.0, 0.0), (475.0, 430.0, 180.0), (460.0, 458.0, 270.0)):
        if ref.terrain.clear_box(lu, lv, 1.0):
            ref.place('greens_lamp_tower', lu, lv, yaw=ly, drop=False, category='dock_towers')
            ref.add_lamp(lu, lv, h_m=20.0, reach_m=62.0, col=(1.0, 0.72, 0.30), power=2.2, drop=False)


def _dress_harbour_mouth_and_breakwater(ref, rng):
    """Harbour Mouth bare 60 m quay (316..354, 234..243) & Outer Breakwater / Mole (PLAT #121..#140)."""
    # 1. Harbour Mouth quay & eastern approach (FROM_OTHERS ground | 37 at 323.71 236 & objects | 7 at 351.37 240.30)
    hm_f = GroundMesh(ref.terrain, 335.0, 238.0, fine=True)
    hm_c = GroundMesh(ref.terrain, 335.0, 238.0, fine=False)
    for gm in (hm_f, hm_c):
        # Continuous yellow harbour-edge safety band along quay edge (317, 234.5) -> (353, 239.2)
        gm.line_mark((317.5, 234.6), (353.0, 239.4), half_w_m=0.14, mat=('gloss', rgb(236, 192, 30)), lift_m=0.040, drop=False)
        # Mooring zone bays & weathered patches along bare 60 m quay apron
        for bu, bv in ((324.0, 237.2), (336.0, 238.8), (348.5, 240.4)):
            gm.rect_patch(bu, bv, 4.5, 1.8, 7.5, 'concrete', lift_m=0.025, grid_m=4.5,
                          border_mat='paintline', border_w_m=0.10, border_h_m=0.014, drop=False)
        for ou, ov, kind in ((321.0, 236.2, 'oil'), (331.0, 237.5, 'puddle'), (343.0, 239.6, 'oil'), (350.5, 240.0, 'puddle')):
            mat = 'asphalt_old' if kind == 'oil' else 'asphalt'
            gm.disc_patch(ou, ov, 1.5, 0.9, rng.uniform(0, 180), mat, lift_m=0.028, rings=2, segs=12, drop=False)
    ref.register_ground('greens_hmouth_apron', hm_f, hm_c, near_m=80, far_m=240)
    ref.place('greens_hmouth_apron', 335.0, 238.0, yaw=0.0, fixed_y=hm_f.y0, far_m=240, category='hmouth_markings')

    # Quayside lamps (real warm LAMP!), bollards + rope coils, timber benches facing harbour, bins, working cargo stacks
    for idx, (qu, qv) in enumerate(((318.5, 236.5), (326.5, 237.6), (334.5, 238.7), (342.5, 239.8), (350.0, 240.8))):
        if ref.terrain.clear_box(qu, qv, 0.6):
            ref.place('lamp_quay', qu, qv, yaw=0.0, drop=False, category='hmouth_lamps')
            ref.add_lamp(qu, qv, h_m=4.6, reach_m=24.0, col=(1.0, 0.78, 0.42), power=1.35, drop=False)
        # Bollard & flaked rope coil along quay edge
        bu, bv = qu + 1.5, qv - 2.1
        if ref.terrain.clear_box(bu, bv, 0.5):
            ref.place('bollard_quay', bu, bv, yaw=0.0, drop=False, category='hmouth_furniture')
            ref.place('greens_rope_coil', bu + 0.55, bv + 0.25, yaw=rng.uniform(0, 360), drop=False, category='dock_ropes')
        # Bench facing harbour water (-v) & litter bin
        if idx in (0, 1, 2):
            bnu, bnv = qu + 3.5, qv + 0.6
            if ref.terrain.clear_box(bnu, bnv, 0.7):
                ref.place('bench', bnu, bnv, yaw=yaw_facing(0.13, -0.99), drop=False, category='hmouth_furniture')
                ref.place('bin_street', bnu + 1.1, bnv + 0.15, yaw=0, tint=rgb(28, 46, 38), drop=False, category='hmouth_furniture')
    # Working harbour timber/pallets & sign at eastern approach (346..353, 240 — objects | 7)
    if ref.terrain.clear_box(346.5, 241.0, 1.3):
        ref.place('greens_timber_stack', 346.5, 241.0, yaw=8.0, drop=False, category='hmouth_cargo')
    for pu, pv in ((351.8, 241.5), (353.0, 241.7), (320.5, 238.0)):
        if ref.terrain.clear_box(pu, pv, 0.6):
            ref.place('greens_pallet_stack', pu, pv, yaw=rng.uniform(0, 360), drop=False, category='hmouth_cargo')
    if ref.terrain.clear_box(322.5, 238.2, 0.7):
        ref.place('greens_harbour_sign', 322.5, 238.2, yaw=yaw_facing(0.15, -0.98), drop=False, category='hmouth_furniture')

    # 2. Outer Breakwater / Mole (PLAT #121..#140 curve at fixed_y = 0.0 — FROM_OTHERS things | 122 at 396 175)
    mole_pts = np.array([
        [352.0, 151.4], [358.1, 151.3], [365.0, 152.0], [371.0, 153.5],
        [377.1, 155.7], [383.1, 158.7], [388.9, 162.5], [394.4, 167.0],
        [399.4, 172.1], [403.8, 177.7], [406.0, 180.5],
    ], float)
    mw_f = GroundMesh(ref.terrain, 382.0, 164.0, fine=True)
    mw_c = GroundMesh(ref.terrain, 382.0, 164.0, fine=False)
    mw_f.y0 = 0.0
    mw_c.y0 = 0.0
    for gm in (mw_f, mw_c):
        for i in range(len(mole_pts) - 1):
            a, b = mole_pts[i], mole_pts[i + 1]
            d = b - a
            dl = max(float(np.hypot(*d)), 1e-6)
            n = np.array([-d[1] / dl, d[0] / dl])  # north-west harbour side
            # Yellow edge safety lines along both inner & outer concrete deck edges (offset +-1.4 blocks = +-3.3 m)
            for sgn in (-1.0, 1.0):
                gm.line_mark(a + n * (1.35 * sgn), b + n * (1.35 * sgn), half_w_m=0.11,
                             mat=('gloss', rgb(236, 192, 30)), lift_m=0.045, drop=False, fixed_y=0.0)
            # Weathered tar patches & rainwater puddles along the mole walkway
            mid = (a + b) * 0.5
            if i % 2 == 0:
                gm.disc_patch(mid[0], mid[1], 1.6, 1.0, math.degrees(math.atan2(d[1], d[0])),
                              ('asphalt_old', rgb(92, 92, 90)), lift_m=0.032, rings=1, segs=10, drop=False, fixed_y=0.0)
    ref.register_ground('greens_mole_deck', mw_f, mw_c, near_m=80, far_m=280)
    ref.place('greens_mole_deck', 382.0, 164.0, yaw=0.0, fixed_y=0.0, far_m=280, category='breakwater_markings')

    # Furniture along the Outer Breakwater / Mole deck (all at fixed_y = 0.0!)
    for i in range(len(mole_pts) - 1):
        a, b = mole_pts[i], mole_pts[i + 1]
        d = b - a
        dl = max(float(np.hypot(*d)), 1e-6)
        n = np.array([-d[1] / dl, d[0] / dl])  # harbour side (NW)
        mid = (a + b) * 0.5
        # Bollard + flaked rope coil along harbour-facing inner edge
        bu, bv = mid[0] + n[0] * 1.25, mid[1] + n[1] * 1.25
        ref.place('bollard_quay', bu, bv, yaw=0.0, fixed_y=0.0, category='breakwater_furniture')
        ref.place('greens_rope_coil', bu - n[0] * 0.45, bv - n[1] * 0.45, yaw=rng.uniform(0, 360),
                  fixed_y=0.0, category='dock_ropes')
        # Benches & bins facing the harbour mouth cleanly beside the inner foot of the stone sea-wall parapet
        if i in (1, 4, 7, 9):
            snu, snv = mid[0] - n[0] * 0.42, mid[1] - n[1] * 0.42
            ref.place('bench', snu, snv, yaw=yaw_facing(n[0], n[1]), fixed_y=0.0, category='breakwater_furniture')
            ref.place('bin_street', snu + d[0] / dl * 1.15, snv + d[1] / dl * 1.15, yaw=0.0, fixed_y=0.0,
                      tint=rgb(28, 46, 38), category='breakwater_furniture')
        # Additional quayside lamps cleanly inside the walkway (free of parapet wall)
        if i in (1, 3, 6, 9):
            lu, lv = mid[0] - n[0] * 0.45, mid[1] - n[1] * 0.45
            ref.place('lamp_quay', lu, lv, yaw=0.0, fixed_y=0.0, category='breakwater_lamps')
            ref.add_lamp(lu, lv, h_m=4.6, reach_m=24.0, col=(1.0, 0.78, 0.42), power=1.3, drop=False)
    # Harbour warning sign at mole entrance & near outer head (396, 175)
    ref.place('greens_harbour_sign', 355.5, 150.4, yaw=yaw_facing(-1, 0), fixed_y=0.0, category='breakwater_furniture')
    ref.place('greens_harbour_sign', 402.5, 175.5, yaw=yaw_facing(-0.7, -0.7), fixed_y=0.0, category='breakwater_furniture')


def _add_rope_coils_by_existing_bollards(ref, rng):
    """Place flaked mooring rope coils beside existing bollard_quay props across all working quays."""
    bq_mi = ref.existing_prop('bollard_quay')
    if bq_mi is None:
        return
    for idx, b in enumerate(ref.th[ref.th['mesh'] == bq_mi]):
        u, y, v = float(b['p'][0] / S), float(b['p'][1] / M), float(b['p'][2] / S)
        if u < 305.0 or idx % 3 == 2:
            continue
        # Try 4 compass offsets at 0.55 blocks (~1.3 m) to find dry paving/deck
        for ox, ov in ((0.0, 0.55), (0.0, -0.55), (0.55, 0.0), (-0.55, 0.0)):
            ru, rv = u + ox, v + ov
            if not ref.terrain.is_water(ru, rv) and not ref.terrain.is_built(ru, rv):
                ref.place('greens_rope_coil', ru, rv, yaw=rng.uniform(0, 360), fixed_y=y * M, category='dock_ropes')
                break


def apply(ref):
    rng = Random(199704)
    _register_dock_models(ref)
    _fix_warps_and_straddles(ref)
    _replace_long_dock_railings(ref)
    _dress_long_and_south_quays(ref, rng)
    _dress_port_apron(ref, rng)
    _dress_harbour_mouth_and_breakwater(ref, rng)
    _add_rope_coils_by_existing_bollards(ref, rng)
