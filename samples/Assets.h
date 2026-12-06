#ifndef GAME_ASSETS_H
#define GAME_ASSETS_H

#include "Character.h"
#include "Stage.h"
#include "Texture.h"

namespace Assets
{
	const Texture& GetBackgroundTexture(StageSeason season);
	const Texture& GetPlatformTexture(StageSeason season);
	const Texture& GetCharacterTexture(CharacterKind kind);
	const Texture& GetCharacterImpactTexture(CharacterKind kind);
	const Texture& GetTraitIconTexture(CharacterTrait trait);
	const Texture& GetAutumnLeafTexture();

	const char* GetDropSoundPath();
	const char* GetGameOverSoundPath();
	const char* GetCharacterImpactSoundPath(CharacterKind kind);
	const char* GetBackgroundMusicPath();
}

#endif
