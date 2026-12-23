// The window, messages, timers and process calls of the host code, over plat.h.
#include <algorithm>
#include <cstdlib>
#include <ctime>
#include <deque>
#include <filesystem>
#include <map>
#include "plat.h"
#include "gdi_internal.h"
#include "plat.h"

namespace {
WinWindow gWindow;
std::map<std::wstring, WNDPROC>& classes() { static std::map<std::wstring, WNDPROC> c; return c; }
std::deque<MSG> gQueue;
std::string narrow(LPCWSTR text) {                       // UTF-8, with '/' separators
    std::string out;
    for (; text && *text; ++text) {
        unsigned c = unsigned(*text);
        if (c == '\\') c = '/';
        if (c < 0x80) out += char(c);
        else if (c < 0x800) { out += char(0xC0 | c >> 6); out += char(0x80 | (c & 63)); }
        else { out += char(0xE0 | c >> 12); out += char(0x80 | ((c >> 6) & 63)); out += char(0x80 | (c & 63)); }
    }
    return out;
}
void copyWide(LPWSTR out, size_t capacity, const std::string& text) {
    size_t n = std::min(capacity ? capacity - 1 : 0, text.size());
    for (size_t i = 0; i < n; ++i) out[i] = static_cast<unsigned char>(text[i]);
    if (capacity) out[n] = 0;
}
}

