#ifndef GAME_STAGE_H
#define GAME_STAGE_H

struct Body;
struct World;

enum StageSeason
{
	Season_Normal,
	Season_Autumn,
	Season_Winter
};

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

	void Load(const StageDef& def, World& world, Body* platformBodySlots);

	float GetKillY() const { return killY; }
	float GetGroundTopY() const { return groundTopY; }
	float GetHighestPlatformTopY() const { return highestPlatformTopY; }
	int GetPlatformCount() const { return platformCount; }
	StageSeason GetSeason() const { return season; }

	float GetLeftBoundX() const { return leftBoundX; }
	float GetRightBoundX() const { return rightBoundX; }

private:
	float killY;
	float groundTopY;
	float highestPlatformTopY;
	float leftBoundX;
	float rightBoundX;
	int platformCount;
	StageSeason season;
};

#endif
