"""Original low-polygon 1990s English touring bicycle geometry.

Coordinate convention (matching geom.py):
    X right, Y down, Z forward; P(x, height, z) maps height above ground to -Y.

Bone hierarchy:
    0: Main diamond frame and fixed attachments (saddle, rear mudguard, touring rack,
       rear reflector, chain, rear brake, rear cable).
    1: Steering assembly (fork, quill stem, swept-back handlebars, leather grips,
       brake levers, front mudguard, front brake, headlamp, bell, front cable).
    2: Front wheel (12-sided open-centre tyre, pewter rim, hub, crossed spokes).
    3: Rear wheel (12-sided open-centre tyre, pewter rim, hub, crossed spokes, rear cog).
    4: Rotating crankset (spindle, chainring with spider, left/right crank arms and stubs).
    5: Right pedal platform (remains level).
    6: Left pedal platform (remains level).

Entry point:
    parts() -> generator yielding (bone_index, rgb_tuple, (V, F))
"""

import math
import numpy as np

from geom import P, box, grid, lathe, outward, tube, unit

# ---------------------------------------------------------------------------
# Palette: high-contrast indigo, warm brown leather, silver/pewter/steel
# ---------------------------------------------------------------------------
COL_INDIGO = (34, 52, 118)
COL_LEATHER = (128, 72, 36)
COL_SILVER = (198, 204, 212)
COL_PEWTER = (146, 152, 162)
COL_STEEL = (112, 118, 128)
COL_TYRE = (34, 36, 40)
COL_DARK = (54, 58, 64)
COL_LAMP = (246, 234, 172)
COL_REFLECTOR = (212, 34, 34)
COL_BRASS = (204, 172, 78)

# ---------------------------------------------------------------------------
# Fixed articulation landmarks (game units, absolute coordinates)
# ---------------------------------------------------------------------------
WHEEL_R = 146.0
FRONT_AXLE = P(0.0, 146.0, 223.0)
REAR_AXLE = P(0.0, 146.0, -223.0)
CRANK_CENTER = P(0.0, 131.0, -26.0)
PEDAL_R_CENTER = P(58.0, 131.0, 42.0)
PEDAL_L_CENTER = P(-58.0, 131.0, -94.0)
PEDAL_HALF = (19.0, 4.0, 13.0)
SADDLE_TOP = P(0.0, 382.0, -86.0)
HEAD_TOP = P(0.0, 348.0, 143.0)

# Steering axis runs from front axle upwards and backwards through HEAD_TOP
STEER_UP = unit(HEAD_TOP - FRONT_AXLE)
STEER_RIGHT = np.array([1.0, 0.0, 0.0])
STEER_FWD = unit(np.cross(STEER_UP, STEER_RIGHT))

# Key derived frame junctions
HEAD_BOT = HEAD_TOP - 50.0 * STEER_UP
FORK_CROWN = HEAD_TOP - 54.0 * STEER_UP
SEAT_TOP = P(0.0, 346.0, -77.5)
SEAT_CLUSTER = P(0.0, 340.0, -76.0)


# ---------------------------------------------------------------------------
# Low-polygon mesh helpers built on geom.py primitives and numpy
# ---------------------------------------------------------------------------
def _clean(V, F):
    """Ensure float64 vertices and int32/int64 triangle indices."""
    return np.asarray(V, dtype=float), np.asarray(F, dtype=int)


def _fan_cap_tris(V, ring_idx, outward_dir):
    """Triangulate a planar convex ring with (n - 2) outward-facing triangles."""
    i0 = ring_idx[0]
    tris = []
    for k in range(1, len(ring_idx) - 1):
        a, b, c = i0, ring_idx[k], ring_idx[k + 1]
        nrm = np.cross(V[b] - V[a], V[c] - V[a])
        if np.dot(nrm, outward_dir) < 0.0:
            tris.append((a, c, b))
        else:
            tris.append((a, b, c))
    return tris


def _ftube(path, r, n=5, cap0=False, cap1=False, squash=None):
    """Round tube along path with zero-extra-vertex polygon fan caps."""
    pts = np.asarray(path, dtype=float)
    V, F = tube(pts, r, n=n, caps=False, squash=squash)
    extra = []
    if cap0:
        extra.extend(_fan_cap_tris(V, list(range(n)), pts[0] - pts[1]))
    if cap1:
        base = (len(pts) - 1) * n
        extra.extend(_fan_cap_tris(V, list(range(base, base + n)), pts[-1] - pts[-2]))
    if extra:
        F = np.vstack([F, np.asarray(extra, dtype=int)])
    return _clean(V, F)


