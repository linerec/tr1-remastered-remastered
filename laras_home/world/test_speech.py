"""Run with python -B -I laras_home/world/test_speech.py."""
import json
import os
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch
from types import SimpleNamespace

sys.path.insert(0, str(Path(__file__).resolve().parent))
import speech


class Speech(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.file = Path(folder.name) / 'TRR' / 'Westborough-speech.json'
        self.file.parent.mkdir()
        self.addCleanup(speech.load_overrides, self.file.with_suffix('.missing'))

    def put(self, settings):
        self.file.write_bytes(json.dumps(settings, ensure_ascii=False).encode('utf8'))
        return speech.load_overrides(self.file)

    def test_cast(self):
        self.assertEqual(set(speech._BASE['residents']), set(speech._CAST))
        self.assertEqual(set(speech._BASE['styles']), speech._STYLES)
        for lang in ('ko', 'en'):
            for person in speech._CAST:
                info = speech.profile(person, lang)
                self.assertTrue({'accent', 'habit', 'cadence', 'register'} <= info.keys())
                self.assertLess(sum(map(len, info.values())), 512)
        self.assertIn('Yorkshire', speech.profile('wb_pedestrian_049', 'en')['accent'])
        self.assertEqual(speech.profile('winston', 'ko')['address'], '아가씨')
        self.assertEqual(speech.profile('winston', 'en')['address'], 'Madam')
        self.assertNotEqual(speech.profile('monk', 'ko'), speech.profile('brother', 'ko'))

    def test_layers(self):
        self.assertIsNone(self.put({
            'defaults': {'accent':'Regional English', 'ko':{'register':'해요체'}},
            'styles': {'Quiet': {'ko':{'register':'합니다체'}}},
            'residents': {'winston': {'ko':{'habit':None, 'register':'@style'}},
                          'monk': {'accent':'@default', 'ko':{'register':'@default'}}}}))
        self.assertEqual(speech.profile('winston', 'ko')['register'], '합니다체')
        self.assertNotIn('habit', speech.profile('winston', 'ko'))
        self.assertIn('habit', speech.profile('winston', 'en'))
        self.assertEqual(speech.profile('monk', 'ko')['register'], '해요체')
        self.assertEqual(speech.profile('monk', 'en')['accent'], 'Regional English')
        self.assertNotEqual(speech.profile('winston', 'en')['accent'], 'Regional English')

    def test_local(self):
        before = speech.profile('monk', 'ko')
        before.pop('habit')
        self.assertIn('habit', speech.profile('monk', 'ko'))
        self.put({'residents': {'monk': {'ko':{'habit':'짧은 대답'}}}})
        with patch.dict(os.environ, LOCALAPPDATA=str(self.file.parent.parent)):
            self.assertIsNone(speech.load_overrides())
            self.assertEqual(speech.profile('monk', 'ko')['habit'], '짧은 대답')
            self.assertNotEqual(speech.profile('brother', 'ko')['habit'], '짧은 대답')
            self.file.unlink()
            self.assertIsNone(speech.load_overrides())
            self.assertNotEqual(speech.profile('monk', 'ko')['habit'], '짧은 대답')

    def test_canonical_names_and_direction(self):
        names = {k: v['name'] for k, v in speech._CAST.items()}
        displayed = set()
        for key, name in names.items():
            self.assertEqual(speech.display_name(key, 'en'), name)
            ko = speech.display_name(key, 'ko')
            self.assertRegex(ko, '[가-힣]')
            displayed.add(ko)
        self.assertEqual(len(displayed), len(names))
        self.assertEqual(speech.references('monk', 'ko', ('brother',)), {'Luke Bellamy':'루크'})
        self.assertEqual(speech.references('brother', 'ko', ['monk']), {'Thomas Alderton':'토머스 형제님'})
        self.assertEqual(speech.references('winston', 'ko', ['lara']), {'Lara':'아가씨'})
        self.assertEqual(speech.references('winston', 'en', ['lara']), {'Lara':'Madam'})
        self.assertEqual(speech.references('monk', 'ko', ['clerk']), {'Philip Bennett':'필립 베넷'})
        self.assertEqual(speech.references('monk', 'ko', []), {})
        self.assertEqual(speech.references('unknown', 'ko', ['monk']), {})
        self.assertEqual(speech.references('monk', 'ko', ['unknown']), {})
        self.assertIn('토마스', speech.aliases('monk', 'ko'))

    def test_no_extra_identity_in_prompt(self):
        before = speech.profile('monk', 'ko')
        self.assertIsNone(self.put({'residents': {'monk': {'ko': {
            'name':'토머스 수도사', 'aliases':['톰'],
            'calls':{'brother':'막내', 'clerk':'옛 짝꿍', 'mayor':'시장 양반'}}}}}))
        self.assertEqual(speech.profile('monk', 'ko'), before)
        known = (k for k in ('brother', 'unrecognised', 'brother'))
        self.assertEqual(speech.references('monk', 'ko', known), {'Luke Bellamy':'막내'})
        self.assertEqual(speech.references('monk', 'en', ['brother']), {'Luke Bellamy':'Luke'})
        self.assertEqual(speech.references('brother', 'ko', ['monk']), {'Thomas Alderton':'토머스 형제님'})
        self.assertEqual(speech.references('clerk', 'ko', ['monk']), {'Thomas Alderton':'토머스 수도사'})
        self.assertEqual(speech.aliases('monk', 'ko'), ('톰',))

    def test_edit_identity(self):
        before = speech.profile('monk', 'ko')
        people = [SimpleNamespace(id='monk', item=35), SimpleNamespace(id='brother', item=36)]
        with patch.dict(os.environ, LOCALAPPDATA=str(self.file.parent.parent)):
            def send(line):
                return speech.command('/말투 '+line, iter(people), 'ko')

            self.assertIn('토머스 씨', send('monk 이름 토머스 씨'))
            self.assertIn('톰', send('@35 별칭 톰, 토머스'))
            self.assertIn('루크 씨', send('@35 상대호칭 @36 루크 씨'))
            self.assertIn('루크 씨', send('monk 상대호칭 brother'))
            self.assertIn('토머스 형제님', send('brother 상대호칭 monk'))
            self.assertIn('아가씨', send('winston 상대호칭 lara'))
            self.assertIn('크로프트 양', send('winston 상대호칭 lara 크로프트 양'))
            self.assertEqual(speech.profile('winston', 'ko')['address'], '크로프트 양')
            self.assertEqual(speech._CAST['monk']['name'], 'Thomas Alderton')
            self.assertEqual(speech.profile('monk', 'ko'), before)
            speech.load_overrides(self.file.with_suffix('.missing'))
            self.assertNotEqual(speech.display_name('monk', 'ko'), '토머스 씨')
            self.assertIsNone(speech.load_overrides())
            self.assertEqual(speech.display_name('monk', 'ko'), '토머스 씨')
            self.assertEqual(speech.aliases('monk', 'ko'), ('톰', '토머스'))
            self.assertIn('루크 씨', send('monk 상대호칭 brother'))
            self.assertIn('루크 벨러미', send('monk 상대호칭 brother 끄기'))
            send('monk 상대호칭 brother 복원')
            self.assertEqual(speech.references('monk', 'ko', ['brother']), {'Luke Bellamy':'루크'})
            send('monk 별칭 끄기')
            self.assertEqual(speech.aliases('monk', 'ko'), ())
            send('monk 별칭 복원')
            self.assertIn('토마스', speech.aliases('monk', 'ko'))
            send('monk 이름 복원')
            self.assertEqual(speech.display_name('monk', 'ko'), '토머스 앨더턴')
            self.assertNotIn(b'\r', self.file.read_bytes())

    def test_bad_identity(self):
        self.assertTrue(self.put({'defaults': {'ko':{'name':'누구'}}}))
        for value in ({'calls':{'monk':'자기'}}, {'calls':{'new':'새 주민'}},
                      {'calls':{'brother':'루크\n'}}, {'aliases':['Luke','LUKE']},
                      {'aliases':['톰']*9}, {'aliases':'톰'}, {'name':'한'*49}, {'name':'-----'}):
            self.assertTrue(self.put({'residents': {'monk': {'ko':value}}}))
        self.assertIsNone(self.put({'residents': {'monk': {'ko':{'name':'토머스'}}}}))
        before = self.file.read_bytes()
        with self.assertRaises(ValueError):
            speech.edit('monk', 'ko', 'calls', '불가능', self.file, target='monk')
        with self.assertRaises(ValueError):
            speech.edit('monk', 'ko', 'aliases', '톰,,토머스', self.file)
        self.assertEqual(self.file.read_bytes(), before)
        self.assertEqual(speech.display_name('monk', 'ko'), '토머스')

    def test_invalid(self):
        before = speech.profile('monk', 'ko')
        for value in (False, 'a'*161, '@unknown', 'secret\n', 'too\u202emuch', {}, ['x'], '<tag>'):
            self.assertTrue(self.put({'residents': {'monk': {'ko':{'habit':value}}}}))
        for raw in (b'\xff', b'{', b'{"defaults":{}, "defaults":{}}',
                    b'{"residents":{"secret":{}}}', b'{}'+b' '*262144):
            self.file.write_bytes(raw)
            warning = speech.load_overrides(self.file)
            self.assertTrue(warning)
            self.assertNotIn('secret', warning)
            self.assertEqual(speech.profile('monk', 'ko'), before)


if __name__ == '__main__':
    unittest.main()
