// Linux port shim: minimal WIL (Windows Implementation Library) emulation.
// Covers the subset used by the portable Terminal engine files.
#pragma once
#include <fmt/core.h>
#include <fmt/ranges.h>
#include <string_view>
#include <atomic>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <string>
#include <string_view>

#include <windows.h>

namespace wil
{
    struct ResultException
    {
        HRESULT _hr;
        ResultException(HRESULT hr) noexcept : _hr{ hr } {}
        HRESULT GetErrorCode() const noexcept { return _hr; }
    };

    inline void LogHR(HRESULT hr, const char* where) noexcept
    {
        fprintf(stderr, "[wtl] LOG: HRESULT 0x%08lx at %s\n", (unsigned long)hr, where);
    }

    template<typename T>
    struct unique_any_t
    {
        static constexpr T _inv() noexcept
        {
            if constexpr (std::is_pointer_v<T>) { return nullptr; }
            else { return static_cast<T>(static_cast<uintptr_t>(-1)); }
        }
        T _v;
        using pointer = T;
        unique_any_t() noexcept : _v{ _inv() } {}
        explicit unique_any_t(T v) noexcept : _v{ v } {}
        unique_any_t(unique_any_t&& other) noexcept : _v{ other._v } { other._v = _inv(); }
        unique_any_t& operator=(unique_any_t&& other) noexcept { Reset(); _v = other._v; other._v = _inv(); return *this; }
        unique_any_t(const unique_any_t&) = delete;
        unique_any_t& operator=(const unique_any_t&) = delete;
        unique_any_t(std::nullptr_t) noexcept : _v{ _inv() } {}
        unique_any_t& operator=(std::nullptr_t) noexcept { Reset(); return *this; }
        ~unique_any_t() { Reset(); }
        explicit operator bool() const noexcept { return _v != _inv(); }
        T get() const noexcept { return _v; }
        T* addressof() noexcept { return &_v; }
        void reset(T v = _inv()) noexcept { Reset(); _v = v; }
        T release() noexcept { auto v = _v; _v = _inv(); return v; }
        void Reset() noexcept
        {
            if (_v != _inv())
            {
                CloseHandle(_v);
                _v = _inv();
            }
        }
    };

    using unique_handle = unique_any_t<HANDLE>;
    using unique_hfile = unique_any_t<HANDLE>;

    // generic deleter-function-based unique_any (used by renderer FontResource)
    template<typename T, typename Fn, Fn fn>
    struct unique_any_p
    {
        static constexpr T _inv2() noexcept
        {
            if constexpr (std::is_pointer_v<T>) { return nullptr; }
            else { return static_cast<T>(static_cast<uintptr_t>(-1)); }
        }
        T _v{ _inv2() };
        unique_any_p() noexcept = default;
        explicit unique_any_p(T v) noexcept : _v{ v } {}
        unique_any_p(unique_any_p&& o) noexcept : _v{ o._v } { o._v = _inv2(); }
        unique_any_p& operator=(unique_any_p&& o) noexcept { Reset(); _v = o._v; o._v = _inv2(); return *this; }
        unique_any_p(const unique_any_p&) = delete;
        unique_any_p& operator=(const unique_any_p&) = delete;
        ~unique_any_p() { Reset(); }
        explicit operator bool() const noexcept { return _v != _inv2(); }
        T get() const noexcept { return _v; }
        T* addressof() noexcept { return &_v; }
        void reset(T v = _inv2()) noexcept { Reset(); _v = v; }
        T release() noexcept { auto v = _v; _v = _inv2(); return v; }
        void Reset() noexcept { if (_v != _inv2()) { fn(_v); _v = _inv2(); } }
    };
    template<typename T, typename Fn, Fn fn>
    using unique_any = unique_any_p<T, Fn, fn>;

    using unique_hfont = unique_any_t<HANDLE>;

