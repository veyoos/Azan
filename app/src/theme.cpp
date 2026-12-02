#include "theme.h"
#include "resources.h"

namespace {

Theme gLight;
Theme gDark;
int gMode = 0;

void InitThemes() {
    gLight.bg = gd::Color(255, 233, 237, 243);
    gLight.bgAlt = gd::Color(255, 226, 231, 238);
    gLight.surface = gd::Color(255, 235, 239, 245);
    gLight.light = gd::Color(255, 255, 255, 255);
    gLight.dark = gd::Color(255, 175, 186, 201);
    gLight.text = gd::Color(255, 44, 54, 68);
    gLight.textSoft = gd::Color(255, 106, 117, 133);
    gLight.accent = gd::Color(255, 30, 150, 132);
    gLight.accentDark = gd::Color(255, 20, 112, 100);
    gLight.accentSoft = gd::Color(255, 96, 196, 178);
    gLight.danger = gd::Color(255, 208, 74, 74);
    gLight.holiday = gd::Color(255, 198, 58, 62);
    gLight.today = gd::Color(255, 30, 150, 132);
    gLight.darkMode = false;

    gDark.bg = gd::Color(255, 44, 50, 62);
    gDark.bgAlt = gd::Color(255, 39, 45, 56);
    gDark.surface = gd::Color(255, 47, 54, 66);
    gDark.light = gd::Color(255, 72, 82, 98);
    gDark.dark = gd::Color(255, 26, 30, 38);
    gDark.text = gd::Color(255, 233, 238, 245);
    gDark.textSoft = gd::Color(255, 158, 170, 188);
    gDark.accent = gd::Color(255, 46, 196, 172);
    gDark.accentDark = gd::Color(255, 32, 150, 132);
    gDark.accentSoft = gd::Color(255, 40, 120, 108);
    gDark.danger = gd::Color(255, 232, 108, 108);
    gDark.holiday = gd::Color(255, 240, 120, 120);
    gDark.today = gd::Color(255, 46, 196, 172);
    gDark.darkMode = true;
}

} // namespace

const Theme& Th() {
    static bool init = false;
    if (!init) { InitThemes(); init = true; }
    return gMode == 1 ? gDark : gLight;
}

void SetTheme(int mode) {
    // 0 = light, 1 = dark, 2 = follow the Windows app theme
    if (mode == 2) {
        unsigned long light = 1, size = sizeof(light);
        HKEY key = nullptr;
        if (RegOpenKeyExW(HKEY_CURRENT_USER,
                          L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                          0, KEY_QUERY_VALUE, &key) == ERROR_SUCCESS) {
            if (RegQueryValueExW(key, L"AppsUseLightTheme", nullptr, nullptr, (BYTE*)&light,
                                 &size) != ERROR_SUCCESS)
                light = 1;
            RegCloseKey(key);
        }
        gMode = light ? 0 : 1;
    } else {
        gMode = (mode == 1) ? 1 : 0;
    }
    ui::ClearCache();
}

