"""run.py fit_v_parlour OLD NEW. One of the plain shops across from the pier."""
import math
import os
from pathlib import Path
import sys

os.environ.setdefault('NUMBA_NUM_THREADS', '5')
import numpy as np

import deep_split
import kit
import lotsof
import rooms
from fit_climb import FACE, SOLID, FITTING
from fit_d_shen import artwork
from kit import rgb
from room_kit import FRONT, GLASS, WALL, LIT, SHINY
from room_parts import dado, door_frame, door_leaf, frame, front_wall, glazed, hole, shelf
from room_paint import picture, GOLD, CREAM

NAME = 'bassi'
PINE = 'gloss', rgb(55, 104, 92), SHINY
OAK = 'oak', rgb(105, 53, 34)
BONE = 'gloss', rgb(239, 224, 191), SHINY
WINE = 'cloth', rgb(146, 39, 41)
OPAL = 'gloss', rgb(255, 207, 138), LIT
SAGE, CHERRY = (24, 78, 70), (154, 28, 35)


@picture('bassi_front', 1000, 146, back=CREAM)
def front(p):
    p.d.rectangle((4,4,995,141), outline=SAGE, width=5)
    p.words('B A S S I   I C E S', (10,16,990,130), 'plain', CHERRY)


@picture('bassi_card', 368, 474, back=SAGE)
def flavours(p):
    p.d.rectangle((5,5,362,468), outline=GOLD, width=3)
    p.words('On the house', (18,20,350,95), 'script', CREAM)
    p.words('A LITTLE CONE', (16,113,352,171), 'plain', GOLD)
    p.words('Strawberry\n& Vanilla', (20,183,348,311), 'italic', CREAM)
    p.d.line((32,334,336,334), GOLD, 2)
    p.words('In winter\nHot Chocolate', (13,349,355,451), 'roman', CREAM)


@picture('bassi_bill', 312, 474, back=CREAM)
def bill(p):
    p.d.rectangle((6,6,305,467), outline=CHERRY, width=3)
    p.words('VENEZIA', (13,16,299,80), 'roman', SAGE)
    p.d.ellipse((35,92,277,334), CHERRY)
    for i in range(9):
        x = 68+21*i
        p.d.rectangle((x,156+abs(i-4)*11,x+7,268), GOLD)
    p.d.polygon([(56,202),(156,123),(256,202),(156,152)], CREAM)
    p.words('La luna', (26,341,286,399), 'italic', CHERRY)
    p.words('ESTATE  1938', (26,410,286,453), 'plain', SAGE)


@picture('bassi_print', 576, 382)
def print_(p):
    # The tram stop outside the old shop. A hand-tinted print in a cream mount.
    d = p.d
    d.rectangle((14,14,562,326),(162,141,116))
    for x in range(19,545,76):
        d.rectangle((x,20,x+58,77),(89,78,64))
        d.line((x+29,19,x+29,77),CREAM,3)
    d.rectangle((36,84,540,281),(70,62,53))
    p.words('G E L A T I', (74,86,502,132),'roman',CREAM)
    for x in range(46,531,35):
        d.rectangle((x,137,x+25,266),(140,135,120))
        d.polygon([(x,134),(x+25,134),(x+32,171),(x-6,171)],CREAM)
    for x,y in ((129,184),(209,208),(267,189),(351,175),(457,202)):
        d.ellipse((x-19,y-8,x+20,y+36),(54,43,37))
        d.ellipse((x-13,y+2,x+14,y+32),(201,165,129))
        d.polygon([(x-37,y+48),(x,y+27),(x+33,y+46),(x+39,324),(x-42,324)],(60,52,45))
        d.polygon([(x-19,y+38),(x,y+63),(x+17,y+38),(x+25,318),(x-30,318)],(218,203,174))
    for _ in range(13000):
        x, y = p.r.randrange(15,562), p.r.randrange(15,325)
        a = p.r.randint(-26,26)
        d.point((x,y),tuple(v+a for v in p.im.getpixel((x,y))))
    p.words('Domenica, 1936', (38,330,538,375),'hand',SAGE)


