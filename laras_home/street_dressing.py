"""Westborough detail attached to the local scenery recipe, baked into the HD stage."""
from __future__ import annotations

from collections import defaultdict
from math import cos, radians, sin, tau
from random import Random

import numpy as np

from assetlib.readers import TRG_REC44, TRG_VDT


class StreetDressing:
    """Keep small items with their parent when an editor draft moves or removes it."""

    def __init__(self):
        self.shade = defaultdict(list)
        self.yard = False

    def attach(self, target, p, rec):
        tag = p.get('dressing')
        if not tag:
            return
        room = rec['room']
        x0, x1, top, bottom, z0, z1 = rec['world_bbox']
        if abs(bottom - 2560) <= 32:
            x, z = (x0+x1)/2, (z0+z1)/2
            if tag == 'tree':
                self.shade[room].append((x, z, (x1-x0)*.69, (z1-z0)*.69, .37))
                x, _, z = rec['pos']
                self.shade[room].append((x, z, 610, 610, .48))
            else:
                self.shade[room].append((x, z, (x1-x0)*.68+135, (z1-z0)*.68+135, .49))
        if tag == 'lorry':
            _tailboard(target, rec)
            self.yard |= room == 186
        if tag in ('tea', 'apples', 'pears', 'oranges'):
            self._tableware(target, rec, tag, top)

    @staticmethod
    def _tableware(target, rec, tag, top):
        # Local units follow the donor's centre, top plane and dimensions.
        is_tea = tag == 'tea'
        expected = 'tr3:static:ANTARC:0' if is_tea else 'tr3:static:ANTARC:12'
        if rec['asset_id'] != expected:
            raise ValueError(f'{tag} needs {expected}')
        room = rec['room']
        rm = target.L.rooms[room]
        x, _, z = rec['pos']
        k = rec['scale']
        angle = radians(rec['yaw_deg'])
        points, colours, faces = [], [], []

        def lathe(u, v, rings, count):
            # Each ring carries a radius, a height and a ceramic or fruit tint.
            prev = []
            for radius, height, rgb in rings:
                ring = []
                for j in range(count if radius else 1):
                    a = j*tau/count
                    dx, dz = u+radius*cos(a), v+radius*sin(a)
                    ring.append(len(points))
                    points.append((x-rm.x+k*(dx*cos(angle)+dz*sin(angle)), top-height*k,
                                   z-rm.z+k*(dz*cos(angle)-dx*sin(angle))))
                    colours.append(rgb)
                if prev:
                    for j in range(count):
                        a, b = prev[j % len(prev)], prev[(j+1) % len(prev)]
                        c, d = ring[j % len(ring)], ring[(j+1) % len(ring)]
                        if a != b:
                            faces.append((a, b, c))
                        if c != d:
                            faces.append((c, b, d))
                prev = ring

        if is_tea:
            china, rim, tea = (165, 158, 133), (33, 76, 85), (57, 25, 13)
            for u, v in ((-35, 173), (52, -190)):
                lathe(u, v, [(51, 0, china), (78, 9, rim), (79, 13, china), (53, 7, china),
                             (24, 7, china), (41, 49, china), (40, 54, rim), (36, 52, china),
                             (35, 47, tea), (0, 47, tea)], 14)
            lathe(-101, 20, [(26, 0, rim), (28, 64, rim), (21, 72, china), (19, 86, rim),
                             (0, 86, rim)], 10)
        else:
            tint = {'apples': (103, 21, 14), 'pears': (91, 107, 34), 'oranges': (141, 65, 12)}[tag]
            rng = Random(37)
            for row in range(4):
                for col in range(4):
                    rgb = tuple(int(t*rng.uniform(.70, 1.14)) for t in tint)
                    h = rng.randint(35, 47)
                    # The loose fruit sinks into the existing fill beneath the lips of the crate.
                    lathe(91+110*col+rng.randint(-4, 4), 91+110*row+rng.randint(-4, 4),
                          [(34, -53, rgb), (52, -17, rgb), (37, h-10, rgb), (13, h, rgb),
                           (0, h-8, (63, 44, 15))], 7)
        pos = np.rint(points).astype(np.int32)
        if np.abs(pos).max() >= 32767:
            raise ValueError(f'Dressing outside room {room} vertex range')
        tri = np.array(faces)[:, [0, 2, 1]]
        a, b, c = pos[tri].transpose(1, 0, 2)
        # Westborough's clockwise winding. Average the face normals around each ring.
        normal = np.cross(c-a, b-a)
        normal = normal / np.maximum(1., np.linalg.norm(normal, axis=1, keepdims=True))
        normals = np.zeros(pos.shape)
        np.add.at(normals, tri.ravel(), normal.repeat(3, axis=0))
        normals /= np.maximum(.001, np.linalg.norm(normals, axis=1, keepdims=True))
        verts = np.zeros(len(pos), dtype=TRG_VDT)
        verts['p'][:, :3] = pos
        verts['n'][:, :3] = np.rint(127 + normals*127)
        verts['n'][:, 3] = target.trg_ids.index(1200)+1
        verts['l'][:, 3], verts['c'][:, 3] = 106, 142
        verts['c'][:, :3] = np.array(colours) * (.72 - .24*normals[:, 1:2])
        verts['l'][:, :3] = np.array(colours) * .8
        target._trg_room_additions[room].append({
            'rtype': 0, 'params': (0.,)*4, 'verts': verts, 'indices': tri.ravel().astype('<u4'), 'pass': 0,
        })
        rec['hd_tris'] += len(tri)
        rec['world_bbox'][2] = int(pos[:, 1].min())

    def finish(self, target):
        """Shade only opaque, horizontal street surfaces. Leave collision and all other passes intact."""
        if not self.shade:
            return
        vertices, indices = [target._trg_v_base], [target._trg_idx_base]
        nv, ni = len(vertices[0]), len(indices[0])
        layers = {i+1 for i, tid in enumerate(target.trg_ids) if tid in (6101, 6100, 3041, 592)}
        for room, shadows in self.shade.items():
            rm = target.L.rooms[room]
            rec = target.T['rooms'][room]
            records = bytearray(rec['r44'])
            for j, fields in enumerate(TRG_REC44.iter_unpack(rec['r44'])):
                if fields[0] != 0 or fields[6] == 0:
                    continue
                start, count = fields[5:7]
                ids = indices[0][start:start+count].reshape(-1, 3)
                tri = vertices[0][ids]
                mask = ((tri['p'][:, :, 1] == 2560) & (tri['n'][:, :, 1] == 0)
                        & np.isin(tri['n'][:, :, 3], list(layers))).all(1)
                mask &= np.ptp(tri['n'][:, :, 3], axis=1) == 0
                if not mask.any():
                    continue
                ground = tri[mask]
                origin = np.array([rm.x, rm.z])
                coords = ground['p'][:, :, [0, 2]] + origin
                lo, hi = coords.min(1), coords.max(1)
                near = np.zeros(len(ground), dtype=bool)
                for x, z, w, d, _ in shadows:
                    near |= ((hi[:, 0] >= x-w) & (lo[:, 0] <= x+w)
                             & (hi[:, 1] >= z-d) & (lo[:, 1] <= z+d))
                # Re-tile the old service yard up to the existing drive.
                if room == 186 and self.yard and 6100 in target.trg_ids:
                    centre = coords.mean(1)/1024
                    yard = ((centre[:, 0] >= 33) & (centre[:, 0] < 40)
                            & (centre[:, 1] >= 301) & (centre[:, 1] < 306))
                    near |= yard
                    ground['n'][yard, :, 3] = target.trg_ids.index(6100)+1
                    ground['l'][yard, :, :3] = (102, 99, 94)
                    ground['c'][yard, :, :3] = (86, 83, 80)
                if not near.any():
                    continue
                mask[mask] = near
                new = _shade_faces(ground[near], origin, shadows)
                new, local = np.unique(new, return_inverse=True)
                opaque = np.concatenate((ids[~mask].ravel(), local.ravel().astype('<u4')+nv))
                vertices.append(new)
                indices.append(opaque)
                # The game walks the three ranges consecutively, including the original alpha passes.
                for p in (7, 9):
                    begin, size = fields[p:p+2]
                    indices.append(indices[0][begin:begin+size])
                cut, blend = fields[8], fields[10]
                TRG_REC44.pack_into(records, j*44, *fields[:5], ni, len(opaque), ni+len(opaque),
                                    cut, ni+len(opaque)+cut, blend)
                nv += new.size
                ni += len(opaque)+cut+blend
            rec['r44'] = bytes(records)
        target._trg_v_base = np.concatenate(vertices)
        target._trg_idx_base = np.concatenate(indices)


