"""Fit the market and payphone takes to the local town cast.

python -B -I errand_motion.py import MARKET_JOB CONTACT_JOB
The CAB2 build and daily_motion.py bake both call add().
"""
import json
from pathlib import Path
import sys

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import motion
import posebank
from npcanim import rotation

SOURCE = HERE/'motions/errands.json'
MARKET = dict(sell=0, buy=4, call=5, listenphone=3, eat=4, thanks=2)
CONTACT = dict(pick=1, give=3, pay=0, dial=5, lift=2, hang=0)
TRACKS = {
    'sell': [(0,88,'pick'),(72,155,'give'),(138,270,'sell'),(252,360,'thanks')],
    'buy': [(0,166,'buy'),(145,242,'pay'),(225,360,'eat')],
    'call': [(0,83,'lift'),(64,144,'dial'),(126,218,'call'),
             (194,320,'listenphone'),(294,388,'hang')],
}
# Tick, lateral, vertical and forward contact points relative to the feet.
# The two actors face each other 638 units apart during both exchanges.
CONTACTS = {
    ('sell',1): [(0,135,-440,36),(18,109,-573,164),(42,32,-630,276),
                 (61,56,-690,187),(91,74,-647,123),(106,87,-626,137),
                 (129,65,-644,289),(138,65,-644,289),(160,126,-470,77),
                 (191,118,-461,53),(231,121,-445,64),(248,126,-453,72)],
    ('sell',-1): [(167,-127,-457,61),(186,-93,-581,182),(200,-61,-658,303),
                  (210,-61,-658,303),(226,-102,-547,145),(244,-123,-476,40)],
    ('buy',-1): [(97,-130,-466,52),(117,-105,-568,173),(130,-65,-650,288),
                 (140,-65,-650,288),(170,-94,-642,135),(227,-113,-578,120),
                 (261,-70,-643,143),(287,-22,-791,116),(302,-24,-799,113),
                 (318,-69,-683,154),(346,-115,-474,28),(360,-126,-458,33)],
    ('buy',1): [(141,142,-458,67),(164,112,-466,25),(184,108,-586,169),
                (199,61,-663,304),(208,61,-663,304),(231,145,-463,75)],
    ('call',1): [(0,123,-441,26),(15,122,-645,120),(32,90,-753,174),
                 (48,106,-731,110),(70,74,-711,37),(313,74,-711,37),
                 (334,127,-733,102),(354,90,-753,174),(361,90,-753,174),
                 (388,123,-440,31)],
    ('call',-1): [(60,-116,-445,46),(72,-101,-609,113),
                  (130,-81,-609,111),(145,-126,-469,45)],
}


def curve(t, points):
    for a,b in zip(points,points[1:]):
        if t <= b[0]:
            w = posebank.smooth((t-a[0])/(b[0]-a[0]))
            return (1-w)*np.array(a[1:])+w*np.array(b[1:])
    return np.array(points[-1][1:],float)


def sample(tracks, name, t):
    result = None
    end = 0
    for start,stop,take in TRACKS[name]:
        if t<start:
            break
        data = tracks[take]
        f = min(1.,(t-start)/(stop-start))*(len(data)-1)
        idx = min(len(data)-2,int(f))
        key = data[idx]+(data[idx+1]-data[idx])*(f-idx)
        weight = 1. if result is None else posebank.smooth((t-start)/(end-start))
        result = key if result is None else result*(1-weight)+key*weight
        end = stop
    return result


def place_hand(sk, arm, target, pole):
    # Add the grip distance to the solve, keeping the wrist pivot and all
    # actual bone lengths unchanged in the packed file.
    i,j,k = arm
    wrist = sk.p[k].copy()
    axis = wrist-sk.p[j]
    sk.p[k] += axis*(44/np.linalg.norm(axis))
    try:
        sk.solve(arm,target,pole)
    finally:
        sk.p[k] = wrist