def shop(k):
    s = k.site
    door = hole(-.77,0,.77,2.23)
    lights = [hole(-2.56,.51,-.91,2.65),hole(.91,.51,3.,2.65),hole(-.77,2.3,.77,2.65)]
    holes = [door]+lights
    plaster = 'stucco',rgb(251,227,187)
    front_wall(k,holes,plaster)
    with k.of(group=FRONT):
        for a,b,y,h in [(s.left,s.right,2.71,s.head),(s.left,-2.6,0,2.71),(3.04,s.right,0,2.71),
                        (-2.6,-.8,0,.51),(.8,3.04,0,.51)]:
            nx,ny = math.ceil((b-a)/.32),math.ceil((h-y)/.21)
            for i in range(nx):
                for j in range(ny):
                    k.rect(a+(b-a)*i/nx+.003,y+(h-y)*j/ny+.003,
                           a+(b-a)*(i+1)/nx-.003,y+(h-y)*(j+1)/ny-.003,.012,BONE)
        for y in (.47,2.65,3.82):
            for a,b in ([(s.left,-.8),(.8,s.right)] if y<1 else [(s.left,s.right)]):
                k.box(a,y,0,b,y+.06,.108,PINE,'b')
        k.box(-2.52,2.83,.014,2.52,3.64,.086,PINE)
        k.picture('bassi_front',-2.48,2.87,2.48,3.6,.088)
        for x in (-1.73,1.76):
            k.tube([(x,3.93,0),(x,3.93,.52),(x,3.82,.52)],.018,'gilt')
            k.lathe([(.16,3.71),(.047,3.82)],16,PINE,(x,0,.52))
            k.lamp(x,3.68,.52,(.60,.43,.25),.07,(0,-.71,-.71),.1,.7)
    door_frame(k,door,PINE,step='sandstone')
    door_leaf(k,door,PINE,glass=(.42,1.96),left=False)  # leaves the aisle to the telephone clear
    for w in lights:
        glazed(k,w,PINE,transoms=(2.27,) if w is not lights[-1] else (),clear=.92)
    h = 3.36
    k.shell(s.w,s.d,h,plaster,BONE,plaster,holes)
    for i in range(20):
        for j in range(i%2,25,2):
            x,z = -s.w/2+i*.318,-WALL-(j+1)*.32
            k.floor(x,z,x+.318,z+.32,.002,('gloss',rgb(50,54,50),SHINY))
    k.boundary([(-.70,.70)])
    k.solid(-s.w/2,-WALL-s.d,s.w/2,0,h,h+.12,True)
    k.tread((0,0,0),(0,0,-s.d-WALL),s.w/2)
    k.use('door',0,1,-.35)
    k.mark('keeper_oldwoman',-2.19,0,-2.6)
    k.marks.update(eye=(-.18,1.52,-3.36),height=h)
    for side in ('left','right','back'):
        with k.against(side):
            dado(k,s.w if side=='back' else s.d,1.42,PINE,OAK,board=.18)
    with k.against('right'):
        for x in (-2.33,0,2.33):
            k.box(x-.92,1.55,.0,x+.92,2.61,.055,OAK)
            k.box(x-.88,1.59,.055,x+.88,2.57,.076,'gilt')
            k.rect(x-.856,1.615,x+.856,2.545,.078,'chrome')
    with k.against('back'):
        frame(k,'bassi_print',1.58,2.12,1.54,1.02,OAK,border=.064)
        frame(k,'bassi_bill',-.03,2.07,.69,1.04,'gilt')
        shelf(k,-2.89,-.82,1.45,OAK,deep=.57)
        k.solid(-2.89,0,-.82,.57,1.37,1.45)
    for x in (-1.42,1.69):
        for z in (-1.36,-3.93,-6.59):
            k.tube([(x,h,z),(x,2.7,z)],.012,'gilt')
            k.lathe([(.052,2.32),(.17,2.39),(.215,2.50),(.188,2.61),(.094,2.7)],24,OPAL,(x,0,z))
            for y,r in [(2.48,.218),(2.68,.123)]:
                k.lathe([(r,y),(r,y+.022)],24,'gilt',(x,0,z))
            k.lamp(x,2.29,z,(.92,.643,.39),.15)


