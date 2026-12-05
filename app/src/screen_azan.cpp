#include "app.h"
#include <commdlg.h>
#include "audio.h"

namespace {

// مؤذن‌ها: نام نمایشی و فایل همراه برنامه
struct Muezzin { const wchar_t* name; const wchar_t* file; const wchar_t* note; };
const Muezzin kMuezzins[] = {
    // first = the default muezzin (see kDefaultAzanRes in main.cpp)
    {L"مهدی یراحی", L"azan/Mehdi-Yarrahi.mp3", L"اذان کامل با صدای مهدی یراحی (پیش‌فرض)"},
    {L"حسن رضائیان", L"azan/Hasan-Rezaeiyan.mp3", L"اذان کامل با صدای حسن رضائیان"},
    {L"کریم منصوری", L"azan/Karim-Mansori.mp3", L"اذان کامل با صدای کریم منصوری"},
};
const int kMuezzinCount = 3;

// Built-in sounds ship next to the exe, but an installed copy may be read-only,
// so an extracted copy in the user data folder wins when it exists.
std::wstring AssetPath(const wchar_t* rel) {
    std::wstring name = rel;
    if (name.rfind(L"azan/", 0) == 0) name = name.substr(5);
    std::wstring inData = util::JoinPath(util::JoinPath(util::DataDir(), L"azans"), name);
    if (util::FileExists(inData)) return inData;
    std::wstring inExe = util::JoinPath(util::JoinPath(util::ExeDir(), L"assets"), rel);
    if (util::FileExists(inExe)) return inExe;
    return inData;
}

std::wstring FileDisplayName(const std::wstring& full) {
    size_t p = full.find_last_of(L"\\/");
    return p == std::wstring::npos ? full : full.substr(p + 1);
}

int FindMuezzinIndex(const std::wstring& file) {
    if (file.empty()) return -1;
    std::wstring name = FileDisplayName(file);
    std::wstring stem = name;
    size_t dot = stem.find_last_of(L'.');
    if (dot != std::wstring::npos) stem = stem.substr(0, dot);
    for (int i = 0; i < kMuezzinCount; i++) {
        std::wstring mf = kMuezzins[i].file;
        if (mf == name) return i;
        size_t mdot = mf.find_last_of(L'.');
        if (mdot != std::wstring::npos && mf.substr(0, mdot) == stem) return i;
    }
    return -1;
}

void BrowseFile(AppState& a) {
    wchar_t path[MAX_PATH * 2] = {0};
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = a.hwnd;
    ofn.lpstrFile = path;
    ofn.nMaxFile = MAX_PATH * 2;
    ofn.lpstrFilter = L"فایل صوتی (*.mp3;*.wav)\0*.mp3;*.wav\0همه فایل‌ها (*.*)\0*.*\0";
    ofn.lpstrTitle = L"انتخاب فایل اذان";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (!GetOpenFileNameW(&ofn)) return;
    std::wstring src(path);
    std::wstring dest = util::JoinPath(util::JoinPath(util::DataDir(), L"azans"),
                                       FileDisplayName(src));
    if (util::CopyFileTo(src, dest) || _wcsicmp(src.c_str(), dest.c_str()) == 0) {
        Cfg().azanFile[a.azanSlot] = dest;
        SaveSettings();
        a.Toast(L"فایل اذان انتخاب شد: " + FileDisplayName(dest));
    } else {
        Cfg().azanFile[a.azanSlot] = src;
        SaveSettings();
        a.Toast(L"فایل اذان انتخاب شد");
    }
    a.needRepaint = true;
}

void DrawSlotCard(gd::Graphics& g, const gd::RectF& r, int slot) {
    AppState& a = App();
    bool active = (a.azanSlot == slot);
    bool on = Cfg().azanEnabled[slot];
    bool hover = ui::Hovered(r);
    gd::Color tint = active ? ui::Blend(Th().surface, Th().accentSoft, 0.34f)
                            : (hover ? ui::Blend(Th().surface, Th().light, 0.28f) : Th().surface);
    ui::ConvexButton(g, r, a.S(18), active, &tint);

    // the uploaded artwork of each slot: dawn, noon and sunset
    float ico = a.S(38);
    gd::RectF ic(r.X + a.S(12), r.Y + a.S(10), ico, ico);
    static const int kSlotIcon[3] = {ui::IlluMorning, ui::IlluNoon, ui::IlluSunset};
    ui::IlluIcon(g, ic, kSlotIcon[slot < 0 ? 0 : (slot > 2 ? 2 : slot)]);
    gd::Color titleColor = Th().text;
    if (active) titleColor = Th().darkMode ? gd::Color(245, 236, 250, 246) : Th().accentDark;
    ui::Text(g, SlotName(slot), gd::RectF(ic.X + ico + a.S(6), r.Y + a.S(10),
                                          r.Width - ico - a.S(26), a.S(26)),
             a.S(15), titleColor, ui::AlignRight);

    PrayerTimes t = TodayTimes();
    int pi = SlotPrayerIndex(slot);
    // on a tinted (accent) card in the dark theme a soft grey would disappear
    gd::Color soft = (active && Th().darkMode) ? gd::Color(235, 226, 244, 240) : Th().textSoft;
    ui::Text(g, L"ساعت " + t.Text(pi), gd::RectF(r.X + a.S(14), r.Y + r.Height - a.S(58),
                                                 r.Width - a.S(28), a.S(22)),
             a.S(13), soft, ui::AlignRight);

    // on/off pill
    gd::RectF pill(r.X + a.S(14), r.Y + r.Height - a.S(32), r.Width - a.S(28), a.S(22));
    ui::InsetPanel(g, pill, a.S(11));
    gd::Color pillText = on ? Th().accentDark : Th().textSoft;
    if (active && Th().darkMode) pillText = gd::Color(240, 230, 246, 242);
    ui::Text(g, on ? L"پخش خودکار فعال" : L"پخش خودکار غیرفعال",
             gd::RectF(pill.X + a.S(4), pill.Y, pill.Width - a.S(8), pill.Height), a.S(11),
             pillText, ui::AlignCenter);

    if (ui::Clicked(r)) {
        a.azanSlot = slot;
        a.needRepaint = true;
    }
}

void DrawMuezzinList(gd::Graphics& g, const gd::RectF& r) {
    AppState& a = App();
    ui::Card(g, r, a.S(24));
    int slot = a.azanSlot;
    float x = r.X + a.S(18);
    float w = r.Width - a.S(36);
    float y = r.Y + a.S(14);
    DrawSectionTitle(g, gd::RectF(x, y, w, a.S(40)), L"اذان‌گو", L"صدای پخش این نوبت",
                     100 + ui::IlluPray);
    y += a.S(52);
    int current = FindMuezzinIndex(Cfg().azanFile[slot]);
    int rows = kMuezzinCount + 1;
    float avail = r.Y + r.Height - a.S(16) - y;
    // a little more room per row: a file name or a long muezzin note needs it
    float rowH = std::min(a.S(64), avail / rows);
    for (int i = 0; i < rows; i++) {
        gd::RectF row(x, y + i * rowH, w, rowH - a.S(6));
        bool selected = (i == current);
        std::wstring label, note;
        // a long note (a file name, for instance) is wrapped and, if it does not
        // fit on one line, moved into the empty space of the card: the note used
        // to be drawn at a fixed offset and its tail landed on the label.
        std::vector<std::wstring> noteLines;
        if (i < kMuezzinCount) {
            label = kMuezzins[i].name;
            note = kMuezzins[i].note;
        } else {
            label = L"فایل دلخواه از رایانه";
            note = Cfg().azanFile[slot].empty() || current >= 0
                       ? L"یک فایل MP3 یا WAV انتخاب کنید"
                       : L"فایل فعلی: " + FileDisplayName(Cfg().azanFile[slot]);
        }
        float noteW = row.Width - 18 - 46;
        noteLines = ui::Wrap(g, note, noteW, a.S(10));
        bool stacked = (noteLines.size() > 1 &&
                        (row.Height < a.S(58) || ui::Measure(g, note, a.S(10)).Width > noteW));
        if (stacked) {
            // draw the label alone, then the wrapped note underneath it
            ui::RadioRow(g, row, selected, label, L"", a.S(13));
            float ny = row.Y + row.Height * 0.52f;
            for (size_t li = 0; li < noteLines.size() && li < 2; li++) {
                ui::Text(g, noteLines[li],
                         gd::RectF(row.X + a.S(18), ny, noteW, a.S(14)), a.S(10),
                         Th().textSoft, ui::AlignRight);
                ny += a.S(13);
            }
            if (ui::Clicked(row)) {
                if (i < kMuezzinCount) {
                    Cfg().azanFile[slot] = AssetPath(kMuezzins[i].file);
                    SaveSettings();
                    a.Toast(L"اذان‌گو انتخاب شد: " + std::wstring(kMuezzins[i].name));
                    if (Cfg().playTestOnSelect) PlayAzanSlot(slot);
                } else {
                    BrowseFile(a);
                }
                a.needRepaint = true;
            }
            continue;
        }
        if (ui::RadioRow(g, row, selected, label, note, a.S(13))) {
            if (i < kMuezzinCount) {
                Cfg().azanFile[slot] = AssetPath(kMuezzins[i].file);
                SaveSettings();
                a.Toast(L"اذان‌گو انتخاب شد: " + std::wstring(kMuezzins[i].name));
                if (Cfg().playTestOnSelect) PlayAzanSlot(slot);
            } else {
                BrowseFile(a);
            }
            a.needRepaint = true;
        }
    }
}

void DrawEditorSettings(gd::Graphics& g, const gd::RectF& r) {
    AppState& a = App();
    ui::Card(g, r, a.S(24));
    int slot = a.azanSlot;
    float x = r.X + a.S(18);
    float w = r.Width - a.S(36);
    float y = r.Y + a.S(14);

    DrawSectionTitle(g, gd::RectF(x, y, w, a.S(40)), SlotName(slot), L"پخش خودکار این نوبت",
                     100 + ui::IlluPray);
    y += a.S(54);

    if (ui::Toggle(g, gd::RectF(x, y, w, a.S(34)), Cfg().azanEnabled[slot],
                   L"پخش خودکار اذان", a.S(14)))
        SaveSettings();
    y += a.S(44);

    ui::Icon(g, gd::RectF(x + w - a.S(20), y + a.S(6), a.S(18), a.S(18)), ui::IcoSpeaker,
             Th().textSoft);
    ui::Text(g, L"میزان صدا", gd::RectF(x + w - a.S(104), y, a.S(80), a.S(30)), a.S(12),
             Th().textSoft, ui::AlignRight);
    gd::RectF slider(x + a.S(48), y, w - a.S(158), a.S(30));
    if (ui::Slider(g, slider, Cfg().volume, 0, 100)) {
        audio::SetVolume(Cfg().volume);
        SaveSettings();
    }
    ui::Text(g, util::FaDigits(Cfg().volume) + L"%", gd::RectF(x, y, a.S(44), a.S(30)), a.S(12),
             Th().text, ui::AlignRight);
    y += a.S(40);

    if (ui::Toggle(g, gd::RectF(x, y, w, a.S(32)), Cfg().playTestOnSelect,
                   L"پخش آزمایشی هنگام انتخاب", a.S(12)))
        SaveSettings();
    y += a.S(38);
    if (ui::Toggle(g, gd::RectF(x, y, w, a.S(32)), Cfg().showAzanPopup,
                   L"اعلان تصویری هنگام اذان", a.S(12)))
        SaveSettings();
    y += a.S(38);
    if (ui::Toggle(g, gd::RectF(x, y, w, a.S(32)), Cfg().preReminder,
                   L"یادآوری پیش از اذان", a.S(12)))
        SaveSettings();
    y += a.S(38);

    // minutes before the azan, with a small stepper
    {
        float sy = y;
        ui::Text(g, L"چند دقیقه قبل", gd::RectF(x, sy, w - a.S(120), a.S(30)), a.S(12),
                 Th().textSoft, ui::AlignRight);
        float bw2 = a.S(30);
        if (ui::Button(g, gd::RectF(x + bw2 + a.S(46), sy + a.S(2), bw2, a.S(26)), L"+", a.S(13)))
            { if (Cfg().preReminderMin < 60) { Cfg().preReminderMin++; SaveSettings(); } }
        if (ui::Button(g, gd::RectF(x, sy + a.S(2), bw2, a.S(26)), L"-", a.S(13)))
            { if (Cfg().preReminderMin > 1) { Cfg().preReminderMin--; SaveSettings(); } }
        ui::Text(g, util::FaDigits(Cfg().preReminderMin) + L" دقیقه",
                 gd::RectF(x + bw2 + a.S(4), sy, a.S(40), a.S(30)), a.S(12), Th().text);
    }
    y += a.S(38);
    if (ui::Toggle(g, gd::RectF(x, y, w, a.S(32)), Cfg().playSalavat,
                   L"پخش صلوات در یادآوری", a.S(12)))
        SaveSettings();
    y += a.S(46);

    float bw = (w - a.S(10)) / 2;
    float by = r.Y + r.Height - a.S(54);
    if (ui::Button(g, gd::RectF(x + w - bw, by, bw, a.S(42)), L"پیش‌نمایش", a.S(13), true, false,
                   ui::IcoPlay)) {
        if (Cfg().azanFile[slot].empty()) a.Toast(L"ابتدا یک اذان‌گو انتخاب کنید");
        else PlayAzanSlot(slot);
    }
    if (ui::Button(g, gd::RectF(x, by, bw, a.S(42)), L"توقف", a.S(13), false, false, ui::IcoStop))
        StopAzan();
}

void DrawSchedule(gd::Graphics& g, const gd::RectF& r) {
    AppState& a = App();
    ui::Card(g, r, a.S(24));
    float x = r.X + a.S(16);
    float w = r.Width - a.S(32);
    DrawSectionTitle(g, gd::RectF(x, r.Y + a.S(12), w, a.S(38)), L"زمان‌بندی امروز",
                     CurrentLocation().name, 100 + ui::IlluPray);
    PrayerTimes t = TodayTimes();
    int now = NowMinutes();
    float y = r.Y + a.S(58);
    static const int order[] = {P_FAJR, P_SUNRISE, P_DHUHR, P_SUNSET, P_MAGHRIB};
    const int kRows = 5;                        // sunrise/sunset rows are informational
    float avail = r.Y + r.Height - a.S(30) - y;
    float rowH = std::min(a.S(28), avail / (float)kRows);
    for (int i = 0; i < kRows; i++) {
        int idx = order[i];
        int slot = -1;
        for (int s = 0; s < 3; s++)
            if (SlotPrayerIndex(s) == idx) slot = s;
        gd::RectF row(x, y, w, rowH - a.S(2));
        bool playing = (slot >= 0 && a.playingSlot == slot);
        if (playing) {
            gd::Color tint = ui::Blend(Th().surface, Th().accentSoft, 0.5f);
            ui::ConvexButton(g, row, a.S(10), false, &tint);
        }
        if (slot >= 0) {
            gd::SolidBrush b(Cfg().azanEnabled[slot] ? Th().accent
                                                     : ui::WithAlpha(Th().textSoft, 90));
            g.FillEllipse(&b, gd::RectF(row.X + row.Width - a.S(14), row.Y + row.Height / 2 - 3.5f,
                                        7, 7));
        }
        ui::Text(g, PrayerName(idx), gd::RectF(row.X + a.S(52), row.Y, row.Width - a.S(74),
                                               row.Height),
                 a.S(12), idx == now ? Th().accentDark : Th().text, ui::AlignRight);
        ui::Text(g, t.Text(idx), gd::RectF(row.X, row.Y, a.S(46), row.Height), a.S(12),
                 Th().textSoft, ui::AlignLeft);
        y += rowH;
    }
    ui::Text(g, L"• اذان‌هایی که پخش خودکار دارند",
             gd::RectF(x, r.Y + r.Height - a.S(24), w, a.S(18)), a.S(10), Th().textSoft,
             ui::AlignCenter);
}

} // namespace

