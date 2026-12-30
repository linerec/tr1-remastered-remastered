"""The night guard's greatcoat. Open neck and hem, with lining inside both."""
from math import sin, cos, pi
from kit import Mesh, TAU, WOOL, NAVY, EDGE, INK, GOLD, DARK, WET, LEATHER

# bottom to top, half-width and half-depth
CUT = [(.165,.32,.245),(.184,.316,.24),(.25,.309,.228),(.41,.289,.203),
       (.58,.258,.189),(.76,.231,.175),(.945,.196,.156),(1.03,.187,.148),
       (1.11,.194,.152),(1.24,.214,.161),(1.365,.241,.159),(1.421,.256,.139),
       (1.472,.221,.116),(1.496,.128,.10),(1.535,.12,.101),(1.579,.124,.11)]


def coat(m, dye=NAVY):
    old = None
    for j,(y,w,d) in enumerate(CUT):
        row = []
        for i in range(49):
            u = i/48
            a = .022+u*(TAU-.044)
            k = max(0,1-y)
            crease = (.026+.095*k)*(sin(11*a+1.5*y)+.43*sin(19*a-y*3)+.27*cos(6*a+y*11))
            front = cos(a)
            vy = y + (.018*sin(5*a)+.015*cos(9*a)+.006*sin(21*a))*k*k
            if j>=11:
                vy -= max(0,front)**7*(y-1.42)*.88
            x = w*sin(a)*(1+crease)-.013
            z = d*front*(1+crease)-.012
            if j<6:
                bone = (30 if x>0 else 31,0,max(0,(y-.35)/.55))
            else:
                bone = (0,3,min(1,(y-.945)/.33))
            row.append(m.pt((x,vy,z),dye,bone,(u*2,y)))
        if old:
            m.join(old,row,False)
        old = row
    # Return the cloth over the edge. The neck is a well, empty to the armpits.
    for h,w,d in [(1.573,.113,.098),(1.48,.106,.09),(1.264,.139,.108)]:
        row = [m.pt((w*sin(i*TAU/48)-.013,h-max(0,cos(i*TAU/48))**7*max(0,h-1.42)*.88,
                     d*cos(i*TAU/48)-.012),DARK,3) for i in range(49)]
        m.join(old,row,False)
        old = row
    m.oval((-.014,1.30,-.01),(.142,.025,.108),DARK,3)
    for s in (-1,1):
        # Folded, notched lapels, rolled piping, shoulder boards.
        def at(x,y,z):
            return (x*s-.013,y,z)
        fold = [at(.009,1.229,.163),at(.168,1.36,.124),at(.121,1.39,.136),
                at(.181,1.415,.101),at(.116,1.535,.042),at(.092,1.468,.092)]
        hub = m.pt(at(.082,1.378,.177),dye,3,(.5,.5))
        tips = [m.pt(p,dye,3,(p[0]*3,p[1]*3)) for p in fold]
        for a,b in zip(tips,tips[1:]+tips[:1]):
            m.tri(hub,a,b)
        m.tube(fold+[fold[0]],.0038,EDGE,3)
        m.tube([at(.125,1.5,.007),at(.222,1.474,.002)],.019,dye,3,8)
        m.oval(at(.137,1.515,.007),(.012,.007,.012),GOLD,3)
        for y,z,b in [(1.211,.154,3),(1.082,.14,(0,3,.42)),(.955,.146,0),(.826,.157,0)]:
            m.oval(at(.079,y,z),(.021,.021,.009),INK,b)
            m.oval(at(.079,y,z+.008),(.017,.017,.012),GOLD,b)
        m.patch([[at(.105,.735,.161),at(.217,.8,.061)],
                 [at(.105,.799,.158),at(.217,.861,.060)]],dye,0)
        m.tube([at(.105,.799,.159),at(.217,.861,.061)],.005,EDGE,0)
        sleeve(m,s,dye)
    m.tube([(-.147,1.006,-.131),(-.021,1.012,-.174),(.13,1.006,-.133)],.021,dye,1,8)
    for x in (-.145,.128):
        m.oval((x,1.01,-.142),(.016,.016,.008),GOLD,1)
    cap(m,dye)


