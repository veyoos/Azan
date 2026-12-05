// ---------------------------------------------------------------------------
//  اذان‌یار — Windows desktop application (Win32 + GDI+)
//  Author: معین فرزان
// ---------------------------------------------------------------------------
#include "app.h"
#include "resources.h"
#include "audio.h"
#include <mmsystem.h>
#include <dwmapi.h>

namespace {

const wchar_t* kClassName = L"AzanYarMainWindow";
const UINT_PTR kTimerClock = 1;
const UINT_PTR kTimerAzan = 2;
const int WM_TRAYICON = WM_APP + 1;
const int ID_TRAY_SHOW = 40001;
const int ID_TRAY_AZAN = 40002;
const int ID_TRAY_EXIT = 40003;

HWND gWnd = nullptr;
HICON gIconBig = nullptr;
HICON gIconSmall = nullptr;
bool gInTray = false;
bool gGdiplusReady = false;
ULONG_PTR gGdiToken = 0;
int  gPopupSlot = -1;
HWND gReminder = nullptr;          // "10 minutes to azan" countdown window
int  gReminderSlot = -1;
int  gReminderShownFor = -1;       // slot already announced by the reminder
bool gDragging = false;
POINT gDragStart{};
bool gMaximized = false;
WINDOWPLACEMENT gPlacement = {sizeof(WINDOWPLACEMENT)};
UINT gDpi = 96;

std::wstring AssetDir() { return util::JoinPath(util::ExeDir(), L"assets"); }

// The media player (MCI) is happiest with a plain ASCII path: the user data
// folder is often C:\Users\<Persian name>\AppData\..., and short (8.3) names are
// frequently disabled on modern volumes.  Copies of the recordings are therefore
// also made in a fixed ASCII folder under %LOCALAPPDATA%\Temp.
std::wstring AsciiTempAudioDir() {
    wchar_t buf[MAX_PATH * 2] = {0};
    DWORD n = GetTempPathW(MAX_PATH * 2, buf);
    std::wstring dir = (n && buf[0]) ? std::wstring(buf) : util::DataDir();
    dir = util::JoinPath(dir, L"AzanYar");
    util::MakeDirs(dir);
    return dir;
}

// ---------------------------------------------------------------------------
//  Embedded payload -> file (audio samples + font) so that the app also works
//  when it is run from a directory where resources were not unpacked.
// ---------------------------------------------------------------------------
bool ExtractResource(int id, const std::wstring& dest, const wchar_t* type) {
    HRSRC res = FindResourceW(nullptr, MAKEINTRESOURCEW(id), type);
    if (!res) return false;
    if (util::FileExists(dest) &&
        GetFileAttributesW(dest.c_str()) != INVALID_FILE_ATTRIBUTES) {
        // refresh if the files differ in size
        HGLOBAL mem = LoadResource(nullptr, res);
        DWORD size = SizeofResource(nullptr, res);
        WIN32_FILE_ATTRIBUTE_DATA fad{};
        if (mem && GetFileAttributesExW(dest.c_str(), GetFileExInfoStandard, &fad)) {
            ULONGLONG len = ((ULONGLONG)fad.nFileSizeHigh << 32) | fad.nFileSizeLow;
            if ((DWORD)len == size) return true;
        }
    }
    HGLOBAL mem = LoadResource(nullptr, res);
    DWORD size = SizeofResource(nullptr, res);
    if (!mem || !size) return false;
    const void* data = LockResource(mem);
    if (!data) return false;
    util::MakeDirs(util::JoinPath(dest, L".."));
    HANDLE h = CreateFileW(dest.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    WriteFile(h, data, size, &written, nullptr);
    CloseHandle(h);
    return written == size;
}

namespace {
HANDLE gOwnedFont = nullptr;   // AddFontMemResourceEx() handle, freed on exit
}

void EnsureBundledFiles() {
    std::wstring azanDir = util::JoinPath(AssetDir(), L"azan");
    std::wstring fontDir = util::JoinPath(AssetDir(), L"fonts");
    util::MakeDirs(azanDir);
    util::MakeDirs(fontDir);

    util::MakeDirs(util::JoinPath(util::DataDir(), L"azans"));

    // The recordings are compiled into the exe as well, so the app keeps working
    // when the install folder is read-only: they are unpacked into the data dir.
    struct Sound { int id; const wchar_t* name; };
    static const Sound kSounds[] = {
        {IDA_AZAN_HASAN, L"Hasan-Rezaeiyan.mp3"},
        {IDA_AZAN_KARIM, L"Karim-Mansori.mp3"},
        {IDA_AZAN_MEHDI, L"Mehdi-Yarrahi.mp3"},
        {IDA_AZAN_SALAVAT, L"Salavat-Emam-Reza.mp3"},
    };
    for (const Sound& snd : kSounds) {
        std::wstring dest = util::JoinPath(util::JoinPath(util::DataDir(), L"azans"), snd.name);
        ExtractResource(snd.id, dest, L"BINARY");
    }

    // Register the BYekan font.  The file is written next to the exe or, when
    // the install folder is read-only, into the user data folder.  If neither
    // copy can be produced the font is loaded straight from the exe's resources,
    // so Persian text never falls back to a Latin-only face.
    const wchar_t* kFontName = L"BYekan-Azan.ttf";
    std::wstring fontFile = util::JoinPath(fontDir, kFontName);
    if (!util::FileExists(fontFile))
        ExtractResource(IDA_FONT, fontFile, L"BINARY");
    std::wstring dataFontDir = util::JoinPath(util::DataDir(), L"fonts");
    util::MakeDirs(dataFontDir);
    std::wstring dataFont = util::JoinPath(dataFontDir, kFontName);
    if (!util::FileExists(fontFile) && !util::FileExists(dataFont))
        ExtractResource(IDA_FONT, dataFont, L"BINARY");

    int registered = 0;
    if (util::FileExists(fontFile))
        registered += AddFontResourceExW(fontFile.c_str(), FR_PRIVATE, nullptr);
    if (registered == 0 && util::FileExists(dataFont))
        registered += AddFontResourceExW(dataFont.c_str(), FR_PRIVATE, nullptr);
    if (registered == 0) {
        HRSRC res = FindResourceW(nullptr, MAKEINTRESOURCEW(IDA_FONT), RT_RCDATA);
        if (res && LoadResource(nullptr, res)) {
            const void* data = LockResource(LoadResource(nullptr, res));
            DWORD size = SizeofResource(nullptr, res);
            if (data && size) {
                DWORD n = 0;
                HANDLE h = AddFontMemResourceEx(const_cast<void*>(data), size, nullptr, &n);
                if (h) gOwnedFont = h;
            }
        }
    }
}

// Plays a bundled recording, trying every safe location in turn: the extracted
// copy in the data folder, the ASCII temp copy, then the assets next to the exe.
bool PlayBundledSound(int resId, const wchar_t* name, int volume) {
    std::wstring dataCopy = util::JoinPath(util::JoinPath(util::DataDir(), L"azans"), name);
    std::wstring tempCopy = util::JoinPath(AsciiTempAudioDir(), name);
    std::wstring exeCopy = util::JoinPath(util::JoinPath(AssetDir(), L"azan"), name);
    std::wstring candidates[] = {dataCopy, tempCopy, exeCopy};
    for (const std::wstring& c : candidates) {
        if (!util::FileExists(c)) continue;
        if (audio::PlayFile(c, volume)) return true;
    }
    // nothing usable on disk: unpack straight from the exe into the ASCII folder
    if (ExtractResource(resId, tempCopy, L"BINARY") && audio::PlayFile(tempCopy, volume))
        return true;
    return false;
}

// The default muezzin for every prayer slot is Mehdi Yarrahi.
constexpr int kDefaultAzanRes = IDA_AZAN_MEHDI;
constexpr const wchar_t* kDefaultAzanName = L"Mehdi-Yarrahi.mp3";

// Which embedded recording does this file name correspond to?  (-1 = custom)
int FindBundledAzanId(const std::wstring& path) {
    if (path.empty()) return -1;
    size_t slash = path.find_last_of(L"\\/");
    std::wstring name = slash == std::wstring::npos ? path : path.substr(slash + 1);
    if (_wcsicmp(name.c_str(), L"Hasan-Rezaeiyan.mp3") == 0) return IDA_AZAN_HASAN;
    if (_wcsicmp(name.c_str(), L"Karim-Mansori.mp3") == 0) return IDA_AZAN_KARIM;
    if (_wcsicmp(name.c_str(), L"Mehdi-Yarrahi.mp3") == 0) return IDA_AZAN_MEHDI;
    return -1;
}

// Salavat of Imam Reza, with the same fallbacks as the azan recordings.
bool PlayBundledSalavat() {
    const wchar_t* name = L"Salavat-Emam-Reza.mp3";
    std::wstring dataCopy = util::JoinPath(util::JoinPath(util::DataDir(), L"azans"), name);
    std::wstring tempCopy = util::JoinPath(AsciiTempAudioDir(), name);
    std::wstring exeCopy = util::JoinPath(util::JoinPath(AssetDir(), L"azan"), name);
    std::wstring candidates[] = {dataCopy, tempCopy, exeCopy};
    for (const std::wstring& c : candidates)
        if (util::FileExists(c) && audio::PlaySalavat(c, Cfg().salavatVolume)) return true;
    if (ExtractResource(IDA_AZAN_SALAVAT, tempCopy, L"BINARY"))
        return audio::PlaySalavat(tempCopy, Cfg().salavatVolume);
    return false;
}

std::wstring DefaultAzanFile() {
    std::wstring inData = util::JoinPath(util::JoinPath(util::DataDir(), L"azans"),
                                        kDefaultAzanName);
    if (util::FileExists(inData)) return inData;
    std::wstring inTemp = util::JoinPath(AsciiTempAudioDir(), kDefaultAzanName);
    if (util::FileExists(inTemp)) return inTemp;
    std::wstring p = util::JoinPath(util::JoinPath(AssetDir(), L"azan"), kDefaultAzanName);
    if (util::FileExists(p)) return p;
    return L"";
}

std::wstring SalavatFile() {
    std::wstring inData = util::JoinPath(util::JoinPath(util::DataDir(), L"azans"),
                                        L"Salavat-Emam-Reza.mp3");
    if (util::FileExists(inData)) return inData;
    std::wstring p = util::JoinPath(util::JoinPath(AssetDir(), L"azan"),
                                    L"Salavat-Emam-Reza.mp3");
    if (util::FileExists(p)) return p;
    return L"";
}

// ---------------------------------------------------------------------------
void ShowAzanPopup(int slot);
void HideAzanPopup();
void UpdateTray();

void LayoutPopup(HWND hPopup) {
    if (!hPopup) return;
    int w = (int)(380 * (gDpi / 96.0));
    int h = (int)(230 * (gDpi / 96.0));
    int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
    SetWindowPos(hPopup, HWND_TOPMOST, sw - w - (int)(16 * gDpi / 96.0),
                 sh - h - (int)(56 * gDpi / 96.0), w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

// ---------------------------------------------------------------------------
//  Custom drawn window (WS_EX_LAYERED free, WM_ERASEBKGND suppressed)
// ---------------------------------------------------------------------------
void DrawToWindow(HWND hwnd, HDC hdcIn) {
    AppState& a = App();
    RECT rc;
    GetClientRect(hwnd, &rc);
    int w = rc.right - rc.left, h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) return;

    HDC hdc = hdcIn ? hdcIn : GetDC(hwnd);
    HDC mem = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
    HGDIOBJ old = SelectObject(mem, bmp);

    {
        gd::Graphics g(mem);
        g.SetSmoothingMode(gd::SmoothingModeAntiAlias);
        g.SetPixelOffsetMode(gd::PixelOffsetModeHalf);
        g.SetTextRenderingHint(gd::TextRenderingHintAntiAliasGridFit);
        g.SetInterpolationMode(gd::InterpolationModeHighQualityBicubic);
        ui::BeginFrame();
        DrawShell(g, gd::RectF(0, 0, (float)w, (float)h));
        ui::EndFrame();
    }

    BitBlt(hdc, 0, 0, w, h, mem, 0, 0, SRCCOPY);
    SelectObject(mem, old);
    DeleteObject(bmp);
    DeleteDC(mem);
    if (!hdcIn) ReleaseDC(hwnd, hdc);
}

} // namespace

// ---------------------------------------------------------------------------
//  Pre-azan reminder:  a small always-on-top window that counts the seconds
//  remaining until the next azan and plays the salavat.
// ---------------------------------------------------------------------------
const wchar_t* kReminderClass = L"AzanYarReminder";

void PaintReminder(HWND hwnd) {
    RECT rc;
    GetClientRect(hwnd, &rc);
    int w = rc.right, h = rc.bottom;
    HDC hdc = GetDC(hwnd);
    HDC mem = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
    HGDIOBJ old = SelectObject(mem, bmp);
    {
        gd::Graphics g(mem);
        g.SetSmoothingMode(gd::SmoothingModeAntiAlias);
        g.SetTextRenderingHint(gd::TextRenderingHintAntiAliasGridFit);
        ui::BeginFrame();
        int hit = DrawReminderCard(g, gd::RectF(1, 1, (float)w - 2, (float)h - 2),
                                   gReminderSlot >= 0 ? gReminderSlot : 0, Cfg().playSalavat);
        ui::EndFrame();
        if (hit == 1) PostMessageW(hwnd, WM_COMMAND, ID_REMIND_AZAN, 0);
        else if (hit == 2) PostMessageW(hwnd, WM_CLOSE, 0, 0);
    }
    BitBlt(hdc, 0, 0, w, h, mem, 0, 0, SRCCOPY);
    SelectObject(mem, old);
    DeleteObject(bmp);
    DeleteDC(mem);
    ReleaseDC(hwnd, hdc);
}

LRESULT CALLBACK ReminderProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_ERASEBKGND: return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            BeginPaint(hwnd, &ps);
            PaintReminder(hwnd);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_LBUTTONDOWN:
            ui::In.mouse = gd::PointF((float)GET_X_LPARAM(lp), (float)GET_Y_LPARAM(lp));
            ui::In.down = true;
            ui::In.pressed = true;
            return 0;
        case WM_LBUTTONUP:
            ui::In.mouse = gd::PointF((float)GET_X_LPARAM(lp), (float)GET_Y_LPARAM(lp));
            ui::In.down = false;
            ui::In.released = true;
            ui::BeginFrame();
            PaintReminder(hwnd);
            ui::EndFrame();
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        case WM_COMMAND:
            if (LOWORD(wp) == ID_REMIND_AZAN) {
                if (gReminderSlot >= 0) PlayAzanSlot(gReminderSlot);
                HideReminderPopup();
                return 0;
            }
            break;
        case WM_TIMER:
            if (wp == 1) {
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            break;
        case WM_CLOSE:
            HideReminderPopup();
            return 0;
        default: break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

bool ReminderIsVisible();

void HideReminderPopup() {
    if (gReminder) {
        KillTimer(gReminder, 1);
        ShowWindow(gReminder, SW_HIDE);
    }
    audio::StopSalavat();
    gReminderSlot = -1;
}

bool ReminderIsVisible() { return gReminder && IsWindowVisible(gReminder); }

void ShowReminderPopup(int slot) {
    gReminderSlot = slot;
    if (!gReminder) {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = ReminderProc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = kReminderClass;
        RegisterClassExW(&wc);
        gReminder = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, kReminderClass,
                                    L"یادآوری اذان", WS_POPUP, 0, 0, 420, 250, nullptr,
                                    nullptr, GetModuleHandleW(nullptr), nullptr);
    }
    double k = gDpi / 96.0;
    int w = (int)(420 * k), h = (int)(250 * k);
    int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
    SetWindowPos(gReminder, HWND_TOPMOST, sw - w - (int)(16 * k), sh - h - (int)(56 * k), w, h,
                 SWP_NOACTIVATE | SWP_SHOWWINDOW);
    SetTimer(gReminder, 1, 1000, nullptr);   // seconds ticking
    InvalidateRect(gReminder, nullptr, FALSE);
    ShowWindow(gReminder, SW_SHOWNOACTIVATE);

    if (Cfg().playSalavat) {
        std::wstring sal = SalavatFile();
        if (!util::FileExists(sal) ||
            !audio::PlaySalavat(sal, Cfg().salavatVolume))
            PlayBundledSalavat();
    }
}

// ---------------------------------------------------------------------------
//  Azan scheduling (public API declared in app.h)
// ---------------------------------------------------------------------------

static void AzanTickWorker() {
    AppState& a = App();
    long long today = (long long)cal::TodayJdn();
    PrayerTimes t = TodayTimes();
    int now = NowMinutes();
    for (int slot = 0; slot < 3; slot++) {
        int idx = SlotPrayerIndex(slot);
        if (t.minutes[idx] == now && a.lastAzanMinute[slot] != today * 1440 + now) {
            a.lastAzanMinute[slot] = today * 1440 + now;
            if (Cfg().azanEnabled[slot]) PlayAzanSlot(slot);
        }
    }
    if (a.playingSlot >= 0 && !audio::IsPlaying() && GetTickCount64() - a.playingSince > 4000) {
        // playback finished (or failed)
        a.playingSlot = -1;
        HideAzanPopup();
    }

    // ---- reminder a few minutes before the azan --------------------------
    if (!Cfg().preReminder) {
        if (ReminderIsVisible()) HideReminderPopup();
        return;
    }
    int nowSec = NowSeconds();
    int windowSec = std::max(1, Cfg().preReminderMin) * 60;
    int soonest = -1, soonestLeft = windowSec + 1;
    for (int slot = 0; slot < 3; slot++) {
        if (!Cfg().azanEnabled[slot]) continue;
        int idx = SlotPrayerIndex(slot);
        int left = t.minutes[idx] * 60 - nowSec;
        if (left >= 0 && left <= windowSec && left < soonestLeft) {
            soonest = slot;
            soonestLeft = left;
        }
    }
    if (soonest >= 0) {
        long long stamp = today * 1440 + t.minutes[SlotPrayerIndex(soonest)];
        if (a.reminderShownFor[soonest] != stamp && a.playingSlot < 0) {
            a.reminderShownFor[soonest] = stamp;
            ShowReminderPopup(soonest);
            UpdateTray();
        }
    } else if (ReminderIsVisible()) {
        // the announced azan has passed (or was switched off)
        HideReminderPopup();
    }
}

void PlayAzanSlot(int slot) {
    AppState& a = App();
    std::wstring file = Cfg().azanFile[slot];
    // A path left over from an older install (an uninstalled folder, a deleted
    // download) is not an error: the same muezzin is available inside the exe.
    if (!file.empty() && !util::FileExists(file)) file.clear();
    // The configured recording is tried first, then an embedded copy of the very
    // same muezzin, so a moved/renamed file does not break the azan.
    bool played = false;
    if (!file.empty() && util::FileExists(file)) played = audio::PlayFile(file, Cfg().volume);
    if (!played) {
        int slotId = FindBundledAzanId(file);
        int id = slotId >= 0 ? slotId : kDefaultAzanRes;
        const wchar_t* name = id == IDA_AZAN_HASAN ? L"Hasan-Rezaeiyan.mp3"
                             : id == IDA_AZAN_KARIM ? L"Karim-Mansori.mp3"
                                                    : kDefaultAzanName;
        played = PlayBundledSound(id, name, Cfg().volume);
    }
    if (!played) {
        a.Toast(audio::LastError().empty() ? L"پخش فایل اذان ممکن نشد" : audio::LastError());
        return;
    }
    a.playingSlot = slot;
    a.playingSince = GetTickCount64();
    a.needRepaint = true;
    if (Cfg().showAzanPopup) ShowAzanPopup(slot);
    UpdateTray();
}

void StopAzan() {
    AppState& a = App();
    audio::Stop();
    a.playingSlot = -1;
    HideAzanPopup();
    a.needRepaint = true;
    UpdateTray();
}

namespace {

// ---------------------------------------------------------------------------
//  Notification popup (own small window, drawn with the same neumorphic style)
// ---------------------------------------------------------------------------
const wchar_t* kPopupClass = L"AzanYarPopup";
HWND gPopup = nullptr;

void PaintPopup(HWND hwnd) {
    AppState& a = App();
    RECT rc;
    GetClientRect(hwnd, &rc);
    int w = rc.right, h = rc.bottom;
    HDC hdc = GetDC(hwnd);
    HDC mem = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
    HGDIOBJ old = SelectObject(mem, bmp);
    {
        gd::Graphics g(mem);
        g.SetSmoothingMode(gd::SmoothingModeAntiAlias);
        gd::RectF r(1, 1, (float)w - 2, (float)h - 2);
        ui::Card(g, r, 22);
        float px = 16;
        std::wstring slotName = gPopupSlot >= 0 ? SlotName(gPopupSlot) : L"اذان";
        ui::BrandMark(g, gd::RectF(r.X + r.Width - 58, r.Y + 16, 38, 38), a.S(11));
        ui::Text(g, slotName, gd::RectF(r.X + 18, r.Y + 20, r.Width - 80, 30), px + 2, Th().text,
                 ui::AlignRight);
        PrayerTimes t = TodayTimes();
        int idx = gPopupSlot >= 0 ? SlotPrayerIndex(gPopupSlot) : P_DHUHR;
        ui::Text(g, L"وقت نماز فرا رسید — ساعت " + t.Text(idx),
                 gd::RectF(r.X + 18, r.Y + 56, r.Width - 36, 24), 13, Th().textSoft,
                 ui::AlignRight);
        ui::Text(g, L"«الله اکبر» — اذان در حال پخش است",
                 gd::RectF(r.X + 18, r.Y + 82, r.Width - 36, 24), 12, Th().accentDark,
                 ui::AlignRight);
        float bw = (r.Width - 48) / 2;
        if (ui::Button(g, gd::RectF(r.X + r.Width - bw - 16, r.Y + r.Height - 60, bw, 42),
                       L"توقف اذان", 14, true, false, ui::IcoStop)) {
            PostMessageW(App().hwnd, WM_COMMAND, ID_TRAY_AZAN, 0);
        }
        if (ui::Button(g, gd::RectF(r.X + 16, r.Y + r.Height - 60, bw, 42), L"بستن", 14))
            PostMessageW(hwnd, WM_CLOSE, 0, 0);
    }
    BitBlt(hdc, 0, 0, w, h, mem, 0, 0, SRCCOPY);
    SelectObject(mem, old);
    DeleteObject(bmp);
    DeleteDC(mem);
    ReleaseDC(hwnd, hdc);
}

LRESULT CALLBACK PopupProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_ERASEBKGND: return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(hwnd, &ps);
            PaintPopup(hwnd);
            EndPaint(hwnd, &ps);
            (void)dc;
            return 0;
        }
        case WM_LBUTTONDBLCLK: {
            // double clicking the custom title bar toggles maximise, like a caption
            POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            RECT rc;
            GetClientRect(hwnd, &rc);
            float sc = App().S(1);
            if (pt.y < (int)(52 * sc) && pt.x < rc.right - (int)(150 * sc) &&
                pt.x > (int)(130 * sc)) {
                ShowWindow(hwnd, IsZoomed(hwnd) ? SW_RESTORE : SW_MAXIMIZE);
                return 0;
            }
            break;
        }
        case WM_LBUTTONDOWN: {
            ui::In.mouse = gd::PointF((float)GET_X_LPARAM(lp), (float)GET_Y_LPARAM(lp));
            ui::In.down = true;
            ui::In.pressed = true;
            return 0;
        }
        case WM_LBUTTONUP: {
            ui::In.mouse = gd::PointF((float)GET_X_LPARAM(lp), (float)GET_Y_LPARAM(lp));
            ui::In.down = false;
            ui::In.released = true;
            ui::BeginFrame();
            PaintPopup(hwnd);
            ui::EndFrame();
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_CLOSE:
            HideAzanPopup();
            return 0;
        default: break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void ShowAzanPopup(int slot) {
    if (ReminderIsVisible()) HideReminderPopup();
    gPopupSlot = slot;
    if (!gPopup) {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = PopupProc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = kPopupClass;
        wc.hbrBackground = nullptr;
        RegisterClassExW(&wc);
        gPopup = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, kPopupClass, L"اذان",
                                 WS_POPUP, 0, 0, 380, 230, nullptr, nullptr,
                                 GetModuleHandleW(nullptr), nullptr);
    }
    LayoutPopup(gPopup);
    InvalidateRect(gPopup, nullptr, FALSE);
    ShowWindow(gPopup, SW_SHOWNOACTIVATE);
}

void HideAzanPopup() {
    if (gPopup) ShowWindow(gPopup, SW_HIDE);
    gPopupSlot = -1;
}


// ---------------------------------------------------------------------------
//  Tray icon
// ---------------------------------------------------------------------------
void UpdateTray() {
    AppState& a = App();
    NOTIFYICONDATAW nid{};
    nid.cbSize = sizeof(nid);
    nid.hWnd = a.hwnd;
    nid.uID = 1;
    nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    nid.uCallbackMessage = WM_TRAYICON;
    nid.hIcon = gIconSmall;
    std::wstring tip = std::wstring(APP_NAME) + L" — اوقات شرعی و تقویم";
    wcsncpy(nid.szTip, tip.c_str(), 127);
    if (a.playingSlot >= 0)
        wcsncpy(nid.szTip, (std::wstring(APP_NAME) + L" — در حال پخش اذان").c_str(), 127);
    if (!gInTray) {
        Shell_NotifyIconW(NIM_ADD, &nid);
        gInTray = true;
    } else {
        Shell_NotifyIconW(NIM_MODIFY, &nid);
    }
}

void RemoveTray() {
    if (!gInTray) return;
    NOTIFYICONDATAW nid{};
    nid.cbSize = sizeof(nid);
    nid.hWnd = App().hwnd;
    nid.uID = 1;
    Shell_NotifyIconW(NIM_DELETE, &nid);
    gInTray = false;
}

void ShowTrayMenu() {
    HMENU menu = LoadMenuW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDR_MENU_MAIN));
    HMENU sub = GetSubMenu(menu, 0);
    if (sub) {
        // update checks
        CheckMenuItem(sub, IDM_AZAN, MF_BYCOMMAND | (App().playingSlot >= 0 ? MF_CHECKED : MF_UNCHECKED));
        POINT pt;
        GetCursorPos(&pt);
        SetForegroundWindow(App().hwnd);
        TrackPopupMenu(sub, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, pt.x, pt.y, 0, App().hwnd, nullptr);
        PostMessageW(App().hwnd, WM_NULL, 0, 0);
    }
    if (menu) DestroyMenu(menu);
}

