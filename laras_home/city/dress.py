"""python -B -I run.py dress OLD.trc NEW.trc. Fit the High Street without regenerating the town."""
import sys
import math
import numpy as np

import addcar
import bodies
from kit import M
from mesh import VERTEX
from pack import CHNK, MESH, THING
from street_dress import Plan, ORIGIN, sample, model

PREFIX = 'high_'
LOOSE = dict(bin=34, bouquet=9, roses=12, fruit=41, books=43, cards=14, carton=6, parcel=3, bargain=11, milk=9, bread=4, cheese=7,
             singles=9, empties=5, crate=4, bucket=2, mop=4, broom=4, gas=24, dustbin=8, wicker=1, barrel=28, bags=5, paint=7,
             umbrellas=8, scuttle=6, bowl=1, ladder=9, barrow=16, rope=8, floats=4, anchor=22, rail=18, table=15, chair=6,
             stack=22, tree_sale=13, chalk=7, scooter=4, pram=12, trolley=16, cone=3)
FLAT = {'headline', 'plaque', 'wreath', 'window_box', 'fish', 'pretzel', 'scissors', 'key', 'note', 'clock', 'lamp', 'basket',
        'meter_box', 'vent', 'alarm', 'street_plate', 'hydrant', 'letterbox', 'bell', 'cable', 'post_slot', 'dish'}


def body(name, b):
    x, y, z, u, v, w = b*M
    if name in FLAT or name in ('football', 'washing', 'pennants', 'wire', 'net', 'flag', 'crank', 'coal_hole', 'mat', 'grating', 'drain',
                                 'cup', 'paper', 'butts', 'leaves', 'wrapper', 'flat_box', 'hopscotch') or y > 2*M:
        return None
    part = bodies.box(x, y, z, u, v, w)
    if name in ('ash', 'bollard', 'meter', 'fountain', 'bin', 'bouquet', 'roses', 'planter', 'bay'):
        part = bodies.drum(min(u, .34*M), y, v)
    if name == 'tree':
        part = bodies.drum(.307*M, 0, 2.8*M)
    if name == 'finger':
        part = bodies.drum(.115*M, 0, 3.45*M)
    if name in LOOSE:
        matter = 'wood' if name in ('books', 'bargain', 'crate', 'chalk', 'fruit', 'ladder') else 'plastic' if name in ('bags', 'cone', 'bucket') else 'steel'
        return bodies.loose(matter, LOOSE[name], part, flags=bodies.TOPPLES)
    return bodies.fixed('steel', part)


def rows(sec, old, new, keep, first):
    # BOBS is selected by seed. CARP and TWOS use prop numbers. LAMP and SNDP
    # have positions. ROOM alone names a row of THNG (the plug of a landmark).
    chunks = np.frombuffer(sec[b'CHNK'], CHNK).copy()
    def chunk(t):
        x, z = np.clip((t['p'][:, [0, 2]]/32768).astype(int), 0, 15).T
        return 16*x+z
    ids = np.repeat(np.arange(len(chunks)), chunks['things'][:, 1])
    assert len(ids) <= len(old)
    assert np.array_equal(chunks['things'][:, 0], np.searchsorted(ids, np.arange(len(chunks))))
    # addcar may have left spares outside every span.
    ids = np.r_[ids, np.full(len(old)-len(ids), len(chunks))]
    ids = np.r_[ids[keep], chunk(new)]
    order = np.argsort(ids, kind='stable')
    table = np.concatenate([old[keep], new])[order]
    remap = np.full(len(old), -1)
    remap[keep] = np.argsort(order)[:keep.sum()]
    if b'ROOM' in sec:
        room = np.frombuffer(sec[b'ROOM'], '<i4').reshape(-1, 21).copy()
        q = room[:, -1]
        active = q >= 0
        before = old[q[active]].tobytes()
        q[active] = remap[q[active]]
        assert (q[active] >= 0).all() and before == table[q[active]].tobytes()
        sec[b'ROOM'] = room.tobytes()
    edges = np.searchsorted(ids[order], np.arange(len(chunks)+1))
    chunks['things'] = np.stack((edges[:-1], np.diff(edges)), 1)
    chunks['mesh'] = first+np.arange(len(chunks))
    assert old[keep].tobytes() == table[remap[keep]].tobytes()
    sec[b'CHNK'], sec[b'THNG'] = chunks.tobytes(), table.tobytes()


