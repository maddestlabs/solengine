#ifndef SOLENGINE_TEXT_EDIT_STATE_HPP
#define SOLENGINE_TEXT_EDIT_STATE_HPP

#include "eatsbits/ui/batch_renderer_2d.hpp"
#include <cstddef>
#include <functional>
#include <string>
#include <utility>

namespace solengine {

/**
 * Reusable single-line text editing state (caret, selection, word-jump, clipboard,
 * mouse click/drag/double-click/triple-click, and vector-font selection/caret rendering).
 * Operates on an external std::string so dialogs keep their existing string members.
 */
struct TextEditState {
    struct KeyResult {
        bool handled{false};
        bool textChanged{false};
        bool cursorMoved{false};
    };

    size_t caret{0};
    size_t selAnchor{0};
    bool dragging{false};

    // Double-/triple-click tracking
    double lastClickTimeSec{-10.0};
    int clickStreak{0};
    float lastClickX{0.0f};

    // Cached during render for mouse hit-testing
    float textOriginX{0.0f};
    float textFontSize{11.0f};

    void clamp(const std::string& text) noexcept;
    void moveToEnd(const std::string& text) noexcept;
    void clearSelection() noexcept { selAnchor = caret; }
    [[nodiscard]] bool hasSelection() const noexcept { return caret != selAnchor; }
    [[nodiscard]] std::pair<size_t, size_t> selectionRange(const std::string& text) const noexcept;
    [[nodiscard]] std::string selectedText(const std::string& text) const;

    void selectAll(const std::string& text) noexcept;
    void selectWordAt(const std::string& text, size_t idx) noexcept;

    bool deleteSelection(std::string& text);
    bool insertChar(std::string& text, char c, size_t maxLen = 512);
    bool insertString(std::string& text, const std::string& str, size_t maxLen = 512,
                      const std::function<bool(char)>& charFilter = nullptr);
    bool backspace(std::string& text, bool wholeWord = false);
    bool delForward(std::string& text, bool wholeWord = false);

    void moveLeft(const std::string& text, bool extendSel, bool wholeWord) noexcept;
    void moveRight(const std::string& text, bool extendSel, bool wholeWord) noexcept;
    void moveHome(const std::string& text, bool extendSel) noexcept;
    void moveEnd(const std::string& text, bool extendSel) noexcept;

    /**
     * Handle standard editing keys:
     *   Left / Right / Home / End (+ Shift selection, + Ctrl word-jump)
     *   Backspace / Delete (+ Ctrl whole-word erase)
     *   Ctrl+A (select all), Ctrl+C (copy selection), Ctrl+X (cut selection), Ctrl+V (paste)
     */
    KeyResult handleEditKey(
        std::string& text,
        int key,
        int mods,
        size_t maxLen = 512,
        bool allowClipboardCopyCut = true,
        bool allowClipboardPaste = true,
        const std::function<bool(char)>& charFilter = nullptr
    );

    [[nodiscard]] size_t hitTestIndex(const std::string& text, float fontSize, float textStartX, float mouseX) const;

    /// Handle pointer press inside text field (places caret, Shift-extends, double-click word, triple-click all).
    void handleMouseDown(const std::string& text, float mouseX, bool shiftHeld);
    /// Handle pointer drag while dragging == true. Returns true if caret moved.
    bool handleMouseMove(const std::string& text, float mouseX);
    void handleMouseUp() noexcept { dragging = false; }

    /// Record text origin & font size and draw translucent selection highlight behind text.
    void renderSelection(
        eatsbits::ui::BatchRenderer2D& r,
        const std::string& text,
        float textX,
        float selY,
        float selH,
        float fontSize,
        float accentR,
        float accentG,
        float accentB,
        float maxRightX = 0.0f
    );

    /// Draw blinking caret at current caret index.
    void renderCaret(
        eatsbits::ui::BatchRenderer2D& r,
        const std::string& text,
        float textX,
        float caretY,
        float caretH,
        float fontSize,
        float accentR,
        float accentG,
        float accentB,
        float maxRightX = 0.0f
    ) const;

    static std::string getClipboardText();
    static void setClipboardText(const std::string& text);
};

} // namespace solengine

#endif // SOLENGINE_TEXT_EDIT_STATE_HPP