def booths(k):
    for j,z in enumerate((-2.,-4.48,-6.96)):
        for side in (-1,1):
            back = z+.96*side
            k.box(1.48,0,back-.076,3.16,1.23,back+.076,OAK,bevel=.028)
            k.solid(1.48,back-.076,3.16,back+.076,0,1.23)
            p = z+.696*side
            k.box(1.5,0,p-.22,3.14,.39,p+.22,PINE)
            k.box(1.48,.38,p-.23,3.16,.47,p+.23,WINE,bevel=.038)
            k.solid(1.48,p-.23,3.16,p+.23,0,.47)
            for x in (1.72,2.12,2.52,2.92):
                k.box(x-.195,.48,back-.09,x+.195,1.17,back+.09,WINE,bevel=.035)
            k.seat('table',2.39,p,180 if side>0 else 0,'ActSitTalk',.01,j,
                   (1.23,p),cup=(2.42,.761,z+.23*side))
        k.lathe([(.31,0),(.31,.045),(.086,.12),(.062,.69),(.28,.71)],16,'chrome',(2.34,0,z))
        k.box(1.78,.71,z-.36,3.11,.76,z+.36,BONE,bevel=.017)
        k.solid(1.78,z-.36,3.11,z+.36,.71,.76)
        k.solid(2.25,z-.09,2.43,z+.09,0,.71)
        with k.at(2.95,.76,z):
            k.lathe([(.06,0),(.073,.065),(.036,.14)],12,'gilt')
            for i in range(5):
                with k.at(turn=i*72):
                    k.tube([(0,.12,0),(.062,.26,0)],.004,PINE)
                    for a in range(4):
                        with k.at(.062,.26,0,turn=a*90,roll=26):
                            k.lathe([(.01,0),(.035,.045),(.026,.055)],7,WINE if j!=1 else BONE)
    # Two chairs looking down the aisle, their getting-up space always free.
    for i,z in enumerate((-5.89,-7.13)):
        k.box(-2.8,0,z-.31,-2.24,.39,z+.31,OAK)
        k.box(-2.82,.38,z-.32,-2.22,.47,z+.32,WINE,bevel=.035)
        k.box(-2.83,.45,z-.32,-2.72,1.16,z+.32,OAK,bevel=.028)
        k.solid(-2.82,z-.32,-2.22,z+.32,0,.47)
        k.solid(-2.83,z-.32,-2.72,z+.32,.47,1.16)
        k.use('ice_sit'+str(i),-2.22,.47,z,1.24)
    k.box(-2.97,0,-6.78,-2.04,.73,-6.24,PINE)
    k.box(-3,.73,-6.8,-2,.77,-6.22,BONE,bevel=.012)
    k.solid(-3,-6.8,-2,-6.22,0,.77)


