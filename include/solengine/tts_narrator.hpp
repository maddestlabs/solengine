#ifndef SOLENGINE_TTS_NARRATOR_HPP
#define SOLENGINE_TTS_NARRATOR_HPP

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>

namespace solengine {

class AudioFoleyEngine;

/**
 * Modular, easily reversible offline TTS narrator powered by Kanti Tiny (Apache-2.0).
 *
 * - Compiled in only when SOLENGINE_ENABLE_TTS is defined; otherwise compiles to a
 *   zero-overhead no-op stub.
 * - Normalizes solitaire card notation (e.g. "♠7 → ♡8") and domain vocabulary into
 *   clean spoken English.
 * - Applies Tier-1 warm tabletop DSP (gentle low-shelf warmth, high-frequency smoothing,
 *   24 kHz -> 48 kHz cubic upsampling) and streams PCM directly into AudioFoleyEngine.
 */
class TtsNarrator {
public:
    TtsNarrator() = default;
    ~TtsNarrator();

    TtsNarrator(const TtsNarrator&) = delete;
    TtsNarrator& operator=(const TtsNarrator&) = delete;

    [[nodiscard]] static bool isAvailable() noexcept;

    // Queue a line for asynchronous synthesis and playback on the foley voice channel.
    // Cancels any in-flight synthesis or currently playing narration line.
    void speak(AudioFoleyEngine& foley, std::string_view text, float gain = 0.85f, float speed = 0.92f);

    // Immediately cancel pending synthesis and stop active narration playback.
    void stop(AudioFoleyEngine* foley = nullptr);

    // Join background worker thread cleanly during engine teardown.
    void shutdown();

    [[nodiscard]] bool isSynthesizing() const noexcept {
        return synthesizing_.load(std::memory_order_acquire);
    }

    // Duration (seconds) of the most recently synthesized utterance (0 if none yet).
    [[nodiscard]] float lastDurationSec() const noexcept {
        return lastDurationSec_.load(std::memory_order_acquire);
    }

    // Convert solitaire UI caption text into clean spoken English.
    [[nodiscard]] static std::string normalizeForSpeech(std::string_view text);

private:
#if defined(SOLENGINE_ENABLE_TTS) && (!defined(__EMSCRIPTEN__) || defined(__EMSCRIPTEN_PTHREADS__))
    void ensureWorkerStarted();
    void workerLoop();
#endif

    struct Job {
        AudioFoleyEngine* foley{nullptr};
        std::string text;
        float gain{0.85f};
        float speed{0.92f};
        uint64_t generation{0};
    };

    std::atomic<uint64_t> generation_{0};
    std::atomic<bool> synthesizing_{false};
    std::atomic<float> lastDurationSec_{0.0f};

#if defined(SOLENGINE_ENABLE_TTS) && (!defined(__EMSCRIPTEN__) || defined(__EMSCRIPTEN_PTHREADS__))
    std::mutex mutex_;
    std::condition_variable cv_;
    bool hasPendingJob_{false};
    bool stopRequested_{false};
    Job pendingJob_{};
    std::thread worker_;
#endif
};

} // namespace solengine

#endif // SOLENGINE_TTS_NARRATOR_HPP
