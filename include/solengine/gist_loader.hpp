#ifndef SOLENGINE_GIST_LOADER_HPP
#define SOLENGINE_GIST_LOADER_HPP

#include <string>
#include <vector>

namespace solengine {

struct GistFetchedFile {
    std::string filename;
    std::string content;
};

struct GistFetchResult {
    bool ok{false};
    std::string error;
    std::string sourceLabel;
    std::vector<GistFetchedFile> files;
};

/**
 * Platform-specific HTTPS fetcher for GitHub Gists and direct .eats URLs.
 * - Windows native: uses built-in WinHTTP (winhttp.lib) + solengine::json::parse.
 * - Emscripten/Web: delegates HTTPS fetch to JS window.solengineFetchGist() via EM_ASM.
 */
class GistLoader {
public:
    /// Normalize user input (Gist ID, gist.github.com URL, GitHub blob URL, or raw URL).
    /// Returns true if input looks like a GitHub Gist ID/page (outGistId populated),
    /// or false if it should be fetched as a direct URL (outDirectUrl populated).
    static bool classifyInput(const std::string& rawInput,
                              std::string& outGistId,
                              std::string& outDirectUrl);

    /// Synchronous blocking fetch (call from a background worker thread on native).
    static GistFetchResult fetchSync(const std::string& rawInput);

    /// Web-only async trigger: invokes window.solengineFetchGist(input) in JS.
    /// Returns true if the web fetch was dispatched.
    static bool dispatchWebFetch(const std::string& rawInput);
};

} // namespace solengine

#endif // SOLENGINE_GIST_LOADER_HPP
