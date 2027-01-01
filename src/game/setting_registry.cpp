#include "solengine/setting_registry.hpp"
#include "solengine/i18n.hpp"
#include "solengine/victory_anim_registry.hpp"

#include "solengine/audio_foley.hpp"
#include "solengine/card_back.hpp"
#include "solengine/card_texture_cache.hpp"
#include "solengine/dynamic_light.hpp"
#include "solengine/postfx_system.hpp"
#include "solengine/procedural_background.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <iomanip>
#include <sstream>

namespace solengine {

namespace {

enum SId : uint16_t {
    S_AutoFinish = 0,
    S_GuaranteeSolvable,
    S_RandomizeDeal,
    S_VictoryAnim,
    S_LibraryClassicView,
    S_LibrarySortMode,
    S_DefaultPreset,

    S_Muted,
    S_FoleyVolume,
    S_ShuffleStyle,
    S_SoundPack,
    S_Ambience,
    S_AmbienceVolume,
    S_Music,
    S_MusicVolume,
    S_MusicPlayMode,
    S_VoiceHints,

    S_DeckId,
    S_CardBack,
    S_AnimateCardBacks,
    S_CardWear,
    S_CardStock,
    S_CardStyle,
    S_CardStyleOption,
    S_AnimateCardStyles,
    S_CardCorners,
    S_CardDeviation,
    S_DragTrailSpeed,
    S_LowPolySeed,

    S_TableTheme,
    S_TableThemeOption,
    S_TableTint,
    S_ShowTableMarkings,
    S_PostFx,
    S_PostFxOption,
    S_PostFxIntensity,
    S_PostFxAffectUi,
    S_LightingPreset,
    S_LightAngle,
    S_LightPosX,
    S_LightPosY,
    S_LightHeight,
    S_LightColor,
    S_LightMotion,
    S_LightModulation,
    S_LightWaver,
    S_LightWaverSpeed,
    S_LightFlicker,
    S_SceneDarkness,
    S_LightStrength,
    S_ShadowGobo,
    S_GoboSoftness,
    S_GoboOffsetX,
    S_GoboOffsetY,
    S_GoboScale,
    S_GoboRotation,
    S_OverlayPattern,
    S_OverlayFinish,
    S_OverlayOpacity,
    S_OverlayOffsetX,
    S_OverlayOffsetY,
    S_OverlayScale,
    S_OverlayRotation,
    S_OverlaySurfaceBlend,
    S_OverlayBlur,
    S_CloudOpacity,
    S_DustMotes,
    S_RainIntensity,
    S_SnowIntensity,

    S_RenderResolution,
    S_AaMode,
    S_PreferLowPowerGpu,
    S_LayoutMode,
    S_StockPosition,
    S_MenuAnchor,
    S_MenuFlowVertical,
    S_MenuDisplayMode,
    S_ToolbarScale,
    S_UiScale,
    S_Language,
    S_ShowHudTimer,
    S_ShowHudMovesScore,
    S_ShowHudSeed,
    S_AutoPauseOnUnfocus,
    S_HelpDrawerPortraitEdge,
    S_HelpDrawerLandscapeEdge,
    S_HelpDrawerSameOrientation,
    S_HelpDrawerAutoHide,
    S_ShowNewGameWalkthroughPrompt,
    S_StatCardMode,

