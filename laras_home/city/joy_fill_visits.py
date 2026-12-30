"""The visitors' pitches. Local dimensions in metres, city positions y up."""
import math
import numpy as np
import shapely as g

import holds
from kit import Kit, M, rgb
from mesh import MAT
from pack import MESH
from toykit import TOY, SOUND, WET
from joy_fill_stock import jobs, iron, zinc, blue, green, red, wood, linen

B = 1024.
Y = np.array([0.,1.,0.])


def p(u,h,v):
    return np.array([u*B,h*M,v*B])


def plane(angle):
    a = math.radians(angle)
    return np.array([math.cos(a),0,math.sin(a)]), np.array([math.sin(a),0,-math.cos(a)])


def art():
    m = Kit()
    m.R[2,2] = -1
    return m


def roller():
    m = Kit()
    with m.at(0,.325,0,roll=90):
        m.lathe([(.29,-.48),(.325,-.47),(.325,.47),(.29,.48)],24,iron)
        m.lathe([(.078,-.57),(.078,.57)],12,'rust')
        for s in (-1,1):
            m.lathe([(.282,.47*s-.018),(.282,.47*s+.018)],16,green)
    for x in (-.52,.52):
        m.tube([(x,.325,0),(x,.79,-.13),(.34*x,1.07,-.18)],.028,green,8)
        m.box(x-.044,.28,-.05,x+.044,.37,.05,iron)
    m.tube([(-.39,1.07,-.18),(.39,1.07,-.18)],.031,wood,10)
    return m,.65,'steel'


def cart():
    m = Kit()
    for z in (-.32,.32):
        with m.at(-.16,.265,z,tilt=90):
            m.lathe([(.23,-.053),(.266,-.045),(.266,.045),(.23,.053)],16,'rubber')
            m.lathe([(.21,-.057),(.21,.057)],16,green)
            m.lathe([(.061,-.072),(.061,.072)],10,zinc)
        m.bars((-.82,.39,z),(.72,.39,z),.065,green,caps=True)
        m.bars((.58,.4,z),(1.42,.03,z),.062,wood,caps=True)
        m.bars((1.22,.12,z),(1.43,.025,z),.068,iron,caps=True)
    for i in range(8):
        x = -.82+.182*i
        m.box(x,.425,-.353,x+.176,.472,.353,wood)
    for z in (-.28,.28):
        m.box(-.77,.473,z-.016,.5,.83,z+.016,green)
    for x in (-.77,.44):
        m.box(x,.473,-.28,x+.04,.83,.28,wood)
    for z in (-.18,0,.18):
        m.box(-.77,.83,z-.086,.49,.87,z+.086,wood)
    for x in (-.62,.29):
        m.box(x,.466,-.302,x+.045,.876,.302,iron)
    return m,.87,'wood'


def chairs(opened=False):
    m = Kit()
    if opened:
        for z in (-.285,.285):
            m.bars([-.5,0,z],[.49,.6,z],.036,wood,caps=True)
            m.bars([.42,.01,z],[-.51,1.03,z],.038,wood,caps=True)
            m.bars([-.46,.02,z],[-.23,.72,z],.032,wood,caps=True)
            m.tube([[-.035,.29,z-.03],[-.035,.29,z+.03]],.022,zinc)
        for x,y in [(-.49,1),(.47,.58),(-.43,.04)]:
            m.bars([x,y,-.32],[x,y,.32],.038,wood,caps=True)
        for j in range(7):
            z = -.252+.072*j
            m.line([[-.49,1,z],[-.10,.43,z],[.12,.38,z],[.47,.58,z]],.073,
                   blue if j%2 else linen,.012,up=(0,1,0))
        return m,.5,'wood'
    for i in range(8):
        with m.at(.016*(i%3),i*.095,0,turn=(i%3-1)*2):
            for z in (-.274,.274):
                m.box(-.75,0,z-.025,.75,.095,z+.025,wood,bevel=.007)
            for x in (-.68,.68):
                m.box(x-.027,.024,-.29,x+.027,.073,.29,wood)
            for j in range(7):
                m.box(-.68,.04,-.245+.07*j,.68,.082,-.176+.07*j,
                      linen if j%2 else (red,blue,green)[i%3])
    return m,.76,'wood'


def pail():
    m = Kit()
    m.lathe([(.132,0),(.156,.30),(.163,.32),(.149,.324),(.143,.30),(.12,.035)],16,zinc,cap=False)
    m.lathe([(.14,.243),(.14,.25)],16,blue)
    m.line([[-.16,.3,0],[-.09,.1,.13],[.09,.1,.13],[.16,.3,0]],.01,iron)
    m.box(-.12,.307,-.16,.04,.332,.13,linen)
    m.box(-.12,.19,-.161,.04,.332,-.152,linen)
    return m,.32,'steel'


