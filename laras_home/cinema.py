"""Compile an editable bilingual shooting script to a matched pair of Home quests.

No model or game needed for a silent rehearsal. The same source with a folder
of local takes binds the camera, score, captions and motion to the mixer clock.
"""
import argparse
from dataclasses import dataclass, field
import hashlib
import json
import math
from pathlib import Path
import re
import struct
import sys
import wave

ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT))
import stages
STAGES = stages.load()
CAST = {'bea':('Beatrice','비어트리스'), 'natla':('Natla','나틀라')}
LIBRARY=json.loads((ROOT/'cinema_actors.json').read_text('utf8'))
FACES = 'rest distant dismiss doubt glance attend engage consider grin read verify flat accuse stung irked amused drift register intent inquiry smirk beam sell caught wince puzzle'.split()
BODIES = 'poise phone ink hook lift stride greet welcome guide sit listen palm chin unfold cheque rise'.split()

def write(path, text):
    path.parent.mkdir(exist_ok=True, parents=True)
    path.write_text(text.rstrip()+'\n', encoding='utf8', newline='')

def check(ok, why):
    if not ok:
        raise ValueError(why)

def validate_grips(grips):
    check(grips[:12]==struct.pack('<4sII',b'GRP2',1874,2) and len(grips)==12+1874*32+24,
          'Bake the fitted hands beside the Blender props')
    check(all(abs(v)<51 for (v,) in struct.iter_unpack('<f',memoryview(grips)[12:-24])),
          'Invalid hand displacement')
    mount=struct.unpack_from('<6f',grips,len(grips)-24)
    check(math.hypot(*mount[:3])<128 and abs(math.hypot(*mount[3:])-1)<.001,
          'Invalid pen mount')

@dataclass
class Line:
    who: str
    mood: str
    en: str
    ko: str
    duration: int = 0
    sound: str = '-'
    gesture: str = ''
    @property
    def key(self):
        # An approved recast must not silently reuse the previous voice's WAV.
        parts=[self.who,self.mood,self.en]
        voice=LIBRARY['actors'].get(self.who,{}).get('voice')
        if voice:
            parts.append(voice)
        return hashlib.sha256('|'.join(parts).encode()).hexdigest()[:16]

    def say(self, lang):
        if not self.who:
            return 'say = -: ...'
        text = self.ko if lang else re.sub(r'\[.*?\] ', '', self.en)
        if self.who in CAST:
            return 'say = -: '+CAST[self.who][lang]+' · '+text
        tag = f' ({self.gesture})' if self.gesture else ''
        return f'say = {self.who}{tag}: {text}'

@dataclass
class Shot:
    slate: int
    length: int
    body: str
    face: str
    glass: str = 'clear'
    sound: str = '-'
    lead: int = 0
    path: list = field(default_factory=list)
    peer: list = field(default_factory=list)
    beats: list = field(default_factory=list)
    lenses: list = field(default_factory=list)
    lines: list = field(default_factory=list)
    changes: dict = field(default_factory=dict)
    proofs: list = field(default_factory=list)
    put: tuple = ()
    doors: list = field(default_factory=list)
    push: str = ''
    clearance: float = 0.
    sync: tuple = ()
    performance: str = ''
    stage: str = ''

    @property
    def role(self):
        return LIBRARY['performances'].get(self.performance)

    def validate_role(self):
        if not self.performance:
            return
        part=self.role
        error=f'Shot {self.slate} cannot play {self.performance}'
        check(part and self.body==part['body'] and part['actor'] in LIBRARY['actors'],error)
        check([r['speaker'] for r in part['lines']]==([l.who for l in self.lines] or ['']),error+' with this cast order')
        prev=0.
        for r in part['lines']:
            check(prev<r['end']<=1 and r['face'] and r['face'][0][0]==0,error+' (range)')
            prev=r['end']
            last=-1
            for f,face in r['face']:
                check(last<f<1 and face in FACES and face!='rest',error+' (expression)')
                last=f
        check(prev==1,error+' (incomplete motion)')

    def time(self, fraction, total):
        """Lock a screen beat to a point within a particular spoken line."""
        if not self.sync:
            return round(fraction*total)
        mark, line, part = self.sync
        anchor = sum(l.duration for l in self.lines[:line-1]) + part*self.lines[line-1].duration
        if fraction <= mark:
            return round(anchor*fraction/mark)
        return round(anchor+(total-anchor)*(fraction-mark)/(1-mark))

