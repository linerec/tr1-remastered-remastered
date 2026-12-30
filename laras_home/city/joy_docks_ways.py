"""Working edges and ropes. The ship has her own moorings even at low water."""
from joy_docks import (np, math, M, uv, X, Y, Z, side, frame, Yard, rack, lighter,
                       boards, iron, wash, red, tar, oak, sea, rect, WET, SOUND, DAILY, SKIRT)


def stage(k,a,b,w,name):
    # A pair of needles, borne by the wall, with split decking and iron straps.
    v = (b-a)/M
    u = side(a,b)
    t = v/np.linalg.norm(v)
    m = frame()
    for j in (-1,1):
        q = u*w*.37*j-Y*.16
        m.bars(q,v+q,.12,'rust',.16,caps=True)
        m.bars(q+t*.61-Y*.94,v*.84+q,.089,iron)
        m.bars(q+t*.61-Y*.94,q+t*.61,.12,iron)
        for f in (.13,.87):
            m.bars(f*v+u*w*-.49-Y*.006,f*v+u*w*.49-Y*.006,.045,iron,.023)
    for i in range(5):
        s = u*w*(i-2)/5-Y*.05
        m.bars(s,s+v,w/5-.012,boards[i],.095,caps=True)
    k.deck(a,b,w,.18)
    k.grip(a,b,width=w,flags=17)
    k.grip(b-u*w/2,b+u*w/2,0,2.4,t[::2])
    k.chute([b,a],w*.46,stand=True,speed=4,end=3.8,name=name,use=[])
    k.join(m,a)


def repairs(k):
    # Receiving corners measured on roofs, brick stacks and two parapet gaps.
    # Keep the two ends of the customs parapet clear of the lettering.
    for n,x,h,z,u,v in [
            (3,340782,8416,190859,341925,191007),(4,328631,7094,191556,328129,192150),
            (7,306180,10576,196841,306813,195826),(16,305837,6468,248707,306368,248666),
            (17,460258,6794,469894,460927,469560),(20,477495,4471,434953,477358,434241),
            (22,444470,5447,473715,444796,473747),(25,285789,10216,186837,286384,186690)]:
        a,b = np.array([x,h+12,z]),np.array([u,h+12,v])
        d = (b-a)/np.linalg.norm(b-a)
        assert np.linalg.norm(b-a)<3*M, n
        stage(k,a-d*270,b+75*d,1.18,'dq_sweep'+str(n))
    # Both apparent gaps at the terminal sign have a continuous roof behind it.
    k.gap('dq_sweep','Chimney Money','굴뚝 청소 삯',
          [np.array(q) for q in [(343935,8303,191268),(341925,8428,191007),(340782,8428,190859)]],
          radius=1.05,seconds=4,flags=1)


