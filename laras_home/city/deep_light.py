"""The Square. Two layers of irradiance, corresponding air probes and reflection cubes."""
import math

import numpy as np
from numba import njit, prange
import room_bake as bake
import room_paint
from room_kit import ALWAYS, LIT

SIDE = 1024


@njit(parallel=True, fastmath=True, cache=True)
def expose(P, N, glass, lights, hall, z0, p0, e1, e2, box, link):
    out = np.empty((2, len(P), 3), np.float32)
    for i in prange(len(P)):
        x, y, z = P[i]
        u, v, w = N[i]
        r = math.hypot(x, z+z0)
        if glass[i]:
            # Opal lights behind the iron glazing bars face the sky.
            out[0, i] = (.002, .004, .008)
            t = 4.4 + 1.82*max(0., (23-r)/18)
            out[1, i] = (t, t*1.04, t*1.13)
            continue
        # Short rays for dirt and contact shadows at the foot of the walls.
        oc = 0.
        for j in range(6):
            a, b, c = u, v, w
            if j % 3 == 0:
                a += .86 if j < 3 else -.86
            elif j % 3 == 1:
                b += .86 if j < 3 else -.86
            else:
                c += .86 if j < 3 else -.86
            d, hit, _, _ = bake._hit(x,y,z,a,b,c,1.1,p0,e1,e2,box,link,False)
            if hit >= 0:
                oc += (1.-d/1.1)*.122
        ao = 1.-oc
        # Diffuse return from the cream lining, then the lamps with occlusion.
        red, green, blue = .137*ao, .118*ao, .101*ao
        for j in range(len(lights)):
            l = lights[j]
            a, b, c = l[0]-x, l[1]-y, l[2]-z
            d2 = a*a+b*b+c*c
            if d2 > 225. or l[3] < .009*d2:
                continue
            f = a*u+b*v+c*w
            if f <= 0:
                continue
            d = math.sqrt(d2+.001)
            gain = f/(d*(d2+.26))*(1.-d2/225.)**2
            if gain*l[3] < .003:
                continue
            _, hit, _, _ = bake._hit(x,y,z,a/d,b/d,c/d,d-l[6],p0,e1,e2,box,link,True)
            if hit >= 0:
                gain *= .09
            gain *= .6+.4*ao
            red += l[3]*gain
            green += l[4]*gain
            blue += l[5]*gain
        out[0,i] = (red,green,blue)
        # Broad, cool return and narrower pool below the central lights.
        if hall:
            aperture = max(.06,min(1.,(25.-r)/5.+max(0.,y-14.)*.25))
            daylight = (.13+.73*aperture+.87*math.exp(-r*r/180.))*(.46+.54*max(0.,v))
        else:
            daylight = (.062+1.41*math.exp(-((z+z0)/7.)**2-(x/14.)**4))*(.48+.52*max(0.,v))
        _, hit, _, _ = bake._hit(x,y,z,-x*.03,1.,-(z+z0)*.04,26.-y if hall else 17.-y,p0,e1,e2,box,link,True)
        if hit >= 0:
            daylight *= .62
        day = daylight*ao*(1.65 if hall and y>15.25 else 1.)
        out[1,i] = (day*.97,day,day*1.08)
    return out


