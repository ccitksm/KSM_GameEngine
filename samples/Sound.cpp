#include "Sound.h"

#ifdef _WIN32

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include <vector>
#include <string>
#pragma comment(lib, "winmm.lib")

// Windows PlaySound는 시스템 전체에 채널이 하나뿐이라, 다른 소리가 재생을 시작하면 이전 소리를
// 그냥 끊어버린다(여러 캐릭터가 동시에 부딪혀도 마지막 소리만 들림). 여러 소리를 실제로 동시에
// 들리게 하려면 각자 독립된 MCI 장치 인스턴스가 필요해서, mciSendString으로 채널마다 별도의
// alias를 열어 돌려쓰는 방식으로 바꿨다(각 alias = 독립된 waveaudio 재생 인스턴스).
namespace
{
	const int kChannelCount = 8;	// 동시에 들릴 수 있는 최대 소리 개수(이 게임 규모에선 충분)

	struct Channel
	{
		bool inUse;
		int generation;	// 채널이 재사용될 때마다 올라감 - 오래된 핸들로 엉뚱한(재사용된) 채널을 멈추는 것을 방지
	};

	Channel g_channels[kChannelCount];
	int g_nextChannel = 0;
	float g_volume = 1.0f;

	std::wstring Utf8ToWide(const char* utf8)
	{
		int wideLen = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, NULL, 0);
		if (wideLen <= 0)
			return std::wstring();

		std::vector<wchar_t> wide((size_t)wideLen);
		MultiByteToWideChar(CP_UTF8, 0, utf8, -1, &wide[0], wideLen);
		return std::wstring(&wide[0]);
	}

	std::wstring AliasFor(int channelIndex)
	{
		wchar_t buf[16];
		swprintf(buf, 16, L"sfx%d", channelIndex);
		return std::wstring(buf);
	}

	// 채널 번호 + 그 시점의 generation을 하나의 핸들 정수로 합침(생성값이 다르면 그 사이 채널이 재사용된 것)
	SoundHandle MakeHandle(int channelIndex, int generation)
	{
		return (channelIndex + 1) * 1000000 + generation;
	}

	bool DecodeHandle(SoundHandle handle, int& channelIndex, int& generation)
	{
		if (handle <= 0)
			return false;

		channelIndex = (handle / 1000000) - 1;
		generation = handle % 1000000;
		return channelIndex >= 0 && channelIndex < kChannelCount;
	}

	void CloseChannel(int channelIndex)
	{
		std::wstring alias = AliasFor(channelIndex);
		std::wstring stopCmd = L"stop " + alias;
		std::wstring closeCmd = L"close " + alias;
		mciSendStringW(stopCmd.c_str(), NULL, 0, NULL);
		mciSendStringW(closeCmd.c_str(), NULL, 0, NULL);
		g_channels[channelIndex].inUse = false;
	}

	void ApplyVolumeToChannel(int channelIndex)
	{
		std::wstring alias = AliasFor(channelIndex);
		wchar_t cmd[64];
		swprintf(cmd, 64, L"setaudio %ls volume to %d", alias.c_str(), (int)(g_volume * 1000.0f));
		mciSendStringW(cmd, NULL, 0, NULL);
	}
}

SoundHandle PlaySoundEffect(const char* path, bool loop)
{
	std::wstring widePath = Utf8ToWide(path);
	if (widePath.empty())
		return 0;

	int channelIndex = g_nextChannel;
	g_nextChannel = (g_nextChannel + 1) % kChannelCount;

	if (g_channels[channelIndex].inUse)
		CloseChannel(channelIndex);

	std::wstring alias = AliasFor(channelIndex);
	std::wstring openCmd = L"open \"" + widePath + L"\" type waveaudio alias " + alias;
	if (mciSendStringW(openCmd.c_str(), NULL, 0, NULL) != 0)
		return 0;	// 파일이 없거나 열기 실패 - 조용히 무시

	++g_channels[channelIndex].generation;
	g_channels[channelIndex].inUse = true;

	ApplyVolumeToChannel(channelIndex);

	std::wstring playCmd = L"play " + alias + (loop ? L" repeat" : L"");
	mciSendStringW(playCmd.c_str(), NULL, 0, NULL);

	return MakeHandle(channelIndex, g_channels[channelIndex].generation);
}

void StopSoundEffect(SoundHandle handle)
{
	int channelIndex, generation;
	if (!DecodeHandle(handle, channelIndex, generation))
		return;

	// generation이 다르면 그 사이 채널이 다른 소리로 재사용된 것 - 엉뚱한 소리를 끊지 않도록 무시
	if (!g_channels[channelIndex].inUse || g_channels[channelIndex].generation != generation)
		return;

	CloseChannel(channelIndex);
}

void StopAllSounds()
{
	for (int i = 0; i < kChannelCount; ++i)
	{
		if (g_channels[i].inUse)
			CloseChannel(i);
	}
}

void AdjustSoundVolume(float delta)
{
	g_volume += delta;
	if (g_volume < 0.0f)
		g_volume = 0.0f;
	if (g_volume > 1.0f)
		g_volume = 1.0f;

	for (int i = 0; i < kChannelCount; ++i)
	{
		if (g_channels[i].inUse)
			ApplyVolumeToChannel(i);
	}
}

float GetSoundVolume()
{
	return g_volume;
}

#else

SoundHandle PlaySoundEffect(const char*, bool)
{
	return 0;
}

void StopSoundEffect(SoundHandle)
{
}

void StopAllSounds()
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
