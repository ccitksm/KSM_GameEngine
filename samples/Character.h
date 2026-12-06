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

// 캐릭터 종류는 더 이상 고정 enum이 아니라 Character.cpp의 등록표(kCharacters) 인덱스다.
// 새 캐릭터를 추가할 때는 Character.cpp에 Build함수 하나 + 등록표 한 줄만 추가하면 되고,
// 이 파일이나 다른 곳의 switch문을 고칠 필요가 없다.
typedef int CharacterKind;

int GetCharacterKindCount();	// 등록된 캐릭터 종류 수(kCharacters 배열 크기)
const char* GetCharacterKindName(CharacterKind kind);	// 파일명 접두사이자 표시 이름(예: "kirby")

// PPT 슬라이드7 "캐릭터 특성 구성" 6종 + 겨울눈(간섭, PPT 외 추가 요구사항)
enum CharacterTrait
{
	Trait_None,
	Trait_RapidDescent,	// 급강하(배치) - 낙하 속도를 크게 올려 곧장 떨어뜨림
	Trait_RotationLock,	// 회전 고정(배치) - 낙하 중 회전을 막아 자세 유지
	Trait_Solidify,		// 굳히기(성질) - 배치 시 밀접한 블록들과 연결
	Trait_Gust,			// 돌풍(간섭) - 탑 전체에 잠깐 옆바람
	Trait_Fog,			// 안개(간섭) - 탑이 잘 보이지 않게 방해
	Trait_Heavy,		// 중량화(성질) - 충격 변화를 받지 않음
	Trait_Snow			// 겨울눈(간섭) - 뽑힌 캐릭터를 드롭하면 그 순간부터 잠깐 눈이 내리고 바닥이 미끄러워짐
};

const int kCharacterTraitCount = 8;

const char* GetTraitName(CharacterTrait trait);
const char* GetTraitDescription(CharacterTrait trait);	// 호버 툴팁용 설명(PPT 슬라이드7 문구 기반)

class Character
{
public:
	Character();

	// 도형 조립 후 조준 위치에 배치. trait가 중량화(성질)면 즉시 질량 반응을 둔화시킴
	void BeginAim(Body* bodySlot, CharacterKind kind, CharacterTrait trait, const Vec2& aimPosition, float mass);
	void MoveHorizontal(float dx, float minX, float maxX);	// 조준 중 좌우 이동(범위 clamp)
	void Rotate(float dAngle);	// 조준 중 회전
	// 조준 확정, World에 등록해 낙하 시작. 특성은 플레이어가 켜고 끄는 게 아니라 이 캐릭터에 뽑힌 순간부터 항상 적용됨
	// (원치 않으면 드롭하기 전에 리롤(R)로 다른 캐릭터를 고르는 것이 유일한 대응 수단 - 대기열은 미리보기 전용)
	void Release(World& world);
	bool IsSlowEnough(float speedEpsilon) const;	// 선속·각속 둘 다 epsilon보다 작은지
	bool IsFallen(float killY) const;	// killY보다 아래로 떨어졌는지

	CharacterPhase GetPhase() const { return phase; }
	Body* GetBody() const { return body; }
	CharacterKind GetKind() const { return kind; }
	CharacterTrait GetTrait() const { return trait; }

	void BeginFrame();	// 매 프레임 world.Step() 전에 1회 호출 - 이번 프레임 전용 플래그만 리셋
	void PostStep(float dt);	// world.Step() 직후 매 프레임 호출, 회전고정 적용 + 자기 속도 기반 충돌 감지 + 스쿼시/사운드 타이머 갱신
	void TriggerImpact(float strength);	// 다른 캐릭터와 부딪혀서(Game이 world.arbiters로 판정) 충격을 통지받을 때 호출
	bool WasJustImpacted() const { return justImpacted; }		// 이번 프레임에 충격이 있었는지(사운드·화면흔들림 트리거용)
	float GetImpactStrength() const { return justImpacted ? impactStrength : 0.0f; }	// 0~1
	Vec2 GetSquashScale() const;	// 렌더링 전용 비균등 스케일(통통 튕기는 연출), 물리에는 영향 없음

	// 충돌 순간부터 kSoundBaselineDuration(사운드와 같은 길이)만큼 true - 새 충돌이 생기면 다시 그만큼 연장됨(이미지1<->이미지2 전환에 사용)
	bool IsShowingImpactPose() const { return soundActive; }

	// 충돌 사운드: 충돌 시작 시 kSoundBaselineDuration만 재생하고 끊는다. 재생 중에 새 충돌이 또 생기면 처음부터 다시 그만큼 연장됨.
	bool WasJustSoundStopped() const { return justStoppedSound; }	// 이번 프레임에 사운드를 끊어야 하는 순간인지

	// 이 캐릭터가 지금 재생 중인 사운드 채널 핸들(main.cpp가 재생 시작 직후 저장해두고, 끊을 때 다시 꺼내 씀).
	// 캐릭터마다 독립된 채널에서 재생되므로 여러 캐릭터가 동시에 부딪혀도 소리가 서로 끊지 않고 겹쳐 들린다.
	void SetSoundHandle(int handle) { soundHandle = handle; }
	int GetSoundHandle() const { return soundHandle; }

private:
	Body* body;
	CharacterPhase phase;
	CharacterKind kind;
	CharacterTrait trait;

	float prevVelY;
	bool justImpacted;
	float impactStrength;
	bool squashActive;
	float squashElapsed;

	bool soundActive;
	float soundElapsed;
	bool justStoppedSound;
	int soundHandle;
};

#endif
