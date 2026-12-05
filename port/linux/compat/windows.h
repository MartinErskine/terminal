// Linux port shim: minimal windows.h emulation for the portable Terminal engine.

// --- generic byte + HFONT ---
#ifndef _WTL_BYTE_DEFINED
#define _WTL_BYTE_DEFINED
typedef unsigned char byte;
// Linux port shim: minimal windows.h emulation for the portable Terminal engine.
// Only the subset used by src/buffer, src/terminal, src/renderer/base,
// src/types (non-UIA) and src/cascadia/TerminalCore.
#pragma once
#ifndef WT_WINDOWS_SHIM_H
#define WT_WINDOWS_SHIM_H

#include <cstdint>
#include <cstddef>
#include <cstring>
#include <wctype.h>
#include <cstdlib>
#include <string>

// ---------------------------------------------------------------- basic types
typedef bool BOOL;
typedef unsigned char BYTE;
typedef unsigned short WORD;
typedef short SHORT;
typedef unsigned int UINT;
typedef int LONG;
typedef uint32_t DWORD;
typedef uint32_t ULONG;
typedef int32_t NTSTATUS;
typedef int8_t INT8;
typedef uint8_t UINT8;
typedef int16_t INT16;
typedef uint16_t UINT16;
typedef int32_t INT32;
typedef uint32_t UINT32;
typedef int64_t INT64;
typedef uint64_t UINT64;
typedef signed char INT8_, UNUSED_INT8;
typedef uint64_t ULONGLONG;
typedef int64_t LONGLONG;
typedef size_t SIZE_T;
typedef uintptr_t DWORD_PTR;
typedef uintptr_t ULONG_PTR;
typedef intptr_t LONG_PTR;
typedef void VOID;
typedef void* LPVOID;
typedef const void* LPCVOID;
typedef char CHAR;
typedef char* LPSTR;
typedef const char* LPCSTR;
typedef wchar_t WCHAR;
typedef wchar_t* LPWSTR;
typedef const wchar_t* LPCWSTR;
typedef WCHAR* PWSTR;
typedef const WCHAR* PCWSTR;
typedef BOOL* LPBOOL;
typedef WORD* LPWORD;
typedef DWORD* LPDWORD;

// winnt.h wchar_t is UTF-16 on Windows; here it is UCS-4. The engine only
// round-trips wide strings through our own conversion shims, so this works.

// ---------------------------------------------------------------- handles
struct _HANDLE_dummy;
typedef struct _HANDLE_dummy* HANDLE;
typedef struct _HANDLE_dummy* HMODULE;
typedef struct _HANDLE_dummy* HWND;
typedef struct _HANDLE_dummy* HDC;
typedef struct _HANDLE_dummy* HFONT;

#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)

#define WINAPI
#define NTAPI
#define CALLBACK
#define __stdcall
#define _stdcall
#define __cdecl
#define IN
#define OUT
#define __kernel_entry
#define NTSYSCALLAPI
#define __declspec(x)
#define __forceinline inline
#ifndef _In_
#include "sal.h"
#endif

#define TRUE 1
#define FALSE 0

// ---------------------------------------------------------------- HRESULT
typedef int32_t HRESULT;

#define S_OK ((HRESULT)0x00000000L)
#define S_FALSE ((HRESULT)0x00000001L)
#define E_FAIL ((HRESULT)0x80004005L)
#define E_INVALIDARG ((HRESULT)0x80070057L)
#define E_OUTOFMEMORY ((HRESULT)0x8007000EL)
#define E_UNEXPECTED ((HRESULT)0x8000FFFFL)
#define E_POINTER ((HRESULT)0x80004003L)
#define E_NOINTERFACE ((HRESULT)0x80004002L)
#define E_ABORT ((HRESULT)0x80004004L)
#define E_ACCESSDENIED ((HRESULT)0x80070005L)
#define E_HANDLE ((HRESULT)0x80070006L)
#define E_NOTIMPL ((HRESULT)0x80004001L)
#define E_CHANGED_STATE ((HRESULT)0x8000000CL)
#define RPC_E_DISCONNECTED ((HRESULT)0x80010108L)
#define STATEREGISTRY_NOT_FOUND ((HRESULT)0x83310001L)
#define CONSOLE_STATUS_READ_UNAVAILABLE ((HRESULT)0x00010001L)
#define E_NOT_VALID_STATE ((HRESULT)0x8007139FL)
#define E_NOT_SUFFICIENT_BUFFER ((HRESULT)0x8007007AL)
#define RPC_E_SERVERCALL_RETRYLATER ((HRESULT)0x8001010AL)
#define CONSOLE_STATUS_WAIT_FOR_ADOPTION ((HRESULT)0x800704A8L) // approx
#define HRESULT_FROM_NT(x) ((HRESULT)(x))
#define HRESULT_FROM_WIN32(x) \
    ((HRESULT)(x) <= 0 ? ((HRESULT)(x)) : ((HRESULT)(((x) & 0x0000FFFF) | (7 << 16) | 0x80000000)))
