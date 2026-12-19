#include "solengine/settings_manager.hpp"
#include "solengine/eats_asset_hooks.hpp"
#include "solengine/eats_package_loader.hpp"
#include "solengine/json_parser.hpp"
#include "solengine/solitaire_board.hpp"
#include "solengine/game_definition.hpp"
#include "solengine/procedural_background.hpp"
#include "solengine/postfx_system.hpp"
#include <fstream>
#include <sstream>
#include <filesystem>
#include <iostream>
#include <algorithm>
#include <cmath>

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#endif

namespace solengine {

namespace {

CustomCardBackConfig parseCustomCardBackJson(const json::Value& j) {
    CustomCardBackConfig cfg;
    if (!j.isObject()) return cfg;
    if (j.contains("backgroundThemeId") && j["backgroundThemeId"].isString()) {
        cfg.backgroundThemeId = j["backgroundThemeId"].asString();
    }
    if (j.contains("backgroundOptionId") && j["backgroundOptionId"].isString()) {
        cfg.backgroundOptionId = j["backgroundOptionId"].asString();
    }
    if (j.contains("fillStyle") && j["fillStyle"].isNumber()) {
        cfg.fillStyle = static_cast<CustomBackFillStyle>(
            std::clamp(j["fillStyle"].asInt(0), 0, static_cast<int>(CustomBackFillStyle::Count) - 1));
    }
    if (j.contains("frameStyle") && j["frameStyle"].isNumber()) {
        cfg.frameStyle = static_cast<CustomBackFrameStyle>(
            std::clamp(j["frameStyle"].asInt(2), 0, static_cast<int>(CustomBackFrameStyle::Count) - 1));
    }
    if (j.contains("trimFinish") && j["trimFinish"].isNumber()) {
        cfg.trimFinish = static_cast<CustomBackTrimFinish>(
            std::clamp(j["trimFinish"].asInt(0), 0, static_cast<int>(CustomBackTrimFinish::Count) - 1));
    }
    if (j.contains("centerArt") && j["centerArt"].isNumber()) {
        cfg.centerArt = static_cast<CustomBackCenterArt>(
            std::clamp(j["centerArt"].asInt(1), 0, static_cast<int>(CustomBackCenterArt::Count) - 1));
    }
    if (j.contains("centerArtMirrored") && j["centerArtMirrored"].isBool()) {
        cfg.centerArtMirrored = j["centerArtMirrored"].asBool(false);
    }
    if (j.contains("seed") && j["seed"].isNumber()) {
        cfg.seed = static_cast<uint32_t>(std::max(1, j["seed"].asInt(1)));
    }
    return cfg;
}

json::Object serializeCustomCardBackJson(const CustomCardBackConfig& cfg) {
    json::Object j;
    j["backgroundThemeId"] = cfg.backgroundThemeId;
    j["backgroundOptionId"] = cfg.backgroundOptionId;
    j["fillStyle"] = static_cast<int>(cfg.fillStyle);
    j["frameStyle"] = static_cast<int>(cfg.frameStyle);
    j["trimFinish"] = static_cast<int>(cfg.trimFinish);
    j["centerArt"] = static_cast<int>(cfg.centerArt);
    j["centerArtMirrored"] = cfg.centerArtMirrored;
    j["seed"] = static_cast<int>(cfg.seed);
    return j;
}

} // namespace

bool GameSceneProfile::empty() const noexcept {
    return !tableTheme && !tableThemeSlug && !tableThemeOption && !tableTint &&
           !postFxId && !postFxOption && !postFxIntensity && !postFxAffectUi && !showTableMarkings &&
           !deckTheme && !deckSlug && !lowPolySeed && !cardBackId && !customCardBack && !animateCardBacks &&
           !cardWear && !cardStock && !cardColorMode && !cardStyleId && !cardStyleOption && !animateCardStyles && !cardCorners && !cardDeviation &&
           !lightingPreset && !lightAngle && !lightPosX && !lightPosY && !lightHeight &&
           !shadowGobo && !lightWaver && !lightWaverSpeed &&
           !lightFlicker && !lightColorPreset && !lightMotionMode && !lightModulationMode && !goboSoftness && !goboOffsetX && !goboOffsetY && !goboScale && !goboRotation &&
           !tableOverlayPattern && !tableOverlayFinish && !tableOverlayOpacity &&
           !tableOverlayOffsetX && !tableOverlayOffsetY && !tableOverlayScale && !tableOverlayRotation && !tableOverlaySurfaceBlend && !tableOverlayBlur &&
           !cloudOpacity && !dustMotesIntensity && !rainIntensity && !snowIntensity &&
           !sceneDarkness && !lightStrength && !soundPackId && !foleyVolume && !ambienceId &&
           !ambienceVolume && !musicId && !musicVolume && !stockPosition && !autoFinish && !victoryAnimOverride;
}

SettingsManager& SettingsManager::instance() {
    static SettingsManager sInstance;
    static const bool sHooksRegistered = []() {
        registerRenderEatsAssetHooks();
        GameRegistry::instance().setFavoritePredicate([](const std::string& id) {
            return SettingsManager::instance().isFavorite(id);
        });
        return true;
    }();
    (void)sHooksRegistered;
    return sInstance;
}

std::string SettingsManager::getSettingsFilePath() const {
#if defined(_WIN32)
    const char* appData = std::getenv("APPDATA");
    if (appData && *appData) {
        std::filesystem::path p(appData);
        std::filesystem::path newP = p / "SolEngine" / "settings.json";
        std::filesystem::path oldP = p / "SolEnshaded" / "settings.json";
        if (!std::filesystem::exists(newP) && std::filesystem::exists(oldP)) {
            return oldP.string();
        }
        return newP.string();
    }
#elif !defined(__EMSCRIPTEN__)
    const char* home = std::getenv("HOME");
    if (home && *home) {
        std::filesystem::path p(home);
        std::filesystem::path newP = p / ".config" / "solengine" / "settings.json";
        std::filesystem::path oldP = p / ".config" / "solenshaded" / "settings.json";
        if (!std::filesystem::exists(newP) && std::filesystem::exists(oldP)) {
            return oldP.string();
        }
        return newP.string();
    }
#endif
    return "settings.json";
}

bool SettingsManager::load() {
    std::string content;
#if defined(__EMSCRIPTEN__)
    char* jsVal = reinterpret_cast<char*>(MAIN_THREAD_EM_ASM_PTR({
        try {
            var s = localStorage.getItem("solengine_settings") || localStorage.getItem("solenshaded_settings");
            if (!s) return 0;
            var len = lengthBytesUTF8(s) + 1;
            var buf = _malloc(len);
            stringToUTF8(s, buf, len);
            return buf;
        } catch (e) {
            return 0;
        }
    }));
    if (jsVal) {
        content = jsVal;
        free(jsVal);
    }
#else
    std::string path = getSettingsFilePath();
    try {
        std::ifstream ifs(path);
        if (ifs.is_open()) {
            std::stringstream ss;
            ss << ifs.rdbuf();
            content = ss.str();
        }
    } catch (...) {}
#endif

    if (content.empty()) {
        return false;
    }

    try {
        json::Value root = json::parse(content);
        if (!root.isObject()) return false;

        if (root.contains("game") && root["game"].isObject()) {
            const auto& g = root["game"];
            settings_.variant = static_cast<GameVariant>(std::clamp(g["variant"].asInt(0), 0, static_cast<int>(GameVariant::CustomScript)));
            if (g.contains("gameId") && g["gameId"].isString()) {
                settings_.lastGameId = g["gameId"].asString();
            }
            settings_.randomizeOnNewDeal = g["randomizeOnNewDeal"].asBool(true);
            settings_.guaranteeSolvable = g["guaranteeSolvable"].asBool(true);
            settings_.libraryClassicView = g["libraryClassicView"].asBool(true);
            if (g.contains("librarySortMode") && g["librarySortMode"].isString() && !g["librarySortMode"].asString().empty()) {
                settings_.librarySortMode = g["librarySortMode"].asString();
            }
            settings_.statCardMode = std::clamp(g["statCardMode"].asInt(0), 0, 2);
            settings_.lastSeed = g["lastSeed"].asUInt(2026u);
            settings_.autoFinish = g["autoFinish"].asBool(true);
            settings_.autoPlayProfiles = makeDefaultAutoPlayProfiles();
            if (g.contains("autoPlayProfiles") && g["autoPlayProfiles"].isObject()) {
                const auto& apObj = g["autoPlayProfiles"];
                for (size_t i = 0; i < kAutoPlayContextCount; ++i) {
                    const AutoPlayContext ctx = static_cast<AutoPlayContext>(i);
                    const char* key = autoPlayContextKey(ctx);
                    if (apObj.contains(key) && apObj[key].isObject()) {
                        const auto& po = apObj[key];
                        AutoPlayProfile& p = settings_.autoPlayProfiles[i];
                        const AutoPlayProfile def = defaultAutoPlayProfile(ctx);
                        p.speed = static_cast<AutoPlaySpeed>(std::clamp(
                            po["speed"].asInt(static_cast<int>(def.speed)),
                            0,
                            static_cast<int>(AutoPlaySpeed::Cascade)
                        ));
                        p.fxEnabled = po["fxEnabled"].asBool(def.fxEnabled);
                        p.fxOutline = po["fxOutline"].asBool(def.fxOutline);
                        p.fxDim = po["fxDim"].asBool(def.fxDim);
                        p.fxParticles = po["fxParticles"].asBool(def.fxParticles);
                        p.fxZoomPan = po["fxZoomPan"].asBool(def.fxZoomPan);
                        p.fxRuleNotes = po["fxRuleNotes"].asBool(def.fxRuleNotes);
                        p.showMoveTrails = po["showMoveTrails"].asBool(def.showMoveTrails);
                        p.showTransportBar = po["showTransportBar"].asBool(def.showTransportBar);
                    }
                }
            } else if (g.contains("autoPlayFxEnabled")) {
                // One-time migration from legacy global Auto-Play FX flags into the Show Me profile
                AutoPlayProfile& showMe = settings_.autoPlayProfile(AutoPlayContext::ShowMe);
                showMe.fxEnabled = g["autoPlayFxEnabled"].asBool(true);
                showMe.fxOutline = g["autoPlayFxOutline"].asBool(true);
                showMe.fxDim = g["autoPlayFxDim"].asBool(true);
                showMe.fxParticles = g["autoPlayFxParticles"].asBool(true);
                showMe.fxZoomPan = g["autoPlayFxZoomPan"].asBool(true);
                showMe.fxRuleNotes = g["autoPlayFxRuleNotes"].asBool(true);
            }
            settings_.victoryAnimOverride = static_cast<VictoryAnimOverride>(
                std::clamp(g["victoryAnimOverride"].asInt(static_cast<int>(VictoryAnimOverride::SpiralVortex)), 0, static_cast<int>(VictoryAnimOverride::Fireworks)));
        }

        if (root.contains("appearance") && root["appearance"].isObject()) {
            const auto& a = root["appearance"];
            settings_.tableTheme = static_cast<TableThemeId>(std::clamp(a["tableTheme"].asInt(0), 0, static_cast<int>(TableThemeId::Count) - 1));
            if (a.contains("tableThemeSlug") && a["tableThemeSlug"].isString()) {
                settings_.tableThemeSlug = a["tableThemeSlug"].asString();
            }
            if (a.contains("tableThemeOption") && a["tableThemeOption"].isString()) {
                settings_.tableThemeOption = a["tableThemeOption"].asString();
            }
            if (a.contains("tableThemeOptions") && a["tableThemeOptions"].isObject()) {
                for (const auto& [k, v] : a["tableThemeOptions"].asObject()) {
                    if (v.isString()) {
                        settings_.tableThemeOptions[k] = v.asString();
                    }
                }
            }
            if (a.contains("postFxId") && a["postFxId"].isString()) {
                settings_.postFxId = a["postFxId"].asString();
            }
            if (a.contains("postFxOption") && a["postFxOption"].isString()) {
                settings_.postFxOption = a["postFxOption"].asString();
            }
            if (a.contains("postFxOptions") && a["postFxOptions"].isObject()) {
                for (const auto& [k, v] : a["postFxOptions"].asObject()) {
                    if (v.isString()) {
                        settings_.postFxOptions[k] = v.asString();
                    }
                }
            }
            if (a.contains("postFxIntensity") && a["postFxIntensity"].isNumber()) {
                settings_.postFxIntensity = std::clamp(a["postFxIntensity"].asFloat(1.0f), 0.0f, 1.0f);
            }
            if (a.contains("postFxAffectUi") && a["postFxAffectUi"].isBool()) {
                settings_.postFxAffectUi = a["postFxAffectUi"].asBool(false);
            }
            if (a.contains("renderResolution")) {
                if (a["renderResolution"].isString()) {
                    const std::string rs = a["renderResolution"].asString();
                    if (rs == "native") settings_.renderResolution = RenderResolutionMode::Native;
                    else if (rs == "1080p") settings_.renderResolution = RenderResolutionMode::Res1080p;
                    else if (rs == "720p") settings_.renderResolution = RenderResolutionMode::Res720p;
                    else if (rs == "540p") settings_.renderResolution = RenderResolutionMode::Res540p;
                    else if (rs == "pixel_720p" || rs == "pixel720p") settings_.renderResolution = RenderResolutionMode::Pixel720p;
                    else if (rs == "pixel_360p" || rs == "pixel360p") settings_.renderResolution = RenderResolutionMode::Pixel360p;
                    else settings_.renderResolution = RenderResolutionMode::Auto;
                } else if (a["renderResolution"].isNumber()) {
                    int rv = std::clamp(a["renderResolution"].asInt(0), 0, static_cast<int>(RenderResolutionMode::Count) - 1);
                    settings_.renderResolution = static_cast<RenderResolutionMode>(rv);
                }
            }
            if (a.contains("tableTint") && a["tableTint"].isString()) {
                settings_.tableTint = parseTableTint(a["tableTint"].asString());
            } else if (a.contains("tableTint") && a["tableTint"].isNumber()) {
                int tVal = a["tableTint"].asInt(0);
                if (tVal >= 0 && tVal < static_cast<int>(TableTintPreset::Count)) {
                    settings_.tableTint = static_cast<TableTintPreset>(tVal);
                }
            }
            settings_.deckTheme = static_cast<DeckThemeId>(std::clamp(a["deckTheme"].asInt(0), 0, static_cast<int>(DeckThemeId::Count) - 1));
            settings_.deckSlug = (a.contains("deckSlug") && a["deckSlug"].isString()) ? a["deckSlug"].asString() : "";
            settings_.customDeckPath = (a.contains("customDeckPath") && a["customDeckPath"].isString()) ? a["customDeckPath"].asString() : "";
            settings_.lowPolySeed = static_cast<uint32_t>(std::max(1, a["lowPolySeed"].asInt(15)));
            settings_.cardBackId = (a.contains("cardBackId") && a["cardBackId"].isString()) ? a["cardBackId"].asString() : "classic_atelier";
            if (a.contains("customCardBack") && a["customCardBack"].isObject()) {
                settings_.customCardBack = parseCustomCardBackJson(a["customCardBack"]);
            }
            if (a.contains("animateCardBacks") && a["animateCardBacks"].isBool()) {
                settings_.animateCardBacks = a["animateCardBacks"].asBool(false);
            }
            settings_.guiTheme = GuiThemeStyle::ClockworkEngine;
            if (a.contains("dragTrailSpeed") && a["dragTrailSpeed"].isNumber()) {
                settings_.dragTrailSpeed = std::clamp(a["dragTrailSpeed"].asFloat(0.50f), 0.0f, 1.0f);
            }
            if (a.contains("helpFontScale") && a["helpFontScale"].isNumber()) {
                settings_.helpFontScale = std::clamp(a["helpFontScale"].asFloat(1.0f), 0.85f, 1.35f);
            }
            settings_.cardWear = static_cast<CardWearLevel>(std::clamp(a["cardWear"].asInt(static_cast<int>(CardWearLevel::Pristine)), 0, static_cast<int>(CardWearLevel::Count) - 1));
            settings_.cardStock = static_cast<CardStock>(std::clamp(a["cardStock"].asInt(static_cast<int>(CardStock::None)), 0, static_cast<int>(CardStock::Count) - 1));
            if (a.contains("cardColorMode") && a["cardColorMode"].isNumber()) {
                settings_.cardColorMode = static_cast<CardColorMode>(std::clamp(a["cardColorMode"].asInt(0), 0, static_cast<int>(CardColorMode::Count) - 1));
            }
            if (a.contains("cardStyleId") && a["cardStyleId"].isString()) {
                settings_.cardStyleId = a["cardStyleId"].asString();
                if (settings_.cardStyleId.empty()) settings_.cardStyleId = "none";
            }
            if (a.contains("cardStyleOption") && a["cardStyleOption"].isString()) {
                settings_.cardStyleOption = a["cardStyleOption"].asString();
            }
            if (a.contains("animateCardStyles") && a["animateCardStyles"].isBool()) {
                settings_.animateCardStyles = a["animateCardStyles"].asBool(false);
            }
            if (settings_.cardStyleId == "none" && settings_.cardColorMode != CardColorMode::None) {
                static constexpr const char* kLegacyMap[] = {
                    "", "four_color", "dark_invert", "noir_red", "noir_gold",
                    "monochrome", "warm_sepia", "colorblind_safe", "high_contrast"
                };
                int cm = static_cast<int>(settings_.cardColorMode);
                if (cm > 0 && cm < 9) {
                    settings_.cardStyleId = "color_effects";
                    settings_.cardStyleOption = kLegacyMap[cm];
                }
                settings_.cardColorMode = CardColorMode::None;
            }
            settings_.cardCorners = static_cast<CardCornerStyle>(std::clamp(a["cardCorners"].asInt(static_cast<int>(CardCornerStyle::Round)), 0, static_cast<int>(CardCornerStyle::Count) - 1));
            settings_.cardDeviation = std::clamp(a["cardDeviation"].asFloat(0.25f), 0.0f, 1.0f);
            settings_.layoutMode = static_cast<ResponsiveLayoutMode>(std::clamp(a["layoutMode"].asInt(0), 0, 2));
            settings_.stockPosition = static_cast<StockPosition>(std::clamp(a["stockPosition"].asInt(0), 0, 3));
            if (a.contains("aaMode") && a["aaMode"].isNumber()) {
                settings_.aaMode = (a["aaMode"].asInt(4) >= 4) ? 4 : 1;
            }
            settings_.preferLowPowerGpu = a["preferLowPowerGpu"].asBool(false);
            settings_.lightingPreset = static_cast<LightingPreset>(std::clamp(a["lightingPreset"].asInt(static_cast<int>(LightingPreset::StudioSteady)), 0, 8));
            settings_.lightAngle = static_cast<LightAngle>(std::clamp(a["lightAngle"].asInt(0), 0, static_cast<int>(LightAngle::Count) - 1));
            {
                float px = 0.50f, py = 0.28f, pz = 550.0f;
                DynamicLightController::getPresetPosition(settings_.lightAngle, px, py, pz);
                settings_.lightPosX = std::clamp(a["lightPosX"].asFloat(px), -0.40f, 1.40f);
                settings_.lightPosY = std::clamp(a["lightPosY"].asFloat(py), -0.40f, 1.40f);
                settings_.lightHeight = std::clamp(a["lightHeight"].asFloat(pz), 160.0f, 700.0f);
            }
            settings_.shadowGobo = static_cast<ShadowGobo>(std::clamp(a["shadowGobo"].asInt(0), 0, static_cast<int>(ShadowGobo::Count) - 1));
            settings_.lightWaver = std::clamp(a["lightWaver"].asFloat(0.0f), 0.0f, 1.0f);
            settings_.lightWaverSpeed = std::clamp(a["lightWaverSpeed"].asFloat(0.35f), 0.0f, 1.0f);
            settings_.lightFlicker = std::clamp(a["lightFlicker"].asFloat(0.0f), 0.0f, 1.0f);
            if (a.contains("lightColorPreset") && a["lightColorPreset"].isNumber()) {
                settings_.lightColorPreset = static_cast<uint8_t>(std::clamp(a["lightColorPreset"].asInt(0), 0, 10));
            }
            if (a.contains("lightMotionMode") && a["lightMotionMode"].isNumber()) {
                settings_.lightMotionMode = static_cast<uint8_t>(std::clamp(a["lightMotionMode"].asInt(0), 0, 3));
            }
            if (a.contains("lightModulationMode") && a["lightModulationMode"].isNumber()) {
                settings_.lightModulationMode = static_cast<uint8_t>(std::clamp(a["lightModulationMode"].asInt(0), 0, 3));
            }
            settings_.goboSoftness = std::clamp(a["goboSoftness"].asFloat(0.45f), 0.05f, 1.0f);
            settings_.goboOffsetX = std::clamp(a["goboOffsetX"].asFloat(0.0f), -0.75f, 0.75f);
            settings_.goboOffsetY = std::clamp(a["goboOffsetY"].asFloat(0.0f), -0.75f, 0.75f);
            settings_.goboScale = std::clamp(a["goboScale"].asFloat(1.0f), 0.40f, 2.50f);
            settings_.goboRotation = std::clamp(a["goboRotation"].asFloat(0.0f), -180.0f, 180.0f);
            settings_.tableOverlayPattern = static_cast<uint8_t>(std::clamp(a["tableOverlayPattern"].asInt(0), 0, 5));
            settings_.tableOverlayFinish = static_cast<uint8_t>(std::clamp(a["tableOverlayFinish"].asInt(0), 0, 5));
            settings_.tableOverlayOpacity = std::clamp(a["tableOverlayOpacity"].asFloat(0.36f), 0.0f, 1.0f);
            settings_.tableOverlayOffsetX = std::clamp(a["tableOverlayOffsetX"].asFloat(0.0f), -0.75f, 0.75f);
            settings_.tableOverlayOffsetY = std::clamp(a["tableOverlayOffsetY"].asFloat(0.0f), -0.75f, 0.75f);
            settings_.tableOverlayScale = std::clamp(a["tableOverlayScale"].asFloat(1.0f), 0.40f, 2.50f);
            settings_.tableOverlayRotation = std::clamp(a["tableOverlayRotation"].asFloat(0.0f), -180.0f, 180.0f);
            settings_.tableOverlaySurfaceBlend = std::clamp(a["tableOverlaySurfaceBlend"].asFloat(0.65f), 0.0f, 1.0f);
            settings_.tableOverlayBlur = std::clamp(a["tableOverlayBlur"].asFloat(0.25f), 0.0f, 1.0f);
            settings_.cloudOpacity = std::clamp(a["cloudOpacity"].asFloat(0.0f), 0.0f, 1.0f);
            settings_.dustMotesIntensity = std::clamp(a["dustMotesIntensity"].asFloat(0.0f), 0.0f, 1.0f);
            settings_.rainIntensity = std::clamp(a["rainIntensity"].asFloat(0.0f), 0.0f, 1.0f);
            settings_.snowIntensity = std::clamp(a["snowIntensity"].asFloat(0.0f), 0.0f, 1.0f);
            settings_.sceneDarkness = std::clamp(a["sceneDarkness"].asFloat(0.22f), 0.0f, 0.85f);
            settings_.lightStrength = std::clamp(a["lightStrength"].asFloat(1.20f), 0.0f, 2.0f);
            settings_.menuAnchor = static_cast<MenuAnchor>(std::clamp(a["menuAnchor"].asInt(0), 0, 3));
            settings_.menuFlowVertical = a["menuFlowVertical"].asBool(false);
            settings_.menuDisplayMode = static_cast<MenuDisplayMode>(std::clamp(a["menuDisplayMode"].asInt(0), 0, 2));
            settings_.toolbarScale = static_cast<ToolbarScale>(std::clamp(a["toolbarScale"].asInt(static_cast<int>(ToolbarScale::Regular)), 0, 2));
            settings_.toolbarItems = static_cast<uint32_t>(a["toolbarItems"].asInt(static_cast<int>(ToolbarItem_Default)));
            settings_.showTableMarkings = a["showTableMarkings"].asBool(true);
        }

        if (root.contains("favorites") && root["favorites"].isArray()) {
            settings_.favorites.clear();
            for (const auto& item : root["favorites"].asArray()) {
                if (item.isString() && !item.asString().empty()) {
                    settings_.favorites.push_back(item.asString());
                }
            }
        }

        if (root.contains("recentGameIds") && root["recentGameIds"].isArray()) {
            settings_.recentGameIds.clear();
            for (const auto& item : root["recentGameIds"].asArray()) {
                if (item.isString() && !item.asString().empty()) {
                    const std::string id = item.asString();
                    if (std::find(settings_.recentGameIds.begin(), settings_.recentGameIds.end(), id) == settings_.recentGameIds.end()) {
                        settings_.recentGameIds.push_back(id);
                    }
                    if (settings_.recentGameIds.size() >= 50) break;
                }
            }
        }

        if (root.contains("audio") && root["audio"].isObject()) {
            const auto& au = root["audio"];
            if (au.contains("foleyVolume") && au["foleyVolume"].isNumber()) {
                settings_.foleyVolume = std::clamp(au["foleyVolume"].asFloat(0.85f), 0.0f, 1.0f);
            } else {
                settings_.foleyVolume = std::clamp(au["masterVolume"].asFloat(0.85f), 0.0f, 1.0f);
            }
            settings_.muted = au["muted"].asBool(false);
            settings_.shuffleStyle = static_cast<ShuffleStyle>(std::clamp(au["shuffleStyle"].asInt(0), 0, 1));
            if (au.contains("soundPackId") && au["soundPackId"].isString() && !au["soundPackId"].asString().empty()) {
                settings_.soundPackId = au["soundPackId"].asString();
            }
            if (au.contains("ambienceId") && au["ambienceId"].isString() && !au["ambienceId"].asString().empty()) {
                settings_.ambienceId = au["ambienceId"].asString();
            }
            settings_.ambienceVolume = std::clamp(au["ambienceVolume"].asFloat(0.55f), 0.0f, 1.0f);
            if (au.contains("musicId") && au["musicId"].isString() && !au["musicId"].asString().empty()) {
                settings_.musicId = au["musicId"].asString();
            }
            settings_.musicVolume = std::clamp(au["musicVolume"].asFloat(0.45f), 0.0f, 1.0f);
            settings_.musicPlayMode = static_cast<MusicPlayMode>(std::clamp(au["musicPlayMode"].asInt(0), 0, 2));
            settings_.musicPlaylist.clear();
            if (au.contains("musicPlaylist") && au["musicPlaylist"].isArray()) {
                for (const auto& item : au["musicPlaylist"].asArray()) {
                    if (item.isString() && !item.asString().empty() && item.asString() != "off") {
                        settings_.musicPlaylist.push_back(item.asString());
                    }
                }
            }
            if (au.contains("ambienceLayerLevels") && au["ambienceLayerLevels"].isObject()) {
                settings_.ambienceLayerLevels.clear();
                for (const auto& [ambId, layersVal] : au["ambienceLayerLevels"].asObject()) {
                    if (ambId.empty() || !layersVal.isObject()) continue;
                    std::unordered_map<std::string, float> layerMap;
                    for (const auto& [layerId, gainVal] : layersVal.asObject()) {
                        if (!layerId.empty()) {
                            layerMap[layerId] = std::clamp(gainVal.asFloat(1.0f), 0.0f, AudioFoleyEngine::kMaxAmbienceLayerGain);
                        }
                    }
                    if (!layerMap.empty()) {
                        settings_.ambienceLayerLevels[ambId] = std::move(layerMap);
                    }
                }
            }
        }

        if (root.contains("defaultPresetId") && root["defaultPresetId"].isString()) {
            settings_.defaultPresetId = root["defaultPresetId"].asString();
        }

        if (root.contains("presetOrder") && root["presetOrder"].isArray()) {
            settings_.presetOrder.clear();
            for (const auto& item : root["presetOrder"].asArray()) {
                if (item.isString() && !item.asString().empty()) {
                    settings_.presetOrder.push_back(item.asString());
                }
            }
            if (!presets_.empty()) {
                applyPresetOrder();
            }
        }

        if (root.contains("gamePresets") && root["gamePresets"].isObject()) {
            settings_.gamePresets.clear();
            for (const auto& [gameId, pId] : root["gamePresets"].asObject()) {
                if (!gameId.empty() && pId.isString() && !pId.asString().empty()) {
                    settings_.gamePresets[gameId] = pId.asString();
                }
            }
        }

        if (root.contains("disabledLayoutFamilies") && root["disabledLayoutFamilies"].isObject()) {
            settings_.disabledLayoutFamilies.clear();
            for (const auto& [gameId, arrVal] : root["disabledLayoutFamilies"].asObject()) {
                if (gameId.empty() || !arrVal.isArray()) continue;
                std::vector<std::string> list;
                for (const auto& item : arrVal.asArray()) {
                    if (item.isString() && !item.asString().empty()) {
                        list.push_back(item.asString());
                    }
                }
                if (!list.empty()) {
                    settings_.disabledLayoutFamilies[gameId] = std::move(list);
                }
            }
        }

        if (root.contains("gameProfiles") && root["gameProfiles"].isObject()) {
            settings_.gameProfiles.clear();
            for (const auto& [gameId, pVal] : root["gameProfiles"].asObject()) {
                if (!pVal.isObject() || gameId.empty()) continue;
                GameSceneProfile prof;
                if (pVal.contains("tableTheme") && pVal["tableTheme"].isNumber()) {
                    prof.tableTheme = static_cast<TableThemeId>(std::clamp(pVal["tableTheme"].asInt(0), 0, static_cast<int>(TableThemeId::Count) - 1));
                }
                if (pVal.contains("tableThemeSlug") && pVal["tableThemeSlug"].isString()) {
                    prof.tableThemeSlug = pVal["tableThemeSlug"].asString();
                }
                if (pVal.contains("tableThemeOption") && pVal["tableThemeOption"].isString()) {
                    prof.tableThemeOption = pVal["tableThemeOption"].asString();
                }
                if (pVal.contains("tableTint")) {
                    if (pVal["tableTint"].isString()) prof.tableTint = parseTableTint(pVal["tableTint"].asString());
                    else if (pVal["tableTint"].isNumber()) {
                        int tv = pVal["tableTint"].asInt(0);
                        if (tv >= 0 && tv < static_cast<int>(TableTintPreset::Count)) prof.tableTint = static_cast<TableTintPreset>(tv);
                    }
                }
                if (pVal.contains("postFxId") && pVal["postFxId"].isString()) prof.postFxId = pVal["postFxId"].asString();
                if (pVal.contains("postFxOption") && pVal["postFxOption"].isString()) prof.postFxOption = pVal["postFxOption"].asString();
                if (pVal.contains("postFxIntensity") && pVal["postFxIntensity"].isNumber()) {
                    prof.postFxIntensity = std::clamp(pVal["postFxIntensity"].asFloat(1.0f), 0.0f, 1.0f);
                }
                if (pVal.contains("postFxAffectUi") && pVal["postFxAffectUi"].isBool()) {
                    prof.postFxAffectUi = pVal["postFxAffectUi"].asBool(false);
                }
                if (pVal.contains("showTableMarkings") && pVal["showTableMarkings"].isBool()) {
                    prof.showTableMarkings = pVal["showTableMarkings"].asBool(true);
                }
                if (pVal.contains("deckTheme") && pVal["deckTheme"].isNumber()) {
                    prof.deckTheme = static_cast<DeckThemeId>(std::clamp(pVal["deckTheme"].asInt(0), 0, static_cast<int>(DeckThemeId::Count) - 1));
                }
                if (pVal.contains("deckSlug") && pVal["deckSlug"].isString()) prof.deckSlug = pVal["deckSlug"].asString();
                if (pVal.contains("lowPolySeed") && pVal["lowPolySeed"].isNumber()) {
                    prof.lowPolySeed = static_cast<uint32_t>(std::max(1, pVal["lowPolySeed"].asInt(42)));
                }
                if (pVal.contains("cardBackId") && pVal["cardBackId"].isString()) prof.cardBackId = pVal["cardBackId"].asString();
                if (pVal.contains("customCardBack") && pVal["customCardBack"].isObject()) {
                    prof.customCardBack = parseCustomCardBackJson(pVal["customCardBack"]);
                }
                if (pVal.contains("animateCardBacks") && pVal["animateCardBacks"].isBool()) {
                    prof.animateCardBacks = pVal["animateCardBacks"].asBool(false);
                }
                if (pVal.contains("cardWear") && pVal["cardWear"].isNumber()) {
                    prof.cardWear = static_cast<CardWearLevel>(std::clamp(pVal["cardWear"].asInt(0), 0, static_cast<int>(CardWearLevel::Count) - 1));
                }
                if (pVal.contains("cardStock") && pVal["cardStock"].isNumber()) {
                    prof.cardStock = static_cast<CardStock>(std::clamp(pVal["cardStock"].asInt(0), 0, static_cast<int>(CardStock::Count) - 1));
                }
                if (pVal.contains("cardColorMode") && pVal["cardColorMode"].isNumber()) {
                    prof.cardColorMode = static_cast<CardColorMode>(std::clamp(pVal["cardColorMode"].asInt(0), 0, static_cast<int>(CardColorMode::Count) - 1));
                }
                if (pVal.contains("cardStyleId") && pVal["cardStyleId"].isString()) {
                    prof.cardStyleId = pVal["cardStyleId"].asString();
                }
                if (pVal.contains("cardStyleOption") && pVal["cardStyleOption"].isString()) {
                    prof.cardStyleOption = pVal["cardStyleOption"].asString();
                }
                if (pVal.contains("animateCardStyles") && pVal["animateCardStyles"].isBool()) {
                    prof.animateCardStyles = pVal["animateCardStyles"].asBool(false);
                }
                if (pVal.contains("cardCorners") && pVal["cardCorners"].isNumber()) {
                    prof.cardCorners = static_cast<CardCornerStyle>(std::clamp(pVal["cardCorners"].asInt(0), 0, static_cast<int>(CardCornerStyle::Count) - 1));
                }
                if (pVal.contains("cardDeviation") && pVal["cardDeviation"].isNumber()) {
                    prof.cardDeviation = std::clamp(pVal["cardDeviation"].asFloat(0.5f), 0.0f, 1.0f);
                }
                if (pVal.contains("lightingPreset") && pVal["lightingPreset"].isNumber()) {
                    prof.lightingPreset = static_cast<LightingPreset>(std::clamp(pVal["lightingPreset"].asInt(0), 0, 8));
                }
                if (pVal.contains("lightAngle") && pVal["lightAngle"].isNumber()) {
                    prof.lightAngle = static_cast<LightAngle>(std::clamp(pVal["lightAngle"].asInt(0), 0, static_cast<int>(LightAngle::Count) - 1));
                }
                if (pVal.contains("lightPosX") && pVal["lightPosX"].isNumber()) prof.lightPosX = std::clamp(pVal["lightPosX"].asFloat(0.50f), -0.40f, 1.40f);
                if (pVal.contains("lightPosY") && pVal["lightPosY"].isNumber()) prof.lightPosY = std::clamp(pVal["lightPosY"].asFloat(0.28f), -0.40f, 1.40f);
                if (pVal.contains("lightHeight") && pVal["lightHeight"].isNumber()) prof.lightHeight = std::clamp(pVal["lightHeight"].asFloat(360.0f), 160.0f, 700.0f);
                if (pVal.contains("shadowGobo") && pVal["shadowGobo"].isNumber()) {
                    prof.shadowGobo = static_cast<ShadowGobo>(std::clamp(pVal["shadowGobo"].asInt(0), 0, static_cast<int>(ShadowGobo::Count) - 1));
                }
                if (pVal.contains("lightWaver") && pVal["lightWaver"].isNumber()) prof.lightWaver = std::clamp(pVal["lightWaver"].asFloat(0.5f), 0.0f, 1.0f);
                if (pVal.contains("lightWaverSpeed") && pVal["lightWaverSpeed"].isNumber()) prof.lightWaverSpeed = std::clamp(pVal["lightWaverSpeed"].asFloat(0.35f), 0.0f, 1.0f);
                if (pVal.contains("lightFlicker") && pVal["lightFlicker"].isNumber()) prof.lightFlicker = std::clamp(pVal["lightFlicker"].asFloat(0.0f), 0.0f, 1.0f);
                if (pVal.contains("lightColorPreset") && pVal["lightColorPreset"].isNumber()) prof.lightColorPreset = static_cast<uint8_t>(std::clamp(pVal["lightColorPreset"].asInt(0), 0, 10));
                if (pVal.contains("lightMotionMode") && pVal["lightMotionMode"].isNumber()) prof.lightMotionMode = static_cast<uint8_t>(std::clamp(pVal["lightMotionMode"].asInt(0), 0, 3));
                if (pVal.contains("lightModulationMode") && pVal["lightModulationMode"].isNumber()) prof.lightModulationMode = static_cast<uint8_t>(std::clamp(pVal["lightModulationMode"].asInt(0), 0, 3));
                if (pVal.contains("goboSoftness") && pVal["goboSoftness"].isNumber()) prof.goboSoftness = std::clamp(pVal["goboSoftness"].asFloat(0.45f), 0.05f, 1.0f);
                if (pVal.contains("goboOffsetX") && pVal["goboOffsetX"].isNumber()) prof.goboOffsetX = std::clamp(pVal["goboOffsetX"].asFloat(0.0f), -0.75f, 0.75f);
                if (pVal.contains("goboOffsetY") && pVal["goboOffsetY"].isNumber()) prof.goboOffsetY = std::clamp(pVal["goboOffsetY"].asFloat(0.0f), -0.75f, 0.75f);
                if (pVal.contains("goboScale") && pVal["goboScale"].isNumber()) prof.goboScale = std::clamp(pVal["goboScale"].asFloat(1.0f), 0.40f, 2.50f);
                if (pVal.contains("goboRotation") && pVal["goboRotation"].isNumber()) prof.goboRotation = std::clamp(pVal["goboRotation"].asFloat(0.0f), -180.0f, 180.0f);
                if (pVal.contains("tableOverlayPattern") && pVal["tableOverlayPattern"].isNumber()) prof.tableOverlayPattern = static_cast<uint8_t>(std::clamp(pVal["tableOverlayPattern"].asInt(0), 0, 5));
                if (pVal.contains("tableOverlayFinish") && pVal["tableOverlayFinish"].isNumber()) prof.tableOverlayFinish = static_cast<uint8_t>(std::clamp(pVal["tableOverlayFinish"].asInt(0), 0, 5));
                if (pVal.contains("tableOverlayOpacity") && pVal["tableOverlayOpacity"].isNumber()) prof.tableOverlayOpacity = std::clamp(pVal["tableOverlayOpacity"].asFloat(0.36f), 0.0f, 1.0f);
                if (pVal.contains("tableOverlayOffsetX") && pVal["tableOverlayOffsetX"].isNumber()) prof.tableOverlayOffsetX = std::clamp(pVal["tableOverlayOffsetX"].asFloat(0.0f), -0.75f, 0.75f);
                if (pVal.contains("tableOverlayOffsetY") && pVal["tableOverlayOffsetY"].isNumber()) prof.tableOverlayOffsetY = std::clamp(pVal["tableOverlayOffsetY"].asFloat(0.0f), -0.75f, 0.75f);
                if (pVal.contains("tableOverlayScale") && pVal["tableOverlayScale"].isNumber()) prof.tableOverlayScale = std::clamp(pVal["tableOverlayScale"].asFloat(1.0f), 0.40f, 2.50f);
                if (pVal.contains("tableOverlayRotation") && pVal["tableOverlayRotation"].isNumber()) prof.tableOverlayRotation = std::clamp(pVal["tableOverlayRotation"].asFloat(0.0f), -180.0f, 180.0f);
                if (pVal.contains("tableOverlaySurfaceBlend") && pVal["tableOverlaySurfaceBlend"].isNumber()) prof.tableOverlaySurfaceBlend = std::clamp(pVal["tableOverlaySurfaceBlend"].asFloat(0.65f), 0.0f, 1.0f);
                if (pVal.contains("tableOverlayBlur") && pVal["tableOverlayBlur"].isNumber()) prof.tableOverlayBlur = std::clamp(pVal["tableOverlayBlur"].asFloat(0.25f), 0.0f, 1.0f);
                if (pVal.contains("cloudOpacity") && pVal["cloudOpacity"].isNumber()) prof.cloudOpacity = std::clamp(pVal["cloudOpacity"].asFloat(0.0f), 0.0f, 1.0f);
                if (pVal.contains("dustMotesIntensity") && pVal["dustMotesIntensity"].isNumber()) prof.dustMotesIntensity = std::clamp(pVal["dustMotesIntensity"].asFloat(0.0f), 0.0f, 1.0f);
                if (pVal.contains("rainIntensity") && pVal["rainIntensity"].isNumber()) prof.rainIntensity = std::clamp(pVal["rainIntensity"].asFloat(0.0f), 0.0f, 1.0f);
                if (pVal.contains("snowIntensity") && pVal["snowIntensity"].isNumber()) prof.snowIntensity = std::clamp(pVal["snowIntensity"].asFloat(0.0f), 0.0f, 1.0f);
                if (pVal.contains("sceneDarkness") && pVal["sceneDarkness"].isNumber()) prof.sceneDarkness = std::clamp(pVal["sceneDarkness"].asFloat(0.22f), 0.0f, 0.85f);
                if (pVal.contains("lightStrength") && pVal["lightStrength"].isNumber()) prof.lightStrength = std::clamp(pVal["lightStrength"].asFloat(1.20f), 0.0f, 2.0f);
                if (pVal.contains("soundPackId") && pVal["soundPackId"].isString()) prof.soundPackId = pVal["soundPackId"].asString();
                if (pVal.contains("foleyVolume") && pVal["foleyVolume"].isNumber()) prof.foleyVolume = std::clamp(pVal["foleyVolume"].asFloat(0.85f), 0.0f, 1.0f);
                if (pVal.contains("ambienceId") && pVal["ambienceId"].isString()) prof.ambienceId = pVal["ambienceId"].asString();
                if (pVal.contains("ambienceVolume") && pVal["ambienceVolume"].isNumber()) prof.ambienceVolume = std::clamp(pVal["ambienceVolume"].asFloat(0.55f), 0.0f, 1.0f);
                if (pVal.contains("musicId") && pVal["musicId"].isString()) prof.musicId = pVal["musicId"].asString();
                if (pVal.contains("musicVolume") && pVal["musicVolume"].isNumber()) prof.musicVolume = std::clamp(pVal["musicVolume"].asFloat(0.45f), 0.0f, 1.0f);
                if (pVal.contains("stockPosition") && pVal["stockPosition"].isNumber()) prof.stockPosition = static_cast<StockPosition>(std::clamp(pVal["stockPosition"].asInt(0), 0, 3));
                if (pVal.contains("autoFinish") && pVal["autoFinish"].isBool()) prof.autoFinish = pVal["autoFinish"].asBool(true);
                if (pVal.contains("victoryAnimOverride") && pVal["victoryAnimOverride"].isNumber()) {
                    prof.victoryAnimOverride = static_cast<VictoryAnimOverride>(std::clamp(pVal["victoryAnimOverride"].asInt(0), 0, static_cast<int>(VictoryAnimOverride::Fireworks)));
                }
                if (!prof.empty()) {
                    settings_.gameProfiles[gameId] = std::move(prof);
                }
            }
        }

        std::cout << "[SolEngine] Loaded settings successfully.\n";
        return true;
    } catch (...) {
        return false;
    }
}

bool SettingsManager::save() {
    json::Object root;
    root["version"] = 1;

    json::Object g;
    g["variant"] = static_cast<int>(settings_.variant);
    if (!settings_.lastGameId.empty()) {
        g["gameId"] = settings_.lastGameId;
    }
    g["randomizeOnNewDeal"] = settings_.randomizeOnNewDeal;
    g["guaranteeSolvable"] = settings_.guaranteeSolvable;
    if (!settings_.libraryClassicView) {
        g["libraryClassicView"] = false;
    }
    if (!settings_.librarySortMode.empty() && settings_.librarySortMode != "name_asc") {
        g["librarySortMode"] = settings_.librarySortMode;
    }
    g["statCardMode"] = settings_.statCardMode;
    g["lastSeed"] = static_cast<double>(settings_.lastSeed);
    g["autoFinish"] = settings_.autoFinish;
    {
        json::Object apObj;
        for (size_t i = 0; i < kAutoPlayContextCount; ++i) {
            const AutoPlayContext ctx = static_cast<AutoPlayContext>(i);
            const AutoPlayProfile& p = settings_.autoPlayProfiles[i];
            json::Object po;
            po["speed"] = static_cast<int>(p.speed);
            po["fxEnabled"] = p.fxEnabled;
            po["fxOutline"] = p.fxOutline;
            po["fxDim"] = p.fxDim;
            po["fxParticles"] = p.fxParticles;
            po["fxZoomPan"] = p.fxZoomPan;
            po["fxRuleNotes"] = p.fxRuleNotes;
            po["showMoveTrails"] = p.showMoveTrails;
            po["showTransportBar"] = p.showTransportBar;
            apObj[autoPlayContextKey(ctx)] = po;
        }
        g["autoPlayProfiles"] = apObj;
    }
    g["victoryAnimOverride"] = static_cast<int>(settings_.victoryAnimOverride);
    root["game"] = g;

    json::Object a;
    a["tableTheme"] = static_cast<int>(settings_.tableTheme);
    if (!settings_.tableThemeSlug.empty()) {
        a["tableThemeSlug"] = settings_.tableThemeSlug;
    }
    if (!settings_.tableThemeOption.empty()) {
        a["tableThemeOption"] = settings_.tableThemeOption;
    }
    if (!settings_.tableThemeOptions.empty()) {
        json::Object optsObj;
        for (const auto& [k, v] : settings_.tableThemeOptions) {
            optsObj[k] = v;
        }
        a["tableThemeOptions"] = optsObj;
    }
    if (!settings_.postFxId.empty() && settings_.postFxId != "none") {
        a["postFxId"] = settings_.postFxId;
    }
    if (!settings_.postFxOption.empty()) {
        a["postFxOption"] = settings_.postFxOption;
    }
    if (!settings_.postFxOptions.empty()) {
        json::Object pfxObj;
        for (const auto& [k, v] : settings_.postFxOptions) {
            pfxObj[k] = v;
        }
        a["postFxOptions"] = pfxObj;
    }
    a["postFxIntensity"] = static_cast<double>(settings_.postFxIntensity);
    a["postFxAffectUi"] = settings_.postFxAffectUi;
    {
        const char* resStr = "auto";
        switch (settings_.renderResolution) {
            case RenderResolutionMode::Native:    resStr = "native"; break;
            case RenderResolutionMode::Res1080p:  resStr = "1080p"; break;
            case RenderResolutionMode::Res720p:   resStr = "720p"; break;
            case RenderResolutionMode::Res540p:   resStr = "540p"; break;
            case RenderResolutionMode::Pixel720p: resStr = "pixel_720p"; break;
            case RenderResolutionMode::Pixel360p: resStr = "pixel_360p"; break;
            default: break;
        }
        a["renderResolution"] = resStr;
    }
    const auto* tintInfo = getTableTintInfo(settings_.tableTint);
    if (tintInfo && settings_.tableTint != TableTintPreset::Auto) {
        a["tableTint"] = tintInfo->id;
    }
    a["deckTheme"] = static_cast<int>(settings_.deckTheme);
    if (!settings_.deckSlug.empty()) {
        a["deckSlug"] = settings_.deckSlug;
    }
    if (!settings_.customDeckPath.empty()) {
        a["customDeckPath"] = settings_.customDeckPath;
    }
    a["lowPolySeed"] = static_cast<int>(settings_.lowPolySeed);
    a["cardBackId"] = settings_.cardBackId;
    a["customCardBack"] = serializeCustomCardBackJson(settings_.customCardBack);
    a["animateCardBacks"] = settings_.animateCardBacks;
    a["guiTheme"] = static_cast<int>(settings_.guiTheme);
    a["dragTrailSpeed"] = static_cast<double>(settings_.dragTrailSpeed);
    a["helpFontScale"] = static_cast<double>(settings_.helpFontScale);
    a["cardWear"] = static_cast<int>(settings_.cardWear);
    a["cardStock"] = static_cast<int>(settings_.cardStock);
    a["cardColorMode"] = static_cast<int>(settings_.cardColorMode);
    a["cardStyleId"] = settings_.cardStyleId;
    a["cardStyleOption"] = settings_.cardStyleOption;
    a["animateCardStyles"] = settings_.animateCardStyles;
    a["cardCorners"] = static_cast<int>(settings_.cardCorners);
    a["cardDeviation"] = settings_.cardDeviation;
    a["layoutMode"] = static_cast<int>(settings_.layoutMode);
    a["stockPosition"] = static_cast<int>(settings_.stockPosition);
    a["aaMode"] = settings_.aaMode;
    a["preferLowPowerGpu"] = settings_.preferLowPowerGpu;
    a["lightingPreset"] = static_cast<int>(settings_.lightingPreset);
    a["lightAngle"] = static_cast<int>(settings_.lightAngle);
    a["lightPosX"] = settings_.lightPosX;
    a["lightPosY"] = settings_.lightPosY;
    a["lightHeight"] = settings_.lightHeight;
    a["shadowGobo"] = static_cast<int>(settings_.shadowGobo);
    a["lightWaver"] = settings_.lightWaver;
    a["lightWaverSpeed"] = settings_.lightWaverSpeed;
    a["lightFlicker"] = settings_.lightFlicker;
    a["lightColorPreset"] = static_cast<int>(settings_.lightColorPreset);
    a["lightMotionMode"] = static_cast<int>(settings_.lightMotionMode);
    a["lightModulationMode"] = static_cast<int>(settings_.lightModulationMode);
    a["goboSoftness"] = settings_.goboSoftness;
    a["goboOffsetX"] = settings_.goboOffsetX;
    a["goboOffsetY"] = settings_.goboOffsetY;
    a["goboScale"] = settings_.goboScale;
    a["goboRotation"] = settings_.goboRotation;
    a["tableOverlayPattern"] = static_cast<int>(settings_.tableOverlayPattern);
    a["tableOverlayFinish"] = static_cast<int>(settings_.tableOverlayFinish);
    a["tableOverlayOpacity"] = settings_.tableOverlayOpacity;
    a["tableOverlayOffsetX"] = settings_.tableOverlayOffsetX;
    a["tableOverlayOffsetY"] = settings_.tableOverlayOffsetY;
    a["tableOverlayScale"] = settings_.tableOverlayScale;
    a["tableOverlayRotation"] = settings_.tableOverlayRotation;
    a["tableOverlaySurfaceBlend"] = settings_.tableOverlaySurfaceBlend;
    a["tableOverlayBlur"] = settings_.tableOverlayBlur;
    a["cloudOpacity"] = settings_.cloudOpacity;
    a["dustMotesIntensity"] = settings_.dustMotesIntensity;
    a["rainIntensity"] = settings_.rainIntensity;
    a["snowIntensity"] = settings_.snowIntensity;
    a["sceneDarkness"] = settings_.sceneDarkness;
    a["lightStrength"] = settings_.lightStrength;
    a["menuAnchor"] = static_cast<int>(settings_.menuAnchor);
    a["menuFlowVertical"] = settings_.menuFlowVertical;
    a["menuDisplayMode"] = static_cast<int>(settings_.menuDisplayMode);
    a["toolbarScale"] = static_cast<int>(settings_.toolbarScale);
    a["toolbarItems"] = static_cast<int>(settings_.toolbarItems);
    a["showTableMarkings"] = settings_.showTableMarkings;
    root["appearance"] = a;

    json::Object au;
    au["foleyVolume"] = settings_.foleyVolume;
    au["muted"] = settings_.muted;
    au["shuffleStyle"] = static_cast<int>(settings_.shuffleStyle);
    au["soundPackId"] = settings_.soundPackId;
    au["ambienceId"] = settings_.ambienceId;
    au["ambienceVolume"] = settings_.ambienceVolume;
    au["musicId"] = settings_.musicId;
    au["musicVolume"] = settings_.musicVolume;
    au["musicPlayMode"] = static_cast<int>(settings_.musicPlayMode);
    if (!settings_.musicPlaylist.empty()) {
        json::Array plArr;
        for (const auto& tid : settings_.musicPlaylist) {
            if (!tid.empty() && tid != "off") plArr.push_back(tid);
        }
        if (!plArr.empty()) au["musicPlaylist"] = plArr;
    }
    if (!settings_.ambienceLayerLevels.empty()) {
        json::Object allLayersObj;
        for (const auto& [ambId, layerMap] : settings_.ambienceLayerLevels) {
            if (ambId.empty() || layerMap.empty()) continue;
            json::Object perAmbObj;
            for (const auto& [layerId, mult] : layerMap) {
                if (!layerId.empty() && std::abs(mult - 1.0f) > 0.005f) {
                    perAmbObj[layerId] = std::clamp(mult, 0.0f, AudioFoleyEngine::kMaxAmbienceLayerGain);
                }
            }
            if (!perAmbObj.empty()) {
                allLayersObj[ambId] = perAmbObj;
            }
        }
        if (!allLayersObj.empty()) {
            au["ambienceLayerLevels"] = allLayersObj;
        }
    }
    root["audio"] = au;

    json::Array favArray;
    for (const auto& favId : settings_.favorites) {
        favArray.push_back(json::Value{favId});
    }
    root["favorites"] = favArray;

    if (!settings_.recentGameIds.empty()) {
        json::Array recArray;
        for (const auto& recId : settings_.recentGameIds) {
            recArray.push_back(json::Value{recId});
        }
        root["recentGameIds"] = recArray;
    }

    if (!settings_.defaultPresetId.empty()) {
        root["defaultPresetId"] = settings_.defaultPresetId;
    }

    if (!settings_.presetOrder.empty()) {
        json::Array orderArr;
        for (const auto& pid : settings_.presetOrder) {
            if (!pid.empty()) {
                orderArr.push_back(json::Value{pid});
            }
        }
        if (!orderArr.empty()) {
            root["presetOrder"] = orderArr;
        }
    }

    if (!settings_.gamePresets.empty()) {
        json::Object gpIds;
        for (const auto& [gameId, presetId] : settings_.gamePresets) {
            if (!gameId.empty() && !presetId.empty()) {
                gpIds[gameId] = presetId;
            }
        }
        if (!gpIds.empty()) {
            root["gamePresets"] = gpIds;
        }
    }

    if (!settings_.disabledLayoutFamilies.empty()) {
        json::Object dlfObj;
        for (const auto& [gameId, families] : settings_.disabledLayoutFamilies) {
            if (gameId.empty() || families.empty()) continue;
            json::Array arr;
            for (const auto& fam : families) {
                if (!fam.empty()) arr.push_back(json::Value{fam});
            }
            if (!arr.empty()) {
                dlfObj[gameId] = arr;
            }
        }
        if (!dlfObj.empty()) {
            root["disabledLayoutFamilies"] = dlfObj;
        }
    }

    if (!settings_.gameProfiles.empty()) {
        json::Object gpObj;
        for (const auto& [gameId, prof] : settings_.gameProfiles) {
            if (gameId.empty() || prof.empty()) continue;
            json::Object p;
            if (prof.tableTheme) p["tableTheme"] = static_cast<int>(*prof.tableTheme);
            if (prof.tableThemeSlug) p["tableThemeSlug"] = *prof.tableThemeSlug;
            if (prof.tableThemeOption) p["tableThemeOption"] = *prof.tableThemeOption;
            if (prof.tableTint) {
                const auto* ti = getTableTintInfo(*prof.tableTint);
                p["tableTint"] = ti ? ti->id : "auto";
            }
            if (prof.postFxId) p["postFxId"] = *prof.postFxId;
            if (prof.postFxOption) p["postFxOption"] = *prof.postFxOption;
            if (prof.postFxIntensity) p["postFxIntensity"] = static_cast<double>(*prof.postFxIntensity);
            if (prof.postFxAffectUi) p["postFxAffectUi"] = *prof.postFxAffectUi;
            if (prof.showTableMarkings) p["showTableMarkings"] = *prof.showTableMarkings;
            if (prof.deckTheme) p["deckTheme"] = static_cast<int>(*prof.deckTheme);
            if (prof.deckSlug) p["deckSlug"] = *prof.deckSlug;
            if (prof.lowPolySeed) p["lowPolySeed"] = static_cast<int>(*prof.lowPolySeed);
            if (prof.cardBackId) p["cardBackId"] = *prof.cardBackId;
            if (prof.customCardBack) p["customCardBack"] = serializeCustomCardBackJson(*prof.customCardBack);
            if (prof.animateCardBacks) p["animateCardBacks"] = *prof.animateCardBacks;
            if (prof.cardWear) p["cardWear"] = static_cast<int>(*prof.cardWear);
            if (prof.cardStock) p["cardStock"] = static_cast<int>(*prof.cardStock);
            if (prof.cardColorMode) p["cardColorMode"] = static_cast<int>(*prof.cardColorMode);
            if (prof.cardStyleId) p["cardStyleId"] = *prof.cardStyleId;
            if (prof.cardStyleOption) p["cardStyleOption"] = *prof.cardStyleOption;
            if (prof.animateCardStyles) p["animateCardStyles"] = *prof.animateCardStyles;
            if (prof.cardCorners) p["cardCorners"] = static_cast<int>(*prof.cardCorners);
            if (prof.cardDeviation) p["cardDeviation"] = *prof.cardDeviation;
            if (prof.lightingPreset) p["lightingPreset"] = static_cast<int>(*prof.lightingPreset);
            if (prof.lightAngle) p["lightAngle"] = static_cast<int>(*prof.lightAngle);
            if (prof.lightPosX) p["lightPosX"] = *prof.lightPosX;
            if (prof.lightPosY) p["lightPosY"] = *prof.lightPosY;
            if (prof.lightHeight) p["lightHeight"] = *prof.lightHeight;
            if (prof.shadowGobo) p["shadowGobo"] = static_cast<int>(*prof.shadowGobo);
            if (prof.lightWaver) p["lightWaver"] = *prof.lightWaver;
            if (prof.lightWaverSpeed) p["lightWaverSpeed"] = *prof.lightWaverSpeed;
            if (prof.lightFlicker) p["lightFlicker"] = *prof.lightFlicker;
            if (prof.lightColorPreset) p["lightColorPreset"] = static_cast<int>(*prof.lightColorPreset);
            if (prof.lightMotionMode) p["lightMotionMode"] = static_cast<int>(*prof.lightMotionMode);
            if (prof.lightModulationMode) p["lightModulationMode"] = static_cast<int>(*prof.lightModulationMode);
            if (prof.goboSoftness) p["goboSoftness"] = *prof.goboSoftness;
            if (prof.goboOffsetX) p["goboOffsetX"] = *prof.goboOffsetX;
            if (prof.goboOffsetY) p["goboOffsetY"] = *prof.goboOffsetY;
            if (prof.goboScale) p["goboScale"] = *prof.goboScale;
            if (prof.goboRotation) p["goboRotation"] = *prof.goboRotation;
            if (prof.tableOverlayPattern) p["tableOverlayPattern"] = static_cast<int>(*prof.tableOverlayPattern);
            if (prof.tableOverlayFinish) p["tableOverlayFinish"] = static_cast<int>(*prof.tableOverlayFinish);
            if (prof.tableOverlayOpacity) p["tableOverlayOpacity"] = *prof.tableOverlayOpacity;
            if (prof.tableOverlayOffsetX) p["tableOverlayOffsetX"] = *prof.tableOverlayOffsetX;
            if (prof.tableOverlayOffsetY) p["tableOverlayOffsetY"] = *prof.tableOverlayOffsetY;
            if (prof.tableOverlayScale) p["tableOverlayScale"] = *prof.tableOverlayScale;
            if (prof.tableOverlayRotation) p["tableOverlayRotation"] = *prof.tableOverlayRotation;
            if (prof.tableOverlaySurfaceBlend) p["tableOverlaySurfaceBlend"] = *prof.tableOverlaySurfaceBlend;
            if (prof.tableOverlayBlur) p["tableOverlayBlur"] = *prof.tableOverlayBlur;
            if (prof.cloudOpacity) p["cloudOpacity"] = *prof.cloudOpacity;
            if (prof.dustMotesIntensity) p["dustMotesIntensity"] = *prof.dustMotesIntensity;
            if (prof.rainIntensity) p["rainIntensity"] = *prof.rainIntensity;
            if (prof.snowIntensity) p["snowIntensity"] = *prof.snowIntensity;
            if (prof.sceneDarkness) p["sceneDarkness"] = *prof.sceneDarkness;
            if (prof.lightStrength) p["lightStrength"] = *prof.lightStrength;
            if (prof.soundPackId) p["soundPackId"] = *prof.soundPackId;
            if (prof.foleyVolume) p["foleyVolume"] = *prof.foleyVolume;
            if (prof.ambienceId) p["ambienceId"] = *prof.ambienceId;
            if (prof.ambienceVolume) p["ambienceVolume"] = *prof.ambienceVolume;
            if (prof.musicId) p["musicId"] = *prof.musicId;
            if (prof.musicVolume) p["musicVolume"] = *prof.musicVolume;
            if (prof.stockPosition) p["stockPosition"] = static_cast<int>(*prof.stockPosition);
            if (prof.autoFinish) p["autoFinish"] = *prof.autoFinish;
            if (prof.victoryAnimOverride) p["victoryAnimOverride"] = static_cast<int>(*prof.victoryAnimOverride);
            gpObj[gameId] = p;
        }
        if (!gpObj.empty()) {
            root["gameProfiles"] = gpObj;
        }
    }

    std::string jsonStr = json::stringify(json::Value{root});

#if defined(__EMSCRIPTEN__)
    MAIN_THREAD_EM_ASM({
        try {
            localStorage.setItem("solengine_settings", UTF8ToString($0));
        } catch (e) {
            console.error("Failed to save solengine_settings to localStorage:", e);
        }
    }, jsonStr.c_str());
    return true;
#else
    std::string path = getSettingsFilePath();
    try {
        std::filesystem::path p(path);
        if (p.has_parent_path()) {
            std::filesystem::create_directories(p.parent_path());
        }
        std::ofstream ofs(path);
        if (ofs.is_open()) {
            ofs << jsonStr;
            return true;
        }
    } catch (const std::exception& e) {
        std::cerr << "[SolEngine] Failed to write settings to " << path << ": " << e.what() << "\n";
    }
    return false;
#endif
}

void SettingsManager::applyToGame(SolitaireBoard& board, AudioFoleyEngine& foley, bool applyTextures) {
    const AppSettings eff = resolveForGame(board.activeGameDef().id);
    board.setTableTheme(eff.tableTheme);
    board.setTableThemeSlug(eff.tableThemeSlug);
    board.setTableThemeOption(eff.tableThemeOption);
    ProceduralBackgroundSystem::instance().setThemeOption(eff.tableThemeOption);
    ProceduralBackgroundSystem::instance().setTableTint(eff.tableTint);
    board.setCardDeviation(eff.cardDeviation);
    board.setLayoutMode(eff.layoutMode);
    board.setStockPosition(eff.stockPosition);
    auto& cache = CardTextureCache::instance();
    cache.setCornerStyle(eff.cardCorners);
    cache.setCustomCardBackConfig(eff.customCardBack);
    cache.setAnimateCardBacks(eff.animateCardBacks);
    cache.setActiveCardBack(eff.cardBackId);
    cache.setCardStyle(eff.cardStyleId, eff.cardStyleOption);
    cache.setAnimateCardStyles(eff.animateCardStyles);
    if (applyTextures) {
        cache.setLowPolySeed(eff.lowPolySeed);
        if (!eff.customDeckPath.empty()) {
            std::error_code ec;
            if (std::filesystem::exists(eff.customDeckPath, ec)) {
                cache.registerCustomDeck(eff.customDeckPath);
            }
        }
        const auto& decks = cache.availableDecks();
        size_t dIdx = cache.findDeckIndex(eff.deckSlug, eff.deckTheme);
        if (dIdx < decks.size()) {
            cache.loadDeckByDef(decks[dIdx]);
        } else {
            cache.loadDeckTheme(eff.deckTheme);
        }
        cache.setActiveCardBack(eff.cardBackId);
        cache.setCardStyle(eff.cardStyleId, eff.cardStyleOption);
    cache.setAnimateCardStyles(eff.animateCardStyles);
        cache.applyConditioningAndSync(eff.cardWear, eff.cardStock, eff.cardColorMode);
    }

    foley.setFoleyVolume(eff.foleyVolume);
    foley.setMuted(eff.muted);
    foley.setShufflePreference(eff.shuffleStyle);
    foley.setSoundPackId(eff.soundPackId);
    foley.setAmbienceVolume(eff.ambienceVolume);
    foley.setAmbience(eff.ambienceId);
    foley.setMusicVolume(eff.musicVolume);
    foley.setMusicPlayMode(eff.musicPlayMode);
    foley.setMusicPlaylist(eff.musicPlaylist);
    foley.setMusic(eff.musicId);
    if (auto it = eff.ambienceLayerLevels.find(eff.ambienceId); it != eff.ambienceLayerLevels.end()) {
        foley.applyAmbienceLayerOverrides(it->second);
    } else {
        foley.resetAmbienceLayerGains();
    }
}

void SettingsManager::syncFromGame(const SolitaireBoard& board, const AudioFoleyEngine& foley) {
    settings_.variant = board.variant();
    if (!board.activeGameDef().id.empty()) {
        settings_.lastGameId = board.activeGameDef().id;
    }
    settings_.lastSeed = board.seed();
    settings_.foleyVolume = foley.getFoleyVolume();
    settings_.muted = foley.isMuted();
    settings_.shuffleStyle = foley.getShufflePreference();

    const std::string& gameId = board.activeGameDef().id;
    if (!gameId.empty() && hasGameProfile(gameId)) {
        return; // Keep global defaults isolated from active game-specific profile
    }

    settings_.tableTheme = board.tableTheme();
    settings_.tableThemeSlug = board.tableThemeSlug();
    settings_.tableThemeOption = ProceduralBackgroundSystem::instance().themeOption();
    settings_.tableTint = ProceduralBackgroundSystem::instance().tableTint();
    settings_.cardDeviation = board.cardDeviation();
    settings_.layoutMode = board.layoutMode();
    settings_.stockPosition = board.stockPosition();
    const auto& cache = CardTextureCache::instance();
    settings_.deckTheme = cache.currentDeckTheme();
    settings_.deckSlug = cache.currentDeckId();
    if (!cache.customDeckPath().empty()) {
        settings_.customDeckPath = cache.customDeckPath();
    }
    settings_.cardBackId = cache.currentCardBackId();
    settings_.customCardBack = cache.customCardBackConfig();
    settings_.animateCardBacks = cache.animateCardBacks();
    settings_.cardWear = cache.cardWearLevel();
    settings_.cardStock = cache.cardStock();
    settings_.cardColorMode = cache.cardColorMode();
    settings_.cardStyleId = cache.cardStyleId();
    settings_.cardStyleOption = cache.cardStyleOption();
    settings_.animateCardStyles = cache.animateCardStyles();
    settings_.cardCorners = cache.cornerStyle();

    settings_.soundPackId = foley.getSoundPackId();
    settings_.ambienceId = foley.getActiveAmbienceId();
    settings_.ambienceVolume = foley.getAmbienceVolume();
    settings_.musicId = foley.getActiveMusicId();
    settings_.musicVolume = foley.getMusicVolume();
    settings_.musicPlayMode = foley.getMusicPlayMode();
    settings_.musicPlaylist = foley.getMusicPlaylist();
}

bool SettingsManager::hasGameProfile(const std::string& gameId) const {
    if (gameId.empty()) return false;
    auto itP = settings_.gamePresets.find(gameId);
    if (itP != settings_.gamePresets.end() && !itP->second.empty()) return true;
    auto it = settings_.gameProfiles.find(gameId);
    return it != settings_.gameProfiles.end() && !it->second.empty();
}

const GameSceneProfile* SettingsManager::getGameProfile(const std::string& gameId) const {
    if (gameId.empty()) return nullptr;
    auto it = settings_.gameProfiles.find(gameId);
    if (it == settings_.gameProfiles.end() || it->second.empty()) return nullptr;
    return &it->second;
}

void SettingsManager::setGameProfile(const std::string& gameId, const GameSceneProfile& profile) {
    if (gameId.empty()) return;
    if (profile.empty()) {
        settings_.gameProfiles.erase(gameId);
    } else {
        settings_.gameProfiles[gameId] = profile;
    }
}

void SettingsManager::clearGameProfile(const std::string& gameId) {
    if (gameId.empty()) return;
    settings_.gamePresets.erase(gameId);
    settings_.gameProfiles.erase(gameId);
}

void SettingsManager::applyProfileToSettings(const GameSceneProfile& p, AppSettings& resolved) {
    if (p.tableTheme) resolved.tableTheme = *p.tableTheme;
    if (p.tableThemeSlug) {
        resolved.tableThemeSlug = *p.tableThemeSlug;
        const auto& themes = ProceduralBackgroundSystem::instance().availableThemes();
        size_t tIdx = ProceduralBackgroundSystem::instance().findThemeIndex(*p.tableThemeSlug, resolved.tableTheme);
        if (tIdx < themes.size()) {
            if (!p.tableTheme) {
                resolved.tableTheme = (themes[tIdx].legacyId != TableThemeId::Count)
                    ? themes[tIdx].legacyId : TableThemeId::PaintedWood;
            }
            if (!p.tableThemeOption) {
                if (!themes[tIdx].options.empty()) {
                    auto it = resolved.tableThemeOptions.find(themes[tIdx].id);
                    resolved.tableThemeOption = (it != resolved.tableThemeOptions.end()) ? it->second : themes[tIdx].options[0].id;
                } else {
                    resolved.tableThemeOption.clear();
                }
            }
        }
    }
    if (p.tableThemeOption) resolved.tableThemeOption = *p.tableThemeOption;
    if (p.tableTint) resolved.tableTint = *p.tableTint;
    if (p.postFxId) {
        resolved.postFxId = *p.postFxId;
        if (!p.postFxOption) {
            const auto* def = PostFxSystem::instance().getEffectById(*p.postFxId);
            if (def && !def->options.empty()) {
                auto it = resolved.postFxOptions.find(def->id);
                resolved.postFxOption = (it != resolved.postFxOptions.end()) ? it->second : def->options[0].id;
            } else {
                resolved.postFxOption.clear();
            }
        }
    }
    if (p.postFxOption) resolved.postFxOption = *p.postFxOption;
    if (p.postFxIntensity) resolved.postFxIntensity = *p.postFxIntensity;
    if (p.postFxAffectUi) resolved.postFxAffectUi = *p.postFxAffectUi;
    if (p.showTableMarkings) resolved.showTableMarkings = *p.showTableMarkings;

    if (p.deckTheme) resolved.deckTheme = *p.deckTheme;
    if (p.deckSlug) {
        resolved.deckSlug = *p.deckSlug;
        if (!p.deckTheme) {
            auto& cache = CardTextureCache::instance();
            const auto& decks = cache.availableDecks();
            size_t dIdx = cache.findDeckIndex(*p.deckSlug, resolved.deckTheme);
            if (dIdx < decks.size()) {
                resolved.deckTheme = decks[dIdx].legacyId;
            }
        }
    }
    if (p.lowPolySeed) resolved.lowPolySeed = *p.lowPolySeed;
    if (p.cardBackId) resolved.cardBackId = *p.cardBackId;
    if (p.customCardBack) resolved.customCardBack = *p.customCardBack;
    if (p.animateCardBacks) resolved.animateCardBacks = *p.animateCardBacks;
    if (p.cardWear) resolved.cardWear = *p.cardWear;
    if (p.cardStock) resolved.cardStock = *p.cardStock;
    if (p.cardColorMode) resolved.cardColorMode = *p.cardColorMode;
    if (p.cardStyleId) resolved.cardStyleId = *p.cardStyleId;
    if (p.cardStyleOption) resolved.cardStyleOption = *p.cardStyleOption;
    if (p.animateCardStyles) resolved.animateCardStyles = *p.animateCardStyles;
    if (p.cardCorners) resolved.cardCorners = *p.cardCorners;
    if (p.cardDeviation) resolved.cardDeviation = *p.cardDeviation;

    if (p.lightingPreset) resolved.lightingPreset = *p.lightingPreset;
    if (p.lightAngle) {
        resolved.lightAngle = *p.lightAngle;
        if (*p.lightAngle != LightAngle::Custom) {
            DynamicLightController::getPresetPosition(*p.lightAngle, resolved.lightPosX, resolved.lightPosY, resolved.lightHeight);
        }
    }
    if (p.lightPosX) resolved.lightPosX = *p.lightPosX;
    if (p.lightPosY) resolved.lightPosY = *p.lightPosY;
    if (p.lightHeight) resolved.lightHeight = *p.lightHeight;
    if (p.shadowGobo) resolved.shadowGobo = *p.shadowGobo;
    if (p.lightWaver) resolved.lightWaver = *p.lightWaver;
    if (p.lightWaverSpeed) resolved.lightWaverSpeed = *p.lightWaverSpeed;
    if (p.lightFlicker) resolved.lightFlicker = *p.lightFlicker;
    if (p.lightColorPreset) resolved.lightColorPreset = *p.lightColorPreset;
    if (p.lightMotionMode) resolved.lightMotionMode = *p.lightMotionMode;
    if (p.lightModulationMode) resolved.lightModulationMode = *p.lightModulationMode;
    if (p.goboSoftness) resolved.goboSoftness = *p.goboSoftness;
    if (p.goboOffsetX) resolved.goboOffsetX = *p.goboOffsetX;
    if (p.goboOffsetY) resolved.goboOffsetY = *p.goboOffsetY;
    if (p.goboScale) resolved.goboScale = *p.goboScale;
    if (p.goboRotation) resolved.goboRotation = *p.goboRotation;
    if (p.tableOverlayPattern) resolved.tableOverlayPattern = *p.tableOverlayPattern;
    if (p.tableOverlayFinish) resolved.tableOverlayFinish = *p.tableOverlayFinish;
    if (p.tableOverlayOpacity) resolved.tableOverlayOpacity = *p.tableOverlayOpacity;
    if (p.tableOverlayOffsetX) resolved.tableOverlayOffsetX = *p.tableOverlayOffsetX;
    if (p.tableOverlayOffsetY) resolved.tableOverlayOffsetY = *p.tableOverlayOffsetY;
    if (p.tableOverlayScale) resolved.tableOverlayScale = *p.tableOverlayScale;
    if (p.tableOverlayRotation) resolved.tableOverlayRotation = *p.tableOverlayRotation;
    if (p.tableOverlaySurfaceBlend) resolved.tableOverlaySurfaceBlend = *p.tableOverlaySurfaceBlend;
    if (p.tableOverlayBlur) resolved.tableOverlayBlur = *p.tableOverlayBlur;
    if (p.cloudOpacity) resolved.cloudOpacity = *p.cloudOpacity;
    if (p.dustMotesIntensity) resolved.dustMotesIntensity = *p.dustMotesIntensity;
    if (p.rainIntensity) resolved.rainIntensity = *p.rainIntensity;
    if (p.snowIntensity) resolved.snowIntensity = *p.snowIntensity;
    if (p.sceneDarkness) resolved.sceneDarkness = *p.sceneDarkness;
    if (p.lightStrength) resolved.lightStrength = *p.lightStrength;

    if (p.soundPackId) resolved.soundPackId = *p.soundPackId;
    if (p.foleyVolume) resolved.foleyVolume = *p.foleyVolume;
    if (p.ambienceId) resolved.ambienceId = *p.ambienceId;
    if (p.ambienceVolume) resolved.ambienceVolume = *p.ambienceVolume;
    if (p.musicId) resolved.musicId = *p.musicId;
    if (p.musicVolume) resolved.musicVolume = *p.musicVolume;
    if (p.stockPosition) resolved.stockPosition = *p.stockPosition;
    if (p.autoFinish) resolved.autoFinish = *p.autoFinish;
    if (p.victoryAnimOverride) resolved.victoryAnimOverride = *p.victoryAnimOverride;
}

GameSceneProfile SettingsManager::extractSceneProfile(const AppSettings& s) {
    GameSceneProfile p;
    p.tableTheme = s.tableTheme;
    p.tableThemeSlug = s.tableThemeSlug;
    p.tableThemeOption = s.tableThemeOption;
    p.tableTint = s.tableTint;
    p.postFxId = s.postFxId;
    p.postFxOption = s.postFxOption;
    p.postFxIntensity = s.postFxIntensity;
    p.postFxAffectUi = s.postFxAffectUi;
    p.showTableMarkings = s.showTableMarkings;
    p.deckTheme = s.deckTheme;
    p.deckSlug = s.deckSlug;
    p.lowPolySeed = s.lowPolySeed;
    p.cardBackId = s.cardBackId;
    p.customCardBack = s.customCardBack;
    p.animateCardBacks = s.animateCardBacks;
    p.cardWear = s.cardWear;
    p.cardStock = s.cardStock;
    p.cardColorMode = s.cardColorMode;
    p.cardStyleId = s.cardStyleId;
    p.cardStyleOption = s.cardStyleOption;
    p.animateCardStyles = s.animateCardStyles;
    p.cardCorners = s.cardCorners;
    p.cardDeviation = s.cardDeviation;
    p.lightingPreset = s.lightingPreset;
    p.lightAngle = s.lightAngle;
    p.lightPosX = s.lightPosX;
    p.lightPosY = s.lightPosY;
    p.lightHeight = s.lightHeight;
    p.shadowGobo = s.shadowGobo;
    p.lightWaver = s.lightWaver;
    p.lightWaverSpeed = s.lightWaverSpeed;
    p.lightFlicker = s.lightFlicker;
    p.lightColorPreset = s.lightColorPreset;
    p.lightMotionMode = s.lightMotionMode;
    p.lightModulationMode = s.lightModulationMode;
    p.goboSoftness = s.goboSoftness;
    p.goboOffsetX = s.goboOffsetX;
    p.goboOffsetY = s.goboOffsetY;
    p.goboScale = s.goboScale;
    p.goboRotation = s.goboRotation;
    p.tableOverlayPattern = s.tableOverlayPattern;
    p.tableOverlayFinish = s.tableOverlayFinish;
    p.tableOverlayOpacity = s.tableOverlayOpacity;
    p.tableOverlayOffsetX = s.tableOverlayOffsetX;
    p.tableOverlayOffsetY = s.tableOverlayOffsetY;
    p.tableOverlayScale = s.tableOverlayScale;
    p.tableOverlayRotation = s.tableOverlayRotation;
    p.tableOverlaySurfaceBlend = s.tableOverlaySurfaceBlend;
    p.tableOverlayBlur = s.tableOverlayBlur;
    p.cloudOpacity = s.cloudOpacity;
    p.dustMotesIntensity = s.dustMotesIntensity;
    p.rainIntensity = s.rainIntensity;
    p.snowIntensity = s.snowIntensity;
    p.sceneDarkness = s.sceneDarkness;
    p.lightStrength = s.lightStrength;
    p.soundPackId = s.soundPackId;
    p.foleyVolume = s.foleyVolume;
    p.ambienceId = s.ambienceId;
    p.ambienceVolume = s.ambienceVolume;
    p.musicId = s.musicId;
    p.musicVolume = s.musicVolume;
    return p;
}

AppSettings SettingsManager::resolveForGame(const std::string& gameId) const {
    AppSettings resolved = settings_;

    // Layer 1b: Global Default Preset (applies to all games unless overridden)
    if (!settings_.defaultPresetId.empty()) {
        if (const auto* defPreset = findPreset(settings_.defaultPresetId)) {
            applyProfileToSettings(defPreset->profile, resolved);
        }
    }

    if (gameId.empty()) return resolved;

    // Layer 2: optional .eats recommended aesthetic defaults (only when game has no assigned preset)
    auto gpIt = settings_.gamePresets.find(gameId);
    const bool hasAssignedPreset = (gpIt != settings_.gamePresets.end() && !gpIt->second.empty());
    if (!hasAssignedPreset) {
        if (const auto* def = GameRegistry::instance().findById(gameId)) {
            if (!def->defaultDeckSlug.empty()) resolved.deckSlug = def->defaultDeckSlug;
            if (!def->defaultTableThemeSlug.empty()) resolved.tableThemeSlug = def->defaultTableThemeSlug;
            if (!def->defaultPostFxId.empty()) resolved.postFxId = def->defaultPostFxId;
            if (!def->defaultAmbienceId.empty()) resolved.ambienceId = def->defaultAmbienceId;
        }
    } else {
        // Layer 2b: Per-game assigned Preset
        if (const auto* gamePreset = findPreset(gpIt->second)) {
            applyProfileToSettings(gamePreset->profile, resolved);
        }
    }

    // Layer 3: user's explicit per-game tweaks
    auto it = settings_.gameProfiles.find(gameId);
    if (it != settings_.gameProfiles.end()) {
        applyProfileToSettings(it->second, resolved);
    }

    return resolved;
}

GameSceneProfile SettingsManager::diffFromGlobal(const AppSettings& global, const AppSettings& effective) {
    GameSceneProfile p;
    auto diffF = [](float a, float b) { return std::fabs(a - b) > 0.001f; };

    if (effective.tableTheme != global.tableTheme) p.tableTheme = effective.tableTheme;
    if (effective.tableThemeSlug != global.tableThemeSlug) p.tableThemeSlug = effective.tableThemeSlug;
    if (effective.tableThemeOption != global.tableThemeOption) p.tableThemeOption = effective.tableThemeOption;
    if (effective.tableTint != global.tableTint) p.tableTint = effective.tableTint;
    if (effective.postFxId != global.postFxId) p.postFxId = effective.postFxId;
    if (effective.postFxOption != global.postFxOption) p.postFxOption = effective.postFxOption;
    if (diffF(effective.postFxIntensity, global.postFxIntensity)) p.postFxIntensity = effective.postFxIntensity;
    if (effective.postFxAffectUi != global.postFxAffectUi) p.postFxAffectUi = effective.postFxAffectUi;
    if (effective.showTableMarkings != global.showTableMarkings) p.showTableMarkings = effective.showTableMarkings;

    if (effective.deckTheme != global.deckTheme) p.deckTheme = effective.deckTheme;
    if (effective.deckSlug != global.deckSlug) p.deckSlug = effective.deckSlug;
    if (effective.lowPolySeed != global.lowPolySeed) p.lowPolySeed = effective.lowPolySeed;
    if (effective.cardBackId != global.cardBackId) p.cardBackId = effective.cardBackId;
    if (effective.customCardBack != global.customCardBack) p.customCardBack = effective.customCardBack;
    if (effective.animateCardBacks != global.animateCardBacks) p.animateCardBacks = effective.animateCardBacks;
    if (effective.cardWear != global.cardWear) p.cardWear = effective.cardWear;
    if (effective.cardStock != global.cardStock) p.cardStock = effective.cardStock;
    if (effective.cardColorMode != global.cardColorMode) p.cardColorMode = effective.cardColorMode;
    if (effective.cardStyleId != global.cardStyleId) p.cardStyleId = effective.cardStyleId;
    if (effective.cardStyleOption != global.cardStyleOption) p.cardStyleOption = effective.cardStyleOption;
    if (effective.animateCardStyles != global.animateCardStyles) p.animateCardStyles = effective.animateCardStyles;
    if (effective.cardCorners != global.cardCorners) p.cardCorners = effective.cardCorners;
    if (diffF(effective.cardDeviation, global.cardDeviation)) p.cardDeviation = effective.cardDeviation;

    if (effective.lightingPreset != global.lightingPreset) p.lightingPreset = effective.lightingPreset;
    if (effective.lightAngle != global.lightAngle) p.lightAngle = effective.lightAngle;
    if (diffF(effective.lightPosX, global.lightPosX)) p.lightPosX = effective.lightPosX;
    if (diffF(effective.lightPosY, global.lightPosY)) p.lightPosY = effective.lightPosY;
    if (diffF(effective.lightHeight, global.lightHeight)) p.lightHeight = effective.lightHeight;
    if (effective.shadowGobo != global.shadowGobo) p.shadowGobo = effective.shadowGobo;
    if (diffF(effective.lightWaver, global.lightWaver)) p.lightWaver = effective.lightWaver;
    if (diffF(effective.lightWaverSpeed, global.lightWaverSpeed)) p.lightWaverSpeed = effective.lightWaverSpeed;
    if (diffF(effective.lightFlicker, global.lightFlicker)) p.lightFlicker = effective.lightFlicker;
    if (effective.lightColorPreset != global.lightColorPreset) p.lightColorPreset = effective.lightColorPreset;
    if (effective.lightMotionMode != global.lightMotionMode) p.lightMotionMode = effective.lightMotionMode;
    if (effective.lightModulationMode != global.lightModulationMode) p.lightModulationMode = effective.lightModulationMode;
    if (diffF(effective.goboSoftness, global.goboSoftness)) p.goboSoftness = effective.goboSoftness;
    if (diffF(effective.goboOffsetX, global.goboOffsetX)) p.goboOffsetX = effective.goboOffsetX;
    if (diffF(effective.goboOffsetY, global.goboOffsetY)) p.goboOffsetY = effective.goboOffsetY;
    if (diffF(effective.goboScale, global.goboScale)) p.goboScale = effective.goboScale;
    if (diffF(effective.goboRotation, global.goboRotation)) p.goboRotation = effective.goboRotation;
    if (effective.tableOverlayPattern != global.tableOverlayPattern) p.tableOverlayPattern = effective.tableOverlayPattern;
    if (effective.tableOverlayFinish != global.tableOverlayFinish) p.tableOverlayFinish = effective.tableOverlayFinish;
    if (diffF(effective.tableOverlayOpacity, global.tableOverlayOpacity)) p.tableOverlayOpacity = effective.tableOverlayOpacity;
    if (diffF(effective.tableOverlayOffsetX, global.tableOverlayOffsetX)) p.tableOverlayOffsetX = effective.tableOverlayOffsetX;
    if (diffF(effective.tableOverlayOffsetY, global.tableOverlayOffsetY)) p.tableOverlayOffsetY = effective.tableOverlayOffsetY;
    if (diffF(effective.tableOverlayScale, global.tableOverlayScale)) p.tableOverlayScale = effective.tableOverlayScale;
    if (diffF(effective.tableOverlayRotation, global.tableOverlayRotation)) p.tableOverlayRotation = effective.tableOverlayRotation;
    if (diffF(effective.tableOverlaySurfaceBlend, global.tableOverlaySurfaceBlend)) p.tableOverlaySurfaceBlend = effective.tableOverlaySurfaceBlend;
    if (diffF(effective.tableOverlayBlur, global.tableOverlayBlur)) p.tableOverlayBlur = effective.tableOverlayBlur;
    if (diffF(effective.cloudOpacity, global.cloudOpacity)) p.cloudOpacity = effective.cloudOpacity;
    if (diffF(effective.dustMotesIntensity, global.dustMotesIntensity)) p.dustMotesIntensity = effective.dustMotesIntensity;
    if (diffF(effective.rainIntensity, global.rainIntensity)) p.rainIntensity = effective.rainIntensity;
    if (diffF(effective.snowIntensity, global.snowIntensity)) p.snowIntensity = effective.snowIntensity;
    if (diffF(effective.sceneDarkness, global.sceneDarkness)) p.sceneDarkness = effective.sceneDarkness;
    if (diffF(effective.lightStrength, global.lightStrength)) p.lightStrength = effective.lightStrength;

    if (effective.soundPackId != global.soundPackId) p.soundPackId = effective.soundPackId;
    if (diffF(effective.foleyVolume, global.foleyVolume)) p.foleyVolume = effective.foleyVolume;
    if (effective.ambienceId != global.ambienceId) p.ambienceId = effective.ambienceId;
    if (diffF(effective.ambienceVolume, global.ambienceVolume)) p.ambienceVolume = effective.ambienceVolume;
    if (effective.musicId != global.musicId) p.musicId = effective.musicId;
    if (diffF(effective.musicVolume, global.musicVolume)) p.musicVolume = effective.musicVolume;
    if (effective.stockPosition != global.stockPosition) p.stockPosition = effective.stockPosition;
    if (effective.autoFinish != global.autoFinish) p.autoFinish = effective.autoFinish;
    if (effective.victoryAnimOverride != global.victoryAnimOverride) p.victoryAnimOverride = effective.victoryAnimOverride;

    return p;
}

namespace {
bool parseBoolStr(const std::string& v) {
    return (v == "true" || v == "True" || v == "1");
}

bool parsePresetEatsFile(const std::string& filePath, bool isBuiltin, ScenePreset& out) {
    std::ifstream ifs(filePath);
    if (!ifs.is_open()) return false;

    out = ScenePreset{};
    out.filePath = filePath;
    out.isBuiltin = isBuiltin;
    out.id = std::filesystem::path(filePath).stem().string();
    out.name = out.id;

    std::string line;
    while (std::getline(ifs, line)) {
        size_t start = line.find_first_not_of(" \t\r\n");
        if (start == std::string::npos || line[start] == '#') continue;
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = line.substr(start, eq - start);
        while (!key.empty() && (key.back() == ' ' || key.back() == '\t')) key.pop_back();
        std::string val = line.substr(eq + 1);
        size_t vs = val.find_first_not_of(" \t\r\n");
        val = (vs == std::string::npos) ? "" : val.substr(vs);
        size_t hash = val.find('#');
        if (hash != std::string::npos) val = val.substr(0, hash);
        while (!val.empty() && (val.back() == ' ' || val.back() == '\t' || val.back() == '\r' || val.back() == '\n')) val.pop_back();
        if (val.size() >= 2 && ((val.front() == '"' && val.back() == '"') || (val.front() == '\'' && val.back() == '\''))) {
            val = val.substr(1, val.size() - 2);
        }
        if (val.empty()) continue;

        try {
            if (key == "id") out.id = val;
            else if (key == "name") out.name = val;
            else if (key == "description") out.description = val;
            else if (key == "deck_slug") out.profile.deckSlug = val;
            else if (key == "deck_theme") out.profile.deckTheme = static_cast<DeckThemeId>(std::clamp(std::stoi(val), 0, static_cast<int>(DeckThemeId::Count) - 1));
            else if (key == "low_poly_seed") out.profile.lowPolySeed = static_cast<uint32_t>(std::max(1, std::stoi(val)));
            else if (key == "card_back") out.profile.cardBackId = val;
            else if (key == "animate_card_backs") out.profile.animateCardBacks = parseBoolStr(val);
            else if (key == "custom_card_back_theme") {
                if (!out.profile.customCardBack) out.profile.customCardBack = CustomCardBackConfig{};
                out.profile.customCardBack->backgroundThemeId = val;
            }
            else if (key == "custom_card_back_option") {
                if (!out.profile.customCardBack) out.profile.customCardBack = CustomCardBackConfig{};
                out.profile.customCardBack->backgroundOptionId = val;
            }
            else if (key == "custom_card_back_fill_style") {
                if (!out.profile.customCardBack) out.profile.customCardBack = CustomCardBackConfig{};
                out.profile.customCardBack->fillStyle = static_cast<CustomBackFillStyle>(std::clamp(std::stoi(val), 0, static_cast<int>(CustomBackFillStyle::Count) - 1));
            }
            else if (key == "custom_card_back_frame_style") {
                if (!out.profile.customCardBack) out.profile.customCardBack = CustomCardBackConfig{};
                out.profile.customCardBack->frameStyle = static_cast<CustomBackFrameStyle>(std::clamp(std::stoi(val), 0, static_cast<int>(CustomBackFrameStyle::Count) - 1));
            }
            else if (key == "custom_card_back_trim_finish") {
                if (!out.profile.customCardBack) out.profile.customCardBack = CustomCardBackConfig{};
                out.profile.customCardBack->trimFinish = static_cast<CustomBackTrimFinish>(std::clamp(std::stoi(val), 0, static_cast<int>(CustomBackTrimFinish::Count) - 1));
            }
            else if (key == "custom_card_back_center_art") {
                if (!out.profile.customCardBack) out.profile.customCardBack = CustomCardBackConfig{};
                out.profile.customCardBack->centerArt = static_cast<CustomBackCenterArt>(std::clamp(std::stoi(val), 0, static_cast<int>(CustomBackCenterArt::Count) - 1));
            }
            else if (key == "custom_card_back_center_art_mirrored") {
                if (!out.profile.customCardBack) out.profile.customCardBack = CustomCardBackConfig{};
                out.profile.customCardBack->centerArtMirrored = parseBoolStr(val);
            }
            else if (key == "custom_card_back_seed") {
                if (!out.profile.customCardBack) out.profile.customCardBack = CustomCardBackConfig{};
                out.profile.customCardBack->seed = static_cast<uint32_t>(std::max(1, std::stoi(val)));
            }
            else if (key == "card_wear") out.profile.cardWear = static_cast<CardWearLevel>(std::clamp(std::stoi(val), 0, static_cast<int>(CardWearLevel::Count) - 1));
            else if (key == "card_stock") out.profile.cardStock = static_cast<CardStock>(std::clamp(std::stoi(val), 0, static_cast<int>(CardStock::Count) - 1));
            else if (key == "card_color_mode") out.profile.cardColorMode = static_cast<CardColorMode>(std::clamp(std::stoi(val), 0, static_cast<int>(CardColorMode::Count) - 1));
            else if (key == "card_style_id") out.profile.cardStyleId = val;
            else if (key == "card_style_option") out.profile.cardStyleOption = val;
            else if (key == "animate_card_styles") out.profile.animateCardStyles = parseBoolStr(val);
            else if (key == "card_corners") out.profile.cardCorners = static_cast<CardCornerStyle>(std::clamp(std::stoi(val), 0, static_cast<int>(CardCornerStyle::Count) - 1));
            else if (key == "card_deviation") out.profile.cardDeviation = std::clamp(std::stof(val), 0.0f, 1.0f);
            else if (key == "table_theme") out.profile.tableTheme = static_cast<TableThemeId>(std::clamp(std::stoi(val), 0, static_cast<int>(TableThemeId::Count) - 1));
            else if (key == "table_theme_slug") out.profile.tableThemeSlug = val;
            else if (key == "table_theme_option") out.profile.tableThemeOption = val;
            else if (key == "table_tint") out.profile.tableTint = parseTableTint(val);
            else if (key == "postfx_id") out.profile.postFxId = val;
            else if (key == "postfx_option") out.profile.postFxOption = val;
            else if (key == "postfx_intensity") out.profile.postFxIntensity = std::clamp(std::stof(val), 0.0f, 1.0f);
            else if (key == "postfx_affect_ui") out.profile.postFxAffectUi = parseBoolStr(val);
            else if (key == "show_table_markings") out.profile.showTableMarkings = parseBoolStr(val);
            else if (key == "lighting_preset") out.profile.lightingPreset = static_cast<LightingPreset>(std::clamp(std::stoi(val), 0, 8));
            else if (key == "light_angle") out.profile.lightAngle = static_cast<LightAngle>(std::clamp(std::stoi(val), 0, static_cast<int>(LightAngle::Count) - 1));
            else if (key == "light_pos_x") out.profile.lightPosX = std::clamp(std::stof(val), -0.40f, 1.40f);
            else if (key == "light_pos_y") out.profile.lightPosY = std::clamp(std::stof(val), -0.40f, 1.40f);
            else if (key == "light_height") out.profile.lightHeight = std::clamp(std::stof(val), 160.0f, 700.0f);
            else if (key == "shadow_gobo") out.profile.shadowGobo = static_cast<ShadowGobo>(std::clamp(std::stoi(val), 0, static_cast<int>(ShadowGobo::Count) - 1));
            else if (key == "light_waver") out.profile.lightWaver = std::clamp(std::stof(val), 0.0f, 1.0f);
            else if (key == "light_waver_speed") out.profile.lightWaverSpeed = std::clamp(std::stof(val), 0.0f, 1.0f);
            else if (key == "light_flicker") out.profile.lightFlicker = std::clamp(std::stof(val), 0.0f, 1.0f);
            else if (key == "light_color") out.profile.lightColorPreset = static_cast<uint8_t>(std::clamp(std::stoi(val), 0, 10));
            else if (key == "light_motion") out.profile.lightMotionMode = static_cast<uint8_t>(std::clamp(std::stoi(val), 0, 3));
            else if (key == "light_modulation") out.profile.lightModulationMode = static_cast<uint8_t>(std::clamp(std::stoi(val), 0, 3));
            else if (key == "gobo_softness") out.profile.goboSoftness = std::clamp(std::stof(val), 0.05f, 1.0f);
            else if (key == "gobo_offset_x") out.profile.goboOffsetX = std::clamp(std::stof(val), -0.75f, 0.75f);
            else if (key == "gobo_offset_y") out.profile.goboOffsetY = std::clamp(std::stof(val), -0.75f, 0.75f);
            else if (key == "gobo_scale") out.profile.goboScale = std::clamp(std::stof(val), 0.40f, 2.50f);
            else if (key == "gobo_rotation") out.profile.goboRotation = std::clamp(std::stof(val), -180.0f, 180.0f);
            else if (key == "overlay_pattern") out.profile.tableOverlayPattern = static_cast<uint8_t>(std::clamp(std::stoi(val), 0, 5));
            else if (key == "overlay_finish") out.profile.tableOverlayFinish = static_cast<uint8_t>(std::clamp(std::stoi(val), 0, 5));
            else if (key == "overlay_opacity") out.profile.tableOverlayOpacity = std::clamp(std::stof(val), 0.0f, 1.0f);
            else if (key == "overlay_offset_x") out.profile.tableOverlayOffsetX = std::clamp(std::stof(val), -0.75f, 0.75f);
            else if (key == "overlay_offset_y") out.profile.tableOverlayOffsetY = std::clamp(std::stof(val), -0.75f, 0.75f);
            else if (key == "overlay_scale") out.profile.tableOverlayScale = std::clamp(std::stof(val), 0.40f, 2.50f);
            else if (key == "overlay_rotation") out.profile.tableOverlayRotation = std::clamp(std::stof(val), -180.0f, 180.0f);
            else if (key == "overlay_surface_blend") out.profile.tableOverlaySurfaceBlend = std::clamp(std::stof(val), 0.0f, 1.0f);
            else if (key == "overlay_blur") out.profile.tableOverlayBlur = std::clamp(std::stof(val), 0.0f, 1.0f);
            else if (key == "cloud_opacity") out.profile.cloudOpacity = std::clamp(std::stof(val), 0.0f, 1.0f);
            else if (key == "dust_motes") out.profile.dustMotesIntensity = std::clamp(std::stof(val), 0.0f, 1.0f);
            else if (key == "rain_intensity") out.profile.rainIntensity = std::clamp(std::stof(val), 0.0f, 1.0f);
            else if (key == "snow_intensity") out.profile.snowIntensity = std::clamp(std::stof(val), 0.0f, 1.0f);
            else if (key == "scene_darkness") out.profile.sceneDarkness = std::clamp(std::stof(val), 0.0f, 0.85f);
            else if (key == "light_strength") out.profile.lightStrength = std::clamp(std::stof(val), 0.0f, 2.0f);
            else if (key == "sound_pack") out.profile.soundPackId = val;
            else if (key == "foley_volume") out.profile.foleyVolume = std::clamp(std::stof(val), 0.0f, 1.0f);
            else if (key == "ambience") out.profile.ambienceId = val;
            else if (key == "ambience_volume") out.profile.ambienceVolume = std::clamp(std::stof(val), 0.0f, 1.0f);
            else if (key == "music") out.profile.musicId = val;
            else if (key == "music_volume") out.profile.musicVolume = std::clamp(std::stof(val), 0.0f, 1.0f);
        } catch (...) {}
    }
    return !out.id.empty();
}
} // namespace

std::string SettingsManager::getUserPresetsDir() const {
#if defined(_WIN32)
    const char* appData = std::getenv("APPDATA");
    if (appData && *appData) {
        return (std::filesystem::path(appData) / "SolEngine" / "presets").string();
    }
#elif !defined(__EMSCRIPTEN__)
    const char* home = std::getenv("HOME");
    if (home && *home) {
        return (std::filesystem::path(home) / ".config" / "solengine" / "presets").string();
    }
#endif
    return "presets";
}

void SettingsManager::loadPresets(const std::string& presetsDir) {
    presets_.clear();
    auto scanDir = [&](const std::string& dir, bool isBuiltin) {
        std::error_code ec;
        if (!std::filesystem::exists(dir, ec) || !std::filesystem::is_directory(dir, ec)) return;
        std::vector<std::filesystem::path> files;
        for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
            if (entry.is_regular_file(ec) && entry.path().extension() == ".eats") {
                files.push_back(entry.path());
            }
        }
        std::sort(files.begin(), files.end());
        for (const auto& fp : files) {
            EatsLoadResult pkgRes;
            if (EatsPackageLoader::loadFile(fp.string(), pkgRes) && !pkgRes.presetIds.empty()) {
                continue;
            }
            ScenePreset sp;
            if (parsePresetEatsFile(fp.string(), isBuiltin, sp)) {
                auto it = std::find_if(presets_.begin(), presets_.end(), [&](const ScenePreset& x) { return x.id == sp.id; });
                if (it != presets_.end()) *it = std::move(sp);
                else presets_.push_back(std::move(sp));
            }
        }
    };

