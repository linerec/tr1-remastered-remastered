"""The Rust & Rain, a wayside public house. Coordinates in blocks and clicks."""
from math import cos, sin, tau
from random import Random

from gray_city import S, Y
import streetscape as st
from market_mews import FONT


def _point(x, z, h):
    return round(x*S), Y-round(h*256), round(z*S)


def _quad(b, corners, mat):
    # Follow the room winding convention, including on the curved metalwork.
    q = tuple(_point(*p) for p in corners)
    a, c = [tuple(p[i]-q[0][i] for i in range(3)) for p in (q[2], q[1])]
    n = (a[1]*c[2]-a[2]*c[1], a[2]*c[0]-a[0]*c[2], a[0]*c[1]-a[1]*c[0])
    length = sum(v*v for v in n)**.5
    b.face(q, tuple(v/length for v in n), mat)


def _soffit(b, x, z, r, s, h, mat):
    _quad(b, [(x,z,h),(r,z,h),(r,s,h),(x,s,h)], mat)


def _front(b, x, z, w, h, k, mat):
    b.side(0, -1, z, x-w/2, x+w/2, h, k, mat)


def _letters(b, x, z, h, k, w, title, mat):
    step = w/(6*len(title)-1)
    for i, char in enumerate(title):
        for j, row in enumerate(bytes.fromhex(FONT[char])):
            dots = f'{row:05b}'
            for a in range(5):
                if dots[a]=='1' and (a==0 or dots[a-1]=='0'):
                    r = (dots+'0').index('0',a)
                    left = x-w/2+6*i*step
                    b.side(0,-1,z,left+a*step,left+r*step,k-(k-h)*(j+1)/7,k-(k-h)*j/7,mat)


def _shell(b, heights):
    # Two brick leaves meet at the sides of the open carriage entrance.
    for x in range(17,34):
        for z in range(650,664):
            if x in (17,33) or z==663 or (z==650 and not 22<=x<25):
                heights[x,z] = 14
    for a,r in ((17,22),(25,34)):
        for i in range(a,r):
            for h in (0,7):
                b.side(0,-1,650,i,i+1,h,h+7,'brick')
                b.side(0,1,651,i,i+1,h,h+7,'brick2')
    for x,dx in ((17,-1),(18,1),(33,-1),(34,1)):
        for z in range(650,664,2):
            for h in (0,7):
                b.side(dx,0,x,z,z+2,h,h+7,'brick2')
    for x in range(17,34):
        for h in (0,7):
            b.side(0,-1,663,x,x+1,h,h+7,'brick2')
            b.side(0,1,664,x,x+1,h,h+7,'brick')
    for x,dx in ((22,1),(25,-1)):
        b.side(dx,0,x,650,651,0,10,'bark')
    for dz,z in ((-1,650),(1,651)):
        b.side(0,dz,z,22,25,10,14,'brick2')
    _soffit(b,22,650,25,651,10,'bark')
    for z in range(651,663,2):
        for x in range(18,33,3):
            _soffit(b,x,z,x+3,z+2,13.8,'bark')
            b.flat(x,z,x+3,z+2,0,'road',lift=4)
    # Deep eaves shade the bar.
    for dz in (-1,1):
        e = 657+dz*7.42
        b.box(25.5,e,18,.18,13.4,14.1,'iron')
        for i in range(9):
            x = 16.5+2*i
            for j in range(3):
                z = e+(657-e)*j/3
                s = e+(657-e)*(j+1)/3
                a,r = (x,x+2) if dz<0 else (x+2,x)
                h = 14+j*2
                _quad(b,[(a,s,h+2),(r,s,h+2),(r,z,h),(a,z,h)],'roof')
    for x,dx in ((16.5,-1),(34.5,1)):
        for i in range(12):
            z = 649.58+i*14.84/12
            s = 649.58+(i+1)*14.84/12
            def pitch(d):
                return 20-abs(d-657)*6/7.42
            q = [(x,z,pitch(z)),(x,s,pitch(s)),(x,s,13.5),(x,z,13.5)]
            _quad(b,q if dx>0 else q[::-1],'brick2')
    b.box(25.5,657,18.12,.26,19.86,20.3,'bark')
    for x in (18.5,31.5):
        b.box(x,655,1,.84,14,21,'brick')
        b.box(x,655,1.15,1,21,21.5,'stone')
        for dx in (-.27,.27):
            b.box(x+dx,655,.32,.32,21.5,22.9,'brick','iron')
    # Painted fascia on the building itself, under the eaves.
    b.box(23.5,649.23,5.94,.28,10.19,12.71,'bark','iron')
    _front(b,23.5,649.079,5.8,10.31,12.59,'gold')
    _front(b,23.5,649.061,5.72,10.43,12.46,'green')
    b.box(23.5,649.4,6.5,1.55,9.7,10.22,'bark','roof')
    _soffit(b,20.25,648.625,26.75,650.175,9.7,'bark')
    for x in (21.55,25.45):
        heights[int(x),649] = 10
        b.box(x,649.17,.31,.31,0,9.7,'iron')
        b.box(x,649.17,.43,.43,0,1.2,'stone')
    for x in (19,27.7,30.05,32.4):
        _front(b,x,649.975,1.89,1.65,8.9,'sash1')
        b.side(0,1,651.025,x-.945,x+.945,1.65,8.9,'deep')
        b.box(x,649.93,2,.21,1.56,1.91,'stone')
    for z in (652,655.5,659,662):
        b.box(25.5,z,15,.21,12.97,13.77,'bark')
        _soffit(b,18,z-.105,33,z+.105,12.97,'bark')


