#include "prayer.h"

using namespace cal;

// ---------------------------------------------------------------------------
//  A curated list of Iranian cities; the user picks one as the default and all
//  prayer times are computed locally from its coordinates (works offline).
// ---------------------------------------------------------------------------
const City kCities[] = {
    {L"تهران", 35.6892, 51.3890, 210},
    // ---- استان کرمان (all counties; سیرجان is the default city) ------------
    {L"سیرجان", 29.4519, 55.6814, 210},
    {L"کرمان", 30.2839, 57.0834, 210},
    {L"رفسنجان", 30.4067, 55.9939, 210},
    {L"جیرفت", 28.6755, 57.7377, 210},
    {L"بم", 29.1061, 58.3569, 210},
    {L"زرند", 30.8130, 56.5639, 210},
    {L"بردسیر", 29.9256, 56.5722, 210},
    {L"کهنوج", 27.9510, 57.7000, 210},
    {L"شهربابک", 30.1144, 55.1186, 210},
    {L"بافت", 29.2344, 56.6044, 210},
    {L"راور", 31.2667, 56.8000, 210},
    {L"انار", 30.8694, 55.2703, 210},
    {L"ریگان", 28.6667, 59.0167, 210},
    {L"فهرج", 28.9500, 58.8833, 210},
    {L"رودبار", 28.0333, 57.7833, 210},
    {L"منوجان", 27.3833, 57.5000, 210},
    {L"قلعه‌گنج", 27.5236, 57.8806, 210},
    {L"نرماشیر", 28.9508, 58.6928, 210},
    {L"ارزوئیه", 28.4425, 56.3672, 210},
    {L"فاریاب", 28.2000, 57.2167, 210},
    {L"رابر", 29.2894, 56.9839, 210},
    {L"پاریز", 29.8600, 55.7500, 210},
    {L"کوهبنان", 31.4103, 56.2817, 210},
    {L"مشهد", 36.2605, 59.6168, 210},
    {L"اصفهان", 32.6546, 51.6680, 210},
    {L"کرج", 35.8400, 50.9391, 210},
    {L"شیراز", 29.5918, 52.5837, 210},
    {L"تبریز", 38.0962, 46.2738, 210},
    {L"قم", 34.6416, 50.8746, 210},
    {L"اهواز", 31.3183, 48.6706, 210},
    {L"کرمانشاه", 34.3142, 47.0650, 210},
    {L"ارومیه", 37.5527, 45.0760, 210},
    {L"رشت", 37.2808, 49.5832, 210},
    {L"زاهدان", 29.4963, 60.8629, 210},
    {L"همدان", 34.7983, 48.5148, 210},
    {L"یزد", 31.8974, 54.3569, 210},
    {L"اردبیل", 38.2498, 48.2933, 210},
    {L"بندرعباس", 27.1865, 56.2808, 210},
    {L"اراک", 34.0917, 49.6892, 210},
    {L"اسلام‌شهر", 35.5560, 51.2340, 210},
    {L"زنجان", 36.6769, 48.4963, 210},
    {L"ساری", 36.5633, 53.0601, 210},
    {L"سنندج", 35.3113, 46.9968, 210},
    {L"قزوین", 36.2688, 50.0041, 210},
    {L"خرم‌آباد", 33.4878, 48.3558, 210},
    {L"گرگان", 36.8456, 54.4393, 210},
    {L"بجنورد", 37.4747, 57.3290, 210},
    {L"بیرجند", 32.8663, 59.2211, 210},
    {L"بوشهر", 28.9234, 50.8203, 210},
    {L"ایلام", 33.6374, 46.4227, 210},
    {L"شهرکرد", 32.3256, 50.8644, 210},
    {L"یاسوج", 30.6682, 51.5880, 210},
    {L"بابل", 36.5513, 52.6789, 210},
    {L"آبادان", 30.3392, 48.3043, 210},
    {L"دزفول", 32.3800, 48.4050, 210},
    {L"کیش", 26.5572, 53.9805, 210},
    {L"قشم", 26.9490, 56.2690, 210},
    {L"چابهار", 25.2919, 60.6430, 210},
    {L"ماهشهر", 30.5589, 49.1981, 210},
    {L"سقز", 36.2466, 46.2736, 210},
    {L"مراغه", 37.3900, 46.2400, 210},
    {L"خوی", 38.5500, 44.9500, 210},
    {L"نیشابور", 36.2133, 58.7958, 210},
    {L"سبزوار", 36.2126, 57.6819, 210},
    {L"شاهرود", 36.4180, 54.9760, 210},
    {L"کاشان", 33.9833, 51.4333, 210},
    {L"نجف‌آباد", 32.6300, 51.3600, 210},
    {L"ملایر", 34.2969, 48.8236, 210},
    {L"بروجرد", 33.8940, 48.7516, 210},
    {L"قائم‌شهر", 36.4631, 52.8600, 210},
    {L"گرمسار", 35.2210, 52.3400, 210},
    {L"لاهیجان", 37.2021, 49.9968, 210},
    {L"انزلی", 37.4726, 49.4622, 210},
    {L"جهرم", 28.5000, 53.5600, 210},
    {L"مرودشت", 29.8740, 52.8020, 210},
    {L"سمنان", 35.5769, 53.3870, 210},
    {L"دماوند", 35.7180, 52.0710, 210},
    {L"ورامین", 35.3240, 51.6460, 210},
    {L"شهریار", 35.6590, 51.0590, 210},
    {L"رباط‌کریم", 35.4660, 51.0800, 210},
    {L"پاکدشت", 35.4730, 51.6860, 210},
    {L"قرچک", 35.4400, 51.5700, 210},
};
const int kCityCount = (int)(sizeof(kCities) / sizeof(kCities[0]));

