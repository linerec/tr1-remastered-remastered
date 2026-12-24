"""Models on an empty floor, for looking at them one at a time (tools/cityview.cpp takes the pictures).

    python -B -I run.py stage FOLDER VIEWS.txt [water|grass|paving] module:build[=key:value;...] ...

Writes FOLDER/city.trc and a view file with three pictures of each: _a near, _b from the side, _c far away (the far version).
More views of one model: module:build@name/yaw/pitch/distance/height[/hour[/aim x/aim z]] in metres round its middle.
"""
import importlib
import math
import sys

import numpy as np

import drive
import facade
import props
import kit
from pack import CHUNK, City, MIDDLE

S = 1024.


def main(folder, views, *what):
    for n in list(facade.MODULES)[8:]:
        facade.MODULES.pop(n)
    floor = 'asphalt_old'
    if what[0] in ('water', 'grass', 'paving', 'setts'):
        floor, what = what[0], what[1:]
    props.PROPS.clear()
    drive.rows = lambda number: np.zeros(0, drive.ROW)      # no cars here
    rows = []
    for w in what:
        spec, *extra = w.split('@')
        spec, *arg = spec.split('=')
        mod, name = spec.split(':')
        arg = {k: eval(v) for k, v in (a.split(':', 1) for a in (arg[0].split(';') if arg else []))}
        build = getattr(importlib.import_module(mod), name)
        fine, far = (kit.make(build, f, **getattr(build, 'opts', {}), **arg) for f in (True, False))
        name += str(len(rows))
        rows.append((name, fine, far, extra, getattr(build, 'flags', 0)))
        make = (lambda f, a=fine, b=far: a if f else b)
        make.near = 400 if np.ptp(fine.data[0]) > 1e5 else 0     # ships are looked at from beside their middle
        props.PROPS[name] = (make, 900, None)
        props.PROPS[name+'_far'] = (lambda f, b=far: b, 900, None)
    out = City()
    for i in range(16):
        for j in range(16):
            s = out.solid(i*CHUNK+1, j*CHUNK+1)
            for a in range(4):
                for b in range(4):
                    x, z = (i*CHUNK+8*a)*S, (j*CHUNK+8*b)*S
                    s.level(x, z, x+8*S, z+8*S, 0, floor)
    assert MIDDLE
    look = dict(wall=('brick_red', 0xFFFFFFFF), trim=('stucco', 0xFFFFFFFF), paint=0xFFFFFFFF, frame=0xFFFFFFFF, seed=1)
    out.facade((500, 500), (1, 0), 0, S, S, 1, 1, [0], look)
    lines, x = [], 60.
    for name, fine, far, extra, flags in rows:
        p = fine.data[0]/434.
        lo, hi = p.min(0), p.max(0)
        c, r = (lo+hi)/2, np.linalg.norm(hi-lo)/2
        wide = max(r*2.4, 6)/2.36
        x += wide/2
        o = (x*S, 256*S)
        x += wide/2
        out.thing(name, o[0], 0, o[1], flags=flags)
        out.thing(name+'_far', o[0], 0, o[1]+200*S)
        out.lamps.append((o[0], 5000, o[1]-r*434-2000, 16000, 1., .7, .4, 1.5))
        k = 434/S

        def view(tag, yaw, pitch, dist, high, hour=13., ax=0., az=0., fov=50, away=0):
            """yaw: where the camera stands, 0 in front."""
            a = math.radians(yaw)
            u, v = o[0]/S+(c[0]+ax+dist*math.sin(a))*k, o[1]/S+away-(c[2]+az+dist*math.cos(a))*k
            lines.append(f'{name}_{tag} {u:.3f} {v:.3f} {high:.2f} {-yaw:.1f} {pitch:.1f} {hour} {fov}')
        d = r*1.45
        view('a', 32, -8, d, c[1]+d*math.tan(math.radians(8)))
        view('b', -78, -14, d, c[1]+d*math.tan(math.radians(14)))
        view('c', 32, -8, d*1.5, c[1]+d*1.5*math.tan(math.radians(8)), away=200)
        for e in extra:
            tag, *v = e.split('/')
            if tag[0] == '=':                               # from a point of the model: x, y, z, the way one looks (0 along x, 90 along z), pitch, hour, field
                x_, y_, z_, a, b, *more = (float(q) for q in v)
                h, fov = (more+[13., 60.])[:2] if len(more) < 2 else more
                lines.append(f'{name}_{tag[1:]} {o[0]/S+x_*k:.3f} {o[1]/S-z_*k:.3f} {y_:.2f} {90+a:.1f} {b:.1f} {h} {fov}')
                continue
            view(tag, *(float(q) for q in v))
        print(f'{name:18s} {fine.triangles():6d} {far.triangles():6d} tris   x {lo[0]:.1f}..{hi[0]:.1f}  y {lo[1]:.1f}..{hi[1]:.1f}  z {lo[2]:.1f}..{hi[2]:.1f}')
    sky = np.full(8*256*256, 235, 'u1')
    out.write(folder+'/city.trc', sky)
    open(views, 'w').write('\n'.join(lines)+'\n')


if __name__ == '__main__':
    main(*sys.argv[1:])
