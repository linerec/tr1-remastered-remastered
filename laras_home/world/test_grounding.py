"""Offline checks for AI phrasing, evidence and attribution in the Home companion."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
from bridge import Memory, Person, Social
import residents as r


THOMAS = Person('monk', 35, 103, 1200, 0, 0, 100, 0, 4, 1)
HEARD = THOMAS._replace(memory=(Memory(491, 1, ''),))
SAW = THOMAS._replace(memory=(Memory(491, 2, 'lara'),))
TOLD = HEARD._replace(social=Social(minute=491, teller='brother', origin='brother', subject='lara'))


class AnswerTests(unittest.TestCase):
    def check(self, person, question, line, use_ai, language='ko'):
        with self.subTest(line=line):
            answer = r.choose_answer(person, question, language, line)
            expected = line if use_ai else r.grounded(person, question, language)
            self.assertEqual(answer, (expected, use_ai))

    def test_heard_is_not_a_sighting(self):
        q = '그때 직접 보셨어요?'
        self.check(TOLD, q, '08:11쯤 귀에 들어온 건 총성뿐입니다. 누군지는 못 봤어요.', True)
        self.check(TOLD, q, '08:11 무렵, 소리만 들렸을 뿐입니다.', True)
        self.check(TOLD, q, '네, 08:11쯤에 총소리를 들었어요. 그런데 누가 쐈는지는 못 봤어요.', True)
        self.check(TOLD, q, '08:11쯤에 총소리를 들었어요. 누가 쐈는지 직접 봤어요.', False)
        self.check(TOLD, q, '08:11쯤 총성만 들었습니다. 누가 쐈는지는 보지 못했어요, 라라.', True)
        self.check(TOLD, q, '네, 직접 봤다고 할 순 없어요. 08:11쯤 총성만 들었어요. 누군지는 못 봤죠.', True)
        self.check(TOLD, q, '08:11쯤 총성만 들었습니다. 누가 쏘았는지는 보지 못했어요, 라라.', True)
        self.check(TOLD, q, '08:11쯤 총성이 났죠. 직접 봤다고 할 수 없지는 않아요.', False)
        self.check(TOLD, q, '08:11쯤 라라가 쐈어요. 소리만 들었어요, 라라.', False)
        self.check(TOLD, q, '08:11쯤 총성이 났어요, 라라가 쐈어요.', False)
        for line in ('08:11에 총성이 났고 제가 직접 봤죠.', '08:11쯤 라라가 낸 소리예요.',
                     '08:11 총소리요? 당신이었잖아요.', '08:11에 총소리와 함께 남자가 달아났어요.',
                     '08:11에 Luke Bellamy 씨가 낸 소리 같아요.', '08:11쯤 소리가 났죠. 범인은 박철수예요.',
                     '08:12에 소리만 들었어요.', '그때도 총성만 들었죠.'):
            self.check(TOLD, q, line, False)
        self.check(TOLD, 'Who fired that shot?', 'I heard it at 08:11. Never saw a soul.', True, 'en')
        self.check(TOLD, 'Who fired that shot?', 'I saw you at 08:11 and heard the shot.', False, 'en')

    def test_sightings(self):
        q = '누가 쐈나요?'
        self.check(SAW, q, '08:11 무렵이었지요. 당신이 쏘는 걸 제 두 눈으로 봤습니다.', True)
        self.check(SAW, q, '08:11, 라라 아가씨가 쏘는 걸 봤습니다.', True)
        self.check(SAW, q, '08:11쯤 라라 아가씨를 못 봤습니다.', False)
        self.check(SAW, q, '08:11 Luke Bellamy 씨였어요. 직접 봤습니다.', False)
        self.check(SAW, q, '08:11 당신이었다고 들었죠.', False)
        self.check(SAW, q, '아가씨, 08:11에 목격했어요. 철수가 쐈어요.', False)
        self.check(SAW, 'Who fired the shot?', 'I saw you fire it at 08:11, Madam.', True, 'en')
        self.check(THOMAS, q, '08:11 당신이었죠. 봤어요.', False)
        other = THOMAS._replace(memory=(Memory(491, 2, 'clerk'),))
        self.check(other, q, '08:11쯤 Philip Bennett 씨가 쏘는 걸 봤습니다.', True)
        self.check(other, q, '08:11쯤 Philip Bailey 씨가 쏘는 걸 봤습니다.', False)
        self.check(other, q, '08:11쯤 Philip Bennett 씨랑 다른 분이요. 당신도 봤죠.', False)

    def test_timestamp_selects_an_individual_memory(self):
        both = THOMAS._replace(memory=HEARD.memory + (Memory(480,2,'lara'),))
        self.check(both, '08:00에 누가 쐈나요?', '08:00 라라가 쏘는 걸 목격했지요.', True)
        self.check(both, '08:11에 누가 쐈나요?', '08:11 라라가 쏘는 걸 목격했지요.', False)
        self.check(both, '08:09에 누가 쐈나요?', '08:09 라라가 쏘는 걸 목격했지요.', False)

    def test_report_keeps_source_and_uncertainty(self):
        q = '누구한테 들으셨나요?'
        self.check(TOLD, q, 'Luke Bellamy 씨한테 들었지요. 08:11쯤 라라였대요. 직접 보진 못했어요.', True)
        for line in ('Luke Bellamy 씨한테 들었죠. 08:11 라라였어요. 직접 봤어요.',
                     '08:11에 Luke Bellamy 씨가 쐈대요.',
                     'Luke Bellamy 씨한테 들었지요. 08:11쯤 Philip Bennett 씨였대요.',
                     'Luke Bellamy 씨한테 들었지요. 08:11쯤 당신이었어요.',
                     'Luke Bailey 씨한테 들었어요. 08:11쯤 라라였대요.'):
            self.check(TOLD, q, line, False)
        self.check(TOLD, q, '라라 아가씨, Luke Bellamy 씨한테 들었죠. 08:11쯤 김철수였대요.', False)
        self.check(TOLD, 'Who told you?', 'Luke Bellamy told me it was Lara at 08:11.', True, 'en')
        two = TOLD._replace(social=TOLD.social._replace(origin='clerk'))
        self.check(two, q, 'Luke Bellamy 씨한테 들었죠. 08:11쯤 라라였대요. 처음 말한 건 Philip Bennett 씨고요.', True)
        self.check(two, q, 'Philip Bennett 씨한테 들었죠. 08:11쯤 라라였대요. 처음 말한 건 Luke Bellamy 씨죠.', False)
        self.check(two, q, 'Luke Bellamy 씨한테 들었어요. 08:11쯤 라라였대요.', False)
        sound = TOLD._replace(social=TOLD.social._replace(subject=''))
        self.check(sound, q, 'Luke Bellamy 씨 말로는 08:11쯤 총소리가 났대요.', True)
        self.check(sound, q, 'Luke Bellamy 씨 말로는 08:11쯤 라라가 쐈대요.', False)

    def test_contact_and_plans(self):
        friend = THOMAS._replace(social=Social(affinity=37, contact='brother', partner='clerk', due=495))
        self.check(friend, '이웃과 친해요?', 'Luke Bellamy 씨요? 제 열쇠도 맡길 만큼 믿어요.', True)
        self.check(friend, '둘이 친해요?', 'Luke Bellamy 씨랑은 영 껄끄럽죠.', False)
        self.check(friend, '약속 있으세요?', '08:15에 Philip Bennett 씨와 차 한 잔 약속이 있답니다.', True)
        self.check(friend, '약속 있으세요?', '08:15에 Luke Bellamy 씨와 차 한 잔 약속이 있답니다.', False)
        self.check(friend, '약속 있으세요?', '08:15에 Philip Bennett 씨와 잡은 약속은 취소됐어요.', False)
        self.assertIsNone(r.grounded(friend,'사과 한 개에 얼마예요?', 'ko'))

    def test_fallback_is_the_only_text_in_memory(self):
        actor = r.Resident(language='ko')
        actor.update(TOLD, 492)
        self.assertIn('speech', actor.describe(TOLD,492))
        line = '08:11에 총성만 들렸어요. 그게 다예요.'
        self.assertEqual(actor.respond(TOLD,'누가 쐈어?', [{'line':line}],1,100), line)
        self.assertTrue(actor.used_ai)
        wrong = '08:11에 라라가 쐈죠. 봤습니다.'
        actor.respond(TOLD,'누가 쐈어?', [{'line':wrong}],2,110)
        self.assertFalse(actor.used_ai)
        self.assertNotIn(wrong, str(actor.turns))
        self.assertIn('못 봤', actor.reply_text)
        self.check(TOLD, '안녕하세요', '건강하시지요? 오늘 공기가 참 맑네요.', True)
        self.check(THOMAS, '안녕하세요', '라라가 쐈어요!', False)
        self.check(THOMAS, '비가 그치면요?', '정오 전에 광택제를 전해 드려야 합니다.', True)
        self.check(THOMAS, '비가 그치면요?', '라라가 쐈다고 전해 들었어요.', False)


class Layers(unittest.TestCase):
    def test_faded_evidence(self):
        day = HEARD._replace(social=Social(vague=8, old_teller='brother', old_origin='clerk'))
        report = r.neighbours(day)['faded']['rumour']
        self.assertEqual(set(report), {'told_by', 'original_source', 'first_hand'})
        self.assertFalse(report['first_hand'])
        self.assertIn('08:11', r.grounded(day, '무슨 일이 있었나요?', 'ko'))
        q = '누구한테 들었어요?'
        line, used = r.choose_answer(day, q, 'ko', '08:11, 루크한테 들었죠. 라라였대요.')
        self.assertFalse(used)
        self.assertIn('Luke Bellamy', line)
        self.assertIn('Philip Bennett', line)
        self.assertNotIn('08:11', line)
        self.assertNotIn('라라', line)
        week = THOMAS._replace(social=Social(vague=2 | 1 << 11))
        self.assertIn('어렴풋', r.grounded(week, '무슨 일 있었죠?', 'ko'))
        self.assertIn('가물가물', r.grounded(week, '저 기억하세요?', 'ko'))
        self.assertNotIn('어렴풋', r.grounded(THOMAS, '무슨 일 있었죠?', 'ko'))

    def test_natural_uncertainty_cannot_restore_a_person_or_time(self):
        p = THOMAS._replace(social=Social(vague=10, old_teller='brother', old_origin='brother'))
        q = '그 소문 말인데요. 누구한테 들었죠?'
        a = '루크 벨라미 씨한테 들었어요. 자세한 건 이제 가물가물하네요.'
        self.assertTrue(r.choose_answer(p, q, 'ko', a)[1])
        self.assertFalse(r.choose_answer(p, q, 'ko', a+' 라라가 그랬대요.')[1])
        b = '큰 소리가 났던 것만 어렴풋이 기억나요. 그 밖에는 확실히 말씀드릴 게 없습니다.'
        self.assertTrue(r.choose_answer(p, '무슨 일이 있었죠?', 'ko', b)[1])
        self.assertFalse(r.choose_answer(p, '무슨 일이 있었죠?', 'ko', '08:11에 '+b)[1])

    def test_short_context_cannot_revive_an_expired_report(self):
        actor = r.Resident('ko')
        actor.update(TOLD, 1900)
        actor.respond(TOLD, '누구한테 들었나요?', None, 7, 100)
        before = actor.describe(TOLD, 1900)
        self.assertTrue(before['private_exchanges'])
        self.assertEqual(before['address_book']['Luke Bellamy'], '루크')
        actor.update(HEARD, 1931)
        after = actor.describe(HEARD, 1931)
        self.assertFalse(after['private_exchanges'])
        self.assertNotIn('Luke Bellamy', after['address_book'])
        self.assertEqual(after['speech'], before['speech'])
        self.assertEqual(after['display_name'], before['display_name'])
        self.assertEqual(actor.reply, 0)
        actor.respond(HEARD, '안녕하세요', None, 8, 200)
        actor.update(HEARD, 1931+1440)
        self.assertFalse(actor.turns)

    def test_spoken_source_keeps_canonical_identity(self):
        actor = r.Resident('ko')
        actor.update(TOLD, 500)
        a = '루크한테 들었죠. 08:11쯤 라라였대요. 직접 보진 못했어요.'
        line = actor.respond(TOLD, '누구한테 들었죠?', [{'line': a}], 123, 50)
        self.assertTrue(actor.used_ai)
        self.assertIn('Luke Bellamy', line)
        packed = r.PLAN.unpack(actor.pack(2, TOLD))
        self.assertEqual(packed[-1].rstrip(b'\x00').decode(), a)
        self.assertEqual(packed[-2].rstrip(b'\x00').decode(), '토머스 앨더턴')
        rev = THOMAS._replace(id='brother', social=Social(contact='monk'))
        self.assertIn('토머스 형제님', r.render(rev, r.CAST['monk']['name']+' 씨한테 들었어요.', 'ko'))
        self.assertEqual(r.render(rev, r.CAST['monk']['name']+' 씨랑', 'ko'), '토머스 형제님이랑')
        self.assertNotIn('님 씨', r.render(rev, r.CAST['monk']['name']+' 씨한테 들었어요.', 'ko'))


if __name__ == '__main__':
    unittest.main()
