"""Everything below ground in one go.
run.py beneath light SRC OUT SIDE I N   works out the light of every room whose turn is I of N, into OUT's cache
run.py beneath OLD NEW SIDE             the whole pair of files: stations, halls, the closed line, its words and models
SRC holds the unsplit rooms.trr, city.trc and light1024.npz of places_deep. SIDE 256 for a trial, 1024 for good.
Each part still has its own refit(); here they hand in what they would have added, and it is written once: every
tile, picture and model is then stored a single time, and the light can be worked out by several processes."""
from pathlib import Path
import hashlib
import pickle
import shutil
import sys
import time

import numpy as np

import kit
import lotsof
import room_bake
import rooms
import places_under

HANDED = []                     # (builds, models, words, pack, its dictionary of full lights)
real_append, real_bake, real_town = places_under.append, room_bake.bake, lotsof.Town


def hand_in(path, dst, builds, models, words, pack_room=None, deep_light=None):
    full = deep_light
    if pack_room and pack_room.__closure__:
        full = dict(zip(pack_room.__code__.co_freevars, (c.cell_contents for c in pack_room.__closure__))).get('full', full)
    HANDED.append((builds, models, words, pack_room, full if full is not None else {}))


places_under.append = hand_in   # before the parts take their own name for it


def digest(h, a):
    if isinstance(a, np.ndarray):
        h.update(str((a.dtype, a.shape)).encode()+np.ascontiguousarray(a).tobytes())
    elif isinstance(a, dict):
        for k in sorted(a, key=str):
            h.update(str(k).encode())
            digest(h, a[k])
    elif isinstance(a, (list, tuple)):
        h.update(b'(%d' % len(a))
        for q in a:
            digest(h, q)
    elif hasattr(a, '__dict__') and not callable(a):
        digest(h, vars(a))
    else:
        h.update(repr(a).encode())


def bake(pieces, copies, things, lamps, box, pictures, **how):
    """As room_bake.bake, from the last run if nothing has changed. rooms.bake keeps its own."""
    if sys._getframe(1).f_globals.get('__name__') == 'rooms':
        return real_bake(pieces, copies, things, lamps, box, pictures, **how)
    h = hashlib.sha1(Path(room_bake.__file__).read_bytes())
    used = {c[0] for c in copies}
    digest(h, [pieces, copies, {n: v for n, v in things.items() if n in used}, lamps, box, {k: v for k, v in how.items() if k != 'say'}])
    cache = kit.CACHE/f'bake_{h.hexdigest()[:20]}.pkl'
    out = room_bake.Bake()
    if cache.exists():
        out.__dict__.update(pickle.loads(cache.read_bytes()))
        return out
    t = time.time()
    got = real_bake(pieces, copies, things, lamps, box, pictures, **how)
    print(f'    light in {time.time()-t:.1f} s', flush=True)
    tmp = cache.with_suffix(f'.{id(got)}.tmp')
    tmp.write_bytes(pickle.dumps(got.__dict__, 4))
    tmp.replace(cache)
    return got


room_bake.bake = bake


class Held:
    """The town between two parts: kept, not written ten times."""
    town = None

    def __new__(cls, path):
        if cls.town is None:
            cls.town = real_town(path)
            cls.town.write = lambda path: None
        return cls.town


def collect(src, work, side):
    lotsof.Town = Held
    import closed_a, closed_b, closed_c, closed_story, deep_ab, deep_cd, places_line, stage_12, stage_3, stage_45
    trial = side == 256
    places_line.refit(src, work, 'preview' if trial else 'full')
    deep_ab.refit(work, work.parent/(work.name+'_'), 'trial' if trial else 'full')
    deep_cd.refit(work, work.parent/(work.name+'_'), 'trial' if trial else 'full')
    then = work.parent/(work.name+'_')
    closed_a.refit(work, then, side, ('coats', 'clerk'))
    whole = closed_c.ROOMS
    closed_c.ROOMS = {'kc_home': whole['kc_home']}
    try:
        closed_c.refit(work, then, 'trial' if trial else 'full')
    finally:
        closed_c.ROOMS = whole
    stage_12.refit(work, then, side)
    stage_3.refit(work, then, side)
    stage_45.refit(work, then, side)
    closed_story.refit(work, then)
    import tube
    tube.refit(work, then, side)
    closed_b.BOTTOM = dict(closed_b.BOTTOM, kc_walk=-1.46, kc_halt=-1, kc_shed=-1.54, kc_cable=0, kc_pits=0, kc_storm=-10, kc_drain=-8)
    shutil.rmtree(then, ignore_errors=True)
    builds, models, words, pack, full = {}, {}, {}, {}, []
    print(end='\n', flush=True)
    for b, m, w, p, f in HANDED:
        assert not set(b) & set(builds), set(b) & set(builds)
        builds.update(b)
        pack.update({n: p for n in b})
        full.append(f)
        for n, k in m.items():
            h = hashlib.sha1()
            digest(h, [[p, tri, uv, {q: t.get(q) for q in ('mat', 'pic', 'bits', 'group')}] for t, p, normal, ao, uv, tri in k.pieces()])
            if n in models and models[n][1] != h.digest():
                print('two different models are called', n, flush=True)
            models[n] = k, h.digest()
        for line in w.splitlines():
            if line.strip():
                words[line.split('|')[0]] = line
    return builds, {n: k for n, (k, _) in models.items()}, '\n'.join(words.values()), pack, full


class Lit(Exception):
    pass


def light(src, dst, side, i, n):
    rooms.carve = lambda *a, **k: 0
    builds, models, _, pack, _ = collect(src, dst/f'light_{i}', side)

    def stop(*a, **k):
        raise Lit
    rooms.pack = stop
    kit.CACHE = dst/'cache'
    names = sorted(builds, key=lambda q: -len(builds[q].parts))[i::n]
    nothing = np.zeros((), rooms.MODEL)
    for name in names:
        table = []
        for m in {*models, *(c[0] for c in builds[name].copies)}:
            row = nothing.copy()
            row['name'] = m.encode()
            table.append(row)
        t = time.time()
        try:
            pack[name](name, builds[name], dict(MODL=table, models={}, DRAW=[], COPY=[], PLAN=[]))
        except Lit:
            pass
        print(name, f'{time.time()-t:.0f} s', flush=True)
    shutil.rmtree(dst/f'light_{i}', ignore_errors=True)


def main(src, dst, side):
    dst.mkdir(parents=True, exist_ok=True)
    builds, models, words, pack, full = collect(src, dst, side)
    kit.CACHE = dst.parent/'cache'
    town = Held.town
    del town.write
    town.write(dst/'city.trc')
    real_append(src/'rooms.trr', dst/'rooms.trr', builds, models, words, lambda n, k, out: pack[n](n, k, out))
    if side == 1024:
        lights = {}
        with np.load(src/'light1024.npz') as z:
            lights.update(z)
        for f in full:
            lights.update(f)
        np.savez(dst/'light1024.npz', **lights)
    print(len(builds), 'rooms', len(models), 'models', flush=True)


if __name__ == '__main__':
    if sys.argv[1] == 'light':
        light(Path(sys.argv[2]), Path(sys.argv[3]), int(sys.argv[4]), int(sys.argv[5]), int(sys.argv[6]))
    else:
        main(Path(sys.argv[1]), Path(sys.argv[2]), int(sys.argv[3]))