def points(value, count):
    p = tuple(map(float,value.split()))
    check(len(p)==count and all(math.isfinite(x) for x in p),'Invalid coordinates '+value)
    return p

def parse(src):
    groups = {}
    ids = set()
    current = shot = None
    gesture=stage=''
    for row, raw in enumerate(src.read_text('utf8').splitlines(),1):
        line = raw.strip()
        if not line or line.startswith('#'):
            continue
        try:
            k, _, v = line.partition(' ')
            if k=='talk':
                check(re.fullmatch(r'[a-z][a-z0-9_]*',v) and v not in groups,'Invalid talk')
                current=groups[v]=[]
                shot=None
                stage=''
            elif k=='stage':
                check(v in STAGES and not current,'Unknown stage, or not before the first shot')
                stage=v
            elif k=='shot':
                num,ms,body,face,*args=v.split()
                shot=Shot(int(num),int(ms),body,face,*args,**({'stage':stage} if stage else {}))
                check(0<shot.slate<10000 and shot.slate not in ids,'Duplicate or invalid shot')
                check(100<=shot.length<=120000 and body in BODIES and face in FACES,'Bad performance')
                check(shot.glass in ('rain','clear','video'),'Bad effect')
                ids.add(shot.slate)
                current.append(shot)
            elif k=='clearance':
                check(not shot.clearance and 0<float(v)<16,'Invalid cast clearance')
                shot.clearance=float(v)
            elif k=='proof':
                check(re.fullmatch('[a-z][a-z0-9_]{0,40}',v) and v not in shot.proofs,'Invalid proof name')
                shot.proofs.append(v)
            elif k=='lead':
                shot.lead=int(v)
                check(0<=shot.lead<shot.length,'Invalid pre-roll')
            elif k in ('path','peer'):
                marks=[points(point,4) for point in v.split('>')]
                check(marks[0][0]==0 and all(0<=a[0]<b[0]<=1 for a,b in zip(marks,marks[1:])),'Unordered path')
                setattr(shot,k,marks)
            elif k=='play':
                check(not shot.performance and v in LIBRARY['performances'],'Unknown or duplicate actor template')
                shot.performance=v
            elif k=='put':
                check(not shot.put,'She is put down twice')
                shot.put=points(v,4)
            elif k=='push':
                check(v in ('study','front') and not shot.push,'Invalid push')
                shot.push=v
            elif k=='door':
                fraction,which,way=v.split()
                check(0<=float(fraction)<1 and which in ('study','front') and way in ('open','shut'),'Invalid door')
                shot.doors.append((float(fraction),which,way))
            elif k=='sync':
                mark,line,part=v.split()
                check(not shot.sync and 0<float(mark)<1 and 0<float(part)<1 and int(line)>0,'Invalid sync point')
                shot.sync=(float(mark),int(line),float(part))
            elif k=='beat':
                fraction,face=v.split()
                check(0<float(fraction)<1 and face in FACES,'Invalid acting beat')
                shot.beats.append((float(fraction),face))
            elif k=='cam':
                a,b=v.split('>')
                fraction,space,lens,*coords=a.split()
                check(space in ('world','player','partner','pair') and 1<=float(lens)<=5,'Invalid camera')
                check((not shot.lenses and float(fraction)==0) or
                      (shot.lenses and shot.lenses[-1][0]<float(fraction)<1),'Unordered camera')
                shot.lenses.append((float(fraction),space,float(lens),points(' '.join(coords),6),points(b,6)))
            elif k=='finish':
                body, sound=v.split()
                check(body in BODIES,'Invalid final action')
                shot.changes[len(shot.lines)]=(body,sound)
            elif k=='gesture':
                check(re.fullmatch('[a-z_0-9]+',v),'Invalid gesture')
                gesture=v
            elif k=='say':
                who,mood,en,ko=v.split('|')
                check(re.fullmatch('[a-z_0-9]+',who) and all([mood,en,ko]) and ';' not in v,'Invalid line')
                shot.lines.append(Line(who,mood,en,ko,gesture=gesture))
                gesture=''
            else:
                raise ValueError('Unknown command '+k)
        except (TypeError, AttributeError,ValueError) as err:
            raise ValueError(f'{src.name} line {row}, {err}') from err
    check(groups and not gesture,'Empty script or dangling gesture')
    for name,shots in groups.items():
        check(shots and all(s.lenses for s in shots),name+' has an unframed shot')
        for s in shots:
            s.validate_role()
            check(not s.sync or s.sync[1]<=len(s.lines),f'Shot {s.slate} sync needs a spoken line')
            check(not s.changes or max(s.changes)<len(s.lines),f'Shot {s.slate} has a dangling finish')
            check(s.lines or not s.lead,f'Shot {s.slate} needs a line after the lead')
            check(all(a[0]<b[0] for a,b in zip(s.beats,s.beats[1:])),f'Check acting times on shot {s.slate}')
            if s.body in ('welcome','guide','greet'):
                check(s.path and s.peer,f'Shot {s.slate} requires both actors')
            if s.stage:
                # From here on everything is in the level's own blocks.
                there=STAGES[s.stage]
                s.path=[there.mark(m) for m in s.path]
                s.peer=[there.mark(m) for m in s.peer]
                s.lenses=[(f,space,lens,*((there.eye(a),there.eye(b)) if space=='world' else (a,b)))
                          for f,space,lens,a,b in s.lenses]
            for track in (s.path,s.peer):
                # Splitting a camera move across lines must not send an actor
                # the long way round at the +/-180 degree boundary.
                for j in range(1,len(track)):
                    a,b=track[j-1],track[j]
                    track[j]=(*b[:3],a[3]+math.remainder(b[3]-a[3],360.))

            if s.clearance:
                check(s.path and s.peer,f'Shot {s.slate} needs two tracks for clearance')
                gap,when=closest_approach(s.path,s.peer)
                check(gap>=s.clearance,f'Shot {s.slate} at {when:.1%}: actors only {gap:.3f} blocks apart')

    return groups

