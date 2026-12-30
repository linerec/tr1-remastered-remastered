"""run.py deep_cd OLD NEW [trial]. Append both quay stations to the unsplit pair."""
import math
import sys
from collections import namedtuple
from pathlib import Path

import numpy as np

from numba import njit, prange

import deep_dock
import deep_ocean
import kit
import lotsof
import room_bake as bake
import room_paint
import rooms
from places_under import DEEP, FRONTS, append
from room_kit import ALWAYS, LIT

PLACES = {}
# Two 45 m track beds and the drawing margin beyond their mouths.
ROOMS = [('kd_ocean', deep_ocean.build_ocean, 0), ('kd_dock', deep_dock.build_dock, 118)]
WORDS = 'kd_ocean|Ocean Terminal|\uc5ec\uac1d\uc120 \ud130\ubbf8\ub110\nkd_dock|Docklands|\ub3c4\ud06c\ub79c\ub4dc'


@njit(parallel=True, fastmath=True, cache=True)
def expose(P, N, glass, lights, dock, z0, p0, e1, e2, box, link):
    out = np.empty((2, len(P), 3), np.float32)
    for i in prange(len(P)):
        x, y, z = P[i]
        u, v, w = N[i]
        r = math.hypot(x, z+z0)
        if glass[i]:
            # Opal lights behind the iron glazing bars face the sky.
            out[0, i] = (.002, .004, .008)
            t = 4.4 + 1.82*max(0., (23-r)/18)
            out[1, i] = (t, t*1.04, t*1.13)
            continue
        # Short rays for dirt and contact shadows at the foot of the walls.
        oc = 0.
        for j in range(6):
            a, b, c = u, v, w
            if j % 3 == 0:
                a += .86 if j < 3 else -.86
            elif j % 3 == 1:
                b += .86 if j < 3 else -.86
            else:
                c += .86 if j < 3 else -.86
            d, hit, _, _ = bake._hit(x,y,z,a,b,c,1.1,p0,e1,e2,box,link,False)
            if hit >= 0:
                oc += (1.-d/1.1)*.122
        ao = 1.-oc
        # Diffuse return from the cream lining, then the lamps with occlusion.
        red, green, blue = .048*ao, .041*ao, .034*ao
        for j in range(len(lights)):
            l = lights[j]
            a, b, c = l[0]-x, l[1]-y, l[2]-z
            d2 = a*a+b*b+c*c
            if d2 > 49. or l[3] < .009*d2:
                continue
            f = a*u+b*v+c*w
            if f <= 0:
                continue
            d = math.sqrt(d2+.001)
            gain = f/(d*(d2+.26))*(1.-d2/49.)**2
            if gain*l[3] < .003:
                continue
            _, hit, _, _ = bake._hit(x,y,z,a/d,b/d,c/d,d-l[6],p0,e1,e2,box,link,True)
            if hit >= 0:
                gain *= .036
            gain *= .83+.63*ao
            red += l[3]*gain
            green += l[4]*gain
            blue += l[5]*gain
        out[0,i] = (red,green,blue)
        # A single off-axis slot throws light over the slings and platform.
        Z = z+z0
        if dock:
            dz = Z+(.095-.0062*x)*(24-y)
            shaft = math.exp(-(dz/1.61)**4)*max(0., v+.098*w)
            ribs = min(1.,abs((x+5)%10-5)*1.45+.04)
            day = (.155+.79*math.exp(-(dz/12.4)**2)+shaft*ribs*5.4)*ao
        else:
            aperture = math.exp(-((Z+1.)/(6.7+y*.31))**4)
            _, hit, _, _ = bake._hit(x,y,z,.09,1.,-.17,max(.015,17.6-y),p0,e1,e2,box,link,True)
            if hit >= 0:
                aperture *= .14
            day = (.063+aperture*(.62+.76*max(v,0.))+
                   .73*max(0.,-w)*math.exp(-((x-5)/8.)**4-((Z+13)/6.)**2))*ao
        out[1,i] = (day*.91, day, day*1.12)
    return out


