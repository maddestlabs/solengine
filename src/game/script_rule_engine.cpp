#include "solengine/script_rule_engine.hpp"
#include "solengine/victory_anim_registry.hpp"
#include "solengine/campaign_store.hpp"
#include "solengine/card_layout_codec.hpp"
#include "solengine/game_definition.hpp"
#include "solengine/deterministic_rng.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <unordered_set>

namespace solengine {

using eatsbits::eatscript::Value;

namespace {

bool validZone(const ScriptBoardContext* ctx, int zoneIdx) noexcept {
    return ctx && ctx->piles && zoneIdx >= 0 && static_cast<size_t>(zoneIdx) < ctx->piles->size();
}

bool validCard(const ScriptBoardContext* ctx, int zoneIdx, int cardIdx) noexcept {
    if (!validZone(ctx, zoneIdx)) return false;
    const auto& cards = (*ctx->piles)[static_cast<size_t>(zoneIdx)].cards;
    return cardIdx >= 0 && static_cast<size_t>(cardIdx) < cards.size();
}

// 2D Oriented Bounding Box (SAT) overlap test for arbitrary-pose card occlusion.
// Uses a small inset so edge-adjacent cards do not falsely block one another.
bool cardsOverlapOBB(float ax, float ay, float aAngle,
                     float bx, float by, float bAngle,
                     float w, float h, float inset) noexcept {
    const float hw = std::max(0.01f, w * 0.5f - inset);
    const float hh = std::max(0.01f, h * 0.5f - inset);

    const float acx = ax + w * 0.5f;
    const float acy = ay + h * 0.5f;
    const float bcx = bx + w * 0.5f;
    const float bcy = by + h * 0.5f;

    const float dx = bcx - acx;
    const float dy = bcy - acy;

    // Fast-path AABB overlap when both cards are axis-aligned (avoids hypot + 4 trig calls)
    if (std::abs(aAngle) < 1e-4f && std::abs(bAngle) < 1e-4f) {
        return std::abs(dx) < (hw * 2.0f) && std::abs(dy) < (hh * 2.0f);
    }

    // Fast squared radial reject before SAT projections (avoids std::hypot)
    const float maxRSq = 4.0f * (hw * hw + hh * hh);
    if (dx * dx + dy * dy >= maxRSq) {
        return false;
    }

    const float ca = std::cos(aAngle);
    const float sa = std::sin(aAngle);
    const float cb = std::cos(bAngle);
    const float sb = std::sin(bAngle);

    // Local axes of A: uA = (ca, sa), vA = (-sa, ca)
    // Local axes of B: uB = (cb, sb), vB = (-sb, cb)
    const float axes[4][2] = {
        { ca,  sa},
        {-sa,  ca},
        { cb,  sb},
        {-sb,  cb}
    };

    for (const auto& axis : axes) {
        const float lx = axis[0];
        const float ly = axis[1];
        const float dist = std::abs(dx * lx + dy * ly);
        const float rA = hw * std::abs(ca * lx + sa * ly) + hh * std::abs(-sa * lx + ca * ly);
        const float rB = hw * std::abs(cb * lx + sb * ly) + hh * std::abs(-sb * lx + cb * ly);
        if (dist >= rA + rB) {
            return false;
        }
    }
    return true;
}

void recordAndApply(ScriptBoardContext* ctx, BoardOp op) {
    if (!ctx) return;
    if (ScriptRuleEngine::applyOp(*ctx, op) && ctx->activeTx) {
        ctx->activeTx->ops.push_back(std::move(op));
    }
}

} // namespace

ScriptRuleEngine::ScriptRuleEngine(const ScriptRuleEngine& other)
    : evaluator_(other.evaluator_)
    , boundCtx_(nullptr)
    , lastError_(other.lastError_)
    , loaded_(other.loaded_)
    , boundCallables_(other.boundCallables_)
    , hasOnConfigure_(other.hasOnConfigure_)
    , hasOnDeal_(other.hasOnDeal_)
    , hasCanPick_(other.hasCanPick_)
    , hasCanDrop_(other.hasCanDrop_)
    , hasOnDrop_(other.hasOnDrop_)
    , hasCanTarget_(other.hasCanTarget_)
    , hasOnTarget_(other.hasOnTarget_)
    , hasOnCardClick_(other.hasOnCardClick_)
    , hasOnStockClick_(other.hasOnStockClick_)
    , hasOnTurnEnd_(other.hasOnTurnEnd_)
    , hasOnVictory_(other.hasOnVictory_)
    , hasOnDemoStep_(other.hasOnDemoStep_)
    , hasOnLayout_(other.hasOnLayout_)
    , hasOnCardAction_(other.hasOnCardAction_)
    , hasGetLayoutFamily_(other.hasGetLayoutFamily_)
    , hasGetStatus_(other.hasGetStatus_)
    , hasEvalHeuristic_(other.hasEvalHeuristic_)
    , hasSolverActions_(other.hasSolverActions_)
    , hasDescribeMove_(other.hasDescribeMove_)
    , layoutFamilies_(other.layoutFamilies_)
    , docManifest_(other.docManifest_)
    , victoryChoreography_(other.victoryChoreography_) {
    if (loaded_) {
        registerHostApi();
    }
}

ScriptRuleEngine& ScriptRuleEngine::operator=(const ScriptRuleEngine& other) {
    if (this == &other) return *this;
    evaluator_ = other.evaluator_;
    boundCtx_ = nullptr;
    lastError_ = other.lastError_;
    loaded_ = other.loaded_;
    boundCallables_ = other.boundCallables_;
    hasOnConfigure_ = other.hasOnConfigure_;
    hasOnDeal_ = other.hasOnDeal_;
    hasCanPick_ = other.hasCanPick_;
    hasCanDrop_ = other.hasCanDrop_;
    hasOnDrop_ = other.hasOnDrop_;
    hasCanTarget_ = other.hasCanTarget_;
    hasOnTarget_ = other.hasOnTarget_;
    hasOnCardClick_ = other.hasOnCardClick_;
    hasOnStockClick_ = other.hasOnStockClick_;
    hasOnTurnEnd_ = other.hasOnTurnEnd_;
    hasOnVictory_ = other.hasOnVictory_;
    hasOnDemoStep_ = other.hasOnDemoStep_;
    hasOnLayout_ = other.hasOnLayout_;
    hasOnCardAction_ = other.hasOnCardAction_;
    hasGetLayoutFamily_ = other.hasGetLayoutFamily_;
    hasGetStatus_ = other.hasGetStatus_;
    hasEvalHeuristic_ = other.hasEvalHeuristic_;
    hasSolverActions_ = other.hasSolverActions_;
    hasDescribeMove_ = other.hasDescribeMove_;
    layoutFamilies_ = other.layoutFamilies_;
    docManifest_ = other.docManifest_;
    victoryChoreography_ = other.victoryChoreography_;
    if (loaded_) {
        registerHostApi();
    }
    return *this;
}

ScriptRuleEngine::ScriptRuleEngine(ScriptRuleEngine&& other) noexcept
    : evaluator_(std::move(other.evaluator_))
    , boundCtx_(nullptr)
    , lastError_(std::move(other.lastError_))
    , loaded_(other.loaded_)
    , boundCallables_(std::move(other.boundCallables_))
    , hasOnConfigure_(other.hasOnConfigure_)
    , hasOnDeal_(other.hasOnDeal_)
    , hasCanPick_(other.hasCanPick_)
    , hasCanDrop_(other.hasCanDrop_)
    , hasOnDrop_(other.hasOnDrop_)
    , hasCanTarget_(other.hasCanTarget_)
    , hasOnTarget_(other.hasOnTarget_)
    , hasOnCardClick_(other.hasOnCardClick_)
    , hasOnStockClick_(other.hasOnStockClick_)
    , hasOnTurnEnd_(other.hasOnTurnEnd_)
    , hasOnVictory_(other.hasOnVictory_)
    , hasOnDemoStep_(other.hasOnDemoStep_)
    , hasOnLayout_(other.hasOnLayout_)
    , hasOnCardAction_(other.hasOnCardAction_)
    , hasGetLayoutFamily_(other.hasGetLayoutFamily_)
    , hasGetStatus_(other.hasGetStatus_)
    , hasEvalHeuristic_(other.hasEvalHeuristic_)
    , hasSolverActions_(other.hasSolverActions_)
    , hasDescribeMove_(other.hasDescribeMove_)
    , layoutFamilies_(std::move(other.layoutFamilies_))
    , docManifest_(std::move(other.docManifest_))
    , victoryChoreography_(std::move(other.victoryChoreography_)) {
    other.boundCtx_ = nullptr;
    if (loaded_) {
        registerHostApi();
    }
}

ScriptRuleEngine& ScriptRuleEngine::operator=(ScriptRuleEngine&& other) noexcept {
    if (this == &other) return *this;
    evaluator_ = std::move(other.evaluator_);
    boundCtx_ = nullptr;
    other.boundCtx_ = nullptr;
    lastError_ = std::move(other.lastError_);
    loaded_ = other.loaded_;
    boundCallables_ = std::move(other.boundCallables_);
    hasOnConfigure_ = other.hasOnConfigure_;
    hasOnDeal_ = other.hasOnDeal_;
    hasCanPick_ = other.hasCanPick_;
    hasCanDrop_ = other.hasCanDrop_;
    hasOnDrop_ = other.hasOnDrop_;
    hasCanTarget_ = other.hasCanTarget_;
    hasOnTarget_ = other.hasOnTarget_;
    hasOnCardClick_ = other.hasOnCardClick_;
    hasOnStockClick_ = other.hasOnStockClick_;
    hasOnTurnEnd_ = other.hasOnTurnEnd_;
    hasOnVictory_ = other.hasOnVictory_;
    hasOnDemoStep_ = other.hasOnDemoStep_;
    hasOnLayout_ = other.hasOnLayout_;
    hasOnCardAction_ = other.hasOnCardAction_;
    hasGetLayoutFamily_ = other.hasGetLayoutFamily_;
    hasGetStatus_ = other.hasGetStatus_;
    hasEvalHeuristic_ = other.hasEvalHeuristic_;
    hasSolverActions_ = other.hasSolverActions_;
    hasDescribeMove_ = other.hasDescribeMove_;
    layoutFamilies_ = std::move(other.layoutFamilies_);
    docManifest_ = std::move(other.docManifest_);
    victoryChoreography_ = std::move(other.victoryChoreography_);
    if (loaded_) {
        registerHostApi();
    }
    return *this;
}

void ScriptRuleEngine::reset() noexcept {
    evaluator_ = eatsbits::eatscript::Evaluator{};
    boundCtx_ = nullptr;
    lastError_.clear();
    loaded_ = false;
    boundCallables_.clear();
    hasOnConfigure_ = false;
    hasOnDeal_ = false;
    hasCanPick_ = false;
    hasCanDrop_ = false;
    hasOnDrop_ = false;
    hasCanTarget_ = false;
    hasOnTarget_ = false;
    hasOnCardClick_ = false;
    hasOnStockClick_ = false;
    hasOnTurnEnd_ = false;
    hasOnVictory_ = false;
    hasOnDemoStep_ = false;
    hasOnLayout_ = false;
    hasOnCardAction_ = false;
    hasGetLayoutFamily_ = false;
    hasGetStatus_ = false;
    hasEvalHeuristic_ = false;
    hasSolverActions_ = false;
    hasDescribeMove_ = false;
    layoutFamilies_.clear();
    docManifest_.clear();
    victoryChoreography_.clear();
}

bool ScriptRuleEngine::hasAnyHooks() const noexcept {
    return hasOnDeal_ || hasCanPick_ || hasCanDrop_ || hasOnDrop_ || hasCanTarget_ ||
           hasOnTarget_ || hasOnCardClick_ || hasOnStockClick_ ||
           hasOnTurnEnd_ || hasGetStatus_;
}

bool ScriptRuleEngine::loadScriptFile(const std::string& filePath) {
    return loadFileForGame(filePath, "");
}

bool ScriptRuleEngine::loadFileForGame(const std::string& filePath, const std::string& targetGameId) {
    std::ifstream ifs(filePath);
    if (!ifs.is_open()) {
        lastError_ = "Failed to open script file: " + filePath;
        return false;
    }
    std::ostringstream ss;
    ss << ifs.rdbuf();
    return loadScriptForGame(ss.str(), targetGameId);
}

bool ScriptRuleEngine::loadScript(const std::string& source) {
    return loadScriptForGame(source, "");
}

bool ScriptRuleEngine::loadScriptForGame(const std::string& source, const std::string& targetGameId) {
    reset();
    registerHostApi();

    Value matchedGameDef;
    bool foundDefinedGame = false;
    auto noopFn = [](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        return Value(true);
    };

    evaluator_.setVariable("sol", Value(std::map<std::string, Value>{}));
    evaluator_.setVariable("ambience", Value(std::map<std::string, Value>{}));
    evaluator_.setVariable("audio", Value(std::map<std::string, Value>{}));

    evaluator_.registerMemberFunction("sol", "define_game",
        [&](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
            if (args.empty() || !args[0].isDict()) return Value(false);
            const std::string id = args[0].get("id").asString();
            if (!foundDefinedGame && (targetGameId.empty() || id == targetGameId)) {
                matchedGameDef = args[0];
                foundDefinedGame = true;
            }
            return Value(true);
        });
    for (const char* m : {"define_theme", "set_theme", "create_theme", "define_deck", "set_deck",
                          "set_emsh_deck", "set_background", "set_corner_radius", "define_ambience", "define_sound_pack",
                          "define_postfx", "set_postfx", "define_preset", "define_series", "define_victory_anim",
                          "get_setting", "set_setting", "list_settings"}) {
        evaluator_.registerMemberFunction("sol", m, noopFn);
    }
    evaluator_.registerMemberFunction("ambience", "define_environment", noopFn);
    for (const char* m : {"set_master_volume", "set_master_variance", "set_physical_params",
                          "define_sound", "map_sound", "list_sounds",
                          "define_sequence", "apply_preset", "embed_sound",
                          "embed_sample", "clear_embeds", "clear_embedded"}) {
        evaluator_.registerMemberFunction("audio", m, noopFn);
    }

    evaluator_.evaluateSource(source);
    if (!evaluator_.getLastError().empty()) {
        lastError_ = evaluator_.getLastError();
        return false;
    }

    auto bindFn = [&](const char* key, bool& hasFlag) {
        if (foundDefinedGame && matchedGameDef.isDict() && matchedGameDef.hasKey(key)) {
            Value v = matchedGameDef.get(key);
            if (v.isFunction()) {
                boundCallables_[key] = std::move(v);
                hasFlag = true;
                return;
            }
        }
        hasFlag = evaluator_.hasFunction(key);
    };

    bindFn("on_configure", hasOnConfigure_);
    bindFn("on_deal", hasOnDeal_);
    bindFn("can_pick", hasCanPick_);
    bindFn("can_drop", hasCanDrop_);
    bindFn("on_drop", hasOnDrop_);
    bindFn("can_target", hasCanTarget_);
    bindFn("on_target", hasOnTarget_);
    bindFn("on_card_click", hasOnCardClick_);
    bindFn("on_stock_click", hasOnStockClick_);
    bindFn("on_turn_end", hasOnTurnEnd_);
    bindFn("on_victory", hasOnVictory_);
    bindFn("on_demo_step", hasOnDemoStep_);
    bindFn("on_layout", hasOnLayout_);
    bindFn("on_card_action", hasOnCardAction_);
    bindFn("get_layout_family", hasGetLayoutFamily_);
    bindFn("get_status", hasGetStatus_);
    bindFn("eval_heuristic", hasEvalHeuristic_);
    bindFn("solver_actions", hasSolverActions_);
    bindFn("describe_move", hasDescribeMove_);

    layoutFamilies_.clear();
    if (foundDefinedGame && matchedGameDef.isDict() && matchedGameDef.hasKey("layout_families")) {
        const Value fams = matchedGameDef.get("layout_families");
        if (fams.isList()) {
            for (const auto& f : fams.asList()) {
                if (f.isString() && !f.asString().empty()) {
                    layoutFamilies_.push_back(f.asString());
                }
            }
        }
    }

    if (foundDefinedGame && matchedGameDef.isDict() && matchedGameDef.hasKey("doc")) {
        const Value doc = matchedGameDef.get("doc");
        if (doc.isDict()) {
            if (doc.hasKey("meta")) {
                const Value mv = doc.get("meta");
                if (mv.isList()) {
                    const auto& m = mv.asList();
                    if (m.size() >= 2) {
                        docManifest_.timeRating = static_cast<uint8_t>(std::clamp(m[0].asInt(3), 1, 5));
                        docManifest_.timeLabel = m[1].asString();
                    }
                    if (m.size() >= 4) {
                        docManifest_.chanceRating = static_cast<uint8_t>(std::clamp(m[2].asInt(3), 1, 5));
                        docManifest_.chanceLabel = m[3].asString();
                    }
                    if (m.size() >= 6) {
                        docManifest_.skillRating = static_cast<uint8_t>(std::clamp(m[4].asInt(3), 1, 5));
                        docManifest_.skillLabel = m[5].asString();
                    }
                    docManifest_.hasExplicitRatings = true;
                }
            }
            if (doc.hasKey("video") && doc.get("video").isString()) {
                docManifest_.videoId = doc.get("video").asString();
            }
            if (doc.hasKey("aliases")) {
                const Value av = doc.get("aliases");
                if (av.isList()) {
                    for (const auto& a : av.asList()) {
                        if (a.isString() && !a.asString().empty()) docManifest_.alternateNames.push_back(a.asString());
                    }
                }
            }
            if (doc.hasKey("goal")) {
                const Value gv = doc.get("goal");
                if (gv.isList()) {
                    const auto& g = gv.asList();
                    if (g.size() >= 1) docManifest_.winGoal = g[0].asString();
                    if (g.size() >= 2) docManifest_.loseGoal = g[1].asString();
                }
            }
            if (doc.hasKey("victory")) {
                const Value vv = doc.get("victory");
                if (vv.isList()) {
                    const auto& v = vv.asList();
                    if (v.size() >= 1) docManifest_.victoryTitle = v[0].asString();
                    if (v.size() >= 2) docManifest_.victorySubtitle = v[1].asString();
                }
            }
            if (doc.hasKey("defeat")) {
                const Value dv = doc.get("defeat");
                if (dv.isList()) {
                    const auto& d = dv.asList();
                    if (d.size() >= 1) docManifest_.defeatTitle = d[0].asString();
                    if (d.size() >= 2) docManifest_.defeatSubtitle = d[1].asString();
                } else if (dv.isString()) {
                    docManifest_.defeatTitle = dv.asString();
                }
            }
            if (doc.hasKey("zones")) {
                const Value zv = doc.get("zones");
                if (zv.isList()) {
                    for (const auto& z : zv.asList()) {
                        if (!z.isDict()) continue;
                        ZoneDoc zd{};
                        if (z.hasKey("index")) {
                            zd.zoneIndex = static_cast<uint8_t>(std::clamp(z.get("index").asInt(0), 0, 255));
                        }
                        if (z.hasKey("range")) {
                            const Value rv = z.get("range");
                            if (rv.isList() && rv.asList().size() >= 2) {
                                int a = std::clamp(rv.asList()[0].asInt(0), 0, 255);
                                int b = std::clamp(rv.asList()[1].asInt(a), 0, 255);
                                if (a > b) std::swap(a, b);
                                for (int idx = a; idx <= b; ++idx) {
                                    zd.zoneIndices.push_back(static_cast<uint8_t>(idx));
                                }
                                if (!z.hasKey("index") && !zd.zoneIndices.empty()) {
                                    zd.zoneIndex = zd.zoneIndices.front();
                                }
                            }
                        } else if (z.hasKey("zones")) {
                            const Value zlv = z.get("zones");
                            if (zlv.isList()) {
                                for (const auto& zi : zlv.asList()) {
                                    zd.zoneIndices.push_back(static_cast<uint8_t>(std::clamp(zi.asInt(0), 0, 255)));
                                }
                                if (!z.hasKey("index") && !zd.zoneIndices.empty()) {
                                    zd.zoneIndex = zd.zoneIndices.front();
                                }
                            }
                        }
                        if (zd.zoneIndices.empty()) {
                            zd.zoneIndices.push_back(zd.zoneIndex);
                        }
                        zd.title = z.get("name").asString();
                        zd.description = z.get("desc").asString();
                        if (z.hasKey("examples")) {
                            const Value exv = z.get("examples");
                            if (exv.isList()) {
                                for (const auto& ex : exv.asList()) {
                                    if (ex.isString()) zd.previewCards.push_back(ex.asString());
                                }
                            }
                        }
                        if (z.hasKey("bullets")) {
                            const Value bv = z.get("bullets");
                            if (bv.isList()) {
                                for (const auto& b : bv.asList()) {
                                    if (b.isString() && !b.asString().empty()) zd.bullets.push_back(b.asString());
                                }
                            }
                        } else if (z.hasKey("notes")) {
                            const Value nv = z.get("notes");
                            if (nv.isList()) {
                                for (const auto& b : nv.asList()) {
                                    if (b.isString() && !b.asString().empty()) zd.bullets.push_back(b.asString());
                                }
                            }
                        }
                        docManifest_.zones.push_back(std::move(zd));
                    }
                }
            }
            if (doc.hasKey("rules")) {
                const Value rv = doc.get("rules");
                if (rv.isList()) {
                    for (const auto& r : rv.asList()) {
                        if (!r.isDict()) continue;
                        RuleDoc rd{};
                        rd.title = r.hasKey("title") ? r.get("title").asString() : r.get("name").asString();
                        if (r.hasKey("bullets")) {
                            const Value bv = r.get("bullets");
                            if (bv.isList()) {
                                for (const auto& b : bv.asList()) {
                                    if (b.isString() && !b.asString().empty()) rd.bullets.push_back(b.asString());
                                }
                            }
                        }
                        if (!rd.title.empty() && !rd.bullets.empty()) {
                            docManifest_.rules.push_back(std::move(rd));
                        }
                    }
                }
            }
            if (doc.hasKey("stats")) {
                const Value sv = doc.get("stats");
                if (sv.isList()) {
                    for (const auto& s : sv.asList()) {
                        if (!s.isDict()) continue;
                        StatDoc sd{};
                        sd.key = s.get("key").asString();
                        sd.title = s.hasKey("title") ? s.get("title").asString() : s.get("name").asString();
                        sd.description = s.hasKey("description") ? s.get("description").asString() : s.get("desc").asString();
                        if (!sd.key.empty()) {
                            docManifest_.stats.push_back(std::move(sd));
                        }
                    }
                }
            }
            if (doc.hasKey("tags")) {
                const Value tv = doc.get("tags");
                if (tv.isList()) {
                    for (const auto& t : tv.asList()) {
                        if (!t.isDict()) continue;
                        TagDoc td{};
                        td.tag = t.hasKey("tag") ? t.get("tag").asString() : t.get("key").asString();
                        td.title = t.hasKey("title") ? t.get("title").asString() : t.get("name").asString();
                        td.description = t.hasKey("description") ? t.get("description").asString() : t.get("desc").asString();
                        if (!td.tag.empty()) {
                            docManifest_.tags.push_back(std::move(td));
                        }
                    }
                }
            }
        }
    }

    if (docManifest_.victoryTitle.empty() && evaluator_.hasVariable("victory_message")) {
        docManifest_.victoryTitle = evaluator_.getVariable("victory_message").asString();
    }
    if (docManifest_.victorySubtitle.empty() && evaluator_.hasVariable("victory_subtitle")) {
        docManifest_.victorySubtitle = evaluator_.getVariable("victory_subtitle").asString();
    }
    if (docManifest_.defeatTitle.empty() && evaluator_.hasVariable("defeat_message")) {
        docManifest_.defeatTitle = evaluator_.getVariable("defeat_message").asString();
    }
    if (docManifest_.defeatSubtitle.empty() && evaluator_.hasVariable("defeat_subtitle")) {
        docManifest_.defeatSubtitle = evaluator_.getVariable("defeat_subtitle").asString();
    }

    loaded_ = true;
    return true;
}

void ScriptRuleEngine::registerHostApi() {
    // --- Zone & Card Queries ---
    evaluator_.registerFunction("zone_count", [this](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        if (!boundCtx_ || !boundCtx_->piles) return Value(0);
        return Value(static_cast<int>(boundCtx_->piles->size()));
    });

    evaluator_.registerFunction("zone_size", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.empty()) return Value(0);
        int z = args[0].asInt(-1);
        if (!validZone(boundCtx_, z)) return Value(0);
        return Value(static_cast<int>((*boundCtx_->piles)[static_cast<size_t>(z)].cards.size()));
    });

    evaluator_.registerFunction("zone_role", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.empty()) return Value("");
        int z = args[0].asInt(-1);
        if (!validZone(boundCtx_, z)) return Value("");
        return Value((*boundCtx_->piles)[static_cast<size_t>(z)].role);
    });

    evaluator_.registerFunction("card_rank", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 2) return Value(0);
        int z = args[0].asInt(-1);
        int i = args[1].asInt(-1);
        if (!validCard(boundCtx_, z, i)) return Value(0);
        return Value(static_cast<int>((*boundCtx_->piles)[static_cast<size_t>(z)].cards[static_cast<size_t>(i)].rank));
    });

    evaluator_.registerFunction("card_suit", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 2) return Value(0);
        int z = args[0].asInt(-1);
        int i = args[1].asInt(-1);
        if (!validCard(boundCtx_, z, i)) return Value(0);
        return Value(static_cast<int>((*boundCtx_->piles)[static_cast<size_t>(z)].cards[static_cast<size_t>(i)].suit));
    });

    evaluator_.registerFunction("card_is_red", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 2) return Value(false);
        int z = args[0].asInt(-1);
        int i = args[1].asInt(-1);
        if (!validCard(boundCtx_, z, i)) return Value(false);
        return Value(isRedSuit((*boundCtx_->piles)[static_cast<size_t>(z)].cards[static_cast<size_t>(i)].suit));
    });

    evaluator_.registerFunction("card_face_up", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 2) return Value(false);
        int z = args[0].asInt(-1);
        int i = args[1].asInt(-1);
        if (!validCard(boundCtx_, z, i)) return Value(false);
        return Value((*boundCtx_->piles)[static_cast<size_t>(z)].cards[static_cast<size_t>(i)].faceUp);
    });

    evaluator_.registerFunction("card_stat", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 3) return Value(0);
        int z = args[0].asInt(-1);
        int i = args[1].asInt(-1);
        if (!validCard(boundCtx_, z, i)) return Value(args.size() >= 4 ? args[3].asInt(0) : 0);
        int fallback = args.size() >= 4 ? args[3].asInt(0) : 0;
        return Value((*boundCtx_->piles)[static_cast<size_t>(z)].cards[static_cast<size_t>(i)].stat(args[2].asString(), fallback));
    });

    evaluator_.registerFunction("card_has_tag", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 3) return Value(false);
        int z = args[0].asInt(-1);
        int i = args[1].asInt(-1);
        if (!validCard(boundCtx_, z, i)) return Value(false);
        return Value((*boundCtx_->piles)[static_cast<size_t>(z)].cards[static_cast<size_t>(i)].hasTag(args[2].asString()));
    });

    evaluator_.registerFunction("get_stat", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.empty() || !boundCtx_ || !boundCtx_->blackboard) return Value(0);
        int fallback = args.size() >= 2 ? args[1].asInt(0) : 0;
        return Value(boundCtx_->blackboard->getInt(args[0].asString(), fallback));
    });

    evaluator_.registerFunction("get_str", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.empty() || !boundCtx_ || !boundCtx_->blackboard) return Value("");
        std::string fallback = args.size() >= 2 ? args[1].asString() : "";
        return Value(boundCtx_->blackboard->getStr(args[0].asString(), fallback));
    });

    // --- Atomic Recorded Mutations ---
    evaluator_.registerFunction("move_cards", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 3 || !boundCtx_) return Value(false);
        int fromZ = args[0].asInt(-1);
        int startI = args[1].asInt(-1);
        int toZ = args[2].asInt(-1);
        if (!validCard(boundCtx_, fromZ, startI) || !validZone(boundCtx_, toZ)) return Value(false);
        BoardOp op{};
        op.type = BoardOpType::MoveCards;
        op.fromPile = static_cast<uint8_t>(fromZ);
        op.toPile = static_cast<uint8_t>(toZ);
        op.cardIdx = static_cast<uint32_t>(startI);
        op.count = static_cast<uint32_t>((*boundCtx_->piles)[static_cast<size_t>(fromZ)].cards.size() - static_cast<size_t>(startI));
        recordAndApply(boundCtx_, std::move(op));
        return Value(true);
    });

    evaluator_.registerFunction("move_cards_bottom", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 3 || !boundCtx_) return Value(false);
        int fromZ = args[0].asInt(-1);
        int startI = args[1].asInt(-1);
        int toZ = args[2].asInt(-1);
        if (!validCard(boundCtx_, fromZ, startI) || !validZone(boundCtx_, toZ)) return Value(false);
        BoardOp op{};
        op.type = BoardOpType::MoveCards;
        op.fromPile = static_cast<uint8_t>(fromZ);
        op.toPile = static_cast<uint8_t>(toZ);
        op.cardIdx = static_cast<uint32_t>(startI);
        op.count = static_cast<uint32_t>((*boundCtx_->piles)[static_cast<size_t>(fromZ)].cards.size() - static_cast<size_t>(startI));
        op.nextBool = true; // Insert at bottom (index 0) of destination zone
        recordAndApply(boundCtx_, std::move(op));
        return Value(true);
    });

    evaluator_.registerFunction("extract_card", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 3 || !boundCtx_) return Value(false);
        int fromZ = args[0].asInt(-1);
        int idx = args[1].asInt(-1);
        int toZ = args[2].asInt(-1);
        if (!validCard(boundCtx_, fromZ, idx) || !validZone(boundCtx_, toZ)) return Value(false);
        BoardOp op{};
        op.type = BoardOpType::MoveCards;
        op.fromPile = static_cast<uint8_t>(fromZ);
        op.toPile = static_cast<uint8_t>(toZ);
        op.cardIdx = static_cast<uint32_t>(idx);
        op.count = 1;
        recordAndApply(boundCtx_, std::move(op));
        return Value(true);
    });

    evaluator_.registerFunction("flip_card", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 3 || !boundCtx_) return Value(false);
        int z = args[0].asInt(-1);
        int i = args[1].asInt(-1);
        if (!validCard(boundCtx_, z, i)) return Value(false);
        BoardOp op{};
        op.type = BoardOpType::FlipCard;
        op.fromPile = static_cast<uint8_t>(z);
        op.cardIdx = static_cast<uint32_t>(i);
        op.prevBool = (*boundCtx_->piles)[static_cast<size_t>(z)].cards[static_cast<size_t>(i)].faceUp;
        op.nextBool = args[2].asBoolean(true);
        recordAndApply(boundCtx_, std::move(op));
        return Value(true);
    });

    evaluator_.registerFunction("remove_card", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 2 || !boundCtx_) return Value(false);
        int z = args[0].asInt(-1);
        int i = args[1].asInt(-1);
        if (!validCard(boundCtx_, z, i)) return Value(false);
        BoardOp op{};
        op.type = BoardOpType::RemoveCard;
        op.fromPile = static_cast<uint8_t>(z);
        op.cardIdx = static_cast<uint32_t>(i);
        op.snapshotCard = (*boundCtx_->piles)[static_cast<size_t>(z)].cards[static_cast<size_t>(i)];
        recordAndApply(boundCtx_, std::move(op));
        return Value(true);
    });

    evaluator_.registerFunction("set_card_stat", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 4 || !boundCtx_) return Value(false);
        int z = args[0].asInt(-1);
        int i = args[1].asInt(-1);
        if (!validCard(boundCtx_, z, i)) return Value(false);
        std::string key = args[2].asString();
        BoardOp op{};
        op.type = BoardOpType::SetCardStat;
        op.fromPile = static_cast<uint8_t>(z);
        op.cardIdx = static_cast<uint32_t>(i);
        op.key = key;
        op.prevInt = (*boundCtx_->piles)[static_cast<size_t>(z)].cards[static_cast<size_t>(i)].stat(key, 0);
        op.nextInt = args[3].asInt(0);
        recordAndApply(boundCtx_, std::move(op));
        return Value(true);
    });

    evaluator_.registerFunction("add_card_tag", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 3 || !boundCtx_) return Value(false);
        int z = args[0].asInt(-1);
        int i = args[1].asInt(-1);
        if (!validCard(boundCtx_, z, i)) return Value(false);
        BoardOp op{};
        op.type = BoardOpType::AddCardTag;
        op.fromPile = static_cast<uint8_t>(z);
        op.cardIdx = static_cast<uint32_t>(i);
        op.key = args[2].asString();
        op.prevBool = (*boundCtx_->piles)[static_cast<size_t>(z)].cards[static_cast<size_t>(i)].hasTag(op.key);
        recordAndApply(boundCtx_, std::move(op));
        return Value(true);
    });

    evaluator_.registerFunction("remove_card_tag", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 3 || !boundCtx_) return Value(false);
        int z = args[0].asInt(-1);
        int i = args[1].asInt(-1);
        if (!validCard(boundCtx_, z, i)) return Value(false);
        BoardOp op{};
        op.type = BoardOpType::RemoveCardTag;
        op.fromPile = static_cast<uint8_t>(z);
        op.cardIdx = static_cast<uint32_t>(i);
        op.key = args[2].asString();
        op.prevBool = (*boundCtx_->piles)[static_cast<size_t>(z)].cards[static_cast<size_t>(i)].hasTag(op.key);
        recordAndApply(boundCtx_, std::move(op));
        return Value(true);
    });

    evaluator_.registerFunction("set_stat", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 2 || !boundCtx_ || !boundCtx_->blackboard) return Value(false);
        std::string key = args[0].asString();
        BoardOp op{};
        op.type = BoardOpType::SetGlobalStat;
        op.key = key;
        op.prevInt = boundCtx_->blackboard->getInt(key, 0);
        op.nextInt = args[1].asInt(0);
        recordAndApply(boundCtx_, std::move(op));
        return Value(true);
    });

    evaluator_.registerFunction("set_str", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 2 || !boundCtx_ || !boundCtx_->blackboard) return Value(false);
        std::string key = args[0].asString();
        BoardOp op{};
        op.type = BoardOpType::SetGlobalStr;
        op.key = key;
        op.prevStr = boundCtx_->blackboard->getStr(key, "");
        op.nextStr = args[1].asString();
        recordAndApply(boundCtx_, std::move(op));
        return Value(true);
    });

    evaluator_.registerFunction("set_demo_note", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.empty() || !boundCtx_ || !boundCtx_->blackboard) return Value(false);
        boundCtx_->blackboard->setStr("AUTO_RULE_NOTE", args[0].asString());
        if (args.size() >= 2) {
            boundCtx_->blackboard->setStr("AUTO_RULE_CONCEPT", args[1].asString());
        } else {
            boundCtx_->blackboard->setStr("AUTO_RULE_CONCEPT", "");
        }
        return Value(true);
    });

    evaluator_.registerFunction("clear_demo_highlights", [this](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        if (!boundCtx_ || !boundCtx_->blackboard) return Value(false);
        boundCtx_->blackboard->setStr("AUTO_DEMO_HIGHLIGHTS", "");
        boundCtx_->blackboard->setStr("AUTO_DEMO_ACTION", "");
        return Value(true);
    });

    evaluator_.registerFunction("set_demo_action", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.empty() || !boundCtx_ || !boundCtx_->blackboard) return Value(false);
        std::string act = args[0].asString();
        for (char& ch : act) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        const int fromP = (args.size() >= 2) ? std::clamp(args[1].asInt(0), 0, 255) : 0;
        const int toP = (args.size() >= 3) ? std::clamp(args[2].asInt(fromP), 0, 255) : fromP;
        const int cardI = (args.size() >= 4) ? std::clamp(args[3].asInt(0), 0, 255) : 0;
        boundCtx_->blackboard->setStr(
            "AUTO_DEMO_ACTION",
            act + "," + std::to_string(fromP) + "," + std::to_string(toP) + "," + std::to_string(cardI)
        );
        return Value(true);
    });

    evaluator_.registerFunction("add_demo_highlight", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.empty() || !boundCtx_ || !boundCtx_->blackboard) return Value(false);
        const int pileIdx = std::clamp(args[0].asInt(0), 0, 255);
        int style = 0; // Primary
        if (args.size() >= 2) {
            if (args[1].isString()) {
                std::string s = args[1].asString();
                for (char& ch : s) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
                if (s == "accent" || s == "teal" || s == "cyan") style = 1;
                else if (s == "caution" || s == "coral" || s == "red" || s == "warn") style = 2;
                else style = 0;
            } else {
                style = std::clamp(args[1].asInt(0), 0, 2);
            }
        }
        int kind = 0; // Pile
        if (args.size() >= 3) {
            if (args[2].isString()) {
                std::string k = args[2].asString();
                for (char& ch : k) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
                if (k == "zone_group" || k == "group") kind = 1;
                else if (k == "card_span" || k == "card") kind = 2;
                else if (k == "pile_span" || k == "span") kind = 3;
                else kind = 0;
            } else {
                kind = std::clamp(args[2].asInt(0), 0, 3);
            }
        }
        const int startCard = (args.size() >= 4) ? std::clamp(args[3].asInt(0), 0, 255) : 0;
        const int count = (args.size() >= 5) ? std::clamp(args[4].asInt(1), 0, 255) : 1;

        std::string cur = boundCtx_->blackboard->getStr("AUTO_DEMO_HIGHLIGHTS", "");
        if (!cur.empty()) cur.push_back(';');
        cur += std::to_string(kind) + "," + std::to_string(style) + "," +
               std::to_string(pileIdx) + "," + std::to_string(startCard) + "," +
               std::to_string(count);
        boundCtx_->blackboard->setStr("AUTO_DEMO_HIGHLIGHTS", cur);
        return Value(true);
    });

    evaluator_.registerFunction("add_score", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.empty() || !boundCtx_ || !boundCtx_->score) return Value(false);
        BoardOp op{};
        op.type = BoardOpType::AddScore;
        op.nextInt = args[0].asInt(0);
        recordAndApply(boundCtx_, std::move(op));
        return Value(true);
    });

    // --- Diegetic Tabletop Info Cards & Zone Badges ---
    auto captureWidgetSnapshotBeforeMutate = [this]() {
        if (!boundCtx_ || !boundCtx_->activeTx || !boundCtx_->blackboard) return;
        if (!boundCtx_->activeTx->hasWidgetSnapshot) {
            boundCtx_->activeTx->prevWidgetCards = boundCtx_->blackboard->widgetCards;
            boundCtx_->activeTx->prevBadges = boundCtx_->blackboard->badges;
            boundCtx_->activeTx->prevZoneHighlights = boundCtx_->blackboard->zoneHighlights;
            boundCtx_->activeTx->hasWidgetSnapshot = true;
        }
    };

    evaluator_.registerFunction("clear_board_widgets", [this, captureWidgetSnapshotBeforeMutate](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        if (!boundCtx_ || !boundCtx_->blackboard) return Value(false);
        if (boundCtx_->suppressWidgets) return Value(true);
        captureWidgetSnapshotBeforeMutate();
        boundCtx_->blackboard->widgetCards.clear();
        boundCtx_->blackboard->badges.clear();
        boundCtx_->blackboard->zoneHighlights.clear();
        return Value(true);
    });

    evaluator_.registerFunction("clear_zone_highlights", [this, captureWidgetSnapshotBeforeMutate](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        if (!boundCtx_ || !boundCtx_->blackboard) return Value(false);
        if (boundCtx_->suppressWidgets) return Value(true);
        captureWidgetSnapshotBeforeMutate();
        boundCtx_->blackboard->zoneHighlights.clear();
        return Value(true);
    });

    evaluator_.registerFunction("set_zone_highlight", [this, captureWidgetSnapshotBeforeMutate](const std::vector<Value>& args, const std::map<std::string, Value>& kwargs) -> Value {
        if (args.empty() || !boundCtx_ || !boundCtx_->blackboard) return Value(false);
        if (boundCtx_->suppressWidgets) return Value(true);
        captureWidgetSnapshotBeforeMutate();
        const int z = args[0].asInt(-1);
        if (z < 0) return Value(false);

        bool remove = false;
        uint8_t style = 0; // Primary (theme accent/gold)
        if (args.size() >= 2) {
            if (args[1].isBoolean() && !args[1].asBoolean(true)) {
                remove = true;
            } else if (args[1].isString()) {
                std::string s = args[1].asString();
                for (char& ch : s) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
                if (s.empty() || s == "none" || s == "off" || s == "clear") {
                    remove = true;
                } else if (s == "accent" || s == "teal" || s == "cyan") {
                    style = 1;
                } else if (s == "caution" || s == "coral" || s == "red" || s == "warn") {
                    style = 2;
                } else {
                    style = 0;
                }
            } else if (args[1].isNumber()) {
                int v = args[1].asInt(0);
                if (v < 0) remove = true;
                else style = static_cast<uint8_t>(std::clamp(v, 0, 2));
            }
        }
        bool pulse = true;
        if (args.size() >= 3) {
            pulse = args[2].asBoolean(true);
        } else if (auto it = kwargs.find("pulse"); it != kwargs.end()) {
            pulse = it->second.asBoolean(true);
        }

        auto& hls = boundCtx_->blackboard->zoneHighlights;
        if (remove) {
            hls.erase(std::remove_if(hls.begin(), hls.end(), [z](const BoardZoneHighlight& h) {
                return h.zoneIdx == z;
            }), hls.end());
            return Value(true);
        }
        for (auto& h : hls) {
            if (h.zoneIdx == z) {
                h.style = style;
                h.pulse = pulse;
                return Value(true);
            }
        }
        BoardZoneHighlight h{};
        h.zoneIdx = z;
        h.style = style;
        h.pulse = pulse;
        hls.push_back(h);
        return Value(true);
    });

    evaluator_.registerFunction("set_board_card", [this, captureWidgetSnapshotBeforeMutate](const std::vector<Value>& args, const std::map<std::string, Value>& kwargs) -> Value {
        if (args.size() < 2 || !boundCtx_ || !boundCtx_->blackboard) return Value(false);
        if (boundCtx_->suppressWidgets) return Value(true);
        captureWidgetSnapshotBeforeMutate();
        const std::string id = args[0].asString();
        if (id.empty()) return Value(false);
        const std::string title = args[1].asString();
        const std::string anchor = (args.size() >= 3) ? args[2].asString() : "right_of_grid";
        auto& cards = boundCtx_->blackboard->widgetCards;
        BoardWidgetCard* target = nullptr;
        for (auto& c : cards) {
            if (c.id == id) { target = &c; break; }
        }
        if (!target) {
            cards.push_back(BoardWidgetCard{});
            target = &cards.back();
            target->id = id;
        }
        target->title = title;
        target->anchor = anchor;
        if (args.size() >= 5) {
            target->x = static_cast<float>(args[3].asNumber(0.0));
            target->y = static_cast<float>(args[4].asNumber(0.0));
        }
        if (args.size() >= 7) {
            target->w = static_cast<float>(args[5].asNumber(0.0));
            target->h = static_cast<float>(args[6].asNumber(0.0));
        }
        auto itFs = kwargs.find("font_scale");
        if (itFs != kwargs.end()) {
            target->fontScale = std::clamp(static_cast<float>(itFs->second.asNumber(1.0)), 0.5f, 2.5f);
        }
        auto itBg = kwargs.find("bg_card");
        if (itBg != kwargs.end()) {
            target->bgCard = itBg->second.asString();
        }
        auto itBgOp = kwargs.find("bg_opacity");
        if (itBgOp != kwargs.end()) {
            target->bgCardOpacity = std::clamp(static_cast<float>(itBgOp->second.asNumber(0.30)), 0.0f, 1.0f);
        }
        return Value(true);
    });

    evaluator_.registerFunction("set_card_bg", [this, captureWidgetSnapshotBeforeMutate](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 2 || !boundCtx_ || !boundCtx_->blackboard) return Value(false);
        if (boundCtx_->suppressWidgets) return Value(true);
        captureWidgetSnapshotBeforeMutate();
        const std::string id = args[0].asString();
        const std::string cardCode = args[1].asString();
        const float op = (args.size() >= 3) ? std::clamp(static_cast<float>(args[2].asNumber(0.30)), 0.0f, 1.0f) : 0.30f;
        for (auto& c : boundCtx_->blackboard->widgetCards) {
            if (c.id == id) {
                c.bgCard = cardCode;
                c.bgCardOpacity = op;
                return Value(true);
            }
        }
        return Value(false);
    });

    evaluator_.registerFunction("set_card_font_scale", [this, captureWidgetSnapshotBeforeMutate](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 2 || !boundCtx_ || !boundCtx_->blackboard) return Value(false);
        if (boundCtx_->suppressWidgets) return Value(true);
        captureWidgetSnapshotBeforeMutate();
        const std::string id = args[0].asString();
        const float scale = std::clamp(static_cast<float>(args[1].asNumber(1.0)), 0.5f, 2.5f);
        for (auto& c : boundCtx_->blackboard->widgetCards) {
            if (c.id == id) {
                c.fontScale = scale;
                return Value(true);
            }
        }
        return Value(false);
    });

    evaluator_.registerFunction("set_card_badge_scale", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.empty() || !boundCtx_ || !boundCtx_->blackboard) return Value(false);
        boundCtx_->blackboard->cardBadgeScale = std::clamp(static_cast<float>(args[0].asNumber(1.0)), 0.5f, 2.5f);
        return Value(true);
    });

    evaluator_.registerFunction("clear_card_rows", [this, captureWidgetSnapshotBeforeMutate](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.empty() || !boundCtx_ || !boundCtx_->blackboard) return Value(false);
        if (boundCtx_->suppressWidgets) return Value(true);
        captureWidgetSnapshotBeforeMutate();
        const std::string id = args[0].asString();
        for (auto& c : boundCtx_->blackboard->widgetCards) {
            if (c.id == id) { c.rows.clear(); return Value(true); }
        }
        return Value(false);
    });

    evaluator_.registerFunction("add_card_row", [this, captureWidgetSnapshotBeforeMutate](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 3 || !boundCtx_ || !boundCtx_->blackboard) return Value(false);
        if (boundCtx_->suppressWidgets) return Value(true);
        captureWidgetSnapshotBeforeMutate();
        const std::string id = args[0].asString();
        for (auto& c : boundCtx_->blackboard->widgetCards) {
            if (c.id == id) {
                BoardCardRow row{};
                row.kind = BoardCardRow::Kind::KeyValue;
                row.label = args[1].isString() ? args[1].asString() : args[1].toString();
                row.value = args[2].isString() ? args[2].asString() : args[2].toString();
                c.rows.push_back(std::move(row));
                return Value(true);
            }
        }
        return Value(false);
    });

    evaluator_.registerFunction("add_card_bar", [this, captureWidgetSnapshotBeforeMutate](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 4 || !boundCtx_ || !boundCtx_->blackboard) return Value(false);
        if (boundCtx_->suppressWidgets) return Value(true);
        captureWidgetSnapshotBeforeMutate();
        const std::string id = args[0].asString();
        for (auto& c : boundCtx_->blackboard->widgetCards) {
            if (c.id == id) {
                BoardCardRow row{};
                row.kind = BoardCardRow::Kind::Bar;
                row.label = args[1].asString();
                row.barVal = args[2].asInt(0);
                row.barMax = std::max(1, args[3].asInt(100));
                c.rows.push_back(std::move(row));
                return Value(true);
            }
        }
        return Value(false);
    });

    evaluator_.registerFunction("add_card_pill", [this, captureWidgetSnapshotBeforeMutate](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 4 || !boundCtx_ || !boundCtx_->blackboard) return Value(false);
        if (boundCtx_->suppressWidgets) return Value(true);
        captureWidgetSnapshotBeforeMutate();
        const std::string id = args[0].asString();
        for (auto& c : boundCtx_->blackboard->widgetCards) {
            if (c.id == id) {
                BoardCardRow row{};
                row.kind = BoardCardRow::Kind::Pill;
                row.label = args[1].isString() ? args[1].asString() : args[1].toString();
                row.value = args[2].isString() ? args[2].asString() : args[2].toString();
                row.active = args[3].asBoolean(false);
                c.rows.push_back(std::move(row));
                return Value(true);
            }
        }
        return Value(false);
    });

    evaluator_.registerFunction("add_card_button", [this, captureWidgetSnapshotBeforeMutate](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 3 || !boundCtx_ || !boundCtx_->blackboard) return Value(false);
        if (boundCtx_->suppressWidgets) return Value(true);
        captureWidgetSnapshotBeforeMutate();
        const std::string id = args[0].asString();
        for (auto& c : boundCtx_->blackboard->widgetCards) {
            if (c.id == id) {
                BoardCardRow row{};
                row.kind = BoardCardRow::Kind::Button;
                row.label = args[1].isString() ? args[1].asString() : args[1].toString();
                row.actionId = args[2].isString() ? args[2].asString() : args[2].toString();
                row.active = (args.size() >= 4) ? args[3].asBoolean(false) : false;
                if (args.size() >= 5 && args[4].isString()) {
                    row.icon = args[4].asString();
                }
                c.rows.push_back(std::move(row));
                return Value(true);
            }
        }
        return Value(false);
    });

    evaluator_.registerFunction("set_zone_badge", [this, captureWidgetSnapshotBeforeMutate](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 3 || !boundCtx_ || !boundCtx_->blackboard) return Value(false);
        if (!boundCtx_->suppressWidgets) captureWidgetSnapshotBeforeMutate();
        if (boundCtx_->suppressWidgets) return Value(true);
        const int z = args[0].asInt(-1);
        const std::string anchor = args[1].asString();
        const std::string text = args[2].isString() ? args[2].asString() : args[2].toString();
        const bool highlight = (args.size() >= 4) ? args[3].asBoolean(false) : false;
        float floatDur = 0.0f;
        if (args.size() >= 5) {
            floatDur = std::max(0.0f, static_cast<float>(args[4].asNumber(0.0)));
        } else if (text.size() >= 6) {
            // Automatically animate "STREAK ..." badges as quick fade-in, rise & fade-out over 2.0s
            std::string prefix = text.substr(0, 6);
            for (char& ch : prefix) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
            if (prefix == "STREAK") {
                floatDur = 2.0f;
            }
        }
        const std::string id = "z_" + std::to_string(z) + "_" + anchor;
        auto& badges = boundCtx_->blackboard->badges;
        BoardBadge* target = nullptr;
        for (auto& b : badges) {
            if (b.id == id) { target = &b; break; }
        }
        if (!target) {
            badges.push_back(BoardBadge{});
            target = &badges.back();
            target->id = id;
        }
        target->zoneIdx = z;
        target->anchor = anchor;
        target->text = text;
        target->highlight = highlight;
        target->floatDurationSec = text.empty() ? 0.0f : floatDur;
        target->ageSec = 0.0f;
        return Value(true);
    });

    evaluator_.registerFunction("rand_int", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 2 || !boundCtx_ || !boundCtx_->rngState) return Value(0);
        int64_t lo = args[0].asInt(0);
        int64_t hi = args[1].asInt(0);
        if (hi <= lo) return Value(static_cast<int>(lo));
        uint64_t span = static_cast<uint64_t>(hi - lo) + 1ULL;
        uint64_t r = static_cast<uint64_t>(mulberry32Next(*boundCtx_->rngState)) % span;
        return Value(static_cast<int>(lo + static_cast<int64_t>(r)));
    });

    evaluator_.registerMemberFunction("math", "random", [this, fallbackState = kDefaultSeed](const std::vector<Value>&, const std::map<std::string, Value>&) mutable -> Value {
        uint32_t& state = (boundCtx_ && boundCtx_->rngState) ? *boundCtx_->rngState : fallbackState;
        const uint32_t r = mulberry32Next(state);
        return Value(static_cast<double>(r) / 4294967296.0);
    });

    // --- Unified Help / Documentation Introspection API ---
    evaluator_.registerFunction("doc_goal", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() >= 1) docManifest_.winGoal = args[0].asString();
        if (args.size() >= 2) docManifest_.loseGoal = args[1].asString();
        return Value(true);
    });

    evaluator_.registerFunction("doc_victory", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() >= 1) docManifest_.victoryTitle = args[0].asString();
        if (args.size() >= 2) docManifest_.victorySubtitle = args[1].asString();
        return Value(true);
    });

    auto appendVictoryStages = [this](const std::vector<Value>& args, const std::map<std::string, Value>& kwargs,
                                      std::vector<VictoryStageSpec>& outStages) {
        if (!args.empty() && args[0].isDict()) {
            const auto& d = args[0];
            const std::string refKey = d.hasKey("anim")
                ? d.get("anim").asString()
                : (d.hasKey("preset") ? d.get("preset").asString() : std::string{});
            if (!refKey.empty()) {
                if (const auto* ref = VictoryAnimRegistry::instance().find(refKey)) {
                    const float delayOffset = std::max(0.0f, d.get("delay", Value(0.0)).asFloat(0.0f));
                    const bool hasDur = d.hasKey("duration");
                    const float durOverride = std::max(0.0f, d.get("duration", Value(0.0)).asFloat(0.0f));
                    for (auto s : ref->choreography.stages) {
                        s.delay += delayOffset;
                        if (hasDur) s.duration = durOverride;
                        outStages.push_back(s);
                    }
                    return;
                }
            }
            VictoryStageSpec spec{};
            if (parseVictoryStageFromDict(d, spec)) {
                outStages.push_back(spec);
            }
            return;
        }

        const std::string typeStr = eatsbits::eatscript::resolveArg(args, kwargs, 0, "type", Value("cascade_bounce")).asString();
        const bool hasStageOverrides = (args.size() > 1) ||
            std::any_of(kwargs.begin(), kwargs.end(), [](const auto& kv) {
                return kv.first != "type" && kv.first != "delay" && kv.first != "duration";
            });
        if (!hasStageOverrides) {
            if (const auto* ref = VictoryAnimRegistry::instance().find(typeStr)) {
                if (ref->isScripted()) {
                    victoryChoreography_.scriptedAnimId = ref->id;
                    return;
                }
                const float delayOffset = std::max(0.0f, eatsbits::eatscript::resolveArg(args, kwargs, 2, "delay", Value(0.0)).asFloat(0.0f));
                const bool hasDur = kwargs.find("duration") != kwargs.end();
                const float durOverride = hasDur ? std::max(0.0f, kwargs.at("duration").asFloat(0.0f)) : 0.0f;
                for (auto s : ref->choreography.stages) {
                    s.delay += delayOffset;
                    if (hasDur) s.duration = durOverride;
                    outStages.push_back(s);
                }
                return;
            }
        }

        VictoryStageSpec spec{};
        spec.type = parseVictoryAnimType(typeStr);
        if (args.size() > 1 || kwargs.find("source") != kwargs.end()) {
            const std::string srcStr = eatsbits::eatscript::resolveArg(args, kwargs, 1, "source", Value("foundation")).asString();
            spec.source = parseVictoryCardSource(srcStr);
        } else {
            switch (spec.type) {
                case VictoryAnimType::FigureEight:
                case VictoryAnimType::SpiralVortex:
                case VictoryAnimType::OrbitRing:
                case VictoryAnimType::DeckDrop:
                    spec.source = VictoryCardSource::AllPiles;
                    break;
                case VictoryAnimType::Fireworks:
                    spec.source = VictoryCardSource::SyntheticDeck;
                    break;
                case VictoryAnimType::CascadeBounce:
                default:
                    spec.source = VictoryCardSource::Foundation;
                    break;
            }
        }
        spec.delay = std::max(0.0f, eatsbits::eatscript::resolveArg(args, kwargs, 2, "delay", Value(0.0)).asFloat(0.0f));
        spec.duration = std::max(0.0f, eatsbits::eatscript::resolveArg(args, kwargs, 3, "duration", Value(0.0)).asFloat(0.0f));
        spec.stagger = std::max(0.0f, eatsbits::eatscript::resolveArg(args, kwargs, 4, "stagger", Value(0.08)).asFloat(0.08f));
        spec.speed = std::max(0.05f, eatsbits::eatscript::resolveArg(args, kwargs, 5, "speed", Value(1.0)).asFloat(1.0f));
        spec.ampX = std::max(0.01f, eatsbits::eatscript::resolveArg(args, kwargs, 6, "amp_x", Value(0.34)).asFloat(0.34f));
        spec.ampY = std::max(0.01f, eatsbits::eatscript::resolveArg(args, kwargs, 7, "amp_y", Value(0.26)).asFloat(0.26f));
        spec.gravity = std::max(0.0f, eatsbits::eatscript::resolveArg(args, kwargs, 8, "gravity", Value(680.0)).asFloat(680.0f));
        spec.spin = eatsbits::eatscript::resolveArg(args, kwargs, 9, "spin", Value(1.0)).asFloat(1.0f);
        spec.count = std::max(0, eatsbits::eatscript::resolveArg(args, kwargs, 10, "count", Value(0)).asInt(0));
        spec.burstCount = std::clamp(eatsbits::eatscript::resolveArg(args, kwargs, 11, "burst_count", Value(13)).asInt(13), 1, 52);
        spec.loop = eatsbits::eatscript::resolveArg(args, kwargs, 12, "loop", Value(true)).asBoolean(true);
        spec.trail = eatsbits::eatscript::resolveArg(args, kwargs, 13, "trail", Value(false)).asBoolean(false);
        spec.trailLength = std::clamp(eatsbits::eatscript::resolveArg(args, kwargs, 14, "trail_length", Value(6)).asInt(6), 1, 16);
        spec.trailSpacing = std::clamp(eatsbits::eatscript::resolveArg(args, kwargs, 15, "trail_spacing", Value(0.045)).asFloat(0.045f), 0.015f, 0.25f);
        spec.trailAlpha = std::clamp(eatsbits::eatscript::resolveArg(args, kwargs, 16, "trail_alpha", Value(0.42)).asFloat(0.42f), 0.05f, 1.0f);
        outStages.push_back(spec);
    };

    evaluator_.registerFunction("victory_clear_stages", [this](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        victoryChoreography_.clear();
        return Value(true);
    });

    evaluator_.registerFunction("victory_add_stage", [this, appendVictoryStages](const std::vector<Value>& args, const std::map<std::string, Value>& kwargs) -> Value {
        appendVictoryStages(args, kwargs, victoryChoreography_.stages);
        return Value(true);
    });

    evaluator_.registerFunction("doc_victory_anim", [this, appendVictoryStages](const std::vector<Value>& args, const std::map<std::string, Value>& kwargs) -> Value {
        victoryChoreography_.clear();
        appendVictoryStages(args, kwargs, victoryChoreography_.stages);
        return Value(true);
    });

    evaluator_.registerFunction("doc_zone", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 3) return Value(false);
        ZoneDoc zd{};
        if (args[0].isList() && !args[0].asList().empty()) {
            for (const auto& zi : args[0].asList()) {
                zd.zoneIndices.push_back(static_cast<uint8_t>(std::clamp(zi.asInt(0), 0, 255)));
            }
            zd.zoneIndex = zd.zoneIndices.front();
        } else {
            zd.zoneIndex = static_cast<uint8_t>(std::max(0, args[0].asInt(0)));
            zd.zoneIndices.push_back(zd.zoneIndex);
        }
        zd.title = args[1].asString();
        zd.description = args[2].asString();
        if (args.size() >= 4 && args[3].isList()) {
            for (const auto& c : args[3].asList()) {
                if (c.isString() && !c.asString().empty()) zd.previewCards.push_back(c.asString());
            }
        }
        if (args.size() >= 5 && args[4].isList()) {
            for (const auto& b : args[4].asList()) {
                if (b.isString() && !b.asString().empty()) zd.bullets.push_back(b.asString());
            }
        }
        docManifest_.zones.push_back(std::move(zd));
        return Value(true);
    });

    evaluator_.registerFunction("doc_meta", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() >= 2) {
            docManifest_.timeRating = static_cast<uint8_t>(std::clamp(args[0].asInt(3), 1, 5));
            docManifest_.timeLabel = args[1].asString();
        }
        if (args.size() >= 4) {
            docManifest_.chanceRating = static_cast<uint8_t>(std::clamp(args[2].asInt(3), 1, 5));
            docManifest_.chanceLabel = args[3].asString();
        }
        if (args.size() >= 6) {
            docManifest_.skillRating = static_cast<uint8_t>(std::clamp(args[4].asInt(3), 1, 5));
            docManifest_.skillLabel = args[5].asString();
        }
        docManifest_.hasExplicitRatings = true;
        return Value(true);
    });

    evaluator_.registerFunction("doc_aliases", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.empty() || !args[0].isList()) return Value(false);
        for (const auto& v : args[0].asList()) {
            if (v.isString() && !v.asString().empty()) {
                docManifest_.alternateNames.push_back(v.asString());
            }
        }
        return Value(true);
    });

    evaluator_.registerFunction("doc_video", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.empty() || !args[0].isString()) return Value(false);
        docManifest_.videoId = args[0].asString();
        if (args.size() >= 2 && args[1].isString()) {
            docManifest_.videoThumbBase64 = args[1].asString();
        }
        return Value(true);
    });

    evaluator_.registerFunction("doc_stat", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 3) return Value(false);
        StatDoc sd{};
        sd.key = args[0].asString();
        sd.title = args[1].asString();
        sd.description = args[2].asString();
        docManifest_.stats.push_back(std::move(sd));
        return Value(true);
    });

    evaluator_.registerFunction("doc_tag", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 3) return Value(false);
        TagDoc td{};
        td.tag = args[0].asString();
        td.title = args[1].asString();
        td.description = args[2].asString();
        docManifest_.tags.push_back(std::move(td));
        return Value(true);
    });

    evaluator_.registerFunction("doc_rule", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 2) return Value(false);
        RuleDoc rd{};
        rd.title = args[0].asString();
        if (args[1].isList()) {
            for (const auto& b : args[1].asList()) {
                if (b.isString() && !b.asString().empty()) rd.bullets.push_back(b.asString());
            }
        } else if (args[1].isString() && !args[1].asString().empty()) {
            rd.bullets.push_back(args[1].asString());
        }
        if (!rd.title.empty() && !rd.bullets.empty()) {
            docManifest_.rules.push_back(std::move(rd));
            return Value(true);
        }
        return Value(false);
    });

    // --- 2D Planar Graph & Spatial Layout Helpers ---
    evaluator_.registerFunction("is_card_blocked", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 2 || !boundCtx_ || !boundCtx_->piles) return Value(false);
        int z = args[0].asInt(-1);
        int i = args[1].asInt(-1);
        if (!validCard(boundCtx_, z, i)) return Value(false);
        return Value(ScriptRuleEngine::isCardBlocked(*boundCtx_->piles, static_cast<size_t>(z), static_cast<size_t>(i),
                                                     boundCtx_->cardW, boundCtx_->cardH, boundCtx_->canonicalBlockers));
    });

    evaluator_.registerFunction("is_zone_blocked", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.empty() || !boundCtx_ || !boundCtx_->piles) return Value(false);
        int z = args[0].asInt(-1);
        if (!validZone(boundCtx_, z)) return Value(false);
        const auto& cards = (*boundCtx_->piles)[static_cast<size_t>(z)].cards;
        if (cards.empty()) return Value(false);
        return Value(ScriptRuleEngine::isCardBlocked(*boundCtx_->piles, static_cast<size_t>(z), cards.size() - 1,
                                                     boundCtx_->cardW, boundCtx_->cardH, boundCtx_->canonicalBlockers));
    });

    evaluator_.registerFunction("set_zone_pose", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 3 || !boundCtx_ || !boundCtx_->piles) return Value(false);
        int z = args[0].asInt(-1);
        if (!validZone(boundCtx_, z)) return Value(false);
        Pile& p = (*boundCtx_->piles)[static_cast<size_t>(z)];
        p.x = static_cast<float>(args[1].asNumber(0.0));
        p.y = static_cast<float>(args[2].asNumber(0.0));
        if (args.size() >= 4) {
            constexpr float kDegToRad = 3.14159265358979323846f / 180.0f;
            p.angle = static_cast<float>(args[3].asNumber(0.0)) * kDegToRad;
        }
        if (args.size() >= 5) {
            p.zIndex = static_cast<int32_t>(args[4].asInt(0));
        }
        return Value(true);
    });

    evaluator_.registerFunction("set_zone_show_slot", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 2 || !boundCtx_ || !boundCtx_->piles) return Value(false);
        int z = args[0].asInt(-1);
        if (!validZone(boundCtx_, z)) return Value(false);
        (*boundCtx_->piles)[static_cast<size_t>(z)].showSlot = args[1].asBoolean(true);
        return Value(true);
    });

    evaluator_.registerFunction("set_zone_fan", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 3 || !boundCtx_ || !boundCtx_->piles) return Value(false);
        int z = args[0].asInt(-1);
        if (!validZone(boundCtx_, z)) return Value(false);
        Pile& p = (*boundCtx_->piles)[static_cast<size_t>(z)];
        p.fanDirX = static_cast<float>(args[1].asNumber(0.0));
        p.fanDirY = static_cast<float>(args[2].asNumber(1.0));
        return Value(true);
    });

    evaluator_.registerFunction("set_zone_fan_step", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 2 || !boundCtx_ || !boundCtx_->piles) return Value(false);
        int z = args[0].asInt(-1);
        if (!validZone(boundCtx_, z)) return Value(false);
        Pile& p = (*boundCtx_->piles)[static_cast<size_t>(z)];
        const float upStep = std::max(0.0f, static_cast<float>(args[1].asNumber(0.0)));
        const float downStep = (args.size() >= 3)
            ? std::max(0.0f, static_cast<float>(args[2].asNumber(0.0)))
            : upStep * 0.5f;
        p.customFanStepUp = upStep;
        p.customFanStepDown = downStep;
        return Value(true);
    });

    evaluator_.registerFunction("set_card_size", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.empty() || !boundCtx_) return Value(false);
        constexpr float kCardAspect = 1.40f;
        const float w = std::clamp(static_cast<float>(args[0].asNumber(96.0)), 28.0f, 320.0f);
        const float h = (args.size() >= 2)
            ? std::clamp(static_cast<float>(args[1].asNumber(w * kCardAspect)), 39.0f, 448.0f)
            : std::round(w * kCardAspect);
        boundCtx_->cardW = w;
        boundCtx_->cardH = h;
        return Value(true);
    });

    evaluator_.registerFunction("get_board_width", [this](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        return Value(boundCtx_ ? static_cast<double>(boundCtx_->viewportW) : 1280.0);
    });

    evaluator_.registerFunction("get_board_height", [this](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        return Value(boundCtx_ ? static_cast<double>(boundCtx_->viewportH) : 720.0);
    });

    evaluator_.registerFunction("get_card_width", [this](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        return Value(boundCtx_ ? static_cast<double>(boundCtx_->cardW) : 96.0);
    });

    evaluator_.registerFunction("get_card_height", [this](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        return Value(boundCtx_ ? static_cast<double>(boundCtx_->cardH) : 136.0);
    });

    evaluator_.registerFunction("get_safe_top", [this](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        return Value(boundCtx_ ? static_cast<double>(boundCtx_->safeTop) : 0.0);
    });

    evaluator_.registerFunction("get_safe_bottom", [this](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        return Value(boundCtx_ ? static_cast<double>(boundCtx_->safeBottom) : 0.0);
    });

    evaluator_.registerFunction("get_safe_left", [this](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        return Value(boundCtx_ ? static_cast<double>(boundCtx_->safeLeft) : 0.0);
    });

    evaluator_.registerFunction("get_safe_right", [this](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        return Value(boundCtx_ ? static_cast<double>(boundCtx_->safeRight) : 0.0);
    });

    evaluator_.registerFunction("schedule_action", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 2 || !boundCtx_ || !boundCtx_->pendingActions) return Value(false);
        if (boundCtx_->isSolverSim || boundCtx_->suppressWidgets) return Value(true);
        float delaySec = static_cast<float>(std::max(0.0, args[0].asNumber(0.0)));
        std::string fnName = args[1].asString();
        if (fnName.empty()) return Value(false);
        bool lockInput = (args.size() >= 3) ? args[2].asBoolean(true) : true;
        boundCtx_->pendingActions->push_back(PendingScriptAction{delaySec, std::move(fnName), lockInput});
        return Value(true);
    });

    evaluator_.registerFunction("cancel_action", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (!boundCtx_ || !boundCtx_->pendingActions) return Value(false);
        if (boundCtx_->isSolverSim || boundCtx_->suppressWidgets) return Value(true);
        if (args.empty() || args[0].asString().empty()) {
            boundCtx_->pendingActions->clear();
            return Value(true);
        }
        const std::string fnName = args[0].asString();
        auto& vec = *boundCtx_->pendingActions;
        vec.erase(std::remove_if(vec.begin(), vec.end(), [&](const PendingScriptAction& act) {
            return act.fnName == fnName;
        }), vec.end());
        return Value(true);
    });

    evaluator_.registerFunction("shuffle_zone", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.empty() || !boundCtx_ || !boundCtx_->piles) return Value(false);
        int z = args[0].asInt(-1);
        if (!validZone(boundCtx_, z)) return Value(false);
        auto& cards = (*boundCtx_->piles)[static_cast<size_t>(z)].cards;
        if (cards.size() <= 1) return Value(true);
        BoardOp op{};
        op.type = BoardOpType::ShuffleZone;
        op.fromPile = static_cast<uint8_t>(z);
        op.prevCards = cards;
        op.nextCards = cards;
        uint32_t localRng = boundCtx_->rngState ? *boundCtx_->rngState : kDefaultSeed;
        DeterministicRng::shuffle(op.nextCards, localRng);
        if (boundCtx_->rngState) *boundCtx_->rngState = localRng;
        if (!applyOp(*boundCtx_, op)) return Value(false);
        if (boundCtx_->activeTx) boundCtx_->activeTx->ops.push_back(std::move(op));
        return Value(true);
    });

    evaluator_.registerFunction("spawn_card", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 3 || !boundCtx_ || !boundCtx_->piles) return Value(false);
        int z = args[0].asInt(-1);
        if (!validZone(boundCtx_, z)) return Value(false);
        int s = std::clamp(args[1].asInt(0), 0, 3);
        int r = std::clamp(args[2].asInt(1), 1, 13);
        bool faceUp = (args.size() >= 4) ? args[3].asBoolean(true) : true;
        auto& cards = (*boundCtx_->piles)[static_cast<size_t>(z)].cards;
        size_t insertIdx = (args.size() >= 5)
            ? static_cast<size_t>(std::clamp(args[4].asInt(static_cast<int>(cards.size())), 0, static_cast<int>(cards.size())))
            : cards.size();
        Card c{};
        c.id = static_cast<uint8_t>((s * 13 + (r - 1)) & 0xFF);
        c.suit = static_cast<Suit>(s);
        c.rank = static_cast<Rank>(r);
        c.faceUp = faceUp;
        c.flipAngle = faceUp ? 0.0f : 3.14159265358979323846f;
        BoardOp op{};
        op.type = BoardOpType::SpawnCard;
        op.toPile = static_cast<uint8_t>(z);
        op.cardIdx = static_cast<uint32_t>(insertIdx);
        op.snapshotCard = c;
        if (!applyOp(*boundCtx_, op)) return Value(false);
        if (boundCtx_->activeTx) boundCtx_->activeTx->ops.push_back(std::move(op));
        return Value(true);
    });

    // --- Procedural Layout & Stateless Seed API ---
    auto statelessMix = [](uint32_t seed, uint32_t idx) noexcept -> uint32_t {
        uint32_t h = seed ^ (idx * 0x9E3779B9u + 0x7F4A7C15u);
        h ^= h >> 16;
        h *= 0x85EBCA6Bu;
        h ^= h >> 13;
        h *= 0xC2B2AE35u;
        h ^= h >> 16;
        return h;
    };

    evaluator_.registerFunction("get_seed", [this](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        return Value(static_cast<double>(boundCtx_ ? boundCtx_->seed : kDefaultSeed));
    });

    evaluator_.registerFunction("get_layout_seed", [this](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        return Value(static_cast<double>(boundCtx_ ? boundCtx_->layoutSeed : kDefaultSeed));
    });

    evaluator_.registerFunction("is_layout_locked", [this](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        if (!boundCtx_) return Value(false);
        if (boundCtx_->layoutSeedPtr) return Value(*boundCtx_->layoutSeedPtr != 0u);
        return Value(boundCtx_->isLayoutLocked);
    });

    evaluator_.registerFunction("set_layout_locked", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (!boundCtx_ || !boundCtx_->layoutSeedPtr) return Value(false);
        const bool wantLock = args.empty() ? true : args[0].asBoolean(true);
        if (wantLock) {
            uint32_t eff = (*boundCtx_->layoutSeedPtr != 0u) ? *boundCtx_->layoutSeedPtr
                         : (boundCtx_->layoutSeed != 0u ? boundCtx_->layoutSeed : boundCtx_->seed);
            if (eff == 0u) eff = kDefaultSeed;
            *boundCtx_->layoutSeedPtr = eff;
            boundCtx_->layoutSeed = eff;
            boundCtx_->isLayoutLocked = true;
            if (boundCtx_->lockedLayoutFamilyPtr) {
                boundCtx_->lockedLayoutFamilyPtr->clear();
            }
            boundCtx_->lockedLayoutFamily.clear();
        } else {
            *boundCtx_->layoutSeedPtr = 0u;
            boundCtx_->layoutSeed = boundCtx_->seed;
            boundCtx_->isLayoutLocked = false;
        }
        return Value(boundCtx_->isLayoutLocked);
    });

    evaluator_.registerFunction("toggle_layout_lock", [this](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        if (!boundCtx_ || !boundCtx_->layoutSeedPtr) return Value(false);
        if (*boundCtx_->layoutSeedPtr != 0u) {
            *boundCtx_->layoutSeedPtr = 0u;
            boundCtx_->layoutSeed = boundCtx_->seed;
            boundCtx_->isLayoutLocked = false;
        } else {
            uint32_t eff = (boundCtx_->layoutSeed != 0u) ? boundCtx_->layoutSeed : boundCtx_->seed;
            if (eff == 0u) eff = kDefaultSeed;
            *boundCtx_->layoutSeedPtr = eff;
            boundCtx_->layoutSeed = eff;
            boundCtx_->isLayoutLocked = true;
            if (boundCtx_->lockedLayoutFamilyPtr) {
                boundCtx_->lockedLayoutFamilyPtr->clear();
            }
            boundCtx_->lockedLayoutFamily.clear();
        }
        return Value(boundCtx_->isLayoutLocked);
    });

    evaluator_.registerFunction("is_family_locked", [this](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        if (!boundCtx_) return Value(false);
        if (boundCtx_->lockedLayoutFamilyPtr) return Value(!boundCtx_->lockedLayoutFamilyPtr->empty());
        return Value(!boundCtx_->lockedLayoutFamily.empty());
    });

    evaluator_.registerFunction("get_locked_family", [this](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        if (!boundCtx_) return Value(std::string{});
        if (boundCtx_->lockedLayoutFamilyPtr) return Value(*boundCtx_->lockedLayoutFamilyPtr);
        return Value(boundCtx_->lockedLayoutFamily);
    });

    evaluator_.registerFunction("set_family_locked", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (!boundCtx_ || !boundCtx_->lockedLayoutFamilyPtr) return Value(false);
        std::string targetFam;
        bool wantLock = true;
        if (!args.empty()) {
            if (args[0].isString()) {
                targetFam = args[0].asString();
                wantLock = !targetFam.empty();
            } else {
                wantLock = args[0].asBoolean(true);
            }
        }
        if (wantLock) {
            if (targetFam.empty() && hasGetLayoutFamily_) {
                uint32_t eff = (boundCtx_->layoutSeed != 0u) ? boundCtx_->layoutSeed : boundCtx_->seed;
                Value famVal = invokeHook("get_layout_family", {Value(static_cast<double>(eff))});
                if (famVal.isString()) targetFam = famVal.asString();
            }
            if (!targetFam.empty()) {
                *boundCtx_->lockedLayoutFamilyPtr = targetFam;
                boundCtx_->lockedLayoutFamily = targetFam;
                if (boundCtx_->layoutSeedPtr) {
                    *boundCtx_->layoutSeedPtr = 0u;
                    boundCtx_->layoutSeed = boundCtx_->seed;
                    boundCtx_->isLayoutLocked = false;
                }
            }
        } else {
            boundCtx_->lockedLayoutFamilyPtr->clear();
            boundCtx_->lockedLayoutFamily.clear();
        }
        return Value(!boundCtx_->lockedLayoutFamilyPtr->empty());
    });

    evaluator_.registerFunction("toggle_family_lock", [this](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        if (!boundCtx_ || !boundCtx_->lockedLayoutFamilyPtr) return Value(false);
        if (!boundCtx_->lockedLayoutFamilyPtr->empty()) {
            boundCtx_->lockedLayoutFamilyPtr->clear();
            boundCtx_->lockedLayoutFamily.clear();
            return Value(false);
        }
        std::string targetFam;
        if (hasGetLayoutFamily_) {
            uint32_t eff = (boundCtx_->layoutSeed != 0u) ? boundCtx_->layoutSeed : boundCtx_->seed;
            Value famVal = invokeHook("get_layout_family", {Value(static_cast<double>(eff))});
            if (famVal.isString()) targetFam = famVal.asString();
        }
        if (!targetFam.empty()) {
            *boundCtx_->lockedLayoutFamilyPtr = targetFam;
            boundCtx_->lockedLayoutFamily = targetFam;
            if (boundCtx_->layoutSeedPtr) {
                *boundCtx_->layoutSeedPtr = 0u;
                boundCtx_->layoutSeed = boundCtx_->seed;
                boundCtx_->isLayoutLocked = false;
            }
            return Value(true);
        }
        return Value(false);
    });

    evaluator_.registerFunction("request_new_layout", [this](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        if (!boundCtx_ || !boundCtx_->requestedEngineAction) return Value(false);
        *boundCtx_->requestedEngineAction = "new_layout";
        return Value(true);
    });

    evaluator_.registerFunction("open_layout_filter", [this](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        if (!boundCtx_ || !boundCtx_->requestedEngineAction) return Value(false);
        *boundCtx_->requestedEngineAction = "open_layout_filter";
        return Value(true);
    });

    // --- Persistent Series / Campaign & Active Run Storage ---
    auto resolveCampaignNs = [this]() -> std::string {
        if (!boundCtx_) return "default";
        return CampaignStore::resolveNamespace(boundCtx_->seriesId, boundCtx_->gameId);
    };

    evaluator_.registerFunction("get_series_id", [this](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        return Value(boundCtx_ ? boundCtx_->seriesId : std::string{});
    });

    evaluator_.registerFunction("get_game_id", [this](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        return Value(boundCtx_ ? boundCtx_->gameId : std::string{});
    });

    evaluator_.registerFunction("is_solver_sim", [this](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        return Value(boundCtx_ ? boundCtx_->isSolverSim : false);
    });

    evaluator_.registerFunction("get_series_stat", [this, resolveCampaignNs](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.empty() || !boundCtx_) return Value(0);
        int fallback = args.size() >= 2 ? args[1].asInt(0) : 0;
        return Value(CampaignStore::instance().getSeriesInt(resolveCampaignNs(), args[0].asString(), fallback));
    });

    evaluator_.registerFunction("set_series_stat", [this, resolveCampaignNs](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 2 || !boundCtx_) return Value(false);
        if (boundCtx_->suppressWidgets) return Value(true);
        CampaignStore::instance().setSeriesInt(resolveCampaignNs(), args[0].asString(), args[1].asInt(0));
        return Value(true);
    });

    evaluator_.registerFunction("get_series_str", [this, resolveCampaignNs](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.empty() || !boundCtx_) return Value("");
        std::string fallback = args.size() >= 2 ? args[1].asString() : "";
        return Value(CampaignStore::instance().getSeriesStr(resolveCampaignNs(), args[0].asString(), fallback));
    });

    evaluator_.registerFunction("set_series_str", [this, resolveCampaignNs](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 2 || !boundCtx_) return Value(false);
        if (boundCtx_->suppressWidgets) return Value(true);
        CampaignStore::instance().setSeriesStr(resolveCampaignNs(), args[0].asString(), args[1].asString());
        return Value(true);
    });

    evaluator_.registerFunction("clear_series_stats", [this, resolveCampaignNs](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        if (!boundCtx_) return Value(false);
        if (boundCtx_->suppressWidgets) return Value(true);
        CampaignStore::instance().clearSeries(resolveCampaignNs());
        return Value(true);
    });

    evaluator_.registerFunction("get_run_stat", [this, resolveCampaignNs](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.empty() || !boundCtx_) return Value(0);
        int fallback = args.size() >= 2 ? args[1].asInt(0) : 0;
        return Value(CampaignStore::instance().getRunInt(resolveCampaignNs(), args[0].asString(), fallback));
    });

    evaluator_.registerFunction("set_run_stat", [this, resolveCampaignNs](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 2 || !boundCtx_) return Value(false);
        if (boundCtx_->suppressWidgets) return Value(true);
        CampaignStore::instance().setRunInt(resolveCampaignNs(), args[0].asString(), args[1].asInt(0));
        return Value(true);
    });

    evaluator_.registerFunction("get_run_str", [this, resolveCampaignNs](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.empty() || !boundCtx_) return Value("");
        std::string fallback = args.size() >= 2 ? args[1].asString() : "";
        return Value(CampaignStore::instance().getRunStr(resolveCampaignNs(), args[0].asString(), fallback));
    });

    evaluator_.registerFunction("set_run_str", [this, resolveCampaignNs](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 2 || !boundCtx_) return Value(false);
        if (boundCtx_->suppressWidgets) return Value(true);
        CampaignStore::instance().setRunStr(resolveCampaignNs(), args[0].asString(), args[1].asString());
        return Value(true);
    });

    evaluator_.registerFunction("clear_run_stats", [this, resolveCampaignNs](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        if (!boundCtx_) return Value(false);
        if (boundCtx_->suppressWidgets) return Value(true);
        CampaignStore::instance().clearRun(resolveCampaignNs());
        return Value(true);
    });

    // --- Multi-Room Transitions, Atmosphere & Feedback Requests ---
    evaluator_.registerFunction("request_next_room", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (!boundCtx_ || !boundCtx_->pendingEngineRequests) return Value(false);
        if (boundCtx_->suppressWidgets) return Value(true);
        PendingEngineRequest req{};
        req.action = "next_room";
        if (!args.empty()) {
            double s = args[0].asNumber(0.0);
            if (s > 0.0) req.seed = static_cast<uint32_t>(s);
        }
        boundCtx_->pendingEngineRequests->push_back(std::move(req));
        return Value(true);
    });

    evaluator_.registerFunction("request_game", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.empty() || !boundCtx_ || !boundCtx_->pendingEngineRequests) return Value(false);
        if (boundCtx_->suppressWidgets) return Value(true);
        PendingEngineRequest req{};
        req.action = "switch_game";
        req.targetId = args[0].asString();
        if (args.size() >= 2) {
            double s = args[1].asNumber(0.0);
            if (s > 0.0) req.seed = static_cast<uint32_t>(s);
        }
        boundCtx_->pendingEngineRequests->push_back(std::move(req));
        return Value(true);
    });

    evaluator_.registerFunction("request_new_run", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (!boundCtx_ || !boundCtx_->pendingEngineRequests) return Value(false);
        if (boundCtx_->suppressWidgets) return Value(true);
        PendingEngineRequest req{};
        req.action = "new_run";
        if (!args.empty()) {
            double s = args[0].asNumber(0.0);
            if (s > 0.0) req.seed = static_cast<uint32_t>(s);
        }
        boundCtx_->pendingEngineRequests->push_back(std::move(req));
        return Value(true);
    });

    evaluator_.registerFunction("apply_preset", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.empty() || !boundCtx_ || !boundCtx_->pendingEngineRequests) return Value(false);
        if (boundCtx_->suppressWidgets) return Value(true);
        PendingEngineRequest req{};
        req.action = "apply_preset";
        req.targetId = args[0].asString();
        if (args.size() >= 2 && args[1].isString()) {
            req.label = args[1].asString();
        }
        boundCtx_->pendingEngineRequests->push_back(std::move(req));
        return Value(true);
    });

    evaluator_.registerFunction("show_toast", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.empty() || !boundCtx_ || !boundCtx_->pendingEngineRequests) return Value(false);
        if (boundCtx_->suppressWidgets) return Value(true);
        PendingEngineRequest req{};
        req.action = "toast";
        req.targetId = args[0].isString() ? args[0].asString() : args[0].toString();
        if (args.size() >= 2) {
            req.durationSec = std::clamp(static_cast<float>(args[1].asNumber(2.5)), 0.5f, 10.0f);
        }
        boundCtx_->pendingEngineRequests->push_back(std::move(req));
        return Value(true);
    });

    evaluator_.registerFunction("play_sound", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.empty() || !boundCtx_ || !boundCtx_->pendingEngineRequests) return Value(false);
        if (boundCtx_->suppressWidgets) return Value(true);
        PendingEngineRequest req{};
        req.action = "play_sound";
        req.targetId = args[0].asString();
        if (args.size() >= 2) {
            req.param = static_cast<float>(args[1].asNumber(1.0));
        }
        boundCtx_->pendingEngineRequests->push_back(std::move(req));
        return Value(true);
    });

    evaluator_.registerFunction("spawn_fx", [this](const std::vector<Value>& args, const std::map<std::string, Value>& kwargs) -> Value {
        if (args.size() < 2 || !boundCtx_ || !boundCtx_->pendingEngineRequests) return Value(false);
        if (boundCtx_->suppressWidgets || boundCtx_->isSolverSim) return Value(true);
        PendingEngineRequest req{};
        req.action = "spawn_fx";
        req.targetId = args[0].asString(); // "slash", "rise", "fly_element", "burst"
        if (args[1].isNumber()) {
            req.fxZone = args[1].asInt(-1);
        } else {
            req.label = args[1].asString(); // e.g. "stat_card"
        }
        if (auto it = kwargs.find("element"); it != kwargs.end()) {
            req.fxElement = it->second.asString();
        }
        if (auto it = kwargs.find("color"); it != kwargs.end()) {
            req.fxColor = it->second.asString();
        }
        if (auto it = kwargs.find("to"); it != kwargs.end()) {
            if (it->second.isNumber()) {
                req.fxToZone = it->second.asInt(-1);
            } else {
                req.fxTo = it->second.asString();
            }
        }
        if (auto it = kwargs.find("count"); it != kwargs.end()) {
            req.fxCount = std::clamp(it->second.asInt(6), 1, 24);
        }
        if (auto it = kwargs.find("duration"); it != kwargs.end()) {
            req.durationSec = std::clamp(static_cast<float>(it->second.asNumber(0.6)), 0.15f, 3.0f);
        } else {
            req.durationSec = 0.0f; // Use per-FX default duration
        }
        boundCtx_->pendingEngineRequests->push_back(std::move(req));
        return Value(true);
    });

    evaluator_.registerFunction("define_sfx", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 2 || !boundCtx_ || !boundCtx_->pendingEngineRequests) return Value(false);
        if (boundCtx_->suppressWidgets || boundCtx_->isSolverSim) return Value(true);
        PendingEngineRequest req{};
        req.action = "define_sfx";
        req.targetId = args[0].asString();
        if (args[1].isString()) {
            req.sfxJson = args[1].asString();
        } else if (args[1].isDict()) {
            std::string kv;
            for (const auto& [k, v] : args[1].asDict()) {
                if (!kv.empty()) kv.push_back(';');
                kv += k;
                kv.push_back('=');
                kv += v.isString() ? v.asString() : v.toString();
            }
            req.sfxJson = std::move(kv);
        } else {
            return Value(false);
        }
        boundCtx_->pendingEngineRequests->push_back(std::move(req));
        return Value(true);
    });

    evaluator_.registerFunction("play_sfx", [this](const std::vector<Value>& args, const std::map<std::string, Value>& kwargs) -> Value {
        if (args.empty() || !boundCtx_ || !boundCtx_->pendingEngineRequests) return Value(false);
        if (boundCtx_->suppressWidgets || boundCtx_->isSolverSim) return Value(true);
        PendingEngineRequest req{};
        req.action = "play_sfx";
        req.targetId = args[0].asString();
        req.param = 1.0f;    // pitch
        req.fxParam2 = 1.0f; // volume
        if (args.size() >= 2 && args[1].isNumber()) {
            req.param = static_cast<float>(args[1].asNumber(1.0));
        }
        if (auto it = kwargs.find("zone"); it != kwargs.end()) {
            req.fxZone = it->second.asInt(-1);
        }
        if (auto it = kwargs.find("pitch"); it != kwargs.end()) {
            req.param = static_cast<float>(it->second.asNumber(1.0));
        }
        if (auto it = kwargs.find("volume"); it != kwargs.end()) {
            req.fxParam2 = static_cast<float>(it->second.asNumber(1.0));
        }
        boundCtx_->pendingEngineRequests->push_back(std::move(req));
        return Value(true);
    });

    evaluator_.registerMemberFunction("audio", "play", [this](const std::vector<Value>& args, const std::map<std::string, Value>& kwargs) -> Value {
        if (args.empty() || !boundCtx_ || !boundCtx_->pendingEngineRequests) return Value(false);
        if (boundCtx_->suppressWidgets || boundCtx_->isSolverSim) return Value(true);
        PendingEngineRequest req{};
        req.action = "play_sfx";
        req.targetId = args[0].asString();
        req.param = 1.0f;
        req.fxParam2 = 0.85f;
        if (args.size() >= 2 && args[1].isNumber()) {
            req.param = static_cast<float>(args[1].asNumber(1.0));
        }
        if (auto it = kwargs.find("zone"); it != kwargs.end()) req.fxZone = it->second.asInt(-1);
        if (auto it = kwargs.find("pitch"); it != kwargs.end()) req.param = static_cast<float>(it->second.asNumber(1.0));
        if (auto it = kwargs.find("volume"); it != kwargs.end()) req.fxParam2 = std::clamp(static_cast<float>(it->second.asNumber(0.85)), 0.0f, 2.0f);
        boundCtx_->pendingEngineRequests->push_back(std::move(req));
        return Value(true);
    });

    evaluator_.registerMemberFunction("audio", "register_sound", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 2 || !boundCtx_ || !boundCtx_->pendingEngineRequests) return Value(false);
        if (boundCtx_->suppressWidgets || boundCtx_->isSolverSim) return Value(true);
        PendingEngineRequest req{};
        req.action = "register_sound";
        req.targetId = args[0].asString();
        if (args[1].isString()) {
            req.sfxJson = args[1].asString();
        } else if (args[1].isDict()) {
            const auto& d = args[1];
            if (d.hasKey("name")) req.label = d.get("name").asString();
            if (d.hasKey("description")) req.fxElement = d.get("description").asString();
            if (d.hasKey("remap")) {
                req.fxTo = d.get("remap").asString();
            } else if (d.hasKey("sfxr")) {
                if (d.get("sfxr").isString()) {
                    req.sfxJson = d.get("sfxr").asString();
                } else if (d.get("sfxr").isDict()) {
                    std::string kv;
                    for (const auto& [k, v] : d.get("sfxr").asDict()) {
                        if (!kv.empty()) kv.push_back(';');
                        kv += k;
                        kv.push_back('=');
                        kv += v.isString() ? v.asString() : v.toString();
                    }
                    req.sfxJson = std::move(kv);
                }
            } else {
                std::string kv;
                for (const auto& [k, v] : d.asDict()) {
                    if (k == "name" || k == "description" || k == "category") continue;
                    if (!kv.empty()) kv.push_back(';');
                    kv += k;
                    kv.push_back('=');
                    kv += v.isString() ? v.asString() : v.toString();
                }
                req.sfxJson = std::move(kv);
            }
        } else {
            return Value(false);
        }
        boundCtx_->pendingEngineRequests->push_back(std::move(req));
        return Value(true);
    });

    evaluator_.registerFunction("set_gobo_speed", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.empty() || !boundCtx_ || !boundCtx_->pendingEngineRequests) return Value(false);
        if (boundCtx_->suppressWidgets || boundCtx_->isSolverSim) return Value(true);
        PendingEngineRequest req{};
        req.action = "set_gobo_speed";
        req.param = std::clamp(static_cast<float>(args[0].asNumber(1.0)), -4.0f, 4.0f);
        req.durationSec = (args.size() >= 2) ? std::clamp(static_cast<float>(args[1].asNumber(1.5)), 0.0f, 15.0f) : 1.5f;
        boundCtx_->pendingEngineRequests->push_back(std::move(req));
        return Value(true);
    });

    evaluator_.registerFunction("set_gobo_biome", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.empty() || !boundCtx_ || !boundCtx_->pendingEngineRequests) return Value(false);
        if (boundCtx_->suppressWidgets || boundCtx_->isSolverSim) return Value(true);
        PendingEngineRequest req{};
        req.action = "set_gobo_biome";
        req.param = std::clamp(static_cast<float>(args[0].asNumber(0.0)), 0.0f, 2.0f);
        req.durationSec = (args.size() >= 2) ? std::clamp(static_cast<float>(args[1].asNumber(2.0)), 0.0f, 15.0f) : 2.0f;
        boundCtx_->pendingEngineRequests->push_back(std::move(req));
        return Value(true);
    });

    evaluator_.registerFunction("set_gobo_tunnel", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.empty() || !boundCtx_ || !boundCtx_->pendingEngineRequests) return Value(false);
        if (boundCtx_->suppressWidgets || boundCtx_->isSolverSim) return Value(true);
        PendingEngineRequest req{};
        req.action = "set_gobo_tunnel";
        req.param = std::clamp(static_cast<float>(args[0].asNumber(0.0)), 0.0f, 1.0f);
        req.durationSec = (args.size() >= 2) ? std::clamp(static_cast<float>(args[1].asNumber(1.0)), 0.0f, 15.0f) : 1.0f;
        boundCtx_->pendingEngineRequests->push_back(std::move(req));
        return Value(true);
    });

    evaluator_.registerFunction("set_ambience_layer", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 2 || !boundCtx_ || !boundCtx_->pendingEngineRequests) return Value(false);
        if (boundCtx_->suppressWidgets || boundCtx_->isSolverSim) return Value(true);
        PendingEngineRequest req{};
        req.action = "set_ambience_layer";
        if (args[0].isNumber()) {
            req.fxZone = args[0].asInt(-1);
        } else {
            req.targetId = args[0].asString();
        }
        req.param = std::clamp(static_cast<float>(args[1].asNumber(1.0)), 0.0f, 1.5f);
        req.durationSec = (args.size() >= 3) ? std::clamp(static_cast<float>(args[2].asNumber(1.2)), 0.0f, 15.0f) : 1.2f;
        boundCtx_->pendingEngineRequests->push_back(std::move(req));
        return Value(true);
    });

    evaluator_.registerFunction("set_ambience_tempo", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.empty() || !boundCtx_ || !boundCtx_->pendingEngineRequests) return Value(false);
        if (boundCtx_->suppressWidgets || boundCtx_->isSolverSim) return Value(true);
        PendingEngineRequest req{};
        req.action = "set_ambience_tempo";
        req.param = std::clamp(static_cast<float>(args[0].asNumber(1.0)), 0.0f, 3.0f);
        req.durationSec = (args.size() >= 2) ? std::clamp(static_cast<float>(args[1].asNumber(1.5)), 0.0f, 15.0f) : 1.5f;
        boundCtx_->pendingEngineRequests->push_back(std::move(req));
        return Value(true);
    });

    evaluator_.registerFunction("set_light_pos", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 2 || !boundCtx_ || !boundCtx_->pendingEngineRequests) return Value(false);
        if (boundCtx_->suppressWidgets || boundCtx_->isSolverSim) return Value(true);
        PendingEngineRequest req{};
        req.action = "set_light_pos";
        req.param = std::clamp(static_cast<float>(args[0].asNumber(0.5)), -0.4f, 1.4f);     // posX
        req.fxParam2 = std::clamp(static_cast<float>(args[1].asNumber(0.28)), -0.4f, 1.4f); // posY
        req.fxCount = (args.size() >= 3) ? std::clamp(args[2].asInt(480), 160, 700) : 480;  // height
        req.durationSec = (args.size() >= 4) ? std::clamp(static_cast<float>(args[3].asNumber(2.0)), 0.0f, 15.0f) : 2.0f;
        boundCtx_->pendingEngineRequests->push_back(std::move(req));
        return Value(true);
    });

    evaluator_.registerFunction("set_scene_darkness", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.empty() || !boundCtx_ || !boundCtx_->pendingEngineRequests) return Value(false);
        if (boundCtx_->suppressWidgets || boundCtx_->isSolverSim) return Value(true);
        PendingEngineRequest req{};
        req.action = "set_scene_darkness";
        req.param = std::clamp(static_cast<float>(args[0].asNumber(0.20)), 0.0f, 0.85f);
        req.durationSec = (args.size() >= 2) ? std::clamp(static_cast<float>(args[1].asNumber(2.0)), 0.0f, 15.0f) : 2.0f;
        boundCtx_->pendingEngineRequests->push_back(std::move(req));
        return Value(true);
    });

    evaluator_.registerFunction("set_accent_lights", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.empty() || !boundCtx_ || !boundCtx_->pendingEngineRequests) return Value(false);
        if (boundCtx_->suppressWidgets || boundCtx_->isSolverSim) return Value(true);
        PendingEngineRequest req{};
        req.action = "set_accent_lights";
        if (args[0].isList()) {
            for (const auto& item : args[0].asList()) {
                if (req.accentLights.size() >= eatsbits::ui::kMaxAccentLights) break;
                AccentLightDef def{};
                if (parseAccentLightFromValue(item, def)) {
                    req.accentLights.push_back(std::move(def));
                }
            }
        } else if (args[0].isDict()) {
            AccentLightDef def{};
            if (parseAccentLightFromValue(args[0], def)) {
                req.accentLights.push_back(std::move(def));
            }
        }
        boundCtx_->pendingEngineRequests->push_back(std::move(req));
        return Value(true);
    });

    evaluator_.registerFunction("clear_accent_lights", [this](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        if (!boundCtx_ || !boundCtx_->pendingEngineRequests) return Value(false);
        if (boundCtx_->suppressWidgets || boundCtx_->isSolverSim) return Value(true);
        PendingEngineRequest req{};
        req.action = "clear_accent_lights";
        boundCtx_->pendingEngineRequests->push_back(std::move(req));
        return Value(true);
    });

    evaluator_.registerFunction("set_light_motion", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.empty() || !boundCtx_ || !boundCtx_->pendingEngineRequests) return Value(false);
        if (boundCtx_->suppressWidgets || boundCtx_->isSolverSim) return Value(true);
        PendingEngineRequest req{};
        req.action = "set_light_motion";
        req.keyMotion = parseLightMotionFromValue(args[0]);
        boundCtx_->pendingEngineRequests->push_back(std::move(req));
        return Value(true);
    });

    evaluator_.registerFunction("set_light_modulation", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.empty() || !boundCtx_ || !boundCtx_->pendingEngineRequests) return Value(false);
        if (boundCtx_->suppressWidgets || boundCtx_->isSolverSim) return Value(true);
        PendingEngineRequest req{};
        req.action = "set_light_modulation";
        req.keyModulation = parseLightModulationFromValue(args[0]);
        boundCtx_->pendingEngineRequests->push_back(std::move(req));
        return Value(true);
    });

    // --- Spatial Adjacency Queries (Dungeon Hazards & Adjacency Solitaire) ---
    evaluator_.registerFunction("get_card_pos", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 2 || !boundCtx_ || !boundCtx_->piles) return Value(std::vector<Value>{Value(0.0), Value(0.0)});
        int z = args[0].asInt(-1);
        int i = args[1].asInt(-1);
        if (!validCard(boundCtx_, z, i)) return Value(std::vector<Value>{Value(0.0), Value(0.0)});
        const Card& c = (*boundCtx_->piles)[static_cast<size_t>(z)].cards[static_cast<size_t>(i)];
        return Value(std::vector<Value>{
            Value(static_cast<double>(c.targetX + boundCtx_->cardW * 0.5f)),
            Value(static_cast<double>(c.targetY + boundCtx_->cardH * 0.5f))
        });
    });

    evaluator_.registerFunction("cards_adjacent", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 4 || !boundCtx_ || !boundCtx_->piles) return Value(false);
        int z1 = args[0].asInt(-1);
        int i1 = args[1].asInt(-1);
        int z2 = args[2].asInt(-1);
        int i2 = args[3].asInt(-1);
        if (!validCard(boundCtx_, z1, i1) || !validCard(boundCtx_, z2, i2)) return Value(false);
        if (z1 == z2 && i1 == i2) return Value(false);
        const float maxCwDist = (args.size() >= 5) ? static_cast<float>(args[4].asNumber(1.6)) : 1.6f;
        const float cw = std::max(1.0f, boundCtx_->cardW);
        const Card& c1 = (*boundCtx_->piles)[static_cast<size_t>(z1)].cards[static_cast<size_t>(i1)];
        const Card& c2 = (*boundCtx_->piles)[static_cast<size_t>(z2)].cards[static_cast<size_t>(i2)];
        const float dx = (c1.targetX - c2.targetX) / cw;
        const float dy = (c1.targetY - c2.targetY) / cw;
        return Value((dx * dx + dy * dy) <= (maxCwDist * maxCwDist));
    });

    evaluator_.registerFunction("is_layout_filter_active", [this](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        return Value(boundCtx_ ? boundCtx_->layoutFilterActive : false);
    });

    evaluator_.registerFunction("get_layout_filter_counts", [this](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        std::vector<Value> out;
        out.push_back(Value(boundCtx_ ? static_cast<int>(boundCtx_->enabledLayoutCount) : 0));
        out.push_back(Value(boundCtx_ ? static_cast<int>(boundCtx_->totalLayoutCount) : 0));
        return Value(std::move(out));
    });

    evaluator_.registerFunction("seed_hash", [statelessMix](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        uint32_t s = (args.size() >= 1) ? static_cast<uint32_t>(std::max(0.0, args[0].asNumber(2026.0))) : kDefaultSeed;
        uint32_t idx = (args.size() >= 2) ? static_cast<uint32_t>(args[1].asInt(0)) : 0u;
        return Value(static_cast<int>(statelessMix(s, idx) & 0x7FFFFFFFu));
    });

    evaluator_.registerFunction("seed_float", [statelessMix](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        uint32_t s = (args.size() >= 1) ? static_cast<uint32_t>(std::max(0.0, args[0].asNumber(2026.0))) : kDefaultSeed;
        uint32_t idx = (args.size() >= 2) ? static_cast<uint32_t>(args[1].asInt(0)) : 0u;
        uint32_t h = statelessMix(s, idx);
        return Value(static_cast<double>(h & 0x00FFFFFFu) / 16777216.0);
    });

    evaluator_.registerFunction("seed_int", [statelessMix](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 4) return Value(0);
        uint32_t s = static_cast<uint32_t>(std::max(0.0, args[0].asNumber(2026.0)));
        uint32_t idx = static_cast<uint32_t>(args[1].asInt(0));
        int64_t lo = args[2].asInt(0);
        int64_t hi = args[3].asInt(0);
        if (hi < lo) std::swap(lo, hi);
        uint64_t span = static_cast<uint64_t>(hi - lo) + 1ULL;
        return Value(static_cast<int>(lo + static_cast<int64_t>(static_cast<uint64_t>(statelessMix(s, idx)) % span)));
    });

    evaluator_.registerFunction("check_obb_overlap", [](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 8) return Value(false);
        constexpr float kDegToRad = 3.14159265358979323846f / 180.0f;
        float ax = static_cast<float>(args[0].asNumber(0.0));
        float ay = static_cast<float>(args[1].asNumber(0.0));
        float aRad = static_cast<float>(args[2].asNumber(0.0)) * kDegToRad;
        float bx = static_cast<float>(args[3].asNumber(0.0));
        float by = static_cast<float>(args[4].asNumber(0.0));
        float bRad = static_cast<float>(args[5].asNumber(0.0)) * kDegToRad;
        float w = static_cast<float>(args[6].asNumber(1.0));
        float h = static_cast<float>(args[7].asNumber(1.4));
        float inset = (args.size() >= 9) ? static_cast<float>(args[8].asNumber(0.0)) : 0.0f;
        return Value(cardsOverlapOBB(ax, ay, aRad, bx, by, bRad, w, h, inset));
    });

    evaluator_.registerFunction("config_tableaus", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.empty() || !boundCtx_ || !boundCtx_->gameDef) return Value(false);
        int count = std::clamp(args[0].asInt(1), 1, 104);
        int perTab = (args.size() >= 2) ? std::clamp(args[1].asInt(1), 0, 52) : 1;
        int extraEmpty = (args.size() >= 3) ? std::clamp(args[2].asInt(0), 0, 16) : 0;
        int total = std::min(104, count + extraEmpty);
        boundCtx_->gameDef->tableaus = static_cast<uint8_t>(total);
        boundCtx_->gameDef->tableauDealCounts.assign(static_cast<size_t>(count), static_cast<uint8_t>(perTab));
        for (int e = 0; e < total - count; ++e) {
            boundCtx_->gameDef->tableauDealCounts.push_back(0);
        }
        return Value(true);
    });

    evaluator_.registerFunction("config_deal_counts", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.empty() || !args[0].isList() || !boundCtx_ || !boundCtx_->gameDef) return Value(false);
        boundCtx_->gameDef->tableauDealCounts.clear();
        for (const auto& v : args[0].asList()) {
            boundCtx_->gameDef->tableauDealCounts.push_back(static_cast<uint8_t>(std::clamp(v.asInt(1), 0, 52)));
        }
        boundCtx_->gameDef->tableaus = static_cast<uint8_t>(std::min<size_t>(104, boundCtx_->gameDef->tableauDealCounts.size()));
        return Value(true);
    });

    evaluator_.registerFunction("config_deck", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 2 || !boundCtx_ || !boundCtx_->gameDef) return Value(false);
        boundCtx_->gameDef->decks = static_cast<uint8_t>(std::clamp(args[0].asInt(1), 1, 4));
        boundCtx_->gameDef->suitCount = static_cast<uint8_t>(std::clamp(args[1].asInt(4), 1, 4));
        boundCtx_->gameDef->excludeRanks.clear();
        if (args.size() >= 3 && args[2].isList()) {
            for (const auto& v : args[2].asList()) {
                int r = v.asInt(0);
                if (r >= 1 && r <= 13) {
                    boundCtx_->gameDef->excludeRanks.push_back(static_cast<uint8_t>(r));
                }
            }
        }
        return Value(true);
    });

    evaluator_.registerFunction("config_all_face_up", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.empty() || !boundCtx_ || !boundCtx_->gameDef) return Value(false);
        boundCtx_->gameDef->tableauAllFaceUp = args[0].asBoolean(false);
        return Value(true);
    });

    // --- Card-Unit Procedural Layout Builder (Curves + Motifs + Symmetry + Auto-Fit) ---
    evaluator_.registerFunction("layout_begin", [this](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        layoutSlots_.clear();
        layoutNonOccluding_ = false;
        return Value(true);
    });

    evaluator_.registerFunction("layout_add", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 2) return Value(false);
        LayoutSlot s{};
        s.ux = static_cast<float>(args[0].asNumber(0.0));
        s.uy = static_cast<float>(args[1].asNumber(0.0));
        s.deg = (args.size() >= 3) ? static_cast<float>(args[2].asNumber(0.0)) : 0.0f;
        s.z = (args.size() >= 4) ? static_cast<int32_t>(args[3].asInt(static_cast<int>(layoutSlots_.size()))) : static_cast<int32_t>(layoutSlots_.size());
        layoutSlots_.push_back(s);
        return Value(static_cast<int>(layoutSlots_.size()));
    });

    evaluator_.registerFunction("layout_mirror_x", [this](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        const size_t n = layoutSlots_.size();
        for (size_t i = 0; i < n; ++i) {
            const auto& s = layoutSlots_[i];
            if (std::abs(s.ux) > 0.05f) {
                layoutSlots_.push_back(LayoutSlot{-s.ux, s.uy, -s.deg, s.z});
            }
        }
        return Value(static_cast<int>(layoutSlots_.size()));
    });

    evaluator_.registerFunction("layout_mirror_y", [this](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        const size_t n = layoutSlots_.size();
        for (size_t i = 0; i < n; ++i) {
            const auto& s = layoutSlots_[i];
            if (std::abs(s.uy) > 0.05f) {
                layoutSlots_.push_back(LayoutSlot{s.ux, -s.uy, -s.deg, s.z});
            }
        }
        return Value(static_cast<int>(layoutSlots_.size()));
    });

    evaluator_.registerFunction("layout_mirror_xy", [this](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        const size_t n1 = layoutSlots_.size();
        for (size_t i = 0; i < n1; ++i) {
            const auto& s = layoutSlots_[i];
            if (std::abs(s.ux) > 0.05f) {
                layoutSlots_.push_back(LayoutSlot{-s.ux, s.uy, -s.deg, s.z});
            }
        }
        const size_t n2 = layoutSlots_.size();
        for (size_t i = 0; i < n2; ++i) {
            const auto& s = layoutSlots_[i];
            if (std::abs(s.uy) > 0.05f) {
                layoutSlots_.push_back(LayoutSlot{s.ux, -s.uy, -s.deg, s.z});
            }
        }
        return Value(static_cast<int>(layoutSlots_.size()));
    });

    evaluator_.registerFunction("layout_rotate_n", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        const int copies = std::clamp(args.empty() ? 4 : args[0].asInt(4), 2, 16);
        const auto base = layoutSlots_;
        layoutSlots_.clear();
        constexpr float kDegToRad = 3.14159265358979323846f / 180.0f;
        for (int k = 0; k < copies; ++k) {
            const float stepDeg = static_cast<float>(k) * (360.0f / static_cast<float>(copies));
            const float rad = stepDeg * kDegToRad;
            const float ca = std::cos(rad);
            const float sa = std::sin(rad);
            for (const auto& s : base) {
                const float rx = s.ux * ca - s.uy * sa;
                const float ry = s.ux * sa + s.uy * ca;
                layoutSlots_.push_back(LayoutSlot{rx, ry, s.deg + stepDeg, s.z});
            }
        }
        return Value(static_cast<int>(layoutSlots_.size()));
    });

    evaluator_.registerFunction("layout_prune_overlaps", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        constexpr float kDegToRad = 3.14159265358979323846f / 180.0f;
        constexpr float kAspect = 1.40f;
        const float pad = args.empty() ? 0.06f : static_cast<float>(args[0].asNumber(0.06));
        const bool enforceEven = (args.size() >= 2) ? args[1].asBoolean(true) : true;
        std::vector<LayoutSlot> kept;
        kept.reserve(layoutSlots_.size());
        for (const auto& cand : layoutSlots_) {
            bool hit = false;
            const float ax = cand.ux - 0.5f;
            const float ay = cand.uy - 0.5f * kAspect;
            const float aRad = cand.deg * kDegToRad;
            for (const auto& ex : kept) {
                const float bx = ex.ux - 0.5f;
                const float by = ex.uy - 0.5f * kAspect;
                const float bRad = ex.deg * kDegToRad;
                // Negative inset expands the OBB by |pad| for guaranteed visual breathing room
                if (cardsOverlapOBB(ax, ay, aRad, bx, by, bRad, 1.0f, kAspect, -pad)) {
                    hit = true;
                    break;
                }
            }
            if (!hit) {
                kept.push_back(cand);
            }
        }
        if (enforceEven && (kept.size() % 2 != 0) && !kept.empty()) {
            kept.pop_back();
        }
        layoutSlots_ = std::move(kept);
        return Value(static_cast<int>(layoutSlots_.size()));
    });

    evaluator_.registerFunction("layout_trim_to", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.empty()) return Value(static_cast<int>(layoutSlots_.size()));
        const size_t maxN = static_cast<size_t>(std::max(0, args[0].asInt(0)));
        if (layoutSlots_.size() > maxN) {
            layoutSlots_.resize(maxN);
        }
        return Value(static_cast<int>(layoutSlots_.size()));
    });

    evaluator_.registerFunction("layout_count", [this](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        return Value(static_cast<int>(layoutSlots_.size()));
    });

    // --- Open Card Layout Format (`card-layout/1`) EatScript Bridge ---
    auto resolveCardLayoutPath = [](const std::string& rawPath) -> std::string {
#if !defined(__EMSCRIPTEN__)
        namespace fs = std::filesystem;
        auto tryCandidate = [](const fs::path& p) -> std::string {
            try {
                if (fs::exists(p) && fs::is_regular_file(p)) return p.string();
            } catch (...) {}
            return {};
        };
        if (auto found = tryCandidate(fs::path(rawPath)); !found.empty()) return found;
        const std::vector<fs::path> searchRoots = {
            fs::path("assets") / "layouts",
            fs::path(getSavedCardLayoutsDir())
        };
        for (const auto& root : searchRoots) {
            if (auto found = tryCandidate(root / rawPath); !found.empty()) return found;
            if (auto found = tryCandidate(root / (rawPath + ".sollayout.json")); !found.empty()) return found;
            if (auto found = tryCandidate(root / (rawPath + ".json")); !found.empty()) return found;
        }
#endif
        return rawPath;
    };

    auto applyCardLayoutDocToSlots = [this](const CardLayoutDoc& doc, const std::string& roleFilter) -> int {
        layoutSlots_.clear();
        layoutNonOccluding_ = false;
        layoutSlots_.reserve(doc.piles.size());
        for (const auto& p : doc.piles) {
            if (!roleFilter.empty() && p.role != roleFilter) continue;
            LayoutSlot s{};
            s.ux = p.x;
            s.uy = p.y;
            s.deg = p.rot;
            s.z = p.z;
            layoutSlots_.push_back(s);
        }
        return static_cast<int>(layoutSlots_.size());
    };

    auto extractDealCountsFromDoc = [](const CardLayoutDoc& doc, const std::string& roleFilter) -> Value {
        std::vector<Value> out;
        out.reserve(doc.piles.size());
        for (const auto& p : doc.piles) {
            if (!roleFilter.empty() && p.role != roleFilter) continue;
            int count = 1;
            if (p.hasCards) count = static_cast<int>(p.cards.size());
            else if (p.hasDeal) count = std::max(0, p.deal.count);
            out.push_back(Value(count));
        }
        return Value(std::move(out));
    };

    evaluator_.registerFunction("layout_load_json", [applyCardLayoutDocToSlots](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.empty()) return Value(0);
        const std::string jsonStr = args[0].asString();
        const std::string roleFilter = (args.size() >= 2) ? args[1].asString() : "";
        CardLayoutDoc doc{};
        if (!parseCardLayoutJson(jsonStr, doc)) return Value(0);
        return Value(applyCardLayoutDocToSlots(doc, roleFilter));
    });

    evaluator_.registerFunction("layout_load_file", [resolveCardLayoutPath, applyCardLayoutDocToSlots](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.empty()) return Value(0);
        const std::string path = resolveCardLayoutPath(args[0].asString());
        const std::string roleFilter = (args.size() >= 2) ? args[1].asString() : "";
        CardLayoutDoc doc{};
        if (!loadCardLayoutFromFile(path, doc)) return Value(0);
        return Value(applyCardLayoutDocToSlots(doc, roleFilter));
    });

    evaluator_.registerFunction("layout_deal_counts_from_json", [extractDealCountsFromDoc](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.empty()) return Value(std::vector<Value>{});
        const std::string jsonStr = args[0].asString();
        const std::string roleFilter = (args.size() >= 2) ? args[1].asString() : "";
        CardLayoutDoc doc{};
        if (!parseCardLayoutJson(jsonStr, doc)) return Value(std::vector<Value>{});
        return extractDealCountsFromDoc(doc, roleFilter);
    });

    evaluator_.registerFunction("layout_deal_counts_from_file", [resolveCardLayoutPath, extractDealCountsFromDoc](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.empty()) return Value(std::vector<Value>{});
        const std::string path = resolveCardLayoutPath(args[0].asString());
        const std::string roleFilter = (args.size() >= 2) ? args[1].asString() : "";
        CardLayoutDoc doc{};
        if (!loadCardLayoutFromFile(path, doc)) return Value(std::vector<Value>{});
        return extractDealCountsFromDoc(doc, roleFilter);
    });

    evaluator_.registerFunction("deal_solvable_pairs", [this, statelessMix](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 2 || !boundCtx_ || !boundCtx_->piles) return Value(false);
        const int firstZ = std::max(0, args[0].asInt(1));
        const int lastZ = std::min(static_cast<int>(boundCtx_->piles->size()) - 1, args[1].asInt(0));
        const bool matchColor = (args.size() >= 3) ? args[2].asBoolean(false) : false;
        if (lastZ <= firstZ) return Value(false);

        auto isRedSuit = [](Suit s) noexcept -> bool {
            return s == Suit::Hearts || s == Suit::Diamonds;
        };

        auto& piles = *boundCtx_->piles;
        std::vector<size_t> activeZones;
        std::vector<Card> pool;
        for (int z = firstZ; z <= lastZ; ++z) {
            if (!piles[static_cast<size_t>(z)].cards.empty()) {
                activeZones.push_back(static_cast<size_t>(z));
                pool.push_back(piles[static_cast<size_t>(z)].cards[0]);
            }
        }
        const size_t n = activeZones.size();
        if (n < 2 || (n % 2) != 0) return Value(false);

        // Group pool cards into exact matching pairs (by rank, or rank + color for 26 unique 52-card pairs)
        std::vector<std::pair<Card, Card>> pairs;
        pairs.reserve(n / 2);
        std::vector<bool> used(n, false);
        for (size_t i = 0; i < n; ++i) {
            if (used[i]) continue;
            for (size_t j = i + 1; j < n; ++j) {
                if (!used[j] && pool[i].rank == pool[j].rank &&
                    (!matchColor || isRedSuit(pool[i].suit) == isRedSuit(pool[j].suit))) {
                    used[i] = true;
                    used[j] = true;
                    pairs.push_back({pool[i], pool[j]});
                    break;
                }
            }
        }
        if (pairs.size() * 2 != n) return Value(false);

        // Shuffle pairs deterministically using the deal seed
        uint32_t localRng = boundCtx_->seed ^ 0xA511E9B3u;
        if (localRng == 0u) localRng = 0x9E3779B9u;
        for (size_t i = pairs.size() - 1; i > 0; --i) {
            uint32_t r = statelessMix(localRng, static_cast<uint32_t>(i));
            std::swap(pairs[i], pairs[r % (i + 1)]);
        }

        // Precompute OBB blocking adjacency between active zones
        std::vector<std::vector<size_t>> blockers(n);
        std::vector<std::vector<size_t>> blocksUnder(n);
        if (boundCtx_->canonicalBlockers && !boundCtx_->canonicalBlockers->empty()) {
            const auto& cb = *boundCtx_->canonicalBlockers;
            for (size_t i = 0; i < n; ++i) {
                const size_t zi = activeZones[i];
                if (zi >= cb.size()) continue;
                for (uint16_t blockerZone : cb[zi]) {
                    for (size_t j = 0; j < n; ++j) {
                        if (j != i && activeZones[j] == blockerZone) {
                            blockers[i].push_back(j);
                            blocksUnder[j].push_back(i);
                            break;
                        }
                    }
                }
            }
        } else {
            for (size_t i = 0; i < n; ++i) {
                for (size_t j = 0; j < n; ++j) {
                    if (i == j) continue;
                    if (ScriptRuleEngine::isCardBlockedByPile(piles, activeZones[i], 0, activeZones[j],
                                                              boundCtx_->cardW, boundCtx_->cardH)) {
                        blockers[i].push_back(j);
                        blocksUnder[j].push_back(i);
                    }
                }
            }
        }

        // Compute longest remaining downward chain depth beneath each card so peeling always
        // dismantles tall stacks before isolated bottom cards (preventing 1-card bottlenecks).
        std::vector<size_t> orderByZ(n);
        for (size_t i = 0; i < n; ++i) orderByZ[i] = i;
        std::sort(orderByZ.begin(), orderByZ.end(), [&](size_t a, size_t b) {
            return piles[activeZones[a]].zIndex < piles[activeZones[b]].zIndex;
        });
        std::vector<int> chainDepth(n, 0);
        for (size_t idx : orderByZ) {
            int maxChild = 0;
            for (size_t under : blocksUnder[idx]) {
                maxChild = std::max(maxChild, chainDepth[under] + 1);
            }
            chainDepth[idx] = maxChild;
        }

        // Reverse-play constructive peeling: repeatedly pick 2 currently unblocked slots
        // and assign them a matching pair -> 100% mathematically guaranteed solvable!
        std::vector<Card> assigned(n);
        bool solvedCleanly = false;
        for (int attempt = 0; attempt < 4 && !solvedCleanly; ++attempt) {
            std::vector<bool> peeled(n, false);
            uint32_t stepMix = 100u + static_cast<uint32_t>(attempt) * 997u;
            bool hitFallback = false;

            for (size_t pIdx = 0; pIdx < pairs.size(); ++pIdx) {
                std::vector<size_t> freeSlots;
                freeSlots.reserve(n);
                for (size_t i = 0; i < n; ++i) {
                    if (peeled[i]) continue;
                    bool blocked = false;
                    for (size_t b : blockers[i]) {
                        if (!peeled[b]) {
                            blocked = true;
                            break;
                        }
                    }
                    if (!blocked) {
                        freeSlots.push_back(i);
                    }
                }

                // Fallback if a custom map has < 2 unblocked slots: pick highest-zIndex remaining
                if (freeSlots.size() < 2) {
                    hitFallback = true;
                    freeSlots.clear();
                    for (size_t i = 0; i < n; ++i) {
                        if (!peeled[i]) freeSlots.push_back(i);
                    }
                    std::sort(freeSlots.begin(), freeSlots.end(), [&](size_t a, size_t b) {
                        return piles[activeZones[a]].zIndex > piles[activeZones[b]].zIndex;
                    });
                    if (freeSlots.size() > 2) freeSlots.resize(2);
                }
                if (freeSlots.size() < 2) return Value(false);

                // Prefer cards sitting atop the deepest remaining stacks so the peel frontier
                // always widens and never starves down to a 2-card vertical stack at the end
                std::sort(freeSlots.begin(), freeSlots.end(), [&](size_t a, size_t b) {
                    if (chainDepth[a] != chainDepth[b]) {
                        return chainDepth[a] > chainDepth[b];
                    }
                    if (piles[activeZones[a]].zIndex != piles[activeZones[b]].zIndex) {
                        return piles[activeZones[a]].zIndex > piles[activeZones[b]].zIndex;
                    }
                    return a < b;
                });
                const bool strictDeepest = (attempt >= 2) || (pIdx + 6 >= pairs.size());
                const size_t topPool1 = strictDeepest
                    ? 1u
                    : std::min<size_t>(freeSlots.size(), std::max<size_t>(3u, freeSlots.size() / 2u));
                const size_t pick1Idx = (topPool1 <= 1u) ? 0u : (statelessMix(localRng, stepMix++) % topPool1);
                const size_t s1 = freeSlots[pick1Idx];
                freeSlots.erase(freeSlots.begin() + static_cast<ptrdiff_t>(pick1Idx));

                const size_t topPool2 = strictDeepest
                    ? 1u
                    : std::min<size_t>(freeSlots.size(), std::max<size_t>(3u, freeSlots.size() / 2u));
                const size_t pick2Idx = (topPool2 <= 1u) ? 0u : (statelessMix(localRng, stepMix++) % topPool2);
                const size_t s2 = freeSlots[pick2Idx];

                peeled[s1] = true;
                peeled[s2] = true;
                assigned[s1] = pairs[pIdx].first;
                assigned[s2] = pairs[pIdx].second;
            }
            if (!hitFallback) {
                solvedCleanly = true;
            }
        }

        // Write the guaranteed-solvable assignment back to the board piles (preserving each card's faceUp state!)
        for (size_t i = 0; i < n; ++i) {
            auto& c = piles[activeZones[i]].cards[0];
            c.id = assigned[i].id;
            c.suit = assigned[i].suit;
            c.rank = assigned[i].rank;
        }
        return Value(true);
    });

    evaluator_.registerFunction("deal_solvable_chain", [this, statelessMix](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 5 || !boundCtx_ || !boundCtx_->piles) return Value(false);
        const int firstZ = std::max(0, args[0].asInt(1));
        const int lastZ = std::min(static_cast<int>(boundCtx_->piles->size()) - 1, args[1].asInt(0));
        const int stockZ = args[2].asInt(-1);
        const int foundZ = args[3].asInt(-1);
        const std::string ruleMode = args[4].asString();
        const int maxRun = std::max(2, args.size() >= 6 ? args[5].asInt(5) : 5);
        if (lastZ < firstZ) return Value(false);

        auto& piles = *boundCtx_->piles;
        std::vector<size_t> activeZones;
        std::vector<bool> origFaceUp;
        std::vector<Card> pool;
        pool.reserve(56);

        if (foundZ >= 0 && static_cast<size_t>(foundZ) < piles.size()) {
            for (const auto& c : piles[static_cast<size_t>(foundZ)].cards) {
                pool.push_back(c);
            }
        }
        for (int z = firstZ; z <= lastZ; ++z) {
            if (!piles[static_cast<size_t>(z)].cards.empty()) {
                activeZones.push_back(static_cast<size_t>(z));
                origFaceUp.push_back(piles[static_cast<size_t>(z)].cards[0].faceUp);
                pool.push_back(piles[static_cast<size_t>(z)].cards[0]);
            }
        }
        if (stockZ >= 0 && static_cast<size_t>(stockZ) < piles.size()) {
            for (const auto& c : piles[static_cast<size_t>(stockZ)].cards) {
                pool.push_back(c);
            }
        }

        const size_t n = activeZones.size();
        if (n == 0 || pool.size() < n) return Value(false);

        // Deterministic shuffle of the real card pool
        uint32_t localRng = boundCtx_->seed ^ 0x5F3759DFu;
        if (localRng == 0u) localRng = 0x9E3779B9u;
        for (size_t i = pool.size() - 1; i > 0; --i) {
            uint32_t r = statelessMix(localRng, static_cast<uint32_t>(i));
            std::swap(pool[i], pool[r % (i + 1)]);
        }

        // Precompute exact 2D SAT OBB blocking adjacency between active tableau zones
        std::vector<std::vector<size_t>> blockers(n);
        for (size_t i = 0; i < n; ++i) {
            for (size_t j = 0; j < n; ++j) {
                if (i == j) continue;
                if (ScriptRuleEngine::isCardBlockedByPile(piles, activeZones[i], 0, activeZones[j],
                                                          boundCtx_->cardW, boundCtx_->cardH)) {
                    blockers[i].push_back(j);
                }
            }
        }

        uint32_t stepMix = 211u;

        // --- Sum-to-13 constructive peeling (Kings clear solo, pairs sum to 13) ---
        if (ruleMode == "sum13") {
            std::vector<bool> peeled(n, false);
            std::vector<Card> assigned(n);
            std::vector<Card> stockPriority;
            size_t peeledCount = 0;

            auto takeKing = [&](Card& out) -> bool {
                for (size_t i = 0; i < pool.size(); ++i) {
                    if (static_cast<int>(pool[i].rank) == 13) {
                        out = pool[i];
                        pool.erase(pool.begin() + static_cast<ptrdiff_t>(i));
                        return true;
                    }
                }
                return false;
            };
            auto takeSum13Pair = [&](Card& a, Card& b) -> bool {
                for (size_t i = 0; i < pool.size(); ++i) {
                    int r1 = static_cast<int>(pool[i].rank);
                    if (r1 >= 13) continue;
                    int need = 13 - r1;
                    for (size_t j = i + 1; j < pool.size(); ++j) {
                        if (static_cast<int>(pool[j].rank) == need) {
                            a = pool[i];
                            b = pool[j];
                            pool.erase(pool.begin() + static_cast<ptrdiff_t>(j));
                            pool.erase(pool.begin() + static_cast<ptrdiff_t>(i));
                            return true;
                        }
                    }
                }
                return false;
            };

            while (peeledCount < n) {
                std::vector<size_t> freeSlots;
                for (size_t i = 0; i < n; ++i) {
                    if (peeled[i]) continue;
                    bool blocked = false;
                    for (size_t b : blockers[i]) {
                        if (!peeled[b]) { blocked = true; break; }
                    }
                    if (!blocked) freeSlots.push_back(i);
                }
                if (freeSlots.empty()) {
                    for (size_t i = 0; i < n; ++i) if (!peeled[i]) freeSlots.push_back(i);
                }
                std::sort(freeSlots.begin(), freeSlots.end(), [&](size_t a, size_t b) {
                    if (piles[activeZones[a]].zIndex != piles[activeZones[b]].zIndex)
                        return piles[activeZones[a]].zIndex > piles[activeZones[b]].zIndex;
                    return a < b;
                });

                const bool tryKing = (freeSlots.size() == 1) || ((statelessMix(localRng, stepMix++) % 5u) == 0u);
                Card kCard{};
                if (tryKing && takeKing(kCard)) {
                    const size_t topPool = std::min<size_t>(freeSlots.size(), std::max<size_t>(4u, freeSlots.size() / 2u));
                    const size_t s1 = freeSlots[statelessMix(localRng, stepMix++) % topPool];
                    peeled[s1] = true;
                    assigned[s1] = kCard;
                    ++peeledCount;
                    continue;
                }

                Card pA{}, pB{};
                if (freeSlots.size() >= 2 && takeSum13Pair(pA, pB)) {
                    const size_t topPool1 = std::min<size_t>(freeSlots.size(), std::max<size_t>(4u, freeSlots.size() / 2u));
                    const size_t idx1 = statelessMix(localRng, stepMix++) % topPool1;
                    const size_t s1 = freeSlots[idx1];
                    freeSlots.erase(freeSlots.begin() + static_cast<ptrdiff_t>(idx1));
                    const size_t topPool2 = std::min<size_t>(freeSlots.size(), std::max<size_t>(4u, freeSlots.size() / 2u));
                    const size_t s2 = freeSlots[statelessMix(localRng, stepMix++) % topPool2];
                    peeled[s1] = true;
                    peeled[s2] = true;
                    assigned[s1] = pA;
                    assigned[s2] = pB;
                    peeledCount += 2;
                    continue;
                }

                // Single-slot fallback: assign a card and place its complement near the top of Stock
                if (pool.empty()) {
                    if (!stockPriority.empty()) {
                        pool.push_back(stockPriority.back());
                        stockPriority.pop_back();
                    } else {
                        break;
                    }
                }
                const size_t s1 = freeSlots[0];
                Card single = pool.back();
                pool.pop_back();
                peeled[s1] = true;
                assigned[s1] = single;
                ++peeledCount;
                int need = 13 - static_cast<int>(single.rank);
                if (need >= 1 && need <= 12) {
                    for (size_t i = 0; i < pool.size(); ++i) {
                        if (static_cast<int>(pool[i].rank) == need) {
                            stockPriority.push_back(pool[i]);
                            pool.erase(pool.begin() + static_cast<ptrdiff_t>(i));
                            break;
                        }
                    }
                }
            }

            for (size_t i = 0; i < n; ++i) {
                auto& c = piles[activeZones[i]].cards[0];
                c.id = assigned[i].id;
                c.suit = assigned[i].suit;
                c.rank = assigned[i].rank;
                c.faceUp = origFaceUp[i];
            }
            if (foundZ >= 0 && static_cast<size_t>(foundZ) < piles.size()) {
                piles[static_cast<size_t>(foundZ)].cards.clear();
            }
            if (stockZ >= 0 && static_cast<size_t>(stockZ) < piles.size()) {
                auto& sc = piles[static_cast<size_t>(stockZ)].cards;
                sc.clear();
                for (auto c : pool) { c.faceUp = false; sc.push_back(c); }
                for (auto it = stockPriority.rbegin(); it != stockPriority.rend(); ++it) {
                    Card c = *it;
                    c.faceUp = false;
                    sc.push_back(c);
                }
            }
            return Value(true);
        }

        // --- Chain constructive peeling (pm1_wrap, pm1_nowrap, pm1_alt_color, rank_or_suit, pm2_wrap) ---
        auto canFollow = [&](const Card& prev, const Card& next) -> bool {
            const int r1 = static_cast<int>(prev.rank);
            const int r2 = static_cast<int>(next.rank);
            const int diff = std::abs(r1 - r2);
            if (ruleMode == "pm1_nowrap") {
                return diff == 1;
            }
            if (ruleMode == "pm1_alt_color") {
                return (diff == 1 || diff == 12) && (isRedSuit(prev.suit) != isRedSuit(next.suit));
            }
            if (ruleMode == "rank_or_suit") {
                return (r1 == r2) || (prev.suit == next.suit);
            }
            if (ruleMode == "pm2_wrap") {
                return diff == 2 || diff == 11;
            }
            // Default: pm1_wrap
            return diff == 1 || diff == 12;
        };

        // Build valid top-down peel order over the OBB blocking DAG
        std::vector<size_t> peelOrder;
        peelOrder.reserve(n);
        std::vector<bool> peeled(n, false);
        for (size_t step = 0; step < n; ++step) {
            std::vector<size_t> freeSlots;
            for (size_t i = 0; i < n; ++i) {
                if (peeled[i]) continue;
                bool blocked = false;
                for (size_t b : blockers[i]) {
                    if (!peeled[b]) { blocked = true; break; }
                }
                if (!blocked) freeSlots.push_back(i);
            }
            if (freeSlots.empty()) {
                for (size_t i = 0; i < n; ++i) if (!peeled[i]) freeSlots.push_back(i);
            }
            std::sort(freeSlots.begin(), freeSlots.end(), [&](size_t a, size_t b) {
                if (piles[activeZones[a]].zIndex != piles[activeZones[b]].zIndex)
                    return piles[activeZones[a]].zIndex > piles[activeZones[b]].zIndex;
                return a < b;
            });
            const size_t topPool = std::min<size_t>(freeSlots.size(), std::max<size_t>(4u, freeSlots.size() / 2u));
            const size_t pick = freeSlots[statelessMix(localRng, stepMix++) % topPool];
            peeled[pick] = true;
            peelOrder.push_back(pick);
        }

        auto takeFollow = [&](const Card& cur, Card& out) -> bool {
            for (size_t i = 0; i < pool.size(); ++i) {
                if (canFollow(cur, pool[i])) {
                    out = pool[i];
                    pool.erase(pool.begin() + static_cast<ptrdiff_t>(i));
                    return true;
                }
            }
            return false;
        };

        auto takeSeedWithFollow = [&](Card& out) -> bool {
            for (size_t i = 0; i < pool.size(); ++i) {
                for (size_t j = 0; j < pool.size(); ++j) {
                    if (i != j && canFollow(pool[i], pool[j])) {
                        out = pool[i];
                        pool.erase(pool.begin() + static_cast<ptrdiff_t>(i));
                        return true;
                    }
                }
            }
            if (!pool.empty()) {
                out = pool.back();
                pool.pop_back();
                return true;
            }
            return false;
        };

        Card starterCard{};
        if (!takeSeedWithFollow(starterCard)) return Value(false);
        Card curCard = starterCard;
        int runLen = 0;
        std::vector<Card> assigned(n);
        std::vector<Card> stockDraws;

        for (size_t k = 0; k < n; ++k) {
            const size_t remTab = n - k;
            const bool hasStockBudget = (stockZ >= 0) && (pool.size() > remTab);
            const bool wantBreak = (runLen >= maxRun) && hasStockBudget;

            Card chosen{};
            bool got = false;
            if (!wantBreak) {
                got = takeFollow(curCard, chosen);
            }
            if (!got && hasStockBudget) {
                Card fresh{};
                if (takeSeedWithFollow(fresh)) {
                    stockDraws.push_back(fresh);
                    curCard = fresh;
                    runLen = 0;
                    got = takeFollow(curCard, chosen);
                }
            }
            if (!got) {
                if (pool.empty()) return Value(false);
                chosen = pool.back();
                pool.pop_back();
            }
            assigned[peelOrder[k]] = chosen;
            curCard = chosen;
            ++runLen;
        }

        // Write starter card to Foundation, assigned cards to Tableau, and draw sequence to top of Stock
        if (foundZ >= 0 && static_cast<size_t>(foundZ) < piles.size()) {
            auto& fc = piles[static_cast<size_t>(foundZ)].cards;
            fc.clear();
            starterCard.faceUp = true;
            fc.push_back(starterCard);
        }
        for (size_t i = 0; i < n; ++i) {
            auto& c = piles[activeZones[i]].cards[0];
            c.id = assigned[i].id;
            c.suit = assigned[i].suit;
            c.rank = assigned[i].rank;
            c.faceUp = origFaceUp[i];
        }
        if (stockZ >= 0 && static_cast<size_t>(stockZ) < piles.size()) {
            auto& sc = piles[static_cast<size_t>(stockZ)].cards;
            sc.clear();
            for (auto c : pool) { c.faceUp = false; sc.push_back(c); }
            for (auto it = stockDraws.rbegin(); it != stockDraws.rend(); ++it) {
                Card c = *it;
                c.faceUp = false;
                sc.push_back(c);
            }
        }
        return Value(true);
    });

    evaluator_.registerFunction("find_solvable_pair", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 2 || !boundCtx_ || !boundCtx_->piles) return Value(std::vector<Value>{});
        const int firstZ = std::max(0, args[0].asInt(1));
        const int lastZ = std::min(static_cast<int>(boundCtx_->piles->size()) - 1, args[1].asInt(0));
        if (lastZ <= firstZ) return Value(std::vector<Value>{});

        const auto& piles = *boundCtx_->piles;
        std::vector<size_t> zones;
        std::vector<uint8_t> ranks;
        for (int z = firstZ; z <= lastZ && zones.size() < 64u; ++z) {
            const auto& p = piles[static_cast<size_t>(z)];
            if (!p.cards.empty()) {
                zones.push_back(static_cast<size_t>(z));
                ranks.push_back(static_cast<uint8_t>(p.cards.back().rank));
            }
        }
        const size_t n = zones.size();
        if (n < 2) return Value(std::vector<Value>{});

        std::array<uint64_t, 64> blockMask{};
        std::array<int, 64> unlockWeight{};
        for (size_t i = 0; i < n; ++i) {
            for (size_t j = 0; j < n; ++j) {
                if (i == j) continue;
                if (ScriptRuleEngine::isCardBlockedByPile(piles, zones[i], 0, zones[j],
                                                          boundCtx_->cardW, boundCtx_->cardH)) {
                    blockMask[i] |= (1ULL << j);
                    unlockWeight[j] += 1;
                }
            }
        }

        uint64_t startOcc = (n == 64u) ? ~0ULL : ((1ULL << n) - 1ULL);
        std::unordered_set<uint64_t> failed;
        failed.reserve(4096);
        size_t visitedCount = 0;
        constexpr size_t kMaxNodes = 25000;
        int bestA = -1, bestB = -1;

        auto dfs = [&](auto&& self, uint64_t occ, int depth) -> bool {
            if (occ == 0ULL) return true;
            if (visitedCount >= kMaxNodes || failed.count(occ)) return false;
            ++visitedCount;

            // Collect currently unblocked indices
            uint8_t freeIdx[64];
            size_t freeCount = 0;
            for (size_t i = 0; i < n; ++i) {
                if ((occ & (1ULL << i)) && ((occ & blockMask[i]) == 0ULL)) {
                    freeIdx[freeCount++] = static_cast<uint8_t>(i);
                }
            }

            // Build candidate pairs sorted by how many cards they unlock (highest-impact first)
            struct Cand { uint8_t a, b; int score; };
            Cand cands[128];
            size_t candCount = 0;
            for (size_t i = 0; i < freeCount && candCount < 128; ++i) {
                const uint8_t a = freeIdx[i];
                for (size_t j = i + 1; j < freeCount && candCount < 128; ++j) {
                    const uint8_t b = freeIdx[j];
                    if (ranks[a] == ranks[b]) {
                        int sc = (unlockWeight[a] + unlockWeight[b]) * 10
                               + (piles[zones[a]].zIndex + piles[zones[b]].zIndex);
                        cands[candCount++] = Cand{a, b, sc};
                    }
                }
            }
            if (candCount == 0) {
                failed.insert(occ);
                return false;
            }
            std::sort(cands, cands + candCount, [](const Cand& x, const Cand& y) {
                return x.score > y.score;
            });

            for (size_t k = 0; k < candCount; ++k) {
                const uint64_t nextOcc = occ & ~(1ULL << cands[k].a) & ~(1ULL << cands[k].b);
                if (self(self, nextOcc, depth + 1)) {
                    if (depth == 0) {
                        bestA = static_cast<int>(zones[cands[k].a]);
                        bestB = static_cast<int>(zones[cands[k].b]);
                    }
                    return true;
                }
            }
            failed.insert(occ);
            return false;
        };

        if (dfs(dfs, startOcc, 0) && bestA >= 0 && bestB >= 0) {
            return Value(std::vector<Value>{Value(bestA), Value(bestB)});
        }
        return Value(std::vector<Value>{});
    });

    evaluator_.registerFunction("layout_from_ascii", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.empty()) return Value(0);
        std::vector<std::string> lines;
        if (args[0].isList()) {
            for (const auto& v : args[0].asList()) {
                lines.push_back(v.asString());
            }
        } else {
            const std::string raw = args[0].asString();
            std::string cur;
            for (char c : raw) {
                if (c == '\r') continue;
                if (c == '\n') {
                    lines.push_back(cur);
                    cur.clear();
                } else {
                    cur.push_back(c);
                }
            }
            if (!cur.empty()) lines.push_back(cur);
        }

        // Trim leading and trailing blank lines
        auto isBlank = [](const std::string& s) {
            for (char c : s) {
                if (c != ' ' && c != '\t') return false;
            }
            return true;
        };
        while (!lines.empty() && isBlank(lines.front())) lines.erase(lines.begin());
        while (!lines.empty() && isBlank(lines.back())) lines.pop_back();
        if (lines.empty()) return Value(0);

        const float colStep = (args.size() >= 2) ? static_cast<float>(args[1].asNumber(1.25)) : 1.25f;
        const float rowStep = (args.size() >= 3) ? static_cast<float>(args[2].asNumber(1.62)) : 1.62f;
        const int32_t baseZ = (args.size() >= 4) ? static_cast<int32_t>(args[3].asInt(static_cast<int>(layoutSlots_.size())))
                                                 : static_cast<int32_t>(layoutSlots_.size());
        const float ox = (args.size() >= 5) ? static_cast<float>(args[4].asNumber(0.0)) : 0.0f;
        const float oy = (args.size() >= 6) ? static_cast<float>(args[5].asNumber(0.0)) : 0.0f;

        struct ParsedGlyph {
            int col{0};
            int row{0};
            float deg{0.0f};
            int32_t zOff{0};
        };
        std::vector<ParsedGlyph> glyphs;
        int minCol = 1000000, maxCol = -1000000;
        int minRow = 1000000, maxRow = -1000000;

        for (int r = 0; r < static_cast<int>(lines.size()); ++r) {
            const std::string& line = lines[static_cast<size_t>(r)];
            for (int c = 0; c < static_cast<int>(line.size()); ++c) {
                const char ch = line[static_cast<size_t>(c)];
                float deg = 0.0f;
                int32_t zOff = 0;
                bool isCard = true;
                if (ch == '|' || ch == '#' || ch == 'O' || ch == 'o') {
                    deg = 0.0f;
                } else if (ch == '-') {
                    deg = 90.0f;
                } else if (ch == '/') {
                    deg = 45.0f;
                } else if (ch == '\\') {
                    deg = -45.0f;
                } else if (ch == '(' || ch == '<') {
                    deg = -22.5f;
                } else if (ch == ')' || ch == '>') {
                    deg = 22.5f;
                } else if (ch >= '1' && ch <= '9') {
                    deg = 0.0f;
                    zOff = static_cast<int32_t>(ch - '1') * 10;
                } else {
                    isCard = false;
                }
                if (isCard) {
                    glyphs.push_back(ParsedGlyph{c, r, deg, zOff});
                    minCol = std::min(minCol, c);
                    maxCol = std::max(maxCol, c);
                    minRow = std::min(minRow, r);
                    maxRow = std::max(maxRow, r);
                }
            }
        }
        if (glyphs.empty()) return Value(0);

        const float midC = 0.5f * static_cast<float>(minCol + maxCol);
        const float midR = 0.5f * static_cast<float>(minRow + maxRow);
        for (size_t i = 0; i < glyphs.size(); ++i) {
            const auto& g = glyphs[i];
            const float ux = ox + (static_cast<float>(g.col) - midC) * colStep;
            const float uy = oy + (static_cast<float>(g.row) - midR) * rowStep;
            const int32_t z = baseZ + g.zOff + static_cast<int32_t>(i);
            layoutSlots_.push_back(LayoutSlot{ux, uy, g.deg, z});
        }
        return Value(static_cast<int>(glyphs.size()));
    });

    evaluator_.registerFunction("layout_preset", [this, statelessMix](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        constexpr float kPi = 3.14159265358979323846f;
        std::string name = (args.size() >= 1) ? args[0].asString() : "random";
        for (char& ch : name) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        const uint32_t lseed = (args.size() >= 2)
            ? static_cast<uint32_t>(std::max(0.0, args[1].asNumber(boundCtx_ ? static_cast<double>(boundCtx_->layoutSeed) : 2026.0)))
            : (boundCtx_ ? boundCtx_->layoutSeed : kDefaultSeed);

        auto sInt = [&](uint32_t idx, int lo, int hi) -> int {
            if (hi < lo) std::swap(lo, hi);
            uint32_t span = static_cast<uint32_t>(hi - lo) + 1u;
            return lo + static_cast<int>(statelessMix(lseed, idx) % span);
        };
        auto sFloat = [&](uint32_t idx) -> float {
            return static_cast<float>(statelessMix(lseed, idx) & 0x00FFFFFFu) / 16777216.0f;
        };

        int arch = 0;
        if (name == "clockwork" || name == "clock" || name == "dial" || name == "ring") arch = 0;
        else if (name == "figure8" || name == "figure_8" || name == "infinity") arch = 1;
        else if (name == "archway" || name == "arch") arch = 2;
        else if (name == "wave" || name == "twin_wave") arch = 3;
        else if (name == "diamond" || name == "diamond_palace") arch = 4;
        else if (name == "symmetry" || name == "quad" || name == "motif") arch = 5;
        else if (name == "grid") arch = 6;
        else arch = sInt(1, 0, 6);

        layoutSlots_.clear();
        layoutNonOccluding_ = true;
        auto addSlot = [&](float ux, float uy, float deg, int32_t z) {
            layoutSlots_.push_back(LayoutSlot{ux, uy, deg, z});
        };

        const char* displayName = "GRID";
        if (arch == 0) {
            displayName = "CLOCKWORK";
            const int sub = sInt(2, 0, 2);
            if (sub == 0) {
                const int outerN = 12 + sInt(3, 0, 2) * 2;
                const float rad = 3.30f + static_cast<float>(outerN - 12) * 0.25f;
                const int gapMode = sInt(4, 0, 2);
                const int gapStart = sInt(5, 0, outerN - 1);
                const int gapLen = (gapMode == 1) ? 2 : ((gapMode == 2) ? 4 : 0);
                const float step = 360.0f / static_cast<float>(outerN);
                for (int i = 0; i < outerN; ++i) {
                    if (((i - gapStart + outerN) % outerN) >= gapLen) {
                        const float deg = -90.0f + static_cast<float>(i) * step;
                        const float th = deg * kPi / 180.0f;
                        addSlot(std::cos(th) * rad, std::sin(th) * rad, deg + 90.0f, i);
                    }
                }
                const float hOff = 1.38f;
                const float rotOff = static_cast<float>(sInt(6, 0, 1)) * 45.0f;
                for (int k = 0; k < 4; ++k) {
                    const float deg = -90.0f + rotOff + static_cast<float>(k) * 90.0f;
                    const float th = deg * kPi / 180.0f;
                    addSlot(std::cos(th) * hOff, std::sin(th) * hOff, deg + 90.0f, outerN + k);
                }
            } else if (sub == 1) {
                const int outerN = 14 + sInt(3, 0, 1) * 2;
                const int innerN = 6 + sInt(4, 0, 1) * 2;
                const float rOut = 4.05f + static_cast<float>(outerN - 14) * 0.25f;
                const float rIn = 1.95f + static_cast<float>(innerN - 6) * 0.22f;
                const int outGapStart = sInt(5, 0, outerN - 1);
                const int outGapLen = sInt(6, 0, 2) * 2;
                const int inGapStart = sInt(7, 0, innerN - 1);
                const int inGapLen = sInt(8, 0, 1) * 2;
                for (int i = 0; i < outerN; ++i) {
                    if (((i - outGapStart + outerN) % outerN) >= outGapLen) {
                        const float deg = -90.0f + static_cast<float>(i) * (360.0f / static_cast<float>(outerN));
                        const float th = deg * kPi / 180.0f;
                        addSlot(std::cos(th) * rOut, std::sin(th) * rOut, deg + 90.0f, i);
                    }
                }
                for (int j = 0; j < innerN; ++j) {
                    if (((j - inGapStart + innerN) % innerN) >= inGapLen) {
                        const float deg = -90.0f + static_cast<float>(j) * (360.0f / static_cast<float>(innerN));
                        const float th = deg * kPi / 180.0f;
                        addSlot(std::cos(th) * rIn, std::sin(th) * rIn, deg + 90.0f, outerN + j);
                    }
                }
            } else {
                const int spokes = 6 + sInt(3, 0, 1) * 2;
                int skipA = -1, skipB = -1;
                if (sInt(4, 0, 1) == 1) {
                    skipA = sInt(5, 0, spokes - 1);
                    if (spokes == 8 && sInt(6, 0, 1) == 1) {
                        skipB = (skipA + sInt(7, 1, 3)) % spokes;
                    }
                }
                const float r1 = (spokes == 8) ? 2.35f : 1.85f;
                const float r2 = r1 + 1.65f;
                const float r3 = r2 + 1.65f;
                int idx = 0;
                for (int s = 0; s < spokes; ++s) {
                    if (s == skipA || s == skipB) continue;
                    const float deg = -90.0f + static_cast<float>(s) * (360.0f / static_cast<float>(spokes));
                    const float th = deg * kPi / 180.0f;
                    addSlot(std::cos(th) * r1, std::sin(th) * r1, deg + 90.0f, idx++);
                    addSlot(std::cos(th) * r2, std::sin(th) * r2, deg + 90.0f, idx++);
                    if (spokes == 6) {
                        addSlot(std::cos(th) * r3, std::sin(th) * r3, deg + 90.0f, idx++);
                    }
                }
            }
        } else if (arch == 1) {
            displayName = "FIGURE-8";
            const int asym = sInt(2, 0, 2);
            const int leftN = (asym == 2) ? 8 : 12;
            const int rightN = (asym == 1) ? 8 : 12;
            const float radL = 2.15f + static_cast<float>(leftN - 8) * 0.22f;
            const float radR = 2.15f + static_cast<float>(rightN - 8) * 0.22f;
            const float cxL = -(radL * 1.15f);
            const float cxR = radR * 1.15f;
            const float tiltDeg = (sInt(3, 0, 1) == 1) ? ((sFloat(4) - 0.5f) * 32.0f) : 0.0f;
            const float tiltRad = tiltDeg * kPi / 180.0f;
            const float ct = std::cos(tiltRad), st = std::sin(tiltRad);
            const int gapSide = sInt(5, 0, 2);
            const int gapPos = sInt(6, 2, 6);
            for (int i = 0; i < leftN; ++i) {
                if (gapSide == 1 && (i == gapPos || i == gapPos + 1)) continue;
                const float deg = static_cast<float>(i) * (360.0f / static_cast<float>(leftN));
                const float th = deg * kPi / 180.0f;
                float ux = cxL + std::cos(th) * radL;
                float uy = std::sin(th) * radL;
                float ang = deg + 90.0f;
                if (i == 0) { ux -= 0.12f; uy -= 0.30f; ang = 52.0f; }
                addSlot(ux * ct - uy * st, ux * st + uy * ct, ang + tiltDeg, i);
            }
            for (int j = 0; j < rightN; ++j) {
                if (gapSide == 2 && (j == gapPos || j == gapPos + 1)) continue;
                const float deg = 180.0f - static_cast<float>(j) * (360.0f / static_cast<float>(rightN));
                const float th = deg * kPi / 180.0f;
                float ux = cxR + std::cos(th) * radR;
                float uy = std::sin(th) * radR;
                float ang = deg - 90.0f;
                if (j == 0) { ux += 0.12f; uy += 0.30f; ang = 52.0f; }
                addSlot(ux * ct - uy * st, ux * st + uy * ct, ang + tiltDeg, leftN + j);
            }
        } else if (arch == 2) {
            displayName = "ARCHWAY";
            const int outerN = 10 + sInt(2, 0, 1) * 2;
            const int innerN = 6 + sInt(3, 0, 1) * 2;
            const float rOut = (outerN == 10) ? 4.30f : 4.90f;
            const float rIn = rOut - 1.85f;
            for (int i = 0; i < outerN; ++i) {
                const float t = static_cast<float>(i) / static_cast<float>(outerN - 1);
                const float deg = 180.0f + t * 180.0f;
                const float th = deg * kPi / 180.0f;
                addSlot(std::cos(th) * rOut, std::sin(th) * rOut + 1.1f, deg + 90.0f, i);
            }
            for (int j = 0; j < innerN; ++j) {
                const float t = static_cast<float>(j) / static_cast<float>(innerN - 1);
                const float deg = 192.0f + t * 156.0f;
                const float th = deg * kPi / 180.0f;
                addSlot(std::cos(th) * rIn, std::sin(th) * rIn + 1.1f, deg + 90.0f, outerN + j);
            }
            if (sInt(4, 0, 1) == 1) {
                addSlot(-rOut * 0.62f, 2.40f, 0.0f, outerN + innerN);
                addSlot(rOut * 0.62f, 2.40f, 0.0f, outerN + innerN + 1);
            }
        } else if (arch == 3) {
            displayName = "TWIN WAVE";
            const int rows = (sInt(2, 0, 2) == 2) ? 3 : 2;
            const int cols = (rows == 3) ? (6 + sInt(3, 0, 1) * 2) : (8 + sInt(3, 0, 2) * 2);
            const float amp = 0.45f + sFloat(4) * 0.45f;
            const float cycles = (sInt(5, 0, 1) == 1) ? 1.5f : 1.0f;
            const float phase = sFloat(6) * kPi;
            const float xStep = 1.48f, rowGap = 2.05f;
            int idx = 0;
            for (int r = 0; r < rows; ++r) {
                const float yBase = (static_cast<float>(r) - 0.5f * static_cast<float>(rows - 1)) * rowGap;
                for (int i = 0; i < cols; ++i) {
                    const float ux = (static_cast<float>(i) - 0.5f * static_cast<float>(cols - 1)) * xStep;
                    const float t = (static_cast<float>(i) / static_cast<float>(cols - 1)) * cycles * 2.0f * kPi + phase;
                    const float dy = std::sin(t) * amp;
                    const float slope = std::cos(t) * amp * (cycles * 2.0f * kPi / (static_cast<float>(cols - 1) * xStep));
                    const float ang = std::clamp(std::atan2(slope, 1.0f) * 180.0f / kPi, -26.0f, 26.0f);
                    addSlot(ux, yBase + dy, ang, idx++);
                }
            }
        } else if (arch == 4) {
            displayName = "DIAMOND PALACE";
            const int cutMode = sInt(2, 0, 3);
            const float dx = 1.30f, dy = 1.66f;
            int idx = 0;
            for (int gy = -3; gy <= 3; ++gy) {
                for (int gx = -3; gx <= 3; ++gx) {
                    const int dist = std::abs(gx) + std::abs(gy);
                    if (dist > 3) continue;
                    bool keep = true;
                    if (cutMode == 0) {
                        if (dist == 0) keep = false;
                        else if (dist == 1 && sInt(10 + idx, 0, 2) == 0) keep = false;
                    } else if (cutMode == 1) {
                        if (dist == 3 && sInt(20 + idx, 0, 2) == 0) keep = false;
                        else if (dist == 0) keep = false;
                    } else if (cutMode == 2) {
                        if ((dist == 0 || dist == 1) && sInt(30 + idx, 0, 1) == 0) keep = false;
                        else if (dist == 3 && sInt(40 + idx, 0, 2) == 0) keep = false;
                    } else {
                        if (gx == 0 && gy == 0) keep = false;
                        else if (((gx + gy) == 3 || (gx - gy) == -3) && sInt(50 + idx, 0, 1) == 0) keep = false;
                    }
                    if (keep) {
                        const float ang = (dist == 3 && gx != 0 && gy != 0) ? static_cast<float>(gx * gy) * 4.0f : 0.0f;
                        addSlot(static_cast<float>(gx) * dx, static_cast<float>(gy) * dy, ang, idx);
                    }
                    ++idx;
                }
            }
        } else if (arch == 5) {
            displayName = "SYMMETRY";
            const int motif = sInt(2, 0, 4);
            const float tilt = (sFloat(3) - 0.5f) * 24.0f;
            if (motif == 0) {
                addSlot(0.82f, 0.95f, tilt, 0);
                addSlot(2.12f, 1.48f, tilt * 0.8f, 1);
                addSlot(3.42f, 2.00f, tilt * 0.6f, 2);
                addSlot(1.48f, 2.80f, -tilt * 0.5f, 3);
                addSlot(2.90f, 3.45f, -tilt * 0.5f, 4);
            } else if (motif == 1) {
                addSlot(0.78f, 0.92f, 0.0f, 0);
                addSlot(2.04f, 0.92f, 0.0f, 1);
                addSlot(3.30f, 0.92f, 0.0f, 2);
                addSlot(1.42f, 2.58f, 0.0f, 3);
                addSlot(2.68f, 2.58f, 0.0f, 4);
                addSlot(2.04f, 4.22f, 0.0f, 5);
            } else if (motif == 2) {
                addSlot(0.85f, 1.05f, 18.0f, 0);
                addSlot(2.20f, 0.95f, 6.0f, 1);
                addSlot(3.55f, 1.58f, -24.0f, 2);
                addSlot(3.92f, 3.10f, -52.0f, 3);
                addSlot(2.45f, 3.20f, -18.0f, 4);
                addSlot(0.95f, 2.78f, 10.0f, 5);
            } else if (motif == 3) {
                addSlot(0.80f, 0.95f, 0.0f, 0);
                addSlot(0.80f, 2.60f, 0.0f, 1);
                addSlot(2.28f, 1.78f, 15.0f, 2);
                addSlot(3.60f, 0.95f, -15.0f, 3);
                addSlot(3.60f, 2.60f, 15.0f, 4);
            } else {
                addSlot(0.85f, 0.95f, 12.0f, 0);
                addSlot(2.25f, 0.95f, 24.0f, 1);
                addSlot(1.65f, 2.55f, -12.0f, 2);
                addSlot(3.25f, 2.35f, -24.0f, 3);
                addSlot(0.85f, 3.85f, 8.0f, 4);
            }
            // 4-way quad mirror
            const size_t n1 = layoutSlots_.size();
            for (size_t i = 0; i < n1; ++i) {
                const auto s = layoutSlots_[i];
                if (std::abs(s.ux) > 0.05f) addSlot(-s.ux, s.uy, -s.deg, static_cast<int32_t>(layoutSlots_.size()));
            }
            const size_t n2 = layoutSlots_.size();
            for (size_t i = 0; i < n2; ++i) {
                const auto s = layoutSlots_[i];
                if (std::abs(s.uy) > 0.05f) addSlot(s.ux, -s.uy, -s.deg, static_cast<int32_t>(layoutSlots_.size()));
            }
        } else {
            displayName = "GRID";
            const int preset = sInt(2, 0, 5);
            int cols = 4, rows = 4, carve = 0;
            if (preset == 0) { cols = 4; rows = 3; }
            else if (preset == 1) { cols = 4; rows = 4; }
            else if (preset == 2) { cols = 6; rows = 3; }
            else if (preset == 3) { cols = 5; rows = 4; }
            else if (preset == 4) { cols = 6; rows = 4; }
            else { cols = 5; rows = 3; carve = 1; }
            if (preset >= 1 && preset <= 4 && sInt(3, 0, 2) == 2) carve = 2;
            const int total = cols * rows;
            const int skipA = sInt(4, 0, total - 1);
            const int skipB = (skipA + sInt(5, 1, total - 2)) % total;
            int idx = 0;
            for (int r = 0; r < rows; ++r) {
                for (int c = 0; c < cols; ++c) {
                    bool keep = true;
                    if (carve == 1 && r == 1 && c == 2) keep = false;
                    else if (carve == 2 && (idx == skipA || idx == skipB)) keep = false;
                    if (keep) {
                        addSlot((static_cast<float>(c) - 0.5f * static_cast<float>(cols - 1)) * 1.22f,
                                (static_cast<float>(r) - 0.5f * static_cast<float>(rows - 1)) * 1.62f,
                                0.0f, idx);
                    }
                    ++idx;
                }
            }
        }
        return Value(std::string(displayName));
    });

    // =========================================================================
    // True Generative Procedural Layout Builders (Multiplicative, Non-Hardcoded)
    // =========================================================================

    evaluator_.registerFunction("layout_gen_partition", [this, statelessMix](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        const uint32_t lseed = (args.size() >= 1)
            ? static_cast<uint32_t>(std::max(0.0, args[0].asNumber(boundCtx_ ? static_cast<double>(boundCtx_->layoutSeed) : 2026.0)))
            : (boundCtx_ ? boundCtx_->layoutSeed : kDefaultSeed);
        const int totalCards = (args.size() >= 2) ? std::clamp(args[1].asInt(51), 6, 104) : 51;
        const int minD = (args.size() >= 3) ? std::clamp(args[2].asInt(2), 1, 6) : 2;
        const int maxD = (args.size() >= 4) ? std::clamp(args[3].asInt(4), minD, 8) : 4;

        auto sInt = [&](uint32_t idx, int lo, int hi) -> int {
            if (hi < lo) std::swap(lo, hi);
            uint32_t span = static_cast<uint32_t>(hi - lo) + 1u;
            return lo + static_cast<int>(statelessMix(lseed, idx) % span);
        };

        const int minP = std::max(3, (totalCards + maxD - 1) / maxD);
        const int maxP = std::min(24, totalCards / minD);
        const int numPiles = sInt(101, minP, std::max(minP, maxP));
        const int profile = sInt(102, 0, 4);

        std::vector<int> counts(static_cast<size_t>(numPiles), minD);
        int sum = numPiles * minD;
        int rem = totalCards - sum;

        // Build target weights per pile according to seeded depth profile
        std::vector<float> weights(static_cast<size_t>(numPiles), 1.0f);
        for (int i = 0; i < numPiles; ++i) {
            const float t = (numPiles > 1) ? static_cast<float>(i) / static_cast<float>(numPiles - 1) : 0.5f;
            const float symT = std::abs(t - 0.5f) * 2.0f; // 0 at center, 1 at ends
            if (profile == 0) {
                weights[static_cast<size_t>(i)] = 1.0f; // Uniform / near-uniform
            } else if (profile == 1) {
                weights[static_cast<size_t>(i)] = 2.0f - t * 1.4f; // Deep inner / light outer
            } else if (profile == 2) {
                weights[static_cast<size_t>(i)] = 0.6f + t * 1.4f; // Light inner / deep outer
            } else if (profile == 3) {
                const int period = sInt(103, 2, 4);
                weights[static_cast<size_t>(i)] = ((i % period) == 0) ? 2.2f : 0.8f; // Alternating gravity wells
            } else {
                weights[static_cast<size_t>(i)] = 1.8f - symT * 1.1f; // Palindromic symmetric curve
            }
        }

        // Distribute remaining cards greedily by weight (with deterministic tie-break)
        int guard = 0;
        while (rem > 0 && guard < 256) {
            ++guard;
            int bestIdx = -1;
            float bestScore = -1e9f;
            for (int i = 0; i < numPiles; ++i) {
                if (counts[static_cast<size_t>(i)] >= maxD) continue;
                const float cur = static_cast<float>(counts[static_cast<size_t>(i)] - minD + 1);
                const float jitter = static_cast<float>(statelessMix(lseed, static_cast<uint32_t>(200 + guard * 31 + i)) & 0xFFu) / 2550.0f;
                const float score = weights[static_cast<size_t>(i)] / cur + jitter;
                if (score > bestScore) {
                    bestScore = score;
                    bestIdx = i;
                }
            }
            if (bestIdx < 0) break;
            counts[static_cast<size_t>(bestIdx)] += 1;
            --rem;
        }

        std::vector<Value> out;
        out.reserve(counts.size());
        for (int c : counts) out.emplace_back(static_cast<double>(c));
        return Value(std::move(out));
    });

    evaluator_.registerFunction("layout_gen_cosmos", [this, statelessMix](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 6 || !boundCtx_ || !boundCtx_->piles) return Value(std::string("COSMOS"));
        constexpr float kPi = 3.14159265358979323846f;
        constexpr float kAspect = 1.40f;

        const uint32_t lseed = static_cast<uint32_t>(std::max(0.0, args[0].asNumber(boundCtx_->layoutSeed)));
        std::vector<int> counts;
        if (args[1].isList()) {
            for (const auto& v : args[1].asList()) counts.push_back(std::clamp(v.asInt(3), 1, 8));
        }
        const int firstZone = args[2].asInt(0);
        const int foundZone = args[3].asInt(static_cast<int>(counts.size()));
        const float bw = static_cast<float>(args[4].asNumber(boundCtx_->viewportW));
        const float bh = static_cast<float>(args[5].asNumber(boundCtx_->viewportH));
        const float padTop = (args.size() >= 7) ? static_cast<float>(args[6].asNumber(boundCtx_->safeTop + 14.0f)) : (boundCtx_->safeTop + 14.0f);
        const float padBot = (args.size() >= 8) ? static_cast<float>(args[7].asNumber(boundCtx_->safeBottom + 42.0f)) : (boundCtx_->safeBottom + 42.0f);
        const float padX = (args.size() >= 9) ? static_cast<float>(args[8].asNumber(std::max(boundCtx_->safeLeft, boundCtx_->safeRight) + 16.0f))
                                              : (std::max(boundCtx_->safeLeft, boundCtx_->safeRight) + 16.0f);

        const int P = static_cast<int>(counts.size());
        if (P <= 0) return Value(std::string("COSMOS"));

        auto sInt = [&](uint32_t idx, int lo, int hi) -> int {
            if (hi < lo) std::swap(lo, hi);
            uint32_t span = static_cast<uint32_t>(hi - lo) + 1u;
            return lo + static_cast<int>(statelessMix(lseed, idx) % span);
        };
        auto sFloat = [&](uint32_t idx) -> float {
            return static_cast<float>(statelessMix(lseed, idx) & 0x00FFFFFFu) / 16777216.0f;
        };

        const float availW = std::max(200.0f, bw - 2.0f * padX);
        const float availH = std::max(200.0f, bh - padTop - padBot);
        const float ar = availW / availH;
        const float ellipX = (ar > 1.08f) ? std::min(1.34f, 1.0f + (ar - 1.0f) * 0.42f) : 1.0f;
        const float ellipY = (ar < 0.92f) ? std::min(1.34f, 1.0f + (1.0f / std::max(0.45f, ar) - 1.0f) * 0.42f) : 1.0f;
        const bool hasFound = validZone(boundCtx_, foundZone);

        struct FanSlot {
            float ux{0.0f};      // center x in card-width units
            float uy{0.0f};      // center y in card-width units
            float deg{0.0f};     // rotation in degrees
            float fanX{0.0f};    // unit fan dir x
            float fanY{1.0f};    // unit fan dir y
            int count{3};
        };

        std::vector<FanSlot> slots(static_cast<size_t>(P));
        float foundUx = 0.0f, foundUy = 0.0f;
        const float fanU = 0.24f; // fan step in card-width units (~0.17 * ch)
        const int topo = sInt(301, 0, 4);
        std::string label = "ORBITAL RINGS";

        if (topo == 0) {
            // Concentric Multi-Ring Orbit (2 rings with procedural inner/outer split, stagger & radii)
            const int innerMin = std::max(4, P / 3 - 1);
            const int innerMax = std::min(P - 6, P / 2);
            const int innerN = sInt(302, innerMin, std::max(innerMin, innerMax));
            const int outerN = P - innerN;
            const float stagger = sFloat(303) * (2.0f * kPi / static_cast<float>(std::max(1, outerN)));
            const float rIn = 1.72f + sFloat(304) * 0.22f;
            const float rOut = rIn + 1.88f + sFloat(305) * 0.30f;
            label = (innerN <= 5) ? "SOLAR HALO" : "ORBITAL RINGS";

            for (int i = 0; i < innerN; ++i) {
                const float th = -kPi * 0.5f + static_cast<float>(i) * (2.0f * kPi / static_cast<float>(innerN));
                const float vx = rIn * ellipX * std::cos(th);
                const float vy = rIn * ellipY * std::sin(th);
                const float d = std::max(0.01f, std::sqrt(vx * vx + vy * vy));
                slots[static_cast<size_t>(i)] = {vx, vy, std::atan2(vy, vx) * 180.0f / kPi + 90.0f, vx / d, vy / d, counts[static_cast<size_t>(i)]};
            }
            for (int j = 0; j < outerN; ++j) {
                const float th = -kPi * 0.5f + stagger + static_cast<float>(j) * (2.0f * kPi / static_cast<float>(outerN));
                const float vx = rOut * ellipX * std::cos(th);
                const float vy = rOut * ellipY * std::sin(th);
                const float d = std::max(0.01f, std::sqrt(vx * vx + vy * vy));
                slots[static_cast<size_t>(innerN + j)] = {vx, vy, std::atan2(vy, vx) * 180.0f / kPi + 90.0f, vx / d, vy / d, counts[static_cast<size_t>(innerN + j)]};
            }
        } else if (topo == 1) {
            // Parametric Spiral Vortex (2, 3, or 4 arms with continuous twist & spin)
            const int arms = sInt(302, 2, 4);
            const float spin = (sInt(303, 0, 1) == 0) ? 1.0f : -1.0f;
            const float twist = (1.15f + sFloat(304) * 0.85f) * kPi;
            const float rMin = 1.65f + sFloat(305) * 0.25f;
            const float rMax = 3.75f + sFloat(306) * 0.45f;
            label = (arms == 2) ? "TWIN SPIRAL" : ((arms == 3) ? "TRI-SPIRAL" : "QUAD VORTEX");

            for (int i = 0; i < P; ++i) {
                const int arm = i % arms;
                const int step = i / arms;
                const int maxStep = std::max(1, (P - 1) / arms);
                const float t = static_cast<float>(step) / static_cast<float>(maxStep);
                const float r = rMin + (rMax - rMin) * t;
                const float th = -kPi * 0.5f + static_cast<float>(arm) * (2.0f * kPi / static_cast<float>(arms)) + spin * t * twist;
                const float vx = r * ellipX * std::cos(th);
                const float vy = r * ellipY * std::sin(th);
                const float d = std::max(0.01f, std::sqrt(vx * vx + vy * vy));
                slots[static_cast<size_t>(i)] = {vx, vy, std::atan2(vy, vx) * 180.0f / kPi + 90.0f, vx / d, vy / d, counts[static_cast<size_t>(i)]};
            }
        } else if (topo == 2) {
            // Polar Rose / Superellipse Orbit: r(th) = r0 * (1 + amp * cos(k * th + phase))
            const int petals = sInt(302, 3, 6);
            const float amp = 0.16f + sFloat(303) * 0.16f;
            const float phase = sFloat(304) * kPi;
            const int innerN = (P >= 15) ? sInt(305, 4, std::min(6, P - 10)) : 0;
            const int outerN = P - innerN;
            const float rIn = 1.65f;
            const float rOutBase = (innerN > 0) ? 3.55f : 2.85f;
            label = (petals == 3) ? "TRIFOIL ORBIT" : ((petals == 4) ? "NOVA ROSE" : ((petals == 5) ? "STARBURST" : "HEX NEBULA"));

            for (int i = 0; i < innerN; ++i) {
                const float th = -kPi * 0.5f + static_cast<float>(i) * (2.0f * kPi / static_cast<float>(innerN));
                const float vx = rIn * ellipX * std::cos(th);
                const float vy = rIn * ellipY * std::sin(th);
                const float d = std::max(0.01f, std::sqrt(vx * vx + vy * vy));
                slots[static_cast<size_t>(i)] = {vx, vy, std::atan2(vy, vx) * 180.0f / kPi + 90.0f, vx / d, vy / d, counts[static_cast<size_t>(i)]};
            }
            for (int j = 0; j < outerN; ++j) {
                const float th = -kPi * 0.5f + static_cast<float>(j) * (2.0f * kPi / static_cast<float>(outerN));
                const float r = rOutBase * (1.0f + amp * std::cos(static_cast<float>(petals) * th + phase));
                const float vx = r * ellipX * std::cos(th);
                const float vy = r * ellipY * std::sin(th);
                const float d = std::max(0.01f, std::sqrt(vx * vx + vy * vy));
                slots[static_cast<size_t>(innerN + j)] = {vx, vy, std::atan2(vy, vx) * 180.0f / kPi + 90.0f, vx / d, vy / d, counts[static_cast<size_t>(innerN + j)]};
            }
        } else if (topo == 3) {
            // Synthesized Bilateral / Quad Symmetric Motif (true procedural placement with clearance!)
            const bool quadSym = (sInt(302, 0, 1) == 1) && (P >= 14);
            const bool horizFan = (sInt(303, 0, 1) == 1);
            label = quadSym ? "QUAD CLUSTER" : (horizFan ? "TWIN WINGS" : "CONSTELLATION");

            int idx = 0;
            // If odd P (or remainder after quad), place 1..3 axis fans cleanly above/below center Black Hole
            const int groupSize = quadSym ? 4 : 2;
            const int remAxis = P % groupSize;
            for (int a = 0; a < remAxis && idx < P; ++a) {
                const float sy = (a == 0) ? -2.25f : ((a == 1) ? 2.25f : -4.15f);
                const float fy = (sy < 0.0f) ? -1.0f : 1.0f;
                slots[static_cast<size_t>(idx)] = {0.0f, sy, 0.0f, 0.0f, fy, counts[static_cast<size_t>(idx)]};
                ++idx;
            }

            const int groups = (P - idx) / groupSize;
            const float minDistX = horizFan ? 2.05f : 1.32f;
            const float minDistY = horizFan ? 1.56f : 2.15f;
            for (int g = 0; g < groups; ++g) {
                float bestX = 1.45f + static_cast<float>(g % 3) * minDistX;
                float bestY = quadSym ? (0.90f + static_cast<float>(g / 3) * minDistY)
                                      : ((static_cast<float>(g / 2) - 1.5f) * minDistY);
                float bestDistSq = 1e9f;
                for (int attempt = 0; attempt < 48; ++attempt) {
                    const uint32_t kBase = static_cast<uint32_t>(400 + g * 193 + attempt * 7);
                    const float cx = 1.25f + sFloat(kBase) * (quadSym ? 2.65f : 2.95f);
                    const float cy = quadSym ? (0.85f + sFloat(kBase + 1) * 2.15f)
                                             : ((sFloat(kBase + 1) - 0.5f) * 4.4f);
                    bool ok = true;
                    // Keep clear of central Black Hole (0,0) when foundation is present
                    if (hasFound && std::abs(cx) < 1.32f && std::abs(cy) < 1.68f) ok = false;
                    for (int prev = 0; prev < idx && ok; ++prev) {
                        const auto& ps = slots[static_cast<size_t>(prev)];
                        if (std::abs(cx - ps.ux) < minDistX && std::abs(cy - ps.uy) < minDistY) ok = false;
                        if (std::abs(-cx - ps.ux) < minDistX && std::abs(cy - ps.uy) < minDistY) ok = false;
                        if (quadSym) {
                            if (std::abs(cx - ps.ux) < minDistX && std::abs(-cy - ps.uy) < minDistY) ok = false;
                            if (std::abs(-cx - ps.ux) < minDistX && std::abs(-cy - ps.uy) < minDistY) ok = false;
                        }
                    }
                    if (ok) {
                        const float dSq = cx * cx + cy * cy;
                        if (dSq < bestDistSq) {
                            bestDistSq = dSq;
                            bestX = cx;
                            bestY = cy;
                        }
                    }
                }
                const float fxR = horizFan ? 1.0f : 0.0f;
                const float fyR = horizFan ? 0.0f : 1.0f;
                const float tilt = horizFan ? std::clamp(bestY * 2.5f, -10.0f, 10.0f) : 0.0f;
                if (idx < P) { slots[static_cast<size_t>(idx)] = {bestX, bestY, -tilt, fxR, fyR, counts[static_cast<size_t>(idx)]}; ++idx; }
                if (idx < P) { slots[static_cast<size_t>(idx)] = {-bestX, bestY, tilt, -fxR, fyR, counts[static_cast<size_t>(idx)]}; ++idx; }
                if (quadSym) {
                    if (idx < P) { slots[static_cast<size_t>(idx)] = {bestX, -bestY, tilt, fxR, -fyR, counts[static_cast<size_t>(idx)]}; ++idx; }
                    if (idx < P) { slots[static_cast<size_t>(idx)] = {-bestX, -bestY, -tilt, -fxR, -fyR, counts[static_cast<size_t>(idx)]}; ++idx; }
                }
            }
        } else {
            // Parametric Terraced / Curved Columns (upright downward fans in 2 curved bands around Black Hole)
            const int topN = (P / 2) & ~1; // even top row so Black Hole sits dead-center!
            const int botN = P - topN;
            const int curveMode = sInt(302, 0, 3); // 0=flat, 1=chevron, 2=arch, 3=wave
            const float curveAmp = 0.25f + sFloat(303) * 0.45f;
            const float colGap = 1.18f;
            const float bandY = 1.48f;
            label = (curveMode == 0) ? "QUASAR COLUMNS" : ((curveMode == 1) ? "CHEVRON HORIZON" : ((curveMode == 2) ? "ARCHED QUASAR" : "WAVE HORIZON"));

            foundUx = 0.0f;
            foundUy = -bandY + 0.35f;

            for (int i = 0; i < topN; ++i) {
                const int slot = (i < topN / 2) ? i : (i + 1);
                const float rel = static_cast<float>(slot) - 0.5f * static_cast<float>(topN);
                const float norm = rel / std::max(1.0f, 0.5f * static_cast<float>(topN));
                float dy = 0.0f;
                if (curveMode == 1) dy = (1.0f - std::abs(norm)) * curveAmp;
                else if (curveMode == 2) dy = norm * norm * curveAmp;
                else if (curveMode == 3) dy = std::sin(norm * kPi) * curveAmp * 0.7f;
                slots[static_cast<size_t>(i)] = {rel * colGap, -bandY + dy, 0.0f, 0.0f, 1.0f, counts[static_cast<size_t>(i)]};
            }
            for (int j = 0; j < botN; ++j) {
                const float rel = static_cast<float>(j) - 0.5f * static_cast<float>(botN - 1);
                const float norm = rel / std::max(1.0f, 0.5f * static_cast<float>(botN));
                float dy = 0.0f;
                if (curveMode == 1) dy = std::abs(norm) * curveAmp;
                else if (curveMode == 2) dy = -norm * norm * curveAmp * 0.8f;
                else if (curveMode == 3) dy = std::sin(norm * kPi) * curveAmp * 0.7f;
                slots[static_cast<size_t>(topN + j)] = {rel * colGap, bandY + dy, 0.0f, 0.0f, 1.0f, counts[static_cast<size_t>(topN + j)]};
            }
        }

        // Fast iterative clearance relaxation so no two fans (or foundation) ever overlap
        auto slotExtent = [&](const FanSlot& s, float& minX, float& maxX, float& minY, float& maxY) {
            const float rad = s.deg * kPi / 180.0f;
            const float hw = 0.5f * std::abs(std::cos(rad)) + 0.5f * kAspect * std::abs(std::sin(rad));
            const float hh = 0.5f * std::abs(std::sin(rad)) + 0.5f * kAspect * std::abs(std::cos(rad));
            const float tipX = s.ux + s.fanX * fanU * static_cast<float>(std::max(0, s.count - 1));
            const float tipY = s.uy + s.fanY * fanU * static_cast<float>(std::max(0, s.count - 1));
            minX = std::min(s.ux, tipX) - hw;
            maxX = std::max(s.ux, tipX) + hw;
            minY = std::min(s.uy, tipY) - hh;
            maxY = std::max(s.uy, tipY) + hh;
        };

        auto resolveOverlaps = [&](float pad, int maxIters) {
            for (int iter = 0; iter < maxIters; ++iter) {
                bool moved = false;
                for (int i = 0; i < P; ++i) {
                    float ax0, ax1, ay0, ay1;
                    slotExtent(slots[static_cast<size_t>(i)], ax0, ax1, ay0, ay1);
                    if (hasFound) {
                        // Keep clear of focal Black Hole
                        const float oxF = std::min(ax1, foundUx + 0.5f + pad) - std::max(ax0, foundUx - 0.5f - pad);
                        const float oyF = std::min(ay1, foundUy + 0.5f * kAspect + pad) - std::max(ay0, foundUy - 0.5f * kAspect - pad);
                        if (oxF > 0.0f && oyF > 0.0f) {
                            float dx = slots[static_cast<size_t>(i)].ux - foundUx;
                            float dy = slots[static_cast<size_t>(i)].uy - foundUy;
                            float d = std::max(0.01f, std::sqrt(dx * dx + dy * dy));
                            const float push = std::min(oxF, oyF) * 0.55f;
                            slots[static_cast<size_t>(i)].ux += (dx / d) * push;
                            slots[static_cast<size_t>(i)].uy += (dy / d) * push;
                            moved = true;
                        }
                    }
                    for (int j = i + 1; j < P; ++j) {
                        float bx0, bx1, by0, by1;
                        slotExtent(slots[static_cast<size_t>(j)], bx0, bx1, by0, by1);
                        const float ox = std::min(ax1 + pad, bx1) - std::max(ax0 - pad, bx0);
                        const float oy = std::min(ay1 + pad, by1) - std::max(ay0 - pad, by0);
                        if (ox > 0.0f && oy > 0.0f) {
                            float dx = slots[static_cast<size_t>(j)].ux - slots[static_cast<size_t>(i)].ux;
                            float dy = slots[static_cast<size_t>(j)].uy - slots[static_cast<size_t>(i)].uy;
                            float d = std::max(0.01f, std::sqrt(dx * dx + dy * dy));
                            const float push = std::min(ox, oy) * 0.28f;
                            slots[static_cast<size_t>(i)].ux -= (dx / d) * push;
                            slots[static_cast<size_t>(i)].uy -= (dy / d) * push;
                            slots[static_cast<size_t>(j)].ux += (dx / d) * push;
                            slots[static_cast<size_t>(j)].uy += (dy / d) * push;
                            moved = true;
                        }
                    }
                }
                if (!moved) break;
            }
        };

        auto computeGlobalBounds = [&](float& gMinX, float& gMaxX, float& gMinY, float& gMaxY) {
            gMinX = hasFound ? (foundUx - 0.5f) : 1e9f;
            gMaxX = hasFound ? (foundUx + 0.5f) : -1e9f;
            gMinY = hasFound ? (foundUy - 0.5f * kAspect) : 1e9f;
            gMaxY = hasFound ? (foundUy + 0.5f * kAspect) : -1e9f;
            for (int i = 0; i < P; ++i) {
                float x0, x1, y0, y1;
                slotExtent(slots[static_cast<size_t>(i)], x0, x1, y0, y1);
                gMinX = std::min(gMinX, x0);
                gMaxX = std::max(gMaxX, x1);
                gMinY = std::min(gMinY, y0);
                gMaxY = std::max(gMaxY, y1);
            }
        };

        resolveOverlaps(0.14f, 24);

        // Thresholded inward compaction: only tighten layouts that are notably spread out or constrain card size
        float gMinX = 0.0f, gMaxX = 0.0f, gMinY = 0.0f, gMaxY = 0.0f;
        computeGlobalBounds(gMinX, gMaxX, gMinY, gMaxY);
        float initSpanW = std::max(1.0f, gMaxX - gMinX);
        float initSpanH = std::max(kAspect, gMaxY - gMinY);
        const float initCw = std::min(availW / initSpanW, availH / initSpanH);
        if (initCw < 106.0f || initSpanW > 9.0f || initSpanH > 7.2f) {
            const float anchorX = hasFound ? foundUx : 0.5f * (gMinX + gMaxX);
            const float anchorY = hasFound ? foundUy : 0.5f * (gMinY + gMaxY);
            const bool isRadial = (topo <= 2);
            for (int pass = 0; pass < 14; ++pass) {
                computeGlobalBounds(gMinX, gMaxX, gMinY, gMaxY);
                const float sw = std::max(1.0f, gMaxX - gMinX);
                const float sh = std::max(kAspect, gMaxY - gMinY);
                const float pullX = isRadial ? 0.045f : ((availW / sw < availH / sh) ? 0.055f : 0.032f);
                const float pullY = isRadial ? 0.045f : ((availH / sh < availW / sw) ? 0.055f : 0.032f);
                for (int i = 0; i < P; ++i) {
                    slots[static_cast<size_t>(i)].ux -= (slots[static_cast<size_t>(i)].ux - anchorX) * pullX;
                    slots[static_cast<size_t>(i)].uy -= (slots[static_cast<size_t>(i)].uy - anchorY) * pullY;
                }
                resolveOverlaps(0.12f, 6);
            }
            resolveOverlaps(0.12f, 16);
            computeGlobalBounds(gMinX, gMaxX, gMinY, gMaxY);
        }

        const float spanW = std::max(1.0f, gMaxX - gMinX);
        const float spanH = std::max(kAspect, gMaxY - gMinY);
        const float cw = std::clamp(std::min(availW / spanW, availH / spanH), 36.0f, 146.0f);
        const float ch = std::round(cw * kAspect);
        boundCtx_->cardW = cw;
        boundCtx_->cardH = ch;

        const float centerX = padX + availW * 0.5f;
        const float centerY = padTop + availH * 0.5f;
        const float midUx = 0.5f * (gMinX + gMaxX);
        const float midUy = 0.5f * (gMinY + gMaxY);

        lastLayoutZones_.clear();
        lastLayoutTopY_ = centerY + (gMinY - midUy) * cw;
        lastLayoutBotY_ = centerY + (gMaxY - midUy) * cw;

        if (hasFound) {
            Pile& fp = (*boundCtx_->piles)[static_cast<size_t>(foundZone)];
            fp.x = centerX + (foundUx - midUx) * cw - cw * 0.5f;
            fp.y = centerY + (foundUy - midUy) * cw - ch * 0.5f;
            fp.angle = 0.0f;
            fp.zIndex = 30;
            fp.fanDirX = 0.0f;
            fp.fanDirY = 0.0f;
            lastLayoutZones_.push_back(foundZone);
        }

        for (int i = 0; i < P; ++i) {
            const int zIdx = firstZone + i;
            if (!validZone(boundCtx_, zIdx)) break;
            const auto& s = slots[static_cast<size_t>(i)];
            Pile& p = (*boundCtx_->piles)[static_cast<size_t>(zIdx)];
            p.x = centerX + (s.ux - midUx) * cw - cw * 0.5f;
            p.y = centerY + (s.uy - midUy) * cw - ch * 0.5f;
            p.angle = s.deg * kPi / 180.0f;
            p.zIndex = 10; // Uniform zIndex across independent fans prevents false cross-pile blocking
            p.fanDirX = s.fanX;
            p.fanDirY = s.fanY;
            p.customFanStepUp = fanU * cw;
            p.customFanStepDown = fanU * cw * 0.5f;
            lastLayoutZones_.push_back(zIdx);
        }
        return Value(label);
    });

    evaluator_.registerFunction("layout_gen_layered", [this, statelessMix](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        constexpr float kPi = 3.14159265358979323846f;
        const uint32_t lseed = (args.size() >= 1)
            ? static_cast<uint32_t>(std::max(0.0, args[0].asNumber(boundCtx_ ? static_cast<double>(boundCtx_->layoutSeed) : 2026.0)))
            : (boundCtx_ ? boundCtx_->layoutSeed : kDefaultSeed);
        const int targetCards = (args.size() >= 2) ? std::clamp(args[1].asInt(30), 12, 56) : 30;
        const int maxLayers = (args.size() >= 3) ? std::clamp(args[2].asInt(4), 2, 6) : 4;
        std::string mode = (args.size() >= 4) ? args[3].asString() : "cascade";
        for (char& ch : mode) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));

        auto sInt = [&](uint32_t idx, int lo, int hi) -> int {
            if (hi < lo) std::swap(lo, hi);
            uint32_t span = static_cast<uint32_t>(hi - lo) + 1u;
            return lo + static_cast<int>(statelessMix(lseed, idx) % span);
        };
        auto sFloat = [&](uint32_t idx) -> float {
            return static_cast<float>(statelessMix(lseed, idx) & 0x00FFFFFFu) / 16777216.0f;
        };

        layoutSlots_.clear();
        layoutNonOccluding_ = false;

        if (mode == "pagoda") {
            // True Constructive 3D Stacked Pagoda Generator (Mahjong Infinite)
            // Synthesizes a symmetric footprint on a half-card grid, then extrudes supported upper layers
            // to an exact multiple of 4 (36..52) with zero floating cards and zero same-layer overlap.
            const int exactTarget = std::clamp((targetCards / 4) * 4, 24, 52);
            const int symMode = sInt(501, 0, 3); // 0=quad, 1=bilateral, 2=radial_pagoda, 3=procedural_turtle
            const int elevStyle = sInt(502, 0, 3); // 0=central_peak, 1=twin_peaks, 2=ring_citadel, 3=stepped_terrace

            if (symMode == 3) {
                // Procedural Shanghai TURTLE Family: iconic tapered oval shell + protruding head/tail wings
                // + optional corner legs + 3-4 stepped concentric dome tiers + seeded crown (exact multiple of 4).
                const float stepX = 0.58f;
                const float stepY = 0.78f;
                const bool wideShell = (exactTarget >= 44) && (sInt(503, 0, 1) == 1);
                const bool hasLegs = (sInt(504, 0, 1) == 1);
                const bool doubleWing = (sInt(505, 0, 2) == 0);
                const int crownStyle = sInt(506, 0, 2); // 0=2x2 cap, 1=2x1 spine, 2=4-card diamond

                std::vector<LayoutSlot> built;
                auto addPairX = [&](float gx, float gy, int L) {
                    const float offX = -0.10f * static_cast<float>(L);
                    const float offY = -0.12f * static_cast<float>(L);
                    built.push_back({-gx * stepX + offX, gy * stepY + offY, 0.0f, L * 10});
                    built.push_back({ gx * stepX + offX, gy * stepY + offY, 0.0f, L * 10});
                };

                // Layer 0: Tapered oval shell base (compact 14-card shell when exactTarget <= 26, full 24-32 card shell for Mahjong)
                if (exactTarget <= 26) {
                    // Compact Mini-Turtle (14 base + 6 dome + 4 crown = 24 cards)
                    for (int c = 0; c < 2; ++c) addPairX(1.0f + c * 2.0f, 0.0f, 0);
                    addPairX(5.0f, 0.0f, 0); // Iconic Head & Tail
                    for (int c = 0; c < 2; ++c) {
                        addPairX(1.0f + c * 2.0f, -2.0f, 0);
                        addPairX(1.0f + c * 2.0f,  2.0f, 0);
                    }
                    // Layer 1 (dome: 6 cards)
                    addPairX(1.0f, -1.0f, 1);
                    addPairX(1.0f,  1.0f, 1);
                    addPairX(3.0f,  0.0f, 1);
                    // Layer 2 (crown: 4 cards)
                    if (crownStyle == 2) {
                        addPairX(2.0f, 0.0f, 2);
                        built.push_back({-0.20f, -2.0f * stepY - 0.24f, 0.0f, 20});
                        built.push_back({-0.20f,  2.0f * stepY - 0.24f, 0.0f, 20});
                    } else {
                        addPairX(1.0f, -1.0f, 2);
                        addPairX(1.0f,  1.0f, 2);
                    }
                    while (static_cast<int>(built.size()) > exactTarget) built.pop_back();
                    while (built.size() % 4 != 0) built.pop_back();
                    layoutSlots_ = std::move(built);
                    return Value(std::string("TURTLE PAGODA"));
                }

                const int midCols = wideShell ? 4 : 3; // half-count (6 or 8 wide)
                const int outCols = std::max(2, midCols - 1);
                // Center row (gy = 0): shell + protruding head/tail tips
                for (int c = 0; c < midCols; ++c) addPairX(1.0f + c * 2.0f, 0.0f, 0);
                // Iconic Head & Tail protruding symmetrically left & right
                addPairX(1.0f + midCols * 2.0f, 0.0f, 0);
                if (doubleWing && exactTarget >= 48) {
                    addPairX(1.0f + (midCols + 1) * 2.0f, 0.0f, 0);
                }
                // Inner flanks (gy = +-2)
                for (int c = 0; c < midCols; ++c) {
                    addPairX(1.0f + c * 2.0f, -2.0f, 0);
                    addPairX(1.0f + c * 2.0f,  2.0f, 0);
                }
                // Outer shell top/bottom (gy = +-4) + optional 4 corner turtle legs
                for (int c = 0; c < outCols; ++c) {
                    addPairX(1.0f + c * 2.0f, -4.0f, 0);
                    addPairX(1.0f + c * 2.0f,  4.0f, 0);
                }
                if (hasLegs && static_cast<int>(built.size()) + 4 <= exactTarget - 12) {
                    addPairX(1.0f + outCols * 2.0f, -4.0f, 0);
                    addPairX(1.0f + outCols * 2.0f,  4.0f, 0);
                }

                // Layer 1: Upper shell dome (centered, leaving outer rim + head/tail/legs exposed)
                const int domeCols = std::max(2, midCols - 1);
                for (int c = 0; c < domeCols && static_cast<int>(built.size()) + 4 <= exactTarget - 4; ++c) {
                    addPairX(1.0f + c * 2.0f, -1.0f, 1);
                    addPairX(1.0f + c * 2.0f,  1.0f, 1);
                }

                // Layer 2: Inner shell ridge (2x2 or 3x2)
                const int ridgeCols = (exactTarget >= 44 && domeCols >= 3) ? 2 : 1;
                for (int c = 0; c < ridgeCols && static_cast<int>(built.size()) + 4 <= exactTarget - 2; ++c) {
                    addPairX(1.0f + c * 2.0f, -1.0f, 2);
                    addPairX(1.0f + c * 2.0f,  1.0f, 2);
                }

                // Layer 3: Turtle Crown (exact fill to exactTarget multiple of 4)
                if (crownStyle == 0 && static_cast<int>(built.size()) + 4 <= exactTarget) {
                    addPairX(1.0f, -1.0f, 3);
                    addPairX(1.0f,  1.0f, 3);
                } else if (crownStyle == 2 && static_cast<int>(built.size()) + 4 <= exactTarget) {
                    addPairX(2.0f, 0.0f, 3);
                    built.push_back({-0.30f, -2.0f * stepY - 0.36f, 0.0f, 30});
                    built.push_back({-0.30f,  2.0f * stepY - 0.36f, 0.0f, 30});
                } else if (static_cast<int>(built.size()) + 2 <= exactTarget) {
                    addPairX(1.0f, 0.0f, 3);
                }

                while (static_cast<int>(built.size()) > exactTarget) built.pop_back();
                while (built.size() % 4 != 0) built.pop_back();
                layoutSlots_ = std::move(built);
                return Value(std::string(doubleWing ? "WINGED TURTLE" : (hasLegs ? "ROYAL TURTLE" : "TURTLE PAGODA")));
            }

            if (symMode == 2) {
                // Procedural Radial Pagoda Stack (guaranteed zero same-layer overlap -> 100% solvable!)
                const int spokes = (exactTarget <= 26) ? 8 : (sInt(503, 5, 7)) * 2; // 8 (compact) or 10/12/14 outer spokes
                const int innerN = (exactTarget <= 26) ? 4 : ((spokes >= 14) ? 8 : 6); // 4, 6, or 8 inner ring cards (strictly even)
                // Mathematically guarantee inner-edge chord >= 1.16 > 1.0 and ring separation >= 1.54 > 1.40
                const float rIn = 0.66f + 0.58f / std::sin(kPi / static_cast<float>(innerN));
                const float rOut = std::max(rIn + 1.54f, 0.66f + 0.58f / std::sin(kPi / static_cast<float>(spokes)));
                const float twist = (sFloat(505) - 0.5f) * 24.0f;
                std::vector<LayoutSlot> built;

                // Layer 0 (z = 0): wide outer ring + well-separated inner ring (zero same-layer overlap)
                for (int i = 0; i < spokes; ++i) {
                    const float deg = -90.0f + static_cast<float>(i) * (360.0f / static_cast<float>(spokes));
                    const float th = deg * kPi / 180.0f;
                    built.push_back({std::cos(th) * rOut, std::sin(th) * rOut, deg + 90.0f, 0});
                }
                for (int i = 0; i < innerN; ++i) {
                    const float deg = -90.0f + twist + static_cast<float>(i) * (360.0f / static_cast<float>(innerN));
                    const float th = deg * kPi / 180.0f;
                    built.push_back({std::cos(th) * rIn, std::sin(th) * rIn, deg + 90.0f, 0});
                }

                // Layer 1 (z = 10): stacked symmetrically over outer ring with clean 3D peek-out
                for (int i = 0; i < spokes / 2 && static_cast<int>(built.size()) + 2 <= exactTarget; ++i) {
                    const int opp = i + spokes / 2;
                    const float degA = -90.0f + static_cast<float>(i) * (360.0f / static_cast<float>(spokes));
                    const float degB = -90.0f + static_cast<float>(opp) * (360.0f / static_cast<float>(spokes));
                    const float thA = degA * kPi / 180.0f;
                    const float thB = degB * kPi / 180.0f;
                    built.push_back({std::cos(thA) * rOut - 0.11f, std::sin(thA) * rOut - 0.12f, degA + 90.0f, 10});
                    built.push_back({std::cos(thB) * rOut - 0.11f, std::sin(thB) * rOut - 0.12f, degB + 90.0f, 10});
                }

                // Layer 2 (z = 20): stacked symmetrically over inner ring
                for (int i = 0; i < innerN / 2 && static_cast<int>(built.size()) + 2 <= exactTarget; ++i) {
                    const int opp = i + innerN / 2;
                    const float degA = -90.0f + twist + static_cast<float>(i) * (360.0f / static_cast<float>(innerN));
                    const float degB = -90.0f + twist + static_cast<float>(opp) * (360.0f / static_cast<float>(innerN));
                    const float thA = degA * kPi / 180.0f;
                    const float thB = degB * kPi / 180.0f;
                    built.push_back({std::cos(thA) * rIn - 0.20f, std::sin(thA) * rIn - 0.22f, degA + 90.0f, 20});
                    built.push_back({std::cos(thB) * rIn - 0.20f, std::sin(thB) * rIn - 0.22f, degB + 90.0f, 20});
                }

                // Layer 3 (z = 30): optional 4-card outer compass capstones if target allows
                if (maxLayers >= 4 && static_cast<int>(built.size()) + 4 <= exactTarget) {
                    for (int k = 0; k < 4; ++k) {
                        const float deg = -90.0f + static_cast<float>(k) * 90.0f;
                        const float th = deg * kPi / 180.0f;
                        built.push_back({std::cos(th) * rOut - 0.22f, std::sin(th) * rOut - 0.24f, deg + 90.0f, 30});
                    }
                }

                // Trim to exact multiple of 4
                while (built.size() % 4 != 0) built.pop_back();
                layoutSlots_ = std::move(built);
                return Value(std::string("RADIAL PAGODA"));
            }

            // Half-card integer grid: coords in [-halfW..halfW] x [-halfH..halfH]
            // Same-layer non-overlap constraint: |dx| >= 2 OR |dy| >= 2
            const int halfW = sInt(503, 5, 7);
            const int halfH = sInt(504, 3, 4);
            const float stepX = 0.55f;
            const float stepY = 0.75f;

            struct Cell { int gx; int gy; int layer; };
            std::vector<std::vector<Cell>> layers(static_cast<size_t>(maxLayers));

            auto conflicts = [&](const std::vector<Cell>& lay, int gx, int gy) -> bool {
                for (const auto& c : lay) {
                    if (std::abs(c.gx - gx) < 2 && std::abs(c.gy - gy) < 2) return true;
                }
                return false;
            };

            // Layer 0: Synthesize symmetric non-overlapping base footprint
            const int baseTarget = (exactTarget <= 26)
                ? sInt(505, 12, 16)
                : std::min(exactTarget - 12, sInt(505, 20, 28));
            const int baseTarget4 = (baseTarget / 4) * 4;
            const bool quad = (symMode == 0);
            const bool hollowCenter = (elevStyle == 2) || (sInt(506, 0, 3) == 0);

            struct Cand { int gx; int gy; float score; };
            std::vector<Cand> baseCands;
            const int xStart = quad ? 1 : 0;
            const int yStart = quad ? 1 : -halfH;
            for (int gy = yStart; gy <= halfH; gy += 2) {
                for (int gx = xStart; gx <= halfW; gx += 2) {
                    if (hollowCenter && std::abs(gx) <= 1 && std::abs(gy) <= 1) continue;
                    const float dist = std::sqrt(static_cast<float>(gx * gx + gy * gy));
                    float sc = 0.0f;
                    if (elevStyle == 0) sc = -dist * 0.6f; // compact core
                    else if (elevStyle == 1) sc = -std::abs(static_cast<float>(gx) - 3.5f) * 0.7f - std::abs(static_cast<float>(gy)) * 0.4f; // twin wings
                    else if (elevStyle == 2) sc = -std::abs(dist - 4.2f) * 0.8f; // ring citadel
                    else sc = -static_cast<float>(std::abs(gy)) * 0.5f; // terrace
                    sc += sFloat(static_cast<uint32_t>(600 + (gx + 16) * 37 + (gy + 16) * 13)) * 2.2f;
                    baseCands.push_back({gx, gy, sc});
                }
            }
            std::sort(baseCands.begin(), baseCands.end(), [](const Cand& a, const Cand& b) { return a.score > b.score; });

            for (const auto& c : baseCands) {
                if (static_cast<int>(layers[0].size()) >= baseTarget4) break;
                std::vector<std::pair<int, int>> symPts;
                symPts.push_back({c.gx, c.gy});
                if (c.gx != 0) symPts.push_back({-c.gx, c.gy});
                if (quad && c.gy != 0) {
                    symPts.push_back({c.gx, -c.gy});
                    if (c.gx != 0) symPts.push_back({-c.gx, -c.gy});
                }
                if (static_cast<int>(layers[0].size() + symPts.size()) > exactTarget) continue;
                bool ok = true;
                for (const auto& pt : symPts) {
                    if (conflicts(layers[0], pt.first, pt.second)) { ok = false; break; }
                }
                if (ok) {
                    for (const auto& pt : symPts) layers[0].push_back({pt.first, pt.second, 0});
                }
            }

            int totalPlaced = static_cast<int>(layers[0].size());

            // Layers 1..maxLayers-1: Constructively extrude onto supported anchors from Layer L-1
            for (int L = 1; L < maxLayers && totalPlaced < exactTarget; ++L) {
                const auto& below = layers[static_cast<size_t>(L - 1)];
                if (below.empty()) break;

                auto isSupported = [&](int gx, int gy) -> bool {
                    for (const auto& b : below) {
                        if (std::abs(b.gx - gx) <= 1 && std::abs(b.gy - gy) <= 1) return true;
                    }
                    return false;
                };

                std::vector<Cand> cands;
                for (int gy = (quad ? 1 : -halfH); gy <= halfH; ++gy) {
                    for (int gx = (quad ? 1 : 0); gx <= halfW; ++gx) {
                        if (!isSupported(gx, gy)) continue;
                        const float dist = std::sqrt(static_cast<float>(gx * gx + gy * gy));
                        float sc = 0.0f;
                        if (elevStyle == 0) sc = -dist * 0.8f;
                        else if (elevStyle == 1) sc = -std::abs(static_cast<float>(gx) - 3.0f) * 0.9f - std::abs(static_cast<float>(gy)) * 0.5f;
                        else if (elevStyle == 2) sc = dist * 0.5f;
                        else sc = -static_cast<float>(std::abs(gy)) * 0.6f;
                        sc += sFloat(static_cast<uint32_t>(1200 + L * 251 + (gx + 16) * 29 + (gy + 16) * 17)) * 1.9f;
                        cands.push_back({gx, gy, sc});
                    }
                }
                std::sort(cands.begin(), cands.end(), [](const Cand& a, const Cand& b) { return a.score > b.score; });

                const int layerCap = std::max(4, static_cast<int>(below.size()) * 2 / 3);
                for (const auto& c : cands) {
                    if (totalPlaced >= exactTarget || static_cast<int>(layers[static_cast<size_t>(L)].size()) >= layerCap) break;
                    std::vector<std::pair<int, int>> symPts;
                    symPts.push_back({c.gx, c.gy});
                    if (c.gx != 0) symPts.push_back({-c.gx, c.gy});
                    if (quad && c.gy != 0) {
                        symPts.push_back({c.gx, -c.gy});
                        if (c.gx != 0) symPts.push_back({-c.gx, -c.gy});
                    }
                    if (totalPlaced + static_cast<int>(symPts.size()) > exactTarget) continue;
                    bool ok = true;
                    for (const auto& pt : symPts) {
                        if (!isSupported(pt.first, pt.second) || conflicts(layers[static_cast<size_t>(L)], pt.first, pt.second)) {
                            ok = false; break;
                        }
                    }
                    if (ok) {
                        for (const auto& pt : symPts) {
                            layers[static_cast<size_t>(L)].push_back({pt.first, pt.second, L});
                            ++totalPlaced;
                        }
                    }
                }
            }

            // Emit slots in layer order with 3D pagoda peek-out offset
            for (int L = 0; L < maxLayers; ++L) {
                const float offX = -0.10f * static_cast<float>(L);
                const float offY = -0.12f * static_cast<float>(L);
                for (const auto& c : layers[static_cast<size_t>(L)]) {
                    layoutSlots_.push_back({static_cast<float>(c.gx) * stepX + offX,
                                            static_cast<float>(c.gy) * stepY + offY,
                                            0.0f, L * 10});
                }
            }
            while (layoutSlots_.size() % 4 != 0) layoutSlots_.pop_back();

            const char* names[4] = {"PEAK PAGODA", "TWIN PAGODA", "RING CITADEL", "TERRACE STACK"};
            return Value(std::string(quad ? "QUAD " : "WING ") + names[elevStyle]);
        }

        // Default mode == "cascade": Constructive Multi-Layer Cascading DAG (TriPeaks Infinite & Black Hole Infinite)
        // Lower rows sit at higher zIndex so every buried card's top-left corner stays 100% legible!
        const int numRows = std::clamp(maxLayers, 3, 5);
        const int profile = sInt(701, 0, 4); // 0=peaks, 1=valley, 2=diamond/hourglass, 3=twin_islands, 4=stepped_ridge
        const int warp = sInt(702, 0, 3);    // 0=straight, 1=wave, 2=arch, 3=chevron

        // Procedurally synthesize per-row target widths summing to exact targetCards
        std::vector<int> rowCounts(static_cast<size_t>(numRows), 4);
        std::vector<float> rWeights(static_cast<size_t>(numRows), 1.0f);
        for (int r = 0; r < numRows; ++r) {
            const float t = (numRows > 1) ? static_cast<float>(r) / static_cast<float>(numRows - 1) : 0.5f;
            if (profile == 0) rWeights[static_cast<size_t>(r)] = 0.55f + t * 0.95f; // Pyramid / Peaks
            else if (profile == 1) rWeights[static_cast<size_t>(r)] = 1.45f - t * 0.85f; // Inverted Valley
            else if (profile == 2) rWeights[static_cast<size_t>(r)] = 0.75f + (1.0f - std::abs(t - 0.5f) * 2.0f) * 0.85f; // Diamond
            else if (profile == 3) rWeights[static_cast<size_t>(r)] = 0.85f + t * 0.40f; // Twin Islands
            else rWeights[static_cast<size_t>(r)] = 0.90f + sFloat(static_cast<uint32_t>(710 + r)) * 0.45f; // Organic Ridge
        }
        float wSum = 0.0f;
        for (float w : rWeights) wSum += w;
        int sum = 0;
        for (int r = 0; r < numRows; ++r) {
            rowCounts[static_cast<size_t>(r)] = std::max(2, static_cast<int>(std::round(rWeights[static_cast<size_t>(r)] / wSum * static_cast<float>(targetCards))));
            sum += rowCounts[static_cast<size_t>(r)];
        }
        while (sum > targetCards) {
            int maxR = 0;
            for (int r = 1; r < numRows; ++r) if (rowCounts[static_cast<size_t>(r)] > rowCounts[static_cast<size_t>(maxR)]) maxR = r;
            rowCounts[static_cast<size_t>(maxR)]--;
            --sum;
        }
        while (sum < targetCards) {
            int minR = numRows - 1;
            for (int r = 0; r < numRows; ++r) if (rowCounts[static_cast<size_t>(r)] < rowCounts[static_cast<size_t>(minR)]) minR = r;
            rowCounts[static_cast<size_t>(minR)]++;
            ++sum;
        }

        const float dx = 1.04f + sFloat(720) * 0.08f;
        const float dy = 0.62f + sFloat(721) * 0.14f;
        const float waveAmp = 0.24f + sFloat(722) * 0.24f;
        const float waveFreq = (0.75f + sFloat(723) * 0.95f) * 2.0f * kPi;
        const float wavePhase = sFloat(724) * kPi;
        const float archBend = (0.48f + sFloat(725) * 0.32f) * kPi; // 86..144 deg span
        const float chevAmp = 0.22f + sFloat(726) * 0.26f;
        const bool splitCenter = (profile == 3) || (profile == 0 && sInt(727, 0, 2) == 0);
        const float splitGap = splitCenter ? (0.30f + sFloat(728) * 0.30f) : 0.0f;
        int maxRowCnt = 1;
        for (int r = 0; r < numRows; ++r) maxRowCnt = std::max(maxRowCnt, rowCounts[static_cast<size_t>(r)]);
        const float archBaseRad = std::max(2.35f, static_cast<float>(maxRowCnt) * 1.04f / std::max(1.2f, archBend));

        for (int r = 0; r < numRows; ++r) {
            const int cnt = rowCounts[static_cast<size_t>(r)];
            const int zLayer = r * 10;
            const float yBase = (static_cast<float>(r) - 0.5f * static_cast<float>(numRows - 1)) * dy;
            const float rowGap = (r < numRows - 1) ? splitGap * (1.0f - static_cast<float>(r) / static_cast<float>(numRows)) : 0.0f;

            for (int i = 0; i < cnt; ++i) {
                const float u = (cnt > 1) ? (static_cast<float>(i) / static_cast<float>(cnt - 1)) : 0.5f;
                const float centered = static_cast<float>(i) - 0.5f * static_cast<float>(cnt - 1);
                float ux = centered * dx;
                if (rowGap > 0.01f) {
                    ux += (centered < 0.0f) ? -rowGap : (centered > 0.0f ? rowGap : 0.0f);
                }
                float uy = yBase;
                float deg = 0.0f;

                if (warp == 1) {
                    // Continuous Sine Wave
                    const float phase = u * waveFreq + wavePhase;
                    uy += std::sin(phase) * waveAmp;
                    deg = std::clamp(std::cos(phase) * 14.0f, -16.0f, 16.0f);
                } else if (warp == 2) {
                    // Continuous Polar Arch (concentric around shared origin, guaranteed non-cramped arc spacing)
                    const float rad = archBaseRad + static_cast<float>(numRows - 1 - r) * 0.78f;
                    const float th = -kPi * 0.5f + (u - 0.5f) * archBend;
                    ux = std::cos(th) * rad;
                    uy = std::sin(th) * rad + archBaseRad * 0.85f;
                    deg = (th + kPi * 0.5f) * 180.0f / kPi * 0.72f;
                } else if (warp == 3) {
                    // Continuous V-Chevron
                    const float distC = std::abs(u - 0.5f) * 2.0f;
                    uy += (1.0f - distC) * chevAmp * ((profile == 1) ? -1.0f : 1.0f);
                    deg = (u < 0.5f ? -1.0f : 1.0f) * (distC * 9.0f);
                }

                layoutSlots_.push_back({ux, uy, deg, zLayer});
            }
        }

        const char* pNames[5] = {"PEAKS", "VALLEY", "DIAMOND", "TWIN RIDGE", "TERRACE"};
        const char* wNames[4] = {"", "WAVE ", "ARCHED ", "CHEVRON "};
        return Value(std::string(wNames[warp]) + pNames[profile]);
    });

    evaluator_.registerFunction("layout_apply", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 3 || !boundCtx_ || !boundCtx_->piles || layoutSlots_.empty()) return Value(false);
        constexpr float kDegToRad = 3.14159265358979323846f / 180.0f;
        constexpr float kAspect = 1.40f;

        const int firstZone = args[0].asInt(1);
        const float bw = static_cast<float>(args[1].asNumber(boundCtx_->viewportW));
        const float bh = static_cast<float>(args[2].asNumber(boundCtx_->viewportH));
        const float padTop = (args.size() >= 4) ? static_cast<float>(args[3].asNumber(boundCtx_->safeTop + 20.0f)) : (boundCtx_->safeTop + 20.0f);
        const float padBot = (args.size() >= 5) ? static_cast<float>(args[4].asNumber(boundCtx_->safeBottom + 48.0f)) : (boundCtx_->safeBottom + 48.0f);
        const float padX = (args.size() >= 6) ? static_cast<float>(args[5].asNumber(std::max(boundCtx_->safeLeft, boundCtx_->safeRight) + 20.0f))
                                              : (std::max(boundCtx_->safeLeft, boundCtx_->safeRight) + 20.0f);

        const float availW = std::max(180.0f, bw - 2.0f * padX);
        const float availH = std::max(180.0f, bh - padTop - padBot);

        auto computeSlotBounds = [&](const std::vector<LayoutSlot>& slots, float& minX, float& maxX, float& minY, float& maxY) {
            minX = 1e9f; maxX = -1e9f; minY = 1e9f; maxY = -1e9f;
            for (const auto& s : slots) {
                const float rad = s.deg * kDegToRad;
                const float ca = std::abs(std::cos(rad));
                const float sa = std::abs(std::sin(rad));
                const float halfW = 0.5f * ca + 0.5f * kAspect * sa;
                const float halfH = 0.5f * sa + 0.5f * kAspect * ca;
                minX = std::min(minX, s.ux - halfW);
                maxX = std::max(maxX, s.ux + halfW);
                minY = std::min(minY, s.uy - halfH);
                maxY = std::max(maxY, s.uy + halfH);
            }
        };

        // Thresholded silhouette-preserving compaction for non-occluding layouts (layout_preset)
        std::vector<LayoutSlot> fittedSlots = layoutSlots_;
        float minX = 1e9f, maxX = -1e9f, minY = 1e9f, maxY = -1e9f;
        computeSlotBounds(fittedSlots, minX, maxX, minY, maxY);

        if (layoutNonOccluding_ && fittedSlots.size() >= 2) {
            const float initSpanW = std::max(1.0f, maxX - minX);
            const float initSpanH = std::max(kAspect, maxY - minY);
            const float initCw = std::min(availW / initSpanW, availH / initSpanH);
            if (initCw < 104.0f || initSpanW > 9.2f || initSpanH > 7.4f) {
                const float midX = 0.5f * (minX + maxX);
                const float midY = 0.5f * (minY + maxY);
                const float pad = 0.12f;
                const float testW = 1.0f + pad;
                const float testH = kAspect + pad;

                auto hasAnyOverlap = [&](float sx, float sy) -> bool {
                    for (size_t i = 0; i < fittedSlots.size(); ++i) {
                        const float ax = midX + (fittedSlots[i].ux - midX) * sx - testW * 0.5f;
                        const float ay = midY + (fittedSlots[i].uy - midY) * sy - testH * 0.5f;
                        const float aRad = fittedSlots[i].deg * kDegToRad;
                        for (size_t j = i + 1; j < fittedSlots.size(); ++j) {
                            const float bx = midX + (fittedSlots[j].ux - midX) * sx - testW * 0.5f;
                            const float by = midY + (fittedSlots[j].uy - midY) * sy - testH * 0.5f;
                            const float bRad = fittedSlots[j].deg * kDegToRad;
                            if (cardsOverlapOBB(ax, ay, aRad, bx, by, bRad, testW, testH, 0.0f)) {
                                return true;
                            }
                        }
                    }
                    return false;
                };

                // 1) Uniformly shrink inward while maintaining exact silhouette & symmetry
                float bestS = 1.0f;
                if (!hasAnyOverlap(1.0f, 1.0f)) {
                    float lo = 0.55f, hi = 1.0f;
                    for (int step = 0; step < 10; ++step) {
                        const float mid = 0.5f * (lo + hi);
                        if (hasAnyOverlap(mid, mid)) lo = mid;
                        else { hi = mid; bestS = mid; }
                    }
                    // 2) Gently tighten the bottleneck axis if additional slack remains
                    float sx = bestS, sy = bestS;
                    if (availW / initSpanW < availH / initSpanH) {
                        float axLo = bestS * 0.78f, axHi = bestS;
                        for (int step = 0; step < 8; ++step) {
                            const float mid = 0.5f * (axLo + axHi);
                            if (hasAnyOverlap(mid, sy)) axLo = mid;
                            else { axHi = mid; sx = mid; }
                        }
                    } else {
                        float ayLo = bestS * 0.78f, ayHi = bestS;
                        for (int step = 0; step < 8; ++step) {
                            const float mid = 0.5f * (ayLo + ayHi);
                            if (hasAnyOverlap(sx, mid)) ayLo = mid;
                            else { ayHi = mid; sy = mid; }
                        }
                    }
                    if (sx < 0.995f || sy < 0.995f) {
                        for (auto& s : fittedSlots) {
                            s.ux = midX + (s.ux - midX) * sx;
                            s.uy = midY + (s.uy - midY) * sy;
                        }
                        computeSlotBounds(fittedSlots, minX, maxX, minY, maxY);
                    }
                }
            }
        }

        const float spanW = std::max(1.0f, maxX - minX);
        const float spanH = std::max(kAspect, maxY - minY);
        const float cw = std::clamp(std::min(availW / spanW, availH / spanH), 34.0f, 152.0f);
        const float ch = std::round(cw * kAspect);
        boundCtx_->cardW = cw;
        boundCtx_->cardH = ch;

        const float centerX = padX + availW * 0.5f;
        const float centerY = padTop + availH * 0.5f;
        const float midUx = 0.5f * (minX + maxX);
        const float midUy = 0.5f * (minY + maxY);

        lastLayoutZones_.clear();
        lastLayoutTopY_ = centerY + (minY - midUy) * cw;
        lastLayoutBotY_ = centerY + (maxY - midUy) * cw;

        for (size_t i = 0; i < fittedSlots.size(); ++i) {
            const int zIdx = firstZone + static_cast<int>(i);
            if (!validZone(boundCtx_, zIdx)) break;
            const auto& s = fittedSlots[i];
            Pile& p = (*boundCtx_->piles)[static_cast<size_t>(zIdx)];
            p.x = centerX + (s.ux - midUx) * cw - cw * 0.5f;
            p.y = centerY + (s.uy - midUy) * cw - ch * 0.5f;
            p.angle = s.deg * kDegToRad;
            p.zIndex = s.z;
            lastLayoutZones_.push_back(zIdx);
        }
        return Value(true);
    });

    evaluator_.registerFunction("layout_snap_dock", [this](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (!boundCtx_ || !boundCtx_->piles) return Value(0.0);
        const float padTop = (args.size() >= 1) ? static_cast<float>(args[0].asNumber(boundCtx_->safeTop + 20.0f)) : (boundCtx_->safeTop + 20.0f);
        const float padBot = (args.size() >= 2) ? static_cast<float>(args[1].asNumber(boundCtx_->safeBottom + 48.0f)) : (boundCtx_->safeBottom + 48.0f);
        const float bh = (args.size() >= 3) ? static_cast<float>(args[2].asNumber(boundCtx_->viewportH)) : boundCtx_->viewportH;
        const float gapRatio = (args.size() >= 4) ? static_cast<float>(args[3].asNumber(0.22)) : 0.22f;

        const float ch = std::max(40.0f, boundCtx_->cardH);
        const float maxDockY = bh - padBot - ch;
        if (lastLayoutZones_.empty() || lastLayoutBotY_ <= lastLayoutTopY_) {
            return Value(static_cast<double>(maxDockY));
        }

        const float gap = std::clamp(ch * gapRatio, 14.0f, 34.0f);
        const float tabH = lastLayoutBotY_ - lastLayoutTopY_;
        const float totalH = tabH + gap + ch;
        const float availH = std::max(ch, bh - padTop - padBot);
        const float targetTop = padTop + std::max(0.0f, (availH - totalH) * 0.5f);
        const float dy = targetTop - lastLayoutTopY_;

        if (std::abs(dy) > 0.5f) {
            for (int zIdx : lastLayoutZones_) {
                if (validZone(boundCtx_, zIdx)) {
                    (*boundCtx_->piles)[static_cast<size_t>(zIdx)].y += dy;
                }
            }
            lastLayoutTopY_ += dy;
            lastLayoutBotY_ += dy;
        }

        const float dockY = std::min(maxDockY, lastLayoutBotY_ + gap);
        return Value(static_cast<double>(dockY));
    });
}

