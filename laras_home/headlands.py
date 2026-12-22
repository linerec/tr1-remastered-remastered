"""Westborough's four country landmarks. Plan in sectors, Y in upward clicks.

Each site keeps its own pedestrian apron, sight line and collision footprint.
The existing portals, coastal path and five A37 approaches remain open.
"""
from math import cos, sin, tau, pi, hypot, floor, ceil
from random import Random

import numpy as np

import riverside as rv
import streetscape as st

SITES = {204: 'Wend Mill', 216: 'Pippin Fold', 230: 'Bellweather Point', 247: 'Northwatch'}


def hardstanding(room,x,z):
    # Change the surface itself. A decal over pasture still grows blades.
    if room==216 and -7<=x<-3 and 314<=z<320:
        return 'walk'
    if room==216 and -6<=x<-4 and 320<=z<323:
        return 'court'
    if room==230 and 147<=x<152 and 320<=z<329:
        return 'walk'
    if room==204 and -26<=x<-20 and 153<=z<159:
        return 'walk'
    if room==247 and 116<=x<118 and 471<=z<475:
        return 'asphalt'


def reserved(room, x, z):
    """Don't scatter trees or shrubs through a yard or across the approach."""
    return ((room == 204 and x > -30 and z < 161) or
            (room == 216 and z < 337) or
            (room == 230 and x > 142 and 315 < z < 335) or
            (room == 247 and 103 < x < 130 and z > 469))


def raise_floor(b, x, z, height):
    sec = rv.sector(b.r, x, z)
    assert sec[3] != -127 and sec[2] == 255 and height < 96
    sec[0], sec[3] = 0, 10-height


def mass(b, a, c, r, t, height):
    for x in range(a, r):
        for z in range(c, t):
            raise_floor(b, x, z, height)


def board(b, p, mat):
    st.face(b, p, mat)
    st.face(b, p[::-1], mat)


def triangle(b, a, c, d, mat):
    st.face(b, [a, c, d, d], mat)
    st.face(b, [d, c, a, a], mat)


def window(b, x, z, h, direction, w=1., tall=3.2, frame='white', panes='deep'):
    def slab(dx, width, y, k, depth, colour):
        b.box(x+dx, z+direction*depth, width, .039, h+y, h+k, colour)
    slab(0, w+.16, -.21, tall+.19, .022, 'iron')
    slab(0, w, 0, tall, .051, panes)
    for s in (-1, 0, 1):
        slab(s*w*.5, .049, -.1, tall+.12, .087, frame)
    for y in (0, tall*.55, tall):
        slab(0, w+.09, y-.075, y+.075, .093, frame)
    b.box(x, z+direction*.095, w+.26, .25, h-.22, h-.075, 'cap')


def door(b, x, z, h, sign):
    b.box(x, z+sign*.05, 1.19, .14, h, h+4.95, 'stone')
    b.box(x, z+sign*.13, 1., .051, h, h+4.62, 'green')
    for dx in (-.21, .21):
        for y, mat in ((.43, 'oak'), (2.56, 'glass')):
            b.box(x+dx, z+sign*.165, .34, .04, h+y, h+y+1.6, mat)
    b.box(x+.34, z+sign*.22, .088, .11, h+2, h+2.24, 'gold')
    b.box(x, z+sign*.22, 1.42, .46, h, h+.35, 'cap')


def gable(b, a, c, r, t, h, ridge, wall, roof='roof', over=.22):
    z = (c+t)/2
    for x in (a, r):
        triangle(b, (x,c,h), (x,z,ridge), (x,t,h), wall)
    for side in (-1,1):
        v = z+side*((t-c)/2+over)
        n = ceil((r-a)/1.65)
        for j in range(n):
            u = a-over+(r-a+2*over)*j/n
            w = a-over+(r-a+2*over)*(j+1)/n
            board(b, [(u,v,h-.19),(w,v,h-.19),(w,z,ridge),(u,z,ridge)], roof)
        b.box((a+r)/2,v,r-a+over*2+.14,.12,h-.43,h-.13,'iron')
        for x in (a-over, r+over):
            st.rod(b,(x,v,h-.26),(x,z,ridge+.08),.077,'bark')
    st.rod(b,(a-over,z,ridge),(r+over,z,ridge),.087,'cap')


