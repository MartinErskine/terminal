// wtl_gui — X11 + Xft GUI front-end for the Windows Terminal VT engine.
// Live bash in a PTY, rendered from the engine's TextBuffer with colors.
#include <LibraryIncludes.h>

#include <winrt/Microsoft.Terminal.Core.h>

#include "../../src/renderer/inc/DummyRenderer.hpp"
#include "../../src/cascadia/TerminalCore/Terminal.hpp"

#include <til/u8u16convert.h>

// Engine defines class Cursor; X11 X.h typedefs Cursor. Rename the X11 one.
#define Cursor X11CursorTypedef
#include <X11/Xlib.h>
#include <X11/keysym.h>
#include <X11/Xutil.h>
#include <X11/Xft/Xft.h>
#undef Cursor

#include <pty.h>
#include <termios.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include <poll.h>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <array>
#include <chrono>

using namespace Microsoft::Terminal::Core;
using namespace Microsoft::Console::Types;

static const char* FONT_SPEC = "JetBrains Mono:size=11";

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

// ---- X state -----------------------------------------------------------
static Display* dpy;
static int scr;
static Window win;
static Visual* vis;
static Colormap cmap;
static XftFont* font;
static XftFont* boldFont;
static XftDraw* xdraw;
static Pixmap pixmap;
static GC gc;
static int cellW, cellH, fontAscent;
static int cols = 80, rows = 24;
static int winW = 80 * 8, winH = 24 * 20; // actual window pixel size
static Atom wmDelete;
static Bool cursorVisible = True;

static XftColor mkColor(unsigned rgb) // rgb as 0xRRGGBB
{
    XRenderColor rc;
    const unsigned r = (rgb >> 16) & 0xFF, g = (rgb >> 8) & 0xFF, b = rgb & 0xFF;
    rc.red = r * 257; rc.green = g * 257; rc.blue = b * 257; rc.alpha = 0xffff;
    XftColor c;
    XftColorAllocValue(dpy, vis, cmap, &rc, &c);
    return c;
}

static XftColor cFg, cBg;

// lookup cache: 0xRRGGBB -> XftColor
static XftColor colorCache[8192];
static unsigned colorCacheKeys[8192];
static const XftColor* xftColor(COLORREF cref)
{
    const unsigned rgb = ((cref & 0xFF) << 16) | (cref & 0xFF00) | ((cref >> 16) & 0xFF);
    const unsigned slot = rgb & 8191;
    if (colorCacheKeys[slot] != rgb)
    {
        colorCacheKeys[slot] = rgb;
        colorCache[slot] = mkColor(rgb);
    }
    return &colorCache[slot];
}

// ---- PTY + engine ------------------------------------------------------
static int master = -1;
static Terminal* gTerm = nullptr;
static std::string u8buf;
static std::vector<char> chunk(65536);
static Bool quit = False;

static void sendToPty(std::string_view s)
{
    std::ignore = ::write(master, s.data(), s.size());
}

static void pumpPty(bool block)
{
    for (;;)
    {
        struct pollfd pfd { master, POLLIN, 0 };
        const int r = poll(&pfd, 1, block ? -1 : 0);
        block = false;
        if (r <= 0) return;
        const ssize_t n = read(master, chunk.data(), chunk.size());
        if (n <= 0) { quit = True; return; }
        u8buf.append(chunk.data(), (size_t)n);

        size_t safeLen = u8buf.size();
        while (safeLen > 0 && (uint8_t)u8buf[safeLen - 1] >= 0x80)
        {
            size_t k = safeLen;
            while (k > 0 && (((uint8_t)u8buf[k - 1] & 0xC0) == 0x80)) k--;
            if (k == 0) { safeLen = 0; break; }
            const uint8_t b = (uint8_t)u8buf[k - 1];
            const int need = b >= 0xF0 ? 4 : b >= 0xE0 ? 3 : b >= 0xC0 ? 2 : 1;
            if ((ssize_t)(safeLen - k + 1) < need) { safeLen = k - 1; }
            else break;
        }
        if (safeLen > 0)
        {
            std::wstring utf16;
            THROW_IF_FAILED(til::u8u16(std::string_view{ u8buf }.substr(0, safeLen), utf16));
            u8buf.erase(0, safeLen);
            gTerm->Write(std::wstring_view{ utf16 });
        }
    }
}

// ---- rendering ----------------------------------------------------------
static volatile sig_atomic_t dumpRequested = 0;
static void onUsr1(int) { dumpRequested = 1; }

// debug: dump the engine buffer to stderr
static void dumpBuffer()
{
    auto term = gTerm;
    auto lock = term->LockForReading();
    auto& screen = term->GetTextBuffer();
    const auto viewport = term->GetViewport();
    fprintf(stderr, "---- buffer dump ----\n");
    for (auto y = viewport.Top(); y <= viewport.BottomInclusive(); ++y)
    {
        std::wstring line;
        auto it = screen.GetTextDataAt({ viewport.Left(), y }, viewport);
        for (auto x = viewport.Left(); x <= viewport.RightInclusive(); ++x, ++it)
        {
            if (!it) break;
            const auto sv = *it;
            line += sv.empty() ? L' ' : sv[0];
        }
        const auto t = line.find_last_not_of(L' ');
        if (t == std::wstring::npos) line.clear(); else line.resize(t + 1);
        const auto s = narrowU8(line);
        fprintf(stderr, "| %s\n", s.c_str());
    }
    fflush(stderr);
}

