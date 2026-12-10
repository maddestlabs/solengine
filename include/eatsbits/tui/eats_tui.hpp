#ifndef EATSBITS_TUI_EATS_TUI_HPP
#define EATSBITS_TUI_EATS_TUI_HPP

/**
 * EatsBits Minimal Cross-Platform TUI Core (Single-Header, Zero External Dependencies)
 *
 * Supports Windows (Win32 Console VT + ReadConsoleInputW), Linux, and macOS
 * (POSIX termios + SIGWINCH + buffered SGR 1006 / Any-Event 1003 mouse & CSI/SS3 parser).
 *
 * Usage:
 *   In ONE .cpp file:
 *     #define EATS_TUI_IMPLEMENTATION
 *     #include "eatsbits/tui/eats_tui.hpp"
 *   In all other files:
 *     #include "eatsbits/tui/eats_tui.hpp"
 */

#include "eatsbits/tui/types.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace eatsbits::tui {

// =============================================================================
// 1. Responsive Layout Helpers (Rect operations)
// =============================================================================

[[nodiscard]] inline Rect rectInset(Rect r, int padX, int padY) noexcept {
    r.x += padX;
    r.y += padY;
    r.width = std::max(0, r.width - padX * 2);
    r.height = std::max(0, r.height - padY * 2);
    return r;
}

[[nodiscard]] inline Rect rectCenterIn(Rect outer, int w, int h) noexcept {
    int cw = std::min(w, outer.width);
    int ch = std::min(h, outer.height);
    return Rect{
        outer.x + std::max(0, (outer.width - cw) / 2),
        outer.y + std::max(0, (outer.height - ch) / 2),
        cw,
        ch
    };
}

[[nodiscard]] inline Rect rectIntersect(Rect a, Rect b) noexcept {
    int x0 = std::max(a.x, b.x);
    int y0 = std::max(a.y, b.y);
    int x1 = std::min(a.x + a.width, b.x + b.width);
    int y1 = std::min(a.y + a.height, b.y + b.height);
    if (x1 <= x0 || y1 <= y0) return Rect{0, 0, 0, 0};
    return Rect{x0, y0, x1 - x0, y1 - y0};
}

[[nodiscard]] inline std::pair<Rect, Rect> rectSplitTop(Rect r, int topH) noexcept {
    int h = std::clamp(topH, 0, r.height);
    return {
        Rect{r.x, r.y, r.width, h},
        Rect{r.x, r.y + h, r.width, r.height - h}
    };
}

[[nodiscard]] inline std::pair<Rect, Rect> rectSplitBottom(Rect r, int botH) noexcept {
    int h = std::clamp(botH, 0, r.height);
    return {
        Rect{r.x, r.y, r.width, r.height - h},
        Rect{r.x, r.y + r.height - h, r.width, h}
    };
}

[[nodiscard]] inline std::pair<Rect, Rect> rectSplitRight(Rect r, int rightW) noexcept {
    int w = std::clamp(rightW, 0, r.width);
    return {
        Rect{r.x, r.y, r.width - w, r.height},
        Rect{r.x + r.width - w, r.y, w, r.height}
    };
}

// =============================================================================
// 2. Z-Ordered Hit Testing
// =============================================================================

template <typename Payload>
class HitMap {
public:
    struct Region {
        Rect rect{};
        Payload payload{};
        int zOrder{0};
    };

    void clear() noexcept { regions_.clear(); }
    void reserve(size_t n) { regions_.reserve(n); }

    void add(Rect rect, Payload payload, int zOrder = 0) {
        regions_.push_back(Region{rect, std::move(payload), zOrder});
    }

    [[nodiscard]] const Region* hitTest(int x, int y) const noexcept {
        const Region* best = nullptr;
        for (const auto& reg : regions_) {
            if (reg.rect.contains(x, y)) {
                if (!best || reg.zOrder >= best->zOrder) {
                    best = &reg;
                }
            }
        }
        return best;
    }

    template <typename Pred>
    [[nodiscard]] const Region* hitTestIf(int x, int y, Pred&& pred) const {
        const Region* best = nullptr;
        for (const auto& reg : regions_) {
            if (!pred(reg.payload)) continue;
            if (reg.rect.contains(x, y)) {
                if (!best || reg.zOrder >= best->zOrder) {
                    best = &reg;
                }
            }
        }
        return best;
    }

    [[nodiscard]] const std::vector<Region>& regions() const noexcept { return regions_; }

private:
    std::vector<Region> regions_;
};

// =============================================================================
// 3. Cross-Platform Input Model
// =============================================================================

enum class MouseButton : uint8_t {
    None = 0,
    Left,
    Right,
    Middle
};

enum class KeyCode : uint16_t {
    None = 0,
    Char,
    Enter,
    Escape,
    Backspace,
    Delete,
    Tab,
    Up,
    Down,
    Left,
    Right,
    Home,
    End,
    PageUp,
    PageDown,
    F1, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12,
    MouseDown,
    MouseUp,
    MouseMove,
    MouseWheelUp,
    MouseWheelDown,
    Resize
};

struct InputEvent {
    KeyCode key{KeyCode::None};
    char32_t ch{0};
    MouseButton mouseButton{MouseButton::None};
    int mouseX{0};
    int mouseY{0};
    bool doubleClick{false};
    bool ctrl{false};
    bool shift{false};
    bool alt{false};
};

