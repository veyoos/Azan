#include "app.h"

namespace {

bool  gCityPanelOpen = false;
float gScrollCity = 0;
}  // namespace

// Definition of the helper declared in app.h (it used to be a file-local function,
// which is why the start-up call could not link).
void SetStartWithWindows(bool enable) {
    HKEY key = nullptr;
    const wchar_t* runKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
    if (RegOpenKeyExW(HKEY_CURRENT_USER, runKey, 0, KEY_SET_VALUE, &key) != ERROR_SUCCESS) return;
    wchar_t exe[MAX_PATH * 2];
    GetModuleFileNameW(nullptr, exe, MAX_PATH * 2);
    if (enable) {
        std::wstring quoted = L"\"" + std::wstring(exe) + L"\" -tray";
        RegSetValueExW(key, L"AzanYar", 0, REG_SZ, (const BYTE*)quoted.c_str(),
                       (DWORD)((quoted.size() + 1) * sizeof(wchar_t)));
    } else {
        RegDeleteValueW(key, L"AzanYar");
    }
    RegCloseKey(key);
}

namespace {
// ---- city / location column ------------------------------------------------
void DrawLocationCard(gd::Graphics& g, const gd::RectF& r) {
    AppState& a = App();
    ui::Card(g, r, a.S(24));
    GeoLocation loc = CurrentLocation();
    float x = r.X + a.S(18);
    float w = r.Width - a.S(36);
    float y = r.Y + a.S(14);
    DrawSectionTitle(g, gd::RectF(x, y, w, a.S(40)), L"شهر و موقعیت", L"مبنای محاسبه اوقات شرعی",
                     100 + ui::IlluHome);
    y += a.S(52);
    gd::RectF cityRow(x, y, w - a.S(46), a.S(40));
    ui::Field(g, cityRow, loc.name, a.S(15), false);
    gd::RectF change(cityRow.X + cityRow.Width + a.S(8), y, a.S(38), a.S(40));
    if (ui::Button(g, change, L"", 14, false, true, ui::IcoSearch)) {
        gCityPanelOpen = !gCityPanelOpen;
        a.needRepaint = true;
    }
    y += a.S(48);
    ui::Toggle(g, gd::RectF(x, y, w, a.S(32)), Cfg().manualLocation, L"مختصات دستی", a.S(13));
    y += a.S(38);
    if (Cfg().manualLocation) {
        float half = (w - a.S(10)) / 2;
        ui::Text(g, L"عرض جغرافیایی", gd::RectF(x, y, half, a.S(16)), a.S(11), Th().textSoft,
                 ui::AlignRight);
        ui::Text(g, L"طول جغرافیایی", gd::RectF(x + half + a.S(10), y, half, a.S(16)), a.S(11),
                 Th().textSoft, ui::AlignRight);
        y += a.S(17);
        wchar_t buf[32];
        swprintf(buf, 32, L"%.4f", Cfg().manualLat);
        std::wstring lat = buf;
        swprintf(buf, 32, L"%.4f", Cfg().manualLon);
        std::wstring lon = buf;
        if (ui::TextField(g, gd::RectF(x + half + a.S(10), y, half, a.S(32)), lat, L"35.6892", 301,
                          a.S(12), false, true)) {
            Cfg().manualLat = _wtof(lat.c_str());
            SaveSettings();
        }
        if (ui::TextField(g, gd::RectF(x, y, half, a.S(32)), lon, L"51.3890", 302, a.S(12), false,
                          true)) {
            Cfg().manualLon = _wtof(lon.c_str());
            SaveSettings();
        }
        y += a.S(40);
    } else {
        ui::Text(g, L"شهر پیش‌فرض برنامه است؛ همه محاسبات آفلاین انجام می‌شود.",
                 gd::RectF(x, y, w, a.S(18)), a.S(11), Th().textSoft, ui::AlignRight);
        y += a.S(26);
    }
    // The Hanafi asr option and the method picker were removed at the user's
    // request: the app always uses the single reference method, so the panel only
    // states what is being used.
    y += a.S(6);
    ui::Divider(g, x, x + w, y);
    y += a.S(10);
    ui::Text(g, L"روش محاسبه", gd::RectF(x, y, w, a.S(18)), a.S(12), Th().textSoft, ui::AlignRight);
    y += a.S(20);
    ui::Text(g, kMethods[0].name, gd::RectF(x, y, w, a.S(20)), a.S(13), Th().text, ui::AlignRight);
    y += a.S(22);
    ui::Paragraph(g, kMethods[0].note, gd::RectF(x + a.S(6), y, w - a.S(12), a.S(52)), a.S(11),
                  Th().textSoft, ui::AlignRight);
    y += a.S(56);
    ui::Paragraph(g, L"اوقات امروز و روزهای آینده آفلاین محاسبه می‌شود.",
                  gd::RectF(x + a.S(6), y, w - a.S(12), a.S(34)), a.S(11), Th().textSoft,
                  ui::AlignRight);
}

void DrawCityPanel(gd::Graphics& g, const gd::RectF& r, float scroll) {
    AppState& a = App();
    ui::Card(g, r, a.S(24));
    gScrollCity = scroll;
    float x = r.X + a.S(14);
    float w = r.Width - a.S(28);
    float y = r.Y + a.S(12);
    ui::Text(g, L"انتخاب شهر پیش‌فرض", gd::RectF(x, y, w - a.S(42), a.S(30)), a.S(15), Th().text,
             ui::AlignRight);
    gd::RectF close(x + w - a.S(36), y, a.S(32), a.S(30));
    if (ui::Button(g, close, L"", 12, false, true, ui::IcoClose)) {
        gCityPanelOpen = false;
        a.needRepaint = true;
    }
    y += a.S(38);
    ui::TextField(g, gd::RectF(x, y, w, a.S(34)), a.cityFilter, L"جستجوی شهر", 310, a.S(13));
    y += a.S(42);

    gd::RectF list(x, y, w, r.Y + r.Height - y - a.S(10));
    ui::InsetPanel(g, list, a.S(14));
    std::vector<int> hits;
    for (int i = 0; i < kCityCount; i++)
        if (util::ContainsNoCase(kCities[i].name, a.cityFilter)) hits.push_back(i);
    float rowH = a.S(32);
    float total = std::max(list.Height, hits.size() * rowH + a.S(8));
    gd::RectF track(list.X + list.Width - a.S(9), list.Y + a.S(6), a.S(5), list.Height - a.S(12));
    float scrollF = gScrollCity;
    ui::Scrollbar(g, track, total, scrollF);
    gScrollCity = scrollF;
    gd::GraphicsState st = g.Save();
    gd::Region clip(list);
    g.SetClip(&clip);
    float ry = list.Y + a.S(4) - gScrollCity;
    for (size_t k = 0; k < hits.size(); k++) {
        int i = hits[k];
        gd::RectF row(list.X + a.S(4), ry, list.Width - a.S(18), rowH - a.S(2));
        bool sel = (!Cfg().manualLocation && Cfg().cityIndex == i);
        if (sel) {
            gd::Color tint = ui::Blend(Th().surface, Th().accentSoft, 0.45f);
            ui::ConvexButton(g, row, a.S(10), false, &tint);
        } else if (ui::Hovered(row)) {
            gd::Color tint = ui::Blend(Th().surface, Th().light, 0.3f);
            ui::ConvexButton(g, row, a.S(10), false, &tint);
        }
        ui::Text(g, kCities[i].name, gd::RectF(row.X + a.S(8), row.Y, row.Width - a.S(16),
                                               row.Height),
                 a.S(12), sel ? Th().accentDark : Th().text, ui::AlignRight);
        if (ui::Clicked(row)) {
            Cfg().cityIndex = i;
            Cfg().manualLocation = false;
            SaveSettings();
            a.Toast(std::wstring(L"شهر پیش‌فرض: ") + kCities[i].name);
            a.needRepaint = true;
        }
        ry += rowH;
    }
    g.Restore(st);
    App().cityScroll = (int)gScrollCity;
}

// ---- interface preferences ------------------------------------------------
void DrawPrefsCard(gd::Graphics& g, const gd::RectF& r) {
    AppState& a = App();
    ui::Card(g, r, a.S(24));
    float x = r.X + a.S(18);
    float w = r.Width - a.S(36);
    float y = r.Y + a.S(8);
    const float rowH = a.S(29);

    if (ui::Toggle(g, gd::RectF(x, y, w, rowH), Cfg().showHijri, L"نمایش تاریخ قمری", a.S(12)))
        SaveSettings();
    y += rowH + a.S(3);
    if (ui::Toggle(g, gd::RectF(x, y, w, rowH), Cfg().convertDigits, L"نمایش اعداد فارسی", a.S(12))) {
        SaveSettings();
        a.needRepaint = true;
    }
    y += rowH + a.S(3);
    if (ui::Toggle(g, gd::RectF(x, y, w, rowH), Cfg().minimizeToTray,
                   L"کوچک شدن به سینی سیستم", a.S(12)))
        SaveSettings();
    y += rowH + a.S(3);
    if (ui::Toggle(g, gd::RectF(x, y, w, rowH), Cfg().startWithWindows,
                   L"اجرای خودکار با ویندوز", a.S(12))) {
        SaveSettings();
        SetStartWithWindows(Cfg().startWithWindows);
    }
    y += rowH + a.S(8);

    int themePick = ui::Segmented(g, gd::RectF(x, y, w, a.S(36)),
                                  {L"روشن", L"تیره", L"سیستم"}, Cfg().theme, a.S(12));
    if (themePick >= 0 && themePick != Cfg().theme) {
        Cfg().theme = themePick;
        SetTheme(themePick);
        SaveSettings();
        a.needRepaint = true;
    }
    y += a.S(44);

    // lunar calendar adjustment
    gd::RectF adj(x, y, w, a.S(30));
    ui::InsetPanel(g, adj, a.S(12));
    gd::RectF minus(adj.X + adj.Width - a.S(28), y + a.S(1), a.S(27), a.S(28));
    gd::RectF plus(adj.X + a.S(1), y + a.S(1), a.S(27), a.S(28));
    if (ui::Button(g, minus, L"", 11, false, true, ui::IcoMinus)) {
        Cfg().hijriAdjust = std::max(-3, Cfg().hijriAdjust - 1);
        SaveSettings();
        a.needRepaint = true;
    }
    if (ui::Button(g, plus, L"", 11, false, true, ui::IcoPlus)) {
        Cfg().hijriAdjust = std::min(3, Cfg().hijriAdjust + 1);
        SaveSettings();
        a.needRepaint = true;
    }
    std::wstring adjText = Cfg().hijriAdjust == 0
                               ? L"تقویم قمری: بدون تغییر"
                               : (Cfg().hijriAdjust > 0
                                      ? L"قمری " + util::FaDigits(Cfg().hijriAdjust) + L" روز جلوتر"
                                      : L"قمری " + util::FaDigits(-Cfg().hijriAdjust) +
                                            L" روز عقب‌تر");
    ui::Text(g, adjText, gd::RectF(adj.X + a.S(32), adj.Y, adj.Width - a.S(64), adj.Height),
             a.S(11), Th().text, ui::AlignCenter);
}

void DrawGuideCard(gd::Graphics& g, const gd::RectF& r) {
    AppState& a = App();
    ui::Card(g, r, a.S(24));
    float x = r.X + a.S(18);
    float w = r.Width - a.S(36);
    float y = r.Y + a.S(14);
    DrawSectionTitle(g, gd::RectF(x, y, w, a.S(40)), L"راهنمای سریع", L"چهار نکته کوتاه",
                     100 + ui::IlluQuran);
    y += a.S(52);

    struct Tip { const wchar_t* t; int icon; };
    static const Tip tips[] = {
        {L"برای دیدن تاریخ میلادی و قمری هر روز، روی آن در تقویم کلیک کنید.", ui::IcoCalendar},
        {L"برای اذان خودکار، در صفحه «پخش اذان» نوبت دلخواه را روشن کنید.", ui::IcoBell},
        {L"صدای اذان دلخواه (MP3 یا WAV) را از همان صفحه اضافه کنید.", ui::IcoSpeaker},
        {L"مخاطبان و تنظیمات در پوشه داده برنامه ذخیره می‌شوند؛ همه آفلاین است.",
         ui::IcoContacts},
    };
    float rowH = std::min(a.S(52), (r.Height - a.S(150)) / 4.0f);
    for (int i = 0; i < 3; i++) {
        gd::RectF row(x, y + i * rowH, w, rowH - a.S(4));
        ui::InsetPanel(g, row, a.S(14));
        gd::RectF ib(row.X + row.Width - a.S(34), row.Y + (row.Height - a.S(24)) / 2, a.S(24),
                     a.S(24));
        gd::Color bt = ui::Blend(Th().surface, Th().accentSoft, 0.45f);
        ui::ConvexButton(g, ib, a.S(8), false, &bt);
        ui::Icon(g, gd::RectF(ib.X + a.S(4), ib.Y + a.S(4), a.S(16), a.S(16)), tips[i].icon,
                 Th().accentDark, 1.7f);
        ui::Paragraph(g, tips[i].t, gd::RectF(row.X + a.S(10), row.Y + a.S(3),
                                              row.Width - a.S(50), row.Height - a.S(6)),
                      a.S(11), Th().textSoft, ui::AlignRight, 0.25f);
    }

    // author strip along the bottom
    float by = r.Y + r.Height - a.S(64);
    ui::Divider(g, x, x + w, by - a.S(8));
    float av = a.S(38);
    gd::RectF avatar(r.X + r.Width - a.S(18) - av, by + a.S(4), av, av);
    gd::Color tint = ui::Blend(Th().surface, Th().accentSoft, 0.55f);
    ui::ConvexButton(g, avatar, av * 0.30f, false, &tint);
    ui::Icon(g, gd::RectF(avatar.X + av * 0.22f, avatar.Y + av * 0.22f, av * 0.56f, av * 0.56f),
             ui::IcoAzan, Th().accentDark, 2.2f);
    ui::Text(g, L"سازنده برنامه", gd::RectF(x, by + a.S(2), w - av - a.S(10), a.S(16)), a.S(11),
             Th().textSoft, ui::AlignRight);
    ui::Text(g, APP_AUTHOR, gd::RectF(x, by + a.S(18), w - av - a.S(10), a.S(22)), a.S(15),
             Th().text, ui::AlignRight);
    ui::Text(g, APP_NAME_LAT L"  •  v" APP_VERSION,
             gd::RectF(x, by + a.S(4), w - av - a.S(10), a.S(38)), a.S(10), Th().textSoft,
             ui::AlignLeft);
}

} // namespace

void DrawSettings(gd::Graphics& g, const gd::RectF& body) {
    AppState& a = App();
    float col1 = std::max(a.S(330), body.Width * 0.38f);
    gd::RectF loc(body.X, body.Y, col1, body.Height);
    float restW = body.Width - col1 - a.S(16);
    float rightX = body.X + col1 + a.S(16);

    DrawLocationCard(g, loc);

    if (gCityPanelOpen) {
        DrawCityPanel(g, gd::RectF(rightX, body.Y, restW, body.Height),
                      (float)a.cityScroll);
        return;
    }
    float prefsH = a.S(258);
    gd::RectF prefs(rightX, body.Y + body.Height - prefsH, restW, prefsH);
    gd::RectF about(rightX, body.Y, restW, body.Height - prefsH - a.S(14));
    DrawGuideCard(g, about);
    DrawPrefsCard(g, prefs);
}
