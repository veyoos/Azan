#include "app.h"

namespace {

int  gEditFocus = 0;
bool gConfirmDelete = false;

void FieldLabel(gd::Graphics& g, const gd::RectF& r, const std::wstring& text) {
    AppState& a = App();
    ui::Text(g, text, r, a.S(12), Th().textSoft, ui::AlignRight);
}

void StartNew(AppState& a) {
    a.editing = Contact();
    a.contactIsNew = true;
    a.contactSel = -1;
    gConfirmDelete = false;
    a.needRepaint = true;
}

void StartEdit(AppState& a) {
    if (a.contactSel < 0 || a.contactSel >= (int)a.book.All().size()) return;
    a.editing = a.book.All()[a.contactSel];
    a.contactIsNew = false;
    gConfirmDelete = false;
    a.needRepaint = true;
}

void DrawForm(gd::Graphics& g, const gd::RectF& r) {
    AppState& a = App();
    ui::Card(g, r, a.S(24));
    float x = r.X + a.S(18);
    float w = r.Width - a.S(36);
    float y = r.Y + a.S(14);
    DrawSectionTitle(g, gd::RectF(x, y, w, a.S(36)),
                     a.contactIsNew ? L"افزودن مخاطب جدید" : L"ویرایش مخاطب", L"", ui::IcoEdit);
    y += a.S(46);

    float rowH = a.S(58);
    auto lbl = [&](const wchar_t* t) {
        FieldLabel(g, gd::RectF(x, y, w, a.S(16)), t);
        y += a.S(17);
    };
    lbl(L"نام و نام خانوادگی");
    ui::TextField(g, gd::RectF(x, y, w, a.S(38)), a.editing.name, L"مثلاً علی رضایی", 101, a.S(15));
    y += rowH - a.S(18);
    lbl(L"تلفن همراه");
    ui::TextField(g, gd::RectF(x, y, w, a.S(38)), a.editing.phone, L"۰۹۱۲۳۴۵۶۷۸۹", 102, a.S(15));
    y += rowH - a.S(18);
    lbl(L"تلفن ثابت");
    ui::TextField(g, gd::RectF(x, y, w, a.S(38)), a.editing.phone2, L"۰۲۱۸۸۷۷۶۶۵۵", 103, a.S(15));
    y += rowH - a.S(18);
    lbl(L"گروه");
    ui::TextField(g, gd::RectF(x, y, w, a.S(38)), a.editing.group, L"خانواده / دوستان / محل کار",
                  104, a.S(15));
    y += rowH - a.S(18);
    lbl(L"آدرس");
    ui::TextField(g, gd::RectF(x, y, w, a.S(38)), a.editing.address, L"نشانی", 105, a.S(15));
    y += rowH - a.S(18);
    lbl(L"توضیحات");
    ui::TextField(g, gd::RectF(x, y, w, a.S(38)), a.editing.note, L"یادداشت", 106, a.S(15));
    y += rowH - a.S(18);

    float by = r.Y + r.Height - a.S(56);
    float bw = (w - a.S(12)) / 2;
    if (ui::Button(g, gd::RectF(x + w - bw, by, bw, a.S(42)), L"ذخیره", a.S(15), true, false,
                   ui::IcoCheck)) {
        if (util::Trim(a.editing.name).empty()) {
            a.Toast(L"نام مخاطب را وارد کنید");
        } else {
            if (a.contactIsNew) a.book.Add(a.editing);
            else a.book.Update((size_t)a.contactSel, a.editing);
            a.Toast(a.contactIsNew ? L"مخاطب جدید ذخیره شد" : L"تغییرات ذخیره شد");
            a.contactIsNew = false;
            a.contactSel = -1;
            ui::ClearFocus();
            a.editing = Contact();
        }
    }
    if (ui::Button(g, gd::RectF(x, by, bw, a.S(42)), L"انصراف", a.S(15))) {
        ui::ClearFocus();
        a.editing = Contact();
        a.contactIsNew = false;
        a.needRepaint = true;
    }
}

void DrawList(gd::Graphics& g, const gd::RectF& r) {
    AppState& a = App();
    ui::Card(g, r, a.S(24));
    float x = r.X + a.S(14);
    float w = r.Width - a.S(28);
    float y = r.Y + a.S(12);

    // search + add row
    gd::RectF search(x, y, w - a.S(52), a.S(38));
    if (ui::TextField(g, search, a.contactQuery, L"جستجو در دفترچه تلفن", 200, a.S(14))) {
        // keep focus
    }
    gd::RectF addR(x + w - a.S(44), y, a.S(40), a.S(38));
    if (ui::Button(g, addR, L"", 16, true, true, ui::IcoPlus)) StartNew(a);
    y += a.S(46);

    // group chips
    auto groups = Contacts::Groups(a.book.All());
    float cx = x + w;
    for (size_t i = 0; i < groups.size() && i < 6; i++) {
        float cw = ui::Measure(g, groups[i], a.S(12)).Width + a.S(22);
        if (cx - cw < x) break;
        gd::RectF chip(cx - cw, y, cw, a.S(26));
        bool sel = (a.contactGroup == groups[i]) || (a.contactGroup.empty() && i == 0);
        gd::Color tint = sel ? ui::Blend(Th().surface, Th().accentSoft, 0.5f) : Th().surface;
        ui::ConvexButton(g, chip, chip.Height / 2, sel, &tint);
        ui::Text(g, groups[i], chip, a.S(12), sel ? Th().accentDark : Th().textSoft,
                 ui::AlignCenter);
        if (ui::Clicked(chip)) {
            a.contactGroup = (i == 0) ? L"" : groups[i];
            a.needRepaint = true;
        }
        cx -= cw + a.S(6);
    }
    y += a.S(34);

    // rows
    gd::RectF listRect(x, y, w, r.Y + r.Height - y - a.S(32));
    ui::InsetPanel(g, listRect, a.S(16));
    auto idx = a.book.Filter(a.contactQuery, a.contactGroup);
    float rowH = a.S(54);
    float total = std::max(listRect.Height, idx.size() * rowH + a.S(8));
    float scroll = 0;
    gd::RectF track(listRect.X + listRect.Width - a.S(10), listRect.Y + a.S(6), a.S(5),
                    listRect.Height - a.S(12));
    if (idx.empty()) {
        ui::Text(g, L"مخاطبی یافت نشد - با دکمه + مخاطب جدید اضافه کنید",
                 gd::RectF(listRect.X, listRect.Y + a.S(20), listRect.Width, a.S(30)), a.S(14),
                 Th().textSoft, ui::AlignCenter);
        return;
    }
    gd::GraphicsState st = g.Save();
    gd::Region clip(listRect);
    g.SetClip(&clip);
    float ry = listRect.Y + a.S(6) - scroll;
    for (size_t k = 0; k < idx.size(); k++) {
        const Contact& c = a.book.All()[idx[k]];
        gd::RectF row(listRect.X + a.S(6), ry, listRect.Width - a.S(20), rowH - a.S(4));
        bool sel = (a.contactSel == idx[k]);
        bool hover = ui::Hovered(row);
        if (sel) {
            gd::Color tint = ui::Blend(Th().surface, Th().accentSoft, 0.40f);
            ui::ConvexButton(g, row, a.S(12), false, &tint);
        } else if (hover) {
            gd::Color tint = ui::Blend(Th().surface, Th().light, 0.30f);
            ui::ConvexButton(g, row, a.S(12), false, &tint);
        }
        float av = a.S(34);
        gd::RectF avatar(row.X + row.Width - av - a.S(8), row.Y + (row.Height - av) / 2, av, av);
        gd::Color tint = ui::Blend(Th().surface, Th().accentSoft, sel ? 0.6f : 0.35f);
        ui::ConvexButton(g, avatar, av / 2, false, &tint);
        std::wstring initial = c.name.empty() ? L"؟" : c.name.substr(0, 1);
        ui::Text(g, initial, avatar, a.S(15), Th().accentDark, ui::AlignCenter);
        float tx = row.X + a.S(10);
        float tw = avatar.X - tx - a.S(8);
        ui::Text(g, c.name, gd::RectF(tx, row.Y + a.S(4), tw, row.Height * 0.48f), a.S(14),
                 Th().text, ui::AlignRight);
        std::wstring sub = c.phone;
        if (!c.group.empty()) sub = (sub.empty() ? c.group : sub + L"  •  " + c.group);
        ui::Text(g, sub, gd::RectF(tx, row.Y + row.Height * 0.50f, tw, row.Height * 0.42f),
                 a.S(12), Th().textSoft, ui::AlignRight);
        if (ui::Clicked(row)) {
            a.contactSel = idx[k];
            a.editing = c;
            a.contactIsNew = false;
            gConfirmDelete = false;
            a.needRepaint = true;
        }
        ry += rowH;
    }
    g.Restore(st);
    ui::Scrollbar(g, track, total, scroll);

    ui::Text(g, util::FaDigits((int)idx.size()) + L" مخاطب از " +
                 util::FaDigits((int)a.book.All().size()),
             gd::RectF(x, r.Y + r.Height - a.S(26), w, a.S(18)), a.S(11), Th().textSoft,
             ui::AlignRight);
}

void DrawDetail(gd::Graphics& g, const gd::RectF& r) {
    AppState& a = App();
    ui::Card(g, r, a.S(24));
    if (a.contactSel < 0 || a.contactSel >= (int)a.book.All().size()) {
        StartNew(a);
        DrawForm(g, r);
        return;
    }
    const Contact& c = a.book.All()[a.contactSel];
    float x = r.X + a.S(18);
    float w = r.Width - a.S(36);
    float y = r.Y + a.S(18);
    float av = a.S(62);
    gd::RectF avatar(r.X + r.Width / 2 - av / 2, y, av, av);
    gd::Color tint = ui::Blend(Th().surface, Th().accentSoft, 0.55f);
    ui::ConvexButton(g, avatar, av / 2, false, &tint);
    ui::Text(g, c.name.empty() ? L"؟" : c.name.substr(0, 1), avatar, a.S(26), Th().accentDark,
             ui::AlignCenter);
    y += av + a.S(8);
    ui::Text(g, c.name, gd::RectF(x, y, w, a.S(30)), a.S(18), Th().text, ui::AlignCenter);
    y += a.S(32);
    if (!c.group.empty()) {
        gd::RectF chip(r.X + r.Width / 2 - a.S(50), y, a.S(100), a.S(24));
        ui::Chip(g, chip, c.group, a.S(11), ui::Blend(Th().surface, Th().accentSoft, 0.25f));
        y += a.S(32);
    } else y += a.S(6);

    auto infoRow = [&](const wchar_t* label, const std::wstring& value) {
        if (value.empty()) return;
        gd::RectF row(x, y, w, a.S(40));
        ui::InsetPanel(g, row, a.S(12));
        // label on the left, value on the right; both keep a margin from the
        // rounded border so no letter is cut by the panel edge
        ui::Text(g, label, gd::RectF(row.X + a.S(16), row.Y, a.S(60), row.Height), a.S(11),
                 Th().textSoft, ui::AlignLeft);
        ui::Text(g, value,
                 gd::RectF(row.X + a.S(84), row.Y, row.Width - a.S(104), row.Height), a.S(13),
                 Th().text, ui::AlignRight);
        y += a.S(46);
    };
    infoRow(L"همراه", c.phone);
    infoRow(L"ثابت", c.phone2);
    infoRow(L"آدرس", c.address);
    infoRow(L"یادداشت", c.note);

    float by = r.Y + r.Height - a.S(104);
    float bw = (w - a.S(10)) / 2;
    if (ui::Button(g, gd::RectF(x + w - bw, by, bw, a.S(40)), L"ویرایش", a.S(14), false, false,
                   ui::IcoEdit)) {
        a.editing = c;
        a.contactIsNew = false;
        a.needRepaint = true;
    }
    if (ui::Button(g, gd::RectF(x, by, bw, a.S(40)),
                   gConfirmDelete ? L"تأیید حذف" : L"حذف", a.S(14), gConfirmDelete)) {
        if (!gConfirmDelete) gConfirmDelete = true;
        else {
            a.book.Remove((size_t)a.contactSel);
            a.contactSel = -1;
            gConfirmDelete = false;
            a.Toast(L"مخاطب حذف شد");
        }
    }
    gd::RectF callR(x, by + a.S(48), w, a.S(40));
    if (ui::Button(g, callR, L"تماس با این شماره", a.S(13), false, false, ui::IcoPhone)) {
        std::wstring num = c.phone.empty() ? c.phone2 : c.phone;
        num.erase(std::remove_if(num.begin(), num.end(), [](wchar_t ch) {
                      return ch < L'0' || ch > L'9';
                  }), num.end());
        if (num.empty()) a.Toast(L"شماره تلفنی برای این مخاطب ثبت نشده است");
        else {
            std::wstring url = L"tel:" + num;
            ShellExecuteW(nullptr, L"open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        }
    }
}

} // namespace

void DrawContacts(gd::Graphics& g, const gd::RectF& body) {
    AppState& a = App();
    float listW = std::max(a.S(340), body.Width * 0.42f);
    gd::RectF list(body.X, body.Y, listW, body.Height);
    gd::RectF detail(body.X + listW + a.S(16), body.Y, body.Width - listW - a.S(16), body.Height);
    DrawList(g, list);
    bool editing = a.contactIsNew || a.contactSel < 0;
    if (editing) DrawForm(g, detail);
    else DrawDetail(g, detail);
}
