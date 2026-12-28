#ifndef SOLENGINE_EATS_PACKAGE_LOADER_HPP
#define SOLENGINE_EATS_PACKAGE_LOADER_HPP

#include <functional>
#include <string>
#include <vector>

namespace eatsbits::eatscript {
class Evaluator;
}

namespace solengine {

class AudioFoleyEngine;

struct EatsLoadResult {
    bool ok{false};
    std::string error;
    std::vector<std::string> gameIds;
    std::vector<std::string> seriesIds;
    std::vector<std::string> themeIds;
    std::vector<std::string> deckIds;
    std::vector<std::string> ambienceIds;
    std::vector<std::string> soundPackIds;
    std::vector<std::string> postFxIds;
    std::vector<std::string> presetIds;
    std::vector<std::string> musicTrackIds;
    std::vector<std::string> musicPlaylistIds;
    std::vector<std::string> victoryAnimIds;

    [[nodiscard]] bool hasAnyAsset() const noexcept {
        return !gameIds.empty() || !seriesIds.empty() || !themeIds.empty() ||
               !deckIds.empty() || !ambienceIds.empty() || !soundPackIds.empty() ||
               !postFxIds.empty() || !presetIds.empty() ||
               !musicTrackIds.empty() || !musicPlaylistIds.empty() ||
               !victoryAnimIds.empty();
    }
};

/**
 * Unified .eats v2 package loader and router.
 * Evaluates any .eats file (single-asset, multi-game series, or full themed bundle)
 * and registers all defined games, themes, decks, ambience, sound packs, post-FX,
 * presets, and series into their respective runtime registries.
 */
class EatsPackageLoader {
public:
    /// Resolve a named asset collection directory (e.g. "ambience", "sounds", "games")
    /// across standard native, build-relative, and Emscripten virtual FS search paths.
    static std::string resolveAssetDirectory(const std::string& dirName);

    /// Return a sorted list of all `.eats` file paths inside the resolved asset directory.
    static std::vector<std::string> listEatsFiles(const std::string& dirName);

    using AssetHookRegistrar = std::function<void(
        eatsbits::eatscript::Evaluator& ev,
        const std::string& source,
        const std::string& virtualPath,
        EatsLoadResult& outResult,
        AudioFoleyEngine* foley
    )>;

    /// Register optional visual/audio asset handlers (themes, decks, ambience, sound packs,
    /// post-FX, presets, music). Headless targets omit this and automatically stub them as no-ops.
    static void setAssetHookRegistrar(AssetHookRegistrar registrar);

    static bool loadFile(const std::string& filePath,
                         EatsLoadResult& outResult,
                         AudioFoleyEngine* foley = nullptr);

    static bool loadSource(const std::string& source,
                           const std::string& virtualPath,
                           EatsLoadResult& outResult,
                           AudioFoleyEngine* foley = nullptr);
};

} // namespace solengine

#endif // SOLENGINE_EATS_PACKAGE_LOADER_HPP
