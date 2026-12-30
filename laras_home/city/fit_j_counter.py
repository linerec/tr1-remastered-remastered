"""Tide Tables. Local x goes along the board, +z faces the customer.
run.py fit_j_counter OLD NEW
"""
import math
import struct
import sys
from pathlib import Path

import numpy as np

from kit import Kit, M, Ready, lighten, rgb
from toykit import Toys
from bodies import MATTER

X, Y, Z = 198.95*1024, 126., 270.16*1024
W, D, H = 462/M, 118/M, 402/M   # half width, half depth, finished height
ROW = struct.Struct('<3fIII2f16s')  # city_market: position, prop, tint, part, footprint, stock id
FIXED, GOODS, CARD, WHEEL = range(4)
OAK = 'oak', rgb(158, 101, 56)
BRASS = 'gilt', rgb(211, 155, 70)
INK = 'gloss', rgb(22, 49, 61)
RUBBER = 'rubber', rgb(36, 36, 41)
CREAM = 'gloss', rgb(244, 222, 174)
RED = 'gloss', rgb(184, 43, 23)
ORANGE = 'gloss', rgb(249, 110, 19)
SILVER = 'steel', rgb(183, 191, 196)


# South Parade's poster UVs address up to eight pages relative to the tint.
# Put paper and wood below slot 5, and polished surfaces at slot 5.
ROOT = Path(__file__).resolve().parents[3]
ART = ROOT/'job_f2_counter/out'
PAD = 8
TILES = {
    'top': (3,0,0,1024,512), 'front': (3,0,512,1024,512),
    'cards': (4,0,0,1024,512), 'book': (4,0,512,512,512), 'line': (4,512,512,512,512),
    'bottle': (5,0,0,512,512), 'torch': (5,512,0,512,512), 'brass': (5,0,512,1024,512)
}


def pages(old,new):
    from PIL import Image
    from fit_s_print2 import _paste_with_gutter, _encode_bc7
    import hashlib
    import os
    import tempfile

    path = old/'street.tex'
    with path.open('rb') as f:
        count = struct.unpack('<8I',f.read(32))[2]
    # The first sixteen fits run on 169 pages. Bring forward the old publication
    # input only on a full replay. An already published town has it in place.
    if count == 169:
        path = ROOT/'data_deep/m19c/out/street.tex'
    raw = path.read_bytes()
    if hashlib.sha256(raw).hexdigest() != 'c6fa18163b630711c5b7aaa6667a746742973a427aaf3b76e3f0283c492d96e8':
        raise ValueError('expected the published m21a street.tex')
    h = list(struct.unpack_from('<8I',raw))
    base = h[2]
    sheets = [Image.new('RGBA',(1024,1024)) for _ in range(3)]
    for name,(slot,x,y,w,d) in TILES.items():
        with Image.open(ART/(name+'.png')) as im:
            _paste_with_gutter(sheets[slot-3],im,x,y,w,d,PAD)
    h[2] += len(sheets)
    if h[2] > 192:
        raise ValueError('street.tex full')
    with tempfile.TemporaryDirectory(dir=new) as tmp:
        data = _encode_bc7(sheets,Path(tmp)/'bc7')
        with (Path(tmp)/'street.tex').open('xb') as f:
            f.write(struct.pack('<8I',*h))
            at = 32
            for level in range(h[4]):
                end = at+base*len(data[0][level])
                f.write(memoryview(raw)[at:end])
                for page in data:
                    f.write(page[level])
                at = end
            f.write(raw[at:])
        os.replace(Path(tmp)/'street.tex',new/'street.tex')
    print('street pages',base,'to',h[2])
    return 0xfefdfc00 | (base-3)


def uv(name,u,v):
    slot,x,y,w,d = TILES[name]
    return (slot-8+(x+PAD+u*(w-2*PAD))/1024, -7.95+.9*(y+PAD+v*(d-2*PAD))/1024)


