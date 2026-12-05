// Linux port shim: kernel32 subset implementation.
#include <windows.h>

#include <atomic>
#include <cerrno>
#include <chrono>
#include <condition_variable>
#include <map>
#include <mutex>
#include <sched.h>
#include <string>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <thread>
#include <unistd.h>
#include <unordered_map>
#include <vector>

// ---------------------------------------------------------------- last error
static thread_local DWORD g_lastError = 0;
DWORD GetLastError() { return g_lastError; }
void SetLastError(DWORD err) { g_lastError = err; }

// ---------------------------------------------------------------- memory
static std::mutex g_allocMutex;
static std::map<void*, size_t> g_allocations;

void* VirtualAlloc(void* lpAddress, size_t dwSize, DWORD flAllocationType, DWORD flProtect)
{
    (void)flAllocationType;
    int prot = 0;
    if (flProtect & PAGE_READWRITE)
    {
        prot = PROT_READ | PROT_WRITE;
    }
    else if (flProtect & PAGE_READONLY)
    {
        prot = PROT_READ;
    }
    else if (flProtect & PAGE_NOACCESS)
    {
        prot = PROT_NONE;
    }

    void* p = mmap(lpAddress, dwSize, prot, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED)
    {
        g_lastError = 1455; // ERROR_NOT_ENOUGH_MEMORY
        return nullptr;
    }
    {
        std::lock_guard l{ g_allocMutex };
        g_allocations[p] = dwSize;
    }
    return p;
}

BOOL VirtualFree(void* lpAddress, size_t dwSize, DWORD dwFreeType)
{
    if (dwFreeType & MEM_RELEASE)
    {
        size_t size = dwSize;
        if (size == 0)
        {
            std::lock_guard l{ g_allocMutex };
            if (const auto it = g_allocations.find(lpAddress); it != g_allocations.end())
            {
                size = it->second;
                g_allocations.erase(it);
            }
        }
        return munmap(lpAddress, size) == 0 ? TRUE : FALSE;
    }
    if (dwFreeType & MEM_DECOMMIT)
    {
        return madvise(lpAddress, dwSize, MADV_DONTNEED) == 0 ? TRUE : FALSE;
    }
    return FALSE;
}

BOOL VirtualProtect(void* lpAddress, size_t dwSize, DWORD flNewProtect, DWORD* lpflOldProtect)
{
    int prot = 0;
    if (flNewProtect & PAGE_READWRITE)
    {
        prot = PROT_READ | PROT_WRITE;
    }
    else if (flNewProtect & PAGE_READONLY)
    {
        prot = PROT_READ;
    }
    else if (flNewProtect & PAGE_NOACCESS)
    {
        prot = PROT_NONE;
    }
    if (mprotect(const_cast<void*>(lpAddress), dwSize, prot) != 0)
    {
        g_lastError = static_cast<DWORD>(errno);
        return FALSE;
    }
    if (lpflOldProtect)
    {
        *lpflOldProtect = PAGE_READWRITE;
    }
    return TRUE;
}

// ---------------------------------------------------------------- time
void Sleep(DWORD ms)
{
    std::this_thread::sleep_for(std::chrono::milliseconds{ ms });
}

