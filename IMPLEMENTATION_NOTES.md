# The Character's Mask — 핵심 구현 설명

발표 캡처용으로, 요청받은 6가지 핵심 구현을 "코드 위치 → 무엇을 하는 코드인지 → 왜 이런 이름/방식이 나왔는지" 순서로 정리한다.

---

## 1. 원·삼각형 도형 추가

**코드 위치:** `include/box2d-lite/Body.h` 17~36번째 줄, `src/Body.cpp`의 `SetCircle`(87), `SetTriangle`(156), `AddCircleShape`(227), `AddTriangleShape`(239), `TriangleInertia`(115), `PolygonAreaCentroidInertia`(120)

```cpp
// Body.h
enum ShapeType
{
	Shape_Box,
	Shape_Circle,
	Shape_Triangle,
	Shape_Polygon
};

struct Shape
{
	static const int kMaxPolyVerts = 16;

	ShapeType type;
	Vec2 centroid;
	float radius;
	int vertexCount;
	Vec2 vertices[kMaxPolyVerts];
	Vec2 normals[kMaxPolyVerts];
};
```

**원래 box2d-lite는 `Shape`라는 구조체 자체가 없었다.** `Body` 하나가 `width`(가로세로)만 들고 있어서 몸 전체가 사각형 하나였다. 그래서 `ShapeType`이라는 "도형 종류 태그"를 추가하고, 원은 `radius`, 삼각형/다각형은 `vertices`/`normals` 배열을 쓰도록 하나의 `Shape` 구조체 안에 공용으로 다 집어넣었다. 이름을 `ShapeType`으로 지은 이유는 `Body`(물리적 성질을 가진 물체)와 `Shape`(그 물체를 이루는 기하학적 도형 하나)를 개념적으로 분리하기 위해서다 — 뒤에서 보듯 `Body` 하나가 `Shape`를 최대 8개까지 가질 수 있게 설계했기 때문에, 이 둘을 같은 이름으로 쓰면 안 됐다.

**질량·관성모멘트 공식이 도형마다 다른 이유:**

- 원: `I = 0.5 * m * r * r` (`Body.cpp:105`) — 원판의 관성모멘트 공식 그대로.
- 삼각형: `TriangleInertia(m, u, v) = m * (|u|² + |v|² − u·v) / 18` (`Body.cpp:116`) — 한 꼭짓점을 원점으로 잡고 다른 두 꼭짓점까지의 벡터 `u, v`로 표현한 삼각형의 균일질량 관성모멘트 공식(삼각형을 무한히 잘게 쪼개 적분한 결과).
- 다각형: `PolygonAreaCentroidInertia`(`Body.cpp:124`)에서 다각형을 원점 기준 삼각형 부채꼴(fan)로 쪼개 각 삼각형의 넓이·무게중심·관성모멘트를 더하는 방식(그린 정리 기반 적분)으로 계산. 원이나 삼각형처럼 닫힌 공식이 없는 임의의 볼록다각형이기 때문에 이 방식이 필요했다.

**도형을 여러 개 합성하는 이유:** 커비 같은 캐릭터는 "몸통 원 하나"로는 귀·발이 표현이 안 된다. 그래서 `BeginCompose()`(200) → `AddCircleShape`/`AddBoxShape`/`AddTriangleShape`를 여러 번(239, 206, 239) → `EndCompose(mass)`(303) 순서로 원·박스·삼각형 몇 개를 겹쳐서 하나의 `Body`를 만들도록 확장했다. `EndCompose`가 하는 일(303~363번째 줄 부근):

1. 각 도형의 넓이 비율로 전체 질량을 나눠 배분
2. 넓이 가중 평균으로 전체 무게중심(`com`) 계산
3. 모든 도형 좌표를 `com` 기준으로 재배치(이래야 `Body::position`이 진짜 무게중심이 되어서, 중력 아래서 자연스럽게 그 점을 축으로 기울어짐)
4. 각 도형 자신의 관성모멘트 + **평행축 정리**(`m * dSq`, `dSq`는 그 도형 중심과 전체 무게중심 사이 거리의 제곱)로 전체 관성모멘트 합산

`imageOrigin = -com`(`Body.cpp` EndCompose 안)도 같이 계산해두는데, 이건 "도형을 손으로 배치할 때 기준으로 삼은 원점(이미지 중심)"이 무게중심 재배치 후 어디로 밀려났는지를 기록해서, 렌더링할 때 그림을 그 지점에 그려야 충돌 도형과 정확히 겹치기 때문이다.