def panel(k,name,w,h,rect=(0,0,1,1)):
    a,b,c,d = rect
    k.rect(-w/2,0,w/2,h,0,'poster',uv=[uv(name,u,v) for u,v in ((a,d),(c,d),(c,b),(a,b))])


def skin(k,name,profile,n=48,crop=(0,1),seam=.5):
    # A turn with its seam at the back. Keep one normal across the join.
    u = np.linspace(0,1,n+1)
    a = (u-seam)*math.tau
    p = np.array([[(r*math.sin(t),y,r*math.cos(t)) for r,y in profile] for t in a])
    h = [crop[1]+(crop[0]-crop[1])*(y-profile[0][1])/(profile[-1][1]-profile[0][1]) for r,y in profile]
    k.sheet(p,'poster',around=True,uv=[[uv(name,s,v) for v in h] for s in u])


def sundries(k):
    # Enamel cash box, bail handle, lock and hasp.
    with k.at(.366,H,-.12,turn=-6):
        k.box(-.13,0,-.088,.13,.083,.088,INK,bevel=.009)
        k.box(-.132,.08,-.09,.132,.101,.09,INK,bevel=.007)
        k.box(-.021,.046,.088,.021,.095,.093,BRASS,bevel=.002)
        k.tube([(0,.066,.093),(0,.066,.095)],.008,RUBBER,12)
        k.tube([(-.055,.101,0),(-.055,.12,0),(-.046,.127,0),(.046,.127,0),
                (.055,.12,0),(.055,.101,0)],.004,SILVER,8)
    with k.at(-.33,H,.005,turn=13):
        k.box(-.123,0,-.106,.123,.009,.106,CREAM,bevel=.004)
        with k.at(y=.0095,z=.104,tilt=-90):
            panel(k,'book',.241,.208,(.022,.097,.85,.91))
        k.tube([(.12,.011,-.077),(.16,.007,-.102),(.195,.004,-.076),(.16,.004,-.036),
                (.163,.005,.031),(.143,.009,.069)],.0018,CREAM)
        k.tube([(.143,.009,.069),(.131,.009,-.063),(.13,.009,-.077)], [.005,.005,.0007],RED)
    # A blue rim and a little tea left.
    with k.at(-.514,H,-.149):
        k.lathe([(.038,0),(.043,.006),(.045,.092),(.042,.095),(.04,.094),(.038,.067)],28,CREAM,cap=False)
        k.lathe([(.045,.09),(.046,.095),(.043,.098),(.039,.096)],28,INK,cap=False)
        k.lathe([(.04,.067),(.04,.068)],24,('gloss',rgb(94,48,23)))
        k.tube([(.042+.035*math.sin(t),.052+.029*math.cos(t),0) for t in np.linspace(0,math.pi,15)],.006,CREAM,8)
    with k.at(-.924,H,.11):
        t = np.linspace(0,math.tau*5,136)
        k.tube([(.091*math.sin(a),.007+.012*a/math.tau,.087*math.cos(a)) for a in t],.0063,CREAM,7)
    with k.at(.94,H,-.032,turn=5):
        x,z = np.meshgrid(np.linspace(-.081,.081,22),np.linspace(-.125,.125,18))
        y = .013+.006*np.cos(118*x+z*15)+.005*np.sin(z*42+x*19)
        k.sheet(np.stack([x+.008*np.sin(z*37),y,z],-1),('cloth',rgb(134,156,168)),two=True)