def bake(sk, joints, tracks, name):
    p = sk.p
    chest = sk.parents[joints[7]]
    assert chest>0 and chest==sk.parents[joints[10]]
    head = joints[13]
    for t in range(0,TRACKS[name][-1][1]+1,2):
        key = sample(tracks,name,t)
        # A small weight shift lets the shorter arm reach without scaling.
        lean = 0.
        if name!='call':
            for moment in ((42,134,204) if name=='sell' else (134,204)):
                lean = max(lean,posebank.smooth((33-abs(moment-t))/24))
        sk.begin(sk.root+np.array([np.clip(key[0]*220,-15,15),14*lean,77*lean]))
        for leg in (joints[1:4],joints[4:7]):
            if lean:
                sk.solve(leg,p[leg[2]],[np.sign(p[leg[0],0])*.12,0,1])
                sk.set(leg[2],sk.r[leg[2]])
        torso = motion.blend(np.eye(3),motion.from_quat(key[3:7]),.68)
        sk.set(chest,rotation((-7*lean,0,0)) @ torso @ sk.r[chest])
        gaze = motion.blend(np.eye(3),motion.from_quat(key[7:11]),.82)
        if name=='buy' and 257<t<325:
            gaze = rotation((-9,0,0)) @ gaze
        sk.set(head,gaze @ sk.r[head])
        for side,arm in ((-1,joints[7:10]),(1,joints[10:13])):
            i,j,k = arm
            assert side*p[i,0]>0
            start = 11 if side<0 else 17
            upper,lower = key[start:start+6].reshape(2,3)
            sk.set(i,motion.turn_to(p[j]-p[i],upper) @ sk.r[i])
            sk.set(j,motion.turn_to(p[k]-p[j],lower) @ sk.r[j])
            path = CONTACTS[name,side]
            native = sk.pos(k)+lower*44/np.linalg.norm(lower)
            target = curve(t,path)
            if name=='call' and side==1:
                # Earpiece follows the head while the user is speaking.
                hold = posebank.smooth(min(t-48,334-t)/21)
                ear = sk.pos(head) + [0,51,28] + gaze @ [74,-9,5]
                target = (1-hold)*target+hold*ear
            if name=='call' and side==-1 and 72<=t<=130:
                buttons = [(72,-101,-609,113),(130,-81,-609,111)]
                for n,(x,y) in enumerate([(0,1),(1,0),(2,2),(1,1),(0,0),(2,0),(1,2)]):
                    tick = 76+8*n
                    buttons.extend([(tick,x*36-102,y*36-728,180),
                                    (tick+4,x*36-102,y*36-728,139)])
                target = curve(t,sorted(buttons))
            # Follow the generated shoulder and elbow between contacts.
            follow = posebank.smooth(min(t-path[0][0]+10,path[-1][0]-t+10)/13)
            if follow:
                pole = np.array([side*.47,1.,-.4])+upper*1.45
                place_hand(sk,arm,native*(1-follow)+target*follow,pole)
        yield sk.pack()


def add(bank, data, joint_map):
    source = json.loads(SOURCE.read_text('utf8'))
    keys = {k:np.asarray(v['keys']) for k,v in source.items()}
    idle = posebank.idle_map()
    for rig,name,marker in ((7,'sell',42),(25,'sell',42),(20,'buy',134),(148,'call',32)):
        sk = posebank.Skeleton(data,rig,idle[rig])
        bank.add(rig,'daily.'+name,bake(sk,joint_map[rig],keys,name),contact=marker//2)


if __name__=='__main__':
    if len(sys.argv)!=4 or sys.argv[1]!='import':
        raise SystemExit(__doc__)
    from daily_motion import collect
    source = {**collect(Path(sys.argv[2]),MARKET),**collect(Path(sys.argv[3]),CONTACT)}
    data = json.dumps(source,separators=(',',':'),allow_nan=False)
    SOURCE.write_text(data.replace('],[','],\n[').replace(']]},',']]},\n')+'\n',encoding='utf8',newline='')
