#ifndef SOLENGINE_SETTINGS_MANAGER_HPP
#define SOLENGINE_SETTINGS_MANAGER_HPP

#include "solengine/solitaire_types.hpp"
#include "solengine/card_texture_cache.hpp"
#include "solengine/table_renderer.hpp"
#include "solengine/dynamic_light.hpp"
#include "solengine/audio_foley.hpp"
#include <string>
#include <cstdint>
#include <optional>
#include <unordered_map>

namespace solengine {

class SolitaireBoard;

enum class RenderResolutionMode : uint8_t {
    Auto = 0,       // Native on capable hardware, 720p on low-capability CPU/GPU
    Native = 1,     // Full swapchain resolution
    Res1080p = 2,   // Max 1920x1080 (aspect-preserving)
    Res720p = 3,    // Max 1280x720 (aspect-preserving)
    Res540p = 4,    // Max 960x540 (aspect-preserving)
    Pixel720p = 5,  // Crisp 1280x720 pixel-art mode (1x MSAA, sharp-bilinear upscale)
    Pixel360p = 6,  // Crisp 640x360 pixel-art mode (1x MSAA, sharp-bilinear upscale)
    Count
};

[[nodiscard]] inline bool isPixelArtResolution(RenderResolutionMode mode) noexcept {
    return mode == RenderResolutionMode::Pixel720p || mode == RenderResolutionMode::Pixel360p;
}

struct GameSceneProfile {
    std::optional<TableThemeId> tableTheme;
    std::optional<std::string> tableThemeSlug;
    std::optional<std::string> tableThemeOption;
    std::optional<TableTintPreset> tableTint;
    std::optional<std::string> postFxId;
    std::optional<std::string> postFxOption;
    std::optional<float> postFxIntensity;
    std::optional<bool> showTableMarkings;

    std::optional<DeckThemeId> deckTheme;
    std::optional<std::string> deckSlug;
    std::optional<uint32_t> lowPolySeed;
    std::optional<std::string> cardBackId;
    std::optional<CardWearLevel> cardWear;
    std::optional<CardStock> cardStock;
    std::optional<CardColorMode> cardColorMode;
    std::optional<CardCornerStyle> cardCorners;
    std::optional<float> cardDeviation;

    std::optional<LightingPreset> lightingPreset;
    std::optional<LightAngle> lightAngle;
    std::optional<ShadowGobo> shadowGobo;
    std::optional<float> lightWaver;
    std::optional<float> lightWaverSpeed;
    std::optional<float> lightFlicker;
    std::optional<float> goboSoftness;
    std::optional<float> cloudOpacity;
    std::optional<float> dustMotesIntensity;
    std::optional<float> rainIntensity;
    std::optional<float> sceneDarkness;
    std::optional<float> lightStrength;

    std::optional<std::string> soundPackId;
    std::optional<std::string> ambienceId;
    std::optional<float> ambienceVolume;
    std::optional<std::string> musicId;
    std::optional<float> musicVolume;
    std::optional<StockPosition> stockPosition;
    std::optional<bool> autoFinish;
    std::optional<VictoryAnimOverride> victoryAnimOverride;

