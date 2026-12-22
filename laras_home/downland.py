"""Playable Westborough downs. Build after the estate paths and the A37.

Room IDs below 200 must remain stable for quests and traffic. The three
background fields north of town already have portals, so reuse their IDs.
Plan coordinates are sectors, elevations clicks above street level.
"""
from math import cos, sin, floor, hypot, pi
from functools import lru_cache
from random import Random
import struct

import numpy as np

import headlands
import high_street
import gray_city as city
import layby
import riverside as rv
import streetscape as st
import trg
from westborough import Borough, S, Y

RECORD = struct.Struct('<i4f6i')
EXISTING = (175, 176, 177)
ROAD = (173, 174, *range(186, 198))
# Openings are aligned with existing lanes. Keep the overpass abutments,
# front gardens, houses and inn service yard outside them.
WEST = ((88,94), (104,110), (116,122), (185,191), (208,214), (232,238))
GATES = ((321,329), (381,389), (416,424))
JUNCTIONS = {i:span for start,span in zip((188,192,194),GATES) for i in (start,start+1)}
NORTH = (36,42)
PUB = (159,164)


def plots():
    out = {i:(72+30*j,248,102+30*j,278) for j,i in enumerate(EXISTING)}

    def band(xs,z0,z1):
        for a,c in zip(xs,xs[1:]):
            out[197+len(out)] = a,z0,c,z1

    for z in (70,100):
        band((-48,-18,12),z,z+30)
    band((-48,-18),152,182)
    for z in (182,204,226):
        band((-48,-18,12),z,z+22)
    for z in range(248,458,30):
        band((-48,-18,12),z,z+30)
    for z in range(278,458,30):
        band((72,102,132,162),z,z+30)
    band((-18,12,42,72,102,132,162),458,488)
    for z in (10,40):
        band((-48,-18,1),z,z+30)
    return out


def profile(x,knots):
    for (a,h),(b,k) in zip(knots,knots[1:]):
        if x<=b:
            return round(h+(k-h)*(x-a)/(b-a))
    return knots[-1][1]


@lru_cache(maxsize=160000)
def height(x,z):
    # Additive grades give exactly planar cells on the TR1 click lattice.
    # Keep the approach to every gate level for long wheelbases.
    if z<=130:
        return (profile(x,((-48,26),(-38,22),(-30,24),(-23,19),(-6,2),(-2,0),(12,0))) -
                max(0,z-123))
    if x<=12:
        h = profile(x,((-48,19),(-39,16),(-24,1),(-21,0),(-15,0),
                       (-7,6),(-3,6),(7,0),(12,0)))
    elif x>=72:
        h = profile(z,((248,0),(252,0),(273,10),(295,16),(310,4),(320,0),(329,0),
                       (349,12),(359,10),(378,0),(389,0),(401,7),(416,0),(424,0),
                       (437,7),(458,0)))
    else:
        h = 0
    return h+profile(max(458,z),((458,0),(464,0),(478,8),(488,12)))


def ground(x,z):
    i,j=floor(x),floor(z)
    a=height(i,j)
    return a+(x-i)*(height(i+1,j)-a)+(z-j)*(height(i,j+1)-a)


def coast(z):
    return round(156+3*sin((z-242)*.044)+2*cos((z-272)*.081))


def cliff_path(z):
    return 146+3.2*sin((z-242)*.044)+2.1*cos((z-272)*.081)


def west_path(z):
    return -29+6*sin((z-162)*.046)+2*cos(z*.093)


def north_path(x):
    return 471+3.6*sin((x-38)*.057)+1.2*sin((x-38)*.117)


def in_band(t,bands):
    return any(a<=t<b for a,b in bands)


def lane(x,center):
    # Follow the folds of the field between the A37 and the chalk ridge.
    if x>72:
        t=max(0,min(1,(x-78)/66))
        return center+4.9*sin(pi*t)*sin(7*t+center*.09)
    return center+1.5*sin(min(0,x)*.23)*cos(center*.19)


