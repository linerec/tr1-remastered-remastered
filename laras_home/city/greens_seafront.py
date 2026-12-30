"""Area 6: Kingsmere Sea Front Promenade & Beach Gaps (v=10..145).

Mends Findings #11, #28, #39, #40, #41, #50:
- 4 Victorian glazed seafront shelters (navy & cream canopy, benches both sides) along empty promenade runs;
- Kingsmere Floral Clock on the seafront green north of Grand Hotel (336.5, 134.5) with concentric
  planted flower dial, white clock hands, 12 hour markers, noticeboard, gravel viewing walk & benches;
- 18-hole Putting Green on the seafront green south of Pleasure Beach (328.0, 65.5) with mown striped
  turf, low green bow-top fence with entrance, ticket kiosk ('PUTTING 18 HOLES'), and red hole flags;
- 3 concrete beach staircases (`greens_sea_steps` + walkable `PLAT` upper/lower flights!) descending
  4.68 m from the promenade down to Kingsmere Beach sand at v=26, v=44, v=58 (neatly opening the
  overlapping white sea railings at each stairhead so walkers pass straight onto the steps);
- Continuous seafront white railings closing gaps, seaside benches every ~14 m, litter bins, 6 chrome
  viewing telescopes facing Kingsmere Bay, and warm promenade Victorian lamps (`LAMP`) for dusk/night.
"""
import math
from random import Random

import numpy as np

import greens_kit as gk
from greens_ground import GroundMesh, K, M, S, yaw_along, yaw_facing
from greens_mesh import rgb


def _register_seafront_models(ref):
    ref.register('greens_shelter_sea', gk.shelter_sea, near_m=55, far_m=240,
                 body_spec=('box', 'steel', -3.0, 0, -1.5, 3.0, 2.7, 1.5))
    ref.register('greens_putting_flag', gk.putting_flag, near_m=32, far_m=120, body_spec=None)
    ref.register('greens_putting_hut', gk.putting_hut, near_m=45, far_m=180,
                 body_spec=('box', 'wood', -1.25, 0, -1.05, 1.25, 2.5, 1.05))
    ref.register('greens_flower_clock_hands', gk.flower_clock_hands, near_m=45, far_m=190, body_spec=None)
    # Sea steps have no blocking BODY so players/walkers walk cleanly onto the PLAT stair flights!
    ref.register('greens_sea_steps', gk.sea_steps, near_m=55, far_m=220, body_spec=None, n=31)
    ref.register('greens_sea_telescope', gk.sea_telescope, near_m=32, far_m=115,
                 body_spec=('cylinder', 'steel', 0.14, 1.5))
    ref.register('greens_play_fence', gk.play_fence, near_m=38, far_m=150,
                 body_spec=('box', 'steel', 0.0, 0, -0.05, 2.5, 1.02, 0.05))
    ref.register('greens_council_bed_sm', gk.council_bed, near_m=32, far_m=120,
                 body_spec=None, w=2.8, d=1.5, style=0)
    ref.register('greens_park_lamp', gk.park_lamp, near_m=48, far_m=190,
                 body_spec=('cylinder', 'steel', 0.14, 3.4))
    ref.register('greens_notice_floral', gk.notice, near_m=38, far_m=150,
                 body_spec=('box', 'steel', -0.68, 0, -0.06, 0.68, 2.02, 0.06), title='FLORAL CLOCK')


def _seawall_u(v):
    """Exact seawall railing u-coordinate along Kingsmere Sea Front (interpolated from existing railings)."""
    # Measured directly from existing seafront railings in city.trc:
    # v=6 -> 330.0, v=20 -> 330.4, v=33 -> 331.1, v=46 -> 332.4, v=58 -> 334.0,
    # v=70 -> 335.7, v=84 -> 338.2, v=98 -> 340.7, v=110 -> 342.8, v=122 -> 345.1, v=138 -> 348.2
    vs = np.array([5.8, 19.8, 32.8, 45.7, 57.6, 69.5, 84.3, 98.1, 109.9, 121.7, 138.0], float)
    us = np.array([330.0, 330.4, 331.1, 332.4, 334.0, 335.7, 338.2, 340.7, 342.8, 345.1, 348.2], float)
    return float(np.interp(v, vs, us))


def _seawall_normal(v):
    """Outward seaward unit normal (du, dv) pointing east-south-east off the sea wall."""
    du = _seawall_u(v + 2.0) - _seawall_u(v - 2.0)
    dv = 4.0
    l = math.hypot(du, dv)
    # Sea is to the RIGHT (+u) of northward tangent (du, dv) -> normal = (+dv/l, -du/l)
    return (dv / l, -du / l)


