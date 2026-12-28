#include "solengine/eats_package_loader.hpp"
#include "solengine/game_definition.hpp"
#include "solengine/victory_anim_registry.hpp"
#include "eatsbits/eatscript/evaluator.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <mutex>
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

std::mutex& assetHookMutex() {
    static std::mutex m;
    return m;
}

EatsPackageLoader::AssetHookRegistrar& assetHookRegistrarStorage() {
    static EatsPackageLoader::AssetHookRegistrar reg;
    return reg;
}

} // namespace

void EatsPackageLoader::setAssetHookRegistrar(AssetHookRegistrar registrar) {
    std::lock_guard<std::mutex> lk(assetHookMutex());
    assetHookRegistrarStorage() = std::move(registrar);
}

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
            def.freecells = static_cast<uint8_t>(std::clamp(d.get("freecells", Value(0)).asInt(0), 0, 24));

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
            if (idLow == "spiderette_one_suit") {
                def.nativeVariant = GameVariant::Spider1Suit;
            } else if (idLow == "spiderette_two_suits") {
                def.nativeVariant = GameVariant::Spider2Suits;
            } else if (idLow == "spiderette" || nameLow == "spiderette") {
                def.nativeVariant = GameVariant::Spider4Suits;
            } else if (idLow == "golf" || nameLow == "golf") {
                def.nativeVariant = GameVariant::Golf;
            } else if (idLow == "spider_1_suit" || idLow == "spider_2_suits" || idLow == "spider_3_suits" || idLow == "spider_4_suits") {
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

    // 2b. sol.define_victory_anim({...})
    ev.registerMemberFunction("sol", "define_victory_anim",
        [&](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
            if (args.empty() || !args[0].isDict()) return Value(false);
            const auto& d = args[0];
            VictoryAnimDef def{};
            def.id = toLowerAscii(d.get("id").asString());
            def.name = d.get("name").asString();
            if (def.id.empty()) return Value(false);
            if (def.name.empty()) def.name = def.id;
            def.description = d.get("description").asString();
            def.author = d.get("author").asString();
            def.filePath = virtualPath;
            def.isBuiltin = false;

            auto appendStageEntry = [&](const Value& entry) {
                if (entry.isString()) {
                    const std::string refId = entry.asString();
                    if (const auto* ref = VictoryAnimRegistry::instance().find(refId)) {
                        for (const auto& s : ref->choreography.stages) {
                            def.choreography.stages.push_back(s);
                        }
                    } else {
                        VictoryStageSpec spec{};
                        spec.type = parseVictoryAnimType(refId);
                        def.choreography.stages.push_back(spec);
                    }
                    return;
                }
                if (!entry.isDict()) return;
                // Optional composition: { anim: "other_id", delay: 2.0, duration: ... }
                const std::string refKey = entry.hasKey("anim")
                    ? entry.get("anim").asString()
                    : (entry.hasKey("preset") ? entry.get("preset").asString() : std::string{});
                if (!refKey.empty()) {
                    if (const auto* ref = VictoryAnimRegistry::instance().find(refKey)) {
                        const float delayOffset = std::max(0.0f, entry.get("delay", Value(0.0)).asFloat(0.0f));
                        const bool hasDur = entry.hasKey("duration");
                        const float durOverride = std::max(0.0f, entry.get("duration", Value(0.0)).asFloat(0.0f));
                        for (auto s : ref->choreography.stages) {
                            s.delay += delayOffset;
                            if (hasDur) s.duration = durOverride;
                            def.choreography.stages.push_back(s);
                        }
                        return;
                    }
                }
                VictoryStageSpec spec{};
                if (parseVictoryStageFromDict(entry, spec)) {
                    def.choreography.stages.push_back(spec);
                }
            };

            auto extractFnName = [](const Value& v) -> std::string {
                if (v.isString()) return v.asString();
                if (v.isFunction()) {
                    if (const auto& fd = v.asFuncDef()) return fd->name;
                }
                return {};
            };
            if (d.hasKey("on_frame")) {
                def.onFrameFn = extractFnName(d.get("on_frame"));
            }
            if (d.hasKey("on_init")) {
                def.onInitFn = extractFnName(d.get("on_init"));
            }
            if (!def.onFrameFn.empty()) {
                def.scriptSource = source;
                if (d.hasKey("source")) {
                    def.scriptSourceMode = parseVictoryCardSource(d.get("source").asString());
                } else {
                    def.scriptSourceMode = VictoryCardSource::AllPiles;
                }
                def.scriptCount = std::max(0, d.get("count", Value(0)).asInt(0));
            }

            if (d.hasKey("stages") && d.get("stages").isList()) {
                for (const auto& item : d.get("stages").asList()) {
                    appendStageEntry(item);
                }
            } else if (d.hasKey("type") || d.hasKey("anim") || d.hasKey("preset")) {
                appendStageEntry(d);
            }

            if (!VictoryAnimRegistry::instance().registerAnim(std::move(def))) {
                return Value(false);
            }
            outResult.victoryAnimIds.push_back(VictoryAnimRegistry::instance().canonicalId(d.get("id").asString()));
            return Value(true);
        });

    // 3..10. Optional visual/audio/preset asset hooks (registered by solengine_render)
    AssetHookRegistrar registrar;
    {
        std::lock_guard<std::mutex> lk(assetHookMutex());
        registrar = assetHookRegistrarStorage();
    }
    if (registrar) {
        registrar(ev, source, virtualPath, outResult, foley);
    } else {
        (void)foley;
        for (const char* m : {"define_theme", "set_theme", "create_theme", "define_deck",
                              "set_deck", "set_emsh_deck", "set_background", "set_corner_radius",
                              "define_ambience", "define_sound_pack", "define_postfx",
                              "set_postfx", "define_preset", "define_music", "define_playlist",
                              "get_setting", "set_setting", "list_settings"}) {
            ev.registerMemberFunction("sol", m, noop);
        }
        ev.registerMemberFunction("ambience", "define_environment", noop);
        for (const char* m : {"set_master_volume", "set_master_variance", "set_physical_params",
                              "define_sound", "map_sound", "register_sound", "list_sounds", "play",
                              "define_sequence", "apply_preset", "embed_sound",
                              "embed_sample", "clear_embeds", "clear_embedded"}) {
            ev.registerMemberFunction("audio", m, noop);
        }
    }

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
