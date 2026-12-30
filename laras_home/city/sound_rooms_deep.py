"""Station Square, High Street and the last car. The clock and the trains live in city_deep_sound.cpp.
Set KD_TAKES to a directory of the 26 approved dry mono kd_pa_NN.wav files to add the announcements.
"""
import math
import os
from pathlib import Path
import wave

import numpy as np

import sound_kit as k

SR = 24000
pi = math.pi


def time(sec):
    return np.arange(round(sec*SR))/SR


def unit(x):
    return x/(x.std()+1e-10)


def grain(r, t, lo, hi):
    return unit(k.bp(r.standard_normal(len(t)), SR, lo, hi))


def tone(f):
    return np.sin(k.TAU/SR*np.cumsum(f))


def at(x, sec, y, g=1.):
    k.put(x, y, round(SR*sec), g)


def hit(r, f, decay, hard=.5, metal=False):
    # The surface, and a very short unpitched sound at the contact.
    t = time(min(4, decay*6))
    modes = np.array([1, 1.51, 2.83, 4.15, 5.88, 8.7] if metal else [1, 1.83, 3.24, 5.19, 8.03, 11.7])
    x = k.struck(r, len(t), SR, f*modes, [1, .7, .57, .31, .4, .2], decay/modes**.47,
                 .00007+.00065*(1-hard)**2, .004 if metal else .043)
    return x + grain(r, t, 230, 900+hard*8100)*(.17+.36*hard)*np.exp(-t/.004)


def weight(r, f, decay):
    # A distributed contact over a patch of floor or rail. No one note survives the blow.
    t = time(5*decay)
    x = grain(r,t,.51*f,2*f)*np.exp(-t/decay)
    x += grain(r,t,1.9*f,7*f)*.58*np.exp(-2*t/decay)
    x += .51*tone(f*(.93+.81*np.exp(-t/.007)))*np.exp(-t/decay)
    return x*k.ease(t/.0012)


def step(r, heel, wood=False):
    x = np.zeros(int(.52*SR))
    f = r.uniform(94,150)
    # Leather edge, the body coming down, then the ball of the foot a little later.
    at(x,.002,weight(r,f,.027),.9)
    at(x,.001,weight(r,r.uniform(460,860),.007),.68 if heel else .24)
    at(x,.003,hit(r,329 if wood else 690,.008,.86),.44 if heel else .17)
    t = time(.104)
    at(x,0,grain(r,t,1850,7200)*np.exp(-t/.008),.76 if heel else .18)
    a = r.uniform(.063,.126)
    at(x,a,weight(r,f*1.51,.019),.47)
    at(x,a+.003,weight(r,560,.009),.32)
    t = time(.164)
    rub = grain(r,t,683,4000)*np.sin(pi*t/.164)**2*(.76+k.drift(r,len(t),SR,92,.41))
    at(x,a*.72,rub,.047 if heel else .108)
    if wood:
        at(x,.012,hit(r,162,.031,.35),.53)
    return x


