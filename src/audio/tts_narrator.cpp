#include "solengine/tts_narrator.hpp"
#include "solengine/audio_foley.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <vector>

#ifdef SOLENGINE_ENABLE_TTS
extern "C" {
#include "kt.h"
}
#endif

namespace solengine {

namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 6.28318530717958647692f;
constexpr uint32_t kKantiSampleRate = 24000u;
constexpr uint32_t kKantiSeed = 0x501E461Eu;

struct SimpleBiquad {
    float b0{1.0f}, b1{0.0f}, b2{0.0f};
    float a1{0.0f}, a2{0.0f};
    float z1{0.0f}, z2{0.0f};

    float process(float x) noexcept {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }

    static SimpleBiquad highpass(float f0, float q, float sr) noexcept {
        const float w0 = kTwoPi * std::clamp(f0, 20.0f, sr * 0.45f) / sr;
        const float cosw = std::cos(w0);
        const float alpha = std::sin(w0) / (2.0f * std::max(0.1f, q));
        const float a0 = 1.0f + alpha;
        const float b0 = (1.0f + cosw) * 0.5f;
        return {b0 / a0, -(1.0f + cosw) / a0, b0 / a0, (-2.0f * cosw) / a0, (1.0f - alpha) / a0, 0.0f, 0.0f};
    }

    static SimpleBiquad lowpass(float f0, float q, float sr) noexcept {
        const float w0 = kTwoPi * std::clamp(f0, 20.0f, sr * 0.45f) / sr;
        const float cosw = std::cos(w0);
        const float alpha = std::sin(w0) / (2.0f * std::max(0.1f, q));
        const float a0 = 1.0f + alpha;
        const float b1 = 1.0f - cosw;
        const float b0 = b1 * 0.5f;
        return {b0 / a0, b1 / a0, b0 / a0, (-2.0f * cosw) / a0, (1.0f - alpha) / a0, 0.0f, 0.0f};
    }