def chimney(b, x, z, h):
    b.box(x,z,.63,.6,h-4,h+1.68,'brick')
    b.box(x,z,.74,.73,h+1.61,h+1.99,'cap')
    for s in (-.17,.17):
        st.turned(b,x+s,z,[(h+1.98,.115),(h+3,.115),(h+3.2,.142),(h+3.3,.14),
                          (h+3.3,.096),(h+3,.093)],'brick',10)


def path(b, points, width, material='court'):
    from downland import ribbon
    for (x,z),(u,v) in zip(points, points[1:]):
        ribbon(b,x,z,u,v,width,material,.087)


def beds(b, centres):
    from downland import ground
    rng=Random(463+b.ri)
    for x,z in centres:
        base=ground(x,z)
        for j in range(7):
            u=x+rng.uniform(-.48,.48)
            v=z+rng.uniform(-.26,.26)
            h=base+rng.uniform(.61,1.91)
            st.turned(b,u,v,[(base-.39,.175),(h-.26,.135),(h,0)],'hedge',5)
            for m in range(3):
                p=u+.097*cos(m*2.1)
                q=v+.097*sin(m*2.1)
                st.turned(b,p,q,[(h-.39,0),(h-.11,.092),(h+.07,0)],
                          ('scarlet','bulb','white','wine')[(m+j)%4],5)


def life_ring(b, x,z,h):
    st.pole(b,x,z,h-.58,h+3.7,.062,'white')
    def p(i):
        a=tau*i/24
        return x-.143,z+.431*cos(a),h+1.94+1.724*sin(a)
    for i in range(24):
        st.rod(b,p(i),p(i+1),.087,'white' if i%6<2 else 'scarlet',8)


def wet_paint(b,x,z):
    # Print each pad onto the seat boards, leaving the narrow gaps open.
    def pad(u,v,w,d,tilt=0):
        for j in range(4):
            edge=z-.144+.097*j
            for i in range(9):
                left=2*i/9-1
                right=left+2/9
                a=max(edge-.041,v+d*left)
                c=min(edge+.041,v+d*right)
                if c-a>.001:
                    half=w*(1-(left+1/9)**2)**.5
                    mid=u+tilt*(a+c-2*v)*.5
                    b.flat(mid-half,a,mid+half,c,.935,'scarlet',3)
    for sign in (-1,1):
        u=x+sign*.256
        pad(u,z+.055,.069,.077)
        for j,d in enumerate((.049,.056,.051,.037)):
            pad(u+sign*(j-1.5)*.036,z-.033-d,.013,d,-sign*(j-1.5)*.16)
        pad(u-sign*.087,z-.009,.017,.049,sign*.37)


