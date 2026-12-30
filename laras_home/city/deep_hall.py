"""Station Square, in the S frame of city_deep_plan.h. Degrees from the street."""
import math
import numpy as np

import paint_deep
from kit import rgb, arch
from room_kit import SHINY, LIT, ALWAYS
from things_under import board, MILK, OAK, INK, RED, STEEL, JADE, GOLD
from places_under import deep_room
from deep_things import IRON, WINE, PATINA, NUT, SOOT, OPAL, BRASS

D = math.pi/180
HALF = 28*math.tan(7.5*D)
SIDES = (-1,1)


def polar(a,r,y=0):
    return r*math.sin(a*D),y,r*math.cos(a*D)


def link(k,p,q,width,low=0,high=1.1):
    x,y,z = p
    a,b,c = q
    with k.at((x+a)/2,min(y,b),(z+c)/2,turn=math.degrees(math.atan2(z-c,a-x))):
        l = math.hypot(x-a,z-c)/2
        k.solid(-l-.012,-width/2,l+.012,width/2,low,high+abs(b-y))


def rail(k,p,q):
    x,y,z = p
    a,b,c = q
    length = math.hypot(a-x,c-z)
    yaw = math.degrees(math.atan2(z-c,a-x))
    n = round(length)
    link(k,p,q,.104)
    # The detailed castings are a metre across. Put any difference into the end posts.
    with k.at(x,y,z,turn=yaw):
        for i in range(n):
            k.put('kd_bar',(i+.5)*length/n,0,0,scale=min(1.06,length/n))
        if abs(length/n-1)>.035:
            k.box(0,1.012,-.045,length,1.1,.045,BRASS)
            k.box(0,.044,-.041,length,.102,.041,IRON)
        for a in (0,length):
            k.box(a-.055,0,-.06,a+.055,1.108,.06,IRON)
            k.lathe([(.087,1.07),(.066,1.156),(.03,1.181)],8,BRASS,(a,0,0))


def banister(k,p,q):
    x,y,z = p
    a,b,c = q
    n = max(1,round(math.hypot(a-x,c-z)/.159))
    base = np.linspace(p,q,n+1)
    k.bars(base,base+[0,1.054,0],.035,IRON)
    for h,w,m in ((.125,.05,IRON),(.94,.046,IRON),(1.067,.056,BRASS)):
        k.tube([(x,y+h,z),(a,b+h,c)],w,m,7)
    for l,r in zip(base[::2],base[2::2]):
        link(k,l,r,.095)
    if n%2:
        link(k,base[-2],base[-1],.095)


def light(k,x,y,z,top,power=3.,scale=1.):
    k.put('kd_light',x,y,z,turn=(x*47+z*11)%45,scale=scale)
    if top>y+.5*scale:
        k.tube([(x,y+.49*scale,z),(x,top,z)],.025*scale,IRON)
        k.lathe([(.105*scale,top-.13),(.168*scale,top-.025)],8,BRASS,(x,0,z))
    k.lamp(x,y,z,(power,power*.744,power*.455),.31*scale)


def seat(k,x,z,turn=0):
    with k.at(x,0,z,turn=turn):
        k.put('kd_bench',0,0,0)
        k.solid(-1.25,-.34,1.25,.29,0,1.05)
        for a in (-.78,0,.78):
            k.seat('bench',a,.071,way=(a,.88))


def furniture(k,model,x,z,turn,w,d,h):
    with k.at(x,0,z,turn=turn):
        k.put('kd_'+model,0,0,0)
        k.solid(-w/2,-d/2,w/2,d/2,0,h)


def wood_door(k,x,key='staff',w=1.34):
    with k.at(x):
        k.box(-w*.53,0,0,w*.53,2.65,.1,NUT)
        k.rect(-w*.475,.01,w*.475,2.55,.102,IRON)
        for s in SIDES:
            for a,b in ((.18,.75),(.94,2.12)):
                k.box((s*.221-.189)*w,a,.102,(s*.221+.189)*w,b,.143,OAK)
                k.box((s*.221-.157)*w,a+.059,.143,(s*.221+.157)*w,b-.059,.154,NUT)
            k.tube([(s*.086,.82,.184),(s*.086,1.17,.184)],.029,BRASS)
        board(k,'kd_'+key,0,2.348,.168,w*.82,.266)


