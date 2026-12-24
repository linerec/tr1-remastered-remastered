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
        self.assertEqual([s.slate for s in shots],[1,2,3,4,38]+list(range(5,12))+[40,41,43,44,47,45,46,48]+list(range(12,38)))
        self.assertEqual(len([l for s in shots for l in s.lines if l.who]),109)
        self.assertTrue(all(s.body in c.BODIES for s in shots))
        for name,group in self.book.items():
            en,ko=c.compile_talk(name,group,{},{},{},[])
            self.assertEqual(en.count('say = '),ko.count('say = '))
            self.assertEqual(en.count('say = '),en.count('cue = '))
        self.assertIn('실측 도면',' '.join(l.ko for l in shots[6].lines))
        self.assertIn('능선만 넘으면 킹스미어',shots[10].lines[0].ko)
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
        self.assertEqual(rows[81]['shot'],28)
        self.assertEqual(rows[81]['previous']['key'],rows[80]['key'])
        self.assertEqual(rows[80]['following']['key'],rows[81]['key'])
        self.assertEqual(rows[81]['anchor']['key'],rows[55]['key'])
        self.assertEqual(rows[81]['following']['key'],rows[83]['key'])
        self.assertIsNone(rows[55]['previous'])
        self.assertEqual(rows[55]['cue']['actor'],'larson')
        self.assertEqual(rows[96]['previous']['key'],rows[94]['key'])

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
        # Her own walk: walking all through a shot her heels come down evenly; out of a stand into one the last two close up.
        on=list(cf.her_steps([(0,0,0,0),(1,6.32*434/1024,0,0)],5.4))
        gaps=np.diff(on)
        self.assertEqual(len(on),9)
        self.assertTrue((abs(gaps-.6)<.03).all())
        rest=list(cf.her_steps([(0,0,0,0),(.2,0,0,0),(.8,0,5*434/1024,0),(1,0,5*434/1024,0)],9.2))
        self.assertTrue(rest[0]>1.84 and rest[-1]<7.36 and (np.diff(rest)>.3).all())
        self.assertEqual(list(cf.her_steps([(0,0,0,0),(.02,3,0,0),(1,3,0,0)],5.)),[])     # put somewhere else
        with tempfile.TemporaryDirectory() as tmp:
            names=[n for n in cf.SOUNDS if n.startswith('step_')]
            for k,n in enumerate(names):
                foley_take(Path(tmp)/(n+'.wav'),8000,.2,k)
            for takes in (None,tmp):
                cf.TAKES=takes
                for shot in self.book['appointment']:
                    seconds=shot.length/1000
                    audio=np.zeros(round(seconds*8000))
                    cf.inn_steps(audio,shot,seconds,8000)
                    self.assertTrue(np.isfinite(audio).all() and abs(audio).max()<.45)
                    self.assertEqual(bool(audio.any()),bool(takes) and shot.slate in (14,16,18,19))
                for shot in self.book['leave_house']+self.book['leave_dressed']:
                    seconds=shot.length/1000
                    audio=np.zeros(round(seconds*8000))
                    cf.inn_steps(audio,shot,seconds,8000)
                    self.assertEqual(bool(audio.any()),bool(takes))
        cf.TAKES=None

    def test_cafe(self):
        """Every slate of the three scenes against the plan of the house they play in (stages.json)."""
        import stage_plan
        import stages
        kettle=stages.load()['kettle']
        room=stage_plan.Set(kettle)
        stage_plan.survey.lara,stage_plan.survey.peer=(0.,0.,180.),None
        seen=[]
        for group in self.book.values():
            for s in group:
                if s.stage!='kettle':
                    self.assertFalse(12<=s.slate<=37,s.slate)
                    continue
                seen.append(s.slate)
                # In an extreme close-up the lens stands inside the reach of her head, as it always did.
                wrong=[f for f in stage_plan.faults(s,room,stage_plan.survey(s,room)) if 'the eye is in lara' not in f]
                self.assertEqual(wrong,[],s.slate)
        self.assertEqual(seen,list(range(12,38)))
        # She sits where the props and the captured clips expect her, and he has his place beside the table.
        seat=kettle.mark((0.,-6.5,-3.25,180.))
        sits=self.book['appointment'][7].path[-1]
        for a,b in zip(seat[1:],sits[1:]):
            self.assertAlmostEqual(a,b,3)

    def test_stage_units(self):
        import stages
        kettle=stages.load()['kettle']
        u,v=kettle.blocks(2.05,4.72)
        self.assertAlmostEqual(u*1024,20356,0)
        self.assertAlmostEqual(v*1024,573864,0)
        x,z=kettle.room(u,v)
        self.assertAlmostEqual(x,2.05,6)
        self.assertAlmostEqual(z,4.72,6)
        self.assertAlmostEqual(kettle.yaw(180.)%360,310.54,1)
        quest=(ROOT/'quests'/'home.quest').read_text('utf8')
        row=quest[quest.index('[stage kettle]'):].split('\n\n')[0]
        have={k.strip():[float(n) for n in v.split()] for k,_,v in (r.partition('=') for r in row.splitlines()[1:])}
        x,z=kettle.units(-6.5,-3.25)
        self.assertLess(abs(have['seat'][0]-x)+abs(have['seat'][1]-z),1.)
        self.assertLess(abs(have['seat'][2]-kettle.yaw(180.)%360),.1)
        self.assertEqual(have['floor'][0],kettle.floor)

    def test_invalid(self):
        with tempfile.TemporaryDirectory() as tmp:
            path=Path(tmp)/'broken.reel'
            text=(ROOT/'opening.reel').read_text('utf8')
            for old,new in [('poise distant','idle distant'),('shot 2 ','shot 1 '),
                            ('play larson.aside','play larson.snub'),('play larson.snub','play missing'),
                            ('sync .80 3 .704','sync .80 5 .704'),('sync .80 3 .704','sync 1 3 .704'),
                            ('cam 0 world','cam .5 world'),('peer 0 -.18 -3.27 80\n',''),('stage kettle','stage saloon'),
                            ('path 0 42.44 ','path .8 42.44 ')]:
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
            self.assertEqual(len(data['shots']),46)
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

    def test_own_pace(self):
        # A new recording makes a shot longer or shorter; her pace stays, and the marks before and after it hold.
        pace=c.PACE/1024
        def went(path,ms):
            # seconds and blocks of the one walk in it
            w=[(a,b) for a,b in zip(path,path[1:]) if 1024*((b[1]-a[1])**2+(b[2]-a[2])**2)**.5>180*(b[0]-a[0])*ms/1000]
            return (w[-1][1][0]-w[0][0][0])*ms/1000,sum(((b[1]-a[1])**2+(b[2]-a[2])**2)**.5 for a,b in w)
        for group in self.book.values():
            for s in group:
                if s.slate<5 or s.slate==32 or len(s.path)<2:
                    continue
                for part in (.7,.85,1.,1.2,1.5):
                    ms=round(s.length*part)
                    try:
                        first=c.PUSH if s.push else c.START
                        path=c.own_pace(s.path,ms,s.slate,first)
                    except ValueError as e:
                        self.assertIn('too short',str(e))
                        self.assertLess(part,.95)
                        continue
                    self.assertEqual(path[-1][0],1)
                    seconds=0
                    try:
                        seconds,blocks=went(path,ms)
                    except IndexError:
                        continue                # she stands
                    rise=path[0][1:3]==path[1][1:3]
                    rest=path[-1][1:3]==path[-2][1:3]
                    self.assertAlmostEqual(c.walk_seconds(blocks*1024,rise,rest,first),seconds,delta=.09)
        self.assertEqual(c.own_pace([(0,1,1,0),(1,1,1,90)],4000),[(0,1,1,0),(1,1,1,90)])
        with self.assertRaisesRegex(ValueError,'too short'):
            c.own_pace([(0,0,0,0),(.2,0,0,0),(.8,0,5,0),(1,0,5,0)],4000,7)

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
        for a,b in [(1.08,1.3),(5.6,5.85),(6.06,6.3)]:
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
                self.assertEqual(b.count(b'; begin reel '),6)


def foley_take(path,rate,seconds,seed):
    import numpy as np, wave
    n=round(seconds*rate)
    x=np.random.default_rng(seed).standard_normal(n)*np.exp(-np.arange(n)/(.05*rate))
    with wave.open(str(path),'wb') as w:
        w.setparams((1,2,rate,0,'NONE',''))
        w.writeframes(np.rint(x/abs(x).max()*20000).astype('<i2').tobytes())


if __name__=='__main__':
    unittest.main()
