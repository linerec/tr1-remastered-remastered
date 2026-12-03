# 자유 조준에서 적 행동을 공정하게 만들기: 연구 (2026-12-03)

TRR (trr-dev 브랜치) 용. 구현 전 연구 문서이며, 코드는 아직 바꾸지 않았다.
근거는 세 층으로 나뉜다. 각 항목에 어느 층인지 표시한다.

- **[엔진]** tomb1_orig.dll(sha 979990F9...)을 REA/Ghidra로 읽은 것. 디컴파일 해석은 내 것이고, 함수 이름은 추론이다.
- **[모드]** 이 저장소(trr-dev) 소스에서 확인한 것.
- **[업계]** 조사 에이전트가 웹에서 읽고 보고한 것. 원문을 내가 다시 열어 확인하지는 않았다.
  태그: SOURCED(페이지에서 읽음), SECONDHAND(다른 페이지가 전한 것), INFERRED(근거 없는 추론).

---

## 1. 문제 정의

원작은 자동 조준이라 라라가 총을 든 동안 "방향만 대충 맞으면" 맞았다. 그래서 적이 뛰어서 등 뒤로 지나가도,
바짝 붙어도, 날아다녀도 플레이어는 조준 부담이 없었다. 자유 조준에서는 이 가정이 깨지고 네 가지 증상이 생긴다.

| # | 증상 | 어떤 적 | 왜 불합리한가 |
|---|------|---------|---------------|
| P1 | 돌진 후 등 뒤로 지나감 | 늑대/사자류, 곰, 고릴라, 랩터 등 근접형 | 카메라를 돌려 다시 찾는 동안 공격당한다 |
| P2 | 바짝 붙은 근접 | 근접형 전반, 쥐 | 카메라 앞/크로스헤어 밖이라 조준이 의미 없다 |
| P3 | 시야 밖에서 원거리 공격 | 사람형 5종 | 보이지 않는 곳에서 맞는다 |
| P4 | 날아다니며 사방에서 공격 | 박쥐 | 표적이 계속 시야를 벗어난다 |

설계 원칙 (사용자 말: "난이도의 문제가 아니라 불합리")
1. **시야 안(FRONT) 동작은 원작 그대로 둔다.** 난이도는 건드리지 않는다.
2. 이미 시야 밖이거나 가까운 경우만 손본다. 이진 규칙보다 확률/속도 같은 연속 값으로 조절한다.
3. 플레이어가 원인을 알 수 있게 한다 (빗나간 총알의 불꽃과 소리, 경고 표시).

---

## 2. 엔진이 주는 것과 없는 것 [엔진]

### 후킹 가능한 지점 (모두 tomb1_orig.dll RVA = 주소 − 0x180000000)

| 지점 | 주소 | 하는 일 | 쓸 수 있는 정보 | 영향 범위 |
|------|------|---------|-----------------|-----------|
| AIInfo | 0x1F20 | 적-라라 관계를 ai 구조체에 채움 | 거리², 앞/뒤 여부, 각도, 같은 존 여부 | 모든 적 컨트롤러 |
| 이동 적용 CreatureAnimation | 0x32A0 | 애니메이션 이동 적용 + 박스 검증 + 무효면 되돌림 | 적 위치 전/후 | 컨트롤러 21종 전부 |
| ShotLara | 0x35050 | 사람형의 사격 명중 판정 | 거리², 적 item | 사람형 5종(Larson, Pierre, 스케이터, 카우보이, id32)만 |
| 라라 피해 | 0x5AEF0 | 모든 근접/사격 피해 | 피해량, 공격자 item* | 전부 |
| 기분(mood) | 0x26D0 | bored/attack/escape/stalk 결정 | 크리처 구조체 | 전부 |
| 사격 가능 판정 | 0x34BB0 | 정면 + 7섹터 + 시선 | | 사람형 + T-Rex |
| EnableBaddieAI | 0x304D0 | 동시 20마리까지만 "생각" | | 전부 |

