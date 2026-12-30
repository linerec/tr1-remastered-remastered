"""Hardware of the 23:47. Call models() once for places_under.append.
Front +z. Fittings go against z=0, standing things on y=0. For each name
in MOTION put the complete thing, OR name+'_base' here and name+'_arm'
at the pivot. The arm is modelled at rest, about its own origin.
"""
import math
import numpy as np
from kit import Hole, disc, arch
from room_kit import RoomKit, coat, SHINY, ALWAYS
import paint_stage

IRON = coat('gloss',54,56,52,SHINY)
DARK = coat('gloss',26,24,23)
RUST = coat('metal',139,83,49)
RIM = coat('gloss',165,151,124,SHINY)
BRASS = coat('gloss',201,145,73,SHINY)
GOLD = coat('gloss',239,193,114,SHINY)
GREEN = coat('gloss',59,97,85,SHINY)
RED = coat('gloss',151,43,29,SHINY)
WOOD = coat('wood',151,94,56)
OAK = coat('wood',96,53,32)
WHITE = coat('gloss',236,220,187,SHINY)
ASH = coat('wood',205,170,118)
SIDES = (-1,1)


def ring(k,r,w,m,x=0,y=0,z=0,n=24,section=6,aspect=1):
    a = np.linspace(0,math.tau,n+1)
    k.tube([(x+r*math.cos(t),y+r*aspect*math.sin(t),z) for t in a],w,m,section,closed=True)


def boss(k,x,y,z,r,d,m,n=10):
    k.tube([(x,y,z),(x,y,z+d)],r,m,n)


def round_print(k,name,r,z,n=40):
    h = disc(0,0,r,n)
    k.ngon(h,z,('@kt_'+name,None,SHINY),.5+h.p*[.5/r,-.5/r])


def studs(k,w,h,z,r=.01,m=BRASS):
    for x in (-w,w):
        for y in (-h,h):
            boss(k,x,y,z,r,.6*r,m,6)


def chain(k,count,step):
    for j in range(count):
        with k.at(0,-j*step,0,turn=90*(j%2)):
            ring(k,.34*step,.104*step,RIM if j%3==1 else IRON,n=8,section=4,aspect=1.86)


def wheel(k,r,m=RED):
    ring(k,r*.92,r*.08,m,n=32,section=8)
    for i in range(6):
        with k.at(roll=60*i):
            k.tube([(0,.12*r,-.12*r),(.06*r,.47*r,-.045*r),(0,.92*r,0)],
                   np.array([.084,.047,.06])*r,m,6,cap=False)
    boss(k,0,0,-.24*r,.19*r,.35*r,m,12)
    boss(k,0,0,.1*r,.14*r,.09*r,BRASS,6)
    for a in (36,144,263):
        with k.at(roll=a):
            k.tube([(-.09*r,.915*r,0),(.09*r,.915*r,0)],.082*r,RIM,8,cap=False)


# Local pivot, axis, full stroke (degrees or metres) and where her palm lies on the arm at rest.
MOTION = {
    'ks_knife': ((0,-.133,.102),'X',78,(0,.31,0)),
    'ks_wall': ((0,0,.108),'X',85,(0,.313,.195)),
    'ks_floor': ((0,.24,0),'X',28,(0,.898,-.063)),
    'ks_button': ((0,0,.06),'Z',-.018,(0,0,.035)),
    'ks_chain': ((0,0,.104),'Y',-.139,(0,-.07,0)),
    'ks_bath': ((0,0,.098),'Z',-65,(.165,0,.07)),
    'ks_hatch': ((0,0,.14),'Z',90,(.182,-.105,0)),
    'ks_valve1': ((0,0,.14),'Z',120,(.0675,-.117,0)),
    'ks_valve2': ((0,0,.14),'Z',90,(.195,-.1125,0)),
    'ks_valve3': ((0,0,.14),'Z',90,(.2945,-.17,0)),
}
RADII = dict(valve1=.135,valve2=.225,valve3=.34,hatch=.21)


def switch(k,name,arm):
    if name in RADII:
        if arm:
            wheel(k,RADII[name],RIM if name=='hatch' else RED)
        else:
            boss(k,0,0,0,.095,.028,IRON,16)
            boss(k,0,0,.026,.052,.049,GREEN,12)
            boss(k,0,0,.074,.021,.062,BRASS)
            studs(k,.054,.054,.026)
    elif name=='knife':
        if arm:
            for x in (-.072,.072):
                k.box(x-.007,-.017,-.017,x+.007,.318,.017,BRASS)
            k.tube([(-.112,.31,0),(.112,.31,0)],.026,RED,12)
            for x in (-.103,.103):
                k.tube([(x-.005,.31,0),(x+.005,.31,0)],.028,GOLD,10)
        else:
            k.box(-.184,-.264,0,.184,.264,.04,WOOD,bevel=.012)
            k.box(-.148,-.231,.04,.148,.231,.051,DARK)
            studs(k,.16,.234,.04)
            for x in (-.072,.072):
                for y in (-.133,.116):
                    boss(k,x,y,.05,.044,.033,WHITE)
                    for s in SIDES:
                        a = x+s*.014
                        k.box(a-.006,y-.021,.082,a+.006,y+.021,.131,BRASS)
            k.picture('kt_amps',-.065,-.204,.065,-.165,.053)
    elif name in ('wall','floor'):
        floor = name=='floor'
        if arm:
            with k.at(tilt=-4 if floor else 32,scale=1 if floor else .41):
                k.lathe([(.049,-.1),(.037,.18),(.021,.79)],10,RED)
                k.lathe([(.043,.733),(.047,.759),(.031,.787),(.036,.946),(.042,.98),(.026,1)],12,RIM)
                k.lathe([(.032,.688),(.036,.735)],10,BRASS)
                k.line([(0,.26,0),(0,.34,.055),(0,.82,.055),(0,.88,.04)],.016,BRASS)
                k.tube([(-.077,0,0),(.077,0,0)],.072,IRON,12)
        elif floor:
            k.box(-.185,0,-.36,.185,.08,.36,IRON,bevel=.019)
            for s in SIDES:
                with k.at(s*.092,.24,0,turn=90):
                    h = Hole([(-.29,-.17),(.29,-.17),(.099,.054),(0,.103),(-.099,.054)])
                    k.plate(h,[],-.018,.018,GREEN,back=True,edge=True)
                    boss(k,0,0,-.042,.052,.088,BRASS,8)
                    k.line([(.31*math.sin(a),.31*math.cos(a)-.17,0) for a in np.linspace(-1.25,1.25,15)],.039,IRON)
            k.picture('kt_main',-.085,.011,.085,.066,.362)
        else:
            k.box(-.105,-.17,0,.105,.17,.059,GREEN,bevel=.016)
            studs(k,.078,.14,.059)
            for x in (-.048,.048):
                k.box(x-.013,-.062,.059,x+.013,.062,.15,IRON)
            k.tube([(-.073,0,.108),(.073,0,.108)],.019,BRASS)
    elif name=='button':
        if arm:
            boss(k,0,0,-.029,.034,.06,BRASS,16)
            boss(k,0,0,.03,.027,.005,GOLD,16)
        else:
            k.box(-.081,-.111,0,.081,.111,.029,OAK,bevel=.007)
            studs(k,.063,.093,.029,.006)
            boss(k,0,0,.029,.065,.016,BRASS,20)
            ring(k,.048,.011,BRASS,z=.051)
            k.picture('kt_main',-.05,.07,.05,.1,.031)
    elif name=='chain':
        if arm:
            # A short plunger travels through the guide as the chain is pulled.
            k.tube([(0,.139,0),(0,-.005,0)],.008,RIM)
            chain(k,19,.034)
            k.lathe([(.021,-.83),(.039,-.805),(.026,-.757),(.018,-.686),(.028,-.661),(.012,-.642)],10,WHITE)
            k.lathe([(.017,-.66),(.017,-.625)],8,BRASS)
        else:
            boss(k,0,0,0,.061,.105,IRON)
            boss(k,0,0,.1,.04,.028,BRASS)
            k.lathe([(.018,-.021),(.016,.144),(.022,.151)],10,IRON,(0,0,.104))
    elif name=='bath':
        if arm:
            k.tube([(-.19,0,.065),(-.145,0,.065),(-.063,0,0),(.063,0,0),(.145,0,.065),(.19,0,.065)],
                   [.029,.019,.026,.026,.019,.029],BRASS,10)
            boss(k,0,0,-.049,.047,.092,BRASS)
            boss(k,0,0,.04,.029,.017,GREEN,8)
        else:
            boss(k,0,0,0,.109,.03,GREEN,8)
            ring(k,.086,.009,BRASS,z=.033)
            boss(k,0,0,.027,.069,.04,BRASS,12)


