"""Bathing steps north of the pier and the keepers' narrow walk below it."""
from math import atan2, degrees
import numpy as np

import bodies
import holds
from joy_sea import Yard, M, X, Y, Z, green, cream, white, red, blue, iron, oak, sheet, gold, zinc
from toykit import WET, SOUND, rect


def pier(k):
    anchor, = k.near('pier.0.0',337.4,87.5,5)
    root = k.things['p'][anchor]
    y = Yard(k,Yard(k,root,-4).p(9.3,0,0),-4)
    m,p = y.m,y.p
    pool = -2560/M-y.origin[1]/M
    deck = pool+.44
    # Swimming enclosure open to the tide, with a ladder at each end.
    y.slab(62,-10,84,-7.2,deck,'planks',.23)
    for x in [62.42,67.8,73,78.3,83.58]:
        for z in [-7.57,-9.69]:
            y.post(x,z,pool-4.05,deck-.23,.26,green)
    for x in [63,83]:
        y.ladder(x,-10.19,pool-1.34,deck,-1)
    for a,b in [([62,deck,-10],[62,pool+.09,-23]),([62,pool+.09,-23],[84,pool+.09,-23]),
                ([84,pool+.09,-23],[84,deck,-10])]:
        m.bars(a,b,.036,iron)
        for j,c in enumerate(np.linspace(a,b,round(np.linalg.norm(np.subtract(b,a))/.87),endpoint=False)):
            m.lathe([(.055,-.1),(.13,-.03),(.13,.043),(.055,.1)],6,white if j%2 else red,c)
    # A short springboard on paired channels at each landing.
    for i,h in enumerate([1.08,2.18,3.36]):
        x = 66+i*5
        top = pool+h
        y.slab(x-.77,-9.43,x+.77,-7.58,top,blue)
        for f in [-1,1]:
            y.post(x+.52*f,-9.28,deck,top,.11,white)
            m.bars([x+f*.52,deck,-7.81],[x+f*.52,top-.16,-9.28],.088,green)
            m.bars([x+f*.4,top-.13,-9.4],[x+f*.4,top-.13,-10.61],.096,green)
        if i:
            y.ladder(x,-7.41,deck,top)
        k.spring([p(x+j*.49,top+.041,z) for j,z in [(-1,-9.41),(1,-9.41),(1,-12.4),(-1,-12.4)]],
                 throw=1.3+i*.38,high=2.7+i*.45,push=4.2,name='sea_board%d'%i,style='mattress')
    # The old rail at the top of the shute stays intact. Start from its top.
    line = [p(80,h,z) for h,z in [(1.14,-5.46),(.76,-6.6),(-2.86,-10.94),
                                      (-4.68,-13.4),(-5.75,-15.21),(-6.14,-17.09)]]
    k.chute(line,.54,name='sea_baths',flags=WET,use=[])
    for i,(a,b) in enumerate(zip(line,line[1:])):
        a,b = [((q-y.origin)@y.axes.T)/M for q in [a,b]]
        m.bars(a-Y*.066,b-Y*.066,1.14,zinc,.136,caps=True)
        for f in [-1,1]:
            m.bars(a+X*.55*f+Y*.08,b+X*.55*f+Y*.08,.065,blue,.28,caps=True)
            if i in (1,3):
                y.post(a[0]+f*.52,a[2],pool-4.05,a[1]-.06,.107,white)
    # Two access spurs run between bents, on the open side of the iron walk.
    y.save('baths',far=230)
    y = Yard(k,root,-4)
    m,p = y.m,y.p
    for x in (73.4,101.3):
        y.slab(x-.52,-6.54,x+.52,.68,-3.04,'planks',.12)
        for z in (-4.8,-2.35,.03):
            m.bars([x-2.3,-3.23,z],[x+2.35,-3.23,z],.153,green,.18)
        y.slab(x-1.14,-7.37,x+1.14,-6.51,-3.04)
        if x<80:
            y.ladder(x,-7.53,deck,-3.04,-1)
            y.ladder(x,-5.75,-3.04,1.14,-1)
        else:
            foot = p(x,deck,-8.52)
            k.lift([(*foot,0),(*p(x,-3.04,-8.52),2.3),(*p(x,1.07,-8.52),5)],
                   length=1.32,width=1.09,yaw=94,rail=0,name='sea_davit',style='cradle')
            y.slab(x-1.38,-7.49,x+1.38,-5.45,1.06,green)
            for f in (-1,1):
                y.post(x+1.51*f,-6.28,pool-4,3.97,.151,green)
                m.bars([x+1.51*f,3.82,-6.28],[x+1.51*f,3.82,-9],.185,white,caps=True)
                m.bars([x+1.51*f,3.74,-8.51],[x+1.51*f,deck,-8.51],.029,'steel')
            # Someone has kept a set of brass bells out of the spray.
            for j in range(5):
                u = x-1.24+j*.28
                m.bars([u,-.055,-5.01],[u,-.91-j*.07,-5.01],.017,'steel')
                m.lathe([(.125,-.14),(.085,-.1),(.058,.013),(.012,.034)],8,gold,(u,-.91-j*.07,-5.01))
    for x in np.arange(6,188,4.65):
        k.hold(p(x-2.32,-3.04,.65),p(x+2.32,-3.04,.65),holds.LEDGE,-y.axes[2,::2],2.14,holds.TOP|holds.WET)
        k.hold(p(x-2.32,-2.11,1.67),p(x+2.32,-2.11,1.67),holds.BEAM,width=.077)
    y.save('davit',far=185)
    k.gap('sea_second_bell','Second Bell','두 번째 종', [p(73.4,-3.04,0),p(83,-3.04,1.19),
          p(101.3,-3.04,0),p(101.3,1.06,-6.25)],seconds=29,radius=1.52)
    k.gap('sea_deep_end','No Running','뛰지 마시오',[p(85.3,pool+3.36,-11),p(85.3,pool,-15)],seconds=4,radius=2)
    k.gap('sea_mat','Bring Your Own Mat','깔개는 각자 지참',[p(101.3,1.06,-6.25),p(105,0,0),
          p(113,0,6.6)],seconds=12,radius=2.6)


