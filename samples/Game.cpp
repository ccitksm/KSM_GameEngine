#include "Game.h"

namespace
{
	const PlatformDef kPracticePlatforms[] = { { 0.0f, 0.0f, 12.0f, 1.0f, 0.0f } };
	const PlatformDef kBasicPlatforms[]    = { { 0.0f, 0.0f,  4.0f, 1.0f, 0.0f } };
	const PlatformDef kPillarPlatforms[]   = { { 0.0f, 0.0f,  2.0f, 1.0f, 0.0f } };
	const PlatformDef kBridgePlatforms[]   =
	{
		{ -2.0f, 0.0f, 2.5f, 1.0f, 0.0f },
		{  2.0f, 0.0f, 2.5f, 1.0f, 0.0f },
	};

	const StageDef kStages[] =
	{
		{ "practice", kPracticePlatforms, 1 },
		{ "basic",    kBasicPlatforms,    1 },
		{ "pillar",   kPillarPlatforms,   1 },
		{ "bridge",   kBridgePlatforms,   2 },
	};
	const int kStageCount = sizeof(kStages) / sizeof(kStages[0]);

	const float kCharacterHalfWidth = 0.5f;	// 조준 범위 계산용 참고치
	const float kCharacterMass = 1.0f;
	const float kAimHeightMargin = 4.0f;	// 현재 탑 꼭대기보다 이만큼 위에서 조준 시작

	const float kAimMoveSpeed = 3.5f;		// 초당 이동 거리
	const float kAimRotateSpeed = 1.2f;	// 초당 회전 라디안

	const float kSettleSpeedEpsilon = 0.05f;
	const float kSettleHoldTime = 0.5f;
	const float kTurnTimeout = 5.0f;

	CharacterKind PickRandomCharacterKind()
	{
		float r = Random(0.0f, (float)kCharacterKindCount);
		int index = (int)r;
		if (index >= kCharacterKindCount)
			index = kCharacterKindCount - 1;
		return (CharacterKind)index;
	}
}

Game::Game()
	: world(Vec2(0.0f, -3.5f), 10)
	, characterCount(0)
	, aimingCharacter(NULL)
	, turnManager(kSettleSpeedEpsilon, kSettleHoldTime, kTurnTimeout)
	, stageIndex(0)
	, stageName("")
	, towerTopY(0.0f)
	, gameOver(false)
{
}

void Game::Init()
{
	LoadStage(stageIndex);
}

void Game::LoadStage(int index)
{
	stageIndex = index < 0 ? 0 : (index >= kStageCount ? kStageCount - 1 : index);

	world.Clear();
	characterCount = 0;
	characterPtrs.clear();
	aimingCharacter = NULL;
	gameOver = false;

	const StageDef& def = kStages[stageIndex];
	stage.Load(def, world, platformBodies);
	stageName = def.name;

	towerTopY = stage.GetGroundTopY();

	SpawnAimingCharacter();
}

void Game::SpawnAimingCharacter()
{
	if (characterCount >= kMaxCharacters)
		return;

	Character* character = characters + characterCount;
	Body* bodySlot = characterBodies + characterCount;

	float minX = stage.GetLeftBoundX() + kCharacterHalfWidth;
	float maxX = stage.GetRightBoundX() - kCharacterHalfWidth;
	float aimX = 0.5f * (minX + maxX);

	CharacterKind kind = PickRandomCharacterKind();
	Vec2 aimPosition(aimX, towerTopY + kAimHeightMargin);
	character->BeginAim(bodySlot, kind, aimPosition, kCharacterMass);

	characterPtrs.push_back(character);
	++characterCount;

	aimingCharacter = character;
}

void Game::UpdateTowerHeight()
{
	float top = stage.GetGroundTopY();

	for (size_t i = 0; i < characterPtrs.size(); ++i)
	{
		Character* c = characterPtrs[i];
		if (c->GetPhase() != CharacterPhase_Falling)
			continue;
		if (c->IsFallen(stage.GetKillY()))
			continue;

		Body* b = c->GetBody();
		float top_i = b->position.y + 0.5f * b->width.y;
		if (top_i > top)
			top = top_i;
	}

	towerTopY = top;
}

bool Game::AnyCharacterFallen() const
{
	for (size_t i = 0; i < characterPtrs.size(); ++i)
	{
		if (characterPtrs[i]->GetPhase() == CharacterPhase_Falling &&
			characterPtrs[i]->IsFallen(stage.GetKillY()))
		{
			return true;
		}
	}

	return false;
}

void Game::Update(float dt, const GameInput& input)
{
	frameEvents = FrameEvents();

	if (gameOver)
		return;

	// 조준 중: 중력 영향 없이 좌우 이동·회전만 반영하다가 드롭하면 World에 등록
	if (aimingCharacter)
	{
		float minX = stage.GetLeftBoundX() + kCharacterHalfWidth;
		float maxX = stage.GetRightBoundX() - kCharacterHalfWidth;

		aimingCharacter->MoveHorizontal(input.moveAxis * kAimMoveSpeed * dt, minX, maxX);
		aimingCharacter->Rotate(input.rotateAxis * kAimRotateSpeed * dt);

		if (input.dropPressed)
		{
			Character* dropped = aimingCharacter;
			aimingCharacter = NULL;
			dropped->Release(world);
			turnManager.StartTurn(dropped);
			frameEvents.dropped = true;
		}
	}

	world.Step(dt);

	for (size_t i = 0; i < characterPtrs.size(); ++i)
	{
		Character* c = characterPtrs[i];
		c->PostStep(dt);
		if (c->WasJustImpacted())
			frameEvents.maxImpactStrength = Max(frameEvents.maxImpactStrength, c->GetImpactStrength());
	}

	UpdateTowerHeight();

	if (!aimingCharacter)
	{
		TurnState beforeState = turnManager.GetState();
		turnManager.Update(world, dt, stage.GetKillY());
		if (beforeState != TurnState_Settled && turnManager.GetState() == TurnState_Settled)
			frameEvents.settled = true;
	}

	// 캐릭터 떨어지면 게임 종료(높이 점수는 그 직전 값에서 고정)
	if (AnyCharacterFallen())
	{
		gameOver = true;
		frameEvents.gameOverNewlyTriggered = true;
		return;
	}

	if (!aimingCharacter && turnManager.IsTurnOver())
	{
		SpawnAimingCharacter();
	}
}