// =============================================================================
// 4. Double-Buffered Terminal Canvas & Event Engine
// =============================================================================

class Terminal {
public:
    Terminal();
    ~Terminal();

    Terminal(const Terminal&) = delete;
    Terminal& operator=(const Terminal&) = delete;

    /// Enter alternate screen, raw input, UTF-8 output, and full mouse tracking.
    bool init();

    /// Restore original terminal state, cursor, and screen buffer. Safe to call multiple times.
    void shutdown();

    /// Set terminal window title (OSC 0).
    void setTitle(std::string_view utf8Title);

    [[nodiscard]] int width() const noexcept { return width_; }
    [[nodiscard]] int height() const noexcept { return height_; }
    [[nodiscard]] Rect bounds() const noexcept { return Rect{0, 0, width_, height_}; }
    [[nodiscard]] bool isInitialized() const noexcept { return initialized_; }

    /// Query OS terminal size and resize back/front buffers if changed. Returns true on resize.
    bool refreshSize();

    // Clipping stack
    void pushClip(Rect r);
    void popClip();
    [[nodiscard]] Rect currentClip() const noexcept;

    // Drawing primitives (all respect clipping stack)
    void clear(Color bg = Color::DefaultBg(), Color fg = Color::DefaultFg());
    void putCell(int x, int y, char32_t cp, Color fg, Color bg, uint8_t attrs = 0);
    void drawText(int x, int y, std::string_view utf8, Color fg, Color bg, uint8_t attrs = 0, int maxCols = -1);
    void fillRect(int x, int y, int w, int h, char32_t cp, Color fg, Color bg, uint8_t attrs = 0);
    void fillRect(Rect r, char32_t cp, Color fg, Color bg, uint8_t attrs = 0) {
        fillRect(r.x, r.y, r.width, r.height, cp, fg, bg, attrs);
    }
    void drawBox(int x, int y, int w, int h, Color fg, Color bg, bool rounded = true, bool doubleLine = false);
    void drawBox(Rect r, Color fg, Color bg, bool rounded = true, bool doubleLine = false) {
        drawBox(r.x, r.y, r.width, r.height, fg, bg, rounded, doubleLine);
    }

    /// Flush dirty cells wrapped in Synchronized Output (\x1b[?2026h ... \x1b[?2026l).
    void present(bool forceFull = false);

    /// Poll for keyboard, mouse, or resize event up to timeoutMs. Returns false on timeout.
    bool pollEvent(InputEvent& outEvent, int timeoutMs = 16);

    /// Encode/decode UTF-8 helpers exposed for apps.
    static void appendUtf8(std::string& out, char32_t cp);
    static char32_t decodeNextUtf8(std::string_view s, size_t& idx);

private:
    int width_{80};
    int height_{24};
    bool initialized_{false};
    bool fullRedrawPending_{true};
    std::vector<Cell> back_;
    std::vector<Cell> front_;
    std::vector<Rect> clipStack_;
    std::string outBuf_;

#ifdef _WIN32
    void* hOut_{nullptr};
    void* hIn_{nullptr};
    uint32_t origOutMode_{0};
    uint32_t origInMode_{0};
    uint32_t origOutCp_{0};
    uint32_t origInCp_{0};
    uint32_t prevMouseButtons_{0};
    uint16_t pendingHighSurrogate_{0};
#else
    std::vector<uint8_t> inBuf_;
    bool parseNextPosixEvent(InputEvent& outEvent);
#endif
};

} // namespace eatsbits::tui

#endif // EATSBITS_TUI_EATS_TUI_HPP

// =============================================================================
// IMPLEMENTATION
// =============================================================================
#ifdef EATS_TUI_IMPLEMENTATION
#ifndef EATSBITS_TUI_EATS_TUI_IMPL_GUARD
#define EATSBITS_TUI_EATS_TUI_IMPL_GUARD

#include <cstdio>
#include <cstring>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <csignal>
#include <sys/ioctl.h>
#include <sys/select.h>
#include <termios.h>
#include <unistd.h>
#endif