#define WIN32_FROM_HRESULT(hr) (((hr) & 0xFFFF))
#define FAILED(hr) (((HRESULT)(hr)) < 0)
#define SUCCEEDED(hr) (((HRESULT)(hr)) >= 0)
#define SEVERITY_ERROR 1
#define SEVERITY_SUCCESS 0

#define STATUS_SUCCESS ((NTSTATUS)0x00000000)
#define STATUS_PENDING ((NTSTATUS)0x00000103)
#define STATUS_INVALID_INFO_CLASS ((NTSTATUS)0xC0000003L)

// ---------------------------------------------------------------- wincon.h subset
#define FOREGROUND_BLUE 0x0001
#define FOREGROUND_GREEN 0x0002
#define FOREGROUND_RED 0x0004
#define FOREGROUND_INTENSITY 0x0008
#define BACKGROUND_BLUE 0x0010
#define BACKGROUND_GREEN 0x0020
#define BACKGROUND_RED 0x0040
#define BACKGROUND_INTENSITY 0x0080
#define COMMON_LVB_LEADING_BYTE 0x0100
#define COMMON_LVB_TRAILING_BYTE 0x0200
#define COMMON_LVB_GRID_HORIZONTAL 0x0400
#define COMMON_LVB_GRID_LVERTICAL 0x0800
#define COMMON_LVB_GRID_RVERTICAL 0x1000
#define COMMON_LVB_REVERSE_VIDEO 0x4000
#define COMMON_LVB_UNDERSCORE 0x8000
#define COMMON_LVB_SBCSDBCS 0x0300

#define CAPSLOCK_ON 0x0080
#define NUMLOCK_ON 0x0020
#define SCROLLLOCK_ON 0x0040
#define ENHANCED_KEY 0x0100
#define LEFT_ALT_PRESSED 0x0002
#define LEFT_CTRL_PRESSED 0x0008
#define RIGHT_ALT_PRESSED 0x0001
#define RIGHT_CTRL_PRESSED 0x0004
#define SHIFT_PRESSED 0x0010

#define KEY_EVENT 0x0001
#define MOUSE_EVENT 0x0002
#define WINDOW_BUFFER_SIZE_EVENT 0x0004
#define MENU_EVENT 0x0008
#define FOCUS_EVENT 0x0010

typedef struct _COORD
{
    SHORT X;
    SHORT Y;
} COORD, *PCOORD;

typedef struct _SMALL_RECT
{
    SHORT Left;
    SHORT Top;
    SHORT Right;
    SHORT Bottom;
} SMALL_RECT;

typedef struct _CHAR_INFO
{
    union {
        WCHAR UnicodeChar;
        CHAR AsciiChar;
    } Char;
    WORD Attributes;
} CHAR_INFO;

typedef struct _KEY_EVENT_RECORD
{
    BOOL bKeyDown;
    WORD wRepeatCount;
    WORD wVirtualKeyCode;
    WORD wVirtualScanCode;
    union {
        WCHAR UnicodeChar;
        CHAR AsciiChar;
    } uChar;
    DWORD dwControlKeyState;
} KEY_EVENT_RECORD;

typedef struct _MOUSE_EVENT_RECORD
{
    COORD dwMousePosition;
    DWORD dwButtonState;
    DWORD dwControlKeyState;
    DWORD dwEventFlags;
} MOUSE_EVENT_RECORD;

typedef struct _WINDOW_BUFFER_SIZE_RECORD
{
    COORD dwSize;
} WINDOW_BUFFER_SIZE_RECORD;

typedef struct _MENU_EVENT_RECORD
{
    UINT dwCommandId;
} MENU_EVENT_RECORD;

typedef struct _FOCUS_EVENT_RECORD
{
    BOOL bSetFocus;
} FOCUS_EVENT_RECORD;