    // VirtualAlloc'd memory: released with VirtualFree(ptr, 0, MEM_RELEASE)
    template<typename T>
    struct virtualalloc_deleter
    {
        void operator()(T* p) const noexcept { if (p) { VirtualFree(p, 0, MEM_RELEASE); } }
    };
    template<typename T>
    using unique_virtualalloc_ptr = std::unique_ptr<T, virtualalloc_deleter<T>>;

    template<typename T, typename CloseFn, CloseFn closeFn>
    struct unique_struct_any : T
    {
        unique_struct_any() noexcept : T{} {}
        explicit unique_struct_any(T&& o) noexcept : T{ std::move(o) } {}
        unique_struct_any(unique_struct_any&& o) noexcept : T{ static_cast<T&&>(o) } { static_cast<T&>(o) = T{}; }
        unique_struct_any& operator=(unique_struct_any&& o) noexcept { closeFn(*this); static_cast<T&>(*this) = static_cast<T&&>(o); static_cast<T&>(o) = T{}; return *this; }
        unique_struct_any(const unique_struct_any&) = delete;
        ~unique_struct_any() { closeFn(*this); }
        operator T*() noexcept { return static_cast<T*>(this); }
        T* get() noexcept { return static_cast<T*>(this); }
        T* addressof() noexcept { return static_cast<T*>(this); }
        T& operator*() noexcept { return *this; }
        T* operator->() noexcept { return static_cast<T*>(this); }
    };
    template<typename T, typename CloseFn, CloseFn closeFn>
    using unique_struct = unique_struct_any<T, CloseFn, closeFn>;

    enum class EventOptions
    {
        ManualReset,
        AutoReset,
    };

    struct _event_state
    {
        std::mutex m;
        std::condition_variable cv;
        bool signaled{ false };
        bool manual;
    };

    class event
    {
    public:
        event() noexcept = default;
        HANDLE get() const noexcept { return reinterpret_cast<HANDLE>(_s.get()); }
        void create(EventOptions opts)
        {
            _s = std::make_shared<_event_state>();
            _s->manual = (opts == EventOptions::ManualReset);
        }
        void SetEvent()
        {
            const auto s = _s;
            {
                std::lock_guard l{ s->m };
                s->signaled = true;
            }
            s->cv.notify_all();
        }
        void ResetEvent()
        {
            const auto s = _s;
            std::lock_guard l{ s->m };
            s->signaled = false;
        }
        void wait()
        {
            const auto s = _s;
            std::unique_lock l{ s->m };
            s->cv.wait(l, [&] { return s->signaled; });
            if (!s->manual)
            {
                s->signaled = false;
            }
        }
        bool wait(uint32_t timeoutMs)
        {
            const auto s = _s;
            std::unique_lock l{ s->m };
            const auto got = s->cv.wait_for(l, std::chrono::milliseconds{ timeoutMs }, [&] { return s->signaled; });
            if (got && !s->manual)
            {
                s->signaled = false;
            }
            return got;
        }

    private:
        std::shared_ptr<_event_state> _s{ std::make_shared<_event_state>() };
    };

    using unique_event = event;
    using slim_event = event;
    using slim_event_manual_reset = event;
    using slim_event_auto_reset = event;

    class srwlock
    {
    public:
        auto lock_shared() { return std::shared_lock{ _m }; }
        auto lock_exclusive() { return std::unique_lock{ _m }; }
        auto try_lock_shared() { return std::shared_lock{ _m, std::try_to_lock }; }
        auto try_lock_exclusive() { return std::unique_lock{ _m, std::try_to_lock }; }

    private:
        std::shared_mutex _m;
    };

    template<typename F>
    class scope_exit_op
    {
    public:
        explicit scope_exit_op(F f) : _f{ std::move(f) } {}
        ~scope_exit_op() { if (!_done) _f(); }
        void reset() noexcept { if (!_done) { _done = true; _f(); } }
        void release() noexcept { _done = true; }
        bool _done{ false };
        scope_exit_op(const scope_exit_op&) = delete;

