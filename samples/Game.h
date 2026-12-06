#ifndef GAME_H
#define GAME_H

#include <vector>
#include <deque>
#include <map>

#include "box2d-lite/World.h"
#include "box2d-lite/Body.h"
#include "box2d-lite/Joint.h"
#include "box2d-lite/Arbiter.h"

#include "Character.h"
#include "Stage.h"
#include "TurnManager.h"

struct GameInput
{
	GameInput() : moveAxis(0.0f), rotateAxis(0.0f), dropPressed(false) {}

	float moveAxis;	// -1(좌) ~ +1(우)
	float rotateAxis;	// -1(반시계) ~ +1(시계)
	bool dropPressed;
};

// 누가(캐릭터 식별자) 부딪혔는지까지 같이 들고 있어야, main.cpp가 그 캐릭터 전용 사운드 채널 핸들을
// Character::SetSoundHandle로 저장해뒀다가 나중에 그 캐릭터만 콕 집어 멈출 수 있다(Sound.cpp의 다중 채널 참고).
struct SoundImpactEvent
{
	Character* character;
	CharacterKind kind;
};

// 사운드 재생·화면 흔들림처럼 "이번 프레임에 뭔가 일어났는지"만 알면 되는 연출 트리거용 1프레임짜리 이벤트 모음
struct FrameEvents
{
	FrameEvents() : dropped(false), settled(false), gameOverNewlyTriggered(false), maxImpactStrength(0.0f) {}

	bool dropped;					// 이번 프레임에 캐릭터를 드롭함
	bool settled;					// 이번 프레임에 턴이 조용히 정착되며 끝남
	bool gameOverNewlyTriggered;	// 이번 프레임에 처음으로 게임오버됨
	float maxImpactStrength;		// 이번 프레임 캐릭터들 중 가장 강한 착지 충격(0~1)
	std::vector<SoundImpactEvent> impactSoundEvents;	// 이번 프레임에 땅·다른 캐릭터와 부딪힌 캐릭터들(각자 소리 재생용, 루프로 재생 시작)
	std::vector<Character*> stoppedSoundCharacters;	// 이번 프레임에 3초 기준시간이 지나 사운드를 끊어야 하는 캐릭터들
};

class Game
{
public:
	Game();

	void Init();	// 현재 스테이지를 다시 로드
	void LoadStage(int stageIndex);	// 스테이지를 바꿔서 로드
	void Update(float dt, const GameInput& input);	// 한 프레임 진행: 조준 입력 반영 -> 물리 스텝 -> 턴/낙사 판정

	World& GetWorld() { return world; }

	Body* GetPlatformBodies() { return platformBodies; }
	int GetPlatformBodyCount() const { return stage.GetPlatformCount(); }

	const std::vector<Character*>& GetCharacters() const { return characterPtrs; }

	float GetHeightScore() const { return towerTopY - stage.GetGroundTopY(); }
	bool IsGameOver() const { return gameOver; }
	const FrameEvents& GetFrameEvents() const { return frameEvents; }

	int GetStageIndex() const { return stageIndex; }
	const char* GetStageName() const { return stageName; }
	StageSeason GetSeason() const { return stage.GetSeason(); }	// 배경·바닥 텍스처, 눈 연출 등 렌더링 쪽에서 참조

	// 겨울눈(간섭 특성)을 뽑은 캐릭터를 드롭하면 그 순간부터 잠깐 "눈이 오는 상태"가 켜진다(스테이지 계절과 무관).
	// 눈이 오는 동안에만 바닥이 미끄럽고(마찰 감소) 화면에 눈 연출이 나온다.
	bool IsSnowing() const { return snowTimer > 0.0f; }

	// 조준 중인 캐릭터에 뽑힌 특성(플레이어가 켜고 끄는 게 아니라 드롭하면 항상 적용됨, 조준 중인 캐릭터 없으면 Trait_None)
	CharacterTrait GetAimingTrait() const;

	// 돌풍·안개는 캐릭터 특성이 아니라 맵 환경 효과로 보여줌(배경 이펙트용 0~1 세기 + 돌풍 방향)
	float GetFogAmount() const { return fogAmount; }
	float GetGustAmount() const { return gustAmount; }
	float GetGustDirection() const { return gustDirection; }

