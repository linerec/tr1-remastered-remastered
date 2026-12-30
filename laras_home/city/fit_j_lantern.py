"""run.py fit_j_lantern OLD NEW. After the last stall goes home."""
import sys

import numpy as np
from scipy.spatial import cKDTree

from fit_j_eye_evening import WARM, WHITE
from fit_s_night import world_of
from mesh import MAT
from pack import CHNK, MESH, VERTEX
from toykit import Kit, M, TOY, Toys, rgb

S = 1024
X, Y, Z = np.eye(3)
iron = 'metal', rgb(55, 62, 59)
bronze = 'metal', rgb(155, 112, 59)
green = 'gloss', rgb(42, 79, 72)
glass = 'lamp', rgb(255, 228, 176)


def occupancy(lights):
    """Same disc against square test as light_squares. Count even switched-off rows."""
    grid = np.zeros((64, 64), int)
    for x, _, z, reach in lights[:, :4].astype(float)/(8*S):
        for i in range(max(0, int(x-reach)), min(64, int(x+reach)+1)):
            for j in range(max(0, int(z-reach)), min(64, int(z+reach)+1)):
                if max(0, abs(x-i-.5)-.5)**2 + max(0, abs(z-j-.5)-.5)**2 <= reach**2:
                    grid[i, j] += 1
    return grid


def fitting():
    m = Kit()
    m.R[2, 2] = -1
    return m


def lantern():
    # The shallow six-sided rose leaves room under the low stone cupola.
    m = fitting()
    m.lathe([(.034, .107), (.034, .167), (.105, .174), (.105, .214)], 12, iron)
    m.lathe([(.192, .082), (.192, .104), (.071, .139), (.046, .14)], 12, bronze)
    m.lathe([(.126, -.088), (.16, .088)], 6, glass)
    for a in np.arange(6)*np.pi/3:
        d = np.array([np.cos(a), 0, -np.sin(a)])
        m.tube([d*.126-Y*.088, d*.16+Y*.088], .009, iron)
    m.lathe([(.104, -.111), (.14, -.102), (.14, -.087)], 6, bronze, cap=False)
    a = np.arange(6)*np.pi/3
    m.poly([(.106*np.cos(t), -.11, -.106*np.sin(t)) for t in a[::-1]], glass)
    return m


def cage(anchor):
    # An enamel shade, opal bulb and wire guard on a short bent conduit.
    m = fitting()
    m.lathe([(.056, -.109), (.099, -.066), (.106, .018), (.087, .109)], 12, glass)
    m.lathe([(.157, .075), (.157, .094), (.079, .15), (.057, .15), (.053, .21)], 12, green)
    m.lathe([(.118, .063), (.148, .078)], 12, 'alu', cap=False)
    for a in np.arange(6)*np.pi/3:
        d = np.array([np.cos(a), 0, -np.sin(a)])
        m.tube([d*.125+Y*.077, d*.115-Y*.08, d*.048-Y*.13], .006, iron)
    m.lathe([(.054, -.136), (.054, -.122)], 10, iron)
    path = [Y*.19, Y*.27]
    if anchor[1] < 0:
        path.append(anchor*[1, 0, 1]+Y*.27)
    if np.linalg.norm(path[-1]-anchor) > .001:
        path.append(anchor)
    m.tube(path, .027, iron, 8)
    return m