def _dome(base_center, axis_up, r, height, n=5):
    """Low-poly closed hemispherical/conical dome (e.g. bell or lamp lens)."""
    ax = unit(axis_up)
    ref = np.array([1.0, 0.0, 0.0]) if abs(ax[0]) < 0.9 else np.array([0.0, 1.0, 0.0])
    u = unit(np.cross(ax, ref))
    v = np.cross(ax, u)
    ang = np.linspace(0.0, 2.0 * math.pi, n, endpoint=False)
    base = np.asarray(base_center, float)
    ring = base + r * (np.cos(ang)[:, None] * u + np.sin(ang)[:, None] * v)
    apex = base + ax * height
    V = np.vstack([ring, apex[None, :]])
    F_side = np.asarray([(i, (i + 1) % n, n) for i in range(n)], dtype=int)
    f0 = F_side[0]
    nrm0 = np.cross(V[f0[1]] - V[f0[0]], V[f0[2]] - V[f0[0]])
    if np.dot(nrm0, V[f0].mean(axis=0) - base) < 0.0:
        F_side = F_side[:, ::-1]
    F_cap = np.asarray(_fan_cap_tris(V, list(range(n)), -ax), dtype=int)
    return _clean(*outward((V, np.vstack([F_side, F_cap]))))


def _loft(rings, cap0_dir, cap1_dir):
    """Closed multi-ring loft with consistent outward side and fan-cap winding."""
    V, F_side = grid(rings, closed=True, cap0=False, cap1=False)
    n = len(rings[0])
    mid0 = 0.5 * (rings[0].mean(axis=0) + rings[1].mean(axis=0))
    f0 = F_side[0]
    nrm0 = np.cross(V[f0[1]] - V[f0[0]], V[f0[2]] - V[f0[0]])
    if np.dot(nrm0, V[f0].mean(axis=0) - mid0) < 0.0:
        F_side = F_side[:, ::-1]
    last = (len(rings) - 1) * n
    caps = _fan_cap_tris(V, list(range(n)), cap0_dir)
    caps.extend(_fan_cap_tris(V, list(range(last, last + n)), cap1_dir))
    return _clean(*outward((V, np.vstack([F_side, np.asarray(caps, dtype=int)]))))


def _rot_frame(right, up, fwd):
    """3x3 rotation matrix mapping local (+X, -Y_up, +Z) to (right, up, fwd)."""
    # box() uses local y down, so local +Y maps to -up
    return np.column_stack([unit(right), -unit(up), unit(fwd)])


def _mudguard_arc(center, r_in, r_out, half_w, deg_start, deg_end, segs):
    """Closed 3-point arched mudguard shell around the X axis.

    Angles are measured in degrees from straight up (+H), positive forward (+Z),
    negative backward (-Z).
    """
    profile = [(-half_w, r_in), (0.0, r_out), (half_w, r_in)]
    # In geom.lathe around axis [1, 0, 0]:
    # u = unit(cross([1,0,0], [0,1,0])) = [0, 0, 1] (+Z forward)
    # v = cross([1,0,0], [0,0,1]) = [0, -1, 0] (+H upward)
    # Therefore angle a=0 is +Z, a=pi/2 is +H (straight up).
    a0 = math.pi / 2.0 - math.radians(deg_end)
    sweep = math.radians(deg_end - deg_start)
    V, F_side = lathe(profile, center, [1.0, 0.0, 0.0], n=segs, closed=True, start=a0, sweep=sweep)
    m = segs + 1
    # Orient side faces outward relative to the first cross-section centroid
    sec_mid = (V[0] + V[m] + V[2 * m] + V[1] + V[m + 1] + V[2 * m + 1]) / 6.0
    f0 = F_side[0]
    nrm0 = np.cross(V[f0[1]] - V[f0[0]], V[f0[2]] - V[f0[0]])
    if np.dot(nrm0, V[f0].mean(axis=0) - sec_mid) < 0.0:
        F_side = F_side[:, ::-1]
    # Outward end-cap normals along the arc tangents at start (a0) and end (a0 + sweep)
    t0 = np.array([0.0, math.cos(a0), math.sin(a0)])       # -tangent at a0
    a1 = a0 + sweep
    t1 = np.array([0.0, -math.cos(a1), -math.sin(a1)])     # +tangent at a1
    caps = _fan_cap_tris(V, [0, m, 2 * m], t0)
    caps.extend(_fan_cap_tris(V, [segs, m + segs, 2 * m + segs], t1))
    return _clean(*outward((V, np.vstack([F_side, np.asarray(caps, dtype=int)]))))