namespace ui {

namespace {

std::map<int, gd::Font*> gFonts;
std::map<int, gd::Font*> gPixelFonts;
std::map<uint32_t, gd::SolidBrush*> gBrushes;
std::map<uint64_t, gd::Pen*> gPens;
gd::StringFormat* gCenter = nullptr;
gd::StringFormat* gRight = nullptr;
gd::StringFormat* gLeft = nullptr;
gd::StringFormat* gCenterTop = nullptr;

uint32_t Key(const gd::Color& c) { return c.GetValue(); }

} // namespace

void ClearCache() {
    for (auto& p : gFonts) delete p.second;
    gFonts.clear();
    for (auto& p : gPixelFonts) delete p.second;
    gPixelFonts.clear();
    for (auto& p : gBrushes) delete p.second;
    gBrushes.clear();
    for (auto& p : gPens) delete p.second;
    gPens.clear();
}

// Every size in the UI is a design pixel; this factor enlarges the whole app's
// typography without touching the layout constants.
constexpr float kTextScale = 1.16f;

// Explicit LTR base direction for every string format.
//
// The shaper already returns *visual* (left-to-right) glyph order, so GDI+ must
// not apply a reading order of its own.  Building the formats without the
// DirectionRightToLeft flag could still inherit the user's locale on some
// systems, which re-reverses the text ("ه‌چن‌ها" style garbling) and turns the
// ordinary spaces into tab stops.  Setting the flag set explicitly and clearing
// the RTL bit makes the behaviour identical on every Windows locale.
DWORD LtrFlags(DWORD extra = 0) {
    // 0x2 is StringFormatFlagsDirectionVertical; the preview shim only declares
    // the RTL bit, so the constant is spelled out here.
    const DWORD kVertical = 0x2;
    return (DWORD)((extra | gd::StringFormatFlagsNoWrap | gd::StringFormatFlagsNoClip) &
                   ~(DWORD)gd::StringFormatFlagsDirectionRightToLeft & ~kVertical);
}


// ---------------------------------------------------------------------------
//  Glyph ink metrics.
//
//  A glyph's painted ink is usually a little wider than its advance (the final
//  letter of a word carries its whole tail).  The layout needs to know that, so
//  that the first and last glyph of a string can be kept inside the caller's box
//  instead of being cut at the edge of the card.
//
//  The advance path above (MeasureString of "م"+c, minus "م") stays exactly as it
//  was: it is the metric the working text painter uses.
// ---------------------------------------------------------------------------
#ifndef AZAN_PREVIEW
const unsigned char* FaceData(DWORD* size) {
    HRSRC res = FindResourceW(nullptr, MAKEINTRESOURCEW(IDA_FONT), RT_RCDATA);
    if (!res) return nullptr;
    HGLOBAL mem = LoadResource(nullptr, res);
    if (!mem) return nullptr;
    const unsigned char* p = (const unsigned char*)LockResource(mem);
    if (size) *size = SizeofResource(nullptr, res);
    return p;
}

inline unsigned be16(const unsigned char* p) { return (unsigned)p[0] << 8 | p[1]; }
inline short be16s(const unsigned char* p) { return (short)((unsigned)p[0] << 8 | p[1]); }
inline unsigned be32(const unsigned char* p) {
    return (unsigned)p[0] << 24 | (unsigned)p[1] << 16 | (unsigned)p[2] << 8 | p[3];
}

// ink width / advance in em units (2048 per em) for one code point
bool GlyphInk(unsigned ch, float* inkEm, float* advEm) {
    static bool loaded = false;
    static int unitsPerEm = 2048;
    static std::map<unsigned, int> advMap;                      // glyph id -> advance
    static std::map<unsigned, unsigned short> cmap4;            // code point -> glyph id
    static std::map<unsigned, std::pair<int, int> > inkMap;     // glyph id -> xMin,xMax
    static std::vector<std::pair<long, long> > loca;
    static const unsigned char* glyf = nullptr;
    static long glyfLen = 0;
    static bool longLoca = false;

    if (!loaded) {
        loaded = true;
        DWORD size = 0;
        const unsigned char* d = FaceData(&size);
        if (!d || size < 12) return false;
        int numTables = (int)be16(d + 4);
        const unsigned char* head = nullptr;
        const unsigned char* hhea = nullptr;
        const unsigned char* maxp = nullptr;
        const unsigned char* hmtx = nullptr;
        const unsigned char* cmap = nullptr;
        const unsigned char* locaT = nullptr;
        for (int i = 0; i < numTables; i++) {
            const unsigned char* rec = d + 12 + i * 16;
            const unsigned char* tag = rec;
            unsigned off = be32(rec + 8);
            if (off >= size) continue;
            if (tag[0]=='h'&&tag[1]=='e'&&tag[2]=='a'&&tag[3]=='d') head = d + off;
            else if (tag[0]=='h'&&tag[1]=='h'&&tag[2]=='e'&&tag[3]=='a') hhea = d + off;
            else if (tag[0]=='m'&&tag[1]=='a'&&tag[2]=='x'&&tag[3]=='p') maxp = d + off;
            else if (tag[0]=='h'&&tag[1]=='m'&&tag[2]=='t'&&tag[3]=='x') hmtx = d + off;
            else if (tag[0]=='c'&&tag[1]=='m'&&tag[2]=='a'&&tag[3]=='p') cmap = d + off;
            else if (tag[0]=='l'&&tag[1]=='o'&&tag[2]=='c'&&tag[3]=='a') locaT = d + off;
            else if (tag[0]=='g'&&tag[1]=='l'&&tag[2]=='y'&&tag[3]=='f') {
                glyf = d + off;
                glyfLen = (long)be32(rec + 12);
            }
        }
        if (!head || !hhea || !hmtx || !cmap || !locaT || !glyf || !maxp) return false;
        unitsPerEm = (int)be16(head + 18);
        longLoca = be16s(head + 50) == 1;

        // format 4 subtable (BMP), enough for Persian, digits and punctuation
        int nsub = (int)be16(cmap + 2);
        const unsigned char* sub4 = nullptr;
        for (int i = 0; i < nsub; i++) {
            const unsigned char* rec = cmap + 4 + i * 8;
            if (be16(rec) == 3 && be16(rec + 2) == 1) { sub4 = cmap + be32(rec + 4); break; }
        }
        if (!sub4) for (int i = 0; i < nsub; i++) {
            const unsigned char* rec = cmap + 4 + i * 8;
            if (be16(rec + 4) == 4) { sub4 = cmap + be32(rec + 4); break; }   // 4 -> offset+4? keep simple
        }
        if (sub4) {
            int segX2 = (int)be16(sub4 + 6);
            const unsigned char* endC = sub4 + 14;
            const unsigned char* startC = endC + segX2 + 2;
            const unsigned char* delta = startC + segX2;
            const unsigned char* rangeOff = delta + segX2;
            for (int i = 0; i < segX2 / 2; i++) {
                unsigned end = be16(endC + i * 2), begin = be16(startC + i * 2);
                short del = be16s(delta + i * 2);
                unsigned ro = be16(rangeOff + i * 2);
                for (unsigned c = begin; c <= end && c != 0xFFFF; c++) {
                    unsigned g = 0;
                    if (ro == 0) g = (unsigned)((c + del) & 0xFFFF);
                    else {
                        const unsigned char* gp = rangeOff + i * 2 + ro + (c - begin) * 2;
                        unsigned v = be16(gp);
                        if (v) g = (v + del) & 0xFFFF;
                    }
                    if (g) cmap4[c] = (unsigned short)g;
                }
            }
        }

        int numH = (int)be16(hhea + 34);
        int numG = (int)be16(maxp + 4);
        for (int g = 0; g < numG; g++) {
            int a = be16(hmtx + (g < numH ? g : numH - 1) * 4);
            advMap[(unsigned)g] = a;
            long start = longLoca ? (long)be32(locaT + g * 4) : (long)be16(locaT + g * 2) * 2;
            long end = longLoca ? (long)be32(locaT + g * 4 + 4) : (long)be16(locaT + g * 2 + 2) * 2;
            if (end > start && end - start >= 10 && glyf && start + 10 <= glyfLen) {
                const unsigned char* gl = glyf + start;
                inkMap[(unsigned)g] = std::make_pair((int)be16s(gl + 2), (int)be16s(gl + 6));
            } else {
                inkMap[(unsigned)g] = std::make_pair(0, 0);
            }
        }
    }
    auto it = cmap4.find(ch);
    if (it == cmap4.end()) return false;
    int g = it->second;
    auto ai = advMap.find((unsigned)g);
    if (ai == advMap.end()) return false;
    std::pair<int, int> ink = inkMap[(unsigned)g];
    if (ink.second <= ink.first) {          // no outline (space): ink == advance
        *inkEm = (float)ai->second;
    } else {
        *inkEm = (float)(ink.second - ink.first);
    }
    *advEm = (float)ai->second;
    return true;
}
#else
bool GlyphInk(unsigned, float*, float*) { return false; }
#endif

// How much wider than its advance the painted ink of `s` is, in pixels.
float InkOverhang(const std::wstring& shaped, float px) {
    if (shaped.empty()) return 0.0f;
    float scale = px * kTextScale / 2048.0f;
    float extra = 0.0f;
    // the first and the last non-space glyph carry the visible overhang
    for (int pass = 0; pass < 2; pass++) {
        wchar_t c = pass == 0 ? shaped.front() : shaped.back();
        if (c == L' ') continue;
        float ink = 0, adv = 0;
        if (!GlyphInk((unsigned)c, &ink, &adv)) continue;
        float over = (ink - adv) * scale;
        if (over > 0) extra += over;
    }
    return extra;
}

float InkOverhangPublic(const std::wstring& shaped, float px) { return InkOverhang(shaped, px); }

gd::Font* GetFont(float px) {
    px *= kTextScale;
    int key = (int)(px * 4.0f);
    auto it = gFonts.find(key);
    if (it != gFonts.end()) return it->second;
    // GDI+ font sizes are in points at 72 dpi by default -> convert px to pt
    float pt = px * 72.0f / 96.0f;
    gd::Font* f = new gd::Font(L"BYekan Azan", pt, gd::FontStyleRegular, gd::UnitPoint);
    gFonts[key] = f;
    return f;
}

gd::Font* GetFontPx(float px) { return GetFont(px); }

// Same face and size as GetFont(), but in *pixel* units.  GetMetrics() and
// GetSize() then report pixels, which is what the glyph placement below needs.
gd::Font* GetPixelFont(float px) {
    px *= kTextScale;
    int key = (int)(px * 4.0f);
    auto it = gPixelFonts.find(key);
    if (it != gPixelFonts.end()) return it->second;
    gd::Font* f = new gd::Font(L"BYekan Azan", px, gd::FontStyleRegular, gd::UnitPixel);
    gPixelFonts[key] = f;
    return f;
}

gd::SolidBrush* Brush(const gd::Color& c) {
    uint32_t k = Key(c);
    auto it = gBrushes.find(k);
    if (it != gBrushes.end()) return it->second;
    gd::SolidBrush* b = new gd::SolidBrush(c);
    gBrushes[k] = b;
    return b;
}

gd::Pen* Pen(const gd::Color& c, float width) {
    uint32_t kc = Key(c);
    uint64_t k = ((uint64_t)kc << 8) | (uint64_t)(int)(width * 4) & 0xFF;
    auto it = gPens.find(k);
    if (it != gPens.end()) return it->second;
    gd::Pen* p = new gd::Pen(c, width);
    p->SetLineJoin(gd::LineJoinRound);
    gPens[k] = p;
    return p;
}

gd::StringFormat* CenterFormat() {
    if (!gCenter) {
        gCenter = new gd::StringFormat();
        gCenter->SetAlignment(gd::StringAlignmentCenter);
        gCenter->SetLineAlignment(gd::StringAlignmentCenter);
        gCenter->SetFormatFlags(LtrFlags());
        gCenter->SetTrimming(gd::StringTrimmingEllipsisCharacter);
    }
    return gCenter;
}

gd::StringFormat* RightFormat() {
    if (!gRight) {
        gRight = new gd::StringFormat();
        gRight->SetAlignment(gd::StringAlignmentFar);
        gRight->SetLineAlignment(gd::StringAlignmentCenter);
        gRight->SetFormatFlags(LtrFlags());
        gRight->SetTrimming(gd::StringTrimmingEllipsisCharacter);
    }
    return gRight;
}

gd::StringFormat* LeftFormat() {
    if (!gLeft) {
        gLeft = new gd::StringFormat();
        gLeft->SetAlignment(gd::StringAlignmentNear);
        gLeft->SetLineAlignment(gd::StringAlignmentCenter);
        gLeft->SetFormatFlags(LtrFlags());
        gLeft->SetTrimming(gd::StringTrimmingEllipsisCharacter);
    }
    return gLeft;
}

gd::StringFormat* CenterTopFormat() {
    if (!gCenterTop) {
        gCenterTop = new gd::StringFormat();
        gCenterTop->SetAlignment(gd::StringAlignmentCenter);
        gCenterTop->SetLineAlignment(gd::StringAlignmentNear);
        gCenterTop->SetFormatFlags(LtrFlags());
    }
    return gCenterTop;
}

gd::Color Blend(const gd::Color& a, const gd::Color& b, float t) {
    t = std::max(0.0f, std::min(1.0f, t));
    return gd::Color(255, (BYTE)(a.GetR() + (b.GetR() - a.GetR()) * t),
                     (BYTE)(a.GetG() + (b.GetG() - a.GetG()) * t),
                     (BYTE)(a.GetB() + (b.GetB() - a.GetB()) * t));
}

gd::Color WithAlpha(const gd::Color& c, int alpha) {
    return gd::Color((BYTE)alpha, c.GetR(), c.GetG(), c.GetB());
}

void RoundRect(gd::GraphicsPath& p, const gd::RectF& r, float radius) {
    p.Reset();
    float d = radius * 2;
    if (radius <= 0.5f) { p.AddRectangle(r); return; }
    if (d > r.Width) d = r.Width;
    if (d > r.Height) d = r.Height;
    p.AddArc(r.X, r.Y, d, d, 180, 90);
    p.AddArc(r.X + r.Width - d, r.Y, d, d, 270, 90);
    p.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0, 90);
    p.AddArc(r.X, r.Y + r.Height - d, d, d, 90, 90);
    p.CloseFigure();
}

