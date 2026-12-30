"""Before the washing comes in."""
import struct
from joy_estate import Site, X, Y, Z, M, Kit, red, green, cream, blue, concrete, rgb, np, tk, h, horizontal


def point_block(k,letter,u,v,floors):
    f = Site(k,'larch_'+letter+'.0.0',u,v)
    f.roof = roof = 6.3+floors*2.75
    # Original shared boxes were cut for 58 and 64 m irrespective of the number of storeys.
    prisms = np.frombuffer(k.sec[b'PRSM'],h.PRISM)
    ring = np.frombuffer(k.sec[b'RING'],'<2f4')
    for x,w,d,top in [(0,12.2,7.7,roof),(19,3.8,4.2,roof+8.1)]:
        centre = f(x,top,0)[[0,2]]
        for i in np.flatnonzero((prisms['count']==4)&(prisms['high']>40*M)):
            j = prisms['first'][i]
            if np.linalg.norm(ring[j:j+4].mean(0)-centre)<25 and prisms[i]['high']>f.p[1]+top*M:
                k.sec[b'CEAV'] += struct.pack('<If',i,f.p[1]+top*M)
        k.wall(f(x-w,top,0),f(x+w,top,0),d,.61,'stone')
        for sign in (-1,1):
            k.hold(f(x-w,top,d*sign),f(x+w,top,d*sign),h.LEDGE,sign*f.z,5)
    k.wall(f(-6,roof+2.7,0),f(4,roof+2.7,0),3.4,2.7,'stone')
    for floor in range(2,floors+1,3):
        y = 5.32+(floor-1)*2.75
        k.wall(f(12,y,0),f(16.4,y,0),1.1,.32,'stone')
        for j in (-1,1):
            a,b = f(12,y+1.08,1.1*j),f(16.4,y+1.08,1.1*j)
            k.wall(a,b,.08,1.08,'stone')
            k.hold(a,b,h.BEAM,width=.16)
    f.ladder(7.8,-7.88,5.52,roof,(0,-1))
    f.ladder(15.17,0,roof-1.3,roof+8.1,(-1,0))
    f.walk(11.8,16.4,roof,0,2.1,concrete)
    f.hoist('larch_cage_'+letter,-13.55,0,f.level(-13.55,0)+.17,roof,1.13,0)
    f.show('block_'+letter)
    return f


def walkway(k,a,b,key):
    d = (b-a)/M
    side = np.cross(Y,horizontal(d))
    m = Kit()
    m.R[2,2] = -1
    m.bars(-.24*Y,d-.24*Y,2.38,concrete,.48,caps=True)
    k.wall(a,b,1.19,.48,'stone')
    for j in (-1,1):
        u = side*1.12*j
        m.rail([u,u+d],1.04,green,1.7,3)
        k.wall(a+u*M+1.04*M*Y,b+u*M+1.04*M*Y,.037,1.04)
        k.hold(a+u*M+1.04*M*Y,b+u*M+1.04*M*Y,h.BEAM,width=.08)
    for q in (.27,.73):
        x,y,z = a+q*d*M
        v = (y-k.ground(x,z))/M+.14
        m.bars(q*d-v*Y,q*d-.44*Y,.65,concrete,.79)
        for j in (-1,1):
            m.bars(q*d-2*Y,q*d+side*j-.42*Y,.32,concrete)
        k.wall(a+q*d*M-side*.33*M,a+q*d*M+side*.33*M,.4,v,'stone')
    k.attach(key,a,m)


