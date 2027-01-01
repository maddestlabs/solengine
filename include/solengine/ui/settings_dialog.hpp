#ifndef SOLENGINE_SETTINGS_DIALOG_HPP
#define SOLENGINE_SETTINGS_DIALOG_HPP

#include "solengine/settings_manager.hpp"
#include "solengine/ui/option_list_dialog.hpp"
#include "solengine/ui/preset_manager_dialog.hpp"
#include "solengine/ui/kinetic_scroller.hpp"
#include "eatsbits/ui/batch_renderer_2d.hpp"
#include <functional>
#include <string>
#include <vector>

namespace solengine {

class SolitaireBoard;
class AudioFoleyEngine;
struct ThemePalette;

/**
 * General-purpose responsive modal dialog overlay with backdrop darkening,
 * tabbed settings navigation, seed editing/randomization, deck & theme customizer,
 * and audio controls. Leans into SolEngine's SVG icon system.
 */
class SettingsDialog {
public:
    SettingsDialog();
    ~SettingsDialog() = default;

    void open(const std::string& activeGameId = "", const std::string& activeGameName = "");
    void close();
    void syncFromSavedSettings();
    void update(float dt) noexcept;
    [[nodiscard]] bool isOpen() const noexcept { return isOpen_; }
    [[nodiscard]] bool isVisible() const noexcept { return isOpen_ || openAnim_ > 0.001f; }
    [[nodiscard]] bool isPeekingPostFx() const noexcept { return peekingPostFx_; }
    [[nodiscard]] bool isSceneLiveDragging() const noexcept;
    void setLowCapabilityHardware(bool lowCap) noexcept { lowCapabilityHardware_ = lowCap; }
    [[nodiscard]] const AppSettings& previewSettings() const noexcept { return tempSettings_; }

    void render(
        eatsbits::ui::BatchRenderer2D& r,
        float screenW,
        float screenH,
        float mouseX,
        float mouseY,
        const ThemePalette& pal,
        float timeSec = 0.0f
    );

    // Input routing (returns true if event was absorbed by the modal)
    bool handleMouseButton(
        int button,
        int action,
        float mouseX,
        float mouseY,
        SolitaireBoard& board,
        AudioFoleyEngine& foley
    );

    bool handleMouseMove(
        float mouseX,
        float mouseY,
        SolitaireBoard& board,
        AudioFoleyEngine& foley
    );

    bool handleKey(
        int key,
        int action,
        int mods,
        SolitaireBoard& board,
        AudioFoleyEngine& foley
    );

    bool handleChar(unsigned int codepoint);
    bool handleScroll(float yoffset);

    std::function<void()> onSettingsChanged;
    std::function<void(float newUiScale)> onUiScaleChanged;
    std::function<void(const AppSettings&)> onPreviewDeck;
    std::function<void(const std::string& presetId, bool perGameScope, const std::string& activeGameId)> onApplyPreset;
    std::function<void()> onOpenGameBrowser;
    std::function<void()> onOpenSeedDialog;
    std::function<void()> onOpenStatsDialog;
    std::function<void()> onOpenGistImport;
    std::function<void(const std::string& gameId)> onSelectFavoriteGame;
    std::function<void(const std::string& victoryAnimId)> onPreviewVictory;

private:
    void randomizeSeed();
    void applyLivePreview(SolitaireBoard& board, AudioFoleyEngine& foley, const AppSettings& s, bool updatePreviewCard = true);
    void revertLiveState(SolitaireBoard& board, AudioFoleyEngine& foley);
    void commitSettings();
    void openOptionPicker(
        std::string title,
        std::vector<OptionListItem> items,
        int selectedIndex,
        std::function<void(int, SolitaireBoard&, AudioFoleyEngine&)> onApply
    );
    void openMultiOptionPicker(
        std::string title,
        std::vector<OptionListItem> items,
        std::vector<bool> checked,
        int activeHighlightIndex,
        std::function<void(const std::vector<bool>&, SolitaireBoard&, AudioFoleyEngine&)> onApply
    );
    [[nodiscard]] std::string suggestedNewPresetName(bool& outIsFork) const;
    void handlePresetManagerAction(SolitaireBoard& board, AudioFoleyEngine& foley);

    bool isOpen_{false};
    float openAnim_{0.0f};
    bool livePreviewDirty_{false};
    int currentTab_{0}; // 0: Game, 1: Deck, 2: Scene, 3: Display, 4: Audio
    AutoPlayContext selectedAutoPlayCtx_{AutoPlayContext::ShowMe};
    std::string activeGameId_;
    std::string activeGameName_;
    std::string selectedPresetId_;
    bool perGameScope_{false};
    AppSettings tempSettings_{};
    std::string seedText_{"2026"};
    bool editingSeed_{false};
    bool showCustomBackDetails_{false};

    // Cached dialog bounds for hit testing
    float dialogX_{0.0f};
    float dialogY_{0.0f};
    float dialogW_{640.0f};
    float dialogH_{440.0f};

