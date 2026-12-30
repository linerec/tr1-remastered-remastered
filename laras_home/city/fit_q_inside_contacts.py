"""After fit_q_inside. Read its packs and the matching city. Write to a fresh directory.
Do not renumber existing solids or change track, climb or machinery records.
"""
import os
import shutil
from pathlib import Path
import tempfile

import numpy as np

import addcar
import rooms
import lotsof
from fit_q_inside import read, write

M = 434.
PLAT = np.dtype([('a', '3f4'), ('b', '3f4'), ('half', 'f4'), ('thick', 'f4'), ('surface', 'u4'), ('pad', '3u4')])


class Site:
    def __init__(self, house, prism, ring, plat, new):
        x, self.y, z = house['o']
        self.pos = np.array([x, z], dtype=float)
        u, v = house['along']
        self.turn = np.array([[u, v], [v, -u]], dtype=float)
        self.ring = ring
        self.prism = prism
        self.plat = plat
        self.new = new
        self.name = house['name'].decode()
        self.near = np.flatnonzero((np.abs(prism['low']-self.y) < M*29) &
                                   (np.linalg.norm(ring[prism['first']]-self.pos, axis=1) < M*75))

    def local(self, p):
        return (p-self.pos)@self.turn/M

    def city(self, p):
        return self.pos+(np.array(p)@self.turn)*M

    def corners(self, i):
        a, n = self.prism[i]['first'], self.prism[i]['count']
        return self.ring[a:a+n]

    def extra(self, points, low, high):
        self.new.append((self.city(points), self.y+low*M, self.y+high*M))

    def rect(self, x, z, u, v, low, high):
        self.extra([(x,z), (u,z), (u,v), (x,v)], low, high)


def doors(site, i, plan, data):
    def rows(key, tag):
        b, n = plan[key]
        return data[tag][b:b+n]
    windows = rows('windows', b'WIND')
    doors = windows[windows['door'] >= 0]
    if len(doors) != 1 or doors[0]['u'][0] >= .93:
        return
    w = doors[0]
    old = float(w['u'][0])/2
    mid = float(w['o'][0])+old
    # Keep the ironwork rigid on the frames where this reduces close
    # faces or joints. On the others scale the panel and stile together.
    rigid = site.name in ('oxley','library','kitchen','old_dock','toll_house',
                          'victory_video','penningtons','tollivers')
    new = .47 if rigid else .48
    growth = new-old
    # Preserve the centre, so the crowd's door and step anchors stay true.
    # Carry the jamb and its reveal with the leaf. Fade out in the adjacent
    # masonry, before the corner of the building.
    def moved(x):
        d = x-mid
        room = plan['w']/2-np.sign(d)*mid-old
        if not rigid:
            weight = np.maximum(0, 1-(np.abs(d)-old)/np.clip(room, growth+.01, .85))
            return x+np.sign(d)*growth*np.minimum(np.abs(d)/old, weight)
        # Keep each stile, bevel and handle rigid. Put the extra length
        # into the panels. Leave the far corner exactly in place.
        band = np.minimum(.08,np.maximum(0,room-growth-.04))
        weight = np.clip(1-(np.abs(d)-old-band)/np.clip(room-band,growth+.01,.72),0,1)
        return x+np.sign(d)*growth*np.minimum(np.abs(d)/(old-.14), weight)
    inds = []
    for draw in data[b'DRAW']:
        if draw['room'] == i and draw['count']:
            if draw['pad'][0]:
                raise ValueError('unexpected deep door')
            a, n = draw['first'], draw['count']
            inds.append(data[b'INDX'][a:a+n]+draw['base'])
    ids = np.unique(np.concatenate(inds))
    v = data[b'VERT']
    x, y, z = v['p'][ids].T.astype('f8')/1000
    strength = np.clip((z+.6)/.21, 0, 1)*np.clip((3.-y)/.69, 0, 1)
    v['p'][ids, 0] = np.rint(1000*(x+(moved(x)-x)*strength))
    for window in windows:
        x = float(window['o'][0])
        if abs(window['o'][2]) < .39 and window['o'][1] < 2.31:
            window['u'][0] = moved(x+window['u'][0])-moved(x)
            window['o'][0] = moved(x)
    leaf = rows('leaves', b'LEAF')[w['door']]
    leaf['pivot'][0] = moved(float(leaf['pivot'][0]))
    for use in rows('uses', b'USES'):
        if use['name'] == b'gate' and use['reach'] < -500:
            use['p'][0] = new*2
    # Only the vertical faces of the two jambs and the lintel may move.
    changed = []
    for k in site.near:
        p = site.prism[k]
        low = (p['low']-site.y)/M
        if not (-1.01<low<-.3 or 1.85<low<2.6):
            continue
        world = site.corners(k)
        q = site.local(world)
        if abs(q[:,1].min()+.35)>.01 or abs(q[:,1].max())>.01:
            continue
        ends = np.abs(np.abs(q[:,0]-mid)-old) < .055
        if not ends.any():
            continue
        q[ends,0] = mid+np.sign(q[ends,0]-mid)*new
        world[:] = site.city(q)
        changed.append(int(k))
    print(site.name, 'door', round(2*old,3), 'to', 2*new, 'rings', changed, flush=True)