def dome(k):
    # Sixteen principal ribs. Tapered strips of wired glass beside the ribs,
    # then concentric copper courses and the glazed lantern at the crown.
    rows = [(28.29,15.4),(27.9,16.82),(26.8,18.65),(25.14,20.22),(23.,21.68),
            (20.15,22.92),(16.94,23.93),(13.2,24.81),(9,25.41),(6.1,25.72),(3,25.93),(.46,26)]
    for i in range(64):
        a,b = i*5.625,(i+1)*5.625
        for j,((r,y),(s,h)) in enumerate(zip(rows,rows[1:])):
            q = [polar(a,r,y),polar(b,r,y),polar(b,s,h),polar(a,s,h)][::-1]
            glazed = j>=8 or (j>=3 and i%4 in (0,3))
            if glazed:
                with k.of(skylight=True,shade=False):
                    k.poly(q,('gloss',rgb(220,235,242)))
                k.line([polar((a+b)/2,r*math.cos(2.8125*D)-.025,y-.053),
                        polar((a+b)/2,s*math.cos(2.8125*D)-.025,h-.053)],.05,IRON)
            else:
                k.poly(q,('@kd_metal',rgb(139,231,219),SHINY),uv=[(0,0),(1,0),(1,1),(0,1)])
        points = [polar(a,r-.038,y-.068) for r,y in rows]
        k.line(points,.25 if i%4==0 else .089,IRON,.33 if i%4==0 else .117)
        if i%4==0:
            k.line([polar(a,r-.136,y-.218) for r,y in rows],.36,INK,.054)
            k.line([polar(a,r-.16,y-.256) for r,y in rows],.08,PATINA)
    for j,(r,y) in enumerate(rows):
        k.tube([polar(i*5.625,r-.04,y-.038) for i in range(64)],.182 if j in (0,8,11) else .122,IRON,8,closed=True)
    for i in range(7):
        z = (i-3)*2.54
        w = math.sqrt(81-z*z)
        with k.at(0,25.53,z,tilt=-90):
            k.window(-w,-1.27,w,1.27,0,clear=.92)
    # The chain is pinned through a solid boss with a turned underside.
    k.tube([(0,25.31,0),(0,26,0)],.52,IRON,24)
    k.lathe([(.51,25.32),(.76,25.58),(.74,26.12)],24,BRASS)
    k.put('kd_clock',0,13,0)
    for a in range(0,360,45):
        k.lamp(*polar(a,20.56,16.23),(5.68,4.49,3.22),.45)
    for i in range(46):
        with k.at(0,14.78+.235*i,0,turn=i*90):
            k.tube([(.087*math.sin(a),.178*math.cos(a),0) for a in np.arange(12)*math.pi/6],.025,IRON,6,closed=True)
    for i in range(8):
        angle = 22.5+45*i
        x,_,z = polar(angle,22.5)
        k.put('kd_post',x,0,z,turn=angle)
        k.drum(x,z,.56,0,15.5)
        for y in (0,5.2,10.4):
            # Tie the brackets into a continuous gallery girder.
            k.line([polar(angle+t,22.55,y+4.785) for t in np.linspace(-22.5,22.5,17)],.27,IRON,.265)
            k.line([polar(angle+t,22.55,y+4.639) for t in np.linspace(-22.5,22.5,17)],.274,PATINA,.052)
            for side in SIDES:
                with k.at(x,y,z,turn=angle+side*6):
                    k.put('kd_bracket',0,0,0,turn=0 if side==1 else 180)
        with k.at(x,0,z,turn=angle):
            k.put('kd_bracket',0,10.4,0,turn=90)
            k.put('kd_bracket',0,10.4,0,turn=-90)
            k.line([(0,15.23,5.69),(0,15.23,0),(0,17.01,-2.34),(0,22.95,-2.34)],.34,IRON,.32)
            k.line([(0,15.21,-2.34),(0,17.3,-2.34)],.22,IRON,.27)
            k.line([(0,14.79,0),(0,16.76,-2.53),(0,22.76,-2.53)],.16,PATINA)
            # Open-web haunch where the column loads the principal dome rib.
            k.line([(0,15.23,0),(0,21.83,0),(0,22.94,-2.34)],.18,IRON,.25)
            for j in range(3):
                h = 16.95+1.59*j
                k.line([(0,h,0),(0,h+.795,-2.32),(0,h+1.59,0)],.109,PATINA)
                k.tube([(0,h,-.18),(0,h,-2.29)],.052,BRASS)
                for z in (0,-2.34):
                    k.box(-.19,h-.143,z-.16,.19,h+.144,z+.16,IRON)
            for t in np.linspace(0,1,6):
                k.box(-.18,15.02+2*t,-2.35*t-.04,.18,15.1+2*t,-2.35*t+.04,STEEL)
            light(k,0,12.68,-2.37,16.94,8.8,1.68)
            for y in (3.08,8.28):
                k.line([(0,y-.63,0),(0,y-.25,-.86),(0,y+.56,-.86),(0,y+.56,0)],.069,IRON)
                light(k,0,y,-.86,y+.61,4.2,.98)


def segment(k,a,b,r,s,y,h,finish):
    q = [polar(a,r,y),polar(b,r,y),polar(b,s,y),polar(a,s,y)]
    with k.papered('kd_floor',3.36,shiny=True):
        k.poly(q[::-1],finish)
    with k.papered('kd_tin',2.4):
        k.poly([(x,y-h,z) for x,_,z in q],None)
    for i in (0,1,2,3):
        p,t = q[i],q[(i+1)%4]
        k.poly([p,t,(t[0],y-h,t[2]),(p[0],y-h,p[2])],IRON)