class Lamps(Toys):
    def __init__(self, src):
        super().__init__(src, checks='off')
        self.old_lights = np.frombuffer(self.sec[b'LAMP'], '<f4').reshape(-1, 8)
        self.lights = self.old_lights.copy()
        self.toys = {r[0].rstrip(b'\0').decode(): r for r in TOY.iter_unpack(self.sec[b'TOYS'])}
        self.pts = np.frombuffer(self.sec[b'TPTS'], '<f4').reshape(-1, 4)
        self.kinds = np.frombuffer(self.sec[b'MESH'], MESH)
        self.index = np.frombuffer(self.sec[b'INDX'], '<u4')
        self.fittings = {}
        self.vertices = np.frombuffer(self.sec[b'VERT'], VERTEX)

    def point(self, name, end=False):
        t = self.toys[name]
        return self.pts[t[3]+(t[4]-1 if end else 0), :3].astype(float)

    def prop(self, kind, u, v, radius=.12):
        rows = self.things
        here = (rows['mesh'] == self.head[3]+self.names.index(kind)) & (rows['far'] > 0)
        ix, = np.flatnonzero(here & (np.hypot(rows['p'][:, 0]-u*S, rows['p'][:, 2]-v*S) < radius*M))
        return rows[ix]

    def pane(self, mesh):
        k = self.kinds[mesh]
        a, count = int(k['first'][0]), int(k['count'][0])
        v = self.vertices[int(k['base'])+np.unique(self.index[a:a+count])]
        p = v['p'][v['m'] == MAT['lamp']].astype(float)*k['scale']
        return (p.max(0)+p.min(0))*.5

    def add_light(self, name, p, reach, power, colour=WHITE):
        row = np.array([*p, round(reach*M), *colour, power], '<f4')
        self.lights = np.vstack([self.lights, row])
        print(name, 'u %.3f v %.3f h %.2f' % (p[0]/S, p[2]/S, p[1]/M))

    def standard(self, kind, u, v, reach, power, colour):
        template = self.things[(self.things['mesh'] == self.names.index(kind)+self.head[3]) &
                               (self.things['far'] > 0) & (self.things['scale'] == 4096)][0].copy()
        template['p'] = [u*S, self.ground(u*S, v*S)-6, v*S]
        template['yaw'] = 61794
        self.props.append(template)
        self.add_light(kind, np.array(world_of(template, self.pane(template['mesh']))), reach, power, colour)

    def bulb(self, name, anchor, offset, reach=7.5, power=.64, colour=WHITE):
        p = anchor+M*offset
        key = tuple(offset)
        if key in self.fittings:
            row = self.fittings[key].copy()
            row['p'] = p
            self.props.append(row)
        else:
            self._mesh('lamp_'+name, p, cage(-offset), 0)
            self.fittings[key] = self.props[-1]
        self.add_light(name, p, reach, power, colour)

    def guide(self, name, side=-1, top=False):
        # The guide is fixed even when the lift is away. Keep the cage outboard of the rail.
        t = self.toys[name]
        assert t[1] == 2
        a = -np.radians(t[12])
        out = side*(X*np.cos(a)+Z*np.sin(a))
        height = 2.65 if top else 3.15
        anchor = self.point(name, top)+M*((t[11]+(.16 if name == 'st_fly' else .17))*out+height*Y)
        self.bulb(name+('_top' if top else ''), anchor, .34*out-.27*Y, 9, .95)

    def pack(self, dest):
        # No renumbering, including the stalls, the ship and lamps reserved for night shifts.
        n = len(self.lights)-len(self.old_lights)
        assert 0 < n <= 45
        old, new = map(occupancy, (self.old_lights, self.lights))
        changed = new > old
        print('LAMP', len(self.old_lights), '->', len(self.lights), 'cells gaining lights',
              int(changed.sum()), 'busiest', new[changed].max())
        if np.any(changed & (new > 21)):
            raise ValueError(('keep two guest slots', np.argwhere(changed & (new > 21))))
        self.sec[b'LAMP'] = self.lights.tobytes()
        # Group by the nearest unused GDS3 span. Include the whole fitting in culling bounds.
        chunks = np.frombuffer(self.sec[b'CHNK'], CHNK).copy()
        spans = np.frombuffer(self.sec[b'GDS3'], '<u4').reshape(-1, 2).copy()
        free = np.flatnonzero(spans[:, 1] == 0)
        groups = {}
        for row in self.props:
            p = row['p'].astype(float)
            j = free[np.linalg.norm(chunks['c'][free][:, ::2]-p[::2], axis=1).argmin()]
            groups.setdefault(j, []).append(row)
            c = chunks[j]
            c['r'] = max(c['r'], np.linalg.norm(c['c']-p)+6*M)
            c['high'] = max(c['high'], p[1]+6*M)
            c['low'] = min(c['low'], p[1]-6*M)
        self.props = []
        for j, rows in groups.items():
            spans[j] = len(self.things)+len(self.props), len(rows)
            self.props.extend(rows)
        self.sec[b'GDS3'], self.sec[b'CHNK'] = spans.tobytes(), chunks.tobytes()
        self.save(dest)


def market(k):
    cross = k.prop('cross', 198.403, 294.815)
    for i, sign in enumerate((-1, 1)):
        p = cross['p']+Y*(1400-.2*M)+sign*Z*1.73*M
        k._mesh('butter_light_'+str(i), p, lantern(), 0)
        k.add_light('butter', p, 8.5, .72, WARM)
    # The gaps between pitches, clear of the downhill gutter and the clock ladder.
    for u, v, reach in [(200.115, 293.974, 15), (195.746, 295.938, 15),
                        (197.127, 291.510, 10.4), (199.097, 301.254, 12)]:
        k.standard('lamp_old', u, v, reach, 1.42, WARM)


