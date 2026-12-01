#include "audio.h"
#include <mmsystem.h>

namespace audio {

namespace {
bool gOpen = false;
std::wstring gErr;
DWORD gSeq = 0;
}

void Stop() {
    if (gOpen) {
        mciSendStringW(L"close azanyar", nullptr, 0, nullptr);
        gOpen = false;
    }
}

bool IsPlaying() {
    if (!gOpen) return false;
    wchar_t buf[64] = {0};
    MCIERROR e = mciSendStringW(L"status azanyar mode", buf, 63, nullptr);
    if (e) return false;
    std::wstring mode(buf);
    return mode == L"playing" || mode == L"paused" || mode == L"seeking";
}

void SetVolume(int volumePercent) {
    if (!gOpen) return;
    volumePercent = std::max(0, std::min(100, volumePercent));
    int v = volumePercent * 10;
    std::wstring cmd = L"setaudio azanyar volume to " + std::to_wstring(v);
    mciSendStringW(cmd.c_str(), nullptr, 0, nullptr);
}

bool PlayFile(const std::wstring& path, int volumePercent) {
    Stop();
    gErr.clear();
    if (!util::FileExists(path)) {
        gErr = L"فایل اذان یافت نشد: " + path;
        return false;
    }
    wchar_t shortPath[MAX_PATH * 2] = {0};
    std::wstring use = path;
    if (GetShortPathNameW(path.c_str(), shortPath, MAX_PATH * 2) && shortPath[0])
        use = shortPath;

    std::wstring open = L"open \"" + use + L"\" type mpegvideo alias azanyar";
    MCIERROR e = mciSendStringW(open.c_str(), nullptr, 0, nullptr);
    if (e) {
        std::wstring open2 = L"open \"" + use + L"\" alias azanyar";
        e = mciSendStringW(open2.c_str(), nullptr, 0, nullptr);
    }
    if (e) {
        gErr = util::Format(L"خطای پخش فایل صوتی (کد %d)", (int)e);
        return false;
    }
    gOpen = true;
    SetVolume(volumePercent);
    e = mciSendStringW(L"play azanyar", nullptr, 0, nullptr);
    if (e) {
        gErr = util::Format(L"خطای شروع پخش (کد %d)", (int)e);
        Stop();
        return false;
    }
    return true;
}

std::wstring LastError() { return gErr; }

} // namespace audio
