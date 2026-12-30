"""The box berth. A telescoping spreader, two landings and a net lighter."""
from joy_docks import (Yard, rack, frame, M, uv, X, Y, Z, np, math, iron, red, sea,
                       boards, tar, wash, oak, rgb, WET, SOUND, rect)
from joy_docks_ways import lighter


def watch(m,x,y,z):
    with m.at(x,y,z):
        for i in (-.26,.26):
            m.line([(i,0,-.21),(i,.43,-.21),(i,.43,.22),(i,0,.22)],.036,'steel')
            m.line([(i,.43,-.21),(i,.94,-.31)],.036,'steel')
        m.box(-.32,.42,-.26,.32,.47,.24,boards[4])
        m.box(-.31,.64,-.29,.31,.88,-.25,boards[1])
        m.lathe([(.081,0),(.081,.31),(.062,.35),(.062,.42)],10,red,(.52,0,0))
        m.lathe([(.066,.35),(.066,.43)],10,'steel',(.52,0,0))
        for i in (-1,1):
            with m.at(i*.065,.54,0,tilt=90):
                m.lathe([(.044,-.11),(.058,.09),(.058,.13)],8,tar)
        m.box(-.04,.5,-.055,.04,.56,.06,'steel')


def gantry(k):
    # The carrying cage is open at both ends. The two sliding sleeves overlap
    # one another throughout the lift. All three share a single timetable.
    y = Yard(k,uv(455.99,380.7))
    m = y.m
    blue = ('plating',rgb(51,84,105))
    rust = ('plating',rgb(135,68,44))
    shift = [(0,.38,0),(0,.38,5),(0,12.5,11),(0,12.5,13),
             (19.5,12.5,19),(19.5,12.5,23),(59,12.5,33),(59,12.5,37),
             (79,12.5,42),(79,12.5,47)]
    for i,(name,w,l,h) in enumerate([('dq_box',1.19,3,1.03),('dq_ram',.29,.32,0),('dq_trolley',1.59,2.76,0)]):
        def level(z):
            return [z,(z+12.5)*.5+9.36,22.51][i]
        path = [(*y(x,level(z),0),t) for x,z,t in shift]
        k.lift(path,width=w,length=l,dwell=0,rail=h,name=name,flags=SOUND,use=[])
        q = frame()
        if i==0:
            q.box(-1.2,-.19,-3,1.2,0,3,iron)
            for j in [-1,1]:
                with q.at(1.17*j,0,0):
                    q.box(-.033,0,-3,.033,.96,3,rust)
                    for z in np.arange(-2.88,2.98,.24):
                        q.box(-.064,0,z,.064,.94,z+.068,'rust')
                    q.box(-.063,.96,-3,.063,1.05,3,red)
                    for z in [-2.94,2.94]:
                        q.box(-.068,0,z-.066,.068,2.59,z+.066,red)
                        q.box(-.1,2.44,z-.11,.1,2.69,z+.11,'rust')
                    q.box(-.09,2.55,-3.04,.09,2.78,3.04,iron)
                q.box(-1.25,2.55,j*2.92-.11,1.25,2.84,j*2.92+.11,iron)
            q.box(-.25,2.74,-2.95,.25,3.08,2.95,blue)
            q.box(-.19,3,-.19,.19,9.27,.19,'steel')
        elif i==1:
            q.box(-.26,-6.42,-.26,.26,0,.26,blue)
            q.box(-.31,-6.48,-.31,.31,-6.19,.31,'rust')
        else:
            q.box(-1.65,-.55,-2.93,1.65,0,2.93,blue)
            q.box(-.35,-6.87,-.35,.35,-.32,.35,iron)
            q.box(-.41,-6.91,-.41,.41,-6.53,.41,red)
            for x in (-1,1):
                for z in (-2.84,2.84):
                    with q.at(x,.11,z,tilt=90):
                        q.lathe([(.37,-.12),(.37,.12)],10,'steel')
        k.join(q,np.array(path[0][:3]),True)

    for x in [-34,59]:
        for j in [-1,1]:
            z = j*5.9
            y.box(x-1.84,-.23,z-.67,x+1.84,1.14,z+.67,tar)
            y.box(x-.49,1,z-.55,x+.49,23.6,z+.55,blue)
            for dx in [-.53,.53]:
                m.box(x+dx-.067,1,z-.66,x+dx+.067,22.35,z+.66,iron)
            m.bars((x,14,z),(x,22,j*2.8),.68,blue)
            m.bars((x,11,z),(x+(8 if x<0 else -8),22,j*3.12),.54,blue)
            for h in (1.21,6.5,12.4,17.8,21.7):
                m.box(x-.7,h,z-.72,x+.7,h+.18,z+.72,'rust')
            for u in (-1.19,1.19):
                with m.at(x+u,.48,z,tilt=90):
                    m.lathe([(.494,-.74),(.494,.74)],10,iron)
        for a,b in [(-6.58,-2.84),(2.84,6.58)]:
            y.box(x-.62,21.07,a,x+.62,21.77,b,blue)
        y.box(x-1.68,12.12,3.25,x+1.68,12.51,5.32,iron)
        y.ladder(x+1.11,5.42,0,12.51)
        y.ladder(x-1.16,5.42,12.51,23.59)
        y.box(x-1.76,23.3,2.81,x+1.76,23.62,5.41,iron)
    # Twin lattice girders. Keep the moving stem's slot free below trolley height.
    for j in (-1,1):
        z = 3.07*j
        y.box(-37,21.85,z-.34,83,22.36,z+.34,blue)
        y.box(-37,23.2,z-.38,83,23.64,z+.38,blue)
        k.grip(y(-37,23.64,z),y(83,23.64,z),width=.76,flags=17)
        m.box(-37,23.54,z-.43,83,23.65,z+.43,'rust')
        for i,x in enumerate(np.arange(-37,83,2.5)):
            h = 22.34 if i%2 else 23.29
            m.bars((x,h,z),(x+2.5,45.63-h,z),.176,iron)
        for x in [-34,59]:
            m.line([(x-3,23.6,z),(x,32,z),(x+3,23.6,z)],.36,blue)
            for end in ((-8,9) if x<0 else (19,79)):
                m.line([(x,31.83,z),(end,23.63,z)],.117,'steel')
            m.box(x-.31,31.81,z-.31,x+.31,32.25,z+.31,red)
        m.line([(-36,23.32,z),(4,22.65,z),(59,23.32,z)],.047,tar)
    for x in np.arange(-35,83,6):
        m.bars((x,23.33,-3),(x,23.33,3),.25,iron)
    y.box(77,23.47,-3.4,82.95,23.67,3.42,blue)
    watch(m,81,23.67,1.64)
    with m.at(79.3,22.04,-3.56,turn=180):
        m.box(-3.5,0,-.08,3.5,1.49,0,iron)
        m.letters('PORT  6',0,.24,.04,.94,wash,deep=.02,wide=6.44,lift=.003)
    y.finish()
    # Two loads of trawl nets stored at the foot of the high landings. Leave
    # a boot clear of the bogie and a passage beside the parcel chute.
    for j,(x,z) in enumerate([(482.64,383.35),(473.63,178.78)]):
        p = uv(x,z)
        k.soft(p-M*(1.32*X+1.5*Z),p+M*(1.32*X+1.5*Z+.93*Y),
               depth=.44,stuff=5,name='dq_bales'+str(j),use=[])
        m = frame()
        for u in (-.66,.66):
            for v in (-1,0,1):
                m.box(u-.65,0,v-.49,u+.65,.93,v+.49,sea if v else iron,bevel=.08)
                m.box(u-.59,.92,v-.43,u+.59,.95,v+.43,'net')
                for dx in (-.36,.36):
                    m.line([(u+dx,.05,v-.5),(u+dx,.96,v-.5),(u+dx,.96,v+.5),
                            (u+dx,.05,v+.5)],.035,oak)
        k.join(m,p,key='bundles')
    # The jib is the high way out, with the lighter directly underneath.
    y = Yard(k,y(79,0,0))
    lighter(y,0,0,12,11,-3.83)
    y.box(-11.36,-4.11,-.76,-5.93,-3.83,.76,boards[3],10)
    y.ladder(-10.54,.87,-3.83,.12)
    for z in (-4.44,4.44):
        y.m.line([(-5.35,-3.48,z),(-8,-2.98,z),(-12,.19,z)],.082,oak)
    k.soft(y(-4.88,-3.83,-4.53),y(4.88,-2.92,4.53),depth=.48,stuff=5,name='dq_fall',use=[])
    for j in range(7):
        for i in range(6):
            with y.m.at(-4.19+j*1.395,-3.83,-3.79+i*1.51):
                y.m.box(-.688,0,-.75,.687,.89,.74,sea if (i+j)%3 else iron,bevel=.09)
                y.m.box(-.67,.89,-.74,.67,.92,.74,'net')
                y.m.box(-.034,.91,-.75,.034,.934,.75,oak)
    y.finish()
    k.gap('dq_offshore','Over the Side','뱃전 너머',[(*y(0,23.7,0),5.4),(*y(0,12,0),5.4),
                                                   y(0,-3,0)],radius=4.85,seconds=6)