def _furniture(b, heights):
    # The staff aisle runs through the gap at the west end.
    for x in range(26,33):
        heights[x,659] = 2
        b.box(x+.5,659.5,1,.84,0,1.68,'bark')
    b.box(29.5,659.5,7,.99,1.68,1.98,'iron','bark')
    for x in range(26,33):
        heights[x,662] = 8
        b.box(x+.5,662.62,1,.72,0,1.9,'bark')
        _front(b,x+.5,662.84,1,1.9,8.2,'iron')
    for h in (2,3.66,5.32,6.98,8.2):
        b.box(29.5,662.58,7,.79,h,h+.14,'bark')
    for z in (655,660):
        # Two banquettes occupy the old snug on the left.
        for i in (654,655,656) if z==655 else (659,660,661):
            heights[18,i] = 2
        b.box(18.5,z+.5,.92,3,0,1.04,'bark','wine')
        b.box(18.13,z+.5,.2,3,1.04,2.27,'wine')
        heights[20,z] = 2
        first=len(b.faces)
        b.box(20.5,z+.5,.28,.28,0,1.26,'iron')
        b.box(20.5,z+.5,1,1,1.26,1.49,'bark')
        b.classic_faces.extend(b.faces[first:])
        del b.faces[first:]
    # Green baize and tarnished brass on the coin-operated pool table.
    for x in (28,29,30):
        for z in (653,654):
            heights[x,z] = 2
    # Only the low-detail room needs the proxy. The remaster has separate
    # turned legs, cloth, split cushions, leather pockets and brass sights.
    first = len(b.faces)
    b.box(29.5,654,2.98,1.98,.66,1.56,'bark','green')
    for x in (28.3,30.7):
        for z in (653.3,654.7):
            b.box(x,z,.2,.2,0,.66,'bark')
    b.classic_faces.extend(b.faces[first:])
    del b.faces[first:]
    b.hd_mode=True
    _billiards(b)
    b.hd_mode=False
    # A deep-set CRT on a wall shelf above the brewery mirrors.
    b.box(27.3,662.28,1.79,1.28,6.84,7.11,'bark')
    b.box(27.3,662.24,1.58,1.04,7.11,11.25,'iron')
    _front(b,27.19,661.7,1.17,7.57,10.83,'glass')
    for x in (20.5,23.5,29.5):
        st.pole(b,x,657,8.2,13.8,.019,'iron',6)
        st.turned(b,x,657,[(7.83,.38),(7.94,.35),(8.24,.146),(8.4,.066),(8.4,0)],'green')
        st.turned(b,x,657,[(7.52,0),(7.59,.132),(7.89,.169),(7.94,0)],'lantern')


