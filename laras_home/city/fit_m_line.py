"""run.py fit_m_line OLD NEW. Apply to GRID after fit_m_land."""
import math
import sys
from pathlib import Path
import numpy as np

import cable_kit as kit
import hill_halls as halls
import hill_line as h
import holds
import rope_line as festival
from fit_cable_line import Line, PLAT, check
from fit_cable_ride import CABLE, DISC, HOLD, ROOF_DISC
from fit_climb import FACE
from toykit import LIFT, TOY, TPT
from kit import Kit
from hill_line import M, B


class Works(Line):
    def __init__(self, old):
        super().__init__(old)
        if b'ZIPW' in self.sec or self.head[1]!=1024:
            raise ValueError('need a fresh GRID town')
        self.land = h.Land(self.sec)
        self.loop = h.Loop(self.land)
        self.plats, self.grips, self.lamps, self.faces = [], [], [], []

    def contacts(self, k, o, d, tower=False):
        r = festival.right(d)
        frame = np.array([r, d])

        def world(v):
            return (np.asarray(v)@np.array([[r[0], 0, r[1]], [0, 1, 0], [d[0], 0, d[1]]])+o)*M

        for a, b, half, lo, hi, mat in k.walls:
            self.collision.append(((o[::2]+a@frame)*M, (o[::2]+b@frame)*M, half*M, (o[1]+lo)*M, (o[1]+hi)*M, mat))
        for a, b, half, thick in k.plats:
            self.plats.append((world(a), world(b), half*M, thick*M, 1, (0, 0, 0)))
        for a, b, kind, x, y in k.holds:
            width, normal = (x, y) if tower else (y, x)
            self.grips.append((world(a), world(b), normal@frame, kind, holds.TOP|holds.SOUND, width*M, holds.NONE, 0))
        if tower:
            self.lamps.extend((*world(p), rad*M, *colour) for p, rad, *colour in k.lights)
        else:
            self.lamps.extend((*world(p), 10*M, 1., .73, .39, 1.6) for p in k.lights)
            self.faces.extend((world(v), 2) for v in k.faces)

    def add_line(self):
        for row in self.loop.towers:
            o = np.array([row['u']*B, row['rope'], row['v']*B])
            ground = float(self.land.ground(o[::2]))
            print('post', row['number'], row['u'], row['v'], ground, o[1])
            levels = [kit.pylon(row, i, ground) for i in range(3)]
            check(row, o, levels[0], self.loop.path)
            self.contacts(levels[0], o, h.D, True)
            j = self.model('hill_post_%02d'%row['number'], [k.k for k in levels], (70, 270, 1550))
            self.place(j, o, math.atan2(-h.D[0], h.D[1]))
        for i, span in enumerate(self.loop.spans()):
            kits, anchors = zip(*(kit.rope(span, lod) for lod in range(3)))
            self.place(self.model('hill_rope_%02d'%i, kits, (80, 280, 1550)), anchors[0])
            for a, b in zip(span[0], span[0][1:]):
                a, b = (a+kit.WIRE*kit.Y)*M, (b+kit.WIRE*kit.Y)*M
                w = kit.WIRE*M
                self.plats.append((a, b, w, 2*w, 1, (0, 0, 0)))
                self.grips.append((a, b, (0, 0), holds.BEAM, 17, 2*w, holds.NONE, 0))
        for name, maker, flags, p, d in (
                ('garden', halls.station, False, h.O, np.array([0., 1.])),
                ('summit', halls.station, True, h.O+h.D*h.LENGTH, np.array([0., 1.])),
                ('launch', halls.trestle, True, h.A, h.F),
                ('lawn', halls.trestle, False, h.A+h.F*h.RUN, h.F)):
            levels = [maker(self.land, flags, i) for i in range(3)]
            o = np.array([p[0], levels[0].floor, p[1]])
            self.contacts(levels[0], o, d)
            self.place(self.model('hill_'+name, levels, (62, 225, 1550)), o, math.atan2(-d[0], d[1]))
        self.props.sort(key=lambda q:-q['p'][2])

    def add_zip(self):
        self.order.append((b'ZIPW', 40))
        self.sec[b'ZIPW'] = h.WIRE.tobytes()
        self.model('hill_cart', [halls.trolley(i) for i in range(3)], (32, 120, 820))
        for name, half in [('hill_strand', 3.), ('hill_tail', 1.)]:
            levels = []
            for n, r in [(10, .008), (6, .022), (4, .054)]:
                k = Kit()
                k.tube([(0, 0, -half), (0, 0, half)], r, 'steel', n, cap=False)
                levels.append(k)
            self.model(name, levels, (58, 185, 1300))
        # Separate thin haulback, free of the main line and the rider.
        _, _, _, _, n, high, low, dip, runout, rise = h.WIRE.astype(float)
        a = n-runout
        slope = (high-low-4*dip+rise*runout*.5)/(a+runout*.5)
        for i, (start, end) in enumerate(zip(np.linspace(0, n, 11), np.linspace(0, n, 11)[1:])):
            s = np.linspace(start, end, 53)
            y = np.where(s<a, high-s*slope-4*dip*(s/a)*(2-s/a), low-rise*(n-s)+.5*(slope+rise)*(n-s)**2/runout)
            p = h.A+s[:, None]*h.F+.74*festival.right(h.F)
            q = np.column_stack([p[:, 0], y+.38, p[:, 1]])
            o = q.mean(0)
            kits = []
            for rings, r in [(6, .005), (4, .013), (3, .03)]:
                k = Kit()
                k.R[2, 2] = -1
                k.tube(q-o, r, 'steel', rings, cap=False)
                kits.append(k)
            self.place(self.model('hill_return_%d'%i, kits, (58, 185, 1000)), o)

    def finish(self):
        if self.closed:
            return
        self.add_zip()
        self.add_line()
        super().finish()
        sec = self.sec
        floors = np.frombuffer(sec[b'PLAT'], PLAT)
        cut = len(floors)-int(np.frombuffer(sec[b'SHIP'], '<u4')[0])
        sec[b'PLAT'] = np.concatenate([floors[:cut], np.array(self.plats, PLAT), floors[cut:]]).tobytes()
        grips = np.concatenate([np.frombuffer(sec[b'HOLD'], holds.HOLD), np.array(self.grips, holds.HOLD)])
        x, z = ((grips['a']+grips['b'])[:, ::2]/8192).astype(int).T
        cells = 256*z+x
        sort = np.argsort(cells, kind='stable')
        sec[b'HOLD'] = grips[sort].tobytes()
        sec[b'HCEL'] = np.searchsorted(cells[sort], np.arange(257*257)).astype('<u4').tobytes()
        sec[b'LAMP'] += np.array(self.lamps, '<f4').tobytes()
        sec[b'STEP'] += np.array(self.faces, FACE).tobytes()
        first = len(sec[b'TPTS'])//TPT.size
        sec[b'TPTS'] += self.loop.table.tobytes()
        base = max(int(r[-2]) for r in TOY.iter_unpack(sec[b'TOYS']) if r[2]&CABLE)+1
        for i in range(self.loop.count):
            for name, drop, disc in [('floor', festival.FLOOR, DISC), ('roof', festival.ROOF, ROOF_DISC)]:
                values = [HOLD, HOLD, 999, 0, 1, 0, i*self.loop.lap/self.loop.count, drop, base+i, disc]
                sec[b'TOYS'] += TOY.pack(f'hill_{name}_{i}'.encode(), LIFT, CABLE, first, len(self.loop.table),
                                         -1, 0, -1, 0, 24, *values)
        print('PLAT WALL STEP HOLD LAMP', *map(len, [self.plats, self.collision, self.faces, self.grips, self.lamps]))


if __name__=='__main__':
    Works(Path(sys.argv[1])).save(Path(sys.argv[2]))