def closest_approach(path,peer):
    # Relative motion between any two keys is a line. Test its nearest
    # point, including crossings between the frames chosen for review.
    keys=sorted({0.,1.}|{p[0] for p in path+peer})
    def offset(t):
        x,z,_=interpolate(path,t)
        u,v,_=interpolate(peer,t)
        return x-u,z-v
    best=(math.inf,0.)
    for lo,hi in zip(keys,keys[1:]):
        x,z=offset(lo)
        u,v=offset(hi)
        dx,dz=u-x,v-z
        d2=dx*dx+dz*dz
        t=max(0.,min(1.,-(x*dx+z*dz)/d2)) if d2 else 0.
        best=min(best,(math.hypot(x+t*dx,z+t*dz),lo+t*(hi-lo)))
    return best

def interpolate(keys,t):
    for a,b in zip(keys,keys[1:]):
        if t<=b[0]:
            u=(t-a[0])/(b[0]-a[0])
            return tuple(p+(q-p)*u for p,q in zip(a[1:],b[1:]))
    return keys[-1][1:]

def numbers(values):
    return ' '.join(f'{v:.6f}'.rstrip('0').rstrip('.') for v in values)

def motion(shot,start,end,total,n):
    for label,marks in [('mark',shot.path),('peer',shot.peer)]:
        if not marks:
            continue
        times = sorted({start,end}|{round(t[0]*total) for t in marks if start<t[0]*total<end})
        for ms in times:
            yield f'{label} = {ms-start} '+numbers(interpolate(marks,ms/total))
    if not start:
        yield f'beat = {n} 0 {shot.face}'
    for f,face in sorted(shot.beats):
        t=shot.time(f,total)
        if start<=t<end:
            yield f'beat = {n} {t-start} {face}'
    for j,(f,space,lens,a,b) in enumerate(shot.lenses):
        first=shot.time(f,total)
        last=shot.time(shot.lenses[j+1][0],total) if j+1<len(shot.lenses) else total
        lo,hi=max(start,first),min(end,last)
        if lo>=hi:
            continue
        def pose(t):
            u=(t-first)/(last-first)
            u=u*u*(3-2*u)
            return numbers([p+(q-p)*u for p,q in zip(a,b)])
        yield f'cut = {n} {lo-start} {hi-lo} {space} {pose(lo)} to {pose(hi)} lens {lens:g}'

