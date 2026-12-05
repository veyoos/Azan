#include "textshaper.h"
#include "gen_arabic_forms.h"

namespace shp {

namespace {

struct FormMap {
    std::map<wchar_t, const ArabicFormRow*> rows;
    std::map<wchar_t, const LamAlefRow*> lamAlef;
    FormMap() {
        for (int i = 0; i < kArabicFormsCount; i++) rows[kArabicForms[i].base] = &kArabicForms[i];
        for (int i = 0; i < kLamAlefCount; i++) lamAlef[kLamAlef[i].alef] = &kLamAlef[i];
    }
};

const FormMap& Forms() {
    static FormMap fm;
    return fm;
}

// Harakat / tatweel / invisible marks that never join and are skipped when
// deciding the joining context.
bool IsMark(wchar_t c) {
    return (c >= 0x064B && c <= 0x065F) || c == 0x0670 || (c >= 0x06D6 && c <= 0x06ED) ||
           c == 0x0640 || c == 0x064B || (c >= 0x0610 && c <= 0x061A) || c == 0x0651;
}

int JoinType(wchar_t c) {          // 0 = non joining, 1 = right joining, 2 = dual
    auto& rows = Forms().rows;
    auto it = rows.find(c);
    if (it != rows.end()) return it->second->join;
    if (c >= 0x0600 && c <= 0x06FF) return 0;
    return -1;                     // not an Arabic letter
}

bool IsArabic(wchar_t c) {
    return (c >= 0x0600 && c <= 0x06FF) || (c >= 0xFB50 && c <= 0xFDFF) || (c >= 0xFE70 && c <= 0xFEFF);
}

wchar_t PickForm(const ArabicFormRow& r, bool joinPrev, bool joinNext) {
    if (r.join == 0) return r.iso;
    if (r.join == 1) return joinPrev ? r.fin : r.iso;
    if (joinPrev && joinNext) return r.med;
    if (joinPrev) return r.fin;
    if (joinNext) return r.ini;
    return r.iso;
}

// -------------------------------------------------------------------------
//  Bidi (EN UAX#9, simplified but correct for the RTL paragraph case we use)
// -------------------------------------------------------------------------
enum BClass { BC_L, BC_R, BC_AL, BC_EN, BC_AN, BC_WS, BC_ON, BC_NEUTRAL };

// Formatting controls we add ourselves around the visual string.
bool IsBidiControl(wchar_t c) { return c == 0x202A || c == 0x202B || c == 0x202C; }

// UAX#9 character classes, limited to what the interface needs.
//
// The exact classification matters for digits: European numbers (Latin digits)
// take the *context* direction when they sit between two RTL letters (rule W2
// turns them into AN), while Arabic/Persian digits are AN from the start and are
// never reordered.  Getting this wrong - as the first version did - flipped the
// digits of a version number or a file name.
BClass Classify(wchar_t c) {
    if (IsBidiControl(c)) return BC_NEUTRAL;
    if (c >= 0x0660 && c <= 0x0669) return BC_AN;        // Arabic-Indic digits
    if (c >= 0x06F0 && c <= 0x06F9) return BC_AN;        // Persian digits
    if (c == 0x066B || c == 0x066C) return BC_AN;        // Arabic separators
    if (IsArabic(c)) {
        // Arabic punctuation and symbols are not letters: they behave like
        // neutrals (comma, semicolon, question mark, percent, …)
        if (c >= 0x060C && c <= 0x061F) return BC_ON;
        if (c >= 0x066A && c <= 0x066D) return BC_ON;
        if (c >= 0x06D4 && c <= 0x06D5) return BC_ON;     // full stop, abbreviation sign
        if (c == 0x06DD || c == 0x06DE || c == 0x06E9) return BC_ON;
        if (c >= 0x06F0 && c <= 0x06F9) return BC_AN;
        if (c >= 0x0610 && c <= 0x061A) return BC_NEUTRAL;   // marks
        if (c >= 0x064B && c <= 0x065F) return BC_NEUTRAL;   // harakat
        if (c == 0x0670 || c == 0x0640) return BC_NEUTRAL;
        if (c >= 0x06D6 && c <= 0x06ED) return BC_NEUTRAL;
        return BC_AL;
    }
    if (c >= L'0' && c <= L'9') return BC_EN;
    if ((c >= L'A' && c <= L'Z') || (c >= L'a' && c <= L'z')) return BC_L;
    if (c >= 0x00C0 && c <= 0x02AF) return BC_L;        // accented Latin
    if (c == L' ' || c == L'\t' || c == 0xA0) return BC_WS;
    if (c < 128) return BC_ON;
    if (c >= 0x2000 && c <= 0x206F) return BC_ON;
    return BC_L;    // other scripts are LTR
}

bool IsNeutral(BClass c) { return c == BC_WS || c == BC_ON || c == BC_NEUTRAL; }

// ---------------------------------------------------------------------------
//  Bidi mirroring (UAX#9 rule L4, "Bidi_Mirroring_Glyph")
//
//  Parentheses, brackets and braces are drawn as their mirror image when they
//  sit in a right-to-left run: a logical "(" opens on the *right* of the
//  enclosed text and is therefore painted with the ")" shape.  Without this the
//  run came out with the two parens swapped - "(ع)" was painted as ")ع(" and
//  looked like a broken/acute shape, which is exactly what the day card showed.
// ---------------------------------------------------------------------------
wchar_t MirrorChar(wchar_t c) {
    switch (c) {
        case L'(': return L')';
        case L')': return L'(';
        case L'[': return L']';
        case L']': return L'[';
        case L'{': return L'}';
        case L'}': return L'{';
        case L'<': return L'>';
        case L'>': return L'<';
        // NOTE: the Persian guillemets « » are deliberately left alone - the
        // labels of this app are written with them and they already read the way
        // the user expects, so only the round/square brackets are mirrored.
        case L'\u2329': return L'\u232A';
        case L'\u232A': return L'\u2329';
        case L'\uFF08': return L'\uFF09';   // full width ( )
        case L'\uFF09': return L'\uFF08';
        case L'\uFF3B': return L'\uFF3D';
        case L'\uFF3D': return L'\uFF3B';
        case L'\uFF5B': return L'\uFF5D';
        case L'\uFF5D': return L'\uFF5B';
        default: return c;
    }
}

// Reorder an already shaped logical string into visual order.
//
// This is the part of UAX#9 that matters for an interface whose paragraphs are
// all right-to-left but whose labels are full of Latin words, versions, times
// and file names:
//
//   W2  a Latin digit between two RTL letters behaves like an RTL number
//   W4  a single separator *between* two digits belongs to the number
//   W6  so do thousands separators
//   W7  a Latin number next to RTL text becomes RTL ("EN -> R")
//   N1  a run of neutrals takes the direction of its surroundings
//   I1  levels: RTL 1, LTR 2, numbers 2 inside RTL
//   L2  reverse every run at or above each level, highest first
//   L4  mirror the brackets that ended up in an RTL run
//
// Everything is computed on the *logical* index space and only then applied to
// the output string; mixing the two (as the first version did) silently breaks
// every string with more than one nested run, e.g. "v1.0.7" inside Persian.
std::wstring VisualOrder(const std::wstring& s, BClass base,
                         const std::function<float(const std::wstring&)>& measure) {
    const size_t n = s.size();
    std::vector<BClass> cls(n);
    for (size_t i = 0; i < n; i++) cls[i] = Classify(s[i]);

    bool rtlBase = (base != BC_L);

    // W2: Latin digit runs between RTL letters become Arabic numbers
    for (size_t i = 0; i < n;) {
        if (cls[i] != BC_EN) { i++; continue; }
        size_t j = i;
        while (j < n && cls[j] == BC_EN) j++;
        if (rtlBase) {
            bool prevStrong = (i > 0 && (cls[i - 1] == BC_AL || cls[i - 1] == BC_R));
            bool nextStrong = (j < n && (cls[j] == BC_AL || cls[j] == BC_R));
            if (prevStrong || nextStrong)
                for (size_t k = i; k < j; k++) cls[k] = BC_AN;
        }
        i = j;
    }

    // W4/W6: "." or "," between two digits (and common time separators) are part
    // of the number, so "1405/09/10", "1.0.7" and "12:34" stay one run, read
    // left to right and never re-ordered.
    auto isDigit = [&](size_t k) {
        return k < n && (cls[k] == BC_EN || cls[k] == BC_AN);
    };
    for (size_t k = 1; k + 1 < n; k++) {
        if (cls[k] != BC_ON) continue;
        wchar_t c = s[k];
        bool joiner = (c == L'.' || c == L',' || c == L':' || c == L'/' || c == L'-' ||
                       c == L'\u066B' || c == L'\u066C' || c == L'\u2212' || c == L'_');
        if (!joiner || !isDigit(k - 1) || !isDigit(k + 1)) continue;
        cls[k] = (cls[k - 1] == BC_AN || cls[k + 1] == BC_AN) ? BC_AN : BC_EN;
    }

    // W7: a Latin number between RTL text and the end of the run is an RTL number
    if (rtlBase) {
        for (size_t i = 0; i < n; i++) {
            if (cls[i] != BC_EN) continue;
            size_t j = i;
            while (j < n && cls[j] == BC_EN) j++;
            bool prevR = (i > 0 && (cls[i - 1] == BC_AL || cls[i - 1] == BC_R));
            if (prevR) for (size_t k = i; k < j; k++) cls[k] = BC_AN;
            i = j;
        }
    }

    // N1: a run of neutrals takes the direction of the strong text around it, or
    // the paragraph direction when the two sides disagree / are missing.
    for (size_t k = 0; k < n;) {
        if (!IsNeutral(cls[k])) { k++; continue; }
        size_t a = k;
        while (k < n && IsNeutral(cls[k])) k++;
        BClass before = (a == 0) ? base : (cls[a - 1] == BC_L ? BC_L : BC_R);
        BClass after = (k == n) ? base : (cls[k] == BC_L ? BC_L : BC_R);
        BClass res = (before == after) ? before : base;
        for (size_t x = a; x < k; x++) cls[x] = res;
    }

    // levels: odd = right-to-left
    std::vector<int> level(n, rtlBase ? 1 : 0);
    for (size_t k = 0; k < n; k++) {
        if (cls[k] == BC_L) level[k] = rtlBase ? 2 : 0;
        else if (cls[k] == BC_EN || cls[k] == BC_AN) level[k] = rtlBase ? 2 : 1;
        else level[k] = rtlBase ? 1 : 0;
    }

    // L2
    int maxLevel = 0;
    for (int l : level) maxLevel = std::max(maxLevel, l);
    int minOdd = 99;
    for (int l : level) if (l % 2 == 1) minOdd = std::min(minOdd, l);
    std::wstring out = s;
    if (minOdd != 99) {
        for (int lv = maxLevel; lv >= minOdd; lv--) {
            size_t k = 0;
            while (k < n) {
                if (level[k] < lv) { k++; continue; }
                size_t j = k;
                while (j < n && level[j] >= lv) j++;
                std::reverse(out.begin() + k, out.begin() + j);
                k = j;
            }
        }
    }

    // L4: mirror the brackets in the RTL runs
    for (size_t k = 0; k < n; k++) {
        if (level[k] % 2 == 0) continue;
        wchar_t m = MirrorChar(out[k]);
        if (m != out[k]) out[k] = m;
    }
    (void)measure;
    return out;
}

} // namespace

bool IsRtl(wchar_t c) {
    if (IsArabic(c)) return true;
    return false;
}

std::wstring ToPersianDigits(const std::wstring& s) { return util::FaDigits(s); }

std::wstring ShapeVisualOnly(const std::wstring& text,
                             std::function<float(const std::wstring&)> measure);

std::wstring Shape(const std::wstring& text, std::function<float(const std::wstring&)> measure) {
    // 1) character shaping ---------------------------------------------------
    std::wstring shaped;
    shaped.reserve(text.size() * 2);
    size_t i = 0;
    const FormMap& fm = Forms();
    while (i < text.size()) {
        wchar_t c = text[i];
        auto it = fm.rows.find(c);
        if (it == fm.rows.end()) {
            if (IsArabic(c)) {
                // Arabic punctuation / digits / already shaped forms: keep as is
                shaped += c;
            } else {
                shaped += c;
            }
            i++;
            continue;
        }
        // lam + alef ligature
        if (c == 0x0644) {
            size_t j = i + 1;
            while (j < text.size() && IsMark(text[j])) j++;
            if (j < text.size()) {
                auto la = fm.lamAlef.find(text[j]);
                if (la != fm.lamAlef.end()) {
                    // previous letter?
                    bool prevJoins = false;
                    for (size_t k = i; k-- > 0;) {
                        if (IsMark(text[k])) continue;
                        int jt = JoinType(text[k]);
                        prevJoins = (jt == 2);
                        break;
                    }
                    wchar_t lig = prevJoins ? la->second->fin : la->second->iso;
                    if (lig == 0) lig = 0xFEFB;
                    shaped += lig;
                    i = j + 1;
                    continue;
                }
            }
        }
        // find previous joining context
        bool joinPrev = false;
        for (size_t k = i; k-- > 0;) {
            if (IsMark(text[k])) continue;
            joinPrev = (JoinType(text[k]) == 2);
            break;
        }
        // find next joining context
        bool joinNext = false;
        {
            size_t k = i + 1;
            while (k < text.size() && IsMark(text[k])) k++;
            if (k < text.size()) {
                int jt = JoinType(text[k]);
                joinNext = (jt == 1 || jt == 2);
            }
        }
        shaped += PickForm(*it->second, joinPrev, joinNext);
        i++;
    }

    // 2) visual ordering -----------------------------------------------------
    BClass base = BC_R;                    // Persian paragraph
    for (wchar_t c : shaped) {
        BClass b = Classify(c);
        if (b == BC_L) { base = BC_R; break; }
        if (b == BC_AL) { base = BC_R; break; }
    }
    // NOTE: the result is in *visual* order and must be drawn left to right
    // with no further bidi processing.  theme.cpp clears
    // StringFormatFlagsDirectionRightToLeft for exactly that reason.  Do not wrap
    // this in an LTR embedding (U+202A/U+202C): BYekan-Azan has no glyphs for
    // those controls, so they would be drawn as empty boxes.
    return VisualOrder(shaped, base, measure);
}

// Same shaping and ordering, without the LTR embedding.  Used by the tests and
// by anything that draws into a context which already handles direction.
std::wstring ShapeVisualOnly(const std::wstring& text,
                             std::function<float(const std::wstring&)> measure) {
    return Shape(text, measure);
}

std::wstring ShapeFor(Gdiplus::Graphics& g, const std::wstring& text, const Gdiplus::Font& font) {
    auto measure = [&](const std::wstring& s) -> float {
        Gdiplus::RectF box(0, 0, 4000, 4000);
        Gdiplus::RectF out;
        g.MeasureString(s.c_str(), (INT)s.size(), &font, box, &out);
        return out.Width;
    };
    return Shape(text, measure);
}

} // namespace shp
