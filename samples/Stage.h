#ifndef GAME_STAGE_H
#define GAME_STAGE_H

struct Body;
struct World;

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
};

class Stage
{
public:
	Stage();

	// platformBodySlots: def.platformCount 이상 크기 배열
	void Load(const StageDef& def, World& world, Body* platformBodySlots);

	float GetKillY() const { return killY; }
	float GetGroundTopY() const { return groundTopY; }
	int GetPlatformCount() const { return platformCount; }

	// 발판 사이 틈 포함, 조준 범위 계산용
	float GetLeftBoundX() const { return leftBoundX; }
	float GetRightBoundX() const { return rightBoundX; }

private:
	float killY;
	float groundTopY;	// 높이 점수의 기준점
	float leftBoundX;
	float rightBoundX;
	int platformCount;
};

#endif