def _place_beach_steps_and_railings(ref):
    """Add 3 concrete staircases down to Kingsmere Beach sand (opening railings cleanly) & fill railing gaps."""
    rail_mi = ref.existing_prop('railing')
    step_vs = [26.0, 44.0, 58.0]

    # 1. Open overlapping seafront railings right at the 3 beach stairheads
    if rail_mi is not None:
        idx = np.where(ref.th['mesh'] == rail_mi)[0]
        for i in idx:
            u, v = float(ref.th[i]['p'][0] / S), float(ref.th[i]['p'][2] / S)
            if 328.0 <= u <= 346.0:
                if any(abs(v - sv) < 1.15 for sv in step_vs):
                    ref.th[i]['far'] = 0.0
                    ref.counts['seafront_rail_openings'] += 1

    # 2. Place 3 concrete beach staircases (26 steps, 4.68 m drop + walkable PLAT flights!)
    for sv in step_vs:
        su = _seawall_u(sv)
        nx, nz = _seawall_normal(sv)
        syaw = yaw_facing(nx, nz)
        # Promenade deck at the seawall is y = 0.06 m (matching existing railings)
        top_y = 0.04 * M
        ref.place('greens_sea_steps', su, sv, yaw=syaw, fixed_y=top_y, far_m=220, category='seafront_steps')
        # Upper flight PLAT (15 steps): z=0..4.80 m (y=0..-2.70 m); mid-landing: 4.80..6.00 m; lower flight (16 steps): 6.00..11.12 m (y=-2.70..-5.58 m)
        p0 = (su, sv)
        p1 = (su + nx * 4.80 * K, sv + nz * 4.80 * K)
        p2 = (su + nx * 6.00 * K, sv + nz * 6.00 * K)
        p3 = (su + nx * 11.12 * K, sv + nz * 11.12 * K)
        ref.add_plat(p0, top_y, p1, top_y - 2.70 * M, half_m=1.45, thick_m=0.35, surface=1)
        ref.add_plat(p1, top_y - 2.70 * M, p2, top_y - 2.70 * M, half_m=1.45, thick_m=0.35, surface=1)
        ref.add_plat(p2, top_y - 2.70 * M, p3, top_y - 5.58 * M, half_m=1.45, thick_m=0.35, surface=1)
        # Stairhead lamp + bin
        lu, lv = su - nx * 1.1 - nz * 1.4, sv - nz * 1.1 + nx * 1.4
        ref.place('greens_park_lamp', lu, lv, yaw=0.0, fixed_y=top_y, category='seafront_lamps')
        ref.add_lamp(lu, lv, h_m=3.4, reach_m=22.0, col=(1.0, 0.80, 0.48), power=1.25, drop=False)

    # 3. Fill missing white railing gap at south end (v=6.8..9.8)
    for gv in (7.8, 8.8):
        gu = _seawall_u(gv)
        nx, nz = _seawall_normal(gv)
        ref.place('railing', gu, gv, yaw=yaw_along(-nz, nx), fixed_y=0.06 * M, category='seafront_railings')


def _build_floral_clock(ref):
    """Kingsmere Floral Clock on the wide-open south seafront green (327.0, 52.0, clear of hedge maze & huts)."""
    cu, cv = 327.0, 52.0
    t = ref.terrain
    gm_f = GroundMesh(t, cu, cv, fine=True)
    gm_c = GroundMesh(t, cu, cv, fine=False)
    for gm in (gm_f, gm_c):
        # Outer viewing gravel collar + raised stone-edged concentric planted floral clock dial
        gm.disc_patch(cu, cv, 5.4, 5.4, 0.0, ('gravel', rgb(186, 174, 148)), lift_m=0.032, rings=2, segs=28,
                      rim_mat='kerb', rim_w_m=0.18, rim_h_m=0.05, drop=False)
        gm.disc_patch(cu, cv, 3.8, 3.8, 0.0, ('grass', rgb(98, 142, 74)), lift_m=0.075, rings=2, segs=28,
                      rim_mat='sandstone', rim_w_m=0.28, rim_h_m=0.14, drop=False)
        gm.disc_patch(cu, cv, 3.1, 3.1, 0.0, 'flowers', lift_m=0.10, rings=2, segs=24, drop=False)
        gm.disc_patch(cu, cv, 1.9, 1.9, 0.0, ('grass', rgb(118, 160, 88)), lift_m=0.12, rings=1, segs=20, drop=False)
        gm.disc_patch(cu, cv, 1.05, 1.05, 0.0, 'flowers', lift_m=0.135, rings=1, segs=16, drop=False)
        # Gravel path connecting clock collar north-east to promenade clear of huts
        gm.path([(cu + 2.0, cv + 0.5), (cu + 4.4, cv + 1.5)], 1.05, ('gravel', rgb(186, 174, 148)),
                edge_mat='kerb', edge_w_m=0.12, lift_m=0.036, drop=False)
    ref.register_ground('greens_floral_clock_dial', gm_f, gm_c, near_m=55, far_m=210)
    ref.place('greens_floral_clock_dial', cu, cv, yaw=0.0, fixed_y=gm_f.y0, far_m=210, category='seafront_floral')

    ref.place('greens_flower_clock_hands', cu, cv, yaw=0.0, dy_m=0.09, drop=False, category='seafront_floral')
    ref.place('greens_notice_floral', cu + 2.4, cv - 1.5, yaw=yaw_facing(1, -0.3), drop=False, category='seafront_floral')
    for ang_deg in (40, 140, 220, 320):
        a = math.radians(ang_deg)
        bu, bv = cu + math.cos(a) * 2.25, cv + math.sin(a) * 2.25
        if t.clear_box(bu, bv, 0.55):
            ref.place('bench', bu, bv, yaw=yaw_facing(-math.cos(a), -math.sin(a)), drop=False, category='seafront_benches')
    for fv in (cv - 2.6, cv + 2.6):
        if t.clear_box(cu, fv, 0.7):
            ref.place('greens_council_bed_sm', cu, fv, yaw=0.0, drop=False, category='seafront_floral')
    for lu, lv in ((cu + 2.3, cv + 1.6), (cu - 2.2, cv - 1.5)):
        if t.clear_box(lu, lv, 0.5):
            ref.place('greens_park_lamp', lu, lv, yaw=0.0, drop=False, category='seafront_lamps')
            ref.add_lamp(lu, lv, h_m=3.4, reach_m=20.0, col=(1.0, 0.80, 0.48), power=1.2, drop=False)