### 확인된 사실
- **ShotLara의 명중 확률은 거리만으로 결정된다**: `((0x3100000 − d²)/0x620 − 0x2000)/32768`. 바로 앞에서 약 75%, 약 6.2섹터에서 0%.
  라라가 어디를 보는지, 시야 안인지는 영향이 없다. `d² ≥ 0x3100001`을 넘기면 명중 분기를 건너뛰고 빗나감(탄흔/도탄 효과) 분기만 탄다.
  즉 래퍼에서 강제 빗나감을 만들 수 있다. 호출자가 반환값으로 피해를 적용한다는 점은 이번에 호출자를 읽지 않았으므로 **미확인**.
- AIInfo는 `ahead`(적이 ±90° 안에서 라라를 향함)와 `enemy_facing`(라라 몸 방향 기준)만 계산한다.
  엔진에는 **카메라나 "플레이어 시야 안"이라는 개념이 없다.** 시야 기준 규칙은 모드가 직접 계산해서 넣어야 한다.
- AIInfo에는 이미 "라라를 못 본다"는 경로가 있다 (존 0x4000, 거리 0x7FFFFFFF, ahead 0으로 덮음). 이 결과 적은 라라가 없는 것처럼 행동한다.
  특수 모드 게이트(0x76240)가 켜져 있고 "경고 안 된" 플래그가 꺼져 있고 보스/예외 id가 아닐 때만 탄다.
  보스 예외 id는 18, 27–34 (23은 조건부). 게이트의 의미(리마스터 쪽 모드)는 미해석이다.
  이 표현을 모드의 인지 지연에 재활용할 수 있다.
- 동시 공격 수를 제한하는 장치는 없다. 크리처는 최대 20마리.
- 사람형은 엄폐/구르기/장전 상태가 없다. 새 동작은 이동(타깃 박스)과 타이밍으로만 만들 수 있다.

### 모드 쪽에서 쓸 수 있는 것 [모드]
- 카메라 위치/주시점: `RVA_CAMERA_POS_X`(0x420C40), `RVA_CAMERA_TARGET_X`(0x420C50) → 카메라 yaw = atan2(목표−위치). 이동 기준 yaw는 `RVA_MOVE_REF_YAW`(0x420CC4).
- 시야각: `RVA_FOV_TAN` + `game_aspect()` (camera.cpp가 이미 가로 FOV를 계산한다).
- `aim_mode_now()`, `aim_ray()`(조준 중 크로스헤어 레이), `aim_view_offset()`.
- 조준 모드에서 라라 몸은 카메라 yaw를 틱당 45°로 따라간다(facing.cpp `g_aim_turn`=8192). 조준 중에는 몸 회전이 병목이 아니다.
  비조준 시 몸 회전은 틱당 12°(`g_turn`=2184, 30Hz면 초당 360°)다.
  그래서 불합리함의 시간 규모는 "카메라를 돌려 표적을 다시 찾는 시간" 정도로 보는 것이 맞다(대략 0.4~0.7초, **추정**).
  완충 시간(grace)의 기본값을 이 범위로 잡는다.
- 이미 쓰는 훅 방식: `install_entry_hook(fn, expect, len, stolen, hook, &orig)` (프롤로그 검증 + 트램폴린).

### 시야 구역 정의 (제안)
카메라 yaw 기준으로 적의 방위각 θ를 구한다.

| 구역 | 조건 |
|------|------|
| FRONT | \|θ\| ≤ 가로 FOV 절반 + 여유 10° |
| SIDE | FRONT ~ 110° |
| BACK | 110° 초과 |

거리 띠(1섹터 = 1024 유닛): CLOSE < 2, MID 2~6, FAR > 6.
가림(벽 뒤)도 "시야 밖"으로 칠지는 별도 결정이다. 첫 단계는 각도만 쓰고 가림은 쓰지 않는다.

---

## 3. 기법 14가지

