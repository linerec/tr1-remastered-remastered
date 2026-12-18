"""CPU surface-type lookup table (GYM.SRF, 'SRF1' v1) for TRR / vroute.

Builds a compact per-sector surface grid aligned to TR1 room sector layout
(``zi + xi * nz`` ordering) from built ``GYM.PHD`` and ``GYM.TRG`` data:

    0 = Asphalt
    1 = Cobbles
    2 = Gravel
    3 = Grass
    4 = Sand
    5 = Snow
    6 = Water

CLI usage:
    python -B -I laras_home/surface_map.py <data_dir> [--out <path>] [--check]
"""
from __future__ import annotations

import argparse
import os
import struct
import sys

import numpy as np

_HERE = os.path.dirname(os.path.abspath(__file__))
if _HERE not in sys.path:
    sys.path.insert(0, _HERE)

from trg import read_trg, read_vertices  # noqa: E402
from trlev import read_level  # noqa: E402

SRF_MAGIC = b'SRF1'
SRF_VERSION = 1
S = 1024

SURF_ASPHALT = 0
SURF_COBBLES = 1
SURF_GRAVEL = 2
SURF_GRASS = 3
SURF_SAND = 4
SURF_SNOW = 5
SURF_WATER = 6

SURF_NAMES = (
    'Asphalt',
    'Cobbles',
    'Gravel',
    'Grass',
    'Sand',
    'Snow',
    'Water',
)

# DDS ID classifications observed across built Westborough + Estate + A37 levels.
_WATER_DDS = {1188}
_SNOW_DDS = {74, 81, 107, 1207, 1208, 1209, 1210, 1211, 1212}
_SAND_DDS = {1189}
_GRASS_DDS = {3040, 3041, 3047, 3048}
_GRAVEL_DDS = {1103, 1113, 1139}
_COBBLES_DDS = {64, 66, 72, 73, 76, 82, 85, 1190, 3025, 3034, 3037, 6101, 6108}
_ASPHALT_DDS = {592, 1200, 6100, 6102}

# Rooms belonging to Church Green where 6101 denotes the gravel PATH corridor.
_CHURCH_GREEN_ROOMS = frozenset((180, 181, 182, 183))


def classify_dds(dds: int, room_id: int = -1, y_floor: int = 0) -> int | None:
    """Map an HD DDS picture ID (plus room/altitude context) to a surface enum."""
    if dds in _WATER_DDS:
        return SURF_WATER
    if dds in _SNOW_DDS:
        return SURF_SNOW
    if dds in _SAND_DDS:
        return SURF_SAND
    if dds in _GRAVEL_DDS:
        return SURF_GRAVEL
    if dds == 6101 and room_id in _CHURCH_GREEN_ROOMS:
        return SURF_GRAVEL
    if dds in _GRASS_DDS:
        return SURF_GRASS
    if dds in _COBBLES_DDS:
        return SURF_COBBLES
    if dds in _ASPHALT_DDS:
        return SURF_ASPHALT
    if y_floor <= -6912 and dds in {64, 66, 72, 73, 76, 82, 85}:
        return SURF_SNOW
    return None


def _point_in_tris_2d(px: float, pz: float, tri_xz: np.ndarray, eps: float = 4.0) -> np.ndarray:
    """Return boolean mask for triangles in ``tri_xz`` (N, 3, 2) containing ``(px, pz)``."""
    ax, az = tri_xz[:, 0, 0], tri_xz[:, 0, 1]
    bx, bz = tri_xz[:, 1, 0], tri_xz[:, 1, 1]
    cx, cz = tri_xz[:, 2, 0], tri_xz[:, 2, 1]
    d1 = (px - bx) * (az - bz) - (ax - bx) * (pz - bz)
    d2 = (px - cx) * (bz - cz) - (bx - cx) * (pz - cz)
    d3 = (px - ax) * (cz - az) - (cx - ax) * (pz - az)
    has_neg = (d1 < -eps) | (d2 < -eps) | (d3 < -eps)
    has_pos = (d1 > eps) | (d2 > eps) | (d3 > eps)
    return ~(has_neg & has_pos)


