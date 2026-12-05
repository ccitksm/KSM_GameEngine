#include "Sound.h"

#ifdef _WIN32

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include <vector>
#pragma comment(lib, "winmm.lib")

namespace
{
	float g_volume = 1.0f;

	// PlaySound는 기본 웨이브 매퍼 장치를 쓰므로, 핸들 없이(NULL) waveOutSetVolume을 걸면 같은 장치의 출력 볼륨이 바뀐다
	void ApplyVolumeToDevice()
	{
		WORD channelVolume = (WORD)(g_volume * 0xFFFF);
		DWORD packed = MAKELONG(channelVolume, channelVolume);
		waveOutSetVolume(NULL, packed);
	}
}

void PlaySoundEffect(const char* path, bool loop)
{
	// 경로가 UTF-8(한글 포함 가능)로 들어오므로 PlaySoundA 대신 와이드로 변환해 PlaySoundW 사용
	int wideLen = MultiByteToWideChar(CP_UTF8, 0, path, -1, NULL, 0);
	if (wideLen <= 0)
		return;

	std::vector<wchar_t> widePath((size_t)wideLen);
	MultiByteToWideChar(CP_UTF8, 0, path, -1, &widePath[0], wideLen);

	// SND_NODEFAULT: 파일이 없어도 시스템 기본음을 틀지 않고 그냥 무음 처리
	DWORD flags = SND_FILENAME | SND_ASYNC | SND_NODEFAULT;
	if (loop)
		flags |= SND_LOOP;

	PlaySoundW(&widePath[0], NULL, flags);
}

void StopSoundEffect()
{
	PlaySoundW(NULL, NULL, 0);
}

void AdjustSoundVolume(float delta)
{
	g_volume += delta;
	if (g_volume < 0.0f)
		g_volume = 0.0f;
	if (g_volume > 1.0f)
		g_volume = 1.0f;

	ApplyVolumeToDevice();
}

float GetSoundVolume()
{
	return g_volume;
}

#else

void PlaySoundEffect(const char*, bool)
{
}

void StopSoundEffect()
{
}

void AdjustSoundVolume(float)
{
}

float GetSoundVolume()
{
	return 1.0f;
}

#endif
