#include "solengine/auto_play_controller.hpp"
#include "solengine/i18n.hpp"
#include "solengine/walkthrough_builder.hpp"
#include <algorithm>
#include <cctype>
#include <chrono>
#include <optional>

namespace solengine {

namespace {

std::atomic<AutoPlayController::FoleyTriggerFn> g_foleyTrigger{nullptr};

inline void triggerFoley(AudioFoleyEngine* foley, AutoPlaySound sound, float volume, float pan = 0.0f) noexcept {
    if (!foley) return;
    if (auto fn = g_foleyTrigger.load(std::memory_order_acquire)) {
        fn(foley, sound, volume, pan);
    }
}

std::string normalizeRuleNoteKey(const std::string& text) {
    std::string key;
    key.reserve(text.size());
    bool prevSpace = true;
    for (unsigned char ch : text) {
        if (std::isspace(ch)) {
            if (!prevSpace) {
                key.push_back(' ');
                prevSpace = true;
            }
        } else {
            key.push_back(static_cast<char>(std::tolower(ch)));
            prevSpace = false;
        }
    }
    if (!key.empty() && key.back() == ' ') {
        key.pop_back();
    }
    return key;
}

void extractBoardHistory(
    SolitaireBoard boardCopy,
    std::vector<SolverMove>& outMoves,
    std::unordered_map<size_t, TurnTransaction>& outTxs
) {
    outMoves.clear();
    outTxs.clear();

    std::vector<SolverMove> reversedMoves;
    std::vector<std::optional<TurnTransaction>> reversedTxs;

    while (!boardCopy.txUndoStack().empty() || !boardCopy.undoStack().empty()) {
        if (!boardCopy.txUndoStack().empty()) {
            TurnTransaction tx = boardCopy.txUndoStack().back();
            if (!boardCopy.undo()) break;

            SolverMove mv{};
            mv.action = SolverMove::Action::ReplayTransaction;
            mv.notation = "Move";
            bool foundMoveOp = false;
            bool foundFlipOp = false;
            for (const auto& op : tx.ops) {
                if (op.type == BoardOpType::MoveCards) {
                    const auto& piles = boardCopy.piles();
                    if (op.fromPile < piles.size() && op.cardIdx < piles[op.fromPile].cards.size()) {
                        const auto& c = piles[op.fromPile].cards[op.cardIdx];
                        mv.fromPile = op.fromPile;
                        mv.toPile = op.toPile;
                        mv.cardIndex = static_cast<uint8_t>(std::min<uint32_t>(op.cardIdx, 255u));
                        mv.notation = formatCardNotation(c.suit, c.rank);
                        if (op.toPile < piles.size()) {
                            switch (piles[op.toPile].type) {
                                case PileType::Foundation: mv.notation += " -> Fnd"; break;
                                case PileType::Tableau:    mv.notation += " -> Tab"; break;
                                case PileType::FreeCell:   mv.notation += " -> Cell"; break;
                                case PileType::Waste:      mv.notation += " -> Waste"; break;
                                default: break;
                            }
                        }
                        foundMoveOp = true;
                    }
                    break;
                } else if (op.type == BoardOpType::FlipCard) {
                    foundFlipOp = true;
                }
            }
            if (!foundMoveOp && foundFlipOp) {
                mv.notation = "Flip Card";
            }
            reversedMoves.push_back(std::move(mv));
            reversedTxs.push_back(std::move(tx));
        } else {
            MoveCommand cmd = boardCopy.undoStack().back();
            if (!boardCopy.undo()) break;

            SolverMove mv{};
            const auto& piles = boardCopy.piles();
            if (cmd.spiderStockDeal || cmd.recycledWaste ||
                (cmd.fromPile == 0 && cmd.toPile == 1 && !piles.empty() && piles[0].type == PileType::Stock)) {
                mv.action = SolverMove::Action::DrawStock;
                mv.fromPile = cmd.fromPile;
                mv.toPile = cmd.toPile;
            } else if (cmd.isPairMove && cmd.fromPile < piles.size() && cmd.secondFromPile < piles.size()) {
                mv.action = SolverMove::Action::PairPyramid;
                mv.fromPile = cmd.fromPile;
                mv.secondFromPile = cmd.secondFromPile;
                mv.toPile = cmd.toPile;
                if (!piles[cmd.fromPile].cards.empty()) {
                    mv.cardIndex = static_cast<uint8_t>(piles[cmd.fromPile].cards.size() - 1);
                }
            } else {
                mv.action = SolverMove::Action::MoveCards;
                mv.fromPile = cmd.fromPile;
                mv.toPile = cmd.toPile;
                if (cmd.fromPile < piles.size() && piles[cmd.fromPile].cards.size() >= cmd.cardCount) {
                    mv.cardIndex = static_cast<uint8_t>(piles[cmd.fromPile].cards.size() - cmd.cardCount);
                }
            }
            mv.notation = buildMoveNotation(boardCopy, mv);
            reversedMoves.push_back(std::move(mv));
            reversedTxs.push_back(std::nullopt);
        }
    }

    const size_t total = reversedMoves.size();
    outMoves.reserve(total);
    for (size_t i = total; i > 0; --i) {
        const size_t srcIdx = i - 1;
        const size_t dstIdx = outMoves.size();
        outMoves.push_back(std::move(reversedMoves[srcIdx]));
        if (reversedTxs[srcIdx].has_value()) {
            outTxs.emplace(dstIdx, std::move(*reversedTxs[srcIdx]));
        }
    }
}

} // namespace

void AutoPlayController::setFoleyTrigger(FoleyTriggerFn fn) noexcept {
    g_foleyTrigger.store(fn, std::memory_order_release);
}

AutoPlayController::AutoPlayController() = default;

AutoPlayController::~AutoPlayController() {
    stop();
}

void AutoPlayController::applyProfile(const AutoPlayProfile& profile) noexcept {
    speed_ = profile.speed;
    showMoveTrails_ = profile.showMoveTrails;
}

void AutoPlayController::startDemo(SolitaireBoard& board) {
    if (board.hasScriptDemoStep()) {
        ReplayTrack compiled;
        if (WalkthroughBuilder::buildFromDemoSteps(board, compiled, 28)) {
            startReplay(board, compiled, false);
            context_ = AutoPlayContext::ShowMe;
            return;
        }
    }
    start(board);
    context_ = AutoPlayContext::ShowMe;
    demoFallbackToSeed_ = true;
    allowPartialDemo_ = true;
}

void AutoPlayController::startScreensaver(SolitaireBoard& board) {
    start(board);
    context_ = AutoPlayContext::Screensaver;
    if (!isLiveDemoMode_) {
        mode_ = TransportMode::Screensaver;
    }
}

bool AutoPlayController::startAutoFinish(SolitaireBoard& board) {
    if (!board.canAutoFinish()) {
        return false;
    }
    stop();
    mode_ = TransportMode::AutoFinish;
    context_ = AutoPlayContext::AutoFinish;
    demoFallbackToSeed_ = false;
    allowPartialDemo_ = false;
    isPartialDemo_ = false;
    isReplayMode_ = false;
    isLiveDemoMode_ = false;
    guidedMode_ = false;
    replayTitle_.clear();
    replayNotes_.clear();
    pausedForNoteIdx_ = static_cast<size_t>(-1);
    branchMoveIdx_ = 0;
    branchExtraMoves_ = 0;
    nudgeText_.clear();
    nudgeTimer_ = 0.0f;
    currentDealSeed_ = board.seed();
    moves_.clear();
    currentMoveIdx_ = 0;
    historyCount_ = 0;
    historyTransactions_.clear();
    pendingHistoryMoves_.clear();
    pendingHistoryTxs_.clear();
    moveTimer_ = 0.0f;
    failReason_.clear();
    hasResult_ = false;
    state_ = AutoPlayState::Playing;
    refreshAutoFinishPreview(board);
    if (!hasAutoFinishPreview_) {
        state_ = AutoPlayState::Inactive;
        mode_ = TransportMode::None;
        return false;
    }
    return true;
}

void AutoPlayController::startPreview(SolitaireBoard& board, uint32_t maxStates, float maxTimeMs) {
    stop();
    mode_ = TransportMode::Solver;
    context_ = AutoPlayContext::ShowMe;
    demoFallbackToSeed_ = false;
    allowPartialDemo_ = true;
    isReplayMode_ = false;
    isLiveDemoMode_ = false;
    guidedMode_ = false;
    replayTitle_.clear();
    replayNotes_.clear();
    pausedForNoteIdx_ = static_cast<size_t>(-1);
    branchMoveIdx_ = 0;
    branchExtraMoves_ = 0;
    nudgeText_.clear();
    nudgeTimer_ = 0.0f;

    currentDealSeed_ = board.seed();
    cancelSignal_.store(false, std::memory_order_release);
    state_ = AutoPlayState::Solving;
    moves_.clear();
    currentMoveIdx_ = 0;
    historyCount_ = 0;
    historyTransactions_.clear();
    pendingHistoryMoves_.clear();
    pendingHistoryTxs_.clear();
    moveTimer_ = 0.0f;
    failReason_.clear();
    hasResult_ = false;
    isPartialDemo_ = false;

    // Live scripted demo mode (e.g., Memory, Mahjong Infinite, Solitaire Forge via on_demo_step())
    if (board.hasScriptDemoStep()) {
        mode_ = TransportMode::LiveDemo;
        isLiveDemoMode_ = true;
        state_ = (board.isVictory() || board.gameStatus() == GameStatus::Defeat)
            ? AutoPlayState::Completed
            : AutoPlayState::Playing;
        if (state_ == AutoPlayState::Playing) {
            refreshLiveDemoPreview(board);
        }
        return;
    }

    SolitaireBoard boardCopy = board;
#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
    // Single-threaded WebAssembly: keep preview solve strictly bounded so UI stays responsive
    const uint32_t wasmMaxStates = std::min<uint32_t>(maxStates, 1800u);
    const float wasmMaxMs = std::min<float>(maxTimeMs, 55.0f);
    try {
        SolitaireSolver solver;
        SolveResult res = solver.solve(boardCopy, wasmMaxStates, wasmMaxMs, &cancelSignal_);
        {
            std::lock_guard<std::mutex> lock(resultMutex_);
            asyncResult_ = std::move(res);
            pendingHistoryMoves_.clear();
            pendingHistoryTxs_.clear();
            hasResult_ = true;
        }
    } catch (...) {
        std::lock_guard<std::mutex> lock(resultMutex_);
        asyncResult_ = SolveResult{};
        pendingHistoryMoves_.clear();
        pendingHistoryTxs_.clear();
        hasResult_ = true;
    }
#else
    try {
        solveThread_ = std::thread([this, boardCopy, maxStates, maxTimeMs]() {
            try {
                SolitaireSolver solver;
                SolveResult res = solver.solve(boardCopy, maxStates, maxTimeMs, &cancelSignal_);
                {
                    std::lock_guard<std::mutex> lock(resultMutex_);
                    asyncResult_ = std::move(res);
                    pendingHistoryMoves_.clear();
                    pendingHistoryTxs_.clear();
                    hasResult_ = true;
                }
            } catch (...) {
                std::lock_guard<std::mutex> lock(resultMutex_);
                asyncResult_ = SolveResult{};
                pendingHistoryMoves_.clear();
                pendingHistoryTxs_.clear();
                hasResult_ = true;
            }
        });
    } catch (...) {
        std::lock_guard<std::mutex> lock(resultMutex_);
        asyncResult_ = SolveResult{};
        pendingHistoryMoves_.clear();
        pendingHistoryTxs_.clear();
        hasResult_ = true;
    }
#endif
}

void AutoPlayController::startCachedMoves(const std::vector<SolverMove>& moves, uint32_t dealSeed) {
    stop();
    mode_ = TransportMode::Solver;
    context_ = AutoPlayContext::Solver;
    demoFallbackToSeed_ = false;
    allowPartialDemo_ = true;
    isPartialDemo_ = false;
    isReplayMode_ = false;
    isLiveDemoMode_ = false;
    guidedMode_ = false;
    replayTitle_.clear();
    replayNotes_.clear();
    pausedForNoteIdx_ = static_cast<size_t>(-1);
    branchMoveIdx_ = 0;
    branchExtraMoves_ = 0;
    nudgeText_.clear();
    nudgeTimer_ = 0.0f;

    currentDealSeed_ = dealSeed;
    moves_ = moves;
    currentMoveIdx_ = 0;
    historyCount_ = 0;
    historyTransactions_.clear();
    pendingHistoryMoves_.clear();
    pendingHistoryTxs_.clear();
    moveTimer_ = 0.0f;
    failReason_.clear();
    hasResult_ = false;
    state_ = moves_.empty() ? AutoPlayState::Completed : AutoPlayState::Playing;
}

void AutoPlayController::start(SolitaireBoard& board) {
    stop();
    mode_ = TransportMode::Solver;
    context_ = AutoPlayContext::Solver;
    demoFallbackToSeed_ = false;
    allowPartialDemo_ = false;
    isReplayMode_ = false;
    isLiveDemoMode_ = false;
    guidedMode_ = false;
    replayTitle_.clear();
    replayNotes_.clear();
    pausedForNoteIdx_ = static_cast<size_t>(-1);
    branchMoveIdx_ = 0;
    branchExtraMoves_ = 0;
    nudgeText_.clear();
    nudgeTimer_ = 0.0f;

    currentDealSeed_ = board.seed();
    cancelSignal_.store(false, std::memory_order_release);
    state_ = AutoPlayState::Solving;
    moves_.clear();
    currentMoveIdx_ = 0;
    historyCount_ = 0;
    historyTransactions_.clear();
    pendingHistoryMoves_.clear();
    pendingHistoryTxs_.clear();
    moveTimer_ = 0.0f;
    failReason_.clear();
    hasResult_ = false;
    isPartialDemo_ = false;

    // Live scripted demo mode (e.g., Memory, Mahjong Infinite, Solitaire Forge via on_demo_step())
    if (board.hasScriptDemoStep()) {
        mode_ = TransportMode::LiveDemo;
        isLiveDemoMode_ = true;
        state_ = (board.isVictory() || board.gameStatus() == GameStatus::Defeat)
            ? AutoPlayState::Completed
            : AutoPlayState::Playing;
        if (state_ == AutoPlayState::Playing) {
            refreshLiveDemoPreview(board);
        }
        return;
    }

    SolitaireBoard boardCopy = board;
    const uint32_t solverMaxStates = (boardCopy.activeGameDef().decks >= 2) ? 65000u : 25000u;
#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
    try {
        SolitaireSolver solver;
        // On single-threaded WebAssembly, solve synchronously with a bounded search budget
        SolveResult res = solver.solve(boardCopy, solverMaxStates, 2500.0f, &cancelSignal_);
        std::vector<SolverMove> histMoves;
        std::unordered_map<size_t, TurnTransaction> histTxs;
        if (!cancelSignal_.load(std::memory_order_acquire)) {
            extractBoardHistory(boardCopy, histMoves, histTxs);
        }
        {
            std::lock_guard<std::mutex> lock(resultMutex_);
            asyncResult_ = std::move(res);
            pendingHistoryMoves_ = std::move(histMoves);
            pendingHistoryTxs_ = std::move(histTxs);
            hasResult_ = true;
        }
    } catch (...) {
        std::lock_guard<std::mutex> lock(resultMutex_);
        asyncResult_ = SolveResult{};
        pendingHistoryMoves_.clear();
        pendingHistoryTxs_.clear();
        hasResult_ = true;
    }
#else
    try {
        solveThread_ = std::thread([this, boardCopy, solverMaxStates]() {
            try {
                SolitaireSolver solver;
                SolveResult res = solver.solve(boardCopy, solverMaxStates, 2500.0f, &cancelSignal_);
                std::vector<SolverMove> histMoves;
                std::unordered_map<size_t, TurnTransaction> histTxs;
                if (!cancelSignal_.load(std::memory_order_acquire)) {
                    extractBoardHistory(boardCopy, histMoves, histTxs);
                }
                {
                    std::lock_guard<std::mutex> lock(resultMutex_);
                    asyncResult_ = std::move(res);
                    pendingHistoryMoves_ = std::move(histMoves);
                    pendingHistoryTxs_ = std::move(histTxs);
                    hasResult_ = true;
                }
            } catch (...) {
                std::lock_guard<std::mutex> lock(resultMutex_);
                asyncResult_ = SolveResult{};
                pendingHistoryMoves_.clear();
                pendingHistoryTxs_.clear();
                hasResult_ = true;
            }
        });
    } catch (...) {
        std::lock_guard<std::mutex> lock(resultMutex_);
        asyncResult_ = SolveResult{};
        pendingHistoryMoves_.clear();
        pendingHistoryTxs_.clear();
        hasResult_ = true;
    }
#endif
}

void AutoPlayController::startReplay(SolitaireBoard& board, const ReplayTrack& track, bool guidedOverride) {
    stop();
    demoFallbackToSeed_ = false;
    allowPartialDemo_ = false;
    isPartialDemo_ = false;
    isReplayMode_ = true;
    isLiveDemoMode_ = false;
    guidedMode_ = guidedOverride || track.isGuided();
    mode_ = guidedMode_ ? TransportMode::GuidedTutorial : TransportMode::Replay;
    context_ = guidedMode_ ? AutoPlayContext::ShowMe : AutoPlayContext::Solver;
    replayTitle_ = track.title;
    currentDealSeed_ = board.seed();
    moves_ = track.moves;
    currentMoveIdx_ = 0;
    historyCount_ = 0;
    historyTransactions_.clear();
    pendingHistoryMoves_.clear();
    pendingHistoryTxs_.clear();
    replayNotes_.clear();
    for (const auto& n : track.notes) {
        replayNotes_[static_cast<size_t>(n.moveIndex)] = n;
    }
    pausedForNoteIdx_ = static_cast<size_t>(-1);
    branchMoveIdx_ = 0;
    branchExtraMoves_ = 0;
    nudgeText_.clear();
    nudgeTimer_ = 0.0f;
    moveTimer_ = 0.0f;
    failReason_.clear();
    hasResult_ = false;

    if (moves_.empty()) {
        state_ = AutoPlayState::Completed;
        return;
    }

    if (moves_[0].notation.empty()) {
        moves_[0].notation = buildMoveNotation(board, moves_[0]);
    }

    const ReplayNote* firstNote = activeNote();
    if (guidedMode_ || (firstNote && (firstNote->flags & ReplayNote_GuidedStep) != 0)) {
        state_ = AutoPlayState::WaitingForMove;
    } else if (firstNote && (firstNote->flags & ReplayNote_PauseBeforeMove) != 0) {
        pausedForNoteIdx_ = 0;
        state_ = AutoPlayState::Paused;
    } else {
        state_ = AutoPlayState::Playing;
    }
}

bool AutoPlayController::startHistory(SolitaireBoard& board) {
    const bool hasAnyHistory =
        !board.undoStack().empty() || !board.redoStack().empty() ||
        !board.txUndoStack().empty() || !board.txRedoStack().empty();
    if (!hasAnyHistory) {
        return false;
    }

    stop();
    mode_ = TransportMode::History;
    context_ = AutoPlayContext::History;
    demoFallbackToSeed_ = false;
    allowPartialDemo_ = false;
    isPartialDemo_ = false;
    isReplayMode_ = false;
    isLiveDemoMode_ = false;
    guidedMode_ = false;
    replayTitle_.clear();
    replayNotes_.clear();
    pausedForNoteIdx_ = static_cast<size_t>(-1);
    branchMoveIdx_ = 0;
    branchExtraMoves_ = 0;
    nudgeText_.clear();
    nudgeTimer_ = 0.0f;
    moveTimer_ = 0.0f;
    failReason_.clear();
    hasResult_ = false;
    currentDealSeed_ = board.seed();

    // Build unified timeline: fast-forward a copy through any redo moves, then unwind all
    // moves so every entry gets accurate pre-move card notation without mutating live stacks.
    SolitaireBoard boardCopy = board;
    size_t redoCount = 0;
    while (boardCopy.redo()) {
        ++redoCount;
    }
    extractBoardHistory(boardCopy, moves_, historyTransactions_);
    historyCount_ = moves_.size();
    currentMoveIdx_ = (moves_.size() >= redoCount) ? (moves_.size() - redoCount) : 0;
    state_ = AutoPlayState::Paused;
    return true;
}

void AutoPlayController::stop() {
    cancelSignal_.store(true, std::memory_order_release);
#if !defined(__EMSCRIPTEN__) || defined(__EMSCRIPTEN_PTHREADS__)
    if (solveThread_.joinable()) {
        solveThread_.join();
    }
#endif
    mode_ = TransportMode::None;
    state_ = AutoPlayState::Inactive;
    isReplayMode_ = false;
    isLiveDemoMode_ = false;
    hasLiveDemoPreview_ = false;
    liveDemoRuleNote_.clear();
    liveDemoRuleConcept_.clear();
    liveDemoHighlights_.clear();
    hasAutoFinishPreview_ = false;
    guidedMode_ = false;
    replayTitle_.clear();
    replayNotes_.clear();
    pausedForNoteIdx_ = static_cast<size_t>(-1);
    branchMoveIdx_ = 0;
    branchExtraMoves_ = 0;
    nudgeText_.clear();
    nudgeTimer_ = 0.0f;
    resetAutoRuleNoteSession(true);
}

void AutoPlayController::resetAutoRuleNoteSession(bool clearSeenHistory) {
    if (clearSeenHistory) {
        seenAutoRuleNotes_.clear();
    }
    activeRuleNoteMoveIdx_ = static_cast<size_t>(-1);
    activeRuleNoteText_.clear();
    activeAutoHighlights_.clear();
    activeRuleNoteAge_ = 0.0f;
    hintHoldDuration_ = 0.0f;
    hintHoldElapsed_ = 0.0f;
    hintHoldSpeechExtra_ = 0.0f;
    directorHintActive_ = false;
    directorHintHasMove_ = false;
}

void AutoPlayController::setDirectorRuleHint(
    const std::string& text,
    float holdDurationSec,
    const SolverMove* moveOverride) {
    if (text.empty()) {
        clearDirectorRuleHint();
        return;
    }
    directorHintActive_ = true;
    activeRuleNoteText_ = text;
    activeRuleNoteAge_ = 0.0f;
    hintHoldDuration_ = std::max(0.0f, holdDurationSec);
    hintHoldElapsed_ = 0.0f;
    if (moveOverride != nullptr) {
        directorHintHasMove_ = true;
        directorHintMove_ = *moveOverride;
    } else {
        directorHintHasMove_ = false;
    }
}

void AutoPlayController::clearDirectorRuleHint() noexcept {
    directorHintActive_ = false;
    directorHintHasMove_ = false;
    activeRuleNoteText_.clear();
    activeAutoHighlights_.clear();
    activeRuleNoteAge_ = 0.0f;
    hintHoldDuration_ = 0.0f;
    hintHoldElapsed_ = 0.0f;
    hintHoldSpeechExtra_ = 0.0f;
}

AutoPlayController::ResolvedMovePiles AutoPlayController::resolveVisualPiles(
    const SolitaireBoard& board,
    const SolverMove& mv
) noexcept {
    ResolvedMovePiles out{};
    const auto& piles = board.piles();
    if (piles.empty()) return out;

    auto isOnScreen = [](const Pile& p) noexcept -> bool {
        return p.x > -500.0f && p.y > -500.0f;
    };

    auto findPileByType = [&](PileType type) noexcept -> int {
        int fallback = -1;
        for (size_t i = 0; i < piles.size(); ++i) {
            if (piles[i].type == type) {
                if (isOnScreen(piles[i])) {
                    return static_cast<int>(i);
                }
                if (fallback < 0) fallback = static_cast<int>(i);
            }
        }
        return fallback;
    };

    if (mv.action == SolverMove::Action::CardAction) {
        return out;
    }

    if (mv.action == SolverMove::Action::DrawStock) {
        int stockIdx = -1;
        bool stockFromMove = false;
        if (mv.fromPile < piles.size() && piles[mv.fromPile].type == PileType::Stock) {
            stockIdx = static_cast<int>(mv.fromPile);
            stockFromMove = true;
        } else {
            stockIdx = findPileByType(PileType::Stock);
        }
        if (stockIdx < 0) return out;

        int dstIdx = stockIdx;
        if (stockFromMove && mv.toPile < piles.size() && mv.toPile != mv.fromPile &&
            isOnScreen(piles[mv.toPile])) {
            dstIdx = static_cast<int>(mv.toPile);
        } else {
            const int wasteIdx = findPileByType(PileType::Waste);
            if (wasteIdx >= 0 && isOnScreen(piles[static_cast<size_t>(wasteIdx)])) {
                dstIdx = wasteIdx;
            }
        }

        const auto& sp = piles[static_cast<size_t>(stockIdx)];
        out.fromPile = stockIdx;
        out.cardIndex = sp.cards.empty() ? 0 : static_cast<int>(sp.cards.size() - 1);
        out.toPile = dstIdx;
        out.valid = true;
        return out;
    }

    if (mv.action == SolverMove::Action::ClickCard) {
        if (mv.fromPile >= piles.size()) return out;
        out.fromPile = static_cast<int>(mv.fromPile);
        out.cardIndex = static_cast<int>(mv.cardIndex);
        out.toPile = static_cast<int>(mv.fromPile);
        out.valid = true;
        return out;
    }

    if (mv.fromPile >= piles.size()) return out;
    out.fromPile = static_cast<int>(mv.fromPile);
    out.cardIndex = static_cast<int>(mv.cardIndex);
    out.toPile = (mv.toPile < piles.size()) ? static_cast<int>(mv.toPile) : out.fromPile;
    out.valid = true;
    return out;
}

std::string AutoPlayController::buildAutoRuleNote(const SolitaireBoard& board, const SolverMove& mv) {
    const auto& def = board.activeGameDef();
    const auto& piles = board.piles();

    // 1. Game-authored tactical explanation hook (describe_move) takes top priority
    if (board.hasScriptDescribeMove()) {
        const char* actionStr = "action";
        switch (mv.action) {
            case SolverMove::Action::DrawStock:   actionStr = "stock"; break;
            case SolverMove::Action::ClickCard:   actionStr = "click"; break;
            case SolverMove::Action::MoveCards:   actionStr = "move";  break;
            case SolverMove::Action::PairPyramid: actionStr = "pair";  break;
            default: break;
        }
        std::string custom = board.describeScriptMove(actionStr, mv.fromPile, mv.toPile, mv.cardIndex);
        if (!custom.empty()) {
            return custom;
        }
    }

    auto stripDocLinks = [](std::string_view text) -> std::string {
        std::string out;
        out.reserve(text.size());
        for (size_t i = 0; i < text.size(); ++i) {
            if (i + 1 < text.size() && ((text[i] == '[' && text[i + 1] == '[') || (text[i] == ']' && text[i + 1] == ']'))) {
                ++i;
                continue;
            }
            out.push_back(text[i]);
        }
        return out;
    };

    auto describeCardByApi = [&](const Card& card) -> std::string {
        const auto& doc = board.docManifest();
        if (!card.tags.empty() && !doc.tags.empty()) {
            for (const auto& tdoc : doc.tags) {
                if (!tdoc.tag.empty() && card.hasTag(tdoc.tag) && !tdoc.description.empty()) {
                    const std::string title = tdoc.title.empty() ? tdoc.tag : tdoc.title;
                    return title + ": " + stripDocLinks(tdoc.description);
                }
            }
        }
        if (card.hasTag("weapon") || card.stats.count("durability") > 0) {
            return "Weapon: equip to block incoming damage.";
        }
        if (card.hasTag("potion") || card.stats.count("hp") > 0) {
            return "Potion: restores hit points when used.";
        }
        if (card.hasTag("monster") || card.stats.count("attack") > 0) {
            return "Monster: resolve combat using your weapon or barehanded.";
        }
        if (card.hasTag("key")) {
            return "Key card: clears matching locked cards on the board.";
        }
        if (card.hasTag("wild") || card.hasTag("torch")) {
            return "Wild card: matches any card or illuminates the board.";
        }
        if (card.hasTag("treasure") || card.hasTag("relic")) {
            return "Treasure: claim bonus points or rewards when cleared.";
        }
        if (card.hasTag("hazard") || card.hasTag("curse")) {
            return "Hazard: clear carefully to avoid penalties.";
        }
        return {};
    };

    auto describeZoneByDoc = [&](uint8_t pileIdx) -> std::string {
        if (const ZoneDoc* zd = board.docManifest().findZoneDoc(pileIdx); zd && !zd->description.empty()) {
            const std::string title = zd->title.empty() ? "Zone" : zd->title;
            return title + ": " + stripDocLinks(zd->description);
        }
        return {};
    };

    const bool isGolfStyle = board.isGolf() || def.family == "Golf" || def.family == "TriPeaks";

    if (mv.action == SolverMove::Action::DrawStock) {
        const ResolvedMovePiles rp = resolveVisualPiles(board, mv);
        const int stockIdx = rp.valid ? rp.fromPile : -1;
        if ((def.stockDealMode == "none" || def.stockDealMode == "custom") && board.hasScriptStockClick()) {
            if (stockIdx >= 0) {
                if (std::string zHint = describeZoneByDoc(static_cast<uint8_t>(stockIdx)); !zHint.empty()) {
                    return zHint;
                }
            }
        }
        if (stockIdx >= 0 && static_cast<size_t>(stockIdx) < piles.size() &&
            piles[static_cast<size_t>(stockIdx)].type == PileType::Stock &&
            piles[static_cast<size_t>(stockIdx)].cards.empty()) {
            return std::string(tr("wt.stock.recycle", "Recycle: turn the waste pile back into the stock."));
        }
        if (def.stockDealMode == "deal_to_all_columns" || board.isSpider()) {
            return std::string(tr("wt.stock.deal_all", "Stock deal: deal one card onto every tableau column."));
        }
        if (def.stockDealMode == "waste_draw_3" || board.variant() == GameVariant::KlondikeDraw3) {
            return std::string(tr("wt.stock.draw_3", "Stock: turn 3 cards to the waste; only the top card is playable."));
        }
        if (def.stockDealMode == "deal_to_foundation" || board.isGolf()) {
            return std::string(tr("wt.stock.golf", "Stock: flip a fresh base card to continue your chain."));
        }
        return std::string(tr("wt.stock.draw_1", "Stock: turn the next card onto the waste pile."));
    }

    if (mv.action == SolverMove::Action::PairPyramid) {
        if (def.mechanic == "pairing" || def.family == "Mahjong") {
            return std::string(tr("wt.pair.equal", "Pair match: two exposed cards of equal rank clear together."));
        }
        if (board.isPyramidGame()) {
            return std::string(tr("wt.pair.pyramid", "Pyramid pair: two exposed cards whose ranks total 13 clear together."));
        }
        if (std::string zHint = describeZoneByDoc(mv.fromPile); !zHint.empty()) {
            return zHint;
        }
        return std::string(tr("wt.pair.generic", "Match: clear compatible cards together."));
    }

    if (mv.fromPile >= piles.size()) return {};
    const Pile& sp = piles[mv.fromPile];
    if (sp.cards.empty()) return {};
    const size_t cardIdx = std::min<size_t>(mv.cardIndex, sp.cards.size() - 1);
    const Card& lead = sp.cards[cardIdx];
    const size_t movingCount = sp.cards.size() - cardIdx;

    if (mv.action == SolverMove::Action::ClickCard) {
        if (board.isPyramidGame() && lead.rank == Rank::King) {
            return std::string(tr("wt.pyramid.king", "Pyramid King: an exposed King equals 13 and clears on its own."));
        }
        if (isGolfStyle) {
            if (def.wrapRanks) {
                return std::string(tr("wt.golf.wrap", "Clear: play any exposed card 1 rank higher or lower (K wraps to A)."));
            }
            if (def.kingDeadEnd) {
                return std::string(tr("wt.golf.king_stop", "Clear: play 1 rank higher or lower; Kings end a chain."));
            }
            return std::string(tr("wt.golf.basic", "Clear: play any exposed card 1 rank higher or lower."));
        }
        if (std::string apiHint = describeCardByApi(lead); !apiHint.empty()) {
            return apiHint;
        }
        if (std::string zHint = describeZoneByDoc(mv.fromPile); !zHint.empty()) {
            return zHint;
        }
        return {};
    }

    if (mv.action != SolverMove::Action::MoveCards || mv.toPile >= piles.size() || mv.fromPile == mv.toPile) {
        return {};
    }
    const Pile& dp = piles[mv.toPile];

    if (dp.type == PileType::Foundation) {
        if (def.foundationMode == "completed_run" || board.isSpider()) {
            return std::string(tr("wt.found.spider", "Foundation: completed King-to-Ace same-suit runs sweep off the board."));
        }
        if (isGolfStyle) {
            if (def.wrapRanks) {
                return std::string(tr("wt.golf.wrap", "Clear: play any exposed card 1 rank higher or lower (K wraps to A)."));
            }
            if (def.kingDeadEnd) {
                return std::string(tr("wt.golf.king_stop", "Clear: play 1 rank higher or lower; Kings end a chain."));
            }
            return std::string(tr("wt.golf.basic", "Clear: play any exposed card 1 rank higher or lower."));
        }
        if (def.foundationMode == "none" || def.foundationMode == "custom") {
            if (std::string dHint = describeZoneByDoc(mv.toPile); !dHint.empty()) {
                return dHint;
            }
            if (std::string zHint = describeZoneByDoc(mv.fromPile); !zHint.empty()) {
                return zHint;
            }
        }
        if (dp.cards.empty()) {
            if (def.foundationMode == "canfield_wrap") {
                return std::string(tr("wt.found.canfield_start", "Foundation: start with the base rank and build up by suit (wrapping K to A)."));
            }
            if (def.foundationMode == "rank_up" && lead.rank == Rank::Ace) {
                return std::string(tr("wt.found.rank_up_start", "Foundation: start with an Ace, then build up in rank regardless of suit."));
            }
            if (lead.rank == Rank::Ace) {
                return std::string(tr("wt.found.ace_start", "Foundation: start with an Ace, then build up by suit to King."));
            }
            return std::string(tr("wt.found.start", "Foundation: start a new foundation stack and build upward."));
        }
        const Card& target = dp.cards.back();
        const int leadR = static_cast<int>(lead.rank);
        const int targetR = static_cast<int>(target.rank);
        const bool sameSuit = (lead.suit == target.suit);
        const bool up1 = (leadR == targetR + 1);
        const bool up1Wrap = up1 || (target.rank == Rank::King && lead.rank == Rank::Ace);
        const bool down1 = (leadR == targetR - 1);
        if (def.foundationMode == "canfield_wrap" && sameSuit && up1Wrap) {
            return std::string(tr("wt.found.canfield_up", "Foundation: build up by suit, wrapping from King back to Ace."));
        }
        if (def.foundationMode == "rank_up" && up1) {
            return std::string(tr("wt.found.rank_up", "Foundation: build up in rank regardless of suit."));
        }
        if (sameSuit && up1) {
            return std::string(tr("wt.found.suit_up", "Foundation: build up in the same suit (next higher rank)."));
        }
        if (std::string dHint = describeZoneByDoc(mv.toPile); !dHint.empty()) {
            return dHint;
        }
        if (sameSuit && down1) {
            return std::string(tr("wt.found.suit_down", "Foundation: build down in the same suit (next lower rank)."));
        }
        if (up1) {
            return std::string(tr("wt.found.up", "Foundation: build up in rank."));
        }
        if (down1) {
            return std::string(tr("wt.found.down", "Foundation: build down in rank."));
        }
        return std::string(tr("wt.found.generic", "Foundation: play onto a matching foundation pile."));
    }

    if (dp.type == PileType::FreeCell) {
        return std::string(tr("wt.freecell", "FreeCell: park a single card temporarily to uncover buried cards."));
    }

    if (dp.type == PileType::Tableau) {
        if (dp.cards.empty()) {
            const bool kingOnly = (def.emptyTableau == "king") ||
                (def.emptyTableau.empty() &&
                 (board.variant() == GameVariant::KlondikeDraw1 ||
                  board.variant() == GameVariant::KlondikeDraw3));
            if (kingOnly && lead.rank == Rank::King) {
                return std::string(tr("wt.tab.empty_king", "Empty tableau: only Kings (or a run led by a King) may fill an open column."));
            }
            if (def.emptyTableau == "custom" || (kingOnly && lead.rank != Rank::King)) {
                if (std::string zHint = describeZoneByDoc(mv.toPile); !zHint.empty()) {
                    return zHint;
                }
            }
            if (movingCount > 1) {
                if (def.moveGroup == "any_face_up") {
                    return "Empty tableau: any face-up card and the stack atop it may move into an open column.";
                }
                const Card& nextCard = sp.cards[cardIdx + 1];
                const bool runDown1 = (static_cast<int>(nextCard.rank) == static_cast<int>(lead.rank) - 1);
                const bool runSameSuit = (nextCard.suit == lead.suit);
                const bool leadRed = (lead.suit == Suit::Hearts || lead.suit == Suit::Diamonds);
                const bool nextRed = (nextCard.suit == Suit::Hearts || nextCard.suit == Suit::Diamonds);
                const bool runAltColor = (leadRed != nextRed);
                if ((def.tableauBuild == "same_suit" || board.isSpider()) && runDown1 && runSameSuit) {
                    return "Empty tableau: any same-suit descending run may move into an open column.";
                }
                if ((def.tableauBuild == "alt_color" ||
                     (def.tableauBuild.empty() &&
                      (board.variant() == GameVariant::KlondikeDraw1 ||
                       board.variant() == GameVariant::KlondikeDraw3 ||
                       board.variant() == GameVariant::FreeCell))) &&
                    runDown1 && runAltColor) {
                    return "Empty tableau: any alternating-color descending run may move into an open column.";
                }
                if (def.tableauBuild == "same_color" && runDown1 && !runAltColor) {
                    return "Empty tableau: any same-color descending run may move into an open column.";
                }
                if (def.tableauBuild == "any_suit" && runDown1) {
                    return "Empty tableau: any descending run may move into an open column.";
                }
                return "Empty tableau: a playable stack may move into an open column.";
            }
            return "Empty tableau: any playable card may fill an open column.";
        }

        if (movingCount > 1) {
            if (def.moveGroup == "any_face_up") {
                return "Yukon move: any face-up card and all cards atop it can move together.";
            }
            if (board.isSpider()) {
                return "Spider run: same-suit descending sequences can be dragged together.";
            }
            if (board.variant() == GameVariant::FreeCell) {
                return "Supermove: open FreeCells and columns let you move multi-card runs at once.";
            }
        }

        const Card& target = dp.cards.back();
        const int leadR = static_cast<int>(lead.rank);
        const int targetR = static_cast<int>(target.rank);
        const bool sameSuit = (lead.suit == target.suit);
        const bool leadRed = (lead.suit == Suit::Hearts || lead.suit == Suit::Diamonds);
        const bool targetRed = (target.suit == Suit::Hearts || target.suit == Suit::Diamonds);
        const bool altColor = (leadRed != targetRed);
        const bool sameColor = (leadRed == targetRed);
        const bool down1 = (leadR == targetR - 1);
        const bool up1 = (leadR == targetR + 1);
        const bool down1Wrap = down1 || (def.wrapRanks && target.rank == Rank::Ace && lead.rank == Rank::King);
        const bool up1Wrap = up1 || (def.wrapRanks && target.rank == Rank::King && lead.rank == Rank::Ace);

        if ((def.tableauBuild == "alt_color" ||
             (def.tableauBuild.empty() &&
              (board.variant() == GameVariant::KlondikeDraw1 ||
               board.variant() == GameVariant::KlondikeDraw3 ||
               board.variant() == GameVariant::FreeCell))) &&
            down1Wrap && altColor) {
            return "Tableau: build down in descending rank with alternating colors.";
        }
        if (def.tableauBuild == "same_suit" && down1Wrap && sameSuit) {
            return "Tableau: build down in descending rank of the same suit.";
        }
        if (def.tableauBuild == "same_color" && down1Wrap && sameColor) {
            return "Tableau: build down in descending rank of the same color.";
        }
        if ((def.tableauBuild == "any_suit" || board.isSpider()) && down1Wrap) {
            if (board.isSpider()) {
                return "Spider: any suit stacks down by rank, but only same-suit runs move together.";
            }
            return "Tableau: build down in descending rank regardless of suit.";
        }
        if ((def.tableauBuild == "up_or_down" || def.tableauBuild == "any_suit_up_or_down") &&
            (down1Wrap || up1Wrap)) {
            return def.wrapRanks
                ? "Tableau: build up or down by 1 rank regardless of suit (K wraps to A)."
                : "Tableau: build up or down by 1 rank regardless of suit.";
        }
        if (def.tableauBuild == "same_suit_up_or_down" && sameSuit && (down1Wrap || up1Wrap)) {
            return def.wrapRanks
                ? "Tableau: build up or down by 1 rank in the same suit (K wraps to A)."
                : "Tableau: build up or down by 1 rank in the same suit.";
        }
        if (def.tableauBuild == "same_suit_up" && sameSuit && up1Wrap) {
            return "Tableau: build up in ascending rank of the same suit.";
        }
        if (def.tableauBuild == "up" && up1Wrap) {
            return "Tableau: build up in ascending rank.";
        }
        if (std::string zHint = describeZoneByDoc(mv.toPile); !zHint.empty()) {
            return zHint;
        }
        if (down1) {
            if (sameSuit) return "Tableau: build down in descending rank of the same suit.";
            if (altColor) return "Tableau: build down in descending rank with alternating colors.";
            return "Tableau: build down in descending rank.";
        }
        if (up1) {
            if (sameSuit) return "Tableau: build up in ascending rank of the same suit.";
            if (altColor) return "Tableau: build up in ascending rank with alternating colors.";
            return "Tableau: build up in ascending rank.";
        }
        if (leadR < targetR) {
            return "Tableau: place a lower-ranked card onto a higher-ranked card.";
        }
        if (leadR > targetR) {
            return "Tableau: place a higher-ranked card onto a lower-ranked card.";
        }
        return "Tableau: stack onto a matching column card.";
    }

    return {};
}

void AutoPlayController::appendReferencedZoneHighlights(
    const SolitaireBoard& board,
    std::string_view text,
    std::vector<ReplayHighlight>& out
) {
    if (text.empty() || out.size() >= ReplayTrack::kMaxHighlightsPerNote) return;

    const auto& piles = board.piles();
    if (piles.empty()) return;

    // Lowercase copy with non-alnum collapsed to single spaces for clean whole-word matching
    std::string norm;
    norm.reserve(text.size() + 2);
    norm.push_back(' ');
    bool lastSpace = true;
    for (unsigned char c : text) {
        if (std::isalnum(c)) {
            norm.push_back(static_cast<char>(std::tolower(c)));
            lastSpace = false;
        } else if (!lastSpace) {
            norm.push_back(' ');
            lastSpace = true;
        }
    }
    if (!lastSpace) norm.push_back(' ');

    auto findTermPos = [&](std::string_view term) -> size_t {
        if (term.empty()) return std::string::npos;
        std::string needle;
        needle.reserve(term.size() + 2);
        needle.push_back(' ');
        needle.append(term);
        needle.push_back(' ');
        return norm.find(needle);
    };

    auto findFirstPileOfType = [&](PileType pt) -> int {
        for (size_t i = 0; i < piles.size(); ++i) {
            if (piles[i].type == pt) return static_cast<int>(i);
        }
        return -1;
    };

    struct Candidate {
        size_t pos;
        ReplayHighlight hl;
        int dedupKey; // >=0: PileType, <0: -(zoneIndex + 1)
    };
    std::vector<Candidate> candidates;

    // 1. Check standard solitaire zone sections (Stock, Waste, Foundation, Tableau, FreeCell)
    struct StandardZoneRule {
        PileType type;
        const char* terms[6];
    };
    static constexpr StandardZoneRule kStdRules[] = {
        {PileType::Stock,      {"stock", "talon", "draw pile", nullptr, nullptr, nullptr}},
        {PileType::Waste,      {"waste", "discard", "discard pile", nullptr, nullptr, nullptr}},
        {PileType::Foundation, {"foundation", "foundations", "home", nullptr, nullptr, nullptr}},
        {PileType::Tableau,    {"tableau", "tableaus", "tableaux", "column", "columns", "cascade"}},
        {PileType::FreeCell,   {"free cell", "free cells", "freecell", "freecells", "cell", "reserve"}},
    };

    for (const auto& rule : kStdRules) {
        const int pileIdx = findFirstPileOfType(rule.type);
        if (pileIdx < 0) continue;
        size_t bestPos = std::string::npos;
        for (const char* t : rule.terms) {
            if (!t) break;
            const size_t p = findTermPos(t);
            if (p != std::string::npos && p < bestPos) bestPos = p;
        }
        if (bestPos != std::string::npos) {
            ReplayHighlight hl{};
            hl.kind = HighlightKind::ZoneGroup;
            hl.pileIdx = static_cast<uint8_t>(std::min(pileIdx, 255));
            hl.count = 1;
            candidates.push_back(Candidate{bestPos, hl, static_cast<int>(rule.type)});
        }
    }

    // 2. Check game-authored docManifest().zones by title (e.g. "Reserve", "Pyramid", "Market")
    const auto& docZones = board.docManifest().zones;
    for (const auto& zd : docZones) {
        if (zd.title.empty() || zd.zoneIndex >= piles.size()) continue;
        std::string zTitle;
        zTitle.reserve(zd.title.size());
        bool zLastSp = true;
        for (unsigned char c : zd.title) {
            if (std::isalnum(c)) {
                zTitle.push_back(static_cast<char>(std::tolower(c)));
                zLastSp = false;
            } else if (!zLastSp) {
                zTitle.push_back(' ');
                zLastSp = true;
            }
        }
        while (!zTitle.empty() && zTitle.back() == ' ') zTitle.pop_back();
        if (zTitle.size() < 3) continue;

        const size_t pos = findTermPos(zTitle);
        if (pos == std::string::npos) continue;

        // Skip if already matched by PileType when there's only one doc zone of that type
        const int ptKey = static_cast<int>(piles[zd.zoneIndex].type);
        bool alreadyCoveredByType = false;
        for (const auto& c : candidates) {
            if (c.dedupKey == ptKey) {
                alreadyCoveredByType = true;
                break;
            }
        }
        if (alreadyCoveredByType) continue;

        ReplayHighlight hl{};
        if (zd.zoneIndices.size() > 1) {
            bool contiguous = true;
            for (size_t i = 1; i < zd.zoneIndices.size(); ++i) {
                if (zd.zoneIndices[i] != zd.zoneIndices[i - 1] + 1) {
                    contiguous = false;
                    break;
                }
            }
            if (contiguous) {
                hl.kind = HighlightKind::PileSpan;
                hl.pileIdx = zd.zoneIndices.front();
                hl.count = static_cast<uint8_t>(std::min<size_t>(zd.zoneIndices.size(), 255));
            } else {
                hl.kind = HighlightKind::ZoneGroup;
                hl.pileIdx = zd.zoneIndex;
                hl.count = 1;
            }
        } else {
            hl.kind = HighlightKind::ZoneGroup;
            hl.pileIdx = zd.zoneIndex;
            hl.count = 1;
        }
        candidates.push_back(Candidate{pos, hl, -(static_cast<int>(zd.zoneIndex) + 1)});
    }

    if (candidates.empty()) return;

    // Order by first mention in the hint text so Primary (gold) highlights the first section
    // and Accent (teal) highlights the second section.
    std::sort(candidates.begin(), candidates.end(),
              [](const Candidate& a, const Candidate& b) { return a.pos < b.pos; });

    size_t added = 0;
    for (auto& cand : candidates) {
        if (out.size() >= ReplayTrack::kMaxHighlightsPerNote || added >= 3) break;
        bool dup = false;
        for (const auto& existing : out) {
            if (existing.kind == cand.hl.kind && existing.pileIdx == cand.hl.pileIdx &&
                existing.count == cand.hl.count) {
                dup = true;
                break;
            }
        }
        if (dup) continue;
        cand.hl.style = ((out.size() % 2) == 0) ? HighlightStyle::Primary : HighlightStyle::Accent;
        out.push_back(cand.hl);
        ++added;
    }
}

void AutoPlayController::evaluateAutoRuleNoteForCurrentMove(const SolitaireBoard& board) {
    activeRuleNoteMoveIdx_ = currentMoveIdx_;
    activeRuleNoteText_.clear();
    activeAutoHighlights_.clear();
    activeRuleNoteAge_ = 0.0f;
    hintHoldDuration_ = 0.0f;
    hintHoldElapsed_ = 0.0f;
    hintHoldSpeechExtra_ = 0.0f;

    if (isHistoryMode() || !nudgeText_.empty()) {
        return;
    }
    const ReplayNote* authored = activeNote();
    if (authored != nullptr && !authored->text.empty()) {
        return;
    }

    if (isLiveDemoMode_ && !liveDemoHighlights_.empty()) {
        activeAutoHighlights_ = liveDemoHighlights_;
    }

    std::string candidate;
    std::string conceptKey;
    if (isLiveDemoMode_ && !liveDemoRuleNote_.empty()) {
        candidate = liveDemoRuleNote_;
        if (!liveDemoRuleConcept_.empty()) {
            conceptKey = "concept:" + liveDemoRuleConcept_;
        }
    } else if (const SolverMove* mv = peekCurrentOrNextMove()) {
        candidate = buildAutoRuleNote(board, *mv);
    }
    if (candidate.empty()) {
        return;
    }

    const std::string key = !conceptKey.empty() ? conceptKey : normalizeRuleNoteKey(candidate);
    if (key.empty() || !seenAutoRuleNotes_.insert(key).second) {
        return;
    }

    activeRuleNoteText_ = std::move(candidate);
    if (activeAutoHighlights_.empty()) {
        appendReferencedZoneHighlights(board, activeRuleNoteText_, activeAutoHighlights_);
    }
    const float baseHold = std::clamp(1.40f + 0.024f * static_cast<float>(activeRuleNoteText_.size()), 2.0f, 3.6f);
    float speedScale = 1.0f;
    if (speed_ == AutoPlaySpeed::Fast) {
        speedScale = 0.85f;
    } else if (speed_ == AutoPlaySpeed::Hyper) {
        speedScale = 0.70f;
    }
    hintHoldDuration_ = baseHold * speedScale;
}

const ReplayNote* AutoPlayController::activeNote() const noexcept {
    if (!isReplayMode_) return nullptr;
    if (state_ != AutoPlayState::Playing && state_ != AutoPlayState::Paused &&
        state_ != AutoPlayState::WaitingForMove && state_ != AutoPlayState::Completed) {
        return nullptr;
    }
    auto it = replayNotes_.find(currentMoveIdx_);
    return (it != replayNotes_.end()) ? &it->second : nullptr;
}

void AutoPlayController::toggleGuidedMode() noexcept {
    if (!isReplayMode_) return;
    guidedMode_ = !guidedMode_;
    mode_ = guidedMode_ ? TransportMode::GuidedTutorial : TransportMode::Replay;
    nudgeText_.clear();
    nudgeTimer_ = 0.0f;
    if (guidedMode_ && (state_ == AutoPlayState::Playing || state_ == AutoPlayState::Paused) &&
        currentMoveIdx_ < moves_.size()) {
        state_ = AutoPlayState::WaitingForMove;
    } else if (!guidedMode_ && state_ == AutoPlayState::WaitingForMove) {
        state_ = AutoPlayState::Paused;
    }
}

bool AutoPlayController::onPlayerMove(
    const SolverMove& performedMove,
    SolitaireBoard& board,
    AudioFoleyEngine* foley
) {
    if (mode_ == TransportMode::History) {
        // Seamless branching: player made a manual move from a paused history point,
        // so commit to the new branch and dismiss the history transport bar.
        stop();
        return true;
    }
    if (state_ == AutoPlayState::Branched) {
        ++branchExtraMoves_;
        return true;
    }
    if (state_ != AutoPlayState::WaitingForMove || currentMoveIdx_ >= moves_.size()) {
        return false;
    }

    const auto& expected = moves_[currentMoveIdx_];
    bool matched = false;
    if (expected.action == SolverMove::Action::DrawStock) {
        matched = (performedMove.action == SolverMove::Action::DrawStock);
    } else if (expected.action == SolverMove::Action::PairPyramid) {
        matched = (performedMove.action == SolverMove::Action::PairPyramid) &&
                  ((performedMove.fromPile == expected.fromPile && performedMove.secondFromPile == expected.secondFromPile) ||
                   (performedMove.fromPile == expected.secondFromPile && performedMove.secondFromPile == expected.fromPile));
    } else if (expected.action == SolverMove::Action::ClickCard) {
        matched = (performedMove.fromPile == expected.fromPile && performedMove.cardIndex == expected.cardIndex);
    } else if (expected.action == SolverMove::Action::CardAction) {
        matched = (performedMove.action == SolverMove::Action::CardAction && performedMove.actionId == expected.actionId);
    } else {
        matched = (performedMove.action == SolverMove::Action::MoveCards &&
                   performedMove.fromPile == expected.fromPile &&
                   performedMove.toPile == expected.toPile &&
                   performedMove.cardIndex == expected.cardIndex);
    }

    if (matched) {
        ++currentMoveIdx_;
        pausedForNoteIdx_ = static_cast<size_t>(-1);
        nudgeText_.clear();
        nudgeTimer_ = 0.0f;
        moveTimer_ = 0.0f;
        resetAutoRuleNoteSession(false);

        if (currentMoveIdx_ >= moves_.size() || board.isVictory()) {
            state_ = AutoPlayState::Completed;
            if (foley && board.isVictory()) {
                triggerFoley(foley, AutoPlaySound::FoundationChime, 0.9f);
            }
            return true;
        }

        if (moves_[currentMoveIdx_].notation.empty()) {
            moves_[currentMoveIdx_].notation = buildMoveNotation(board, moves_[currentMoveIdx_]);
        }

        const ReplayNote* nextNote = activeNote();
        if (guidedMode_ || (nextNote && (nextNote->flags & ReplayNote_GuidedStep) != 0)) {
            state_ = AutoPlayState::WaitingForMove;
        } else if (nextNote && (nextNote->flags & ReplayNote_PauseBeforeMove) != 0) {
            pausedForNoteIdx_ = currentMoveIdx_;
            state_ = AutoPlayState::Paused;
        } else {
            state_ = AutoPlayState::Playing;
        }
        return true;
    }

    // Off-script move during a guided step: either strict snap-back or soft-branch
    const ReplayNote* note = activeNote();
    const bool strict = (note != nullptr) && ((note->flags & ReplayNote_StrictStep) != 0);
    if (strict) {
        board.undo();
        std::string desc = expected.notation.empty() ? buildMoveNotation(board, expected) : expected.notation;
        nudgeText_ = "Try " + desc + " (or click Stop for Free Play)";
        nudgeTimer_ = 3.5f;
        if (foley) {
            triggerFoley(foley, AutoPlaySound::WoodClick, 0.75f);
        }
        return false;
    }

    // Soft branch: let the player explore freely with 1-click Rewind to Lesson
    branchMoveIdx_ = currentMoveIdx_;
    branchExtraMoves_ = 1;
    state_ = AutoPlayState::Branched;
    nudgeText_.clear();
    nudgeTimer_ = 0.0f;
    return true;
}

bool AutoPlayController::rewindToBranch(SolitaireBoard& board, AudioFoleyEngine* foley) {
    if (state_ != AutoPlayState::Branched) return false;
    while (branchExtraMoves_ > 0) {
        if (!board.undo()) break;
        --branchExtraMoves_;
    }
    currentMoveIdx_ = branchMoveIdx_;
    state_ = AutoPlayState::WaitingForMove;
    nudgeText_.clear();
    nudgeTimer_ = 0.0f;
    moveTimer_ = 0.0f;
    if (foley) {
        triggerFoley(foley, AutoPlaySound::Flip, 0.8f);
    }
    return true;
}

void AutoPlayController::togglePlayPause(SolitaireBoard* board) {
    if (state_ == AutoPlayState::Playing) {
        pause();
    } else if (state_ == AutoPlayState::Paused || state_ == AutoPlayState::WaitingForMove ||
               state_ == AutoPlayState::Completed) {
        play(board);
    }
}

void AutoPlayController::play(SolitaireBoard* board) {
    if (state_ == AutoPlayState::Paused || state_ == AutoPlayState::WaitingForMove ||
        state_ == AutoPlayState::Completed) {
        if (currentMoveIdx_ >= moves_.size()) {
            if (board && !moves_.empty()) {
                restart(*board, nullptr);
            } else {
                currentMoveIdx_ = 0;
            }
        }
        pausedForNoteIdx_ = currentMoveIdx_;
        state_ = AutoPlayState::Playing;
        moveTimer_ = 0.0f;
    }
}

void AutoPlayController::pause() {
    if (state_ == AutoPlayState::Playing) {
        state_ = AutoPlayState::Paused;
    }
}

void AutoPlayController::refreshLiveDemoPreview(const SolitaireBoard& board) {
    hasLiveDemoPreview_ = false;
    liveDemoRuleNote_.clear();
    liveDemoRuleConcept_.clear();
    liveDemoHighlights_.clear();
    if (!isLiveDemoMode_ || board.isVictory() || board.gameStatus() == GameStatus::Defeat) {
        return;
    }
    TurnTransaction tx;
    std::string note;
    std::string conceptId;
    std::string highlightsStr;
    if (!board.peekDemoStepTransaction(tx, note, &conceptId, &highlightsStr)) {
        return;
    }

    liveDemoHighlights_ = WalkthroughBuilder::parseHighlights(highlightsStr);

    const auto& def = board.activeGameDef();
    const auto& piles = board.piles();
    const bool isPairGame = board.isPyramidGame() || def.mechanic == "pairing" || def.family == "Mahjong";
    std::vector<BoardOp> moveOps;
    bool hasFlip = false;
    BoardOp flipOp{};
    bool hasTag = false;
    BoardOp tagOp{};
    std::string changedStatKey;
    for (const auto& op : tx.ops) {
        if (op.type == BoardOpType::MoveCards) {
            moveOps.push_back(op);
        } else if (op.type == BoardOpType::FlipCard && !hasFlip) {
            hasFlip = true;
            flipOp = op;
        } else if (op.type == BoardOpType::AddCardTag && !hasTag) {
            hasTag = true;
            tagOp = op;
        } else if (op.type == BoardOpType::SetGlobalStat && changedStatKey.empty() && op.prevInt != op.nextInt) {
            if (board.docManifest().findStatDoc(op.key) != nullptr) {
                changedStatKey = op.key;
            }
        }
    }

    SolverMove mv{};
    bool valid = false;
    if (isPairGame && moveOps.size() >= 2 && moveOps[0].toPile == moveOps[1].toPile &&
        moveOps[0].fromPile != moveOps[1].fromPile) {
        // Pair-clearing move: spotlight & trail connect the two paired cards directly on the felt
        mv.action = SolverMove::Action::PairPyramid;
        mv.fromPile = moveOps[0].fromPile;
        mv.cardIndex = static_cast<uint8_t>(std::min<uint32_t>(moveOps[0].cardIdx, 255u));
        mv.secondFromPile = moveOps[1].fromPile;
        mv.toPile = moveOps[1].fromPile;
        valid = true;
    } else if (!moveOps.empty()) {
        const auto& op = moveOps[0];
        const bool fromStock = (op.fromPile < piles.size() && piles[op.fromPile].type == PileType::Stock);
        mv.action = fromStock ? SolverMove::Action::DrawStock : SolverMove::Action::MoveCards;
        mv.fromPile = op.fromPile;
        mv.toPile = op.toPile;
        mv.cardIndex = static_cast<uint8_t>(std::min<uint32_t>(op.cardIdx, 255u));
        valid = true;
    } else if (hasTag) {
        mv.action = SolverMove::Action::ClickCard;
        mv.fromPile = tagOp.fromPile;
        mv.toPile = tagOp.fromPile;
        mv.cardIndex = static_cast<uint8_t>(std::min<uint32_t>(tagOp.cardIdx, 255u));
        valid = true;
    } else if (hasFlip) {
        mv.action = SolverMove::Action::ClickCard;
        mv.fromPile = flipOp.fromPile;
        mv.toPile = flipOp.fromPile;
        mv.cardIndex = static_cast<uint8_t>(std::min<uint32_t>(flipOp.cardIdx, 255u));
        valid = true;
    } else if (!liveDemoHighlights_.empty()) {
        mv.action = SolverMove::Action::ClickCard;
        mv.fromPile = liveDemoHighlights_.front().pileIdx;
        mv.toPile = liveDemoHighlights_.front().pileIdx;
        mv.cardIndex = liveDemoHighlights_.front().startCard;
        valid = true;
    }

    // Auto-synthesize a doc-driven fallback note if the script didn't provide one
    if (note.empty() && !changedStatKey.empty()) {
        if (const StatDoc* sd = board.docManifest().findStatDoc(changedStatKey); sd && !sd->description.empty()) {
            const std::string title = sd->title.empty() ? sd->key : sd->title;
            note = title + ": " + sd->description;
        }
    }

    if (valid || !note.empty()) {
        mv.notation = valid ? buildMoveNotation(board, mv) : "";
        liveDemoPreviewMove_ = std::move(mv);
        liveDemoRuleNote_ = std::move(note);
        liveDemoRuleConcept_ = std::move(conceptId);
        hasLiveDemoPreview_ = true;
    }
}

void AutoPlayController::refreshAutoFinishPreview(const SolitaireBoard& board) {
    hasAutoFinishPreview_ = false;
    SolitaireBoard::AutoMoveCandidate cand{};
    if (board.findNextAutoMove(cand)) {
        SolverMove mv{};
        if (cand.kind == SolitaireBoard::AutoMoveCandidate::Kind::MoveCards) {
            mv.action = SolverMove::Action::MoveCards;
            mv.fromPile = cand.fromPile;
            mv.cardIndex = static_cast<uint8_t>(std::min<size_t>(cand.cardIdx, 255u));
            mv.toPile = cand.toPile;
            mv.notation = buildMoveNotation(board, mv);
        } else {
            mv.action = SolverMove::Action::ClickCard;
            mv.fromPile = cand.fromPile;
            mv.cardIndex = static_cast<uint8_t>(std::min<size_t>(cand.cardIdx, 255u));
            mv.toPile = cand.fromPile;
            mv.notation = (cand.kind == SolitaireBoard::AutoMoveCandidate::Kind::SpiderCollect)
                ? "Collect Run"
                : buildMoveNotation(board, mv);
        }
        autoFinishPreviewMove_ = std::move(mv);
        hasAutoFinishPreview_ = true;
    }
}

bool AutoPlayController::stepForward(SolitaireBoard& board, AudioFoleyEngine* foley) {
    if (mode_ == TransportMode::AutoFinish) {
        if (board.isInputLocked() || board.hasPendingFoundationSweep()) {
            return true;
        }
        if (board.isVictory()) {
            state_ = AutoPlayState::Completed;
            hasAutoFinishPreview_ = false;
            return false;
        }
        SolitaireBoard::AutoMoveCandidate cand{};
        if (!board.findNextAutoMove(cand)) {
            state_ = AutoPlayState::Completed;
            hasAutoFinishPreview_ = false;
            return false;
        }
        bool ok = false;
        uint8_t panPile = cand.fromPile;
        if (cand.kind == SolitaireBoard::AutoMoveCandidate::Kind::SpiderCollect) {
            ok = board.collectCompletedSpiderRuns();
        } else if (cand.kind == SolitaireBoard::AutoMoveCandidate::Kind::MoveCards) {
            ok = board.executeMove(cand.fromPile, cand.cardIdx, cand.toPile, true);
            panPile = cand.toPile;
        } else if (cand.kind == SolitaireBoard::AutoMoveCandidate::Kind::ClickCard) {
            ok = board.smartMove(cand.fromPile, cand.cardIdx);
        }
        if (ok) {
            ++currentMoveIdx_;
            resetAutoRuleNoteSession(false);
            if (foley) {
                float pan = 0.0f;
                if (static_cast<size_t>(panPile) < board.piles().size() && board.cardWidth() > 0.0f) {
                    const auto& dstPile = board.piles()[static_cast<size_t>(panPile)];
                    float boardW = std::max(600.0f, board.cardWidth() * 10.0f);
                    pan = std::clamp((dstPile.x + board.cardWidth() * 0.5f) / boardW * 2.0f - 1.0f, -0.75f, 0.75f);
                }
                triggerFoley(foley, AutoPlaySound::Deal, 0.72f, pan);
            }
            if (board.isVictory()) {
                state_ = AutoPlayState::Completed;
                hasAutoFinishPreview_ = false;
                if (foley) {
                    triggerFoley(foley, AutoPlaySound::FoundationChime, 0.9f);
                }
            } else {
                refreshAutoFinishPreview(board);
                if (!hasAutoFinishPreview_) {
                    state_ = AutoPlayState::Completed;
                }
            }
            return true;
        }
        state_ = AutoPlayState::Completed;
        hasAutoFinishPreview_ = false;
        return false;
    }
    if (isLiveDemoMode_) {
        if (board.isInputLocked()) {
            return true;
        }
        if (board.isVictory() || board.gameStatus() == GameStatus::Defeat) {
            state_ = AutoPlayState::Completed;
            hasLiveDemoPreview_ = false;
            liveDemoRuleNote_.clear();
            liveDemoRuleConcept_.clear();
            liveDemoHighlights_.clear();
            return false;
        }
        if (board.executeDemoStep()) {
            ++currentMoveIdx_;
            resetAutoRuleNoteSession(false);
            if (foley) {
                triggerFoley(foley, AutoPlaySound::Deal, 0.78f, 0.0f);
            }
            if (board.isVictory() || board.gameStatus() == GameStatus::Defeat) {
                state_ = AutoPlayState::Completed;
                hasLiveDemoPreview_ = false;
                liveDemoRuleNote_.clear();
                liveDemoRuleConcept_.clear();
                liveDemoHighlights_.clear();
                if (foley && board.isVictory()) {
                    triggerFoley(foley, AutoPlaySound::FoundationChime, 0.9f);
                }
            } else {
                refreshLiveDemoPreview(board);
            }
            return true;
        }
        state_ = AutoPlayState::Completed;
        hasLiveDemoPreview_ = false;
        liveDemoRuleNote_.clear();
        liveDemoRuleConcept_.clear();
        liveDemoHighlights_.clear();
        return false;
    }

    if (currentMoveIdx_ >= moves_.size()) {
        state_ = AutoPlayState::Completed;
        return false;
    }

    if (mode_ == TransportMode::History) {
        if (board.redo()) {
            ++currentMoveIdx_;
            nudgeText_.clear();
            nudgeTimer_ = 0.0f;
            if (foley) {
                triggerFoley(foley, AutoPlaySound::Deal, 0.74f);
            }
            if (currentMoveIdx_ >= moves_.size()) {
                state_ = (state_ == AutoPlayState::Playing) ? AutoPlayState::Completed : AutoPlayState::Paused;
            }
            return true;
        }
        return false;
    }

    const auto& m = moves_[currentMoveIdx_];
    bool ok = false;

    if (m.action == SolverMove::Action::DrawStock) {
        ok = board.drawFromStock();
    } else if (m.action == SolverMove::Action::PairPyramid) {
        ok = board.executePyramidPair(m.fromPile, m.secondFromPile, m.toPile);
    } else if (m.action == SolverMove::Action::ClickCard) {
        ok = board.smartMove(m.fromPile, m.cardIndex);
    } else if (m.action == SolverMove::Action::CardAction) {
        ok = board.invokeCardAction(m.actionId);
    } else if (m.action == SolverMove::Action::ReplayTransaction) {
        auto it = historyTransactions_.find(currentMoveIdx_);
        if (it != historyTransactions_.end()) {
            ok = board.applyTransaction(it->second);
        }
    } else {
        ok = board.executeMove(m.fromPile, m.cardIndex, m.toPile, true);
    }

    if (ok) {
        ++currentMoveIdx_;
        resetAutoRuleNoteSession(false);
        nudgeText_.clear();
        nudgeTimer_ = 0.0f;
        if (foley) {
            float pan = 0.0f;
            const ResolvedMovePiles rp = resolveVisualPiles(board, m);
            const int panIdx = rp.valid ? rp.toPile : -1;
            if (panIdx >= 0 && static_cast<size_t>(panIdx) < board.piles().size() && board.cardWidth() > 0.0f) {
                const auto& dstPile = board.piles()[static_cast<size_t>(panIdx)];
                float boardW = std::max(600.0f, board.cardWidth() * 10.0f);
                pan = std::clamp((dstPile.x + board.cardWidth() * 0.5f) / boardW * 2.0f - 1.0f, -0.75f, 0.75f);
            }
            triggerFoley(foley, AutoPlaySound::Deal, 0.78f, pan);
        }
        if (currentMoveIdx_ >= moves_.size() || board.isVictory()) {
            state_ = AutoPlayState::Completed;
            if (foley && board.isVictory()) {
                triggerFoley(foley, AutoPlaySound::FoundationChime, 0.9f);
            }
        } else if (isReplayMode_) {
            if (moves_[currentMoveIdx_].notation.empty()) {
                moves_[currentMoveIdx_].notation = buildMoveNotation(board, moves_[currentMoveIdx_]);
            }
            const ReplayNote* nextNote = activeNote();
            if (guidedMode_ || (nextNote && (nextNote->flags & ReplayNote_GuidedStep) != 0)) {
                state_ = AutoPlayState::WaitingForMove;
            } else if (state_ == AutoPlayState::Playing &&
                       nextNote && (nextNote->flags & ReplayNote_PauseBeforeMove) != 0 &&
                       pausedForNoteIdx_ != currentMoveIdx_) {
                pausedForNoteIdx_ = currentMoveIdx_;
                state_ = AutoPlayState::Paused;
            }
        }
        return true;
    }

    return false;
}

bool AutoPlayController::stepBackward(SolitaireBoard& board, AudioFoleyEngine* foley) {
    if (state_ == AutoPlayState::Branched) {
        return rewindToBranch(board, foley);
    }
    if (currentMoveIdx_ == 0) {
        return false;
    }

    if (board.undo()) {
        --currentMoveIdx_;
        resetAutoRuleNoteSession(false);
        pausedForNoteIdx_ = static_cast<size_t>(-1);
        nudgeText_.clear();
        nudgeTimer_ = 0.0f;
        state_ = (isReplayMode_ && guidedMode_) ? AutoPlayState::WaitingForMove : AutoPlayState::Paused;
        if (isLiveDemoMode_) {
            refreshLiveDemoPreview(board);
        }
        if (foley) {
            triggerFoley(foley, AutoPlaySound::Flip, 0.72f);
        }
        return true;
    }

    return false;
}

bool AutoPlayController::seekToMove(size_t targetIdx, SolitaireBoard& board, AudioFoleyEngine* foley) {
    if (isLiveDemoMode_ || moves_.empty()) {
        return false;
    }
    if (state_ == AutoPlayState::Branched) {
        rewindToBranch(board, nullptr);
    }
    const size_t clamped = std::min(targetIdx, moves_.size());
    if (clamped == currentMoveIdx_) {
        return false;
    }

    bool moved = false;
    while (currentMoveIdx_ > clamped) {
        if (!stepBackward(board, nullptr)) break;
        moved = true;
    }
    while (currentMoveIdx_ < clamped) {
        if (!stepForward(board, nullptr)) break;
        moved = true;
    }
    moveTimer_ = 0.0f;
    resetAutoRuleNoteSession(false);
    pausedForNoteIdx_ = static_cast<size_t>(-1);
    if (mode_ == TransportMode::History) {
        state_ = AutoPlayState::Paused;
    } else if (currentMoveIdx_ >= moves_.size()) {
        state_ = AutoPlayState::Completed;
    } else {
        state_ = (isReplayMode_ && guidedMode_) ? AutoPlayState::WaitingForMove : AutoPlayState::Paused;
    }
    if (moved && foley) {
        triggerFoley(foley, AutoPlaySound::Flip, 0.65f);
    }
    return moved;
}

void AutoPlayController::restart(SolitaireBoard& board, AudioFoleyEngine* foley) {
    if (mode_ == TransportMode::History) {
        // Non-destructive jump to Move 0: unwind via board.undo() so redoStack_ stays intact
        while (currentMoveIdx_ > 0) {
            if (!board.undo()) break;
            --currentMoveIdx_;
        }
        moveTimer_ = 0.0f;
        pausedForNoteIdx_ = static_cast<size_t>(-1);
        nudgeText_.clear();
        nudgeTimer_ = 0.0f;
        state_ = AutoPlayState::Paused;
        if (foley) {
            triggerFoley(foley, AutoPlaySound::Flip, 0.78f);
        }
        return;
    }
    board.restartDeal();
    currentMoveIdx_ = 0;
    moveTimer_ = 0.0f;
    resetAutoRuleNoteSession(true);
    pausedForNoteIdx_ = static_cast<size_t>(-1);
    branchMoveIdx_ = 0;
    branchExtraMoves_ = 0;
    nudgeText_.clear();
    nudgeTimer_ = 0.0f;
    state_ = (isReplayMode_ && guidedMode_) ? AutoPlayState::WaitingForMove : AutoPlayState::Paused;
    if (isLiveDemoMode_) {
        refreshLiveDemoPreview(board);
    }
    if (foley) {
        triggerFoley(foley, AutoPlaySound::Shuffle, 0.85f);
    }
}

void AutoPlayController::jumpToEnd(SolitaireBoard& board, AudioFoleyEngine* foley) {
    seekToMove(moves_.size(), board, foley);
}

void AutoPlayController::cycleSpeed() {
    switch (speed_) {
        case AutoPlaySpeed::Normal:  speed_ = AutoPlaySpeed::Fast; break;
        case AutoPlaySpeed::Fast:    speed_ = AutoPlaySpeed::Hyper; break;
        case AutoPlaySpeed::Hyper:   speed_ = AutoPlaySpeed::Cascade; break;
        case AutoPlaySpeed::Cascade: speed_ = AutoPlaySpeed::Normal; break;
    }
}

float AutoPlayController::moveInterval() const noexcept {
    switch (speed_) {
        case AutoPlaySpeed::Normal:  return 1.50f;
        case AutoPlaySpeed::Fast:    return 0.75f;
        case AutoPlaySpeed::Hyper:   return 0.35f;
        case AutoPlaySpeed::Cascade: return 0.17f;
    }
    return 1.50f;
}

const char* AutoPlayController::speedLabel() const noexcept {
    return autoPlaySpeedLabel(speed_);
}

void AutoPlayController::update(float dt, SolitaireBoard& board, AudioFoleyEngine* foley, bool allowAutoRuleNotes) {
    if (state_ == AutoPlayState::Solving) {
        bool ready = false;
        SolveResult res;
        std::vector<SolverMove> histMoves;
        std::unordered_map<size_t, TurnTransaction> histTxs;
        {
            std::lock_guard<std::mutex> lock(resultMutex_);
            if (hasResult_) {
                ready = true;
                res = std::move(asyncResult_);
                histMoves = std::move(pendingHistoryMoves_);
                histTxs = std::move(pendingHistoryTxs_);
                hasResult_ = false;
            }
        }
        if (ready) {
#if !defined(__EMSCRIPTEN__) || defined(__EMSCRIPTEN_PTHREADS__)
            if (solveThread_.joinable()) {
                solveThread_.join();
            }
#endif
            uint32_t fallbackDemoSeed = 0;
            if (demoFallbackToSeed_) {
                const auto& def = board.activeGameDef();
                if (!def.demoSeeds.empty()) {
                    fallbackDemoSeed = def.demoSeeds.front();
                    for (uint32_t cand : def.demoSeeds) {
                        if (cand != 0 && cand != board.seed()) {
                            fallbackDemoSeed = cand;
                            break;
                        }
                    }
                } else if (def.demoSeed != 0) {
                    fallbackDemoSeed = def.demoSeed;
                }
            }

            auto loadCombinedMoves = [&](bool partialDemo, AutoPlayState nextState) {
                historyCount_ = histMoves.size();
                moves_ = std::move(histMoves);
                moves_.insert(moves_.end(),
                              std::make_move_iterator(res.moves.begin()),
                              std::make_move_iterator(res.moves.end()));
                historyTransactions_ = std::move(histTxs);
                isPartialDemo_ = partialDemo;
                state_ = nextState;
                currentMoveIdx_ = historyCount_;
                moveTimer_ = 0.0f;
            };

            auto startEnrichedShowMeIfEligible = [&](bool partialDemo) -> bool {
                if (context_ != AutoPlayContext::ShowMe || !histMoves.empty() || res.moves.empty()) {
                    return false;
                }
                ReplayTrack track;
                WalkthroughBuilder::enrichSolverTrack(board, res.moves, track);
                startReplay(board, track, false);
                context_ = AutoPlayContext::ShowMe;
                isPartialDemo_ = partialDemo;
                if (foley) {
                    triggerFoley(foley, AutoPlaySound::Deal, 0.75f);
                }
                return true;
            };

            if (res.solved && !res.moves.empty()) {
                if (!startEnrichedShowMeIfEligible(false)) {
                    loadCombinedMoves(false, AutoPlayState::Playing);
                    if (foley) {
                        triggerFoley(foley, AutoPlaySound::Deal, 0.75f);
                    }
                }
            } else if (res.solved && res.moves.empty() && !histMoves.empty() && board.isVictory()) {
                loadCombinedMoves(false, AutoPlayState::Completed);
            } else if (demoFallbackToSeed_ && fallbackDemoSeed != 0 &&
                       board.seed() != fallbackDemoSeed) {
                board.newDeal(fallbackDemoSeed, board.activeGameDef());
                start(board);
                context_ = AutoPlayContext::ShowMe;
                allowPartialDemo_ = true;
                return;
            } else if (allowPartialDemo_ && res.isPartialDemo && !res.moves.empty()) {
                if (!startEnrichedShowMeIfEligible(true)) {
                    loadCombinedMoves(true, AutoPlayState::Playing);
                    if (foley) {
                        triggerFoley(foley, AutoPlaySound::Deal, 0.75f);
                    }
                }
            } else {
                demoFallbackToSeed_ = false;
                state_ = AutoPlayState::Failed;
            }
        }
        return;
    }

    if (nudgeTimer_ > 0.0f) {
        nudgeTimer_ -= dt;
        if (nudgeTimer_ <= 0.0f) {
            nudgeTimer_ = 0.0f;
            nudgeText_.clear();
        }
    }

    if (directorHintActive_) {
        if (!activeRuleNoteText_.empty()) {
            activeRuleNoteAge_ += dt;
            if (hintHoldElapsed_ < hintHoldDuration_) {
                hintHoldElapsed_ = std::min(hintHoldDuration_, hintHoldElapsed_ + dt);
            }
        }
    } else if (!allowAutoRuleNotes) {
        activeRuleNoteText_.clear();
        activeRuleNoteAge_ = 0.0f;
        hintHoldDuration_ = 0.0f;
        hintHoldElapsed_ = 0.0f;
    } else if (!activeRuleNoteText_.empty()) {
        activeRuleNoteAge_ += dt;
    }

    if (state_ == AutoPlayState::Playing) {
        if (isReplayMode_ && currentMoveIdx_ < moves_.size()) {
            const ReplayNote* note = activeNote();
            if (note && (note->flags & ReplayNote_GuidedStep) != 0) {
                state_ = AutoPlayState::WaitingForMove;
                return;
            }
            if (note && (note->flags & ReplayNote_PauseBeforeMove) != 0 &&
                pausedForNoteIdx_ != currentMoveIdx_) {
                pausedForNoteIdx_ = currentMoveIdx_;
                state_ = AutoPlayState::Paused;
                return;
            }
            if (note && !note->text.empty() && activeRuleNoteMoveIdx_ != currentMoveIdx_) {
                activeRuleNoteMoveIdx_ = currentMoveIdx_;
                const float baseHold = std::clamp(1.45f + 0.024f * static_cast<float>(note->text.size()), 2.1f, 3.8f);
                float speedScale = 1.0f;
                if (speed_ == AutoPlaySpeed::Fast) speedScale = 0.85f;
                else if (speed_ == AutoPlaySpeed::Hyper) speedScale = 0.70f;
                hintHoldDuration_ = baseHold * speedScale;
                hintHoldElapsed_ = 0.0f;
            }
        }
        if (mode_ == TransportMode::AutoFinish) {
            if (board.isInputLocked() || board.hasPendingFoundationSweep()) {
                return;
            }
            if (!hasAutoFinishPreview_) {
                refreshAutoFinishPreview(board);
            }
            if (board.isVictory() || !hasAutoFinishPreview_) {
                state_ = AutoPlayState::Completed;
                return;
            }
            moveTimer_ += dt;
            if (moveTimer_ >= moveInterval()) {
                moveTimer_ = 0.0f;
                stepForward(board, foley);
            }
            return;
        }
        if (isLiveDemoMode_ && board.isInputLocked()) {
            return;
        }
        if (isLiveDemoMode_ && !hasLiveDemoPreview_) {
            refreshLiveDemoPreview(board);
        }
        if (board.hasPendingFoundationSweep()) {
            return;
        }
        if (allowAutoRuleNotes && activeRuleNoteMoveIdx_ != currentMoveIdx_) {
            evaluateAutoRuleNoteForCurrentMove(board);
        }
        if (hintHoldElapsed_ < hintHoldDuration_) {
            hintHoldElapsed_ = std::min(hintHoldDuration_, hintHoldElapsed_ + dt);
            return;
        }
        moveTimer_ += dt;
        if (moveTimer_ >= moveInterval()) {
            moveTimer_ = 0.0f;
            if (!stepForward(board, foley) && state_ == AutoPlayState::Playing) {
                if (currentMoveIdx_ < moves_.size()) {
                    const auto& m = moves_[currentMoveIdx_];
                    failReason_ = "Move " + std::to_string(currentMoveIdx_ + 1) + "/" + std::to_string(moves_.size()) +
                                  " rejected (" + std::to_string(m.fromPile) + "[" + std::to_string(m.cardIndex) + "]->" +
                                  std::to_string(m.toPile) + " " + m.notation + ")";
                }
                state_ = AutoPlayState::Failed;
            }
        }
    }
}

std::string AutoPlayController::getStatusText() const {
    const bool isShowMe = (context_ == AutoPlayContext::ShowMe);
    const bool useReplayLabel = isReplayMode_ && !isShowMe;
    const std::string prefix = (!isShowMe && !replayTitle_.empty()) ? (replayTitle_ + " | ") : "";
    if (mode_ == TransportMode::AutoFinish) {
        return "Auto-Finishing (" + std::string(speedLabel()) + ") - " + std::to_string(currentMoveIdx_) + " cards";
    }
    if (mode_ == TransportMode::History) {
        switch (state_) {
            case AutoPlayState::Playing:
                return "History Replay (" + std::string(speedLabel()) + ") - Move " +
                       std::to_string(currentMoveIdx_) + " / " + std::to_string(moves_.size());
            case AutoPlayState::Completed:
                return "History - Move " + std::to_string(currentMoveIdx_) + " / " +
                       std::to_string(moves_.size()) + " (Latest)";
            case AutoPlayState::Paused:
            default:
                return "History - Move " + std::to_string(currentMoveIdx_) + " / " +
                       std::to_string(moves_.size());
        }
    }
    switch (state_) {
        case AutoPlayState::Inactive:
            return "Inactive";
        case AutoPlayState::Solving:
            return "Oracle Analyzing Game Tree...";
        case AutoPlayState::Playing:
            if (isLiveDemoMode_) {
                return prefix + std::string("Live Demo (") + std::string(speedLabel()) +
                       ") - Step " + std::to_string(currentMoveIdx_);
            }
            return prefix + std::string(useReplayLabel ? "Replay (" : ((!isShowMe && isPartialDemo_) ? "Demoing Best Moves (" : "Playing (")) +
                   std::string(speedLabel()) + ") - Move " +
                   std::to_string(currentMoveIdx_) + " / " + std::to_string(moves_.size());
        case AutoPlayState::Paused:
            return prefix + std::string(useReplayLabel ? "Replay Paused - Move " : "Paused - Move ") +
                   std::to_string(currentMoveIdx_) + " / " + std::to_string(moves_.size());
        case AutoPlayState::WaitingForMove:
            return prefix + "Your Turn - Step " +
                   std::to_string(currentMoveIdx_ + 1) + " / " + std::to_string(moves_.size());
        case AutoPlayState::Branched:
            return prefix + "Free Play Branch (+" + std::to_string(branchExtraMoves_) +
                   " moves from Step " + std::to_string(branchMoveIdx_ + 1) + ")";
        case AutoPlayState::Completed:
            return prefix + std::string(useReplayLabel ? "Replay Complete (" : "Demo Complete (") +
                   std::to_string(moves_.size()) + " moves)";
        case AutoPlayState::Failed:
            return failReason_.empty() ? "No solution found (Game may be unwinnable)" : failReason_;
    }
    return "";
}

std::string AutoPlayController::getCurrentMoveDescription() const {
    if (mode_ == TransportMode::AutoFinish) {
        return hasAutoFinishPreview_ ? autoFinishPreviewMove_.notation : "";
    }
    if (mode_ == TransportMode::History) {
        if (state_ == AutoPlayState::Playing && currentMoveIdx_ < moves_.size()) {
            return moves_[currentMoveIdx_].notation;
        }
        if (currentMoveIdx_ > 0 && currentMoveIdx_ <= moves_.size()) {
            return moves_[currentMoveIdx_ - 1].notation;
        }
        return "";
    }
    if (currentMoveIdx_ < moves_.size()) {
        return moves_[currentMoveIdx_].notation;
    }
    return "";
}

std::string AutoPlayController::formatMoveListText(
    const std::string& gameName,
    uint32_t seed,
    bool upToCurrentOnly
) const {
    const size_t limit = upToCurrentOnly ? std::min(currentMoveIdx_, moves_.size()) : moves_.size();
    std::string out;
    out.reserve(128 + limit * 24);

    out += "SolEngine - ";
    out += gameName.empty() ? "Solitaire" : gameName;
    out += " | Seed #";
    out += std::to_string(seed != 0 ? seed : currentDealSeed_);
    if (mode_ == TransportMode::History) {
        out += " | History";
    } else if (mode_ == TransportMode::Solver) {
        out += " | Auto-Play";
    } else if (isReplayMode()) {
        out += " | Replay";
    }
    out += "\nMoves: ";
    out += std::to_string(limit);
    if (upToCurrentOnly && limit < moves_.size()) {
        out += " / " + std::to_string(moves_.size());
    }
    out += "\n";

    for (size_t i = 0; i < limit; ++i) {
        if (mode_ == TransportMode::Solver && historyCount_ > 0 && i == historyCount_) {
            out += "--- Auto-Play Solver ---\n";
        }
        out += std::to_string(i + 1);
        out += ". ";
        if (!moves_[i].notation.empty()) {
            out += moves_[i].notation;
        } else {
            out += "Move " + std::to_string(i + 1);
        }
        out += "\n";
    }
    return out;
}

ReplayTrack AutoPlayController::buildReplayTrack(
    const std::string& gameId,
    const std::string& title,
    bool upToCurrentOnly
) const {
    ReplayTrack track;
    track.version = ReplayTrack::kFormatVersion;
    track.flags = guidedMode_ ? ReplayTrack_Guided : ReplayTrack_None;
    track.gameId = gameId;
    track.seed = currentDealSeed_;
    track.title = !title.empty() ? title : replayTitle_;

    const size_t limit = std::min(
        upToCurrentOnly ? std::min(currentMoveIdx_, moves_.size()) : moves_.size(),
        ReplayTrack::kMaxMoves
    );
    track.moves.reserve(limit);
    for (size_t i = 0; i < limit; ++i) {
        track.moves.push_back(moves_[i]);
    }
    for (const auto& [idx, note] : replayNotes_) {
        if (idx < limit) {
            track.notes.push_back(note);
        }
    }
    return track;
}

} // namespace solengine