def switches(out):
    for name,(pivot,axis,stroke,_) in MOTION.items():
        for part in ('','_base','_arm'):
            out[name+part] = k = RoomKit(None)
            if part!='_arm':
                switch(k,name[3:],False)
            if part!='_base':
                with k.at(*((0,0,0) if part else pivot)):
                    switch(k,name[3:],True)


def levers(builds,things,names=()):
    """Every sw_ use gets its lever in two parts: the base stands in the room, the arm is a work of its own. The game
    turns that one with her hand (stage_hand.inl); its box is no more than the spot where the palm lies."""
    names = dict(names)
    for room,k in builds.items():
        marks = {n:(p,-1000-r) for n,p,r in k.uses if r<0}
        for name,p,reach in list(k.uses):
            if reach<0 or not name.startswith('sw_'):
                continue
            near = [(math.dist(c[2],p),i) for i,c in enumerate(k.copies)
                    if c[0][:3] in ('ks_','kz_') and 'ks_'+c[0][3:] in MOTION]
            at,i = min(near,default=(9,-1))
            keep = k.R,k.o
            if at<.15:
                model,k.R,k.o = k.copies[i][:3]
                k.copies[i] = (model+'_base',*k.copies[i][1:])
            elif name[3:] in names:
                model = 'ks_'+names[name[3:]]
                q,yaw = marks.get(name,(p,0))
                k.R,k.o = k.__class__(None).R,np.array(q,float)
                k.put(model+'_base',0,0,0,turn=yaw)
                _,k.R,k.o = k.copies[-1][:3]
            else:
                continue
            pivot,axis,stroke,grip = MOTION['ks_'+model[3:]]
            if name=='sw_drain':     # under water the clip only pulls down
                stroke,grip = -stroke,(grip[0],-grip[1],grip[2])
            arm = f'ka_{room[3:5]}_{name[3:]}'
            things[arm] = things[model+'_arm']
            box = [g+s*.03 for s in (-1,1) for g in grip]
            if abs(stroke)<1:
                k.work(arm,'SLIDE',box,pivot,tuple(v+stroke*(j=='XYZ'.index(axis)) for j,v in enumerate(pivot)),.3)
            else:
                k.work(arm,'TURN',box,pivot,(*(float(q==axis) for q in 'XYZ'),stroke),.55)
            k.R,k.o = keep


def cables(make):
    k = make('drum')
    with k.at(0,.58,0,tilt=90):
        k.lathe([(.429,-.377),(.429,.377)],24,DARK)
        for y in np.linspace(-.325,.325,14):
            k.lathe([(.427,y-.023),(.45,y),(.427,y+.023)],20,IRON,cap=False)
        for s in SIDES:
            with k.at(0,.44*s,0,tilt=-90*s):
                k.plate(disc(0,0,.58,32),[disc(0,0,.08,12)],-.065,0,WOOD,back=True,edge=True)
                ring(k,.548,.013,IRON,z=.004)
                ring(k,.11,.027,IRON,z=.008,n=16)
                for j in range(8):
                    with k.at(roll=45*j):
                        boss(k,0,.25,0,.023,.016,RIM,6)
                        k.rect(-.003,.13,.003,.53,.002,OAK)
    # Trays start at the origin, going into -z. Left, right, riser, drop.
    for j in range(5):
        k = make('bend'+str(j) if j else 'tray')
        with k.at(roll=(0,180,0,90,-90)[j]):
            def path(x,y):
                if not j:
                    return [(x,y,0),(x,y,-2)]
                return [(1-(1-x)*math.cos(t),y,-(1-x)*math.sin(t)) for t in np.linspace(0,math.pi/2,10)]
            for s in SIDES:
                k.line(path(.236*s,0),.032,IRON,.135)
            for i in range(6):
                k.tube(path((i-2.5)*.07,.02),.032,(DARK,IRON,DARK,RED,GREEN,DARK)[i],7)
            for t in np.linspace(0,1,6):
                with k.at(*(path(0,0)[round(9*t)] if j else (0,0,-2*t)),turn=-10*round(9*t) if j else 0):
                    k.box(-.241,-.047,-.024,.241,-.014,.024,RIM)
    for on in (False,True):
        k = make('live' if on else 'relay')
        with k.papered('kt_oxide',.73,shiny=True):
            k.box(-.48,0,0,.48,2.08,.145,None)
            for x in (-.456,.456):
                k.box(x-.022,0,.14,x+.022,2.08,.41,None)
        for i in range(5):
            y = .195+i*.352
            k.box(-.45,y-.094,.14,.45,y,.413,GREEN)
            for j in range(5):
                x = (j-2)*.169
                k.lathe([(.068,0),(.068,.051),(.051,.064)],8,IRON,(x,y,.276))
                glow = on and (i*3+j)%4
                m = coat('gloss',244,124,42,ALWAYS) if glow else coat('gloss',74,79,70,SHINY)
                k.lathe([(.049,.051),(.055,.08),(.055,.201),(.027,.234),(.007,.242)],8,m,(x,y,.276),ao=.42 if glow else 1)
                k.box(x-.053,y-.064,.413,x+.053,y-.032,.416,WHITE)
                k.tube([(x,y+.2,.276),(x,y+.257,.243),(x,y+.266,.135)],.009,DARK,5)
        k.picture('kt_relay',-.188,1.903,.188,2.019,.147)
    k = make('junction')
    k.box(-.24,-.18,0,.24,.18,.142,IRON,bevel=.015)
    k.box(-.225,-.165,.14,.225,.165,.167,GREEN,bevel=.007)
    studs(k,.194,.138,.166)
    k.picture('kt_danger',-.154,-.049,.154,.049,.169)
    for x in (-.134,0,.134):
        k.lathe([(.028,-.31),(.028,-.24),(.042,-.227),(.042,-.175)],8,BRASS,(x,0,.072))
    for i in range(1,31):
        number(make('number'+str(i)),i)
    for name in ('lag','elbow','lead'):
        k = make(name)
        r = .062 if name=='lead' else .147
        if name=='elbow':
            pts = [(.5-.5*math.cos(t),.5*math.sin(t),0) for t in np.linspace(0,math.pi/2,11)]
        else:
            pts = [(0,0,0),(0,2,0)]
        with k.papered('kt_lime',.6):
            k.tube(pts,r,RIM if name=='lead' else None,14)
        for t in np.linspace(.04,.96,6 if name=='lag' else 2):
            a = t*math.pi/2 if name=='elbow' else 0
            with k.at(.5-.5*math.cos(a),.5*math.sin(a) if a else 2*t,0,roll=-math.degrees(a)):
                k.lathe([(1.085*r,-.021),(1.085*r,.021)],12,IRON,cap=False)


