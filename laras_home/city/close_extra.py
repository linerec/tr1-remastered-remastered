"""Market gauge fittings, loading yards and small street trades."""
import numpy as np
from math import pi
from mesh import MAT
from close_stock import X,Y,Z,rgb,zinc,iron,cord,green,head,plank,unit
from close_sacks import loaded,post,hotel,jute
from close_coal import lump
from close_parcels import layer,folding,milk,blue,paper,belt
from fit_j_close_tex import uv


def gauge(m,fine):
    # The two-slot gauge in year_tags is drawn at run time. Fit the fixed
    # iron shoe, brackets and coin scale with the adjoining market cross.
    # The slots, hanging tag and both falling coins keep their full travel.
    with m.at(-.4784,-.196,4.283,turn=.55*180/pi):
        for h,r in ((.022,.175),(.077,.123),(.142,.091),(.973,.083),(1.104,.094)):
            m.lathe([(r,h-.021),(r,h+.009),(r-.012,h+.021)],16 if fine else 8,iron)
        for j in (-1,1):
            m.bars((0,.85,0),(.24*j,1.144,0),.04,iron,.047,caps=True)
            m.bars((-.298,1.174,.142*j),(.298,1.174,.142*j),.014,iron,.063,caps=True)
            if fine:
                for x in (-.25,-.06,.06,.25):
                    head(m,np.array([x,1.18,.15*j]),j*Z,.011,zinc)
                with m.at(turn=90-90*j):
                    m.box(-.196,.71,.053,.196,.902,.074,green,bevel=.009)
                    m.letters('MARKET',0,.816,.077,.048,milk,wide=.295,deep=.002)
                    m.letters('CHANGE',0,.742,.077,.043,milk,wide=.29,deep=.002)


def rope_coil(m,c,r,thick,fine):
    a,b = np.meshgrid(np.linspace(0,2*pi,25 if fine else 13),
                      np.linspace(0,2*pi,9 if fine else 5),indexing='ij')
    radius = r+thick*np.cos(b)
    g = c+np.stack([radius*np.cos(a),thick*np.sin(b),-radius*np.sin(a)],-1)
    tex = uv('rope',np.stack([a/(2*pi),.01+.068*b/(2*pi)],-1))
    m.sheet(g,'poster' if m.pages else cord,around=True,along=True,
            uv=tex if m.pages else None,ao=.77+.16*np.sin(b)+.065*np.cos(42*a+3*b))