def seconds(path):
    with wave.open(str(path),'rb') as f:
        check(f.getframerate()==44100 and f.getsampwidth()==2 and f.getnchannels() in (1,2),str(path))
        return math.ceil(f.getnframes()*1000/44100)

# Lara's own walk (motions/lara_walk.json, src/lara_walk.h): units a second in the loop; for getting going, for going through a
# double door and for coming to rest: seconds, units, and at which frame of the loop it goes on.
def gait():
    clips=json.loads(Path(__file__).with_name('motions').joinpath('lara_walk.json').read_text('utf8'))['clips']
    part=lambda c: ((len(c['way'])-1)/c['fps'],c['way'][-1],c.get('into',0))
    return clips['stride']['units']/(len(clips['stride']['keys'])/clips['stride']['fps']),part(clips['walk_in']),part(clips['walk_out']),part(clips['push']),{
        part(clips[k]):clips[k]['way'] for k in ('walk_in','push')}

PACE, START, STOP, PUSH, ENTRY = gait()

def walk_seconds(units, rise, rest, first=START):
    if rise and not rest and units<first[1]:                           # the picture leaves her before that
        way=ENTRY[first]
        k=max(1,next((i for i,u in enumerate(way) if u>=units),len(way)-1))
        return (k-1+(units-way[k-1])/((way[k]-way[k-1]) or 1.))/120
    loop=max(units-first[1]*rise-STOP[1]*rest,0.)/610.4
    if rise and rest:
        part=(36-first[2])%432/432
        loop=max(0.,math.floor(loop-part+.5))+part
    return loop*1.2+first[0]*rise+STOP[0]*rest

