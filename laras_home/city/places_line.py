"""run.py places_line OLD NEW [preview]. After places_deep, before deep_join and deep_split."""
import math
from pathlib import Path
import re
import sys

import numpy as np
import kit
import rooms
import lotsof
import places_under as old
import deep_train
from kit import rgb
from room_kit import RoomKit, FRONT, LIT, SHINY
from room_paint import picture, CREAM, GOLD as OCHRE
from things_under import board, MILK, GOLD, STEEL, INK, OAK, JADE, BULB

PLACES = {}
HERE = Path(__file__).resolve()
STOPS = re.findall(r'^\{"([^"]+)",\s*\w+,\s*"(ku_h\d)"', (HERE.parents[2]/'src/city_deep_stops.inl').read_text(), re.M)
NAMES = [q[0].upper() for q in STOPS]
assert len(NAMES) == 6
FRONTS = (18672, 26093, 26776, 25303)
COLOURS = [(109, 34, 28), (22, 91, 87), (23, 52, 78), (47, 57, 63)]
NAVY, RED = (18, 46, 54), (156, 47, 38)


def sign(key, text, bg, face='gill'):
    @picture(key, 736, 100)
    def draw(p):
        p.d.rectangle((0, 0, p.w, p.h), bg)
        p.border(4, CREAM, 2)
        p.words(text, (15, 14, 721, 86), face, CREAM)


for i, name in enumerate(NAMES):
    sign('kl_name'+str(i), name, COLOURS[i-2], ('roman', 'gill', 'caps', 'plain')[i-2])
    sign('kl_next'+str(i), 'NEXT    '+name, (14, 21, 22), 'type')
sign('kl_down', '2    STATION SQUARE    /    STAIRS', NAVY)
sign('kl_up', '1    DOCKLANDS    /    WAY OUT', NAVY)


@picture('kl_map', 1000, 338)
@picture('kl_strip', 1000, 130)
def route(p):
    tall = p.h > 150
    p.d.rectangle((0, 0, p.w, p.h), CREAM)
    p.border(4, NAVY, 3)
    y = 164 if tall else 49
    if tall:
        p.words('K I N G S M E R E     /     L A N T E R N    L I N E', (55, 20, 945, 73), 'caps', NAVY)
        p.words('FIRST   05.30        SINGLE   45p        GATES CLOSE   22.00', (60, 275, 940, 314), 'gill', RED)
    grey = (108, 111, 107)
    p.d.line((24, y, 976, y), grey, 6)
    p.d.line((105, y, 895, y), RED, 11)
    for x, name in [(105, 'ROOK VALE'), (895, 'MERE DOWNS')]:
        p.words(name, (x-82, y-38, x+82, y-15), 'plain', grey)
    for n, name in enumerate(NAMES):
        x = 105+n*158
        p.d.regular_polygon((x, y, 13), 6, fill=NAVY)
        p.d.ellipse((x-5, y-5, x+5, y+5), CREAM)
        p.words(name.replace(' ', '\n'), (x-77, y+19, x+77, y+73), 'plain', NAVY)


@picture('kl_hours',352,372)
def hours(p):
    p.cloudy((38,51,48),.29,11)
    p.words('TRAIN SERVICE',(20,26,332,77),'print',CREAM)
    p.d.line((25,85,326,90),CREAM,2)
    p.words('First  05.30\nGates  22.00\n\n45p   single',(24,112,328,271),'hand',CREAM)
    p.words('Keep your ticket',(18,303,334,352),'print',OCHRE)


@picture('kl_board', 1000, 230)
def departures(p):
    p.d.rectangle((0, 0, 1000, 230), (10, 17, 18))
    for i, title in enumerate(['1   DOCKLANDS', '2   STATION SQUARE']):
        y = 12+i*110
        p.words(title, (20, y, 980, y+49), 'type', OCHRE, align='left')
        p.words('  /  '.join(NAMES[::-1] if i else NAMES), (20, y+59, 980, y+90), 'narrow', CREAM)