DWORD GetTickCount64()
{
    using namespace std::chrono;
    return static_cast<DWORD>(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

DWORD GetCurrentThreadId()
{
    return static_cast<DWORD>(syscall(SYS_gettid));
}

DWORD SwitchToThread()
{
    sched_yield();
    return 0;
}

UINT GetDoubleClickTime()
{
    return 500;
}

// ---------------------------------------------------------------- handles
namespace
{
    struct handle_obj
    {
        virtual ~handle_obj() = default;
    };

    struct event_obj : handle_obj
    {
        std::mutex m;
        std::condition_variable cv;
        bool signaled{ false };
    };

    struct thread_obj : handle_obj
    {
        std::thread t;
    };

    std::mutex g_handlesMutex;
    std::vector<handle_obj*> g_handles;

    handle_obj* to_obj(HANDLE h)
    {
        return reinterpret_cast<handle_obj*>(h);
    }
} // namespace

static HANDLE make_handle(handle_obj* o)
{
    std::lock_guard l{ g_handlesMutex };
    g_handles.push_back(o);
    return reinterpret_cast<HANDLE>(o);
}

HANDLE CreateThread(void*, size_t, DWORD(WINAPI* start)(void*), void* param, DWORD, DWORD*)
{
    auto* o = new thread_obj();
    o->t = std::thread{ [o, start, param] {
            start(param);
        } };
    return make_handle(o);
}

DWORD WaitForSingleObject(HANDLE handle, DWORD ms)
{
    auto* obj = to_obj(handle);
    if (obj == nullptr)
    {
        return 0;
    }
    if (auto* ev = dynamic_cast<event_obj*>(obj))
    {
        std::unique_lock l{ ev->m };
        if (ms == INFINITE)
        {
            ev->cv.wait(l, [&] { return ev->signaled; });
            return 0; // WAIT_OBJECT_0
        }
        const auto got = ev->cv.wait_for(l, std::chrono::milliseconds{ ms }, [&] { return ev->signaled; });
        return got ? 0 : 0x102; // WAIT_TIMEOUT
    }
    if (auto* th = dynamic_cast<thread_obj*>(obj))
    {
        if (th->t.joinable())
        {
            if (th->t.get_id() == std::this_thread::get_id())
            {
                th->t.detach();
            }
            else
            {
                th->t.join();
            }
        }
        return 0;
    }
    return 0;
}

BOOL CloseHandle(HANDLE hObject)
{
    if (!hObject || hObject == INVALID_HANDLE_VALUE)
    {
        return TRUE;
    }
    auto* obj = to_obj(hObject);
    if (auto* th = dynamic_cast<thread_obj*>(obj))
    {
        if (th->t.joinable())
        {
            th->t.detach();
        }
    }
    {
        std::lock_guard l{ g_handlesMutex };
        std::erase(g_handles, obj);
    }
    delete obj;
    return TRUE;
}

HMODULE GetModuleHandleW(LPCWSTR)
{
    return nullptr;
}

// ---------------------------------------------------------------- WaitOnAddress
namespace
{
    struct wait_state
    {
        std::mutex m;
        std::condition_variable cv;
    };
    std::mutex g_waitMutex;
    std::unordered_map<void*, wait_state*> g_waits;

    wait_state* get_wait(void* addr)
    {
        auto& ws = g_waits[addr];
        if (!ws)
        {
            ws = new wait_state();
        }
        return ws;
    }
} // namespace

bool WaitOnAddress(void* addr, void* cmp, size_t len, DWORD ms)
{
    wait_state* ws = nullptr;
    {
        std::lock_guard l{ g_waitMutex };
        ws = get_wait(addr);
    }
    std::unique_lock l{ ws->m };
    if (memcmp(addr, cmp, len) != 0)
    {
        return true; // value changed already
    }
    if (ms == INFINITE)
    {
        ws->cv.wait(l, [&] { return memcmp(addr, cmp, len) != 0; });
        return true;
    }
    return ws->cv.wait_for(l, std::chrono::milliseconds{ ms }, [&] { return memcmp(addr, cmp, len) != 0; });
}

void WakeByAddressSingle(void* addr)
{
    std::lock_guard l{ g_waitMutex };
    if (const auto it = g_waits.find(addr); it != g_waits.end())
    {
        it->second->cv.notify_one();
    }
}

void WakeByAddressAll(void* addr)
{
    std::lock_guard l{ g_waitMutex };
    if (const auto it = g_waits.find(addr); it != g_waits.end())
    {
        it->second->cv.notify_all();
    }
}

// ---------------------------------------------------------------- charsets
static bool encode_utf8(uint32_t cp, std::string& out)
{
    if (cp <= 0x7F)
    {
        out.push_back(static_cast<char>(cp));
    }
    else if (cp <= 0x7FF)
    {
        out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
    else if (cp <= 0xFFFF)
    {
        out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
    else if (cp <= 0x10FFFF)
    {
        out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
    else
    {
        return false;
    }
    return true;
}

int MultiByteToWideChar(UINT codePage, DWORD, const char* src, int cbSrc, LPWSTR dst, int cchDst)
{
    if (codePage != CP_UTF8 && codePage != CP_ACP)
    {
        g_lastError = 87; // ERROR_INVALID_PARAMETER
        return 0;
    }

    std::wstring out;
    const auto bytes = reinterpret_cast<const uint8_t*>(src);
    size_t i = 0;
    const size_t n = cbSrc >= 0 ? static_cast<size_t>(cbSrc) : strlen(src);
    while (i < n)
    {
        uint32_t cp = 0xFFFD;
        const auto b0 = bytes[i];
        if (b0 < 0x80)
        {
            cp = b0;
            i += 1;
        }
        else if ((b0 & 0xE0) == 0xC0 && i + 1 < n)
        {
            cp = ((b0 & 0x1F) << 6) | (bytes[i + 1] & 0x3F);
            i += 2;
        }
        else if ((b0 & 0xF0) == 0xE0 && i + 2 < n)
        {
            cp = ((b0 & 0x0F) << 12) | ((bytes[i + 1] & 0x3F) << 6) | (bytes[i + 2] & 0x3F);
            i += 3;
        }
        else if ((b0 & 0xF8) == 0xF0 && i + 3 < n)
        {
            cp = ((b0 & 0x07) << 18) | ((bytes[i + 1] & 0x3F) << 12) | ((bytes[i + 2] & 0x3F) << 6) | (bytes[i + 3] & 0x3F);
            i += 4;
        }
        else
        {
            i += 1;
        }
        out.push_back(static_cast<wchar_t>(cp));
    }

    if (dst == nullptr)
    {
        return static_cast<int>(out.size());
    }
    if (cchDst < static_cast<int>(out.size()))
    {
        g_lastError = 122; // ERROR_INSUFFICIENT_BUFFER
        return 0;
    }
    memcpy(dst, out.data(), out.size() * sizeof(wchar_t));
    return static_cast<int>(out.size());
}

int WideCharToMultiByte(UINT codePage, DWORD, LPCWSTR src, int cchSrc, LPSTR dst, int cbDst, LPCSTR, LPBOOL)
{
    if (codePage != CP_UTF8 && codePage != CP_ACP)
    {
        g_lastError = 87;
        return 0;
    }

    std::string out;
    const size_t n = cchSrc >= 0 ? static_cast<size_t>(cchSrc) : wcslen(src);
    for (size_t i = 0; i < n; i++)
    {
        encode_utf8(static_cast<uint32_t>(src[i]), out);
    }

    if (dst == nullptr)
    {
        return static_cast<int>(out.size());
    }
    if (cbDst < static_cast<int>(out.size()))
    {
        g_lastError = 122;
        return 0;
    }
    memcpy(dst, out.data(), out.size());
    return static_cast<int>(out.size());
}

// ---------------------------------------------------------------- system info
void GetSystemInfo(SYSTEM_INFO* si)
{
    si->dwPageSize = 4096;
    si->dwActiveProcessorCount = static_cast<DWORD>(std::thread::hardware_concurrency());
    si->wProcessorArchitecture = 9; // AMD64
}

WORD MapVirtualKeyW(WORD code, UINT mapType)
{
    (void)mapType;
    switch (code)
    {
    case VK_BACK: return 0x0E;
    case VK_TAB: return 0x0F;
    case VK_RETURN: return 0x1C;
    case VK_ESCAPE: return 0x01;
    case VK_SPACE: return 0x39;
    case VK_LEFT: return 0x4B;
    case VK_UP: return 0x48;
    case VK_RIGHT: return 0x4D;
    case VK_DOWN: return 0x50;
    case VK_INSERT: return 0x52;
    case VK_DELETE: return 0x53;
    case VK_HOME: return 0x47;
    case VK_END: return 0x4F;
    case VK_PRIOR: return 0x49;
    case VK_NEXT: return 0x51;
    default:
        if (code >= 'A' && code <= 'Z') { return code - 'A' + 0x1E; }
        if (code >= '0' && code <= '9') { return code - '0' + 0x02; }
        return 0;
    }
}

// ---------------------------------------------------------------- file I/O
BOOL WriteFile(HANDLE handle, const void* data, DWORD len, DWORD* written, void*)
{
    const int fd = static_cast<int>(reinterpret_cast<intptr_t>(handle));
    ssize_t n = -1;
    if (fd >= 0)
    {
        n = static_cast<ssize_t>(write(fd, data, len));
    }
    if (n < 0)
    {
        g_lastError = static_cast<DWORD>(errno);
        if (written) { *written = 0; }
        return FALSE;
    }
    if (written) { *written = static_cast<DWORD>(n); }
    return TRUE;
}

BOOL ReadFile(HANDLE handle, void* data, DWORD len, DWORD* readCount, void*)
{
    const int fd = static_cast<int>(reinterpret_cast<intptr_t>(handle));
    ssize_t n = -1;
    if (fd >= 0)
    {
        n = static_cast<ssize_t>(read(fd, data, len));
    }
    if (n < 0)
    {
        g_lastError = static_cast<DWORD>(errno);
        if (readCount) { *readCount = 0; }
        return FALSE;
    }
    if (readCount) { *readCount = static_cast<DWORD>(n); }
    return TRUE;
}

// --- GDI font stubs (renderer/base; no-op without a Windows display) ---
HFONT CreateFontIndirectA(const LOGFONTA*) { return reinterpret_cast<HFONT>(static_cast<uintptr_t>(1)); }
HANDLE AddFontMemResourceEx(void*, DWORD, void*, DWORD* numFonts)
{
    if (numFonts) *numFonts = 1;
    return reinterpret_cast<HANDLE>(static_cast<uintptr_t>(1));
}
bool RemoveFontMemResourceEx(void*) { return true; }

// --- keyboard/layout stubs (real layout handling happens via xkb in the GUI layer) ---
int LCMapStringEx(const wchar_t*, DWORD flags, const wchar_t* src, int srcLen, wchar_t* dst, int dstLen, const void*, const void*, uintptr_t)
{
    int n = srcLen < 0 ? static_cast<int>(wcslen(src)) : srcLen;
    if (dstLen <= 0) return 0;
    if (n > dstLen - 1) n = dstLen - 1;
    for (int i = 0; i < n; ++i)
    {
        wchar_t c = src[i];
        if (flags & 0x100) // LCMAP_LOWERCASE
        {
            if (c >= L'A' && c <= L'Z') c = c - L'A' + L'a';
            else if (c >= 0xC0 && c <= 0xDE && c != 0xD7) c += 0x20;
        }
        dst[i] = c;
    }
    dst[n] = 0;
    return n + 1;
}
int ToUnicodeEx(UINT, UINT, const byte*, wchar_t*, int, UINT, HKL) { return 0; }
HWND GetForegroundWindow() { return nullptr; }
DWORD GetWindowThreadProcessId(HWND, DWORD* pid) { if (pid) *pid = 0; return 0; }
HKL GetKeyboardLayout(DWORD) { return reinterpret_cast<HKL>(static_cast<uintptr_t>(1)); }

#include <chrono>
bool QueryUnbiasedInterruptTime(ULONGLONG* t)
{
    using namespace std::chrono;
    *t = static_cast<ULONGLONG>(duration_cast<nanoseconds>(steady_clock::now().time_since_epoch()).count()) * 10;
    return true;
}

// --- TerminalCore keyboard/caret stubs ---
short VkKeyScanW(wchar_t ch) { return static_cast<short>(ch < 0x100 ? ch : -1); }
short GetKeyState(int) { return 0; }
int GetSystemMetrics(int nIndex) { return (nIndex == 0x20) ? 1 : 0; } // SM_CARETBLINKINGENABLED
UINT GetCaretBlinkTime() { return 530; }

// --- CPU ISA level (Row.cpp dispatch) ---
extern "C" int __isa_available = 3; // x86-64-v3

#include <cstring>
#include <cstdio>
#include <random>
// parse {xxxxxxxx-xxxx-...} or xxxxxxxx-...
HRESULT IIDFromString(const wchar_t* str, GUID* guid)
{
    if (!str || !guid) return static_cast<HRESULT>(0x80070057L);
    wchar_t buf[64];
    size_t j = 0;
    for (const wchar_t* p = str; *p; ++p)
    {
        if (*p != L'{' && *p != L'}' && *p != L'-')
        {
            if (j >= 63) return static_cast<HRESULT>(0x800401F3L);
            buf[j++] = *p;
        }
    }
    buf[j] = 0;
    unsigned int d1, d2, d3; unsigned b[8];
    if (j != 32 || swscanf(buf, L"%08x%04x%04x", &d1, &d2, &d3) != 3)
    {
        // parse remaining bytes manually
        return static_cast<HRESULT>(0x800401F3L);
    }
    for (int i = 0; i < 8; ++i)
    {
        auto hex = [](wchar_t c) -> int {
            if (c >= L'0' && c <= L'9') return c - L'0';
            if (c >= L'a' && c <= L'f') return c - L'a' + 10;
            if (c >= L'A' && c <= L'F') return c - L'A' + 10;
            return -1;
        };
        const int hi = hex(buf[16 + i * 2]), lo = hex(buf[16 + i * 2 + 1]);
        if (hi < 0 || lo < 0) return static_cast<HRESULT>(0x800401F3L);
        b[i] = (hi << 4) | lo;
    }
    guid->Data1 = d1; guid->Data2 = (uint16_t)d2; guid->Data3 = (uint16_t)d3;
    memcpy(guid->Data4, b, 8);
    return 0;
}
HRESULT CoCreateGuid(GUID* guid)
{
    static std::mt19937_64 rng{ std::random_device{}() };
    const uint64_t a = rng(), b = rng();
    guid->Data1 = (uint32_t)(a >> 32);
    guid->Data2 = (uint16_t)(a >> 16);
    guid->Data3 = (uint16_t)((a & 0xFFFF) | 0x4000);
    guid->Data4[0] = (uint8_t)(b >> 56); guid->Data4[1] = (uint8_t)(b >> 48);
    guid->Data4[2] = (uint8_t)(b >> 40); guid->Data4[3] = (uint8_t)(b >> 32);
    guid->Data4[4] = (uint8_t)(b >> 24); guid->Data4[5] = (uint8_t)(b >> 16);
    guid->Data4[6] = (uint8_t)(b >> 8);  guid->Data4[7] = (uint8_t)b;
    return 0;
}