def own_pace(path, ms, slate=0, first_=START):
    """Her marks for a shot of so many ms. They are written in parts of the shot, and a new recording makes it longer or
    shorter: her pace does not change with it. She sets off later, or arrives later; where the picture leaves her on her
    way she gets as far as she gets."""
    path=[tuple(m) for m in path]
    if len(path)<2 or ms<=0:
        return path
    far=lambda a,b: 1024*math.hypot(b[1]-a[1],b[2]-a[2])
    seconds=ms/1000
    walks=lambda a,b: b[0]>a[0] and far(a,b)>180*seconds*(b[0]-a[0])
    k=1
    while k<len(path):
        if not walks(path[k-1],path[k]):
            k+=1
            continue
        e=k
        while e<len(path) and walks(path[e-1],path[e]):
            e+=1
        way=path[k-1:e]
        steps=[0.]
        for a,b in zip(way,way[1:]):
            steps.append(steps[-1]+far(a,b))
        units, f0, f1 = steps[-1], way[0][0], way[-1][0]
        rise, rest = f0>0, f1<1
        need=walk_seconds(units,rise,rest,first_)/seconds
        if need/(f1-f0)>2 and units/434>2.5 and (f1-f0)*seconds<.5:    # put somewhere else while the picture is on another
            k=e+1
            continue
        first=path[k-2][0] if k>1 else 0.                               # what stands before and after may give way
        last=path[e][0] if e<len(path) else 1.
        if rise and rest:
            f1=f0+need
            if f1>last-.01:
                f1=last-.01
                f0=f1-need
        elif rise:
            f0=1-need
        elif rest:
            f1=need
        room=first+.01 if k>1 else 0.
        if (rise and f0<room) or (rest and f1>last-.005):
            check(rise and not rest,f'Shot {slate}: {ms} ms are too short for her way, {units/434:.1f} m in {need*seconds:.1f} s')
            f0=min(max(room,way[0][0]),1.)                              # she walks on out of it: as far as she gets
        if not rest:
            t=(1-f0)*seconds
            if not rise:
                reach=t*PACE
            elif t>=first_[0]:
                reach=first_[1]+(t-first_[0])*PACE
            else:
                way_=ENTRY[first_]
                k_=min(len(way_)-2,max(0,int(t*120)))
                reach=way_[k_]+(way_[k_+1]-way_[k_])*(t*120-k_)
            if rise and reach>units:
                reach=units
            lo=0. if rise else (units-reach)/2                         # all through the shot: about the same middle
            def at(u):
                j=max(1,min(len(steps)-1,next((i for i,s in enumerate(steps) if s>=u),len(steps)-1)))
                q=(u-steps[j-1])/((steps[j]-steps[j-1]) or 1.)
                return tuple(a+(b-a)*q for a,b in zip(way[j-1][1:],way[j][1:]))
            inner=[(s,w) for s,w in zip(steps,way) if lo<s<lo+reach]
            way=[(0.,*at(lo))]+[(0.,*w[1:]) for s,w in inner]+[(0.,*at(lo+reach))]
            steps=[0.]+[s-lo for s,_ in inner]+[reach]
            units=reach
        way=[(f0+(f1-f0)*s/units,*w[1:]) for s,w in zip(steps,way)]
        way[0], way[-1] = (f0,*way[0][1:]), (f1,*way[-1][1:])
        path[k-1:e]=way
        k=k-1+len(way)
    for a,b in zip(path,path[1:]):
        check(a[0]<b[0],f'Shot {slate}: her marks cross')
    return path

def compile_talk(name,shots,recordings,timing,bank,report):
    en,ko,dubs=[],[],[]
    clock=0
    partners={s.role['actor'] for s in shots if s.role}
    check(len(partners)<=1,'Use one featured partner per talk')
    if partners:
        en.append('npc = '+next(iter(partners)))
    for s in shots:
        if not s.lines:
            s.lines.append(Line('','','','',s.length))
        cursor=0
        for i,line in enumerate(s.lines):
            lead=s.lead if not i else 0
            if line.who:
                # Keep the fallback timing stable across machines, even without a voice pack.
                estimate=max(1420, round((s.length-s.lead)*len(line.en)/sum(len(l.en) for l in s.lines)))
                line.duration=timing.get((line.key,lead),estimate)+lead
                key=(line.key,lead)
                if key in recordings:
                    line.sound=recordings[key]
                    line.duration=max(1400,bank[line.sound]+170)
            cursor+=line.duration
        total=cursor
        if s.slate>4:                                                  # (up to the call she stands at her desk)
            s.path=own_pace(s.path,total,s.slate,PUSH if s.push else START)
            if s.put:
                s.put=(s.path[0][1],s.path[0][2],s.put[2],s.path[0][3])
            if s.clearance:
                gap,when=closest_approach(s.path,s.peer)
                check(gap>=s.clearance-.02,f'Shot {s.slate} at {when:.1%}: with these recordings only {gap:.3f} blocks between them')
        start=0
        en.append(f'; Shot {s.slate:02d}')
        report.append(dict(talk=name,shot=s.slate,ms=total,offset=clock,lines=[]))
        body=s.body
        for j,line in enumerate(s.lines):
            end=start+line.duration
            dubs.append(line.sound)
            n=len(dubs)
            lead=(s.lead if not j else 0) if line.who else -1
            body,sound=s.changes.get(j,(body,s.sound if not j else '-'))
            en.append(f'cue = {s.slate} {line.duration} {lead} {body} {s.glass} {sound}')
            if s.role:
                part=s.role['lines'][j]
                lo=s.role['lines'][j-1]['end'] if j else 0.
                en.append(f"role = {s.role['clip']} {lo:g} {part['end']:g}")
                for f,face in part['face']:
                    ms=round(f*line.duration)
                    en.append(f'reaction = {n} {ms} {face}')
            if s.put and not j:
                en.append('put = '+' '.join(f'{x:.6g}' for x in s.put))
            if s.push:
                en.append('push = '+s.push)
            for f,which,way in s.doors:
                if start<=round(f*total)<end:
                    en.append(f'door = {round(f*total)-start} {which} {way}')
            en.extend(motion(s,start,end,total,n))
            en.append(line.say(0))
            ko.append(line.say(1))
            report[-1]['lines'].append(dict(line=n,start=start,ms=line.duration,recording=line.sound,
                                           actor=line.who,subtitle=line.ko))
            start=end
        clock+=total
    check(len(dubs)<=256 and sum(x.startswith('cut =') for x in en)<=128,'Split long talk '+name)
    if any(x!='-' for x in dubs):
        en.insert(0,'dub = '+' '.join(dubs))
    return '\n'.join(en),'\n'.join(ko)