// The default city is Sirjan (province of Kerman); resolved by name so the
// value survives any reordering of the table above.
int FindCityIndex(const wchar_t* name) {
    for (int i = 0; i < kCityCount; i++)
        if (wcscmp(kCities[i].name, name) == 0) return i;
    return 0;
}
const int kDefaultCity = FindCityIndex(L"سیرجان");

// ---------------------------------------------------------------------------
//  Calculation method
//
//  The app ships with one method only - the one the Iranian prayer-time sites
//  (and the Institute of Geophysics of the University of Tehran, which those
//  sites follow) use:
//      fajr 17.7 deg, isha 14 deg, maghrib/sunset 4.5 deg below the horizon,
//      asr at the 1x shadow, noon = true solar noon, and NO precaution minutes.
//  Verified against bahesab.ir/time/sirjan: fajr 05:02-05:03, sunrise 06:25,
//  noon 11:37, asr 14:29, sunset 16:48, maghrib 17:07, isha 17:53.
//  The user asked for the choice of methods to be removed, so the table has a
//  single row and the settings screen only shows it as information.
// ---------------------------------------------------------------------------
const CalcMethod kMethods[] = {
    {L"مؤسسه ژئوفیزیک دانشگاه تهران",
     L"فجر ۱۷/۷ درجه، عشا ۱۴ درجه، مغرب ۴/۵ درجه، عصر با سایه یک‌برابر",
     17.7, 14.0, 4.5, true},
};
const int kMethodCount = (int)(sizeof(kMethods) / sizeof(kMethods[0]));

GeoLocation CurrentLocation() {
    Settings& s = Cfg();
    // A fresh install has no city yet: fall back to the default one here as well,
    // so every caller (including the preview and the tests) agrees on the city.
    if (!s.manualLocation && (s.cityIndex < 0 || s.cityIndex >= kCityCount))
        s.cityIndex = kDefaultCity;
    GeoLocation g;
    if (!s.manualLocation && s.cityIndex >= 0 && s.cityIndex < kCityCount) {
        const City& c = kCities[s.cityIndex];
        g.lat = c.lat;
        g.lon = c.lon;
        g.tzOffsetMin = c.tzOffsetMin;
        g.name = c.name;
    } else {
        g.lat = s.manualLat;
        g.lon = s.manualLon;
        g.tzOffsetMin = s.tzOffsetMin;
        g.name = L"موقعیت دستی";
    }
    return g;
}