def counter(k):
    k.box(-1.91,0,-4.76,-1.21,.48,-1.07,PINE)
    k.box(-1.9,.48,-4.76,-1.85,.94,-1.07,OAK)
    k.box(-1.97,.94,-4.82,-1.18,1.,-1.01,BONE,bevel=.019)
    k.solid(-1.97,-4.82,-1.18,-1.01,0,1.)
    for z in np.linspace(-4.73,-1.10,5):
        k.box(-1.9,.46,z-.025,-1.215,.95,z+.025,'gilt')
    with k.at(-1.22,0,-2.915,turn=90):
        with k.of(group=GLASS):
            k.rect(-1.83,.48,1.83,.94,0,'glass')
        k.box(-1.84,.465,-.016,1.84,.5,.02,'gilt')
    for i in range(8):
        z = -1.33-i*.452
        k.lathe([(.125,.48),(.185,.62),(.185,.655)],16,'chrome',(-1.52,0,z))
        ice = ('stucco',rgb(*[(255,217,140),(241,151,149),(248,236,201),(165,199,139)][i%4]))
        for j in range(3):
            k.lathe([(.104,.63),(.092,.708),(.031,.749)],12,ice,(-1.57+.087*(j%2),0,z+.085*(j-1)))
    for i,z in enumerate((-1.32,-1.62,-1.92)):
        x = -1.59
        k.lathe([(.088,1),(.112,1.05),(.112,1.38),(.082,1.44)],16,('gloss',rgb(184,209,192),SHINY),(x,0,z))
        k.lathe([(.115,1.394),(.101,1.439),(.027,1.45),(.036,1.504)],16,'chrome',(x,0,z))
        for j in range(8):
            a = j*math.pi/4
            k.tube([(x+.114*math.cos(a),1.06,z+.114*math.sin(a)),(x+.114*math.cos(a),1.36,z+.114*math.sin(a))],.004,BONE)
    k.solid(-1.71,-2.04,-1.47,-1.2,1,1.50)
    with k.at(-1.61,1,-4.43,turn=90):
        k.box(-.24,0,-.03,.24,.62,0,OAK)
        k.picture('bassi_card',-.225,.017,.225,.60,.002)
        k.solid(-.24,-.03,.24,0,0,.62)
    k.put('ck_till',-1.69,1.,-3.96,turn=90)
    k.put('ck_bell',-1.33,1.,-3.68)
    k.use('ice_order',-1.18,1,-3.79,.87)
    k.mark('bassi_phone',-2.35,0,-1.36,-90)
    with k.at(-2.94,.94,-1.36,turn=90):
        black = 'gloss',rgb(29,26,24),SHINY
        k.box(-.117,0,-.092,.117,.088,.106,BONE,bevel=.018)
        k.solid(-.117,-.092,.117,.106,0,.155)
        with k.at(0,.094,.039,tilt=24):
            k.lathe([(.063,0),(.06,.014)],24,black)
            k.lathe([(.027,.013),(.025,.016)],16,BONE)
            for i in range(10):
                a = .4+i*.526
                k.lathe([(.009,.014),(.009,.016)],10,BONE,(.046*math.cos(a),0,.046*math.sin(a)))
        k.tube([(-.102,.132,-.048),(-.071,.154,-.048),(.071,.154,-.048),(.102,.132,-.048)],.018,BONE,12)
        for x in (-.097,.097):
            k.lathe([(.032,.088),(.035,.096),(.026,.133),(.013,.149)],14,BONE,(x,0,-.048))
        k.tube([(-.119,.121,-.048)]+[(-.154+.009*math.cos(i),.026+.09*(1-i/66)**2,
                -.05+i*.002+.009*math.sin(i)) for i in range(67)]+[(-.1,.027,.086)],.003,black)
    k.use('ice_stage',-1.18,1,-2.6,1.01)
    k.seat('serve',-2.19,-2.60,90,'ActTalk')
    with k.against('left'):
        k.box(-3.6,0,0,2.1,.94,.45,PINE)
        k.solid(-3.6,0,2.1,.45,0,.94)
        for y in (1.62,2.07):
            shelf(k,.33,1.95,y,OAK,deep=.22)
            for i in range(9):
                k.lathe([(.061,0),(.061,.01),(.015,.023),(.013,.12),(.077,.183),(.086,.232),(.073,.23),(.018,.139)],
                        12,('gloss',rgb(184,212,205),SHINY),(.46+i*.17,y,.103))
    with k.at(-2.91,.94,-3.79,turn=90):
        k.lathe([(.225,0),(.246,.11),(.21,.19),(.21,.64),(.23,.68),(.16,.78),(.03,.83)],24,'chrome')
        for y in (.19,.65,.8):
            k.lathe([(.227,y),(.227,y+.018)],24,'gilt')
        for x in (-.13,.13):
            k.tube([(x,.38,.13),(x,.38,.30),(x,.28,.30)],.026,'chrome')
            k.tube([(x,.36,.245),(x,.48,.245)],.012,'gilt')
            k.lathe([(.018,.46),(.032,.58),(.024,.611)],12,OAK,(x,0,.245))
        k.solid(-.23,-.21,.23,.306,0,.83)

WORDS = """bassi|Bassi Ices|바시 아이스크림
do_ice_sit0|Sit in the booth|안쪽 자리에 앉기
do_ice_sit1|Sit by the shelf|선반 옆에 앉기
do_ice_order|Order a little cone, on the house|작은 콘 주문하기 (서비스)
ice_winter|Hot chocolate, on the house|따뜻한 코코아 (서비스)
ice_full|Still some left.|아직 조금 남았다.
ice_taste|Taste|맛보기
ice_sip|Drink|마시기
do_ice_stage|Try the strings|줄을 당겨 보기
"""


