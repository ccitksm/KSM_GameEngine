#ifndef GAME_SOUND_H
#define GAME_SOUND_H

typedef int SoundHandle;

SoundHandle PlaySoundEffect(const char* path, bool loop = false);

void StopSoundEffect(SoundHandle handle);

void StopAllSounds();

void UpdateSounds();

void PlayBackgroundMusic(const char* path);
void StopBackgroundMusic();
void UpdateBackgroundMusic();

void AdjustSoundVolume(float delta);
float GetSoundVolume();

#endif
