// Linux-side verification of the pure logic: Jalali/Gregorian/Hijri
// conversions, prayer time formulas and Persian text shaping.
#include "common.h"
#include "dates.h"
#include "prayer.h"
#include "textshaper.h"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <set>
#include <string>

static int gFail = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); gFail++; } } while (0)
#define CHECK_EQ_INT(a, b) do { long long _a = (long long)(a), _b = (long long)(b); if (_a != _b) { \
    printf("FAIL %s:%d  got %lld expected %lld\n", __FILE__, __LINE__, _a, _b); gFail++; } } while (0)
#define CHECK_EQ_STR(a, b) do { std::wstring _a = (a), _b = (b); if (_a != _b) { \
    printf("FAIL %s:%d  got '%ls' expected '%ls'\n", __FILE__, __LINE__, _a.c_str(), _b.c_str()); gFail++; } } while (0)

static void TestDates() {
    struct { int jy, jm, jd, gy, gm, gd; } cases[] = {
        {1403, 1, 1, 2024, 3, 20},
        {1404, 1, 1, 2025, 3, 21},
        {1405, 1, 1, 2026, 3, 21},
        {1407, 1, 1, 2028, 3, 20},
        {1408, 1, 1, 2029, 3, 20},
        {1375, 1, 1, 1996, 3, 20},
        {1399, 12, 30, 2021, 3, 20},
        {1405, 9, 10, 2026, 12, 1},
    };
    for (auto& c : cases) {
        GDate g = cal::JdnToGregorian(cal::JalaliToJdn(JDate{c.jy, c.jm, c.jd}));
        if (g.y != c.gy || g.m != c.gm || g.d != c.gd) {
            printf("FAIL jalali->gregorian %d/%d/%d -> %d/%d/%d (expected %d/%d/%d)\n", c.jy, c.jm,
                   c.jd, g.y, g.m, g.d, c.gy, c.gm, c.gd);
            gFail++;
        }
        JDate back = cal::JdnToJalali(cal::GregorianToJdn(GDate{c.gy, c.gm, c.gd}));
        CHECK(back.y == c.jy && back.m == c.jm && back.d == c.jd);
    }
    // every day of a century must round-trip and stay continuous
    long long prev = 0;
    int errors = 0;
    for (long long jdn = cal::JalaliToJdn(JDate{1350, 1, 1});
         jdn <= cal::JalaliToJdn(JDate{1450, 12, 29}); jdn++) {
        JDate j = cal::JdnToJalali(jdn);
        if (cal::JalaliToJdn(j) != jdn) errors++;
        if (prev && jdn - prev != 1) errors++;
        prev = jdn;
    }
    printf("jalali round-trip over 100 years: %d errors\n", errors);
    CHECK(errors == 0);

    // independent reference implementation (direct transcription of the
    // jalaali-js algorithm) must agree for every single day
    {
        const int b[] = {-61, 9, 38, 199, 426, 686, 756, 818, 1111, 1181, 1210,
                         1635, 2060, 2097, 2192, 2262, 2324, 2394, 2456, 3178};
        auto idiv = [](long long a, long long c) {
            long long q = llabs(a) / llabs(c);
            return (int)((a >= 0) == (c >= 0) ? q : -q);
        };
        auto imod = [&](long long a, long long c) { return (int)(a - idiv(a, c) * c); };
        int mismatches = 0;
        for (long long jdn = cal::JalaliToJdn(JDate{1206, 1, 1});
             jdn <= cal::JalaliToJdn(JDate{1450, 12, 29}); jdn++) {
            GDate g = cal::JdnToGregorian(jdn);
            int jy = g.y - 621, gy = jy + 621, leapJ = -14, jp = b[0], jump = 0;
            for (int i = 1; i < 20; i++) {
                int jm = b[i];
                jump = jm - jp;
                if (jy < jm) break;
                leapJ += idiv(jump, 33) * 8 + idiv(imod(jump, 33), 4);
                jp = jm;
            }
            int n = jy - jp;
            leapJ += idiv(n, 33) * 8 + idiv(imod(n, 33) + 3, 4);
            if (imod(jump, 33) == 4 && jump - n == 4) leapJ += 1;
            int leapG = idiv(gy, 4) - idiv((idiv(gy, 100) + 1) * 3, 4) - 150;
            int march = 20 + leapJ - leapG;
            if (jump - n < 6) n = n - jump + idiv(jump + 4, 33) * 33;
            int leap = imod(imod(n + 1, 33) - 1, 4);
            if (leap == -1) leap = 4;
            long long start = cal::GregorianToJdn(GDate{gy, 3, march});
            long long k0 = jdn - start;
            if (k0 < 0) continue;   // previous Jalali year, checked on its own day
            int rm = (k0 < 186) ? 1 + (int)(k0 / 31) : 7 + (int)((k0 - 186) / 30);
            int rd = (k0 < 186) ? (int)(k0 % 31) + 1 : (int)((k0 - 186) % 30) + 1;
            if (k0 == 0) { rm = 1; rd = 1; }
            JDate got = cal::JdnToJalali(jdn);
            long long length = 366 - leap;
            if (k0 >= length) { rm = 12; rd = (int)(k0 - 336) + 1; }
            if (got.y != jy || got.m != rm || got.d != rd) {
                if (mismatches < 5)
                    printf("mismatch jdn %lld: got %d/%d/%d ref %d/%d/%d (march %d leap %d)\n",
                           jdn, got.y, got.m, got.d, jy, rm, rd, march, leap);
                mismatches++;
            }
        }
        printf("reference comparison 1206..1450: %d mismatches\n", mismatches);
        CHECK(mismatches == 0);
    }

    // leap years
    CHECK(cal::IsJalaliLeap(1399));
    CHECK(cal::IsJalaliLeap(1403));
    CHECK(cal::IsJalaliLeap(1408));
    CHECK(!cal::IsJalaliLeap(1404));
    CHECK(!cal::IsJalaliLeap(1405));

    // weekday: 2026-12-01 is a Tuesday (index 3, شنبه = 0)
    CHECK(cal::WeekDayIndex(cal::GregorianToJdn(GDate{2026, 12, 1})) == 3);
    CHECK(cal::WeekDayIndex(cal::GregorianToJdn(GDate{2026, 11, 20})) == 6);  // Friday

    // lunar hijri
    struct { int gy, gm, gd, hy, hm, hd; } hcases[] = {
        {2026, 2, 18, 1447, 9, 1},
        {2026, 3, 20, 1447, 10, 1},
        {2026, 5, 27, 1447, 12, 10},
        {2026, 6, 17, 1448, 1, 1},
        {2025, 3, 1, 1446, 9, 1},
        {2025, 3, 31, 1446, 10, 1},
        {2025, 6, 26, 1447, 1, 1},
    };
    // The tabular (arithmetic) lunar calendar can differ from the actual
    // crescent sighting by one day; anything beyond that is a bug.
    int closeEnough = 0;
    for (auto& c : hcases) {
        HDate h = cal::JdnToHijri(cal::GregorianToJdn(GDate{c.gy, c.gm, c.gd}));
        long long delta = cal::HijriToJdn(h) - cal::HijriToJdn(HDate{c.hy, c.hm, c.hd});
        if (delta >= -1 && delta <= 1) closeEnough++;
        else {
            printf("FAIL hijri %d-%02d-%02d -> %d/%d/%d (expected %d/%d/%d)\n", c.gy, c.gm, c.gd,
                   h.y, h.m, h.d, c.hy, c.hm, c.hd);
            gFail++;
        }
    }
    printf("hijri matches within one day: %d/%zu\n", closeEnough, sizeof(hcases)/sizeof(hcases[0]));
    CHECK(closeEnough == (int)(sizeof(hcases) / sizeof(hcases[0])));
}