def house(town):
    q, = [q for q in town.lots() if q.names == ['shop_wood'] and q.kind == 'shop'
          and math.dist(q.a+q.d*q.wide/2,(314.5054,87.3491)) < .025]
    cost,s,_,floor = rooms.site(town,q,dict(size=(6.36,8,3.36)))
    assert cost < .2 and (s.w,s.d)==(6.36,8) and s.step<.05 and s.head>4
    m = q.wide/2
    s.door,s.left,s.right = 0.,-m*1024/434,m*1024/434
    f = rooms.Frame(q,m,floor)
    for x,z in [(0,1),(0,-1),(-.85,-2.60),(-.85,-3.79),(-2.35,-1.36),(-1.92,-5.89),(-1.92,-7.13)]:
        a,b,c = f(x,0,z)
        print(x,z,'city',a/1024,c/1024,'tp',round(a-180*1024),round(2560-b),round(c+488*1024),253)
    return q,s,f


def arcade_window(town,f):
    # The shop faces the blank rear of the penny arcade. A high fixed light
    # in the middle aisle keeps the glass wall solid but lets the glow through.
    from pack import THING, MESH, VERTEX
    row, = town.things('arcade_a')
    index = town.get(b'THNG',THING)[row[0]]['mesh']
    mesh = town.get(b'MESH',MESH).copy()
    r = mesh[index]
    v,ix = town.get(b'VERT',VERTEX),town.get(b'INDX','<u4')
    scale,base = float(r['scale']),int(r['base'])
    nv,ni = 0,len(ix)
    groups = {}
    new,indices = [],[]
    for j,(a,b) in enumerate(zip(r['first'].copy(),r['count'].copy())):
        if (a,b) not in groups:
            t = ix[a:a+b]
            used,back = np.unique(t,return_inverse=True)
            vert = v[base+used.astype(int)]
            p = vert['p'].astype(float)*scale/434
            tri = back.reshape(-1,3)
            lo,hi = p[tri].min(1),p[tri].max(1)
            cut = (hi[:,2]<-12.35)&(hi[:,0]>-1.55)&(lo[:,0]<1.55)&(hi[:,1]>1.1)&(lo[:,1]<3.62)
            assert cut.any(), 'rear wall changed'
            k = kit.Kit()
            # Clip the existing brick, neon and lining, retaining their baked colours.
            for face in tri[cut]:
                q = vert[face]
                poly = list(np.column_stack((p[face],q['n']/127,q['ao']/255,q['uv']/65535*16-8)))
                for axis,bound,sign in [(0,-1.55,1),(0,1.55,-1),(1,1.1,1),(1,3.62,-1)]:
                    keep,rest = [],[]
                    for u,w in zip(poly,poly[1:]+poly[:1]):
                        h,l = (u[axis]-bound)*sign,(w[axis]-bound)*sign
                        (keep if h<0 else rest).append(u)
                        if (h<0)!=(l<0):
                            point = u+(w-u)*(h/(h-l))
                            keep.append(point)
                            rest.append(point)
                    if len(keep)>=3:
                        z = np.array(keep)
                        k._put(z[:,:3],z[:,3:6],int(q[0]['m']),z[:,6],z[:,7:],
                               [(0,i-1,i) for i in range(2,len(z))])
                    poly = rest
            wood = 'paint',rgb(40,75,67)
            for x in (-1.56,1.46):
                k.box(x,1.09,-13.04,x+.10,3.64,-12.36,wood)
            for y in (1.09,3.53):
                k.box(-1.56,y,-13.04,1.56,y+.11,-12.36,wood)
            for x in (-.95,.95):
                k.box(x-.027,1.2,-12.85,x+.027,3.53,-12.71,'chrome')
            k.box(-1.46,3.19,-12.85,1.46,3.24,-12.71,'chrome')
            # Glazing bars and two catches. The collision is the original full pane.
            for x in (-.9,.9):
                k.box(x-.07,1.22,-12.82,x+.07,1.26,-12.64,'gilt')
            for x in (-1.46,1.46):
                k.rect(x,1.2,-x,3.53,-12.78,'carglass',uv=[(2.,1.)]*4)
            r['flags'] |= 8
            fresh,t1,_ = k.finish(scale)
            used,t0 = np.unique(tri[~cut],return_inverse=True)
            joined = np.concatenate([vert[used],fresh])
            t = np.concatenate([t0.ravel(),t1+len(used)]).astype('<u4')
            new.append(joined)
            indices.append(t+nv)
            groups[a,b] = ni,len(t)
            if j==0:
                yaw = math.radians(row[3])
                c,s = math.cos(yaw),math.sin(yaw)
                o = np.array([row[1][0]*1024,row[2],row[1][1]*1024])
                basis = np.array([[c,0,s],[0,1,0],[s,0,-c]])
                lamps = [f(-1.69,2.48,-1.36),f(1.69,2.48,-1.36)]
                glass = joined['m'][t.reshape(-1,3)[:,0]]==kit.mat('carglass')
                corners = (joined['p'].astype(float)*scale/434)[t.reshape(-1,3)[~glass]]
                aa,bb,cc = corners.transpose(1,0,2)
                good = 0
                for dv in np.arange(-1.9,2,.2):
                    start = np.array([337.6*1024,2.76*434,(87.5+dv)*1024])
                    for lamp in lamps:
                        eye = (start-o)@basis/434
                        d = (lamp-start)@basis/434
                        side = np.cross(d,cc-aa)
                        den = np.einsum('ij,ij->i',bb-aa,side)
                        inv = np.divide(1,den,out=np.zeros_like(den),where=abs(den)>1e-9)
                        ray = np.cross(eye-aa,bb-aa)
                        u = np.einsum('ij,ij->i',eye-aa,side)*inv
                        w = (ray@d)*inv
                        t2 = np.einsum('ij,ij->i',cc-aa,ray)*inv
                        good += not np.any((u>=0)&(w>=0)&(u+w<=1)&(t2>0)&(t2<1))
                print('clear lamp rays through the arcade from pier foot',good,'of 40')
                assert good>0
            nv += len(joined)
            ni += len(t)
        r['first'][j],r['count'][j] = groups[a,b]
    r['base'] = len(v)
    town.put(b'MESH',mesh)
    town.put(b'VERT',np.concatenate([v,*new]))
    town.put(b'INDX',np.concatenate([ix,*indices]))


