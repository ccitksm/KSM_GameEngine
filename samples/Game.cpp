#include "Game.h"

#include <math.h>

namespace
{
	const PlatformDef kPracticePlatforms[] = { { 0.0f, 0.0f, 12.0f, 1.0f, 0.0f } };
	const PlatformDef kBasicPlatforms[]    = { { 0.0f, 0.0f,  7.0f, 1.0f, 0.0f } };	// 기본 바닥을 더 넓게
	const PlatformDef kPillarPlatforms[]   = { { 0.0f, 0.0f,  2.0f, 1.0f, 0.0f } };	// 의도적으로 좁은 난이도 스테이지라 그대로 둠
	const PlatformDef kBridgePlatforms[]   =	// 두 개로 나뉜 바닥(다리) - 각 조각을 더 넓게
	{
		{ -2.5f, 0.0f, 3.5f, 1.0f, 0.0f },
		{  2.5f, 0.0f, 3.5f, 1.0f, 0.0f },
	};
	const PlatformDef kFloorsPlatforms[]   =	// 1층(넓은 바닥) + 2층(가운데를 덮는 좁은 턱) 구조
	{
		{ 0.0f, 0.0f,  10.0f, 1.0f, 0.0f },	// 1층: 전체 폭을 덮는 넓은 바닥
		{ 0.0f, 4.0f,   5.0f, 1.0f, 0.0f },	// 2층: 가운데에 떠 있는 좁은 발판, 양쪽은 그 아래 1층이 그대로 보임
	};

	// 스테이지마다 계절 고정 배정(PPT 요구사항): 기본 두 스테이지는 normal, 뒤로 갈수록 계절 효과 추가
	const StageDef kStages[] =
	{
		{ "practice", kPracticePlatforms, 1, Season_Normal },
		{ "basic",    kBasicPlatforms,    1, Season_Normal },
		{ "pillar",   kPillarPlatforms,   1, Season_Autumn },
		{ "bridge",   kBridgePlatforms,   2, Season_Winter },
		{ "floors",   kFloorsPlatforms,   2, Season_Normal },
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

	// 돌풍: 떨어지고 있는 도형 1개에만 적용(이미 쌓인 탑에는 영향 없음), 세기도 약하게
	const float kGustDuration = 0.4f;	// 돌풍 지속 시간
	const float kGustForce = 2.0f;		// 돌풍이 매 프레임 "떨어지는 도형 하나"에만 가하는 옆바람 세기
	const float kFogDuration = 2.5f;	// 안개 지속 시간

	// 가을 스테이지: Trait_Gust(한 턴만 터지는 돌풍 특성)보다 약하게, 스테이지 내내 좌우로 흔들리는 바람
	const float kSeasonWindForce = 0.8f;
	const float kSeasonWindFrequency = 1.6f;	// 흔들리는 빠르기(초당 위상 배수)

	// 가만히 있던 캐릭터가 다른 캐릭터에 맞았을 때 감지용(누적 법선 임펄스 기준, PPT 슬라이드18 방식)
	const float kCrossImpactImpulseThreshold = 0.3f;	// 이 미만은 그냥 얹혀있는 정도로 보고 무시
	const float kCrossImpactReferenceImpulse = 5.0f;	// 이 정도 임펄스면 충격 세기 1.0(최대)

	// 7개(없음 포함) 중 균등 선택 - PPT 슬라이드7 "매 턴 배치하는 캐릭터에 특성이 부여될 수 있음"
	CharacterTrait PickRandomTrait()
	{
		float r = Random(0.0f, (float)kCharacterTraitCount);
		int index = (int)r;
		if (index >= kCharacterTraitCount)
			index = kCharacterTraitCount - 1;
		return (CharacterTrait)index;
	}
}

Game::Game()
	: world(Vec2(0.0f, -3.5f), 10)	// 기본 중력(캐릭터별 낙하감 차이는 Body::gravityScale로 따로 둠, Character.cpp 참고)
	, characterCount(0)
	, aimingCharacter(NULL)
	, turnManager(kSettleSpeedEpsilon, kSettleHoldTime, kTurnTimeout)
	, stageIndex(0)
	, stageName("")
	, towerTopY(0.0f)
	, gameOver(false)
	, jointCount(0)
	, gustTimer(0.0f)
	, gustDirection(1.0f)
	, gustAmount(0.0f)
	, fogTimer(0.0f)
	, fogAmount(0.0f)
	, seasonWindPhase(0.0f)
	, rerollsLeft(kMaxRerolls)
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
	jointCount = 0;
	gustTimer = 0.0f;
	gustAmount = 0.0f;
	fogTimer = 0.0f;
	fogAmount = 0.0f;
	seasonWindPhase = 0.0f;
	bag.clear();
	queue.clear();
	rerollsLeft = kMaxRerolls;
	prevArbiterKeys.clear();

