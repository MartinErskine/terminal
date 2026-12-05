// wtl_gui — X11 + Xft GUI front-end for the Windows Terminal VT engine.
// Tabs, live bash per tab, rendered from the engine's TextBuffer with colors.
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
#include <memory>
#include <array>
#include <chrono>

using namespace Microsoft::Terminal::Core;
using namespace Microsoft::Console::Types;

static const char* FONT_SPEC = "JetBrains Mono:size=11";
static const int TABBAR_H = 26;
static const int TAB_PAD = 12;
static const int MAX_TAB_TITLE_W = 220;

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
static int winW = 1000, winH = 800;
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
static XftColor tabActiveBg, tabActiveFg, tabInactiveBg, tabInactiveFg, tabCloseFg, barBg;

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

// ---- tabs ---------------------------------------------------------------
struct Tab
{
    std::unique_ptr<Terminal> term;
    std::unique_ptr<DummyRenderer> renderer;
    pid_t pid = -1;
    int master = -1;
    std::string u8buf;
    std::wstring title = L"wtl";
    bool dead = false;
    std::vector<char> chunk = std::vector<char>(65536);
};

static std::vector<std::unique_ptr<Tab>> tabs;
static size_t active = 0;
static Bool quit = False;

static Tab* cur() { return tabs[active].get(); }

static void closeTab(size_t idx);
static void newTab(const char* cmd);

// ---- PTY I/O -------------------------------------------------------------
static void sendToPty(Tab& t, std::string_view s)
{
    if (t.master >= 0) std::ignore = ::write(t.master, s.data(), s.size());
}

static void pumpTab(Tab& t)
{
    for (;;)
    {
        struct pollfd pfd { t.master, POLLIN, 0 };
        if (poll(&pfd, 1, 0) <= 0) return;
        const ssize_t n = read(t.master, t.chunk.data(), t.chunk.size());
        if (n <= 0) { t.dead = true; return; }
        t.u8buf.append(t.chunk.data(), (size_t)n);

        size_t safeLen = t.u8buf.size();
        while (safeLen > 0 && (uint8_t)t.u8buf[safeLen - 1] >= 0x80)
        {
            size_t k = safeLen;
            while (k > 0 && (((uint8_t)t.u8buf[k - 1] & 0xC0) == 0x80)) k--;
            if (k == 0) { safeLen = 0; break; }
            const uint8_t b = (uint8_t)t.u8buf[k - 1];
            const int need = b >= 0xF0 ? 4 : b >= 0xE0 ? 3 : b >= 0xC0 ? 2 : 1;
            if ((ssize_t)(safeLen - k + 1) < need) { safeLen = k - 1; }
            else break;
        }
        if (safeLen > 0)
        {
            std::wstring utf16;
            THROW_IF_FAILED(til::u8u16(std::string_view{ t.u8buf }.substr(0, safeLen), utf16));
            t.u8buf.erase(0, safeLen);
            t.term->Write(std::wstring_view{ utf16 });
        }
    }
}

static void pumpAll()
{
    for (auto& t : tabs)
    {
        if (!t->dead) pumpTab(*t);
    }
    // reap dead tabs
    for (size_t i = 0; i < tabs.size();)
    {
        if (tabs[i]->dead)
        {
            const size_t n = tabs.size();
            closeTab(i);
            if (tabs.empty()) { quit = True; return; }
            if (active >= tabs.size()) active = tabs.size() - 1;
            (void)n;
        }
        else ++i;
    }
}

// ---- tab management -------------------------------------------------------
static void setTabTitle(Tab& t, std::wstring_view title)
{
    t.title = std::wstring(title);
    if (tabs[active].get() == &t)
    {
        const auto s = narrowU8(t.title);
        XStoreName(dpy, win, s.c_str());
    }
}

static void closeTab(size_t idx)
{
    if (idx >= tabs.size()) return;
    auto& t = *tabs[idx];
    if (t.pid > 0) kill(t.pid, SIGTERM);
    if (t.master >= 0) close(t.master);
    tabs.erase(tabs.begin() + idx);
    if (active >= tabs.size()) active = tabs.empty() ? 0 : tabs.size() - 1;
}

