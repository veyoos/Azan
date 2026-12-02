// Neumorphism theme: colours, cached GDI+ resources and drawing primitives.
#pragma once
#include "common.h"
#include "textshaper.h"

namespace gd = Gdiplus;

struct Theme {
    gd::Color bg;
    gd::Color bgAlt;
    gd::Color surface;
    gd::Color light;
    gd::Color dark;
    gd::Color text;
    gd::Color textSoft;
    gd::Color accent;
    gd::Color accentDark;
    gd::Color accentSoft;
    gd::Color danger;
    gd::Color holiday;
    gd::Color today;
    bool darkMode;
};

const Theme& Th();
void SetTheme(int mode);          // 0 = light, 1 = dark

namespace ui {

// resource cache (cleared automatically when the theme changes)
void ClearCache();
gd::Font* GetFont(float px);
gd::Font* GetFontPx(float px);              // same, explicit point->pixel size
gd::SolidBrush* Brush(const gd::Color& c);
gd::Pen* Pen(const gd::Color& c, float width);
gd::StringFormat* CenterFormat();
gd::StringFormat* RightFormat();
gd::StringFormat* LeftFormat();
gd::StringFormat* CenterTopFormat();

// --- tuned effects ---------------------------------------------------------
// A soft "outer" neumorphic shadow pair below/around a shape.
void ShadowSoft(gd::Graphics& g, const gd::GraphicsPath& path, int radius = 14, int dy = 7,
                float lightAlpha = 0.95f, float darkAlpha = 0.42f);
// Same pair but offset inside (for pressed / inset elements).
void ShadowInset(gd::Graphics& g, const gd::GraphicsPath& path, int depth = 5);

// Rounded rectangle path
void RoundRect(gd::GraphicsPath& p, const gd::RectF& r, float radius);
void SuperEllipse(gd::GraphicsPath& p, const gd::RectF& r, float n = 3.4f);

// Filled neumorphic surface: base fill + highlight rim + shadow rim.
void NeumorphicSurface(gd::Graphics& g, const gd::RectF& r, float radius, bool raised = true,
                       const gd::Color* tint = nullptr, float intensity = 1.0f);
void ConvexButton(gd::Graphics& g, const gd::RectF& r, float radius, bool pressed,
                  const gd::Color* tint = nullptr);

// Text helpers - all of them shape Persian text and clip to the layout box.
enum Align { AlignCenter, AlignRight, AlignLeft };
void Text(gd::Graphics& g, const std::wstring& utf8Text, const gd::RectF& box, float px,
          const gd::Color& color, Align align = AlignCenter, bool verticalCenter = true);
void TextRaw(gd::Graphics& g, const std::wstring& text, const gd::RectF& box, float px,
             const gd::Color& color, Align align = AlignCenter, bool verticalCenter = true);
gd::RectF Measure(gd::Graphics& g, const std::wstring& text, float px);
// extra ink width (px) that the first/last glyph of `shaped` needs beyond its advance
float InkOverhangPublic(const std::wstring& shaped, float px);

// gradient helpers
gd::Color Blend(const gd::Color& a, const gd::Color& b, float t);
gd::Color WithAlpha(const gd::Color& c, int alpha);

} // namespace ui