def render(source, templates, out, recordings, timing, bank):
    report=[]
    pages=[(templates/name).read_text('utf8') for name in ('home.quest','home.ko.quest')]
    for name,shots in source.items():
        for lang,content in enumerate(compile_talk(name,shots,recordings,timing,bank,report)):
            start,end='; begin reel '+name+'\n','; end reel '+name+'\n'
            text=pages[lang]
            check(text.count(start)==1 and text.count(end)==1,'Missing reel slot '+name)
            pages[lang]=text[:text.index(start)+len(start)]+content+'\n'+text[text.index(end):]
    for name,page in zip(('home.quest','home.ko.quest'),pages):
        write(out/name,page)
    return report

def stage_level(src, out):
    """Patch only staging copies of a matched CAB2 level, keeping all other clips."""
    import trlev, build_home as bh, posebank, west_traffic as wt, cinema_motion
    data=src/'DATA'
    phd=(data/'GYM.PHD').read_bytes()
    level=trlev.read_level(data/'GYM.PHD')
    check(len(level.rooms)==199 and len(level.items)>=253 and level.items[252][0]==27
          and trlev.write_tr1(level)==phd,'Expected a round-trippable 199-room Home')
    count=sum(bh.drop_cd_track(level,k) for k in range(26,51))
    check(not any(bh.drop_cd_track(level,k) for k in range(26,51)),'Tutorial trigger remains')
    out.mkdir(parents=True,exist_ok=True)
    drv=bytearray((data/'GYM.DRV').read_bytes())
    check(drv[-72:-68]==b'CAB2' and struct.unpack_from('<I',drv,len(drv)-68)[0]==len(phd),
          'CAB2 driver file and level are from different builds')
    updated=trlev.write_tr1(level)
    struct.pack_into('<I',drv,len(drv)-68,len(updated))
    (out/'GYM.PHD').write_bytes(updated)
    bank=posebank.Bank()
    pdp=data/'GYM.PDP'
    parsed=wt.read_pdp(pdp)
    actors=wt.AnimSet(parsed)
    cinema_motion.bake(bank,actors)
    mot=(data/'GYM.MOT').read_bytes()
    magic,size,total=struct.unpack_from('<4sII',mot)
    check(magic==b'MOT1' and size==pdp.stat().st_size and total<=16384,'Motion bank mismatch')
    phy=drv.index(b'PHY2')
    check(struct.unpack_from('<I',drv,phy+4)[0]==size,'Driver and cast mismatch')
    actors.store(parsed)
    packed=wt.write_pdp(parsed)
    size=len(packed)
    struct.pack_into('<I',drv,phy+4,size)
    (out/'GYM.PDP').write_bytes(packed)
    (out/'GYM.DRV').write_bytes(drv)
    pos=12
    clips=[]
    for _ in range(total):
        name,rig,n,frames,contact,loop=struct.unpack_from('<48sHHHhI',mot,pos)
        key=(rig,name.partition(b'\0')[0].decode('ascii'))
        end=pos+60+(20+4*n)*frames
        if key not in bank.clips:
            clips.append(mot[pos:end])
        pos=end
    check(pos==len(mot),'Truncated or trailing MOT data')
    for (rig,name),(n,contact,loop,frames) in bank.clips.items():
        clips.append(struct.pack('<48sHHHhI',name.encode(),rig,n,len(frames),contact,loop)+b''.join(frames))
    (out/'GYM.MOT').write_bytes(struct.pack('<4sII',magic,size,len(clips))+b''.join(clips))
    print(f'Motion {len(bank.clips)} clips, removed {count} Home tutorial actions')