def number(k,i):
    k.box(-.157,-.122,0,.157,.122,.019,IRON,bevel=.007)
    k.picture('kt_number'+str(i),-.154,-.119,.154,.119,.02,flags=SHINY)
    studs(k,.13,.094,.02,.006,RIM)


def pits(make):
    k = make('barrow')
    for s in SIDES:
        x = .244*s
        k.line([(x,.225,-.65),(x,.43,-.23),(x,.45,.47),(x,.655,1.03)],.047,IRON)
        k.line([(x,.44,.18),(x,.023,.33),(x,.023,.45),(x,.45,.49)],.044,RUST)
        k.tube([(x,.61,.91),(x,.7,1.17)],.031,WOOD)
    with k.at(0,.225,-.65,turn=90):
        wheel(k,.225,IRON)
        boss(k,0,0,-.28,.032,.56,RIM)
    with k.papered('kt_oxide',.5):
        lower = np.array([(-.26,.43,-.36),(.26,.43,-.36),(.26,.43,.46),(-.26,.43,.46),(-.26,.43,-.36)])
        upper = lower*[1.43,1.83,1.38]
        k.sheet([lower,upper],None,smooth=False,two=True)
        k.floor(-.26,-.36,.26,.46,.43,None)
        k.line(upper,.032,RUST)
    for i in range(24):
        x,z = k.r.uniform(-.26,.26),k.r.uniform(-.41,.48)
        k.lathe([(.109,.444),(.126,.716),(.06,.81-.19*abs(x)-.13*abs(z))],5,DARK if i%3 else IRON,(x,0,z))
    k = make('clinker')
    k.lathe([(.91,0),(.72,.146),(.23,.4)],12,'coals')
    for i in range(48):
        t,r = i*2.4,k.r.uniform(.04,.95)
        with k.at(r*math.cos(t),max(.068,.435-r*.456),r*math.sin(t),turn=31*i,tilt=k.r.uniform(-15,15)):
            k.lathe([(.074,-.045),(.121,.027),(.057,.093)],5,(DARK,IRON,'coals',RUST)[i%4])
    k = make('soot')
    k.box(-1.05,0,0,1.05,.069,.074,IRON)
    for j in range(10):
        x = -.996+j*.202
        l = k.r.uniform(1.65,2.13)
        g = [[(x+u*.19+.105*v*v,-l*v,.042+.39*v*v+.047*math.sin(3*u+j+v*6)) for u in np.linspace(0,1,5)] for v in np.linspace(0,1,6)]
        k.sheet(g,coat('cloth',42+j%3*6,39+j%2*4,34),two=True)
        boss(k,x+.09,.031,.07,.016,.014,RIM,6)


def drain(k,h,kind):
    """Invert at y=0. Straight and tee ports at z=+/-2. Branch at x=2.
    Quarter curve from z=2 to x=2. Mouth centred in the xy plane."""
    # Cut both pipes on the bisector at the tee, leaving a clear bore.
    wet = math.acos(-1/3)
    a = np.r_[np.linspace(0,wet,15),np.linspace(wet,math.tau-wet,13)[1:],
              np.linspace(math.tau-wet,math.tau,15)[1:]]
    egg = np.array([(h*.37*math.sin(t)*(1+.21*math.cos(t)),h*.5*(1+math.cos(t))) for t in a])
    run = np.r_[0,np.cumsum(np.linalg.norm(np.diff(egg,axis=0),axis=1))]
    def shell(rows,dist):
        # Follow the developed length, including the narrowing invert. Only the crown
        # closes on a cut brick. Clip the bond at a tee rather than squeezing it to fit.
        g = np.array(rows)
        along = np.broadcast_to(dist,g.shape[:2])
        uv = np.stack([np.broadcast_to(run,g.shape[:2]),along],axis=-1)/.9
        for lo,hi,name in ((0,15,'kt_brick'),(14,27,'kt_slime'),(26,41,'kt_brick')):
            with k.papered(name,.9):
                k.sheet(g[:,lo:hi],None,two=True)
            for part in k.parts[-2:]:
                part[4][:] = uv[:,lo:hi].reshape(-1,2)
    def rim(z):
        path = [(x,y,z) for x,y in egg]
        k.tube(path,.048,'brick_dark',7,closed=True)
    if kind=='mouth':
        rim(0)
        rim(-.11)
        k.line([(x,y,-.055) for x,y in egg],.08,IRON,.12)
        for x in np.arange(-int(h*2),int(h*2)+1)*.17:
            y0,y1 = Hole(egg[:-1]).span(x)
            if y1>y0:
                k.box(x-.021,y0,-.066,x+.021,y1,-.024,IRON)
        for y in (.33*h,.7*h):
            l,r = Hole(egg[:-1]).span(y,1)
            k.box(l,y-.035,-.024,r,y+.035,.015,RUST)
        return
    if kind=='curve':
        angles = np.linspace(0,math.pi/2,19)
        shell([[(2-(2-x)*math.cos(t),y,2-(2-x)*math.sin(t)) for x,y in egg] for t in angles],2*angles[:,None])
        rim(2)
    elif kind=='fork':
        for s in SIDES:
            rows = np.array([[(x,y,2*s) for x,y in egg],[(x,y,s*max(0,x)) for x,y in egg]])
            shell(rows,rows[:,:,2]+2)
        rows = np.array([[(abs(z),y,z) for z,y in egg],[(2,y,z) for z,y in egg]])
        shell(rows,rows[:,:,0])
        rim(2)
    else:
        shell([[(x,y,z) for x,y in egg] for z in (-2,2)],[[0],[4]])
        rim(1.92)
        rim(-.08)