typedef struct _INPUT_RECORD
{
    WORD EventType;
    union {
        KEY_EVENT_RECORD KeyEvent;
        MOUSE_EVENT_RECORD MouseEvent;
        WINDOW_BUFFER_SIZE_RECORD WindowBufferSizeEvent;
        MENU_EVENT_RECORD MenuEvent;
        FOCUS_EVENT_RECORD FocusEvent;
    } Event;
} INPUT_RECORD;

// virtual-key codes (subset)
#define VK_BACK 0x08
#define VK_TAB 0x09
#define VK_CLEAR 0x0C
#define VK_RETURN 0x0D
#define VK_SHIFT 0x10
#define VK_CONTROL 0x11
#define VK_MENU 0x12
#define VK_PAUSE 0x13
#define VK_CAPITAL 0x14
#define VK_ESCAPE 0x1B
#define VK_SPACE 0x20
#define VK_PRIOR 0x21
#define VK_NEXT 0x22
#define VK_END 0x23
#define VK_HOME 0x24
#define VK_LEFT 0x25
#define VK_UP 0x26
#define VK_RIGHT 0x27
#define VK_DOWN 0x28
#define VK_SELECT 0x29
#define VK_PRINT 0x2A
#define VK_SNAPSHOT 0x2C
#define VK_INSERT 0x2D
#define VK_DELETE 0x2E
#define VK_HELP 0x2F
#define VK_LWIN 0x5B
#define VK_RWIN 0x5C
#define VK_APPS 0x5D
#define VK_NUMPAD0 0x60
#define VK_NUMPAD1 0x61
#define VK_NUMPAD2 0x62
#define VK_NUMPAD3 0x63
#define VK_NUMPAD4 0x64
#define VK_NUMPAD5 0x65
#define VK_NUMPAD6 0x66
#define VK_NUMPAD7 0x67
#define VK_NUMPAD8 0x68
#define VK_NUMPAD9 0x69
#define VK_MULTIPLY 0x6A
#define VK_ADD 0x6B
#define VK_SEPARATOR 0x6C
#define VK_SUBTRACT 0x6D
#define VK_DECIMAL 0x6E
#define VK_DIVIDE 0x6F
#define VK_F1 0x70
#define VK_F2 0x71
#define VK_F3 0x72
#define VK_F4 0x73
#define VK_F5 0x74
#define VK_F6 0x75
#define VK_F7 0x76
#define VK_F8 0x77
#define VK_F9 0x78
#define VK_F10 0x79
#define VK_F11 0x7A
#define VK_F12 0x7B
#define VK_F13 0x7C
#define VK_F14 0x7D
#define VK_F15 0x7E
#define VK_F16 0x7F
#define VK_F17 0x80
#define VK_F18 0x81
#define VK_F19 0x82
#define VK_F20 0x83
#define VK_F21 0x84
#define VK_F22 0x85
#define VK_F23 0x86
#define VK_F24 0x87
#define VK_NUMLOCK 0x90
#define VK_SCROLL 0x91
#define VK_LSHIFT 0xA0
#define VK_RSHIFT 0xA1
#define VK_LCONTROL 0xA2
#define VK_RCONTROL 0xA3
#define VK_LMENU 0xA4
#define VK_RMENU 0xA5

// ---------------------------------------------------------------- memory
#define MEM_COMMIT 0x1000
#define MEM_RESERVE 0x2000
#define MEM_DECOMMIT 0x4000
#define MEM_RELEASE 0x8000
#define PAGE_NOACCESS 0x01
#define PAGE_READONLY 0x02
#define PAGE_READWRITE 0x04

void* VirtualAlloc(void* lpAddress, size_t dwSize, DWORD flAllocationType, DWORD flProtect);
BOOL VirtualFree(void* lpAddress, size_t dwSize, DWORD dwFreeType);
BOOL VirtualProtect(void* lpAddress, size_t dwSize, DWORD flNewProtect, DWORD* lpflOldProtect);

// ---------------------------------------------------------------- GDI colors
typedef DWORD COLORREF;
#define GetRValue(c) ((BYTE)(((DWORD)(c)) >> 0) & 0xFF)
#define GetGValue(c) ((BYTE)(((DWORD)(c)) >> 8) & 0xFF)
#define GetBValue(c) ((BYTE)(((DWORD)(c)) >> 16) & 0xFF)
#define RGB(r, g, b) ((COLORREF)(((BYTE)(r) | ((WORD)(g) << 8)) | (((DWORD)(BYTE)(b)) << 16)))


