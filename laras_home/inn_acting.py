"""Seated acting on the inn set. Solve in the installed rig's own world space."""
import math
import struct
import numpy as np
import posebank as pb


def host(actor, t, speaking=False, recoil=False, business=""):
    # Plant the boots. Let the hips lead, with the chin a little too high.
    phase = math.sin(2*math.pi*t/6.)
    breath = math.sin(4*math.pi*t/6.)
    def beat(start,peak,hold,end):
        return pb.smooth((t-start)/(peak-start))*(1-pb.smooth((t-hold)/(end-hold)))
    if recoil:
        # She flicks the cheque at 5.64. Track it with the eyes, pull the
        # shoulder back, glance at the laptop, then straighten the waistcoat.
        flinch = beat(5.72,6.04,6.11,6.49)
        follow = beat(5.66,6.37,6.94,7.56)
        smooth = beat(6.51,6.91,7.06,7.59)
    else:
        flinch = follow = smooth = 0.
    if speaking:
        bow = beat(.12,.51,.68,1.24)
        boast = beat(1.44,2.06,2.38,2.96)
        indicate = beat(2.52,3.07,3.65,4.41)
        quip = beat(4.28,4.89,5.32,5.95)
        shrug = beat(5.66,6.02,6.32,6.99)
        phase = math.sin(2*math.pi*t/7.2)
        breath = math.sin(4*math.pi*t/7.2)
    else:
        bow = boast = indicate = quip = shrug = 0.
    # Each of these six-second studies is re-timed by the script. Keep the
    # feet and hip hand planted until the thought changes.
    lean=swivel=cock=chin=avert=tip=0.
    reach=np.zeros(3)
    if business=='leak':
        # Sell the seat, hear the drip, look at the ceiling, concede one word.
        offer=beat(.3,1.08,2.39,3.4)
        notice=beat(4.25,4.61,5.05,5.42)
        concede=beat(5.26,5.58,5.73,6.)
        chin=7*offer+17*notice-13*concede
        avert=-23*notice+9*concede
        lean=5*offer-7*concede
        cock=-6*notice+5*concede
        reach=offer*np.array([-92.,-94.,142.])
        tip=36*offer
    elif business=='pitch':
        # Present the machine with a flourish. The kettle steals his audience.
        boast=beat(.05,.39,.69,1.12)
        indicate=beat(.91,1.43,2.35,3.12)
        shrug=beat(3.01,3.42,3.64,4.04)
        shout=beat(3.20,3.78,4.79,5.62)
        fade=beat(5.08,5.36,5.56,6.)
        swivel=-29*shout
        avert=-59*shout+14*fade
        chin=-10*fade
        cock=5*shout
        reach=shout*np.array([48.,-70.,60.])
    elif business=='press':
        # Ask for a yes. Catch up with the refusal halfway through objecting.
        expect=beat(.04,.54,1.23,2.18)
        ask=beat(.23,.85,1.49,2.51)
        objecting=beat(3.05,3.52,4.13,5.30)
        loss=beat(4.26,4.83,5.34,6.)
        lean=-10*expect-9*objecting+5*loss
        chin=-10*expect-8*objecting-13*loss
        cock=-6*expect+9*loss
        avert=12*ask+18*loss
        reach=ask*np.array([56.,-97.,103.])+objecting*np.array([-48.,-132.,94.])
        tip=47*ask+28*objecting
    elif business=='aside':
        # Watch her go, then lean towards the barman and wait for sympathy.
        watch=beat(-.4,.06,.44,1.53)
        turn=beat(.36,1.29,4.91,6.)
        ask=beat(.86,1.29,2.51,3.18)
        shrug=.34*beat(2.18,2.54,2.71,3.18)
        loss=beat(4.04,4.44,5.01,5.81)
        swivel=35*watch-35*turn
        avert=47*watch-64*turn
        chin=-7*watch-11*turn+2*ask-7*loss
        lean=-9*ask
        cock=6*ask-8*loss
        reach=ask*np.array([47.,-63.,59.])
        tip=29*ask
    actor.begin([20+11*phase-20*indicate-28*flinch, -460+4*breath+12*bow+16*flinch, -8+9*phase+20*bow-46*flinch])
    actor.set(0,pb.rotation((0,9+4*phase,5+3*phase)) @ actor.r[0])
    for i,side in [(1,-1),(4,1)]:
        actor.solve((i,i+1,i+2),[107*side,-56,52 if side<0 else -71],np.array([.18*side,-.3,1.]))
        actor.set(i+2,pb.rotation((0,side*11,0)))
    actor.set(7,pb.rotation((5+lean+13*flinch-12*bow+5*boast-9*quip+2*breath,
                              -10+swivel+7*phase-14*indicate+10*boast-14*follow,-6-4*phase+7*shrug+11*flinch)))
    actor.set(8,pb.rotation((9+chin-18*follow-9*flinch-18*bow+5*boast-22*indicate-6*quip+2*breath,
                              2+avert+6*phase-40*indicate+8*quip-39*follow, -6+cock-6*quip+9*flinch+9*shrug)))
    left=np.array([-101.,-488.,57.])+reach
    left+=boast*np.array([80.,-151.,57.])+indicate*np.array([-75.,-92.,122.])
    left+=quip*np.array([59.,-149.,128.])+shrug*np.array([-74.,-125.,83.])
    left+=flinch*np.array([-99.,-103.,43.])+smooth*np.array([69.,-112.,77.])
    actor.solve((9,10,11),left,np.array([-1.,.62,-.29]))
    actor.set(11,pb.rotation((73+tip+40*boast+24*smooth,12+34*boast-49*indicate,24-40*shrug)))
    hip=np.array([131.+68*flinch,-453.-13*shrug-72*flinch+4*breath,7.+6*phase])
    actor.solve((12,13,14),hip,np.array([1.,.32,-.85]))
    actor.set(14,pb.rotation((7,-12,0)))
    return actor.pack()


