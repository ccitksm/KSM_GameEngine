# ksm — Drop Box 작업 정리

원본 box2d-lite(`erincatto/box2d-lite`) 클론 대비 무엇을 추가·수정했는지, 폴더 구조가 왜 이렇게 나뉘는지, 각 파일이 무슨 역할을 하는지 정리한다.
비교 기준 커밋: `a01a27c` (Initial clean commit, 원본 그대로 받은 상태).

---

## 1. 기존 코드 대비 추가·수정 내역

### 1-1. 전혀 건드리지 않은 파일 (원본 그대로)

`git diff a01a27c`로 실제 확인한 결과, 아래는 변경량 0이다.

- `include/box2d-lite/Joint.h`, `include/box2d-lite/MathUtils.h`, `include/box2d-lite/World.h`
- `src/Joint.cpp`
- `samples/imgui_impl_glfw.cpp`, `samples/imgui_impl_glfw.h`, `samples/imgui_impl_opengl2.cpp`, `samples/imgui_impl_opengl2.h`
- `extern/` 전체(glad, glfw, imgui), `LICENSE`, `README.md`, `build.bat`/`build.sh` 등 저장소 메타 파일

조인트(스프링형 제약)와 ImGui-GLFW 연결부는 이번 과제에서 쓸 일이 없어서 원본 그대로 둔다.

### 1-2. 엔진 수정 (`include/`, `src/`) — "꼭 필요한 곳만"

사람 캐릭터를 네모·원·세모 여러 개로 조립하려면 엔진이 "바디 하나 = 사각형 하나"라는 원본 가정을 버려야 했다. 그래서 아래만 고쳤다.

| 파일 | 원본 | 변경 |
|---|---|---|
| `include/box2d-lite/Body.h` | 사각형 전용 필드(`width`, `mass`, `I`...)만 있음 | `ShapeType`/`Shape` 구조체 추가, `Body::shapes[5]` 배열 추가, `BeginCompose`~`EndCompose` API 추가 |
| `src/Body.cpp` | `Body::Set` 하나(사각형 질량·관성) | `SetCircle`/`SetTriangle` 추가, 다중 도형 합성(질량중심·평행축 관성 합산) 추가 |
| `include/box2d-lite/Arbiter.h` | `ArbiterKey`가 바디 포인터 2개만 비교 | `shape1`/`shape2` 필드 추가 — 바디 쌍이 아니라 "도형 쌍" 단위로 식별 |
| `src/Arbiter.cpp` | `Arbiter(Body*, Body*)` | `Arbiter(Body*, int, Body*, int)` — 도형 인덱스까지 받음 |
| `src/Collide.cpp` | 사각형 vs 사각형 SAT 하나뿐 | 임의 변 개수의 폴리곤 SAT(사각형·삼각형 겸용) + 원 vs 원 + 폴리곤 vs 원 공식 추가, 전체 재작성 |
| `src/World.cpp` | `BroadPhase`가 바디 쌍만 순회 | 바디 쌍 안에서 다시 "그 바디가 가진 도형 쌍"까지 2중 순회 |
| 루트 `CMakeLists.txt` | 없음 | MSVC `/utf-8` 옵션 1줄 추가(한글 주석이 코드페이지 때문에 깨지는 컴파일 에러 방지) |

### 1-3. `samples/` — 게임 로직은 전부 신규 파일

원본엔 없던 파일이다. 전부 이번에 새로 만들었다.

- `Game.h` / `Game.cpp`
- `Character.h` / `Character.cpp`
- `Stage.h` / `Stage.cpp`
- `TurnManager.h` / `TurnManager.cpp`

(`SimpleAI.h`/`.cpp`는 AI 대전 기능과 함께 만들었다가, 기능 자체를 빼기로 하면서 삭제했다.)

### 1-4. `samples/main.cpp` 교체

원본은 `Demo1`~`Demo9`(단일 박스, 진자, 피라미드, 다리, 도미노 등)를 숫자키로 돌려보는 데모 선택기였다. 지금은:

- 실제로 실행되는 코드는 `Game`을 호출하는 새 루프(좌우 이동/회전/드롭 입력 → `Game::Update` → `DrawBody`)로 교체.
- 원본 데모 코드는 지우지 않고 파일 맨 아래 `#if 0 ... #endif` 블록에 그대로 보존(비활성 상태로만 남김).

