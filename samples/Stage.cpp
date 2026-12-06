#include "Stage.h"

#include <math.h>

#include "box2d-lite/Body.h"
#include "box2d-lite/World.h"
#include "box2d-lite/MathUtils.h"

namespace
{
	const float kNormalPlatformFriction = 0.3f;
}

Stage::Stage()
	: killY(0.0f)
	, groundTopY(0.0f)
	, highestPlatformTopY(0.0f)
	, leftBoundX(0.0f)
	, rightBoundX(0.0f)
	, platformCount(0)
	, season(Season_Normal)
{
}

void Stage::Load(const StageDef& def, World& world, Body* platformBodySlots)
{
	platformCount = def.platformCount;
	season = def.season;

	float lowestTop = FLT_MAX;
	float highestTop = -FLT_MAX;
	float leftmost = FLT_MAX;
	float rightmost = -FLT_MAX;

	for (int i = 0; i < def.platformCount; ++i)
	{
		const PlatformDef& p = def.platforms[i];
		Body* body = platformBodySlots + i;

		body->Set(Vec2(p.w, p.h), FLT_MAX);
		body->position.Set(p.x, p.y);
		body->rotation = p.angle;
		body->friction = kNormalPlatformFriction;
		world.Add(body);

		float halfExtentY = 0.5f * p.w * Abs(sinf(p.angle)) + 0.5f * p.h * Abs(cosf(p.angle));
		float halfExtentX = 0.5f * p.w * Abs(cosf(p.angle)) + 0.5f * p.h * Abs(sinf(p.angle));

		float top = p.y + halfExtentY;
		if (top < lowestTop)
			lowestTop = top;
		if (top > highestTop)
			highestTop = top;

		float left = p.x - halfExtentX;
		float right = p.x + halfExtentX;
		if (left < leftmost)
			leftmost = left;
		if (right > rightmost)
			rightmost = right;
	}

	groundTopY = lowestTop;
	highestPlatformTopY = highestTop;
	leftBoundX = leftmost;
	rightBoundX = rightmost;

	killY = lowestTop - 3.0f;
}
