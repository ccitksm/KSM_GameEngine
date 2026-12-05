#include "Assets.h"

#include <string>
#include <vector>

namespace
{
	// 저장소 경로에 한글이 섞여 있어 CMake -D 매크로로 절대경로를 넘기면 커맨드라인 인코딩 단계에서
	// 깨질 수 있다(실제로 그랬음). __FILE__은 컴파일러가 같은 소스 인코딩(/utf-8)으로 직접 채워주므로 안전하다.
	std::string AssetDir()
	{
		std::string file = __FILE__;
		size_t pos = file.find_last_of("/\\");
		std::string dir = (pos == std::string::npos) ? std::string() : file.substr(0, pos + 1);
		return dir + "assets/";
	}

	std::string AssetPath(const char* relative)
	{
		static const std::string dir = AssetDir();
		return dir + relative;
	}

	// 캐릭터 이름(파일명 접두사)은 Character.cpp의 등록표가 유일한 출처 - 여긴 중복 보관 안 함.
	// 이름1.png=평소 모습, 이름2.png=충돌 모습, 이름.wav=전용 사운드.
	std::string CharacterImagePath(CharacterKind kind, const char* poseSuffix)
	{
		std::string relative = std::string("characters/") + GetCharacterKindName(kind) + poseSuffix + ".png";
		return AssetPath(relative.c_str());
	}

	std::string CharacterSoundPath(CharacterKind kind)
	{
		std::string relative = std::string("sounds/") + GetCharacterKindName(kind) + ".wav";
		return AssetPath(relative.c_str());
	}

	const std::string kDropSoundPath = AssetPath("sounds/drop.wav");
	const std::string kGameOverSoundPath = AssetPath("sounds/gameover.wav");

	// 인덱스는 CharacterTrait 순서와 동일(0=None은 쓰지 않음)
	const std::string kTraitIconPaths[kCharacterTraitCount] =
	{
		"",
		AssetPath("traits/rapid_descent.png"),
		AssetPath("traits/rotation_lock.png"),
		AssetPath("traits/solidify.png"),
		AssetPath("traits/gust.png"),
		AssetPath("traits/fog.png"),
		AssetPath("traits/heavy.png"),
		AssetPath("traits/snow.png")
	};

	const int kSeasonCount = 3;	// Season_Normal, Season_Autumn, Season_Winter(Stage.h)

	const char* SeasonFileName(StageSeason season)
	{
		switch (season)
		{
		case Season_Autumn:	return "autumn";
		case Season_Winter:	return "winter";
		default:			return "normal";
		}
	}

	Texture backgroundTex[kSeasonCount];
	bool backgroundLoaded[kSeasonCount] = { false, false, false };

	Texture platformTex[kSeasonCount];
	bool platformLoaded[kSeasonCount] = { false, false, false };

	// 캐릭터 수가 계속 늘어나므로 고정 크기 배열 대신 첫 사용 시 등록된 캐릭터 수만큼 늘려서 쓴다.
	std::vector<Texture> characterTex;
	std::vector<bool> characterLoaded;

	std::vector<Texture> characterImpactTex;
	std::vector<bool> characterImpactLoaded;

	std::vector<std::string> characterSoundPathCache;
	std::vector<bool> characterSoundPathCached;

	void EnsureCharacterCachesSized()
	{
		size_t count = (size_t)GetCharacterKindCount();
		if (characterLoaded.size() == count)
			return;

		characterTex.resize(count);
		characterLoaded.resize(count, false);
		characterImpactTex.resize(count);
		characterImpactLoaded.resize(count, false);
		characterSoundPathCache.resize(count);
		characterSoundPathCached.resize(count, false);
	}

	Texture traitIconTex[kCharacterTraitCount];
	bool traitIconLoaded[kCharacterTraitCount] = { false, false, false, false, false, false, false, false };

	Texture autumnLeafTex;
	bool autumnLeafLoaded = false;
}

namespace Assets
{
	const Texture& GetBackgroundTexture(StageSeason season)
	{
		int index = (int)season;
		if (!backgroundLoaded[index])
		{
			std::string relative = std::string("backgrounds/") + SeasonFileName(season) + ".png";
			backgroundTex[index] = LoadTexture(AssetPath(relative.c_str()).c_str());
			backgroundLoaded[index] = true;
		}
		return backgroundTex[index];
	}

	const Texture& GetPlatformTexture(StageSeason season)
	{
		int index = (int)season;
		if (!platformLoaded[index])
		{
			std::string relative = std::string("platforms/") + SeasonFileName(season) + ".png";
			platformTex[index] = LoadTexture(AssetPath(relative.c_str()).c_str());
			platformLoaded[index] = true;
		}
		return platformTex[index];
	}

	const Texture& GetCharacterTexture(CharacterKind kind)
	{
		EnsureCharacterCachesSized();
		int index = (int)kind;
		if (!characterLoaded[index])
		{
			characterTex[index] = LoadTexture(CharacterImagePath(kind, "1").c_str());
			characterLoaded[index] = true;
		}
		return characterTex[index];
	}

	const Texture& GetCharacterImpactTexture(CharacterKind kind)
	{
		EnsureCharacterCachesSized();
		int index = (int)kind;
		if (!characterImpactLoaded[index])
		{
			characterImpactTex[index] = LoadTexture(CharacterImagePath(kind, "2").c_str());
			characterImpactLoaded[index] = true;
		}
		return characterImpactTex[index];
	}

	const Texture& GetTraitIconTexture(CharacterTrait trait)
	{
		int index = (int)trait;
		if (!traitIconLoaded[index])
		{
			if (!kTraitIconPaths[index].empty())
				traitIconTex[index] = LoadTexture(kTraitIconPaths[index].c_str());
			traitIconLoaded[index] = true;
		}
		return traitIconTex[index];
	}

	const Texture& GetAutumnLeafTexture()
	{
		if (!autumnLeafLoaded)
		{
			autumnLeafTex = LoadTexture(AssetPath("effects/autumn_leaf.png").c_str());
			autumnLeafLoaded = true;
		}
		return autumnLeafTex;
	}

	const char* GetDropSoundPath() { return kDropSoundPath.c_str(); }
	const char* GetGameOverSoundPath() { return kGameOverSoundPath.c_str(); }

	const char* GetCharacterImpactSoundPath(CharacterKind kind)
	{
		EnsureCharacterCachesSized();
		int index = (int)kind;
		if (!characterSoundPathCached[index])
		{
			characterSoundPathCache[index] = CharacterSoundPath(kind);
			characterSoundPathCached[index] = true;
		}
		return characterSoundPathCache[index].c_str();
	}
}
