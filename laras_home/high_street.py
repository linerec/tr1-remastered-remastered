"""Westborough 1996. Refinish the built town before cutting the downland gates.

Coordinates are sectors and upward clicks. Through traffic owns the perimeter
of each block. Inside it retain one, both or neither through street. Keep all
the old level collision, portals, pedestrian tracks and camera marks intact.
"""
from math import sin, cos, pi, tau
import struct
import numpy as np
import architecture as arch
import exterior
import riverside as rv
import streetscape as st
import westborough as wb

JUNCTIONS = ((34,104),(56,104),(78,104),(34,176),(78,176),(122,176),
             (56,200),(100,200),(144,200),(34,224),(122,224))
S, Y = 1024, 2560
TAG = -723


def kind(x,z):
    if 166<=x<168 and 152<=z<248:
        return 'main'
    if not (12<=x<166 and 80<=z<248) or 128<=z<152 or (z<128 and x>=100):
        return ''
    a,i=divmod(x-12,22)
    c,j=divmod(z-80,24)
    if i<2 or i>=20 or j<2 or j>=22:
        return 'main'
    if (23+a*22,92+c*24) in rv.CLOCKS:
        return ''
    block=(a+2*c)%4
    across=10<=j<=13
    along=10<=i<=12
    if (along and (a==0 or block in (0,2))) or (across and block in (0,1)):
        return 'lane'
    if along or across:
        return 'mews'
    return ''


def surface(room,x,z,sec):
    if 120<=room<=171 and sec[3]==10:
        import surface_map as sm
        k=kind(x,z)
        if k=='main':
            return sm.SURF_ASPHALT
        if k=='mews':
            return sm.SURF_COBBLES


def paving(b,box,H,parks):
    x,z,r,t=box
    # Retain existing lit flagstones and setts where the old centre lane
    # turns into a pedestrian court. Traffic stays on the through streets.
    def strip(x,z,dx,dz,start,end,w,d,h,m):
        u=x+max(dx,0)
        v=z+max(dz,0)
        if dx:
            a,c=sorted((u-dx*w,u-dx*d))
            b.flat(a,v+start,c,v+end,h,m)
        else:
            a,c=sorted((v-dz*w,v-dz*d))
            b.flat(u+start,a,u+end,c,h,m)

    for u,v in wb.rect(x,z,r,t):
        k=kind(u,v)
        if k=='main':
            # The road has a continuous aggregate surface in place of setts.
            b.flat(u,v,u+1,v+1,.041,'asphalt')
            scale=.87+.045*sin(u*.93+v*.37)+.026*cos(v*1.63)
            b.hd_faces[-1]+=((scale*.96,scale,scale*1.03),)
        if not k and H.get((u,v))==0 and (u,v) not in parks:
            edges=[]
            for dx,dz in wb.CARD:
                if kind(u+dx,v+dz) in ('main','lane'):
                    edges.append((dx,dz))
            if not edges:
                continue
            if len(edges)==2 and edges[0][0] and edges[1][1]:
                sx,sz=edges[0][0],edges[1][1]
                # Ease each kerb back at the corner. Carry both stripes
                # around the return to keep a single continuous edge.
                cx=u+.5-.5*sx
                cz=v+.5-.5*sz
                a,b0=sorted((cx,cx+sx*.58))
                b.flat(a,v,b0,v+1,.165,'flags')
                a,b0=sorted((cx+.58*sx,cx+sx))
                c,d=sorted((cz,cz+sz*.58))
                b.flat(a,c,b0,d,.165,'flags')
                b.flat(u,v,u+1,v+1,.057,'asphalt')
                def point(j,r,h):
                    angle=pi*j/16
                    return cx+sx*(.58+r*cos(angle)),cz+sz*(.58+r*sin(angle)),h
                for j in range(8):
                    def band(inner,outer,low,high,material):
                        pts=[point(j,inner,low),point(j+1,inner,low),
                             point(j+1,outer,high),point(j,outer,high)]
                        face=pts[2:]+pts[:2] if sx*sz==1 else pts[::-1]
                        st.face(b,face,material)
                    band(0,.42,.165,.165,'flags')
                    band(.312,.434,.206,.206,'cap')
                    band(.434,.434,.206,.04,'wetrock')
                    band(.44,.492,.072,.072,'iron')
                    band(.528,.562,.09,.09,'ochre')
                    if u<144 and all(kind(u+dx,v+dz)=='main' for dx,dz in edges):
                        band(.605,.639,.09,.09,'ochre')
            else:
                sx=sz=0
                b.flat(u,v,u+1,v+1,.165,'flags')
            for dx,dz in edges:
                start=.42 if (sz if dx else sx)<0 else 0
                end=.58 if (sz if dx else sx)>0 else 1
                # Two granite stones to a sector, with a dark recessed joint.
                for j in range(2):
                    a=max(start,.5*j)
                    c=min(end,.5*j+.5)
                    strip(u,v,dx,dz,a+.005,c-.005,.108,-.014,.206,'cap')
                    if dx:
                        b.side(dx,0,u+max(dx,0)+dx*.014,v+a,v+c,-.01,.205,'wetrock')
                    else:
                        b.side(0,dz,v+max(dz,0)+dz*.014,u+a,u+c,-.01,.205,'wetrock')
                strip(u,v,dx,dz,start,end,-.02,-.072,.072,'iron')
                # Double yellows along the high street. Local lanes keep a
                # single line and setts, the coastal edge has parking bays.
                main=kind(u+dx,v+dz)=='main'
                for s in ((.108,.185) if main and u<144 else (.114,)):
                    strip(u,v,dx,dz,start,end,-s,-s-.034,.09,'ochre')
        if k=='mews':
            b.flat(u,v,u+1,v+1,.048,'flags')
            if ((u-12)%22==11 or (v-80)%24==12):
                b.flat(u+.13,v+.13,u+.87,v+.87,.066,'cap')

    # Centre stripes, interrupted at junctions, belong to one room only.
    for u in range(x+3,r-3,3):
        for v in (z,t):
            if v==t and t!=248: continue
            if v in (80,128,152,248): continue
            if v==z and x>=100 and z==152: continue
            b.flat(u,v-.025,u+1.28,v+.025,.084,'chalk')
    for u in (x,r):
        if u==r and r!=166: continue
        if u==12 or (u==100 and z<128): continue
        for v in range(z+3,t-3,3):
            b.flat(u-.025,v,u+.025,v+1.32,.084,'chalk')