def carve(town,q,s,f,k):
    # The liner owns the tails of PRSM and PLAT. Keep them where they are.
    # Use the room cutter, but store its additions as CLMB with their actual STEP tops.
    old = {key:town.sec[key] for key in (b'PLAT',b'RING',b'PRSM')}
    count = len(town.get(b'PRSM',lotsof.PRISM))
    n,plates,dug = rooms.carve(town,[(q,s,f,k)])
    assert plates==1 and not k.grips
    a = town.get(b'PRSM',lotsof.PRISM)
    start = count-int(town.get(b'SHIP','<u4')[1])
    ring = town.get(b'RING','<f4').reshape(-1,2)
    solids,faces = [],[]
    def top(p,y):
        for i in range(2,len(p)):
            tri = np.zeros((),FACE)
            tri['layer'] = FITTING
            tri['p'][:,0::2] = p[[0,i-1,i]]
            tri['p'][:,1] = y
            faces.append(tri)
    for r in a[start:start+n]:
        b = np.zeros((),SOLID)
        p = ring[r['first']:r['first']+r['count']]
        b['p'][:len(p)] = p
        b['n'],b['layer'],b['low'],b['high'] = len(p),FITTING,r['low'],r['high']
        solids.append(b)
        if r['high'] < f.y+2*434:
            top(p,r['high'])
    a0,a1,w,_,_ = k.floors[0]
    top(np.array([f(x,0,z)[[0,2]] for x,z in [(-w,a0[2]),(w,a0[2]),(w,a1[2]),(-w,a1[2])]]),f.y)
    town.sec.update(old)
    base = town.get(b'PRSM',lotsof.PRISM).copy()
    base[q.prism]['low'] = a[q.prism]['low']
    town.put(b'PRSM',base)
    town.put(b'CLMB',np.concatenate([town.get(b'CLMB',SOLID),np.array(solids,SOLID)]))
    town.put(b'STEP',np.concatenate([town.get(b'STEP',FACE),np.array(faces,FACE)]))
    print('added',n,'solids',len(faces),'tops, lowered',dug,'ground samples',flush=True)