def hall(n, site):
    k = old.hall(n%2, site)
    # The office and the doorways are in the same places throughout the line.
    swap = {'ku_head0':'kl_name'+str(n), 'ku_head1':'kl_name'+str(n), 'ku_map':'kl_map','ku_chalk':'kl_hours'}
    for tag in k.tag:
        if tag['pic']:
            kind, name = tag['pic']
            tag['pic'] = kind, swap.get(name, name)
            if kind == 'tile' and name in ('ku_ivory','ku_wine','ku_jade'):
                if n == 3:
                    tag['tint'] = rgb(223, 248, 246)
                elif n == 4:
                    tag['pic'] = kind, 'ku_ivory'
                elif n == 5:
                    tag.update(pic=None, mat=rooms.mat('granite'), tint=rgb(176, 180, 180))
        elif n>=4 and tag['tint']==old.TRIM[n%2][1]:
            tag['tint']=rgb(26,53,82) if n==4 else rgb(56,70,77)
        elif tag['tint'] == GOLD[1] and n >= 4:
            tag['tint'] = STEEL[1]
    for i, (name, p, r) in enumerate(k.uses):
        if name.startswith('lift_'):
            name = 'lift_kd_'+('south','sea','ocean','dock')[n-2]
        if name == 'ku_check':
            p = (-.46, 1, -4.22)  # where the ticket is shown, clear of the brass gate
        k.uses[i] = name, p, r
    with k.of(group=FRONT):
        board(k, 'kl_name'+str(n), 0, 2.94, .148, 6, .55, edge=GOLD if n<4 else STEEL)
    board(k, 'kl_board', 3.8, 2.75, -7.06, 2.7, .65)
    if n==4:
        for r in (1.03,1.28,1.45):
            k.tube([(r*math.cos(t),3.31,-3.21+.64*r*math.sin(t)) for t in np.linspace(0,math.tau,65)],.036,STEEL)
        for x in (-1.28,1.28):
            k.tube([(x,3.31,-3.21),(x,3.62,-3.21)],.038,STEEL)
        k.lathe([(1.08,3.32),(1.12,3.55)],48,BULB,(0,0,-3.21),ao=.42)
        k.lamp(0,3.06,-3.21,(1.45,1.52,1.4),.71)
    if n == 2:
        # A shallow leaded glass crown, inset between the two joists.
        with k.at(0, 3.04, -3.13):
            def glass(a, t):
                return (1.16*math.cos(a)*math.cos(t), .39*math.sin(t), 1.16*math.sin(a)*math.cos(t))
            for i in range(16):
                a, b = i*math.pi/8, (i+1)*math.pi/8
                ts = np.linspace(0, 1.5, 6)
                for u, v in zip(ts, ts[1:]):
                    k.poly([glass(a,u), glass(b,u), glass(b,v), glass(a,v)], ('gloss', rgb(141, 201, 201) if i%2 else rgb(239, 212, 147), LIT))
                k.tube([glass(a,t) for t in ts], .022, INK)
            for t in (0, .6, 1.16, 1.5):
                k.tube([glass(a,t) for a in np.linspace(0, 2*math.pi, 33)], .029, GOLD)
            k.lamp(0,-.24,0,(1.4,1.76,1.85),.45)
    for side in ('left', 'right'):
        with k.against(side):
            if n == 2:
                for x in (-2.7, 0, 2.7):
                    k.lathe([(.18,0),(.18,.34),(.11,.42),(.086,2.46),(.18,2.57),(.21,2.73)],12,JADE,(x,0,.04))
                    k.tube([(x+1.35*math.cos(t),2.61+.74*math.sin(t),.13) for t in np.linspace(0,math.pi,25)],.05,GOLD)
            if n == 3:
                for x in (-3,-1.5,0,1.5):
                    for j in range(3):
                        k.tube([(x+t,2.69-.31*math.sin(t*math.pi/1.5)+.024*math.sin(36*t+j*2),
                                 .13+.024*math.cos(36*t+j*2)) for t in np.linspace(0,1.5,65)],.023,OAK)
                    with k.at(x, 2.73, .16):
                        for a in range(-60,61,12):
                            with k.at(roll=a):
                                k.tube([(0,0,0),(0,.23,.05),(.005,.36,0)],.034,MILK if a%24 else GOLD,7)
            if n == 4:
                for y in (.31,.4,2.5,2.59,2.73):
                    k.tube([(x,y,.11+.46*(abs(x)/4.28)**8) for x in np.linspace(-4.28,4.28,32)],.028,STEEL)
                for x in (-2.9,0,2.9):
                    k.lathe([(.18,.03),(.18,.59),(.157,.65),(.157,2.91),(.2,3.04),(.2,3.46)],20,MILK,(x,0,.03))
                    for y in (.66,.76,2.75,2.85):
                        k.lathe([(.169,y),(.169,y+.042)],20,STEEL,(x,0,.03))
                    k.tube([(x,.82,.18),(x,2.69,.18)],.058,BULB)
                k.letters('1934',0,3.06,.25,.22,STEEL,wide=1.1)
            if n == 5:
                for x in (-3,0,3):
                    k.box(x-.08,0,0,x+.08,3.57,.2,INK)
                    k.box(x-.16,0,.19,x+.16,3.57,.23,STEEL)
                    for y in np.arange(.16,3.42,.29):
                        for s in (-1,1):
                            k.box(x+s*.095-.02,y,.23,x+s*.095+.02,y+.04,.26,INK)
                    for s in (-1,1):
                        k.tube([(x,2.44,.15),(x+.97*s,3.47,.15)],.081,INK,6)
    return k


