"""Small things on the walk, in the same local frame as their moving parts."""
from math import pi
import numpy as np
from mesh import MAT
from close_coal import coal
from close_parcels import paper_stack, parcels, folding
from fit_j_close_tex import uv as strip
from close_extra import extras
from close_stock import X, Y, Z, red, cream, green, zinc, iron, gold, cord, oak, head, rgb, unit, stock
from close_finish import blind, cases, pallet, petals, ironwork

from close_sacks import loaded, post, stack, is_load
blue = 'cloth', rgb(51, 90, 119)


def ticket(m, corners, number):
    # Existing market picture. The evening paper, oranges, today's baking.
    x, y = 128*(number%8), 768+84*(number//8)
    u, v, a, b = (x+3)/1024, 1-(y+81)/1024, (x+125)/1024, 1-(y+3)/1024
    m.quads([corners], m.paper, uv=[(u,v), (a,v), (a,b), (u,b)], two=True)


def pail(m, base, r, h, fine, paint='alu', bail=True, bottom=.78):
    n = 32 if fine else 12
    profile = [(bottom*.94, 0), (bottom, .024), (bottom, .076), (bottom*.986, .088),
               (.945, .87), (.958, .94), (.995, .951), (1, .986), (.98, 1), (.919, .997),
               (.91, .96), (.902, .88), (bottom-.05, .095), (.04, .095)]
    if not fine:
        profile = [(bottom, 0), (1, 1), (.914, 1), (bottom-.06, .08), (.02, .08)]
    m.lathe(np.array(profile)*[r,h], n, paint, base)
    if fine:
        m.lathe(np.array([(.916, .696), (.94, .706), (.94, .723), (.916, .735)])*[r,h],
                n, zinc, base, cap=False)
        if paint == zinc and h > .28:
            m.lathe(np.array([(.895,.81), (.909,.855)])*[r,h], n, 'soil', base, ao=.73)
        else:
            m.lathe(np.array([(bottom-.065,.091), (bottom-.052,.097)])*[r,h], n, 'rust', base, ao=.51)
    if bail:
        a = np.linspace(0, pi, 15 if fine else 5)
        y = h*.825
        u = base+Y*y
        m.tube(u+.96*r*np.cos(a[:,None])*X+(1.01 if paint==red else 1.15)*r*np.sin(a[:,None])*Y, r*.04, 'steel', 8)
        for s in (-1, 1):
            head(m, u+X*s*r*.949, X*s, .103*r, iron)


def line(m, a, b, r, fine, paint=cord, turns=7):
    f = unit(b-a)
    x = unit(np.cross(f, Y if abs(f[1]) < .9 else X))
    z = np.cross(f, x)
    if not fine:
        m.tube([a,b], r, paint, 8)
        return
    u = np.linspace(0, 1, turns*3+1)[:,None]
    t = np.linspace(0, 2*pi, 16)[None,:]+u*(turns*2*pi/3)
    lay = .926+.074*np.cos(3*t-u*turns*2*pi)
    g = a+u[...,None]*(b-a)+r*lay[...,None]*(np.cos(t)[...,None]*x+np.sin(t)[...,None]*z)
    tex = strip('rope',np.stack(np.broadcast_arrays(u,.05+np.linspace(0,.085,16)[None,:]),-1))
    m.sheet(g,'poster' if m.pages else paint,flip=True,along=True,
            ao=.4+.58*(lay-.85)/.15,uv=tex if m.pages else None)
    for q, d in ((a, f), (b, -f)):
        m.tube(q+np.array([0, .7, 1.8, 2.8])[:,None]*r*d, r*np.array([.98, 1.01, 1.01, .96]), cream, 10)


def watch(s):
    m = s.m
    for ids in s.groups:
        q = s.p[s.t[ids]].reshape(-1, 3)
        if q[:,0].min()>81.38 and q[:,0].max()<81.64 and q[:,1].min()>23.66:
            s.omit(ids)
    p = np.array([81.52, 23.67, -1.64])
    n = 24 if s.fine else 12
    m.lathe([(.073,0),(.081,.01),(.081,.302),(.079,.318),(.06,.346),(.054,.36)], n, red, p)
    m.lathe([(.059,.346),(.066,.355),(.066,.418),(.058,.43)], n, 'steel', p)
    if s.fine:
        for h in (.018, .282, .369):
            r = .085 if h<.3 else .069
            m.lathe([(r,h),(r,h+.013)], n, zinc, p, cap=False)
        for z in (-3.07,3.07):
            for x in np.arange(-34,81,7.5):
                for dz in (-.28,.28):
                    head(m, np.array([x, 23.651, z+dz]), Y, .038, iron, 6)


def roof(s):
    m, name, fine = s.m, s.name, s.fine
    paper_stack(s)
    cups = []
    if name.startswith('way_steam'):
        for ids in s.groups:
            if len(ids)==43:
                q = s.p[s.t[ids]].reshape(-1,3)
                cups.append(q.min(0)+np.ptp(q,0)/2)
    for ids in s.groups:
        if not s.used[ids].all():
            continue
        u = np.unique(s.t[ids])
        q = s.p[u]
        span = np.ptp(q, 0)
        c = q.min(0)+span*.5
        mat = int(s.v['m'][u[0]])
        if name.startswith('way_post') and mat == 53 and abs(span[0]-.46)<.018 and c[1]>.29:
            s.omit(ids)
            if span[1]>.6:
                seed = c[0]*13+c[2]*5
                loaded(m,c-Y*c[1],.226,.644+.015*np.sin(seed),seed,post,1440 if fine else 180,
                       fill=.921+.077*np.sin(seed),slump=.29,lean=.48,twist=.54*np.cos(seed),
                       pleats=12+int(abs(seed))%5,label=ticket)
        if name.startswith(('way_buoy','way_sail')) and mat==53 and abs(span[1]-.26)<.006 and len(ids)>34:
            s.omit(ids)
            p = c-Y*c[1]
            col = ('cloth',rgb(213,196,152) if s.v['uv'][u[0],0]>50000 else rgb(167,60,36))
            n = 22 if fine else 10
            m.lathe([(.077,0), (.099,.018), (.11,.072), (.111,.14), (.105,.197),
                     (.087,.232), (.023,.25)], n, col, p)
            if fine:
                m.lathe([(.111,.087),(.113,.091),(.113,.113),(.111,.12)], n, cord, p, cap=False)
                m.tube([p+Y*.248+X*.014,p+Y*.263,p+Y*.248-X*.014],.006,iron)
        if name.startswith(('way_flowers','way_tide')) and mat==19 and abs(span[1]-(.31 if 'flowers' in name else .24))<.006:
            s.omit(ids)
            pail(m, c-c[1]*Y, .204 if 'flowers' in name else .133, span[1], fine, zinc, False)
        if name.startswith('way_steam') and abs(span[1]-.114)<.004 and mat==53 and len(ids)>20:
            s.omit(ids)
            p = c-c[1]*Y
            m.lathe([(.044,.006),(.053,.011),(.059,.109),(.058,.124),(.053,.125),(.051,.116)],
                    28 if fine else 12, ('cloth',rgb(232,220,190)), p, cap=False)
        if len(ids)==8 and mat==53 and cups:
            close = min(cups,key=lambda x:np.linalg.norm(x-c))
            if np.linalg.norm(c-close)<.12:
                s.omit(ids)
        if len(ids)==43 and cups:
            other = max(cups,key=lambda x:np.linalg.norm(x-c))
            d = unit(np.cross(Y,c-other))
            # Find the outside from the narrow uprights of the old handle.
            choices = [s.p[s.t[a]].mean((0,1)) for a in s.groups if len(a)==8
                       and .04<np.ptp(s.p[s.t[a]][:,:,1])<.054]
            if choices:
                delta = min(choices,key=lambda x:np.linalg.norm(x-c))-c
                if delta@d<0:
                    d = -d
            t = np.linspace(-1.96,1.96,13 if fine else 6)[:,None]
            m.tube(c+.063*d+.033*np.cos(t)*d+.033*np.sin(t)*Y,.008,('cloth',rgb(224,207,173)),8)
        if name.startswith('way_steam') and len(ids)==36 and span[1]>.30 and span.max()>2:
            axis = np.linalg.svd(q-c,full_matrices=False)[2][0]
            for sign in (-1,1):
                end = c+axis*sign*.5*np.ptp((q-c)@axis)
                m.tube([end,end-axis*sign*.061],.183,iron,18)

def wheel(m, c, r, depth, fine, paint, axle):
    n = 32 if fine else 12
    with m.at(*c, tilt=90):
        profile = [(.37,-1),(.87,-1),(.967,-.88),(1,-.63),(1,.63),(.967,.88),(.87,1),(.37,1)]
        if not fine:
            profile = [(.94,-1),(1,-.7),(1,.7),(.94,1)]
        m.lathe(np.array(profile)*[r, depth], n, paint)
        if not fine:
            m.poly([(.94*r*np.cos(a), -depth, .94*r*np.sin(a)) for a in np.arange(n)*2*pi/n], paint)
        m.lathe([(.38*r,-axle),(.42*r,-depth*.85),(.42*r,depth*.85),(.38*r,axle)], n//2, zinc)
        m.poly([(.38*r*np.cos(a), -axle, .38*r*np.sin(a)) for a in np.arange(n)*2*pi/n], zinc)
        if fine:
            for j in (-1, 1):
                head(m, j*Y*axle, j*Y, min(.018,r*.18), iron, 10)


def wheels(s):
    m, name, fine = s.m, s.name, s.fine
    cart = name == 'joy_st_cart'
    tub = name == 'quay_dq_tub0_0'
    for ids in s.groups:
        q = s.p[s.t[ids]].reshape(-1,3)
        at = q.mean(0)
        if cart and at[1]<.26 or tub and at[1]<-.59 or name=='quay_dq_trolley_0' and at[1]>.04:
            s.omit(ids)
        if tub and len(ids)==12 and -.11<at[1]<0:
            s.omit(ids)
    for j in (-1, 1):
        for k in (-1, 1):
            if cart:
                wheel(m, np.array([.79*j,.19,.48*k]), .19,.06, fine, 'rubber', .08)
            elif tub:
                wheel(m, np.array([.9*j,-.68,.44*k]), .215,.07, fine, iron,.076)
            else:
                wheel(m, np.array([j,.11,2.84*k]), .37,.116, fine, 'steel', .119)
        if tub and fine:
            m.bars((-1.35,-.118,.726*j), (1.35,-.118,.726*j), .054, iron,.073,caps=True)
            for x in np.linspace(-1.28,1.28,11):
                head(m, np.array([x,-.119,j*.753]), Z*j,.022,zinc)
    if tub:
        coal(s)
    if cart:
        parcels(s,ticket)


def washer(s):
    s.replace()
    m, fine = s.m, s.fine
    # A stave lining, four hoops, two sling eyes. Leave the centre open.
    n = 32 if fine else 16
    m.lathe([(.494,0),(.501,.021),(.657,.447),(.65,.47),(.616,.47),(.479,.075),(.01,.075)],
            n, oak[1])
    if fine:
        for i in range(20):
            with m.at(turn=18*i):
                m.quads([[(-.003,.014,.501),(.003,.014,.501),(.005,.45,.66),(-.005,.45,.66)]],
                        ('oak',rgb(112,81,61)),ao=.72)
    for y in (.09,.24,.39,.46):
        r = .51+y*.35
        m.lathe([(r-.01,y-.016),(r+.002,y-.009),(r+.003,y+.013),(r-.01,y+.016)] if fine
                else [(r,y-.016),(r,y+.016)], n, gold, cap=False)
        if fine:
            for a in np.arange(6)*pi/3:
                axis = X*np.cos(a)+Z*np.sin(a)
                head(m, Y*y+axis*(r+.003), axis, .010, zinc, 5)
    for d in (-1,1):
        m.tube([(.61*d,.4,0),(.55*d,.502,0),(0,1.32,0)],.021,iron,10)
        head(m, .637*d*X+.403*Y, d*X, .026, iron)


def roller(s):
    m, fine = s.m, s.fine
    if s.name == 'sea_roller':
        s.replace()
        wheel(m, Y*.257, .252,.58, fine,green,.59)
    else:
        for ids in s.groups:
            if len(ids)>30:
                s.omit(ids)
        wheel(m, X*0,.138,.392, fine,iron,.398)


def citrus(s):
    from market_paint import uv
    s.replace()
    m = s.m
    apple = s.name != 'keep_orange'
    lo, hi = s.p.min(0), s.p.max(0)
    r = .5*(hi[0]-lo[0])
    h = (hi[1]-lo[1])*(.98 if not apple else .94)
    n = 32 if s.fine else 12
    t = np.linspace(0, 2*pi, n+1)[:,None]
    v = np.linspace(-pi/2,pi/2,15 if s.fine else 7)[None,:]
    b = np.cos(v)*r*(1+.026*np.cos(5*t)*np.sin(v)**4+(.08 if apple else 0)*np.sin(v))
    g = np.stack([b*np.cos(t), h*(.445+.51*np.sin(v)-.065*np.sin(v)**17)+0*t, -b*np.sin(t)], -1)
    g += (hi+lo)/2-Y*(hi[1]-lo[1])/2
    a, d, e, f = uv('skins', 0 if apple else 2, 4)
    tex = np.stack(np.broadcast_arrays(a+(e-a)*t/(2*pi), d+(f-d)*(v/pi+.5)), -1)
    m.sheet(g, 'goods', around=True, uv=tex, ao=.83+.13*np.cos(v)+0*t)
    p = g[0,-1]
    m.tube([p-.06*h*Y,p+.12*h*Y+.077*r*X],.057*r, oak[0],9)
    if s.fine:
        m.quads([[p+.095*h*Y,p+.18*h*Y+.31*r*X-.16*r*Z,p+.17*h*Y+.66*r*X,
                  p+.14*h*Y+.31*r*X+.18*r*Z]], green,two=True)


def linen(s):
    # A soft parcel pressed flat by its neighbours. Ease the centre of
    # each side outwards and draw in the corners under the binding.
    m = s.m
    for i, ids in enumerate(s.groups):
        if len(ids)!=44:
            continue
        q = s.p[s.t[ids]].reshape(-1,3)
        size = np.ptp(q,0)
        if not (.14<size[1]<.31 and .29<size[0]<1 and size[2]>.3):
            continue
        s.omit(ids)
        p = q.min(0)+size/2
        count = (14 if s.limit>1500 else 12) if s.fine else 8
        a = np.linspace(0,2*pi,count+1)[:,None]
        z = np.array([-.99,-.35,.38,.87,1]) if count>12 else np.array([-.98,.35,1])
        d = np.array([.82,1,.976,.82,.5]) if count>12 else np.array([.91,1,.69])
        wave = .034*np.cos(5*a+i+z*1.4)
        def curve(u):
            return np.sign(u)*abs(u)**.51
        g = p+.496*size*np.stack([curve(np.cos(a))*(d+wave), z+wave,
                                   -curve(np.sin(a))*(d+wave)], -1)
        col = (cream, ('fabric',rgb(207,184,150)), ('fabric',rgb(239,232,206)))[i%3]
        col = ('cloth', col[1])
        tex = strip('linen',np.stack(np.broadcast_arrays(a/(2*pi),.5-.49*z),-1))
        m.sheet(g,'poster' if m.pages else col,around=True,ao=.81+.16*z+.055*np.cos(a*5+i),
                uv=tex if m.pages else None)
        m.poly(g[:-1,-1],col)
        if count>12:
            m.tube(g[:-1,2].tolist()+[g[0,2]], .004, cord, 3, cap=False,closed=True)

def sling(s):
    p, m = s.p, s.m
    s.replace()
    y = p[:,1].min()+.035
    line(m, Y*y, Y*0, .022, s.fine, turns=9)
    m.tube([Y*y-X*.53,Y*y+X*.53],.036,'chrome',20)
    for d in (-1,1):
        a = Y*y+d*X*.28
        m.tube([a,a+.21*d*X],.04,iron,14)
        m.tube([a,a+.021*d*X],.045,gold,14)


def flowerpot(s):
    for ids in s.groups:
        q = s.p[s.t[ids]].reshape(-1,3)
        span = np.ptp(q,0)
        if len(ids) not in (34,70) or span[0]<.20:
            continue
        s.omit(ids)
        c = q.min(0)+span/2
        pail(s.m, c-Y*span[1]/2, span[0]/2, span[1], s.fine, ('metal',rgb(139,72,47)),False,.57)


def bow(s):
    # Follow the existing print and metal hems through the same shallow bend.
    q = s.p
    if s.name == 'keep_banner':
        q[:,2] += .016*np.sin(q[:,0]*.84)*np.cos(q[:,1]*.47)
        s.v['m'][s.v['m']==53] = 40
        for y in ((-2.5,2.5) if s.fine else ()):
            x = np.linspace(-9,9,28)
            s.m.tube(np.stack([x,x*0+y,.036+x*0],1),.02, cream,6)
    elif s.name.startswith('sea_chairs'):
        for ids in s.groups:
            u = np.unique(s.t[ids])
            if len(ids)!=36:
                continue
            s.omit(ids)
            for i, paint in enumerate((red,cream,blue)):
                x,y = np.meshgrid(np.linspace(0,1,9 if s.fine else 3),np.linspace(.06,1.18,6 if s.fine else 2),indexing='ij')
                z = 1.1+.014*np.sin(x*3*pi)*np.sin(y*2.5)
                g = np.stack([-.9+i*.6+.6*x,y-.012*np.sin(pi*x),z],-1)
                s.m.sheet(g,('cloth',paint[1]),two=True,ao=.86+.14*np.sin(pi*x))
    else:
        x, z = q[:,0], q[:,2]
        weight = np.cos(pi*(x-x.mean())/max(.1,np.ptp(x)))*np.cos(pi*(z-z.mean())/max(.1,np.ptp(z)))
        u = np.isin(s.v['m'], [40,63])
        q[u,1] -= (.013+.004*np.cos(x[u]*11))*weight[u]
        s.v['ao'][u] = np.rint(s.v['ao'][u]*(.93-.07*np.cos(x[u]*14)))


def detail(s):
    m, n, fine = s.m, s.name, s.fine
    if n.startswith('estate_sheets') or n in ('street_loose_bundle','keep_towel','joy_st_sheets','quay_dq_bales0_0'):
        folding(s)
    elif n=='wagon_coal':
        coal(s)
    elif n=='quay_dq_screen_2':
        coal(s,True)
    elif n=='quay_dq_trolley_1':
        watch(s)
    elif n.startswith('way_'):
        roof(s)
        if n.startswith('way_flowers'):
            petals(s)
    elif n in ('old_weigh','old_snug'):
        blind(s)
    elif n in ('crate','grip_crate_0'):
        cases(s)
    elif n=='joy_old_pallet_0':
        pallet(s)
    elif n in ('quay_dq_trolley_0','joy_st_cart','quay_dq_tub0_0'):
        wheels(s)
    elif n.startswith('keep_cord'):
        s.replace()
        line(m,-5*Y,5*Y,s.p[:,0].max(),fine, iron, 11)
    elif n in ('keep_roller','sea_roller'):
        roller(s)
    elif n.startswith(('joy_park_rope','joy_old_block_','joy_sea_sling','joy_fill_sling')):
        sling(s)
    elif n in ('keep_banner','quay_dq_slings_1','joy_linen_roof_0','joy_sea_sail_0') or n.startswith(('sea_chairs','joy_sea_canvas')):
        bow(s)
    elif n=='lure_crate' and fine:
        for d in (-1,1):
            with m.at(0,.1,.852*d,turn=90-90*d):
                m.letters('QUAY',0,-.096,.001,.19,iron,wide=.58,lift=.002,deep=.002)
    elif n in ('joy_larch_basket_0','sea_sea_linen'):
        linen(s)
    elif n=='joy_old_casks_1':
        s.replace()
        for ids in s.groups:
            q = s.p[s.t[ids]].reshape(-1,3)
            c = q.min(0)+np.ptp(q,0)/2
            with m.at(*c,roll=31*c[0],turn=c[2]*130):
                m.lathe([(.011,-.012),(.017,.002),(.008,.014)],5,'limestone' if c[1]>.02 else 'soil')
    elif n=='night_crate' and fine:
        ticket(m,[(-.092,.126,.235),(.092,.126,.235),(.092,.238,.235),(-.092,.238,.235)],7)
    elif n.startswith(('yard97_basket_', 'shops2_hanging_basket')):
        flowerpot(s)
    elif n in ('lure_bag', 'lure_sack'):
        s.replace()
        if n=='lure_bag':
            loaded(m,-1.57*Y,.451,1.2,2,post,1150 if fine else 160,lean=.06,label=ticket,resting=False)
            m.box(-.21,-.33,-.18,.21,-.2,.18,iron,bevel=.021)
            m.tube([-.47*Y,-.18*Y],.036,'steel',14)
        else:
            loaded(m,-.46*Y,.232,.91,4,post,1400 if fine else 160,label=ticket)
    elif is_load(n):
        stack(s)
    elif n in ('night_pail','wonder_pail'):
        s.replace()
        if n=='night_pail':
            pail(m,0*Y,.2,.34,fine,bottom=.95)
        else:
            pail(m,0*Y,.164,.29,fine,red)
    elif n in ('keep_basket','lure_basket'):
        washer(s)
    elif n in ('keep_orange','goods3_apple','street_loose_fruit'):
        citrus(s)
    elif n=='keep_coil':
        s.replace()
        t = np.linspace(0,6*pi,74 if fine else 34)
        r = .293+.133*t/(6*pi)
        m.tube(np.stack([r*np.cos(t)-.010,.002*np.sin(7*t),r*np.sin(t)-.004],1),.023,cord,9 if fine else 6,closed=False)
        for i in range(3):
            with m.at(turn=120*i):
                m.tube([(.29,0,0),(.31,.022,0),(.408,.022,0),(.42,0,0)],.006,cream,6)
    extras(s,line,ticket)
    if fine:
        ironwork(s)
    s.dress()