def streets(s):
    k = s.k
    s.art.update(roller=roller(), cart=cart(), folded=chairs(), chair=chairs(True), pail=pail())
    jobs.update(grass=('roller','yard97_wheelbarrow_0',.52), chairs=('chair','folded',.36),
                porter=('yard97_handcart_1','cart',.22), cleaner=('horse','pail',.28),
                truck=('yard97_handcart_0','yard97_pallet_1',.2))
    for job,u,v,angle in [('grass',42.07,114.99,95), ('chairs',324.18,81.66,89),
                          ('cleaner',245.89,356.53,171), ('porter',316.88,126.33,79.68),
                          ('truck',270.66,179.17,-74.2)]:
        if s.place(np.array([u,v])*B,angle,job,17 if job=='porter' else 10,True):
            continue
        if job=='porter':
            # There are three full-width loading doors. Continue round the
            # jamb if the walk opposite the first one has no free kerb.
            if s.place(np.array([318.3362,135.4435])*B,angle,job,6,True):
                continue
        print('no slot',job)
    # Short stack at the downhill end of the red stall. Sloping flags under
    # a level box, the bottom board is partly bedded in the paving.
    q = np.array([192.88,287.33])*B
    d,n = plane(-20.6)
    poly = g.Polygon([q+(i*.46*d+j*.40*n)[::2]*M for i,j in [(-1,-1),(-1,1),(1,1),(1,-1)]])
    if not len(s.walk.query(poly,predicate='dwithin',distance=.8*M)):
        s.piece('yard97_crates_0',q,4.802*M,-20.6)
        s.pads.append(poly)
    # The train side gets a second load in reach from the parcels already here.
    cart_pos = p(263.57,6.62,418.06)
    s.put('joy_st_cart',cart_pos,4)
    x,_ = plane(4)
    s.wall((cart_pos-x*1.13*M)[::2],(cart_pos+x*1.13*M)[::2],.54,6.94*M,7.51*M,'wood')
    # Draw up this single curtain. The second pair of timber doors behind
    # it stays closed. The lower metal edge is a real handhold.
    i = k.find('obj2_shutter_2',p(271.484,.122,180.001),.7)[0]
    r = k.things[i]
    x,n = plane(int(r['yaw'])*360/65536)
    o = r['p'].astype(float)
    r['far'] = 0
    m = Kit()
    for sign in (-1,1):
        m.box(sign*1.68-.052,0,-.04,sign*1.68+.052,3.53,.16,iron)
    for j in range(17):
        y = 1.8+.10*j
        m.box(-1.66,y,.05,1.66,y+.10,.122,('metal',rgb(125,136,133)),bevel=.009)
    m.box(-1.68,1.75,.08,1.68,1.84,.21,green)
    m.box(-1.75,3.38,-.04,1.75,3.57,.20,iron)
    m.line([[-.15,1.79,.19],[-.15,1.70,.24],[.15,1.70,.24],[.15,1.79,.19]],.024,zinc)
    o += .09*M*n
    s.put('curtain',o,285.8,m)
    a = o+M*(1.81*Y+.21*n)
    s.hold(a-x*1.6*M,a+x*1.6*M,holds.LEDGE,0,n[::2],holds.HANDS|holds.SOUND)


def office(s):
    k = s.k
    # The steel cage is one prop with two thin, back-to-back infills between
    # its ribs. Open the two south-east bays, keeping the ribs and cross bars.
    rows = k.find('crown_tern.0.0',p(392,115.7,382),2)
    if len(rows)!=1:
        raise ValueError('missing office crown')
    mesh = np.frombuffer(k.sec[b'MESH'],MESH).copy()
    row = mesh[k.things[rows[0]]['mesh']]
    ix = s.ix.copy()
    counts = {}
    for j in range(3):
        a,n = int(row['first'][j]),int(row['count'][j])
        if (a,n) not in counts:
            tri = s.ix[a:a+n].reshape(-1,3)
            v = s.v[tri+row['base']]
            pos = v['p'].mean(1)*row['scale']/M
            cut = (v['m'][:,0]==MAT['soot']) & (abs(pos[:,0])<2.35) & (pos[:,2]>0)
            left = tri[~cut].ravel()
            ix[a:a+len(left)] = left
            counts[a,n] = len(left)
            print('crown panels',j,int(cut.sum()))
        row['count'][j] = counts[a,n]
    k.sec[b'INDX'],k.sec[b'MESH'] = ix.tobytes(),mesh.tobytes()
    # Between the two ladders, the sling waits at the middle landing.
    x,z = plane(32)
    o = p(394.1,57.4,378.409)+M*(1.73*x+1.05*z)
    top = o+59.1*M*Y
    k.lift([(*o,0),(*top,17.8)],length=.61,width=1.03,yaw=-32,rail=.76,
           dwell=4,style='cradle',name='fill_wash',flags=SOUND)
    m = Kit()
    for u in (-1.03,1.03):
        m.box(u-.09,1.90,-3.25,u+.09,2.09,.32,blue)
        m.box(u-.08,-1.36,-2.43,u+.08,2,-2.27,iron)
        m.bars((u,1.9,-.14),(u,.06,-2.39),.105,zinc)
        m.box(u-.19,-1.37,-2.59,u+.19,-1.23,-2.14,iron)
        c = top+M*(u*x-2.35*z)
        s.wall((c-.08*M*x)[::2],(c+.08*M*x)[::2],.08,c[1]-1.36*M,c[1]+2*M,'steel')
        m.tube([(u,1.96,0),(u,-59.1,0)],.02,'steel')
    s.put('davit',top,32,m)