    [[nodiscard]] bool empty() const noexcept;
};

struct ScenePreset {
    std::string id;
    std::string name;
    std::string description;
    std::string filePath;
    bool isBuiltin{false};
    bool hidden{false};
    GameSceneProfile profile;
};

struct AppSettings {
    GameVariant variant{GameVariant::KlondikeDraw1};
    TableThemeId tableTheme{TableThemeId::PastelTan};
    std::string tableThemeSlug{"pastel"};
    std::string tableThemeOption{"stone"}; // Active option id for current theme (e.g. "navy_blue", "cognac")
    std::unordered_map<std::string, std::string> tableThemeOptions; // Per-theme option preference cache
    std::string postFxId{"none"};
    std::string postFxOption;
    std::unordered_map<std::string, std::string> postFxOptions;
    float postFxIntensity{1.0f};
    bool postFxAffectUi{false};
    RenderResolutionMode renderResolution{RenderResolutionMode::Pixel360p};
    TableTintPreset tableTint{TableTintPreset::Auto};
    DeckThemeId deckTheme{DeckThemeId::SolPolyClassic};
    std::string deckSlug{"solpoly_classic"};
    std::string customDeckPath;
    uint32_t lowPolySeed{42};
    std::string cardBackId{"solpoly_classic"};
    GuiThemeStyle guiTheme{GuiThemeStyle::ClockworkEngine};
    CardWearLevel cardWear{CardWearLevel::Natural};
    CardStock cardStock{CardStock::SmoothParchment};
    CardColorMode cardColorMode{CardColorMode::None};
    CardCornerStyle cardCorners{CardCornerStyle::Round};
    float cardDeviation{0.50f}; // 0.0 = perfectly neat (0px, 0 deg), 0.25 = Subtle (+-2.5px, +-1.25 deg), 1.0 = maximum organic skew (+-10px, +-5 deg)
    float dragTrailSpeed{0.50f}; // 0.0 = dreamy wide snake trail, 0.5 = classic Hardwood Solitaire feel, 1.0 = snappy/tight follow
    ResponsiveLayoutMode layoutMode{ResponsiveLayoutMode::Auto};
    StockPosition stockPosition{StockPosition::Auto};
    MenuAnchor menuAnchor{MenuAnchor::BottomLeft};
    bool menuFlowVertical{false};
    MenuDisplayMode menuDisplayMode{MenuDisplayMode::Auto};
    ToolbarScale toolbarScale{ToolbarScale::Regular};
    float helpFontScale{1.0f}; // 0.85f to 1.35f scale for Help Sidebar text
    uint32_t toolbarItems{ToolbarItem_Default};
#if defined(__EMSCRIPTEN__)
    int aaMode{1}; // 1 = 1x (fast web/mobile default), 4 = 4x MSAA (high)
#else
    int aaMode{4}; // 4 = 4x MSAA (crisp vector text, hints & card edges on desktop), 1 = 1x (fast)
#endif
    bool rainRefractionPostFx{false}; // false = fast quad airborne rain (default), true = refractive PostFX pass
    bool preferLowPowerGpu{false}; // true = request integrated/low-power GPU adapter (takes effect on restart)
    LightingPreset lightingPreset{LightingPreset::GoldenHour}; // Light mood palette
    LightAngle lightAngle{LightAngle::TopLeft};
    ShadowGobo shadowGobo{ShadowGobo::WindowFrame};
    float lightWaver{0.50f};          // 0.0 = steady, 1.0 = max sway travel along X/arc
    float lightWaverSpeed{0.35f};     // 0.0 = very slow drift (0.05 Hz), 1.0 = brisk sway (0.45 Hz)
    float lightFlicker{0.0f};        // 0.0 = steady, 1.0 = dynamic candle/draft flicker
    float goboSoftness{0.45f};       // 0.05 = crisp mullions, 1.0 = soft diffused penumbra
    float cloudOpacity{0.0f};        // 0.0 = clear sky, 1.0 = full drifting cloud shadows beyond gobo
    float dustMotesIntensity{0.0f};   // 0.0 = off, up to 1.0 = sunlit floating dust
    float rainIntensity{0.0f};        // 0.0 = dry, up to 1.0 = heavy top-down rain & table ripples
    float sceneDarkness{0.22f}; // 0.0 = 0% darkening, 0.22 = 22% subtle atmospheric darkening, up to 0.85
    float lightStrength{1.20f}; // 0.0 = off, 1.20 = 120% warm overhead light pool, up to 2.00
    float masterVolume{0.85f};
    bool muted{false};
    ShuffleStyle shuffleStyle{ShuffleStyle::Soft};
    std::string soundPackId{"default"};
    std::string ambienceId{"off"};
    float ambienceVolume{0.55f};
    std::string musicId{"off"};
    float musicVolume{0.45f};
    std::vector<std::string> musicPlaylist;
    MusicPlayMode musicPlayMode{MusicPlayMode::LoopPlaylist};
    std::unordered_map<std::string, std::unordered_map<std::string, float>> ambienceLayerLevels;
    bool randomizeOnNewDeal{true};
    bool guaranteeSolvable{true};
    int statCardMode{0}; // 0 = Expanded, 1 = Collapsed Pill, 2 = Hidden
    uint32_t lastSeed{2026u};
    bool autoFinish{true};
    bool autoPlayFxEnabled{true};
    bool autoPlayFxOutline{true};
    bool autoPlayFxDim{true};
    bool autoPlayFxParticles{true};
    bool autoPlayFxZoomPan{true};
    bool autoPlayFxRuleNotes{true};
    bool showTableMarkings{true}; // true = guides/runes/wells, false = pure bare tabletop (cards only)
    VictoryAnimOverride victoryAnimOverride{VictoryAnimOverride::SpiralVortex};
    std::vector<std::string> favorites{
        "klondike_draw_1",
        "klondike_draw_3",
        "freecell",
        "spider_1_suit",
        "spider_4_suits",
        "golf",
        "spiderette",
        "yukon"
    };
    std::string defaultPresetId;
    std::vector<std::string> presetOrder;
    std::unordered_map<std::string, std::string> gamePresets;
    std::unordered_map<std::string, GameSceneProfile> gameProfiles;
    std::unordered_map<std::string, std::vector<std::string>> disabledLayoutFamilies;
};

class SettingsManager {
public:
    static SettingsManager& instance();

