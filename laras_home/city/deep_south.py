"""South Side. The lift shaft is at (0,0) in the round well."""
import math
import numpy as np

import paint_deep_ab
import deep_train
from kit import rgb, arch, disc
from room_kit import SHINY, ALWAYS, GLASS
from places_under import deep_room
from things_under import board, cage, OAK, MILK, STEEL, INK
from deep_things import NUT, PATINA, SOOT
from deep_hall import polar, link, light, wood_door, SIDES

IRON = ('gloss',rgb(28,32,34),SHINY)
BRASS = ('gloss',rgb(105,78,45),SHINY|0x2000)
STONE = ('gloss',rgb(127,118,106),SHINY)
RUBBED = ('gloss',rgb(168,137,94),SHINY|0x2000)
WINE = ('gloss',rgb(90,24,29),SHINY)


def lantern(k):
    # Warm opal glass between bronze rims.
    k.lathe([(.046,-.43),(.074,-.36),(.124,-.34),(.195,-.29),(.19,-.248)],8,BRASS)
    k.lathe([(.19,-.255),(.272,.226)],8,('gloss',rgb(255,218,174),ALWAYS),ao=.259)
    k.lathe([(.274,.211),(.312,.252),(.313,.279),(.159,.413),(.089,.432),(.052,.56)],8,IRON)
    for y,r in ((-.263,.203),(.236,.302),(.308,.28),(.421,.145)):
        k.lathe([(r,y),(r,y+.024)],8,RUBBED)
    for i in range(8):
        with k.at(turn=i*45):
            k.line([(.192,-.287,0),(.28,.26,0),(.143,.412,0)],.022,IRON)


def lift_car(k):
    for y in (.065,2.52):
        k.lathe([(.96,y-.079),(1.13,y),(1.06,y+.11)],12,NUT)
        k.lathe([(1.14,y),(1.14,y+.036)],12,BRASS)
    k.lathe([(1.095,2.57),(.75,2.89),(.17,3.1)],12,IRON)
    k.lathe([(.34,2.36),(.34,2.51)],12,('gloss',rgb(255,199,122),ALWAYS),ao=.36)
    for i in range(12):
        with k.at(turn=30*i):
            k.tube([(0,.12,1.03),(0,2.54,1.03)],.043,BRASS,8)
            k.line([(0,2.58,1.09),(0,3.1,.16)],.037,BRASS)
            with k.at(turn=15):
                k.box(-.289,.19,.966,.289,.37,1.019,IRON)
                k.box(-.286,1,.973,.286,1.09,1.027,BRASS)
                for j in range(4):
                    x = -.265+.134*j
                    k.bars([(x,.37,1),(x+.134,.37,1)],[(x+.134,1,1),(x,1,1)],.019,BRASS)


MODELS = {'kd_ab_lift':lift_car,'kd_ab_light':lantern}
CENTRE = 26.35
HALF = 11*math.tan(math.pi/12)


def deck(k,x,z,u,v,y=0):
    with k.papered('ab_slab',1.8,shiny=True):
        k.floor(x,z,u,v,y,None)
    k.tread((x,y,(z+v)/2),(u,y,(z+v)/2),(v-z)/2,.34,257)


def line(k,i,z,s):
    # s points from the train to the platform. Track and edge marks stay
    # in room coordinates even where the builder uses a centred frame.
    edge = z+1.7*s
    k.mark(f'track_{i}',0,0,z,90 if i==0 else -90)
    k.mark(f'edge_{i}',-32,0,edge)
    k.mark(f'edge_{i}b',32,0,edge)
    k.solid(-32,z-1.64,32,z+1.64,-1,3.76,True)
    with k.at(z=z,turn=0 if s==1 else 180):
        deep_train.rails(k,32,False)
        k.box(-32,-.91,1.7,32,-.02,1.83,IRON)
        k.box(-32,-.108,1.7,32,.002,1.94,MILK)
        k.floor(-32,2.09,32,2.216,.007,BRASS)
        k.floor(-32,2.226,32,2.31,.006,SOOT)
        k.quads([[(x,.009,2.228),(x,.009,2.306),(x+.048,.009,2.306),(x+.048,.009,2.228)]
                 for x in np.arange(-31.92,31.96,.096)],STEEL)
        for x in (-27.5,-19.3,-11.9,-3.7,3.7,11.9,19.3,27.5):
            k.lying('ku_gap',x-.63,1.93,x+.63,2.083,.011,turn=2)
        for y in (-.52,-.41,-.28):
            k.tube([(-32,y,1.64),(32,y,1.64)],.034,SOOT)
        for sign in SIDES:
            for j in range(7):
                k.put('kd_t_tunnel',sign*(38+12*j),0,0,turn=180*(j%2))
            k.put('kd_t_end',116*sign,0,0,turn=-90*sign)


