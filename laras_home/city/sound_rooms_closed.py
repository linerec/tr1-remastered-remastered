"""The closed line. Dry close sounds, with the long paths added at the listening end.
All draws are from the bank maker's per-take generator.
"""
import math
import numpy as np

import sound_kit as k
from sound_rooms_deep import SR, time, unit, grain, tone, weight

tau = k.TAU


def add(x, sec, y, g=1):
    # One shots must never fold their decays back onto the attack.
    a = round(sec*SR)
    if 0 <= a < len(x):
        n = min(len(y), len(x)-a)
        x[a:a+n] += g*y[:n]


def arc(t, attack, release):
    return k.arc(len(t), attack, release, SR)


def move(r, t, rate, amount):
    return 1+k.drift(r, len(t), SR, rate, amount)


# Relative bending modes, damping by mode index, contact width.
bodies = {
    'iron':  ([1, 1.46, 2.73, 4.12, 6.48, 9.7, 14.1], .31, .00013),
    'brass': ([1, 1.067, 2.24, 3.52, 4.94, 6.41], .43, .000074),
    'oak':   ([1, 2.39, 4.56, 6.13, 9.48, 13.6], .83, .00059),
    'china': ([1, 1.023, 2.63, 3.77, 4.52, 7.32], .45, .000095),
    'enamel':([1, 1.62, 2.03, 3.85, 5.36, 6.09], .62, .00018),
    'tin':   ([1, 1.87, 2.21, 4.52, 7.41, 8.2, 13, 19, 26], .19, .00026)
}


def strike(r, kind, f, decay):
    ratios, loss, width = bodies[kind]
    m = np.array(ratios)
    t = time(min(3.5, 7*decay))
    y = k.struck(r, len(t), SR, m*f, m**-.46, decay/m**loss, width, .002)
    y += grain(r,t,210,min(8900,.82/width))*.29*np.exp(-t/.0038)
    return y*k.ease(t/.00028)


def rub(r, dur, speed, f, top):
    # Accumulate tangential displacement to each breakaway, release it
    # through a resonant body. Irregular roughness excites the contact too.
    t = time(dur)
    v = np.maximum(.03, speed*move(r,t,11,.25)*move(r,t,157,.18))
    slips = np.diff(np.floor(np.cumsum(v)/SR), prepend=0)
    y = unit(k.sweep(slips, SR, f*move(r,t,7,.049), 6., 1))
    return (.52*y+grain(r,t,f*.64,top)*move(r,t,59,.39))*arc(t,dur*.17,dur*.26)


def vent(r, dur, lo, hi):
    t = time(dur)
    cut = (hi+(lo-hi)*np.exp(-3*t/dur))*move(r,t,2,.072)
    return k.sweep(grain(r,t,510,9400),SR,cut,.83,0)*move(r,t,23,.095)*arc(t,.03,dur*.51)


def bubble(r, dur, density, bottom, top):
    n = round(dur*SR)
    return k.bubbles(r,n,SR,density,bottom,top,.13)[:n]


def splash(r, f):
    t = time(.29)
    # Surface breaks, cavity closes, a small air pocket rings just afterwards.
    x = grain(r,t,640,6900)*np.exp(-t/.011)*.35
    y = tone(f*(.94+.52*k.ease(t/.032)))*np.exp(-t/.014)
    add(x,r.uniform(.009,.023),y,.89)
    x += bubble(r,.29,189,f*.53,f*3)*np.exp(-t/.067)
    return x


