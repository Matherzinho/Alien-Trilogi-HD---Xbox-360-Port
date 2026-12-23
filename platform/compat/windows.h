// The part of the Windows API that Alien Trilogy's host code uses, for builds without Windows (Xbox 360, Linux test).
// GDI draws into 32-bit memory bitmaps (gdi.cpp); the window is one fixed screen (win.cpp).
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <string>

#define WINAPI
#define CALLBACK
#define APIENTRY
#define __declspec(x)
#define __stdcall
typedef int BOOL; typedef unsigned char BYTE; typedef std::uint16_t WORD; typedef unsigned long DWORD;
typedef unsigned int UINT; typedef std::uint32_t UINT32; typedef long LONG; typedef unsigned long ULONG;
typedef long long LONGLONG; typedef unsigned long long ULONGLONG; typedef std::size_t SIZE_T;
typedef std::uintptr_t WPARAM, UINT_PTR, ULONG_PTR, DWORD_PTR; typedef std::intptr_t LPARAM, LRESULT, INT_PTR, LONG_PTR;
typedef long HRESULT; typedef wchar_t WCHAR; typedef char CHAR;
typedef wchar_t* LPWSTR; typedef const wchar_t* LPCWSTR; typedef char* LPSTR; typedef const char* LPCSTR;
typedef void* LPVOID; typedef void* PVOID; typedef void* HANDLE;
struct WinObject; struct WinDC; struct WinWindow;
typedef WinObject* HGDIOBJ; typedef WinObject* HBRUSH; typedef WinObject* HPEN; typedef WinObject* HFONT; typedef WinObject* HBITMAP;
typedef WinDC* HDC; typedef WinWindow* HWND;
typedef void *HINSTANCE, *HMODULE, *HMONITOR, *HMENU, *HICON, *HCURSOR, *HRAWINPUT, *HGLOBAL;
typedef DWORD COLORREF;
#define TRUE 1
#define FALSE 0
#define INFINITE 0xffffffffu
#define MAX_PATH 260
#define INVALID_HANDLE_VALUE ((HANDLE)(std::intptr_t)-1)
#define FAILED(x) ((HRESULT)(x)<0)
#define SUCCEEDED(x) ((HRESULT)(x)>=0)

struct RECT { LONG left, top, right, bottom; };
struct POINT { LONG x, y; };
struct SIZE { LONG cx, cy; };
typedef RECT* LPRECT;
union LARGE_INTEGER { struct { DWORD LowPart; LONG HighPart; }; LONGLONG QuadPart; };
struct FILETIME { DWORD dwLowDateTime, dwHighDateTime; };
struct SYSTEMTIME { WORD wYear, wMonth, wDayOfWeek, wDay, wHour, wMinute, wSecond, wMilliseconds; };
struct MSG { HWND hwnd; UINT message; WPARAM wParam; LPARAM lParam; DWORD time; POINT pt; };
typedef LRESULT (*WNDPROC)(HWND, UINT, WPARAM, LPARAM);
struct WNDCLASSW { UINT style; WNDPROC lpfnWndProc; int cbClsExtra, cbWndExtra; HINSTANCE hInstance; HICON hIcon; HCURSOR hCursor; HBRUSH hbrBackground; LPCWSTR lpszMenuName, lpszClassName; };
struct PAINTSTRUCT { HDC hdc; BOOL fErase; RECT rcPaint; };
struct MINMAXINFO { POINT ptReserved, ptMaxSize, ptMaxPosition, ptMinTrackSize, ptMaxTrackSize; };
struct BITMAPFILEHEADER { std::uint16_t bfType; std::uint32_t bfSize; std::uint16_t bfReserved1, bfReserved2; std::uint32_t bfOffBits; } __attribute__((packed));
struct BITMAPINFOHEADER { std::uint32_t biSize; std::int32_t biWidth, biHeight; std::uint16_t biPlanes, biBitCount; std::uint32_t biCompression, biSizeImage; std::int32_t biXPelsPerMeter, biYPelsPerMeter; std::uint32_t biClrUsed, biClrImportant; };
struct BITMAPINFO { BITMAPINFOHEADER bmiHeader; std::uint32_t bmiColors[1]; };
struct BITMAP { LONG bmType, bmWidth, bmHeight, bmWidthBytes; WORD bmPlanes, bmBitsPixel; void* bmBits; };
struct BLENDFUNCTION { BYTE BlendOp, BlendFlags, SourceConstantAlpha, AlphaFormat; };
struct MONITORINFO { DWORD cbSize; RECT rcMonitor, rcWork; DWORD dwFlags; };
struct MONITORINFOEXW : MONITORINFO { WCHAR szDevice[32]; };
struct DEVMODEW { WCHAR dmDeviceName[32]; WORD dmSize; DWORD dmFields, dmPelsWidth, dmPelsHeight, dmBitsPerPel, dmDisplayFrequency; };
struct DISPLAY_DEVICEW { DWORD cb; WCHAR DeviceName[32], DeviceString[128]; DWORD StateFlags; WCHAR DeviceID[128], DeviceKey[128]; };
struct RAWINPUTDEVICE { WORD usUsagePage, usUsage; DWORD dwFlags; HWND hwndTarget; };
struct RAWINPUTHEADER { DWORD dwType, dwSize; HANDLE hDevice; WPARAM wParam; };
struct RAWMOUSE { WORD usFlags; LONG lLastX, lLastY; };
struct RAWINPUT { RAWINPUTHEADER header; union { RAWMOUSE mouse; } data; };
struct WIN32_FILE_ATTRIBUTE_DATA { DWORD dwFileAttributes; FILETIME ftCreationTime, ftLastAccessTime, ftLastWriteTime; DWORD nFileSizeHigh, nFileSizeLow; };
struct SECURITY_ATTRIBUTES { DWORD nLength; void* lpSecurityDescriptor; BOOL bInheritHandle; };