void SuperEllipse(gd::GraphicsPath& p, const gd::RectF& r, float n) {
    p.Reset();
    const int steps = 96;
    float cx = r.X + r.Width / 2, cy = r.Y + r.Height / 2;
    float a = r.Width / 2, b = r.Height / 2;
    std::vector<gd::PointF> pts;
    pts.reserve(steps);
    for (int i = 0; i < steps; i++) {
        float t = (float)i / steps * 6.2831853f;
        float ct = cosf(t), st = sinf(t);
        float x = cx + a * (float)pow(fabs(ct), 2.0f / n) * (ct < 0 ? -1.f : 1.f);
        float y = cy + b * (float)pow(fabs(st), 2.0f / n) * (st < 0 ? -1.f : 1.f);
        pts.push_back(gd::PointF(x, y));
    }
    p.AddPolygon(pts.data(), (INT)pts.size());
}

void ShadowSoft(gd::Graphics& g, const gd::GraphicsPath& path, int radius, int dy,
                float lightAlpha, float darkAlpha) {
    const Theme& t = Th();
    gd::RectF b;
    path.GetBounds(&b);
    float r = std::min(b.Width, b.Height) / 2;
    // dark shadow, bottom-right
    for (int i = radius; i >= 2; i -= 4) {
        float a = darkAlpha * 0.20f;
        gd::RectF rr(b.X + i * 0.55f, b.Y + dy + i * 0.55f, b.Width, b.Height);
        gd::GraphicsPath p;
        RoundRect(p, rr, r);
        gd::SolidBrush br(WithAlpha(t.dark, (int)(255 * a)));
        g.FillPath(&br, &p);
    }
    // light rim, top-left
    for (int i = radius; i >= 2; i -= 4) {
        float a = lightAlpha * 0.24f;
        gd::RectF rr(b.X - i * 0.55f, b.Y - dy * 0.6f - i * 0.55f, b.Width, b.Height);
        gd::GraphicsPath p;
        RoundRect(p, rr, r);
        gd::SolidBrush br(WithAlpha(t.light, (int)(255 * a)));
        g.FillPath(&br, &p);
    }
}