    bool load();
    bool save();

    [[nodiscard]] const AppSettings& settings() const noexcept { return settings_; }
    [[nodiscard]] AppSettings& settings() noexcept { return settings_; }

    [[nodiscard]] bool isFavorite(const std::string& gameId) const;
    void toggleFavorite(const std::string& gameId);

    [[nodiscard]] bool isLayoutFamilyEnabled(const std::string& gameId, const std::string& family) const;
    [[nodiscard]] int32_t enabledLayoutFamilyCount(const std::string& gameId, const std::vector<std::string>& allFamilies) const;
    [[nodiscard]] bool isLayoutFilterActive(const std::string& gameId, const std::vector<std::string>& allFamilies) const;
    bool setLayoutFamilyEnabled(const std::string& gameId, const std::string& family, bool enabled, const std::vector<std::string>& allFamilies);
    void enableAllLayoutFamilies(const std::string& gameId);
    void setOnlyLayoutFamily(const std::string& gameId, const std::string& family, const std::vector<std::string>& allFamilies);

    [[nodiscard]] bool hasGameProfile(const std::string& gameId) const;
    [[nodiscard]] const GameSceneProfile* getGameProfile(const std::string& gameId) const;
    void setGameProfile(const std::string& gameId, const GameSceneProfile& profile);
    void clearGameProfile(const std::string& gameId);
    [[nodiscard]] AppSettings resolveForGame(const std::string& gameId) const;
    [[nodiscard]] static GameSceneProfile diffFromGlobal(const AppSettings& global, const AppSettings& effective);
    [[nodiscard]] static GameSceneProfile extractSceneProfile(const AppSettings& s);
    static void applyProfileToSettings(const GameSceneProfile& p, AppSettings& out);

    void loadPresets(const std::string& presetsDir = "presets");
    void registerPreset(const ScenePreset& preset);
    [[nodiscard]] const std::vector<ScenePreset>& presets() const noexcept { return presets_; }
    [[nodiscard]] const ScenePreset* findPreset(const std::string& presetId) const;
    bool saveUserPreset(const std::string& name, const GameSceneProfile& profile, std::string& outPresetId);
    bool updateUserPreset(const std::string& presetId, const GameSceneProfile& profile);
    bool renameUserPreset(const std::string& presetId, const std::string& newName);
    bool deleteUserPreset(const std::string& presetId);
    bool movePreset(const std::string& presetId, int delta);
    void applyPresetOrder();
    [[nodiscard]] std::string activePresetForGame(const std::string& gameId) const;
    void setDefaultPreset(const std::string& presetId);
    void setGamePreset(const std::string& gameId, const std::string& presetId);
    [[nodiscard]] std::string getUserPresetsDir() const;

    void applyToGame(SolitaireBoard& board, AudioFoleyEngine& foley, bool applyTextures = true);
    void syncFromGame(const SolitaireBoard& board, const AudioFoleyEngine& foley);

    [[nodiscard]] std::string getSettingsFilePath() const;

private:
    SettingsManager() = default;
    AppSettings settings_{};
    std::vector<ScenePreset> presets_;
    std::vector<ScenePreset> hiddenPresets_;
};

} // namespace solengine

#endif // SOLENGINE_SETTINGS_MANAGER_HPP