static void render()
{
    if (dumpRequested) { dumpRequested = 0; dumpBuffer(); }
    auto term = gTerm;
    auto lock = term->LockForReading();
    auto& screen = term->GetTextBuffer();
    const auto viewport = term->GetViewport();
    const auto cur = term->GetViewportRelativeCursorPosition();

    XSetForeground(dpy, gc, cBg.pixel);
    XFillRectangle(dpy, pixmap, gc, 0, 0, winW, winH);

    for (auto y = viewport.Top(); y <= viewport.BottomInclusive(); ++y)
    {
        const ROW& row = screen.GetRowByOffset(y);
        const auto rowW = gsl::narrow_cast<int>(row.size());
        const int gy = y - viewport.Top();
        auto it = screen.GetTextDataAt({ viewport.Left(), y }, viewport);
        for (int x = 0; x < cols; ++x)
        {
            if (x >= rowW || !it) break;
            wchar_t ch = (*it).empty() ? L' ' : (*it)[0];
            ++it;
            if (ch == 0 || ch == L' ') continue;
            const auto attr = row.GetAttrByColumn(x);
            const auto [fgRef, bgRef] = term->GetAttributeColors(attr);
            if (bgRef != 0) // non-default bg resolved to a color
            {
                XSetForeground(dpy, gc, xftColor(bgRef)->pixel);
                XFillRectangle(dpy, pixmap, gc, x * cellW, gy * cellH, cellW, cellH);
            }
            XftFont* face = (attr.IsBold(true) && boldFont != font) ? boldFont : font;
            const wchar_t u16[2] = { ch, 0 };
            XftDrawString16(xdraw, xftColor(fgRef), face, x * cellW, gy * cellH + fontAscent,
                            reinterpret_cast<const XftChar16*>(u16), 1);
        }
    }

    // cursor block
    if (cursorVisible && cur.x >= 0 && cur.x < cols && cur.y >= 0 && cur.y < rows)
    {
        const auto y = viewport.Top() + cur.y;
        const ROW& row = screen.GetRowByOffset(y);
        wchar_t ch = L' ';
        if (cur.x < gsl::narrow_cast<int>(row.size()))
        {
            auto it = screen.GetTextDataAt({ viewport.Left(), y }, viewport);
            for (int x = 0; x <= cur.x && it; ++x, ++it) { const auto sv = *it; ch = sv.empty() ? L' ' : sv[0]; }
        }
        XSetForeground(dpy, gc, cFg.pixel);
        XFillRectangle(dpy, pixmap, gc, cur.x * cellW, cur.y * cellH, cellW, cellH);
        if (ch != L' ')
        {
            const wchar_t u16[2] = { ch, 0 };
            XftDrawString16(xdraw, &cBg, font, cur.x * cellW, cur.y * cellH + fontAscent,
                            reinterpret_cast<const XftChar16*>(u16), 1);
        }
    }
}