#define RGB(r,g,b) ((COLORREF)(((BYTE)(r))|((WORD)((BYTE)(g))<<8)|(((DWORD)(BYTE)(b))<<16)))
#define GetRValue(c) ((BYTE)(c))
#define GetGValue(c) ((BYTE)((c)>>8))
#define GetBValue(c) ((BYTE)((c)>>16))
#define LOWORD(v) ((WORD)((DWORD_PTR)(v)&0xffff))
#define HIWORD(v) ((WORD)(((DWORD_PTR)(v)>>16)&0xffff))
#define MAKELPARAM(l,h) ((LPARAM)(DWORD)((WORD)(l)|((DWORD)(WORD)(h)<<16)))
#define MAKEWPARAM(l,h) ((WPARAM)(DWORD)((WORD)(l)|((DWORD)(WORD)(h)<<16)))
#define GET_WHEEL_DELTA_WPARAM(w) ((short)HIWORD(w))
#define GET_XBUTTON_WPARAM(w) HIWORD(w)
#define MAKEINTRESOURCEW(i) ((LPWSTR)(ULONG_PTR)(WORD)(i))

enum : int {
 VK_LBUTTON=1, VK_RBUTTON=2, VK_MBUTTON=4, VK_XBUTTON1=5, VK_XBUTTON2=6, VK_BACK=8, VK_TAB=9, VK_RETURN=13,
 VK_SHIFT=16, VK_CONTROL=17, VK_MENU=18, VK_PAUSE=19, VK_CAPITAL=20, VK_ESCAPE=27, VK_SPACE=32, VK_PRIOR=33, VK_NEXT=34,
 VK_END=35, VK_HOME=36, VK_LEFT=37, VK_UP=38, VK_RIGHT=39, VK_DOWN=40, VK_SNAPSHOT=44, VK_INSERT=45, VK_DELETE=46,
 VK_F1=112, VK_F2, VK_F3, VK_F4, VK_F5, VK_F6, VK_F7, VK_F8, VK_F9, VK_F10, VK_F11, VK_F12,
 VK_OEM_1=186, VK_OEM_PLUS=187, VK_OEM_COMMA=188, VK_OEM_MINUS=189, VK_OEM_PERIOD=190, VK_OEM_2=191, VK_OEM_3=192,
 VK_OEM_4=219, VK_OEM_5=220, VK_OEM_6=221, VK_OEM_7=222 };
