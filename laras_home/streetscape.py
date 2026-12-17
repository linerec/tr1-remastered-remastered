"""Street fittings and public-house joinery. Plans in sectors, heights in clicks."""
from math import cos, sin, pi, tau, hypot, atan2

import riverside as rv
from gray_city import S, Y


def face(b, points, mat):
    q = tuple((round(x*S), Y-round(h*256), round(z*S)) for x,z,h in points)
    u,v = ([p[i]-q[0][i] for i in range(3)] for p in (q[2],q[1]))
    n = u[1]*v[2]-u[2]*v[1],u[2]*v[0]-u[0]*v[2],u[0]*v[1]-u[1]*v[0]
    length = sum(a*a for a in n)**.5
    if length:
        b.face(q,tuple(a/length for a in n),mat)


def turned(b,x,z,profile,mat,n=12):
    """Lathe a profile in (height,radius) order. Negative steps expose the inside lip."""
    for i in range(n):
        def p(j,h,r):
            return x+r*cos(j*tau/n),z+r*sin(j*tau/n),h
        for (h,r),(k,s) in zip(profile,profile[1:]):
            q = [p(i,h,r),p(i,k,s),p(i+1,k,s),p(i+1,h,r)]
            if s==0:
                q = q[3:]+q[:3]
            face(b,q,mat)


def pole(b,x,z,h,k,r,mat,n=10):
    turned(b,x,z,[(h,r),(k,r),(k,0)],mat,n)


def rod(b,a,c,r,mat,n=8,end=None):
    """A shaft with circular sections perpendicular to its own axis."""
    x,z,h = a
    u,v,t = c
    yaw = atan2(v-z,u-x)
    tilt = atan2((t-h)/4,hypot(u-x,v-z))
    def ring(p,i,s):
        k = s*sin(i*tau/n)
        j = s*cos(i*tau/n)
        return (p[0]-sin(yaw)*j-cos(yaw)*sin(tilt)*k,
                p[1]+cos(yaw)*j-sin(yaw)*sin(tilt)*k,p[2]+4*cos(tilt)*k)
    s = end if end is not None else r
    for i in range(n):
        face(b,[ring(a,i,r),ring(c,i,s),ring(c,i+1,s),ring(a,i+1,r)],mat)


def tree(b,x,z,scale=1.,h=0):
    # A TR2 static for classic/collision and the corresponding trunk + type 7
    # wind-weighted, alpha-cut foliage for the remaster.
    rv.plant(b,b.tree,x,z,h,scale,(x*5.319+z*.737)%tau)


def lamp(b,x,z,dx=1):
    turned(b,x,z,[(0,.14),(.27,.14),(.39,.107),(1.14,.092),(1.4,.052),(7.6,.034)],'iron')
    rod(b,(x,z,7.18),(x+.62*dx,z,7.89),.037,'iron')
    rod(b,(x+.60*dx,z,7.89),(x+.92*dx,z,7.89),.036,'iron')
    turned(b,x+.88*dx,z,[(7.63,.206),(7.75,.186),(7.99,.071),(7.99,0)],'iron')
    turned(b,x+.88*dx,z,[(7.39,0),(7.43,.105),(7.63,.16)],'lantern')


def bench(b,x,z):
    for dx in (-.68,.68):
        for dz in (-.145,.145):
            rod(b,(x+dx,z+dz*1.35,0),(x+dx,z+dz,.81),.031,'iron')
        rod(b,(x+dx,z+.15,.73),(x+dx,z+.27,1.76),.024,'iron')
        rod(b,(x+dx,z-.21,.79),(x+dx,z+.21,.79),.043,'iron')
    for j in range(4):
        b.box(x,z-.144+.097*j,1.73,.083,.83,.935,'bark')
    for j in range(3):
        b.box(x,z+.184+.026*j,1.73,.042,1.09+.216*j,1.27+.216*j,'bark')


