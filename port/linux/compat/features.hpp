#pragma once
// Linux port shim: Feature_<X>::IsEnabled() constexpr
#define DEFINE_CONSOLEFEATURE(name) struct name { static constexpr bool IsEnabled() noexcept { return true; } }
DEFINE_CONSOLEFEATURE(Feature_VtChecksumReport);
DEFINE_CONSOLEFEATURE(Feature_ScrollbarMarks);
DEFINE_CONSOLEFEATURE(Feature_ShellCompletions);
DEFINE_CONSOLEFEATURE(Feature_TerminalAppXFeed);