출처는 각 기법 끝에 정리한다. 기본값은 **내가 정한 출발값이고 튜닝된 값이 아니다.**

### A. 인지 (공격 시작 전)

**A1. 각도별 발견 확률 (AIInfo 래퍼)**
공격 기분이 아닌 적에 한해, BACK에서는 틱마다 일정 확률로만 라라를 "본다"(확률 0.25, SIDE 0.6, FRONT 1.0).
못 본 틱에는 엔진 자체의 "못 본다" 표현으로 덮는다. 이미 attack 기분이면 건드리지 않는다(추적 도중에 눈이 멀면 부자연스럽다).
CLOSE에서는 약하게 적용한다. 코너 뒤 NPC가 못 듣는 건 어색하기 때문이다. 보스 id는 제외한다.
- 업계: Mafia III는 이벤트 방향과 시선의 각도를 구간별 선형 함수로 쓴다(SOURCED, gameaipro 2021 ch16). Crytek Target Tracks는 주변부 자극의 피크를 낮추고 attack time을 늘린다(SOURCED, GAP ch31).
  The Last of Us는 시야각을 거리에 반비례로 둔다(SOURCED, GAP2 ch34). Far Cry 6은 "감지 영역보다 감지 속도를 조절하는 쪽이 낫다"고 했다(SOURCED, Ubisoft 기사).
  "플레이어 뒤쪽의 적이 덜 발견한다"는 규칙 자체는 발표된 것이 없다. 플레이어의 시선을 두 번째 각도 입력으로 쓰는 것은 **INFERRED**.

**A2. 시야 밖 청각 감쇠 (같은 원리, 완충용)**
Splinter Cell Blacklist는 화면 밖이면서 멀어서 못 들어도 그럴듯한 NPC의 청각을 일부 이벤트에서 절반으로 줄였고, "재미있어졌다"고 했다.
단, 모든 화면 밖 NPC에 적용하지는 못했다(코너 뒤 NPC가 못 듣는 건 이상해서)(SOURCED, GAP2 ch28). A1의 "CLOSE에서는 약하게"의 근거다.

### B. 원거리 (ShotLara 래퍼, 사람형 5종)

**B1. 시야 구역별 명중률 (강제 빗나감)**
BACK ×0.25, SIDE ×0.6, FRONT ×1.0으로 굴려서 실패하면 `d²`를 `0x3100001`로 바꿔 원함수를 호출한다.
빗나간 탄은 엔진의 기존 도탄 효과로 라라 근처에 맞아 소리와 불꽃이 난다. 이것이 "총 쏘는 적이 뒤에 있다"는 단서가 된다.
- 업계: Game AI Pro 3 ch33(Ocio Barriales)은 "토큰이 없으면 일부러 빗나가 플레이어 주변 어딘가에 맞춘다", 플레이어가 쏘는 AI를 등지는 각이 170°를 넘으면 사격 간격을 2배로 한다고 쓴다.
  빗나감이 불꽃/먼지를 만들거나 얼굴 옆을 스치게 하고, 3D 위치 음향과 예광탄으로 압박감을 유지하라고 한다(SOURCED). 시야 밖 적이 더 많이 빗나간다는 서술은 WhatCulture/Film Stories에 있으나 개발자 인용이 없다(SECONDHAND).

**B2. 동시 명중 가능 인원 제한 (토큰)**
약 1초 창 안에서 K명(기본 2)만 명중할 수 있고 나머지는 강제 빗나감. 사람형이 한 함수로 모이므로 구현이 가장 싸다.
- 업계: Doom (2016)은 공격 유형별 토큰 풀과 난이도별 토큰 수를 쓴다(SOURCED, Game Developer). TLoU는 "한 번에 한 NPC만 쏘면 충분하고 나머지는 엄폐/우회"(SOURCED, GAP2 ch34). Ocio Barriales ch33은 토큰 보유자만 명중시킨다(SOURCED).

