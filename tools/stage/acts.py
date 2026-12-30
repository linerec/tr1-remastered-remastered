"""Single motions as little films of their own: everything people, Lara and the others can do, with a name the owner can read."""
import re
from pathlib import Path

import moves

LEAD = Path(__file__).resolve().parents[2]
KO = {}
GROUPS = []


def group(name, text):
    ids = []
    for one in text.split(';'):
        k, v = one.split(':')
        KO[k.strip()] = v.strip()
        ids.append(k.strip())
    GROUPS.append((name, ids))


group('걷고 뛰기', 'walk:걷기; hurry:서두르기; run:달리기; shop:장 본 짐 들고 걷기; pram:유모차 밀기; dog:개 산책; flee:달아나기; back_away:뒷걸음질; pace:서성이기; step_back:한 걸음 물러서기; turned:뒤로 돌기; trolley:수레 밀기; in_custody:뒷짐 묶여 걷기; tray:쟁반 들고 걷기; tiptoe:까치발')
group('서 있기', 'stand:서 있기; wait:기다리기; lean:기대기; lean_wall:벽에 기대기; rail:난간에 기대기; look_up:올려다보기; look_round:둘러보기; point:가리키기; frozen:얼어붙기; think:생각하기; watch:시계 보기; wristwatch:손목시계; breath:한숨 돌리기; stretch:기지개; yawn:하품; cough:기침; scratch:긁적이기; touch_face:얼굴 만지기; dust_off:옷 털기; winded:숨차기; warm_hands:손 비비기; scarf:목도리 여미기; tuck_hair:머리 넘기기; necktie:넥타이 고치기; brush_sleeve:소매 털기; inspect_boot:신발 살피기; turn_ring:반지 돌리기; hang_glove:장갑 걸기; strap:끈 고쳐 메기')
group('말하고 듣기', 'talk:말하기; talk_angry:화내며 말하기; talk_nervous:불안하게 말하기; talk_sad:슬프게 말하기; talk_excited:들떠서 말하기; talk_relaxed:편하게 말하기; talk_sure:자신 있게 말하기; listen:듣기; hear_angry:화난 채 듣기; hear_nervous:불안하게 듣기; hear_sad:슬프게 듣기; hear_excited:들떠서 듣기; hear_relaxed:편하게 듣기; hear_sure:끄덕이며 듣기; phone:전화하기; yes:끄덕이기; no:고개 젓기; shrug:어깨 으쓱; calm:진정시키기; nod:목례; sorry:미안하다는 손짓; invite:자리 권하기; halt:멈추라는 손짓; move_on:지나가라는 손짓; lets_through:길 비켜 주기; ask_name:서명 부탁하기; pretend:딴청 부리기')
group('감정', 'laugh:웃기; laugh_low:킥킥 웃기; laugh_loud:크게 웃기; cheer:환호; clap:박수; wave:손 흔들기; shy_wave:수줍게 손 흔들기; grief:얼굴을 감싸고 울기; weep:흐느끼기; aghast:경악; fright:화들짝; cower:웅크리기; double_take:두 번 쳐다보기; hum:흥얼거리기')
group('물건을 들고', 'read:읽기; papers:서류; note:쪽지; hand_over:건네기; photo:사진 찍기; camera:사진기; drink:마시기; glass:잔 들고 있기; warm_cup:잔에 손 녹이기; eat:먹기; bread:빵 먹기; lunch_box:도시락; smoke:담배; keys:열쇠; sort_keys:열쇠 고르기; coin:동전 넣기; pay:돈 내기; sign:서명하기; write_down:받아 적기; flowers:꽃다발; letter:편지; comic:만화책; crossword:낱말 맞히기; knit:뜨개질; parcel:꾸러미; tie_parcel:꾸러미 묶기; postcard:엽서; spectacles:안경; receiver:수화기; street_map:지도; fan:부채질; headphones:헤드폰; zip_bag:가방 잠그기; holds_bag:가방 끌어안기; suitcase:여행 가방; ticket:표; feed_ticket:표 넣기; gather_papers:서류 줍기; drop_change:잔돈 떨어뜨리기; brolly:우산 펴기; tray_stand:쟁반 들고 서기; tip_cap:모자 인사; lift_cap:모자 들기; wring_cloth:천 짜기; whistle:호루라기; cricket:야구 흉내; rehearse:대본 연습; violin_case:바이올린 가방')
group('일하기', 'work:일하기; browse:구경하기; counter:계산대; serve:내주기; reach:손 뻗기; knock:노크; listen_door:문에 귀 대기; try_door:문 열어 보기; touch_glass:유리에 손 대기; pull:레버 당기기; wipe:닦기; high:높은 곳 일; hands_on:양손 작업; stoop:허리 숙이기; sweep:비질; windows:창 닦기; snow:눈 치우기; bonnet:보닛 안 보기; light_bulb:전구 갈기; count_heads:인원 세기; shutter:셔터 내리기; tend:돌보기')
group('연주와 춤', 'dance:춤; busk:거리 연주; guitar:기타; fiddle:바이올린; accordion:아코디언')
group('앉기', 'sit:앉아 있기; sit_read:앉아 읽기; sit_talk:앉아 말하기; sit_down:앉기; stand_up:일어서기; sit_floor:바닥에 앉기; beg:구걸; slump:늘어져 앉기; drowse:졸기; chair:의자; chair_talk:의자에서 말하기; chair_hear:의자에서 듣기; chair_think:의자에서 생각; chair_nervous:의자에서 초조; chair_yawn:의자에서 하품; chair_laugh:의자에서 웃기; chair_still:의자에 가만히; table:탁자; table_talk:탁자에서 말하기; table_hear:탁자에서 듣기; table_think:탁자에서 생각; table_nervous:탁자에서 초조; table_yawn:탁자에서 하품; table_drink:탁자에서 마시기; table_eat:탁자에서 먹기; table_down:탁자에 앉기; table_up:탁자에서 일어서기')
group('맞고 쓰러지기', 'fall:넘어지기; get_up:일어나기; hit_back:맞고 뒤로; hit_front:맞고 앞으로; hit_wall:맞고 벽으로; hit_side:맞고 옆으로; lie_back:누워 있기; lie_front:엎드려 있기; lie_wall:벽에 기대 쓰러짐; lie_side:옆으로 쓰러짐; staggered:비틀거리기; kneel_down:무릎 꿇기; kneel:무릎 꿇고 있기; kneel_up:무릎에서 일어서기')
group('사람들 사이에서', 'aside_left:왼쪽으로 비키기; aside_right:오른쪽으로 비키기; jostled_left:왼쪽에서 밀림; jostled_right:오른쪽에서 밀림; jostled_back:뒤에서 밀림; jostled_front:앞에서 밀림; looks_after_left:왼쪽으로 돌아보기; looks_after_right:오른쪽으로 돌아보기')
# Two who belong together: who does what where. x right, z ahead of the first, metres; yaw of the second against the first.
PAIRS = {
    'shake_hands': ('악수', 'shake_hands', 'shake_hands', 0, .80, 180, 0), 'hug': ('포옹', 'hug', 'hug', 0, .34, 180, 0),
    'talk_pair': ('마주 보고 이야기', 'talk', 'listen', 0, 1.1, 180, 0), 'quarrel': ('말다툼', 'talk_angry', 'hear_nervous', 0, .95, 180, 0),
    'leads': ('어깨 감싸고 걷기', 'leads', 'led', .48, 0, 0, 1), 'by_the_arm': ('팔짱 끼고 걷기', 'by_the_arm', 'walk', .46, 0, 0, 1),
    'nudge': ('옆 사람 찌르기', 'nudge', 'look_round', -.55, 0, 0, 0), 'cover': ('쓰러진 사람 덮어 주기', 'cover', 'lie_back', 0, .55, 90, 0),
    'tend': ('쓰러진 사람 돌보기', 'tend', 'lie_back', 0, .55, 90, 0), 'bear': ('들것 나르기', 'bear_aft', 'bear_fore', 0, 2.5, 0, 1),
    'hold': ('들것 들고 서기', 'hold_aft', 'hold_fore', 0, 2.5, 0, 0), 'gives': ('건네주고 받기', 'hand_over', 'reach', 0, .85, 180, 0),
}
KINDS = {'man': '남자', 'woman': '여자', 'youngman': '청년', 'youngwoman': '젊은 여자', 'oldman': '노인', 'oldwoman': '할머니', 'teenboy': '소년', 'teengirl': '소녀', 'officeman': '회사원', 'officewoman': '여자 회사원', 'docker': '부두 일꾼',
         'builder': '건설 일꾼', 'police': '경찰', 'policewoman': '여자 경찰', 'warden': '단속원', 'railway': '역무원'}