def benches(site, plan, data):
    # The slats are at .419 through .477, the back is a different piece.
    # Fit the back and arm supports without making the seat a metre-high box.
    first, n = plan['copies']
    count = 0
    for c in data[b'COPY'][first:first+n]:
        if data[b'MODL'][c['model']]['name'] != b'kd_bench':
            continue
        x, y, z = c['p']
        q = c['q'].astype(float)
        a, b = 1-2*q[1]**2, 2*q[1]*q[3]
        axis = np.array([[a,-b],[b,a]])
        origin = np.array([x,z])
        def rect(x0,z0,x1,z1):
            return np.array([[x0,z0],[x1,z0],[x1,z1],[x0,z1]])@axis+origin
        for k in site.near:
            solid = site.prism[k]
            if solid['count']!=4 or abs((solid['low']-site.y)/M-y)>.01 or not 1.02 < (solid['high']-solid['low'])/M < 1.06:
                continue
            corners = site.corners(k)
            local = (site.local(corners)-origin)@axis.T
            if np.max(np.abs(local.min(0)-[-1.25,-.34]))>.016 or np.max(np.abs(local.max(0)-[1.25,.29]))>.016:
                continue
            local[:,0] = np.sign(local[:,0])*1.25
            local[:,1] = np.where(local[:,1]<0,-.255,.259)
            corners[:] = site.city(local@axis+origin)
            solid['high'] = site.y+M*(y+.477)
            for j in range(5):
                site.extra(rect(-1.25,-.185-.022*j,1.25,-.13-.022*j), y+.53+.105*j, y+.623+.105*j)
            for s in (-1,1):
                site.extra(rect(s*1.04-.046,-.32,s*1.04+.046,.244),y+.477,y+.70)
            count += 1
            break
    if count:
        print(site.name, 'benches', count, flush=True)

