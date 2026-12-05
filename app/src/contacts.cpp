#include "contacts.h"

namespace {

// one contact per line:  name \t phone \t phone2 \t group \t address \t note
std::vector<std::wstring> Split(const std::wstring& s, wchar_t sep) {
    std::vector<std::wstring> out;
    size_t start = 0;
    while (true) {
        size_t p = s.find(sep, start);
        if (p == std::wstring::npos) { out.push_back(s.substr(start)); break; }
        out.push_back(s.substr(start, p - start));
        start = p + 1;
    }
    return out;
}

std::wstring Escape(const std::wstring& s) {
    std::wstring o;
    for (wchar_t c : s) {
        if (c == L'\t') o += L"\\t";
        else if (c == L'\n') o += L"\\n";
        else if (c == L'\\') o += L"\\\\";
        else o += c;
    }
    return o;
}

std::wstring Unescape(const std::wstring& s) {
    std::wstring o;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == L'\\' && i + 1 < s.size()) {
            wchar_t n = s[++i];
            if (n == L't') o += L'\t';
            else if (n == L'n') o += L'\n';
            else if (n == L'\\') o += L'\\';
            else { o += L'\\'; o += n; }
        } else o += s[i];
    }
    return o;
}

} // namespace

std::wstring ContactsPath() { return util::JoinPath(util::DataDir(), L"contacts.txt"); }

void Contacts::Load() {
    items_.clear();
    std::string raw;
    if (!util::ReadFileUtf8(ContactsPath(), raw)) return;
    std::wstring all = util::Utf8ToWide(raw);
    size_t start = 0;
    while (start < all.size()) {
        size_t nl = all.find(L'\n', start);
        std::wstring line = all.substr(start, nl == std::wstring::npos ? std::wstring::npos : nl - start);
        start = (nl == std::wstring::npos) ? all.size() : nl + 1;
        if (util::Trim(line).empty()) continue;
        auto f = Split(line, L'\t');
        Contact c;
        if (f.size() > 0) c.name = Unescape(f[0]);
        if (f.size() > 1) c.phone = Unescape(f[1]);
        if (f.size() > 2) c.phone2 = Unescape(f[2]);
        if (f.size() > 3) c.group = Unescape(f[3]);
        if (f.size() > 4) c.address = Unescape(f[4]);
        if (f.size() > 5) c.note = Unescape(f[5]);
        items_.push_back(c);
    }
}

void Contacts::Save() const {
    std::wstring out;
    for (const auto& c : items_) {
        out += Escape(c.name) + L"\t" + Escape(c.phone) + L"\t" + Escape(c.phone2) + L"\t" +
               Escape(c.group) + L"\t" + Escape(c.address) + L"\t" + Escape(c.note) + L"\n";
    }
    util::WriteFileUtf8(ContactsPath(), util::WideToUtf8(out));
}

std::vector<int> Contacts::Filter(const std::wstring& query, const std::wstring& group) const {
    std::vector<int> out;
    std::wstring q = util::Trim(query);
    for (size_t i = 0; i < items_.size(); i++) {
        const Contact& c = items_[i];
        if (!group.empty() && group != L"همه" && c.group != group) continue;
        if (!q.empty()) {
            bool hit = util::ContainsNoCase(c.name, q) || util::ContainsNoCase(c.phone, q) ||
                       util::ContainsNoCase(c.phone2, q) || util::ContainsNoCase(c.address, q) ||
                       util::ContainsNoCase(c.note, q) || util::ContainsNoCase(c.group, q);
            if (!hit) continue;
        }
        out.push_back((int)i);
    }
    return out;
}

void Contacts::Add(const Contact& c) {
    items_.push_back(c);
    Save();
}

void Contacts::Update(size_t index, const Contact& c) {
    if (index < items_.size()) {
        items_[index] = c;
        Save();
    }
}

void Contacts::Remove(size_t index) {
    if (index < items_.size()) {
        items_.erase(items_.begin() + index);
        Save();
    }
}

std::vector<std::wstring> Contacts::Groups(const std::vector<Contact>& list) {
    std::vector<std::wstring> g;
    g.push_back(L"همه");
    for (auto& known : ContactGroups()) g.push_back(known);
    for (const auto& c : list) {
        if (c.group.empty()) continue;
        if (std::find(g.begin(), g.end(), c.group) == g.end()) g.push_back(c.group);
    }
    return g;
}

// ---------------------------------------------------------------------------
//  Group dependent labels
// ---------------------------------------------------------------------------
bool IsWorkGroup(const std::wstring& group) {
    return group.find(L"کار") != std::wstring::npos || group.find(L"سازمان") != std::wstring::npos ||
           group.find(L"ادار") != std::wstring::npos;
}

const wchar_t* LandlineLabel(const std::wstring& group) {
    return IsWorkGroup(group) ? L"تلفن داخلی" : L"تلفن ثابت";
}

const wchar_t* AddressLabel(const std::wstring& group) {
    return IsWorkGroup(group) ? L"واحد سازمانی" : L"نشانی";
}

const std::vector<std::wstring>& ContactGroups() {
    static const std::vector<std::wstring> groups = {L"محل کار", L"خانواده", L"دوستان"};
    return groups;
}
