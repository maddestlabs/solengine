#include "solengine/victory_script_runtime.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>

namespace solengine {

namespace {

using eatsbits::eatscript::Value;

inline float sanitizeFloat(float v, float fallback = 0.0f) noexcept {
    return std::isfinite(v) ? v : fallback;
}

inline uint32_t hashU32(uint32_t x) noexcept {
    x ^= x >> 16;
    x *= 0x7FEB352Du;
    x ^= x >> 15;
    x *= 0x846CA68Bu;
    x ^= x >> 16;
    return x;
}

inline float hashFloat01(uint32_t x) noexcept {
    return static_cast<float>(hashU32(x) & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
}

} // namespace

void VictoryScriptRuntime::reset() noexcept {
    evaluator_.reset();
    cards_.clear();
    trailSnapshots_.clear();
    pendingAudioCues_.clear();
    activeAnimId_.clear();
    activeGameId_.clear();
    onFrameFn_.clear();
    lastError_.clear();
    prevVTime_ = -1.0f;
    active_ = false;
    failed_ = false;
    trailEnabled_ = false;
    trailLength_ = 6;
    trailSpacing_ = 0.045f;
    trailAlpha_ = 0.42f;
    trailAccumSec_ = 0.0f;
}

void VictoryScriptRuntime::consumeAudioCues(std::vector<ScriptedVictoryAudioCue>& outCues) {
    outCues.clear();
    if (!pendingAudioCues_.empty()) {
        outCues.swap(pendingAudioCues_);
    }
}

void VictoryScriptRuntime::populateInitialCards(
    const VictoryAnimDef& def,
    const SolitaireBoard& board,
    float width,
    float height
) {
    cards_.clear();
    const float cw = board.cardWidth();
    const float ch = board.cardHeight();
    cardW_ = cw;
    cardH_ = ch;
    width_ = width;
    height_ = height;

    if (def.scriptSourceMode != VictoryCardSource::SyntheticDeck) {
        for (const auto& p : board.piles()) {
            if (def.scriptSourceMode == VictoryCardSource::Foundation && p.type != PileType::Foundation) {
                continue;
            }
            for (size_t cIdx = 0; cIdx < p.cards.size(); ++cIdx) {
                if (cards_.size() >= kMaxCards) break;
                ScriptedVictoryCard sc{};
                sc.card = p.cards[cIdx];
                sc.card.flipAngle = 0.0f;
                sc.startX = p.x + cw * 0.5f;
                sc.startY = p.y + ch * 0.5f;
                sc.x = sc.startX;
                sc.y = sc.startY;
                sc.z = static_cast<float>(cIdx) * 0.4f;
                sc.yaw = sc.card.faceUp ? 0.0f : 3.1415926f;
                sc.pileIndex = p.index;
                sc.cardIndexInPile = cIdx;
                cards_.push_back(sc);
            }
        }
    }

    if (cards_.empty() || def.scriptSourceMode == VictoryCardSource::SyntheticDeck) {
        cards_.clear();
        const size_t total = std::min(
            kMaxCards,
            (def.scriptCount > 0) ? static_cast<size_t>(def.scriptCount) : size_t{52}
        );
        cards_.reserve(total);
        for (size_t i = 0; i < total; ++i) {
            ScriptedVictoryCard sc{};
            sc.card.suit = static_cast<Suit>((i / 13u) % 4u);
            sc.card.rank = static_cast<Rank>(1u + (i % 13u));
            sc.card.faceUp = true;
            sc.card.flipAngle = 0.0f;
            sc.startX = width * 0.5f;
            sc.startY = height * 0.5f;
            sc.x = sc.startX;
            sc.y = sc.startY;
            sc.z = static_cast<float>(i) * 0.25f;
            sc.pileIndex = static_cast<uint8_t>((i / 13u) % 4u);
            sc.cardIndexInPile = i % 13u;
            cards_.push_back(sc);
        }
    } else if (def.scriptCount > 0 && static_cast<size_t>(def.scriptCount) < cards_.size()) {
        cards_.resize(static_cast<size_t>(def.scriptCount));
    }
}

void VictoryScriptRuntime::registerVicBindings() {
    auto& ev = *evaluator_;
    ev.setVariable("sol", Value(std::map<std::string, Value>{}));
    ev.setVariable("vic", Value(std::map<std::string, Value>{}));
    ev.setVariable("ambience", Value(std::map<std::string, Value>{}));
    ev.setVariable("audio", Value(std::map<std::string, Value>{}));

    auto noop = [](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        return Value(true);
    };
    for (const char* m : {"define_game", "define_series", "define_victory_anim", "define_theme",
                          "set_theme", "create_theme", "define_deck", "set_deck", "set_emsh_deck",
                          "set_background", "set_corner_radius", "define_ambience", "define_sound_pack",
                          "define_postfx", "set_postfx", "define_preset", "define_music",
                          "define_playlist", "get_setting", "set_setting", "list_settings"}) {
        ev.registerMemberFunction("sol", m, noop);
    }
    ev.registerMemberFunction("ambience", "define_environment", noop);
    for (const char* m : {"set_master_volume", "set_master_variance", "set_physical_params",
                          "define_sound", "map_sound", "register_sound", "list_sounds", "play",
                          "define_sequence", "apply_preset", "embed_sound",
                          "embed_sample", "clear_embeds", "clear_embedded"}) {
        ev.registerMemberFunction("audio", m, noop);
    }

    // Table & timing queries
    ev.registerMemberFunction("vic", "width", [this](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        return Value(static_cast<double>(width_));
    });
    ev.registerMemberFunction("vic", "height", [this](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        return Value(static_cast<double>(height_));
    });
    ev.registerMemberFunction("vic", "card_w", [this](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        return Value(static_cast<double>(cardW_));
    });
    ev.registerMemberFunction("vic", "card_h", [this](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        return Value(static_cast<double>(cardH_));
    });
    ev.registerMemberFunction("vic", "time", [this](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        return Value(static_cast<double>(time_));
    });
    ev.registerMemberFunction("vic", "dt", [this](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        return Value(static_cast<double>(dt_));
    });
    ev.registerMemberFunction("vic", "mouse_x", [this](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        return Value(static_cast<double>(mouseX_));
    });
    ev.registerMemberFunction("vic", "mouse_y", [this](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        return Value(static_cast<double>(mouseY_));
    });
    ev.registerMemberFunction("vic", "mouse_down", [this](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        return Value(mouseDown_);
    });

    // Card queries
    ev.registerMemberFunction("vic", "card_count", [this](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        return Value(static_cast<int>(cards_.size()));
    });
    auto validIdx = [this](const std::vector<Value>& args, size_t& outIdx) -> bool {
        if (args.empty()) return false;
        const int idx = args[0].asInt(-1);
        if (idx < 0 || static_cast<size_t>(idx) >= cards_.size()) return false;
        outIdx = static_cast<size_t>(idx);
        return true;
    };

    ev.registerMemberFunction("vic", "card_rank", [this, validIdx](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        size_t i = 0;
        return validIdx(args, i) ? Value(static_cast<int>(cards_[i].card.rank)) : Value(0);
    });
    ev.registerMemberFunction("vic", "card_suit", [this, validIdx](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        size_t i = 0;
        return validIdx(args, i) ? Value(static_cast<int>(cards_[i].card.suit)) : Value(0);
    });
    ev.registerMemberFunction("vic", "card_pile", [this, validIdx](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        size_t i = 0;
        return validIdx(args, i) ? Value(static_cast<int>(cards_[i].pileIndex)) : Value(0);
    });
    ev.registerMemberFunction("vic", "card_index_in_pile", [this, validIdx](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        size_t i = 0;
        return validIdx(args, i) ? Value(static_cast<int>(cards_[i].cardIndexInPile)) : Value(0);
    });
    ev.registerMemberFunction("vic", "start_x", [this, validIdx](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        size_t i = 0;
        return validIdx(args, i) ? Value(static_cast<double>(cards_[i].startX)) : Value(0.0);
    });
    ev.registerMemberFunction("vic", "start_y", [this, validIdx](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        size_t i = 0;
        return validIdx(args, i) ? Value(static_cast<double>(cards_[i].startY)) : Value(0.0);
    });
    ev.registerMemberFunction("vic", "get_x", [this, validIdx](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        size_t i = 0;
        return validIdx(args, i) ? Value(static_cast<double>(cards_[i].x)) : Value(0.0);
    });
    ev.registerMemberFunction("vic", "get_y", [this, validIdx](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        size_t i = 0;
        return validIdx(args, i) ? Value(static_cast<double>(cards_[i].y)) : Value(0.0);
    });
    ev.registerMemberFunction("vic", "get_z", [this, validIdx](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        size_t i = 0;
        return validIdx(args, i) ? Value(static_cast<double>(cards_[i].z)) : Value(0.0);
    });
    ev.registerMemberFunction("vic", "get_yaw", [this, validIdx](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        size_t i = 0;
        return validIdx(args, i) ? Value(static_cast<double>(cards_[i].yaw)) : Value(0.0);
    });
    ev.registerMemberFunction("vic", "get_pitch", [this, validIdx](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        size_t i = 0;
        return validIdx(args, i) ? Value(static_cast<double>(cards_[i].pitch)) : Value(0.0);
    });
    ev.registerMemberFunction("vic", "get_roll", [this, validIdx](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        size_t i = 0;
        return validIdx(args, i) ? Value(static_cast<double>(cards_[i].roll)) : Value(0.0);
    });
    ev.registerMemberFunction("vic", "get_alpha", [this, validIdx](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        size_t i = 0;
        return validIdx(args, i) ? Value(static_cast<double>(cards_[i].alpha)) : Value(1.0);
    });

    // Card transform setters
    ev.registerMemberFunction("vic", "set_card", [this, validIdx](const std::vector<Value>& args, const std::map<std::string, Value>& kwargs) -> Value {
        size_t i = 0;
        if (!validIdx(args, i)) return Value(false);
        auto& c = cards_[i];
        c.x = sanitizeFloat(eatsbits::eatscript::resolveArg(args, kwargs, 1, "x", Value(static_cast<double>(c.x))).asFloat(c.x), c.x);
        c.y = sanitizeFloat(eatsbits::eatscript::resolveArg(args, kwargs, 2, "y", Value(static_cast<double>(c.y))).asFloat(c.y), c.y);
        c.z = std::clamp(sanitizeFloat(eatsbits::eatscript::resolveArg(args, kwargs, 3, "z", Value(static_cast<double>(c.z))).asFloat(c.z), c.z), 0.0f, 650.0f);
        c.yaw = sanitizeFloat(eatsbits::eatscript::resolveArg(args, kwargs, 4, "yaw", Value(static_cast<double>(c.yaw))).asFloat(c.yaw), c.yaw);
        c.pitch = sanitizeFloat(eatsbits::eatscript::resolveArg(args, kwargs, 5, "pitch", Value(static_cast<double>(c.pitch))).asFloat(c.pitch), c.pitch);
        c.roll = sanitizeFloat(eatsbits::eatscript::resolveArg(args, kwargs, 6, "roll", Value(static_cast<double>(c.roll))).asFloat(c.roll), c.roll);
        if (kwargs.count("scale")) {
            c.scale = std::clamp(sanitizeFloat(kwargs.at("scale").asFloat(1.0f), 1.0f), 0.05f, 4.0f);
        }
        if (kwargs.count("alpha")) {
            c.alpha = std::clamp(sanitizeFloat(kwargs.at("alpha").asFloat(1.0f), 1.0f), 0.0f, 1.0f);
        }
        if (kwargs.count("visible")) {
            c.visible = kwargs.at("visible").asBoolean(true);
        }
        return Value(true);
    });

    ev.registerMemberFunction("vic", "set_pos", [this, validIdx](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        size_t i = 0;
        if (!validIdx(args, i)) return Value(false);
        auto& c = cards_[i];
        if (args.size() >= 2) c.x = sanitizeFloat(args[1].asFloat(c.x), c.x);
        if (args.size() >= 3) c.y = sanitizeFloat(args[2].asFloat(c.y), c.y);
        if (args.size() >= 4) c.z = std::clamp(sanitizeFloat(args[3].asFloat(c.z), c.z), 0.0f, 650.0f);
        return Value(true);
    });

    ev.registerMemberFunction("vic", "set_rot", [this, validIdx](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        size_t i = 0;
        if (!validIdx(args, i)) return Value(false);
        auto& c = cards_[i];
        if (args.size() >= 2) c.yaw = sanitizeFloat(args[1].asFloat(c.yaw), c.yaw);
        if (args.size() >= 3) c.pitch = sanitizeFloat(args[2].asFloat(c.pitch), c.pitch);
        if (args.size() >= 4) c.roll = sanitizeFloat(args[3].asFloat(c.roll), c.roll);
        return Value(true);
    });

    ev.registerMemberFunction("vic", "set_scale", [this, validIdx](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        size_t i = 0;
        if (!validIdx(args, i) || args.size() < 2) return Value(false);
        cards_[i].scale = std::clamp(sanitizeFloat(args[1].asFloat(1.0f), 1.0f), 0.05f, 4.0f);
        return Value(true);
    });

    ev.registerMemberFunction("vic", "set_alpha", [this, validIdx](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        size_t i = 0;
        if (!validIdx(args, i) || args.size() < 2) return Value(false);
        cards_[i].alpha = std::clamp(sanitizeFloat(args[1].asFloat(1.0f), 1.0f), 0.0f, 1.0f);
        return Value(true);
    });

    ev.registerMemberFunction("vic", "set_trail", [this](const std::vector<Value>& args, const std::map<std::string, Value>& kwargs) -> Value {
        trailEnabled_ = eatsbits::eatscript::resolveArg(args, kwargs, 0, "enabled", Value(true)).asBoolean(true);
        trailLength_ = std::clamp(eatsbits::eatscript::resolveArg(args, kwargs, 1, "length", Value(6)).asInt(6), 1, 16);
        trailSpacing_ = std::clamp(sanitizeFloat(eatsbits::eatscript::resolveArg(args, kwargs, 2, "spacing", Value(0.045)).asFloat(0.045f), 0.045f), 0.015f, 0.25f);
        trailAlpha_ = std::clamp(sanitizeFloat(eatsbits::eatscript::resolveArg(args, kwargs, 3, "alpha", Value(0.42)).asFloat(0.42f), 0.42f), 0.05f, 1.0f);
        return Value(true);
    });

    ev.registerMemberFunction("vic", "set_visible", [this, validIdx](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        size_t i = 0;
        if (!validIdx(args, i) || args.size() < 2) return Value(false);
        cards_[i].visible = args[1].asBoolean(true);
        return Value(true);
    });

    ev.registerMemberFunction("vic", "set_face_up", [this, validIdx](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        size_t i = 0;
        if (!validIdx(args, i) || args.size() < 2) return Value(false);
        const bool up = args[1].asBoolean(true);
        cards_[i].card.faceUp = true;
        cards_[i].yaw = up ? 0.0f : 3.1415926f;
        return Value(true);
    });

    ev.registerMemberFunction("vic", "clear_cards", [this](const std::vector<Value>&, const std::map<std::string, Value>&) -> Value {
        cards_.clear();
        return Value(true);
    });

    ev.registerMemberFunction("vic", "spawn_card", [this](const std::vector<Value>& args, const std::map<std::string, Value>& kwargs) -> Value {
        if (cards_.size() >= kMaxCards) return Value(-1);
        ScriptedVictoryCard sc{};
        const int suitInt = std::clamp(eatsbits::eatscript::resolveArg(args, kwargs, 0, "suit", Value(0)).asInt(0), 0, 3);
        const int rankInt = std::clamp(eatsbits::eatscript::resolveArg(args, kwargs, 1, "rank", Value(1)).asInt(1), 1, 13);
        sc.card.suit = static_cast<Suit>(suitInt);
        sc.card.rank = static_cast<Rank>(rankInt);
        sc.card.faceUp = true;
        sc.card.flipAngle = 0.0f;
        sc.x = sanitizeFloat(eatsbits::eatscript::resolveArg(args, kwargs, 2, "x", Value(static_cast<double>(width_ * 0.5f))).asFloat(width_ * 0.5f), width_ * 0.5f);
        sc.y = sanitizeFloat(eatsbits::eatscript::resolveArg(args, kwargs, 3, "y", Value(static_cast<double>(height_ * 0.5f))).asFloat(height_ * 0.5f), height_ * 0.5f);
        sc.z = std::clamp(sanitizeFloat(eatsbits::eatscript::resolveArg(args, kwargs, 4, "z", Value(0.0)).asFloat(0.0f), 0.0f), 0.0f, 650.0f);
        sc.startX = sc.x;
        sc.startY = sc.y;
        const int newIdx = static_cast<int>(cards_.size());
        cards_.push_back(sc);
        return Value(newIdx);
    });

    // Audio cue trigger (rate-limited by VictoryAudioDriver)
    ev.registerMemberFunction("vic", "play_sfx", [this](const std::vector<Value>& args, const std::map<std::string, Value>& kwargs) -> Value {
        if (pendingAudioCues_.size() >= kMaxAudioCuesPerFrame) return Value(false);
        ScriptedVictoryAudioCue cue{};
        cue.soundName = eatsbits::eatscript::resolveArg(args, kwargs, 0, "sound", Value("snap")).asString();
        cue.intensity = std::clamp(sanitizeFloat(eatsbits::eatscript::resolveArg(args, kwargs, 1, "intensity", Value(0.55)).asFloat(0.55f), 0.55f), 0.02f, 1.0f);
        cue.pan = std::clamp(sanitizeFloat(eatsbits::eatscript::resolveArg(args, kwargs, 2, "pan", Value(0.0)).asFloat(0.0f), 0.0f), -0.95f, 0.95f);
        cue.pitchScale = std::clamp(sanitizeFloat(eatsbits::eatscript::resolveArg(args, kwargs, 3, "pitch", Value(1.0)).asFloat(1.0f), 1.0f), 0.5f, 2.0f);
        pendingAudioCues_.push_back(std::move(cue));
        return Value(true);
    });

    // Deterministic math & easing helpers
    ev.registerMemberFunction("vic", "hash", [](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        const uint32_t seed = args.empty() ? 0u : static_cast<uint32_t>(args[0].asInt(0));
        return Value(static_cast<double>(hashFloat01(seed)));
    });
    ev.registerMemberFunction("vic", "clamp", [](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 3) return Value(0.0);
        const double v = args[0].asNumber(0.0);
        const double lo = args[1].asNumber(0.0);
        const double hi = args[2].asNumber(1.0);
        return Value(std::clamp(v, std::min(lo, hi), std::max(lo, hi)));
    });
    ev.registerMemberFunction("vic", "lerp", [](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 3) return Value(0.0);
        const double a = args[0].asNumber(0.0);
        const double b = args[1].asNumber(0.0);
        const double t = args[2].asNumber(0.0);
        return Value(a + (b - a) * t);
    });
    ev.registerMemberFunction("vic", "smoothstep", [](const std::vector<Value>& args, const std::map<std::string, Value>&) -> Value {
        if (args.size() < 3) return Value(0.0);
        const double e0 = args[0].asNumber(0.0);
        const double e1 = args[1].asNumber(1.0);
        const double x = args[2].asNumber(0.0);
        const double denom = e1 - e0;
        if (std::abs(denom) < 1e-9) return Value(x < e0 ? 0.0 : 1.0);
        const double t = std::clamp((x - e0) / denom, 0.0, 1.0);
        return Value(t * t * (3.0 - 2.0 * t));
    });
}

