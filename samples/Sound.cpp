#include "Sound.h"

#ifdef _WIN32

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include <vector>
#include <string>
#include <stdio.h>
#pragma comment(lib, "winmm.lib")

namespace
{
	void DebugPrintMciError(const wchar_t* cmd, MCIERROR err)
	{
		// 파일이 없는 건 README에 적힌 대로 의도된 무음 폴백이라 매번 로그를 남기면 시끄럽기만 하다
		if (err == 0 || err == MCIERR_FILE_NOT_FOUND)
			return;

		char narrowCmd[512];
		WideCharToMultiByte(CP_UTF8, 0, cmd, -1, narrowCmd, sizeof(narrowCmd), NULL, NULL);

		wchar_t msgW[256] = L"";
		mciGetErrorStringW(err, msgW, 256);
		char narrowMsg[512];
		WideCharToMultiByte(CP_UTF8, 0, msgW, -1, narrowMsg, sizeof(narrowMsg), NULL, NULL);

		fprintf(stderr, "[Sound] MCI fail code=%lu msg=%s cmd=%s\n", (unsigned long)err, narrowMsg, narrowCmd);
		fflush(stderr);
	}
}

// 여러 캐릭터가 거의 동시에 부딪히면 소리가 겹쳐서 치지직거리는 게 더 거슬린다는 피드백으로,
// 다시 "한 번에 하나만" 재생되는 단일 채널로 되돌렸다(alias 하나만 돌려씀). 대신 너무 빠르게
// 연달아 재생 요청이 와도 매번 끊고 다시 틀지 않도록 짧은 쿨타임을 둬서 한 소리가 최소한 그만큼은
// 끊기지 않고 들리게 한다.
namespace
{
	const wchar_t* kAlias = L"sfx";
	const DWORD kCooldownMs = 120;	// 이 시간 안에 새 재생 요청이 와도 지금 소리를 끊지 않고 무시함

	bool g_isOpen = false;
	bool g_loop = false;
	int g_generation = 0;
	DWORD g_lastPlayTick = 0;

	std::wstring Utf8ToWide(const char* utf8)
	{
		int wideLen = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, NULL, 0);
		if (wideLen <= 0)
			return std::wstring();

		std::vector<wchar_t> wide((size_t)wideLen);
		MultiByteToWideChar(CP_UTF8, 0, utf8, -1, &wide[0], wideLen);
		return std::wstring(&wide[0]);
	}

	// 채널 번호는 더 이상 없지만(단일 채널), 재사용될 때마다 올라가는 세대값으로 오래된 핸들의
	// StopSoundEffect가 그 사이 새로 재생된 엉뚱한 소리를 끊어버리는 것을 막는다.
	SoundHandle MakeHandle(int generation)
	{
		return generation;
	}

	void CloseChannel()
	{
		std::wstring stopCmd = std::wstring(L"stop ") + kAlias;
		std::wstring closeCmd = std::wstring(L"close ") + kAlias;
		mciSendStringW(stopCmd.c_str(), NULL, 0, NULL);
		mciSendStringW(closeCmd.c_str(), NULL, 0, NULL);
		g_isOpen = false;
	}

	float g_volume = 1.0f;

	void ApplyVolume()
	{
		wchar_t cmd[64];
		swprintf(cmd, 64, L"setaudio %ls volume to %d", kAlias, (int)(g_volume * 1000.0f));
		mciSendStringW(cmd, NULL, 0, NULL);
	}
}

SoundHandle PlaySoundEffect(const char* path, bool loop)
{
	std::wstring widePath = Utf8ToWide(path);
	if (widePath.empty())
		return 0;

	DWORD now = timeGetTime();
	if (g_isOpen && (now - g_lastPlayTick) < kCooldownMs)
		return 0;	// 쿨타임 중 - 지금 들리는 소리를 끊지 않고 이번 요청은 그냥 무시

	if (g_isOpen)
		CloseChannel();

	std::wstring openCmd = L"open \"" + widePath + L"\" type waveaudio alias " + kAlias;
	MCIERROR openErr = mciSendStringW(openCmd.c_str(), NULL, 0, NULL);
	if (openErr != 0)
	{
		DebugPrintMciError(openCmd.c_str(), openErr);
		return 0;	// 파일이 없거나 열기 실패 - 조용히 무시
	}

	++g_generation;
	g_isOpen = true;
	g_loop = loop;
	g_lastPlayTick = now;

	ApplyVolume();

	// waveaudio MCI 드라이버는 "play ... repeat"를 지원하지 않는다(MCIERR_UNSUPPORTED_FUNCTION로 거부됨) -
	// 그래서 loop는 UpdateSounds()가 매 프레임 재생 상태를 감시하다가 끝날 때마다 처음부터 다시 play해서 흉내낸다.
	std::wstring playCmd = std::wstring(L"play ") + kAlias;
	MCIERROR playErr = mciSendStringW(playCmd.c_str(), NULL, 0, NULL);
	DebugPrintMciError(playCmd.c_str(), playErr);

	return MakeHandle(g_generation);
}

void StopSoundEffect(SoundHandle handle)
{
	if (handle <= 0 || !g_isOpen || handle != g_generation)
		return;	// 이미 다른 소리로 교체된 뒤라면(세대가 다름) 엉뚱한 소리를 끊지 않도록 무시

	CloseChannel();
}

void StopAllSounds()
{
	if (g_isOpen)
		CloseChannel();
}

void UpdateSounds()
{
	if (!g_isOpen || !g_loop)
		return;

	std::wstring statusCmd = std::wstring(L"status ") + kAlias + L" mode";
	wchar_t modeBuf[32] = L"";
	mciSendStringW(statusCmd.c_str(), modeBuf, 32, NULL);

	// 재생이 끝까지 가서 "stopped"가 되면(일시정지와 구분됨) 처음부터 다시 재생해서 루프를 흉내낸다
	if (wcscmp(modeBuf, L"stopped") == 0)
	{
		std::wstring playCmd = std::wstring(L"play ") + kAlias + L" from 0";
		mciSendStringW(playCmd.c_str(), NULL, 0, NULL);
	}
}

void AdjustSoundVolume(float delta)
{
	g_volume += delta;
	if (g_volume < 0.0f)
		g_volume = 0.0f;
	if (g_volume > 1.0f)
		g_volume = 1.0f;

	if (g_isOpen)
		ApplyVolume();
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

void UpdateSounds()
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