def _build_putting_green(ref, rng):
    """18-hole Seafront Putting Green on the green opposite the beach huts (327.8, 65.5)."""
    cu, cv = 327.8, 65.5
    t = ref.terrain
    # 11 m E-W x 20 m N-S manicured green (fits neatly on grass patch u=325..330.5, v=59..72)
    hl_m, hw_m = 10.0, 5.2  # length along N-S (90 deg), width E-W
    gm_f = GroundMesh(t, cu, cv, fine=True)
    gm_c = GroundMesh(t, cu, cv, fine=False)
    for gm in (gm_f, gm_c):
        # Striped putting turf in 8 alternating mown bands
        n_stripes = 8
        band_m = (2.0 * hl_m) / n_stripes
        for i in range(n_stripes):
            sv = cv + (-hl_m + (i + 0.5) * band_m) * K
            col = rgb(88, 146, 74) if i % 2 == 0 else rgb(108, 164, 86)
            gm.rect_patch(cu, sv, hw_m, band_m * 0.52, 0.0, ('grass', col), lift_m=0.036, grid_m=3.0, drop=False)
        # Sandstone border kerb around putting green & paved entrance path to promenade
        gm.rect_patch(cu, cv, hw_m, hl_m, 0.0, ('grass', rgb(98, 155, 80)), lift_m=0.015, grid_m=8.0,
                      border_mat='sandstone', border_w_m=0.22, border_h_m=0.06, drop=False)
        gm.path([(cu + hw_m * K, cv + 0.8), (cu + hw_m * K + 2.4, cv + 0.8)], 1.0,
                ('paving', rgb(186, 180, 168)), edge_mat='kerb', edge_w_m=0.10, lift_m=0.040, drop=False)
    ref.register_ground('greens_putting_turf', gm_f, gm_c, near_m=55, far_m=210)
    ref.place('greens_putting_turf', cu, cv, yaw=0.0, fixed_y=gm_f.y0, far_m=210, category='seafront_putting')

    # Low green bow-top fence around perimeter (leaving entrance gap on East promenade side around cv + 0.8)
    hl_b, hw_b = hl_m * K, hw_m * K
    bay = 2.5 * K
    # North & South ends (along u)
    for sv in (cv - hl_b, cv + hl_b):
        u = cu - hw_b
        while u + bay <= cu + hw_b + 0.15:
            ref.place('greens_play_fence', u, sv, yaw=0.0, drop=False, category='seafront_putting')
            u += bay
    # West & East sides (along v; leave entrance gap on East side)
    for su, is_east in ((cu - hw_b, False), (cu + hw_b, True)):
        v = cv - hl_b
        while v + bay <= cv + hl_b + 0.15:
            if is_east and abs((v + bay * 0.5) - (cv + 0.8)) < 1.1:
                v += bay
                continue
            ref.place('greens_play_fence', su, v, yaw=90.0, drop=False, category='seafront_putting')
            v += bay

    # Ticket kiosk ('PUTTING 18 HOLES') beside the East entrance, facing promenade (+u)
    ref.place('greens_putting_hut', cu + hw_b + 0.75, cv - 1.1, yaw=yaw_facing(1, 0), drop=False, category='seafront_putting')
    # 12 red putting flags distributed cleanly across the striped turf
    for fi in range(12):
        col_i = fi % 3
        row_i = fi // 3
        fu = cu + (-0.65 + col_i * 0.65) * hw_b + rng.uniform(-0.18, 0.18)
        fv = cv + (-0.76 + row_i * 0.50) * hl_b + rng.uniform(-0.22, 0.22)
        ref.place('greens_putting_flag', fu, fv, yaw=rng.uniform(0, 360), drop=False, category='seafront_putting')
    # Spectator bench, bin, and warm lamp outside putting green
    ref.place('bench', cu + hw_b + 1.1, cv + 2.5, yaw=yaw_facing(-1, 0), drop=False, category='seafront_benches')
    ref.place('bin_street', cu + hw_b + 1.1, cv + 1.6, yaw=0, tint=rgb(28, 46, 38), drop=False, category='seafront_bins')
    ref.place('greens_park_lamp', cu + hw_b + 1.2, cv - 2.6, yaw=0, drop=False, category='seafront_lamps')
    ref.add_lamp(cu + hw_b + 1.2, cv - 2.6, h_m=3.4, reach_m=22.0, col=(1.0, 0.80, 0.48), power=1.2, drop=False)


