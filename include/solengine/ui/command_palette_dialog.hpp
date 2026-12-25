#ifndef SOLENGINE_COMMAND_PALETTE_DIALOG_HPP
#define SOLENGINE_COMMAND_PALETTE_DIALOG_HPP

#include "solengine/command_registry.hpp"
#include "solengine/ui/kinetic_scroller.hpp"
#include "solengine/ui/onscreen_keypad.hpp"
#include "solengine/ui/text_edit_state.hpp"
#include "eatsbits/ui/batch_renderer_2d.hpp"
#include <functional>
#include <string>
#include <vector>

namespace solengine {

class AudioFoleyEngine;
struct SettingDescriptor;
struct ThemePalette;

/**
 * Keyboard-first, fuzzy-searchable Command Palette for SolEngine (Ctrl+K / Ctrl+P).
 * Provides instant access to gameplay actions, game variants, themes, decks, and settings,
 * including two-step searchable option pickers and interactive numeric/slider value editors.
 */
class CommandPaletteDialog {
public:
    CommandPaletteDialog() = default;
    ~CommandPaletteDialog() = default;

    void setRegistry(CommandRegistry* registry) noexcept { registry_ = registry; }

    void open();
    void close() noexcept;
    void toggle();
    void update(float dt) noexcept;
    [[nodiscard]] bool isOpen() const noexcept { return isOpen_; }
    [[nodiscard]] bool isVisible() const noexcept { return isOpen_ || openAnim_ > 0.001f; }

    void setSearchQuery(const std::string& text);
    void refreshFilter();

    void render(
        eatsbits::ui::BatchRenderer2D& r,
        float screenW,
        float screenH,
        float mouseX,
        float mouseY,
        const ThemePalette& pal
    );

    bool handleMouseButton(
        int button,
        int action,
        int mods,
        float mouseX,
        float mouseY,
        AudioFoleyEngine& foley
    );

    void handleMouseMove(float mouseX, float mouseY);

    bool handleKey(
        int key,
        int action,
        int mods,
        AudioFoleyEngine& foley
    );

    bool handleChar(unsigned int codepoint);
    bool handleScroll(float yoffset);

    // Optional hook called right before opening so host can refresh dynamic entries (games/themes/decks)
    std::function<void()> onBeforeOpen;

private:
    enum class SubMode : uint8_t {
        Root = 0,
        OptionPicker,
        NumericEditor
    };

    struct SubOptionItem {
        std::string id;
        std::string label;
        std::string subtitle;
        bool isReset{false};
        bool isActive{false};
    };

    void ensureVisible(int index);
    bool executeHighlighted(bool keepOpen, AudioFoleyEngine& foley);
    void cycleCategory(int delta, AudioFoleyEngine& foley);

    void enterSettingSubMode(const SettingDescriptor& desc, AudioFoleyEngine& foley);
    void exitSubMode(AudioFoleyEngine& foley);
    void rebuildSubItems();
    void refreshSubFilter();
    void nudgeNumericSetting(int direction, bool fine, AudioFoleyEngine& foley);
    void applySliderAtX(float mouseX, bool save);

    CommandRegistry* registry_{nullptr};
    bool isOpen_{false};
    float openAnim_{0.0f};
    bool draggingScrollbar_{false};
    bool draggingSlider_{false};
    KineticScroller scroller_{};

    std::string searchQuery_;
    TextEditState textEdit_{};
    std::string savedRootQuery_;
    int savedRootHighlight_{0};
    CommandCategory selectedCategory_{CommandCategory::All};
    int highlightedIndex_{0};
    float cursorBlinkTimer_{0.0f};

    std::vector<CommandMatch> filteredMatches_;

    // Sub-picker / Value editor state
    SubMode subMode_{SubMode::Root};
    const SettingDescriptor* activeSetting_{nullptr};
    std::vector<SubOptionItem> allSubItems_;
    std::vector<SubOptionItem> filteredSubItems_;

    // In-engine QWERTY keypad (auto-shown on mobile, toggleable on desktop)
    OnscreenKeypad keypad_;
    bool keypadVisible_{false};
    bool keypadUserToggled_{false};
    bool isMobileLayout_{false};

    // Layout bounds cached during render
    float dialogX_{0.0f};
    float dialogY_{0.0f};
    float dialogW_{0.0f};
    float dialogH_{0.0f};
    float backBtnX_{0.0f}, backBtnY_{0.0f}, backBtnW_{0.0f}, backBtnH_{0.0f};
    float searchBoxX_{0.0f};
    float searchBoxY_{0.0f};
    float searchBoxW_{0.0f};
    float searchBoxH_{34.0f};
    float keypadToggleX_{0.0f}, keypadToggleY_{0.0f}, keypadToggleW_{0.0f}, keypadToggleH_{0.0f};
    float clearBtnX_{0.0f}, clearBtnY_{0.0f}, clearBtnW_{0.0f}, clearBtnH_{0.0f};
    float keypadX_{0.0f}, keypadY_{0.0f}, keypadW_{0.0f}, keypadH_{0.0f};
    float chipRowY_{0.0f};
    float minusBtnX_{0.0f}, minusBtnY_{0.0f}, minusBtnW_{0.0f}, minusBtnH_{0.0f};
    float plusBtnX_{0.0f}, plusBtnY_{0.0f}, plusBtnW_{0.0f}, plusBtnH_{0.0f};
    float sliderTrackX_{0.0f}, sliderTrackY_{0.0f}, sliderTrackW_{0.0f}, sliderTrackH_{0.0f};
    float listAreaY_{0.0f};
    float listAreaH_{0.0f};
};

} // namespace solengine

#endif // SOLENGINE_COMMAND_PALETTE_DIALOG_HPP
