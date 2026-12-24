from stride import *
origin=V(-5.05,.59,5.05)
seatpos=take('t_seat_aim',228)
def palm(direction,normal):
    y=-unit(direction);z=unit(np.cross(normal,y))
    return np.column_stack((np.cross(y,z),y,z))
def point(keys,t):return np.asarray(parts_cache.setdefault(str(keys),curve(keys) if str(keys) not in parts_cache else None)(t))
parts_cache={}
def key(t,*rows):return point(rows,t)
def ang(t,*rows):
    y,x,z=key(t,*rows)
    return yaw(y)@pitch(x)@roll(z)
def book(t):
    v=key(t,(0,-.004,.279,-.674),(.76,-.004,.279,-.674),(1.04,-.024,.474,-.66),(1.33,-.143,.48,-.628),(1.65,-.259,.286,-.542),(1.90,-.282,.092,-.518),(2.05,-.282,.078,-.518),(2.15,-.354,.063,-.518),(2.23,-.354,.066,-.518),(2.36,-.354,.063,-.518))
    m=ang(t,(0,-1,0,1),(.76,-1,0,1),(1.04,0,-3,14),(1.31,7,-4,46),(1.48,13,-2,44),(1.70,20,0,12),(1.90,22,0,-24),(2.36,22,0,-24))
    return v,m
# Finger split from the reference hand, expressed in the plane of the cover.
def edge(t):
    withdraw=.101*(1-ease(t,.47,.74))+.079*ease(t,1.89,2.08)
    return roll(24)@V(-.088,-.02344,.21615+withdraw)+V(0,.012,0)
