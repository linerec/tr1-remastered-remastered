"""Original mid-1990s English touring bicycle (classic diamond roadster) geometry.

Coordinates: X right, Y down, Z forward; P(x, height, z) converts height to -Y.
Bones: 0 main frame/fixed, 1 steer/fork/bars/front-guard, 2 front wheel, 3 rear wheel,
4 rotating crankset, 5 right pedal, 6 left pedal.
"""
import math
import numpy as np
from geom import Mesh, P, unit, grid, outward, smooth_path, tube, lathe, solid_lathe, box, plate, section, helix

FW, RW, R_WHEEL = P(0, 146, 223), P(0, 146, -223), 146.0
BB, HT_TOP, ST_TOP = P(0, 131, -26), P(0, 348, 143), P(0, 342, -85)
P_R, P_L = P(58, 131, 42), P(-58, 131, -94)
_HTA = math.radians(72.0)
STEER = unit(P(0, -math.sin(_HTA), math.cos(_HTA)))
ht_pt = lambda s: HT_TOP + STEER * s
FC, HT_UP, HT_LO = ht_pt(56.0), ht_pt(6.0), ht_pt(44.0)


def mirror_x(part):
    V = np.array(part[0], float)
    V[:, 0] *= -1.0
    return V, np.asarray(part[1], int)[:, ::-1]


def add_lr(m, part, bone, mat, crease=40.0):
    m.add(part, bone, mat, crease=crease)
    m.add(mirror_x(part), bone, mat, crease=crease)


def orient_mat(fwd, side_hint=(1.0, 0.0, 0.0)):
    """Right-handed rotation matrix: local Z->fwd, local X~side_hint."""
    z = unit(fwd)
    h = np.asarray(side_hint, float)
    x = unit(h - z * (h @ z))
    return np.column_stack((x, np.cross(z, x), z))


def arc_extrude(prof_xr, center, a0, a1, n=22):
    """Closed capped shell sweeping (x, r) profile around wheel center (0=up, +forward)."""
    rings = [[center + np.array([x, -r * math.cos(a), r * math.sin(a)]) for x, r in prof_xr]
             for a in np.linspace(a0, a1, n + 1)]
    return outward(grid(rings, True, True, True))


def scalloped_disc(center, x0, x1, r_out, r_in, teeth, depth):
    """Toothed chainring or cassette sprocket in the Y-Z plane."""
    m = teeth * 2
    pts = [(center[2] + (r_out if k % 2 == 0 else r_out - depth) * math.cos(k * math.pi / teeth),
            -center[1] + (r_out if k % 2 == 0 else r_out - depth) * math.sin(k * math.pi / teeth)) for k in range(m)]
    if r_in <= 0.5:
        return plate(pts, x0, x1, bevel=0.0)
    in_pts = [(center[2] + r_in * math.cos(k * math.pi / teeth),
               -center[1] + r_in * math.sin(k * math.pi / teeth)) for k in range(m)]
    rings = [np.array([[x0, -h, z] for z, h in in_pts]), np.array([[x0, -h, z] for z, h in pts]),
             np.array([[x1, -h, z] for z, h in pts]), np.array([[x1, -h, z] for z, h in in_pts])]
    rings.append(rings[0].copy())
    return outward(grid(rings, True, False, False))