	const StageDef& def = kStages[stageIndex];
	stage.Load(def, world, platformBodies);
	stageName = def.name;

	towerTopY = stage.GetGroundTopY();

	SpawnAimingCharacter();
}

Vec2 Game::ComputeAimPosition() const
{
	float minX = stage.GetLeftBoundX() + kCharacterHalfWidth;
	float maxX = stage.GetRightBoundX() - kCharacterHalfWidth;
	float aimX = 0.5f * (minX + maxX);
	return Vec2(aimX, towerTopY + kAimHeightMargin);
}

CharacterKind Game::DrawFromBag()
{
	// 가방이 비면 종류별 1개씩 다시 채움(같은 캐릭터가 연속으로 나오는 횟수를 제한하는 핵심 규칙)
	if (bag.empty())
	{
		for (int i = 0; i < GetCharacterKindCount(); ++i)
			bag.push_back((CharacterKind)i);
	}

	int index = (int)Random(0.0f, (float)bag.size());
	if (index >= (int)bag.size())
		index = (int)bag.size() - 1;

	CharacterKind kind = bag[index];
	bag.erase(bag.begin() + index);
	return kind;
}

void Game::FillQueuePreview()
{
	while ((int)queue.size() < kQueuePreviewCount)
		queue.push_back(DrawFromBag());
}

CharacterKind Game::GetQueuePreview(int indexAhead) const
{
	if (indexAhead < 0 || indexAhead >= (int)queue.size())
		return 0;

	return queue[indexAhead];
}

void Game::SpawnAimingCharacter()
{
	if (characterCount >= kMaxCharacters)
		return;

	Character* character = characters + characterCount;
	Body* bodySlot = characterBodies + characterCount;

	FillQueuePreview();
	CharacterKind kind = queue.front();
	queue.pop_front();
	FillQueuePreview();

	CharacterTrait trait = PickRandomTrait();
	character->BeginAim(bodySlot, kind, trait, ComputeAimPosition(), kCharacterMass);

	characterPtrs.push_back(character);
	++characterCount;

	aimingCharacter = character;
}

void Game::RequestReroll()
{
	if (!aimingCharacter || rerollsLeft <= 0)
		return;

	bag.push_back(aimingCharacter->GetKind());	// 리롤로 버린 캐릭터는 가방에 다시 담음
	--rerollsLeft;

	FillQueuePreview();
	CharacterKind newKind = queue.front();
	queue.pop_front();
	FillQueuePreview();

	CharacterTrait newTrait = PickRandomTrait();
	aimingCharacter->BeginAim(aimingCharacter->GetBody(), newKind, newTrait, ComputeAimPosition(), kCharacterMass);
}