def larch(k):
    a,b,c,d,e = [point_block(k,*args) for args in (
        ('a',30,62,20),('b',26,38,17),('c',18,80,22),('d',53,104,18),('e',20,112,15))]
    for i,(f,x,z,g,u,v) in enumerate(((c,7,6,a,-8,-6),(a,6,6,b,6,-6),(c,1,-6,e,-10,3),(d,1,6,e,1,-6))):
        k.cable('aerial'+str(i),f(x,f.roof+.17,z),g(u,g.roof+.17,v))
        for j,(site,dx,dz) in enumerate(((f,x,z),(g,u,v))):
            m = site.art
            with m.at(dx,site.roof,dz):
                m.box(-.32,0,-.29,.32,.14,.29,'concrete')
                m.bars([0,0,0],[0,2.1,0],.045,'steel')
                for y in (1.6,1.83,2.04):
                    m.bars([-.37,y,0],[.37,y,0],.025,'alu')
            site.show('mast%d_%d'%(i,j))
    for i,(f,g,x,u) in enumerate(((c,a,6,-6),(a,b,-6,4))):
        # A common datum keeps the walk level over the sloping green.
        y,w = 14-f.p[1]/M,14-g.p[1]/M
        for j,(site,at,top,sign) in enumerate(((f,x,y,1),(g,u,w,-1))):
            site.walk(at-2,at+2,top,sign*9,3,concrete,.37)
            site.ladder(at+1.48,sign*10.69,site.level(at+1.48,sign*10.69),top,(0,sign))
            site.show('landing%d_%d'%(i,j))
        walkway(k,f(x,y,10),g(u,w,-10),'skywalk'+str(i))
        k.cable('sheets'+str(i),f(x+3,19.98,7.59),g(u+3,17.23,-7.59),True)
    # A sofa no longer fits in the lift. A single small cushion is still there.
    m = a.art
    with m.at(-8,a.roof,4):
        fabric = ('fabric',rgb(123,70,49))
        m.box(-1,.06,-.43,1,.43,.48,fabric,bevel=.07)
        m.box(-1,0,-.52,1,.84,-.28,fabric,bevel=.06)
        for sign in (-1,1):
            m.box(.9*sign-.1,0,-.4,.9*sign+.1,.63,.45,fabric,bevel=.04)
        with m.at(-.53,.6,-.11,roll=18):
            m.box(-.2,-.17,-.1,.2,.17,.1,('fabric',rgb(208,171,84)),bevel=.06)
    k.wall(a(-9,a.roof+.84,3.6),a(-7,a.roof+.84,3.6),.12,.84,'cloth')
    # A portable set on a bottle crate, rabbit ears aimed out over the estuary.
    with m.at(-8,a.roof,6.75,turn=180):
        m.box(-.44,0,-.26,.44,.38,.26,green)
        for i in range(6):
            m.box(-.4+i*.14,.24,.26,-.31+i*.14,.31,.27,'soot')
        m.box(-.32,.38,-.23,.32,.86,.23,'rubber')
        m.box(-.28,.43,.23,.16,.81,.25,('glass',rgb(81,94,91)))
        for y in (.52,.68):
            m.box(.21,y,.23,.27,y+.052,.26,cream)
        for j in (-1,1):
            m.bars([0,.86,0],[j*.32,1.27,0],.012,'chrome')
    k.wall(a(-8.4,a.roof+.86,6.75),a(-7.6,a.roof+.86,6.75),.26,.86)
    a.block(-11.7,a.roof,1.8,-10.32,a.roof+1.37,3.58,'boards','wood')
    a.block(-11.81,a.roof+1.37,1.69,-10.21,a.roof+1.46,3.7,'felt')
    for z in (2.1,2.69,3.28):
        m.box(-10.32,a.roof+.83,z-.16,-10.3,a.roof+1.2,z+.16,'soot')
        m.box(-10.32,a.roof+.77,z-.22,-10.01,a.roof+.83,z+.22,green)
    for x in (-10.98,-10.69):
        m.box(x,a.roof+.55,3.58,x+.085,a.roof+1.05,3.6,red if x<-10.8 else blue)
    k.spring([a(-8+x,a.roof+.46,4+z) for x,z in ((-.83,-.26),(.83,-.26),(.83,.45),(-.83,.45))],
             throw=.64,high=1.6,give=.11,use=[],name='larch_settee')
    a.show('sofa')
    chute = [a(-7,14-a.p[1]/M,-10.5),a(-9,11,-12.9),a(-16,2,-16),a(-18,1.18,-16.5)]
    k.chute(chute,.56,style='rubbish',name='larch_wash')
    p = a(-20,.97,-17)
    k.soft(p-M*(1.55*X+.74*Y+1.37*Z),p+M*(1.55*X+1.37*Z),stuff=2,style='skip',name='larch_basket')
    for i,(u,v) in enumerate(((24.9,98.2),(42.9,119.2))):
        g = Site(k,'greens_garage_row',u,v)
        q = g(11,2.48,-3)
        k.soft(q-M*(1.5*X+Z),q+M*(1.5*X+Z+.32*Y),stuff=1,depth=.17,name='larch_leaves'+str(i))
        g.ladder(-.27,-2,g.level(-.27,-2),2.48,(-1,0))
        g.show('lockups'+str(i))
        k.hold(g(0,2.48,.16),g(15.6,2.48,.16),h.LEDGE,g.z,3)
    k.gap('odd_sock','One Sock Missing','양말 한 짝의 행방',[chute[0],chute[2],p],seconds=8,radius=2.2)
    k.gap('poor_reception','Poor Reception','수신 불량',[c(7,c.roof,6),a(-8,a.roof,-6),a(-8,a.roof+.46,4)],seconds=26,radius=2.2)
    playground(k)


def playground(k):
    f = Site(k,None,11.55,49)
    def at(x,y,z):
        return f(x,f.level(x,z)+y,z)
    for i,x in enumerate((-6,-3)):
        k.swing(at(x,4.36,0),at(x,2.14,0),angle=68,name='court_swing'+str(i),flags=tk.SOUND)
    k.spin(at(3,.15,1),at(4.62,.15,1),speed=31,fling=5.5,name='court_round')
    k.tilt(at(-3,.57,6),at(2,.57,6),height=.57,throw=2.9,name='court_ends')
    y = f.level(8,-5)+4.7
    f.walk(7,9,y,-5,2.08,'boards')
    f.ladder(8,-6.18,f.level(8,-6.18),y,(0,-1),red)
    for j in (-1,1):
        for l in (-1,1):
            x,z = 8+j*.89,-5+l*.89
            f.block(x-.055,f.level(x,z)-.12,z-.055,x+.055,y+1.59,z+.055,red)
            f.art.bars([x,y+1.59,z],[8,y+3.14,-5],.085,cream)
        for hgt in (.6,1.1,1.59):
            f.art.bars([8+j*.89,y+hgt,-5.9],[8+j*.89,y+hgt,-4.1],.066,blue)
    f.art.lathe([(.45,y+2.55),(.05,y+3.41)],10,red,(8,0,-5))
    k.chute([f(8,y,-4),f(8,y-.29,-3),at(8,.62,3),at(8,.43,4.7)],.56,name='court_rocket',flags=tk.WET)
    f.show('rocket')
    k.gap('court_orbit','Once Round the Block','아파트 한 바퀴',[f(8,y,-5),at(8,.43,4.7),at(3,.15,1)],seconds=9,radius=1.95)