def columns(site, plan, data):
    # Match the turned shafts and the square feet rather than leaving a
    # constant octagon from pavement to roof. See deep_things and deep_ocean.
    first, n = plan['copies']
    posts = [c for c in data[b'COPY'][first:first+n] if data[b'MODL'][c['model']]['name']==b'kd_post']
    angles = np.arange(16)*np.pi/8
    unit = np.stack((np.sin(angles),np.cos(angles)),axis=1)
    for k in site.near:
        row = site.prism[k]
        if row['count'] != 8:
            continue
        base, top = (np.array([row['low'],row['high']])-site.y)/M
        world = site.corners(k)
        q = site.local(world)
        centre = q.mean(0)
        def ring(r, low, high):
            site.extra(centre+unit*r, base+low, base+high)
        if site.name == 'kd_ocean' and abs(top-14.15)<.005 and abs(base)<.005:
            r = .48
        elif site.name == 'kd_ocean' and abs(top-17.99)<.005 and abs(base-9.6)<.005:
            r = .92
        elif site.name == 'kd_hall' and abs(top-15.5)<.005 and abs(base)<.005:
            post = next((c for c in posts if np.linalg.norm(c['p'][::2]-centre)<.005),None)
            if post is None:
                continue
            a,b,c,d = post['q'].astype('f8')
            axis = np.array([[1-2*b*b,-2*b*d],[2*b*d,1-2*b*b]])
            def square(r, bevel):
                s = r-bevel
                return centre+np.array([[-r,-s],[-s,-r],[s,-r],[r,-s],[r,s],[s,r],[-s,r],[-r,s]])@axis
            xy = square(.57,.012)
            world[:] = site.city(xy[::-1])
            row['high'] = site.y+.18*M
            site.extra(square(.50,.06),.18,1.23)
            site.extra(square(.55,.012),1.23,1.40)
            ring(.455,1.4,1.58)
            ring(.412,1.58,1.64)
            ring(.373,1.64,1.7)
            ring(.33,1.7,5.2)
            ring(.30,5.2,10.4)
            ring(.28,10.4,14.5)
            ring(.47,14.5,15.2)
            print(site.name,'pillar',k)
            continue
        else:
            continue
        # Preserve the ring order of the original foot.
        world[:] = site.city(centre+(q-centre)*((r+.13)*1.036/((r+.07)*1.05)))
        row['high'] = site.y+(base+.22)*M
        for j in range(3):
            ring(r+.13*(2.5-j)/3,.22+.06*j,.28+.06*j)
        ring(r+.021,.4,top-base)
        print(site.name,'column',k)


def terminal(site, extra):
    # deep_ocean.build_ocean. The old deep_room guard was five metres
    # behind the windows. Preserve the opening for the liner.
    for sign in (-1,1):
        front = -22.35+sign*17
        def wall(a,b,low,high,off):
            z = front-sign*off
            site.rect(a,min(z,front+sign*.15),b,max(z,front+sign*.15),low,high)
        wall(-32,32,-.9,4.8,.020)
        for j in range(-31,32,4):
            x = j if sign<0 else -j-.18
            wall(x,x+.18,.14,4.03,.14)
        if sign<0:
            wall(-32,-4,4.8,14.1,0)
            wall(8,32,4.8,14.1,0)
        else:
            wall(-32,32,4.8,14.1,0)
        # deep_ocean.fittings and bay: pier, reveal, iron backing,
        # sill, vertical bars and horizontal rails at each storey.
        for y in (0,4.8,9.6):
            for x in range(-30,32,4):
                if sign<0 and -4<x<8 and y:
                    continue
                def face(a,b,lo,hi,offset):
                    a,b = (a,b) if sign<0 else (-b,-a)
                    wall(a,b,y+lo,y+hi,offset)
                face(x-2,x-1.79,0,4.14,.32)
                face(x-1.76,x+1.76,.63,3.02,.085)
                face(x-1.85,x+1.85,.546,.632,.27)
                for v in np.linspace(x-1.76,x+1.76,5):
                    face(v-.029,v+.029,.63,3.02,.14)
                for h in (.63,.63+2.39*.68,3.02):
                    face(x-1.76,x+1.76,h-.035,h+.035,.156)
    site.rect(19,-34.35,19.18,-10.35,9.73,15.34)
    # Treads of both grand stairs and the two fixed gallery stairs.
    # Leave the adjacent moving escalators on their continuous slopes.
    f = site.plat
    selected = np.flatnonzero((f['surface']==769) & (np.abs(f['a'][:,1]-site.y)<M*10) &
                              (np.linalg.norm(f['a'][:,::2]-site.pos,axis=1)<M*43))
    steps = 0
    for k in selected:
        row = f[k]
        a,b = (site.local(row[field][::2]) for field in ('a','b'))
        y,h = (float((row[field][1]-site.y)/M) for field in ('a','b'))
        if abs(h-y-.16)<.001 and abs(b[0]-a[0]-.32)<.001 and 5.399<a[0]<14.7 and 3.<abs(a[1]+22.35)<6:
            j = round(y/.16)
            r = 1.63+.52*(1-j/30)**7
            row['a'][1] = row['b'][1]
            # Carry the 22 mm chrome bullnose. It overlaps the preceding
            # tread and there is no slit between two independently rounded ends.
            row['a'][::2] = site.city([a[0]-.022,a[1]])
            row['b'][::2] = site.city([b[0],a[1]])
            row['half'] = r*M
            row['thick'] = .28*M
            steps += 1
        elif abs(h-y-4.8)<.001 and abs(y-4.8)<.001 and abs(b[0]-a[0]-10)<.001 and abs(row['half']/M-.86)<.001:
            for j in range(30):
                step = row.copy()
                step['a'][::2] = site.city(a+(b-a)*j/30)
                step['b'][::2] = site.city(a+(b-a)*(j+1)/30)
                step['a'][1] = step['b'][1] = site.y+(4.8+.16*(j+1))*M
                step['thick'] = .24*M
                if not j:
                    f[k] = step
                else:
                    extra.append(step)
                steps += 1
    print('Ocean Terminal fixed steps',steps)
    if steps!=120:
        raise ValueError('steps changed')


