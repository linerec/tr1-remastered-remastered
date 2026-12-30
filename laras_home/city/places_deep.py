"""run.py places_deep OLD NEW. Extend the line without disturbing the street above."""
import sys
from collections import namedtuple
from pathlib import Path

import numpy as np

import kit
import rooms
import lotsof
import room_bake
from places_under import FRONTS, DEEP, append
import deep_hall
import deep_things
import deep_props
from deep_light import light_square

PLACES = {}
# Offsets of the room's front from the booking hall's front, in metres.
# The two rooms share a centre. The old test platform ends 20.52 m in.
ROOMS = [('kd_hall', deep_hall.build_hall, (1, 0, -16, -21)),
         ('kd_deep', deep_hall.build_deep, (1, 0, -33, -35))]
if Path(__file__).with_name('deep_train.py').exists():
    import deep_train
    ROOMS.extend([('kd_high', deep_train.build_high, (0, 20, -16, -4)),
                  ('kd_ride', deep_train.build_ride, (0, -28, -16, -7))])


def pack_square(name, k, out, models, full):
    # The light has the same UVs at either resolution. Charts have a gutter
    # and start on even pixels, so the small picture never mixes neighbours.
    light = light_square(name, k, models)
    full[name] = np.stack([room_bake.bc6(q) for q in light.pics])
    light.pics = [q.reshape(512, 2, 512, 2, 3).mean((1, 3)) for q in light.pics]

    # A 62 m room will not fit behind its origin in signed millimetres.
    # Keep its baked vertices as one centred model, still with their own light.
    z = .35+k.site.d/2
    for p, *_ in k.parts:
        p[:, 2] += z
        assert np.max(np.abs(p)) <= 32.7, (name,p.min(0),p.max(0))
    before = len(out['DRAW'])
    i = rooms.pack(name, dict(kind='works', hours=[(0, 28)]*7), k, k.site, light, {}, out)
    assert len(out['DRAW']) == before+1
    d = out['DRAW'].pop()
    index = len(out['MODL'])
    out['MODL'].append(np.array(((name+'_shell').encode(), d['first'], d['count'], 0, 0, d['base'], 48, 0, 0), rooms.MODEL))
    out['COPY'].append(np.array(((0, 0, -z), 1, (0, 0, 0, 1), 0xffffffff, 0, index, i), rooms.COPY))
    out['PLAN'][i]['copies'][1] += 1
    for p, *_ in k.parts:
        p[:, 2] -= z


def refit(src, dst):
    src, dst = Path(src), Path(dst)
    if src.resolve() == dst.resolve():
        raise ValueError('Give the refit its own folder')
    dst.mkdir(parents=True, exist_ok=True)
    kit.CACHE = dst.parent/'cache'
    kit.CACHE.mkdir(exist_ok=True)
    town = lotsof.Town(src/'city.trc')
    existing = town.get(b'ROOM', rooms.ROW)
    if any(n.startswith(b'kd_') for n in existing['name']):
        raise ValueError('Begin with the old line')
    halls = [next(r for r in existing if r['front'] == front) for front in FRONTS]
    Lot = namedtuple('Lot', 'a d prism low')
    models = deep_things.models()
    models.update(deep_props.models())
    if len(ROOMS) > 2:
        more = deep_train.models()
        assert not models.keys() & more.keys()
        models.update(more)
    assert all(len(n.encode()) <= 16 for n in models)
    rows, below, builds, full = [], [], {}, {}
    def count(k):
        return sum(len(t) for *_, t in k.parts)
    costs = {n: count(m) for n, m in models.items()}
    for name, builder, (front, x, y, z) in ROOMS:
        h = halls[front]
        lot = Lot(h['o'][[0, 2]].astype(float)/lotsof.S, h['along'], -1, -30000)
        f = rooms.Frame(lot, 0, DEEP+kit.M*y)
        f.o = f(x, 0, z)[[0, 2]]
        print(name, 'origin', f(0, 0, 0), 'along', f.a, flush=True)
        k = builds[name] = builder()
        s = k.site
        tris = count(k)+sum(costs[n] for n, *_ in k.copies)
        print('  triangles', tris, 'copies', len(k.copies), 'lamps', len(k.lamps), flush=True)
        assert tris < {'kd_hall': 900000, 'kd_deep': 600000}.get(name, 10000000)
        rows.append((name.encode(), f(0, 0, 0), f.a, s.w, s.d, k.marks['height'], 0, 0, 0, -1, s.door, 6, 0, 0, -1))
        below.append((lot, s, f, k))
    town.put(b'ROOM', np.concatenate([existing, np.array(rows, rooms.ROW)]))
    h, surface = town.sec[b'HGHT'], town.sec[b'SURF']
    print('carve', rooms.carve(town, below), flush=True)
    town.sec[b'HGHT'], town.sec[b'SURF'] = h, surface
    town.write(dst/'city.trc')

    def pack(name, k, out):
        if name in ('kd_hall', 'kd_deep'):
            pack_square(name, k, out, models, full)
        else:
            stuff = {n: [(t, p, m, tri, uv, ao) for t, p, m, ao, uv, tri in models[n].pieces()] for n, *_ in k.copies}
            rooms.SIDE = 1024                                     # the charts of the large picture; the pair's small one is only for the viewer
            light = rooms.bake(name, k, k.site, stuff, True)
            rooms.SIDE = 512
            for q in (light.air[1], light.pics[1], light.cube[1]):
                q.fill(0)
            full[name] = np.stack([room_bake.bc6(np.asarray(q, 'f4')) for q in light.pics])
            light.pics = [np.asarray(q, 'f4').reshape(512, 2, 512, 2, 3).mean((1, 3)) for q in light.pics]
            rooms.pack(name, dict(kind='works', hours=[(0, 28)]*7), k, k.site, light, stuff, out)
    words = 'kd_hall|Station Square|\uc5ed \uad11\uc7a5\nkd_deep|Station Square platforms|\uc5ed \uad11\uc7a5 \uc2b9\uac15\uc7a5'
    if 'kd_high' in builds:
        words += '\nkd_high|High Street|\ud558\uc774 \uc2a4\ud2b8\ub9ac\ud2b8\nkd_ride|Lantern line|\ub4f1\ubd88\uc120'
    append(src/'rooms.trr', dst/'rooms.trr', builds, models, words, pack)
    np.savez(dst/'light1024.npz', **full)


if __name__ == '__main__':
    refit(*sys.argv[1:])