def _wheel(b, x, z, hd):
    # Open hubs, tread, sidewalls and wire spokes. Radius is in block units.
    steps = 16 if hd else 8
    def p(i, r, d):
        theta = i*tau/steps
        return x+r*cos(theta), z+d, .72+4*r*sin(theta)
    for i in range(steps):
        j = i+1
        _quad(b, [p(i,.18,-.043),p(j,.18,-.043),p(j,.18,.043),p(i,.18,.043)],'iron')
        for s in (-1,1):
            d = .043*s
            a,c = (i,j) if s>0 else (j,i)
            _quad(b, [p(a,.18,d),p(c,.18,d),p(c,.126,d),p(a,.126,d)],'iron')
            if hd:
                _quad(b,[p(a,.126,d),p(c,.126,d),p(c,.114,d),p(a,.114,d)],'stone')
                _quad(b,[p(a,.114,d),p(a+s*.09,.114,d),p(a+s*.27,.03,d),p(a,.03,d)],'cap')
    st.rod(b,(x,z-.073,.72),(x,z+.073,.72),.044,'cap',12)


def _motor(b, x, z, paint, hd):
    for u in (-.42,.42):
        if hd:
            _wheel(b,x+u,z,hd)
        else:
            b.box(x+u,z,.28,.09,0,1.32,'iron')
    if hd:
        for side in (-1,1):
            d=z+.052*side
            for u,h,v,k,t,mat in [(.42,.72,.24,2.04,.022,'stone'),(-.42,.72,-.23,1.43,.032,'iron'),
                                  (-.42,.72,.10,.6,.026,'bark'),(-.23,1.4,.10,.6,.031,'iron')]:
                st.rod(b,(x+u,d,h),(x+v,d,k),t,mat)
            st.rod(b,(x+.14,z+side*.085,.87),(x-.11,z+side*.14,.5),.026,'cap')
            st.rod(b,(x-.11,z+side*.14,.5),(x-.51,z+side*.14,.57),.046,'stone',10)
            st.rod(b,(x+.23,d,2.06),(x+.15,z+.235*side,2.16),.02,'iron')
            st.rod(b,(x+.2,z+.17*side,2.12),(x+.24,z+.22*side,2.47),.009,'cap',6)
            st.pole(b,x+.24,z+.22*side,2.43,2.63,.043,'glass',10)
            b.box(x-.355,z+side*.154,.197,.11,.92,1.45,'bark')
            b.box(x-.355,z+side*.154,.208,.125,1.41,1.49,'iron')
        st.rod(b,(x,z-.121,.99),(x,z+.121,.99),.139,'iron',12)
        for j in range(5):
            st.pole(b,x,z,.96+j*.079,.99+j*.079,.135,'stone')
        st.turned(b,x+.08,z,[(1.28,.065),(1.43,.133),(1.62,.151),(1.79,.121),(1.86,.044),(1.87,0)],paint,16)
        st.pole(b,x+.08,z,1.86,1.92,.034,'stone')
        st.rod(b,(x-.46,z,1.39),(x-.05,z,1.43),.077,'iron',12,.068)
        st.rod(b,(x+.27,z,1.84),(x+.37,z,1.84),.069,'iron',14,.089)
        st.rod(b,(x+.373,z,1.84),(x+.4,z,1.84),.078,'bulb',14,.009)
        st.rod(b,(x-.08,z-.051,.79),(x-.18,z-.18,0),.014,'iron')
        b.box(x-.5,z,.073,.118,1.16,1.39,'scarlet')
        return
    # Classic silhouette.
    for s in (-1,1):
        for u,h,v,k,t,mat in [
                (.42,.72,.24,2.04,.022,'stone'),(-.42,.72,-.23,1.43,.032,'iron'),
                (-.42,.72,.10,.6,.036,'bark'),(-.23,1.4,.10,.6,.038,'iron')]:
            d = z+.052*s
            q = [(x+u-t,d,h),(x+u+t,d,h),(x+v+t,d,k),(x+v-t,d,k)]
            _quad(b,q if s>0 else q[::-1],mat)
    b.box(x-.02,z,.32,.24,.5,1.37,'iron','stone')
    b.box(x-.265,z,.43,.23,1.4,1.6,'iron')
    b.box(x+.08,z,.32,.24,1.37,1.85,paint)
    b.box(x+.32,z,.095,.126,1.65,2,'iron')
    b.box(x+.372,z,.016,.099,1.69,1.96,'bulb')
    b.box(x+.23,z,.036,.49,2.04,2.18,'iron')
    b.box(x-.45,z,.12,.19,1.23,1.4,paint)