def near_road(x,z):
    if z<=130:
        return min(abs(x-west_path(z))+max(0,18-z),
                   abs(z-91-3.8*sin(max(0,6-x)*.18)) if x>=-36 else 99,
                   abs(z-107-2.6*sin(min(0,x)*.16)) if x>=-36 else 99,
                   abs(z-119-2*sin(min(0,x)*.19)) if x>=-34 else 99)
    if z<182:
        return min(abs(x-west_path(z)), abs(z-161.5-1.5*sin((x+18)*.25)) if x>=-32 else 99)
    if z>=458:
        return min(abs(z-north_path(x))+max(0,-9-x,x-146),abs(x-39) if z<472 else 99,
                   abs(x-cliff_path(z))+max(0,z-north_path(x)),
                   abs(x+8) if z<473 else 99)
    if x<=12:
        return min(abs(x-west_path(z))+max(0,z-420),
                   abs(x+8) if z>=421 else 99,
                   min(abs(z-lane(x,(a+b)/2)) for a,b in WEST[3:]+GATES) if x>=west_path(z)-1 else 99)
    return min(abs(x-cliff_path(z)),min(abs(z-lane(x,(a+b)/2)) for a,b in GATES) if x<147 else 99,
               abs(z-263-2.5*sin((x-85)*.14)) if x<148 else 99,
               abs(x-80) if z<265 else 99)


def shared(a,b):
    x,z,r,s=a
    u,v,p,q=b
    if r==u and max(z,v)<min(s,q):
        return 0,r,max(z,v),min(s,q)
    if s==v and max(x,u)<min(r,p):
        return 1,s,max(x,u),min(r,p)


def bounds(r):
    x,z=r.x//S+1,r.z//S+1
    return x,z,x+r.nx-2,z+r.nz-2


def link(level,areas):
    # Preserve links that already join scenery rooms 175..177. The A37
    # and town have a one-cell blocking bank outside the actual asphalt.
    fds={}
    for i,area in areas.items():
        for j,other in areas.items():
            side=shared(area,other)
            if not side or i in EXISTING and j in EXISTING:
                continue
            axis,at,a,b=side
            city.portal_both(level,i,j,axis,at,a,b,city.SKY,fds)

    def door(i,j,axis,at,a,b):
        for ri,off in ((i,-1),(j,0)):
            if ri in areas:
                continue
            r=level.rooms[ri]
            for t in range(a,b):
                x,z=(at+off,t) if axis==0 else (t,at+off)
                sec=rv.sector(r,x,z)
                if sec[0] or sec[3] not in (5,6,10):
                    raise ValueError(('unexpected approach',ri,x,z,sec))
                sec[3]=10
        if not any(p['room']==j for p in level.rooms[i].portals):
            city.portal_both(level,i,j,axis,at,a,b,city.SKY,fds)
        else:
            # A second opening in the same boundary still needs floor data.
            for ri,target,off in ((i,j,0),(j,i,-1)):
                r=level.rooms[ri]
                for t in range(a,b):
                    x,z=(at+off,t) if axis==0 else (t,at+off)
                    sec=rv.sector(r,x,z)
                    if sec[0]:
                        assert level.floordata[sec[0]+1]==target
                    else:
                        assert sec[3]==-127
                        sec[0]=fds[target]

    for i in (120,124,146,155,164,198,*ROAD):
        old=bounds(level.rooms[i])
        for j,area in areas.items():
            for left,right,a,b in ((j,i,area,old),(i,j,old,area)):
                side=shared(a,b)
                if not side:
                    continue
                axis,at,lo,hi=side
                if axis==1:
                    openings=(NORTH,) if at==458 else ()
                elif i==198:
                    openings=(PUB,)
                else:
                    openings=GATES if i in ROAD else WEST
                for u,v in openings:
                    if max(lo,u)<min(hi,v):
                        door(left,right,axis,at,max(lo,u),min(hi,v))
    # Both high street openings share a room pair. Expand their sight
    # window while keeping the intervening collision sectors closed.
    for i,j in ((124,203),(203,124)):
        r=level.rooms[i]
        p=next(p for p in r.portals if p['room']==j)
        low=min(q[2] for q in p['verts'])
        p['verts']=[(x,y,z if z==low else 122*S-r.z) for x,y,z in p['verts']]
    for i,r in enumerate(level.rooms):
        for p in r.portals:
            if i not in areas and p['room'] not in areas:
                continue
            p['verts']=[(x,rv.BED_Y if y==Y else y,z) for x,y,z in p['verts']]


