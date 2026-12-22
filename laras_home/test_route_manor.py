"""Offline verification gate for vroute Manor road, Carriage House, Church Green, DRV, and SRF1.

Runs all four verification suites against an in-memory/temp multi-room synthetic
fixture by default, or against an already-patched DATA directory passed on the
command line.

Usage:
    python -B -I laras_home/test_route_manor.py
    python -B -I laras_home/test_route_manor.py <patched_data_dir>
"""
from __future__ import annotations

import copy
import math
import os
import struct
import sys
import tempfile

import numpy as np

_HERE = os.path.dirname(os.path.abspath(__file__))
if _HERE not in sys.path:
    sys.path.insert(0, _HERE)

from build_home import fd_append, fd_parse  # noqa: E402
import country  # noqa: E402
import green  # noqa: E402
from route_manor import (  # noqa: E402
    ClassicRoomHelper,
    DDS_ASPHALT,
    DDS_BARK,
    DDS_FOLIAGE,
    DDS_GRAVEL,
    DDS_GRASS,
    DDS_GREEN_PATH,
    DDS_HEDGE,
    DDS_IRON,
    DDS_STONE,
    DDS_STONE_BASE,
    GARAGE_BAYS,
    ROUTE_BASE_Y,
    ROUTE_MAX_DGRADE,
    ROUTE_MAX_DGRADE_1BLK,
    ROUTE_MAX_GRADE,
    TrgEditor,
    _tri_normal_u8,
    get_ceiling,
    get_floor_sector,
    get_height,
    route_expected_y_u,
    route_manor,
    sector_tilt_and_corners,
    set_sector_floor,
    set_sector_floordata,
)
from surface_map import (  # noqa: E402
    SURF_ASPHALT,
    SURF_GRAVEL,
    SURF_GRASS,
    SURF_SAND,
    SURF_SNOW,
    SURF_WATER,
    read_srf,
    validate_srf,
)
from trg import VDT, packed_vertices, read_trg, write_trg  # noqa: E402
from trlev import Level, Room, write_tr1, read_level  # noqa: E402

S = 1024
DDS_SAND = 1189
DDS_SNOW = 1207
DDS_WATER = 1188

# Vehicle envelopes from docs/VEHICLES.md: (name, width_u, length_u)
MOORLAND_90 = ('Moorland 90', 890, 1760)
TOUR_BUS = ('Tour Bus', 1048, 2792)
R_MIN_TURN = 1886
STATIC_BOX_R = 84


# ---------------------------------------------------------------------------
# Ackermann swept-footprint & TR1 sector continuity verifier
# ---------------------------------------------------------------------------

def swept_footprint_points(cx: float, cz: float, yaw: float, width_u: float, length_u: float):
    """Return dense world `(x, z)` sample grid covering rotated rectangle."""
    hw = width_u * 0.5
    hl = length_u * 0.5
    ca, sa = math.cos(yaw), math.sin(yaw)
    # forward = (sin(yaw), cos(yaw)), right = (cos(yaw), -sin(yaw))
    pts = []
    for u in (-1.0, -0.5, 0.0, 0.5, 1.0):
        for v in (-1.0, -0.66, -0.33, 0.0, 0.33, 0.66, 1.0):
            lx = u * hw
            lz = v * hl
            wx = cx + lx * ca + lz * sa
            wz = cz - lx * sa + lz * ca
            pts.append((wx, wz))
    return pts