namespace eatsbits::tui {

namespace detail {

inline Terminal* g_activeTerminal = nullptr;

inline void writeRawStdout(const char* data, size_t len) {
    if (!data || len == 0) return;
#ifdef _WIN32
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD written = 0;
    WriteConsoleA(hOut, data, static_cast<DWORD>(len), &written, nullptr);
#else
    size_t offset = 0;
    while (offset < len) {
        ssize_t n = ::write(STDOUT_FILENO, data + offset, len - offset);
        if (n <= 0) break;
        offset += static_cast<size_t>(n);
    }
#endif
}

#ifdef _WIN32
inline BOOL WINAPI consoleCtrlHandler(DWORD ctrlType) {
    if (ctrlType == CTRL_C_EVENT || ctrlType == CTRL_BREAK_EVENT ||
        ctrlType == CTRL_CLOSE_EVENT || ctrlType == CTRL_SHUTDOWN_EVENT) {
        if (g_activeTerminal) {
            g_activeTerminal->shutdown();
        }
    }
    return FALSE;
}
#else
inline termios g_origTermios{};
inline bool g_termiosSaved = false;
inline volatile sig_atomic_t g_resizedFlag = 0;

inline void handleSigWinch(int) {
    g_resizedFlag = 1;
}

inline void handleFatalSignal(int sig) {
    if (g_activeTerminal) {
        g_activeTerminal->shutdown();
    }
    std::signal(sig, SIG_DFL);
    std::raise(sig);
}
#endif

} // namespace detail

void Terminal::appendUtf8(std::string& out, char32_t cp) {
    if (cp < 0x80) {
        out.push_back(static_cast<char>(cp));
    } else if (cp < 0x800) {
        out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp < 0x10000) {
        out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp <= 0x10FFFF) {
        out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else {
        out.push_back('?');
    }
}

char32_t Terminal::decodeNextUtf8(std::string_view s, size_t& idx) {
    if (idx >= s.size()) return 0;
    uint8_t c0 = static_cast<uint8_t>(s[idx++]);
    if (c0 < 0x80) return c0;
    if ((c0 & 0xE0) == 0xC0 && idx < s.size()) {
        uint8_t c1 = static_cast<uint8_t>(s[idx++]);
        return ((c0 & 0x1Fu) << 6) | (c1 & 0x3Fu);
    }
    if ((c0 & 0xF0) == 0xE0 && idx + 1 < s.size()) {
        uint8_t c1 = static_cast<uint8_t>(s[idx++]);
        uint8_t c2 = static_cast<uint8_t>(s[idx++]);
        return ((c0 & 0x0Fu) << 12) | ((c1 & 0x3Fu) << 6) | (c2 & 0x3Fu);
    }
    if ((c0 & 0xF8) == 0xF0 && idx + 2 < s.size()) {
        uint8_t c1 = static_cast<uint8_t>(s[idx++]);
        uint8_t c2 = static_cast<uint8_t>(s[idx++]);
        uint8_t c3 = static_cast<uint8_t>(s[idx++]);
        return ((c0 & 0x07u) << 18) | ((c1 & 0x3Fu) << 12) | ((c2 & 0x3Fu) << 6) | (c3 & 0x3Fu);
    }
    return '?';
}

Terminal::Terminal() = default;

Terminal::~Terminal() {
    shutdown();
}

bool Terminal::init() {
    if (initialized_) return true;

#ifdef _WIN32
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    HANDLE hIn = GetStdHandle(STD_INPUT_HANDLE);
    if (hOut == INVALID_HANDLE_VALUE || hIn == INVALID_HANDLE_VALUE) {
        return false;
    }
    hOut_ = hOut;
    hIn_ = hIn;

    DWORD outMode = 0;
    DWORD inMode = 0;
    if (!GetConsoleMode(hOut, &outMode) || !GetConsoleMode(hIn, &inMode)) {
        return false;
    }
    origOutMode_ = outMode;
    origInMode_ = inMode;
    origOutCp_ = GetConsoleOutputCP();
    origInCp_ = GetConsoleCP();
    prevMouseButtons_ = 0;
    pendingHighSurrogate_ = 0;

    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    DWORD newOutMode = outMode | ENABLE_VIRTUAL_TERMINAL_PROCESSING | DISABLE_NEWLINE_AUTO_RETURN;
    SetConsoleMode(hOut, newOutMode);

    DWORD newInMode = (inMode & ~(ENABLE_ECHO_INPUT | ENABLE_LINE_INPUT | ENABLE_PROCESSED_INPUT | ENABLE_QUICK_EDIT_MODE))
                      | ENABLE_EXTENDED_FLAGS | ENABLE_WINDOW_INPUT | ENABLE_MOUSE_INPUT;
    SetConsoleMode(hIn, newInMode);

    detail::g_activeTerminal = this;
    SetConsoleCtrlHandler(detail::consoleCtrlHandler, TRUE);
#else
    if (!isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO)) {
        return false;
    }
    if (tcgetattr(STDIN_FILENO, &detail::g_origTermios) != 0) {
        return false;
    }
    detail::g_termiosSaved = true;
    termios raw = detail::g_origTermios;
    raw.c_iflag &= ~(BRKINT | ICRNL | INPCK | ISTRIP | IXON);
    raw.c_oflag &= ~(OPOST);
    raw.c_cflag |= (CS8);
    raw.c_lflag &= ~(ECHO | ICANON | IEXTEN | ISIG);
    raw.c_cc[VMIN] = 0;
    raw.c_cc[VTIME] = 0;
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw);

    detail::g_activeTerminal = this;
    std::signal(SIGWINCH, detail::handleSigWinch);
    std::signal(SIGINT, detail::handleFatalSignal);
    std::signal(SIGTERM, detail::handleFatalSignal);
    inBuf_.clear();
#endif

    initialized_ = true;
    refreshSize();

    const char* enterSeq =
#ifdef _WIN32
        "\x1b[?1049h\x1b[?25l\x1b[2J\x1b[H";
#else
        "\x1b[?1049h\x1b[?25l\x1b[?1000h\x1b[?1003h\x1b[?1006h\x1b[2J\x1b[H";
#endif
    detail::writeRawStdout(enterSeq, std::strlen(enterSeq));
    fullRedrawPending_ = true;
    return true;
}

