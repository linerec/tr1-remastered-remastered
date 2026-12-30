"""Seafront. Two parallel platforms and the pier to seaward of the first."""
import math
import numpy as np

from kit import rgb, arch
from room_kit import SHINY, ALWAYS, GLASS
from places_under import deep_room
from things_under import board, OAK, MILK, JADE, INK
from deep_things import NUT, PATINA, SOOT
from deep_hall import light, SIDES
from deep_south import IRON, BRASS, RUBBED, WINE, line, lining, deck, end, waiting


def seal(k):
    # Origin under the shoulders, nose along +z. A dipped tail, two
    # separate hind flippers and pale whisker pads against the dark water.
    rows = [(-1.02,-.16,.038,.05),(-.84,-.17,.101,.074),(-.55,-.098,.166,.141),
            (-.31,-.04,.226,.192),(0,0,.236,.204),(.24,.059,.181,.169),
            (.37,.138,.144,.149),(.49,.17,.158,.154),(.62,.16,.131,.121),
            (.72,.14,.093,.071),(.76,.135,.011,.016)]
    def pt(t,row):
        z,y,w,h = row
        return w*math.cos(t),y+h*math.sin(t),z
    grey = ('gloss',rgb(142,149,151),SHINY)
    pale = ('gloss',rgb(192,191,176),SHINY)
    for j in range(24):
        a = math.pi*j/12
        k.sheet([[pt(t,r) for r in rows] for t in (a,a+math.pi/12)],pale if 13<=j<23 else grey)
    for s in SIDES:
        k.tube([(s*.17,-.03,.161),(s*.32,-.203,.027),(s*.408,-.26,-.148)],[.087,.074,.014],grey,9)
        k.tube([(0,-.16,-.91),(.092*s,-.123,-.99),(.151*s,-.042,-1.025)],[.054,.083,.023],grey,8)
        k.tube([(.106*s,.205,.579),(.134*s,.21,.607)],.035,SOOT,12)
        k.tube([(.14*s,.22,.627),(.146*s,.225,.632)],.008,MILK)
        k.tube([(.044*s,.13,.66),(.043*s,.13,.736)],.058,pale,12)
        for j in range(6):
            k.tube([(.057*s,.13,.766),(.142*s,.101+j*.009,.78),(.227*s,.058+j*.023,.755-j*.011)],.002,MILK,4)
    k.tube([(0,.17,.732),(0,.171,.777)],.038,SOOT,10)
    for j in range(215):
        a = k.r.uniform(.04,math.pi)
        i = k.r.integers(1,7)
        p,q = np.asarray(pt(a,rows[i])),np.asarray(pt(a,rows[i+1]))
        c = p+(q-p)*k.r.random()
        k.tube([c,c+[.003*math.cos(a),.003*math.sin(a),0]],k.r.uniform(.011,.034),IRON,6)


def shoal(k):
    for j in range(22):
        with k.at(k.r.normal()*.71,k.r.normal()*.24,k.r.normal()*.41,turn=k.r.normal()*7,roll=k.r.normal()*5,scale=k.r.uniform(.55,1.24)):
            k.tube([(-.155,0,0),(-.014,0,0),(.137,.006,0)],[.009,.033,.004],('gloss',rgb(174,213,196),SHINY),6)
            k.tube([(-.185,0,0),(-.13,0,0)],[.032,.006],PATINA,4)
            k.tube([(-.069,.026,0),(.047,.03,0)],.008,IRON,4)


def pile(k):
    k.tube([(0,-1,0),(0,9.91,0)],.354,'bark',14)
    for j in range(16):
        k.tube([(0,.21+.53*j,0),(0,.46+.53*j,0)],.37,PATINA if j%7 else IRON,12)
    for j in range(382):
        with k.at(y=k.r.uniform(.2,7.85),turn=j*137):
            x = k.r.uniform(-.11,.11)
            k.tube([(0,0,.32),(x,.117,.39),(x,.16,.425)],[.061,.094,.048],(IRON,PATINA,NUT,SOOT)[j%4],6)
    for j in range(37):
        with k.at(y=k.r.uniform(1.4,7.91),turn=j*137):
            length = k.r.uniform(.51,1.83)
            path = [(.14*math.sin(5*t+j),-t*length,.39+.21*t) for t in np.linspace(0,1,8)]
            k.line(path,.068,('gloss',rgb(62,91+j,53)),.017,up=(0,0,1))


