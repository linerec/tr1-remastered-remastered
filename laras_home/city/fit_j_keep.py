"""run.py fit_j_keep OLD NEW, after fit_j_lure. Public time and the early round."""
import math
import os
from pathlib import Path
import struct
import sys
import numpy as np
from fit_j_lure import Town, row, Kit, M, rgb, red, white, blue, ink, iron, brass, wood, X, Y, Z
from fit_j_night import kit, row as night, green, cream
from kit import strokes
from pack import MESH, VERTEX, MAT

dial = struct.Struct('<6f')
black = 'gloss', rgb(20, 23, 26)


class Keep(Town):
    def __init__(self, old):
        super().__init__(old)
        self.night = {a[0].rstrip(b'\0').decode(): a for a in night.iter_unpack(self.sec[b'NGHT'])}
        self.parts = {a[0].rstrip(b'\0').decode(): row.pack(*a) for a in row.iter_unpack(self.sec[b'LURE'])}

    def make(self, name, model, pos=None, yaw=0, day=False, tint=0xffffffff):
        assert len(name) < 16
        if day:
            original = self.parts.pop(name, None)
            if pos is None and original:
                _,_,x,y,z,yaw = row.unpack(original)
                pos = x,y,z
            self.part(name, model, pos if pos is not None else (0, 0, 0), yaw)
            self.models[-1] = ('keep_'+name, *self.models[-1][1:])
        else:
            if pos is None:
                pos = self.night[name][3:6] if name in self.night else (0, 0, 0)
            if isinstance(model, Kit):
                self._mesh('keep_'+name, pos, model, 0)
                mesh = int(self.props.pop()['mesh'])-self.head[3]
            else:
                mesh = self.names.index(model)
            self.night[name] = (name.encode(), mesh, tint, *pos, yaw)