def shoe(r, floor):
    t = time(.52)
    wet = floor in ('wet','mosaic','wade')
    f = r.uniform(98,144)
    x = t*0
    a = r.uniform(.067,.127)
    for at,g in ((.004,1),(a,.56)):
        add(x,at,weight(r,f,.029),g)
        add(x,at,weight(r,615,.008),g*.74)
    add(x,a-.033,rub(r,.15,410,871,4050),.085)
    if floor=='plank':
        add(x,.007,strike(r,'oak',154,.067),1.16)
        add(x,a,rub(r,.178,97,523,1500),.17)
    elif floor=='grid':
        for delay,p in [(0,288),(.013,612),(a,307)]:
            add(x,.005+delay,strike(r,'iron',p,.066),.73)
    elif floor=='brick':
        add(x,.012,rub(r,.11,1240,523,3620),.24)
        x += k.dust(r,len(x),SR,1894)*np.exp(-t/.06)*1.33
    else:
        add(x,.005,strike(r,'china',893,.013),.86)
    if wet:
        depth = dict(wet=.24,mosaic=.58,wade=1.05)[floor]
        x = k.lp(x,SR,7100/(1+depth*4))*(1.12-.56*depth)
        x += (grain(r,t,390,5810)*.24+bubble(r,.52,1960,280/depth,2970))*depth*arc(t,.026,.49)
        if floor!='wet':
            add(x,.16,splash(r,r.uniform(360,880)),depth*.59)
            add(x,.18,vent(r,.33,4430,1240),.22*depth)
    return x


def breath(r):
    # The lips part. Mouth opening lowers the upper resonances as flow reverses.
    # No periodic excitation, even where the larynx constricts.
    t = time(1.2)
    env = np.interp(t,[0,.017,.069,.16,.25,.37,.465,.51,.58,.65,.732,.82,1.03,1.2],
                    [0,.055,.38,.79,1,.68,.33,.015,.002,.23,.57,.46,.21,0])
    u = np.interp(t,[0,.15,.46,.56,.69,1.2],[0,.86,1,.89,.66,.05])
    flow = grain(r,t,95,9400)*move(r,t,29,.11)*move(r,t,7,.074)
    out = k.ease((t-.5)/.11)
    x = .073*flow
    for f,q,g in [(390+351*u-143*out,3.1,1.1),(2010-734*u-313*out,5.1,.68),
                  (3170-308*u,6.4,.37),(4890-636*u,3.5,.19)]:
        x += g*k.sweep(flow,SR,f*move(r,t,9,.012),q,1)
    x += out*grain(r,t,112,311)*.136
    x *= env
    add(x,.025,splash(r,2020),.055)
    add(x,.449,rub(r,.05,310,1910,7300),.012)
    return x


def traction(r, leaving):
    t = time(12 if leaving else 21)
    v = t/12 if leaving else np.ones(len(t))
    x = .46*grain(r,t,54,169)+.24*grain(r,t,184,690)+.098*grain(r,t,890,3820)
    x += .12*grain(r,t,783,826)*move(r,t,2,.26)
    x *= np.sqrt(v)
    for h,g in [(1,.26),(2,.175),(4,.106),(7,.064)]:
        x += g*tone(h*(49+118*v)*move(r,t,4,.0009))*k.ease(v*7)
    # Axles pass one joint at distances measured along the train.
    for metres in np.arange(0, 99 if leaving else 327, 15.6):
        for offset in (0,2.28,10.93,13.21):
            d = metres+offset
            a = math.sqrt(d/.69) if leaving else d/15.6
            gain = .25+.78*a/12 if leaving else 1
            add(x,a,weight(r,101,.051),gain*1.61)
            add(x,a+.013,strike(r,'iron',354,.041),gain*.72)
    if leaving:
        x *= arc(t,.58,5.45)
    return x