    scanDir(presetsDir, true);
    if (presets_.empty()) {
        const std::vector<std::string> searchPaths = {
            "../" + presetsDir,
            "../../" + presetsDir,
            "../../../" + presetsDir,
            "./" + presetsDir,
            "/" + presetsDir
        };
        for (const auto& sp : searchPaths) {
            std::error_code ec;
            if (std::filesystem::exists(sp, ec) && std::filesystem::is_directory(sp, ec)) {
                scanDir(sp, true);
                if (!presets_.empty()) break;
            }
        }
    }
    const std::string userDir = getUserPresetsDir();
    if (userDir != presetsDir) {
        scanDir(userDir, false);
    }
    applyPresetOrder();
}

const ScenePreset* SettingsManager::findPreset(const std::string& presetId) const {
    if (presetId.empty()) return nullptr;
    for (const auto& p : presets_) {
        if (p.id == presetId) return &p;
    }
    for (const auto& p : hiddenPresets_) {
        if (p.id == presetId) return &p;
    }
    return nullptr;
}

const ScenePreset* SettingsManager::findPresetByNameOrId(const std::string& query) const {
    if (query.empty()) return nullptr;
    if (const auto* exact = findPreset(query)) return exact;
    auto toLower = [](const std::string& s) {
        std::string out;
        out.reserve(s.size());
        for (char c : s) {
            out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
        }
        return out;
    };
    const std::string qLow = toLower(query);
    for (const auto& p : presets_) {
        if (toLower(p.id) == qLow || toLower(p.name) == qLow) return &p;
    }
    for (const auto& p : hiddenPresets_) {
        if (toLower(p.id) == qLow || toLower(p.name) == qLow) return &p;
    }
    return nullptr;
}