    // Per-context Auto-Play profiles (4 contexts x 4 settings = 16)
    S_AutoPlayBase = 200
};

constexpr StaticSettingOption kOptLibrarySort[] = {
    {"name_asc",  "Name (A-Z)",      0},
    {"name_desc", "Name (Z-A)",      1},
    {"family",    "Family",          2},
    {"difficulty","Difficulty",      3},
    {"recent",    "Recently Played", 4},
    {"favorites", "Favorites First", 5}
};

constexpr StaticSettingOption kOptShuffleStyle[] = {
    {"soft", "Soft", static_cast<int>(ShuffleStyle::Soft)},
    {"loud", "Loud", static_cast<int>(ShuffleStyle::Loud)}
};

constexpr StaticSettingOption kOptMusicPlayMode[] = {
    {"loop_playlist",    "Loop Playlist",    static_cast<int>(MusicPlayMode::LoopPlaylist)},
    {"shuffle_playlist", "Shuffle Playlist", static_cast<int>(MusicPlayMode::ShufflePlaylist)},
    {"repeat_one",       "Repeat One",       static_cast<int>(MusicPlayMode::RepeatOne)}
};

constexpr StaticSettingOption kOptCardWear[] = {
    {"pristine", "Pristine", static_cast<int>(CardWearLevel::Pristine)},
    {"natural",  "Natural",  static_cast<int>(CardWearLevel::Natural)},
    {"played",   "Played",   static_cast<int>(CardWearLevel::Played)},
    {"vintage",  "Vintage",  static_cast<int>(CardWearLevel::Vintage)}
};

constexpr StaticSettingOption kOptCardStock[] = {
    {"none",             "None",             static_cast<int>(CardStock::None)},
    {"casino_linen",     "Casino Linen",     static_cast<int>(CardStock::CasinoLinen)},
    {"antique_laid",     "Antique Laid",     static_cast<int>(CardStock::AntiqueLaid)},
    {"cotton_rag",       "Cotton Rag",       static_cast<int>(CardStock::CottonRag)},
    {"smooth_parchment", "Smooth Parchment", static_cast<int>(CardStock::SmoothParchment)},
    {"plastic_gloss",    "Plastic Gloss",    static_cast<int>(CardStock::PlasticGloss)},
    {"gilded_foil",      "Gilded Foil",      static_cast<int>(CardStock::GildedFoil)},
    {"frosted_gold",     "Frosted Gold",     static_cast<int>(CardStock::FrostedGold)},
    {"obsidian_pvc",     "Obsidian PVC",     static_cast<int>(CardStock::ObsidianPVC)}
};

constexpr StaticSettingOption kOptCardCorners[] = {
    {"auto",    "Auto",    static_cast<int>(CardCornerStyle::Auto)},
    {"sharp",   "Sharp",   static_cast<int>(CardCornerStyle::Sharp)},
    {"vintage", "Vintage", static_cast<int>(CardCornerStyle::Vintage)},
    {"round",   "Round",   static_cast<int>(CardCornerStyle::Round)}
};

constexpr StaticSettingOption kOptTableTint[] = {
    {"auto",           "Auto (Theme Native)", static_cast<int>(TableTintPreset::Auto)},
    {"casino_green",   "Casino Green",        static_cast<int>(TableTintPreset::CasinoGreen)},
    {"bordeaux_wine",  "Bordeaux Wine",       static_cast<int>(TableTintPreset::BordeauxWine)},
    {"royal_sapphire", "Royal Sapphire",      static_cast<int>(TableTintPreset::RoyalSapphire)},
    {"charcoal_slate", "Charcoal Slate",      static_cast<int>(TableTintPreset::CharcoalSlate)},
    {"warm_honey",     "Warm Honey",          static_cast<int>(TableTintPreset::WarmHoney)},
    {"espresso_umber", "Espresso Umber",      static_cast<int>(TableTintPreset::EspressoUmber)},
    {"dusty_rose",     "Dusty Rose",          static_cast<int>(TableTintPreset::DustyRose)}
};

constexpr StaticSettingOption kOptLightingPreset[] = {
    {"gentle_chandelier", "Gentle Chandelier", static_cast<int>(LightingPreset::GentleChandelier)},
    {"candlelight",       "Candlelight",       static_cast<int>(LightingPreset::Candlelight)},
    {"haunted_manor",     "Haunted Manor",     static_cast<int>(LightingPreset::HauntedManor)},
    {"cyberpunk_neon",    "Cyberpunk Neon",    static_cast<int>(LightingPreset::CyberpunkNeon)},
    {"studio_steady",     "Studio Steady",     static_cast<int>(LightingPreset::StudioSteady)},
    {"morning_window",    "Morning Window",    static_cast<int>(LightingPreset::MorningWindow)},
    {"golden_hour",       "Golden Hour",       static_cast<int>(LightingPreset::GoldenHour)},
    {"evening",           "Evening",           static_cast<int>(LightingPreset::Evening)},
    {"dark_night",        "Dark Night",        static_cast<int>(LightingPreset::DarkNight)}
};

constexpr StaticSettingOption kOptLightAngle[] = {
    {"overhead",  "Overhead",  static_cast<int>(LightAngle::Overhead)},
    {"top_left",  "Top Left",  static_cast<int>(LightAngle::TopLeft)},
    {"top_right", "Top Right", static_cast<int>(LightAngle::TopRight)},
    {"low_left",  "Low Left",  static_cast<int>(LightAngle::LowLeft)},
    {"custom",    "Custom",    static_cast<int>(LightAngle::Custom)}
};

constexpr StaticSettingOption kOptLightMotion[] = {
    {"pendulum", "Pendulum Sway",  0},
    {"orbit",    "Orbit",          1},
    {"wander",   "Organic Wander", 2},
    {"sweep",    "Overhead Sweep", 3}
};

constexpr StaticSettingOption kOptLightModulation[] = {
    {"flicker",     "Flicker",     0},
    {"pulse",       "Pulse",       1},
    {"blink",       "Blink",       2},
    {"neon_glitch", "Neon Glitch", 3}
};

constexpr StaticSettingOption kOptShadowGobo[] = {
    {"none",                "None",                static_cast<int>(ShadowGobo::None)},
    {"window_frame",        "Window Frame",        static_cast<int>(ShadowGobo::WindowFrame)},
    {"venetian_blinds",     "Venetian Blinds",     static_cast<int>(ShadowGobo::VenetianBlinds)},
    {"tree_canopy",         "Tree Canopy",         static_cast<int>(ShadowGobo::TreeCanopy)},
    {"dungeon_grate",       "Dungeon Grate",       static_cast<int>(ShadowGobo::DungeonGrate)},
    {"palm_fronds",         "Palm Fronds",         static_cast<int>(ShadowGobo::PalmFronds)},
    {"rain_on_glass",       "Rain on Glass",       static_cast<int>(ShadowGobo::RainOnGlass)},
    {"ceiling_fan",         "Ceiling Fan",         static_cast<int>(ShadowGobo::CeilingFan)},
    {"water_caustics",      "Water Caustics",      static_cast<int>(ShadowGobo::WaterCaustics)},
    {"trellis_lattice",     "Trellis Lattice",     static_cast<int>(ShadowGobo::TrellisLattice)},
    {"sheer_curtain",       "Sheer Curtain",       static_cast<int>(ShadowGobo::SheerCurtain)},
    {"hanging_lamp",        "Hanging Lamp",        static_cast<int>(ShadowGobo::HangingLamp)},
    {"cathedral_rose",      "Cathedral Rose",      static_cast<int>(ShadowGobo::CathedralRose)},
    {"train_window",        "Train Window",        static_cast<int>(ShadowGobo::TrainWindow)},
    {"neon_atelier_window", "Neon Atelier Window", static_cast<int>(ShadowGobo::NeonAtelierWindow)},
    {"transit_gantry",      "Transit Gantry",      static_cast<int>(ShadowGobo::TransitGantry)}
};

constexpr StaticSettingOption kOptOverlayPattern[] = {
    {"off",                 "Off",                 0},
    {"clockwork_orrery",    "Clockwork Orrery",    1},
    {"living_clockwork",    "Living Clockwork",    2},
    {"celestial_astrolabe", "Celestial Astrolabe", 3},
    {"corner_gear_train",   "Corner Gear Train",   4},
    {"steampunk_clock",     "Steampunk Clock",     5}
};

constexpr StaticSettingOption kOptOverlayFinish[] = {
    {"auto",            "Auto Contrast",   0},
    {"brass_foil",      "Brass Foil",      1},
    {"burnished_copper","Burnished Copper",2},
    {"silver_etch",     "Silver Etch",     3},
    {"chalk_blueprint", "Chalk Blueprint", 4},
    {"sepia_ink",       "Sepia Ink",       5}
};

constexpr StaticSettingOption kOptRenderRes[] = {
    {"auto",       "Auto",           static_cast<int>(RenderResolutionMode::Auto)},
    {"native",     "Native",         static_cast<int>(RenderResolutionMode::Native)},
    {"1080p",      "1080p",          static_cast<int>(RenderResolutionMode::Res1080p)},
    {"720p",       "720p",           static_cast<int>(RenderResolutionMode::Res720p)},
    {"540p",       "540p",           static_cast<int>(RenderResolutionMode::Res540p)},
    {"pixel_720p", "Pixel Art 720p", static_cast<int>(RenderResolutionMode::Pixel720p)},
    {"pixel_360p", "Pixel Art 360p", static_cast<int>(RenderResolutionMode::Pixel360p)}
};

constexpr StaticSettingOption kOptAaMode[] = {
    {"1x", "1x (Off)", 1},
    {"4x", "4x MSAA",  4}
};

constexpr StaticSettingOption kOptLayoutMode[] = {
    {"auto",    "Auto",             static_cast<int>(ResponsiveLayoutMode::Auto)},
    {"desktop", "Desktop Standard", static_cast<int>(ResponsiveLayoutMode::DesktopStandard)},
    {"mobile",  "Mobile Compact",   static_cast<int>(ResponsiveLayoutMode::MobileCompact)}
};

constexpr StaticSettingOption kOptStockPos[] = {
    {"auto",         "Auto",         static_cast<int>(StockPosition::Auto)},
    {"top_left",     "Top-Left",     static_cast<int>(StockPosition::TopLeft)},
    {"bottom_right", "Bottom-Right", static_cast<int>(StockPosition::BottomRight)},
    {"bottom_left",  "Bottom-Left",  static_cast<int>(StockPosition::BottomLeft)}
};

constexpr StaticSettingOption kOptMenuAnchor[] = {
    {"bottom_left",  "Bottom-Left",  static_cast<int>(MenuAnchor::BottomLeft)},
    {"bottom_right", "Bottom-Right", static_cast<int>(MenuAnchor::BottomRight)},
    {"top_left",     "Top-Left",     static_cast<int>(MenuAnchor::TopLeft)},
    {"top_right",    "Top-Right",    static_cast<int>(MenuAnchor::TopRight)}
};

constexpr StaticSettingOption kOptHelpDrawerEdge[] = {
    {"left",   "Left",   static_cast<int>(HelpDrawerEdge::Left)},
    {"right",  "Right",  static_cast<int>(HelpDrawerEdge::Right)},
    {"top",    "Top",    static_cast<int>(HelpDrawerEdge::Top)},
    {"bottom", "Bottom", static_cast<int>(HelpDrawerEdge::Bottom)}
};

constexpr StaticSettingOption kOptShowMeAlertMode[] = {
    {"unplayed",   "Unplayed Games", static_cast<int>(ShowMeAlertMode::UnplayedOnly)},
    {"every_game", "Every New Game", static_cast<int>(ShowMeAlertMode::EveryGame)},
    {"never",      "Never",          static_cast<int>(ShowMeAlertMode::Never)}
};

constexpr StaticSettingOption kOptMenuDisplay[] = {
    {"auto",          "Auto",        static_cast<int>(MenuDisplayMode::Auto)},
    {"icon_and_text", "Icon + Text", static_cast<int>(MenuDisplayMode::IconAndText)},
    {"icon_only",     "Icon Only",   static_cast<int>(MenuDisplayMode::IconOnly)}
};

constexpr StaticSettingOption kOptToolbarScale[] = {
    {"compact", "Compact", static_cast<int>(ToolbarScale::Compact)},
    {"regular", "Regular", static_cast<int>(ToolbarScale::Regular)},
    {"large",   "Large",   static_cast<int>(ToolbarScale::Large)}
};

constexpr StaticSettingOption kOptLanguage[] = {
    {"auto",   "Auto (System)",     0},
    {"en",     "English",           1},
    {"es",     "Español",           2},
    {"fr",     "Français",          3},
    {"de",     "Deutsch",           4},
    {"pt",     "Português",         5},
    {"it",     "Italiano",          6},
    {"pl",     "Polski",            7},
    {"ru",     "Русский",           8},
    {"pseudo", "[Psêûdö Test]",     9}
};

constexpr StaticSettingOption kOptStatCards[] = {
    {"expanded", "Expanded",     0},
    {"compact",  "Compact Pill", 1},
    {"hidden",   "Hidden",       2}
};

constexpr StaticSettingOption kOptAutoPlaySpeed[] = {
    {"normal",  "1x Normal",   static_cast<int>(AutoPlaySpeed::Normal)},
    {"fast",    "2x Fast",     static_cast<int>(AutoPlaySpeed::Fast)},
    {"hyper",   "4x Hyper",    static_cast<int>(AutoPlaySpeed::Hyper)},
    {"cascade", "MAX Cascade", static_cast<int>(AutoPlaySpeed::Cascade)}
};

#define OPT_ARR(arr) (arr), (sizeof(arr) / sizeof((arr)[0]))
#define NO_OPTS nullptr, 0

constexpr SettingDescriptor kDescriptors[] = {
    // --- GAME / GAMEPLAY ---
    {S_AutoFinish, "game.auto_finish", "auto_finish autofinish",
     "Toggle Auto-Finish", "Automatically move safe cards to foundations and finish won hands", "autocomplete automove cascade finish game",
     SettingCategory::Game, CommandCategory::Settings, SettingType::Bool, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0, 1, 1, false, "", NO_OPTS},
    {S_GuaranteeSolvable, "game.guarantee_solvable", "guarantee_solvable solvable",
     "Toggle Guaranteed Solvable Deals", "Ensure new deals are verified winnable", "solvable winnable solver deal",
     SettingCategory::Game, CommandCategory::Settings, SettingType::Bool, SettingSideEffect::None, SettingDynamicCatalog::None,
     0, 1, 1, false, "", NO_OPTS},
    {S_RandomizeDeal, "game.randomize_on_new_deal", "randomize_on_new_deal randomize_deal",
     "Toggle Randomize on New Deal", "Generate a fresh random seed on each new deal", "random seed deal shuffle",
     SettingCategory::Game, CommandCategory::Settings, SettingType::Bool, SettingSideEffect::None, SettingDynamicCatalog::None,
     0, 1, 1, false, "", NO_OPTS},
    {S_VictoryAnim, "game.victory_anim", "victory_anim victory_animation victory",
     "Victory Animation", "Card celebration animation when winning a hand", "win celebration fireworks bounce vortex orbit motion",
     SettingCategory::Game, CommandCategory::Settings, SettingType::String, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::VictoryAnims,
     0, 0, 1, false, "", NO_OPTS},
    {S_LibraryClassicView, "game.library_classic_view", "library_classic_view classic_library",
     "Toggle Library Classic Showcase View", "Switch Game Library between Classic showcase and Full list", "library browser classic view",
     SettingCategory::Game, CommandCategory::Settings, SettingType::Bool, SettingSideEffect::None, SettingDynamicCatalog::None,
     0, 1, 1, false, "", NO_OPTS},
    {S_LibrarySortMode, "game.library_sort_mode", "library_sort_mode library_sort",
     "Game Library Sort Order", "Sort order for the Game Library catalog", "sort library browser order",
     SettingCategory::Game, CommandCategory::Settings, SettingType::String, SettingSideEffect::None, SettingDynamicCatalog::None,
     0, 0, 1, false, "", OPT_ARR(kOptLibrarySort)},
    {S_DefaultPreset, "game.default_preset", "default_preset preset",
     "Default Scene Preset", "Select the global default visual and audio scene preset", "preset scene theme look default",
     SettingCategory::Game, CommandCategory::Appearance, SettingType::String, SettingSideEffect::ApplyTextures, SettingDynamicCatalog::Presets,
     0, 0, 1, false, "", NO_OPTS},

    // --- AUDIO ---
    {S_Muted, "audio.muted", "muted mute",
     "Mute Audio", "Mute or unmute all SolEngine sound effects, ambience, and music", "mute silent sound audio accessibility quiet",
     SettingCategory::Audio, CommandCategory::Settings, SettingType::Bool, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0, 1, 1, false, "", NO_OPTS},
    {S_FoleyVolume, "audio.foley_volume", "foley_volume sfx_volume volume",
     "Foley / SFX Volume", "Card deal, snap, and shuffle sound effects volume", "audio sound volume sfx foley cards",
     SettingCategory::Audio, CommandCategory::Settings, SettingType::Float, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0.0, 1.0, 0.25, true, "%", NO_OPTS},
    {S_ShuffleStyle, "audio.shuffle_style", "shuffle_style shuffle",
     "Shuffle Sound Style", "Soft gentle brush or loud energetic riffle shuffle", "audio shuffle sound soft loud riffle",
     SettingCategory::Audio, CommandCategory::Settings, SettingType::Enum, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0, 1, 1, false, "", OPT_ARR(kOptShuffleStyle)},
    {S_SoundPack, "audio.sound_pack", "sound_pack sound",
     "Sound Pack", "Select procedural foley sound pack", "audio foley sfx sound pack",
     SettingCategory::Audio, CommandCategory::Settings, SettingType::String, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::SoundPacks,
     0, 0, 1, false, "", NO_OPTS},
    {S_Ambience, "audio.ambience", "ambience ambience_id",
     "Ambience Environment", "Select procedural background soundscape", "audio ambience rain fireplace cafe tavern soundscape",
     SettingCategory::Audio, CommandCategory::Settings, SettingType::String, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::Ambiences,
     0, 0, 1, false, "", NO_OPTS},
    {S_AmbienceVolume, "audio.ambience_volume", "ambience_volume",
     "Ambience Volume", "Background soundscape volume", "audio ambience volume background",
     SettingCategory::Audio, CommandCategory::Settings, SettingType::Float, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0.0, 1.0, 0.25, true, "%", NO_OPTS},
    {S_Music, "audio.music", "music music_id",
     "Music Track", "Select tracker music track or Off", "audio music song tracker soundtrack",
     SettingCategory::Audio, CommandCategory::Settings, SettingType::String, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::MusicTracks,
     0, 0, 1, false, "", NO_OPTS},
    {S_MusicVolume, "audio.music_volume", "music_volume",
     "Music Volume", "Background music volume", "audio music volume soundtrack",
     SettingCategory::Audio, CommandCategory::Settings, SettingType::Float, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0.0, 1.0, 0.25, true, "%", NO_OPTS},
    {S_MusicPlayMode, "audio.music_play_mode", "music_play_mode music_mode",
     "Music Play Mode", "Loop playlist, shuffle playlist, or repeat current track", "audio music loop shuffle repeat playlist",
     SettingCategory::Audio, CommandCategory::Settings, SettingType::Enum, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0, 2, 1, false, "", OPT_ARR(kOptMusicPlayMode)},
    {S_VoiceHints, "audio.voice_hints", "voice_hints tts narration voice",
     "Show Me Voice Narration", "Speak Show Me walkthrough hints aloud offline (English)", "audio tts voice narration speech show me hints accessibility",
     SettingCategory::Audio, CommandCategory::Settings, SettingType::Bool, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0, 1, 1, false, "", NO_OPTS},

    // --- DECK & CARDS ---
    {S_DeckId, "deck.id", "deck deck_slug",
     "Card Deck", "Select active playing card face deck", "cards faces deck art style",
     SettingCategory::Deck, CommandCategory::Appearance, SettingType::String, SettingSideEffect::ApplyTextures, SettingDynamicCatalog::Decks,
     0, 0, 1, false, "", NO_OPTS},
    {S_CardBack, "deck.card_back", "card_back back",
     "Card Back", "Select playing card back design", "card back design pattern reverse",
     SettingCategory::Deck, CommandCategory::Appearance, SettingType::String, SettingSideEffect::ApplyTextures, SettingDynamicCatalog::CardBacks,
     0, 0, 1, false, "", NO_OPTS},
    {S_AnimateCardBacks, "deck.animate_card_backs", "animate_card_backs",
     "Toggle Animated Card Backs", "Enable live GPU animation on supported card backs", "card back animate motion reduced motion accessibility",
     SettingCategory::Accessibility, CommandCategory::Appearance, SettingType::Bool, SettingSideEffect::ApplyTextures, SettingDynamicCatalog::None,
     0, 1, 1, false, "", NO_OPTS},
    {S_CardWear, "deck.card_wear", "card_wear wear",
     "Card Wear Level", "Adjust card aging and surface patina", "cards wear aging vintage pristine patina",
     SettingCategory::Deck, CommandCategory::Appearance, SettingType::Enum, SettingSideEffect::ApplyTextures, SettingDynamicCatalog::None,
     0, 3, 1, false, "", OPT_ARR(kOptCardWear)},
    {S_CardStock, "deck.card_stock", "card_stock stock_paper",
     "Card Paper Stock", "Switch card paper material and tint", "cards stock paper parchment linen foil plastic",
     SettingCategory::Deck, CommandCategory::Appearance, SettingType::Enum, SettingSideEffect::ApplyTextures, SettingDynamicCatalog::None,
     0, 8, 1, false, "", OPT_ARR(kOptCardStock)},
    {S_CardStyle, "deck.card_style", "card_style card_style_id",
     "Card Face Style / Color Mode", "Select card face shader style (Four-Color, High Contrast, Colorblind-Safe)", "card style colorblind four color high contrast dark invert noir sepia accessibility",
     SettingCategory::Accessibility, CommandCategory::Appearance, SettingType::String, SettingSideEffect::ApplyTextures, SettingDynamicCatalog::CardStyles,
     0, 0, 1, false, "", NO_OPTS},
    {S_CardStyleOption, "deck.card_style_option", "card_style_option",
     "Card Style Option", "Select sub-option for active card style (four_color, colorblind_safe, high_contrast)", "card style option four color colorblind high contrast dark invert noir accessibility",
     SettingCategory::Accessibility, CommandCategory::Appearance, SettingType::String, SettingSideEffect::ApplyTextures, SettingDynamicCatalog::CardStyleOptions,
     0, 0, 1, false, "", NO_OPTS},
    {S_AnimateCardStyles, "deck.animate_card_styles", "animate_card_styles",
     "Toggle Animated Card Styles", "Enable live GPU animation on supported card face styles", "card style animate motion reduced motion accessibility",
     SettingCategory::Accessibility, CommandCategory::Appearance, SettingType::Bool, SettingSideEffect::ApplyTextures, SettingDynamicCatalog::None,
     0, 1, 1, false, "", NO_OPTS},
    {S_CardCorners, "deck.card_corners", "card_corners corners",
     "Card Corner Style", "Switch between Auto, Sharp, Vintage, and Round card corners", "cards corners rounded sharp vintage",
     SettingCategory::Deck, CommandCategory::Appearance, SettingType::Enum, SettingSideEffect::ApplyTextures, SettingDynamicCatalog::None,
     0, 3, 1, false, "", OPT_ARR(kOptCardCorners)},
    {S_CardDeviation, "deck.card_deviation", "card_deviation jitter skew",
     "Card Placement Jitter", "Organic random offset and tilt applied to dealt cards", "cards jitter deviation skew messy neat straight",
     SettingCategory::Deck, CommandCategory::Appearance, SettingType::Float, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0.0, 1.0, 0.25, true, "%", NO_OPTS},
    {S_DragTrailSpeed, "deck.drag_trail_speed", "drag_trail_speed drag_speed",
     "Card Drag Trail Speed", "Controls stack follow snappiness when dragging cards (0% dreamy, 100% tight)", "drag trail snake follow speed motion accessibility",
     SettingCategory::Accessibility, CommandCategory::Settings, SettingType::Float, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0.0, 1.0, 0.25, true, "%", NO_OPTS},
    {S_LowPolySeed, "deck.low_poly_seed", "low_poly_seed",
     "Procedural Deck Seed", "Randomization seed for procedural low-poly decks and card backs", "seed lowpoly procedural deck",
     SettingCategory::Deck, CommandCategory::Appearance, SettingType::Int, SettingSideEffect::ApplyTextures, SettingDynamicCatalog::None,
     1.0, 999999.0, 1.0, false, "", NO_OPTS},

    // --- SCENE ---
    {S_TableTheme, "scene.table_theme", "table_theme theme",
     "Table Theme", "Select procedural tabletop surface theme", "table felt wood leather fabric surface background theme",
     SettingCategory::Scene, CommandCategory::Appearance, SettingType::String, SettingSideEffect::ApplyTextures, SettingDynamicCatalog::Themes,
     0, 0, 1, false, "", NO_OPTS},
    {S_TableThemeOption, "scene.table_theme_option", "table_theme_option theme_option",
     "Table Theme Option", "Select color or material variant for the active table theme", "table theme option color variant wash",
     SettingCategory::Scene, CommandCategory::Appearance, SettingType::String, SettingSideEffect::ApplyTextures, SettingDynamicCatalog::ThemeOptions,
     0, 0, 1, false, "", NO_OPTS},
    {S_TableTint, "scene.table_tint", "table_tint tint",
     "Table Color Tint", "Apply a color wash tint over the tabletop surface", "table tint color felt green wine sapphire charcoal",
     SettingCategory::Scene, CommandCategory::Appearance, SettingType::Enum, SettingSideEffect::ApplyTextures, SettingDynamicCatalog::None,
     0, 7, 1, false, "", OPT_ARR(kOptTableTint)},
    {S_ShowTableMarkings, "scene.show_table_markings", "show_table_markings table_markings markings",
     "Toggle Table Markings", "Show or hide pile outlines, runes, and felt markings", "outlines guides felt borders markings",
     SettingCategory::Scene, CommandCategory::Settings, SettingType::Bool, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0, 1, 1, false, "", NO_OPTS},
    {S_PostFx, "scene.postfx", "postfx postfx_id",
     "Post-Processing Filter", "Select full-screen post-processing shader effect", "postfx shader filter crt filmic bloom vignette",
     SettingCategory::Scene, CommandCategory::Appearance, SettingType::String, SettingSideEffect::ApplyTextures, SettingDynamicCatalog::PostFx,
     0, 0, 1, false, "", NO_OPTS},
    {S_PostFxOption, "scene.postfx_option", "postfx_option",
     "PostFX Option", "Select sub-option for the active post-processing filter", "postfx option palette filter",
     SettingCategory::Scene, CommandCategory::Appearance, SettingType::String, SettingSideEffect::ApplyTextures, SettingDynamicCatalog::PostFxOptions,
     0, 0, 1, false, "", NO_OPTS},
    {S_PostFxIntensity, "scene.postfx_intensity", "postfx_intensity",
     "PostFX Intensity", "Blend strength of the active post-processing shader", "postfx intensity strength filter",
     SettingCategory::Scene, CommandCategory::Appearance, SettingType::Float, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0.0, 1.0, 0.25, true, "%", NO_OPTS},
    {S_PostFxAffectUi, "scene.postfx_affect_ui", "postfx_affect_ui",
     "Toggle PostFX on UI", "Apply post-processing filter over menus and dialogs as well as the table", "postfx ui hud filter accessibility readability",
     SettingCategory::Accessibility, CommandCategory::Settings, SettingType::Bool, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0, 1, 1, false, "", NO_OPTS},
    {S_LightingPreset, "scene.lighting_preset", "lighting_preset lighting",
     "Lighting Mood Preset", "Switch environmental tabletop lighting palette", "lighting lamp shadow mood chandelier candlelight golden hour",
     SettingCategory::Scene, CommandCategory::Appearance, SettingType::Enum, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0, 8, 1, false, "", OPT_ARR(kOptLightingPreset)},
    {S_LightAngle, "scene.light_angle", "light_angle",
     "Light Angle", "Primary overhead or directional light source placement", "light angle direction position overhead",
     SettingCategory::Scene, CommandCategory::Appearance, SettingType::Enum, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0, 4, 1, false, "", OPT_ARR(kOptLightAngle)},
    {S_LightPosX, "scene.light_pos_x", "light_pos_x",
     "Light Position X", "Horizontal light source position (-0.40 to 1.40)", "light position x",
     SettingCategory::Scene, CommandCategory::Appearance, SettingType::Float, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     -0.40, 1.40, 0.20, false, "", NO_OPTS},
    {S_LightPosY, "scene.light_pos_y", "light_pos_y",
     "Light Position Y", "Vertical light source position (-0.40 to 1.40)", "light position y",
     SettingCategory::Scene, CommandCategory::Appearance, SettingType::Float, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     -0.40, 1.40, 0.20, false, "", NO_OPTS},
    {S_LightHeight, "scene.light_height", "light_height",
     "Light Elevation Height", "Height of light source above table (160 to 700 px)", "light height elevation z",
     SettingCategory::Scene, CommandCategory::Appearance, SettingType::Float, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     160.0, 700.0, 90.0, false, "px", NO_OPTS},
    {S_LightColor, "scene.light_color", "light_color light_color_preset",
     "Light Color Gel", "Override light color temperature or theatrical gel (0 = From Mood)", "light color gel tint",
     SettingCategory::Scene, CommandCategory::Appearance, SettingType::Int, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0.0, 10.0, 1.0, false, "", NO_OPTS},
    {S_LightMotion, "scene.light_motion", "light_motion light_motion_mode",
     "Light Motion Pattern", "Movement style for swaying light source", "light motion sway orbit wander sweep",
     SettingCategory::Scene, CommandCategory::Appearance, SettingType::Enum, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0, 3, 1, false, "", OPT_ARR(kOptLightMotion)},
    {S_LightModulation, "scene.light_modulation", "light_modulation light_modulation_mode",
     "Light Modulation Mode", "Intensity modulation style when flicker is enabled", "light modulation flicker pulse blink neon",
     SettingCategory::Scene, CommandCategory::Appearance, SettingType::Enum, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0, 3, 1, false, "", OPT_ARR(kOptLightModulation)},
    {S_LightWaver, "scene.light_waver", "light_waver waver",
     "Light Sway / Waver Amount", "How far the overhead light sways across the table (0% = steady)", "light waver sway motion reduced motion accessibility",
     SettingCategory::Accessibility, CommandCategory::Appearance, SettingType::Float, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0.0, 1.0, 0.25, true, "%", NO_OPTS},
    {S_LightWaverSpeed, "scene.light_waver_speed", "light_waver_speed waver_speed",
     "Light Sway Speed", "Speed of light sway oscillation", "light waver speed sway motion",
     SettingCategory::Scene, CommandCategory::Appearance, SettingType::Float, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0.0, 1.0, 0.25, true, "%", NO_OPTS},
    {S_LightFlicker, "scene.light_flicker", "light_flicker flicker",
     "Light Flicker Intensity", "Dynamic candle/draft flicker amount (0% = steady)", "light flicker candle strobe reduced motion accessibility",
     SettingCategory::Accessibility, CommandCategory::Appearance, SettingType::Float, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0.0, 1.0, 0.25, true, "%", NO_OPTS},
    {S_SceneDarkness, "scene.scene_darkness", "scene_darkness darkness",
     "Scene Atmospheric Darkness", "Ambient room dimming (0% = bright, 85% = dark)", "darkness dim brightness ambient lighting accessibility",
     SettingCategory::Accessibility, CommandCategory::Appearance, SettingType::Float, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0.0, 0.85, 0.15, true, "%", NO_OPTS},
    {S_LightStrength, "scene.light_strength", "light_strength",
     "Overhead Light Pool Strength", "Brightness of the overhead light pool (0% to 200%)", "light strength brightness lamp pool",
     SettingCategory::Scene, CommandCategory::Appearance, SettingType::Float, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0.0, 2.0, 0.25, true, "%", NO_OPTS},
    {S_ShadowGobo, "scene.shadow_gobo", "shadow_gobo gobo",
     "Shadow Gobo Pattern", "Projected environmental shadow pattern across the table", "shadow gobo window blinds trees fan cathedral train",
     SettingCategory::Scene, CommandCategory::Appearance, SettingType::Enum, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0, 15, 1, false, "", OPT_ARR(kOptShadowGobo)},
    {S_GoboSoftness, "scene.gobo_softness", "gobo_softness",
     "Shadow Gobo Softness", "Penumbra blur of projected shadow gobo (5% crisp to 100% soft)", "gobo shadow softness blur",
     SettingCategory::Scene, CommandCategory::Appearance, SettingType::Float, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0.05, 1.0, 0.20, true, "%", NO_OPTS},
    {S_GoboOffsetX, "scene.gobo_offset_x", "gobo_offset_x",
     "Shadow Gobo Offset X", "Horizontal pan of shadow gobo (-0.75 to 0.75)", "gobo offset x pan",
     SettingCategory::Scene, CommandCategory::Appearance, SettingType::Float, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     -0.75, 0.75, 0.15, false, "", NO_OPTS},
    {S_GoboOffsetY, "scene.gobo_offset_y", "gobo_offset_y",
     "Shadow Gobo Offset Y", "Vertical pan of shadow gobo (-0.75 to 0.75)", "gobo offset y pan",
     SettingCategory::Scene, CommandCategory::Appearance, SettingType::Float, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     -0.75, 0.75, 0.15, false, "", NO_OPTS},
    {S_GoboScale, "scene.gobo_scale", "gobo_scale",
     "Shadow Gobo Scale", "Zoom scale of shadow gobo (0.40 to 2.50)", "gobo scale zoom",
     SettingCategory::Scene, CommandCategory::Appearance, SettingType::Float, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0.40, 2.50, 0.25, false, "x", NO_OPTS},
    {S_GoboRotation, "scene.gobo_rotation", "gobo_rotation",
     "Shadow Gobo Rotation", "Rotation angle of shadow gobo (-180 to 180 deg)", "gobo rotation angle",
     SettingCategory::Scene, CommandCategory::Appearance, SettingType::Float, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     -180.0, 180.0, 30.0, false, "deg", NO_OPTS},
    {S_OverlayPattern, "scene.overlay_pattern", "overlay_pattern table_overlay",
     "Table Overlay Pattern", "Decorative inlaid or etched tabletop artwork overlay", "overlay pattern clockwork orrery astrolabe gears steampunk",
     SettingCategory::Scene, CommandCategory::Appearance, SettingType::Enum, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0, 5, 1, false, "", OPT_ARR(kOptOverlayPattern)},
    {S_OverlayFinish, "scene.overlay_finish", "overlay_finish",
     "Table Overlay Finish", "Metallic foil, chalk, or ink material finish for table overlay", "overlay finish brass copper silver chalk sepia",
     SettingCategory::Scene, CommandCategory::Appearance, SettingType::Enum, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0, 5, 1, false, "", OPT_ARR(kOptOverlayFinish)},
    {S_OverlayOpacity, "scene.overlay_opacity", "overlay_opacity",
     "Table Overlay Opacity", "Opacity of the decorative table overlay", "overlay opacity alpha",
     SettingCategory::Scene, CommandCategory::Appearance, SettingType::Float, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0.0, 1.0, 0.20, true, "%", NO_OPTS},
    {S_OverlayOffsetX, "scene.overlay_offset_x", "overlay_offset_x",
     "Table Overlay Offset X", "Horizontal pan of table overlay (-0.75 to 0.75)", "overlay offset x",
     SettingCategory::Scene, CommandCategory::Appearance, SettingType::Float, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     -0.75, 0.75, 0.15, false, "", NO_OPTS},
    {S_OverlayOffsetY, "scene.overlay_offset_y", "overlay_offset_y",
     "Table Overlay Offset Y", "Vertical pan of table overlay (-0.75 to 0.75)", "overlay offset y",
     SettingCategory::Scene, CommandCategory::Appearance, SettingType::Float, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     -0.75, 0.75, 0.15, false, "", NO_OPTS},
    {S_OverlayScale, "scene.overlay_scale", "overlay_scale",
     "Table Overlay Scale", "Zoom scale of table overlay (0.40 to 2.50)", "overlay scale zoom",
     SettingCategory::Scene, CommandCategory::Appearance, SettingType::Float, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0.40, 2.50, 0.25, false, "x", NO_OPTS},
    {S_OverlayRotation, "scene.overlay_rotation", "overlay_rotation",
     "Table Overlay Rotation", "Rotation angle of table overlay (-180 to 180 deg)", "overlay rotation angle",
     SettingCategory::Scene, CommandCategory::Appearance, SettingType::Float, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     -180.0, 180.0, 30.0, false, "deg", NO_OPTS},
    {S_OverlaySurfaceBlend, "scene.overlay_surface_blend", "overlay_surface_blend",
     "Table Overlay Surface Blend", "How strongly the overlay conforms to tabletop grain & bump relief", "overlay surface blend relief",
     SettingCategory::Scene, CommandCategory::Appearance, SettingType::Float, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0.0, 1.0, 0.25, true, "%", NO_OPTS},
    {S_OverlayBlur, "scene.overlay_blur", "overlay_blur",
     "Table Overlay Blur", "Gaussian blur applied to table overlay", "overlay blur softness",
     SettingCategory::Scene, CommandCategory::Appearance, SettingType::Float, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0.0, 1.0, 0.25, true, "%", NO_OPTS},
    {S_CloudOpacity, "scene.cloud_opacity", "cloud_opacity clouds",
     "Drifting Cloud Shadows", "Passing cloud shadow opacity over the table", "weather clouds shadow motion",
     SettingCategory::Scene, CommandCategory::Appearance, SettingType::Float, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0.0, 1.0, 0.25, true, "%", NO_OPTS},
    {S_DustMotes, "scene.dust_motes", "dust_motes dust",
     "Sunlit Dust Motes", "Floating dust motes intensity in the light beam", "weather dust motes particles motion",
     SettingCategory::Scene, CommandCategory::Appearance, SettingType::Float, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0.0, 1.0, 0.25, true, "%", NO_OPTS},
    {S_RainIntensity, "scene.rain_intensity", "rain_intensity rain",
     "Rain Intensity", "Top-down falling rain and tabletop ripples (0% = dry)", "weather rain storm ripples motion reduced motion accessibility",
     SettingCategory::Accessibility, CommandCategory::Appearance, SettingType::Float, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0.0, 1.0, 0.25, true, "%", NO_OPTS},
    {S_SnowIntensity, "scene.snow_intensity", "snow_intensity snow",
     "Snow Intensity", "Falling snow flakes and tabletop frost (0% = clear)", "weather snow winter frost motion reduced motion accessibility",
     SettingCategory::Accessibility, CommandCategory::Appearance, SettingType::Float, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0.0, 1.0, 0.25, true, "%", NO_OPTS},

    // --- DISPLAY / HUD / ACCESSIBILITY ---
    {S_RenderResolution, "display.render_resolution", "render_resolution resolution res",
     "Render Resolution Mode", "Internal tabletop render resolution (Auto, Native, 1080p, 720p, 540p, Pixel Art)", "display render resolution scale pixel art performance",
     SettingCategory::Display, CommandCategory::Settings, SettingType::Enum, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0, 6, 1, false, "", OPT_ARR(kOptRenderRes)},
    {S_AaMode, "display.aa_mode", "aa_mode msaa antialiasing",
     "Anti-Aliasing (MSAA)", "Toggle between 1x native and 4x MSAA smoothing", "display aa msaa antialiasing quality performance",
     SettingCategory::Display, CommandCategory::Settings, SettingType::Enum, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     1, 4, 3, false, "", OPT_ARR(kOptAaMode)},
    {S_PreferLowPowerGpu, "display.prefer_low_power_gpu", "prefer_low_power_gpu low_power_gpu",
     "Prefer Low-Power / Integrated GPU", "Request integrated GPU adapter on next restart", "display gpu battery power integrated restart",
     SettingCategory::Display, CommandCategory::Settings, SettingType::Bool, SettingSideEffect::RestartRequired, SettingDynamicCatalog::None,
     0, 1, 1, false, "", NO_OPTS},
    {S_LayoutMode, "display.layout_mode", "layout_mode layout",
     "Table Layout Mode", "Switch between Auto, Desktop Standard, and Mobile Compact layout", "display layout desktop mobile compact spacing accessibility",
     SettingCategory::Accessibility, CommandCategory::Settings, SettingType::Enum, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0, 2, 1, false, "", OPT_ARR(kOptLayoutMode)},
    {S_StockPosition, "display.stock_position", "stock_position stock",
     "Stock Pile Position", "Place stock pile at Auto, Top-Left, Bottom-Right, or Bottom-Left (left-handed)", "stock handedness left hand right hand thumb ergonomics accessibility",
     SettingCategory::Accessibility, CommandCategory::Settings, SettingType::Enum, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0, 3, 1, false, "", OPT_ARR(kOptStockPos)},
    {S_MenuAnchor, "display.menu_anchor", "menu_anchor toolbar_anchor",
     "Toolbar Corner Anchor", "Dock the Clockwork toolbar to Bottom-Left, Bottom-Right, Top-Left, or Top-Right", "toolbar menu hud dock corner anchor",
     SettingCategory::Display, CommandCategory::Settings, SettingType::Enum, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0, 3, 1, false, "", OPT_ARR(kOptMenuAnchor)},
    {S_MenuFlowVertical, "display.menu_flow_vertical", "menu_flow_vertical toolbar_vertical",
     "Toggle Vertical Toolbar Layout", "Arrange the Clockwork toolbar vertically instead of horizontally", "toolbar menu vertical horizontal orientation hud",
     SettingCategory::Display, CommandCategory::Settings, SettingType::Bool, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0, 1, 1, false, "", NO_OPTS},
    {S_MenuDisplayMode, "display.menu_display_mode", "menu_display_mode toolbar_labels",
     "Toolbar Label Mode", "Show Icons + Text, Icons Only, or Auto on the toolbar", "toolbar menu icons text labels readability accessibility",
     SettingCategory::Accessibility, CommandCategory::Settings, SettingType::Enum, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0, 2, 1, false, "", OPT_ARR(kOptMenuDisplay)},
    {S_ToolbarScale, "display.toolbar_scale", "toolbar_scale toolbar_size",
     "Toolbar Button Size", "Adjust Clockwork toolbar orb size (Compact, Regular, Large)", "toolbar size scale big large touch target accessibility",
     SettingCategory::Accessibility, CommandCategory::Settings, SettingType::Enum, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0, 2, 1, false, "", OPT_ARR(kOptToolbarScale)},
    {S_UiScale, "display.ui_scale", "ui_scale font_size text_size zoom help_font_scale font_scale",
     "UI & Text Scale", "Scale dialogs, Help drawer, and UI text (0 = Auto OS/browser scale, or 85% to 150%)", "ui scale font size text larger zoom help sidebar readability accessibility",
     SettingCategory::Accessibility, CommandCategory::Settings, SettingType::Float, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0.0, 1.50, 0.15, true, "%", NO_OPTS},
    {S_Language, "display.language", "language locale lang i18n idioma langue sprache",
     "Language", "Interface language (Auto detects OS/browser language; Tier 1 UTF-8 locales)", "language locale translation i18n english spanish french german portuguese italian polish russian accessibility",
     SettingCategory::Accessibility, CommandCategory::Settings, SettingType::String, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0, 0, 1, false, "", OPT_ARR(kOptLanguage)},
    {S_HelpDrawerPortraitEdge, "display.help_drawer_portrait_edge", "help_drawer_portrait help_portrait_edge",
     "Help Drawer Alignment (Portrait)", "Dock the Help drawer to Left, Right, Top, or Bottom in portrait orientation", "help drawer sidebar alignment edge dock portrait",
     SettingCategory::Display, CommandCategory::Settings, SettingType::Enum, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0, 3, 1, false, "", OPT_ARR(kOptHelpDrawerEdge)},
    {S_HelpDrawerLandscapeEdge, "display.help_drawer_landscape_edge", "help_drawer_landscape help_landscape_edge",
     "Help Drawer Alignment (Landscape)", "Dock the Help drawer to Left, Right, Top, or Bottom in landscape orientation", "help drawer sidebar alignment edge dock landscape",
     SettingCategory::Display, CommandCategory::Settings, SettingType::Enum, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0, 3, 1, false, "", OPT_ARR(kOptHelpDrawerEdge)},
    {S_HelpDrawerSameOrientation, "display.help_drawer_same_orientation", "help_drawer_same_orientation",
     "Same Help Drawer Edge for Both Orientations", "Use the same Help drawer edge alignment in both portrait and landscape", "help drawer sidebar orientation same sync",
     SettingCategory::Display, CommandCategory::Settings, SettingType::Bool, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0, 1, 1, false, "", NO_OPTS},
    {S_HelpDrawerAutoHide, "display.help_drawer_auto_hide", "help_drawer_auto_hide help_auto_hide",
     "Auto-Hide Help Drawer", "Automatically close the Help drawer when clicking or tapping away from it", "help drawer sidebar auto hide dismiss click away",
     SettingCategory::Display, CommandCategory::Settings, SettingType::Bool, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0, 1, 1, false, "", NO_OPTS},
    {S_ShowNewGameWalkthroughPrompt, "display.show_me_alert_mode", "show_me_alert never_show_me new_game_prompt show_me_prompt",
     "Show Me Walkthrough Alerts", "Choose when to display the one-click Show Me alert (Unplayed Games, Every New Game, or Never)", "never display show me alert walkthrough tutorial prompt new game onboarding",
     SettingCategory::Display, CommandCategory::Settings, SettingType::Enum, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0, 2, 1, false, "", OPT_ARR(kOptShowMeAlertMode)},
    {S_ShowHudTimer, "display.show_hud_timer", "show_hud_timer hud_timer show_timer timer",
     "Show HUD Timer", "Show the compact corner timer pill (auto-mirrors the toolbar)", "hud timer clock time corner display hide show",
     SettingCategory::Display, CommandCategory::Settings, SettingType::Bool, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0, 1, 1, false, "", NO_OPTS},
    {S_ShowHudMovesScore, "display.show_hud_moves_score", "show_hud_moves_score hud_moves hud_score",
     "Show HUD Moves & Score", "Show live moves and score next to the corner HUD timer", "hud moves score counter telemetry corner display",
     SettingCategory::Display, CommandCategory::Settings, SettingType::Bool, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0, 1, 1, false, "", NO_OPTS},
    {S_ShowHudSeed, "display.show_hud_seed", "show_hud_seed hud_seed show_seed",
     "Show Deal Seed in HUD", "Show the clickable deal seed number in the corner HUD pill", "hud seed deal number corner display copy",
     SettingCategory::Display, CommandCategory::Settings, SettingType::Bool, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0, 1, 1, false, "", NO_OPTS},
    {S_AutoPauseOnUnfocus, "display.auto_pause_on_unfocus", "auto_pause_on_unfocus auto_pause pause_unfocus",
     "Auto-Pause & Dim on Unfocus", "Pause the game timer and softly dim the screen when focus leaves the window or tab", "pause timer unfocus blur dim background focus",
     SettingCategory::Display, CommandCategory::Settings, SettingType::Bool, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0, 1, 1, false, "", NO_OPTS},
    {S_StatCardMode, "display.stat_card_mode", "stat_card_mode stat_cards",
     "Stat Cards Display Mode", "Switch in-game stat cards between Expanded, Compact Pill, and Hidden", "stats hud info card collapse hide show",
     SettingCategory::Display, CommandCategory::Settings, SettingType::Enum, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None,
     0, 2, 1, false, "", OPT_ARR(kOptStatCards)},

    // --- AUTO-PLAY PROFILES (ShowMe=0, Solver=1, Replay=2, Screensaver=3) ---
#define AUTOPLAY_CTX_ENTRIES(ctxIdx, ctxSlug, ctxTitle) \
    {static_cast<uint16_t>(S_AutoPlayBase + (ctxIdx) * 4 + 0), "autoplay." ctxSlug ".speed", "", \
     "Auto-Play (" ctxTitle "): Speed", "Playback speed for " ctxTitle " auto-play", "autoplay speed tempo " ctxSlug, \
     SettingCategory::Game, CommandCategory::Settings, SettingType::Enum, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None, \
     0, 3, 1, false, "", OPT_ARR(kOptAutoPlaySpeed)}, \
    {static_cast<uint16_t>(S_AutoPlayBase + (ctxIdx) * 4 + 1), "autoplay." ctxSlug ".fx_enabled", "", \
     "Auto-Play (" ctxTitle "): Spotlight FX", "Toggle spotlight, zoom/pan, and tutorial FX for " ctxTitle, "autoplay fx spotlight accessibility motion " ctxSlug, \
     SettingCategory::Accessibility, CommandCategory::Settings, SettingType::Bool, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None, \
     0, 1, 1, false, "", NO_OPTS}, \
    {static_cast<uint16_t>(S_AutoPlayBase + (ctxIdx) * 4 + 2), "autoplay." ctxSlug ".move_trails", "", \
     "Auto-Play (" ctxTitle "): Move Trails", "Show glowing move arc trails during " ctxTitle, "autoplay trails arcs " ctxSlug, \
     SettingCategory::Game, CommandCategory::Settings, SettingType::Bool, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None, \
     0, 1, 1, false, "", NO_OPTS}, \
    {static_cast<uint16_t>(S_AutoPlayBase + (ctxIdx) * 4 + 3), "autoplay." ctxSlug ".transport_bar", "", \
     "Auto-Play (" ctxTitle "): Transport Bar", "Show playback transport controls during " ctxTitle, "autoplay transport controls bar " ctxSlug, \
     SettingCategory::Game, CommandCategory::Settings, SettingType::Bool, SettingSideEffect::ApplyRuntime, SettingDynamicCatalog::None, \
     0, 1, 1, false, "", NO_OPTS}

    AUTOPLAY_CTX_ENTRIES(0, "show_me",     "Show Me"),
    AUTOPLAY_CTX_ENTRIES(1, "solver",      "Solver"),
    AUTOPLAY_CTX_ENTRIES(2, "replay",      "Replay"),
    AUTOPLAY_CTX_ENTRIES(3, "screensaver", "Screensaver")
#undef AUTOPLAY_CTX_ENTRIES
};

#undef OPT_ARR
#undef NO_OPTS

constexpr size_t kDescriptorCount = sizeof(kDescriptors) / sizeof(kDescriptors[0]);

SettingValue readField(uint16_t id, const AppSettings& s) {
    if (id >= S_AutoPlayBase) {
        const uint16_t rel = static_cast<uint16_t>(id - S_AutoPlayBase);
        const auto ctx = static_cast<AutoPlayContext>(rel / 4);
        const auto& p = s.autoPlayProfile(ctx);
        switch (rel % 4) {
            case 0: return SettingValue(static_cast<int>(p.speed));
            case 1: return SettingValue(p.fxEnabled);
            case 2: return SettingValue(p.showMoveTrails);
            case 3: return SettingValue(p.showTransportBar);
            default: return SettingValue(false);
        }
    }
    switch (id) {
        case S_AutoFinish:          return SettingValue(s.autoFinish);
        case S_GuaranteeSolvable:   return SettingValue(s.guaranteeSolvable);
        case S_RandomizeDeal:       return SettingValue(s.randomizeOnNewDeal);
        case S_VictoryAnim:         return SettingValue(s.victoryAnimId);
        case S_LibraryClassicView:  return SettingValue(s.libraryClassicView);
        case S_LibrarySortMode:     return SettingValue(s.librarySortMode);
        case S_DefaultPreset:       return SettingValue(s.defaultPresetId);
        case S_Muted:               return SettingValue(s.muted);
        case S_FoleyVolume:         return SettingValue(s.foleyVolume);
        case S_ShuffleStyle:        return SettingValue(static_cast<int>(s.shuffleStyle));
        case S_SoundPack:           return SettingValue(s.soundPackId);
        case S_Ambience:            return SettingValue(s.ambienceId);
        case S_AmbienceVolume:      return SettingValue(s.ambienceVolume);
        case S_Music:               return SettingValue(s.musicId);
        case S_MusicVolume:         return SettingValue(s.musicVolume);
        case S_MusicPlayMode:       return SettingValue(static_cast<int>(s.musicPlayMode));
        case S_VoiceHints:          return SettingValue(s.voiceHintsEnabled);
        case S_DeckId:              return SettingValue(s.deckSlug);
        case S_CardBack:            return SettingValue(s.cardBackId);
        case S_AnimateCardBacks:    return SettingValue(s.animateCardBacks);
        case S_CardWear:            return SettingValue(static_cast<int>(s.cardWear));
        case S_CardStock:           return SettingValue(static_cast<int>(s.cardStock));
        case S_CardStyle:           return SettingValue(s.cardStyleId);
        case S_CardStyleOption:     return SettingValue(s.cardStyleOption);
        case S_AnimateCardStyles:   return SettingValue(s.animateCardStyles);
        case S_CardCorners:         return SettingValue(static_cast<int>(s.cardCorners));
        case S_CardDeviation:       return SettingValue(s.cardDeviation);
        case S_DragTrailSpeed:      return SettingValue(s.dragTrailSpeed);
        case S_LowPolySeed:         return SettingValue(s.lowPolySeed);
        case S_TableTheme:          return SettingValue(s.tableThemeSlug);
        case S_TableThemeOption:    return SettingValue(s.tableThemeOption);
        case S_TableTint:           return SettingValue(static_cast<int>(s.tableTint));
        case S_ShowTableMarkings:   return SettingValue(s.showTableMarkings);
        case S_PostFx:              return SettingValue(s.postFxId);
        case S_PostFxOption:        return SettingValue(s.postFxOption);
        case S_PostFxIntensity:     return SettingValue(s.postFxIntensity);
        case S_PostFxAffectUi:      return SettingValue(s.postFxAffectUi);
        case S_LightingPreset:      return SettingValue(static_cast<int>(s.lightingPreset));
        case S_LightAngle:          return SettingValue(static_cast<int>(s.lightAngle));
        case S_LightPosX:           return SettingValue(s.lightPosX);
        case S_LightPosY:           return SettingValue(s.lightPosY);
        case S_LightHeight:         return SettingValue(s.lightHeight);
        case S_LightColor:          return SettingValue(static_cast<int>(s.lightColorPreset));
        case S_LightMotion:         return SettingValue(static_cast<int>(s.lightMotionMode));
        case S_LightModulation:     return SettingValue(static_cast<int>(s.lightModulationMode));
        case S_LightWaver:          return SettingValue(s.lightWaver);
        case S_LightWaverSpeed:     return SettingValue(s.lightWaverSpeed);
        case S_LightFlicker:        return SettingValue(s.lightFlicker);
        case S_SceneDarkness:       return SettingValue(s.sceneDarkness);
        case S_LightStrength:       return SettingValue(s.lightStrength);
        case S_ShadowGobo:          return SettingValue(static_cast<int>(s.shadowGobo));
        case S_GoboSoftness:        return SettingValue(s.goboSoftness);
        case S_GoboOffsetX:         return SettingValue(s.goboOffsetX);
        case S_GoboOffsetY:         return SettingValue(s.goboOffsetY);
        case S_GoboScale:           return SettingValue(s.goboScale);
        case S_GoboRotation:        return SettingValue(s.goboRotation);
        case S_OverlayPattern:      return SettingValue(static_cast<int>(s.tableOverlayPattern));
        case S_OverlayFinish:       return SettingValue(static_cast<int>(s.tableOverlayFinish));
        case S_OverlayOpacity:      return SettingValue(s.tableOverlayOpacity);
        case S_OverlayOffsetX:      return SettingValue(s.tableOverlayOffsetX);
        case S_OverlayOffsetY:      return SettingValue(s.tableOverlayOffsetY);
        case S_OverlayScale:        return SettingValue(s.tableOverlayScale);
        case S_OverlayRotation:     return SettingValue(s.tableOverlayRotation);
        case S_OverlaySurfaceBlend: return SettingValue(s.tableOverlaySurfaceBlend);
        case S_OverlayBlur:         return SettingValue(s.tableOverlayBlur);
        case S_CloudOpacity:        return SettingValue(s.cloudOpacity);
        case S_DustMotes:           return SettingValue(s.dustMotesIntensity);
        case S_RainIntensity:       return SettingValue(s.rainIntensity);
        case S_SnowIntensity:       return SettingValue(s.snowIntensity);
        case S_RenderResolution:    return SettingValue(static_cast<int>(s.renderResolution));
        case S_AaMode:              return SettingValue(s.aaMode >= 4 ? 4 : 1);
        case S_PreferLowPowerGpu:   return SettingValue(s.preferLowPowerGpu);
        case S_LayoutMode:          return SettingValue(static_cast<int>(s.layoutMode));
        case S_StockPosition:       return SettingValue(static_cast<int>(s.stockPosition));
        case S_MenuAnchor:          return SettingValue(static_cast<int>(s.menuAnchor));
        case S_MenuFlowVertical:    return SettingValue(s.menuFlowVertical);
        case S_MenuDisplayMode:     return SettingValue(static_cast<int>(s.menuDisplayMode));
        case S_ToolbarScale:        return SettingValue(static_cast<int>(s.toolbarScale));
        case S_UiScale:             return SettingValue(s.uiScale);
        case S_Language:            return SettingValue(s.language.empty() ? std::string("auto") : s.language);
        case S_ShowHudTimer:        return SettingValue(s.showHudTimer);
        case S_ShowHudMovesScore:   return SettingValue(s.showHudMovesScore);
        case S_ShowHudSeed:         return SettingValue(s.showHudSeed);
        case S_AutoPauseOnUnfocus:  return SettingValue(s.autoPauseOnUnfocus);
        case S_HelpDrawerPortraitEdge:    return SettingValue(static_cast<int>(s.helpDrawerPortraitEdge));
        case S_HelpDrawerLandscapeEdge:   return SettingValue(static_cast<int>(s.helpDrawerLandscapeEdge));
        case S_HelpDrawerSameOrientation: return SettingValue(s.helpDrawerSameOrientation);
        case S_HelpDrawerAutoHide:        return SettingValue(s.helpDrawerAutoHide);
        case S_ShowNewGameWalkthroughPrompt: return SettingValue(static_cast<int>(s.showMeAlertMode));
        case S_StatCardMode:        return SettingValue(s.statCardMode);
        default:                    return SettingValue(false);
    }
}

bool writeField(uint16_t id, AppSettings& s, const SettingValue& v) {
    if (id >= S_AutoPlayBase) {
        const uint16_t rel = static_cast<uint16_t>(id - S_AutoPlayBase);
        const auto ctx = static_cast<AutoPlayContext>(rel / 4);
        auto& p = s.autoPlayProfile(ctx);
        switch (rel % 4) {
            case 0: p.speed = static_cast<AutoPlaySpeed>(std::clamp<int>(static_cast<int>(v.asInt()), 0, static_cast<int>(AutoPlaySpeed::Cascade))); return true;
            case 1: p.fxEnabled = v.asBool(); return true;
            case 2: p.showMoveTrails = v.asBool(); return true;
            case 3: p.showTransportBar = v.asBool(); return true;
            default: return false;
        }
    }
    switch (id) {
        case S_AutoFinish:          s.autoFinish = v.asBool(); return true;
        case S_GuaranteeSolvable:   s.guaranteeSolvable = v.asBool(); return true;
        case S_RandomizeDeal:       s.randomizeOnNewDeal = v.asBool(); return true;
        case S_VictoryAnim: {
            if (v.isInt()) {
                s.victoryAnimId = legacyVictoryAnimIdFromInt(static_cast<int>(v.asInt()));
            } else {
                s.victoryAnimId = VictoryAnimRegistry::instance().canonicalId(v.asString());
            }
            return true;
        }
        case S_LibraryClassicView:  s.libraryClassicView = v.asBool(); return true;
        case S_LibrarySortMode:     if (v.asString().empty()) return false; s.librarySortMode = v.asString(); return true;
        case S_DefaultPreset:       s.defaultPresetId = v.asString(); return true;
        case S_Muted:               s.muted = v.asBool(); return true;
        case S_FoleyVolume:         s.foleyVolume = std::clamp(v.asFloat(), 0.0f, 1.0f); return true;
        case S_ShuffleStyle:        s.shuffleStyle = static_cast<ShuffleStyle>(std::clamp<int>(static_cast<int>(v.asInt()), 0, 1)); return true;
        case S_SoundPack:           if (v.asString().empty()) return false; s.soundPackId = v.asString(); return true;
        case S_Ambience:            s.ambienceId = v.asString().empty() ? "off" : v.asString(); return true;
        case S_AmbienceVolume:      s.ambienceVolume = std::clamp(v.asFloat(), 0.0f, 1.0f); return true;
        case S_Music:               s.musicId = v.asString().empty() ? "off" : v.asString(); return true;
        case S_MusicVolume:         s.musicVolume = std::clamp(v.asFloat(), 0.0f, 1.0f); return true;
        case S_MusicPlayMode:       s.musicPlayMode = static_cast<MusicPlayMode>(std::clamp<int>(static_cast<int>(v.asInt()), 0, 2)); return true;
        case S_VoiceHints:          s.voiceHintsEnabled = v.asBool(); return true;
        case S_DeckId: {
            std::string slug = v.asString();
            if (slug.empty()) return false;
            s.deckSlug = slug;
            for (const auto& d : CardTextureCache::instance().availableDecks()) {
                if (d.id == s.deckSlug) { s.deckTheme = d.legacyId; break; }
            }
            return true;
        }
        case S_CardBack:            if (v.asString().empty()) return false; s.cardBackId = v.asString(); return true;
        case S_AnimateCardBacks:    s.animateCardBacks = v.asBool(); return true;
        case S_CardWear:            s.cardWear = static_cast<CardWearLevel>(std::clamp<int>(static_cast<int>(v.asInt()), 0, static_cast<int>(CardWearLevel::Count) - 1)); return true;
        case S_CardStock:           s.cardStock = static_cast<CardStock>(std::clamp<int>(static_cast<int>(v.asInt()), 0, static_cast<int>(CardStock::Count) - 1)); return true;
        case S_CardStyle:           s.cardStyleId = v.asString().empty() ? "none" : v.asString(); return true;
        case S_CardStyleOption:     s.cardStyleOption = v.asString(); return true;
        case S_AnimateCardStyles:   s.animateCardStyles = v.asBool(); return true;
        case S_CardCorners:         s.cardCorners = static_cast<CardCornerStyle>(std::clamp<int>(static_cast<int>(v.asInt()), 0, static_cast<int>(CardCornerStyle::Count) - 1)); return true;
        case S_CardDeviation:       s.cardDeviation = std::clamp(v.asFloat(), 0.0f, 1.0f); return true;
        case S_DragTrailSpeed:      s.dragTrailSpeed = std::clamp(v.asFloat(), 0.0f, 1.0f); return true;
        case S_LowPolySeed:         s.lowPolySeed = static_cast<uint32_t>(std::max<int64_t>(1, v.asInt(15))); return true;
        case S_TableTheme: {
            std::string slug = v.asString();
            if (slug.empty()) return false;
            s.tableThemeSlug = slug;
            for (const auto& t : ProceduralBackgroundSystem::instance().availableThemes()) {
                if (t.id == s.tableThemeSlug) { s.tableTheme = t.legacyId; break; }
            }
            return true;
        }
        case S_TableThemeOption:
            s.tableThemeOption = v.asString();
            if (!s.tableThemeSlug.empty() && !s.tableThemeOption.empty()) {
                s.tableThemeOptions[s.tableThemeSlug] = s.tableThemeOption;
            }
            return true;
        case S_TableTint:           s.tableTint = static_cast<TableTintPreset>(std::clamp<int>(static_cast<int>(v.asInt()), 0, static_cast<int>(TableTintPreset::Count) - 1)); return true;
        case S_ShowTableMarkings:   s.showTableMarkings = v.asBool(); return true;
        case S_PostFx:              s.postFxId = v.asString().empty() ? "none" : v.asString(); return true;
        case S_PostFxOption:
            s.postFxOption = v.asString();
            if (!s.postFxId.empty() && !s.postFxOption.empty()) {
                s.postFxOptions[s.postFxId] = s.postFxOption;
            }
            return true;
        case S_PostFxIntensity:     s.postFxIntensity = std::clamp(v.asFloat(), 0.0f, 1.0f); return true;
        case S_PostFxAffectUi:      s.postFxAffectUi = v.asBool(); return true;
        case S_LightingPreset:      s.lightingPreset = static_cast<LightingPreset>(std::clamp<int>(static_cast<int>(v.asInt()), 0, 8)); return true;
        case S_LightAngle:
            s.lightAngle = static_cast<LightAngle>(std::clamp<int>(static_cast<int>(v.asInt()), 0, static_cast<int>(LightAngle::Count) - 1));
            if (s.lightAngle != LightAngle::Custom) {
                DynamicLightController::getPresetPosition(s.lightAngle, s.lightPosX, s.lightPosY, s.lightHeight);
            }
            return true;
        case S_LightPosX:           s.lightPosX = std::clamp(v.asFloat(), -0.40f, 1.40f); s.lightAngle = LightAngle::Custom; return true;
        case S_LightPosY:           s.lightPosY = std::clamp(v.asFloat(), -0.40f, 1.40f); s.lightAngle = LightAngle::Custom; return true;
        case S_LightHeight:         s.lightHeight = std::clamp(v.asFloat(), 160.0f, 700.0f); return true;
        case S_LightColor:          s.lightColorPreset = static_cast<uint8_t>(std::clamp<int>(static_cast<int>(v.asInt()), 0, 10)); return true;
        case S_LightMotion:         s.lightMotionMode = static_cast<uint8_t>(std::clamp<int>(static_cast<int>(v.asInt()), 0, 3)); return true;
        case S_LightModulation:     s.lightModulationMode = static_cast<uint8_t>(std::clamp<int>(static_cast<int>(v.asInt()), 0, 3)); return true;
        case S_LightWaver:          s.lightWaver = std::clamp(v.asFloat(), 0.0f, 1.0f); return true;
        case S_LightWaverSpeed:     s.lightWaverSpeed = std::clamp(v.asFloat(), 0.0f, 1.0f); return true;
        case S_LightFlicker:        s.lightFlicker = std::clamp(v.asFloat(), 0.0f, 1.0f); return true;
        case S_SceneDarkness:       s.sceneDarkness = std::clamp(v.asFloat(), 0.0f, 0.85f); return true;
        case S_LightStrength:       s.lightStrength = std::clamp(v.asFloat(), 0.0f, 2.0f); return true;
        case S_ShadowGobo:          s.shadowGobo = static_cast<ShadowGobo>(std::clamp<int>(static_cast<int>(v.asInt()), 0, static_cast<int>(ShadowGobo::Count) - 1)); return true;
        case S_GoboSoftness:        s.goboSoftness = std::clamp(v.asFloat(), 0.05f, 1.0f); return true;
        case S_GoboOffsetX:         s.goboOffsetX = std::clamp(v.asFloat(), -0.75f, 0.75f); return true;
        case S_GoboOffsetY:         s.goboOffsetY = std::clamp(v.asFloat(), -0.75f, 0.75f); return true;
        case S_GoboScale:           s.goboScale = std::clamp(v.asFloat(), 0.40f, 2.50f); return true;
        case S_GoboRotation:        s.goboRotation = std::clamp(v.asFloat(), -180.0f, 180.0f); return true;
        case S_OverlayPattern:      s.tableOverlayPattern = static_cast<uint8_t>(std::clamp<int>(static_cast<int>(v.asInt()), 0, 5)); return true;
        case S_OverlayFinish:       s.tableOverlayFinish = static_cast<uint8_t>(std::clamp<int>(static_cast<int>(v.asInt()), 0, 5)); return true;
        case S_OverlayOpacity:      s.tableOverlayOpacity = std::clamp(v.asFloat(), 0.0f, 1.0f); return true;
        case S_OverlayOffsetX:      s.tableOverlayOffsetX = std::clamp(v.asFloat(), -0.75f, 0.75f); return true;
        case S_OverlayOffsetY:      s.tableOverlayOffsetY = std::clamp(v.asFloat(), -0.75f, 0.75f); return true;
        case S_OverlayScale:        s.tableOverlayScale = std::clamp(v.asFloat(), 0.40f, 2.50f); return true;
        case S_OverlayRotation:     s.tableOverlayRotation = std::clamp(v.asFloat(), -180.0f, 180.0f); return true;
        case S_OverlaySurfaceBlend: s.tableOverlaySurfaceBlend = std::clamp(v.asFloat(), 0.0f, 1.0f); return true;
        case S_OverlayBlur:         s.tableOverlayBlur = std::clamp(v.asFloat(), 0.0f, 1.0f); return true;
        case S_CloudOpacity:        s.cloudOpacity = std::clamp(v.asFloat(), 0.0f, 1.0f); return true;
        case S_DustMotes:           s.dustMotesIntensity = std::clamp(v.asFloat(), 0.0f, 1.0f); return true;
        case S_RainIntensity:       s.rainIntensity = std::clamp(v.asFloat(), 0.0f, 1.0f); return true;
        case S_SnowIntensity:       s.snowIntensity = std::clamp(v.asFloat(), 0.0f, 1.0f); return true;
        case S_RenderResolution:    s.renderResolution = static_cast<RenderResolutionMode>(std::clamp<int>(static_cast<int>(v.asInt()), 0, static_cast<int>(RenderResolutionMode::Count) - 1)); return true;
        case S_AaMode:              s.aaMode = (v.asInt(1) >= 4) ? 4 : 1; return true;
        case S_PreferLowPowerGpu:   s.preferLowPowerGpu = v.asBool(); return true;
        case S_LayoutMode:          s.layoutMode = static_cast<ResponsiveLayoutMode>(std::clamp<int>(static_cast<int>(v.asInt()), 0, 2)); return true;
        case S_StockPosition:       s.stockPosition = static_cast<StockPosition>(std::clamp<int>(static_cast<int>(v.asInt()), 0, 3)); return true;
        case S_MenuAnchor:          s.menuAnchor = static_cast<MenuAnchor>(std::clamp<int>(static_cast<int>(v.asInt()), 0, 3)); return true;
        case S_MenuFlowVertical:    s.menuFlowVertical = v.asBool(); return true;
        case S_MenuDisplayMode:     s.menuDisplayMode = static_cast<MenuDisplayMode>(std::clamp<int>(static_cast<int>(v.asInt()), 0, 2)); return true;
        case S_ToolbarScale:        s.toolbarScale = static_cast<ToolbarScale>(std::clamp<int>(static_cast<int>(v.asInt()), 0, 2)); return true;
        case S_UiScale: {
            const float f = v.asFloat();
            s.uiScale = (f <= 0.01f) ? 0.0f : std::clamp(f, 0.85f, 1.50f);
            return true;
        }
        case S_Language: {
            s.language = I18n::normalizeLocaleCode(v.asString());
            I18n::instance().setLocale(s.language);
            return true;
        }
        case S_ShowHudTimer:        s.showHudTimer = v.asBool(); return true;
        case S_ShowHudMovesScore:   s.showHudMovesScore = v.asBool(); return true;
        case S_ShowHudSeed:         s.showHudSeed = v.asBool(); return true;
        case S_AutoPauseOnUnfocus:  s.autoPauseOnUnfocus = v.asBool(); return true;
        case S_HelpDrawerPortraitEdge:    s.helpDrawerPortraitEdge = static_cast<HelpDrawerEdge>(std::clamp<int>(static_cast<int>(v.asInt()), 0, 3)); return true;
        case S_HelpDrawerLandscapeEdge:   s.helpDrawerLandscapeEdge = static_cast<HelpDrawerEdge>(std::clamp<int>(static_cast<int>(v.asInt()), 0, 3)); return true;
        case S_HelpDrawerSameOrientation: s.helpDrawerSameOrientation = v.asBool(); return true;
        case S_HelpDrawerAutoHide:        s.helpDrawerAutoHide = v.asBool(); return true;
        case S_ShowNewGameWalkthroughPrompt: s.showMeAlertMode = static_cast<ShowMeAlertMode>(std::clamp<int>(static_cast<int>(v.asInt()), 0, 2)); return true;
        case S_StatCardMode:        s.statCardMode = std::clamp<int>(static_cast<int>(v.asInt()), 0, 2); return true;
        default:                    return false;
    }
}

std::string toLowerCopy(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (unsigned char c : s) out.push_back(static_cast<char>(std::tolower(c)));
    return out;
}

std::string trimCopy(const std::string& s) {
    size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) ++start;
    size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) --end;
    return s.substr(start, end - start);
}