def spiral(site, extra):
    # deep_south.wedge: three equal radial bands give <1 cm of overhang
    # at either end of a wedge, including the inside curve. Keep every
    # actual tread flat and preserve the two handrails.
    f = site.plat
    ids = np.flatnonzero((np.abs(f['half']/M-1.524)<.0001) &
                         (np.abs((f['b'][:,1]-f['a'][:,1])/M-1/6)<.0002) &
                         (np.linalg.norm(f['a'][:,::2]-site.pos,axis=1)<M*40) &
                         (np.abs(f['a'][:,1]-site.y)<M*25))
    assert len(ids)==288
    # deep_south.stairs. A rectangular landing overlapped the top
    # tread by a whole rise along the centre line. Match the 15 degree
    # trapezoid, splitting the taper into 12 radial intervals.
    for k in (5515,5564,5685,5734,5855,5904):
        row = f[k].copy()
        origin = np.array([0.,-26.35])
        axis = site.local(row['a'][::2])-origin
        assert abs(np.linalg.norm(axis)-6.16)<.002 and abs(row['half']/M-1.18)<.001
        axis /= np.linalg.norm(axis)
        a = np.deg2rad(7.5)
        for i in range(12):
            lo,hi = [6.2+3.08*t/12 for t in (i,i+1)]
            band = row.copy()
            band['a'][::2] = site.city(origin+axis*(lo*np.cos(a)-.001))
            band['b'][::2] = site.city(origin+axis*(hi*np.cos(a)+.001))
            band['half'] = M*(hi*np.sin(a)+.001)
            if not i:
                f[k] = band
            else:
                extra.append(band)

    for k in ids:
        row = f[k].copy()
        a,b = (site.local(row[key][::2]) for key in ('a','b'))
        forward = (b-a)/np.linalg.norm(b-a)
        radial = np.array([-forward[1],forward[0]])
        centre = (a+b)*.5-7.7*np.cos(np.deg2rad(105/96+.11))*radial
        angle = np.deg2rad(105/96)
        for i,r in enumerate((6.7,7.7,8.7)):
            band = row.copy()
            mid = centre+radial*r*np.cos(angle)
            span = forward*((r+.5)*np.sin(angle)+.0005)
            band['a'][::2] = site.city(mid-span)
            band['b'][::2] = site.city(mid+span)
            band['b'][1] = band['a'][1]
            band['half'] = M*.501
            if i==1:
                f[k] = band
            else:
                extra.append(band)