void SettingsManager::registerPreset(const ScenePreset& preset) {
    if (preset.id.empty()) return;
    auto& target = preset.hidden ? hiddenPresets_ : presets_;
    for (auto& p : target) {
        if (p.id == preset.id) {
            p = preset;
            return;
        }
    }
    target.push_back(preset);
}

namespace {
std::string escapeEatsString(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (char ch : s) {
        if (ch == '\\' || ch == '"') {
            out.push_back('\\');
        }
        if (ch != '\n' && ch != '\r') {
            out.push_back(ch);
        }
    }
    return out;
}

void writePresetEatsFile(const std::filesystem::path& fp, const ScenePreset& sp) {
#if !defined(__EMSCRIPTEN__)
    std::ofstream ofs(fp);
    if (!ofs.is_open()) return;
    const auto& profile = sp.profile;
    ofs << "# SolEngine User Preset (.eats)\n\n";
    ofs << "sol.define_preset({\n";
    ofs << "    id: \"" << escapeEatsString(sp.id) << "\",\n";
    ofs << "    name: \"" << escapeEatsString(sp.name) << "\",\n";
    ofs << "    description: \"" << escapeEatsString(sp.description) << "\"";
    if (profile.deckSlug) ofs << ",\n    deck: \"" << escapeEatsString(*profile.deckSlug) << "\"";
    if (profile.deckTheme && (!profile.deckSlug || profile.deckSlug->empty())) {
        ofs << ",\n    deck_theme: " << static_cast<int>(*profile.deckTheme);
    }
    if (profile.lowPolySeed) ofs << ",\n    low_poly_seed: " << *profile.lowPolySeed;
    if (profile.cardBackId) ofs << ",\n    card_back: \"" << escapeEatsString(*profile.cardBackId) << "\"";
    if (profile.animateCardBacks) ofs << ",\n    animate_card_backs: " << (*profile.animateCardBacks ? "true" : "false");
    if (profile.customCardBack) {
        const auto& cb = *profile.customCardBack;
        ofs << ",\n    custom_card_back: {\n";
        ofs << "        background_theme: \"" << escapeEatsString(cb.backgroundThemeId) << "\",\n";
        ofs << "        background_option: \"" << escapeEatsString(cb.backgroundOptionId) << "\",\n";
        ofs << "        fill_style: " << static_cast<int>(cb.fillStyle) << ",\n";
        ofs << "        frame_style: " << static_cast<int>(cb.frameStyle) << ",\n";
        ofs << "        trim_finish: " << static_cast<int>(cb.trimFinish) << ",\n";
        ofs << "        center_art: " << static_cast<int>(cb.centerArt) << ",\n";
        ofs << "        center_art_mirrored: " << (cb.centerArtMirrored ? "true" : "false") << ",\n";
        ofs << "        seed: " << cb.seed << "\n";
        ofs << "    }";
    }
    if (profile.cardWear) ofs << ",\n    card_wear: " << static_cast<int>(*profile.cardWear);
    if (profile.cardStock) ofs << ",\n    card_stock: " << static_cast<int>(*profile.cardStock);
    if (profile.cardColorMode) ofs << ",\n    card_color_mode: " << static_cast<int>(*profile.cardColorMode);
    if (profile.cardStyleId) ofs << ",\n    card_style_id: \"" << escapeEatsString(*profile.cardStyleId) << "\"";
    if (profile.cardStyleOption) ofs << ",\n    card_style_option: \"" << escapeEatsString(*profile.cardStyleOption) << "\"";
    if (profile.animateCardStyles) ofs << ",\n    animate_card_styles: " << (*profile.animateCardStyles ? "true" : "false");
    if (profile.cardCorners) ofs << ",\n    card_corners: " << static_cast<int>(*profile.cardCorners);
    if (profile.cardDeviation) ofs << ",\n    card_deviation: " << *profile.cardDeviation;
    if (profile.tableThemeSlug) ofs << ",\n    theme: \"" << escapeEatsString(*profile.tableThemeSlug) << "\"";
    if (profile.tableTheme && (!profile.tableThemeSlug || profile.tableThemeSlug->empty())) {
        ofs << ",\n    table_theme: " << static_cast<int>(*profile.tableTheme);
    }
    if (profile.tableThemeOption) ofs << ",\n    theme_option: \"" << escapeEatsString(*profile.tableThemeOption) << "\"";
    if (profile.tableTint) {
        const auto* ti = getTableTintInfo(*profile.tableTint);
        ofs << ",\n    table_tint: \"" << (ti ? ti->id : "auto") << "\"";
    }
    if (profile.postFxId) ofs << ",\n    postfx: \"" << escapeEatsString(*profile.postFxId) << "\"";
    if (profile.postFxOption) ofs << ",\n    postfx_option: \"" << escapeEatsString(*profile.postFxOption) << "\"";
    if (profile.postFxIntensity) ofs << ",\n    postfx_intensity: " << *profile.postFxIntensity;
    if (profile.postFxAffectUi) ofs << ",\n    postfx_affect_ui: " << (*profile.postFxAffectUi ? "true" : "false");
    if (profile.showTableMarkings) ofs << ",\n    show_table_markings: " << (*profile.showTableMarkings ? "true" : "false");
    if (profile.soundPackId) ofs << ",\n    sound_pack: \"" << escapeEatsString(*profile.soundPackId) << "\"";
    if (profile.foleyVolume) ofs << ",\n    foley_volume: " << *profile.foleyVolume;
    if (profile.ambienceId) ofs << ",\n    ambience: \"" << escapeEatsString(*profile.ambienceId) << "\"";
    if (profile.ambienceVolume) ofs << ",\n    ambience_volume: " << *profile.ambienceVolume;
    if (profile.musicId) ofs << ",\n    music: \"" << escapeEatsString(*profile.musicId) << "\"";
    if (profile.musicVolume) ofs << ",\n    music_volume: " << *profile.musicVolume;
    ofs << ",\n    lighting: {\n";
    ofs << "        preset: " << (profile.lightingPreset ? static_cast<int>(*profile.lightingPreset) : 6);
    if (profile.lightAngle) ofs << ",\n        angle: " << static_cast<int>(*profile.lightAngle);
    if (profile.lightPosX) ofs << ",\n        pos_x: " << *profile.lightPosX;
    if (profile.lightPosY) ofs << ",\n        pos_y: " << *profile.lightPosY;
    if (profile.lightHeight) ofs << ",\n        height: " << *profile.lightHeight;
    if (profile.shadowGobo) ofs << ",\n        shadow_gobo: " << static_cast<int>(*profile.shadowGobo);
    if (profile.lightWaver) ofs << ",\n        waver: " << *profile.lightWaver;
    if (profile.lightWaverSpeed) ofs << ",\n        waver_speed: " << *profile.lightWaverSpeed;
    if (profile.lightFlicker) ofs << ",\n        flicker: " << *profile.lightFlicker;
    if (profile.lightColorPreset) ofs << ",\n        light_color: " << static_cast<int>(*profile.lightColorPreset);
    if (profile.lightMotionMode) ofs << ",\n        light_motion: " << static_cast<int>(*profile.lightMotionMode);
    if (profile.lightModulationMode) ofs << ",\n        light_modulation: " << static_cast<int>(*profile.lightModulationMode);
    if (profile.goboSoftness) ofs << ",\n        gobo_softness: " << *profile.goboSoftness;
    if (profile.goboOffsetX) ofs << ",\n        gobo_offset_x: " << *profile.goboOffsetX;
    if (profile.goboOffsetY) ofs << ",\n        gobo_offset_y: " << *profile.goboOffsetY;
    if (profile.goboScale) ofs << ",\n        gobo_scale: " << *profile.goboScale;
    if (profile.goboRotation) ofs << ",\n        gobo_rotation: " << *profile.goboRotation;
    if (profile.tableOverlayPattern) ofs << ",\n        overlay_pattern: " << static_cast<int>(*profile.tableOverlayPattern);
    if (profile.tableOverlayFinish) ofs << ",\n        overlay_finish: " << static_cast<int>(*profile.tableOverlayFinish);
    if (profile.tableOverlayOpacity) ofs << ",\n        overlay_opacity: " << *profile.tableOverlayOpacity;
    if (profile.tableOverlayOffsetX) ofs << ",\n        overlay_offset_x: " << *profile.tableOverlayOffsetX;
    if (profile.tableOverlayOffsetY) ofs << ",\n        overlay_offset_y: " << *profile.tableOverlayOffsetY;
    if (profile.tableOverlayScale) ofs << ",\n        overlay_scale: " << *profile.tableOverlayScale;
    if (profile.tableOverlayRotation) ofs << ",\n        overlay_rotation: " << *profile.tableOverlayRotation;
    if (profile.tableOverlaySurfaceBlend) ofs << ",\n        overlay_surface_blend: " << *profile.tableOverlaySurfaceBlend;
    if (profile.tableOverlayBlur) ofs << ",\n        overlay_blur: " << *profile.tableOverlayBlur;
    if (profile.cloudOpacity) ofs << ",\n        cloud_opacity: " << *profile.cloudOpacity;
    if (profile.dustMotesIntensity) ofs << ",\n        dust_motes: " << *profile.dustMotesIntensity;
    if (profile.rainIntensity) ofs << ",\n        rain_intensity: " << *profile.rainIntensity;
    if (profile.snowIntensity) ofs << ",\n        snow_intensity: " << *profile.snowIntensity;
    if (profile.sceneDarkness) ofs << ",\n        scene_darkness: " << *profile.sceneDarkness;
    if (profile.lightStrength) ofs << ",\n        light_strength: " << *profile.lightStrength;
    ofs << "\n    }\n})\n";
#else
    (void)fp;
    (void)sp;
#endif
}
} // namespace