def append(head,sec,k,s,room_name=NAME,words=WORDS,kind='cafe'):  # JOY chamber
    def table(key,dtype):
        return np.frombuffer(sec[key][1],dtype)
    types = dict(DRAW=rooms.DRAW,MODL=rooms.MODEL,COPY=rooms.COPY,PLAN=rooms.PLAN,LAMP=rooms.LAMP,WIND=rooms.WINDOW,
                 SEAT=rooms.SEAT,LEAF=rooms.LEAF,USES=rooms.USE,HOUR=rooms.HOURS,CUPS=rooms.CUP)
    plan = table('PLAN',rooms.PLAN)
    assert len(plan) == head[3] < rooms.most_rooms()
    out = {n:[] for n in (*types,'VERT','INDX','LGHT','CUBE')}
    models = {q['name'].decode():i for i,q in enumerate(table('MODL',rooms.MODEL)) if not q['near']&2}
    out.update(nv=len(sec['VERT'][1])//24,ni=len(sec['INDX'][1])//4,sheets=artwork(k,{},head,sec),
               tiles={},models=models,AIR0=bytearray(),NAVG=bytearray())
    things = {}
    for name in sorted({q[0] for q in k.copies}):
        assert name in models, name
        thing = rooms.RoomKit(None)
        rooms.room_things.THINGS[name][0](thing)
        things[name] = [(t,p,n,tri,uv,ao) for t,p,n,ao,uv,tri in thing.pieces()]
    rooms.SIDE = head[0]
    rooms.front_shade(k)
    baked = rooms.bake(room_name,k,s,things,False,say=lambda x: print(x,flush=True))
    rooms.pack(room_name,dict(kind=kind,hours=[(4,28)]*7),k,s,baked,things,out)
    row = out['PLAN'][0]
    row['light'] = int((plan['pad']==0).sum())
    for field,key in [('lamps','LAMP'),('windows','WIND'),('seats','SEAT'),('leaves','LEAF'),('uses','USES'),('copies','COPY')]:
        row[field][0] = len(table(key,types[key]))
    row['air'],row['nav'] = len(sec['AIR0'][1])//48,len(sec['NAVG'][1])
    for q in out['DRAW']+out['COPY']:
        q['room'] = len(plan)
    for key in (*types,'VERT','INDX','LGHT','CUBE','AIR0','NAVG'):
        stride,raw = sec[key]
        rows = out[key]
        if key in types:
            data = np.array(rows,types[key]).tobytes()
        elif key in ('VERT','INDX'):
            data = np.concatenate(rows).tobytes()
        elif key in ('LGHT','CUBE'):
            data = b''.join(rows)
            assert len(data)*int(row['light']) == len(raw)
        else:
            data = bytes(rows)
        sec[key] = stride,raw+data
    head[3] += 1
    sec['WORD'] = 1,sec['WORD'][1].rstrip(b'\0')+b'\n'+words.encode()+b'\0'
    print('rooms',len(plan),'->',head[3], 'air',row['dims'],'seats',len(k.seats),'solids',len(k.solids))


def main(old,new):
    src,dst = Path(old),Path(new)
    assert src.resolve()!=dst.resolve()
    dst.mkdir(exist_ok=True,parents=True)
    kit.CACHE = dst.parent/'cache_bassi'
    town = lotsof.Town(src/'city.trc')
    head,sec = deep_split.read(src/'rooms.trr')
    houses = town.get(b'ROOM',rooms.ROW)
    assert NAME.encode() not in houses['name']
    q,s,f = house(town)
    k = rooms.RoomKit(s)
    shop(k)
    booths(k)
    counter(k)
    carve(town,q,s,f,k)
    arcade_window(town,f)
    row = np.array([(NAME.encode(),f(0,0,0),q.d,s.w,s.d,k.marks['height'],q.front,q.cell,len(q.names),
                     q.place,0.,rooms.KINDS.index('cafe'),0,0,-1)],rooms.ROW)
    town.put(b'ROOM',np.concatenate([houses,row]))
    append(head,sec,k,s)
    for file in ('city.trc','rooms.trr'):
        tmp = dst/(file+f'.{os.getpid()}.tmp')
        if file=='city.trc':
            town.write(tmp)
        else:
            deep_split.write(tmp,head,sec)
        os.replace(tmp,dst/file)


if __name__=='__main__':
    main(*sys.argv[1:])
