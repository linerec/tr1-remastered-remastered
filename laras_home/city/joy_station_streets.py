"""Keep the street models where they are. Fit their moving or slippery parts."""
from joy_station import *
from collections import Counter


def inside(p):
    u, v = p[0]/1024, p[2]/1024
    return (205 <= u <= 425 and 265 <= v <= 445 and (u > 265 or v > 345)
            and not (300 <= u <= 330 and 380 <= v <= 410))


def streets(w):
    k = w.k
    used = Counter()

    def name(key):
        used[key] += 1
        return 'st_'+key+str(used[key])

    for h in np.frombuffer(k.sec[b'HOLD'], holds.HOLD):
        if not inside(h['a']):
            continue
        a, b = h['a'].astype(float), h['b'].astype(float)
        if h['kind'] == holds.BEAM and h['room'] >= .29*M and np.linalg.norm(b-a) > 1.7*M:
            if a[1] < b[1]:
                a, b = b, a
            k.chute([a, b], min(.33, h['room']/(2*M)), stand=True, speed=5.5, end=4,
                    flags=WET, name=name('board'), use=[])
        if h['kind'] != holds.AWNING:
            continue
        n = np.array([h['n'][0], 0, h['n'][1]])*h['room']
        k.spring([a, b, b-n, a-n], throw=1.3, high=3.5, give=.16, name=name('canvas'), use=[])

    for kind, t in zip(w.kind, k.things):
        if t['far'] <= 0 or t['flags'] & 8192 or not inside(t['p']):
            continue
        p = t['p'].astype(float)
        scale = int(t['scale'])/4096
        d, up, back = frame(int(t['yaw'])*360/65536)*scale
        if kind in ('lamp_tall', 'lamp_double', 'lamp_old'):
            if kind == 'lamp_old':
                point = p+1640*up
                for j in (-1, 1):
                    grip = point+j*191*d
                    k.swing(grip, grip-46*up, angle=57, name=name('iron'), use=[])
                continue
            h, start, end = (3880, 249, 585) if kind == 'lamp_tall' else (4250, 258, 705)
            a, b = p+h*up-start*back, p+h*up-end*back
            k.swing((a+b)*.5, (a+b)*.5-67*up, pushes=.86, angle=64, name=name('lamp'), use=[])
        elif kind == 'railing':
            a, b = p+416*up-512*d, p+416*up+512*d
            k.chute([a, b], .13, stand=True, speed=6, end=4, flags=WET, name=name('rail'), use=[])
        elif kind in ('vent', 'ac_unit'):
            c = p+(434 if kind == 'vent' else 548)*up
            k.wind(c-[170, 12, 170], c+[170, 1340, 170], height=3.05, lift=17,
                   name=name('extract'), use=[])
        elif kind == 'bench':
            a, b = p+420*up+102*back-376*d, p+420*up+102*back+376*d
            w.hold(a, b, room=.12)
        elif kind == 'skip':
            k.soft(p-[310, 0, 310], p+[310, 575*scale, 310], stuff=0, depth=.15,
                   name=name('carton'), use=[])
        elif kind.startswith(('tree_litter_', 'high_leaves.')):
            r = 486 if kind.startswith('tree_') else 173
            k.soft(p-[r, 9, r], p+[r, 20, r], stuff=1, depth=.045,
                   name=name('leaves'), use=[])
        elif kind in ('greens_rope_coil', 'harb2_hawser_coil'):
            height = 26 if kind == 'greens_rope_coil' else 79
            k.soft(p-[202, 4, 202], p+[202, height, 202], stuff=5, depth=.045,
                   name=name('coil'), use=[])
    # Swept to the edge of the courts by City Hall and the railway, then left.
    # Measure the ground at each leaf so the edges follow the camber.
    for u, v in ((266.5, 267), (289.5, 265.5), (315, 276.5), (321, 435),
                 (333, 429.5), (330.5, 410), (319.5, 417), (308, 425)):
        if k.surf[int(u*4), int(v*4)] & 8:
            continue
        p = np.array([u*1024, k.ground(u*1024, v*1024), v*1024])
        k.soft(p-[327, 8, 298], p+[327, 68, 298], stuff=1, depth=.094,
               name=name('sweep'), use=[])
        pile = model()
        with pile.at(scale=(1, 1, .78)):
            pile.lathe([(.82, -.071), (.64, .063), (.23, .149)], 11, ('soil', rgb(110, 76, 40)))
        for i in range(64):
            a, r = i*2.4+v, .94*(i/64)**.5
            x, z = r*cos(a), .78*r*sin(a)
            h = max(.016, .207-.22*r)
            y = (k.ground(p[0]+M*x, p[2]+M*z)-p[1])/M
            with pile.at(x, max(y+.01, h), z, turn=i*47, tilt=14*cos(i)):
                colour = ((152, 102, 42), (119, 84, 35), (174, 124, 58), (91, 89, 42))[i%4]
                pile.quads([[(-.11, 0, 0), (-.02, .016, .081), (.11, .032, 0), (.022, 0, -.061)]],
                           ('fabric', rgb(*colour)), two=True)
        w.put('sweep_'+str(int(u)), p, pile, moving=True)
    print('street fittings', sorted(used.items()))
