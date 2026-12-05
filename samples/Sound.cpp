#include "Sound.h"

#ifdef _WIN32

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include <vector>
#pragma comment(lib, "winmm.lib")

void PlaySoundEffect(const char* path)
{
	// 경로가 UTF-8(한글 포함 가능)로 들어오므로 PlaySoundA 대신 와이드로 변환해 PlaySoundW 사용
	int wideLen = MultiByteToWideChar(CP_UTF8, 0, path, -1, NULL, 0);
	if (wideLen <= 0)
		return;

	std::vector<wchar_t> widePath((size_t)wideLen);
	MultiByteToWideChar(CP_UTF8, 0, path, -1, &widePath[0], wideLen);

	// SND_NODEFAULT: 파일이 없어도 시스템 기본음을 틀지 않고 그냥 무음 처리
	PlaySoundW(&widePath[0], NULL, SND_FILENAME | SND_ASYNC | SND_NODEFAULT);
}

#else

void PlaySoundEffect(const char*)
{
}

#endif
