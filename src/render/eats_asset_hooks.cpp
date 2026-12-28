#include "solengine/eats_asset_hooks.hpp"
#include "solengine/eats_package_loader.hpp"
#include "solengine/audio_foley.hpp"
#include "solengine/card_texture_cache.hpp"
#include "solengine/postfx_system.hpp"
#include "solengine/procedural_background.hpp"
#include "solengine/script_rule_engine.hpp"
#include "solengine/settings_manager.hpp"
#include "solengine/victory_anim_registry.hpp"
#include "solengine/setting_registry.hpp"
#include "eatsbits/eatscript/evaluator.hpp"
#include "eatsbits/eatscript/wgsl_transpiler.hpp"
#include "eatsbits/ui/base64.hpp"

#include <algorithm>
#include <cctype>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace solengine {

using eatsbits::eatscript::Value;

namespace {

std::string toLowerAscii(std::string s) {
    for (char& c : s) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

std::string serializeSoundPackScript(const Value& d) {
    std::ostringstream ss;
    if (d.hasKey("master_volume")) {
        ss << "audio.set_master_volume(" << d.get("master_volume").asNumber(0.85) << ")\n";
    }
    if (d.hasKey("master_variance")) {
        ss << "audio.set_master_variance(" << d.get("master_variance").asNumber(1.0) << ")\n";
    }
    if (d.hasKey("physical_params")) {
        const Value ppVal = d.get("physical_params");
        if (ppVal.isDict()) {
            const auto& pp = ppVal.asDict();
            ss << "audio.set_physical_params({\n";
            bool first = true;
            for (const auto& [k, v] : pp) {
                if (!first) ss << ",\n";
                ss << "    " << k << ": " << v.asNumber(0.0);
                first = false;
            }
            ss << "\n})\n";
        }
    }
    return ss.str();
}

void attachRenderEatsAssetHooks(
    eatsbits::eatscript::Evaluator& ev,
    const std::string& source,
    const std::string& virtualPath,
    EatsLoadResult& outResult,
    AudioFoleyEngine* foley
) {
    auto noop = [](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        return Value(true);
    };

    // 3. sol.define_theme / sol.set_theme
    auto defineThemeFn = [&source, &virtualPath, &outResult](
                             const std::vector<Value>& args,
                             const std::map<std::string, Value>&) -> Value {
        if (args.empty() || !args[0].isDict()) return Value(false);
        const auto& d = args[0];
        TableThemeDef def{};
        def.id = toLowerAscii(d.get("id").asString());
        def.name = d.get("name").asString();
        if (def.id.empty()) return Value(false);
        if (def.name.empty()) def.name = def.id;
        def.filePath = virtualPath;
        def.isProcedural = d.get("procedural", Value(true)).asBoolean(true);
        def.roughness = d.get("roughness", Value(0.85)).asFloat(0.85f);
        def.relief = d.get("relief", Value(1.6)).asFloat(1.6f);
        def.optionLabel = d.get("option_label").asString();
        if (d.hasKey("options")) {
            const Value optsVal = d.get("options");
            if (optsVal.isList()) {
                for (const auto& opt : optsVal.asList()) {
                    if (!opt.isDict()) continue;
                    ThemeOptionChoice ch{};
                    ch.id = toLowerAscii(opt.get("id").asString());
                    ch.name = opt.get("name").asString();
                    if (opt.hasKey("u")) {
                        const Value uv = opt.get("u");
                        if (uv.isList()) {
                            const auto& ulist = uv.asList();
                            for (size_t i = 0; i < 4 && i < ulist.size(); ++i) {
                                ch.u[i] = ulist[i].asFloat(0.0f);
                            }
                        }
                    }
                    def.options.push_back(std::move(ch));
                }
            }
        }
        if (d.hasKey("accent_lights")) {
            const Value alVal = d.get("accent_lights");
            if (alVal.isList()) {
                for (const auto& item : alVal.asList()) {
                    if (def.accentLights.size() >= eatsbits::ui::kMaxAccentLights) break;
                    AccentLightDef al{};
                    if (parseAccentLightFromValue(item, al)) {
                        def.accentLights.push_back(std::move(al));
                    }
                }
            }
        }
        ProceduralBackgroundSystem::instance().registerTheme(def, source);
        outResult.themeIds.push_back(def.id);
        return Value(true);
    };
    ev.registerMemberFunction("sol", "define_theme", defineThemeFn);
    ev.registerMemberFunction("sol", "set_theme", defineThemeFn);
    ev.registerMemberFunction("sol", "create_theme", defineThemeFn);

    // 4. sol.define_deck({...})
    ev.registerMemberFunction("sol", "define_deck",
        [&virtualPath, &outResult](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
            if (args.empty() || !args[0].isDict()) return Value(false);
            const auto& d = args[0];
            CardTextureCache::DeckDef def{};
            def.id = toLowerAscii(d.get("id").asString());
            def.name = d.get("name").asString();
            if (def.id.empty()) return Value(false);
            if (def.name.empty()) def.name = def.id;
            def.filePath = virtualPath;
            def.format = toLowerAscii(d.get("format").asString());
            def.blobBase64 = d.get("blob").asString();
            if (def.blobBase64.empty()) def.blobBase64 = d.get("deck_blob").asString();
            def.cornerRadius = d.get("corner_radius", Value(-1.0)).asFloat(-1.0f);
            def.supportsSeed = d.get("seeded", Value(false)).asBoolean() ||
                               d.get("supports_seed", Value(false)).asBoolean();
            def.pixelArt = d.get("pixel_art", Value(false)).asBoolean();
            def.responsivePixelArt = d.get("responsive", Value(false)).asBoolean() ||
                                     (d.hasKey("tiers") && d.get("tiers").isList() && !d.get("tiers").asList().empty());
            CardTextureCache::instance().registerDeck(def);
            outResult.deckIds.push_back(def.id);
            return Value(true);
        });
    ev.registerMemberFunction("sol", "set_deck", noop);
    ev.registerMemberFunction("sol", "set_emsh_deck", noop);
    ev.registerMemberFunction("sol", "set_background", noop);
    ev.registerMemberFunction("sol", "set_corner_radius", noop);

    // 5. sol.define_ambience / ambience.define_environment
    auto defineAmbienceFn = [&virtualPath, &outResult, foley](
                                const std::vector<Value>& args,
                                const std::map<std::string, Value>&) -> Value {
        if (args.empty()) return Value(false);
        AmbienceEnvDef env{};
        if (!AudioFoleyEngine::parseAmbienceDict(args[0], env) || env.id.empty()) {
            return Value(false);
        }
        env.filePath = virtualPath;
        AudioFoleyEngine::registerAmbience(env);
        (void)foley;
        outResult.ambienceIds.push_back(env.id);
        return Value(true);
    };
    ev.registerMemberFunction("sol", "define_ambience", defineAmbienceFn);
    ev.registerMemberFunction("ambience", "define_environment", defineAmbienceFn);

    // 6. sol.define_sound_pack({...})
    ev.registerMemberFunction("sol", "define_sound_pack",
        [&source, &virtualPath, &outResult](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
            if (args.empty() || !args[0].isDict()) return Value(false);
            const auto& d = args[0];
            SoundPackDef sp{};
            sp.id = toLowerAscii(d.get("id").asString());
            sp.name = d.get("name").asString();
            if (sp.id.empty()) return Value(false);
            if (sp.name.empty()) sp.name = sp.id;
            sp.author = d.get("author").asString();
            sp.description = d.get("description").asString();
            sp.filePath = virtualPath;
            sp.scriptSource = d.hasKey("configure") ? source : serializeSoundPackScript(d);
            AudioFoleyEngine::registerSoundPack(sp);
            outResult.soundPackIds.push_back(sp.id);
            return Value(true);
        });
    for (const char* m : {"set_master_volume", "set_master_variance", "set_physical_params",
                          "define_sound", "map_sound", "register_sound", "list_sounds", "play",
                          "define_sequence", "apply_preset", "embed_sound",
                          "embed_sample", "clear_embeds", "clear_embedded"}) {
        ev.registerMemberFunction("audio", m, noop);
    }

    // 7. sol.define_postfx / sol.set_postfx
    auto definePostFxFn = [&source, &virtualPath, &outResult](
                              const std::vector<Value>& args,
                              const std::map<std::string, Value>&) -> Value {
        if (args.empty() || !args[0].isDict()) return Value(false);
        const auto& d = args[0];
        PostFxDef def{};
        def.id = toLowerAscii(d.get("id").asString());
        def.name = d.get("name").asString();
        if (def.id.empty()) return Value(false);
        if (def.name.empty()) def.name = def.id;
        def.author = d.get("author").asString();
        def.description = d.get("description").asString();
        def.filePath = virtualPath;
        def.shaderFunc = d.get("shader").asString();
        def.builtinFilter = toLowerAscii(d.get("filter").asString());
        def.mouseWarp = toLowerAscii(d.get("mouse_warp").asString());
        def.optionLabel = d.get("option_label").asString();
        def.gpuCost = d.get("gpu_cost", Value("Low")).asString();
        def.defaultParam1 = d.get("param1", Value(0.0)).asFloat(0.0f);
        def.defaultParam2 = d.get("param2", Value(0.0)).asFloat(0.0f);

        const std::string inlineWgsl = d.get("wgsl").asString();
        if (!inlineWgsl.empty()) {
            if (inlineWgsl.find("struct PostFxUniforms") != std::string::npos) {
                def.wgslSource = inlineWgsl;
            } else {
                def.wgslSource = eatsbits::eatscript::WgslShaderTranspiler::buildPostFxPreamble() + "\n" + inlineWgsl;
            }
        } else if (!def.builtinFilter.empty()) {
            def.wgslSource = PostFxSystem::buildBuiltinFilterWgsl(def.builtinFilter);
        } else {
            eatsbits::eatscript::WgslShaderTranspiler transpiler;
            def.wgslSource = transpiler.transpilePostFxSource(source, def.shaderFunc, nullptr);
        }

        if (d.hasKey("options")) {
            const Value optsVal = d.get("options");
            if (optsVal.isList()) {
                for (const auto& opt : optsVal.asList()) {
                    if (!opt.isDict()) continue;
                    PostFxOptionChoice ch{};
                    ch.id = toLowerAscii(opt.get("id").asString());
                    ch.name = opt.get("name").asString();
                    ch.param1 = opt.get("param1", Value(0.0)).asFloat(0.0f);
                    ch.param2 = opt.get("param2", Value(0.0)).asFloat(0.0f);
                    if (opt.hasKey("u")) {
                        const Value uv = opt.get("u");
                        if (uv.isList()) {
                            const auto& ul = uv.asList();
                            for (size_t i = 0; i < 4 && i < ul.size(); ++i) {
                                ch.u[i] = ul[i].asFloat(0.0f);
                            }
                        }
                    }
                    if (!ch.id.empty()) {
                        if (ch.name.empty()) ch.name = ch.id;
                        def.options.push_back(std::move(ch));
                    }
                }
            }
        }
        PostFxSystem::instance().registerEffect(def);
        outResult.postFxIds.push_back(def.id);
        return Value(true);
    };
    ev.registerMemberFunction("sol", "define_postfx", definePostFxFn);
    ev.registerMemberFunction("sol", "set_postfx", definePostFxFn);

    // 8. sol.define_preset({...})
    ev.registerMemberFunction("sol", "define_preset",
        [&virtualPath, &outResult](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
            if (args.empty() || !args[0].isDict()) return Value(false);
            const auto& d = args[0];
            ScenePreset sp{};
            sp.id = toLowerAscii(d.get("id").asString());
            sp.name = d.get("name").asString();
            if (sp.id.empty()) return Value(false);
            if (sp.name.empty()) sp.name = sp.id;
            sp.description = d.get("description").asString();
            sp.filePath = virtualPath;
            sp.isBuiltin = false;
            sp.hidden = d.hasKey("hidden") ? d.get("hidden").asBoolean(false) : false;

            auto& p = sp.profile;
            if (d.hasKey("deck")) p.deckSlug = d.get("deck").asString();
            if (d.hasKey("deck_theme")) {
                p.deckTheme = static_cast<DeckThemeId>(std::clamp(d.get("deck_theme").asInt(0), 0, static_cast<int>(DeckThemeId::Count) - 1));
            }
            if (d.hasKey("low_poly_seed")) p.lowPolySeed = static_cast<uint32_t>(std::max(1, d.get("low_poly_seed").asInt(42)));
            if (d.hasKey("card_back")) p.cardBackId = d.get("card_back").asString();
            if (d.hasKey("animate_card_backs")) {
                p.animateCardBacks = d.get("animate_card_backs").asBoolean(false);
            } else if (d.hasKey("deck") || d.hasKey("card_back")) {
                p.animateCardBacks = false;
            }
            if (d.hasKey("custom_card_back") && d.get("custom_card_back").isDict()) {
                const auto& cb = d.get("custom_card_back");
                CustomCardBackConfig cfg;
                if (cb.hasKey("background_theme")) cfg.backgroundThemeId = cb.get("background_theme").asString();
                else if (cb.hasKey("backgroundThemeId")) cfg.backgroundThemeId = cb.get("backgroundThemeId").asString();
                if (cb.hasKey("background_option")) cfg.backgroundOptionId = cb.get("background_option").asString();
                else if (cb.hasKey("backgroundOptionId")) cfg.backgroundOptionId = cb.get("backgroundOptionId").asString();
                if (cb.hasKey("fill_style")) {
                    cfg.fillStyle = static_cast<CustomBackFillStyle>(std::clamp(cb.get("fill_style").asInt(0), 0, static_cast<int>(CustomBackFillStyle::Count) - 1));
                } else if (cb.hasKey("fillStyle")) {
                    cfg.fillStyle = static_cast<CustomBackFillStyle>(std::clamp(cb.get("fillStyle").asInt(0), 0, static_cast<int>(CustomBackFillStyle::Count) - 1));
                }
                if (cb.hasKey("frame_style")) {
                    cfg.frameStyle = static_cast<CustomBackFrameStyle>(std::clamp(cb.get("frame_style").asInt(2), 0, static_cast<int>(CustomBackFrameStyle::Count) - 1));
                } else if (cb.hasKey("frameStyle")) {
                    cfg.frameStyle = static_cast<CustomBackFrameStyle>(std::clamp(cb.get("frameStyle").asInt(2), 0, static_cast<int>(CustomBackFrameStyle::Count) - 1));
                }
                if (cb.hasKey("trim_finish")) {
                    cfg.trimFinish = static_cast<CustomBackTrimFinish>(std::clamp(cb.get("trim_finish").asInt(0), 0, static_cast<int>(CustomBackTrimFinish::Count) - 1));
                } else if (cb.hasKey("trimFinish")) {
                    cfg.trimFinish = static_cast<CustomBackTrimFinish>(std::clamp(cb.get("trimFinish").asInt(0), 0, static_cast<int>(CustomBackTrimFinish::Count) - 1));
                }
                if (cb.hasKey("center_art")) {
                    cfg.centerArt = static_cast<CustomBackCenterArt>(std::clamp(cb.get("center_art").asInt(1), 0, static_cast<int>(CustomBackCenterArt::Count) - 1));
                } else if (cb.hasKey("centerArt")) {
                    cfg.centerArt = static_cast<CustomBackCenterArt>(std::clamp(cb.get("centerArt").asInt(1), 0, static_cast<int>(CustomBackCenterArt::Count) - 1));
                }
                if (cb.hasKey("blend_mode")) {
                    cfg.blendMode = static_cast<CustomBackBlendMode>(std::clamp(cb.get("blend_mode").asInt(0), 0, static_cast<int>(CustomBackBlendMode::Count) - 1));
                } else if (cb.hasKey("blendMode")) {
                    cfg.blendMode = static_cast<CustomBackBlendMode>(std::clamp(cb.get("blendMode").asInt(0), 0, static_cast<int>(CustomBackBlendMode::Count) - 1));
                }
                if (cb.hasKey("center_art_mirrored")) cfg.centerArtMirrored = cb.get("center_art_mirrored").asBoolean(false);
                else if (cb.hasKey("centerArtMirrored")) cfg.centerArtMirrored = cb.get("centerArtMirrored").asBoolean(false);
                if (cb.hasKey("seed")) cfg.seed = static_cast<uint32_t>(std::max(1, cb.get("seed").asInt(1)));
                p.customCardBack = std::move(cfg);
            }
            if (d.hasKey("card_wear")) p.cardWear = static_cast<CardWearLevel>(std::clamp(d.get("card_wear").asInt(1), 0, static_cast<int>(CardWearLevel::Count) - 1));
            if (d.hasKey("card_stock")) p.cardStock = static_cast<CardStock>(std::clamp(d.get("card_stock").asInt(1), 0, static_cast<int>(CardStock::Count) - 1));
            if (d.hasKey("card_style_id")) p.cardStyleId = d.get("card_style_id").asString();
            else if (d.hasKey("card_style")) p.cardStyleId = d.get("card_style").asString();
            if (d.hasKey("card_style_option")) p.cardStyleOption = d.get("card_style_option").asString();
            if (!p.cardStyleId && d.hasKey("deck")) {
                p.cardStyleId = "none";
                p.cardStyleOption = "";
            }
            if (d.hasKey("animate_card_styles")) {
                p.animateCardStyles = d.get("animate_card_styles").asBoolean(false);
            } else if (d.hasKey("deck") || d.hasKey("card_style_id") || d.hasKey("card_style")) {
                p.animateCardStyles = false;
            }
            if (d.hasKey("card_corners")) p.cardCorners = static_cast<CardCornerStyle>(std::clamp(d.get("card_corners").asInt(0), 0, static_cast<int>(CardCornerStyle::Count) - 1));
            if (d.hasKey("card_deviation")) p.cardDeviation = std::clamp(d.get("card_deviation").asFloat(0.35f), 0.0f, 1.0f);
            if (d.hasKey("theme")) p.tableThemeSlug = d.get("theme").asString();
            if (d.hasKey("table_theme")) {
                p.tableTheme = static_cast<TableThemeId>(std::clamp(d.get("table_theme").asInt(0), 0, static_cast<int>(TableThemeId::Count) - 1));
            }
            if (d.hasKey("theme_option")) p.tableThemeOption = d.get("theme_option").asString();
            if (d.hasKey("table_tint")) p.tableTint = parseTableTint(d.get("table_tint").asString());
            if (d.hasKey("postfx")) p.postFxId = d.get("postfx").asString();
            if (d.hasKey("postfx_option")) p.postFxOption = d.get("postfx_option").asString();
            if (d.hasKey("postfx_intensity")) p.postFxIntensity = std::clamp(d.get("postfx_intensity").asFloat(1.0f), 0.0f, 1.0f);
            if (d.hasKey("postfx_affect_ui")) {
                p.postFxAffectUi = d.get("postfx_affect_ui").asBoolean(false);
            } else if (d.hasKey("postfx")) {
                p.postFxAffectUi = false;
            }
            if (d.hasKey("show_table_markings")) p.showTableMarkings = d.get("show_table_markings").asBoolean(true);
            if (d.hasKey("sound_pack")) p.soundPackId = d.get("sound_pack").asString();
            if (d.hasKey("foley_volume")) p.foleyVolume = std::clamp(d.get("foley_volume").asFloat(0.85f), 0.0f, 1.0f);
            if (d.hasKey("ambience")) p.ambienceId = d.get("ambience").asString();
            if (d.hasKey("ambience_volume")) p.ambienceVolume = std::clamp(d.get("ambience_volume").asFloat(0.55f), 0.0f, 1.0f);
            if (d.hasKey("music")) p.musicId = d.get("music").asString();
            if (d.hasKey("music_volume")) p.musicVolume = std::clamp(d.get("music_volume").asFloat(0.45f), 0.0f, 1.0f);
            if (d.hasKey("stock_position")) {
                p.stockPosition = static_cast<StockPosition>(std::clamp(d.get("stock_position").asInt(0), 0, 3));
            }
            if (d.hasKey("auto_finish")) {
                p.autoFinish = d.get("auto_finish").asBoolean(true);
            }
            if (d.hasKey("victory_anim")) {
                const Value va = d.get("victory_anim");
                if (va.isString()) {
                    p.victoryAnimId = VictoryAnimRegistry::instance().canonicalId(va.asString());
                } else {
                    p.victoryAnimId = legacyVictoryAnimIdFromInt(va.asInt(0));
                }
            }
            if (d.hasKey("rain_intensity")) p.rainIntensity = std::clamp(d.get("rain_intensity").asFloat(0.0f), 0.0f, 1.0f);
            else if (d.hasKey("rain")) p.rainIntensity = std::clamp(d.get("rain").asFloat(0.0f), 0.0f, 1.0f);
            if (d.hasKey("snow_intensity")) p.snowIntensity = std::clamp(d.get("snow_intensity").asFloat(0.0f), 0.0f, 1.0f);
            else if (d.hasKey("snow")) p.snowIntensity = std::clamp(d.get("snow").asFloat(0.0f), 0.0f, 1.0f);
            if (d.hasKey("light_color")) p.lightColorPreset = static_cast<uint8_t>(std::clamp(d.get("light_color").asInt(0), 0, 10));
            if (d.hasKey("light_motion")) p.lightMotionMode = static_cast<uint8_t>(std::clamp(d.get("light_motion").asInt(0), 0, 3));
            if (d.hasKey("light_modulation")) p.lightModulationMode = static_cast<uint8_t>(std::clamp(d.get("light_modulation").asInt(0), 0, 3));
            if (d.hasKey("overlay_pattern")) p.tableOverlayPattern = static_cast<uint8_t>(std::clamp(d.get("overlay_pattern").asInt(0), 0, 5));
            if (d.hasKey("overlay_finish")) p.tableOverlayFinish = static_cast<uint8_t>(std::clamp(d.get("overlay_finish").asInt(0), 0, 5));
            if (d.hasKey("overlay_opacity")) p.tableOverlayOpacity = std::clamp(d.get("overlay_opacity").asFloat(0.36f), 0.0f, 1.0f);
            if (d.hasKey("overlay_offset_x")) p.tableOverlayOffsetX = std::clamp(d.get("overlay_offset_x").asFloat(0.0f), -0.75f, 0.75f);
            if (d.hasKey("overlay_offset_y")) p.tableOverlayOffsetY = std::clamp(d.get("overlay_offset_y").asFloat(0.0f), -0.75f, 0.75f);
            if (d.hasKey("overlay_scale")) p.tableOverlayScale = std::clamp(d.get("overlay_scale").asFloat(1.0f), 0.40f, 2.50f);
            if (d.hasKey("overlay_rotation")) p.tableOverlayRotation = std::clamp(d.get("overlay_rotation").asFloat(0.0f), -180.0f, 180.0f);
            if (d.hasKey("overlay_surface_blend")) p.tableOverlaySurfaceBlend = std::clamp(d.get("overlay_surface_blend").asFloat(0.65f), 0.0f, 1.0f);
            if (d.hasKey("overlay_blur")) p.tableOverlayBlur = std::clamp(d.get("overlay_blur").asFloat(0.25f), 0.0f, 1.0f);

            if (d.hasKey("lighting") && d.get("lighting").isDict()) {
                const auto& l = d.get("lighting");
                if (l.hasKey("preset")) p.lightingPreset = static_cast<LightingPreset>(std::clamp(l.get("preset").asInt(6), 0, 8));
                if (l.hasKey("angle")) p.lightAngle = static_cast<LightAngle>(std::clamp(l.get("angle").asInt(0), 0, static_cast<int>(LightAngle::Count) - 1));
                if (l.hasKey("pos_x")) p.lightPosX = std::clamp(l.get("pos_x").asFloat(0.50f), -0.40f, 1.40f);
                if (l.hasKey("pos_y")) p.lightPosY = std::clamp(l.get("pos_y").asFloat(0.28f), -0.40f, 1.40f);
                if (l.hasKey("height")) p.lightHeight = std::clamp(l.get("height").asFloat(360.0f), 160.0f, 700.0f);
                if (l.hasKey("shadow_gobo")) p.shadowGobo = static_cast<ShadowGobo>(std::clamp(l.get("shadow_gobo").asInt(1), 0, static_cast<int>(ShadowGobo::Count) - 1));
                if (l.hasKey("waver")) p.lightWaver = std::clamp(l.get("waver").asFloat(0.45f), 0.0f, 1.0f);
                if (l.hasKey("waver_speed")) p.lightWaverSpeed = std::clamp(l.get("waver_speed").asFloat(0.30f), 0.0f, 1.0f);
                if (l.hasKey("flicker")) p.lightFlicker = std::clamp(l.get("flicker").asFloat(0.0f), 0.0f, 1.0f);
                if (l.hasKey("light_color")) p.lightColorPreset = static_cast<uint8_t>(std::clamp(l.get("light_color").asInt(0), 0, 10));
                else if (!p.lightColorPreset) p.lightColorPreset = 0;
                if (l.hasKey("light_motion")) p.lightMotionMode = static_cast<uint8_t>(std::clamp(l.get("light_motion").asInt(0), 0, 3));
                else if (!p.lightMotionMode) p.lightMotionMode = 0;
                if (l.hasKey("light_modulation")) p.lightModulationMode = static_cast<uint8_t>(std::clamp(l.get("light_modulation").asInt(0), 0, 3));
                else if (!p.lightModulationMode) p.lightModulationMode = 0;
                if (l.hasKey("gobo_softness")) p.goboSoftness = std::clamp(l.get("gobo_softness").asFloat(0.50f), 0.05f, 1.0f);
                if (l.hasKey("gobo_offset_x")) p.goboOffsetX = std::clamp(l.get("gobo_offset_x").asFloat(0.0f), -0.75f, 0.75f);
                else p.goboOffsetX = 0.0f;
                if (l.hasKey("gobo_offset_y")) p.goboOffsetY = std::clamp(l.get("gobo_offset_y").asFloat(0.0f), -0.75f, 0.75f);
                else p.goboOffsetY = 0.0f;
                if (l.hasKey("gobo_scale")) p.goboScale = std::clamp(l.get("gobo_scale").asFloat(1.0f), 0.40f, 2.50f);
                else p.goboScale = 1.0f;
                if (l.hasKey("gobo_rotation")) p.goboRotation = std::clamp(l.get("gobo_rotation").asFloat(0.0f), -180.0f, 180.0f);
                else p.goboRotation = 0.0f;
                if (l.hasKey("overlay_pattern")) p.tableOverlayPattern = static_cast<uint8_t>(std::clamp(l.get("overlay_pattern").asInt(0), 0, 5));
                else if (!p.tableOverlayPattern) p.tableOverlayPattern = 0;
                if (l.hasKey("overlay_finish")) p.tableOverlayFinish = static_cast<uint8_t>(std::clamp(l.get("overlay_finish").asInt(0), 0, 5));
                else if (!p.tableOverlayFinish) p.tableOverlayFinish = 0;
                if (l.hasKey("overlay_opacity")) p.tableOverlayOpacity = std::clamp(l.get("overlay_opacity").asFloat(0.36f), 0.0f, 1.0f);
                else if (!p.tableOverlayOpacity) p.tableOverlayOpacity = 0.36f;
                if (l.hasKey("overlay_offset_x")) p.tableOverlayOffsetX = std::clamp(l.get("overlay_offset_x").asFloat(0.0f), -0.75f, 0.75f);
                else if (!p.tableOverlayOffsetX) p.tableOverlayOffsetX = 0.0f;
                if (l.hasKey("overlay_offset_y")) p.tableOverlayOffsetY = std::clamp(l.get("overlay_offset_y").asFloat(0.0f), -0.75f, 0.75f);
                else if (!p.tableOverlayOffsetY) p.tableOverlayOffsetY = 0.0f;
                if (l.hasKey("overlay_scale")) p.tableOverlayScale = std::clamp(l.get("overlay_scale").asFloat(1.0f), 0.40f, 2.50f);
                else if (!p.tableOverlayScale) p.tableOverlayScale = 1.0f;
                if (l.hasKey("overlay_rotation")) p.tableOverlayRotation = std::clamp(l.get("overlay_rotation").asFloat(0.0f), -180.0f, 180.0f);
                else if (!p.tableOverlayRotation) p.tableOverlayRotation = 0.0f;
                if (l.hasKey("overlay_surface_blend")) p.tableOverlaySurfaceBlend = std::clamp(l.get("overlay_surface_blend").asFloat(0.65f), 0.0f, 1.0f);
                else if (!p.tableOverlaySurfaceBlend) p.tableOverlaySurfaceBlend = 0.65f;
                if (l.hasKey("overlay_blur")) p.tableOverlayBlur = std::clamp(l.get("overlay_blur").asFloat(0.25f), 0.0f, 1.0f);
                else if (!p.tableOverlayBlur) p.tableOverlayBlur = 0.25f;
                if (l.hasKey("cloud_opacity")) p.cloudOpacity = std::clamp(l.get("cloud_opacity").asFloat(0.15f), 0.0f, 1.0f);
                else p.cloudOpacity = 0.0f;
                if (l.hasKey("dust_motes")) p.dustMotesIntensity = std::clamp(l.get("dust_motes").asFloat(0.35f), 0.0f, 1.0f);
                else p.dustMotesIntensity = 0.0f;
                if (l.hasKey("rain_intensity")) p.rainIntensity = std::clamp(l.get("rain_intensity").asFloat(0.0f), 0.0f, 1.0f);
                else if (l.hasKey("rain")) p.rainIntensity = std::clamp(l.get("rain").asFloat(0.0f), 0.0f, 1.0f);
                else if (!p.rainIntensity) p.rainIntensity = 0.0f;
                if (l.hasKey("snow_intensity")) p.snowIntensity = std::clamp(l.get("snow_intensity").asFloat(0.0f), 0.0f, 1.0f);
                else if (l.hasKey("snow")) p.snowIntensity = std::clamp(l.get("snow").asFloat(0.0f), 0.0f, 1.0f);
                else if (!p.snowIntensity) p.snowIntensity = 0.0f;
                if (l.hasKey("scene_darkness")) p.sceneDarkness = std::clamp(l.get("scene_darkness").asFloat(0.22f), 0.0f, 0.85f);
                if (l.hasKey("light_strength")) p.lightStrength = std::clamp(l.get("light_strength").asFloat(1.20f), 0.0f, 2.0f);
            }

            SettingsManager::instance().registerPreset(sp);
            outResult.presetIds.push_back(sp.id);
            return Value(true);
        });

    // 9. sol.define_music({...}) — register inline base64, local file, or remote URL tracker module
    ev.registerMemberFunction("sol", "define_music",
        [&outResult](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
            if (args.empty() || !args[0].isDict()) return Value(false);
            const auto& d = args[0];
            MusicTrackDef mt{};
            mt.id = toLowerAscii(d.get("id").asString());
            mt.name = d.get("name").asString();
            if (mt.id.empty() || mt.id == "off") return Value(false);
            if (mt.name.empty()) mt.name = mt.id;

            std::string b64;
            if (d.hasKey("data_base64")) b64 = d.get("data_base64").asString();
            else if (d.hasKey("base64")) b64 = d.get("base64").asString();
            else if (d.hasKey("data")) b64 = d.get("data").asString();

            if (!b64.empty()) {
                // Safety cap: ~6 MB base64 -> ~4.5 MB decoded tracker module
                if (b64.size() > 6 * 1024 * 1024) return Value(false);
                auto parsed = eatsbits::ui::parseDataUri(b64);
                if (!parsed || parsed->data.empty() || parsed->data.size() > 4 * 1024 * 1024) {
                    return Value(false);
                }
                mt.embeddedData = std::move(parsed->data);
                mt.sourceLabel = d.hasKey("source") ? d.get("source").asString() : "Embedded";
            } else {
                if (d.hasKey("file")) mt.filePath = d.get("file").asString();
                else if (d.hasKey("path")) mt.filePath = d.get("path").asString();
                if (d.hasKey("url")) mt.remoteUrl = d.get("url").asString();
                if (mt.filePath.empty() && mt.remoteUrl.empty()) return Value(false);
                mt.sourceLabel = d.hasKey("source") ? d.get("source").asString() : (mt.remoteUrl.empty() ? "Local" : "Web");
            }

            AudioFoleyEngine::registerMusicTrack(mt);
            outResult.musicTrackIds.push_back(mt.id);
            return Value(true);
        });

    // 10. sol.define_playlist({...}) — define a named tracker music playlist
    ev.registerMemberFunction("sol", "define_playlist",
        [&virtualPath, &outResult](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
            if (args.empty() || !args[0].isDict()) return Value(false);
            const auto& d = args[0];
            MusicPlaylistDef pl{};
            pl.id = toLowerAscii(d.get("id").asString());
            pl.name = d.get("name").asString();
            if (pl.id.empty()) return Value(false);
            if (pl.name.empty()) pl.name = pl.id;
            pl.description = d.get("description").asString();
            pl.filePath = virtualPath;

            const std::string modeStr = toLowerAscii(d.get("mode").asString());
            if (modeStr == "shuffle" || modeStr == "random") {
                pl.defaultMode = MusicPlayMode::ShufflePlaylist;
            } else if (modeStr == "repeat_one" || modeStr == "repeat" || modeStr == "single" || modeStr == "one") {
                pl.defaultMode = MusicPlayMode::RepeatOne;
            } else {
                pl.defaultMode = MusicPlayMode::LoopPlaylist;
            }

            if (d.hasKey("tracks")) {
                const Value tv = d.get("tracks");
                if (tv.isList()) {
                    for (const auto& item : tv.asList()) {
                        if (item.isString()) {
                            std::string tid = toLowerAscii(item.asString());
                            if (!tid.empty() && tid != "off") {
                                pl.tracks.push_back(std::move(tid));
                            }
                        }
                    }
                }
            }
            if (pl.tracks.empty()) return Value(false);

            AudioFoleyEngine::registerMusicPlaylist(pl);
            outResult.musicPlaylistIds.push_back(pl.id);
            return Value(true);
        });

    // 11. Unified Settings API: sol.get_setting(key), sol.set_setting(key, value), sol.list_settings()
    static constexpr eatsbits::eatscript::NativeMethodEntry kSettingMethods[] = {
        {"get_setting", +[](void*, const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
            if (args.empty() || !args[0].isString()) return Value();
            auto val = SettingRegistry::instance().get(args[0].asString());
            if (!val) return Value();
            if (val->isBool()) return Value(val->asBool());
            if (val->isInt()) return Value(static_cast<double>(val->asInt()));
            if (val->isDouble()) return Value(val->asDouble());
            return Value(val->asString());
        }},
        {"set_setting", +[](void*, const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
            if (args.size() < 2 || !args[0].isString()) return Value(false);
            const std::string key = args[0].asString();
            const Value& v = args[1];
            if (v.isBoolean()) return Value(SettingRegistry::instance().applySetting(key, SettingValue(v.asBoolean()), true));
            if (v.isNumber()) return Value(SettingRegistry::instance().applySetting(key, SettingValue(v.asNumber()), true));
            if (v.isString()) return Value(SettingRegistry::instance().applySettingFromString(key, v.asString(), true));
            return Value(false);
        }},
        {"list_settings", +[](void*, const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
            std::vector<Value> list;
            const auto descs = SettingRegistry::instance().descriptors();
            list.reserve(descs.size());
            for (const auto& d : descs) list.emplace_back(d.key);
            return Value(std::move(list));
        }}
    };
    ev.registerNativeMemberTable("sol", kSettingMethods, sizeof(kSettingMethods) / sizeof(kSettingMethods[0]), nullptr);
}

} // namespace

void registerRenderEatsAssetHooks() {
    EatsPackageLoader::setAssetHookRegistrar(attachRenderEatsAssetHooks);
}

} // namespace solengine
