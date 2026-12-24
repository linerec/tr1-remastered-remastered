"""The two levels of Korean beside the haeyo everything is written in: python -B test_levels_ko.py"""
import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from townsfolk import korean as K, levels_ko as V  # noqa: E402
from townsfolk.ko import particles  # noqa: E402

# as written | formal | plain
LINES = """
모르겠으면 가다가 또 물어보세요. | 모르겠으면 가다가 또 물어보십시오. | 모르겠으면 가다가 또 물어봐.
어머니도 맨날 물어보세요. | 어머니도 맨날 물어보십니다. | 어머니도 맨날 물어보셔.
{x}[이] 요양원에 계세요. | 펠 부인이 요양원에 계십니다. | 펠 부인이 요양원에 계셔.
새해 복 많이 받으세요. | 새해 복 많이 받으십시오. | 새해 복 많이 받아.
많이 피곤해 보이세요. | 많이 피곤해 보이십니다. | 많이 피곤해 보이셔.
이젠 둘 다 안 세요. | 이젠 둘 다 안 셉니다. | 이젠 둘 다 안 세.
솔직히 좀 부러워요. | 솔직히 좀 부럽습니다. | 솔직히 좀 부러워.
리코더 배워요. | 리코더 배웁니다. | 리코더 배워.
대신 가서 해 주실래요? | 대신 가서 해 주시겠습니까? | 대신 가서 해 줄래?
그건 말 안 할래요. | 그건 말 안 하겠습니다. | 그건 말 안 할래.
저더러 하래요. | 저더러 하랍니다. | 나더러 하래.
그건 아까 말씀드렸는데요. | 그건 아까 말씀드렸는데요. | 그건 아까 말했는데.
9번 버스 타요. | 9번 버스 탑니다. | 9번 버스 타.
화분 몇 개요. | 화분 몇 개입니다. | 화분 몇 개.
이제 좀 쉬세요. | 이제 좀 쉬십시오. | 이제 좀 쉬어.
어떻게 하실 생각이세요? | 어떻게 하실 생각이십니까? | 어떻게 할 생각이야?
누구세요? | 누구십니까? | 누구야?
그냥 그렇게 부르세요. | 그냥 그렇게 부르십시오. | 그냥 그렇게 불러.
저 탑 계단이 삼백열한 개래요. | 저 탑 계단이 삼백열한 개랍니다. | 저 탑 계단이 삼백열한 개래.
저 차 있거든요. | 저 차 있거든요. | 나 차 있거든.
저 요즘 학생이에요. | 저 요즘 학생입니다. | 나 요즘 학생이야.
또 울더라고요. | 또 울더군요. | 또 울더라고.
안녕히 가세요. | 안녕히 가십시오. | 잘 가.
앞등 달린 유령이요. | 앞등 달린 유령입니다. | 앞등 달린 유령.
십자말풀이요. | 십자말풀이요. | 십자말풀이.
고양이요. | 고양이요. | 고양이.
빨래요. | 빨래요. | 빨래.
배가 거길 왜 가요. | 배가 거길 왜 갑니까. | 배가 거길 왜 가.
그걸 어떻게 잊어요. | 그걸 어떻게 잊습니까. | 그걸 어떻게 잊어.
솔직하게요. | 솔직하게요. | 솔직하게.
제가 할게요. | 제가 하겠습니다. | 내가 할게.
여행사 말로는 베네치아래요. | 여행사 말로는 베네치아랍니다. | 여행사 말로는 베네치아래.
우리 선장님이 그 등대를 아세요. | 우리 선장님이 그 등대를 아십니다. | 우리 선장님이 그 등대를 아셔.
저라면 거기 못 대요. | 저라면 거기 못 댑니다. | 나라면 거기 못 대.
자전거로 내리막 달리다가요. | 자전거로 내리막 달리다가요. | 자전거로 내리막 달리다가.
이러다 영영 못 볼까 봐요. | 이러다 영영 못 볼까 봐서요. | 이러다 영영 못 볼까 봐.
저 그냥 안 갈까 봐요. | 저 그냥 안 갈까 합니다. | 나 그냥 안 갈까 봐.
정 안 되면 그때 부탁드릴게요. | 정 안 되면 그때 부탁드리겠습니다. | 정 안 되면 그때 부탁할게.
또 뵙네요. | 또 뵙네요. | 또 보네.
"""


class Levels(unittest.TestCase):
    def test_lines(self):
        for row in LINES.strip().split('\n'):
            line, formal, plain = [x.strip() for x in row.split('|')]
            line = line.replace('{x}', '펠 부인')
            for lv, want in ((K.FORMAL, formal), (K.PLAIN, plain)):
                self.assertEqual(K.register(particles(V.subject(line)), lv), want, (line, lv))

    def test_polite_is_as_written(self):
        for row in LINES.strip().split('\n'):
            line = row.split('|')[0].strip()
            self.assertEqual(K.register(line, K.POLITE), line)

    def test_no_word_left_over(self):
        """Nothing of the module's own stays in a line, and no verb is said that nobody says."""
        for sec in K.SAY.values():
            for _, text in sec:
                for lv in (K.FORMAL, K.PLAIN):
                    out = K.register(particles(V.subject(text)), lv)
                    self.assertNotRegex(out, '[\\ue000\\x00]')
                    self.assertNotRegex(out, '노겠|빠겠|말했[렸리린릴]|러웁니다|로웁니다|홉니다|갑니까\\?갑|셔요')


if __name__ == '__main__':
    unittest.main()