def _tailboard(target, rec):
    """Fit a folded canvas back, plank tailgate, straps and reflectors to the open load bed."""
    if rec['asset_id'] != 'tr3:static:COMPOUND:20':
        raise ValueError('The load bed dimensions are specific to the covered lorry')
    room = rec['room']
    rm = target.L.rooms[room]
    x, y, z = rec['pos']
    k, angle = rec['scale'], radians(rec['yaw_deg'])
    faces = []

    def panel(left, right, low, high, depth, colour):
        for u, h in ((left, low), (left, high), (right, high), (right, low)):
            faces.append((x-rm.x + k*(u*cos(angle)-depth*sin(angle)), y-k*h,
                          z-rm.z - k*(depth*cos(angle)+u*sin(angle)), *colour))

    # The upper edge follows the two chamfers in the hoop.
    for j in range(16):
        u = -800+100*j
        shade = [46, 55, 49, 42, 47, 53, 45][j % 7]
        panel(u, u+100, 825, 1758, 2180, (shade, shade-3, shade-6))
        for index, edge in ((-3, u), (-2, u+100)):
            px, _, pz, *col = faces[index]
            height = 1758 - max(abs(edge)-440, 0)*.54
            faces[index] = (px, y-k*height, pz, *col)
    for j in range(4):
        panel(-800, 800, 363+120*j, 480+120*j, 2210, (68+j*4, 46+j*2, 32))
    for sign in (-1, 1):
        for cx in (sign*410, sign*720):
            panel(cx-19, cx+19, 367, 849, 2216, (30, 30, 29))
            panel(cx-9, cx+9, 849, 1567, 2187, (34, 32, 31))
        panel(sign*636-82, sign*636+82, 243, 351, 2205, (32, 31, 28))
        panel(sign*636-68, sign*636+68, 264, 337, 2211, (133, 18, 12))
    panel(-720, 720, 193, 243, 2210, (40, 42, 43))
    panel(-177, 177, 257, 347, 2204, (126, 100, 47))
    raw = np.rint(faces).astype(np.int32)
    if np.abs(raw[:, :3]).max() >= 32767:
        raise ValueError('Lorry outside room vertex range')
    v = np.zeros(len(raw), dtype=TRG_VDT)
    v['p'][:, :3] = raw[:, :3]
    v['n'][:, :3] = np.rint([127-127*sin(angle), 127, 127-127*cos(angle)])
    v['n'][:, 3] = target.trg_ids.index(1200)+1
    v['l'][:, 3], v['c'][:, 3] = 106, 142
    v['l'][:, :3] = raw[:, 3:]*.6
    v['c'][:, :3] = raw[:, 3:]
    ix = np.arange(len(v), dtype='<u4').reshape(-1, 4)[:, [0, 1, 2, 0, 2, 3]].ravel()
    target._trg_room_additions[room].append({
        'rtype': 0, 'params': (0.,)*4, 'verts': v, 'indices': ix, 'pass': 0,
    })
    rec['hd_tris'] += len(ix)//3


def _shade_faces(tri, origin, shadows):
    # Quarter each triangle twice; only colour/light change on the interpolated
    # surface. Integer UVs, normals and wide texture layers stay in their domains.
    for _ in range(2):
        mid = np.empty_like(tri)
        for field in ('p', 'l', 'n', 'c'):
            values = tri[field].astype(np.int32)
            mid[field] = (values + np.roll(values, -1, axis=1)) // 2
        tri = np.concatenate((tri, mid), axis=1)[:, [0,3,5, 3,1,4, 5,4,2, 3,4,5]].reshape(-1, 3)
    v = tri.ravel()
    x, z = (v['p'][:, [0, 2]] + origin).T
    ao = np.zeros(len(v))
    for cx, cz, rx, rz, strength in shadows:
        radius = ((x-cx)/rx)**2 + ((z-cz)/rz)**2
        ao = np.maximum(ao, strength * np.maximum(0., 1-radius)**2)
    for field in ('l', 'c'):
        v[field][:, :3] = np.rint(v[field][:, :3]*(1-ao[:, None]))
    return v
