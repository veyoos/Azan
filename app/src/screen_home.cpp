#include "app.h"

namespace {

void DrawClockCard(gd::Graphics& g, const gd::RectF& r) {
    AppState& a = App();
    ui::Card(g, r, a.S(26));

    JDate today = cal::Today();
    GDate gd = cal::JdnToGregorian(cal::JalaliToJdn(today));
    int wd = cal::WeekDayIndex(cal::JalaliToJdn(today));

    ui::Text(g, cal::WeekDayName(wd) + L" " + util::FaDigits(today.d) + L" " +
                 cal::JalaliMonthName(today.m) + L" " + util::FaDigits(today.y),
             gd::RectF(r.X + a.S(24), r.Y + a.S(22), r.Width - a.S(48), a.S(30)), a.S(21),
             Th().text, ui::AlignRight);
    ui::Text(g, cal::GregorianDateText(gd), gd::RectF(r.X + a.S(24), r.Y + a.S(54),
                                                     r.Width - a.S(48), a.S(22)),
             a.S(14), Th().textSoft, ui::AlignRight);

    // big clock
    SYSTEMTIME st;
    GetLocalTime(&st);
    std::wstring clock = util::FaDigits(util::Pad2(st.wHour) + L":" + util::Pad2(st.wMinute) +
                                        L":" + util::Pad2(st.wSecond));
    ui::Text(g, clock, gd::RectF(r.X + a.S(20), r.Y + a.S(84), r.Width - a.S(40), a.S(78)),
             a.S(64), Th().text, ui::AlignCenter);

    // next prayer banner
    PrayerTimes t = TodayTimes();
    int now = NowMinutes();
    int next = NextPrayerIndex(t, now);
    gd::RectF banner(r.X + a.S(20), r.Y + r.Height - a.S(104), r.Width - a.S(40), a.S(84));
    ui::InsetPanel(g, banner, a.S(20));
    ui::Text(g, L"اذان بعدی: " + PrayerName(next),
             gd::RectF(banner.X, banner.Y + a.S(10), banner.Width, a.S(26)), a.S(17), Th().text,
             ui::AlignCenter);
    ui::Text(g, L"ساعت " + t.Text(next) + L"  •  " + CountdownText(t.minutes[next] - now) + L" دیگر",
             gd::RectF(banner.X, banner.Y + a.S(38), banner.Width, a.S(24)), a.S(15),
             Th().accentDark, ui::AlignCenter);
    ui::Text(g, L"نیمه‌شب شرعی: " + t.Text(P_MIDNIGHT),
             gd::RectF(banner.X, banner.Y + a.S(60), banner.Width, a.S(20)), a.S(12),
             Th().textSoft, ui::AlignCenter);
}

void DrawPrayerList(gd::Graphics& g, const gd::RectF& r) {
    AppState& a = App();
    ui::Card(g, r, a.S(26));
    DrawSectionTitle(g, gd::RectF(r.X + a.S(18), r.Y + a.S(16), r.Width - a.S(36), a.S(44)),
                     L"اوقات شرعی امروز", CurrentLocation().name, 100 + ui::IlluMosque);

    PrayerTimes t = TodayTimes();
    int now = NowMinutes();
    int next = NextPrayerIndex(t, now);
    static const int order[] = {P_FAJR, P_SUNRISE, P_DHUHR, P_ASR, P_SUNSET, P_MAGHRIB, P_ISHA,
                                P_MIDNIGHT};
    float top = r.Y + a.S(74);
    float rowH = (r.Height - (top - r.Y) - a.S(74)) / 8.0f;
    int highlightSlot = -1;
    for (int s = 0; s < 4; s++)
        if (SlotPrayerIndex(s) == next) highlightSlot = s;

    for (int i = 0; i < 8; i++) {
        int idx = order[i];
        gd::RectF row(r.X + a.S(18), top + i * rowH, r.Width - a.S(36), rowH - a.S(4));
        bool isNext = (idx == next);
        if (isNext) {
            gd::Color tint = ui::Blend(Th().surface, Th().accentSoft, 0.35f);
            ui::ConvexButton(g, row, a.S(14), false, &tint);
        }
        gd::Color tc = isNext ? Th().accentDark : Th().text;
        if (idx == P_SUNRISE || idx == P_SUNSET || idx == P_MIDNIGHT) tc = Th().textSoft;
        ui::Text(g, PrayerName(idx), gd::RectF(row.X + a.S(10), row.Y, row.Width - a.S(20),
                                              row.Height),
                 a.S(15), tc, ui::AlignRight);
        ui::Text(g, t.Text(idx), gd::RectF(row.X + a.S(18), row.Y, row.Width - a.S(36), row.Height),
                 a.S(16), tc, ui::AlignLeft);
        if (isNext) {
            // the little marker sits at the right end so it never lands on the time
            gd::RectF dot(row.X + row.Width - a.S(16), row.Y + row.Height / 2 - a.S(4), a.S(8),
                          a.S(8));
            gd::SolidBrush b(Th().accent);
            g.FillEllipse(&b, gd::RectF(dot.X, dot.Y, dot.Width, dot.Height));
        }
    }

    // azan status strip
    gd::RectF strip(r.X + a.S(18), r.Y + r.Height - a.S(60), r.Width - a.S(36), a.S(44));
    ui::InsetPanel(g, strip, a.S(16));
    std::wstring status;
    if (a.playingSlot >= 0) status = L"در حال پخش: " + SlotName(a.playingSlot);
    else if (highlightSlot >= 0 && Cfg().azanEnabled[highlightSlot])
        status = L"پخش خودکار " + SlotName(highlightSlot) + L" فعال است";
    else status = L"برای زمان اذان بعدی، پخش خودکار فعال نیست";
    ui::Text(g, status, strip, a.S(13), a.playingSlot >= 0 ? Th().accentDark : Th().textSoft,
             ui::AlignCenter);
}

void DrawQuickActions(gd::Graphics& g, const gd::RectF& r) {
    AppState& a = App();
    ui::Card(g, r, a.S(26));
    DrawSectionTitle(g, gd::RectF(r.X + a.S(18), r.Y + a.S(14), r.Width - a.S(36), a.S(40)),
                     L"دسترسی سریع", L"", 100 + ui::IlluCalendar);
    const wchar_t* labels[] = {L"تقویم", L"دفترچه تلفن", L"پخش اذان", L"تنظیمات"};
    const int icons[] = {ui::IlluCalendar, ui::IlluContacts, ui::IlluMosque, ui::IlluSettings};
    const int pages[] = {PageCalendar, PageContacts, PageAzan, PageSettings};
    float x0 = r.X + a.S(16);
    float y0 = r.Y + a.S(66);
    float bw = (r.Width - a.S(32) - a.S(12) * 1) / 2.0f;
    float bh = (r.Height - a.S(78)) / 2.0f - a.S(6);
    for (int i = 0; i < 4; i++) {
        int col = i % 2, row = i / 2;
        gd::RectF b(x0 + col * (bw + a.S(12)), y0 + row * (bh + a.S(12)), bw, bh);
        bool hover = ui::Hovered(b);
        gd::Color tint = hover ? ui::Blend(Th().surface, Th().light, 0.35f) : Th().surface;
        ui::ConvexButton(g, b, a.S(18), false, &tint);
        float ico = a.S(40);
        gd::RectF ic(b.X + b.Width / 2 - ico / 2, b.Y + a.S(10), ico, ico);
        ui::IlluIcon(g, ic, icons[i]);
        ui::Text(g, labels[i], gd::RectF(b.X, b.Y + bh - a.S(34), b.Width, a.S(26)), a.S(14),
                 Th().text, ui::AlignCenter);
        if (ui::Clicked(b)) {
            a.page = pages[i];
            if (a.page == PageCalendar) {
                a.calView = cal::Today();
                a.selected = cal::Today();
            }
            a.needRepaint = true;
        }
    }
}

void DrawOccasionCard(gd::Graphics& g, const gd::RectF& r) {
    AppState& a = App();
    ui::Card(g, r, a.S(26));
    DrawSectionTitle(g, gd::RectF(r.X + a.S(18), r.Y + a.S(14), r.Width - a.S(36), a.S(40)),
                     L"مناسبت‌های امروز", L"", 100 + ui::IlluQuran);
    auto occ = OccasionsForJalali(cal::Today());
    float y = r.Y + a.S(62);
    float rowH = a.S(30);
    if (occ.empty()) {
        ui::Text(g, L"مناسبت خاصی برای امروز ثبت نشده است", gd::RectF(r.X, y, r.Width, rowH),
                 a.S(14), Th().textSoft, ui::AlignCenter);
        return;
    }
    for (size_t i = 0; i < occ.size() && y + rowH < r.Y + r.Height - a.S(8); i++) {
        bool holiday = occ[i].holiday;
        gd::RectF dot(r.X + r.Width - a.S(30), y + rowH / 2 - a.S(4), a.S(8), a.S(8));
        gd::SolidBrush b(holiday ? Th().holiday : Th().accent);
        g.FillEllipse(&b, gd::RectF(dot.X, dot.Y, dot.Width, dot.Height));
        ui::Text(g, occ[i].title, gd::RectF(r.X + a.S(20), y, r.Width - a.S(56), rowH), a.S(14),
                 holiday ? Th().holiday : Th().text, ui::AlignRight);
        y += rowH;
    }
}

} // namespace

void DrawHome(gd::Graphics& g, const gd::RectF& body) {
    AppState& a = App();
    float col = a.S(360);
    gd::RectF clock(body.X, body.Y, body.Width - col - a.S(16), a.S(300));
    gd::RectF prayers(body.X, clock.Y + clock.Height + a.S(16), body.Width - col - a.S(16),
                      body.Height - clock.Height - a.S(16));
    gd::RectF side(body.X + body.Width - col, body.Y, col, body.Height);
    gd::RectF actions(side.X, side.Y, col, a.S(268));
    gd::RectF occ(side.X, actions.Y + actions.Height + a.S(16), col,
                  body.Height - actions.Height - a.S(16));

    DrawClockCard(g, clock);
    DrawPrayerList(g, prayers);
    DrawQuickActions(g, actions);
    DrawOccasionCard(g, occ);
}