def mast(y,x,z,h):
    m = y.m
    y.box(x-.115,0,z-.115,x+.115,h+.41,z+.115,iron)
    for s in (-1,1):
        m.bars((x,h-.2,z),(x+s*.89,.1,z),.071,'rust')
    m.box(x-.38,h-.08,z-.19,x+.38,h+.14,z+.19,red)


def lock(k):
    # Rescue practice at the narrow entrance to the old dock.
    y = Yard(k,uv(354.1,248.1))
    z = 8.31*1024/M
    mast(y,0,0,8.25)
    mast(y,0,z,3.13)
    a,b = y(0,8.25,0),y(0,3.13,z)
    y.m.tube([(0,8.25,0),(0,3.13,z)],.047,oak)
    y.m.tube([(.23,8.21,0),(.23,4.82,z*.5),(.23,3.13,z)],.021,oak)
    # The climbing search tests the midpoint. Extend the head platform out
    # over the water and leave a release length above the receiving platform.
    k.grip(a+.137*(b-a),b-.132*(b-a),4,0,flags=17)
    y.box(-.64,5.77,.32,.64,5.99,2.72,boards[1])
    y.box(-.64,.84,z-2.62,.64,1.04,z,boards[1])
    for dx in (-.51,.51):
        y.m.bars((dx,5.8,2.49),(0,3.4,0),.09,iron)
        y.m.bars((dx,.92,z-2.46),(0,-1.29,z),.09,iron)
    y.box(-1.18,5.81,-1.5,1.18,6.03,.32,boards[3])
    y.ladder(.51,-1.62,.04,6.03,-1)
    with y.m.at(-.44,7.3,.6):
        y.m.tube([(.46*math.cos(t),.46*math.sin(t),0) for t in np.linspace(0,math.tau,21)],.094,red,8)
        for i in [-1,1]:
            y.m.line([(0,.74,0),(.32*i,.35,0)],.036,oak)
    rack(k,y(0,.84,-3.8),'dq_drill',4.1)
    y.finish()
    # The short swing span turns on a circular steel apron. The open deck of
    # the lock itself remains available at both ends.
    y = Yard(k,uv(461.4,324.55))
    k.spin(y(0,.2,0),y(3.21,.2,0),speed=19,fling=6.4,name='dq_slew',use=[])
    m = frame()
    m.lathe([(3.2,-.21),(3.2,-.04),(3.12,-.035)],32,iron)
    for j in (-1,1):
        m.box(-3,-.08,j*.64-.053,3,.052,j*.64+.053,'rust')
        m.box(j*2.87-.09,0,-.69,j*2.87+.09,.072,.69,tar)
    for j in range(6):
        m.box(-3,-.05,.198*j-.59,3,0,.198*j-.401,boards[j])
    m.lathe([(.29,0),(.29,.23),(.17,.26),(.17,.78),(.37,.82),(.37,.9)],14,tar)
    m.tube([(0,.84,-1.26),(0,.84,1.26)],.045,red)
    k.join(m,y(0,.2,0),True)
    for i in np.flatnonzero((k.kind=='lock_gates')&(k.at[:,0]>440*1024)):
        p = k.at[i]
        theta = float(k.things['yaw'][i])*math.pi/32768
        d = X*math.cos(theta)+Z*math.sin(theta)
        f = X*math.sin(theta)-Z*math.cos(theta)
        for j in [-1,1]:
            a = p+M*(d*15*j+Y*.55)
            b = p+M*(f*4.9+Y*.55)
            for u in [-1,1]:
                delta = M*(Y*1.02+u*f*.85)
                k.grip(a+delta,b+delta,width=.08)
            k.grip(a,b,width=1.62,flags=17)