def way(site, extra):
    # The bed and the tunnel extend beyond the platform. Keep them as they
    # are and lay the actual sleepers and running surfaces over the bed.
    lines = {
        'kd_deep': [(-27.45,1),(-7.25,1)],
        'kd_high': [(-13.1,1)],
        'kd_back': [(-9.1,1)],
        'kd_south': [(-5.85,-1),(-46.85,1)],
        'kd_sea': [(-19.7,1),(-31.7,1)],
        'kd_ocean': [(-34.05,1),(-10.65,1)],
        'kd_dock': [(-34.65,1),(-16.05,1)],
    }
    if site.name not in lines:
        return
    for z,s in lines[site.name]:
        f = site.plat
        centre = site.city([0,z])
        found = np.flatnonzero((np.abs(f['half']/M-1.688)<.002) &
                               (np.abs((f['a'][:,1]-site.y)/M+.82)<.01) &
                               (np.linalg.norm((f['a'][:,::2]+f['b'][:,::2])*.5-centre,axis=1)<.01*M))
        if len(found)!=1:
            raise ValueError((site.name,z,found))
        bed = f[found[0]]
        print(site.name,z,bed['surface'],bed['pad'],flush=True)
        assert not (bed['surface'] & 512) or bed['pad'][0]>110
        def deck(x0,x1,offset,width,top,bottom):
            r = np.zeros((),dtype=PLAT)
            for key,x in [('a',x0),('b',x1)]:
                a,b = site.city([x,z+offset*s])
                r[key] = a,site.y+M*top,b
            r['surface'] = bed['surface']
            r['pad'] = bed['pad']
            r['half'] = width*M
            r['thick'] = (top-min(bottom,-.83))*M
            extra.append(r[()])
        # deep_hall.tracks and deep_ocean.island
        if site.name in ('kd_deep','kd_ocean','kd_dock'):
            hall = site.name=='kd_deep'
            x0,w,y,d = (-31.91,.104,-.752,1.276) if hall else (-31.88,.1,-.74,1.27)
            for x in np.arange(x0,32,.58):
                deck(x-w,x+w,0,1.46,y,-.835 if hall else -.84)
            for offset in (-d,-.72,.72,d):
                deck(-32,32,offset,.064 if hall else .067,-.592 if hall else -.59,-.756 if hall else -.75)
        else:
            # deep_train.rails
            for x in np.arange(-31.71,32,.59):
                deck(x*s-.102,x*s+.102,0,1.342,-.741,-.82)
            for offset in (-.72,.72):
                deck(-32,32,offset,.079,-.716,-.744)
                deck(-32,32,offset,.046,-.594,-.716)
            deck(-32,32,-1.315,.048,-.634,-.711)
    # The straight lining at High Street and the wall behind the clock
    # in its second bore. Keep the end walls and the entrances intact.
    if site.name in ('kd_high','kd_back'):
        k,z0,z1 = (5056,-15.22,-15.) if site.name=='kd_high' else (5187,-11.22,-11.35)
        v = site.corners(k)
        q = site.local(v)
        assert abs(q[:,1].max()-z0)<.002
        q[:,1] += z1-z0
        v[:] = site.city(q)
    if site.name=='kd_sea':
        # deep_sea.bridge. The moving steps alongside remain sloped.
        r = site.plat[5962]
        assert abs(r['half']/M-1.18)<.001 and np.linalg.norm(site.local(r['a'][::2])-[-25,-24.8])<.005
        for j in range(26):
            step = r.copy()
            for tag,dx in [('a',j),('b',j+1)]:
                step[tag][::2] = site.city([-25+8.4*dx/26,-24.8])
                step[tag][1] = site.y+M*4.45*(26-j)/26
            step['thick'] = M*.43
            if not j:
                site.plat[5962] = step
            else:
                extra.append(step)


