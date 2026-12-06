#include "Character.h"

#include "box2d-lite/World.h"

namespace
{
	const float kImpactVelocityThreshold = 0.8f;	// 이 이상으로 떨어지고 있어야 "착지 충격" 후보
	const float kImpactDeltaThreshold = 0.5f;		// 한 프레임 사이 속도가 이만큼 급변해야 충돌로 간주
	const float kImpactReferenceSpeed = 6.0f;		// 이 속도로 떨어지면 impactStrength=1(최대)
	const float kSquashDuration = 0.35f;			// 통통 튕기는 연출 지속 시간
	const float kSquashStrength = 0.35f;			// 스쿼시 최대 변형량(비율)

	// 충돌 사운드 최소 지속시간: 짧게 스쳐도 최소 이만큼은 나오고, 접촉이 계속되면 그만큼 더 길게 유지됨
	const float kSoundBaselineDuration = 3.0f;

	// 급강하 낙하 속도: 자연 낙하 시 탑 근처 도달 속도가 대략 5 전후라서, 그보다 확실히 빠르되
	// 탑을 통째로 날려버리지 않을 정도로 제한(너무 세면 이 특성이 뜨는 순간 사실상 패배 확정이 됨)
	const float kRapidDescentSpeed = 8.0f;
	const float kHeavyInvMassScale = 0.2f;			// 중량화: invMass·invI를 이 비율로 줄여서 충격에 둔감하게 만듦

	// 커비만 다른 캐릭터보다 느리게 낙하하도록 gravityScale로 둔화(나머지는 기본 1.0 그대로 World의 기본 중력을 받음)
	const float kKirbyGravityScale = 0.63f;

	// 기준 단위: 캐릭터 폭 1.0 ~ 2.0, 도형은 전부 원/삼각형/박스 조합(PPT 방식) - 이미지는 렌더링에만 쓰고
	// 충돌 도형은 항상 이렇게 손으로 맞춘 원/삼각형/박스 몇 개를 겹쳐서 구성한다(이미지에서 자동 추출 안 함).
	// 좌표는 전부 DrawShapes.ps1류 스크립트로 이미지에 격자/도형을 직접 그려보며 픽셀 단위로 측정한 값이다.
	// 변환: scale=1/(이미지높이/2), local_x=(px-가로중심)*scale, local_y=(세로중심-py)*scale (이미지는 위가 y+)

	// 커비: kirby1.png(493x459, 중심 246.5,229.5, scale=1/229.5)
	// 몸통 원 1개 + 양쪽 귀 돌기 2개(작게, 튀어나온 부분만) + 아래 발 돌기 2개
	void BuildKirby(Body* b)
	{
		// 반복된 축소 요청들로 캐릭터들이 전체적으로 작아져 보인다는 피드백으로, 전 캐릭터 공통 1.35배 확대 적용
		// (body->width가 커지면 렌더링도 그에 맞춰 커짐 - DrawSprite의 FitHalfSizeToTexture 참고)
		b->BeginCompose();
		b->AddCircleShape(Vec2( 0.0f,   0.0f), 1.26f);		// 몸통
		b->AddCircleShape(Vec2(-1.32f,  0.45f), 0.19f);	// 왼쪽 귀(몸통 테두리 밖으로 튀어나온 만큼만)
		b->AddCircleShape(Vec2( 1.31f,  0.27f), 0.16f);	// 오른쪽 귀
		b->AddCircleShape(Vec2(-0.81f, -1.20f), 0.15f);	// 왼쪽 발
		b->AddCircleShape(Vec2( 0.68f, -1.20f), 0.15f);	// 오른쪽 발
	}

