#pragma once
#ifndef SOLENGINE_PLATFORM_URL_HPP
#define SOLENGINE_PLATFORM_URL_HPP

#include <cstdlib>
#include <string>

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#elif defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#endif

namespace solengine {

// Open an external HTTP/HTTPS URL in the user's default browser.
inline void openExternalUrl(const char* url) {
    if (!url || !*url) return;
#if defined(__EMSCRIPTEN__)
    EM_ASM({
        const u = UTF8ToString($0);
        if (u) window.open(u, '_blank', 'noopener,noreferrer');
    }, url);
#elif defined(_WIN32)
    ShellExecuteA(nullptr, "open", url, nullptr, nullptr, SW_SHOWNORMAL);
#elif defined(__APPLE__)
    std::string cmd = std::string("open \"") + url + "\"";
    (void)std::system(cmd.c_str());
#else
    std::string cmd = std::string("xdg-open \"") + url + "\" >/dev/null 2>&1 &";
    (void)std::system(cmd.c_str());
#endif
}

inline void openExternalUrl(const std::string& url) {
    openExternalUrl(url.c_str());
}

} // namespace solengine

#endif // SOLENGINE_PLATFORM_URL_HPP
