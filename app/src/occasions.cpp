#include "prayer.h"

using namespace cal;
#include "gen_occasions.h"

namespace {

void AddSolar(std::vector<Occasion>& out, const JDate& j) {
    for (int i = 0; i < kSolarOccasionCount; i++) {
        const FixedOccasion& f = kSolarOccasions[i];
        if (f.month == j.m && f.day == j.d) out.push_back({j.m, j.d, f.title, f.holiday != 0});
    }
    // commemorations tied to the Jalali calendar (not fixed to a day number)
    int doy = JalaliDayOfYear(j);
    if (j.m == 12 && (j.d == 29 || j.d == 30)) { /* نفس روز ملی شدن نفت */ }
    if (doy == 1) out.push_back({j.m, j.d, L"تحویل سال نو خورشیدی", true});
}

void AddHijri(std::vector<Occasion>& out, long long jdn, int adjust) {
    HDate h = JdnToHijri(jdn + adjust);
    for (int i = 0; i < kHijriOccasionCount; i++) {
        const FixedOccasion& f = kHijriOccasions[i];
        if (f.month == h.m && f.day == h.d) out.push_back({h.m, h.d, f.title, f.holiday != 0});
    }
}

} // namespace

std::vector<Occasion> OccasionsForJdn(long long jdn) {
    JDate j = JdnToJalali(jdn);
    std::vector<Occasion> out;
    AddSolar(out, j);
    AddHijri(out, jdn, Cfg().hijriAdjust);

    // روز جهانی قدس: آخرین جمعه ماه مبارک رمضان
    HDate h = JdnToHijri(jdn + Cfg().hijriAdjust);
    if (h.m == 9) {
        HDate next = JdnToHijri(jdn + 1 + Cfg().hijriAdjust);
        if (next.m != 9 && WeekDayIndex(jdn) == 6)
            out.push_back({j.m, j.d, L"روز جهانی قدس - آخرین جمعه رمضان", false});
    }
    // تعطیلی رسمی روز جمعه
    if (WeekDayIndex(jdn) == 6)
        out.push_back({j.m, j.d, L"جمعه - تعطیل رسمی", true});
    return out;
}

std::vector<Occasion> OccasionsForJalali(const JDate& j) {
    return OccasionsForJdn(JalaliToJdn(j));
}
