"""Castings, shop fittings and travelling stock of Station Square. Metres."""
import math
import numpy as np
from kit import rgb, arch
from room_kit import RoomKit, SHINY, LIT, ALWAYS
from things_under import board, JADE, MILK, OAK, GOLD, STEEL, INK, RED, BULB

IRON = ('gloss', rgb(46,60,61), SHINY)
PATINA = ('gloss', rgb(74,107,99), SHINY)
BRASS = ('gloss', rgb(192,138,66), SHINY)
WINE = ('gloss', rgb(110,33,30), SHINY)
NUT = ('gloss', rgb(78,41,27), SHINY)
SOOT = ('gloss', rgb(19,22,25))
OPAL = ('gloss', rgb(255,219,166), ALWAYS)


def lantern(k):
    k.lathe([(.01,-.44),(.09,-.4),(.10,-.33),(.19,-.32),(.21,-.27)],8,BRASS)
    k.lathe([(.18,-.28),(.274,.24)],8,OPAL,ao=.46)
    k.lathe([(.29,.22),(.316,.26),(.305,.29),(.12,.435),(.08,.54),(.05,.55)],8,IRON)
    k.lathe([(.306,.292),(.302,.31)],8,BRASS)
    for i in range(8):
        with k.at(turn=i*45):
            k.bars([(.186,-.31,0)],[(.28,.25,0)],.022,INK)


def pillar(k):
    k.box(-.5,0,-.5,.5,1.28,.5,IRON,bevel=.06)
    for y,w,h,c in [(0,.57,.17,INK),(.18,.52,.042,BRASS),(1.23,.55,.12,INK),(1.35,.52,.05,BRASS)]:
        k.box(-w,y,-w,w,y+h,w,c,bevel=.012)
    k.lathe([(.46,1.38),(.45,1.58),(.35,1.7),(.325,1.91),(.27,14.5),(.48,14.83),(.5,15.2)],16,IRON)
    for i in range(12):
        with k.at(turn=i*30):
            k.bars([(0,1.71,.328)],[(0,14.59,.269)],.045,PATINA,.047)
    for y in (1.7,4.34,5.32,9.54,10.52,14.7):
        w = .39 if y < 10 else .34
        k.lathe([(w,y-.12),(w+.038,y-.065),(w+.038,y+.1),(w,y+.14)],16,INK)
        k.lathe([(w+.04,y+.054),(w+.04,y+.086)],16,BRASS)
        for j in range(8):
            with k.at(turn=j*45):
                k.box(-.033,y-.041,w+.006,.033,y+.022,w+.064,STEEL)
    for j in range(4):
        with k.at(turn=j*90):
            k.rect(-.35,.32,.35,1.12,.502,PATINA)
            k.rect(-.31,.36,.31,1.08,.505,INK)
            with k.at(0,.72,.51,roll=45):
                k.box(-.16,-.16,0,.16,.16,.023,BRASS)
                k.box(-.125,-.125,.02,.125,.125,.03,WINE)
    k.box(-.55,15.16,-.55,.55,15.46,.55,IRON,bevel=.04)


def bracket(k):
    # Half a spandrel, pierced with graduated roundels.
    t = np.linspace(0,math.pi/2,17)
    path = [(.25+3.82*(1-math.cos(a)),2.51+2.17*math.sin(a),0) for a in t]
    k.line(path,.27,IRON,.145)
    k.line([(x,y+.11,z) for x,y,z in path],.32,PATINA,.042)
    k.line([(.17,4.82,0),(4.16,4.82,0)],.31,INK,.18)
    for x,y,r in ((.82,4.24,.436),(1.58,4.46,.238),(2.08,4.56,.135),(.478,3.57,.15)):
        ring = [(x+r*math.sin(a),y+r*math.cos(a),0) for a in np.arange(16)*math.pi/8]
        k.tube(ring,.052,IRON,5,closed=True)
        k.tube([(a,b,.046) for a,b,_ in ring],.014,BRASS,4,closed=True)
    k.box(.16,2.49,-.18,.353,4.87,.18,IRON)
    for y in (2.56,2.7,3.06,3.2,3.88,4.2,4.63):
        k.box(.22,y,-.213,.29,y+.066,.213,STEEL)


