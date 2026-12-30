"""run.py fit_x_bloom IN OUT. Last town step, after fit_x_litter and fit_m_look."""
from collections import Counter
from math import atan2, cos, sin, tau
from pathlib import Path
from random import Random
import sys

import numpy as np
from scipy.spatial import cKDTree

import addcar
import bodies
import bloom_models
import bloom_paint
from bloom_sites import Sites
from kit import M
from pack import CHNK, THING, MESH, VERTEX

WHEN = 0x2000
SEASON = dict(daff=(58,117), crocus=(34,96), seeds=(287,56), arch=(142,268), arch_may=(110,141),
              box=(127,273), basket=(128,274), shop=(128,274), pot=(123,277), holly=(320,54),
              bush=(139,266), bed=(123,264), early=(60,122), late=(265,319), winter=(320,59),
              sea=(119,281), sea_winter=(312,63), bare=(310,87), vine=(109,263), red=(264,315),
              wisteria=(113,151), magnolia=(73,112))


def date_bits(days):
    first, last = days
    return 0x80000000 | first | last << 9


def avenue(x, z):
    # Follow the curves round Castle Mound, then the two long Victorian approaches.
    if 151 < x < 243 and 320 < z < 346 and (x>165 or z>323):
        return 'The Walls'
    if 242 < x < 262 and 258 < z < 404:
        return 'Station Parade'
    if 190 < x < 214 and 6 < z < 225:
        return 'Kingsway'
    return ''