MODELS = {'kd_seal':seal,'kd_ab_shoal':shoal,'kd_ab_pile':pile}
BAYS = range(-28,32,8)


def water(k):
    for j,x in enumerate(range(-32,32,8)):
        with k.at(x+4,0,-.47,turn=180):
            k.picture('kd_ab_tide',-4,-1,4,9.81,0)
        with k.at(x,9.81,-10,tilt=90):
            k.picture('kd_ab_surf',0,0,8,9.6,0,turn=j%4)
        for dx,z in ((1.15,-7.11),(5.29,-3.69)):
            k.put('kd_ab_pile',x+dx,0,z,turn=j*38+dx)
        k.tube([(x+1.15,.44,-7.11),(x+5.29,7.28,-3.69)],.21,PATINA,9)
        if x<24:
            k.tube([(x+1.15,6.61,-7.11),(x+9.15,.54,-7.11)],.16,IRON,10)
        k.put('kd_ab_shoal',x+3.85,2.92+.67*math.cos(j*4),-7.93,turn=j*11-39,scale=1.17)
        k.put('kd_ab_shoal',x+5.12,1.56+.42*math.sin(j*2),-8.13,turn=147+j*4,scale=.78)
    k.floor(-32,-10,32,0,-.2,SOOT)
    for s in SIDES:
        with k.at(s*32,0,-5,turn=-90*s):
            k.picture('kd_ab_tide',-5,-1,5,10,0)
    # The far glass stays dark below the surface after the pier lamps go out.
    k.mark('seal_0',-31,2.12,-9.15,90)
    k.mark('seal_1',31,1.81,-9.12,90)


def bays(k):
    for x in BAYS:
        with k.at(x,0,-10,turn=180):
            h = arch(0,.74,7.04,5.88,2.73,28)
            with k.papered('ab_glaze',.9,shiny=True):
                k.wall(-4,-.1,4,6.96,0,None,[h],deep=.28,reveal=PATINA)
            k.around(h,.294,0,.184,IRON)
            k.around(h,.062,.184,.051,BRASS)
            with k.of(group=GLASS,dark=True,shade=False):
                k.ngon(h,-.13,'glass',uv=h.p)
            k.window(-3.49,.74,3.49,5.48,-.13,clear=.58)
            for a in (-2.32,-1.16,0,1.16,2.32):
                y = h.span(a)[1]
                k.box(a-.079,3.44 if abs(a)!=2.32 else .74,-.18,a+.079,y,.117,IRON)
            for y in (3.43,4.84):
                w = h.span(y,1)[1]
                k.box(-w,y-.107,-.19,w,y+.107,.113,IRON)
                k.box(-w,y+.058,.113,w,y+.093,.135,BRASS)
                for u in np.arange(-w+.12,w,.28):
                    k.tube([(u,y,.112),(u,y,.154)],.027,BRASS,6)
            with k.papered('ab_glaze',.9,rgb(53,129,117),shiny=True):
                k.box(-4,0,.01,4,.78,.22,None)
            for u in (-3.44,-2.32,2.32,3.44):
                for y in np.arange(.86,3.45,.235):
                    k.tube([(u,y,.117),(u,y,.16)],.027,BRASS,7)
            for x0,y0 in h.p[2:]:
                k.tube([(x0,y0,.225),(x0,y0,.26)],.036,RUBBED,7)
            k.box(-4,.731,.17,4,.796,.26,BRASS)
            for a in (-3.45,-2.32,2.32,3.45):
                k.tube([(a,.59,.15),(a,1.02,.41)],.043,BRASS,8)
            k.tube([(-4,1.02,.41),(4,1.02,.41)],.068,BRASS,10)
            k.tube([(-4,1.084,.41),(4,1.084,.41)],.016,RUBBED)
            k.solid(-4,-.25,4,.41,0,10,True)
            k.lamp(0,3.43,-.54,(2.8,6.3,5.2),.91)
            if x>-24:
                light(k,0,3.73,5.81,9.21,12)
                light(k,0,3.86,16,11.6,8)
            else:
                light(k,0,7.91,9.13,11.85,12)