    static SimpleBiquad lowshelf(float f0, float gainDb, float sr) noexcept {
        const float A = std::pow(10.0f, gainDb / 40.0f);
        const float w0 = kTwoPi * std::clamp(f0, 20.0f, sr * 0.45f) / sr;
        const float cosw = std::cos(w0);
        const float alpha = std::sin(w0) * 0.70710678f;
        const float sqrtA2Alpha = 2.0f * std::sqrt(A) * alpha;
        const float a0 = (A + 1.0f) + (A - 1.0f) * cosw + sqrtA2Alpha;
        const float b0 = A * ((A + 1.0f) - (A - 1.0f) * cosw + sqrtA2Alpha);
        const float b1 = 2.0f * A * ((A - 1.0f) - (A + 1.0f) * cosw);
        const float b2 = A * ((A + 1.0f) - (A - 1.0f) * cosw - sqrtA2Alpha);
        const float a1 = -2.0f * ((A - 1.0f) + (A + 1.0f) * cosw);
        const float a2 = (A + 1.0f) + (A - 1.0f) * cosw - sqrtA2Alpha;
        return {b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0, 0.0f, 0.0f};
    }
};

// Match UTF-8 playing card suit glyphs (both solid and hollow)
bool matchSuitUtf8(std::string_view s, size_t pos, const char*& suitWord, size_t& byteLen) noexcept {
    if (pos + 2 >= s.size()) return false;
    const unsigned char b0 = static_cast<unsigned char>(s[pos]);
    const unsigned char b1 = static_cast<unsigned char>(s[pos + 1]);
    const unsigned char b2 = static_cast<unsigned char>(s[pos + 2]);
    if (b0 != 0xE2 || b1 != 0x99) return false;
    // ♠ U+2660 (A0), ♤ U+2664 (A4)
    if (b2 == 0xA0 || b2 == 0xA4) { suitWord = "spades";   byteLen = 3; return true; }
    // ♡ U+2661 (A1), ♥ U+2665 (A5)
    if (b2 == 0xA1 || b2 == 0xA5) { suitWord = "hearts";   byteLen = 3; return true; }
    // ♢ U+2662 (A2), ♦ U+2666 (A6)
    if (b2 == 0xA2 || b2 == 0xA6) { suitWord = "diamonds"; byteLen = 3; return true; }
    // ♣ U+2663 (A3), ♧ U+2667 (A7)
    if (b2 == 0xA3 || b2 == 0xA7) { suitWord = "clubs";    byteLen = 3; return true; }
    return false;
}

bool matchRankToken(std::string_view s, size_t pos, const char*& rankWord, size_t& byteLen) noexcept {
    if (pos >= s.size()) return false;
    if (pos + 1 < s.size() && s[pos] == '1' && s[pos + 1] == '0') {
        if (pos + 2 < s.size() && std::isdigit(static_cast<unsigned char>(s[pos + 2]))) return false;
        rankWord = "ten";
        byteLen = 2;
        return true;
    }
    const char c = s[pos];
    // Require non-alphanumeric immediately after single-char rank so we don't eat normal words
    if (pos + 1 < s.size() && std::isalnum(static_cast<unsigned char>(s[pos + 1]))) return false;
    switch (c) {
        case 'A': case 'a': rankWord = "ace";   byteLen = 1; return true;
        case 'K': case 'k': rankWord = "king";  byteLen = 1; return true;
        case 'Q': case 'q': rankWord = "queen"; byteLen = 1; return true;
        case 'J': case 'j': rankWord = "jack";  byteLen = 1; return true;
        case '2': rankWord = "two";   byteLen = 1; return true;
        case '3': rankWord = "three"; byteLen = 1; return true;
        case '4': rankWord = "four";  byteLen = 1; return true;
        case '5': rankWord = "five";  byteLen = 1; return true;
        case '6': rankWord = "six";   byteLen = 1; return true;
        case '7': rankWord = "seven"; byteLen = 1; return true;
        case '8': rankWord = "eight"; byteLen = 1; return true;
        case '9': rankWord = "nine";  byteLen = 1; return true;
        default: return false;
    }
}

bool matchAsciiCardCode(std::string_view s, size_t pos, const char*& rankWord, const char*& suitWord, size_t& byteLen) noexcept {
    if (pos + 1 >= s.size()) return false;
    // Must start at a word boundary
    if (pos > 0 && std::isalnum(static_cast<unsigned char>(s[pos - 1]))) return false;

    size_t rLen = 0;
    const char* rWord = nullptr;
    if (pos + 2 < s.size() && s[pos] == '1' && s[pos + 1] == '0') {
        rWord = "ten";
        rLen = 2;
    } else {
        // Require uppercase A/K/Q/J so lowercase English words like "as" are never expanded
        switch (s[pos]) {
            case 'A': rWord = "ace";   rLen = 1; break;
            case 'K': rWord = "king";  rLen = 1; break;
            case 'Q': rWord = "queen"; rLen = 1; break;
            case 'J': rWord = "jack";  rLen = 1; break;
            case '2': rWord = "two";   rLen = 1; break;
            case '3': rWord = "three"; rLen = 1; break;
            case '4': rWord = "four";  rLen = 1; break;
            case '5': rWord = "five";  rLen = 1; break;
            case '6': rWord = "six";   rLen = 1; break;
            case '7': rWord = "seven"; rLen = 1; break;
            case '8': rWord = "eight"; rLen = 1; break;
            case '9': rWord = "nine";  rLen = 1; break;
            default: return false;
        }
    }
    if (pos + rLen >= s.size()) return false;
    // Require uppercase suit letter (S/H/D/C) followed by non-alnum
    if (pos + rLen + 1 < s.size() && std::isalnum(static_cast<unsigned char>(s[pos + rLen + 1]))) return false;
    switch (s[pos + rLen]) {
        case 'S': suitWord = "spades";   break;
        case 'H': suitWord = "hearts";   break;
        case 'D': suitWord = "diamonds"; break;
        case 'C': suitWord = "clubs";    break;
        default: return false;
    }
    rankWord = rWord;
    byteLen = rLen + 1;
    return true;
}

void appendSpaceIfNeeded(std::string& out) {
    if (!out.empty() && out.back() != ' ') out.push_back(' ');
}

std::string applyPhoneticOverrides(const std::string& input) {
    struct Override {
        const char* from;
        const char* to;
    };
    static constexpr std::array<Override, 26> kOverrides = {{
        {"tableau",      "tab low"},
        {"tableaus",     "tab lows"},
        {"tableaux",     "tab lows"},
        {"solengine",    "soul engine"},
        {"solitaire",    "solly tair"},
        {"baize",        "baze"},
        {"freecell",     "free cell"},
        {"freecells",    "free cells"},
        {"tripeaks",     "try peaks"},
        {"canfield",     "can field"},
        {"klondike",     "klon dike"},
        {"yukon",        "you kon"},
        {"mahjong",      "mah jong"},
        {"beleaguered",  "be leagered"},
        {"osmosis",      "oz moh sis"},
        {"cribbage",     "crib idge"},
        {"seahaven",     "sea haven"},
        {"trefoil",      "tree foil"},
        {"substack",     "sub stack"},
        {"substacks",    "sub stacks"},
        {"redeal",       "re deal"},
        {"redeals",      "re deals"},
        {"faceup",       "face up"},
        {"facedown",     "face down"},
        {"autoplay",     "auto play"},
        {"wildcard",     "wild card"},
    }};

    std::string out;
    out.reserve(input.size() + 16);
    size_t i = 0;
    while (i < input.size()) {
        if (std::isalpha(static_cast<unsigned char>(input[i]))) {
            size_t start = i;
            while (i < input.size() && std::isalpha(static_cast<unsigned char>(input[i]))) ++i;
            std::string word = input.substr(start, i - start);
            std::string lower = word;
            for (char& ch : lower) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
            const char* replacement = nullptr;
            for (const auto& ov : kOverrides) {
                if (lower == ov.from) {
                    replacement = ov.to;
                    break;
                }
            }
            if (replacement) {
                out.append(replacement);
            } else {
                out.append(word);
            }
        } else {
            out.push_back(input[i]);
            ++i;
        }
    }
    return out;
}

#ifdef SOLENGINE_ENABLE_TTS
struct PcmCollector {
    std::vector<int16_t> samples;
};

void kantiSinkCallback(const int16_t* pcm, int n, void* user) {
    if (!pcm || n <= 0 || !user) return;
    auto* col = static_cast<PcmCollector*>(user);
    col->samples.insert(col->samples.end(), pcm, pcm + n);
}

// Tier-1 warm tabletop shaping + 24 kHz mono -> 48 kHz stereo cubic upsample.
std::vector<float> shapeAndUpsampleTo48kStereo(const std::vector<int16_t>& mono24k) {
    if (mono24k.empty()) return {};

    // 1. Trim long leading/trailing silence (>25 ms) so narration starts briskly
    constexpr int16_t kSilenceThresh = 48;
    size_t firstNonSilent = 0;
    while (firstNonSilent < mono24k.size() && std::abs(static_cast<int>(mono24k[firstNonSilent])) <= kSilenceThresh) {
        ++firstNonSilent;
    }
    size_t lastNonSilent = mono24k.size();
    while (lastNonSilent > firstNonSilent && std::abs(static_cast<int>(mono24k[lastNonSilent - 1])) <= kSilenceThresh) {
        --lastNonSilent;
    }
    if (firstNonSilent >= lastNonSilent) return {};

    const size_t padSamples = 240; // 10 ms at 24 kHz
    const size_t beginIdx = (firstNonSilent > padSamples) ? (firstNonSilent - padSamples) : 0;
    const size_t endIdx = std::min(mono24k.size(), lastNonSilent + padSamples * 2);
    const size_t n24 = endIdx - beginIdx;
    if (n24 < 64) return {};

    // 2. Warm tabletop EQ at 24 kHz (HPF 85 Hz + Low-shelf +2.2 dB @ 220 Hz + LPF 5.8 kHz)
    SimpleBiquad hpf = SimpleBiquad::highpass(85.0f, 0.707f, static_cast<float>(kKantiSampleRate));
    SimpleBiquad warmShelf = SimpleBiquad::lowshelf(220.0f, 2.2f, static_cast<float>(kKantiSampleRate));
    SimpleBiquad smoothLpf = SimpleBiquad::lowpass(5800.0f, 0.707f, static_cast<float>(kKantiSampleRate));

    std::vector<float> shaped(n24);
    float peak = 0.0001f;
    for (size_t i = 0; i < n24; ++i) {
        float s = static_cast<float>(mono24k[beginIdx + i]) * (1.0f / 32768.0f);
        s = smoothLpf.process(warmShelf.process(hpf.process(s)));
        shaped[i] = s;
        peak = std::max(peak, std::fabs(s));
    }

    // 3. Soft normalization to -1.5 dBFS + click-free cosine fades
    const float normGain = std::min(2.2f, 0.84f / peak);
    const size_t fadeInLen = std::min<size_t>(240, n24 / 4);
    const size_t fadeOutLen = std::min<size_t>(360, n24 / 4);
    for (size_t i = 0; i < n24; ++i) {
        float env = 1.0f;
        if (i < fadeInLen) {
            env *= 0.5f * (1.0f - std::cos(kPi * static_cast<float>(i) / static_cast<float>(fadeInLen)));
        }
        if (i + fadeOutLen > n24) {
            const size_t rem = n24 - i;
            env *= 0.5f * (1.0f - std::cos(kPi * static_cast<float>(rem) / static_cast<float>(fadeOutLen)));
        }
        shaped[i] = std::clamp(shaped[i] * normGain * env, -0.95f, 0.95f);
    }

    // 4. Exact 2:1 Catmull-Rom cubic upsample (24 kHz mono -> 48 kHz interleaved stereo)
    auto sampleAt = [&](int idx) noexcept -> float {
        if (idx < 0) return shaped[0];
        if (static_cast<size_t>(idx) >= n24) return shaped[n24 - 1];
        return shaped[static_cast<size_t>(idx)];
    };

    std::vector<float> stereo48k(n24 * 4);
    for (size_t i = 0; i < n24; ++i) {
        const float y0 = sampleAt(static_cast<int>(i) - 1);
        const float y1 = sampleAt(static_cast<int>(i));
        const float y2 = sampleAt(static_cast<int>(i) + 1);
        const float y3 = sampleAt(static_cast<int>(i) + 2);
        // Midpoint (t = 0.5) Catmull-Rom interpolation: (-y0 + 9*y1 + 9*y2 - y3) / 16
        const float mid = std::clamp((-y0 + 9.0f * y1 + 9.0f * y2 - y3) * 0.0625f, -0.95f, 0.95f);
        const size_t outBase = i * 4;
        stereo48k[outBase + 0] = y1;
        stereo48k[outBase + 1] = y1;
        stereo48k[outBase + 2] = mid;
        stereo48k[outBase + 3] = mid;
    }
    return stereo48k;
}

std::vector<float> synthesizeUtterance48k(const std::string& spokenText, float speed) {
    static std::once_flag initOnce;
    std::call_once(initOnce, []() { kt_init(); });

    kt_speed(std::clamp(speed, 0.6f, 1.5f));
    PcmCollector col;
    col.samples.reserve(kKantiSampleRate * 4);
    const int written = kt_say(spokenText.c_str(), kKantiSeed, kantiSinkCallback, &col);
    if (written <= 0 || col.samples.empty()) return {};
    return shapeAndUpsampleTo48kStereo(col.samples);
}
#endif // SOLENGINE_ENABLE_TTS

} // namespace