**B3. 첫 발 유예 (반응 지연)**
적이 사격 가능 상태가 된 뒤 처음 약 10틱(0.33초)은 모두 강제 빗나감.
- 업계: Rabin(GAP2 ch5) 단순 반응 약 0.2초, 선택 반응 약 0.4초. Mafia III 저격수는 조준 시작 후 2초 이전에는 쏘지 못한다(SOURCED).
  BioShock 첫 발 관련 주장은 검색 스니펫에만 있고 서로 충돌해 근거로 쓰지 않는다.

### C. 이동 (CreatureAnimation 래퍼, 전 종)

**C1. 시야 밖 접근 속도 감쇠**
거리 2섹터 초과인 적이 BACK이면 이동량 ×0.8, SIDE ×0.9. FRONT는 그대로.
- 업계: "화면 밖 적은 느려지고 피해가 줄어든다"는 목록형 글이 두 개 있으나 개발자 인용이 없고 게임 이름도 불분명(SECONDHAND). 내 근거는 사용자의 예시와 같은 취지라는 것뿐이다.
- **구현 위험**: 이동 후 `new = old + (new−old)·k`로 줄이면 y/방/박스 필드와 어긋날 수 있다(경사, 박스 경계).
  엔진 자신이 쓰는 안전한 방식은 "전부 되돌리기"이므로, 비율 대신 듀티 사이클(5틱 중 1틱 전체 되돌림)이 안전하지만 미세한 끊김이 보일 수 있다. **프로토타입 후 실측 필요.**

**C2. 통과 금지 구역 (no-pass)**
라라 주변 3섹터 안에서, 직전 틱에 FRONT/SIDE였던 근접형 적이 이번 틱 이동으로 BACK이 되면 그 이동을 되돌린다.
그러면 적은 앞에서 맴돌거나 정면에서 공격하게 되고, 라라가 스스로 움직여 적이 뒤로 가는 경우는 건드리지 않는다.
- 업계: DmC는 "플레이어 주변에 적이 아예 못 들어오는 구역이 있다", God of War 3은 "적이 플레이어와 카메라 사이로 이동하지 않으려 한다"(Game Developer, Vossen 글에서 개발자 발언을 인용, SOURCED). Days Gone의 플랭커는 "항상 뒤쪽에 틈을 남긴다"(SOURCED, GAP online 2021 ch12).
- 적이 좁은 통로에서 막혀 멈추는 문제는 이동 전체 되돌림이 박스 검증과 같은 의미라 별도 위험은 적다. 문 앞 교착은 실측 필요.

**C3. 추격 중 멈칫 (hesitation)**
근접 추격 중 SIDE/BACK, 4섹터 이내이면 약 2~3초마다 5~10틱 이동을 멈춘다.
- 업계: TLoU 감염체는 "추격 중 가끔 멈춰서 방향을 다시 잡아 플레이어가 숨거나 준비할 기회를 준다"(SOURCED, GAP2 ch33). 쉬운 난이도에서는 추격 대신 짖기만 한다.
- 위험: 애니메이션은 계속 돌고 위치만 멈추면 미끄러져 보인다. 기분을 stalk로 돌리는 편이 자연스러울 수 있으나 종별 처리가 미확인(D1 참조).

### D. 압박 조절

**D1. 근접 토큰 / 슬롯 링**
교전(CLOSE, attack 기분) 가능한 적은 최대 N마리(기본 2~3). 나머지는 기분 stalk로 3~5섹터 링에서 대기하고, 약 3초마다 순번이 돌아간다.
- 업계: Kingdoms of Amalur는 적과 공격에 가중치를 주고 플레이어 주변의 접근/공격 원을 쓴다. 슬롯이 없으면 원 밖에서 기다리고, 대기하는 적이 빈 슬롯 앞에 서서 "자연스러운 포위 행동"이 나온다. 슬롯은 공격이 시작되면 바로 반환(SOURCED, GAP ch28).
  Vossen 글은 "대부분의 게임에 어느 적이 공격할지 정하는 슬롯 시스템이 있다"고 한다(SOURCED).
