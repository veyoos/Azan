// ---------------------------------------------------------------------------
//  Recording implementation of the small GDI+ subset used by AzanYar.
//
//  The Windows build uses the real <gdiplus.h>; this header is only compiled on
//  Linux by DevTools/preview to dump the drawing commands of one frame so that a
//  rasterizer can render the very same UI for review (and documentation).
// ---------------------------------------------------------------------------
#pragma once
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <map>
#include <algorithm>

namespace Gdiplus {

typedef float REAL;

enum Status { Ok = 0, GenericError = 1, InvalidParameter = 2 };
enum FillMode { FillModeAlternate = 0, FillModeWinding = 1 };
enum LineCap { LineCapFlat = 0, LineCapSquare = 1, LineCapRound = 2 };
enum LineJoin { LineJoinMiter = 0, LineJoinBevel = 1, LineJoinRound = 2 };
enum DashCap { DashCapFlat = 0, DashCapRound = 2 };
enum SmoothingMode { SmoothingModeDefault = 0, SmoothingModeAntiAlias = 4 };
enum PixelOffsetMode { PixelOffsetModeDefault = 0, PixelOffsetModeHalf = 4 };
enum InterpolationMode { InterpolationModeDefault = 0, InterpolationModeHighQualityBicubic = 7 };
enum TextRenderingHint { TextRenderingHintSystemDefault = 0, TextRenderingHintAntiAliasGridFit = 3 };
enum StringAlignment { StringAlignmentNear = 0, StringAlignmentCenter = 1, StringAlignmentFar = 2 };
enum StringFormatFlags {
    StringFormatFlagsDirectionRightToLeft = 0x00000001,
    StringFormatFlagsNoFitBlackBox = 0x00000004,
    StringFormatFlagsNoWrap = 0x00001000,
    StringFormatFlagsNoClip = 0x00004000,
    StringFormatFlagsNoFontFallback = 0x00000400,
};
enum StringTrimming { StringTrimmingNone = 0, StringTrimmingCharacter = 1,
                      StringTrimmingEllipsisCharacter = 3 };
enum FontStyle { FontStyleRegular = 0 };
enum Unit { UnitWorld = 0, UnitPoint = 3, UnitPixel = 2 };
enum MatrixOrder { MatrixOrderPrepend = 0, MatrixOrderAppend = 1 };

struct Color {
    unsigned char A, R, G, B;
    Color() : A(255), R(0), G(0), B(0) {}
    Color(unsigned char a, unsigned char r, unsigned char g, unsigned char b) : A(a), R(r), G(g), B(b) {}
    explicit Color(unsigned int argb)
        : A((unsigned char)(argb >> 24)), R((unsigned char)(argb >> 16)),
          G((unsigned char)(argb >> 8)), B((unsigned char)argb) {}
    unsigned char GetA() const { return A; }
    unsigned char GetR() const { return R; }
    unsigned char GetG() const { return G; }
    unsigned char GetB() const { return B; }
    unsigned int GetValue() const { return ((unsigned)A << 24) | (R << 16) | (G << 8) | B; }
};

struct PointF {
    float X, Y;
    PointF() : X(0), Y(0) {}
    PointF(float x, float y) : X(x), Y(y) {}
};

struct Point {
    int X, Y;
    Point() : X(0), Y(0) {}
    Point(int x, int y) : X(x), Y(y) {}
};

struct RectF {
    float X, Y, Width, Height;
    RectF() : X(0), Y(0), Width(0), Height(0) {}
    RectF(float x, float y, float w, float h) : X(x), Y(y), Width(w), Height(h) {}
    float GetLeft() const { return X; }
    float GetTop() const { return Y; }
    float GetRight() const { return X + Width; }
    float GetBottom() const { return Y + Height; }
    bool IsEmptyArea() const { return Width <= 0 || Height <= 0; }
};

struct Rect {
    int X, Y, Width, Height;
    Rect() : X(0), Y(0), Width(0), Height(0) {}
    Rect(int x, int y, int w, int h) : X(x), Y(y), Width(w), Height(h) {}
};

struct Matrix {
    Matrix() {}
    Status Translate(float, float, int = MatrixOrderPrepend) { return Ok; }
};

typedef int GraphicsState;

// ---- recording helpers ----------------------------------------------------
struct Rec {
    static std::vector<std::string>& Out() {
        static std::vector<std::string> v;
        return v;
    }
    static void emit(const std::string& s) { Out().push_back(s); }
};

inline std::string F(float v) {
    char b[32];
    snprintf(b, sizeof(b), "%.2f", v);
    return b;
}
inline std::string Col(const Color& c) {
    char b[48];
    snprintf(b, sizeof(b), "#%02X%02X%02X%02X", c.A, c.R, c.G, c.B);
    return b;
}
inline std::string Rc(const RectF& r) { return "[" + F(r.X) + "," + F(r.Y) + "," + F(r.Width) + "," + F(r.Height) + "]"; }

// ---- GDI+ objects ---------------------------------------------------------
// Minimal FontFamily: the preview only needs metrics.  The numbers below are the
// real ones from BYekan-Azan (hhea ascent 1360, descent 688, unitsPerEm 2048).
class FontFamily {
public:
    unsigned short GetEmHeight(int) const { return 2048; }
    unsigned short GetCellAscent(int) const { return 1360; }
    unsigned short GetCellDescent(int) const { return 688; }
};

class Graphics;
class Bitmap;
class StringFormat;

class GraphicsPath {
public:
    struct Cmd { char op; std::vector<float> args; };
    std::vector<Cmd> cmds;
    FillMode mode = FillModeAlternate;