# ---------------------------------------------------------------------------
# Bone 0: Main diamond frame and fixed attachments
# ---------------------------------------------------------------------------
def _frame_parts():
    """Classic English diamond steel frame tubes, BB shell, stays, dropouts."""
    # Main diamond tubes (radius ~6, round 5-sided cross-section)
    yield (0, COL_INDIGO, _ftube([HEAD_BOT, HEAD_TOP], 7.5, n=5, cap0=True, cap1=True))
    yield (0, COL_INDIGO, _ftube([HEAD_TOP - 8.0 * STEER_UP, SEAT_CLUSTER], 6.0, n=5))
    yield (0, COL_INDIGO, _ftube([HEAD_BOT + 9.0 * STEER_UP, CRANK_CENTER], 6.2, n=5))
    yield (0, COL_INDIGO, _ftube([CRANK_CENTER, SEAT_TOP], 6.2, n=5, cap1=True))

    # Bottom bracket shell
    yield (0, COL_INDIGO, _ftube(
        [CRANK_CENTER + [-14.0, 0.0, 0.0], CRANK_CENTER + [14.0, 0.0, 0.0]],
        9.0, n=5, cap0=True, cap1=True
    ))

    # Paired chainstays and seatstays converging cleanly onto rear axle ends
    for side in (-1.0, 1.0):
        drop = REAR_AXLE + np.array([side * 19.5, 0.0, 0.0])
        bb_stay = CRANK_CENTER + np.array([side * 9.0, 0.0, 0.0])
        seat_stay = SEAT_CLUSTER + np.array([side * 6.0, 6.0, 0.0])
        yield (0, COL_INDIGO, _ftube([bb_stay, drop], 4.0, n=3))
        yield (0, COL_INDIGO, _ftube([seat_stay, drop], 3.6, n=3))


def _saddle_parts():
    """Seatpost, dark steel rails/clamp, and slim swept-back brown leather saddle."""
    # Seatpost continuing along seat-tube line up to saddle clamp
    seat_dir = unit(SEAT_TOP - CRANK_CENTER)
    post_bot = SEAT_TOP - 4.0 * seat_dir
    post_top = SEAT_TOP + 26.0 * seat_dir
    yield (0, COL_PEWTER, _ftube([post_bot, post_top], 4.2, n=4))

    # Under-saddle clamp and rail spine tucked into saddle underside
    yield (0, COL_DARK, _ftube([P(0.0, 370.0, -64.0), P(0.0, 370.0, -108.0)], 5.0, n=4))

    # Sculpted 3-station slim swept-back leather saddle (top hits P(0, 382, -86))
    stations = [
        (-40.0, 6.5, 379.0, 373.0),    # slim tapered forward nose
        (-86.0, 15.0, 382.0, 371.0),   # mid deck at exact saddle top landmark
        (-126.0, 23.0, 383.5, 372.5),  # flared swept-back British touring tail
    ]
    rings = []
    for z, w, top, bot in stations:
        rings.append(np.array([
            P(0.0, top, z),
            P(w * 0.85, top - 2.5, z),
            P(w, bot, z),
            P(0.0, bot + 1.0, z),
            P(-w, bot, z),
            P(-w * 0.85, top - 2.5, z),
        ]))
    yield (0, COL_LEATHER, _loft(rings, np.array([0.0, 0.0, 1.0]), np.array([0.0, 0.0, -1.0])))


