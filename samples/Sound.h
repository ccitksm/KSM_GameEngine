#ifndef GAME_SOUND_H
#define GAME_SOUND_H

// WAV 파일 1회 재생(fire-and-forget). 파일이 없으면 조용히 무시한다(크래시 없음).
void PlaySoundEffect(const char* path);

#endif
