#ifndef GAME_H
#define GAME_H

#include <vector>

#include "box2d-lite/World.h"
#include "box2d-lite/Body.h"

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

// 사운드 재생·화면 흔들림처럼 "이번 프레임에 뭔가 일어났는지"만 알면 되는 연출 트리거용 1프레임짜리 이벤트 모음
struct FrameEvents
{
	FrameEvents() : dropped(false), settled(false), gameOverNewlyTriggered(false), maxImpactStrength(0.0f) {}

	bool dropped;					// 이번 프레임에 캐릭터를 드롭함
	bool settled;					// 이번 프레임에 턴이 조용히 정착되며 끝남
	bool gameOverNewlyTriggered;	// 이번 프레임에 처음으로 게임오버됨
	float maxImpactStrength;		// 이번 프레임 캐릭터들 중 가장 강한 착지 충격(0~1)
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

private:
	void SpawnAimingCharacter();	// 다음 캐릭터를 조준 상태로 생성
	void UpdateTowerHeight();	// 현재 탑 높이(towerTopY) 갱신
	bool AnyCharacterFallen() const;	// 캐릭터 중 하나라도 killY 아래로 떨어졌는지

	static const int kMaxCharacters = 200;
	static const int kMaxPlatforms = 8;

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
};

#endif