void TrayToggleShow() {
    AppState& a = App();
    if (IsWindowVisible(a.hwnd) && !IsIconic(a.hwnd)) {
        ShowWindow(a.hwnd, SW_HIDE);
        a.trayMinimized = true;
    } else {
        ShowWindow(a.hwnd, SW_SHOW);
        ShowWindow(a.hwnd, SW_RESTORE);
        SetForegroundWindow(a.hwnd);
        a.trayMinimized = false;
    }
}

// ---------------------------------------------------------------------------
void HandleCommand(WPARAM wp) {
    AppState& a = App();
    switch (LOWORD(wp)) {
        case IDM_HOME: a.page = PageHome; break;
        case IDM_CALENDAR:
            a.calView = cal::Today();
            a.selected = cal::Today();
            a.page = PageCalendar;
            break;
        case IDM_CONTACTS: a.page = PageContacts; break;
        case IDM_AZAN: a.page = PageAzan; break;
        case IDM_SETTINGS: a.page = PageSettings; break;
        case IDM_ABOUT: a.page = PageAbout; break;
        case IDM_TODAY:
            a.calView = cal::Today();
            a.selected = cal::Today();
            a.page = PageCalendar;
            break;
        case IDM_EXIT:
            StopAzan();
            RemoveTray();
            DestroyWindow(a.hwnd);
            return;
        case ID_REMIND_AZAN:
            // "play now" of the reminder window: start this slot right away
            if (gReminderSlot >= 0 && a.playingSlot < 0) PlayAzanSlot(gReminderSlot);
            HideReminderPopup();
            break;
        case ID_TRAY_AZAN:
            if (a.playingSlot >= 0) StopAzan();
            else PlayAzanSlot(a.azanSlot);
            break;
        case ID_TRAY_SHOW: TrayToggleShow(); break;
        case ID_TRAY_EXIT: PostMessageW(a.hwnd, WM_COMMAND, IDM_EXIT, 0); break;
        default: break;
    }
    a.needRepaint = true;
    InvalidateRect(a.hwnd, nullptr, FALSE);
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    AppState& a = App();
    switch (msg) {
        case WM_CREATE: {
            a.hwnd = hwnd;
            SetTimer(hwnd, kTimerClock, 1000, nullptr);
            UpdateTray();
            return 0;
        }
        case WM_ERASEBKGND: return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(hwnd, &ps);
            DrawToWindow(hwnd, dc);
            EndPaint(hwnd, &ps);
            if (a.quitRequested) {
                a.quitRequested = false;
                PostMessageW(hwnd, WM_CLOSE, 0, 0);
            }
            return 0;
        }
        case WM_NCHITTEST: {
            // Dragging the window from the custom title bar - but the caption
            // area must not swallow the custom buttons (close / minimize /
            // theme) that live inside it.
            LRESULT hit = DefWindowProcW(hwnd, msg, wp, lp);
            if (hit == HTCLIENT) {
                POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
                ScreenToClient(hwnd, &pt);
                RECT rc;
                GetClientRect(hwnd, &rc);
                float s = a.S(1);
                // resize frames of the borderless window
                const int grip = (int)(6 * s);
                if (pt.x < grip) {
                    if (pt.y < grip) return HTTOPLEFT;
                    if (pt.y > rc.bottom - grip) return HTBOTTOMLEFT;
                    return HTLEFT;
                }
                if (pt.x > rc.right - grip) {
                    if (pt.y < grip) return HTTOPRIGHT;
                    if (pt.y > rc.bottom - grip) return HTBOTTOMRIGHT;
                    return HTRIGHT;
                }
                if (pt.y < grip) return HTTOP;
                if (pt.y > rc.bottom - grip) return HTBOTTOM;
                bool inTitle = pt.y >= 0 && pt.y < (int)(52 * s);
                // Only the free middle of the title bar drags the window.  The
                // right end holds close / minimise / menu (plus the logo) and the
                // left end the theme button, so those areas must stay clickable
                // instead of being swallowed by the caption hit test.
                bool overButtons = (pt.x > rc.right - (int)(320 * s)) ||
                                   (pt.x < (int)(120 * s));
                if (inTitle && !overButtons) return HTCAPTION;
            }
            return hit;
        }
        case WM_LBUTTONDOWN: {
            ui::In.mouse = gd::PointF((float)GET_X_LPARAM(lp), (float)GET_Y_LPARAM(lp));
            ui::In.down = true;
            ui::In.pressed = true;
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_MOUSEMOVE: {
            ui::In.mouse = gd::PointF((float)GET_X_LPARAM(lp), (float)GET_Y_LPARAM(lp));
            TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, hwnd, 0};
            TrackMouseEvent(&tme);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_MOUSELEAVE: {
            ui::In.mouse = gd::PointF(-100, -100);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_LBUTTONUP: {
            ui::In.mouse = gd::PointF((float)GET_X_LPARAM(lp), (float)GET_Y_LPARAM(lp));
            ui::In.down = false;
            ui::In.released = true;
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_MOUSEWHEEL: {
            ui::In.wheel = GET_WHEEL_DELTA_WPARAM(wp) / WHEEL_DELTA;
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_CHAR: {
            wchar_t ch = (wchar_t)wp;
            if (ch >= 32 && ch != 127) ui::In.text += ch;
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_KEYDOWN: {
            ui::In.key = (int)wp;
            if (wp == VK_ESCAPE) {
                // Esc first closes the hamburger menu, then the text focus
                if (a.appMenuOpen) a.appMenuOpen = false;
                ui::ClearFocus();
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
        case WM_TIMER: {
            if (wp == kTimerClock) {
                ui::In.wheel = 0;
                // a menu action that moves the app to the tray or ends it cannot
                // be performed while the frame is being painted
                if (a.quitRequested) {
                    a.quitRequested = false;
                    PostMessageW(hwnd, WM_CLOSE, 0, 0);
                }
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
        case WM_COMMAND: HandleCommand(wp); return 0;
        case WM_SETTINGCHANGE:
        case WM_THEMECHANGED: {
            if (Cfg().theme == 2) {
                SetTheme(2);
                App().needRepaint = true;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
        case WM_TRAYICON: {
            if (LOWORD(lp) == WM_LBUTTONUP) TrayToggleShow();
            else if (LOWORD(lp) == WM_RBUTTONUP) ShowTrayMenu();
            return 0;
        }
        case WM_SYSCOMMAND: {
            if ((wp & 0xFFF0) == SC_MINIMIZE && Cfg().minimizeToTray) {
                ShowWindow(hwnd, SW_HIDE);
                a.trayMinimized = true;
                return 0;
            }
            break;
        }
        case WM_GETMINMAXINFO: {
            MINMAXINFO* mmi = (MINMAXINFO*)lp;
            mmi->ptMinTrackSize.x = (LONG)a.S(1020);
            mmi->ptMinTrackSize.y = (LONG)a.S(680);
            return 0;
        }
        case WM_SIZE: {
            if (wp != SIZE_MINIMIZED && !gMaximized) {
                RECT rc;
                GetWindowRect(hwnd, &rc);
                gPlacement.rcNormalPosition = rc;
            }
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_DPICHANGED: {
            gDpi = HIWORD(wp);
            a.scale = gDpi / 96.0f;
            RECT* r = (RECT*)lp;
            SetWindowPos(hwnd, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_CLOSE: {
            if (Cfg().minimizeToTray) {
                ShowWindow(hwnd, SW_HIDE);
                a.trayMinimized = true;
                a.Toast(L"برنامه در سینی سیستم اجرا می‌شود");
                return 0;
            }
            StopAzan();
            RemoveTray();
            DestroyWindow(hwnd);
            return 0;
        }
        case WM_DESTROY:
            if (gOwnedFont) {
                RemoveFontMemResourceEx(gOwnedFont);
                gOwnedFont = nullptr;
            }
            KillTimer(hwnd, kTimerClock);
            PostQuitMessage(0);
            return 0;
        default: break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// Runs the queued tick work: the 1s WM_TIMER only repaints, so azan checks run
// on a dedicated timer as well.
void CALLBACK AzanTimerProc(HWND, UINT, UINT_PTR, DWORD) { AzanTickWorker(); }

} // namespace

// Menu opened by the hamburger button in the title bar (and by Alt+Space).
void ShowAppMenu(HWND hwnd) {
    HMENU menu = LoadMenuW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDR_MENU_MAIN));
    if (!menu) return;
    HMENU sub = GetSubMenu(menu, 0);
    if (sub) {
        CheckMenuItem(sub, IDM_AZAN,
                      MF_BYCOMMAND | (App().playingSlot >= 0 ? MF_CHECKED : MF_UNCHECKED));
        RECT rc;
        GetWindowRect(hwnd, &rc);
        POINT pt{rc.left + 60, rc.top + 90};
        SetForegroundWindow(hwnd);
        TrackPopupMenu(sub, TPM_LEFTALIGN | TPM_TOPALIGN, pt.x, pt.y, 0, hwnd, nullptr);
        PostMessageW(hwnd, WM_NULL, 0, 0);
    }
    DestroyMenu(menu);
}



int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, LPWSTR lpCmdLine, int) {
    // ---- single instance ---------------------------------------------------
    // Starting the app again (for example from the desktop shortcut while it is
    // already running in the tray) must not create a second copy: the running
    // window is brought to the front and the new process exits immediately.
    HANDLE instanceMutex = CreateMutexW(nullptr, TRUE, L"AzanYar.SingleInstance.v1");
    bool alreadyRunning = instanceMutex && GetLastError() == ERROR_ALREADY_EXISTS;
    if (alreadyRunning) {
        HWND existing = FindWindowW(L"AzanYarMainWindow", nullptr);
        if (existing) {
            if (IsIconic(existing)) ShowWindow(existing, SW_RESTORE);
            ShowWindow(existing, SW_SHOW);
            SetForegroundWindow(existing);
            PostMessageW(existing, WM_COMMAND, ID_TRAY_SHOW, 0);
        }
        MessageBoxW(nullptr,
                    L"برنامه اذان‌یار همین حالا باز است.\n"
                    L"می‌توانید آن را از نوار وظیفه یا سینی سیستم باز کنید.",
                    L"اذان‌یار", MB_OK | MB_ICONINFORMATION);
        if (instanceMutex) CloseHandle(instanceMutex);
        return 0;
    }

    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    gd::GdiplusStartupInput gsi;
    if (gd::GdiplusStartup(&gGdiToken, &gsi, nullptr) != gd::Ok) return 1;
    gGdiplusReady = true;

    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    gDpi = GetDpiForSystem();
    App().scale = gDpi / 96.0f;

    LoadSettings();
    // keep the Windows start-up entry in sync with the saved setting (it is on by
    // default, so a fresh installation starts with Windows without the user having
    // to visit the settings page)
    SetStartWithWindows(Cfg().startWithWindows);
    // first run (or a settings file from an older city list): use the default city
    if (!Cfg().manualLocation && Cfg().cityIndex < 0) Cfg().cityIndex = kDefaultCity;
    SetTheme(Cfg().theme);
    EnsureBundledFiles();
    if (Cfg().azanFile[0].empty() && Cfg().azanFile[1].empty() && Cfg().azanFile[2].empty()) {
        std::wstring def = DefaultAzanFile();
        for (int i = 0; i < 3; i++) Cfg().azanFile[i] = def;
        for (int i = 0; i < 3; i++) Cfg().azanEnabled[i] = true;
        SaveSettings();
    }
    App().book.Load();

    gIconBig = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(IDI_ICON_APP), IMAGE_ICON,
                                 GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), 0);
    gIconSmall = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(IDI_ICON_APP), IMAGE_ICON,
                                   GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0);

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hIcon = gIconBig;
    wc.hIconSm = gIconSmall;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = kClassName;
    wc.hbrBackground = nullptr;
    RegisterClassExW(&wc);

    int w = (int)(1240 * App().scale), h = (int)(820 * App().scale);
    int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
    // The app draws its own title bar with its own buttons, so the native caption
    // (minimise / maximise / close in the top right corner) is removed: a popup
    // frame with a thick frame keeps resizing and the drop shadow while showing no
    // system buttons at all.
    // WS_EX_APPWINDOW keeps the taskbar button and Alt+Tab entry that a plain
    // popup window would otherwise lose.
    gWnd = CreateWindowExW(WS_EX_APPWINDOW, kClassName,
                           L"اذان‌یار — اوقات شرعی، تقویم و دفترچه تلفن",
                           WS_POPUP | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX |
                               WS_CLIPCHILDREN,
                           (sw - w) / 2, (sh - h) / 2, w, h, nullptr, nullptr, hInst, nullptr);
    // rounded corners on Windows 11 (ignored on older versions)
    {
        enum { kDwmWindowCornerPreference = 33, kDwmrWindowCornerRound = 2 };
        HMODULE dwm = LoadLibraryW(L"dwmapi.dll");
        if (dwm) {
            auto set = (HRESULT(WINAPI*)(HWND, DWORD, const void*, DWORD))GetProcAddress(
                dwm, "DwmSetWindowAttribute");
            int pref = kDwmrWindowCornerRound;
            if (set) set(gWnd, kDwmWindowCornerPreference, &pref, sizeof(pref));
        }
    }
    if (!gWnd) return 1;
    App().hwnd = gWnd;

    // hidden-close-instead-of-exit behaviour is handled in WM_CLOSE

    ShowWindow(gWnd, SW_SHOW);
    UpdateWindow(gWnd);

    SetTimer(nullptr, 0, 20000, AzanTimerProc);
    AzanTickWorker();

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    audio::Stop();
    if (instanceMutex) {
        ReleaseMutex(instanceMutex);
        CloseHandle(instanceMutex);
    }
    if (gGdiplusReady) gd::GdiplusShutdown(gGdiToken);
    CoUninitialize();
    return 0;
}