def gallery(k,y,start):
    for i in range(-36,36):
        a,b = i*5,(i+1)*5
        gap = start < abs(a+2.5) < start+35
        r = 25.2 if gap else 22.5
        segment(k,a,b,r,28.32,y,.36,None)
        with k.at(turn=a+2.5):
            w = 28.3*math.sin(2.5*D)
            k.tread((0,y,r-.028),(0,y,28.31),w,.36,257)
            if not gap:
                for h,d,c in ((-.41,.098,INK),(-.309,.044,BRASS),(-.063,.137,PATINA),(.016,.036,BRASS)):
                    k.box(-1.018,y+h,22.34,1.018,y+h+d,22.51,c)
                rail(k,(-.983,y,22.46),(.983,y,22.46))
            else:
                rail(k,(-1.102,y,25.22),(1.102,y,25.22))
    for sign in SIDES:
        # Bottom of the well is fenced at the higher level.
        rail(k,polar(sign*(start+35),22.5,y),polar(sign*(start+35),25.2,y))
        for j in range(35):
            a = (start+j)*sign
            b = a+sign
            h = y-j*5.2/35
            segment(k,a,b,22.9,25.2,h,.32,None)
            k.line([polar(a,22.9,h+.012),polar(a,25.2,h+.012)],.04,BRASS,.024)
            k.tread(polar(a-sign*.05,24.05,h),polar(b+sign*.05,24.05,h-5.2/35),1.15,.33,257)
        for r in (22.94,25.13):
            for i in range(7):
                a,b = sign*(start+i*5),sign*(start+5+i*5)
                h = y-i*5.2/7
                banister(k,polar(a,r,h),polar(b,r,h-5.2/7))
                k.line([polar(a,r,h-.14),polar(b,r,h-.14)],.132,IRON,.315)
        # Between the iron string and the inside rail.
        link(k,polar(start*sign,22.49,y),polar(start*sign,22.96,y),.092)
        link(k,polar((start+35)*sign,22.49,y-5.2),polar((start+35)*sign,22.96,y-5.2),.092)


def arcade(k,w,key):
    hole = arch(0,-.1,w,4.49,1.2,22)
    with k.papered('kd_cream',1.6,shiny=True):
        k.wall(-HALF,-.2,HALF,4.92,0,None,[hole],deep=.19,reveal=IRON)
    k.around(hole,.205,0,.115,PATINA)
    k.around(hole,.053,.11,.064,BRASS)
    board(k,'kd_'+key,0,3.243,.19,3.78,.59)
    for x in (-1.71,1.71):
        k.tube([(x,3.46,.15),(x,4.98,.15)],.032,INK)
    k.solid(-HALF,-.28,-w/2,0,-.14,4.9,True)
    k.solid(w/2,-.28,HALF,0,-.14,4.9,True)
    k.tread((0,0,.24),(0,0,-2.98),w/2,.2,257)
    k.solid(-w/2,-3.17,w/2,-2.97,0,4,True)
    for s in SIDES:
        link(k,(s*w/2,0,0),(s*w/2,0,-3.1),.15,high=4)
    x,z,a = 0,0,0
    for i in range(8):
        k.put('kd_pass' if w==6 else 'kd_short',x,0,z,turn=a)
        if i<3:
            k.lamp(x,2.91,z-2.3,(4,3.16,2.25),.27)
        x -= 4.31*math.sin(a*D)
        z -= 4.31*math.cos(a*D)
        if i>=3:
            a += 18


