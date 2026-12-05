#ifndef GAME_TEXTURE_H
#define GAME_TEXTURE_H

struct Texture
{
	Texture() : glId(0), width(0), height(0), valid(false) {}

	unsigned int glId;
	int width, height;
	bool valid;	// false면 로드 실패(파일 없음 등) - 호출 쪽은 와이어프레임 등으로 폴백
};

Texture LoadTexture(const char* path);

#endif
