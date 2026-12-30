"""Use what the council has already bought."""
from joy_estate import Site, X, Y, Z, M, Kit, np, h, tk, green, cream


def here(p):
    return 5*1024<=p[0]<=110*1024 and 30*1024<=p[2]<=400*1024


def street(k):
    from pack import MESH
    meshes = np.frombuffer(k.sec[b'MESH'],MESH)
    for i,t in enumerate(k.things):
        p = t['p'].astype(float)
        if t['far']<=0 or not here(p):
            continue
        name = k.names[int(t['mesh'])-k.head[3]]
        a = int(t['yaw'])*np.pi/32768
        s = int(t['scale'])/4096
        x,z = (X*np.cos(a)+Z*np.sin(a))*s,(X*np.sin(a)-Z*np.cos(a))*s
        def at(dx,y,dz):
            return p+dx*x+Y*y*s+dz*z
        if name in ('lamp_tall','lamp_double','lamp_old','greens_goal_posts'):
            if name=='lamp_old':
                # The ladder rest through the collar.
                q,r = at(-210,1640,0),at(210,1640,0)
                grip = at(182,1640,0)
            elif name=='greens_goal_posts':
                q,r = at(-1160,970,0),at(1160,970,0)
                grip = at(0,970,0)
            else:
                y = 3880 if name=='lamp_tall' else 4250
                q,r = at(0,y,180),at(0,y,600)
                grip = at(0,y,460)
                k.hold(p,at(0,y-180,0),h.PIPE,-z/s)
            k.hold(q,r,h.BAR)
            k.swing(grip+Y*12,grip,angle=64,use=[],name='west_arm'+str(len(k.add)))
        elif name in ('greens_central_barrier','greens_crash_barrier'):
            a,b = at(0,.69*M,0),at(8*M,.69*M,0)
            k.hold(a,b,h.BEAM,width=.29*s)
        elif name=='greens_washing':
            k.hold(at(-2*M,1.84*M,0),at(2*M,1.84*M,0),h.LINE)
        elif name=='greens_footbridge':
            for j in (-1,1):
                for l in (-1,1):
                    u = (12.5*j+1.02*l)*M
                    k.chute([at(u,6.47*M,1.2*M),at(u,1.07*M,10.2*M)],.094,
                            flags=tk.SOUND|tk.WET,use=[],name='west_return'+str(len(k.add)))
            gantry(Site(k,name,p[0]/1024,p[2]/1024))
        elif name.startswith('yard97_awning'):
            dx,y,dz = meshes[t['mesh']]['c']
            k.spring([at(dx+u,y,dz+v) for u,v in ((-550,-148),(550,-148),(550,148),(-550,148))],
                     use=[],name='west_shade'+str(len(k.add)))
        elif name.startswith('high_leaves.') and not k.surf[int(p[0]/256),int(p[2]/256)]&8:
            leaves(k,p,'west_heap')
    for row in np.frombuffer(k.sec[b'HOLD'],h.HOLD):
        if row['kind']==h.AWNING and here(row['a']):
            off = np.array([row['n'][0],0,row['n'][1]])*min(620,row['room'])
            a,b = row['a'],row['b']
            k.spring([a,b,b-off,a-off],give=.17,use=[],name='west_canvas'+str(len(k.add)))


def gantry(f):
    # Sign fitters reach the outside walk over the parapet at either end.
    f.walk(-10.8,10.8,5.92,-1.66,.89,'metal',.12)
    for x in range(-10,11,2):
        f.art.bars([x,5.48,-1.15],[x,5.75,-2.09],.091,'rust')
        f.art.bars([x,5.75,-2.09],[x,5.75,-1.14],.097,'steel')
    f.block(-2.42,5.82,-2.19,2.42,6.93,-2.08,green)
    with f.art.at(turn=180):
        f.art.letters('RINGWAY',0,6.1,2.21,.56,cream,wide=4.45,deep=.02)
    for j in (-1,1):
        a,b = sorted([j*2.4,j*10.75])
        f.art.rail([(a,5.92,-2.07),(b,5.92,-2.07)],1.01,green,2.1,2)
        f.k.wall(f(a,6.93,-2.07),f(b,6.93,-2.07),.033,1.01)
    f.k.hold(f(-10.75,6.93,-2.09),f(10.75,6.93,-2.09),h.BEAM,width=.075)
    f.k.hold(f(-13.6,7.04,-1.14),f(13.6,7.04,-1.14),h.BEAM,width=.1)
    f.show('gantry')


