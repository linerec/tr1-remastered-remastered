"""Second pass over the town's vehicle stock. Distances here are in metres."""
import numpy as np


def clear_kerbs(fit, things, names, kinds):
    first = fit.head[3]
    lot = np.flatnonzero((things['far'] > 0) & np.isin(things['mesh'], [first+names.index(n) for n in kinds if n in names]))
    rows = things[lot]
    pos = rows['p'][:, [0, 2]] / 434
    surf = np.frombuffer(fit.sec[b'SURF'], 'u1').reshape(2048, 2048)
    def road(p):
        return surf[tuple(np.clip((p*434/256).astype(int), 0, 2047).T)]
    # Use the extent along the crossing, not just the nearest wheel.
    angle = rows['yaw'] * (np.pi/32768)
    front = np.column_stack((np.sin(angle), -np.cos(angle)))
    half = np.zeros(len(rows))
    for model in np.unique(rows['mesh']):
        p = fit.triangles(model)[0]
        half[rows['mesh'] == model] = abs(p[:, :, 2]).max()/434
    def footprint(d):
        return half*abs(front @ d) + .96*abs(front @ [-d[1], d[0]])
    schools = np.zeros(len(rows), bool)
    # builds_school.road: gate and staggered markings on the near kerb,
    # landing and sight line on the opposite kerb. Detect the road afresh.
    for name, x in [('terrace', 0), ('georgian', 1), ('estate', -1.6), ('suburb', -4.8)]:
        if 'school_'+name not in names:
            continue
        for school in things[things['mesh'] == first+names.index('school_'+name)]:
            a = int(school['yaw'])*np.pi/32768
            d = np.array([np.cos(a), np.sin(a)])
            n = np.array([d[1], -d[0]])
            origin = school['p'][[0, 2]]/434
            run = np.arange(.1, 64, .1)
            tar = road(origin+run[:, None]*n) & 8
            if not tar.any():
                continue
            lo = run[tar.argmax()]
            hi = run[((run > lo) & (tar == 0)).argmax()]
            z = (pos-origin) @ n
            schools |= (z >= lo-1) & (z <= hi+1) & (abs((pos-origin) @ d-x) < footprint(d)+np.where(z < (lo+hi)*.5, 13.6, 3.5))
    crossing = np.zeros_like(schools)
    for row in np.frombuffer(fit.sec[b'TXNG'], '<f4').reshape(-1, 9):
        delta = pos-row[:2]/434
        d = row[2:4]
        across = delta @ [-d[1], d[0]]
        keep = 1.95 if row.view('u1')[32] else 1.25
        crossing |= (abs(delta @ d) < keep+footprint(d)) & (across < row[4]/434+1.1) & (across > -row[5]/434-1.1)
    grass = (road(pos) == 3) & (rows['mesh'] != first+names.index('ice_van'))
    remove = schools | crossing | grass
    print('Parking', len(rows), 'school', schools.sum(), 'crossings', crossing.sum(), 'verge', grass.sum(), 'vacated', remove.sum())
    # As for cars held in reserve, keep the THNG indices and their chunk.
    things['far'][lot[remove]] = 0
    things['p'][lot[remove], 1] = -32000
    return lot[~remove]

# A byte of the paint is normally used for flake and grime. Only these
# meshes accept fleet codes there. The registration and slope stay intact.
FLEET = ('van_small', 'van_large', 'lorry_box', 'bus_double', 'taxi')
# Collection points and customers (plan blocks). Other trades are on rounds
# in city_traffic.cpp, never parked here. Same business on two body sizes.
CUSTOMERS = {
    2: [(110, 198), (200, 295), (190, 425)], 3: [(340, 150), (203, 294), (290, 166)],
    4: [(200, 295), (340, 150), (252, 385)], 6: [(320, 367), (245, 425), (415, 424)],
    10: [(270, 171), (319, 71), (310, 477)], 11: [(198, 73), (275, 315), (333, 115)],
    12: [(111, 98), (98, 332), (196, 408)], 14: [(200, 437), (178, 353), (262, 396)],
    17: [(420, 426), (101, 353), (189, 142)], 19: [(194, 328), (324, 171), (279, 401)],
    24: [(96, 151), (314, 468), (413, 441)], 26: [(316, 486), (398, 426)]}
SAME = {21: 17, 22: 19, 27: 3}


