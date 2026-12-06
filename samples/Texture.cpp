#include "Texture.h"

#include "glad/glad.h"
#include "Image.h"

Texture LoadTexture(const char* path)
{
	Texture tex;

	ImageData img;
	if (!LoadImageRGBA(path, img))
		return tex;

	glGenTextures(1, &tex.glId);
	glBindTexture(GL_TEXTURE_2D, tex.glId);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	// GL_REPEAT 필요: 발판은 가늘고 긴 충돌 박스를 그대로 덮으면서 텍스처를 가로로 반복 타일링해서 채운다
	// (DrawPlatformSprite 참고). 캐릭터/아이콘처럼 0~1 범위 안에서만 샘플링하는 경우엔 동작이 같다.
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, img.width, img.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, img.pixels);
	glBindTexture(GL_TEXTURE_2D, 0);

	tex.width = img.width;
	tex.height = img.height;
	tex.valid = true;

	FreeImage(img);
	return tex;
}
