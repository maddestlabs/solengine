#ifndef SOLENGINE_ONSCREEN_KEYPAD_HPP
#define SOLENGINE_ONSCREEN_KEYPAD_HPP

#include "eatsbits/ui/batch_renderer_2d.hpp"
#include <cstdint>
#include <string>
#include <vector>

namespace solengine {

class AudioFoleyEngine;
struct ThemePalette;

/**
 * Reusable in-engine QWERTY & numeric onscreen keypad for SolEngine dialogs.
 * Replaces disruptive mobile OS keyboards for filtered search, command palettes,
 * numeric seed entry, and preset naming.
 */
class OnscreenKeypad {
public:
    enum class Mode {
        Numeric,        // 0-9, CLR, DEL (+ optional ':' for layout seed)
        FilterAlphaNum, // QWERTY + 0-9, SPC, DEL, CLR (case-insensitive, supports valid-next-key dimming)
        TextEntry       // QWERTY + 0-9, Shift (auto-cap), SPACE, '-', DEL, CLR, OK
    };

    enum class EventType {
        None,
        Char,
        Backspace,
        Clear,
        Submit
    };

    struct Event {
        EventType type{EventType::None};
        char ch{'\0'};
    };

    /**
     * Optional bitmask of characters that can validly extend the current filter query.
     * When active == true, keys whose bit is unset are rendered dimmed and ignore taps.
     */
    struct ValidCharMask {
        bool active{false};
        uint64_t bits{0};

        void clear() noexcept {
            active = false;
            bits = 0;
        }

        void allowChar(char c) noexcept;
        [[nodiscard]] bool isAllowed(char c) const noexcept;
    };

    struct Config {
        Mode mode{Mode::FilterAlphaNum};
        bool compact{false};          // Slightly tighter vertical rhythm for desktop inline use
        bool showColon{false};        // Numeric mode: include ':' for seed:layoutSeed
        bool hasInput{true};          // Enables DEL / CLR highlight state
        bool isClockwork{false};      // Optional clockwork brass accenting
        const char* submitLabel{"OK"};
        ValidCharMask validMask{};
    };

    OnscreenKeypad() = default;
    ~OnscreenKeypad() = default;

    /// Compute exact height required for the given width and configuration.
    [[nodiscard]] static float computeHeight(float availW, const Config& cfg) noexcept;

    /// Sync Shift state with the current text (auto-capitalize at start or after space/'-').
    void syncAutoShift(const std::string& currentText) noexcept;
    void setShift(bool enabled) noexcept { shiftActive_ = enabled; }
    [[nodiscard]] bool isShiftActive() const noexcept { return shiftActive_; }

    /// Render the keypad inside the given rectangle and cache key hitboxes for this frame.
    void render(
        eatsbits::ui::BatchRenderer2D& r,
        float x,
        float y,
        float w,
        float h,
        float mouseX,
        float mouseY,
        const ThemePalette& pal,
        const Config& cfg
    );

    /// Handle primary mouse/touch press. Returns an Event if a key was activated.
    Event handleMouseButton(
        int button,
        int action,
        float mouseX,
        float mouseY,
        AudioFoleyEngine& foley
    );

    /// Clear cached hitboxes (e.g. when keypad is hidden).
    void clearHitRects() noexcept { keys_.clear(); }

    /// Draw a consistent vector keyboard/numpad toggle button inside a search or input bar.
    static void drawToggleButton(
        eatsbits::ui::BatchRenderer2D& r,
        float x,
        float y,
        float w,
        float h,
        bool active,
        bool hovered,
        const ThemePalette& pal,
        bool numericIcon = false
    );

private:
    enum class KeyAction {
        Char,
        Backspace,
        Clear,
        Shift,
        Submit
    };

    struct KeyRect {
        float x{0.0f}, y{0.0f}, w{0.0f}, h{0.0f};
        KeyAction action{KeyAction::Char};
        char ch{'\0'};
        const char* label{""};
        bool enabled{true};
        bool highlighted{false};
        bool accent{false};
    };

    void buildLayout(float x, float y, float w, float h, const Config& cfg);

    bool shiftActive_{true};
    bool capsLock_{false};
    std::vector<KeyRect> keys_;
};

} // namespace solengine

#endif // SOLENGINE_ONSCREEN_KEYPAD_HPP