    Status Reset() { cmds.clear(); return Ok; }
    Status AddRectangle(const RectF& r) {
        cmds.push_back({'M', {r.X, r.Y}});
        cmds.push_back({'L', {r.X + r.Width, r.Y}});
        cmds.push_back({'L', {r.X + r.Width, r.Y + r.Height}});
        cmds.push_back({'L', {r.X, r.Y + r.Height}});
        cmds.push_back({'Z', {}});
        return Ok;
    }
    Status AddEllipse(const RectF& r) {
        cmds.push_back({'E', {r.X, r.Y, r.Width, r.Height}});
        return Ok;
    }
    Status AddEllipse(float x, float y, float w, float h) { return AddEllipse(RectF(x, y, w, h)); }
    Status AddArc(float x, float y, float w, float h, float start, float sweep) {
        cmds.push_back({'A', {x, y, w, h, start, sweep}});
        return Ok;
    }
    Status AddLine(float x1, float y1, float x2, float y2) {
        cmds.push_back({'M', {x1, y1}});
        cmds.push_back({'L', {x2, y2}});
        return Ok;
    }
    // Outlined text (Graphics::AddString).  The dump keeps it as a normal text
    // run so render.py can draw it; the geometry of the outline itself is not
    // needed for the review renders.
    Status AddString(const wchar_t* text, INT length, const FontFamily*, INT style,
                     float emSize, const PointF& origin, const StringFormat*) {
        (void)style;
        if (!text || length <= 0) return Ok;
        // copy: the caller's buffer only lives for the duration of the call
        stringRuns.push_back({ std::wstring(text, (size_t)length), emSize, origin.X, origin.Y });
        return Ok;
    }
    struct StringRun {
        std::wstring text;
        float size;
        float x, y;
    };
    std::vector<StringRun> stringRuns;

