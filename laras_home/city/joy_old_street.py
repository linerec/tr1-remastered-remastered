"""Things already in the street keep their models and their opening hours."""
from collections import Counter
import math
from joy_old import Site, X, Y, Z, M, ink, ox, cloth, cord, rgb, holds, np
from toykit import WET, SOUND, rect


def cask(q,x,y,z):
    m = q.m
    m.lathe([(.31,0),(.36,.12),(.396,.48),(.36,.82),(.31,.92)],12,'planks',(x,y,z))
    for h,r in ((.09,.36),(.29,.39),(.66,.39),(.81,.37)):
        m.lathe([(r,h),(r,h+.04)],12,'metal',(x,y,z),cap=False)
    q.wall((x-.28,0,z),(x+.28,0,z),.31,y,y+.92)


def market(w):
    k = w.k
    # The potter's stall at the bottom of the hill faces the butcher uphill.
    # The stall is only the frame. city_market draws the cloth and the stock.
    centres = []
    for i,t in enumerate(k.things[w.names=='stall']):
        x,y,z = t['p']
        if not (188*1024<x<212*1024 and 284*1024<z<308*1024 and t['far']>0):
            continue
        a = int(t['yaw'])*math.pi/32768
        c,s = math.cos(a),math.sin(a)
        p = [t['p']+M*int(t['scale'])/4096*np.array([c*r+s*d,h,s*r-c*d])
             for r,h,d in ((-1.52,2.6,-.97),(1.52,2.6,-.97),(1.52,2.21,1.2),(-1.52,2.21,1.2))]
        centres.append(np.mean(p,axis=0))
        k.spring(p,2.12,4.15,give=.21,push=4.18,hour=(7.5,14),use=[],
                 name='old_pitch_'+str(len(centres)))
    def pitch(u,v):
        return min(centres,key=lambda p:np.hypot(p[0]-u*1024,p[2]-v*1024))

    # The auctioneer works across the row, leaving the cross walk free.
    x,z = 191.8*1024,289.6*1024
    q = Site(w,'rostrum',[x,k.ground(x,z),z],-21)
    k.tilt(q(-1.78,.48,0),q(1.78,.48,0),half=.58,height=.49,weight=56,
           throw=3.56,name='old_spuds')
    # A tier of slatted potato boxes leads towards the first striped pitch.
    boards_tint = ('boards',rgb(165,126,83))
    for tier,x in enumerate((.52,-.19,-.9)):
        z = -1.12
        h = q.ground(x,z)
        for level in range(tier+1):
            with q.m.at(x,h+level*.42,z):
                q.m.box(-.33,0,-.34,.33,.38,.34,('wood',rgb(121,91,62)))
                for j in (-1,1):
                    for b in (.055,.195,.342):
                        q.m.bars((-.33,b,j*.35),(.33,b,j*.35),.025,boards_tint,.117)
                    q.m.box(-.326,.29,.369*j-.005,.325,.345,.369*j+.005,ox)
        high = h+(tier+1)*.42
        q.wall((x-.33,0,z),(x+.33,0,z),.35,h-.049,high)
        for j in range(4):
            for i in range(4):
                a,b = .148*(i-1.5),.145*(j-1.5)
                r = q.m.r.uniform(.045,.069)
                potato = ('wood',rgb(*[(166,118,70),(194,148,83),(145,97,66)][(i+j+tier)%3]))
                q.m.lathe([(.035,-.057),(r,0),(.031,r*.79)],6,potato,
                          (x+a,high+q.m.r.uniform(-.01,.015),z+b))
    cask(q,-1.52,q.ground(-1.52,-1.89),-1.89)
    k.gap('old_lot','Going, Going, Gone','하나, 둘, 낙찰',[q(-1.65,.48,0),
          pitch(191.64,291.59),pitch(192.59,294.11),pitch(193.53,296.64)],10,radius=1.56)
    k.gap('old_farthings','Four for a Pound','네 개에 일 파운드',[pitch(u,v) for u,v in
          [(195.56,287.23),(196.51,289.76),(199.89,291.37),(202.32,290.46)]],10,radius=1.58)

    # The clockmaker has bolted a small four-faced clock and service walk to
    # the stem above the old butter cross. Leave the stone finial visible.
    root = k.things[k.find('cross',[198.4*1024,2539,294.8*1024],4)[0]]['p']
    q = Site(w,'butter',root)
    m = q.m
    for i in range(4):
        with m.at(turn=i*90):
            m.box(-.76,6.19,.6,.76,7.54,.76,ink)
            with m.at(0,6.86,.77,tilt=90):
                m.lathe([(.583,0),(.583,.05)],24,'gilt')
                m.lathe([(.53,.05),(.53,.067)],24,'limestone')
                for j in range(12):
                    with m.at(turn=j*30):
                        m.box(-.022,.068,.388,.022,.08,.487,'soot')
                for a,b in ((60,.32),(150,.43)):
                    with m.at(turn=a):
                        m.box(-.023,.081,-.06,.023,.109,b,'soot')
        with m.at(turn=i*90):
            for j in (-1,1):
                m.bars((j*.73,4.77,1.36),(j*.73,5.9,1.76),.062,ink)
    for j in (-1,1):
        q.planks((-1.76,6,1.28*j),(1.76,6,1.28*j),.48,count=4)
        q.planks((1.28*j,6,-.8),(1.28*j,6,.8),.48,count=4)
    q.wall((-.76,0,0),(.76,0,0),.76,6,7.54)
    # The market porter weighs produce under the striped blind. The iron
    # steps above it let him wind the clock without treading on the stone.
    a = Site(w,'weigh',root,-90)
    blind(a,-1.82,1.82,2.26,4.19,3.75,3.38,'old_weigh',ink)
    a.planks((-.7,6,1.98),(.7,6,1.98),.22,count=2)
    a.ladder(0,3.86,6,2.33)
    for x in (-.6,.6):
        a.m.bars((x,4.39,1.85),(x,5.88,2.13),.074,ink)
        a.m.bars((x,5.89,1.52),(x,5.89,2.32),.079,ink)
    k.gap('old_quarter','A Quarter to Market','장 서기 십오 분 전',
          [pitch(193.12,288.14),pitch(194.07,290.67),pitch(195,293.2),q(-3.3,3.55,0),q(-1.3,6,.54)],18,radius=1.6)