def tanks(k):
    # Fire reserves on two packing houses. The overflow trough is also the
    # quickest path down from the cap. A high wire goes on to the next roof.
    for j,(x,z,h) in enumerate([(329.92,188.22,18.38),(447.85,462,14.65)]):
        y = Yard(k,uv(x,z,h))
        m = y.m
        for u in [-1.37,1.37]:
            for v in [-1.37,1.37]:
                y.box(u-.14,-.09,v-.14,u+.14,2.42,v+.14,iron)
                m.bars((u,.4,v),(-u,2.19,v),.117,'rust')
        y.box(-2.04,2.23,-2.04,2.04,2.48,2.04,iron)
        m.lathe([(1.86,2.47),(1.86,4.93),(1.94,5.02),(1.88,5.13)],24,sea)
        for v in (2.69,3.68,4.74):
            m.lathe([(1.89,v),(1.89,v+.1)],24,'rust',cap=False)
        for u in np.linspace(-1.8,1.8,15):
            half = math.sqrt(1.86**2-u**2)
            k.deck(y(-half,5.13,u),y(half,5.13,u),.26,2.65,11)
        y.ladder(0,2.16,0,5.13)
        m.line([(-1.67,4.3,0),(-2.22,4.3,0),(-2.22,.43,0),(-2.22,.43,-1.4)],.18,'rust')
        a = np.array([0,5.12,-1.78])
        b = np.array([0,.32,-9.21])
        for u in [-.49,.49]:
            m.bars(a+u*X,b+u*X,.07,'rust',.24,caps=True)
            m.bars((u,0,-5),(u,3.06,-5),.117,iron)
        m.bars(a-.06*Y,b-.06*Y,.94,iron,.114,caps=True)
        k.chute([y(*a),y(*b)],.46,speed=7,end=3.9,name='dq_tank'+str(j),flags=SOUND|WET,use=[])
        y.finish()
        k.spring(rect(y(0,5.14,0),2.54,2.54),throw=.4,high=1.48,push=3.2,flags=SOUND,
                 use=[],name='dq_drum'+str(j))
    # Ropes to a pigeon loft. A miniature race clock, four traps and a line
    # of prize ribbons are hidden beneath the eaves.
    y = Yard(k,uv(432.07,461.32,11.02))
    m = y.m
    y.box(-1.59,-.1,-1,1.59,2.33,1,boards[2],10)
    y.box(-1.87,2.33,-1.32,1.87,2.5,1.32,'felt',10)
    for j in range(4):
        x = -1.15+.74*j
        m.box(x-.27,1.41,-1.06,x+.27,1.93,-1,tar)
        m.box(x-.28,1.37,-1.38,x+.28,1.44,-.95,oak)
        for d in [-.18,0,.18]:
            m.box(x+d,1.42,-1.09,x+d+.027,1.92,-1.06,'steel')
        with m.at(x,1.14,-1.07,tilt=90):
            col = (red,sea,red,wash)[j]
            m.lathe([(.118,-.04),(.118,.04)],9,col)
            m.bars((0,0,0),(.05,0,.32),.08,col,.028)
    with m.at(0,2.11,-1.12,tilt=90):
        m.lathe([(.164,-.04),(.164,.04)],14,wash)
        m.line([(.12,.05,0),(0,.05,0),(-.04,.05,-.08)],.02,tar)
    mast(y,1.47,.88,4.66)
    p = uv(447.85,462,14.65)
    end = y(1.47,4.66,.88)
    start = p+M*(-1.38*X+7.32*Y)
    mast2 = (start-y.p)/M
    m.bars(mast2-Y*2.7,mast2,.1,iron)
    m.line([mast2,(end-y.p)/M],.056,'steel')
    k.grip(start,end,width=.14)
    k.chute([start,end],.1,stand=True,speed=8,end=4,flags=WET,name='dq_pigeon',use=[])
    k.wind(y(-1.32,2.51,-.51),y(.09,6.25,.69),height=3.74,name='dq_loft',use=[])
    for x in np.arange(-1.32,.1,.13):
        m.box(x,2.5,-.51,x+.063,2.54,.69,iron)
    y.finish()