bool SettingsManager::saveUserPreset(const std::string& name, const GameSceneProfile& profile, std::string& outPresetId) {
    std::string baseSlug;
    for (char ch : name) {
        unsigned char c = static_cast<unsigned char>(ch);
        if (std::isalnum(c)) baseSlug += static_cast<char>(std::tolower(c));
        else if (ch == ' ' || ch == '-' || ch == '_') {
            if (baseSlug.empty() || baseSlug.back() != '_') baseSlug += '_';
        }
    }
    while (!baseSlug.empty() && baseSlug.back() == '_') baseSlug.pop_back();
    if (baseSlug.empty()) baseSlug = "custom_preset";

    std::string slug = baseSlug;
    int suffix = 2;
    while (findPreset(slug) != nullptr) {
        slug = baseSlug + "_" + std::to_string(suffix++);
    }
    outPresetId = slug;

    ScenePreset sp;
    sp.id = slug;
    sp.name = name.empty() ? slug : name;
    sp.description = "User-saved deck & scene preset.";
    sp.isBuiltin = false;
    sp.profile = profile;

#if !defined(__EMSCRIPTEN__)
    const std::string userDir = getUserPresetsDir();
    try {
        std::filesystem::create_directories(userDir);
        const std::filesystem::path fp = std::filesystem::path(userDir) / (slug + ".eats");
        sp.filePath = fp.string();
        writePresetEatsFile(fp, sp);
    } catch (...) {}
#endif

    auto it = std::find_if(presets_.begin(), presets_.end(), [&](const ScenePreset& x) { return x.id == sp.id; });
    if (it != presets_.end()) *it = std::move(sp);
    else presets_.push_back(std::move(sp));

    if (!settings_.presetOrder.empty()) {
        if (std::find(settings_.presetOrder.begin(), settings_.presetOrder.end(), outPresetId) == settings_.presetOrder.end()) {
            settings_.presetOrder.push_back(outPresetId);
        }
    }
    return true;
}

