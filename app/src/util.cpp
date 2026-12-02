#include "common.h"

namespace util {

std::wstring Utf8ToWide(const std::string& s) {
    if (s.empty()) return std::wstring();
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring out(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &out[0], n);
    return out;
}

std::string WideToUtf8(const std::wstring& s) {
    if (s.empty()) return std::string();
    int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0, nullptr, nullptr);
    std::string out(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), &out[0], n, nullptr, nullptr);
    return out;
}

std::wstring FaDigits(const std::wstring& s) {
    static const wchar_t* fa = L"۰۱۲۳۴۵۶۷۸۹";
    std::wstring out(s);
    for (auto& c : out) if (c >= L'0' && c <= L'9') c = fa[c - L'0'];
    return out;
}

std::wstring FaDigits(int value) { return FaDigits(std::to_wstring(value)); }

std::wstring Pad2(int v) {
    wchar_t b[8];
    swprintf(b, 8, L"%02d", v);
    return b;
}

std::wstring Trim(const std::wstring& s) {
    size_t a = s.find_first_not_of(L" \t\r\n");
    if (a == std::wstring::npos) return L"";
    size_t b = s.find_last_not_of(L" \t\r\n");
    return s.substr(a, b - a + 1);
}

std::wstring Lower(const std::wstring& s) {
    std::wstring o(s);
    for (auto& c : o) if (c >= L'A' && c <= L'Z') c = c - L'A' + L'a';
    return o;
}

bool ContainsNoCase(const std::wstring& hay, const std::wstring& needle) {
    if (needle.empty()) return true;
    std::wstring h = Lower(hay), n = Lower(needle);
    return h.find(n) != std::wstring::npos;
}

std::wstring ExeDir() {
    wchar_t buf[MAX_PATH * 2];
    GetModuleFileNameW(nullptr, buf, MAX_PATH * 2);
    std::wstring p(buf);
    size_t pos = p.find_last_of(L"\\/");
    return pos == std::wstring::npos ? L"." : p.substr(0, pos);
}

std::wstring DataDir() {
    static std::wstring cached;
    if (!cached.empty()) return cached;
    wchar_t buf[MAX_PATH * 2];
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, buf))) {
        cached = JoinPath(buf, L"AzanYar");
    } else {
        cached = JoinPath(ExeDir(), L"data");
    }
    MakeDirs(cached);
    MakeDirs(JoinPath(cached, L"azans"));
    return cached;
}

std::wstring JoinPath(const std::wstring& a, const std::wstring& b) {
    if (a.empty()) return b;
    if (a.back() == L'\\' || a.back() == L'/') return a + b;
    return a + L"\\" + b;
}