	// 에이스: ACE1.png(382x362, 중심 191,181, scale=1/181)
	// 불꽃 이펙트(테두리의 노란 아우라)는 범위에서 제외하고 실제 몸(머리카락/몸통/팔/다리)만 덮는다.
	// 팔 2개는 원이 아니라 삼각형으로 - 팔은 둥글지 않고 어깨에서 손까지 가늘어지는 모양이라 삼각형이 훨씬 덜 남는다.
	void BuildAce(Body* b)
	{
		// 전 캐릭터 공통 1.35배 확대 적용(각도는 그대로, 위치·크기만 확대)
		b->BeginCompose();
		b->AddCircleShape(Vec2( 0.57f,  0.82f), 0.38f);					// 머리카락(얼굴은 몸통 박스가 이미 덮음)
		b->AddBoxShape(Vec2(-0.01f, -0.07f), 0.0f,  Vec2(1.19f, 1.34f));	// 몸통(가슴~벨트, 얼굴 아래쪽 포함)
		b->AddTriangleShape(Vec2(-0.189f, 0.895f), Vec2(-0.760f, 0.387f), Vec2(-0.982f, -0.278f));	// 위로 치켜든 팔(어깨~손)
		b->AddTriangleShape(Vec2( 0.624f, 0.447f), Vec2( 1.100f, -0.061f), Vec2( 0.941f, -0.694f));	// 앞으로 뻗은 팔(어깨~손)
		b->AddBoxShape(Vec2(-0.682f, -0.783f), 0.55f, Vec2(1.816f, 0.597f));	// 다리(더 세로로 세워진 방향)
	}

	// 펀치: Punch1.png(230x172)는 배경까지 포함한 통짜 이미지라 박스 하나로 이미지 전체를 그대로 덮는다
	void BuildPunch(Body* b)
	{
		// 전 캐릭터 공통 1.35배 확대 적용
		b->BeginCompose();
		b->AddBoxShape(Vec2(0.0f, 0.0f), 0.0f, Vec2(3.61f, 2.70f));
	}

	// 치이카와: chiikawa1.png(738x414) 한 장에 코요한 캐릭터 3명이 나란히 붙어있지만 쪼개지 않고
	// 하나의 큰 캐릭터로 취급 - 사용자 피드백으로 캐릭터마다 머리+몸통 원 2개씩 쓰던 걸 단순화해서
	// 기존 머리 원 하나만 쓰고 반지름만 살짝 키움(캐릭터당 원 1개, 총 3개)
	void BuildChiikawa(Body* b)
	{
		// 원 각각을 자기 반지름의 절반만큼 위로 올리고, 전 캐릭터 공통 1.35배 확대에 치이카와만 추가로 1.5배 더 키움.
		// 가운데 원은 좌우 원과 같은 크기로 통일.
		b->BeginCompose();
		b->AddCircleShape(Vec2(-0.74f, -0.09f), 0.80f);	// 왼쪽(리본) 캐릭터
		b->AddCircleShape(Vec2( 0.0f,  -0.11f), 0.80f);	// 가운데(흰색) 캐릭터
		b->AddCircleShape(Vec2( 0.74f, -0.09f), 0.80f);	// 오른쪽(토끼) 캐릭터
	}

	// 루피(카피바라 인형): Lupy1.png(333x430, 중심 166.5,215, scale=1/215)
	void BuildLupy(Body* b)
	{
		// 꼬리 돌기는 없앤 채로, 전 캐릭터 공통 1.35배 확대 적용
		b->BeginCompose();
		b->AddCircleShape(Vec2( 0.0f,   0.31f), 0.50f);	// 머리
		b->AddCircleShape(Vec2( 0.0f,  -0.51f), 0.43f);	// 몸통(배)
		b->AddCircleShape(Vec2(-0.58f,  0.63f), 0.13f);	// 왼쪽 귀(작게, 튀어나온 만큼만)
		b->AddCircleShape(Vec2( 0.56f,  0.66f), 0.13f);	// 오른쪽 귀
	}

	// 팝캣(고양이 밈): popcat1.png(256x302, 중심 128,151, scale=1/151)
	// 고양이 귀는 둥글지 않고 뾰족하므로 원 대신 삼각형으로 구성
	void BuildPopcat(Body* b)
	{
		// 전 캐릭터 공통 1.35배 확대 적용
		b->BeginCompose();
		b->AddCircleShape(Vec2( 0.15f,  0.12f), 0.76f);					// 머리
		b->AddBoxShape(Vec2( 0.02f, -0.80f), 0.0f, Vec2(1.55f, 0.76f));	// 가슴/어깨
		b->AddTriangleShape(Vec2(-0.92f, 1.04f), Vec2(-0.73f, 0.37f), Vec2(-0.31f, 0.55f));	// 왼쪽 귀
		b->AddTriangleShape(Vec2( 0.64f, 1.21f), Vec2( 0.23f, 0.85f), Vec2( 0.84f, 0.78f));	// 오른쪽 귀(오른쪽으로 살짝 기울임)
	}