def machine(r,name):
    dur = dict(iron=6, travel=6.4, pump=5, drain=4.8, brake=3.24, sluice=3.55,
               valve=2.14, doors=1, lock=2.13, points=1.74, green=1.8)[name]
    t = time(dur)
    x = t*0
    def blow(a, f, d, g=1, kind='iron'):
        add(x,a,strike(r,kind,f,d),g)
        if f<500:
            add(x,a,weight(r,f*.63,.047),g*.91)
    if name=='iron':
        x += (.52*grain(r,t,59,178)+.26*grain(r,t,307,837))*arc(t,.65,1.06)
        add(x,.14,rub(r,5.36,87,316,1390),.31)
        for a in np.arange(.53,5.21,.43):
            blow(a,119,.083,r.uniform(.27,.6))
        blow(5.52,412,.092,1.93)
        blow(5.608,112,.083,2.33)
    elif name in ('travel','pump'):
        crane = name=='travel'
        v = k.ease(t/(1.26 if crane else 4.86))
        if crane:
            v *= k.ease((dur-t)/1.74)
        for h in (1,2,6,13):
            x += .34*tone((36+61*v)*h*move(r,t,7,.002))*v/h**.66
        x += (.31*grain(r,t,52,322)+.069*grain(r,t,821,2700))*v*move(r,t,9,.16)
        angle = np.cumsum(1+5*v)/SR
        for a in t[np.diff(np.floor(angle),prepend=0)>0]:
            blow(a,392 if crane else 118,.046,.32)
        blow(.02,687,.042)
        blow(.093,153,.051)
        if crane:
            blow(5.98,212,.087,.89)
    elif name in ('drain','sluice'):
        if name=='drain':
            add(x,0,rub(r,1.56,61,154,1080),.44)
            for a in (.26,.47,.88,1.15):
                blow(a,174,.054,.78,'oak')
        else:
            blow(.012,536,.061)
            blow(.157,247,.058,1.2)
        y = grain(r,t,62,280)+.28*grain(r,t,365,2100)+bubble(r,dur,834,164,1481)
        x += .41*y*arc(t,2.48 if name=='drain' else 1.61,1.34)
    elif name=='brake':
        blow(.01,370,.049)
        blow(.14,144,.073)
        v = (1-t/dur)**1.5
        x += (.07*tone(119+562*v)+.18*rub(r,dur,632,551,2500))*v*(.8+.2*np.cos(tau*np.cumsum(v*6)/SR))
    elif name=='valve':
        add(x,.03,rub(r,1.42,129,442,1420),.28)
        add(x,.22,vent(r,1.71,7200,1320),.47)
        blow(1.78,527,.056,.62)
    elif name=='doors':
        add(x,0,vent(r,.83,6430,1340),.48)
        x += .37*grain(r,t,112,631)*arc(t,.34,.41)
        for a,f in [(.023,504),(.112,197),(.835,126),(.89,223)]:
            blow(a,f,.038,.82)
    elif name=='lock':
        add(x,.057,rub(r,.37,430,1022,5350),.23)
        for a,f in [(.02,1980),(.162,971),(.384,739),(.527,319),(.692,177)]:
            blow(a,f,.043,.78)
        add(x,.84,rub(r,.94,81,284,1170),.19)
        blow(.81,84,.169,1.19,'oak')
        blow(1.78,115,.089,.73)
    elif name=='points':
        blow(.011,168,.085,1.54)
        blow(.083,422,.074)
        add(x,.23,rub(r,1.27,217,238,2430),.19)
        for a in np.arange(.19,1.39,.096):
            blow(a,r.uniform(580,1180),.042,.56)
        blow(1.462,132,.078,1.48)
        blow(1.527,261,.057)
    else:
        add(x,.033,rub(r,.69,182,324,1730),.24)
        blow(.725,186,.086)
        blow(.791,545,.043,.72)
        for a in (1.143,1.202):
            blow(a,866,.028,.37,'enamel')
    return x

