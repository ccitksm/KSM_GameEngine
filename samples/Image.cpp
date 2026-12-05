#include "Image.h"

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#include "stb_image.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <vector>
#endif

namespace
{
#ifdef _WIN32
	// 경로가 UTF-8로 들어오는데(저장소 경로에 한글이 섞여 있을 수 있음) stbi_load()의 fopen()은
	// 시스템 ANSI 코드페이지로 해석해버려서 깨진다. 와이드 변환 후 _wfopen으로 직접 열어서 우회한다.
	FILE* OpenFileUtf8(const char* utf8Path)
	{
		int wideLen = MultiByteToWideChar(CP_UTF8, 0, utf8Path, -1, NULL, 0);
		if (wideLen <= 0)
			return NULL;

		std::vector<wchar_t> widePath((size_t)wideLen);
		MultiByteToWideChar(CP_UTF8, 0, utf8Path, -1, &widePath[0], wideLen);

		FILE* f = NULL;
		_wfopen_s(&f, &widePath[0], L"rb");
		return f;
	}
#endif
}

bool LoadImageRGBA(const char* path, ImageData& out)
{
	int channelsInFile = 0;
	unsigned char* pixels = NULL;

#ifdef _WIN32
	FILE* f = OpenFileUtf8(path);
	if (f)
	{
		pixels = stbi_load_from_file(f, &out.width, &out.height, &channelsInFile, 4);
		fclose(f);
	}
#else
	pixels = stbi_load(path, &out.width, &out.height, &channelsInFile, 4);
#endif

	if (!pixels)
	{
		out.pixels = NULL;
		out.width = 0;
		out.height = 0;
		return false;
	}

	out.pixels = pixels;
	return true;
}

void FreeImage(ImageData& img)
{
	if (img.pixels)
		stbi_image_free(img.pixels);

	img.pixels = NULL;
	img.width = 0;
	img.height = 0;
}
