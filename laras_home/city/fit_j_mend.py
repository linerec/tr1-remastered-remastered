"""run.py fit_j_mend OLD NEW. Match high stops, grips and the gaps in the street."""
import sys
import math
import numpy as np
import shapely as g
import bodies
import holds
import trees
from fit_climb import SOLID, FACE, ROOF, TREAD
from fit_j_eye_climber import fixed
from toykit import Toys, Kit, M, rgb, TOY

Y = np.array([0., 1., 0.])


def place(u, v, height):
    return np.array([1024*u, M*height, 1024*v])


def axes(row):
    a = math.tau*int(row['yaw'])/65536
    x = np.array([math.cos(a), 0., math.sin(a)])
    return x, np.cross(Y, x)


def rows(k, name):
    if name in k.names:
        for i in np.flatnonzero(k.things['mesh'] == k.head[3]+k.names.index(name)):
            if k.things[i]['far'] > 0:
                yield int(i), k.things[i]


class Fit:
    def __init__(self, k):
        self.k = k
        self.faces, self.solid, self.grips = [], [], []
        self.h = np.frombuffer(k.sec[b'HOLD'], holds.HOLD).copy()

    def quad(self, a, b, c, d, layer=ROOF):
        self.faces.extend([([a, b, c], layer), ([a, c, d], layer)])

    def block(self, outline, bottom, top):
        p = np.asarray(outline)[:, ::2]
        # Outward edge normals in city_walls.h require a positive area.
        if not g.is_ccw(g.LinearRing(p)):
            p = p[::-1]
        q = np.zeros((8, 2))
        q[:len(p)] = p
        self.solid.append((q, bottom, top, len(p), ROOF))

    def grip(self, a, b, kind, flags, n=(0., 0.), width=0., owner=holds.NONE):
        points = np.linspace(a, b, 1+math.ceil(np.linalg.norm(a-b)/3950))
        for j, (p, q) in enumerate(zip(points, points[1:])):
            f = flags if j == len(points)-2 or kind == holds.BEAM else flags & ~holds.TOP
            self.grips.append((p, q, n, kind, f, width, owner, 0))

    def taper(self, origin, x, z, profile, angle=0.):
        # Back each steep course with a solid core. Leave room for the
        # boot radius on the steep slate, keep the narrow mast full size.
        t = np.arange(8)*math.pi/4+angle
        ring = M*(np.outer(np.cos(t), x)-np.outer(np.sin(t), z))
        def section(a):
            dx, y, r = a
            return origin+M*(dx*x+y*Y)+r*ring
        for a, b in zip(profile, profile[1:]):
            lo, hi = section(a), section(b)
            if abs(a[2]-b[2]) > .001:
                for i in range(8):
                    self.quad(lo[i-1], lo[i], hi[i], hi[i-1])
            count = max(1, math.ceil((abs(a[2]-b[2])+abs(a[0]-b[0]))/.04))
            bands = np.linspace(lo, hi, count+1)
            for p, q in zip(bands, bands[1:]):
                core = (p+q)*.5
                if a[2] > 4 and b[1]-a[1] > 10:
                    radius = np.linalg.norm(core[0]-core.mean(0))/M
                    core -= min(.25,radius-.10)*ring
                self.block(core, p[0, 1], q[0, 1])
        top = section(profile[-1])
        for i in range(1, 7):
            self.faces.append(([top[0], top[i], top[i+1]], ROOF))

    def towers(self):
        for _, t in rows(self.k, 'minster.0.0'):
            x, z = axes(t)
            base = t['p']+M*(-32.6*x-9.3*z)
            rim = [base+4.7*M*(a*x+b*z) for a,b in [(-1,-1),(-1,1),(1,1),(1,-1)]]
            self.block(rim, base[1]+19*M, base[1]+39*M)
            self.quad(*(p+39*M*Y for p in rim))
            self.taper(base, x, z, [(0,38.8,4.35), (0,39.6,4.35), (0,39.8,4.176),
                                    (0,76,.16), (0,76.1,.42), (0,76.4,.42), (0,76.7,.10)], math.pi/8)
            for half,lo,hi in [(.05,76.6,79.2),(.7,78.,78.12)]:
                cross = [base+M*(a*half*x+b*.05*z) for a,b in [(-1,-1),(-1,1),(1,1),(1,-1)]]
                self.block(cross,base[1]+lo*M,base[1]+hi*M)
                self.quad(*(p+hi*M*Y for p in cross))
            print('west spire', base/[1024,M,1024], 'cap', base[1]/M+76.7)
        for i, t in rows(self.k, 'crown_tern.0.0'):
            x, z = axes(t)
            base = t['p'].astype(float)
            self.taper(base, x, z, [(18.5,0,.50), (19.5,44,.12)])
            self.taper(base, x, z, [(19.5,44,.4), (19.5,44.8,.4), (19.5,45,.025)])
            # On the leaning mast the boot two metres below the hand
            # meets a thicker section about six centimetres farther in.
            self.grip(base+17.92*M*x, base+M*(19.28*x+43.95*Y),
                      holds.PIPE, holds.SOUND|holds.HANDS, -x[::2], owner=holds.PROP+i)
            print('mast height', base[1]/M+45)
        for _, t in rows(self.k, 'powerstation.0.0'):
            x,z = axes(t)
            for dx, height in ((-13,86), (0,92), (13,86)):
                top = t['p']+M*(x*dx-2.5*z+height*Y)
                a = np.arange(28)*math.tau/28
                ring = M*(np.outer(np.cos(a), x)-np.outer(np.sin(a), z))
                outer, inner = top+2.4*ring, top+1.85*ring
                for i in range(28):
                    self.quad(outer[i-1], outer[i], inner[i], inner[i-1])

    def fence(self):
        for _, t in rows(self.k, 'nod_wire_fence'):
            # Two gates and the worn crossing. Keep the scraper by its post.
            x, z = axes(t)
            o = t['p'].astype(float)
            art = Kit()
            def at(u):
                p = o+u*M*x
                p[1] = self.k.ground(p[0], p[2])
                return p
            for run in [(-8.6, -6.3, -4.), (-1.8,), (3.4, 5.2, 7.8, 10.4)]:
                for u in run:
                    h = (at(u)-o)[1]/M
                    art.box(u-.05, h-.26, -.05, u+.05, h+1.10, .05,
                            ('bark', rgb(200,190,176)), 'd')
                    p = at(u)
                    corners = [p+.05*M*(a*x+b*z) for a,b in [(-1,-1),(-1,1),(1,1),(1,-1)]]
                    self.block(corners,p[1]-.06*M,p[1]+1.10*M)
                for a,b in zip(run, run[1:]):
                    p,q = at(a),at(b)
                    for height in (.35,.68,1.):
                        art.line([(u, height+(at(u)-o)[1]/M, .055) for u in (a,b)], .008, 'steel')
                    # Narrow pieces follow the fall of the lawn.
                    ends = np.linspace(p,q,1+max(1, math.ceil(abs(p[1]-q[1])/(.07*M))))
                    for l,r in zip(ends,ends[1:]):
                        edge = z*.05*M
                        corners = [l-edge,l+edge,r+edge,r-edge]
                        self.block(corners,min(l[1],r[1])-.04*M,(l[1]+r[1])/2+M)
            self.k._mesh('mend_wire', o, art, 1)
            t['mesh'] = self.k.props.pop()['mesh']
            print('wire gaps at both gates and crossing',o[::2]/1024)

    def finish(self):
        s = self.k.sec
        s[b'CLMB'] += np.array(self.solid,SOLID).tobytes()
        s[b'STEP'] += np.array(self.faces,FACE).tobytes()
        s[b'HOLD'] = self.h.tobytes()
        old = np.frombuffer(s[b'WGRP'],holds.HOLD)
        grips = np.concatenate([old,np.array(self.grips,holds.HOLD)])
        cell = ((grips['a']+grips['b'])[:,::2]/8192).astype(int) @ [1,128]
        order = np.argsort(cell,kind='stable')
        s[b'WGRP'] = grips[order].tobytes()
        s[b'WGCL'] = np.searchsorted(cell[order],np.arange(16385)).astype('<u4').tobytes()
        print('added solids',len(self.solid),'faces',len(self.faces),'wall grips',len(self.grips))


    def forks(self):
        name = 'greens_lime_tree'
        if name not in self.k.names:
            return
        # Follow the lowest scaffold limbs. Keep the tips flexible.
        limbs = [trees.thin(p,r,16.) for p,r in trees.chains(trees.grow(name),15)[1:]
                 if p[0,1] < 2200 and np.linalg.norm(p[0,::2]) < 80
                 and np.linalg.norm(p[-1,::2]) > 400]
        if not limbs:
            return
        s = self.k.sec
        body = np.frombuffer(s[b'BODY'],bodies.BODY).copy()
        parts = np.frombuffer(s[b'PART'],bodies.PART).copy()
        stem = body[self.k.names.index(name)]
        height = min(p[0,1]+r[0] for p,r in limbs)
        assert stem['parts'] == 1
        for shape in (stem,parts[stem['first']]):
            shape['mid'][1] = shape['half'][1] = height/2
        s[b'BODY'],s[b'PART'] = body.tobytes(),parts.tobytes()
        count = 0
        for i,t in rows(self.k,name):
            x,z = axes(t)
            o = t['p'].astype(float)
            sc = int(t['scale'])/4096
            start = len(self.grips)
            for p,r in limbs:
                branch = o+sc*(p@np.stack([x,Y,z])+np.outer(r,Y))
                for a,b,radius in zip(branch,branch[1:],r):
                    d = np.cross(Y,b-a)
                    if np.linalg.norm(d) < 25:
                        continue
                    width = sc*max(70,2*radius)
                    d *= .5*width/np.linalg.norm(d)
                    self.grip(a,b,holds.BEAM,holds.TOP,width=width,owner=holds.PROP+i)
                    self.quad(a-d,b-d,b+d,a+d)
                    if np.linalg.norm((b-a)[::2]) > .38*M and np.linalg.norm(a-o) > 4*M:
                        self.grip(a,b,holds.BAR,holds.HANDS,width=width,owner=holds.PROP+i)
            # FILL gave one tree four provisional holds. Keep the slots and
            # their cells, replacing the diagonal guesses by real fork wood.
            near = np.linalg.norm(self.h['a']-o-3.15*sc*M*Y,axis=1) < .25*sc*M
            for row in np.flatnonzero(near):
                r = self.h[row]
                cell = (r['a']+r['b'])[[0,2]]//8192
                for j in range(start,len(self.grips)):
                    a,b,_,kind,*_ = self.grips[j]
                    if kind == r['kind'] and np.all((a+b)[::2]//8192 == cell):
                        self.h[row] = self.grips.pop(j)
                        break
            count += 1
        print('limes',count,'branches each',len(limbs),'fork',round(height/M,2))

    def corners(self):
        k = self.k
        town = holds.Town(k.head,k.sec)
        pairs = moved = 0
        small = [p['p'] for _,p in rows(k,'yard97_pallet_0')]
        for i,t in rows(k,'greens_pallet_stack'):
            x,z = axes(t)
            o = t['p'].astype(float)
            if not any(np.linalg.norm(p+1.57*M*x-o) < .09*M for p in small):
                continue
            pairs += 1
            p = o+.4*M*x
            rect = g.Polygon([(p+M*(.62*a*x+.52*b*z))[::2]
                              for a,b in [(-1,-1),(-1,1),(1,1),(1,-1)]])
            if len(town.obstacles(rect,p[1]+20,p[1]+1.2*M,20,owner=holds.PROP+i)):
                continue
            dh = k.ground(*p[::2])-k.ground(*o[::2])
            if abs(dh) > .04*M:
                continue
            t['p'] = p+dh*Y
            moved += 1
        print('paired stacks',pairs,'opened',moved)
        for _,t in rows(k,'yard97_swing_0'):
            x,z = axes(t)
            if any(np.linalg.norm(t['p']+2.82*M*x-p['p']) < .8*M
                   for _,p in rows(k,'yard97_greenhouse_0')):
                # Aim the long aisle at the garden path. At the small scale
                # there is only .46 m between seat and upright.
                t['yaw'] -= round(13.6*65536/360)
                t['scale'] = round(4096*1.16)
                x,z = axes(t)
                t['p'] -= M*(.06*x+.08*z)
                print('swing clear of glass',t['p'][::2]/1024)
        for _,t in rows(k,'high_notice.122'):
            if np.linalg.norm(t['p'][::2]/1024-[207.24,260.14]) < .1:
                t['yaw'] = 0
                t['p'][2] += .49*1024
                t['p'][1] = k.ground(*t['p'][::2])
                print('notice parallel to approach',t['p'][::2]/1024,'ground',k.ground(*t['p'][::2])/M)
        for _,t in rows(k,'lamp_double'):
            if np.linalg.norm(t['p'][::2]/1024-[48.479,185.887]) < .04:
                t['p'][0] += .34*M
                t['p'][1] = k.ground(*t['p'][::2])
                print('gate lamp',t['p']/[1024,M,1024])
        self.pitch(town)

    def pitch(self,town):
        # Shift the whole flower stand along its row, including the daytime
        # spring, price tickets and stock. The canopy is drawn from the frame.
        k = self.k
        for i,t in rows(k,'stall'):
            if np.linalg.norm(t['p'][::2]/1024-[201.376,287.933]) > .03:
                continue
            o = t['p'].astype(float)
            x,z = axes(t)
            d = 1.40*M*x
            d[1] = k.ground(*(o+d)[::2])-k.ground(*o[::2])
            group = [i]
            for j in np.flatnonzero(np.linalg.norm(k.things['p']-o,axis=1)<2.52*M):
                name = k.names[int(k.things[j]['mesh'])-k.head[3]]
                if name.startswith(('print2_','goods3_')):
                    group.append(j)
            rect = g.Polygon([(o+d+M*(a*1.52*x+b*.99*z))[::2]
                              for a,b in [(-1,-1),(-1,1),(1,1),(1,-1)]])
            ids = town.obstacles(rect,o[1]+50,o[1]+2.4*M,15,owner=holds.PROP+i)
            if any(owner-holds.PROP not in group for owner in town.owner[ids].astype(int)):
                print('stall blocked',town.owner[ids])
                continue
            k.things['p'][group] += d
            pts = np.frombuffer(k.sec[b'TPTS'],'<f4').reshape(-1,4).copy()
            for key,j in k.rows.items():
                if not key.startswith('old_pitch_'):
                    continue
                first,n = TOY.unpack_from(k.sec[b'TOYS'],j*TOY.size)[3:5]
                panel = pts[first:first+n,:3]
                if np.linalg.norm((panel.mean(0)-o)[::2]) < .4*M:
                    panel += d
                    print('flowers',key,len(group),'rise',d[1]/M)
            k.sec[b'TPTS'] = pts.tobytes()

    def plank(self):
        # From the end of the wagon to the timber quay, inside the wire.
        a,b = place(22.97,264.39,1.40),place(22.72,262.37,.574)
        d = np.cross(Y,b-a)
        d /= np.linalg.norm(d)
        with fixed(self.k,'mend_gangboard',a) as mesh:
            for u in (-.36,-.12,.12,.36):
                q = u*d-.04*Y
                mesh.bars(q,q+(b-a)/M,.233,'boards',.08,caps=True)
            for u in (.16,.84):
                q = u*(b-a)/M-.11*Y
                mesh.bars(q-.46*d,q+.46*d,.15,'boards',.07,caps=True)
        edge = .48*M*d
        self.quad(a-edge,a+edge,b+edge,b-edge,TREAD)

        # The last diagonal behind the pier signs ends in a narrow rim.
        # A maintenance tread over the brace gives both boots a place.
        a = place(330.678,84.992,10.658)
        x = np.array([math.cos(math.radians(4)),0,-math.sin(math.radians(4))])
        z = np.cross(Y,x)
        with fixed(self.k,'mend_sign_step',a) as mesh:
            for offset in (-.66,-.40,-.14):
                q = x*offset-.04*Y
                mesh.bars(q-.64*z,q+.64*z,.25,'boards',.08,caps=True)
            for side in (-.48,.48):
                q = side*z
                mesh.bars(q-.08*Y-.74*x,q-.08*Y+.03*x,.06,'steel',.08,caps=True)
                mesh.bars(q-.10*Y-.70*x,q-.65*Y+.03*x,.055,'steel',caps=True)
        rim = [a+M*(u*x+v*z) for u,v in [(-.79,-.64),(-.79,.64),(.02,.64),(.02,-.64)]]
        self.quad(*rim,TREAD)
        self.block(rim,a[1]-.08*M,a[1])

    def banisters(self):
        # A flared steel shoe at the drop. Follow the existing elbow and
        # narrow back down to the slide over its first metre.
        k = self.k
        toys = bytearray(k.sec[b'TOYS'])
        pts = np.frombuffer(k.sec[b'TPTS'],'<f4').reshape(-1,4)
        for key in ('st_banister0','st_banister1'):
            if key not in k.rows:
                continue
            j = k.rows[key]
            row = list(TOY.unpack_from(toys,j*TOY.size))
            first,n = row[3:5]
            if n != 4:
                continue
            path = pts[first:first+n].copy()
            a,b = path[-2:,:3].astype(float)
            slope = (b-a)/np.linalg.norm(b-a)
            with fixed(k,'mend_shoe_'+key,a) as mesh:
                mesh.bars(-.07*Y,1.04*slope-.07*Y,.55,'steel',.075,caps=True)
                mesh.bars(1.04*slope-.08*Y,1.24*slope-.08*Y,.36,'steel',.065,caps=True)
            path[-2,3] = .275*M
            row[3:5] = len(pts),n+2
            wide = np.array([[*(a+M*slope*u),w*M] for u,w in ((1.,.275),(1.24,.17))],'<f4')
            pts = np.vstack((pts,path[:-1],wide,path[-1:]))
            TOY.pack_into(toys,j*TOY.size,*row)
            print('slide shoe',key,a/[1024,M,1024])
        k.sec[b'TOYS'],k.sec[b'TPTS'] = bytes(toys),pts.tobytes()


def fit(old,new):
    k = Toys(old,checks='off')
    m = Fit(k)
    m.towers()
    m.fence()
    m.forks()
    m.corners()
    m.plank()
    m.banisters()
    m.finish()
    k.save(new)


if __name__ == '__main__':
    fit(*sys.argv[1:])
