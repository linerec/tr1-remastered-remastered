"""The masons have taken the south bay next to the unfinished tower."""
from joy_old import Site, X, Y, Z, M, ink, ox, cloth, cord, rgb, holds, np
from toykit import SOUND, KEPT, COVERED, WET, rect

TOP = 26.7


def scaffold(f):
    m,k = f.m,f.k
    levels = [2.75,5.65,8.6,11.61,14.65,17.65,20.6,23.64,TOP]
    for x in (-27.2,-24.2,-21.2,-18.2):
        for z in (13.08,14.78):
            foot = f.ground(x,z)
            m.box(x-.17,foot-.1,z-.17,x+.17,foot+.05,z+.17,'wood')
            m.tube([(x,foot,z),(x,TOP+1.1,z)],.035,'steel',7)
            f.wall((x-.035,0,z),(x+.035,0,z),.035,foot,TOP+1.1)
            for y in levels:
                m.bars((x,y-.24,z),(x,y-.07,z),.105,'rust')
        for y in levels:
            m.bars((x,y-.128,13),(x,y-.128,14.92),.083,'steel',caps=True)
        for y in (2.5,8.4,11.4,17.45):
            m.bars((x,y,13.1),(x,y,10.55 if y<10 else 5.72),.065,'steel')
    for j,y in enumerate(levels):
        low = levels[j-1] if j else f.ground(-23,14.9)
        f.planks((-27.24,y,13.93),(-18.17,y,13.93),.842,count=7)
        f.hold(holds.LEDGE,(-27.24,y,14.77),(-18.17,y,14.77),Z,2.45,holds.TOP)
        for z in (13.07,14.79):
            m.bars((-27.32,y-.182,z),(-18.05,y-.182,z),.07,'steel',caps=True)
        for a,b in [(-27.2,-24.2),(-21.2,-18.2)]:
            if j%2:
                a,b = b,a
            m.bars((a,low,13.04),(b,y-.12,13.04),.055,'steel')
        # Open the outside bay at every landing, clear of the ladder.
        for z in (14.81,13.05):
            for a,b in [(-27.2,-24.2),(-21.2,-18.2)]:
                if y==TOP and (z>14 and a==-27.2):
                    continue
                if j==0 and z>14 and a==-27.2:
                    continue
                m.bars((a,y+.96,z),(b,y+.96,z),.045,'steel')
                m.bars((a,y+.086,z),(b,y+.086,z),.034,'planks',.165)
                f.wall((a,0,z),(b,0,z),.024,y+.93,y+.99)
        if y!=TOP and j!=0:
            m.bars((-27.2,y,14.82),(-24.2,y+2.93,14.82),.054,'steel')
        if j in (3,6):
            f.planks((-28.4,y,14.05),(-27.24,y,14.05),.67)
        # Canvas tied off to the standards. Leave the bottom hem bellied out.
        if j in (2,3,6,7):
            for i in range(8):
                def hem(t,v):
                    return [-21.17+2.94*t,low+.04+v*(y-low-.23),
                            14.85+.12*np.sin(t*12+v)+.15*(1-v)*np.sin(t*np.pi)]
                m.quads([[hem(i/8,0),hem((i+1)/8,0),hem((i+1)/8,1),hem(i/8,1)]],cloth,two=True)
            m.bars(hem(0,0),hem(1,0),.04,cord)
    f.ladder(-23.53,f.ground(-23.53,14.91),TOP,14.91)
    # Public side of the old boundary wall. Bridge to the first lift of
    # scaffold without closing either the gate or the path past it.
    x,z = -24.95,19.32
    f.planks((x,2.75,14.78),(x,2.75,19.2),.67)
    foot = f.ground(x,z)
    f.ladder(x,foot,2.75,z)
    for j in (-1,1):
        u = x+j*.54
        m.bars((u,foot-.05,19.18),(u,3.74,19.18),.07,'steel')
        m.bars((u,2.62,14.73),(u,2.62,19.26),.102,'steel')
        m.bars((u,1.45,18.8),(u,2.61,17.42),.083,'wood')
        m.bars((u,3.7,14.73),(u,3.7,19.2),.057,ox)
        m.bars((u,2.82,14.73),(u,2.82,19.2),.045,ox,.16)
        f.wall((u,0,14.82),(u,0,19.2),.035,3.68,3.75)
        u = x+j*.27
        m.bars((u,foot,z),(u,3.38,z),.092,ox)
        m.bars((u,foot,z),(u,foot+.16,z),.122,'rubber')
        for a in np.arange(foot+.28,3.24,.7):
            m.bars((u,a,z),(u,a+.23,z),.096,('gloss',rgb(232,181,65)))
    m.box(x-.63,2.42,19.13,x+.63,2.69,19.22,ox)
    m.letters('WORKS',x,2.47,19.23,.157,'limestone',deep=.012)
    # A little further up the tower. Step off the old iron walk at 30 m.
    f.planks((-28.65,29.02,15.67),(-25.4,29.02,15.67),.57)
    f.planks((-27.2,TOP,15.55),(-26.0,TOP,15.55),.78)
    f.ladder(-26.75,TOP,29.02,16.32)
    for x in (-27.04,-26.16):
        m.bars((x,TOP-1.41,14.78),(x,TOP-.08,16.23),.072,'steel')
    for j in (-1,1):
        x = -23.53+j*.27
        y = f.ground(x,14.91)
        m.bars((x,y,14.91),(x,y+1.65,14.91),.079,ox,caps=True)
        for b in (.28,1.25):
            m.bars((x,y+b,14.91),(x,y+b+.17,14.91),.082,('gloss',rgb(221,172,63)))
    for y in levels:
        for a in range(11):
            x,z = -26.95+8.5*m.r.random(),13.19+1.44*m.r.random()
            r = m.r.uniform(.012,.055)
            m.poly([(x-r,y+.006,z),(x,y+.006,z+r),(x+r*1.8,y+.006,z),
                    (x,y+.006,z-r*.63)],('limestone',rgb(187,179,160)))
    for x in (-27.18,-25.52):
        m.bars((x,23.5,14.78),(x,29,16.17),.09,'steel')
        m.bars((x,28.93,14.73),(x,28.93,16.28),.09,'steel')
    # Hoist runs end-on to the boards. A cleated pair of guides reaches the winch.
    x,z = -17.17,13.93
    bottom = f.ground(x,z)+.18
    k.lift([(*f(x,bottom,z),0),(*f(x,TOP,z),10.8)],length=.97,width=.76,
           yaw=90-f.angle,dwell=2.4,rail=.85,style='truck',name='old_stone_lift',hour=(6,19))
    for d in (-.92,.92):
        m.bars((x,bottom-.23,z+d),(x,TOP+2.5,z+d),.135,ink,caps=True)
        f.wall((x-.07,0,z+d),(x+.07,0,z+d),.07,bottom-.23,TOP+2.5)
        for y in levels:
            m.bars((x,y-.16,z+d),(-18.2,y-.16,z+d),.09,'steel')
    m.box(x-.21,TOP+2.43,z-1.04,x+.21,TOP+2.62,z+1.04,ox)
    m.tube([(x,TOP+2.75,z-.45),(x,TOP+2.75,z+.45)],.21,'steel',12)
    for y in (4.48,13.12):
        m.line([(-27.2,y-.85,14.8),(-27.2,y,16.63),(-27.2,y,14.8)],.087,'steel')
        k.swing(f(-27.2,y,16.56),f(-27.2,y-1.88,16.56),kind=1,style='rope',
                flags=SOUND,name='old_block_'+str(int(y)))
    # A bell above a short red sally. The scaffold boards become a bridge.
    for x in (-24.14,-23.24):
        m.bars((x,TOP,13.25),(x,TOP+2.95,13.25),.09,ink)
    m.bars((-24.27,TOP+2.93,13.25),(-23.1,TOP+2.93,13.25),.11,'wood')
    m.lathe([(.33,2.36),(.34,2.42),(.26,2.53),(.18,2.81),(.04,2.86)],16,'gilt',(-23.69,TOP,13.25))
    m.tube([(-23.69,TOP+2.42,13.25),(-23.69,TOP+1.28,13.25)],.025,cord)
    k.switch(f(-23.69,TOP+1.3,13.25),f(-23.69,TOP,13.89),'old_nave',look=1,
             stays=True,flags=SOUND|KEPT,name='old_sally')
    k.way(f(-22.25,TOP,13.13),f(-22.25,26.68,.07),half=.69,name='old_nave')
    f.planks((-26.5,26.68,0),(8.42,26.68,0),.54)
    f.hold(holds.BEAM,(-26.5,26.68,0),(8.42,26.68,0),width=1.08)
    for x in np.arange(-26,8,2.8):
        m.bars((x,25.92,-.54),(x,26.56,-.48),.07,'wood')
        m.bars((x,25.92,.54),(x,26.56,.48),.07,'wood')
    k.gap('old_up_stone','Stone by Stone','돌 한 장씩',[f(-17.17,bottom,z),f(-17.17,TOP,z),f(-23.69,TOP,13.89)],22,radius=1.38)
    k.gap('old_verger','The Verger’s Short Cut','성당지기의 지름길',[f(-22.25,TOP,13.7),f(-22.25,TOP,6),f(-22.25,26.68,0),f(-13,26.68,0)],11,radius=1.28)