    // Slider dragging states
    bool draggingVolume_{false};
    bool draggingAmbienceVolume_{false};
    bool draggingMusicVolume_{false};
    bool draggingDeviation_{false};
    bool draggingPostFxIntensity_{false};
    bool peekingPostFx_{false};
    bool lowCapabilityHardware_{false};
    bool draggingDarkness_{false};
    bool draggingLightStrength_{false};
    bool draggingLightPad_{false};
    bool draggingLightHeight_{false};
    bool draggingGoboPad_{false};
    bool draggingGoboScale_{false};
    bool draggingGoboRotation_{false};
    bool draggingGoboSoftness_{false};
    bool draggingOverlayPad_{false};
    bool draggingOverlayOpacity_{false};
    bool draggingOverlayScale_{false};
    bool draggingOverlayRotation_{false};
    bool draggingOverlaySurfaceBlend_{false};
    bool draggingOverlayBlur_{false};
    bool draggingDustMotes_{false};
    bool draggingRainIntensity_{false};
    bool draggingSnowIntensity_{false};
    bool draggingLightWaver_{false};
    bool draggingLightWaverSpeed_{false};
    bool draggingLightFlicker_{false};
    bool draggingCloudOpacity_{false};
    bool draggingDragTrailSpeed_{false};
    float dragTrailTrackX_{0.0f}, dragTrailTrackY_{0.0f}, dragTrailTrackW_{280.0f}, dragTrailTrackH_{24.0f};
    float lightPadX_{0.0f}, lightPadY_{0.0f}, lightPadW_{200.0f}, lightPadH_{92.0f};
    float lightHeightTrackX_{0.0f}, lightHeightTrackY_{0.0f}, lightHeightTrackW_{200.0f}, lightHeightTrackH_{26.0f};
    float goboPadX_{0.0f}, goboPadY_{0.0f}, goboPadW_{200.0f}, goboPadH_{92.0f};
    float goboScaleTrackX_{0.0f}, goboScaleTrackY_{0.0f}, goboScaleTrackW_{200.0f}, goboScaleTrackH_{26.0f};
    float goboRotTrackX_{0.0f}, goboRotTrackY_{0.0f}, goboRotTrackW_{200.0f}, goboRotTrackH_{26.0f};
    float goboSoftTrackX_{0.0f}, goboSoftTrackY_{0.0f}, goboSoftTrackW_{280.0f}, goboSoftTrackH_{26.0f};
    float overlayPadX_{0.0f}, overlayPadY_{0.0f}, overlayPadW_{200.0f}, overlayPadH_{92.0f};
    float overlayOpacityTrackX_{0.0f}, overlayOpacityTrackY_{0.0f}, overlayOpacityTrackW_{200.0f}, overlayOpacityTrackH_{26.0f};
    float overlayScaleTrackX_{0.0f}, overlayScaleTrackY_{0.0f}, overlayScaleTrackW_{200.0f}, overlayScaleTrackH_{26.0f};
    float overlayRotTrackX_{0.0f}, overlayRotTrackY_{0.0f}, overlayRotTrackW_{200.0f}, overlayRotTrackH_{26.0f};
    float overlaySurfaceTrackX_{0.0f}, overlaySurfaceTrackY_{0.0f}, overlaySurfaceTrackW_{280.0f}, overlaySurfaceTrackH_{24.0f};
    float overlayBlurTrackX_{0.0f}, overlayBlurTrackY_{0.0f}, overlayBlurTrackW_{280.0f}, overlayBlurTrackH_{24.0f};
    float dustMotesTrackX_{0.0f}, dustMotesTrackY_{0.0f}, dustMotesTrackW_{280.0f}, dustMotesTrackH_{24.0f};
    float rainTrackX_{0.0f}, rainTrackY_{0.0f}, rainTrackW_{280.0f}, rainTrackH_{24.0f};
    float snowTrackX_{0.0f}, snowTrackY_{0.0f}, snowTrackW_{280.0f}, snowTrackH_{24.0f};
    float lightWaverTrackX_{0.0f}, lightWaverTrackY_{0.0f}, lightWaverTrackW_{280.0f}, lightWaverTrackH_{24.0f};
    float lightWaverSpeedTrackX_{0.0f}, lightWaverSpeedTrackY_{0.0f}, lightWaverSpeedTrackW_{280.0f}, lightWaverSpeedTrackH_{24.0f};
    float lightFlickerTrackX_{0.0f}, lightFlickerTrackY_{0.0f}, lightFlickerTrackW_{280.0f}, lightFlickerTrackH_{24.0f};
    float cloudOpacityTrackX_{0.0f}, cloudOpacityTrackY_{0.0f}, cloudOpacityTrackW_{280.0f}, cloudOpacityTrackH_{24.0f};
    float postFxTrackX_{0.0f};
    float postFxTrackY_{0.0f};
    float postFxTrackW_{280.0f};
    float postFxTrackH_{26.0f};
    float postFxAffectUiY_{0.0f};
    float volTrackX_{0.0f};
    float volTrackY_{0.0f};
    float volTrackW_{280.0f};
    float volTrackH_{26.0f};
    float ambVolTrackX_{0.0f};
    float ambVolTrackY_{0.0f};
    float ambVolTrackW_{220.0f};
    float ambVolTrackH_{26.0f};
    float musicVolTrackX_{0.0f};
    float musicVolTrackY_{0.0f};
    float musicVolTrackW_{220.0f};
    float musicVolTrackH_{26.0f};