def circle(r, name):
    seconds = dict(full=23, half=26, platform=21, tiles=24, air=27, stairs=25, vent=22, wind=20,
                   rolling=24, motors=20, joints=22, iron=21)[name]
    t = time(seconds)
    n = len(t)

    def air(f, width=.7):
        return unit(k.shape(r.standard_normal(n), SR, lambda q: k.hump(q, f, width)*k.high(q, 32)))

    def move(rate, amount):
        return 1+k.drift(r, n, SR, rate, amount)

    if name in ('full', 'half', 'platform'):
        # Broad body, then little patches of brighter, nearer conversation. No syllable has text.
        many, rt = dict(full=(91, 3.5), half=(32, 2.8), platform=(49, 1.65))[name]
        x = unit(k.people(r, SR, seconds, many, near=0, shout=.035))
        x = k.shape(x, SR, lambda f: k.low(f, 2320)*k.high(f, 132))
        x = unit(k.in_room(x, k.room(r, SR, rt, 2600, .036), .51, .94, True))
        x += unit(k.people(r, SR, seconds, 9, near=1))*move(.27, .24)*(.39 if name=='full' else .43)
        x += air(131)*.14+air(760, 1.3)*.11+air(2560,.68)*move(.77,.19)*.064
    elif name == 'tiles':
        x = np.zeros(n)
        for _ in range(42):
            start, stride = r.uniform(0, seconds), r.uniform(.37, .61)
            pace_gain, heel = r.uniform(.28, 1.1), r.random() < .6
            for j in range(12):
                at(x, start+j*stride+r.normal(0, .016), step(r, heel), pace_gain*(.13+math.sin(j*pi/12)**2)*r.uniform(.7, 1.1))
        x = k.in_room(x, k.room(r, SR, 1.9), .74, .57, True)
    elif name == 'air':
        x = air(78)*move(.12, .12)+air(340, 1.4)*.245+air(1450)*move(.27, .16)*.064
        x += .12*np.sin(k.TAU*100*t)+.042*np.sin(k.TAU*201*t)
    elif name == 'stairs':
        # 45 wooden treads in 25 seconds. A loose link goes round every fifteen.
        x = air(82, .49)*1.1+air(293)*.33+air(1210)*.085+.26*np.sin(k.TAU*148*t)
        for j in range(45):
            a = j/1.8
            at(x, a, weight(r, 113, .064), 2.93)
            at(x, a+.073, hit(r, 403, .014, .68, True), 1.04 if j%15 else 2.14)
            at(x, a+.116, weight(r, 240, .018), 1.21)
    elif name == 'vent':
        x = (air(92, .34)+.33*air(510)+.13*air(1530))*move(.19, .1)
        x += .29*np.sin(k.TAU*73*t+.8*np.sin(k.TAU*t/seconds))+.16*np.sin(k.TAU*219*t)
    elif name == 'wind':
        x = air(69)*move(.59, .14)+air(217)*move(.41, .23)*.56+.23*air(920, 1.35)*move(1.5, .23)
    elif name == 'motors':
        x = air(151, .35)*.32+air(810)*.14
        for f,g in [(97, .7), (194, .32), (388, .16), (681, .12), (1258, .069)]:
            x += g*np.sin(k.TAU*f*t+.23*np.sin(k.TAU*4*t))*move(.24, .075)
    else:
        slow = name=='iron'
        x = air(77)*.74+air(174, .44)*.67+air(533)*.28+air(1900)*(.08 if slow else .14)
        if name=='rolling':
            x += air(875, .051)*move(.51,.32)*.16+air(212, .16)*.41
        else:
            pairs = 10 if slow else 21
            for j in range(pairs):
                for dt,g in [(0, 1), (.29 if slow else .149, .79), (.69, .29)]:
                    a = j*seconds/pairs+dt+r.uniform(-.008,.008)
                    at(x, a, weight(r, 105, .047), g*2.79)
                    at(x, a+.008, weight(r, 561, .021), g*1.37)
                    at(x, a+.015, hit(r, 733, .023, .83, True), g*.56)
                    at(x, a+.034, weight(r, 167, .037), g*.94)
            if slow:
                x += air(364, .024)*.18*move(.34,.45)
    # Start the ADPCM state at a quiet crossing. All filters and lay-ins already wrap.
    x = k.shape(x, SR, lambda f: k.low(f, 5550, 6)*k.high(f, 36))
    return np.roll(x, -int(np.argmin(abs(x)+abs(np.roll(x,-1))+abs(np.roll(x,1))))), SR


for bed in ('full','half','platform','tiles','air','stairs','vent','wind','rolling','motors','joints','iron'):
    k.sound('kd_'+bed, loop=True, rate=16000, bend=0)(lambda r,i,name=bed: circle(r,name))


