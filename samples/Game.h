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

	float moveAxis;
	float rotateAxis;
	bool dropPressed;
};

struct SoundImpactEvent
{
	Character* character;
	CharacterKind kind;
};

struct FrameEvents
{
	FrameEvents() : dropped(false), settled(false), gameOverNewlyTriggered(false), maxImpactStrength(0.0f) {}

	bool dropped;
	bool settled;
	bool gameOverNewlyTriggered;
	float maxImpactStrength;
	std::vector<SoundImpactEvent> impactSoundEvents;
	std::vector<Character*> stoppedSoundCharacters;
};

class Game
{
public:
	Game();

	void Init();
	void LoadStage(int stageIndex);
	void Update(float dt, const GameInput& input);

	World& GetWorld() { return world; }

	Body* GetPlatformBodies() { return platformBodies; }
	int GetPlatformBodyCount() const { return stage.GetPlatformCount(); }

	const std::vector<Character*>& GetCharacters() const { return characterPtrs; }

	float GetHeightScore() const { return towerTopY - stage.GetGroundTopY(); }
	bool IsGameOver() const { return gameOver; }
	const FrameEvents& GetFrameEvents() const { return frameEvents; }

	int GetStageIndex() const { return stageIndex; }
	const char* GetStageName() const { return stageName; }
	StageSeason GetSeason() const { return stage.GetSeason(); }

	bool IsSnowing() const { return snowTimer > 0.0f; }

	CharacterTrait GetAimingTrait() const;

	float GetFogAmount() const { return fogAmount; }
	float GetGustAmount() const { return gustAmount; }
	float GetGustDirection() const { return gustDirection; }

	void RequestReroll();
	int GetRerollsLeft() const { return rerollsLeft; }
	int GetQueuePreviewCount() const { return (int)queue.size(); }
	CharacterKind GetQueuePreview(int indexAhead) const;

private:
	void SpawnAimingCharacter();
	void UpdateTowerHeight();
	bool AnyCharacterFallen() const;
	void ApplySolidify(Character* c);
	Character* FindCharacterByBody(Body* body) const;
	void DetectCrossCharacterImpacts();

	Vec2 ComputeAimPosition() const;
	CharacterKind DrawFromBag();
	void FillQueuePreview();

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

	Joint jointSlots[kMaxJoints];
	int jointCount;

	float gustTimer;
	float gustDirection;
	float gustAmount;
	float fogTimer;
	float fogAmount;
	float seasonWindPhase;

	float snowTimer;

	std::vector<CharacterKind> bag;
	std::deque<CharacterKind> queue;
	int rerollsLeft;

	std::map<ArbiterKey, int> contactLastSeenFrame;
	int contactFrameCounter;
};

#endif
