"""HD cabinetmaking for the library, treasure gallery and dressing room.

Dimensions are TR units, with height measured upwards from the library
carpet. The floor, exhibits, doors and collision data belong to the level.
"""
from math import cos, pi, sin, tau
import struct

import numpy as np

import museum
import streetscape as st
import westborough as wb

S, F = museum.S, museum.F
RECORD = struct.Struct('<i4f6i')
# Existing oak, brass, linen, slate and cloth samples from the Home.
FINISHES = {
    'walnut': (25, (.54,.35,.26)), 'mahogany': (25, (.76,.39,.28)),
    'honey': (25, (.95,.76,.55)), 'burr': (49, (1.04,.85,.67)),
    'ebony': (48, (.48,.51,.55)), 'jade': (48, (.50,.88,.73)),
    'ormolu': (50, (1.21,1.12,.88)), 'brass': (3007, (1.23,1.03,.64)),
    'antique': (3011, (.89,.65,.37)), 'pewter': (14, (.79,.83,.83)),
    'thread': (14, (1.09,.99,.75)), 'paper': (14, (1.16,1.12,.98)),
    'lead': (592, (.43,.44,.43)), 'slate': (592, (.69,.76,.81)),
    'scarlet': (1199, (.94,.24,.24)), 'claret': (1199, (.53,.16,.18)),
    'alpine': (1199, (.13,.45,.31)), 'ink': (1199, (.18,.24,.41)),
    'drill': (1199, (.79,.62,.40)), 'cotton': (1199, (1.24,1.21,1.13)),
    'ivory': (1199, (1.04,.93,.77)), 'olive': (1199, (.41,.47,.29)),
    'charcoal': (1199, (.24,.23,.25)), 'wool': (1199, (.40,.46,.51)),
    'oxblood': (1199, (.46,.21,.15)), 'saddle': (1199, (.69,.38,.23)),
    'inside': (14, (.106,.083,.075)), 'indigo': (14, (.12,.22,.37)),
}


def _register(layers):
    for key,(tid,tint) in FINISHES.items():
        if tid not in layers:
            raise ValueError(f'Missing manor finish {tid}')
        name = 'joinery_'+key
        wb.M[name] = (tid,-1,tint,179)
        wb.UV[name] = [(1,1),(254,1),(254,254),(1,254)]


def _remove(level,table,ix,vert,ri):
    """Remove just the named fittings from the single opaque interior batch."""
    r,record = level.rooms[ri],table['rooms'][ri]
    hdr = list(RECORD.unpack(record['r44']))
    if hdr[0] or hdr[8] or hdr[10]:
        raise ValueError('Unexpected manor room pass')
    first,count = hdr[5:7]
    tris = ix[first:first+count].reshape(-1,3)
    xyz = vert['p'][tris,:3].astype(int)+[r.x,0,r.z]
    x,y,z = xyz.transpose(2,0,1)
    h = F-y
    ids = np.asarray([0,*table['ids']])[vert['n'][tris[:,0],3].astype(int)]

    def within(axis,a,c):
        return (axis.min(1)>=a)&(axis.max(1)<=c)

    if ri == 97:
        # Identical marble and frame textures occur on the walls. Restrict
        # the cuts to the six solid footprints declared in museum.py.
        drop = np.zeros(len(tris),bool)
        for (x0,x1,row),_ in museum.TABLES:
            drop |= within(x,x0*S,(x1+1)*S)&within(z,row*S,(row+1)*S)&within(h,0,640)
        for (col,row),_,height in museum.PLINTHS:
            drop |= within(x,col*S,(col+1)*S)&within(z,row*S,(row+1)*S)&within(h,0,height)
        drop &= np.isin(ids,[48,49,50])
    else:
        # Keep the shelf, bench, hat boxes, suitcase, mirror and lamp.
        east = 47*S
        boots = (ids==592)&within(h,430,730)&within(z,47*S+90,47*S+330)
        cloth = (ids==1199)&within(h,320,1300)&within(x,east-490,east-80)
        wood = (ids==25)&within(h,1290,1325)&within(x,east-470,east-100)
        rail = (ids==3011)&within(h,1305,1380)&within(x,east-300,east)
        drop = boots|cloth|wood|rail
    counts = {int(i):int(np.sum(drop&(ids==i))) for i in np.unique(ids[drop])}
    expected = ({48:240,49:288,50:272} if ri==97 else {25:92,592:64,1199:384,3011:140})
    if counts != expected:
        raise ValueError(f'Unexpected room {ri} fittings: {counts!r}')
    kept = tris[~drop].ravel()
    ix[first:first+len(kept)] = kept
    hdr[6:11] = [len(kept),first+len(kept),0,first+len(kept),0]
    record['r44'] = RECORD.pack(*hdr)
    return counts