std::string normalizeToken(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (unsigned char c : s) {
        if (std::isalnum(c)) out.push_back(static_cast<char>(std::tolower(c)));
    }
    return out;
}

bool aliasListMatches(const char* aliases, const std::string& needle, bool normalized) {
    if (!aliases || !*aliases) return false;
    const char* p = aliases;
    while (*p) {
        while (*p == ' ') ++p;
        const char* start = p;
        while (*p && *p != ' ') ++p;
        if (p > start) {
            std::string tok(start, static_cast<size_t>(p - start));
            if (normalized ? (normalizeToken(tok) == needle) : (tok == needle)) {
                return true;
            }
        }
    }
    return false;
}

std::string escapeJson(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (unsigned char c : s) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned>(c));
                    out += buf;
                } else {
                    out.push_back(static_cast<char>(c));
                }
                break;
        }
    }
    return out;
}

bool parseBoolString(const std::string& raw, bool& outVal) {
    const std::string low = toLowerCopy(trimCopy(raw));
    if (low == "true" || low == "on" || low == "yes" || low == "1" || low == "enable" || low == "enabled") {
        outVal = true;
        return true;
    }
    if (low == "false" || low == "off" || low == "no" || low == "0" || low == "disable" || low == "disabled") {
        outVal = false;
        return true;
    }
    return false;
}