def band(r):
    # "The spare place", an eight-bar quickstep. A clarinet and a stopped
    # cornet trade the pickup. Bass in two, guitar on the back beat, brushes.
    lead = [
        [65,69,72,None,76,74,72,69], [70,None,67,64,62,None,64,67],
        [69,72,77,None,76,72,69,65], [68,69,72,75,74,None,72,None],
        [74,77,81,None,79,77,74,70], [73,None,76,79,77,76,73,70],
        [69,74,77,74,76,72,67,64], [65,69,72,74,77,None,None,None]]
    chords = [(41,57,60,64,69),(36,58,62,64,67),(41,57,60,64,69),(41,57,60,63,69),
              (34,53,58,62,65),(33,55,61,64,70),(38,53,57,60,65),(41,57,60,62,69)]
    beat = 60/136
    t = time(3.27+32*beat)
    x = t*0

    def play(a,m,d,g,part):
        f = 440*2**((m-69+r.normal(0,.027))/12)
        u = time(d+.042)
        pluck = part in ('bass','guitar')
        vib = .005*np.sin(tau*5.61*u)*k.ease(u/.18)
        phase = tau*f*np.cumsum(1+(.002 if pluck else -.031)*np.exp(-u/.021)+(0 if pluck else vib))/SR
        y = u*0
        for h in range(1,min(23,1+int(5910/f))):
            if pluck:
                power = math.sin(.59*h)*np.exp(-u*(2+h*(.43 if part=='bass' else 1.43)))/h
            else:
                power = (.22 if part=='reed' and h%2==0 else 1)/h**1.13
                power *= .61+math.exp(-((h*f-1440)/649)**2)
            y += np.sin(phase*h+.12*h)*power
        y += grain(r,u,1230,4790)*(.123*np.exp(-u/.009)+(.0 if pluck else .028))
        add(x,a+r.normal(0,.008),y*arc(u,.003 if pluck else .026,.067),g)

    for bar,notes in enumerate(lead):
        start = .98+8*bar*beat/2
        for j,m in enumerate(notes):
            if m is None:
                continue
            n = 1
            while j+n<8 and notes[j+n] is None:
                n += 1
            a = start+(j*.5+.076*(j%2))*beat
            play(a,m,(n*.5-.062-.054*(j%2))*beat,.72 if j%2 else .87,'reed' if bar in (0,1,4,6) else 'horn')
            if bar==7 or (bar in (1,3,5) and n>1):
                play(a+.014,m-12,n*.39*beat,.32,'horn' if bar==1 else 'reed')
        for j in range(4):
            a = start+beat*j
            root,*ch = (36,52,58,62,67) if bar==6 and j>=2 else chords[bar]
            if bar==7 and j==3:
                continue
            if j%2==0:
                play(a,root+(7 if j and bar not in (6,7) else 0),beat*1.44,1.38,'bass')
            for h,m in enumerate(ch):
                play(a+.006*h,m,.153 if bar<7 else .39,.47 if j%2 or bar==7 else .21,'guitar')
            u = time(beat*.87)
            add(x,a,grain(r,u,1860,6400)*arc(u,.021,.32),.083 if j%2 else .042)
    x = k.in_room(x,k.room(r,SR,.48,3370),1,.18)[:len(t)]
    # The eccentric spindle bends the whole ensemble together.
    travel = np.cumsum(1+.0048*np.sin(tau*1.3*t)+.0017*np.sin(tau*7.8*t)+k.drift(r,len(t),SR,13,.0008))
    x = np.interp(travel,np.arange(len(x)),x)
    x = np.tanh(1.14*(x+.52*k.bp(x,SR,833,1680)))
    x += .044*grain(r,t,370,5810)*move(r,t,2,.12)+k.dust(r,len(t),SR,91)*.77
    for a in np.arange(.34,t[-1],60/78):
        add(x,a,weight(r,470,.006),.31 if a>15.8 else .067)
    add(x,.027,strike(r,'oak',213,.042),.94)
    add(x,.043,rub(r,.15,1103,1260,6430),.32)
    return k.bp(x,SR,115,4270,3)


