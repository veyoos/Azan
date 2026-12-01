// Jalali (Solar Hijri), Gregorian, Hijri (Lunar) date conversions + helpers.
#pragma once
#include "common.h"

struct JDate { int y = 1405, m = 1, d = 1; };
struct GDate { int y = 2026, m = 1, d = 1; };
struct HDate { int y = 1447, m = 1, d = 1; };
struct YMD   { int y = 0, m = 0, d = 0; };

namespace cal {

// --- Julian day numbers ----------------------------------------------------
long long GregorianToJdn(const GDate& g);
GDate     JdnToGregorian(long long jdn);
long long JalaliToJdn(const JDate& j);
JDate     JdnToJalali(long long jdn);
long long HijriToJdn(const HDate& h);
HDate     JdnToHijri(long long jdn);

int  JalaliMonthDays(int y, int m);
bool IsJalaliLeap(int y);
int  JalaliDayOfYear(const JDate& j);
std::wstring JalaliMonthName(int m);
std::wstring HijriMonthName(int m);
std::wstring GregorianMonthName(int m);
std::wstring WeekDayName(int idx);          // 0 = شنبه
int  WeekDayIndex(long long jdn);           // 0 = شنبه .. 6 = جمعه
int  DaysInGregorianMonth(int y, int m);

JDate Today();
GDate GregorianToday();
long long TodayJdn();

bool IsJalaliHoliday(const JDate& d);
std::wstring JalaliDateText(const JDate& d, bool withWeekday = true);
std::wstring GregorianDateText(const GDate& g);
std::wstring HijriDateText(const HDate& h);
std::wstring NumberText(int v);             // honours "Persian digits" setting

} // namespace cal