static void newTab(const char* cmd)
{
    auto t = std::make_unique<Tab>();
    t->term = std::make_unique<Terminal>();
    auto* termRaw = t->term.get();

    struct winsize ws = {};
    ws.ws_col = cols; ws.ws_row = rows;
    const pid_t pid = forkpty(&t->master, nullptr, nullptr, &ws);
    if (pid < 0) { perror("forkpty"); return; }
    if (pid == 0)
    {
        setenv("TERM", "xterm-256color", 1);
        setenv("COLORTERM", "truecolor", 1);
        execlp(cmd, cmd, (char*)nullptr);
        _exit(127);
    }
    t->pid = pid;

    t->renderer = std::make_unique<DummyRenderer>(termRaw);
    termRaw->Create({ cols, rows }, 2000, *t->renderer);

    auto* traw = t.get();
    termRaw->SetWriteInputCallback([traw](std::wstring_view) {});
    termRaw->SetWarningBellCallback([] {});
    termRaw->SetTitleChangedCallback([traw](std::wstring_view title) { setTabTitle(*traw, title); });
    termRaw->SetScrollPositionChangedCallback([](int, int, int) {});
    termRaw->SetShowWindowCallback([](bool) {});
    termRaw->SetCopyToClipboardCallback([](wil::zwstring_view) {});
    termRaw->TaskbarProgressChangedCallback([] {});
    termRaw->CompletionsChangedCallback([](std::wstring_view, unsigned int) {});
    termRaw->SetPlayMidiNoteCallback([](const int, const int, const std::chrono::microseconds) {});
    termRaw->SetSearchMissingCommandCallback([](std::wstring_view, const til::CoordType) {});
    termRaw->SetShowNotificationCallback([](std::wstring_view, std::wstring_view) {});
    termRaw->SetClearQuickFixCallback([] {});
    termRaw->SetWindowSizeChangedCallback([](int32_t, int32_t) {});

    const size_t pos = std::min(active + 1, tabs.size());
    tabs.insert(tabs.begin() + pos, std::move(t));
    active = pos;
}

// ---- rendering ----------------------------------------------------------
static volatile sig_atomic_t dumpRequested = 0;
static void onUsr1(int) { dumpRequested = 1; }

static void dumpBuffer()
{
    auto t = cur();
    auto lock = t->term->LockForReading();
    auto& screen = t->term->GetTextBuffer();
    const auto viewport = t->term->GetViewport();
    fprintf(stderr, "---- buffer dump ----\n");
    fprintf(stderr, "(tabs=%zu active=%zu)\n", tabs.size(), active);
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
        const auto tt = line.find_last_not_of(L' ');
        if (tt == std::wstring::npos) line.clear(); else line.resize(tt + 1);
        const auto s = narrowU8(line);
        fprintf(stderr, "| %s\n", s.c_str());
    }
    fflush(stderr);
}

static int textWidthPx(std::wstring_view s)
{
    const auto u8 = narrowU8(s);
    XGlyphInfo gi;
    XftTextExtentsUtf8(dpy, font, reinterpret_cast<const FcChar8*>(u8.data()), static_cast<int>(u8.size()), &gi);
    return gi.xOff;
}

static void renderTabBar()
{
    XSetForeground(dpy, gc, barBg.pixel);
    XFillRectangle(dpy, pixmap, gc, 0, 0, winW, TABBAR_H);

    int x = 4;
    for (size_t i = 0; i < tabs.size(); ++i)
    {
        auto& t = *tabs[i];
        std::wstring title = t.title;
        if (title.empty()) title = L"wtl";
        // truncate
        while (!title.empty() && textWidthPx(title) > MAX_TAB_TITLE_W - 2 * TAB_PAD - 16) title.pop_back();
        const int tw = textWidthPx(title) + 2 * TAB_PAD + 16; // +close button
        const bool isActive = i == active;

        XSetForeground(dpy, gc, (isActive ? tabActiveBg : tabInactiveBg).pixel);
        XFillRectangle(dpy, pixmap, gc, x, 0, tw, TABBAR_H);

        const auto u8 = narrowU8(title);
        XftDrawStringUtf8(xdraw, isActive ? &tabActiveFg : &tabInactiveFg, font,
                          x + TAB_PAD, (TABBAR_H + font->ascent - font->descent) / 2,
                          reinterpret_cast<const FcChar8*>(u8.data()), static_cast<int>(u8.size()));

        // close button
        const auto* cf = isActive ? &tabActiveFg : &tabInactiveFg;
        const int cx = x + tw - TAB_PAD - 6;
        const int cy = TABBAR_H / 2;
        XSetForeground(dpy, gc, cf->pixel);
        XftDrawStringUtf8(xdraw, cf, font, cx - 5, cy + 5,
                          reinterpret_cast<const FcChar8*>("\xc3\x97"), 2); // ×
        x += tw + 2;
    }

    // "+" new tab button
    XftDrawStringUtf8(xdraw, &tabInactiveFg, font, x + TAB_PAD, (TABBAR_H + font->ascent - font->descent) / 2,
                      reinterpret_cast<const FcChar8*>("+"), 1);
}