def balusters(k):
    # One metre, with a run of small pointed arches under the cap.
    k.box(-.503,.05,-.047,.503,.118,.047,IRON)
    k.box(-.503,.95,-.044,.503,1.015,.044,IRON)
    k.tube([(-.51,1.064,0),(.51,1.064,0)],.049,BRASS,8,cap=False)
    for j in range(6):
        x = j/6-.5
        k.box(x-.014,.09,-.018,x+.014,.96,.018,INK)
        for y in (.18,.78):
            k.box(x-.024,y,-.024,x+.024,y+.044,.024,PATINA)
        k.line([(x,.8,0),(x+.035,.894,0),(x+1/12,.93,0),(x+.13,.894,0),(x+1/6,.8,0)],.021,IRON,.021)
    k.box(-.526,0,-.046,-.474,1.05,.046,INK)
    k.box(-.55,0,-.06,-.45,.18,.06,BRASS)


def bench(k):
    for s in (-1,1):
        with k.at(s*1.04):
            k.line([(0,.025,-.27),(0,.44,-.18),(0,.44,.16),(0,.025,.265)],.092,IRON)
            k.line([(0,.38,-.18),(0,1.03,-.33)],.077,IRON)
            k.tube([(0,.43,.22),(0,.63,.21),(0,.68,.16),(0,.68,-.28)],.03,BRASS)
    for i in range(5):
        z = .205-i*.105
        k.box(-1.25,.419,z-.04,1.25,.477,z+.054,OAK,bevel=.009)
        y = .53+i*.105
        k.box(-1.25,y,-.185-i*.022,1.25,y+.093,-.13-i*.022,NUT if i==4 else OAK,bevel=.008)
        for x in (-1.04,1.04):
            k.box(x-.011,y+.033,-.14-i*.022,x+.011,y+.055,-.124-i*.022,BRASS)


def grille(k,w):
    k.box(-w,0,-.16,w,1.04,.07,NUT)
    k.box(-w,1.02,-.14,w,1.09,.24,OAK,bevel=.02)
    k.box(-w,1.092,-.12,w,1.108,.236,BRASS)
    for x in np.linspace(-w+.05,w-.05,17):
        k.tube([(x,1.112 if abs(x)>.27 else 1.35,0),(x,2.34,0)],.015,BRASS,6)
    for y in (1.35,2.12,2.24):
        k.box(-w,y,-.023,w,y+.024,.023,GOLD)
    for x in (-w+.045,w-.045):
        k.lathe([(.081,1.08),(.081,1.26),(.047,1.32),(.047,2.15),(.083,2.26),(.083,2.4)],10,OAK,(x,0,.07))
    for x in (-.5*w,.5*w):
        k.box(x-.39*w,.18,.07,x+.39*w,.87,.097,BRASS)
        k.box(x-.36*w,.205,.097,x+.36*w,.845,.122,OAK,bevel=.018)


def booking(k):
    # Both windows sit on chords of a bowed counter. A copper lantern roof above.
    k.box(-2.44,0,-1.44,2.44,2.5,-1.31,NUT)
    k.box(-2.43,.16,-1.46,2.43,.224,-1.435,BRASS)
    for x in (-1.57,0,1.57):
        k.box(x-.696,.37,-1.49,x+.696,2.218,-1.439,OAK)
        board(k,'kd_'+('map' if not x else 'p1' if x>0 else 'p4'),x,1.44 if not x else 1.31,-1.517,
              1.316 if not x else 1.078,.585 if not x else 1.61,180,edge=BRASS)
    for s in (-1,1):
        k.box(s*2.38-.06,0,-1.4,s*2.38+.06,2.42,1.1,NUT)
        with k.at(s*2.45,0,-.16,turn=s*90):
            for j in (-1,0,1):
                k.rect(j*.76-.342,.19,j*.76+.342,2.19,0,OAK)
                k.rect(j*.76-.292,.24,j*.76+.292,2.14,.006,NUT)
                k.rect(j*.76-.255,.29,j*.76+.255,2.08,.011,JADE)
        with k.at(s*1.205,0,1.25,turn=s*9):
            grille(k,1.23)
            k.box(-1.24,2.31,-.25,1.24,2.72,.18,NUT)
            k.box(-1.235,2.355,-.1,1.235,2.712,.532,NUT)
            board(k,'kd_ticket',0,2.523,.546,1.882,.27,flags=LIT)
            for j in (-1,1):
                k.box(j*1.08-.055,2.37,.532,j*1.08+.055,2.699,.557,BRASS)
            k.box(-.07,1.1,.02,.17,1.12,.135,MILK)
            k.box(-.25,1.07,-.76,.23,1.34,-.34,INK,bevel=.04)
            k.box(-1.21,.96,-1.26,1.21,1.075,.052,OAK)
            k.box(-.17,1.34,-.61,.16,1.47,-.55,BRASS)
            k.lathe([(.13,1.96),(.206,2.03),(.12,2.19)],10,OPAL,(0,0,-.76),ao=.4)
            k.tube([(0,2.18,-.76),(0,2.46,-.76)],.026,BRASS)
    for y,w,d,h,c in [(2.38,2.56,1.56,.14,NUT),(2.52,2.61,1.58,.06,BRASS),(2.58,2.66,1.61,.13,OAK),(2.71,2.72,1.68,.074,INK),(2.78,2.6,1.59,.09,PATINA)]:
        k.box(-w,y,-d,w,y+h,d,c,bevel=.025)
    for i in range(4):
        w,d = 2.55-i*.27,1.53-i*.23
        k.box(-w,2.87+i*.09,-d,w,2.965+i*.09,d,PATINA,bevel=.036)
    for x in (-2.41,2.41):
        for z in (-1.39,1.39):
            k.lathe([(.135,2.83),(.06,3.03),(.117,3.13),(.025,3.32)],8,BRASS,(x,0,z))