def bake(scripts, args):
    import subprocess
    out=args.out
    # Proofs precede generation. Record decisions outside the public checkout.
    # A camera cut can have independent grip and performance approvals.
    proofs=[dict(name=p,talk=name,shot=s.slate) for name,group in scripts.items()
            for s in group for p in s.proofs]
    decisions=json.loads(args.decisions.read_text('utf8')) if args.decisions else {}
    for task in proofs:
        task['approved']=decisions.get(task['name'])=='approved'
    write(out/'proofs.json',json.dumps(proofs,indent=2))
    if args.plan:
        print('Review:',', '.join(p['name'] for p in proofs if not p['approved']) or 'clear')
        return
    if args.decisions or args.complete:
        pending=[p['name'] for p in proofs if not p['approved']]
        check(not pending,'Review pending: '+', '.join(pending))
    audio=out/'trr_sounds'
    lines=[l for shots in scripts.values() for s in shots for l in s.lines]
    import cinema_voice
    profile=args.cast or args.reel.with_suffix('.cast.json')
    book=json.loads(profile.read_text('utf8')) if profile.exists() else {}
    session=cinema_voice.notes(scripts,book)
    queue={l.key:row for l,row in zip(lines,session)
           if not args.takes or not (args.takes/(l.key+'.wav')).exists()}
    write(out/'queue.json',json.dumps(queue,ensure_ascii=False,indent=2))
    write(out/'session.json',json.dumps(session,ensure_ascii=False,indent=2))
    if args.worker and queue:
        check(args.takes and args.worker.is_file(),'Supply a worker script and --takes')
        subprocess.run([str(args.python),'-B','-I',str(args.worker),str(out/'queue.json'),str(args.takes)],check=True)
    if args.takes:
        cinema_voice.review(session,args.takes)
        write(out/'session.json',json.dumps(session,ensure_ascii=False,indent=2))
    have,bank,timing={}, {}, {}
    write_pack=['[level]','level = 0']
    if args.libs:
        sys.path.insert(0,str(args.libs.resolve()))
    from cinema_audio import recording, score_pack
    import cinema_foley
    cinema_foley.TAKES=args.foley
    for group in scripts.values():
        for s in group:
            for i,l in enumerate(s.lines):
                dst=audio/('film_'+l.key+'.wav')
                src=args.takes/(l.key+'.wav') if args.takes else None
                if not src or not src.exists():
                    check(not args.complete,'Missing recording '+l.key)
                    continue
                lead=s.lead if not i else 0
                # Keep separate generated media when a silent lead changes.
                if lead:
                    dst=dst.with_stem(dst.stem+'_'+str(lead))
                if dst.stem not in bank:
                    recording(src,dst,l,lead,args.align)
                    bank[dst.stem]=seconds(dst)
                    write_pack.extend(['',f'[sound {dst.stem}]',f'file = {dst.name}','bus = sfx','volume = 80'])
                have[l.key,lead]=dst.stem
                timing[l.key,lead]=max(1400,bank[dst.stem]+170)-lead
    report=render(scripts,ROOT/'quests',out/'trr_quests',have,timing,bank)
    if args.music:
        score_pack(scripts,report,write_pack,audio)
        report=render(scripts,ROOT/'quests',out/'trr_quests',have,timing,bank)
    if args.level:
        check(not args.complete or args.props,'A complete level needs the Blender prop library')
        stage_level(args.level, out/'DATA')
    if args.props:
        payload=args.props.read_bytes()
        magic,models=struct.unpack_from('<4sI',payload)
        check(magic==b'SET1' and models in (13,14),'Expected the original props or the furnished inn')
        offset=8
        total=0
        for _ in range(models):
            n,=struct.unpack_from('<I',payload,offset)
            total+=n
            check(n and n%3==0 and n<=450000 and total<=1500000,'Invalid Blender triangles')
            offset+=4+n*40
        check(offset==len(payload),'Truncated or trailing Blender data')
        (out/'DATA').mkdir(parents=True,exist_ok=True)
        (out/'DATA'/'GYM.SET').write_bytes(payload)
        grips=args.props.with_suffix('.GRP').read_bytes()
        validate_grips(grips)
        (out/'DATA'/'GYM.GRP').write_bytes(grips)
    if args.complete:
        expected={l.key for l in lines}
        check(expected=={k[0] for k in have},'Unbound take')
        check(len(bank)+sum(line.startswith('[sound reel') for line in write_pack)<=256,'Too many sounds')
        if args.align:
            for row in report:
                for l in row['lines']:
                    if l['actor'] and l['actor'] not in CAST:
                        check((audio/(l['recording']+'.wav.lip')).is_file(),'Missing phonemes')
    if args.write_source:
        render(parse(args.reel),ROOT/'quests',ROOT/'quests',{},timing,{})
    write(audio/'cinema.sound','\n'.join(write_pack))
    write(out/'cuts.json',json.dumps(report,ensure_ascii=False,indent=2))
    checks=[]
    for row in report:
        for t in (.18,.55,.88):
            n=row['shot']
            ms=int(t*row['ms'])
            checks.append(f"{row['talk']}|town frame {n} {ms}; wait 5; shotui {{dir}}\\s{n:02d}_{ms}.png")
    write(out/'review.txt','\n'.join(checks))
    import cinema_library
    cinema_library.snapshot(out,args.reel,book,LIBRARY,scripts,report,session,proofs)
    if args.worker and args.complete:
        write(out/'queue.json','{}')
    print(f'{len(report)} shots, {len(lines)} lines, {len(have)} takes, {sum(r["ms"] for r in report)/1000:.1f} seconds')

