"""Ordered foot zones. LINES assigns the final notebook indices."""
from math import cos, sin, pi


def gaps(k, g, path, r, e, t, c):
    k.gap('st_gasbill', 'The Gas Bill', '가스 요금 고지서',
          [g(0, 30, 0), g(13, 30, 0), g(18.4, 30.08, 0)],
          seconds=12, radius=3.1)
    k.gap('st_overheads', 'Overheads', '간접비',
          [g(22.5, 30.12, .71), g(38.16, 26.22, .5), g(54, 22.23, .26)],
          seconds=14, radius=2.1)
    k.gap('st_nodust', 'No Dusting Required', '먼지떨이 불필요',
          [g(*path[i]) for i in (0, 25, 49, 70)] + [g(48.47, 1, -9.2)],
          seconds=16, radius=2.1)
    k.gap('st_lastcoat', 'One Last Coat', '마지막 한 칠',
          [g(21.94, .37, -.64), g(21.94, 29.8, -.64), g(18.6, 30.08, .46)],
          seconds=24, radius=1.65)
    k.gap('st_secondclass', 'Second Class Post', '보통 우편',
          [r(-30, 7.02, -7), r(-15, 11.84, 6), r(-5, 7.18, 20)],
          seconds=19, radius=1.73)
    k.gap('st_changehere', 'Change Here', '갈아타는 곳',
          [r(21, 11.72, 20), r(21, 11.72, 6), r(19.4, 12.77, 4.9), r(10, 7.67, 4.9)],
          seconds=12, radius=1.47)
    k.gap('st_downpipe', 'The Down Local', '하행 완행열차',
          [r(-30, 26, 9.4), r(-30, 22.4, 21), r(-30, 13.24, 27.47)],
          seconds=8, radius=1.65)
    k.gap('st_porter', 'Mind the Porter', '짐꾼 조심',
          [r(-32, 7.53, 15.2), r(-29, 6.62, 6), r(-31, 6.78, .14)],
          seconds=7, radius=1.31)
    k.gap('st_pianoforte', 'Piano Removal, First Floor', '피아노 운반은 2층까지',
          [e(3.5, 4.6, 20.5), e(7.3, 2, 20.5), e(11, 1.65, 20.5)],
          seconds=9, radius=1.45)
    k.gap('st_claim', 'Water Damage', '침수 피해',
          [e(20.51+4.92*cos(a), 2.01, -.4+4.92*sin(a)) for a in (0, pi/2, pi)],
          seconds=9, radius=1.36)
    k.gap('st_cheap', 'The Cheap Seats', '싼 좌석',
          [t(-9, .4, 26.6), t(-10.9, 3.9, 26.6), t(-13.4, 4.36, 26.6)],
          seconds=7, radius=1.65)
    k.gap('st_billing', 'Top Billing', '맨 위에 적힌 이름',
          [c(8.63, 14.83, 3), c(8.63, 23, 3), c(8.63, 35.09, 3)],
          seconds=35, radius=1.7)
