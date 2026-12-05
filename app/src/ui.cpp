#include "ui.h"
#include "resources.h"

namespace ui {

Input In;

namespace {

struct Widget {
    int id = 0;
    gd::RectF rect;
    bool hover = false;
    bool held = false;      // mouse is down and started on this widget
    bool clicked = false;   // released on the widget it started on
};

std::vector<Widget> gWid;
int  gSeq = 0;
int  gPressedId = 0;        // widget that received the mouse-down
gd::RectF gPressedRect{};
int  gFocusId = 0;
int  gCaretId = 0;
bool gHand = false;
int  gHoverCursor = 0;

bool PointIn(const gd::RectF& r, gd::PointF p) {
    return p.X >= r.X && p.X <= r.X + r.Width && p.Y >= r.Y && p.Y <= r.Y + r.Height;
}

// Registers a widget for this frame and resolves its interaction state.
const Widget& Reg(const gd::RectF& r) {
    static Widget nullW;
    Widget w;
    w.id = ++gSeq;
    w.rect = r;
    w.hover = PointIn(r, In.mouse);
    if (w.hover) { gHand = true; }
    if (In.pressed && w.hover) { gPressedId = w.id; gPressedRect = r; }
    if (In.released) {
        if (gPressedId == w.id && w.hover) w.clicked = true;
    }
    w.held = (gPressedId == w.id) && In.down && w.hover;
    gWid.push_back(w);
    return gWid.back();
}

} // namespace

void BeginFrame() {
    gWid.clear();
    gSeq = 0;
    gHand = false;
}

void EndFrame() {
    if (In.released) { gPressedId = 0; gPressedRect = gd::RectF(); }
    // transient input is consumed by exactly one frame
    In.pressed = false;
    In.released = false;
    In.text.clear();
    In.key = 0;
    In.wheel = 0;
}

void SetCursorHand(bool on) { if (on) gHand = true; }
bool CursorIsHand() { return gHand; }
int  FocusedId() { return gFocusId; }
void RequestFocus(int id) { gFocusId = id; }
void ClearFocus() { gFocusId = 0; }

bool Hovered(const gd::RectF& r) {
    bool h = PointIn(r, In.mouse);
    if (h) gHand = true;
    return h;
}

bool Pressed(const gd::RectF& r) {
    bool p = PointIn(r, In.mouse) && In.down;
    if (p) gHand = true;
    return p;
}

bool Clicked(const gd::RectF& r) {
    const Widget& w = Reg(r);
    return w.clicked;
}

bool Focus(const gd::RectF& r, int id) {
    if (In.pressed && PointIn(r, In.mouse)) gFocusId = id;
    return gFocusId == id;
}

// ---------------------------------------------------------------------------
bool Button(gd::Graphics& g, const gd::RectF& r, const std::wstring& label, float px,
            bool primary, bool iconOnly, int icon) {
    const Widget& w = Reg(r);
    bool down = w.held;
    gd::Color tint = primary ? Th().accent : Th().surface;
    if (w.hover && !down)
        tint = primary ? Blend(Th().accent, Th().light, 0.10f) : Blend(Th().surface, Th().light, 0.30f);
    ConvexButton(g, r, std::min(r.Height / 2.0f, 22.0f), down, &tint);
    gd::Color tc = primary ? gd::Color(255, 250, 253, 252) : Th().text;
    if (iconOnly) {
        float s = std::min(22.0f, px);
        gd::RectF ir(r.X + (r.Width - s) / 2, r.Y + (r.Height - s) / 2, s, s);
        Icon(g, ir, icon, tc);
    } else if (icon != 0) {
        float tw = Measure(g, label, px).Width;
        float s = px * 1.15f;          // a touch bigger so the glyph reads as an icon
        float total = tw + s + 8;
        float sx = r.X + (r.Width - total) / 2;
        Icon(g, gd::RectF(sx, r.Y + (r.Height - s) / 2, s, s), icon, tc);
        Text(g, label, gd::RectF(sx + s + 8, r.Y, tw + 4, r.Height), px, tc, AlignCenter);
    } else {
        Text(g, label, r, px, tc, AlignCenter);
    }
    return w.clicked;
}

int Segmented(gd::Graphics& g, const gd::RectF& r, const std::vector<std::wstring>& labels,
              int selected, float px) {
    InsetPanel(g, r, r.Height / 2);
    int n = (int)labels.size();
    if (n == 0) return -1;
    float segW = (r.Width - 8) / n;
    int result = -1;
    for (int i = 0; i < n; i++) {
        gd::RectF cell(r.X + 4 + i * segW, r.Y + 4, segW, r.Height - 8);
        const Widget& w = Reg(cell);
        bool active = (i == selected);
        if (active) {
            gd::Color tint = Blend(Th().surface, Th().light, 0.55f);
            ConvexButton(g, cell, cell.Height / 2, false, &tint);
            gd::Color mark = Th().accent;
            gd::SolidBrush mb(mark);
            g.FillEllipse(&mb, gd::RectF(cell.X + cell.Width - 14, cell.Y + cell.Height / 2 - 2.5f,
                                         5, 5));
        } else if (w.hover) {
            gd::Color tint = Blend(Th().surface, Th().light, 0.2f);
            ConvexButton(g, cell, cell.Height / 2, false, &tint);
        }
        Text(g, labels[i], cell, px, active ? Th().text : Th().textSoft, AlignCenter);
        if (w.clicked) result = i;
    }
    return result;
}

bool Toggle(gd::Graphics& g, const gd::RectF& r, bool& value, const std::wstring& label, float px) {
    const Widget& w = Reg(r);
    bool clicked = w.clicked;
    if (clicked) value = !value;
    Text(g, label, gd::RectF(r.X, r.Y, r.Width - 66, r.Height), px, Th().text, AlignRight);
    gd::RectF track(r.X + r.Width - 58, r.Y + r.Height / 2 - 14, 58, 28);
    InsetPanel(g, track, 14);
    gd::Color on = Th().accent, off = Blend(Th().surface, Th().dark, 0.20f);
    gd::SolidBrush tr(value ? on : off);
    gd::GraphicsPath tp;
    RoundRect(tp, gd::RectF(track.X + 3, track.Y + 3, track.Width - 6, track.Height - 6), 11);
    gd::Region reg(&tp);
    g.SetClip(&reg);
    g.FillPath(&tr, &tp);
    g.ResetClip();
    float knobX = value ? track.X + track.Width - 26 : track.X + 3;
    gd::Color knob(255, 250, 252, 255);
    ConvexButton(g, gd::RectF(knobX, track.Y + 2, 23, 24), 11.5f, false, &knob);
    return clicked;
}

std::vector<std::wstring> Wrap(gd::Graphics& g, const std::wstring& text, float maxWidth,
                               float px) {
    std::vector<std::wstring> lines;
    std::wstring cur;
    size_t i = 0;
    while (i <= text.size()) {
        size_t sp = text.find(L' ', i);
        std::wstring word = text.substr(i, sp == std::wstring::npos ? std::wstring::npos : sp - i);
        std::wstring trial = cur.empty() ? word : cur + L" " + word;
        if (!cur.empty() && Measure(g, trial, px).Width > maxWidth) {
            lines.push_back(cur);
            cur = word;
        } else {
            cur = trial;
        }
        if (sp == std::wstring::npos) break;
        i = sp + 1;
    }
    if (!cur.empty()) lines.push_back(cur);
    return lines;
}

void Paragraph(gd::Graphics& g, const std::wstring& text, const gd::RectF& box, float px,
               const gd::Color& color, Align align, float lineGap) {
    std::vector<std::wstring> lines = Wrap(g, text, box.Width, px);
    float lh = px * (1.0f + lineGap);
    float blockH = lines.size() * lh;
    float y = box.Y + std::max(0.0f, (box.Height - blockH) / 2.0f);
    for (auto& ln : lines) {
        if (y + lh > box.Y + box.Height + 1) break;
        Text(g, ln, gd::RectF(box.X, y, box.Width, lh), px, color, align, true);
        y += lh;
    }
}

bool RadioRow(gd::Graphics& g, const gd::RectF& r, bool selected, const std::wstring& label,
              const std::wstring& note, float px) {
    const Widget& w = Reg(r);
    gd::Color tint = selected ? Blend(Th().surface, Th().accentSoft, 0.30f) : Th().surface;
    if (w.hover && !selected) tint = Blend(Th().surface, Th().light, 0.35f);
    ConvexButton(g, r, 16, false, &tint);
    gd::RectF dot(r.X + r.Width - 34, r.Y + r.Height / 2 - 9, 18, 18);
    InsetPanel(g, dot, 9);
    if (selected) {
        gd::SolidBrush b(Th().accent);
        g.FillEllipse(&b, gd::RectF(dot.X + 4, dot.Y + 4, 10, 10));
        gd::SolidBrush inner(gd::Color(255, 255, 255, 255));
        g.FillEllipse(&inner, gd::RectF(dot.X + 7.5f, dot.Y + 7.5f, 3, 3));
    }
    gd::RectF textBox(r.X + 18, r.Y, r.Width - 18 - 46, r.Height);
    if (note.empty()) {
        Text(g, label, textBox, px, selected ? Th().accentDark : Th().text, AlignRight);
    } else {
        Text(g, label, gd::RectF(textBox.X, r.Y + 5, textBox.Width, r.Height / 2 - 1), px,
             selected ? Th().accentDark : Th().text, AlignRight);
        Text(g, note, gd::RectF(textBox.X, r.Y + r.Height / 2 - 1, textBox.Width, r.Height / 2 - 6),
             px - 3, Th().textSoft, AlignRight);
    }
    return w.clicked;
}

bool Slider(gd::Graphics& g, const gd::RectF& r, int& value, int minV, int maxV) {
    gd::RectF track(r.X, r.Y + r.Height / 2 - 6, r.Width, 12);
    InsetPanel(g, track, 6);
    gd::RectF hitArea(r.X - 6, r.Y - 6, r.Width + 12, r.Height + 12);
    const Widget& w = Reg(hitArea);
    bool changed = false;
    if (w.held || (In.pressed && PointIn(hitArea, In.mouse))) {
        float nt = (In.mouse.X - track.X - 10) / std::max(1.0f, track.Width - 20);
        nt = std::max(0.0f, std::min(1.0f, nt));
        int nv = minV + (int)lround(nt * (maxV - minV));
        if (nv != value) { value = nv; changed = true; }
    }
    float t = (maxV == minV) ? 0 : (float)(value - minV) / (maxV - minV);
    float knobX = track.X + 10 + (track.Width - 20) * t;
    gd::SolidBrush fill(WithAlpha(Th().accent, 200));
    gd::GraphicsPath fp;
    RoundRect(fp, gd::RectF(track.X + 3, track.Y + 3, std::max(6.0f, knobX - track.X - 6),
                            track.Height - 6), 4);
    gd::Region reg(&fp);
    g.SetClip(&reg);
    g.FillPath(&fill, &fp);
    g.ResetClip();
    ConvexButton(g, gd::RectF(knobX - 11, track.Y + track.Height / 2 - 11, 22, 22), 11, w.held);
    return changed;
}

void Card(gd::Graphics& g, const gd::RectF& r, float radius, float intensity) {
    NeumorphicSurface(g, r, radius, true, nullptr, intensity);
}

void InsetPanel(gd::Graphics& g, const gd::RectF& r, float radius) {
    const Theme& t = Th();
    gd::GraphicsPath p;
    RoundRect(p, r, radius);
    gd::Region clip(&p);
    gd::GraphicsState st = g.Save();
    g.SetClip(&clip);
    gd::LinearGradientBrush grad(gd::PointF(r.X, r.Y), gd::PointF(r.X + r.Width, r.Y + r.Height),
                                 WithAlpha(Blend(t.surface, t.dark, 0.07f), 255),
                                 WithAlpha(Blend(t.surface, t.light, 0.62f), 255));
    g.FillPath(&grad, &p);
    for (int i = 0; i < 3; i++) {
        gd::SolidBrush sh(WithAlpha(t.dark, 44 - i * 9));
        g.FillRectangle(&sh, gd::RectF(r.X + radius * 0.4f, r.Y, r.Width - radius * 0.8f, 2.0f));
        gd::SolidBrush hl(WithAlpha(t.light, 120 - i * 18));
        g.FillRectangle(&hl, gd::RectF(r.X + radius * 0.4f, r.Y + r.Height - 2.0f,
                                      r.Width - radius * 0.8f, 2.0f));
    }
    g.Restore(st);
    gd::Pen rim(WithAlpha(t.light, 110), 1.0f);
    g.DrawPath(&rim, &p);
}

void Chip(gd::Graphics& g, const gd::RectF& r, const std::wstring& text, float px,
          const gd::Color& tint) {
    ConvexButton(g, r, r.Height / 2, false, &tint);
    Text(g, text, r, px, Th().text, AlignCenter);
}

void Divider(gd::Graphics& g, float x1, float x2, float y) {
    gd::Pen dark(WithAlpha(Th().dark, 110), 1.1f);
    gd::Pen light(WithAlpha(Th().light, 210), 1.1f);
    g.DrawLine(&dark, x1, y, x2, y);
    g.DrawLine(&light, x1, y + 1, x2, y + 1);
}

// ---------------------------------------------------------------------------
//  Vector icons (no external image resources needed)
// ---------------------------------------------------------------------------
void Icon(gd::Graphics& g, const gd::RectF& r, int which, const gd::Color& color, float weight) {
    gd::Pen pen(color, weight);
    pen.SetLineCap(gd::LineCapRound, gd::LineCapRound, gd::DashCapRound);
    pen.SetLineJoin(gd::LineJoinRound);
    gd::SolidBrush br(color);
    float cx = r.X + r.Width / 2, cy = r.Y + r.Height / 2;
    float s = std::min(r.Width, r.Height);
    switch (which) {
        case IcoAzan:
            g.DrawArc(&pen, cx - s * 0.20f, cy - s * 0.26f, s * 0.40f, s * 0.46f, 180, 180);
            g.DrawLine(&pen, cx - s * 0.20f, cy - s * 0.03f, cx - s * 0.20f, cy + s * 0.28f);
            g.DrawLine(&pen, cx + s * 0.20f, cy - s * 0.03f, cx + s * 0.20f, cy + s * 0.28f);
            g.DrawLine(&pen, cx - s * 0.34f, cy + s * 0.28f, cx + s * 0.34f, cy + s * 0.28f);
            g.DrawLine(&pen, cx - s * 0.36f, cy - s * 0.04f, cx - s * 0.36f, cy + s * 0.28f);
            g.DrawLine(&pen, cx + s * 0.36f, cy - s * 0.04f, cx + s * 0.36f, cy + s * 0.28f);
            g.DrawLine(&pen, cx, cy - s * 0.42f, cx, cy - s * 0.31f);
            break;
        case IcoCalendar:
            g.DrawRectangle(&pen, gd::RectF(cx - s * 0.32f, cy - s * 0.26f, s * 0.64f, s * 0.56f));
            g.DrawLine(&pen, cx - s * 0.32f, cy - s * 0.10f, cx + s * 0.32f, cy - s * 0.10f);
            g.DrawLine(&pen, cx - s * 0.16f, cy - s * 0.34f, cx - s * 0.16f, cy - s * 0.20f);
            g.DrawLine(&pen, cx + s * 0.16f, cy - s * 0.34f, cx + s * 0.16f, cy - s * 0.20f);
            g.FillEllipse(&br, gd::RectF(cx - s * 0.05f, cy + s * 0.06f, s * 0.10f, s * 0.10f));
            break;
        case IcoContacts:
            g.DrawRectangle(&pen, gd::RectF(cx - s * 0.26f, cy - s * 0.30f, s * 0.52f, s * 0.60f));
            g.FillEllipse(&br, gd::RectF(cx - s * 0.10f, cy - s * 0.17f, s * 0.20f, s * 0.20f));
            g.DrawArc(&pen, cx - s * 0.17f, cy + s * 0.03f, s * 0.34f, s * 0.28f, 180, 180);
            break;
        case IcoSettings:
            g.DrawEllipse(&pen, gd::RectF(cx - s * 0.11f, cy - s * 0.11f, s * 0.22f, s * 0.22f));
            for (int i = 0; i < 8; i++) {
                double a = i * 3.14159265 / 4;
                g.DrawLine(&pen, cx + (float)cos(a) * s * 0.19f, cy + (float)sin(a) * s * 0.19f,
                           cx + (float)cos(a) * s * 0.31f, cy + (float)sin(a) * s * 0.31f);
            }
            break;
        case IcoInfo:
            g.DrawEllipse(&pen, gd::RectF(cx - s * 0.31f, cy - s * 0.31f, s * 0.62f, s * 0.62f));
            g.FillEllipse(&br, gd::RectF(cx - 1.7f, cy - s * 0.17f, 3.4f, 3.4f));
            g.FillRectangle(&br, gd::RectF(cx - 1.4f, cy - s * 0.02f, 2.8f, s * 0.21f));
            break;
        case IcoMinus: g.DrawLine(&pen, cx - s * 0.24f, cy, cx + s * 0.24f, cy); break;
        case IcoPlus:
            g.DrawLine(&pen, cx - s * 0.24f, cy, cx + s * 0.24f, cy);
            g.DrawLine(&pen, cx, cy - s * 0.24f, cx, cy + s * 0.24f);
            break;
        case IcoClose:
            g.DrawLine(&pen, cx - s * 0.22f, cy - s * 0.22f, cx + s * 0.22f, cy + s * 0.22f);
            g.DrawLine(&pen, cx + s * 0.22f, cy - s * 0.22f, cx - s * 0.22f, cy + s * 0.22f);
            break;
        case IcoNext:
            g.DrawLine(&pen, cx + s * 0.14f, cy - s * 0.22f, cx - s * 0.14f, cy);
            g.DrawLine(&pen, cx - s * 0.14f, cy, cx + s * 0.14f, cy + s * 0.22f);
            break;
        case IcoPrev:
            g.DrawLine(&pen, cx - s * 0.14f, cy - s * 0.22f, cx + s * 0.14f, cy);
            g.DrawLine(&pen, cx + s * 0.14f, cy, cx - s * 0.14f, cy + s * 0.22f);
            break;
        case IcoPlay: {
            gd::PointF tri[3] = {gd::PointF(cx - s * 0.14f, cy - s * 0.22f), gd::PointF(cx + s * 0.24f, cy),
                                 gd::PointF(cx - s * 0.14f, cy + s * 0.22f)};
            g.FillPolygon(&br, tri, 3);
            break;
        }
        case IcoStop:
            g.FillRectangle(&br, gd::RectF(cx - s * 0.19f, cy - s * 0.19f, s * 0.38f, s * 0.38f));
            break;
        case IcoTrash:
            g.DrawRectangle(&pen, gd::RectF(cx - s * 0.16f, cy - s * 0.14f, s * 0.32f, s * 0.42f));
            g.DrawLine(&pen, cx - s * 0.24f, cy - s * 0.20f, cx + s * 0.24f, cy - s * 0.20f);
            g.DrawLine(&pen, cx - s * 0.07f, cy - s * 0.28f, cx + s * 0.07f, cy - s * 0.28f);
            break;
        case IcoEdit:
            g.DrawLine(&pen, cx - s * 0.22f, cy + s * 0.22f, cx + s * 0.16f, cy - s * 0.16f);
            g.DrawLine(&pen, cx + s * 0.10f, cy - s * 0.24f, cx + s * 0.24f, cy - s * 0.10f);
            g.DrawLine(&pen, cx - s * 0.22f, cy + s * 0.22f, cx - s * 0.09f, cy + s * 0.20f);
            break;
        case IcoSearch:
            g.DrawEllipse(&pen, gd::RectF(cx - s * 0.27f, cy - s * 0.27f, s * 0.38f, s * 0.38f));
            g.DrawLine(&pen, cx + s * 0.05f, cy + s * 0.05f, cx + s * 0.27f, cy + s * 0.27f);
            break;
        case IcoSpeaker:
            g.FillRectangle(&br, gd::RectF(cx - s * 0.30f, cy - s * 0.09f, s * 0.10f, s * 0.18f));
            {
                gd::PointF tri[3] = {gd::PointF(cx - s * 0.22f, cy - s * 0.09f),
                                     gd::PointF(cx - s * 0.22f, cy + s * 0.09f),
                                     gd::PointF(cx - s * 0.04f, cy + s * 0.22f)};
                gd::PointF tri2[3] = {gd::PointF(cx - s * 0.22f, cy - s * 0.09f),
                                      gd::PointF(cx - s * 0.04f, cy - s * 0.22f),
                                      gd::PointF(cx - s * 0.04f, cy + s * 0.22f)};
                g.FillPolygon(&br, tri, 3);
                g.FillPolygon(&br, tri2, 3);
            }
            g.DrawArc(&pen, cx - s * 0.02f, cy - s * 0.16f, s * 0.30f, s * 0.32f, -55, 110);
            g.DrawArc(&pen, cx - s * 0.02f, cy - s * 0.27f, s * 0.46f, s * 0.54f, -50, 100);
            break;
        case IcoMoon: {
            gd::GraphicsPath p;
            p.AddEllipse(gd::RectF(cx - s * 0.28f, cy - s * 0.28f, s * 0.56f, s * 0.56f));
            gd::Region reg(&p);
            gd::GraphicsPath cut;
            cut.AddEllipse(gd::RectF(cx - s * 0.12f, cy - s * 0.34f, s * 0.56f, s * 0.56f));
            gd::Region cutReg(&cut);
            reg.Exclude(&cutReg);
            g.FillRegion(&br, &reg);
            break;
        }
        case IcoSun:
            g.DrawEllipse(&pen, gd::RectF(cx - s * 0.15f, cy - s * 0.15f, s * 0.30f, s * 0.30f));
            for (int i = 0; i < 8; i++) {
                double a = i * 3.14159265 / 4;
                g.DrawLine(&pen, cx + (float)cos(a) * s * 0.23f, cy + (float)sin(a) * s * 0.23f,
                           cx + (float)cos(a) * s * 0.32f, cy + (float)sin(a) * s * 0.32f);
            }
            break;
        case IcoCheck:
            g.DrawLine(&pen, cx - s * 0.22f, cy + s * 0.01f, cx - s * 0.06f, cy + s * 0.18f);
            g.DrawLine(&pen, cx - s * 0.06f, cy + s * 0.18f, cx + s * 0.24f, cy - s * 0.18f);
            break;
        case IcoClock:
            g.DrawEllipse(&pen, gd::RectF(cx - s * 0.29f, cy - s * 0.29f, s * 0.58f, s * 0.58f));
            g.DrawLine(&pen, cx, cy - s * 0.16f, cx, cy);
            g.DrawLine(&pen, cx, cy, cx + s * 0.15f, cy + s * 0.07f);
            break;
        case IcoStar: {
            std::vector<gd::PointF> pts;
            for (int i = 0; i < 10; i++) {
                double a = -3.14159265 / 2 + i * 3.14159265 / 5;
                float rr = (i % 2 == 0) ? s * 0.31f : s * 0.13f;
                pts.push_back(gd::PointF(cx + (float)cos(a) * rr, cy + (float)sin(a) * rr));
            }
            g.FillPolygon(&br, pts.data(), (INT)pts.size());
            break;
        }
        case IcoPhone:
            g.DrawArc(&pen, cx - s * 0.29f, cy - s * 0.29f, s * 0.58f, s * 0.58f, 115, 300);
            g.FillEllipse(&br, gd::RectF(cx - s * 0.31f, cy - s * 0.29f, s * 0.15f, s * 0.15f));
            g.FillEllipse(&br, gd::RectF(cx + s * 0.16f, cy + s * 0.14f, s * 0.15f, s * 0.15f));
            break;
        case IcoMenu:
            for (int i = -1; i <= 1; i++)
                g.DrawLine(&pen, cx - s * 0.24f, cy + i * s * 0.15f, cx + s * 0.24f,
                           cy + i * s * 0.15f);
            break;
        case IcoLocation:
            g.DrawArc(&pen, cx - s * 0.21f, cy - s * 0.29f, s * 0.42f, s * 0.42f, 150, 240);
            g.DrawLine(&pen, cx - s * 0.16f, cy + s * 0.01f, cx, cy + s * 0.28f);
            g.DrawLine(&pen, cx + s * 0.16f, cy + s * 0.01f, cx, cy + s * 0.28f);
            g.FillEllipse(&br, gd::RectF(cx - s * 0.05f, cy - s * 0.15f, s * 0.10f, s * 0.10f));
            break;
        case IcoBell:
            g.DrawArc(&pen, cx - s * 0.23f, cy - s * 0.26f, s * 0.46f, s * 0.46f, 180, 180);
            g.DrawLine(&pen, cx - s * 0.23f, cy + s * 0.00f, cx - s * 0.23f, cy + s * 0.15f);
            g.DrawLine(&pen, cx + s * 0.23f, cy + s * 0.00f, cx + s * 0.23f, cy + s * 0.15f);
            g.DrawLine(&pen, cx - s * 0.28f, cy + s * 0.15f, cx + s * 0.28f, cy + s * 0.15f);
            g.FillEllipse(&br, gd::RectF(cx - s * 0.05f, cy + s * 0.21f, s * 0.10f, s * 0.09f));
            break;
        default: break;
    }
}

// ---------------------------------------------------------------------------
//  Text input
// ---------------------------------------------------------------------------
bool TextField(gd::Graphics& g, const gd::RectF& r, std::wstring& value,
               const std::wstring& placeholder, int id, float px, bool multiline, bool center) {
    bool focused = Focus(r, id);
    bool hover = PointIn(r, In.mouse);
    if (hover) SetCursorHand(true);
    InsetPanel(g, r, 14);
    if (focused) {
        gd::GraphicsPath p;
        RoundRect(p, r, 14);
        gd::Pen pen(Th().accent, 1.6f);
        g.DrawPath(&pen, &p);
    }
    if (focused && !In.text.empty()) value += In.text;
    if (focused && In.key == VK_BACK && !value.empty()) value.pop_back();
    gd::RectF inner(r.X + 16, r.Y, r.Width - 32, r.Height);
    if (value.empty())
        Text(g, placeholder, inner, px - 1, WithAlpha(Th().textSoft, 165),
             center ? AlignCenter : AlignRight);
    else
        Text(g, value, inner, px, Th().text, center ? AlignCenter : AlignRight);
    if (focused) {
        std::wstring shown = value + L" |";
        gd::RectF m = Measure(g, shown, px);
        float cx = center ? r.X + (r.Width - m.Width) / 2 : r.X + r.Width - 16 - m.Width + 2;
        gd::SolidBrush b(Th().accent);
        g.FillRectangle(&b, gd::RectF(cx, r.Y + r.Height * 0.28f, 2.0f, r.Height * 0.44f));
    }
    return focused;
}

void Field(gd::Graphics& g, const gd::RectF& r, const std::wstring& value, float px, bool center,
           const gd::Color* textColor) {
    InsetPanel(g, r, 14);
    Text(g, value, gd::RectF(r.X + 16, r.Y, r.Width - 32, r.Height), px,
         textColor ? *textColor : Th().text, center ? AlignCenter : AlignRight);
}

void Scrollbar(gd::Graphics& g, const gd::RectF& track, float contentHeight, float& scroll) {
    if (contentHeight <= track.Height) { scroll = 0; return; }
    float maxScroll = contentHeight - track.Height;
    if (In.wheel && PointIn(gd::RectF(track.X - 500, track.Y, track.Width + 500, track.Height),
                            In.mouse))
        scroll -= In.wheel * 70.0f;
    scroll = std::max(0.0f, std::min(maxScroll, scroll));
    InsetPanel(g, track, track.Width / 2);
    float thumbH = std::max(38.0f, track.Height * (track.Height / contentHeight));
    float t = maxScroll > 0 ? scroll / maxScroll : 0;
    float thumbY = track.Y + (track.Height - thumbH) * t;
    ConvexButton(g, gd::RectF(track.X + 2, thumbY, track.Width - 4, thumbH),
                 (track.Width - 4) / 2, false);
}

// ---------------------------------------------------------------------------
//  Brand mark: deep teal arch, golden dome and minarets, crescent, speaker.
//  Everything is proportional to r, so one routine serves the 76px About avatar
//  as well as the large logo on the About page.
// ---------------------------------------------------------------------------

// ---------------------------------------------------------------------------
//  Illustrative icons - one sheet of 128x128 tiles (round 3 icons8 artwork plus
//  the round 4 uploads), embedded as IDA_ICONS3D.  Windows decodes the PNG
//  through a GDI+ stream; the offline preview build feeds the same pixels as a
//  32bpp bitmap, so both render identically.
// ---------------------------------------------------------------------------
#ifdef AZAN_PREVIEW
#include "../res/icons/ui-icons.rgba.h"   // same pixels as the PNG resource
#define PIXEL_FORMAT_ARGB 0x0026200A
#else
#define PIXEL_FORMAT_ARGB PixelFormat32bppARGB
#endif

namespace {
enum { kIconTile = 128, kIconCount = IlluCount };

#ifndef AZAN_PREVIEW

unsigned char* ReadResourceBytes(int id, DWORD* sizeOut) {
    if (!sizeOut) return nullptr;
    *sizeOut = 0;
    HRSRC hres = FindResourceW(nullptr, MAKEINTRESOURCEW(id), RT_RCDATA);
    if (!hres) return nullptr;
    HGLOBAL mem = LoadResource(nullptr, hres);
    DWORD size = SizeofResource(nullptr, hres);
    if (!mem || size == 0) return nullptr;
    void* data = LockResource(mem);
    if (!data) return nullptr;
    *sizeOut = size;
    return (unsigned char*)data;
}
#endif  // !AZAN_PREVIEW

gd::Bitmap* gIconSheet = nullptr;
bool gIconSheetTried = false;

gd::Bitmap* LoadIconSheet() {
    if (gIconSheetTried) return gIconSheet;
    gIconSheetTried = true;
#ifdef AZAN_PREVIEW
    // the preview build carries the pixels as a static array (no PNG decoder)
    gIconSheet = new gd::Bitmap(kIconTile * kIconCount, kIconTile, kIconTile * 4,
                                PIXEL_FORMAT_ARGB,
                                const_cast<unsigned char*>(kIconSheetRGBA));
#else
    DWORD size = 0;
    unsigned char* bytes = ReadResourceBytes(IDA_ICONS3D, &size);
    if (!bytes || size == 0) return nullptr;
    HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, size);
    if (!mem) return nullptr;
    void* dst = GlobalLock(mem);
    if (!dst) { GlobalFree(mem); return nullptr; }
    memcpy(dst, bytes, size);
    GlobalUnlock(mem);
    IStream* stream = nullptr;
    if (CreateStreamOnHGlobal(mem, TRUE, &stream) == S_OK && stream) {
        gIconSheet = gd::Bitmap::FromStream(stream);
        stream->Release();
    } else {
        GlobalFree(mem);
    }
#endif
    if (gIconSheet && gIconSheet->GetLastStatus() != gd::Ok) {
        delete gIconSheet;
        gIconSheet = nullptr;
    }
    return gIconSheet;
}
}  // namespace