def _dress_promenade(ref):
    """Victorian glazed shelters, continuous benches, litter bins, viewing telescopes, and warm promenade lamps."""
    t = ref.terrain

    # 1. 4 Victorian glazed seafront shelters strictly CLEAR of beach huts (v=8.6..65.4) & pier (v=85..92)!
    for sv, inset in ((72.0, 2.2), (80.0, 2.2), (108.0, 2.3), (119.0, 2.2)):
        su = _seawall_u(sv)
        nx, nz = _seawall_normal(sv)
        pu, pv = su - nx * inset, sv - nz * inset
        if t.clear_box(pu, pv, 1.2, no_built=True, no_road=True, no_water=False):
            ref.place('greens_shelter_sea', pu, pv, yaw=yaw_facing(nx, nz), fixed_y=0.04 * M,
                      far_m=240, category='seafront_shelters')
            ref.place('bin_street', pu - nz * 1.65, pv + nx * 1.65, yaw=0.0, fixed_y=0.04 * M,
                      tint=rgb(28, 46, 38), category='seafront_bins')

    # 2. Seaside benches, litter bins, 6 viewing telescopes, and warm promenade lamps along v=14..136
    step_vs = [26.0, 44.0, 58.0]
    shelter_vs = [72.0, 80.0, 108.0, 119.0]
    tel_vs = {20, 38, 62, 74, 98, 116}
    for v in range(14, 138, 6):
        if 84 <= v <= 93:
            continue
        if any(abs(v - sv) < 2.2 for sv in step_vs) or any(abs(v - sh) < 2.4 for sh in shelter_vs):
            continue
        su = _seawall_u(v)
        nx, nz = _seawall_normal(v)
        pu, pv = su - nx * 1.15, v - nz * 1.15
        if not t.clear_box(pu, pv, 0.55, no_built=True, no_road=True, no_water=False):
            continue
        py = 0.04 * M
        if v in tel_vs:
            tu, tv = su - nx * 0.55, v - nz * 0.55
            ref.place('greens_sea_telescope', tu, tv, yaw=yaw_facing(nx, nz), fixed_y=py, category='seafront_telescopes')
            ref.place('greens_park_lamp', pu, pv, yaw=0.0, fixed_y=py, category='seafront_lamps')
            ref.add_lamp(pu, pv, h_m=3.4, reach_m=24.0, col=(1.0, 0.80, 0.48), power=1.3, drop=False)
        elif v % 12 == 2:
            ref.place('bench', pu, pv, yaw=yaw_facing(nx, nz), fixed_y=py, category='seafront_benches')
            ref.place('bin_street', pu - nz * 1.0, pv + nx * 1.0, yaw=0.0, fixed_y=py,
                      tint=rgb(28, 46, 38), category='seafront_bins')
        else:
            ref.place('bench', pu, pv, yaw=yaw_facing(nx, nz), fixed_y=py, category='seafront_benches')
            if v % 12 == 8:
                ref.place('greens_park_lamp', pu - nz * 1.1, pv + nx * 1.1, yaw=0.0, fixed_y=py, category='seafront_lamps')
                ref.add_lamp(pu - nz * 1.1, pv + nx * 1.1, h_m=3.4, reach_m=24.0,
                             col=(1.0, 0.80, 0.48), power=1.3, drop=False)


def apply(ref):
    rng = Random(199706)
    _register_seafront_models(ref)
    _place_beach_steps_and_railings(ref)
    _build_floral_clock(ref)
    _build_putting_green(ref, rng)
    _dress_promenade(ref)