def erase(i,p,material):
    # Replace only the old outside scenery. Never clear street furniture
    # inside the buildings or touch the river's blended water records.
    x,y,z=p.transpose(2,0,1)
    a,b,c,d=x.min(1)/S,z.min(1)/S,x.max(1)/S,z.max(1)/S
    if i in (102,103,104,119,120,124,128,146,155,164):
        if i in (102,103,104):
            return (c<=1)&(d>10)&(material==3041)
        if i==119:
            return (a<12)&np.isin(material,(61,867))
        if i==128:
            return (c<=12)&(d<=130)&(material!=1188)
        return (c<=12)&(d>70 if i==120 else b>=182 if i==146 else True) | (
            (c<=1)&(b>=10)&(i==120)) | (
            (a<12)&np.isin(material,(61,867))&(d>56))
    if i==198:
        # The iron rails are long individual cylinders. Replace both with
        # two shorter pieces following the same post line.
        return (a>-17.61)&(c<-17.39)&(b>152.38)&(d<181.62)&(material==592)&(
            (d-b>8)|((b>159)&(d<164)))
    if i in ROAD:
        border=(a>=11.99)&(c<=15.01) if i in ROAD[::2] else (a>=68.99)&(c<=72.01)
        opening=np.zeros(len(a),bool)
        for u,v in GATES:
            opening|=(b<v)&(d>u)
        # At the east junctions the old iron rail was one long cylinder.
        # Remove the full crossing spans. Keep the sections beyond the gate.
        rail=(a>58.9)&(c<59.1)&(material==592)&opening
        bollard=(a>57.39)&(c<57.61)&(material==1200)&opening
        bank=(material==3041)&(y.min(1)<Y)&(y.max(1)>=Y)
        return (rail | bollard | (border&opening&bank) |
                ((a>=36)&(c<=42)&(b>=455)&bank) |
                (opening & np.isin(material,(61,867)) & ((c<18.8)|(a>55))))
    raise ValueError(i)


def trim(level,hd,ix,base,layers):
    bare=[]
    v=trg.read_vertices(hd['blob'])
    ids=np.array([0,*hd['ids'],0,0,0,0])
    for i in (102,103,104,119,120,124,128,146,155,164,198,*ROAD):
        r=level.rooms[i]
        origin=[r.x,0,r.z]
        if i in ROAD or i in (120,124,146,155,164):
            def keep(obj):
                x,z=obj[0]/S,obj[2]/S
                if i not in ROAD:
                    return x>=12
                return not (in_band(z,GATES) and (x<18.8 or x>55) or
                            z>=452 and 35.7<=x<=42.3)
            r.statics=[s for s in r.statics if keep(s)]
        room=hd['rooms'][i]
        recs=[]
        for entry in RECORD.iter_unpack(room['r44']):
            t=list(entry)
            if (t[0] in (0,7) or (t[0]==8 and i in JUNCTIONS)) and t[6] and not t[8] and not t[10]:
                start,n=t[5:7]
                old=ix[start:start+n].reshape(-1,3)
                p=v['p'][old,:3].astype(np.int32)+origin
                mat=ids[v['n'][old[:,0],3]]
                cut=erase(i,p,mat)
                if i in JUNCTIONS:
                    # Old flower spikes and scattered wind-blown leaves
                    # have separate draw records from their grass base.
                    x,y,z=p.mean(1).T/S
                    drive=(x<19 if i%2==0 else x>56.5)
                    drive &= abs(z-sum(JUNCTIONS[i])*.5)<3.05
                    verge=np.isin(mat,(14,3032,1140,1200,6572))
                    stalk=(mat==592)&(p[:,:,1].min(1)<Y-25)
                    cut |= drive & (verge|stalk) & (y<=2.55) & (y>1.05)
                if i==196:
                    cut |= (p[:,:,2].min(1)>450*S)&(p[:,:,2].max(1)<452*S)&(
                        p[:,:,0].mean(1)>35.45*S)&(mat==592)&(p[:,:,1].min(1)<Y-40)
                    cut |= (p[:,:,2].min(1)>451*S)&(p[:,:,0].mean(1)>=35.7*S)&(
                        p[:,:,0].mean(1)<=42.6*S)&np.isin(mat,(61,867))
                # Clear the old grass blades beneath each new approach.
                # Clone the affected vertices so shared turf stays intact.
                if i in (188,189,192,193,194,195,196,198):
                    x,y,z=p.mean(1).T/S
                    if i==198:
                        path=(x<-15)&(abs(z-161.5)<2.6)
                    elif i==196:
                        path=(abs(x-39)<3.5)&(z>=449)
                    else:
                        center=sum(JUNCTIONS[i])/2
                        path=(abs(z-center)<3)&((x<20) if i%2==0 else (x>56))
                    under=path & ~cut & (mat==3041) & (p[:,:,1]==Y).all(1)
                    if under.any():
                        ids0,remap=np.unique(old[under],return_inverse=True)
                        turf=v[ids0].copy()
                        turf['n'][:,3]=layers[592]
                        old[under]=base+remap.reshape(-1,3)
                        base+=len(turf)
                        bare.append(trg.packed_vertices(turf).tobytes())
                keep=old[~cut].ravel()
                ix[start:start+len(keep)]=keep
                end=start+len(keep)
                ix[end:start+n]=0
                t[6:]=len(keep),end,0,end,0
            recs.append(RECORD.pack(*t))
        room['r44']=b''.join(recs)
        if i in ROAD or i in (120,124,146,155,164):
            q=np.asarray(r.quads)
            p=np.asarray(r.verts)[q[:,:4],:3]+origin
            material=np.where(q[:,4]==1008,3041,0)
            omit=erase(i,p,material)
            r.quads=[f for f,k in zip(r.quads,omit) if not k]
    return base,bare


