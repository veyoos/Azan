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

BClass Classify(wchar_t c) {
    if (IsBidiControl(c)) return BC_NEUTRAL;
    if (IsArabic(c)) {
        if (c >= 0x0660 && c <= 0x0669) return BC_AN;    // Arabic-Indic digits
        if (c >= 0x06F0 && c <= 0x06F9) return BC_AN;    // Persian digits
        if (c == 0x066B || c == 0x066C) return BC_AN;    // separators
        return BC_AL;
    }
    if (c >= L'0' && c <= L'9') return BC_EN;
    if ((c >= L'A' && c <= L'Z') || (c >= L'a' && c <= L'z')) return BC_L;
    if (c == L' ' || c == L'\t' || c == 0xA0) return BC_WS;
    if (c < 128) return BC_ON;
    if (c >= 0x2000 && c <= 0x206F) return BC_ON;
    return BC_L;    // assume other scripts are LTR
}

bool IsNeutral(BClass c) { return c == BC_WS || c == BC_ON || c == BC_NEUTRAL; }

// Reorder an already shaped logical string into visual order.
std::wstring VisualOrder(const std::wstring& s, BClass base,
                         const std::function<float(const std::wstring&)>& measure) {
    size_t n = s.size();
    std::vector<BClass> cls(n);
    for (size_t i = 0; i < n; i++) cls[i] = Classify(s[i]);

    size_t i = 0;
    while (i < n) {
        if (cls[i] == BC_EN) {
            size_t j = i;
            while (j < n && cls[j] == BC_EN) j++;
            if (base == BC_R || base == BC_AL) {
                bool prevOk = (i > 0 && (cls[i - 1] == BC_AL || cls[i - 1] == BC_R));
                bool nextOk = (j < n && (cls[j] == BC_AL || cls[j] == BC_R));
                if (prevOk || nextOk)
                    for (size_t k = i; k < j; k++) cls[k] = BC_AN;
            }
            i = j;
        } else i++;
    }

    // a separator between two digits belongs to the number (W4/W6 in UAX#9), so
    // "12:34" or "1405/09/10" stays one run and is never re-ordered internally
    for (size_t k = 1; k + 1 < n; k++) {
        if (cls[k] != BC_ON && cls[k] != BC_WS) continue;
        wchar_t c = s[k];
        if (c != L':' && c != L'/' && c != L'.' && c != L'\u066B' && c != L'\u066C' &&
            c != L'\u2010' && c != L'-')
            continue;
        bool leftDigit = (cls[k - 1] == BC_AN || cls[k - 1] == BC_EN);
        bool rightDigit = (cls[k + 1] == BC_AN || cls[k + 1] == BC_EN);
        if (leftDigit && rightDigit) cls[k] = cls[k - 1];
    }

    // neutrals take the direction of the surrounding strong text (RTL paragraph)
    for (size_t k = 0; k < n; k++) {
        if (!IsNeutral(cls[k])) continue;
        size_t a = k;
        while (a > 0 && IsNeutral(cls[a - 1])) a--;
        size_t b = k;
        while (b < n && IsNeutral(cls[b])) b++;
        BClass before = (a == 0) ? base : (cls[a - 1] == BC_L ? BC_L : BC_R);
        BClass after = (b == n) ? base : (cls[b] == BC_L ? BC_L : BC_R);
        BClass res = (before == after) ? before : base;
        for (size_t x = a; x < b; x++) cls[x] = res;
        k = b;
    }

    // level: odd = right-to-left
    std::vector<int> level(n, (base == BC_L) ? 0 : 1);
    for (size_t k = 0; k < n; k++) {
        if (cls[k] == BC_L) level[k] = 0;
        else if (cls[k] == BC_EN || cls[k] == BC_AN) level[k] = 2;
        else level[k] = (base == BC_L) ? 0 : 1;
    }

    // rule L2: reverse the lowest odd level ranges
    int maxLevel = 0;
    for (int l : level) maxLevel = std::max(maxLevel, l);
    int minOdd = 99;
    for (int l : level) if (l % 2 == 1) minOdd = std::min(minOdd, l);
    if (minOdd == 99) minOdd = maxLevel + 1;
    std::wstring out = s;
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

    // Keep Latin runs readable: after L2 they read left-to-right already when
    // the run length is 1 (the common case for numbers/symbols).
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
