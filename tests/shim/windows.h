#pragma once
// Minimal Windows shim used only by the Linux logic tests (tests/run_logic_test.sh)
#include <string>
#include <cstdint>
#include <cstdio>
#include <ctime>
typedef unsigned int UINT;
typedef int INT;
typedef unsigned int DWORD;
#define CP_UTF8 65001
#define CP_ACP 0
#define SW_SHOWNORMAL 1
typedef void* HANDLE;
struct SYSTEMTIME { unsigned short wYear, wMonth, wDayOfWeek, wDay, wHour, wMinute, wSecond; };
inline void GetLocalTime(SYSTEMTIME* st) {
    time_t t = time(nullptr);
    struct tm lt;
    localtime_r(&t, &lt);
    st->wYear = lt.tm_year + 1900; st->wMonth = lt.tm_mon + 1; st->wDay = lt.tm_mday;
    st->wHour = lt.tm_hour; st->wMinute = lt.tm_min; st->wSecond = lt.tm_sec;
    st->wDayOfWeek = lt.tm_wday;
}
inline unsigned long long GetTickCount64() { return (unsigned long long)time(nullptr) * 1000ULL; }
// --- extra shims used by util.cpp / dates.cpp under the Linux tests ---------
#include <vector>
#include <cwchar>
#define MAX_PATH 260
#define FILE_ATTRIBUTE_DIRECTORY 0x10
#define FILE_ATTRIBUTE_NORMAL 0x80
#define INVALID_FILE_ATTRIBUTES ((DWORD)-1)
#define INVALID_HANDLE_VALUE ((HANDLE)-1)
#define GENERIC_READ 0x80000000
#define GENERIC_WRITE 0x40000000
#define CREATE_ALWAYS 2
#define CREATE_EXISTING 3
#define OPEN_EXISTING 3
#define FILE_SHARE_READ 1
#define MOVEFILE_REPLACE_EXISTING 1
#define ERROR_ALREADY_EXISTS 183
#define ERROR_SUCCESS 0L
#define CSIDL_APPDATA 0x001a
#define HKEY_CURRENT_USER ((void*)0x80000001)
#define KEY_SET_VALUE 2
#define REG_SZ 1
typedef long LSTATUS;
typedef int BOOL;
#ifndef TRUE
#define TRUE 1
#endif
#define FALSE 0
#define SUCCEEDED(hr) ((long)(hr) >= 0)
#define FAILED(hr) ((long)(hr) < 0)

typedef long LONG;
typedef unsigned long ULONG;
typedef struct { unsigned long dwLowDateTime, dwHighDateTime; } FILETIME;
struct WIN32_FIND_DATAW { DWORD dwFileAttributes; wchar_t cFileName[MAX_PATH]; };
struct LARGE_INTEGER { long long QuadPart; };
struct SECURITY_ATTRIBUTES;
inline int MultiByteToWideChar(UINT, DWORD, const char* s, int n, wchar_t* out, int outn) {
    if (!out) return n;
    for (int i = 0; i < n; i++) out[i] = (wchar_t)(unsigned char)s[i];
    return n;
}
inline int WideCharToMultiByte(UINT, DWORD, const wchar_t* s, int n, char* out, int outn, const char*, int*) {
    if (!out) return n;
    for (int i = 0; i < n; i++) out[i] = (char)s[i];
    return n;
}
inline DWORD GetModuleFileNameW(void*, wchar_t* buf, DWORD n) { wcscpy(buf, L"/tmp/azanyar"); return 12; }
inline int SHGetFolderPathW(void*, int, void*, int, wchar_t* buf) { wcscpy(buf, L"/tmp/azanyar-data"); return 0; }
inline DWORD GetFileAttributesW(const wchar_t*) { return INVALID_FILE_ATTRIBUTES; }
inline int CreateDirectoryW(const wchar_t*, void*) { return 0; }
inline DWORD GetLastError() { return 0; }
inline HANDLE CreateFileW(const wchar_t*, DWORD, DWORD, void*, DWORD, DWORD, void*) { return INVALID_HANDLE_VALUE; }
inline int GetFileSizeEx(HANDLE, LARGE_INTEGER*) { return 0; }
inline int ReadFile(HANDLE, void*, DWORD, DWORD* read, void*) { *read = 0; return 1; }
inline int WriteFile(HANDLE, const void*, DWORD, DWORD* written, void*) { *written = 0; return 1; }
inline int CloseHandle(HANDLE) { return 1; }
inline int MoveFileExW(const wchar_t*, const wchar_t*, DWORD) { return 1; }
inline HANDLE FindFirstFileW(const wchar_t*, WIN32_FIND_DATAW*) { return INVALID_HANDLE_VALUE; }
inline int FindNextFileW(HANDLE, WIN32_FIND_DATAW*) { return 0; }
inline int FindClose(HANDLE) { return 1; }
inline int CopyFileW(const wchar_t*, const wchar_t*, int) { return 0; }
// --- CRT compatibility shims ------------------------------------------------
#include <cstdarg>
#include <cstdlib>
#define _vsnwprintf vswprintf
inline double _wtof(const wchar_t* s) { return wcstod(s, nullptr); }