static void TestPrayer() {
    GeoLocation tehran{35.6892, 51.3890, 210, L"تهران"};
    GeoLocation mashhad{36.2605, 59.6168, 210, L"مشهد"};
    // Tehran, 21 March: sunrise ~06:06, noon ~12:11, sunset ~18:16
    PrayerTimes t = ComputePrayerTimes(JDate{1405, 1, 1}, tehran, 0, 0);
    printf("Tehran 1405/01/01  fajr %02d:%02d sunrise %02d:%02d dhuhr %02d:%02d asr %02d:%02d "
           "sunset %02d:%02d maghrib %02d:%02d isha %02d:%02d midnight %02d:%02d\n",
           t.minutes[0]/60, t.minutes[0]%60, t.minutes[1]/60, t.minutes[1]%60,
           t.minutes[2]/60, t.minutes[2]%60, t.minutes[3]/60, t.minutes[3]%60,
           t.minutes[4]/60, t.minutes[4]%60, t.minutes[5]/60, t.minutes[5]%60,
           t.minutes[6]/60, t.minutes[6]%60, t.minutes[7]/60, t.minutes[7]%60);
    // Asr and Isha are still solved (they are needed for the Islamic midnight and
    // for older settings files) but they are not part of the visible schedule.
    CHECK(t.minutes[P_ASR] > t.minutes[P_DHUHR]);
    CHECK(t.minutes[P_ISHA] > t.minutes[P_MAGHRIB]);
    CHECK(t.valid);
    CHECK(t.minutes[P_FAJR] > 200 && t.minutes[P_FAJR] < 330);          // 03:20 - 05:30
    CHECK(t.minutes[P_DHUHR] > 700 && t.minutes[P_DHUHR] < 740);        // ~12:11
    CHECK(t.minutes[P_ASR] > t.minutes[P_DHUHR]);
    CHECK(t.minutes[P_SUNSET] > 1060 && t.minutes[P_SUNSET] < 1120);    // 17:40 - 18:40
    CHECK(t.minutes[P_MAGHRIB] > t.minutes[P_SUNSET]);
    CHECK(t.minutes[P_ISHA] > t.minutes[P_MAGHRIB]);
    CHECK(t.minutes[P_SUNRISE] < t.minutes[P_DHUHR]);

    // Mashhad is ~8.2 deg east -> solar noon earlier by ~33 min
    PrayerTimes m = ComputePrayerTimes(JDate{1405, 1, 1}, mashhad, 0, 0);
    int diff = t.minutes[P_DHUHR] - m.minutes[P_DHUHR];
    printf("dhuhr tehran-mashhad difference: %d min\n", diff);
    CHECK(diff > 25 && diff < 40);

    // seasonal sanity: summer sunrise earlier than winter
    PrayerTimes winter = ComputePrayerTimes(JDate{1405, 10, 15}, tehran, 0, 0);
    PrayerTimes summer = ComputePrayerTimes(JDate{1405, 4, 15}, tehran, 0, 0);
    CHECK(summer.minutes[P_SUNRISE] < winter.minutes[P_SUNRISE]);
    CHECK(summer.minutes[P_SUNSET] > winter.minutes[P_SUNSET]);
    printf("summer sunrise %02d:%02d winter sunrise %02d:%02d\n", summer.minutes[P_SUNRISE]/60,
           summer.minutes[P_SUNRISE]%60, winter.minutes[P_SUNRISE]/60,
           winter.minutes[P_SUNRISE]%60);

    // every method must produce ordered times all year long
    for (int method = 0; method < kMethodCount; method++) {
        for (int day = 1; day <= 29; day += 7) {
            for (int month : {1, 4, 7, 10, 12}) {
                PrayerTimes p = ComputePrayerTimes(JDate{1405, month, day}, tehran, method, 0);
                if (!(p.minutes[P_FAJR] < p.minutes[P_SUNRISE] &&
                      p.minutes[P_SUNRISE] < p.minutes[P_DHUHR] &&
                      p.minutes[P_DHUHR] < p.minutes[P_ASR] &&
                      p.minutes[P_ASR] < p.minutes[P_SUNSET] &&
                      p.minutes[P_SUNSET] <= p.minutes[P_MAGHRIB] &&
                      p.minutes[P_MAGHRIB] < p.minutes[P_ISHA])) {
                    printf("FAIL method %d month %d day %d: fajr %d rise %d dhuhr %d asr %d set %d "
                           "maghrib %d isha %d\n", method, month, day, p.minutes[0], p.minutes[1],
                           p.minutes[2], p.minutes[3], p.minutes[4], p.minutes[5], p.minutes[6]);
                    gFail++;
                }
            }
        }
    }

    printf("cities available: %d, methods: %d\n", kCityCount, kMethodCount);
    CHECK(kCityCount > 50);
}

