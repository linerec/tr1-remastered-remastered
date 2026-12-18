"""Small reusable performances for timed dialogue, solved on the installed skeletons."""
import math
import numpy as np
import posebank as pb

def bake(bank, data):
    guest = pb.Skeleton(data, 0, 103)
    host = pb.Skeleton(data, 27, 0)
    def stretch(a,b,u):
        return np.array(a)*(1-u)+np.array(b)*u

    def play(sk, motion, t):
        owner = sk is guest
        breath = math.sin(1.65*t)
        shift = math.sin(1.08*t)
        nod = math.sin(2.24*t)
        talk = motion in ('phone','ink','lift','hook')
        write = pb.smooth(t/.7) if motion=='ink' else 0.
        if motion=='hook':
            t=max(0.,1.6-t)
        pickup = pb.smooth((t-.49)/1.03) if motion in ('lift','hook') else 1.
        reach = pb.smooth(t/.47) if motion in ('lift','hook') else 1.
        # One offer, no handshake. The unanswered beat belongs to the guest.
        def hold(start,peak,release,end):
            return pb.smooth((t-start)/(peak-start))*(1-pb.smooth((t-release)/(end-release)))
        greet=motion=='greet'
        offer=hold(.74,1.63,6.94,7.66) if greet and not owner else 0.
        inspect=hold(2.05,2.72,3.38,4.12) if greet and owner else 0.
        acknowledge=hold(.19,.57,.64,1.12) if greet and owner else 0.
        decline=hold(4.35,5.24,7.02,8.75) if greet and owner else 0.
        falter=hold(6.62,7.32,7.98,8.49) if greet and not owner else 0.
        laugh=hold(7.72,8.23,8.83,9.67) if greet and not owner else 0.
        breath+=laugh*.7*math.sin(15*t)
        guide = pb.smooth(t/1.05)*(1-pb.smooth((t-2.4)/1.3)) if motion=='guide' else 0.
        arms = pb.smooth(t/1.10)*(1-pb.smooth((t-1.95)/1.32)) if motion=='welcome' else 0.
        pace = motion=='stride'
        step = math.sin(2*math.pi*t) if pace else 0.
        bow = (12*reach*(1-pickup) + 11*write + 3*acknowledge - 4*decline) if owner else 5*offer-3*laugh
        # Lara walks like a model. The pelvis carries over the standing foot
        # and its free side drops; the hip of the leg going forward leads.
        # Each foot lands close to the line of travel, the shoulders answer
        # the hips, the chest is lifted and the arms hang close.
        catwalk = pace and owner
        sway = math.cos(2*math.pi*t) if catwalk else 0.
        # She rises over a nearly straight standing leg and settles into the
        # double support, where the trailing heel is already up.
        height = -445+26*step*step if catwalk else (-434 if owner else -463)+6*abs(step)
        sk.begin([(-6 if owner else 15)+6*shift-12*sway,height+3*breath,-10+1.7*bow])
        hips = (0,4+3*shift-9*step,2+5*sway) if catwalk else (0,4+3*shift+6*step,2)
        sk.set(0,pb.rotation(hips) @ sk.r[0])
        for a,side in [(1,-1),(4,1)]:
            toe = 35 if side<0 else -36
            up = max(0,math.cos(2*math.pi*t)*side) if pace else 0
            lateral = side*(6+36*up) if catwalk else side*(76 if owner else 106)
            back = max(0.,-side*step) if catwalk else 0.
            ahead = max(0.,side*step) if catwalk else 0.
            foot = [lateral, -54-(38 if catwalk else 47)*up-20*back*back-16*ahead*ahead, side*165*step if pace else toe]
            sk.solve((a,a+1,a+2),foot,np.array([.09*side,-.4,1.]))
            sk.set(a+2, pb.rotation((8*up-14*back*back+10*ahead*ahead,-side*5,0)) @ (sk.r[a+2] if owner else np.eye(3)))
        spine = (1.4*breath-bow, -6-4*shift-9*step-15*guide+7*decline+9*offer, -2-2*shift+4*decline-4*arms)
        if catwalk:
            spine = (3+1.4*breath, -6-4*shift+7*step, -2-2*shift-2*sway)
        # The host lets his vest lead. The half-beat after a refused hand
        # belongs to the audience, before he laughs the refusal off.
        if not owner:
            pride = hold(1.65,2.53,4.64,5.94) if greet else arms
            spine = (spine[0]+6*pride+5*falter,spine[1]-7*pride,spine[2]+3*pride)
            if pace:
                spine = (spine[0]+3,spine[1]-3*step,spine[2]+2.5*step)
        sk.set(7,pb.rotation(spine) @ (sk.r[7] if owner else np.eye(3)))
        neck = 14 if owner else 8
        pitch=-17*write+1.8*nod+(-9 if not owner else 0)+(3 if catwalk else 0)
        pitch+=-8*acknowledge-17*inspect-17*falter+3*decline+6*laugh
        glance=-5*shift-28*guide+10*inspect+12*falter-9*offer
        cant = -6*pickup if talk else -2*shift+5*decline+5*laugh
        if not owner:
            pitch+=5*pride-3*falter-6*offer
            cant+=7*pride-6*falter
            glance+=7*pride-9*laugh
        sk.set(neck,pb.rotation((pitch,glance,cant))
               @ (sk.r[neck] if owner else np.eye(3)))
        for a,side in ([(8,1),(11,-1)] if owner else [(12,1),(9,-1)]):
            wrist = ([side*104.,-438.+5*breath,20.-side*60.*step] if catwalk else
                     [side*113.,-434.+5*breath,31.-side*95.*step])
            roll = 7
            if not owner and not pace:
                # Thumb at the waistcoat while the other hand makes the pitch.
                if side<0 and greet:
                    wrist=stretch(wrist,[-136.,-473.,32.],.74)
                if side>0 and greet:
                    wrist=stretch(wrist,[129.,-483.,21.],.82)
                if side>0 and motion=='guide':
                    wrist=stretch(wrist,[125.,-459.,34.],.74)
            if talk and side>0:
                ear=np.array([61.+3*shift,-651.+2*breath,12.])
                dst=stretch([106,-504,212],ear,pickup)
                wrist=stretch(wrist,dst,reach)
                roll=reach*(82+53*pickup)
            elif talk:
                wrist=stretch([-123.,-448+9*shift,128.],[-98+27*math.sin(.88*t),-467.,120.-5*math.sin(9*t)],write)
                roll=64+10*write
            elif side>0:
                wrist=stretch(wrist,[91,-529+7*breath+44*falter,263-17*falter],offer)
                wrist=stretch(wrist,[231,-541,103],arms)
                roll+=87*offer+58*arms
            else:
                wrist=stretch(wrist,[-272,-584,154],guide)
                wrist=stretch(wrist,[-279,-608,146],arms)
                wrist=stretch(wrist,[-154,-477,42],decline)
                wrist=stretch(wrist,[-146,-485,33],offer)
                roll+=77*guide+65*arms
            sk.solve((a,a+1,a+2),wrist,np.array([.76*side,1.,-.61]))
            sk.set(a+2,pb.rotation((roll, -9*side,-11*side)))
        return sk.pack()
    for name,n,loop in [('lift',49,False),('hook',49,False),('phone',120,True),
                        ('ink',930,False),('poise',158,True),('greet',336,False),
                        ('stride',30,True),('welcome',300,False),('guide',390,False)]:
        for rig,sk in [(0,guest),(27,host)]:
            if (rig and name not in ('welcome','guide','stride','greet')) or (not rig and name in ('guide','welcome')):
                continue
            frames=[play(sk,name,i/30.) for i in range(n)]
            if loop and name!='stride':
                # Smoothly reverse before the seam instead of snapping to a different key.
                frames += frames[-2:0:-1]
            bank.add(rig,'stage.'+name,frames,loop=loop)
    native_cast(bank,data)