def lining(k,w,h):
    with k.papered('ab_glaze',.9,shiny=True):
        k.rect(-w,0,w,h,0,None)
    for a,b in ((0,1.05),(1.2,1.35),(h-.9,h-.75)):
        with k.papered('kd_wine',.6,shiny=True):
            k.rect(-w,a,w,b,.01,None)
    k.box(-w,.04,0,w,.18,.065,IRON)
    for y in (1.06,1.35,h-.91,h-.68):
        k.box(-w,y-.038,.01,w,y+.036,.066,WINE)
        k.box(-w,y+.035,.01,w,y+.056,.071,BRASS)
    k.box(-w,h-.41,0,w,h-.26,.138,STONE)
    k.box(-w,h-.27,0,w,h-.12,.201,IRON)
    if w<4:
        for x in (-w+.144,w-.144):
            k.box(x-.133,0,0,x+.133,h-.38,.153,STONE)
            k.box(x-.176,h-1.41,.014,x+.176,h-1.26,.23,WINE)
        for u,v in ((0,WINE),(.162,STONE)):
            arc = [(2.71*math.cos(t),h-1.37+(.71+u)*math.sin(t),.184) for t in np.linspace(0,math.pi,19)]
            k.line(arc,.104,v,.129,up=(0,0,1))
        if h>6:
            k.box(-.072,4.24,.01,.072,h-1.03,.12,STONE)


def end(k,w,h,tracks):
    holes = [arch(x,-1,3.86,5.04,1.92,20) for x in tracks]
    with k.papered('ab_glaze',.9,shiny=True):
        k.wall(-w,-1.18,w,h,0,None,holes,deep=.18,reveal=IRON)
    for x in np.arange(-w+.83,w,2.42):
        if min(abs(x-t) for t in tracks)>2.37:
            k.box(x-.082,0,0,x+.082,h,.135,IRON)
            k.box(x-.144,.13,0,x+.144,.27,.19,BRASS)
    for y in np.arange(4.51,h,1.61):
        k.box(-w,y,0,w,y+.18,.086,WINE)
    for x in np.arange(-w+2.04,w-1.64,4.84):
        if min(abs(x-t) for t in tracks)>3.64:
            board(k,'kd_ab_sea' if w<13 else 'kd_ab_south',x,2.19,.17,3.07,.59)
    for a,hole in zip(tracks,holes):
        with k.at(a-math.copysign(2.45,a),0,.16):
            k.box(-.057,0,-.067,.057,3.24,.067,IRON)
            k.box(-.18,2.31,-.107,.18,3.2,.11,INK)
            for j in range(3):
                y = 2.49+.27*j
                k.tube([(0,y,.117),(0,y,.164)],.096,('gloss',rgb(36,244,153),ALWAYS) if not j else SOOT,10,ao=.28)
        k.around(hole,.16,0,.083,WINE)
        k.around(hole,.043,.08,.043,BRASS)


def platform_vault(k):
    # Along each track a shallow brick barrel opens to the aisles.
    path = [(4.17+2.05*math.sin(t),18.88+7.04*math.cos(t)) for t in np.linspace(0,math.pi,25)]
    with k.papered('ab_glaze',.9,shiny=True):
        for (y,z),(h,q) in zip(path,path[1:]):
            k.poly([(-32,h,q),(32,h,q),(32,y,z),(-32,y,z)],None)
        k.rect(-32,4.17,32,6.24,11.84,None)
    for x in range(-28,32,4):
        with k.papered('kd_wine',.6,shiny=True):
            k.line([(x,y-.065,z) for y,z in path],.59,None,.258)
        for sign in SIDES:
            k.line([(x+.312*sign,y-.09,z) for y,z in path],.069,BRASS,.263)
        k.box(x-.36,3.91,11.69,x+.36,4.28,12.04,IRON)
        k.box(x-.39,4.04,11.63,x+.39,4.11,12.11,BRASS)
        if abs(x)>11:
            k.box(x-.27,3.31,11.71,x+.27,3.97,11.99,WINE)
            k.line([(x,3.36,11.75),(x,3.98,12.48),(x,4.67,12.99)],.17,IRON)
    for x in (-24,-16,16,24):
        board(k,'kd_ab_south',x,4.67,11.93,3.39,.65)