std::string formatFloatCompact(double v, int decimals = 2) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(decimals) << v;
    std::string s = oss.str();
    if (s.find('.') != std::string::npos) {
        while (!s.empty() && s.back() == '0') s.pop_back();
        if (!s.empty() && s.back() == '.') s.pop_back();
    }
    if (s == "-0") s = "0";
    return s;
}

} // namespace

// ============================================================================
// SettingValue
// ============================================================================

bool SettingValue::asBool(bool fallback) const noexcept {
    if (const auto* b = std::get_if<bool>(&data)) return *b;
    if (const auto* i = std::get_if<int64_t>(&data)) return *i != 0;
    if (const auto* d = std::get_if<double>(&data)) return std::abs(*d) > 1e-6;
    if (const auto* s = std::get_if<std::string>(&data)) {
        bool parsed = fallback;
        return parseBoolString(*s, parsed) ? parsed : fallback;
    }
    return fallback;
}

int64_t SettingValue::asInt(int64_t fallback) const noexcept {
    if (const auto* i = std::get_if<int64_t>(&data)) return *i;
    if (const auto* d = std::get_if<double>(&data)) return static_cast<int64_t>(std::llround(*d));
    if (const auto* b = std::get_if<bool>(&data)) return *b ? 1 : 0;
    if (const auto* s = std::get_if<std::string>(&data)) {
        try { return std::stoll(trimCopy(*s)); } catch (...) { return fallback; }
    }
    return fallback;
}