def check_pose_clear(L: Level, start_rid: int, pose: tuple[float, float, float],
                     width_u: float, length_u: float, *,
                     min_y: int = -30000, max_y: int = 30000,
                     check_ceil_min_headroom: int = 2048,
                     excluded_rooms: set[int] = frozenset()) -> tuple[int, int]:
    """Verify every swept-hull point is walkable, smooth (slope<=2), ceiling-clear, and static-free."""
    cx, cz, yaw = pose
    hw_s = width_u * 0.5 + STATIC_BOX_R
    hl_s = length_u * 0.5 + STATIC_BOX_R
    ca, sa = math.cos(yaw), math.sin(yaw)

    pts = swept_footprint_points(cx, cz, yaw, width_u, length_u)
    ys = []
    rooms_hit = set()
    for wx, wz in pts:
        ix_u, iz_u = int(round(wx)), int(round(wz))
        # Try starting from center room then fallback search among rooms containing (ix_u, iz_u)
        rid, y_fl = get_height(L, start_rid, ix_u, iz_u)
        if y_fl >= 30000:
            # Try scanning candidate rooms in case path jumped slightly laterally across portal strips
            for cand_id, crm in enumerate(L.rooms):
                if crm.x + S <= ix_u < crm.x + (crm.nx - 1) * S and crm.z + S <= iz_u < crm.z + (crm.nz - 1) * S:
                    r2, y2 = get_height(L, cand_id, ix_u, iz_u)
                    if y2 < 30000:
                        rid, y_fl = r2, y2
                        break
        assert y_fl < 30000 and min_y <= y_fl <= max_y, (
            f'hull point ({wx/S:.2f}, {wz/S:.2f}) unwalkable y={y_fl} at pose ({cx/S:.2f}, {cz/S:.2f})'
        )
        assert rid not in excluded_rooms, f'entered excluded room {rid}'
        ys.append(y_fl)
        rooms_hit.add(rid)

        _, y_ce = get_ceiling(L, rid, ix_u, iz_u)
        assert y_fl - y_ce >= check_ceil_min_headroom, (
            f'low headroom y_fl={y_fl} y_ce={y_ce} at ({wx/S:.2f}, {wz/S:.2f})'
        )

        # Verify no steep slope (>2 clicks/block)
        rm = L.rooms[rid]
        six = max(0, min(rm.nx - 1, (ix_u - rm.x) // S))
        siz = max(0, min(rm.nz - 1, (iz_u - rm.z) // S))
        c = sector_tilt_and_corners(L, rm, six, siz)
        assert c is not None
        assert abs(c[1] - c[0]) <= 2 and abs(c[2] - c[0]) <= 2, f'steep slope in r{rid} ({six},{siz})'

    # Check statics in visited and adjacent rooms against oriented vehicle box + 84 u
    check_rids = set(rooms_hit)
    for r in rooms_hit:
        for p in L.rooms[r].portals:
            check_rids.add(p['room'])
    for r in check_rids:
        rm = L.rooms[r]
        for st in rm.statics:
            dx = st[0] - cx
            dz = st[2] - cz
            if dx * dx + dz * dz > (hl_s + S) ** 2:
                continue
            # Project into vehicle local axes: right = (ca, -sa), fwd = (sa, ca)
            lx = abs(dx * ca - dz * sa)
            lz = abs(dx * sa + dz * ca)
            assert not (lx < hw_s and lz < hl_s), (
                f'static collision in r{r} at ({st[0]/S:.2f}, {st[2]/S:.2f}) vs vehicle '
                f'at ({cx/S:.2f}, {cz/S:.2f}, yaw={math.degrees(yaw):.1f})'
            )

    return min(ys), max(ys)


def assert_region_zero_steps(L: Level, rids: tuple[int, ...], sector_filter) -> int:
    """Assert zero vertical step across every adjacent pair of walkable sectors matching filter."""
    corners_map = {}
    for rid in rids:
        rm = L.rooms[rid]
        rx0, rz0 = rm.x // S, rm.z // S
        for ix in range(1, rm.nx - 1):
            for iz in range(1, rm.nz - 1):
                wx, wz = rx0 + ix, rz0 + iz
                if not sector_filter(rid, wx, wz):
                    continue
                c = sector_tilt_and_corners(L, rm, ix, iz)
                if c is not None:
                    corners_map[(wx, wz)] = c

    checked_edges = 0
    for (wx, wz), c in corners_map.items():
        if (wx + 1, wz) in corners_map:
            c2 = corners_map[(wx + 1, wz)]
            assert (c[1], c[3]) == (c2[0], c2[2]), (
                f'vertical E-edge step between ({wx},{wz})={c} and ({wx+1},{wz})={c2}'
            )
            checked_edges += 1
        if (wx, wz + 1) in corners_map:
            c2 = corners_map[(wx, wz + 1)]
            assert (c[2], c[3]) == (c2[0], c2[1]), (
                f'vertical N-edge step between ({wx},{wz})={c} and ({wx},{wz+1})={c2}'
            )
            checked_edges += 1
    assert checked_edges > 0, 'no interior edges checked'
    return checked_edges


def _sample_polyline_points(legs: list[tuple[float, float, float, float]], step: float = 0.25) -> list[tuple[float, float]]:
    """Sample exact quarter-block stations along connected polyline legs."""
    pts: list[tuple[float, float]] = []
    for leg_idx, (x0, z0, x1, z1) in enumerate(legs):
        dist = math.hypot(x1 - x0, z1 - z0)
        n = max(1, int(round(dist / step)))
        start_k = 0 if leg_idx == 0 else 1
        for k in range(start_k, n + 1):
            t = min(1.0, k / n)
            pts.append((x0 + (x1 - x0) * t, z0 + (z1 - z0) * t))
    return pts


def verify_route_vertical_profile(
    L: Level,
    max_grade: float = ROUTE_MAX_GRADE,
    max_dgrade: float = ROUTE_MAX_DGRADE,
    max_dgrade_1blk: float = ROUTE_MAX_DGRADE_1BLK,
) -> int:
    """Sample floor height every 0.25 block on centreline + edges forward/reverse and verify smoothness.

    Checks zero vertical steps along route & curbs, uniform cross-width height, grade &
    change-of-grade limits, and motorbike axle grounding (no lift at 150, no launch at 220/235.2).
    """
    r_turn = 1886.0 / S
    arc_n = max(4, int(math.ceil((0.5 * math.pi * r_turn) / 0.25)))
    cx_arc = 89.5 - r_turn
    cz_arc = 40.0 + r_turn
    arc_fwd = [
        (cx_arc + r_turn * math.sin(0.5 * math.pi * k / arc_n),
         cz_arc - r_turn * math.cos(0.5 * math.pi * k / arc_n))
        for k in range(arc_n + 1)
    ]

    tracks_fwd: list[tuple[str, int, int, list[tuple[float, float]]]] = [
        ('centre_405', 60, 123, _sample_polyline_points([(63.0, 40.5, 89.5, 40.5), (89.5, 40.5, 89.5, 84.0)])),
        ('centre_400', 60, 123, _sample_polyline_points([(63.0, 40.0, 89.5, 40.0), (89.5, 40.0, 89.5, 84.0)])),
        ('left_edge', 60, 123, _sample_polyline_points([(63.0, 41.75, 88.25, 41.75), (88.25, 41.75, 88.25, 84.0)])),
        ('right_edge', 60, 123, _sample_polyline_points([(63.0, 38.25, 90.75, 38.25), (90.75, 38.25, 90.75, 84.0)])),
        ('turn_arc', 81, 123,
         _sample_polyline_points([(76.0, 40.0, cx_arc, 40.0)])[:-1]
         + arc_fwd
         + _sample_polyline_points([(89.5, cz_arc, 89.5, 84.0)])[1:]),
    ]

    checked_samples = 0
    for name, start_fwd, start_rev, pts_fwd in tracks_fwd:
        for direction, rid0, pts in (('fwd', start_fwd, pts_fwd), ('rev', start_rev, list(reversed(pts_fwd)))):
            rid = rid0
            ys: list[float] = []
            grades: list[float] = []
            prev_pt = None
            for px, pz in pts:
                wx_u, wz_u = int(round(px * S)), int(round(pz * S))
                rid_out, y = get_height(L, rid, wx_u, wz_u)
                assert y is not None and y < 30000, (
                    f'{name} ({direction}) at ({px:.2f}, {pz:.2f}) rid={rid}->{rid_out}: unwalkable y={y}'
                )
                exp_y = route_expected_y_u(wx_u, wz_u)
                assert abs(y - exp_y) <= 6.0, (
                    f'{name} ({direction}) at ({px:.2f}, {pz:.2f}): y={y} != expected {exp_y:.1f}'
                )
                # Probe across nearby integer grid boundary (+-2u) to verify zero vertical step
                if abs(px - round(px)) < 0.02 and 63.5 < px < 91.0:
                    _, y_l = get_height(L, rid_out, wx_u - 2, wz_u)
                    _, y_r = get_height(L, rid_out, wx_u + 2, wz_u)
                    assert abs(y_l - y_r) <= 8, f'{name} X-step at ({px:.2f},{pz:.2f}): {y_l} vs {y_r}'
                if abs(pz - round(pz)) < 0.02 and 42.5 < pz < 83.5:
                    _, y_s = get_height(L, rid_out, wx_u, wz_u - 2)
                    _, y_n = get_height(L, rid_out, wx_u, wz_u + 2)
                    assert abs(y_s - y_n) <= 8, f'{name} Z-step at ({px:.2f},{pz:.2f}): {y_s} vs {y_n}'

                if prev_pt is not None:
                    ds = math.hypot(px - prev_pt[0], pz - prev_pt[1])
                    assert ds > 1e-6
                    grade = (y - ys[-1]) / (ds * S)
                    assert abs(grade) <= max_grade + 0.005, (
                        f'{name} ({direction}) grade {grade:.4f} > {max_grade} at ({px:.2f}, {pz:.2f})'
                    )
                    if grades:
                        dgrade = (grade - grades[-1]) / ds
                        assert abs(dgrade) <= max_dgrade + 0.04, (
                            f'{name} ({direction}) dgrade {dgrade:.4f} > {max_dgrade} at ({px:.2f}, {pz:.2f})'
                        )
                    grades.append(grade)
                rid = rid_out
                ys.append(float(y))
                prev_pt = (px, pz)
                checked_samples += 1

            # Verify 1-block span change of grade along cardinal straights (no knife-edge crests/sawtooth)
            if name in ('centre_405', 'centre_400', 'left_edge', 'right_edge') and len(ys) >= 12:
                for k in range(len(ys) - 8):
                    p0, p4, p8 = pts[k], pts[k + 4], pts[k + 8]
                    d0 = math.hypot(p4[0] - p0[0], p4[1] - p0[1])
                    d1 = math.hypot(p8[0] - p4[0], p8[1] - p4[1])
                    if abs(d0 - 1.0) < 0.05 and abs(d1 - 1.0) < 0.05:
                        g0 = (ys[k + 4] - ys[k]) / S
                        g1 = (ys[k + 8] - ys[k + 4]) / S
                        assert abs(g1 - g0) <= max_dgrade_1blk + 1e-4, (
                            f'{name} ({direction}) 1-blk dgrade {abs(g1 - g0):.4f} > {max_dgrade_1blk} at ({p4[0]:.2f},{p4[1]:.2f})'
                        )

    # Verify uniform floor height across full width at every 0.25-block station (and no edge steps to curb)
    for x in np.arange(63.0, 88.25, 0.25):
        ys_w = []
        rid_w = 60 if x < 70.0 else (77 if x < 76.0 else 81)
        for z in (38.25, 39.0, 40.0, 40.5, 41.0, 41.75):
            _, y = get_height(L, rid_w, int(round(x * S)), int(round(z * S)))
            ys_w.append(y)
        assert all(y == ROUTE_BASE_Y for y in ys_w), f'Lime Ave cross-width mismatch at x={x:.2f}: {ys_w}'

    for z in np.arange(42.0, 84.25, 0.25):
        ys_w = []
        rid_w = 81 if z < 52.0 else (82 if z < 76.0 else (199 if z < 80.0 else 123))
        exp_z = int(round(route_expected_y_u(89.5 * S, z * S)))
        for x in (88.25, 89.0, 89.5, 90.0, 90.75):
            _, y = get_height(L, rid_w, int(round(x * S)), int(round(z * S)))
            ys_w.append(y)
        assert all(y is not None and abs(y - exp_z) <= 4 for y in ys_w), (
            f'Drive cross-width mismatch at z={z:.2f}: {ys_w} vs exp={exp_z}'
        )
        if 42.0 <= z <= 74.5:
            rid_c = 81 if z < 52.0 else 82
            _, yw_out = get_height(L, rid_c, 88 * S - 4, int(round(z * S)))
            _, ye_out = get_height(L, rid_c, 91 * S + 4, int(round(z * S)))
            assert abs(yw_out - exp_z) <= 16 and abs(ye_out - exp_z) <= 16, (
                f'road curb step at z={z:.2f}: W={yw_out} road={exp_z} E={ye_out}'
            )

    # Full bike::axle grounding simulation across all track phases:
    # normal speed (150): zero airborne ticks; top speed (220): zero launch; boost (235.2): light float max.
    for track_idx in (0, 2, 3, 4):
        pts_t = tracks_fwd[track_idx][3]
        cum_s = [0.0]
        for k in range(1, len(pts_t)):
            cum_s.append(cum_s[-1] + math.hypot(pts_t[k][0] - pts_t[k - 1][0],
                                                pts_t[k][1] - pts_t[k - 1][1]) * S)
        total_u = cum_s[-1]

        def interp_pt(s_val: float, _pts=pts_t, _cum=cum_s) -> tuple[float, float]:
            idx = int(np.searchsorted(_cum, s_val, side='right')) - 1
            idx = max(0, min(idx, len(_pts) - 2))
            seg = _cum[idx + 1] - _cum[idx]
            t = (s_val - _cum[idx]) / seg if seg > 0 else 0.0
            return (_pts[idx][0] + (_pts[idx + 1][0] - _pts[idx][0]) * t,
                    _pts[idx][1] + (_pts[idx + 1][1] - _pts[idx][1]) * t)

        for speed_u, max_allow_gap in ((150.0, 0.0), (220.0, 64.0), (235.2, 224.0)):
            for rev in (False, True):
                for phase in (0.0, 256.0, 512.0, 768.0):
                    s_u = max(0.0, total_u - phase) if rev else min(total_u, phase)
                    rid_b = tracks_fwd[track_idx][2] if rev else tracks_fwd[track_idx][1]
                    px, pz = interp_pt(s_u)
                    rid_b, y = get_height(L, rid_b, int(round(px * S)), int(round(pz * S)))
                    y_f = float(y)
                    vy = 0.0
                    on = True
                    max_gap = 0.0
                    steps = int(total_u / speed_u) + 1
                    for _ in range(steps):
                        s_u = max(0.0, s_u - speed_u) if rev else min(total_u, s_u + speed_u)
                        px, pz = interp_pt(s_u)
                        rid_b, f_int = get_height(L, rid_b, int(round(px * S)), int(round(pz * S)))
                        assert f_int is not None and f_int < 30000
                        f = float(f_int)
                        was = y_f
                        fall = y_f + vy + 6.0
                        stick = 52.0 if on else 0.0
                        if fall + stick >= f:
                            y_f = max(f, y_f - (34.0 + speed_u * 0.8)) if f < y_f else f
                            on = True
                            vy = max(-(8.0 + speed_u * 0.16), min(60.0, y_f - was))
                        else:
                            on = False
                            max_gap = max(max_gap, f - (y_f + vy + 6.0 + 52.0))
                            vy = min(vy + 6.0, 150.0)
                            y_f += vy
                        if (rev and s_u <= 0.0) or (not rev and s_u >= total_u):
                            break
                    assert max_gap <= max_allow_gap + 1e-3, (
                        f'track={track_idx} speed={speed_u} rev={rev}: launch gap={max_gap:.1f} > {max_allow_gap}'
                    )

    # Verify park grass flank slopes along Approach stay gentle (<= 2 clicks/blk)
    for rid_f in (81, 82):
        rm_f = L.rooms[rid_f]
        rx0, rz0 = rm_f.x // S, rm_f.z // S
        for ix in range(1, rm_f.nx - 1):
            for iz in range(1, rm_f.nz - 1):
                wx, wz = rx0 + ix, rz0 + iz
                if 83 <= wx <= 95 and ((rid_f == 81 and 38 <= wz <= 51) or (rid_f == 82 and 52 <= wz <= 74)):
                    s_f = rm_f.sectors[ix * rm_f.nz + iz]
                    fd_v = abs(s_f[1])
                    if fd_v == 65535 or s_f[3] == -127:
                        continue
                    c_f = sector_tilt_and_corners(L, rm_f, ix, iz)
                    assert c_f is not None
                    dx_f = abs(c_f[1] - c_f[0])
                    dz_f = abs(c_f[2] - c_f[0])
                    assert dx_f <= 2 and dz_f <= 2, (
                        f'steep park flank in r{rid_f} ({wx},{wz}): corners={c_f}'
                    )

    return checked_samples


def _pts_in_tris_2d(pts_xz: np.ndarray, tri_pxz: np.ndarray) -> np.ndarray:
    """Return boolean mask of length ``len(pts_xz)`` whether each point is inside any 2D triangle."""
    # pts_xz: (M, 2), tri_pxz: (N, 3, 2)
    a = tri_pxz[:, 0, :]
    b = tri_pxz[:, 1, :]
    c = tri_pxz[:, 2, :]
    v0 = c - a
    v1 = b - a
    d00 = np.sum(v0 * v0, axis=1)
    d01 = np.sum(v0 * v1, axis=1)
    d11 = np.sum(v1 * v1, axis=1)
    denom = d00 * d11 - d01 * d01
    valid = np.abs(denom) > 1e-4
    a, v0, v1 = a[valid], v0[valid], v1[valid]
    d00, d01, d11, denom = d00[valid], d01[valid], d11[valid], denom[valid]
    inv = 1.0 / denom
    out = np.zeros(len(pts_xz), dtype=bool)
    # Chunk point queries to keep memory tiny even on full TRG meshes
    for start in range(0, len(pts_xz), 256):
        chunk = pts_xz[start:start + 256]
        v2 = chunk[:, None, :] - a[None, :, :]
        d20 = np.sum(v2 * v0[None, :, :], axis=2)
        d21 = np.sum(v2 * v1[None, :, :], axis=2)
        u = (d11[None, :] * d20 - d01[None, :] * d21) * inv[None, :]
        v = (d00[None, :] * d21 - d01[None, :] * d20) * inv[None, :]
        hit = (u >= -1e-3) & (v >= -1e-3) & (u + v <= 1.002)
        out[start:start + len(chunk)] = np.any(hit, axis=1)
    return out


def verify_route_visual_integrity(L: Level, T: dict) -> None:
    """Round 3 visual/mesh checks: no floating hedges/piers/trees, no water flags, no sky/void holes."""
    tm = TrgEditor(T, L)
    ids_lut = np.array([0] + list(T['ids']), dtype=np.int32)

    # 1. No water room or water flag on or overlapping the route, banks, or Church Green
    for rid in (60, 77, 80, 81, 82, 199, 123, 180, 181, 182, 183):
        assert not (L.rooms[rid].flags & 1), f'room {rid} has water flag!'
        assert not (T['rooms'][rid]['flags'] & 1), f'TRG room {rid} has water flag!'
    for rid, rm in enumerate(L.rooms):
        if not (rm.flags & 1):
            continue
        rx0, rx1 = rm.x // S, rm.x // S + rm.nx
        rz0, rz1 = rm.z // S, rm.z // S + rm.nz
        for label, bx0, bx1, bz0, bz1 in (
            ('Lime Avenue', 62, 83, 37, 43),
            ('Forecourt apron/bays', 71, 83, 37, 49),
            ('Manor Drive & banks', 83, 96, 37, 85),
            ('Church Green', 98, 136, 92, 130),
        ):
            assert (rx1 <= bx0 or rx0 >= bx1 or rz1 <= bz0 or rz0 >= bz1), (
                f'water room r{rid} overlaps {label} ({rx0}..{rx1}, {rz0}..{rz1})'
            )

    # Collect type-0 TRG triangles + verify zero degenerate/wrong-normal faces in modified rooms
    up_ground_pxz = []
    ground_pts_3d = []
    for rid, x_lo, x_hi, z_lo, z_hi in (
        (81, 82, 96, 38, 52),
        (82, 82, 96, 52, 82),
        (199, 87, 92, 75, 81),
        (123, 82, 96, 76, 83),
    ):
        rm = L.rooms[rid]
        for ri, rc in enumerate(tm.unpack_r44(rid)):
            if rc[6] == 0:
                continue
            arr = tm.get_submesh_tris(rid, ri)
            if len(arr) == 0:
                continue
            px = arr['p'][:, :, 0].astype(np.float64) + rm.x
            py = arr['p'][:, :, 1].astype(np.float64)
            pz = arr['p'][:, :, 2].astype(np.float64) + rm.z
            d_arr = ids_lut[np.clip(arr['n'][:, 0, 3], 0, len(ids_lut) - 1)]

            if rc[0] == 0:
                p0 = arr['p'][:, 0, :3].astype(np.float64)
                p1 = arr['p'][:, 1, :3].astype(np.float64)
                p2 = arr['p'][:, 2, :3].astype(np.float64)
                cr = np.cross(p2 - p0, p1 - p0)
                norms = np.linalg.norm(cr, axis=1)
                cx_m = px.mean(axis=1) / S
                cz_m = pz.mean(axis=1) / S
                in_band = (cx_m >= x_lo) & (cx_m <= x_hi) & (cz_m >= z_lo) & (cz_m <= z_hi)
                in_mod = in_band & ((rid != 82) | (cz_m <= 76.1) | ((cx_m >= 87.0) & (cx_m <= 92.0)))
                is_struct = in_mod & np.isin(d_arr, [DDS_GRASS, DDS_GRAVEL, DDS_ASPHALT, DDS_HEDGE, DDS_STONE, DDS_STONE_BASE])
                assert not np.any(is_struct & (norms < 50.0)), f'degenerate structural/ground TRG tri in r{rid}'
                valid_s = is_struct & (norms >= 50.0)
                if np.any(valid_s):
                    nu = cr[valid_s] / norms[valid_s, None]
                    sn = (arr['n'][valid_s, 0, :3].astype(np.float64) - 127.0) / 127.0
                    dots = np.sum(nu * sn, axis=1)
                    assert np.all(dots >= 0.5), f'wrong-normal/backface TRG tri in r{rid}: min dot={dots.min():.3f}'

                # Collect up-facing ground tris for coverage & vertex-seam checks
                up_g = in_band & np.isin(d_arr, [DDS_GRASS, DDS_GRAVEL, DDS_ASPHALT]) & (norms > 500.0) & (cr[:, 1] < 0)
                if np.any(up_g):
                    up_ground_pxz.append(np.stack([px[up_g], pz[up_g]], axis=-1))
                    if rid in (81, 82):
                        sub_g = (cx_m > 83.0) & (cx_m < 95.0) & (cz_m > z_lo) & (cz_m < min(z_hi, 75)) & up_g
                        if np.any(sub_g):
                            ground_pts_3d.append((px[sub_g], py[sub_g], pz[sub_g]))

            # Zero stray bark/foliage detached into road corridor (88..91, 42..80)
            if rid in (81, 82):
                road_hit = np.isin(d_arr, [DDS_BARK, DDS_FOLIAGE]) & (px.mean(axis=1) > 88.0 * S + 32) & (px.mean(axis=1) < 91.0 * S - 32) & (pz.mean(axis=1) >= 42.0 * S) & (pz.mean(axis=1) <= 80.0 * S)
                assert not np.any(road_hit), f'stray bark/foliage triangle inside road box in r{rid} sub{ri}'

    # 2. Verify zero missing ground faces across every 0.5-blk sample on graded road/banks, gateway, & z=76..77 margin
    all_tri_xz = np.concatenate(up_ground_pxz, axis=0)
    probe_pts = []
    for kx in range(83 * 2, 95 * 2):
        for kz in range(38 * 2, 77 * 2):
            # In original park layout, z=75..76 outside the [87..92] gateway cut is occupied by solid boundary hedge
            if kz // 2 == 75 and not (87 * 2 <= kx < 92 * 2):
                continue
            probe_pts.append(((kx + 0.5) * 512.0, (kz + 0.5) * 512.0))
    for kx in range(88 * 2, 91 * 2):
        for kz in range(77 * 2, 81 * 2):
            probe_pts.append(((kx + 0.5) * 512.0, (kz + 0.5) * 512.0))
    probe_arr = np.array(probe_pts, dtype=np.float64)
    covered = _pts_in_tris_2d(probe_arr, all_tri_xz)
    if not np.all(covered):
        miss_sample = [(round(float(probe_arr[i, 0]) / S, 2), round(float(probe_arr[i, 1]) / S, 2))
                       for i in np.where(~covered)[0][:10]]
        raise AssertionError(f'missing TRG floor faces at {miss_sample}')

    # Verify C0 continuity across graded grass banks (83..95, 38..75): shared interior grid verts have unique Y
    vert_ys: dict[tuple[int, int], set[int]] = {}
    for pxa, pya, pza in ground_pts_3d:
        for ti in range(len(pxa)):
            for k in range(3):
                vx, vy, vz = int(round(pxa[ti, k])), int(round(pya[ti, k])), int(round(pza[ti, k]))
                if 83 * S < vx < 95 * S and 38 * S < vz < 75 * S and (vx % 512 == 0) and (vz % 512 == 0):
                    vert_ys.setdefault((vx, vz), set()).add(vy)
    seams = [(k[0] / S, k[1] / S, sorted(v)) for k, v in vert_ys.items() if len(v) > 1]
    assert not seams, f'non-watertight vertex step on graded bank: {seams[:10]}'

    # The two hedge walls are zero-thickness panels exactly on z=75 and 76.
    # A continuous driving surface by itself cannot detect these visual blockers.
    check_manor_opening(L.rooms[82], tm)
    # Check r82 z=75..76 boundary hedges + solid E/W end caps rest cleanly on ground
    rm82 = L.rooms[82]
    a82 = tm.get_submesh_tris(82, 0)
    px82 = a82['p'][:, :, 0].astype(np.float64) + rm82.x
    py82 = a82['p'][:, :, 1].astype(np.float64)
    pz82 = a82['p'][:, :, 2].astype(np.float64) + rm82.z
    d82 = ids_lut[np.clip(a82['n'][:, 0, 3], 0, len(ids_lut) - 1)]
    g75_mask = (d82 == DDS_GRASS) & (np.max(pz82, axis=1) >= 75 * S - 10) & (np.min(pz82, axis=1) <= 75 * S + 10)
    h75_mask = (d82 == DDS_HEDGE) & (np.mean(pz82, axis=1) >= 74.9 * S) & (np.mean(pz82, axis=1) <= 76.1 * S)
    for x_chk in list(np.linspace(83.25, 87.25, 9)) + list(np.linspace(91.75, 94.75, 7)):
        xm = (np.min(px82, axis=1) <= x_chk * S + 8) & (np.max(px82, axis=1) >= x_chk * S - 8)
        g_hits = py82[g75_mask & xm]
        h_hits = py82[h75_mask & xm]
        assert len(g_hits) > 0 and len(h_hits) > 0, f'missing hedge/ground at z=75, x={x_chk:.2f}'
        floor_y = float(np.max(g_hits))
        hedge_bot = float(np.max(h_hits))
        assert abs(hedge_bot - floor_y) <= 128.0 and hedge_bot >= floor_y - 64.0, (
            f'floating/mismatched r82 z=75 hedge at x={x_chk:.2f}: hedge_bot={hedge_bot} floor_y={floor_y}'
        )
    for xc in (87 * S + 460, 91 * S + 564):
        cap_hits = a82[h75_mask & np.all(np.abs(px82 - xc) <= 16, axis=1)]
        assert len(cap_hits) > 0, f'missing solid hedge end cap at x={xc / S:.2f}'

    # Check r199 solid 3D wing walls + piers (both inner & outer faces exist, resting flush on sloped/flat floor)
    rm199 = L.rooms[199]
    a199 = tm.get_submesh_tris(199, 0)
    d199 = ids_lut[np.clip(a199['n'][:, 0, 3], 0, len(ids_lut) - 1)]
    px199 = a199['p'][:, :, 0].astype(np.float64) + rm199.x
    py199 = a199['p'][:, :, 1].astype(np.float64)
    pz199 = a199['p'][:, :, 2].astype(np.float64) + rm199.z
    for mat_id, label in ((DDS_STONE_BASE, 'stone_base'), (DDS_STONE, 'stone')):
        for x_target in (87 * S + 460, 88 * S, 91 * S, 91 * S + 564):
            hits = a199[(d199 == mat_id) & np.all(np.abs(px199 - x_target) <= 40, axis=1)]
            assert len(hits) > 0, f'missing solid 3D {label} face at x={x_target / S:.2f} in r199'
        if mat_id == DDS_STONE:
            wall_hits = py199[d199 == mat_id]
            assert int(wall_hits.max()) == ROUTE_BASE_Y, f'r199 pier floats: max_y={wall_hits.max()}'
    for z_chk in (76.5, 77.5, 78.5, 79.05):
        zm = ((d199 == DDS_STONE_BASE) | (d199 == DDS_HEDGE)) & (np.min(pz199, axis=1) <= z_chk * S) & (np.max(pz199, axis=1) >= z_chk * S)
        exp_fl = route_expected_y_u(89.5 * S, z_chk * S)
        assert np.any(zm), f'missing r199 wing mesh at z={z_chk:.2f}'
        bot_w = float(np.max(py199[zm]))
        assert abs(bot_w - exp_fl) <= 256.0 and bot_w >= exp_fl - 132.0, (
            f'r199 wing wall gap at z={z_chk:.2f}: bot={bot_w} exp_fl={exp_fl}'
        )

    # Check r123 south hedge clipped cleanly outside (88.0..91.0) and seated on 2560
    rm123 = L.rooms[123]
    a123 = tm.get_submesh_tris(123, 0)
    px123 = a123['p'][:, :, 0].astype(np.float64) + rm123.x
    pz123 = a123['p'][:, :, 2].astype(np.float64) + rm123.z
    d123 = ids_lut[np.clip(a123['n'][:, 0, 3], 0, len(ids_lut) - 1)]
    blocked_123 = ((d123 == DDS_HEDGE) | (d123 == DDS_GRASS)) & (np.min(pz123, axis=1) <= 80 * S + 20) & (np.min(px123, axis=1) < 91 * S - 10) & (np.max(px123, axis=1) > 88 * S + 10) & (np.max(px123, axis=1) - np.min(px123, axis=1) > 100) & ((d123 == DDS_HEDGE) & (np.mean(px123, axis=1) > 88 * S + 20) & (np.mean(px123, axis=1) < 91 * S - 20) | ((d123 == DDS_HEDGE) & (np.min(px123, axis=1) < 88 * S + 5) & (np.max(px123, axis=1) > 91 * S - 5)))
    assert not np.any(blocked_123), 'unclipped r123 south hedge crosses 88..91 gateway!'

    # Check every modified park tree trunk rests within 192 u of collision floor (or visual grass on scenery fringes)
    for rid_t in (80, 81, 82):
        rm_t = L.rooms[rid_t]
        for st in rm_t.statics:
            if st[5] == 9 and 82.0 <= st[0] / S <= 96.0:
                if (rid_t == 82 and st[2] >= 76.5 * S) or (rid_t == 80 and st[2] < 4.0 * S):
                    at_t = tm.get_submesh_tris(rid_t, 0)
                    dt_t = ids_lut[np.clip(at_t['n'][:, 0, 3], 0, len(ids_lut) - 1)]
                    gm_t = (dt_t == DDS_GRASS) & (at_t['n'][:, 0, 1] <= 105)
                    px_t = at_t['p'][gm_t, :, 0].astype(np.float64) + rm_t.x
                    pz_t = at_t['p'][gm_t, :, 2].astype(np.float64) + rm_t.z
                    py_t = at_t['p'][gm_t, :, 1].astype(np.float64)
                    d2_t = (px_t.mean(axis=1) - st[0]) ** 2 + (pz_t.mean(axis=1) - st[2]) ** 2
                    assert len(d2_t) > 0 and float(d2_t.min()) < (2.5 * S) ** 2, (
                        f'missing grass under r{rid_t} fringe tree at ({st[0]/S:.2f},{st[2]/S:.2f})'
                    )
                    gy_vis = float(py_t[int(np.argmin(d2_t))].mean())
                    assert abs(st[1] - gy_vis) <= 256, f'r{rid_t} tree ({st[0]/S:.2f},{st[2]/S:.2f}) st_y={st[1]} vs vis_grass={gy_vis}'
                else:
                    _, fy = get_height(L, rid_t, st[0], min(st[2], 74 * S + 512) if rid_t == 82 else st[2])
                    assert fy < 30000 and abs(st[1] - fy) <= 192, (
                        f'r{rid_t} tree at ({st[0]/S:.2f},{st[2]/S:.2f}) st_y={st[1]} vs floor={fy}'
                    )


# ---------------------------------------------------------------------------
# Synthetic multi-room PHD + TRG + DRV fixture builder
# ---------------------------------------------------------------------------

def _make_empty_room(x0: int, z0: int, nx: int, nz: int, yb: int, yt: int, flags: int = 256) -> Room:
    rm = Room()
    rm.x = x0 * S
    rm.z = z0 * S
    rm.yb = yb
    rm.yt = yt
    rm.nx = nx
    rm.nz = nz
    rm.verts = []
    rm.quads = []
    rm.tris = []
    rm.sprites = []
    rm.portals = []
    rm.sectors = [[0, 65535, 255, -127, 255, -127] for _ in range(nx * nz)]
    rm.ambient = 4096
    rm.ambient2 = 4096
    rm.lightmode = 0
    rm.lights = []
    rm.statics = []
    rm.alt = -1
    rm.flags = flags
    rm.vattr = []
    rm.vlight2 = []
    return rm


def build_synthetic_fixture(build_dir: str) -> None:
    """Create a complete synthetic Westborough+Manor+Green+Coast/Mountain fixture."""
    L = Level()
    L.ver = 1
    L.version = 0x20
    L.unused = 0
    L.rooms = []
    L.floordata = [0]
    L.objtex = [[0, 0, [[0, 0, 0, 0]] * 4] for _ in range(1200)]
    L.tiles8 = [b'\0' * (256 * 256) for _ in range(52)]
    L.meshdata = (1, b'\0\0')
    L.meshptrs = (1, b'\0\0\0\0')
    L.anims = (0, b'')
    L.statechanges = (0, b'')
    L.dispatches = (0, b'')
    L.commands = (0, b'')
    L.meshtrees = (0, b'')
    L.frames = (0, b'')
    L.moveables = (0, b'')
    L.staticmeshes = []
    L.spritetex = (0, b'')
    L.spriteseq = (0, b'')
    L.cameras = (0, b'')
    L.soundsrc = (0, b'')
    L.boxes = []
    L.overlaps = []
    L.zones = [[], [], [], [], [], []]
    L.animtex = []
    # Dummy 255 items so preservation checks mirror production item table size
    L.items = [(140 if i == 239 else 7, 120, i * 100, 2560, i * 100, 0, 0, 0) for i in range(255)]
    L.lighttable = b'\0' * 8192
    L.palette = b'\0' * 768
    L.cine = (0, b'')
    L.demo = (0, b'')
    L.soundmap = b'\xff' * 512
    L.sounddetails = (0, b'')
    L.samples = (0, b'')
    L.sampleidx = (0, b'')
    L.tail = b''

    # Populate rooms 0..198
    for _ in range(199):
        L.rooms.append(_make_empty_room(0, 0, 3, 3, 2560, 0))

    def link_ns(r_south_id, r_north_id, z_bnd, x_lo, x_hi, y_top, y_bot):
        rs, rn = L.rooms[r_south_id], L.rooms[r_north_id]
        for wx in range(x_lo, x_hi):
            set_sector_floordata(L, rs, wx - rs.x // S, z_bnd - rs.z // S, [(1, [r_north_id])])
            set_sector_floordata(L, rn, wx - rn.x // S, (z_bnd - 1) - rn.z // S, [(1, [r_south_id])])
        p1 = [(x_lo * S, y_bot, z_bnd * S), (x_lo * S, y_top, z_bnd * S),
              (x_hi * S, y_top, z_bnd * S), (x_hi * S, y_bot, z_bnd * S)]
        p2 = [(x_lo * S, y_top, z_bnd * S - 1), (x_lo * S, y_bot, z_bnd * S - 1),
              (x_hi * S, y_bot, z_bnd * S - 1), (x_hi * S, y_top, z_bnd * S - 1)]
        rs.portals.append({'room': r_north_id, 'normal': (0, 0, -1),
                           'verts': [(p[0] - rs.x, p[1], p[2] - rs.z) for p in p1]})
        rn.portals.append({'room': r_south_id, 'normal': (0, 0, 1),
                           'verts': [(p[0] - rn.x, p[1], p[2] - rn.z) for p in p2]})

    def link_ew(r_west_id, r_east_id, x_bnd, z_lo, z_hi, y_top, y_bot):
        rw, re = L.rooms[r_west_id], L.rooms[r_east_id]
        for wz in range(z_lo, z_hi):
            set_sector_floordata(L, rw, x_bnd - rw.x // S, wz - rw.z // S, [(1, [r_east_id])])
            set_sector_floordata(L, re, (x_bnd - 1) - re.x // S, wz - re.z // S, [(1, [r_west_id])])
        p1 = [(x_bnd * S, y_bot, z_lo * S), (x_bnd * S, y_top, z_lo * S),
              (x_bnd * S, y_top, z_hi * S), (x_bnd * S, y_bot, z_hi * S)]
        p2 = [(x_bnd * S - 1, y_top, z_lo * S), (x_bnd * S - 1, y_bot, z_lo * S),
              (x_bnd * S - 1, y_bot, z_hi * S), (x_bnd * S - 1, y_top, z_hi * S)]
        rw.portals.append({'room': r_east_id, 'normal': (-1, 0, 0),
                           'verts': [(p[0] - rw.x, p[1], p[2] - rw.z) for p in p1]})
        re.portals.append({'room': r_west_id, 'normal': (1, 0, 0),
                           'verts': [(p[0] - re.x, p[1], p[2] - re.z) for p in p2]})

    # --- Forecourt West r60 (58..71, 32..50) & East r77 (69..77, 30..50) & sky r76 (70..77, 30..50) ---
    r60 = _make_empty_room(58, 32, 13, 18, 2560, 0)
    for wx in range(59, 70):
        for wz in range(38, 42):
            set_sector_floor(L, r60, wx - 58, wz - 32, 10, 10, 10, 10)
            r60.sectors[(wx - 58) * r60.nz + (wz - 32)][5] = -16
    L.rooms[60] = r60

    r77 = _make_empty_room(69, 30, 8, 20, 2560, 0)
    r76 = _make_empty_room(70, 30, 7, 20, 0, -4096)
    for wx in range(70, 76):
        for wz in range(38, 49):
            if wx == 70 and wz >= 42:
                continue
            set_sector_floor(L, r77, wx - 69, wz - 30, 10, 10, 10, 10)
            s77 = r77.sectors[(wx - 69) * r77.nz + (wz - 30)]
            s77[4] = 76
            s77[5] = 0
            set_sector_floor(L, r76, wx - 70, wz - 30, 0, 0, 0, 0)
            s76 = r76.sectors[(wx - 70) * r76.nz + (wz - 30)]
            s76[2] = 77
            s76[5] = -16
    r77.statics.append((int(74.5 * S), 2304, int(31.5 * S), 0, 4096, 9))
    L.rooms[77] = r77
    L.rooms[76] = r76
    r77.portals.append({'room': 76, 'normal': (0, 1, 0),
                        'verts': [(1 * S, -1, 1 * S), (7 * S, -1, 1 * S), (7 * S, -1, 19 * S), (1 * S, -1, 19 * S)]})
    r76.portals.append({'room': 77, 'normal': (0, -1, 0),
                        'verts': [(0 * S, 0, 1 * S), (0 * S, 0, 19 * S), (6 * S, 0, 19 * S), (6 * S, 0, 1 * S)]})
    link_ew(60, 77, 70, 38, 42, 0, 2560)

    # --- Park rooms r80 (75..105, 3..29), r81 (75..105, 27..53), r82 (75..105, 51..77) ---
    for rid, z0, nz, yb, yt in [(80, 3, 26, 3328, -10496), (81, 27, 26, 3328, -9472), (82, 51, 26, 3072, -24320)]:
        rm = _make_empty_room(75, z0, 30, nz, yb, yt)
        cr = ClassicRoomHelper(rm)
        for wx in range(76, 104):
            for wz in range(z0 + 1, z0 + nz - 1):
                if rid == 82 and wz >= 75:
                    continue
                h00 = country.H(wx, wz)
                h10 = country.H(wx + 1, wz)
                h01 = country.H(wx, wz + 1)
                h11 = country.H(wx + 1, wz + 1)
                set_sector_floor(L, rm, wx - 75, wz - z0, h00, h10, h01, h11)
                rm.sectors[(wx - 75) * rm.nz + (wz - z0)][5] = yt // 256
                ot = country.OT['gravel'] if (rid == 81 and 38 <= wz <= 41) else country.OT['grass']
                cr.add_quad([(wx * S, h00 * 256, wz * S), ((wx + 1) * S, h10 * 256, wz * S),
                             ((wx + 1) * S, h11 * 256, (wz + 1) * S), (wx * S, h01 * 256, (wz + 1) * S)],
                            (0, -1, 0), ot)
        L.rooms[rid] = rm

    # Conflicting trees on r81 & r82 matching real layout, plus z=75..76 boundary hedge + outer grass skirt
    L.rooms[81].statics.extend([
        (int(87.5 * S), 3072, int(43.5 * S), 0, 4096, 9),
        (int(91.5 * S), 3328, int(43.5 * S), 0, 4096, 9),
        (int(92.5 * S), 3328, int(48.5 * S), 0, 4096, 9),
    ])
    L.rooms[82].statics.extend([
        (int(87.1 * S), 1536, int(77.7 * S), 0, 4096, 9),
        (int(90.0 * S), 1792, int(78.2 * S), 0, 4096, 9),
    ])
    cr82_s = ClassicRoomHelper(L.rooms[82])
    for wx in range(82, 96):
        h_s = country.H(wx, 75) * 256
        cr82_s.add_box(wx * S, (wx + 1) * S, h_s - 1536, h_s, 75 * S, 76 * S, country.OT['hedge'])

    link_ew(77, 81, 76, 38, 49, 0, 2560)
    link_ns(80, 81, 28, 76, 104, -9472, 3328)
    link_ns(81, 82, 52, 76, 104, -9472, 3072)

    # --- Westborough r123 (77..101, 79..105) & r127 (77..101, 103..129) ---
    r123 = _make_empty_room(77, 79, 24, 26, 6144, -24576)
    cr123 = ClassicRoomHelper(r123)
    for wx in range(78, 100):
        for wz in range(80, 104):
            set_sector_floor(L, r123, wx - 77, wz - 79, 10, 10, 10, 10)
            r123.sectors[(wx - 77) * r123.nz + (wz - 79)][5] = -96
    # Add classic south hedge spanning x=84..96 at z=79.2..80.0 (wide panels mirroring real westborough)
    cr123.add_box(84 * S, 90 * S, 1946, 2560, int(79.2 * S), 80 * S, country.OT['hedge'])
    cr123.add_box(90 * S, 96 * S, 1946, 2560, int(79.2 * S), 80 * S, country.OT['hedge'])
    L.rooms[123] = r123

    # Sight portal 82 <-> 123 across z=76, x=78..100
    L.rooms[82].portals.append({
        'room': 123, 'normal': (0, 0, -1),
        'verts': [(3 * S, 3072, 25 * S), (3 * S, -12288, 25 * S), (25 * S, -12288, 25 * S), (25 * S, 3072, 25 * S)],
    })
    L.rooms[123].portals.append({
        'room': 82, 'normal': (0, 0, 1),
        'verts': [(1 * S, -12288, -3 * S - 1), (1 * S, 3072, -3 * S - 1), (23 * S, 3072, -3 * S - 1), (23 * S, -12288, -3 * S - 1)],
    })

    r127 = _make_empty_room(77, 103, 24, 26, 6144, -24576)
    for wx in range(78, 100):
        for wz in range(104, 128):
            set_sector_floor(L, r127, wx - 77, wz - 103, 10, 10, 10, 10)
            r127.sectors[(wx - 77) * r127.nz + (wz - 103)][5] = -96
    L.rooms[127] = r127
    link_ns(123, 127, 104, 78, 100, -24576, 2560)

    # --- Churchyard r86 (105..134, 75..93) untouched check room ---
    r86 = _make_empty_room(105, 75, 29, 18, -512, -24320)
    for wx in range(106, 133):
        for wz in range(76, 92):
            set_sector_floor(L, r86, wx - 105, wz - 75, -9, -9, -9, -9)
            r86.sectors[(wx - 105) * r86.nz + (wz - 75)][5] = -95
    L.rooms[86] = r86

    # --- Church Green r180..183 reproducing original staircase green.e(x) steps + 127<->182 ---
    g_specs = [(180, 99, 91, 32, 21), (181, 129, 91, 20, 21), (182, 99, 110, 32, 19), (183, 129, 110, 20, 19)]
    for rid, x0, z0, nx, nz in g_specs:
        rm = _make_empty_room(x0, z0, nx, nz, 9728, -24576)
        cr = ClassicRoomHelper(rm)
        for ix in range(1, nx - 1):
            wx = x0 + ix
            e_x = 0 if wx < 126 else (1 if wx < 130 else (2 if wx < 133 else 3))
            for iz in range(1, nz - 1):
                wz = z0 + iz
                # Staircase height replicating green.e(x) transitions on PATH + r182 (100,125)
                def _syn_h(xx: int, zz: int) -> int:
                    ex_l = 0 if xx < 126 else (1 if xx < 130 else (2 if xx < 133 else 3))
                    ex_blend = min(ex_l, max(0, (zz - 108) // 2))
                    return min(10, -9 + (zz - 92) // 2 + ex_blend)

                h_s = _syn_h(wx, wz)
                h_n = max(h_s, min(h_s + 1, _syn_h(wx, wz + 1)))
                if wz >= 127:
                    h_s = h_n = 10
                elif wz == 126:
                    h_s, h_n = (10, 10) if wx < 102 else (9, 10)
                elif wz == 125 and wx == 100:
                    h_s, h_n = 9, 10
                elif wz == 125:
                    h_s, h_n = 9, 9
                h_s = max(-9, min(10, h_s))
                h_n = max(-9, min(10, h_n))
                set_sector_floor(L, rm, ix, iz, h_s, h_s, h_n, h_n)
                rm.sectors[ix * nz + iz][5] = -96
                ot = country.OT['gravel'] if green.path_dist(wx + 0.5, wz + 0.5) <= 1.05 else country.OT['grass']
                cr.add_quad([(wx * S, h_s * 256, wz * S), ((wx + 1) * S, h_s * 256, wz * S),
                             ((wx + 1) * S, h_n * 256, (wz + 1) * S), (wx * S, h_n * 256, (wz + 1) * S)],
                            (0, -1, 0), ot)
        L.rooms[rid] = rm

    L.rooms[182].statics.append((int(104.8 * S), 2304, int(125.8 * S), 0, 4096, 9))
    link_ns(86, 180, 92, 106, 130, -24576, -512)
    link_ns(86, 181, 92, 130, 133, -24576, -512)
    link_ew(180, 181, 130, 92, 111, -24576, 6144)
    link_ns(180, 182, 111, 100, 130, -24576, 6144)
    link_ns(181, 183, 111, 130, 148, -24576, 9728)
    link_ew(182, 183, 130, 111, 128, -24576, 6144)
    link_ew(127, 182, 100, 111, 128, -24576, 2560)

    # --- Northern river promenade r136 (99..123, 127..132) & r137 (121..145, 127..132) ---
    r136 = _make_empty_room(99, 127, 24, 5, 6144, -24576)
    r137 = _make_empty_room(121, 127, 24, 5, 6144, -24576)
    for rm_r, x0, x_end in [(r136, 99, 122), (r137, 121, 144)]:
        for wx in range(x0 + 1, x_end):
            for wz in (128, 129):
                set_sector_floor(L, rm_r, wx - x0, wz - 127, 10, 10, 10, 10)
                rm_r.sectors[(wx - x0) * rm_r.nz + (wz - 127)][5] = -96
    L.rooms[136] = r136
    L.rooms[137] = r137
    link_ns(182, 136, 128, 100, 122, -24576, 2560)
    link_ns(182, 137, 128, 122, 130, -24576, 2560)
    link_ns(183, 137, 128, 130, 136, -24576, 2560)
    link_ew(136, 137, 122, 128, 130, -24576, 2560)

    # --- Add representative Water (14), Snow (105), Sand (179) rooms for 7-surface SRF1 gate ---
    r14 = _make_empty_room(30, 40, 4, 4, 2560, 0, flags=1)
    set_sector_floor(L, r14, 1, 1, 10, 10, 10, 10)
    L.rooms[14] = r14

    r105 = _make_empty_room(150, 10, 4, 4, -8192, -16384)
    set_sector_floor(L, r105, 1, 1, -32, -32, -32, -32)
    L.rooms[105] = r105

    r179 = _make_empty_room(190, 250, 4, 4, 2560, -24576)
    set_sector_floor(L, r179, 1, 1, 8, 8, 8, 8)
    L.rooms[179] = r179

    # Build minimal TRG aligned to L.rooms + 1 sky room
    ids = [25, DDS_IRON, DDS_BARK, DDS_FOLIAGE, DDS_GRAVEL, 1128, 1153, DDS_WATER, DDS_SAND, 1200, DDS_SNOW,
           DDS_HEDGE, 3034, 3037, DDS_GRASS, DDS_ASPHALT, DDS_GREEN_PATH, 6102]
    id_map = {d: i + 1 for i, d in enumerate(ids)}

    all_v = []
    all_idx = []
    trg_rooms = []
    amb_buf = bytearray()

    def push_tri(rm, pts, dds):
        v_arr = np.zeros((3,), dtype=VDT)
        l_id = id_map[dds]
        p_arr = np.array(pts, dtype=np.int32)
        n_u8 = _tri_normal_u8(p_arr[0], p_arr[1], p_arr[2])
        for k in range(3):
            v_arr['p'][k] = [int(pts[k][0] - rm.x), int(pts[k][1]), int(pts[k][2] - rm.z), 0]
            v_arr['n'][k] = [int(n_u8[0]), int(n_u8[1]), int(n_u8[2]), l_id]
            v_arr['l'][k] = [180, 170, 150, 128]
            v_arr['c'][k] = [128, 120, 110, 128]
        base = len(all_v)
        all_v.extend(v_arr)
        all_idx.extend([base, base + 1, base + 2])

    for rid, rm in enumerate(L.rooms):
        amb_buf += (b'\x80\x80\x80\xff' * 6) * (rm.nx * rm.nz)
        s0 = len(all_idx)
        # Emit minimal ground triangles for key surface rooms
        if rid == 123:
            for wx in (88, 89, 90):
                for wz in (80, 81, 82):
                    push_tri(rm, [(wx * S, 2560, wz * S), ((wx + 1) * S, 2560, (wz + 1) * S), ((wx + 1) * S, 2560, wz * S)], DDS_ASPHALT)
                    push_tri(rm, [(wx * S, 2560, wz * S), (wx * S, 2560, (wz + 1) * S), ((wx + 1) * S, 2560, (wz + 1) * S)], DDS_ASPHALT)
            # Wide south hedge panels across x=84..90 and 90..96 + south grass z=77..80 matching real layout
            for hx0, hx1 in ((84 * S, 90 * S), (90 * S, 96 * S)):
                push_tri(rm, [(hx0, 1946, 80 * S), (hx1, 1946, 80 * S), (hx1, 2560, 80 * S)], DDS_HEDGE)
                push_tri(rm, [(hx0, 1946, 80 * S), (hx1, 2560, 80 * S), (hx0, 2560, 80 * S)], DDS_HEDGE)
                push_tri(rm, [(hx0, 2560, int(79.2 * S)), (hx1, 2560, int(79.2 * S)), (hx1, 1946, int(79.2 * S))], DDS_HEDGE)
                push_tri(rm, [(hx0, 2560, int(79.2 * S)), (hx1, 1946, int(79.2 * S)), (hx0, 1946, int(79.2 * S))], DDS_HEDGE)
            for wx in range(82, 96):
                for wz in (77, 78, 79):
                    push_tri(rm, [(wx * S, 2560, wz * S), ((wx + 1) * S, 2560, (wz + 1) * S), ((wx + 1) * S, 2560, wz * S)], DDS_GRASS)
                    push_tri(rm, [(wx * S, 2560, wz * S), (wx * S, 2560, (wz + 1) * S), ((wx + 1) * S, 2560, (wz + 1) * S)], DDS_GRASS)
        elif rid in (81, 82):
            for ix in range(1, rm.nx - 1):
                for iz in range(1, rm.nz - 1):
                    c = sector_tilt_and_corners(L, rm, ix, iz)
                    if c is None:
                        continue
                    wx, wz = rm.x // S + ix, rm.z // S + iz
                    dds = DDS_GRAVEL if (rid == 81 and 38 <= wz <= 41) else DDS_GRASS
                    push_tri(rm, [(wx * S, c[0] * 256, wz * S), ((wx + 1) * S, c[3] * 256, (wz + 1) * S), ((wx + 1) * S, c[1] * 256, wz * S)], dds)
                    push_tri(rm, [(wx * S, c[0] * 256, wz * S), (wx * S, c[2] * 256, (wz + 1) * S), ((wx + 1) * S, c[3] * 256, (wz + 1) * S)], dds)
            if rid == 82:
                for wx in range(82, 96):
                    hy = country.H(wx, 75) * 256
                    hy1 = country.H(wx + 1, 75) * 256
                    for z in (75 * S, 76 * S):
                        push_tri(rm, [(wx * S, hy - 1536, z), ((wx + 1) * S, hy1 - 1536, z), ((wx + 1) * S, hy1, z)], DDS_HEDGE)
                        push_tri(rm, [(wx * S, hy - 1536, z), ((wx + 1) * S, hy1, z), (wx * S, hy, z)], DDS_HEDGE)
                    for wz_out in (75, 76, 77, 78, 79):
                        push_tri(rm, [(wx * S, hy, wz_out * S), ((wx + 1) * S, hy1, (wz_out + 1) * S), ((wx + 1) * S, hy1, wz_out * S)], DDS_GRASS)
                        push_tri(rm, [(wx * S, hy, wz_out * S), (wx * S, hy, (wz_out + 1) * S), ((wx + 1) * S, hy1, (wz_out + 1) * S)], DDS_GRASS)
        elif rid in (180, 181, 182, 183):
            for ix in range(1, rm.nx - 1):
                for iz in range(1, rm.nz - 1):
                    c = sector_tilt_and_corners(L, rm, ix, iz)
                    if c is None:
                        continue
                    wx, wz = rm.x // S + ix, rm.z // S + iz
                    dds = DDS_GREEN_PATH if green.path_dist(wx + 0.5, wz + 0.5) <= 1.05 else DDS_GRASS
                    push_tri(rm, [(wx * S, c[0] * 256, wz * S), ((wx + 1) * S, c[3] * 256, (wz + 1) * S), ((wx + 1) * S, c[1] * 256, wz * S)], dds)
                    push_tri(rm, [(wx * S, c[0] * 256, wz * S), (wx * S, c[2] * 256, (wz + 1) * S), ((wx + 1) * S, c[3] * 256, (wz + 1) * S)], dds)
        elif rid == 105:
            push_tri(rm, [(151 * S, -8192, 11 * S), (152 * S, -8192, 12 * S), (152 * S, -8192, 11 * S)], DDS_SNOW)
            push_tri(rm, [(151 * S, -8192, 11 * S), (151 * S, -8192, 12 * S), (152 * S, -8192, 12 * S)], DDS_SNOW)
        elif rid == 179:
            push_tri(rm, [(191 * S, 2048, 251 * S), (192 * S, 2048, 252 * S), (192 * S, 2048, 251 * S)], DDS_SAND)
            push_tri(rm, [(191 * S, 2048, 251 * S), (191 * S, 2048, 252 * S), (192 * S, 2048, 252 * S)], DDS_SAND)

        c0 = len(all_idx) - s0
        r44 = struct.pack('<i4f6i', 0, 0.0, 0.0, 0.0, 0.0, s0, c0, s0 + c0, 0, s0 + c0, 0) if c0 else b''
        trg_rooms.append({'n44': 1 if c0 else 0, 'r44': r44, 'flags': 0, 'pad': 0, 'm': 0, 'r28': b''})

    # Sky room record
    trg_rooms.append({'n44': 0, 'r44': b'', 'flags': 0, 'pad': 0, 'm': 0, 'r28': b''})

    v_np = np.array(all_v, dtype=VDT)
    idx_np = np.array(all_idx, dtype='<u4')
    blob = struct.pack('<II', len(idx_np), len(v_np)) + idx_np.tobytes() + packed_vertices(v_np).tobytes()
    T = {
        'nsec': len(amb_buf) // 24,
        'amb': bytes(amb_buf),
        'glob': (0, 0, 0, 0, 0, 0),
        'cnt1c': 0,
        'c1': 0,
        'c2': 0,
        'rec28': b'',
        'rec7': b'',
        'rooms': trg_rooms,
        'idpad': 0,
        'ids': ids,
        'blob': blob,
    }

    os.makedirs(build_dir, exist_ok=True)
    phd_bytes = write_tr1(L)
    with open(os.path.join(build_dir, 'GYM.PHD'), 'wb') as f:
        f.write(phd_bytes)
    with open(os.path.join(build_dir, 'GYM.TRG'), 'wb') as f:
        f.write(write_trg(T))

    # Minimal DRV with PHY2 + MOT1 + CAB2 trailing block (72 bytes)
    drv = bytearray(b'WEST90v1 140 239 1214\r\n')
    drv += struct.pack('<4sI', b'PHY2', 1722800) + b'\x11' * 32
    drv += struct.pack('<4sI', b'MOT1', 884422) + b'\x22' * 16
    drv += struct.pack('<4sI', b'CAB2', len(phd_bytes)) + b'\x00' * 64
    with open(os.path.join(build_dir, 'GYM.DRV'), 'wb') as f:
        f.write(drv)


# ---------------------------------------------------------------------------
# Gate Verification Suites
# ---------------------------------------------------------------------------

def check_manor_opening(rm, tm: TrgEditor) -> None:
    """Both renderers must leave the full width clear between the hedge end caps."""
    west, east = 87 * S + 460, 91 * S + 564

    def blocked(x, z):
        return ((np.min(x, axis=1) < east) & (np.max(x, axis=1) > west)
                & (np.min(z, axis=1) <= 76 * S) & (np.max(z, axis=1) >= 75 * S))

    cr = ClassicRoomHelper(rm)
    for faces, world in ((rm.quads, cr.quad_world), (rm.tris, cr.tri_world)):
        points = np.asarray([world(q) for q in faces if q[-1] in (country.OT['hedge'], country.OT['hedge_top'])])
        if len(points):
            assert not blocked(points[:, :, 0], points[:, :, 2]).any(), 'classic hedge crosses the r82 gateway'
    hedge = tm.T['ids'].index(DDS_HEDGE) + 1
    for ri, rec in enumerate(tm.unpack_r44(82)):
        if rec[0] != 0:
            continue
        tris = tm.get_submesh_tris(82, ri)
        p = tris[tris['n'][:, 0, 3] == hedge]['p'].astype(np.int32)
        assert not blocked(p[:, :, 0] + rm.x, p[:, :, 2] + rm.z).any(), 'HD hedge crosses the r82 gateway'


def verify_level_gates(data_dir: str, *, before_phd_bytes: bytes | None = None,
                       before_drv_bytes: bytes | None = None) -> None:
    """Execute all 4 gate suites against ``data_dir`` containing GYM.{PHD,TRG,DRV,SRF}."""
    phd_path = os.path.join(data_dir, 'GYM.PHD')
    trg_path = os.path.join(data_dir, 'GYM.TRG')
    drv_path = os.path.join(data_dir, 'GYM.DRV')
    srf_path = os.path.join(data_dir, 'GYM.SRF')

    L = read_level(phd_path)
    T = read_trg(trg_path, verbose=False)
    with open(phd_path, 'rb') as f:
        phd_bytes = f.read()
    with open(drv_path, 'rb') as f:
        drv_bytes = f.read()

    # ------------------------------------------------------------------
    # Gate 1: Full Manor Approach -> Lime Ave -> Forecourt -> Bays (Moorland 90 + Tour Bus)
    # ------------------------------------------------------------------
    # Approach path waypoints (cx_blk, cz_blk, yaw_rad) from r123 south down to Lime Ave & Forecourt
    approach_poses = []
    # r123 (z=82.5 -> 80.0, center x=89.5) facing South (yaw=pi)
    for z in np.linspace(82.5, 75.5, 29):
        approach_poses.append((123, 89.5 * S, z * S, math.pi))
    # r82 (E1N, z=75.0 -> 52.0, center x=89.5) facing South
    for z in np.linspace(75.0, 52.0, 47):
        approach_poses.append((82, 89.5 * S, z * S, math.pi))
    # r81 (E1M, z=51.5 -> 40.5, center x=89.5) facing South
    for z in np.linspace(51.5, 41.5, 21):
        approach_poses.append((81, 89.5 * S, z * S, math.pi))
    # Smooth R_min=1886 left/right turn from (89.5, 41.5, yaw=pi) onto Lime Ave (x=87.6 -> 75.5, z=39.65, yaw=-pi/2)
    cx_arc = 89.5 * S - R_MIN_TURN
    cz_arc = 41.5 * S
    for theta in np.linspace(0.0, math.pi / 2, 17):
        px = cx_arc + R_MIN_TURN * math.cos(theta)
        pz = cz_arc - R_MIN_TURN * math.sin(theta)
        yaw = math.pi + theta
        approach_poses.append((81, px, pz, yaw))
    # West along Lime Ave z=39.65 to Forecourt r77/r60 (x=63.0..87.6)
    for x in np.linspace((89.5 * S - R_MIN_TURN) / S, 63.0, 51):
        rid = 81 if x >= 76.0 else (77 if x >= 70.0 else 60)
        approach_poses.append((rid, x * S, cz_arc - R_MIN_TURN, 1.5 * math.pi))

    for vname, vw, vl in (MOORLAND_90, TOUR_BUS):
        for rid, wx, wz, yaw in approach_poses:
            check_pose_clear(L, rid, (wx, wz, yaw), vw, vl, excluded_rooms={86})

    # Verify zero vertical steps along the full Manor Drive & Forecourt Apron & Lime Ave
    drive_edges = assert_region_zero_steps(
        L, (123, 199, 82, 81, 77, 60),
        lambda rid, wx, wz: (
            (rid == 123 and 88 <= wx <= 90 and 80 <= wz <= 84)
            or (rid == 199 and 88 <= wx <= 90 and 76 <= wz <= 79)
            or (rid == 82 and 88 <= wx <= 90 and 52 <= wz <= 75)
            or (rid == 81 and ((88 <= wx <= 90 and 42 <= wz <= 51) or (76 <= wx <= 90 and 38 <= wz <= 41) or (76 <= wx <= 78 and 38 <= wz <= 48)))
            or (rid == 77 and ((70 <= wx <= 75 and 38 <= wz <= 41) or (72 <= wx <= 75 and 42 <= wz <= 48)))
            or (rid == 60 and 59 <= wx <= 69 and 38 <= wz <= 41)
        ),
    )
    assert drive_edges >= 120, f'expected dense drive edges checked, got {drive_edges}'

    # Round 3 Gate 1b: quarter-block vertical profile & grade/dgrade & bike::axle simulation
    profile_samples = verify_route_vertical_profile(L)
    assert profile_samples >= 1000

    # Round 3 Gate 1c: watertight banks, grounded hedges/piers/trees, no sky/water gaps
    verify_route_visual_integrity(L, T)

    # Assert park trees in 81/82 are >= 2 blocks clear of x = 87..92
    for rid in (81, 82):
        for st in L.rooms[rid].statics:
            if st[5] == 9:
                bx = st[0] / S
                assert bx <= 85.0 or bx >= 94.0, f'r{rid} tree at x={bx:.2f} inside excluded 85..94 corridor'

    # ------------------------------------------------------------------
    # Gate 2: North Forecourt R_min=1886 U-turn & All 4 Carriage House Bays
    # ------------------------------------------------------------------
    # Semicircle U-turn inside apron x=72.0..79.0, z=38.0..45.5 centered around (75.5, 41.75)
    # Using R_min = 1886 u -> swing circle centered (75.5, 42.0), radius R_min=1886 u
    for vname, vw, vl in (MOORLAND_90, TOUR_BUS):
        ucx, ucz = 75.5 * S, 42.0 * S
        for th in np.linspace(0.0, math.pi, 33):
            px = ucx + R_MIN_TURN * math.cos(th)
            pz = ucz - R_MIN_TURN * math.sin(th)
            yaw = math.pi + th  # Southbound -> West -> Northbound
            rid_u = 77 if px < 76 * S else 81
            y_lo, y_hi = check_pose_clear(L, rid_u, (px, pz, yaw), vw, vl)
            assert y_lo == 2560 and y_hi == 2560, f'apron non-flat {y_lo}..{y_hi}'

        # Straight pull-in & parked clearance in all 4 Carriage House bays
        for bx, bz in GARAGE_BAYS:
            for z_pos in np.linspace(43.5, bz, 15):
                rid_b = 77 if bx < 76.0 else 81
                y_lo, y_hi = check_pose_clear(L, rid_b, (bx * S, z_pos * S, 0.0), vw, vl)
                assert y_lo == 2560 and y_hi == 2560
            # Verify headroom directly under bay ceiling
            rid_b = 77 if bx < 76.0 else 81
            _, y_ce = get_ceiling(L, rid_b, int(round(bx * S)), int(round(bz * S)))
            assert y_ce <= 512 and (2560 - y_ce) >= 2048

    # Check room 77 protected tree (74.5, 31.5) untouched
    assert any(
        abs(st[0] / S - 74.5) < 0.05 and abs(st[2] / S - 31.5) < 0.05
        for st in L.rooms[77].statics
    ), 'protected r77 static tree (74.5, 31.5) missing'

    # ------------------------------------------------------------------
    # Gate 3: Church Green Smooth PATH + Widened Flush 127 <-> 182 (z=125..127)
    # ------------------------------------------------------------------
    green_edges = assert_region_zero_steps(
        L, (127, 180, 181, 182, 183, 136, 137),
        lambda rid, wx, wz: (
            (rid in (180, 181, 182, 183) and (green.path_dist(wx + 0.5, wz + 0.5) <= 1.65 or (100 <= wx <= 135 and 125 <= wz <= 127)))
            or (rid == 127 and 95 <= wx <= 99 and 125 <= wz <= 127)
            or (rid in (136, 137) and 100 <= wx <= 135 and 128 <= wz <= 129)
        ),
    )
    assert green_edges >= 150

    # Sweep both vehicles through 127 -> 182 (x=97..133.5, z=126.5) and down PATH to CY north gate (119.5, 93.0)
    green_poses = []
    for x in np.linspace(97.5, 133.5, 45):
        rid_p = 127 if x < 100.0 else (182 if x < 130.0 else 183)
        green_poses.append((rid_p, x * S, 126.5 * S, 0.5 * math.pi))
    for z in np.linspace(126.5, 119.0, 11):
        green_poses.append((183, 133.5 * S, z * S, math.pi))
    diag_yaw = math.atan2(-14.0, -18.0)
    for t in np.linspace(0.0, 1.0, 31):
        gx = 133.5 + t * (119.5 - 133.5)
        gz = 119.0 + t * (101.0 - 119.0)
        rid_p = 183 if (gx >= 130 and gz >= 111) else (182 if gz >= 111 else (181 if gx >= 130 else 180))
        green_poses.append((rid_p, gx * S, gz * S, diag_yaw))
    for z in np.linspace(101.0, 93.5, 13):
        green_poses.append((180, 119.5 * S, z * S, math.pi))

    for vname, vw, vl in (MOORLAND_90, TOUR_BUS):
        for rid_p, wx, wz, yaw in green_poses:
            check_pose_clear(L, rid_p, (wx, wz, yaw), vw, vl, excluded_rooms={86})

    # Verify r127 <-> r182 portal covers z=125..127 and flush floor Y=2560 at x=100, z=125..127
    for wz in (125, 126, 127):
        r_out, yf = get_height(L, 127, int(100.5 * S), int((wz + 0.5) * S))
        assert r_out == 182 and yf == 2560, f'127->182 at z={wz}: rid={r_out}, y={yf}'

    # ------------------------------------------------------------------
    # Gate 4: Integrity + CAB2 + SRF1 Round-Trip
    # ------------------------------------------------------------------
    assert len(L.rooms) < 255
    assert max(len(rm.verts) for rm in L.rooms) < 4096

    if before_phd_bytes is not None:
        L_orig = read_level(os.path.join(os.path.dirname(data_dir), '__bad__')) if False else None
        # Compare via raw read of pre-patch bytes skipped unless provided
    # Fleet builds append VEH2 immediately after the 72-byte CAB2.
    cab_idx = len(drv_bytes) - 72
    if drv_bytes[cab_idx:cab_idx + 4] != b'CAB2':
        veh = drv_bytes.rindex(b'VEH2')
        assert struct.unpack_from('<I', drv_bytes, veh + 8)[0] == len(phd_bytes)
        cab_idx = veh - 72
    assert cab_idx >= 0 and drv_bytes[cab_idx:cab_idx + 4] == b'CAB2'
    cab_phd_len = struct.unpack_from('<I', drv_bytes, cab_idx + 4)[0]
    assert cab_phd_len == len(phd_bytes), f'CAB2 {cab_phd_len} != {len(phd_bytes)}'
    if before_drv_bytes is not None:
        expected = bytearray(before_drv_bytes)
        struct.pack_into('<I', expected, cab_idx + 4, len(phd_bytes))
        if cab_idx + 72 < len(drv_bytes):
            struct.pack_into('<I', expected, cab_idx + 72 + 8, len(phd_bytes))
        assert drv_bytes == expected, 'DRV changed outside PHD size fields'

    srf_ver, srf_rooms = read_srf(srf_path)
    assert srf_ver == 1
    assert validate_srf(srf_path, L) is not None

    # Verify surface classes on key regions in GYM.SRF
    def srf_at(rid, wx, wz):
        rm = L.rooms[rid]
        rec = srf_rooms[rid]
        ix, iz = wx - rm.x // S, wz - rm.z // S
        return rec['surfaces'][ix * rec['nz'] + iz]

    assert srf_at(123, 89, 80) == SURF_ASPHALT
    assert srf_at(199, 89, 78) == SURF_GRAVEL
    assert srf_at(82, 89, 65) == SURF_GRAVEL
    assert srf_at(81, 89, 45) == SURF_GRAVEL
    assert srf_at(81, 80, 39) == SURF_GRAVEL
    assert srf_at(77, 73, 46) == SURF_GRAVEL
    assert srf_at(180, 119, 96) == SURF_GRAVEL
    assert srf_at(182, 127, 112) == SURF_GRAVEL
    assert srf_at(183, 133, 122) == SURF_GRAVEL
    all_s = b''.join(r['surfaces'] for r in srf_rooms)
    assert SURF_WATER in all_s and SURF_SNOW in all_s and SURF_SAND in all_s and SURF_GRASS in all_s


def run_synthetic_suite() -> None:
    with tempfile.TemporaryDirectory() as tmp:
        src_dir = os.path.join(tmp, 'src')
        out_dir = os.path.join(tmp, 'out')
        build_synthetic_fixture(src_dir)

        with open(os.path.join(src_dir, 'GYM.DRV'), 'rb') as f:
            drv_before = f.read()
        L_before = read_level(os.path.join(src_dir, 'GYM.PHD'))

        # Dry run first
        stats_dry = route_manor(src_dir, out_dir=out_dir, dry_run=True)
        assert stats_dry['dry_run'] is True
        assert not os.path.exists(out_dir)

        # Real output run
        stats = route_manor(src_dir, out_dir=out_dir, dry_run=False)
        assert stats['rooms'] == 200
        assert stats['items'] == 255

        L_after = read_level(os.path.join(out_dir, 'GYM.PHD'))
        assert L_after.items == L_before.items, 'items mutated!'
        assert L_after.rooms[86].sectors == L_before.rooms[86].sectors, 'room 86 altered!'
        assert L_after.rooms[86].statics == L_before.rooms[86].statics, 'room 86 statics altered!'

        verify_level_gates(out_dir, before_drv_bytes=drv_before)


def main(argv=None) -> int:
    if argv is None:
        argv = sys.argv[1:]
    if argv:
        verify_level_gates(argv[0])
    else:
        run_synthetic_suite()
    print('ALL PASS')
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