def _point(x,z,h):
    return x/S,z/S,(wb.Y-F+h)/256


class Joiner:
    """Upright sections plus tapered rods and face panels, in (X, Z, height)."""
    def __init__(self,b):
        self.b = b

    def face(self,points,mat):
        st.face(self.b,[_point(*p) for p in points],'joinery_'+mat)

    def box(self,x,z,w,d,h,k,mat):
        self.b.box(x/S,z/S,w/S,d/S,(wb.Y-F+h)/256,(wb.Y-F+k)/256,'joinery_'+mat)

    def slab(self,x,z,w,d,h,k,mat,bevel=12):
        # Mitred corners with a small setback from the adjacent moulding.
        a,c = w/2,d/2
        r = min(bevel,a*.8,c*.8)
        outline = [(-a+r,-c),(a-r,-c),(a,-c+r),(a,c-r),
                   (a-r,c),(-a+r,c),(-a,c-r),(-a,-c+r)]
        self.loft([[(x+i,z+j,y) for i,j in outline] for y in (h,k)],mat)

    def rod(self,p,q,r,mat,n=7,end=None):
        if end==0:
            # A pointed tip needs the rim corners as the first two
            # vertices, otherwise st.face rejects its zero-length edge.
            assert p[2]==q[2]
            dx,dz = q[0]-p[0],q[1]-p[1]
            length = (dx*dx+dz*dz)**.5
            def rim(i):
                a = i*tau/n
                return (p[0]-dz*r*cos(a)/length,p[1]+dx*r*cos(a)/length,p[2]+r*sin(a))
            for i in range(n):
                self.face([rim(i+1),rim(i),q,q],mat)
            return
        st.rod(self.b,_point(*p),_point(*q),r/S,'joinery_'+mat,n,
               end=None if end is None else end/S)

    def turn(self,x,z,profile,mat,n=12):
        st.turned(self.b,x/S,z/S,[((wb.Y-F+h)/256,r/S) for h,r in profile],'joinery_'+mat,n)

    def loft(self,profiles,mat,caps=True):
        rings = list(profiles)
        n = len(rings[0])
        for i in range(n):
            j = (i+1)%n
            for a,b in zip(rings,rings[1:]):
                self.face([a[i],b[i],b[j],a[j]],mat)
        if caps:
            for ring in (rings[0][::-1],rings[-1]):
                c = tuple(sum(row)/n for row in zip(*ring))
                for i in range(n):
                    self.face([ring[i-1],c,ring[i],ring[i]],mat)


def _ellipse(x,z,h,a,c,n=12):
    return [(x+a*cos(i*tau/n),z+c*sin(i*tau/n),h) for i in range(n)]


def _leg(j,x,z,base,top,mat):
    # Bun feet, three beads, a baluster and a narrow brass ferrule.
    for offset,rings,finish in (
        (0,[(0,35),(10,37),(18,28)],'antique'),
        (18,[(0,28),(10,46),(36,46),(49,27),(62,29)],mat),
        (80,[(0,30),(8,32),(14,30)],'brass')):
        j.turn(x,z,[(base+offset+y,r) for y,r in rings],finish,10)
    j.turn(x,z,[(base+94,27),(top-91,40),(top-65,52),(top-39,42),(top,38)],mat,10)
    j.turn(x,z,[(top-37,44),(top-25,47),(top-19,40)],'antique',10)