// --- Hook Invocations ---

Value ScriptRuleEngine::invokeHook(const std::string& name, const std::vector<Value>& args) {
    auto it = boundCallables_.find(name);
    if (it != boundCallables_.end() && it->second.isFunction()) {
        return evaluator_.invokeCallable(it->second, args);
    }
    return evaluator_.callFunction(name, args);
}

bool ScriptRuleEngine::invokeOnConfigure(ScriptBoardContext& ctx, uint32_t layoutSeed) {
    if (!hasOnConfigure_) return false;
    bindContext(&ctx);
    Value res = invokeHook("on_configure", {Value(static_cast<double>(layoutSeed))});
    bindContext(nullptr);
    return res.asBoolean(true);
}

bool ScriptRuleEngine::invokeOnDeal(ScriptBoardContext& ctx) {
    if (!hasOnDeal_) return false;
    bindContext(&ctx);
    Value res = invokeHook("on_deal");
    bindContext(nullptr);
    return res.asBoolean(true);
}

bool ScriptRuleEngine::invokeCanPick(ScriptBoardContext& ctx, uint8_t zoneIdx, size_t cardIdx) {
    if (!hasCanPick_) return false;
    bindContext(&ctx);
    Value res = invokeHook("can_pick", {Value(static_cast<int>(zoneIdx)), Value(static_cast<int>(cardIdx))});
    bindContext(nullptr);
    return res.asBoolean(false);
}