def lighthouse(b):
    from downland import ground
    x,z=150.5,322.5
    # The keeper's house frames the tower across a lane, not on its axis.
    mass(b,147,326,152,329,9)
    b.box(149.5,327.5,5,3,-.3,6.28,'white')
    b.box(149.5,327.5,5.08,3.08,-.16,.72,'stone')
    gable(b,147,326,152,329,6.28,9.65,'white')
    chimney(b,147.55,327.5,9.42)
    chimney(b,151.55,327.5,9.42)
    for sign,wall in ((-1,326),(1,329)):
        for u in (148.02,150.98):
            window(b,u,wall,1.46,sign,.89,3.14,'green','glass')
        door(b,149.5,wall,0,sign)
        for u in (147.1,151.9):
            st.pole(b,u,wall+sign*.16,0,6.1,.04,'iron')
    mass(b,149,321,152,324,33)
    # Battered masonry shaft, projecting cornice, gallery and lantern.
    rings=[(-.4,1.65),(1.,1.65),(1.54,1.48),(10.8,1.32),(19.2,1.17),
           (26.4,1.05),(26.9,1.14),(27.35,1.35),(27.8,1.4),(28.1,1.4),(28.1,.94)]
    for i, mat in enumerate(('stone','cap','white','scarlet','white','cap','stone','white','iron','cap')):
        start=len(b.hd_faces)
        st.turned(b,x,z,rings[i:i+2],mat,32)
        if mat in ('white','scarlet'):
            # Rain streaks follow the shaft across paint boundaries.
            for j in range(32):
                def lime(k,y):
                    damp=1-.17*max(0,1-(y-1.5)*.18)
                    gain=(.76+.03*cos(k*pi/2)+.05*sin(k*5*pi/8))*damp
                    return (gain*.97,gain,gain*1.04)
                lo,hi=rings[i][0],rings[i+1][0]
                b.hd_faces[start+j]+=([lime(j,lo),lime(j,hi),lime(j+1,hi),lime(j+1,lo)],)
    for i in range(20):
        a=tau*i/20
        u,v=x+1.32*cos(a),z+1.32*sin(a)
        st.pole(b,u,v,28,30.18,.026,'iron',5)
        for h in (28.95,30.16):
            st.rod(b,(u,v,h),(x+1.32*cos(a+tau/20),z+1.32*sin(a+tau/20),h),.024,'iron',5)
        if i%2==0:
            st.rod(b,(x+cos(a),z+sin(a),25.2),(u,v,27.63),.039,'iron',6)
    for j,(h,r) in enumerate(((5,1.416),(13,1.27),(21,1.12))):
        for side in range(4):
            a=side*pi/2+j*.56
            def panel(radius,w,f,k,mat):
                def p(s,y):
                    return x+radius*cos(a)-s*sin(a),z+radius*sin(a)+s*cos(a),y
                board(b,[p(-w,f),p(w,f),p(w,k),p(-w,k)],mat)
            panel(r+.034,.205,h-.25,h+2.7,'cap')
            panel(r+.052,.136,h,h+2.54,'iron')
            panel(r+.061,.127,h+1.42,h+1.55,'white')
    st.turned(b,x,z,[(28,.93),(28.75,.93),(28.84,.83)],'iron',24)
    for h in (28.83,29.31,29.81,30.31,30.81,31.31,31.81,32.31):
        st.turned(b,x,z,[(h,.78),(h+.49,.775)],'bulb' if 29<h<32 else 'gold',24)
    for i in range(12):
        a=tau*i/12
        u,v=x+.834*cos(a),z+.834*sin(a)
        st.pole(b,u,v,28.73,32.82,.039,'iron',6)
        st.rod(b,(u,v,29),(x+.83*cos(a+pi/6),z+.83*sin(a+pi/6),32.57),.015,'iron',5)
    st.turned(b,x,z,[(32.61,.83),(32.75,1.04),(33.11,1.04),(33.75,.87),
                     (34.45,.46),(34.66,.13),(35.45,.05),(35.7,0)],'iron',24)
    st.pole(b,x,z,35.3,36.63,.027,'gold')
    door(b,x,z-1.41,0,-1)
    # Two entrances, one facing the junction and another from the south.
    path(b,[(145.5,324.7),(147,324.7),(149.5,325),(149.5,326)],.49)
    path(b,[(147,324.7),(147.8,322.5),(148.5,320.13),(150.5,320.13),(150.5,321)],.34)
    for j in range(28):
        v=318.65+.5*j
        if 323.35<v<325.85: continue
        u=146.98+.23*cos(v*1.12)
        top=ground(u,v)+1.15+.12*sin(v*4)
        b.box(u,v,.31,.53,top-2.2,top,'stone','cap')
    for v in (323.46,325.82):
        b.box(146.95,v,.47,.47,-.1,2.47,'crag','cap')
        for h in (.41,1.66):
            st.rod(b,(147,v,h),(148.08,v,h),.044,'oak')
        st.rod(b,(147,v,.41),(148.08,v,1.66),.04,'oak')
        st.pole(b,148.08,v,0,1.86,.045,'oak')
    # Windbreak behind the keeper's low garden wall.
    from estate_links import trees
    for u,v,size in ((148.5,331.5,1.43),(151.5,332.5,1.83),(152.5,318.5,1.29)):
        h=ground(u,v)
        trees(b,b.tree,[(u,v,h,size)])
        raise_floor(b,floor(u),floor(v),ceil(h)+7)
    for j in range(19):
        v=329.49+j*.19
        u=147.45+.15*sin(j)
        h=ground(u,v)
        st.turned(b,u,v,[(h-.3,.23),(h+1.15,.28),(h+2+.39*sin(j),.09)],'hedge',6)
    life_ring(b,146.69,322.82,.42)
    # A fresh smear across the lower grab line, on the road side.
    for i in range(32):
        def rope(k):
            a=tau*k/32
            r=.535+.022*sin(4*a)
            return 146.49,322.82+r*cos(a),2.36+4*r*sin(a)
        stained=22<=i<=25
        st.rod(b,rope(i),rope(i+1),.029 if stained else .019,'scarlet' if stained else 'gold',6)
        if i%8==0:
            a=tau*i/32
            st.rod(b,rope(i),(146.55,322.82+.43*cos(a),2.36+1.72*sin(a)),.025,'gold',6)
    st.bench(b,152.6,325.33)
    wet_paint(b,152.6,325.33)
    beds(b,[(147.76,325.62),(150.96,325.57),(146.43,320.64),(146.43,321.7),(152.31,327.22)])

