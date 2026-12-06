#include "Game.h"

#include <math.h>

namespace
{
	const PlatformDef kPracticePlatforms[] = { { 0.0f, 0.0f, 18.0f, 1.0f, 0.0f } };
	const PlatformDef kBasicPlatforms[]    = { { 0.0f, 0.0f, 18.0f, 1.0f, 0.0f } };
	const PlatformDef kPillarPlatforms[]   = { { 0.0f, 0.0f,  8.0f, 1.0f, 0.0f } };
	const PlatformDef kBridgePlatforms[]   =
	{
		{ -4.875f, 0.0f, 8.25f, 1.0f, 0.0f },
		{  4.875f, 0.0f, 8.25f, 1.0f, 0.0f },
	};
	const PlatformDef kFloorsPlatforms[]   =
	{
		{ 0.0f,  0.0f, 18.0f, 1.0f,  0.0f },
		{ -4.0f, 4.3f, 10.0f, 1.0f, -0.3f },
		{  4.0f, 4.3f, 10.0f, 1.0f,  0.3f },
	};

	const StageDef kStages[] =
	{
		{ "practice", kPracticePlatforms, 1, Season_Normal },
		{ "basic",    kBasicPlatforms,    1, Season_Normal },
		{ "pillar",   kPillarPlatforms,   1, Season_Autumn },
		{ "bridge",   kBridgePlatforms,   2, Season_Winter },
		{ "floors",   kFloorsPlatforms,   3, Season_Normal },
	};
	const int kStageCount = sizeof(kStages) / sizeof(kStages[0]);

	const float kCharacterHalfWidth = 1.8f;
	const float kCharacterMass = 1.0f;
	const float kAimHeightMargin = 4.0f;

	const float kAimMoveSpeed = 3.5f;
	const float kAimRotateSpeed = 1.2f;

	const float kSettleSpeedEpsilon = 0.05f;
	const float kSettleHoldTime = 0.5f;
	const float kTurnTimeout = 5.0f;

	const float kGustDuration = 0.4f;
	const float kGustForce = 2.0f;
	const float kFogDuration = 2.5f;
	const float kFogFadeInDuration = 0.3f;

	const float kSeasonWindForce = 0.8f;
	const float kSeasonWindFrequency = 1.6f;

	const float kDefaultPlatformFriction = 0.3f;
	const float kWinterPlatformFriction = 0.08f;
	const float kSnowDuration = 5.0f;

	const float kCrossImpactImpulseThreshold = 0.3f;
	const float kCrossImpactReferenceImpulse = 5.0f;
	const int kContactGraceFrames = 10;

	CharacterTrait PickRandomTrait(StageSeason season)
	{
		int count = (season == Season_Winter) ? kCharacterTraitCount : (kCharacterTraitCount - 1);
		float r = Random(0.0f, (float)count);
		int index = (int)r;
		if (index >= count)
			index = count - 1;
		return (CharacterTrait)index;
	}
}

Game::Game()
	: world(Vec2(0.0f, -1.9f), 10)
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
	, snowTimer(0.0f)
	, rerollsLeft(kMaxRerolls)
	, contactFrameCounter(0)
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
	snowTimer = 0.0f;
	bag.clear();
	queue.clear();
	rerollsLeft = kMaxRerolls;
	contactLastSeenFrame.clear();
	contactFrameCounter = 0;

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

	float baseY = Max(towerTopY, stage.GetHighestPlatformTopY());
	return Vec2(aimX, baseY + kAimHeightMargin);
}

CharacterKind Game::DrawFromBag()
{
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

	CharacterTrait trait = PickRandomTrait(stage.GetSeason());
	character->BeginAim(bodySlot, kind, trait, ComputeAimPosition(), kCharacterMass);

	characterPtrs.push_back(character);
	++characterCount;

	aimingCharacter = character;
}

void Game::RequestReroll()
{
	if (!aimingCharacter || rerollsLeft <= 0)
		return;

	bag.push_back(aimingCharacter->GetKind());
	--rerollsLeft;

	FillQueuePreview();
	CharacterKind newKind = queue.front();
	queue.pop_front();
	FillQueuePreview();

	CharacterTrait newTrait = PickRandomTrait(stage.GetSeason());
	aimingCharacter->BeginAim(aimingCharacter->GetBody(), newKind, newTrait, ComputeAimPosition(), kCharacterMass);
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

			if (dropped->GetTrait() == Trait_Gust)
			{
				gustTimer = kGustDuration;
				gustDirection = (Random(0.0f, 1.0f) < 0.5f) ? -1.0f : 1.0f;
			}

			if (dropped->GetTrait() == Trait_Fog)
				fogTimer = kFogDuration;

			if (dropped->GetTrait() == Trait_Snow)
				snowTimer = kSnowDuration;
		}
	}

	if (gustTimer > 0.0f)
	{
		Character* fallingCharacter = turnManager.GetCurrent();
		if (fallingCharacter && fallingCharacter->GetPhase() == CharacterPhase_Falling)
			fallingCharacter->GetBody()->AddForce(Vec2(gustDirection * kGustForce, 0.0f));

		gustTimer -= dt;
	}
	gustAmount = Clamp(gustTimer / kGustDuration, 0.0f, 1.0f);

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

	float fogElapsed = kFogDuration - fogTimer;
	float fogFadeIn = Clamp(fogElapsed / kFogFadeInDuration, 0.0f, 1.0f);
	fogAmount = Clamp(fogTimer / kFogDuration, 0.0f, 1.0f) * fogFadeIn;

	if (snowTimer > 0.0f)
		snowTimer -= dt;

	float platformFriction = (snowTimer > 0.0f) ? kWinterPlatformFriction : kDefaultPlatformFriction;
	for (int i = 0; i < stage.GetPlatformCount(); ++i)
		platformBodies[i].friction = platformFriction;

	for (size_t i = 0; i < characterPtrs.size(); ++i)
		characterPtrs[i]->BeginFrame();

	world.Step(dt);

	DetectCrossCharacterImpacts();

	for (size_t i = 0; i < characterPtrs.size(); ++i)
	{
		Character* c = characterPtrs[i];
		c->PostStep(dt);

		if (c->WasJustImpacted())
		{
			frameEvents.maxImpactStrength = Max(frameEvents.maxImpactStrength, c->GetImpactStrength());
			SoundImpactEvent e = { c, c->GetKind() };
			frameEvents.impactSoundEvents.push_back(e);
		}

		if (c->WasJustSoundStopped())
			frameEvents.stoppedSoundCharacters.push_back(c);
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

			if (settlingCharacter && settlingCharacter->GetTrait() == Trait_Solidify)
				ApplySolidify(settlingCharacter);
		}
	}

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

void Game::DetectCrossCharacterImpacts()
{
	++contactFrameCounter;

	for (std::map<ArbiterKey, Arbiter>::const_iterator it = world.arbiters.begin(); it != world.arbiters.end(); ++it)
	{
		const ArbiterKey& key = it->first;
		const Arbiter& arb = it->second;

		if (arb.numContacts <= 0)
			continue;

		std::map<ArbiterKey, int>::iterator seenIt = contactLastSeenFrame.find(key);
		bool recentlySeen = seenIt != contactLastSeenFrame.end() && (contactFrameCounter - seenIt->second) <= kContactGraceFrames;

		if (seenIt != contactLastSeenFrame.end())
			seenIt->second = contactFrameCounter;
		else
			contactLastSeenFrame.insert(std::make_pair(key, contactFrameCounter));

		if (recentlySeen)
			continue;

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