    struct AmbLayerSliderRect {
        float x{0.0f};
        float y{0.0f};
        float w{0.0f};
        float h{0.0f};
        std::string layerId;
        float defaultLevel{1.0f};
    };
    std::vector<AmbLayerSliderRect> ambLayerTracks_;
    int draggingAmbLayerIdx_{-1};
    float ambResetMixX_{0.0f};
    float ambResetMixY_{0.0f};
    float ambResetMixW_{0.0f};
    float ambResetMixH_{0.0f};
    float musicStepperX_{0.0f}, musicStepperY_{0.0f}, musicStepperW_{0.0f}, musicStepperH_{0.0f};
    float musicModeBtnX_{0.0f}, musicModeBtnY_{0.0f}, musicModeBtnW_{0.0f}, musicModeBtnH_{0.0f};
    float musicPlaylistsBtnX_{0.0f}, musicPlaylistsBtnY_{0.0f}, musicPlaylistsBtnW_{0.0f}, musicPlaylistsBtnH_{0.0f};
    float musicTracksBtnX_{0.0f}, musicTracksBtnY_{0.0f}, musicTracksBtnW_{0.0f}, musicTracksBtnH_{0.0f};
    float voiceHintsBtnX_{0.0f}, voiceHintsBtnY_{0.0f}, voiceHintsBtnW_{0.0f}, voiceHintsBtnH_{0.0f};
    float devTrackX_{0.0f};
    float devTrackY_{0.0f};
    float devTrackW_{280.0f};
    float devTrackH_{26.0f};
    float darkTrackX_{0.0f};
    float darkTrackY_{0.0f};
    float darkTrackW_{280.0f};
    float darkTrackH_{26.0f};
    float lightStrTrackX_{0.0f};
    float lightStrTrackY_{0.0f};
    float lightStrTrackW_{280.0f};
    float lightStrTrackH_{26.0f};

    // Scrollable tab content state (kinetic iOS-style scrolling across tabs 0-3)
    KineticScroller contentScroller_{};
    float contentRectX_{0.0f};
    float contentRectY_{0.0f};
    float contentRectW_{0.0f};
    float contentRectH_{0.0f};
    bool draggingThemeScrollbar_{false};
    float themeSbTrackY_{0.0f};
    float themeSbTrackH_{0.0f};
    float themeSbThumbH_{20.0f};

    // Unified single-source-of-truth hitboxes (with mobile touch-target inflation)
    enum HitId : uint32_t {
        HitNone = 0,
        HitClose = 1,
        HitGistImport = 2,
        HitScaleDec = 3,
        HitScaleInc = 4,
        HitAdvGame = 10,
        HitAdvDeck = 11,
        HitAdvScene = 12,
        HitAdvDisplay = 13,
        HitAdvAudio = 14
    };
    struct UiHitBox {
        uint32_t id{HitNone};
        float x{0.0f}, y{0.0f}, w{0.0f}, h{0.0f};
        float padX{0.0f}, padY{0.0f};
        bool clipped{false};
        float clipX{0.0f}, clipY{0.0f}, clipW{0.0f}, clipH{0.0f};
        [[nodiscard]] bool hit(float px, float py) const noexcept {
            if (clipped && (px < clipX || px > clipX + clipW || py < clipY || py > clipY + clipH)) return false;
            return px >= x - padX && px <= x + w + padX && py >= y - padY && py <= y + h + padY;
        }
    };
    std::vector<UiHitBox> hitBoxes_;
    bool lastIsMobile_{false};

    // Progressive disclosure: collapsible Advanced drawers per tab (collapsed by default)
    bool advGameOpen_{false};
    bool advDeckOpen_{false};
    bool advSceneOpen_{false};
    bool advDisplayOpen_{false};
    bool advAudioOpen_{false};

    // Nested scrollable list picker for "< option >" steppers & multi-select playlists
    OptionListDialog optionPicker_;
    PresetManagerDialog presetManager_;
    std::function<void(int, SolitaireBoard&, AudioFoleyEngine&)> pendingOptionApply_;
    std::function<void(const std::vector<bool>&, SolitaireBoard&, AudioFoleyEngine&)> pendingMultiOptionApply_;
};

} // namespace solengine

#endif // SOLENGINE_SETTINGS_DIALOG_HPP