def chairs(k,foot,i):
    y = Yard(k,foot)
    m = y.m
    for j in range(5):
        for f in (-1,1):
            h = .09+j*.141
            m.bars([-.77,h,.68*f],[.77,h,.68*f],.057,oak,.084,caps=True)
            m.bars([-.69,h+.046,.69*f],[.69,h+.046,.69*f],.042,cream)
            m.bars([.73*f,h,-.64],[.73*f,h,.64],.072,oak)
        m.box(-.71,h-.028,-.64,.71,h+.024,.64,(green,white,blue,red,sheet)[j])
    y.slab(-.76,-.65,.76,.65,.62,'wood',.69)
    for j in range(4):
        x = -.9+.6*j
        y.post(x,1.1,y.ground(x,1.1)-.05,1.28,.052,oak)
        if j:
            m.box(x-.6,.06,1.088,x,1.18,1.112,(sheet,blue,white,red)[j])
    k.wall(y.p(-.9,1.18,1.1),y.p(.9,1.18,1.1),.035,1.12,16)
    y.save('chairs%d'%i,far=76)
    k.spring(rect(foot+.74*M*Y,1.51,1.34),give=.105,throw=1.83,high=3.69,push=3.5,
             name='sea_canvas%d'%i,style='net')


def front(k):
    # The white cap follows the sea wall. Split only where the survey found openings.
    walls = np.frombuffer(k.sec[b'WALL'],bodies.WALL)
    runs = []
    for a,b,w,lo,hi,mat in walls:
        if mat!=11 or abs(w-.039*M)>.12 or not (329<a[0]/1024<351 and 0<a[1]/1024<131):
            continue
        if not runs or np.linalg.norm(runs[-1][-1][[0,2]]-a)>5:
            runs.append([np.array([a[0],hi,a[1]])])
        runs[-1].append(np.array([b[0],lo+1.03*M,b[1]]))
    for i,run in enumerate(runs):
        if len(run)>2:
            k.chute(run,.098,stand=True,speed=6.6,friction=.03,flags=WET,name='sea_cap%d'%i,use=[])
    huts = np.flatnonzero(np.char.startswith(k.labels,'prom_hut') & (k.things['far']>0))
    row = k.things[huts]
    row = row[np.argsort(row['p'][:,2])]
    for i,t in enumerate(row):
        y = Yard(k,t['p'],float(t['yaw'])*180/32768)
        k.hold(y.p(0,3.012,-1.33),y.p(0,3.012,1.33),holds.BEAM,width=.18)
        k.hold(y.p(-1.19,2.36,1.32),y.p(-1.19,2.36,-1.32),holds.LEDGE,-y.axes[0,::2],2.1,holds.TOP)
    for i,(a,b) in enumerate([(0,3),(4,7),(8,11),(12,13)]):
        if b>=len(row):
            break
        a,b = row[a],row[b]
        y = Yard(k,a['p'],float(a['yaw'])*180/32768)
        end = (b['p']-a['p'])@y.axes.T/M
        y.post(0,-1.03,2.99,5.59,.093,green)
        y.post(end[0],end[2]-1.03,end[1]+2.95,end[1]+4.23,.093,green)
        y.cable((0,5.52,-1.03),end+[0,4.16,-1.03],bunting=True)
        y.save('pennants%d'%i)
        u,v = a['p'][::2]/1024
        foot = k.where(u-1.12,v)
        chairs(k,foot,i)
        if i==1:
            k.gap('sea_deckchair','Two Bob Deposit','보증금 두 실링',
                  [foot+.74*M*Y,y.p(0,3.012,0),b['p']+Y*3.012*M],seconds=9,radius=1.42)
    # Pick up all existing shop canvas by the measured front edge and depth.
    for i,r in enumerate(np.frombuffer(k.sec[b'HOLD'],holds.HOLD)):
        a,b = r['a'],r['b']
        if r['kind']!=holds.AWNING or not (295<a[0]/1024<445 and a[2]<170*1024):
            continue
        d = np.array([r['n'][0],0,r['n'][1]])*r['room']
        name = 'sea_shop%d'%round(a[2])
        if name not in k.rows:
            k.spring([a,b,b-d,a-d],name=name,use=[])


