"""Lara's own moves as the game plays them: one after the other out of the level's file, each with its speed, its fall and the step at its end.
The rules are the engine's own for an item that is animated; what the player would press is the plan, a list of (move, ticks or None: to its end,
'land': until she is back on the ground). A tick is a thirtieth of a second, 434 units are a metre."""
import struct
from functools import lru_cache
from pathlib import Path

UNIT = 434.0
SIDE = {21: (1, 0), 22: (-1, 0), 26: (1, 0), 27: (-1, 0), 16: (0, -1), 5: (0, -1), 25: (0, -1), 29: (0, -1), 23: (0, -1), 32: (0, -1), 30: (-1, 0), 31: (1, 0)}      # which way a state goes; the rest: ahead
GROUPS = [
    ('라라: 걷고 뛰기 (게임 기본 동작)', [
        ('run', '달리기', [(6, None), (0, 66), (8, None), (103, 30)]), ('walk', '걷기', [(20, None), (21, None), (1, 72), (2, None), (103, 20)]),
        ('back', '뒤로 걷기', [(41, None), (40, 60), (38, None), (103, 20)]), ('hop', '뒤로 뛰기', [(88, None), (89, None), (90, None), (103, 20)]),
        ('left', '왼쪽 옆걸음', [(65, 50), (66, None), (103, 20)]), ('right', '오른쪽 옆걸음', [(67, 50), (68, None), (103, 20)]),
        ('turn_r', '오른쪽으로 돌기', [(12, 62)]), ('turn_l', '왼쪽으로 돌기', [(13, 62)]), ('spin_r', '빠르게 오른쪽으로 돌기', [(44, 42)]), ('spin_l', '빠르게 왼쪽으로 돌기', [(69, 42)]),
        ('step_up', '달리며 계단 오르기', [(0, 22), (55, None), (0, 22)]), ('slide', '비탈 미끄러지기', [(70, 60)]), ('wall', '벽에 부딪히기', [(0, 22), (53, None), (103, 20)])]),
    ('라라: 서 있기 (게임 기본 동작)', [
        ('stand', '서 있기', [(103, 138)]), ('idle1', '쉬는 몸짓 1', [(162, None), (103, 20)]), ('idle2', '쉬는 몸짓 2', [(163, None), (103, 20)]),
        ('idle3', '쉬는 몸짓 3', [(164, None), (103, 20)]), ('idle4', '쉬는 몸짓 4', [(165, None), (103, 20)])]),
    ('라라: 점프와 착지 (게임 기본 동작)', [
        ('jump_run', '달리다 점프', [(0, 44), (16, None), (17, None), (77, 'land'), (92, None), (0, 33)]), ('jump_fwd', '제자리에서 앞으로 점프', [(103, 15), (73, None), (76, None), (77, 'land'), (82, None), (103, 20)]),
        ('jump_back', '뒤로 점프', [(103, 15), (73, None), (74, None), (75, 'land'), (82, None), (103, 20)]), ('jump_r', '오른쪽 점프', [(103, 15), (73, None), (80, None), (81, 'land'), (82, None), (103, 20)]),
        ('jump_l', '왼쪽 점프', [(103, 15), (73, None), (78, None), (79, 'land'), (82, None), (103, 20)]), ('jump_up', '위로 점프', [(103, 15), (73, None), (91, None), (28, 'land'), (31, None), (103, 20)]),
        ('land_hard', '높은 데서 착지', [(24, None), (103, 20)]), ('land', '가벼운 착지', [(31, None), (103, 20)]), ('roll', '구르기', [(103, 15), (146, None), (147, None), (103, 20)])]),
    ('라라: 매달리고 오르기 (게임 기본 동작, 턱은 그리지 않음)', [
        ('up2', '낮은 턱 오르기', [(103, 15), (50, None), (51, None), (103, 20)]), ('up3', '중간 턱 오르기', [(103, 15), (42, None), (103, 20)]), ('hang', '매달려 있기', [(96, 66)]),
        ('pull_up', '매달렸다 올라가기', [(96, 22), (97, None), (102, None), (103, 30)]), ('handstand', '물구나무로 올라가기', [(96, 22), (159, None), (102, None), (103, 30)]),
        ('shimmy_l', '매달려 왼쪽으로', [(136, 60)]), ('shimmy_r', '매달려 오른쪽으로', [(137, 60)])]),
    ('라라: 손으로 하는 일 (게임 기본 동작)', [
        ('switch_down', '레버 내리기', [(63, None), (103, 20)]), ('switch_up', '레버 올리기', [(64, None), (103, 20)]), ('pickup', '물건 줍기', [(135, None), (103, 20)]),
        ('push', '블록 밀기', [(120, None), (123, None), (103, 20)]), ('pull', '블록 당기기', [(120, None), (122, None), (103, 20)]), ('key', '열쇠 쓰기', [(131, None), (103, 20)]), ('puzzle', '물건 끼우기', [(134, None), (103, 20)])]),
    ('라라: 헤엄 (게임 기본 동작)', [
        ('tread', '물속에 떠 있기', [(108, 65)]), ('swim', '헤엄치기', [(86, 74)]), ('surface', '물 위에 떠 있기', [(110, 82)]), ('surface_swim', '물 위로 헤엄치기', [(116, 80)])]),
]
PLANS = {k: (ko, plan) for _, g in GROUPS for k, ko, plan in g}


