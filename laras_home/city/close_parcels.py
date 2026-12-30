"""Rounded turns of paper, sags below bindings and rolled linen."""
from math import pi
import numpy as np
from close_stock import X,Y,Z,cord,iron,rgb
from fit_j_close_tex import uv

paper = [('cloth',rgb(*c)) for c in [(176,158,131),(201,184,157),(164,147,124),(193,179,155)]]
milk = ('cloth',rgb(218,215,203))
blue = ('cloth',rgb(48,81,108))


def layer(m,c,size,seed,paint,fine,page=None,strap=.64):
    w,h,d = size*.5
    # A closed section at each cut along z. The radius of a bumped corner
    # is limited by both the layer thickness and the width of the fold.
    z = np.array([-1,-.94,-strap,-.31,.18,strap,.93,1]) if fine else np.array([-1,-strap,strap,1])
    x,y = np.array([[-.91,-1],[.9,-1],[1,-.58],[1,.57],[.89,1],[-.91,1],[-1,.59],[-1,-.64],[-.91,-1]]).T[:,:,None]
    tie = np.exp(-((abs(z)-strap)/.118)**2)
    xx = x*w*(1-.018*tie-.028*abs(z)**12+.018*np.sin(z*5+seed))
    yy = h*(y*(1-.12*tie-.11*abs(z)**12)+.05*np.sin(x*3+seed+z*5)-.07*tie)
    g = c+np.stack([xx+0*yy,yy,d*z+.009*d*np.sin(seed+4*x)],-1)
    skin = paint
    tex = None
    if m.pages and page:
        # Unwrap all four faces along the perimeter, including the top.
        run = np.hypot(w*np.diff(x,axis=0),h*np.diff(y,axis=0)).ravel()
        v = np.r_[0,run.cumsum()]/run.sum()
        tex = uv(page,np.stack(np.broadcast_arrays(.5+z*.492,.01+v[:,None]*.98),-1))
        skin = 'poster'
    m.sheet(g,skin,around=True,uv=tex,ao=.78+.15*y-.12*tie)
    for j in (0,-1):
        m.poly(g[:-1,j][::2*j+1][::-1],paint,.82)


def belt(m,c,size,paint,at,width):
    w,h,d = size*.5
    for side in (-1,1):
        q = c+Z*d*at*side
        # Run the whole strap down both sides, tucked beneath the load.
        g = np.array([[-1,-1],[-1,.83],[-.968,1.006],[0,1.002],[.968,1.006],[1,.83],[1,-1]])
        pts = q+g[:,:1]*X*(w+.003)+g[:,1:]*Y*h
        m.sheet(pts[:,None]+np.array([-.5,.5])[None,:,None]*width*Z,paint,two=True,ao=.84)


def paper_stack(s):
    m = s.m
    centres = []
    for ids in s.groups:
        q = s.p[s.t[ids]].reshape(-1,3)
        size = np.ptp(q,0)
        if len(ids)==12 and abs(size[1]-.058)<.004 and .80<size[0]<.82:
            centres.append(q.min(0)+size*.5)
            s.omit(ids)
    if not centres:
        return
    c = np.mean(centres,0)
    for ids in s.groups:
        q = s.p[s.t[ids]].reshape(-1,3)
        if len(ids)==8 and np.max(abs(q-c),0)[0]<.45 and abs(q[:,1].mean()-c[1])<.12:
            s.omit(ids)
    for j in range(6 if s.fine else 3):
        h = .031 if s.fine else .062
        centre = c+Y*(h*(j+.5)-.093)+X*.006*np.cos(3*j)+Z*.005*np.sin(j)
        layer(m,centre,np.array([.806,h,.797]),j,paper[j%4],s.fine)
    belt(m,c,np.array([.819,.189,.798]),('cloth',rgb(96,74,52)),.64,.031)


