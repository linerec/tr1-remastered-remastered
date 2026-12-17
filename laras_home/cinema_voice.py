"""Continuity notes and acoustic review for an ordered edit of local takes.

Numbers flag possible pickups. Direction and a listen across the edit decide.
"""
import json
import math
import re
import wave
from pathlib import Path
import numpy as np


def notes(scripts, book):
    """Carry a character's objective, change of thought and actual cue into the session."""
    library=json.loads(Path(__file__).with_name('cinema_actors.json').read_text('utf8'))['actors']
    actors=book.get('actors',{})
    scenes=book.get('scenes',{})
    rows=[]
    last={}
    anchors={}
    cue=None
    scene=''
    for name,shots in scripts.items():
        for shot in shots:
            section=next((b for b in scenes.get(name,[]) if b['from']<=shot.slate<=b['to']),{})
            room=section.get('scene',name)
            if room!=scene:
                last={}
                anchors={}
                cue=None
                scene=room
            for index,line in enumerate(shot.lines):
                if not line.who:
                    continue
                actor=line.who
                previous=last.get(actor)
                profile=library.get(actor,{})
                part=shot.role if shot.role and shot.role['actor']==actor else None
                delivery=part['lines'][index]['delivery'] if part else ''
                row=dict(actor=actor,direction=line.mood,text=line.en,subtitle=line.ko,
                         shot=shot.slate,talk=name,scene=room,key=line.key,
                         casting=actors.get(actor,profile.get('direction','')),objective=section.get(actor,''),
                         voice=profile.get('voice',''),reference=profile.get('reference',''),
                         timbre=profile.get('delivery',''),delivery=delivery,performance=shot.performance,
                         previous=previous,anchor=anchors.get(actor),cue=cue)
                rows.append(row)
                last[actor]=cue=dict(key=line.key,actor=actor,text=line.en,direction=line.mood)
                anchors.setdefault(actor,cue)
    after={}
    for row in reversed(rows):
        key=row['scene'],row['actor']
        row['following']=after.get(key)
        after[key]=dict(key=row['key'],text=row['text'],direction=row['direction'])
    return rows


def measure(path):
    with wave.open(str(path),'rb') as w:
        if w.getframerate()!=44100 or w.getsampwidth()!=2 or w.getnchannels() not in (1,2):
            raise ValueError('Expected 44.1 kHz PCM16')
        x=np.frombuffer(w.readframes(w.getnframes()),'<i2').reshape(-1,w.getnchannels()).mean(1)/32768.
    if len(x)<2205 or not np.isfinite(x).all() or abs(x).max()<.01:
        raise ValueError('Unusable take '+path.name)
    # 40 ms Hann frames. A downsampled autocorrelation peak estimates F0.
    rate=11025
    x=x[:len(x)//4*4].reshape(-1,4).mean(1)
    frames=np.lib.stride_tricks.sliding_window_view(x,441)[::165]
    rms=np.sqrt((frames**2).mean(1))
    active=rms>max(.002,np.percentile(rms,95)*.105)
    if not active.any():
        raise ValueError('No active speech')
    frames=frames[active]
    spec=abs(np.fft.rfft((frames-frames.mean(1,keepdims=True))*np.hanning(441),1024))**2
    corr=np.fft.irfft(spec)
    corr/=np.maximum(corr[:,0:1],1.e-10)
    peaks=(corr[:,1:-1]>corr[:,:-2]) & (corr[:,1:-1]>=corr[:,2:])
    scores=np.where(peaks[:,29:158],corr[:,30:159],0)
    best=scores.max(1)
    period=(scores>=best[:,None]*.91).argmax(1)+30
    hz=rate/period[best>.39]
    idx=np.where(active)[0]
    low=spec[:,11:135].sum()
    high=spec[:,135:420].sum()
    return dict(seconds=round(len(x)/rate,3),active=round((idx[-1]-idx[0]+1)*165/rate,3),
                f0=round(float(np.median(hz)),1) if len(hz)>=6 else None,
                level=round(float(20*np.log10(np.percentile(rms[active],70))),2),
                brightness=round(float(10*np.log10((high+1.e-9)/(low+1.e-9))),2))


def review(rows,folder):
    previous={}
    counts={}
    for r in rows:
        path=folder/(r['key']+'.wav')
        if not path.is_file():
            continue
        m=measure(path)
        r['measure']=m
        words=re.sub(r'\[.*?\]','',r['text']).split()
        m['words_s']=round(len(words)/max(.25,m['active']),2)
        actor=r['actor']
        counts.setdefault(actor,[]).append(m)
        p=previous.get((r['scene'],actor))
        if p and m['f0'] and p['f0']:
            m['jump_st']=round(12*math.log2(m['f0']/p['f0']),2)
        previous[r['scene'],actor]=m
    for r in rows:
        if 'measure' not in r:
            continue
        m=r['measure']
        others=counts[r['actor']]
        pitches=[p['f0'] for p in others if p['f0']]
        st=12*math.log2(m['f0']/np.median(pitches)) if m['f0'] else 0
        m['deviation_st']=round(st,2)
        m['colour_db']=round(float(m['brightness']-np.median([p['brightness'] for p in others])),2)
        m['check']=bool(abs(st)>3.5 or abs(m.get('jump_st',0))>4 or
                        abs(m['colour_db'])>7 or m['words_s']>5.0)
    return rows


def split_take(source, folder, first, second, cut_ms, trim_db=0.):
    """Keep one performance across a line boundary. Remove only the silence
    which the runtime inserts for subtitle clearance and minimum dwell."""
    import cinema_audio as audio
    if first['actor']!=second['actor'] or first['scene']!=second['scene']:
        raise ValueError('Joined takes require one continuing speaker')
    with wave.open(str(source),'rb') as f:
        if f.getframerate()!=44100 or f.getsampwidth()!=2 or f.getnchannels() not in (1,2):
            raise ValueError('Expected 44.1 kHz PCM16')
        x=np.frombuffer(f.readframes(f.getnframes()),'<i2').reshape(-1,f.getnchannels()).mean(1)/32768.
    a=round(cut_ms*44.1)
    b=round(max(1400,cut_ms+170)*44.1)
    if a<2205 or b+2205>=len(x) or abs(x[a-250:b+250]).max()>.035:
        raise ValueError('Split in a quiet breath before the next phrase')
    gain=min(.116/max(.001,x.std()),.87/abs(x).max())*10**(trim_db/20)
    for entry,samples in ((first,x[:a]),(second,x[b:])):
        path=folder/(entry['key']+'.wav')
        audio.save(path,samples)
        path.with_suffix('.gain').write_text(f'{gain:.9f}\n',encoding='ascii',newline='')


if __name__=='__main__':
    import sys
    sys.path.insert(0,str(Path(__file__).resolve().parent))
    import cinema as c
    root=Path(sys.argv[1])
    book=Path(__file__).with_name('opening.cast.json')
    lines=notes(c.parse(c.ROOT/'opening.reel'),json.loads(book.read_text('utf8')) if book.exists() else {})
    review(lines,root)
    c.write(Path(sys.argv[2]),json.dumps(lines,ensure_ascii=False,indent=2))
    for i,r in enumerate(lines):
        m=r.get('measure')
        if m and m['check']:
            print(i,r['shot'],r['actor'],r['text'][:38],m['f0'],m.get('jump_st'),m['deviation_st'],m['colour_db'],m['words_s'])