def _rear_attachments_parts():
    """Rear mudguard, stays, touring rack, red reflector, chain, rear brake & cable."""
    # Full-length practical silver rear mudguard hugging the 12-sided wheel
    yield (0, COL_SILVER, _mudguard_arc(REAR_AXLE, 149.0, 154.5, 8.2, -96.0, 54.0, segs=5))
    for side in (-1.0, 1.0):
        drop = REAR_AXLE + np.array([side * 19.5, 0.0, 0.0])
        tail = P(side * 8.0, 142.0, -371.0)
        yield (0, COL_SILVER, _ftube([drop, tail], 1.8, n=3))

    # Classic British pewter touring rack above rear mudguard
    rack_h = 314.0
    rack_w = 21.0
    z_front, z_rear = -142.0, -290.0
    for side in (-1.0, 1.0):
        x = side * rack_w
        yield (0, COL_PEWTER, _ftube(
            [P(x, rack_h, z_front), P(x, rack_h, z_rear)],
            2.8, n=3, cap0=True, cap1=True
        ))
        # Rear vertical support leg to rear dropout
        yield (0, COL_PEWTER, _ftube(
            [P(x, rack_h, -268.0), REAR_AXLE + np.array([side * 19.5, 0.0, 0.0])],
            2.5, n=3
        ))
        # Front stay to seatstay
        yield (0, COL_PEWTER, _ftube(
            [P(x, rack_h, -146.0), P(side * 10.0, 286.0, -112.0)],
            2.4, n=3
        ))
    # Front and rear rack crossbars
    for z_bar in (z_front - 3.0, z_rear + 3.0):
        yield (0, COL_PEWTER, _ftube([P(-rack_w, rack_h, z_bar), P(rack_w, rack_h, z_bar)], 2.8, n=3))

    # Vivid red rear reflector mounted on back of touring rack
    yield (0, COL_REFLECTOR, _clean(*box(P(0.0, rack_h - 1.0, z_rear - 5.0), (14.0, 15.0, 7.0))))

    # Drive chain (upper and lower taut runs on right side)
    yield (0, COL_DARK, _ftube([P(19.0, 131.0 + 30.0, -26.0), P(15.0, 146.0 + 14.0, -223.0)], 2.4, n=3))
    yield (0, COL_DARK, _ftube([P(19.0, 131.0 - 30.0, -26.0), P(15.0, 146.0 - 14.0, -223.0)], 2.4, n=3))

    # Rear brake caliper at seatstay bridge and top-tube rear brake cable
    yield (0, COL_PEWTER, _clean(*box(P(0.0, 290.0, -112.0), (22.0, 12.0, 10.0))))
    yield (0, COL_DARK, _ftube([P(4.0, 346.0, 135.0), P(4.0, 345.0, -72.0)], 1.8, n=3))


