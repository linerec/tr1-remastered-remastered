"""Run after assembly. No game, device or network. Always test the detectors first."""
import sys
import time
import numpy as np
import sounds
import events
import walk


def challenge(args):
    sounds.native(args.tree,args.out)
    rate=24000
    t=np.arange(2*rate)/rate
    def tone(hz): return np.rint(3276.8*np.sin(2*np.pi*hz*t))
    def row(x,loop=False):
        return sounds.record('joy','step',0,rate,np.asarray(x,dtype=np.int16),flags=int(loop))
    reference=row(tone(1000))
    assert abs(reference['lufs']+23)<.15, reference
    def detect(r,*expected):
        sounds.compare([r])
        found=set(r['faults'].split())
        assert set(expected)<=found, (found,expected)
    x=tone(1000)
    x[:1200]=0
    x[5000:5008]=32767
    x[-1]=1500
    detect(row(x),'late','rail','edge')
    detect(row(tone(50)+500),'hum','dc')
    detect(row(tone(60)),'hum')
    x=np.zeros_like(t)
    detect(row(x),'silent')
    x[6000]=24000
    detect(row(x),'jump')
    x=np.tile([27000,27000,-27000,-27000],rate//2)
    r=row(x)
    assert r['peak']<0
    detect(r,'true_peak')
    x=tone(120)
    x[:1800]=x[-1800:]=0
    detect(row(x,True),'pause')
    x=tone(120)
    x[rate:]=tone(9000)[rate:]
    x[0]=25000
    detect(row(x,True),'seam','slope','colour')
    detect(row(tone(400)*(.5+.49*np.cos(2*np.pi*4*t)),True),'pulse')
    rows=[row(tone(8000)),row(tone(8000)),row(tone(700)*.2)]
    sounds.compare(rows)
    assert {'level','narrow'}<=set(rows[-1]['faults'].split())
    order=dict(tick='1',clip='42',flags='0',key='100')
    assert len(list(walk.collisions([order,dict(order,key='101')])))==1
    assert not list(walk.collisions([order,dict(order,tick='2')]))
    powers=np.ones(80)*1.e6
    powers[20:23]=0
    assert {'hole','jump','clipping'}<=set(walk.screen(powers,32767,[])['faults'].split())
    assert 'silent' in walk.screen(powers*0,0,[])['faults']
    assert 'wall' in walk.screen(np.ones(80)*1.e8,11000,[])['faults']
    assert not walk.screen(np.ones(80)*1.e6,1200,[])['faults']
    print('Planted faults detected. Reference 1 kHz',round(reference['lufs'],3),'LUFS',flush=True)


def main():
    start=time.monotonic()
    if not __debug__: raise RuntimeError('validation requires assertions')
    args=sounds.arguments()
    args.playback=True
    challenge(args)
    bad=sounds.scan(args)
    bad |= walk.check(args)
    bad |= events.Book(args).run()
    elapsed=time.monotonic()-start
    bad |= elapsed>=120
    print('FAIL' if bad else 'PASS',round(elapsed,2),'s')
    return int(bad)


if __name__=='__main__':
    try:
        result=main()
    except Exception:
        print('FAIL incomplete audit',file=sys.stderr)
        raise
    sys.exit(result)