def leaves(k,p,key):
    # A shallow heap stays below kerb height. Keep the pavement open.
    x,_,z = p
    c = np.array([x,k.ground(x,z),z])
    d = (.75*X+.53*Z)*M
    k.soft(c-d-.09*M*Y,c+d+.102*M*Y,depth=.082,stuff=1,use=[],name=key+str(len(k.add)))
    m = Kit()
    m.lathe([(.51,-.08),(.49,.044),(.3,.1),(.08,.114)],9,'leaves')
    for j in range(7):
        with m.at(.48*np.sin(j*4),.018,.32*np.cos(j*4),turn=j*59,roll=8):
            m.box(-.19,-.045,-.15,.2,.063,.16,'leaves')
    k.attach('raked',c,m,3,repeat=True)


def verges(k):
    """Measure all kerbs in plan. Fill the longest gaps with swept-up leaves."""
    from scipy.ndimage import binary_dilation, distance_transform_edt, maximum_filter, minimum_filter
    from scipy.spatial import cKDTree
    from PIL import Image, ImageDraw
    road = (k.surf[:460,:1620]&8)!=0
    free = ~road & ((k.surf[:460,:1620]&7)!=6) & ((k.surf[:460,:1620]&32)==0)
    free[:20] = free[440:] = False
    free[:,:120] = free[:,1600:] = False
    walk = np.argwhere(free & binary_dilation(road))
    # Keep a boot outside even on the back of a bend.
    busy = Image.new('1',free.shape[::-1])
    mask = ImageDraw.Draw(busy)
    ring = np.frombuffer(k.sec[b'RING'],'<2f4')/256
    for a,n,_,_ in np.frombuffer(k.sec[b'PRSM'],h.PRISM):
        if ring[a,0]<520:
            mask.polygon([(float(z),float(x)) for x,z in ring[a:a+n]],fill=1)
    for a,b,*_ in np.frombuffer(k.sec[b'WALL'],tk.bodies.WALL):
        if min(a[0],b[0])<460*256:
            mask.line([tuple(a[::-1]/256),tuple(b[::-1]/256)],fill=1,width=2)
    for zone in h.zones():
        x,z,u,v = zone.bounds
        mask.rectangle([z/256,x/256,v/256,u/256],fill=1)
    for x,_,z in np.frombuffer(k.sec[b'DOOR'],'<f4').reshape(-1,8)[:,:3]:
        mask.ellipse([z/256-5,x/256-5,z/256+5,x/256+5],fill=1)
    near = distance_transform_edt(~road)
    high = np.repeat(np.repeat(k.h[:230,:810].astype(float),2,0),2,1)
    clear = free & ~np.asarray(busy)
    slots = clear & (distance_transform_edt(clear)>2) & (near<=9)
    slots &= (maximum_filter(high,5)-minimum_filter(high,5)<76)
    xy = np.argwhere(slots)
    th = k.things
    occupied = th['p'][(th['far']>0)&(th['p'][:,0]<460*256)][:,[0,2]]
    xy = xy[cKDTree(occupied).query((xy+.5)*256)[0]>1.5*M]
    first = len(k.sec.get(b'TPTS',b''))//16
    points = np.frombuffer(b''.join(k.points),'<f4').reshape(-1,4)
    contacts = np.vstack([points[row[3]-first:row[3]-first+row[4],[0,2]] for row in k.add])
    distance = cKDTree(contacts/256-.5).query(walk)[0]
    start = distance.copy()
    tree,kerb = cKDTree(xy),cKDTree(walk)
    for _ in range(420):
        index = np.argmax(distance)
        if distance[index]*256<12.5*M:
            break
        cost,choices = tree.query(walk[index],k=24)
        a = xy[choices]
        bonus = (k.surf[a[:,0],a[:,1]]&7)==3
        q = a[np.argmin(cost-2*bonus)]
        if np.linalg.norm(q-walk[index])>14:
            distance[index] = 0
            continue
        leaves(k,(q[[0,0,1]]+.5)*256,'west_rake')
        ids = kerb.query_ball_point(q,90)
        distance[ids] = np.minimum(distance[ids],np.linalg.norm(walk[ids]-q,axis=1))
    contacts = np.frombuffer(b''.join(k.points),'<f4').reshape(-1,4)
    contacts = np.vstack([contacts[row[3]-first:row[3]-first+row[4],[0,2]] for row in k.add])
    after = cKDTree(contacts/256-.5).query(walk)[0]
    print('kerb samples',len(walk),'over 25 m',sum(start*256>25*M),sum(after*256>25*M),
          'over 12.5 m',sum(after*256>12.5*M),'worst m',round(max(after)*256/M,1))