def parcels(s,ticket):
    m = s.m
    for ids in s.groups:
        q = s.p[s.t[ids]].reshape(-1,3)
        if .54<q[:,1].mean()<.95 and np.ptp(q[:,0])>.13 and np.ptp(q[:,1])<.48:
            s.omit(ids)
    for j,col in enumerate((paper[0],blue,('cloth',rgb(152,53,38)))):
        with m.at((j-1)*.67,.676,0,turn=-j*3):
            for i in range(3):
                layer(m,Y*(i-1)*.143+X*.006*np.sin(j+i),np.array([.58,.144,.834]),i+j,col,s.fine)
            belt(m,X*0,np.array([.587,.423,.834]),paper[1],.64,.044)
            if s.fine:
                ticket(m,[(.017,.222,.14),(.204,.222,.14),(.204,.222,-.095),(.017,.222,-.095)],19)
                for z in (-.26,.26):
                    m.box(-.065,.206,z-.028,-.017,.217,z+.028,iron,bevel=.003)


def folding(s):
    m,name = s.m,s.name
    if name in ('keep_towel','street_loose_bundle'):
        s.replace()
        size = np.ptp(s.p,0)
        n = 3 if name=='keep_towel' else 6
        for i in range(n):
            p = Y*size[1]*(i+.5)/n
            layer(m,p,size*[.978,1/n,.98],i,milk if n==3 else paper[i%4],s.fine,'linen' if n==3 else None)
        belt(m,Y*size[1]*.5,size,blue if n==3 else cord,.64,.014)
        return
    for i,ids in enumerate(s.groups):
        q = s.p[s.t[ids]].reshape(-1,3)
        size = np.ptp(q,0)
        c = q.min(0)+size*.5
        if name=='ups_airer' and len(ids)==68:
            s.omit(ids)
            with m.at(*c,turn=-20):
                layer(m,X*0,np.array([.319,.064,.586]),i,milk,s.fine,'linen')
        elif name=='joy_st_sheets' and len(ids)==12 and .29<size[0]<.39 and c[1]>.8:
            # Keep each printed band on top of its own folded length.
            verts = np.unique(s.t[ids])
            height = max(z[:,1].max() for group in s.groups if len(group)==44
                         for z in [s.p[s.t[group]].reshape(-1,3)]
                         if abs(z[:,0].mean()-c[0])<.2 and np.ptp(z[:,0])<.5)
            s.p[verts,1] = height+.003+(s.p[verts,1]-c[1])*.18
        elif name=='joy_st_sheets' and len(ids)==44 and size[0]<.5:
            s.omit(ids)
            for j in range(3):
                layer(m,c+(j-1)*Y*size[1]/3,size*[.971,.332,.99],i+j,milk,s.fine,'linen')
        elif name=='quay_dq_bales0_0' and len(ids)==44:
            s.omit(ids)
            for j in range(3):
                layer(m,c+(j-1)*Y*size[1]/3,size*[.994,.336,.997],i+j,paper[0],s.fine,'jute')
        elif name.startswith('estate_sheets') and len(ids)==4:
            s.omit(ids)
            pts = np.unique(q,axis=0)
            up = pts[pts[:,1].argsort()[-2:]]
            bottom = pts[pts[:,1].argsort()[:2]]
            if (up[1]-up[0])@(bottom[1]-bottom[0])<0:
                bottom = bottom[::-1]
            a,b = np.meshgrid(np.linspace(0,1,12 if s.fine else 4),np.linspace(0,1,6 if s.fine else 2),indexing='ij')
            x = up[0]+a[...,None]*(up[1]-up[0])
            z = bottom[0]+a[...,None]*(bottom[1]-bottom[0])
            g = x+(z-x)*b[...,None]+(.016*np.sin(a*4*pi+i)*b)[...,None]*X
            m.sheet(g,milk,two=True,ao=.88+.1*np.cos(a*4*pi+i))
            m.sheet(g[:,-2:]+.0017*Z,blue,two=True)