def add_wheel(m, center, bone, is_rear=False):
    """Tyre with block tread, box rim, 32 cross-laced spokes + nipples, hub, QR, rear cassette."""
    ax = np.array([1.0, 0.0, 0.0])
    tyre_p = [(-4.8, 136.4), (-6.4, 138.6), (-7.2, 141.2), (-6.0, 143.8), (-3.2, 145.1), (0.0, 145.35),
              (3.2, 145.1), (6.0, 143.8), (7.2, 141.2), (6.4, 138.6), (4.8, 136.4), (0.0, 136.0)]
    m.add(outward(lathe(tyre_p, center, ax, n=44, closed=True)), bone, 'rubber', crease=55.0)
    # Raised staggered touring block tread reaching exact radius 146.0
    for k in range(32):
        a = k * 2.0 * math.pi / 32.0
        er = np.array([0.0, -math.cos(a), math.sin(a)])
        rot = np.column_stack((ax, er, np.cross(ax, er)))
        s = 1.0 if k % 2 == 0 else -1.0
        m.add(box(center + er * 145.22 + np.array([s * 1.8, 0, 0]), [3.1, 1.4, 7.6], 0.0, rot), bone, 'rubber')
        m.add(box(center + er * 144.2 + np.array([-s * 4.2, 0, 0]), [2.3, 1.2, 5.8], 0.0, rot), bone, 'rubber')
    # Box-section silver alloy rim + valve stem
    rim_p = [(-5.4, 137.0), (-5.4, 133.6), (-3.5, 131.6), (3.5, 131.6),
             (5.4, 133.6), (5.4, 137.0), (4.2, 134.9), (-4.2, 134.9)]
    m.add(outward(lathe(rim_p, center, ax, n=40, closed=True)), bone, 'alu', crease=35.0)
    m.add(tube([center + np.array([0, 131.8, 0]), center + np.array([0, 121.0, 0])], 1.15, n=6), bone, 'steel')
    # Hub shell, flanges, locknuts, axle, quick-release lever
    old = 27.0 if is_rear else 21.0
    fl_l, fl_r = (-17.5, 10.0) if is_rear else (-15.0, 15.0)
    hub_p = [(-old, 0), (-old, 3.6), (-old + 2.4, 5.2), (fl_l - 1.2, 5.8), (fl_l - 0.9, 11.4),
             (fl_l + 0.9, 11.4), (fl_l + 1.2, 5.6), (fl_r - 1.2, 5.6), (fl_r - 0.9, 11.4),
             (fl_r + 0.9, 11.4), (fl_r + 1.2, 5.8), (old - 2.4, 5.2), (old, 3.6), (old, 0)]
    m.add(solid_lathe(hub_p, center, ax, n=16), bone, 'alu', crease=35.0)
    m.add(tube([center + np.array([-old - 3.5, 0, 0]), center + np.array([old + 3.5, 0, 0])], 1.8, n=6), bone, 'steel')
    m.add(tube([center + np.array([-old - 4.0, 0, 0]), center + np.array([-old - 5.5, -11.0, -5.0])],
               [1.8, 1.1], n=5), bone, 'chrome')
    # 32-spoke 3-cross tangent lacing (16 per flange, staggered leading/trailing + chrome nipples)
    for si, fl_x in enumerate((fl_l, fl_r)):
        sgn = -1.0 if si == 0 else 1.0
        for i in range(16):
            a_rim = (2 * i + si) * (2.0 * math.pi / 32.0)
            lead = 1.0 if i % 2 == 0 else -1.0
            a_hub = a_rim + lead * 0.86
            p_hub = center + np.array([fl_x + sgn * lead * 0.7, -10.2 * math.cos(a_hub), 10.2 * math.sin(a_hub)])
            p_rim = center + np.array([sgn * 1.1, -131.8 * math.cos(a_rim), 131.8 * math.sin(a_rim)])
            p_nip = p_rim + unit(p_hub - p_rim) * 4.5
            m.add(tube([p_hub, p_nip], 0.55, n=4, caps=False), bone, 'steel')
            m.add(tube([p_rim, p_nip], 0.95, n=4, caps=False), bone, 'chrome')
    if is_rear:
        # 6-speed touring cassette on +X side
        for idx, (r_cog, tc) in enumerate(((24.5, 18), (21.5, 16), (18.8, 15), (16.5, 14), (14.5, 13), (12.2, 11))):
            xc = 13.4 + idx * 2.2
            m.add(scalloped_disc(center, xc - 0.7, xc + 0.7, r_cog, 6.2 if idx < 3 else 0.0, tc, 1.5), bone, 'steel')