# Type 7 carries an animation clock even when Rough Rock is off. The
# negative speed tags match wide_tex.h. Keep every weight zero so older
# renderers display the intact, stationary structure with no wind offsets.
WHEEL = -721
DISH = -722


def rotor(b, grid, first, tag, centre):
    """Separate a rigid part from the stationary mesh, preserving its UVs."""
    assert tag in (WHEEL, DISH) and b.hd_mode
    faces=b.hd_faces[first:]
    del b.hd_faces[first:]
    v=b.shade(faces,grid)[0]
    assert len(v)>0 and not v['p'][:,3].any()
    tri=np.arange(len(v)).reshape(-1,4)[:,[0,1,2,0,2,3]].ravel()
    b.extra.append((7,(.5,tag,*centre),v,tri))


def duplicate_reading(b,x,z,h):
    # The clerk wrote the same "7/1" twice on the wide black iron hoop.
    # Project the individual chalk strokes around its curvature.
    st.turned(b,x,z,[(h+.77,.207),(h+.79,.216),(h+1.33,.216),(h+1.35,.185)],'iron',24)
    for row in (0,1):
        def mark(u,v):
            a=u/.221+.01*row
            return x-.221*sin(a),z+.221*cos(a),h+1.095-.226*row+v
        for a,c in (((-.104,.174),(-.043,.174)),((-.043,.174),(-.082,0)),
                    ((-.024,-.016),(.018,.189)),((.051,.119),(.078,.169)),((.078,.169),(.078,0))):
            st.rod(b,mark(*a),mark(*c),.007,'white',5)