// ---------------------------------------------------------------------------
//  Astronomy - solar position with the NOAA / Meeus low precision algorithm.
// ---------------------------------------------------------------------------
namespace {

const double kPi = 3.14159265358979323846;
double Deg2Rad(double d) { return d * kPi / 180.0; }
double Rad2Deg(double r) { return r * 180.0 / kPi; }
double Rev(double a) { a = fmod(a, 360.0); return a < 0 ? a + 360.0 : a; }
double RevH(double h) { h = fmod(h, 24.0); return h < 0 ? h + 24.0 : h; }
double Sgn(double v) { return v < 0 ? -1.0 : 1.0; }

struct SunData { double decl; double eqTimeMin; };

SunData SunPosition(const GDate& g) {
    double jdn = (double)GregorianToJdn(g);          // integer JDN at noon
    double t = (jdn - 2451545.0) / 36525.0;
    double L0 = Rev(280.46646 + t * (36000.76983 + 0.0003032 * t));
    double M = Rev(357.52911 + t * (35999.05029 - 0.0001537 * t));
    double e = 0.016708634 - t * (0.000042037 + 0.0000001267 * t);
    double Mr = Deg2Rad(M);
    double C = sin(Mr) * (1.914602 - t * (0.004817 + 0.000014 * t)) +
               sin(2 * Mr) * (0.019993 - 0.000101 * t) + sin(3 * Mr) * 0.000289;
    double trueLong = L0 + C;
    double omega = 125.04 - 1934.136 * t;
    double lambda = trueLong - 0.00569 - 0.00478 * sin(Deg2Rad(omega));
    double eps0 = 23.0 + (26.0 + (21.448 - t * (46.815 + t * (0.00059 - t * 0.001813))) / 60.0) / 60.0;
    double eps = eps0 + 0.00256 * cos(Deg2Rad(omega));
    SunData s;
    s.decl = Rad2Deg(asin(sin(Deg2Rad(eps)) * sin(Deg2Rad(lambda))));
    double y = pow(tan(Deg2Rad(eps / 2.0)), 2);
    double L0r = Deg2Rad(L0);
    s.eqTimeMin = 4.0 * Rad2Deg(y * sin(2 * L0r) - 2 * e * sin(Mr) + 4 * e * y * sin(Mr) * cos(2 * L0r) -
                                0.5 * y * y * sin(4 * L0r) - 1.25 * e * e * sin(2 * Mr));
    return s;
}

// Hour angle (in hours) for the sun at a given altitude; NaN when it never
// reaches that altitude on that day (polar / high latitude cases).
double HourAngleHours(double lat, double decl, double altitude) {
    double cosH = (sin(Deg2Rad(altitude)) - sin(Deg2Rad(lat)) * sin(Deg2Rad(decl))) /
                  (cos(Deg2Rad(lat)) * cos(Deg2Rad(decl)));
    if (cosH > 1.0 || cosH < -1.0) return std::nan("");
    return Rad2Deg(acos(cosH)) / 15.0;
}

} // namespace

std::wstring PrayerTimes::Text(int idx) const {
    int m = ((minutes[idx] % 1440) + 1440) % 1440;
    std::wstring s = util::Pad2(m / 60) + L":" + util::Pad2(m % 60);
    return Cfg().convertDigits ? util::FaDigits(s) : s;
}

std::wstring PrayerName(int idx) {
    switch (idx) {
        case P_FAJR: return L"اذان صبح";
        case P_SUNRISE: return L"طلوع آفتاب";
        case P_DHUHR: return L"اذان ظهر";
        case P_ASR: return L"اذان عصر";
        case P_SUNSET: return L"غروب آفتاب";
        case P_MAGHRIB: return L"اذان مغرب";
        case P_ISHA: return L"اذان عشا";
        case P_MIDNIGHT: return L"نیمه‌شب شرعی";
    }
    return L"";
}

namespace {

struct SunNow { double decl; double eqtMin; };

// Sun declination (deg) and equation of time (minutes) at a Julian Day that
// already contains the time of day.
SunNow SunAt(double jd) {
    double t = (jd - 2451545.0) / 36525.0;
    double L0 = Rev(280.46646 + t * (36000.76983 + 0.0003032 * t));
    double M = Rev(357.52911 + t * (35999.05029 - 0.0001537 * t));
    double e = 0.016708634 - t * (0.000042037 + 0.0000001267 * t);
    double Mr = Deg2Rad(M);
    double C = sin(Mr) * (1.914602 - t * (0.004817 + 0.000014 * t)) +
               sin(2 * Mr) * (0.019993 - 0.000101 * t) + sin(3 * Mr) * 0.000289;
    double omega = 125.04 - 1934.136 * t;
    double lambda = L0 + C - 0.00569 - 0.00478 * sin(Deg2Rad(omega));
    double eps0 = 23.0 + (26.0 + (21.448 - t * (46.815 + t * (0.00059 - t * 0.001813))) / 60.0) / 60.0;
    double eps = eps0 + 0.00256 * cos(Deg2Rad(omega));
    SunNow s;
    s.decl = Rad2Deg(asin(sin(Deg2Rad(eps)) * sin(Deg2Rad(lambda))));
    double y2 = pow(tan(Deg2Rad(eps / 2.0)), 2);
    double L0r = Deg2Rad(L0);
    s.eqtMin = 4.0 * Rad2Deg(y2 * sin(2 * L0r) - 2 * e * sin(Mr) +
                             4 * e * y2 * sin(Mr) * cos(2 * L0r) -
                             0.5 * y2 * y2 * sin(4 * L0r) - 1.25 * e * e * sin(2 * Mr));
    return s;
}

// Local clock hour of an event at `altitude` degrees.  Declination and the
// equation of time are re-evaluated at the event time itself (two iterations are
// already within a second; four are exact to the rounding), which is what makes
// the output agree with bahesab.ir to the minute.
double EventHour(const GDate& g, const GeoLocation& loc, double altitude, bool morning) {
    double tz = loc.tzOffsetMin / 60.0;
    double jdn = (double)GregorianToJdn(g);
    double hour = morning ? 5.0 : 17.0;
    for (int iter = 0; iter < 4; iter++) {
        SunNow s = SunAt(jdn + (hour - tz) / 24.0);
        double noon = 12.0 - loc.lon / 15.0 - s.eqtMin / 60.0 + tz;
        double h = HourAngleHours(loc.lat, s.decl, altitude);
        if (h != h) return std::nan("");
        hour = morning ? noon - h : noon + h;
    }
    return hour;
}

// True solar noon (local clock hour).
double SolarNoon(const GDate& g, const GeoLocation& loc) {
    double tz = loc.tzOffsetMin / 60.0;
    double jdn = (double)GregorianToJdn(g);
    SunNow s = SunAt(jdn + 0.5);
    return 12.0 - loc.lon / 15.0 - s.eqtMin / 60.0 + tz;
}

int ToMinutes(double hours) {
    if (hours != hours) return 0;
    long m = lround(hours * 60.0);
    return (int)((m % 1440 + 1440) % 1440);
}

} // namespace