def back():
    """High Street's second bore, one spiral flight under the original."""
    k = old.deep_room(64, 11, 6)
    with k.papered('kd_t_pavers', 1.88):
        k.floor(-32,-7.4,32,-.35,0,None)
    k.solid(-32,-10.8,32,-7.4,-1,3.9,True)
    with k.at(z=-9.1):
        deep_train.rails(k,32,False)
    with k.at(0,0,-7.4,turn=180):
        deep_train.kerb(k)
    k.floor(-32,-7.19,32,-7.08,.006,GOLD)
    k.mark('track_1',0,0,-9.1,-90)
    k.mark('edge_1',-32,0,-7.4)
    k.mark('edge_1b',32,0,-7.4)
    with k.at(z=-.35,turn=180):
        old.band(k,0,-32,32,2.61)
        from room_parts import plain_door
        plain_door(k,17.8,OAK,w=1.23)
        board(k,'kl_up',17.8,2.34,.09,2.9,.39)
        k.use('ku_over',17.8,1,.13,1.48)
        for x in (-27,-12,5,25):
            board(k,'ku_0',x,1.77,.09,3.96,.61)
            board(k,'kl_map',x,1.05,.09,2.54,.84)
    with k.at(z=-11.35):
        k.rect(-32,-1,32,.04,0,INK)
        k.floor(-32,0,32,.56,-.815,INK)
        old.band(k,0,-32,32,2.61)
        for x in (-27,-18,-9,0,9,18,27):
            board(k,'ku_0',x,1.68,.07,3.1,.55)
            for y in (.28,.39,.52):
                k.tube([(x-4.5,y,.085),(x,y-.077,.085),(x+4.5,y,.085)],.029,INK)
        for x in range(-31,32,3):
            k.box(x-.04,-.82,0,x+.04,2.61,.06,STEEL)
    for x in (-28,-22,-12,-5,4,12,22,28):
        old.bench(k,x,-.5)
        for a in (-.84,0,.84):
            k.mark('sit_'+str(len(k.seats)),x+a,0,-.83,180)
            k.seat('bench',x+a,-.83,way=(x+a,-1.62))
    for x in (-26,-22,-1,8,15,29):
        with k.at(x,0,-.39,turn=180):
            board(k,'ku_art'+str(int(x>0)),0,1.62,.08,1.14,1.66,edge=OAK)
    def arc(x,t):
        return x, 2.61+3.31*math.sin(t), -5.85+5.5*math.cos(t)
    ts = np.linspace(0,math.pi,33)
    with k.papered('ku_ivory',1.32):
        for a,b in zip(ts,ts[1:]):
            k.poly([arc(-32,a),arc(-32,b),arc(32,b),arc(32,a)],None)
    for x in range(-30,32,4):
        k.tube([arc(x,t) for t in ts],.08,INK)
        k.tube([(x,3.5,-5.85),arc(x,math.pi/2)],.035,STEEL)
        old.tube(k,x,3.45,-5.85,2.5)
        k.lamp(x,2.39,-1.59,(1.7,1.38,1.12),.28)
    for s in (-1,1):
        with k.at(s*32,0,-5.85,turn=-90*s):
            # An open mouth, as at High Street above.
            mouth = [(-3.25+1.9*math.cos(t),2.04+1.9*math.sin(t)) for t in np.linspace(math.pi,0,25)]
            outline = [(-1.35,-.96),(5.5,-.96),(5.5,6),(-5.5,6),(-5.5,-.96),(-5.15,-.96)]+mouth
            with k.papered('ku_ivory',1.32):
                k.poly([(x*s,y,-.1) for x,y in outline[::s]],None)
            k.tube([(x*s,y,-.06) for x,y in [(-5.15,-.96)]+mouth+[(-1.35,-.96)]],.113,INK,8)
        for j in range(7):
            k.put('kd_t_tunnel',s*(38+12*j),0,-9.1)
        with k.at(116*s,0,-9.1,turn=-90*s):
            k.put('kd_t_end',0,0,0)
        for j in range(22):
            k.mark('stand_'+str(j+(22 if s>0 else 0)),(j-10.5)*2.76,0,-3.8+1.27*s,180+j%5*7)
    return k