#define ERROR_UNHANDLED_EXCEPTION 5741L
#define ERROR_INVALID_FUNCTION 1L
#define ERROR_CALL_NOT_IMPLEMENTED 120L
#define ERROR_MORE_DATA 234L
#define ERROR_BROKEN_PIPE 109L
#define ERROR_PIPE_NOT_CONNECTED 233L
#define ERROR_IO_PENDING 997L
#define ERROR_OPERATION_ABORTED 995L
#define ERROR_ACCESS_DENIED 5L
#define ERROR_FILE_NOT_FOUND 2L
#define ERROR_NO_DATA 232L
#define ERROR_INVALID_DATA 1314L
#define ERROR_SUCCESS 0L

#define _ITERATOR_DEBUG_LEVEL 0

// ---------------------------------------------------------------- misc kernel
DWORD GetLastError();
void SetLastError(DWORD err);

void Sleep(DWORD dwMilliseconds);
DWORD GetTickCount64();
DWORD GetCurrentThreadId();
DWORD SwitchToThread();

HANDLE CreateThread(void* sec, size_t stack, DWORD(WINAPI* start)(void*), void* param, DWORD flags, DWORD* tid);
DWORD WaitForSingleObject(HANDLE handle, DWORD ms);
#define WaitForSingleObjectEx(h, ms, alertable) WaitForSingleObject((h), (ms))
BOOL CloseHandle(HANDLE hObject);

typedef struct _OVERLAPPED
{
    ULONG Internal;
    ULONG InternalHigh;
    union {
        struct { DWORD Offset; DWORD OffsetHigh; };
        void* Pointer;
    };
    HANDLE hEvent;
} OVERLAPPED, *LPOVERLAPPED;

typedef struct _IO_STATUS_BLOCK
{
    union {
        NTSTATUS Status;
        ULONG Pointer;
    };
    ULONG_PTR Information;
} IO_STATUS_BLOCK, *PIO_STATUS_BLOCK;

typedef struct _LARGE_INTEGER
{
    int64_t QuadPart;
} LARGE_INTEGER;
typedef struct _ULARGE_INTEGER
{
    uint64_t QuadPart;
} ULARGE_INTEGER;

HMODULE GetModuleHandleW(LPCWSTR moduleName);
void GetSystemTimeAsFileTime(void* fileTime);

// GetProcAddressByFunctionDeclaration shim: just reference the function.
#define GetProcAddressByFunctionDeclaration(module, decl) (&decl)
inline HRESULT SetThreadDescription(HANDLE hThread, PCWSTR name) { (void)hThread; (void)name; return S_OK; }

// ---------------------------------------------------------------- code pages
#define CP_ACP 0
#define CP_UTF8 65001
#define CP_UTF16 1200

int MultiByteToWideChar(UINT CodePage, DWORD dwFlags, const char* lpMultiByteStr, int cbMultiByte,
                        LPWSTR lpWideCharStr, int cchWideChar);
int WideCharToMultiByte(UINT CodePage, DWORD dwFlags, LPCWSTR lpWideCharStr, int cchWideChar,
                        LPSTR lpMultiByteStr, int cbMultiByte, LPCSTR lpDefaultChar, LPBOOL lpUsedDefaultChar);

// ---------------------------------------------------------------- GDI colors
typedef DWORD COLORREF;
#define GetRValue(c) ((BYTE)(((DWORD)(c)) >> 0) & 0xFF)
#define GetGValue(c) ((BYTE)(((DWORD)(c)) >> 8) & 0xFF)
#define GetBValue(c) ((BYTE)(((DWORD)(c)) >> 16) & 0xFF)
#define RGB(r, g, b) ((COLORREF)(((BYTE)(r) | ((WORD)(g) << 8)) | (((DWORD)(BYTE)(b)) << 16)))
#ifndef _WINGDI_
typedef struct tagRGBQUAD
{
    BYTE rgbBlue;
    BYTE rgbGreen;
    BYTE rgbRed;
    BYTE rgbReserved;
} RGBQUAD;
#endif