bool SettingsManager::updateUserPreset(const std::string& presetId, const GameSceneProfile& profile) {
    if (presetId.empty()) return false;
    auto it = std::find_if(presets_.begin(), presets_.end(), [&](const ScenePreset& x) { return x.id == presetId; });
    if (it == presets_.end() || it->isBuiltin) return false;

    it->profile = profile;
#if !defined(__EMSCRIPTEN__)
    const std::string userDir = getUserPresetsDir();
    try {
        std::filesystem::create_directories(userDir);
        const std::filesystem::path fp = it->filePath.empty()
            ? (std::filesystem::path(userDir) / (it->id + ".eats"))
            : std::filesystem::path(it->filePath);
        it->filePath = fp.string();
        writePresetEatsFile(fp, *it);
    } catch (...) {}
#endif
    return true;
}

bool SettingsManager::renameUserPreset(const std::string& presetId, const std::string& newName) {
    if (presetId.empty()) return false;
    size_t start = 0;
    while (start < newName.size() && std::isspace(static_cast<unsigned char>(newName[start]))) ++start;
    size_t end = newName.size();
    while (end > start && std::isspace(static_cast<unsigned char>(newName[end - 1]))) --end;
    if (end <= start) return false;
    const std::string trimmed = newName.substr(start, end - start);

    auto it = std::find_if(presets_.begin(), presets_.end(), [&](const ScenePreset& x) { return x.id == presetId; });
    if (it == presets_.end() || it->isBuiltin) return false;

    it->name = trimmed;
#if !defined(__EMSCRIPTEN__)
    const std::string userDir = getUserPresetsDir();
    try {
        std::filesystem::create_directories(userDir);
        const std::filesystem::path fp = it->filePath.empty()
            ? (std::filesystem::path(userDir) / (it->id + ".eats"))
            : std::filesystem::path(it->filePath);
        it->filePath = fp.string();
        writePresetEatsFile(fp, *it);
    } catch (...) {}
#endif
    return true;
}