PrayerTimes ComputePrayerTimes(const JDate& j, const GeoLocation& loc, int methodIdx, int asrJuristic) {
    (void)methodIdx;   // a single method ships with the app
    PrayerTimes out;
    const CalcMethod& M = kMethods[0];
    GDate g = JdnToGregorian(JalaliToJdn(j));
    double shadow = (asrJuristic == 1) ? 2.0 : 1.0;

    double noon = SolarNoon(g, loc);
    SunNow noonSun = SunAt((double)GregorianToJdn(g) + 0.5);
    double asrAlt = Rad2Deg(atan(1.0 / (shadow + tan(Deg2Rad(fabs(loc.lat - noonSun.decl))))));

    double hFajr = EventHour(g, loc, -M.fajrAngle, true);
    double hSunrise = EventHour(g, loc, -0.833, true);
    double hAsr = EventHour(g, loc, asrAlt, false);
    double hSunset = EventHour(g, loc, -0.833, false);
    double hMaghrib = EventHour(g, loc, -M.maghribAngle, false);
    double hIsha = M.ishaAngle > 0 ? EventHour(g, loc, -M.ishaAngle, false) : std::nan("");

    out.valid = (hFajr == hFajr) && (hSunrise == hSunrise) && (hSunset == hSunset);

    out.minutes[P_FAJR] = ToMinutes(hFajr == hFajr ? hFajr : noon - 1.5);
    out.minutes[P_SUNRISE] = ToMinutes(hSunrise == hSunrise ? hSunrise : noon - 0.5);
    out.minutes[P_DHUHR] = ToMinutes(noon);
    out.minutes[P_ASR] = ToMinutes(hAsr == hAsr ? hAsr : noon + 3.0);
    out.minutes[P_SUNSET] = ToMinutes(hSunset == hSunset ? hSunset : noon + 5.5);
    out.minutes[P_MAGHRIB] = ToMinutes(hMaghrib == hMaghrib ? hMaghrib
                                                            : out.minutes[P_SUNSET] + M.maghribAngle);
    out.minutes[P_ISHA] = ToMinutes(hIsha == hIsha ? hIsha : out.minutes[P_MAGHRIB] + 14.0 / 15.0);

    // shari midnight: the middle of the night between sunset and dawn
    int sunset = out.minutes[P_SUNSET], fajr = out.minutes[P_FAJR];
    out.minutes[P_MIDNIGHT] = (sunset + (1440 + fajr - sunset) / 2) % 1440;
    return out;
}

int NowMinutes() {
    SYSTEMTIME st;
    GetLocalTime(&st);
    return st.wHour * 60 + st.wMinute;
}

int NowSeconds() {
    SYSTEMTIME st;
    GetLocalTime(&st);
    return st.wHour * 3600 + st.wMinute * 60 + st.wSecond;
}

int NextPrayerIndex(const PrayerTimes& t, int nowMin) {
    static const int order[] = {P_FAJR, P_SUNRISE, P_DHUHR, P_ASR, P_SUNSET, P_MAGHRIB, P_ISHA, P_MIDNIGHT};
    for (int i = 0; i < 8; i++)
        if (t.minutes[order[i]] > nowMin) return order[i];
    return P_FAJR;
}
