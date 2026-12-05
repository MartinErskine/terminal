// Linux port shim: minimal C++/WinRT projection for Microsoft.Terminal.Core.
// Plain C++ structs + concrete classes mirroring ICoreSettings.idl — no COM involved.
#pragma once
#ifndef WINRT_MICROSOFT_TERMINAL_CORE_H
#define WINRT_MICROSOFT_TERMINAL_CORE_H

#include "Windows.Foundation.h"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace winrt::Microsoft::Terminal::Core
{
    enum class MatchMode : int32_t
    {
        None = 0,
        All = 1,
    };

    enum class CursorStyle : int32_t
    {
        Vintage = 0,
        Bar = 1,
        Underscore = 2,
        DoubleUnderscore = 3,
        FilledBox = 4,
        EmptyBox = 5,
    };

    enum class AdjustTextMode : int32_t
    {
        Never = 0,
        Indexed = 1,
        Always = 2,
        Automatic = 3,
    };

    struct Color
    {
        uint8_t R = 0;
        uint8_t G = 0;
        uint8_t B = 0;
        uint8_t A = 0;

        constexpr Color() = default;
        constexpr Color(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 0xFF) noexcept :
            R{ r }, G{ g }, B{ b }, A{ a } {}
    };

    struct OptionalColor
    {
        bool HasValue = false;
        Color Color{};
    };

    struct Point
    {
        int32_t X = 0;
        int32_t Y = 0;
    };

    struct Size
    {
        int32_t Width = 0;
        int32_t Height = 0;
    };

    struct Padding
    {
        float Left = 0;
        float Top = 0;
        float Right = 0;
        float Bottom = 0;
    };

    struct ControlKeyStates
    {
        uint32_t Value = 0;
    };

    template<typename T>
    struct IReference
    {
        std::optional<T> _value;
        IReference() = default;
        IReference(std::nullopt_t) noexcept {}
        IReference(T v) : _value{ v } {}
        explicit operator bool() const noexcept { return _value.has_value(); }
        bool operator==(std::nullptr_t) const noexcept { return !_value.has_value(); }
        bool operator!=(std::nullptr_t) const noexcept { return _value.has_value(); }
        T Value() const { return _value.value(); }
    };

    using ColorReference = IReference<Color>;

    // ---- settings/appearance/scheme interfaces become concrete classes ----
    class ICoreScheme
    {
    public:
        std::array<Color, 16> colorTable{};
        Color DefaultBackground() const noexcept { return defaultBackground; }
        Color DefaultForeground() const noexcept { return defaultForeground; }
        Color SelectionBackground() const noexcept { return selectionBackground; }
        Color CursorColor() const noexcept { return cursorColor; }
        void GetColorTable(com_array<Color>& out) const { out.assign(colorTable.begin(), colorTable.end()); }

        Color defaultBackground{ 0xCC, 0xCC, 0xCC };
        Color defaultForeground{ 0xCC, 0xCC, 0xCC };
        Color selectionBackground{ 0x2D, 0x7D, 0x99 };
        Color cursorColor{};
    };

    class ICoreAppearance : public virtual ICoreScheme
    {
    public:
        CursorStyle CursorShape() const noexcept { return cursorShape; }
        uint32_t CursorHeight() const noexcept { return cursorHeight; }
        bool IntenseIsBold() const noexcept { return intenseIsBold; }
        bool IntenseIsBright() const noexcept { return intenseIsBright; }
        AdjustTextMode AdjustIndistinguishableColors() const noexcept { return adjustTextMode; }

        CursorStyle cursorShape{ CursorStyle::Bar };
        uint32_t cursorHeight{ 25 };
        bool intenseIsBold{ true };
        bool intenseIsBright{ false };
        AdjustTextMode adjustTextMode{ AdjustTextMode::Automatic };
    };

    class ICoreSettings : public virtual ICoreAppearance
    {
    public:
        int32_t HistorySize() const noexcept { return historySize; }
        int32_t InitialRows() const noexcept { return initialRows; }
        int32_t InitialCols() const noexcept { return initialCols; }
        bool SnapOnInput() const noexcept { return snapOnInput; }
        bool AltGrAliasing() const noexcept { return altGrAliasing; }
        winrt::hstring AnswerbackMessage() const noexcept { return answerbackMessage; }
        winrt::hstring StartingTitle() const noexcept { return startingTitle; }
        bool SuppressApplicationTitle() const noexcept { return suppressApplicationTitle; }
        winrt::hstring WordDelimiters() const noexcept { return wordDelimiters; }
        bool ForceVTInput() const noexcept { return forceVTInput; }
        bool AllowKittyKeyboardMode() const noexcept { return allowKittyKeyboardMode; }
        bool AllowVtChecksumReport() const noexcept { return allowVtChecksumReport; }
        bool AllowVtCursorBlinking() const noexcept { return allowVtCursorBlinking; }
        bool AllowVtClipboardWrite() const noexcept { return allowVtClipboardWrite; }
        bool AllowOscNotifications() const noexcept { return allowOscNotifications; }
        bool TrimBlockSelection() const noexcept { return trimBlockSelection; }
        bool DetectURLs() const noexcept { return detectURLs; }
        bool CursorBlinking() const noexcept { return cursorBlinking; }
        ColorReference TabColor() const noexcept { return tabColor; }
        ColorReference StartingTabColor() const noexcept { return startingTabColor; }
        bool AutoMarkPrompts() const noexcept { return autoMarkPrompts; }
        bool RainbowSuggestions() const noexcept { return rainbowSuggestions; }

        int32_t historySize{ 9001 };
        int32_t initialRows{ 30 };
        int32_t initialCols{ 120 };
        bool snapOnInput{ true };
        bool altGrAliasing{ true };
        winrt::hstring answerbackMessage;
        winrt::hstring startingTitle;
        bool suppressApplicationTitle{ false };
        winrt::hstring wordDelimiters{ L" /\\()\"'-.,:;<>~!@#$%^&*|+=[]{}~?\u2502" };
        bool forceVTInput{ false };
        bool allowKittyKeyboardMode{ false };
        bool allowVtChecksumReport{ false };
        bool allowVtCursorBlinking{ true };
        bool allowVtClipboardWrite{ true };
        bool allowOscNotifications{ true };
        bool trimBlockSelection{ true };
        bool detectURLs{ true };
        bool cursorBlinking{ true };
        ColorReference tabColor;
        ColorReference startingTabColor;
        bool autoMarkPrompts{ true };
        bool rainbowSuggestions{ false };
    };
} // namespace winrt::Microsoft::Terminal::Core

// NOTE: the fmt::formatter<winrt::hstring> specialization lives in til/winrt.h
// (do NOT define it here as well or it is a redefinition).

#endif
