#ifndef SOLENGINE_GAME_BROWSER_DIALOG_HPP
#define SOLENGINE_GAME_BROWSER_DIALOG_HPP

#include "solengine/game_definition.hpp"
#include "solengine/ui/live_demo_stage.hpp"
#include "solengine/ui/kinetic_scroller.hpp"
#include "solengine/ui/onscreen_keypad.hpp"
#include "solengine/ui/text_edit_state.hpp"
#include "solengine/ui/option_list_dialog.hpp"
#include "solengine/ui/vector_icon_renderer.hpp"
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
    void openFocused(const std::string& activeGameId, const std::string& focusGameId);
    void close() noexcept;
    [[nodiscard]] bool isOpen() const noexcept { return isOpen_; }
    [[nodiscard]] bool isVisible() const noexcept { return isOpen_ || openAnim_ > 0.001f; }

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

    struct ClassicVariantOpt {
        std::string label;
        std::string gameId;
        bool isInfinite{false};
        RectF rect{};
    };

    struct ClassicHeroTile {
        std::string title;
        std::vector<ClassicVariantOpt> variants;
        int selectedVariant{0};
        RectF tileRect{};
        RectF starRect{};
    };

    struct QuickLaunchChip {
        std::string gameId;
        std::string label;
        bool isFavorite{false};
        bool isRecent{false};
        RectF rect{};
    };

    void updateFilter(bool preserveHighlight = false);
    void resetAllFilters();
    [[nodiscard]] bool hasActiveFilters() const noexcept;
    void setClassicViewMode(bool classic);
    void rebuildClassicTiles();
    void rebuildQuickLaunchStrip();
    [[nodiscard]] const SolitaireGameDef* activeClassicGameDef() const;
    void openFamilyPicker();
    void openInventorPicker();
    void openSkillPicker();
    void openMechanicPicker();
    void openVisibilityPicker();
    void openDecksPicker();
    void openSortPicker();
    void rebuildValidCharMask();
    void ensureVisible(int index, bool animate = true);
    bool launchGameDef(const SolitaireGameDef& def, AudioFoleyEngine& foley);
    bool launchSelectedGame(AudioFoleyEngine& foley);
    void syncPreviewToSelection(bool forceNextSeed = false);
    void jumpToGame(const std::string& gameId);

    bool isOpen_{false};
    float openAnim_{0.0f};
    bool classicViewMode_{true};
    bool searchFocused_{true};
    bool draggingScrollbar_{false};
    bool pendingScrollToHighlighted_{false};
    KineticScroller scroller_{};
    KineticScroller classicScroller_{};
    std::string activeGameId_{""};
    std::string searchQuery_{""};
    TextEditState textEdit_{};
    std::string selectedCategory_{"ALL"};
    std::string selectedFamily_{"ALL"};
    std::string selectedInventor_{"ALL"};
    std::string selectedInventorLabel_{"Inventor"};
    int selectedSkill_{0};
    std::string selectedMechanic_{"ALL"};
    std::string selectedVisibility_{"ALL"};
    int selectedDecks_{0};
    GameSortMode sortMode_{GameSortMode::NameAsc};
    int highlightedIndex_{0};
    int classicSelectedTile_{0};
    int lastClickedIndex_{-1};
    int lastClassicClickedTile_{-1};
    int lastClassicClickedVariant_{-1};
    std::chrono::steady_clock::time_point lastClickTime_{};
    float cursorBlinkTimer_{0.0f};
    float animTime_{0.0f};

    std::vector<const SolitaireGameDef*> filteredGames_;
    std::vector<ClassicHeroTile> classicTiles_;
    std::vector<QuickLaunchChip> quickLaunchChips_;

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
    RectF inventorPickerRect_{};
    RectF skillPickerRect_{};
    RectF mechanicPickerRect_{};
    RectF visibilityPickerRect_{};
    RectF decksPickerRect_{};
    RectF sortPickerRect_{};
    RectF collapseBtnRect_{};
    RectF closeBtnRect_{};
    RectF modeClassicBtnRect_{};
    RectF modeLibraryBtnRect_{};
    RectF browseAllBtnRect_{};
    RectF classicGridAreaRect_{};
    RectF searchBoxRect_{};
    RectF playBtnRect_{};
    RectF solvableToggleRect_{};
    RectF keypadToggleRect_{};
    RectF clearBtnRect_{};
    RectF keypadRect_{};
    RectF docsBtnRect_{};
    std::vector<vector_icon::RuleBadgeHit> ruleBadgeHits_;
    std::vector<ChipHitRect> relatedChipRects_;
    std::string pinnedRuleTooltipText_{};
    float pinnedRuleTooltipX_{0.0f};
    float pinnedRuleTooltipY_{0.0f};
};

} // namespace solengine

#endif // SOLENGINE_GAME_BROWSER_DIALOG_HPP