def _forecourt(b, heights):
    for x in range(27,36,2):
        for z in range(648,650,2):
            b.flat(x,z,x+2,z+2,0,'road',lift=3)
    for x in range(28,35,2):
        b.flat(x-.028,648.07,x+.028,649.97,0,'white',lift=6)
    for i,paint in enumerate(('wine','green','scarlet')):
        x = 29+i*2
        heights[x-1,648] = heights[x,648] = 2
        first = len(b.faces)
        _motor(b,x,648.63+.103*(i%2),paint,False)
        for q,n,m in b.faces[first:]:
            b.face_classic(q,n,m)
        del b.faces[first:]
        b.hd_mode = True
        _motor(b,x,648.63+.103*(i%2),paint,True)
        b.hd_mode = False


def build(b, heights):
    """Add the inn to the existing level room. Leave the caller's mode untouched."""
    old = b.hd_mode
    try:
        b.hd_mode = False
        _shell(b,heights)
        _furniture(b,heights)
        _forecourt(b,heights)
        b.hd_mode = True
        _detail(b)
    finally:
        b.hd_mode = old



def _ball(b,x,z,col):
    # True sphere in world space (four height clicks to one sector).
    r=.033
    profile=[(1.56+4*r*(1+sin(i*tau/20)),r*cos(i*tau/20)) for i in range(-5,6)]
    st.turned(b,x,z,profile,col,16)
    # Tiny off-axis reflection of the overhead pendant.
    st.turned(b,x-.009,z-.011,[(1.807,0),(1.816,.007),(1.822,0)],'bulb',8)


def _billiards(b):
    for x in (28.29,30.71):
        for z in (653.27,654.73):
            st.turned(b,x,z,[(0,.145),(.11,.14),(.26,.088),(.63,.127),(.92,.094),(1.04,.13)],'bark')
            st.pole(b,x,z,.1,.17,.139,'gold')
    b.box(29.5,654,2.66,1.66,.85,1.27,'bark')
    b.box(29.5,654,2.97,1.96,1.27,1.53,'iron','green')
    b.flat(28.08,653.08,30.92,654.92,1.56,'green')
    for sign in (-1,1):
        z=654+sign*.917
        for x in (28.814,30.186):
            b.box(x,z,1.18,.146,1.53,1.743,'bark')
            st.rod(b,(x-.59,z-.061*sign,1.603),(x+.59,z-.061*sign,1.603),.038,'green')
            for j in (-1,0,1):
                st.pole(b,x+.31*j,z,1.741,1.754,.018,'gold',7)
        x=29.5+sign*1.406
        b.box(x,654,.151,1.62,1.53,1.743,'bark')
        st.rod(b,(x-sign*.072,653.19,1.61),(x-sign*.072,654.81,1.61),.038,'green')
    for x in (28.13,29.5,30.87):
        for z in (653.09,654.91):
            st.turned(b,x,z,[(1.52,.105),(1.72,.104),(1.745,.078),(1.58,.076)],'gold',16)
            st.pole(b,x,z,1.56,1.585,.078,'iron',16)
    for x,z,col in ((28.54,653.9,'white'),(29.35,654.04,'iron'),(29.86,654.3,'yellow'),
                    (30.33,653.5,'scarlet'),(29.89,653.74,'scarlet'),(29.61,654.62,'yellow'),
                    (29.67,653.83,'yellow'),(29.74,653.82,'scarlet'),(28.56,654.47,'yellow'),
                    (29.2,653.41,'scarlet'),(30.6,654.18,'scarlet')):
        _ball(b,x,z,col)
    st.rod(b,(28.97,654.9,1.83),(30.22,654.9,1.83),.011,'base',10,.018)
    st.rod(b,(30.22,654.9,1.83),(30.62,654.9,1.83),.018,'bark',10,.022)
    st.rod(b,(29.5,654,6.1),(29.5,654,13.69),.018,'iron')
    st.rod(b,(28.63,654,6.1),(30.37,654,6.1),.032,'gold')
    for x in (28.69,29.5,30.31):
        st.turned(b,x,654,[(5.19,.29),(5.31,.28),(5.97,.083),(6.13,.048),(6.13,0)],'green',18)
        st.turned(b,x,654,[(5.19,.3),(5.26,.3),(5.26,.277),(5.19,.27)],'gold',18)
        st.turned(b,x,654,[(5.197,0),(5.197,.26)],'lantern',18)
    _front(b,29.39,653.154,.311,.87,1.17,'iron')
    _front(b,29.39,653.14,.132,.974,1.037,'stone')


