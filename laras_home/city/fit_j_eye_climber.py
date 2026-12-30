"""run.py fit_j_eye_climber OLD NEW. The crossing, the box berth and the boiler house."""
import sys
from contextlib import contextmanager
from math import cos, sin, pi
import numpy as np
from toykit import Toys, M, Kit, CHNK
from fit_climb import FACE, SOLID, ROOF
import bodies
import holds


def locate(k, name, u, v):
    rows = k.things
    candidates = rows[(rows['mesh'] == k.head[3]+k.names.index(name)) &
                      (np.linalg.norm(rows['p'][:, ::2]/1024-[u, v], axis=1) < .08)]
    if len(candidates) != 1 or candidates[0]['scale'] != 4096:
        raise ValueError('check placement of '+name)
    row = candidates[0]
    a = float(row['yaw'])*pi/32768
    along = np.array([cos(a), 0., sin(a)])
    out = np.array([sin(a), 0., -cos(a)])
    return row['p'].astype(float), along, out


@contextmanager
def fixed(k, name, origin):
    # Same static draw path as the old quarter. Use a vacant span only.
    chunks = np.frombuffer(k.sec[b'CHNK'], CHNK).copy()
    spans = np.frombuffer(k.sec[b'GDS3'], '<u4').reshape(-1, 2).copy()
    free, = np.where(spans[:, 1] == 0)
    i = free[np.argmin(np.linalg.norm(chunks['c'][free][:, ::2]-origin[::2], axis=1))]
    spans[i] = len(k.things)+len(k.props), 1
    mesh = Kit()
    mesh.R[2, 2] = -1
    yield mesh
    k._mesh(name, origin, mesh, 1)
    pts = mesh.arrays()[0]*[1, 1, -1]+origin
    chunks['r'][i] = max(chunks['r'][i], np.linalg.norm(pts-chunks['c'][i], axis=1).max()+80)
    chunks['high'][i] = max(chunks['high'][i], pts[:, 1].max())
    k.sec[b'CHNK'], k.sec[b'GDS3'] = chunks.tobytes(), spans.tobytes()


def lantern(k):
    # minster.crossing, in its own metres. Keep the arches and the nave open.
    base, x, z = locate(k, 'minster.0.0', 172, 276)
    c = base+14.5*M*x
    y = np.array([0., 1., 0.])
    ring = lambda r: np.array([c+r*M*(cos(a)*x-sin(a)*z)
                              for a in (np.arange(8)+.5)*pi/4])
    def level(h):
        return c[1]+h*M
    walls = []
    for n, t in ((x, z), (z, x), (-x, z), (-z, x)):
        p = c+5.75*M*n
        walls.append(((p-5.9*M*t)[::2], (p+5.9*M*t)[::2], .15*M,
                      level(17.5), level(27.4), bodies.MATTER['stone']))
    # Leave the space over the crossing open up to the star vault.
    outer = ring(6.2)
    for i, p in enumerate(outer):
        q = outer[i-1]
        inset = .25*M*((p+q)/2-c)/np.linalg.norm((p+q)/2-c)
        walls.append(((p-inset)[::2], (q-inset)[::2], .25*M, level(21.), level(40.), bodies.MATTER['stone']))
    k.collision.extend(walls)
    solids = []
    for r, low, high in ((5.9, 40., 40.2), (2.9, 40.2, 44.4), (1.35, 44.4, 49.8),
                         (1.15, 49.8, 52.8), (.9, 52.8, 54.2)):
        solids.append((ring(r)[:, ::2], level(low), level(high), 8, ROOF))
    k.sec[b'CLMB'] += np.array(solids, SOLID).tobytes()
    # Complete the lead slopes where the general fit drops steep facets.
    faces = []
    for profile in ([(5.9, 40.2), (5.4, 40.6), (2.9, 44.4), (1.35, 49.8)],
                    [(1.5, 50.1), (1.15, 50.2)], [(1.6, 52.8), (1.5, 53.), (.9, 54.2), (.08, 58.6)]):
        bands = [ring(r)+h*M*y for r, h in profile]
        for a, b in zip(bands, bands[1:]):
            for i in range(8):
                faces.extend([([a[i-1], b[i-1], b[i]], ROOF), ([a[i-1], b[i], a[i]], ROOF)])
    k.sec[b'STEP'] += np.array(faces, FACE).tobytes()
    print('crossing', len(walls), 'returns,', len(solids), 'octagons,', len(faces), 'pitch triangles')