void Terminal::shutdown() {
    if (!initialized_) return;
    initialized_ = false;
    if (detail::g_activeTerminal == this) {
        detail::g_activeTerminal = nullptr;
    }

    const char* exitSeq =
#ifdef _WIN32
        "\x1b[0m\x1b[?25h\x1b[?1049l";
#else
        "\x1b[0m\x1b[?1006l\x1b[?1003l\x1b[?1000l\x1b[?25h\x1b[?1049l";
#endif
    detail::writeRawStdout(exitSeq, std::strlen(exitSeq));

#ifdef _WIN32
    SetConsoleCtrlHandler(detail::consoleCtrlHandler, FALSE);
    if (hOut_) SetConsoleMode(static_cast<HANDLE>(hOut_), origOutMode_);
    if (hIn_) SetConsoleMode(static_cast<HANDLE>(hIn_), origInMode_);
    if (origOutCp_) SetConsoleOutputCP(origOutCp_);
    if (origInCp_) SetConsoleCP(origInCp_);
#else
    if (detail::g_termiosSaved) {
        tcsetattr(STDIN_FILENO, TCSAFLUSH, &detail::g_origTermios);
        detail::g_termiosSaved = false;
    }
#endif
}

void Terminal::setTitle(std::string_view utf8Title) {
    if (!initialized_) return;
    std::string seq = "\x1b]0;";
    seq.append(utf8Title.data(), utf8Title.size());
    seq.push_back('\x07');
    detail::writeRawStdout(seq.data(), seq.size());
}

bool Terminal::refreshSize() {
    int newW = width_;
    int newH = height_;

#ifdef _WIN32
    CONSOLE_SCREEN_BUFFER_INFO csbi{};
    if (hOut_ && GetConsoleScreenBufferInfo(static_cast<HANDLE>(hOut_), &csbi)) {
        newW = static_cast<int>(csbi.srWindow.Right - csbi.srWindow.Left + 1);
        newH = static_cast<int>(csbi.srWindow.Bottom - csbi.srWindow.Top + 1);
    }
#else
    winsize ws{};
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0 && ws.ws_row > 0) {
        newW = static_cast<int>(ws.ws_col);
        newH = static_cast<int>(ws.ws_row);
    }
#endif

    newW = std::clamp(newW, 40, 320);
    newH = std::clamp(newH, 16, 120);

    const bool changed = (newW != width_ || newH != height_ || back_.empty());
    if (changed) {
        width_ = newW;
        height_ = newH;
        const size_t total = static_cast<size_t>(width_) * static_cast<size_t>(height_);
        back_.assign(total, Cell{});
        front_.assign(total, Cell{U'\0', Color::Black(), Color::Black(), 0xFF});
        clipStack_.clear();
        fullRedrawPending_ = true;
    }
    return changed;
}

void Terminal::pushClip(Rect r) {
    Rect cur = currentClip();
    clipStack_.push_back(rectIntersect(cur, r));
}

void Terminal::popClip() {
    if (!clipStack_.empty()) {
        clipStack_.pop_back();
    }
}

Rect Terminal::currentClip() const noexcept {
    if (!clipStack_.empty()) return clipStack_.back();
    return Rect{0, 0, width_, height_};
}

void Terminal::clear(Color bg, Color fg) {
    clipStack_.clear();
    Cell c{};
    c.codepoint = U' ';
    c.fg = fg;
    c.bg = bg;
    c.attrs = 0;
    std::fill(back_.begin(), back_.end(), c);
}

void Terminal::putCell(int x, int y, char32_t cp, Color fg, Color bg, uint8_t attrs) {
    const Rect clip = currentClip();
    if (!clip.contains(x, y)) return;
    if (x < 0 || y < 0 || x >= width_ || y >= height_) return;
    Cell& cell = back_[static_cast<size_t>(y) * static_cast<size_t>(width_) + static_cast<size_t>(x)];
    cell.codepoint = cp;
    cell.fg = fg;
    cell.bg = bg;
    cell.attrs = attrs;
}

void Terminal::drawText(int x, int y, std::string_view utf8, Color fg, Color bg, uint8_t attrs, int maxCols) {
    const Rect clip = currentClip();
    if (y < clip.y || y >= clip.y + clip.height) return;
    size_t idx = 0;
    int col = 0;
    while (idx < utf8.size()) {
        if (maxCols >= 0 && col >= maxCols) break;
        char32_t cp = decodeNextUtf8(utf8, idx);
        if (cp == 0) break;
        putCell(x + col, y, cp, fg, bg, attrs);
        ++col;
    }
}

void Terminal::fillRect(int x, int y, int w, int h, char32_t cp, Color fg, Color bg, uint8_t attrs) {
    Rect target = rectIntersect(currentClip(), Rect{x, y, w, h});
    for (int ry = target.y; ry < target.y + target.height; ++ry) {
        for (int rx = target.x; rx < target.x + target.width; ++rx) {
            putCell(rx, ry, cp, fg, bg, attrs);
        }
    }
}