static void render()
{
    if (dumpRequested) { dumpRequested = 0; dumpBuffer(); }
    auto t = cur();
    auto lock = t->term->LockForReading();
    auto& screen = t->term->GetTextBuffer();
    const auto viewport = t->term->GetViewport();
    const auto curPos = t->term->GetViewportRelativeCursorPosition();

    XSetForeground(dpy, gc, cBg.pixel);
    XFillRectangle(dpy, pixmap, gc, 0, TABBAR_H, winW, winH - TABBAR_H);

    for (auto y = viewport.Top(); y <= viewport.BottomInclusive(); ++y)
    {
        const ROW& row = screen.GetRowByOffset(y);
        const auto rowW = gsl::narrow_cast<int>(row.size());
        const int gy = TABBAR_H + (y - viewport.Top()) * cellH;
        auto it = screen.GetTextDataAt({ viewport.Left(), y }, viewport);
        for (int x = 0; x < cols; ++x)
        {
            if (x >= rowW || !it) break;
            wchar_t ch = (*it).empty() ? L' ' : (*it)[0];
            ++it;
            if (ch == 0 || ch == L' ') continue;
            const auto attr = row.GetAttrByColumn(x);
            const auto [fgRef, bgRef] = t->term->GetAttributeColors(attr);
            if (bgRef != 0)
            {
                XSetForeground(dpy, gc, xftColor(bgRef)->pixel);
                XFillRectangle(dpy, pixmap, gc, x * cellW, gy, cellW, cellH);
            }
            XftFont* face = (attr.IsBold(true) && boldFont != font) ? boldFont : font;
            const wchar_t u16[2] = { ch, 0 };
            XftDrawString16(xdraw, xftColor(fgRef), face, x * cellW, gy + fontAscent,
                            reinterpret_cast<const XftChar16*>(u16), 1);
        }
    }

    // cursor block
    if (cursorVisible && curPos.x >= 0 && curPos.x < cols && curPos.y >= 0 && curPos.y < rows)
    {
        const auto y = viewport.Top() + curPos.y;
        const ROW& row = screen.GetRowByOffset(y);
        wchar_t ch = L' ';
        if (curPos.x < gsl::narrow_cast<int>(row.size()))
        {
            auto it = screen.GetTextDataAt({ viewport.Left(), y }, viewport);
            for (int x = 0; x <= curPos.x && it; ++x, ++it) { const auto sv = *it; ch = sv.empty() ? L' ' : sv[0]; }
        }
        const int px = curPos.x * cellW, py = TABBAR_H + curPos.y * cellH;
        XSetForeground(dpy, gc, cFg.pixel);
        XFillRectangle(dpy, pixmap, gc, px, py, cellW, cellH);
        if (ch != L' ')
        {
            const wchar_t u16[2] = { ch, 0 };
            XftDrawString16(xdraw, &cBg, font, px, py + fontAscent,
                            reinterpret_cast<const XftChar16*>(u16), 1);
        }
    }

    renderTabBar();
}

// ---- input ---------------------------------------------------------------
static bool handleTabKeys(XKeyEvent& ke)
{
    const bool ctrl = (ke.state & ControlMask) != 0;
    const bool shift = (ke.state & ShiftMask) != 0;
    const bool alt = (ke.state & Mod1Mask) != 0;
    KeySym ks = XLookupKeysym(&ke, 0);
    KeySym ksUp = ks;
    if (ks >= XK_a && ks <= XK_z) ksUp = ks - XK_a + XK_A;

    if (ctrl && shift && ksUp == XK_T) { newTab("bash"); return true; }
    if (ctrl && shift && ksUp == XK_W) { closeTab(active); if (tabs.empty()) quit = True; return true; }
    if (ctrl && shift && ks == XK_Left) { active = (active + tabs.size() - 1) % tabs.size(); return true; }
    if (ctrl && shift && ks == XK_Right) { active = (active + 1) % tabs.size(); return true; }
    if (ctrl && ks == XK_Tab) { active = (active + (shift ? tabs.size() - 1 : 1)) % tabs.size(); return true; }
    if (ctrl && alt && ks >= XK_1 && ks <= XK_9)
    {
        const size_t idx = ks - XK_1;
        if (idx < tabs.size()) active = idx;
        return true;
    }
    return false;
}