def _extract_trg_floor_tris(T, L):
    """Extract per-room up-facing type-0 floor triangles from ``T`` for fast sampling."""
    blob = T['blob']
    ni, _ = struct.unpack_from('<II', blob)
    idx_arr = np.frombuffer(blob, '<u4', ni, 8)
    verts = read_vertices(blob)
    ids = T['ids']
    out = []
    n_rooms = len(L.rooms)
    for rid in range(n_rooms):
        rm = L.rooms[rid]
        tr = T['rooms'][rid]
        xz_list = []
        y_list = []
        dds_list = []
        if tr['n44'] > 0:
            for rec_i in range(tr['n44']):
                rtype, _, _, _, _, s0, c0, *_ = struct.unpack_from('<i4f6i', tr['r44'], rec_i * 44)
                if rtype != 0 or c0 <= 0:
                    continue
                ti = idx_arr[s0:s0 + c0]
                tv = verts[ti]
                ny = tv['n'][:, 1].reshape(-1, 3)[:, 0]
                up = ny <= 110
                if not np.any(up):
                    continue
                pts = tv['p'][:, :3].astype(np.float64).reshape(-1, 3, 3)[up]
                pts[:, :, 0] += rm.x
                pts[:, :, 2] += rm.z
                n3 = tv['n'][:, 3].reshape(-1, 3)[:, 0][up]
                # Map layer -> DDS ID (skip non-TRG engine slots).
                valid = (n3 >= 1) & (n3 <= len(ids))
                if not np.any(valid):
                    continue
                pts = pts[valid]
                n3 = n3[valid]
                xz_list.append(pts[:, :, (0, 2)])
                y_list.append(pts[:, :, 1].mean(axis=1))
                dds_list.append(np.array([ids[int(k) - 1] for k in n3], dtype=np.int32))
        if xz_list:
            tri_xz = np.concatenate(xz_list, axis=0)
            tri_y = np.concatenate(y_list, axis=0)
            tri_dds = np.concatenate(dds_list, axis=0)
            tri_surf = np.full(len(tri_dds), -1, dtype=np.int8)
            for idx_t, (d_id, y_val) in enumerate(zip(tri_dds, tri_y)):
                s_id = classify_dds(int(d_id), room_id=rid, y_floor=int(y_val))
                if s_id is not None:
                    tri_surf[idx_t] = s_id
            keep = tri_surf >= 0
            tri_xz = tri_xz[keep]
            tri_y = tri_y[keep]
            tri_surf = tri_surf[keep]
        else:
            tri_xz = np.zeros((0, 3, 2), dtype=np.float64)
            tri_y = np.zeros((0,), dtype=np.float64)
            tri_surf = np.zeros((0,), dtype=np.int8)
        out.append((tri_xz, tri_y, tri_surf))
    return out


def _default_room_surface(rid: int, rm, wx: int, wz: int, y_floor: int) -> int:
    """Fallback classification when no matching TRG floor triangle covers a sector."""
    if rm.flags & 1:
        return SURF_WATER
    if rid in _CHURCH_GREEN_ROOMS:
        return SURF_GRASS
    if rid in (80, 81, 82, 78, 79, 83, 84, 85):
        if rid == 81 and 38 <= wz <= 41:
            return SURF_GRAVEL
        if rid in (81, 82) and 88 <= wx <= 90 and wz >= 42:
            return SURF_GRAVEL
        return SURF_GRASS
    if rid == 77 or rid == 199:
        return SURF_GRAVEL
    return SURF_ASPHALT