BOOL RegisterClassW(const WNDCLASSW* c) { classes()[c->lpszClassName] = c->lpfnWndProc; return TRUE; }
HWND CreateWindowExW(DWORD ex, LPCWSTR name, LPCWSTR, DWORD style, int, int, int, int, HWND, HMENU, HINSTANCE, LPVOID) {
    gWindow.proc = classes()[name]; gWindow.style = style; gWindow.exStyle = ex;
    GetDC(nullptr);
    SendMessageW(&gWindow, WM_CREATE, 0, 0);
    return &gWindow;
}
LRESULT DefWindowProcW(HWND, UINT, WPARAM, LPARAM) { return 0; }
LRESULT SendMessageW(HWND w, UINT m, WPARAM a, LPARAM b) { return w && w->proc ? w->proc(w, m, a, b) : 0; }
BOOL PeekMessageW(MSG* out, HWND, UINT, UINT, UINT) {
    if (gQueue.empty() && gWindow.proc && !plat_pump(&gWindow)) PostQuitMessage(0);
    if (gQueue.empty()) return FALSE;
    *out = gQueue.front(); gQueue.pop_front(); return TRUE;
}
BOOL TranslateMessage(const MSG*) { return TRUE; }
LRESULT DispatchMessageW(const MSG* m) { return SendMessageW(m->hwnd, m->message, m->wParam, m->lParam); }
void PostQuitMessage(int code) { gQueue.push_back({&gWindow, WM_QUIT, WPARAM(code), 0, 0, {0, 0}}); }
BOOL GetClientRect(HWND, RECT* r) { *r = {0, 0, gWindow.width, gWindow.height}; return TRUE; }
BOOL GetWindowRect(HWND w, RECT* r) { return GetClientRect(w, r); }
BOOL ClientToScreen(HWND, POINT*) { return TRUE; }
BOOL ScreenToClient(HWND, POINT*) { return TRUE; }
BOOL AdjustWindowRect(RECT*, DWORD, BOOL) { return TRUE; }
BOOL SetWindowPos(HWND, HWND, int, int, int, int, UINT) { return TRUE; }
BOOL ShowWindow(HWND, int) { return TRUE; }
BOOL InvalidateRect(HWND, const RECT*, BOOL) { gWindow.dirty = true; return TRUE; }
BOOL UpdateWindow(HWND w) { if (gWindow.dirty) { gWindow.dirty = false; SendMessageW(w, WM_PAINT, 0, 0); } return TRUE; }
HDC BeginPaint(HWND, PAINTSTRUCT* p) { p->hdc = GetDC(nullptr); p->rcPaint = {0, 0, gWindow.width, gWindow.height}; return p->hdc; }
// The software renderer's frame is complete here (the GPU renderer presents on its own and never draws into the window).
BOOL EndPaint(HWND, const PAINTSTRUCT*) {
    extern bool gGpuPresented;
    if (!gGpuPresented && gScreenDC.bitmap) plat_present(gScreenDC.bitmap->pixels, gScreenDC.bitmap->w, gScreenDC.bitmap->h);
    gGpuPresented = false;
    return TRUE;
}
bool gGpuPresented = false;
LONG_PTR GetWindowLongPtrW(HWND, int index) { return index == GWL_STYLE ? gWindow.style : index == GWL_EXSTYLE ? gWindow.exStyle : gWindow.user; }
LONG_PTR SetWindowLongPtrW(HWND, int index, LONG_PTR v) {
    LONG_PTR* slot = index == GWL_STYLE ? &gWindow.style : index == GWL_EXSTYLE ? &gWindow.exStyle : &gWindow.user;
    LONG_PTR old = *slot; *slot = v; return old;
}
BOOL SetWindowTextW(HWND, LPCWSTR) { return TRUE; }
BOOL IsIconic(HWND) { return FALSE; }
BOOL IsWindowVisible(HWND) { return TRUE; }
BOOL SetForegroundWindow(HWND) { return TRUE; }
HWND GetForegroundWindow() { return &gWindow; }
HWND SetCapture(HWND) { return nullptr; }
BOOL ReleaseCapture() { return TRUE; }
BOOL ClipCursor(const RECT*) { return TRUE; }
BOOL SetCursorPos(int, int) { return TRUE; }
BOOL GetCursorPos(POINT* p) { *p = {0, 0}; return TRUE; }
int ShowCursor(BOOL show) { static int count = 0; return show ? ++count : --count; }
HCURSOR SetCursor(HCURSOR) { return nullptr; }
HCURSOR LoadCursor(HINSTANCE, LPCWSTR) { return nullptr; }
HICON LoadIconW(HINSTANCE, LPCWSTR) { return nullptr; }
short GetAsyncKeyState(int) { return 0; }
short GetKeyState(int) { return 0; }
BOOL RegisterRawInputDevices(const RAWINPUTDEVICE*, UINT, UINT) { return TRUE; }
UINT GetRawInputData(HRAWINPUT, UINT, void*, UINT*, UINT) { return 0; }
UINT MapVirtualKeyW(UINT key, UINT) { return key; }
int GetKeyNameTextW(LONG, LPWSTR out, int n) { if (n) out[0] = 0; return 0; }
int GetSystemMetrics(int i) { return i == SM_CXSCREEN ? gWindow.width : gWindow.height; }
int MessageBoxA(HWND, LPCSTR text, LPCSTR title, UINT) { plat_log((std::string(title ? title : "") + ": " + (text ? text : "")).c_str()); return 1; }
int MessageBoxW(HWND, LPCWSTR text, LPCWSTR title, UINT) { return MessageBoxA(nullptr, narrow(text).c_str(), narrow(title).c_str(), 0); }
BOOL SetProcessDPIAware() { return TRUE; }
HMONITOR MonitorFromWindow(HWND, DWORD) { return nullptr; }
BOOL GetMonitorInfoW(HMONITOR, MONITORINFO* info) { info->rcMonitor = info->rcWork = {0, 0, gWindow.width, gWindow.height}; info->dwFlags = MONITORINFOF_PRIMARY; return TRUE; }
BOOL EnumDisplayMonitors(HDC, const RECT*, BOOL (*)(HMONITOR, HDC, RECT*, LPARAM), LPARAM) { return TRUE; }
BOOL EnumDisplayDevicesW(LPCWSTR, DWORD, DISPLAY_DEVICEW*, DWORD) { return FALSE; }
BOOL EnumDisplaySettingsW(LPCWSTR, DWORD, DEVMODEW*) { return FALSE; }
LONG ChangeDisplaySettingsExW(LPCWSTR, DEVMODEW*, HWND, DWORD, LPVOID) { return DISP_CHANGE_SUCCESSFUL; }
BOOL OpenClipboard(HWND) { return FALSE; }
BOOL CloseClipboard() { return TRUE; }
BOOL EmptyClipboard() { return TRUE; }
HANDLE SetClipboardData(UINT, HANDLE) { return nullptr; }
HANDLE GetClipboardData(UINT) { return nullptr; }
HGLOBAL GlobalAlloc(UINT, SIZE_T n) { return std::calloc(1, n); }
LPVOID GlobalLock(HGLOBAL g) { return g; }
BOOL GlobalUnlock(HGLOBAL) { return TRUE; }
HGLOBAL GlobalFree(HGLOBAL g) { std::free(g); return nullptr; }

