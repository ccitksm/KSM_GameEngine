#ifndef GAME_STAGE_H
#define GAME_STAGE_H

struct Body;
struct World;

// 스테이지마다 고정 배정되는 계절 - 기본(Normal) 외엔 낙하 중인 조각에 영향을 주는 맵 환경 효과
enum StageSeason
{
	Season_Normal,	// 기본, 특수 효과 없음
	Season_Autumn,	// 가을: 낙하 중인 조각에 약한 좌우 바람이 계속 흔들림
	Season_Winter	// 겨울: 바닥이 미끄러움(발판 마찰 감소)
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
	float GetGroundTopY() const { return groundTopY; }
	int GetPlatformCount() const { return platformCount; }
	StageSeason GetSeason() const { return season; }

	// 발판 사이 틈 포함, 조준 범위 계산용
	float GetLeftBoundX() const { return leftBoundX; }
	float GetRightBoundX() const { return rightBoundX; }

private:
	float killY;
	float groundTopY;	// 높이 점수의 기준점
	float leftBoundX;
	float rightBoundX;
	int platformCount;
	StageSeason season;
};

#endif
