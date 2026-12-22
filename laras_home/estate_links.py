"""Finish Westborough's western hills, bandstand, church walk and sea front.

Run on the assembled manor, after route_manor has set the final green grades.
Coordinates are sectors, heights are clicks above the street.
"""
from math import cos, sin, pi, tau, hypot
from random import Random
import struct

import numpy as np

import exterior
import riverside as rv
import route_manor as route
import shore
import trg
from street_finish import Streets
from streetscape import face, pole, rod, turned
from westborough import Borough, M, S, Y, layout


def discard(i, p, material, classic):
    """Use geometry bounds for both renderers. Leave detail and water batches alone."""
    x, z = p[:, :, 0] / S, p[:, :, 2] / S
    a, b, c, d = x.min(1), z.min(1), x.max(1), z.max(1)
    if i == 122:
        return (a >= 59) & (c <= 65) & (b >= 95) & (d <= 101)
    if i == 180:
        return ((a >= 100) & (c <= 106) & (b >= 99) & (d <= 101) &
                np.isin(material, [1008, 1135] if classic else [3041, 6102]))
    if i == 88:
        return ((a >= 141) & (c <= 143) & (b >= 92) & (d <= 106) &
                np.isin(material, [1008,1065] if classic else [3032,3041]))
    if i in (181, 183):
        out = ((a >= 147.69) & (c <= 148) & (b >= 109) & (d <= 114) &
               np.isin(material, [1011] if classic else [1190,6108]))
        if i == 181 and not classic:
            out |= (a >= 148) & (c <= 160) & (b == 95) & (d == 96)
        return out
    if i == 138:
        # The pier's south parapet is on its *outside* edge and has a
        # lantern above it. Keep the stone quay below deck height intact.
        return ((b >= 127.63) & (d <= 128.1) & (a >= 148) & (c <= 152) &
                (p[:,:,1].max(1) <= Y) & (p[:,:,1].min(1) < Y))
    if i == 104:
        return (material == 3041) & (c <= 1) & (b >= 57)
    if i == 119:
        return (material == 3041) & (c <= 13) & (b >= 58) & (d <= 80)
    if i in (120, 124):
        return (((material == 3041) & (c <= 12) & (b >= 57) & (d <= 126)) |
                ((material == 3032) & (c < 11.9) & (b >= 79) & (d <= 126)))
    raise ValueError(i)


def paved(x,z):
    # Cell ownership is shared by the stone overlay and its substrate.
    # Retexture the hidden ground too, otherwise the grass shader grows
    # blades through the paving even in a second, overlapping room.
    turn = np.rint(99+(x-121)*.46)
    return (((106 <= x) & (x < 119) & (99 <= z) & (z < 101)) |
            ((121 <= x) & (x < 148) & (z >= turn) & (z < turn+2)) |
            ((141 <= x) & (x < 143) & (87 <= z) & (z < 109)))


