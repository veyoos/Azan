// Immediate-mode neumorphic widget toolkit drawn with GDI+.
#pragma once
#include "theme.h"

struct AppState;

namespace ui {

struct Input {
    gd::PointF mouse{-1, -1};
    bool  down = false;          // left button currently held
    bool  pressed = false;       // went down in this frame
    bool  released = false;      // went up in this frame
    int   wheel = 0;
    std::wstring text;           // typed characters this frame
    int   key = 0;               // WM_KEYDOWN key code this frame
};

extern Input In;

// per-frame bookkeeping -----------------------------------------------------
void  BeginFrame();
void  EndFrame();
void  SetCursorHand(bool on);
bool  CursorIsHand();

bool  Clicked(const gd::RectF& r);             // full click (down then up inside)
bool  Pressed(const gd::RectF& r);             // is held down
bool  Hovered(const gd::RectF& r);
bool  Focus(const gd::RectF& r, int id);       // keyboard focus handling
void  RequestFocus(int id);
int   FocusedId();
void  ClearFocus();

// controls -----------------------------------------------------------------
// Elevated pill / rounded button.  Returns true when clicked.
bool Button(gd::Graphics& g, const gd::RectF& r, const std::wstring& label, float px,
            bool primary = false, bool pressed = false, int icon = 0);
bool Toggle(gd::Graphics& g, const gd::RectF& r, bool& value, const std::wstring& label,
            float px = 16);
bool RadioRow(gd::Graphics& g, const gd::RectF& r, bool selected, const std::wstring& label,
              const std::wstring& note, float px = 15);
// Word-wrapped paragraph (Persian aware).
void Paragraph(gd::Graphics& g, const std::wstring& text, const gd::RectF& box, float px,
               const gd::Color& color, Align align = AlignRight, float lineGap = 0.55f);
// Greedy word wrap with the app's own measure; returns the lines.
std::vector<std::wstring> Wrap(gd::Graphics& g, const std::wstring& text, float maxWidth,
                               float px);
// Neumorphic segmented control; returns the newly clicked index or -1.
int  Segmented(gd::Graphics& g, const gd::RectF& r, const std::vector<std::wstring>& labels,
               int selected, float px = 14);
bool Slider(gd::Graphics& g, const gd::RectF& r, int& value, int minV, int maxV);
void Card(gd::Graphics& g, const gd::RectF& r, float radius = 24, float intensity = 1.0f);
void InsetPanel(gd::Graphics& g, const gd::RectF& r, float radius = 18);
void Chip(gd::Graphics& g, const gd::RectF& r, const std::wstring& text, float px,
          const gd::Color& tint);
void Icon(gd::Graphics& g, const gd::RectF& r, int which, const gd::Color& color, float weight = 2.0f);
void Divider(gd::Graphics& g, float x1, float x2, float y);

// text field bound to a std::wstring (returns true while it has focus)
bool TextField(gd::Graphics& g, const gd::RectF& r, std::wstring& value, const std::wstring& placeholder,
               int id, float px = 16, bool multiline = false, bool center = false);
// read-only single line display (no caret)
void Field(gd::Graphics& g, const gd::RectF& r, const std::wstring& value, float px = 16,
           bool center = false, const gd::Color* textColor = nullptr);

// scroll helper: draw a thin neumorphic scrollbar and return the visible range
void Scrollbar(gd::Graphics& g, const gd::RectF& track, float contentHeight, float& scroll);

// Application brand mark (the mosque/moon/speaker artwork, drawn with primitives
// so it renders identically on every machine and in the offline preview).
void BrandMark(gd::Graphics& g, const gd::RectF& r, float radius);

// Illustrative icons, all packed in one 128px-tall sheet (tools/gen_icon_sheet.py):
// 0 home, 1 calendar, 2 praying person, 3 settings, 4 mosque, 5 Quran,
// 6 phone book, 7 the app logo, 8 dawn, 9 noon, 10 sunset.
enum Illu {
    IlluHome = 0, IlluCalendar, IlluPray, IlluSettings, IlluMosque, IlluQuran, IlluContacts,
    IlluLogo, IlluMorning, IlluNoon, IlluSunset,
    IlluCount
};
void IlluIcon(gd::Graphics& g, const gd::RectF& r, int which);

// The application logo (the uploaded artwork), used in the title bar and on the
// About page.
void AppLogo(gd::Graphics& g, const gd::RectF& r);

// Icon ids used above
enum Ico {
    IcoAzan = 1, IcoCalendar, IcoContacts, IcoSettings, IcoInfo, IcoMinus, IcoClose,
    IcoNext, IcoPrev, IcoPlay, IcoStop, IcoPlus, IcoTrash, IcoEdit, IcoSearch, IcoSpeaker,
    IcoMoon, IcoSun, IcoCheck, IcoClock, IcoStar, IcoPhone, IcoMenu, IcoLocation, IcoBell,
};

} // namespace ui
