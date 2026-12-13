"""The house's front door between the main hall (rooms 10, 11) and the forecourt porch (room 60).

Both sides of the original house have a 2-block-wide double door centred at z = 40960 (z 39936..41984) on the plane
x = 58368: inside (rooms 10 and 11, tid 34) a 6-panel wooden double door recessed 102 units inside a 67-unit wooden
frame (clear opening z 40003..41916, y 835..2560); outside (room 60, tids 1130/1134) an arched weathered-plank double
door with iron strap hinges under a 1024-deep vaulted brick porch (x 58368..59392, stone arch y 256..512).

This module widens the passage to both sector rows (z 39936..41984), opens the full doorway height up to the frame head
(y 835..2560) with matching portals between rooms 10/11 and 60, links their pathfinding boxes, closes the exterior
arch tympanum and frame flush with the reveal at x = 58470, adds a flush threshold, and places both door leaves standing
open outward into the brick porch (where they clear the brick walls, the stone arch, the potted plants and the hall's
Ark of the Covenant, leaving a wide open way through for Lara and NPCs).
"""
import math
import numpy as np

from country import Country

S = 1024
VDT = np.dtype([('p', '<i2', 4), ('n', 'u1', 4), ('l', 'u1', 4), ('c', 'u1', 4)])

HALL_HI = 10
HALL_LO = 11

# Doorway planes and clear opening (world units, y down)
X_IN = 58368
X_OUT = 58470                   # outer edge of the existing 102-unit wooden jambs/soffit
Z0, Z1, ZC = 39936, 41984, 40960
Z_OPEN0, Z_OPEN1 = 40003, 41916
Y_FRAME = 768                   # top of interior casing (classic portal top)
Y_OPEN = 835                    # underside of interior frame soffit (clear head height)
Y_MID = 1280                    # boundary between room 10 and room 11
Y_FLOOR = 2560

# Exterior porch stone arch curve (room 60 tid 3034) and curved timber rim underside (tid 1134)
ARCH_Z = (39936, 40277, 40618, 40960, 41301, 41642, 41984)
ARCH_Y = (512, 383, 293, 256, 293, 383, 512)
RIM_Y = (660, 573, 502, 453, 502, 573, 660)

# Open door leaf dimensions and swing (outward into the 1024-deep brick porch)
LEAF_W = 946.0
LEAF_T = 48.0
LEAF_Y0 = 838.0
LEAF_Y1 = 2554.0
HINGE_X = 58456.0
HINGE_Z0 = 40006.0              # south leaf hinge (70 units clear of south brick wall z=39936)
HINGE_Z1 = 41913.0              # north leaf hinge (71 units clear of north brick wall z=41984)
SWING_DEG = 80.0                # outward swing angle; free edge stays inside x <= 59392

# HD texture ids (already present in GYM / ported TR2 rooms)
TID_BLACK = 2
TID_FLOOR_HALL = 23
TID_DOOR_IN = 34
TID_FLOOR_PORCH = 1101
TID_DOOR_OUT_LO = 1130
TID_DOOR_OUT_HI = 1134
TID_STONE = 3034

# Classic object texture ids
OT_OAK = 179
OT_DOOR_IN_HI = 212
OT_DOOR_IN_LO = 219
OT_DOOR_OUT_S = 1120
OT_DOOR_OUT_N = 1073
OT_DOOR_OUT_LO = 1074
OT_STONE = 1001

SUN = np.array([0.533, -0.71, -0.466], float)
SUN /= np.linalg.norm(SUN)


def _leaf_frame(side, deg=SWING_DEG):
    """Return (origin (hx, hz), width dir u_dir, outward normal n_out, inward normal n_in) for a door leaf.
    side = -1 for south leaf (z ~ 40006), +1 for north leaf (z ~ 41913)."""
    th = math.radians(deg)
    st, ct = math.sin(th), math.cos(th)
    if side < 0:
        orig = np.array([HINGE_X, 0.0, HINGE_Z0])
        u_dir = np.array([st, 0.0, ct])
        n_out = np.array([ct, 0.0, -st])
    else:
        orig = np.array([HINGE_X, 0.0, HINGE_Z1])
        u_dir = np.array([st, 0.0, -ct])
        n_out = np.array([ct, 0.0, st])
    return orig, u_dir, n_out, -n_out


# ---------------------------------------------------------------- classic level (PHD)
def _add_classic_quad(rm, pts, nrm, ot, light):
    """Append a classic quad oriented so cross(p1-p0, p2-p0) . nrm < 0 (visible from +nrm)."""
    P = [np.asarray(p, float) for p in pts]
    if np.dot(np.cross(P[1] - P[0], P[2] - P[0]), nrm) > 0:
        pts = [pts[0], pts[3], pts[2], pts[1]]
    ids = []
    for p in pts:
        rx = int(round(p[0])) - rm.x
        ry = int(round(p[1]))
        rz = int(round(p[2])) - rm.z
        ids.append(len(rm.verts))
        rm.verts.append((rx, ry, rz, int(light)))
    rm.quads.append((ids[0], ids[1], ids[2], ids[3], ot))


