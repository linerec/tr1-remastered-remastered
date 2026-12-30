"""run.py fit_v_quay OLD NEW. Clear the fairway beside the fuel berth."""
import sys
import struct
from pathlib import Path

import numpy as np
import addcar
import bodies
from pack import CHNK, MESH, THING, VERTEX

M = 434.


def refit(old, new):
    if old.resolve() == new.resolve():
        raise ValueError('two folders required')
    head, order, sec = addcar.load(old/'city.trc')
    new.mkdir(exist_ok=True, parents=True)
    dst = str(new/'city.trc')
    if b'VQAY' in sec:
        return addcar.save(dst, head, order, sec)
    things = np.frombuffer(sec[b'THNG'], THING).copy()
    chunks = np.frombuffer(sec[b'CHNK'], CHNK).copy()
    mesh = np.frombuffer(sec[b'MESH'], MESH).copy()
    names = sec[b'PNAM'].decode().split('\0')
    vert = np.frombuffer(sec[b'VERT'], VERTEX)
    idx = np.frombuffer(sec[b'INDX'], '<u4')
    body = np.frombuffer(sec[b'BODY'], bodies.BODY).copy()
    bob = np.frombuffer(sec[b'BOBS'], '<u4').reshape(-1, 8)
    parts = []
    first = head[3]

    def solid(k, boxes):
        row = body[k-first]
        row['first'] = len(sec[b'PART'])//32+len(parts)
        row['kind'], row['matter'], row['parts'] = 1, 10, len(boxes)
        row['mass'], row['friction'], row['bounce'] = 1600, .55, .15
        ends = np.array(boxes).reshape(-1, 2, 3)*M
        lo, hi = ends[:, 0].min(0), ends[:, 1].max(0)
        row['half'], row['mid'] = (hi-lo)/2, (hi+lo)/2
        for a, b in ends:
            assert (b > a).all()
            parts.append((0, 0, 1/len(boxes), (b-a)/2, (a+b)/2))

    def triangles(k, lod):
        m = mesh[k]
        a = int(m['first'][lod])
        t = idx[a:a+int(m['count'][lod])].reshape(-1, 3)
        used, local = np.unique(t, return_inverse=True)
        p = vert[used+m['base']]['p'].astype(float)*m['scale']/M
        return t, p[local.reshape(t.shape)]

    moving = np.flatnonzero((things['flags'] & 0x4000) != 0)
    afloat = moving[bob[things[moving]['seed'], 0] == 0]
    # Mesh sections at the waterline. The animated props had no BODY.
    for k in np.unique(things[afloat]['mesh']):
        name = names[k-first]
        if body[k-first]['parts']:
            continue
        _, tri = triangles(k, 0)
        p = tri.reshape(-1, 3)
        p = p[(p[:, 1] >= -1.5) & (p[:, 1] <= 1.35)]
        if len(p) == 0:
            raise ValueError(name)
        l, b = np.max(np.abs(p[:, (0, 2)]), 0)
        if name == 'fish_beamer':
            b = min(b, 3.65)
        top = min(1.3, p[:, 1].max())
        boxes = []
        cuts = np.linspace(-l, l, 12)
        for a, d in zip(cuts, cuts[1:]):
            q = p[(p[:, 0] >= a-.01) & (p[:, 0] <= d+.01)]
            width = min(b, max(.15, np.abs(q[:, 2]).max())) if len(q) else b
            boxes.append((a, -.55, -width, d, top, width))
        solid(k, boxes)
    # Leave a long clear side of the pontoon for the runabout. Keep the
    # original vertex bank and append only the surviving triangle indices.
    k = names.index('pontoon')+first
    for lod in range(3):
        t, tri = triangles(k, lod)
        keep = ~((tri[:, :, 0].min(1) > -6) & (tri[:, :, 2].max(1) > 1.38))
        mesh[k]['first'][lod] = len(sec[b'INDX'])//4
        mesh[k]['count'][lod] = t[keep].size
        sec[b'INDX'] += t[keep].tobytes()
    boxes = [(-30, -.35, -1.36, 30, .45, 1.36)]
    for x in np.linspace(-30, 30, 8):
        for side in (-1, 1):
            if x > -6 and side > 0:
                continue
            z, Z = sorted((1.3*side, 9.7*side))
            boxes.append((x-.45, -.2, z, x+.45, .4, Z))
            z = 10*side
            boxes.append((x-.19, -5, z-.19, x+.19, 7.7, z+.19))
    solid(k, boxes)
    # The sailing club's summer moorings. Keep row numbers and bob phases.
    moved = 0
    for i in afloat:
        a = things[i]
        u, _, v = a['p']/1024
        if 336.8 < u < 352 and 246 < v < 252.45:
            a['p'][0] = (371+6*(moved % 5))*1024
            a['p'][2] = (257-7*(moved//5))*1024
            a['yaw'] = 16200
            moved += 1
            for c in chunks:
                start, count = c['things']
                if start <= i < start+count:
                    c['r'] = max(c['r'], np.linalg.norm(c['c']-a['p'])+10*M)
                    break
    print('summer moorings', moved, 'new hull and pontoon boxes', len(parts))
    sec[b'PART'] += np.array(parts, bodies.PART).tobytes()
    for tag, a in ((b'BODY', body), (b'THNG', things), (b'CHNK', chunks), (b'MESH', mesh)):
        sec[tag] = a.tobytes()
    # Bit 1 means the boat reports a landing, never a swimmer or a pedestrian.
    for name, u, v, en, ko in (
            ('boat_slip', 362, 124, 'All Hands', '전원 승선'),
            ('boat_barge', 383, 211, 'Half Afloat', '반쯤 잠긴 바지선'),
            ('boat_dredger', 399, 232, 'Mind the Bucket', '준설기 조심')):
        sec[b'GAPS'] += struct.pack('<20sIHHfI', name.encode(), len(sec[b'GWRD'])//260,
                                    2, 2, 0, len(sec[b'TPTS'])//16)
        for distance in (3, 10):
            sec[b'TPTS'] += struct.pack('<4f', u*1024, -2560, v*1024+distance*M, 3*M)
        sec[b'GWRD'] += struct.pack('<I128s128s', 4, en.encode('utf-16le'), ko.encode('utf-16le'))
    assert len(sec[b'GAPS']) <= 512*36
    print('gaps', len(sec[b'GAPS'])//36)
    sec[b'VQAY'] = bytes([1])
    order.append((b'VQAY', 1))
    addcar.save(dst, head, order, sec)


if __name__ == '__main__':
    refit(*map(Path, sys.argv[1:]))
