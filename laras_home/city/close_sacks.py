"""Gravity, folds, gathering and loose knots. The local floor is y=0."""
from math import pi
import numpy as np
from close_stock import X,Y,Z,rgb,cord
from fit_j_close_tex import uv

post = 'cloth',rgb(170,37,26)
hotel = 'cloth',rgb(224,219,203)
jute = 'cloth',rgb(143,117,85)
blue = 'cloth',rgb(40,68,102)
charcoal = 'cloth',rgb(46,51,54)


def loaded(m, base, r, h, seed, cloth, budget, fill=.9, slump=.19, lean=.32,
           twist=.41, pleats=13, torn=False, label=None, resting=True):
    # A broad resting patch and a low roll resting outside it. The two
    # sides of the crown fall together, then double back over the string.
    rng = np.random.default_rng(int(abs(seed)*1987)+19)
    phi, turn, kink = rng.uniform(0,2*pi,3)
    rich = budget>=1100
    if rich:
        n = 36 if budget>=1350 else 30
        levels = [0,.036,.11,.18,.236,.32,.41,.46,.53,.61,.68,.745,.803,.84,.91,.97,1]
    elif budget>=460:
        n = 24
        levels = [0,.072,.24,.43,.63,.77,.84,.955,1]
    elif budget>=300:
        n = 18
        levels = [0,.076,.25,.46,.69,.84,.96,1]
    else:
        n = 17 if budget>=250 else 12 if budget>=200 else 9
        levels = [0,.13,.34,.66,.84,.95,1]
    if cloth==hotel:
        levels.insert(3,levels[2]+.062)
    pleats = min(pleats,n//2)
    a = np.linspace(0,2*pi,n+1)[:,None]
    t = np.array(levels)[None,:]
    axis = a+turn
    angle = axis+twist*t
    # Rotate the rings, rather than the sample phase, to keep the deep
    # channels readable on the compressed hotel stack as well.
    wave = np.cos(pleats*a+.52*np.sin(3*a+phi+2*t)+.32*np.cos(5*a+turn))
    gather = np.clip((t-.41)*2.55,0,1)
    ribs = (.5+.5*wave)**2
    rad = np.interp(t,[0,.04,.13,.24,.37,.54,.68,.77,.84,.91,.97,1],
                    [.79,.951,1,1.04,.979,.83*fill+.055,.60*fill,.365,.131,.225,.314,.072])
    belly = .058*np.cos(3*axis+phi+4*t)+.046*np.sin(4*a+5*t)+.028*np.cos(7*a+kink)
    crease = np.zeros((len(a),t.size))
    for j in range(3):
        mid = (.18,.38,.57)[j]+.073*np.sin(axis+phi+j*1.92)+.022*np.cos(3*a+j)
        crease += np.exp(-((t-mid)/.038)**2)*(.58+.4*np.cos(axis+kink+j*2))
    wr = rad*(1+belly-.153*crease+(.029+.37*gather)*(.29-ribs))
    bend = np.sin(2*axis+t*4+phi)*.042*np.sin(pi*t)
    y = t+bend-.023*crease
    y = y+slump*np.cos(axis-phi)*t*(1-t)
    neck = np.clip((t-.84)/.13,0,1)
    y = y-neck*(.065+.077*np.cos(axis-phi)+.028*np.sin(3*axis+turn)+.016*wave)
    y = np.maximum(y,.012)
    y[:,0] = 0
    drift = lean*t**1.65+.18*neck
    g = np.stack([wr*np.cos(angle)+drift*np.cos(phi), y,
                  -.91*wr*np.sin(angle)+drift*np.sin(phi)],-1)
    if not resting:
        # Unsupported ends sink at the centre, unlike the patch on the floor.
        g[:,0,[0,2]] *= .53
        g[:,0,1] = .011+.009*np.cos(3*axis[:,0]+kink)
        g[:,1,1] += .041
    if torn:
        spread = np.sin(t*pi)**2
        g[0,:,0] -= .16*spread[0]
        g[-1,:,0] += .19*spread[0]
    g = base+g*[r,h,r]
    ao = np.clip(.96-.32*np.exp(-t*12)-.31*crease-.38*gather*ribs-.17*(t==1),.32,1)
    tex = None
    dye = cloth
    if m.pages and cloth in (post,hotel,jute):
        u,v = np.broadcast_arrays(a/(2*pi),1-t)
        if cloth!=jute:
            u = .484*u+(.008 if cloth==post else .508)
        tex = uv('jute' if cloth==jute else 'canvas_folds',np.stack([u,v],-1))
        dye = 'poster'
    if cloth==hotel:
        # The stripe is part of the skin. Share the normals across both
        # boundaries so that light passes through the change of thread.
        for sl,paint in ((slice(None,3),dye),(slice(2,4),blue),(slice(3,None),dye)):
            tx = None if paint==blue or tex is None else tex[:,sl]
            m.sheet(g[:,sl],paint,around=True,ao=ao[:,sl],uv=tx)
        normals = [part[1].reshape(len(a),-1,3) for part in m.parts[-3:]]
        for left,right in zip(normals,normals[1:]):
            avg = left[:,-1]+right[:,0]
            left[:,-1] = right[:,0] = avg/np.maximum(1.e-9,np.linalg.norm(avg,axis=1,keepdims=True))
    else:
        m.sheet(g,dye,around=not torn,ao=ao,uv=tex)
    heel = g[:-1,0][::-1]
    if not resting and tex is not None:
        # The sewn bottom shows when the bag lies flat. Turn the weave
        # over the seam and soften the transition to the end panel.
        xy = (heel-base)[:,[0,2]]/r
        centre = [.25,.49] if cloth==post else [.48,.5]
        panel = uv('jute' if cloth==jute else 'canvas_folds',centre+xy*[.17,.32])
        m.poly(heel,dye,.66,uv=panel,n=(heel-base)*1.57/r-Y)
    else:
        m.poly(heel,cloth,.49)
    m.poly(g[:-1,-1],cloth,.51)
    if torn:
        m.sheet(g[[0,-1]],charcoal,two=True,ao=.35)
    j = levels.index(.84)
    at = g[:-1,j].mean(0)
    if budget>=195:
        m.lathe([(.197*r,-.016*h),(.19*r,.012*h)],12 if rich else 5,cord,at,cap=False)
        d = np.array([np.cos(phi),0,np.sin(phi)])
        p = at+.18*r*d
        m.tube([p,p+.16*r*d-.027*h*Y,p+.48*r*d-.185*h*Y+.1*r*X],
               .018*r,cord,5 if rich else 3,cap=False)
    if rich and label:
        p = at+.19*r*Z
        q = p-.159*h*Y
        q[2] = g[:,levels.index(.61):,2].max()+.037*r
        m.tube([p,p+.64*(q-p)+.042*h*Y,q],.014*r,cord,5,cap=False)
        u,d = .34*r*X+.024*h*Y, .107*h*Y-.135*r*Z
        label(m,[q-u-d,q+u-d,q+u,q-u],19)


def stack(s):
    m,name = s.m,s.name
    s.replace()
    lo,hi = s.p.min(0),s.p.max(0)
    size = hi-lo
    if name.startswith('yard97_sacks') or name=='mail_bags':
        yard = name.startswith('yard')
        count = 5 if yard else 16
        for i in range(count):
            if yard:
                c = np.array([.039*np.cos(i*2.4),.094+i*.187,.022*np.sin(i*2.4)])
                angle = 7*i-12+180*(i%2)
            else:
                # Four pairs on the floor, three pairs over the hollows,
                # one pair across the two middle shoulders. Crossing a
                # broad end over a row of knots would leave it unsupported.
                level = 0 if i<8 else 1 if i<14 else 2
                row = (i-(0,8,14)[level])//2
                col = i%2
                c = np.array([.957*(col-.5)+.033*np.cos(i*4),.17+.277*level,
                              .444*(row-(1.5,1,0)[level])+.023*np.sin(i*3)])
                angle = col*180+8*np.sin(i*2.3)
            start = len(m.parts)
            with m.at(*c,turn=angle,roll=-90,scale=(.39 if yard else .65,1,1)):
                loaded(m,-.464*Y,.285,.98,i+2, jute if yard else post,
                       (270 if yard else 335) if s.fine else 150,lean=.16,resting=False)
            if not yard and level==0:
                # Each soft underside takes the same bearing on the quay.
                offset = min(part[0][:,1].min() for part in m.parts[start:])
                for points,*_ in m.parts[start:]:
                    points[:,1] -= offset
    elif name in ('joy_st_sacks_0','joy_dq_sacks_0'):
        # Flat safety loads, packed in alternate directions, lying on a
        # matching fabric mattress. All remain below the original lip.
        small = name=='joy_st_sacks_0'
        nx,nz = (3,2) if small else (4,4)
        m.box(*lo,*(hi-.52*size[1]*Y),('cloth',rgb(89,76,64)),bevel=.04,ao=.59)
        for i in range(nx*nz):
            x,z = i%nx,i//nx
            c = lo+size*[(x+.5)/nx,.67,(z+.5)/nz]
            with m.at(*c,turn=(180*(i%2)+6*np.sin(i*7)),tilt=90,scale=(size[0]/nx,size[2]/nz,.33*size[1]*2)):
                loaded(m,-.55*Y,.493,1.1,13+i,jute,(216 if small else 325) if s.fine else 155,lean=.17,resting=False)
    else:
        count = {'bags':4,'sea_sacks':3,'high_bags.85':2,'car_binbag2':2}.get(name,1)
        for i in range(count):
            if count==3:
                c = np.array([0,-.083+i*.023,(i-1)*.59])
                r,h = .336,[.71,.782,.65][i]
                colour = hotel
            elif count>1:
                c = lo+size*[(i%2+.5)/2,0,(i//2+.5)/(count//2)]
                r,h = .265,size[1]*(1-.098*(i%2))
                colour = charcoal
            else:
                c = lo+size*[.5,0,.5]
                r,h = size[0]/2,size[1]
                colour = jute if name=='goods3_sack' else charcoal
            seed = sum(map(ord,name))*.8+1.93*i
            budget = 1500//count if s.fine else 176
            loaded(m,c,r,h,seed,colour,budget,fill=.91+.086*np.sin(seed),slump=.27,
                   lean=.36+.12*np.cos(seed),twist=.52*np.sin(seed),pleats=12+i,
                   torn='torn' in name)

def is_load(name):
    return name in ('sea_sacks','joy_st_sacks_0','joy_dq_sacks_0','mail_bags','bags','goods3_sack',
                    'car_binbag','car_binbag2','high_bags.85') or name.startswith(
                    ('yard97_sacks_','street_loose_sack','street_loose_torn'))