def targets(site, plan, data):
    a,n = plan['uses']
    uses = data[b'USES'][a:a+n]
    a,n = plan['copies']
    copies = data[b'COPY'][a:a+n]
    moves = {
        'kc_shed': (11,[3,0,0]),  # clear of the upright on the same deck
        'kc_wait': (26,[0,0,-2.47]),    # platform wall
        'kc_hypo': (37,[-2.66,0,-4.47]), # south end of side passage
        'kc_shaft': (47,[0,-3.3,0]),      # lower landing
    }
    if site.name in moves:
        num,delta = moves[site.name]
        pair = uses['name']==('sp_charge_'+str(num)).encode()
        assert pair.sum()==2
        centre = uses['p'][pair][0]
        moved = 0
        for c in copies:
            if data[b'MODL'][c['model']]['name'] in (b'kt_backplate',b'kt_fogbox') and np.linalg.norm(c['p']-centre)<.061:
                c['p'] += delta
                moved += 1
        assert moved
        uses['p'][pair] += delta
    if site.name=='kc_shed':
        uses['p'][uses['name']==b'sp_shells3',0] = -10.1
    if site.name=='kc_halt':
        # Hand through the open hatch from cp_token1.
        uses['reach'][(uses['name']==b'st_token1') & (uses['reach']>0)] = 1.46


def main(src,dst):
    src, dst = Path(src).resolve(),Path(dst).resolve()
    if dst==src:
        raise ValueError('separate output required')
    dst.mkdir(exist_ok=True,parents=True)
    top = (src/'rooms.trr').read_bytes()
    data = read(top,{b'VERT':rooms.VERTEX,b'INDX':'<u4',b'DRAW':rooms.DRAW,b'PLAN':rooms.PLAN,
                     b'WIND':rooms.WINDOW,b'LEAF':rooms.LEAF,b'USES':rooms.USE,b'COPY':rooms.COPY,b'MODL':rooms.MODEL})
    head,order,s = addcar.load(src/'city.trc')
    p = np.frombuffer(s[b'PRSM'],lotsof.PRISM).copy()
    r = np.frombuffer(s[b'RING'],'f4').reshape(-1,2).copy()
    f = np.frombuffer(s[b'PLAT'],PLAT).copy()
    houses = {h['name']:h for h in np.frombuffer(s[b'ROOM'],rooms.ROW)}
    new, extra = [], []
    for i,plan in enumerate(data[b'PLAN']):
        site = Site(houses[plan['name']],p,r,f,new)
        doors(site,i,plan,data)
        targets(site,plan,data)
        way(site,extra)
        if site.name=='kd_south':
            spiral(site,extra)
        if site.name=='kd_dock':
            for sign in (-1,1):
                z = -25.35+24*sign
                site.rect(-32,min(z,z+.16*sign),32,max(z,z+.16*sign),0,24)
        if site.name.startswith('kd_'):
            benches(site,plan,data)
        if site.name in ('kd_ocean','kd_hall'):
            columns(site,plan,data)
        if site.name=='kd_ocean':
            terminal(site,extra)
    parts, rings, at = [],[r],len(r)
    for xy,low,high in new:
        x,z = xy.T
        if (x*np.roll(z,-1)-z*np.roll(x,-1)).sum()<0:
            xy = xy[::-1]
        parts.append((at,len(x),low,high))
        rings.append(xy)
        at += len(x)
    ship = np.frombuffer(s[b'SHIP'],'u4')
    def insert(rows,more,keep):
        split = len(rows)-int(keep)
        return np.concatenate([rows[:split],np.array(more,dtype=rows.dtype),rows[split:]]).tobytes()
    s[b'PRSM'] = insert(p,parts,ship[1])
    s[b'RING'] = np.concatenate(rings).astype('f4').tobytes()
    s[b'PLAT'] = insert(f,extra,ship[0])
    print('added',len(parts),'prisms',len(extra),'floors')
    with tempfile.TemporaryDirectory(dir=dst) as temp:
        stage = Path(temp)
        with (stage/'rooms.trr').open('wb') as file:
            write(top,file,{k:data[k] for k in (b'VERT',b'WIND',b'LEAF',b'USES',b'COPY')})
        addcar.save(str(stage/'city.trc'),head,order,s)
        for fn in ('deep.trr','museum.mus'):
            shutil.copyfile(src/fn,stage/fn)
        for fn in ('rooms.trr','city.trc','deep.trr','museum.mus'):
            os.replace(stage/fn,dst/fn)


if __name__ == '__main__':
    import sys
    main(*sys.argv[1:])