def bench(k):
    sundries(k)
    k.box(-W,H-.062,-D,W,H,D,OAK,bevel=.008)
    with k.at(y=H+.0006,z=D-.019,tilt=-90):
        panel(k,'top',2*W-.038,2*D-.038)
    for side in (-1,1):
        k.box(-W,H-.031,side*(D-.001)-.002,W,H-.024,side*(D-.001)+.002,BRASS)
    for s in (-1,1):
        x = s*(W-.137)
        for side in (-1,1):
            # Pavement falls 7 cm between the trestles.
            k.bars((x,-.052 if s<0 else .017,side*.218),(x,H-.065,side*.09),.077,OAK,.065,caps=True)
            k.box(x-.045,H-.106,side*.09-.04,x+.045,H-.057,side*.09+.04,BRASS,bevel=.004)
            k.tube([(x-.052,H-.082,side*.09),(x+.052,H-.082,side*.09)],.012,SILVER,12)
            k.bars((x,.43,side*.15),(x*.57,H-.073,side*.15),.038,OAK,.028)
            with k.at(W*s,H-.063,D*side,scale=(-s,1,-side)):
                k.box(-.002,0,-.002,.083,.058,.006,BRASS,bevel=.003)
                k.box(-.002,0,0,.006,.058,.074,BRASS,bevel=.003)
        k.box(x-.032,.16,-.2,x+.032,.23,.2,OAK,bevel=.004)
        k.box(-W+.08,H-.145,s*.15-.022,W-.08,H-.062,s*.15+.022,OAK)
    k.box(-.85,H-.56,.17,.85,H-.092,.211,OAK,bevel=.009)
    with k.at(y=H-.546,z=.212):
        panel(k,'front',1.67,.44)
    for x in (-.87,.87):
        k.box(x-.02,H-.56,.155,x+.02,H-.074,.214,OAK,bevel=.005)
        for y in (H-.534,H-.115):
            k.tube([(x,y,.214),(x,y,.219)],.008,BRASS,12)


def bottle(k):
    paint = 'gloss',rgb(255,190,28)
    k.lathe([(.089,0),(.097,.01),(.097,.047),(.094,.05)],40,RUBBER)
    skin(k,'bottle',[(.092,.05),(.092,.46)])
    k.lathe([(.092,.46),(.091,.48),(.086,.501),(.074,.52),(.054,.535),
             (.029,.543),(.026,.552),(.026,.564)],40,paint)
    for y in (.094,.381):
        k.lathe([(.092,y),(.096,y+.003),(.096,y+.033),(.092,y+.036)],40,INK)
        with k.at(y=y,turn=32):
            k.box(-.022,-.005,.092,.022,.04,.098,BRASS,bevel=.002)
            k.box(-.016,.001,.097,.016,.034,.1,INK)
            k.box(-.002,-.005,.1,.003,.027,.104,SILVER)
            for a in (-.013,.013):
                k.tube([(a,.021,.101),(a,.021,.104)],.003,SILVER,10)
    k.lathe([(.029,.56),(.029,.577),(.018,.58),(.018,.622),(.014,.628)],24,BRASS)
    k.tube([(-.08,.606,0),(.074,.606,0)],.016,BRASS,20)
    k.tube([(.05,.606,0),(.087,.606,0)],.031,RED,20)
    k.tube([(-.046,.606,0),(-.089,.606,0)],.033,SILVER,20)
    for t in np.linspace(0,math.tau,12,endpoint=False):
        y,z = .606+.031*math.cos(t),.031*math.sin(t)
        k.tube([(.053,y,z),(.085,y,z)],.0035,RED,8)
    k.tube([(.087,.606,0),(.093,.606,0)],.012,BRASS,8)
    with k.at(-.068,.606,.025,tilt=90):
        k.lathe([(.026,0),(.03,.004),(.03,.017),(.027,.02)],24,BRASS)
        k.lathe([(.026,.02),(.026,.022)],24,SILVER)
        k.lathe([(.018,.022),(.018,.027),(.012,.028)],18,RUBBER)
    a = np.linspace(0,math.pi,24)
    k.tube([(-.085-.106*math.sin(t),.424+.182*math.cos(t),.113*t/math.pi) for t in a],.008,RUBBER,10)
    with k.at(-.078,.242,.118,tilt=90):
        k.lathe([(.03,-.023),(.042,-.012),(.045,.009),(.038,.018)],28,RUBBER)
        k.lathe([(.034,.018),(.031,.023)],28,SILVER)
        k.lathe([(.023,.023),(.022,.025)],24,INK)
        for i in range(-2,3):
            k.box(-.015,.025,i*.006-.001,.015,.027,i*.006+.001,RUBBER)


