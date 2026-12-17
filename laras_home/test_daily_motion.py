"""Check the packed everyday poses against a completed local CAB2 build.

python -B -I laras_home/test_daily_motion.py BUILD
"""
import json
from pathlib import Path
import struct
import sys
import unittest

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import daily_motion as daily
import errand_motion as errands
import npcanim
import posebank
import trlev
import west_traffic
from objimport import AnimSet, read_pdp


BUILD = None


class DailyMotion(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if BUILD is None:
            raise unittest.SkipTest('Requires a local CAB2 build directory')
        cls.data = AnimSet(read_pdp(BUILD/'GYM.PDP'))
        cls.level = trlev.read_level(BUILD/'GYM.PHD')
        cls.raw = (BUILD/'GYM.MOT').read_bytes()
        cls.index = json.loads((BUILD/'GYM.motions.json').read_text('utf8'))
        cls.idle = posebank.idle_map()

    def frames(self, name, rig, prefix='daily.'):
        """Yield a shared skeleton in each pose after 10-bit packing."""
        entry, = (a for a in self.index[prefix+name] if a['rig'] == rig)
        sk = posebank.Skeleton(self.data, rig, self.idle[rig] if rig else 103)
        n = entry['joints']
        self.assertEqual(n, len(sk.p))
        for frame in range(entry['ticks']):
            at = entry['offset'] + frame*(20+4*n)
            sk.begin(struct.unpack_from('<3h',self.raw,at+12))
            angles = np.frombuffer(self.raw, '<u4', n, at+20)
            xyz = np.stack([(angles>>shift)&1023 for shift in (20,10,0)], axis=1)*360./1024.
            for k,rotation in enumerate(xyz):
                sk.world[k] = (sk.world[sk.parents[k]] if k else np.eye(3)) @ daily.rotation(rotation)
            yield sk

    def positions(self, name, rig, parts):
        joints = west_traffic.maps[rig]
        meshes = None
        for sk in self.frames(name, rig):
            if meshes is None:
                meshes = npcanim.meshes(self.level, sk.mov)
            yield [meshes[j][0] @ sk.world[j].T + sk.pos(j) for j in (joints[p] for p in parts)]

    def test_shared_skeletons_use_town_idles(self):
        # Inn performances only exist after the CAB2 animation pass.
        for rig,idle in ((16,7),(20,0),(27,0)):
            self.assertEqual(self.idle[rig],idle)
            posebank.Skeleton(self.data,rig,idle)

    def test_source_and_coverage(self):
        clips = json.loads(daily.SOURCE.read_text('utf8'))
        self.assertEqual(set(clips),set(daily.TAKES)|set(daily.SECOND))
        for name,entry in clips.items():
            keys = np.asarray(entry['keys'])
            self.assertTrue(np.isfinite(keys).all())
            self.assertEqual(keys.shape[1], 29 if name=='stroll' else 23)
            for i in (3,7):
                np.testing.assert_allclose(np.linalg.norm(keys[:,i:i+4],axis=1),1,atol=.00002)
        self.assertEqual({c['rig'] for c in self.index['daily.stroll']}, set(west_traffic.maps))
        self.assertTrue(all(c['loop'] for c in self.index['daily.stroll']))

    def grips(self, name, rig):
        joints = west_traffic.maps[rig]
        for sk in self.frames(name, rig):
            def hand(i):
                w = sk.pos(joints[i+2])
                bone = w-sk.pos(joints[i+1])
                return w+bone*44/np.linalg.norm(bone)
            yield hand(7), hand(10), sk.pos(joints[13])

    def test_errand_sources(self):
        sources = json.loads(errands.SOURCE.read_text('utf8'))
        self.assertEqual(set(sources), set(errands.MARKET)|set(errands.CONTACT))
        for key, record in sources.items():
            keys = np.asarray(record['keys'])
            self.assertTrue(np.isfinite(keys).all())
            self.assertEqual(keys.shape[1], 23)
            self.assertGreater(len(keys), 1)

    def test_exchange(self):
        customer = np.array(list(self.grips('buy', 20)))
        self.assertEqual(len(customer), 181)
        for rig in (7, 25):
            vendor = np.array(list(self.grips('sell', rig)))
            self.assertEqual(len(vendor), len(customer))
            np.testing.assert_allclose(vendor[42//2,1], [32,-630,276], atol=4)
            for tick, arm, spacing in ((134,1,61),(204,0,31)):
                # Rotate the customer to face the seller and measure in seller space.
                other = [0,0,638]+customer[tick//2,1-arm]*[-1,1,-1]
                gap = np.linalg.norm(vendor[tick//2,arm]-other)
                self.assertAlmostEqual(gap, spacing, delta=5)

    def test_receiver(self):
        call = np.array(list(self.grips('call',148)))
        self.assertEqual(len(call), 195)
        for tick in (32,354):
            np.testing.assert_allclose(call[tick//2,1], [90,-753,174], atol=4)
        for tick in range(76,125,8):
            self.assertLess(abs(call[tick//2,0,2]-180), 6)
        talking = call[36:156]
        ear = talking[:,1]-talking[:,2]+[0,-53,-29]
        self.assertTrue(np.all((ear[:,0]>47)&(ear[:,0]<99)))
        self.assertLess(np.max(np.linalg.norm(ear[:,1:], axis=1)), 47)

    def test_bench_support(self):
        for entry in self.index['daily.bench']:
            feet = list(self.positions('bench', entry['rig'], [3,6]))
            for pair in feet:
                for sole in pair:
                    self.assertLess(abs(sole[:,1].max()), 20)
            raw = self.raw
            roots = np.ndarray((entry['ticks'],3),'<i2',buffer=raw,offset=entry['offset']+12,
                               strides=(20+4*entry['joints'],2))
            np.testing.assert_allclose(roots[0],roots[-1],atol=3)
            np.testing.assert_allclose(roots[len(roots)//2],[0,-320,-247],atol=2)

    def test_phone_glass(self):
        hands = self.positions('door',148,[9,12])
        contact = max(hand[:,2].max() for pair in hands for hand in pair)
        glass = 19470 - 18.5*1024 - 306
        self.assertLess(abs(contact-glass), 5)

    def test_hiring(self):
        if len(self.level.rooms) < 199:
            self.skipTest('Requires the A37 extension')
        for name, peer in [('hire_callum',9), ('hire_geoffrey',32)]:
            previous = {}
            for line in range(1,5):
                clip = f'{name}.{line}'
                entries = self.index[clip]
                self.assertEqual(sorted(c['rig'] for c in entries), [0,peer])
                self.assertEqual(entries[0]['ticks'], entries[1]['ticks'])
                self.assertFalse(any(c['loop'] for c in entries))
                for rig in (0,peer):
                    points = np.array([[sk.pos(i) for i in range(len(sk.p))]
                                       for sk in self.frames(clip,rig,prefix='')])
                    np.testing.assert_array_equal(points[0],points[-1])
                    if rig in previous:
                        np.testing.assert_array_equal(previous[rig],points[0])
                    previous[rig] = points[-1]
                    feet = (12,15) if rig==32 else (3,6)
                    self.assertLess(np.ptp(points[:,feet,:],axis=0).max(),7)
                    self.assertGreater(np.ptp(points,axis=0).max(),2)
                    self.assertLess(np.linalg.norm(np.diff(points,axis=0),axis=2).max(),45)

    def test_counter_reach(self):
        for rig in (7,25):
            for clip in ('tidy','browse'):
                hands = self.positions(clip,rig,[9,12])
                # The near row is about 280 units in front of the vendor.
                self.assertTrue(any(((hand[:,2]>248)&(hand[:,1]<-535)).any()
                                    for pair in hands for hand in pair))


if __name__ == '__main__':
    if len(sys.argv)<2:
        raise SystemExit(__doc__)
    BUILD = Path(sys.argv.pop(1))
    unittest.main()