#define ERROR_UNHANDLED_EXCEPTION 5741L
#define ERROR_INVALID_FUNCTION 1L
#define ERROR_CALL_NOT_IMPLEMENTED 120L
#define ERROR_MORE_DATA 234L
#define ERROR_BROKEN_PIPE 109L
#define ERROR_PIPE_NOT_CONNECTED 233L
#define ERROR_IO_PENDING 997L
#define ERROR_OPERATION_ABORTED 995L
#define ERROR_ACCESS_DENIED 5L
#define ERROR_FILE_NOT_FOUND 2L
#define ERROR_NO_DATA 232L
#define ERROR_INVALID_DATA 1314L
#define ERROR_SUCCESS 0L

#define _ITERATOR_DEBUG_LEVEL 0

// ---------------------------------------------------------------- misc
#ifndef MAX_PATH
#define MAX_PATH 4096
#endif

#define ARRAYSIZE(a) (sizeof(a) / sizeof((a)[0]))
#ifndef _countof
#define _countof(a) ARRAYSIZE(a)
#endif

#ifndef __assume
#define __assume(expr)
#endif

#define DEFINE_ENUM_FLAG_OPERATORS(ENUMTYPE)                                 \
    inline constexpr ENUMTYPE operator|(ENUMTYPE a, ENUMTYPE b) noexcept     \
    {                                                                        \
        return static_cast<ENUMTYPE>(static_cast<std::underlying_type_t<ENUMTYPE>>(a) | \
                                     static_cast<std::underlying_type_t<ENUMTYPE>>(b)); \
    }                                                                        \
    inline constexpr ENUMTYPE& operator|=(ENUMTYPE& a, ENUMTYPE b) noexcept  \
    {                                                                        \
        return a = a | b;                                                    \
    }                                                                        \
    inline constexpr ENUMTYPE operator&(ENUMTYPE a, ENUMTYPE b) noexcept     \
    {                                                                        \
        return static_cast<ENUMTYPE>(static_cast<std::underlying_type_t<ENUMTYPE>>(a) & \
                                     static_cast<std::underlying_type_t<ENUMTYPE>>(b)); \
    }                                                                        \
    inline constexpr ENUMTYPE& operator&=(ENUMTYPE& a, ENUMTYPE b) noexcept  \
    {                                                                        \
        return a = a & b;                                                    \
    }                                                                        \
    inline constexpr ENUMTYPE operator^(ENUMTYPE a, ENUMTYPE b) noexcept     \
    {                                                                        \
        return static_cast<ENUMTYPE>(static_cast<std::underlying_type_t<ENUMTYPE>>(a) ^ \
                                     static_cast<std::underlying_type_t<ENUMTYPE>>(b)); \
    }                                                                        \
    inline constexpr ENUMTYPE& operator^=(ENUMTYPE& a, ENUMTYPE b) noexcept  \
    {                                                                        \
        return a = a ^ b;                                                    \
    }                                                                        \
    inline constexpr ENUMTYPE operator~(ENUMTYPE a) noexcept                 \
    {                                                                        \
        return static_cast<ENUMTYPE>(~static_cast<std::underlying_type_t<ENUMTYPE>>(a)); \
    }

// Interlocked emulation (single-threaded fast path via atomics)
#define InterlockedIncrement(p) (__sync_add_and_fetch((p), 1))
#define InterlockedDecrement(p) (__sync_sub_and_fetch((p), 1))
#define InterlockedExchangeAdd64(p, v) (__sync_fetch_and_add((p), (v)))

#if defined(__x86_64__) || defined(__i386__)
#include <immintrin.h>
#define __ISA_AVAILABLE_X86_64 1
#define __ISA_AVAILABLE_SSE2 1
#define __ISA_AVAILABLE_SSE42 1
#define __ISA_AVAILABLE_AVX2 1
#define __ISA_AVAILABLE_AVX512 0
#endif