class Down(Borough):
    def shade(self,faces,grid):
        v,p,l,m=super().shade(faces,grid)
        if m:
            layers=v['n'][:,3].reshape(-1,4)
            layers[np.array(m)=='court']=self.layers[1103]
        return v,p,l,m


def clip(poly,limit,inside):
    # Intersections use the same endpoints on each side of a room portal.
    out=[]
    for a,b in zip(poly[-1:]+poly[:-1],poly):
        if (a[3]<limit)!=(b[3]<limit):
            k=(limit-a[3])/(b[3]-a[3])
            out.append(tuple(u+k*(v-u) for u,v in zip(a,b)))
        if (b[3]<limit)==inside:
            out.append(b)
    return out


def pave(b,quad,mat,north):
    # Split the HD material along a continuous distance contour. All pieces
    # stay on the original floor plane and do not fight an underlying quad.
    st.face(b,quad,mat)
    polygon=[(u,v,h,near_road(u,v)+.082*sin(u*2.63+v*1.21)) for u,v,h in quad]
    lo,hi=min(q[3] for q in polygon),max(q[3] for q in polygon)
    width=2.77 if north else 2.04
    shoulder=width+(.41 if north else .32)
    if hi<width or lo>=shoulder:
        return
    q,n,m=b.faces.pop()[:3]
    b.face_classic(q,n,m)
    b.hd_mode=True
    for limit,kind in ((width,'asphalt' if north else 'court'),(shoulder,'court'),(1000,'field')):
        part=clip(polygon,limit,True)
        polygon=clip(polygon,limit,False)
        if len(part)<3:
            continue
        for j in range(1,len(part)-1):
            points=[part[k][:3] for k in (0,j,j+1,j+1)]
            before=len(b.hd_faces)
            st.face(b,points,kind)
            if len(b.hd_faces)>before and limit==shoulder:
                b.hd_faces[-1]=(*b.hd_faces[-1],(.68,.77,.62))
    b.hd_mode=False


def surface(level,b,box,tilts):
    x0,z0,x1,z1=box
    for x in range(x0,x1):
        for z in range(z0,z1):
            if x>=130 and x>=coast(z):
                continue
            h=height(x,z)
            dx,dz=height(x+1,z)-h,height(x,z+1)-h
            assert height(x+1,z+1)==h+dx+dz and abs(dx)<=1 and abs(dz)<=1,(x,z,h,dx,dz)
            # One shared floor-data entry per tilt, independent of map size.
            if (dx,dz) not in tilts:
                tilts[dx,dz]=rv.fd_append(level.floordata,[(2,[((dz&255)<<8)|(dx&255)])])
            s=rv.sector(b.r,x,z)
            s[:]=[tilts[dx,dz],65535,255,10-h-max(dx,0)-max(dz,0),255,-96]
            dist=near_road(x+.5,z+.5)
            north=z>=458 and x<140
            mat='field'
            if dist < (2.77 if north else 2.04):
                mat='asphalt' if north else 'court'
            elif dist < (3.18 if north else 2.36):
                mat='court'
            elif x>135 and x>=coast(z)-2:
                mat='bank'
            quad=[(x,z+1,h+dz),(x+1,z+1,h+dx+dz),(x+1,z,h+dx),(x,z,h)]
            pad=headlands.hardstanding(b.ri,x,z)
            if pad:
                st.face(b,quad,pad)
            elif dist<5:
                pave(b,quad,mat,north)
            else:
                st.face(b,quad,mat)
            if not pad and dist>=5 and mat=='field':
                # Continuous pasture colours across room boundaries.
                tint=[]
                for u,v,_ in quad:
                    k=.5+.24*cos(.24*u+.12*v)+.26*sin(.15*v-.047*u)
                    tint.append((.83+.34*k,.87+.13*k,.82+.17*k))
                b.faces[-1]=(*b.faces[-1],tint)


