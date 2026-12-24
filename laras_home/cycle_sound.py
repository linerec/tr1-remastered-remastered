"""Westborough roadster sound cues. Optional supplied voice must be original PCM16."""
from pathlib import Path
import argparse
import math
import wave
import numpy as np


def build(folder, voice=None):
    folder.mkdir(exist_ok=True,parents=True)
    defs = ['[level]', 'level = 0']
    rate = 44100

    def add(name, samples, volume):
        file = 'cycle_'+name+'.wav'
        with wave.open(str(folder/file),'wb') as f:
            f.setparams((1,2,rate,0,'NONE',''))
            y = samples/(np.max(np.abs(samples))+.00001)
            f.writeframes(np.rint(y*27800).astype('<i2').tobytes())
        defs.extend(['',f'[sound cycle_{name}]', f'volume = {volume}', 'bus = sfx', 'file = '+file])

    t=np.arange(rate*2)/rate
    bell=0
    for delay, strength in [(0,1),(.163,.62)]:
        u=np.maximum(0,t-delay)
        for hz,gain,decay in [(1787,1,.33),(1802,.74,.29),(3529,.41,.16),(4653,.21,.12)]:
            bell+=strength*gain*np.sin(math.tau*hz*u)*np.exp(-u/decay)*np.minimum(1,u*1000)
    add('bell',bell,39)
    t=t[:rate//3]
    rng=np.random.default_rng(4242)
    n=rng.standard_normal(len(t))
    soft=np.convolve(n,np.hanning(53)/8,'same')
    add('lift',(soft+n*.06)*np.exp(-((t-.087)/.048)**2)+.13*np.sin(math.tau*503*t)*np.exp(-t/.017),38)
    thump=np.sin(math.tau*(66*t+1.7*(1-np.exp(-t*52))))*np.exp(-t/.047)
    thump+=(n*.13+soft)*np.exp(-t/.022)
    add('land',thump+.72*np.roll(thump,1705),68)
    if voice:
        with wave.open(str(voice),'rb') as f:
            assert f.getsampwidth()==2 and f.getframerate()==rate
            y=np.frombuffer(f.readframes(f.getnframes()),'<i2').reshape(-1,f.getnchannels()).mean(axis=1)
        add('again',y,60)
    (folder/'cycle.sound').write_text('\n'.join(defs)+'\n',encoding='utf8',newline='')


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('out',type=Path)
    parser.add_argument('--voice',type=Path)
    opts=parser.parse_args()
    build(opts.out,opts.voice)