	const float kDefaultGravityScale = 1.0f;

	struct CharacterDef
	{
		const char* name;			// 파일명 접두사(characters/<name>1.png, <name>2.png, sounds/<name>.wav)
		float gravityScale;			// Body::gravityScale에 들어갈 낙하감 배율
		void (*buildShape)(Body*);	// 원/삼각형/박스 손조합으로 충돌 도형 구성
	};

	// 캐릭터 추가 = 여기 한 줄 + 위에 Build함수 하나. kCharacterNames(Assets.cpp)는 이제 안 쓰고 여기 name을 그대로 참조한다.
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
{
}

void Character::BeginAim(Body* bodySlot, CharacterKind newKind, CharacterTrait newTrait, const Vec2& aimPosition, float mass)
{
	body = bodySlot;
	kind = newKind;
	trait = newTrait;

	// 충돌 도형은 항상 원/삼각형/박스 손조합(PPT 방식) - 이미지가 있어도 충돌 모양엔 안 쓰고 렌더링에만 씀
	kCharacters[kind].buildShape(body);
	body->EndCompose(mass);

	// 중량화(성질): 항상 적용, 선택지가 아니라 이 캐릭터 고유의 성질
	if (trait == Trait_Heavy)
	{
		body->invMass *= kHeavyInvMassScale;
		body->invI *= kHeavyInvMassScale;
	}

	// 캐릭터 종류별 낙하감 차이(등록표의 gravityScale 그대로 적용, 커비만 느리게 설정돼있음)
	body->gravityScale = kCharacters[kind].gravityScale;

	body->position = aimPosition;
	body->rotation = 0.0f;
	body->friction = 0.3f;

	// 바디 슬롯은 재시작/스테이지 전환 시 재사용되는데, 이전에 이 슬롯을 쓰던 캐릭터가 남긴 속도·각속도·
	// 누적힘이 리셋 안 되고 남아있으면 조준 중엔 안 보이다가(world 미등록이라 적분 안 됨) 드롭해서
	// world에 등록되는 순간 그 잔여 속도가 그대로 적용돼 엉뚱한 방향으로 튕겨나가는 버그가 있었다.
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

	// 급강하: 이 특성을 뽑은 캐릭터는 드롭하는 순간 항상 적용(플레이어가 켜고 끄는 게 아님)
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
	// 이번 프레임에 이미 다른 충돌이 잡혀있었으면 더 센 쪽을 유지, 처음이면 그냥 이 값으로 시작
	impactStrength = justImpacted ? Max(impactStrength, strength) : strength;
	justImpacted = true;

	squashActive = true;
	squashElapsed = 0.0f;

	soundActive = true;
	soundElapsed = 0.0f;
}

void Character::PostStep(float dt)
{
	if (phase == CharacterPhase_Falling)
	{
		// 회전 고정: 이 특성을 뽑은 캐릭터는 낙하 내내 자동으로 자세 유지(플레이어가 켜고 끄는 게 아님)
		if (trait == Trait_RotationLock)
		{
			body->angularVelocity = 0.0f;
			body->torque = 0.0f;
		}

		float vy = body->velocity.y;

		// 직전엔 충분히 빠르게 떨어지고 있었는데 이번 프레임에 속도가 급격히 줄었다 = 뭔가에 부딪힘(바닥이든 다른 캐릭터든)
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

	// 사운드는 충돌 시작부터 딱 kSoundBaselineDuration(3초)만 재생하고 끊는다.
	// (접촉 지속 여부로 늘렸더니, 탑에 쌓여서 영구히 접촉 중인 캐릭터는 사운드가 끝없이 재생되는 문제가 있었음)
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
	float damped = sinf(t * k_pi * 2.5f) * expf(-t * 6.0f);	// 통통 튕기며 잦아드는 진동
	float amount = damped * impactStrength * kSquashStrength;

	return Vec2(1.0f + amount * 0.5f, 1.0f - amount);
}