enum : UINT {
 WM_CREATE=1, WM_DESTROY=2, WM_MOVE=3, WM_SIZE=5, WM_SETFOCUS=7, WM_KILLFOCUS=8, WM_PAINT=15, WM_CLOSE=16, WM_QUIT=18,
 WM_ERASEBKGND=20, WM_ACTIVATEAPP=28, WM_SETCURSOR=32, WM_GETMINMAXINFO=36, WM_DISPLAYCHANGE=126, WM_INPUT=255,
 WM_KEYDOWN=256, WM_KEYUP=257, WM_CHAR=258, WM_SYSKEYDOWN=260, WM_SYSKEYUP=261, WM_MOUSEMOVE=512, WM_LBUTTONDOWN=513,
 WM_LBUTTONUP=514, WM_RBUTTONDOWN=516, WM_RBUTTONUP=517, WM_MBUTTONDOWN=519, WM_MBUTTONUP=520, WM_MOUSEWHEEL=522,
 WM_XBUTTONDOWN=523, WM_XBUTTONUP=524, WM_DPICHANGED=736 };
enum : DWORD { WS_OVERLAPPEDWINDOW=0x00CF0000, WS_VISIBLE=0x10000000, WS_POPUP=0x80000000, WS_CAPTION=0x00C00000, WS_EX_TOPMOST=8 };
#define CW_USEDEFAULT ((int)0x80000000)
enum { SW_HIDE=0, SW_SHOWNORMAL=1, SW_MINIMIZE=6, SW_RESTORE=9, GWL_STYLE=-16, GWL_EXSTYLE=-20, SM_CXSCREEN=0, SM_CYSCREEN=1 };
enum { SWP_NOMOVE=2, SWP_NOZORDER=4, SWP_NOACTIVATE=16, SWP_FRAMECHANGED=32 };
#define HWND_TOPMOST ((HWND)(std::intptr_t)-1)
#define HWND_TOP ((HWND)0)
#define HWND_NOTOPMOST ((HWND)(std::intptr_t)-2)
enum { PM_REMOVE=1, MK_LBUTTON=1, QS_ALLINPUT=0x4FF, MWMO_INPUTAVAILABLE=4, WAIT_OBJECT_0=0, MB_ICONERROR=16, CP_UTF8=65001 };
#define WAIT_FAILED 0xffffffffu
enum { BLACK_BRUSH=4, WHITE_BRUSH=0, NULL_BRUSH=5, NULL_PEN=8, DEFAULT_GUI_FONT=17 };
enum { PS_SOLID=0, TRANSPARENT=1, OPAQUE=2, COLORONCOLOR=3, HALFTONE=4, DIB_RGB_COLORS=0, BI_RGB=0, AC_SRC_OVER=0, AC_SRC_ALPHA=1 };
#define SRCCOPY 0x00CC0020u
enum { DT_LEFT=0, DT_CENTER=1, DT_RIGHT=2, DT_VCENTER=4, DT_BOTTOM=8, DT_WORDBREAK=16, DT_SINGLELINE=32, DT_CALCRECT=1024 };
enum { FW_NORMAL=400, FW_BOLD=700, DEFAULT_CHARSET=1, SHIFTJIS_CHARSET=128, OUT_DEFAULT_PRECIS=0, CLIP_DEFAULT_PRECIS=0,
       CLEARTYPE_QUALITY=5, NONANTIALIASED_QUALITY=3, ANTIALIASED_QUALITY=4, FF_MODERN=48 };
enum { RID_INPUT=0x10000003, RIM_TYPEMOUSE=0, MOUSE_MOVE_ABSOLUTE=1, MONITORINFOF_PRIMARY=1, EDD_GET_DEVICE_INTERFACE_NAME=1,
       DISPLAY_DEVICE_PRIMARY_DEVICE=4, DM_PELSWIDTH=0x80000, DM_PELSHEIGHT=0x100000, CDS_FULLSCREEN=4, DISP_CHANGE_SUCCESSFUL=0 };
#define GENERIC_READ 0x80000000u
#define GENERIC_WRITE 0x40000000u
enum { FILE_SHARE_READ=1, FILE_SHARE_DELETE=4, CREATE_ALWAYS=2, OPEN_ALWAYS=4, FILE_ATTRIBUTE_NORMAL=128, FILE_APPEND_DATA=4,
       MOVEFILE_REPLACE_EXISTING=1, MOVEFILE_WRITE_THROUGH=8, ERROR_ALREADY_EXISTS=183, GMEM_MOVEABLE=2, CF_UNICODETEXT=13 };