def torch(k):
    # The grip is the same origin as in torch_model.inl, dimensions in level units.
    # Brass cradle aims the beam up and past the keeper's shoulder.
    k.box(-.115,0,-.148,.115,.024,.167,OAK,bevel=.006)
    for s in (-1,1):
        k.tube([(s*.052,.02,0),(s*.052,.13,0),(s*.034,.13,0)],.009,BRASS,12)
        x = -.061+s*.028
        k.tube([(x,.02,.133),(x,.04,.133)],.008,BRASS,10)
    with k.at(y=.13,z=.02,turn=-29,tilt=-63,scale=1/M):
        with k.at(y=-69,tilt=180):
            k.lathe([(17,0),(15,1),(13,1)],32,RUBBER)
            k.lathe([(10,1),(10,1.5)],32,INK)
            k.box(-6,1,-1,6,2,1,SILVER)
        k.lathe([(17,-69),(20,-66),(20,-60),(17,-59)],32,RUBBER)
        skin(k,'torch',[(17,-60),(17,29)],40,seam=.63)
        skin(k,'torch',[(18,29),(32,54)],40,(.41,.60))
        k.lathe([(32,54),(31,73)],32,ORANGE)
        for i in range(18):
            with k.at(turn=i*20):
                k.box(-1.4,74,32,1.4,83,34,RUBBER,bevel=.6)
        for i in range(7):
            y = i*10-55
            k.lathe([(17,y),(18,y+1),(18,y+6),(17,y+7)],24,RUBBER,cap=False)
        for y,r in ((54,32),(73,33)):
            k.lathe([(31,y),(r,y+1),(r,y+10),(r-1,y+11),(27,y+11)],32,RUBBER,cap=False)
        k.lathe([(8,68),(13,69),(20,74),(27,84),(27,85)],32,'chrome',cap=False)
        k.lathe([(8,68),(8,83),(6,87)],24,CREAM)
        k.tube([(0,13,18),(0,29,18)],6,RUBBER,12)
        k.tube([(0,21,22),(0,29,22)],4,ORANGE,12)


def stand(k):
    k.box(-.17,0,-.128,.17,.033,.128,OAK,bevel=.007)
    for s in (-1,1):
        k.bars((s*.127,.024,-.112),(0,.221,-.112),.035,INK,.032,caps=True)
    k.tube([(0,.22,-.132),(0,.22,.1)],.023,SILVER,18)
    k.tube([(.13,.027,-.108),(.172,.13,-.108),(.172,.13,-.066)],.012,BRASS,12)
    k.tube([(.172,.13,-.11),(.207,.171,-.11)],.012,RED,12)
    k.box(.142,.122,-.101,.173,.159,-.076,RUBBER,bevel=.006)
    k.tube([(-.13,.22,.03),(-.162,.135,.036),(-.19,.064,.155),(-.194,.036,.3),
            (-.194,.016,.326),(-.198,-.166,.337)],.004,CREAM,8)


def annulus(k,name,radii,n,strip):
    # Concentric winding on the cheek of the drum. The outer rim is worn brass.
    a = np.linspace(0,math.tau,n+1)
    p = [[(r*math.sin(t),h,r*math.cos(t)) for r,h in radii] for t in a]
    u,v = np.meshgrid(np.linspace(0,1,n+1),np.linspace(*strip,len(radii)),indexing='ij')
    k.sheet(p,'poster',around=True,flip=True,uv=np.stack(uv(name,u,v),-1))


