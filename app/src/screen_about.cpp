#include "app.h"
#include "resources.h"

namespace {

void InfoRow(gd::Graphics& g, const gd::RectF& r, const std::wstring& label,
             const std::wstring& value, const gd::Color& valueColor) {
    AppState& a = App();
    ui::InsetPanel(g, r, a.S(12));
    ui::Text(g, label, gd::RectF(r.X + r.Width - a.S(124), r.Y, a.S(110), r.Height), a.S(12),
             Th().textSoft, ui::AlignRight);
    ui::Text(g, value, gd::RectF(r.X + a.S(14), r.Y, r.Width - a.S(146), r.Height), a.S(13),
             valueColor, ui::AlignLeft);
}

} // namespace

void DrawAbout(gd::Graphics& g, const gd::RectF& body) {
    AppState& a = App();
    // two columns so the page never runs past the window bottom
    float colW = std::min(a.S(360), (body.Width - a.S(18)) * 0.42f);
    gd::RectF left(body.X + body.Width - colW, body.Y, colW, body.Height);
    gd::RectF right(body.X, body.Y, body.Width - colW - a.S(18), body.Height);

    // ---- author / identity card -------------------------------------------
    ui::Card(g, left, a.S(28));
    float x = left.X + a.S(22);
    float w = left.Width - a.S(44);
    float y = left.Y + a.S(24);

    float av = a.S(76);
    gd::RectF avatar(left.X + left.Width / 2 - av / 2, y, av, av);
    gd::Color tint = ui::Blend(Th().surface, Th().accentSoft, 0.55f);
    ui::ConvexButton(g, avatar, av * 0.30f, false, &tint);
    ui::Icon(g, gd::RectF(avatar.X + av * 0.20f, avatar.Y + av * 0.20f, av * 0.60f, av * 0.60f),
             ui::IcoAzan, Th().accentDark, 2.6f);
    y += av + a.S(12);

    ui::Text(g, APP_NAME_LAT, gd::RectF(x, y, w, a.S(26)), a.S(19), Th().text, ui::AlignCenter);
    y += a.S(24);
    ui::Text(g, L"همراه اوقات شرعی، تقویم و دفترچه تلفن", gd::RectF(x, y, w, a.S(22)), a.S(12),
             Th().textSoft, ui::AlignCenter);
    ui::Text(g, L"کاملاً آفلاین", gd::RectF(x, y + a.S(18), w, a.S(22)), a.S(12), Th().textSoft,
             ui::AlignCenter);
    y += a.S(46);

    gd::RectF author(x, y, w, a.S(92));
    gd::Color atint = ui::Blend(Th().surface, Th().accentSoft, 0.40f);
    ui::ConvexButton(g, author, a.S(22), false, &atint);
    ui::Text(g, L"سازنده برنامه", gd::RectF(author.X, author.Y + a.S(12), author.Width, a.S(18)),
             a.S(11), Th().textSoft, ui::AlignCenter);
    ui::Text(g, APP_AUTHOR, gd::RectF(author.X, author.Y + a.S(32), author.Width, a.S(30)),
             a.S(21), Th().accentDark, ui::AlignCenter);
    ui::Text(g, APP_AUTHOR_LAT, gd::RectF(author.X, author.Y + a.S(64), author.Width, a.S(16)),
             a.S(10), Th().textSoft, ui::AlignCenter);
    y += a.S(104);

    // ---- informational rows ----------------------------------------------
    struct Item { const wchar_t* k; std::wstring v; };
    std::vector<Item> items;
    items.push_back({L"نسخه", APP_VERSION});
    items.push_back({L"تقویم", L"شمسی، قمری و میلادی"});
    items.push_back({L"مناسبت‌ها", L"از ۱۲۰۶ تا پایان ۱۴۵۰"});
    items.push_back({L"شهرها", util::FaDigits(kCityCount) + L" شهر آماده"});
    items.push_back({L"روش‌ها", util::FaDigits(kMethodCount) + L" روش محاسبه"});
    float rowH = a.S(34);
    float bottomLimit = left.Y + left.Height - a.S(74);
    for (size_t i = 0; i < items.size() && y + rowH < bottomLimit; i++) {
        InfoRow(g, gd::RectF(x, y, w, rowH - a.S(4)), items[i].k, items[i].v, Th().text);
        y += rowH;
    }

    float bw = (w - a.S(10)) / 2;
    float by = left.Y + left.Height - a.S(56);
    if (ui::Button(g, gd::RectF(x + w - bw, by, bw, a.S(42)), L"پوشه برنامه", a.S(12))) {
        std::wstring dir = util::DataDir();
        ShellExecuteW(nullptr, L"open", dir.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    }
    if (ui::Button(g, gd::RectF(x, by, bw, a.S(42)), L"تنظیمات", a.S(12), true)) {
        a.page = PageSettings;
        a.needRepaint = true;
    }

    // ---- license / credits ------------------------------------------------
    ui::Card(g, right, a.S(28));
    float rx = right.X + a.S(24);
    float rw = right.Width - a.S(48);
    float ry = right.Y + a.S(22);
    ui::Text(g, L"درباره برنامه", gd::RectF(rx, ry, rw, a.S(28)), a.S(18), Th().text,
             ui::AlignRight);
    ry += a.S(36);
    ui::Paragraph(g, L"اذان‌یار یک برنامهٔ رومیزی مستقل برای ویندوز است که اوقات شرعی را به‌صورت "
                     L"کاملاً آفلاین محاسبه می‌کند: بدون اینترنت، بدون حساب کاربری و بدون ارسال "
                     L"هیچ اطلاعاتی از رایانهٔ شما.",
                  gd::RectF(rx, ry, rw, a.S(70)), a.S(12), Th().textSoft, ui::AlignRight);
    ry += a.S(74);
    ui::Divider(g, rx, rx + rw, ry);
    ry += a.S(14);

    struct Bullet { const wchar_t* title; const std::wstring text; int icon; };
    std::vector<Bullet> bullets;
    bullets.push_back({L"اذان خودکار", L"برای هر نماز می‌توانید پخش خودکار اذان را روشن یا خاموش "
                                        L"کنید؛ شهر، روش محاسبه و صدای مؤذن دلخواه انتخاب می‌شود.",
                       ui::IcoBell});
    bullets.push_back({L"تقویم شمسی", L"تعطیلات رسمی و مناسبت‌ها تا پایان سال ۱۴۵۰ شمسی؛ با کلیک "
                                       L"روی هر روز، تاریخ میلادی و قمری و اذان‌های آن روز نمایش "
                                       L"داده می‌شود.",
                       ui::IcoCalendar});
    bullets.push_back({L"دفترچه تلفن", L"مخاطبان با شماره، دستهٔ خانوادگی/دوستان/محل کار و "
                                       L"جستجوی سریع؛ همهٔ داده‌ها فقط روی همین رایانه ذخیره "
                                       L"می‌شوند.",
                       ui::IcoContacts});
    bullets.push_back({L"حریم خصوصی", L"هیچ داده‌ای به اینترنت فرستاده نمی‌شود؛ تنظیمات و "
                                       L"مخاطبان در پوشهٔ دادهٔ کاربر روی همین رایانه می‌مانند.",
                       ui::IcoCheck});
    bullets.push_back({L"صداهای اذان", L"فایل‌های صوتی همراه برنامه نصب می‌شوند و می‌توانید فایل "
                                        L"دلخواه خود را هم اضافه کنید.",
                       ui::IcoSpeaker});
    for (size_t i = 0; i < bullets.size(); i++) {
        float bh = a.S(62);
        if (ry + bh > right.Y + right.Height - a.S(64)) break;
        gd::RectF box(rx, ry, rw, bh);
        ui::InsetPanel(g, box, a.S(16));
        gd::RectF ib(box.X + box.Width - a.S(38), box.Y + a.S(14), a.S(26), a.S(26));
        gd::Color bt = ui::Blend(Th().surface, Th().accentSoft, 0.5f);
        ui::ConvexButton(g, ib, a.S(9), false, &bt);
        ui::Icon(g, gd::RectF(ib.X + a.S(5), ib.Y + a.S(5), a.S(16), a.S(16)), bullets[i].icon,
                 Th().accentDark, 1.8f);
        ui::Text(g, bullets[i].title, gd::RectF(box.X + a.S(10), box.Y + a.S(6),
                                                box.Width - a.S(52), a.S(20)),
                 a.S(12), Th().text, ui::AlignRight);
        ui::Paragraph(g, bullets[i].text, gd::RectF(box.X + a.S(12), box.Y + a.S(24),
                                                    box.Width - a.S(54), bh - a.S(26)),
                      a.S(10), Th().textSoft, ui::AlignRight, 0.35f);
        ry += bh + a.S(8);
    }
    ui::Text(g, L"ساخته‌شده با احترام برای کاربران فارسی‌زبان — بدون نیاز به اینترنت",
             gd::RectF(rx, right.Y + right.Height - a.S(40), rw, a.S(20)), a.S(11),
             ui::WithAlpha(Th().textSoft, 200), ui::AlignCenter);
}