#define IDC_ARROW MAKEINTRESOURCEW(32512)

// GDI (gdi.cpp)
HDC CreateCompatibleDC(HDC);
BOOL DeleteDC(HDC);
HDC GetDC(HWND);
int ReleaseDC(HWND, HDC);
HBITMAP CreateDIBSection(HDC, const BITMAPINFO*, UINT, void**, HANDLE, DWORD);
HBITMAP CreateCompatibleBitmap(HDC, int, int);
HBITMAP CreateBitmap(int, int, UINT, UINT, const void*);
HBRUSH CreateSolidBrush(COLORREF);
HPEN CreatePen(int, int, COLORREF);
HFONT CreateFontW(int, int, int, int, int, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, LPCWSTR);
HGDIOBJ GetStockObject(int);
HGDIOBJ SelectObject(HDC, HGDIOBJ);
BOOL DeleteObject(HGDIOBJ);
int FillRect(HDC, const RECT*, HBRUSH);
BOOL Rectangle(HDC, int, int, int, int);
BOOL Ellipse(HDC, int, int, int, int);
BOOL Polygon(HDC, const POINT*, int);
BOOL Polyline(HDC, const POINT*, int);
BOOL MoveToEx(HDC, int, int, POINT*);
BOOL LineTo(HDC, int, int);
COLORREF SetPixel(HDC, int, int, COLORREF);
int SetBkMode(HDC, int);
COLORREF SetBkColor(HDC, COLORREF);
COLORREF SetTextColor(HDC, COLORREF);
BOOL TextOutW(HDC, int, int, LPCWSTR, int);
int DrawTextW(HDC, LPCWSTR, int, RECT*, UINT);
BOOL GetTextExtentPoint32W(HDC, LPCWSTR, int, SIZE*);
int GetTextFaceW(HDC, int, LPWSTR);
int SetStretchBltMode(HDC, int);
int StretchDIBits(HDC, int, int, int, int, int, int, int, int, const void*, const BITMAPINFO*, UINT, DWORD);
int SetDIBitsToDevice(HDC, int, int, DWORD, DWORD, int, int, UINT, UINT, const void*, const BITMAPINFO*, UINT);
BOOL BitBlt(HDC, int, int, int, int, HDC, int, int, DWORD);
BOOL StretchBlt(HDC, int, int, int, int, HDC, int, int, int, int, DWORD);
BOOL AlphaBlend(HDC, int, int, int, int, HDC, int, int, int, int, BLENDFUNCTION);
int GetDIBits(HDC, HBITMAP, UINT, UINT, void*, BITMAPINFO*, UINT);
LONG GetBitmapBits(HBITMAP, LONG, void*);

BOOL GdiFlush();
int SaveDC(HDC);
BOOL RestoreDC(HDC, int);
int IntersectClipRect(HDC, int, int, int, int);
BOOL RoundRect(HDC, int, int, int, int, int, int);
int FrameRect(HDC, const RECT*, HBRUSH);
BOOL PlgBlt(HDC, const POINT*, HDC, int, int, int, int, HBITMAP, int, int);

