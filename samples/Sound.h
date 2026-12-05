#ifndef GAME_SOUND_H
#define GAME_SOUND_H

// 0은 "재생 실패/없음"을 의미하는 무효 핸들
typedef int SoundHandle;

// WAV 파일 재생. 파일이 없으면 조용히 무시한다(크래시 없음, 0 리턴).
// 여러 채널을 돌려써서 서로 다른 소리는 실제로 동시에 들린다(Windows PlaySound와 달리 한 채널이 다른 채널을 끊지 않음).
// loop가 true면 StopSoundEffect(handle)을 부를 때까지 반복 재생된다.
// 리턴된 핸들은 같은 소리를 나중에 멈추고 싶을 때만 쓰면 되고, 채널이 재사용되면 예전 핸들로의 Stop은 조용히 무시된다.
SoundHandle PlaySoundEffect(const char* path, bool loop = false);

// handle이 가리키는 채널이 아직 그 사운드를 재생 중이면 멈춘다(다른 채널에는 영향 없음).
void StopSoundEffect(SoundHandle handle);

// 재생 중인 모든 채널을 멈춘다(스테이지 재시작/전환처럼 화면에 있던 소리를 전부 끊어야 할 때).
void StopAllSounds();

// 전역 재생 볼륨 조절(0.0~1.0). 현재 값에 상대적으로 delta만큼 더하고 범위를 벗어나면 clamp.
// 지금 재생 중인 채널들에도 즉시 반영된다.
void AdjustSoundVolume(float delta);
float GetSoundVolume();

#endif