def evening(k):
    # The earlier crew fitted seven heads. Add the missing pieces from the clamp
    # to the fixed wood or steel. Offsets measured from the pane, in metres.
    stays = [
        ('bell', 163.807, 268.037, (.136, .285, .289)),
        ('winder', 51.839, 268.194, (.411, .355, -.181)),
        ('cradle', 324.875, 85.371, (-.242, .232, .101)),
        ('hut', 327.274, 83.455, (-.037, .30, -.308)),
        ('chain', 327.573, 98.601, (.205, -2.03, .614)),
        ('scaffold', 374.057, 359.625, (.145, .261, -.226)),
        ('stay', 465.56, 182.88, (-.18, .173, .744))]
    for name, u, v, at in stays:
        head = k.prop('work_lamp_97', u, v)
        p = head['p'].astype(float)
        clamp = (world_of(head, (0, 104, -134))-p)/M
        m = fitting()
        if name == 'chain':
            top = np.array(at)+Y*(clamp[1]-at[1])
            m.tube([at, top, clamp], .038, iron, 8)
            m.lathe([(.098, -.02), (.098, .045), (.045, .1)], 8, iron, at)
        else:
            m.tube([clamp, at], .024, iron, 8)
        k._mesh('stay_'+name, p, m, 0)
        i = near_light(k, p)
        # Let a little more light reach the winding slots and the red block.
        if name in ('winder', 'stay', 'bell', 'cradle', 'scaffold'):
            k.lights[i, 7] *= 1.21

    # At the lower crest the chain-house lamp is already behind her.
    # Bolt a second cage to the outer timber, out of the truck's swept path.
    foot = np.array([326.791*S, 13.99*M, 96.487*S])
    anchor = foot+M*np.array([-1.005, 1.02, .348])
    k.bulb('brake', anchor, np.array([-.26, 1.46, .02]), 4.05, 1.17)

    # The view from the bridge is down the road to the hoist. A small
    # back light on the verge standard, then the same glass at the lift.
    post = k.prop('lamp_double', 52.32, 232.846)
    k.bulb('bridge', post['p']+3.46*M*Y, -.6*X-.27*Y, 9, .69)
    k.guide('weir_shift')
    for u, v in [(297.263, 405.691), (303.341, 397.185)]:
        i = near_light(k, k.prop('greens_park_lamp', u, v)['p']+3.15*M*Y)
        k.lights[i, 7] *= 1.28
    k.standard('greens_park_lamp', 297, 396.7, 13, .82, (1., .8, .46))


def near_light(k, p):
    i, = np.flatnonzero((np.linalg.norm(k.lights[:, :3]-p, axis=1) < .18*M) & (k.lights[:, 7] > 0))
    return i


def road(k):
    # The tall arms have a single luminous pane on this generation of the mesh.
    # Retain the index even where a post has moved since its pool was laid.
    tree = cKDTree(k.old_lights[:, :3])
    for name in ('lamp_double', 'lamp_tall'):
        mesh = k.head[3]+k.names.index(name)
        glass_at = k.pane(mesh)
        posts = k.things[(k.things['mesh'] == mesh) & (k.things['far'] > 0)]
        centres = np.array([world_of(t, glass_at) for t in posts])
        dist, rows = tree.query(centres)
        if len(np.unique(rows)) != len(posts) or dist.max() > 1.6*M:
            raise ValueError('Check the road lights on '+name)
        delta = dist > .01*M
        k.lights[rows[delta], :3] = centres[delta]
        print(name, len(posts), 'worst offset m', dist.max()/M, 'centred', int(delta.sum()))
    # At the lawn and the gate, keep the light on the ground, omit the halo quad.
    for u, v in [(284.105, 398.108), (329.333, 383.469)]:
        i = near_light(k, k.prop('greens_park_lamp', u, v)['p']+3.15*M*Y)
        k.lights[i, 3] = np.floor(k.lights[i, 3])+.5


def dark(k):
    # Two hands she could not see at all. A light under the gas guide,
    # another on a gooseneck above the power station's switch cabinet.
    k.bulb('latch', k.point('st_latch')+M*np.array([-.059, 1.449, 1.85]),
           np.array([.08, -.27, -.38]), 6, .72, WARM)
    k.bulb('breaker', k.point('weir_breaker')+M*np.array([-.097, .35, .359]),
           np.array([.06, .81, -.34]), 5.2, .43)
    # The same call light four times, then the same light at the exit.
    for letter in 'abde':
        name = 'larch_cage_'+letter
        k.guide(name)
        k.guide(name, top=True)
    for name in ('weir_tubs', 'weir_bunker', 'st_fly'):
        k.guide(name)
        k.guide(name, top=True)
    # Inside the tip of the rocket. Look up from the slide and see the ladder.
    k.bulb('rocket', k.point('court_rocket')+M*(2.57*Y+Z), -.29*Y, 9, .78, WARM)


def main(src, dest):
    k = Lamps(src)
    if 'butter_light_0' in k.names:
        return
    market(k)
    evening(k)
    road(k)
    dark(k)
    k.pack(dest)


if __name__ == '__main__':
    main(*sys.argv[1:])
