#ifndef GAME_CHARACTER_H
#define GAME_CHARACTER_H

#include "box2d-lite/Body.h"
#include "box2d-lite/MathUtils.h"

struct World;

// Aiming: 조준 중, World 미등록(중력·충돌 없음), Falling: 드롭 후 물리 적용 중
enum CharacterPhase
{
	CharacterPhase_Aiming,
	CharacterPhase_Falling
};

enum CharacterKind
{
	CharacterKind_Round,			// 네모 몸통 + 둥근 머리
	CharacterKind_TriangleHead,		// 네모 몸통 + 뾰족한 머리
	CharacterKind_Blocky			// 네모 몸통 + 양쪽에 작은 원
};

const int kCharacterKindCount = 3;

class Character
{
public:
	Character();

	void BeginAim(Body* bodySlot, CharacterKind kind, const Vec2& aimPosition, float mass);	// 도형 조립 후 조준 위치에 배치
	void MoveHorizontal(float dx, float minX, float maxX);	// 조준 중 좌우 이동(범위 clamp)
	void Rotate(float dAngle);	// 조준 중 회전
	void Release(World& world);	// 조준 확정, World에 등록해 낙하 시작
	bool IsSlowEnough(float speedEpsilon) const;	// 선속·각속 둘 다 epsilon보다 작은지
	bool IsFallen(float killY) const;	// killY보다 아래로 떨어졌는지

	CharacterPhase GetPhase() const { return phase; }
	Body* GetBody() const { return body; }
	CharacterKind GetKind() const { return kind; }

	void PostStep(float dt);	// world.Step() 직후 매 프레임 호출, 착지 충격 감지 + 스쿼시 애니메이션 갱신
	bool WasJustImpacted() const { return justImpacted; }		// 이번 프레임에 착지/충돌 충격이 있었는지(사운드·화면흔들림 트리거용)
	float GetImpactStrength() const { return justImpacted ? impactStrength : 0.0f; }	// 0~1
	Vec2 GetSquashScale() const;	// 렌더링 전용 비균등 스케일(통통 튕기는 연출), 물리에는 영향 없음

private:
	Body* body;
	CharacterPhase phase;
	CharacterKind kind;

	float prevVelY;
	bool justImpacted;
	float impactStrength;
	bool squashActive;
	float squashElapsed;
};

#endif