void Game::SwapWithQueue(int indexAhead)
{
	if (!aimingCharacter)
		return;

	if (indexAhead < 0 || indexAhead >= (int)queue.size())
		return;

	CharacterKind queuedKind = queue[indexAhead];
	queue[indexAhead] = aimingCharacter->GetKind();	// 지금 들고 있던 캐릭터는 그 자리로 들어가 대기열 순서만 맞바뀜(가방에 돌아가지 않음)

	CharacterTrait newTrait = PickRandomTrait();
	aimingCharacter->BeginAim(aimingCharacter->GetBody(), queuedKind, newTrait, ComputeAimPosition(), kCharacterMass);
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

			// 돌풍/안개(간섭): 이 특성을 뽑은 캐릭터를 드롭하면 항상 적용(플레이어가 켜고 끄는 게 아님)
			if (dropped->GetTrait() == Trait_Gust)
			{
				gustTimer = kGustDuration;
				gustDirection = (Random(0.0f, 1.0f) < 0.5f) ? -1.0f : 1.0f;
			}

			if (dropped->GetTrait() == Trait_Fog)
				fogTimer = kFogDuration;
		}
	}

	// 돌풍 발동 중이면 이번 턴에 "떨어지고 있는 도형 하나"에만 옆바람(이미 쌓인 탑에는 영향 없음)
	if (gustTimer > 0.0f)
	{
		Character* fallingCharacter = turnManager.GetCurrent();
		if (fallingCharacter && fallingCharacter->GetPhase() == CharacterPhase_Falling)
			fallingCharacter->GetBody()->AddForce(Vec2(gustDirection * kGustForce, 0.0f));

		gustTimer -= dt;
	}
	gustAmount = Clamp(gustTimer / kGustDuration, 0.0f, 1.0f);

	// 가을 스테이지: Trait_Gust처럼 한 턴만 터지는 게 아니라, 스테이지 내내 낙하 중인 조각에 약하게 계속 흔들림
	if (stage.GetSeason() == Season_Autumn)
	{
		seasonWindPhase += dt;

		Character* fallingCharacter = turnManager.GetCurrent();
		if (fallingCharacter && fallingCharacter->GetPhase() == CharacterPhase_Falling)
		{
			float wind = sinf(seasonWindPhase * kSeasonWindFrequency) * kSeasonWindForce;
			fallingCharacter->GetBody()->AddForce(Vec2(wind, 0.0f));
		}
	}

	if (fogTimer > 0.0f)
		fogTimer -= dt;
	fogAmount = Clamp(fogTimer / kFogDuration, 0.0f, 1.0f);

	for (size_t i = 0; i < characterPtrs.size(); ++i)
		characterPtrs[i]->BeginFrame();

	world.Step(dt);

	// 자기 속도 급변 감지(PostStep)보다 먼저 돌려야, 가만히 있다가 다른 캐릭터에 맞은 쪽도 이번 프레임에 반영됨
	DetectCrossCharacterImpacts();

	for (size_t i = 0; i < characterPtrs.size(); ++i)
	{
		Character* c = characterPtrs[i];
		c->PostStep(dt);

		if (c->WasJustImpacted())
		{
			frameEvents.maxImpactStrength = Max(frameEvents.maxImpactStrength, c->GetImpactStrength());
			frameEvents.impactSoundKinds.push_back(c->GetKind());
		}

		if (c->WasJustSoundStopped())
			frameEvents.stopImpactSound = true;
	}

	UpdateTowerHeight();

	if (!aimingCharacter)
	{
		TurnState beforeState = turnManager.GetState();
		Character* settlingCharacter = turnManager.GetCurrent();
		turnManager.Update(world, dt, stage.GetKillY());
		if (beforeState != TurnState_Settled && turnManager.GetState() == TurnState_Settled)
		{
			frameEvents.settled = true;

			// 굳히기(성질): 정착하는 순간 접촉 중인 블록들과 조인트로 연결
			if (settlingCharacter && settlingCharacter->GetTrait() == Trait_Solidify)
				ApplySolidify(settlingCharacter);
		}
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

Character* Game::FindCharacterByBody(Body* body) const
{
	for (size_t i = 0; i < characterPtrs.size(); ++i)
	{
		if (characterPtrs[i]->GetBody() == body)
			return characterPtrs[i];
	}

	return NULL;
}

// 이번 프레임에 새로 닿은 접촉(직전 프레임엔 없던 것)을 찾아서, 임펄스가 충분히 크면 관여된 캐릭터 양쪽 다
// TriggerImpact를 호출한다. 떨어지고 있는 쪽은 PostStep의 자기 속도 기반 감지로도 잡히지만, 가만히 있다가
// 다른 캐릭터에 맞은 쪽(자기 속도는 안 변함)은 이 방식으로만 잡힌다.
void Game::DetectCrossCharacterImpacts()
{
	std::set<ArbiterKey> currentKeys;

	for (std::map<ArbiterKey, Arbiter>::const_iterator it = world.arbiters.begin(); it != world.arbiters.end(); ++it)
	{
		const ArbiterKey& key = it->first;
		const Arbiter& arb = it->second;

		if (arb.numContacts <= 0)
			continue;

		currentKeys.insert(key);

		if (prevArbiterKeys.find(key) != prevArbiterKeys.end())
			continue;	// 이미 닿아있던 접촉, 새 접촉 아님

		float impulse = 0.0f;
		for (int i = 0; i < arb.numContacts; ++i)
			impulse = Max(impulse, Abs(arb.contacts[i].Pn));

		if (impulse < kCrossImpactImpulseThreshold)
			continue;

		float strength = Clamp(impulse / kCrossImpactReferenceImpulse, 0.0f, 1.0f);

		Character* c1 = FindCharacterByBody(key.body1);
		Character* c2 = FindCharacterByBody(key.body2);

		if (c1)
			c1->TriggerImpact(strength);
		if (c2)
			c2->TriggerImpact(strength);
	}

	prevArbiterKeys.swap(currentKeys);
}

void Game::ApplySolidify(Character* c)
{
	Body* targetBody = c->GetBody();

	for (std::map<ArbiterKey, Arbiter>::iterator it = world.arbiters.begin(); it != world.arbiters.end(); ++it)
	{
		Arbiter& arb = it->second;
		if (arb.numContacts <= 0)
			continue;

		Body* other = NULL;
		if (arb.body1 == targetBody)
			other = arb.body2;
		else if (arb.body2 == targetBody)
			other = arb.body1;
		else
			continue;

		// 접촉점마다 핀 조인트 하나씩 - 같은 바디 쌍에 2개가 걸리면 상대 회전까지 묶여서 용접처럼 동작
		for (int i = 0; i < arb.numContacts && jointCount < kMaxJoints; ++i)
		{
			Joint* joint = jointSlots + jointCount++;
			joint->Set(targetBody, other, arb.contacts[i].position);
			world.Add(joint);
		}
	}
}

CharacterTrait Game::GetAimingTrait() const
{
	return aimingCharacter ? aimingCharacter->GetTrait() : Trait_None;
}