def cask(b,x,z,h=0):
    turned(b,x,z,[(h,.157),(h+.22,.192),(h+.81,.21),(h+1.37,.183),
                  (h+1.54,.156),(h+1.56,.141),(h+1.52,.14),(h+1.52,0)],'bark',16)
    for y,r in ((.1,.177),(.48,.206),(1.06,.209),(1.39,.185)):
        pole(b,x,z,h+y,h+y+.056,r,'iron',16)


def planter(b,x,z):
    turned(b,x,z,[(0,.195),(.87,.298),(.88,.319),(1.02,.32),(1.02,.283),(.92,.277),(.92,0)],'brick')
    for j in range(11):
        a=j*2.4
        px,pz=x+.23*cos(a),z+.23*sin(a)
        face(b,[(x-.06*sin(a),z+.06*cos(a),.92),(px,pz,1.59),
                (px+.16*cos(a),pz+.16*sin(a),1.25),(x+.06*sin(a),z-.06*cos(a),.92)],'hedge')
        turned(b,px,pz,[(1.29,0),(1.48,.071),(1.57,0)],'scarlet' if j%3 else 'bulb',5)


def rail(b,x,z,r,s,base=0):
    count=max(1,round(hypot(x-r,z-s)/1.7))
    for j in range(count+1):
        pole(b,x+(r-x)*j/count,z+(s-z)*j/count,base,base+1.85,.044,'iron',7)
    for h in (base+.69,base+1.62):
        rod(b,(x,z,h),(r,s,h),.035,'iron')


def shelter(b,x,z,glass=True):
    for dx in (-1.31,1.31):
        for dz in (-.39,.39):
            pole(b,x+dx,z+dz,0,4.77,.039,'green')
        if glass:
            for sign in (-1,1):
                b.side(sign,0,x+dx,z-.38,z+.38,.44,4.13,'glass')
        rod(b,(x+dx,z-.39,4.74),(x+dx,z+.39,4.74),.06,'iron')
    bench(b,x,z)
    b.box(x,z+.39,2.64,.075,.48,3.9,'deep')
    for dx in (-.84,.51):
        b.side(0,-1,z+.34,x+dx-.29,x+dx+.29,1.9,3.52,'white')
        for j in range(7):
            b.side(0,-1,z+.33,x+dx-.22,x+dx+.18,3.27-j*.14,3.32-j*.14,'green' if j else 'wine')
    for i in range(10):
        def p(j,s):
            a=pi*(j/10-.5)
            return x+s*1.42,z+.56*sin(a),4.44+cos(a)
        face(b,[p(i,1),p(i,-1),p(i+1,-1),p(i+1,1)],'green')
        for s in (-1,1):
            rod(b,p(i,s),p(i+1,s),.026,'gold',5)
    pole(b,x+1.7,z,0,5.5,.033,'iron')
    b.box(x+1.7,z,.42,.047,4.3,5.62,'bulb')
    b.side(0,-1,z-.03,x+1.51,x+1.89,5.01,5.52,'scarlet')


def terrace(b,H,x,z,w,units,shop=False):
    from architecture import terrace as build_row
    build_row(b,H,x,z,w,units,shop)


def parked(b,H,x,z,side,colour):
    """Cars on private drives behind the front fence. Their tyres and doors
    share the CAB2 saloon mesh. Use the street palette for these static lots."""
    import numpy as np
    import traffic_cabins as tc
    import trg
    from country import SUN
    from coachwork import body
    points,material=body(139)
    c=tc.Cabin(139)
    c(lambda *args:None,360,867,2,13)
    panels=[(v[f],np.full(len(f),m)) for panel in c.panels for v,f,m in panel]
    mesh=np.concatenate([points,*[p for p,_ in panels]])[:,[0,2,1]]
    mat=np.concatenate([material,*[m for _,m in panels]])
    # Rotate the headlamps towards the driveway.
    q=mesh[:,:,[2,1,0]]*[-side,1,side]
    q+=[round(x*S)-b.r.x,Y,round(z*S)-b.r.z]
    n=np.cross(q[:,2]-q[:,0],q[:,1]-q[:,0]).astype(float)
    n/=np.linalg.norm(n,axis=1,keepdims=True)
    colour_table=np.array(tc.traffic.COLORS,dtype=float)
    colour_table[2]=colour
    colour_table[13]=colour_table[2]*.46
    tint=colour_table[mat]/174
    light=np.maximum(0,n@SUN/.71)
    vertices=np.zeros((len(q),3),trg.VDT)
    vertices['p'][:,:,:3]=q
    vertices['n'][:,:,:3]=(127+n[:,None,:]*127).round()
    vertices['n'][:,:,3]=b.layers[1200]
    vertices['l'][:,:,3]=106
    vertices['c'][:,:,3]=142
    vertices['c'][:,:,:3]=np.minimum(tint[:,None,:]*132,255)
    vertices['l'][:,:,:3]=np.minimum((tint*np.outer(light,[167,148,128]))[:,None,:],255)
    b.extra.append((0,(0.,)*4,vertices.ravel(),np.arange(vertices.size)))
    b.flat(x-.78,z-.316,x+.78,z+.316,0,'iron',lift=6)
    for u in (x-1,x):
        H[u,int(z)]=3