void IlluIcon(gd::Graphics& g, const gd::RectF& r, int which) {
    if (which < 0 || which >= IlluCount) which = 0;
    gd::Bitmap* sheet = LoadIconSheet();
    float side = std::min(r.Width, r.Height);
    float x = r.X + (r.Width - side) / 2.0f;
    float y = r.Y + (r.Height - side) / 2.0f;
    if (sheet) {
        g.DrawImage(sheet, gd::RectF(x, y, side, side), which * kIconTile, 0, kIconTile,
                    kIconTile, gd::UnitPixel);
        return;
    }
    // Fallback (resources missing): a soft sugar-coloured disc so the layout
    // keeps its shape instead of showing a hole.
    gd::Color tints[IlluCount] = {
        gd::Color(255, 236, 138, 172), gd::Color(255, 105, 190, 240),
        gd::Color(255, 200, 160, 120), gd::Color(255, 158, 162, 172),
        gd::Color(255, 226, 210, 176), gd::Color(255, 140, 96, 60),
        gd::Color(255, 120, 190, 200), gd::Color(255, 30, 120, 108),
        gd::Color(255, 250, 208, 140), gd::Color(255, 248, 206, 120),
        gd::Color(255, 226, 150, 130)};
    gd::SolidBrush b(tints[which]);
    g.FillEllipse(&b, gd::RectF(x + side * 0.1f, y + side * 0.1f, side * 0.8f, side * 0.8f));
}