def detail(r, name, i):
    if name=='needle':
        return band(r)
    if name=='breath':
        return breath(r)
    if name=='depart':
        return traction(r,True)
    if name=='drop':
        x = splash(r,r.uniform(691,1232))
        return k.in_room(x,k.room(r,SR,2.24,2790,.042),1,.51)
    if name=='pair':
        x = time(1.91)*0
        for lane in (0,1):
            for j in range(3):
                add(x,.018+.182*lane+j*(.457+.056*lane)+r.uniform(0,.067),
                    shoe(r,'wet'),(.74 if lane else 1)*(.99-.13*j))
        return x
    if name=='echo':
        x = time(.96)*0
        y = k.lp(shoe(r,'dry'),SR,1900)
        add(x,.001,y)
        add(x,r.uniform(.256,.351),y,.32)
        return x
    if name=='air':
        t = time(12)
        v = np.interp(t,[0,1,2.78,3.8,4,7,8.4,9.41,11.85,12],[.003,.72,1,.28,.002,.002,.68,.84,.04,.002])
        x = grain(r,t,59,165)+.39*grain(r,t,220,730)
        x += .17*k.sweep(grain(r,t,440,5000),SR,612+1903*v,1.42,1)
        x += .083*grain(r,t,310,335)*move(r,t,3,.29)
        return x*v*move(r,t,3,.12)
    if name=='wind':
        t = time(2.43)
        f = (1061+96*np.sin(t*2.7))*move(r,t,5,.009)
        return (.43*tone(f)+grain(r,t,440,2130))*arc(t,1.12,1.48)*move(r,t,8,.16)
    if name=='static':
        t = time(2.68)
        f = np.interp(t,[0,.45,.84,1.66,2.6],[531,3190,1803,327,2713])
        x = k.sweep(r.normal(size=len(t)),SR,f,1.24,1)*move(r,t,39,.22)
        return (x+.14*tone(f*1.28)+.73*k.dust(r,len(t),SR,241))*arc(t,.04,.32)
    if name=='lineout':
        t = time(3.66)
        x = .008*grain(r,t,440,2810)+.013*np.sin(tau*200*t)
        for a in (.43,.765):
            add(x,a,strike(r,'china',1372,.138),.71)
            add(x,a+.006,strike(r,'iron',2456,.065),.32)
        add(x,1.43,strike(r,'oak',337,.036),1.21)
        add(x,1.46,rub(r,.087,171,910,3190),.13)
        return k.bp(x,SR,272,3480,3)
    if name=='ring':
        x = time(1.58)*0
        for j in range(13):
            a = .021+j*.042
            add(x,a,strike(r,'brass',993 if j%2 else 824,.136),.72)
            add(x,a,weight(r,262,.008),.63)
        return x
    if name=='page':
        t = time(.76)
        x = grain(r,t,460,7724)*np.interp(t,[0,.08,.16,.34,.42,.51,.57,.76],[0,.32,.03,.12,.37,.14,.51,0])
        x *= move(r,t,83,.47)
        add(x,.052,rub(r,.129,862,1520,4810),.22)
        add(x,.381,strike(r,'oak',312,.024),.39)
        add(x,.547,weight(r,236,.043),.61)
        return x
    if name in ('iron','pump','travel','doors','brake','valve','drain','points','green','sluice','lock'):
        return machine(r,name)
    t = time(dict(keys=1.24, brass=1.28, chain=1.47, punch=.72, contact=.34, **{'return':.71})[name])
    x = t*0
    if name=='keys':
        # Three wards dragging over a sprung tongue. The clip is left
        # vibrating. The same bow rings again twice against the shank.
        add(x,.01,rub(r,.18,332,1860,8210),.17)
        for a in (.052,.115,.147):
            add(x,a,strike(r,'iron',1310,.017),.42)
        add(x,.197,strike(r,'iron',749,.061))
        add(x,.191,tone(1310-116*np.exp(-t/.027))*np.exp(-t/.043),.43)
        for a,g in [(.203,.64),(.322,1),(.349,.54),(.449,.46),(.518,.23)]:
            add(x,a,strike(r,'brass',2173,.116),g)
            add(x,a+.003,strike(r,'brass',3671,.078),g*.66)
        add(x,.51,weight(r,433,.017),.53)
    elif name=='brass':
        add(x,.015,rub(r,.109,221,841,3011),.12)
        for a,g in [(.156,1),(.232,.53),(.27,.19)]:
            add(x,a,strike(r,'enamel',619,.092),g)
            add(x,a+.003,strike(r,'brass',1286,.175),g*.73)
    elif name=='chain':
        for a in (.01,.41):
            add(x,a,rub(r,.21,161,683,2770),.21)
            add(x,a+.169,strike(r,'iron',473,.107))
            add(x,a+.189,strike(r,'iron',745,.116),.66)
    elif name=='punch':
        add(x,.008,strike(r,'iron',1048,.016))
        add(x,.023,weight(r,481,.012))
        add(x,.091,strike(r,'brass',1448,.013),.59)
        add(x,.171,rub(r,.26,1438,1021,5670),.18)
        add(x,.326,strike(r,'oak',294,.021),.61)
    else:
        add(x,.009,strike(r,'china',1811,.023))
        add(x,.039,strike(r,'enamel',552,.019),.58)
        if name=='return':
            x += .26*np.sin(tau*100*t)*arc(t,.107,.49)
    return x


takes = dict(page=3, drop=3, contact=3, breath=2, pair=4, brass=2, echo=4,
             travel=2, chain=3, punch=2, valve=3, sluice=2, **{'return':2})
