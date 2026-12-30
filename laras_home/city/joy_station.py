"""Small ironwork shared by the gasworks, station and theatres. Local north is +z."""
from math import ceil, cos, sin, radians, pi
import numpy as np
import holds
from kit import Kit, M, rgb, _coded
from mesh import MAT
from fit_climb import FACE
from toykit import SOUND, WET, CALLED, KEPT, rect

blue = ('gloss', rgb(42, 81, 86))
red = ('gloss', rgb(156, 58, 38))
cream = ('gloss', rgb(228, 215, 183))
ochre = ('gloss', rgb(177, 99, 43))
canvas = ('fabric', rgb(208, 187, 147))
boards = [('boards', rgb(*c)) for c in ((129, 111, 91), (121, 106, 92), (145, 125, 101),
          (133, 117, 104), (130, 113, 92), (164, 146, 119), (138, 118, 96), (121, 106, 92))]
zinc = ('metal', rgb(98, 109, 111))
X, Y, Z = np.eye(3)


def unit(v):
    return v/np.linalg.norm(v)


def frame(a):
    c, s = cos(radians(a)), sin(radians(a))
    return np.array([[c, 0, s], Y, [-s, 0, c]])


def model(angle=0):
    m = Kit()
    m.R = frame(angle)*[1, 1, -1]
    return m