void ShadowInset(gd::Graphics& g, const gd::GraphicsPath& path, int depth) {
    const Theme& t = Th();
    gd::RectF b;
    path.GetBounds(&b);
    float r = std::min(b.Width, b.Height) / 2;
    gd::Region clip(&path);
    g.SetClip(&clip);
    for (int i = 0; i < depth; i++) {
        float a = 0.12f - i * 0.018f;
        if (a <= 0) break;
        float off = (depth - i) * 1.2f;
        gd::RectF dark(b.X + off, b.Y + off, b.Width, b.Height);
        gd::GraphicsPath pd;
        RoundRect(pd, dark, r);
        gd::SolidBrush bd(WithAlpha(t.dark, (int)(255 * a * 2.2f)));
        g.FillPath(&bd, &pd);

        gd::RectF light(b.X - off, b.Y - off, b.Width, b.Height);
        gd::GraphicsPath pl;
        RoundRect(pl, light, r);
        gd::SolidBrush bl(WithAlpha(t.light, (int)(255 * a * 2.0f)));
        g.FillPath(&bl, &pl);
    }
    g.ResetClip();
}

void NeumorphicSurface(gd::Graphics& g, const gd::RectF& r, float radius, bool raised,
                       const gd::Color* tint, float intensity) {
    const Theme& t = Th();
    gd::Color base = tint ? *tint : t.surface;
    float lift = raised ? intensity : intensity * 0.30f;

    // Soft outer shadow / highlight pair.  Drawn *outside* the shape (each pass is
    // clipped to the ring between two growing round-rects) so a card always reads as
    // an evenly extruded lump instead of a heavy blob in one corner.
    gd::GraphicsState st = g.Save();
    gd::GraphicsPath outer;
    int steps = 6;
    float reach = 5.5f * lift + 1.5f;
    for (int pass = 0; pass < 2; pass++) {
        bool darkPass = (pass == 0);
        gd::Color c = darkPass ? t.dark : t.light;
        float dx = darkPass ? 1.2f * lift : -1.0f * lift;
        float dy = darkPass ? 1.8f * lift : -1.5f * lift;
        for (int i = 1; i <= steps; i++) {
            float grow = reach * (float)i / steps;
            float alpha = 0.19f * lift * (1.0f - (float)(i - 1) / steps);
            gd::GraphicsPath ring;
            RoundRect(ring, gd::RectF(r.X - grow + dx, r.Y - grow + dy, r.Width + 2 * grow,
                                      r.Height + 2 * grow), radius + grow);
            gd::GraphicsPath hole;
            if (i > 1) {
                float prev = reach * (float)(i - 1) / steps;
                RoundRect(hole, gd::RectF(r.X - prev + dx, r.Y - prev + dy, r.Width + 2 * prev,
                                          r.Height + 2 * prev), radius + prev);
            }
            gd::SolidBrush b(WithAlpha(c, (int)(255 * alpha)));
            if (i > 1) {
                gd::Region reg(&ring);
                gd::Region inner(&hole);
                reg.Exclude(&inner);
                g.SetClip(&reg);
                g.FillPath(&b, &ring);
                g.ResetClip();
            } else {
                g.FillPath(&b, &ring);
            }
        }
    }
    g.Restore(st);

    // body
    gd::GraphicsPath body;
    RoundRect(body, r, radius);
    gd::Color top = raised ? Blend(base, t.light, 0.45f) : Blend(base, t.dark, 0.12f);
    gd::Color bottom = raised ? Blend(base, t.dark, 0.045f) : Blend(base, t.light, 0.22f);
    gd::LinearGradientBrush grad(gd::PointF(r.X, r.Y), gd::PointF(r.X, r.Y + r.Height),
                                 WithAlpha(top, 255), WithAlpha(bottom, 255));
    g.FillPath(&grad, &body);
    if (raised) {
        // crisp 1px highlight along the top-left rim, subtle shadow along bottom
        gd::GraphicsPath rim;
        RoundRect(rim, gd::RectF(r.X + 0.5f, r.Y + 0.5f, r.Width - 1, r.Height - 1), radius);
        gd::Pen pen(WithAlpha(t.light, (int)(120 * (0.4f + 0.6f * lift))), 1.0f);
        g.DrawPath(&pen, &rim);
    }
}