def _bottle(b,x,z,h,mat,height,label):
    st.turned(b,x,z,[(h,.029),(h+.04,.044),(h+height*.64,.044),(h+height*.78,.018),
                     (h+height,.016),(h+height,0)],mat,9)
    st.pole(b,x,z,h+height*.19,h+height*.51,.045,label,9)
    st.pole(b,x,z,h+height-.044,h+height+.01,.021,'gold',9)

def _snug(b):
    # The backs of the two booths are also the wall panelling under the portraits.
    for z,mat in ((655.5,'portrait'),(660.5,'etching')):
        b.box(18.13,z,.22,1.41,3.76,9.04,'oak')
        for depth,width,a,t,m in ((.251,1.33,3.88,8.92,'gold'),(.26,1.28,3.96,8.84,'iron'),
                                  (.267,1.19,4.08,8.72,mat)):
            b.side(1,0,18+depth,z-width/2,z+width/2,a,t,m)
        for side in (-1,1):
            st.rod(b,(18.14,z+side*1.42,1.56),(18.89,z+side*1.42,1.39),.086,'wine',12)
            st.pole(b,18.87,z+side*1.42,.18,1.39,.059,'oak')
        for d in (-1,0,1):
            b.box(18.52,z+d*.91,.78,.891,.94,1.1,'wine')
            st.rod(b,(18.89,z+d*.91-.444,.95),(18.89,z+d*.91+.444,.95),.044,'wine',12)
            for a in (-.18,.18):
                st.rod(b,(18.23,z+d*.91+a,1.88),(18.258,z+d*.91+a,1.88),.023,'gold',8)
        st.turned(b,20.5,z,[(0,.29),(.12,.29),(.27,.113),(.94,.054),(1.21,.137),
                            (1.24,.49),(1.39,.516),(1.47,.49),(1.47,0)],'oak',24)
        st.pole(b,20.5,z,1.25,1.29,.514,'gold',24)
        for i in range(4):
            a=tau*i/4
            st.rod(b,(20.5,z,.38),(20.5+.34*cos(a),z+.34*sin(a),.07),.039,'iron',8)
        _bottle(b,20.59,z-.15,1.47,'green',.7,'bulb')
        st.turned(b,20.27,z+.11,[(1.47,.05),(1.8,.075),(1.8,.065),(1.77,0)],'glass')
        st.pole(b,20.27,z+.11,1.75,1.78,.066,'bulb')
        b.flat(20.36,z+.03,20.64,z+.34,1.48,'bulb')
        for k in range(9):
            b.flat(20.4,z+.055+.031*k,20.59,z+.064+.031*k,1.49,'iron')
    # A coal grate between the booths, with andirons, curved guard and a mantel clock.
    b.box(18.21,658,.44,1.71,0,5.01,'base')
    b.side(1,0,18.437,657.39,658.61,.23,3.91,'iron')
    b.box(18.31,658,.73,1.92,4.92,5.19,'oak')
    for dz in (-.69,.69):
        st.pole(b,18.466,658+dz,.24,4.97,.071,'stone')
        st.turned(b,18.52,658+dz,[(5.19,.084),(5.32,.046),(5.69,.09),(5.82,0)],'glass')
    st.rod(b,(18.49,658,6.01),(18.59,658,6.01),.203,'oak',24)
    st.rod(b,(18.59,658,6.01),(18.611,658,6.01),.171,'bulb',24,.001)
    for k in range(12):
        a=tau*k/12
        st.rod(b,(18.62,658+.121*sin(a),6.01+.484*cos(a)),
               (18.62,658+.152*sin(a),6.01+.608*cos(a)),.006,'iron',5)
    for d,h in ((.079,6.26),(-.074,5.59)):
        st.rod(b,(18.623,658,6.01),(18.623,658+d,h),.009,'iron',6)
    for k in range(11):
        z=657.5+k*.1
        st.pole(b,18.61,z,.06,1.19,.015,'iron',6)
        st.turned(b,18.51,z,[(.24,.054),(.44,.06),(.71+(k%4)*.18,0)],'gold' if k%2 else 'scarlet',6)
    for h in (.3,.85,1.11):
        st.rod(b,(18.61,657.46,h),(18.61,658.54,h),.022,'iron')
    # Wire segments on a bristle dartboard. Measurements are in sectors.
    for i in range(20):
        def at(k,r):
            a=tau*(k-.5)/20
            return 32.835,657.6+r*sin(a),5.91+4*r*cos(a)
        for r,s,m in ((.04,.253,'iron' if i%2 else 'bulb'),(.253,.284,'wine' if i%2 else 'green'),
                      (.284,.416,'iron' if i%2 else 'bulb'),(.416,.45,'wine' if i%2 else 'green'),
                      (.45,.56,'iron')):
            st.face(b,[at(i,r),at(i+1,r),at(i+1,s),at(i,s)],m)
        st.rod(b,at(i,.04),at(i,.451),.003,'cap',5)
    st.rod(b,(32.836,657.6,5.91),(32.824,657.6,5.91),.044,'scarlet',14,.001)