def planting(head, sec, ids, th):
    ground = Sites(head, sec, th)
    names = {i:n for n, i in ids.items()}
    rnd = Random(1997)
    places, counts = [], Counter()

    def put(name, p, yaw, scale=4096, seed=0, tint=0xffffffff, reach=58):
        flags = 0
        if name in SEASON:
            flags, seed = WHEN, date_bits(SEASON[name])
            name = 'bloom_'+name
        places.append((tuple(p), yaw, scale, ids[name], flags, tint, seed, reach*M))
        counts[name] += 1

    roads = Counter()
    terraces = []
    petals, trees, verges = [], [], []
    for row in th:
        name = names[row['mesh']]
        p, yaw, scale = row['p'], row['yaw'], row['scale']
        x, z = p[::2]/1024.
        if not (1 < x < 511 and 1 < z < 511) or (x>440 and 150<z<300):
            continue
        if name in ('tree_a','tree_b','tree_c','tree_d','tree_e','tree_f',
                    'greens_young_tree','greens_lime_tree','greens_willow_tree'):
            sp = int(ground.mesh[row['mesh']]['flags']) >> 20 & 15
            street = avenue(x, z)
            if street:
                roads[street] += 1
                sp = 5
                petals.append(p[::2])
            elif sp in (1, 4) and rnd.random()<.34:
                sp = 9  # copper beech
            row['tint'] = (int(row['tint']) & 0xffffff) | (0xd0+sp)<<24
            trees.append(p[::2].astype(float))
        elif name=='greens_verge_post' or name=='greens_daisy_tuft':
            verges.append(p[::2].astype(float))
        elif name=='hedge' and row['flags']==0:
            row['flags'], row['seed'] = WHEN, date_bits((88,309))
            put('bare', p, yaw, scale)
        elif name=='greens_rose_arch':
            for k in ('arch','arch_may'):
                put(k, p, yaw, scale)
        elif name.startswith('greens_council_bed'):
            for k in ('early','bed','late','winter'):
                put(k, p, yaw, scale)
        elif name.startswith('prom_bed'):
            for k in ('sea','sea_winter'):
                put(k, p, yaw, scale)
        elif name=='planter':
            put('pot', p, yaw, scale)
            put('holly', p, yaw, scale)
        elif name.startswith('yard97_roses_'):
            put('bush', p, yaw, scale)
            if rnd.random()<.16:
                put('magnolia', p, yaw, scale)
        elif name.startswith('yard97_flowerbox_'):
            put('box', p, yaw, scale)
            if 107<x<190 and 405<z<447 and all(np.linalg.norm(p-q)>5*M for q in terraces):
                terraces.append(p)
                put('wisteria', p+[0, 1.52*M, 0], yaw)
        elif name in ('yard97_basket_0','yard97_basket_1','shops2_hanging_basket'):
            put('shop' if name.startswith('shops') else 'basket', p, yaw, scale)
    rings = th['mesh']==ids['tree_litter_green']
    if petals:
        near = cKDTree(petals).query(th['p'][:, ::2])[0]
        th['mesh'][rings & (near<15)] = ids['tree_litter_blossom']

    # Existing cherry model carries the fixed trunk body. Leave a clear route
    # between either row and the column, the fountain and the station doors.
    tree = ids['tree_e']
    assert np.frombuffer(sec[b'BODY'], bodies.BODY)[tree-head[3]]['kind']==bodies.FIXED
    basins = th[th['mesh']==ids['fountain']]['p'][:, ::2]
    square = []
    for x0, z0 in [(255,341), (260,341), (254,345), (260,346), (272,336), (278,337), (272,342), (277,342)]:
        for dx in (0, .5, -.5, 1, -1, 1.5, -1.5, 2, -2):
            for dz in (0, .5, -.5, 1, -1, 1.5, -1.5, 2, -2):
                q = np.array([x0+dx, z0+dz])*1024
                if np.any(np.linalg.norm(basins-q, axis=1)<2300+2.1*M):
                    continue
                if not ground.clear(q, .81*M, 1, .92*M) or ground.objects.query(q)[0]<3.1*M:
                    continue
                if any(np.linalg.norm(q/1024-s)<2.6 for s in square):
                    continue
                y = ground.floor(q, False)
                if y is None:
                    continue
                p = (q[0], y, q[1])
                put('tree_e', p, rnd.randrange(65536), rnd.randrange(3850, 4530),
                    rnd.getrandbits(30), 0xd5dbead7, 160)
                put('tree_pit_grate', p, 63000, reach=35)
                put('tree_litter_blossom', p, rnd.randrange(65536), 4920, reach=44)
                square.append(q/1024)
                break
            else:
                continue
            break
    print('Cherry streets', roads, 'Exchange Square', np.round(square, 1).tolist())

    for base, y, along, normal, width, height, labels in ground.walls:
        if not (4 < base[0]/1024 < 423 and 4 < base[1]/1024 < 508):
            continue
        house = 'house_door' in labels and len(labels)>=3
        if not house and (len(labels)*width < 11*M or rnd.random()>.36):
            continue
        if house and rnd.random()>.26:
            continue
        # Stay over a window or a solid bay, never root a climber in an entrance.
        i = len(labels)//2
        if any('door' in n or n in ('arcade','garage','service','bay') for n in labels[i-1:i+2]):
            continue
        if not house and ('blank' not in labels[i] or not labels[i-1]):
            continue
        q = base+along*(i+.5)*width
        yaw = round(atan2(along[1], along[0])*65536/tau)%65536
        if house:
            if all(np.linalg.norm(q-a[::2])>5*M for a in terraces):
                put('wisteria', (q[0], y+height*.69, q[1]), yaw)
        else:
            for k in ('vine','red'):
                put(k, (q[0], y+.05*M, q[1]), yaw, 5400)

    # Short irregular ribbons on grass. Check each individual clump against
    # the actual ground triangles, door sweeps, crossings and footways.
    for anchor in trees+verges:
        if min(anchor)<2*1024 or max(anchor)>510*1024:
            continue
        x, z = anchor/1024.
        if x>435 and 147<z<303:
            continue
        if not np.any(ground.surf[int(x*4)-7:int(x*4)+8, int(z*4)-7:int(z*4)+8]==3):
            continue
        a = rnd.random()*tau
        for i in range(16):
            b = a+i*.265
            q = anchor+np.array([cos(b), sin(b)])*rnd.uniform(1.54, 3.76)*M
            if not ground.clear(q, .61*M, 3, .81*M):
                continue
            if ground.objects.query(q)[0]<.7*M:
                continue
            y = ground.floor(q, True)
            if y is None:
                continue
            p = (q[0], y, q[1])
            yaw = rnd.randrange(65536)
            put('crocus' if i%5==0 else 'daff', p, yaw, rnd.randrange(3550, 4250), reach=47)
            if i%4==0:
                put('seeds', p, yaw, reach=36)
    print('New planting', len(places), dict(counts), flush=True)
    return np.array(places, THING)