bool ScriptRuleEngine::invokeCanDrop(ScriptBoardContext& ctx, uint8_t fromZone, size_t cardIdx, uint8_t toZone) {
    if (!hasCanDrop_) return false;
    bindContext(&ctx);
    Value res = invokeHook("can_drop", {
        Value(static_cast<int>(fromZone)),
        Value(static_cast<int>(cardIdx)),
        Value(static_cast<int>(toZone))
    });
    bindContext(nullptr);
    return res.asBoolean(false);
}

bool ScriptRuleEngine::invokeOnDrop(ScriptBoardContext& ctx, uint8_t fromZone, size_t cardIdx, uint8_t toZone) {
    if (!hasOnDrop_) return false;
    bindContext(&ctx);
    Value res = invokeHook("on_drop", {
        Value(static_cast<int>(fromZone)),
        Value(static_cast<int>(cardIdx)),
        Value(static_cast<int>(toZone))
    });
    bindContext(nullptr);
    return res.asBoolean(false);
}

bool ScriptRuleEngine::invokeCanTarget(ScriptBoardContext& ctx, uint8_t fromZone, size_t fromIdx, uint8_t toZone, size_t toIdx) {
    if (!hasCanTarget_) return false;
    bindContext(&ctx);
    Value res = invokeHook("can_target", {
        Value(static_cast<int>(fromZone)),
        Value(static_cast<int>(fromIdx)),
        Value(static_cast<int>(toZone)),
        Value(static_cast<int>(toIdx))
    });
    bindContext(nullptr);
    return res.asBoolean(false);
}