def ropes(k):
    # Recover the successive rings of each tube, including the sag in the middle.
    # On the liner paired falls are a single foothold. The ferry has a ramp after hers.
    count = 0
    for i in np.flatnonzero((np.char.startswith(k.kind,'warps_')|(k.kind=='titanic_warps'))&
                            (k.at[:,0]>=99*1024)&(k.at[:,2]>=170*1024)&(k.things['far']>0)):
        name = k.kind[i]
        mesh,t,v = k.triangles(i)
        theta = float(k.things['yaw'][i])*math.pi/32768
        d = X*math.cos(theta)+Z*math.sin(theta)
        f = X*math.sin(theta)-Z*math.cos(theta)
        points = (v['p'][t]*mesh['scale'])@np.stack([d,Y,f])+k.at[i]
        big = name in ('warps_0','warps_10')
        liner = name=='titanic_warps'
        n,segments = (6,16) if liner else (6,9) if big else (5,8)
        stride = n*2*segments+(8 if big else 0)
        for j in range(9 if liner else min(4,len(t)//stride)):
            first = j*stride*(2 if liner else 1)
            faces = points[first:first+n*2*segments]
            if big:
                faces = faces.reshape(segments,n,2,3,3)
            else:
                # Kit.sheet writes all the first triangles before the seconds.
                faces = faces.reshape(2,segments,n,3,3).swapaxes(0,1)
            # Two triangles for each side. Use the long edge to order the rings.
            a = faces[0].reshape(-1,3)
            b = faces[-1].reshape(-1,3)
            axis = b.mean(0)-a.mean(0)
            chain = []
            for s in faces.reshape(segments,-1,3):
                ix = np.argsort(s@axis)
                if not chain:
                    chain.append(s[ix[:len(s)//2]].mean(0))
                chain.append(s[ix[len(s)//2:]].mean(0))
            q = np.array(chain)+Y*25
            if np.linalg.norm(q[-1]-q[0])<M*1.2:
                continue
            if q[-1,1]>q[0,1]:
                q = q[::-1]
            for a,b in zip(q,q[1:]):
                k.grip(a,b,width=.17,flags=9)
            k.chute(q[::4] if liner else q[::3] if big else q[::2],.089,speed=7,end=3.65,stand=True,flags=WET,use=[],name='dq_rope'+str(count))
            if liner and j==6:
                k.gap('dq_warp','Mind the Twist','밧줄 꼬임 주의',[q[-1],q[8],q[0]],radius=1.6,seconds=15)
            count += 1
    print('mooring walks',count)


def river(k):
    # Walks clipped outside the three arch fascias, under the parapets.
    for j,(x,v,t,low,high,sign) in enumerate([(125.8,231,4/34,220.6,241.5,1),
            (206.45,248,.1,237.3,259.7,1),(237.79,236,4/44,226.8,250.7,-1)]):
        # Clear the stone cutwaters. Lengthen the outriggers back into the fascia.
        x += sign*1.04
        if j==1:
            low,high = 236.76,259.5
        if j==2:
            low,high = 227.28,251.14
        a = uv(x+(low+.52-v)*t,low+.52,-2.16)
        b = uv(x+(high-.52-v)*t,high-.52,-2.16)
        d = (b-a)/M
        u = side(a,b)*sign
        y = Yard(k,a)
        m = y.m
        k.deck(a,b,1.22,.14,11)
        m.bars(-Y*.07,d-Y*.07,1.22,iron,.14,caps=True)
        for i in (-1,1):
            m.bars(i*.57*u-Y*.15,d+i*.57*u-Y*.15,.102,'rust',.25)
        for f in np.linspace(0,1,12):
            c = f*d
            m.bars(c-.6*u-.24*Y,c+.67*u-.24*Y,.13,iron)
            m.line([c-4.18*u+1.69*Y,c-.67*u+1.69*Y,c-.67*u-.27*Y,c+.63*u-.27*Y],.15,iron)
            m.bars(c-.59*u-Y*1.25,c+.56*u-Y*.22,.12,'rust')
            m.bars(c-.59*u-Y*1.25,c-4.28*u-Y*1.25,.12,'rust')
            m.bars(c+.56*u,c+.56*u+Y*.87,.051,iron)
        rail = .56*u+.87*Y
        m.bars(rail,d+rail,.074,'steel')
        k.grip(a+rail*M,b+rail*M,width=.084)
        for pt,s in [(a,1),(b,-1)]:
            off = (pt-a)/M
            end = off-s*np.array([t,0,1])*.93
            y.ladder(end[0],end[2],0,2.21,s)
            m.bars(off-Y*.09,end-Y*.09,.94,'steel',.15,caps=True)
            k.deck(pt,a+M*end,.94)
            # Cast outfall, flange and five grille rods under the landing.
            with m.at(end[0],-1.62,end[2]-.54*s,tilt=90*s):
                m.lathe([(.59,-1.26),(.59,.46),(.68,.47),(.68,.64),(.49,.64),(.49,.33)],14,'rust',cap=False)
                m.lathe([(.49,.28),(.49,.34)],12,tar)
                for h in (-.36,-.18,0,.18,.36):
                    m.box(h-.02,.53,-.46,h+.02,.58,.46,'steel')
        pivot = (a+b)*.5+M*(1.36*u+2.61*Y)
        point = (pivot-a)/M
        m.line([d*.5-4.18*u+Y*2.61,point],.145,iron)
        k.swing(pivot,pivot-1.46*M*Y,kind=1,style='rope',name='dq_chain'+str(j))
        y.finish()
        if j==0:
            k.gap('dq_toll','Toll Evaded','통행료 절약',[a,(a+b)/2,b],radius=2,seconds=22)
    # A short raft of lighters with a gangway at either bank.
    y = Yard(k,uv(191,239))
    for i in range(3):
        c = 9.1+15.18*i
        lighter(y,0,c,6,12.75)
        for j in [-1,1]:
            if i<2:
                y.m.line([(j*2.5,-3.71,c+5.94),(j*2.5,-4.2,c+7.58),(j*2.5,-3.71,c+9.23)],.086,oak)
        rack(k,y(-.96,-3.21,c+1.65),'dq_trawl'+str(i),3.75,2.75,2.4)
        k.soft(y(.8,-4.05,c-4.48),y(2.52,-3.27,c-1.56),stuff=5,use=[],name='dq_fish'+str(i))
        for z in np.arange(c-4.48,c-1.6,.98):
            for x in (.8,1.66):
                y.m.box(x,-4.05,z,x+.82,-3.27,z+.93,boards[3])
                y.m.box(x+.05,-3.28,z+.05,x+.77,-3.25,z+.86,'net')
                y.m.box(x,-3.54,z-.01,x+.82,-3.49,z+.94,sea)
    for i,z in enumerate([1.28,47.35]):
        s = 1-2*i
        y.ladder(0,z,-4.05,.24,s)
        y.box(-.62,-4.23,z-.1-2*i,.62,-4.05,z+2.05-2*i,'planks',10)
        y.m.bars((0,-3.66,z+s*2.4),(0,.14,z-.94*s),.16,'wood')
        y.m.bars((0,.14,z-.94*s),(0,.14,z-1.33*s),.16,'wood')
        y.m.bars((0,.14,z-.94*s),(0,-4.42,z-.94*s),.16,'wood')
    y.finish()
    k.gap('dq_raft','Packed Like Sardines','정어리 통조림',[y(0,-4.05,c) for c in (9.1,24.28,39.46)],radius=3.1,seconds=17)
    # Two return pipes and a timber inspection strip. Portal legs in the river.
    y = Yard(k,uv(258,217))
    m = y.m
    length = 26*1024/M
    for x in (-.83,.83):
        m.tube([(x,-5,.94),(x,2.8,.94),(x,3.32,1.47),(x,3.32,length-1.47),
                (x,2.8,length-.94),(x,-5,length-.94)],.38,iron if x<0 else 'rust',12)
        y.beam((x,3.71,1.48),(x,3.71,length-1.48),.27,iron)
        for z in np.arange(2.2,length-1,4):
            with m.at(x,3.32,z,tilt=90):
                m.lathe([(.432,-.055),(.432,.055)],10,tar)
        for z in np.linspace(1.1,length-1.1,6):
            y.box(x-.155,-8,z-.15,x+.155,3.02,z+.15,iron)
            m.box(-1.36,2.73,z-.21,1.36,2.97,z+.21,'steel')
            m.bars((x,.14,z),(-x,2.8,z),.12,'rust')
    y.box(-.4,3.34,.52,.4,3.49,length-.52,'boards',10)
    for z in np.arange(1.15,length-.6,1.5):
        m.box(-.78,3.16,z-.055,.78,3.34,z+.055,'steel')
    for i,z in enumerate([.51,length-.51]):
        y.ladder(0,z,.05,3.49,2*i-1)
        c = y(0,.19,z-.16*(1-2*i))
        k.wind(c-.59*M*X-.47*M*Z,c+.59*M*X+.47*M*Z+Y*4.7*M,height=4.7,name='dq_bleed'+str(i))
    y.finish()
    k.gap('dq_pipe','Hot and Cold','온수와 냉수',[y(0,3.5,z) for z in (2,length/2,length-2)],radius=1.7,seconds=24)


def office(k):
    y = Yard(k,uv(474.9,369.6))
    m = y.m
    y.box(-3.08,-.1,-1.27,3.08,.15,1.27,iron)
    y.box(-3.08,.15,1.17,3.08,2.55,1.27,sea)
    for i in (-3.08,2.98):
        y.box(i,.15,-1.27,i+.1,2.55,1.27,sea)
    y.box(-3.08,2.55,-1.27,3.08,2.67,1.27,sea)
    y.box(-3.08,.15,-1.27,-.94,2.55,-1.17,sea)
    y.box(-.99,.15,-3.39,-.9,2.55,-1.27,sea)
    for i in [-.96,2.98]:
        for h in (.22,2.39):
            m.box(i-.05,h,-1.37,i+.07,h+.12,-1.14,iron)
    for i in (-3.04,-.91,3.04):
        m.box(i-.04,.15,-1.34,i+.04,2.55,-1.23,'rust')
    for i in np.arange(-2.92,-1,.21):
        m.box(i,.22,-1.32,i+.07,2.42,-1.26,sea)
    y.box(.34,.15,.31,2.76,.89,1.08,'wood',10)
    m.box(.22,.89,.21,2.86,.98,1.13,boards[2])
    m.box(1,.98,.39,1.48,1.03,.82,'poster')
    m.box(1.26,1.032,.47,1.29,1.06,.74,red)
    m.box(1.75,.98,.36,2.37,1.52,.94,wash)
    m.box(1.81,1.09,.34,2.31,1.47,.38,tar)
    for j in range(6):
        m.box(1.89,1.36-.03*j,.329,2.24-.035*(j%3),1.37-.03*j,.34,sea)
    # The filing clerk has indexed the mugs by colour.
    m.box(-2.83,1.28,.62,-.42,1.34,1.16,oak)
    for j,c in enumerate((red,red,red,wash,wash,sea,sea,sea,sea)):
        a = -2.61+.244*j
        m.lathe([(.075,0),(.085,.133),(.065,.14),(.055,.055)],8,c,(a,1.34,.84))
        m.line([(a+.07,1.44,.84),(a+.123,1.44,.84),(a+.123,1.37,.84),(a+.07,1.37,.84)],.016,c)
    y.box(-2.85,.15,-.47,-2.27,1.12,.46,iron)
    for j in range(3):
        m.box(-2.36,.22+j*.28,-.4,-2.24,.46+j*.28,.4,sea)
        m.box(-2.24,.35+j*.28,-.1,-2.21,.41+j*.28,.11,wash)
    k.wind(y(-2.98,2.68,-1.11),y(-1.12,8,1.12),height=5.4,name='dq_office')
    y.finish()
    rack(k,y(4.94,.84,.2),'dq_returns',3.15)


def stillage(k):
    # Three shunting tables on the open apron. Each table pauses at three sidings.
    # DAILY advances the working cycle by one siding per day.
    for i in range(3):
        y = Yard(k,uv(475.1+i*.11,373.5+2.25*i))
        top = 2.88
        poses = [y(x,top,0) for x in (-4.5,0,4.5)]
        a,b,c = poses[i:]+poses[:i]
        times = [(a,0),(a,7.77),(b,11.37),(b,19.14),(c,22.74),(c,30.51),(a,34.11)]
        k.lift([(*p,t) for p,t in times],width=3.03,length=1.22,rail=0,loop=True,dwell=0,
               flags=DAILY|SKIRT,name='dq_shunt'+str(i),use=[])
        m = frame()
        m.box(-3.03,-2.59,-1.22,3.03,0,1.22,[sea,('plating',0xff3d4491),iron][i])
        m.box(-3.06,-2.84,-1.17,3.06,-2.59,1.17,tar)
        for z in (-1.22,1.22):
            for x in np.arange(-2.9,3,.28):
                m.box(x,-2.55,z-.03,x+.08,-.07,z+.03,iron)
            for h in (-2.57,-.08):
                m.box(-3.07,h,z-.04,3.07,h+.08,z+.04,tar)
            for x in (-3.03,3.03):
                m.box(x-.048,-2.6,z-.06,x+.048,0,z+.06,'rust')
        for x in (-3.03,3.03):
            for z in (-.87,-.27,.27,.87):
                m.box(x-.038,-2.34,z-.038,x+.038,-.19,z+.038,'steel')
        k.join(m,a,True)
        for z in (-.83,.83):
            y.box(-7.8,-.14,z-.06,7.8,.057,z+.06,'rust')
            for x in (-7.84,7.84):
                y.box(x-.12,-.09,z-.23,x+.12,.32,z+.23,iron)
        y.finish()
    k.gap('dq_shift','Change of Shift','교대 시간',
          [uv(475.1+i*.11,373.5+2.25*i,2.88) for i in range(3)],radius=2.03,seconds=9)


def skins(k,i,p,d,f,high):
    # Find the two long and short edges of the actual exposed lids. The boxes
    # are not quite square on the pile and some are forty-footers.
    mesh,t,v = k.triangles(i)
    q = v['p'][t]*float(mesh['scale'])/M
    flat = q[(np.ptp(q[:,:,1],axis=1)<.01)&(q[:,1,0]-q[:,0,0]>5)&
             (abs(q[:,1,2]-q[:,0,2])<.25)&(q[:,1,2]-q[:,2,2]>2)]
    m = frame()
    for a,b,c in flat:
        x,h,z = (a+c)*.5
        if abs(h-high[int(x>=0),int(np.clip(z/2.54+3,0,5))])>.03:
            continue
        # Folded roof steel, low relief and no stretched corrugation map.
        length = np.linalg.norm(b-a)
        long = (b-a)@np.stack([d,Y,f])/length
        across = (c-b)@np.stack([d,Y,f])
        origin = a@np.stack([d,Y,f])+across*.036
        count = round((length-.28)/.39)
        rib = (length-.28)/count
        paint = (sea,red,iron,('plating',0xff786143),('plating',0xff575f78))[int(x+2*z)%5]
        for j in range(count):
            r = origin+long*(.14+rib*j)
            edge = [r+long*rib*u+Y*h for u,h in [(0,.017),(.39,.017),(.5,.046),(.89,.046),(1,.017)]]
            m.quads([[l,l+across*.928,r+across*.928,r] for l,r in zip(edge,edge[1:])],paint)
    k.join(m,p,key=('lids',k.kind[i],int(k.things['yaw'][i])))


def stacks(k):
    # Break up the old nine metre envelope. Same split as the two cargo meshes.
    blocks = []
    for i in np.flatnonzero(np.isin(k.kind,['stack_a','stack_b'])&(k.at[:,2]>350*1024)&
                            (k.at[:,2]<390*1024)&(k.at[:,0]>440*1024)):
        p = k.at[i]
        theta = float(k.things['yaw'][i])*math.pi/32768
        d = X*math.cos(theta)+Z*math.sin(theta)
        f = X*math.sin(theta)-Z*math.cos(theta)
        rng = np.random.default_rng(1 if k.kind[i]=='stack_a' else 2)
        high = np.clip(np.round(3.6-np.abs(np.arange(6)-2.5)*.15+rng.normal(0,.8,(2,6))),0,4)*2.59
        for j in np.flatnonzero((abs(k.prism['high']-9*M)<10)&(k.prism['count']==4)):
            q = k.prism[j]
            poly = k.ring[q['first']:q['first']+4]
            if np.linalg.norm(poly.mean(0)-p[::2])<120:
                k.prism['high'][j] = p[1]+high.min()*M
                break
        def top(x,z):
            return p+(x*d+z*f+Y*high[int(x>=0),int(np.clip(z/2.54+3,0,5))])*M
        for j in range(6):
            z = (j-2.5)*2.54
            for x in (-6.16,6.16):
                a = top(x,z)
                k.wall(a-6.12*d*M,a+6.12*d*M,1.23,p[1]-.09*M,a[1])
        # The loading end has one accessible row of refrigeration units.
        a = top(-8,1.27)+Y*.04*M
        name = 'dq_cold'+str(len(blocks))
        k.wind(a-(X+Z)*.83*M,a+(.83*(X+Z)+6*Y)*M,height=5.86,name=name)
        m = frame()
        for r in (.47,.56,.66):
            m.line([(r*math.cos(t),.076,r*math.sin(t)) for t in np.linspace(0,2*math.pi,17)],.031,iron)
        m.lathe([(.14,0),(.14,.12)],10,'rust')
        k.join(m,a,key='fan')
        skins(k,i,p,d,f,high)
        blocks.append((p,d,f,high))
    # Short ties across the fork lanes. A lashing and an easier board on each run.
    blocks.sort(key=lambda q:q[0][2])
    for i,(p,d,f,high) in enumerate(blocks):
        for q,_,_,h in blocks[i+1:]:
            if abs((q-p)@d)>M or not 18*M<(p-q)@f<21*M:
                continue
            for j,x in enumerate([-9.3,7.75]):
                a = p+(x*d-7.24*f+Y*(high[j,0]+.12))*M
                b = q+(x*d+7.24*f+Y*(h[j,5]+.12))*M
                if a[1]<b[1]:
                    a,b = b,a
                name = 'dq_tie%d_%d'%(i,j)
                k.chute([a,b],.48 if not j else .11,stand=True,speed=5,end=3.6,
                        flags=WET,use=[],name=name)
                m = frame()
                r = (b-a)/M
                if j:
                    m.tube([-.055*Y,r-.055*Y],.065,oak)
                    k.grip(a,b,width=.14)
                    for c in (np.zeros(3),r):
                        m.bars(c-.12*Y-.13*d,c-.12*Y+.13*d,.18,iron)
                else:
                    for x1 in np.arange(-.36,.4,.24):
                        step = x1*d-.057*Y
                        m.bars(step,step+r,.235,boards[int(x1*6)],.114,caps=True)
                    for c in (.07*r,.93*r):
                        m.bars(c-d*.47,c+d*.47,.063,iron,.035,caps=True)
                    if i==1:
                        k.gap('dq_tie','Strictly Between Us','우리끼리만',[a,(a+b)/2,b],radius=1.1,seconds=5)
                k.join(m,a)
    office(k)
    stillage(k)
