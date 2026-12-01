// دفترچه تلفن - local address book stored as a UTF-8 text file.
#pragma once
#include "common.h"

struct Contact {
    std::wstring name;      // نام و نام خانوادگی
    std::wstring phone;     // تلفن همراه
    std::wstring phone2;    // تلفن ثابت
    std::wstring address;   // آدرس
    std::wstring note;      // توضیحات
    std::wstring group;     // گروه (خانواده، دوستان، محل کار ...)
};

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