bool FileExists(const std::wstring& path) {
    if (path.empty()) return false;
    DWORD a = GetFileAttributesW(path.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

bool DirExists(const std::wstring& path) {
    DWORD a = GetFileAttributesW(path.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

bool MakeDirs(const std::wstring& path) {
    if (path.empty() || DirExists(path)) return true;
    std::wstring parent = path;
    size_t pos = parent.find_last_of(L"\\/");
    if (pos != std::wstring::npos && pos > 2) MakeDirs(parent.substr(0, pos));
    return CreateDirectoryW(path.c_str(), nullptr) != 0 || GetLastError() == ERROR_ALREADY_EXISTS;
}

bool ReadFileUtf8(const std::wstring& path, std::string& out) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size{};
    GetFileSizeEx(h, &size);
    out.resize((size_t)size.QuadPart);
    DWORD read = 0;
    BOOL ok = ReadFile(h, out.data(), (DWORD)out.size(), &read, nullptr);
    CloseHandle(h);
    if (!ok) return false;
    out.resize(read);
    // strip UTF-8 BOM
    if (out.size() >= 3 && (unsigned char)out[0] == 0xEF && (unsigned char)out[1] == 0xBB &&
        (unsigned char)out[2] == 0xBF)
        out.erase(0, 3);
    return true;
}

bool WriteFileUtf8(const std::wstring& path, const std::string& data, bool atomic) {
    std::wstring tmp = atomic ? path + L".tmp" : path;
    HANDLE h = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr,
                           CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    BOOL ok = WriteFile(h, data.data(), (DWORD)data.size(), &written, nullptr);
    CloseHandle(h);
    if (!ok) return false;
    if (atomic) {
        if (!MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) return false;
    }
    return true;
}

std::vector<std::wstring> ListFiles(const std::wstring& dir, const std::wstring& ext) {
    std::vector<std::wstring> out;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(JoinPath(dir, L"*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return out;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        std::wstring name = fd.cFileName;
        if (!ext.empty()) {
            std::wstring le = Lower(name), xe = Lower(ext);
            if (le.size() < xe.size() || le.compare(le.size() - xe.size(), xe.size(), xe) != 0)
                continue;
        }
        out.push_back(JoinPath(dir, name));
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    std::sort(out.begin(), out.end());
    return out;
}

bool CopyFileTo(const std::wstring& src, const std::wstring& dst) {
    return CopyFileW(src.c_str(), dst.c_str(), FALSE) != 0;
}

std::wstring Format(const wchar_t* fmt, ...) {
    wchar_t buf[2048];
    va_list ap;
    va_start(ap, fmt);
    _vsnwprintf(buf, 2047, fmt, ap);
    va_end(ap);
    buf[2047] = 0;
    return buf;
}

} // namespace util

// ===========================================================================
//  Settings - tiny hand written JSON (numbers, strings, bools, flat object)
// ===========================================================================
namespace {

std::string JStr(const std::wstring& s) {
    std::string u = util::WideToUtf8(s), out = "\"";
    for (char c : u) {
        if (c == '"' || c == '\\') { out += '\\'; out += c; }
        else if ((unsigned char)c < 0x20) { char b[8]; sprintf(b, "\\u%04x", c); out += b; }
        else out += c;
    }
    return out + "\"";
}

} // namespace

std::wstring Settings::ToJson() const {
    std::string j = "{\n";
    j += "  \"cityIndex\": " + std::to_string(cityIndex) + ",\n";
    j += std::string("  \"manualLocation\": ") + (manualLocation ? "true" : "false") + ",\n";
    j += "  \"manualLat\": " + std::to_string(manualLat) + ",\n";
    j += "  \"manualLon\": " + std::to_string(manualLon) + ",\n";
    j += "  \"tzOffsetMin\": " + std::to_string(tzOffsetMin) + ",\n";
    j += "  \"method\": " + std::to_string(method) + ",\n";
    j += "  \"asrJuristic\": " + std::to_string(asrJuristic) + ",\n";
    j += "  \"hijriAdjust\": " + std::to_string(hijriAdjust) + ",\n";
    for (int i = 0; i < 4; i++) {
        j += "  \"azan" + std::to_string(i) + "On\": " + (azanEnabled[i] ? "true" : "false") + ",\n";
        j += "  \"azan" + std::to_string(i) + "File\": " + JStr(azanFile[i]) + ",\n";
    }
    j += "  \"volume\": " + std::to_string(volume) + ",\n";
    j += std::string("  \"showAzanPopup\": ") + (showAzanPopup ? "true" : "false") + ",\n";
    j += std::string("  \"preReminder\": ") + (preReminder ? "true" : "false") + ",\n";
    j += std::string("  \"preReminderMin\": ") + std::to_string(preReminderMin) + ",\n";
    j += std::string("  \"playSalavat\": ") + (playSalavat ? "true" : "false") + ",\n";
    j += std::string("  \"salavatVolume\": ") + std::to_string(salavatVolume) + ",\n";
    j += std::string("  \"showHijri\": ") + (showHijri ? "true" : "false") + ",\n";
    j += std::string("  \"convertDigits\": ") + (convertDigits ? "true" : "false") + ",\n";
    j += "  \"theme\": " + std::to_string(theme) + ",\n";
    j += std::string("  \"startWithWindows\": ") + (startWithWindows ? "true" : "false") + ",\n";
    j += std::string("  \"minimizeToTray\": ") + (minimizeToTray ? "true" : "false") + ",\n";
    j += std::string("  \"showOccasions\": ") + (showOccasions ? "true" : "false") + "\n";
    j += "}\n";
    return util::Utf8ToWide(j);
}

namespace {

// extremely small JSON reader: returns flattened key -> raw value (string/number/bool)
std::map<std::wstring, std::wstring> FlatJson(const std::wstring& t) {
    std::map<std::wstring, std::wstring> m;
    size_t i = 0;
    while (i < t.size()) {
        size_t q1 = t.find(L'"', i);
        if (q1 == std::wstring::npos) break;
        size_t q2 = q1 + 1;
        std::wstring key;
        while (q2 < t.size() && t[q2] != L'"') {
            if (t[q2] == L'\\' && q2 + 1 < t.size()) { key += t[q2 + 1]; q2 += 2; }
            else key += t[q2++];
        }
        size_t colon = t.find(L':', q2);
        if (colon == std::wstring::npos) break;
        size_t v = t.find_first_not_of(L" \t\r\n", colon + 1);
        if (v == std::wstring::npos) break;
        std::wstring val;
        if (t[v] == L'"') {
            size_t e = v + 1;
            while (e < t.size() && t[e] != L'"') {
                if (t[e] == L'\\' && e + 1 < t.size()) {
                    wchar_t c = t[e + 1];
                    if (c == L'n') val += L'\n';
                    else if (c == L't') val += L'\t';
                    else if (c == L'r') val += L'\r';
                    else if (c == L'u') {
                        if (e + 5 < t.size()) {
                            int code = (int)wcstol(t.substr(e + 2, 4).c_str(), nullptr, 16);
                            val += (wchar_t)code;
                            e += 6;
                            continue;
                        }
                    } else val += c;
                    e += 2;
                } else val += t[e++];
            }
            m[key] = val;
            i = e + 1;
        } else {
            size_t e = v;
            while (e < t.size() && t[e] != L',' && t[e] != L'}' && t[e] != L'\n') e++;
            m[key] = util::Trim(t.substr(v, e - v));
            i = e;
        }
    }
    return m;
}

bool B(const std::wstring& s) { return s == L"true" || s == L"1"; }

} // namespace

bool Settings::FromJson(const std::wstring& text) {
    auto m = FlatJson(text);
    if (m.empty()) return false;
    auto num = [&](const wchar_t* k, int def) {
        auto it = m.find(k);
        return it == m.end() ? def : (int)_wtof(it->second.c_str());
    };
    auto dbl = [&](const wchar_t* k, double def) {
        auto it = m.find(k);
        return it == m.end() ? def : _wtof(it->second.c_str());
    };
    auto str = [&](const wchar_t* k, const std::wstring& def) {
        auto it = m.find(k);
        return it == m.end() ? def : it->second;
    };
    auto bl = [&](const wchar_t* k, bool def) {
        auto it = m.find(k);
        return it == m.end() ? def : B(it->second);
    };
    // -1 means "not set yet"; it is resolved to the default city once the prayer
    // table is available (see LoadSettings in main.cpp), so a stale value from an
    // older city list can never point at the wrong province.
    {
        int saved = num(L"cityIndex", -1);
        cityIndex = (saved >= 0 && saved < kCityCount) ? saved : -1;
    }
    manualLocation = bl(L"manualLocation", manualLocation);
    manualLat = dbl(L"manualLat", manualLat);
    manualLon = dbl(L"manualLon", manualLon);
    tzOffsetMin = num(L"tzOffsetMin", tzOffsetMin);
    method = num(L"method", method);
    asrJuristic = num(L"asrJuristic", asrJuristic);
    hijriAdjust = num(L"hijriAdjust", hijriAdjust);
    for (int i = 0; i < 4; i++) {
        wchar_t k1[32], k2[32];
        swprintf(k1, 32, L"azan%dOn", i);
        swprintf(k2, 32, L"azan%dFile", i);
        azanEnabled[i] = bl(k1, azanEnabled[i]);
        azanFile[i] = str(k2, azanFile[i]);
    }
    volume = num(L"volume", volume);
    showAzanPopup = bl(L"showAzanPopup", showAzanPopup);
    preReminder = bl(L"preReminder", preReminder);
    preReminderMin = std::max(1, std::min(60, num(L"preReminderMin", preReminderMin)));
    playSalavat = bl(L"playSalavat", playSalavat);
    salavatVolume = std::max(0, std::min(100, num(L"salavatVolume", salavatVolume)));
    showHijri = bl(L"showHijri", showHijri);
    convertDigits = bl(L"convertDigits", convertDigits);
    theme = num(L"theme", theme);
    startWithWindows = bl(L"startWithWindows", startWithWindows);
    minimizeToTray = bl(L"minimizeToTray", minimizeToTray);
    showOccasions = bl(L"showOccasions", showOccasions);
    return true;
}

Settings& Cfg() {
    static Settings s;
    return s;
}

static std::wstring SettingsPath() { return util::JoinPath(util::DataDir(), L"settings.json"); }

void LoadSettings() {
    std::string raw;
    if (util::ReadFileUtf8(SettingsPath(), raw)) Cfg().FromJson(util::Utf8ToWide(raw));
}

void SaveSettings() {
    util::WriteFileUtf8(SettingsPath(), util::WideToUtf8(Cfg().ToJson()));
}