def bath(make):
    for j,h in enumerate((1.2,1.7,2.2),1):
        k = make('pillar'+str(j))
        k.box(-.174,.04,-.174,.174,h-.04,.174,'limestone')
        count = round((h-.2)/.086)
        for i in range(count):
            with k.at(turn=k.r.uniform(-3,3)):
                y = .1+i*(h-.2)/count
                k.box(-.19,y,-.19,.19,y+(h-.2)/count-.006,.19,
                      coat('brick_red',int(k.r.integers(151,217)),113,84),bevel=.007)
        for y in (0,h-.1):
            k.box(-.269,y,-.269,.269,y+.1,.269,'brick_stock',bevel=.015)
    k = make('furnace')
    opening = arch(0,.0,1.12,1.02,n=16)
    k.plate(arch(0,0,1.77,1.35,n=16),[opening],-.38,0,'brick_red',edge=True,reveal='brick_dark')
    k.ngon(opening,-.375,DARK)
    for j in range(17):
        with k.at(0,.46,0,roll=(j-8)*10.55):
            k.box(-.058,.56,-.184,.058,.81,.054,'brick_stock' if j==8 else 'brick_dark',bevel=.008)
    for x in np.linspace(-.5,.5,9):
        k.box(x-.017,0,-.081,x+.017,.39,-.035,IRON)
    k.box(-.61,.275,-.038,.61,.324,.011,RUST)
    for i in range(17):
        k.lathe([(.079,0),(.054,.055+.069*math.sin(i)**2)],6,
                DARK if i%3 else coat('gloss',202,72,25,ALWAYS),(k.r.uniform(-.46,.46),0,k.r.uniform(-.29,-.12)),ao=.37)


