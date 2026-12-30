"""Source and data inventory. LUFS columns are dry estimates at unity controls, not captures."""
import collections
import csv
import hashlib
import math
from pathlib import Path
import re
import subprocess
import sys
import sounds

DIST = (2,10,50)
FIELDS = 'event source bank clip takes lu2 lu10 lu50 walls simultaneous double basis'.split()
CALL = re.compile(r'\b(?:(?:citysound|sound|seavoice)::(?:play|engine|hit|land|foot|cars|trains|animals|passers|jostle|bang)|feelsound::\w+|speech::(?:say|announce|find)|veh_audio::(?:push_cue_3d|publish)|shoot|hum|loop|cue|sound|incident)\s*\(')
WORD = re.compile(r'\b[a-z][a-z_0-9]*\b')


def smooth(t):
    t = min(1,max(0,t))
    return t*t*(3-2*t)


def db_at(r, gain=1., route=''):
    pack,key = r['pack'],r['key']
    near,reach = max(.5,float(r['near'])),float(r['reach'])
    loop = int(r['flags'])&1
    level = float(r['level'])*gain
    point = lambda d: near/max(d,near)*(1-smooth((d/reach-.55)/.45))
    model,wall,cap='town source','yes','44 shots shared' if not loop else '60 orders shared'
    if route=='self':
        model,wall,cap='listener contact','local','10 tails + 2 loops'
        point=lambda d:1
    elif route=='float':
        point=lambda d:max(0,1-d/470)/(1+.014*d)
        model,cap='seaplane fallback','two engines + wake'
    elif pack=='voices':
        model,wall,cap='face','town only','1 + fade'
        point=lambda d:min(1,3*1024/(434*d))*min(1,max(0,1-(d*434/1024-3)/30))
        if route=='local':
            model,wall='receiver or self','local'
            point=lambda d:1
    elif pack=='street':
        model,cap='street line','7 speech + 5 beds'
        near,reach=1.9,24
        level*=.42
        if key.startswith('mur_'):
            near,reach,level=15,85,.40*gain
        if key.startswith('jf_'): near,reach=2.4,30
        if key=='st_n_ring': level=.20*gain
    elif pack=='cry':
        reach=120
        model='cry before crowd trim'
        if loop: model,wall,point='crowd layer','bed',lambda d:1
    elif pack=='fight' and key.startswith(('gun_','tail_','echo_')):
        model,cap='report layer before peak trim','128 parts shared'
        point=lambda d:1/(1+d/14)
    elif pack=='ropeway':
        model,cap='cable','12 shots + loops'
        reach=dict(rope_door=30,rope_clamp=45,rope_sheave=60,rope_creak=28,rope_house=55,rope_tune=42,rope_ride=0)[key]
        point=lambda d:5/max(5,d)*min(1,max(0,(reach-d)/(.4*reach)))
        if not reach: point,wall=lambda d:1,'local'
    elif pack=='venice' and key.startswith('strip_') and loop:
        model='airfield'
        reach=dict(strip_gen=55,strip_cart=17,strip_far=1400,strip_roar=220,strip_rev=195,strip_idle=115).get(key,reach)
        point=lambda d:max(0,1-d/reach)
    elif pack=='venice' and key.startswith('boat_') and loop:
        model,wall,point='aboard','local',lambda d:1
    elif pack=='deep' or key.startswith(('ud_','kd_','ub_')):
        model,wall,cap='station strike','room/cab','24 strikes + 21 beds'
        point=lambda d:min(1,(near+3)/d)*smooth((reach-d)/(.35*reach))
        if loop: model,point='station bed at unit control',lambda d:1
    elif pack=='wav':
        model,wall,cap='Home WAV','local','1 per id'
        point=lambda d:1
        if route in ('sea','sands'):
            lo,hi=(12,45) if route=='sea' else (14,60)
            point=lambda d:1-smooth((d*434/1024-lo)/(hi-lo))
            wall='indoors'
        elif route=='country':wall='indoors'
        elif route=='bell':
            point=lambda d:(1-smooth((d*434/1024-20)/180))/math.sqrt(2)
            wall='indoors'
    elif pack=='sea':
        model,wall,cap,point='show stereo','no','6 + visit',lambda d:1
    elif key.startswith('bed_') or (loop and key.startswith(('amb_','room_'))):
        model,wall,point='bed at unit control','room',lambda d:1
    elif key.removesuffix('_r') in ('trader','shout','laugh','child_call'):
        base=point
        point=lambda d:base(max(22,d))
    channels=2 if int(r['channels'])==1 else 1
    return [round(float(r['playback'])+sounds.db(channels*(level*point(d))**2),2)
            if point(d)*level>0 else 'off' for d in DIST]+[wall,cap,model]


