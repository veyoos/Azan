// Application shell state shared by all screens.
#pragma once
#include "common.h"
#include "dates.h"
#include "prayer.h"
#include "contacts.h"
#include "theme.h"
#include "ui.h"

enum Page { PageHome = 0, PageCalendar, PageContacts, PageAzan, PageSettings, PageAbout, PageCount };

struct AppState {
    HWND  hwnd = nullptr;
    float scale = 1.0f;

    int   page = PageHome;
    int   navHover = -1;

    // calendar view state
    JDate calView{1405, 1, 1};      // month being shown
    JDate selected{1405, 1, 1};     // selected day
    bool  calendarDetails = false;  // show the detail panel

    Contacts book;

    // contacts UI state
    int   contactSel = -1;
    std::wstring contactQuery;
    std::wstring contactGroup;
    Contact editing;
    bool  contactIsNew = false;      // the editor is creating a new contact
    bool  contactEditing = false;    // the editor is open for the selected contact
    bool  contactDirty = false;

    // azan / settings UI
    int   settingsScroll = 0;
    int   cityScroll = 0;
    std::wstring cityFilter;
    int   azanSlot = 0;

    // runtime
    long long lastAzanMinute[P_COUNT] = {-1, -1, -1, -1, -1, -1, -1, -1};
    long long reminderShownFor[4] = {-1, -1, -1, -1};   // pre-azan reminder already played
    long long playingSince = 0;
    int       playingSlot = -1;
    std::wstring toast;
    ULONGLONG toastUntil = 0;
    bool  trayMinimized = false;
    bool  needRepaint = true;

    // hamburger menu (drawn by the shell, right-aligned under its button)
    bool  appMenuOpen = false;
    bool  quitRequested = false;      // «خروج» of the menu asked for the app to end
    gd::RectF menuAnchor{};
    bool  DrawAppMenu(gd::Graphics& g, const gd::RectF& r);
    void  CloseAppMenu() { appMenuOpen = false; needRepaint = true; }

    float S(float v) const { return v * scale; }
    void  Toast(const std::wstring& text, int ms = 2600);
};

AppState& App();
void ShowAppMenu(HWND hwnd);
// HKCU\...\Run entry that starts the app (in the tray) with Windows;
// implemented in screen_settings.cpp and applied at start-up.
void SetStartWithWindows(bool enable);
void HideReminderPopup();      // close the "azan is near" window

// screens
void DrawShell(gd::Graphics& g, const gd::RectF& client);
void DrawHome(gd::Graphics& g, const gd::RectF& body);
void DrawCalendar(gd::Graphics& g, const gd::RectF& body);
void DrawContacts(gd::Graphics& g, const gd::RectF& body);
void DrawAzanPage(gd::Graphics& g, const gd::RectF& body);
void DrawSettings(gd::Graphics& g, const gd::RectF& body);
void DrawAbout(gd::Graphics& g, const gd::RectF& body);

// the "azan is near" card (also rendered by the preview): 1 = play, 2 = close
int  DrawReminderCard(gd::Graphics& g, const gd::RectF& r, int slot, bool salavat);
std::wstring ReminderCountdownText(int leftSeconds);

// helpers shared between screens
PrayerTimes TodayTimes();
PrayerTimes TimesFor(const JDate& j);
gd::Color HolidayColor();
void DrawSectionTitle(gd::Graphics& g, const gd::RectF& r, const std::wstring& title,
                      const std::wstring& subtitle, int icon);
std::wstring CountdownText(int minutesAhead);

// azan runtime helpers (main.cpp)
void AzanTick();                     // called once per second
void PlayAzanSlot(int slot);
void StopAzan();
std::wstring SlotName(int slot);      // صبح / ظهر / عصر / مغرب
int  SlotPrayerIndex(int slot);
std::vector<std::wstring> AvailableAzanFiles();