MANNERS = {'plain': '보통', 'brisk': '활기차게', 'tired': '지쳐서', 'low': '우울하게', 'cross': '화나서', 'merry': '즐겁게', 'nervous': '초조하게', 'drunk': '취해서', 'limping': '절뚝이며', 'strolling': '느긋하게', 'old': '늙은 걸음'}
WALKS = {'walk': 1.35, 'hurry': 1.8, 'run': 3.2, 'shop': 1.2, 'pram': 1.15, 'dog': 1.2, 'flee': 3.6, 'back_away': -.8, 'trolley': 1.1, 'in_custody': 1.1, 'tray': 1.1, 'leads': .9, 'bear_aft': 1.0, 'by_the_arm': 1.2}
ONCE = 9000
SKY = 'air hour 11 cloud .25 fog 0 wind .08 from 250 snow 0 rain 0 day 172 sees 60000'
GAMES = {'mercenary2': ('game 1 MERCENARY2 scale .88', '카우보이'), 'mercenary3': ('game 1 MERCENARY3 scale .80', '콜드'), 'player_2_cut3': ('game 1 PLAYER_2_CUT3 from CUT3 78 scale .84', '나틀라'),
         'winston': ('game 2 WINSTON without 16', '윈스턴')}


def catalogue(clips):
    people = [dict(name=n, acts=[dict(id=k, ko=KO[k]) for k in ids]) for n, ids in GROUPS]
    text = (LEAD / 'src/film_acts.inl').read_text(encoding='utf-8')
    known = set(re.findall(r'"(\w+)"', text[text.index('kActs[]'):text.index('};')]))
    for g in people:
        g['acts'] = [a for a in g['acts'] if a['id'] in known]
    films = []
    for p in sorted((LEAD / 'laras_home/films').glob('*.film')):             # what a film's own people do there and nowhere else
        s = p.read_text(encoding='utf-8')
        folk = {m[0]: m[1] for m in re.findall(r'^cast (\w+) person (\w+(?:\.\w)?)', s, re.M)}
        own = sorted({(m[1], folk[m[0]]) for m in re.findall(r'^\s*act (\w+) (\w+)', s, re.M) if m[0] in folk and m[1] not in known})
        if own:
            films.append(dict(film=p.stem, ko=re.search(r'^title .*\| *(.*)$', s, re.M)[1], acts=[dict(id=a, kind=k) for a, k in own]))
    return dict(people=people, pairs=[dict(id=k, ko=v[0]) for k, v in PAIRS.items()], kinds=KINDS, manners=MANNERS, films=films,
                moves=[dict(name=n, acts=[dict(id='game.' + k, ko=ko) for k, ko, _ in g]) for n, g in moves.GROUPS],
                lara=[dict(id=c[0], s=c[1]) for c in clips.get('lara', [])],
                others=[dict(who=k, ko=v[1], acts=[dict(id=c[0], s=c[1]) for c in clips.get(k, [])]) for k, v in GAMES.items() if v[0] and clips.get(k)])


