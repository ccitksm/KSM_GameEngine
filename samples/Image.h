#ifndef GAME_IMAGE_H
#define GAME_IMAGE_H

#include <cstddef>

// PNG 등 이미지 파일을 RGBA 픽셀 배열로 읽어오는 아주 얇은 래퍼(stb_image 기반)
struct ImageData
{
	ImageData() : pixels(NULL), width(0), height(0) {}

	unsigned char* pixels;	// RGBA, 좌상단(0,0) 시작, width*height*4 바이트
	int width;
	int height;

	bool IsValid() const { return pixels != NULL; }
};

bool LoadImageRGBA(const char* path, ImageData& out);	// 실패하면 false, out은 그대로 비워둠
void FreeImage(ImageData& img);

#endif