def light_room(k, stock, side, dock):
    """The Square's contact and lamp rays. Reserve the densest charts for the island."""
    light = bake.Bake()
    light.where, light.luv = {}, []
    parts = k.pieces()
    faces, colour, charts = [], [], []

    def shade(tag, p, t):
        if tag['shade'] and not tag['bits'] & (LIT | ALWAYS):
            big = p[t]
            big = big[np.max(np.ptp(big, axis=1), axis=1) > .29]
            if len(big):
                faces.append(big)
                colour.append(np.tile(bake.albedo(tag, room_paint.average), (len(big), 1)))

    for i, (tag, p, n, ao, uv, tri) in enumerate(parts):
        shade(tag, p, tri)
        sky = tag.get('skylight', False)
        if tag['dark'] or tag['bits'] & (LIT | ALWAYS) or np.ptp(p, axis=0).max() < .65:
            continue
        for c in bake.charts(p, n, tri, least=.5 if sky else 2.8)[0]:
            if c[6] < .45 and not sky:
                continue
            if i not in light.where:
                light.where[i] = len(light.luv)
                light.luv.append(np.full((len(p), 2), -1.))
            charts.append((i, c, sky))
    for name, R, o, *_ in k.copies:
        if name in stock:
            for tag, p, n, ao, uv, t in stock[name].pieces():
                shade(tag, p@R+o, t)
    T = np.concatenate(faces)
    order, box, link = bake._build(T.min(1).astype('f'), T.max(1).astype('f'))
    T = T[order]
    scene = T[:, 0].copy(), T[:, 1]-T[:, 0], T[:, 2]-T[:, 0]
    rho = np.concatenate(colour)[order].astype('f')
    pitch = .12
    scale = 1 if side == 256 else 2
    while True:
        sizes = [(math.ceil(c[5]/pitch)+3, math.ceil(c[6]/pitch)+3) for _, c, _ in charts]
        slots = bake.pack(sizes, side//scale)
        if slots is not None:
            break
        pitch *= 1.06
        assert pitch < 5
    print(len(charts), 'charts, metres/pixel', round(pitch/scale, 3), flush=True)
    points, normals, windows, pixels = [], [], [], []
    for (i, (idx, a, b, u, v, w, h, m), sky), (x, y), (sw, sh) in zip(charts, slots, sizes):
        p = parts[i][1][idx]
        x, y, sw, sh = x*scale, y*scale, sw*scale, sh*scale
        uv = np.stack([(p@u-a)/w, (p@v-b)/h], 1)
        light.luv[light.where[i]][idx] = ((x+scale, y+scale)+uv*(sw-2*scale, sh-2*scale))/side
        j, l = np.indices((sh, sw)).reshape(2, -1)
        A = np.clip((l+.5-scale)*w/(sw-2*scale), .012, w-.012)
        B = np.clip((j+.5-scale)*h/(sh-2*scale), .012, h-.012)
        points.append((A+a)[:, None]*u+(B+b)[:, None]*v+((p@m).mean()+.016)*m)
        normals.append(np.tile(m, (len(l), 1)))
        windows.append(np.full(len(l), sky))
        pixels.append((y+j)*side+x+l)
    light.lo = np.array([-31.96, .05, -k.site.d-.3])
    light.hi = np.array([31.96, k.site.h-.05, -.4])
    light.dims = (24, 9, 32)
    grid = np.stack(np.meshgrid(*[np.linspace(a, b, n) for a, b, n in
                                  zip(light.lo, light.hi, light.dims)], indexing='ij'), -1).reshape(-1, 3)
    points.append(np.repeat(grid, 6, 0))
    normals.append(np.tile(np.concatenate([np.eye(3), -np.eye(3)]), (len(grid), 1)))
    windows.append(np.zeros(len(grid)*6, bool))
    P, N, glass, pixels = map(np.concatenate, (points, normals, windows, pixels))
    lamps = np.array([(*q.p, *q.c, q.r) for q in k.lamps])
    centre = k.site.d/2+.35
    layers = expose(P, N, glass, lamps, dock, centre, *scene, box, link)
    light.eye = eye = np.array([-7., 1.7, -centre])
    light.pics, light.air, light.cube = [], [], []
    D = bake._cube(64)
    for day, layer in enumerate(layers):
        pic = np.zeros((side*side, 3), 'f')
        pic[pixels] = layer[:len(pixels)]
        light.pics.append(pic.reshape(side, side, 3))
        air = bake._probe(layer[len(pixels):].reshape(-1, 6, 3), light.dims)
        air[..., :3] *= 1.63 if day else 1.34
        air[..., 3:] *= .56
        light.air.append(air)
        cube = bake._look(np.tile(eye, (len(D), 1)), D, *scene, rho, box, link, rho,
                          np.zeros_like(rho), np.zeros((len(T), 6), 'f'), np.zeros(len(T), np.int64),
                          light.pics[-1], np.full((1, 3), .44, 'f'), day*2)
        cube *= .18
        if day:
            # The long bright opening in the polished floor and the steel cheeks.
            slit = np.maximum(0., D[:, 1])**3*np.exp(-(D[:, 2]/(.127 if dock else .415))**4)
            cube += slit[:, None]*(1., 1.05, 1.13)
        else:
            for q in k.lamps:
                ray = np.asarray(q.p)-eye
                dist = np.linalg.norm(ray)
                r = max(.025, q.r/dist)
                u, v, w = ray/dist
                streak = np.exp(-((D[:, 0]*w-D[:, 2]*u)/r)**2-((D[:, 1]-v)/(.102+r))**2)
                cube += (streak*(D[:, 0]*u+D[:, 2]*w > 0))[:, None]*(.32, .225, .158)
        light.cube.append(cube.reshape(6, 64, 64, 3))
    return light


def pack_room(name, k, out, stock, full, trial):
    # Keep existing models in the pair, notably the running tunnel and its lights.
    table = {m['name'].item().decode(): i for i, m in enumerate(out['MODL'])}
    out['models'].update(table)
    own = sum(len(t) for *_, t in k.parts)
    total = own+sum(int(out['MODL'][table[n]]['count'])//3 for n, *_ in k.copies)
    print('triangles', own, 'with copies', total, flush=True)
    assert own <= 260000 and total <= 700000
    light = light_room(k, stock, 256 if trial else 1024, name == 'kd_dock')
    if trial:
        light.pics = [q.repeat(2, 0).repeat(2, 1) for q in light.pics]
    else:
        full[name] = np.stack([bake.bc6(q) for q in light.pics])
        light.pics = [q.reshape(512, 2, 512, 2, 3).mean((1, 3)) for q in light.pics]
    # Only the static lining changes origin. Lift leaves keep their room-space pivots.
    centre = .35+k.site.d/2
    for tag, p, *_ in k.pieces():
        if tag['group'] == 'room':
            p[:, 2] += centre
        assert abs(p).max() <= 32.7, (name, p.min(0), p.max(0))
    at = len(out['DRAW'])
    i = rooms.pack(name, dict(kind='works', hours=[(0, 28)]*7), k, k.site, light, {}, out)
    d = out['DRAW'].pop(at)
    assert d['what'] == 1
    model = len(out['MODL'])
    out['MODL'].append(np.array(((name+'_shell').encode(), d['first'], d['count'], 0, 0, d['base'], 48, 0, 0), rooms.MODEL))
    out['COPY'].append(np.array(((0, 0, -centre), 1, (0, 0, 0, 1), 0xffffffff, 0, model, i), rooms.COPY))
    out['PLAN'][i]['copies'][1] += 1
    for tag, p, *_ in k.pieces():
        if tag['group'] == 'room':
            p[:, 2] -= centre


def refit(src, dst, mode='full'):
    src, dst = Path(src), Path(dst)
    if src.resolve() == dst.resolve() or mode not in ('trial', 'full'):
        raise ValueError('Give the refit its own folder and full or trial')
    dst.mkdir(parents=True, exist_ok=True)
    kit.CACHE = dst.parent/'cache'
    kit.CACHE.mkdir(exist_ok=True)
    town = lotsof.Town(src/'city.trc')
    old = town.get(b'ROOM', rooms.ROW)
    assert not {n.encode() for n, *_ in ROOMS} & set(old['name'])
    h = next(r for r in old if r['front'] == FRONTS[0])
    Lot = namedtuple('Lot', 'a d prism low')
    lot = Lot(h['o'][[0, 2]].astype(float)/lotsof.S, h['along'], -1, -30000)
    rows, below, builds, full = [], [], {}, {}
    stock = {**deep_ocean.models(), **deep_dock.models()}
    assert all(len(n.encode()) <= 16 for n in stock)
    for name, build, x in ROOMS:
        f = rooms.Frame(lot, 0, DEEP-kit.M*40)
        f.o = f(x, 0, 130)[[0, 2]]
        k = builds[name] = build()
        for lamp in k.lamps:
            power = lamp.c[0]*(1.62 if name == 'kd_dock' else 1)
            lamp.c = (power, .624*power, .381*power)
        s = k.site
        print(name, f(0, 0, 0), len(k.lamps), 'lamps', len(k.floors), 'treads',
              len(k.grips), 'grips', len(k.uses), 'uses', len(k.seats), 'seats', flush=True)
        assert all(len(n.encode()) <= 16 for n, *_ in k.uses)
        rows.append((name.encode(), f(0, 0, 0), f.a, s.w, s.d, s.h, 0, 0, 0, -1, s.door, 6, 0, 0, -1))
        below.append((lot, s, f, k))
    town.put(b'ROOM', np.concatenate([old, np.array(rows, rooms.ROW)]))
    ground = town.sec[b'HGHT'], town.sec[b'SURF']
    print('carve', rooms.carve(town, below), flush=True)
    town.sec[b'HGHT'], town.sec[b'SURF'] = ground
    town.write(dst/'city.trc')
    if mode == 'full' and (src/'light1024.npz').exists():
        with np.load(src/'light1024.npz') as old_light:
            full.update(old_light)

    def pack(name, k, out):
        pack_room(name, k, out, stock, full, mode == 'trial')

    append(src/'rooms.trr', dst/'rooms.trr', builds, stock, WORDS, pack)
    if mode == 'full':
        np.savez(dst/'light1024.npz', **full)


if __name__ == '__main__':
    refit(*sys.argv[1:])
