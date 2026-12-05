// دفترچه تلفن - local address book stored as a UTF-8 text file.
#pragma once
#include "common.h"

struct Contact {
    std::wstring name;      // نام و نام خانوادگی
    std::wstring phone;     // تلفن همراه
    std::wstring phone2;    // تلفن ثابت  (برای «محل کار»: تلفن داخلی)
    std::wstring address;   // آدرس        (برای «محل کار»: واحد سازمانی)
    std::wstring note;      // توضیحات
    std::wstring group;     // گروه (خانواده، دوستان، محل کار ...)
};

// The two labels of a contact change with the group: a work contact carries an
// extension (تلفن داخلی) and an organisational unit (واحد سازمانی) instead of a
// landline number and a postal address.  The values live in the same fields, so
// switching the group never loses what was typed.
bool       IsWorkGroup(const std::wstring& group);
const wchar_t* LandlineLabel(const std::wstring& group);   // تلفن ثابت / تلفن داخلی
const wchar_t* AddressLabel(const std::wstring& group);    // نشانی / واحد سازمانی

// The groups offered in the phone book, in display order.  «محل کار» is first so
// it is the default choice of the selector at the top of the list.
const std::vector<std::wstring>& ContactGroups();

class Contacts {
public:
    void Load();
    void Save() const;
    const std::vector<Contact>& All() const { return items_; }
    std::vector<int> Filter(const std::wstring& query, const std::wstring& group) const;
    void Add(const Contact& c);
    void Update(size_t index, const Contact& c);
    void Remove(size_t index);
    static std::vector<std::wstring> Groups(const std::vector<Contact>& list);

private:
    std::vector<Contact> items_;
};

std::wstring ContactsPath();