    private:
        F _f;
    };
    template<typename F>
    scope_exit_op<std::decay_t<F>> scope_exit(F&& f) { return scope_exit_op<std::decay_t<F>>{ std::forward<F>(f) }; }

    template<typename T = char>
    struct [[maybe_unused]] hide_name
    {
        T value{};
    };

    using zwstring_view = std::wstring_view;

    template<typename T, typename... Args>
    T str_printf(std::wstring_view format, Args&&... args)
    {
        wchar_t buf[1024];
        const auto n = swprintf(buf, std::size(buf), std::wstring{ format }.c_str(), std::forward<Args>(args)...);
        std::wstring wide{ buf, n > 0 ? static_cast<size_t>(n) : 0 };
        if constexpr (std::is_same_v<T, std::wstring>)
        {
            return wide;
        }
        else
        {
            std::string narrow;
            narrow.reserve(wide.size());
            for (const auto c : wide)
            {
                narrow.push_back(static_cast<char>(c & 0x7F));
            }
            return narrow;
        }
    }

    inline HRESULT ResultFromCaughtException() noexcept
    {
        try
        {
            throw;
        }
        catch (const ResultException& e)
        {
            return e.GetErrorCode();
        }
        catch (const std::bad_alloc&)
        {
            return E_OUTOFMEMORY;
        }
        catch (...)
        {
            return E_FAIL;
        }
    }
    template<typename T>
    T* ThrowLastErrorIfNull(T* p)
    {
        if (p == nullptr)
        {
            throw ResultException{ HRESULT_FROM_WIN32(GetLastError()) };
        }
        return p;
    }
    template<typename T>
    T* ThrowHrIfNull(HRESULT hr, T* p)
    {
        if (p == nullptr)
        {
            throw ResultException{ hr };
        }
        return p;
    }
} // namespace wil

#define THROW_LAST_ERROR_IF_NULL(p) (::wil::ThrowLastErrorIfNull(p))
#define THROW_HR_IF_NULL(hr, p) (::wil::ThrowHrIfNull(hr, p))
#define SUCCEEDED_LOG(hr) SUCCEEDED(hr)
#define FAILED_LOG(hr) FAILED(hr)


#define WI_EnumValue(x) (static_cast<uint64_t>(x))
#define WI_IsFlagSet(x, flag) ((WI_EnumValue(x) & WI_EnumValue(flag)) != 0)
#define WI_IsFlagClear(x, flag) ((WI_EnumValue(x) & WI_EnumValue(flag)) == 0)
#define WI_IsAnyFlagSet(x, flags) ((WI_EnumValue(x) & WI_EnumValue(flags)) != 0)
#define WI_AreAnyFlagsSet(x, flags) WI_IsAnyFlagSet(x, flags)
#define WI_AreAllFlagsSet(x, flags) ((WI_EnumValue(x) & WI_EnumValue(flags)) == WI_EnumValue(flags))
#define WI_AreAllFlagsClear(x, flags) ((WI_EnumValue(x) & WI_EnumValue(flags)) == 0)
#define WI_SetFlag(x, flag) ((x) = static_cast<std::remove_reference_t<decltype(x)>>((WI_EnumValue(x) | WI_EnumValue(flag))))
#define WI_SetFlagIf(x, flag, cond) \
    do                              \
    {                               \
        if (cond)                   \
        {                           \
            WI_SetFlag(x, flag);    \
        }                           \
    } while (0, 0)
#define WI_ClearFlag(x, flag) ((x) = static_cast<std::remove_reference_t<decltype(x)>>((WI_EnumValue(x) & ~WI_EnumValue(flag))))
#define WI_ClearFlagIf(x, flag, cond) \
    do                                \
    {                                 \
        if (cond)                     \
        {                             \
            WI_ClearFlag(x, flag);    \
        }                             \
    } while (0, 0)