def paint_lot(things, lot, names, first):
    p = things['p'][:, [0, 2]]/1024
    def stock(model):
        return lot[things['mesh'][lot] == first+names.index(model)]
    def mark(i, code):
        things['tint'][i] = (int(things['tint'][i]) & 0xffffff) | ((128+code) << 24)
    def key(i):
        return tuple(p[i])
    def distance(i, point):
        return float(np.linalg.norm(p[i]-point))
    taken = {}
    def serve(i, choices):
        def score(code):
            firm = SAME.get(code, code)
            return min(distance(i, pt) for pt in CUSTOMERS[firm]) + 26*len(taken.get(firm, []))
        for code in sorted(choices, key=score):
            firm = SAME.get(code, code)
            stops = taken.setdefault(firm, [])
            if all(distance(i, p[k])*1024 >= 150*434 for k in stops):
                stops.append(i)
                mark(i, code)
                return True
        return False
    trucks = stock('lorry_box')
    for i in sorted(trucks, key=key):
        if not serve(i, (21, 22, 24, 26, 27)):
            # More delivery bays in range than independent hauliers.
            # Send smaller vehicles for the other loads. Their wheelbase
            # and track fit wholly within the original parking envelope.
            things['mesh'][i] = first+names.index('van_large')
    small, large = stock('van_small'), stock('van_large')
    vans = np.concatenate([small, large])
    # One joke, on a white tradesman's van with a clear view of its doors.
    # Prefer a gap at the end of a row in the wharf district.
    special = None
    for i in sorted(large, key=lambda i: distance(i, (266, 157))):
        a = int(things['yaw'][i])*np.pi/32768
        eye = p[i]+np.array([-np.sin(a), np.cos(a)])*2.1
        if np.linalg.norm(p[lot[lot != i]]-eye, axis=1).min() > 1.9:
            special = i
            things['tint'][i] = 0xb0e8eeee
            print('Dirty rear', p[i])
            break
    jobs = [c for c in CUSTOMERS if c <= 20]
    need = round(len(vans)*.6)
    assigned = 0
    # Allocate near the named premises first, then distribute remaining
    # delivery work through the town without filling a single street.
    def priority(i):
        nearest = min(distance(i, pt) for c in jobs for pt in CUSTOMERS[c])
        return nearest*.25 + int(things['seed'][i]) % 97, key(i)
    for i in sorted(vans, key=priority):
        if i != special and assigned < need:
            assigned += serve(i, jobs)
    taxis = sorted(stock('taxi'), key=key)
    for k, i in enumerate(taxis):
        if max(int(things['tint'][i]) >> b & 255 for b in (0, 8, 16)) < 32:
            mark(i, 39 if k % 8 == 3 else 40 if k % 8 == 5 else 41)
    print('Lettered', assigned, 'of', len(vans), 'vans,', sum(map(len, taken.values()))-assigned, 'of', len(stock('lorry_box')),
          'boxes, visits', {k: len(v) for k, v in taken.items()})
    assert assigned == need


def pictures():
    from pathlib import Path
    from PIL import Image
    import io
    root = Path('build/street/job_s_cars/art')
    # One layer per design. Extend the last row/column to the layer
    # boundary so trilinear filtering can never borrow another advert.
    levels = [bytearray() for _ in range(8)]
    def store(im, spray=False):
        pad = ((0, 512-im.height), (0, 1024-im.width), (0, 0))
        im = Image.fromarray(np.pad(np.asarray(im.convert('RGBA')), pad, mode='edge'))
        for level, buf in enumerate(levels):
            if level:
                size = (im.width//2, im.height//2)
                # RGBA resizing premultiplies, losing the colour spread
                # under the clear parts of the two spray masks.
                if spray:
                    im = Image.merge('RGBA', [c.resize(size, Image.Resampling.LANCZOS) for c in im.split()])
                else:
                    im = im.resize(size, Image.Resampling.LANCZOS)
            dds = io.BytesIO()
            im.save(dds, 'DDS', pixel_format='DXT5')
            assert dds.getvalue()[84:88] == b'DXT5'
            buf.extend(dds.getvalue()[128:])
    for prefix, count in [('van', 20), ('lorry', 8), ('strip', 10), ('taxi', 3)]:
        paths = sorted(root.glob(prefix+'_*.png'))
        assert len(paths) == count
        for path in paths:
            store(Image.open(path))
    for name in ('dirt_side', 'back_dirt'):
        store(Image.open(root/(name+'.png')), spray=True)
    names = Image.open(root/'names.png')
    for y in range(0, 2048, 512):
        store(names.crop((0, y, 1024, y+512)))
    for level, buf in enumerate(levels):
        assert len(buf) == 47*(1024 >> level)*(512 >> level)
    print('LIVR BC3 including mips', sum(map(len, levels)))
    return levels


def fit_stock(fit, things, names, lot, mesh_type):
    first = fit.head[3]
    sec = fit.sec
    paint_lot(things, lot, names, first)
    models = np.frombuffer(sec[b'MESH'], mesh_type).copy()
    for k, name in enumerate(bytes(sec[b'PNAM']).decode().strip('\0').split('\0')):
        base = 'lorry_box' if name.startswith('unload_') else name.removesuffix('.body')
        if base in FLEET:
            code = FLEET.index(base)+1
        elif base in ('lorry_skip', 'lorry_tipper', 'breakdown'):
            code = 7
        elif base in ('hatch80', 'hatch90', 'city', 'saloon', 'executive', 'estate', 'people', 'coupe', 'hatch80_worn', 'saloon_dented'):
            code = 6
        else:
            continue
        models['flags'][first+k] |= code << 24
    sec[b'MESH'] = models.tobytes()
    sec[b'THNG'] = things.tobytes()
    if b'LIVR' not in sec:
        fit.head[0] += 1
        fit.order.append((b'LIVR', 1, 0, 0))
    sec[b'LIVR'] = pictures()