# ---------------------------------------------------------------------------
# Bone 1: Steering assembly (fork, stem, bars, grips, mudguard, brake, lamp, bell)
# ---------------------------------------------------------------------------
def _steer_parts():
    """Front fork, stem, swept-back handlebars, leather grips, mudguard, lamp, bell."""
    # Fork crown aligned with raked steering axis
    crown_rot = _rot_frame(STEER_RIGHT, STEER_UP, STEER_FWD)
    yield (1, COL_INDIGO, _clean(*box(FORK_CROWN, (32.0, 9.0, 13.0), rot=crown_rot)))

    # Gently raked touring fork blades from crown down to front axle dropouts
    for side in (-1.0, 1.0):
        lat = np.array([side * 14.0, 0.0, 0.0])
        p0 = FORK_CROWN + lat
        p1 = FORK_CROWN - 95.0 * STEER_UP - 8.0 * STEER_FWD + lat
        p2 = FRONT_AXLE + lat
        yield (1, COL_INDIGO, _ftube([p0, p1, p2], [4.5, 4.0, 3.2], n=4, cap1=True))

    # Classic L-shaped quill stem rising along steering axis then forward to bar clamp
    stem_bot = HEAD_TOP - 4.0 * STEER_UP
    stem_bend = HEAD_TOP + 62.0 * STEER_UP
    bar_clamp = P(0.0, 410.0, 150.0)
    yield (1, COL_PEWTER, _ftube([stem_bot, stem_bend, bar_clamp], 4.8, n=4, cap1=True))

    # Gently rising, swept-back classic English roadster handlebar
    bar_pts = [
        P(-80.0, 425.0, 134.0),
        P(-44.0, 418.0, 150.0),
        bar_clamp,
        P(44.0, 418.0, 150.0),
        P(80.0, 425.0, 134.0),
    ]
    yield (1, COL_PEWTER, _ftube(bar_pts, 4.2, n=4))

    # Brown leather grips: centred at P(+/-106, 425, 126), span |x| = 80..134
    for side in (-1.0, 1.0):
        g0 = P(side * 80.0, 425.0, 134.0)
        g1 = P(side * 134.0, 425.0, 118.0)
        yield (1, COL_LEATHER, _ftube([g0, g1], 6.8, n=5, cap0=True, cap1=True))

        # Sleek brake lever angled beneath the bar near grip root
        l0 = P(side * 72.0, 419.0, 143.0)
        l1 = P(side * 112.0, 414.0, 133.0)
        yield (1, COL_PEWTER, _ftube([l0, l1], [3.2, 2.2], n=3, cap0=True, cap1=True))

    # Full-wrap practical silver front mudguard hugging the 12-sided wheel + stays
    yield (1, COL_SILVER, _mudguard_arc(FRONT_AXLE, 149.0, 154.5, 8.2, -96.0, 36.0, segs=5))
    for side in (-1.0, 1.0):
        drop = FRONT_AXLE + np.array([side * 14.0, 0.0, 0.0])
        tail = P(side * 8.0, 134.0, 76.0)
        yield (1, COL_SILVER, _ftube([drop, tail], 1.8, n=3))

    # Front caliper brake mounted in front of fork crown
    brake_pos = FORK_CROWN - 6.0 * STEER_UP + 11.0 * STEER_FWD
    yield (1, COL_PEWTER, _clean(*box(brake_pos, (22.0, 12.0, 10.0), rot=crown_rot)))

    # Classic chrome bullet front headlamp with warm glowing lens & bracket
    lamp_back = P(0.0, 319.0, 173.0)
    lamp_front = P(0.0, 319.0, 195.0)
    yield (1, COL_DARK, _ftube([FORK_CROWN + [0.0, -2.0, 4.0], P(0.0, 316.0, 184.0)], 2.5, n=3))
    yield (1, COL_SILVER, _ftube([lamp_back, lamp_front], [5.5, 10.5], n=5, cap0=True))
    yield (1, COL_LAMP, _dome(lamp_front, [0.0, 0.0, 1.0], 10.5, 4.5, n=5))

    # Classic brass dome bicycle bell mounted atop right handlebar bend
    yield (1, COL_BRASS, _dome(P(54.0, 424.0, 146.0), [0.0, -1.0, 0.0], 7.5, 9.0, n=5))

    # Graceful 2-segment curved front brake cable from right lever to front caliper
    yield (1, COL_DARK, _ftube([
        P(68.0, 417.0, 144.0),
        P(26.0, 360.0, 168.0),
        brake_pos + [6.0, 0.0, 0.0],
    ], 1.8, n=3))


# ---------------------------------------------------------------------------
# Bones 2 & 3: Wheels (12-sided tyres with hole, pewter rims, crossed spokes)
# ---------------------------------------------------------------------------
def _wheel_parts(bone, center, hub_half_w, include_cog=False):
    """Build a complete open-centre spoked wheel with 12-sided tyre and rim."""
    n_seg = 12
    axis = [1.0, 0.0, 0.0]

    # Rolling tyre (outer radius 146, radial thickness ~9, open centre)
    tyre_prof = [(-5.5, 136.5), (0.0, WHEEL_R), (5.5, 136.5)]
    yield (bone, COL_TYRE, _clean(*outward(lathe(tyre_prof, center, axis, n=n_seg, closed=True))))

    # Pewter V-section rim seated cleanly inside the tyre bead
    rim_prof = [(-4.5, 137.5), (0.0, 128.0), (4.5, 137.5)]
    yield (bone, COL_PEWTER, _clean(*outward(lathe(rim_prof, center, axis, n=n_seg, closed=True))))

    # Turned steel wheel hub
    h0 = center + np.array([-hub_half_w, 0.0, 0.0])
    h1 = center + np.array([hub_half_w, 0.0, 0.0])
    yield (bone, COL_STEEL, _ftube([h0, h1], 10.0, n=5, cap0=True, cap1=True))

    # 8 crossed chunky tangential spokes (4 CCW from left flange, 4 CW from right flange)
    r_hub = 9.0
    r_rim = 130.0
    flange_x = hub_half_w - 3.0
    twist = math.radians(75.0)
    for k in range(4):
        # Left flange leading spoke
        a_rim = k * (math.pi / 2.0)
        a_hub = a_rim + twist
        p_hub = center + np.array([-flange_x, -r_hub * math.sin(a_hub), r_hub * math.cos(a_hub)])
        p_rim = center + np.array([0.0, -r_rim * math.sin(a_rim), r_rim * math.cos(a_rim)])
        yield (bone, COL_STEEL, _ftube([p_hub, p_rim], 2.2, n=3))

        # Right flange trailing spoke (offset 45 deg so every spoke crosses two neighbours)
        b_rim = a_rim + math.pi / 4.0
        b_hub = b_rim - twist
        q_hub = center + np.array([flange_x, -r_hub * math.sin(b_hub), r_hub * math.cos(b_hub)])
        q_rim = center + np.array([0.0, -r_rim * math.sin(b_rim), r_rim * math.cos(b_rim)])
        yield (bone, COL_STEEL, _ftube([q_hub, q_rim], 2.2, n=3))

    # Rear wheel sprocket / freewheel cog on right side
    if include_cog:
        c0 = center + np.array([12.0, 0.0, 0.0])
        c1 = center + np.array([17.0, 0.0, 0.0])
        yield (bone, COL_STEEL, _ftube([c0, c1], 15.0, n=5, cap0=True, cap1=True))


