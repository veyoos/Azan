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

// Two problems are fixed before MCI sees a file:
//
//   * paths it cannot hand to the codec - non-ASCII user names, paths over
//     MAX_PATH, volumes with 8.3 names disabled.  The audio therefore always
//     plays from a plain ASCII copy in the temp folder.
//   * huge ID3v2 tags, which sit in front of the first frame.  Many MP3 files
//     carry a cover picture in that tag; MCI's MPEG splitter is known to stutter
//     or give up when it has to skip a big tag, so the tag is dropped from the
//     cached copy (the audio frames themselves are copied verbatim).  This is
//     also what "the sound keeps glitching" was.

unsigned ReadBE32(const unsigned char* p) {
    return ((unsigned)p[0] << 24) | ((unsigned)p[1] << 16) | ((unsigned)p[2] << 8) | p[3];
}
bool LooksLikeFrame(const unsigned char* d, size_t n, size_t i) {
    if (i + 4 > n) return false;
    if (d[i] != 0xFF || (d[i + 1] & 0xE0) != 0xE0) return false;
    unsigned ver = (d[i + 1] >> 3) & 3, layer = (d[i + 1] >> 1) & 3;
    unsigned bitrate = (d[i + 2] >> 4) & 0xF, srate = (d[i + 2] >> 2) & 3;
    return ver != 1 && layer == 1 && bitrate != 0 && bitrate != 15 && srate != 3;
}
size_t FirstAudioFrame(const std::string& d) {
    if (d.size() > 10 && d.compare(0, 3, "ID3") == 0) {
        // synchsafe 28 bit size
        size_t tag = 10 + (((size_t)d[6] & 0x7F) << 21) + (((size_t)d[7] & 0x7F) << 14) +
                     (((size_t)d[8] & 0x7F) << 7) + ((size_t)d[9] & 0x7F);
        if (d[5] & 0x10) tag += 10;   // footer
        if (tag < d.size() && LooksLikeFrame((const unsigned char*)d.data(), d.size(), tag))
            return tag;
        // the declared size is wrong: look for the first plausible frame instead
        for (size_t i = 10; i + 4 < d.size() && i < 262144; i++)
            if (LooksLikeFrame((const unsigned char*)d.data(), d.size(), i)) return i;
    }
    return 0;
}
bool StripId3Tag(const std::wstring& src, const std::wstring& dst) {
    std::string data;
    if (!util::ReadFileUtf8(src, data) || data.empty()) return false;
    size_t skip = FirstAudioFrame(data);
    if (skip == 0) return false;
    if (skip >= data.size()) return false;
    FILE* f = _wfopen(dst.c_str(), L"wb");
    if (!f) return false;
    size_t written = fwrite(data.data() + skip, 1, data.size() - skip, f);
    fclose(f);
    return written == data.size() - skip;
}
bool IsMp3(const std::wstring& path) {
    std::string head;
    if (!util::ReadFileUtf8(path, head)) return false;
    if (head.size() > 3 && head.compare(0, 3, "ID3") == 0) return true;
    return !head.empty() && LooksLikeFrame((const unsigned char*)head.data(), head.size(), 0);
}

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

    WIN32_FILE_ATTRIBUTE_DATA srcAttr{}, dstAttr{};
    bool haveSrc = GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &srcAttr) != 0;
    bool haveDst = GetFileAttributesExW(dest.c_str(), GetFileExInfoStandard, &dstAttr) != 0;
    // the cache is keyed on the source size: a replaced recording is refreshed
    if (haveSrc && haveDst && srcAttr.nFileSizeLow == dstAttr.nFileSizeLow) {
        // same source as before; still fine even if the tag was stripped
        return dest;
    }
    if (!haveSrc) return path;
    if (IsMp3(path)) {
        if (StripId3Tag(path, dest)) return dest;
    }
    if (util::CopyFileTo(path, dest)) return dest;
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