void ConvexButton(gd::Graphics& g, const gd::RectF& r, float radius, bool pressed,
                  const gd::Color* tint) {
    const Theme& t = Th();
    gd::Color base = tint ? *tint : t.surface;
    gd::GraphicsPath p;
    RoundRect(p, r, radius);
    if (pressed) {
        // sunk: dark rim on top-left, light rim bottom-right, slightly darker body
        ShadowInset(g, p, 4);
        gd::LinearGradientBrush body(gd::PointF(r.X, r.Y), gd::PointF(r.X, r.Y + r.Height),
                                     WithAlpha(Blend(base, t.dark, 0.24f), 255),
                                     WithAlpha(Blend(base, t.dark, 0.06f), 255));
        g.FillPath(&body, &p);
        gd::Pen pen(WithAlpha(t.dark, 70), 1.0f);
        g.DrawPath(&pen, &p);
    } else {
        NeumorphicSurface(g, r, radius, true, tint, 0.85f);
    }
}

namespace {

// ---------------------------------------------------------------------------
//  Text output that no platform code can re-order
//
//  shp::Shape() already returned Arabic presentation forms in *visual* order.
//  Passing such a string to a text renderer is unsafe: GDI+ runs the platform
//  bidi/shaping passes over it, so on a real Windows installation every Persian
//  word came out mirrored (and DrawDriverString, which takes glyph indices,
//  produced arbitrary shapes - it does not fall back to the cmap).
//
//  The only arrangement that cannot be re-ordered is one glyph per step: the
//  characters are placed one at a time at a running x position, as outlines, and
//  a single FillPath paints the whole run.  A one character string has no
//  reorderable context, so neither bidi nor shaping has anything to do with it.
// ---------------------------------------------------------------------------

struct RunLayout {
    float width = 0.0f;
    float ascent = 0.0f;   // pixels above the baseline
    float cell = 0.0f;     // ascent + descent
};

// Advance of a single character, measured once per size and cached.  Single
// characters are the unit of layout, so these are the only metrics needed.
float CharAdvance(gd::Graphics& g, const gd::Font* f, float px, wchar_t c) {
    struct Key {
        int size;
        unsigned ch;
        bool operator<(const Key& o) const {
            return size != o.size ? size < o.size : ch < o.ch;
        }
    };
    static std::map<Key, float> cache;
    Key k{(int)(px * 4.0f), (unsigned)c};
    // The space needs its own value: MeasureString right-trims a trailing space,
    // so the prefix trick would report 0 and words would be painted on top of
    // each other (that is what made the phone book and the captions unreadable).
    // The font's own 'space' glyph (469/2048 em) is used at the requested size.
    if (c == L' ' || c == 0xA0) {
        auto it0 = cache.find(k);
        if (it0 != cache.end()) return it0->second;
        float sp = 0;
        gd::FontFamily fam;
        if (f && f->GetFamily(&fam) == gd::Ok) {
            float em = (float)fam.GetEmHeight(gd::FontStyleRegular);
            if (em > 0) sp = f->GetSize() * 469.0f / 2048.0f;
        }
        if (sp <= 0) sp = px * kTextScale * 0.23f;   // 469/2048 of the pixel size
        cache[k] = sp;
        return sp;
    }
    auto it = cache.find(k);
    if (it != cache.end()) return it->second;
    // MeasureString adds a fixed padding to every call, so a single character
    // would come back too wide.  The padding cancels out in a difference, which
    // is why the advance is measured as W(prefix + c) - W(prefix).
    static const wchar_t kPrefix[] = {0x0645, 0};        // م, any dual joining letter
    wchar_t pair[3] = {kPrefix[0], c, 0};
    gd::RectF b(0, 0, 5000, 500);
    gd::RectF mFull, mPrefix;
    float w = 0;
    if (g.MeasureString(pair, 2, f, b, &mFull) == gd::Ok &&
        g.MeasureString(kPrefix, 1, f, b, &mPrefix) == gd::Ok)
        w = mFull.Width - mPrefix.Width;
    else if (g.MeasureString(pair, 2, f, b, &mFull) == gd::Ok)
        w = mFull.Width;
    cache[k] = w;
    return w;
}

RunLayout LayoutRun(gd::Graphics& g, const gd::Font* f, const std::wstring& s, float px) {
    RunLayout out;
    if (s.empty() || !f) return out;
    for (wchar_t c : s) out.width += CharAdvance(g, f, px, c);
    gd::FontFamily family;
    f->GetFamily(&family);
    float em = (float)family.GetEmHeight(gd::FontStyleRegular);
    float scale = em > 0 ? f->GetSize() / em : 1.0f;
    out.ascent = (float)family.GetCellAscent(gd::FontStyleRegular) * scale;
    float descent = (float)family.GetCellDescent(gd::FontStyleRegular) * scale;
    out.cell = out.ascent + descent;
    return out;
}

// Paints one run: every character is added to a single outline at its own x and
// the whole outline is filled in one go (fast, and exactly one glyph per step).
void PaintRun(gd::Graphics& g, const gd::Font* f, const std::wstring& s, float px, float x,
              float baseline, const gd::Color& color) {
    if (s.empty() || !f) return;
    gd::FontFamily family;
    f->GetFamily(&family);
    gd::StringFormat fmt;          // generic typographic: no wrapping, no direction

    // One contiguous run, filled once: the advances come from the same table the
    // layout measured with, so the painted string is exactly as wide as its box.
    gd::GraphicsPath path;
    float cx = x;
    for (wchar_t c : s) {
        wchar_t unit[2] = {c, 0};
        path.AddString(unit, 1, &family, f->GetStyle(), f->GetSize(), gd::PointF(cx, baseline),
                       &fmt);
        cx += CharAdvance(g, f, px, c);
    }
    g.SetTextRenderingHint(gd::TextRenderingHintAntiAliasGridFit);
    g.FillPath(Brush(color), &path);
}


} // namespace