bool SettingsManager::deleteUserPreset(const std::string& presetId) {
    if (presetId.empty()) return false;
    auto it = std::find_if(presets_.begin(), presets_.end(), [&](const ScenePreset& x) { return x.id == presetId; });
    if (it == presets_.end() || it->isBuiltin) return false;

#if !defined(__EMSCRIPTEN__)
    try {
        const std::string userDir = getUserPresetsDir();
        const std::filesystem::path fp = it->filePath.empty()
            ? (std::filesystem::path(userDir) / (it->id + ".eats"))
            : std::filesystem::path(it->filePath);
        std::error_code ec;
        std::filesystem::remove(fp, ec);
    } catch (...) {}
#endif

    presets_.erase(it);
    settings_.presetOrder.erase(
        std::remove(settings_.presetOrder.begin(), settings_.presetOrder.end(), presetId),
        settings_.presetOrder.end()
    );
    if (settings_.defaultPresetId == presetId) {
        settings_.defaultPresetId.clear();
    }
    for (auto gpIt = settings_.gamePresets.begin(); gpIt != settings_.gamePresets.end(); ) {
        if (gpIt->second == presetId) {
            gpIt = settings_.gamePresets.erase(gpIt);
        } else {
            ++gpIt;
        }
    }
    return true;
}