void Terminal::drawBox(int x, int y, int w, int h, Color fg, Color bg, bool rounded, bool doubleLine) {
    if (w < 2 || h < 2) return;
    const char32_t tl = doubleLine ? static_cast<char32_t>(0x2554) : (rounded ? static_cast<char32_t>(0x256D) : static_cast<char32_t>(0x250C));
    const char32_t tr = doubleLine ? static_cast<char32_t>(0x2557) : (rounded ? static_cast<char32_t>(0x256E) : static_cast<char32_t>(0x2510));
    const char32_t bl = doubleLine ? static_cast<char32_t>(0x255A) : (rounded ? static_cast<char32_t>(0x2570) : static_cast<char32_t>(0x2514));
    const char32_t br = doubleLine ? static_cast<char32_t>(0x255D) : (rounded ? static_cast<char32_t>(0x256F) : static_cast<char32_t>(0x2518));
    const char32_t hz = doubleLine ? static_cast<char32_t>(0x2550) : static_cast<char32_t>(0x2500);
    const char32_t vt = doubleLine ? static_cast<char32_t>(0x2551) : static_cast<char32_t>(0x2502);

    putCell(x, y, tl, fg, bg);
    putCell(x + w - 1, y, tr, fg, bg);
    putCell(x, y + h - 1, bl, fg, bg);
    putCell(x + w - 1, y + h - 1, br, fg, bg);

    for (int rx = 1; rx < w - 1; ++rx) {
        putCell(x + rx, y, hz, fg, bg);
        putCell(x + rx, y + h - 1, hz, fg, bg);
    }
    for (int ry = 1; ry < h - 1; ++ry) {
        putCell(x, y + ry, vt, fg, bg);
        putCell(x + w - 1, y + ry, vt, fg, bg);
    }
}

void Terminal::present(bool forceFull) {
    if (!initialized_) return;
    const bool full = forceFull || fullRedrawPending_;
    fullRedrawPending_ = false;

    outBuf_.clear();
    outBuf_.reserve(static_cast<size_t>(width_) * static_cast<size_t>(height_) * 4);

    // Synchronized Output (DEC private mode 2026) prevents mid-frame tearing
    outBuf_ += "\x1b[?2026h";
    if (full) {
        outBuf_ += "\x1b[H";
    }

    bool haveStyle = false;
    bool anyDirty = full;
    Color curFg{};
    Color curBg{};
    uint8_t curAttrs = 0;
    int curX = -1;
    int curY = -1;
    char tmp[64];

    for (int y = 0; y < height_; ++y) {
        for (int x = 0; x < width_; ++x) {
            const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(width_) + static_cast<size_t>(x);
            const Cell& cell = back_[idx];
            if (!full && cell == front_[idx]) {
                continue;
            }
            front_[idx] = cell;
            anyDirty = true;

            if (y != curY || x != curX) {
                int n = std::snprintf(tmp, sizeof(tmp), "\x1b[%d;%dH", y + 1, x + 1);
                outBuf_.append(tmp, static_cast<size_t>(n));
                curX = x;
                curY = y;
            }

            if (!haveStyle || cell.attrs != curAttrs) {
                outBuf_ += "\x1b[0m";
                if (cell.attrs & static_cast<uint8_t>(TextAttr::Bold)) outBuf_ += "\x1b[1m";
                if (cell.attrs & static_cast<uint8_t>(TextAttr::Dim)) outBuf_ += "\x1b[2m";
                if (cell.attrs & static_cast<uint8_t>(TextAttr::Underline)) outBuf_ += "\x1b[4m";
                if (cell.attrs & static_cast<uint8_t>(TextAttr::Reverse)) outBuf_ += "\x1b[7m";
                curAttrs = cell.attrs;
                haveStyle = false;
            }

            if (!haveStyle || cell.fg != curFg) {
                int n = std::snprintf(tmp, sizeof(tmp), "\x1b[38;2;%u;%u;%um", cell.fg.r, cell.fg.g, cell.fg.b);
                outBuf_.append(tmp, static_cast<size_t>(n));
                curFg = cell.fg;
            }

            if (!haveStyle || cell.bg != curBg) {
                int n = std::snprintf(tmp, sizeof(tmp), "\x1b[48;2;%u;%u;%um", cell.bg.r, cell.bg.g, cell.bg.b);
                outBuf_.append(tmp, static_cast<size_t>(n));
                curBg = cell.bg;
            }
            haveStyle = true;

            appendUtf8(outBuf_, cell.codepoint ? cell.codepoint : U' ');
            ++curX;
        }
    }

    if (anyDirty) {
        outBuf_ += "\x1b[?2026l";
        detail::writeRawStdout(outBuf_.data(), outBuf_.size());
    }
}

