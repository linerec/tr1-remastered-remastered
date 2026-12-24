"""Notes and chords by their names, a written tune read into beats, and how a chord lies best under a hand."""
import itertools
import re
STEP={'C':0,'D':2,'E':4,'F':5,'G':7,'A':9,'B':11}
KIND={'':(0,4,7),'m':(0,3,7),'7':(0,4,7,10),'m7':(0,3,7,10),'maj7':(0,4,7,11),'m6':(0,3,7,9),'7sus':(0,5,7,10,2),'dim':(0,3,6,9),'m7b5':(0,3,6,10),'m9':(0,3,7,10,2)}
def midi(s):
    m=re.fullmatch(r'([A-G])([#b]?)(-?\d)',s); return 12*(int(m[3])+1)+STEP[m[1]]+{'#':1,'b':-1,'':0}[m[2]]
def name(p): return ('C','C#','D','Eb','E','F','F#','G','G#','A','Bb','B')[p%12]+str(p//12-1)
def split(c): m=re.fullmatch(r'([A-G])([#b]?)(.*)',c); return (STEP[m[1]]+{'#':1,'b':-1,'':0}[m[2]])%12,KIND[m[3]]
def pitches(c): r,k=split(c); return [(r+x)%12 for x in k]
def song(t):
    """(melody [beat, beats, midi or 0], chords [beat, name, beats, part, bar of the part]) of the whole form"""
    mel,ch,b=[],[],0
    for part in t['form'].split():
        for i,l in enumerate(x for x in t['parts'][part].splitlines() if x.strip()):
            c,m=[x.strip() for x in l.split('|',1)]; cs=c.split('/'); at=b
            for j,x in enumerate(cs): ch.append((b+j*t['per']/len(cs),x,t['per']/len(cs),part,i))
            for w in m.split():
                n,d=w.split(':'); d=float(d)
                if n=='=': a=mel[-1]; mel[-1]=(a[0],a[1]+d,a[2])
                elif n!='r': mel.append((at,d,midi(n)))
                at+=d
            assert abs(at-b-t['per'])<1e-6,(t['name'],part,l,at-b); b+=t['per']
    return mel,ch
def voicing(c,last=None,lo=52,hi=70,n=4):
    """Of all ways to lay the chord within reach, the one nearest to the last."""
    p=pitches(c); best=None
    opts=[[x for x in range(lo,hi+1) if x%12==q] for q in p[:5]]
    if len(p)>4: opts=opts[1:]              # the bass has the root
    for v in itertools.product(*opts):
        v=sorted(set(v)); 
        if len(v)<min(3,len(p)) or min(b-a for a,b in zip(v,v[1:]))<2 and len(v)>3 and v[1]-v[0]<2: continue
        mid=sum(v)/len(v); s=(sum(min(abs(x-y) for y in last) for x in v)*1.0 if last else 0)+abs(mid-(lo+hi)/2)*.6+(v[-1]-v[0]>16)*9
        if best is None or s<best[0]: best=(s,v)
    return best[1]
