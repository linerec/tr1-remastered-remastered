"""Final mastering pass after the bank makers. Takes a measured directory and a fresh output."""
from pathlib import Path
import csv
import os
import struct
import sys
import wave
import numpy as np
import sounds


def join(x, rate, rank=0):
    # Find a pair of rising zeros of similar level and colour. Cut *inside* the
    # fades. Rotate the result onto a continuous rising zero for IMA's predictor.
    y = x if x.ndim==1 else x.mean(axis=1)
    n = min(rate//7, len(y)//12)
    if n < 12: raise ValueError('loop too short')
    z = np.flatnonzero((y[:-1]<=0)&(y[1:]>0))+1
    if len(z)<2: raise ValueError('no crossing')
    def candidates(times):
        indices = np.clip(np.searchsorted(z,times),0,len(z)-1)
        for i in np.unique(z[indices]):
            if i<n or i+n>=len(y): continue
            a = y[i-n:i+n]
            spectrum = abs(np.fft.rfft(a*np.hanning(len(a))))**2
            bands = np.array([b.sum() for b in np.array_split(spectrum,12)])
            yield i,np.sqrt(bands/(bands.sum()+1)),np.log(np.mean(a*a)+1)
    head=list(candidates(np.linspace(n,len(y)*.3,30)))
    tail=list(candidates(np.linspace(len(y)*.7,len(y)-n-1,30)))
    if not head or not tail: raise ValueError('no usable loop points')
    floor = np.log(np.mean(y*y)+1)-1
    _,a,b=sorted((np.linalg.norm(s-t)+.26*abs(h-k)+.6*max(0,floor-min(h,k))+
               .35*(1-(j-i)/len(y)),i,j)
              for i,s,h in head for j,t,k in tail)[rank]
    angle = np.linspace(0,np.pi/2,2*n)
    if x.ndim>1: angle=angle[:,None]
    fade = x[b-n:b+n]*np.cos(angle)+x[a-n:a+n]*np.sin(angle)
    loop = np.concatenate((fade,x[a+n:b-n]))
    # The centre is a common zero, including the two slopes on either side.
    # IMA resets to zero. Cross at a low-slope zero within the overlap,
    # matching the *two sides* the listener will hear after encoding.
    y=loop if loop.ndim==1 else loop.mean(axis=1)
    z=np.flatnonzero((y[:-1]<=0)&(y[1:]>0))+1
    edge=min(rate//8,len(loop)//3)
    def cost(i):
        region=y[np.arange(i-edge,i+edge)%len(y)]
        power=abs(np.fft.rfft(region.reshape(2,-1)*np.hanning(edge)))**2
        bands=np.add.reduceat(power,np.unique(np.clip(np.array([0,100,250,500,1000,2000,4000,8000])*edge//rate,0,power.shape[1]-1)),axis=1)
        a,b=np.sqrt(bands/(bands.sum(axis=1,keepdims=True)+1))
        level=abs(np.log((bands[0].sum()+1)/(bands[1].sum()+1)))
        return np.linalg.norm(a-b)+.18*level+(abs(y[i-1])+abs(y[i]))/1500
    if not len(z): raise ValueError('missing loop zero')
    cut=min(z[::max(1,len(z)//160)],key=cost)
    return np.roll(loop,-cut,axis=0)


def soften(x, rate):
    # A few counts either side of a hard cut, never a low pass over the take.
    # Smooth only isolated transitions. Leave attacks with a noisy shoulder alone.
    d=np.diff(x)
    js=np.flatnonzero(abs(d)>max(3850,7*np.sqrt(np.mean(d*d))))
    js=js[(js>=9)&(js<len(d)-9)]
    if not len(js): return
    nearby=d[js[:,None]+np.r_[-9:-2,3:10]]
    js=js[abs(d[js])>17*np.sqrt(400+np.mean(nearby**2,axis=1))]
    if not len(js): return
    radius=max(4,int(rate*.00035))
    window=np.hanning(radius*2+1)
    weight=np.zeros(len(x))
    for j in js:
        a,b=max(0,j-radius),min(len(x),j+radius+1)
        weight[a:b]=np.maximum(weight[a:b],window[a-j+radius:b-j+radius])
    y=np.convolve(x,window/window.sum(),'same')
    x+=weight*(y-x)


def repair(x, rate, r):
    flags = set(r['faults'].split())
    x = x.astype(float)
    if 'dc' in flags:
        x -= np.mean(x,axis=0)
    if 'rail' in flags:
        # Smooth the damaged curvature at the rails. Missing peaks cannot be recovered.
        at = np.flatnonzero(abs(x)>=32766)
        at = at[(at>0)&(at<len(x)-1)]
        x[at] = (x[at-1]+2*x[at]+x[at+1])*.25
    if 'jump' in flags:
        for channel in x.reshape(len(x),-1).T:
            for _ in range(3): soften(channel,rate)
    if int(r['flags'])&1:
        if not int(r['cycles']) and (flags & {'seam','slope','colour'} or
                    max(float(r['front_ms']),float(r['tail_ms']))>80 and r['pack']=='joy'):
            original=x
            x=join(original,rate)
            # A good spectral join can expose a regular swell. Check other
            # high-scoring zero pairs before accepting a new pulse.
            if 'pulse' not in flags:
                for rank in range(1,20):
                    # Check the PCM after headroom and rounding, including the
                    # silence threshold in very quiet sections of the scrape.
                    trial=np.rint(x*min(1.,29000/max(1,np.max(abs(x)))))
                    m=sounds.measure(trial if x.ndim==1 else trial[:,0],rate,True)
                    limit=60 if r['pack']=='joy' else 90
                    if m['correlation']<=.65 and m['pause_ms']<=limit and m['spectrum']<=.65 and m['change_db']<=12: break
                    x=join(original,rate,rank)
    else:
        if 'late' in flags:
            x = x[int((float(r['front_ms'])-5)*rate/1000):]
        if flags & {'edge','dc','late'}:
            n = min(len(x)//4,int(.002*rate))
            w = np.sin(np.linspace(0,np.pi/2,n))**2
            if x.ndim>1: w=w[:,None]
            x[:n]*=w
            x[-n:]*=w[::-1]
    return x


def write_file(path, data):
    tmp = path.with_suffix('.part')
    tmp.write_bytes(data)
    os.replace(tmp,path)


def change(r):
    return set(r['faults'].split()) & {'level','dc','late','seam','slope','edge','colour','rail','true_peak','jump'} or (
        r['pack']=='joy' and int(r['flags'])&1 and max(float(r['front_ms']),float(r['tail_ms']))>80)


def trim(r):
    # Leave 2 LU of the difference between variants. Do not change the level of a family.
    d = float(r['delta'])
    return 10**((np.clip(d,-2,2)-d)/20) if abs(d)>2 else 1.


def encode(x, rate, coding, loop):
    from sound_kit import STEP, TURN, ima
    scale = min(1.,29000/max(1,np.max(abs(x))))
    for attempt in range(6):
        q = np.rint(x*scale).astype('<i2')
        data = ima(q,STEP,TURN).tobytes() if coding else q.tobytes()
        actual = sounds.pcm(data,len(q),coding)
        m = sounds.measure(actual,rate,loop)
        if m['tp']<-.35 and not m['runs']: return data,m
        scale *= 10**((-1.5-m['tp'])/20)
    raise ValueError('insufficient peak headroom')


def bank(path, rows, dest):
    data = path.read_bytes()
    _,ng,nc = struct.unpack_from('<8sII',data)
    head = bytearray(data[:32+56*ng+32*nc])
    payload = bytearray()
    for key,i,rate,n,coding,raw,gain,level,near,reach,flags,cycles,off in sounds.groups(data):
        r = rows[path.stem,i]
        assert key==r['key'] and abs(n/rate-float(r['seconds']))<.00001
        if change(r) or abs(float(r['delta']))>3.5:
            if not set(r['faults'].split()) & {'dc','late','seam','slope','edge','colour','rail','true_peak','jump'} and not flags&1:
                gain *= trim(r)
            else:
                x = repair(sounds.pcm(raw,n,coding),rate,r)
                if path.stem=='city' and ('dc' in r['faults'] or 'true_peak' in r['faults'] or 'rail' in r['faults'] or 'jump' in r['faults']):
                    # Decoding to PCM once avoids a second lossy generation.
                    coding=0
                    x-=x.mean()
                    if not flags&1:
                        edge=min(rate//500,len(x)//4)
                        x[:edge]*=np.linspace(0,1,edge)
                        x[-edge:]*=np.linspace(1,0,edge)
                n = len(x)
                raw,m = encode(x,rate,coding,flags&1)
                gain *= trim(r)*10**((float(r['lufs'])-m['lufs'])/20)
            if path.stem!='city': gain = min(4.,gain)
        sounds.CLIP.pack_into(head,off,rate,n,coding,len(raw),len(head)+len(payload),gain,cycles)
        payload.extend(raw)
    if head!=data[:len(head)] or payload!=data[len(head):]:
        write_file(dest/path.name,head+payload)
        print(path.name,len(data),'->',len(head)+len(payload))


def street(path,rows,dest):
    data=path.read_bytes()
    new=bytearray(data[:16])
    at=16
    for pack,key,i,rate,n,coding,raw,*rest in sounds.takes(path):
        r=rows[pack,i]
        size=(n+1)//2
        end=at+80+size+(n+479)//480
        if not change(r):
            new.extend(data[at:end])
        else:
            x=repair(sounds.pcm(raw,n,coding),rate,r)*trim(r)
            raw,m=encode(x,rate,coding,key.startswith('mur_'))
            hdr=bytearray(data[at:at+80])
            struct.pack_into('<I',hdr,72,len(x))
            new.extend(hdr)
            new.extend(raw)
            if len(x)==n: new.extend(data[at+80+size:end])
            else:
                assert key.startswith('mur_')
                new.extend(bytes((len(x)+479)//480))
        at=end
    assert at==len(data)
    if new!=data: write_file(dest/path.name,new)


def fit(args):
    dest=args.overlay
    assert dest and dest.resolve() not in {p.resolve() for p in (args.data,args.own,args.own/'sounds',args.home) if p}
    dest.mkdir(parents=True,exist_ok=True)
    os.environ['NUMBA_CACHE_DIR']=str((args.out/'jit').resolve())
    sys.path.insert(0,str(args.tree/'laras_home/city'))
    sounds.native(args.tree,args.out)
    with (args.out/'clips.tsv').open(encoding='utf8') as f:
        rows={(r['pack'],int(r['index'])):r for r in csv.DictReader(f,delimiter='\t')}
    for pack in sounds.PACKS:
        if pack=='deep': continue
        (street if pack=='street' else bank)(args.data/(pack+'.snd'),rows,dest)
    for r in rows.values():
        if r['pack']!='wav' or not change(r): continue
        name=r['key']+'.wav'
        path=args.own/'sounds'/name
        if args.home and (args.home/name).is_file(): path=args.home/name
        rate,x=sounds.read_wav(path)
        y=repair(x,rate,r)*trim(r)
        if np.max(abs(y))>28500:
            excess=np.maximum(0,abs(y)-20000)
            y=np.sign(y)*(np.minimum(abs(y),20000)+excess/(1+excess/8500))
        tmp=dest/(name+'.part')
        with wave.open(str(tmp),'wb') as f:
            f.setparams((y.shape[1],2,rate,0,'NONE','NONE'))
            f.writeframes(np.rint(y).astype('<i2').tobytes())
        os.replace(tmp,dest/name)


if __name__=='__main__':
    fit(sounds.arguments())
