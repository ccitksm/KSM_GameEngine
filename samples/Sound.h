#ifndef GAME_SOUND_H
#define GAME_SOUND_H

// WAV 파일 재생. 파일이 없으면 조용히 무시한다(크래시 없음).
// loop가 true면 StopSoundEffect()를 부를 때까지(혹은 다른 사운드가 재생될 때까지) 반복 재생된다.
void PlaySoundEffect(const char* path, bool loop = false);

// 현재 재생 중인 사운드를 즉시 멈춘다(루프 재생을 끊을 때 사용).
void StopSoundEffect();

// 전역 재생 볼륨 조절(0.0~1.0). 현재 값에 상대적으로 delta만큼 더하고 범위를 벗어나면 clamp.
void AdjustSoundVolume(float delta);
float GetSoundVolume();

#endif