def add_frame(m):
    """Diamond enamel frame, lug collars, twin stripes, stays, dropouts, pump, shifters (Bone 0)."""
    st_ax = unit(ST_TOP - BB)
    for a, b, r in ((ht_pt(-2), ht_pt(50), 6.7), (ST_TOP + st_ax * 5, BB, 6.0),
                    (HT_UP, ST_TOP, 5.6), (HT_LO, BB, 6.2), (BB + P(-15.5, 0, 0), BB + P(15.5, 0, 0), 8.6)):
        m.add(tube([a, b], r, n=12), 0, 'paint')
    # Contrasting cream enamel head-tube panel & twin stripes/collars on seat and down tubes
    m.add(tube([ht_pt(13.0), ht_pt(37.0)], 6.95, n=12), 0, 'enamel')
    for s in (12.2, 37.8):
        m.add(tube([ht_pt(s - 0.8), ht_pt(s + 0.8)], 7.1, n=12), 0, 'chrome')
    for a, b, rad, spans in ((BB, ST_TOP, 6.25, ((0.38, 0.44), (0.50, 0.72), (0.76, 0.81))),
                             (BB, HT_LO, 6.45, ((0.32, 0.37), (0.43, 0.65), (0.69, 0.74)))):
        d = unit(b - a) * 0.7
        for t0, t1 in spans:
            p0, p1 = a + (b - a) * t0, a + (b - a) * t1
            m.add(tube([p0, p1], rad, n=12), 0, 'enamel')
            for pt in (p0, p1):
                m.add(tube([pt - d, pt + d], rad + 0.2, n=12), 0, 'chrome')
    # Sculpted lug collars (head lugs, seat cluster + binder bolt)
    for p0, p1, r in ((ht_pt(-1), ht_pt(11.5), 7.3), (ht_pt(38.5), ht_pt(49.5), 7.3),
                      (HT_UP, HT_UP + unit(ST_TOP - HT_UP) * 10, 6.2), (HT_LO, HT_LO + unit(BB - HT_LO) * 11, 6.8),
                      (ST_TOP - st_ax * 8, ST_TOP + st_ax * 7, 6.7), (ST_TOP, ST_TOP + unit(HT_UP - ST_TOP) * 10, 6.2)):
        m.add(tube([p0, p1], r, n=12), 0, 'paint')
    m.add(box(ST_TOP + P(0, 3, -8.5), [8.5, 5.5, 5.5], 0.0), 0, 'paint')
    m.add(tube([ST_TOP + P(-5.8, 3, -8.5), ST_TOP + P(5.8, 3, -8.5)], 1.6, n=6), 0, 'chrome')
    # Curved ovalized chainstays, pencil seatstays, bridges, forged rear dropouts
    cs = smooth_path([P(10.0, 131, -28), P(17.5, 132, -74), P(24.5, 137, -148), P(27.0, 146, -222)], per=3)
    add_lr(m, tube(cs, np.linspace(4.7, 2.9, len(cs)), n=8, squash=([1, 0, 0], 0.72)), 0, 'paint')
    ss = smooth_path([P(5.5, 338, -87), P(14.5, 304, -120), P(21.5, 232, -172), P(27.0, 146, -222)], per=3)
    add_lr(m, tube(ss, np.linspace(3.7, 2.5, len(ss)), n=8), 0, 'paint')
    m.add(tube([P(-16, 132, -68), P(16, 132, -68)], 3.0, n=8), 0, 'paint')
    m.add(tube([P(-17.5, 285, -138), P(17.5, 285, -138)], 3.2, n=8), 0, 'paint')
    add_lr(m, plate([(-228, 138), (-216, 138), (-214, 152), (-222, 154), (-230, 148)], 25.5, 28.5, 0.4), 0, 'cast')
    # Frame-fit touring pump tucked cleanly beneath top tube on brazed pegs
    pa, pb = P(0, 330.5, 130), P(0, 329.5, -72)
    m.add(tube([pa, pa + (pb - pa) * 0.76], 3.1, n=8), 0, 'enamel')
    m.add(tube([pa + (pb - pa) * 0.76, pb], 2.0, n=6), 0, 'chrome')
    m.add(tube([pa + P(0, 0, 4), pa - P(0, 0, 4)], 3.8, n=8), 0, 'cast')
    m.add(tube([pb, pb + P(0, 0, 6)], 3.6, n=8), 0, 'cast')
    # Down-tube friction shift levers (swept cleanly back along down tube) + shift cable
    sh = BB + (HT_LO - BB) * 0.74
    m.add(tube([sh + P(-9.5, 0, 0), sh + P(9.5, 0, 0)], 2.6, n=8), 0, 'alu')
    for s in (-1.0, 1.0):
        m.add(tube([sh + P(s * 9.5, 0, 0), sh + P(s * 10.5, -10.0, -12.0)], [1.8, 1.2], n=5), 0, 'chrome')
    sc = smooth_path([sh + P(9, -3, -2), P(11, 121, -26), P(24, 130, -145), P(27, 133, -214), P(26, 126, -225)], per=3)
    m.add(tube(sc, 0.7, n=4), 0, 'rubber')