def _display(j,x,z,n,kind):
    # The four footprints retain the original height and centre of every exhibit.
    wood,cloth = [('walnut','claret'),('honey','alpine'),
                  ('mahogany','ink'),('ebony','oxblood')][kind]
    if kind==0:
        # Gun table with turned legs and an H-stretcher.
        for dx in (-750,750):
            for dz in (-238,238):
                _leg(j,x+dx,z+dz,0,506,wood)
            j.box(x+dx,z,60,458,126,176,'walnut')
        j.box(x,z,1498,55,143,194,'mahogany')
        j.box(x,z,1610,568,414,518,wood)
        for dz in (-286,286):
            j.box(x,z+dz,1585,12,443,451,'brass')
    elif kind==1:
        # Campaign chest with a pair of field drawers on both long faces.
        j.slab(x,z,1728,651,0,52,'walnut',31)
        j.box(x,z,1650,598,52,508,wood)
        for s in (-1,1):
            for dx in (-403,403):
                for h in (82,294):
                    j.box(x+dx,z+s*307,785,21,h,h+190,'walnut')
                    j.box(x+dx,z+s*320,749,9,h+14,h+176,'mahogany')
                    j.box(x+dx,z+s*327,137,8,h+78,h+138,'antique')
                    j.rod((x+dx-49,z+s*337,h+108),(x+dx+49,z+s*337,h+108),9,'brass')
            for dz in (-301,301):
                j.box(x+814*s,z+dz,35,45,50,509,'antique')
    elif kind==2:
        # Key cabinet. Three arcades with gilt capitals and a shaped base.
        j.slab(x,z,1704,638,0,56,'jade',63)
        j.slab(x,z,1618,589,56,86,'antique',39)
        j.box(x,z,1489,382,86,513,'walnut')
        for s in (-1,1):
            for dx in (-758,-252,252,758):
                j.turn(x+dx,z+s*222,[(86,63),(112,66),(149,40),(448,44),
                                     (471,64),(507,64)],'jade',10)
                for h in (116,445):
                    j.turn(x+dx,z+s*222,[(h,55),(h+11,55)],'brass',10)
            for dx in (-505,0,505):
                j.box(x+dx,z+s*192,395,9,132,432,'ink')
                for a in range(9):
                    t,u = pi*a/9,pi*(a+1)/9
                    j.rod((x+dx+188*cos(t),z+s*206,309+166*sin(t)),
                          (x+dx+188*cos(u),z+s*206,309+166*sin(u)),8,'ormolu',5)
    else:
        # Egyptian collection on two splayed stone trestles.
        for dx in (-535,535):
            j.slab(x+dx,z,488,610,0,51,'ebony',49)
            j.slab(x+dx,z,446,554,51,86,'brass',32)
            j.loft([_ellipse(x+dx,z,h,a,c,8) for h,a,c in
                    [(86,210,264),(410,145,189),(462,204,250),(470,215,260)]],'jade')
            j.slab(x+dx,z,442,548,470,511,'ormolu')
        j.rod((x-531,z,192),(x+531,z,192),24,'antique')
    # A fitted recess, a mat per item and individual engraved accession cards.
    for h,k,w,d,mat in [(506,530,1748,646,'antique'),(530,584,1768,666,wood),
                        (584,604,1808,704,'brass'),(604,632,1802,700,wood),
                        (632,636,1734,635,'ebony')]:
        j.slab(x,z,w,d,h,k,mat,30)
    pitch = 1808/n
    for i in range(n):
        u = x+pitch*(i+.5-n/2)
        j.slab(u,z,pitch-42,501,636,640,cloth,15)
        for s in (-1,1):
            j.box(u,z+s*280,143,53,636,643,'antique')
            j.box(u,z+s*280,132,45,643,646,'paper')
            for a in range(3):
                j.box(u,z+s*(268+12*a),98 if a!=2 else 58,4,646,648,'lead')
    for s in (-1,1):
        for dx in (-843,0,843):
            j.turn(x+dx,z+s*324,[(625,17),(644,19),(650,8),(705,8),(713,14),(723,7),
                                 (725,0)],'brass',8)
        j.rod((x-843,z+s*324,702),(x+843,z+s*324,702),6,'antique')