---

## 2. 도형쌍 충돌 처리

**코드 위치:** `src/Collide.cpp` — `CollideCircles`(233), `CollidePolygonAndCircle`(257), `CollidePolygons`(144), `FindMaxSeparation`(70), `FindIncidentEdge`(108), `ClipSegmentToLine`(37), 분기하는 `Collide(...)`(339)

원래 box2d-lite는 사각형 vs 사각형 충돌 함수 하나뿐이었다. 도형 종류가 늘어나면서 **세 갈래**로 나눠 처리한다.

### 2-1. 원 ↔ 원 — `CollideCircles`
```cpp
Vec2 d = centerB - centerA;
float dist = d.Length();
float rSum = shapeA.radius + shapeB.radius;
if (dist >= rSum) return 0;
```
변이 없는 도형이라 가장 간단하다: 중심 간 거리가 반지름의 합보다 작으면 겹친 것이고, 법선은 두 중심을 잇는 방향 그대로다.

### 2-2. 다각형 ↔ 원 — `CollidePolygonAndCircle`
원 중심을 다각형의 로컬 좌표계로 옮긴 뒤(`xfT * (circleCenter - polyBody->position)`), 다각형의 각 변 법선에 투영해서 가장 "덜 겹친"(separation이 가장 큰) 변을 찾는다. 그 다음 원 중심이 그 변의 안쪽 영역에 있는지, 아니면 변의 양 끝 꼭짓점에 더 가까운지(`u1`, `u2` 내적으로 판정)를 나눠서 거리-반지름 비교로 충돌을 판정한다. 변 중앙이 아니라 꼭짓점에 가장 가까울 수도 있기 때문에 이 꼭짓점 케이스가 따로 필요하다(그렇지 않으면 다각형 모서리를 스쳐 지나가는 원을 못 잡는다).

### 2-3. 다각형 ↔ 다각형 — `CollidePolygons` (SAT)
사각형-사각형, 사각형-삼각형, 삼각형-삼각형이 **전부 이 함수 하나로 처리된다** — `Shape::vertexCount`가 가변이라 변이 4개든 3개든 똑같은 루프로 돈다.

1. `FindMaxSeparation`: 도형 A의 각 변 법선 방향으로 도형 B의 모든 꼭짓점을 투영해서 "가장 덜 겹친 정도(분리 거리)"를 구하고, 그 분리 거리가 가장 큰(=가장 확실하게 분리축이 되는) 변을 고른다. A 기준, B 기준으로 각각 한 번씩 돌려서 더 나은 축을 쪽을 고른다(`separationB > k_relativeTol * separationA + k_absoluteTol`).
2. 분리 거리가 하나라도 양수면(완전히 떨어진 축을 찾았으면) 충돌이 아니다 — 이게 **분리축 정리(Separating Axis Theorem)**의 핵심이다: 두 볼록 도형이 겹치지 않는다는 것은, 그 둘을 떼어놓는 축(변의 법선 방향)이 적어도 하나 존재한다는 것과 같다.
3. 충돌이면, 기준 변(reference face)에 상대 도형의 변 중 가장 많이 파고든 변(incident edge, `FindIncidentEdge`)을 찾고, 그 변을 기준 변의 양 옆 경계선으로 잘라낸다(`ClipSegmentToLine`, Sutherland–Hodgman 클리핑과 같은 방식) — 이렇게 하면 접촉점이 최대 2개로 정리된다.

`FeaturePair`(어느 변/꼭짓점에서 접촉이 생겼는지 식별하는 값)는 다음 프레임에도 "같은 접촉점"을 알아보기 위한 것으로, Arbiter의 워밍스타트(이전 임펄스 재사용)에 쓰인다.

---

## 3. Arbiter 반발력(임펄스) 계산

**코드 위치:** `include/box2d-lite/Arbiter.h`의 `ArbiterKey`(50), `Contact`(33) / `src/Arbiter.cpp`의 `PreStep`(83), `ApplyImpulse`(125)

