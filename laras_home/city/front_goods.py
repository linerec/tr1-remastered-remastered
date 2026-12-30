"""What goes out in the morning and comes back in at night. Metres, front at +z."""
import math
import numpy as np
from kit import Kit, rgb

NAMES = 'TEA ROCK CHIPS ICES CARDS COCOA FUDGE SHELLS SLIDE HORSES WHEEL TOKENS LUCK'.split()
BITS = 'rod boot bass chips gull hat table cart paint brush bouquet lead dog coin bulb cards'.split()
def ink(r,g,b):
    return 'gloss',rgb(r,g,b)

navy,red,cream,teal,gold,black = ink(21,52,73),ink(192,55,40),ink(255,240,204),ink(22,127,124),ink(246,178,50),ink(48,40,38)


def wares(k,name):
    n = NAMES.index(name)
    trim = [teal,red,navy,teal,navy,red][n%6]
    k.box(-.73,.08,.36,.73,.87,.76,trim,bevel=.035)
    k.box(-.78,.87,.3,.78,.935,.8,cream,bevel=.018)
    k.box(-.75,.17,.755,.75,.23,.77,gold)
    k.box(-.69,.36,.754,.69,.735,.785,navy,bevel=.02)
    if not k.fine:
        return
    import market as mkt
    import market_paint as mpaint
    oak = ('oak', rgb(176, 134, 88))
    k.letters(name,0,.44,.787,.205,cream,wide=1.18,lift=.008,deep=.014)
    for s in (-1,1):
        k.box(s*.691-.02,.11,.766,s*.691+.02,.856,.795,cream)
        k.lathe([(.035,0),(.055,.04),(.03,.07)],8,gold,(s*.692,.935,.714))

    def tray(cx, w, d, photo, ox=0., oy=0., tilt=14., bulge=.018, relief=.016, rim=oak, cz=.56):
        with k.at(cx, .945, cz, tilt=tilt):
            k.boxes([(-w/2, 0, d/2-.014, w/2, .052, d/2), (-w/2, 0, -d/2, w/2, .058, -d/2+.014),
                     (-w/2, 0, -d/2, -w/2+.014, .054, d/2), (w/2-.014, 0, -d/2, w/2, .054, d/2)], rim, 'd')
            mpaint.relief_bed(k, -w/2+.015, -d/2+.015, w/2-.015, d/2-.015, .044, photo, ox=ox, oy=oy, bulge=bulge, relief=relief, nx=6, nz=4, ao=.98)

    def till(cx, cz=.44):
        with k.at(cx, .935, cz):
            k.box(-.16, 0, -.12, .16, .068, .12, ink(172, 166, 150), 'd')
            k.box(-.145, .068, -.11, .145, .20, .085, ink(188, 182, 166), 'd')
            tm, (u0, v0, u1, v1) = mpaint.single_uv('till_1990s')
            k.quads([[(-.135, .068, .088), (.135, .068, .088), (.135, .20, .088), (-.135, .20, .088)]], tm,
                    uv=[[(u0, v0), (u1, v0), (u1, v1), (u0, v1)]], ao=.92)

    if n in (0, 5):  # TEA, COCOA
        k.lathe([(.13,0),(.13,.27),(.145,.28),(.082,.33),(.038,.345),(.028,.39)],10,teal,(-.48,.935,.52))
        k.tube([(-.48,1.06,.53),(-.48,1.06,.71),(-.48,1.01,.71)],.016,gold)
        tray(.04, .60, .38, 'buns_cakes', ox=.05 if n == 0 else .55, oy=.15, tilt=12.)
        for i in range(3):
            x = .44 + i*.10
            k.lathe([(.042,0),(.048,.092),(.040,.096),(.036,.08)],8,cream,(x,.935,.58))
        mkt.card(k, .04, .96, .78, 3 if n == 0 else 1)
    elif n == 4:  # CARDS (s12_beach_kiosk_cards): stepped 2-tier wooden postcard & greeting-card rack + sunglasses tray + till.
        k.boxes([(-.64, .935, .32, -.61, 1.38, .48), (.20, .935, .32, .23, 1.38, .48),
                 (-.64, 1.355, .32, .23, 1.385, .49), (-.64, .935, .32, .23, .97, .48)], oak, 'd')
        with k.at(-.205, 1.16, .43, tilt=64.):
            mpaint.relief_bed(k, -.40, -.18, .40, .18, .012, 'birthday_cards', ox=.05, oy=.02, bulge=.008, relief=.008, nx=6, nz=4, ao=.98)
        k.box(-.61, 1.15, .41, .20, 1.175, .49, oak, 'd')
        k.box(-.61, .97, .44, .20, .995, .51, oak, 'd')
        tray(-.205, .82, .26, 'birthday_cards', ox=.10, oy=.72, tilt=18., bulge=.012, relief=.010, cz=.63)
        tray(.46, .40, .30, 'sunglasses', ox=.15, oy=.15, tilt=16., bulge=.014, relief=.012, cz=.62)
        till(.46, .39)
        mkt.card(k, -.52, .96, .78, 6)
    elif n in (1, 6):  # ROCK, FUDGE
        tray(-.32, .62, .38, 'sweets_loose', ox=.05 if n == 1 else .58, oy=.10, tilt=14.)
        tray(.32, .56, .38, 'nuts_dried_fruit' if n == 6 else 'sweets_loose', ox=.15 if n == 6 else .72, oy=.65, tilt=14.)
        mpaint.sweet_jar(k, -.60, .935, .44, rgb(138, 52, 46), gold, scale=.88)
        mpaint.sweet_jar(k, .60, .935, .44, rgb(162, 118, 48), trim, scale=.88)
        mkt.card(k, -.32, .96, .78, 4)
    elif n == 7:  # SHELLS
        tray(-.34, .62, .38, 'cockles', ox=.10, oy=.20, tilt=14., rim='steel')
        tray(.34, .62, .38, 'prawns', ox=.20, oy=.20, tilt=14., rim='steel')
        for lx in (-.54, -.14, .18, .50):
            k.lathe([(.024, 0), (.028, .016), (.012, .026)], 6, ('gloss', rgb(235, 206, 48)), (lx, .985, .64))
        mkt.card(k, 0., .96, .78, 7)
    elif n in (2, 3):  # CHIPS, ICES
        tray(-.28, .64, .38, 'buns_cakes' if n == 2 else 'sweets_loose', ox=.35, oy=.35, tilt=12., rim='steel')
        for j in range(3):
            x = .22 + j*.15
            k.lathe([(.044,0),(.048,.13),(.032,.17),(.016,.19)],8,[gold, cream, red][j],(x,.935,.52))
        till(.48, .42)
        mkt.card(k, -.28, .96, .78, 2)
    else:  # SLIDE(8), HORSES(9), WHEEL(10), TOKENS(11), LUCK(12)
        pairs = {
            8:  ('toys_plastic', .05, 'sweets_loose', .35),
            9:  ('toys_plastic', .62, 'sunglasses', .52),
            10: ('jewellery_trays', .10, 'toys_plastic', .35),
            11: ('jewellery_trays', .65, 'batteries_torches', .20),
            12: ('birthday_cards', .55, 'sunglasses', .05),
        }[n]
        tray(-.34, .62, .38, pairs[0], ox=pairs[1], oy=.15, tilt=15.)
        tray(.34, .58, .38, pairs[2], ox=pairs[3], oy=.25, tilt=15.)
        if n in (11, 12):
            till(.48, .39)
        mkt.card(k, -.34, .96, .78, (3, 6, 7)[n % 3])