bool ScriptRuleEngine::invokeOnTarget(ScriptBoardContext& ctx, uint8_t fromZone, size_t fromIdx, uint8_t toZone, size_t toIdx) {
    if (!hasOnTarget_) return false;
    bindContext(&ctx);
    Value res = invokeHook("on_target", {
        Value(static_cast<int>(fromZone)),
        Value(static_cast<int>(fromIdx)),
        Value(static_cast<int>(toZone)),
        Value(static_cast<int>(toIdx))
    });
    bindContext(nullptr);
    return res.asBoolean(true);
}

bool ScriptRuleEngine::invokeOnCardClick(ScriptBoardContext& ctx, uint8_t zoneIdx, size_t cardIdx) {
    if (!hasOnCardClick_) return false;
    bindContext(&ctx);
    Value res = invokeHook("on_card_click", {
        Value(static_cast<int>(zoneIdx)),
        Value(static_cast<int>(cardIdx))
    });
    bindContext(nullptr);
    return res.asBoolean(true);
}

bool ScriptRuleEngine::invokeOnStockClick(ScriptBoardContext& ctx) {
    if (!hasOnStockClick_) return false;
    bindContext(&ctx);
    Value res = invokeHook("on_stock_click");
    bindContext(nullptr);
    return res.asBoolean(true);
}