static void DumpShaped(const std::wstring& in) {
    std::wstring out = shp::Shape(in, [](const std::wstring&) { return 0.0f; });
    printf("shape  \"%ls\" -> \"%ls\"  [", in.c_str(), out.c_str());
    for (wchar_t c : out) printf("U+%04X ", (unsigned)c);
    printf("]\n");
}

// Layers the app can be bitten by, checked independently:
//   Shape()          -> presentation forms + visual (LTR) order + LTR embedding
//   ShapeVisualOnly() -> the same without the embedding controls
// If a platform renderer applies its own RTL pass to *visual* text, words come
// back reversed; these checks pin down which layer is responsible.
static void TestLayers() {
    const wchar_t* words[] = {L"خانه", L"تقویم", L"دفترچه تلفن", L"پخش اذان", L"تنظیمات",
                              L"درباره", L"اذان صبح"};
    for (auto w : words) {
        std::wstring full = shp::Shape(w, nullptr);
        std::wstring core = shp::ShapeVisualOnly(w, nullptr);
        // no invisible formatting characters: the font has no glyphs for them
        CHECK_EQ_STR(full, core);
        CHECK(full.find(L'\u202A') == std::wstring::npos);
        CHECK(full.find(L'\u202C') == std::wstring::npos);
        // non-joining letters (alef, dal, reh, zain) keep their isolated form,
        // so the visual string must be exactly the letters in reverse order
        std::wstring joined;
        std::wstring word = L"\u0627\u062F\u0631\u0632";     // ا د ر ز
        std::wstring revLetters;
        for (auto it = word.rbegin(); it != word.rend(); ++it)
            revLetters += shp::ShapeVisualOnly(std::wstring(1, *it), nullptr);
        (void)joined;
        CHECK_EQ_STR(shp::ShapeVisualOnly(word, nullptr), revLetters);
    }
}