    Status AddPolygon(const PointF* pts, int count) {
        for (int i = 0; i < count; i++) {
            cmds.push_back({i == 0 ? 'M' : 'L', {pts[i].X, pts[i].Y}});
        }
        cmds.push_back({'Z', {}});
        return Ok;
    }
    Status StartFigure() { cmds.push_back({'S', {}}); return Ok; }
    Status AddPath(const GraphicsPath* p, int) {
        if (!p) return Ok;
        for (auto& c : p->cmds) cmds.push_back(c);
        return Ok;
    }
    Status CloseFigure() { cmds.push_back({'Z', {}}); return Ok; }
    Status GetBounds(RectF* out, const Matrix* = nullptr) const {
        float minx = 1e9f, miny = 1e9f, maxx = -1e9f, maxy = -1e9f;
        for (auto& c : cmds) {
            if (c.op == 'E' || c.op == 'A') {
                minx = std::min(minx, c.args[0]);
                miny = std::min(miny, c.args[1]);
                maxx = std::max(maxx, c.args[0] + c.args[2]);
                maxy = std::max(maxy, c.args[1] + c.args[3]);
            } else if (c.op == 'M' || c.op == 'L') {
                minx = std::min(minx, c.args[0]);
                miny = std::min(miny, c.args[1]);
                maxx = std::max(maxx, c.args[0]);
                maxy = std::max(maxy, c.args[1]);
            }
        }
        if (minx > maxx) { minx = miny = maxx = maxy = 0; }
        if (out) *out = RectF(minx, miny, maxx - minx, maxy - miny);
        return Ok;
    }
    Status Transform(const Matrix*) { return Ok; }
    Status SetFillMode(FillMode m) { mode = m; return Ok; }
    Status GetLastStatus() const { return Ok; }
};

class Brush {
public:
    Color color;
    int kind = 0;                 // 0 solid, 1 linear gradient
    PointF p1, p2;
    Color c2;
    virtual ~Brush() {}
    std::string desc() const { return "solid"; }
    Color colorAt(float t) const {
        if (kind == 0) return color;
        float r = color.R + (c2.R - color.R) * t;
        float g = color.G + (c2.G - color.G) * t;
        float b = color.B + (c2.B - color.B) * t;
        float a = color.A + (c2.A - color.A) * t;
        return Color((unsigned char)a, (unsigned char)r, (unsigned char)g, (unsigned char)b);
    }
};

class SolidBrush : public Brush {
public:
    SolidBrush(const Color& c) { color = c; kind = 0; }
    Status SetColor(const Color& c) { color = c; return Ok; }
};

class LinearGradientBrush : public Brush {
public:
    LinearGradientBrush(const PointF& a, const PointF& b, const Color& c1, const Color& c2) {
        kind = 1;
        p1 = a;
        p2 = b;
        color = c1;
        this->c2 = c2;
    }
    LinearGradientBrush(const RectF& r, const Color& c1, const Color& c2, int = 0) {
        kind = 1;
        p1 = PointF(r.X, r.Y);
        p2 = PointF(r.X + r.Width, r.Y + r.Height);
        color = c1;
        this->c2 = c2;
    }
    Status SetBlendTriangularShape(float = 1.0f, float = 1.0f) { return Ok; }
};

class Region {
public:
    enum Kind { RECT, PATHS } kind = RECT;
    RectF rect;
    std::vector<GraphicsPath> paths;
    std::vector<GraphicsPath> excludes;
    Region() {}
    Region(const RectF& r) : kind(RECT), rect(r) {}
    Region(const Rect& r) : kind(RECT), rect(RectF((float)r.X, (float)r.Y, (float)r.Width, (float)r.Height)) {}
    Region(const GraphicsPath* p) : kind(PATHS) {
        if (p) paths.push_back(*p);
    }
    Status Exclude(const Region* other) {
        if (!other) return Ok;
        for (auto& p : other->paths) excludes.push_back(p);
        return Ok;
    }
    Status Exclude(const RectF& r) {
        GraphicsPath p;
        p.AddRectangle(r);
        excludes.push_back(p);
        return Ok;
    }
    Status MakeEmpty() { paths.clear(); rect = RectF(); return Ok; }
    Status GetLastStatus() const { return Ok; }
};

class Pen {
public:
    Color color;
    float width;
    int lineJoin = LineJoinMiter;
    int lineCap = LineCapFlat;
    int dashCap = DashCapFlat;
    Pen(const Color& c, float w = 1.0f) : color(c), width(w) {}
    Status SetLineJoin(int j) { lineJoin = j; return Ok; }
    Status SetLineCap(int start, int end, int dash) { lineCap = start; dashCap = dash; return Ok; }
    Status SetDashStyle(int) { return Ok; }
    Status SetColor(const Color& c) { color = c; return Ok; }
};

class Font {
public:
    std::wstring family;
    float size;
    int style;
    Font(const wchar_t* fam, float sz, int st = 0, int unit = UnitPoint) : family(fam), size(sz), style(st) {
        if (unit == UnitPoint) size = sz * 96.0f / 72.0f;   // convert to pixels for the dump
    }
    const std::wstring& GetFamily() const { return family; }
    int GetFamily(FontFamily* out) const { if (out) *out = FontFamily(); return 0; }
    INT GetStyle() const { return style; }
    // metrics the glyph-by-glyph drawing path asks for (px height == em height,
    // so these stay simple ratios of the font size)
    float GetSize() const { return size; }
    void GetMetrics(float* ascent, float* descent, float* lineSpacing) const {
        if (ascent) *ascent = size * 0.90f;
        if (descent) *descent = size * 0.20f;
        if (lineSpacing) *lineSpacing = size * 1.10f;
    }
};

class StringFormat {
public:
    int align = StringAlignmentNear;
    int lineAlign = StringAlignmentNear;
    int flags = 0;
    int trimming = 0;
    StringFormat() {}
    Status SetAlignment(int a) { align = a; return Ok; }
    Status SetLineAlignment(int a) { lineAlign = a; return Ok; }
    Status SetFormatFlags(int f) { flags = f; return Ok; }
    Status SetTrimming(int t) { trimming = t; return Ok; }
};

// ---------------------------------------------------------------------------
//  Graphics: records every primitive into Rec::Out()
// ---------------------------------------------------------------------------
class Graphics {
public:
    explicit Graphics(void* target = nullptr) { (void)target; }