### 1-5. 문서 (코드 아님)

`CLAUDE.md`(프로젝트 규칙), `PHYSICS_FORMULAS.md`(공식 유도 노트) — 원본 box2d-lite에는 없던 설계 문서.

---

## 2. `src` / `samples` / `include`의 역할

```
include/ + src/   →  box2d-lite.lib   (물리 엔진 라이브러리. 게임을 전혀 모른다)
                          ↑ 링크
samples/          →  samples.exe      (그 라이브러리를 가져다 쓰는 Drop Box 게임)
```

- **`include/box2d-lite/*.h`**: 엔진의 **공개 선언부**. "이런 함수·구조체가 있다"는 명세만 있고 구현은 없다.
- **`src/*.cpp`**: `include/`의 선언을 실제로 구현. `src/CMakeLists.txt:15`의 `add_library(box2d-lite STATIC ...)`로 `box2d-lite.lib`라는 **정적 라이브러리**로 묶인다.
- **`samples/*`**: `samples/CMakeLists.txt:24`의 `target_link_libraries(samples PUBLIC box2d-lite ...)`로 위 라이브러리를 링크해서 쓰는 **별도의 실행파일**(`samples.exe`). 게임 로직(`Game`, `Character`, `Stage`, `TurnManager`)은 전부 여기 있다.

### 그럼 `include`가 빌드에 영향 안 준다는 게 무슨 뜻이었나 — 정정

지난 설명이 헷갈리게 나갔다. **`include/`의 헤더는 빌드에 당연히 영향을 준다.** 정확히는 이렇다.

- CMake가 실제로 **컴파일하는 단위는 `.cpp`뿐**이다. `.h` 파일 자체가 `.obj`로 직접 변환되는 단계는 없다 — 그래서 "직접 빌드되지 않는다"고 한 것.
- 하지만 `Body.cpp`가 `#include "box2d-lite/Body.h"`를 쓰면, 전처리기가 **`Body.h`의 내용을 그 자리에 그대로 붙여넣은 뒤** 컴파일한다. 즉 `Body.h`의 내용은 그걸 포함하는 모든 `.cpp` 안에 실제로 들어가서 함께 컴파일된다.
- 그래서 `Body.h`를 한 글자라도 고치면, 그걸 직접·간접으로 포함하는 `Body.cpp`, `Collide.cpp`, `World.cpp`, `Arbiter.cpp`, `Character.cpp`, `Game.cpp`, `main.cpp` 전부가 **다시 컴파일**된다. "빌드에 영향 없다"가 아니라 오히려 "한 군데만 고쳐도 광범위하게 재컴파일을 유발한다"가 맞는 설명이다.
- `src/CMakeLists.txt:8-13`의 `BOX2D_HEADER_FILES` 목록은 실제 컴파일 대상이 아니라, **Visual Studio 솔루션 탐색기에 헤더 파일을 보여주기 위한 장식**일 뿐이다.

**그럼 `include/`가 왜 따로 존재하나:**

1. **공개 범위 선언**: `src/CMakeLists.txt:16`의 `target_include_directories(box2d-lite PUBLIC ../include)` — 이 한 줄이 "이 라이브러리를 쓰는 외부 코드(`samples/`)는 `include/` 안의 헤더만 볼 수 있다"고 못 박는 것이다. `src/` 안의 `.cpp`들끼리만 아는 내부 구현(지역 함수 등)은 `samples/`가 절대 못 본다.
2. **선언과 구현의 분리**: `samples/`를 작성할 때는 `World.h`만 보면 `World`가 뭘 할 수 있는지 알 수 있고, `World.cpp`의 실제 적분·충돌 처리 코드를 몰라도 된다.
3. **재사용성**: `include/`+`src/`만 떼어내면 Drop Box가 아닌 다른 프로그램에도 그대로 가져다 쓸 수 있는 독립된 물리 엔진이 된다 — 이게 가능한 이유가 바로 "엔진이 게임 코드를 모르게" `include/`로 경계를 그어뒀기 때문이다.

---

## 3. 각 코드의 역할

### 엔진 (`include/box2d-lite/`, `src/`)

