"""Wedding week. The flags come down only after the last delivery."""
import math
from joy_old import Site, X, Y, Z, M, ink, ox, cloth, cord, rgb, holds, np
from toykit import WET, SOUND, rect


def flags(f,h):
    # Ladder from the ridge to the lantern's outside maintenance walk.
    f.ladder(7.84,26.68,41.66,1.02)
    m = f.m
    for y in np.arange(27.7,41,2.45):
        m.bars((7.84,y,1.02),(8.95,y,1.02),.069,'steel')
    path = [np.array(p) for p in [(7.84,41.66,.92),(7.84,41.66,-2.81),(11.7,41.66,-6.66),
                                   (17.3,41.66,-6.66),(21.16,41.66,-2.81),(21.16,41.66,1)]]
    for a,b in zip(path,path[1:]):
        f.planks(a,b,.585)
        f.hold(holds.BEAM,a,b,width=1.17)
        m.bars(a-.15*Y,b-.15*Y,.11,ink)
        for t in (.12,.88):
            pt = a+(b-a)*t
            m.bars(pt-.15*Y,pt*.83+np.array([14.5,32,0])*.17,.084,'steel')
    # The steel messenger takes a standing slide too. The matching hand
    # holds are short enough to appear in the neighbouring climb cells.
    a,b = f(21.16,41.66,1),h(-7.2,26.2,4)
    k = f.k
    span = np.linalg.norm(b-a)/M
    print('bunting',round(span,2))
    f.work.grip(holds.LINE,a,b,flags=holds.SOUND)
    k.chute([a,b],.088,speed=5.42,end=5.4,friction=.032,stand=True,use=[],name='old_wedding')
    count = math.ceil(span/15)
    for j in range(count):
        start = a+(b-a)*j/count
        v = (b-a)/count/M
        q = Site(f.work,'flags_'+str(j),start)
        v = v@q.axes.T
        q.m.tube([-.064*Y,v-.064*Y],.059,'steel',7)
        q.m.tube([-.064*Y,v/40-.064*Y],.081,cord,7)
        for i in range(11):
            c = v*((i+.5)/11)-.103*Y
            p = v*.018
            q.m.poly([c-p,c+p,c-.57*Y+.15*Z],(ox,cloth,ink,cloth)[(i+j)%4])
            q.m.poly([c+p,c-p,c-.57*Y+.15*Z],(ox,cloth,ink,cloth)[(i+j)%4])
    for x in (-8.53,-5.78):
        h.m.bars((x,7.36,4),(-7.2,26.14,4),.115,ink)
        h.m.bars((x,11.1,4),(-3.03,18.45,2),.064,'steel')
    h.m.tube([(-7.2,26.14,4),(-2.45,20.34,1.91)],.028,'metal')
    # Service steps down the backstay, clear of the lantern. The rider can
    # run straight off the wire or drop to the first shelf to get her feet.
    h.planks((-7.78,22.52,4),(-4.14,22.52,4),.73)
    h.planks((-4.18,20.31,5.01),(-1.42,20.31,5.01),.73)
    h.m.bars((-7.88,20.27,4),(-6.5,20.27,4),.119,ink)
    h.m.bars((-7.26,20.27,4),(-7.26,22.46,4),.089,ink)
    for j in (-1,1):
        v = 4+j*.61
        h.m.bars((-7.28,20.27,v),(-4.21,22.4,v),.079,ink)
        h.m.bars((-7.28,20.27,v),(-7.28,20.27,4),.079,ink)
        h.m.bars((-7.76,22.4,v),(-4.16,22.4,v),.091,ink)
        h.m.bars((-3.92,18.12,4),(-3.92,20.2,v+1),.09,ink)
        h.m.bars((-1.53,17.06,v+1),(-1.53,20.2,v+1),.09,ink)
        h.m.bars((-4.18,20.18,v+1),(-1.46,20.18,v+1),.091,ink)
    k.gap('old_confetti','Confetti by the Yard','색종이는 야드 단위로',
          [a,(a+b)/2,b,h(0,18.25,5.8)],32,radius=2.42)