    struct ClipState { bool active = false; Region region; };
    std::vector<ClipState> clipStack;

    // DrawImage is recorded with the source sheet identified by its pixel data
    // pointer; the rasterizer resolves that to the PNG the app unpacked.
    Status DrawImage(const Bitmap* src, const RectF& dst, float sx, float sy, float sw, float sh,
                     int unit);
    Status SetSmoothingMode(int) { return Ok; }
    Status SetPixelOffsetMode(int) { return Ok; }
    Status SetTextRenderingHint(int) { return Ok; }
    Status SetInterpolationMode(int) { return Ok; }

    GraphicsState Save() {
        clipStack.push_back(clipStack.empty() ? ClipState() : clipStack.back());
        return (GraphicsState)clipStack.size();
    }
    Status Restore(GraphicsState st) {
        if (st > 0 && (size_t)st <= clipStack.size()) clipStack.resize(st - 1);
        return Ok;
    }
    Status SetClip(const Region* r) {
        if (clipStack.empty()) clipStack.push_back(ClipState());
        clipStack.back().active = true;
        clipStack.back().region = *r;
        return Ok;
    }
    Status SetClip(const RectF& r) {
        Region reg(r);
        return SetClip(&reg);
    }
    Status ResetClip() {
        if (!clipStack.empty()) clipStack.back().active = false;
        return Ok;
    }

    std::string ClipJson() {
        if (clipStack.empty() || !clipStack.back().active) return "null";
        return RegionJson(clipStack.back().region);
    }

    static std::string PathJson(const GraphicsPath& p) {
        std::string out = "[";
        for (size_t i = 0; i < p.cmds.size(); i++) {
            const auto& c = p.cmds[i];
            if (i) out += ",";
            char op[2] = {c.op, 0};
            out += "\"";
            out += op;
            out += "\"";
            for (float a : c.args) out += "," + F(a);
        }
        return out + "]";
    }

    static std::string RegionJson(const Region& r) {
        std::string out = "{\"kind\":" + std::to_string((int)r.kind);
        out += ",\"rect\":" + Rc(r.rect);
        out += ",\"paths\":[";
        for (size_t i = 0; i < r.paths.size(); i++) {
            if (i) out += ",";
            out += PathJson(r.paths[i]);
        }
        out += "],\"exclude\":[";
        for (size_t i = 0; i < r.excludes.size(); i++) {
            if (i) out += ",";
            out += PathJson(r.excludes[i]);
        }
        out += "]}";
        return out;
    }