- **미검증**: mood 3(stalk)이 종별 컨트롤러에서 어떻게 처리되는지 전부 읽지는 않았다. 늑대/사자류 같은 stalk 상태가 있는 종에서 먼저 확인해야 한다.

**D2. 피격 유예 (i-frame)**
라라가 시야 밖 공격자에게 맞으면 이후 약 15틱 동안 다른 시야 밖 공격자의 피해를 무시한다.
- 업계: "스태거 중에는 공격하지 않는다"(Vossen 글, SOURCED), Days Gone는 공격적인 플레이어에게 AI가 더 소극적이 된다(SOURCED). 이 구현 방식 자체는 **INFERRED**.
- 위치: 라라 피해 함수(0x5AEF0), 공격자 포인터 사용. 포인터가 null인 호출이 있어 null이면 통과시킨다.

**D3. 도착 유예 (arrival grace)**
시야 밖에서 접근한 적이 근접 범위(1.5섹터)에 들어온 직후 약 8틱 동안 첫 피해는 무시(공격 모션은 그대로 재생).
- B3와 같은 원리(Rabin의 반응 시간)를 근접에 적용한 것. **INFERRED**.

**D4. 시야 밖 피해 감소**
Devil May Cry/Bayonetta 계열에서 쓴다는 주장(SECONDHAND). 플레이어가 원인을 알 수 없어 **초기 단계에서는 권장하지 않는다.** 보이지 않는 곳에서 덜 아픈 건 보이지 않는 곳에서 덜 맞는 것(B1)만 못하다.

### E. 플레이어 쪽 보정 (적 AI가 아님, 근접 문제의 핵심)

**E1. 근접 조준 보조 (자석)**
크로스헤어 레이가 빗나가더라도 라라 방향 ±30° 원뿔 안의 1.5섹터 이내 적이 있으면 가장 가까운 적을 표적으로 잡고, 가까울수록 보정을 키운다.
aimfire.cpp가 이미 원작의 표적 선택을 크로스헤어 레이로 대체했으므로 변경이 한 곳에 모인다. **P2(바짝 붙음)에 직접 답한다.**
- 업계: Max Payne 3는 Hard Lock / Soft Lock / Free Aim을 나눈다(SOURCED, NVIDIA 가이드). Halo는 "bullet magnetism"(SOURCED, Halopedia). Witchfire 개발자는 자석 없이 빗나가면 "버그처럼 느껴진다"고 한다(SOURCED). Tomb Raider Anniversary 설명서는 락온과 수동 조준 전환을 둔다(SOURCED).

**E2. 시야 밖 위협 표시**
BACK/SIDE에서 공격 중인 적의 방향을 화면 가장자리에 표시한다(menu.cpp 오버레이가 이미 마커를 그린다).
- 업계: Anniversary 설명서는 사거리 안이지만 시야 밖인 목표에 방향 화살표가 뜬다고 한다(SOURCED). Left 4 Dead는 음성 경고("Behind you!")와 위치 음향으로 알린다(SOURCED, Valve GDC 자료).

**E3. 빠른 돌아서기**
180° 한 번에 돌리는 버튼. Resident Evil 4 리메이크는 비조준 상태에서만 되는 180° 회전을 둔다(SECONDHAND, 게임 가이드).
카메라를 돌려야 해서 멀미 위험이 있고 효과는 E1/E2에 비해 작아서 **선택 사항**이다.

### 적용하지 않는 것
- **스폰 제어(디렉터)**: Left 4 Dead / Warframe 방식은 시야 밖에서 스폰하는 것이 핵심인데(SOURCED), TR1은 적 배치가 고정이고 트리거로 활성화만 한다. A1의 "뒤에 있는 적은 덜 알아챈다"가 가장 가까운 대응이다.
- **새 플랭킹 AI**: TR1 적은 원래 우회 행동이 없고 P1은 설계된 플랭킹이 아니라 속도/회전 한계로 인한 오버슈트다. C2로 막는다. F.E.A.R. 식 대화(SOURCED)는 새 음성이 없어서 불가.

