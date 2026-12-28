#include "solengine/gist_loader.hpp"
#include "solengine/json_parser.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <iostream>

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#elif defined(_WIN32)
#include <windows.h>
#include <winhttp.h>
#endif

namespace solengine {

namespace {

std::string trimWhitespace(const std::string& s) {
    size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) {
        ++start;
    }
    size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) {
        --end;
    }
    return s.substr(start, end - start);
}

std::string toLowerAscii(std::string s) {
    for (char& c : s) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

bool isHexString(const std::string& s) {
    if (s.empty()) return false;
    for (char c : s) {
        if (!std::isxdigit(static_cast<unsigned char>(c))) return false;
    }
    return true;
}

bool endsWithIgnoreCase(const std::string& s, const std::string& suffix) {
    if (s.size() < suffix.size()) return false;
    const size_t off = s.size() - suffix.size();
    for (size_t i = 0; i < suffix.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(s[off + i])) !=
            std::tolower(static_cast<unsigned char>(suffix[i]))) {
            return false;
        }
    }
    return true;
}

std::string extractFilenameFromUrl(const std::string& url) {
    std::string clean = url;
    if (size_t q = clean.find_first_of("?#"); q != std::string::npos) {
        clean.resize(q);
    }
    while (!clean.empty() && clean.back() == '/') {
        clean.pop_back();
    }
    size_t slash = clean.find_last_of('/');
    std::string base = (slash != std::string::npos) ? clean.substr(slash + 1) : clean;
    if (base.empty()) return "remote.eats";
    if (!endsWithIgnoreCase(base, ".eats")) {
        base += ".eats";
    }
    return base;
}

#if defined(_WIN32) && !defined(__EMSCRIPTEN__)

std::wstring utf8ToWide(const std::string& str) {
    if (str.empty()) return {};
    int needed = MultiByteToWideChar(CP_UTF8, 0, str.data(), static_cast<int>(str.size()), nullptr, 0);
    if (needed <= 0) return {};
    std::wstring out(static_cast<size_t>(needed), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, str.data(), static_cast<int>(str.size()), out.data(), needed);
    return out;
}

struct HttpResponse {
    bool ok{false};
    int statusCode{0};
    std::string body;
    std::string error;
};

HttpResponse winHttpGet(const std::string& url, bool githubApiHeaders) {
    HttpResponse res;
    const std::wstring wUrl = utf8ToWide(url);
    if (wUrl.empty()) {
        res.error = "Invalid URL";
        return res;
    }

    URL_COMPONENTS uc{};
    uc.dwStructSize = sizeof(uc);
    wchar_t hostBuf[512]{};
    wchar_t pathBuf[2048]{};
    uc.lpszHostName = hostBuf;
    uc.dwHostNameLength = static_cast<DWORD>(sizeof(hostBuf) / sizeof(hostBuf[0]));
    uc.lpszUrlPath = pathBuf;
    uc.dwUrlPathLength = static_cast<DWORD>(sizeof(pathBuf) / sizeof(pathBuf[0]));

    if (!WinHttpCrackUrl(wUrl.c_str(), static_cast<DWORD>(wUrl.size()), 0, &uc)) {
        res.error = "Malformed URL";
        return res;
    }

    const bool isHttps = (uc.nScheme == INTERNET_SCHEME_HTTPS);
    if (!isHttps && uc.nScheme != INTERNET_SCHEME_HTTP) {
        res.error = "Only http:// and https:// URLs are supported";
        return res;
    }

    HINTERNET hSession = WinHttpOpen(
        L"SolEngine/1.0 (GistLoader)",
        WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
        WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS,
        0
    );
    if (!hSession) {
        hSession = WinHttpOpen(
            L"SolEngine/1.0 (GistLoader)",
            WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
            WINHTTP_NO_PROXY_NAME,
            WINHTTP_NO_PROXY_BYPASS,
            0
        );
    }
    if (!hSession) {
        res.error = "Failed to initialize WinHTTP session";
        return res;
    }

    WinHttpSetTimeouts(hSession, 10000, 10000, 15000, 20000);

    HINTERNET hConnect = WinHttpConnect(hSession, hostBuf, uc.nPort, 0);
    if (!hConnect) {
        WinHttpCloseHandle(hSession);
        res.error = "Failed to connect to host";
        return res;
    }

    const DWORD flags = isHttps ? WINHTTP_FLAG_SECURE : 0;
    HINTERNET hRequest = WinHttpOpenRequest(
        hConnect,
        L"GET",
        pathBuf[0] ? pathBuf : L"/",
        nullptr,
        WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES,
        flags
    );
    if (!hRequest) {
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        res.error = "Failed to create HTTP request";
        return res;
    }

    DWORD redirectPolicy = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
    WinHttpSetOption(hRequest, WINHTTP_OPTION_REDIRECT_POLICY, &redirectPolicy, sizeof(redirectPolicy));

    const wchar_t* headers = githubApiHeaders
        ? L"Accept: application/vnd.github+json\r\nX-GitHub-Api-Version: 2022-11-28\r\n"
        : L"Accept: */*\r\n";

    BOOL sent = WinHttpSendRequest(
        hRequest,
        headers,
        static_cast<DWORD>(-1L),
        WINHTTP_NO_REQUEST_DATA,
        0,
        0,
        0
    );

    if (!sent || !WinHttpReceiveResponse(hRequest, nullptr)) {
        DWORD err = GetLastError();
        WinHttpCloseHandle(hRequest);
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        res.error = "Network request failed (WinHTTP error " + std::to_string(err) + ")";
        return res;
    }

    DWORD statusCode = 0;
    DWORD statusSize = sizeof(statusCode);
    WinHttpQueryHeaders(
        hRequest,
        WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
        WINHTTP_HEADER_NAME_BY_INDEX,
        &statusCode,
        &statusSize,
        WINHTTP_NO_HEADER_INDEX
    );
    res.statusCode = static_cast<int>(statusCode);

    constexpr size_t kMaxResponseBytes = 16 * 1024 * 1024; // 16 MiB safety cap
    std::string body;
    DWORD avail = 0;
    while (WinHttpQueryDataAvailable(hRequest, &avail) && avail > 0) {
        if (body.size() + avail > kMaxResponseBytes) {
            res.error = "Remote file exceeds 16 MiB limit";
            WinHttpCloseHandle(hRequest);
            WinHttpCloseHandle(hConnect);
            WinHttpCloseHandle(hSession);
            return res;
        }
        const size_t prev = body.size();
        body.resize(prev + avail);
        DWORD readBytes = 0;
        if (!WinHttpReadData(hRequest, body.data() + prev, avail, &readBytes)) {
            res.error = "Error reading HTTP response body";
            WinHttpCloseHandle(hRequest);
            WinHttpCloseHandle(hConnect);
            WinHttpCloseHandle(hSession);
            return res;
        }
        body.resize(prev + readBytes);
    }

    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);

    if (res.statusCode < 200 || res.statusCode >= 300) {
        res.error = "HTTP " + std::to_string(res.statusCode);
        return res;
    }

    res.ok = true;
    res.body = std::move(body);
    return res;
}

