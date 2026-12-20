"""Compile the TRG prefix (ambient cubes through index/vertex counts).

Imported light probes, draw materials, lights and global records stay in
the player's files. The plan carries addresses, draw ranges, layer IDs,
environment settings and the museum/church lighting authored by TRR.
"""
from itertools import groupby
import struct

import build_home
import home_rooms
import trg
import wallport

FILES = ('1/DATA/GYM.TRG', '2/DATA/ASSAULT.TRG', '2/DATA/WALL.TRG')


def require(ok, reason):
    if not ok:
        raise ValueError('Home lighting: '+reason)


class Table:
    def __init__(self, path, level):
        t = trg.read_trg(path, False)
        self.t = t
        self.cells = [0]
        for r in level.rooms:
            self.cells.append(self.cells[-1]+len(r.sectors))
        require(self.cells[-1] == t['nsec'], 'PHD sector count')
        self.global_at = 8+24*t['nsec']
        at = self.global_at+32+len(t['rec28'])+len(t['rec7'])
        self.offsets = []
        for r in t['rooms']:
            self.offsets.append(at)
            at += 12+len(r['r44'])+len(r['r28'])
        require(at == t['ids_at'], 'room layout')


def origins(i):
    if i < 19:
        return 0, i
    if i < 78:
        return 1, build_home.EX[i-19]
    if 106 <= i < 119:
        return 2, wallport.SET[i-106]
    if i == 200:
        return 0, 19  # sky follows all playable rooms
    return None


def cubes(plan, levels, dst):
    """Retain cut columns, rotate Wall probes, resample the forecourt in town."""
    gym, assault, _ = levels
    plan.select(0)
    plan.copy(0, 4)
    plan.add('I', dst.t['nsec'])
    sample = assault.cells[98]+3*20+10
    for i, (a, b) in enumerate(zip(dst.cells, dst.cells[1:])):
        n = b-a
        expected = dst.t['amb'][a*24:b*24]
        if origins(i):
            slot, ri = origins(i)
            src = levels[slot]
            start = src.cells[ri]
            plan.select(slot)
            at = 8+24*start
            require(n <= src.cells[ri+1]-start, 'import crosses room boundary')
            if slot == 2:
                plan.op('BII', 4, at, n)
            else:
                plan.copy(at, n*24)
        elif i in (97, 98, 99):
            require(not any(expected), 'indoor ambient')
            plan.op('BI', 5, n)
        elif i == 100:
            # Dressing room: average only populated probes in the library.
            plan.select(0)
            plan.op('BIII', 6, 8+24*gym.cells[7], gym.cells[8]-gym.cells[7], n)
        elif i == 105:
            # The tunnel's exposure falls with distance from its mouth.
            x0, x1, z0, z1 = wallport.TUN_RECT
            factors = [wallport.light_factor(x-.5, z-.5)
                       for x in range(x0, x1+2) for z in range(z0, z1+2)]
            require(len(factors) == n, 'tunnel dimensions')
            plan.select(1)
            for f, cells in groupby(factors):
                plan.op('BIId', 7, 8+24*sample, len(list(cells)), f)
        else:
            probe = assault.t['amb'][sample*24:(sample+1)*24]
            require(expected == probe*n, f'outdoor ambient in room {i}')
            plan.select(1)
            plan.op('BIId', 7, 8+24*sample, n, 1.0)


def materials(levels):
    # A layer number can be renumbered independently of the shader parameters.
    # Keep the rest of the material bound to the original 20-byte header.
    exact, variants = {}, {}
    for slot, src in enumerate(levels):
        for ri, room in enumerate(src.t['rooms']):
            for j, (key,) in enumerate(struct.iter_unpack('20s24x', room['r44'])):
                item = (slot, src.offsets[ri]+4+44*j)
                exact.setdefault(key, item)
                kind = struct.unpack_from('<i', key)[0]
                if 1 in trg.LAYER_PARAMS.get(kind, ()):
                    variants.setdefault(key[:4]+key[8:], item)
    return exact, variants


def records(plan, levels, dst):
    exact, variants = materials(levels)
    plan.add('I', len(dst.t['rooms']))
    for i, r in enumerate(dst.t['rooms']):
        plan.add('I', r['n44'])
        for key, *ranges in struct.iter_unpack('<20s6i', r['r44']):
            if key in exact:
                slot, pos = exact[key]
                plan.select(slot)
                plan.copy(pos, 20)
            elif key[:4]+key[8:] in variants:
                slot, pos = variants[key[:4]+key[8:]]
                plan.select(slot)
                plan.copy(pos, 4)
                plan.add('f', struct.unpack_from('<f', key, 4)[0])
                plan.copy(pos+8, 12)
            else:
                # TRR effects (sea, vegetation, roads) and their layer bindings.
                plan.add('i4f', *struct.unpack('<i4f', key))
            plan.add('6i', *ranges)
        if origins(i):
            slot, ri = origins(i)
            src = levels[slot]
            old = src.t['rooms'][ri]
            at = src.offsets[ri]+4+len(old['r44'])
            require(all(r[k] == old[k] for k in ('flags', 'pad', 'm')), 'room light count')
            plan.select(slot)
            plan.copy(at, 8)
            if slot == 0:
                plan.copy(at+8, len(r['r28']))
            elif r['m']:
                require(slot == 2, 'unexpected forecourt lights')
                plan.op('BIIiii', 8, at+8, r['m'], wallport.WX*1024,
                        wallport.DY, wallport.WZ*1024)
        else:
            plan.add('HHi', r['flags'], r['pad'], r['m'])
            require(not r['m'] or i in (97, 98, 99), 'unknown authored light')
            for lamp in struct.iter_unpack('<6fi', r['r28']):
                plan.add('6fi', *lamp)


def recipe(game, stock, target, source, payload):
    refs = [source(name) for name in FILES]
    levels = [Table(stock/'GYM.TRG', home_rooms.Level(stock/'GYM.PHD'))]
    for name in FILES[1:]:
        levels.append(Table(game/name, home_rooms.Level((game/name).with_suffix('.TR2'))))
    dst = Table(target/'DATA/GYM.TRG', home_rooms.Level(target/'DATA/GYM.PHD'))
    base = levels[0]
    t = dst.t
    require(len(t['rooms']) == 201 and (t['c1'], t['c2']) == (1, 0), 'layout')
    plan = home_rooms.Plan()
    cubes(plan, levels, dst)
    plan.add('6ih', *t['glob'], t['cnt1c'])  # authored sun and total light count
    plan.select(0)
    plan.copy(base.global_at+26, 26)
    plan.add('3f', *build_home.coast.FOG_RGB)
    plan.copy(base.global_at+64, 4)
    records(plan, levels, dst)
    ids = {}
    for slot, src in enumerate(levels):
        for j, tex in enumerate(src.t['ids']):
            ids.setdefault(tex, (slot, src.t['ids_at']+4+j*2))
    plan.add('HH', len(t['ids']), t['idpad'])
    for tex in t['ids']:
        if tex in ids:
            slot, at = ids[tex]
            plan.select(slot)
            plan.copy(at, 2)
        else:
            plan.add('H', tex)
    if len(t['ids']) % 2:
        plan.add('H', 0)
    plan.add('II', *struct.unpack_from('<II', t['blob']))
    size = t['blob_at']+8
    item = payload(plan.finish(size, b'LIT1'))
    return 0, size, f'lighting {refs[0]} {refs[1]} {refs[2]} {item}'
