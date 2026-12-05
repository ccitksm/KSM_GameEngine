#include "Stage.h"

#include "box2d-lite/Body.h"
#include "box2d-lite/World.h"

namespace
{
	const float kNormalPlatformFriction = 0.3f;
	const float kWinterPlatformFriction = 0.08f;	// 겨울: 바닥만 미끄럽게(캐릭터 쪽 마찰은 그대로 둠)
}

Stage::Stage()
	: killY(0.0f)
	, groundTopY(0.0f)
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

	float platformFriction = (season == Season_Winter) ? kWinterPlatformFriction : kNormalPlatformFriction;

	float lowestTop = FLT_MAX;
	float leftmost = FLT_MAX;
	float rightmost = -FLT_MAX;

	for (int i = 0; i < def.platformCount; ++i)
	{
		const PlatformDef& p = def.platforms[i];
		Body* body = platformBodySlots + i;

		body->Set(Vec2(p.w, p.h), FLT_MAX);
		body->position.Set(p.x, p.y);
		body->rotation = p.angle;
		body->friction = platformFriction;
		world.Add(body);

		float top = p.y + 0.5f * p.h;
		if (top < lowestTop)
			lowestTop = top;

		float left = p.x - 0.5f * p.w;
		float right = p.x + 0.5f * p.w;
		if (left < leftmost)
			leftmost = left;
		if (right > rightmost)
			rightmost = right;
	}

	groundTopY = lowestTop;
	leftBoundX = leftmost;
	rightBoundX = rightmost;

	killY = lowestTop - 3.0f;
}
