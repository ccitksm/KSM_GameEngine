#include "Assets.h"

#include <string>
#include <vector>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace
{
	std::string AssetDir()
	{
#ifdef _WIN32
		wchar_t exePath[MAX_PATH];
		DWORD len = GetModuleFileNameW(NULL, exePath, MAX_PATH);
		if (len > 0 && len < MAX_PATH)
		{
			std::wstring wpath(exePath, len);
			size_t wpos = wpath.find_last_of(L"/\\");
			std::wstring wdir = (wpos == std::wstring::npos) ? std::wstring() : wpath.substr(0, wpos + 1);

			int utf8Len = WideCharToMultiByte(CP_UTF8, 0, wdir.c_str(), -1, NULL, 0, NULL, NULL);
			if (utf8Len > 0)
			{
				std::string dir((size_t)utf8Len - 1, '\0');
				WideCharToMultiByte(CP_UTF8, 0, wdir.c_str(), -1, &dir[0], utf8Len, NULL, NULL);
				return dir + "assets/";
			}
		}
#endif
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
	const std::string kBackgroundMusicPath = AssetPath("sounds/1336. Happy Hop.mp3");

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

	const int kSeasonCount = 3;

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
	const char* GetBackgroundMusicPath() { return kBackgroundMusicPath.c_str(); }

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