def classify_level(L, T=None, override_fn=None) -> list[dict]:
    """Return ``room_count`` surface records aligned with ``L.rooms`` sectors.

    Each returned dict has ``room_x``, ``room_z``, ``nx``, ``nz``, ``surfaces``
    (``bytes`` of length ``nx * nz`` in ``zi + xi * nz`` order).
    If ``override_fn(rid, wx, wz, sec, cur_surf) -> int | None`` is given, any
    non-None return value overrides the derived surface ID.
    """
    trg_tris = _extract_trg_floor_tris(T, L) if T is not None else None
    records = []
    for rid, rm in enumerate(L.rooms):
        nx, nz = rm.nx, rm.nz
        rx0, rz0 = rm.x // S, rm.z // S
        buf = bytearray(nx * nz)
        is_water_room = bool(rm.flags & 1)

        if trg_tris is not None:
            tri_xz, tri_y, tri_surf = trg_tris[rid]
            if len(tri_xz):
                x0_bb = tri_xz[:, :, 0].min(axis=1)
                x1_bb = tri_xz[:, :, 0].max(axis=1)
                z0_bb = tri_xz[:, :, 1].min(axis=1)
                z1_bb = tri_xz[:, :, 1].max(axis=1)
        else:
            tri_xz = np.zeros((0, 3, 2), dtype=np.float64)

        for xi in range(nx):
            wx = rx0 + xi
            cx = (wx + 0.5) * S
            for zi in range(nz):
                wz = rz0 + zi
                cz = (wz + 0.5) * S
                sec = rm.sectors[xi * nz + zi]
                f = sec[3]
                y_floor = rm.yb if f == -127 else f * 256

                if is_water_room:
                    surf = SURF_WATER
                elif len(tri_xz):
                    ymask = (np.abs(tri_y - y_floor) <= 512.0) if f != -127 else np.ones(len(tri_y), dtype=bool)
                    cand = np.where(
                        (x0_bb <= cx + 4.0) & (cx - 4.0 <= x1_bb)
                        & (z0_bb <= cz + 4.0) & (cz - 4.0 <= z1_bb)
                        & ymask
                    )[0]
                    hit_surfs = None
                    hit_y = None
                    if len(cand):
                        in_tri = _point_in_tris_2d(cx, cz, tri_xz[cand])
                        if np.any(in_tri):
                            sel = cand[in_tri]
                            hit_surfs = tri_surf[sel]
                            hit_y = tri_y[sel]
                        elif len(cand):
                            hit_surfs = tri_surf[cand]
                            hit_y = tri_y[cand]

                    if hit_surfs is not None and len(hit_surfs):
                        if f != -127:
                            order = np.argsort(np.abs(hit_y - y_floor), kind='mergesort')
                        else:
                            # For scenery/wall sectors pick lowest (largest Y) upward terrain surface.
                            order = np.argsort(-hit_y, kind='mergesort')
                        surf = int(hit_surfs[order[0]])
                    else:
                        surf = _default_room_surface(rid, rm, wx, wz, y_floor)
                else:
                    surf = _default_room_surface(rid, rm, wx, wz, y_floor)

                if override_fn is not None:
                    ov = override_fn(rid, wx, wz, sec, surf)
                    if ov is not None:
                        surf = int(ov)
                buf[xi * nz + zi] = surf

        records.append({
            'room_x': int(rm.x),
            'room_z': int(rm.z),
            'nx': int(nx),
            'nz': int(nz),
            'surfaces': bytes(buf),
        })
    return records


def pack_srf(records: list[dict]) -> bytes:
    """Serialize ``records`` to the binary ``SRF1`` container format."""
    out = bytearray(struct.pack('<4sHH', SRF_MAGIC, SRF_VERSION, len(records)))
    for rec in records:
        nx = int(rec['nx'])
        nz = int(rec['nz'])
        surf = bytes(rec['surfaces'])
        if len(surf) != nx * nz:
            raise ValueError(f'surface payload size {len(surf)} != nx*nz ({nx*nz})')
        out += struct.pack('<iiHH', int(rec['room_x']), int(rec['room_z']), nx, nz)
        out += surf
    return bytes(out)