def ups(s,line,ticket):
    m,n,fine = s.m,s.name,s.fine
    if n=='ups_airer':
        folding(s)
    for i,ids in enumerate(s.groups):
        q = s.p[s.t[ids]].reshape(-1,3)
        size = np.ptp(q,0)
        c = q.min(0)+size*.5
        mat = int(s.v['m'][s.t[ids[0],0]])
        k = len(ids)
        if n=='ups_post' and k in (22,28,70,88):
            s.omit(ids)
            if k>60:
                hung = k==88
                loaded(m,c-Y*size[1]/2,.17,size[1],i+21,post,510 if fine else 168,
                       lean=.018 if hung else .36,twist=.62*np.sin(i),slump=.23,resting=not hung)
        elif n=='ups_post' and k==12 and mat==40 and abs(size[1]-.055)<.004:
            s.omit(ids)
            with m.at(*c,turn=-30):
                for j in range(3):
                    layer(m,Y*(j-1)*.0185,np.array([.758,.019,.449]),i+j,paper[j],fine,strap=.04)
        elif n=='ups_steam' and k==23 and mat==21:
            s.omit(ids)
        elif n=='ups_sail' and k in (54,43) and .21<size[1]<.25:
            s.omit(ids)
            m.lathe([(.063,-.11),(.094,-.091),(.113,-.046),(.111,.059),(.086,.098),(.056,.11)],
                    16 if fine else 9,post if i%2 else hotel,c)
        elif n=='ups_flowers' and k==43 and abs(size[1]-.26)<.003:
            s.omit(ids)
            m.lathe([(.11,-.13),(.144,.11),(.16,.12),(.155,.13),(.143,.13),(.125,.038)],
                    14 if fine else 9,zinc,c,cap=False)
            m.lathe([(.14,.026),(.132,.047)],12,'soil',c)
        elif n in ('ups_ocean','ups_brew','ups_mill') and k==200:
            s.omit(ids)
            rope_coil(m,c,.242,.027,fine)
        elif k==20 and mat==23 and size[1]>.6:
            s.omit(ids)
            line(m,c-Y*size[1]*.5,c+Y*size[1]*.5,.021,fine,turns=6)
        elif n.startswith('joy_ups_back_') and k==44 and size[1]<.32:
            s.omit(ids)
            if 'post' in n or 'flowers' in n:
                with m.at(*c,tilt=90,turn=(i%2)*180,scale=(size[0],size[2],size[1])):
                    loaded(m,-.5*Y,.467,1,i+7,post if 'post' in n else jute,212 if fine else 136,lean=.14,resting=False)
            else:
                layer(m,c,size,i,green,fine,'tarpaulin')
    if n=='ups_steam':
        rng = np.random.default_rng(119)
        centre = np.array([11.696,-9.23,-1.023])
        # A continuous mound under the broken pieces on the street cart.
        u,v = np.meshgrid(np.linspace(-1,1,9 if fine else 5),np.linspace(1,-1,13 if fine else 7),indexing='ij')
        h = .223*(1-u*u)*(1-v*v)+.008*np.sin(13*u+9*v)+.017
        g = centre+np.stack([.46*u,h,.698*v],-1)
        tex = uv('coal',np.stack([.5+.48*u,.5+.48*v],-1))
        m.sheet(g,'poster' if m.pages else ('cloth',rgb(32,35,38)),ao=.79,uv=tex if m.pages else None)
        for i in range(113 if fine else 24):
            x,z = rng.uniform(-.43,.43),rng.uniform(-.65,.65)
            y = .029+.232*max(0,1-(x/.47)**2)*max(0,1-(z/.71)**2)
            lump(m,centre+np.array([x,y,z]),rng.uniform(.049,.145),rng)