#ifndef _WIN32
bool Terminal::parseNextPosixEvent(InputEvent& outEvent) {
    if (inBuf_.empty()) return false;

    const uint8_t b0 = inBuf_[0];

    // Escape sequence
    if (b0 == 0x1B) {
        if (inBuf_.size() == 1) {
            inBuf_.erase(inBuf_.begin());
            outEvent.key = KeyCode::Escape;
            return true;
        }
        const uint8_t b1 = inBuf_[1];

        // CSI: \x1b[...
        if (b1 == '[') {
            // SGR Mouse: \x1b[<b;x;yM or \x1b[<b;x;ym
            if (inBuf_.size() >= 3 && inBuf_[2] == '<') {
                size_t endPos = 3;
                while (endPos < inBuf_.size() && inBuf_[endPos] != 'M' && inBuf_[endPos] != 'm') {
                    ++endPos;
                }
                if (endPos >= inBuf_.size()) {
                    // Incomplete packet — wait for more bytes unless buffer is corrupt
                    if (inBuf_.size() > 32) inBuf_.erase(inBuf_.begin());
                    return false;
                }
                std::string seq(reinterpret_cast<const char*>(inBuf_.data() + 3), endPos - 3);
                char kind = static_cast<char>(inBuf_[endPos]);
                inBuf_.erase(inBuf_.begin(), inBuf_.begin() + static_cast<std::ptrdiff_t>(endPos + 1));

                int b = 0, mx = 0, my = 0;
                if (std::sscanf(seq.c_str(), "%d;%d;%d", &b, &mx, &my) == 3) {
                    outEvent.mouseX = mx - 1;
                    outEvent.mouseY = my - 1;
                    outEvent.shift = (b & 4) != 0;
                    outEvent.alt = (b & 8) != 0;
                    outEvent.ctrl = (b & 16) != 0;

                    if (b & 64) {
                        outEvent.key = ((b & 1) == 0) ? KeyCode::MouseWheelUp : KeyCode::MouseWheelDown;
                        return true;
                    }
                    int btnCode = b & 3;
                    if (btnCode == 0) outEvent.mouseButton = MouseButton::Left;
                    else if (btnCode == 1) outEvent.mouseButton = MouseButton::Middle;
                    else if (btnCode == 2) outEvent.mouseButton = MouseButton::Right;
                    else outEvent.mouseButton = MouseButton::None;

                    if (b & 32) {
                        outEvent.key = KeyCode::MouseMove;
                        return true;
                    }
                    outEvent.key = (kind == 'm') ? KeyCode::MouseUp : KeyCode::MouseDown;
                    return true;
                }
                return false;
            }

            // Generic CSI: find final byte in 0x40..0x7E
            size_t endPos = 2;
            while (endPos < inBuf_.size() && (inBuf_[endPos] < 0x40 || inBuf_[endPos] > 0x7E)) {
                ++endPos;
            }
            if (endPos >= inBuf_.size()) {
                if (inBuf_.size() > 24) inBuf_.erase(inBuf_.begin());
                return false;
            }
            std::string params(reinterpret_cast<const char*>(inBuf_.data() + 2), endPos - 2);
            char finalCh = static_cast<char>(inBuf_[endPos]);
            inBuf_.erase(inBuf_.begin(), inBuf_.begin() + static_cast<std::ptrdiff_t>(endPos + 1));

            // Modifier parsing (e.g. "1;5" -> Ctrl)
            int p1 = 0, p2 = 0;
            if (!params.empty()) {
                std::sscanf(params.c_str(), "%d;%d", &p1, &p2);
                if (p2 > 1) {
                    int mod = p2 - 1;
                    outEvent.shift = (mod & 1) != 0;
                    outEvent.alt   = (mod & 2) != 0;
                    outEvent.ctrl  = (mod & 4) != 0;
                }
            }

            switch (finalCh) {
                case 'A': outEvent.key = KeyCode::Up; return true;
                case 'B': outEvent.key = KeyCode::Down; return true;
                case 'C': outEvent.key = KeyCode::Right; return true;
                case 'D': outEvent.key = KeyCode::Left; return true;
                case 'H': outEvent.key = KeyCode::Home; return true;
                case 'F': outEvent.key = KeyCode::End; return true;
                case 'Z': outEvent.key = KeyCode::Tab; outEvent.shift = true; return true;
                case '~':
                    switch (p1) {
                        case 1: case 7: outEvent.key = KeyCode::Home; return true;
                        case 3: outEvent.key = KeyCode::Delete; return true;
                        case 4: case 8: outEvent.key = KeyCode::End; return true;
                        case 5: outEvent.key = KeyCode::PageUp; return true;
                        case 6: outEvent.key = KeyCode::PageDown; return true;
                        case 15: outEvent.key = KeyCode::F5; return true;
                        case 17: outEvent.key = KeyCode::F6; return true;
                        case 18: outEvent.key = KeyCode::F7; return true;
                        case 19: outEvent.key = KeyCode::F8; return true;
                        case 20: outEvent.key = KeyCode::F9; return true;
                        case 21: outEvent.key = KeyCode::F10; return true;
                        case 23: outEvent.key = KeyCode::F11; return true;
                        case 24: outEvent.key = KeyCode::F12; return true;
                        default: break;
                    }
                    break;
                default: break;
            }
            return false;
        }

        // SS3: \x1bO... (F1-F4, Home/End on some terminals)
        if (b1 == 'O' && inBuf_.size() >= 3) {
            char c2 = static_cast<char>(inBuf_[2]);
            inBuf_.erase(inBuf_.begin(), inBuf_.begin() + 3);
            switch (c2) {
                case 'P': outEvent.key = KeyCode::F1; return true;
                case 'Q': outEvent.key = KeyCode::F2; return true;
                case 'R': outEvent.key = KeyCode::F3; return true;
                case 'S': outEvent.key = KeyCode::F4; return true;
                case 'H': outEvent.key = KeyCode::Home; return true;
                case 'F': outEvent.key = KeyCode::End; return true;
                default: return false;
            }
        }

        // Alt+Char
        inBuf_.erase(inBuf_.begin(), inBuf_.begin() + 2);
        outEvent.key = KeyCode::Char;
        outEvent.alt = true;
        outEvent.ch = static_cast<char32_t>(b1);
        return true;
    }

    // Control characters
    if (b0 == '\r' || b0 == '\n') {
        inBuf_.erase(inBuf_.begin());
        outEvent.key = KeyCode::Enter;
        return true;
    }
    if (b0 == 0x7F || b0 == 0x08) {
        inBuf_.erase(inBuf_.begin());
        outEvent.key = KeyCode::Backspace;
        return true;
    }
    if (b0 == '\t') {
        inBuf_.erase(inBuf_.begin());
        outEvent.key = KeyCode::Tab;
        return true;
    }
    if (b0 >= 1 && b0 <= 26) {
        inBuf_.erase(inBuf_.begin());
        outEvent.ctrl = true;
        outEvent.key = KeyCode::Char;
        outEvent.ch = static_cast<char32_t>('a' + (b0 - 1));
        return true;
    }

    // Multi-byte UTF-8 character
    size_t needed = 1;
    if ((b0 & 0xE0) == 0xC0) needed = 2;
    else if ((b0 & 0xF0) == 0xE0) needed = 3;
    else if ((b0 & 0xF8) == 0xF0) needed = 4;
    if (inBuf_.size() < needed) return false;

    std::string_view sv(reinterpret_cast<const char*>(inBuf_.data()), needed);
    size_t idx = 0;
    outEvent.ch = decodeNextUtf8(sv, idx);
    outEvent.key = KeyCode::Char;
    inBuf_.erase(inBuf_.begin(), inBuf_.begin() + static_cast<std::ptrdiff_t>(needed));
    return true;
}
#endif