bool ScriptRuleEngine::invokeOnTurnEnd(ScriptBoardContext& ctx) {
    if (!hasOnTurnEnd_) return false;
    bindContext(&ctx);
    Value res = invokeHook("on_turn_end");
    bindContext(nullptr);
    return res.asBoolean(true);
}

bool ScriptRuleEngine::invokeOnVictory(ScriptBoardContext& ctx) {
    if (!hasOnVictory_) return false;
    bindContext(&ctx);
    Value res = invokeHook("on_victory");
    bindContext(nullptr);
    return res.asBoolean(true);
}

bool ScriptRuleEngine::invokeOnDemoStep(ScriptBoardContext& ctx) {
    if (!hasOnDemoStep_) return false;
    bindContext(&ctx);
    Value res = invokeHook("on_demo_step");
    bindContext(nullptr);
    return res.asBoolean(false);
}

bool ScriptRuleEngine::invokeOnLayout(ScriptBoardContext& ctx, float boardW, float boardH) {
    if (!hasOnLayout_) return false;
    bindContext(&ctx);
    Value res = invokeHook("on_layout", {
        Value(static_cast<double>(boardW)),
        Value(static_cast<double>(boardH))
    });
    bindContext(nullptr);
    return res.asBoolean(true);
}

bool ScriptRuleEngine::invokeOnCardAction(ScriptBoardContext& ctx, const std::string& actionId) {
    if (!hasOnCardAction_) return false;
    bindContext(&ctx);
    Value res = invokeHook("on_card_action", {Value(actionId)});
    bindContext(nullptr);
    return res.asBoolean(true);
}