static void handleMouseButton(XButtonEvent& be)
{
    if (be.y >= TABBAR_H) return;
    // determine which tab was clicked
    int x = 4;
    for (size_t i = 0; i < tabs.size(); ++i)
    {
        std::wstring title = tabs[i]->title;
        if (title.empty()) title = L"wtl";
        while (!title.empty() && textWidthPx(title) > MAX_TAB_TITLE_W - 2 * TAB_PAD - 16) title.pop_back();
        const int tw = textWidthPx(title) + 2 * TAB_PAD + 16;
        if (be.x >= x && be.x < x + tw)
        {
            const int closeX = x + tw - TAB_PAD - 14;
            if (be.button == 2 || (be.button == 1 && be.x >= closeX))
            {
                closeTab(i);
                if (tabs.empty()) quit = True;
            }
            else active = i;
            return;
        }
        x += tw + 2;
    }
    // click past last tab / on "+" → new tab
    if (be.button == 1 && be.x >= x) { newTab("bash"); }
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

    // start at 85% of the screen, like a comfortable default
    winW = DisplayWidth(dpy, scr) * 85 / 100;
    winH = DisplayHeight(dpy, scr) * 85 / 100;
    cols = winW / cellW;
    rows = (winH - TABBAR_H) / cellH;

    win = XCreateSimpleWindow(dpy, RootWindow(dpy, scr),
                              (DisplayWidth(dpy, scr) - winW) / 2, (DisplayHeight(dpy, scr) - winH) / 2,
                              winW, winH, 1,
                              BlackPixel(dpy, scr), BlackPixel(dpy, scr));
    pixmap = XCreatePixmap(dpy, win, winW, winH, DefaultDepth(dpy, scr));
    gc = XCreateGC(dpy, pixmap, 0, nullptr);
    xdraw = XftDrawCreate(dpy, pixmap, vis, cmap);

    XSelectInput(dpy, win, ExposureMask | KeyPressMask | ButtonPressMask | StructureNotifyMask);
    wmDelete = XInternAtom(dpy, "WM_DELETE_WINDOW", False);
    XSetWMProtocols(dpy, win, &wmDelete, 1);
    XStoreName(dpy, win, "wtl — Windows Terminal engine on Linux");
    XMapWindow(dpy, win);

    cBg = mkColor(0x0C0C0C); // Campbell
    cFg = mkColor(0xCCCCCC);
    tabActiveBg = mkColor(0x1F2A35);
    tabActiveFg = mkColor(0xE8EAEE);
    tabInactiveBg = mkColor(0x16191D);
    tabInactiveFg = mkColor(0x8A8F98);
    barBg = mkColor(0x101418);

    signal(SIGUSR1, onUsr1);
    signal(SIGWINCH, SIG_IGN);

    newTab(cmd);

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
                const int newRows = (winH - TABBAR_H) / cellH;
                XFreePixmap(dpy, pixmap);
                pixmap = XCreatePixmap(dpy, win, winW, winH, DefaultDepth(dpy, scr));
                XftDrawChange(xdraw, pixmap);
                if (newCols >= 10 && newRows >= 3 && (newCols != cols || newRows != rows))
                {
                    cols = newCols;
                    rows = newRows;
                    for (auto& tp : tabs)
                    {
                        std::ignore = tp->term->UserResize({ cols, rows });
                        if (tp->master >= 0)
                        {
                            struct winsize wsz = {};
                            wsz.ws_col = cols; wsz.ws_row = rows;
                            wsz.ws_xpixel = winW; wsz.ws_ypixel = winH - TABBAR_H;
                            std::ignore = ioctl(tp->master, TIOCSWINSZ, &wsz);
                        }
                    }
                }
                break;
            }
            case ButtonPress:
                if (getenv("WTL_DEBUG")) fprintf(stderr, "[evt] button %d at %d,%d\n", ev.xbutton.button, ev.xbutton.x, ev.xbutton.y);
                handleMouseButton(ev.xbutton);
                break;
            case KeyPress:
            {
                if (getenv("WTL_DEBUG")) { KeySym dk = XLookupKeysym(&ev.xkey, 0); fprintf(stderr, "[evt] key %lx state %x\n", dk, ev.xkey.state); }
                if (handleTabKeys(ev.xkey)) break;
                XKeyEvent keCopy = ev.xkey;
                // strip modifiers that are tab-shortcut-only so text still works
                KeySym ks = NoSymbol;
                char buf[32];
                const int len = XLookupString(&keCopy, buf, sizeof(buf) - 1, &ks, nullptr);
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
                if (!out.empty()) sendToPty(*cur(), out);
                break;
            }
            default: break;
            }
        }

        pumpAll();

        if (!quit)
        {
            render();
            XCopyArea(dpy, pixmap, win, gc, 0, 0, winW, winH, 0, 0);
            XFlush(dpy);
        }

        static auto lastBlink = std::chrono::steady_clock::now();
        const auto now = std::chrono::steady_clock::now();
        if (now - lastBlink > std::chrono::milliseconds(500))
        {
            cursorVisible = cursorVisible ? False : True;
            lastBlink = now;
        }

        std::ignore = usleep(8 * 1000);
    }

    for (auto& t : tabs)
    {
        if (t->pid > 0) kill(t->pid, SIGTERM);
        if (t->master >= 0) close(t->master);
    }
    XftDrawDestroy(xdraw);
    XFreeGC(dpy, gc);
    XFreePixmap(dpy, pixmap);
    XCloseDisplay(dpy);
    return 0;
}