bool SettingsManager::movePreset(const std::string& presetId, int delta) {
    if (presetId.empty() || delta == 0 || presets_.size() < 2) return false;
    int idx = -1;
    for (int i = 0; i < static_cast<int>(presets_.size()); ++i) {
        if (presets_[static_cast<size_t>(i)].id == presetId) {
            idx = i;
            break;
        }
    }
    if (idx < 0) return false;
    const int step = (delta < 0) ? -1 : 1;
    const int target = idx + step;
    if (target < 0 || target >= static_cast<int>(presets_.size())) return false;

    std::swap(presets_[static_cast<size_t>(idx)], presets_[static_cast<size_t>(target)]);
    settings_.presetOrder.clear();
    settings_.presetOrder.reserve(presets_.size());
    for (const auto& p : presets_) {
        settings_.presetOrder.push_back(p.id);
    }
    return true;
}

void SettingsManager::applyPresetOrder() {
    if (settings_.presetOrder.empty() || presets_.size() < 2) return;
    std::unordered_map<std::string, size_t> rank;
    rank.reserve(settings_.presetOrder.size());
    for (size_t i = 0; i < settings_.presetOrder.size(); ++i) {
        rank.emplace(settings_.presetOrder[i], i);
    }
    const size_t fallbackRank = settings_.presetOrder.size();
    std::stable_sort(presets_.begin(), presets_.end(), [&](const ScenePreset& a, const ScenePreset& b) {
        auto itA = rank.find(a.id);
        auto itB = rank.find(b.id);
        const size_t rA = (itA != rank.end()) ? itA->second : fallbackRank;
        const size_t rB = (itB != rank.end()) ? itB->second : fallbackRank;
        return rA < rB;
    });
}

