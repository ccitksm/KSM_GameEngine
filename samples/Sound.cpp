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

namespace
{
	const wchar_t* kAlias = L"sfx";
	const DWORD kCooldownMs = 120;

	bool g_isOpen = false;
	bool g_loop = false;
	int g_generation = 0;
	DWORD g_lastPlayTick = 0;

	const wchar_t* kBgmAlias = L"bgm";
	bool g_bgmIsOpen = false;

	std::wstring Utf8ToWide(const char* utf8)
	{
		int wideLen = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, NULL, 0);
		if (wideLen <= 0)
			return std::wstring();

		std::vector<wchar_t> wide((size_t)wideLen);
		MultiByteToWideChar(CP_UTF8, 0, utf8, -1, &wide[0], wideLen);
		return std::wstring(&wide[0]);
	}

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

		if (g_bgmIsOpen)
		{
			wchar_t bgmCmd[64];
			swprintf(bgmCmd, 64, L"setaudio %ls volume to %d", kBgmAlias, (int)(g_volume * 1000.0f));
			mciSendStringW(bgmCmd, NULL, 0, NULL);
		}
	}
}

SoundHandle PlaySoundEffect(const char* path, bool loop)
{
	std::wstring widePath = Utf8ToWide(path);
	if (widePath.empty())
		return 0;

	DWORD now = timeGetTime();
	if (g_isOpen && (now - g_lastPlayTick) < kCooldownMs)
		return 0;

	if (g_isOpen)
		CloseChannel();

	std::wstring openCmd = L"open \"" + widePath + L"\" type waveaudio alias " + kAlias;
	MCIERROR openErr = mciSendStringW(openCmd.c_str(), NULL, 0, NULL);
	if (openErr != 0)
	{
		DebugPrintMciError(openCmd.c_str(), openErr);
		return 0;
	}

	++g_generation;
	g_isOpen = true;
	g_loop = loop;
	g_lastPlayTick = now;

	ApplyVolume();

	std::wstring playCmd = std::wstring(L"play ") + kAlias;
	MCIERROR playErr = mciSendStringW(playCmd.c_str(), NULL, 0, NULL);
	DebugPrintMciError(playCmd.c_str(), playErr);

	return MakeHandle(g_generation);
}

void StopSoundEffect(SoundHandle handle)
{
	if (handle <= 0 || !g_isOpen || handle != g_generation)
		return;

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

	if (wcscmp(modeBuf, L"stopped") == 0)
	{
		std::wstring playCmd = std::wstring(L"play ") + kAlias + L" from 0";
		mciSendStringW(playCmd.c_str(), NULL, 0, NULL);
	}
}

void PlayBackgroundMusic(const char* path)
{
	if (g_bgmIsOpen)
		return;

	std::wstring widePath = Utf8ToWide(path);
	if (widePath.empty())
		return;

	std::wstring openCmd = L"open \"" + widePath + L"\" alias " + kBgmAlias;
	MCIERROR openErr = mciSendStringW(openCmd.c_str(), NULL, 0, NULL);
	if (openErr != 0)
	{
		DebugPrintMciError(openCmd.c_str(), openErr);
		return;
	}

	g_bgmIsOpen = true;
	ApplyVolume();

	std::wstring playCmd = std::wstring(L"play ") + kBgmAlias;
	MCIERROR playErr = mciSendStringW(playCmd.c_str(), NULL, 0, NULL);
	DebugPrintMciError(playCmd.c_str(), playErr);
}

void StopBackgroundMusic()
{
	if (!g_bgmIsOpen)
		return;

	std::wstring stopCmd = std::wstring(L"stop ") + kBgmAlias;
	std::wstring closeCmd = std::wstring(L"close ") + kBgmAlias;
	mciSendStringW(stopCmd.c_str(), NULL, 0, NULL);
	mciSendStringW(closeCmd.c_str(), NULL, 0, NULL);
	g_bgmIsOpen = false;
}

void UpdateBackgroundMusic()
{
	if (!g_bgmIsOpen)
		return;

	std::wstring statusCmd = std::wstring(L"status ") + kBgmAlias + L" mode";
	wchar_t modeBuf[32] = L"";
	mciSendStringW(statusCmd.c_str(), modeBuf, 32, NULL);

	if (wcscmp(modeBuf, L"stopped") == 0)
	{
		std::wstring playCmd = std::wstring(L"play ") + kBgmAlias + L" from 0";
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

void PlayBackgroundMusic(const char*)
{
}

void StopBackgroundMusic()
{
}

void UpdateBackgroundMusic()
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
