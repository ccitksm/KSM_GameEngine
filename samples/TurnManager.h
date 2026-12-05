#ifndef GAME_TURN_MANAGER_H
#define GAME_TURN_MANAGER_H

struct World;
class Character;

// 낙하 시작부터 장면 전체 정지까지가 한 턴
enum TurnState
{
	TurnState_Falling,	// 낙하/흔들림 중, 아직 정착 판정 전
	TurnState_Settled,	// 장면 전체가 저속인 채로 일정 시간 지속되어 턴이 끝남
	TurnState_TimedOut,	// 멈추지 않았지만 타임아웃으로 턴이 끝남
	TurnState_Lost		// killY 아래로 떨어져 이번 턴의 플레이어가 패배
};

class TurnManager
{
public:
	TurnManager(float settleSpeedEpsilon, float settleHoldTime, float timeoutDuration);

	void StartTurn(Character* character);	// 새 턴 시작, 상태를 Falling으로 초기화
	void Update(World& world, float dt, float killY);	// 매 프레임 정착/타임아웃/낙사 판정

	TurnState GetState() const { return state; }
	bool IsTurnOver() const { return state != TurnState_Falling; }
	Character* GetCurrent() const { return current; }	// 이번 턴에 드롭된 캐릭터(굳히기 특성 처리 등에 사용)

private:
	bool IsWorldSettled(World& world) const;	// 모든 동적 바디(발판 제외)가 저속인지

	Character* current;
	TurnState state;

	float settleSpeedEpsilon;	// 선속·각속 공통 저속 기준
	float settleHoldTime;		// 장면 전체가 이 시간만큼 계속 저속이면 정착
	float timeoutDuration;		// 이 시간이 지나면 강제로 턴 종료

	float settleTimer;
	float elapsedTime;
};

#endif