def ribbon(b,x,z,u,v,width,mat,up=.055):
    length=hypot(u-x,v-z)
    dx,dz=-(v-z)*width/length,(u-x)*width/length
    points=[(x+dx,z+dz),(u+dx,v+dz),(u-dx,v-dz),(x-dx,z-dz)]
    st.face(b,[(a,c,ground(a,c)+up) for a,c in points],mat)


def fence(b,x,z,u,v,stone=False):
    h,k=ground(x,z),ground(u,v)
    if stone:
        for j in range(4):
            a=x+(u-x)*j/4
            c=z+(v-z)*j/4
            m=ground(a,c)
            top=m+1.2+.13*sin(a*3+c*5)
            b.box(a,c,.27,.56,m-.54,top,'stone','cap')
    else:
        st.pole(b,x,z,h-.16,h+1.86,.065,'bark',7)
        for lift in (.76,1.48):
            st.rod(b,(x,z,h+lift),(u,v,k+lift),.042,'bark',6)


def soften(b,box,rng):
    import hedgerows as hedge
    a,c,r,t=box

    def skirt(x,z,u,v):
        h,k=ground(x,z),ground(u,v)
        q=[(x,z,h),(u,v,k),(u,v,-14),(x,z,-14)]
        st.face(b,q,'crag')
        st.face(b,q[::-1],'crag')

    for z in range(c,t):
        if a in (-48,72):
            skirt(a,z,a,z+1)
        if r==1 or (r==12 and z<80):
            skirt(r,z,r,z+1)
    for x in range(a,r):
        if c in (10,70,152,458) and (c!=70 or x>=1) and (c!=458 or 12<=x<72):
            skirt(x,c,x+1,c)
        if t in (130,488) and x<coast(t-1):
            skirt(x,t,x+1,t)
    if b.ri==204:
        for u,v in ((152.5,159),(164,181.5)):
            for h in (.69,1.62):
                st.rod(b,(-17.5,u,h),(-17.5,v,h),.035,'iron')
        for z in (159,164):
            st.pole(b,-17.5,z,0,1.85,.044,'iron',7)
    # Irregular hedges break up the long sight lines. Place the original
    # foliage at its local ground height, including on the sloping verges.
    for z in range(c+1,t-1):
        if a==-48:
            x=-46+rng.uniform(-.33,.7)
        elif a==132:
            x=cliff_path(z)-4.3+rng.uniform(-.52,.52)
        elif r==12 and c<248:
            x=8+1.03*sin(z*.56)
        else:
            x=a+4+2*sin(z*.44)
        if headlands.reserved(b.ri,x,z):
            continue
        if near_road(x,z)<3.65 or rng.random()<(.46 if a==-48 or c<182 else .82):
            continue
        n=len(b.extra)
        hedge.thicket(b,x,z,rng.uniform(.57,1.21),rng)
        for _,_,verts,_ in b.extra[n:]:
            verts['p'][:,1]-=round(256*ground(x,z))
    for _ in range(70):
        x,z=rng.uniform(a+1,r-1),rng.uniform(c+1,t-1)
        if headlands.reserved(b.ri,x,z):
            continue
        if x>coast(z)-2 or not 2.9<near_road(x,z)<4.45:
            continue
        n=len(b.hd_faces)
        hedge.verge_flowers(b,x,z,rng,rng.choice(('gold','plaster','gold')))
        for j in range(n,len(b.hd_faces)):
            q,normal,mat=b.hd_faces[j]
            b.hd_faces[j]=(tuple((u,h-round(ground(u/S,v/S)*256),v)
                                 for u,h,v in q),normal,{'plaster':'white','rose':'scarlet','fir':'green'}.get(mat,mat))
        break


