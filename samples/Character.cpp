#include "Character.h"

#include <vector>

#include "box2d-lite/World.h"
#include "Image.h"
#include "CollisionFit.h"
#include "Assets.h"

namespace
{
	const float kSpriteTargetHeight = 1.3f;		// 이미지 기반 충돌체의 목표 세로 크기(절차적 도형과 비슷한 스케일)
	const int kAlphaThreshold = 16;				// 이 값 이상 알파면 "불투명"으로 간주

	const float kImpactVelocityThreshold = 0.8f;	// 이 이상으로 떨어지고 있어야 "착지 충격" 후보
	const float kImpactDeltaThreshold = 0.5f;		// 한 프레임 사이 속도가 이만큼 급변해야 충돌로 간주
	const float kImpactReferenceSpeed = 6.0f;		// 이 속도로 떨어지면 impactStrength=1(최대)
	const float kSquashDuration = 0.35f;			// 통통 튕기는 연출 지속 시간
	const float kSquashStrength = 0.35f;			// 스쿼시 최대 변형량(비율)

	// CharacterKind별로 이미지에서 뽑은 볼록껍질을 한 번만 계산해 재사용
	struct SpriteHullCache
	{
		SpriteHullCache() : attempted(false), valid(false) {}
		bool attempted;
		bool valid;
		std::vector<Vec2> verts;
	};

	SpriteHullCache g_hullCache[kCharacterKindCount];

	// assets/characters/*.png가 있으면 알파 실루엣으로 충돌 도형을 만들고, 없으면 false를 돌려줘서 절차적 도형으로 폴백시킨다
	bool TryBuildFromSprite(Body* b, CharacterKind kind)
	{
		int index = (int)kind;
		SpriteHullCache& cache = g_hullCache[index];

		if (!cache.attempted)
		{
			cache.attempted = true;
			cache.valid = false;

			ImageData img;
			if (LoadImageRGBA(Assets::GetCharacterImagePath(kind), img))
			{
				Vec2 worldSize;
				if (BuildConvexHullFromAlpha(img, kAlphaThreshold, Shape::kMaxPolyVerts, kSpriteTargetHeight, cache.verts, worldSize))
					cache.valid = true;

				FreeImage(img);
			}
		}

		if (!cache.valid)
			return false;

		b->BeginCompose();
		b->AddPolygonShape(&cache.verts[0], (int)cache.verts.size());
		return true;
	}

	// 기준 단위: 캐릭터 폭 1.0, 높이 약 1.3

	// 네모 몸통 + 둥근 머리
	void BuildRound(Body* b)
	{
		b->BeginCompose();
		b->AddBoxShape(Vec2(0.0f, 0.0f), 0.0f, Vec2(1.0f, 0.8f));
		b->AddCircleShape(Vec2(0.0f, 0.65f), 0.3f);
	}

	// 네모 몸통 + 뾰족한 머리
	void BuildTriangleHead(Body* b)
	{
		b->BeginCompose();
		b->AddBoxShape(Vec2(0.0f, 0.0f), 0.0f, Vec2(1.0f, 0.8f));

		// 머리: 밑변 0.6, 높이 0.5, 중심 y=0.75인 이등변삼각형
		b->AddTriangleShape(
			Vec2( 0.3f, 0.5833f),	// 밑변 오른쪽
			Vec2( 0.0f, 1.0833f),	// 꼭짓점
			Vec2(-0.3f, 0.5833f));	// 밑변 왼쪽
	}

	// 네모 몸통 + 양쪽에 작은 원
	void BuildBlocky(Body* b)
	{
		b->BeginCompose();
		b->AddBoxShape(Vec2(0.0f, 0.0f), 0.0f, Vec2(1.0f, 0.9f));
		b->AddCircleShape(Vec2(-0.35f, 0.55f), 0.15f);
		b->AddCircleShape(Vec2( 0.35f, 0.55f), 0.15f);
	}
}

Character::Character()
	: body(NULL)
	, phase(CharacterPhase_Aiming)
	, kind(CharacterKind_Round)
	, prevVelY(0.0f)
	, justImpacted(false)
	, impactStrength(0.0f)
	, squashActive(false)
	, squashElapsed(0.0f)
{
}

void Character::BeginAim(Body* bodySlot, CharacterKind newKind, const Vec2& aimPosition, float mass)
{
	body = bodySlot;
	kind = newKind;

	if (!TryBuildFromSprite(body, kind))
	{
		switch (kind)
		{
		case CharacterKind_TriangleHead:
			BuildTriangleHead(body);
			break;

		case CharacterKind_Blocky:
			BuildBlocky(body);
			break;

		default:
			BuildRound(body);
			break;
		}
	}

	body->EndCompose(mass);

	body->position = aimPosition;
	body->rotation = 0.0f;
	body->friction = 0.3f;
	phase = CharacterPhase_Aiming;

	prevVelY = 0.0f;
	justImpacted = false;
	impactStrength = 0.0f;
	squashActive = false;
	squashElapsed = 0.0f;
}

void Character::MoveHorizontal(float dx, float minX, float maxX)
{
	if (phase != CharacterPhase_Aiming)
		return;

	body->position.x = Clamp(body->position.x + dx, minX, maxX);
}

void Character::Rotate(float dAngle)
{
	if (phase != CharacterPhase_Aiming)
		return;

	body->rotation += dAngle;
}

void Character::Release(World& world)
{
	if (phase != CharacterPhase_Aiming)
		return;

	world.Add(body);
	phase = CharacterPhase_Falling;
}

bool Character::IsSlowEnough(float speedEpsilon) const
{
	return body->velocity.Length() < speedEpsilon && Abs(body->angularVelocity) < speedEpsilon;
}

bool Character::IsFallen(float killY) const
{
	return body->position.y < killY;
}

void Character::PostStep(float dt)
{
	justImpacted = false;

	if (phase == CharacterPhase_Falling)
	{
		float vy = body->velocity.y;

		// 직전엔 충분히 빠르게 떨어지고 있었는데 이번 프레임에 속도가 급격히 줄었다 = 뭔가에 부딪힘
		if (prevVelY < -kImpactVelocityThreshold && (vy - prevVelY) > kImpactDeltaThreshold)
		{
			justImpacted = true;
			impactStrength = Clamp(-prevVelY / kImpactReferenceSpeed, 0.0f, 1.0f);
			squashActive = true;
			squashElapsed = 0.0f;
		}

		prevVelY = vy;
	}

	if (squashActive)
	{
		squashElapsed += dt;
		if (squashElapsed >= kSquashDuration)
			squashActive = false;
	}
}

Vec2 Character::GetSquashScale() const
{
	if (!squashActive)
		return Vec2(1.0f, 1.0f);

	float t = squashElapsed / kSquashDuration;
	float damped = sinf(t * k_pi * 2.5f) * expf(-t * 6.0f);	// 통통 튕기며 잦아드는 진동
	float amount = damped * impactStrength * kSquashStrength;

	return Vec2(1.0f + amount * 0.5f, 1.0f - amount);
}
