#pragma once
// Minimal Windows shim used only by the Linux logic tests (tests/run_logic_test.sh)
#include <string>
#include <cstdint>
#include <cstdio>
#include <ctime>
typedef unsigned int UINT;
typedef unsigned short UINT16;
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

// popup menus (only the title-bar hamburger button uses them)
typedef void* HWND;
typedef void* HMENU;
struct POINT { long x, y; };
struct RECT { long left, top, right, bottom; };
inline HMENU LoadMenuW(void*, const wchar_t*) { return (HMENU)1; }
inline HMENU GetSubMenu(HMENU, int) { return (HMENU)2; }
inline unsigned long CheckMenuItem(HMENU, unsigned, unsigned) { return 0; }
inline int TrackPopupMenu(HMENU, unsigned, int, int, int, HWND, const RECT*) { return 1; }
inline int DestroyMenu(HMENU) { return 1; }
inline int GetWindowRect(HWND, RECT* r) { if (r) { r->left = 0; r->top = 0; r->right = 1240; r->bottom = 820; } return 1; }
inline int GetCursorPos(POINT* p) { if (p) { p->x = 0; p->y = 0; } return 1; }
inline void* GetModuleHandleW(const wchar_t*) { return nullptr; }
#define MAKEINTRESOURCEW(x) ((const wchar_t*)(size_t)(x))
#define TPM_LEFTALIGN 0
#define TPM_TOPALIGN 0
#define TPM_RIGHTBUTTON 2
#define TPM_BOTTOMALIGN 0x20
#define MF_BYCOMMAND 0
#define MF_CHECKED 8

#define KEY_SET_VALUE 2
#define KEY_QUERY_VALUE 1
#define HKEY_CURRENT_USER ((void*)0x80000001)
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
// --- additional shims for the preview harness ------------------------------
typedef unsigned char BYTE;
typedef unsigned long long ULONGLONG;
typedef void* HWND;
typedef void* HICON;
typedef void* HMENU;
typedef void* HKEY;
#define VK_BACK 0x08
#define VK_RETURN 0x0D
#define VK_ESCAPE 0x1B
#define WM_APP 0x8000
#define WM_CLOSE 0x0010
#define WM_COMMAND 0x0111
#define WM_TIMER 0x0113
#define WM_PAINT 0x000F
#define WM_USER 0x0400
#define MF_BYCOMMAND 0
#define MF_CHECKED 8
#define MF_UNCHECKED 0
#define IDOK 1
#define IDCANCEL 2
inline void ShellExecuteW(void*, const wchar_t*, const wchar_t*, const wchar_t*, const wchar_t*, int) {}
inline void PostMessageW(HWND, unsigned, unsigned long long, long long) {}
inline void SetWindowTextW(HWND, const wchar_t*) {}
#ifndef AZANYAR_PREVIEW_TICK
#define AZANYAR_PREVIEW_TICK

#endif
inline int MessageBoxW(HWND, const wchar_t*, const wchar_t*, unsigned) { return 1; }

inline int GetClientRect(HWND, RECT* r) { r->left=0;r->top=0;r->right=1240;r->bottom=820; return 1; }

#define SW_MINIMIZE 6
#define SW_HIDE 0
#define SW_SHOW 5
#define OFN_FILEMUSTEXIST 0x1000
#define OFN_PATHMUSTEXIST 0x0800
struct OPENFILENAMEW {
    unsigned long lStructSize; HWND hwndOwner; wchar_t* lpstrFile; unsigned long nMaxFile;
    const wchar_t* lpstrFilter; const wchar_t* lpstrTitle; unsigned long Flags;
};
inline int GetOpenFileNameW(OPENFILENAMEW*) { return 0; }
inline void ShowWindow(HWND, int) {}
inline int SetForegroundWindow(HWND) { return 1; }
#include <cwchar>
inline int _wcsicmp(const wchar_t* a, const wchar_t* b) { return wcscmp(a, b); }
inline long RegOpenKeyExW(void*, const wchar_t*, unsigned long, unsigned long, void**) { return 1; }
inline long RegSetValueExW(void*, const wchar_t*, unsigned long, unsigned long, const unsigned char*, unsigned long) { return 1; }
inline long RegQueryValueExW(void*, const wchar_t*, unsigned long*, unsigned long*, unsigned char* data, unsigned long* size) {
    if (data && size && *size >= 4) { *(unsigned long*)data = 1; *size = 4; }
    return 0;
}
inline long RegCloseKey(void*) { return 0; }
inline long RegDeleteValueW(void*, const wchar_t*) { return 1; }