def rails(s):
    k = s.k
    # The second turn of the hawser rests on deck, with its strands built
    # up to one boot height at the foot of the existing inclined beam.
    o = p(331.169,-4.05,223.166)
    m = art()
    rope = ('boards',rgb(136,110,74))
    for h in (.055,.156):
        for r in (.175,.27,.365):
            m.tube([(r*math.cos(a),h,r*math.sin(a)) for a in np.linspace(0,math.tau,15)[:-1]],
                   .052,rope,7,closed=True)
    m.tube([(0,.16,0),(-.04,.30,.1),(-.10,.37,.32)],.064,rope,7)
    s.put('wrap',o,art=m)
    s.wall(o[::2]-[130,0],o[::2]+[130,0],.31,o[1],o[1]+.198*M,'wood')
    s.hold(o+[105,81,-140],o+[0,151,0],holds.BEAM,.29)
    # Move the end tub, including its crust and reset position, along
    # the level rails. Leave the loading plate and the start of the belt.
    toys = bytearray(k.sec[b'TOYS'])
    points = np.frombuffer(k.sec[b'TPTS'],'<f4').reshape(-1,4).copy()
    for key in ('dq_crust0','dq_tub0'):
        row = TOY.unpack_from(toys,TOY.size*k.rows[key])
        first,n,prop,count = row[3:7]
        points[first:first+n,0] -= .38*M
        if count:
            k.things['p'][prop:prop+count,0] -= .38*M
    # Bridge rail to banister. Start on the existing straight, turn over
    # the steel junction shoe, then join the whole original slide.
    for key in ('st_banister0','st_banister1'):
        i = k.rows[key]
        row = list(TOY.unpack_from(toys,TOY.size*i))
        first,n = row[3:5]
        old = points[first:first+n]
        a = old[0,:3].astype(float)
        east,south = plane(4)
        top = a+(.1*east+.20*Y)*M
        back = top-south*1.12*M
        pre = np.array([[*back,.19*M],[*top,.19*M]],'<f4')
        row[3:5] = len(points),n+2
        points = np.vstack((points,pre,old))
        TOY.pack_into(toys,i*TOY.size,*row)
        m = art()
        m.bars([0,0,0],(a-top)/M,.12,red,caps=True)
        m.bars([0,0,0],(back-top)/M,.115,red,caps=True)
        s.put('elbow',top,art=m)
    k.sec[b'TOYS'],k.sec[b'TPTS'] = bytes(toys),points.tobytes()
    # Split only the high steps on the inside of the dipper. Keep the
    # mesh pitch and its handrail intact. Error is half a half-tread.
    w = s.town.wall.copy()
    ids = np.where((abs(w['a'][:,0]/B-326.82)<.19)&(w['a'][:,1]/B>94.4)&
                   (w['a'][:,1]/B<98.12)&(abs(w['half']-.9*M)<1)&(w['high']>11*M))[0]
    ids = ids[np.argsort(w['a'][ids,1])]
    for i,j in zip(ids,ids[1:]):
        if np.linalg.norm(w['a'][j]-w['b'][i])>12:
            continue
        a,b = w['a'][i].copy(),w['b'][i].copy()
        mid = (a+b)/2
        h = w['high'][i]
        delta = (w['high'][j]-h)*.25
        w['high'][i] -= delta
        w['low'][i] -= delta
        w['b'][i] = mid+(b-a)*.006
        s.wall(mid-(b-a)*.006,b,.9,h+delta-.154*M,h+delta,'wood')
    print('short treads',len(ids)-1)
    k.sec[b'WALL'] = w.tobytes()
    # A boot plate meets the last rung. Two diagonal knees anchor it
    # into the masonry, with the toe right outside the coping.
    o = p(325.447,6.86,87.718)
    x,z = plane(266)
    m = Kit()
    m.box(-.56,-.075,-.27,.56,0,.39,zinc)
    for i in (-.45,.45):
        m.bars((i,-.51,-.22),(i,-.07,.335),.056,iron,caps=True)
    s.put('boot',o,266,m)
    c = o+.06*M*z
    s.wall((c-.56*M*x)[::2],(c+.56*M*x)[::2],.33,o[1]-.075*M,o[1],'steel')
    a = o+.39*M*z
    s.hold(a-.56*M*x,a+.56*M*x,holds.LEDGE,.66,z[::2])
    # The narrow outer handrail already drawn alongside the signs.
    s.hold(p(329.216,11.014,84.575),p(329.249,11.356,85.044),holds.BEAM,.15)