// Window, messages, input (win.cpp)
BOOL RegisterClassW(const WNDCLASSW*);
HWND CreateWindowExW(DWORD, LPCWSTR, LPCWSTR, DWORD, int, int, int, int, HWND, HMENU, HINSTANCE, LPVOID);
#define CreateWindowW(c,t,s,x,y,w,h,p,m,i,a) CreateWindowExW(0,c,t,s,x,y,w,h,p,m,i,a)
LRESULT DefWindowProcW(HWND, UINT, WPARAM, LPARAM);
LRESULT SendMessageW(HWND, UINT, WPARAM, LPARAM);
BOOL PeekMessageW(MSG*, HWND, UINT, UINT, UINT);
BOOL TranslateMessage(const MSG*);
LRESULT DispatchMessageW(const MSG*);
void PostQuitMessage(int);
BOOL GetClientRect(HWND, RECT*);
BOOL GetWindowRect(HWND, RECT*);
BOOL ClientToScreen(HWND, POINT*);
BOOL ScreenToClient(HWND, POINT*);
BOOL AdjustWindowRect(RECT*, DWORD, BOOL);
BOOL SetWindowPos(HWND, HWND, int, int, int, int, UINT);
BOOL ShowWindow(HWND, int);
BOOL UpdateWindow(HWND);
BOOL InvalidateRect(HWND, const RECT*, BOOL);
HDC BeginPaint(HWND, PAINTSTRUCT*);
BOOL EndPaint(HWND, const PAINTSTRUCT*);
LONG_PTR GetWindowLongPtrW(HWND, int);
LONG_PTR SetWindowLongPtrW(HWND, int, LONG_PTR);
BOOL SetWindowTextW(HWND, LPCWSTR);
BOOL IsIconic(HWND);
BOOL IsWindowVisible(HWND);
BOOL SetForegroundWindow(HWND);
HWND GetForegroundWindow();
HWND SetCapture(HWND);
BOOL ReleaseCapture();
BOOL ClipCursor(const RECT*);
BOOL SetCursorPos(int, int);
BOOL GetCursorPos(POINT*);
int ShowCursor(BOOL);
HCURSOR SetCursor(HCURSOR);
HCURSOR LoadCursor(HINSTANCE, LPCWSTR);
#define LoadCursorW LoadCursor
HICON LoadIconW(HINSTANCE, LPCWSTR);
short GetAsyncKeyState(int);
short GetKeyState(int);
BOOL RegisterRawInputDevices(const RAWINPUTDEVICE*, UINT, UINT);
UINT GetRawInputData(HRAWINPUT, UINT, void*, UINT*, UINT);
UINT MapVirtualKeyW(UINT, UINT);
int GetKeyNameTextW(LONG, LPWSTR, int);
enum { MAPVK_VK_TO_VSC=0 };
int GetSystemMetrics(int);
int MessageBoxA(HWND, LPCSTR, LPCSTR, UINT);
int MessageBoxW(HWND, LPCWSTR, LPCWSTR, UINT);
BOOL SetProcessDPIAware();
HMONITOR MonitorFromWindow(HWND, DWORD);
BOOL GetMonitorInfoW(HMONITOR, MONITORINFO*);
enum { MONITOR_DEFAULTTONEAREST=2, MONITOR_DEFAULTTOPRIMARY=1, ENUM_CURRENT_SETTINGS=-1 };
BOOL EnumDisplayMonitors(HDC, const RECT*, BOOL (*)(HMONITOR, HDC, RECT*, LPARAM), LPARAM);
BOOL EnumDisplayDevicesW(LPCWSTR, DWORD, DISPLAY_DEVICEW*, DWORD);
BOOL EnumDisplaySettingsW(LPCWSTR, DWORD, DEVMODEW*);
LONG ChangeDisplaySettingsExW(LPCWSTR, DEVMODEW*, HWND, DWORD, LPVOID);
BOOL OpenClipboard(HWND);
BOOL CloseClipboard();
BOOL EmptyClipboard();
HANDLE SetClipboardData(UINT, HANDLE);
HANDLE GetClipboardData(UINT);
HGLOBAL GlobalAlloc(UINT, SIZE_T);
LPVOID GlobalLock(HGLOBAL);
BOOL GlobalUnlock(HGLOBAL);
HGLOBAL GlobalFree(HGLOBAL);