bool VictoryScriptRuntime::initScript(
    const VictoryAnimDef& def,
    const SolitaireBoard& board,
    float width,
    float height
) {
    reset();
    activeAnimId_ = def.id;
    activeGameId_ = board.activeGameDef().id;
    onFrameFn_ = def.onFrameFn;
    activeSourceMode_ = def.scriptSourceMode;
    time_ = 0.0f;
    dt_ = 0.0f;

    evaluator_ = std::make_unique<eatsbits::eatscript::Evaluator>();
    registerVicBindings();
    populateInitialCards(def, board, width, height);

    evaluator_->evaluateSource(def.scriptSource);
    if (!evaluator_->getLastError().empty()) {
        lastError_ = evaluator_->getLastError();
        std::cerr << "[SolEngine] Scripted victory anim '" << def.id << "' load error: " << lastError_ << "\n";
        failed_ = true;
        return false;
    }

    if (!def.onInitFn.empty() && evaluator_->hasFunction(def.onInitFn)) {
        evaluator_->callFunction(def.onInitFn);
        if (!evaluator_->getLastError().empty()) {
            lastError_ = evaluator_->getLastError();
            std::cerr << "[SolEngine] Scripted victory anim '" << def.id << "' on_init error: " << lastError_ << "\n";
            failed_ = true;
            return false;
        }
    }

    if (!evaluator_->hasFunction(def.onFrameFn)) {
        lastError_ = "Missing on_frame function: " + def.onFrameFn;
        std::cerr << "[SolEngine] Scripted victory anim '" << def.id << "': " << lastError_ << "\n";
        failed_ = true;
        return false;
    }

    active_ = true;
    return true;
}