class Works:
    def __init__(self, k):
        self.k = k
        self.faces, self.walls, self.grips = [], [], []
        self.library = {}
        self.fixed = []
        self.kind = np.asarray(k.names)[k.things['mesh']-k.head[3]]

    def find(self, name, u, v):
        ix, = np.where((self.kind == name) & (self.k.things['far'] > 0))
        d = np.linalg.norm(self.k.things['p'][ix][:, [0, 2]]/1024-[u, v], axis=1)
        if min(d) > 8:
            raise ValueError(name)
        return self.k.things[ix[d.argmin()]]

    def put(self, name, p, m=None, angle=0, moving=False, far=150):
        k = self.k
        if name in self.library:
            row = self.library[name].copy()
            row['p'] = p
            k.props.append(row)
        else:
            k._mesh('joy_st_'+name, p, m, 0)
            row = k.props[-1]
            row['far'] = far*M
            self.library[name] = row
        row['yaw'] = round(angle*65536/360) % 65536
        if moving:
            # Assign the custom model to the preceding use=[] row.
            a = list(k.add[-1])
            assert a[5] == -1
            a[5:7] = [len(k.things)+len(k.props)-1, 1]
            k.add[-1] = tuple(a)
        else:
            row['seed'] = 0x6a790003
            self.fixed.append(len(k.props)-1)

    def draw_groups(self):
        # Only chunk spans and TOYS spans reach the renderer. Fixed ironwork
        # belongs to the nearest machine as an unanimated part (role 3).
        from toykit import TPT, CHNK
        k = self.k
        base = len(k.things)
        first = len(k.sec.get(b'TPTS', b''))//TPT.size
        points = np.asarray([TPT.unpack(p)[:3] for p in k.points])
        centres = np.array([points[a-first:a-first+n].mean(0) for _, _, _, a, n, *_ in k.add])
        groups = [[] for _ in k.add]
        # Reserve empty scenery spans for the long views, especially the jib.
        # Group smaller equipment with its toy to leave room for other quarters.
        chunks = np.frombuffer(k.sec[b'CHNK'], CHNK).copy()
        spans = np.frombuffer(k.sec[b'GDS3'], '<u4').reshape(-1, 2).copy()
        free = np.flatnonzero(spans[:, 1] == 0)
        scenery = {}
        for i in self.fixed:
            row = k.props[i]
            if row['far'] >= 160*M and len(free):
                j = free[np.linalg.norm(chunks['c'][free]-row['p'], axis=1).argmin()]
                scenery.setdefault(j, []).append(i)
                continue
            d = centres-k.props[i]['p']
            groups[int(np.argmin(np.sum(d*d, axis=1)))].append(i)
        props = []
        for j, row in enumerate(k.add):
            a = list(row)
            p, n = a[5:7]
            ids = list(range(p-base, p-base+n))+groups[j]
            a[5:7] = [base+len(props) if ids else -1, len(ids)]
            props.extend(k.props[i] for i in ids)
            k.add[j] = tuple(a)
        for j, ids in scenery.items():
            spans[j] = base+len(props), len(ids)
            for i in ids:
                row = k.props[i]
                props.append(row)
                _, v, _, scale = k.models[int(row['mesh'])-k.head[4]]
                p = v['p'].astype(float)*scale*[1, 1, -1]+row['p']
                chunks['r'][j] = max(chunks['r'][j], np.linalg.norm(p-chunks['c'][j], axis=1).max()+80)
                chunks['high'][j] = max(chunks['high'][j], p[:, 1].max())
        k.sec[b'GDS3'] = spans.tobytes()
        k.sec[b'CHNK'] = chunks.tobytes()
        print('scenery spans', len(scenery))
        assert len(props) == len(k.props)
        k.props = props

    def strip(self, a, b, width, mat='steel'):
        h = unit(np.cross(Y, b-a))*width*M/2
        self.faces.extend([([a-h, a+h, b+h], MAT[mat]), ([a-h, b+h, b-h], MAT[mat])])

    def wall(self, a, b, width, depth, matter=11):
        self.walls.append((a[[0, 2]], b[[0, 2]], width*M/2, a[1]-depth*M, a[1], matter))

    def hold(self, a, b, kind=holds.BEAM, n=(0, 0), flags=17, room=.48):
        count = max(1, ceil(np.linalg.norm(b-a)/4060))
        q = np.linspace(a, b, count+1)
        for i, (u, v) in enumerate(zip(q, q[1:])):
            f = flags if i == count-1 or kind not in (1, 2, 7) else flags & ~1
            self.grips.append((u, v, n, kind, f, room*M, holds.NONE, 0))

    def finish(self):
        self.draw_groups()
        # Stain the kit's bare timber and galvanise the unpainted steel.
        for _, vertices, _, _ in self.k.models:
            for mat, tint in [('boards', boards[1]), ('planks', boards[3]), ('steel', zinc),
                              ('metal', zinc), ('felt', ('felt', rgb(75, 80, 84)))]:
                bare = (vertices['m'] == MAT[mat]) & (vertices['uv'][:, 1] != 0)
                vertices['uv'][bare] = np.rint((np.array(_coded(tint[1]))/16+.5)*65535)
        sec = self.k.sec
        sec[b'STEP'] += np.array(self.faces, FACE).tobytes()
        import bodies
        sec[b'WALL'] += np.array(self.walls, bodies.WALL).tobytes()
        a = np.concatenate([np.frombuffer(sec[b'HOLD'], holds.HOLD), np.array(self.grips, holds.HOLD)])
        cells = ((a['a']+a['b'])[:, [0, 2]]/8192).astype(int)
        ids = cells[:, 1]*128+cells[:, 0]
        order = np.argsort(ids, kind='stable')
        sec[b'HOLD'] = a[order].tobytes()
        sec[b'HCEL'] = np.searchsorted(ids[order], np.arange(129*129)).astype('<u4').tobytes()
        tris = sum(len(t)//3 for _, _, t, _ in self.k.models)
        print('station triangles', tris, 'things', len(self.k.props), 'holds', len(self.grips),
              'steps', len(self.faces), 'walls', len(self.walls))
        if tris > 60000 or len(self.k.props) > 900:
            raise ValueError('over quarter budget')


class Site:
    def __init__(self, work, centre, angle=0):
        self.w, self.k, self.o, self.angle = work, work.k, np.asarray(centre, float), angle
        self.r = frame(angle)
        self.m = model(angle)

    def __call__(self, x, y, z):
        return self.o+np.array([x, y, z])@self.r*M

    def ground(self, x, z):
        u, _, v = self(x, 0, z)
        return (self.k.ground(u, v)-self.o[1])/M

    def deck(self, x, z, x1, z1, y, depth=.14, mat='boards'):
        if mat == 'boards':
            # Boards lie across the bearers. Alternate the stain and nail the ends.
            along = z1-z > 1.6*(x1-x)
            n = max(1, round((x1-x if along else z1-z)/.27))
            for i in range(n):
                a, b = x, z
                c, d = x1, z1
                if along:
                    a, c = x+(x1-x)*i/n, x+(x1-x)*(i+1)/n-.009
                else:
                    b, d = z+(z1-z)*i/n, z+(z1-z)*(i+1)/n-.009
                self.m.box(a, y-depth, b, c, y, d, boards[(i+int(y))%8])
                if i%2 == 0:
                    for u, v in [(a+.087, b+.087), (c-.087, d-.087)]:
                        self.m.floor(u-.018, v-.018, u+.018, v+.018, y+.004, 'rust')
        elif mat == 'steel':
            self.m.box(x, y-depth, z, x1, y, z1, zinc)
            for b in (z, z1-.046):
                self.m.box(x, y-.068, b, x1, y+.002, b+.046, 'rust')
        else:
            self.m.box(x, y-depth, z, x1, y, z1, mat)
        self.w.wall(self(x, y, (z+z1)/2), self(x1, y, (z+z1)/2), z1-z, depth,
                    10 if mat in ('boards', 'planks') else 11)

    def post(self, x, z, y, w=.12, mat='steel', low=None):
        if low is None:
            low = self.ground(x, z)-.08
        self.m.box(x-w/2, low, z-w/2, x+w/2, y, z+w/2, mat)
        self.w.wall(self(x-w/2, y, z), self(x+w/2, y, z), w, y-low)

    def ladder(self, x, z, y, normal, low=None):
        if low is None:
            low = self.ground(x, z)
        n = np.array([normal[0], 0, normal[1]])
        h = np.cross(Y, n)*.33
        a, b = np.array([x, low, z]), np.array([x, y, z])
        self.m.bars([a-h, a+h], [b-h, b+h], .056, blue, caps=True)
        steps = np.linspace(a, b, ceil((y-low)/.31)+1)[1:]
        self.m.bars(steps-h, steps+h, .039, 'steel')
        self.w.hold(self(*a), self(*b), holds.LADDER, (n@self.r)[[0, 2]], room=0)

    def wire(self, a, b):
        a, b = np.array(a), np.array(b)
        # A line is measured at hand height.
        for p in (a, b):
            self.m.bars(p-2.22*Y, p+.09*Y, .105, blue, caps=True)
            self.m.lathe([(.12, -.12), (.12, .08)], 8, red, p)
        self.m.tube([a, b], .034, 'steel', 8)
        self.w.hold(self(*a), self(*b), holds.LINE, flags=16, room=0)

    def lift(self, name, x, z, lo, hi, duration, called=False, width=.85, length=1.18):
        k = self.k
        a, b = self(x, lo, z), self(x, hi, z)
        k.lift([(*a, 0), (*b, duration)], width=width, length=length, yaw=-self.angle,
               flags=SOUND | (CALLED if called else 0), rail=.86, name=name, style='cradle', dwell=3)
        for j in (-1, 1):
            self.post(x+j*(width+.16), z, hi+2.65, .09, blue, lo-.15)
            self.m.tube([[x+j*width, lo, z], [x+j*width, hi+2.65, z]], .024, 'steel')
        self.m.bars((x-width-.3, hi+2.65, z), (x+width+.3, hi+2.65, z), .16, blue, caps=True)

    def save(self, name, far=160):
        self.w.put(name, self.o, self.m, far=far)
