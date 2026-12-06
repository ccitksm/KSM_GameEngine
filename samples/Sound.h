#ifndef GAME_SOUND_H
#define GAME_SOUND_H

// 0은 "재생 실패/없음"을 의미하는 무효 핸들
typedef int SoundHandle;

// WAV 파일 재생. 파일이 없으면 조용히 무시한다(크래시 없음, 0 리턴).
// 단일 채널 - 여러 소리가 겹치면 치지직거린다는 피드백으로 한 번에 하나만 재생되고, 새 소리가
// 요청되면 보통 지금 소리를 끊고 교체한다(단, 아주 짧은 쿨타임(kCooldownMs) 안에 연달아 들어온
// 요청은 지금 소리를 끊지 않고 그냥 무시해서 너무 빠른 재트리거로 인한 끊김을 줄인다).
// loop가 true면 StopSoundEffect(handle)을 부를 때까지 반복 재생된다.
// 리턴된 핸들은 같은 소리를 나중에 멈추고 싶을 때만 쓰면 되고, 그 사이 다른 소리로 교체됐다면 예전 핸들로의 Stop은 조용히 무시된다.
SoundHandle PlaySoundEffect(const char* path, bool loop = false);

// handle이 가리키는 소리가 아직 그대로 재생 중이면 멈춘다(그 사이 다른 소리로 교체됐으면 무시).
void StopSoundEffect(SoundHandle handle);

// 재생 중인 소리를 멈춘다(스테이지 재시작/전환처럼 화면에 있던 소리를 끊어야 할 때).
void StopAllSounds();

// 매 프레임 호출 필요: loop로 재생 중인 소리가 끝까지 재생되어 멈췄으면 처음부터 다시 재생시켜 루프를 흉내낸다
// (MCI waveaudio 드라이버가 "play repeat"을 지원하지 않아서 직접 감시해야 함).
void UpdateSounds();

// 전역 재생 볼륨 조절(0.0~1.0). 현재 값에 상대적으로 delta만큼 더하고 범위를 벗어나면 clamp.
// 지금 재생 중인 소리에도 즉시 반영된다.
void AdjustSoundVolume(float delta);
float GetSoundVolume();

#endif