if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('out',type=Path)
    cli.add_argument('--reel',type=Path,default=ROOT/'opening.reel')
    cli.add_argument('--level',type=Path,help='Read-only game 1 folder for staging the Home motion and trigger data')
    cli.add_argument('--write-source',action='store_true',help='Refresh silent fallback in the source quests')
    cli.add_argument('--props',type=Path,help='Blender cinema_props.py output GYM.SET')
    cli.add_argument('--takes',type=Path)
    cli.add_argument('--cast',type=Path,help='Optional voice direction by actor and scene')
    cli.add_argument('--plan',action='store_true',help='List fittings before recording or staging anything')
    cli.add_argument('--decisions',type=Path,help='Local review decisions keyed by proof name')
    cli.add_argument('--foley',type=Path,help='Local foley takes, one WAV per name in cinema_foley.SOUNDS')
    cli.add_argument('--worker',type=Path)
    cli.add_argument('--python',type=Path,default=Path(sys.executable))
    cli.add_argument('--libs',type=Path,help='Optional local PocketSphinx site directory')
    for flag in ['complete','music','align']:
        cli.add_argument('--'+flag,action='store_true')
    args=cli.parse_args()
    check(not args.level or not args.out.resolve().is_relative_to(args.level.resolve()),'Use a separate staging directory')
    bake(parse(args.reel),args)