def film(q, level=None):
    ok = lambda s: bool(re.fullmatch(r'[A-Za-z0-9_.]{1,48}', s))
    act, kind, seed = str(q.get('act', 'stand')), str(q.get('kind', 'woman')), int(q.get('seed', 1))
    manner, second, seconds = str(q.get('manner', 'plain')), str(q.get('second', 'man')), float(q.get('s', 0))
    if not (ok(act) and ok(kind) and ok(second) and manner in MANNERS and 0 <= seed < 100000):
        raise ValueError('act')
    owner = str(q.get('film', ''))
    if owner and not ok(owner):
        raise ValueError('film')
    if act.startswith('game.') and act[5:] in moves.PLANS:                  # one of the game's own, in what she wears in the stages
        lines, length, far, high = moves.script(level, act[5:])
        cam = 'cam 0 who 2.1 3.3 1.35 2.3 0 .95 0' if far > 2 else f'cam 0 world {1.5 + high * .3:.2f} 2.1 {1.45 + high * .4:.2f} {3.6 + high:.2f} 0 {.95 + high / 2:.2f} 0'
        return '\n'.join(['film probe', f'title {act} | {moves.PLANS[act[5:]][0]}', 'cast who lara outfit expedition', '', 'set practice', SKY, '', f'shot 1 {length}', *lines, cam, ''])
    name = owner or 'probe'
    s = [f'film {name}', f'title {act} | {KO.get(act, act)}']
    length = int(min(30, max(3, seconds + 1.2)) * 1000) if seconds else 9000
    body, place = [], []
    if q.get('pair'):
        p = PAIRS[q['pair']]
        go = WALKS.get(p[1], 1.0) if p[6] else 0
        s += [f'cast who person {kind} {seed} {manner}'.replace(' plain', ''), f'cast two person {second} {seed + 7}']
        for who, a, x, z, yaw in (('who', p[1], 0, 0, 0), ('two', p[2], p[3], p[4], p[5])):
            start = -go * length / 2000
            body.append(f'path {who} 0 {x:.2f} {z + start:.2f} {yaw} > 1 {x:.2f} {z - start:.2f} {yaw}' if go else f'path {who} 0 {x:.2f} {z:.2f} {yaw}')
            body.append(f'act {who} {a}')
        look = (p[3] / 2, p[4] / 2)
    else:
        who = str(q.get('who', 'person'))
        go = WALKS.get(act, 0) if who == 'person' else 0
        if who == 'lara':
            s.append('cast who lara')
        elif who in GAMES:
            s.append(f'cast who {GAMES[who][0]}')
        else:
            s.append(f'cast who person {kind} {seed} {manner}'.replace(' plain', ''))
        half = go * length / 2000
        body += [f'path who 0 0 {-half:.2f} 0 > 1 0 {half:.2f} 0' if go else 'path who 0 0 0 0', f'act who {act}' + ('' if who == 'person' else ' loop')]
        look = (0, 0)
    s += ['', 'set practice', SKY, '', f'shot 1 {length}', *body,
          (f'cam 0 who 1.7 2.7 1.35 2.3 0 .95 0' if go else f'cam 0 world 1.7 {look[0] + 1.5:.2f} 1.35 {look[1] + 3.0:.2f} {look[0]:.2f} .95 {look[1]:.2f}'), '']
    return '\n'.join(s)