TtsNarrator::~TtsNarrator() {
    shutdown();
}

bool TtsNarrator::isAvailable() noexcept {
#ifdef SOLENGINE_ENABLE_TTS
    return true;
#else
    return false;
#endif
}

std::string TtsNarrator::normalizeForSpeech(std::string_view text) {
    std::string out;
    out.reserve(text.size() + 32);

    size_t i = 0;
    while (i < text.size()) {
        // Strip [[doc link]] double brackets
        if (i + 1 < text.size() && ((text[i] == '[' && text[i + 1] == '[') || (text[i] == ']' && text[i + 1] == ']'))) {
            i += 2;
            continue;
        }
        // Replace UTF-8 right arrow "→" (E2 86 92) with " to "
        if (i + 2 < text.size() &&
            static_cast<unsigned char>(text[i]) == 0xE2 &&
            static_cast<unsigned char>(text[i + 1]) == 0x86 &&
            static_cast<unsigned char>(text[i + 2]) == 0x92) {
            appendSpaceIfNeeded(out);
            out.append("to ");
            i += 3;
            continue;
        }
        // Replace ASCII arrow "->" with " to "
        if (i + 1 < text.size() && text[i] == '-' && text[i + 1] == '>') {
            appendSpaceIfNeeded(out);
            out.append("to ");
            i += 2;
            continue;
        }
        // Replace em-dash "—" (E2 80 94) / en-dash "–" (E2 80 93) with a short spoken pause
        if (i + 2 < text.size() &&
            static_cast<unsigned char>(text[i]) == 0xE2 &&
            static_cast<unsigned char>(text[i + 1]) == 0x80 &&
            (static_cast<unsigned char>(text[i + 2]) == 0x93 || static_cast<unsigned char>(text[i + 2]) == 0x94)) {
            if (!out.empty() && out.back() != ',' && out.back() != '.') out.push_back(',');
            out.push_back(' ');
            i += 3;
            continue;
        }
        // Match suit-first card token: "♠7" -> "seven of spades"
        const char* suitWord = nullptr;
        size_t suitBytes = 0;
        if (matchSuitUtf8(text, i, suitWord, suitBytes)) {
            const char* rankWord = nullptr;
            size_t rankBytes = 0;
            if (matchRankToken(text, i + suitBytes, rankWord, rankBytes)) {
                appendSpaceIfNeeded(out);
                out.append(rankWord);
                out.append(" of ");
                out.append(suitWord);
                out.push_back(' ');
                i += suitBytes + rankBytes;
                continue;
            }
            appendSpaceIfNeeded(out);
            out.append(suitWord);
            out.push_back(' ');
            i += suitBytes;
            continue;
        }
        // Match rank-first card token: "7♠", "10♦", "K♥" -> "seven of spades"
        const char* rankWord = nullptr;
        size_t rankBytes = 0;
        const bool atWordBoundary = (i == 0 || !std::isalnum(static_cast<unsigned char>(text[i - 1])));
        if (atWordBoundary && matchRankToken(text, i, rankWord, rankBytes) &&
            matchSuitUtf8(text, i + rankBytes, suitWord, suitBytes)) {
            appendSpaceIfNeeded(out);
            out.append(rankWord);
            out.append(" of ");
            out.append(suitWord);
            out.push_back(' ');
            i += rankBytes + suitBytes;
            continue;
        }
        // Match uppercase ASCII card shorthand: "AS", "2S", "10H", "KD" -> "ace of spades"
        size_t asciiCardBytes = 0;
        if (matchAsciiCardCode(text, i, rankWord, suitWord, asciiCardBytes)) {
            appendSpaceIfNeeded(out);
            out.append(rankWord);
            out.append(" of ");
            out.append(suitWord);
            out.push_back(' ');
            i += asciiCardBytes;
            continue;
        }
        // Replace "/" between words with " or "
        if (text[i] == '/') {
            appendSpaceIfNeeded(out);
            out.append("or ");
            ++i;
            continue;
        }
        // Collapse whitespace and skip non-ASCII glyphs Kanti can't read
        const unsigned char c = static_cast<unsigned char>(text[i]);
        if (c == '\n' || c == '\r' || c == '\t' || c == ' ') {
            appendSpaceIfNeeded(out);
        } else if (c >= 32 && c < 127) {
            out.push_back(static_cast<char>(c));
        }
        ++i;
    }

    // Trim leading/trailing spaces
    while (!out.empty() && out.front() == ' ') out.erase(out.begin());
    while (!out.empty() && out.back() == ' ') out.pop_back();

    out = applyPhoneticOverrides(out);

    // Keep well below Kanti's 1,023-phoneme ceiling
    constexpr size_t kMaxChars = 320;
    if (out.size() > kMaxChars) {
        size_t cut = out.rfind(' ', kMaxChars);
        if (cut == std::string::npos || cut < 80) cut = kMaxChars;
        out.resize(cut);
        while (!out.empty() && (out.back() == ',' || out.back() == ';' || out.back() == ' ')) {
            out.pop_back();
        }
        out.push_back('.');
    }
    return out;
}

