#ifndef SOLENGINE_GAME_BROWSER_DIALOG_HPP
#define SOLENGINE_GAME_BROWSER_DIALOG_HPP

#include "solengine/game_definition.hpp"
#include "solengine/ui/live_demo_stage.hpp"
#include "solengine/ui/kinetic_scroller.hpp"
#include "solengine/ui/onscreen_keypad.hpp"
#include "solengine/ui/option_list_dialog.hpp"
#include "eatsbits/ui/batch_renderer_2d.hpp"
#include <string>
#include <vector>
#include <functional>
#include <chrono>

namespace solengine {

class AudioFoleyEngine;
struct ThemePalette;

/**
 * Searchable, filterable game selection dialog for SolEngine with live auto-playing mini-table preview.
 * Inspired by Eatsbits' reusable PluginSearchDialog (c:\git\eatsbits) and Solitaire Forever II's live demo list.
 * Supports category/mechanic/visibility chips, real-time typing search, keyboard arrow navigation,
 * responsive desktop split & mobile pinned-stage live demos, and instant deal loading.
 */
class GameBrowserDialog {
public:
    GameBrowserDialog();
    ~GameBrowserDialog();

    void open(const std::string& activeGameId = "");
    void close() noexcept;
    [[nodiscard]] bool isOpen() const noexcept { return isOpen_; }

    // Advance live mini-table preview animations and auto-play solver/playback
    void update(float dt);

    void render(
        eatsbits::ui::BatchRenderer2D& r,
        float screenW,
        float screenH,
        float mouseX,
        float mouseY,
        const ThemePalette& pal,
        float safeTop = 0.0f,
        float safeRight = 0.0f,
        float safeBottom = 0.0f,
        float safeLeft = 0.0f
    );

    bool handleMouseButton(
        int button,
        int action,
        float mouseX,
        float mouseY,
        SolitaireBoard& board,
        AudioFoleyEngine& foley
    );

    void handleMouseMove(float mouseX, float mouseY);
    void setSearchQuery(const std::string& text);

    bool handleKey(
        int key,
        int action,
        int mods,
        SolitaireBoard& board,
        AudioFoleyEngine& foley
    );

    bool handleChar(unsigned int codepoint);
    bool handleScroll(float yoffset);

    std::function<void(const SolitaireGameDef& def)> onGameSelected;
    std::function<void(const SolitaireGameDef& def)> onSolvableSelected;

private:
    struct RectF {
        float x{0.0f}, y{0.0f}, w{0.0f}, h{0.0f};
        [[nodiscard]] bool contains(float px, float py) const noexcept {
            return w > 0.0f && h > 0.0f && px >= x && px <= x + w && py >= y && py <= y + h;
        }
    };

    struct ChipHitRect {
        std::string value;
        RectF rect;
    };

    void updateFilter(bool preserveHighlight = false);
    void resetAllFilters();
    [[nodiscard]] bool hasActiveFilters() const noexcept;
    void openFamilyPicker();
    void openMechanicPicker();
    void openVisibilityPicker();
    void openDecksPicker();
    void openSortPicker();
    void rebuildValidCharMask();
    void ensureVisible(int index, bool animate = true);
    bool launchSelectedGame(AudioFoleyEngine& foley);
    void syncPreviewToSelection(bool forceNextSeed = false);

    bool isOpen_{false};
    bool searchFocused_{true};
    bool draggingScrollbar_{false};
    bool pendingScrollToHighlighted_{false};
    KineticScroller scroller_{};
    std::string activeGameId_{""};
    std::string searchQuery_{""};
    std::string selectedCategory_{"ALL"};
    std::string selectedFamily_{"ALL"};
    std::string selectedMechanic_{"ALL"};
    std::string selectedVisibility_{"ALL"};
    int selectedDecks_{0};
    GameSortMode sortMode_{GameSortMode::NameAsc};
    int highlightedIndex_{0};
    int lastClickedIndex_{-1};
    std::chrono::steady_clock::time_point lastClickTime_{};
    float cursorBlinkTimer_{0.0f};
    float animTime_{0.0f};

    std::vector<SolitaireGameDef> filteredGames_;

    // Nested scrollable picker dialog (reused for Family, Type, Info, Decks, Sort)
    OptionListDialog optionPicker_;
    std::function<void(int)> pendingOptionApply_;

    // Live isolated mini-table preview stage (never touches active game)
    LiveDemoStage liveDemo_;
    bool previewCollapsedMobile_{false};

    // In-engine QWERTY filter keypad (auto-shown on mobile, toggleable on desktop)
    OnscreenKeypad keypad_;
    OnscreenKeypad::ValidCharMask validCharMask_{};
    bool keypadVisible_{false};
    bool keypadUserToggled_{false};

    // Layout bounds cached during render
    bool isMobileLayout_{false};
    float dialogX_{0.0f};
    float dialogY_{0.0f};
    float dialogW_{0.0f};
    float dialogH_{0.0f};
    float searchBoxY_{0.0f};
    float chipRowY_{0.0f};
    float subChipRowY_{0.0f};
    float listX_{0.0f};
    float listW_{0.0f};
    float cardsAreaY_{0.0f};
    float cardsAreaH_{0.0f};
    std::vector<ChipHitRect> tabChipRects_;
    RectF resetFiltersRect_{};
    RectF familyPickerRect_{};
    RectF mechanicPickerRect_{};
    RectF visibilityPickerRect_{};
    RectF decksPickerRect_{};
    RectF sortPickerRect_{};
    RectF collapseBtnRect_{};
    RectF closeBtnRect_{};
    RectF searchBoxRect_{};
    RectF playBtnRect_{};
    RectF solvableToggleRect_{};
    RectF keypadToggleRect_{};
    RectF clearBtnRect_{};
    RectF keypadRect_{};
};

} // namespace solengine

#endif // SOLENGINE_GAME_BROWSER_DIALOG_HPP