def roof(k):
    # Two barrels, the lower one springing directly from the sea wall.
    for z,r,h,rise in [(-16,6,4.58,4.63),(-28,6,4.58,7.17)]:
        path = [(h+rise*math.sin(t)+(2.34*max(0,math.cos(t))**4 if z==-16 else 0),z+r*math.cos(t)) for t in np.linspace(0,math.pi,33)]
        for j,((y,a),(v,b)) in enumerate(zip(path,path[1:])):
            with k.papered('kd_wine' if j in (6,25) else 'ab_glaze',.9,shiny=True):
                k.poly([(-24,v,b),(32,v,b),(32,y,a),(-24,y,a)],None)
            k.poly([(-24,v,b),(-24,y,a),(-24,11.85,a),(-24,11.85,b)],MILK)
        for x in range(-24,33,8):
            with k.papered('kd_wine',.6,rgb(209,187,179),shiny=True):
                k.line([(x,y-.131,a) for y,a in path],.9,None,.39)
            for s in SIDES:
                k.line([(x+s*.495,y-.153,a) for y,a in path],.108,JADE,.44)
                k.line([(x+s*.437,y-.156,a) for y,a in path],.038,BRASS,.471)
    for x in range(-32,33,8):
        with k.at(x,0,-10,turn=180):
            k.box(-.60,0,.11,.60,4.53,.76,JADE)
            with k.papered('ab_glaze',.9,shiny=True):
                k.box(-.565,1.18,.12,.565,4.61,.781,None)
            for y in (1.21,1.5,3.49,3.76,4.39):
                k.box(-.609,y,.096,.609,y+.145,.837,WINE)
                k.box(-.61,y+.138,.093,.61,y+.177,.844,BRASS)
            if abs(x)<32:
                def fan(t,s):
                    return s*(.584+1.82*t**1.57),4.52+2.46*t,.85+.24*t
                for side in SIDES:
                    curve = [fan(t,side) for t in np.linspace(0,1,13)]
                    k.tube(curve,.059,JADE,7)
                    k.tube(np.array(curve)+[0,0,.048],.021,RUBBED,6)
                for a in np.linspace(0,1,13)[:-1]:
                    b = a+1/12
                    k.poly([fan(a,-1),fan(a,1),fan(b,1),fan(b,-1)],('@kd_ab_shell',None,SHINY),
                           uv=[(.5+s*(.326+.174*t),1-t) for t,s in [(a,-1),(a,1),(b,1),(b,-1)]])
        for z in (-10.37,-22,-33.74):
            k.box(x-.37,0,z-.32,x+.37,4.69,z+.32,JADE)
            k.solid(x-.37,z-.32,x+.37,z+.32,0,4.69,True)
    with k.papered('ab_glaze',.9,shiny=True):
        k.floor(-32,-34,-24,-10,11.85,None,up=False)
        k.rect(-32,4.58,-24,11.85,-34,None)
        with k.at(-28,0,-10,turn=180):
            k.rect(-4,6.96,4,11.85,0,None)
    with k.at(z=-34):
        lining(k,32,4.58)
        for x in BAYS:
            board(k,'kd_ab_sea',x,2,.12,3.41,.65)
    for s in SIDES:
        with k.at(s*32,0,-22,turn=-90*s):
            end(k,12,11.81,(2.3*s,-9.7*s))


