// The "azan is near" reminder card.  Kept apart from the window plumbing in
// main.cpp so the exact same drawing code can be rendered into a PNG by the
// preview harness.
#include "app.h"
#include "ui.h"

namespace {

} // namespace

// Persian digits with a colon in the middle.  Persian digits are "Arabic
// numbers" for the bidi algorithm, so "12:34" would be laid out as "34:12";
// the countdown is therefore handed to the renderer already in visual order.
std::wstring ReminderCountdownText(int leftSeconds) {
    if (leftSeconds < 0) leftSeconds = 0;
    std::wstring logical = util::Pad2(leftSeconds / 60) + L":" + util::Pad2(leftSeconds % 60);
    std::wstring fa = util::FaDigits(logical);
    std::reverse(fa.begin(), fa.end());
    return fa;
}

int DrawReminderCard(gd::Graphics& g, const gd::RectF& r, int slot, bool salavat) {
    // returns 1 = "پخش اذان" clicked, 2 = "بستن" clicked, 0 = nothing
    int idx = slot >= 0 ? SlotPrayerIndex(slot) : P_DHUHR;
    PrayerTimes t = TodayTimes();
    int left = t.minutes[idx] * 60 - NowSeconds();
    if (left < 0) left = 0;
    std::wstring title = SlotName(slot) + L" نزدیک است";
    std::wstring sub = L"تا اذان " + SlotName(slot) + L" — ساعت " + t.Text(idx);

    ui::Card(g, r, 22);
    ui::Icon(g, gd::RectF(r.X + r.Width - 54, r.Y + 18, 34, 34), ui::IcoAzan, Th().accentDark, 2.2f);
    ui::Text(g, title, gd::RectF(r.X + 18, r.Y + 20, r.Width - 80, 30), 18, Th().text,
             ui::AlignRight);

    // the big second-by-second countdown
    ui::Text(g, ReminderCountdownText(left), gd::RectF(r.X + 18, r.Y + 52, r.Width - 36, 56), 44,
             Th().accentDark, ui::AlignCenter);
    ui::Text(g, sub, gd::RectF(r.X + 18, r.Y + 106, r.Width - 36, 24), 13, Th().textSoft,
             ui::AlignCenter);
    ui::Text(g, salavat ? L"صلوات در حال پخش است…" : L"یادآوری اذان",
             gd::RectF(r.X + 18, r.Y + 130, r.Width - 36, 22), 12, Th().textSoft, ui::AlignCenter);

    float bw = (r.Width - 48) / 2;
    int result = 0;
    if (ui::Button(g, gd::RectF(r.X + r.Width - bw - 16, r.Y + r.Height - 58, bw, 42),
                   L"پخش اذان", 14, true, false, ui::IcoPlay))
        result = 1;
    if (ui::Button(g, gd::RectF(r.X + 16, r.Y + r.Height - 58, bw, 42), L"بستن", 14))
        result = 2;
    return result;
}