def add_saddle(m):
    """Slim swept-back brown leather saddle (top P(0,382,-86)), rails, cantle, rivets, twin springs (Bone 0)."""
    sp_top = ST_TOP + unit(ST_TOP - BB) * 26.0
    m.add(tube([ST_TOP, sp_top], 4.6, n=10), 0, 'chrome')
    m.add(box(sp_top + P(0, 2.0, 0), [11.0, 7.5, 11.0], 0.0), 0, 'cast')
    prof = [(-36, 4.0, 381.4, 376.0, 2.2), (-48, 6.6, 381.6, 374.0, 2.3), (-66, 11.5, 381.8, 371.5, 2.4),
            (-86, 19.5, 382.0, 370.5, 2.6), (-106, 25.5, 382.7, 371.5, 2.6), (-124, 27.5, 383.5, 373.2, 2.6),
            (-136, 23.0, 384.2, 375.5, 2.4), (-144, 10.0, 384.4, 379.5, 2.1)]
    rings = [section(w, top, bot, z, n=14, p=p, wide=0.45) for z, w, top, bot, p in prof]
    m.add(outward(grid(rings, True, True, True)), 0, 'leather', crease=55.0)
    cantle = smooth_path([P(-23, 377, -124), P(-17, 378, -135), P(0, 379, -141),
                          P(17, 378, -135), P(23, 377, -124)], per=3)
    m.add(tube(cantle, 1.7, n=6), 0, 'chrome')
    for a in np.linspace(-1.05, 1.05, 7):
        rp = P(21.5 * math.sin(a), 383.6 + 0.8 * math.cos(a), -121.0 - 17.5 * math.cos(a))
        m.add(tube([rp - P(0, 1.2, 0), rp + P(0, 0.9, 0)], [1.4, 1.1], n=6), 0, 'chrome')
    m.add(tube([P(0, 377, -38), P(0, 376, -48)], 1.5, n=6), 0, 'steel')
    rail = smooth_path([P(2.5, 375, -45), P(9.5, 369, -66), P(11.0, 367, -92), P(16.0, 365, -124)], per=3)
    add_lr(m, tube(rail, 1.35, n=6), 0, 'chrome')
    add_lr(m, helix(P(16.0, 365, -124), P(16.5, 377, -127), 4.6, 1.05, 3.2, per=8, n=4), 0, 'spring')
    add_lr(m, tube([P(16.0, 365, -124), P(16.5, 377, -127)], 1.2, n=5), 0, 'chrome')


def add_pedal(m, c, bone):
    """Touring pedal platform strictly within half-extents 19 lateral, 4 tall, 13 forward."""
    m.add(tube([c + P(-18.6, 0, 0), c + P(18.6, 0, 0)], 2.5, n=8), bone, 'steel')
    for sx in (-17.5, 17.5):
        m.add(box(c + P(sx, 0, 0), [2.8, 7.6, 25.4], 0.0), bone, 'alu')
    for sz in (-8.2, 8.2):
        m.add(box(c + P(0, 0, sz), [32.4, 7.9, 8.4], 0.5), bone, 'rubber')
        m.add(box(c + P(0, 0, sz * 1.48), [20.0, 4.4, 1.6], 0.0), bone, 'amber')
    m.add(box(c, [32.4, 5.2, 4.0], 0.0), bone, 'cast')


