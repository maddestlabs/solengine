#include "solengine/audio_foley.hpp"

#include <algorithm>
#include <cctype>

namespace solengine {

namespace {

std::mutex& soundSnapshotMutex() {
    static std::mutex m;
    return m;
}

std::vector<SoundDescriptor>& soundSnapshotStorage() {
    static std::vector<SoundDescriptor> s;
    return s;
}

void publishSoundSnapshot(const std::vector<SoundDescriptor>& descriptors) {
    std::lock_guard<std::mutex> lk(soundSnapshotMutex());
    soundSnapshotStorage() = descriptors;
}

std::string normalizeSoundKey(std::string_view sv) {
    std::string out;
    out.reserve(sv.size());
    for (char c : sv) {
        out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    }
    return out;
}

std::string humanizeSoundName(const std::string& id) {
    std::string raw = id;
    if (auto dot = raw.rfind('.'); dot != std::string::npos && dot + 1 < raw.size()) {
        raw = raw.substr(dot + 1);
    }
    std::string out;
    out.reserve(raw.size());
    bool capNext = true;
    for (char c : raw) {
        if (c == '_' || c == '-' || c == '.') {
            if (!out.empty() && out.back() != ' ') out.push_back(' ');
            capNext = true;
        } else {
            out.push_back(capNext ? static_cast<char>(std::toupper(static_cast<unsigned char>(c))) : c);
            capNext = false;
        }
    }
    return out.empty() ? id : out;
}

SoundSpec makePhysicalSpec(uint16_t routineId, float gain = 1.0f, float pitch = 1.0f) {
    SoundSpec s{};
    s.backend = SoundBackendType::BuiltinPhysical;
    s.builtinRoutineId = routineId;
    s.defaultGain = gain;
    s.defaultPitch = pitch;
    s.foleyDef.soundId = routineId;
    s.foleyDef.gainBase = 1.0f;
    s.foleyDef.panBase = 0.0f;
    return s;
}

SoundSpec makeSfxrSpec(const eatsfxr::Params& params, float gain = 1.0f, float pitch = 1.0f) {
    SoundSpec s{};
    s.backend = SoundBackendType::EatSfxr;
    s.sfxrParams = params;
    s.defaultGain = gain;
    s.defaultPitch = pitch;
    return s;
}

enum class BuiltinSpecKind : uint8_t {
    Physical = 0,
    SfxrStreak,
    SfxrSlash,
    SfxrHurt,
    SfxrHeal,
    SfxrEquip,
    SfxrFlee,
    SfxrDefeat
};

struct BuiltinSoundEntry {
    SoundHandle handle;
    const char* id;
    const char* displayName;
    const char* description;
    SoundCategory cat;
    BuiltinSpecKind specKind;
    uint16_t routineId;
    float gain;
    float pitch;
};

struct BuiltinAliasEntry {
    const char* alias;
    const char* canonical;
};

constexpr BuiltinSoundEntry kBuiltinSounds[] = {
    // 0..10: Core Card Foley & Built-in Events (1:1 with FoleySound::Snap..Streak)
    {SoundHandles::CardSnap,           "card.snap",            "Card Tap / Snap",    "Crisp card tap and edge snap",                 SoundCategory::CardFoley,  BuiltinSpecKind::Physical,   FoleySound::Snap,           1.0f,  1.0f},
    {SoundHandles::CardDeal,           "card.deal",            "Card Deal",          "Deck-lift flick, baize glide, and light tap",  SoundCategory::CardFoley,  BuiltinSpecKind::Physical,   FoleySound::Deal,           1.0f,  1.0f},
    {SoundHandles::CardPlace,          "card.place",           "Card Place / Drop",  "Card landing on table surface",                SoundCategory::CardFoley,  BuiltinSpecKind::Physical,   FoleySound::Place,          1.0f,  1.0f},
    {SoundHandles::CardShuffle,        "card.shuffle",         "Deck Shuffle",       "Riffle cascade and baize gather",              SoundCategory::CardFoley,  BuiltinSpecKind::Physical,   FoleySound::Shuffle,        1.0f,  1.0f},
    {SoundHandles::CardTexasPitch,     "card.texas_pitch",     "Deal Flurry",        "Rapid multi-card dealer pitch",                SoundCategory::CardFoley,  BuiltinSpecKind::Physical,   FoleySound::TexasPitch,     1.0f,  1.0f},
    {SoundHandles::CardFlip,           "card.flip",            "Card Flip",          "Edge peel friction into crisp flip snap",      SoundCategory::CardFoley,  BuiltinSpecKind::Physical,   FoleySound::Flip,           1.0f,  1.0f},
    {SoundHandles::CardSlide,          "card.slide",           "Card Slide / Sweep", "Velvet baize glide across tabletop",           SoundCategory::CardFoley,  BuiltinSpecKind::Physical,   FoleySound::Slide,          1.0f,  1.0f},
    {SoundHandles::GameSpectreWhisper, "game.spectre_whisper", "Spectre Whisper",    "Ethereal hazard and nether-sight shimmer",     SoundCategory::GameEvent,  BuiltinSpecKind::Physical,   FoleySound::SpectreWhisper, 1.0f,  1.0f},
    {SoundHandles::GameMagicTine,      "game.magic_tine",      "Magic Tine",         "Crystalline unlock and treasure tine",         SoundCategory::GameEvent,  BuiltinSpecKind::Physical,   FoleySound::MagicTine,      1.0f,  1.0f},
    {SoundHandles::CardDrag,           "card.drag",            "Card Drag",          "Soft airborne whoosh while dragging cards",    SoundCategory::CardFoley,  BuiltinSpecKind::Physical,   FoleySound::Drag,           1.0f,  1.0f},
    {SoundHandles::GameStreak,         "game.streak",          "Streak Arpeggio",    "Rising arcade chime for combo streaks",        SoundCategory::GameEvent,  BuiltinSpecKind::SfxrStreak, 0,                          1.0f,  1.0f},
    // 11..18: Dedicated GUI Sounds (decoupled from card.snap)
    {SoundHandles::UiClick,            "ui.click",             "UI Click",           "Standard button and menu click",               SoundCategory::UI,         BuiltinSpecKind::Physical,   FoleySound::Snap,           1.0f,  1.0f},
    {SoundHandles::UiConfirm,          "ui.confirm",           "UI Confirm",         "Positive confirmation / apply action",         SoundCategory::UI,         BuiltinSpecKind::Physical,   FoleySound::Snap,           1.0f,  1.08f},
    {SoundHandles::UiCancel,           "ui.cancel",            "UI Cancel",          "Cancel, back, or dismiss action",              SoundCategory::UI,         BuiltinSpecKind::Physical,   FoleySound::Snap,           0.90f, 0.88f},
    {SoundHandles::UiTab,              "ui.tab",               "Tab Switch",         "Switching tabs or filter categories",          SoundCategory::UI,         BuiltinSpecKind::Physical,   FoleySound::Snap,           0.95f, 0.95f},
    {SoundHandles::UiSlider,           "ui.slider",            "Slider Tick",        "Adjusting sliders and steppers",               SoundCategory::UI,         BuiltinSpecKind::Physical,   FoleySound::Snap,           0.72f, 1.04f},
    {SoundHandles::UiOpen,             "ui.open",              "Dialog Open",        "Opening a dialog or drawer",                   SoundCategory::UI,         BuiltinSpecKind::Physical,   FoleySound::Slide,          0.75f, 1.05f},
    {SoundHandles::UiClose,            "ui.close",             "Dialog Close",       "Closing a dialog or drawer",                   SoundCategory::UI,         BuiltinSpecKind::Physical,   FoleySound::Slide,          0.65f, 0.92f},
    {SoundHandles::UiKeypad,           "ui.keypad",            "Keypad Press",       "On-screen keypad key tap",                     SoundCategory::UI,         BuiltinSpecKind::Physical,   FoleySound::Snap,           0.95f, 1.02f},
    // 19: Dedicated Gameplay Event Sound
    {SoundHandles::GameFoundation,     "game.foundation",      "Foundation Chime",   "Placing a card onto a foundation pile",        SoundCategory::GameEvent,  BuiltinSpecKind::Physical,   FoleySound::Snap,           1.0f,  1.0f},
    // 20..25: Built-in Arcade / EatSfxr Presets
    {SoundHandles::SfxSlash,           "sfx.slash",            "Arcade Slash",       "Melee / weapon slash effect",                  SoundCategory::GameCustom, BuiltinSpecKind::SfxrSlash,  0,                          1.0f,  1.0f},
    {SoundHandles::SfxHurt,            "sfx.hurt",             "Arcade Hurt / Hit",  "Damage or impact effect",                      SoundCategory::GameCustom, BuiltinSpecKind::SfxrHurt,   0,                          1.0f,  1.0f},
    {SoundHandles::SfxHeal,            "sfx.heal",             "Arcade Heal",        "Potion / recovery chime",                      SoundCategory::GameCustom, BuiltinSpecKind::SfxrHeal,   0,                          1.0f,  1.0f},
    {SoundHandles::SfxEquip,           "sfx.equip",            "Arcade Equip",       "Equip weapon or item click",                   SoundCategory::GameCustom, BuiltinSpecKind::SfxrEquip,  0,                          1.0f,  1.0f},
    {SoundHandles::SfxFlee,            "sfx.flee",             "Arcade Flee",        "Retreat or whoosh effect",                     SoundCategory::GameCustom, BuiltinSpecKind::SfxrFlee,   0,                          1.0f,  1.0f},
    {SoundHandles::SfxDefeat,          "sfx.defeat",           "Arcade Defeat",      "Defeat / game over tone",                      SoundCategory::GameCustom, BuiltinSpecKind::SfxrDefeat, 0,                          1.0f,  1.0f}
};

constexpr BuiltinAliasEntry kBuiltinAliases[] = {
    {"snap", "card.snap"}, {"tap", "card.snap"}, {"cardsnap", "card.snap"},
    {"card_snap", "card.snap"}, {"cardtap", "card.snap"}, {"card_tap", "card.snap"},
    {"deal", "card.deal"}, {"card_deal", "card.deal"}, {"card_deal_series", "card.deal"},
    {"deal_series", "card.deal"}, {"single", "card.deal"}, {"card_single", "card.deal"},
    {"place", "card.place"}, {"drop", "card.place"}, {"cardplace", "card.place"},
    {"card_place", "card.place"}, {"carddrop", "card.place"}, {"card_drop", "card.place"},
    {"authentic_place", "card.place"},
    {"shuffle", "card.shuffle"}, {"deckshuffle", "card.shuffle"},
    {"deck_shuffle", "card.shuffle"}, {"riffle", "card.shuffle"},
    {"texas_pitch", "card.texas_pitch"}, {"texaspitch", "card.texas_pitch"},
    {"flurry", "card.texas_pitch"}, {"deal_flurry", "card.texas_pitch"},
    {"flip", "card.flip"}, {"turnover", "card.flip"},
    {"slide", "card.slide"}, {"sweep", "card.slide"},
    {"cardslide", "card.slide"}, {"card_slide", "card.slide"},
    {"drag", "card.drag"}, {"carddrag", "card.drag"}, {"card_drag", "card.drag"},
    {"woodclick", "ui.click"}, {"wood_click", "ui.click"}, {"click", "ui.click"},
    {"foundation", "game.foundation"}, {"foundation_chime", "game.foundation"}, {"foundationchime", "game.foundation"},
    {"streak", "game.streak"}, {"streakchime", "game.streak"}, {"streak_chime", "game.streak"},
    {"powerup", "game.streak"}, {"combo", "game.streak"},
    {"magic", "game.magic_tine"}, {"tine", "game.magic_tine"}, {"magic_tine", "game.magic_tine"},
    {"magictine", "game.magic_tine"}, {"unlock", "game.magic_tine"}, {"treasure", "game.magic_tine"}, {"chime", "game.magic_tine"},
    {"spectre", "game.spectre_whisper"}, {"spectrewhisper", "game.spectre_whisper"},
    {"spectre_whisper", "game.spectre_whisper"}, {"whisper", "game.spectre_whisper"},
    {"curse", "game.spectre_whisper"}, {"hazard", "game.spectre_whisper"},
    {"slash", "sfx.slash"}, {"hurt", "sfx.hurt"}, {"hit", "sfx.hurt"}, {"damage", "sfx.hurt"},
    {"heal", "sfx.heal"}, {"potion", "sfx.heal"}, {"equip", "sfx.equip"}, {"weapon", "sfx.equip"},
    {"flee", "sfx.flee"}, {"whoosh", "sfx.flee"}, {"defeat", "sfx.defeat"}, {"gameover", "sfx.defeat"}
};

SoundSpec buildBuiltinSpec(const BuiltinSoundEntry& e) {
    switch (e.specKind) {
        case BuiltinSpecKind::Physical:   return makePhysicalSpec(e.routineId, e.gain, e.pitch);
        case BuiltinSpecKind::SfxrStreak: return makeSfxrSpec(eatsfxr::presetStreak(), e.gain, e.pitch);
        case BuiltinSpecKind::SfxrSlash:  return makeSfxrSpec(eatsfxr::presetSlash(), e.gain, e.pitch);
        case BuiltinSpecKind::SfxrHurt:   return makeSfxrSpec(eatsfxr::presetHurt(), e.gain, e.pitch);
        case BuiltinSpecKind::SfxrHeal:   return makeSfxrSpec(eatsfxr::presetHeal(), e.gain, e.pitch);
        case BuiltinSpecKind::SfxrEquip:  return makeSfxrSpec(eatsfxr::presetEquip(), e.gain, e.pitch);
        case BuiltinSpecKind::SfxrFlee:   return makeSfxrSpec(eatsfxr::presetFlee(), e.gain, e.pitch);
        case BuiltinSpecKind::SfxrDefeat: return makeSfxrSpec(eatsfxr::presetDefeat(), e.gain, e.pitch);
    }
    return makePhysicalSpec(e.routineId, e.gain, e.pitch);
}

} // namespace

void AudioFoleyEngine::initBuiltinSoundRegistry() {
    std::lock_guard<std::recursive_mutex> lk(soundRegistryMutex_);
    if (!soundDescriptors_.empty()) return;

    soundDescriptors_.resize(sizeof(kBuiltinSounds) / sizeof(kBuiltinSounds[0]));
    for (const auto& e : kBuiltinSounds) {
        SoundDescriptor d{};
        d.handle = e.handle;
        d.id = e.id;
        d.displayName = e.displayName;
        d.description = e.description;
        d.category = e.cat;
        d.isGameScoped = false;
        d.defaultSpec = buildBuiltinSpec(e);
        if (soundDescriptors_.size() <= e.handle) {
            soundDescriptors_.resize(static_cast<size_t>(e.handle) + 1);
        }
        soundDescriptors_[e.handle] = std::move(d);
        soundIdToHandle_[e.id] = e.handle;
    }

    for (const auto& a : kBuiltinAliases) {
        soundAliases_[a.alias] = a.canonical;
    }

    rebuildResolvedSoundTable();
}

std::string AudioFoleyEngine::canonicalSoundId(std::string_view idOrAlias) const {
    std::lock_guard<std::recursive_mutex> lk(soundRegistryMutex_);
    std::string key = normalizeSoundKey(idOrAlias);
    if (key.empty()) return {};
    if (soundIdToHandle_.find(key) != soundIdToHandle_.end()) return key;
    if (auto it = soundAliases_.find(key); it != soundAliases_.end()) {
        return it->second;
    }
    // Also check "sfx.<key>" for game-registered EatSfxr sounds
    std::string sfxKey = "sfx." + key;
    if (soundIdToHandle_.find(sfxKey) != soundIdToHandle_.end()) return sfxKey;
    return key;
}

SoundHandle AudioFoleyEngine::resolveSoundHandle(std::string_view idOrAlias) const {
    std::lock_guard<std::recursive_mutex> lk(soundRegistryMutex_);
    std::string key = normalizeSoundKey(idOrAlias);
    if (key.empty()) return kInvalidSoundHandle;
    if (auto it = soundIdToHandle_.find(key); it != soundIdToHandle_.end()) {
        return it->second;
    }
    if (auto ait = soundAliases_.find(key); ait != soundAliases_.end()) {
        if (auto it = soundIdToHandle_.find(ait->second); it != soundIdToHandle_.end()) {
            return it->second;
        }
    }
    std::string sfxKey = "sfx." + key;
    if (auto it = soundIdToHandle_.find(sfxKey); it != soundIdToHandle_.end()) {
        return it->second;
    }
    return kInvalidSoundHandle;
}

SoundHandle AudioFoleyEngine::registerSound(const SoundDescriptor& desc) {
    std::lock_guard<std::recursive_mutex> lk(soundRegistryMutex_);
    if (soundDescriptors_.empty()) initBuiltinSoundRegistry();

    std::string key = normalizeSoundKey(desc.id);
    if (key.empty()) return kInvalidSoundHandle;

    if (auto it = soundIdToHandle_.find(key); it != soundIdToHandle_.end()) {
        SoundHandle h = it->second;
        auto& existing = soundDescriptors_[h];
        if (!desc.displayName.empty()) existing.displayName = desc.displayName;
        if (!desc.description.empty()) existing.description = desc.description;
        existing.defaultSpec = desc.defaultSpec;
        if (desc.packSpec) existing.packSpec = desc.packSpec;
        if (desc.gameSpec) existing.gameSpec = desc.gameSpec;
        rebuildResolvedSoundTable();
        return h;
    }

    if (soundDescriptors_.size() >= kMaxRegisteredSounds) {
        return kInvalidSoundHandle;
    }

    SoundHandle h = static_cast<SoundHandle>(soundDescriptors_.size());
    SoundDescriptor copy = desc;
    copy.handle = h;
    copy.id = key;
    if (copy.displayName.empty()) copy.displayName = humanizeSoundName(key);
    if (auto ovIt = userSoundOverrides_.find(key); ovIt != userSoundOverrides_.end()) {
        copy.userOverride = ovIt->second;
    }
    soundDescriptors_.push_back(std::move(copy));
    soundIdToHandle_[key] = h;
    rebuildResolvedSoundTable();
    return h;
}

void AudioFoleyEngine::registerSoundAlias(const std::string& alias, const std::string& canonicalId) {
    std::lock_guard<std::recursive_mutex> lk(soundRegistryMutex_);
    if (soundDescriptors_.empty()) initBuiltinSoundRegistry();
    std::string a = normalizeSoundKey(alias);
    std::string c = canonicalSoundId(canonicalId);
    if (!a.empty() && !c.empty()) {
        soundAliases_[std::move(a)] = std::move(c);
    }
}

bool AudioFoleyEngine::setPackSoundSpec(std::string_view idOrAlias, const SoundSpec& spec) {
    std::lock_guard<std::recursive_mutex> lk(soundRegistryMutex_);
    if (soundDescriptors_.empty()) initBuiltinSoundRegistry();
    SoundHandle h = resolveSoundHandle(idOrAlias);
    if (h == kInvalidSoundHandle || h >= soundDescriptors_.size()) {
        // Auto-register custom pack sound if it has a non-empty ID
        std::string key = normalizeSoundKey(idOrAlias);
        if (key.empty() || soundDescriptors_.size() >= kMaxRegisteredSounds) return false;
        SoundDescriptor d{};
        d.id = key;
        d.displayName = humanizeSoundName(key);
        d.description = "Custom sound pack definition";
        d.category = SoundCategory::CardFoley;
        d.isGameScoped = false;
        d.defaultSpec = spec;
        d.packSpec = spec;
        return registerSound(d) != kInvalidSoundHandle;
    }
    soundDescriptors_[h].packSpec = spec;
    rebuildResolvedSoundTable();
    return true;
}

void AudioFoleyEngine::clearPackSoundSpecs() {
    std::lock_guard<std::recursive_mutex> lk(soundRegistryMutex_);
    for (auto& d : soundDescriptors_) {
        d.packSpec.reset();
    }
    rebuildResolvedSoundTable();
}

SoundHandle AudioFoleyEngine::setGameSoundSpec(const std::string& id,
                                               const SoundSpec& spec,
                                               const std::string& displayName,
                                               const std::string& description,
                                               SoundCategory category) {
    std::lock_guard<std::recursive_mutex> lk(soundRegistryMutex_);
    if (soundDescriptors_.empty()) initBuiltinSoundRegistry();

    std::string key = normalizeSoundKey(id);
    if (key.empty()) return kInvalidSoundHandle;

    SoundHandle h = resolveSoundHandle(key);
    if (h != kInvalidSoundHandle && h < soundDescriptors_.size()) {
        soundDescriptors_[h].gameSpec = spec;
        if (!displayName.empty()) soundDescriptors_[h].displayName = displayName;
        if (!description.empty()) soundDescriptors_[h].description = description;
        rebuildResolvedSoundTable();
        return h;
    }

    // Namespace bare game SFX names under "sfx." for clean grouping, and alias the bare name
    std::string canonicalKey = (key.find('.') == std::string::npos) ? ("sfx." + key) : key;
    if (auto it = soundIdToHandle_.find(canonicalKey); it != soundIdToHandle_.end()) {
        SoundHandle existing = it->second;
        soundDescriptors_[existing].gameSpec = spec;
        if (!displayName.empty()) soundDescriptors_[existing].displayName = displayName;
        if (!description.empty()) soundDescriptors_[existing].description = description;
        rebuildResolvedSoundTable();
        return existing;
    }

    if (soundDescriptors_.size() >= kMaxRegisteredSounds) {
        return kInvalidSoundHandle;
    }

    SoundHandle newH = static_cast<SoundHandle>(soundDescriptors_.size());
    SoundDescriptor d{};
    d.handle = newH;
    d.id = canonicalKey;
    d.displayName = displayName.empty() ? humanizeSoundName(canonicalKey) : displayName;
    d.description = description.empty() ? "Game-defined procedural sound" : description;
    d.category = category;
    d.isGameScoped = true;
    d.defaultSpec = spec;
    d.gameSpec = spec;
    if (auto ovIt = userSoundOverrides_.find(canonicalKey); ovIt != userSoundOverrides_.end()) {
        d.userOverride = ovIt->second;
    }
    soundDescriptors_.push_back(std::move(d));
    soundIdToHandle_[canonicalKey] = newH;
    if (canonicalKey != key) {
        soundAliases_[key] = canonicalKey;
    }
    rebuildResolvedSoundTable();
    return newH;
}

void AudioFoleyEngine::clearGameScopedSounds() {
    std::lock_guard<std::recursive_mutex> lk(soundRegistryMutex_);
    if (soundDescriptors_.empty()) return;

    // Clear gameSpec overrides on built-in sounds
    for (auto& d : soundDescriptors_) {
        if (!d.isGameScoped) {
            d.gameSpec.reset();
        }
    }

    // Truncate any game-scoped entries appended after built-in sounds
    bool removedAny = false;
    while (!soundDescriptors_.empty() && soundDescriptors_.back().isGameScoped) {
        const std::string removedId = soundDescriptors_.back().id;
        soundIdToHandle_.erase(removedId);
        // Remove any aliases pointing to this removed game-scoped ID
        for (auto it = soundAliases_.begin(); it != soundAliases_.end(); ) {
            if (it->second == removedId) it = soundAliases_.erase(it);
            else ++it;
        }
        soundDescriptors_.pop_back();
        removedAny = true;
    }
    (void)removedAny;
    rebuildResolvedSoundTable();
}

void AudioFoleyEngine::setSoundOverride(const std::string& canonicalId, const SoundOverride& ov) {
    std::lock_guard<std::recursive_mutex> lk(soundRegistryMutex_);
    if (soundDescriptors_.empty()) initBuiltinSoundRegistry();
    std::string key = canonicalSoundId(canonicalId);
    if (key.empty()) return;

    if (ov.isDefault()) {
        userSoundOverrides_.erase(key);
    } else {
        SoundOverride clamped = ov;
        clamped.gain = std::clamp(clamped.gain, 0.0f, 1.5f);
        userSoundOverrides_[key] = clamped;
    }

    if (auto it = soundIdToHandle_.find(key); it != soundIdToHandle_.end()) {
        SoundHandle h = it->second;
        if (h < soundDescriptors_.size()) {
            soundDescriptors_[h].userOverride = ov.isDefault() ? SoundOverride{} : userSoundOverrides_[key];
        }
    }
    rebuildResolvedSoundTable();
}

void AudioFoleyEngine::applySoundOverrides(const std::unordered_map<std::string, SoundOverride>& overrides) {
    std::lock_guard<std::recursive_mutex> lk(soundRegistryMutex_);
    if (soundDescriptors_.empty()) initBuiltinSoundRegistry();

    userSoundOverrides_.clear();
    for (auto& d : soundDescriptors_) {
        d.userOverride = SoundOverride{};
    }

    for (const auto& [rawId, ov] : overrides) {
        if (ov.isDefault()) continue;
        std::string key = canonicalSoundId(rawId);
        if (key.empty()) continue;
        SoundOverride clamped = ov;
        clamped.gain = std::clamp(clamped.gain, 0.0f, 1.5f);
        userSoundOverrides_[key] = clamped;
        if (auto it = soundIdToHandle_.find(key); it != soundIdToHandle_.end()) {
            SoundHandle h = it->second;
            if (h < soundDescriptors_.size()) {
                soundDescriptors_[h].userOverride = clamped;
            }
        }
    }
    rebuildResolvedSoundTable();
}

void AudioFoleyEngine::resetSoundOverrides() {
    std::lock_guard<std::recursive_mutex> lk(soundRegistryMutex_);
    userSoundOverrides_.clear();
    for (auto& d : soundDescriptors_) {
        d.userOverride = SoundOverride{};
    }
    rebuildResolvedSoundTable();
}

std::vector<SoundDescriptor> AudioFoleyEngine::listRegisteredSounds(std::optional<SoundCategory> filter) const {
    std::lock_guard<std::recursive_mutex> lk(soundRegistryMutex_);
    std::vector<SoundDescriptor> out;
    out.reserve(soundDescriptors_.size());
    for (const auto& d : soundDescriptors_) {
        if (d.id.empty()) continue;
        if (filter && d.category != *filter) continue;
        out.push_back(d);
    }
    return out;
}

std::optional<SoundDescriptor> AudioFoleyEngine::getSoundDescriptor(std::string_view idOrAlias) const {
    std::lock_guard<std::recursive_mutex> lk(soundRegistryMutex_);
    SoundHandle h = resolveSoundHandle(idOrAlias);
    if (h == kInvalidSoundHandle || h >= soundDescriptors_.size()) return std::nullopt;
    return soundDescriptors_[h];
}

bool AudioFoleyEngine::triggerSoundById(std::string_view idOrAlias,
                                        float intensity,
                                        float pan,
                                        float pitchScale,
                                        float posY,
                                        float posZ) {
    SoundHandle h = resolveSoundHandle(idOrAlias);
    if (h == kInvalidSoundHandle) return false;
    triggerSound(h, intensity, pan, pitchScale, posY, posZ);
    return true;
}

std::vector<SoundDescriptor> AudioFoleyEngine::registeredSoundsSnapshot(std::optional<SoundCategory> filter) {
    std::lock_guard<std::mutex> lk(soundSnapshotMutex());
    std::vector<SoundDescriptor> out;
    out.reserve(soundSnapshotStorage().size());
    for (const auto& d : soundSnapshotStorage()) {
        if (d.id.empty()) continue;
        if (filter && d.category != *filter) continue;
        out.push_back(d);
    }
    return out;
}

void AudioFoleyEngine::rebuildResolvedSoundTable() {
    std::lock_guard<std::recursive_mutex> lk(soundRegistryMutex_);
    waitForAudioEpochSafe(lastSoundTableSwapEpoch_);

    const uint32_t inactiveIdx = 1u - activeSoundTableIdx_.load(std::memory_order_relaxed);
    ResolvedSoundTable& table = resolvedSoundTables_[inactiveIdx];
    for (auto& slot : table.slots) {
        slot = ResolvedSoundSlot{};
    }

    auto resolveActiveSpec = [&](SoundHandle startHandle, bool followUserRemap) -> SoundSpec {
        SoundHandle cur = startHandle;
        float accumGain = 1.0f;
        float accumPitch = 1.0f;
        for (int depth = 0; depth < 4; ++depth) {
            if (cur >= soundDescriptors_.size()) break;
            const auto& d = soundDescriptors_[cur];

            // 1. User remap (only on the initial slot or if chained)
            if (followUserRemap && depth == 0 && !d.userOverride.remapTo.empty()) {
                SoundHandle target = resolveSoundHandle(d.userOverride.remapTo);
                if (target != kInvalidSoundHandle && target != cur) {
                    cur = target;
                    continue;
                }
            }

            // 2. Effective spec priority: gameSpec > packSpec > defaultSpec
            const SoundSpec& eff = d.gameSpec ? *d.gameSpec
                                 : (d.packSpec ? *d.packSpec : d.defaultSpec);

            if (eff.backend == SoundBackendType::Alias && !eff.aliasTargetId.empty()) {
                accumGain *= eff.defaultGain;
                accumPitch *= eff.defaultPitch;
                SoundHandle target = resolveSoundHandle(eff.aliasTargetId);
                if (target != kInvalidSoundHandle && target != cur) {
                    cur = target;
                    continue;
                }
            }

            SoundSpec out = eff;
            out.defaultGain *= accumGain;
            out.defaultPitch *= accumPitch;
            return out;
        }
        return makePhysicalSpec(FoleySound::Snap);
    };

    const size_t count = std::min(soundDescriptors_.size(), kMaxRegisteredSounds);
    for (size_t i = 0; i < count; ++i) {
        const auto& d = soundDescriptors_[i];
        if (d.id.empty()) continue;

        ResolvedSoundSlot& slot = table.slots[i];
        slot.valid = true;
        slot.muted = d.userOverride.muted;
        slot.spec = resolveActiveSpec(static_cast<SoundHandle>(i), /*followUserRemap=*/true);
        slot.gainScale = std::clamp(d.userOverride.gain * slot.spec.defaultGain, 0.0f, 3.0f);
        slot.pitchScale = std::clamp(slot.spec.defaultPitch, 0.25f, 4.0f);
    }

    activeSoundTableIdx_.store(inactiveIdx, std::memory_order_release);
    lastSoundTableSwapEpoch_ = audioCallbackEpoch_.load(std::memory_order_acquire);
    publishSoundSnapshot(soundDescriptors_);
}

} // namespace solengine