---

## 4. 종별 적용 (이름은 TR1 번호와 HP로 **추정**, 바이너리에는 WARRIOR2만 있음)

| 종 (id) | 유형 | 문제 | 우선 기법 |
|---------|------|------|-----------|
| 늑대 7, 사자/암사자/퓨마 12–14 | 빠른 근접 | P1, P2 | C2, A1, D1, E1 |
| 곰 8, 고릴라 15, 랩터 19 | 중형 근접 | P1, P2 | C2, A1, D3, E1 |
| 쥐 16/17, 악어 10/11 | 군집/수중 | P2 | D1(N=3), E1 |
| 박쥐 9 | 비행 군집 | P4 | E1(강하게), D2, 활성 수 제한. C1/C2는 제외(비행 경로가 설계됨) |
| 워리어 20–22, 켄타우로스 23 | 근접 | P1, P2 | C2, A1 (23은 엔진의 예외 조건 확인 필요) |
| Larson 27, Pierre 28, 스케이터 30, 카우보이 31, id32 | 원거리 | P3 | B1, B2, B3 (A1은 보스 예외로 제외) |
| T-Rex 18, Natla 33, id34 | 보스 | | 기본 제외. 필요하면 B/E만 |

---

## 5. 프리셋 (출발값, 측정 전)

| 항목 | Gentle | Standard | Strict |
|------|--------|----------|--------|
| 발견 확률 BACK / SIDE (A1) | 0.5 / 0.8 | 0.25 / 0.6 | 0.12 / 0.4 |
| 원거리 명중 BACK / SIDE (B1) | 0.5 / 0.8 | 0.25 / 0.6 | 0.10 / 0.4 |
| 동시 명중자 (B2) | 3 | 2 | 1 |
| 첫 발 유예 틱 (B3) | 6 | 10 | 15 |
| 접근 속도 BACK / SIDE (C1) | 0.9 / 0.95 | 0.8 / 0.9 | 0.65 / 0.8 |
| 통과 금지 반경, 섹터 (C2) | 2 | 3 | 4 |
| 근접 교전 상한 (D1) | 4 | 2–3 | 2 |
| 피격 유예 틱 (D2) | 8 | 15 | 20 |
| 도착 유예 틱 (D3) | 4 | 8 | 12 |
| 근접 보조 반경 / 각도 (E1) | 1.5 / 30° | 2 / 35° | 2 / 35° |

FRONT 구역과 보스의 원래 동작은 세 프리셋 모두 그대로다.

---

## 6. 권장 구현 순서 (사용자 증상 순)

사용자 증상의 중심은 P1/P2(근접)이므로 사람형(B)보다 앞에 둔다.

0. **계측**: CreatureAnimation 래퍼를 먼저 넣고 로그만 남긴다 (적별 구역/거리, BACK에서 보낸 시간, 구역별 받은 피해). 수치로 튜닝하려면 필요하다. 동작은 바꾸지 않는다.
1. **E1 근접 조준 보조** (aimfire.cpp, 적 동작을 바꾸지 않아 위험이 가장 낮다) + **C2 통과 금지**.
2. **A1 발견 확률** (AIInfo 래퍼) + **D3 도착 유예 / D2 피격 유예** (라라 피해 래퍼).
3. **B1–B3** (ShotLara 래퍼, 한 곳).
4. **C1, C3, D1** — 실측 후 필요할 때만 (미끄러짐, mood 3 처리 미확인).
5. **E2** 시야 밖 위협 표시.

