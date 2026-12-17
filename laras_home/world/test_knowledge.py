"""Home companion checks for career, confidence, discretion and introductions."""
from pathlib import Path
import json
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parent))
from bridge import Person, Social, PLAN
import knowledge as k
import providers
import speech
import residents as r
import world

THOMAS = Person('monk',35,103,1200,0,0,100,0,4,1)
LUKE = THOMAS._replace(id='brother',item=36)
LAD = THOMAS._replace(id='punk',item=27)
SCRIPT = '교구 장부에 글자가 번졌는데 어떻게 읽으세요?'
BUS = '버스 엔진 소리가 이상한데 어떻게 고치죠?'


class Careers(unittest.TestCase):
    def test_scope(self):
        r.check_cast()
        self.assertEqual(k.assess(THOMAS,SCRIPT).limit,'practice')
        self.assertEqual(k.assess(LUKE,SCRIPT).limit,'limited')
        self.assertEqual(k.assess(LUKE,'이 고문서의 진위를 감정해 주세요.').candidates,('monk',))
        self.assertEqual(k.assess(THOMAS,'배 좋아하세요?').limit,'open')
        self.assertEqual(k.assess(THOMAS,'How are you?').limit,'open')
        self.assertEqual(k.assess(THOMAS,'어떻게 지내세요?').limit,'open')
        self.assertEqual(k.assess(LAD,'How do I fix a bicycle?').limit,'limited')
        self.assertEqual(k.assess(THOMAS,'양자역학을 가르쳐 주세요.').limit,'unknown')
        self.assertEqual(k.assess(THOMAS,'How does an iPhone work?').limit,'unknown')
        self.assertEqual(k.assess(LAD,'엔진이랑 배관을 어떻게 고칠까요?').limit,'clarify')

    def test_ties_and_hearsay(self):
        hearsay = THOMAS._replace(social=Social(teller='mechanic',origin='mechanic',subject='mechanic'))
        self.assertEqual(k.assess(hearsay,BUS).limit,'unknown')
        tie = hearsay._replace(social=Social(contact='mechanic',affinity=20))
        self.assertEqual(k.assess(tie,BUS).candidates,('mechanic',))
        row = LAD._replace(social=Social(contact='mechanic',affinity=-25))
        self.assertFalse(k.assess(row,BUS).candidates)
        self.assertEqual(k.assess(LAD,BUS).candidates,('mechanic',))

    def test_limited_and_followup(self):
        a = r.Resident('ko')
        a.update(LUKE,500)
        line = '저도 배우는 중인데, 먼저 비슷한 글자를 찾아봐요.'
        self.assertEqual(a.respond(LUKE,SCRIPT,[dict(basis='limited',line=line)],1,1,True),line)
        self.assertTrue(a.used_ai)
        self.assertEqual(a.discussed_note,(0,0))
        q = '그럼 누구한테 물어보면 돼요?'
        self.assertIn('토머스 형제님',a.respond(LUKE,q,None,2,2,True))
        self.assertFalse(a.used_ai)
        self.assertIsNone(a.advice(LUKE,'그 소문 누구한테 들었어요?'))
        a.update(LUKE,2000)
        self.assertFalse(a.last_field)

    def test_cannot_upgrade_yourself_or_invent_an_expert(self):
        a = r.Resident('ko')
        a.update(LUKE,480)
        for mode in ('practice','life','refer_mechanic','limited'):
            text = a.respond(LUKE,SCRIPT,[dict(basis=mode,line='제가 전문가입니다. 키스한테 물어봐요.')],1,1,True)
            self.assertNotIn('키스',text)
            self.assertNotIn('전문가입니다',text)
            self.assertFalse(a.used_ai)
        # A late referral cannot be redirected to a new contact.
        self.assertNotIn('키스',k.resolve(LUKE,k.assess(LUKE,'안녕하세요'),'ko',1,
                                      dict(basis='refer_mechanic',line=''))[0])

    def test_local_override(self):
        with patch.object(speech,'_local',{'residents':{'punk':{'ko':{'calls':{'mechanic':'키스 아저씨'}}}}}):
            a = r.Resident('ko')
            a.update(LAD,480)
            self.assertIn('키스 아저씨',a.respond(LAD,BUS,None,1,1,True))

    def test_professional_question_goes_to_model(self):
        scenes = []
        def answer(scene):
            scenes.append(scene)
            return providers.decode(json.dumps(dict(basis='practice', line='낯선 약자는 여백에 따로 적어 둡니다.')),scene)
        d = world.Director(answer,limit=1,language='ko',background=False)
        self.addCleanup(d.close)
        q = (0x80000001,35,0,'일의 요령을 알려 주세요.')
        d.frame(1,450,'ko',[THOMAS],1,q)
        d.pending[0].result(timeout=2)
        packet = d.frame(1,460,'ko',[THOMAS],2,q)[0]
        self.assertEqual(PLAN.unpack(packet)[-1].rstrip(b'\0').decode(),'낯선 약자는 여백에 따로 적어 둡니다.')
        self.assertEqual(scenes[0]['career']['years'],24)
        self.assertNotIn('expertise',scenes[0]['background'])
        self.assertNotIn('required_fact',scenes[0])
        self.assertNotIn(r.BIOGRAPHIES['monk']['ko'][3],providers.payload(scenes[0]))
        self.assertEqual(d.calls,1)

    def test_hard_limits_cost_no_calls(self):
        d = world.Director(lambda _: self.fail('unexpected call'),language='ko',background=False)
        self.addCleanup(d.close)
        d.frame(1,450,'ko',[LAD],1,(0x80000001,27,0,BUS))
        self.assertEqual(d.calls,0)
        self.assertIn('키스',d.responses[-1][2])

    def test_unknown_subject_route(self):
        advice = k.assess(THOMAS,'How can I catalogue a stack of pamphlets?')
        scene = dict(player_question='...',advice=advice.context(),language='en')
        out=providers.decode('{"basis":"unknown","line":"Discard this assertion."}',scene)
        self.assertEqual(out[0]['line'],'')
        with self.assertRaises(providers.ProviderError):
            providers.decode('{"basis":"refer_mechanic","line":""}',scene)
        with self.assertRaises(providers.ProviderError):
            providers.decode('{"line":"I am a world expert."}',scene)


if __name__ == '__main__':
    unittest.main()