def _detail(b):
    _snug(b)
    rng = Random(1997)
    _letters(b,23.5,649.041,10.8,12.07,5.29,'RUST & RAIN','bulb')
    # Hooded brass sign lights stand clear of the pub name and cast down.
    for x in (21.64,23.5,25.36):
        st.rod(b,(x,649.18,12.75),(x,648.49,13.21),.023,'iron')
        st.pole(b,x,648.49,12.92,13.22,.027,'brass')
        st.turned(b,x,648.49,[(12.87,.168),(13.01,.085),(13.08,0)],'fir',12)
        st.turned(b,x,648.49,[(12.72,0),(12.81,.103),(12.87,.131)],'lantern',12)
    # A blackened sill, iron rainwater pipes and a boarded-up pane.
    for a,r in ((17,22),(25,34)):
        b.box((a+r)/2,649.965,r-a,.083,.06,.76,'bark','iron')
        for h in (9.5,12.72,13.23):
            b.box((a+r)/2,649.911,r-a,.18,h,h+.23,'bark')
    for x in (17.29,33.68):
        st.pole(b,x,649.821,.24,13.8,.067,'iron')
        for h in (.8,4.7,9.1,12.9):
            b.box(x,649.821,.166,.2,h,h+.17,'bark')
        b.box(x,649.734,.114,.26,.24,.65,'iron')
    for x in (19,27.7,30.05,32.4):
        for dx in (-.94,.94,0):
            b.box(x+dx,649.905,.081,.132,1.89,9,'iron')
            b.box(x+dx,651.077,.081,.133,1.89,9,'bark')
        for h in (2,5.41,7.64,8.86):
            b.box(x,649.90,2,.135,h,h+.19,'iron')
            b.box(x,651.072,2,.136,h,h+.19,'bark')
        b.box(x,649.826,2.12,.33,9.05,9.38,'stone')
        for s in (-1,1):
            for i in range(3):
                b.box(x+s*(.93-i*.084),651.18+.04*(i%2),.103,.114,1.43,8.98,
                      'wine' if i!=1 else 'bark')
        b.box(x,651.17,2.13,.31,8.98,9.45,'wine')
    for h in (2.34,3.13,3.96):
        b.box(32.4,649.784,2.09,.071,h,h+.63,'bark')
        for dx in (-.93,.93):
            _front(b,32.4+dx,649.744,.032,h+.24,h+.36,'cap')
    # The paired doors are propped against the jambs. Their thickness stays
    # on the edges of the carriage opening, clear of the two walking lanes.
    for edge,sign in ((22,1),(25,-1)):
        x=edge+sign*.045
        b.box(x,650.42,.086,1.37,.04,8.98,'oak')
        for h,k,mat in ((.14,.49,'gold'),(.82,3.71,'green'),(4.31,8.52,'glass')):
            for d in (-1,1):
                b.side(d,0,x+.05*d,649.87,650.99,h,k,mat)
        for h in (4.3,6.46,8.54):
            b.box(x,650.43,.124,1.16,h,h+.09,'oak')
        b.box(x,650.43,.124,.049,4.32,8.55,'oak')
        st.rod(b,(x+sign*.06,649.88,3.31),(x+sign*.15,649.88,3.31),.021,'gold')
        st.pole(b,x+sign*.15,649.88,3.19,3.73,.029,'gold')
        for z in (649.93,651.02):
            for h in (1.27,6.89):
                st.pole(b,edge,z,h,h+.76,.041,'iron')
    for x in (21.55,25.45):
        b.box(x,648.93,.22,.43,6.97,7.16,'iron')
        b.box(x,648.73,.28,.25,5.78,6.97,'lantern')
        for dx in (-.14,.14):
            b.box(x+dx,648.59,.022,.038,5.76,7,'iron')
        b.box(x,648.73,.34,.31,5.63,5.78,'iron')
        b.box(x,648.73,.38,.35,7,7.21,'iron')
        b.box(x,648.73,.23,.2,7.21,7.46,'iron')
    b.flat(22.41,649.9,24.59,651.04,0,'bark',lift=11)
    # Scuffs, oil stains and old parking bays outside the pub.
    for i in range(73):
        x,z = rng.uniform(27.2,36.59),rng.uniform(648.12,649.7)
        b.flat(x,z,x+rng.uniform(.028,.29),z+.039,0,'iron' if i%3 else 'brick2',lift=8+i%4)
    for i in range(3):
        x = 29+i*2
        b.flat(x-.47,648.28,x+.47,648.75,0,'iron',lift=6)
        for j in range(8):
            b.flat(x-.95+j*.226,649.3,x-.79+j*.226,649.34,0,'white',lift=7)
    for x in (28,30,32,34):
        for j in range(15):
            z = 648.12+rng.random()*1.43
            b.flat(x-.031,z,x+.025,z+.059,0,'road',lift=14)
    # Offset, battered boards under the runners.
    for i in range(60):
        x,z = 18+i*.25,651
        while z<663:
            end = min(z+rng.choice((1.5,2,2.5,3)),663)
            b.flat(x+.003,z+.002,x+.247,end-.002,0,rng.choice(('oak','bark','oak')),lift=7)
            z = end
    # Runner rugs and timber wall panelling.
    for x,z,r,s in ((22,651.1,25,662.77),(25,656.91,32.85,658.93)):
        b.flat(x,z,r,s,0,'wine',lift=10)
        for k,col in ((.064,'gold'),(.113,'iron'),(.185,'bark')):
            b.flat(x+k,z+k,r-k,z+k+.031,0,col,lift=12)
            b.flat(x+k,s-k-.031,r-k,s-k,0,col,lift=12)
            b.flat(x+k,z+k+.031,x+k+.031,s-k-.031,0,col,lift=12)
            b.flat(r-k-.031,z+k+.031,r-k,s-k-.031,0,col,lift=12)
    for x in (18.04,32.96):
        b.box(x,657,.074,12,.04,2.14,'bark')
        b.box(x,657,.14,12,2.14,2.27,'iron')
        for z in (652,655.5,659,662):
            b.box(x,z,.22,.21,2.27,12.97,'bark')
            b.box(x,z,.36,.44,12.07,12.97,'iron')
    for x,word,mat in ((19.5,'ALE','wine'),(21.83,'B&B','green'),(24.21,'TEA','iron')):
        b.box(x,662.91,2.01,.15,3.43,7.79,'bark')
        _front(b,x,662.81,1.84,3.67,7.47,'gold')
        _front(b,x,662.79,1.78,3.8,7.34,mat)
        _letters(b,x,662.77,4.84,6.31,1.37,word,'white')
    for shelf in (2,3.66,5.32):
        for i in range(36):
            if rng.random()>.72:
                continue
            _bottle(b,26.15+i*.19,662.41,shelf+.14,rng.choice(('bark','green','wine','glass')),
                    rng.uniform(.53,.93),rng.choice(('white','gold','stone')))
    for i in range(7):
        x = 26.5+i
        _front(b,x,659.06,.84,.19,1.52,'iron')
        _front(b,x,659.045,.76,.27,1.44,'bark')
    b.box(29.5,659.002,7,.042,1.74,1.81,'gold')
    for i in range(5):
        x = 26.65+i*.34
        st.pole(b,x,659.65,1.98,2.87,.049,'gold')
        st.turned(b,x,659.65,[(2.8,.049),(3,.071),(3.19,.038),(3.22,0)],'wine' if i%2 else 'iron')
        b.box(x,659.73,.056,.16,2.71,2.78,'gold')

    _saloon(b)


