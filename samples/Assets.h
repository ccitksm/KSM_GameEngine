#ifndef GAME_ASSETS_H
#define GAME_ASSETS_H

#include "Character.h"
#include "Stage.h"
#include "Texture.h"

// 배경/발판/캐릭터 텍스처와 사운드 파일 경로를 한 곳에서 관리.
// samples/assets/ 아래 정해진 파일명으로 이미지·사운드를 넣으면(지금은 비어있는 폴더) 코드 변경 없이 바로 적용된다.
// 텍스처는 처음 요청될 때 로드해서 캐시하고, 파일이 없으면 Texture::valid=false를 반환한다(호출 쪽에서 폴백 처리).
namespace Assets
{
	// 스테이지 계절별(backgrounds/<normal|autumn|winter>.png, platforms/<...>.png)
	const Texture& GetBackgroundTexture(StageSeason season);
	const Texture& GetPlatformTexture(StageSeason season);
	const Texture& GetCharacterTexture(CharacterKind kind);			// 평소 기본 이미지(characters/<이름>1.png)
	const Texture& GetCharacterImpactTexture(CharacterKind kind);		// 충돌 순간 잠깐 보여주는 이미지(characters/<이름>2.png, 없으면 기본 이미지 유지)
	const Texture& GetTraitIconTexture(CharacterTrait trait);	// 특성 아이콘(대기 중인 캐릭터 특성 표시용)
	const Texture& GetAutumnLeafTexture();	// 가을 스테이지 바람 연출용(effects/autumn_leaf.png)

	const char* GetDropSoundPath();
	const char* GetGameOverSoundPath();
	const char* GetCharacterImpactSoundPath(CharacterKind kind);	// 땅·다른 캐릭터와 부딪혔을 때 그 캐릭터 전용 소리(sounds/<이름>.wav)
}

#endif