def pack(head, order, sec, ids, th, new):
    # Preserve every original instance number (including loose and moving props).
    chunks = np.frombuffer(sec[b'CHNK'], CHNK).copy()
    spans = np.zeros((len(chunks), 2), '<u4')
    x, z = (new['p'][:, ::2]//(head[2]*1024)).astype(int).T
    cells = x*(head[1]//head[2])+z
    spans[:, 1] = np.bincount(cells, minlength=len(chunks))
    spans[:, 0] = len(th)+np.cumsum(spans[:, 1])-spans[:, 1]
    sec[b'BLOM'] = spans.tobytes()
    order.append((b'BLOM', 8))
    sec[b'THNG'] = th.tobytes()+new[np.argsort(cells, kind='stable')].tobytes()

    # Retain the pottery, brackets, soil and stone. Take out the permanent
    # flower sprays which would otherwise stay in bloom through December.
    me = np.frombuffer(sec[b'MESH'], MESH).copy()
    v = np.frombuffer(sec[b'VERT'], VERTEX).copy()
    original = np.frombuffer(sec[b'INDX'], '<u4')
    index = original.copy()
    for name, i in ids.items():
        if name.startswith(('yard97_flowerbox_', 'yard97_roses_', 'greens_council_bed')) or name in (
                'greens_rose_arch', 'planter', 'yard97_basket_0', 'yard97_basket_1'):
            m = me[i]
            for lod in range(3):
                f = int(m['first'][lod])
                t = original[f:f+int(m['count'][lod])].reshape(-1, 3)
                keep = ~np.isin(v['m'][t[:, 0]+m['base']], [38,51,84,85,86,87])
                if keep.any() and not keep.all():
                    index[f:f+3*sum(keep)] = t[keep].ravel()
                    m['count'][lod] = 3*sum(keep)
    # The original flowers keep their picture in the top left quarter.
    old = v['m']==51
    uv = v['uv'][old].astype(float)/65535*16-8
    v['uv'][old] = np.rint((8+uv*(508/1024)+[2/1024,514/1024])*65535/16).astype('<u2')
    vertices, indices = [v.tobytes()], [index.tobytes()]
    nv, ni = len(v), len(index)
    rows = np.zeros(len(SEASON), MESH)
    for name, m in zip(SEASON, rows):
        m['flags'], m['scale'], m['base'], m['near'] = 6<<24, .125, nv, (17*M, 58*M, 0)
        levels = []
        for lod in (0, 1):
            corners, idx = bloom_models.model(name, lod==0)
            used, back = np.unique(idx, return_inverse=True)
            corners = corners[used]
            levels.append(corners)
            m['first'][lod], m['count'][lod] = ni, len(idx)
            vertices.append(corners.tobytes())
            indices.append((back.ravel()+nv-int(m['base'])).astype('<u4').tobytes())
            nv, ni = nv+len(corners), ni+len(idx)
        for k in ('first','count'):
            m[k][2] = m[k][1]
        p = np.concatenate(levels)['p'].astype(float)*.125
        m['c'], m['r'] = (p.min(0)+p.max(0))/2, np.linalg.norm(np.ptp(p, axis=0))/2
    cut = head[4]
    head[4] += len(rows)
    chunks['mesh'] += len(rows)
    sec[b'CHNK'] = chunks.tobytes()
    sec[b'MESH'] = np.concatenate([me[:cut], rows, me[cut:]]).tobytes()
    sec[b'PNAM'] += b''.join(('bloom_'+n+'\0').encode() for n in SEASON)
    sec[b'BODY'] += bytes(len(rows)*bodies.BODY.itemsize)
    sec[b'VERT'], sec[b'INDX'] = b''.join(vertices), b''.join(indices)
    assert head[4]<65536 and len(order)<=120 and len(sec[b'BODY'])==(head[4]-head[3])*48


def fit(src, dst):
    dst.mkdir(parents=True, exist_ok=True)
    head, order, sec = addcar.load(src/'city.trc')
    if b'BLOM' in sec:
        raise ValueError('fit_x_bloom is already in this town')
    names = sec[b'PNAM'].decode().rstrip('\0').split('\0')
    ids = {n:i for i, n in enumerate(names, head[3])}
    assert len(names)+head[3]==head[4]
    ids.update({'bloom_'+n:head[4]+i for i, n in enumerate(SEASON)})
    th = np.frombuffer(sec[b'THNG'], THING).copy()
    new = planting(head, sec, ids, th)
    pack(head, order, sec, ids, th, new)
    assert sec[b'MATS'].decode().split('\0')[51]=='flowers'
    layer = int(np.frombuffer(sec[b'MTAB'], '<f4').reshape(-1, 8)[51, 0])
    bloom_paint.flowers(src, dst, layer)
    addcar.save(str(dst/'city.trc'), head, order, sec)


if __name__ == '__main__':
    fit(*map(Path, sys.argv[1:]))