    Status FillRectangle(const Brush* b, const RectF& r) {
        RectF rr = r;
        if (rr.Width < 0) { rr.X += rr.Width; rr.Width = -rr.Width; }
        if (rr.Height < 0) { rr.Y += rr.Height; rr.Height = -rr.Height; }
        Rec::emit("{\"t\":\"rect\",\"r\":" + Rc(rr) + ",\"c\":" + BrushJson(b) + ",\"clip\":" +
                  ClipJson() + "}");
        return Ok;
    }
    Status FillRectangle(const Brush* b, const Rect& r) {
        return FillRectangle(b, RectF((float)r.X, (float)r.Y, (float)r.Width, (float)r.Height));
    }
    Status FillRectangle(const Brush* b, float x, float y, float w, float h) {
        return FillRectangle(b, RectF(x, y, w, h));
    }
    Status DrawRectangle(const Pen* p, const RectF& r) {
        Rec::emit("{\"t\":\"srect\",\"r\":" + Rc(r) + ",\"c\":" + PenJson(p) + ",\"clip\":" +
                  ClipJson() + "}");
        return Ok;
    }
    Status DrawRectangle(const Pen* p, const Rect& r) {
        return DrawRectangle(p, RectF((float)r.X, (float)r.Y, (float)r.Width, (float)r.Height));
    }
    Status FillEllipse(const Brush* b, const RectF& r) {
        Rec::emit("{\"t\":\"ellipse\",\"r\":" + Rc(r) + ",\"c\":" + BrushJson(b) + ",\"clip\":" +
                  ClipJson() + "}");
        return Ok;
    }
    Status FillEllipse(const Brush* b, float x, float y, float w, float h) {
        return FillEllipse(b, RectF(x, y, w, h));
    }
    Status DrawEllipse(const Pen* p, const RectF& r) {
        Rec::emit("{\"t\":\"sellipse\",\"r\":" + Rc(r) + ",\"c\":" + PenJson(p) + ",\"clip\":" +
                  ClipJson() + "}");
        return Ok;
    }
    Status DrawEllipse(const Pen* p, float x, float y, float w, float h) {
        return DrawEllipse(p, RectF(x, y, w, h));
    }
    Status FillPath(const Brush* b, const GraphicsPath* p) {
        // Outlined text becomes ONE text run: every character of a PaintRun call
        // lands in the same GraphicsPath, and the rasteriser lays the run out with
        // the real font metrics (the app positions each character itself).
        if (!p->stringRuns.empty()) {
            std::wstring text;
            for (const auto& run : p->stringRuns) text += run.text;
            const auto& first = p->stringRuns.front();
            std::string units = "[";
            for (size_t i = 0; i < text.size(); i++) {
                if (i) units += ",";
                units += std::to_string((unsigned)text[i]);
            }
            units += "]";
            Rec::emit("{\"t\":\"text\",\"box\":[" + F(first.x) + "," + F(first.y) + "," +
                      F(-1) + "," + F(first.size * 1.35f) + "],\"font\":\"BYekan Azan\",\"size\":" +
                      F(first.size) + ",\"c\":" + BrushJson(b) + ",\"u\":" + units +
                      ",\"al\":3,\"la\":2,\"clip\":" + ClipJson() + "}");
        }
        Rec::emit("{\"t\":\"path\",\"p\":" + PathJson(*p) + ",\"c\":" + BrushJson(b) +
                  ",\"clip\":" + ClipJson() + ",\"mode\":" + std::to_string((int)p->mode) + "}");
        return Ok;
    }
    Status DrawPath(const Pen* p, const GraphicsPath* path) {
        Rec::emit("{\"t\":\"spath\",\"p\":" + PathJson(*path) + ",\"c\":" + PenJson(p) +
                  ",\"clip\":" + ClipJson() + "}");
        return Ok;
    }
    Status FillRegion(const Brush* b, const Region* r) {
        Rec::emit("{\"t\":\"region\",\"reg\":" + RegionJson(*r) + ",\"c\":" + BrushJson(b) +
                  ",\"clip\":" + ClipJson() + "}");
        return Ok;
    }
    Status FillPolygon(const Brush* b, const PointF* pts, int count, int = 0) {
        std::string p = "[";
        for (int i = 0; i < count; i++) {
            if (i) p += ",";
            p += "[" + F(pts[i].X) + "," + F(pts[i].Y) + "]";
        }
        p += "]";
        Rec::emit("{\"t\":\"poly\",\"pts\":" + p + ",\"c\":" + BrushJson(b) + ",\"clip\":" +
                  ClipJson() + "}");
        return Ok;
    }
    Status FillPolygon(const Brush* b, const Point* pts, int count, int = 0) {
        std::vector<PointF> v;
        for (int i = 0; i < count; i++) v.push_back(PointF((float)pts[i].X, (float)pts[i].Y));
        return FillPolygon(b, v.data(), count);
    }
    Status DrawLine(const Pen* p, float x1, float y1, float x2, float y2) {
        Rec::emit("{\"t\":\"line\",\"pts\":[[" + F(x1) + "," + F(y1) + "],[" + F(x2) + "," + F(y2) +
                  "]],\"c\":" + PenJson(p) + ",\"clip\":" + ClipJson() + "}");
        return Ok;
    }
    Status DrawLine(const Pen* p, const PointF& a, const PointF& b) {
        return DrawLine(p, a.X, a.Y, b.X, b.Y);
    }
    Status DrawLines(const Pen* p, const PointF* pts, int count) {
        for (int i = 1; i < count; i++) DrawLine(p, pts[i - 1], pts[i]);
        return Ok;
    }
    Status DrawArc(const Pen* p, float x, float y, float w, float h, float start, float sweep) {
        Rec::emit("{\"t\":\"arc\",\"r\":" + Rc(RectF(x, y, w, h)) + ",\"a\":[" +
                  F(start) + "," + F(sweep) + "],\"c\":" + PenJson(p) + ",\"clip\":" + ClipJson() + "}");
        return Ok;
    }
    Status DrawArc(const Pen* p, const RectF& r, float start, float sweep) {
        return DrawArc(p, r.X, r.Y, r.Width, r.Height, start, sweep);
    }
    Status DrawString(const wchar_t* text, int length, const Font* font, const RectF& box,
                      const StringFormat* fmt, const Brush* brush) {
        (void)length;
        // record as UTF-16 code units (portable through the dump)
        std::string units = "[";
        for (const wchar_t* q = text; *q; q++) {
            if (units.size() > 1) units += ",";
            units += std::to_string((unsigned)(*q));
        }
        units += "]";
        std::string al = fmt ? std::to_string(fmt->align) : "0";
        std::string la = fmt ? std::to_string(fmt->lineAlign) : "0";
        Rec::emit("{\"t\":\"text\",\"box\":" + Rc(box) + ",\"font\":\"" + std::string(font->family.begin(),
                  font->family.end()) + "\",\"size\":" + F(font->size) + ",\"c\":" + BrushJson(brush) +
                  ",\"u\":" + units + ",\"al\":" + al + ",\"la\":" + la + ",\"clip\":" + ClipJson() + "}");
        return Ok;
    }
    // Rough per-character advance used by the dump: the real renderer measures the
    // actual font, this only has to keep the layout close enough for review.
    static float Advance(wchar_t c, const Font* font) {
        if (c == L' ') return font->size * 0.30f;
        if (c >= L'0' && c <= L'9') return font->size * 0.52f;
        if (c >= 0x6F0 && c <= 0x6F9) return font->size * 0.52f;
        if (c >= 0x660 && c <= 0x669) return font->size * 0.52f;
        if (c == L':' || c == L'.') return font->size * 0.30f;
        return font->size * 0.56f;
    }

