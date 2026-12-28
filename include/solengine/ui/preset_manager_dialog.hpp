#ifndef SOLENGINE_PRESET_MANAGER_DIALOG_HPP
#define SOLENGINE_PRESET_MANAGER_DIALOG_HPP

#include "eatsbits/ui/batch_renderer_2d.hpp"
#include "solengine/ui/kinetic_scroller.hpp"
#include "solengine/ui/onscreen_keypad.hpp"
#include "solengine/ui/text_edit_state.hpp"
#include <string>
#include <vector>

namespace solengine {

class AudioFoleyEngine;
struct ThemePalette;

/**
 * Responsive modal dialog for picking and managing scene/deck presets:
 * 1-click selection in Pick mode, plus Manage mode for Move Up/Down,
 * inline Rename, 2-step Delete, and inline Name-on-Create/Fork.
 */
class PresetManagerDialog {
public:
    enum class ActionType {
        None,
        SelectPreset, // presetId empty => Custom
        CreatePreset, // text = chosen name
        DeletedActive // active preset was deleted => clear selection
    };

    struct PendingAction {
        ActionType type{ActionType::None};
        std::string presetId;
        std::string text;
        bool closeAfter{false};
    };

    PresetManagerDialog() = default;
    ~PresetManagerDialog() = default;

    void open(const std::string& activePresetId, const std::string& defaultNewName, bool isFork, bool startManage = false);
    void openCreatePrompt(const std::string& activePresetId, const std::string& defaultNewName, bool isFork);
    void close() noexcept;

    [[nodiscard]] bool isOpen() const noexcept { return isOpen_; }
    void setActivePresetId(const std::string& activePresetId) { activePresetId_ = activePresetId; }
    void setCreateDefaults(const std::string& defaultNewName, bool isFork) {
        defaultNewName_ = defaultNewName;
        isForkDefault_ = isFork;
    }

    void update(float dt) noexcept;
    bool takeAction(PendingAction& outAction);

    void render(
        eatsbits::ui::BatchRenderer2D& r,
        float screenW,
        float screenH,
        float mouseX,
        float mouseY,
        const ThemePalette& pal,
        bool isClockwork,
        float timeSec = 0.0f
    );

    bool handleMouseButton(int button, int action, float mouseX, float mouseY, AudioFoleyEngine& foley);
    bool handleMouseMove(float mouseX, float mouseY);
    bool handleScroll(float yoffset);
    bool handleKey(int key, int action, int mods, AudioFoleyEngine& foley);
    bool handleChar(unsigned int codepoint);

private:
    static constexpr float kHeaderH = 40.0f;
    static constexpr float kCreateBarH = 38.0f;
    static constexpr float kRowH = 32.0f;
    static constexpr float kRowGap = 4.0f;
    static constexpr float kListPadTop = 8.0f;
    static constexpr float kListPadBottom = 8.0f;
    static constexpr float kOuterPadX = 12.0f;
    static constexpr float kFooterH = 40.0f;
    static constexpr size_t kMaxNameLen = 40;

    struct RowButtons {
        float upX{0.0f}, upW{0.0f};
        float downX{0.0f}, downW{0.0f};
        float renX{0.0f}, renW{0.0f};
        float delX{0.0f}, delW{0.0f};
        float okX{0.0f}, okW{0.0f};
        float cancelX{0.0f}, cancelW{0.0f};
        float y{0.0f}, h{0.0f};
    };

    [[nodiscard]] int totalRows() const noexcept;
    [[nodiscard]] int hitTestRow(float mouseX, float mouseY) const noexcept;
    [[nodiscard]] RowButtons computeRowButtons(float itemX, float itemW, float rowY, bool isBuiltin, bool isRenamingThis, bool isConfirmDel) const noexcept;
    void scrollActiveIntoView(bool animate) noexcept;
    void commitCreate(AudioFoleyEngine& foley);
    void commitRename(AudioFoleyEngine& foley);

    bool isOpen_{false};
    bool manageMode_{false};
    bool creatingNew_{false};
    bool isForkDefault_{false};
    std::string activePresetId_;
    std::string defaultNewName_;

    // Inline create/rename text editing state
    std::string createName_;
    std::string renamingPresetId_;
    std::string renameText_;
    TextEditState textEdit_{};
    std::string confirmDeleteId_;

    PendingAction pendingAction_{};
    bool scrollToActivePending_{false};

    // Layout bounds updated during render
    float dialogX_{0.0f}, dialogY_{0.0f}, dialogW_{420.0f}, dialogH_{320.0f};
    float createBarY_{0.0f};
    float createSaveX_{0.0f}, createSaveY_{0.0f}, createSaveW_{0.0f}, createSaveH_{0.0f};
    float createCancelX_{0.0f}, createCancelY_{0.0f}, createCancelW_{0.0f}, createCancelH_{0.0f};
    float listX_{0.0f}, listY_{0.0f}, listW_{396.0f}, listH_{200.0f};
    float sbTrackY_{0.0f}, sbTrackH_{180.0f}, sbThumbH_{24.0f};
    float manageBtnX_{0.0f}, manageBtnY_{0.0f}, manageBtnW_{0.0f}, manageBtnH_{0.0f};
    float newBtnX_{0.0f}, newBtnY_{0.0f}, newBtnW_{0.0f}, newBtnH_{0.0f};
    float doneBtnX_{0.0f}, doneBtnY_{0.0f}, doneBtnW_{0.0f}, doneBtnH_{0.0f};

    // In-engine QWERTY text entry keypad (active while creating/renaming; auto-shown on mobile, toggleable on desktop)
    OnscreenKeypad keypad_;
    bool keypadVisible_{false};
    bool keypadUserToggled_{false};
    bool isMobileLayout_{false};
    float keypadToggleX_{0.0f}, keypadToggleY_{0.0f}, keypadToggleW_{0.0f}, keypadToggleH_{0.0f};
    float keypadX_{0.0f}, keypadY_{0.0f}, keypadW_{0.0f}, keypadH_{0.0f};

    KineticScroller scroller_{};
    bool draggingScrollbar_{false};
    int pressedRow_{-1};
    float pressMouseX_{0.0f};
    float pressMouseY_{0.0f};
    float caretTime_{0.0f};
};

} // namespace solengine

#endif // SOLENGINE_PRESET_MANAGER_DIALOG_HPP