| 파일 | 역할 |
|---|---|
| `MathUtils.h` | `Vec2`, `Mat22` 등 기초 수학 자료형·연산자 |
| `Body.h` / `Body.cpp` | 바디(질량을 가진 물체) 하나의 상태(위치·속도·질량·관성) 정의. 도형 하나(`Set`/`SetCircle`/`SetTriangle`)나 여러 개(`BeginCompose`~`EndCompose`)를 조립 |
| `Joint.h` / `Joint.cpp` | 두 바디를 잇는 스프링형 제약. 이번 과제에서는 사용 안 함(원본 그대로) |
| `Collide.cpp` | 도형 두 개가 실제로 겹치는지 계산(SAT, 원-원, 원-폴리곤) → `Contact` 생성. `Collide()`가 도형 타입에 맞는 공식으로 분기 |
| `Arbiter.h` / `Arbiter.cpp` | "도형 쌍 하나"의 충돌 중재자: 접촉점을 들고 있다가 임펄스 계산·적용 |
| `World.h` / `World.cpp` | 시뮬레이션 전체 루프: 중력 적용 → `BroadPhase`로 모든 바디·도형 쌍의 `Arbiter` 갱신 → 임펄스 반복 → 위치 적분 |

세부 공식 유도는 `PHYSICS_FORMULAS.md`에 따로 정리되어 있다.

### 게임 (`samples/`)

| 파일 | 역할 |
|---|---|
| `main.cpp` | GLFW 창, OpenGL 초기화, 키 입력 polling, 렌더 루프. `Game`을 호출만 하고 게임 규칙은 모름. 도형별로 다르게 그리는 `DrawShape`도 여기 있음 |
| `Game.h` / `Game.cpp` | 게임 총괄: 스테이지 로드(`LoadStage`), 캐릭터 스폰, 조준/드롭 입력 처리, 턴 전환, 승패(낙사) 판정 |
| `Character.h` / `Character.cpp` | 캐릭터 한 명: 어떤 생김새(`CharacterKind` — Round/TriangleHead/Blocky)로 `Body`를 조립할지(`BuildRound` 등), 조준 중 이동·회전, 드롭 |
| `Stage.h` / `Stage.cpp` | 발판 배치를 `World`에 등록, 낙사선(`killY`)·조준 가능 범위 계산 |
| `TurnManager.h` / `TurnManager.cpp` | 지금 턴이 끝났는지 판정: 월드 전체(발판 제외)가 저속으로 일정 시간 유지되면 정착, 타임아웃되면 강제 종료 |
| `imgui_impl_glfw.*` / `imgui_impl_opengl2.*` | ImGui를 GLFW·OpenGL2에 연결하는 바인딩(원본 그대로, 안 건드림) |

### 도형·충돌 공식이 구체적으로 있는 위치

| 내용 | 파일 | 함수 |
|---|---|---|
| 사각형 꼭짓점·질량·관성 | `src/Body.cpp` | `Body::Set` |
| 원 질량·관성 (`I=½mr²`) | `src/Body.cpp` | `Body::SetCircle` |
| 삼각형 꼭짓점·질량·관성 (`I=m(b²/24+h²/18)`) | `src/Body.cpp` | `Body::SetTriangle` |
| 다중 도형 조립(머리+몸통 등) | `src/Body.cpp` | `BeginCompose`/`AddBoxShape`/`AddCircleShape`/`AddTriangleShape` |
| 합성 질량중심·평행축 관성 합산 | `src/Body.cpp` | `Body::EndCompose` |
| 폴리곤 vs 폴리곤 충돌(SAT+클리핑) | `src/Collide.cpp` | `FindMaxSeparation`, `FindIncidentEdge`, `CollidePolygons` |
| 원 vs 원 충돌 | `src/Collide.cpp` | `CollideCircles` |
| 폴리곤 vs 원 충돌 | `src/Collide.cpp` | `CollidePolygonAndCircle` |
| 어떤 공식을 쓸지 분기 | `src/Collide.cpp` | `Collide(...)` |
| 실제 캐릭터 3종 생김새 결정 | `samples/Character.cpp` | `BuildRound`, `BuildTriangleHead`, `BuildBlocky` |
| 캐릭터 생길 때 셋 중 뭘 쓸지 무작위 선택 | `samples/Game.cpp` | `PickRandomCharacterKind` |
