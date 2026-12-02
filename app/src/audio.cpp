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

// MCI rejects paths it cannot hand to the codec: non-ASCII user names, paths over
// MAX_PATH and volumes with 8.3 names disabled are the usual culprits.  The file is
// therefore copied once to a plain ASCII file name in the temp folder, which is
// also faster to reopen than the original location.
std::wstring PlayableCopy(const std::wstring& path) {
    const wchar_t* name = wcsrchr(path.c_str(), L'\\');
    if (!name) name = wcsrchr(path.c_str(), L'/');
    name = name ? name + 1 : path.c_str();
    wchar_t temp[MAX_PATH * 2] = {0};
    DWORD n = GetTempPathW(MAX_PATH * 2, temp);
    if (!n || !temp[0]) return path;
    std::wstring dir = util::JoinPath(temp, L"AzanYar");
    util::MakeDirs(dir);
    std::wstring dest = util::JoinPath(dir, name);
    bool ascii = true;
    for (wchar_t c : path) if (c > 0x7F) { ascii = false; break; }
    bool tooLong = path.size() > 220;
    if (!ascii || tooLong) {
        WIN32_FILE_ATTRIBUTE_DATA srcAttr{}, dstAttr{};
        bool needCopy = true;
        if (GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &srcAttr) &&
            GetFileAttributesExW(dest.c_str(), GetFileExInfoStandard, &dstAttr))
            needCopy = srcAttr.nFileSizeLow != dstAttr.nFileSizeLow;
        if (needCopy && !util::CopyFileTo(path, dest)) return path;
        return dest;
    }
    return path;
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
    std::wstring use = PlayableCopy(path);
    if (use == path && GetShortPathNameW(path.c_str(), shortPath, MAX_PATH * 2) && shortPath[0])
        use = shortPath;

    // Several open strategies are tried in order: the dedicated MPEG audio parser
    // first (it skips large ID3 tags reliably), then the generic MPEG video/audio
    // mapper, then whatever the file extension resolves to.
    std::wstring attempts[] = {
        L"open \"" + use + L"\" type mpegaudio alias " + alias,
        L"open \"" + use + L"\" type mpegvideo alias " + alias,
        L"open \"" + use + L"\" alias " + alias,
    };
    MCIERROR e = 0;
    for (const std::wstring& cmd : attempts) {
        e = mciSendStringW(cmd.c_str(), nullptr, 0, nullptr);
        if (!e) break;
        std::wstring closeCmd = std::wstring(L"close ") + alias;
        mciSendStringW(closeCmd.c_str(), nullptr, 0, nullptr);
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
