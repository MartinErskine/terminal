// wtl_demo — headless test of the Windows Terminal engine on Linux.
// Forks a PTY running bash, feeds output through TerminalCore's VT engine,
// and dumps the visible screen buffer to stdout.
#include <LibraryIncludes.h>

#include <winrt/Microsoft.Terminal.Core.h>

#include "../../src/renderer/inc/DummyRenderer.hpp"
#include "../../src/cascadia/TerminalCore/Terminal.hpp"

#include <til/u8u16convert.h>

#include <pty.h>
#include <termios.h>
#include <unistd.h>
#include <poll.h>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <chrono>
#include <string>

using namespace Microsoft::Terminal::Core;
using namespace Microsoft::Console::Types;

static const int COLS = 80;
static const int ROWS = 24;

static std::string narrowU8(const std::wstring_view w)
{
    std::string u8;
    for (size_t i = 0; i < w.size(); ++i)
    {
        uint32_t cp = w[i];
        if (cp >= 0xD800 && cp <= 0xDBFF && i + 1 < w.size())
        {
            cp = 0x10000 + ((cp - 0xD800) << 10) + (w[i + 1] - 0xDC00);
            ++i;
        }
        if (cp < 0x80) u8.push_back(static_cast<char>(cp));
        else if (cp < 0x800) { u8.push_back(static_cast<char>(0xC0 | (cp >> 6))); u8.push_back(static_cast<char>(0x80 | (cp & 0x3F))); }
        else if (cp < 0x10000) { u8.push_back(static_cast<char>(0xE0 | (cp >> 12))); u8.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F))); u8.push_back(static_cast<char>(0x80 | (cp & 0x3F))); }
        else { u8.push_back(static_cast<char>(0xF0 | (cp >> 18))); u8.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F))); u8.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F))); u8.push_back(static_cast<char>(0x80 | (cp & 0x3F))); }
    }
    return u8;
}

static void dumpScreen(Terminal& term, const char* label)
{
    auto lock = term.LockForReading();
    auto& screen = term.GetTextBuffer();
    const auto viewport = term.GetViewport();
    const auto title = std::wstring(term.GetConsoleTitle());
    printf("\n===== title=%s =====\n", narrowU8(title).c_str());
    for (auto y = viewport.Top(); y < viewport.BottomInclusive(); ++y)
    {
        std::wstring line;
        auto it = screen.GetTextDataAt({ viewport.Left(), y }, viewport);
        for (auto x = viewport.Left(); x <= viewport.RightInclusive(); ++x, ++it)
        {
            if (!it) { break; }
            line += *it;
        }
        // trim trailing spaces
        const auto t = line.find_last_not_of(L' ');
        if (t == std::wstring::npos) line.clear(); else line.resize(t + 1);
        printf("| %s\n", narrowU8(line).c_str());
    }
    const auto cur = term.GetViewportRelativeCursorPosition();
    printf("(cursor at %d,%d)\n", cur.x, cur.y);
}