def signal(b,cx,cz,dx,dz,grid):
    # Look from the left-hand approach to the crossing. One post per
    # approach, a hood over each lens and a push-button on the pavement.
    px,pz=-dz,dx
    def uv(a,d):
        return cx+px*a-dx*d,cz+pz*a-dz*d
    x,z=uv(2.26,2.84)
    def block(a,d,w,length,lo,hi,mat):
        u,v=uv(a,d)
        b.box(u,v,length if dx else w,w if dx else length,lo,hi,mat)
    st.pole(b,x,z,0,5.94,.047,'lead',8)
    st.pole(b,x,z,0,.66,.084,'iron',8)
    block(2.26,2.88,.38,.19,3.45,5.92,'iron')
    block(2.26,2.993,.52,.057,3.41,5.97,'white')
    block(2.26,3.033,.462,.053,3.49,5.89,'iron')
    for y in (3.63,5.59):
        block(2.26,2.79,.233,.07,y,y+.14,'lead')
    block(2.26,2.94,.225,.155,1.57,2.18,'ochre')
    block(2.26,3.021,.17,.021,1.63,2.13,'iron')
    block(2.26,3.036,.127,.019,1.94,2.04,'flags')
    block(2.26,3.044,.052,.022,1.72,1.82,'brass')
    # A stop bar on the entering half of the road, and crossing studs.
    block(1,3.32,1.91,.087,.043,.096,'chalk')
    for a in range(6):
        for d in (2.13,2.89):
            block(.15+.33*a,d,.058,.065,.044,.085,'chalk')
    lamps=[]
    for j,h in enumerate((5.47,4.72,3.97)):
        def p(m,d,r=.134):
            a=tau*m/14
            return (*uv(2.26+r*cos(a),d),h+4*r*sin(a))
        for m in range(14):
            st.face(b,[p(m,3.065,.163),p(m+1,3.065,.163),p(m+1,3.073,.13),p(m,3.073,.13)],'lead')
            if m<7:
                q=[p(m,3.065,.161),p(m+1,3.065,.161),p(m+1,3.225,.15),p(m,3.225,.15)]
                st.face(b,q,'iron')
                st.face(b,q[::-1],'iron')
        first=len(b.hd_faces)
        for m in range(14):
            q=[p(m,3.079),p(m+1,3.079),p(0,3.108,0),p(0,3.108,0)]
            st.face(b,q,'white')
            st.face(b,q[::-1],'white')
        faces=b.hd_faces[first:]
        del b.hd_faces[first:]
        verts=b.shade(faces,grid)[0]
        verts['l'][:,:3]=(1<<(j+(3 if dx else 0)),0,0)
        verts['c'][:,:3]=((242,38,12),(242,123,7),(9,204,71))[j]
        lamps.append(verts)
    v=np.concatenate(lamps)
    tri=np.arange(len(v)).reshape(-1,4)[:,[0,1,2,0,2,3]].ravel()
    b.extra.append((7,(.5,TAG,(cx*17+cz*11)%780,965.),v,tri))


