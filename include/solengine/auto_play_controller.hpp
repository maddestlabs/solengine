#ifndef SOLENGINE_AUTO_PLAY_CONTROLLER_HPP
#define SOLENGINE_AUTO_PLAY_CONTROLLER_HPP

#include "solengine/solitaire_types.hpp"
#include "solengine/auto_play_profile.hpp"
#include "solengine/solitaire_board.hpp"
#include "solengine/solitaire_solver.hpp"
#include "solengine/replay_track.hpp"
#include <cstdint>
#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <thread>
#include <mutex>
#include <atomic>

namespace solengine {

class AudioFoleyEngine;

enum class TransportMode : uint8_t {
    None = 0,
    Solver,
    LiveDemo,
    Replay,
    GuidedTutorial,
    History,
    Screensaver,
    AutoFinish
};

enum class AutoPlayState : uint8_t {
    Inactive = 0,
    Solving,
    Playing,
    Paused,
    WaitingForMove, // Guided tutorial step: board unlocked, waiting for player move
    Branched,       // Guided tutorial soft-branch: player exploring off-script with 1-click rewind
    Completed,
    Failed
};

enum class AutoPlaySound : uint8_t {
    Deal = 0,
    Flip,
    Shuffle,
    WoodClick,
    FoundationChime
};

/**
 * Hardwood Solitaire 3-Style Auto-Play Showcase & Bot Playback Engine.
 * Features asynchronous background solving, smooth card flight animations,
 * bidirectional step navigation (Rewind / Fast Forward), and instant interactive Take-Over.
 */
class AutoPlayController {
public:
    using FoleyTriggerFn = void(*)(AudioFoleyEngine*, AutoPlaySound, float volume, float pan);
    static void setFoleyTrigger(FoleyTriggerFn fn) noexcept;

    AutoPlayController();
    ~AutoPlayController();

    // Start auto-play demonstration on the current board
    void start(SolitaireBoard& board);
    void startDemo(SolitaireBoard& board);
    void startScreensaver(SolitaireBoard& board);
    bool startAutoFinish(SolitaireBoard& board);
    void startPreview(SolitaireBoard& board, uint32_t maxStates = 12000u, float maxTimeMs = 450.0f);
    void startCachedMoves(const std::vector<SolverMove>& moves, uint32_t dealSeed);

    // Apply per-context profile preferences (speed, move trails)
    void applyProfile(const AutoPlayProfile& profile) noexcept;

    // Start playback of an annotated replay or interactive guided tutorial track
    void startReplay(SolitaireBoard& board, const ReplayTrack& track, bool guidedOverride = false);

    // Start interactive History traversal over the board's current undo + redo timeline
    bool startHistory(SolitaireBoard& board);

    // Stop auto-play and let the player immediately take over manual control
    void stop();

    // Guided Tutorial / Soft Branching & History seamless branching hooks
    bool onPlayerMove(const SolverMove& performedMove, SolitaireBoard& board, AudioFoleyEngine* foley = nullptr);
    bool rewindToBranch(SolitaireBoard& board, AudioFoleyEngine* foley = nullptr);
    void toggleGuidedMode() noexcept;

    // Transport playback controls
    void togglePlayPause(SolitaireBoard* board = nullptr);
    void play(SolitaireBoard* board = nullptr);
    void pause();
    bool stepForward(SolitaireBoard& board, AudioFoleyEngine* foley = nullptr);
    bool stepBackward(SolitaireBoard& board, AudioFoleyEngine* foley = nullptr);
    bool seekToMove(size_t targetIdx, SolitaireBoard& board, AudioFoleyEngine* foley = nullptr);
    void restart(SolitaireBoard& board, AudioFoleyEngine* foley = nullptr);
    void jumpToEnd(SolitaireBoard& board, AudioFoleyEngine* foley = nullptr);
    void cycleSpeed();
    void setSpeed(AutoPlaySpeed s) noexcept { speed_ = s; }