def riverside(b,H):
    # The frontage faces an existing east-west street. The quayside path
    # south of the shops and the lane beside the pub both lead back to town.
    for x in range(-18,12,2):
        for z in range(152,182):
            mat='walk' if z in (160,161,165,166) or (x>=6 and z>166) else 'court'
            if 162<=z<165 or (x in (-16,-14) and z<164) or z in (153,154):
                mat='road'
            if x==-18 or z==152 or x<=-12 and z>=166:
                mat='field'
            b.flat(x,z,x+2,z+1,0,mat)
    terrace(b,H,-10,156,4,3,True)
    terrace(b,H,4,156,3,2)
    for x,z,s in [(-16.9,157,1.64),(-16.65,164,1.1),(-14.9,172,1.41),(-13.5,178,1.58),
                  (-16.4,180,1.23),(2.95,157,1.29),(9.33,168,1.13),(10,177,1.32)]:
        tree(b,x,z,s)
    for x,z in [(-16.5,167.5),(-14.5,167.5),(10.5,168.5)]:
        H[int(x//1),int(z)]=2
        b.box(x,z,.88,.8,0,1.81,'base','cap')
    for x in range(-18,12):
        H[x,152]=3
        if x<6 and x>=-11:
            continue
        H[x,181]=4
    for z in range(152,182):
        H[-18,z]=5
    old=b.hd_mode
    b.hd_mode=True
    rail(b,-17.5,152.5,11.8,152.5)
    rail(b,-17.5,152.5,-17.5,181.5)
    for a,r in ((-18,-11),(6,12)):
        b.box((a+r)/2,181.52,r-a,.3,0,3.6,'brick2','cap')
    for x in range(-11,12,3):
        b.flat(x,163.47,x+1,163.54,0,'white',8)
    for z in (161.85,165.08):
        for x in range(-12,12,2):
            b.flat(x,z,x+2,z+.045,0,'yellow',6)
    for x,z in ((-12,161),(9.45,161.53),(-9.7,165.27),(6.42,165.23)):
        lamp(b,x,z)
    shelter(b,8.2,166.59)
    bench(b,-13.84,169)
    for x,z in ((-10.1,166.12),(-9.55,166.32),(-9.71,165.92),(6.58,170.13),(6.41,170.67)):
        cask(b,x,z)
    for x in (-8,-1.5):
        planter(b,x,166.47)
    for j in (0,1):
        for k in (0,1):
            px,pz=7.4+2.5*j,172.4+2.2*k
            pole(b,px,pz,0,1.27,.08,'iron')
            pole(b,px,pz,1.27,1.46,.56,'bark',18)
            for side in (-1,1):
                bench(b,px,pz+side*.78)
            H[int(px),int(pz)]=2
    # A second, lower roofline and the riverside retaining wall frame the pub.
    rail(b,6.43,171.49,6.43,177.5)
    for x in (-15.1,-12.7):
        bench(b,x,175.13)
    b.hd_mode=old


def replace_fittings(level, table, ix, vertices):
    """Match only the old ironwork. Retain the queue rails, kerbs and pews."""
    import struct
    import numpy as np
    import market_mews
    record=struct.Struct('<i4f6i')
    for i in (98,120):
        room=level.rooms[i]
        rec=table['rooms'][i]
        header=list(record.unpack_from(rec['r44']))
        assert header[0]==header[8]==header[10]==0
        start,n=header[5:7]
        triangles=ix[start:start+n].reshape(-1,3)
        p=vertices['p'][triangles,:3].astype(int)
        remove=np.zeros(len(p),bool)
        if i==98:
            # The two chandeliers are symmetrical and separate from the trusses.
            for x in (118.5,121.5):
                centre=[x*S-room.x,-5251,82.5*S-room.z]
                in_frame=(np.abs(p-centre)<=[443,307,443]).all(axis=(1,2))
                assert in_frame.sum()==804, 'unexpected nave lighting'
                remove|=in_frame
            # Keep the real seats, pads, step and nave floor. Opening up
            # only the tall side panels preserves the seated skeletons.
            layer=vertices['n'][triangles[:,0],3]
            for x in (118,121):
                for z in (81.5,83.5):
                    centre=[x*S-room.x,-2599,z*S-room.z]
                    pew=(np.abs(p-centre)<=[1024,295,512]).all(axis=(1,2))
                    panels=pew&(layer==table['ids'].index(17)+1)
                    assert panels.sum() in (84,88), 'unexpected pew joinery'
                    remove|=panels
        else:
            lamps=market_mews.Street()
            for x in (21.23,25.77):
                for z in (83.12,88.87,95.12,100.8):
                    lamps.lamp(x,z)
            ref=np.array([q for q,*_ in lamps.faces],int)[:,[0,1,2,0,2,3]].reshape(-1,3,3)
            keys={t.tobytes() for t in ref}
            remove=np.array([t.tobytes() in keys for t in p])
            assert remove.sum()==len(ref), 'unexpected market lamps'
        live=triangles[~remove].ravel()
        ix[start:start+len(live)]=live
        header[6:11]=[len(live),start+len(live),0,start+len(live),0]
        rec['r44']=record.pack(*header)+rec['r44'][record.size:]


def nave(b):
    floor=(Y+2304)/256
    for x in (117,118,120,121):
        for z in (81,83):
            # The original floor stopped at the foot of the removed panels.
            b.flat(x,z,x+1,z+1,floor,'oak',lift=3)
            for d in (.05,.95):
                pole(b,x+.095,z+d,floor,floor+2.32,.048,'oak')
                turned(b,x+.095,z+d,[(floor+2.3,.044),(floor+2.42,.071),(floor+2.6,0)],'oak')
                pole(b,x+.385,z+d,floor,floor+1.35,.034,'oak')
                rod(b,(x+.07,z+d,floor+1.58),(x+.405,z+d,floor+1.34),.043,'oak')
                pole(b,x+.39,z+d,floor+1.32,floor+1.41,.044,'gold')
            rod(b,(x+.1,z+.04,floor+2.29),(x+.1,z+.96,floor+2.29),.039,'oak')
            b.box(x+.116,z+.5,.044,.84,floor+1.71,floor+2.14,'oak')
            b.box(x+.296,z+.5,.059,.88,floor+.62,floor+.81,'oak')
            # Open kneeler and a pair of hymn books on the shelf behind each seat.
            b.box(x+.58,z+.5,.147,.75,floor+.036,floor+.26,'oak','wine')
            b.box(x+.049,z+.5,.091,.76,floor+1.32,floor+1.41,'oak')
            for k in (.28,.45):
                b.box(x+.049,z+k,.069,.12,floor+1.4,floor+1.99,'green' if k<.4 else 'wine','bulb')
    for x in (118.5,121.5):
        z=82.5
        y=(Y+5004)/256
        pole(b,x,z,y,y+2.17,.013,'iron',8)
        turned(b,x,z,[(y-.41,0),(y-.24,.074),(y+.07,.094),(y+.33,.044),(y+.44,0)],'gold')
        for j in range(24):
            def at(k,r,h):
                return x+r*cos(k*tau/24),z+r*sin(k*tau/24),y+h
            rod(b,at(j,.41,.07),at(j+1,.41,.07),.026,'iron')
            if j%3:
                continue
            rod(b,at(j,.06,.06),at(j,.417,.06),.014,'iron')
            rod(b,at(j,.15,.12),at(j,.4,.48),.009,'gold',6)
            u,v,_=at(j,.41,0)
            turned(b,u,v,[(y,.025),(y+.19,.062),(y+.22,0)],'gold')
            pole(b,u,v,y+.2,y+1.02,.022,'bulb')
            turned(b,u,v,[(y+1.02,0),(y+1.11,.022),(y+1.32,0)],'yellow',8)


def gaslight(b,x,z):
    turned(b,x,z,[(0,.083),(.18,.086),(.27,.063),(.92,.061),(1.19,.032),
                  (5.67,.029),(5.88,.072),(6.29,.053),(6.4,.18),(6.5,0)],'iron')
    for h in (.94,5.71,6.32):
        pole(b,x,z,h,h+.073,.071,'gold')
    turned(b,x,z,[(6.48,.103),(7.69,.178)],'lantern',8)
    for j in range(8):
        a=j*tau/8
        rod(b,(x+.105*cos(a),z+.105*sin(a),6.46),(x+.181*cos(a),z+.181*sin(a),7.7),.011,'iron',6)
    turned(b,x,z,[(7.67,.211),(7.77,.212),(8.21,.075),(8.38,.023)],'iron',8)
    turned(b,x,z,[(8.31,.013),(8.43,.048),(8.61,0)],'gold',8)


def town_detail(level,table,tree_asset,paint,layers,grid,scene):
    """Fittings on the kerbs of the main route, clear of the bus lanes."""
    from westborough import Borough
    import exterior
    for i in (98,119,120,124,128,132,146,155,164):
        b=scene.setdefault(i,Borough(level.rooms[i]))
        b.ri,b.finish,b.layers,b.tree,b.hd_mode=i,paint,layers,tree_asset,True
        scene[i]=b
        if i==98:
            nave(b)
            continue
        if i==120:
            for x in (21.23,25.77):
                for z in (83.12,88.87,95.12,100.8):
                    gaslight(b,x,z)
        if i==119:
            for x in (20.5,26.5):
                for z in (69.5,77.5):
                    turned(b,x,z,[(21.63,.218),(21.74,.2),(22.05,.083),(22.12,0)],'iron')
            continue
        start=b.r.z//S+1
        if i==128:
            for x in (21.17,25.83):
                for z in (start+4,start+19):
                    lamp(b,x,z,1 if x<23 else -1)
            continue
        for z in (() if i==120 else (start+3.2,start+15.2)):
            for x in (20.81,26.18):
                lamp(b,x,z,1 if x<23 else -1)
        if i in (120,124,132,146,155):
            # House numbers, drain stacks and hanging baskets at street corners.
            for z in (start+3,start+15):
                for x in (15.28,20.66,26.23,30.64):
                    if rv.sector(b.r,int(x),z)[3]>-2:
                        continue
                    pole(b,x,z-.08,.17,7.96,.04,'iron')
                    rod(b,(x,z-.08,4.68),(x,z-.51,4.68),.026,'iron')
                    rod(b,(x,z-.51,4.68),(x,z-.51,3.79),.012,'iron',5)
                    turned(b,x,z-.51,[(3.35,.07),(3.58,.233),(3.68,.24),(3.71,0)],'bark')
                    for k in range(7):
                        a=k*tau/7
                        turned(b,x+.185*cos(a),z-.51+.185*sin(a),
                               [(3.56,0),(3.73,.097),(3.9,0)],'scarlet' if k%2 else 'hedge',6)
        for x in (21.11,25.89):
            for z in (start+6.5,start+18.5):
                b.flat(x-.083,z-.25,x+.083,z+.25,0,'iron',6)
                for k in range(6):
                    b.flat(x-.072,z-.21+.08*k,x+.072,z-.194+.08*k,0,'stone',8)
    exterior.append(table,scene,grid)
