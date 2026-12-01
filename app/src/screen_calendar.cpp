#include "app.h"

namespace {

const int kMinYear = 1206;
const int kMaxYear = 1450;     // مناسبت‌ها تا پایان سال ۱۴۵۰ خورشیدی

bool DayDisabled(const JDate& d) { return d.y < kMinYear || d.y > kMaxYear; }

void ClampMonth(AppState& a) {
    if (a.calView.y < kMinYear) a.calView = JDate{kMinYear, 1, 1};
    if (a.calView.y > kMaxYear) a.calView = JDate{kMaxYear, 12, 1};
    if (a.calView.m < 1) { a.calView.m = 12; a.calView.y--; }
    if (a.calView.m > 12) { a.calView.m = 1; a.calView.y++; }
    ClampMonth2:
    if (a.calView.y < kMinYear) a.calView = JDate{kMinYear, 1, 1};
    if (a.calView.y > kMaxYear) a.calView = JDate{kMaxYear, 12, 1};
}

void ShiftMonth(AppState& a, int months) {
    int total = a.calView.y * 12 + (a.calView.m - 1) + months;
    int y = total / 12, m = total % 12 + 1;
    if (y < kMinYear) { y = kMinYear; m = 1; }
    if (y > kMaxYear) { y = kMaxYear; m = 12; }
    a.calView.y = y;
    a.calView.m = m;
}

void DrawMonthCell(gd::Graphics& g, const gd::RectF& r, const JDate& d, bool inMonth,
                   bool selected, bool today, float small) {
    AppState& a = App();
    long long jdn = cal::JalaliToJdn(d);
    bool holiday = cal::IsJalaliHoliday(d);
    bool hover = ui::Hovered(r);

    if (selected) {
        gd::Color tint = ui::Blend(Th().surface, Th().accent, 0.22f);
        ui::ConvexButton(g, r, a.S(14), false, &tint);
    } else if (today) {
        gd::Color tint = ui::Blend(Th().surface, Th().accentSoft, 0.32f);
        ui::ConvexButton(g, r, a.S(14), false, &tint);
    } else if (hover && inMonth) {
        gd::Color tint = ui::Blend(Th().surface, Th().light, 0.30f);
        ui::ConvexButton(g, r, a.S(14), false, &tint);
    } else if (inMonth) {
        ui::InsetPanel(g, r, a.S(14));
    }

    gd::Color numColor = !inMonth ? ui::WithAlpha(Th().textSoft, 110)
                                  : (holiday ? Th().holiday : Th().text);
    if (selected) numColor = gd::Color(255, 255, 255, 255);
    else if (today) numColor = Th().accentDark;

    // solar day number (main) - top part of the cell
    ui::Text(g, util::FaDigits(d.d), gd::RectF(r.X, r.Y + r.Height * 0.06f, r.Width,
                                              r.Height * 0.46f),
             small * 1.55f, numColor, ui::AlignCenter);

    // gregorian day number (companion, always visible)
    GDate gd = cal::JdnToGregorian(jdn);
    gd::Color gc = selected ? ui::WithAlpha(gd::Color(255, 255, 255, 255), 210)
                            : ui::WithAlpha(Th().textSoft, inMonth ? 210 : 110);
    std::wstring greg = util::FaDigits(gd.d) + L"/" + util::FaDigits(gd.m);
    ui::Text(g, greg, gd::RectF(r.X, r.Y + r.Height * 0.70f, r.Width, r.Height * 0.26f),
             small * 0.82f, gc, ui::AlignCenter);

    // small markers for occasions / holidays
    auto occ = OccasionsForJdn(jdn);
    bool hasHolidayOccasion = false, hasOccasion = false;
    for (auto& o : occ) {
        if (o.title.find(L"تعطیل رسمی") != std::wstring::npos) continue;
        if (o.holiday) hasHolidayOccasion = true;
        hasOccasion = true;
    }
    (void)hasHolidayOccasion;
    if (hasOccasion) {
        float dw = a.S(4);
        gd::SolidBrush b(selected ? gd::Color(255, 255, 255, 255)
                                  : (holiday ? Th().holiday : Th().accent));
        g.FillEllipse(&b, gd::RectF(r.X + r.Width / 2 - dw / 2, r.Y + r.Height - a.S(9), dw, dw));
    }
    if (today) {
        gd::Pen p(Th().accentDark, 1.6f);
        gd::GraphicsPath path;
        ui::RoundRect(path, gd::RectF(r.X + 1, r.Y + 1, r.Width - 2, r.Height - 2), a.S(13));
        g.DrawPath(&p, &path);
    }
}

void DrawGrid(gd::Graphics& g, const gd::RectF& area) {
    AppState& a = App();
    JDate first{a.calView.y, a.calView.m, 1};
    int startIdx = cal::WeekDayIndex(cal::JalaliToJdn(first));
    int dim = cal::JalaliMonthDays(a.calView.y, a.calView.m);
    JDate today = cal::Today();

    // weekday header
    float headH = area.Height * 0.075f;
    float cw = area.Width / 7.0f;
    for (int i = 0; i < 7; i++) {
        gd::RectF r(area.X + area.Width - (i + 1) * cw, area.Y, cw, headH);
        std::wstring name = cal::WeekDayName(i);
        ui::Text(g, name, r, a.S(13), i == 6 ? Th().holiday : Th().textSoft, ui::AlignCenter);
    }

    float gridY = area.Y + headH + a.S(2);
    float gridH = area.Height - headH - a.S(2);
    int rows = (startIdx + dim + 6) / 7;
    if (rows < 5) rows = 5;
    float cellH = gridH / rows;
    float pad = a.S(3);
    float small = a.S(12);

    for (int cell = 0; cell < rows * 7; cell++) {
        int col = cell % 7;
        int row = cell / 7;
        int dayNum = cell - startIdx + 1;
        gd::RectF r(area.X + area.Width - (col + 1) * cw + pad, gridY + row * cellH + pad,
                    cw - pad * 2, cellH - pad * 2);
        JDate d = first;
        bool inMonth = true;
        if (dayNum < 1) {
            // previous month day
            JDate prev = first;
            int pm = first.m - 1, py = first.y;
            if (pm < 1) { pm = 12; py--; }
            if (py < kMinYear) { inMonth = false; d = JDate{py, pm, 1}; }
            else {
                int pdim = cal::JalaliMonthDays(py, pm);
                d = JDate{py, pm, pdim + dayNum};
                inMonth = false;
            }
        } else if (dayNum > dim) {
            int nm = first.m + 1, ny = first.y;
            if (nm > 12) { nm = 1; ny++; }
            d = JDate{ny, nm, dayNum - dim};
            inMonth = false;
        } else {
            d = JDate{first.y, first.m, dayNum};
        }
        if (d.y < kMinYear || d.y > kMaxYear) continue;
        bool isToday = (d.y == today.y && d.m == today.m && d.d == today.d);
        bool sel = (d.y == a.selected.y && d.m == a.selected.m && d.d == a.selected.d);
        DrawMonthCell(g, r, d, inMonth, sel, isToday, small);
        if (inMonth && ui::Clicked(r)) {
            a.selected = d;
            a.calendarDetails = true;
            a.needRepaint = true;
        }
    }
}

void DrawMonthHeader(gd::Graphics& g, const gd::RectF& r) {
    AppState& a = App();
    ui::Card(g, r, a.S(24));
    float btn = a.S(34);
    float y = r.Y + (r.Height - btn) / 2;
    float h = r.Height * 0.40f;

    // right side: month/year title
    gd::RectF titleArea(r.X + r.Width - a.S(300), r.Y + a.S(6), a.S(288), h);
    ui::Text(g, cal::JalaliMonthName(a.calView.m) + L" " + util::FaDigits(a.calView.y), titleArea,
             a.S(20), Th().text, ui::AlignRight);
    GDate gd = cal::JdnToGregorian(cal::JalaliToJdn(JDate{a.calView.y, a.calView.m, 1}));
    GDate gdEnd = cal::JdnToGregorian(cal::JalaliToJdn(
        JDate{a.calView.y, a.calView.m, cal::JalaliMonthDays(a.calView.y, a.calView.m)}));
    std::wstring sub = L"میلادی: " + util::FaDigits(gd.d) + L" " + cal::GregorianMonthName(gd.m) +
                       L" تا " + util::FaDigits(gdEnd.d) + L" " + cal::GregorianMonthName(gdEnd.m) +
                       L" " + util::FaDigits(gdEnd.y);
    ui::Text(g, sub, gd::RectF(titleArea.X, r.Y + h + a.S(4), titleArea.Width, h * 0.82f),
             a.S(12), Th().textSoft, ui::AlignRight);

    // navigation cluster, left aligned
    float bx = r.X + a.S(14);
    auto navButton = [&](int icon, bool enabled, const wchar_t* tip) {
        gd::RectF b(bx, y, btn, btn);
        bx += btn + a.S(8);
        if (enabled && ui::Button(g, b, L"", 12, false, true, icon)) return true;
        if (!enabled) {
            gd::Color tint = ui::Blend(Th().surface, Th().dark, 0.10f);
            ui::ConvexButton(g, b, btn / 2, false, &tint);
            ui::Icon(g, gd::RectF(b.X + btn * 0.28f, b.Y + btn * 0.28f, btn * 0.44f, btn * 0.44f),
                     icon, ui::WithAlpha(Th().textSoft, 90));
        }
        return false;
    };
    if (navButton(ui::IcoNext, true, L"")) { ShiftMonth(a, -1); a.needRepaint = true; }
    if (navButton(ui::IcoPrev, true, L"")) { ShiftMonth(a, 1); a.needRepaint = true; }
    gd::RectF yearLbl(bx, y, a.S(92), btn);
    ui::Text(g, L"سال " + util::FaDigits(a.calView.y), yearLbl, a.S(12), Th().textSoft,
             ui::AlignRight);
    bx += a.S(96);
    if (navButton(ui::IcoPrev, a.calView.y > kMinYear, L"")) {
        a.calView.y = std::max(kMinYear, a.calView.y - 1);
        a.needRepaint = true;
    }
    if (navButton(ui::IcoNext, a.calView.y < kMaxYear, L"")) {
        a.calView.y = std::min(kMaxYear, a.calView.y + 1);
        a.needRepaint = true;
    }
    bx += a.S(6);
    gd::RectF todayR(bx, y, a.S(72), btn);
    if (ui::Button(g, todayR, L"امروز", a.S(12))) {
        a.calView = cal::Today();
        a.selected = cal::Today();
        a.needRepaint = true;
    }
    bx += a.S(80);

    // legend
    float ly = r.Y + r.Height * 0.62f;
    gd::SolidBrush hb(Th().holiday);
    g.FillEllipse(&hb, gd::RectF(bx, ly, a.S(7), a.S(7)));
    ui::Text(g, L"تعطیل", gd::RectF(bx + a.S(11), r.Y, a.S(44), r.Height), a.S(11), Th().textSoft,
             ui::AlignRight);
    gd::SolidBrush ab(Th().accent);
    g.FillEllipse(&ab, gd::RectF(bx + a.S(62), ly, a.S(7), a.S(7)));
    ui::Text(g, L"مناسبت", gd::RectF(bx + a.S(73), r.Y, a.S(50), r.Height), a.S(11), Th().textSoft,
             ui::AlignRight);
    ui::Text(g, L"عدد کوچک = تاریخ میلادی", gd::RectF(bx + a.S(130), r.Y, a.S(150), r.Height),
             a.S(10), ui::WithAlpha(Th().textSoft, 190), ui::AlignRight);
}

void DrawDayDetails(gd::Graphics& g, const gd::RectF& r) {
    AppState& a = App();
    ui::Card(g, r, a.S(24));
    JDate d = a.selected;
    long long jdn = cal::JalaliToJdn(d);
    GDate gd = cal::JdnToGregorian(jdn);
    HDate hd = cal::JdnToHijri(jdn + Cfg().hijriAdjust);
    int wd = cal::WeekDayIndex(jdn);
    bool holiday = cal::IsJalaliHoliday(d);
    auto occ = OccasionsForJdn(jdn);

    float x = r.X + a.S(18);
    float w = r.Width - a.S(36);
    float y = r.Y + a.S(14);

    // big solar date
    ui::Text(g, util::FaDigits(d.d), gd::RectF(x, y, a.S(78), a.S(66)), a.S(46),
             holiday ? Th().holiday : Th().accentDark, ui::AlignCenter);
    ui::Text(g, cal::WeekDayName(wd), gd::RectF(x + a.S(84), y + a.S(4), w - a.S(84), a.S(26)),
             a.S(16), Th().text, ui::AlignRight);
    ui::Text(g, util::FaDigits(d.d) + L" " + cal::JalaliMonthName(d.m) + L" " +
                 util::FaDigits(d.y),
             gd::RectF(x + a.S(84), y + a.S(30), w - a.S(84), a.S(24)), a.S(14), Th().textSoft,
             ui::AlignRight);
    y += a.S(76);

    // conversion rows (clicking a day shows the Gregorian equivalent)
    gd::RectF row1(x, y, w, a.S(34));
    ui::InsetPanel(g, row1, a.S(12));
    ui::Text(g, L"میلادی", gd::RectF(row1.X + a.S(12), row1.Y, a.S(60), row1.Height), a.S(12),
             Th().textSoft, ui::AlignRight);
    ui::Text(g, cal::GregorianDateText(gd), gd::RectF(row1.X, row1.Y, row1.Width - a.S(80),
                                                      row1.Height),
             a.S(14), Th().text, ui::AlignLeft);
    y += a.S(40);
    gd::RectF row2(x, y, w, a.S(34));
    ui::InsetPanel(g, row2, a.S(12));
    ui::Text(g, L"قمری", gd::RectF(row2.X + a.S(12), row2.Y, a.S(60), row2.Height), a.S(12),
             Th().textSoft, ui::AlignRight);
    ui::Text(g, cal::HijriDateText(hd), gd::RectF(row2.X, row2.Y, row2.Width - a.S(80),
                                                  row2.Height),
             a.S(14), Th().text, ui::AlignLeft);
    y += a.S(44);

    if (holiday) {
        gd::RectF chip(x + w - a.S(96), y, a.S(96), a.S(26));
        ui::Chip(g, chip, L"تعطیل رسمی", a.S(12), ui::Blend(Th().surface, Th().holiday, 0.22f));
        y += a.S(32);
    }
    if (d.m == 12 && d.d >= 29) {
        gd::RectF chip(x + w - a.S(120), y, a.S(120), a.S(26));
        ui::Chip(g, chip, L"آخرین روز سال", a.S(12), Th().surface);
        y += a.S(32);
    }

    // occasions
    ui::Text(g, L"مناسبت‌ها", gd::RectF(x, y, w, a.S(24)), a.S(14), Th().accentDark, ui::AlignRight);
    y += a.S(26);
    if (occ.empty()) {
        ui::Text(g, L"مناسبتی برای این روز ثبت نشده است", gd::RectF(x, y, w, a.S(24)), a.S(13),
                 Th().textSoft, ui::AlignRight);
        y += a.S(26);
    }
    float limit = r.Y + r.Height - a.S(96);
    for (auto& o : occ) {
        if (y > limit) break;
        gd::RectF dot(x + w - a.S(10), y + a.S(9), a.S(6), a.S(6));
        gd::SolidBrush b(o.holiday ? Th().holiday : Th().accent);
        g.FillEllipse(&b, gd::RectF(dot.X, dot.Y, dot.Width, dot.Height));
        ui::Text(g, o.title, gd::RectF(x, y, w - a.S(18), a.S(24)), a.S(13),
                 o.holiday ? Th().holiday : Th().text, ui::AlignRight);
        y += a.S(24);
    }

    // prayer times for the selected day (three columns, two rows)
    PrayerTimes t = TimesFor(d);
    float py = r.Y + r.Height - a.S(118);
    ui::Divider(g, x, x + w, py - a.S(8));
    ui::Text(g, L"اوقات شرعی " + CurrentLocation().name, gd::RectF(x, py, w, a.S(20)), a.S(12),
             Th().textSoft, ui::AlignRight);
    static const int order[] = {P_FAJR, P_SUNRISE, P_DHUHR, P_ASR, P_SUNSET, P_MAGHRIB, P_ISHA,
                                P_MIDNIGHT};
    float cw = w / 2.0f;
    for (int i = 0; i < 8; i++) {
        int col = i % 2, row = i / 2;
        gd::RectF cell(x + w - (col + 1) * cw - a.S(4), py + a.S(22) + row * a.S(23),
                       cw - a.S(8), a.S(21));
        bool soft = (order[i] == P_SUNRISE || order[i] == P_SUNSET || order[i] == P_MIDNIGHT);
        ui::Text(g, PrayerName(order[i]), gd::RectF(cell.X + a.S(44), cell.Y, cell.Width - a.S(44),
                                                    cell.Height),
                 a.S(11), soft ? Th().textSoft : Th().text, ui::AlignRight);
        ui::Text(g, t.Text(order[i]), gd::RectF(cell.X, cell.Y, a.S(42), cell.Height), a.S(11),
                 soft ? Th().textSoft : Th().accentDark, ui::AlignRight);
    }
}

void DrawOccasionList(gd::Graphics& g, const gd::RectF& r) {
    AppState& a = App();
    ui::Card(g, r, a.S(24));
    DrawSectionTitle(g, gd::RectF(r.X + a.S(16), r.Y + a.S(12), r.Width - a.S(32), a.S(38)),
                     L"مناسبت‌های ماه", cal::JalaliMonthName(a.calView.m) + L" " +
                         util::FaDigits(a.calView.y),
                     ui::IcoStar);
    float y = r.Y + a.S(58);
    int dim = cal::JalaliMonthDays(a.calView.y, a.calView.m);
    float limit = r.Y + r.Height - a.S(10);
    gd::RectF scrollTrack(r.X + a.S(6), y, a.S(6), limit - y);
    // (list is short enough for most months; wheel scrolling handled by the grid)
    for (int day = 1; day <= dim && y < limit; day++) {
        JDate d{a.calView.y, a.calView.m, day};
        long long jdn = cal::JalaliToJdn(d);
        auto occ = OccasionsForJdn(jdn);
        for (auto& o : occ) {
            if (o.title.find(L"تعطیل رسمی") != std::wstring::npos) continue;
            if (y >= limit) break;
            gd::RectF row(r.X + a.S(14), y, r.Width - a.S(28), a.S(26));
            bool holiday = o.holiday || cal::IsJalaliHoliday(d);
            ui::Text(g, util::FaDigits(day), gd::RectF(row.X, row.Y, a.S(26), row.Height), a.S(12),
                     holiday ? Th().holiday : Th().accentDark, ui::AlignCenter);
            ui::Text(g, o.title, gd::RectF(row.X + a.S(30), row.Y, row.Width - a.S(34),
                                           row.Height),
                     a.S(12), holiday ? Th().holiday : Th().text, ui::AlignRight);
            if (ui::Clicked(row)) {
                a.selected = d;
                a.needRepaint = true;
            }
            y += a.S(25);
        }
    }
}

} // namespace

void DrawCalendar(gd::Graphics& g, const gd::RectF& body) {
    AppState& a = App();
    float sideW = std::max(a.S(300), body.Width * 0.26f);
    gd::RectF header(body.X, body.Y, body.Width, a.S(66));
    gd::RectF grid(body.X, header.Y + header.Height + a.S(14), body.Width - sideW - a.S(16),
                   body.Height - header.Height - a.S(14));
    gd::RectF details(body.X + body.Width - sideW, header.Y + header.Height + a.S(14), sideW,
                      body.Height - header.Height - a.S(14));

    DrawMonthHeader(g, header);

    ui::Card(g, grid, a.S(26));
    DrawGrid(g, gd::RectF(grid.X + a.S(14), grid.Y + a.S(12), grid.Width - a.S(28),
                          grid.Height - a.S(20)));

    DrawDayDetails(g, details);
}