std::string ScriptRuleEngine::invokeGetLayoutFamily(ScriptBoardContext& ctx, uint32_t layoutSeed) {
    if (!hasGetLayoutFamily_) return {};
    bindContext(&ctx);
    Value res = invokeHook("get_layout_family", {Value(static_cast<double>(layoutSeed))});
    bindContext(nullptr);
    return res.isString() ? res.asString() : std::string{};
}

bool ScriptRuleEngine::invokeNamedAction(ScriptBoardContext& ctx, const std::string& fnName) {
    if (!loaded_ || fnName.empty()) return false;
    bindContext(&ctx);
    Value res = invokeHook(fnName);
    bindContext(nullptr);
    return res.asBoolean(true);
}

GameStatus ScriptRuleEngine::invokeGetStatus(ScriptBoardContext& ctx) {
    if (!hasGetStatus_) return GameStatus::Playing;
    bindContext(&ctx);
    Value res = invokeHook("get_status");
    bindContext(nullptr);
    const std::string& s = res.asString();
    if (s == "victory" || s == "win") return GameStatus::Victory;
    if (s == "defeat" || s == "loss" || s == "lose") return GameStatus::Defeat;
    return GameStatus::Playing;
}

int32_t ScriptRuleEngine::invokeEvalHeuristic(ScriptBoardContext& ctx) {
    if (!hasEvalHeuristic_) return 0;
    bindContext(&ctx);
    Value res = invokeHook("eval_heuristic");
    bindContext(nullptr);
    return res.asInt(0);
}