int main(int argc, char** argv)
{
    const char* cmd = (argc > 1) ? argv[1] : "bash";
    struct winsize ws = {};
    ws.ws_col = COLS;
    ws.ws_row = ROWS;

    int master = -1;
    const pid_t pid = forkpty(&master, nullptr, nullptr, &ws);
    if (pid < 0) { perror("forkpty"); return 1; }
    if (pid == 0)
    {
        // child
        setenv("TERM", "xterm-256color", 1);
        execlp(cmd, cmd, (char*)nullptr);
        _exit(127);
    }

    // parent: engine setup
    Terminal term;
    DummyRenderer renderer(&term);
    term.Create({ COLS, ROWS }, 2000, renderer);

    term.SetWriteInputCallback([&master](std::wstring_view str) {
        std::string u8;
        for (size_t i = 0; i < str.size(); ++i)
        {
            uint32_t cp = str[i];
            if (cp >= 0xD800 && cp <= 0xDBFF && i + 1 < str.size())
            {
                cp = 0x10000 + ((cp - 0xD800) << 10) + (str[i + 1] - 0xDC00);
                ++i;
            }
            if (cp < 0x80) u8.push_back(static_cast<char>(cp));
            else if (cp < 0x800) { u8.push_back(static_cast<char>(0xC0 | (cp >> 6))); u8.push_back(static_cast<char>(0x80 | (cp & 0x3F))); }
            else if (cp < 0x10000) { u8.push_back(static_cast<char>(0xE0 | (cp >> 12))); u8.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F))); u8.push_back(static_cast<char>(0x80 | (cp & 0x3F))); }
            else { u8.push_back(static_cast<char>(0xF0 | (cp >> 18))); u8.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F))); u8.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F))); u8.push_back(static_cast<char>(0x80 | (cp & 0x3F))); }
        }
        std::ignore = ::write(master, u8.data(), u8.size());
    });
    term.SetWarningBellCallback([] {});
    term.SetTitleChangedCallback([](std::wstring_view) {});
    term.SetScrollPositionChangedCallback([](int, int, int) {});
    term.SetShowWindowCallback([](bool) {});
    term.SetCopyToClipboardCallback([](wil::zwstring_view) {});
    term.TaskbarProgressChangedCallback([] {});
    term.CompletionsChangedCallback([](std::wstring_view, unsigned int) {});
    term.SetPlayMidiNoteCallback([](const int, const int, const std::chrono::microseconds) {});
    term.SetSearchMissingCommandCallback([](std::wstring_view, const til::CoordType) {});
    term.SetShowNotificationCallback([](std::wstring_view, std::wstring_view) {});
    term.SetClearQuickFixCallback([] {});
    term.SetWindowSizeChangedCallback([](int32_t, int32_t) {});
    if (getenv("WTL_MIN"))
    {
        term.Write(L"Hello, ENGINE!\r\nSecond line 12345\r\n");
        dumpScreen(term, "minimal");
        wprintf(L"DEMO_OK_MIN\n");
        return 0;
    }
    // kick off with a prompt
    const char* initial = "\r\n";
    std::ignore = write(master, initial, 2);

    std::string u8buf; // persists partial UTF-8 across reads
    std::vector<char> chunk(4096);

    auto pump = [&](int waitMs) {
        auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(waitMs);
        for (;;)
        {
            const int leftMs = (int)std::chrono::duration_cast<std::chrono::milliseconds>(deadline - std::chrono::steady_clock::now()).count();
            if (leftMs < 0) break;
            struct pollfd pfd { master, POLLIN, 0 };
            const int r = poll(&pfd, 1, leftMs);
            if (r <= 0) break;
            const ssize_t n = read(master, chunk.data(), chunk.size());
            if (n <= 0) return false; // EOF
            u8buf.append(chunk.data(), (size_t)n);
            // convert whole codepoints; keep tail
            std::string complete;
            size_t safeLen = u8buf.size();
            // find last UTF-8 start that is complete
            while (safeLen > 0 && (uint8_t)u8buf[safeLen - 1] >= 0x80)
            {
                // walk back to start byte
                size_t k = safeLen;
                while (k > 0 && (((uint8_t)u8buf[k - 1] & 0xC0) == 0x80)) k--;
                if (k > 0)
                {
                    const uint8_t b = (uint8_t)u8buf[k - 1];
                    int need = b >= 0xF0 ? 4 : b >= 0xE0 ? 3 : b >= 0xC0 ? 2 : 1;
                    if ((ssize_t)(safeLen - k + 1) < need) { safeLen = k - 1; break; }
                    else break;
                }
                else { break; }
            }
            std::wstring utf16;
            if (safeLen > 0)
            {
                THROW_IF_FAILED(til::u8u16(std::string_view{ u8buf }.substr(0, safeLen), utf16));
                term.Write(std::wstring_view{ utf16 });
                u8buf.erase(0, safeLen);
            }
            if (r == 0) break;
        }
        return true;
    };

    std::ignore = pump(1500);
    dumpScreen(term, "after startup");

    // send a command to the shell
    const char* command = "echo ENGINE_SAYS: $((40 + 2)); uname -sr; pwd\n";
    std::ignore = write(master, command, strlen(command));
    std::ignore = pump(1500);
    dumpScreen(term, "after command");

    // clean shutdown
    kill(pid, SIGTERM);
    close(master);
    wprintf(L"\nDEMO_OK\n");
    return 0;
}