bool Terminal::pollEvent(InputEvent& outEvent, int timeoutMs) {
    outEvent = InputEvent{};
    if (!initialized_) return false;

#ifdef _WIN32
    HANDLE hIn = static_cast<HANDLE>(hIn_);
    DWORD waitRes = WaitForSingleObject(hIn, static_cast<DWORD>(std::max(0, timeoutMs)));
    if (waitRes != WAIT_OBJECT_0) {
        if (refreshSize()) {
            outEvent.key = KeyCode::Resize;
            return true;
        }
        return false;
    }

    INPUT_RECORD rec{};
    DWORD readCount = 0;
    while (PeekConsoleInputW(hIn, &rec, 1, &readCount) && readCount > 0) {
        if (!ReadConsoleInputW(hIn, &rec, 1, &readCount) || readCount == 0) {
            return false;
        }

        if (rec.EventType == WINDOW_BUFFER_SIZE_EVENT) {
            refreshSize();
            outEvent.key = KeyCode::Resize;
            return true;
        }

        if (rec.EventType == MOUSE_EVENT) {
            const auto& me = rec.Event.MouseEvent;
            outEvent.mouseX = me.dwMousePosition.X;
            outEvent.mouseY = me.dwMousePosition.Y;
            outEvent.ctrl = (me.dwControlKeyState & (LEFT_CTRL_PRESSED | RIGHT_CTRL_PRESSED)) != 0;
            outEvent.shift = (me.dwControlKeyState & SHIFT_PRESSED) != 0;
            outEvent.alt = (me.dwControlKeyState & (LEFT_ALT_PRESSED | RIGHT_ALT_PRESSED)) != 0;

            if (me.dwEventFlags & MOUSE_WHEELED) {
                int16_t delta = static_cast<int16_t>(HIWORD(me.dwButtonState));
                outEvent.key = (delta > 0) ? KeyCode::MouseWheelUp : KeyCode::MouseWheelDown;
                return true;
            }

            const uint32_t curr = me.dwButtonState;
            const uint32_t prev = prevMouseButtons_;
            prevMouseButtons_ = curr;

            if (me.dwEventFlags & MOUSE_MOVED) {
                outEvent.key = KeyCode::MouseMove;
                if (curr & FROM_LEFT_1ST_BUTTON_PRESSED) outEvent.mouseButton = MouseButton::Left;
                else if (curr & RIGHTMOST_BUTTON_PRESSED) outEvent.mouseButton = MouseButton::Right;
                else if (curr & FROM_LEFT_2ND_BUTTON_PRESSED) outEvent.mouseButton = MouseButton::Middle;
                else outEvent.mouseButton = MouseButton::None;
                return true;
            }

            const bool isDbl = (me.dwEventFlags & DOUBLE_CLICK) != 0;
            const uint32_t pressed = curr & ~prev;
            const uint32_t released = prev & ~curr;

            if (pressed || isDbl) {
                outEvent.key = KeyCode::MouseDown;
                outEvent.doubleClick = isDbl;
                uint32_t mask = pressed | (isDbl ? curr : 0u);
                if (mask & FROM_LEFT_1ST_BUTTON_PRESSED) outEvent.mouseButton = MouseButton::Left;
                else if (mask & RIGHTMOST_BUTTON_PRESSED) outEvent.mouseButton = MouseButton::Right;
                else if (mask & FROM_LEFT_2ND_BUTTON_PRESSED) outEvent.mouseButton = MouseButton::Middle;
                return true;
            }

            if (released) {
                outEvent.key = KeyCode::MouseUp;
                if (released & FROM_LEFT_1ST_BUTTON_PRESSED) outEvent.mouseButton = MouseButton::Left;
                else if (released & RIGHTMOST_BUTTON_PRESSED) outEvent.mouseButton = MouseButton::Right;
                else if (released & FROM_LEFT_2ND_BUTTON_PRESSED) outEvent.mouseButton = MouseButton::Middle;
                return true;
            }
            continue;
        }

        if (rec.EventType == KEY_EVENT && rec.Event.KeyEvent.bKeyDown) {
            const auto& ke = rec.Event.KeyEvent;
            outEvent.ctrl = (ke.dwControlKeyState & (LEFT_CTRL_PRESSED | RIGHT_CTRL_PRESSED)) != 0;
            outEvent.shift = (ke.dwControlKeyState & SHIFT_PRESSED) != 0;
            outEvent.alt = (ke.dwControlKeyState & (LEFT_ALT_PRESSED | RIGHT_ALT_PRESSED)) != 0;

            switch (ke.wVirtualKeyCode) {
                case VK_UP:     outEvent.key = KeyCode::Up; return true;
                case VK_DOWN:   outEvent.key = KeyCode::Down; return true;
                case VK_LEFT:   outEvent.key = KeyCode::Left; return true;
                case VK_RIGHT:  outEvent.key = KeyCode::Right; return true;
                case VK_RETURN: outEvent.key = KeyCode::Enter; return true;
                case VK_ESCAPE: outEvent.key = KeyCode::Escape; return true;
                case VK_BACK:   outEvent.key = KeyCode::Backspace; return true;
                case VK_DELETE: outEvent.key = KeyCode::Delete; return true;
                case VK_TAB:    outEvent.key = KeyCode::Tab; return true;
                case VK_HOME:   outEvent.key = KeyCode::Home; return true;
                case VK_END:    outEvent.key = KeyCode::End; return true;
                case VK_PRIOR:  outEvent.key = KeyCode::PageUp; return true;
                case VK_NEXT:   outEvent.key = KeyCode::PageDown; return true;
                case VK_F1:     outEvent.key = KeyCode::F1; return true;
                case VK_F2:     outEvent.key = KeyCode::F2; return true;
                case VK_F3:     outEvent.key = KeyCode::F3; return true;
                case VK_F4:     outEvent.key = KeyCode::F4; return true;
                case VK_F5:     outEvent.key = KeyCode::F5; return true;
                case VK_F6:     outEvent.key = KeyCode::F6; return true;
                case VK_F7:     outEvent.key = KeyCode::F7; return true;
                case VK_F8:     outEvent.key = KeyCode::F8; return true;
                case VK_F9:     outEvent.key = KeyCode::F9; return true;
                case VK_F10:    outEvent.key = KeyCode::F10; return true;
                case VK_F11:    outEvent.key = KeyCode::F11; return true;
                case VK_F12:    outEvent.key = KeyCode::F12; return true;
                default: break;
            }

            const uint16_t u16 = static_cast<uint16_t>(ke.uChar.UnicodeChar);
            if (u16 != 0) {
                if (u16 >= 0xD800 && u16 <= 0xDBFF) {
                    pendingHighSurrogate_ = u16;
                    continue;
                }
                char32_t cp = u16;
                if (u16 >= 0xDC00 && u16 <= 0xDFFF && pendingHighSurrogate_ != 0) {
                    cp = 0x10000u + (((static_cast<char32_t>(pendingHighSurrogate_) - 0xD800u) << 10) |
                                     (static_cast<char32_t>(u16) - 0xDC00u));
                    pendingHighSurrogate_ = 0;
                } else {
                    pendingHighSurrogate_ = 0;
                }
                if (outEvent.ctrl && cp >= 1 && cp <= 26) {
                    cp = static_cast<char32_t>('a' + (cp - 1));
                }
                outEvent.key = KeyCode::Char;
                outEvent.ch = cp;
                return true;
            }
        }
    }
    return false;
#else
    if (detail::g_resizedFlag) {
        detail::g_resizedFlag = 0;
        refreshSize();
        outEvent.key = KeyCode::Resize;
        return true;
    }

    // Drain any already-buffered coalesced events first (critical for smooth mouse drags!)
    if (!inBuf_.empty() && parseNextPosixEvent(outEvent)) {
        return true;
    }

    fd_set fds;
    FD_ZERO(&fds);
    FD_SET(STDIN_FILENO, &fds);
    timeval tv{};
    tv.tv_sec = timeoutMs / 1000;
    tv.tv_usec = (timeoutMs % 1000) * 1000;

    int sel = select(STDIN_FILENO + 1, &fds, nullptr, nullptr, &tv);
    if (sel <= 0) {
        if (detail::g_resizedFlag || refreshSize()) {
            detail::g_resizedFlag = 0;
            refreshSize();
            outEvent.key = KeyCode::Resize;
            return true;
        }
        return false;
    }

    uint8_t tmp[128];
    ssize_t n = ::read(STDIN_FILENO, tmp, sizeof(tmp));
    if (n <= 0) return false;
    inBuf_.insert(inBuf_.end(), tmp, tmp + n);
    return parseNextPosixEvent(outEvent);
#endif
}

} // namespace eatsbits::tui

#endif // EATSBITS_TUI_EATS_TUI_IMPL_GUARD
#endif // EATS_TUI_IMPLEMENTATION