def dress(b,box,tree):
    from estate_links import trees
    b.hd_mode=True
    a,c,r,t=box
    rng=Random(340033+b.ri)
    soften(b,box,rng)
    for x in range(a,r):
        if c==458:
            z=north_path(x)
            if x%3==0 and -9<x<139 and not 35<x<43:
                ribbon(b,x,z,x+.92,north_path(x+.92),.044,'white')
            if x%7==0 and -9<x<138:
                for side in (-1,1):
                    u=x+.33
                    v=z+side*3.64
                    if abs(x-39)<5 or abs(x+8)<4:
                        continue
                    h=ground(u,v)
                    st.turned(b,u,v,[(h,.052),(h+1.02,.052)],'white',7)
                    st.pole(b,u,v,h+1.02,h+1.48,.053,'iron',7)
                    st.pole(b,u,v,h+1.48,h+1.7,.054,'white',7)
        if c==70 and x%2==0 and -25<=x<=8:
            z=91+3.8*sin(max(0,6-x)*.18)
            if near_road(x,z-3.7)>3 and x%17<14:
                fence(b,x,z-3.7,x+2,87.3+3.8*sin(max(0,4-x)*.18))
        if c==152 and x%2==0 and not -30<=x<-20:
            fence(b,x,152.53,x+2,152.53)
        if t==130 and x%2==0:
            fence(b,x,129.65,x+2,129.65)
    for z in range(c,t):
        if a==132:
            end=coast(z)
            if z%3==0:
                x=end-1.09
                h=ground(x,z)
                st.pole(b,x,z,h-1,h+1.97,.082,'bark',6)
            for x in range(end-1,end):
                # Continuous chalk face including one-cell returns.
                def drop(u,v,s,k):
                    h,j=ground(u,v),ground(s,k)
                    q=[(u,v,h),(s,k,j),(s,k,-14),(u,v,-14)]
                    st.face(b,q,'crag')
                    st.face(b,q[::-1],'crag')
                drop(x+1,z,x+1,z+1)
                if z<487 and end!=coast(z+1):
                    drop(end,z+1,coast(z+1),z+1)
        if a==132 and z%2==0 and z%23<15 and c<458 and not 316<=z<=332:
            x=cliff_path(z)+3.62
            fence(b,x,z,cliff_path(z+2)+3.62,z+2)
        if a==-48 and z%2==0 and z%19<12 and near_road(-40,z)>4:
            fence(b,-40,z,-40,z+2,stone=True)
    # Imported TR2 canopy and trunk. Leave both shoulders clear.
    for _ in range(12 if c<204 or c==458 else 8):
        x=rng.uniform(a+2.3,r-2.3)
        z=rng.uniform(c+2.3,t-2.3)
        if headlands.reserved(b.ri,x,z):
            continue
        if x>coast(z)-4 or x>142 or (a==-48 and abs(x+40)<1.6) or near_road(x,z)<4.35:
            continue
        h=ground(x,z)
        size=rng.uniform(1.15,2.48)
        trees(b,tree,[(x,z,h,size)])
        # Reserve the trunk only. The verge beneath the crown stays open.
        sec=rv.sector(b.r,int(floor(x)),int(floor(z)))
        sec[0]=0
        sec[3]-=6


def flare(distance):
    return 2.04+.17*max(0,4-distance)**1.4


def apron_surface(i,x,z,sec,current):
    # The non-bladed base below the driveway uses an asphalt texture.
    # Select the top material when the two surfaces share a floor cell.
    import surface_map as sm
    if sec[3]==-127:
        return None
    if i in EXISTING or 200<=i<=252:
        # Signed road distance is also the source used to clip the mesh.
        # Sampling its triangles alone can mistake a white bollard or the
        # top of a tree for an isolated piece of highway on the minimap.
        north=z>=458 and x<140
        dist=near_road(x+.5,z+.5)
        if dist<(2.77 if north else 2.04):
            return sm.SURF_ASPHALT if north else sm.SURF_GRAVEL
        if dist<(3.18 if north else 2.36):
            return sm.SURF_GRAVEL
        if i==247 and 105<=x<122 and 475<=z<481 and (x>=112 or 477<=z<479):
            return sm.SURF_COBBLES
        pad=headlands.hardstanding(i,x,z)
        if pad:
            return {'walk':sm.SURF_COBBLES,'court':sm.SURF_GRAVEL,'asphalt':sm.SURF_ASPHALT}[pad]
        return sm.SURF_GRASS
    if i==198 and -18<=x<-15 and 159<=z<164:
        return sm.SURF_GRAVEL
    if i==196 and 449<=z<458 and 36<=x<42:
        return sm.SURF_ASPHALT
    if i in JUNCTIONS:
        west=i%2==0
        if (12<=x<19 if west else 57<=x<72):
            distance=abs(x+.5-(19 if west else 57))
            if abs(z+.5-sum(JUNCTIONS[i])*.5)<flare(distance):
                return sm.SURF_GRAVEL
    return high_street.surface(i,x,z,sec)