def add_drivetrain(m):
    """Rotating crankset (Bone 4), derailleurs + working +X chainline (Bone 0), level pedals (Bones 5, 6)."""
    m.add(tube([BB + P(-28, 0, 0), BB + P(28, 0, 0)], 3.3, n=10), 4, 'steel')
    for sgn, dz in ((1.0, 68.0), (-1.0, -68.0)):
        root, tip = BB + P(sgn * 28.5, 0, 0), BB + P(sgn * 36.5, 0, dz)
        arm = smooth_path([root, root + P(sgn * 4.5, 0, dz * 0.42), tip], per=3)
        m.add(tube(arm, np.linspace(5.4, 3.8, len(arm)), n=8, squash=([1, 0, 0], 0.45)), 4, 'alu')
        m.add(tube([root + P(sgn * 1.5, 0, 0), root + P(sgn * 3.4, 0, 0)], 3.4, n=8), 4, 'chrome')
        m.add(tube([tip, tip + P(sgn * 3.2, 0, 0)], 2.2, n=6), 4, 'steel')
    # 5-arm spider & triple touring chainrings on +X side
    for k in range(5):
        a = k * 2.0 * math.pi / 5.0 + 0.3
        p0 = BB + np.array([27.5, -5.0 * math.sin(a), 5.0 * math.cos(a)])
        p1 = BB + np.array([26.8, -26.5 * math.sin(a), 26.5 * math.cos(a)])
        m.add(tube([p0, p1], [2.8, 2.2], n=5, squash=([1, 0, 0], 0.5)), 4, 'alu')
        m.add(tube([p1 + P(-3.0, 0, 0), p1 + P(1.2, 0, 0)], 1.6, n=6), 4, 'chrome')
    for xc, ro, ri, tc, mat in ((25.5, 38.0, 29.5, 26, 'alu'), (22.0, 30.0, 22.5, 20, 'alu'),
                                (18.5, 22.0, 15.5, 16, 'steel')):
        m.add(scalloped_disc(BB, xc - 0.7, xc + 0.7, ro, ri, tc, 1.5), 4, mat)
    # Bone 0: Rear & front derailleurs + working articulated roller chain on +X side
    p_hi, p_lo = P(22.8, 121, -224), P(22.8, 100, -214)
    m.add(tube([P(27.5, 142, -223), P(26.5, 134, -223), P(24.8, 124, -226)], [3.2, 3.6, 2.8], n=6), 0, 'alu')
    m.add(box(P(25.8, 129, -225), [5.5, 9.0, 7.5], 0.0), 0, 'cast')
    for sx in (-2.0, 2.0):
        m.add(tube([p_hi + P(sx, 0, 0), p_lo + P(sx, 0, 0)], 2.6, n=5, squash=([1, 0, 0], 0.35)), 0, 'steel')
    for pc in (p_hi, p_lo):
        m.add(scalloped_disc(pc, pc[0] - 1.0, pc[0] + 1.0, 6.8, 0.0, 9, 1.0), 0, 'cast')
    fd_cl = BB + unit(ST_TOP - BB) * 56.0
    m.add(tube([fd_cl - unit(ST_TOP - BB) * 3.0, fd_cl + unit(ST_TOP - BB) * 3.0], 7.0, n=10), 0, 'cast')
    m.add(tube([fd_cl, P(21.0, 173, -38)], 2.2, n=5), 0, 'alu')
    for sx in (21.5, 28.5):
        m.add(plate([(-42, 165), (-14, 166), (-14, 174), (-42, 173)], sx - 0.5, sx + 0.5), 0, 'chrome')
    cpts = [P(25.5, 131 + 38.0 * math.sin(a), -26 + 38.0 * math.cos(a)) for a in np.linspace(-1.52, 1.48, 13)] + \
           [P(22.8, 146 + 14.5 * math.sin(a), -223 + 14.5 * math.cos(a)) for a in np.linspace(1.62, 4.35, 7)] + \
           [P(22.8, 121 + 7.2 * math.sin(a), -224 + 7.2 * math.cos(a)) for a in np.linspace(1.25, -0.95, 5)] + \
           [P(22.8, 100 + 7.2 * math.sin(a), -214 + 7.2 * math.cos(a)) for a in np.linspace(2.60, 4.80, 6)]
    cpts = np.array(cpts + [cpts[0]])
    dists = np.r_[0.0, np.cumsum(np.linalg.norm(np.diff(cpts, axis=0), axis=1))]
    n_links = 76
    ts = np.linspace(0.0, dists[-1], n_links, endpoint=False)
    chain = np.stack([np.interp(ts, dists, cpts[:, j]) for j in range(3)], 1)
    for k in range(n_links):
        p0, p1 = chain[k], chain[(k + 1) % n_links]
        rot = orient_mat(p1 - p0, (1.0, 0.0, 0.0))
        m.add(box((p0 + p1) * 0.5, [2.9, 3.6, 6.2] if k % 2 == 0 else [2.0, 2.7, 5.9], 0.0, rot), 0, 'steel')
    add_pedal(m, P_R, 5)
    add_pedal(m, P_L, 6)


