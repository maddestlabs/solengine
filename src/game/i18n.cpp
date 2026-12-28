#include "solengine/i18n.hpp"
#include "solengine/json_parser.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <sstream>

#if defined(_WIN32) && !defined(__EMSCRIPTEN__)
#include <windows.h>
#elif defined(__EMSCRIPTEN__)
#include <emscripten.h>
#endif

namespace solengine {

namespace {

bool readFileText(const std::string& path, std::string& out) {
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs.is_open()) return false;
    std::ostringstream oss;
    oss << ifs.rdbuf();
    out = oss.str();
    return !out.empty();
}

std::string resolveLocaleFile(const std::string& dir, const std::string& filename) {
    const std::string candidates[] = {
        dir + "/" + filename,
        "/" + dir + "/" + filename,
        "locales/" + filename,
        "/locales/" + filename,
    };
    for (const auto& c : candidates) {
        std::ifstream test(c, std::ios::binary);
        if (test.good()) return c;
    }
    return {};
}

} // namespace

I18n& I18n::instance() {
    static I18n inst;
    return inst;
}

const std::vector<LocaleInfo>& I18n::supportedLocales() {
    static const std::vector<LocaleInfo> kLocales = {
        {"auto",   "Auto",            "Auto (System)"},
        {"en",     "English",         "English"},
        {"es",     "Español",         "Spanish"},
        {"fr",     "Français",        "French"},
        {"de",     "Deutsch",         "German"},
        {"pt",     "Português",       "Portuguese"},
        {"it",     "Italiano",        "Italian"},
        {"pl",     "Polski",          "Polish"},
        {"ru",     "Русский",         "Russian"},
        {"pseudo", "[Psêûdö ~~~~]",   "Pseudo (Layout Test)"},
    };
    return kLocales;
}

std::string I18n::normalizeLocaleCode(std::string_view raw) {
    std::string s;
    s.reserve(raw.size());
    for (unsigned char c : raw) {
        if (c == '-' || c == '_' || c == '.' || c == '@') break;
        if (std::isalpha(c)) s.push_back(static_cast<char>(std::tolower(c)));
    }
    if (s == "auto" || s == "pseudo") return s;
    for (const auto& loc : supportedLocales()) {
        if (s == loc.code) return s;
    }
    // Map Ukrainian to Russian only if uk.json isn't present; otherwise default English
    return "en";
}

std::string I18n::detectSystemLocale() {
#if defined(__EMSCRIPTEN__)
    char* jsLang = static_cast<char*>(EM_ASM_PTR({
        var lang = (navigator.languages && navigator.languages.length > 0)
            ? navigator.languages[0]
            : (navigator.language || 'en');
        return stringToNewUTF8(String(lang));
    }));
    std::string detected = "en";
    if (jsLang) {
        detected = normalizeLocaleCode(jsLang);
        std::free(jsLang);
    }
    return detected == "auto" ? "en" : detected;
#elif defined(_WIN32)
    LANGID langId = GetUserDefaultUILanguage();
    const WORD primary = PRIMARYLANGID(langId);
    switch (primary) {
        case LANG_SPANISH:    return "es";
        case LANG_FRENCH:     return "fr";
        case LANG_GERMAN:     return "de";
        case LANG_PORTUGUESE: return "pt";
        case LANG_ITALIAN:    return "it";
        case LANG_POLISH:     return "pl";
        case LANG_RUSSIAN:    return "ru";
        default:              return "en";
    }
#else
    const char* env = std::getenv("LC_ALL");
    if (!env || !*env) env = std::getenv("LC_MESSAGES");
    if (!env || !*env) env = std::getenv("LANG");
    if (env && *env) {
        std::string code = normalizeLocaleCode(env);
        if (code != "auto") return code;
    }
    return "en";
#endif
}

void I18n::initialize(const std::string& localeCode, const std::string& localesDir) {
    if (!localesDir.empty()) {
        localesDir_ = localesDir;
    }
    setLocale(localeCode.empty() ? "auto" : localeCode);
}

bool I18n::setLocale(const std::string& localeCode) {
    const std::string norm = localeCode.empty() ? "auto" : normalizeLocaleCode(localeCode);
    configuredLocale_ = norm;
    ++localeGeneration_;
    strings_.clear();
    gameOverlays_.clear();
    pseudoCache_.clear();

    if (norm == "pseudo") {
        activeLocale_ = "pseudo";
        return true;
    }

    const std::string resolved = (norm == "auto") ? detectSystemLocale() : norm;
    activeLocale_ = resolved;

    if (resolved == "en") {
        // Optional en.json override, but English fallbacks work with zero disk I/O.
        const std::string enPath = resolveLocaleFile(localesDir_, "en.json");
        if (!enPath.empty()) {
            loadCatalogFile(enPath);
        }
        return true;
    }

    const std::string uiPath = resolveLocaleFile(localesDir_, resolved + ".json");
    bool ok = false;
    if (!uiPath.empty()) {
        ok = loadCatalogFile(uiPath);
    }
    const std::string gamesPath = resolveLocaleFile(localesDir_, "games." + resolved + ".json");
    if (!gamesPath.empty()) {
        loadGameOverlayFile(gamesPath);
    } else {
        fetchGameOverlayAsync(resolved, localeGeneration_);
    }
    return ok;
}

