#include "app.h"

namespace {

bool gConfirmDelete = false;

// Field ids of the editor.  They only have to be unique inside the screen (the
// toolkit keeps one focused id at a time), so they are kept as an enum.
enum FieldId {
    F_NAME = 101, F_MOBILE = 102, F_LAND = 103, F_GROUP = 104, F_ADDRESS = 105, F_NOTE = 106
};

// A label sits *above* its field and never shares the field's box: the previous
// version drew the caption over the top edge of the rounded input, which is what
// looked overlapped.
void FieldLabel(gd::Graphics& g, const gd::RectF& r, const std::wstring& text) {
    AppState& a = App();
    ui::Text(g, text, r, a.S(11), Th().textSoft, ui::AlignRight);
}

void StartNew(AppState& a) {
    a.editing = Contact();
    a.editing.group = ContactGroups()[0];     // «محل کار» is the first option
    a.contactIsNew = true;
    a.contactEditing = true;
    a.contactSel = -1;
    gConfirmDelete = false;
    ui::ClearFocus();
    a.needRepaint = true;
}

void StartEdit(AppState& a) {
    if (a.contactSel < 0 || a.contactSel >= (int)a.book.All().size()) return;
    a.editing = a.book.All()[a.contactSel];
    a.contactIsNew = false;
    a.contactEditing = true;
    gConfirmDelete = false;
    ui::ClearFocus();
    a.needRepaint = true;
}

// Rounded pill that shows the current value and opens a menu-like list below it.
// Used for the group selector so that a group can never be misspelled.
void DrawGroupPicker(gd::Graphics& g, const gd::RectF& r, std::wstring& value) {
    AppState& a = App();
    // one inset panel that holds the three choices (no value text behind them, so
    // nothing can show through between the chips)
    ui::InsetPanel(g, gd::RectF(r.X, r.Y, r.Width, a.S(38)), a.S(14));
    auto chip = [&](const std::wstring& label, float right) {
        float w = ui::Measure(g, label, a.S(11)).Width + a.S(24);
        gd::RectF c(right - w, r.Y + a.S(5), w, a.S(28));
        bool sel = (value == label);
        gd::Color tint = sel ? ui::Blend(Th().surface, Th().accentSoft, 0.55f) : Th().surface;
        ui::ConvexButton(g, c, c.Height / 2, false, &tint);
        ui::Text(g, label, c, a.S(11), sel ? Th().accentDark : Th().textSoft, ui::AlignCenter);
        if (ui::Clicked(c)) {
            value = label;
            a.needRepaint = true;
        }
        return w;
    };
    float right = r.X + r.Width - a.S(6);
    // right to left: محل کار | خانواده | دوستان
    for (auto& grp : ContactGroups()) right -= chip(grp, right) + a.S(6);
}

// One contact field: caption above, input below.  `y` is advanced.
void FieldBlock(gd::Graphics& g, float x, float w, float& y, const std::wstring& label,
                std::wstring& value, const std::wstring& placeholder, int id, float rowH) {
    AppState& a = App();
    FieldLabel(g, gd::RectF(x, y, w, a.S(15)), label);
    y += a.S(17);
    ui::TextField(g, gd::RectF(x, y, w, a.S(36)), value, placeholder, id, a.S(14));
    y += rowH - a.S(17);
}

void DrawForm(gd::Graphics& g, const gd::RectF& r) {
    AppState& a = App();
    ui::Card(g, r, a.S(24));
    float x = r.X + a.S(18);
    float w = r.Width - a.S(36);
    float y = r.Y + a.S(12);
    DrawSectionTitle(g, gd::RectF(x, y, w, a.S(34)),
                     a.contactIsNew ? L"افزودن مخاطب جدید" : L"ویرایش مخاطب", L"", ui::IcoEdit);
    y += a.S(44);

    // group first: the two labels below depend on it
    FieldLabel(g, gd::RectF(x, y, w, a.S(15)), L"گروه");
    y += a.S(17);
    DrawGroupPicker(g, gd::RectF(x, y, w, a.S(38)), a.editing.group);
    y += a.S(48);

    // five fields + the group block, all inside the space above the buttons
    float by = r.Y + r.Height - a.S(54);
    float avail = by - y - a.S(14);
    float rowH = std::min(a.S(72), avail / 5.0f);

    FieldBlock(g, x, w, y, L"نام و نام خانوادگی", a.editing.name, L"مثلاً معین فرزان", F_NAME, rowH);
    FieldBlock(g, x, w, y, L"تلفن همراه", a.editing.phone, L"۰۹۱۲۳۴۵۶۷۸۹", F_MOBILE, rowH);
    FieldBlock(g, x, w, y, LandlineLabel(a.editing.group), a.editing.phone2,
               IsWorkGroup(a.editing.group) ? L"۰۳۴۴۱۵۲۶۱۵۵" : L"۰۳۴۴۱۵۲۶۱۵۵", F_LAND, rowH);
    FieldBlock(g, x, w, y, AddressLabel(a.editing.group), a.editing.address,
               IsWorkGroup(a.editing.group) ? L"واحد سازمانی، مثلاً مدیریت حراست" : L"نشانی",
               F_ADDRESS, rowH);
    FieldBlock(g, x, w, y, L"توضیحات", a.editing.note, L"یادداشت", F_NOTE, rowH);

    float bw = (w - a.S(10)) / 2;
    // Buttons first, then the save action: the contact list is edited by the
    // very same frame, so the detail panel can never show a deleted contact.
    bool save = ui::Button(g, gd::RectF(x + w - bw, by, bw, a.S(42)), L"ذخیره", a.S(15), true,
                           false, ui::IcoCheck);
    bool cancel = ui::Button(g, gd::RectF(x, by, bw, a.S(42)), L"انصراف", a.S(15));
    if (save) {
        if (util::Trim(a.editing.name).empty()) {
            a.Toast(L"نام مخاطب را وارد کنید");
        } else {
            if (a.editing.group.empty()) a.editing.group = ContactGroups()[0];
            if (a.contactIsNew) {
                a.book.Add(a.editing);
                a.contactSel = (int)a.book.All().size() - 1;
                a.Toast(L"مخاطب جدید ذخیره شد");
            } else if (a.contactSel >= 0 && a.contactSel < (int)a.book.All().size()) {
                a.book.Update((size_t)a.contactSel, a.editing);
                a.Toast(L"تغییرات ذخیره شد");
            }
            a.contactIsNew = false;
            a.contactEditing = false;
            ui::ClearFocus();
            a.needRepaint = true;
        }
    }
    if (cancel) {
        ui::ClearFocus();
        a.contactIsNew = false;
        a.contactEditing = false;
        if (a.contactSel < 0 && !a.book.All().empty()) a.contactSel = 0;
        a.needRepaint = true;
    }
}

void DrawList(gd::Graphics& g, const gd::RectF& r) {
    AppState& a = App();
    ui::Card(g, r, a.S(24));
    float x = r.X + a.S(14);
    float w = r.Width - a.S(28);
    float y = r.Y + a.S(12);

    // search + add
    gd::RectF search(x, y, w - a.S(52), a.S(38));
    ui::TextField(g, search, a.contactQuery, L"جستجو در دفترچه تلفن", 200, a.S(13));
    gd::RectF addR(x + w - a.S(44), y, a.S(40), a.S(38));
    if (ui::Button(g, addR, L"", 16, true, true, ui::IcoPlus)) StartNew(a);
    y += a.S(48);

    // group selector: first row of the list, «محل کار» first
    // the selector sits at the top of the list and starts with «محل کار», the
    // first group of the app; «همه» is the last chip (no filter)
    std::vector<std::wstring> groups;
    for (auto& grp : ContactGroups()) groups.push_back(grp);
    groups.push_back(L"همه");
    // the first chip is «همه», every following chip is a real group; the order of
    // Contacts::Groups() puts محل کار right after it.
    float rx = x + w;                     // RTL: chips start at the right edge
    float chipY = y;
    int shown = 0;
    for (size_t i = 0; i < groups.size() && shown < 4; i++, shown++) {
        float cw = ui::Measure(g, groups[i], a.S(12)).Width + a.S(24);
        if (rx - cw < x) break;
        gd::RectF c(rx - cw, chipY, cw, a.S(26));
        bool all = (groups[i] == L"همه");
        // exactly one chip is lit: «همه» while no group filter is active, and the
        // active group otherwise
        bool sel = all ? (a.contactGroup.empty() || a.contactGroup == L"همه")
                       : (a.contactGroup == groups[i]);
        gd::Color tint = sel ? ui::Blend(Th().surface, Th().accentSoft, 0.55f) : Th().surface;
        ui::ConvexButton(g, c, c.Height / 2, false, &tint);
        ui::Text(g, groups[i], c, a.S(12), sel ? Th().accentDark : Th().textSoft, ui::AlignCenter);
        if (ui::Clicked(c)) {
            // Filter() treats "همه" as "no group filter"
            a.contactGroup = all ? L"همه" : groups[i];
            a.needRepaint = true;
        }
        rx -= cw + a.S(6);
    }
    y += a.S(36);

    gd::RectF listRect(x, y, w, r.Y + r.Height - y - a.S(30));
    ui::InsetPanel(g, listRect, a.S(16));
    auto idx = a.book.Filter(a.contactQuery, a.contactGroup);
    if (idx.empty()) {
        ui::Text(g, L"مخاطبی یافت نشد - با دکمه + مخاطب جدید اضافه کنید",
                 gd::RectF(listRect.X + a.S(8), listRect.Y + a.S(20), listRect.Width - a.S(16),
                           a.S(26)),
                 a.S(12), Th().textSoft, ui::AlignCenter);
        return;
    }
    float rowH = a.S(52);
    gd::GraphicsState st = g.Save();
    gd::Region clip(listRect);
    g.SetClip(&clip);
    // the rows are clipped to the panel, so a long list can never paint over the
    // chips or the card border; wheel scrolling shifts the whole block
    float total = std::max(listRect.Height, idx.size() * rowH + a.S(10));
    float scroll = 0;
    gd::RectF track(listRect.X + a.S(8), listRect.Y + a.S(6), a.S(5),
                    listRect.Height - a.S(12));
    ui::Scrollbar(g, track, total, scroll);
    float ry = listRect.Y + a.S(6) - scroll;
    for (size_t k = 0; k < idx.size(); k++) {
        if (ry > listRect.Y + listRect.Height) break;
        const Contact& c = a.book.All()[idx[k]];
        gd::RectF row(listRect.X + a.S(6), ry, listRect.Width - a.S(18), rowH - a.S(5));
        bool sel = (a.contactSel == idx[k] && !a.contactIsNew);
        if (sel) {
            gd::Color tint = ui::Blend(Th().surface, Th().accentSoft, 0.45f);
            ui::ConvexButton(g, row, a.S(12), false, &tint);
        } else if (ui::Hovered(row)) {
            gd::Color tint = ui::Blend(Th().surface, Th().light, 0.32f);
            ui::ConvexButton(g, row, a.S(12), false, &tint);
        }
        float av = a.S(32);
        gd::RectF avatar(row.X + row.Width - av - a.S(8), row.Y + (row.Height - av) / 2, av, av);
        gd::Color tint = ui::Blend(Th().surface, Th().accentSoft, sel ? 0.6f : 0.4f);
        ui::ConvexButton(g, avatar, av / 2, false, &tint);
        std::wstring initial = c.name.empty() ? L"؟" : c.name.substr(0, 1);
        ui::Text(g, initial, avatar, a.S(14), Th().accentDark, ui::AlignCenter);
        float tx = row.X + a.S(10);
        float tw = avatar.X - tx - a.S(8);
        ui::Text(g, c.name, gd::RectF(tx, row.Y + a.S(5), tw, row.Height * 0.46f), a.S(13),
                 Th().text, ui::AlignRight);
        std::wstring sub = c.phone;
        if (!c.group.empty()) sub = (sub.empty() ? c.group : sub + L"  •  " + c.group);
        ui::Text(g, sub, gd::RectF(tx, row.Y + row.Height * 0.50f, tw, row.Height * 0.42f),
                 a.S(11), Th().textSoft, ui::AlignRight);
        if (ui::Clicked(row)) {
            a.contactSel = idx[k];
            a.editing = c;
            a.contactIsNew = false;
            a.contactEditing = false;
            gConfirmDelete = false;
            ui::ClearFocus();
            a.needRepaint = true;
        }
        ry += rowH;
    }
    g.Restore(st);

    ui::Text(g, util::FaDigits((int)idx.size()) + L" مخاطب از " +
                 util::FaDigits((int)a.book.All().size()),
             gd::RectF(x, r.Y + r.Height - a.S(24), w, a.S(18)), a.S(11), Th().textSoft,
             ui::AlignRight);
}

void DrawDetail(gd::Graphics& g, const gd::RectF& r) {
    AppState& a = App();
    ui::Card(g, r, a.S(24));
    if (a.contactSel < 0 || a.contactSel >= (int)a.book.All().size()) {
        // nothing selected: offer the first contact instead of silently opening
        // an empty editor
        if (a.book.All().empty()) {
            ui::Text(g, L"دفترچه تلفن خالی است", gd::RectF(r.X, r.Y + r.Height * 0.35f, r.Width,
                                                          a.S(30)),
                     a.S(15), Th().textSoft, ui::AlignCenter);
            gd::RectF btn(r.X + r.Width / 2 - a.S(70), r.Y + r.Height * 0.45f, a.S(140), a.S(40));
            if (ui::Button(g, btn, L"افزودن مخاطب", a.S(13), true, false, ui::IcoPlus)) StartNew(a);
            return;
        }
        a.contactSel = 0;
    }
    const Contact& c = a.book.All()[a.contactSel];

    float x = r.X + a.S(18);
    float w = r.Width - a.S(36);
    float y = r.Y + a.S(18);

    // header: avatar on top, name under it, group pill under the name
    float av = a.S(58);
    gd::RectF avatar(r.X + r.Width / 2 - av / 2, y, av, av);
    gd::Color tint = ui::Blend(Th().surface, Th().accentSoft, 0.55f);
    ui::ConvexButton(g, avatar, av / 2, false, &tint);
    ui::Text(g, c.name.empty() ? L"؟" : c.name.substr(0, 1), avatar, a.S(24), Th().accentDark,
             ui::AlignCenter);
    y += av + a.S(10);
    ui::Text(g, c.name, gd::RectF(x, y, w, a.S(26)), a.S(17), Th().text, ui::AlignCenter);
    y += a.S(28);
    float chipW = c.group.empty() ? 0.0f : ui::Measure(g, c.group, a.S(11)).Width + a.S(28);
    if (chipW > 0) {
        gd::RectF chip(r.X + r.Width / 2 - chipW / 2, y, chipW, a.S(22));
        ui::Chip(g, chip, c.group, a.S(11), ui::Blend(Th().surface, Th().accentSoft, 0.30f));
        y += a.S(26);
    }
    y += a.S(10);
    ui::Divider(g, x, x + w, y);
    y += a.S(12);

    // one row per value: caption on the right, value on the left, both with a
    // comfortable margin so nothing can touch the panel edge
    auto infoRow = [&](const std::wstring& label, const std::wstring& value) {
        if (value.empty()) return;
        // a long value (an address, an organisational unit) wraps onto a second
        // line inside the same panel instead of running out of the row
        float valueW = w - a.S(126);
        std::vector<std::wstring> lines = ui::Wrap(g, value, valueW, a.S(13));
        size_t shown = std::min<size_t>(lines.size(), 2);
        float rowH = shown > 1 ? a.S(52) : a.S(38);
        gd::RectF row(x, y, w, rowH);
        ui::InsetPanel(g, row, a.S(12));
        ui::Text(g, label, gd::RectF(row.X + a.S(12), row.Y, a.S(96), row.Height), a.S(11),
                 Th().textSoft, ui::AlignRight);
        float ly = row.Y + (row.Height - shown * a.S(16)) / 2;
        for (size_t i = 0; i < shown; i++) {
            ui::Text(g, lines[i], gd::RectF(row.X + a.S(114), ly, valueW, a.S(16)), a.S(13),
                     Th().text, ui::AlignLeft);
            ly += a.S(16);
        }
        y += rowH + a.S(6);
    };
    infoRow(L"تلفن همراه", c.phone);
    infoRow(LandlineLabel(c.group), c.phone2);
    infoRow(AddressLabel(c.group), c.address);
    infoRow(L"توضیحات", c.note);
    if (c.phone.empty() && c.phone2.empty() && c.address.empty() && c.note.empty()) {
        ui::Text(g, L"اطلاعات تکمیلی ثبت نشده است", gd::RectF(x, y, w, a.S(24)), a.S(12),
                 Th().textSoft, ui::AlignRight);
    }

    // actions pinned to the bottom
    float by = r.Y + r.Height - a.S(104);
    float bw = (w - a.S(10)) / 2;
    if (ui::Button(g, gd::RectF(x + w - bw, by, bw, a.S(40)), L"ویرایش", a.S(14), false, false,
                   ui::IcoEdit)) {
        StartEdit(a);
    }
    if (ui::Button(g, gd::RectF(x, by, bw, a.S(40)),
                   gConfirmDelete ? L"تأیید حذف" : L"حذف", a.S(14), gConfirmDelete, false,
                   ui::IcoTrash)) {
        if (!gConfirmDelete) gConfirmDelete = true;
        else {
            a.book.Remove((size_t)a.contactSel);
            a.contactSel = a.book.All().empty() ? -1 : 0;
            a.contactEditing = false;
            gConfirmDelete = false;
            a.Toast(L"مخاطب حذف شد");
            a.needRepaint = true;
        }
    }
    gd::RectF callR(x, by + a.S(48), w, a.S(40));
    if (ui::Button(g, callR, L"تماس با این شماره", a.S(13), false, false, ui::IcoPhone)) {
        std::wstring num = c.phone.empty() ? c.phone2 : c.phone;
        num.erase(std::remove_if(num.begin(), num.end(),
                                 [](wchar_t ch) { return ch < L'0' || ch > L'9'; }),
                  num.end());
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
    float listW = std::max(a.S(340), body.Width * 0.40f);
    gd::RectF list(body.X, body.Y, listW, body.Height);
    gd::RectF detail(body.X + listW + a.S(16), body.Y, body.Width - listW - a.S(16), body.Height);
    DrawList(g, list);
    if (a.contactIsNew || a.contactEditing) DrawForm(g, detail);
    else DrawDetail(g, detail);
}
