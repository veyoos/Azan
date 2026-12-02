#include "theme.h"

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
//  Glyph level text output
//
//  Every string the UI draws has already been shaped into Arabic presentation
//  forms and arranged in *visual* order by shp::Shape().  Graphics::DrawString
//  is not usable for that: the GDI+ text engine runs the platform bidi and
//  shaping passes over whatever it is handed, so it re-orders (and mirrors) the
//  runs we already laid out.  That is what turned every Persian line into
//  correctly shaped but reverse-spelled text ("هچن‌ها") on real Windows while a
//  left-to-right rasteriser showed it perfectly.
//
//  DrawDriverString() draws each entry of the array at the position given, with
//  no bidi and no shaping of its own, so the result is exactly what the shaper
//  produced - on every Windows locale and in the preview harness alike.
// ---------------------------------------------------------------------------

// UTF-16 buffer for GDI+.  wchar_t is 2 bytes on Windows but 4 on the preview
// host, so the string is converted instead of being reinterpreted.
std::vector<unsigned short> Utf16(const std::wstring& s) {
    std::vector<unsigned short> out;
    out.reserve(s.size());
    for (wchar_t c : s) out.push_back((unsigned short)(c & 0xFFFF));
    return out;
}

struct RunLayout {
    std::vector<gd::PointF> positions;   // one entry per character
    float width = 0.0f;
    float ascent = 0.0f;                 // pixels above the baseline
    float cell = 0.0f;                   // ascent + descent, in pixels
};

// Lays out one already-ordered run.  The Graphics method requires a brush, so it
// is handed a fully transparent one: the glyph positions are filled in but
// nothing visible is painted.
RunLayout LayoutRun(gd::Graphics& g, const gd::Font* f, const std::wstring& s,
                    const gd::Color& color) {
    RunLayout out;
    if (s.empty() || !f) return out;
    out.positions.assign(s.size(), gd::PointF(0, 0));
    std::vector<unsigned short> units = Utf16(s);
    gd::SolidBrush probe(gd::Color(0, color.GetR(), color.GetG(), color.GetB()));
    g.SetTextRenderingHint(gd::TextRenderingHintAntiAliasGridFit);
    g.DrawDriverString(units.data(), (INT)units.size(), f, &probe, out.positions.data(),
                       gd::DriverStringOptionsCmapLookup, nullptr);
    if (out.positions.size() >= 1) out.width = out.positions.back().X;
    // The family reports metrics in font design units; scaling by the em size
    // gives pixels, which is what the placement below works in.
    gd::FontFamily family;
    f->GetFamily(&family);
    float em = (float)family.GetEmHeight(gd::FontStyleRegular);
    float scale = em > 0 ? f->GetSize() / em : 1.0f;
    out.ascent = (float)family.GetCellAscent(gd::FontStyleRegular) * scale;
    float descent = (float)family.GetCellDescent(gd::FontStyleRegular) * scale;
    out.cell = out.ascent + descent;
    return out;
}

// Paints an ordered run whose left edge sits at `x`; `baseline` is the y of the
// text baseline.  DrawDriverString places every glyph exactly where it is told
// to, without bidi or shaping of its own, so what appears on screen is precisely
// the sequence the shaper produced.
void PaintRun(gd::Graphics& g, const gd::Font* f, const std::wstring& s,
              const std::vector<gd::PointF>& pos, float x, float baseline,
              const gd::Color& color) {
    if (s.empty() || !f) return;
    std::vector<gd::PointF> points = pos;
    for (size_t i = 0; i < points.size(); i++) {
        points[i].X += x;
        points[i].Y += baseline;
    }
    std::vector<unsigned short> units = Utf16(s);
    g.SetTextRenderingHint(gd::TextRenderingHintAntiAliasGridFit);
    g.DrawDriverString(units.data(), (INT)units.size(), f, Brush(color), points.data(),
                       gd::DriverStringOptionsCmapLookup, nullptr);
}

// Vertical placement shared by every text call: the visual centre of the line
// (baseline - ascent .. baseline + descent) is centred in the box.
float BaselineFor(const RunLayout& m, const gd::RectF& box, bool verticalCenter) {
    if (!verticalCenter) return box.Y + m.ascent;
    return box.Y + box.Height * 0.5f + m.ascent - m.cell * 0.5f;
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
    RunLayout m = LayoutRun(g, f, shaped, color);
    const std::wstring& shown = shaped;
    float x = box.X;
    if (align == AlignCenter) x = box.X + (box.Width - m.width) * 0.5f;
    else if (align == AlignRight) x = box.X + box.Width - m.width;
    PaintRun(g, f, shown, m.positions, x, BaselineFor(m, box, verticalCenter), color);
}

void TextRaw(gd::Graphics& g, const std::wstring& text, const gd::RectF& box, float px,
             const gd::Color& color, Align align, bool verticalCenter) {
    gd::Font* f = GetPixelFont(px);
    if (text.empty()) return;
    RunLayout m = LayoutRun(g, f, text, color);
    const std::wstring& shown = text;
    float x = box.X;
    if (align == AlignCenter) x = box.X + (box.Width - m.width) * 0.5f;
    else if (align == AlignRight) x = box.X + box.Width - m.width;
    PaintRun(g, f, shown, m.positions, x, BaselineFor(m, box, verticalCenter), color);
}

gd::RectF Measure(gd::Graphics& g, const std::wstring& text, float px) {
    gd::Font* f = GetPixelFont(px);
    std::wstring shaped = shp::Shape(text, [&](const std::wstring& s) {
        gd::RectF b(0, 0, 5000, 500);
        gd::RectF out;
        g.MeasureString(s.c_str(), (INT)s.size(), GetFont(px), b, &out);
        return out.Width;
    });
    RunLayout m = LayoutRun(g, f, shaped, gd::Color(255, 0, 0, 0));
    return gd::RectF(0, 0, m.width, m.cell);
}

} // namespace ui
