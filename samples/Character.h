#ifndef GAME_CHARACTER_H
#define GAME_CHARACTER_H

#include "box2d-lite/Body.h"
#include "box2d-lite/MathUtils.h"

struct World;

enum CharacterPhase
{
	CharacterPhase_Aiming,
	CharacterPhase_Falling
};

typedef int CharacterKind;

int GetCharacterKindCount();
const char* GetCharacterKindName(CharacterKind kind);

enum CharacterTrait
{
	Trait_None,
	Trait_RapidDescent,
	Trait_RotationLock,
	Trait_Solidify,
	Trait_Gust,
	Trait_Fog,
	Trait_Heavy,
	Trait_Snow
};

const int kCharacterTraitCount = 8;

const char* GetTraitName(CharacterTrait trait);
const char* GetTraitDescription(CharacterTrait trait);

class Character
{
public:
	Character();

	void BeginAim(Body* bodySlot, CharacterKind kind, CharacterTrait trait, const Vec2& aimPosition, float mass);
	void MoveHorizontal(float dx, float minX, float maxX);
	void Rotate(float dAngle);
	void Release(World& world);
	bool IsSlowEnough(float speedEpsilon) const;
	bool IsFallen(float killY) const;

	CharacterPhase GetPhase() const { return phase; }
	Body* GetBody() const { return body; }
	CharacterKind GetKind() const { return kind; }
	CharacterTrait GetTrait() const { return trait; }

	void BeginFrame();
	void PostStep(float dt);
	void TriggerImpact(float strength);
	bool WasJustImpacted() const { return justImpacted; }
	float GetImpactStrength() const { return justImpacted ? impactStrength : 0.0f; }
	Vec2 GetSquashScale() const;

	bool IsShowingImpactPose() const { return soundActive; }

	bool WasJustSoundStopped() const { return justStoppedSound; }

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

	float retriggerCooldown;
};

#endif