    Status MeasureString(const wchar_t* text, int length, const Font* font, const RectF& box,
                         RectF* out, const StringFormat* = nullptr, const RectF* = nullptr) {
        (void)length;
        (void)box;
        // very rough proportional estimate: the dump does its own layout
        float w = 0;
        for (const wchar_t* q = text; *q; q++) w += Advance(*q, font);
        if (out) *out = RectF(0, 0, w, font->size * 1.35f);
        return Ok;
    }

    // Glyph-by-glyph output.  Every character is placed exactly where the caller
    // asked for it; the renderer paints each one left to right, which mirrors what
    // GDI+ does for the same call (no bidi, no shaping at this level).  The dumped
    // "text" record is still what render.py understands, so the caption is drawn
    // at the reported x instead of being laid out by the rasteriser.
    Status DrawDriverString(const unsigned short* text, INT length, const Font* font, const Brush* brush,
                            PointF* positions, INT flags, const void* = nullptr) {
        (void)flags;
        if (!text || !font || length <= 0) return Ok;
        // Realise the run: fill in one advance per character, exactly like GDI+
        // does before painting.  This also gives the caller the run width back.
        if (positions) {
            float x = positions[0].X;
            float y = positions[0].Y;
            for (INT i = 0; i < length; i++) {
                positions[i] = PointF(x, y);
                x += Advance(text[i], font);
            }
        }
        // transparent brush: a placement pass, nothing to paint
        if (brush && brush->color.GetA() == 0) return Ok;
        std::string units = "[";
        float x0 = 0.0f, y0 = 0.0f;
        for (INT i = 0; i < length; i++) {
            if (i) units += ",";
            units += std::to_string((unsigned)text[i]);
        }
        units += "]";
        x0 = positions ? positions[0].X : 0.0f;
        y0 = positions ? positions[0].Y : 0.0f;   // baseline of the run
        Rec::emit("{\"t\":\"text\",\"box\":[" + F(x0) + "," + F(y0) + "," + F(-1) + "," +
                  F(font->size * 1.35f) + "],\"font\":\"" +
                  std::string(font->family.begin(), font->family.end()) + "\",\"size\":" +
                  F(font->size) + ",\"c\":" + BrushJson(brush) + ",\"u\":" + units +
                  ",\"al\":3,\"la\":2,\"clip\":" + ClipJson() + "}");
        return Ok;
    }

