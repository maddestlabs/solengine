#include "solengine/victory_anim_registry.hpp"
#include "solengine/eats_package_loader.hpp"
#include "eatsbits/eatscript/evaluator.hpp"

#include <algorithm>
#include <cctype>

namespace solengine {

namespace {

std::string toLowerAscii(std::string s) {
    for (char& c : s) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

std::string normalizeAlias(const std::string& raw) {
    const std::string s = toLowerAscii(raw);
    if (s.empty() || s == "default" || s == "game_default" || s == "game") return "game_default";
    if (s == "cascade" || s == "cascade_bounce") return "cascade_bounce";
    if (s == "figure8" || s == "figure_8" || s == "figure_eight") return "figure_eight";
    if (s == "spiral" || s == "spiral_vortex") return "spiral_vortex";
    if (s == "orbit" || s == "orbit_ring") return "orbit_ring";
    if (s == "firework" || s == "fireworks" || s == "firework_burst") return "fireworks";
    if (s == "deckdrop" || s == "deck_drop" || s == "scatter_vacuum") return "deck_drop";
    return s;
}

} // namespace

VictoryAnimType parseVictoryAnimType(const std::string& typeStr) noexcept {
    const std::string s = normalizeAlias(typeStr);
    if (s == "figure_eight") return VictoryAnimType::FigureEight;
    if (s == "spiral_vortex") return VictoryAnimType::SpiralVortex;
    if (s == "orbit_ring") return VictoryAnimType::OrbitRing;
    if (s == "fireworks") return VictoryAnimType::Fireworks;
    if (s == "deck_drop") return VictoryAnimType::DeckDrop;
    return VictoryAnimType::CascadeBounce;
}

VictoryCardSource parseVictoryCardSource(const std::string& srcStr) noexcept {
    const std::string s = toLowerAscii(srcStr);
    if (s == "all_piles" || s == "all") return VictoryCardSource::AllPiles;
    if (s == "synthetic_deck" || s == "deck" || s == "synthetic") return VictoryCardSource::SyntheticDeck;
    return VictoryCardSource::Foundation;
}

std::string legacyVictoryAnimIdFromInt(int value) {
    switch (value) {
        case 1: return "cascade_bounce";
        case 2: return "figure_eight";
        case 3: return "spiral_vortex";
        case 4: return "orbit_ring";
        case 5: return "fireworks";
        case 6: return "deck_drop";
        case 0:
        default:
            return "game_default";
    }
}

bool parseVictoryStageFromDict(const eatsbits::eatscript::Value& dictVal, VictoryStageSpec& outSpec) {
    if (!dictVal.isDict()) return false;
    using eatsbits::eatscript::Value;

    outSpec = VictoryStageSpec{};
    const std::string typeStr = dictVal.get("type", Value("cascade_bounce")).asString();
    outSpec.type = parseVictoryAnimType(typeStr);

    if (dictVal.hasKey("source")) {
        outSpec.source = parseVictoryCardSource(dictVal.get("source").asString());
    } else {
        // Sensible per-type defaults when source is omitted
        switch (outSpec.type) {
            case VictoryAnimType::FigureEight:
            case VictoryAnimType::SpiralVortex:
            case VictoryAnimType::OrbitRing:
            case VictoryAnimType::DeckDrop:
                outSpec.source = VictoryCardSource::AllPiles;
                break;
            case VictoryAnimType::Fireworks:
                outSpec.source = VictoryCardSource::SyntheticDeck;
                break;
            case VictoryAnimType::CascadeBounce:
            default:
                outSpec.source = VictoryCardSource::Foundation;
                break;
        }
    }

    outSpec.delay = std::max(0.0f, dictVal.get("delay", Value(0.0)).asFloat(0.0f));
    outSpec.duration = std::max(0.0f, dictVal.get("duration", Value(0.0)).asFloat(0.0f));
    outSpec.stagger = std::max(0.0f, dictVal.get("stagger", Value(0.08)).asFloat(0.08f));
    outSpec.speed = std::max(0.05f, dictVal.get("speed", Value(1.0)).asFloat(1.0f));
    outSpec.ampX = std::max(0.01f, dictVal.get("amp_x", Value(0.34)).asFloat(0.34f));
    outSpec.ampY = std::max(0.01f, dictVal.get("amp_y", Value(0.26)).asFloat(0.26f));
    outSpec.gravity = std::max(0.0f, dictVal.get("gravity", Value(680.0)).asFloat(680.0f));
    outSpec.spin = dictVal.get("spin", Value(1.0)).asFloat(1.0f);
    outSpec.count = std::max(0, dictVal.get("count", Value(0)).asInt(0));
    outSpec.burstCount = std::clamp(dictVal.get("burst_count", Value(13)).asInt(13), 1, 52);
    outSpec.loop = dictVal.get("loop", Value(true)).asBoolean(true);
    outSpec.trail = dictVal.get("trail", Value(false)).asBoolean(false);
    outSpec.trailLength = std::clamp(dictVal.get("trail_length", Value(6)).asInt(6), 1, 16);
    outSpec.trailSpacing = std::clamp(dictVal.get("trail_spacing", Value(0.045)).asFloat(0.045f), 0.015f, 0.25f);
    outSpec.trailAlpha = std::clamp(dictVal.get("trail_alpha", Value(0.42)).asFloat(0.42f), 0.05f, 1.0f);
    return true;
}

VictoryAnimRegistry& VictoryAnimRegistry::instance() {
    static VictoryAnimRegistry reg;
    return reg;
}

VictoryAnimRegistry::VictoryAnimRegistry() {
    registerBuiltinsLocked();
}

void VictoryAnimRegistry::registerBuiltinsLocked() {
    anims_.clear();

    auto addBuiltin = [&](const char* id, const char* name, const char* desc,
                          VictoryAnimType type, VictoryCardSource source) {
        VictoryAnimDef def{};
        def.id = id;
        def.name = name;
        def.description = desc;
        def.isBuiltin = true;
        VictoryStageSpec st{};
        st.type = type;
        st.source = source;
        def.choreography.stages.push_back(st);
        anims_.push_back(std::move(def));
    };

    addBuiltin("cascade_bounce", "Cascade Bounce",
               "Classic solitaire bouncing card cascade from foundation piles.",
               VictoryAnimType::CascadeBounce, VictoryCardSource::Foundation);
    addBuiltin("figure_eight", "Figure Eight",
               "Ribbon of cards sweeping through a 3D Lissajous figure-8 loop.",
               VictoryAnimType::FigureEight, VictoryCardSource::AllPiles);
    addBuiltin("spiral_vortex", "Spiral Vortex",
               "Cards orbiting and pulsing into a swirling 3D vortex.",
               VictoryAnimType::SpiralVortex, VictoryCardSource::AllPiles);
    addBuiltin("orbit_ring", "Orbit Ring",
               "Cards rising into a tilted 3D planetary halo around the table.",
               VictoryAnimType::OrbitRing, VictoryCardSource::AllPiles);
    addBuiltin("fireworks", "Fireworks",
               "Card rockets launching upward and bursting into spinning showers.",
               VictoryAnimType::Fireworks, VictoryCardSource::SyntheticDeck);
    addBuiltin("deck_drop", "Deck Drop",
               "All remaining card stacks lift, drop onto the felt, scatter across the table, and vacuum back.",
               VictoryAnimType::DeckDrop, VictoryCardSource::AllPiles);
}

bool VictoryAnimRegistry::registerAnim(VictoryAnimDef def) {
    def.id = normalizeAlias(def.id);
    if (def.id.empty() || def.id == "game_default") return false;
    if (def.choreography.stages.empty() && !def.isScripted()) return false;
    if (def.name.empty()) def.name = def.id;

    std::lock_guard<std::mutex> lk(mutex_);
    for (auto& existing : anims_) {
        if (existing.id == def.id) {
            existing = std::move(def);
            return true;
        }
    }
    anims_.push_back(std::move(def));
    return true;
}

size_t VictoryAnimRegistry::loadDirectory(const std::string& dirName) {
    const auto files = EatsPackageLoader::listEatsFiles(dirName);
    size_t loaded = 0;
    for (const auto& fp : files) {
        EatsLoadResult res;
        if (EatsPackageLoader::loadFile(fp, res) && !res.victoryAnimIds.empty()) {
            ++loaded;
        }
    }
    return loaded;
}

std::string VictoryAnimRegistry::canonicalId(const std::string& idOrAlias) const {
    return normalizeAlias(idOrAlias);
}

const VictoryAnimDef* VictoryAnimRegistry::find(const std::string& idOrAlias) const {
    const std::string key = normalizeAlias(idOrAlias);
    if (key.empty() || key == "game_default") return nullptr;
    std::lock_guard<std::mutex> lk(mutex_);
    for (const auto& def : anims_) {
        if (def.id == key) return &def;
    }
    return nullptr;
}

std::vector<VictoryAnimDef> VictoryAnimRegistry::availableAnims() const {
    std::lock_guard<std::mutex> lk(mutex_);
    return anims_;
}

const VictoryAnimDef* VictoryAnimRegistry::resolveScriptedAnim(
    const std::string& overrideAnimId,
    const VictoryChoreography& gameChoreography
) const {
    const std::string key = normalizeAlias(overrideAnimId);
    if (!key.empty() && key != "game_default") {
        std::lock_guard<std::mutex> lk(mutex_);
        for (const auto& def : anims_) {
            if (def.id == key) {
                return def.isScripted() ? &def : nullptr;
            }
        }
        return nullptr;
    }
    if (!gameChoreography.scriptedAnimId.empty()) {
        const std::string gKey = normalizeAlias(gameChoreography.scriptedAnimId);
        std::lock_guard<std::mutex> lk(mutex_);
        for (const auto& def : anims_) {
            if (def.id == gKey && def.isScripted()) {
                return &def;
            }
        }
    }
    return nullptr;
}

void VictoryAnimRegistry::resolveStages(
    const std::string& overrideAnimId,
    const VictoryChoreography& gameChoreography,
    std::vector<VictoryStageSpec>& outStages
) const {
    outStages.clear();
    const std::string key = normalizeAlias(overrideAnimId);
    if (!key.empty() && key != "game_default") {
        std::lock_guard<std::mutex> lk(mutex_);
        for (const auto& def : anims_) {
            if (def.id == key && !def.choreography.stages.empty()) {
                outStages = def.choreography.stages;
                return;
            }
        }
    }

    if (!gameChoreography.stages.empty()) {
        outStages = gameChoreography.stages;
        return;
    }

    VictoryStageSpec defaultStage{};
    outStages.push_back(defaultStage);
}

} // namespace solengine