@lru_cache(2)
def table(path):
    b, at, o = Path(path).read_bytes(), [], 0
    for size in (32, 6, 8, 2, 4, 2, 18):
        n = struct.unpack_from('<I', b, o)[0]
        at.append((o + 4, n))
        o += 4 + n * size
    hers = next(at[6][0] + 18 * k for k in range(at[6][1]) if struct.unpack_from('<I', b, at[6][0] + 18 * k)[0] == 0)
    return b, at, struct.unpack_from('<H', b, hers + 16)[0]


def move(path, n):
    b, at, first = table(path)
    q = at[0][0] + 32 * (first + n)
    state, v, a, start, end = *struct.unpack_from('<h', b, q + 6), *struct.unpack_from('<ii', b, q + 8), *struct.unpack_from('<HH', b, q + 16)
    many, which = struct.unpack_from('<HH', b, q + 28)
    o, does = at[3][0] + 2 * which, []
    for _ in range(many):
        c = struct.unpack_from('<h', b, o)[0]
        size = {1: 3, 2: 2, 5: 2, 6: 2}.get(c, 0)
        does.append((c, struct.unpack_from(f'<{size}h', b, o + 2)))
        o += 2 + 2 * size
    return dict(state=state, v=v, a=a, ticks=end - start + 1, does=does)


def play(path, plan):
    """[(ms, move)], [(ms, x, y, z)] in metres, y up."""
    x = y = z = 0.0
    tick, speed, fall, flies, acts, marks = 0, 0.0, 0, False, [], [(0.0, 0.0, 0.0, 0.0)]
    for n, long in plan:
        q = move(path, n)
        way = SIDE.get(q['state'], (0, 1))
        acts.append((tick * 100 / 3, n))
        k, most = 0, q['ticks'] if long is None else 150 if long == 'land' else long
        while k < most:
            k += 1
            f = (k - 1) % q['ticks'] + 1
            if flies:
                speed += q['a'] / 65536
                fall += 6 if fall < 128 else 1
                y -= fall
            else:
                speed = (q['v'] + q['a'] * (f - 1)) / 65536
            x += way[0] * speed
            z += way[1] * speed
            tick += 1
            if flies and y <= 0:
                y, flies, fall = 0.0, False, 0
                marks.append((tick * 100 / 3, x / UNIT, 0.0, z / UNIT))
                if long == 'land':
                    break
                continue
            marks.append((tick * 100 / 3, x / UNIT, y / UNIT, z / UNIT))
        if long is None:
            for c, w in q['does']:
                if c == 1:
                    x, y, z = x + w[0], y - w[1], z + w[2]
                    marks.append((tick * 100 / 3, x / UNIT, y / UNIT, z / UNIT))
                elif c == 2:
                    fall, speed, flies = w[0], float(w[1]), True
    return acts, marks


def script(path, name):
    """The lines of a shot, its length, how far she goes and how high."""
    acts, marks = play(path, PLANS[name][1])
    end = marks[-1][0]
    middle = [(min(m[k] for m in marks) + max(m[k] for m in marks)) / 2 for k in (1, 3)]
    slim = [m for k, m in enumerate(marks) if k in (0, len(marks) - 1) or marks[k - 1][0] == m[0] or marks[k + 1][0] == m[0]
            or max(abs(2 * m[i] - marks[k - 1][i] - marks[k + 1][i]) for i in (1, 2, 3)) > 1e-4]
    path_ = ' > '.join(f'{ms / end:.6f} {x - middle[0]:.4f} {y:.4f} {z - middle[1]:.4f} 0' for ms, x, y, z in slim)
    lines = [f'path who {path_}'] + [f'act who a{n} at {int(ms)} blend 0' + (' loop' if long is not None else '') for (ms, n), (_, long) in zip(acts, PLANS[name][1])]
    return lines, int(end), max(max(m[k] for m in marks) - min(m[k] for m in marks) for k in (1, 3)), max(m[2] for m in marks)
