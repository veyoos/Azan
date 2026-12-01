// Offline azan playback through MCI (MP3/WAV) - no network needed.
#pragma once
#include "common.h"

namespace audio {

bool PlayFile(const std::wstring& path, int volumePercent);
void Stop();
bool IsPlaying();
void SetVolume(int volumePercent);
std::wstring LastError();

} // namespace audio