def clocks(k):
    # In the building's own frame, centre on the dial glass, normal out.
    # Some buildings were cut across a corner of the clock tower.
    faces = {}

    def add(name, centre, radius, sides=4, angle=0, reach=450):
        for i in range(sides):
            a = math.radians(angle+i*360/sides)
            n = X*math.sin(a)+Z*math.cos(a)
            faces.setdefault(name, []).append((np.array(centre[:3])+n*centre[3], n, radius, a, reach))

    add('station.-1.0', (7.5,26.1,23,4.14), 2.2, 1, 180, 920)
    for turn in (0,90,270):
        add('station.-1.1', (7.5,26.1,-17,4.14), 2.2, 1, turn, 920)
    add('station.0.1', (-5.57,4.345,-4,.70), .59, reach=70)
    add('station.0.0', (9.2,4.14,15.3,.55), .42, reach=140)
    add('station.0.0', (-9,11.52,-6,.64), .82)
    add('cityhall.0.0', (0,34.3,3,5.04), 2.15, reach=920)
    add('market.0.0', (0,4.1,0,.78), .62)
    for side in (-1,1):
        add('market.0.'+str(side), (0,14.35,-side*9.86,0), 1.05, 1, 0 if side>0 else 180)
    add('football.0.0', (0,16.7,32.08,0), 1.05, 1, 180)
    add('brewery.0.0', (12.9,19.2,6.07,0), .9, 1)
    add('fish_market.0.0', (0,8.4,9.90,0), 1.21, 1)
    add('ocean_hall.-1.0', (.8,18.4,0,2.36), 1.5, reach=670)
    add('kiosk_clock', (0,1760/M,0,204/M), 150/M)
    add('greens_bowls_hut', (0,3.17,3.73,0), .24, 1)
    add('old_butter', (0,6.86,0,.837), .53)
    add('nod_bent_clock', (0,.1,1.35,.12), .62, 2, 90)
    add('high_clock.26', (0,-.086,.55,.088), .286, 2, 90)
    add('quay_dq_loft_0', (0,2.11,1.08,0), .164, 1, reach=-85)

    meshes = np.frombuffer(k.sec[b'MESH'], MESH).copy()
    index = np.frombuffer(k.sec[b'INDX'], '<u4').copy()
    verts = np.frombuffer(k.sec[b'VERT'], VERTEX).copy()
    rows = []
    for name, group in faces.items():
        mesh = k.names.index(name)+k.head[3]
        info = meshes[mesh]
        placed = k.things[k.things['mesh']==mesh]
        assert len(placed)
        counts = {}
        for lod, first in enumerate(info['first']):
            if first not in counts:
                t = index[first:first+info['count'][lod]].reshape(-1,3)
                ids, back = np.unique(t, return_inverse=True)
                ids += info['base']
                back = back.reshape(-1,3)
                p = verts['p'][ids].astype(float)*info['scale']/M
                cut = np.zeros(len(t), bool)
                for centre, n, r, angle, reach in group:
                    q = p-centre
                    z = q@n
                    radius = np.linalg.norm(q-z[:,None]*n, axis=1)
                    # Preserve the 12 strokes and the bezel. Include the notice
                    # and both cords on the four meeting-place faces.
                    depth = .09 if r>1 else .056
                    mask = (z>.002)&(z<depth)&(radius<r*.94)
                    hand = mask[back].all(1)&(radius[back].max(1)<r*.88)
                    if name=='quay_dq_loft_0':
                        hand = ((abs(z+.01)<.014)&(radius<.143))[back].all(1)
                    if name.startswith('high_clock'):
                        hand = (verts['uv'][ids,0][back[:,0]]==8451)&(abs(z[back].mean(1))<.04)
                    if name=='nod_bent_clock':
                        # The boater stays on its hook. Remove the first bent spoke.
                        hand |= ((z>.01)&(z<.112)&(radius<.29))[back].all(1)
                    if name=='old_butter':
                        hand &= (verts['m'][ids][back[:,0]]==MAT['soot'])
                    cut |= hand
                    if lod==0:
                        assert hand.any(), (name, centre)
                    glass = (abs(z)<.002)&(radius<=r+.003)&(verts['n'][ids]@n>118)
                    verts['m'][ids[glass]] = MAT['lamp']
                keep = t[~cut].ravel()
                index[first:first+len(keep)] = keep
                counts[first] = len(keep)
            info['count'][lod] = counts[first]
        print(name, len(group), 'dials, removed triangles', sum(
            (int(a)-int(b))//3 for a,b in zip(np.frombuffer(k.sec[b'MESH'], MESH)[mesh]['count'][:2],info['count'][:2])))
        for thing in placed:
            a = float(thing['yaw'])*math.pi/32768
            c,s = math.cos(a),math.sin(a)
            scale = float(thing['scale'])/4096
            for centre,n,r,angle,reach in group:
                x,y,z = (centre+n*(.128 if reach<0 else min(.067,.052*r+.012)))*scale
                p = thing['p']/M+[x*c+z*s,y,x*s-z*c]
                rows.append(dial.pack(*p,-angle-a,r*scale,min(reach,thing['far']/M)))
    k.sec[b'INDX'],k.sec[b'VERT'],k.sec[b'MESH'] = index.tobytes(),verts.tobytes(),meshes.tobytes()

    # Neither the works nor the painters had a timepiece. Clamp a site
    # clock to a scaffold upright and one to the hut's side fascia.
    f,a = k.site('minster.0.0',172,276)
    rows.append(dial.pack(*(f(-19.45,32.4,14.24)/M),a,.82,-310))
    a = math.radians(4)
    p = np.array(k.night['hut'][3:6])/M
    p += [-22*math.sin(a)-10.03*math.cos(a),11.56,-22*math.cos(a)+10.03*math.sin(a)]
    rows.append(dial.pack(*p,a+math.pi/2,.31,-115))
    k.order.append((b'DIAL',dial.size))
    k.sec[b'DIAL'] = b''.join(rows)
    m = Kit()
    with m.at(tilt=90):
        m.lathe([(1.05,-.29),(1.12,-.13),(1.07,-.02)],20,green)
        m.lathe([(1,-.018),(.992,.0)],20,('lamp',rgb(248,238,211)))
    for j in range(12):
        with m.at(roll=30*j):
            m.box(-.033,.76,.005,.033,.93,.018,black)
    k.make('works',m,day=True)
    for name,length,width in [('hours',.56,.114),('minutes',.866,.081)]:
        m = Kit()
        m.poly([(-width/2,-.12,0),(width/2,-.12,0),(width/2,length-.07,0),
                (0,length,0),(-width/2,length-.07,0)],black)
        k.make(name,m,day=True)
    print(len(rows),'public faces')


def repairs(k):
    m = kit()
    crust = 'gloss',rgb(238,155,65)
    with m.at(scale=(1.58,1,1)):
        m.lathe([(.077,0),(.097,.019),(.108,.085),(.077,.131),(.027,.157)],12,crust)
        m.lathe([(.001,.001),(.077,0)],12,crust,cap=False)
    for x in (-.083,0,.083):
        with m.at(x,.138-abs(x)*.17,0,turn=22,roll=-x*145):
            m.box(-.013,0,-.056,.013,.018,.056,('gloss',rgb(255,217,138)),bevel=.007)
    k.make('loaf',m)

    # A pair of left boots. Recess the lining well below the lip.
    m = kit()
    wax = 'gloss',rgb(226,153,42)
    welt = 'rubber',rgb(52,38,30)
    m.box(-.084,0,-.103,.084,.061,.016,welt,bevel=.013)
    m.box(-.083,.013,.054,.098,.053,.264,welt,bevel=.018)
    m.box(-.088,.04,-.112,.101,.075,.278,ink,bevel=.014)
    m.box(-.085,.065,-.098,.098,.172,.275,wax,bevel=.041)
    with m.at(0,.14,.099,tilt=26):
        m.box(-.082,-.04,-.088,.087,.066,.088,wax,bevel=.028)
    with m.at(scale=(1,1,1.12)):
        m.lathe([(.092,.108),(.086,.23),(.111,.486),(.119,.522),(.097,.525)],14,wax,cap=False)
        m.lathe([(.097,.525),(.08,.29),(0,.29)],14,welt,cap=False)
        m.lathe([(.114,.462),(.12,.487)],14,red,cap=False)
        m.lathe([(.119,.506),(.122,.525),(.096,.527)],14,cream,cap=False)
        m.box(-.026,.48,-.12,.026,.566,-.104,welt)
    k.make('boot',m)

    m = Kit()
    for i in range(3):
        m.tube([((.31+.049*i)*math.cos(a),0,(.31+.049*i)*math.sin(a))
                for a in np.arange(20)*math.pi/10],.024,wood,5,closed=True,cap=False)
    k.make('coil',m,day=True)
    m = Kit()
    with m.at(tilt=90):
        m.lathe([(.138,-.395),(.138,.395)],12,iron)
        for j in range(6):
            with m.at(turn=60*j):
                m.box(-.019,-.402,.062,.019,.402,.146,brass if not j else white)
    k.make('roller',m,day=True)
    # No lid on an unloaded basket. The two sling ends stay on the lip.
    m = Kit()
    m.lathe([(.5,0),(.66,.45),(.625,.47),(.48,.075),(0,.075)],16,wood,cap=False)
    for y in (.09,.24,.39,.46):
        r = .51+y*.35
        m.lathe([(r,y-.016),(r,y+.016)],16,brass,cap=False)
    for x in (-.61,.61):
        m.bars((x,.4,0),(0,1.32,0),.038,ink)
    k.make('basket',m,day=True)
    m = Kit()
    for i in range(3):
        m.box(-.28,i*.071,-.155,.28,i*.071+.073,.155,white,bevel=.026)
        m.box(-.208,i*.071+.01,-.158,-.176,i*.071+.06,.158,blue)
    k.make('towel',m,day=True)
    # Diameter steps for a span ten metres long. The engine scales all
    # axes together so long lines need fewer spans.
    for i in range(7):
        m = Kit()
        r = .005*2**i
        m.box(-r,-5,-r,r,5,r,ink)
        k.make('cord'+str(i),m,day=True)
    m = Kit()
    with m.at(scale=(1,1,1.78)):
        m.lathe([(.045,.034),(.104,.115),(.081,.179),(.033,.207)],9,blue)
    m.lathe([(.056,.15),(.075,.247),(.038,.301)],9,ink,(0,0,.101))
    m.box(-.018,.23,.155,.018,.25,.219,brass)
    m.box(-.051,.07,-.249,.051,.093,-.067,ink)
    for s in (-1,1):
        m.box(s*.101-.009,.111,-.105,s*.101+.009,.144,.05,white)
        m.bars((.036*s,.071,0),(.036*s,.01,.033),.017,red)
    p = k.things[k.find('quay_dq_loft_0',np.array([432.07*1024,11.02*M,461.32*1024]))[0]]['p']
    k.make('late',m,p+M*np.array([1.981,3.54,.884]),day=True)
    m = kit()
    m.box(1.37,3.46,.68,2.24,3.54,1.08,wood)
    m.bars((1.47,2.68,.88),(2.13,3.49,.88),.063,wood)
    k.make('sill',m,p,day=True)
    m = Kit()
    m.box(-9,-2.55,-.035,9,2.55,.035,white)
    for side in (0,180):
        with m.at(turn=side):
            m.letters('PIER',0,-1.72,.049,3.42,red,deep=.036,wide=13.6)
    m.box(7.41,-2.57,-.072,8.94,2.57,.072,blue)
    k.make('banner',m,day=True)


def pencil(m,text):
    # Write with a slight lean and an uneven baseline, in the same
    # alphabet as the papers above. Keep the ink flat against the card.
    paths,width = strokes(text,.073)
    rng = np.random.default_rng(414+len(text))
    for path in paths:
        q = path*min(1,.769/width)
        q[:,0] += .105*q[:,1]
        q[:,1] += .003*np.sin(q[:,0]*28)
        q += rng.uniform(-.0016,.0016,q.shape)
        for a,b in zip(q,q[1:]):
            d = (b-a)*rng.uniform(.0034,.0045)/max(.0001,np.linalg.norm(b-a))
            n = np.array([-d[1],d[0]])
            m.quads([[(x,y,.001) for x,y in (a-d-n,b+d-n,b+d+n,a-d+n)]],blue)


def round_parts(k):
    m = kit()
    m.lathe([(.012,0),(.048,.012),(.073,.042),(.08,.076),(.072,.113),(.046,.14),(.012,.15)],
            12,('gloss',rgb(247,115,18)))
    with m.at(0,.145,0,roll=19):
        m.box(0,0,-.014,.052,.009,.014,green,bevel=.004)
    k.make('orange',m)
    m = kit()
    with m.at(scale=(1,1,1.87)):
        m.lathe([(.051,.089),(.112,.199),(.09,.243),(.018,.285)],10,white)
    m.lathe([(.077,.192),(.087,.296),(.052,.348)],10,white,(0,0,.141))
    m.box(-.031,.248,.188,.031,.285,.335,brass,bevel=.011)
    m.box(-.061,.18,-.321,.061,.205,-.109,ink)
    for s in (-1,1):
        m.box(.081*s-.013,.14,-.195,.081*s+.013,.242,.052,('gloss',rgb(146,158,170)))
        m.box(.07*s-.009,.29,.152,.07*s+.009,.31,.177,black)
        m.bars((.04*s,.13,0),(.04*s,.01,.022),.016,brass)
        m.box(.04*s-.025,0,.011,.04*s+.025,.014,.078,brass)
    k.make('gull',m)
    m = Kit()
    m.box(-.075,-.32,-.012,.075,0,.012,red,bevel=.008)
    m.box(-.077,-.342,-.015,.154,-.235,.015,red,bevel=.012)
    m.box(-.076,-.086,-.015,.076,-.052,.015,white)
    m.box(.12,-.339,-.015,.18,-.235,.015,white,bevel=.011)
    k.make('stocking',m,day=True)
    m = Kit()
    m.box(.263,-.076,-.055,.452,.008,.055,red)
    m.box(.438,-.162,-.046,.459,-.016,.046,white)
    k.make('tie',m,day=True)
    f,yaw = k.site('station.0.0',260,420)
    post = f(-5.57,0,36)
    post[1] = k.ground(post[0],post[2])
    k.parts['postclock'] = row.pack(b'postclock',k.names.index('station.0.1'),*post,yaw)
    # The paper stand has two rows of headlines and six boards across
    # its apron. Use the gap at the middle board, facing the pavement.
    gazette = f(15,0,34.86)
    gazette[1] = k.ground(gazette[0],gazette[2])
    for count in (1,2):
        m = Kit()
        m.box(-.435,-.235,-.023,.435,.235,0,('gloss',rgb(255,234,178)),bevel=.009)
        for j,text in enumerate(('WOULD THE OWNER','OF TWO LEFT BOOTS' if count==2 else 'OF ONE LEFT BOOT','PLEASE CALL')):
            with m.at(-.01,.088-.122*j,.003,roll=1.7-j*.64):
                pencil(m,text)
        for x in (-.397,.397):
            m.box(x-.012,.169,.003,x+.012,.192,.014,red)
        k.make('pair' if count==2 else 'single',m,gazette,yaw)
    bicycle, = k.find('bicycle',np.array([246*1024,.68*M,398.514*1024]),1)
    b = k.things[bicycle]
    kinds = np.frombuffer(k.sec[b'TWOS'],'<u4').reshape(-1,53)[:,0]
    kind, = np.flatnonzero(kinds==k.names.index('bicycle'))
    # The tint on the marker carries the THNG address, resolved here by place.
    k.make('cycle','bicycle',b['p'],math.pi-float(b['yaw'])*math.pi/32768,False,bicycle)
    k.make('paint','bicycle',yaw=kind,tint=b['tint'])
    print('bike, news, clock',b['p']/[1024,M,1024],gazette/[1024,M,1024],post/[1024,M,1024])


def runoff(k):
    # Thin fingers of water follow joints in the setts. Leave little
    # islands of paving between the main stream and the last dribbles.
    m = kit()
    path = k.toy('night_runoff')
    root = np.array(k.night['sheet'][3:6])
    rng = np.random.default_rng(301)
    count = 120
    prev = None
    for i in range(count+1):
        f = i/count
        j = min(int(f*(len(path)-1)),len(path)-2)
        mid = path[j]+(path[j+1]-path[j])*(f*(len(path)-1)-j)
        width = min(1,.12+.26*i,.66+.051*(count-i))
        centre = .035*math.sin(i*.41)
        def at(dx,dz=0):
            q = mid+M*((dx+centre)*X+dz*Z)
            q[1] = k.ground(q[0],q[2])+5.5
            return (q-root)/M
        rims = []
        for side in (-1,1):
            w = (.57+.084*math.cos(.22*i+side)+rng.uniform(-.06,.065))*width
            forker = rng.uniform(.012,.251)*width
            rims.append([at(side*w),at(side*(w+forker),rng.uniform(-.051,.051))])
            if rng.random()<.25:
                x = (w+forker+.048)*side
                m.poly([at(x,.046),at(x+.038),at(x+.018,-.11),at(x-.024,-.013)],'water')
        strip = [*rims[0][::-1],at(0),*rims[1]]
        if prev:
            m.quads([[prev[j],prev[j+1],strip[j+1],strip[j]] for j in range(4)],'water',two=True)
        prev = strip
    # Follow separate ruts beyond the last crate. Each one dies out
    # on a different row of stones, leaving dry cusps between them.
    for left,right in zip(prev,prev[1:]):
        last = [left+(right-left)*t for t in (0,.35,.67,1)]
        for j,n in enumerate(rng.integers(2,14,3)):
            a,b = last[j:j+2]
            x = .5*(a[0]+b[0])-centre-(mid[0]-root[0])/M
            for i in range(1,n+1):
                x += rng.uniform(-.035,.027)
                half = (.008+.5*(last[j+1][0]-last[j][0])*(1-i/n))*rng.uniform(.63,1.12)
                c,d = at(x-half,-.088*i),at(x+half,-.088*i)
                m.quads([[a,b,d,c]],'water',two=True)
                a,b = c,d
    k.make('sheet',m)


def fit(old,new):
    k = Keep(old)
    assert b'DIAL' not in k.sec
    clocks(k)
    repairs(k)
    round_parts(k)
    runoff(k)
    k.sec[b'NGHT'] = b''.join(night.pack(*r) for r in k.night.values())
    k.sec[b'LURE'] = b''.join(k.parts.values())
    print(len(k.models),'new models,',sum(t.size//3 for _,_,t,_ in k.models),'triangles')
    dest = Path(new).resolve()
    assert dest != k.old
    tmp = dest/'keep.tmp'
    k.save(tmp)
    os.replace(tmp/'city.trc',dest/'city.trc')
    tmp.rmdir()


if __name__=='__main__':
    fit(*sys.argv[1:])
