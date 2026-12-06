#ifndef GAME_STAGE_H
#define GAME_STAGE_H

struct Body;
struct World;

// 스테이지마다 고정 배정되는 계절 - 배경·발판 텍스처 선택 + 가을의 지속 바람 연출용.
// 겨울눈(바닥 미끄러움 + 눈 연출)은 더 이상 계절이 아니라 Trait_Snow(간섭 특성)가 터졌을 때만 적용됨(Game.cpp 참고).
enum StageSeason
{
	Season_Normal,	// 기본, 특수 효과 없음
	Season_Autumn,	// 가을: 낙하 중인 조각에 약한 좌우 바람이 계속 흔들림
	Season_Winter	// 겨울: 배경·발판 텍스처만 겨울용(게임플레이 효과는 Trait_Snow 발동 시에만)
};

// w·h는 Body::width와 동일
struct PlatformDef
{
	float x, y, w, h, angle;
};

struct StageDef
{
	const char* name;
	const PlatformDef* platforms;
	int platformCount;
	StageSeason season;
};

class Stage
{
public:
	Stage();

	// platformBodySlots: def.platformCount 이상 크기 배열
	void Load(const StageDef& def, World& world, Body* platformBodySlots);

	float GetKillY() const { return killY; }
	float GetGroundTopY() const { return groundTopY; }	// 점수 기준점(가장 낮은 발판의 윗면)
	float GetHighestPlatformTopY() const { return highestPlatformTopY; }	// 회전까지 반영한, 모든 발판 중 가장 높은 윗면(조준 스폰 위치가 발판과 안 겹치게 하는 용도)
	int GetPlatformCount() const { return platformCount; }
	StageSeason GetSeason() const { return season; }

	// 발판 사이 틈 포함, 조준 범위 계산용
	float GetLeftBoundX() const { return leftBoundX; }
	float GetRightBoundX() const { return rightBoundX; }

private:
	float killY;
	float groundTopY;	// 높이 점수의 기준점
	float highestPlatformTopY;
	float leftBoundX;
	float rightBoundX;
	int platformCount;
	StageSeason season;
};

#endif