// NLS compare shims
#define LOCALE_NAME_USER_DEFAULT nullptr
#define LINGUISTIC_IGNORECASE 0x1
#define NORM_IGNORECASE 0x1
inline int CompareStringOrdinal(const wchar_t* a, int alen, const wchar_t* b, int blen, BOOL ic)
{
    const std::wstring_view A{ a, static_cast<size_t>(alen) };
    const std::wstring_view B{ b, static_cast<size_t>(blen) };
    auto cmpA = A, cmpB = B;
    std::wstring ua, ub;
    if (ic)
    {
        ua.assign(A);
        for (auto& c : ua) { c = towlower(c); }
        ub.assign(B);
        for (auto& c : ub) { c = towlower(c); }
        cmpA = ua;
        cmpB = ub;
    }
    const int r = cmpA.compare(cmpB);
    return r < 0 ? 1 : (r > 0 ? 3 : 2);
}
inline int CompareStringEx(const wchar_t*, DWORD flags, const wchar_t* a, int alen, const wchar_t* b, int blen, void*, void*, int)
{
    return CompareStringOrdinal(a, alen, b, blen, flags & LINGUISTIC_IGNORECASE);
}
inline intptr_t FindNLSStringEx(const wchar_t*, DWORD flags, const wchar_t* hay, int hlen, const wchar_t* needle, int nlen, void*, void*, void*, int)
{
    const std::wstring_view H{ hay, static_cast<size_t>(hlen) };
    const std::wstring_view N{ needle, static_cast<size_t>(nlen) };
    if (!(flags & LINGUISTIC_IGNORECASE))
    {
        const auto pos = H.find(N);
        return pos == std::wstring_view::npos ? -1 : static_cast<intptr_t>(pos);
    }
    std::string sh, sn;
    for (size_t i = 0; i < H.size(); i++) { sh += static_cast<char>(towlower(H[i]) & 0x7F); }
    for (size_t i = 0; i < N.size(); i++) { sn += static_cast<char>(towlower(N[i]) & 0x7F); }
    const auto pos = sh.find(sn);
    return pos == std::string::npos ? -1 : static_cast<intptr_t>(pos);
}


#define SIZE_T_MAX SIZE_MAX
#define SSIZE_T_MAX INT64_MAX
#define LF_FACESIZE 32
#define LOBYTE(w) ((BYTE)(((DWORD_PTR)(w)) & 0xff))
#define HIBYTE(w) ((BYTE)((((DWORD_PTR)(w)) >> 8) & 0xff))
#define LOBYTE16(w) LOBYTE(w)
#define LOWORD(l) ((WORD)(((DWORD_PTR)(l)) & 0xffff))
#define HIWORD(l) ((WORD)((((DWORD_PTR)(l)) >> 16) & 0xffff))
#define ERROR_WRITE_FAULT 29L
UINT GetDoubleClickTime();
typedef struct _GUID
{
    uint32_t Data1;
    uint16_t Data2;
    uint16_t Data3;
    uint8_t Data4[8];
} GUID, IID;
typedef GUID CLSID;
#define DEFINE_GUID(name, l, w1, w2, b1, b2, b3, b4, b5, b6, b7, b8) \
    constexpr GUID name{ l, w1, w2, { b1, b2, b3, b4, b5, b6, b7, b8 } }
inline bool operator==(const GUID& a, const GUID& b) noexcept { return memcmp(&a, &b, sizeof(GUID)) == 0; }
inline bool operator!=(const GUID& a, const GUID& b) noexcept { return !(a == b); }

typedef struct _SYSTEM_INFO
{
    DWORD dwPageSize;
    void* lpMinimumApplicationAddress;
    void* lpMaximumApplicationAddress;
    DWORD dwActiveProcessorCount;
    WORD wProcessorArchitecture;
} SYSTEM_INFO;
void GetSystemInfo(SYSTEM_INFO* si);

#define MAPVK_VK_TO_VSC 0
#define MAPVK_VSC_TO_VK 1
#define MAPVK_VK_TO_CHAR 2
#define MAPVK_VSC_TO_VK_EX 3
WORD MapVirtualKeyW(WORD code, UINT mapType);
#define MapVirtualKey MapVirtualKeyW

#define FROM_LEFT_1ST_BUTTON_PRESSED 0x0001
#define RIGHTMOST_BUTTON_PRESSED 0x0002
#define FROM_LEFT_2ND_BUTTON_PRESSED 0x0004
#define FROM_LEFT_3RD_BUTTON_PRESSED 0x0008
#define FROM_LEFT_4TH_BUTTON_PRESSED 0x0010
#define MOUSE_MOVED 0x0001
#define DOUBLE_CLICK 0x0002
#define MOUSE_WHEELED 0x0004
#define MOUSE_HWHEELED 0x0008

#define MINCHAR 0x8000
#define MAXCHAR 0x7FFF

// registry stubs (no-ops on Linux)
#define HKEY_CURRENT_USER ((void*)0x80000001)
#define HKEY_LOCAL_MACHINE ((void*)0x80000002)
inline LONG RegOpenKeyExW(void*, const wchar_t*, DWORD, DWORD, void**) { return 2; }
inline LONG RegQueryValueExW(void*, const wchar_t*, DWORD*, DWORD*, BYTE*, DWORD*) { return 2; }
inline LONG RegCloseKey(void*) { return 0; }
inline LONG RegSetValueExW(void*, const wchar_t*, DWORD, DWORD, const BYTE*, DWORD) { return 5; }

