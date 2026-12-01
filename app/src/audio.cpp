#include "audio.h"
#include <mmsystem.h>

namespace audio {

namespace {
bool gOpen = false;      // the azan stream ("azanyar")
bool gOpen2 = false;     // the salavat stream ("azanyar2")
std::wstring gErr;

void CloseAlias(const wchar_t* alias, bool& open) {
    if (!open) return;
    std::wstring cmd = std::wstring(L"close ") + alias;
    mciSendStringW(cmd.c_str(), nullptr, 0, nullptr);
    open = false;
}

bool IsAliasPlaying(const wchar_t* alias, bool open) {
    if (!open) return false;
    wchar_t buf[64] = {0};
    std::wstring cmd = std::wstring(L"status ") + alias + L" mode";
    if (mciSendStringW(cmd.c_str(), buf, 63, nullptr)) return false;
    std::wstring mode(buf);
    return mode == L"playing" || mode == L"paused" || mode == L"seeking";
}

void AliasVolume(const wchar_t* alias, bool open, int volumePercent) {
    if (!open) return;
    volumePercent = std::max(0, std::min(100, volumePercent));
    std::wstring cmd = std::wstring(L"setaudio ") + alias + L" volume to " +
                       std::to_wstring(volumePercent * 10);
    mciSendStringW(cmd.c_str(), nullptr, 0, nullptr);
}

bool PlayOnAlias(const std::wstring& path, int volumePercent, const wchar_t* alias,
                 bool& open) {
    CloseAlias(alias, open);
    gErr.clear();
    if (!util::FileExists(path)) {
        gErr = L"فایل صوتی یافت نشد: " + path;
        return false;
    }
    wchar_t shortPath[MAX_PATH * 2] = {0};
    std::wstring use = path;
    if (GetShortPathNameW(path.c_str(), shortPath, MAX_PATH * 2) && shortPath[0])
        use = shortPath;

    std::wstring openCmd = L"open \"" + use + L"\" type mpegvideo alias " + alias;
    MCIERROR e = mciSendStringW(openCmd.c_str(), nullptr, 0, nullptr);
    if (e) {
        std::wstring open2 = L"open \"" + use + L"\" alias " + alias;
        e = mciSendStringW(open2.c_str(), nullptr, 0, nullptr);
    }
    if (e) {
        gErr = util::Format(L"خطای پخش فایل صوتی (کد %d)", (int)e);
        return false;
    }
    open = true;
    AliasVolume(alias, open, volumePercent);
    std::wstring play = std::wstring(L"play ") + alias;
    e = mciSendStringW(play.c_str(), nullptr, 0, nullptr);
    if (e) {
        gErr = util::Format(L"خطای شروع پخش (کد %d)", (int)e);
        CloseAlias(alias, open);
        return false;
    }
    return true;
}

} // namespace

void Stop() { CloseAlias(L"azanyar", gOpen); }

void StopSalavat() { CloseAlias(L"azanyar2", gOpen2); }

bool IsPlaying() { return IsAliasPlaying(L"azanyar", gOpen); }

void SetVolume(int volumePercent) { AliasVolume(L"azanyar", gOpen, volumePercent); }

bool PlayFile(const std::wstring& path, int volumePercent) {
    return PlayOnAlias(path, volumePercent, L"azanyar", gOpen);
}

bool PlaySalavat(const std::wstring& path, int volumePercent) {
    return PlayOnAlias(path, volumePercent, L"azanyar2", gOpen2);
}

std::wstring LastError() { return gErr; }

} // namespace audio