std::vector<std::string> ScriptRuleEngine::invokeSolverActions(ScriptBoardContext& ctx) {
    std::vector<std::string> out;
    if (!hasSolverActions_) return out;
    bindContext(&ctx);
    Value res = invokeHook("solver_actions");
    bindContext(nullptr);
    if (res.isList()) {
        for (const auto& item : res.asList()) {
            if (item.isString() && !item.asString().empty()) {
                out.push_back(item.asString());
            }
        }
    }
    return out;
}

std::string ScriptRuleEngine::invokeDescribeMove(ScriptBoardContext& ctx,
                                                 const std::string& action,
                                                 uint8_t fromZone,
                                                 uint8_t toZone,
                                                 size_t cardIdx) {
    if (!hasDescribeMove_) return {};
    bindContext(&ctx);
    Value res = invokeHook("describe_move", {
        Value(action),
        Value(static_cast<int>(fromZone)),
        Value(static_cast<int>(toZone)),
        Value(static_cast<int>(cardIdx))
    });
    bindContext(nullptr);
    return res.isString() ? res.asString() : std::string{};
}

// --- Atomic BoardOp Apply / Revert ---

bool ScriptRuleEngine::applyOp(ScriptBoardContext& ctx, const BoardOp& op) {
    switch (op.type) {
        case BoardOpType::MoveCards: {
            if (!validZone(&ctx, op.fromPile) || !validZone(&ctx, op.toPile)) return false;
            auto& src = (*ctx.piles)[op.fromPile].cards;
            auto& dstPile = (*ctx.piles)[op.toPile];
            auto& dst = dstPile.cards;
            if (op.cardIdx > src.size() || op.cardIdx + op.count > src.size()) return false;
            std::vector<Card> movedSlice(src.begin() + op.cardIdx, src.begin() + op.cardIdx + op.count);
            src.erase(src.begin() + op.cardIdx, src.begin() + op.cardIdx + op.count);
            const size_t insertIdx = op.nextBool ? 0 : dst.size();
            dst.insert(dst.begin() + insertIdx, movedSlice.begin(), movedSlice.end());
            const bool isFoundationRunSweep = (op.count >= 4 && dstPile.type == PileType::Foundation);
            for (size_t k = 0; k < op.count; ++k) {
                auto& movedCard = dst[insertIdx + k];
                movedCard.targetX = dstPile.x;
                movedCard.targetY = dstPile.y;
                movedCard.targetAngle = dstPile.angle;
                if (isFoundationRunSweep) {
                    movedCard.elevation = 0.0f;
                    movedCard.animDelaySec = 0.22f + static_cast<float>(k) * 0.052f;
                    movedCard.dealSoundPending = true;
                } else {
                    movedCard.elevation = std::max(movedCard.elevation, 9.0f);
                }
            }
            return true;
        }
        case BoardOpType::FlipCard: {
            if (!validCard(&ctx, op.fromPile, static_cast<int>(op.cardIdx))) return false;
            auto& card = (*ctx.piles)[op.fromPile].cards[op.cardIdx];
            const bool wasFaceUp = card.faceUp;
            card.faceUp = op.nextBool;
            if (!wasFaceUp && op.nextBool) {
                constexpr float kPi = 3.14159265358979323846f;
                card.flipAngle = kPi;
                card.elevation = std::max(card.elevation, 9.0f);
            } else if (wasFaceUp && !op.nextBool) {
                card.flipAngle = 0.0f;
            }
            return true;
        }
        case BoardOpType::RemoveCard: {
            if (!validCard(&ctx, op.fromPile, static_cast<int>(op.cardIdx))) return false;
            auto& cards = (*ctx.piles)[op.fromPile].cards;
            cards.erase(cards.begin() + op.cardIdx);
            return true;
        }
        case BoardOpType::SpawnCard: {
            if (!validZone(&ctx, op.toPile)) return false;
            auto& cards = (*ctx.piles)[op.toPile].cards;
            size_t insertPos = std::min(static_cast<size_t>(op.cardIdx), cards.size());
            cards.insert(cards.begin() + insertPos, op.snapshotCard);
            return true;
        }
        case BoardOpType::SetCardStat: {
            if (!validCard(&ctx, op.fromPile, static_cast<int>(op.cardIdx))) return false;
            (*ctx.piles)[op.fromPile].cards[op.cardIdx].setStat(op.key, op.nextInt);
            return true;
        }
        case BoardOpType::AddCardTag: {
            if (!validCard(&ctx, op.fromPile, static_cast<int>(op.cardIdx))) return false;
            (*ctx.piles)[op.fromPile].cards[op.cardIdx].addTag(op.key);
            return true;
        }
        case BoardOpType::RemoveCardTag: {
            if (!validCard(&ctx, op.fromPile, static_cast<int>(op.cardIdx))) return false;
            (*ctx.piles)[op.fromPile].cards[op.cardIdx].removeTag(op.key);
            return true;
        }
        case BoardOpType::SetGlobalStat: {
            if (!ctx.blackboard) return false;
            ctx.blackboard->setInt(op.key, op.nextInt);
            return true;
        }
        case BoardOpType::SetGlobalStr: {
            if (!ctx.blackboard) return false;
            ctx.blackboard->setStr(op.key, op.nextStr);
            return true;
        }
        case BoardOpType::AddScore: {
            if (!ctx.score) return false;
            *ctx.score += op.nextInt;
            return true;
        }
        case BoardOpType::ShuffleZone: {
            if (!validZone(&ctx, op.fromPile)) return false;
            (*ctx.piles)[op.fromPile].cards = op.nextCards;
            return true;
        }
    }
    return false;
}

