#ifndef GAME_SOUND_H
#define GAME_SOUND_H

typedef int SoundHandle;

SoundHandle PlaySoundEffect(const char* path, bool loop = false);

void StopSoundEffect(SoundHandle handle);

void StopAllSounds();

void UpdateSounds();

void AdjustSoundVolume(float delta);
float GetSoundVolume();

#endif