double SettingValue::asDouble(double fallback) const noexcept {
    if (const auto* d = std::get_if<double>(&data)) return *d;
    if (const auto* i = std::get_if<int64_t>(&data)) return static_cast<double>(*i);
    if (const auto* b = std::get_if<bool>(&data)) return *b ? 1.0 : 0.0;
    if (const auto* s = std::get_if<std::string>(&data)) {
        try {
            std::string t = trimCopy(*s);
            if (!t.empty() && t.back() == '%') t.pop_back();
            return std::stod(t);
        } catch (...) {
            return fallback;
        }
    }
    return fallback;
}

std::string SettingValue::asString() const {
    if (const auto* s = std::get_if<std::string>(&data)) return *s;
    if (const auto* b = std::get_if<bool>(&data)) return *b ? "true" : "false";
    if (const auto* i = std::get_if<int64_t>(&data)) return std::to_string(*i);
    if (const auto* d = std::get_if<double>(&data)) return formatFloatCompact(*d, 3);
    return {};
}

// ============================================================================
// SettingRegistry
// ============================================================================

SettingRegistry& SettingRegistry::instance() {
    static SettingRegistry sInstance;
    return sInstance;
}

SettingDescriptorSpan SettingRegistry::descriptors() const noexcept {
    return SettingDescriptorSpan{kDescriptors, kDescriptorCount};
}

