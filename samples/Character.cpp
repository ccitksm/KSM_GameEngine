#include "Character.h"

#include "box2d-lite/World.h"

namespace
{
	const float kImpactVelocityThreshold = 0.8f;
	const float kImpactDeltaThreshold = 0.5f;
	const float kImpactReferenceSpeed = 6.0f;
	const float kSquashDuration = 0.35f;
	const float kSquashStrength = 0.35f;

	const float kSoundBaselineDuration = 3.0f;
	const float kRetriggerCooldown = 0.5f;

	const float kRapidDescentSpeed = 8.0f;
	const float kHeavyInvMassScale = 0.2f;

	const float kKirbyGravityScale = 0.63f;

	void BuildKirby(Body* b)
	{
		b->BeginCompose();
		b->AddCircleShape(Vec2( 0.0f,   0.0f), 1.26f);
		b->AddCircleShape(Vec2(-1.32f,  0.45f), 0.19f);
		b->AddCircleShape(Vec2( 1.31f,  0.27f), 0.16f);
		b->AddCircleShape(Vec2(-0.81f, -1.20f), 0.15f);
		b->AddCircleShape(Vec2( 0.68f, -1.20f), 0.15f);
	}

	void BuildAce(Body* b)
	{
		b->BeginCompose();
		b->AddCircleShape(Vec2( 0.57f,  0.82f), 0.38f);
		b->AddBoxShape(Vec2(-0.01f, -0.07f), 0.0f,  Vec2(1.19f, 1.34f));
		b->AddTriangleShape(Vec2(-0.189f, 0.895f), Vec2(-0.760f, 0.387f), Vec2(-0.982f, -0.278f));
		b->AddTriangleShape(Vec2( 0.624f, 0.447f), Vec2( 1.100f, -0.061f), Vec2( 0.941f, -0.694f));
		b->AddBoxShape(Vec2(-0.682f, -0.783f), 0.55f, Vec2(1.816f, 0.597f));
	}

	void BuildPunch(Body* b)
	{
		b->BeginCompose();
		b->AddBoxShape(Vec2(0.0f, 0.0f), 0.0f, Vec2(3.61f, 2.70f));
	}

	void BuildChiikawa(Body* b)
	{
		b->BeginCompose();
		b->AddCircleShape(Vec2(-0.74f, -0.09f), 0.80f);
		b->AddCircleShape(Vec2( 0.0f,  -0.11f), 0.80f);
		b->AddCircleShape(Vec2( 0.74f, -0.09f), 0.80f);
	}

	void BuildLupy(Body* b)
	{
		b->BeginCompose();
		b->AddCircleShape(Vec2( 0.0f,   0.31f), 0.50f);
		b->AddCircleShape(Vec2( 0.0f,  -0.51f), 0.43f);
		b->AddCircleShape(Vec2(-0.58f,  0.63f), 0.13f);
		b->AddCircleShape(Vec2( 0.56f,  0.66f), 0.13f);
	}

	void BuildPopcat(Body* b)
	{
		b->BeginCompose();
		b->AddCircleShape(Vec2( 0.15f,  0.12f), 0.76f);
		b->AddBoxShape(Vec2( 0.02f, -0.80f), 0.0f, Vec2(1.55f, 0.76f));
		b->AddTriangleShape(Vec2(-0.92f, 1.04f), Vec2(-0.73f, 0.37f), Vec2(-0.31f, 0.55f));
		b->AddTriangleShape(Vec2( 0.64f, 1.21f), Vec2( 0.23f, 0.85f), Vec2( 0.84f, 0.78f));
	}

	const float kDefaultGravityScale = 1.0f;

	struct CharacterDef
	{
		const char* name;
		float gravityScale;
		void (*buildShape)(Body*);
	};

	const CharacterDef kCharacters[] =
	{
		{ "kirby",    kKirbyGravityScale, BuildKirby },
		{ "ace",      kDefaultGravityScale, BuildAce },
		{ "punch",    kDefaultGravityScale, BuildPunch },
		{ "chiikawa", kDefaultGravityScale, BuildChiikawa },
		{ "lupy",     kDefaultGravityScale, BuildLupy },
		{ "popcat",   kDefaultGravityScale, BuildPopcat },
	};
	const int kCharacterCount = sizeof(kCharacters) / sizeof(kCharacters[0]);
}

int GetCharacterKindCount()
{
	return kCharacterCount;
}

const char* GetCharacterKindName(CharacterKind kind)
{
	return kCharacters[kind].name;
}

const char* GetTraitName(CharacterTrait trait)
{
	switch (trait)
	{
	case Trait_RapidDescent:	return "RapidDescent";
	case Trait_RotationLock:	return "RotationLock";
	case Trait_Solidify:		return "Solidify";
	case Trait_Gust:			return "Gust";
	case Trait_Fog:				return "Fog";
	case Trait_Heavy:			return "Heavy";
	case Trait_Snow:			return "Snow";
	default:					return "None";
	}
}