def wall(k,i,level):
    y = level*5.2
    t = i*15
    with k.at(*polar(t,28,y),turn=t+180):
        passage = ({6:'main',12:'market',18:'docks'} if not level else {8:'rooms',16:'shop'} if level==1 else {}).get(i)
        if passage:
            arcade(k,5 if i in (8,16,18) else 6,passage)
        else:
            k.solid(-HALF-.04,-.23,HALF+.04,.01,-.14,5.21,True)
            for a,b,key in ((0,.21,'ku_soot'),(.21,1.12,'kd_wine'),(1.12,1.25,'kd_cream'),(1.25,1.39,'kd_wine'),
                            (1.39,4.24,'kd_cream'),(4.24,4.45,'kd_wine'),(4.45,5.18,'kd_cream')):
                with k.papered(key,1.6,shiny=True):
                    k.rect(-HALF,a,HALF,b,0,None)
            k.box(-HALF,1.088,0,HALF,1.14,.06,BRASS)
            k.box(-HALF,.18,0,HALF,.234,.08,INK)
        k.box(-HALF,4.69,0,HALF,4.83,.24,IRON)
        k.box(-HALF,4.65,.15,HALF,4.704,.249,BRASS)
        k.box(-HALF,0,0,-HALF+.19,4.83,.146,PATINA)
        k.line([(-HALF,3.1,.17),(-HALF,3.42,.17),(-2.95,4.46,.17),(-2.24,4.73,.17)],.155,IRON,.16)
        if level==2:
            k.box(-HALF,4.84,-.29,HALF,5.07,5.62,PATINA)
            k.box(-HALF,4.724,5.57,HALF,4.951,5.76,PATINA)
        light(k,(-1)**i*.6,3.66,2.57,4.88,3.55 if level else 4.78,.876)
        if passage:
            return
        if level==0 and i==0:
            board(k,'kd_map',0,2.41,.106,5.7,2.46)
            for s in SIDES:
                seat(k,s*1.64,1.3,turn=-s*5)
        elif level==0 and i in (3,9,15):
            name = {3:'flowers',9:'tea',15:'news'}[i]
            furniture(k,name,.15,1.24,(-1)**i*3,4.14,1.79,2.79)
            k.lamp(.16,2.02,2.28,(1.8,1.25,.71),.23)
            k.use('kd_'+name,0,1,2.1,1.43)
        elif not level and i==21:
            for x,key in ((-1.65,'lost'),(1.65,'luggage')):
                with k.at(x,0,.16):
                    k.box(-1.42,0,-.15,1.42,2.63,.02,NUT)
                    from deep_things import grille
                    grille(k,1.28)
                    board(k,'kd_'+key,0,2.457,.118,2.41,.37)
                    k.solid(-1.41,-.13,1.41,.246,0,2.55)
                    k.use('kd_'+key,0,1,.29,1.38)
        elif not level and i==22:
            for j in range(6):
                x = (j-2.5)*1.17
                furniture(k,'phone',x,.67,0,1.11,.96,2.38)
                k.lamp(x,1.95,.72,(.51,.38,.22),.08)
                k.use('kd_phone',x,1.25,1.06)
        elif level==2 and i==0:
            wood_door(k,2.4,'stairs',1.58)
            k.use('ku_steps',2.4,1,.12,1.5)
            with k.at(-2.4):
                k.box(-1.02,0,0,1.02,2.83,.085,NUT)
                k.rect(-.88,0,.88,2.37,.09,INK)
                for j in range(9):
                    for b in range(4):
                        x,z = -.864+j*.192,b*.56
                        k.bars([(x,z,.12),(x+.192,z,.12)],[(x+.192,z+.56,.12),(x,z+.56,.12)],.026,BRASS)
                board(k,'kd_lift',0,2.58,.133,1.6,.326)
                k.use('lift_ku_h1',0,1,.19,1.63)
                k.mark('lift',0,0,1.17)
            board(k,'kd_rail',0,2.07,.124,2.34,.42)
        elif level==1 and i%3==1:
            k.box(-2.65,0,.01,2.65,3.41,.154,NUT)
            for j in range(26):
                h = .105*j
                k.box(-2.51,h,.148,2.51,h+.092,.192,IRON if i%2 else PATINA)
            board(k,'kd_shop',0,3.04,.193,3.36,.53)
            for x in (-2.45,2.45):
                k.box(x-.087,0,.18,x+.087,3.34,.257,OAK)
        else:
            if (i+level)%3==0:
                wood_door(k,0,'office' if i==5 else 'staff')
            elif i%4==1:
                board(k,'kd_ad'+('soup','radio','holiday','boots')[((i//4)+level)%4],0,2.28,.114,2.4,1.6,edge=NUT)
            else:
                board(k,'kd_'+('up' if level else 'square'),0,2.36,.115,3.08,.59)
                board(k,'kd_ship',0,1.57,.13,.72,.72,edge=BRASS)
            for j in SIDES:
                board(k,'kd_p'+str((i*5+level*3+2*j)%12),j*2.54,2.07,.117,1.21,1.814,edge=NUT)
            if level<2 and i%3==2:
                seat(k,.12,1.13,turn=(i%5)-2)
                furniture(k,'bin',-1.86,1.26,i*17,.53,.53,.79)


def pit(k):
    for sign in SIDES:
        z = sign*7
        rail(k,(-15,0,z),(15,0,z))
        rail(k,(15,0,z),(19.5,0,z))
        rail(k,(15,0,z),(15,0,sign*2.48))
        k.box(-15,-1.14,z-.09,15,-.006,z+.09,IRON)
        for y in (-.96,-.22,-.074):
            k.box(-15,y,z-.146,15,y+.068,z+.146,BRASS if y==-.074 else PATINA)
        for x in range(-14,15,2):
            k.box(x-.09,-1.17,z-.163,x+.09,-.05,z+.163,INK)
        for x in (-12,-6,0,6,12):
            light(k,x,1.69,z,1.69,1.32,.71)
            k.tube([(x,0,z),(x,1.472,z)],.086,INK)
        k.box(14.98,-1.16,min(z,sign*2.45),15.1,0,max(z,sign*2.45),IRON)
    k.box(-15.1,-1.16,-7,-14.98,0,7,IRON)
    rail(k,(-15,0,-7),(-15,0,7))
    for z in (-1.75,0,1.75):
        k.tread((14.68,0,z),(15.14,0,z),.56,.21,257)
        k.box(14.66,-.23,z-.541,15.2,.01,z+.541,STEEL)
        for i in range(22):
            z1 = z-.522+i*.048
            k.box(14.67,.01,z1,15.06,.022,z1+.026,BRASS)
    for z in (-6.79,-4.44,-2.14,.16,2.46,4.91):
        furniture(k,'gate',19.5,z,180 if z>=.16 else 0,1.46,.45,1.12)
    # Collector's window on the wide aisle. Five openings between the gate piers.
    with k.at(19.5,0,6.052,turn=90):
        k.box(-.89,0,-.82,.89,2.65,-.744,NUT)
        k.box(-.89,0,-.74,.89,1,.76,JADE)
        k.box(-.94,.97,-.8,.94,1.06,.83,BRASS)
        k.box(-.94,2.39,-.88,.94,2.64,.83,NUT)
        for x in (-.83,.83):
            k.box(x-.045,1,.62,x+.045,2.45,.71,NUT)
        board(k,'ku_ticket',0,2.51,.852,1.5,.2)
        k.solid(-.89,-.84,.89,.76,0,2.62)
        k.lamp(0,2,.18,(1,.71,.38),.11)
    for z in (-6.922,6.922):
        k.box(19.38,0,z-.085,19.62,3.07,z+.085,PATINA)
    k.box(19.35,2.776,-7,19.65,3.05,7,IRON)
    k.box(19.32,2.84,-7,19.68,2.885,7,BRASS)
    for z in (-2.93,2.93):
        k.box(19.435,3,z-.053,19.565,4.7,z+.053,IRON)
    k.put('kd_board',19.5,3.897,0,turn=90)
    for z in (-3.29,3.61):
        board(k,'kd_entry' if z<0 else 'kd_exit',19.71,2.91,z,2.03,.32,90)
    k.use('ku_check',20.22,1,-2.14,1.24)


def build_hall():
    k = deep_room(62,62,27)
    k.floors.clear()
    with k.at(z=-31.35):
        with k.papered('kd_floor',3.36,shiny=True):
            outline = [polar(i*15-7.5,28.25)[::2] for i in range(24)]
            k.slab(outline,0,None,holes=[[(-15,-7),(15,-7),(15,7),(-15,7)]])
        for s in SIDES:
            k.tread((-28.23,0,s*17.615),(28.23,0,s*17.615),10.615,.46,257)
            k.tread((s*15,0,0),(s*28.23,0,0),7,.46,257)
            for r,thick,c in [(7.34,.17,WINE),(7.58,.065,PATINA),(7.72,.045,BRASS)]:
                z = r*s
                k.floor(-15-r+7,z-thick/2,15+r-7,z+thick/2,.007,c)
                x = s*(8+r)
                k.floor(x-thick/2,-r,x+thick/2,r,.007,c)
            k.lying('kd_compass',-3.21,s*15.61-3.21,3.21,s*15.61+3.21,.011,flags=SHINY,turn=0 if s>0 else 2)
        for r,c in ((21.38,IRON),(21.48,BRASS),(21.62,WINE)):
            k.line([polar(i*3.75,r,.008) for i in range(96)],.084,c,.012,closed=True)
        for i in range(24):
            for j in range(3):
                wall(k,i,j)
        gallery(k,5.2,85)
        gallery(k,10.4,40)
        dome(k)
        pit(k)
        for x,z,turn in [(-12,13,149),(12,-14,-31)]:
            with k.at(x,0,z,turn=turn):
                furniture(k,'booking',0,0,0,4.94,2.92,2.87)
                for s in SIDES:
                    k.lamp(s*1.21,1.927,.32,(1.66,1.02,.51),.225)
                    k.lamp(s*1.21,2.41,1.94,(2.83,1.96,1.08),.24)
                    k.use('ku_grille',s*1.17,1,1.49,1.63)
        for x,z,yaw in [(-17,10,-14),(16,-17,57),(-16,-15,-115)]:
            furniture(k,'trolley',x,z,yaw,.82,1.2,1.1)
        with k.at(*polar(-124,26.89,10.4),turn=56):
            for x in (-.86,.34):
                k.lathe([(.145,0),(.196,.39),(.175,.39),(.14,.19)],10,STEEL,(x,0,.17))
                k.tube([(x-.17,.34,.17),(x,.57,.17),(x+.17,.34,.17)],.016,INK)
                k.drum(x,.17,.195,0,.41)
            with k.at(1.31,0,.3,tilt=-15):
                for x in (-.32,.32):
                    k.box(x-.035,0,-.04,x+.035,3.68,.04,OAK)
                for h in np.arange(.24,3.62,.274):
                    k.box(-.35,h,-.025,.35,h+.04,.025,BRASS)
            k.solid(.91,-.56,1.7,.35,0,3.55)
    return k


def moving(k):
    for z in (-1.75,0,1.75):
        k.tread((-14.7,0,z),(14.7,17,z),.54,.36,257)
        k.box(-15.35,0,z-.52,-14.65,.027,z+.52,STEEL)
        for i in range(22):
            a = z-.51+i*.046
            k.box(-15.26,.028,a,-14.64,.039,a+.024,BRASS)
        k.bars([(-14.7,-.22,z)],[(14.7,16.78,z)],1.08,INK,.11, caps=True)
    for z in (-2.38,-1.123,-.627,.627,1.123,2.38):
        left,right = (-14.74,0,z),(14.74,17,z)
        k.bars([(-14.74,.204,z)],[(14.74,17.204,z)],.162,NUT,1.108,caps=True)
        for h,c,w in ((.157,BRASS,.11),(.81,BRASS,.112),(.938,PATINA,.12),(1.06,INK,.09)):
            k.tube([(-14.74,h,z),(14.74,h+17,z)],w,c,8)
        for j in range(84):
            a,b = j/84,(j+1)/84
            link(k,(-14.74+29.48*a,17*a,z),(-14.74+29.48*b,17*b,z),.16,-.21,1.105)
        if abs(z)>2:
            for j in range(10):
                f = (j+.25)/10
                x,h = -14.7+29.4*f,17*f
                k.lathe([(.14,h+.4),(.125,h+1.17),(.192,h+1.22)],8,BRASS,(x,0,z))
                k.lathe([(.154,h+1.22),(.185,h+1.39),(.14,h+1.48)],8,OPAL,(x,0,z),ao=.52)
                k.lamp(x,h+1.52,z,(1.28,.918,.52),.21)
                k.lamp(x,h+.42,z*1.16,(.71,.412,.205),.22)
    for z in (-.875,.875):
        for h,w,c in ((.13,1.012,IRON),(.8,.118,BRASS)):
            k.bars([(-14.74,h,z)],[(14.74,h+17,z)],.49,c,w,caps=True)
    # Enclosed machinery below the flights, doors and vents along its sides.
    for s in SIDES:
        with k.at(z=s*2.44,turn=0 if s==1 else 180):
            with k.papered('kd_cream',1.6,shiny=True):
                k.poly([(-14*s,0,0),(14.74*s,0,0),(14.74*s,16.614,0)][::s],None)
            with k.papered('kd_wine',1.6,shiny=True):
                k.rect(-11.93 if s>0 else -14.74,0,14.74 if s>0 else 11.93,1.096,.013,None)
            for i in range(-8,14,4):
                with k.at(i*s,0,.034):
                    if i in (-4,8):
                        wood_door(k,0)
                    else:
                        board(k,'kd_p'+str((i+11+s)%12),0,1.86,.12,1.22,1.83,edge=NUT)
                    k.box(-1.945,0,.012,-1.82,min(2.9,(i-2*s+14)*.57),.121,IRON)
                if i>=-4:
                    with k.at(i*s,4.04,.04):
                        k.box(-1.48,0,0,1.48,.68,.1,INK)
                        for j in range(6):
                            k.box(-1.416,.109*j,.1,1.416,.109*j+.034,.155,PATINA)
            for j in range(3):
                y = 5.41+j*3.18
                a = (y+.51)/17*29.4-14
                l,r = sorted((a*s,14.72*s))
                k.box(l,y,.011,r,y+.213,.068,WINE)
                k.box(l,y+.34,.011,r,y+.398,.052,BRASS)
                for x in np.arange(a+1.41,13.31,3.84):
                    k.picture('kd_ship',s*x-.417,y+.71,s*x+.417,y+1.544,.071)
            k.line([(-14*s,.01,.06),(14.74*s,16.624,.06)],.155,IRON,.31)
    for j in range(29):
        x = j-14.25
        k.solid(x,-2.45,x+1.01,2.45,-.5,(x+14.7)*17/29.4-.49,True)
    with k.at(14.73,0,0,turn=90):
        with k.papered('kd_cream',1.6):
            k.rect(-2.45,0,2.45,16.66,0,None)
        for i in range(1,6):
            k.box(-2.47,i*2.7,.01,2.47,i*2.7+.19,.14,IRON)
            if i%2:
                board(k,'kd_'+('square' if i==1 else 'up' if i==3 else 'rail'),0,i*2.7+1.21,.153,3.52,.69)
        wood_door(k,0,'staff',1.98)
        k.solid(-2.45,-.21,2.45,0,0,16.41,True)
    for sign in SIDES:
        k.line([(-14.66,.05,sign*2.438),(14.7,17.05,sign*2.438)],.098,BRASS,.092)


def bridge(k):
    # Four runs down the line. Split the island approach around a central pier.
    with k.papered('kd_floor',3.36,shiny=True):
        k.box(20.5,5.17,-15.78,23.5,5.6,15.78,None)
    k.tread((22,5.6,-15.78),(22,5.6,15.78),1.5,.43,257)
    for x in (20.54,23.46):
        k.line([(x,5.11,-15.8),(x,5.11,15.8)],.23,IRON,.36)
        k.line([(x,5.21,-15.8),(x,5.21,15.8)],.245,BRASS,.061)
    rail(k,(20.54,5.6,-13.02),(20.54,5.6,13.02))
    for s in SIDES:
        rail(k,(20.54,5.6,15.76*s),(23.46,5.6,15.76*s))
        for z,t in ((0,3.84),(6.25,15.76)):
            rail(k,(23.46,5.6,z*s),(23.46,5.6,t*s))
        for z in (7.29,13.34):
            for x in (20.88,23.12):
                k.lathe([(.33,0),(.33,.56),(.192,.69),(.171,4.44),(.31,4.91),(.36,5.18)],12,IRON,(x,0,s*z))
                k.drum(x,s*z,.325,0,5.15)
        for z,x,dx,half in [(14.39,20.5,-9.8,1.37),(5.04,23.5,7.25,1.205)]:
            z *= s
            k.tread((x,5.6,z),(x+dx,0,z),half,.32,257)
            for j in range(32):
                a,b = sorted((x+j*dx/32,x+(j+1)*dx/32))
                h = 5.6-j*.175
                k.box(a,h-.32,z-half,b,h,z+half,MILK)
                c = a if dx<0 else b
                k.box(c-.022,h,z-half,c+.022,h+.014,z+half,BRASS)
            for a in (z-half,z+half):
                banister(k,(x,5.6,a),(x+dx,0,a))
                k.line([(x,5.46,a),(x+dx,-.14,a)],.12,IRON,.365)
            k.bars([(x,5.29,z)],[(x+dx,-.31,z)],half*2,PATINA,.14)
            board(k,'kd_up',x-.44 if dx>0 else x+.44,4.74,z,2.23,.46,90 if dx>0 else -90)
        for z in (4.4,11.84):
            light(k,22,8.59,s*z,4+12*math.sqrt(1-(z/17)**2),4.61)
    board(k,'kd_square',20.32,4.85,0,4.61,.83,-90)


def vault(k):
    edge = math.asin(7/17)
    angles = np.r_[np.linspace(-math.pi/2,-edge,17)[:-1],np.linspace(-edge,edge,13),np.linspace(edge,math.pi/2,17)[1:]]
    def arc(x,a,offset=0):
        return x,4+(12-offset)*math.cos(a),(17-offset)*math.sin(a)
    for j,(a,b) in enumerate(zip(angles,angles[1:])):
        for x,t in [(-32,-15),(-15,15),(15,32)]:
            if x==-15 and abs((a+b)/2)<edge:
                continue
            with k.papered('kd_wine' if min(j,43-j) in (1,3,10) else 'kd_cream',1.6,shiny=True):
                k.poly([arc(x,a),arc(t,a),arc(t,b),arc(x,b)],None)
                # Run each course the same way over the curve.
                k.parts[-1][4][:] = [(x/1.6,j*.7),(t/1.6,j*.7),(t/1.6,(j+1)*.7),(x/1.6,(j+1)*.7)]
    for s in SIDES:
        # Tile the returns of the opening up to the iron coping.
        with k.papered('kd_wine',1.6,shiny=True):
            k.poly([(-15,14.89,s*7),(15,14.89,s*7),(15,16.11,s*7),(-15,16.11,s*7)][::-s],None)
            for a,b in zip(angles[16:28],angles[17:29]):
                points = [arc(15*s,a),arc(15*s,b)]
                k.poly((points+[(x,17,z) for x,y,z in points[::-1]])[::s],None)
        k.line([(-15,14.965,s*7),(15,14.965,s*7)],.19,BRASS,.11)
        k.box(-15,14.62,s*7-.17,15,14.94,s*7+.17,IRON)
        for x in range(-14,15,2):
            k.box(x-.09,14.49,s*7-.213,x+.09,15.94,s*7+.213,PATINA)
            for y in (14.83,15.44):
                k.box(x-.045,y,s*7-.232,x+.045,y+.092,s*7+.232,BRASS)
        for x in (-28,-19,-11,-4,4,11,19,28):
            path = [arc(x,s*a,.097) for a in angles[28 if abs(x)<15 else 22:]]
            k.line(path,.205,IRON,.231)
            k.line([arc(x,s*a,.228) for a in angles[28 if abs(x)<15 else 22:]],.243,PATINA,.061)
            k.box(x-.18,0,s*16.83-.17,x+.18,4.17,s*16.83+.17,IRON)
            k.box(x-.32,3.56,s*16.8-.22,x+.32,4.21,s*16.8+.22,PATINA)
            k.solid(x-.19,s*16.83-.21,x+.19,s*16.83+.21,0,4.21)
        with k.at(z=s*17,turn=180 if s>0 else 0):
            for a,b,key in [(0,.16,'ku_soot'),(.16,1,'kd_wine'),(1,1.2,'kd_cream'),(1.2,1.4,'kd_wine'),(1.4,4,'kd_cream')]:
                with k.papered(key,1.6,shiny=True):
                    k.rect(-32,a,32,b,0,None)
            k.box(-32,.98,0,32,1.042,.07,BRASS)
            for x in range(-30,32,4):
                k.picture('kd_band',x-2,3.23,x+2,3.81,.012)
            edges = [-32,-28,-19,-11,-4,4,11,19,28,32]
            for i,(l,r) in enumerate(zip(edges,edges[1:])):
                x = (l+r)/2
                with k.at(x):
                    hole = arch(0,.038,r-l-.51,3.76,.79)
                    k.around(hole,.103,.03,.124,IRON)
                    if i%2:
                        board(k,'kd_square',0,2.14,.16,3.86,.68)
                        for j in SIDES:
                            board(k,'kd_p'+str((i*2+j*s)%12),j*2.86,1.92,.131,1.21,1.82,edge=NUT)
                    elif i not in (0,8):
                        for j in (-1,0,1):
                            board(k,'kd_p'+str((i*3+j+s)%12),j*1.85,1.921,.137,1.376,2.064,edge=NUT)
                    else:
                        wood_door(k,0)
                    if abs(x)<10 or abs(x)>21 and abs(x)<27:
                        seat(k,.017*i,.822,turn=i*s*.72)
                        furniture(k,'bin',-1.92,.744,17*i,.53,.53,.8)
        for y in (3.86,3.927,4.011):
            k.tube([(-32,y,16.747*s),(32,y,16.747*s)],.031,INK)
        for x in range(-28,32,7):
            z = 14.04
            if 10<=x<=23:
                continue
            light(k,x,3.84,s*z,4+12*math.sqrt(1-(z/17)**2),4.92)
        for x in (-30,-24,-18,-12,-6,0,6,12,18,26,31):
            z = s*7.515
            if x in (18,26):
                continue
            light(k,x,4.246,z,14.93,7.63,1.04)
        for x in (-22,-7,7):
            with k.at(x,0,s*6.6,turn=90):
                k.box(-1.28,14.57,-.079,1.26,14.763,.079,IRON)
                for j in SIDES:
                    board(k,'kd_'+('east' if s==1 else 'west'),0,3.03,j*.052,2.75,.535,90-90*j)
                    k.tube([(j*1.16,3.28,0),(j*1.16,14.772,0)],.033,IRON)
                    if abs(x)>15:
                        k.line([(j*1.16,14.67,0),(j*1.16,15.57,0)],.098,IRON)
        k.lamp(-7,12,s*5,(10,7.25,4.78),1)
        k.lamp(7,12,s*5,(10,7.25,4.78),1)
    with k.at(y=16,tilt=-90):
        k.window(-15,-7,15,7,0,clear=.62)


def tracks(k):
    for s in SIDES:
        z = 10.1*s
        k.solid(-32,z-1.636,32,z+1.636,-1,4.1,True)
        k.floor(-32,z-1.71,32,z+1.71,-.836,'gravel')
        for x in np.arange(-31.91,32,.58):
            k.box(x-.104,-.835,z-1.46,x+.104,-.752,z+1.46,NUT)
        for d in (-1.276,-.72,.72,1.276):
            k.box(-32,-.756,z+d-.045,32,-.63,z+d+.045,INK)
            k.box(-32,-.633,z+d-.064,32,-.592,z+d+.064,STEEL)
        for d in SIDES:
            a = z+d*1.7
            k.box(-32,-.86,a-.045,32,-.056,a+.045,IRON)
            k.box(-32,-.105,a-.114,32,.004,a+.114,MILK)
            b = a+d*.487
            k.floor(-32,b-.068,32,b+.068,.012,BRASS)
            for x in range(-28,31,7):
                with k.at(x,0,a+(.292*d),turn=90+90*d):
                    k.lying('ku_gap',-.83,-.101,.83,.101,.016)
            for y in (-.64,-.49,-.42,-.334):
                k.tube([(-32,y,a-d*.09),(32,y,a-d*.09)],.034,SOOT)
        for x in (-25,-19,-12,-4,4,12,19,25):
            k.use('ku_board',x,1,s*8.24,1.63)
    for s in SIDES:
        with k.at(32*s,0,0,turn=-90*s):
            for i,x in enumerate((-10.1,10.1)):
                hole = arch(x,-1,4.26,5.22,2.12,20)
                with k.papered('kd_cream',1.6,shiny=True):
                    k.wall(-17 if i==0 else 0,-1.18,0 if i==0 else 17,4.88,0,None,[hole],deep=.27,reveal=INK)
                k.around(hole,.218,.01,.157,WINE)
                k.around(hole,.067,.151,.05,BRASS)
                with k.at(x+(-2.47 if x>0 else 2.47),0,.35):
                    k.box(-.052,0,-.08,.052,3.27,.08,IRON)
                    k.box(-.235,2.34,-.171,.235,3.43,.13,INK)
                    for j in range(3):
                        c = ('gloss',rgb(255,54,16) if j==2 else rgb(45,241,104),ALWAYS)
                        k.tube([(0,2.551+.33*j,.13),(0,2.551+.33*j,.2)],.121,c if j==(2 if s*x>0 else 0) else SOOT,10,ao=.43)
                a,b,angle = x,-1.86,0
                for j in range(21):
                    k.put('kd_ring',a,0,b,turn=90+angle)
                    if j%3==1:
                        k.put('kd_light',a+1.67,2.31,b,turn=13*j,scale=.45)
                        k.put('kd_drop',a+1.67,2.31,b)
                        k.lamp(a+1.67,2.31,b,(.91,.64,.33),.18)
                    a -= 4*math.sin(angle*D)
                    b -= 4*math.cos(angle*D)
                    angle += 1.24
            with k.papered('kd_cream',1.6,shiny=True):
                k.poly([(17*math.cos(a),4+12*math.sin(a),-.013) for a in np.linspace(0,math.pi,45)],None)
            for x in (-4.68,4.68):
                board(k,'kd_square',x,2.13,.12,4,.68)
                for j in SIDES:
                    board(k,'kd_p'+str(int(4+x+j)%12),x+1.05*j,3.74,.12,1.11,1.66)
            for r in (5.05,6.1,7.22,9.2,11.46):
                w = 17*math.sqrt(1-((r-4)/12)**2)
                k.box(-w,r,0,w,r+.154,.101,WINE)
            board(k,'kd_map',0,8.246,.13,6.53,2.81)
            light(k,0,5.84,1.24,15.92,7.31,1.19)


def build_deep():
    k = deep_room(64,34,16)
    k.floors.clear()
    with k.at(z=-17.35):
        for a,b in [(-17,-11.8),(-8.4,8.4),(11.8,17)]:
            with k.papered('kd_floor',3.36,shiny=True):
                k.floor(-32,a,32,b,0,None)
            k.tread((-32,0,(a+b)/2),(32,0,(a+b)/2),(b-a)/2,.65,257)
        moving(k)
        bridge(k)
        tracks(k)
        vault(k)
        for x in (-26,-20):
            for s in SIDES:
                seat(k,x,s*.46,turn=(90-90*s)+s*(x+22))
                furniture(k,'bin',x-1.83,s*.44,x*3,.54,.54,.82)
            light(k,x,3.19,0,16,4.18)
        furniture(k,'trolley',-27,4.47,21,.82,1.2,1.11)
    return k
