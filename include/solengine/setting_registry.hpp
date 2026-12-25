#ifndef SOLENGINE_SETTING_REGISTRY_HPP
#define SOLENGINE_SETTING_REGISTRY_HPP

#include "solengine/command_registry.hpp"
#include "solengine/settings_manager.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <unordered_set>
#include <variant>
#include <vector>

namespace solengine {

enum class SettingType : uint8_t {
    Bool = 0,
    Int,
    Float,
    Enum,
    String
};

enum class SettingCategory : uint8_t {
    Game = 0,
    Deck,
    Scene,
    Display,
    Audio,
    Accessibility
};

enum class SettingSideEffect : uint8_t {
    None = 0,         // Save only (takes effect on next deal or read)
    ApplyRuntime,     // Lightweight applyEffectiveSettings(false)
    ApplyTextures,    // Full applyEffectiveSettings(true) (theme/deck/back/style/postfx)
    RestartRequired   // Persisted only; takes effect on next app launch
};

enum class SettingDynamicCatalog : uint8_t {
    None = 0,
    Presets,
    SoundPacks,
    Ambiences,
    MusicTracks,
    Decks,
    CardBacks,
    CardStyles,
    CardStyleOptions,
    Themes,
    ThemeOptions,
    PostFx,
    PostFxOptions,
    VictoryAnims
};

struct StaticSettingOption {
    const char* id;
    const char* label;
    int value;
};

struct SettingOption {
    std::string id;
    std::string label;
    int value{0};
};

struct SettingValue {
    std::variant<bool, int64_t, double, std::string> data{false};

    SettingValue() = default;
    SettingValue(bool v) : data(v) {}
    SettingValue(int v) : data(static_cast<int64_t>(v)) {}
    SettingValue(int64_t v) : data(v) {}
    SettingValue(uint32_t v) : data(static_cast<int64_t>(v)) {}
    SettingValue(float v) : data(static_cast<double>(v)) {}
    SettingValue(double v) : data(v) {}
    SettingValue(std::string v) : data(std::move(v)) {}
    SettingValue(const char* v) : data(std::string(v ? v : "")) {}

    [[nodiscard]] bool isBool() const noexcept { return std::holds_alternative<bool>(data); }
    [[nodiscard]] bool isInt() const noexcept { return std::holds_alternative<int64_t>(data); }
    [[nodiscard]] bool isDouble() const noexcept { return std::holds_alternative<double>(data); }
    [[nodiscard]] bool isString() const noexcept { return std::holds_alternative<std::string>(data); }

    [[nodiscard]] bool asBool(bool fallback = false) const noexcept;
    [[nodiscard]] int64_t asInt(int64_t fallback = 0) const noexcept;
    [[nodiscard]] double asDouble(double fallback = 0.0) const noexcept;
    [[nodiscard]] float asFloat(float fallback = 0.0f) const noexcept { return static_cast<float>(asDouble(fallback)); }
    [[nodiscard]] std::string asString() const;
};

/**
 * Pure POD metadata descriptor stored in static .rdata (zero heap allocations,
 * zero std::function vtables, zero EH unwind tables at startup).
 */
struct SettingDescriptor {
    uint16_t id{0};
    const char* key{""};                  // Canonical key, e.g. "audio.muted"
    const char* aliases{""};              // Space-separated aliases, e.g. "muted mute"
    const char* title{""};                // Human-readable title
    const char* description{""};          // Concise description
    const char* keywords{""};             // Search & accessibility keywords
    SettingCategory category{SettingCategory::Game};
    CommandCategory paletteCategory{CommandCategory::Settings};
    SettingType type{SettingType::Bool};
    SettingSideEffect sideEffect{SettingSideEffect::ApplyRuntime};
    SettingDynamicCatalog dynamicCatalog{SettingDynamicCatalog::None};

    double minVal{0.0};
    double maxVal{1.0};
    double step{0.1};
    bool isPercent{false};
    const char* unit{""};

    const StaticSettingOption* enumOptions{nullptr};
    size_t enumOptionCount{0};
};

struct SettingDescriptorSpan {
    const SettingDescriptor* ptr{nullptr};
    size_t count{0};

    [[nodiscard]] const SettingDescriptor* begin() const noexcept { return ptr; }
    [[nodiscard]] const SettingDescriptor* end() const noexcept { return ptr + count; }
    [[nodiscard]] size_t size() const noexcept { return count; }
    [[nodiscard]] const SettingDescriptor& operator[](size_t i) const noexcept { return ptr[i]; }
};

/**
 * Unified runtime settings registry over AppSettings.
 * Single source of truth powering:
 *  - Command Palette (full keyboard-accessible control of every setting)
 *  - Eatscript API (sol.get_setting / sol.set_setting / sol.list_settings)
 *  - Web/Emscripten & C API (solengine_get_setting / solengine_set_setting / solengine_list_settings_json)
 *  - CLI overrides (--set key=value, --list-settings)
 */
class SettingRegistry {
public:
    using ApplyCallback = std::function<void(SettingSideEffect effect, const std::string& key)>;

    static SettingRegistry& instance();

    [[nodiscard]] SettingDescriptorSpan descriptors() const noexcept;
    [[nodiscard]] const SettingDescriptor* find(const std::string& keyOrAlias) const;

    [[nodiscard]] std::optional<SettingValue> get(const std::string& keyOrAlias, const AppSettings& s) const;
    [[nodiscard]] std::optional<SettingValue> get(const std::string& keyOrAlias) const;
    [[nodiscard]] std::string getDisplayValue(const std::string& keyOrAlias, const AppSettings& s) const;
    [[nodiscard]] std::string getDisplayValue(const std::string& keyOrAlias) const;

    bool set(const std::string& keyOrAlias, const SettingValue& val, AppSettings& s, SettingSideEffect* outEffect = nullptr) const;
    bool setFromString(const std::string& keyOrAlias, const std::string& strVal, AppSettings& s, SettingSideEffect* outEffect = nullptr) const;
    bool cycleOrStep(const std::string& keyOrAlias, int delta, AppSettings& s, SettingSideEffect* outEffect = nullptr) const;
    bool resetToDefault(const std::string& keyOrAlias, AppSettings& s, SettingSideEffect* outEffect = nullptr) const;

    [[nodiscard]] std::vector<SettingOption> resolveOptions(const SettingDescriptor& desc, const AppSettings& s) const;

    // Runtime apply bridge (registered by TableRenderer when interactive session is active)
    void setApplyCallback(ApplyCallback cb);
    bool applySetting(const std::string& keyOrAlias, const SettingValue& val, bool save = true) const;
    bool applySettingFromString(const std::string& keyOrAlias, const std::string& strVal, bool save = true) const;
    bool cycleAndApply(const std::string& keyOrAlias, int delta = 1, bool save = true) const;
    bool resetAndApply(const std::string& keyOrAlias, bool save = true) const;

    // Auto-register all settings into CommandRegistry for the Command Palette
    void registerPaletteCommands(
        CommandRegistry& registry,
        const std::unordered_set<std::string>& skipKeys = {}
    ) const;

    // Export full registry schema & current values as JSON
    [[nodiscard]] std::string toJsonList(const AppSettings& s) const;
    [[nodiscard]] std::string toJsonList() const;

    [[nodiscard]] static const char* categoryName(SettingCategory cat) noexcept;
    [[nodiscard]] static const char* typeName(SettingType type) noexcept;

private:
    SettingRegistry() = default;
    ApplyCallback applyCallback_;
};

} // namespace solengine

#endif // SOLENGINE_SETTING_REGISTRY_HPP
