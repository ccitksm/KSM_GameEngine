#include "Assets.h"

#include <string>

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

	const std::string kCharacterImagePaths[kCharacterKindCount] =
	{
		AssetPath("characters/round.png"),
		AssetPath("characters/triangle_head.png"),
		AssetPath("characters/blocky.png")
	};

	const std::string kDropSoundPath = AssetPath("sounds/drop.wav");
	const std::string kLandSoundPath = AssetPath("sounds/land.wav");
	const std::string kGameOverSoundPath = AssetPath("sounds/gameover.wav");

	Texture backgroundTex;
	bool backgroundLoaded = false;

	Texture platformTex;
	bool platformLoaded = false;

	Texture characterTex[kCharacterKindCount];
	bool characterLoaded[kCharacterKindCount] = { false, false, false };
}

namespace Assets
{
	const Texture& GetBackgroundTexture()
	{
		if (!backgroundLoaded)
		{
			backgroundTex = LoadTexture(AssetPath("background.png").c_str());
			backgroundLoaded = true;
		}
		return backgroundTex;
	}

	const Texture& GetPlatformTexture()
	{
		if (!platformLoaded)
		{
			platformTex = LoadTexture(AssetPath("platform.png").c_str());
			platformLoaded = true;
		}
		return platformTex;
	}

	const Texture& GetCharacterTexture(CharacterKind kind)
	{
		int index = (int)kind;
		if (!characterLoaded[index])
		{
			characterTex[index] = LoadTexture(kCharacterImagePaths[index].c_str());
			characterLoaded[index] = true;
		}
		return characterTex[index];
	}

	const char* GetCharacterImagePath(CharacterKind kind)
	{
		return kCharacterImagePaths[(int)kind].c_str();
	}

	const char* GetDropSoundPath() { return kDropSoundPath.c_str(); }
	const char* GetLandSoundPath() { return kLandSoundPath.c_str(); }
	const char* GetGameOverSoundPath() { return kGameOverSoundPath.c_str(); }
}