### 3-1. 도형 쌍 단위로 바꾼 이유 — `ArbiterKey`
```cpp
struct ArbiterKey
{
	Body* body1; int shape1;
	Body* body2; int shape2;
};
```
원래는 `Body` 포인터 2개만으로 접촉을 구분했다. 그런데 캐릭터 하나가 원(머리)+삼각형(팔)+박스(몸통) 여러 도형으로 이루어지다 보니, **같은 캐릭터의 팔과 다리가 동시에 다른 물체에 닿는 상황**에서 "바디 쌍"만으로는 팔의 접촉과 다리의 접촉을 구분하지 못해 한쪽이 없어지는 문제가 있었다(실제로 겪은 문제, PPT 프로포절 단계에서 이미 예상했던 문제이기도 하다). 그래서 `shape1`/`shape2`(그 바디 안에서 몇 번째 도형인지)까지 키에 포함시켜 "도형 쌍" 단위로 바꿨다. `World::BroadPhase()`(`src/World.cpp`)도 바디 쌍 안에서 다시 도형 쌍까지 이중으로 순회하도록 바뀌었다.

### 3-2. `PreStep` — 매 스텝 시작 시 1회
```cpp
float kNormal = body1->invMass + body2->invMass;
kNormal += body1->invI * (Dot(r1,r1) - rn1*rn1) + body2->invI * (Dot(r2,r2) - rn2*rn2);
c->massNormal = 1.0f / kNormal;
```
`r1`, `r2`는 각 바디의 무게중심에서 접촉점까지의 벡터다. `massNormal`은 "접촉면 법선 방향으로 두 바디를 떼어놓는 데 필요한 유효 질량의 역수"로, 선형 질량(`invMass`)뿐 아니라 회전 관성(`invI`)까지 반영한다 — 접촉점이 무게중심에서 멀수록(`r`이 클수록) 같은 힘이라도 회전을 더 많이 일으키기 때문에, 밀어내는 데 드는 "효과적인 질량"이 달라진다. `bias`는 두 도형이 이미 깊게 파고들어 있을 때(`separation`이 많이 음수일 때) 그만큼 더 세게 밀어내서 서서히 겹침을 교정하는 위치 보정값이다(Baumgarte 안정화).

### 3-3. `ApplyImpulse` — 반복 솔버
```cpp
Vec2 dv = b2->velocity + Cross(b2->angularVelocity, c->r2) - b1->velocity - Cross(b1->angularVelocity, c->r1);
float vn = Dot(dv, c->normal);
float dPn = c->massNormal * (-vn + c->bias);
c->Pn = Max(Pn0 + dPn, 0.0f);
```
`dv`는 접촉점에서 두 바디의 "상대 속도"(회전 성분 `Cross(angularVelocity, r)`까지 포함)다. 이 상대 속도를 법선 방향으로 투영한 값(`vn`)이 0이 되도록(=서로 뚫고 들어가는 속도가 없어지도록) 필요한 임펄스(`dPn`)를 구해서 두 바디의 속도에 바로 더하고 뺀다(`invMass`, `invI` 비율대로). `Max(..., 0.0f)`로 클램프하는 이유는 임펄스가 "밀어내는" 방향으로만 작용해야지, 음수가 되어 서로 끌어당기면 안 되기 때문이다(접촉은 당기는 힘을 전달하지 않는다). 마찰(`Pt`, 접선 방향)도 같은 방식으로 계산하되, `friction * Pn`(쿨롱 마찰 모델: 마찰력은 수직항력에 비례)만큼만 허용하도록 클램프한다. `World::Step`(`src/World.cpp`)에서 이 `ApplyImpulse`를 `iterations`(10)번 반복하는데, 접촉이 여러 개 동시에 있을 때 한 번의 계산으로는 서로 영향을 주고받아 정확히 안 맞기 때문에 여러 번 반복해서 값을 수렴시킨다.

---

## 4. 캐릭터 구성 방법

**코드 위치:** `samples/Character.cpp`의 `BuildKirby` 등 6개 `Build*` 함수, `kCharacters[]` 등록표, `Character::BeginAim`(`samples/Character.cpp`)