def hall(h):
    m,k = h.m,h.k
    for j in (-1,1):
        h.deck((0,18.17,3.55*j),(0,18.17,26*j),.38)
        m.bars((0,18.105,3.55*j),(0,18.105,26*j),.76,ink,.13,caps=True)
        h.hold(holds.BEAM,(0,18.17,3.55*j),(0,18.17,26*j),width=.76)
        # A narrow catwalk skirts the lantern. The flashing never crosses glass.
        for x in (-4,4):
            h.planks((x,18.17,-4*j),(x,18.17,0),.43,count=3)
            m.bars((x,18.04,4*j),(x,13.38,4*j),.08,'steel')
        h.planks((-4.4,18.17,4*j),(4.4,18.17,4*j),.43,count=3)
        for x in (-1,1):
            # The iron ribs and glazing run in two pitches on each side.
            for l,r,y0,y1 in ((0,6.6,16.2,11.6),(6.6,16,7.4,7)):
                h.deck((l*x,y0,0),(r*x,y1,0),29.2,0)
    # A load of bananas out of the narrow side lane, clear of both entrances.
    x,z = -18.7,18.35
    y = h.ground(x,z)+.19
    k.lift([(*h(x,y,z),0),(*h(x,18.17,z),8.8)],length=.86,width=.74,
           rail=.75,yaw=90-h.angle,dwell=2,style='truck',name='old_bananas',hour=(5,18))
    for v in (z-.89,z+.89):
        m.bars((x,y-.25,v),(x,20.37,v),.11,ink)
        h.wall((x-.05,0,v),(x+.05,0,v),.054,y-.25,20.37)
        for l in (5.4,7.2,18.03):
            m.bars((x,l,v),(-15.91,l,v),.083,'steel')
    m.bars((x,20.3,z-1.03),(x,20.3,z+1.03),.21,ox)
    h.planks((-17.84,18.17,z),(-.36,18.17,z),.68)
    for a in (-15.85,-10,-6.6,-2.35):
        for v in (z-.56,z+.56):
            b = 7.12 if a<-6.7 else 16.2+.696*a
            m.bars((a,b,v),(a,18.05,v),.087,ink)
            m.bars((a,16.1,v),(a+1.6,18.04,v),.075,'steel')
    h.ladder(-16.3,7.06,18.17,z+.8)
    for i in range(3):
        u,v = -17.13,15.02+i*.76
        with m.at(u,0,v):
            m.box(-.42,0,-.33,.42,.48,.33,'boards')
            for d in (-.32,.32):
                m.box(-.42,.49,d-.02,.42,.61,d+.02,'wood')
            for j in range(6):
                a = j*.119-.29
                m.tube([(a,.61,-.25),(a,.52,0),(a,.56,.17),(a,.66,.23)],.055,('gloss',rgb(215,178,63)),6)
        h.wall((u-.42,0,v),(u+.42,0,v),.33,0,.59)
    # One fallen bunch has a price card and a tiny umbrella of its own.
    with m.at(3.96,18.17,-2.6):
        m.tube([(0,0,0),(0,.61,0)],.014,'steel')
        m.lathe([(.4,.51),(.34,.58),(.04,.69)],10,ox)
        for j in range(4):
            m.tube([(j*.08-.1,.14,-.2),(j*.08-.12,.06,0),(j*.08-.09,.16,.24)],.045,('gloss',rgb(223,193,78)))
        m.box(-.31,0,.13,-.16,.16,.15,'poster')
    # New striped covers, on the slope of the old shop blinds.
    for side in (-1,1):
        for i in range(12):
            z0 = (i-5.5)*47.6/12
            for j in range(9):
                l,r = z0-1.58+3.16*np.array([j,j+1])/9
                tint = ('fabric',rgb(*[(62,96,87),(131,69,59),(67,82,108)][i%3]))
                shade = tint if j%2==0 else cloth
                a,b = np.array([side*16.02,3.55,l]),np.array([side*17.7,3.15,l])
                d = Z*(r-l)
                m.quads([[a,a+d,b+d,b],[b,b+d,b+d-.13*Y,b-.13*Y]],shade,two=True)
            for z1 in (z0-1.48,z0+1.48):
                m.bars((16*side,2.92,z1),(17.68*side,3.06,z1),.048,ink)
            m.bars((17.66*side,3.064,z0-1.6),(17.66*side,3.064,z0+1.6),.045,ink)
            p = [h(x*side,y,z0+dz) for x,y,dz in
                 [(16.02,3.55,-1.58),(16.02,3.55,1.58),(17.7,3.15,1.58),(17.7,3.15,-1.58)]]
            k.spring(p,2.35,4.45,push=3.67,use=[],name='old_arch_%d_%d'%(side+1,i))
    k.gap('old_bunch','Yes, We Have Some','바나나 있습니다',
          [h(x,y,z),h(x,18.17,z),h(-9,18.17,z),h(0,18.17,z)],20,radius=1.3)
    k.gap('old_glass','People in Glass Houses','유리 지붕 위의 사람들',
          [h(0,18.17,22),h(0,18.17,5),h(-4,18.17,0),h(0,18.17,-5),h(0,18.17,-22)],21,radius=1.26)