def mill(b,grid):
    from downland import ground
    # Mill race follows the bank. The axle emerges through the western gable.
    mass(b,-26,153,-20,157,14)
    b.box(-23,155,6,4,-.36,9.33,'stone')
    b.box(-23,155,6.12,4.1,-.42,3.58,'wetrock')
    gable(b,-26,153,-20,157,9.33,14,'stone')
    chimney(b,-20.83,155,13.9)
    for sign,wall in ((-1,153),(1,157)):
        for x in (-24.81,-21.19):
            window(b,x,wall,4.3,sign,1.28,3.6,'oak','glass')
        door(b,-23,wall,.47,sign)
        for x in (-24.54,-21.5):
            v=155+1.4*sign
            b.box(x,v,1.02,1.07,9.02,12.4,'brick2')
            gable(b,x-.51,v-.54,x+.51,v+.54,12.4,13.55,'stone','roof',.1)
            window(b,x,v+.54*sign,10.36,sign,.65,1.77,'oak','deep')
    for sign in (-1,1):
        b.box(-23,155+sign*2.11,6.3,.13,8.67,9.13,'bark')
    x,z,h=-26.62,154.8,8.15
    first=len(b.hd_faces)
    def polar(side,i,r):
        a=tau*i/32
        return (x+side,z+r*cos(a),h+r*4*sin(a))
    for s in (-.42,.42):
        for i in range(32):
            board(b,[polar(s,i,1.54),polar(s,i+1,1.54),polar(s,i+1,1.84),polar(s,i,1.84)],'bark')
            st.rod(b,polar(s,i,1.87),polar(s,i+1,1.87),.054,'iron',6)
        for i in range(0,32,2):
            st.rod(b,polar(s,i,0),polar(s,i,1.7),.075,'bark' if i==0 else 'oak',6)
            if i==0:
                # Brass strap on the repaired spoke gives an unambiguous phase.
                st.rod(b,polar(s,i,1.18),polar(s,i,1.32),.094,'gold',8)
            st.rod(b,polar(s-.076,i,1.7),polar(s+.076,i,1.7),.054,'gold',7)
    for i in range(32):
        board(b,[polar(-.45,i,1.54),polar(.45,i,1.54),
                 polar(.45,i+.38,1.92),polar(-.45,i+.38,1.92)],'oak')
    st.rod(b,(x-1.1,z,h),(x+.81,z,h),.27,'iron',16)
    st.rod(b,(x-.91,z,h),(x+.29,z,h),.43,'bark',16)
    rotor(b,grid,first,WHEEL,(2560-256*h,1024*z-b.r.z))
    b.box(x-1.02,z,.38,.87,1.63,7.67,'stone','cap')
    for u in (-27.46,-26.1):
        b.box(u,154.72,.21,5.13,-.24,3.28,'wetrock','cap')
    for i in range(10):
        v=152.27+i*.49
        b.flat(-27.36,v,-26.16,v+.5,2.25,'sea')
    mass(b,-27,154,-26,156,12)
    # Loading jib above the river door. Keep the centre bay clear.
    b.box(-23,158.24,.17,2.56,8.05,8.51,'oak')
    st.rod(b,(-23,157.14,6.21),(-23,159.13,8.17),.069,'bark')
    st.rod(b,(-23.13,159.25,7.96),(-22.87,159.25,7.96),.126,'iron',10)
    st.pole(b,-23,159.38,5.34,8,.021,'gold',5)
    for j in range(9):
        def hook(t):
            a=t*.53
            return -23.13+.13*cos(a),159.38,5.34-.52*sin(a)
        st.rod(b,hook(j),hook(j+1),.027,'iron',6)
    # Access apron with timber sleepers.
    for j in range(15):
        b.box(-23,157.12+.105*j,3.64,.099,-.16,1.06,'bark')
    for x0 in (-24.7,-21.31):
        for v in (157.23,158.47):
            st.pole(b,x0,v,-.11,3.75,.081,'oak')
        st.rod(b,(x0,157.23,3.47),(x0,158.47,3.47),.05,'oak')
    for u in (-24.22,-23.62,-22.07):
        st.cask(b,u,157.59,1.06)
    duplicate_reading(b,-23.62,157.59,1.06)
    path(b,[(-23,158.5),(-23,160.1),(-21.7,162)],.61)
    beds(b,[(-20.19,157.48),(-25.45,157.19),(-27.57,157.34)])
    for j in range(14):
        u=-28.32+j*.68
        for i in range(4):
            x0,v=u+.17*i,152.34+.21*cos(i+j)
            y=ground(x0,v)
            st.rod(b,(x0,v,y-.23),(x0+.13,v-.19,y+1.2+.7*sin(j+i)),.019,'green',4)