def pier_fittings(k):
    # Turned brass rail ends, a pressure dial and a ship's bell with a knotted pull.
    for x in range(-24,32,8):
        with k.at(x,0,-10,turn=180):
            for side in SIDES:
                with k.at(.75*side,0,.43):
                    k.lathe([(.139,0),(.137,.12),(.091,.18),(.067,.88),(.114,.94),
                             (.11,1.12),(.152,1.15),(.14,1.21),(.07,1.25)],12,BRASS)
                    k.lathe([(.14,1.2),(.14,1.227),(.08,1.254)],12,RUBBED)
            if x in (-8,16):
                k.tube([(0,2.08,.74),(0,2.08,.941)],.42,BRASS,26)
                k.tube([(0,2.08,.935),(0,2.08,.949)],.36,MILK,32)
                for j in range(41):
                    t = (j-20)*.123
                    def point(r):
                        return r*math.sin(t),2.08+r*math.cos(t),.959
                    k.line([point(.329),point(.255 if j%5==0 else .29)],.012,SOOT)
                k.line([(-.21,2.24,.97),(.083,2.02,.97)],.022,IRON)
                k.line([(.234,2.219,.97),(-.088,2.029,.97)],.017,WINE)
                k.tube([(0,2.08,.951),(0,2.08,.987)],.046,BRASS)
            if x in (0,24):
                k.line([(0,3.04,.7),(0,3.04,1.19),(0,2.9,1.19)],.079,IRON)
                k.lathe([(.29,2.43),(.31,2.48),(.237,2.55),(.171,2.81),(.13,2.88),(.041,2.94)],20,BRASS,(0,0,1.19))
                k.lathe([(.315,2.46),(.312,2.493)],20,RUBBED,(0,0,1.19))
                k.tube([(0,2.5,1.19),(.016,2.28,1.19),(.071,1.83,1.16)],[.045,.023,.016],MILK)
                k.lathe([(.043,1.76),(.058,1.81),(.019,1.85)],8,NUT,(.071,0,1.16))


def build_sea():
    k = deep_room(64,34,12)
    k.floors.clear()
    water(k)
    start = len(k.tag)
    deck(k,-32,-18,32,-10)
    deck(k,-32,-30,32,-21.4)
    for z in (-13.44,-25.2):
        with k.papered('ab_glaze',.9,rgb(36,84,78),shiny=True):
            k.floor(-32,z,32,z+.42,.006,None)
        k.floor(-32,z-.109,32,z-.004,.009,SOOT)
        k.floor(-32,z+.42,32,z+.526,.009,SOOT)
    bays(k)
    roof(k)
    pier_fittings(k)
    for tag in k.tag[start:]:
        if not tag['bits'] & ALWAYS:
            tag['bits'] |= 0x1000
    for i,z in enumerate((-19.7,-31.7)):
        line(k,i,z,1)
    divider(k)
    bridge(k)
    kiosk(k)
    waiting(k,True)
    return k


def chair(k):
    for s in SIDES:
        with k.at(x=s*.298):
            k.line([(0,0,.47),(0,1.21,-.42)],.046,OAK)
            k.line([(0,0,-.43),(0,.55,.37)],.051,BRASS)
            k.tube([(-.04,.34,.05),(.04,.34,.05)],.029,IRON)
    for y,z in ((1.13,-.36),(.51,.308),(.08,-.35)):
        k.box(-.32,y-.021,z-.023,.32,y+.023,z+.023,OAK)
    for i in range(11):
        x = -.275+i*.05
        k.line([(x+.025,1.13,-.36),(x+.025,.425,.05),(x+.025,.49,.308)],.051,MILK if i%2 else WINE,.013)