#define WI_SetAllFlags(x, flags) ((x) = static_cast<std::remove_reference_t<decltype(x)>>((WI_EnumValue(x) | WI_EnumValue(flags))))
#define WI_ClearAllFlags(x, flags) ((x) = static_cast<std::remove_reference_t<decltype(x)>>((WI_EnumValue(x) & ~WI_EnumValue(flags))))
#define WI_ToggleFlag(x, flag) ((x) = static_cast<std::remove_reference_t<decltype(x)>>((WI_EnumValue(x) ^ WI_EnumValue(flag))))
#define WI_UpdateFlag(x, flag, on) ((on) ? WI_SetFlag(x, flag) : WI_ClearFlag(x, flag))
#define WI_ToUnderlying(x) (WI_EnumValue(x))

#define THROW_HR(hr) throw ::wil::ResultException{ (hr) }
#define THROW_HR_IF(hr, cond) \
    do                        \
    {                         \
        if (cond)             \
        {                     \
            THROW_HR(hr);     \
        }                     \
    } while (0, 0)

#define THROW_IF_FAILED(hr)              \
    do                                   \
    {                                    \
        const auto __hrTmp = (hr);       \
        if (FAILED(__hrTmp))             \
        {                                \
            THROW_HR(__hrTmp);           \
        }                                \
    } while (0, 0)
#define THROW_IF_NULL_ALLOC(p) THROW_HR_IF_NULL(E_OUTOFMEMORY, p)
#define THROW_BAD_ALLOC_IF_NULL(p) THROW_HR_IF_NULL(E_OUTOFMEMORY, p)
#define THROW_INVALIDARG_IF(cond) THROW_HR_IF(E_INVALIDARG, cond)
#define THROW_INVALIDARG_NULLREF(p) THROW_HR_IF_NULL(E_INVALIDARG, p)
#define THROW_LAST_ERROR_IF(cond)            \
    do                                       \
    {                                        \
        if (cond)                            \
        {                                    \
            const auto __gle = GetLastError(); \
            THROW_HR(HRESULT_FROM_WIN32(__gle)); \
        }                                    \
    } while (0, 0)

#define THROW_IF_NTSTATUS_FAILED(st) THROW_IF_FAILED(HRESULT_FROM_NT(st))
#define THROW_WIN32_IF_MSG(err, cond, msg) THROW_WIN32_IF(err, cond)
#define THROW_WIN32(err) THROW_HR(HRESULT_FROM_WIN32(err))
#define THROW_WIN32_IF(err, cond) THROW_HR_IF(HRESULT_FROM_WIN32(err), cond)
#define THROW_NULL_ALLOC() THROW_HR(E_OUTOFMEMORY)

#define RETURN_HR(hr) return (hr)
#define RETURN_HR_IF(hr, cond) \
    do                         \
    {                          \
        if (cond)              \
        {                      \
            RETURN_HR(hr);     \
        }                      \
    } while (0, 0)
#define RETURN_HR_IF_NULL(hr, p) RETURN_HR_IF(hr, (p) == nullptr)
#define RETURN_IF_FAILED(hr)               \
    do                                     \
    {                                      \
        const auto __hrTmp = (hr);         \
        if (FAILED(__hrTmp))               \
        {                                  \
            RETURN_HR(__hrTmp);            \
        }                                  \
    } while (0, 0)
#define RETURN_IF_NTSTATUS_FAILED(st) RETURN_IF_FAILED(HRESULT_FROM_NT(st))
#define RETURN_WIN32(err) RETURN_HR(HRESULT_FROM_WIN32(err))
#define RETURN_IF_NULL_ALLOC(p) RETURN_HR_IF_NULL(E_OUTOFMEMORY, p)
#define RETURN_IF_WIN32_BOOL_FALSE(cond)          \
    do                                            \
    {                                             \
        if (!(cond))                              \
        {                                         \
            RETURN_WIN32(GetLastError());         \
        }                                         \
    } while (0, 0)