def platforms(k):
    deck(k,-32,-18.8,32,18.8)
    outline = [polar(a,11/math.cos(math.pi/12))[::2] for a in range(-15,345,30)]
    with k.papered('ab_glaze',.9,shiny=True):
        k.slab([(-32,-25.92),(32,-25.92),(32,25.92),(-32,25.92)],6.24,None,up=False,holes=[outline])
    for i,s in enumerate((1,-1)):
        with k.at(turn=90-90*s):
            platform_vault(k)
        line(k,i,s*20.5,-s)
        with k.at(s*32,0,0,turn=-90*s):
            end(k,25.92,6.25,(-20.5,20.5))
        with k.at(0,0,s*25.92,turn=90+90*s):
            lining(k,32,6.24)
            k.box(-32,-1,0,32,0,3.66,IRON)
            k.box(-32,-.02,0,32,.012,3.66,MILK)
            for x in range(-28,32,8):
                board(k,'kd_ab_south',x,2,.09,3.4,.65)
                for j in SIDES:
                    board(k,'kd_p'+str((x//8+2*j)%6),x+2.83*j,2.09,.11,1.13,1.69,edge=IRON)
                k.box(x-.068,3,0,x+.068,6.24,.21,IRON)
        for x in range(-29,32,6):
            light(k,x,3.62,s*16,6.24,8)
            light(k,x,3.79,s*23.2,6.24,5)
        for x in (-26,-19,-13,13,19,26):
            light(k,x,3.65,s*6,6.24,7)


def shaft(k):
    for x in SIDES:
        for z in SIDES:
            k.box(1.12*x-.09,0,1.12*z-.09,1.12*x+.09,31,1.12*z+.09,IRON)
            k.tube([(1.04*x,0,1.04*z),(1.04*x,30,1.04*z)],.036,BRASS,8)
    for y in range(0,31,3):
        for a in range(0,360,90):
            with k.at(turn=a):
                if y or a:
                    k.box(-1.21,y,1.04,1.21,y+.16,1.23,IRON)
    k.solid(-1.18,-1.21,1.18,1.22,2.7,31,True)
    # The upper landing looks into the open shaft through a closed lattice.
    for j in range(8):
        x = -.78+.195*j
        for i in range(5):
            y = 24.14+.44*i
            k.bars([(x,y,1.16),(x+.195,y,1.16)],[(x+.195,y+.44,1.16),(x,y+.44,1.16)],.025,BRASS)
    board(k,'kd_lift',0,26.6,1.18,1.49,.26)
    cage(k,0,.79,0,'ku_h2')
    k.solid(-1.18,-1.21,1.18,-.83,0,2.7,True)
    for s in SIDES:
        with k.at(1.06*s,0,0):
            k.solid(-.13,-1.21,.13,1.21,0,2.7,True)
    k.put('kd_ab_lift',0,8.28,0)
    for y in (2.69,8.21,11.37):
        for a in range(0,360,90):
            with k.at(turn=a):
                k.box(-1.23,y-.049,1.1,1.23,y+.043,1.25,BRASS)
                k.box(-1.23,y+.041,1.12,1.23,y+.065,1.252,BRASS)
    for h in (2.79,5.94,8.24,11.31,17.93,23.84):
        for s in SIDES:
            for t in SIDES:
                k.lathe([(.148,h),(.174,h+.036),(.174,h+.094),(.144,h+.133)],8,RUBBED,(1.12*s,0,1.12*t))
    k.lamp(0,10.41,0,(9.41,5.57,2.66),.28)
    for s in SIDES:
        k.tube([(.13*s,11.34,0),(.13*s,32.41,0)],.031,IRON)
    k.tube([(0,30.1,0),(0,32.43,0)],.39,IRON,16)
    k.box(-1.24,30.12,-1.24,1.24,30.46,1.24,IRON)
    k.mark('lift_foot',0,0,1.89,180)
    k.mark('lift_top',0,24,1.89,180)
    for a in range(0,360,90):
        with k.at(turn=a):
            for s in SIDES:
                for j in range(15):
                    y = 2*j
                    k.line([(s*.78,y,1.14),(s*1.11,y+1,1.14),(s*.78,y+2,1.14)],.067,IRON)
                k.box(s*.78-.04,0,1.09,s*.78+.04,30,1.18,IRON)
    for r,m in ((1.75,IRON),(2.3,WINE),(2.44,BRASS),(5.8,WINE),(5.98,BRASS)):
        k.line([polar(a,r,.01) for a in range(0,360,4)],.17 if m==WINE else .052,m,.014,closed=True)
    k.lamp(2.37,4.4,1.5,(23,17,11),.59)
    k.lamp(-2.8,4.4,-1,(6,4,3),.59)


def balustrade(k,path):
    pts = np.asarray(path)
    k.tube(pts+[0,1.061,0],.053,BRASS,8)
    k.tube(pts+[0,1.107,0],.022,RUBBED,5)
    for h in (.107,.941):
        k.line(pts+[0,h,0],.057,IRON)
    p = np.vstack([pts[:-1],(pts[:-1]+pts[1:])*.5])
    k.bars(p,p+[0,1.035,0],.033,INK)
    for a,b in zip(pts,pts[1:]):
        link(k,a,b,.096)
    for a in pts[::6]:
        k.lathe([(.083,0),(.083,.18),(.055,.24),(.046,.88),(.071,.95),(.071,1.12)],7,IRON,a)
        k.lathe([(.069,1.09),(.083,1.15),(.035,1.21)],8,BRASS,a)


def wedge(k,a,b,r,s,y,h):
    p = [polar(a,r,y),polar(a,s,y),polar(b,s,y),polar(b,r,y)]
    with k.papered('ab_slab',1.8,shiny=True):
        k.poly(p,None)
    if r>6.5 or b-a>5:
        k.poly([(x,y-h,z) for x,_,z in p[::-1]],MILK)
    k.line([polar(a,r,y-h/2),polar(b,r,y-h/2)],.093,IRON,h)


def stairs(k):
    # Each stair climbs one turn in three flights. Both land on each
    # gallery, through a two metre opening in the outer handrail.
    for j in range(1,4):
        y = 8*j
        for i in range(72):
            a = i*5-2.5
            with k.at(turn=i*5):
                k.tread((0,y,9.17),(0,y,11.37),.515,.31,257)
            wedge(k,a,a+5,9.2,11.42,y,.32)
        for start in (0,180):
            angle = start+j*120
            balustrade(k,[polar(a,9.23,y) for a in np.linspace(angle+7.5,angle+172.5,85)])
            wedge(k,angle-7.5,angle+7.5,6.2,9.28,y,.31)
            with k.at(turn=angle):
                k.tread((0,y,6.16),(0,y,9.28),1.18,.31,257)
            if j<3:
                balustrade(k,[polar(a,6.23,y) for a in np.linspace(angle-7.5,angle+7.5,7)])
            if j==3:
                balustrade(k,[polar(angle+7.5,r,y) for r in np.linspace(6.23,9.18,7)])
            for i in range(48):
                a,b = [angle-112.5+t*105/48 for t in (i,i+1)]
                h = y-8+i/6
                wedge(k,a,b,6.2,9.2,h,.32)
                k.poly([polar(b,6.2,h),polar(b,9.2,h),polar(b,9.2,h+1/6),polar(b,6.2,h+1/6)],STONE)
                k.poly([polar(a,6.2,h-.32),polar(b,6.2,h-.32+1/6),polar(b,9.2,h-.32+1/6),polar(a,9.2,h-.32)],IRON)
                k.line([polar(a,6.2,h+.007),polar(a,9.2,h+.007)],.036,BRASS,.017)
                k.tread(polar(a-.11,7.7,h),polar(b+.11,7.7,h+1/6),1.524,.34,257)
            for r in (6.23,9.16):
                path = np.array([polar(angle-112.5+i*105/48,r,y-8+i/6) for i in range(49)])
                k.line(path-[0,.145,0],.132,IRON,.346)
                k.line(path-[0,.24,0],.15,PATINA,.064)
                balustrade(k,path)
    # A short viewing apron. Keep the middle clear above the tea barrow.
    for side in SIDES:
        k.box(.9*side-.05,23.73,5.26,.9*side+.05,24,6.31,IRON)
    k.tread((-.96,24,5.97),(.96,24,5.97),.31,.22,257)
    with k.of(group=GLASS,dark=True,shade=False):
        k.floor(-.89,5.25,.89,6.25,24,'glass')
        k.floor(-.89,5.25,.89,6.25,23.97,'glass',up=False)
    # The rail bows outward over the floor so a visitor can look down.
    for x in (-.94,.94):
        k.line([(x,23.81,5.76),(x,24.13,5.25),(x,25.05,5.25)],.062,IRON)
    k.tube([(-.94,25.06,5.25),(.94,25.06,5.25)],.043,BRASS)
    k.solid(-.96,5.56,.96,5.69,23.9,25.06)
    with k.of(group=GLASS,dark=True,shade=False):
        k.rect(-.94,24.07,.94,25.06,5.25,'glass')
    for side in SIDES:
        balustrade(k,[(side*.93,24,z) for z in np.linspace(5.25,6.23,4)])
    # Approach the lift from the opposite gallery, round its west side.
    for x,z,u,v in ((-.96,-6.24,.96,-1.2),(-2.44,-2.42,-.95,2.41),(-.96,1.12,.96,2.41)):
        k.box(x,23.71,z,u,24,v,IRON)
        deck(k,x,z,u,v,24.006)
    for x,z,u,v in ((.93,-6.21,.93,-1.17),(-.93,-6.21,-.93,-2.39),
                    (-.93,-2.39,-2.41,-2.39),(-2.41,-2.39,-2.41,2.38),
                    (-2.41,2.38,.93,2.38),(.93,2.38,.93,1.17)):
        balustrade(k,[(x+(u-x)*t,24,z+(v-z)*t) for t in np.linspace(0,1,9)])


def dome(k):
    rows = [(11.46,28),(10.67,29.36),(8.8,30.71),(6.3,31.68),(3.5,32.22),(.2,32.44)]
    for a in range(0,360,10):
        for (r,y),(s,h) in zip(rows,rows[1:]):
            with k.of(shade=False,skylight=True):
                k.poly([polar(a,r,y),polar(a,s,h),polar(a+10,s,h),polar(a+10,r,y)],
                       ('@kd_ab_glass',None,SHINY|0x1000),uv=[(0,1),(0,0),(1,0),(1,1)])
        k.line([polar(a,r-.02,y-.046) for r,y in rows],.31 if a%30==0 else .126,IRON,.19)
    for r,y in (rows[0],rows[2],rows[4]):
        k.tube([polar(a,r,y-.06) for a in range(0,360,10)],.137,IRON,8,closed=True)
    with k.at(y=29,tilt=-90):
        k.window(-7,-7,7,7,0,clear=.75)


def walls(k):
    for a in range(0,360,30):
        with k.at(*polar(a,11),turn=a+180):
            if a%180 in (30,150):
                h = arch(0,-.12,5.05,5.48,2.08,22)
                with k.papered('ab_glaze',.9,shiny=True):
                    k.wall(-HALF,-.2,HALF,8,0,None,[h],deep=.42,reveal=MILK,back=True)
                k.around(h,.38,0,.145,WINE)
                k.around(h,.07,.146,.064,BRASS)
                k.around(h.grown(.29),.077,.146,.043,IRON)
                with k.at(z=-.42,turn=180):
                    k.around(h,.38,0,.159,WINE)
                    k.around(h,.07,.159,.061,BRASS)
                    k.around(h.grown(.29),.077,.161,.064,WINE)
                for s in SIDES:
                    x = s*(HALF+2.525)/2
                    k.solid(x-.21,-.42,x+.21,0,0,8,True)
            else:
                lining(k,HALF,8)
                k.solid(-HALF,-.3,HALF,0,0,8,True)
                with k.at(z=-.3,turn=180):
                    lining(k,HALF,6.24)
                    board(k,'kd_ab_south',0,3.25,.14,3.42,.65)
                    for v in SIDES:
                        board(k,'kd_p'+str((a//30+v+3)%6),1.48*v,1.83,.16,1.17,1.68,edge=NUT)
                wood_door(k,0)
            for y in (8,16,24):
                with k.at(y=y):
                    height = 8 if y<24 else 4
                    lining(k,HALF,height)
                    k.solid(-HALF,-.3,HALF,0,0,height,True)
                    light(k,-1.28,2.82,1.05,height,4.31,.82)
                    if height>4:
                        if (a//30+y//8)%3:
                            for j in SIDES:
                                k.tube([(j*1.23,5.36,0),(j*1.23,5.36,.13)],.658,NUT,24)
                                hole = disc(j*1.23,5.36,.587,24)
                                k.ngon(hole,.146,('@kd_ab_lace',None,ALWAYS),
                                       uv=(hole.p-(j*1.23,5.36))*(.85,-.85)+.5,ao=.079)
                                k.put('kd_ab_posies',j*1.23,4.77,.27,turn=j*2.2,scale=1.14)
                        else:
                            board(k,'kd_p'+str((a//30+int(y/8))%6),0,5.35,.069,1.29,1.96,edge=NUT)
                        k.box(-HALF,4.11,0,HALF,4.21,.092,WINE)
                        k.box(-HALF,4.19,0,HALF,4.26,.132,BRASS)
                        k.lamp(.24,5.79,1.54,(2.12,1.62,1.03),.37,group=0)
                    if a%60==0:
                        wood_door(k,.58,'stairs' if a==0 and y==24 else 'staff')
                        if a==0 and y==24:
                            k.use('ku_steps',.58,1,.23,1.65)
                            k.mark('steps',.58,0,4.92)
                            with k.at(1.93,0,1.13):
                                k.lathe([(.32,0),(.39,.11),(.44,.72),(.49,.79),(.47,.86)],16,BRASS)
                                k.put('kd_ab_fern',0,.83,0,scale=1.92,turn=81)
                                k.put('kd_ab_fern',0,.91,0,scale=1.41,turn=13)
                                k.drum(0,0,.45,0,1.09)
                        else:
                            k.put('kd_ab_fern',-1.6,2.37,.52,turn=a+y,scale=1.65)
                            k.lathe([(.12,2.06),(.36,2.24),(.41,2.41)],9,NUT,(-1.6,0,.52))
                            k.line([(-1.6,2.31,0),(-1.6,2.31,.53)],.08,BRASS)
                    else:
                        k.tube([(0,2.18,0),(0,2.18,.13)],.841,NUT,32)
                        hole = disc(0,2.18,.741,32)
                        k.ngon(hole,.155,('@kd_ab_lace',None,ALWAYS),uv=(hole.p-(0,2.18))*(.672,-.672)+.5,ao=.15)
                        k.tube([(x,2.18+y,.174) for x,y in disc(0,0,.776,32).p],.026,BRASS,6,closed=True)
                        k.put('kd_ab_fern',-.74,1.43,.38,turn=y+a,scale=.73)
                        k.put('kd_ab_fern',.74,1.46,.37,turn=y-a,scale=.76)
                        k.put('kd_ab_posies',0,1.39,.29,turn=(a+y)%9-4)
                        for x in (-.25,.25):
                            k.box(x-.02,1.46,.16,x+.02,2.89,.19,IRON)
            k.box(-HALF,0,0,-HALF+.21,28,.22,IRON)
            light(k,-2.63,3.56,.52,7.91,4,.78)
            if a%180 in (30,150):
                for j in SIDES:
                    k.box(2.67*j-.124,0,.029,2.67*j+.124,2.13,.144,WINE)
            else:
                board(k,'kd_ab_south',0,3.3,.13,3.48,.66)
                for j in SIDES:
                    board(k,'kd_p'+str((a//30+j)%6),j*1.82,1.95,.121,1.04,1.56,edge=IRON)


def build_south():
    k = deep_room(64,52,34)
    k.floors.clear()
    with k.at(z=-CENTRE):
        platforms(k)
        aisles(k)
        walls(k)
        stairs(k)
        shaft(k)
        dome(k)
        tea(k)
        posts(k)
        waiting(k)
    return k


def waiting(k,sea=False):
    # Four groups per platform. Leave the full width of the eight door
    # approaches clear, even where a group spills into a second row.
    n = 0
    for i in range(2):
        s = 1 if sea or i else -1
        edge = (-18,-30)[i] if sea else -18.8*s
        turn = 180 if s>0 else 0
        for x in (-30.35,-24,-22.68,-16.57,-15.05,-8.76,-7.43,-.58,.72,7.12,8.54,14.84,16.21,22.78,24.08,30.24):
            for row in range(2):
                u = x+k.r.uniform(-.16,.16)
                v = edge+s*(1.16+row*1.35+k.r.uniform(-.25,.25))
                k.mark(f'stand_{n}',u,0,v,turn+k.r.uniform(-38,38))
                n += 1
        for j,x in enumerate(((-12,4,12,27) if sea else (-25,-16,16,25))):
            z = edge+s*(6.83 if sea else 5.46)
            yaw = turn+(-1)**j*(1.25+j*.71+i*.34)
            with k.at(x,0,z,turn=yaw):
                k.put('kd_bench',0,0,0)
                for side in SIDES:
                    with k.at(x=side*1.066):
                        k.tube([(0,.034,.22),(0,.35,.15),(0,.59,.16),(0,.69,.094),(0,.69,-.21)],.037,IRON)
                        for y,z,r in ((.33,-.016,.136),(.554,.041,.082)):
                            k.tube([(0,y+r*math.sin(t),z+r*math.cos(t)) for t in np.arange(12)*math.pi/6],.018,IRON,5,closed=True)
                        k.tube([(0,.69,-.21),(0,.69,.104)],.039,BRASS)
                k.solid(-1.25,-.34,1.25,.29,0,1.04)
                for a in (-.78,0,.78):
                    k.mark(f'sit_{len(k.seats)}',a,0,.071)
                    k.seat('bench',a,.071,way=(a,.88))
                if j in (0,2):
                    k.put('kd_bin',-1.78,0,.08,turn=j*43+i*11)
                    k.drum(-1.78,.08,.27,0,.82)
        k.mark(f'sweep_{i}',29.56,0,edge+s*4.24,-90)
        k.mark(f'guard_{i}',-30.38,0,edge+s*3.83,90)
        k.mark(f'busk_{i}',18.6,0,edge+s*5.79,turn-17)
        k.mark(f'barrier_{i}',-13.6,0,edge+s*4,90)
        for j,x in enumerate((-8.96,-5.94,6.5,14.22,21.84,29.64)):
            if sea:
                z = -10.87 if not i else -22.38
            else:
                z = -12.59*s
            if not sea or i:
                with k.at(x,0,z+.43*s):
                    k.tube([(0,0,0),(0,6.81 if sea else 6.24,0)],.17,IRON,10)
                    cap = 4.53 if sea else 5.86
                    k.lathe([(.24,0),(.24,.16),(.195,.25),(.19,.82),(.17,.94),(.17,cap-.56),(.28,cap-.19),(.37,cap)],10,IRON)
                    for index in range(10):
                        with k.at(turn=index*36):
                            k.tube([(0,1,.165),(0,cap-.41,.165)],.023,SOOT,5)
                    for side in SIDES:
                        k.line([(0,cap-1.13,0),(side*.29,cap-.43,0),(side*1.24,cap,0)],.15,IRON)
                    k.drum(0,0,.195,0,4.56 if sea else 6.24)
                    for y in (.15,.98,2.74,4.17):
                        k.lathe([(.17,y),(.207,y+.03),(.207,y+.11),(.17,y+.15)],10,BRASS)
            k.mark(f'lean_{6*i+j}',x,0,z,turn+(180 if sea and not i else 0))
        for x in ((-13,16) if sea else (-20,10)):
            z = edge+3.22*s
            with k.at(x,3.51,z,turn=90):
                for a in (0,180):
                    with k.at(turn=a):
                        board(k,'kd_ab_inward' if i else 'kd_ab_outward',0,0,.04,2.54,.49,edge=IRON)
                for a in (-1.11,1.11):
                    k.tube([(a,.22,0),(a,(8.17 if i else 5.71) if sea else 2.73,0)],.027,IRON)
    for j,a in enumerate((0,90,180,270)):
        with k.at(23,4.44,-14.2 if sea else 0,turn=a):
            k.mark(f'clock_{j}',0,0,1.23)
    k.put('kd_clock',23,4.44,-14.2 if sea else 0)
    k.tube([(23,6.18,-14.2 if sea else 0),(23,9.18 if sea else 6.24,-14.2 if sea else 0)],.074,IRON)



def fern(k):
    for i in range(16):
        with k.at(turn=137*i):
            l = k.r.uniform(.33,.68)
            h = k.r.uniform(.21,.44)
            path = [(0,h*math.sin(3.87*t),l*t) for t in np.linspace(0,1,9)]
            k.line(path,.014,PATINA)
            for j,(x,y,z) in enumerate(path[1:-1]):
                w = .096*(1-j*.107)
                c = ('gloss',rgb(54+4*j,104+4*i,44))
                k.quads([[(0,y,z),(s*w*.68,y+.034,z+.026),(s*w,y+.013,z+.083),(0,y-.015,z+.04)] for s in SIDES],c,two=True)


def box_flowers(k):
    k.box(-.811,-.24,-.16,.811,0,.166,NUT)
    k.box(-.843,-.063,-.18,.843,.014,.189,BRASS)
    for i in range(28):
        x,h,z = k.r.uniform(-.77,.77),k.r.uniform(.09,.37),k.r.uniform(-.13,.14)
        k.tube([(x,0,0),(x+.026,h*.54,z),(x,h,z)],[.051,.082,.012],('gloss',rgb(47,101+i,42)),5)
        k.tube([(x,h-.055,z),(x,h+.022,z),(x,h+.042,z)],[.017,.083,.05],
               ('gloss',rgb(244,83+i*5,102+i*4)),6)


def barrow(k):
    k.box(-1,.51,-.44,1,.96,.44,NUT)
    k.box(-1.07,.943,-.49,1.07,1.017,.49,BRASS)
    for s in SIDES:
        for z in (-.37,.37):
            k.tube([(s*.928,0,z),(s*.928,2.23,z)],.032,BRASS)
        for i in range(3):
            x = -.88+i*.62
            k.box(x,.564,s*.45-.016,x+.535,.901,s*.45+.016,WINE)
        with k.at(.51,.365,.54*s):
            k.tube([(0,0,-.07),(0,0,.07)],.065,BRASS)
            ring = [(math.cos(t)*.343,math.sin(t)*.343,0) for t in np.arange(32)*math.pi/16]
            k.tube(ring,.037,IRON,7,closed=True)
            k.bars([(0,0,0)]*16,ring[::2],.021,BRASS)
    for j in range(17):
        a = -1.105+.13*j
        c = WINE if j%2==0 else MILK
        for s in SIDES:
            k.line([(a+.065,2.43,0),(a+.065,2.186,.63*s),(a+.065,2.01,.63*s)],.13,c,.043)
    k.lathe([(.171,1.02),(.119,1.14),(.21,1.24),(.185,1.59),(.22,1.63),(.042,1.72),(.04,1.79)],18,BRASS,(-.64,0,0))
    k.tube([(-.64,1.28,0),(-.64,1.28,.3),(-.64,1.22,.3)],.028,BRASS)
    for i in range(8):
        k.lathe([(.057,1.02),(.075,1.142),(.063,1.142),(.06,1.097)],10,MILK,((i%4)*.19-.18,0,.26-.23*(i//4)))
    board(k,'kd_menu',.79,1.27,.31,.31,.41,edge=NUT)


MODELS.update(kd_ab_fern=fern,kd_ab_posies=box_flowers,kd_ab_tea=barrow)


def tea(k):
    with k.at(2.66,0,1.57,turn=-24):
        k.put('kd_ab_tea',0,0,0)
        k.solid(-1.08,-.55,1.08,.55,0,2.42)
        k.mark('stall_0',0,0,-.89)
        k.mark('stall_1',.37,0,1.06,180)
        k.lamp(0,1.89,.17,(2.64,1.64,.77),.28)
        with k.at(x=-1.44,z=.24):
            k.lathe([(.21,0),(.32,.63),(.35,.67),(.34,.72)],14,BRASS)
            k.put('kd_ab_fern',0,.71,0,turn=68)
            k.put('kd_ab_posies',0,.82,0,turn=46,scale=.71)
            k.drum(0,0,.37,0,1.06)


def posts(k):
    for i in range(12):
        a = i*30+15
        with k.at(*polar(a,10.77),turn=a+180):
            k.lathe([(.264,0),(.223,.58),(.14,.77),(.137,27.1),(.25,27.83)],12,IRON)
            k.drum(0,0,.22,0,28)
            for y in (7.62,15.62,23.62,27.74):
                for s in SIDES:
                    k.line([(0,y-1.41,0),(s*.19,y-.83,.03),(s*.71,y-.31,.18),(s*1.61,y,.41)],.127,IRON)
                k.lathe([(.19,y-1.3),(.24,y-1.21),(.21,y-1.14)],12,BRASS)
                k.line([(0,y,0),(0,y,1.63)],.18,IRON,.19)
                k.line([(0,y-1.21,0),(0,y-.67,.22),(0,y-.26,.64),(0,y,1.49)],.139,IRON)
            if i%3==0:
                k.tube([(.36,0,.24),(.36,26.94,.24)],.076,BRASS,8)
                for y in (0,8,16):
                    k.grip('PIPE',(.36,y+.21,.24),(.36,y+8.07,.24),(0,1),16)
        for y in (8,16,24):
            arc = [polar(t,9.18,y-.36) for t in np.linspace(a-15,a+15,7)]
            k.line(arc,.161,IRON,.114)
            k.line(np.array(arc)+[0,.16,0],.177,BRASS,.036)
            for l,r in zip(arc,arc[1:]):
                k.grip('LEDGE',r,l,polar(a,-1)[::2],2,2.56)
    for a in (90,270):
        with k.at(*polar(a,5.96),turn=a):
            k.lathe([(.32,0),(.34,.18),(.24,.27),(.22,.89),(.15,1.11),(.15,30.62),(.46,31.58)],14,IRON)
            for i in range(10):
                with k.at(turn=36*i):
                    k.tube([(0,1,.15),(0,30.83,.15)],.022,SOOT,5)
            k.drum(0,0,.23,0,30.8)
            for h in (5.42,13.42,21.42):
                with k.at(z=-.48,y=h):
                    k.lathe([(.11,-.37),(.33,-.23),(.403,-.077),(.403,0)],12,BRASS)
                    k.put('kd_ab_fern',0,0,0,scale=1.73,turn=h+a)
                    k.put('kd_ab_posies',0,.083,0,scale=.61,turn=a-h)
                    for x in (-.37,.37):
                        k.line([(x,0,0),(0,.85,0),(0,.85,.48)],.021,IRON)
            for h in (1,6,14,18,24,30):
                k.lathe([(.18,h),(.24,h+.12),(.24,h+.19),(.18,h+.23)],10,BRASS)
                for side in SIDES:
                    k.line([(0,h-.84,0),(.26*side,h-.21,.18),(.93*side,h,.43)],.107,IRON)
            k.grip('PIPE',(0,.21,0),(0,27.83,0),(0,-1),16)
            # Collars at both visible crossings of each stair string.
            for y in (1.71,6.28,13.71,18.28):
                k.line([(0,y,0),(0,y,.42)],.14,BRASS)


def aisles(k):
    # Paired concourses flanking the drum. The clock hangs over the
    # east one, a cluster of parcels travels west.
    for s in SIDES:
        x = 22*s
        for j in range(-2,3):
            z = j*4.81
            k.box(x-8.91,5.96,z-.098,x+8.91,6.24,z+.098,IRON)
            k.box(x-8.91,5.93,z-.131,x+8.91,5.995,z+.131,BRASS)
            if not j:
                continue
            for dx in SIDES:
                with k.at(x+dx*6.07,0,z):
                    k.drum(0,0,.31,0,6.24)
                    k.lathe([(.33,0),(.33,.24),(.25,.32),(.21,1.01),(.16,1.14),(.16,5.52),(.4,5.95)],12,IRON)
                    for h in (.29,1.07,5.46):
                        k.lathe([(.252,h),(.264,h+.073)],12,BRASS)
                    for a in (0,180):
                        with k.at(turn=a):
                            k.line([(0,4.81,0),(.51,5.51,0),(1.54,5.96,0)],.11,PATINA)
        for a in (-9.77,9.77):
            k.box(x-8.96,.002,a-.061,x+8.96,.009,a+.061,WINE)
        for a in SIDES:
            k.box(x+8.96*a-.09,.002,-9.77,x+8.96*a+.09,.009,9.77,WINE)
        for z in (-20.5,20.5):
            for t in (-1,1):
                x0 = x+4.17*t
                light(k,x0,4.56,z,6.24,5.81,.82)
        for j in range(3):
            k.put('kd_trolley',x-5.3+.21*j,0,-1.57+j*1.53,turn=72+7*j+4*s)
        k.solid(x-6,-2.22,x-4.16,2.17,0,1.14)
        if s<0:
            k.lying('kd_compass',x-2.72,-2.72,x+2.72,2.72,.01,flags=SHINY)
        light(k,x,3.74,2.49,6.24,9.71)
        light(k,x,3.81,-2.49,6.24,8.96)
