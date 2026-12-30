"""Fog signals on the closed branch. All centres in PLAN coordinates, even in a turned kit."""
import numpy as np
from room_kit import RoomKit, coat, ALWAYS, LIT, SHINY
from room_paint import picture, CREAM, INK

# Number, x, floor, z, facing. The open galleries have a short iron mounting
# wall of their own. On an entry trigger stock the approach as well.
SITES = {
    'walk': [(1,-29.66,0,-10.89,0)],
    'halt': [(2,5.64,0,-13.32,0),(3,-3.38,0,-13.32,0),(4,3.06,4.35,-6.55,180),
             (5,21.76,0,-13.16,0)],
    'cable': [(6,-8.03,0,-29.74,0)],
    'shed': [(7,-23.08,5,-9.6,180),(8,-14.74,0,-23.64,180),(9,12.77,0,-23.64,180),
             (10,15.18,5,-9.51,180),(11,15.75,5,-39.11,0),(12,18.36,6,-30.93,90),
             (13,12.62,0,-9.77,180),(14,-23.34,9.5,-9.62,180)],
    'pits': [(15,-17.98,8,-8.72,180),(16,-17.93,7.35,-36.07,0),
             (17,-24.09,8,-17.59,0),(18,6.91,0,-17,180)],
    'storm': [(19,-23.51,4,-9.26,180),(20,16.48,5.4,-19.59,-90),
              (21,-2.14,-8,-21.24,0),(22,23.73,14,-30.96,0)],
    'drain': [(23,20.7,4,-51.82,-90),(24,14.02,4,-51.98,0)],
    'wait': [(25,25.65,0,-14.45,0),(26,3.55,0,-7.23,180)],
    'throat': [(27,-20.6,0,-16.54,0)],
    'bath': [(28,-18.86,3.2,-28.91,0),(29,-15.93,3.2,-16.23,0),(30,4.94,2.3,-25.47,0),
             (31,15.68,3.2,-29.29,0),(32,-9.31,7.68,-34.93,0),(33,4.89,0,-10.11,0),
             (34,4.97,2.3,-14.9,0),(35,-13.52,3.2,-9.51,180),(36,10.54,3.2,-9.51,180)],
    'hypo': [(37,-19.74,0,-12.81,0),(38,-6.68,0,-16.03,0),(39,12.98,0,-40.93,0),
             (40,7.01,0,-32.67,180)],
    'shaft': [(41,1.14,-6,-25.93,180),(42,-10.23,-1.05,-12.18,90),
              (43,1.24,7.2,-3.44,180),(44,10.34,15.45,-14.74,-90),
              (45,1.14,29.64,-12.55,-90),(46,14.74,-6,-14.85,-90),
              (47,9.65,6.1,-19.96,-60)],
    'river': [(48,-21.35,0,-9.91,0),(49,-14.67,0,-9.91,0),(50,18.46,0,-9.91,0),
              (51,-6.45,0,-9.91,0),(52,23.03,0,-5.08,-90),(53,-15.14,0,-.77,180)],
    'lock': [(54,19.72,10,-27.22,0),(55,20.61,10,-10.94,-90),(56,-15.08,5,-11.37,0)],
    'shelter': [(57,-14.55,0,-17.78,0),(58,17.24,0,-15.1,-90),(59,18.11,0,-6.42,180)]
}
WALL = {1,2,3,19,41,48,49,50,51,53}
MODELS = ('kt_fogbox','kt_backplate','kt_charge','kt_tin','kt_handtin','kt_spark','kt_pistols')


def fit(k, room):
    # Undo a section builder's translation. Refit starts at the room origin.
    assert np.allclose(k.R, np.eye(3))
    with k.at(*(-k.o)):
        for i,x,y,z,turn in SITES[room]:
            name = 'sp_charge_'+str(i)
            with k.at(x,y+1.31,z,turn=turn):
                if i not in WALL:
                    k.put('kt_backplate',0,0,0)
                k.put('kt_fogbox',0,0,0)
                k.use(name,0,0,.06,1.53)
                k.mark(name,0,0,.06)
        if room=='walk':
            k.use('sp_pistols',-28.17,1.29,-10.86,1.52)
            k.mark('sp_pistols',-28.17,1.29,-10.86)


@picture('kt_fog_notice',672,240)
def notice(p):
    p.cloudy((244,228,189),.15,62)
    red = (128,28,23)
    p.border(6,red,5,11)
    p.border(15,red,2,8)
    p.words('KINGSMERE    •    PERMANENT WAY',(35,24,637,54),'roman',INK)
    p.words('FOG SIGNALS.',(33,59,639,161),'narrow',red)
    p.words('For use by platelayers.',(27,171,645,210),'serif',INK)
    for x in (28,644):
        for y in (28,212):
            p.d.ellipse((x-6,y-6,x+6,y+6),INK)
            p.d.line((x-4,y+2,x+4,y-2),CREAM,2)
    p.fade(.045,.07,62)


@picture('kt_disc',224,224)
def disc(p):
    p.cloudy((152,35,21),.32,47)
    for i,w in ((5,6),(16,2),(84,2)):
        p.d.ellipse((i,i,223-i,223-i),outline=CREAM,width=w)
    p.words('K • R',(58,31,166,72),'roman',CREAM)
    p.words('1962',(50,147,174,188),'type',CREAM)
    for x in (46,178):
        p.d.ellipse((x-9,103,x+9,121),CREAM)


@picture('kt_constable',400,92)
def constable(p):
    p.cloudy((40,47,44),.25,28)
    p.border(4,CREAM,3,6)
    p.words('RAILWAY  POLICE',(17,16,383,76),'narrow',CREAM)