for cue in ('page lineout static drop needle wind contact return breath doors depart pair brass ring air echo '
            'keys lock points iron travel chain sluice punch green drain pump valve brake').split():
    rate = 24000 if cue in ('breath','needle','ring','keys','brass') else 14000 if cue in (
        'travel','iron','pump','air','depart','drain','sluice','drop') else 20000
    k.sound('kc_'+cue,takes.get(cue,1),rate=rate,near=5,reach=89,bend=0,
            fine=cue in ('breath','needle','keys','ring','brass','contact'))(
        lambda r,i,name=cue: (detail(r,name,i),SR))

for floor in ('wet','dry','plank','grid','brick','mosaic','wade'):
    k.sound('kc_foot_'+floor,4,rate=18000,near=3,bend=.024)(lambda r,i,name=floor: (shoe(r,name),SR))

def incident(r,name):
    if name=='shoe':
        x = k.lp(splash(r,844),SR,1930)
        add(x,.025,weight(r,263,.022),.45)
        return x
    if name=='settle':
        return rub(r,.46,354,573,2460)
    if name=='coo':
        x = time(2.37)*0
        for a,d,f,g in [(0,.19,534,.46),(.22,.58,481,1),(.96,.37,417,.72),(1.63,.54,396,.48)]:
            t = time(d)
            y = tone(f*(1-.17*t+.051*np.sin(12*t))*move(r,t,21,.003))
            add(x,a,(y+.08*y*y+.046*grain(r,t,431,895))*arc(t,.083,d*.65),g)
        return x
    if name=='park':
        x = time(2.26)*0
        for a,f in [(0,2611),(.15,1964),(.35,2220),(.45,3050),(1.3,2294),(1.57,1872)]:
            t = time(.143)
            add(x,a,tone(f*(1+.19*np.sin(34*t)+.041*np.sin(261*t)))*arc(t,.04,.087))
        return x
    if name=='tin':
        x = time(2.83)*0
        for a,g in [(.01,.62),(.17,1),(.22,.4),(.74,.43),(1.55,.25)]:
            add(x,a,strike(r,'tin',113,.264),g)
        return x
    if name=='plate':
        t = time(2.6)
        x = rub(r,2.6,53,139,627)*.32
        x += tone(121+4*np.sin(4*t))*arc(t,.86,1.51)*.35
        add(x,1.38,strike(r,'iron',197,.17))
        return x
    if name=='foam':
        return bubble(r,1.1,1412,359,2210)*arc(time(1.1),.129,.82)
    if name=='cup':
        x = strike(r,'enamel',731,.142)
        add(x,.093,strike(r,'iron',1317,.075),.45)
        return x
    if name=='relay':
        x = strike(r,'oak',334,.023)
        add(x,.071,strike(r,'brass',1171,.016),.65)
        return x
    assert name=='boards'
    return rub(r,.81,84,313,1094)


for item in 'shoe settle coo park tin plate foam cup relay boards'.split():
    k.sound('kc_'+item,3 if item in ('shoe','plate','settle','foam') else 2,rate=14000,bend=.05)(
        lambda r,i,name=item: (incident(r,name),SR))


# Seconds and delivery rates. Additional layers can be moved independently of
# the diffuse field. The clocks and stock must run through in order.
loops = dict(walk=(23,10000), halt=(22,10000), shed=(23,11000), storm=(21,12000),
             coats=(23,9000), clerk=(20,9000), wait=(25,9000), throat=(21,10000),
             bath=(24,11000), shaft=(22,11000), river=(21,14000), shelter=(23,10000),
             home=(24,10000), wool=(26,10000), seven=(20,14000), tick=(20,11000),
             fan=(21,10000), spray=(21,14000), hum=(20,8000), **{'pass':(21,16000)})


