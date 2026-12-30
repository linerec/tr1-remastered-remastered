"""run.py fit_j_eye_trickster OLD NEW. Market frame, parcel belt and coal spout."""
import math
import sys

import numpy as np

from bodies import BODY, PART
from fit_climb import FACE
from joy_station import Works, model, red, zinc
from toykit import BELT, CHUTE, SOFT, SPRING, TOY, M, Toys


def market(k, toys):
    # One shared frame, only if all its uses are still the striped pitches.
    if 'stall' not in k.names:
        return False
    index = k.names.index('stall')
    stalls = k.things[k.things['mesh'] == k.head[3]+index]
    cloth = [p for name, kind, p in toys if kind == SPRING and name.startswith('old_pitch_')]
    if not len(stalls) or len(stalls) != len(cloth):
        return False
    centres = np.array([p.mean(0) for p in cloth])
    slopes = []
    for row in stalls:
        x, _, z = row['p']/1024
        if not (188 < x < 212 and 284 < z < 308 and row['scale'] == 4096):
            return False
        d = np.linalg.norm((centres-row['p'])[:, [0, 2]], axis=1)
        if d.min() > .2*M:
            return False
        points = cloth[d.argmin()]-row['p']
        a = row['yaw']*(math.pi/32768)
        local = points[:, 0]*math.sin(a)-points[:, 2]*math.cos(a)
        slopes.append(np.polyfit(local, points[:, 1], 1))
    slope, intercept = np.mean(slopes, axis=0)
    if not (-.20 < slope < -.16 and 1040 < intercept < 1070):
        return False

    rows = np.frombuffer(k.sec[b'BODY'], BODY).copy()
    body = rows[index]
    parts = np.frombuffer(k.sec[b'PART'], PART)
    first = int(body['first'])
    frame = parts[first:first+int(body['parts'])]
    # Keep the four uprights, counter, underside and mass. The old flat
    # box was high enough to miss the spring over most of the cloth.
    candidates = [p for p in frame if p['half'][0] > M and p['mid'][1] > 2*M
                  and p['half'][2] > .7*M and p['shape'] == 0 and p['turn'] == 0]
    if len(candidates) != 1:
        return False
    top = candidates[0]
    mid, half = top['mid'], top['half']
    low = mid[1]-half[1]
    edges = np.linspace(mid[2]-half[2], mid[2]+half[2], 7)
    pieces = []
    for p in frame:
        if p.tobytes() != top.tobytes():
            pieces.append(p)
            continue
        for a, b in zip(edges, edges[1:]):
            # Use the low end of each strip to keep the standing plane clear.
            height = slope*b+intercept
            q = p.copy()
            q['mid'][1:] = ((height+low)/2, (a+b)/2)
            q['half'][1:] = ((height-low)/2, (b-a)/2)
            q['share'] /= len(edges)-1
            pieces.append(q)
    new = np.array(pieces, PART)
    assert np.all(new['half'] > 0) and abs(new['share'].sum()-frame['share'].sum()) < 1e-5
    body['first'], body['parts'] = len(parts), len(new)
    k.sec[b'PART'] += new.tobytes()
    k.sec[b'BODY'] = rows.tobytes()
    print('Market frame', len(stalls), 'uses, roof boxes 1 to 6, maximum inset cm',
          round(abs(slope)*(edges[1]-edges[0])*100/M, 2))
    return True


def parcels(k, toys):
    if 'joy_st_mail_loading_plate' in k.names:
        return False
    for name, kind, p in toys:
        if name != 'st_nightmail' or kind != BELT:
            continue
        a = p[0]
        if np.linalg.norm(a-[247.523*1024, 7.02*M, 416.153*1024]) > .08*M:
            continue
        direction = p[1]-a
        direction[1] = 0
        direction /= np.linalg.norm(direction)
        # Steel toe at nearly the same pitch as the first section of belt.
        # The parcel counter is .76 m from the centre line.
        w = Works(k)
        start = a-direction*1.08*M-[0, .385*M, 0]
        w.strip(start, a, 1.30)
        m = model()
        for side in (-1, 1):
            edge = np.cross(direction, [0, 1, 0])*.61*side
            m.bars((start-a)/M+edge-[0, .025, 0], edge-[0, .025, 0], .068, red, .06, caps=True)
        m.bars((start-a)/M-[0, .026, 0], [0, -.026, 0], 1.30, zinc, .05, caps=True)
        for f in (.22, .55, .84):
            end = direction*(-1.08*f)
            cross = np.cross(direction, [0, 1, 0])*.56
            y = .385*(f+1)/2+.02
            m.bars(end-cross-[0, y, 0], end+cross-[0, y, 0], .055, zinc, .385*(1-f)-.04, caps=True)
        w.put('mail_loading_plate', a, m, far=160)
        # Use the station kit's free scenery span, preserving every existing row.
        if not np.any(np.frombuffer(k.sec[b'GDS3'], '<u4').reshape(-1,2)[:,1] == 0):
            raise ValueError('no free scenery span')
        w.draw_groups()
        k.sec[b'STEP'] += np.array(w.faces, FACE).tobytes()
        print('Central loading plate, 40 cm entry to 1.5 cm, two tread triangles')
        return True
    return False


def spout(k, toys):
    # A free exit keeps the slide speed even when the minimum exit speed
    # is lower. Aim a normal release at the middle of the sand.
    sand = next((p for name, kind, p in toys if name == 'dq_sand' and kind == SOFT), None)
    if sand is None:
        return False
    for name, kind, p in toys:
        if name != 'dq_spout' or kind != CHUTE:
            continue
        end = p[-1]
        if np.linalg.norm(end-[328.371*1024, -1.9*M, 223.140*1024]) > .08*M:
            continue
        distance = np.linalg.norm((sand.mean(0)-end)[[0, 2]])/M
        drop = (end[1]-sand[:, 1].max())/M
        if not (2.3 < distance < 2.5 and 1.2 < drop < 1.35):
            return False
        # Native fall adds six units before moving, starting at -14.
        ticks = next(n for n in range(1, 40) if 3*n*(n+1)-14*n >= drop*M)
        speed = round(30*distance/ticks, 2)
        data = bytearray(k.sec[b'TOYS'])
        offset = TOY.size*k.rows[name]
        row = list(TOY.unpack_from(data, offset))
        if row[11] <= speed or row[12] > speed:
            return False
        print('Spout cap m/s', row[11], 'to', speed, 'for', ticks, 'ticks to the sand')
        row[11] = speed
        TOY.pack_into(data, offset, *row)
        k.sec[b'TOYS'] = bytes(data)
        return True
    return False


def fit(old, new):
    k = Toys(old, checks='off')
    pts = np.frombuffer(k.sec[b'TPTS'], '<f4').reshape(-1, 4)
    toys = [(n.rstrip(b'\0').decode(), kind, pts[first:first+count, :3].astype(float))
            for n, kind, flags, first, count, *_ in TOY.iter_unpack(k.sec[b'TOYS'])]
    changed = market(k, toys)
    changed |= parcels(k, toys)
    changed |= spout(k, toys)
    if changed:
        k.save(new)


if __name__ == '__main__':
    fit(*sys.argv[1:])
