"""Mix a photographed line and the optional, separately addressable score stems."""
import re
import struct
import wave
import zlib
import numpy as np

RATE=44100
LEX={'natla':'N AE T L AH','qualopec':'K W AA L OW P EH K',"pleasure's":'P L EH ZH ER Z',
     'artefact':'AA R T AH F AE K T','kingsmere':'K IH NG Z M IH R'}

def save(path,signal):
    if not np.isfinite(signal).all():
        raise ValueError('Invalid samples')
    path.parent.mkdir(parents=True,exist_ok=True)
    with wave.open(str(path),'wb') as w:
        w.setparams((1,2,RATE,0,'NONE',''))
        w.writeframes(np.rint(np.clip(signal,-.96,.96)*32767).astype('<i2').tobytes())

def recording(src,dst,line,lead,align):
    # A changed direction reuses neither the reading nor its phoneme timings.
    import lip_sync
    with wave.open(str(src),'rb') as w:
        channels=w.getnchannels()
        if w.getframerate()!=RATE or channels not in (1,2) or w.getsampwidth()!=2:
            raise ValueError(f'{src.name} needs PCM16, mono or stereo at 44100 Hz')
        x=np.frombuffer(w.readframes(w.getnframes()),'<i2').reshape(-1,channels).mean(axis=1)/32768
    if len(x)<2205 or abs(x).max()<.01:
        raise ValueError(f'Invalid take {src.name}')
    if line.who in ('bea','natla'):
        # A narrow telephone band with a little dry signal for intelligibility.
        a=np.convolve(x,np.ones(7)/7,'same')
        x=.82*(a-np.convolve(a,np.ones(89)/89,'same'))+.18*x
    # Preserve the common gain of adjacent lines split from one approved take.
    level=src.with_suffix('.gain')
    gain=float(level.read_text('ascii')) if level.is_file() else min(.122/max(.001,x.std()),.894/abs(x).max())
    if not 0<gain<=64 or gain*abs(x).max()>.97:
        raise ValueError('Invalid gain for '+src.name)
    x*=gain
    fade=np.linspace(0,1,253)
    x[:len(fade)]*=fade
    x[-len(fade):]*=fade[::-1]
    save(dst,np.pad(x,(round(lead*RATE/1000),0)))
    lip=dst.with_suffix('.wav.lip')
    if lip.exists() and lip.read_bytes()[:8]!=struct.pack('<4sI',b'LIP1',zlib.crc32(dst.read_bytes())):
        lip.unlink()
    if align and line.who not in ('bea','natla') and not lip.exists():
        text=re.sub(r'\[.*?\]','',line.en).strip()
        if text=='Mm-hmm.':
            text='hmm'
        try:
            lip_sync.align(dst,text,LEX,lead)
        except (ValueError, RuntimeError):
            try:
                lip_sync.align(dst,text,LEX,lead,wide=True)
                return
            except (ValueError, RuntimeError):
                pass
            raise ValueError(f'{line.key} {text!r}, alignment failed')

def score_pack(scripts,report,pack,audio):
    import cinema_score
    from cinema_foley import foley,inn_steps
    for s,info in zip((s for group in scripts.values() for s in group),report):
        time=info['ms']/1000
        primary=None
        for name,fn,volume in [('sfx',foley,59),('music',cinema_score.score,33)]:
            options={}
            if name=='music' and s.sync:
                options['anchor']=s.time(s.sync[0],info['ms'])/1000
            signal=fn(s.slate,time,RATE,**options)
            if len(signal)!=round(time*RATE):
                raise ValueError(f'Bad stem duration, {s.slate} {name}')
            if name=='sfx':
                inn_steps(signal,s,time,RATE)
            if abs(signal).max()<.0001:
                continue
            if s.sound!='-':
                raise ValueError(f'Occupied opening sound in shot {s.slate}')
            key=f'reel{s.slate:02d}_{name}'
            save(audio/(key+'.wav'),signal)
            pack.extend(['',f'[sound {key}]',f'file = {key}.wav',f'bus = {name}',f'volume = {volume}'])
            if primary:
                pack.append('follow = '+primary)
            else:
                primary=key
        if primary:
            s.sound=primary
