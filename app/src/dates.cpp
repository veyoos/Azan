#include "dates.h"

namespace cal {

// ---------------------------------------------------------------------------
//  Julian day numbers.  JDN 2451545 = Friday 1 January 2000 (Gregorian).
// ---------------------------------------------------------------------------
long long GregorianToJdn(const GDate& g) {
    int a = (14 - g.m) / 12;
    int y = g.y + 4800 - a;
    int m = g.m + 12 * a - 3;
    return g.d + (153LL * m + 2) / 5 + 365LL * y + y / 4 - y / 100 + y / 400 - 32045;
}

GDate JdnToGregorian(long long jdn) {
    long long a = jdn + 32044;
    long long b = (4 * a + 3) / 146097;
    long long c = a - 146097 * b / 4;
    long long d = (4 * c + 3) / 1461;
    long long e = c - 1461 * d / 4;
    long long m = (5 * e + 2) / 153;
    GDate g;
    g.d = (int)(e - (153 * m + 2) / 5 + 1);
    g.m = (int)(m + 3 - 12 * (m / 10));
    g.y = (int)(100 * b + d - 4800 + m / 10);
    return g;
}

// ---------------------------------------------------------------------------
//  Jalali <-> JDN conversion.
//
//  Uses the break-year table of the official Iranian calendar (the algorithm
//  popularised by jalaali-js).  The simple 33-year arithmetic cycle drifts away
//  from the official calendar after 1407, so the break table is required for
//  the 1206..1450 range this application covers.
// ---------------------------------------------------------------------------
namespace {

int Trunc(int a, int b) { return (int)((double)a / (double)b); }
int Mod(int a, int b) { return a - Trunc(a, b) * b; }

struct JalCal {
    int leap;      // 0 -> 366 day year, 1 -> 365 day year
    int gy;        // Gregorian year the Jalali year starts in
    int march;     // day of March of 1 Farvardin
};

const int kBreaks[] = {-61, 9, 38, 199, 426, 686, 756, 818, 1111, 1181,
                       1210, 1635, 2060, 2097, 2192, 2262, 2324, 2394, 2456, 3178};

JalCal JalCalc(int jy) {
    int bl = (int)(sizeof(kBreaks) / sizeof(kBreaks[0]));
    int gy = jy + 621;
    int leapJ = -14;
    int jp = kBreaks[0];
    int jump = 0, n = 0;
    for (int i = 1; i < bl; i++) {
        int jm = kBreaks[i];
        jump = jm - jp;
        if (jy < jm) break;
        leapJ += Trunc(jump, 33) * 8 + Trunc(Mod(jump, 33), 4);
        jp = jm;
    }
    n = jy - jp;
    leapJ += Trunc(n, 33) * 8 + Trunc(Mod(n, 33) + 3, 4);
    if (Mod(jump, 33) == 4 && jump - n == 4) leapJ += 1;
    int leapG = Trunc(gy, 4) - Trunc((Trunc(gy, 100) + 1) * 3, 4) - 150;
    int march = 20 + leapJ - leapG;
    if (jump - n < 6) n = n - jump + Trunc(jump + 4, 33) * 33;
    int leap = Mod(Mod(n + 1, 33) - 1, 4);
    if (leap == -1) leap = 4;
    JalCal r;
    r.leap = leap;                  // 0 == leap year (years since the last leap year)
    r.gy = gy;
    r.march = march;
    return r;
}

} // namespace

static long long DayOfMarch(int gy, int march) { return GregorianToJdn(GDate{gy, 3, march}); }

// month/day of a Jalali year from a 0-based day-of-year offset
static void JalaliMdFromOffset(int jy, long long k, JDate& out) {
    out.y = jy;
    if (k < 186) {
        out.m = 1 + (int)(k / 31);
        out.d = (int)(k % 31) + 1;
    } else {
        long long r = k - 186;
        out.m = 7 + (int)(r / 30);
        out.d = (int)(r % 30) + 1;
    }
}

long long JalaliToJdn(const JDate& j) {
    JalCal r = JalCalc(j.y);
    long long dayOfYear = (long long)((j.m - 1) * 31 - Trunc(j.m, 7) * (j.m - 7) + j.d - 1);
    return DayOfMarch(r.gy, r.march) + dayOfYear;
}

JDate JdnToJalali(long long jdn) {
    JDate j;
    GDate g = JdnToGregorian(jdn);
    int jy = g.y - 621;
    JalCal r = JalCalc(jy);
    long long start = DayOfMarch(r.gy, r.march);
    if (jdn >= start) {
        JalaliMdFromOffset(jy, jdn - start, j);
        return j;
    }
    // January / February of "g.y" belong to the previous Jalali year: the
    // offset (negative) is shifted into the second half of that year.
    long long k = jdn - start + 179;
    if (r.leap == 1) k += 1;
    if (k < 0) k = 0;                     // safety net (cannot happen)
    j.y = jy - 1;
    j.m = 7 + (int)(k / 30);
    j.d = (int)(k % 30) + 1;
    return j;
}

// ---------------------------------------------------------------------------
//  Lunar Hijri (tabulation of the Islamic astronomical calendar used by
//  Iranian almanacs).  1 Muharram 1 AH = JDN 1948440.
// ---------------------------------------------------------------------------
static const long long kHijriEpoch = 1948440;

static bool IsHijriLeap(int y) {
    // 30-year cycle with 11 leap years: 2,5,7,10,13,16,18,21,24,26,29
    static const int leap[] = {2, 5, 7, 10, 13, 16, 18, 21, 24, 26, 29};
    int r = Mod(y - 1, 30) + 1;
    for (int l : leap) if (l == r) return true;
    return false;
}

static int HijriYearLength(int y) { return IsHijriLeap(y) ? 355 : 354; }

// leap days contained in the years 1..y-1
static int HijriLeapsBefore(int y) {
    long long full = (y - 1) / 30;
    int rest = (int)((y - 1) % 30);
    int count = (int)(full * 11);
    static const int leap[] = {2, 5, 7, 10, 13, 16, 18, 21, 24, 26, 29};
    for (int l : leap)
        if (l <= rest) count++;
    return count;
}

static long long HijriFirstDayJdn(int y) {
    return kHijriEpoch + 354LL * (y - 1) + HijriLeapsBefore(y);
}

static int HijriMonthDays(int y, int m) {
    if (m == 12) return HijriYearLength(y) - 325;   // 29 or 30
    return (m % 2 == 1) ? 30 : 29;
}

long long HijriToJdn(const HDate& h) {
    long long jdn = HijriFirstDayJdn(h.y);
    for (int m = 1; m < h.m; m++) jdn += HijriMonthDays(h.y, m);
    return jdn + h.d - 1;
}

HDate JdnToHijri(long long jdn) {
    int y = (int)((jdn - kHijriEpoch) * 30 / 10631) + 1;
    while (HijriFirstDayJdn(y) > jdn) y--;
    while (HijriFirstDayJdn(y + 1) <= jdn) y++;
    long long rest = jdn - HijriFirstDayJdn(y);
    int m = 1;
    while (m < 12 && rest >= HijriMonthDays(y, m)) { rest -= HijriMonthDays(y, m); m++; }
    HDate h; h.y = y; h.m = m; h.d = (int)rest + 1;
    return h;
}

// ---------------------------------------------------------------------------
int JalaliMonthDays(int y, int m) {
    if (m <= 6) return 31;
    if (m <= 11) return 30;
    return IsJalaliLeap(y) ? 30 : 29;
}

bool IsJalaliLeap(int y) { return JalCalc(y).leap == 0; }

int JalaliDayOfYear(const JDate& j) {
    return (int)(JalaliToJdn(j) - JalaliToJdn(JDate{j.y, 1, 1})) + 1;
}

int DaysInGregorianMonth(int y, int m) {
    static const int dm[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (m == 2 && ((y % 4 == 0 && y % 100 != 0) || y % 400 == 0)) return 29;
    return dm[(m - 1) % 12];
}

static const wchar_t* kMonths[12] = {L"فروردین", L"اردیبهشت", L"خرداد", L"تیر", L"مرداد", L"شهریور",
                                     L"مهر", L"آبان", L"آذر", L"دی", L"بهمن", L"اسفند"};
static const wchar_t* kHijriMonths[12] = {L"محرم", L"صفر", L"ربیع‌الاول", L"ربیع‌الثانی",
                                          L"جمادی‌الاول", L"جمادی‌الثانی", L"رجب", L"شعبان",
                                          L"رمضان", L"شوال", L"ذی‌القعده", L"ذی‌الحجه"};
static const wchar_t* kGregMonths[12] = {L"ژانویه", L"فوریه", L"مارس", L"آوریل", L"مه", L"ژوئن",
                                         L"ژوئیه", L"اوت", L"سپتامبر", L"اکتبر", L"نوامبر", L"دسامبر"};
static const wchar_t* kWeek[7] = {L"شنبه", L"یکشنبه", L"دوشنبه", L"سه‌شنبه", L"چهارشنبه",
                                  L"پنجشنبه", L"جمعه"};

std::wstring JalaliMonthName(int m) { return (m >= 1 && m <= 12) ? kMonths[m - 1] : L""; }
std::wstring HijriMonthName(int m) { return (m >= 1 && m <= 12) ? kHijriMonths[m - 1] : L""; }
std::wstring GregorianMonthName(int m) { return (m >= 1 && m <= 12) ? kGregMonths[m - 1] : L""; }
std::wstring WeekDayName(int idx) { return (idx >= 0 && idx < 7) ? kWeek[idx] : L""; }

// JDN 2451545 = 1 January 2000 = Saturday (index 0, our week starts on Saturday)
int WeekDayIndex(long long jdn) { return (int)(((jdn - 2451545) % 7 + 7) % 7); }

JDate Today() {
    SYSTEMTIME st;
    GetLocalTime(&st);
    return JdnToJalali(GregorianToJdn(GDate{st.wYear, st.wMonth, st.wDay}));
}

GDate GregorianToday() {
    SYSTEMTIME st;
    GetLocalTime(&st);
    return GDate{st.wYear, st.wMonth, st.wDay};
}

long long TodayJdn() {
    GDate g = GregorianToday();
    return GregorianToJdn(g);
}

// ---------------------------------------------------------------------------
//  Official Iranian holidays (fixed dates).  Religious ones are computed from
//  the lunar calendar in occasions.cpp so they move every year.
// ---------------------------------------------------------------------------
bool IsJalaliHoliday(const JDate& d) {
    if (WeekDayIndex(JalaliToJdn(d)) == 6) return true;          // Friday
    struct MD { int m, d; };
    static const MD fixed[] = {{1, 1},  {1, 2},  {1, 3},  {1, 4},   {1, 12}, {1, 13},
                               {3, 14}, {3, 15}, {11, 22}, {12, 29}};
    for (const auto& f : fixed)
        if (d.m == f.m && d.d == f.d) {
            if (d.m == 12 && d.d == 29 && IsJalaliLeap(d.y)) continue;  // 30 Esfand
            return true;
        }
    if (d.m == 12 && d.d == 30) return true;                     // only exists in leap years
    return false;
}

std::wstring NumberText(int v) {
    std::wstring s = std::to_wstring(v);
    return Cfg().convertDigits ? util::FaDigits(s) : s;
}

std::wstring JalaliDateText(const JDate& d, bool withWeekday) {
    std::wstring out;
    if (withWeekday) out += WeekDayName(WeekDayIndex(JalaliToJdn(d))) + L" ";
    out += NumberText(d.d) + L" " + JalaliMonthName(d.m) + L" " + NumberText(d.y);
    return out;
}

std::wstring GregorianDateText(const GDate& g) {
    return NumberText(g.d) + L" " + GregorianMonthName(g.m) + L" " + NumberText(g.y);
}

std::wstring HijriDateText(const HDate& h) {
    return NumberText(h.d) + L" " + HijriMonthName(h.m) + L" " + NumberText(h.y);
}

} // namespace cal
