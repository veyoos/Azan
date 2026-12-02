// Persian/Arabic text shaping + bidirectional layout for GDI+ (which has no
// complex script support).  Text is converted into presentation forms and laid
// out right-to-left, so mixed Persian/Latin strings render correctly.
#pragma once
#include "common.h"
#include <functional>

namespace shp {

// Shape + reorder a UTF-8 string for drawing.  The caller supplies a measuring
// callback so mixed LTR runs get the right visual order.
std::wstring Shape(const std::wstring& text,
                   std::function<float(const std::wstring&)> measure);

// Convenience helper using the font currently selected into the graphics object.
std::wstring ShapeFor(Gdiplus::Graphics& g, const std::wstring& text, const Gdiplus::Font& font);

// shape + reorder without the LTR embedding wrapper (see textshaper.cpp)
std::wstring ShapeVisualOnly(const std::wstring& text,
                             std::function<float(const std::wstring&)> measure);

bool IsRtl(wchar_t c);
std::wstring ToPersianDigits(const std::wstring& s);

} // namespace shp