def postbox(b,x,z,side):
    st.turned(b,x,z,[(0,.186),(.47,.186),(.51,.161)],'iron',12)
    st.turned(b,x,z,[(.49,.157),(1.99,.157),(2,.188),(2.12,.18),(2.21,0)],'scarlet',16)
    b.box(x,z+side*.158,.164,.017,1.58,1.7,'iron')
    b.box(x,z+side*.159,.13,.019,.91,1.39,'flags')
    for j in range(3):
        b.box(x,z+side*.173,.099,.011,1.22-j*.084,1.254-j*.084,'lead')


def ironwork(b,x,z,u,v):
    n=max(2,round(7*((u-x)**2+(v-z)**2)**.5))
    for i in range(n+1):
        a=x+(u-x)*i/n
        c=z+(v-z)*i/n
        b.box(a,c,.034,.034,.18,1.93,'iron')
        if i%7==0:
            st.turned(b,a,c,[(0,.056),(.5,.04),(1.98,.04),(2.09,.066),(2.28,0)],'iron',6)
    for h in (.43,1.79):
        st.rod(b,(x,z,h),(u,v,h),.025,'iron',5)


def basket(b,x,z,h):
    st.turned(b,x,z,[(h-.47,.10),(h-.1,.242),(h,.23)],'oak',7)
    for j in range(8):
        a=tau*j/8
        u=x+.19*sin(a)
        v=z+.19*cos(a)
        st.turned(b,u,v,[(h-.53,.012),(h,.115),(h+.25,.06)],'hedge',5)
        st.turned(b,u,v,[(h+.07,.074),(h+.37,.069),(h+.45,0)],('wine','scarlet','white')[j%3],5)
        if j%3==0:
            st.rod(b,(u,v,h),(x,z,h+1.32),.009,'iron',4)


def frontage(b,x,z,side,width,seed,coast):
    # Projecting timber canopies, gutters, baskets, and mitred lead caps.
    w=width*.5
    ink=('fir','wine','midnight','oak')[seed%4]
    if coast:
        for j in range(2):
            y=6.65+j*4.8
            b.box(x,z+side*.255,width,.57,y,y+.28,'honey')
            b.box(x,z+side*.51,width,.055,y+1.73,y+1.84,'iron')
            for i in range(19):
                b.box(x-w+width*i/18,z+side*.51,.019,.036,y+.28,y+1.77,'iron')
        return
    for j in range(14):
        u=x-w+width*j/14
        v=u+width/14
        col=ink if j%2 or seed%5==1 else 'plaster'
        points=[(u,z,5.93),(v,z,5.93),(v,z+side*.66,4.96),(u,z+side*.66,4.96)]
        st.face(b,points,col)
        st.face(b,points[::-1],col)
        b.box((u+v)*.5,z+side*.66,v-u,.031,4.59+.02*(j%2),5,col)
    for s in (-1,1):
        u=x+s*(w-.08)
        st.rod(b,(u,z,4.36),(u,z+side*.66,4.95),.028,'iron',5)
    if seed%2:
        u=x+w+.23
        st.rod(b,(u,z,5.83),(u,z+side*.57,5.83),.027,'iron',6)
        basket(b,u,z+side*.49,4.55)


