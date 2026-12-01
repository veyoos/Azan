// Playback stubs for the preview harness (the real app uses MCI on Windows).
#include "app.h"
#include "audio.h"
namespace audio {
bool PlayFile(const std::wstring&, int) { return true; }
void Stop() {}
bool IsPlaying() { return false; }
void SetVolume(int) {}
std::wstring LastError() { return L""; }
}
void PlayAzanSlot(int) {}
void StopAzan() {}
void AzanTick() {}

// The title-bar menu needs the real window; the preview never opens it.
void ShowAppMenu(HWND) {}