    // Per-frame update called by the main render/input loop
    void update(float dt, SolitaireBoard& board, AudioFoleyEngine* foley = nullptr, bool allowAutoRuleNotes = false);

    // Resolved visual source/destination pile indices for a SolverMove (handles DrawStock
    // moves where solvers leave fromPile/toPile at 0 even when Stock is not pile 0, and
    // non-pile actions like CardAction).
    struct ResolvedMovePiles {
        int fromPile{-1};
        int cardIndex{0};
        int toPile{-1};
        bool valid{false};
    };
    [[nodiscard]] static ResolvedMovePiles resolveVisualPiles(const SolitaireBoard& board, const SolverMove& mv) noexcept;

    // Canonical rule-explanation text for an auto-play move (shared by controller and renderer)
    [[nodiscard]] static std::string buildAutoRuleNote(const SolitaireBoard& board, const SolverMove& mv);

    // Outline any board sections (Tableau, Stock, Waste, Foundation, FreeCell, or custom doc zones)
    // referenced by name in a Show Me / walkthrough hint.
    static void appendReferencedZoneHighlights(
        const SolitaireBoard& board,
        std::string_view text,
        std::vector<ReplayHighlight>& out
    );

    // Director-driven rule hint overlay synchronized to external TTS beat duration
    void setDirectorRuleHint(const std::string& text, float holdDurationSec, const SolverMove* moveOverride = nullptr);
    void clearDirectorRuleHint() noexcept;
    [[nodiscard]] bool hasDirectorRuleHint() const noexcept {
        return directorHintActive_ && !activeRuleNoteText_.empty();
    }
    [[nodiscard]] const SolverMove* peekDirectorHintMove() const noexcept {
        if (directorHintHasMove_) return &directorHintMove_;
        return peekCurrentOrNextMove();
    }

    [[nodiscard]] TransportMode mode() const noexcept { return mode_; }
    [[nodiscard]] AutoPlayContext activeContext() const noexcept { return context_; }
    [[nodiscard]] bool isAutoFinishMode() const noexcept { return mode_ == TransportMode::AutoFinish; }
    [[nodiscard]] bool isScreensaverMode() const noexcept { return context_ == AutoPlayContext::Screensaver; }
    [[nodiscard]] AutoPlayState state() const noexcept { return state_; }
    [[nodiscard]] bool isActive() const noexcept { return state_ != AutoPlayState::Inactive; }
    [[nodiscard]] bool isPlaying() const noexcept { return state_ == AutoPlayState::Playing; }
    [[nodiscard]] bool isPaused() const noexcept { return state_ == AutoPlayState::Paused; }
    [[nodiscard]] bool isSolving() const noexcept { return state_ == AutoPlayState::Solving; }
    [[nodiscard]] bool isWaitingForMove() const noexcept { return state_ == AutoPlayState::WaitingForMove; }
    [[nodiscard]] bool isBranched() const noexcept { return state_ == AutoPlayState::Branched; }
    [[nodiscard]] bool isHistoryMode() const noexcept { return mode_ == TransportMode::History; }
    [[nodiscard]] bool allowsPlayerBoardInput() const noexcept {
        return state_ == AutoPlayState::WaitingForMove ||
               state_ == AutoPlayState::Branched ||
               (mode_ == TransportMode::History && state_ != AutoPlayState::Playing);
    }
    [[nodiscard]] bool isReplayMode() const noexcept {
        return mode_ == TransportMode::Replay || mode_ == TransportMode::GuidedTutorial;
    }
    [[nodiscard]] bool isGuidedMode() const noexcept { return guidedMode_; }
    [[nodiscard]] bool isLiveDemoMode() const noexcept { return mode_ == TransportMode::LiveDemo; }
    [[nodiscard]] size_t branchMoveIndex() const noexcept { return branchMoveIdx_; }
    [[nodiscard]] size_t branchExtraMoves() const noexcept { return branchExtraMoves_; }
    [[nodiscard]] const ReplayNote* activeNote() const noexcept;
    [[nodiscard]] const std::string& nudgeText() const noexcept { return nudgeText_; }
    [[nodiscard]] const std::string& replayTitle() const noexcept { return replayTitle_; }
    [[nodiscard]] AutoPlaySpeed speed() const noexcept { return speed_; }