std::string SettingsManager::activePresetForGame(const std::string& gameId) const {
    if (!gameId.empty()) {
        auto it = settings_.gamePresets.find(gameId);
        if (it != settings_.gamePresets.end() && !it->second.empty()) {
            return it->second;
        }
    }
    return settings_.defaultPresetId;
}

void SettingsManager::setDefaultPreset(const std::string& presetId) {
    settings_.defaultPresetId = presetId;
}

void SettingsManager::setGamePreset(const std::string& gameId, const std::string& presetId) {
    if (gameId.empty()) return;
    if (presetId.empty()) {
        settings_.gamePresets.erase(gameId);
    } else {
        settings_.gamePresets[gameId] = presetId;
    }
}

bool SettingsManager::isFavorite(const std::string& gameId) const {
    if (gameId.empty()) return false;
    return std::find(settings_.favorites.begin(), settings_.favorites.end(), gameId) != settings_.favorites.end();
}

void SettingsManager::toggleFavorite(const std::string& gameId) {
    if (gameId.empty()) return;
    auto it = std::find(settings_.favorites.begin(), settings_.favorites.end(), gameId);
    if (it != settings_.favorites.end()) {
        settings_.favorites.erase(it);
    } else {
        settings_.favorites.push_back(gameId);
    }
    save();
}

void SettingsManager::recordRecentGame(const std::string& gameId, size_t maxEntries) {
    if (gameId.empty() || maxEntries == 0) return;
    auto& list = settings_.recentGameIds;
    auto it = std::find(list.begin(), list.end(), gameId);
    if (it != list.end()) {
        if (it == list.begin()) return;
        list.erase(it);
    }
    list.insert(list.begin(), gameId);
    if (list.size() > maxEntries) {
        list.resize(maxEntries);
    }
    save();
}

bool SettingsManager::isLayoutFamilyEnabled(const std::string& gameId, const std::string& family) const {
    if (gameId.empty() || family.empty()) return true;
    auto it = settings_.disabledLayoutFamilies.find(gameId);
    if (it == settings_.disabledLayoutFamilies.end()) return true;
    return std::find(it->second.begin(), it->second.end(), family) == it->second.end();
}

int32_t SettingsManager::enabledLayoutFamilyCount(const std::string& gameId, const std::vector<std::string>& allFamilies) const {
    if (allFamilies.empty()) return 0;
    int32_t count = 0;
    for (const auto& f : allFamilies) {
        if (isLayoutFamilyEnabled(gameId, f)) ++count;
    }
    return count;
}

bool SettingsManager::isLayoutFilterActive(const std::string& gameId, const std::vector<std::string>& allFamilies) const {
    if (gameId.empty() || allFamilies.empty()) return false;
    const int32_t enabled = enabledLayoutFamilyCount(gameId, allFamilies);
    return enabled > 0 && enabled < static_cast<int32_t>(allFamilies.size());
}

bool SettingsManager::setLayoutFamilyEnabled(const std::string& gameId, const std::string& family, bool enabled, const std::vector<std::string>& allFamilies) {
    if (gameId.empty() || family.empty()) return false;
    if (enabled) {
        auto it = settings_.disabledLayoutFamilies.find(gameId);
        if (it != settings_.disabledLayoutFamilies.end()) {
            auto& vec = it->second;
            vec.erase(std::remove(vec.begin(), vec.end(), family), vec.end());
            if (vec.empty()) settings_.disabledLayoutFamilies.erase(it);
        }
        save();
        return true;
    }
    // Prevent disabling the last remaining enabled family
    if (enabledLayoutFamilyCount(gameId, allFamilies) <= 1 && isLayoutFamilyEnabled(gameId, family)) {
        return false;
    }
    auto& vec = settings_.disabledLayoutFamilies[gameId];
    if (std::find(vec.begin(), vec.end(), family) == vec.end()) {
        vec.push_back(family);
    }
    save();
    return true;
}

void SettingsManager::enableAllLayoutFamilies(const std::string& gameId) {
    if (gameId.empty()) return;
    settings_.disabledLayoutFamilies.erase(gameId);
    save();
}

void SettingsManager::setOnlyLayoutFamily(const std::string& gameId, const std::string& family, const std::vector<std::string>& allFamilies) {
    if (gameId.empty() || family.empty() || allFamilies.empty()) return;
    std::vector<std::string> disabled;
    for (const auto& f : allFamilies) {
        if (f != family) disabled.push_back(f);
    }
    if (disabled.empty()) {
        settings_.disabledLayoutFamilies.erase(gameId);
    } else {
        settings_.disabledLayoutFamilies[gameId] = std::move(disabled);
    }
    save();
}

} // namespace solengine

