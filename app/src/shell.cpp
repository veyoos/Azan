#include "app.h"
#include "resources.h"

namespace {

struct NavItem { const wchar_t* label; int icon; int page; };

// RTL navigation: the labels read right-to-left and each item carries one of the
// icons8 3D sugary illustrations.
const NavItem kNav[] = {
    {L"خانه", ui::IlluHome, PageHome},
    {L"تقویم", ui::IlluCalendar, PageCalendar},
    {L"دفترچه تلفن", ui::IlluContacts, PageContacts},
    {L"پخش اذان", ui::IlluMosque, PageAzan},
    {L"تنظیمات", ui::IlluSettings, PageSettings},
    {L"درباره", ui::IlluQuran, PageAbout},
};
const int kNavCount = 6;

} // namespace

AppState& App() {
    static AppState s;
    return s;
}

void AppState::Toast(const std::wstring& text, int ms) {
    toast = text;
    toastUntil = GetTickCount64() + ms;
    needRepaint = true;
}

PrayerTimes TodayTimes() { return TimesFor(cal::Today()); }

PrayerTimes TimesFor(const JDate& j) {
    return ComputePrayerTimes(j, CurrentLocation(), Cfg().method, Cfg().asrJuristic);
}

gd::Color HolidayColor() { return Th().holiday; }

void DrawSectionTitle(gd::Graphics& g, const gd::RectF& r, const std::wstring& title,
                      const std::wstring& subtitle, int icon) {
    // Right-to-left card header: the icon badge sits on the right edge and the
    // title/subtitle block takes everything to its left.  The two text rows are
    // placed from an explicitly computed baseline so the title and the subtitle
    // can never overlap, whatever their size (this is what used to look untidy).
    float s = r.Height * 0.62f;
    gd::RectF ic(r.X + r.Width - s - 6, r.Y + (r.Height - s) / 2, s, s);
    if (icon >= 100) {
        // illustrative (3D) icon, no neumorphic badge behind it
        ui::IlluIcon(g, ic, icon - 100);
    } else {
        gd::Color tint = ui::Blend(Th().surface, Th().accentSoft, 0.35f);
        ui::ConvexButton(g, ic, s * 0.32f, false, &tint);
        ui::Icon(g, gd::RectF(ic.X + s * 0.22f, ic.Y + s * 0.22f, s * 0.56f, s * 0.56f), icon,
                 Th().accentDark, 2.2f);
    }
    float textW = ic.X - r.X - 10;
    if (textW < 20) textW = 20;
    gd::RectF tb(r.X, r.Y, textW, r.Height);
    if (subtitle.empty()) {
        ui::Text(g, title, tb, r.Height * 0.44f, Th().text, ui::AlignRight);
    } else {
        float titleH = r.Height * 0.56f;
        ui::Text(g, title, gd::RectF(tb.X, r.Y + r.Height * 0.02f, tb.Width, titleH),
                 r.Height * 0.40f, Th().text, ui::AlignRight);
        ui::Text(g, subtitle, gd::RectF(tb.X, r.Y + r.Height * 0.02f + titleH,
                                        tb.Width, r.Height * 0.40f),
                 r.Height * 0.24f, Th().textSoft, ui::AlignRight);
    }
}

std::wstring CountdownText(int minutesAhead) {
    if (minutesAhead < 0) minutesAhead += 1440;
    int h = minutesAhead / 60, m = minutesAhead % 60;
    std::wstring s;
    if (h > 0) s += util::FaDigits(h) + L" ساعت و ";
    s += util::FaDigits(m) + L" دقیقه";
    return s;
}

std::wstring SlotName(int slot) {
    switch (slot) {
        case 0: return L"اذان صبح";
        case 1: return L"اذان ظهر";
        case 2: return L"اذان مغرب";
    }
    return L"";
}

int SlotPrayerIndex(int slot) {
    switch (slot) {
        case 0: return P_FAJR;
        case 1: return P_DHUHR;
        case 2: return P_MAGHRIB;
    }
    return P_FAJR;
}