def stock(r, name):
    if name in ('brake','groan'):
        ghost = name=='groan'
        t = time(10.7 if ghost else 3.3)
        env = np.interp(t/t[-1], [0,.06,.28,.42,.65,.91,1], [0,.3,.94,.47,.8,.45,0])
        x = grain(r,t,66,380)*.28+grain(r,t,730,4030)*(.045 if ghost else .17)
        for f,a in ([(93,.88),(143,.5),(285,.32),(397,.19),(851,.061)] if ghost else
                    [(344,.48),(741,.57),(1122,.23),(1823,.22),(2788,.11)]):
            wobble = k.drift(r,len(t),SR,4,.003)
            wave = tone(f*(1+wobble+.017*np.sin(1.8*t)-.036*t/t[-1]))
            x += a*wave*(.72+.24*np.sin(14*t+r.random()*5)+k.drift(r,len(t),SR,8,.23))
        if not ghost:
            x += grain(r,t,480,5800)*.32*k.ease(t/.08)*np.exp(-t/.86)
        return x*env, SR
    if name in ('open','close'):
        t = time(1.57)
        x = grain(r,t,610,5100)*np.exp(-t/.27)*.22
        x += grain(r,t,92,553)*k.arc(len(t),.36,.65,SR)*.19
        for a,f,g in [(0,257,.58),(.088,137,.51),(.94,157,.53),(1.06,99,1.7),(1.092,181,.77),(1.17,480,.29)]:
            at(x,a,hit(r,f,.051,.5),g*(1 if name=='close' or a<.2 else .54))
        return x,SR
    if name=='points':
        x = np.zeros(SR*2)
        for a,g in [(0,1),(.13,.77),(.31,.46),(.82,.8),(.97,.61),(1.3,.37)]:
            at(x,a,weight(r,87,.076),g*1.55)
            at(x,a+.012,weight(r,520,.031),g*.81)
        return x,SR
    if name=='far':
        t = time(9)
        x = grain(r,t,55,167)+.36*grain(r,t,208,610)+.075*grain(r,t,850,1460)
        x += .21*tone(329-13*np.tanh(t-4))
        for a in np.arange(.1,8,.72):
            at(x,a,hit(r,110,.09),2)
        return x*np.sin(pi*t/9)**2, SR
    t = time(.64)
    f = (513 if name=='strap' else 177)*r.uniform(.88,1.17)*(1+.17*np.sin(7*t)+k.drift(r,len(t),SR,34,.013))
    x = (.54*tone(f)+.29*tone(f*2.07)+.11*tone(f*4.2)+.48*grain(r,t,203,1520))
    return x*k.arc(len(t),.15,.43,SR)*(.6+.4*np.cos(29*t)),SR


for item in ('brake','open','close','points','far','strap','groan','spring'):
    k.sound('kd_'+item, 4 if item in ('strap','spring') else 1, rate=20000, near=7, reach=92)(
        lambda r,i,name=item: stock(r,name))


# The metal and woodwork of the hall, followed by the small business in city_deep_folk.cpp.
# (seconds, lowest mode, decay, strength), negative frequencies are wood or leather.
blows = {
    'kd_ticket': [(0,1380,.011,.7),(.033,-374,.017,1),(.11,810,.021,.54)],
    'kd_gate': [(0,586,.027,.74),(.19,-167,.065,1),(.38,242,.071,.82),(.46,811,.028,.31)],
    'kd_brass': [(0,1087,.12,1),(.094,2441,.14,.7),(.152,1741,.09,.39),(.191,2241,.076,.19)],
    'kd_minute': [(0,1552,.011,.51),(.088,-237,.022,.87),(.149,937,.018,.25)],
    'kd_door': [(0,-162,.18,1),(.062,285,.095,.46),(.21,544,.071,.19)],
    'df_coin': [(0,-224,.023,.64),(.006,2822,.042,.41),(.047,1533,.027,.26)],
    'df_snap': [(0,1164,.012,1),(.009,-441,.016,.8)],
    'df_click': [(0,810,.008,.83),(.018,-387,.016,1),(.065,921,.013,.47),(.123,-440,.01,.24)],
    'df_bucket': [(0,430,.086,.47),(.21,279,.12,1),(.32,1224,.067,.38)],
    'df_case': [(0,-115,.062,1),(.042,-184,.056,.83),(.133,617,.021,.21)],
    'df_glass': [(0,1852,.068,1),(.19,1865,.057,.73)],
    'df_tick': [(0,2141,.018,1),(.03,840,.011,.29)],
    'df_cup': [(0,1232,.078,1),(.046,1871,.081,.76),(.092,2292,.039,.34)],
    'df_latch': [(0,493,.037,1),(.083,-207,.046,.63),(.15,988,.016,.42)],
    'df_knock': [(0,-268,.041,1),(.18,-273,.042,.72),(.32,-265,.036,.6)],
}


