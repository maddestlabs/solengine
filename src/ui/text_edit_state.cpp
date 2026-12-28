#include "solengine/ui/text_edit_state.hpp"
#include "eatsbits/ui/glyph/vector_font.hpp"

#include <GLFW/glfw3.h>
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#endif

namespace solengine {

namespace {

inline bool isUtf8Continuation(unsigned char b) noexcept {
    return (b & 0xC0u) == 0x80u;
}

size_t utf8PrevChar(const std::string& text, size_t pos) noexcept {
    if (pos == 0) return 0;
    size_t i = std::min(pos, text.size()) - 1;
    while (i > 0 && isUtf8Continuation(static_cast<unsigned char>(text[i]))) {
        --i;
    }
    return i;
}

size_t utf8NextChar(const std::string& text, size_t pos) noexcept {
    const size_t n = text.size();
    if (pos >= n) return n;
    size_t i = pos + 1;
    while (i < n && isUtf8Continuation(static_cast<unsigned char>(text[i]))) {
        ++i;
    }
    return i;
}

size_t utf8SnapBoundary(const std::string& text, size_t pos) noexcept {
    const size_t n = text.size();
    if (pos >= n) return n;
    while (pos > 0 && isUtf8Continuation(static_cast<unsigned char>(text[pos]))) {
        --pos;
    }
    return pos;
}

bool isWordChar(char c) noexcept {
    const unsigned char uc = static_cast<unsigned char>(c);
    return uc >= 0x80u || std::isalnum(uc) != 0 || uc == '_';
}

size_t prevWordBoundary(const std::string& text, size_t pos) noexcept {
    size_t i = std::min(pos, text.size());
    while (i > 0 && !isWordChar(text[i - 1])) --i;
    while (i > 0 && isWordChar(text[i - 1])) --i;
    return i;
}

size_t nextWordBoundary(const std::string& text, size_t pos) noexcept {
    const size_t n = text.size();
    size_t i = std::min(pos, n);
    while (i < n && isWordChar(text[i])) ++i;
    while (i < n && !isWordChar(text[i])) ++i;
    return i;
}

double nowSeconds() noexcept {
    using clock = std::chrono::steady_clock;
    return std::chrono::duration<double>(clock::now().time_since_epoch()).count();
}

float measurePrefixWidth(const std::string& text, size_t count, float fontSize) {
    if (count == 0 || text.empty()) return 0.0f;
    const size_t clamped = std::min(count, text.size());
    const std::string sub = text.substr(0, clamped);
    return eatsbits::ui::glyph::getVectorTextWidth(fontSize, sub.c_str());
}

} // namespace

void TextEditState::clamp(const std::string& text) noexcept {
    caret = utf8SnapBoundary(text, caret);
    selAnchor = utf8SnapBoundary(text, selAnchor);
}

void TextEditState::moveToEnd(const std::string& text) noexcept {
    caret = text.size();
    selAnchor = caret;
    dragging = false;
}

std::pair<size_t, size_t> TextEditState::selectionRange(const std::string& text) const noexcept {
    const size_t n = text.size();
    const size_t a = std::min(caret, n);
    const size_t b = std::min(selAnchor, n);
    return (a <= b) ? std::make_pair(a, b) : std::make_pair(b, a);
}

std::string TextEditState::selectedText(const std::string& text) const {
    const auto [lo, hi] = selectionRange(text);
    if (lo >= hi) return {};
    return text.substr(lo, hi - lo);
}

void TextEditState::selectAll(const std::string& text) noexcept {
    selAnchor = 0;
    caret = text.size();
}

void TextEditState::selectWordAt(const std::string& text, size_t idx) noexcept {
    const size_t n = text.size();
    if (n == 0) {
        caret = selAnchor = 0;
        return;
    }
    size_t p = std::min(idx, n);
    if (p == n && p > 0) --p;
    const bool word = isWordChar(text[p]);
    size_t lo = p;
    size_t hi = p + 1;
    while (lo > 0 && isWordChar(text[lo - 1]) == word) --lo;
    while (hi < n && isWordChar(text[hi]) == word) ++hi;
    selAnchor = lo;
    caret = hi;
}

bool TextEditState::deleteSelection(std::string& text) {
    clamp(text);
    const auto [lo, hi] = selectionRange(text);
    if (lo >= hi) return false;
    text.erase(lo, hi - lo);
    caret = lo;
    selAnchor = lo;
    return true;
}

bool TextEditState::insertChar(std::string& text, char c, size_t maxLen) {
    clamp(text);
    const bool hadSel = deleteSelection(text);
    if (text.size() >= maxLen) {
        return hadSel;
    }
    text.insert(text.begin() + static_cast<std::ptrdiff_t>(caret), c);
    ++caret;
    selAnchor = caret;
    return true;
}

bool TextEditState::insertString(
    std::string& text,
    const std::string& str,
    size_t maxLen,
    const std::function<bool(char)>& charFilter
) {
    clamp(text);
    std::string cleaned;
    cleaned.reserve(str.size());
    for (size_t i = 0; i < str.size(); ) {
        const unsigned char uc = static_cast<unsigned char>(str[i]);
        if (uc == '\r' || uc == '\n' || uc == '\t' || uc < 32u || uc == 127u) {
            ++i;
            continue;
        }
        if (uc < 0x80u) {
            const char c = static_cast<char>(uc);
            if (!charFilter || charFilter(c)) {
                cleaned.push_back(c);
            }
            ++i;
        } else {
            const size_t next = utf8NextChar(str, i);
            if (!charFilter) {
                cleaned.append(str, i, next - i);
            }
            i = next;
        }
    }
    if (cleaned.empty()) return false;

    const bool hadSel = deleteSelection(text);
    if (text.size() >= maxLen) {
        return hadSel;
    }
    const size_t room = maxLen - text.size();
    if (cleaned.size() > room) {
        cleaned.resize(utf8SnapBoundary(cleaned, room));
    }
    text.insert(caret, cleaned);
    caret += cleaned.size();
    selAnchor = caret;
    return true;
}

bool TextEditState::backspace(std::string& text, bool wholeWord) {
    clamp(text);
    if (hasSelection()) {
        return deleteSelection(text);
    }
    if (caret == 0) return false;
    if (wholeWord) {
        const size_t target = prevWordBoundary(text, caret);
        text.erase(target, caret - target);
        caret = target;
        selAnchor = caret;
        return true;
    }
    const size_t prev = utf8PrevChar(text, caret);
    text.erase(prev, caret - prev);
    caret = prev;
    selAnchor = caret;
    return true;
}

bool TextEditState::delForward(std::string& text, bool wholeWord) {
    clamp(text);
    if (hasSelection()) {
        return deleteSelection(text);
    }
    if (caret >= text.size()) return false;
    if (wholeWord) {
        const size_t target = nextWordBoundary(text, caret);
        text.erase(caret, target - caret);
        selAnchor = caret;
        return true;
    }
    const size_t next = utf8NextChar(text, caret);
    text.erase(caret, next - caret);
    selAnchor = caret;
    return true;
}

void TextEditState::moveLeft(const std::string& text, bool extendSel, bool wholeWord) noexcept {
    clamp(text);
    if (!extendSel && hasSelection()) {
        const auto [lo, hi] = selectionRange(text);
        (void)hi;
        caret = lo;
        selAnchor = lo;
        return;
    }
    if (wholeWord) {
        caret = prevWordBoundary(text, caret);
    } else if (caret > 0) {
        caret = utf8PrevChar(text, caret);
    }
    if (!extendSel) {
        selAnchor = caret;
    }
}

void TextEditState::moveRight(const std::string& text, bool extendSel, bool wholeWord) noexcept {
    clamp(text);
    if (!extendSel && hasSelection()) {
        const auto [lo, hi] = selectionRange(text);
        (void)lo;
        caret = hi;
        selAnchor = hi;
        return;
    }
    if (wholeWord) {
        caret = nextWordBoundary(text, caret);
    } else if (caret < text.size()) {
        caret = utf8NextChar(text, caret);
    }
    if (!extendSel) {
        selAnchor = caret;
    }
}

void TextEditState::moveHome(const std::string& text, bool extendSel) noexcept {
    clamp(text);
    caret = 0;
    if (!extendSel) selAnchor = caret;
}

void TextEditState::moveEnd(const std::string& text, bool extendSel) noexcept {
    clamp(text);
    caret = text.size();
    if (!extendSel) selAnchor = caret;
}

std::string TextEditState::getClipboardText() {
#if !defined(__EMSCRIPTEN__)
    GLFWwindow* win = glfwGetCurrentContext();
    const char* clip = glfwGetClipboardString(win);
    if (clip && *clip) return std::string(clip);
#endif
    return {};
}

void TextEditState::setClipboardText(const std::string& text) {
    if (text.empty()) return;
#if !defined(__EMSCRIPTEN__)
    GLFWwindow* win = glfwGetCurrentContext();
    glfwSetClipboardString(win, text.c_str());
#else
    EM_ASM({
        if (navigator.clipboard && navigator.clipboard.writeText) {
            navigator.clipboard.writeText(UTF8ToString($0));
        }
    }, text.c_str());
#endif
}

TextEditState::KeyResult TextEditState::handleEditKey(
    std::string& text,
    int key,
    int mods,
    size_t maxLen,
    bool allowClipboardCopyCut,
    bool allowClipboardPaste,
    const std::function<bool(char)>& charFilter
) {
    clamp(text);
    KeyResult res{};
    const bool isShift = (mods & GLFW_MOD_SHIFT) != 0;
    const bool isCtrl = (mods & (GLFW_MOD_CONTROL | GLFW_MOD_SUPER)) != 0;

    if (key == GLFW_KEY_LEFT) {
        const size_t prevC = caret, prevA = selAnchor;
        moveLeft(text, isShift, isCtrl);
        res.handled = true;
        res.cursorMoved = (caret != prevC || selAnchor != prevA);
        return res;
    }
    if (key == GLFW_KEY_RIGHT) {
        const size_t prevC = caret, prevA = selAnchor;
        moveRight(text, isShift, isCtrl);
        res.handled = true;
        res.cursorMoved = (caret != prevC || selAnchor != prevA);
        return res;
    }
    if (key == GLFW_KEY_HOME) {
        const size_t prevC = caret, prevA = selAnchor;
        moveHome(text, isShift);
        res.handled = true;
        res.cursorMoved = (caret != prevC || selAnchor != prevA);
        return res;
    }
    if (key == GLFW_KEY_END) {
        const size_t prevC = caret, prevA = selAnchor;
        moveEnd(text, isShift);
        res.handled = true;
        res.cursorMoved = (caret != prevC || selAnchor != prevA);
        return res;
    }
    if (key == GLFW_KEY_BACKSPACE) {
        res.handled = true;
        res.textChanged = backspace(text, isCtrl);
        res.cursorMoved = res.textChanged;
        return res;
    }
    if (key == GLFW_KEY_DELETE) {
        res.handled = true;
        res.textChanged = delForward(text, isCtrl);
        res.cursorMoved = res.textChanged;
        return res;
    }

    if (isCtrl && key == GLFW_KEY_A) {
        selectAll(text);
        res.handled = true;
        res.cursorMoved = true;
        return res;
    }
    if (isCtrl && allowClipboardCopyCut && key == GLFW_KEY_C) {
        if (hasSelection()) {
            setClipboardText(selectedText(text));
            res.handled = true;
            return res;
        }
        return res; // Let caller handle Ctrl+C when nothing is selected (e.g. SeedDialog full-seed copy)
    }
    if (isCtrl && allowClipboardCopyCut && key == GLFW_KEY_X) {
        if (hasSelection()) {
            setClipboardText(selectedText(text));
            res.textChanged = deleteSelection(text);
            res.cursorMoved = res.textChanged;
            res.handled = true;
            return res;
        }
        return res;
    }
    if (isCtrl && allowClipboardPaste && key == GLFW_KEY_V) {
        const std::string clip = getClipboardText();
        if (!clip.empty()) {
            res.textChanged = insertString(text, clip, maxLen, charFilter);
            res.cursorMoved = res.textChanged;
        }
        res.handled = true;
        return res;
    }

    return res;
}

size_t TextEditState::hitTestIndex(const std::string& text, float fontSize, float textStartX, float mouseX) const {
    if (text.empty() || mouseX <= textStartX) return 0;
    const float relX = mouseX - textStartX;
    float prevW = 0.0f;
    size_t prevIdx = 0;
    while (prevIdx < text.size()) {
        const size_t nextIdx = utf8NextChar(text, prevIdx);
        const float curW = measurePrefixWidth(text, nextIdx, fontSize);
        const float mid = (prevW + curW) * 0.5f;
        if (relX < mid) {
            return prevIdx;
        }
        prevW = curW;
        prevIdx = nextIdx;
    }
    return text.size();
}

void TextEditState::handleMouseDown(const std::string& text, float mouseX, bool shiftHeld) {
    clamp(text);
    const size_t idx = hitTestIndex(text, textFontSize, textOriginX, mouseX);
    const double now = nowSeconds();
    if (!shiftHeld && (now - lastClickTimeSec) < 0.35 && std::abs(mouseX - lastClickX) < 6.0f) {
        clickStreak = (clickStreak % 3) + 1;
    } else {
        clickStreak = 1;
    }
    lastClickTimeSec = now;
    lastClickX = mouseX;

    if (clickStreak == 2) {
        selectWordAt(text, idx);
        dragging = false;
    } else if (clickStreak == 3) {
        selectAll(text);
        dragging = false;
    } else {
        caret = idx;
        if (!shiftHeld) {
            selAnchor = idx;
        }
        dragging = true;
    }
}

bool TextEditState::handleMouseMove(const std::string& text, float mouseX) {
    if (!dragging) return false;
    clamp(text);
    const size_t idx = hitTestIndex(text, textFontSize, textOriginX, mouseX);
    if (idx != caret) {
        caret = idx;
        return true;
    }
    return false;
}

void TextEditState::renderSelection(
    eatsbits::ui::BatchRenderer2D& r,
    const std::string& text,
    float textX,
    float selY,
    float selH,
    float fontSize,
    float accentR,
    float accentG,
    float accentB,
    float maxRightX
) {
    clamp(text);
    textOriginX = textX;
    textFontSize = fontSize;
    if (!hasSelection() || text.empty()) return;

    const auto [lo, hi] = selectionRange(text);
    float x0 = textX + measurePrefixWidth(text, lo, fontSize);
    float x1 = textX + measurePrefixWidth(text, hi, fontSize);
    if (maxRightX > textX) {
        x0 = std::min(x0, maxRightX);
        x1 = std::min(x1, maxRightX);
    }
    if (x1 > x0 + 0.5f) {
        r.drawRoundedRect(x0 - 1.0f, selY, (x1 - x0) + 2.0f, selH, 2.5f,
                          accentR, accentG, accentB, 0.34f, 2);
    }
}

void TextEditState::renderCaret(
    eatsbits::ui::BatchRenderer2D& r,
    const std::string& text,
    float textX,
    float caretY,
    float caretH,
    float fontSize,
    float accentR,
    float accentG,
    float accentB,
    float maxRightX
) const {
    const size_t clampedCaret = std::min(caret, text.size());
    float cx = textX + measurePrefixWidth(text, clampedCaret, fontSize);
    if (maxRightX > textX) {
        cx = std::min(cx, maxRightX);
    }
    r.drawRect(cx, caretY, 1.6f, caretH, accentR, accentG, accentB, 0.96f);
}

} // namespace solengine