공통 사항
- 기능마다 trr.ini 키와 F11 메뉴 항목을 둔다 (기본 Off 또는 Gentle). 플레이어가 끄고 비교할 수 있어야 한다.
- 각 훅은 기존 방식대로 프롤로그 검증, 하네스(build.ps1 -Test)에 훅 설치 확인 추가.
- 시야 구역 계산은 순수 함수로 분리해 오프라인 테스트(facing_logic_test 같은 방식)를 쓴다.
- 게임 안에서의 체감은 자동화할 수 없다. 사용자가 플레이로 확인해야 하고, 로그 계측이 그 판단을 돕는다.

## 7. 위험과 미확인

- 이동 후 보정(C1/C2)이 박스/방/높이 필드와 충돌하는지: 프로토타입에서 확인.
- mood 3(stalk)의 종별 처리, 특수 모드 게이트(0x76240)의 의미: 읽지 않음.
- ShotLara 호출자가 반환값으로 피해를 적용하는지: 읽지 않음.
- 동시 20마리 AI 슬롯 제한이 D1과 겹칠 때의 동작.
- 기본값은 전부 추정이며 실측으로 조정해야 한다.
- 업계 출처는 에이전트가 읽은 것을 옮겼고 내가 원문 재확인을 하지 않았다. 조사에서 **못 찾은 것**: Gears of War/Far Cry의 토큰 1차 자료, Uncharted 공격 규칙,
  Halo 2의 시야 밖 정확도 규칙, MGSV 탐지 공식(팬 가이드뿐), 2013–2018 Tomb Raider 시리즈의 적 AI 자료, 자유 조준으로 옮긴 고전 리메이크/모드의 적 AI 변경 문서.

## 8. 출처 목록

| 항목 | URL |
|------|-----|
| Doom (2016) 토큰 | https://www.gamedeveloper.com/design/cyber-demons-the-ai-of-doom-2016- |
| TLoU AI | https://gamedeveloper.com/design/endure-and-survive-the-ai-of-the-last-of-us |
| Amalur 슬롯 (GAP ch28) | http://www.gameaipro.com/GameAIPro/GameAIPro_Chapter28_Beyond_the_Kung-Fu_Circle_A_Flexible_System_for_Managing_NPC_Attacks.pdf |
| 근접 AI 글 (Vossen) | https://gamedeveloper.com/design/enemy-design-and-enemy-ai-for-melee-combat-systems |
| 화면 밖 공격 에세이 | https://signalsandlight.substack.com/p/how-do-enemy-attacks-work-with-the |
| 화면 밖 느림/빗나감 (SECONDHAND) | https://whatculture.com/gaming/10-video-game-design-rules-you-can-never-unsee?page=7 , https://filmstories.co.uk/features/game-ai-the-tricks-designers-use-to-make-non-player-characters-seem-real/ |
| 정확도 균형 (GAP3 ch33) | http://www.gameaipro.com/GameAIPro3/GameAIPro3_Chapter33_Using_Your_Combat_AI_Accuracy_to_Balance_Difficulty.pdf |
| Mafia III 인지 | http://www.gameaipro.com/GameAIProOnlineEdition2021/GameAIProOnlineEdition2021_Chapter16_Open-world_Enemy_AI_in_Mafia_III.pdf |
| TLoU 인간 AI (GAP2 ch34) | http://www.gameaipro.com/GameAIPro2/GameAIPro2_Chapter34_Human_Enemy_AI_in_The_Last_of_Us.pdf |
| Crytek Target Tracks | http://www.gameaipro.com/GameAIPro/GameAIPro_Chapter31_Crytek's_Target_Tracks_Perception_System.pdf |
| Far Cry 6 | https://news.ubisoft.com/en-us/article/1coXQaIzFcbrESiapwUQJK/improving-stealth-in-far-cry-6 |
| Splinter Cell Blacklist | http://www.gameaipro.com/GameAIPro2/GameAIPro2_Chapter28_Modeling_Perception_and_Awareness_in_Tom_Clancy's_Splinter_Cell_Blacklist.pdf |
| 반응 시간 (Rabin) | http://www.gameaipro.com/GameAIPro2/GameAIPro2_Chapter05_Agent_Reaction_Time_How_Fast_Should_An_AI_React.pdf |
| 감염체 AI | http://www.gameaipro.com/GameAIPro2/GameAIPro2_Chapter33_Infected_AI_in_The_Last_of_Us.pdf |
| Days Gone 분대 | http://www.gameaipro.com/GameAIProOnlineEdition2021/GameAIProOnlineEdition2021_Chapter12_Squad_Coordination_in_Days_Gone.pdf |
| Left 4 Dead AI | https://cdn.fastly.steamstatic.com/apps/valve/2009/ai_systems_of_l4d_mike_booth.pdf |
| Warframe 페이싱 | http://www.gameaipro.com/GameAIProOnlineEdition2021/GameAIProOnlineEdition2021_Chapter07_Managing_Pacing_in_Procedural_Levels_in_Warframe.pdf |
| 조준 보조 | https://www.nvidia.com/en-gb/geforce/news/max-payne-3-tweak-guide , https://www.halopedia.org/Aim_assist , https://www.theastronauts.com/2019/02/witchfire-aim-assist |
| Anniversary 설명서 | https://cdn.akamai.steamstatic.com/steam/apps/8000/manuals/manual_en.pdf |
| 빠른 돌아서기 (SECONDHAND) | https://gameranx.com/features/id/453271/article/resident-evil-4-remake-how-to-quick-turn/ |