def _plinth(j,x,z,h,scion):
    if scion:
        # A fluted rotunda with a crown of brass petals.
        j.turn(x,z,[(0,360),(24,381),(69,381),(98,334),(140,319)],'ebony',24)
        j.turn(x,z,[(140,319),(169,310),(180,260),(689,241),(714,285),(745,285)],'jade',20)
        for i in range(16):
            a=i*tau/16
            u,v=cos(a),sin(a)
            j.rod((x+260*u,z+260*v,172),(x+239*u,z+239*v,695),17,'ebony',7)
            j.rod((x+243*u,z+243*v,648),(x+324*u,z+324*v,754),13,'brass',7,31)
        for k,r in ((112,338),(169,284),(687,262),(741,337)):
            j.turn(x,z,[(k-8,r-14),(k,r),(k+15,r),(k+22,r-18)],'ormolu',20)
        j.turn(x,z,[(755,309),(781,355),(817,355),(829,335),(829,0)],'burr',24)
        j.turn(x,z,[(829,309),(846,309),(852,284),(852,0)],'brass',24)
        j.turn(x,z,[(852,268),(h,253),(h,0)],'claret',24)
    else:
        # The lead bar on a low stepped block of veined stone.
        for k,t,w,mat in ((0,78,741,'ebony'),(78,99,682,'brass'),(99,143,595,'jade'),
                          (143,h-155,494,'burr'),(h-155,h-117,568,'antique'),
                          (h-117,h-63,670,'jade'),(h-63,h-48,693,'brass'),
                          (h-48,h-9,675,'ebony'),(h-9,h,566,'alpine')):
            j.slab(x,z,w,w,k,t,mat,w*.12)
        for s in (-1,1):
            j.box(x,z+s*249,218,9,261,474,'ormolu')
            j.box(x,z+s*255,186,9,276,459,'ebony')
            for row in range(5):
                j.box(x,z+s*262,135 if row<4 else 94,7,316+row*26,322+row*26,'brass')


def _gallery(j):
    for k,((left,right,row),exhibits) in enumerate(museum.TABLES):
        _display(j,(left+right+1)*S/2,(row+.5)*S,len(exhibits),k)
    for (col,row),oid,h in museum.PLINTHS:
        _plinth(j,(col+.5)*S,(row+.5)*S,h,oid==150)


def _boot(j,x,z,s,riding):
    # Offset the toe towards the outside of each foot. Under the cuffs
    # the lining narrows into a dark hollow instead of closing with a lid.
    y = 430
    leather = 'oxblood' if riding else 'walnut'
    detail = 'saddle' if riding else 'honey'
    shaft = 365 if riding else 246

    def ring(h,a,c,d=0,toe=0):
        return _ellipse(x+toe*s,z+d,y+h,a,c,14)

    j.loft([ring(0,52,52,-58),ring(27,56,58,-58)],'lead')
    j.loft([ring(2,64,66,59,9),ring(20,66,69,58,9)],'lead')
    j.loft([ring(16,66,123,5,5),ring(31,70,129,5,5)],'inside')
    j.loft([ring(31,70,129,5,5),ring(39,70,129,5,5)],detail,False)
    j.loft([ring(39,68,127,5,5),ring(68,66,123,5,5),ring(80,65,115,0,5),
            ring(97,61,98,-14,4),ring(132,53,66,-43),ring(158,52,61,-48),
            ring(shaft-30,62,74,-47),ring(shaft-8,67,77,-47)],leather,False)
    j.loft([ring(shaft-34,65,77,-47),ring(shaft,68,79,-47),
            ring(shaft+3,53,63,-47)],detail,False)
    j.loft([ring(shaft+3,53,63,-47),ring(shaft-55,48,57,-47),
            ring(shaft-74,2,2,-47)],'inside',False)
    j.loft([ring(122,56,70,-40),ring(145,57,66,-45)],'inside',False)
    if riding:
        for dx in (-15,15):
            j.box(x+dx,z+25,5,6,y+114,y+146,'brass')
        for h in (115,145):
            j.box(x,z+25,35,6,y+h,y+h+5,'brass')
        j.box(x+48*s,z-16,11,17,y+129,y+138,'antique')
        j.box(x,z-122,36,8,y+shaft-5,y+shaft+35,leather)
    else:
        # Laced hiking boots, tongue, crossed ties and welt.
        for i in range(5):
            d = 63-(34,55,66,75,79)[i]
            k = (64,34,13,11,7)[i]
            for dx in (-1,1):
                j.rod((x+27*dx,z+k,y+100+i*24),
                      (x-27*dx,z+max(d,14),y+119+i*24),3.8,'thread',5)