def extras(s,line,ticket):
    m,n,fine = s.m,s.name,s.fine
    if n=='cross':
        gauge(m,fine)
    elif n.startswith(('ups_','joy_ups_')):
        ups(s,line,ticket)
    elif n.startswith('high_parcel.'):
        for i,ids in enumerate(s.groups):
            if len(ids)==2:
                continue  # Keep the printed address.
            q = s.p[s.t[ids]].reshape(-1,3)
            s.omit(ids)
            if len(ids)==44:
                size = np.ptp(q,0)
                with m.at(*(q.min(0)+.5*size),turn=90):
                    for j in range(4):
                        layer(m,(j-1.5)*Y*size[1]/4,size[[2,1,0]]*[.98,.255,1],i+j,paper[j],fine,strap=.6)
                    belt(m,0*X,size[[2,1,0]],cord,.60,.014)
    elif n=='old_weigh':
        for j in (-1,1):
            m.bars((-2.33,3.86,.27*j),(-2.33,3.66,.27*j),.068,iron,caps=True)
            m.bars((-2.26,3.71,.27*j),(-2.49,3.665,.27*j),.118,zinc,.029,caps=True)
            m.bars((-2.33,3.87,.27*j),(-2.03,3.55,.27*j),.046,iron,caps=True)
    elif n=='joy_st_rope_0':
        s.replace()
        line(m,-.359*Y,X*0,.025,fine,turns=8)
        m.tube([-.101*X,.101*X],.047,green,18)
    elif n=='wonder_ball':
        s.replace()
        t = np.linspace(-1.53,1.53,16 if fine else 8)
        m.lathe(np.stack([.08*np.cos(t),.08*np.sin(t)],1),32 if fine else 12,post)
        m.lathe([(.081,-.009),(.081,.009)],32 if fine else 12,milk,cap=False)
    elif n=='night_pint':
        s.replace()
        m.lathe([(.05,0),(.058,.009),(.058,.16),(.056,.18),(.032,.226),(.03,.253),
                 (.035,.262),(.031,.267)],30 if fine else 12,milk)
        m.lathe([(.036,.257),(.037,.268),(.031,.275)],24,blue)
        m.lathe([(.059,.079),(.059,.119)],24,blue,cap=False)
    elif n=='keep_loaf':
        s.replace()
        a,b = np.meshgrid(np.linspace(0,2*pi,31 if fine else 13),
                          np.linspace(-1.535,1.535,19 if fine else 8),indexing='ij')
        x = np.sin(b)*.17
        z = .109*np.cos(b)**.53*np.cos(a)
        y = .081-.076*np.sin(a)*np.cos(b)**.54
        score = np.exp(-((x+.32*z-.079*np.rint((x+.32*z)/.079))/.012)**2)*np.clip((y-.108)*25,0,1)
        g = np.stack([x,y-.015*score,z],-1)
        m.sheet(g,('cloth',rgb(194,127,57)),around=True,ao=.82+.14*np.cos(11*a)-.3*score)
    elif n=='harb2_hawser_coil':
        for ids in s.groups:
            if len(ids)==32 and m.pages:
                verts = np.unique(s.t[ids])
                tail = s.p[verts]
                xy = np.stack([.08+.42*(tail[:,0]+tail[:,2]),.03+.65*tail[:,1]],1)
                s.v['m'][verts] = MAT['poster']
                s.v['uv'][verts] = np.rint((uv('rope',xy)/16+.5)*65535)
                s.v['ao'][verts] = np.rint(.82*s.v['ao'][verts])
            if len(ids)!=216:
                continue
            s.omit(ids)
            p = s.p[s.t[ids]].reshape(-1,3)
            rope_coil(m,p.min(0)+.5*np.ptp(p,0),.5*np.ptp(p[:,0])-.05,.05,fine)
    elif n=='lure_load':
        s.replace()
        for j in range(4):
            layer(m,Y*(.361+j*.12),np.array([.965-.083*j,.129,.96-.093*j]),j,milk,fine,'linen')
        a,b = np.meshgrid(np.linspace(-.24,.24,14),np.linspace(0,1,12),indexing='ij')
        g = np.stack([a,.518-.384*b+.012*np.sin(14*a),.438+.258*np.minimum(1,b*4)+.016*np.cos(38*a)],-1)
        m.sheet(g,blue,two=True)
    elif n.startswith('yard97_tub_'):
        for ids in s.groups:
            if len(ids)!=34:
                continue
            s.omit(ids)
        m.lathe([(.309,-.023),(.335,.013),(.389,.455),(.421,.466),(.423,.528),
                 (.41,.544),(.373,.543),(.355,.435)],28 if fine else 12,'concrete',cap=False)
        m.lathe([(.364,.519),(.372,.535)],24,'soil')
    elif n=='joy_sea_bridge_0':
        for ids in s.groups:
            if len(ids)!=4:
                continue
            q = np.unique(s.p[s.t[ids]].reshape(-1,3),axis=0)
            s.omit(ids)
            f = unit(q[-2:].mean(0)-q[:2].mean(0))
            side = unit(q[1]-q[0])
            up = unit(np.cross(side,f))
            if up[1]<0:
                up = -up
            for i in range(6):
                c = q.mean(0)+(i-2.5)*.212*side-.008*up
                plank(m,c,f,up,np.array([np.ptp(q@f),.016,.208]),i,fine)
    elif n.startswith('estate_horses'):
        for i,ids in enumerate(s.groups):
            if len(ids)==44:
                q = s.p[s.t[ids]].reshape(-1,3)
                s.omit(ids)
                layer(m,q.min(0)+.5*np.ptp(q,0),np.ptp(q,0),i,green,fine,'tarpaulin')