def light_square(name, k, models):
    hall = name == 'kd_hall'
    z0 = k.site.d/2+.35
    result = bake.Bake()
    parts = k.pieces()
    charts, tri, colours = [], [], []
    result.luv, result.where = [], {}
    def shade(tag, p, t):
        if not tag['shade'] or tag['bits'] & (ALWAYS|LIT):
            return
        corners = p[t]
        # Small fittings receive light from the air, cast by their larger neighbours.
        size = np.max(np.ptp(corners, axis=1), axis=1)
        corners = corners[size > .24]
        if len(corners):
            tri.append(corners)
            colours.append(np.tile(bake.albedo(tag, room_paint.average), (len(corners), 1)))
    for i, (tag,p,n,ao,uv,t) in enumerate(parts):
        shade(tag,p,t)
        if tag['dark'] or tag['bits'] & (ALWAYS|LIT) or np.max(np.ptp(p,axis=0)) < .28:
            continue
        got, _ = bake.charts(p,n,t,least=.95)
        got = [c for c in got if c[6]>.36]
        if got:
            result.where[i] = len(result.luv)
            result.luv.append(np.full((len(p),2),-1.))
            charts.extend((i, q) for q in got)
    for key,R,o,*_ in k.copies:
        if key in ('kd_light','kd_bar','kd_ring','kd_pass','kd_short','kd_post'):
            continue
        for tag,p,n,ao,uv,t in models[key].pieces():
            shade(tag,p@R+o,t)
    T = np.concatenate(tri)
    order, box, link = bake._build(T.min(1).astype('f'), T.max(1).astype('f'))
    T = T[order]
    world = T[:,0].copy(), T[:,1]-T[:,0], T[:,2]-T[:,0]
    rho = np.concatenate(colours)[order].astype('f')
    pitch = .1
    while True:
        sizes = [(math.ceil(c[5]/pitch)+3,math.ceil(c[6]/pitch)+3) for i,c in charts]
        at = bake.pack(sizes, SIDE//2)
        if at is not None:
            break
        pitch *= 1.04
        assert pitch < 2., 'Too many charts'
    print('  shadow faces',len(T),'charts',len(charts),'cm/dot',round(pitch*50,2),flush=True)
    pos, normals, pixels, glazing = [], [], [], []
    for (i,(idx,a,b,u,v,W,H,m)), (X,Y), (sw,sh) in zip(charts,at,sizes):
        tag,p = parts[i][:2]
        p = p[idx]
        nx,ny = sw*2,sh*2
        uv = np.stack([(p@u-a)/W,(p@v-b)/H],1)
        result.luv[result.where[i]][idx] = ((X*2+2,Y*2+2)+uv*(nx-4,ny-4))/SIDE
        x,y = np.meshgrid(np.arange(nx),np.arange(ny))
        x,y = x.ravel(),y.ravel()
        A = np.clip(W*(x-1.5)/(nx-4),.015,W-.015)
        B = np.clip(H*(y-1.5)/(ny-4),.015,H-.015)
        pos.append((a+A)[:,None]*u+(b+B)[:,None]*v+((p@m).mean()+.016)*m)
        normals.append(np.tile(m,(len(x),1)))
        pixels.append((Y*2+y)*SIDE+X*2+x)
        glazing.append(np.full(len(x),tag.get('skylight',False)))
    result.lo = np.array([-k.site.w/2,0.,-k.site.d-.35])+.06
    result.hi = np.array([k.site.w/2,k.site.h,-.35])-.06
    result.dims = (24,9,32)
    grid = np.stack(np.meshgrid(*[np.linspace(a,b,n) for a,b,n in zip(result.lo,result.hi,result.dims)],indexing='ij'),-1).reshape(-1,3)
    pos.append(np.repeat(grid,6,0))
    normals.append(np.tile(np.concatenate([np.eye(3),-np.eye(3)]),(len(grid),1)))
    glazing.append(np.zeros(len(grid)*6,bool))
    lamps = np.array([(*q.p,*q.c,q.r) for q in k.lamps])
    layers = expose(np.concatenate(pos),np.concatenate(normals),np.concatenate(glazing),lamps,hall,z0,*world,box,link)
    pixels = np.concatenate(pixels)
    result.pics, result.air, result.cube = [], [], []
    result.eye = eye = np.array([0.,1.55,-z0])
    D = bake._cube(64)
    for day,layer in enumerate(layers):
        pic = np.zeros((SIDE*SIDE,3),np.float32)
        pic[pixels] = layer[:len(pixels)]
        result.pics.append(pic.reshape(SIDE,SIDE,3))
        air = bake._probe(layer[len(pixels):].reshape(-1,6,3),result.dims)
        air[...,:3] *= 1.64
        air[...,3:] *= .54
        result.air.append(air)
        # Reflection from the actual lining plus the pendant lamps.
        gain = .44 if day else .43
        got = bake._look(np.tile(eye,(len(D),1)),D,*world,rho,box,link,rho,np.zeros_like(rho),
                         np.zeros((len(T),6),'f'),np.zeros(len(T),np.int64),result.pics[-1],
                         np.full((1,3),gain,'f'),2 if day else 0)
        if not day:
            for q in k.lamps:
                d = np.asarray(q.p)-eye
                angle = max(.043,q.r/np.linalg.norm(d))
                got += np.clip(1-(1-D@(d/np.linalg.norm(d)))/angle**2,0,1)[:,None]*np.asarray(q.c)*1.8
        result.cube.append(got.reshape(6,64,64,3))
    return result