#endif

} // namespace

bool GistLoader::classifyInput(const std::string& rawInput,
                               std::string& outGistId,
                               std::string& outDirectUrl) {
    outGistId.clear();
    outDirectUrl.clear();

    std::string input = trimWhitespace(rawInput);
    if (input.empty()) return false;

    const std::string lower = toLowerAscii(input);

    // Direct raw gist URL -> treat as direct URL
    if (lower.find("gist.githubusercontent.com") != std::string::npos) {
        outDirectUrl = input;
        return false;
    }

    // Standard GitHub blob URL -> convert to raw.githubusercontent.com
    if (lower.find("github.com/") != std::string::npos &&
        lower.find("gist.github.com") == std::string::npos &&
        lower.find("/blob/") != std::string::npos) {
        std::string converted = input;
        if (size_t pos = toLowerAscii(converted).find("github.com/"); pos != std::string::npos) {
            converted.replace(pos, 11, "raw.githubusercontent.com/");
        }
        if (size_t pos = toLowerAscii(converted).find("/blob/"); pos != std::string::npos) {
            converted.replace(pos, 6, "/");
        }
        outDirectUrl = converted;
        return false;
    }

    // gist.github.com/<user>/<id> or gist.github.com/<id>
    if (lower.find("gist.github.com/") != std::string::npos) {
        std::string clean = input;
        if (size_t q = clean.find_first_of("?#"); q != std::string::npos) {
            clean.resize(q);
        }
        while (!clean.empty() && clean.back() == '/') {
            clean.pop_back();
        }
        size_t slash = clean.find_last_of('/');
        std::string tail = (slash != std::string::npos) ? clean.substr(slash + 1) : clean;
        if (tail.size() >= 16 && isHexString(tail)) {
            outGistId = tail;
            return true;
        }
    }

    // Bare hex Gist ID (typically 20 or 32 hex chars)
    if (input.find("://") == std::string::npos &&
        input.find('/') == std::string::npos &&
        input.size() >= 16 && input.size() <= 40 &&
        isHexString(input)) {
        outGistId = input;
        return true;
    }

    // Any other http(s) URL -> direct fetch
    if (lower.rfind("https://", 0) == 0 || lower.rfind("http://", 0) == 0) {
        outDirectUrl = input;
        return false;
    }

    // Prepend https:// if it looks like a domain/path
    if (input.find('.') != std::string::npos && input.find('/') != std::string::npos) {
        outDirectUrl = "https://" + input;
        return false;
    }

    // Fallback: treat as Gist ID
    outGistId = input;
    return true;
}