    static std::string BrushJson(const Brush* b) {
        if (!b) return "null";
        std::string s = "{\"k\":" + std::to_string(b->kind) + ",\"c\":\"" + Col(b->color) + "\"";
        if (b->kind == 1) s += ",\"c2\":\"" + Col(b->c2) + "\",\"p1\":[" + F(b->p1.X) + "," + F(b->p1.Y) +
                              "],\"p2\":[" + F(b->p2.X) + "," + F(b->p2.Y) + "]";
        return s + "}";
    }
    static std::string PenJson(const Pen* p) {
        if (!p) return "null";
        return "{\"c\":\"" + Col(p->color) + "\",\"w\":" + F(p->width) +
               ",\"cap\":" + std::to_string(p->lineCap) + ",\"join\":" + std::to_string(p->lineJoin) + "}";
    }
};

struct GdiplusStartupInput {
    unsigned int GdiplusVersion;
    void* DebugEventCallback;
    int SuppressBackgroundThread;
    int SuppressExternalCodecs;
    GdiplusStartupInput() : GdiplusVersion(1), DebugEventCallback(nullptr),
                            SuppressBackgroundThread(0), SuppressExternalCodecs(0) {}
};

inline Status GdiplusStartup(unsigned long long* token, const GdiplusStartupInput*, void*) {
    if (token) *token = 1;
    return Ok;
}
inline void GdiplusShutdown(unsigned long long) {}

} // namespace Gdiplus

namespace Gdiplus {

// A 32bpp image whose pixels already live in the caller's buffer (the preview
// build embeds the icon sheet as raw RGBA instead of a PNG).
class Bitmap {
public:
    Bitmap(int w, int h, int stride, int /*format*/, unsigned char* pixels)
        : w_(w), h_(h), stride_(stride), px_(pixels), last_(Ok) {}
    int GetWidth() const { return w_; }
    int GetHeight() const { return h_; }
    Status GetLastStatus() const { return last_; }
    const unsigned char* Pixels() const { return px_; }
    int Stride() const { return stride_; }

private:
    int w_, h_, stride_;
    unsigned char* px_;
    Status last_;
};

inline Status Graphics::DrawImage(const Bitmap* src, const RectF& dst, float sx, float sy,
                                  float sw, float sh, int unit) {
    if (!src) return InvalidParameter;
    char buf[160];
    snprintf(buf, sizeof(buf),
             "{\"t\":\"image\",\"r\":[%.2f,%.2f,%.2f,%.2f],\"src\":[%.1f,%.1f,%.1f,%.1f],"
             "\"w\":%d,\"h\":%d,\"px\":\"%p\",\"unit\":%d,\"clip\":",
             dst.X, dst.Y, dst.Width, dst.Height, sx, sy, sw, sh, src->GetWidth(),
             src->GetHeight(), (const void*)src->Pixels(), unit);
    std::string json = buf;
    json += ClipJson() + "}";
    Rec::emit(json);
    return Ok;
}

}  // namespace Gdiplus