```cpp
void BuildKirby(Body* b)
{
	b->BeginCompose();
	b->AddCircleShape(Vec2( 0.0f,   0.0f), 1.26f);
	b->AddCircleShape(Vec2(-1.32f,  0.45f), 0.19f);
	b->AddCircleShape(Vec2( 1.31f,  0.27f), 0.16f);
	b->AddCircleShape(Vec2(-0.81f, -1.20f), 0.15f);
	b->AddCircleShape(Vec2( 0.68f, -1.20f), 0.15f);
}
```
캐릭터 6종(`kirby`/`ace`/`punch`/`chiikawa`/`lupy`/`popcat`)은 전부 이렇게 원·삼각형·박스 몇 개를 그림 위에 겹쳐서 손으로 만든다. 그림에서 자동으로 충돌 모양을 추출하지 않는 이유는, 캐릭터 주변의 불꽃 이펙트 같은 "장식"까지 충돌 범위에 들어가면 안 보이는 허공에서 부딪히는 것처럼 보이기 때문이다(에이스의 불꽃 아우라가 대표 사례). 좌표는 이미지 중심을 원점으로, `scale = 1 / (이미지 높이 / 2)`로 변환해서 픽셀 위치를 직접 측정해 넣는다.

`kCharacters[]`(`Character.cpp`)는 "이름 문자열 + 낙하 속도 배율 + Build함수 포인터"를 한 줄로 묶은 등록표다. 캐릭터를 하나 추가하려면 `Build함수` 하나 + 이 표에 한 줄만 추가하면 되고, 다른 곳의 switch문을 고칠 필요가 없도록 설계했다 — 그래서 `CharacterKind`가 `enum`이 아니라 그냥 `int`(이 표의 인덱스)다.

`Character::BeginAim`이 매 턴 호출되며 `kCharacters[kind].buildShape(body)` → `body->EndCompose(mass)` 순서로 실제 `Body`에 도형을 올린다.

---

## 5. 특성(trait) 부여 효과

**코드 위치:** `samples/Character.h`의 `CharacterTrait` enum(20), `samples/Game.cpp`의 `PickRandomTrait`(59), 특성별 효과는 `Character.cpp`(159, 210, 252)와 `Game.cpp`(266~278, 350)에 흩어져 있다.

```cpp
enum CharacterTrait
{
	Trait_None,
	Trait_RapidDescent, Trait_RotationLock,
	Trait_Solidify, Trait_Heavy,
	Trait_Gust, Trait_Fog, Trait_Snow
};
```

`PickRandomTrait(season)`(`Game.cpp:59`)가 캐릭터를 뽑을 때마다 균등 확률로 하나를 고른다. `Trait_Snow`만 `season == Season_Winter`가 아니면 뽑기 풀에서 제외하는 분기가 있다(8번 항목 참고).

| 특성 | 적용 위치 | 효과 |
|---|---|---|
| 급강하 (`Trait_RapidDescent`) | `Character::Release`(210) | 드롭하는 순간 `velocity`를 곧장 `(0, -8)`로 세팅 — 자연 낙하보다 훨씬 빠르게 떨어뜨림 |
| 회전 고정 (`Trait_RotationLock`) | `Character::PostStep`(252) | 매 프레임 `angularVelocity = 0, torque = 0`으로 덮어써서 낙하 내내 자세 유지 |
| 굳히기 (`Trait_Solidify`) | `Game::ApplySolidify`(`Game.cpp`) | 정착하는 순간 그 프레임에 접촉 중이던 바디들과 핀 조인트를 접촉점마다 추가해 용접처럼 고정 |
| 중량화 (`Trait_Heavy`) | `Character::BeginAim`(159) | `invMass`, `invI`에 `0.2`를 곱해 질량·회전 반응성을 줄임(수치가 작을수록 "더 무거워서 잘 안 움직임") |
| 돌풍 (`Trait_Gust`) | `Game::Update`(266, 그 아래 힘 적용부) | 드롭 순간 `gustTimer` 세팅, 그 턴에 떨어지는 도형 1개에만 좌우 힘을 가함(`AddForce`) |
| 안개 (`Trait_Fog`) | `Game::Update`(272) + `main.cpp`의 `DrawFogOverlay` | `fogTimer` 세팅, 화면 전체에 반투명 레이어를 씌워 탑을 가림 |
| 겨울눈 (`Trait_Snow`) | `Game::Update`(275) | `snowTimer` 세팅 → 그동안 바닥 마찰이 낮아지고 눈 연출 재생(6번 항목 참고) |

