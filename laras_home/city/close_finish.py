"""Finishing work on awnings, boxes and fittings."""
from math import pi
import numpy as np
from close_stock import X, Y, Z, iron, zinc, cord, cream, gold, oak, head, plank, rgb


def blind(s):
    m = s.m
    for ids in s.groups:
        if len(ids) != 72:
            continue
        # Nine stripes. Recover both ends at each height to retain the
        # exact pitch, including the hanging portion under the front bar.
        q = s.p[s.t[ids]].reshape(-1,3)
        top, low = q[:,1].max(), q[:,1].min()
        a = q[q[:,1]>top-.001]
        b = q[q[:,1]<low+.001]
        axis = np.ptp(a, 0).argmax()
        a0, a1 = a[a[:,axis].argmin()], a[a[:,axis].argmax()]
        b0, b1 = b[b[:,axis].argmin()], b[b[:,axis].argmax()]
        s.omit(ids)
        for j in range(9):
            u, v = np.meshgrid(np.linspace(0,1,7 if s.fine else 3),
                               np.linspace(0,1,7 if s.fine else 3),indexing='ij')
            t = ((u+j)/9)[...,None]
            e, f = a0+(a1-a0)*t, b0+(b1-b0)*t
            fall = np.sin(pi*u)*(.009+.006*np.sin(v*pi))
            g = e+(f+.16*Y-e)*v[...,None]-fall[...,None]*Y
            # 'fabric' is a picture with stripes of its own; a stripe of ours is a plain cloth.
            col = 'cloth', (rgb(44,86,77) if s.name=='old_weigh' else rgb(147,63,58)) if not j%2 else rgb(231,222,199)
            m.sheet(g,col,two=True,ao=.82+.16*np.sin(u*pi))
            hem = g[:,-1:]-v[...,None]*Y*(.16+.018*np.sin(u*pi))[...,None]
            m.sheet(hem,col,two=True)
            if s.fine:
                m.tube(g[0,:],.004,cord,5,cap=False)
                m.tube(hem[:,-1],.006,cream,6,cap=False)


def pallet(s):
    # The underside breaks with the top, so leave both on the original mesh.
    for ids in s.groups:
        q = s.p[s.t[ids]].reshape(-1,3)
        if len(ids)!=192 or np.ptp(q[:,1])>.001:
            continue
        s.omit(ids)
        a, b = q.min(0), q.max(0)
        step = (b[2]-a[2])/9
        for i in range(9):
            p = (a+b)*.5+Z*step*(i-4)-Y*.008
            plank(s.m,p,X,Y,np.array([b[0]-a[0],.016,step-.006]),i,s.fine)


def cases(s):
    # The two diagonal braces are fastened to the end battens.
    m = s.m
    for j in (-1,1):
        with m.at(0,0,0,turn=90-90*j):
            for i in range(4):
                d = .69/4
                c = Y*(d*(i+.5))+Z*.345
                plank(m,c,X,Z,np.array([.686,.007,d-.005]),i+2,s.fine)
            m.bars((-.279,.068,.353),(.279,.622,.353),.067,oak[1],.014,up=Z,caps=True)
            for x,y in ((-.257,.09),(.257,.6)):
                head(m,np.array([x,y,.361]),Z,.012,zinc)
            if s.fine:
                for x in (-.222,-.147):
                    m.rect(x-.006,.39,x+.006,.503,.352,iron)
                    m.poly([(x-.029,.495,.352),(x+.029,.495,.352),(x,.546,.352)],iron)


def petals(s):
    for ids in s.groups:
        if len(ids)!=28:
            continue
        p = s.p[s.t[ids]].reshape(-1,3)
        c = p.min(0)+np.ptp(p,0)*.5
        if abs(np.ptp(p[:,1])-.09)>.004:
            continue
        s.omit(ids)
        colour = cream if int(s.v['uv'][s.t[ids[0],0],0])>50000 else ('cloth',rgb(185,62,47))
        m = s.m
        m.lathe([(.014,-.043),(.052,.008),(.061,.027),(.046,.019),(.02,0)],
                12 if s.fine else 8,colour,c)
        if s.fine:
            for t in np.arange(7)*2*pi/7:
                u = X*np.cos(t)+Z*np.sin(t)
                v = np.cross(Y,u)
                a = c+.048*u+.015*Y
                m.quads([[a-.02*v,c+.074*u+.04*Y,a+.02*v,c+.01*Y]],colour,two=True)
            head(m,c+.024*Y,Y,.024,gold)


def ironwork(s):
    m, name = s.m, s.name
    if name == 'night_tin':
        for j in (-1,1):
            m.tube([(-.38,.091,.283*j),(.38,.091,.283*j)],.009,zinc,10)
            for k in (-1,1):
                head(m, np.array([k*.345,.056,j*.295]),Z*j,.01)
    elif name.startswith('yard97_flowerbox'):
        for ids in s.groups:
            p = s.p[s.t[ids]].reshape(-1,3)
            if len(ids)==44 and np.ptp(p[:,1])<.06:
                lo, hi = p.min(0), p.max(0)
                m.tube([(lo[0],hi[1],hi[2]),hi],.008,iron,10)
                for x in np.linspace(lo[0]+.041, hi[0]-.041,5):
                    head(m,np.array([x,hi[1]-.019,hi[2]]),Z,.009,zinc)
    elif name=='big2_hoist_beam':
        for d in (-1,1):
            m.tube([(d*.067,-.04,1.60),(d*.085,-.04,1.60)],.103,iron,18)
            head(m,np.array([d*.085,-.04,1.60]),X*d,.048,zinc,12)
        for y in (-2.02,-1.99,-1.96):
            m.tube([(0,y,1.6),(0,y+.027,1.6)],.027,cord,10)
    elif name=='joy_st_rope_1':
        for j in (-1,1):
            for k in (-1,1):
                head(m,np.array([.114*j,-.415,.15*k]),Z*k,.023,zinc,10)
    elif name=='joy_sack_belt_1':
        for x in (-.56,-.12,.12,.56):
            head(m,np.array([x,.029,0]),Y,.008,iron)
    elif name=='joy_sack_belt_0':
        for ids in s.groups:
            q = s.p[s.t[ids]].reshape(-1,3)
            if len(ids)==12 and int(s.v['m'][s.t[ids[0],0]])==22:
                p = q.min(0)+.5*np.ptp(q,0)
                for j in (-1,1):
                    head(m,p+Z*j*.053,Z*j,.014,zinc)
