#ifndef GAME_ASSETS_H
#define GAME_ASSETS_H

#include "Character.h"
#include "Texture.h"

// 배경/발판/캐릭터 텍스처와 사운드 파일 경로를 한 곳에서 관리.
// samples/assets/ 아래 정해진 파일명으로 이미지·사운드를 넣으면(지금은 비어있는 폴더) 코드 변경 없이 바로 적용된다.
// 텍스처는 처음 요청될 때 로드해서 캐시하고, 파일이 없으면 Texture::valid=false를 반환한다(호출 쪽에서 폴백 처리).
namespace Assets
{
	const Texture& GetBackgroundTexture();
	const Texture& GetPlatformTexture();
	const Texture& GetCharacterTexture(CharacterKind kind);

	const char* GetCharacterImagePath(CharacterKind kind);	// 충돌 도형을 이미지에서 추출할 때도 재사용

	const char* GetDropSoundPath();
	const char* GetLandSoundPath();
	const char* GetGameOverSoundPath();
}

#endif