#define GET_Y_LPARAM(lp) ((short)((int)(lp) >> 16))
#define GET_X_LPARAM(lp) ((short)((int)((lp) << 16) >> 16))
#define _WINDEF_ 1
#define _WINCONTYPES_ 1
#define _WINGDI_ 1
#ifndef _M_X64
#define _M_X64 1
#endif

inline unsigned char _BitScanForward(unsigned long* index, unsigned long mask)
{
    if (mask == 0)
    {
        return 0;
    }
    *index = static_cast<unsigned long>(__builtin_ctzl(mask));
    return 1;
}
inline unsigned char _BitScanReverse(unsigned long* index, unsigned long mask)
{
    if (mask == 0)
    {
        return 0;
    }
    *index = static_cast<unsigned long>(63 - __builtin_clzl(mask));
    return 1;
}

#ifndef sealed
#define sealed final
#endif

// WaitOnAddress emulation (coarse: global mutex + condvar)
#define INFINITE 0xFFFFFFFF
BOOL WriteFile(HANDLE handle, const void* data, DWORD len, DWORD* written, void* overlapped);
BOOL ReadFile(HANDLE handle, void* data, DWORD len, DWORD* read, void* overlapped);

bool WaitOnAddress(void* addr, void* cmp, size_t len, DWORD ms);
void WakeByAddressSingle(void* addr);
void WakeByAddressAll(void* addr);

inline uint64_t _umul128(uint64_t a, uint64_t b, uint64_t* hi)
{
    const unsigned __int128 p = static_cast<unsigned __int128>(a) * b;
    *hi = static_cast<uint64_t>(p >> 64);
    return static_cast<uint64_t>(p);
}

typedef struct tagPOINT
{
    LONG x;
    LONG y;
} POINT, *PPOINT, *LPPOINT;
typedef struct tagSIZE
{
    LONG cx;
    LONG cy;
} SIZE, *PSIZE, *LPSIZE;
typedef struct tagRECT
{
    LONG left;
    LONG top;
    LONG right;
    LONG bottom;
} RECT, *PRECT, *LPRECT;

typedef struct locale_struct* HKL;

#endif // WT_WINDOWS_SHIM_H

// --- mouse message constants (from winuser.h) ---
#ifndef WM_MOUSEFIRST
#define WM_LBUTTONDOWN        0x0201
#define WM_LBUTTONUP          0x0202
#define WM_LBUTTONDBLCLK      0x0203
#define WM_RBUTTONDOWN        0x0204
#define WM_RBUTTONUP          0x0205
#define WM_RBUTTONDBLCLK      0x0206
#define WM_MBUTTONDOWN        0x0207
#define WM_MBUTTONUP          0x0208
#define WM_MBUTTONDBLCLK      0x0209
#define WM_XBUTTONUP          0x020C
#define WM_MOUSEMOVE          0x0200
#define WM_MOUSEWHEEL         0x020A
#define WM_MOUSEHWHEEL        0x020E
#define WHEEL_DELTA           120
#define MK_LBUTTON            0x0001
#define MK_RBUTTON            0x0002
#define MK_MBUTTON            0x0010
#endif

// --- MSVC intrinsic: volatile 16-bit store ---
#ifndef __iso_volatile_store16
#define __iso_volatile_store16(p, v) (*(volatile int16_t *)(void *)(p) = (int16_t)(v))
#endif

// --- more virtual-key codes ---
#ifndef VK_PACKET
#define VK_PACKET 0xE7
#endif
#ifndef VK_MEDIA_PLAY_PAUSE
#define VK_MEDIA_PLAY_PAUSE     0xB3
#define VK_MEDIA_STOP           0xB4
#define VK_MEDIA_NEXT_TRACK     0xB0
#define VK_MEDIA_PREV_TRACK     0xB1
#define VK_VOLUME_DOWN          0xAE
#define VK_VOLUME_UP            0xAF
#define VK_VOLUME_MUTE          0xAD
#endif
#ifndef SHORT_MAX
#define SHORT_MAX 0x7FFF
#define SHORT_MIN (-SHORT_MAX-1)
#define USHORT_MAX 0xFFFFu
#define LONG_MAX 0x7FFFFFFFL
#define ULONG_MAX 0xFFFFFFFFul
#endif
#ifndef LOCALE_NAME_INVARIANT
#define LOCALE_NAME_INVARIANT L""
#endif