def shop(k,which):
    k.box(-2,0,-.8,2,2.48,-.68,NUT)
    k.box(-2,0,-.68,2,.87,.76,WINE if which==1 else JADE)
    k.box(-2.06,.86,-.82,2.06,.96,.81,OAK,bevel=.022)
    for x in (-1.94,1.94):
        k.box(x-.055,.94,.62,x+.055,2.63,.73,BRASS)
    for i in range(16):
        x = -2.16+i*.27
        c = MILK if i%2 else (JADE,WINE,INK)[which]
        with k.at(x,2.64,0,tilt=11):
            k.box(0,0,-1,.27,.08,1.02,c)
        k.box(x,2.25,.984,x+.27,2.47,1.03,c)
        k.tube([(x+.135,2.26,.99),(x+.135,2.26,1.03)],.131,c,8)
    board(k,('kd_flower','kd_tea','kd_news')[which],0,2.69,.79,3.6,.41)
    for y in (1.27,1.72,2.17):
        k.box(-1.98,y,-.7,1.98,y+.045,-.41,OAK)
        for i in range(14):
            x = i*.26-1.78
            c = (MILK,BRASS,JADE,RED,STEEL)[(i+int(y*12))%5]
            k.box(x,y+.045,-.661,x+.18,y+k.r.uniform(.2,.394),-.445,c)
            k.box(x,y+.12,-.446,x+.18,y+.18,-.432,MILK)
    if which==0:
        for i in range(13):
            x,z,y = (i%7-3)*.5, .48 if i<7 else 1.08, .96 if i<7 else 0
            k.lathe([(.133,0),(.176,.37),(.19,.39)],9,STEEL,(x,y,z))
            for j in range(9):
                a = j*2.4
                p = x+.205*math.sin(a),y+k.r.uniform(.55,.85),z+.18*math.cos(a)
                k.bars([(x,y+.34,z)],[p],.035,JADE)
                k.lathe([(.036,-.09),(.109,.012),(.065,.06)],5,(RED,MILK,BRASS,('gloss',rgb(233,116,159)))[i%4],p)
    if which==1:
        for x in (-1.38,-.86):
            k.lathe([(.18,.96),(.12,1.12),(.22,1.2),(.22,1.61),(.13,1.7),(.044,1.77)],12,BRASS,(x,0,.15))
            k.tube([(x,1.23,.33),(x,1.22,.48),(x,1.16,.48)],.034,STEEL)
        for j in range(12):
            x,z = j%4*.21, .21*(j//4)
            k.lathe([(.063,.96),(.077,1.086),(.061,1.086),(.054,1.018)],10,MILK,(x,0,z))
        board(k,'kd_menu',1.41,1.51,.54,.8,1.06,edge=OAK)
    if which==2:
        for j in range(6):
            x = j*.56-1.65
            k.box(x,.96,.07,x+.48,1.128,.68,MILK)
            k.lying('kd_paper',x,.07,x+.48,.68,1.13)
            with k.at(x,1.13,.04,tilt=-18):
                board(k,'kd_p'+str(j),.24,.34,0,.45,.66,edge=OAK)


def booth(k):
    k.box(-.55,0,-.49,.55,2.31,-.39,NUT)
    for s in (-1,1):
        x = .515*s
        k.box(x-.04,0,-.45,x+.04,2.34,.53,OAK)
        for i in range(4):
            k.box(x-.043,.19+i*.48,.508,x+.043,.24+i*.48,.54,BRASS)
    k.box(-.58,2.17,-.54,.58,2.44,.55,WINE)
    board(k,'ku_phone',0,2.31,.56,1,.182,flags=LIT)
    k.box(-.46,.92,-.4,.46,.98,.1,OAK)
    k.box(-.21,1,-.37,.24,1.67,-.135,RED,bevel=.033)
    k.box(-.14,1.15,-.14,.14,1.42,-.116,STEEL)
    k.tube([(-.214,1.16,-.09),(-.303,1.19,-.08),(-.303,1.59,-.08),(-.215,1.6,-.09)],.059,INK)
    k.tube([(-.3,1.19,-.08),(-.32,.83,.196),(-.17,.76,.195),(-.09,1.09,-.08)],.014,INK)
    for i in range(12):
        x,y = (i%3-1)*.074,1.177+(i//3)*.065
        k.box(x-.028,y,-.117,x+.028,y+.042,-.1,INK)
    k.box(-.39,2.13,-.21,.39,2.17,.21,OPAL,ao=.24)


def barrier(k):
    k.box(-.72,0,-.21,.72,1.02,.21,IRON,bevel=.065)
    k.box(-.745,.96,-.226,.745,1.097,.226,STEEL,bevel=.048)
    k.box(-.722,.12,-.214,.722,.22,.214,BRASS)
    k.box(.21,1.096,-.135,.63,1.174,.135,INK)
    k.box(.386,1.174,-.104,.432,1.18,.104,BRASS)
    for s in (-1,1):
        k.box(s*.645-.04,1.051,-.148,s*.645+.04,1.29,.148,INK)
        k.box(s*.69-.006,1.16,-.098,s*.69+.006,1.226,.098,('gloss',rgb(75,232,136) if s>0 else rgb(230,46,24),LIT),ao=.28)


def lattice(k):
    for j in range(35):
        z = j*.4-7
        k.box(-.025,0,z-.017,.025,2.74,z+.017,STEEL)
        for b in (0,.68,1.36,2.04):
            k.bars([(-.032,b,z),(.032,b,z+.4)],[(-.032,b+.68,z+.4),(.032,b+.68,z)],.034,IRON)
    for y in (.045,2.72):
        k.box(-.064,y-.046,-7,.064,y+.046,7,BRASS)
    board(k,'kd_shut',.124,1.52,0,2.15,.46,90)


def passage(k,w):
    with k.papered('kd_floor',3.36,shiny=True):
        k.floor(-w/2,-5.2,w/2,.12,0,None)
    for s in (-1,1):
        with k.at(s*w/2,0,-2.5,turn=-90*s):
            with k.papered('kd_cream',1.6,shiny=True):
                k.rect(-2.63,0,2.63,3.24,0,None)
            with k.papered('kd_wine',1.6):
                k.rect(-2.63,0,2.63,1.12,.01,None)
            k.box(-2.65,1.1,.01,2.65,1.18,.055,BRASS)
    for i in range(12):
        a,b = math.pi*i/12, math.pi*(i+1)/12
        def q(t,z):
            return w*.5*math.cos(t),3.2+1.21*math.sin(t),z
        k.poly([q(a,.14),q(a,-5.19),q(b,-5.19),q(b,.14)][::-1],PATINA)
    k.tube([q(a,-.18) for a in np.linspace(0,math.pi,17)],.085,INK)
    k.tube([(0,4.38,-2.5),(0,3.49,-2.5)],.027,IRON)
    k.lathe([(.13,3.24),(.26,3.35),(.18,3.53)],8,BULB,(0,0,-2.5),ao=.36)


def ring(k):
    # Four metres. The rails are on x, the lamp is a separate fitting.
    def edge(a,x):
        return x,.74+3.48*math.sin(a),2.46*math.cos(a)
    angles = np.linspace(-.49,math.pi+.49,19)
    for a,b in zip(angles,angles[1:]):
        k.poly([edge(a,-2.14),edge(a,2.14),edge(b,2.14),edge(b,-2.14)][::-1],SOOT,ao=.29)
    for x in (-1.88,.09):
        k.line([edge(a,x) for a in angles],.17,IRON,.17)
    for y in (-.42,.28,1.14,1.27):
        for z in (-2.21,2.21):
            k.box(-2.134,y,z-.031,2.134,y+.039,z+.031,INK)
    for x in np.arange(-1.75,2,.57):
        k.box(x-.09,-.85,-1.46,x+.09,-.743,1.46,NUT)
    k.floor(-2.11,-2.38,2.11,2.38,-.85,SOOT)
    for z in (-.72,.72):
        k.box(-2.12,-.79,z-.057,2.12,-.61,z+.057,STEEL)
    for y in (.18,.41,.52,1.22):
        k.box(-2.14,y,-2.36,2.14,y+.059,-2.29,INK)


def clock(k):
    k.box(-1.12,-1.11,-1.12,1.12,1.11,1.12,IRON,bevel=.1)
    for a in range(0,360,90):
        with k.at(turn=a):
            k.picture('kd_face',-1.006,-1.006,1.006,1.006,1.135,flags=LIT)
            path = [(1.024*math.sin(t),1.024*math.cos(t),1.154) for t in np.arange(56)*math.pi/28]
            k.tube(path,.07,BRASS,8,closed=True)
            k.box(-1.14,-1.08,1.11,-1.064,1.08,1.15,BRASS)
    for y in (-1.18,1.08):
        k.box(-1.23,y,-1.23,1.23,y+.11,1.23,BRASS,bevel=.032)
    k.lathe([(.36,1.18),(.29,1.43),(.127,1.49),(.08,1.78)],16,IRON)
    k.lathe([(.02,-1.73),(.21,-1.49),(.17,-1.29),(.45,-1.18)],16,BRASS)


def models():
    out = {}
    def make(name):
        k = RoomKit(None)
        out['kd_'+name] = k
        return k
    for n,f in [('light',lantern),('post',pillar),('bracket',bracket),('bar',balusters),('bench',bench),
                ('booking',booking),('phone',booth),('gate',barrier),('lattice',lattice),('ring',ring),('clock',clock)]:
        f(make(n))
    for i,n in enumerate(('flowers','tea','news')):
        shop(make(n),i)
    for w,n in ((6,'pass'),(5,'short')):
        passage(make(n),w)
    for n,r,z in [('hour',.61,0),('min',.858,.026)]:
        k = make(n)
        k.box(-.036,-.16,z,.036,r,z+.021,SOOT)
        k.poly([(-.11,r*.68,z+.022),(0,r+.035,z+.022),(.11,r*.68,z+.022),(0,r*.42,z+.022)][::-1],INK)
        k.tube([(0,0,z),(0,0,z+.046)],.092,BRASS,12)
    make('drop').tube([(0,.2,0),(0,1.24,0)],.027,IRON)
    k = make('step')
    k.box(-.176,-.225,-.524,.176,0,.524,IRON)
    for j in range(26):
        z = -.504+j*.04
        k.box(-.168,0,z,.168,.01,z+.019,STEEL)
    k.box(-.177,-.026,-.52,-.157,.011,.52,BRASS)
    k = make('bin')
    k.lathe([(.224,0),(.243,.07),(.255,.65),(.289,.71),(.27,.79),(.167,.829),(.169,.71)],14,JADE)
    k.lathe([(.256,.59),(.26,.632)],14,BRASS)
    k.lathe([(.16,.61),(.181,.69)],14,SOOT)
    k = make('trolley')
    k.box(-.42,.192,-.6,.42,.267,.59,STEEL)
    k.line([(-.39,.23,-.54),(-.39,1.03,-.67),(.39,1.03,-.67),(.39,.23,-.54)],.051,BRASS)
    for x in (-.322,.322):
        for z in (-.45,.45):
            k.tube([(x-.048,.124,z),(x+.048,.124,z)],.124,SOOT,10)
    for i in range(3):
        with k.at(0,.267+i*.23,.02,turn=i*7):
            k.box(-.363,0,-.29,.363,.23,.29,(NUT,JADE,OAK)[i],bevel=.033)
            for x in (-.22,.22):
                k.box(x-.022,.016,-.295,x+.022,.234,.294,BRASS)
    k = make('board')
    board(k,'kd_board',0,0,.08,6.28,1.56,edge=IRON,flags=LIT)
    board(k,'kd_return',0,0,-.08,6.28,1.56,180,edge=IRON)
    return out