def roof(b,x,z,width,depth,h,seed):
    # Short runs of coherent roofline interrupt the flat office silhouettes.
    mid=z+depth*.5
    ridge=h+min(4.2,depth*1.36)
    for s in (-1,1):
        v=mid+s*(depth*.5+.123)
        for j in range(3):
            a=x+width*j/3
            c=a+width/3
            q=[(a,v,h-.12),(c,v,h-.12),(c,mid,ridge),(a,mid,ridge)]
            for p in (q,q[::-1]):
                st.face(b,p,'tile' if seed%3 else 'slate')
        b.box(x+width*.5,v,width+.048,.102,h-.4,h,'lead')
        a=x if s<0 else x+width
        q=[(a,z,h-.12),(a,z+depth,h-.12),(a,mid,ridge),(a,mid,ridge)]
        for p in (q,q[::-1]):
            st.face(b,p,'clay')
    a=x+.57 if seed%2 else x+width-.57
    b.box(a,mid,.56,.43,h-.12,ridge+1.01,'clay')
    b.box(a,mid,.61,.51,ridge+1,ridge+1.28,'honey')
    for side in (-.151,.151):
        st.pole(b,a+side,mid,ridge+1.27,ridge+2.31,.082,'tile',7)


def ornament(b,box,H,tree):
    x,z,r,t=box
    number=(x-12)//22+7*((z-80)//24)
    coast=x>=122
    market=z<120 or (x+11,z+12) in rv.CLOCKS
    if market or number%3==0:
        postbox(b,x+6.68,z+2.35,-1)
    if market:
        ironwork(b,x+2.24,z+4.24,x+2.24,z+6.14)
        if z>=128:
            ironwork(b,r-2.26,t-4.35,r-2.26,t-7.43)
    if (x+11,z+12) in rv.CLOCKS:
        for u,v in ((x+2.84,z+8.66),(x+15.64,z+2.69),(x+14.63,t-2.72)):
            st.planter(b,u,v)
        return
    for j,(u,v,s) in enumerate(((x+3,z+3,-1),(x+14,z+3,-1),(x+3,t-3,1),(x+14,t-3,1))):
        a=0
        while a<5 and H.get((u+a,v if s<0 else v-1),0)>=9:
            a+=1
        if a<3: continue
        if market or coast or (number+j)%3==0:
            frontage(b,u+a*.5,v,s,a-.75,number+j,coast)
        elif not coast:
            # Low privet and a short run of railings leave the shop door clear.
            b.box(u+.72,v+s*.27,1.32,.39,.13,.67,'clay','honey')
            b.box(u+.72,v+s*.27,1.31,.41,.67,1.49,'hedge')
            ironwork(b,u+a-1.55,v+s*.29,u+a-.13,v+s*.29)
    if z>=152 and not coast:
        from estate_links import trees
        for u,v in ((x+2.48,z+7.31),(r-2.48,t-7.52)):
            if H.get((int(u),int(v)))==0:
                trees(b,tree,[(u,v,0,1.39+.12*(number%4))])


def promenade(b,z):
    for j in (0,2):
        v=z+3.35+j*8
        x=169.19
        st.pole(b,x,v,0,6.3,.052,'fir',8)
        st.turned(b,x,v,[(0,.143),(.96,.114),(1.4,.066)],'iron',8)
        for s in (-1,1):
            st.rod(b,(x,v,5.54),(x,v+s*.49,6.13),.033,'fir',7)
            st.rod(b,(x,v,6.11),(x,v+s*.49,6.11),.031,'fir',7)
            st.turned(b,x,v+s*.49,[(5.91,.049),(6.09,.14),(6.59,.179),(6.72,.063)],'lantern',8)
            st.turned(b,x,v+s*.49,[(6.64,.212),(6.79,.171),(7.06,.042)],'fir',8)
    for j in (5,):
        b.box(169.34,z+j,.54,1.49,.07,.66,'clay','cap')
        for k in range(4):
            st.turned(b,169.34,z+j-.54+k*.36,[(.65,.14),(1.2,.224),(1.46,.12)],'hedge',7)


