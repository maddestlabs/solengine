#ifndef SOLENGINE_I18N_HPP
#define SOLENGINE_I18N_HPP

#include <cstdint>
#include <initializer_list>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace solengine {

struct LocaleInfo {
    const char* code;        // "auto", "en", "es", "fr", "de", "pt", "it", "nl", "pl", "ru", "pseudo"
    const char* nativeName;  // e.g. "Español", "Français", "Deutsch", "Русский"
    const char* englishName; // e.g. "Spanish", "French", "German", "Russian"
};

struct GameLocaleOverlay {
    std::string name;
    std::string description;
};

/**
 * Lightweight, zero-dependency Tier 1 localization manager.
 * - Uses flat JSON catalogs (locales/<lang>.json + optional locales/games.<lang>.json).
 * - Always falls back to the provided English string if a key is missing.
 * - Includes built-in "auto" (OS/browser detection) and "pseudo" (layout expansion audit).
 */
class I18n {
public:
    static I18n& instance();

    void initialize(const std::string& localeCode = "auto", const std::string& localesDir = "locales");
    bool setLocale(const std::string& localeCode);

    [[nodiscard]] const std::string& configuredLocale() const noexcept { return configuredLocale_; }
    [[nodiscard]] const std::string& activeLocale() const noexcept { return activeLocale_; }
    [[nodiscard]] bool isEnglish() const noexcept { return activeLocale_ == "en"; }
    [[nodiscard]] bool isPseudo() const noexcept { return activeLocale_ == "pseudo"; }

    // Translate a UI key; returns fallback if not present in the active locale.
    [[nodiscard]] std::string_view tr(std::string_view key, std::string_view fallback) const;

    // Translate with positional placeholders {0}, {1}, ...
    [[nodiscard]] std::string trf(std::string_view key,
                                  std::string_view fallback,
                                  std::initializer_list<std::string_view> args) const;

    // Game catalog overlays (locales/games.<lang>.json keyed by game.id).
    [[nodiscard]] std::string_view trGameName(const std::string& gameId, std::string_view fallback) const;
    [[nodiscard]] std::string_view trGameDesc(const std::string& gameId, std::string_view fallback) const;

    [[nodiscard]] static std::string detectSystemLocale();
    [[nodiscard]] static const std::vector<LocaleInfo>& supportedLocales();
    [[nodiscard]] static std::string normalizeLocaleCode(std::string_view raw);

private:
    I18n() = default;

    bool loadCatalogFile(const std::string& path);
    bool loadGameOverlayFile(const std::string& path);
    bool loadGameOverlayFromJson(std::string_view content);
    void fetchGameOverlayAsync(const std::string& resolvedLocale, uint32_t generation);
    [[nodiscard]] std::string makePseudo(std::string_view text) const;

    std::string localesDir_{"locales"};
    std::string configuredLocale_{"auto"};
    std::string activeLocale_{"en"};
    uint32_t localeGeneration_{0};
    std::unordered_map<std::string, std::string> strings_;
    std::unordered_map<std::string, GameLocaleOverlay> gameOverlays_;
    mutable std::unordered_map<std::string, std::string> pseudoCache_;
};

// Concise global helpers for UI call sites.
[[nodiscard]] inline std::string_view tr(std::string_view key, std::string_view fallback) {
    return I18n::instance().tr(key, fallback);
}

[[nodiscard]] inline std::string trf(std::string_view key,
                                     std::string_view fallback,
                                     std::initializer_list<std::string_view> args) {
    return I18n::instance().trf(key, fallback, args);
}

} // namespace solengine

#endif // SOLENGINE_I18N_HPP
