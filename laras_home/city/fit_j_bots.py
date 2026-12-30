"""run.py fit_j_bots OLD NEW. Keep the street picture and all its instance numbers.
JANS: prop, stationary and hinged parts (-1 if none), response, contact box
and hinge in the original model frame. Only the moving picture uses the parts.
"""
from collections import Counter
from pathlib import Path
import re
import struct
import sys

import numpy as np

import addcar
import bodies
from fit_loose import KINDS, ROW
from pack import THING, MESH, CHNK, VERTEX

ANS = struct.Struct('<IiiI9f')
WAYS = ('board basket lamp swing wash rotor pennant canopy bell buoy basin grate '
        'slate sack glass foliage rubber wood metal stone wire vane bicycle').split()
PORTABLE = {
    'car_binbag': ('bag', 118, 111, 3.8), 'car_binbag2': ('bag', 155, 116, 6.4),
    'brick_ends': ('board', 43, 10, 2.1), 'dropped_glove': ('bundle', 39, 5, .13),
    'yard97_cone': ('cone', 76, 155, 2.7), 'yard97_dustbin': ('bin', 114, 168, 12),
    'grip_tea_tray': ('board', 128, 72, 2.6), 'grip_railway_lantern': ('bucket', 80, 136, 3.4),
    'grip_toy_plane': ('board', 129, 59, 1.3), 'grip_kite': ('paper', 100, 20, .32),
    'yard97_gnome': ('pot', 61, 112, 2.7),
    'print2_flower_bucket': ('bucket', 79, 124, 3.8),
}
DRUM = {'yard97_barrel': 29, 'yard97_cable_drum': 61, 'high_barrel': 28}


def family(name):
    return re.sub(r'[._]-?\d+$', '', name)


def answer(n, b):
    if n in ('dropped_glove', 'grip_kite'):
        return 'sack'
    if n == 'brick_ends':
        return 'stone'
    if n in ('grip_railway_lantern', 'grip_tea_tray'):
        return 'metal'
    if n == 'grip_toy_plane':
        return 'wood'
    if n in ('shops2_pub_sign', 'high_key', 'high_pretzel', 'high_scissors'):
        return 'board'
    if n in ('shops2_hanging_basket', 'yard97_basket', 'high_basket'):
        return 'basket'
    if n in ('shops2_pub_lantern', 'yard97_lamp'):
        return 'lamp'
    if n in ('greens_swings', 'yard97_swing'):
        return 'swing'
    if n in ('greens_washing', 'yard97_line'):
        return 'wash'
    if n in ('greens_dryer', 'yard97_rotary'):
        return 'rotor'
    if n in ('grip_flags', 'high_pennants'):
        return 'pennant'
    if n == 'yard97_awning':
        return 'canopy'
    if n == 'high_bell':
        return 'bell'
    if n.startswith(('shore_buoy', 'buoy_')):
        return 'buoy'
    if n in ('high_fountain', 'high_trough', 'yard97_birdbath', 'yard97_trough', 'yard97_fountain'):
        return 'basin'
    if n in ('high_coal_hole', 'high_grating', 'high_drain', 'yard97_coalhole', 'yard97_cobbled_drain', 'tree_pit_grate'):
        return 'grate'
    if n.startswith('roof2_slip_'):
        return 'slate'
    if n in ('yard97_sacks', 'yard97_nets', 'greens_tennis_net'):
        return 'sack'
    if n in ('yard97_bottles', 'yard97_milk'):
        return 'glass'
    if n in ('greens_reed_clump', 'greens_daisy_tuft', 'yard97_roses', 'greens_shrubbery',
             'yard97_border', 'yard97_flowerbox', 'grip_seedlings', 'grip_tomatoes', 'high_window_box'):
        return 'foliage'
    if n == 'yard97_tyres':
        return 'rubber'
    if n in ('yard97_chain', 'high_wire', 'greens_chains_east', 'greens_chains_west'):
        return 'wire'
    if n in ('grip_weathercock', 'high_flag', 'greens_putting_flag', 'shore_flag0', 'shore_flag1'):
        return 'vane'
    if n in ('grip_drain', 'grip_lamp', 'grip_hoist', 'yard97_aerial'):
        return 'metal'
    if n == 'high_bicycle':
        return 'bicycle'
    if n.startswith(('obj2_gate_', 'greens_gate_open')):
        return 'wood' if 'wood' in n else 'metal'
    # Only short, grounded fixtures. Never guess at empty space inside a building.
    if b['kind'] != 1 or b['flags'] & 1 or n.startswith(('nod_', 'ride_', 'car_', 'toy_')):
        return
    if n in ('aerial', 'weathervane', 'flagpole', 'rooflight', 'skylight', 'chimney_pot',
             'railing', 'fence_park', 'lamp_tall', 'lamp_double', 'lamp_old', 'lamp_quay', 'fountain'):
        return
    x, y, z = b['half']
    if y > 1250 or min(x, z) > 380 or max(x, z) > 1800 or max(x, y, z) < 25:
        return
    return {8: 'stone', 9: 'stone', 10: 'wood', 11: 'metal', 12: 'rubber', 13: 'glass',
            15: 'foliage', 16: 'sack', 17: 'rubber'}.get(int(b['matter']))