bool I18n::loadCatalogFile(const std::string& path) {
    std::string content;
    if (!readFileText(path, content)) return false;
    json::Value root = json::parse(content);
    if (!root.isObject()) return false;

    for (const auto& [k, v] : root.asObject()) {
        if (v.isString()) {
            strings_[k] = v.asString();
        }
    }
    return true;
}

bool I18n::loadGameOverlayFile(const std::string& path) {
    std::string content;
    if (!readFileText(path, content)) return false;
    return loadGameOverlayFromJson(content);
}

bool I18n::loadGameOverlayFromJson(std::string_view content) {
    if (content.empty()) return false;
    json::Value root = json::parse(std::string(content));
    if (!root.isObject()) return false;

    for (const auto& [gameId, val] : root.asObject()) {
        if (!val.isObject()) continue;
        GameLocaleOverlay ov;
        if (val["name"].isString()) ov.name = val["name"].asString();
        if (val["description"].isString()) ov.description = val["description"].asString();
        if (!ov.name.empty() || !ov.description.empty()) {
            gameOverlays_[gameId] = std::move(ov);
        }
    }
    return true;
}

void I18n::fetchGameOverlayAsync(const std::string& resolvedLocale, uint32_t generation) {
#if defined(__EMSCRIPTEN__)
    struct FetchCtx {
        I18n* self;
        uint32_t gen;
    };
    auto* ctx = new FetchCtx{this, generation};
    const std::string url = localesDir_ + "/games." + resolvedLocale + ".json";
    emscripten_async_wget_data(
        url.c_str(),
        ctx,
        [](void* arg, void* data, int size) {
            auto* c = static_cast<FetchCtx*>(arg);
            if (c && c->self && c->gen == c->self->localeGeneration_ && data && size > 0) {
                c->self->loadGameOverlayFromJson(
                    std::string_view(static_cast<const char*>(data), static_cast<size_t>(size)));
            }
            delete c;
        },
        [](void* arg) {
            delete static_cast<FetchCtx*>(arg);
        }
    );
#else
    (void)resolvedLocale;
    (void)generation;
#endif
}

std::string I18n::makePseudo(std::string_view text) const {
    std::string out;
    out.reserve(text.size() * 2 + 8);
    out.push_back('[');
    bool inPlaceholder = false;
    for (size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (c == '{') { inPlaceholder = true; out.push_back(c); continue; }
        if (c == '}') { inPlaceholder = false; out.push_back(c); continue; }
        if (inPlaceholder) { out.push_back(c); continue; }
        switch (c) {
            case 'a': out.append("á"); break;
            case 'e': out.append("ê"); break;
            case 'i': out.append("ï"); break;
            case 'o': out.append("ö"); break;
            case 'u': out.append("ü"); break;
            case 'A': out.append("Á"); break;
            case 'E': out.append("Ê"); break;
            case 'O': out.append("Ö"); break;
            case 'n': out.append("ñ"); break;
            case 'c': out.append("ç"); break;
            default:  out.push_back(c); break;
        }
    }
    // ~30% expansion to catch clipped buttons & labels
    const size_t pad = std::max<size_t>(1, text.size() / 4);
    out.push_back(' ');
    for (size_t p = 0; p < pad && p < 6; ++p) out.push_back('~');
    out.push_back(']');
    return out;
}

std::string_view I18n::tr(std::string_view key, std::string_view fallback) const {
    if (activeLocale_ == "pseudo") {
        std::string cacheKey(fallback);
        auto it = pseudoCache_.find(cacheKey);
        if (it == pseudoCache_.end()) {
            it = pseudoCache_.emplace(std::move(cacheKey), makePseudo(fallback)).first;
        }
        return it->second;
    }
    if (!strings_.empty()) {
        auto it = strings_.find(std::string(key));
        if (it != strings_.end() && !it->second.empty()) {
            return it->second;
        }
    }
    return fallback;
}

std::string I18n::trf(std::string_view key,
                      std::string_view fallback,
                      std::initializer_list<std::string_view> args) const {
    const std::string_view tmpl = tr(key, fallback);
    std::string out;
    out.reserve(tmpl.size() + 32);

    const std::vector<std::string_view> argVec(args);
    for (size_t i = 0; i < tmpl.size(); ++i) {
        if (tmpl[i] == '{' && i + 2 < tmpl.size() &&
            tmpl[i + 1] >= '0' && tmpl[i + 1] <= '9' && tmpl[i + 2] == '}') {
            const size_t idx = static_cast<size_t>(tmpl[i + 1] - '0');
            if (idx < argVec.size()) {
                out.append(argVec[idx]);
                i += 2;
                continue;
            }
        }
        out.push_back(tmpl[i]);
    }
    return out;
}

std::string_view I18n::trGameName(const std::string& gameId, std::string_view fallback) const {
    if (activeLocale_ == "pseudo") {
        return tr("", fallback);
    }
    auto it = gameOverlays_.find(gameId);
    if (it != gameOverlays_.end() && !it->second.name.empty()) {
        return it->second.name;
    }
    return fallback;
}

std::string_view I18n::trGameDesc(const std::string& gameId, std::string_view fallback) const {
    if (activeLocale_ == "pseudo") {
        return tr("", fallback);
    }
    auto it = gameOverlays_.find(gameId);
    if (it != gameOverlays_.end() && !it->second.description.empty()) {
        return it->second.description;
    }
    return fallback;
}

} // namespace solengine