def read(path):
    with path.open(encoding='utf8') as f:
        yield from csv.DictReader(f,delimiter='\t')


class Book:
    def __init__(self,args):
        self.args=args
        self.text={}
        self.hits=collections.defaultdict(list)
        self.calls=[]
        self.used=set()
        self.groups=collections.defaultdict(list)
        self.index=collections.defaultdict(dict)
        self.missing=[]
        self.words={}
        self.unresolved=[]
        self.files={}
        for r in read(args.out/'clips.tsv'):
            self.groups[r['pack'],r['key']].append(r)
            self.index[r['pack']][r['index']]=r['key']
        self.median={k:sorted(v,key=lambda x:float(x['playback']))[len(v)//2] for k,v in self.groups.items()}
        self.keys={k for p,k in self.groups}
        self.keys.update(re.sub('_[abcd]$','',k) for p,k in self.groups if p=='wav')
        self.keys.update(k.rsplit('_',1)[0] for p,k in self.groups if p=='street')
        self.alias=collections.defaultdict(list)
        self.vol={}
        self.source()

    def source(self):
        for path in sorted((self.args.tree/'src').glob('*')):
            if path.suffix not in ('.cpp','.h','.inl'): continue
            lines=path.read_text('utf8',errors='ignore').splitlines()
            self.text[path.name]=lines
            relevant=re.search('sound|ears|hum|mix|lock|orders|episode|report|dagger|impact|melee|gun|fight|deep|closed|room|play|cry|ride|rope|boat|plane|strip|museum|trifle|bench|loose|wild|hook|lamp|machine|year|winter|car|vehicle|toy|feel|traffic|tale|animal|beast|sky|folk|spar|cycle|rewind|wonder|quest|city_bus',path.name)
            for number,line in enumerate(lines,1):
                s=line.partition('//')[0]
                match=CALL.search(s)
                if not match and not relevant: continue
                loc=f'src/{path.name}:{number}'
                if match:
                    self.calls.append(dict(source=loc,call=match[0][:-1],expression=s.strip()[:220]))
                if 'X(' in s or not s.strip(): continue
                tokens=set(re.findall(r'"([a-z][a-z0-9_]+)"',s))
                if path.name in ('city_sound.cpp','city_sound_land.inl'):
                    tokens.update(WORD.findall(s))
                for key in tokens & self.keys:
                    if len(key)<4 and not match and key not in ("owl","fox"): continue
                    self.hits[key].append((loc,s.strip()))
        home=self.args.tree/'laras_home/sounds/home.sound'
        cue=None
        for i,line in enumerate(home.read_text('utf8').splitlines(),1):
            if line.startswith('['):
                cue=line[1:-1].split()[-1]
            key,_,value=line.partition('=')
            if key.strip()=='file':
                clip=Path(value.strip()).stem
                self.alias[cue].append(clip)
                self.files[cue,clip]=f'laras_home/sounds/home.sound:{i}'
            if key.strip()=='volume': self.vol[cue]=float(value)/100

    def loc(self,file,needle):
        for n,line in enumerate(self.text.get(file,[]),1):
            if needle in line:return f'src/{file}:{n}'
        raise ValueError(f'cannot locate {file} {needle}')

    def write(self,event,loc,pack,key,gain=1.,route='',twice='unverified'):
        group=pack,key
        if group not in self.groups:
            self.missing.append((event,loc,key))
            self.writer.writerow([event,loc,pack,key,0,'?','?','?','?','0','-','missing'])
            return
        self.used.add(group)
        r=self.median[group]
        levels=db_at(r,gain,route)
        self.writer.writerow([event,loc,pack,key,len(self.groups[group]),*levels[:5],twice,levels[5]])

    def quest(self):
        sys.path.insert(0,str(self.args.tree/'tools'))
        import quest_check as quest
        def report(loc,reason): raise ValueError(loc+' '+reason)
        for path in sorted((self.args.tree/'laras_home/quests').glob('*.quest')):
            if path.name.endswith('.ko.quest'): continue
            for s in quest.read(path,report):
                event=path.stem+'/'+s.name
                order=0
                for key,who,value,loc,_ in quest.words(s,False,s,report,False):
                    if not who or who in ('silent','-'):continue
                    actor=who.split('/')[-1]
                    if key=='say': order+=1
                    dub=s.get('dub').split()
                    source='laras_home/quests/'+loc
                    if key=='say' and len(dub)>=order and dub[order-1]!='-':
                        self.wav(event+' dub',source,dub[order-1])
                    elif s.get('cue'):
                        self.unresolved.append((event,source,'timed scene'))
                    else:
                        digest=hashlib.sha256((actor+'|'+value).encode()).hexdigest()[:16]
                        self.words[digest]=value
                        local=actor=='lara' or s.trigger()[0]=='call' or actor==s.get('rings')
                        self.write(event+' '+actor,source,'voices',digest,route='local' if local else '',twice='one lead')
                for key,value,loc in s.rows:
                    if key=='do' and value.startswith('sound '):
                        self.wav(event,'laras_home/quests/'+loc,value.split()[1])
                    if key=='do' and value.startswith('buy '):
                        self.write(event+' sale','laras_home/quests/'+loc,'missing','cash receipt')

    def wav(self,event,source,cue):
        if cue not in self.alias:
            self.unresolved.append((event,source,'external sound '+cue))
            return
        for clip in self.alias[cue]:
            self.write(event,source,'wav',clip,self.vol.get(cue,1),route=cue,twice='retrigger fades')

    def machines(self):
        a=self.args
        exe=a.out/'voice_lines.exe'
        inputs=[a.tree/'tools/voice_lines.cpp',sounds.HERE/'build_lines.cmd',*(a.tree/'src').glob('*')]
        if not exe.exists() or any(f.stat().st_mtime>exe.stat().st_mtime for f in inputs):
            subprocess.run([str(sounds.HERE/'build_lines.cmd'),str(a.tree.resolve()),str(a.out.resolve())],check=True,timeout=45)
        path=a.out/'machines.tsv'
        with path.open('wb') as f, (a.out/'machines.log').open('wb') as log:
            subprocess.run([str(exe.resolve()),str((a.data/'city.trc').resolve())],stdout=f,stderr=log,check=True,timeout=45)
        sys.path.insert(0,str(a.tree/'laras_home/city'))
        import voices
        table,_,_,bad=voices.wanted(path)
        for hz,size,where,words in bad:
            table[f'{voices.key(hz,size,words):016x}']=dict(where=where,who=f'uncast_{hz}_{size}',text=words)
        lines={}
        for i,(hz,size,kind,where,t) in enumerate(voices.rows(path),1):
            lines.setdefault(where,i)
            lines[f'{voices.key(hz,size,t):016x}']=i
        for key,r in table.items():
            place=r['where']
            self.words[key]=r['text']
            loc='machines.tsv:'+str(lines.get(key,lines[place]))
            self.write(place+' '+r['who'],loc,'voices',key,route='local',twice='assembled')
        for file,lines in self.text.items():
            for i,line in enumerate(lines,1):
                for actor,t in re.findall(r'speech::key\("(\w+)",\s*"([^"]+)"\)',line):
                    key=hashlib.sha256((actor+'|'+t).encode()).hexdigest()[:16]
                    self.words[key]=t
                    self.write(actor+' line',f'src/{file}:{i}', 'voices',key)

    def scripts(self):
        def say(who,words,scene,loc):
            key=hashlib.sha256((who+'|'+words).encode()).hexdigest()[:16]
            self.words[key]=words
            self.write(scene+' '+who,loc,'voices',key,route='local' if who=='lara' or scene.startswith('film/') else '',twice='one lead')
        for p in sorted((self.args.tree/'laras_home/films').glob('*.film')):
            for n,line in enumerate(p.read_text('utf8').splitlines(),1):
                if not line.strip().startswith('say '):continue
                who,_,words,*_=line.strip()[4:].split('|')
                say(who.strip(),words.strip(),'film/'+p.stem,'laras_home/films/'+p.name+':'+str(n))
        for n,line in enumerate(self.text.get('city_last_train.h',[]),1):
            m=re.search(r'case (\w+): return 0x([0-9a-fA-F]{16})ull',line)
            if m: self.write('train '+m[1],f'src/city_last_train.h:{n}','voices',m[2].lower(),twice='one lead')
        for file in ('chamber_lines.inl','city_talk.inl','parlour_play.inl','strip_play.cpp'):
            for n,line in enumerate(self.text.get(file,[]),1):
                loc=f'src/{file}:{n}'
                if file=='city_talk.inl':
                    m=re.search(r'\{L"[^"]+",L"[^"]+","([^"]+)"\}',line)
                    if m:
                        for who in 'older_woman older_man woman2 man2 woman man'.split():
                            say(who,m[1],'street',loc)
                elif file=='parlour_play.inl':
                    if 'words[]=' in line:
                        for t in re.findall('"([^"]*)"',line): say('bassi',t,'parlour',loc)
                else:
                    for who,t in re.findall(r'(?:line\(|\{)"(\w+)",\s*"([^"]+)",L"',line):
                        say(who,t,file.split('_')[0],loc)

    def triggers(self):
        for (pack,key),takes in self.groups.items():
            if pack=='voices': continue
            gain=1.
            refs=[]
            if pack=='street':
                prefix=key.rsplit('_',1)[0]
                if key.startswith('mur_'): refs=[(self.loc('city_hum_audio.h','const char* kinds'),key)]
                elif key.startswith('st_n_'): refs=[(self.loc('city_hum_audio.h','st_n_%s'),key)]
                elif key.startswith('jf_'): refs=[(self.loc('city_hum_audio.h','folk.find'),key)]
                else:
                    hits=self.hits.get(prefix,[])
                    if not hits:
                        line=self.hum.get(prefix)
                        if line: hits=[(line,prefix)]
                    refs=hits
            elif pack=='cry':
                refs=[(self.loc('city_outcry_audio.h','crowd_panic_near' if key.startswith('crowd') else 'cry_%s_l' if re.search('_l[0-9]',key) else 'cry_%s_%s'),key)]
            elif pack=='fight' and key.startswith('gun_'):
                part=key.split('_',2)[-1]
                if part in ('open','hall','street','tunnel'): refs=[(self.loc('city_reports.h','wholes[]'),key)]
                else: refs=[(self.loc('city_reports.h','"'+part+'"'),key)]
            elif pack=='sea':
                refs=[(self.loc('sea_voice.cpp','name[Whichs]'),key)]
            elif pack=='wav':
                for cue,clips in self.alias.items():
                    if key not in clips:continue
                    gain=self.vol.get(cue,1)
                    if cue in ('country','sands','sea','heights','organ','cave'):
                        self.write(cue+' bed',self.files[cue,key],pack,key,gain,cue,'one per bed')
                    elif cue.startswith('museum_'):
                        self.write(cue,self.loc('museum.cpp','"museum_"'),pack,key,gain,cue,'retrigger fades')
                    else:
                        for source,line in self.hits.get(cue,[]):
                            if 'sound::play(' not in line and ('dagger_play' in source or 'clothes' in line):
                                self.write(cue,source,pack,key,gain,cue,'retrigger fades')
            else:
                if pack=='city' and ('footsteps',key) in self.groups:continue
                refs=self.hits.get(key,[])
                if not refs and key.endswith('_r'): refs=self.hits.get(key[:-2],[])
                if key.startswith('kd_horn_'): refs=[(self.loc('city_deep_mix.h','name[8] ='),key)]
                if key.startswith('piano_'): refs=[(self.loc('city_rooms_t.cpp','piano_%02d'),key)]
                if pack=='ropeway':
                    gain={'rope_house':.8,'rope_tune':.42,'rope_ride':.62,'rope_clamp':.75,'rope_door':.7,'rope_sheave':.6,'rope_creak':.7}.get(key,1.)
            for loc,description in refs:
                # Keep the expression in calls.tsv. The event table stays readable.
                if 'seaplane_play.inl' in loc and 'loop(' in description:
                    self.write('seaplane '+key,loc,pack,key,.68 if key=='strip_roar' else 1.,'float','paired' if key=='strip_roar' else 'single')
                else:
                    self.write(key.replace('_',' '),loc,pack,key,gain,'self' if pack=='joy' else '')

    def contacts(self):
        path=self.args.out/'contacts.tsv'
        if not path.exists():
            self.missing.append(('contact sweep','test/sound_walk.cpp','run walk first'))
            return
        locations={k:self.loc('feelsound.cpp',k) for k in ('bool climb(','bool toy(','void ride(')}
        locations['cable']=self.loc('ropeway.cpp','loop("rope_ride"')
        lookup={key:pack for pack,key in self.groups if pack in ('city','footsteps','joy','ropeway')}
        for t in read(path):
            key=t['key']
            event=t['event']
            if event.startswith('sole '):
                loc=self.loc('city_sound.cpp','Footing footing(')
            elif event.startswith('material '):
                method=dict(walk='foot',run='foot',land='land',slide='brake',palm='palm')[event.split()[-1]]
                loc=self.loc('feelsound.cpp',' '+method+'(int m,')
            elif event in ('take','release'):
                kind='ledge pipe ladder bar line awning beam rope masonry'.split()[int(t['kind'])]
                loc=locations['bool climb(']
                event=kind+' '+event
            elif event.endswith(' cable'): loc=locations['cable']
            elif event.endswith(' ride'): loc=locations['void ride(']
            else: loc=locations['bool toy(']
            pack=lookup.get(key,'missing')
            gain=float(t['gain'])
            # The captured controller gain already includes group.level.
            if pack!='missing' and not event.endswith(' cable'):
                gain/=float(self.median[pack,key]['level'])
            self.write(event+' #'+t['row'],loc,pack,key,gain,'self','contact controller')

    def other(self):
        for event,needle,key in [('take purse','case TakesPurse:','leather lift'),('return purse','case GivesBack:','purse return'),
                                 ('give coin','case GivesCoin:','coin drop')]:
            self.write(event,self.loc('city_trifle.cpp',needle),'missing',key)
        for press in 'up down left right enter esc'.split():
            self.write('menu '+press,self.loc('menu.cpp','handle(K_'+press.upper()+')'),'missing','menu '+press)
        self.write('menu mouse',self.loc('menu.cpp','void mouse_click()'),'missing','menu click')
        for event,key in zip('mount dismount climb slide board stand sit out clamber'.split(),
                              'creak step_wood step_wood hit_cloth chain step_steel creak chain step_steel'.split()):
            pack='footsteps' if ('footsteps',key) in self.groups else 'city'
            self.write('pier '+event,self.loc('city_rides.cpp','const char* cue = action'),pack,key,.58)
        for call in self.calls:
            if call['call']=='sound::play' and '"museum_"' not in call['expression']:
                for key in re.findall(r'"([a-z_0-9]+)"',call['expression']):
                    self.wav(key,call['source'],key)
            if call['call'] in ('sound::engine','veh_audio::push_cue_3d','veh_audio::publish'):
                self.writer.writerow([call['expression'][:90],call['source'],'procedural',call['call'],1,'rpm','rpm','rpm','indoor','vehicle mixer','unverified','dynamic'])
        for (pack,key),takes in self.groups.items():
            if (pack,key) in self.used:continue
            if pack=='city' and ('footsteps',key) in self.groups: why='replaced by footsteps'
            elif pack=='voices':why='unmatched key, may be scripted or assembled'
            else:why='no static call found'
            self.unused.append(dict(pack=pack,key=key,indices=','.join(r['index'] for r in takes),reason=why))

    def run(self):
        self.hum={}
        for n,line in enumerate(self.text['city_hum_words.inl'],1):
            m=re.search(r'"(st_[^"]+)"',line)
            if m:self.hum[m[1]]=f'src/city_hum_words.inl:{n}'
        self.unused=[]
        out=self.args.out
        with (out/'events.tsv').open('w',encoding='utf8',newline='') as stream:
            self.writer=csv.writer(stream,delimiter='\t')
            self.writer.writerow(FIELDS)
            self.quest()
            self.machines()
            self.scripts()
            self.triggers()
            self.contacts()
            self.other()
        sounds.table(out/'calls.tsv',self.calls)
        for file,entries in [('missing_events',self.missing),('external',self.unresolved)]:
            with (out/(file+'.tsv')).open('w',encoding='utf8',newline='') as f:
                w=csv.writer(f,delimiter='\t')
                w.writerow(['event','source','cue'])
                w.writerows(entries)
        with (out/'record.tsv').open('w',encoding='utf8',newline='') as f:
            w=csv.writer(f,delimiter='\t')
            w.writerow(['event','source','key','seconds_est','loop','words'])
            for event,loc,key in self.missing:
                if key in self.words:
                    t=self.words[key]
                    w.writerow([event,loc,key,round(.3+len(t.split())*.38,1),'no',t])
        if self.unused:sounds.table(out/'unused.tsv',self.unused)
        else: (out/'unused.tsv').write_text('pack\tkey\tindices\treason\n')
        print('Events:',len(self.calls),'source expressions',len(self.used),'resolved groups',
              len(self.missing),'missing,',len(self.unresolved),'external,',len(self.unused),'without a static reference')
        return bool(self.missing or self.unresolved or self.unused)


if __name__=='__main__':
    bad=Book(sounds.arguments()).run()
    print('FAIL' if bad else 'PASS')
    raise SystemExit(bad)