def works(s):
    # The ash handrail follows the fall outside the overhanging deck.
    o = p(21.267,15.744,278.8)
    m = Kit()
    for side in (-.76,.76):
        m.line([(side,3,-1.45),(side,3,.19),(side,.54,.52),(side,.32,1.12)],.059,red)
        m.bars((side,2.12,-1.37),(side,3,-1.37),.061,zinc)
        m.bars((side,-.1,.56),(side,.54,.56),.062,zinc)
    s.put('ash_return',o,9,m)
    x,z = plane(9)
    # Upper edge to the actual chute just past the end of the ceiling.
    s.k.chute([o+M*(2.12*Y-.5*z),o+M*(2.09*Y+.22*z),o+M*(.4*z+.75*Y),
               o+M*(.9*z-.18*Y)],.61,name='fill_drop',use=[],end=3.2,flags=WET)
    # Rise from the jetty to the wagon lip on the inside of the last
    # mooring post. The outside is already occupied by the quay rail.
    from fit_climb import FACE
    o = p(21.267,.574,278.8)+M*(-3.86*x+33.39*z)
    m = Kit()
    for v in (-.27,.27):
        m.bars((0,-.11,v),(2.20,.72,v),.09,iron,.11,caps=True)
    for j in range(10):
        m.bars((j*.22,j*.083-.04,0),(j*.22+.215,j*.083+.041,0),
               .68,wood,.078,caps=True)
    for v in (-.27,.27):
        m.bars((1.69,0,v),(1.69,.53,v),.094,green,caps=True)
    s.put('landing',o,9,m)
    end = o+M*(2.2*x+.83*Y)
    edge = .34*M*z
    faces = [([o-edge,o+edge,end+edge],MAT['wood']),([o-edge,end+edge,end-edge],MAT['wood'])]
    s.k.sec[b'STEP'] += np.array(faces,FACE).tobytes()
    # A suspended seat half way along the stand. Two braced standards
    # stand beside the high walk, clear of its running surface.
    o = p(44.321,18.68,183)
    m = art()
    for j in (-1,1):
        m.box(-1.11,-.60,j*1.38-.07,-.97,5.18,j*1.38+.07,green)
        m.bars([-.97,3.70,j*1.38],[.28,5.11,j*1.38],.09,zinc)
        m.bars([-1.04,5.11,j*1.38],[.52,5.11,j*1.38],.14,green,caps=True)
        m.box(-1.22,-.53,j*1.38-.22,-.91,-.43,j*1.38+.22,iron)
        c = o+M*np.array([-1.04,0,j*1.38])
        s.wall(c[::2]-[31,0],c[::2]+[31,0],.07,o[1]-.6*M,o[1]+5.18*M,'steel')
    m.bars([.12,5.10,-1.42],[.12,5.10,1.42],.14,green,caps=True)
    s.put('gantry',o,art=m)
    pivot = o+M*np.array([.12,5.1,0])
    s.hold(pivot-[0,0,1.4*M],pivot+[0,0,1.4*M],holds.BAR,.14,flags=holds.HANDS)
    s.k.swing(pivot,pivot-3.22*M*Y,kind=1,angle=68,name='fill_sling',style='rope')
    # The reported feet are west of the tree. Follow the actual first
    # fork, scaled and turned with the lime instead of the church wall.
    k = s.k
    i = k.find('greens_lime_tree',p(174.996,0,263.995),10)[0]
    r = k.things[i]
    x,z = plane(int(r['yaw'])*360/65536)
    sc = int(r['scale'])/4096*M
    for j in (0,2):
        a = j*math.tau/5+.3
        d = math.cos(a)*x+math.sin(a)*z
        c = r['p']+sc*(3.1*Y)
        s.hold(c+sc*.13*d,c+sc*(1.4*d+2.1*Y),holds.BAR,.18,flags=holds.HANDS)
        s.hold(c+sc*(.12*d+.11*Y),c+sc*(.48*d+.68*Y),holds.BEAM,.25)


def fit_visits(street):
    streets(street)
    rails(street)
    works(street)
    office(street)