bool ScriptRuleEngine::revertOp(ScriptBoardContext& ctx, const BoardOp& op) {
    switch (op.type) {
        case BoardOpType::MoveCards: {
            if (!validZone(&ctx, op.fromPile) || !validZone(&ctx, op.toPile)) return false;
            auto& src = (*ctx.piles)[op.fromPile].cards;
            auto& dst = (*ctx.piles)[op.toPile].cards;
            if (dst.size() < op.count) return false;
            size_t dstStart = op.nextBool ? 0 : (dst.size() - op.count);
            std::vector<Card> movedSlice(dst.begin() + dstStart, dst.begin() + dstStart + op.count);
            dst.erase(dst.begin() + dstStart, dst.begin() + dstStart + op.count);
            size_t insertPos = std::min(static_cast<size_t>(op.cardIdx), src.size());
            src.insert(src.begin() + insertPos, movedSlice.begin(), movedSlice.end());
            return true;
        }
        case BoardOpType::FlipCard: {
            if (!validCard(&ctx, op.fromPile, static_cast<int>(op.cardIdx))) return false;
            auto& card = (*ctx.piles)[op.fromPile].cards[op.cardIdx];
            card.faceUp = op.prevBool;
            if (!op.prevBool) {
                card.flipAngle = 0.0f;
            }
            return true;
        }
        case BoardOpType::RemoveCard: {
            if (!validZone(&ctx, op.fromPile)) return false;
            auto& cards = (*ctx.piles)[op.fromPile].cards;
            size_t insertPos = std::min(static_cast<size_t>(op.cardIdx), cards.size());
            cards.insert(cards.begin() + insertPos, op.snapshotCard);
            return true;
        }
        case BoardOpType::SpawnCard: {
            if (!validCard(&ctx, op.toPile, static_cast<int>(op.cardIdx))) return false;
            auto& cards = (*ctx.piles)[op.toPile].cards;
            cards.erase(cards.begin() + op.cardIdx);
            return true;
        }
        case BoardOpType::SetCardStat: {
            if (!validCard(&ctx, op.fromPile, static_cast<int>(op.cardIdx))) return false;
            (*ctx.piles)[op.fromPile].cards[op.cardIdx].setStat(op.key, op.prevInt);
            return true;
        }
        case BoardOpType::AddCardTag: {
            if (!validCard(&ctx, op.fromPile, static_cast<int>(op.cardIdx))) return false;
            if (!op.prevBool) {
                (*ctx.piles)[op.fromPile].cards[op.cardIdx].removeTag(op.key);
            }
            return true;
        }
        case BoardOpType::RemoveCardTag: {
            if (!validCard(&ctx, op.fromPile, static_cast<int>(op.cardIdx))) return false;
            if (op.prevBool) {
                (*ctx.piles)[op.fromPile].cards[op.cardIdx].addTag(op.key);
            }
            return true;
        }
        case BoardOpType::SetGlobalStat: {
            if (!ctx.blackboard) return false;
            ctx.blackboard->setInt(op.key, op.prevInt);
            return true;
        }
        case BoardOpType::SetGlobalStr: {
            if (!ctx.blackboard) return false;
            ctx.blackboard->setStr(op.key, op.prevStr);
            return true;
        }
        case BoardOpType::AddScore: {
            if (!ctx.score) return false;
            *ctx.score -= op.nextInt;
            return true;
        }
        case BoardOpType::ShuffleZone: {
            if (!validZone(&ctx, op.fromPile)) return false;
            (*ctx.piles)[op.fromPile].cards = op.prevCards;
            return true;
        }
    }
    return false;
}

void ScriptRuleEngine::applyTransaction(ScriptBoardContext& ctx, const TurnTransaction& tx) {
    for (const auto& op : tx.ops) {
        applyOp(ctx, op);
    }
    if (tx.hasWidgetSnapshot && ctx.blackboard) {
        ctx.blackboard->widgetCards = tx.nextWidgetCards;
        ctx.blackboard->badges = tx.nextBadges;
        ctx.blackboard->zoneHighlights = tx.nextZoneHighlights;
    }
}

void ScriptRuleEngine::revertTransaction(ScriptBoardContext& ctx, const TurnTransaction& tx) {
    for (auto it = tx.ops.rbegin(); it != tx.ops.rend(); ++it) {
        revertOp(ctx, *it);
    }
    if (tx.hasWidgetSnapshot && ctx.blackboard) {
        ctx.blackboard->widgetCards = tx.prevWidgetCards;
        ctx.blackboard->badges = tx.prevBadges;
        ctx.blackboard->zoneHighlights = tx.prevZoneHighlights;
    }
}

bool ScriptRuleEngine::isCardBlockedByPile(const std::vector<Pile>& piles, size_t pileIdx, size_t cardIdx, size_t otherPileIdx, float cardW, float cardH) noexcept {
    if (pileIdx >= piles.size() || otherPileIdx >= piles.size() || pileIdx == otherPileIdx) return false;
    const Pile& targetPile = piles[pileIdx];
    const Pile& otherPile = piles[otherPileIdx];
    if (cardIdx >= targetPile.cards.size() || otherPile.cards.empty()) return false;
    if (targetPile.type == PileType::Tableau && otherPile.type != PileType::Tableau) return false;

    const bool otherAbove = (otherPile.zIndex > targetPile.zIndex) ||
                            (otherPile.zIndex == targetPile.zIndex && otherPileIdx > pileIdx);
    if (!otherAbove) return false;

    const Card& targetCard = targetPile.cards[cardIdx];
    const float inset = cardW * 0.04f;
    for (const Card& otherCard : otherPile.cards) {
        if (cardsOverlapOBB(targetCard.targetX, targetCard.targetY, targetCard.targetAngle,
                            otherCard.targetX, otherCard.targetY, otherCard.targetAngle,
                            cardW, cardH, inset)) {
            return true;
        }
    }
    return false;
}

bool ScriptRuleEngine::isCardBlocked(const std::vector<Pile>& piles, size_t pileIdx, size_t cardIdx, float cardW, float cardH,
                                     const std::vector<std::vector<uint16_t>>* canonicalBlockers) noexcept {
    if (pileIdx >= piles.size()) return false;
    const Pile& targetPile = piles[pileIdx];
    if (cardIdx >= targetPile.cards.size()) return false;

    // 1. Buried under a higher card in the same pile
    if (cardIdx + 1 < targetPile.cards.size()) {
        return true;
    }

    // 2. Deal-time canonical blocker graph (scatter layouts): viewport-invariant OBB occlusion
    if (canonicalBlockers && pileIdx < canonicalBlockers->size()) {
        for (uint16_t otherIdx : (*canonicalBlockers)[pileIdx]) {
            if (otherIdx < piles.size() && !piles[otherIdx].cards.empty()) {
                return true;
            }
        }
        return false;
    }

    // 3. Occluded by any card in a higher-zIndex (or later-index at equal zIndex) pile
    for (size_t otherIdx = 0; otherIdx < piles.size(); ++otherIdx) {
        if (isCardBlockedByPile(piles, pileIdx, cardIdx, otherIdx, cardW, cardH)) {
            return true;
        }
    }
    return false;
}

namespace {

bool parseRgbColorValue(const eatsbits::eatscript::Value& v, float& outR, float& outG, float& outB) {
    if (v.isList()) {
        const auto& l = v.asList();
        if (l.size() >= 3) {
            outR = l[0].asFloat(1.0f);
            outG = l[1].asFloat(1.0f);
            outB = l[2].asFloat(1.0f);
            if (outR > 1.5f || outG > 1.5f || outB > 1.5f) {
                outR /= 255.0f;
                outG /= 255.0f;
                outB /= 255.0f;
            }
            return true;
        }
    } else if (v.isString()) {
        std::string s = v.asString();
        if (!s.empty() && s[0] == '#') s.erase(0, 1);
        if (s.size() == 6) {
            auto hexByte = [&](size_t off) -> float {
                auto hexNibble = [](char c) -> int {
                    if (c >= '0' && c <= '9') return c - '0';
                    if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
                    if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
                    return 0;
                };
                return static_cast<float>((hexNibble(s[off]) << 4) | hexNibble(s[off + 1])) / 255.0f;
            };
            outR = hexByte(0);
            outG = hexByte(2);
            outB = hexByte(4);
            return true;
        }
    }
    return false;
}

std::string toLowerLightKey(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

} // namespace

LightMotionConfig parseLightMotionFromValue(const eatsbits::eatscript::Value& v) {
    LightMotionConfig m{};
    if (!v.isDict()) return m;
    const std::string t = toLowerLightKey(v.get("type").asString());
    if (t == "sway" || t == "lissajous" || t == "lissajous_sway") m.type = LightMotionType::LissajousSway;
    else if (t == "orbit" || t == "beacon") m.type = LightMotionType::Orbit;
    else if (t == "sweep" || t == "linear_sweep") m.type = LightMotionType::LinearSweep;
    else if (t == "path" || t == "waypoints" || t == "spline") m.type = LightMotionType::WaypointPath;
    else if (t == "wander" || t == "noise" || t == "drift") m.type = LightMotionType::WanderNoise;
    else m.type = LightMotionType::Static;

    if (v.hasKey("amp_x")) m.ampX = v.get("amp_x").asFloat(0.0f);
    if (v.hasKey("amp_y")) m.ampY = v.get("amp_y").asFloat(0.0f);
    if (v.hasKey("amp_z")) m.ampZ = v.get("amp_z").asFloat(0.0f);
    if (v.hasKey("freq_x")) m.freqX = v.get("freq_x").asFloat(0.45f);
    if (v.hasKey("freq_y")) m.freqY = v.get("freq_y").asFloat(0.73f);
    if (v.hasKey("freq_z")) m.freqZ = v.get("freq_z").asFloat(0.31f);
    if (v.hasKey("phase")) m.phaseOffset = v.get("phase").asFloat(0.0f);
    if (v.hasKey("gust")) m.gustAmount = std::clamp(v.get("gust").asFloat(0.25f), 0.0f, 1.0f);
    if (v.hasKey("duration")) m.sweepDuration = std::max(0.15f, v.get("duration").asFloat(2.4f));
    if (v.hasKey("cooldown")) m.sweepCooldown = std::max(0.0f, v.get("cooldown").asFloat(5.5f));
    if (v.hasKey("ping_pong")) m.pingPong = v.get("ping_pong").asBoolean(false);
    if (v.hasKey("speed")) m.speed = std::max(0.0f, v.get("speed").asFloat(1.0f));

    if (v.hasKey("start") && v.get("start").isList()) {
        const auto& sl = v.get("start").asList();
        if (sl.size() >= 2) {
            m.startX = sl[0].asFloat(-0.25f);
            m.startY = sl[1].asFloat(0.20f);
        }
    }
    if (v.hasKey("end") && v.get("end").isList()) {
        const auto& el = v.get("end").asList();
        if (el.size() >= 2) {
            m.endX = el[0].asFloat(1.25f);
            m.endY = el[1].asFloat(0.75f);
        }
    }
    if (v.hasKey("waypoints") && v.get("waypoints").isList()) {
        for (const auto& wp : v.get("waypoints").asList()) {
            if (!wp.isList()) continue;
            const auto& wl = wp.asList();
            if (wl.size() >= 2) {
                float wz = (wl.size() >= 3) ? wl[2].asFloat(260.0f) : 260.0f;
                m.waypoints.push_back({wl[0].asFloat(0.5f), wl[1].asFloat(0.5f), wz});
            }
        }
    }
    return m;
}

LightModulationConfig parseLightModulationFromValue(const eatsbits::eatscript::Value& v) {
    LightModulationConfig mod{};
    if (!v.isDict()) return mod;
    const std::string t = toLowerLightKey(v.get("type").asString());
    if (t == "pulse" || t == "sine" || t == "sine_pulse") mod.type = LightModulationType::SinePulse;
    else if (t == "blink" || t == "square" || t == "strobe") mod.type = LightModulationType::SquareBlink;
    else if (t == "pattern" || t == "sequence" || t == "morse") mod.type = LightModulationType::PatternSequence;
    else if (t == "color_cycle" || t == "palette" || t == "cycle") mod.type = LightModulationType::ColorCycle;
    else mod.type = LightModulationType::Steady;

    if (v.hasKey("period")) mod.period = std::max(0.08f, v.get("period").asFloat(2.0f));
    if (v.hasKey("duty")) mod.dutyCycle = std::clamp(v.get("duty").asFloat(0.5f), 0.02f, 0.98f);
    if (v.hasKey("min")) mod.minIntensity = std::clamp(v.get("min").asFloat(0.0f), 0.0f, 2.0f);
    if (v.hasKey("max")) mod.maxIntensity = std::clamp(v.get("max").asFloat(1.0f), 0.0f, 2.0f);
    if (v.hasKey("slew")) mod.slewSec = std::max(0.0f, v.get("slew").asFloat(0.04f));
    if (v.hasKey("phase")) mod.phaseOffset = v.get("phase").asFloat(0.0f);
    if (v.hasKey("pattern")) mod.pattern = v.get("pattern").asString();
    if (v.hasKey("stepped")) mod.steppedColor = v.get("stepped").asBoolean(false);
    if (v.hasKey("glitch")) mod.glitchAmount = std::clamp(v.get("glitch").asFloat(0.0f), 0.0f, 1.0f);

    if (v.hasKey("palette") && v.get("palette").isList()) {
        for (const auto& cVal : v.get("palette").asList()) {
            float cr = 1.0f, cg = 1.0f, cb = 1.0f;
            if (parseRgbColorValue(cVal, cr, cg, cb)) {
                mod.colorPalette.push_back({cr, cg, cb});
            }
        }
    }
    return mod;
}

bool parseAccentLightFromValue(const eatsbits::eatscript::Value& v, AccentLightDef& out) {
    if (!v.isDict()) return false;
    out = AccentLightDef{};
    out.enabled = v.get("enabled", eatsbits::eatscript::Value(true)).asBoolean(true);
    out.baseXRatio = v.get("x", eatsbits::eatscript::Value(0.5)).asFloat(0.5f);
    out.baseYRatio = v.get("y", eatsbits::eatscript::Value(0.5)).asFloat(0.5f);
    out.baseZ = std::max(60.0f, v.get("z", eatsbits::eatscript::Value(260.0)).asFloat(260.0f));
    out.radiusRatio = std::clamp(v.get("radius", eatsbits::eatscript::Value(0.58)).asFloat(0.58f), 0.05f, 3.0f);
    out.intensity = std::clamp(v.get("intensity", eatsbits::eatscript::Value(0.85)).asFloat(0.85f), 0.0f, 3.0f);

    if (v.hasKey("color")) {
        parseRgbColorValue(v.get("color"), out.colorR, out.colorG, out.colorB);
    }
    out.isSpotlight = v.get("spot", eatsbits::eatscript::Value(false)).asBoolean(false);
    out.aimAlongMotion = v.get("aim_along_motion", eatsbits::eatscript::Value(false)).asBoolean(false);
    if (v.hasKey("dir") && v.get("dir").isList()) {
        const auto& dl = v.get("dir").asList();
        if (dl.size() >= 2) {
            out.spotDirX = dl[0].asFloat(0.0f);
            out.spotDirY = dl[1].asFloat(1.0f);
        }
    }
    if (v.hasKey("inner_deg")) out.spotInnerDeg = v.get("inner_deg").asFloat(18.0f);
    if (v.hasKey("outer_deg")) out.spotOuterDeg = v.get("outer_deg").asFloat(38.0f);
    if (v.hasKey("motion")) out.motion = parseLightMotionFromValue(v.get("motion"));
    if (v.hasKey("modulation")) out.modulation = parseLightModulationFromValue(v.get("modulation"));
    return true;
}

} // namespace solengine