    [[nodiscard]] size_t currentMoveIndex() const noexcept { return currentMoveIdx_; }
    [[nodiscard]] size_t historyMoveCount() const noexcept { return historyCount_; }
    [[nodiscard]] size_t totalMoves() const noexcept { return moves_.size(); }
    [[nodiscard]] const std::vector<SolverMove>& moves() const noexcept { return moves_; }
    [[nodiscard]] float moveInterval() const noexcept;
    [[nodiscard]] float moveProgress() const noexcept {
        float iv = moveInterval();
        return (iv > 0.001f) ? (moveTimer_ / iv) : 0.0f;
    }
    [[nodiscard]] const SolverMove* peekNextMove() const noexcept {
        if (state_ == AutoPlayState::Playing || state_ == AutoPlayState::WaitingForMove) {
            if (mode_ == TransportMode::AutoFinish) {
                return hasAutoFinishPreview_ ? &autoFinishPreviewMove_ : nullptr;
            }
            if (isLiveDemoMode_) {
                return hasLiveDemoPreview_ ? &liveDemoPreviewMove_ : nullptr;
            }
            if (currentMoveIdx_ < moves_.size()) {
                return &moves_[currentMoveIdx_];
            }
        }
        return nullptr;
    }
    [[nodiscard]] const SolverMove* peekCurrentOrNextMove() const noexcept {
        if (state_ == AutoPlayState::Playing || state_ == AutoPlayState::Paused ||
            state_ == AutoPlayState::WaitingForMove) {
            if (mode_ == TransportMode::AutoFinish) {
                return hasAutoFinishPreview_ ? &autoFinishPreviewMove_ : nullptr;
            }
            if (isLiveDemoMode_) {
                return hasLiveDemoPreview_ ? &liveDemoPreviewMove_ : nullptr;
            }
            if (currentMoveIdx_ < moves_.size()) {
                return &moves_[currentMoveIdx_];
            }
        }
        return nullptr;
    }
    [[nodiscard]] const std::string& liveDemoRuleNote() const noexcept { return liveDemoRuleNote_; }
    [[nodiscard]] const std::string& activeAutoRuleNote() const noexcept { return activeRuleNoteText_; }
    [[nodiscard]] const std::vector<ReplayHighlight>& activeHighlights() const noexcept {
        if (const ReplayNote* note = activeNote(); note && !note->highlights.empty()) {
            return note->highlights;
        }
        return activeAutoHighlights_;
    }
    [[nodiscard]] float activeAutoRuleNoteAge() const noexcept { return activeRuleNoteAge_; }
    [[nodiscard]] bool isHintHolding() const noexcept {
        if (hintHoldDuration_ <= 0.001f || hintHoldElapsed_ >= hintHoldDuration_) return false;
        if (!activeRuleNoteText_.empty()) return true;
        const ReplayNote* note = activeNote();
        return note != nullptr && !note->text.empty();
    }
    [[nodiscard]] float hintHoldProgress() const noexcept {
        if (hintHoldDuration_ <= 0.001f) return 1.0f;
        float p = hintHoldElapsed_ / hintHoldDuration_;
        return (p < 0.0f) ? 0.0f : ((p > 1.0f) ? 1.0f : p);
    }
    // Keep the current Show Me hint hold open while optional TTS narration is speaking.
    void holdHintWhileSpeaking(float dt) noexcept {
        if (hintHoldDuration_ > 0.001f && hintHoldElapsed_ < hintHoldDuration_) {
            hintHoldSpeechExtra_ += dt;
            if (hintHoldSpeechExtra_ <= 12.0f) {
                hintHoldElapsed_ = std::max(0.0f, hintHoldElapsed_ - dt);
                if (hintHoldElapsed_ > hintHoldDuration_ * 0.92f) {
                    hintHoldElapsed_ = hintHoldDuration_ * 0.92f;
                }
            }
        }
    }
    [[nodiscard]] bool showMoveTrails() const noexcept { return showMoveTrails_; }
    void setShowMoveTrails(bool show) noexcept { showMoveTrails_ = show; }
    [[nodiscard]] const char* speedLabel() const noexcept;