def wheel(k):
    with k.at(tilt=90):
        turns = [(.126,-.082)]
        for y in np.linspace(-.073,.073,9):
            turns.extend([(.13,y-.005),(.13,y+.005),(.126,y+.009)])
        skin(k,'line',turns,48)
        for side in (-1,1):
            with k.at(tilt=(180 if side<0 else 0)):
                k.lathe([(.126,.079),(.127,.08)],40,INK)
                # A closed drum hides its inner hub behind the spokes.
                if side>0:
                    rings = [(.036,.081)]
                    for r in np.linspace(.041,.121,9):
                        rings.extend([(r,.085),(r+.005,.081)])
                    annulus(k,'line',rings,56,(0,1))
                    annulus(k,'brass',[(.153,.0964),(.16,.097),(.179,.0964)],56,(.25,.58))
                    k.lathe([(.15,.088),(.152,.095),(.154,.097)],48,SILVER,cap=False)
                else:
                    k.lathe([(.127,.081),(.127,.082)],32,CREAM)
        for s in (-1,1):
            y = s*.088
            k.lathe([(.153,y-.008),(.18,y-.008),(.184,y-.005),(.184,y+.005),
                     (.18,y+.008),(.153,y+.008),(.153,y-.008)],40,BRASS,cap=False)
            skin(k,'brass',[(.1845,y-.005),(.1845,y+.005)],40,(.24,.31))
            for a in range(0,360,60):
                with k.at(y=y,turn=a):
                    k.box(0,-.006,-.016,.159,.006,.016,BRASS,bevel=.003)
                    k.tube([(.166,.007,0),(.166,.012,0)],.006,SILVER,12)
                    with k.at(.095,.0065,0,tilt=-90):
                        panel(k,'brass',.11,.025,(.32,.3,.7,.47))
            k.lathe([(.04,y-.016),(.043,y),(.04,y+.016)],24,INK)
    k.tube([(0,0,.097),(0,0,.132),(.106,.057,.132)],.012,BRASS,12)
    k.tube([(.106,.057,.125),(.106,.057,.145),(.106,.057,.179),(.106,.057,.195)],
           [.013,.018,.019,.014],OAK,20)
    k.tube([(.106,.057,.195),(.106,.057,.197)],.007,BRASS,12)


def tag(k,i):
    with k.at(tilt=-22):
        k.box(-.055,0,-.005,.055,.172,0,CREAM,bevel=.002)
        with k.at(y=.002,z=.0005):
            panel(k,'cards',.108,.168,((i+.017)/3,.014,(i+.983)/3,.986))
        k.tube([(0,.159,-.008),(0,.16,.002)],.004,BRASS,10)
    k.box(-.062,-.001,-.046,.062,.011,.014,BRASS,bevel=.003)


def fit(old, new):
    new.mkdir(parents=True,exist_ok=True)
    tint = pages(old,new)
    town = Toys(old)
    rows = []
    def put(name, make, part=FIXED, place=0, item='', x=0, y=H, z=-.04):
        k = Kit()
        make(k)
        p,n,m,ao,uv,t = k.arrays()
        ao = lighten(p/M,n,t,ao,.27,ground=False,rays=32,floor=.42)
        pos = (X+z*M,Y+y*M,Z+place+x*M)
        town._mesh('tide_'+name,pos,Ready((p,n,m,ao,uv,t)),0)
        prop = int(town.props.pop()['mesh'])-town.head[3]  # shown with the market, never twice
        assert len(item)<16
        rows.append(ROW.pack(*pos,prop,tint,part,W*M,D*M,item.encode()))
        print(name,prop,len(town.models[-1][2])//3,'triangles')

    put('counter',bench,y=0,z=0)
    for i,(name,make,place) in enumerate([('bottle',bottle,-307),('torch',torch,0),('reel',stand,307)]):
        put(name,make,GOODS,place,name)
        put(name+'_card',lambda k: tag(k,i),CARD,place,name,x=.18,z=.206)
    put('drum',wheel,WHEEL,307,'reel',y=H+.22)
    assert b'SHOP' not in town.sec
    town.order.append((b'SHOP',ROW.size))
    town.sec[b'SHOP'] = b''.join(rows)
    town.collision.append(((X,Z-W*M),(X,Z+W*M),D*M,Y-.07*M,Y+H*M,MATTER['wood']))
    town.save(new)


if __name__ == '__main__':
    fit(*map(Path,sys.argv[1:]))