def side_streets(k):
    # Fixed caps only. Breakable light standards and loose seats can disappear.
    for i in np.flatnonzero(np.isin(k.labels,['bollard_quay','print2_cable_cab','nod_guest_house'])):
        t = k.things[i]
        u,v = t['p'][::2]/1024
        if t['far']<=0 or not (295<u<445 and 0<v<170):
            continue
        y = Yard(k,t['p'],float(t['yaw'])*180/32768)
        p = y.p
        if k.labels[i]=='bollard_quay':
            k.hold(p(-.21,290/M,0),p(.21,290/M,0),holds.BEAM,width=.38,flags=holds.WET|holds.SOUND)
        elif k.labels[i]=='print2_cable_cab':
            k.hold(p(-.48,1.215,0),p(.48,1.215,0),holds.BEAM,width=.4,flags=holds.WET|holds.SOUND)
        else:
            k.hold(p(-11.55,2.9,-.50),p(-9.15,2.9,-.50),holds.BEAM,width=.24)
            k.hold(p(-11.1,3.55,-6.2),p(11.1,3.55,-6.2),holds.BEAM,width=.22)
            for j in range(7):
                x = (j-3)*3.1
                k.hold(p(x-1.55,2.63,-3.15),p(x+1.55,2.63,-3.15),holds.LEDGE,
                       y.axes[2,::2],2.8,holds.TOP|holds.WET)
                k.chute([p(x,3.55,-6.2),p(x,2.63,-3.15)],1.55,stand=True,
                        name='sea_felt%d'%j,flags=WET,use=[])
    # A folding canvas over the two cups of tea. The feet stand behind the table.
    for i in k.near('street_loose_table',317.24,51.71,1.4):
        t = k.things[i]
        y = Yard(k,t['p'],float(t['yaw'])*180/32768)
        for x in (-.94,.94):
            y.post(x,.58,y.ground(x,.58)-.04,2.61,.044,green)
            y.m.bars([x,2.59,.58],[x,2.36,-.91],.053,green)
            y.m.bars([x,1.79,.58],[x,2.43,-.51],.042,cream)
        k.spring([y.p(x,h,z) for x,h,z in [(-1,2.63,.61),(1,2.63,.61),(1,2.4,-.93),(-1,2.4,-.93)]],
                 throw=1.9,high=3.85,style='awning',name='sea_tea')
        y.save('tea')
    # The last collection of tied laundry sacks beside the bin at the corner.
    for i in k.near('wheelie',317.63,64.45,1.2):
        u,v = k.things['p'][i,::2]/1024
        y = Yard(k,k.where(u,v-.82))
        for j in range(3):
            z = -.59+j*.59
            h = y.ground(0,z)
            with y.m.at(0,h,z,turn=13*j):
                y.m.lathe([(.22,-.06),(.34,.16),(.33,.44),(.07,.61),(.115,.68)],8,sheet if j==1 else white)
                y.m.lathe([(.078,.59),(.078,.63)],8,green)
                y.m.lathe([(.339,.24),(.337,.31)],8,blue)
        k.soft(y.p(-.34,-.08,-.89),y.p(.34,.57,.89),depth=.23,stuff=2,name='sea_sacks',use=[])
        y.save('sacks',far=70)