def kiosk(k):
    with k.at(-.17,0,-11.53,turn=180):
        k.box(-1.29,0,-.54,1.29,1,.45,NUT)
        k.box(-1.36,.96,-.58,1.36,1.066,.53,BRASS)
        k.box(-1.3,1,-.58,1.3,2.53,-.52,OAK)
        k.solid(-1.36,-.58,1.36,.52,0,2.45,True)
        for x in (-1.21,1.21):
            k.tube([(x,1,.34),(x,2.42,.34)],.054,BRASS)
        for y in (1.13,1.53,1.93):
            k.box(-1.21,y,-.52,1.21,y+.04,-.21,NUT)
            for j in range(9):
                x = -.94+.23*j
                k.lathe([(.071,y+.04),(.081,y+.23),(.046,y+.257)],8,BRASS if j%3 else PATINA,(x,0,-.37))
        for i in range(21):
            x = (i-10)*.145
            k.line([(x,2.92,-.57),(x,2.42,.89),(x,2.22,.89)],.146,MILK if i%2 else WINE,.044)
            k.box(x-.073,2.22,.862,x+.073,2.42,.91,MILK if i%2 else WINE)
        k.tube([(0,2.12,.24),(0,2.28,.24)],.109,('gloss',rgb(255,212,138),ALWAYS),10,ao=.42)
        board(k,'kd_ab_hire',0,1.92,.35,1.39,.322,edge=BRASS)
        k.lamp(.51,2.09,.19,(2.44,1.46,.81),.24)
        k.mark('stall_0',.15,0,.93,180)
        k.mark('stall_1',.87,0,1.44,173)
        for j in range(3):
            x = 1.86+j*.82
            k.put('kd_ab_chair',x,0,.69,turn=-16+j*11)
            k.solid(x-.33,.22,x+.33,1.18,0,1.14)
        for j in range(4):
            x = -1.83-.19*j
            with k.at(x,0,0,turn=90+j*3,tilt=-12):
                k.box(-.35,0,-.04,.35,1.59,.04,OAK)
                for u in range(11):
                    k.box(-.27+u*.05,.17,-.05,-.22+u*.05,1.46,.054,MILK if u%2 else WINE)
        k.solid(-2.88,-.54,-1.65,.49,0,1.55)


MODELS['kd_ab_chair'] = chair