def models():
    # The train of midnight after it was brought home. The rest of its stock is in the file already.
    things = {n:k for n,k in deep_train.models().items() if n.startswith('kd_glad_')}
    def make(name):
        things[name] = k = RoomKit(None)
        return k
    for i in range(6):
        # The light sits on the enamel dot above the name.
        k = make('kd_next'+str(i))
        board(k,'kl_strip',0,0,0,1.492,.176,flags=LIT)
        x = (105+i*158-500)*.001492
        k.box(x-.023,-.001,.003,x+.023,.044,.012,BULB)
        board(k,'kl_next'+str(i),1.55,0,0,1.38,.174,flags=LIT)
    for name, art in [('kd_lmap','kl_map'), ('kd_lboard','kl_board'), ('kd_lstrip','kl_strip'), ('kd_lhours','kl_hours')]:
        k = make(name)
        k.picture(art,-.5,-.5,.5,.5,0)
    k = make('kd_cross')
    board(k,'kl_down',0,0,0,2.04,.38)
    for i in range(2):
        k = make('kd_routes'+str(i))
        board(k,'kl_strip',0,0,0,4.56,.61,flags=LIT)
        board(k,'kl_name'+str(0 if i else 5),0,.56,0,3.1,.42,flags=LIT)
        for x in (-1.42,1.42):
            k.tube([(x,-.29,-.06),(x,5.2,-.06)],.03,INK)
    k = make('kd_creel')
    k.lathe([(.157,.01),(.192,.28),(.198,.32),(.17,.345),(.03,.35)],12,OAK)
    for y in np.arange(.048,.31,.04):
        k.lathe([(.169+y*.1,y),(.169+y*.1,y+.012)],12,GOLD)
    for s in (-1,1):
        k.tube([(.09*s,.05,0),(.14*s,1.47,.04),(.18*s,2.07,.08)],.012,INK)
        k.tube([(.09*s,.04,0),(.11*s,.51,.018)],.028,OAK)
    k = make('kd_drips')
    for i in range(16):
        x,z = .27*math.sin(4*i), .28*math.cos(7*i)
        r = .012+.006*(i%5)
        k.floor(x-r,z-r,x+r,z+r,.013,('gloss',rgb(47,94,90),SHINY))
    k = make('kd_tide')
    deep_train.passing(k)
    for x in (-5,0,5):
        with k.at(x,1.45,.22):
            for j in range(12):
                y = -.99+.18*j
                w = math.sqrt(1.21-y*y)
                k.rect(-w,y-.091,w,y+.091,0,('gloss',rgb(17+3*j,77+9*j,69+8*j),LIT))
            k.tube([(1.08*math.sin(a),1.08*math.cos(a),.05) for a in np.linspace(0,math.tau,41)],.093,GOLD)
            for j in range(5):
                a = -.57+.22*j
                k.tube([(a,.95,.019),(a-.28,.06,.019)],.027,('gloss',rgb(116,192,159),LIT))
    k = make('kd_bricks')
    deep_train.passing(k)
    for x in np.arange(-7.8,7.8,1.95):
        k.box(x,-.9,.18,x+.12,4.1,.27,('brick_red',rgb(149,87,63)))
    return things