// ---------------------------------------------------------------------------
//  Window chrome: title bar (custom), neumorphic background, top status card
// ---------------------------------------------------------------------------
namespace {

const float kTitleH = 52.0f;
const float kNavW = 208.0f;

void DrawTitleBar(gd::Graphics& g, const gd::RectF& client) {
    AppState& a = App();
    gd::RectF bar(client.X, client.Y, client.Width, a.S(kTitleH));
    float btn = a.S(34);
    float y = bar.Y + (bar.Height - btn) / 2;

    // Window buttons on the right edge (the native caption buttons are gone, see
    // WS_POPUP + WS_THICKFRAME in main.cpp).
    gd::RectF closeR(client.X + client.Width - a.S(10) - btn, y, btn, btn);
    if (ui::Button(g, closeR, L"", 14, false, true, ui::IcoClose)) {
        PostMessageW(a.hwnd, WM_CLOSE, 0, 0);
    }
    gd::RectF minR(closeR.X - btn - a.S(8), y, btn, btn);
    if (ui::Button(g, minR, L"", 14, false, true, ui::IcoMinus)) {
        ShowWindow(a.hwnd, SW_MINIMIZE);
    }
    // application menu (the three lines): the button sits left of the window
    // buttons and the menu opens *under* it, right-aligned with it.
    gd::RectF menuR(minR.X - btn - a.S(8), y, btn, btn);
    if (ui::Button(g, menuR, L"", 14, false, true, ui::IcoMenu)) {
        a.appMenuOpen = !a.appMenuOpen;
        a.needRepaint = true;
    }
    a.menuAnchor = gd::RectF(menuR.X + menuR.Width - a.S(206), bar.Y + bar.Height - a.S(2),
                             a.S(206), a.S(336));

    // brand: the real logo artwork on the right of the name; in a right-to-left
    // layout the name reads leftwards from the logo.
    float logo = a.S(34);
    gd::RectF b(client.X + client.Width - a.S(10) - btn * 3 - a.S(16) - btn - a.S(6) - logo,
                bar.Y + (bar.Height - logo) / 2, logo, logo);
    const wchar_t* name = APP_NAME;
    float nameW = ui::Measure(g, name, a.S(18)).Width;
    float nameX = b.X - a.S(10) - nameW;
    // keep the name clear of the theme button on the left
    if (nameX < client.X + a.S(60)) {
        name = APP_NAME_LAT;
        nameW = ui::Measure(g, name, a.S(16)).Width;
        nameX = b.X - a.S(10) - nameW;
    }
    ui::Text(g, name, gd::RectF(nameX, bar.Y, nameW + a.S(2), bar.Height), a.S(18), Th().text,
             ui::AlignLeft);
    ui::AppLogo(g, b);

    // theme switch + date on the (now free) left side
    gd::RectF themeR(client.X + a.S(10), y, btn, btn);
    if (ui::Button(g, themeR, L"", 14, false, true, Th().darkMode ? ui::IcoSun : ui::IcoMoon)) {
        Cfg().theme = Th().darkMode ? 0 : 1;
        SetTheme(Cfg().theme);
        SaveSettings();
    }
    JDate today = cal::Today();
    // only the date stays in the bar: the clock card on the home page and the
    // prayer countdown already show the time, and a second clock used to collide
    // with the (long) window title.
    gd::RectF dateR(themeR.X + btn + a.S(14), bar.Y, a.S(215), bar.Height);
    ui::Text(g, cal::JalaliDateText(today), dateR, a.S(14), Th().textSoft, ui::AlignLeft);
}

} // namespace

// Application menu drawn by the UI itself: a card that opens *under* the three
// line button and is right-aligned with it (a native TrackPopupMenu was placed
// with screen coordinates and appeared on the wrong side of the button, and it
// also ignored the app's neumorphic look).