def blind(f,x0,x1,z0,z1,h0,h1,name,colour):
    m = f.m
    for j in range(9):
        a,b = x0+(x1-x0)*np.array([j,j+1])/9
        p,r = np.array([a,h0,z0]),np.array([a,h1,z1])
        d = (b-a)*X
        m.quads([[p,p+d,r+d,r],[r,r+d,r+d-.16*Y,r-.16*Y]],colour if j%2==0 else cloth,two=True)
    for x in (x0+.087,x1-.087):
        m.bars((x,h0-.1,z0),(x,h1-.095,z1),.068,ink)
        m.bars((x,h0-.91,z0-.41 if z0>2 else z0),(x,h1-.094,z1-.08),.048,ink)
    m.bars((x0,h1-.09,z1),(x1,h1-.09,z1),.064,ink)
    f.k.spring([f(x0,h0,z0),f(x1,h0,z0),f(x1,h1,z1),f(x0,h1,z1)],
               2.45,4.26,push=4.16,name=name,use=[])


def street(w):
    k = w.k
    count = Counter()
    def label(part):
        count[part] += 1
        return 'old_'+part+str(count[part])

    def inside(p):
        return 110*1024<=p[0]<=265*1024 and 175*1024<=p[2]<=345*1024

    for row in np.frombuffer(k.sec[b'HOLD'],holds.HOLD):
        a,b = row['a'].astype(float),row['b'].astype(float)
        if not (inside(a) or inside((a+b)/2)):
            continue
        if row['kind']==holds.AWNING:
            d = row['room']*np.array([row['n'][0],0,row['n'][1]])
            k.spring([a,b,b-d,a-d],2.18,4.18,push=3.9,use=[],name=label('blind'))
        elif row['kind']==holds.BAR:
            p = (a+b)/2
            k.swing(p+100*Y,p,angle=68,flags=SOUND,use=[],name=label('grip'))
    for name,t in zip(w.names,k.things):
        p = t['p'].astype(float)
        if t['far']<=0 or not inside(p):
            continue
        a = int(t['yaw'])*math.pi/32768
        d = np.array([math.cos(a),0,math.sin(a)])
        n = np.cross(Y,d)
        scale = int(t['scale'])/4096
        if name.startswith('roof_roll_'):
            # Same two shop angles and signed adjustment as fit_roofs.
            size,deg = map(int,name.split('_')[-2:])
            tilt = (int(t['seed'])>>24 ^ 128)-128
            pitch = math.radians(deg)+math.atan(tilt/256)
            if size*scale>=3.3 and .16<pitch<.78:
                tangent = d*math.cos(pitch)+Y*math.sin(pitch)
                centre = p+M*scale*.11*(Y*math.cos(pitch)-d*math.sin(pitch))
                r = tangent*M*(size*scale/2-.06)
                k.chute([centre+r,centre-r],.13,stand=True,flags=WET,speed=6.8,end=4.2,
                        use=[],name=label('verge'))
        elif name=='fountain':
            # Leave a break at each quarter for a leap to the next length.
            for j in range(4):
                rim = [p+scale*np.array([2135*math.cos(b),420,2135*math.sin(b)])
                       for b in np.linspace(j*math.pi/2+.035,(j+1)*math.pi/2-.035,11)]
                k.chute(rim,.18,stand=True,flags=WET,speed=4.36,end=3.8,
                        use=[],name=label('rim'))
        elif name=='bench':
            back = p+scale*(420*Y-111*n)
            r = 305*scale*d
            w.grip(holds.BEAM,back-r,back+r,width=.065)
            k.chute([back-r,back+r],.065,stand=True,speed=3.86,end=3.3,
                    use=[],name=label('back'))
        elif name=='railing':
            r = 510*scale*d
            p += Y*416*scale
            w.grip(holds.BEAM,p-r,p+r,width=.085,flags=holds.SOUND)
            k.chute([p-r,p+r],.068,stand=True,flags=WET,speed=4.2,end=3.25,use=[],name=label('rail'))
        elif name in ('lamp_tall','lamp_old'):
            # The pivot is over the hand, not on the centre of the iron post.
            if name=='lamp_old':
                hands = [p+scale*(Y*1640+d*j) for j in (-190,190)]
            else:
                hands = [p+scale*(Y*3870+n*482)]
            for hand in hands:
                k.swing(hand+Y*100,hand,angle=57,use=[],flags=SOUND,name=label('lamp'))
        elif name.startswith('high_window_box.'):
            # Pairs of hot-dip brackets under the florist's boxes.
            f = Site(w,label('box'),p,math.degrees(a))
            f.planks((-.76,.015,.55),(.76,.015,.55),.25,.055,3)
            for x in (-.47,.47):
                f.m.bars((x,-.52,0),(x,-.065,.74),.045,ink)
                f.m.bars((x,-.065,0),(x,-.065,.78),.06,ink)
            f.hold(holds.LEDGE,(-.76,.015,.8),(.76,.015,.8),Z,2.2,holds.TOP)
        elif name.startswith(('high_clock.','high_fish.','high_pretzel.')):
            hand = p+M*scale*(.65*n+.28*Y)
            k.swing(hand+100*Y,hand,use=[],name=label('sign'))
    # Over the corner snug, east of the hanging sign and the baskets.
    i = k.find('shops2_pub_sign_7',[185.73*1024,3946,295.66*1024],1.2)[0]
    t = k.things[i]
    f = Site(w,'snug',t['p'],int(t['yaw'])*180/32768)
    blind(f,1.06,3.32,-.035,2.34,.73,.32,'old_snug',('fabric',rgb(132,61,62)))
    f.planks((.83,2.08,.419),(3.28,2.08,.419),.43,count=4)
    f.hold(holds.LEDGE,(.83,2.08,.85),(3.28,2.08,.85),Z,2.25,holds.TOP)
    for x in (1.22,2.88):
        f.m.bars((x,1.26,0),(x,1.98,.8),.066,ink)
        f.m.bars((x,1.976,-.04),(x,1.976,.84),.072,ink)
    print('street',dict(count))

