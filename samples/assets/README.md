# 에셋 넣는 법

아래 경로에 정해진 파일명으로 넣기만 하면 코드 수정 없이 바로 적용된다. 파일이 없으면 와이어프레임/무음으로 조용히 폴백된다.

```
samples/assets/
  backgrounds/
    normal.png                 기본(practice/basic 스테이지)
    autumn.png                 가을(pillar 스테이지, 돌풍)
    winter.png                 겨울(bridge 스테이지, 미끄러운 바닥+눈)
  platforms/
    normal.png
    autumn.png
    winter.png
  effects/
    autumn_leaf.png             가을 스테이지 내내 화면을 가로질러 날리는 낙엽 1장(투명 배경 권장)
  characters/
    <name>1.png                 평소 모습(기본 이미지)
    <name>2.png                 충돌 순간 모습(없으면 평소 모습 유지)
  sounds/
    drop.wav                   드롭하는 순간
    gameover.wav                게임오버 순간
    <name>.wav                   그 캐릭터가 땅·다른 캐릭터와 부딪혔을 때(3초 재생 후 끊김)
  traits/
    rapid_descent.png           급강하 아이콘
    rotation_lock.png            회전 고정 아이콘
    solidify.png                 굳히기 아이콘
    gust.png                     돌풍 아이콘
    fog.png                      안개 아이콘
    heavy.png                    중량화 아이콘
    snow.png                     겨울눈 아이콘(간섭 - 캐릭터 위에는 안 뜨고 Gust/Fog처럼 환경 연출로만 표시)
```

`<name>`은 `samples/Character.cpp`의 `kCharacters` 등록표에 있는 이름과 정확히 일치해야 한다(대소문자 포함). 현재 등록된 이름:

```
kirby, ace, punch, chiikawa, lupy, popcat
```

## 새 캐릭터를 추가하는 법

1. `characters/<name>1.png`, `characters/<name>2.png`, `sounds/<name>.wav`를 위 규칙대로 넣는다.
2. `samples/Character.cpp`에 `Build<Name>(Body* b)` 함수를 추가해서 원/삼각형/박스를 손으로 조합해 충돌 범위를 그림과 맞춘다(아래 "충돌 도형 맞추는 법" 참고).
3. `kCharacters[]` 배열에 `{ "<name>", 1.0f, Build<Name> }` 한 줄을 추가한다.

그 외 코드(가방/대기열, 아이콘, 사운드 경로 등)는 전부 이 등록표 기준으로 자동 동작하므로 따로 고칠 필요가 없다.

## 충돌 도형 맞추는 법(PPT 슬라이드 요구사항)

- 충돌 범위는 이미지에서 자동으로 뽑지 않는다. **항상 원/삼각형/박스를 손으로 몇 개 겹쳐서** 그림의 실루엣에 맞춘다(`Body::AddCircleShape`/`AddBoxShape`/`AddTriangleShape`, 캐릭터당 최대 8개 `Body::kMaxShapes`).
- 작은 돌기(귀 등)는 그 크기에 맞는 작은 원으로, 둥글지 않고 뾰족한 부위(고양이 귀 등)는 원 대신 삼각형으로 구성할 것 — 아무 데나 큰 원 하나로 뭉뚱그리지 말 것.
- 불꽃·오라 같은 이펙트는 실제 몸(피부/옷)보다 훨씬 퍼져 있어서 그대로 덮으면 범위가 과하게 커진다. 이런 경우 이펙트는 무시하고 실제 몸 라인만 덮을 것(`ace` 참고).
- 좌표 측정 기준: 이미지 중심이 로컬 원점(0,0), `scale = 1 / (이미지 높이 / 2)`를 가로세로에 동일하게 적용(원이 찌그러지지 않도록). `local_x = (픽셀x - 가로중심) * scale`, `local_y = (세로중심 - 픽셀y) * scale`(이미지는 위가 y+ 방향이라 y는 뒤집어야 함).
- 손으로 눈대중하지 말고, 이미지 위에 좌표 격자나 도형 외곽선을 직접 그려서 겹쳐 보며(픽셀 좌표 확인용 스크립트를 쓰거나 게임 내 `G`키 충돌 디버그 와이어프레임으로) 맞춘 뒤 수치를 코드에 반영할 것.

## 사운드 관련 주의사항

- **WAV만 지원**(Windows `PlaySound` 기반이라 mp3/ogg/m4a 불가 — ffmpeg 등으로 변환 필요).
- `<name>.wav`는 그 캐릭터가 **일정 속도 이상으로 떨어지다가 급격히 멈출 때**(=부딪힐 때) 재생되고, 충돌 지속 여부와 상관없이 항상 고정 3초(`Character.cpp`의 `kSoundBaselineDuration`) 후 끊긴다.
- `lupy`처럼 전용 사운드가 없는 캐릭터는 의도적으로 무음(폴백) — 파일이 없다고 버그는 아님.

## 스테이지 계절(PPT 요구사항)

- 계절은 `samples/Game.cpp`의 `kStages[]`에서 스테이지마다 고정 배정된다: `practice`/`basic`/`floors`=기본, `pillar`=가을, `bridge`=겨울.
- 가을: 낙하 중인 조각에만 스테이지 내내 약한 좌우 바람이 흔들리고(`Trait_Gust` 특성 한 턴짜리 돌풍보다 약함, `Game.cpp`의 `kSeasonWindForce`로 조절), 화면에는 `effects/autumn_leaf.png`가 바람에 날리는 연출이 깔린다(`main.cpp`의 `DrawAutumnWindEffect`).
- 겨울눈은 스테이지 계절이 아니라 `Trait_Snow`(간섭) 특성이다 - 이 특성을 뽑은 캐릭터를 드롭하는 순간부터 `kSnowDuration`(`Game.cpp`)만큼 바닥 마찰이 낮아지고(`kWinterPlatformFriction`) 눈 내리는 연출(`main.cpp`의 `DrawSnowEffect`)이 나온다. 어느 스테이지에서든 터질 수 있음(겨울 배경이어야만 되는 게 아님).
- 계절을 바꾸고 싶으면(어떤 스테이지가 어떤 계절인지) `kStages[]`의 `Season_Normal`/`Season_Autumn`/`Season_Winter` 값만 바꾸면 된다.

## 스테이지 목록(1~5번 키로 전환)

1. `practice` — 넓은 연습용 바닥
2. `basic` — 기본 바닥(폭 7)
3. `pillar` — 좁은 기둥 하나(의도적 고난이도)
4. `bridge` — 두 개로 나뉜 바닥(다리), 가운데 틈을 넘겨 쌓아야 함
5. `floors` — 1층(넓은 바닥) + 2층(가운데 떠 있는 좁은 발판) 구조