def native_cast(bank,data):
    """HD draws some guests outside DrawItem. Give them private native clips."""
    import west_traffic as wt
    roles = [(27,'welcome'),(27,'greet'),(27,'guide'),(27,'stride'),
             (7,'polish'),(7,'survey'),(148,'cuff'),(184,'concern')]
    base = 1429
    business=('leak','pitch','press','aside')
    guests=((16,'nod',7,253),(20,'order',0,307))
    prior=base+len(roles)
    first_guest=prior+1+len(business)
    if len(data.anims) not in (base,prior,prior+1,first_guest,first_guest+len(guests)):
        raise ValueError('Unknown inn cast slots')
    for rig,role in roles[4:]:
        sk = pb.Skeleton(data,rig,0 if rig==184 else 6)
        frames=[]
        n = dict(polish=183,survey=241,cuff=209,concern=155)[role]
        for i in range(n):
            a = math.tau*i/n
            glance = math.cos(a)
            breath = math.sin(2*a)
            turn = math.sin(a)
            rub = math.cos(7*a)
            if rig==184:
                # Keep both hands and the tray level. A searching look, then a small bow.
                sk.begin(sk.root + [2*turn,1.6*breath,0.])
                sk.set(12,pb.rotation((-2+1.3*breath,4*turn,0)) @ sk.r[12])
                sk.set(24,pb.rotation((8+4*breath,-7+9*glance,-4+3*turn)) @ sk.r[24])
            else:
                side = 1 if role=='survey' else -1
                sk.begin(sk.root + [side*16+7*turn,5+2*breath,7])
                for j in (1,4):
                    sk.solve((j,j+1,j+2),sk.p[j+2],np.array([0.,-.3,1.]))
                    sk.set(j+2,sk.r[j+2])
                sk.set(7,pb.rotation((-8+2*breath,side*12+5*turn,4*side)) @ sk.r[7])
                sk.set(14,pb.rotation((-7+9*glance+3*breath,side*11+13*turn,-3*glance)) @ sk.r[14])
                if role=='polish':
                    # Alternately dry the palms on a bar towel below the lip of the bar.
                    wrists=((-38+18*rub,-550+9*turn,129),(16+25*rub,-543-11*rub,141))
                elif role=='cuff':
                    wrists=((-23,-593+8*turn,113),(35+13*rub,-558,92+8*rub))
                else:
                    wrists=((-116,-436+5*breath,43),(113,-527,27+11*turn))
                for joint,sign,pos in [(8,-1,wrists[0]),(11,1,wrists[1])]:
                    sk.solve((joint,joint+1,joint+2),pos,np.array([sign*.88,1.,-.42]))
                    sk.set(joint+2,pb.rotation((55 if role!='survey' else 12,-sign*28,sign*13)) @ sk.r[joint+2])
            frames.append(sk.pack())
        bank.add(rig,'stage.'+role,frames,loop=True)
    # Append after the original eight slots so older staging packs upgrade in place.
    import inn_acting
    host = pb.Skeleton(data,27,0)
    frames = [inn_acting.host(host,i/30.,recoil=True) for i in range(230)]
    bank.add(27,'stage.recoil',frames,loop=False)
    roles.append((27,'recoil'))
    for role in business:
        frames=[inn_acting.host(host,i/30.,business=role) for i in range(181)]
        bank.add(27,'stage.'+role,frames,loop=False)
        roles.append((27,role))
    # Keep working between conversations, on different loop lengths. Feet are
    # planted against the floor, wrists target the table rim and the bar lip.
    for rig,role,idle,period in guests:
        sk=pb.Skeleton(data,rig,idle)
        assert sk.mov[5]==(459 if rig==16 else 531)
        frames=[]
        for i in range(period):
            a=math.tau*i/period
            sway=math.sin(a)
            inhale=math.sin(2*a)
            accent=(.5-.5*math.cos(a))**5
            if rig==16:
                sk.begin([6*sway,-292+2*inhale,0])
                for j,side in [(1,-1),(4,1)]:
                    sk.solve((j,j+1,j+2),(side*68,-54,158+side*29),np.array([side*.1,-.2,1.]))
                    sk.set(j+2,sk.r[j+2])
                sk.set(7,pb.rotation((9+2*inhale,6*sway,2)) @ sk.r[7])
                sk.set(14,pb.rotation((-3+9*accent*math.sin(7*a),-5+11*sway,3*inhale)) @ sk.r[14])
                wrists=[(104,-416-64*accent,193-36*accent),(-73,-405,202)]
            else:
                sk.begin(sk.root+[18*sway,7+2*inhale,19])
                for j in (1,4):
                    sk.solve((j,j+1,j+2),sk.p[j+2],np.array([0.,-.3,1.]))
                    sk.set(j+2,sk.r[j+2])
                sk.set(7,pb.rotation((11+2*inhale,8*sway,0)) @ sk.r[7])
                sk.set(14,pb.rotation((4*inhale,19+12*sway+27*accent,3)) @ sk.r[14])
                wrists=[(-97,-544,228),(115,-537-134*accent,216-84*accent)]
            for j,target in zip((8,11),wrists):
                side=1 if target[0]>0 else -1
                sk.solve((j,j+1,j+2),target,np.array([side*.91,1.,-.44]))
                sk.set(j+2,pb.rotation((67,-side*12,0)) @ sk.r[j+2])
            frames.append(sk.pack())
        bank.add(rig,'stage.'+role,frames,loop=True)
        roles.append((rig,role))
    for key,(_,_,_,frames) in bank.clips.items():
        if key[1].startswith('stage.') and len(set(frames))<2:
            raise ValueError(f'Unperformed role {key}')
    if len(data.anims)>base:
        # Replace only our contiguous tail, after verifying the existing slot layout.
        for j,(rig,role) in enumerate(roles[:len(data.anims)-base],base):
            clip=data.anims[j]
            if clip[8]!=j or clip[1]!=1 or clip[6] or clip[7]!=len(bank.clips[rig,'stage.'+role][-1])-1:
                raise ValueError('Mismatched cast layout, use the original level as input')
        data.frames=data.frames[:data.anims[base][0]]
        data.anims=data.anims[:base]
    for rig,role in roles:
        wt.append(data,bank.clips[rig,'stage.'+role][-1],0)