GistFetchResult GistLoader::fetchSync(const std::string& rawInput) {
    GistFetchResult result;
    std::string gistId;
    std::string directUrl;
    const bool isGist = classifyInput(rawInput, gistId, directUrl);

    if (!isGist && directUrl.empty()) {
        result.error = "Please enter a GitHub Gist ID or URL.";
        return result;
    }

#if defined(_WIN32) && !defined(__EMSCRIPTEN__)
    if (!isGist) {
        HttpResponse resp = winHttpGet(directUrl, false);
        if (!resp.ok) {
            result.error = "Download failed: " + resp.error;
            return result;
        }
        GistFetchedFile file;
        file.filename = extractFilenameFromUrl(directUrl);
        file.content = std::move(resp.body);
        result.sourceLabel = file.filename;
        result.files.push_back(std::move(file));
        result.ok = true;
        return result;
    }

    const std::string apiUrl = "https://api.github.com/gists/" + gistId;
    HttpResponse apiResp = winHttpGet(apiUrl, true);
    if (!apiResp.ok) {
        result.error = "GitHub Gist API error (" + apiResp.error + ")";
        return result;
    }

    json::Value root = json::parse(apiResp.body);
    if (!root.isObject() || !root.contains("files") || !root["files"].isObject()) {
        result.error = "Invalid Gist response (no files found).";
        return result;
    }

    const auto& filesObj = root["files"].asObject();
    struct Candidate {
        std::string filename;
        std::string content;
        std::string rawUrl;
        bool truncated{false};
    };
    std::vector<Candidate> eatsFiles;
    std::vector<Candidate> allFiles;

    std::cout << "[SolEngine Gist] API fetched " << apiResp.body.size() << " bytes; filesObj count=" << filesObj.size() << "\n";
    for (const auto& [key, val] : filesObj) {
        if (!val.isObject()) continue;
        Candidate c;
        c.filename = val["filename"].isString() ? val["filename"].asString() : key;
        c.content = val["content"].isString() ? val["content"].asString() : "";
        c.rawUrl = val["raw_url"].isString() ? val["raw_url"].asString() : "";
        c.truncated = val["truncated"].asBool(false);
        std::cout << "[SolEngine Gist]   file=" << c.filename
                  << " truncated=" << (c.truncated ? "true" : "false")
                  << " inlineBytes=" << c.content.size()
                  << " rawUrlLen=" << c.rawUrl.size() << "\n";
        if (endsWithIgnoreCase(c.filename, ".eats")) {
            eatsFiles.push_back(c);
        }
        allFiles.push_back(std::move(c));
    }

    const bool hadExplicitEats = !eatsFiles.empty();
    std::vector<Candidate> targets = hadExplicitEats ? std::move(eatsFiles) : std::move(allFiles);
    if (targets.empty()) {
        result.error = "Gist contains no files.";
        return result;
    }

    // If no .eats files were explicitly named, only take the first file to avoid parsing READMEs.
    if (!hadExplicitEats && targets.size() > 1) {
        targets.resize(1);
    }

    std::string partialErr;
    for (auto& t : targets) {
        if (!t.truncated && !t.content.empty()) {
            result.files.push_back(GistFetchedFile{t.filename, std::move(t.content)});
        } else if (!t.rawUrl.empty()) {
            HttpResponse rawResp = winHttpGet(t.rawUrl, false);
            if (rawResp.ok && !rawResp.body.empty()) {
                std::cout << "[SolEngine Gist]   downloaded raw " << t.filename << " (" << rawResp.body.size() << " bytes)\n";
                result.files.push_back(GistFetchedFile{t.filename, std::move(rawResp.body)});
            } else {
                std::cerr << "[SolEngine Gist]   raw download failed for " << t.filename << ": " << rawResp.error << "\n";
                if (partialErr.empty()) {
                    partialErr = t.filename + ": " + (rawResp.error.empty() ? "empty response" : rawResp.error);
                }
            }
        } else {
            std::cerr << "[SolEngine Gist]   skipped " << t.filename << " (truncated=" << t.truncated << ", empty raw_url)\n";
            if (partialErr.empty()) {
                partialErr = t.filename + ": truncated with empty raw_url";
            }
        }
    }

    if (result.files.empty()) {
        result.error = partialErr.empty()
            ? "Failed to download file contents from Gist."
            : ("Failed to download Gist files (" + partialErr + ")");
        return result;
    }

    result.sourceLabel = "Gist " + (gistId.size() > 8 ? gistId.substr(0, 8) : gistId);
    if (!partialErr.empty()) {
        result.error = partialErr; // Non-fatal warning for partial failure
    } else if (filesObj.size() != result.files.size()) {
        result.error = "api files=" + std::to_string(filesObj.size()) + " fetched=" + std::to_string(result.files.size());
    }
    result.ok = true;
    return result;
#else
    (void)gistId;
    (void)directUrl;
    result.error = "Direct Gist fetching is supported on Web and Windows; drag-and-drop a local .eats file instead.";
    return result;
#endif
}

bool GistLoader::dispatchWebFetch(const std::string& rawInput) {
#if defined(__EMSCRIPTEN__)
    const std::string trimmed = trimWhitespace(rawInput);
    if (trimmed.empty()) return false;
    EM_ASM({
        const input = UTF8ToString($0);
        if (typeof window.solengineFetchGist === 'function') {
            window.solengineFetchGist(input);
        }
    }, trimmed.c_str());
    return true;
#else
    (void)rawInput;
    return false;
#endif
}

} // namespace solengine