def hinge(n, p):
    # Classify whole triangles. Never cut a rod or move a bolt on the wall.
    x, y, z = p.transpose(2, 0, 1)
    inner = np.max(abs(x), axis=1)
    low, high, front = y.min(1), y.max(1), z.min(1)
    if n == 'shops2_pub_sign':
        return (front >= 95) & (high <= 96), 110
    if n in ('high_key', 'high_scissors', 'high_pretzel'):
        return (front > 18) & (high < 115), 115
    if n == 'shops2_hanging_basket':
        return (front > 16) & (low < 54), 58
    if n == 'shops2_pub_lantern':
        return front > 65, 32
    if n in ('yard97_basket', 'yard97_lamp'):
        return (front > 34) & (low < 162), 175
    if n == 'high_basket':
        return (front > 12) & (low < 260), 260
    if n == 'greens_swings':
        return (inner < 500) & (low > 150) & (low < 1000), 1050
    if n == 'yard97_swing':
        return (inner < 410) & (low > 150) & (low < 900), 960
    if n == 'greens_washing':
        return (inner < 840) & (low < 720) & (low > 200), 765
    if n == 'yard97_line':
        return (inner < abs(x).max()-55) & (low > 200) & (low < 803), 816
    return None, 0


def refit(old, new):
    if old.resolve() == new.resolve():
        raise ValueError('two distinct folders required')
    head, order, sec = addcar.load(old/'city.trc')
    new.mkdir(parents=True, exist_ok=True)
    dst = str(new/'city.trc')
    if b'JANS' in sec:
        return addcar.save(dst, head, order, sec)

    first, last = head[3:5]
    names = sec[b'PNAM'].decode('utf8').split('\0')[:-1]
    th = np.frombuffer(sec[b'THNG'], THING).copy()
    m = np.frombuffer(sec[b'MESH'], MESH)
    v = np.frombuffer(sec[b'VERT'], VERTEX)
    ix = np.frombuffer(sec[b'INDX'], '<u4')
    body = np.frombuffer(sec[b'BODY'], bodies.BODY).copy()
    loose = set(np.frombuffer(sec[b'LOOS'], ROW)['mesh'])
    assert len(body) == len(names) == last-first
    skip = set(map(int, np.frombuffer(sec.get(b'CFIT', b''), '<u4')))
    for h in np.frombuffer(sec.get(b'HOLD', b''), '<u4').reshape(-1, 12)[:, 10]:
        if int(h) & 0x80000000:
            skip.add(int(h) & 0x7fffffff)
    protected = {int(th[i]['mesh'])-first for i in skip if i < len(th)}
    anchored = np.zeros(len(th), bool)
    anchored[[i for i in skip if i < len(th)]] = True
    live = (th['far'] > 0) & (th['scale'] > 0)
    counts = Counter(map(int, th['mesh'][live & ((th['flags'] & 8192) == 0)]))
    all_count = Counter(map(int, th['mesh'][live]))
    extra, verts, indices, rules, articles = [], [], [], [], []
    nv, ni = len(v), len(ix)

    def part(label, faces):
        nonlocal nv, ni
        used, remap = np.unique(faces, return_inverse=True)
        points = v[used+model['base']]
        record = model.copy()
        record['base'] = nv
        record['first'][:] = ni
        record['count'][:] = remap.size
        nv += len(points)
        ni += remap.size
        verts.append(points.tobytes())
        indices.append(remap.astype('<u4').tobytes())
        extra.append(record)
        sec[b'PNAM'] += ('j_'+label+'_'+name+'\0').encode()
        return last-first+len(extra)-1

    totals = Counter()
    for i, name in enumerate(names):
        n, b = family(name), body[i]
        count = counts[first+i]
        if i in loose or not all_count[first+i]:
            continue
        if n in PORTABLE and count and b['kind'] < 2:
            kind, radius, half, kg = PORTABLE[n]
            # LOOS is keyed by mesh, but CFIT and HOLD own individual things.
            # A tied-down example must not veto every other copy of its kind.
            if i in protected or count != all_count[first+i]:
                take = live & (th['mesh'] == first+i) & ~anchored & ((th['flags'] & 8192) == 0)
                released = int(take.sum())
                if released:
                    model = m[first+i]
                    start, size = int(model['first'][0]), int(model['count'][0])
                    number = part('loose', ix[start:start+size].reshape(-1, 3))
                    if kind == 'bag':
                        extra[-1]['flags'] |= np.uint32(0x40000000)
                    th['mesh'][take] = first+number
                    articles.append((number, KINDS.index(kind), radius, half, kg, -2))
                    print('answer', name, 'loose_'+kind, released)
                    totals['loose'] += released
                    count -= released
            else:
                articles.append((i, KINDS.index(kind), radius, half, kg, -2))
                body[i] = np.zeros((), bodies.BODY)
                if kind == 'bag':
                    if not m.flags.writeable:
                        m = m.copy()
                    m[first+i]['flags'] |= np.uint32(0x40000000)
                print('answer', name, 'loose_'+kind, count)
                totals['loose'] += count
                continue
        if n in DRUM and i not in protected and b['parts'] and (count or b['kind'] == 2):
            # A single vertical cylinder can roll on its side after the first shove.
            r = np.zeros(1, bodies.PART)
            r['shape'], r['share'], r['mid'], r['half'] = 1, 1, b['mid'], b['half']
            r['half'][0, 2] = r['half'][0, 0]
            b['parts'], b['first'] = 1, len(sec[b'PART'])//r.itemsize
            b['kind'], b['flags'], b['mass'], b['friction'], b['bounce'] = 2, 14, DRUM[n], .52, .13
            sec[b'PART'] += r.tobytes()
            print('answer', name, 'drum', all_count[first+i])
            totals['drum'] += all_count[first+i]
            continue
        if not count or b['kind'] == 2:
            continue
        kind = answer(n, b)
        if not kind:
            continue
        model = m[first+i]
        start, size = int(model['first'][0]), int(model['count'][0])
        if not size:
            continue
        faces = ix[start:start+size].reshape(-1, 3)
        p = v[faces+model['base']]['p'].astype(float)*model['scale']
        free, y = hinge(n, p)
        fixed = moving = -1
        if free is not None:
            if not free.any() or free.all():
                print('no hinge', name)
                continue
            fixed, moving = part('fixed', faces[~free]), part('free', faces[free])
            p = p[free]
        elif kind in ('rotor',):
            p = p[p[:, :, 1].min(1) > 270]
        low, high = p.min((0, 1)), p.max((0, 1))
        mid, half = (low+high)/2, (high-low)/2
        if kind in ('wood', 'metal', 'stone', 'rubber', 'foliage') and b['kind'] and max(b['half']) > 40:
            mid, half = b['mid'], b['half']
        # Recover the two anchors of a sloping wire from its end vertices.
        slope = 0.
        if kind == 'pennant':
            pts = p.reshape(-1, 3)
            y = pts[pts[:, 0] < low[0]+50, 1].max()
            slope = (pts[pts[:, 0] > high[0]-50, 1].max()-y)/(2*half[0])
            y -= slope*low[0]
        if kind == 'bell':
            y = high[1]
        rules.append(ANS.pack(i, fixed, moving, WAYS.index(kind), *mid, *half, slope, y, 0))
        print('answer', name, kind, count)
        totals[kind] += count

    sec[b'BODY'] = body.tobytes()+bytes(len(extra)*bodies.BODY.itemsize)
    sec[b'THNG'] = th.tobytes()
    sec[b'LOOS'] += np.array(articles, ROW).tobytes()
    sec[b'JANS'] = b''.join(rules)
    order.append((b'JANS', ANS.size))
    sec[b'MESH'] = np.concatenate((m[:last], np.array(extra, MESH), m[last:])).tobytes()
    head[4] += len(extra)
    chunks = np.frombuffer(sec[b'CHNK'], CHNK).copy()
    chunks['mesh'] += len(extra)
    sec[b'CHNK'] = chunks.tobytes()
    sec[b'VERT'] = b''.join([sec[b'VERT']]+verts)
    sec[b'INDX'] = b''.join([sec[b'INDX']]+indices)
    print('Response meshes', len(rules), 'parts', len(extra), 'instances', sum(totals.values()), dict(totals))
    addcar.save(dst, head, order, sec)


if __name__ == '__main__':
    refit(*map(Path, sys.argv[1:]))