def piece(k,name):
    n = 10 if k.fine else 5
    def ball(x,y,z,r,h,d,m):
        with k.at(x,y,z,scale=(r,h,d)):
            k.lathe([(.05,-1),(.85,-.56),(1,0),(.85,.56),(.05,1)],n,m)
    if name in NAMES:
        wares(k,name)
    elif name=='rod':
        for i,r in enumerate((.015,.012,.008)):
            k.tube([(0,0,i*.86),(0,0,(i+1)*.86)],r,navy,5)
        k.tube([(0,0,-.31),(0,0,.18)],.022,black,6)
        ball(0,-.05,0,.05,.058,.04,gold)
        for d in (.4,1.3,2.39):
            k.tube([(0,0,d),(0,0,d+.045)],.017,red,5)
    elif name=='boot':
        k.lathe([(.071,0),(.063,.116),(.093,.24),(.087,.253),(.075,.2)],n,teal)
        ball(0,.042,.07,.076,.056,.146,teal)
        k.box(-.071,-.01,-.062,.071,.014,.19,black,bevel=.01)
    elif name=='bass':
        ball(0,0,0,.047,.208,.079,ink(118,161,158))
        ball(.024,.123,.035,.013,.013,.013,black)
        for s in (-1,1):
            k.tube([(0,-.15,0),(0,-.25,.057*s)],.03,navy,4)
    elif name=='chips':
        k.lathe([(.026,-.1),(.092,.085),(.09,.102)],7,cream)
        for i in range(8):
            x,z=math.sin(i)*.056,math.cos(i)*.05
            k.box(x-.011,.085,z-.01,x+.011,.131+.024*math.sin(i*4),z+.012,gold)
    elif name=='gull':
        ball(0,0,0,.094,.101,.245,cream)
        ball(0,.078,.19,.068,.074,.082,cream)
        k.tube([(0,.066,.24),(0,.055,.345)],.02,gold,4)
        for s in (-1,1):
            ball(s*.055,.095,.215,.01,.01,.01,black)
            k.tube([(0,.046,0),(.31*s,.17,.04),(.56*s,.068,0)],.052,ink(177,191,197),4)
            k.tube([(.54*s,.068,0),(.717*s,-.024,-.12)],.033,navy,4)
    elif name=='hat':
        k.lathe([(.22,0),(.219,.021),(.108,.03),(.099,.117),(.065,.127)],n,cream)
        k.lathe([(.112,.029),(.109,.063)],n,red)
    elif name=='table':
        k.lathe([(.26,0),(.28,.04),(.071,.12),(.057,.64),(.41,.69),(.4,.73)],n,navy)
        for z in (-.71,.71):
            k.lathe([(.2,0),(.086,.045),(.05,.37),(.224,.405),(.224,.46)],n,teal,(0,0,z))
        if k.fine:
            for i in range(8):
                for j in range(8):
                    x,z = (i-3.5)*.067,(j-3.5)*.067
                    k.box(x-.034,.73,z-.034,x+.034,.741,z+.034,cream if (i+j)%2 else black)
                    if (i+j)%2==0 and (j<2 or j>5):
                        k.lathe([(.026,0),(.028,.014)],8,red if j<2 else gold,(x,.741,z))
    elif name=='cart':
        k.box(-.35,.205,.48,.35,.27,1.34,teal,bevel=.018)
        for s in (-1,1):
            k.tube([(.28*s,.24,.54),(.28*s,.942,.54),(0,.942,.54)],.021,navy)
            for z in (.66,1.21):
                with k.at(.316*s,.121,z,roll=90):
                    k.lathe([(.12,-.027),(.12,.027)],n,black)
        for j in range(2):
            h=.27+.27*j
            k.box(-.25,h,.65,.25,h+.26,1.23,cream,bevel=.02)
            k.box(-.07,h-.001,.645,.07,h+.263,1.24,red)
    elif name=='paint':
        k.lathe([(.13,0),(.134,.22),(.14,.23)],n,teal)
        k.lathe([(.133,.23),(.133,.238)],n,cream)
    elif name=='brush':
        k.tube([(0,0,-.07),(0,0,.09)],.016,red)
        k.box(-.044,-.015,.06,.044,.015,.146,cream)
    elif name=='bouquet':
        for i in range(6):
            x,z=.107*math.sin(i),.11*math.cos(i)
            k.tube([(0,-.11,0),(x,.17,z)],.009,teal)
            ball(x,.18,z,.067,.07,.067,red if i%2 else cream)
    elif name=='lead':
        k.tube([(0,0,0),(.03,-.35,.18),(.16,-.51,.49),(.43,-.52,.72)],.01,red)
    elif name=='dog':
        brown=ink(161,87,36)
        ball(0,.288,0,.115,.139,.256,brown)
        ball(0,.412,.213,.124,.128,.128,cream)
        ball(0,.402,.327,.065,.054,.065,black)
        for s in (-1,1):
            ball(.107*s,.435,.19,.05,.12,.058,brown)
            for z in (-.134,.147):
                k.tube([(.064*s,.244,z),(.077*s,.034,z)],.037,cream)
        k.tube([(0,.31,-.19),(0,.464,-.36)],.026,brown)
    elif name=='coin':
        k.lathe([(.014,0),(.014,.004)],7,gold)
    elif name=='bulb':
        ball(0,0,0,.05,.06,.05,'lamp')
    elif name=='cards':
        for i in (-1,0,1):
            with k.at(0,i*.003,0,22*i):
                k.box(-.043,0,0,.043,.003,.159,cream)
                k.box(-.037,.003,.007,.037,.004,.152,ink(75,49,108))
                k.lathe([(.017,0),(.017,.004)],8,gold,(0,.004,.117))