ULONGLONG GetTickCount64() { return plat_ticks_us() / 1000; }
DWORD GetTickCount() { return DWORD(GetTickCount64()); }
void Sleep(DWORD ms) { plat_sleep_ms(ms); }
BOOL QueryPerformanceCounter(LARGE_INTEGER* v) { v->QuadPart = LONGLONG(plat_ticks_us()); return TRUE; }
BOOL QueryPerformanceFrequency(LARGE_INTEGER* v) { v->QuadPart = 1000000; return TRUE; }
void GetLocalTime(SYSTEMTIME* s) {
    std::time_t now = std::time(nullptr); std::tm t = *std::localtime(&now);
    *s = {WORD(t.tm_year + 1900), WORD(t.tm_mon + 1), WORD(t.tm_wday), WORD(t.tm_mday), WORD(t.tm_hour), WORD(t.tm_min), WORD(t.tm_sec), 0};
}
void GetSystemTimeAsFileTime(FILETIME* f) {
    const unsigned long long v = (unsigned long long)std::time(nullptr) * 10000000ull + 116444736000000000ull;
    f->dwLowDateTime = DWORD(v); f->dwHighDateTime = DWORD(v >> 32);
}
// The main loop's frame timer: the wait is remembered and slept when the loop waits on it.
namespace { unsigned long long gDue = 0; }
HANDLE CreateWaitableTimerW(SECURITY_ATTRIBUTES*, BOOL, LPCWSTR) { return &gDue; }
HANDLE CreateWaitableTimerExW(SECURITY_ATTRIBUTES*, LPCWSTR, DWORD, DWORD) { return &gDue; }
BOOL SetWaitableTimer(HANDLE, const LARGE_INTEGER* due, LONG, void*, void*, BOOL) {
    gDue = plat_ticks_us() + (due->QuadPart < 0 ? (unsigned long long)(-due->QuadPart) / 10 : 0); return TRUE;
}
DWORD MsgWaitForMultipleObjectsEx(DWORD count, const HANDLE*, DWORD ms, DWORD, DWORD) {
    if (count) { const auto now = plat_ticks_us(); if (gDue > now) plat_sleep_ms(unsigned((gDue - now) / 1000)); }
    else if (ms != INFINITE) plat_sleep_ms(ms);
    return WAIT_OBJECT_0;
}
DWORD WaitForSingleObject(HANDLE, DWORD) { return WAIT_OBJECT_0; }
HANDLE CreateEventW(SECURITY_ATTRIBUTES*, BOOL, BOOL, LPCWSTR) { return &gQueue; }
BOOL SetEvent(HANDLE) { return TRUE; }
BOOL CloseHandle(HANDLE) { return TRUE; }
LPWSTR GetCommandLineW() {                      // optional arguments from <root>/args.txt (self-tests)
    static std::wstring line = [] {
        std::wstring result = L"trilogy";
        if (std::FILE* f = std::fopen((std::string(plat_root()) + "/args.txt").c_str(), "rb")) {
            result += L" "; for (int c; (c = std::fgetc(f)) != EOF;) result += (c == '\n' || c == '\r') ? L' ' : wchar_t(c);
            std::fclose(f);
        }
        return result;
    }();
    return line.data();
}
// The game looks for its data four folders above the program, as in the PC release layout.
DWORD GetModuleFileNameW(HMODULE, LPWSTR out, DWORD capacity) {
    const std::string path = std::string(plat_root()) + "/a/b/c/trilogy.exe";
    copyWide(out, capacity, path); return DWORD(path.size());
}
HMODULE GetModuleHandleW(LPCWSTR) { return nullptr; }
void* GetProcAddress(HMODULE, LPCSTR) { return nullptr; }
DWORD GetEnvironmentVariableW(LPCWSTR, LPWSTR out, DWORD n) { if (n) out[0] = 0; return 0; }
wchar_t* _wgetenv(const wchar_t*) { return nullptr; }
std::FILE* _wfopen(const wchar_t* path, const wchar_t* mode) { return std::fopen(narrow(path).c_str(), narrow(mode).c_str()); }
BOOL CreateDirectoryW(LPCWSTR path, SECURITY_ATTRIBUTES*) { std::error_code e; return std::filesystem::create_directory(narrow(path), e); }
BOOL MoveFileExW(LPCWSTR from, LPCWSTR to, DWORD) {
    std::remove(narrow(to).c_str()); return std::rename(narrow(from).c_str(), narrow(to).c_str()) == 0;
}
BOOL GetFileAttributesExW(LPCWSTR path, int, void* out) {
    std::error_code e; const auto p = std::filesystem::path(narrow(path));
    if (!std::filesystem::exists(p, e)) return FALSE;
    auto* data = static_cast<WIN32_FILE_ATTRIBUTE_DATA*>(out); *data = {};
    const auto size = std::filesystem::file_size(p, e); if (!e) { data->nFileSizeLow = DWORD(size); data->nFileSizeHigh = DWORD((unsigned long long)size >> 32); }
    return TRUE;
}
DWORD GetLastError() { return 0; }
DWORD GetCurrentProcessId() { return 1; }
DWORD GetCurrentThreadId() { return 1; }
HANDLE GetCurrentProcess() { return nullptr; }
HANDLE GetCurrentThread() { return nullptr; }
int MultiByteToWideChar(UINT, DWORD, LPCSTR in, int inLength, LPWSTR out, int capacity) {
    const size_t length = inLength < 0 ? std::strlen(in) + 1 : size_t(inLength);
    int written = 0;
    for (size_t i = 0; i < length;) {
        const unsigned char c = in[i++]; unsigned code = c; int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
        if (more) code = c & (0x3F >> more);
        while (more-- && i < length) code = (code << 6) | (in[i++] & 63);
        if (capacity) { if (written >= capacity) return 0; out[written] = wchar_t(code); }
        ++written;
    }
    return written;
}
int WideCharToMultiByte(UINT, DWORD, LPCWSTR in, int inLength, LPSTR out, int capacity, LPCSTR, BOOL*) {
    const size_t length = inLength < 0 ? std::wcslen(in) + 1 : size_t(inLength);
    std::string s;
    for (size_t i = 0; i < length; ++i) {
        const unsigned c = unsigned(in[i]);
        if (c < 0x80) s += char(c);
        else if (c < 0x800) { s += char(0xC0 | c >> 6); s += char(0x80 | (c & 63)); }
        else { s += char(0xE0 | c >> 12); s += char(0x80 | ((c >> 6) & 63)); s += char(0x80 | (c & 63)); }
    }
    if (!capacity) return int(s.size());
    if (int(s.size()) > capacity) return 0;
    std::memcpy(out, s.data(), s.size()); return int(s.size());
}
BOOL DestroyWindow(HWND) { return TRUE; }
HINSTANCE ShellExecuteW(HWND, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, int) { return nullptr; }
SIZE_T GlobalSize(HGLOBAL) { return 0; }
HMODULE LoadLibraryExW(LPCWSTR, HANDLE, DWORD) { return nullptr; }
BOOL FreeLibrary(HMODULE) { return TRUE; }
LPWSTR* CommandLineToArgvW(LPCWSTR line, int* count) {
    static std::vector<std::wstring> words; static std::vector<LPWSTR> pointers;
    words.clear(); pointers.clear();
    std::wstring word; bool quoted = false;
    for (; *line; ++line) {
        if (*line == L'"') quoted = !quoted;
        else if (*line == L' ' && !quoted) { if (!word.empty()) words.push_back(word); word.clear(); }
        else word += *line;
    }
    if (!word.empty()) words.push_back(word);
    for (auto& w : words) pointers.push_back(w.data());
    *count = int(words.size()); return pointers.data();
}
HANDLE LocalFree(HANDLE) { return nullptr; }
int WinMain(HINSTANCE, HINSTANCE, LPSTR, int);
int plat_run_game() { return WinMain(nullptr, nullptr, nullptr, 1); }