pinch=roll(24)@R.from_rotvec([.0248,-.11136,-.055]).as_matrix()@R.from_euler('ZYX',[-52.02,23.372,113.405],degrees=True).as_matrix()
def wake(w):
    p0,m0=seatpos
    pa,ma=w.root[0]-origin,w.rot[0]
    n=170
    out=[]
    for i in range(n):
        t=i/30
        t0=min(t,2.36)
        v,h=book(t0)
        a=ease(t,1.24,3.82)
        b=ease(t,3.94,5.6)
        # Small chin tuck. Roll weight onto the near elbow, sit and turn.
        u=key(t,(0,0,.133,0),(1.37,.004,.133,.002),(2.04,.018,.137,.014),
              (2.67,.06,.145,.036),(3.36,.145,.142,.047),(3.92,.209,.139,.039),
              (4.25,.25,.129,.023),(4.55,.342,.14,.004),(4.90,.484,.251,-.027),
              (5.39,.61,.398,-.005),(5.61,*pa),(6,*pa))
        p=u
        m=blend(m0,ma,a)
        m[0]=blend(m0[0],ang(t,(0,0,-85,1),(1.66,0,-81,2),(2.39,8,-62,-5),
                        (2.96,35,-36,-3),(3.62,77,-15,0),(4.04,87,-12,0),(4.57,92,14,1),
                        (5.37,93,0,1),(5.66,92,-4,0)),ease(t,.07,1.84))
        m[7]=blend(m0[7],ang(t,(0,0,-82,-2),(.66,-6,-81,0),(1.42,-8,-77,-5),
                      (1.98,3,-69,-9),(2.49,17,-37,-10),(2.90,42,-13,-6),(3.64,82,9,2),
                      (4.09,91,6,3),(4.53,94,36,2),(4.86,94,25,-2),(5.4,88,3,-2),(5.66,90,0,0)),ease(t,0,.9))
        m[14]=blend(m0[14],ang(t,(0,-1,-73,1),(.73,-7,-71,0),(1.31,-13,-63,-2),
                       (1.9,-4,-44,-6),(2.46,29,-14,-6),(3.02,56,8,1),(3.72,101,15,-2),
                       (4.02,107,10,1),(4.55,105,27,0),(5.12,102,11,1),(5.66,97,5,2)),ease(t,.15,.93))
        m[[0,7,14]]=blend(m0[[0,7,14]],m[[0,7,14]],ease(t,1.75,2.74))
        m[[0,7,14]]=blend(m[[0,7,14]],ma[[0,7,14]],ease(t,5.12,5.63))
        # Right leg crosses the edge first. Maintain clearance until both
        # knees are outboard, then transfer the weight onto planted feet.
        for k,side in [(4,1),(1,-1)]:
            h0=t-(.22 if k==1 else 0)
            phase=ease(h0,1.67,3.48)
            y=times(h0,[(0,0),(1.9,4),(2.43,29),(2.94,60),(3.48,88),(6,90)])
            y+=side*6
            for j,angles in enumerate([[(0,-87),(1.8,-87),(2.39,-103),(2.78,-99),(3.33,-73),(3.78,-69),(6,-69)],
                                      [(0,-84),(1.8,-84),(2.4,-78),(2.8,-48),(3.41,-3),(3.76,3),(6,1)],
                                      [(0,-38),(1.88,-41),(2.48,-45),(2.84,-27),(3.24,7),(3.69,0),(6,0)]]):
                z=(3 if k==1 else -3) if j==0 else 0
                q=yaw(y)@pitch(times(h0,angles))@roll(z)
                m[k+j]=blend(m0[k+j],q,ease(h0,1.55,2.55))
            target=pa+fk(V(0,0,0),ma)[k+2]
            land=ease(h0,3.05,3.75)
            m[k+2]=blend(m[k+2],ma[k+2],land)
            ik(p,m,k,target,V(1,0,-side*.12),land)
            m[k:k+3]=blend(m[k:k+3],ma[k:k+3],ease(t,5.38,5.65))
        # Support wrist and the hand at the top corner of the near leaf.
        arm=key(t,(0,.427,.115,-.668),(.43,.411,-.096,-.524),(1.19,.404,-.14,-.425),
                (1.64,.412,-.042,-.393),(2.07,.308,.085,-.326),(2.4,.257,.072,-.248),
                (3.25,.156,.066,-.187),(3.68,.121,.065,-.207),(4.3,.144,.067,-.228),
                (4.61,.306,.121,-.252),(5.03,.57,.236,-.243),(5.6,.704,.424,-.25),(6,.704,.424,-.25))
        left_target=v+h@edge(t)
        left_end=key(t,(0,-.352,.066,-.064),(.24,-.313,.136,-.139),(.46,-.203,.286,-.325),(.61,-.135,.31,-.407),(.77,-.092,.284,-.454),
                      (2.15,-.308,.132,-.22),(2.49,-.367,.175,-.289),(3.02,-.166,.214,.076),
                      (3.7,.335,.232,.245),(4.2,.478,.215,.25),(4.68,.664,.219,.212),
                      (5.27,.748,.405,.222),(5.61,.73,.45,.252),(6,.73,.45,.252))
        grasp=ease(t,.33,.62)*(1-ease(t,1.87,2.32))
        left=left_end+(left_target-left_end)*grasp
        for k,target,pole in [(8,arm,V(.29,-.22,1.0)),(11,left,V(-1,-.16,1.25))]:
            first=ease(t,0,.44 if k==8 else .43)
            last=ease(t,4.38 if k==11 else 4.53,5.59)
            down=V(0,-1,0)
            if k==8:
                pole=unit(pole*(1-a)+V(-.82,-.5,-.92)*a+V(.8,0,-.8)*np.sin(a*np.pi))
                palmgoal=palm(V(.9,-.35,.04),V(.1,1,0))
                m[10]=blend(m0[10],palmgoal,ease(t,1.38,2.34))
            else:
                u=ease(t,2.55,3.72)
                s=ease(t,1.01,1.61)
                pole=unit((pole*(1-s)+V(.13,-.82,1.39)*s)*(1-u)+V(-.8,-.4,.95)*u)
                m[13]=blend(m0[13],h@pinch,ease(t,.03,.5))
                m[13]=blend(m[13],palm(V(1,-.18,-.2),down),ease(t,2.28,3.7))
            # Preserve the source arm twist as the shoulder turns.
            j=fk(p,m)
            ik(p,m,k,target,pole,first)
            if k==8: m[k:k+3]=blend(take('t_seat_aim',min(275,228+i))[1][8:11],m[k:k+3],ease(t,.55,1.65))
            m[k:k+3]=blend(m[k:k+3],ma[k:k+3],last)
        out.append((p+origin,m.copy(),v+origin,h))
    M=np.array([f[1] for f in out])
    for k in range(8,14):
        ms=rot(gaussian_filter1d(M[:,k],1.8,axis=0,mode='nearest')).as_matrix()
        for i in range(n):out[i][1][k]=ms[i]
    # Reproject after smoothing so the moving edge stays between the fingers.
    for i,(p,m,v,h) in enumerate(out):
        t=i/30
        lock=ease(t,.48,.63)*(1-ease(t,1.89,2.10))
        if lock>0:
            ik(p,m,11,v+h@edge(t),fk(p,m)[12]-fk(p,m)[11],lock)
            m[13]=blend(m[13],h@pinch,lock)
    # Uncurl in the direction of the forearm once the edge has slid free.
    for i,(p,m,v,h) in enumerate(out):
        j=fk(p,m)
        t=i/30
        f=unit(j[13]-j[12])
        v=-m[13,:,1]
        u=ease(t,1.92,2.23)*(1-ease(t,3.26,4.32))
        m[13]=blend(m[13],around(v,f)@m[13],.87*u)
    # The actual actor uses 10-bit YXZ angles and integer world positions.
    # Close the chain against those angles, not the unquantized IK result.
    # Correct the rigid prop only while it is supported by the pads.
    for i,(p,m,v,h) in enumerate(out):
        t=i/30
        lock=ease(t,.58,.74)*(1-ease(t,1.87,1.94))
        if not lock: continue
        frame=chain(unpack(packed(local(m))))
        root=(np.round((p-origin)*434)+np.round(origin*434))/434
        contact=fk(root,frame)[13]
        angle=frame[13]@pinch.T
        touch=edge(.8)+roll(24)@V(0,-.00054,-.00083)
        centre=touch+roll(24)@V(0,.005,-.12)
        # Centres of pressure are less sensitive than the wrist to rounding.
        exact=contact+angle@(centre-touch)
        axes=blend(h,angle,lock*.55)
        out[i]=(p,m,v*(1-lock)+(exact-axes@centre)*lock,axes)
    return out