def finish(level,hd,tree,grid):
    zones,H,_,plots,parks,_,_=wb.layout()
    scene={}
    layers={tid:k+1 for k,tid in enumerate(hd['ids'])}
    arch.materials(layers)
    wb.M['flags']=(6101,-1,(.81,.86,.87),1011)
    wb.M['ochre']=(1200,-2,(1.19,.91,.20),1569)
    wb.M['chalk']=(1200,-2,(.99,.99,.94),1569)
    for mat,uv in (('flags','walk'),('ochre','white'),('chalk','white')):
        wb.UV[mat]=wb.UV[uv]
    posts=0
    for i,box in zones.items():
        x,z,r,t=box
        if i<120 or z==128 or x>166:
            continue
        b=wb.Borough(level.rooms[i])
        b.hd_mode,b.layers,b.tree,b.finish,b.ri=True,layers,tree,None,i
        scene[i]=b
        if x==166:
            promenade(b,z)
            for v in range(z,t):
                for u in (166,167):
                    b.flat(u,v,u+1,v+1,.041,'asphalt')
                    tint=.87+.045*sin(u*.93+v*.37)+.026*cos(v*1.63)
                    b.hd_faces[-1]+=((tint*.96,tint,tint*1.03),)
                if 2<=v-z<22:
                    b.flat(168,v,169,v+1,.165,'flags')
                    b.flat(167.99,v,168.1,v+1,.206,'cap')
                    b.side(-1,0,167.99,v,v+1,0,.206,'wetrock')
                    b.flat(167.86,v,167.895,v+1,.09,'ochre')
            continue
        paving(b,box,H,parks)
        ornament(b,box,H,tree)
        for cx,cz in JUNCTIONS:
            for dx,dz in wb.CARD:
                a=cx-dz*2.26-dx*2.84
                c=cz+dx*2.26-dz*2.84
                if x<=a<r and z<=c<t:
                    signal(b,cx,cz,dx,dz,grid)
                    posts+=1
        for u,v,w,d,h,style in plots:
            if (x<=u<r and z<=v<t and w>=3 and d<=6 and style in ('row','slab')
                    and h<=28 and all(H.get(p)==h for p in wb.rect(u,v,u+w,v+d))):
                roof(b,u,v,w,d,h,arch.address(u,v))
    assert posts==len(JUNCTIONS)*4
    # Drop the original surface paint on replaced lanes, leaving all
    # structural and blended geometry alone. Existing ground supports classic.
    blob=hd['blob']
    ni=struct.unpack_from('<I',blob)[0]
    ix=np.frombuffer(blob,'<u4',ni,8).copy()
    import trg
    verts=trg.read_vertices(blob)
    # The original dressing pass adds HOUSE:7 as a separate opaque trunk
    # and a matching sway canopy. Relocate complete instances off the new
    # carriageway, never individual branches or the park's original trees.
    if 61 in layers and 867 in layers:
        for i,b in scene.items():
            if zones[i][0]>=166: continue
            groups={}
            for t in exterior.PACK.iter_unpack(hd['rooms'][i]['r44']):
                if t[0] not in (0,7) or not t[6]: continue
                indices=np.unique(ix[t[5]:t[5]+t[6]])
                texture,n=(61,558) if not t[0] else (867,2462)
                ids=indices[verts['n'][indices,3]==layers[texture]]
                if len(ids) and len(ids)%n==0:
                    groups[texture]=ids.reshape(-1,n)
            if len(groups)!=2 or len(groups[61])!=len(groups[867]): continue
            for base,leaves in zip(groups[61],groups[867]):
                trunk=verts['p'][base,:3].astype(int)
                ground=trunk[trunk[:,1]>2250]
                if len(ground)<4: continue
                ids=np.concatenate((base,leaves))
                p=verts['p'][ids,:3].astype(int)
                if np.ptp(p[:,0])>5*S or np.ptp(p[:,2])>5*S: continue
                a=(ground[:,0].mean()+b.r.x)/S-zones[i][0]
                shift=2.32-a if a<2.07 else 19.68-a if a>19.93 else 0
                if 0<abs(shift)<1.3:
                    verts['p'][ids,0]+=round(shift*S)
    for i,b in scene.items():
        if zones[i][0]>=166: continue
        for t in exterior.PACK.iter_unpack(hd['rooms'][i]['r44']):
            if t[0]!=0 or not t[6]: continue
            q=ix[t[5]:t[5]+t[6]].reshape(-1,3)
            flat=(verts['p'][q,1]==Y-7).all(1)
            use=np.flatnonzero(flat & (verts['n'][q[:,0],3]==layers[1200]))
            if not len(use): continue
            pos=verts['p'][q[use],:3].mean(1)+[b.r.x,0,b.r.z]
            drop=[idx for idx,(u,_,v) in zip(use,pos) if kind(int(u/S),int(v/S)) in ('main','mews')]
            if drop:
                q[drop]=q[drop,0,None]
    hd['blob']=blob[:8]+ix.tobytes()+trg.packed_vertices(verts).tobytes()
    return exterior.append(hd,scene,grid)