def rail_runs(k,rails):
    # Only the continuous stretches take a slide. Do not launch at every post.
    if not rails:
        return
    a,b,axis = np.asarray(rails).transpose(1,0,2)
    links = {}
    for i,end in enumerate(b):
        gap = np.linalg.norm(a-end,axis=1)
        j = np.argmin(gap)
        if gap[j]<.16*M and axis[i]@axis[j]>.98:
            links[i] = j
    used = set()
    for start in sorted(set(links)-set(links.values())):
        path = [a[start]]
        i = start
        while i not in used:
            used.add(i)
            if i not in links or links[i] in used:
                path.append(b[i])
                break
            j = links[i]
            path.append((b[i]+a[j])*.5)
            i = j
        if len(path)>=3:
            k.chute(path,.064,stand=True,friction=.012,speed=5,end=3.8,
                    name='dq_rail'+str(start),use=[])


def streets(k):
    # The same reaction at both ends of town. Borrow only the exposed surface.
    # Dynamic boxes keep their own physics and have no duplicate contact here.
    x,z = k.at[:,::2].T/1024
    bank = np.interp(x,[100,134,170,204,240,284,295],[232,232,246,249,238,220,218])
    district = (((x>=295)&(x<490)&(z>=170)&(z<262)) |
                ((x>=426)&(x<490)&(z>=328)&(z<478)) |
                ((x>=100)&(x<295)&(z>197)&(z<262)&(abs(z-bank)<16)) |
                ((x>450)&(x<482)&(z>=262)&(z<328)))
    n = 0
    rails = []
    for i in np.flatnonzero(district&(k.things['far']>0)):
        p = k.at[i]
        kind = k.kind[i]
        theta = float(k.things['yaw'][i])*math.pi/32768
        sc = float(k.things['scale'][i])/4096
        d = X*math.cos(theta)+Z*math.sin(theta)
        f = X*math.sin(theta)-Z*math.cos(theta)
        tag = 'dq_work'+str(n)
        n += 1
        def top():
            m,t,v = k.triangles(i)
            return p+Y*float(v['p'][t,1].max())*m['scale']*sc
        if kind=='big2_bow_hawser':
            path = [p+M*sc*(d*(.18+15.5*t)+Y*(.36+7.2*t-1.12*t*(1-t))) for t in np.linspace(1,0,13)]
            for u,v in zip(path,path[1:]):
                k.grip(u,v,width=.12)
            k.chute(path[::4],.09,speed=7,end=3.6,stand=True,flags=WET,name=tag,use=[])
        elif kind in ('railing','harb2_railing_bent_a'):
            a = top()
            rails.append((a-d*sc*509,a+d*sc*509,d))
            k.grip(a-d*sc*509,a+d*sc*509,width=.075,flags=17)
        elif kind=='greens_rope_coil':
            r = (X+Z)*.44*sc*M
            k.soft(p-r,top()+r,depth=.09,stuff=5,name=tag,use=[])
        elif kind=='water_tank':
            k.spring(rect(top(),1.17*sc,1.17*sc),throw=.34,high=1.46,give=.04,push=3.2,
                     flags=SOUND,name=tag,use=[])
        elif kind in ('ship_fan','ship_vent'):
            w = (X+Z)*M*.39*sc
            a = top()
            k.wind(a-w,a+w+Y*3.24*M,height=3.24,pulse=3.8,name=tag,use=[])
        elif kind=='capstan':
            k.spin(top(),top()+X*M*.52,speed=24,fling=5.6,name=tag,use=[i])
        elif kind.startswith(('yard97_sacks','high_leaves','tree_litter','mail_bags')):
            leaf = 'leaves' in kind or 'litter' in kind
            r = (.28 if 'leaves' in kind else .84 if leaf else .41)*sc*M*(X+Z)
            k.soft(p-r,top()+r,depth=.034 if leaf else .17,stuff=1 if leaf else 2,name=tag,use=[])
        elif kind.startswith('yard97_extractor_'):
            a = p+f*.44*M
            w = (X+Z)*M*.37
            k.wind(a-w,a+w+Y*3.87*M,height=3.87,pulse=2.7,name=tag,use=[])
        elif kind.startswith(('high_grating','high_drain')):
            w = (X+Z)*M*.22
            k.wind(p-w,p+w+Y*2.42*M,height=2.42,pulse=3.4,name=tag,use=[])
        elif kind.startswith('grip_hoist'):
            a = p+f*.81*M
            k.swing(a,a-Y*.64*M,kind=1,angle=56,name=tag,use=[])
        elif kind=='greens_timber_stack' or kind.startswith('yard97_timber_'):
            a = top()
            length = (2.87 if kind=='greens_timber_stack' else 1.58)*M*sc
            k.chute([a-d*length,a+d*length],.44,stand=True,speed=5,end=4,name=tag,use=[])
        elif kind in ('big2_pallet_stack','greens_pallet_stack'):
            a = top()
            k.spring(rect(a,1.04*sc,.88*sc),throw=.51,high=1.46,give=.065,push=3.56,name=tag,use=[])
        elif kind=='lamp_tall':
            a = top()
            k.grip(a+f*.31*M*sc-Y*.33*M,a+f*1.86*M*sc-Y*.33*M,3,0,flags=18)
        elif kind=='lamp_quay':
            k.grip(p+Z*.09*M,p+Z*.09*M+Y*3.64*M,1,0,(0,1),18)
    rail_runs(k,rails)
    # Cart track at the waterside. A baggage hoist, with its own upright rails,
    # stops abreast of the liner rail just north of the forward derrick.
    a,b = uv(465.68,186.65,.21),uv(465.68,186.65,9.35)
    k.lift([(*a,0),(*b,5.7)],length=.89,width=.78,dwell=3,rail=0,style='goods',name='dq_mail')