def _coat(j,x,z,idx,width,length,cloth):
    # The hanger follows the shoulder slope. Its hook curls over the rail.
    for s in (-1,1):
        j.rod((x,z,1280),(x+s*175,z,1220),13,'honey')
    j.rod((x-166,z,1219),(x+166,z,1219),7,'mahogany')
    j.rod((x-29,z,1280),(x-29,z,1325),5,'brass',6)
    for i in range(7):
        a,c = pi-pi*i/7,pi-pi*(i+1)/7
        j.rod((x+29*cos(a),z,1325+29*sin(a)),(x+29*cos(c),z,1325+29*sin(c)),5,'brass',6)

    def body(h,a,d):
        pts = []
        for i in range(20):
            u = tau*i/20
            # Fine vertical pleats break up the flat back of a hanging coat.
            fold = 1+(.025 if h>1150 else .125)*cos(8*u+idx)
            points_out = sin(u)*fold
            pts.append((x+a*cos(u),z+d*points_out,h+6*cos(6*u)))
        return pts

    hem = 1295-length
    w = width/2
    j.loft([body(hem,205,w),body(hem+41,199,w*.91),body(hem+243,169,w*.75),
            body(1088,174,w),body(1192,191,w),body(1247,123,w*.86),
            body(1278,62,w*.72)],cloth)
    detail = ('slate','saddle','ivory','cotton','alpine','claret','lead')[idx]
    j.loft([body(1245,132,w*.95),body(1290,80,w*.88),body(1307,57,w*.69)],detail)
    for s in (-1,1):
        # Flared cuff and the telltale bend of an unfilled elbow.
        length = (490,445,390,402,503,408,512)[idx]
        cuff = 1170-length
        elbow = (1160+cuff)*.5
        def sleeve(h,dx,dz,a,c):
            return _ellipse(x+s*dx,z+dz,h,a,c,10)
        j.loft([sleeve(cuff,206,-8,38,w*.58),sleeve(cuff+51,201,-7,33,w*.54),
                sleeve(elbow-16,222,9,41,w*.64),sleeve(elbow+28,217,12,40,w*.71),
                sleeve(1159,184,0,57,w*.84),sleeve(1221,159,0,43,w*.6)],cloth)
        j.loft([sleeve(cuff-3,206,-8,40,w*.61),sleeve(cuff+33,206,-8,40,w*.61)],detail)
        j.box(x+s*244,z-11,7,13,cuff+9,cuff+22,'antique')
        # Lapels and two pocket flaps on the front of the coat.
        lapel = [(x+s*65,z-w*.81,1257),(x+s*132,z-w*.96,1189),
                 (x+s*22,z-w*1.19,1031),(x+s*6,z-w*1.09,1117)]
        j.face(lapel if s>0 else lapel[::-1],detail)
        if idx not in (2,3):
            j.box(x+s*109,z-w*.83,97,11,hem+233,hem+266,detail)
    j.box(x,z-w,13,10,hem+48,1106,detail)
    for k in range(hem+110,1080,99):
        j.box(x,z-w-8,14,8,k,k+14,'thread' if idx in (2,3,6) else 'antique')


def _dressing(j):
    x = 47*S-285
    j.rod((x,47*S+60,1325),(x,49*S-60,1325),17,'brass',12)
    for z in (47*S+61,49*S-61):
        j.rod((x,z,1325),(47*S,z,1325),15,'antique',10)
        j.turn(x,z,[(1298,0),(1304,19),(1325,28),(1348,18),(1352,0)],'brass')
    outfits = ((47.22,150,880,'ink'),(47.48,130,760,'drill'),(47.74,90,620,'cotton'),
               (47.92,90,640,'ivory'),(48.2,150,900,'olive'),(48.5,120,700,'scarlet'),
               (48.78,150,960,'charcoal'))
    for i,(zc,width,length,cloth) in enumerate(outfits):
        _coat(j,x,zc*S,i,width,length,cloth)
    z = 47*S+210
    for k,xc in enumerate((45.35,45.55,45.95,46.15)):
        _boot(j,xc*S,z,1 if k%2 else -1,k<2)
    # Apron, stretcher and brass outrigger bolts of the existing bench.
    mid = 45*S+822
    j.box(mid,z+102,1274,42,313,380,'mahogany')
    j.box(mid,z+108,1250,36,94,143,'walnut')
    for dx in (-609,609):
        for h in (110,322):
            j.box(mid+dx,z+135,22,17,h,h+22,'brass')
    # A narrow gold bead and corner bosses bring out the original mirror.
    for dx in (-362,362):
        j.box(45.55*S+dx,49*S-22,21,19,198,1321,'brass')
        for h in (178,1310):
            j.box(45.55*S+dx,49*S-34,48,18,h,h+46,'ormolu')