void Text(gd::Graphics& g, const std::wstring& text, const gd::RectF& box, float px,
          const gd::Color& color, Align align, bool verticalCenter) {
    gd::Font* f = GetPixelFont(px);
    std::wstring shaped = shp::Shape(text, [&](const std::wstring& s) {
        gd::RectF b(0, 0, 5000, 500);
        gd::RectF out;
        g.MeasureString(s.c_str(), (INT)s.size(), GetFont(px), b, &out);
        return out.Width;
    });
    if (shaped.empty()) return;
    // The old StringFormat used NoClip, so long labels overflow instead of being
    // trimmed; callers that must fit measure the text first.
    RunLayout m = LayoutRun(g, f, shaped, px);
    float x = box.X;
    if (align == AlignCenter) x = box.X + (box.Width - m.width) * 0.5f;
    else if (align == AlignRight) x = box.X + box.Width - m.width;
    // Persian letters carry their tail on the left of the last glyph; without a
    // little room that tail lands outside the card and looks like clipped text.
    // The whole run is shifted (never re-measured) so its ink stays inside.
    float ink = InkOverhangPublic(shaped, px);
    if (ink > 0.5f) {
        if (align == AlignLeft) {
            x += std::min(ink, std::max(0.0f, box.Width - m.width));
        } else if (align == AlignRight) {
            x -= std::min(ink, std::max(0.0f, box.Width - m.width));
        }
    }
    float baseline = verticalCenter ? box.Y + box.Height * 0.5f + (m.ascent - m.cell) * 0.5f
                                    : box.Y + m.ascent;
    PaintRun(g, f, shaped, px, x, baseline, color);
}

