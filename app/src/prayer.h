// Prayer time (اوقات شرعی) calculation - offline astronomical formulas.
#pragma once
#include "common.h"
#include "dates.h"

// Five times are shown (the user asked for the Asr and Isha azan rows to be
// removed): fajr, sunrise, dhuhr, sunset, maghrib (+ the Islamic midnight used by
// the countdown).  The ids keep their old numbers so saved settings stay valid.
enum PrayerId {
    P_FAJR = 0, P_SUNRISE = 1, P_DHUHR = 2, P_ASR = 3, P_SUNSET = 4,
    P_MAGHRIB = 5, P_ISHA = 6, P_MIDNIGHT = 7, P_COUNT = 8
};

struct City {
    const wchar_t* name;
    double lat;
    double lon;
    int tzOffsetMin;
};

struct CalcMethod {
    const wchar_t* name;
    const wchar_t* note;
    double fajrAngle;      // degrees below horizon
    double ishaAngle;      // > 0 : angle, <= 0 : minutes after maghrib = -ishaAngle
    double maghribAngle;   // <= 0 : minutes after sunset = -maghribAngle
    bool   maghribIsAngle;
};

extern const City        kCities[];
extern const int         kDefaultCity;      // index of the default city (سیرجان)
extern const int         kCityCount;
extern const CalcMethod  kMethods[];
extern const int         kMethodCount;

// Current effective location (city or manual)
struct GeoLocation { double lat, lon; int tzOffsetMin; std::wstring name; };
GeoLocation CurrentLocation();

struct PrayerTimes {
    int minutes[P_COUNT] = {0};   // minutes after local midnight
    bool valid = false;
    bool highLatitude = false;
    int  fajr(int) const { return 0; }
    std::wstring Text(int idx) const;
};

PrayerTimes  ComputePrayerTimes(const JDate& j, const GeoLocation& loc, int methodIdx, int asrJuristic);
std::wstring PrayerName(int idx);
int          NowMinutes();                    // minutes since local midnight
int          NowSeconds();                    // seconds since local midnight
int          NextPrayerIndex(const PrayerTimes& t, int nowMin);

// datebook of special days
struct Occasion { int month; int day; std::wstring title; bool holiday; };
std::vector<Occasion> OccasionsForJalali(const JDate& j);
std::vector<Occasion> OccasionsForJdn(long long jdn);