# ---------------------------------------------------------------------------
# Bone 4: Rotating crankset & crank arms
# ---------------------------------------------------------------------------
def _crankset_parts():
    """Crank spindle, open spider chainring, and horizontal crank arms at rest."""
    # Crank spindle through bottom bracket
    yield (4, COL_STEEL, _ftube(
        [CRANK_CENTER + [-25.0, 0.0, 0.0], CRANK_CENTER + [25.0, 0.0, 0.0]],
        4.5, n=3
    ))

    # Right crank arm forward to right pedal (+Z) and left crank arm backward (-Z)
    yield (4, COL_PEWTER, _clean(*box(P(26.0, 131.0, 8.0), (6.0, 10.0, 78.0))))
    yield (4, COL_PEWTER, _clean(*box(P(-26.0, 131.0, -60.0), (6.0, 10.0, 78.0))))

    # Short horizontal pedal axle stubs reaching inner edge of pedal platforms
    yield (4, COL_STEEL, _ftube([P(26.0, 131.0, 42.0), P(41.0, 131.0, 42.0)], 2.6, n=3))
    yield (4, COL_STEEL, _ftube([P(-26.0, 131.0, -94.0), P(-41.0, 131.0, -94.0)], 2.6, n=3))

    # Open-centre bevelled chainring on right side with 3 spider arms (4th aligned with right crank)
    ring_prof = [(17.5, 25.0), (20.5, 25.0), (19.0, 32.0)]
    yield (4, COL_PEWTER, _clean(*outward(lathe(ring_prof, CRANK_CENTER, [1.0, 0.0, 0.0], n=8, closed=True))))
    for deg in (90.0, 180.0, 270.0):
        rad = math.radians(deg)
        p0 = CRANK_CENTER + np.array([19.0, -4.0 * math.sin(rad), 4.0 * math.cos(rad)])
        p1 = CRANK_CENTER + np.array([19.0, -26.0 * math.sin(rad), 26.0 * math.cos(rad)])
        yield (4, COL_PEWTER, _ftube([p0, p1], 2.8, n=3))


# ---------------------------------------------------------------------------
# Bones 5 & 6: Level pedal platforms
# ---------------------------------------------------------------------------
def _pedal_parts(bone, center):
    """Compact touring pedal platform matching exact half extents (19, 4, 13)."""
    sx, sy, sz = (2.0 * h for h in PEDAL_HALF)
    yield (bone, COL_TYRE, _clean(*box(center, (sx, sy, sz))))


# ---------------------------------------------------------------------------
# Public generator entry point
# ---------------------------------------------------------------------------
def parts():
    """Yield (bone_index, rgb_tuple, (V, F)) for every part of the bicycle."""
    yield from _frame_parts()
    yield from _saddle_parts()
    yield from _rear_attachments_parts()
    yield from _steer_parts()
    yield from _wheel_parts(2, FRONT_AXLE, hub_half_w=13.0, include_cog=False)
    yield from _wheel_parts(3, REAR_AXLE, hub_half_w=19.0, include_cog=True)
    yield from _crankset_parts()
    yield from _pedal_parts(5, PEDAL_R_CENTER)
    yield from _pedal_parts(6, PEDAL_L_CENTER)