def _saloon(b):
    # Ding bell, brass foot rail, beer mats, drip tray and an open ledger.
    st.turned(b,29.48,659.91,[(1.98,.079),(2.04,.078),(2.04,.065),
                                (2.12,.062),(2.19,.04),(2.213,0)],'gold',18)
    st.pole(b,29.48,659.91,2.2,2.29,.012,'iron')
    st.pole(b,29.48,659.91,2.27,2.31,.027,'gold')
    st.rod(b,(26.08,658.955,.39),(32.94,658.955,.39),.027,'gold')
    for x in (26.15,27.75,29.5,31.25,32.83):
        b.box(x,659.019,.05,.19,.19,.33,'iron')
    for x in (28.5,30.14,31.5):
        b.flat(x-.102,659.14,x+.102,659.345,2,'wine')
        b.flat(x-.081,659.16,x+.081,659.327,2.014,'bulb')
        b.flat(x-.064,659.17,x+.064,659.312,2.027,'green')
    b.flat(26.37,659.15,28.29,659.54,2,'iron')
    for j in range(21):
        b.flat(26.43+.088*j,659.19,26.457+.088*j,659.49,2.013,'road')
    b.box(28.97,659.6,.49,.356,1.98,2.036,'wine')
    for x in (28.85,29.09):
        b.flat(x-.107,659.446,x+.107,659.756,2.05,'white')
        for i in range(7):
            b.flat(x-.081,659.49+.034*i,x+.079-.012*(i%3),659.499+.034*i,2.063,'road')
    # The picture tube carries a roll of blue static instead of a programme.
    for i in range(19):
        _front(b,27.19,661.692,1.14,7.64+.167*i,7.68+.167*i,'deep')
    for h in (8.01,8.6,9.72):
        b.box(27.889,661.692,.085,.063,h,h+.34,'road','cap')
    for h in (7.55,7.71,9.25,10.32,10.53):
        _front(b,27.889,661.708,.156,h,h+.076,'stone')
    b.box(27.01,662.24,.52,.33,11.25,11.54,'bark')
    for s in (-1,1):
        x = 27.01
        q = [(x-.021,662.24,11.54),(x+.021,662.24,11.54),
             (x+.021+s*.41,662.24,13.26),(x-.021+s*.41,662.24,13.26)]
        _quad(b,q[::-1],'iron')
    # Worn menu board, pinstripe trim and tobacco-stained shelving.
    b.box(30.65,662.74,3.4,.23,8.34,11.89,'bark')
    _front(b,30.65,662.6,3.22,8.6,11.66,'gold')
    _front(b,30.65,662.58,3.17,8.69,11.57,'iron')
    _letters(b,30.65,662.56,10.24,11.19,1.95,'ROOMS','bulb')
    _letters(b,30.65,662.56,9.07,9.77,2.52,'BAR & B&B','white')
    for x in (26.05,27.94,29.79,31.48,32.93):
        b.box(x,662.33,.12,.38,1.9,6.99,'bark')
    for h in (2,3.66,5.32,6.98,8.2):
        _front(b,29.5,662.178,6.99,h+.025,h+.101,'gold')
    for x in (28.55,30.72,32.46):
        for j in range(5):
            b.box(x+j*.091,662.42,.079,.079,7.12,7.61,'glass','gold')
    for z in (655.5,660.5):
        _bottle(b,20.23,z+.19,1.49,'green',.68,'white')
        st.turned(b,20.58,z-.08,[(1.49,.055),(1.9,.07),(1.9,.059),(1.85,.058),(1.85,0)],'glass')
        b.flat(20.55,z+.09,20.85,z+.32,1.5,'white')
        b.flat(20.58,z+.15,20.81,z+.24,1.52,'iron')
    for x in (20.5,23.5,29.5):
        st.pole(b,x,657,7.82,7.91,.38,'gold',16)