def lock(make):
    k = make('hatch')
    boss(k,0,0,0,.5,.072,IRON,32)
    boss(k,0,0,.07,.434,.027,GREEN,32)
    ring(k,.416,.018,RIM,z=.104,n=32)
    for j in range(16):
        with k.at(roll=22.5*j):
            boss(k,0,.467,.072,.021,.018,BRASS,6)
            if not j%2:
                k.box(-.017,.07,.095,.017,.417,.119,IRON)
    for y in (-.23,.23):
        k.box(-.47,y-.043,.055,-.24,y+.043,.146,IRON)
        k.lathe([(.038,-.071),(.038,.071)],8,BRASS,(-.444,y,.119))
    k = make('tank')
    k.lathe([(1.2,0),(1.2,.24),(1.145,.24),(1.145,0),(1.2,0)],36,IRON,cap=False)
    for y in (.01,.194):
        k.lathe([(1.223,y),(1.223,y+.036)],36,RUST,cap=False)
    for i in range(24):
        with k.at(turn=i*15):
            boss(k,0,.12,1.192,.034,.032,RIM,6)
    k = make('gauge')
    boss(k,0,0,0,.173,.087,IRON,24)
    ring(k,.155,.017,BRASS,z=.091,n=32)
    round_print(k,'dial',.148,.092)
    k.lathe([(.029,-.253),(.029,-.163)],8,BRASS,(0,0,.041))
    k = make('needle')
    k.plate([(-.009,-.042),(.009,-.042),(.003,.131),(-.003,.131)],[],0,.005,DARK,back=True,edge=True)
    boss(k,0,0,0,.016,.01,RED)
    k = make('bags')
    for i in range(8):
        with k.at((i%3-1)*.54+(.18 if i>=6 else 0),.17*(i//3),k.r.uniform(-.04,.04),turn=k.r.uniform(-6,6)):
            with k.at(scale=(1,.82,.63)):
                k.lathe([(.171,0),(.258,.03),(.294,.113),(.261,.19),(.17,.228)],10,
                        coat('cloth',170-6*i,147-4*i,106-3*i))
            k.box(-.267,.082,-.014,.267,.11,.017,OAK)
            k.tube([(.208,.116,0),(.309,.138,0)],[.022,.043],WOOD,6)
    k = make('belt')
    ring(k,.303,.079,RED,z=.082,n=40,section=10)
    ring(k,.41,.009,WOOD,z=.08,n=32)
    for j in range(4):
        with k.at(0,0,.082,roll=j*90):
            k.tube([(.303*math.cos(a),.303*math.sin(a),0) for a in (-.18,-.09,0,.09,.18)],.083,WHITE,10,cap=False)
            k.box(-.017,.362,-.011,.017,.423,.011,WHITE)
    boat(make('boat'))


def boat(k):
    # Hull flares to the gunwale. Bow +z. Paired oars stowed across the thwarts.
    stations = [(-1.59,.39,.48),(-.94,.582,.433),(0,.636,.428),(.72,.53,.47),(1.32,.322,.55),(1.78,.026,.691)]
    for s in SIDES:
        def strake(t):
            return [(s*w*(.44+.56*t),.027+h*t+.41*(h-.428),z) for z,w,h in stations]
        for j in range(5):
            k.sheet([strake(j/5),strake((j+1)/5)],(WOOD,OAK,WOOD,GREEN,GREEN)[j],two=True)
        k.line(strake(1),.044,OAK)
        k.line(strake(.8),.023,WHITE)
        for z,w,h in stations[1:-1]:
            k.line([(0,.063,z),(s*w*.4,.066,z),(s*w*.91,h,z)],.045,OAK)
        with k.at(.157*s,.397,0,turn=-s*4):
            k.tube([(0,0,-1.25),(0,0,1.21)],.024,WOOD,8)
            k.box(-.078,-.016,-1.34,.078,.016,-.82,OAK,bevel=.013)
            k.tube([(0,0,.13),(0,0,.42)],.032,RIM,8)
    k.sheet([strake(0),[(-x,y,z) for x,y,z in strake(0)]],WOOD,two=True)
    k.plate([(-.17,.034),(.17,.034),(.39,.521),(-.39,.521)],[],-1.61,-1.58,GREEN,back=True,edge=True)
    k.box(-.033,0,-1.59,.033,.09,1.74,OAK)
    k.box(-.031,.118,1.755,.031,.846,1.796,OAK,bevel=.008)
    for z,w in ((-1.14,.47),(-.13,.576),(.81,.482)):
        k.box(-w,.328,z-.135,w,.366,z+.135,WOOD,bevel=.008)


def dressing(make):
    cables(make)
    pits(make)
    bath(make)
    lock(make)
    for j,h in enumerate((1.6,2.4,3.4),1):
        for kind in ('drain','curve','fork','mouth'):
            drain(make(kind+str(j)),h,kind)
    make('tide').picture('kt_tide',-1,-.14,1,.14,.003)


def models():
    out = {}
    def make(name):
        out['kt_'+name] = k = RoomKit(None)
        return k
    switches(out)
    dressing(make)
    railway(out,make)
    tools(make)
    logbook(make)
    supplies(make)
    for i in range(15):
        umbrella(make(f'brolly{i+1:02}'),i)
    out['kt_brolly'] = out['kt_brolly01']
    wear(out)
    import signal_boxes
    out.update(signal_boxes.models())
    return out


def outline(points):
    """Die drawings in millimetres. Put the corners on the packer's grid before cutting."""
    p = np.rint(points)
    p = p[np.any(p!=np.roll(p,1,axis=0),axis=1)]
    if np.sum(p[:,0]*np.roll(p[:,1],-1)-p[:,1]*np.roll(p[:,0],-1))<0:
        p = p[::-1]
    return Hole(p)


def punch(i):
    if i==0:
        side = [(27,-35),(27,-29),(19,-29),(19,-21),(15,-21),(11,15),(15,17),
                (15,25),(9,25),(9,33),(12,33),(11,36),(8,39),(2,42),(1,46)]
        return outline(side+[(-x,y) for x,y in reversed(side)])
    if i==1:
        return outline(disc(0,0,40,48).p)
    if i==2:
        return outline([(-45,-15),(-41,-13),(-37,-9),(-28,4),(-22,12),(-15,19),(-7,24),
                        (2,27),(12,27),(20,25),(25,21),(28,15),(28,10),(26,6),(21,4),
                        (22,7),(20,11),(15,13),(10,12),(7,9),(5,4),(6,-3),(10,-9),
                        (15,-12),(23,-14),(30,-13),(32,-17),(37,-19),(44,-20),(39,-23),
                        (33,-25),(27,-25),(23,-23),(23,-20),(16,-24),(10,-25),(5,-24),
                        (2,-22),(2,-19),(-3,-22),(-9,-24),(-16,-24),(-20,-22),(-21,-19),
                        (-19,-16),(-23,-17),(-29,-21),(-36,-23),(-41,-22),(-44,-19)])
    if i==3:
        return outline([(-13,-36),(-15,-29),(-20,-22),(-24,-6),(-35,12),(-36,16),
                        (-34,19),(-31,20),(-28,18),(-17,2),(-15,2),(-14,4),(-22,31),
                        (-21,34),(-18,36),(-15,35),(-13,32),(-6,9),(-4,8),(-3,10),
                        (-4,38),(-3,41),(0,42),(3,41),(4,38),(5,10),(7,9),(9,11),
                        (13,33),(15,36),(19,37),(21,35),(22,32),(16,3),(16,-4),
                        (18,-7),(21,-6),(27,1),(33,5),(38,6),(41,4),(41,1),(39,-2),
                        (32,-8),(25,-20),(16,-29),(14,-35),(11,-36)])
    # A little more than half a moon. Both points are filed sharp.
    return outline([(5+37*math.cos(a),37*math.sin(a)) for a in np.linspace(1.21,5.47,26)]+
                   [(23+31*math.cos(a),3+31*math.sin(a)) for a in np.linspace(4.9,1.71,21)])


def token(k,i):
    # Three lantern panes and the eight wheel sectors have thin, recessed ties on the reverse.
    def strike(h,holes):
        start = len(k.parts)
        # Earcut gets integral millimetres so collinear vertices stay collinear.
        with k.at(scale=.001):
            k.plate(h,holes,-5,5,BRASS,back=True,edge=True,reveal=RUST)
        for side,name in enumerate(('kt_obverse','kt_token'+str(i+1))):
            j = start+side
            k.tag[j].update(pic=('pic',name),mat=0,tint=0xffffffff)
            xy = k.parts[j][0][:,:2]
            if not side:
                a = i*math.tau/5
                xy = xy@np.array([[math.cos(a),math.sin(a)],[-math.sin(a),math.cos(a)]])
            k.parts[j][4][:] = .5+xy*[(-1 if side else 1)/.11,-1/.11]
    strike(outline(disc(0,0,55,48).p),[punch(i)])
    if i==0:
        for x,w,y,h in [(-12,3,21,4),(12,3,21,4),(-6,3,29,6),(0,4,29,6),(6,3,29,6)]:
            k.box((x-w/2)*.001,(y-h/2)*.001,-.005,(x+w/2)*.001,(y+h/2)*.001,.005,BRASS)
            k.box((x-1)*.001,y*.001,-.004,(x+1)*.001,.043,-.002,DARK)
    if i==1:
        for j in range(8):
            angle = j*math.pi/4
            sector = [(r*math.cos(angle+t),r*math.sin(angle+t))
                      for r,arc in [(32,np.linspace(.095,.69,6)),(12,[.54,.39,.25])] for t in arc]
            strike(outline(sector),[])
            with k.at(roll=22.5+45*j):
                k.box(-.001,0 if j%4==0 else .03,-.004,.001,.042,-.002,DARK)
        boss(k,0,0,-.005,.004,.009,RUST,10)
    with k.at(tilt=90):
        k.lathe([(.052,-.005),(.053,-.006),(.055,-.005),(.055,.005),(.053,.006),(.052,.005)],
                48,GOLD,cap=False)
    # Unroll the hide round a torus. The wrapped joins and thread run with the leather.
    a,b = np.meshgrid(np.linspace(0,math.tau,65),np.linspace(0,math.tau,13),indexing='ij')
    r = .046+.007*np.cos(b)
    g = np.stack([r*np.cos(a),r*np.sin(a)-.105,.007*np.sin(b)],axis=2)
    with k.papered('kt_hide',.045,shiny=True):
        k.sheet(g,None,around=True,along=True)
        k.parts[-1][4][:] = np.stack([a*6/math.tau,b/math.tau],axis=2).reshape(-1,2)
    for j in range(36):
        with k.at(0,-.105,0,roll=j*10):
            k.tube([(-.003,.046,.007),(.002,.047,.007)],.001,coat('cloth',231,184,119),5,cap=False)
    k.plate(arch(0,-.071,.015,.021,n=6),[],-.009,.009,BRASS,back=True,edge=True)
    boss(k,0,-.055,.009,.004,.003,GOLD,10)


def gate(k):
    with k.papered('kt_oxide',.385,shiny=True):
        for x in np.linspace(-.88,.88,13):
            k.box(x-.027,.199,-.029,x+.027,2.7,.029,None)
            k.plate([(x,0),(x+.042,.244),(x-.042,.244)],[],-.032,.032,None,back=True,edge=True)
            for y in (.26,1.91,2.53):
                boss(k,x,y,.056,.022,.019,RIM,7)
        for y in (.26,1.91,2.53):
            k.box(-1.1,y-.046,.029,1.1,y+.046,.057,None)
            k.box(-1.1,y-.046,-.057,1.1,y+.046,-.029,None)
        for s in SIDES:
            x = .999*s
            k.box(x-.089,.008,-.045,x+.089,2.7,.045,None)
            boss(k,x,2.582,.05,.096,.048,IRON,14)
            boss(k,x,2.582,.094,.041,.025,BRASS,8)
            with k.at(x,2.465,.092):
                chain(k,15,.082)
            k.lathe([(.081,.427),(.094,.47),(.087,1.146),(.059,1.213),(.026,1.285)],10,None,(x,0,.093))
            for y in (.53,1.121):
                k.lathe([(.091,y),(.091,y+.036)],10,RIM,(x,0,.093),cap=False)


MACHINE_FOOT = .26          # its iron step: the handle then lies where her arm reaches it standing
MACHINE_PIVOT = (0,.857+MACHINE_FOOT,.294)


def machine(k,free):
    for y,w,d,h in ((0,.43,.4,.12),(.12,.38,.35,MACHINE_FOOT-.12)):
        k.box(-w,y,-d,w,y+h,d,IRON,bevel=.014)
    with k.at(0,MACHINE_FOOT,0):
        cabinet(k,free)


def cabinet(k,free):
    with k.papered('kt_red',.415,shiny=True):
        for y,w,d,h in ((0,.343,.313,.043),(.042,.316,.294,.132),(.174,.301,.279,.065),
                        (.238,.269,.243,.957),(1.19,.296,.272,.055),(1.245,.271,.246,.046),
                        (1.29,.238,.215,.038)):
            k.box(-w,y,-d,w,y+h,d,None,bevel=.016)
        for s in SIDES:
            for t in SIDES:
                k.lathe([(.029,.21),(.03,.315),(.022,1.112),(.03,1.198)],8,None,(s*.251,0,t*.232))
            for z in (-.276,.276):
                k.lathe([(.023,.043),(.023,.071)],6,RIM,(s*.303,0,z))
        for a in range(0,360,90):
            front = a==0
            with k.at(turn=a):
                z = .243 if a%180==0 else .269
                height = .43 if front else .73
                h = arch(0,.31,.34,height,n=12)
                k.plate(h,[h.grown(-.021)],z,z+.018,None,edge=True)
                k.line([(x,y,z+.02) for x,y in h.p],.005,RIM,closed=True)
    # Bell and striker, raised brass slot, glazed indicator and spindle.
    k.lathe([(.163,1.325),(.158,1.35),(.147,1.368)],24,IRON)
    k.lathe([(.141,1.353),(.148,1.37),(.125,1.385),(.108,1.427),(.068,1.455),
             (.023,1.462),(.016,1.485),(.031,1.495),(.019,1.51)],24,BRASS)
    k.tube([(.178,1.328,0),(.178,1.403,0),(.14,1.417,0)],.01,IRON)
    boss(k,.141,1.414,-.014,.021,.028,RIM)
    with k.at(0,1.055,.244):
        k.box(-.171,-.068,0,.171,.068,.034,BRASS,bevel=.01)
        k.box(-.123,-.019,.034,.123,.019,.039,DARK,bevel=.004)
        k.box(-.113,-.023,.039,.113,-.017,.052,GOLD)
        studs(k,.143,.043,.034,.009,IRON)
    boss(k,0,.857,.241,.076,.055,IRON,20)
    boss(k,0,.857,.289,.06,.009,BRASS,16)
    k.box(-.118,.403,.241,.118,.502,.268,BRASS,bevel=.009)
    k.picture('kt_free' if free else 'kt_locked',-.108,.419,.108,.486,.27,flags=SHINY)


def handle(k):
    boss(k,0,0,0,.047,.052,BRASS,16)
    boss(k,0,0,.05,.028,.015,GOLD,6)
    k.tube([(-.035,0,.034),(-.068,-.048,.043),(-.083,-.12,.077),(-.067,-.15,.083),
            (.067,-.15,.083),(.083,-.12,.077),(.068,-.048,.043),(.035,0,.034)],.016,BRASS,9)
    k.tube([(-.063,-.15,.083),(.063,-.15,.083)],.023,OAK,12)
    for x in (-.06,.06):
        k.tube([(x-.005,-.15,.083),(x+.005,-.15,.083)],.025,GOLD,12)


def signal(k,clear):
    for y,w,h in ((0,.586,.116),(.116,.52,.663),(.779,.59,.065),(.844,.576,.512),(1.356,.61,.065)):
        k.box(-w,y,-.246,w,y+h,.246,IRON if y!=.116 else GREEN,bevel=.026)
    for i in range(5):
        with k.at((i-2)*.215,1.072,.247):
            k.box(-.094,-.081,0,.094,.081,.029,BRASS,bevel=.009)
            studs(k,.074,.063,.029,.008,IRON)
            k.box(-.071,-.013,.029,.071,.013,.033,DARK)
            k.box(-.071,-.022,.033,.071,-.012,.054,GOLD)
            k.picture('kt_slot'+str(i+1),-.043,.109,.043,.173,.002)
    k.picture('kt_line',-.296,.868,.296,.982,.25)
    for x in (-.433,.433):
        k.box(x-.024,.112,.244,x+.024,.79,.263,BRASS)
    for y in np.linspace(.274,.634,9):
        k.box(-.285,y,.243,.285,y+.018,.27,IRON)
    k.lathe([(.126,1.418),(.126,1.51),(.077,1.56),(.077,1.83)],12,GREEN)
    k.box(-.218,1.705,-.176,.218,2.576,.082,IRON,bevel=.04)
    for j,y in enumerate((1.931,2.347)):
        lit = bool(j)==clear
        colour = (48,232,137) if j else (232,53,31)
        m = coat('gloss',*colour,ALWAYS) if lit else coat('gloss',*(c//4 for c in colour),SHINY)
        ring(k,.167,.024,RIM,y=y,z=.109)
        with k.at(0,y,.08,tilt=90):
            k.lathe([(.156,0),(.155,.043),(.131,.081),(.073,.097),(.022,.1)],24,m,ao=.53 if lit else 1)
            k.lathe([(.193,0),(.186,.24)],16,IRON,cap=False,arc=.5)


def railway(out,make):
    for i in range(5):
        token(make('token'+str(i+1)),i)
        if i<4:
            k = make('seal'+str(i+1))
            boss(k,0,0,-.007,.07,.013,BRASS,40)
            round_print(k,'seal'+str(i+1),.068,.007)
            ring(k,.068,.002,GOLD,z=.006,n=40,section=5)
    gate(make('gate'))
    for i in range(1,6):
        out['kg_'+str(i)] = out['kt_gate']
    for free in (False,True):
        signal(make('green' if free else 'signalbox'),free)
        machine(make('unlocked' if free else 'locked'),free)
        k = make('machine_on' if free else 'machine')
        machine(k,free)
        with k.at(*MACHINE_PIVOT,roll=90 if free else 0):
            handle(k)
    handle(make('handle'))


def wear(out):
    """Soot and small scratches in one common tile. Use model space for the moving parts."""
    for k in out.values():
        for t,p,n,ao,uv,tri in k.pieces():
            if t['pic'] or t['bits']&ALWAYS or t['tint']==0xffffffff:
                continue
            t['pic'] = ('tile','kt_wear')
            size = .35 if t['bits']&SHINY else .55
            uv[:] = p@np.array([[1,-.21],[.2,1],[-.62,.83]])/size


def key(k,i):
    m = (BRASS,RIM,GREEN)[i]
    if i==0:
        # One bow with a pinched waist, cast in a single piece.
        a = np.linspace(0,math.tau,49)
        k.tube([(.033*math.cos(t),.019*math.sin(t)*(1-.17*math.cos(4*t)),0) for t in a],
               .0045,m,10,closed=True)
    elif i==1:
        ring(k,.026,.006,m,n=8)
        ring(k,.013,.003,BRASS,n=12)
    else:
        k.plate([(-.034,-.027),(.034,-.027),(.034,.027),(-.034,.027)],
                [disc(-.014,.003,.01,12),disc(.014,.003,.01,12)],-.004,.004,m,back=True,edge=True)
    k.lathe([(.006,-.132),(.007,-.127),(.006,-.048),(.009,-.042),(.008,-.019),(.006,-.012)],12,m)
    for y in (-.124,-.045,-.034):
        k.lathe([(.009,y),(.009,y+.004)],12,GOLD,cap=False)
    if i==0:
        k.plate([(-.005,-.119),(-.032,-.119),(-.032,-.11),(-.017,-.11),(-.017,-.102),
                 (-.032,-.102),(-.032,-.092),(-.005,-.092)][::-1],[],-.004,.004,m,edge=True,back=True)
        return
    for j in range(3):
        x = -.014-.005*((i+j)%3)
        y = -.121+.009*j
        k.box(x,y,-.003,0,y+.006,.003,m)
    k.box(-.013,-.12,-.003,-.005,-.096,.003,m)


def accumulator(k):
    for s in SIDES:
        for x in (-.115,0,.115):
            k.box(x-.054,.029,s*.066-.057,x+.054,.243,s*.066+.057,
                  coat('gloss',72,119,106,SHINY),bevel=.012)
            k.box(x-.055,.243,s*.066-.057,x+.055,.261,s*.066+.057,DARK)
            k.lathe([(.026,.261),(.026,.266),(.019,.27),(.019,.284)],8,RIM,(x,0,s*.066))
            k.box(x-.043,.05,s*.125-.002,x-.034,.228,s*.125+.002,GREEN)
        for z in (-.14,.14):
            k.box(.175*s-.014,0,z-.013,.175*s+.014,.263,z+.013,OAK)
        for y in (.012,.146):
            k.box(-.192,y,.14*s-.014,.192,y+.067,.14*s+.014,WOOD,bevel=.003)
            k.box(.175*s-.013,y,-.13,.175*s+.013,y+.067,.13,WOOD)
        k.tube([(.18*s,.174,-.074),(.228*s,.174,-.074),(.228*s,.174,.074),(.18*s,.174,.074)],.008,IRON)
        k.tube([(-.115,.272,.066*s),(.115,.272,.066*s)],.007,BRASS)
    k.box(-.186,0,-.15,.186,.03,.15,OAK)
    k.picture('kt_acid',-.142,.151,.142,.205,.156)
    k.tube([(-.115,.275,-.066),(-.136,.338,-.036),(-.136,.338,.036),(-.115,.275,.066)],.009,RED)


def tools(make):
    k = make('fuse')
    with k.papered('kt_craze',.078,shiny=True):
        k.lathe([(.024,-.067),(.027,-.05),(.027,.05),(.024,.067)],24,None)
    for s in SIDES:
        with k.at(tilt=90-90*s), k.papered('kt_copper',.076,shiny=True):
            k.lathe([(.027,.045),(.031,.047),(.031,.053),(.028,.055),(.028,.08),
                     (.031,.082),(.031,.088),(.027,.09)],24,None)
            k.lathe([(.0315,.048),(.0315,.05)],24,BRASS,cap=False)
    k = make('stamp')
    with k.papered('kt_walnut',.092,shiny=True):
        k.lathe([(.022,-.049),(.022,-.044),(.014,-.039),(.012,-.027),(.014,-.015),
                 (.025,-.003),(.029,.01),(.028,.023),(.023,.032),(.013,.039),(.008,.041)],24,None,cap=False)
        # Fan the small end across its centre so rounding cannot collapse edge triangles.
        top = [(.008*math.cos(t),.041,-.008*math.sin(t)) for t in np.linspace(0,math.tau,25)]
        for a,b in zip(top,top[1:]):
            k.poly([a,b,(0,.042,0)],None)
    k.lathe([(.038,-.075),(.042,-.073),(.042,-.052),(.039,-.049),(.021,-.048),(.017,-.044)],32,BRASS,cap=False)
    with k.at(tilt=180):
        k.lathe([(.038,.074),(.038,.078)],24,DARK)
    k.lathe([(.043,-.072),(.043,-.07)],32,GOLD,cap=False)
    for i,n in enumerate(('kioskkey','boxkey','shelterkey')):
        key(make(n),i)
    k = make('crank')
    # Straight reach 600 mm from socket to the end of the turned grip.
    # Forged bends on both sides of the throw.
    def corner(x,y,r,a):
        return [(x+r*math.cos(t),y+r*math.sin(t)) for t in np.linspace(a,a+math.pi/2,6)]
    bar = [(-.492,-.282)]+corner(-.333,-.213,.069,-math.pi/2)
    bar += corner(-.219,-.066,.045,math.pi/2)[::-1]+[(-.07,-.021),(-.07,.021)]
    bar += corner(-.219,-.066,.087,math.pi/2)+corner(-.333,-.213,.027,-math.pi/2)[::-1]+[(-.492,-.24)]
    with k.papered('kt_oxide',.145,shiny=True):
        k.plate(bar,[],-.021,.021,None,back=True,edge=True)
        k.box(-.51,-.382,-.031,-.444,-.229,.031,None,bevel=.006)
    k.box(-.502,-.383,-.019,-.452,-.377,.019,DARK)
    with k.at(roll=-90):
        with k.papered('kt_walnut',.135,shiny=True):
            k.lathe([(.035,-.182),(.047,-.16),(.054,-.098),(.055,-.049),(.044,.038),
                     (.049,.054),(.049,.078),(.042,.09)],24,None)
        with k.papered('kt_oxide',.14,shiny=True):
            k.lathe([(.047,-.214),(.053,-.209),(.053,-.17),(.046,-.166)],20,None)
    accumulator(make('accu'))
    wheel(make('sluice'),.225,GREEN)
    k = make('valvekey')
    k.lathe([(.042,-.676),(.042,-.602),(.024,-.584),(.017,-.043),(.029,-.028),(.029,.018)],8,IRON)
    k.lathe([(.044,-.617),(.044,-.599)],8,BRASS)
    k.tube([(-.236,0,0),(.236,0,0)],.02,RIM,12)
    for x in (-.23,.23):
        k.tube([(x-.013,0,0),(x+.013,0,0)],.024,BRASS,12)


def logbook(make):
    for i in range(5):
        k = make('leaf'+str(i+1))
        rng = np.random.default_rng(710+i)
        with k.at(tilt=-90):
            # Rounded edges and a turned-down corner above the binding.
            page = Hole([(-.086,-.125),(.082,-.125),(.086,-.121),(.086,.121),
                         (.082,.125),(-.075,.125),(-.086,.113)])
            k.ngon(page,.001,('@kt_log'+str(i+1),None),.5+page.p*[1/.172,-4])
            k.poly([(-.086,.113,.002),(-.074,.114,.005),(-.075,.125,.002)],coat('gloss',194,148,95))
            k.picture('kt_sketch'+str(i+1),-.071,-.117,.069,-.054,.002)
            # Torn binding edge, a few longer teeth where the thread broke.
            torn = [[(-.087-rng.uniform(.001,.004),y,.001),(-.08625,y,.001)]
                    for y in np.linspace(-.125,.113,54)]
            m = coat('gloss',211,181,132)
            k.sheet(torn,m,smooth=False,two=True)
            k.ngon(page,0,m,back=True)
    k = make('ticket')
    k.box(-.044,0,-.024,.044,.002,.024,WOOD)
    k.lying('kt_ticket',-.044,-.024,.044,.024,.003)


def umbrella(k,i):
    # Butt in the hand. Spiral folds in the silk, eight ribs and their ferrule.
    # What the clerk and the owners say of each is there to be seen: ribbon, paint, string, chalk, a short one, initials.
    short = .8 if i==7 else 1
    silk = ((43,42,46),(70,39,47),(38,52,59),(50,62,53),(85,64,48))[i%5]
    k.lathe([(.004,-.868*short),(.009,-.788*short),(.009,.019)],10,IRON)
    k.lathe([(.004,-.878*short),(.007,-.852*short),(.007,-.819*short)],8,WHITE if i==5 else RIM)
    folds = []
    for j in range(33):
        t = j*math.pi/16
        fold = 1-.245*math.sin(4*t)**2
        row = []
        for y,r in ((-.811,.012),(-.724,.03),(-.47,.048),(-.285,.047),(-.186,.062),(-.116,.072)):
            a = t+y*(.85+.08*i)
            row.append((r*fold*math.sin(a),y*short+.011*math.sin(8*t+1.4)*r/.072,r*fold*math.cos(a)))
        folds.append(row)
    k.sheet(folds,coat('cloth',*silk),around=True,two=True)
    for row in folds[::4][:-1]:
        k.tube(row,.002,coat('cloth',*(c+32 for c in silk)),4,cap=False)
        x,y,z = row[-1]
        k.tube([(x,y-.01,z),(x,y+.013,z)],.003,BRASS,5)
    if i==11:
        for y in (-.302,-.293,-.283,-.274):
            k.lathe([(.049,y-.004),(.053,y),(.049,y+.004)],12,WHITE)
        k.tube([(-.004,-.29,.053),(.02,-.33,.058),(.011,-.375,.055)],.003,WHITE,6)
        k.tube([(.004,-.29,.053),(-.017,-.34,.057),(-.008,-.41,.052)],.003,WHITE,6)
    else:
        k.lathe([(.048,-.306*short),(.049,-.267*short)],14,OAK)
        boss(k,0,-.285*short,.048,.008,.005,BRASS,8)
    if i==4:
        red = coat('cloth',156,58,62)
        k.lathe([(.05,-.258),(.051,-.236)],14,red)
        for s in SIDES:
            k.box(-.004+.012*s,-.33,.05,.006+.012*s,-.245,.054,red,bevel=.001)
            k.tube([(0,-.247,.052),(.02*s,-.232,.06),(.031*s,-.247,.06),(.016*s,-.255,.057),(0,-.247,.052)],.004,red,6)
    if i==13:
        for t,y in ((.2,-.29),(.75,-.282),(-.4,-.296)):
            boss(k,.049*math.sin(t),y,.049*math.cos(t),.007,.002,WHITE,8)
    k.lathe([(.014,-.122),(.021,-.107),(.021,-.083),(.011,-.072),(.011,-.02),
             (.018,-.02),(.018,-.012)],12,BRASS)
    k.box(-.055,-.085,-.002,.055,-.052,.024,BRASS,bevel=.003)
    k.picture('kt_tag'+str(i+1),-.052,-.082,.052,-.055,.025,flags=SHINY)
    grip(k,i)


def grip(k,i):
    m = (WOOD,RIM,OAK,WHITE,BRASS)[i%5]
    if i==13:
        # A whippet in dark horn, ears laid back.
        k.lathe([(.014,-.036),(.012,.028),(.021,.047),(.018,.064)],10,OAK)
        k.tube([(-.01,.058,0),(.019,.059,0),(.085,.049,0)],[.015,.021,.008],OAK,10)
        boss(k,.084,.05,-.009,.008,.018,DARK)
        for s in SIDES:
            k.tube([(.008,.069,.012*s),(-.018,.083,.012*s),(-.05,.079,.009*s)],[.009,.01,.003],OAK)
            boss(k,.019,.064,s*.016,.004,.006*s,GOLD)
    elif i in (0,3,9):
        dog = i==3
        k.lathe([(.016,-.036),(.021,.014),(.031,.038),(.028,.059),(.014,.071)],12,m)
        if dog:
            k.tube([(0,.043,0),(.035,.035,0),(.082,.022,0)],[.024,.017,.011],m,10)
            k.tube([(.078,.023,0),(.089,.024,0)],.011,DARK,8)
            for s in SIDES:
                k.tube([(-.007,.055,s*.018),(-.032,.066,s*.026),(-.038,.029,s*.027)],
                       [.011,.014,.005],m,8)
        else:
            if i==9:
                k.tube([(-.014,.059,0),(-.035,.081,0),(-.05,.074,0)],[.012,.009,.003],BRASS)
            k.tube([(.015,.033,0),(.042,.03,0),(.071,.034,0)],[.013,.01,.006],BRASS,10)
            k.box(.027,.027,-.016,.067,.035,.016,BRASS,bevel=.003)
        for s in SIDES:
            boss(k,.016,.049,.018*s,.005,.008*s,DARK)
        k.lathe([(.021,-.009),(.0225,.014)],12,RIM if i==9 else GOLD)
        if i==9:
            for path in ([(-.004,.0085),(-.009,.0095),(-.011,.006),(-.0095,.0035),(-.0055,.0015),(-.004,-.0015),(-.006,-.005),(-.0105,-.004)],
                         [(.011,.0075),(.0075,.0095),(.0045,.007),(.0035,.002),(.0045,-.003),(.0075,-.0055),(.011,-.0035)]):
                k.tube([(x,y,math.sqrt(.0222**2-x*x)) for x,y in path],.001,DARK,5)
    elif i in (1,6,10):
        ring(k,.052,.009,RIM if i!=10 else BRASS,y=.046,n=56,section=12,aspect=1+i*.023)
        if i==10:
            ring(k,.039,.004,RIM,y=.046,n=48,section=10,aspect=1.46)
        k.lathe([(.017,-.038),(.021,-.012),(.012,.005)],10,m)
    elif i in (5,8,11):
        k.lathe([(.014,-.037),(.019,.018),(.035,.041),(.036,.063),(.024,.083),(.012,.087)],6 if i==11 else 8+i,m)
        if i==8:
            k.lathe([(.017,.084),(.012,.105),(.006,.108)],10,GREEN)
        if i==5:
            k.lathe([(.02,.01),(.022,.019)],12,BRASS)
        ring(k,.022,.004,BRASS,y=.048,z=.029,n=12)
        boss(k,0,.048,.029,.018,.008,GREEN if i==8 else IRON,8)
    else:
        r = .041+.001*i
        path = [(0,-.043,0),(0,.027,0)]+[(r*(1-math.cos(t)),.027+r*math.sin(t),0) for t in np.linspace(math.pi/32,math.pi,32)]
        path.append((2*r,.006-.002*i,0))
        k.tube(path,.015,WOOD if i==2 else ASH if i==14 else m,14)
        if i==12:
            k.lathe([(.018,-.01),(.018,.023)],8,RIM)
        if i in (2,7):
            for j in (0,8,16,24,33):
                q = np.array(path[j:j+2])
                v = q[1]-q[0]
                k.tube(q.mean(0)+v/np.linalg.norm(v)*np.array([[-.002],[.002]]),.018,BRASS,12)
        x,y,z = path[-1]
        k.lathe([(.016,y-.003),(.016,y+.009)],16,BRASS,(x,0,z))


def supplies(make):
    for name,w,h in (('small',.093,.074),('large',.162,.141),('shells',.081,.071),
                     ('magnum',.061,.043),('uzi',.069,.06)):
        k = make(name)
        d = w*.595
        tin = name in ('small','large')
        m = WHITE if tin else WOOD
        k.box(-w,0,-d,w,h,d,m,bevel=.007)
        k.box(-w-.003,h*.72,-d-.003,w+.003,h*.9,d+.003,GREEN if tin else OAK,bevel=.004)
        k.lying('kt_'+name,-w+.009,-d+.009,w-.009,d-.009,h+.001)
        if tin:
            k.box(-.023,h*.47,d,.023,h*.88,d+.011,RIM,bevel=.004)
            boss(k,0,h*.61,d+.011,.005,.004,BRASS)
            for s in SIDES:
                k.box(s*w-.006,h*.23,-.031,s*w+.006,h*.65,.031,IRON)
        else:
            k.picture('kt_'+name,-.57*w,.008,.57*w,h*.69,d+.001)