void TtsNarrator::speak(AudioFoleyEngine& foley, std::string_view text, float gain, float speed) {
#ifndef SOLENGINE_ENABLE_TTS
    (void)foley;
    (void)text;
    (void)gain;
    (void)speed;
    return;
#else
    std::string spoken = normalizeForSpeech(text);
    if (spoken.empty()) {
        stop(&foley);
        return;
    }

    const uint64_t gen = generation_.fetch_add(1, std::memory_order_acq_rel) + 1;
    foley.stopVoiceWav();
    lastDurationSec_.store(0.0f, std::memory_order_release);

#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
    // Single-threaded WASM (WebGL2 fallback): synthesize synchronously with short-text cap
    synthesizing_.store(true, std::memory_order_release);
    std::vector<float> pcm48k = synthesizeUtterance48k(spoken, speed);
    synthesizing_.store(false, std::memory_order_release);
    if (generation_.load(std::memory_order_acquire) == gen && !pcm48k.empty()) {
        const float durSec = static_cast<float>(pcm48k.size() / 2) / 48000.0f;
        lastDurationSec_.store(durSec, std::memory_order_release);
        foley.playVoicePcm(std::move(pcm48k), gain);
    }
#else
    ensureWorkerStarted();
    {
        std::lock_guard<std::mutex> lk(mutex_);
        pendingJob_ = Job{&foley, std::move(spoken), gain, speed, gen};
        hasPendingJob_ = true;
        synthesizing_.store(true, std::memory_order_release);
    }
    cv_.notify_one();
#endif
#endif // SOLENGINE_ENABLE_TTS
}