def orchard(b,tree):
    from downland import ground, near_road
    from estate_links import trees
    rng=Random(721)
    for x in (-15.5,-11.5,-.5,3.5,7.5):
        for z in (310.5,314.5,318.5,330.5,334.5):
            if near_road(x,z)<3.65: continue
            h=ground(x,z)
            trees(b,tree,[(x,z,h,rng.uniform(.98,1.32))])
            raise_floor(b,floor(x),floor(z),ceil(h)+7)
            for i in range(9):
                a=i*2.4+x
                u,v=x+.71*cos(a),z+.71*sin(a)
                y=h+rng.uniform(3.22,5.52)
                st.rod(b,(x,z,h+2.25),(u,v,y+.59),.023,'bark',5)
                st.pole(b,u,v,y+.39,y+.61,.009,'bark',4)
                st.turned(b,u,v,[(y,.018),(y+.13,.069),(y+.31,.079),(y+.42,.013)],
                          ('gold','wine','scarlet')[i%3],7)
    # Windfalls beside the eastern tree. Keep the shaded path clear.
    for u,v,colour in ((-1.78,314.63,'scarlet'),(-1.53,314.72,'gold'),(-1.47,314.47,'wine'),
                       (-1.31,314.99,'scarlet'),(-1.12,314.82,'scarlet')):
        y=ground(u,v)
        st.turned(b,u,v,[(y-.045,.03),(y+.14,.083),(y+.43,.096),(y+.557,.071),
                         (y+.594,.04),(y+.52,.007)],colour,9)
        st.rod(b,(u,v,y+.5),(u+.021,v,y+.78),.009,'bark',5)
        triangle(b,(u+.015,v,y+.7),(u+.046,v-.05,y+.76),(u+.106,v-.047,y+.65),'green')
    # Full height walk-through bay between the old press and the barrel rack.
    base=6
    for x in (-7,-4):
        mass(b,x,314,x+1,320,base+8)
    for z in (314.5,317.5,319.5):
        for x in (-6.5,-3.5):
            b.box(x,z,.24,.26,base-1,base+6.86,'oak')
            b.box(x,z,.45,.45,base-.2,base+1.23,'stone','cap')
            st.rod(b,(x,z,base+4.7),(x+(.82 if x<-5 else -.82),z,base+6.36),.085,'oak',5)
            st.rod(b,(x,z,base+6.54),(-5,z,base+10.2),.094,'oak',6)
        b.box(-5,z,3.73,.18,base+6.13,base+6.58,'bark')
        st.pole(b,-5,z,base+6.54,base+10.09,.091,'oak',6)
    for side in (-1,1):
        x=-5+side*1.91
        for i in range(14):
            v=313.83+i*.453
            board(b,[(x,v,12.43),(-5,v,16.6),(-5,v+.453,16.6),(x,v+.453,12.43)],
                  'brick2' if i%4 else 'brick')
            st.rod(b,(x,v,12.51),(-5,v,16.68),.027,'bark',5)
        for j in range(6):
            b.box(-5+side*1.59,316.9,.097,5.27,6.23+j*.46,6.65+j*.46,'oak')
        b.box(-5+side*1.68,317,.18,6.38,12,12.47,'bark')
    # Screw press with slatted basket on the west bay.
    x,z=-6.21,318.37
    for v in (-.55,.55):
        b.box(x,z+v,.16,.15,6,10.64,'green')
    b.box(x,z,.21,1.26,10.23,10.73,'green')
    b.box(x,z,.91,1.19,6,6.58,'stone')
    st.pole(b,x,z,6.58,8.43,.42,'bark',16)
    for i in range(16):
        a=tau*i/16
        st.pole(b,x+.408*cos(a),z+.408*sin(a),6.57,8.53,.049,'oak',5)
    for h in (6.89,8.16):
        st.pole(b,x,z,h,h+.12,.468,'iron',16)
    # Seeds and a striped wasp on top of the press basket.
    for i in range(5):
        u,v=x+.24+.042*sin(i*4),z+.19*cos(i*2)
        st.turned(b,u,v,[(8.43,.016),(8.47,.024),(8.53,.004)],'oak',5)
    for i in range(5):
        st.rod(b,(x+.31,z+.011*i,8.56),(x+.31,z+.011*(i+1),8.56),
               .019,'iron' if i%2==0 else 'yellow',6)
    for side in (-1,1):
        triangle(b,(x+.31,z+.03,8.59),(x+.31+side*.039,z+.065,8.68),
                 (x+.31+side*.047,z+.04,8.66),'white')
    st.pole(b,x,z,8.4,11.51,.087,'iron')
    st.rod(b,(x-.61,z,11.26),(x+.61,z,11.26),.046,'bark')
    for i in range(11):
        st.pole(b,x,z,8.67+i*.15,8.73+i*.15,.125,'cap',7)
    for j in range(5):
        st.cask(b,-3.78,315.1+j*.47,base)
    path(b,[(-5,320),(-5,322.1),(-4,324)],.74,'court')
    for x0 in (-9,-2):
        for j in range(4):
            u=x0+j*.57
            h=ground(u,320.95)
            st.pole(b,u,320.95,h-.52,h+2.1,.063,'oak',5)
            if j:
                for k in (.61,1.61):
                    st.rod(b,(u-.57,320.95,ground(u-.57,320.95)+k),(u,320.95,h+k),.049,'oak',5)
    beds(b,[(-6.9,320.82),(-3.1,320.35)])