**"중량화"가 왜 `invMass`를 줄이는 방식인가:** 질량을 직접 늘리면 `EndCompose`가 계산한 물리적으로 일관된 질량 분포가 깨진다. 대신 질량의 역수(`invMass`, `invI`)에 비율을 곱하면 "이 바디는 임펄스를 받아도 속도 변화가 적다"는 효과만 선택적으로 줄 수 있다(Arbiter의 모든 충돌 계산이 `invMass`/`invI`를 기준으로 하기 때문).

**특성이 플레이어 선택이 아닌 이유:** 전부 자유 선택이면 항상 제일 유리한 것만 쓰게 되어 단조로워진다. 확률로 뽑고, 리롤(`Game::RequestReroll`, 판당 2회)이라는 제한된 대응 수단만 주는 쪽을 택했다.

---

## 6. 계절 스테이지 전용 눈·바람

**코드 위치:** `samples/Stage.h`의 `StageSeason` enum, `samples/Game.cpp`의 `kStages[]`(스테이지별 계절 고정 배정, 26~32번째 줄 부근), 가을 바람은 `Game::Update`의 `Season_Autumn` 분기(290), 겨울눈은 `Trait_Snow` 처리(275, 309~314), 화면 연출은 `main.cpp`의 `DrawAutumnWindEffect`(452)·`DrawSnowEffect`(429)

```cpp
const StageDef kStages[] =
{
	{ "practice", kPracticePlatforms, 1, Season_Normal },
	{ "basic",    kBasicPlatforms,    1, Season_Normal },
	{ "pillar",   kPillarPlatforms,   1, Season_Autumn },
	{ "bridge",   kBridgePlatforms,   2, Season_Winter },
	{ "floors",   kFloorsPlatforms,   3, Season_Normal },
};
```
스테이지마다 계절이 고정 배정되어 있다(`pillar`=가을, `bridge`=겨울). 계절은 배경·발판 텍스처만 결정하고, 실제 "바람이 분다"/"눈이 온다"는 서로 다른 방식으로 동작한다.

**가을 — 스테이지에 묶인 지속 효과:**
```cpp
if (stage.GetSeason() == Season_Autumn)
{
	seasonWindPhase += dt;
	float wind = sinf(seasonWindPhase * kSeasonWindFrequency) * kSeasonWindForce;
	fallingCharacter->GetBody()->AddForce(Vec2(wind, 0.0f));
}
```
`sinf`로 좌우로 흔들리는 약한 힘을 **그 스테이지에 있는 내내** 떨어지고 있는 조각에 계속 가한다. 이미 쌓인 탑에는 영향을 주지 않도록 `turnManager.GetCurrent()`(이번 턴에 낙하 중인 캐릭터)에만 적용한다. `Trait_Gust`(한 턴만 터지는 돌풍)와 식이 비슷해 보이지만, 저건 "특성이 뽑혔을 때만" 터지고 이건 "그 스테이지에 있는 동안 항상" 켜져 있다는 점이 다르다 — 그래서 세기(`kSeasonWindForce=0.8`)도 돌풍(`kGustForce=2.0`)보다 약하게 잡았다.

**겨울눈 — 특성에 묶인 간헐적 효과:**
```cpp
if (dropped->GetTrait() == Trait_Snow)
	snowTimer = kSnowDuration;
...
float platformFriction = (snowTimer > 0.0f) ? kWinterPlatformFriction : kDefaultPlatformFriction;
```
처음에는 "겨울 스테이지는 항상 미끄럽다"로 만들었다가, **겨울눈이라는 캐릭터 특성이 뽑혀서 드롭됐을 때만 일시적으로 미끄러워지는 식**으로 바꿨다 — 계절 자체가 아니라 그 계절에서만 나올 수 있는 특성(`PickRandomTrait`가 `Season_Winter`가 아니면 `Trait_Snow`를 뽑기 풀에서 빼는 이유가 이것)이 터졌을 때 효과가 발동한다. `snowTimer`가 0보다 큰 동안만 바닥 마찰을 `kWinterPlatformFriction(0.08)`로 낮추고, `main.cpp`에서도 `game.IsSnowing()`이 참일 때만 `DrawSnowEffect`를 그린다. 화면 연출(`DrawSnowEffect`, `DrawAutumnWindEffect`)은 둘 다 카메라가 줌/팬 되는 월드 좌표가 아니라 **화면 픽셀 좌표**(ImGui 오버레이 드로우리스트)를 써서, 탑이 높아져 카메라가 움직여도 눈·낙엽이 항상 같은 자리에서 내리는 것처럼 보이게 한다.