def perform(data, mot):
    import west_traffic as wt
    actor = pb.Skeleton(data,27,0)
    if actor.mov[5]!=214:
        raise ValueError('Unexpected contact skeleton')

    # The speaking take and the continuous wait loop share an endpoint.
    for expected,seq in [(1427,[host(actor,i/30.,True) for i in range(217)]),
                         (1428,[host(actor,i/30.,False) for i in range(180)])]:
        if wt.append(data,seq,0)!=expected:
            raise ValueError('Unexpected contact animation slot')

    sk = pb.Skeleton(data,0,103)
    bank = pb.Bank()

    def act(seat=1., focus=0., palm=0., chin=0., breath=0.):
        # Sit back with the knees asymmetrical. Both heels stay put during the transfer.
        fold = math.sin(math.pi*seat)
        sk.begin([-7+7*focus, -431+161*seat+3*breath, -12-157*seat])
        sk.set(0,pb.rotation((0, 4-6*focus, 0)) @ sk.r[0])
        for a,side in [(1,-1),(4,1)]:
            foot = [side*(77 if side<0 else 58),-54,14 if side<0 else 48]
            sk.solve((a,a+1,a+2), foot, np.array([.055*side,-1.,1.]))
            sk.set(a+2, pb.rotation((0,-side*4,0)) @ sk.r[a+2])
        lean = 11*seat-27*focus-26*fold+1.2*breath
        sk.set(7,pb.rotation((lean, 5-10*focus, -4+6*focus)) @ sk.r[7])
        sk.set(14,sk.r[14])
        for a,side in [(8,1),(11,-1)]:
            arm = sk.pos(a)
            rest = np.array([206.,-422.,-126.]) if side>0 else np.array([-91.,-333.,-64.])
            lap = np.array([side*67.,-319.,-29.])
            hand = rest+(lap-rest)*focus
            if side>0:
                hand += (arm+np.array([58.,48.,151.])-hand)*palm
                hand += (sk.pos(14)+np.array([48.,69.,66.])-hand)*chin
            target = np.array([side*111.,-426.,52.+95*fold])*(1-seat)+hand*seat
            sk.solve((a,a+1,a+2), target, np.array([.72*side,1.,-.68]))
            wrist = pb.rotation((33*seat+31*palm, -12*side, -10*side)) @ sk.r[a+2]
            if side>0:
                # The hand rests along the rolled arm. Move the fingertips towards
                # the knee as the elbow comes in, keeping them above the upholstery.
                if chin:
                    wrist = pb.rotation((145,-78,4))
                elif not palm:
                    wrist = pb.rotation(((83-29*focus)*seat, -19*seat, 0)) @ pb.rotation((0,58*seat,0))
            sk.set(a+2, wrist)
        return sk.pack()

    # Adjacent keys interpolate between reclined, upright and intent. Independent
    # rows for the hand gestures let the speech clock and posture overlap.
    bank.add(0,'inn.sit',[act(seat=pb.smooth(i/44)) for i in range(45)])
    for name,kw in [('listen',{}),('palm',dict(palm=1)),('chin',dict(chin=1)),('breath',dict(breath=1))]:
        bank.add(0,'inn.'+name,[act(focus=i/12,**kw) for i in range(13)])
    def cheque(i):
        t=i/30.
        def ramp(a,b):
            return pb.smooth((t-a)/(b-a))
        lift = ramp(.34,.91)
        toss = ramp(1.82,2.08)
        settle = ramp(2.13,2.71)
        focus = .25+.16*lift+.55*toss-.84*settle
        act(focus=focus)
        grip = np.array([104.,-341.-92*lift, -68.+49*lift])
        grip += np.array([11.,-51.,85.])*toss
        want=grip*(1-settle)+sk.pos(10)*settle
        sk.solve((8,9,10),want,np.array([.83,1.,-.5]))
        sk.set(10,pb.rotation((79+37*lift-44*toss,-58+27*toss,-15)))
        return sk.pack()
    bank.add(0,'inn.cheque',[cheque(i) for i in range(83)])
    import cinema_motion
    cinema_motion.bake(bank, data)
    import hire_acting
    hire_acting.bake(bank, data)
    count = struct.unpack_from('<I',mot,8)[0]
    extra = {}
    for (rig,name),(joints,contact,loop,seq) in bank.clips.items():
        mot.extend(struct.pack('<48sHHHhI',name.encode(),rig,joints,len(seq),contact,loop))
        extra.setdefault(name, []).append(dict(rig=rig, joints=joints, ticks=len(seq), contact=contact, loop=loop, offset=len(mot)))
        mot.extend(b''.join(seq))
    struct.pack_into('<I',mot,8,count+len(bank.clips))
    return extra