def _link_boxes(A, b1, b2):
    """Add mutual overlap entries between pathfinding boxes b1 and b2 and unify their zone ids."""
    def get_ov(bi):
        ov = A.boxes[bi][5]
        if ov == 0xFFFF:
            return [], 0
        lst, i = [], ov & 0x3FFF
        while True:
            v = A.overlaps[i]; i += 1
            lst.append(v & 0x7FFF)
            if v & 0x8000:
                break
        return lst, ov & 0xC000

    for src, dst in ((b1, b2), (b2, b1)):
        lst, flags = get_ov(src)
        if dst not in lst:
            lst.append(dst)
            at = len(A.overlaps)
            for k, v in enumerate(lst):
                A.overlaps.append(v | (0x8000 if k == len(lst) - 1 else 0))
            b = list(A.boxes[src])
            b[5] = at | flags
            A.boxes[src] = tuple(b)
    # Unify the forecourt's zone with the hall's zone so box-to-box pathfinding can cross the doorway
    for zarr in A.zones:
        za, zb = zarr[b1], zarr[b2]
        if za != zb:
            for i in range(len(zarr)):
                if zarr[i] == zb:
                    zarr[i] = za


def edit_phd(A, r60_idx, fd_append, say):
    """Widen the front door passage (rooms 10, 11, 60) in the classic PHD: portals, sectors, boxes, classic faces."""
    r10 = A.rooms[HALL_HI]
    r11 = A.rooms[HALL_LO]
    r60 = A.rooms[r60_idx]

    # 1) Portals at x = X_IN over both sector rows z = 39936..41984:
    #    room 11 <-> room 60 (y 1280..2560) and room 10 <-> room 60 (y 768..1280)
    r60.portals = [p for p in r60.portals if p['room'] != HALL_LO]
    r11.portals = [p for p in r11.portals if p['room'] != r60_idx]
    Country.portal(r11, r60_idx, 'E', X_IN, Z0, Z1, Y_MID, Y_FLOOR)
    Country.portal(r60, HALL_LO, 'W', X_IN, Z0, Z1, Y_MID, Y_FLOOR)
    Country.portal(r10, r60_idx, 'E', X_IN, Z0, Z1, Y_FRAME, Y_MID)
    Country.portal(r60, HALL_HI, 'W', X_IN, Z0, Z1, Y_FRAME, Y_MID)

    # 2) Floor sectors on both doorway rows (sz = 39, 40)
    door_to_60 = fd_append(A.floordata, [(0x8001, [r60_idx])])
    door_to_11 = fd_append(A.floordata, [(0x8001, [HALL_LO])])
    ix11 = (X_IN - r11.x) // S
    ix60 = (X_IN - r60.x) // S - 1
    for sz in (39, 40):
        s11 = r11.sectors[ix11 * r11.nz + (sz - r11.z // S)]
        s11[:] = [door_to_60, 0xFFFF, 255, Y_FLOOR // 256, 255, Y_MID // 256]
        s60 = r60.sectors[ix60 * r60.nz + (sz - r60.z // S)]
        s60[:] = [door_to_11, 0xFFFF, 255, Y_FLOOR // 256, 255, Y_MID // 256]

    # 3) Pathfinding boxes across the threshold (room 11 sector (56, 39) <-> room 60 sector (57, 39))
    b11 = r11.sectors[(56 - r11.x // S) * r11.nz + (39 - r11.z // S)][1]
    b60 = r60.sectors[(57 - r60.x // S) * r60.nz + (39 - r60.z // S)][1]
    assert b11 != 0xFFFF and b60 != 0xFFFF, (b11, b60)
    _link_boxes(A, b11, b60)

    # 4) Classic quads: remove the old closed door planes at x = X_IN in rooms 10, 11, 60
    def drop_plane(rm, ylo, yhi, ots=None):
        before = len(rm.quads)
        keep = []
        for q in rm.quads:
            pts = [(rm.verts[v][0] + rm.x, rm.verts[v][1], rm.verts[v][2] + rm.z) for v in q[:4]]
            xs = [p[0] for p in pts]; ys = [p[1] for p in pts]; zs = [p[2] for p in pts]
            ot = q[4] & 0x7FFF
            on_door = (min(xs) >= X_IN - 4 and max(xs) <= X_IN + 4 and
                       min(zs) >= Z0 - 4 and max(zs) <= Z1 + 4 and
                       min(ys) >= ylo - 4 and max(ys) <= yhi + 4 and
                       (ots is None or ot in ots))
            if not on_door:
                keep.append(q)
        rm.quads = keep
        return before - len(keep)

    c10 = drop_plane(r10, Y_FRAME, Y_MID, {OT_DOOR_IN_HI})
    c11 = drop_plane(r11, Y_MID, Y_FLOOR, {OT_DOOR_IN_LO})
    c60 = drop_plane(r60, 250, Y_FLOOR, {OT_DOOR_OUT_S, OT_DOOR_OUT_N, OT_DOOR_OUT_LO})

    # Interior classic wooden frame strips at x = X_IN (rooms 10 and 11, facing -x)
    _add_classic_quad(r10, [(X_IN, Y_FRAME, Z1), (X_IN, Y_FRAME, Z0), (X_IN, Y_OPEN, Z0), (X_IN, Y_OPEN, Z1)],
                      (-1, 0, 0), OT_OAK, 5400)
    for za, zb in ((Z0, Z_OPEN0), (Z_OPEN1, Z1)):
        _add_classic_quad(r10, [(X_IN, Y_OPEN, zb), (X_IN, Y_OPEN, za), (X_IN, Y_MID, za), (X_IN, Y_MID, zb)],
                          (-1, 0, 0), OT_OAK, 5400)
        _add_classic_quad(r11, [(X_IN, Y_MID, zb), (X_IN, Y_MID, za), (X_IN, Y_FLOOR, za), (X_IN, Y_FLOOR, zb)],
                          (-1, 0, 0), OT_OAK, 5400)

    # Room 60 classic reveal (jambs + top soffit, x = X_IN..X_OUT)
    _add_classic_quad(r60, [(X_OUT, Y_OPEN, Z_OPEN0), (X_IN, Y_OPEN, Z_OPEN0),
                            (X_IN, Y_FLOOR, Z_OPEN0), (X_OUT, Y_FLOOR, Z_OPEN0)], (0, 0, 1), OT_OAK, 5000)
    _add_classic_quad(r60, [(X_IN, Y_OPEN, Z_OPEN1), (X_OUT, Y_OPEN, Z_OPEN1),
                            (X_OUT, Y_FLOOR, Z_OPEN1), (X_IN, Y_FLOOR, Z_OPEN1)], (0, 0, -1), OT_OAK, 5000)
    _add_classic_quad(r60, [(X_IN, Y_OPEN, Z_OPEN1), (X_OUT, Y_OPEN, Z_OPEN1),
                            (X_OUT, Y_OPEN, Z_OPEN0), (X_IN, Y_OPEN, Z_OPEN0)], (0, 1, 0), OT_OAK, 5200)

    # Room 60 classic exterior arched transom & jamb posts at x = X_OUT (facing +x)
    _add_classic_quad(r60, [(X_OUT, 512, Z0), (X_OUT, 256, ZC), (X_OUT, Y_FRAME, ZC), (X_OUT, Y_FRAME, Z0)],
                      (1, 0, 0), OT_DOOR_OUT_S, 5000)
    _add_classic_quad(r60, [(X_OUT, 256, ZC), (X_OUT, 512, Z1), (X_OUT, Y_FRAME, Z1), (X_OUT, Y_FRAME, ZC)],
                      (1, 0, 0), OT_DOOR_OUT_N, 5000)
    _add_classic_quad(r60, [(X_OUT, Y_FRAME, Z0), (X_OUT, Y_FRAME, Z1), (X_OUT, Y_OPEN, Z1), (X_OUT, Y_OPEN, Z0)],
                      (1, 0, 0), OT_OAK, 4900)
    for za, zb in ((Z0, Z_OPEN0), (Z_OPEN1, Z1)):
        _add_classic_quad(r60, [(X_OUT, Y_OPEN, za), (X_OUT, Y_OPEN, zb), (X_OUT, Y_FLOOR, zb), (X_OUT, Y_FLOOR, za)],
                          (1, 0, 0), OT_OAK, 4900)

    # Room 60 classic 3D open door leaves
    for side in (-1, 1):
        orig, u_dir, n_out, n_in = _leaf_frame(side)
        p0o = orig
        p1o = orig + u_dir * LEAF_W
        p0i = p0o + n_in * LEAF_T
        p1i = p1o + n_in * LEAF_T
        lit_in = 4600 if side > 0 else 5100
        lit_out = 4500 if side < 0 else 5200
        # Inner panelled faces (upper + lower)
        a, b = (p1i, p0i) if side < 0 else (p0i, p1i)
        _add_classic_quad(r60, [(a[0], LEAF_Y0, a[2]), (b[0], LEAF_Y0, b[2]),
                                (b[0], Y_MID, b[2]), (a[0], Y_MID, a[2])], n_in, OT_DOOR_IN_HI, lit_in)
        _add_classic_quad(r60, [(a[0], Y_MID, a[2]), (b[0], Y_MID, b[2]),
                                (b[0], LEAF_Y1, b[2]), (a[0], LEAF_Y1, a[2])], n_in, OT_DOOR_IN_LO, lit_in)
        # Outer plank + iron hinge faces (upper + lower)
        c, d = (p0o, p1o) if side < 0 else (p1o, p0o)
        ot_hi = OT_DOOR_OUT_S if side < 0 else OT_DOOR_OUT_N
        _add_classic_quad(r60, [(c[0], LEAF_Y0, c[2]), (d[0], LEAF_Y0, d[2]),
                                (d[0], Y_MID, d[2]), (c[0], Y_MID, c[2])], n_out, ot_hi, lit_out)
        _add_classic_quad(r60, [(c[0], Y_MID, c[2]), (d[0], Y_MID, d[2]),
                                (d[0], LEAF_Y1, d[2]), (c[0], LEAF_Y1, c[2])], n_out, OT_DOOR_OUT_LO, lit_out)
        # Edges: front meeting edge, hinge edge, top edge
        _add_classic_quad(r60, [(p1o[0], LEAF_Y0, p1o[2]), (p1i[0], LEAF_Y0, p1i[2]),
                                (p1i[0], LEAF_Y1, p1i[2]), (p1o[0], LEAF_Y1, p1o[2])], u_dir, OT_OAK, 4700)
        _add_classic_quad(r60, [(p0i[0], LEAF_Y0, p0i[2]), (p0o[0], LEAF_Y0, p0o[2]),
                                (p0o[0], LEAF_Y1, p0o[2]), (p0i[0], LEAF_Y1, p0i[2])], -u_dir, OT_OAK, 5300)
        _add_classic_quad(r60, [(p0i[0], LEAF_Y0, p0i[2]), (p1i[0], LEAF_Y0, p1i[2]),
                                (p1o[0], LEAF_Y0, p1o[2]), (p0o[0], LEAF_Y0, p0o[2])], (0, -1, 0), OT_OAK, 5200)

    say(f'frontdoor PHD: widened to z {Z0}..{Z1} y {Y_FRAME}..{Y_FLOOR} (rooms 10/11 <-> {r60_idx}), '
        f'boxes {b11}<->{b60} linked, classic door quads cut {c10}/{c11}/{c60}')


# ---------------------------------------------------------------- HD geometry (TRG)
def _make_vert(room, p, nrm, lay, u, v, lrgb, crgb):
    vv = np.zeros((), VDT)
    vv['p'][0] = int(round(p[0] - room.x))
    vv['p'][1] = int(round(p[1]))
    vv['p'][2] = int(round(p[2] - room.z))
    nn = np.asarray(nrm, float)
    nn = nn / (np.linalg.norm(nn) + 1e-12)
    vv['n'][:3] = np.clip(np.round(nn * 127.0 + 127.0), 0, 254).astype(np.uint8)
    vv['n'][3] = int(lay)
    vv['l'][:3] = np.clip(np.round(lrgb), 0, 255).astype(np.uint8)
    vv['l'][3] = int(np.clip(round(u), 0, 255))
    vv['c'][:3] = np.clip(np.round(crgb), 0, 255).astype(np.uint8)
    vv['c'][3] = int(np.clip(round(v), 0, 255))
    return vv


def _emit_quad(out_verts, room, pts, uvs, nrm, lay, shade_fn):
    """Emit two HD triangles (6 vertices) with hd_sign = -1.0 winding (cross(p1-p0, p2-p0) . nrm < 0)."""
    P = [np.asarray(p, float) for p in pts]
    U = list(uvs)
    if np.dot(np.cross(P[1] - P[0], P[2] - P[0]), nrm) > 0:
        P = [P[0], P[3], P[2], P[1]]
        U = [U[0], U[3], U[2], U[1]]
    vs = [_make_vert(room, P[k], nrm, lay, U[k][0], U[k][1], *shade_fn(P[k], nrm)) for k in range(4)]
    for k in (0, 1, 2, 0, 2, 3):
        out_verts.append(vs[k])


def _emit_grid(out_verts, room, p_tl, p_tr, p_br, p_bl, uv_tl, uv_tr, uv_br, uv_bl,
               nu, nv, nrm, lay, shade_fn):
    """Subdivided bilinear quad so vertex lighting interpolates smoothly across large faces."""
    P = [np.asarray(p, float) for p in (p_tl, p_tr, p_br, p_bl)]
    U = [np.asarray(u, float) for u in (uv_tl, uv_tr, uv_br, uv_bl)]

    def at(arr, s, t):
        top = (1.0 - s) * arr[0] + s * arr[1]
        bot = (1.0 - s) * arr[3] + s * arr[2]
        return (1.0 - t) * top + t * bot

    for i in range(nu):
        s0, s1 = i / nu, (i + 1) / nu
        for j in range(nv):
            t0, t1 = j / nv, (j + 1) / nv
            qpts = [at(P, s0, t0), at(P, s1, t0), at(P, s1, t1), at(P, s0, t1)]
            quvs = [at(U, s0, t0), at(U, s1, t0), at(U, s1, t1), at(U, s0, t1)]
            _emit_quad(out_verts, room, qpts, quvs, nrm, lay, shade_fn)


def _porch_shade(p, nrm):
    """Baked vertex light (l, c) matching room 60's porch walls, arch, and floor."""
    x, y, z = float(p[0]), float(p[1]), float(p[2])
    nn = np.asarray(nrm, float)
    nn = nn / (np.linalg.norm(nn) + 1e-12)
    # Depth along porch: 0 at doorway (X_OUT=58470), 1 at porch mouth (59392)
    tx = np.clip((x - X_OUT) / (59392.0 - X_OUT), 0.0, 1.0)
    # Vertical exposure under the stone arch: deep shadow high up, bright lower down near mouth
    ty = np.clip((y - 700.0) / (Y_FLOOR - 700.0), 0.0, 1.0)
    # Ambient matches room 60's baked c: ~84..116 warm ochre-stone
    amb = np.array([86.0 + 26.0 * (0.55 * tx + 0.45 * ty),
                    69.0 + 24.0 * (0.55 * tx + 0.45 * ty),
                    46.0 + 22.0 * (0.55 * tx + 0.45 * ty)])
    # Subtle contact darkening near the arch top and threshold floor
    if y < 600.0:
        amb *= 0.90
    elif y > 2400.0:
        amb *= 0.92
    # Direct sun from south-east (SUN = +0.533, -0.71, -0.466), shadowed near the back/top of the porch
    nd = max(0.0, float(np.dot(nn, SUN)))
    sun_open = np.clip((tx * 0.85 + ty * 0.55 - 0.30) / 0.55, 0.0, 1.0)
    # Soft warm hall bounce on inward-facing surfaces near the doorway
    hall_bounce = max(0.0, float(-nn[0])) * (1.0 - tx) * 0.45
    direct = np.array([152.0, 140.0, 116.0]) * (nd * sun_open) + np.array([56.0, 46.0, 36.0]) * hall_bounce
    return direct, amb


def _edge_shade(p, nrm):
    """Slightly muted porch light for the door leaves' seasoned-oak edges."""
    l, c = _porch_shade(p, nrm)
    return l * 0.72, c * 0.90


def _transom_shade(p, nrm):
    """Baked vertex light for the exterior transom and frame at x = X_OUT (matches room 60 tid 1134/1130)."""
    y = float(p[1])
    ty = np.clip((y - 256.0) / (Y_FLOOR - 256.0), 0.0, 1.0)
    c = np.array([82.0 + 30.0 * ty, 66.0 + 28.0 * ty, 42.0 + 26.0 * ty])
    # Lower jambs catch sun near the floor, upper transom sits in the shade of the stone arch
    sun_f = np.clip((y - 1400.0) / 700.0, 0.0, 1.0)
    l = np.array([118.0, 108.0, 90.0]) * sun_f
    return l, c


def _threshold_shade(p, nrm):
    """Smooth transition from hall floor light at X_IN to porch floor light at X_OUT."""
    t = np.clip((float(p[0]) - X_IN) / (X_OUT - X_IN), 0.0, 1.0)
    l = (1.0 - t) * np.array([44.0, 38.0, 31.0]) + t * np.array([133.0, 123.0, 102.0])
    c = (1.0 - t) * np.array([89.0, 56.0, 36.0]) + t * np.array([98.0, 86.0, 74.0])
    return l, c


class FrontDoorHD:
    """Handles HD TRG edits across rooms 10, 11, and 60 so jamb/soffit reveal triangles transfer cleanly."""

    def __init__(self):
        self.reveal_tris = []       # list of (world_pos (3,3), raw VDT (3,)) copied from rooms 10 & 11

    def _collect_and_drop_hall(self, q, room, getv, lay_of, y_lo, y_hi):
        if len(q) == 0:
            return q
        tri = q.reshape(-1, 3)
        V3 = getv(tri.reshape(-1)).reshape(-1, 3)
        p = V3['p'][:, :, :3].astype(float)
        wx = p[:, :, 0] + room.x
        wy = p[:, :, 1]
        wz = p[:, :, 2] + room.z
        lay = V3['n'][:, 0, 3]
        lay_door = lay_of(TID_DOOR_IN)
        lay_black = lay_of(TID_BLACK)
        nx = V3['n'][:, 0, 0].astype(int) - 127

        # 1) Closed door leaves at x == X_OUT facing -x -> drop
        closed_leaf = ((lay == lay_door) & (wx.min(1) >= X_OUT - 2) &
                       (wz.min(1) >= Z_OPEN0 - 4) & (wz.max(1) <= Z_OPEN1 + 4) &
                       (wy.min(1) >= y_lo - 4) & (wy.max(1) <= y_hi + 4))

        # 2) Recessed jambs & top soffit (x in [X_IN, X_OUT], normal perpendicular to x) -> move to room 60
        reveal = ((lay == lay_door) & (~closed_leaf) &
                  (wx.min(1) >= X_IN - 2) & (wx.max(1) <= X_OUT + 2) & (wx.max(1) > X_IN + 8) &
                  (np.abs(nx) < 60) &
                  (wz.min(1) >= Z_OPEN0 - 4) & (wz.max(1) <= Z_OPEN1 + 4) &
                  (wy.min(1) >= y_lo - 4) & (wy.max(1) <= y_hi + 4))
        for ti in np.where(reveal)[0]:
            wpos = np.stack([wx[ti], wy[ti], wz[ti]], 1)
            self.reveal_tris.append((wpos, V3[ti].copy()))

        # 3) Black void-blocker shell behind the doorway (tid 2 at x >= X_OUT overlapping z0..z1) -> drop
        black_door = ((lay == lay_black) & (wx.min(1) >= X_OUT - 4) &
                      (wz.max(1) > Z0 + 2) & (wz.min(1) < Z1 - 2) &
                      (wy.max(1) > Y_FRAME) & (wy.min(1) < Y_FLOOR + 120))

        drop = closed_leaf | reveal | black_door
        return tri[~drop].reshape(-1).astype(np.uint32)

    def fix_room10(self, q, r10, getv, lay_of):
        return self._collect_and_drop_hall(q, r10, getv, lay_of, Y_OPEN, Y_MID)

    def fix_room11(self, q, r11, getv, add_verts, clip_poly, lay_of):
        q = self._collect_and_drop_hall(q, r11, getv, lay_of, Y_MID, Y_FLOOR)
        if len(q) == 0:
            return q
        # Clip the hall checkered floor (tid 23) cleanly at x <= X_IN over the doorway so it meets our threshold
        tri = q.reshape(-1, 3)
        V3 = getv(tri.reshape(-1)).reshape(-1, 3)
        p = V3['p'][:, :, :3].astype(float)
        wx = p[:, :, 0] + r11.x
        wy = p[:, :, 1]
        wz = p[:, :, 2] + r11.z
        lay_floor = lay_of(TID_FLOOR_HALL)
        over = ((V3['n'][:, 0, 3] == lay_floor) & (np.abs(wy - Y_FLOOR) < 2).all(1) &
                (wx.max(1) > X_IN + 1) & (wz.max(1) > Z0 - 16) & (wz.min(1) < Z1 + 16))
        if not over.any():
            return q
        keep = [tri[~over]]
        for ti in np.where(over)[0]:
            if wx[ti].min() >= X_IN - 1:
                continue
            poly = [(V3[ti, j], float(wx[ti, j]), float(wy[ti, j]), float(wz[ti, j])) for j in range(3)]
            poly = clip_poly(poly, 'x', '<=', X_IN, r11)
            if len(poly) < 3:
                continue
            ids = add_verts([pp[0] for pp in poly])
            for k in range(1, len(ids) - 1):
                keep.append(np.array([[ids[0], ids[k], ids[k + 1]]], np.uint32))
        return np.concatenate(keep).astype(np.uint32).reshape(-1)

    def _build_room60_verts(self, r60, lay_of):
        out = []
        lay_in = lay_of(TID_DOOR_IN)
        lay_out_lo = lay_of(TID_DOOR_OUT_LO)
        lay_out_hi = lay_of(TID_DOOR_OUT_HI)
        lay_stone = lay_of(TID_STONE)

        # 1) Original warm-lit wooden jambs & top soffit (x = X_IN..X_OUT), re-anchored to room 60
        for wpos, v3 in self.reveal_tris:
            v3 = v3.copy()
            v3['p'][:, 0] = np.round(wpos[:, 0] - r60.x).astype(np.int16)
            v3['p'][:, 1] = np.round(wpos[:, 1]).astype(np.int16)
            v3['p'][:, 2] = np.round(wpos[:, 2] - r60.z).astype(np.int16)
            out.extend(list(v3))

        # 2) Flush stone threshold slab across the doorway reveal (x = X_IN..X_OUT, z = Z_OPEN0..Z_OPEN1)
        _emit_grid(out, r60,
                   (X_IN, Y_FLOOR, Z_OPEN1), (X_OUT, Y_FLOOR, Z_OPEN1),
                   (X_OUT, Y_FLOOR, Z_OPEN0), (X_IN, Y_FLOOR, Z_OPEN0),
                   (0, 0), (48, 0), (48, 255), (0, 255),
                   2, 4, (0, -1, 0), lay_stone, _threshold_shade)

        # 3) Exterior arched timber transom & jamb posts at x = X_OUT (normal +x)
        #    a) Curved oak arch rim (tid 1134, v = 0..47) following exact stone arch segments
        u_arch = (0, 85, 169, 255, 169, 85, 0)
        for k in range(len(ARCH_Z) - 1):
            za, zb = ARCH_Z[k], ARCH_Z[k + 1]
            ya0, yb0 = ARCH_Y[k], ARCH_Y[k + 1]
            ya1, yb1 = RIM_Y[k], RIM_Y[k + 1]
            ua, ub = u_arch[k], u_arch[k + 1]
            _emit_quad(out, r60,
                       [(X_OUT, ya0, za), (X_OUT, yb0, zb), (X_OUT, yb1, zb), (X_OUT, ya1, za)],
                       [(ua, 0), (ub, 0), (ub, 47), (ua, 47)],
                       (1, 0, 0), lay_out_hi, _transom_shade)
            # b) Vertical weathered oak plank tympanum from arch rim down to transom beam y = Y_FRAME (768)
            #    Clean vertical plank band in tid 1130 (v = 40..112 has zero iron hardware)
            va0 = 40.0 + (ya1 - 453.0) / (Y_FRAME - 453.0) * 72.0
            vb0 = 40.0 + (yb1 - 453.0) / (Y_FRAME - 453.0) * 72.0
            ua_p = 255.0 - ua
            ub_p = 255.0 - ub
            _emit_quad(out, r60,
                       [(X_OUT, ya1, za), (X_OUT, yb1, zb), (X_OUT, Y_FRAME, zb), (X_OUT, Y_FRAME, za)],
                       [(ua_p, va0), (ub_p, vb0), (ub_p, 112.0), (ua_p, 112.0)],
                       (1, 0, 0), lay_out_lo, _transom_shade)

        #    c) Horizontal oak transom beam (y = Y_FRAME..Y_OPEN = 768..835, z = Z0..Z1)
        _emit_grid(out, r60,
                   (X_OUT, Y_FRAME, Z0), (X_OUT, Y_FRAME, ZC),
                   (X_OUT, Y_OPEN, ZC), (X_OUT, Y_OPEN, Z0),
                   (0, 6), (255, 6), (255, 42), (0, 42),
                   3, 1, (1, 0, 0), lay_out_hi, _transom_shade)
        _emit_grid(out, r60,
                   (X_OUT, Y_FRAME, ZC), (X_OUT, Y_FRAME, Z1),
                   (X_OUT, Y_OPEN, Z1), (X_OUT, Y_OPEN, ZC),
                   (255, 6), (0, 6), (0, 42), (255, 42),
                   3, 1, (1, 0, 0), lay_out_hi, _transom_shade)

        #    d) Exterior oak jamb posts (z = Z0..Z_OPEN0 and Z_OPEN1..Z1, y = Y_OPEN..Y_FLOOR)
        for za, zb in ((Z0, Z_OPEN0), (Z_OPEN1, Z1)):
            _emit_grid(out, r60,
                       (X_OUT, Y_OPEN, za), (X_OUT, Y_OPEN, zb),
                       (X_OUT, Y_FLOOR, zb), (X_OUT, Y_FLOOR, za),
                       (4, 42), (26, 42), (26, 112), (4, 112),
                       1, 4, (1, 0, 0), lay_out_lo, _transom_shade)

        # 4) Two 3D open door leaves (south side=-1, north side=+1) standing open in the brick porch
        y_rail = 960.0          # bottom of the exterior top oak rail on each leaf
        for side in (-1, 1):
            orig, u_dir, n_out, n_in = _leaf_frame(side)
            p0o = orig
            p1o = orig + u_dir * LEAF_W
            p0i = p0o + n_in * LEAF_T
            p1i = p1o + n_in * LEAF_T

            # a) Inner panelled wood face (tid 34, full 6-panel leaf u=0..255, v=0..255)
            #    u=0 at hinge (p0i), u=255 at free edge (p1i)
            _emit_grid(out, r60,
                       (p0i[0], LEAF_Y0, p0i[2]), (p1i[0], LEAF_Y0, p1i[2]),
                       (p1i[0], LEAF_Y1, p1i[2]), (p0i[0], LEAF_Y1, p0i[2]),
                       (0, 0), (255, 0), (255, 255), (0, 255),
                       3, 4, n_in, lay_in, _porch_shade)

            # b) Outer plank + ornate iron strap hinges face:
            #    - Top oak rail (y = 838..960, tid 1134 v=0..47, u=0 hinge -> 255 tip)
            _emit_grid(out, r60,
                       (p0o[0], LEAF_Y0, p0o[2]), (p1o[0], LEAF_Y0, p1o[2]),
                       (p1o[0], y_rail, p1o[2]), (p0o[0], y_rail, p0o[2]),
                       (0, 0), (255, 0), (255, 47), (0, 47),
                       3, 1, n_out, lay_out_hi, _porch_shade)
            #    - Upper middle strap hinge (y = 960..1280, tid 1134 v=47..101, u=0 hinge -> 255 tip)
            _emit_grid(out, r60,
                       (p0o[0], y_rail, p0o[2]), (p1o[0], y_rail, p1o[2]),
                       (p1o[0], Y_MID, p1o[2]), (p0o[0], Y_MID, p0o[2]),
                       (0, 47), (255, 47), (255, 101), (0, 101),
                       3, 2, n_out, lay_out_hi, _porch_shade)
            #    - Lower planks, lower strap hinge & kick rail (y = 1280..2554, tid 1130 v=0..255, u=255 hinge -> 0 tip)
            _emit_grid(out, r60,
                       (p0o[0], Y_MID, p0o[2]), (p1o[0], Y_MID, p1o[2]),
                       (p1o[0], LEAF_Y1, p1o[2]), (p0o[0], LEAF_Y1, p0o[2]),
                       (255, 0), (0, 0), (0, 255), (255, 255),
                       3, 4, n_out, lay_out_lo, _porch_shade)

            # c) Leaf edges (meeting stile, hinge stile, top rail, bottom rail) in weathered oak wood
            _emit_grid(out, r60,
                       (p1o[0], LEAF_Y0, p1o[2]), (p1i[0], LEAF_Y0, p1i[2]),
                       (p1i[0], LEAF_Y1, p1i[2]), (p1o[0], LEAF_Y1, p1o[2]),
                       (4, 42), (24, 42), (24, 112), (4, 112),
                       1, 4, u_dir, lay_out_lo, _edge_shade)
            _emit_grid(out, r60,
                       (p0i[0], LEAF_Y0, p0i[2]), (p0o[0], LEAF_Y0, p0o[2]),
                       (p0o[0], LEAF_Y1, p0o[2]), (p0i[0], LEAF_Y1, p0i[2]),
                       (4, 42), (24, 42), (24, 112), (4, 112),
                       1, 4, -u_dir, lay_out_lo, _edge_shade)
            _emit_grid(out, r60,
                       (p0i[0], LEAF_Y0, p0i[2]), (p1i[0], LEAF_Y0, p1i[2]),
                       (p1o[0], LEAF_Y0, p1o[2]), (p0o[0], LEAF_Y0, p0o[2]),
                       (0, 8), (255, 8), (255, 40), (0, 40),
                       3, 1, (0, -1, 0), lay_out_hi, _edge_shade)
            _emit_grid(out, r60,
                       (p0o[0], LEAF_Y1, p0o[2]), (p1o[0], LEAF_Y1, p1o[2]),
                       (p1i[0], LEAF_Y1, p1i[2]), (p0i[0], LEAF_Y1, p0i[2]),
                       (0, 8), (255, 8), (255, 40), (0, 40),
                       1, 1, (0, 1, 0), lay_out_hi, _edge_shade)

        return np.array(out, VDT)

    def post_room60(self, items, r60, getv, add_verts, clip_poly, lay_of, say):
        lay_out_lo = lay_of(TID_DOOR_OUT_LO)
        lay_out_hi = lay_of(TID_DOOR_OUT_HI)
        lay_floor = lay_of(TID_FLOOR_PORCH)
        dropped = clipped = 0
        out = []
        appended = False
        for rec, outs in items:
            if rec[0] != 0:
                out.append((rec, outs))
                continue
            new_outs = []
            for j, part in enumerate(outs):
                q = part.astype(np.int64).reshape(-1, 3)
                if len(q):
                    V3 = getv(q.reshape(-1)).reshape(-1, 3)
                    p = V3['p'][:, :, :3].astype(float)
                    wx = p[:, :, 0] + r60.x
                    wy = p[:, :, 1]
                    wz = p[:, :, 2] + r60.z
                    lay = V3['n'][:, 0, 3]
                    # Drop old closed exterior plank door at x = X_IN
                    old_door = ((np.isin(lay, [lay_out_lo, lay_out_hi])) &
                                (wx.max(1) <= X_IN + 4) & (wz.min(1) >= Z0 - 4) & (wz.max(1) <= Z1 + 4))
                    dropped += int(old_door.sum())
                    # Clip porch floor past x = X_OUT (x < X_OUT is our threshold slab)
                    floor_over = ((~old_door) & (lay == lay_floor) & (np.abs(wy - Y_FLOOR) < 2).all(1) &
                                  (wx.min(1) < X_OUT - 1) & (wz.max(1) > Z0 - 16) & (wz.min(1) < Z1 + 16))
                    keep = [q[~(old_door | floor_over)]]
                    for ti in np.where(floor_over)[0]:
                        if wx[ti].max() <= X_OUT + 1:
                            clipped += 1
                            continue
                        poly = [(V3[ti, k], float(wx[ti, k]), float(wy[ti, k]), float(wz[ti, k])) for k in range(3)]
                        poly = clip_poly(poly, 'x', '>=', X_OUT, r60)
                        if len(poly) < 3:
                            continue
                        ids = add_verts([pp[0] for pp in poly])
                        clipped += 1
                        for k in range(1, len(ids) - 1):
                            keep.append(np.array([[ids[0], ids[k], ids[k + 1]]], np.int64))
                    q = np.concatenate(keep).reshape(-1).astype(np.uint32)
                else:
                    q = part
                if j == 0 and not appended:
                    vnew = self._build_room60_verts(r60, lay_of)
                    new_ids = add_verts(vnew).astype(np.uint32)
                    q = np.concatenate([q, new_ids]).astype(np.uint32)
                    appended = True
                new_outs.append(q)
            out.append((rec, new_outs))
        assert appended, 'frontdoor: room 60 had no opaque record'
        say(f'frontdoor HD: {len(self.reveal_tris)} reveal tris moved from hall to room 60, '
            f'{dropped} old exterior door tris dropped, {clipped} porch floor tris clipped, '
            f'{len(vnew) // 3} new tris added')
        return out