void TextRaw(gd::Graphics& g, const std::wstring& text, const gd::RectF& box, float px,
             const gd::Color& color, Align align, bool verticalCenter) {
    gd::Font* f = GetPixelFont(px);
    if (text.empty()) return;
    RunLayout m = LayoutRun(g, f, text, px);
    float x = box.X;
    if (align == AlignCenter) x = box.X + (box.Width - m.width) * 0.5f;
    else if (align == AlignRight) x = box.X + box.Width - m.width;
    float baseline = verticalCenter ? box.Y + box.Height * 0.5f + (m.ascent - m.cell) * 0.5f
                                    : box.Y + m.ascent;
    PaintRun(g, f, text, px, x, baseline, color);
}

gd::RectF Measure(gd::Graphics& g, const std::wstring& text, float px) {
    gd::Font* f = GetPixelFont(px);
    std::wstring shaped = shp::Shape(text, [&](const std::wstring& s) {
        gd::RectF b(0, 0, 5000, 500);
        gd::RectF out;
        g.MeasureString(s.c_str(), (INT)s.size(), GetFont(px), b, &out);
        return out.Width;
    });
    RunLayout m = LayoutRun(g, f, shaped, px);
    // widen by the ink the extreme glyphs need, so anything centred with this
    // width keeps its tail inside the available space
    return gd::RectF(0, 0, m.width + InkOverhangPublic(shaped, px), m.cell);
}

} // namespace ui