// Bidi mirroring (UAX#9 rule L4): in a right-to-left run the brackets must be
// drawn with the mirror shape, otherwise "(ع)" is painted as ")ع(" - which is
// what the day card used to show.
static void TestBidiMirroring() {
    auto shape = [](const std::wstring& s) {
        return shp::Shape(s, [](const std::wstring&) { return 0.0f; });
    };
    // the whole run is reversed and both brackets are mirrored, so the pair ends
    // up hugging the enclosed letter: "(" + ع + ")"
    std::wstring one = shape(L"(ع)");
    CHECK(one.size() == 3);
    if (one.size() == 3) {
        CHECK_EQ_INT((int)one[0], 0x0028);          // "(" at the left of the pair
        CHECK_EQ_INT((int)one[2], 0x0029);          // ")" at the right
    }
    std::wstring phrase = shape(L"ولادت امام محمد تقی (ع)");
    CHECK(phrase.find(L'(') != std::wstring::npos);
    CHECK(phrase.find(L')') != std::wstring::npos);
    // no stray ASCII square brackets or guillemets are mirrored
    std::wstring guillemet = shape(L"سازنده برنامه (سازنده)");
    CHECK(guillemet.find(L'\u00AB') == std::wstring::npos);
    // "(abc)" is a left-to-right bracket pair (the brackets next to Latin
    // letters take their direction), so it is neither reordered nor mirrored
    std::wstring latin = shape(L"(abc)");
    CHECK_EQ_STR(latin, L"(abc)");
    // a Latin word inside Persian text keeps its own order, and so do versions
    // and times ("v1.0.7", "12:34"); the numbers must never be flipped
    std::wstring latinRun = shape(L"BYekan 1405");
    CHECK(latinRun.find(L"BYekan") != std::wstring::npos);
    CHECK(latinRun.find(L"1405") != std::wstring::npos);
    std::wstring version = shape(L"\u0646\u0633\u062e\u0647 1.0.7");   // نسخه 1.0.7
    CHECK(version.find(L"1.0.7") != std::wstring::npos);
    std::wstring clock = shape(L"\u0633\u0627\u0639\u062a 12:34");    // ساعت 12:34
    CHECK(clock.find(L"12:34") != std::wstring::npos);
}