const char* SettingRegistry::categoryName(SettingCategory cat) noexcept {
    switch (cat) {
        case SettingCategory::Game:          return "game";
        case SettingCategory::Deck:          return "deck";
        case SettingCategory::Scene:         return "scene";
        case SettingCategory::Display:       return "display";
        case SettingCategory::Audio:         return "audio";
        case SettingCategory::Accessibility: return "accessibility";
        default:                             return "general";
    }
}

const char* SettingRegistry::typeName(SettingType type) noexcept {
    switch (type) {
        case SettingType::Bool:   return "bool";
        case SettingType::Int:    return "int";
        case SettingType::Float:  return "float";
        case SettingType::Enum:   return "enum";
        case SettingType::String: return "string";
        default:                  return "unknown";
    }
}

const SettingDescriptor* SettingRegistry::find(const std::string& keyOrAlias) const {
    const std::string low = toLowerCopy(trimCopy(keyOrAlias));
    if (low.empty()) return nullptr;
    for (const auto& d : kDescriptors) {
        if (low == d.key || aliasListMatches(d.aliases, low, false)) return &d;
    }
    const std::string norm = normalizeToken(low);
    for (const auto& d : kDescriptors) {
        if (normalizeToken(d.key) == norm || aliasListMatches(d.aliases, norm, true)) return &d;
    }
    return nullptr;
}