def berth(k):
    h = np.frombuffer(k.sec[b'HOLD'], holds.HOLD).copy()
    ladders = h['kind'] == holds.LADDER
    def flight(u, v, height):
        ids, = np.where(ladders & (np.linalg.norm(h['a'][:, ::2]/1024-[u, v], axis=1) < .03)
                        & (abs(h['b'][:, 1]/M-height) < .035))
        if len(ids) != 1:
            raise ValueError('check ladder at '+str((u, v)))
        return h[ids[0]]
    # The old envelope ended at nine metres. Use the actual third lid.
    box, _, _ = locate(k, 'stack_b', 462.068, 383.869)
    rung = flight(466.994, 381.216, 9.)
    lid = box[1]+3*2.59*M
    print('box ladder', rung['b'][1]/M, 'to', lid/M)
    rung['b'][1] = lid
    k.sec[b'HOLD'] = h.tobytes()
    # The upper flight faces north. Give the boots space to turn and face south.
    # The lower flight and both dismounts stay where they are.
    top = flight(480.504, 382.997, 23.59)
    p = top['a'].astype(float)
    assert top['n'][1] > .99 and abs(p[1]/M-12.51) < .01
    with fixed(k, 'berth_turn', p) as mesh:
        mesh.box(-.55, -.16, -.10, .52, 0., 1.06, 'steel')
        for x in (-.45, .42):
            mesh.bars([x, -.16, .87], [x, -.85, -.12], .065, 'steel', caps=True)
    k.collision.append((p[::2]+M*np.array([-.55, .48]), p[::2]+M*np.array([.52, .48]),
                        .58*M, p[1]-.16*M, p[1], bodies.MATTER['steel']))
    print('ladder turn 1.07 x 1.16 m at', p/[1024, M, 1024])

def chimneys(k):
    base, x, z = locate(k, 'powerstation.0.0', 37, 277)
    y = np.array([0., 1., 0.])
    origin = base+80*M*y
    add = []
    with fixed(k, 'stack_irons', origin) as mesh:
        for dx, high in ((-13, 86.), (0, 92.), (13, 86.)):
            # industry.stack has a taper and stops the ironwork short of the crown.
            # Keep outside the last projecting collar, with room for a pull over.
            def face(h):
                return max(.25, (1-(h-45)/(high-45))**1.25-.19)
            def at(h):
                return base+M*(dx*x+h*y+face(h)*z)
            heights = np.linspace(55.8, high, 6)
            for a, b in zip(heights, heights[1:]):
                flags = holds.SOUND | (holds.TOP if b == high else 0)
                add.append((at(a), at(b), z[::2], holds.LADDER, flags, 0, holds.NONE, 0))
            last = 48+(int((high-51)/.45)-1)*.45
            count = int(np.ceil((high-last)/.4))
            for h in np.linspace(last, high, count+1)[1:]:
                q = (at(h)-origin)/M
                mesh.bars(q-.25*x, q+.25*x, .06, 'rust', caps=True)
                for s in (-.22, .22):
                    mesh.bars(q+s*x, q+s*x-.59*z, .038, 'rust', caps=True)
    # Use the secondary wall index. Never reorder the town's primary grips.
    s = k.sec
    if b'WGRP' not in s:
        k.order.extend([(b'WGRP', 48), (b'WGCL', 4)])
    rows = np.concatenate([np.frombuffer(s.get(b'WGRP', b''), holds.HOLD), np.array(add, holds.HOLD)])
    cells = ((rows['a']+rows['b'])[:, ::2]/8192).astype(int) @ [1, 128]
    order = np.argsort(cells, kind='stable')
    s[b'WGRP'] = rows[order].tobytes()
    s[b'WGCL'] = np.searchsorted(cells[order], np.arange(16385)).astype('<u4').tobytes()
    print('stack irons, 3 flights,', len(add), 'additional wall grips')


def fit(old, new):
    k = Toys(old, checks='off')
    if 'berth_turn' in k.names or 'stack_irons' in k.names:
        raise ValueError('use the unfitted input')
    lantern(k)
    berth(k)
    chimneys(k)
    print('new models', len(k.models), 'triangles', sum(t.size//3 for _, _, t, _ in k.models))
    k.save(new)


if __name__ == '__main__':
    fit(*sys.argv[1:])