def radar(b,grid):
    from downland import ground
    # Concrete roof and the approach stairs use exactly the same height
    # for their visible tread and the PHD floor. Two sectors clear across.
    mass(b,112,475,122,481,15)
    b.box(117,478,9.94,5.94,4,14.83,'stone')
    # Precast bays above a rain-darkened plinth.
    for side in (-1,1):
        z=478+side*2.965
        for i in range(10):
            for j in range(2):
                start=len(b.hd_faces)
                b.box(112.5+i,z,.988,.07,5.5+j*4.5,9.97+j*4.5,'cap')
                tone=.61+.09*sin(i*5+j*15)+.11*j
                for k in range(start,len(b.hd_faces)):
                    b.hd_faces[k]+=((tone*.92,tone,tone*.91),)
        b.box(117,z,10,.14,4,7.7,'wetrock')
        for x in (112.14,114.47,116.39,118.09,119.95,121.86):
            b.box(x,z,.118,.26,5.7,14.75,'stone')
        st.rod(b,(112.34,z+.18*side,13.42),(121.79,z+.18*side,13.42),.046,'iron',6)
        st.pole(b,121.79,z+.18*side,6.21,13.42,.046,'iron',6)
        for x in (112.12,121.88):
            b.box(x,478,.29,6.04,5,14.53,'wetrock')
        for j in range(2):
            u=117+side*4.87
            v=476.08+3.9*j
            b.box(u,v,.31,1.27,10.1,12.5,'iron')
            for k in range(7):
                b.box(u,v,.42,1.21,10.19+k*.32,10.31+k*.32,'cap')
    b.box(117,478,10.18,6.18,14.53,15,'wetrock','cap')
    for z,sign in ((475,-1),(481,1)):
        for x in (113.37,115.46,119.02,120.91):
            window(b,x,z,10.45,sign,1.41,1.78,'iron','glass')
        door(b,117.23,z,ground(117.23,z),sign)
    for x in range(105,112):
        h=x-96
        b.box(x+.5,478,1,2,6,h,'iron','cap')
        mass(b,x,477,x+1,479,h)
        b.box(x+.037,478,.064,1.96,h-.12,h+.012,'yellow')
        for v in (477.05,478.95):
            st.pole(b,x+.14,v,h,h+2.05,.035,'iron',6)
            st.rod(b,(x,v,h+1.9),(x+1,v,h+2.9),.037,'iron')
    for a,c,r,t in ((112,475,122,475),(112,481,122,481),(122,475,122,481),
                    (112,475,112,477),(112,479,112,481)):
        st.rail(b,a,c,r,t,15)
    # Tilted open lattice, focal receiver, triangulated support frame.
    x,z=117.5,478
    for h,r,k in ((15,1.64,16.44),(16.44,1.24,17.08),(17.08,1.41,18.2)):
        st.pole(b,x,z,h,k,r,'iron',20)
    mass(b,117,477,119,479,19)
    # Sweep the lattice above head height across the entire roof. The
    # bearing, rail and two corner aerials stay fixed.
    first=len(b.hd_faces)
    hub=27.7
    for s in (-1,1):
        for t in (-1,1):
            st.rod(b,(x+.81*s,z+.81*t,17.7),(x+.66*s,z,hub+.24),.15,'bark',8)
            st.rod(b,(x+.8*s,z+.75*t,18.04),(x-.66*s,z,hub-.43),.069,'iron',6)
    def dish(u,v,d=0):
        k=(u*u+v*v)/12+d
        return x+u,z+.67*v-.742*k,hub+4*(.742*v+.67*k)
    def wire(a,c,r=.035,mat='iron'):
        st.rod(b,a,c,r,mat,5)
    for i in range(32):
        a=tau*i/32
        c=tau*(i+1)/32
        def p(ang,r,d=0):
            return dish(r*cos(ang),r*sin(ang),d)
        for r in (.55,1.28,2.08,2.86,3.61,4.21):
            wire(p(a,r),p(c,r),.066 if r==4.21 else .028,'bark' if i%5 else 'iron')
        if i%2==0:
            for lo,hi in ((0,1.28),(1.28,2.86),(2.86,4.21)):
                wire(p(a,lo),p(a,hi),.047)
            wire(dish(0,0,-.42),p(a,4.21),.025,'bark')
        if i%8==0:
            wire(p(a,3.61),dish(0,0,3),.045)
    wire(dish(0,0,2.7),dish(0,0,3.36),.24,'gold')
    for i in range(-8,9):
        u=i*.45
        v=(4.21**2-u*u)**.5
        for j in range(-3,3):
            wire(dish(u,v*j/3),dish(u,v*(j+1)/3),.019)
    rotor(b,grid,first,DISH,(1024*x-b.r.x,1024*z-b.r.z))
    for x0,h in ((112.59,32),(121.65,27)):
        st.pole(b,x0,480.68,15,h,.059,'iron')
        for j in range(4):
            k=h-2-j*1.45
            wire((x0-.29,480.68,k),(x0+.29,480.68,k))
        st.pole(b,x0,480.68,h,h+.47,.082,'scarlet',7)
        # Weatherproof receiver, grille and tuning dial at each listening point.
        b.box(x0,480.54,.407,.228,16.87,17.94,'green','cap')
        b.box(x0-.049,480.413,.24,.026,17,17.8,'iron')
        for k in range(6):
            b.box(x0-.049,480.39,.205,.023,17.07+k*.119,17.11+k*.119,'cap')
        for y,mat in ((17.27,'iron'),(17.67,'bulb')):
            wire((x0+.129,480.438,y),(x0+.129,480.385,y),.037,mat)
    for z0 in range(470,475):
        path(b,[(117.21,z0),(117.21,z0+1)],1.16,'asphalt')
    for i in range(9):
        a=111+i*.425
        h=ground(111,472.4)
        b.box(a,472.4,.426,.135,h+1.78+i*.16,h+2.16+i*.16,'scarlet' if i%2 else 'white')
    b.box(111,472.4,.34,.34,h-.23,h+2.6,'iron')
    for start in (103,119):
        for i in range(5):
            u=start+i*1.9
            v=472.4
            y=ground(u,v)
            st.pole(b,u,v,y-.42,y+4.23,.047,'iron',6)
            if i:
                for k in (.25,3.82):
                    st.rod(b,(u-1.9,v,y+k),(u,v,y+k),.036,'iron',5)
                for j in range(6):
                    a=u-1.9+j*.305
                    wire((a,v,y+.24),(a+.34,v,y+3.81),.011)
                    wire((a+.34,v,y+.24),(a,v,y+3.81),.011)


def build(b,tree,grid):
    if b.ri==204:
        mill(b,grid)
    elif b.ri==216:
        orchard(b,tree)
    elif b.ri==230:
        lighthouse(b)
    elif b.ri==247:
        radar(b,grid)