def circle(r,name):
    seconds,rate = loops[name]
    t = time(seconds)
    n = len(t)

    def air(f,w=.72,speed=.23,amount=.15):
        y = k.shape(r.normal(size=n),SR,lambda q:k.hump(q,f,w)*k.high(q,37))
        return unit(y)*move(r,t,speed,amount)

    def current(f):
        return np.sin(tau*f*t+.16*np.sin(tau*3*t/seconds))

    if name=='walk':
        x = air(82)+.33*air(217,.34)+.11*air(668)
        for a in (5.3,16.31):
            for j in range(7):
                for h in (0,.213):
                    k.put(x,weight(r,94,.087),round((a+.864*j+h)*SR),1.95*math.sin(math.pi*(j+1)/8))
        x += .17*air(377,.042,.31,.42)
    elif name=='halt':
        x = air(114)+.39*air(331)+.093*air(1390)+.14*current(100)
    elif name=='shed':
        x = air(92)+.47*air(281,1.13)+.29*air(183,.063,.31,.31)+.21*air(1641,.93,.56,.26)
    elif name in ('storm','river','spray'):
        if name=='storm':
            x = air(85)+.73*air(307,1.12)+.28*air(1230,1.23)
        else:
            x = .39*air(121)+.64*air(785,1.16,2,.13)+.55*air(2530,.84,4,.12)
            x += k.wrap(k.bubbles(r,n,SR,1180,333,3167,.09),n)*1.24
            if name=='river':
                x += .82*air(144,.39)+.24*air(363,.087)
    elif name=='coats':
        x = air(141,.51,.17,.051)+.23*air(304,.49)+.046*air(746)
    elif name=='clerk':
        x = air(172)+.28*air(611)+.16*current(150)+.075*current(300)
    elif name=='wait':
        x = air(118,.58,.17,.076)+.19*air(379)+.068*air(1130)
    elif name=='wool':
        x = air(261)*.033
        for a in (1.9,9.62,21.6):
            add(x,a,k.lp(breath(r),SR,1110),.36)
            add(x,a+r.uniform(1,2),rub(r,r.uniform(.27,.59),512,739,2490),.061)
    elif name=='throat':
        x = air(78)+.41*air(177)+.19*air(638,1.16)+.083*air(1940)
    elif name=='bath':
        x = air(112)+.54*air(318,.89)+.14*air(1287,.62,.46,.33)
        x += .13*k.wrap(k.bubbles(r,n,SR,96,530,1710),n)
    elif name=='shaft':
        x = air(101,.53,.18,.23)+.43*air(428,1.28,.29,.26)+.097*air(1730)
        x += .21*air(731,.061,.17,.48)
    elif name=='fan':
        x = air(83,.32)+.51*air(196)+.24*air(680)+.42*current(62)+.16*current(186)
        x *= 1+.23*np.sin(tau*t*7/seconds)
    elif name=='shelter':
        x = air(151)+.31*air(532)+.096*air(1288)+.27*current(100)
    elif name=='hum':
        x = current(100)+.31*current(200)+.12*current(400)+.11*air(817)+.09*air(2420)
    elif name=='home':
        x = air(157,.61,.19,.078)+.39*air(369)+.082*air(1010)+.23*current(150)
    elif name in ('seven','tick'):
        x = air(139)*.002
        # Each escapement has an alternating pallet and a slightly different
        # rate. Their displacement converges again at the end of the take.
        for j in range(7 if name=='seven' else 1):
            for beat in range(seconds):
                a = beat+.081+.035*j+.023*math.sin(tau*beat/seconds+j)+r.normal(0,.0017)
                f = (1230+j*196)*(1-.143*(beat%2))
                add(x,a,strike(r,'brass',f,.009),.44)
                add(x,a+.016,strike(r,'oak',404+j*36,.015),.63)
    else:
        assert name=='pass'
        x = traction(r,False)
    # Periodic filters first. Choose a low-energy boundary at the final rate.
    x = k.shape(x,SR,lambda q:k.low(q,.39*rate,9)*k.high(q,38))
    m = seconds*rate
    x = np.fft.irfft(np.fft.rfft(x)[:m//2+1],m)*rate/SR
    x -= x.mean()
    score = abs(x)+abs(np.roll(x,1))+.31*(abs(np.roll(x,-1))+abs(np.roll(x,2)))
    return np.roll(x,-int(score.argmin())),rate


for item,(_,sr) in loops.items():
    level = dict(seven=-15, tick=-21, wool=-14).get(item,0)
    k.sound('kc_'+item,loop=True,rate=sr,bend=0,level=level,fine=item in ('seven','tick'))(
        lambda r,i,name=item: circle(r,name))
