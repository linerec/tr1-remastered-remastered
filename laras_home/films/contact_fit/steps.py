from pathlib import Path
import numpy as np, json,hashlib,wave
from probe import d
import os
root=d/'trial'
a=np.load(d/'trial.npz')
m=json.loads((Path(os.environ['TRR_STEP_MANIFEST'])).read_text(encoding='utf8'))
assert m['rate']==44100
clips=next(q for q in m['groups'] if q['group']=='step_carpet')['takes']
bank=(root/'trr_city/footsteps.snd').read_bytes()
def read(i):
    r=clips[i%len(clips)];v=bank[r['offset']:r['offset']+r['bytes']]
    assert hashlib.sha256(v).hexdigest()==r['pcm_sha256']
    return np.frombuffer(v,'<i2').astype(float),r['onset_ms']/1000
times=[(3.65,.24),(3.94,.30)]+[(k/30,g) for k,g in zip(sorted(x[0] for x in a['contact'] if x[0]>170),[.50,.52,.49,.56,.50,.60,.58,.63,.49,.34])]
out=np.zeros((44100*14,2))
for i,(t,vol) in enumerate(times):
    x,off=read(i)
    f=round(44100*(t-off))
    bal=.09*(-1 if i%2 else 1)
    out[f:f+len(x)]+=x[:,None]*np.array([1.-bal,1.+bal])*vol
assert abs(out).max()<31000
with wave.open(str(root/'trr_films/sounds/study_path.wav'),'wb') as w:
    w.setnchannels(2);w.setframerate(44100);w.setsampwidth(2);w.writeframes(np.rint(out).astype('<i2').tobytes())
p=root/'trr_films/telephone.film'
s=p.read_text(encoding='utf8')
if 'sound study_path' not in s:
    s=s.replace('  sound cloth_heavy 4380 .36','  sound cloth_heavy 4380 .36\n  sound study_path 0 .38')
    p.write_text(s,encoding='utf8',newline='')
print('CC0 carpet contact',len(times),times)