std::vector<SettingOption> SettingRegistry::resolveOptions(
    const SettingDescriptor& desc,
    const AppSettings& s
) const {
    std::vector<SettingOption> opts;
    switch (desc.dynamicCatalog) {
        case SettingDynamicCatalog::Presets: {
            opts.push_back({"", "None (Custom)", 0});
            int idx = 1;
            for (const auto& p : SettingsManager::instance().presets()) {
                opts.push_back({p.id, p.name.empty() ? p.id : p.name, idx++});
            }
            return opts;
        }
        case SettingDynamicCatalog::SoundPacks: {
            int idx = 0;
            for (const auto& sp : AudioFoleyEngine::availableSoundPacks()) {
                opts.push_back({sp.id, sp.name.empty() ? sp.id : sp.name, idx++});
            }
            return opts;
        }
        case SettingDynamicCatalog::Ambiences: {
            int idx = 0;
            for (const auto& a : AudioFoleyEngine::availableAmbiences()) {
                opts.push_back({a.id, a.name.empty() ? a.id : a.name, idx++});
            }
            return opts;
        }
        case SettingDynamicCatalog::MusicTracks: {
            int idx = 0;
            for (const auto& m : AudioFoleyEngine::availableMusicTracks()) {
                opts.push_back({m.id, m.name.empty() ? m.id : m.name, idx++});
            }
            return opts;
        }
        case SettingDynamicCatalog::Decks: {
            int idx = 0;
            for (const auto& d : CardTextureCache::instance().availableDecks()) {
                opts.push_back({d.id, d.name.empty() ? d.id : d.name, idx++});
            }
            return opts;
        }
        case SettingDynamicCatalog::CardBacks: {
            int idx = 0;
            for (const auto& b : CardBackRegistry::instance().getAvailableBacks(s.deckSlug)) {
                opts.push_back({b.id, b.displayName.empty() ? b.id : b.displayName, idx++});
            }
            return opts;
        }
        case SettingDynamicCatalog::CardStyles: {
            int idx = 0;
            for (const auto* st : PostFxSystem::instance().availableCardStyles()) {
                if (st) opts.push_back({st->id, st->name.empty() ? st->id : st->name, idx++});
            }
            return opts;
        }
        case SettingDynamicCatalog::CardStyleOptions: {
            if (const auto* st = PostFxSystem::instance().getCardStyleById(s.cardStyleId)) {
                int idx = 0;
                for (const auto& o : st->options) {
                    opts.push_back({o.id, o.name.empty() ? o.id : o.name, idx++});
                }
            }
            return opts;
        }
        case SettingDynamicCatalog::Themes: {
            int idx = 0;
            for (const auto& t : ProceduralBackgroundSystem::instance().availableThemes()) {
                opts.push_back({t.id, t.name.empty() ? t.id : t.name, idx++});
            }
            return opts;
        }
        case SettingDynamicCatalog::ThemeOptions: {
            auto& bg = ProceduralBackgroundSystem::instance();
            const size_t tIdx = bg.findThemeIndex(s.tableThemeSlug, s.tableTheme);
            if (const auto* t = bg.getThemeDef(tIdx)) {
                int idx = 0;
                for (const auto& o : t->options) {
                    opts.push_back({o.id, o.name.empty() ? o.id : o.name, idx++});
                }
            }
            return opts;
        }
        case SettingDynamicCatalog::PostFx: {
            int idx = 0;
            for (const auto& fx : PostFxSystem::instance().availableEffects()) {
                opts.push_back({fx.id, fx.name.empty() ? fx.id : fx.name, idx++});
            }
            return opts;
        }
        case SettingDynamicCatalog::PostFxOptions: {
            if (const auto* fx = PostFxSystem::instance().getEffectById(s.postFxId)) {
                int idx = 0;
                for (const auto& o : fx->options) {
                    opts.push_back({o.id, o.name.empty() ? o.id : o.name, idx++});
                }
            }
            return opts;
        }
        case SettingDynamicCatalog::VictoryAnims: {
            int idx = 0;
            opts.push_back({"game_default", "Game Default", idx++});
            for (const auto& va : VictoryAnimRegistry::instance().availableAnims()) {
                opts.push_back({va.id, va.name.empty() ? va.id : va.name, idx++});
            }
            return opts;
        }
        case SettingDynamicCatalog::None:
        default:
            break;
    }

    if (desc.enumOptions && desc.enumOptionCount > 0) {
        opts.reserve(desc.enumOptionCount);
        for (size_t i = 0; i < desc.enumOptionCount; ++i) {
            opts.push_back({desc.enumOptions[i].id, desc.enumOptions[i].label, desc.enumOptions[i].value});
        }
    }
    return opts;
}

std::optional<SettingValue> SettingRegistry::get(const std::string& keyOrAlias, const AppSettings& s) const {
    const auto* d = find(keyOrAlias);
    if (!d) return std::nullopt;
    return readField(d->id, s);
}

std::optional<SettingValue> SettingRegistry::get(const std::string& keyOrAlias) const {
    return get(keyOrAlias, SettingsManager::instance().settings());
}

std::string SettingRegistry::getDisplayValue(const std::string& keyOrAlias, const AppSettings& s) const {
    const auto* d = find(keyOrAlias);
    if (!d) return {};
    const SettingValue val = readField(d->id, s);
    switch (d->type) {
        case SettingType::Bool:
            return val.asBool() ? "ON" : "OFF";
        case SettingType::Int: {
            std::string str = std::to_string(val.asInt());
            if (d->unit && *d->unit) str += d->unit;
            return str;
        }
        case SettingType::Float: {
            if (d->isPercent) {
                return std::to_string(static_cast<int>(std::lround(val.asDouble() * 100.0))) + "%";
            }
            std::string str = formatFloatCompact(val.asDouble(), 2);
            if (d->unit && *d->unit) str += d->unit;
            return str;
        }
        case SettingType::Enum: {
            const int cur = static_cast<int>(val.asInt());
            if (d->enumOptions && d->enumOptionCount > 0) {
                for (size_t i = 0; i < d->enumOptionCount; ++i) {
                    if (d->enumOptions[i].value == cur) return d->enumOptions[i].label;
                }
            }
            return std::to_string(cur);
        }
        case SettingType::String: {
            const std::string cur = val.asString();
            const auto opts = resolveOptions(*d, s);
            for (const auto& o : opts) {
                if (o.id == cur) return o.label;
            }
            return cur.empty() ? "Default" : cur;
        }
    }
    return val.asString();
}

std::string SettingRegistry::getDisplayValue(const std::string& keyOrAlias) const {
    return getDisplayValue(keyOrAlias, SettingsManager::instance().settings());
}

bool SettingRegistry::set(
    const std::string& keyOrAlias,
    const SettingValue& val,
    AppSettings& s,
    SettingSideEffect* outEffect
) const {
    const auto* d = find(keyOrAlias);
    if (!d) return false;
    if (val.isString() && (d->type != SettingType::String || d->dynamicCatalog != SettingDynamicCatalog::None)) {
        return setFromString(d->key, val.asString(), s, outEffect);
    }
    if (!writeField(d->id, s, val)) return false;
    if (outEffect) *outEffect = d->sideEffect;
    return true;
}

