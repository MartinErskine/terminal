#pragma once
// Linux port shim: Feature_<X>::IsEnabled() constexpr stand-ins
// (normally MSBuild-generated from src/features.xml)
#define DEFINE_CONSOLEFEATURE(name) struct name { static constexpr bool IsEnabled() noexcept { return true; } }
DEFINE_CONSOLEFEATURE(Feature_VtChecksumReport);
DEFINE_CONSOLEFEATURE(Feature_ScrollbarMarks);
DEFINE_CONSOLEFEATURE(Feature_ShellCompletions);
DEFINE_CONSOLEFEATURE(Feature_KeypadModeEnabled);
DEFINE_CONSOLEFEATURE(Feature_TextSegments);
DEFINE_CONSOLEFEATURE(Feature_TerminalAppXDefault);
DEFINE_CONSOLEFEATURE(Feature_AdjustIndistinguishableText);