def refit(src, dst):
    head, order, sec = addcar.load(src)
    old = np.frombuffer(sec[b'THNG'], THING)
    names = sec[b'PNAM'].decode().split('\0')[:-1]
    assert len(names) == head[4]-head[3]
    mesh = np.frombuffer(sec[b'MESH'], MESH)
    b, q = np.frombuffer(sec[b'BODY'], bodies.BODY), np.frombuffer(sec[b'PART'], bodies.PART)
    i = next((i for i, n in enumerate(names) if n.startswith(PREFIX)), len(names))
    cut = head[3]+i
    if i < len(names):
        assert all(n.startswith(PREFIX) for n in names[i:]), 'fit the street last'
        nv, ni = int(mesh[cut]['base']), int(mesh[cut]['first'][0])
        other = np.r_[mesh[:cut], mesh[head[4]:]]
        if (other['base'] < nv).all() and (other['first']+other['count'] <= ni).all():
            sec[b'VERT'], sec[b'INDX'] = sec[b'VERT'][:16*nv], sec[b'INDX'][:4*ni]
        b, q = b[:i], q[:b[i]['first']]
    plan = Plan(head, sec).dress()
    assert len(plan) <= 900
    numbers = {}
    things = np.zeros(len(plan), THING)
    for row, (name, seed, slope, p, a, y, time) in zip(things, plan):
        row['mesh'] = cut+numbers.setdefault((name, seed, slope), len(numbers))
        x, z = ORIGIN*1024+p*M
        row['p'], row['scale'], row['yaw'] = (x, y*M, z), 4096, round(a/math.tau*65536)&65535
        row['tint'] = 0xffffffff
        # Scheduled stock goes back indoors with its body (bit 24 on plain WHEN rows).
        row['flags'], row['seed'] = (8192, time | ((name in LOOSE) << 24)) if time else (0, (int(x)*7919^int(z)*104729)&65535)
    vs, ts = [sec[b'VERT']], [sec[b'INDX']]
    nv, ni = len(vs[0])//16, len(ts[0])//4
    start = ni
    models = np.zeros(len(numbers), MESH)
    mine = {}
    for (name, seed, slope), j in numbers.items():
        k, bounds = sample(name, seed)
        key = PREFIX+name+'.'+str(j)
        mine[key] = (None, 0, None)
        bodies.TABLE[key] = body(name, bounds)
        row = models[j]
        # 0x20000 enables the distant mesh, 0x10000 gives a tree its sway and seasons.
        row['base'], row['flags'] = nv, 0x30000 if name == 'tree' else 0x20000
        pts = []
        scale = max(1/8 if name == 'tree' else 1/16, np.abs(bounds).max()*M/31000)
        for lod in range(3):
            m = k if lod == 0 else model(name, lod, seed)
            v, t, _ = m.finish(scale)
            p = v['p'].astype(float)*scale
            # Cut feet and plinths to the hill, keep posts upright.
            lift = (p[:, [0, 2]]@slope)*np.clip(1-p[:, 1]/(.26*M), 0, 1)
            v['p'][:, 1] = np.rint((p[:, 1]+lift)/scale)
            v['ao'] = v['ao']*(.71+.29*np.clip(p[:, 1]/(.19*M), 0, 1)) if any(slope) else v['ao']
            pts.append(v['p'].astype(float)*scale)
            row['first'][lod], row['count'][lod] = ni, len(t)
            vs.append(v.tobytes())
            ts.append((t+(nv-int(row['base']))).astype('<u4').tobytes())
            nv, ni = nv+len(v), ni+len(t)
        p = np.concatenate(pts)
        r = np.linalg.norm(np.ptp(p, axis=0))/2
        row['c'], row['r'], row['scale'] = (p.min(0)+p.max(0))/2, r, scale
        row['near'] = (np.clip(r*9, 2.5*M, 7*M), np.clip(r*25, 6*M, 23*M), np.clip(r*62, 8*M, 58*M))
        if name in ('window_box', 'basket', 'trough', 'rope', 'tree'):
            row['near'][0] = 4.8*M
        if name in ('grating', 'coal_hole', 'drain', 'paper', 'leaves', 'wrapper', 'butts', 'flat_box'):
            row['near'] = np.array([2.8, 6.5, 13])*M
    things['far'] = models['near'][things['mesh']-cut, 2]
    first = cut+len(numbers)
    rows(sec, old, things, old['mesh'] < cut, first)
    bodyrows, parts = bodies.tables(mine)
    bodyrows['first'] += len(q)
    sec.update({b'VERT': b''.join(vs), b'INDX': b''.join(ts), b'MESH': mesh[:cut].tobytes()+models.tobytes()+mesh[head[4]:].tobytes(),
                b'BODY': b.tobytes()+bodyrows.tobytes(), b'PART': q.tobytes()+parts.tobytes(),
                b'PNAM': b''.join(n.encode()+b'\0' for n in (*names[:i], *mine))})
    head[4] = first
    assert ni-start <= 7500000
    addcar.save(dst, head, order, sec)
    print(len(plan), 'things', len(set(p[0] for p in plan)), 'kinds', len(mine), 'meshes', (ni-start)//3, 'triangles', flush=True)


if __name__ == '__main__':
    refit(*sys.argv[1:])