def chute(f):
    # Round the two corners with tangent quadratic bends. Set the grade by
    # distance along the trough so there is no change of pitch at a seam.
    def path(x):
        a,b,c,d = np.array([[-25.58,0,15.54],[x,0,20.86],[x,0,33.52],[-16.95,0,33.52]])
        pts = [a]
        for u,v,w in ((a,b,c),(b,c,d)):
            l = v+(u-v)*2.36/np.linalg.norm(u-v)
            r = v+(w-v)*2.36/np.linalg.norm(w-v)
            pts.extend((1-t)**2*l+2*t*(1-t)*v+t*t*r for t in np.linspace(0,1,8))
        pts.append(d)
        p = np.array(pts)
        h = np.r_[0,np.cumsum(np.linalg.norm(np.diff(p,axis=0),axis=1))]
        p[:,1] = TOP+(.45-TOP)*h/h[-1]
        return p,np.hypot(h[-1],TOP-.45)
    lo,hi = -14,-7.8
    for _ in range(22):
        x = (lo+hi)/2
        p,length = path(x)
        if length>45:
            hi = x
        else:
            lo = x
    print('chute',length,'bend',x)
    k,m = f.k,f.m
    f.planks((-26,TOP,15.52),(-25.57,TOP,15.52),.75,count=6)
    # Subdivide the long pieces for rafters and cloth seams.
    p = np.array([a+(b-a)*t for a,b in zip(p,p[1:]) for t in np.arange(0,1,1/np.ceil(np.linalg.norm(b-a)/1.7))]+[p[-1]])
    k.chute([f(q) for q in p],.735,speed=7.8,side=False,flags=COVERED|WET,use=[],name='old_dust')
    tang = np.gradient(p,axis=0)
    side = np.cross(Y,tang)
    side /= np.linalg.norm(side,axis=1)[:,None]
    for j in (-1,1):
        edge = p+side*.74*j
        m.line(edge-.1*Y,.09,'rust',.17)
        m.line(edge+.26*Y,.055,'steel')
        for i,(a,b) in enumerate(zip(edge,edge[1:])):
            m.quads([[a,b,b+Y*.31,a+Y*.31]],'boards',two=True)
            if 1<=i<len(p)-4:
                panel(m,a,b,p[i],p[i+1],i,j,i==len(p)-5)
            if i in (3,7,13,18,23,28,len(p)-3):
                u,_,v = a
                foot = f.ground(u,v)
                m.bars((u,foot-.06,v),a,.093,'steel')
                f.wall((u-.048,0,v),(u+.048,0,v),.047,foot-.06,a[1])
                m.bars(a-Y*.23,a-side[i]*j*1.48-Y*.23,.105,'wood')
                m.bars(a-Y*1.56,a-side[i]*j*.78-Y*.22,.065,'wood')
    for i,(a,b) in enumerate(zip(p,p[1:])):
        l,r = .74*side[i],.74*side[i+1]
        m.quads([[a-l,a+l,b+r,b-r]],('boards',rgb(114,92,68)) if i<7 else ('fabric',rgb(144,132,109)),two=True)
        m.bars(a-l-Y*.06,a+l-Y*.06,.075,'wood')
    # The last half metre is open. Allow the rider to fly clear of the lip.
    skip = f(-19.96,0,33.52)
    skip[1] = k.ground(skip[0],skip[2])
    k.soft(skip-M*np.array([2.14,.12,1.26]),skip+M*np.array([2.14,1.13,1.26]),
           .26,2,name='old_sheets',use=[])
    sheets(Site(f.work,'skip',skip))
    for j in (-1,1):
        u,v = -19.96+j*2.92,32
        ground = f.ground(u,v)
        m.box(u-.21,ground-.05,v-.21,u+.21,ground+.04,v+.21,'rubber')
        m.lathe([(.174,ground+.04),(.052,ground+.6)],8,ox,(u,0,v))
        m.lathe([(.13,ground+.25),(.095,ground+.4)],8,'limestone',(u,0,v))
    k.gap('old_dusting','A Light Dusting','먼지 한 줌',[f(p[0]),f(p[len(p)//2]),f(p[-1]),skip+M*Y],12,radius=1.68)


def hut(f):
    m = f.m
    x,z = -13.53,12.06
    y = f.ground(x,z)
    with m.at(x,y,z):
        m.box(-1.24,-.2,-.82,1.24,.13,.82,'wood')
        for j in (-1,1):
            m.box(1.19*j-.05,0,-.82,1.19*j+.05,2.13,.82,'corrugated')
        m.box(-1.2,0,-.83,1.2,2.15,-.76,ink)
        m.box(-1.34,2.14,-.91,1.34,2.25,1.03,ink)
        m.box(-1.1,.98,.18,.42,1.06,.81,'boards')
        for j in (-.87,-.73,-.52):
            m.box(j,1.06,.44,j+.12,1.067,.68,'poster')
        m.lathe([(.12,1.06),(.12,1.34),(.06,1.38)],9,ox,(.12,0,.45))
        m.box(-1.1,.13,-.6,.85,.54,-.22,'boards')
    f.deck((x-1.34,y+2.25,z+.06),(x+1.34,y+2.25,z+.06),.97,.11)
    f.deck((x-1.24,y+.13,z),(x+1.24,y+.13,z),.82,.25)
    for sign in (-1,1):
        f.wall((x+sign*1.19,0,z-.82),(x+sign*1.19,0,z+.82),.05,y,y+2.14)
    f.wall((x-1.2,0,z-.8),(x+1.2,0,z-.8),.04,y,y+2.14)
    f.wall((x-1.1,0,z+.5),(x+.42,0,z+.5),.315,y+.98,y+1.06)
    f.wall((x-1.1,0,z-.41),(x+.85,0,z-.41),.19,y+.13,y+.54)
    # A half-cut pair of grotesques. Only the one in spectacles has ears.
    x,z = -20,13.44
    with m.at(x,TOP,z):
        m.box(-1.05,.86,-.3,1.05,.95,.3,'boards')
        for j in (-.86,.86):
            m.box(j-.085,0,-.28,j+.085,.86,.28,'wood')
        for i,u in enumerate((-.55,.14)):
            m.box(u-.21,.95,-.21,u+.21,1.19,.21,'limestone',bevel=.045)
            m.lathe([(.16,1.12),(.23,1.28),(.21,1.51),(.1,1.57)],9,'limestone',(u,0,0))
            m.box(u-.052,1.21,.15,u+.052,1.36,.31,'limestone',bevel=.021)
            for j in (-1,1):
                m.box(u+j*.092-.04,1.35,.189,u+j*.092+.04,1.38,.228,'sandstone')
                if i:
                    m.box(u+j*.23-.043,1.22,-.035,u+j*.23+.043,1.37,.04,'limestone')
                    m.tube([(u+j*.09+.084*np.cos(a),1.364+.076*np.sin(a),.236)
                            for a in np.linspace(0,2*np.pi,11)],.012,'soot',5)
        m.bars((.51,1,.24),(.93,1,-.16),.045,'wood')
        m.box(.42,.95,.14,.57,1.1,.3,'steel')
    f.wall((x-1.05,0,z),(x+1.05,0,z),.3,TOP,TOP+.95)
    f.wall((x-.79,0,z),(x+.4,0,z),.24,TOP+.95,TOP+1.57)


def close(w):
    f = w.building('minster',172,276)
    scaffold(f)
    chute(f)
    hut(f)
    return f


def panel(m,a,b,l,r,i,j,last):
    # The cloth hangs slack between two bent hoops. The last hem has torn.
    outer = (a-l)/.74
    hoop = [a+.29*Y,a+1.91*Y,l+2.17*Y]
    dust = 'fabric',rgb(145,133,109)
    shade = 'fabric',rgb(183+i%3*4,164+i%3*4,135)
    def section(t):
        foot = a+(b-a)*t
        crown = l+(r-l)*t
        sag = np.sin(t*np.pi)
        return [foot+.3*Y,foot+(.48-.06*sag)*Y+.044*outer*sag,
                foot+(1.27-.05*sag)*Y+.089*outer*sag,
                foot+(1.91-.045*sag)*Y+.024*outer*sag,
                crown+(2.17-.092*sag)*Y]
    g = np.array([section(t) for t in (0,.15,.48,.84,1)])
    m.sheet(g[:,:2],dust,two=True)
    m.sheet(g[:,1:],shade if i%8 else cloth,two=True)
    m.line(hoop,.056,cord)
    m.line(g[:,3],.037,'wood')
    for offset in (.36,1.82):
        for w in (0,.04,.08):
            h = offset+w
            m.bars(a+Y*h,a+Y*(h+.035),.091,'rust')
    if (i+j)%9==0:
        m.quads([[g[1,1]+outer*.035,g[2,1]+outer*.034,g[2,2]+outer*.028,g[1,2]+outer*.035]],dust,two=True)
    if last:
        m.line(g[-1,[0,3,4]],.038,cord)
        for z in np.arange(.07,.94,.07):
            c = (1-z)*g[-1,3]+z*g[-1,4]
            m.poly([c,c+.04*outer,c-(.08+.18*m.r.random())*Y+.06*X],dust)


def sheets(q):
    m = q.m
    patina = 'gloss',rgb(49,91,86)
    faded = 'gloss',rgb(69,106,100)
    for j in (-1,1):
        with m.at(turn=0 if j>0 else 180):
            side = [[(x*(1.61+y*.53),y,1.17+.071*y-.071*np.sin(x*8+y)*np.sin(np.pi*y))
                     for y in (0,.18,.64,1)] for x in np.linspace(-1,1,11)]
            m.sheet(side,patina,two=True)
            m.line([(-2.18,1,1.25),(2.18,1,1.25)],.113,faded,.14)
            m.bars((-1.62,.094,1.17),(1.62,.094,1.17),.074,'rust')
            m.quads([[(1.61,0,-1.17),(1.61,0,1.17),(2.14,1,1.24),(2.14,1,-1.24)]],faded,two=True)
            m.bars((2.14,1,-1.24),(2.14,1,1.24),.11,'rust')
            for x in (-1.34,-.49,.49,1.34):
                m.bars((x*.83,.1,1.19),(x,1,1.24),.107,ink)
                if abs(x)>1:
                    m.tube([(x,.67,1.2),(x,.67,1.45)],.074,'rust',9)
                    m.tube([(x,.67,1.42),(x,.67,1.47)],.123,'steel',9)
            for _ in range(34):
                x,h = m.r.uniform(-2,1.82),m.r.uniform(.94,1.05)
                m.poly([(x,h,1.309),(x+.03,h+.016,1.309),(x+.17,h+.007,1.309)],'rust')
    m.box(-1.58,-.075,-1.16,1.58,.89,1.16,'gravel')
    for _ in range(48):
        with m.at(m.r.uniform(-1.88,1.88),.86,m.r.uniform(-1,1),turn=m.r.uniform(0,90),roll=19):
            m.box(-.16,-.1,-.1,.16,.15,.1,'limestone' if m.r.random()<.6 else 'brick_red')
    for i in range(4):
        u,v = np.meshgrid(np.linspace(0,1,16),np.linspace(0,1,22))
        x = -2.07+i*1.016+1.18*u+.037*np.cos(v*19+i)
        z = (v-.5)*2.42
        y = 1.121+.029*np.sin(v*6+i)+.036*np.cos(u*22+2*v+i)
        y += .027*np.sin(3*u+5*v+i)-.108*(abs(z)/1.22)**9
        if i==1:
            z += .17*v**12
            y -= .39*v**18
        seam = np.stack((x,y,z),-1)
        m.line(seam[:,-2]+.007*Y,.016,cord)
        m.line(seam[1,:]+.008*Y,.014,cord)
        m.sheet(seam,('fabric',rgb(*[(161,143,108),(175,161,132),
                (142,132,104),(169,150,115)][i])),two=True)

