#include "TurnManager.h"

#include "Character.h"
#include "box2d-lite/Body.h"
#include "box2d-lite/World.h"

TurnManager::TurnManager(float settleSpeedEpsilon, float settleHoldTime, float timeoutDuration)
	: current(NULL)
	, state(TurnState_Settled)
	, settleSpeedEpsilon(settleSpeedEpsilon)
	, settleHoldTime(settleHoldTime)
	, timeoutDuration(timeoutDuration)
	, settleTimer(0.0f)
	, elapsedTime(0.0f)
{
}

void TurnManager::StartTurn(Character* character)
{
	current = character;
	state = TurnState_Falling;
	settleTimer = 0.0f;
	elapsedTime = 0.0f;
}

bool TurnManager::IsWorldSettled(World& world) const
{
	for (size_t i = 0; i < world.bodies.size(); ++i)
	{
		Body* b = world.bodies[i];

		if (b->invMass == 0.0f)
			continue;	// 발판 같은 정적 바디는 판정에서 제외

		if (b->velocity.Length() >= settleSpeedEpsilon || Abs(b->angularVelocity) >= settleSpeedEpsilon)
			return false;
	}

	return true;
}

void TurnManager::Update(World& world, float dt, float killY)
{
	if (!current || state != TurnState_Falling)
		return;

	elapsedTime += dt;

	if (current->IsFallen(killY))
	{
		state = TurnState_Lost;
		return;
	}

	if (IsWorldSettled(world))
	{
		settleTimer += dt;
		if (settleTimer >= settleHoldTime)
		{
			state = TurnState_Settled;
			return;
		}
	}
	else
	{
		settleTimer = 0.0f;
	}

	if (elapsedTime >= timeoutDuration)
	{
		state = TurnState_TimedOut;
	}
}