def object_sound(r, name, i):
    if name in blows:
        x = np.zeros(round((blows[name][-1][0]+1.12)*SR))
        for a,f,d,g in blows[name]:
            at(x,a,hit(r,abs(f),d,.78 if f>0 else .42,f>0),g)
        if name=='kd_minute':
            at(x,.081,weight(r,417,.018),1.25)
            at(x,.051,weight(r,1210,.009),.41)
        if name=='kd_door':
            at(x,.011,weight(r,121,.093),2.2)
    elif name in ('df_heel','df_board','df_sole'):
        x = step(r, name=='df_heel' and i%3!=1, name=='df_board')
        if name=='df_board':
            x = np.pad(x,(0,SR//2))
            at(x,.008,weight(r,87,.062),1.1)
    elif name in ('kd_hour','df_bell','kd_phone'):
        phone = name=='kd_phone'
        f = 881 if phone else 392 if name=='df_bell' else 211
        x = np.zeros(SR*(3 if phone else 6))
        for a in (list(np.arange(0,.44,.052))+list(np.arange(.65,1.09,.052)) if phone else [0]):
            at(x,a,k.struck(r, int((.72 if phone else 5.96)*SR), SR, np.array([.5,1,1.004,1.19,1.51,2.03,2.73,4.11,5.71])*f,
                           [.26,1,.31,.43,.25,.57,.39,.25,.11], np.array([1.04,.84,1,.74,.66,.53,.38,.29,.15])*(.093 if phone else 1),
                           .00012,.0015))
    elif name in ('df_keys','df_dial','df_shutter','kd_lattice','kd_case','df_shoes'):
        count,span,f,tau = {'df_keys':(19,.63,2186,.055),'df_dial':(9,.75,748,.013),'df_shutter':(34,3.1,258,.065),
                            'kd_lattice':(23,2.25,466,.082),'kd_case':(14,3.2,131,.029),'df_shoes':(6,2.7,0,0)}[name]
        t = time(span+.74)
        x = np.zeros(len(t))
        for j in range(count):
            a = span*j/count
            if name=='df_keys': a = r.uniform(0,span)
            if name=='kd_lattice': a = span*(j/count)**1.37
            if f:
                at(x,a,hit(r,f*r.uniform(.79,1.24),tau,.67,name!='kd_case'),r.uniform(.48,1.))
            else:
                for m in range(4):
                    at(x,a+r.uniform(0,.12),step(r,m%2),r.uniform(.51,.94))
        if name in ('df_shutter','kd_lattice','kd_case'):
            x += grain(r,t,110,811)*.24*k.ease((span-t)*4)*k.ease(t*7)
            at(x,span,hit(r,132,.093,.42),1.47 if name!='kd_case' else .63)
        elif name=='df_dial':
            x += grain(r,t,490,1880)*.063*k.ease((span-t)*8)
            at(x,span,hit(r,274,.033),1.35)
    elif name in ('df_flutter','df_wrap','df_cloth','df_wings'):
        wings = name=='df_wings'
        cloth = name=='df_cloth'
        tc = .139 if wings else .237
        x = np.zeros(SR*2)
        for j in range(9 if wings else 5):
            t = time(tc*r.uniform(1.15,1.78))
            env = np.sin(pi*(t/t[-1])**.8)**3
            y = grain(r,t,150 if wings else 790,1050 if wings else 2400 if cloth else 6100)
            y *= .67+k.drift(r,len(t),SR,71,.22)
            if not cloth:
                y += k.hp(k.dust(r,len(t),SR,660 if name=='df_wrap' else 233),SR,1710)*13
            at(x,j*tc+r.uniform(0,.055),y*env,r.uniform(.4,1)*(1-.065*j))
    elif name=='kd_tea':
        t = time(2.73)
        x = grain(r,t,1100,5400)*.045*np.sin(pi*t/2.73)**2
        x += k.bubbles(r,len(t),SR,143,600,1840)[:len(t)]*k.arc(len(t),.41,.83,SR)*.31
        for a in (.05,.84,1.34,1.63,2.07):
            at(x,a,hit(r,r.uniform(1130,1810),.079,.71,True),r.uniform(.28,.89))
    elif name=='kd_drip':
        t = time(.36)
        x = tone(1230+4630*t)*np.exp(-t/.013)*.68+grain(r,t,940,6200)*.43*np.exp(-t/.021)
        x += k.bubbles(r,len(t),SR,130,950,3170)[:len(t)]*np.exp(-t/.063)
    else:
        assert name=='df_whistle'
        t = time(.73)
        f = 1910*(1+.023*np.sin(43*t)-.12*np.exp(-t/.027))
        x = (tone(f)+.53*tone(f*1.077)+.21*grain(r,t,1800,4100))*(.75+.25*np.cos(230*t))*k.arc(len(t),.052,.21,SR)
    return x,SR


for item in list(blows)+['df_heel','df_board','df_sole','kd_hour','df_bell','kd_phone','df_keys','df_dial',
                         'df_shutter','kd_lattice','kd_case','df_shoes','df_flutter','df_wrap','df_cloth','df_wings',
                         'kd_tea','kd_drip','df_whistle']:
    n = dict(df_heel=9,df_board=4,df_sole=3,df_flutter=3,kd_drip=3).get(item,1)
    k.sound(item,n,near=3,reach=60,rate=20000,bend=.035, fine=item in ('kd_hour','df_bell'))(
        lambda r,i,name=item: object_sound(r,name,i))

# Eight quavers per bar. A digit is a degree (0 the tonic), a dash holds it, a dot lifts the hand.
# The roots below the tune belong to the thumb or the left-hand buttons.
scores = {
    'guitar1': ('Ticket fold', 62, 'dorian', '0530043006253450',
                '2-4-3-10 2--.56-5 3-54-21- 0---.12- 457-6-42 1--.24-1 335-421- 2---0--. '
                '76-42-04 6-8-765- 4--.124- 32-10-2- 5-32-345 6-41-2-4 3-21--.1 0-------'),
    'guitar2': ('Second window', 64, 'major', '0215403042351500',
                '.04-5-24 6-42--.2 3-1-345- 27--5--- 61-36-1- 5-024-5- 3--2.1-2 4---2--. '
                '1-6-89-6 4-6-2--. 5-3-0-12 2--5-42- 1-33-654 57--9-75 4-20--.2 0-------'),
    'guitar3': ('Parcel string', 57, 'minor', '0452031053024650',
                '7--42-34 1---6-41 5-7-9-87 6--42--. 024-7-42 3--.51-0 13-51--3 2-0----- '
                '.57-8-95 8-53--23 4-27--.9 6--4-202 1-6--4-1 8-6-3-1- 5-24-2-1 0-------'),
    'fiddle1': ('Two steps left', 62, 'major', '0341540023410540',
                '4-2-47-9 8--53-5- 64-1-4-6 8-75--3- 2--45-72 1-4-86-4 7-46-42- 0----.24 '
                '96-4-6-9 a85-3-58 64-8-641 3-1--.01 24--7-49 5-79-752 4-16-4-1 0-------'),
    'fiddle2': ('Chalk on slate', 65, 'dorian', '0613025053416350',
                '2---.12- 3-68--31 5--31-0- 35---.65 7-20---1 2-64-29- 8-75--.3 2--10--- '
                '5---7358 a-53-8-- 64--1-46 8--.53-1 36-81-36 5--.323- 2-5-1--2 0-------'),
    'box1': ('Change in brass', 60, 'major', '0524134003524130',
             '02-7-4-2 5-27--.5 64-26-9- 86-4--.1 35-8-3-1 0-5-30-5 1-64-.21 2---0--- '
             '9-72-4-7 a--85-30 24-5-7-9 4--.868- 6-1-4-68 53-8--13 30-5-32- 0-------'),
    'box2': ('Rain at the hatch', 64, 'minor', '0246035003546210',
             '42--.427 9-64---2 1-41-6-4 38--6--- .24-72-0 3-01-53- 5--7-952 4---2--. '
             '7--9-427 8-50-.35 9-75-27- 6--.146- 36-8-6-3 24-96-4- 31--3-1- 0-------')
}
scales = {'major': (0,2,4,5,7,9,11), 'dorian': (0,2,3,5,7,9,10), 'minor': (0,2,3,5,7,8,10)}


def note(r, kind, f, sec, force, slide=0):
    """Damping by partial and pick position, bow change and bridge hill, or paired reeds."""
    guitar, bow = kind=='guitar', kind=='fiddle'
    t = time(sec+(.18 if guitar else .07))
    y = np.zeros(len(t))
    f *= 2**(r.normal(0, .0029 if bow else .0011))
    if guitar:
        pos = r.uniform(.126,.233)
        bend = .0037*np.exp(-t/.029)
        amp = k.ease(t/.0022)*np.exp(-np.maximum(t-sec,0)/.035)
    elif bow:
        bend = .009*k.ease(t/.28)*np.sin(k.TAU*r.uniform(4.86,6.05)*t)+k.drift(r,len(t),SR,7,.0018)
        bend += slide*np.exp(-t/.022)
        amp = k.arc(len(t),r.uniform(.027,.077),.098,SR)*(.76+.24*np.sin(pi*t/t[-1]))
    else:
        bend = -.006*np.exp(-t/.017)
        amp = k.arc(len(t),.038,.076,SR)*(.91-.12*np.cos(k.TAU*t*.88))
    phase = k.TAU*np.cumsum((1+bend)*f/SR)
    for h in range(1,min(42,int(8300/f)+1)):
        q = h*f
        if guitar:
            body = .68+.55*math.exp(-((q-201)/88)**2)+.36*math.exp(-((q-485)/123)**2)
            a = math.sin(pi*h*pos)*body/h**1.12
            decay = np.exp(-t*(1.29+.32*h+q/2480))
            y += a*decay*np.sin(phase*h*(1+.000029*h*h)+.27*h)
        elif bow:
            bridge = .64+.58*math.exp(-((q-491)/165)**2)+.94*math.exp(-((q-2570)/670)**2)
            y += bridge*r.uniform(.74,1.18)*np.sin(phase*h+.13*h)/h**(1.08-.13*force)
        else:
            a = (.74+.84*math.exp(-((q-1080)/572)**2))/h**1.11
            y += a*(np.sin(phase*h+.37*h)+.58*np.sin((phase+12*t)*h+.21*h))
    if guitar:
        y += grain(r,t,1200,6100)*np.exp(-t/.009)*.153
    elif bow:
        y += grain(r,t,1770,5400)*(.033+.093*np.exp(-t/.037))
    else:
        y += grain(r,t,700,3100)*(.021+.056*np.exp(-t/.014))
    return y*amp*force


def busk(r, song):
    _, root, mode, bass, text = scores[song]
    kind = song[:-1]
    bars = text.split()
    assert len(bars)==len(bass)==16 and all(len(b)==8 for b in bars)
    x = np.zeros(SR*54)
    def hz(d):
        return 440*2**((root+12*(d//7)+scales[mode][d%7]-69)/12)
    # One shared clock for both hands. Put the weight on the first of a pair, let the end of the phrase hang.
    swing = (.11, .016, .071, .045, .002, .14, .061)[list(scores).index(song)]
    widths = [.375*(1+swing*(-1)**j)*(1+.026*math.sin(j*.39)+r.normal(0,.017)+(.084 if j%32>27 else 0))
              for j in range(128)]
    times = .15+np.r_[0,np.cumsum(widths)]
    prev = 0
    for bar,b in enumerate(bars):
        d = int(bass[bar])
        start = bar*8
        for j,c in enumerate(b):
            if c in '-.': continue
            count = 1
            while j+count<8 and b[j+count]=='-': count += 1
            a = times[start+j]
            dur = times[start+j+count]-a
            p = int(c,11)
            power = r.uniform(.83,1.06)*(1.08 if not j else .89 if j%2 else .97)
            slide = np.clip((hz(prev)/hz(p)-1)*.16,-.066,.05)
            if kind=='fiddle' and bar%4==2 and not j:
                at(x,a-.091,note(r,kind,hz(p-1),.081,.58),.88)
            at(x,a+r.normal(0,.011),note(r,kind,hz(p),dur*(.94 if kind=='fiddle' else .87),power,slide))
            prev = p
        if kind=='guitar':
            for j,degree,gain in [(0,d-14 if hz(d-14)>=82 else d-7,.93),(2,d-5,.46),(4,d-3,.65),(6,d-5,.45)]:
                if bar==15 and j: continue
                a = times[start+j]+r.uniform(-.019,.006)
                at(x,a,note(r,kind,hz(degree),1.38 if j==0 else .74,gain))
            if bar in (2,6,9,13):
                t = time(.115)
                at(x,times[start]-.13,grain(r,t,1270,3900)*np.sin(pi*t/.115)**2,.019)
        elif kind=='box':
            for j in range(0,8,2):
                if bar==15 and j: continue
                for degree in ([d-14+(4 if j else 0)] if j%4==0 else [d-7,d-5,d-3]):
                    at(x,times[start+j]+r.normal(0,.01),note(r,kind,hz(degree),.44 if not j%4 else .28,.42 if not j%4 else .19))
        elif bar in (0,4,7,11,15):
            at(x,times[start]+.026,note(r,kind,hz(-3 if root==62 else -4),1.32,.23))
    return k.in_room(x,k.room(r,SR,.51,4800),1,.108),SR


for piece in scores:
    k.sound('kd_'+piece,rate=22050,near=5,reach=48,bend=0)(lambda r,i,name=piece: busk(r,name))


def announcement(path, horns):
    with wave.open(str(path),'rb') as w:
        assert (w.getnchannels(),w.getsampwidth(),w.getframerate())==(1,2,SR)
        x = np.frombuffer(w.readframes(w.getnframes()),'<i2')/32768.
    assert .55<len(x)/SR<13 and np.max(abs(x))>.01
    if not horns:
        return x,SR
    # Four wall horns fed from the same desk. Short paths keep consonants together.
    x = k.bp(x,SR,305,3960,3)
    x = np.tanh((x+.37*k.bp(x,SR,1220,2030))/(x.std()*3.3))
    y = np.zeros(len(x)+SR//8)
    for delay,level,top in [(0,1,3800),(.018,.51,3420),(.047,.32,3070),(.082,.18,2580)]:
        at(y,delay,k.lp(x,SR,top),level)
    return y,SR


if os.getenv('KD_TAKES'):
    for index in range(26):
        path = Path(os.environ['KD_TAKES'])/f'kd_pa_{index:02d}.wav'
        k.sound(path.stem,rate=16000,bend=0)(lambda r,i,p=path: announcement(p,False))
        k.sound(f'kd_horn_{index:02d}',rate=12000,bend=0)(lambda r,i,p=path: announcement(p,True))