def refit(src, dst, mode='full'):
    src, dst = Path(src), Path(dst)
    if src.resolve() == dst.resolve():
        raise ValueError('Give the refit its own folder')
    dst.mkdir(parents=True, exist_ok=True)
    kit.CACHE = dst.parent/'cache'
    kit.CACHE.mkdir(exist_ok=True)
    town = lotsof.Town(src/'city.trc')
    existing = town.get(b'ROOM', rooms.ROW)
    lots = {q.front:q for q in town.lots() if q.front in FRONTS}
    rows, builds, above = [], {}, []
    for n, front in enumerate(FRONTS,2):
        q = lots[front]
        assert front not in existing['front'] and q.low < q.base+100 and all(t.startswith('shop') for t in q.names)
        _, s, mid, floor = rooms.site(town,q,dict(size=(10.5,8.6,3)))
        assert s.w >= 10.49 and s.d >= 8.59
        s.door = 0.
        f = rooms.Frame(q,mid,floor)
        name = STOPS[n][1]
        k = builds[name] = hall(n,s)
        rooms.front_shade(k)
        above.append((q,s,f,k))
        print(name, f(0,0,0), q.d, sum(len(t) for *_,t in k.parts), flush=True)
        rows.append((name.encode(), f(0,0,0), q.d, s.w,s.d,3.62,front,q.cell,len(q.names),-1,0,6,0,0,-1))
    rooms.carve(town,above)
    if b'kd_high' in existing['name']:
        high = next(r for r in existing if r['name']==b'kd_high')
        lot = q._replace(a=high['o'][[0,2]].astype(float)/lotsof.S,d=high['along'],prism=-1,low=-30000)
        f = rooms.Frame(lot,0,high['o'][1]-8.64*kit.M)
        k = builds['kd_back'] = back()
        rows.append((b'kd_back',f(0,0,0),f.a,64,11,6,0,0,0,-1,999,6,0,0,-1))
        h, surface = town.sec[b'HGHT'],town.sec[b'SURF']
        rooms.carve(town,[(lot,k.site,f,k)])
        town.sec[b'HGHT'],town.sec[b'SURF'] = h,surface
    town.put(b'ROOM',np.concatenate([existing,np.array(rows,rooms.ROW)]))
    town.write(dst/'city.trc')
    del town
    train = deep_train.models()
    stuff = {n:[(t,p,m,tri,uv,ao) for t,p,m,ao,uv,tri in train[n].pieces()] for n in ('kd_t_tunnel','kd_t_end')}
    def pack(name,k,out):
        for j,m in enumerate(out['MODL']):                    # the tunnel is one of the models the file has already
            if bytes(m['name']).decode() in stuff:
                out['models'].setdefault(bytes(m['name']).decode(),j)
        rooms.SIDE = 256 if mode=='preview' else 512
        light = rooms.bake(name,k,k.site,stuff,True,print)
        if rooms.SIDE == 256:
            light.pics = [q.repeat(2,0).repeat(2,1) for q in light.pics]
        rooms.SIDE = 512
        rooms.pack(name,dict(kind='works',hours=[(0,28)]*7),k,k.site,light,{},out)
    old.append(src/'rooms.trr',dst/'rooms.trr',builds,models(),HERE.with_name('rooms_words_line.txt').read_text(encoding='utf8'),pack)


if __name__ == '__main__':
    refit(*sys.argv[1:])