	// PPT 슬라이드6 "가방/대기열/리롤" - 대기열은 미리보기 전용(교체 불가), 유일한 개입 수단은 리롤뿐
	void RequestReroll();	// 조준 중인 캐릭터를 가방에 되돌리고 대기열에서 다음을 뽑음, 리롤 횟수 소진 시 무시
	int GetRerollsLeft() const { return rerollsLeft; }
	int GetQueuePreviewCount() const { return (int)queue.size(); }
	CharacterKind GetQueuePreview(int indexAhead) const;	// 0=다음, 1=다다음 ... (보여주기만, 교체 불가)

private:
	void SpawnAimingCharacter();	// 다음 캐릭터를 조준 상태로 생성
	void UpdateTowerHeight();	// 현재 탑 높이(towerTopY) 갱신
	bool AnyCharacterFallen() const;	// 캐릭터 중 하나라도 killY 아래로 떨어졌는지
	void ApplySolidify(Character* c);	// 굳히기: 접촉 중인 바디들과 조인트 2개씩 연결해 용접 근사
	Character* FindCharacterByBody(Body* body) const;	// 역참조: 바디로 그 바디를 쓰는 캐릭터 찾기
	void DetectCrossCharacterImpacts();	// 이번 프레임에 새로 생긴 접촉 중 캐릭터가 관여된 것들을 찾아 양쪽 다 TriggerImpact

	Vec2 ComputeAimPosition() const;	// 조준 시작 위치(좌우 중앙, 탑 꼭대기 + 여유높이)
	CharacterKind DrawFromBag();		// 가방에서 랜덤으로 하나 뽑아 제거, 비어있으면 종류별 1개씩 리필 후 뽑음
	void FillQueuePreview();			// 대기열이 미리보기 개수 이상 되도록 가방에서 계속 뽑아 채움

	static const int kMaxCharacters = 200;
	static const int kMaxPlatforms = 8;
	static const int kMaxJoints = 800;
	static const int kQueuePreviewCount = 3;
	static const int kMaxRerolls = 2;

	World world;

	Body platformBodies[kMaxPlatforms];
	Body characterBodies[kMaxCharacters];
	Character characters[kMaxCharacters];
	int characterCount;

	std::vector<Character*> characterPtrs;
	Character* aimingCharacter;

	Stage stage;
	TurnManager turnManager;

	int stageIndex;
	const char* stageName;

	float towerTopY;
	bool gameOver;

	FrameEvents frameEvents;

	Joint jointSlots[kMaxJoints];	// 굳히기 특성용 조인트 풀
	int jointCount;

	float gustTimer;
	float gustDirection;
	float gustAmount;
	float fogTimer;
	float fogAmount;
	float seasonWindPhase;	// 가을 스테이지: 낙하 중인 조각에 계속 가하는 좌우 바람의 위상(시간 누적)

	float snowTimer;	// 겨울눈 특성이 터지면 kSnowDuration으로 세팅, 0 초과인 동안만 "눈 오는 상태"

	std::vector<CharacterKind> bag;	// 가방: 아직 대기열에 편입되지 않은 캐릭터 풀
	std::deque<CharacterKind> queue;	// 대기열: 앞(index 0)부터 순서대로 소비
	int rerollsLeft;

	// 접촉 쌍(ArbiterKey)별로 마지막으로 본 프레임 번호 - 단순히 "직전 프레임에 없었으면 새 접촉"으로 보면,
	// 계속 맞닿아 쉬고 있는 와중에 접촉이 단 한 프레임만 미세하게 끊겼다 다시 잡혀도(box2d-lite 특성상 흔함)
	// "새 충돌"로 오인해서 쉬지 않고 소리가 계속 울리는 문제가 있었다. 그래서 "최근 kContactGraceFrames 이내에
	// 본 적 있으면 새 접촉 아님"으로 유예를 둬서, 진짜로 한참 떨어져 있다가 다시 부딪힌 경우만 새 충돌로 본다.
	std::map<ArbiterKey, int> contactLastSeenFrame;
	int contactFrameCounter;
};

#endif
