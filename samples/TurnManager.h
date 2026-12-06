#ifndef GAME_TURN_MANAGER_H
#define GAME_TURN_MANAGER_H

struct World;
class Character;

enum TurnState
{
	TurnState_Falling,
	TurnState_Settled,
	TurnState_TimedOut,
	TurnState_Lost
};

class TurnManager
{
public:
	TurnManager(float settleSpeedEpsilon, float settleHoldTime, float timeoutDuration);

	void StartTurn(Character* character);
	void Update(World& world, float dt, float killY);

	TurnState GetState() const { return state; }
	bool IsTurnOver() const { return state != TurnState_Falling; }
	Character* GetCurrent() const { return current; }

private:
	bool IsWorldSettled(World& world) const;

	Character* current;
	TurnState state;

	float settleSpeedEpsilon;
	float settleHoldTime;
	float timeoutDuration;

	float settleTimer;
	float elapsedTime;
};

#endif