def add_mudguards_and_rack(m):
    """Silver rolled-edge mudguards + stays + mudflaps, rear reflector, and rear touring rack."""
    ts = np.linspace(-1.0, 1.0, 4)
    mg_p = [(10.2 * t, 153.5 - 5.4 * t * t) for t in ts] + [(9.3 * t, 152.1 - 5.0 * t * t) for t in ts[::-1]]
    flap_p = [(-8.8, 153.0), (8.8, 153.0), (8.2, 151.6), (-8.2, 151.6)]
    # Front mudguard (Bone 1) & stays to fork eyelets
    m.add(arc_extrude(mg_p, FW, math.radians(-118), math.radians(42), n=22), 1, 'alu', crease=45.0)
    m.add(arc_extrude(flap_p, FW, math.radians(-130), math.radians(-117), n=3), 1, 'rubber')
    for ang in (-104, -68):
        ra = math.radians(ang)
        add_lr(m, tube([FW + np.array([10.5, -149 * math.cos(ra), 149 * math.sin(ra)]),
                        P(22.5, 143, 217)], 0.95, n=4), 1, 'chrome')
    # Rear mudguard (Bone 0), stays, mudflap, and rear reflector
    m.add(arc_extrude(mg_p, RW, math.radians(-105), math.radians(102), n=24), 0, 'alu', crease=45.0)
    m.add(arc_extrude(flap_p, RW, math.radians(-116), math.radians(-104), n=3), 0, 'rubber')
    for ang in (-88, -54):
        ra = math.radians(ang)
        add_lr(m, tube([RW + np.array([10.5, -149 * math.cos(ra), 149 * math.sin(ra)]),
                        P(28.5, 143, -217)], 0.95, n=4), 0, 'chrome')
    ref_c = RW + np.array([0.0, -155.5 * math.cos(math.radians(-62)), 155.5 * math.sin(math.radians(-62))])
    ref_ax = np.array([0.0, 0.15, -1.0])
    m.add(solid_lathe([(0, 0), (0, 6.2), (4.5, 6.8), (5.5, 6.4), (5.5, 0)], ref_c, ref_ax, n=12), 0, 'cast')
    m.add(solid_lathe([(5.2, 0), (5.2, 5.8), (6.8, 5.4), (7.6, 3.2), (8.0, 0)], ref_c, ref_ax, n=12), 0, 'amber')
    # Classic tubular alloy rear touring rack (Bone 0)
    rk_top = smooth_path([P(16, 314, -152), P(23, 314, -184), P(23, 314, -284),
                          P(18, 314, -290), P(0, 314, -290)], per=2)
    add_lr(m, tube(rk_top, 2.2, n=6), 0, 'alu')
    add_lr(m, tube([P(10, 314, -152), P(10, 314, -289)], 1.6, n=6), 0, 'alu')
    for zc in (-152, -194, -242, -286):
        w = 16.0 if zc == -152 else 23.0
        m.add(tube([P(-w, 314, zc), P(w, 314, zc)], 1.7, n=6), 0, 'alu')
    lip = smooth_path([P(-16, 314, -152), P(-15, 323, -150), P(0, 324, -150),
                       P(15, 323, -150), P(16, 314, -152)], per=2)
    m.add(tube(lip, 1.8, n=6), 0, 'alu')
    for p0, p1, r in ((P(23, 314, -274), P(28.5, 151, -220), 2.2), (P(21, 314, -184), P(28.5, 151, -220), 2.0),
                      (P(16, 314, -152), P(15, 304, -120), 1.8)):
        add_lr(m, tube([p0, p1], r, n=6), 0, 'alu')
    clip = smooth_path([P(-12, 317, -196), P(-14, 318, -264), P(0, 319, -268),
                        P(14, 318, -264), P(12, 317, -196)], per=2)
    m.add(tube(clip, 1.3, n=5), 0, 'chrome')
    add_lr(m, helix(P(11, 316, -194), P(19, 316, -194), 2.4, 0.7, 2.5, per=6, n=4), 0, 'spring')