bool AppState::DrawAppMenu(gd::Graphics& g, const gd::RectF& r) {
    AppState& a = *this;
    // clicking anywhere outside the card closes it
    const bool outside = !(ui::In.mouse.X >= r.X && ui::In.mouse.X <= r.X + r.Width &&
                           ui::In.mouse.Y >= r.Y && ui::In.mouse.Y <= r.Y + r.Height);
    if (ui::In.pressed && outside) {
        a.appMenuOpen = false;
        a.needRepaint = true;
    }
    if (ui::In.released && outside) {
        a.appMenuOpen = false;
        a.needRepaint = true;
        return false;
    }
    ui::Card(g, r, a.S(18), 1.0f);
    float x = r.X + a.S(10);
    float w = r.Width - a.S(20);
    float rowH = a.S(30);
    float y = r.Y + a.S(8);

    struct Item { const wchar_t* label; int icon; int page; bool quit; };
    static const Item items[] = {
        {L"خانه", ui::IlluHome, PageHome, false},
        {L"تقویم", ui::IlluCalendar, PageCalendar, false},
        {L"دفترچه تلفن", ui::IlluContacts, PageContacts, false},
        {L"پخش اذان", ui::IlluMosque, PageAzan, false},
        {L"تنظیمات", ui::IlluSettings, PageSettings, false},
        {L"درباره", ui::IlluQuran, PageAbout, false},
    };
    for (const Item& it : items) {
        gd::RectF row(x, y, w, rowH);
        bool sel = (a.page == it.page);
        if (sel || ui::Hovered(row)) {
            gd::Color tint = ui::Blend(Th().surface, Th().accentSoft, sel ? 0.45f : 0.22f);
            ui::ConvexButton(g, row, a.S(10), false, &tint);
        }
        float ico = a.S(22);
        gd::RectF ic(row.X + row.Width - a.S(6) - ico, row.Y + (row.Height - ico) / 2, ico, ico);
        ui::IlluIcon(g, ic, it.icon);
        ui::Text(g, it.label, gd::RectF(row.X + a.S(8), row.Y, row.Width - ico - a.S(18),
                                        row.Height),
                 a.S(13), sel ? Th().accentDark : Th().text, ui::AlignRight);
        if (ui::Clicked(row)) {
            a.page = it.page;
            if (a.page == PageCalendar) {
                a.calView = cal::Today();
                a.selected = cal::Today();
                a.calendarDetails = true;
            }
            a.appMenuOpen = false;
            a.needRepaint = true;
        }
        y += rowH + a.S(2);
    }

    ui::Divider(g, x, x + w, y + a.S(2));
    y += a.S(8);
    auto action = [&](const wchar_t* label, int icon, bool danger) {
        gd::RectF row(x, y, w, rowH);
        if (ui::Hovered(row)) {
            gd::Color tint = ui::Blend(Th().surface, danger ? Th().holiday : Th().accentSoft, 0.22f);
            ui::ConvexButton(g, row, a.S(10), false, &tint);
        }
        float ico = a.S(18);
        ui::Icon(g, gd::RectF(row.X + row.Width - a.S(8) - ico, row.Y + (row.Height - ico) / 2, ico,
                              ico),
                 icon, danger ? Th().holiday : Th().textSoft, 1.8f);
        ui::Text(g, label, gd::RectF(row.X + a.S(8), row.Y, row.Width - ico - a.S(20),
                                     row.Height),
                 a.S(12), danger ? Th().holiday : Th().text, ui::AlignRight);
        y += rowH + a.S(2);
        return ui::Clicked(row);
    };
    if (action(L"امروز", ui::IcoCalendar, false)) {
        a.calView = cal::Today();
        a.selected = cal::Today();
        a.calendarDetails = true;
        a.page = PageCalendar;
        a.appMenuOpen = false;
        a.needRepaint = true;
    }
    if (action(L"سازنده برنامه: معین فرزان", ui::IcoInfo, false)) {
        a.page = PageAbout;
        a.appMenuOpen = false;
        a.needRepaint = true;
    }
    if (action(L"خروج", ui::IcoClose, true)) {
        a.appMenuOpen = false;
        a.quitRequested = true;           // honoured by WndProc, see main.cpp
    }
    return a.appMenuOpen;
}