// --- GDI font stubs (renderer/base/fontinfo, FontResource) ---
#ifndef TMPF_TRUETYPE
#define TMPF_TRUETYPE   0x04
#define OUT_RASTER_PRECIS 2
#define OEM_CHARSET     255
#define FIXED_PITCH     1
#define FF_DONTCARE     0
#define FW_NORMAL       400
#define DEFAULT_CHARSET 1
#define ANTIALIASED_QUALITY 3
#define CLEARTYPE_QUALITY   5
#define DEFAULT_PITCH 0
#define DEFAULT_QUALITY 0
#define OUT_DEFAULT_PRECIS 0
#define CLIP_DEFAULT_PRECIS 0
#define DEFAULT_OUTPUT_PRECIS 0
typedef struct tagLOGFONTA {
    long lfHeight; long lfWidth; long lfWeight;
    long lfItalic; long lfUnderline; long lfStrikeOut;
    byte lfCharSet; byte lfOutPrecision; byte lfClipPrecision;
    byte lfQuality; byte lfPitchAndFamily;
    char lfFaceName[32];
} LOGFONTA;
typedef LOGFONTA* PLOGFONTA;
HFONT CreateFontIndirectA(const LOGFONTA*);
HANDLE AddFontMemResourceEx(void*, DWORD, void*, DWORD*);
BOOL RemoveFontMemResourceEx(void*);
#endif

// --- locale mapping + unicode translation stubs ---
#ifndef LCMAP_LOWERCASE
#define LCMAP_LOWERCASE 0x00000100
#define LCMAP_UPPERCASE 0x00000200
int LCMapStringEx(const wchar_t*, DWORD, const wchar_t*, int, wchar_t*, int, const void*, const void*, uintptr_t);
int ToUnicodeEx(UINT wVirtKey, UINT wScanCode, const byte* pKeyState, wchar_t* pwszBuff, int cchBuff, UINT wFlags, HKL dwhkl);
HWND GetForegroundWindow();
DWORD GetWindowThreadProcessId(HWND, DWORD*);
HKL GetKeyboardLayout(DWORD);
#endif

typedef int errno_t;

#ifndef WAIT_FAILED
#define WAIT_FAILED 0xFFFFFFFFu
#define WAIT_TIMEOUT 0x00000102u
#endif
#ifndef DWORD_MAX
#define DWORD_MAX 0xFFFFFFFFu
#endif
#ifndef E_PENDING
#define E_PENDING static_cast<HRESULT>(0x8000000AL)
#endif
#ifndef PVOID
typedef void* PVOID;
#endif
bool RemoveFontMemResourceEx(void*);
bool QueryUnbiasedInterruptTime(ULONGLONG*);
#include <strsafe.h>
#endif

// --- misc utils.cpp shims ---
#ifndef CO_E_CLASSSTRING
#define CO_E_CLASSSTRING static_cast<HRESULT>(0x800401F3L)
typedef HANDLE* PHANDLE;
enum FILE_INFORMATION_CLASS { FileDirectoryInformation = 1 };
typedef struct _GUID GUID;
HRESULT IIDFromString(const wchar_t*, GUID*);
HRESULT CoCreateGuid(GUID*);
#endif

// --- TerminalCore extras ---
#ifndef UNICODE_NULL
#define UNICODE_NULL 0
#endif
#ifndef SM_CARETBLINKINGENABLED
#define SM_CARETBLINKINGENABLED 0x20
#define SM_CMOUSEBUTTONS 0x2b
#endif
#ifndef E_ILLEGAL_STATE_CHANGE
#define E_ILLEGAL_STATE_CHANGE static_cast<HRESULT>(0x8000000DL)
#endif
#ifndef GET_KEYSTATE_WPARAM
#define GET_KEYSTATE_WPARAM(wp) ((short)LOWORD(wp))
#define GET_NCHITTEST_WPARAM(wp) ((short)LOWORD(wp))
#define GET_X_WPARAM(wp) ((short)LOWORD(wp))
#define GET_Y_WPARAM(wp) ((short)HIWORD(wp))
#endif
short VkKeyScanW(wchar_t);
short GetKeyState(int);
int GetSystemMetrics(int);
UINT GetCaretBlinkTime();