def trim(level, hd):
    blob = bytearray(hd['blob'])
    ni, = struct.unpack_from('<I', blob)
    ix = np.frombuffer(blob, '<u4', ni, 8)
    v = trg.read_vertices(blob)
    ids = np.array([0, *hd['ids'], 0, 0, 0, 0])
    copies = []
    nv = len(v)
    for i in (88, 104, 119, 120, 124, 122, 180, 181, 183, 138):
        r = level.rooms[i]
        origin = [r.x, 0, r.z]
        if i in (88, 122, 180, 181, 183, 138):
            q = np.array(r.quads)
            p = np.array(r.verts)[q[:, :4], :3] + origin
            remove = discard(i, p, q[:, 4], True)
            r.quads = [f for f, drop in zip(r.quads, remove) if not drop]
        mesh = hd['rooms'][i]
        records = list(exterior.PACK.iter_unpack(mesh['r44']))
        rec = records[0]
        if rec[0] or rec[8] or rec[10]:
            raise ValueError(f'expected opaque ground in room {i}')
        start, count = rec[5:7]
        t = ix[start:start+count].reshape(-1, 3)
        p = v['p'][t, :3].astype(np.int32) + origin
        remove = discard(i, p, ids[v['n'][t[:, 0], 3]], False)
        if i in (88,180,181,183):
            x,_,z = p.mean(1).T // S
            grass = ids[v['n'][t[:,0],3]] == 3041
            select = paved(x,z) & grass & ~remove
            if select.any():
                original, inv = np.unique(t[select], return_inverse=True)
                new = v[original].copy()
                new['n'][:,3] = hd['ids'].index(6101)+1
                # Preserve the old shadows, but remove the lawn's green
                # vertex tint on the newly paved walking surface.
                for key in ('l','c'):
                    light = new[key][:,:3].mean(1)[:,None]
                    new[key][:,:3] = np.clip(light*[1.08,1.02,.94],0,255).round()
                copies.append(trg.packed_vertices(new).tobytes())
                t[select] = inv.reshape(-1,3)+nv
                nv += len(new)
        keep = t[~remove].ravel()
        end = start + len(keep)
        ix[start:end] = keep
        ix[end:start+count] = 0
        records[0] = (*rec[:6], len(keep), end, 0, end, 0)
        mesh['r44'] = b''.join(exterior.PACK.pack(*rec) for rec in records)
    # Move the imported yew off the path, keeping its foliage and trunk
    # together. Only this instance occupies the planting bed.
    r = level.rooms[180]
    disk = np.frombuffer(blob, '<i2', len(v)*10, 8+ni*4).reshape(-1,10)
    for rec in exterior.PACK.iter_unpack(hd['rooms'][180]['r44']):
        if rec[0] != 8:
            continue
        verts = np.unique(ix[rec[5]:rec[5]+sum(rec[6::2])])
        x,y,z = (v['p'][verts,:3].astype(np.int32)+[r.x,0,r.z]).T
        shrub = (np.isin(ids[v['n'][verts,3]], [7509,7511]) &
                 (x > 109*S) & (x < 111*S) & (z > 98.8*S) & (z < 100.2*S))
        disk[verts[shrub],2] -= 1536
        disk[verts[shrub],1] -= 256
    struct.pack_into('<I',blob,4,nv)
    hd['blob'] = b''.join([blob,*copies])