def _book(j,x,z,h,d,w,t,cover):
    j.box(x,z,d,w,h,h+4,cover)
    j.box(x,z,d-4,w-7,h+4,h+t-4,'paper')
    j.box(x,z,d,w,h+t-4,h+t,cover)
    j.box(x+d/2,z,8,w,h,h+t,cover)
    for dz in (-w*.35,-w*.29,w*.29,w*.35):
        j.box(x+d/2+4,z+dz,3,5,h+3,h+t-3,'brass')
    return h+t


def _open_book(j,x,z,h):
    j.box(x,z,181,291,h,h+5,'claret')
    for s in (-1,1):
        j.box(x,z+s*72,171,128,h+5,h+21,'ivory')
        for (a,y),(c,k) in zip([(2,21),(28,37),(82,41)],[(28,37),(82,41),(134,21)]):
            q = [(x+dx,z+s*d,h+u) for dx,d,u in
                 ((-84,a,y),(84,a,y),(84,c,k),(-84,c,k))]
            j.face(q if s<0 else q[::-1],'paper')
            for dx in (-83,83):
                q = [(x+dx,z+s*d,h+u) for d,u in ((a,y),(c,k),(c,18),(a,18))]
                j.face(q if dx*s>0 else q[::-1],'ivory')
        for line in range(10):
            dx = x-60+line*13
            j.rod((dx,z+s*31,h+39),(dx,z+s*(79 if line!=9 else 63),h+43),
                  1.5,'lead',5)
    j.box(x+8,z,189,8,h+21,h+24,'scarlet')


def _reading_nook(j):
    # Use the raised sill below the Gothic window, clear of its existing
    # books, the carpet and the flight of stairs at the other end of the room.
    x,z = 35*S+374,49*S+688
    j.slab(x,z,511,1036,256,276,'saddle',51)
    for k in range(2):
        centre = z-251+k*504
        j.loft([_ellipse(x,centre,h,a,c,20) for h,a,c in
                [(275,234,233),(304,257,256),(334,251,252),(357,178,189)]],'alpine')
        j.turn(x,centre,[(356,14),(362,14),(364,0)],'antique',10)
        for dx,dz in ((118,102),(118,-102),(-118,102),(-118,-102)):
            j.turn(x+dx,centre+dz,[(354,8),(359,8),(361,0)],'brass',8)
    for d in (-488,488):
        j.rod((x-219,z+d,370),(x+226,z+d,370),97,'claret',18)
        j.rod((x+218,z+d,370),(x+232,z+d,370),102,'saddle',18)
        j.rod((x+232,z+d,370),(x+239,z+d,370),95,'claret',18,0)
        j.rod((x+239,z+d,370),(x+245,z+d,370),12,'brass',10,0)
    for dz in (-171,171):
        j.loft([_ellipse(x-191+d,z+dz,h,a,c,18) for d,h,a,c in
                [(7,331,54,148),(3,438,84,179),(-22,562,77,167),(-39,633,36,135)]],
               'claret' if dz<0 else 'oxblood')
    _open_book(j,x+57,z-185,366)
    # The tea tray and a small pile of travel journals below the north pane.
    z = 50*S+319
    j.turn(x+68,z,[(256,151),(264,155),(274,155),(274,147),(266,141),(266,0)],'antique',24)
    j.turn(x+65,z-30,[(266,39),(271,62),(275,60),(275,0)],'ivory',18)
    j.turn(x+65,z-30,[(275,24),(286,32),(324,42),(334,41),(334,34),(326,34)],'paper',18)
    j.turn(x+65,z-30,[(327,35),(327,0)],'walnut',16)
    j.turn(x+65,z-30,[(329,42),(333,42)],'brass',18)
    for i in range(8):
        a,c = pi*i/8,pi*(i+1)/8
        j.rod((x+65,z+3+24*sin(a),307+20*cos(a)),
              (x+65,z+3+24*sin(c),307+20*cos(c)),5,'paper',5)
    h=256
    for k,cover in enumerate(('ink','saddle','olive')):
        h = _book(j,x+72+k*6,z+311,h,199-k*18,268-k*24,42-k*4,cover)