// Time, process, files (win.cpp)
ULONGLONG GetTickCount64();
DWORD GetTickCount();
void Sleep(DWORD);
BOOL QueryPerformanceCounter(LARGE_INTEGER*);
BOOL QueryPerformanceFrequency(LARGE_INTEGER*);
void GetLocalTime(SYSTEMTIME*);
void GetSystemTimeAsFileTime(FILETIME*);
HANDLE CreateWaitableTimerW(SECURITY_ATTRIBUTES*, BOOL, LPCWSTR);
HANDLE CreateWaitableTimerExW(SECURITY_ATTRIBUTES*, LPCWSTR, DWORD, DWORD);
enum { TIMER_ALL_ACCESS=0x1F0003, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION=2 };
BOOL SetWaitableTimer(HANDLE, const LARGE_INTEGER*, LONG, void*, void*, BOOL);
DWORD MsgWaitForMultipleObjectsEx(DWORD, const HANDLE*, DWORD, DWORD, DWORD);
DWORD WaitForSingleObject(HANDLE, DWORD);
HANDLE CreateEventW(SECURITY_ATTRIBUTES*, BOOL, BOOL, LPCWSTR);
BOOL SetEvent(HANDLE);
BOOL CloseHandle(HANDLE);
LPWSTR GetCommandLineW();
DWORD GetModuleFileNameW(HMODULE, LPWSTR, DWORD);
HMODULE GetModuleHandleW(LPCWSTR);
void* GetProcAddress(HMODULE, LPCSTR);
DWORD GetEnvironmentVariableW(LPCWSTR, LPWSTR, DWORD);
wchar_t* _wgetenv(const wchar_t*);
std::FILE* _wfopen(const wchar_t*, const wchar_t*);
BOOL CreateDirectoryW(LPCWSTR, SECURITY_ATTRIBUTES*);
BOOL MoveFileExW(LPCWSTR, LPCWSTR, DWORD);
BOOL GetFileAttributesExW(LPCWSTR, int, void*);
enum { GetFileExInfoStandard=0 };
DWORD GetLastError();
DWORD GetCurrentProcessId();
DWORD GetCurrentThreadId();
HANDLE GetCurrentProcess();
HANDLE GetCurrentThread();
int MultiByteToWideChar(UINT, DWORD, LPCSTR, int, LPWSTR, int);
int WideCharToMultiByte(UINT, DWORD, LPCWSTR, int, LPSTR, int, LPCSTR, BOOL*);
BOOL DestroyWindow(HWND);
inline BOOL EqualRect(const RECT* a, const RECT* b) { return a->left == b->left && a->top == b->top && a->right == b->right && a->bottom == b->bottom; }
HINSTANCE ShellExecuteW(HWND, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, int);
SIZE_T GlobalSize(HGLOBAL);
#define swprintf_s(buffer, ...) std::swprintf((buffer), sizeof(buffer) / sizeof((buffer)[0]), __VA_ARGS__)
enum { XBUTTON1 = 1, XBUTTON2 = 2, LOAD_LIBRARY_SEARCH_SYSTEM32 = 0x800 };
#define DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 ((HANDLE)(std::intptr_t)-4)
HMODULE LoadLibraryExW(LPCWSTR, HANDLE, DWORD);
BOOL FreeLibrary(HMODULE);
LPWSTR* CommandLineToArgvW(LPCWSTR, int*);
HANDLE LocalFree(HANDLE);
// std::filesystem::path is narrow outside Windows.
inline std::wstring widen(const char* s) { std::wstring out; while (*s) out += static_cast<unsigned char>(*s++); return out; }
inline BOOL MoveFileExW(const char* a, const char* b, DWORD f) { return MoveFileExW(widen(a).c_str(), widen(b).c_str(), f); }
inline BOOL CreateDirectoryW(const char* a, SECURITY_ATTRIBUTES* s) { return CreateDirectoryW(widen(a).c_str(), s); }
inline BOOL GetFileAttributesExW(const char* a, int level, void* out) { return GetFileAttributesExW(widen(a).c_str(), level, out); }
inline std::FILE* _wfopen(const char* a, const wchar_t* mode) { return _wfopen(widen(a).c_str(), mode); }
inline HINSTANCE ShellExecuteW(HWND h, LPCWSTR v, const char*, LPCWSTR a, LPCWSTR b, int s) { return ShellExecuteW(h, v, static_cast<LPCWSTR>(nullptr), a, b, s); }
// A top-down 32-bit BMP from native 0xAARRGGBB pixels.
template<class Stream> void writeBmp32(Stream& out, const unsigned char* pixels, int width, int height) {
    unsigned char header[54] = {'B', 'M'};
    auto put = [&](int at, std::uint32_t v) { for (int i = 0; i < 4; ++i) header[at + i] = static_cast<unsigned char>(v >> (8 * i)); };
    put(2, 54 + width * height * 4); put(10, 54); put(14, 40); put(18, width); put(22, 0u - static_cast<std::uint32_t>(height));
    header[26] = 1; header[28] = 32;
    out.write(reinterpret_cast<const char*>(header), sizeof header);
    for (long i = 0; i < long(width) * height; ++i) {
        std::uint32_t p; std::memcpy(&p, pixels + i * 4, 4);
        const char bytes[4] = {char(p), char(p >> 8), char(p >> 16), char(p >> 24)};
        out.write(bytes, 4);
    }
}
#define ZeroMemory(p,n) std::memset((p),0,(n))