def bridge(k):
    from deep_hall import wood_door, banister, link
    from things_under import cage
    k.box(-32,4.08,-27.28,-25,4.44,-11.18,IRON)
    deck(k,-32,-27.28,-25,-11.18,4.45)
    with k.at(-31.83,4.45,-14.71,turn=90):
        wood_door(k,0,'stairs',1.78)
        k.use('ku_steps',0,1,.22,1.6)
        k.mark('steps',0,0,1.29)
    cage(k,-29.98,-12.77,90,'ku_h3')
    for z in (-27.21,-11.23):
        banister(k,(-31.86,4.45,z),(-25,4.45,z))
    for a,b in ((-27.21,-25.98),(-23.62,-14.71),(-11.99,-11.23)):
        banister(k,(-25,4.45,a),(-25,4.45,b))
    # Two moving flights side by side, down and up; only their treads show, so nothing stands still among them.
    for j,z in enumerate((-12.65,-14.05)):
        k.tread((-25,4.45,z),(-16.6,0,z),.54,.32,257)
        k.mark(f'esc_{j}_top',-25,4.45,z,90)
        k.mark(f'esc_{j}_foot',-16.6,0,z,90)
        for x,y in ((-25,4.45),(-16.6,0)):
            k.box(x-.38,y-.03,z-.53,x+.38,y+.027,z+.53,IRON)
            for i in range(22):
                a = z-.51+i*.046
                k.box(x-.33,y+.028,a,x+.33,y+.039,a+.024,BRASS)
        k.bars([(-25,4.2,z)],[(-16.6,-.25,z)],1.08,INK,.11,caps=True)
        for s in SIDES:
            a = z+s*.61
            k.bars([(-25,4.68,a)],[(-16.6,.23,a)],.11,JADE,1.02,caps=True)
            for h,m,w in ((.157,BRASS,.13),(.72,BRASS,.128),(.81,INK,.112)):
                k.tube([(-25.31,4.45+h,a),(-25,4.45+h,a),(-16.6,h,a),(-16.29,h,a)],w,m,8)
            for i in range(26):
                p,q = [(-25+8.4*n/26,4.45*(1-n/26),a) for n in (i,i+1)]
                link(k,p,q,.12,-.21,.96)
    k.bars([(-25,3.93,-13.35)],[(-16.6,-.52,-13.35)],2.73,IRON,.46,caps=True)
    for i in range(12,24):
        x,y = -25+8.4*i/26,4.45*(26-i)/26
        k.solid(x,-14.71,x+.325,-11.99,-.1,y-.32,True)
    z = -24.8
    k.tread((-25,4.45,z),(-16.6,0,z),1.18,.32,257)
    for i in range(26):
        x,y = -25+8.4*i/26,4.45*(26-i)/26
        k.box(x,y-.43,z-1.18,x+8.4/26,y,z+1.18,MILK)
        k.box(x+.288,y-.036,z-1.18,x+.323,y+.004,z+1.18,BRASS)
        if i>=12 and y>.32:
            k.solid(x,z-1.18,x+.325,z+1.18,-.1,y-.32,True)
    for s in SIDES:
        a = z+s*1.18
        banister(k,(-25,4.45,a),(-16.6,0,a))
        k.line([(-25,4.36,a),(-16.6,-.09,a)],.17,JADE,.34)
    for z in (-26.89,-16.38,-11.59):
        k.box(-25.66,0,z-.143,-25.3,4.09,z+.143,IRON)
        k.solid(-25.66,z-.143,-25.3,z+.143,0,4.09)
    k.lamp(-27.4,2.89,-13,(5.1,3.21,1.84),.42)
    k.lamp(-28.7,6.74,-16,(7.4,5.64,3.68),.47)
    k.lamp(-28,3.41,-24.6,(6.91,5.02,3.61),.46)
    for z in (-15.71,-23.17):
        k.tube([(-24.67,0,z),(-24.67,4.52,z)],.078,BRASS,10)
        k.grip('PIPE',(-24.67,.07,z),(-24.67,4.52,z),(1,0),16)
    k.grip('LEDGE',(-25,4.45,-14.77),(-25,4.45,-23.62),(1,0),1,2.85)


def divider(k):
    # No boarding on the back of the inland platform. Iron screen below
    # the spring of the two barrels, and the way out along it.
    k.box(-32,-.86,-21.61,32,-.02,-21.4,IRON)
    k.box(-32,-.86,-34,32,-.78,-33.5,SOOT)
    k.box(-32,-.9,-34,32,.02,-33.91,IRON)
    k.solid(-32,-21.67,32,-21.43,0,1.18)
    k.box(-32,.09,-21.62,32,.201,-21.46,IRON)
    for x in range(-31,32,2):
        k.box(x-.054,0,-21.61,x+.054,1.18,-21.47,IRON)
        k.put('kd_bar',x-.5,0,-21.54,turn=180 if x%4==1 else 0)
        k.put('kd_bar',x+.5,0,-21.54,turn=0 if x%4==1 else 180)
    for x in BAYS:
        with k.at(x,0,-21.57,turn=180):
            k.box(-1.87,1.31,-.05,1.87,2.89,.05,NUT)
            for s in SIDES:
                k.box(1.77*s-.05,0,-.08,1.77*s+.05,3.01,.08,IRON)
                with k.at(turn=90+90*s):
                    board(k,'kd_ab_sea',0,2.38,.091,3.44,.658)
                    board(k,'kd_up',0,1.71,.091,2.37,.42)
        for y in (.33,.51,.78):
            k.tube([(x-4,y,-33.83),(x+4,y,-33.83)],.049,IRON)
        for j in SIDES:
            board(k,'kd_p'+str((x//8+2*j)%6),x+2.71*j,2.04,-33.86,1.07,1.61,edge=NUT)