void DrawAzanPage(gd::Graphics& g, const gd::RectF& body) {
    AppState& a = App();
    float infoW = std::max(a.S(250), body.Width * 0.26f);
    gd::RectF left(body.X, body.Y, infoW, body.Height);
    float restX = body.X + infoW + a.S(16);
    float restW = body.Width - infoW - a.S(16);
    float listW = std::min(a.S(330), restW * 0.47f);
    // list sits next to the nav column (right-to-left), editor on the left of it
    gd::RectF list(restX + restW - listW, body.Y, listW, body.Height * 0.56f);
    gd::RectF editor(restX, body.Y, restW - listW - a.S(16), body.Height * 0.56f);
    gd::RectF schedule(restX, body.Y + list.Height + a.S(16), restW,
                       body.Height - list.Height - a.S(16));

    // slot picker column
    ui::Card(g, left, a.S(24));
    DrawSectionTitle(g, gd::RectF(left.X + a.S(16), left.Y + a.S(12), left.Width - a.S(32),
                                  a.S(38)),
                     L"نوبت‌های اذان", L"کدام اذان پخش شود؟", 100 + ui::IlluPray);
    float y = left.Y + a.S(58);
    float h = (left.Height - a.S(72)) / 3.0f;      // three azan slots (no asr)
    for (int s = 0; s < 3; s++) {
        DrawSlotCard(g, gd::RectF(left.X + a.S(12), y, left.Width - a.S(24), h - a.S(10)), s);
        y += h;
    }

    DrawMuezzinList(g, list);
    DrawEditorSettings(g, editor);
    DrawSchedule(g, schedule);
}