def floor(level, b, x, z, heights, mat, lift=0):
    r = b.r
    clicks = [10-h for h in heights]
    sec = rv.sector(r, x, z)
    if sec[3] == -127:
        if sec[0]:
            raise ValueError('would fill a portal')
        sec[5] = -96
    route.set_sector_floor(level, r, x-r.x//S, z-r.z//S, *clicks)
    a, c, d, e = heights
    face(b, [(x,z+1,d+lift), (x+1,z+1,e+lift), (x+1,z,c+lift), (x,z,a+lift)], mat)


def grade(level, b, x, z):
    r = b.r
    return tuple(10-k for k in route.sector_tilt_and_corners(
        level, r, x-r.x//S, z-r.z//S))


def trees(b, tree, sites):
    for x,z,h,s in sites:
        b.extra.extend(tree.place(b.r.x, b.r.z, x*S, Y-round((h-.42)*256), z*S,
                                  s, (x*3.48+z*2.42) % tau))


def west(level, scene, tree):
    # Continuous lattice across the two west blocks. Anchor the approach
    # to room 120 itself so looking across the lane cannot cull its turf.
    def height(x,z):
        if z >= 82:
            return rv.ground_h(x,z)
        if x > 1:
            return rv.ground_h(x,82)*max(0., z-67)/15
        start = min(14, (1-x)*.8)
        t = max(0., min(1., (z-57)/25))
        return start + (rv.ground_h(x,82)-start)*t*t*(3-2*t)

    for i, a, c, lo, hi in ((120,-19,1,57,67), (120,-19,12,67,104), (124,-19,12,104,126)):
        b = scene[i]
        for x in range(a,c):
            for z in range(lo,hi):
                face(b, [(u,v,height(u,v)) for u,v in
                         ((x,z+1),(x+1,z+1),(x+1,z),(x,z))], 'field')
    # The old avenue lawn used a two-sector mesh beginning at x=1.
    for z in range(67,80):
        face(scene[120], [(12,z+1,0),(13,z+1,0),(13,z,0),(12,z,0)], 'field')
    # The free camera can leave the street's seven-sector portal behind.
    # Keep the houses visible across the open meadow, also from high above.
    from country import Country
    for i,j,side in ((120,104,'S'), (104,120,'N')):
        Country.portal(level.rooms[i], j, side, 67*S, S, 20*S, -12*S, Y+256)
    for x in range(-19,1,2):
        for z in range(49,57,2):
            q = [(u,v,min(14,(1-u)*.8)-.12*(57-v)) for u,v in
                 ((x,z+2),(x+2,z+2),(x+2,z),(x,z))]
            face(scene[120],q,'field')
    # Set back the underside from the playable street floor.
    for x in range(1,20):
        for z in range(49,67,2):
            scene[120].flat(x,z,x+1,z+2,-.4,'grass')
    rng = Random(163)
    sites = []
    for u,v,n,radius in [(-5,63,5,4),(-10,69,10,6),(-4,78,6,4),(-13,87,8,6),(1,91,7,5),
                          (-8,99,10,6),(-14,108,11,7),(-1,111,9,6),(6,118,7,4),
                          (-9,119,9,5),(8,85,5,3)]:
        for _ in range(n):
            for attempt in range(10):
                x,z = rng.gauss(u,radius*.53), rng.gauss(v,radius*.53)
                if not (-17 < x < 10 and 58 < z < 124 and (x < 0 or z >= 68)):
                    continue
                if all(hypot(x-a,z-c)>1.95 for a,c in sites):
                    sites.append((x,z))
                    trees(scene[120 if z < 104 else 124], tree,
                          [(x,z,height(x,z),rng.uniform(.96,1.94))])
                    break


    # A winding boundary fence and low hawthorn clumps break up the
    # long field, with gaps at the service lane and along the ridge.
    for lo,hi in ((70,84),(87,102),(107,120)):
        prev = None
        for z in range(lo,hi+1):
            x = 5.3+2.2*sin(z*.29)+1.15*cos(z*.48)
            b = scene[120 if z < 104 else 124]
            h = height(x,z)
            pole(b,x,z,h-.85,h+1.45,.049,'oak',6)
            if prev:
                for lift in (.45,1.22):
                    rod(b,(prev[0],z-1,prev[1]+lift),(x,z,h+lift),.036,'bark',5)
            prev = x,h
            if z % 8 < 5:
                for _ in range(4):
                    u,v = x-rng.uniform(.2,.86),z+rng.uniform(-.5,.5)
                    a = height(u,v)
                    r = rng.uniform(.28,.66)
                    turned(b,u,v,[(a-1,r*.75),(a+.57,r),(a+1.8,.17),(a+2.1,0)],
                           'hedge' if z%3 else 'bank',7)


def bandstand(level, b):
    # Replace the six ledges with three walkable rings of stone steps.
    for x in range(59,65):
        for z in range(95,101):
            h = min(x-58,65-x,z-94,101-z)
            floor(level,b,x,z,[h]*4,'cap' if h < 3 else 'court')
            for dx,dz in ((1,0),(-1,0),(0,1),(0,-1)):
                a,c = x+dx,z+dz
                if min(a-58,65-a,c-94,101-c) < h:
                    axis = x+(dx>0) if dx else z+(dz>0)
                    u = z if dx else x
                    b.side(dx,dz,axis,u,u+1,h-1,h,'brick2')
    # Octagonal ironwork, alternating gold beads and a ribbed slate canopy.
    def ring(i, radius, h):
        a = (i+.5)*pi/4
        return 62+radius*cos(a),98+radius*sin(a),h

    profile = [(2.63,10.3),(2.63,10.68),(2.29,10.94),(1.22,12.24),
               (.81,13.37),(.73,13.53),(.73,14.7),(.94,14.76),
               (.78,15.06),(.47,15.84),(.11,16.3)]
    for i in range(8):
        x,z,_ = ring(i,2.06,2)
        pole(b,x,z,2,10.56,.063,'iron',8)
        for (r,h),(s,k),mat in zip(profile,profile[1:],
                ('green','iron','roof','roof','gold','deep','green','gold','roof','green')):
            face(b,[ring(i,r,h),ring(i,s,k),ring(i+1,s,k),ring(i+1,r,h)],mat)
        face(b,[ring(i+1,2.63,10.3),ring(i+1,.01,10.3),
                ring(i,.01,10.3),ring(i,2.63,10.3)],'oak')
    b.hd_mode = True
    for i in range(8):
        x,z,_ = ring(i,2.06,2)
        turned(b,x,z,[(2,.19),(2.23,.19),(2.41,.141),(3.61,.12),(3.83,.085)],'green',8)
        for h in (2.36,3.58,8.94,9.3,10):
            pole(b,x,z,h,h+.12,.118,'gold',8)
        for (r,h),(s,k) in zip(profile[2:],profile[3:]):
            rod(b,ring(i,r,h+.04),ring(i,s,k+.04),.023,'iron',6)
        a,c = ring(i,2.06,0),ring(i+1,2.06,0)
        def along(t,h):
            return (a[0]+t*(c[0]-a[0]),a[1]+t*(c[1]-a[1]),h)
        for j in range(10):
            u,v = j/10,(j+1)/10
            rod(b,along(u,8.25+1.75*sin(pi*u)),along(v,8.25+1.75*sin(pi*v)),.033,'green',6)
            if j:
                rod(b,along(u,8.25+1.75*sin(pi*u)),along(u,10.34),.012,'iron',5)
        if i % 2 == 0:
            for h in (2.39,4.77):
                rod(b,along(0,h),along(1,h),.037,'green')
            for j in range(1,11):
                rod(b,along(j/11,2.4),along(j/11,4.77),.017,'iron',5)
        rod(b,ring(i,2.63,10.34),ring(i+1,2.63,10.34),.018,'gold')
        pole(b,x,z,9.42,10.02,.088,'bulb',8)
    turned(b,62,98,[(16.21,.13),(16.6,.18),(16.99,.035),(18.32,0)],'gold')
    turned(b,62,98,[(8.13,0),(8.43,.24),(9.2,.21),(9.39,0)],'bulb')
    pole(b,62,98,9.34,10.41,.033,'gold')
    for x,z in ((59.48,95.48),(64.52,95.48),(59.48,100.52),(64.52,100.52)):
        turned(b,x,z,[(1,.25),(1.12,.29),(1.96,.38),(2.08,.39)],'brick')
        for j in range(9):
            a = tau*j/9
            turned(b,x+.23*cos(a),z+.23*sin(a),[(2,.12),(2.52,.16),(2.9,0)],
                   'hedge' if j%2 else 'wine',6)


def path(level,b,x,z,mat='court'):
    h = grade(level,b,x,z)
    a,c,d,e = h
    face(b,[(x,z+1,d+.05),(x+1,z+1,e+.05),(x+1,z,c+.05),(x,z,a+.05)],mat)


def lantern(b,x,z,h):
    turned(b,x,z,[(h-.4,.12),(h+.42,.11),(h+.9,.057),(h+5.11,.035),
                  (h+5.28,.17)],'iron',8)
    turned(b,x,z,[(h+5.28,.132),(h+6.25,.195)],'bulb',6)
    turned(b,x,z,[(h+6.25,.236),(h+6.64,.073),(h+6.85,0)],'green',6)
    for k in range(6):
        a = k*tau/6
        rod(b,(x+.13*cos(a),z+.13*sin(a),h+5.28),
            (x+.2*cos(a),z+.2*sin(a),h+6.26),.013,'iron',5)


def church(level, scene, tree):
    b = scene[180]
    # The portal exists already. Cut a two-sector entrance directly into
    # the bank, meeting street level and the original green at the ends.
    rise = (0,2,4,6,8,10,11)
    for x,(h,k) in enumerate(zip(rise,rise[1:]),100):
        for z in (99,100):
            floor(level,b,x,z,(h,k,h,k),'court')
        for z,dz in ((99,1),(101,-1)):
            top = max(grade(level,b,x,z-dz if dz>0 else z))+.25
            q = [(x,z,h-.25),(x+1,z,k-.25),(x+1,z,top),(x,z,top)]
            face(b,q,'brick2')
            face(b,q[::-1],'brick2')
    b.hd_mode = True
    for z in (98.88,101.12):
        for x in range(100,105):
            h = max(grade(level,b,x,98 if z<100 else 101))
            b.box(x+.5,z,1,.21,h-.6,h+.35,'brick2','cap')
    for x in (100.25,105.5,110.5,115.5):
        for z in (98.6,101.4):
            lantern(b,x,z,max(grade(level,b,int(x),int(z))))
    # The west lawn has non-planar quads. Its repainted mesh is the
    # path itself, avoiding a second plane cutting through the slope.
    # A secondary walk runs from the lychgate towards the headland.
    for x in range(121,148):
        z = round(99+(x-121)*.46)
        for j in (z,z+1):
            s = scene[180 if x<130 else 181 if j<111 else 183]
            s.hd_mode = True
            path(level,s,x,j)
    # Clumps in the green, leaving the two paths, gate and graves clear.
    for i,sites in {
            180: [(100.9,96),(102,96.9),(103.8,94),(107,93),(108,96.2),
                  (111.5,96),(112.8,93.5),(115.5,97),(124,94),(125.8,96),
                  (128.7,94.5),(102.6,107.8),(106.2,108.8),(109.7,107.3)],
            181: [(131.4,95),(134,99.3),(136.6,99),(140,99),(139.7,102.1),
                  (144.2,104.8),(146.3,103),(131.3,109.5)],
            182: [(103,113.5),(101.8,116),(105,115),(107,118),(111,115),(112,113)],
            183: [(137,114.4),(143,114),(144.5,119),(141,121.5),(146.6,125.7)]
    }.items():
        s = scene[i]
        for j,(x,z) in enumerate(sites):
            if any(hypot(x-a/S,z-c/S)<1.27 for a,_,c,*_ in s.r.statics):
                continue
            h = sum(grade(level,s,int(x),int(z)))/4
            rv.plant(s,tree,x,z,h-.46,1.04+.19*(j%4),j*2.49)


def headland(scene,tree):
    import country

    # The coast room ends before the bay and its old scenery crop stopped
    # at x=160. Match the bay's actual quarter-sector samples on z=96.
    def height(x,z):
        if z == 96 and x >= 148:
            return float(shore.G(x,z))
        if z == 97:
            return 16
        return 10-country.H(x,z)

    for i,x0,x1,z0,z1 in ((181,132,148,92,97),(184,148,160,95,96),
                           (184,160,177,67,96)):
        b = scene[i]
        b.hd_mode = True
        for x in range(x0,x1):
            for z in range(z0,z1):
                if 141 <= x < 143 and z >= 92:
                    continue
                n = 4 if z == 95 and x >= 148 else 1
                for j in range(n):
                    q = []
                    for u,v in ((j,z+1),(j+1,z+1),(j+1,z),(j,z)):
                        h = (height(x+u/n,v) if v == 96 and x >= 148 else
                             height(x,v)+(height(x+1,v)-height(x,v))*u/n)
                        q.append((x+u/n,v,h))
                    low,high = min(p[2] for p in q),max(p[2] for p in q)
                    if high > -11:
                        face(b,q,'crag' if high-low>2.1 else 'sand' if high<1 else 'field')
    # Close the vertical return at the cliff foot, hidden from ground level.
    b = scene[184]
    face(b,[(148,96,height(148,96)),(148,97,16),(148,97,-12),(148,96,-12)],'crag')
    face(b,[(148,96,-12),(148,97,-12),(148,97,16),(148,96,height(148,96))],'crag')
    # The high meadow on the other side of the cove used to end at a
    # straight cliff. Carry the treeline round its rim and break up the rock.
    rng = Random(413)
    for j in range(26):
        x,z = rng.uniform(148,170),rng.uniform(68,79)
        h = height(round(x),round(z))
        trees(scene[184],tree,[(x,z,h-.4,rng.uniform(1.1,1.75))])
    for j in range(42):
        x = rng.uniform(153,171)
        z = rng.uniform(80,82.2)
        h = height(round(x),81)
        high = rng.uniform(max(3,h+1),19)
        r = rng.uniform(.44,1.51)
        shore.tower(b,x,z,h-4,high,r,r*.48,'crag','bank',7)
    # Weathered outcrops along the exposed ends of the two headlands.
    for cx,cz,n in ((171,77,17),(173.4,94.7,14),(165,80.5,12),(160,92,10)):
        for j in range(n):
            a = rng.uniform(-pi,pi)
            x = min(176.1,cx+3.55*cos(a))
            z = cz+2.4*sin(a)
            top = rng.uniform(-5,12) if cx>172 else rng.uniform(3,18)
            radius = rng.uniform(.68,1.74)
            shore.tower(b,x,z,-12,top-2,radius,radius*.78,'crag',sides=7)
            shore.tower(b,x,z,top-2,top,radius*.78,radius*.31,'stone','bank',7)
    for i,sites in ((180,[(101,81),(103,80),(104,83),(101,84),(102,86),
                          (104,87),(101,90),(103,90),(104,91)]),
                    (181,[(134,94),(136,95),(137,94),(139,96),(140,93),
                          (143,95),(146,94),(151,94),(154,94)]),
                    (184,[(160,94),(163,95),(168,95),(166,94),(171,95)])):
        trees(scene[i],tree,[(x,z,height(x,z),.94+.15*(j%4)) for j,(x,z) in enumerate(sites)])


def cove_gate(level,scene):
    # The two maps overlap on paper. Their last playable cells meet at
    # z=92. Share only the old hedge opening, never the blocked cliff.
    import green
    green.join(level,88,181,1,92,141,143,{},(-2560,-2560))
    b = scene[181]
    b.hd_mode = False
    for x in (141,142):
        for z in range(92,97):
            h = 21-(z-92)
            floor(level,b,x,z,(h,h,h-1,h-1),'court')
    b.hd_mode = True
    for x in (141,142):
        for z in range(97,109):
            path(level,b,x,z)
    for x in (141,143):
        for z in range(92,97):
            h = 21-(z-92)
            q = [(x,z,h-4),(x,z+1,h-5),(x,z+1,h+.3),(x,z,h+1.3)]
            face(b,q,'brick2')
            face(b,q[::-1],'brick2')
            rod(b,(x,z,h+1.33),(x,z+1,h+.33),.045,'cap')
        lantern(b,x,96.8,16)
    for x in (141,142):
        for z in range(87,92):
            path(level,scene[88],x,z)


def coast(level,scene):
    b = scene[184]
    b.hd_mode = False
    deck = {(x,z) for z in range(109,128) for x in range(148,151)}
    deck.update((x,z) for x in range(151,164) for z in range(110,114))
    deck.update((x,z) for x in range(161,165) for z in range(109,115))

    def slope(z):
        return grade(level,scene[181 if z<111 else 183],147,z)[::2]

    for x,z in sorted(deck):
        h,k = slope(z)
        floor(level,b,x,z,(h,h,k,k),'oak',.055)
    b.hd_mode = True
    for x,z in sorted(deck):
        h,k = slope(z)
        # Bearers and seams run across each plank. The posts go below
        # low tide so oblique views from the pier show the structure.
        for j in range(5):
            s = z+j/5
            t = h+(k-h)*j/5+.075
            face(b,[(x,s+.012,t),(x+1,s+.012,t),(x+1,s,t),(x,s,t)],'bark')
        for dx,dz in ((1,0),(-1,0),(0,1),(0,-1)):
            if (x+dx,z+dz) in deck:
                continue
            if dx<0 and x==148 and z<114 or dz>0 and z==127:
                continue
            u,v = x+(dx>0),z+(dz>0)
            a,c = u+(dx==0),v+(dz==0)
            low,high = (h,k) if dx else ((h,h) if dz<0 else (k,k))
            side = [(u,v,low),(a,c,high),(a,c,high-1.2),(u,v,low-1.2)]
            face(b,side,'bark')
            face(b,side[::-1],'bark')
            pole(b,u,v,-14,low+1.78,.074,'bark',7)
            pole(b,u,v,low+1.78,low+1.93,.087,'cap',7)
            for rail in (.81,1.67):
                rod(b,(u,v,low+rail),(a,c,high+rail),.033,'iron',6)
    # Join the narrowed deck to the end of the old quay rail.
    rod(b,(151,128,1.67),(152,128,1.67),.048,'iron')
    for x,z in ((151,116),(151,122),(151,127),(155,110),(160,114),(165,110)):
        lantern(b,x,z,slope(z)[0])
    for x in range(152,164,2):
        for z in (111,113):
            pole(b,x,z,-14,slope(z)[0],.114,'bark',8)


def churchyard(level, hd):
    """Give each exterior cell one floor. Run after the scenery import."""
    blob = bytearray(hd['blob'])
    ix = np.frombuffer(blob, '<u4', struct.unpack_from('<I', blob)[0], 8)
    verts = trg.read_vertices(blob)
    ids = np.array([0, *hd['ids'], 0, 0, 0, 0])

    def surface(i, tris):
        room = level.rooms[i]
        p = verts['p'][tris, :3].astype(np.int32) + [room.x, 0, room.z]
        return p, ids[verts['n'][tris[:, 0], 3]]

    # The green has coarse scenery behind the playable coast. Only
    # retire a backing cell when the detailed floor covers a full tile.
    cover = {}
    for i in (86, 87, 88, 89):
        rec = next(exterior.PACK.iter_unpack(hd['rooms'][i]['r44']))
        p, tex = surface(i, ix[rec[5]:rec[5]+rec[6]].reshape(-1, 3))
        p = p[np.isin(tex, (1103, 3041))]
        cells = p.mean(1).astype(int)[:, (0, 2)] // S
        area = np.abs(np.cross(p[:, 1]-p[:, 0], p[:, 2]-p[:, 0])[:, 1])
        for (x, z), a in zip(cells, area):
            if x >= 133 and z < 96 or 100 <= x < 106 and 78 <= z < 92:
                cover[x, z] = cover.get((x, z), 0) + a
    removed = {}
    for i in (86, 180, 181):
        room = hd['rooms'][i]
        records = []
        removed[i] = 0
        for j, rec in enumerate(exterior.PACK.iter_unpack(room['r44'])):
            if (i == 86 and j < 2) or (i != 86 and j != 0):
                records.append(rec)
                continue
            cursor = rec[5]
            runs = []
            for first, count in zip(rec[5::2], rec[6::2]):
                tris = ix[first:first+count].reshape(-1, 3)
                p, tex = surface(i, tris)
                if i == 86:
                    # Two open All Hallows room fragments intersected
                    # the graves. Keep the original masonry and trees.
                    x, z = p[:, :, 0], p[:, :, 2]
                    local = ((x >= 117200) & (x <= 125200) &
                             (z >= 88900) & (z <= 92500)).all(1)
                    drop = local & (((tex >= 6499) & (tex <= 6516)) |
                                    ((tex == 1201) & (p[:, :, 1] == -2304).all(1)))
                else:
                    cells = p.mean(1).astype(int)[:, (0, 2)] // S
                    covered = np.array([cover.get(tuple(c), 0) == 2*S*S for c in cells], bool)
                    drop = covered & (tex == 3041) & (np.ptp(p[:, :, 0], axis=1) == S)
                removed[i] += int(drop.sum())
                keep = tris[~drop].ravel()
                ix[cursor:cursor+len(keep)] = keep
                runs.extend((cursor, len(keep)))
                cursor += len(keep)
            if cursor != rec[5]:
                records.append((*rec[:5], *runs))
        room['n44'] = len(records)
        room['r44'] = b''.join(exterior.PACK.pack(*r) for r in records)
    hd['blob'] = bytes(blob)
    if removed[86]:
        # Stay inside the blocked grave plots and gate returns. Use the
        # church's stone palette and leave the two-cell entrance clear.
        b = Borough(level.rooms[86])
        b.layers = {n: j+1 for j, n in enumerate(hd['ids'])}
        b.finish, b.hd_mode = Streets.existing(b.layers), True
        for x in (119, 121):
            for z in (89.17, 89.83):
                b.box(x+.57, z, .81, .085, 18.98, 19.55, 'base', 'cap')
            b.box(x+.93, 89.5, .085, .57, 18.98, 19.55, 'base', 'cap')
        for x in (118.74, 121.26):
            b.box(x, 91.18, .46, .46, 19, 24, 'base')
            b.box(x, 91.18, .50, .50, 24, 24.3, 'stone')
            b.box(x, 91.18, .41, .41, 24.3, 24.55, 'cap')
        exterior.append(hd, {86: b}, np.zeros((260, 300), float))
    return removed


def bake(level,hd,tree):
    if len(level.rooms) != 200 or rv.sector(level.rooms[184],149,115)[3] != -127:
        raise ValueError('expected the unmodified 200-room manor approach')
    churchyard(level, hd)
    trim(level,hd)
    layers = {n:i+1 for i,n in enumerate(hd['ids'])}
    paint = Streets.existing(layers)
    grid = np.zeros((260,300),float)
    for p,h in layout()[1].items():
        grid[p] = h
    grid[59:65,95:101] = 3
    scene = {}
    for i in (88,120,122,124,180,181,182,183,184):
        b = scene[i] = Borough(level.rooms[i])
        b.layers,b.finish,b.hd_mode = layers,paint,i in (88,120,124)
    west(level,scene,tree)
    bandstand(level,scene[122])
    church(level,scene,tree)
    headland(scene,tree)
    cove_gate(level,scene)
    coast(level,scene)
    for i,b in scene.items():
        if not b.faces:
            continue
        b.hd_faces.extend(b.faces)
        _,pos,light,mats = b.shade(b.faces,grid)
        r = b.r
        base = len(r.verts)
        for xyz,shade in zip(pos.tolist(),light.astype(int).tolist()):
            r.verts.append((*xyz,shade))
            r.vattr.append(0)
            r.vlight2.append(shade)
        for j,mat in enumerate(mats):
            k = base+4*j
            r.quads.append((k,k+1,k+2,k+3,M[mat][3]))
        if len(r.verts) >= 3900:
            raise ValueError(f'classic room {i} vertex budget exceeded')
    return exterior.append(hd,scene,grid)