def fit(head,sec):
    from pack import CHNK, MESH, VERTEX
    from bodies import BODY
    names = NAMES+BITS
    last = head[4]
    ch = np.frombuffer(sec[b'CHNK'],CHNK).copy()
    ch['mesh'] += len(names)
    mesh = np.frombuffer(sec[b'MESH'],MESH)
    assert last+len(names)<65535
    vs = [np.frombuffer(sec[b'VERT'],VERTEX)]
    ts = [np.frombuffer(sec[b'INDX'],'<u4')]
    nv,ni = len(vs[0]),len(ts[0])
    more = np.zeros(len(names),MESH)
    for row,name in zip(more,names):
        row['base'] = base = nv
        models = [Kit(True),Kit(False)]
        for k in models:
            piece(k,name)
        p = np.concatenate([m.arrays()[0] for m in models])
        scale = max(1/16,np.abs(p).max()/32000)
        row['scale'],row['c'],row['r'] = scale,(p.max(0)+p.min(0))/2,np.linalg.norm(np.ptp(p,axis=0))/2
        row['near'] = (6900,24000,0)
        for i,m in enumerate(models):
            v,ix,_ = m.finish(scale)
            vs.append(v)
            ts.append((ix+(nv-base)).astype('<u4'))
            row['first'][i],row['count'][i] = ni,len(ix)
            nv,ni = nv+len(v),ni+len(ix)
        row['first'][2],row['count'][2] = row['first'][1],row['count'][1]
    sec[b'VERT'],sec[b'INDX'] = np.concatenate(vs).tobytes(),np.concatenate(ts).tobytes()
    sec[b'MESH'] = np.concatenate([mesh[:last],more,mesh[last:]]).tobytes()
    sec[b'PNAM'] += b''.join(('front_'+name+'\0').encode() for name in names)
    sec[b'BODY'] += np.zeros(len(names),BODY).tobytes()
    sec[b'CHNK'] = ch.tobytes()
    sec[b'LFMS'] = np.arange(last-head[3],last-head[3]+len(names),dtype='<u4').tobytes()
    head[4] += len(names)