void AppLogo(gd::Graphics& g, const gd::RectF& r) { IlluIcon(g, r, IlluLogo); }

void BrandMark(gd::Graphics& g, const gd::RectF& r, float radius) {
    float s = std::min(r.Width, r.Height);
    float cx = r.X + r.Width / 2, cy = r.Y + r.Height / 2;

    gd::SolidBrush sky(gd::Color(255, 12, 61, 74));
    gd::SolidBrush gold(gd::Color(255, 233, 183, 58));
    gd::SolidBrush goldDeep(gd::Color(255, 197, 141, 32));
    gd::SolidBrush cream(gd::Color(255, 253, 244, 214));
    gd::SolidBrush teal(gd::Color(255, 16, 92, 100));

    // arch background
    g.FillEllipse(&sky, gd::RectF(cx - s * 0.50f, cy - s * 0.50f, s, s));
    g.FillRectangle(&sky, gd::RectF(cx - s * 0.50f, cy - s * 0.10f, s, s * 0.60f));

    // crescent: a gold disc with the sky colour punching a bite out of it
    g.FillEllipse(&gold, gd::RectF(cx - s * 0.16f, cy - s * 0.36f, s * 0.26f, s * 0.26f));
    g.FillEllipse(&sky, gd::RectF(cx - s * 0.09f, cy - s * 0.35f, s * 0.24f, s * 0.24f));

    // dome
    g.FillEllipse(&gold, gd::RectF(cx - s * 0.20f, cy - s * 0.06f, s * 0.40f, s * 0.34f));
    g.FillRectangle(&goldDeep, gd::RectF(cx - s * 0.20f, cy + s * 0.06f, s * 0.40f, s * 0.16f));
    // finial
    g.FillEllipse(&gold, gd::RectF(cx - s * 0.018f, cy - s * 0.15f, s * 0.036f, s * 0.036f));

    // minarets
    for (int side = -1; side <= 1; side += 2) {
        float mx = cx + side * s * 0.34f;
        g.FillRectangle(&gold, gd::RectF(mx - s * 0.035f, cy - s * 0.16f, s * 0.07f, s * 0.40f));
        g.FillEllipse(&gold, gd::RectF(mx - s * 0.05f, cy - s * 0.22f, s * 0.10f, s * 0.10f));
    }

    // speaker: body + cone
    g.FillRectangle(&cream, gd::RectF(cx - s * 0.26f, cy + s * 0.16f, s * 0.13f, s * 0.13f));
    gd::PointF cone[3] = {gd::PointF(cx - s * 0.13f, cy + s * 0.14f),
                          gd::PointF(cx + s * 0.02f, cy + s * 0.04f),
                          gd::PointF(cx + s * 0.02f, cy + s * 0.41f)};
    g.FillPolygon(&cream, cone, 3);

    // sound waves
    gd::Pen wave(gd::Color(255, 253, 244, 214), std::max(1.5f, s * 0.035f));
    wave.SetLineCap(gd::LineCapRound, gd::LineCapRound, gd::DashCapRound);
    for (int i = 0; i < 2; i++) {
        float w = s * (0.16f + i * 0.12f);
        g.DrawArc(&wave, cx + s * 0.04f, cy + s * 0.22f - w / 2, w, w, -55, 110);
    }
    (void)radius;
    (void)teal;
}

} // namespace ui