bool VictoryScriptRuntime::update(
    const SolitaireBoard& board,
    const std::string& overrideAnimId,
    float width,
    float height,
    float dt,
    float mouseX,
    float mouseY,
    bool mouseDown,
    bool gatherActive,
    float previewTimeOverride
) {
    const bool isPreview = (previewTimeOverride >= 0.0f);
    if ((!board.isVictory() && !isPreview) || gatherActive || width <= 1.0f || height <= 1.0f) {
        if (active_ || failed_) {
            reset();
        }
        return false;
    }

    const VictoryAnimDef* scriptedDef = VictoryAnimRegistry::instance().resolveScriptedAnim(
        overrideAnimId, board.victoryChoreography());
    if (!scriptedDef) {
        if (active_ || failed_) {
            reset();
        }
        return false;
    }

    const float vTime = isPreview ? previewTimeOverride : board.victorySeconds();
    const bool needsInit = !active_ ||
        activeAnimId_ != scriptedDef->id ||
        activeGameId_ != board.activeGameDef().id ||
        vTime < prevVTime_;

    if (needsInit) {
        if (failed_ && activeAnimId_ == scriptedDef->id && activeGameId_ == board.activeGameDef().id && vTime >= prevVTime_) {
            return false;
        }
        if (!initScript(*scriptedDef, board, width, height)) {
            prevVTime_ = vTime;
            return false;
        }
    }

    if (failed_ || !evaluator_) {
        return false;
    }

    width_ = width;
    height_ = height;
    cardW_ = board.cardWidth();
    cardH_ = board.cardHeight();
    time_ = vTime;
    dt_ = std::clamp(dt, 0.0f, 0.10f);
    mouseX_ = mouseX;
    mouseY_ = mouseY;
    mouseDown_ = mouseDown;
    prevVTime_ = vTime;

    evaluator_->callFunction(onFrameFn_, {
        Value(static_cast<double>(time_)),
        Value(static_cast<double>(dt_))
    });
    if (!evaluator_->getLastError().empty()) {
        lastError_ = evaluator_->getLastError();
        std::cerr << "[SolEngine] Scripted victory anim '" << activeAnimId_ << "' on_frame error: " << lastError_ << "\n";
        failed_ = true;
        return false;
    }

    if (trailEnabled_) {
        trailAccumSec_ += dt_;
        if (trailAccumSec_ >= trailSpacing_) {
            trailAccumSec_ = std::fmod(trailAccumSec_, trailSpacing_);
            trailSnapshots_.push_back(cards_);
            while (static_cast<int32_t>(trailSnapshots_.size()) > trailLength_) {
                trailSnapshots_.pop_front();
            }
        }
    } else if (!trailSnapshots_.empty()) {
        trailSnapshots_.clear();
        trailAccumSec_ = 0.0f;
    }

    return true;
}

} // namespace solengine
