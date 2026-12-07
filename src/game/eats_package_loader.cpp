#include "solengine/eats_package_loader.hpp"
#include "solengine/game_definition.hpp"
#if !defined(SOLENGINE_HEADLESS_CLI)
#include "solengine/audio_foley.hpp"
#include "solengine/card_texture_cache.hpp"
#include "solengine/postfx_system.hpp"
#include "solengine/procedural_background.hpp"
#include "solengine/settings_manager.hpp"
#include "eatsbits/eatscript/wgsl_transpiler.hpp"
#include "eatsbits/ui/base64.hpp"
#endif
#include "eatsbits/eatscript/evaluator.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace solengine {

using eatsbits::eatscript::Value;

namespace {

std::string toLowerAscii(std::string s) {
    for (char& c : s) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

std::string stemFromPath(const std::string& path) {
    size_t slash = path.find_last_of("/\\");
    std::string base = (slash == std::string::npos) ? path : path.substr(slash + 1);
    size_t dot = base.rfind('.');
    if (dot != std::string::npos) base = base.substr(0, dot);
    return base;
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

} // namespace

std::string EatsPackageLoader::resolveAssetDirectory(const std::string& dirName) {
    if (dirName.empty()) return {};
    namespace fs = std::filesystem;
    std::error_code ec;

    const std::vector<std::string> candidates = {
        dirName,
        "/" + dirName,
        "./" + dirName,
        "../" + dirName,
        "../../" + dirName,
        "../../../" + dirName,
        "web/" + dirName,
        "../web/" + dirName,
        "../../web/" + dirName,
        "assets/" + dirName,
        "../assets/" + dirName
    };

    for (const auto& candidate : candidates) {
        if (fs::exists(candidate, ec) && fs::is_directory(candidate, ec)) {
            return candidate;
        }
    }
    return {};
}

std::vector<std::string> EatsPackageLoader::listEatsFiles(const std::string& dirName) {
    std::vector<std::string> files;
    const std::string resolved = resolveAssetDirectory(dirName);
    if (resolved.empty()) return files;

    namespace fs = std::filesystem;
    std::error_code ec;
    for (const auto& entry : fs::directory_iterator(resolved, ec)) {
        if (!entry.is_regular_file(ec)) continue;
        if (toLowerAscii(entry.path().extension().string()) == ".eats") {
            files.push_back(entry.path().string());
        }
    }
    std::sort(files.begin(), files.end());
    return files;
}

bool EatsPackageLoader::loadFile(const std::string& filePath,
                                 EatsLoadResult& outResult,
                                 AudioFoleyEngine* foley) {
    std::ifstream ifs(filePath);
    if (!ifs.is_open()) {
        outResult.ok = false;
        outResult.error = "Failed to open .eats file: " + filePath;
        return false;
    }
    std::ostringstream ss;
    ss << ifs.rdbuf();
    return loadSource(ss.str(), filePath, outResult, foley);
}

bool EatsPackageLoader::loadSource(const std::string& source,
                                   const std::string& virtualPath,
                                   EatsLoadResult& outResult,
                                   AudioFoleyEngine* foley) {
    outResult = EatsLoadResult{};
    if (source.empty()) {
        outResult.error = "Empty .eats source";
        return false;
    }

    eatsbits::eatscript::Evaluator ev;
    ev.setVariable("sol", Value(std::map<std::string, Value>{}));
    ev.setVariable("ambience", Value(std::map<std::string, Value>{}));
    ev.setVariable("audio", Value(std::map<std::string, Value>{}));

    auto noop = [](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        return Value(true);
    };

    // 1. sol.define_game({...})
    ev.registerMemberFunction("sol", "define_game",
        [&](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
            if (args.empty() || !args[0].isDict()) return Value(false);
            const auto& d = args[0];
            SolitaireGameDef def{};
            def.id = toLowerAscii(d.get("id").asString());
            def.name = d.get("name").asString();
            if (def.id.empty() && !def.name.empty()) {
                def.id = toLowerAscii(def.name);
                for (char& c : def.id) {
                    if (!std::isalnum(static_cast<unsigned char>(c))) c = '_';
                }
            }
            if (def.id.empty()) def.id = toLowerAscii(stemFromPath(virtualPath));
            if (def.name.empty()) def.name = def.id;

            def.family = d.get("family").asString();
            def.category = d.get("category").asString();
            if (def.category.empty()) def.category = "CUSTOM";
            def.mechanic = toLowerAscii(d.get("mechanic").asString());
            def.visibility = toLowerAscii(d.get("visibility").asString());
            if (d.hasKey("tags")) {
                const Value tv = d.get("tags");
                if (tv.isList()) {
                    for (const auto& t : tv.asList()) {
                        std::string ts = toLowerAscii(t.asString());
                        if (!ts.empty()) def.tags.push_back(std::move(ts));
                    }
                }
            }
            def.layout = d.get("layout", Value("columns")).asString();
            def.wrapRanks = d.get("wrap_ranks", Value(false)).asBoolean(false);
            def.kingDeadEnd = d.get("king_dead_end", Value(false)).asBoolean(false);
            def.tableauBuild = toLowerAscii(d.get("tableau_build").asString());
            def.emptyTableau = toLowerAscii(d.get("empty_tableau").asString());
            def.moveGroup = toLowerAscii(d.get("move_group").asString());
            def.foundationMode = toLowerAscii(d.get("foundation_mode").asString());
            def.autoRefillTableau = toLowerAscii(d.get("auto_refill_tableau").asString());
            def.ribbonRule = toLowerAscii(d.get("ribbon_rule").asString());
            def.description = d.get("description").asString();
            def.decks = static_cast<uint8_t>(std::clamp(d.get("decks", Value(1)).asInt(1), 1, 8));
            def.deckCards = static_cast<uint16_t>(std::max(0, d.get("deck_cards", Value(0)).asInt(0)));
            def.excludeRedRoyals = d.get("exclude_red_royals", Value(false)).asBoolean(false);
            def.suitCount = static_cast<uint8_t>(std::clamp(d.get("suit_count", Value(4)).asInt(4), 1, 4));
            def.jokers = static_cast<uint8_t>(std::clamp(d.get("jokers", Value(0)).asInt(0), 0, 2));
            def.gridCols = static_cast<uint8_t>(std::clamp(d.get("grid_cols", Value(0)).asInt(0), 0, 20));
            def.supportsSolver = d.get("supports_solver", Value(true)).asBoolean(true);
            def.preferCuratedSolvable = d.get("prefer_curated_solvable", Value(false)).asBoolean(false);
            def.dynamicLayout = d.get("dynamic_layout", Value(false)).asBoolean(false);
            def.allowUndo = d.get("allow_undo", Value(true)).asBoolean(true);
            if (d.hasKey("exclude_ranks")) {
                const Value erv = d.get("exclude_ranks");
                if (erv.isList()) {
                    for (const auto& v : erv.asList()) {
                        int r = v.asInt(0);
                        if (r >= 1 && r <= 13) def.excludeRanks.push_back(static_cast<uint8_t>(r));
                    }
                }
            }
            def.tableaus = static_cast<uint8_t>(std::clamp(d.get("tableaus", Value(7)).asInt(7), 0, 104));
            def.foundations = static_cast<uint8_t>(std::clamp(d.get("foundations", Value(4)).asInt(4), 0, 16));
            def.freecells = static_cast<uint8_t>(std::clamp(d.get("freecells", Value(0)).asInt(0), 0, 16));

            if (d.hasKey("tableau_deal_counts")) {
                const Value tdc = d.get("tableau_deal_counts");
                if (tdc.isList()) {
                    for (const auto& v : tdc.asList()) {
                        def.tableauDealCounts.push_back(static_cast<uint8_t>(std::max(0, v.asInt(0))));
                    }
                }
            }
            def.tableauAllFaceUp = d.get("tableau_all_face_up", Value(false)).asBoolean(false);
            def.foundationStarterCard = d.get("foundation_starter_card", Value(false)).asBoolean(false);
            def.stockDealMode = d.get("stock_deal_mode", Value("waste_draw_1")).asString();
            def.stockDealCount = d.get("stock_deal_count", Value(1)).asInt(1);
            def.maxRedeals = d.get("max_redeals", Value(0)).asInt(0);
            def.demoSeed = static_cast<uint32_t>(std::max(1, d.get("demo_seed", Value(2026)).asInt(2026)));
            if (d.hasKey("demo_seeds")) {
                const Value dsv = d.get("demo_seeds");
                if (dsv.isList()) {
                    for (const auto& v : dsv.asList()) {
                        int s = v.asInt(0);
                        if (s > 0) def.demoSeeds.push_back(static_cast<uint32_t>(s));
                    }
                }
            }
            def.defaultDeckSlug = d.get("deck").asString();
            if (def.defaultDeckSlug.empty()) def.defaultDeckSlug = d.get("default_deck").asString();
            def.defaultTableThemeSlug = d.get("theme").asString();
            def.defaultPostFxId = d.get("postfx").asString();
            def.defaultAmbienceId = d.get("ambience").asString();
            def.defaultSoundPackId = d.get("sound_pack").asString();
            def.defaultPresetId = d.get("preset").asString();
            def.seriesId = toLowerAscii(d.get("series_id").asString());
            def.seriesName = d.get("series_name").asString();
            def.seriesOrder = d.get("series_order", Value(0)).asInt(0);

            def.filePath = virtualPath;
            def.scriptSource = source;
            def.isScripted = true;

            const std::string idLow = def.id;
            const std::string nameLow = toLowerAscii(def.name);
            const std::string famLow = toLowerAscii(def.family);
            if (idLow == "spiderette" || nameLow == "spiderette") {
                def.nativeVariant = GameVariant::Spider1Suit;
            } else if (idLow == "golf" || nameLow == "golf") {
                def.nativeVariant = GameVariant::Golf;
            } else if (nameLow.find("spider") != std::string::npos || famLow == "spider") {
                if (nameLow.find("1") != std::string::npos || idLow.find("_1") != std::string::npos) {
                    def.nativeVariant = GameVariant::Spider1Suit;
                } else if (nameLow.find("2") != std::string::npos || idLow.find("_2") != std::string::npos) {
                    def.nativeVariant = GameVariant::Spider2Suits;
                } else if (nameLow.find("3") != std::string::npos || idLow.find("_3") != std::string::npos) {
                    def.nativeVariant = GameVariant::Spider3Suits;
                } else {
                    def.nativeVariant = GameVariant::Spider4Suits;
                }
            } else if (nameLow.find("freecell") != std::string::npos || idLow == "freecell") {
                def.nativeVariant = GameVariant::FreeCell;
            } else if (nameLow.find("draw 3") != std::string::npos || idLow.find("draw_3") != std::string::npos) {
                def.nativeVariant = GameVariant::KlondikeDraw3;
            } else if (nameLow.find("draw 1") != std::string::npos || idLow.find("draw_1") != std::string::npos) {
                def.nativeVariant = GameVariant::KlondikeDraw1;
            } else {
                def.nativeVariant = GameVariant::CustomScript;
            }

            GameRegistry::instance().registerGame(def);
            outResult.gameIds.push_back(def.id);
            return Value(true);
        });

    // 2. sol.define_series({...})
    ev.registerMemberFunction("sol", "define_series",
        [&](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
            if (args.empty() || !args[0].isDict()) return Value(false);
            const auto& d = args[0];
            GameSeriesDef series{};
            series.id = toLowerAscii(d.get("id").asString());
            series.name = d.get("name").asString();
            if (series.id.empty()) return Value(false);
            if (series.name.empty()) series.name = series.id;
            series.author = d.get("author").asString();
            series.description = d.get("description").asString();
            series.presetId = toLowerAscii(d.get("preset").asString());
            series.filePath = virtualPath;
            if (d.hasKey("games")) {
                const Value gv = d.get("games");
                if (gv.isList()) {
                    for (const auto& g : gv.asList()) {
                        if (g.isString() && !g.asString().empty()) {
                            series.gameIds.push_back(toLowerAscii(g.asString()));
                        }
                    }
                }
            }
            GameRegistry::instance().registerSeries(series);
            outResult.seriesIds.push_back(series.id);
            return Value(true);
        });

#if !defined(SOLENGINE_HEADLESS_CLI)
    // 3. sol.define_theme / sol.set_theme
    auto defineThemeFn = [&](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.empty() || !args[0].isDict()) return Value(false);
        const auto& d = args[0];
        TableThemeDef def{};
        def.id = toLowerAscii(d.get("id").asString());
        def.name = d.get("name").asString();
        if (def.id.empty()) return Value(false);
        if (def.name.empty()) def.name = def.id;
        def.filePath = virtualPath;
        def.isProcedural = d.get("procedural", Value(true)).asBoolean(true);
        def.lacquer = d.get("lacquer", Value(0.0)).asFloat(0.0f);
        def.reliefBump = d.get("relief_bump", Value(2.4)).asFloat(2.4f);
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
        ProceduralBackgroundSystem::instance().registerTheme(def, source);
        outResult.themeIds.push_back(def.id);
        return Value(true);
    };
    ev.registerMemberFunction("sol", "define_theme", defineThemeFn);
    ev.registerMemberFunction("sol", "set_theme", defineThemeFn);
    ev.registerMemberFunction("sol", "create_theme", defineThemeFn);

    // 4. sol.define_deck({...})
    ev.registerMemberFunction("sol", "define_deck",
        [&](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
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
            CardTextureCache::instance().registerDeck(def);
            outResult.deckIds.push_back(def.id);
            return Value(true);
        });
    ev.registerMemberFunction("sol", "set_deck", noop);
    ev.registerMemberFunction("sol", "set_background", noop);
    ev.registerMemberFunction("sol", "set_corner_radius", noop);

    // 5. sol.define_ambience / ambience.define_environment
    auto defineAmbienceFn = [&](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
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
        [&](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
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
                          "define_sound", "define_sequence", "apply_preset", "embed_sound",
                          "embed_sample", "clear_embeds", "clear_embedded"}) {
        ev.registerMemberFunction("audio", m, noop);
    }

    // 7. sol.define_postfx / sol.set_postfx
    auto definePostFxFn = [&](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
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
        [&](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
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
            if (d.hasKey("low_poly_seed")) p.lowPolySeed = static_cast<uint32_t>(std::max(1, d.get("low_poly_seed").asInt(42)));
            if (d.hasKey("card_back")) p.cardBackId = d.get("card_back").asString();
            if (d.hasKey("card_wear")) p.cardWear = static_cast<CardWearLevel>(d.get("card_wear").asInt(1));
            if (d.hasKey("card_stock")) p.cardStock = static_cast<CardStock>(d.get("card_stock").asInt(1));
            if (d.hasKey("card_color_mode")) p.cardColorMode = static_cast<CardColorMode>(d.get("card_color_mode").asInt(0));
            if (d.hasKey("card_corners")) p.cardCorners = static_cast<CardCornerStyle>(d.get("card_corners").asInt(0));
            if (d.hasKey("card_deviation")) p.cardDeviation = d.get("card_deviation").asFloat(0.35f);
            if (d.hasKey("theme")) p.tableThemeSlug = d.get("theme").asString();
            if (d.hasKey("theme_option")) p.tableThemeOption = d.get("theme_option").asString();
            if (d.hasKey("postfx")) p.postFxId = d.get("postfx").asString();
            if (d.hasKey("postfx_intensity")) p.postFxIntensity = d.get("postfx_intensity").asFloat(1.0f);
            if (d.hasKey("show_table_markings")) p.showTableMarkings = d.get("show_table_markings").asBoolean(true);
            if (d.hasKey("sound_pack")) p.soundPackId = d.get("sound_pack").asString();
            if (d.hasKey("ambience")) p.ambienceId = d.get("ambience").asString();
            if (d.hasKey("ambience_volume")) p.ambienceVolume = d.get("ambience_volume").asFloat(0.55f);
            if (d.hasKey("music")) p.musicId = d.get("music").asString();
            if (d.hasKey("music_volume")) p.musicVolume = d.get("music_volume").asFloat(0.45f);

            if (d.hasKey("lighting") && d.get("lighting").isDict()) {
                const auto& l = d.get("lighting");
                if (l.hasKey("preset")) p.lightingPreset = static_cast<LightingPreset>(l.get("preset").asInt(6));
                if (l.hasKey("angle")) p.lightAngle = static_cast<LightAngle>(l.get("angle").asInt(0));
                if (l.hasKey("shadow_gobo")) p.shadowGobo = static_cast<ShadowGobo>(std::clamp(l.get("shadow_gobo").asInt(1), 0, static_cast<int>(ShadowGobo::Count) - 1));
                if (l.hasKey("waver")) p.lightWaver = l.get("waver").asFloat(0.45f);
                if (l.hasKey("waver_speed")) p.lightWaverSpeed = l.get("waver_speed").asFloat(0.30f);
                if (l.hasKey("flicker")) p.lightFlicker = l.get("flicker").asFloat(0.0f);
                if (l.hasKey("gobo_softness")) p.goboSoftness = l.get("gobo_softness").asFloat(0.50f);
                if (l.hasKey("cloud_opacity")) p.cloudOpacity = l.get("cloud_opacity").asFloat(0.15f);
                if (l.hasKey("dust_motes")) p.dustMotesIntensity = l.get("dust_motes").asFloat(0.35f);
                if (l.hasKey("scene_darkness")) p.sceneDarkness = l.get("scene_darkness").asFloat(0.22f);
                if (l.hasKey("light_strength")) p.lightStrength = l.get("light_strength").asFloat(1.20f);
            }

            SettingsManager::instance().registerPreset(sp);
            outResult.presetIds.push_back(sp.id);
            return Value(true);
        });

    // 9. sol.define_music({...}) — register inline base64, local file, or remote URL tracker module
    ev.registerMemberFunction("sol", "define_music",
        [&](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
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
        [&](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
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
#else
    (void)foley;
    for (const char* m : {"define_theme", "set_theme", "create_theme", "define_deck",
                          "set_deck", "set_background", "set_corner_radius",
                          "define_ambience", "define_sound_pack", "define_postfx",
                          "set_postfx", "define_preset", "define_music", "define_playlist"}) {
        ev.registerMemberFunction("sol", m, noop);
    }
    ev.registerMemberFunction("ambience", "define_environment", noop);
    for (const char* m : {"set_master_volume", "set_master_variance", "set_physical_params",
                          "define_sound", "define_sequence", "apply_preset", "embed_sound",
                          "embed_sample", "clear_embeds", "clear_embedded"}) {
        ev.registerMemberFunction("audio", m, noop);
    }
#endif

    ev.evaluateSource(source);
    if (!ev.getLastError().empty()) {
        outResult.ok = false;
        outResult.error = ev.getLastError();
        return false;
    }

    outResult.ok = outResult.hasAnyAsset();
    return outResult.ok;
}

} // namespace solengine
