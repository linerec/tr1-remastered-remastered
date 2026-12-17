"""Two-person dialogue clips, sampled at 30 Hz from local HD skeletons."""
import math

import numpy as np
import posebank as pb


def bake(bank, data):
    hero = pb.Skeleton(data, 0, 103)
    for role, rig, idle, seconds in (
        ('callum', 9, 6, (7.15, 4.8, 2.45, 5.6)),
        ('geoffrey', 32, 7, (4.6, 4.25, 3.5, 3.5)),
    ):
        peer = pb.Skeleton(data, rig, idle)
        for line, duration in enumerate(seconds, 1):
            for model, sk in ((0, hero), (rig, peer)):
                # Hold the last frame through the mixer tail. All lines meet
                # in the same stance so neither listener returns to idle.
                frames = [pose(sk, model, role, line, i/30., duration)
                          for i in range(math.ceil(duration*30)+1)]
                bank.add(model, 'hire_{}.{:d}'.format(role, line), frames)


def pose(sk, model, role, line, t, duration):
    def beat(a, b, c, d):
        return pb.smooth((t-a)/(b-a)) * pb.smooth((d-t)/(d-c))

    active = beat(0, .22, duration-.25, duration)
    breath = math.sin(t*2.39) * active
    sway = math.sin(t*1.64) * active
    lad = role == 'callum'
    chest, head, legs = (1, 2, (10, 13)) if model == 32 else (7, 14, (1, 4))
    arms = (3, 6) if model == 32 else (8, 11)
    if not model:
        arms = (11, 8)
    # Hands are wrist targets in model space, left and right on the X axis.
    # Shifting the hips leaves both soles anchored to their original marks.
    if not model:
        offer = sales = cases = question = lean = secret = nod = amused = 0.
        if line == 1:
            offer = beat(.32, 1.26, 1.8, 2.57) if lad else beat(.32, .82, 1.25, 1.99)
            sales = beat(2.59, 3.27, 4.99, 5.61) if lad else beat(1.92, 2.57, 3.25, 3.89)
            question = beat(5.70, 6.29, 6.81, 7.15) if lad else beat(3.4, 3.83, 4.23, 4.6)
        elif line == 2:
            lean = beat(1.31, 2.2, 3.45, 4.21)
            amused = beat(2.68, 3.33, 3.77, 4.19)
        elif line == 3:
            if lad:
                nod = beat(.03, .25, .32, .57)
                cases = beat(.45, 1.08, 1.71, 2.36)
            else:
                secret = beat(.02, .75, 2.23, 3.2)
                amused = beat(1.22, 1.9, 2.59, 3.28)
        else:
            amused = beat(1.98, 2.71, 3.25, 4.47) if lad else beat(.48, .78, 1.6, 2.31)
            nod = beat(duration-.93, duration-.63, duration-.51, duration-.1)
        root = (-17+6*sway+13*sales, -428+2*breath, -15+9*secret)
        body = (-2-5*lean-9*secret+3*amused, 9-16*offer-12*cases+4*sway, 3-5*sales)
        face = ((3 if lad else 12)+1.6*breath+4*offer-7*nod+3*amused,
                -3-13*offer+6*amused+5*cases, -2-7*question+6*secret-4*amused)
        left = (-116-37*sales, -448-87*sales+4*breath, 30+98*sales)
        right = (102+73*offer+40*sales-39*cases, -451-167*offer-106*sales-40*cases+36*question,
                 33+64*offer+78*sales+99*cases)
        wrists = ((18+65*sales, -15, 16+35*sales), (13+103*offer+88*sales+27*cases, 18, -21-37*sales))
    elif lad:
        perk = mum = check = plead = joy = jeans = point = 0.
        if line == 1:
            perk = beat(2.54, 3.04, 3.8, 4.41) + beat(5.78, 6.31, 6.85, 7.15)
            check = .35*beat(4.45, 4.93, 5.13, 5.7)
        elif line == 2:
            perk = beat(.03, .42, .84, 1.26)
            check = beat(1.18, 1.56, 1.91, 2.36)
            mum = beat(1.83, 2.49, 3.81, 4.76)
            plead = beat(2.46, 3.14, 4.09, 4.74)
        elif line == 3:
            joy = .63*beat(.47, .76, 2.04, 2.45)
        else:
            joy = beat(0, .33, .52, .9)
            jeans = beat(1.61, 2.08, 2.85, 3.36)
            plead = .62*beat(3.02, 3.38, 3.51, 3.87)
            point = beat(3.9, 4.53, 5.11, 5.57)
        root = (14+9*sway-22*point, -475+3*breath-12*joy+15*jeans, -31+12*mum)
        body = (-3-9*perk-9*mum-13*jeans+7*joy, -9+24*check+27*point, -5+10*joy+4*perk)
        face = (-5+3*breath+5*perk+10*joy-40*jeans-5*mum, 2+51*check-9*jeans-39*point+4*sway,
                5-14*perk-6*jeans+5*plead-8*point)
        # Two little pats to make sure these are still his own trousers.
        pat = jeans*(beat(2.16, 2.34, 2.37, 2.52)+beat(2.52, 2.7, 2.73, 2.88))
        left = (-134+40*perk-20*plead+31*jeans+28*pat-122*point,
                -462-113*perk-163*plead-14*jeans+25*pat-192*point,
                36+104*perk+116*plead+66*jeans-42*pat+75*point)
        right = (123-15*jeans+6*sway, -448+34*jeans+8*breath, -36+18*perk)
        wrists = ((21+90*plead+46*perk+58*point, -32-24*point, 13+61*plead+21*point), (9, 0, -3))
    else:
        # The gatekeeper takes one beat too long to answer. On hearing
        # "accounts" he stands to attention and checks the time on his cuff.
        bow = wait = wary = turn = snap = cuff = 0.
        if line == 1:
            bow = .52*beat(.23, .63, .78, 1.35)
            wait = beat(2.29, 2.98, 3.83, 4.55)
        elif line == 2:
            wait = beat(.06, .48, 1.26, 1.68)
            turn = beat(1.49, 1.89, 2.19, 2.7)
            wary = beat(2.24, 2.95, 3.7, 4.21)
        elif line == 3:
            wary = beat(.03, .65, 1.78, 2.21)
            snap = beat(1.91, 2.17, 3.14, 3.5)
        else:
            snap = beat(.0, .16, .56, .94)
            cuff = beat(.42, 1.08, 1.72, 2.38)
            bow = beat(2.21, 2.76, 2.92, 3.49)
        root = (-5+3*sway, -546+2*breath-11*snap+10*bow, 9+9*wary+11*bow)
        body = (-3-10*wary+3*snap-15*bow-3*cuff, 5+11*turn-6*cuff, 1-2*wait)
        face = (-15+7*wait-6*wary+6*snap-25*bow-24*cuff+breath,
                1+40*turn-18*cuff-7*wait, -2+7*wait-5*wary+3*bow)
        left = (-189+68*wait+128*cuff+85*bow, -544-117*wait-271*cuff-157*bow+4*breath,
                72+101*wait+172*cuff+110*bow-79*snap)
        right = (192-11*bow+5*sway, -530+9*breath, -19-19*snap-43*bow)
        wrists = ((19+72*wait+46*cuff+60*bow, 17+63*cuff+39*bow, 4+45*cuff), (2, -6, -8))

    sk.begin(root)
    sk.set(0, pb.rotation((0, body[1]*.36, body[2]*.4)) @ sk.r[0])
    for leg, side in zip(legs, (-1, 1)):
        sk.solve((leg, leg+1, leg+2), sk.p[leg+2], np.array([.27*side, -.22, 1.]))
        sk.set(leg+2, sk.r[leg+2])
    sk.set(chest, pb.rotation(body))
    sk.set(head, pb.rotation(face))
    for arm, side, target, hand in zip(arms, (-1, 1), (left, right), wrists):
        sk.solve((arm, arm+1, arm+2), target, np.array([.83*side, .61, -.72]))
        sk.set(arm+2, pb.rotation(hand))
    return sk.pack(bounds=(-490,490,-1220,110,-560,580))