    // Rich status descriptions for HUD rendering
    [[nodiscard]] std::string getStatusText() const;
    [[nodiscard]] std::string getCurrentMoveDescription() const;

    // Export move list (human-readable text or shareable ReplayTrack)
    [[nodiscard]] std::string formatMoveListText(
        const std::string& gameName,
        uint32_t seed,
        bool upToCurrentOnly = false
    ) const;
    [[nodiscard]] ReplayTrack buildReplayTrack(
        const std::string& gameId,
        const std::string& title = "",
        bool upToCurrentOnly = false
    ) const;

private:
    TransportMode mode_{TransportMode::None};
    AutoPlayContext context_{AutoPlayContext::Solver};
    AutoPlayState state_{AutoPlayState::Inactive};
    AutoPlaySpeed speed_{AutoPlaySpeed::Normal};

    std::vector<SolverMove> moves_;
    size_t currentMoveIdx_{0};
    size_t historyCount_{0};
    std::unordered_map<size_t, TurnTransaction> historyTransactions_;
    float moveTimer_{0.0f};
    std::string failReason_;
    bool showMoveTrails_{true};
    bool allowPartialDemo_{true};
    bool demoFallbackToSeed_{false};
    bool isPartialDemo_{false};
    bool isLiveDemoMode_{false};
    bool hasLiveDemoPreview_{false};
    SolverMove liveDemoPreviewMove_{};
    std::string liveDemoRuleNote_;
    std::string liveDemoRuleConcept_;
    std::vector<ReplayHighlight> liveDemoHighlights_;
    bool hasAutoFinishPreview_{false};
    SolverMove autoFinishPreviewMove_{};

    void refreshLiveDemoPreview(const SolitaireBoard& board);
    void refreshAutoFinishPreview(const SolitaireBoard& board);
    void resetAutoRuleNoteSession(bool clearSeenHistory);
    void evaluateAutoRuleNoteForCurrentMove(const SolitaireBoard& board);

    // Deduplicated auto-play rule hints & reading-hold timing
    std::unordered_set<std::string> seenAutoRuleNotes_;
    size_t activeRuleNoteMoveIdx_{static_cast<size_t>(-1)};
    std::string activeRuleNoteText_;
    std::vector<ReplayHighlight> activeAutoHighlights_;
    float activeRuleNoteAge_{0.0f};
    float hintHoldDuration_{0.0f};
    float hintHoldElapsed_{0.0f};
    float hintHoldSpeechExtra_{0.0f};
    bool directorHintActive_{false};
    bool directorHintHasMove_{false};
    SolverMove directorHintMove_{};

    // Annotated Replay & Guided Tutorial state
    bool isReplayMode_{false};
    bool guidedMode_{false};
    std::string replayTitle_;
    std::unordered_map<size_t, ReplayNote> replayNotes_;
    size_t pausedForNoteIdx_{static_cast<size_t>(-1)};
    size_t branchMoveIdx_{0};
    size_t branchExtraMoves_{0};
    std::string nudgeText_;
    float nudgeTimer_{0.0f};

    // Asynchronous background solve worker thread
#if !defined(__EMSCRIPTEN__) || defined(__EMSCRIPTEN_PTHREADS__)
    std::thread solveThread_;
#endif
    std::atomic<bool> cancelSignal_{false};
    std::mutex resultMutex_;
    bool hasResult_{false};
    SolveResult asyncResult_;
    std::vector<SolverMove> pendingHistoryMoves_;
    std::unordered_map<size_t, TurnTransaction> pendingHistoryTxs_;
    uint32_t currentDealSeed_{0};
};

} // namespace solengine

#endif // SOLENGINE_AUTO_PLAY_CONTROLLER_HPP