void TtsNarrator::stop(AudioFoleyEngine* foley) {
    generation_.fetch_add(1, std::memory_order_acq_rel);
#if defined(SOLENGINE_ENABLE_TTS) && (!defined(__EMSCRIPTEN__) || defined(__EMSCRIPTEN_PTHREADS__))
    {
        std::lock_guard<std::mutex> lk(mutex_);
        hasPendingJob_ = false;
        pendingJob_ = Job{};
    }
#endif
    synthesizing_.store(false, std::memory_order_release);
    lastDurationSec_.store(0.0f, std::memory_order_release);
    if (foley) {
        foley->stopVoiceWav();
    }
}

void TtsNarrator::shutdown() {
    generation_.fetch_add(1, std::memory_order_acq_rel);
#if defined(SOLENGINE_ENABLE_TTS) && (!defined(__EMSCRIPTEN__) || defined(__EMSCRIPTEN_PTHREADS__))
    {
        std::lock_guard<std::mutex> lk(mutex_);
        stopRequested_ = true;
        hasPendingJob_ = false;
    }
    cv_.notify_all();
    if (worker_.joinable()) {
        worker_.join();
    }
#endif
    synthesizing_.store(false, std::memory_order_release);
}

#if defined(SOLENGINE_ENABLE_TTS) && (!defined(__EMSCRIPTEN__) || defined(__EMSCRIPTEN_PTHREADS__))
void TtsNarrator::ensureWorkerStarted() {
    if (!worker_.joinable()) {
        stopRequested_ = false;
        worker_ = std::thread(&TtsNarrator::workerLoop, this);
    }
}

void TtsNarrator::workerLoop() {
    for (;;) {
        Job job;
        {
            std::unique_lock<std::mutex> lk(mutex_);
            cv_.wait(lk, [this]() { return stopRequested_ || hasPendingJob_; });
            if (stopRequested_) break;
            job = std::move(pendingJob_);
            hasPendingJob_ = false;
        }

        if (generation_.load(std::memory_order_acquire) != job.generation) {
            synthesizing_.store(false, std::memory_order_release);
            continue;
        }

        std::vector<float> pcm48k = synthesizeUtterance48k(job.text, job.speed);

        if (generation_.load(std::memory_order_acquire) == job.generation &&
            job.foley && !pcm48k.empty()) {
            const float durSec = static_cast<float>(pcm48k.size() / 2) / 48000.0f;
            lastDurationSec_.store(durSec, std::memory_order_release);
            job.foley->playVoicePcm(std::move(pcm48k), job.gain);
        }

        {
            std::lock_guard<std::mutex> lk(mutex_);
            if (!hasPendingJob_) {
                synthesizing_.store(false, std::memory_order_release);
            }
        }
    }
}
#endif

} // namespace solengine