def sleeve(m,s,dye):
    arm = 7 if s>0 else 15
    def sleeve_bone(p):
        return (arm,arm+1,min(1,max(0,(1.195-p[1])*8)))
    def girth(y):
        return (.21+(.067*(1.43-y)/.57))*s-.012
    def ring(y,r):
        return girth(y),y,-.055+abs(y-1.15)*.23,r,r*1.08
    m.rings([ring(y,r) for y,r in [(.849,.077),(.863,.078),(.947,.071),(.97,.081),
             (1.039,.076),(1.094,.079),(1.122,.072),(1.147,.084),(1.167,.075),(1.26,.083),
             (1.371,.09),(1.426,.074),(1.456,.038),(1.459,.012)]],dye,sleeve_bone,16)
    for y in (.858,.947):
        m.rings([ring(y,.08),ring(y+.007,.08)],EDGE,arm+1)
    m.oval((girth(.9)+s*.077,.9,.008),(.009,.013,.013),GOLD,arm+1)
    wrist = arm+2
    x = s*.27-.013
    m.oval((x,.815,.032),(.049,.082,.041),INK,wrist)
    for i in range(4):
        z = -.004+.023*i
        m.tube([(x,.798,z),(x+s*.005,.75,z+.004),(x-s*.013,.706+abs(2-i)*.012,z+.011)],
               [.016,.014,.009],INK,wrist)
    m.tube([(x-.022*s,.823,.04),(x-.037*s,.781,.081),(x-.038*s,.754,.075)],.016,INK,wrist)
    for i in range(7):
        # UV length below the cuff, measured down in room space.
        for j in range(4):
            d=j*.175+.013*i
            a=x+s*(.025+.009*i)
            length=.064+.079*(.5+.5*sin(i*4.67+j))
            m.patch([[(a-.0016,.851,.023),(a+.0016,.851,.023)],
                     [(a-.001,.851,.024),(a+.001,.851,.024)]],WET,arm+1)
            for k in range(-4,0):
                v=m.v[k]
                m.v[k]=(*v[:3],i*.186+j*.078,-d-length*(k>=-2)-.01,*v[5:])
    for j in range(23):
        # Time offset and rate carried in the UVs of each bead.
        i = len(m.v)
        m.oval((x+s*(.06-.0056*j),.848,.013),(.0022,.031+.011*(j%4),.0022),WET,arm+1,5,3)
        for k in range(i,len(m.v)):
            row = m.v[k]
            m.v[k] = (*row[:3],j*.109+s*.18,1.62+j*.046,*row[5:])


def cap(m,dye):
    def band(lo,hi,r,t,mat):
        m.rings([(-.01,lo,.015,r,t),(-.01,hi,.015,r,t)],mat,5,24)
    band(1.703,1.753,.128,.135,INK)
    band(1.719,1.744,.13,.137,(87,35,31,WOOL))
    band(1.746,1.754,.131,.138,GOLD)
    m.rings([(-.01,1.75,.015,.13,.139),(-.01,1.798,.032,.168,.172),
             (-.01,1.815,.033,.166,.17),(-.01,1.832,.019,.115,.122),
             (-.01,1.836,.01,.001,.001)],dye,5,32)
    m.rings([(-.01,y,.032,.169,.173) for y in (1.797,1.804)],EDGE,5,32)
    m.oval((-.009,1.703,.146),(.123,.013,.087),INK,5,20)
    m.oval((-.009,1.708,.015),(.127,.003,.133),DARK,5)
    m.oval((-.009,1.762,.17),(.023,.024,.009),GOLD,5,14)
    m.tube([(-.08,1.73,.13),(-.01,1.721,.16),(.07,1.73,.13)],.006,INK,5)


def empty():
    m = Mesh()
    coat(m)
    for i in range(30):
        a=i*TAU/30
        j=len(m.v)
        m.oval((.31*sin(a),.17,.238*cos(a)),(.0018,.016,.0018),WET,30 if i<15 else 31,4,2)
        for k in range(j,len(m.v)):
            r=m.v[k]
            m.v[k]=(*r[:3],i*.328,3.2+i*.03,*r[5:])
    for x in (-.31,.31):
        for k in range(2):
            m.rings([(x,.005,0,.089+k*.047,.089+k*.047),(x,.006,0,.093+k*.047,.093+k*.047)],
                    (117,131,146,6),33,32)
    m.oval((0,0,0),(.021,.021,.007),GOLD,32,14)
    return m