def add_caliper(m, pivot, pad_z, pad_h, bone, front=True):
    """Silver dual-pivot touring brake caliper with rubber pads on rim braking track."""
    sgn = 1.0 if front else -1.0
    m.add(tube([pivot - P(0, 0, 5), pivot + P(0, 0, 5)], 2.8, n=8), bone, 'cast')
    arm = smooth_path([pivot + P(0, 0, sgn * 3), pivot + P(11, -3, sgn * 3.5),
                       P(13.5, (-pivot[1] + pad_h) * 0.5, (pivot[2] + pad_z) * 0.5), P(9.5, pad_h, pad_z)], per=2)
    add_lr(m, tube(arm, np.linspace(2.4, 1.9, len(arm)), n=6, squash=([0, 0, 1], 0.55)), bone, 'alu')
    add_lr(m, box(P(7.0, pad_h, pad_z), [3.6, 4.4, 11.5], 0.0), bone, 'rubber')


def add_steer_assembly(m):
    """Fork with fluted ends, headset, stem, swept bars, grips, bell, lamp, brakes & cables (Bone 1)."""
    for s0, s1, r in ((-7.5, -2.0, 7.6), (50.0, 54.0, 7.8), (52.5, 57.5, 7.2)):
        m.add(tube([ht_pt(s0), ht_pt(s1)], r, n=12), 1, 'chrome')
    m.add(tube([FC + P(-15, 0, 0), FC + P(15, 0, 0)], 5.6, n=10, squash=([0, 1, 0], 0.78)), 1, 'paint')
    # Curved tapered ovalized fork blades + fluted chrome fork ends + forged front dropouts
    fb = smooth_path([FC + P(13.5, -1, 0), ht_pt(105) + P(16.0, 0, 0),
                      ht_pt(145) + P(18.0, 0, 3.5), P(20.0, 176, 204), P(21.0, 146, 223)], per=3)
    fb_r = np.linspace(5.0, 2.7, len(fb))
    add_lr(m, tube(fb[:-4], fb_r[:-4], n=8, squash=([1, 0, 0], 0.62)), 1, 'paint')
    add_lr(m, tube(fb[-5:], np.linspace(3.5, 2.2, 5), n=8, squash=([1, 0, 0], 0.52)), 1, 'chrome')
    add_lr(m, plate([(216, 141), (228, 141), (229, 151), (221, 154), (214, 148)], 19.6, 22.4, 0.4), 1, 'chrome')
    # Quill stem, swept-back English touring handlebars & grips (centered P(+/-106,425,126), |x| 80..134)
    st_bend, bar_c = ht_pt(-68.0), P(0, 416, 156)
    stem_p = smooth_path([ht_pt(-5.0), ht_pt(-46.0), st_bend, P(0, 415, 138), bar_c], per=3)
    m.add(tube(stem_p, np.linspace(4.7, 4.4, len(stem_p)), n=10), 1, 'alu')
    m.add(tube([bar_c + P(-9, 0, 0), bar_c + P(9, 0, 0)], 5.7, n=10), 1, 'alu')
    m.add(tube([st_bend + P(0, 4, -2), st_bend + P(0, 7.5, -3)], 2.5, n=6), 1, 'chrome')
    bar_r = smooth_path([bar_c, P(24, 416, 156), P(50, 421, 154), P(70, 424.5, 144),
                         P(82, 425, 134.8), P(106, 425, 126.0), P(132.5, 425, 116.2)], per=3)
    add_lr(m, tube(bar_r, 3.8, n=10), 1, 'chrome')
    g_p = [P(82.0, 425, 134.88), P(85.0, 425, 133.77), P(106.0, 425, 126.0),
           P(129.0, 425, 117.49), P(132.2, 425, 116.31)]
    add_lr(m, tube(g_p, [6.4, 5.5, 5.9, 5.5, 5.0], n=10), 1, 'rubber')
    add_lr(m, tube([P(131.6, 425, 116.53), P(133.4, 425, 115.86)], [4.9, 3.6], n=8), 1, 'chrome')
    # Twin brake levers under handlebar bends
    for sgn in (-1.0, 1.0):
        m.add(box(P(sgn * 75, 421, 141), [6.0, 6.5, 7.5], 0.0), 1, 'cast')
        lev = smooth_path([P(sgn * 76, 419, 144), P(sgn * 92, 417, 141), P(sgn * 112, 416, 132)], per=3)
        m.add(tube(lev, np.linspace(2.0, 1.4, len(lev)), n=5, squash=([0, 1, 0], 0.55)), 1, 'alu')
    # Classic round chrome handlebar bell near left bend
    bell_c = P(-64, 431, 148)
    m.add(tube([P(-64, 423, 148), bell_c], 2.2, n=6), 1, 'cast')
    bell_p = [(0, 0), (0, 7.2), (1.8, 7.8), (4.5, 7.6), (7.0, 6.2), (8.6, 3.6), (9.2, 0)]
    m.add(solid_lathe(bell_p, bell_c, np.array([0, -1, 0]), n=12), 1, 'chrome', crease=55.0)
    m.add(tube([bell_c + P(0, 9, 0), bell_c + P(0, 10.8, 0)], [1.6, 1.0], n=6), 1, 'chrome')
    m.add(tube([bell_c + P(6, 1, -2), bell_c + P(11, 2, -6)], 1.2, n=5), 1, 'spring')
    # Little chrome bullet front lamp on fork-crown bracket (clears mudguard cleanly)
    brk = smooth_path([FC + P(0, 0, 5), P(0, 297, 180), P(0, 303, 193)], per=2)
    m.add(tube(brk, 1.9, n=5, squash=([1, 0, 0], 0.55)), 1, 'cast')
    lc = P(0, 313, 195)
    lamp_p = [(-15, 0), (-12, 4.2), (-6, 7.8), (2, 9.8), (8, 10.2), (10, 9.8), (10, 0)]
    m.add(solid_lathe(lamp_p, lc, np.array([0, 0, 1]), n=14), 1, 'chrome', crease=55.0)
    lens_p = [(9.4, 0), (9.4, 8.8), (11.2, 8.0), (12.2, 4.5), (12.5, 0)]
    m.add(solid_lathe(lens_p, lc, np.array([0, 0, 1]), n=14), 1, 'enamel', crease=55.0)
    m.add(box(lc + P(0, 9.6, 9.5), [10.0, 1.4, 5.0], 0.0), 1, 'chrome')
    m.add(tube([lc + P(0, 9.5, 0), lc + P(0, 12.2, 0)], 1.4, n=5), 1, 'cast')
    # Front (Bone 1) and Rear (Bone 0) brakes + sweeping brake cables (British: right=front, left=rear)
    add_caliper(m, FC + P(0, 1, 5), 174.0, 272.0, 1, front=True)
    add_caliper(m, P(0, 285, -138), -159.0, 265.0, 0, front=False)
    for pts, bn in (([P(75, 420, 145), P(44, 412, 174), P(16, 376, 182), P(9, 326, 172), P(8, 299, 168)], 1),
                    ([P(-75, 420, 145), P(-42, 410, 170), P(-14, 376, 160), P(-6, 350, 138)], 1),
                    ([P(-6, 350, 138), P(-5, 349, 40), P(-5, 348, -68), P(-10, 336, -104), P(-9, 304, -134)], 0)):
        m.add(tube(smooth_path(pts, per=3), 1.25, n=5), bn, 'rubber')
    for zg in (110, 28, -54):
        m.add(tube([P(-5, 348.5, zg - 2.5), P(-5, 348.5, zg + 2.5)], 1.9, n=6), 0, 'chrome')


def build():
    """Assemble and return the finalized mid-1990s English touring bicycle Mesh."""
    m = Mesh()
    add_wheel(m, FW, 2, is_rear=False)
    add_wheel(m, RW, 3, is_rear=True)
    add_frame(m)
    add_saddle(m)
    add_drivetrain(m)
    add_mudguards_and_rack(m)
    add_steer_assembly(m)
    return m.done()