---

## 9. 구현 상태 (같은 날, trr-dev 67d6b87)

사용자가 "알아서 결정해줘, 목표는 조준 모드를 모던화했을 때 전투가 재미있어야 한다"고 해서 아래를 구현했다.
계측과 시야 정의, 근접 보조, 발견, 사격, no-pass/slow, 도착/피격 유예를 한 번에 넣었다 (6장의 순서를 나누지 않음).

| 기법 | 구현 | 위치 |
|------|------|------|
| E1 근접 조준 보조 | 완료 (`[aimmode] close_assist=2`, 1타일 이내에서 반경 ×3, 3타일부터 ×1) | src/aimfire.cpp |
| A1 발견 지연 | 완료 (AIInfo 훅, 엔진의 "못 본다" 상태 재사용) | src/fair.cpp |
| B1/B2/B3 사격 | 완료 (ShotLara 훅: 명중률, 동시 명중자, 첫 발) | src/fair.cpp |
| C2 no-pass, C1 slow | 완료 (CreatureAnimation 훅, 이동 되돌림/축소) | src/fair.cpp |
| D2/D3 유예 | 완료 (DamageLara 훅) | src/fair.cpp |
| 계측 | 완료 (trr.log에 5초마다 요약) | src/fair.cpp |
| C3 멈칫, D1 근접 토큰, E2 위협 표시, E3 빠른 돌아서기 | 미구현 (플레이 후 필요하면) | |

시야 정의는 5장 초안과 다르게 확정했다: 라라 중심 방위각, 카메라 시선 기준, 70°까지 시야 안, 130° 이상 완전한 뒤.
카메라 기준이 아닌 라라 기준인 이유는, 카메라가 라라 뒤에 있어 "라라 뒤인데 화면에는 보이는" 적이 있고
플레이어가 읽기 어려운 쪽은 라라 옆/뒤이기 때문이다.

활성 조건: 현대 조준(aimfire) 설치 + 현대 카메라 켜짐 + Modern Controls. 원작 자동 조준에서는 꺼진다.
보스(id 18, 23, 27~34)는 발견/이동/유예에서 제외, 사격(ShotLara)은 사람형 5종 전부(보스 포함)에 적용.

확인 안 된 것: 인게임 체감, mood 0=bored 가정, `slow`의 발 미끄러짐, 적이 끼는 경우.
튜닝은 trr.log의 `fair: 5 s:` 줄과 프리셋(gentle/standard/strict)으로 한다.
