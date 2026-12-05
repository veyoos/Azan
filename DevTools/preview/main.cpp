// Renders one frame of AzanYar into a JSON display list (see render.py).
#include "common.h"
#include "app.h"
#include <cstdio>
#include <cstdlib>

int main(int argc, char** argv) {
    int page = argc > 1 ? atoi(argv[1]) : 0;
    const char* theme = argc > 2 ? argv[2] : "light";
    int width = argc > 3 ? atoi(argv[3]) : 1240;
    int height = argc > 4 ? atoi(argv[4]) : 820;
    const char* extra = argc > 5 ? argv[5] : "";

    AppState& a = App();
    a.scale = 1.0f;
    LoadSettings();
    Cfg().theme = (std::string(theme) == "dark") ? 1 : 0;
    SetTheme(Cfg().theme);
    Cfg().convertDigits = true;

    // deterministic sample content
    a.book.Load();
    if (a.book.All().empty()) {
        a.book.Add(Contact{L"علی رضایی", L"۰۹۱۲۳۴۵۶۷۸۹", L"۰۲۱۸۸۷۷۶۶۵۵", L"خیابان ولیعصر، پلاک ۱۲",
                           L"همکار قدیمی", L"خانواده"});
        a.book.Add(Contact{L"مریم احمدی", L"۰۹۳۵۱۱۱۲۲۳۳", L"", L"تهران، سعادت‌آباد", L"", L"دوستان"});
        a.book.Add(Contact{L"حسین کریمی", L"۰۹۱۹۸۸۷۷۶۶۵", L"۰۲۱۴۴۳۳۲۲۱۱", L"اصفهان، خیابان چهارباغ",
                           L"دندان‌پزشک", L"محل کار"});
        a.book.Add(Contact{L"زهرا موسوی", L"۰۹۱۲۷۷۷۸۸۹۹", L"", L"", L"", L"خانواده"});
    }
    JDate today = cal::Today();
    a.page = page;
    a.calView = JDate{today.y, today.m, 1};
    a.selected = today;
    a.contactSel = 0;
    a.editing = a.book.All()[0];
    a.azanSlot = 0;
    Cfg().azanEnabled[0] = true;
    Cfg().azanEnabled[1] = true;
    Cfg().azanEnabled[2] = true;
    Cfg().azanFile[0] = L"assets/azan/Hasan-Rezaeiyan.mp3";
    Cfg().azanFile[1] = L"assets/azan/Karim-Mansori.mp3";
    Cfg().azanFile[2] = L"assets/azan/Mehdi-Yarrahi.mp3";
    if (std::string(extra) == "dark-settings") a.page = PageSettings;
    if (std::string(extra) == "contact-edit") a.contactEditing = true;
    if (std::string(extra) == "menu") a.appMenuOpen = true;
    if (std::string(extra) == "work-contact") {
        // a «محل کار» contact: the detail view must say تلفن داخلی / واحد سازمانی
        a.book.Add(Contact{L"معین فرزان", L"۰۹۱۳۲۴۲۲۲۱۸", L"۶۱۵۵", L"مدیریت حراست", L"",
                           L"محل کار"});
        a.contactGroup = L"محل کار";
        a.contactSel = (int)a.book.All().size() - 1;
        a.editing = a.book.All()[a.contactSel];
    }
    if (std::string(extra) == "occ-raw") {
        // a day whose occasion titles carry parentheses (bidi mirroring check)
        a.calView = JDate{1405, 12, 1};
        a.selected = JDate{1405, 12, 22};
        a.calendarDetails = true;
    }
    if (std::string(extra) == "occ-day") {
        // a day whose occasions carry parentheses, to check the bidi mirroring
        a.calView = JDate{1405, 9, 1};
        a.selected = JDate{1405, 9, 29};
        a.calendarDetails = true;
    }
    if (std::string(extra) == "contact-new") { a.contactEditing = true; a.contactIsNew = true;
        a.editing = Contact(); a.editing.group = ContactGroups()[0]; }

    bool reminderCard = std::string(extra) == "reminder";
    if (reminderCard) { width = 420; height = 250; }

    ui::BeginFrame();
    ui::In.mouse = gd::PointF(-100, -100);
    {
        gd::Graphics g(nullptr);
        g.SetSmoothingMode(gd::SmoothingModeAntiAlias);
        if (reminderCard)
            DrawReminderCard(g, gd::RectF(1, 1, (float)width - 2, (float)height - 2), 3, true);
        else
            DrawShell(g, gd::RectF(0, 0, (float)width, (float)height));
    }
    ui::EndFrame();

    FILE* f = stdout;
    fprintf(f, "{\"w\":%d,\"h\":%d,\"dark\":%s,\"cmds\":[", width, height,
            Cfg().theme ? "true" : "false");
    auto& v = gd::Rec::Out();
    for (size_t i = 0; i < v.size(); i++) {
        if (i) fputc(',', f);
        fputs(v[i].c_str(), f);
    }
    fprintf(f, "]}\n");
    return 0;
}
