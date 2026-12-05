// Linux port shim: Windows.Foundation projection basics.
#pragma once
#ifndef WINRT_WINDOWS_FOUNDATION_H
#define WINRT_WINDOWS_FOUNDATION_H

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace winrt
{
    // hstring: a struct (forward-declared as such by til/type_traits.h) with std::wstring semantics.
    struct hstring : std::wstring
    {
        using std::wstring::wstring;
        hstring() = default;
        hstring(const std::wstring& s) : std::wstring{ s } {}
        hstring(std::wstring&& s) noexcept : std::wstring{ std::move(s) } {}
        hstring& operator=(const std::wstring& s) { static_cast<std::wstring&>(*this) = s; return *this; }
    };

    struct guid
    {
        uint32_t Data1;
        uint16_t Data2;
        uint16_t Data3;
        std::array<uint8_t, 8> Data4;
    };

    template<typename T>
    using com_array = std::vector<T>;

    namespace impl
    {
    }

    template<typename T>
    struct weak_ref
    {
    };
} // namespace winrt

namespace winrt::Windows::Foundation
{
    struct Point
    {
        float X = 0;
        float Y = 0;
    };
    struct Size
    {
        float Width = 0;
        float Height = 0;
    };
    template<typename T>
    struct IReference
    {
    };
} // namespace winrt::Windows::Foundation

namespace winrt::Windows::System
{
    enum class VirtualKeyModifiers : uint32_t
    {
        None = 0,
        Control = 0x1,
        Menu = 0x2,
        Shift = 0x4,
        Windows = 0x8,
    };
} // namespace winrt::Windows::System

#endif
