#pragma once
// Minimal GDI+ shim: only what textshaper.cpp needs to compile under the tests.
#include <string>
namespace Gdiplus {
struct RectF { float X, Y, Width, Height;
    RectF(float x=0,float y=0,float w=0,float h=0):X(x),Y(y),Width(w),Height(h){} };
class Font {};
class Graphics {
public:
    int MeasureString(const wchar_t*, int, const Font*, const RectF&, RectF* out,
                      const void* = nullptr, const void* = nullptr) {
        if (out) out->Width = 0;   // measurement is irrelevant for the shaping test
        return 0;
    }
};
} // namespace Gdiplus
