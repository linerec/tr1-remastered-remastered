"""A loaded tub and the coal spilled on the stationary timber beside it."""
import numpy as np
from close_stock import Y, rgb
from fit_j_close_tex import uv


def lump(m,c,r,rng):
    # Five torn faces around a sloping fracture, with a second much
    # smaller polygon across the top. Sink the cut base into the heap.
    a = np.arange(5)*1.256637+rng.uniform(0,6.28)+rng.uniform(-.19,.19,5)
    ring = np.stack([np.cos(a),rng.uniform(-.38,.09,5),-np.sin(a)],1)
    ring *= rng.uniform(.71,1.24,(5,1))
    cap = ring*rng.uniform(.28,.76)+rng.uniform(-.3,.3,3)
    cap[:,1] = rng.uniform(.39,.69)+cap[:,0]*rng.uniform(-.4,.4)
    p,q = c+ring*r,c+cap*r
    # Project fractured faces onto different small patches of coal.
    mid = .5+.31*np.sin(c[:2]*31+c[2]*18)
    scale = .4+.23*np.cos(a[0])
    for i in range(5):
        k = int(rng.uniform(28,56))
        xy = mid+r*scale*np.array([[-1,.4],[.9,.6],[.5,-.6],[-.5,-.68]])
        m.quads([[p[i-1],p[i],q[i],q[i-1]]],'poster' if m.pages else ('cloth',rgb(k,k+2,k+5)),
                ao=[.49,.59,.89,.85],uv=uv('coal',xy) if m.pages else None)
    xy = mid+scale*(q-c)[:,[0,2]]
    m.poly(q,'poster' if m.pages else ('cloth',rgb(k+4,k+7,k+9)),.94,uv=uv('coal',xy) if m.pages else None)


def coal(s,deck=False):
    rng = np.random.default_rng(147)
    m = s.m
    if s.name=='wagon_coal':
        # The railway wagon travels below bridges. Keep its load under the
        # existing side rails, with the same shallow crest down the centre.
        for ids in s.groups:
            if len(ids)==64:
                s.omit(ids)
        u,v = np.meshgrid(np.linspace(0,1,37 if s.fine else 13),np.linspace(0,1,12 if s.fine else 5),indexing='ij')
        def bed(x,z):
            return 2.145+.332*(1-(x/3.63)**2)*(1-(z/1.13)**2)+.036*np.sin(5*x+z)
        x,z = 7.23*(u-.5),2.245*(.5-v)
        g = np.stack([x,bed(x,z)+rng.uniform(-.024,.025,u.shape),z],-1)
        m.sheet(g,'poster' if m.pages else ('cloth',rgb(34,35,38)),
                uv=uv('coal',np.stack([u,v],-1)) if m.pages else None)
        for i in range(280 if s.fine else 39):
            x,z = rng.uniform(-3.46,3.46),rng.uniform(-.989,.989)
            lump(m,np.array([x,bed(x,z),z]),rng.uniform(.046,.116),rng)
        return
    if deck:
        if s.fine:
            for bay in (5,13,21):
                for j in range(10):
                    x = bay+rng.uniform(-1.6,1.5)
                    z = rng.uniform(2.14,2.63)
                    lump(m,np.array([x,.138,z]),rng.uniform(.028,.079),rng)
        return
    # The steel rim is at -.08. The central ridge rises another 33 cm.
    def top(x,z):
        return -.078+.284*np.maximum(0,1-(x/1.26)**2)*np.maximum(0,1-(z/.64)**2)
    a,b = (18,10) if s.fine else (9,5)
    u,v = np.meshgrid(np.linspace(0,1,a+1),np.linspace(0,1,b+1),indexing='ij')
    x,z = 2.51*(u-.5),1.302*(.5-v)
    y = top(x,z)+rng.uniform(-.019,.018,x.shape)
    g = np.stack([x,y,z],-1)
    mat = 'poster' if m.pages else ('cloth',rgb(33,35,38))
    m.sheet(g,mat,uv=uv('coal',np.stack([u,v],-1)) if m.pages else None,ao=.8+.15*np.cos(3*z))
    for j in range(206 if s.fine else 32):
        r = rng.uniform(.046,.15) if j<112 else rng.uniform(.02,.077)
        x,z = rng.uniform(-1.24+r,1.24-r),rng.uniform(-.64+r,.64-r)
        lump(m,np.array([x,top(x,z)+.005,z]),r,rng)
    if s.fine:
        for j in range(11):
            lump(m,np.array([rng.uniform(-1.2,1.2),-.069,(-1)**j*.673]),rng.uniform(.028,.056),rng)