int main(int argc, char** argv)
{
    const char* cmd = (argc > 1) ? argv[1] : "bash";

    dpy = XOpenDisplay(NULL);
    if (!dpy) { fprintf(stderr, "cannot open X display (DISPLAY=%s)\n", getenv("DISPLAY") ? getenv("DISPLAY") : "(unset)"); return 1; }
    scr = DefaultScreen(dpy);
    vis = DefaultVisual(dpy, scr);
    cmap = DefaultColormap(dpy, scr);

    font = XftFontOpenName(dpy, scr, FONT_SPEC);
    if (!font) { fprintf(stderr, "cannot open font '%s'\n", FONT_SPEC); return 1; }
    {
        std::string bold = FONT_SPEC;
        auto pos = bold.find(":size");
        bold.insert(pos + 1, "bold:");
        boldFont = XftFontOpenName(dpy, scr, bold.c_str());
        if (!boldFont) boldFont = font;
    }
    XGlyphInfo gi;
    XftTextExtents16(dpy, font, reinterpret_cast<const XftChar16*>(L"W"), 1, &gi);
    cellW = gi.xOff;
    fontAscent = font->ascent;
    cellH = font->ascent + font->descent;

    win = XCreateSimpleWindow(dpy, RootWindow(dpy, scr),
                              100, 100, cols * cellW, rows * cellH, 1,
                              BlackPixel(dpy, scr), BlackPixel(dpy, scr));
    pixmap = XCreatePixmap(dpy, win, cols * cellW, rows * cellH, DefaultDepth(dpy, scr));
    gc = XCreateGC(dpy, pixmap, 0, nullptr);
    xdraw = XftDrawCreate(dpy, pixmap, vis, cmap);

    XSelectInput(dpy, win, ExposureMask | KeyPressMask | StructureNotifyMask);
    wmDelete = XInternAtom(dpy, "WM_DELETE_WINDOW", False);
    XSetWMProtocols(dpy, win, &wmDelete, 1);
    XStoreName(dpy, win, "wtl — Windows Terminal engine on Linux");
    XMapWindow(dpy, win);

    cBg = mkColor(0x0C0C0C); // Campbell
    cFg = mkColor(0xCCCCCC);

    // ---- engine setup ----
    Terminal term;
    gTerm = &term;
    DummyRenderer renderer(&term);
    term.Create({ cols, rows }, 2000, renderer);

    term.SetWriteInputCallback([](std::wstring_view) {});
    term.SetWarningBellCallback([] {});
    term.SetTitleChangedCallback([](std::wstring_view t) {
        const auto s = narrowU8(t);
        XStoreName(dpy, win, s.c_str());
    });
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

    // ---- pty ----
    struct winsize ws = {};
    ws.ws_col = cols; ws.ws_row = rows;
    signal(SIGWINCH, SIG_IGN);
    const pid_t pid = forkpty(&master, nullptr, nullptr, &ws);
    if (pid < 0) { perror("forkpty"); return 1; }
    if (pid == 0)
    {
        setenv("TERM", "xterm-256color", 1);
        setenv("COLORTERM", "truecolor", 1);
        execlp(cmd, cmd, (char*)nullptr);
        _exit(127);
    }

    signal(SIGUSR1, onUsr1);

    // ---- event loop ----
    while (!quit)
    {
        while (XPending(dpy))
        {
            XEvent ev;
            XNextEvent(dpy, &ev);
            switch (ev.type)
            {
            case ClientMessage:
                if ((Atom)ev.xclient.data.l[0] == wmDelete) quit = True;
                break;
            case ConfigureNotify:
            {
                winW = ev.xconfigure.width > 1 ? ev.xconfigure.width : winW;
                winH = ev.xconfigure.height > 1 ? ev.xconfigure.height : winH;
                const int newCols = winW / cellW;
                const int newRows = winH / cellH;
                XFreePixmap(dpy, pixmap);
                pixmap = XCreatePixmap(dpy, win, winW, winH, DefaultDepth(dpy, scr));
                XftDrawChange(xdraw, pixmap);
                if (newCols >= 10 && newRows >= 3 && (newCols != cols || newRows != rows))
                {
                    cols = newCols;
                    rows = newRows;
                    std::ignore = term.UserResize({ cols, rows });
                    struct winsize wsz = {};
                    wsz.ws_col = cols; wsz.ws_row = rows;
                    wsz.ws_xpixel = winW; wsz.ws_ypixel = winH;
                    std::ignore = ioctl(master, TIOCSWINSZ, &wsz);
                }
                break;
            }
            case KeyPress:
            {
                KeySym ks = NoSymbol;
                char buf[32];
                const int len = XLookupString(&ev.xkey, buf, sizeof(buf) - 1, &ks, nullptr);
                std::string out;
                switch (ks)
                {
                case XK_Up:    out = "\x1b[A"; break;
                case XK_Down:  out = "\x1b[B"; break;
                case XK_Right: out = "\x1b[C"; break;
                case XK_Left:  out = "\x1b[D"; break;
                case XK_Home:  out = "\x1b[H"; break;
                case XK_End:   out = "\x1b[F"; break;
                case XK_Prior: out = "\x1b[5~"; break;
                case XK_Next:  out = "\x1b[6~"; break;
                case XK_Insert:out = "\x1b[2~"; break;
                case XK_Delete:out = "\x1b[3~"; break;
                case XK_F1:    out = "\x1bOP"; break;
                case XK_F2:    out = "\x1bOQ"; break;
                case XK_F3:    out = "\x1bOR"; break;
                case XK_F4:    out = "\x1bOS"; break;
                case XK_F5:    out = "\x1b[15~"; break;
                case XK_F6:    out = "\x1b[17~"; break;
                case XK_F7:    out = "\x1b[18~"; break;
                case XK_F8:    out = "\x1b[19~"; break;
                case XK_F9:    out = "\x1b[20~"; break;
                case XK_F10:   out = "\x1b[21~"; break;
                case XK_F11:   out = "\x1b[23~"; break;
                case XK_F12:   out = "\x1b[24~"; break;
                default:
                    if (len > 0) out.assign(buf, len);
                    break;
                }
                if (!out.empty()) sendToPty(out);
                break;
            }
            default: break;
            }
        }

        pumpPty(false);

        render();
        XCopyArea(dpy, pixmap, win, gc, 0, 0, winW, winH, 0, 0);
        XFlush(dpy);

        static auto lastBlink = std::chrono::steady_clock::now();
        const auto now = std::chrono::steady_clock::now();
        if (now - lastBlink > std::chrono::milliseconds(500))
        {
            cursorVisible = cursorVisible ? False : True;
            lastBlink = now;
        }

        std::ignore = usleep(8 * 1000);
    }

    kill(pid, SIGTERM);
    close(master);
    XftDrawDestroy(xdraw);
    XFreeGC(dpy, gc);
    XFreePixmap(dpy, pixmap);
    XCloseDisplay(dpy);
    return 0;
}
