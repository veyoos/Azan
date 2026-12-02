// ---------------------------------------------------------------------------
//  اذان‌یار (AzanYar) - Persian (Jalali) calendar, prayer times, azan player
//  Author: معین فرزان (Moien Farzan)
//  Offline Windows desktop application, neomorphism UI, GDI+ rendering.
// ---------------------------------------------------------------------------
#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif

#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <commdlg.h>
#include <objidl.h>
#include <gdiplus.h>
#include <string>
#include <vector>
#include <map>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cstring>

// ---- application identity -------------------------------------------------
#define APP_NAME      L"اذان‌یار"
#define APP_NAME_LAT  L"AzanYar"
#define APP_VERSION   L"1.0.6"
#define APP_AUTHOR    L"معین فرزان"
#define APP_AUTHOR_LAT L"Moien Farzan"
#define APP_ID        L"MoienFarzan.AzanYar"

// ---------------------------------------------------------------------------
//  Small helpers shared by all modules
// ---------------------------------------------------------------------------
namespace util {

std::wstring Utf8ToWide(const std::string& s);
std::string  WideToUtf8(const std::wstring& s);
std::wstring FaDigits(const std::wstring& s);          // 0123 -> ۰۱۲۳
std::wstring FaDigits(int value);
std::wstring Pad2(int v);
std::wstring Trim(const std::wstring& s);
std::wstring Lower(const std::wstring& s);
bool         ContainsNoCase(const std::wstring& hay, const std::wstring& needle);
std::wstring ExeDir();
std::wstring DataDir();
std::wstring JoinPath(const std::wstring& a, const std::wstring& b);
bool         FileExists(const std::wstring& path);
bool         DirExists(const std::wstring& path);
bool         MakeDirs(const std::wstring& path);
bool         ReadFileUtf8(const std::wstring& path, std::string& out);
bool         WriteFileUtf8(const std::wstring& path, const std::string& data, bool atomic = true);
std::vector<std::wstring> ListFiles(const std::wstring& dir, const std::wstring& ext);
bool         CopyFileTo(const std::wstring& src, const std::wstring& dst);
std::wstring Format(const wchar_t* fmt, ...);

} // namespace util

// ---------------------------------------------------------------------------
//  Persistent settings
// ---------------------------------------------------------------------------
extern const int kCityCount;   // defined in prayer.cpp
extern const int kDefaultCity;

struct Settings {
    // location
    int    cityIndex   = -1;        // resolved to kDefaultCity on first run, -1 = manual
    bool   manualLocation = false;
    double manualLat   = 35.6892;
    double manualLon   = 51.3890;
    int    tzOffsetMin = 210;       // +03:30

    // prayer calculation
    int    method      = 0;         // index into kMethods (0 = Tehran)
    int    asrJuristic = 0;         // 0 = standard (Shafei), 1 = Hanafi
    int    hijriAdjust = 0;         // -2..+2 days

    // azan playback  (0 = fajr, 1 = dhuhr, 2 = asr, 3 = maghrib)
    // azan slots: 0 = fajr, 1 = dhuhr, 2 = maghrib (asr azan was removed)
    bool   azanEnabled[3] = {true, true, true};
    std::wstring azanFile[3] = {L"", L"", L""};
    int    volume      = 85;
    bool   showAzanPopup = true;
    bool   playTestOnSelect = false;

    // reminder a few minutes before the azan (countdown window + salavat)
    bool   preReminder      = true;
    int    preReminderMin   = 10;
    bool   playSalavat      = true;
    int    salavatVolume    = 90;

    // interface
    bool   showHijri   = true;
    bool   convertDigits = true;
    int    theme       = 0;         // 0 = light neumorphism, 1 = dark
    bool   startWithWindows = true;      // start with Windows by default
    bool   minimizeToTray = true;
    bool   showOccasions = true;

    std::wstring ToJson() const;
    bool FromJson(const std::wstring& text);
};

Settings& Cfg();
void      SaveSettings();
void      LoadSettings();