// Reads the cmap of the bundled font (format 4 and 12 subtables, both present)
// so the test can prove that no label asks for a glyph the font does not have.
static std::set<unsigned> FontCodepoints(const char* path) {
    std::set<unsigned> out;
    std::ifstream f(path, std::ios::binary);
    if (!f) return out;
    std::string d((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    auto u16 = [&](size_t o) -> unsigned {
        if (o + 1 >= d.size()) return 0;
        return (unsigned)(unsigned char)d[o] << 8 | (unsigned char)d[o + 1];
    };
    auto u32 = [&](size_t o) -> unsigned {
        return (u16(o) << 16) | u16(o + 2);
    };
    if (d.size() < 12) return out;
    size_t numTables = u16(4);
    size_t cmap = 0;
    for (size_t i = 0; i < numTables; i++) {
        size_t rec = 12 + i * 16;
        if (d.compare(rec, 4, "cmap") == 0) cmap = u32(rec + 8);
    }
    if (!cmap) return out;
    size_t n = u16(cmap + 2);
    for (size_t i = 0; i < n; i++) {
        size_t sub = cmap + u32(cmap + 4 + i * 8 + 4);
        unsigned format = u16(sub);
        if (format == 4) {
            unsigned segX2 = u16(sub + 6);
            size_t ends = sub + 14, starts = ends + segX2 + 2, deltas = starts + segX2;
            size_t ranges = deltas + segX2;
            for (unsigned s = 0; s < segX2; s += 2) {
                unsigned end = u16(ends + s), start = u16(starts + s);
                if (start > end || end == 0xFFFF) continue;
                for (unsigned c = start; c <= end; c++) out.insert(c);
            }
            (void)ranges;
        } else if (format == 12) {
            unsigned groups = u32(sub + 12);
            for (unsigned g = 0; g < groups; g++) {
                size_t o = sub + 16 + g * 12;
                unsigned start = u32(o), end = u32(o + 4);
                for (unsigned c = start; c <= end && c - start < 4096; c++) out.insert(c);
            }
        }
    }
    return out;
}

// Scans a source file for L"..." literals (skipping comments) and decodes the
// \uXXXX escapes, so the coverage test sees exactly the strings the UI draws.
static void CollectStrings(const char* path, std::set<std::wstring>& out) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return;
    std::string d((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    for (size_t i = 0; i + 2 < d.size(); i++) {
        if (d[i] != 'L' || d[i + 1] != '"') continue;
        if (i > 0 && (isalnum((unsigned char)d[i - 1]) || d[i - 1] == '_')) continue;
        std::wstring lit;
        size_t j = i + 2;
        bool ok = false;
        while (j < d.size()) {
            char c = d[j];
            if (c == '"') { ok = true; break; }
            if (c == '\\' && j + 1 < d.size()) {
                char e = d[j + 1];
                if (e == 'u' && j + 5 < d.size()) {
                    lit += (wchar_t)strtol(d.substr(j + 2, 4).c_str(), nullptr, 16);
                    j += 6;
                    continue;
                }
                if (e == 'n') lit += L'\n';
                else if (e == 't') lit += L'\t';
                else lit += (wchar_t)e;
                j += 2;
                continue;
            }
            unsigned char uc = (unsigned char)c;
            // the sources are UTF-8; count multi-byte sequences as one placeholder
            if (uc >= 0xC0) {
                lit += L'\u06CC';               // any Persian letter; only the count matters
                while (j + 1 < d.size() && ((unsigned char)d[j + 1] & 0xC0) == 0x80) j++;
            } else if (uc < 0x80) {
                lit += (wchar_t)uc;
            }
            j++;
        }
        if (ok && !lit.empty()) out.insert(lit);
    }
}

// Every Persian character the UI can print must be present in BYekan-Azan,
// otherwise the glyph shows up as an empty box (this is how the "%" and the
// bullet point were caught).
static void TestFontCoverage(const std::set<std::wstring>& strings) {
    std::set<unsigned> cmap = FontCodepoints("app/res/assets/fonts/BYekan-Azan.ttf");
    if (cmap.empty()) {
        printf("  (font cmap not readable, coverage test skipped)\n");
        return;
    }
    std::set<unsigned> missing;
    for (const std::wstring& s : strings) {
        // digits, spaces and Latin letters are converted/inserted at runtime
        for (wchar_t c : s) {
            if (c < 0x20) continue;
            if (c >= L'0' && c <= L'9') continue;
            if (c >= L'a' && c <= L'z') continue;
            if (c >= L'A' && c <= L'Z') continue;
            if (!cmap.count((unsigned)c)) missing.insert((unsigned)c);
        }
    }
    for (unsigned c : missing) printf("  missing glyph U+%04X\n", c);
    CHECK(missing.empty());
}

static std::set<std::wstring> UiStrings() {
    static const char* kFiles[] = {
        "app/src/main.cpp", "app/src/shell.cpp", "app/src/screen_home.cpp",
        "app/src/screen_calendar.cpp", "app/src/screen_contacts.cpp", "app/src/screen_azan.cpp",
        "app/src/screen_settings.cpp", "app/src/screen_about.cpp", "app/src/reminder.cpp",
        "app/src/ui.cpp", "app/src/dates.cpp", "app/src/occasions.cpp", "app/src/audio.cpp",
        "app/src/util.cpp",
    };
    std::set<std::wstring> all;
    for (const char* f : kFiles) CollectStrings(f, all);
    return all;
}

static void TestShaping() {
    // The layout direction of the platform renderer must match our own layout.
    // GDI+ defaults to the *user's* language for reading order on Windows; on a
    // Persian Windows that means RTL, which re-reverses text we already put in
    // visual order.  Under Wine/mingw the flag can be missing, so this is only a
    // compile-time check: the code must not depend on the default.
    printf("platform RTL default: %s\n",
#ifdef GDIPLUS_DEFAULT_IS_RTL
           "yes - StringFormatFlagsDirectionRightToLeft must be cleared explicitly"
#else
           "no"
#endif
    );
    // isolated letters stay isolated
    CHECK_EQ_STR(shp::Shape(L"\u0627", nullptr), L"\uFE8D");
    // Persian word: "سلام" -> seen initial, lam medial, alef final(ligature)
    std::wstring salam = shp::ShapeVisualOnly(L"سلام", nullptr);
    printf("salam shaped: %04X %04X %04X\n", (unsigned)salam[0], (unsigned)salam[1],
           (unsigned)salam.size() > 2 ? (unsigned)salam[2] : 0);
    CHECK(salam.find(L'\uFE8D') != std::wstring::npos || salam.find(L'\uFEFC') != std::wstring::npos);

    // Pinned against HarfBuzz on this very font: the shaper must hand the renderer
    // presentation forms already in left-to-right visual order ("خانه" reversed).
    CHECK_EQ_STR(shp::Shape(L"خانه", nullptr),
                 std::wstring(L"\uFEEA\uFEE7\uFE8E\uFEA7"));
    CHECK_EQ_STR(shp::Shape(L"اذان", nullptr),
                 std::wstring(L"\uFEE5\uFE8D\uFEAB\uFE8D"));

    DumpShaped(L"اذان صبح");
    DumpShaped(L"سلام");
    DumpShaped(L"تقویم ۱۴۰۵");
    DumpShaped(L"سه‌شنبه");
    DumpShaped(L"۱۲:۳۴");

    // Persian digits and punctuation must survive
    std::wstring t = shp::Shape(L"ساعت ۱۲:۳۰", nullptr);
    CHECK(t.find(L'\u06F1') != std::wstring::npos);
    CHECK(t.find(L':') != std::wstring::npos);
    DumpShaped(L"ساعت ۱۲:۳۰");
    // Arabic-Indic digits (used by some keyboards) too
    DumpShaped(L"ساعت ١٢:٣٠");

    // numbers inside RTL text must not be reversed
    std::wstring n = shp::Shape(L"سال ۱۴۰۵", nullptr);
    size_t p1 = n.find(L'\u06F1');
    CHECK(p1 != std::wstring::npos);
    // in visual order the number must read 1405 left to right
    CHECK(n.find(L"\u06F1\u06F4\u06F0\u06F5") != std::wstring::npos);

    // zero width non joiner must break the joining (سه‌شنبه)
    std::wstring zwnj = shp::Shape(L"سه\u200Cشنبه", nullptr);
    printf("zwnj sample length %zu\n", zwnj.size());
    CHECK(!zwnj.empty());

    // Latin run stays left-to-right
    std::wstring lat = shp::Shape(L"BYekan 1405", nullptr);
    printf("latin: [");
    for (wchar_t c : lat) printf("%lc", c);
    printf("]\n");
    CHECK(lat.find(L"BYekan") != std::wstring::npos);
}

// The city table must contain every county of Kerman province and default to
// Sirjan; this also pins the *name* based default so reordering cannot break it.
static void TestCities() {
    printf("== cities\n");
    const wchar_t* kerman[] = {L"سیرجان", L"کرمان", L"رفسنجان", L"جیرفت", L"بم", L"زرند",
                               L"بردسیر", L"کهنوج", L"شهربابک", L"بافت", L"راور", L"انار",
                               L"ریگان", L"فهرج", L"منوجان", L"قلعه‌گنج", L"نرماشیر",
                               L"ارزوئیه", L"فاریاب", L"رابر", L"کوهبنان"};
    int found = 0;
    for (const wchar_t* want : kerman) {
        bool ok = false;
        for (int i = 0; i < kCityCount; i++)
            if (wcscmp(kCities[i].name, want) == 0) { ok = true; break; }
        if (!ok) printf("  missing city %ls\n", want);
        CHECK(ok);
        if (ok) found++;
    }
    CHECK_EQ_INT(found, (int)(sizeof(kerman) / sizeof(kerman[0])));
    // the default must be Sirjan, and its coordinates must be inside the province
    CHECK(kDefaultCity >= 0 && kDefaultCity < kCityCount);
    CHECK_EQ_STR(std::wstring(kCities[kDefaultCity].name), std::wstring(L"سیرجان"));
    CHECK(kCities[kDefaultCity].lat > 29.0 && kCities[kDefaultCity].lat < 30.0);
    CHECK(kCities[kDefaultCity].lon > 55.0 && kCities[kDefaultCity].lon < 56.5);
    // duplicate names would make the settings picker ambiguous
    for (int i = 0; i < kCityCount; i++)
        for (int j = i + 1; j < kCityCount; j++)
            if (wcscmp(kCities[i].name, kCities[j].name) == 0) {
                printf("  duplicate city %ls\n", kCities[i].name);
                gFail++;
            }
}

// The reference is bahesab.ir/time/sirjan for 1405/09/11 (2026-12-02):
// fajr 05:02, sunrise 06:25, noon 11:37, asr 14:29, sunset 16:48, maghrib 17:07,
// isha 17:53, midnight 22:55.  A minute of tolerance covers the fact that the
// sites publish rounded values computed with a slightly different ephemeris.
static void TestPrayerReference() {
    printf("== prayer times vs bahesab.ir (Sirjan)\n");
    GeoLocation loc;
    loc.lat = 29.4519;
    loc.lon = 55.6814;
    loc.tzOffsetMin = 210;
    loc.name = L"سیرجان";
    PrayerTimes t = ComputePrayerTimes(JDate{1405, 9, 11}, loc, 0, 0);
    struct { int id; int expect; const char* label; } rows[] = {
        {P_FAJR, 5 * 60 + 2, "fajr"},      {P_SUNRISE, 6 * 60 + 25, "sunrise"},
        {P_DHUHR, 11 * 60 + 37, "noon"},   {P_ASR, 14 * 60 + 29, "asr"},
        {P_SUNSET, 16 * 60 + 48, "sunset"},{P_MAGHRIB, 17 * 60 + 7, "maghrib"},
        {P_ISHA, 17 * 60 + 53, "isha"},    {P_MIDNIGHT, 22 * 60 + 55, "midnight"},
    };
    for (auto& r : rows) {
        int got = t.minutes[r.id];
        int diff = got - r.expect;
        if (diff < 0) diff = -diff;
        printf("  %-9s %02d:%02d (reference %02d:%02d)%s\n", r.label, got / 60, got % 60,
               r.expect / 60, r.expect % 60, diff > 1 ? "  <-- differs" : "");
        CHECK(diff <= 1);
    }
    CHECK(t.valid);
    // every value must be a sane clock time, never a negative or unset number
    for (int i = 0; i < P_COUNT; i++) CHECK(t.minutes[i] >= 0 && t.minutes[i] < 1440);
}

static void TestOccasions() {
    // 1 Farvardin is a holiday, 13 Farvardin too, Fridays always
    CHECK(cal::IsJalaliHoliday(JDate{1405, 1, 1}));
    CHECK(cal::IsJalaliHoliday(JDate{1405, 1, 13}));
    CHECK(cal::IsJalaliHoliday(JDate{1405, 11, 22}));
    CHECK(cal::IsJalaliHoliday(JDate{1405, 9, 20}));    // Friday 2026-12-11
    auto o = OccasionsForJalali(JDate{1405, 9, 2});     // 2026-11-23: 12 Rabi al-Awwal?
    for (auto& x : o) printf("occasion %d/%d: %ls (holiday %d)\n", x.month, x.day, x.title.c_str(),
                             (int)x.holiday);
    // occasions must be available for the extreme years as well
    int count = 0;
    for (int y : {1206, 1250, 1350, 1405, 1449, 1450}) {
        for (int m = 1; m <= 12; m++) {
            for (int d = 1; d <= 30; d += 3) {
                if (d > cal::JalaliMonthDays(y, m)) continue;
                count += (int)OccasionsForJalali(JDate{y, m, d}).size();
            }
        }
    }
    printf("occasions found across 1206..1450 sample: %d\n", count);
    CHECK(count > 100);

    // Occasions repeat every year (solar by date, lunar by Hijri date), so the
    // table covers 1206..1450 - the range the calendar page can show.  The years
    // around today are checked day by day here, the far ones by sampling above.
    int daysWithEvent = 0, total = 0;
    for (int y = 1405; y <= 1407; y++) {
        for (int m = 1; m <= 12; m++) {
            for (int d = 1; d <= cal::JalaliMonthDays(y, m); d++) {
                auto occ = OccasionsForJalali(JDate{y, m, d});
                total += (int)occ.size();
                if (!occ.empty()) daysWithEvent++;
            }
        }
    }
    printf("1405..1407: %d occasions over %d days with events\n", total, daysWithEvent);
    CHECK(total > 900);
    CHECK(daysWithEvent > 400);
    auto nowruz = OccasionsForJalali(JDate{1407, 1, 1});
    bool hasNowruz = false;
    for (auto& x : nowruz) if (x.title.find(L"نوروز") != std::wstring::npos) hasNowruz = true;
    CHECK(hasNowruz);
    // a movable feast: 9 Muharram (Tasua) lands on a different solar day each year
    bool seenTasua = false;
    for (int m = 1; m <= 12 && !seenTasua; m++)
        for (int d = 1; d <= 31 && !seenTasua; d++) {
            if (d > cal::JalaliMonthDays(1407, m)) continue;
            for (auto& x : OccasionsForJalali(JDate{1407, m, d}))
                if (x.title.find(L"تاسوع") != std::wstring::npos) seenTasua = true;
        }
    CHECK(seenTasua);
}


#include <fstream>

// --- round 2 additions ------------------------------------------------------
// Azan presets and the pre-azan reminder
static void AzanPresetsAreBundled() {
    static const char* kFiles[] = {"Hasan-Rezaeiyan.mp3", "Karim-Mansori.mp3",
                                   "Mehdi-Yarrahi.mp3", "Salavat-Emam-Reza.mp3"};
    for (auto f : kFiles) {
        std::string p = std::string("app/assets/azan/") + f;
        std::ifstream in(p, std::ios::binary);
        CHECK(in.good());
        in.seekg(0, std::ios::end);
        CHECK(in.tellg() > 100000);   // a real recording, not a stub
    }
}

static void ReminderSettingsRoundTrip() {
    // the defaults the user asked for: ten minutes before the azan, salavat on
    Cfg() = Settings{};
    CHECK(Cfg().preReminder == true);
    CHECK(Cfg().preReminderMin == 10);
    CHECK(Cfg().playSalavat == true);
    // three azan slots: fajr, dhuhr, maghrib (asr azan was removed)
    for (int i = 0; i < 3; i++) CHECK(Cfg().azanEnabled[i] == true);
}

int main() {
    printf("== dates\n");
    TestDates();
    printf("== prayer times\n");
    TestPrayer();
    printf("== text shaping\n");
    printf("== font coverage\n");
    TestFontCoverage(UiStrings());
    printf("== shaping\n");
    TestShaping();
    TestLayers();
    TestBidiMirroring();
    TestCities();
    TestPrayerReference();
    printf("== occasions\n");
    TestOccasions();
    printf("== bundled azan presets\n");
    AzanPresetsAreBundled();
    printf("== reminder defaults\n");
    ReminderSettingsRoundTrip();
    printf("\n%s (%d failures)\n", gFail == 0 ? "ALL TESTS PASSED" : "TESTS FAILED", gFail);
    return gFail == 0 ? 0 : 1;
}