def approaches(level,hd,layers,grid):
    # Own the aprons in the original road rooms. They remain visible while
    # approaching the turn, before the next room enters the portal frustum.
    import exterior
    scene={}
    for i in (188,189,192,193,194,195,196,198):
        b=Down(level.rooms[i])
        b.layers,b.finish,b.hd_mode=layers,None,True
        scene[i]=b
        if i==198:
            b.flat(-18,159.46,-15,163.54,0,'court',14)
            continue
        if i==196:
            for z in range(449,458):
                b.flat(36.23,z,41.77,z+1,0,'asphalt',16)
                if z%3==0:
                    b.flat(38.953,z,39.047,z+.92,0,'white',26)
            continue
        west=i%2==0
        lo,hi=JUNCTIONS[i]
        center=(lo+hi)/2
        if not west:
            end=bounds(b.r)[3]-1
            st.rail(b,59,hi+.1,59,end)
        u,v=(12,19) if west else (57,72)
        for x in range(u,v):
            def width(t):
                return flare(abs(t-(v if west else u)))
            st.face(b,[(x,center+width(x),.06),(x+1,center+width(x+1),.06),
                       (x+1,center-width(x+1),.06),(x,center-width(x),.06)],'court')
    exterior.append(hd,scene,grid)


def bake(level,hd,tree):
    if len(level.rooms)!=200 or len(hd['rooms'])!=201:
        raise ValueError('Downs require the complete 200-room estate')
    areas=plots()
    layers={n:i+1 for i,n in enumerate(hd['ids'])}
    grid=np.zeros((320,540),float)
    high_street.finish(level,hd,tree,grid)
    approaches(level,hd,layers,grid)
    original=hd['blob']
    ni,nv=struct.unpack_from('<II',original)
    ix=np.frombuffer(original,'<u4',ni,8).copy()
    nv,verts=trim(level,hd,ix,nv,layers)
    sky=hd['rooms'].pop()
    off=24*sum(r.nx*r.nz for r in level.rooms[:city.MARKET])
    sample=hd['amb'][off:off+24]
    tilts={(0,0):0}
    blocks=[]
    for i,box in areas.items():
        if i in EXISTING:
            r=level.rooms[i]
            assert not r.verts and bounds(r)==box
        else:
            assert len(level.rooms)==i
            r=rv.scenery_room(level,box)
        b=Down(r)
        b.ri,b.layers,b.tree,b.finish=i,layers,tree,None
        surface(level,b,box,tilts)
        dress(b,box,tree)
        headlands.build(b,tree,grid)
        recs=[]
        for key,unique,indices in layby.pieces(b,grid):
            blocks.append((indices+nv).astype('<u4').tobytes())
            verts.append(unique.tobytes())
            nv+=len(unique)
            end=ni+len(indices)
            recs.append(RECORD.pack(*key,ni,end-ni,end,0,end,0))
            ni=end
        record=dict(n44=len(recs),r44=b''.join(recs),flags=0,pad=0,m=0,r28=b'')
        if i in EXISTING:
            hd['rooms'][i]=record
        else:
            hd['rooms'].append(record)
            n=r.nx*r.nz
            hd['nsec']+=n
            hd['amb']+=sample*n
    hd['rooms'].append(sky)
    hd['blob']=b''.join([struct.pack('<II',ni,nv),ix.tobytes(),*blocks,
                         original[8+ix.nbytes:],*verts])
    link(level,areas)
    assert len(level.rooms)==253 and len(level.floordata)<65536
    assert hd['nsec']==sum(r.nx*r.nz for r in level.rooms)
    assert len(hd['blob'])==8+4*ni+trg._DISK.itemsize*nv
    return len(areas)