const char* GetTraitDescription(CharacterTrait trait)
{
	switch (trait)
	{
	case Trait_RapidDescent:	return "급강하: 낙하 속도를 크게 올려 곧장 떨어뜨림";
	case Trait_RotationLock:	return "회전 고정: 낙하 중 회전을 막아 자세를 유지";
	case Trait_Solidify:		return "굳히기: 배치 시 밀접한 블록들과 연결";
	case Trait_Gust:			return "돌풍: 탑 전체에 잠깐 옆바람을 준다";
	case Trait_Fog:				return "안개: 탑이 잘 보이지 않게 방해";
	case Trait_Heavy:			return "중량화: 충격 변화를 거의 받지 않음";
	case Trait_Snow:			return "겨울눈: 드롭하면 잠깐 눈이 내리고 바닥이 미끄러워짐";
	default:					return "";
	}
}

Character::Character()
	: body(NULL)
	, phase(CharacterPhase_Aiming)
	, kind(0)
	, trait(Trait_None)
	, prevVelY(0.0f)
	, justImpacted(false)
	, impactStrength(0.0f)
	, squashActive(false)
	, squashElapsed(0.0f)
	, soundActive(false)
	, soundElapsed(0.0f)
	, justStoppedSound(false)
	, soundHandle(0)
	, retriggerCooldown(0.0f)
{
}

void Character::BeginAim(Body* bodySlot, CharacterKind newKind, CharacterTrait newTrait, const Vec2& aimPosition, float mass)
{
	body = bodySlot;
	kind = newKind;
	trait = newTrait;

	kCharacters[kind].buildShape(body);
	body->EndCompose(mass);

	if (trait == Trait_Heavy)
	{
		body->invMass *= kHeavyInvMassScale;
		body->invI *= kHeavyInvMassScale;
	}

	body->gravityScale = kCharacters[kind].gravityScale;

	body->position = aimPosition;
	body->rotation = 0.0f;
	body->friction = 0.3f;

	body->velocity.Set(0.0f, 0.0f);
	body->angularVelocity = 0.0f;
	body->force.Set(0.0f, 0.0f);
	body->torque = 0.0f;

	phase = CharacterPhase_Aiming;

	prevVelY = 0.0f;
	justImpacted = false;
	impactStrength = 0.0f;
	squashActive = false;
	squashElapsed = 0.0f;
	soundActive = false;
	soundElapsed = 0.0f;
	justStoppedSound = false;
	soundHandle = 0;
	retriggerCooldown = 0.0f;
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

	if (trait == Trait_RapidDescent)
	{
		body->velocity.Set(0.0f, -kRapidDescentSpeed);
		body->angularVelocity = 0.0f;
	}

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

void Character::BeginFrame()
{
	justImpacted = false;
	justStoppedSound = false;
}

void Character::TriggerImpact(float strength)
{
	if (retriggerCooldown > 0.0f)
		return;

	retriggerCooldown = kRetriggerCooldown;

	impactStrength = justImpacted ? Max(impactStrength, strength) : strength;
	justImpacted = true;

	squashActive = true;
	squashElapsed = 0.0f;

	soundActive = true;
	soundElapsed = 0.0f;
}

void Character::PostStep(float dt)
{
	if (retriggerCooldown > 0.0f)
		retriggerCooldown -= dt;

	if (phase == CharacterPhase_Falling)
	{
		if (trait == Trait_RotationLock)
		{
			body->angularVelocity = 0.0f;
			body->torque = 0.0f;
		}

		float vy = body->velocity.y;

		if (prevVelY < -kImpactVelocityThreshold && (vy - prevVelY) > kImpactDeltaThreshold)
			TriggerImpact(Clamp(-prevVelY / kImpactReferenceSpeed, 0.0f, 1.0f));

		prevVelY = vy;
	}

	if (squashActive)
	{
		squashElapsed += dt;
		if (squashElapsed >= kSquashDuration)
			squashActive = false;
	}

	if (soundActive)
	{
		soundElapsed += dt;
		if (soundElapsed >= kSoundBaselineDuration)
		{
			soundActive = false;
			justStoppedSound = true;
		}
	}
}

Vec2 Character::GetSquashScale() const
{
	if (!squashActive)
		return Vec2(1.0f, 1.0f);

	float t = squashElapsed / kSquashDuration;
	float damped = sinf(t * k_pi * 2.5f) * expf(-t * 6.0f);
	float amount = damped * impactStrength * kSquashStrength;

	return Vec2(1.0f + amount * 0.5f, 1.0f - amount);
}