namespace {

void DrawSidebar(gd::Graphics& g, const gd::RectF& client) {
    AppState& a = App();
    // right-to-left layout: navigation lives on the right edge
    gd::RectF panel(client.X + client.Width - a.S(14) - a.S(kNavW), client.Y + a.S(kTitleH),
                    a.S(kNavW), client.Height - a.S(kTitleH) - a.S(14));
    ui::Card(g, panel, a.S(26));
    float pad = a.S(12);
    float itemH = a.S(52);
    float y = panel.Y + pad + a.S(6);
    for (int i = 0; i < kNavCount; i++) {
        gd::RectF r(panel.X + pad, y, panel.Width - pad * 2, itemH);
        bool selected = (a.page == kNav[i].page);
        bool hover = ui::Hovered(r);
        gd::Color tint = selected ? ui::Blend(Th().surface, Th().accentSoft, 0.42f) : Th().surface;
        if (hover && !selected) tint = ui::Blend(Th().surface, Th().light, 0.35f);
        ui::ConvexButton(g, r, a.S(16), selected, &tint);
        float ico = a.S(34);
        // icon on the right, label reading leftwards from it (RTL navigation)
        gd::RectF ic(r.X + r.Width - a.S(12) - ico, r.Y + (r.Height - ico) / 2, ico, ico);
        if (kNav[i].icon < ui::IlluCount) {
            ui::IlluIcon(g, ic, kNav[i].icon);
        } else {
            ui::Icon(g, gd::RectF(ic.X + a.S(6), ic.Y + a.S(6), ico - a.S(12), ico - a.S(12)),
                     kNav[i].icon, selected ? Th().accentDark : Th().textSoft, 2.0f);
        }
        ui::Text(g, kNav[i].label, gd::RectF(r.X + a.S(10), r.Y, r.Width - ico - a.S(26), r.Height),
                 a.S(16), selected ? Th().accentDark : Th().text, ui::AlignRight);
        if (ui::Clicked(r)) {
            a.page = kNav[i].page;
            // opening the calendar always lands on today, as the user expects
            if (a.page == PageCalendar) {
                a.calView = cal::Today();
                a.selected = cal::Today();
                a.calendarDetails = true;
            }
            a.needRepaint = true;
        }
        y += itemH + a.S(8);
    }

    // next prayer summary at the bottom of the sidebar
    PrayerTimes t = TodayTimes();
    int now = NowMinutes();
    int next = NextPrayerIndex(t, now);
    gd::RectF info(panel.X + pad, panel.Y + panel.Height - a.S(132), panel.Width - pad * 2,
                   a.S(116));
    ui::InsetPanel(g, info, a.S(18));
    ui::Icon(g, gd::RectF(info.X + info.Width / 2 - a.S(11), info.Y + a.S(10), a.S(22), a.S(22)),
             ui::IcoClock, Th().accentDark);
    ui::Text(g, L"اذان بعدی", gd::RectF(info.X, info.Y + a.S(34), info.Width, a.S(20)), a.S(13),
             Th().textSoft, ui::AlignCenter);
    ui::Text(g, PrayerName(next), gd::RectF(info.X, info.Y + a.S(52), info.Width, a.S(24)), a.S(16),
             Th().text, ui::AlignCenter);
    ui::Text(g, t.Text(next) + L"  •  " + CountdownText(t.minutes[next] - now),
             gd::RectF(info.X, info.Y + a.S(76), info.Width, a.S(22)), a.S(13), Th().accentDark,
             ui::AlignCenter);
}

void DrawToast(gd::Graphics& g, const gd::RectF& client) {
    AppState& a = App();
    if (a.toast.empty() || GetTickCount64() > a.toastUntil) return;
    float px = a.S(15);
    gd::RectF m = ui::Measure(g, a.toast, px);
    gd::RectF r(client.X + (client.Width - m.Width) / 2 - a.S(26),
                client.Y + client.Height - a.S(86), m.Width + a.S(52), a.S(46));
    gd::Color tint = ui::Blend(Th().surface, Th().accentSoft, 0.5f);
    ui::ConvexButton(g, r, a.S(20), false, &tint);
    ui::Text(g, a.toast, r, px, Th().text, ui::AlignCenter);
}

} // namespace

void DrawShell(gd::Graphics& g, const gd::RectF& client) {
    AppState& a = App();
    // background with a subtle vertical gradient
    gd::LinearGradientBrush bg(gd::PointF(0, 0), gd::PointF(0, client.Height), Th().bg,
                               Th().bgAlt);
    g.FillRectangle(&bg, client);

    // While the hamburger menu is open the page underneath must not react to a
    // click that belongs to the menu: the pointer is parked outside the window
    // for the duration of the normal frame and restored for the menu itself.
    bool menuOpen = a.appMenuOpen;
    gd::PointF realMouse = ui::In.mouse;
    if (menuOpen) ui::In.mouse = gd::PointF(-1000, -1000);

    DrawSidebar(g, client);
    DrawTitleBar(g, client);

    gd::RectF body(client.X + a.S(26), client.Y + a.S(kTitleH) + a.S(6),
                   client.Width - a.S(kNavW) - a.S(52),
                   client.Height - a.S(kTitleH) - a.S(30));
    switch (a.page) {
        case PageHome: DrawHome(g, body); break;
        case PageCalendar: DrawCalendar(g, body); break;
        case PageContacts: DrawContacts(g, body); break;
        case PageAzan: DrawAzanPage(g, body); break;
        case PageSettings: DrawSettings(g, body); break;
        case PageAbout: DrawAbout(g, body); break;
        default: break;
    }

    // the hamburger menu is painted last so it covers the page below it
    if (menuOpen) {
        ui::In.mouse = realMouse;
        a.DrawAppMenu(g, a.menuAnchor);
    }

    DrawToast(g, client);
}