def unpack_srf(data: bytes) -> tuple[int, list[dict]]:
    """Deserialize and structurally validate a ``SRF1`` byte buffer."""
    if len(data) < 8:
        raise ValueError('SRF buffer too short for header')
    magic, version, room_count = struct.unpack_from('<4sHH', data, 0)
    if magic != SRF_MAGIC:
        raise ValueError(f'bad SRF magic: {magic!r}')
    if version != SRF_VERSION:
        raise ValueError(f'unsupported SRF version: {version}')
    off = 8
    rooms = []
    for rid in range(room_count):
        if off + 12 > len(data):
            raise ValueError(f'truncated SRF header at room {rid}')
        rx, rz, nx, nz = struct.unpack_from('<iiHH', data, off)
        off += 12
        sz = nx * nz
        if off + sz > len(data):
            raise ValueError(f'truncated SRF sector payload at room {rid}')
        surf = data[off:off + sz]
        off += sz
        if surf and max(surf) > SURF_WATER:
            raise ValueError(f'invalid surface id {max(surf)} in room {rid}')
        rooms.append({'room_x': rx, 'room_z': rz, 'nx': nx, 'nz': nz, 'surfaces': surf})
    if off != len(data):
        raise ValueError(f'trailing {len(data) - off} bytes in SRF payload')
    return version, rooms


def read_srf(path: str) -> tuple[int, list[dict]]:
    """Read and unpack an ``SRF1`` file from ``path``."""
    with open(path, 'rb') as f:
        return unpack_srf(f.read())


def write_srf(path: str, L, T=None, override_fn=None) -> bytes:
    """Classify ``L`` (+ optional ``T``) and write ``GYM.SRF`` to ``path``."""
    records = classify_level(L, T=T, override_fn=override_fn)
    blob = pack_srf(records)
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    with open(path, 'wb') as f:
        f.write(blob)
    return blob


def validate_srf(path_or_bytes, L=None) -> list[dict]:
    """Validate an ``SRF1`` file or bytes buffer, optionally against ``L.rooms``."""
    if isinstance(path_or_bytes, (bytes, bytearray, memoryview)):
        _, rooms = unpack_srf(bytes(path_or_bytes))
    else:
        _, rooms = read_srf(path_or_bytes)
    if L is not None:
        if len(rooms) != len(L.rooms):
            raise ValueError(f'SRF room_count {len(rooms)} != level rooms {len(L.rooms)}')
        for rid, (rec, rm) in enumerate(zip(rooms, L.rooms)):
            if (rec['room_x'], rec['room_z'], rec['nx'], rec['nz']) != (rm.x, rm.z, rm.nx, rm.nz):
                raise ValueError(f'SRF geometry mismatch on room {rid}')
    return rooms


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description='Generate and validate DATA/GYM.SRF.')
    ap.add_argument('data_dir', help='Directory containing GYM.PHD and GYM.TRG')
    ap.add_argument('--out', help='Output GYM.SRF path (defaults to <data_dir>/GYM.SRF)')
    ap.add_argument('--check', action='store_true', help='Validate existing GYM.SRF against GYM.PHD')
    args = ap.parse_args(argv)

    phd_path = os.path.join(args.data_dir, 'GYM.PHD')
    trg_path = os.path.join(args.data_dir, 'GYM.TRG')
    out_path = args.out or os.path.join(args.data_dir, 'GYM.SRF')
    L = read_level(phd_path)
    if args.check:
        rooms = validate_srf(out_path, L)
        print(f'SRF OK: {len(rooms)} rooms validated')
        return 0
    T = read_trg(trg_path, verbose=False) if os.path.exists(trg_path) else None
    blob = write_srf(out_path, L, T=T)
    rooms = validate_srf(blob, L)
    counts = np.bincount(np.frombuffer(b''.join(r['surfaces'] for r in rooms), dtype=np.uint8), minlength=7)
    summary = ', '.join(f'{name}={int(counts[i])}' for i, name in enumerate(SURF_NAMES))
    print(f'Wrote {out_path} ({len(blob)} bytes, {len(rooms)} rooms): {summary}')
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
