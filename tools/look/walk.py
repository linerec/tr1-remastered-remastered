"""Render the ten routes with the production mixer. Private PCM never leaves the process."""
import csv
import os
import subprocess
import sys
import numpy as np
import sounds

STOPS = 'market High_Street beach pier station park platform museum Home harbour'.split()


def screen(powers, peak, events):
    db = 10*np.log10(np.maximum(1e-12,powers/(32768**2)))
    steps = np.flatnonzero(np.abs(np.diff(db))>12)+1
    # A one-shot may arrive late. Never excuse an entire clip for one start.
    unexplained = [int(i) for i in steps if not any(-.051 <= i*.05-t <= .25 for t in events)]
    zero = np.flatnonzero((db[:-1]<-75)&(db[1:]<-75))
    faults=[]
    if peak>=32767: faults.append('clipping')
    if len(zero): faults.append('hole')
    if unexplained: faults.append('jump')
    if np.max(db)<-62: faults.append('silent')
    if np.percentile(db,10)>-22: faults.append('wall')
    return dict(rms=sounds.db(powers.mean()/32768**2),lowest=db.min(),p10=np.percentile(db,10),
                peak=sounds.db((peak/32768)**2),holes=len(zero),jumps=len(steps),
                unexplained=len(unexplained),times_s=' '.join(f'{i*.05:.2f}' for i in unexplained),
                faults=' '.join(faults))


def collisions(rows):
    # First admission only. Loops can share a recording at different offsets.
    admitted={}
    for r in rows:
        if int(r['flags'])&1: continue
        k=(r['tick'],r['clip'],int(r['flags'])&4)
        if k in admitted: yield admitted[k],r
        admitted[k]=r


def check(args,render=True):
    sounds.native(args.tree,args.out)
    if render:
        exe = args.tree/'build/tests/sound_walk/sound_walk.exe'
        inputs = ['test/sound_walk.cpp','src/city_sound.cpp','src/city_mix.cpp','src/city_mix.h',
                  'src/city_deep_mix.h','src/sound_mix.cpp','src/feelsound.cpp','src/city_hum.cpp']
        if not exe.exists() or any((args.tree/p).stat().st_mtime > exe.stat().st_mtime for p in inputs):
            python = os.environ.get('TEST_PYTHON',sys.executable)
            subprocess.run([python,'-B','-X','utf8','tools/tests.py','sound_walk'],cwd=args.tree,check=True,timeout=60)
        paths=[args.data.resolve(),(args.own/'sounds').resolve(),args.overlay.resolve() if args.overlay else '',args.home.resolve() if args.home else '']
        (args.out/'paths.txt').write_text(''.join(str(p)+'\n' for p in paths),encoding='utf8')
        with (args.out/'mix.log').open('w') as f:
            subprocess.run([str(exe.resolve()),str(args.out.resolve())],cwd=args.tree,check=True,timeout=55,stdout=f)
    with (args.out/'clips.tsv').open() as f:
        quiet=min(float(r['playback']) for r in csv.DictReader(f,delimiter='\t') if r['pack']=='voices')
    lay='museum_lay_a.wav'
    path=args.overlay/lay if args.overlay and (args.overlay/lay).exists() else args.own/'sounds'/lay
    rate,data=sounds.read_wav(path)
    # museum.cpp: the door follows the placement. Locate its attack in the
    # source, independently of any jumps in the mix. One frame of bin rounding.
    diff=np.max(abs(np.diff(data.astype(int),axis=0)),axis=1)
    door=rate*2//5+int(diff[rate*2//5:].argmax())
    assert diff[door]>1000 and 1.3<door/rate<1.5, 'check the new door timing'
    print('Museum door at',7+door/rate)
    rows=[]
    pairs=[]
    for stop in STOPS+['private']:
        for when in ('day','night'):
            name=f'{stop}_{when}' if stop!='private' else f'platform_{when}_private'
            with (args.out/(name+'.tsv')).open() as f:
                orders=list(csv.DictReader(f,delimiter='\t'))
                events=[int(r['tick'])/30 for r in orders if not int(r['flags'])&1]
                overlaps=list(collisions(orders))
                for first,again in overlaps:
                    pairs.append([name,again['tick'],again['clip'],first['key'],again['key']])
            if stop=='museum': events.append(7+door/rate)
            if stop=='private':
                power,peaks=np.loadtxt(args.out/(name+'.meter')).T
                r=screen(power,peaks.max(),events)
                r.update(lufs='',true_peak='',talk_lufs='',clearance='')
            else:
                rate,x=sounds.read_wav(args.out/(name+'.wav'))
                assert len(x)==rate*12 and x.shape[1]==2
                power=(x.astype(float).reshape(-1,4410)**2).mean(axis=1)
                r=screen(power,abs(x.astype(int)).max(),events)
                m=sounds.record('walk',name,0,rate,x)
                under=sounds.record('walk',name,0,rate,x[rate*11//2:rate*17//2])['lufs']
                # Quiet edge of the measured dialogue range at two metres, centred in both ears.
                margin=quiet+sounds.db(2)-under
                r.update(lufs=m['lufs'],true_peak=m['tp'],talk_lufs=under,clearance=margin)
                if margin<6: r['faults']+=' speech'
                if m['tp']>=0: r['faults']+=' true_peak'
            if overlaps: r['faults']+=' double'
            rows.append(dict(scene=name,**r))
    with (args.out/'doubles.tsv').open('w',newline='') as f:
        writer=csv.writer(f,delimiter='\t')
        writer.writerow(['scene','tick','clip','key1','key2'])
        writer.writerows(pairs)
    sounds.table(args.out/'walk.tsv',rows)
    bad=[r['scene']+' '+r['faults'] for r in rows if r['faults']]
    print('Walk failures',len(bad),*bad)
    return bool(bad)


if __name__=='__main__':
    bad=check(sounds.arguments())
    print('FAIL' if bad else 'PASS')
    raise SystemExit(bad)
