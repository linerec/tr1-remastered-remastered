"""Offline checks for shooting scripts, dialogue timing and cast marks."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT=Path(__file__).resolve().parent
sys.path.insert(0,str(ROOT))
import cinema as c


class ReelTests(unittest.TestCase):
    def setUp(self):
        self.book=c.parse(ROOT/'opening.reel')

    def test_coverage(self):
        shots=[s for group in self.book.values() for s in group]
        # Slate 38 is the small talk cut in after the answer.
        self.assertEqual([s.slate for s in shots],[1,2,3,4,38]+list(range(5,38)))
        self.assertEqual(len([l for s in shots for l in s.lines]),109)
        self.assertTrue(all(s.body in c.BODIES for s in shots))
        for name,group in self.book.items():
            en,ko=c.compile_talk(name,group,{},{},{},[])
            self.assertEqual(en.count('say = '),ko.count('say = '))
            self.assertEqual(en.count('say = '),en.count('cue = '))
        self.assertIn('실측 도면',' '.join(l.ko for l in shots[6].lines))
        self.assertIn('애비뉴 다리',shots[10].lines[0].ko)
        self.assertEqual(shots[10].body,'ink')

    def test_proof_gate(self):
        from types import SimpleNamespace
        import json
        with tempfile.TemporaryDirectory() as tmp:
            out=Path(tmp)
            args=SimpleNamespace(out=out,plan=True,complete=True,decisions=None)
            c.bake(self.book,args)
            self.assertFalse((out/'DATA').exists())
            self.assertFalse((out/'queue.json').exists())
            self.assertEqual([r['shot'] for r in json.loads((out/'proofs.json').read_text())],[4,10,27])
            args.plan=False
            args.decisions=out/'local.json'
            c.write(args.decisions,'{"handset_v1":"approved","pen_v2":"approved"}')
            with self.assertRaisesRegex(ValueError,'pen_v3, qualopec_v2'):
                c.bake(self.book,args)

    def test_pen_fit_metadata(self):
        import struct
        hands=struct.pack('<4sII',b'GRP2',1874,2)+bytes(1874*32)
        mount=struct.pack('<6f',-50,51,6,0,-1,0)
        c.validate_grips(hands+mount)
        for bad in (hands, hands+bytes(24), hands+mount+b'!',
                    hands+struct.pack('<f',float('nan'))+mount[4:],
                    hands[:-4]+struct.pack('<f',float('inf'))+mount):
            with self.assertRaises(ValueError):
                c.validate_grips(bad)

    def test_continuity(self):
        import cinema_voice
        import json
        book=json.loads((ROOT/'opening.cast.json').read_text('utf8'))
        rows=cinema_voice.notes(self.book,book)
        self.assertTrue(all(r['objective'] and r['casting'] for r in rows))
        self.assertEqual(rows[80]['shot'],28)
        self.assertEqual(rows[80]['previous']['key'],rows[79]['key'])
        self.assertEqual(rows[79]['following']['key'],rows[80]['key'])
        self.assertEqual(rows[80]['anchor']['key'],rows[54]['key'])
        self.assertEqual(rows[80]['following']['key'],rows[82]['key'])
        self.assertIsNone(rows[54]['previous'])
        self.assertEqual(rows[54]['cue']['actor'],'larson')
        self.assertEqual(rows[95]['previous']['key'],rows[93]['key'])

    def test_blocking(self):
        for s in self.book['appointment']:
            if 16<=s.slate<=19:
                self.assertGreaterEqual(s.clearance,.49)
                self.assertGreaterEqual(c.closest_approach(s.path,s.peer)[0],s.clearance)
        path=[(0.,0.,0.,0.),(1.,4.,0.,0.)]
        peer=[(0.,1.,2.,0.),(.5,1.,-2.,0.)]
        self.assertEqual(c.closest_approach(path,peer),(0.,.25))

    def test_footfalls(self):
        import cinema_foley as cf
        import numpy as np
        # Hold, then double the speed. The same foot should land next.
        track=[(0,0,0,0),(.25,330/1024,0,0),(.75,330/1024,0,0),(1,990/1024,0,0)]
        ticks=list(cf.heel_strikes(track,4.))
        self.assertEqual(ticks,[.5,3.25,3.75])
        with tempfile.TemporaryDirectory() as tmp:
            names=[n for n in cf.SOUNDS if n.startswith('step_')]
            for k,n in enumerate(names):
                foley_take(Path(tmp)/(n+'.wav'),8000,.2,k)
            for takes in (None,tmp):
                cf.TAKES=takes
                for shot in self.book['appointment']:
                    audio=np.zeros(16000)
                    cf.inn_steps(audio,shot,2.,8000)
                    self.assertTrue(np.isfinite(audio).all() and abs(audio).max()<.45)
                    self.assertEqual(bool(audio.any()),bool(takes) and shot.slate in (14,15,16,18,19))
        cf.TAKES=None

    def test_sofa(self):
        for s in (self.book['appointment'][7],self.book['weighing_up'][0]):
            self.assertIn(s.slate,(19,32))
            for i in range(301):
                x,z,_=c.interpolate(s.path,i/300.)
                # Check the rolled arm, screen, table lip and the return bench.
                self.assertFalse(-5.35<x<-4.18 and 176.97<z<177.42,(s.slate,x,z))
                self.assertFalse(-5.63<x<-3.81 and 176.76<z<177.05,(s.slate,x,z))
                self.assertFalse(-5.31<x<-3.89 and 177.84<z<179.6,(s.slate,x,z))
        self.assertEqual(c.interpolate(self.book['appointment'][7].path,1)[:2],(-4.54,177.46))

    def test_saloon_cast(self):
        items=[[0]*8 for _ in range(249)]
        items.extend([oid,198,0,2560,0,0,-1,0] for oid in (7,148,7,27))
        c.furnish_cast(items)
        self.assertEqual(len(items),255)
        self.assertEqual(items[250][5],-32768)
        before=[row[:] for row in items]
        c.furnish_cast(items)
        self.assertEqual(items,before)
        self.assertEqual(items[252][2:5:2],[round(-5.35*1024),round(177.83*1024)])
        items[254][1]=103
        with self.assertRaises(ValueError):
            c.furnish_cast(items)

    def test_saloon_aisles(self):
        # Both sides of the screen are usable. Neither performer can clip a
        # bar post or one of the new standing tables on the cross or exit.
        for group in self.book.values():
            for s in group:
                if not 15<=s.slate<=36:
                    continue
                for track in (s.path,s.peer):
                    if not track:
                        continue
                    for i in range(151):
                        x,z,_=c.interpolate(track,i/150.)
                        for u,v,r in ((-2.02,176.23,.30),(-.82,173.36,.51),(-7.65,175.04,.51)):
                            self.assertGreater((u-x)**2+(v-z)**2,r*r,(s.slate,x,z))
                        self.assertFalse(-5.63<x<-3.81 and 176.76<z<177.05,(s.slate,x,z))

    def test_invalid(self):
        with tempfile.TemporaryDirectory() as tmp:
            path=Path(tmp)/'broken.reel'
            text=(ROOT/'opening.reel').read_text('utf8')
            for old,new in [('poise distant','idle distant'),('shot 2 ','shot 1 '),
                            ('play larson.aside','play larson.snub'),('play larson.snub','play missing'),
                            ('sync .80 3 .704','sync .80 5 .704'),('sync .80 3 .704','sync 1 3 .704'),
                            ('cam 0 world','cam .5 world'),('peer 0 -2.76 171.85 -180\n',''),
                            ('path 0 42 ','path .8 42 ')]:
                self.assertIn(old,text)
                c.write(path,text.replace(old,new,1))
                with self.assertRaises(ValueError):
                    c.parse(path)

    def test_split_take(self):
        import cinema_voice as voice
        import cinema_audio as audio
        import numpy as np
        with tempfile.TemporaryDirectory() as tmp:
            folder=Path(tmp)
            path=folder/'joint.wav'
            first=dict(key='first',actor='lara',scene='inn')
            second=dict(key='second',actor='lara',scene='inn')
            t=np.arange(44100)/44100.
            tone=.2*np.sin(200*2*np.pi*t)
            audio.save(path,np.r_[tone,np.zeros(22050),tone*.5])
            voice.split_take(path,folder,first,second,1230)
            self.assertEqual(c.seconds(folder/'first.wav')+170+c.seconds(folder/'second.wav'),2500)
            gain=(folder/'first.gain').read_text('ascii')
            self.assertTrue(float(gain)>0)
            self.assertEqual(gain,(folder/'second.gain').read_text('ascii'))
            with self.assertRaises(ValueError):
                voice.split_take(path,folder,first,second,800)

    def test_partner_library(self):
        import cinema_voice as voice
        import hashlib
        session=voice.notes(self.book,{})
        host=[r for r in session if r['actor']=='larson']
        self.assertEqual(len(host),13)
        for r in host:
            self.assertEqual(r['voice'],'larson_b')
            self.assertTrue(r['timbre'] and r['delivery'] and r['reference'])
            old='|'.join((r['actor'],r['direction'],r['text']))
            self.assertNotEqual(r['key'],hashlib.sha256(old.encode()).hexdigest()[:16])
        for group in self.book.values():
            for s in group:
                if not s.role:
                    continue
                report=[]
                en,_=c.compile_talk('review',[s],{},{},{},report)
                self.assertEqual(en.count('npc = larson'),1)
                parts=[row.split() for row in en.splitlines() if row.startswith('role = ')]
                frames=[(float(t[-2]),float(t[-1])) for t in parts]
                self.assertEqual(len(frames),len(s.lines))
                self.assertEqual(frames[0][0],0)
                self.assertEqual(frames[-1][1],1)
                self.assertTrue(all(a[1]==b[0] for a,b in zip(frames,frames[1:])))
                for row in (x.split() for x in en.splitlines() if x.startswith('reaction =')):
                    self.assertLess(int(row[3]),s.lines[int(row[2])-1].duration)

    def test_shot_book(self):
        import cinema_library as library
        import json
        with tempfile.TemporaryDirectory() as tmp:
            folder=Path(tmp)
            report=c.render(self.book,ROOT/'quests',folder,{},{},{})
            args=(folder,ROOT/'opening.reel',{},c.LIBRARY,self.book,report,[],[])
            path=library.snapshot(*args)
            self.assertEqual(path,library.snapshot(*args))
            data=json.loads(path.read_text('utf8'))
            self.assertEqual(len(data['shots']),38)
            script=folder/'borrow.reel'
            for shot in data['shots']:
                c.write(script,'talk review\n'+library.borrow(data,shot['shot']))
                self.assertEqual(c.parse(script)['review'][0].performance,shot['performance'])
            replies=['Hello.|안녕하세요.','Quite.|그렇군요.']
            c.write(script,'talk review\n'+library.borrow(data,36,replies))
            s=c.parse(script)['review'][0]
            self.assertEqual(s.lines[0].ko,'안녕하세요.')
            self.assertEqual(s.role['clip'],'aside')
            self.assertIn('proof qualopec_v2',library.borrow(data,27))
            with self.assertRaises(ValueError):
                library.borrow(data,36,replies[:1])

    def test_reaction_sync(self):
        shots={s.slate:s for s in self.book['hill_call']}
        self.assertTrue(all(s.glass=='video' for s in shots.values()))
        shot=shots[27]
        self.assertEqual((shots[26].body,shot.body,shots[28].body),('chin','unfold','listen'))
        self.assertEqual(shots[26].beats[-1][1],shot.face)
        self.assertEqual(shot.beats[-1][1],shots[28].face)
        self.assertEqual(shot.lenses[-1][4],shots[28].lenses[0][3])
        for delay in (0,2300):
            times=[4170+delay,3520,4320,1400]
            durations={(l.key,0):ms for l,ms in zip(shot.lines,times)}
            en,_=c.compile_talk('hill_call',[shot],{},durations,{},[])
            name=shot.time(.8,sum(times))
            self.assertEqual(name,10731+delay)
            self.assertIn('beat = 3 3148 drift',en)
            self.assertIn('beat = 3 3523 register',en)
            self.assertIn('beat = 4 1226 inquiry',en)
            # The name must fall inside the eye close-up, even with a longer lead-in.
            cuts=[r.split() for r in en.splitlines() if r.startswith('cut = 3 ') and r.endswith('lens 2.53')]
            self.assertEqual(len(cuts),1)
            lo,duration=map(int,cuts[0][3:5])
            self.assertLess(lo,name-sum(times[:2]))
            self.assertGreater(lo+duration,name-sum(times[:2])+600)

    def test_paper_sound(self):
        import cinema_foley as cf
        self.assertFalse(cf.foley(23,7.63,24000).any())
        with tempfile.TemporaryDirectory() as tmp:
            for k,n in enumerate(('paper_lift','paper_flick','paper_land')):
                foley_take(Path(tmp)/(n+'.wav'),24000,.3,k)
            cf.TAKES=tmp
            wave=cf.foley(23,7.63,24000)
            cf.TAKES=None
        self.assertLessEqual(max(abs(wave)),.45+1e-8)
        for a,b in [(1.08,1.3),(5.6,5.85),(6.84,7.1)]:
            self.assertGreater(max(abs(wave[round(a*24000):round(b*24000)])),.02)
        for a,b in [(2.55,5.2),(7.25,7.6)]:
            self.assertEqual(max(abs(wave[round(a*24000):round(b*24000)])),0.)

    def test_clock(self):
        shot=self.book['natla_call'][3]
        line=shot.lines[0]
        report=[]
        en,_=c.compile_talk('natla_call',[shot],{(line.key,shot.lead):'voice'},
                            {},{'voice':8000},report)
        self.assertIn('cue = 4 8170 900 phone rain -',en)
        self.assertEqual(report[0]['lines'][1]['start'],8170)
        self.assertEqual(report[0]['ms'],sum(l.duration for l in shot.lines))
        self.assertIn('cut = 2 0 ',en)

    def test_fallback(self):
        with tempfile.TemporaryDirectory() as tmp:
            c.render(self.book,ROOT/'quests',Path(tmp),{},{},{})
            for name in ('home.quest','home.ko.quest'):
                b=(Path(tmp)/name).read_bytes()
                self.assertNotIn(b'\r',b)
                self.assertNotIn(b'film_',b)
                self.assertEqual(b.count(b'; begin reel '),4)


def foley_take(path,rate,seconds,seed):
    import numpy as np, wave
    n=round(seconds*rate)
    x=np.random.default_rng(seed).standard_normal(n)*np.exp(-np.arange(n)/(.05*rate))
    with wave.open(str(path),'wb') as w:
        w.setparams((1,2,rate,0,'NONE',''))
        w.writeframes(np.rint(x/abs(x).max()*20000).astype('<i2').tobytes())


if __name__=='__main__':
    unittest.main()