bool SettingRegistry::setFromString(
    const std::string& keyOrAlias,
    const std::string& strVal,
    AppSettings& s,
    SettingSideEffect* outEffect
) const {
    const auto* d = find(keyOrAlias);
    if (!d) return false;

    const std::string trimmed = trimCopy(strVal);
    const std::string low = toLowerCopy(trimmed);
    if (low.empty()) return false;

    if (low == "default" || low == "reset") return resetToDefault(d->key, s, outEffect);
    if (low == "next" || low == "+") return cycleOrStep(d->key, 1, s, outEffect);
    if (low == "prev" || low == "previous" || low == "-") return cycleOrStep(d->key, -1, s, outEffect);

    switch (d->type) {
        case SettingType::Bool: {
            if (low == "toggle") return cycleOrStep(d->key, 1, s, outEffect);
            bool parsed = false;
            if (!parseBoolString(low, parsed)) return false;
            if (!writeField(d->id, s, SettingValue(parsed))) return false;
            break;
        }
        case SettingType::Int: {
            try {
                int64_t parsed = std::clamp<int64_t>(std::stoll(trimmed), static_cast<int64_t>(d->minVal), static_cast<int64_t>(d->maxVal));
                if (!writeField(d->id, s, SettingValue(parsed))) return false;
            } catch (...) {
                return false;
            }
            break;
        }
        case SettingType::Float: {
            try {
                bool hadPercent = (!trimmed.empty() && trimmed.back() == '%');
                std::string numStr = hadPercent ? trimmed.substr(0, trimmed.size() - 1) : trimmed;
                double v = std::stod(trimCopy(numStr));
                if (d->isPercent && (hadPercent || (v > d->maxVal + 1e-6 && v <= d->maxVal * 100.0 + 1e-6))) {
                    v *= 0.01;
                }
                v = std::clamp(v, d->minVal, d->maxVal);
                if (!writeField(d->id, s, SettingValue(v))) return false;
            } catch (...) {
                return false;
            }
            break;
        }
        case SettingType::Enum: {
            const auto opts = resolveOptions(*d, s);
            const std::string norm = normalizeToken(low);
            for (const auto& o : opts) {
                if (toLowerCopy(o.id) == low || toLowerCopy(o.label) == low ||
                    normalizeToken(o.id) == norm || normalizeToken(o.label) == norm) {
                    if (!writeField(d->id, s, SettingValue(o.value))) return false;
                    if (outEffect) *outEffect = d->sideEffect;
                    return true;
                }
            }
            for (const auto& o : opts) {
                if (toLowerCopy(o.id).find(low) != std::string::npos || toLowerCopy(o.label).find(low) != std::string::npos) {
                    if (!writeField(d->id, s, SettingValue(o.value))) return false;
                    if (outEffect) *outEffect = d->sideEffect;
                    return true;
                }
            }
            try {
                if (!writeField(d->id, s, SettingValue(std::stoi(trimmed)))) return false;
            } catch (...) {
                return false;
            }
            break;
        }
        case SettingType::String: {
            const auto opts = resolveOptions(*d, s);
            if (!opts.empty()) {
                const std::string norm = normalizeToken(low);
                for (const auto& o : opts) {
                    if (toLowerCopy(o.id) == low || toLowerCopy(o.label) == low ||
                        normalizeToken(o.id) == norm || normalizeToken(o.label) == norm) {
                        if (!writeField(d->id, s, SettingValue(o.id))) return false;
                        if (outEffect) *outEffect = d->sideEffect;
                        return true;
                    }
                }
                for (const auto& o : opts) {
                    if (toLowerCopy(o.id).find(low) != std::string::npos || toLowerCopy(o.label).find(low) != std::string::npos) {
                        if (!writeField(d->id, s, SettingValue(o.id))) return false;
                        if (outEffect) *outEffect = d->sideEffect;
                        return true;
                    }
                }
            }
            if (!writeField(d->id, s, SettingValue(trimmed))) return false;
            break;
        }
    }

    if (outEffect) *outEffect = d->sideEffect;
    return true;
}

bool SettingRegistry::cycleOrStep(
    const std::string& keyOrAlias,
    int delta,
    AppSettings& s,
    SettingSideEffect* outEffect
) const {
    const auto* d = find(keyOrAlias);
    if (!d) return false;
    const int dir = (delta < 0) ? -1 : 1;

    switch (d->type) {
        case SettingType::Bool:
            if (!writeField(d->id, s, SettingValue(!readField(d->id, s).asBool()))) return false;
            break;
        case SettingType::Int: {
            int64_t cur = readField(d->id, s).asInt();
            int64_t step = std::max<int64_t>(1, static_cast<int64_t>(std::llround(d->step)));
            int64_t next = cur + dir * step;
            if (next > static_cast<int64_t>(d->maxVal)) next = static_cast<int64_t>(d->minVal);
            else if (next < static_cast<int64_t>(d->minVal)) next = static_cast<int64_t>(d->maxVal);
            if (!writeField(d->id, s, SettingValue(next))) return false;
            break;
        }
        case SettingType::Float: {
            double cur = readField(d->id, s).asDouble();
            double step = (d->step > 1e-6) ? d->step : (d->maxVal - d->minVal) * 0.25;
            double next = cur + dir * step;
            if (dir > 0 && cur >= d->maxVal - 1e-4) next = d->minVal;
            else if (dir < 0 && cur <= d->minVal + 1e-4) next = d->maxVal;
            else next = std::clamp(next, d->minVal, d->maxVal);
            double snapped = std::clamp(d->minVal + std::round((next - d->minVal) / step) * step, d->minVal, d->maxVal);
            if (!writeField(d->id, s, SettingValue(snapped))) return false;
            break;
        }
        case SettingType::Enum: {
            const auto opts = resolveOptions(*d, s);
            if (opts.empty()) return false;
            const int cur = static_cast<int>(readField(d->id, s).asInt());
            int idx = 0;
            for (size_t i = 0; i < opts.size(); ++i) {
                if (opts[i].value == cur) { idx = static_cast<int>(i); break; }
            }
            int nextIdx = (idx + dir) % static_cast<int>(opts.size());
            if (nextIdx < 0) nextIdx += static_cast<int>(opts.size());
            if (!writeField(d->id, s, SettingValue(opts[static_cast<size_t>(nextIdx)].value))) return false;
            break;
        }
        case SettingType::String: {
            const auto opts = resolveOptions(*d, s);
            if (opts.empty()) return false;
            const std::string cur = readField(d->id, s).asString();
            int idx = -1;
            for (size_t i = 0; i < opts.size(); ++i) {
                if (opts[i].id == cur) { idx = static_cast<int>(i); break; }
            }
            int nextIdx = (idx < 0) ? 0 : ((idx + dir) % static_cast<int>(opts.size()));
            if (nextIdx < 0) nextIdx += static_cast<int>(opts.size());
            if (!writeField(d->id, s, SettingValue(opts[static_cast<size_t>(nextIdx)].id))) return false;
            break;
        }
    }

    if (outEffect) *outEffect = d->sideEffect;
    return true;
}

bool SettingRegistry::resetToDefault(
    const std::string& keyOrAlias,
    AppSettings& s,
    SettingSideEffect* outEffect
) const {
    const auto* d = find(keyOrAlias);
    if (!d) return false;
    static const AppSettings kDefaults{};
    if (!writeField(d->id, s, readField(d->id, kDefaults))) return false;
    if (outEffect) *outEffect = d->sideEffect;
    return true;
}

void SettingRegistry::setApplyCallback(ApplyCallback cb) {
    applyCallback_ = std::move(cb);
}

bool SettingRegistry::applySetting(const std::string& keyOrAlias, const SettingValue& val, bool save) const {
    SettingSideEffect effect = SettingSideEffect::None;
    auto& s = SettingsManager::instance().settings();
    if (!set(keyOrAlias, val, s, &effect)) return false;
    if (save) SettingsManager::instance().save();
    if (applyCallback_) {
        const auto* d = find(keyOrAlias);
        applyCallback_(effect, d ? std::string(d->key) : keyOrAlias);
    }
    return true;
}

bool SettingRegistry::applySettingFromString(const std::string& keyOrAlias, const std::string& strVal, bool save) const {
    SettingSideEffect effect = SettingSideEffect::None;
    auto& s = SettingsManager::instance().settings();
    if (!setFromString(keyOrAlias, strVal, s, &effect)) return false;
    if (save) SettingsManager::instance().save();
    if (applyCallback_) {
        const auto* d = find(keyOrAlias);
        applyCallback_(effect, d ? std::string(d->key) : keyOrAlias);
    }
    return true;
}

bool SettingRegistry::cycleAndApply(const std::string& keyOrAlias, int delta, bool save) const {
    SettingSideEffect effect = SettingSideEffect::None;
    auto& s = SettingsManager::instance().settings();
    if (!cycleOrStep(keyOrAlias, delta, s, &effect)) return false;
    if (save) SettingsManager::instance().save();
    if (applyCallback_) {
        const auto* d = find(keyOrAlias);
        applyCallback_(effect, d ? std::string(d->key) : keyOrAlias);
    }
    return true;
}

bool SettingRegistry::resetAndApply(const std::string& keyOrAlias, bool save) const {
    SettingSideEffect effect = SettingSideEffect::None;
    auto& s = SettingsManager::instance().settings();
    if (!resetToDefault(keyOrAlias, s, &effect)) return false;
    if (save) SettingsManager::instance().save();
    if (applyCallback_) {
        const auto* d = find(keyOrAlias);
        applyCallback_(effect, d ? std::string(d->key) : keyOrAlias);
    }
    return true;
}

void SettingRegistry::registerPaletteCommands(
    CommandRegistry& registry,
    const std::unordered_set<std::string>& skipKeys
) const {
    for (const auto& d : kDescriptors) {
        if (skipKeys.count(d.key) > 0) continue;

        std::string subtitle = d.description;
        if (d.type == SettingType::Float) {
            if (d.isPercent) {
                subtitle += "  (Enter to adjust, or type " +
                    std::to_string(static_cast<int>(std::lround(d.minVal * 100.0))) + "-" +
                    std::to_string(static_cast<int>(std::lround(d.maxVal * 100.0))) + "%)";
            } else {
                subtitle += "  (Enter to adjust, or type " + formatFloatCompact(d.minVal, 2) + ".." +
                    formatFloatCompact(d.maxVal, 2) + d.unit + ")";
            }
        } else if (d.type == SettingType::Int) {
            subtitle += "  (Enter to adjust, or type number)";
        } else if (d.type == SettingType::Enum || d.type == SettingType::String) {
            subtitle += "  (Enter to choose, or type value)";
        }

        std::string kw = std::string(d.key) + " " + d.keywords + " " + categoryName(d.category);
        if (d.aliases && *d.aliases) {
            kw += " ";
            kw += d.aliases;
        }

        const char* keyPtr = d.key;
        registry.registerCommand({
            std::string("setting.") + keyPtr,
            d.title,
            std::move(subtitle),
            "",
            std::move(kw),
            d.paletteCategory,
            true,
            [this, keyPtr]() -> std::string {
                return getDisplayValue(keyPtr);
            },
            [this, keyPtr](const std::string& arg) {
                if (!arg.empty()) {
                    applySettingFromString(keyPtr, arg, true);
                } else {
                    cycleAndApply(keyPtr, 1, true);
                }
            }
        });
    }
}

std::string SettingRegistry::toJsonList(const AppSettings& s) const {
    std::ostringstream oss;
    oss << "[";
    for (size_t i = 0; i < kDescriptorCount; ++i) {
        const auto& d = kDescriptors[i];
        if (i > 0) oss << ",";
        const SettingValue val = readField(d.id, s);
        oss << "{\"key\":\"" << escapeJson(d.key) << "\""
            << ",\"title\":\"" << escapeJson(d.title) << "\""
            << ",\"category\":\"" << categoryName(d.category) << "\""
            << ",\"type\":\"" << typeName(d.type) << "\""
            << ",\"display\":\"" << escapeJson(getDisplayValue(d.key, s)) << "\"";
        if (d.type == SettingType::Bool) {
            oss << ",\"value\":" << (val.asBool() ? "true" : "false");
        } else if (d.type == SettingType::Int || d.type == SettingType::Enum) {
            oss << ",\"value\":" << val.asInt();
        } else if (d.type == SettingType::Float) {
            oss << ",\"value\":" << formatFloatCompact(val.asDouble(), 4)
                << ",\"min\":" << formatFloatCompact(d.minVal, 4)
                << ",\"max\":" << formatFloatCompact(d.maxVal, 4);
        } else {
            oss << ",\"value\":\"" << escapeJson(val.asString()) << "\"";
        }
        const auto opts = resolveOptions(d, s);
        if (!opts.empty()) {
            oss << ",\"options\":[";
            for (size_t j = 0; j < opts.size(); ++j) {
                if (j > 0) oss << ",";
                oss << "{\"id\":\"" << escapeJson(opts[j].id) << "\",\"label\":\"" << escapeJson(opts[j].label) << "\"}";
            }
            oss << "]";
        }
        oss << "}";
    }
    oss << "]";
    return oss.str();
}

std::string SettingRegistry::toJsonList() const {
    return toJsonList(SettingsManager::instance().settings());
}

} // namespace solengine