def models():
    from stage_things import boss, ring, round_print, BRASS, DARK, IRON, RIM
    out = {name:RoomKit(None) for name in MODELS}
    red = coat('gloss',171,41,27,SHINY)
    lip = coat('gloss',214,66,43,SHINY)
    ox = coat('metal',78,32,22)
    k = out['kt_backplate']
    k.box(-.325,-1.31,-.1,.325,.43,0,IRON,bevel=.018)
    for x in (-.28,.28):
        k.box(x-.021,-1.31,-.134,x+.021,.45,.012,RIM)
        k.box(x-.056,-1.31,-.19,x+.056,-1.25,.096,DARK)
    k = out['kt_fogbox']
    k.box(-.305,-.365,0,.305,.365,.062,ox,bevel=.024)
    k.box(-.283,-.342,.06,.283,.34,.09,red,bevel=.012)
    k.box(-.254,-.29,.09,.254,.074,.102,DARK)
    k.box(-.321,.351,-.014,.321,.395,.223,red,bevel=.016)
    k.picture('kt_fog_notice',-.256,.121,.256,.304,.093,flags=SHINY)
    for x in (-.272,.272):
        k.box(x-.025,-.327,.073,x+.025,.104,.198,red,bevel=.008)
        for y in (-.303,.08,.322):
            boss(k,x,y,.199 if y<.1 else .091,.01,.006,BRASS,6)
    for y in (-.308,.086):
        k.box(-.25,y-.021,.087,.25,y+.021,.198,red,bevel=.008)
        k.box(-.252,y+.012,.197,.252,y+.016,.201,lip)
    for y in (-.24,.014):
        k.lathe([(.018,y-.05),(.018,y+.05)],10,BRASS,(-.296,0,.196))
    ring(k,.036,.006,BRASS,.272,-.137,.228,16)
    boss(k,.272,-.101,.196,.017,.034,BRASS)
    for y in (-.265,-.091):
        k.box(-.247,y,.1,.247,y+.008,.154,RIM)
    k.box(-.249,-.292,.174,.249,.072,.179,'glass')
    k.box(-.235,-.335,.091,.235,-.329,.104,coat('gloss',143,51,24,ALWAYS|LIT))
    # A rack of six, lifted out in one action. Leave the empty case in place.
    def tin(m, detail):
        boss(m,0,0,-.011,.058,.022,RIM,20)
        boss(m,0,0,.011,.055,.003,red,20)
        round_print(m,'disc',.053,.015,20)
        for side in (-1,1):
            m.box(side*.066-.012,-.011,-.006,side*.066+.012,.011,0,BRASS)
        if detail:
            ring(m,.056,.003,BRASS,z=.013,n=20,section=4)
            boss(m,0,0,.015,.011,.003,BRASS,8)
    for x in (-.161,0,.161):
        for y in (-.196,-.022):
            with out['kt_charge'].at(x,y,.072):
                tin(out['kt_charge'],False)
    for name in ('kt_tin','kt_handtin'):
        with out[name].at(tilt=-90):
            tin(out[name],True)
    out['kt_spark'].box(-.005,-.014,-.005,.005,.014,.005,coat('gloss',255,160,51,LIT|ALWAYS))
    k = out['kt_pistols']
    # Russet hide and worn, burnished flap edges against the dark mounting board.
    hide = coat('gloss',148,76,40)
    edge = coat('gloss',196,118,64,SHINY)
    steel = coat('gloss',142,153,151,SHINY)
    k.box(-.34,-.32,0,.34,.42,.062,coat('wood',96,53,32),bevel=.017)
    k.picture('kt_constable',-.237,.265,.237,.374,.064)
    k.tube([(-.1,.08,.069),(-.1,.08,.16),(-.1,.2,.16)],.017,BRASS,9)
    k.box(-.31,.048,.085,.31,.124,.134,edge,bevel=.009)
    for y in (.056,.116):
        k.box(-.308,y,.134,.308,y+.003,.137,RIM)
    for s in (-1,1):
        with k.at(s*.18,0,.15,roll=s*11):
            k.box(-.048,-.24,0,.048,.134,.06,steel,bevel=.012)
            k.box(-.033,.126,.008,.033,.163,.055,DARK)
            with k.at(0,.099,.01,roll=s*63):
                k.box(-.038,0,0,.038,.141,.061,edge,bevel=.008)
                for y in (.039,.12):
                    boss(k,0,y,.062,.007,.003,BRASS,7)
            k.box(-.075,-.253,-.013,.075,.051,.082,hide,bevel=.019)
            k.box(-.077,-.041,.08,.077,.069,.095,edge,bevel=.007)
            boss(k,0,-.012,.095,.013,.004,BRASS)
    return out


def pack_model(out, name, model):
    from mesh import mat
    import rooms
    pieces = model.pieces()
    spans = []
    for glass in (False, True):
        vs, ts, offset = [], [], 0
        for t,p,n,ao,uv,tri in pieces:
            if (t['mat']==mat('glass')) != glass:
                continue
            vs.append(rooms.corners(t,p,n,ao,uv,None,out['sheets'],{}))
            ts.append(tri+offset)
            offset += len(p)
        spans.append(rooms.store(out,vs,ts,None,0,-1) if vs else (0,0,0))
    (start,count,base),(clear,nclear,second) = spans
    radius = max(np.linalg.norm(q[1],axis=1).max() for q in pieces)
    return np.array((name.encode(),start,count,clear,nclear,base,radius,0,second),rooms.MODEL)