def _desk(j):
    # All additions are outside the telephone, lamp and animated hands
    # drawn by Scene::writingDesk in src/home_props.h.
    x,z = 38912,48720
    for s in (-1,1):
        for t in (-1,1):
            u,v = x+s*294,z+t*126
            j.turn(u,v,[(0,32),(11,36),(23,33),(26,31)],'antique')
            for h in (39,268):
                j.turn(u,v,[(h,34),(h+6,41),(h+14,40),(h+28,33)],'mahogany')
        for h in (303,358):
            j.box(x+s*154,z+163,266,5,h,h+4,'brass')
        for dx in (-131,131):
            j.box(x+s*154+dx,z+163,4,5,307,358,'brass')
        j.box(x+s*154,z+166,43,5,319,342,'antique')
        j.box(x+s*348,z,6,343,380,391,'antique')
    j.box(x,z+172,694,6,380,391,'antique')
    j.slab(x+172,z+77,253,151,412,417,'alpine')
    j.box(x+134,z+79,143,110,417,420,'paper')
    for row in range(6):
        j.box(x+139,z+39+row*13,109 if row!=4 else 83,3,420,422,'indigo')
    j.rod((x+217,z+105,424),(x+276,z+27,424),5,'ebony')
    j.rod((x+276,z+27,424),(x+287,z+13,424),5,'brass',7,1)


def _mantel(j):
    # Trim the existing hood without covering the hearth, grate or fire.
    x,z=40*S,48*S
    for h,k,w,d,col in [(888,946,2020,38,'walnut'),(946,974,2138,71,'mahogany'),
                        (974,984,2156,83,'antique'),(984,1024,2188,123,'walnut')]:
        j.box(x,z+d/2,w,d,h,k,col)
    for i in range(-12,13):
        j.box(x+i*79,z+48,44,26,909,948,'mahogany')
    # Brass carriage clock and finials. The dial faces the reader (+Z).
    j.slab(x,z+57,358,116,1024,1056,'antique')
    j.box(x,z+53,298,97,1056,1333,'walnut')
    j.slab(x,z+57,329,109,1333,1353,'antique')
    j.slab(x,z+57,288,93,1353,1387,'mahogany')
    j.turn(x,z+59,[(1387,15),(1400,26),(1424,18),(1442,0)],'brass')
    for dx in (-137,137):
        j.turn(x+dx,z+95,[(1056,17),(1086,12),(1314,12),(1333,18)],'ormolu')
    for d,r,k,mat in ((101,128,128,'brass'),(111,115,115,'ivory'),(125,116,0,'paper')):
        j.rod((x,z+d,1194),(x,z+d+12,1194),r,mat,32,k)
    for i in range(12):
        a = i*tau/12
        j.rod((x+101*sin(a),z+139,1194+101*cos(a)),
              (x+83*sin(a),z+139,1194+83*cos(a)),4,'ebony',6)
    for dx,h in ((45,79),(-56,16)):
        j.rod((x,z+141,1194),(x+dx,z+141,1194+h),6,'ebony')
    for dx in (-781,-615,615,781):
        height = 1229 if abs(dx)==781 else 1193
        j.turn(x+dx,z+66,[(1024,52),(1036,54),(1051,18),(1079,28),
                           (1109,12),(height-39,11),(height-26,37),(height,29)],'brass')
        j.turn(x+dx,z+66,[(height,19),(height+131,19),(height+131,0)],'ivory')
        j.turn(x+dx,z+66,[(height+131,3),(height+140,3),(height+141,0)],'lead',6)


def _library(j):
    _desk(j)
    _reading_nook(j)
    _mantel(j)


def refit(level,table,ix,vert,layers,paint,scene):
    """Filter the old passes before exterior.append adds the new HD batches."""
    _register(layers)
    for ri,decorate in ((97,_gallery),(100,_dressing),(7,_library)):
        if ri!=7:
            _remove(level,table,ix,vert,ri)
        if ri not in scene:
            b = wb.Borough(level.rooms[ri])
            b.ri,b.layers,b.finish,b.hd_mode = ri,layers,paint,True
            scene[ri] = b
        decorate(Joiner(scene[ri]))