#define THROW_LAST_ERROR_IF_AND_IGNORE_BAD_GLE(cond) THROW_LAST_ERROR_IF(cond)
#define THROW_IF_WIN32_BOOL_FALSE(cond) THROW_LAST_ERROR_IF(!(cond))
#define RETURN_LAST_ERROR_IF(cond) RETURN_HR_IF(HRESULT_FROM_WIN32(GetLastError()), cond)

#define LOG_HR(hr) ::wil::LogHR((hr), __func__)
#define LOG_HR_IF(hr, cond) \
    do                      \
    {                       \
        if (cond)           \
        {                   \
            LOG_HR(hr);     \
        }                   \
    } while (0, 0)
#define LOG_HR_IF_NULL(hr, p) LOG_HR_IF(hr, (p) == nullptr)
#define LOG_IF_FAILED(hr) (hr)
#define LOG_LAST_ERROR() LOG_HR(HRESULT_FROM_WIN32(GetLastError()))
#define LOG_LAST_ERROR_IF(cond) LOG_HR_IF(HRESULT_FROM_WIN32(GetLastError()), cond)
#define LOG_WIN32(err) LOG_HR(HRESULT_FROM_WIN32(err))
#define LOG_CAUGHT_EXCEPTION() ::wil::LogHR(::wil::ResultFromCaughtException(), __func__)
#define LOG_CAUGHT_EXCEPTION_IF(cond) LOG_HR_IF(::wil::ResultFromCaughtException(), cond)

#define CATCH_RETURN()                   \
    catch (const ::wil::ResultException & __re) { return __re.GetErrorCode(); } \
    catch (...)                          \
    {                                    \
        LOG_CAUGHT_EXCEPTION();          \
        return E_FAIL;                   \
    }
#define CATCH_FAIL_FAST()                                    \
    catch (...)                                              \
    {                                                        \
        FAIL_FAST_HR(HRESULT_FROM_WIN32(ERROR_UNHANDLED_EXCEPTION)); \
    }
#define FAIL_FAST_IF_WIN32_BOOL_FALSE(cond) FAIL_FAST_IF(!(cond))
#define FAIL_FAST_IF_NULL_ALLOC(p) FAIL_FAST_IF((p) == nullptr)
#define RETURN_IF_WIN32_ERROR(cond, err) RETURN_HR_IF(HRESULT_FROM_WIN32(err), cond)
#define LOG_WIN32_IF_FAILED(cond) LOG_LAST_ERROR_IF(!(cond))

#define CATCH_LOG()        \
    catch (...)            \
    {                      \
        LOG_CAUGHT_EXCEPTION(); \
    }
#define CATCH_RETURN_IGNORE(catchHr) CATCH_RETURN()

#define FAIL_FAST() abort()
#define FAIL_FAST_IF(cond) \
    do                     \
    {                      \
        if (cond)          \
        {                  \
            FAIL_FAST();   \
        }                  \
    } while (0, 0)
#define FAIL_FAST_HR(hr) THROW_HR(hr)
#define FAIL_FAST_IF_NULL(p) FAIL_FAST_IF((p) == nullptr)
#define FAIL_FAST_IF_FAILED(hr) THROW_IF_FAILED(hr)

#define RETURN_IF_TRUE(cond) RETURN_HR_IF(S_OK, cond)

#define FAIL_FAST_LAST_ERROR_IF(cond) LOG_LAST_ERROR_IF(cond)

#include <cassert>
#define WI_ASSERT(cond) assert(cond)

#define RETURN_CAUGHT_EXCEPTION() return E_FAIL

namespace wil
{
    inline size_t IntToSizeT(int v) { return static_cast<size_t>(v); }
    inline int SizeTToInt(size_t v) { return static_cast<int>(v); }
    inline size_t SizeTAdd(size_t a, size_t b) { return a + b; }
    inline size_t SizeTMul(size_t a, size_t b) { return a * b; }
}
