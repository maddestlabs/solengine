#ifndef SOLENGINE_SOLITAIRE_BOARD_HPP
#define SOLENGINE_SOLITAIRE_BOARD_HPP

#include "solengine/solitaire_types.hpp"
#include "solengine/game_definition.hpp"
#include "solengine/script_rule_engine.hpp"
#include "solengine/card_layout_codec.hpp"
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace solengine {

/**
 * Headless Solitaire Rule Engine, Smart-Tap Solver, Undo Stack & Spring Animator.
 * Models Hardwood Solitaire 3.0 ergonomics and Enshaded (Spectre) mechanics.
 */
class SolitaireBoard {
public:
    SolitaireBoard();

    void newDeal(uint32_t seed, GameVariant variant = GameVariant::KlondikeDraw1);
    void newDeal(uint32_t seed, const SolitaireGameDef& gameDef);
    void restartDeal();
    void setTableTheme(TableThemeId theme) noexcept { theme_ = theme; }
    [[nodiscard]] TableThemeId tableTheme() const noexcept { return theme_; }
    void setTableThemeSlug(const std::string& slug) { themeSlug_ = slug; }
    [[nodiscard]] const std::string& tableThemeSlug() const noexcept { return themeSlug_; }
    void setTableThemeOption(const std::string& opt) { themeOption_ = opt; }
    [[nodiscard]] const std::string& tableThemeOption() const noexcept { return themeOption_; }

    [[nodiscard]] GameVariant variant() const noexcept { return variant_; }
    [[nodiscard]] const SolitaireGameDef& activeGameDef() const noexcept { return activeDef_; }
    [[nodiscard]] bool isSpider() const noexcept { return isSpiderVariant(variant_) || activeDef_.family == "Spider" || activeDef_.id.find("spider") != std::string::npos; }
    [[nodiscard]] bool isSpiderette() const noexcept { return activeDef_.id == "spiderette" || activeDef_.name.find("Spiderette") != std::string::npos; }
    [[nodiscard]] bool isGolf() const noexcept { return isGolfVariant(variant_) || activeDef_.family == "Golf" || activeDef_.id == "golf"; }
    [[nodiscard]] bool isSandbox() const noexcept { return activeDef_.mechanic == "sandbox" || activeDef_.layout == "sandbox" || activeDef_.id == "free_table"; }
    [[nodiscard]] uint32_t seed() const noexcept { return seed_; }
    [[nodiscard]] uint32_t layoutSeed() const noexcept { return layoutSeed_; }
    [[nodiscard]] uint32_t effectiveLayoutSeed() const noexcept { return layoutSeed_ != 0u ? layoutSeed_ : seed_; }
    [[nodiscard]] bool isLayoutLocked() const noexcept { return layoutSeed_ != 0u; }
    void setLayoutSeed(uint32_t ls) noexcept {
        layoutSeed_ = ls;
        if (ls != 0u) lockedLayoutFamily_.clear();
    }
    void toggleLayoutLock() noexcept {
        layoutSeed_ = (layoutSeed_ != 0u) ? 0u : effectiveLayoutSeed();
        if (layoutSeed_ != 0u) lockedLayoutFamily_.clear();
    }
    [[nodiscard]] const std::string& lockedLayoutFamily() const noexcept { return lockedLayoutFamily_; }
    [[nodiscard]] bool isFamilyLocked() const noexcept { return !lockedLayoutFamily_.empty(); }
    void setLockedLayoutFamily(const std::string& fam) {
        lockedLayoutFamily_ = fam;
        if (!fam.empty()) layoutSeed_ = 0u;
    }
    void clearLockedLayoutFamily() noexcept { lockedLayoutFamily_.clear(); }
    [[nodiscard]] bool hasScriptConfigure() const noexcept { return scriptEngine_.hasOnConfigure(); }
    [[nodiscard]] bool hasScriptCardAction() const noexcept { return scriptEngine_.hasOnCardAction(); }
    [[nodiscard]] bool hasLayoutFamilies() const noexcept { return !scriptEngine_.layoutFamilies().empty() && scriptEngine_.hasGetLayoutFamily(); }
    [[nodiscard]] const std::vector<std::string>& layoutFamilies() const noexcept { return scriptEngine_.layoutFamilies(); }
    [[nodiscard]] std::string layoutFamilyForSeed(uint32_t layoutSeed) const;
    bool invokeCardAction(const std::string& actionId, std::string* outEngineAction = nullptr);
    void setLayoutFilterStats(bool active, int32_t enabledCount, int32_t totalCount) noexcept {
        layoutFilterActive_ = active;
        enabledLayoutCount_ = enabledCount;
        totalLayoutCount_ = totalCount;
    }
    [[nodiscard]] uint32_t rngState() const noexcept { return rngState_; }
    [[nodiscard]] int32_t score() const noexcept { return score_; }
    [[nodiscard]] uint32_t moveCount() const noexcept { return moveCount_; }
    [[nodiscard]] float elapsedSeconds() const noexcept { return elapsedSeconds_; }
    void setTimerPaused(bool paused) noexcept { timerPaused_ = paused; }
    [[nodiscard]] bool isTimerPaused() const noexcept { return timerPaused_; }
    [[nodiscard]] float victorySeconds() const noexcept { return victorySeconds_; }
    [[nodiscard]] bool isVictory() const noexcept;
    [[nodiscard]] GameStatus gameStatus() const;
    [[nodiscard]] bool canAutoFinish() const noexcept;
    [[nodiscard]] const BoardBlackboard& blackboard() const noexcept { return blackboard_; }
    [[nodiscard]] bool hasScriptHooks() const noexcept { return scriptEngine_.isLoaded() && scriptEngine_.hasAnyHooks(); }
    [[nodiscard]] bool hasScriptCardClick() const noexcept { return scriptEngine_.hasOnCardClick(); }
    [[nodiscard]] bool hasScriptStockClick() const noexcept { return scriptEngine_.hasOnStockClick(); }
    [[nodiscard]] bool hasScriptCanPick() const noexcept { return scriptEngine_.hasCanPick(); }
    [[nodiscard]] bool hasScriptCanDrop() const noexcept { return scriptEngine_.hasCanDrop(); }
    [[nodiscard]] bool hasScriptDemoStep() const noexcept { return scriptEngine_.hasOnDemoStep(); }
    [[nodiscard]] bool hasScriptDescribeMove() const noexcept { return scriptEngine_.hasDescribeMove(); }
    void setSolverSimulation(bool sim) noexcept { solverSim_ = sim; }
    [[nodiscard]] bool hasScriptCanTarget() const noexcept { return scriptEngine_.hasCanTarget(); }
    [[nodiscard]] bool canPickScriptCard(uint8_t pileIdx, size_t cardIdx) const;
    [[nodiscard]] const GameDocManifest& docManifest() const noexcept { return scriptEngine_.docManifest(); }
    [[nodiscard]] const VictoryChoreography& victoryChoreography() const noexcept { return scriptEngine_.victoryChoreography(); }
    [[nodiscard]] int32_t evaluateScriptHeuristic() const;
    [[nodiscard]] std::string describeScriptMove(const std::string& action,
                                                 uint8_t fromPile,
                                                 uint8_t toPile,
                                                 size_t cardIdx) const;

    struct ScriptedSnapshot {
        std::vector<Pile> piles;
        BoardBlackboard blackboard;
        int32_t score{0};
        uint32_t rngState{0};
        uint32_t moveCount{0};
    };
    [[nodiscard]] ScriptedSnapshot captureSnapshot() const;
    void restoreSnapshot(const ScriptedSnapshot& snap);

    // Full session state restoration
    bool restoreSessionState(
        uint32_t seed,
        uint32_t rngState,
        GameVariant variant,
        int32_t score,
        uint32_t moveCount,
        float elapsedSeconds,
        const std::vector<Pile>& piles,
        const std::vector<MoveCommand>& undoStack,
        const std::vector<MoveCommand>& redoStack,
        const std::string& gameId = "",
        const BoardBlackboard* restoredBlackboard = nullptr
    );

    // Layout calculation for responsive desktop & mobile aspect ratios
    void computeLayout(float viewportWidth, float viewportHeight, bool snapRestingCards = false);
    void setPixelGrid(int gridW, int gridH, bool snapTiers = false) noexcept;
    [[nodiscard]] int pixelArtBakeWidth() const noexcept { return pixelBakeW_; }
    [[nodiscard]] int pixelArtBakeHeight() const noexcept { return pixelBakeH_; }
    void dealOrigin(float& outX, float& outY) const noexcept;
    void stagedDealOrigin(float& outX, float& outY) const noexcept;
    void triggerDealAnimation() noexcept;
    void stageDealEmpty() noexcept;
    void releaseDealZones(
        const std::vector<int>& zoneIndices,
        float totalSpanSec,
        bool roundRobin = false,
        bool flipInFlight = true,
        bool dismissRemainingDeck = false
    ) noexcept;
    void releaseAllHeldDealCards(bool instant = false) noexcept;
    [[nodiscard]] bool hasHeldDealCards() const noexcept;

    enum class BoardSoundKind : uint8_t {
        MatchCollect = 0,
        FlipDown = 1,
        DeckDropImpact = 2
    };

    // Advance spring-damper card flight trajectories, 2.5D flips, and elevations
    void updateAnimations(float dt);
    [[nodiscard]] bool isInputLocked() const noexcept;
    [[nodiscard]] bool isScatterDealActive() const noexcept { return scatterDealActive_; }
    [[nodiscard]] bool hasPendingFoundationSweep() const noexcept;
    uint8_t consumePendingDealPans(float* outPans, uint8_t maxCount) noexcept;
    uint8_t consumePendingBoardSounds(BoardSoundKind* outKinds, uint8_t maxCount) noexcept;

    // Core interactions
    bool drawFromStock();
    bool executeDemoStep();
    bool peekDemoStepTransaction(
        TurnTransaction& outTx,
        std::string& outRuleNote,
        std::string* outRuleConcept = nullptr,
        std::string* outHighlights = nullptr,
        std::string* outDemoAction = nullptr
    ) const;
    bool canMoveCards(uint8_t fromPileIdx, size_t startCardIdx, uint8_t toPileIdx) const;
    bool executeMove(uint8_t fromPileIdx, size_t startCardIdx, uint8_t toPileIdx, bool recordUndo = true);
    bool executeCardTarget(uint8_t fromPileIdx, size_t fromCardIdx, uint8_t toPileIdx, size_t toCardIdx, bool recordUndo = true);

    // Hardwood 3.0 "Smart-Tap" / Right-Click automatic best legal destination
    bool smartMove(uint8_t fromPileIdx, size_t startCardIdx);
    [[nodiscard]] bool findSmartMoveDest(uint8_t fromPileIdx, size_t startCardIdx, uint8_t& outToPile) const;

    // Context-aware Auto-Move / Auto-Finish (safe foundation promotion + non-foundation heuristics)
    struct AutoMoveCandidate {
        enum class Kind : uint8_t {
            None = 0,
            MoveCards,
            ClickCard,
            SpiderCollect
        };
        Kind kind{Kind::None};
        uint8_t fromPile{0};
        size_t cardIdx{0};
        uint8_t toPile{0};
    };
    [[nodiscard]] bool isEndgameTriviallyWinnable() const noexcept;
    [[nodiscard]] bool findNextAutoMove(AutoMoveCandidate& outMove) const;
    [[nodiscard]] bool findNextAutoFinishMove(uint8_t& outFromPile, size_t& outCardIdx, uint8_t& outToPile) const;
    bool stepAutoFoundation();
    bool collectCompletedSpiderRuns();

    // Hint: finds highest-priority legal move and highlights it on the board
    HintMove findBestHint();

    // Unlimited Undo / Redo
    bool undo();
    bool redo();
    bool applyTransaction(const TurnTransaction& tx);

    // Hit testing & 2D occlusion helpers for pointer/touch input and planar graph layouts
    bool hitTestCard(float px, float py, int& outPileIdx, int& outCardIdx) const noexcept;
    int findBestDropPile(uint8_t fromPileIdx, size_t startCardIdx, float dropCenterX, float dropCenterY) const noexcept;
    [[nodiscard]] bool isCardBlocked(size_t pileIdx, size_t cardIdx) const noexcept;
    [[nodiscard]] bool isPileBlocked(size_t pileIdx) const noexcept;

    // Pairing solitaire helpers (Pyramid, Giza)
    [[nodiscard]] bool isPyramidGame() const noexcept;
    [[nodiscard]] bool isCardExposedInPyramid(size_t pileIdx) const noexcept;
    [[nodiscard]] bool isCardPlayableInPyramid(size_t pileIdx) const noexcept;
    bool executePyramidPair(uint8_t pileA, uint8_t pileB, uint8_t foundationPile);
    void clearSelection() noexcept;
    [[nodiscard]] int selectedPile() const noexcept { return selectedPileIdx_; }

    // Free Table / Tabletop Sandbox freeform manipulation primitives (all undoable)
    void sandboxPushUndo();
    [[nodiscard]] int32_t sandboxNextZIndex() const noexcept;
    [[nodiscard]] int sandboxHitTestDropTarget(int excludePile, float dropCx, float dropCy, bool& outCascadeIntent) const noexcept;
    int sandboxDropToNewPile(int fromPileIdx, int startCardIdx, float x, float y, bool fanVertical = false);
    int sandboxDropOntoPile(int fromPileIdx, int startCardIdx, int toPileIdx, bool cascadeMode = false);
    bool sandboxMovePiles(const std::vector<int>& pileIndices, float dx, float dy);
    bool sandboxFlipCard(int pileIdx, int cardIdx);
    bool sandboxFlipPiles(const std::vector<int>& pileIndices);
    bool sandboxShufflePiles(const std::vector<int>& pileIndices);
    bool sandboxCycleFan(const std::vector<int>& pileIndices);
    int sandboxGatherPiles(const std::vector<int>& pileIndices);
    enum class SandboxShape : uint8_t {
        Line = 0,
        Arc = 1,
        Circle = 2,
        Triangle = 3,
        Grid = 4,
        Scatter = 5
    };
    bool sandboxRotatePiles(const std::vector<int>& pileIndices, float deltaRad);
    bool sandboxResetRotation(const std::vector<int>& pileIndices);
    std::vector<int> sandboxArrangeShape(const std::vector<int>& pileIndices, SandboxShape shape);
    int sandboxSpawnDeck(bool jokersOnly = false);
    bool sandboxGatherAll(bool shuffleAfter = false);
    bool sandboxLoadGameLayout(const SolitaireGameDef& templateDef, uint32_t layoutSeed);
    [[nodiscard]] CardLayoutDoc exportCardLayout(const std::string& name = "", bool includeCards = true) const;
    bool sandboxLoadCardLayout(const CardLayoutDoc& doc, uint32_t dealSeed = 0u);
    void sandboxRefreshHud();

    [[nodiscard]] const std::vector<Pile>& piles() const noexcept { return piles_; }
    [[nodiscard]] std::vector<Pile>& piles() noexcept { return piles_; }
    [[nodiscard]] const std::vector<MoveCommand>& undoStack() const noexcept { return undoStack_; }
    [[nodiscard]] const std::vector<MoveCommand>& redoStack() const noexcept { return redoStack_; }
    [[nodiscard]] const std::vector<TurnTransaction>& txUndoStack() const noexcept { return txUndoStack_; }
    [[nodiscard]] const std::vector<TurnTransaction>& txRedoStack() const noexcept { return txRedoStack_; }
    [[nodiscard]] const HintMove& activeHint() const noexcept { return activeHint_; }
    void clearHint() noexcept;

    [[nodiscard]] static const char* variantName(GameVariant v) noexcept;
    [[nodiscard]] static const char* themeName(TableThemeId t) noexcept;
    [[nodiscard]] static const char* layoutModeName(ResponsiveLayoutMode m) noexcept;
    [[nodiscard]] static const char* stockPositionName(StockPosition p) noexcept;

    void setLayoutMode(ResponsiveLayoutMode mode) noexcept;
    [[nodiscard]] ResponsiveLayoutMode layoutMode() const noexcept { return layoutMode_; }
    void setStockPosition(StockPosition pos) noexcept;
    [[nodiscard]] StockPosition stockPosition() const noexcept { return stockPosition_; }
    void setSafeAreaInsets(float top, float right, float bottom, float left) noexcept;
    [[nodiscard]] float safeTop() const noexcept { return safeTop_; }
    [[nodiscard]] float safeRight() const noexcept { return safeRight_; }
    [[nodiscard]] float safeBottom() const noexcept { return safeBottom_; }
    [[nodiscard]] float safeLeft() const noexcept { return safeLeft_; }
    [[nodiscard]] bool hasScriptSolverActions() const noexcept { return scriptEngine_.hasSolverActions(); }
    [[nodiscard]] std::vector<std::string> getScriptSolverActions() const;
    [[nodiscard]] float viewportWidth() const noexcept { return viewportW_; }
    [[nodiscard]] float viewportHeight() const noexcept { return viewportH_; }
    [[nodiscard]] bool isMobileLayout() const noexcept;

private:
    uint32_t nextRandom() noexcept;
    void updateCardTargets();
    void finalizeScriptTurn(ScriptBoardContext& ctx, TurnTransaction& tx, bool recordUndo = true);
    ScriptBoardContext makeScriptContext(TurnTransaction* tx = nullptr) noexcept;
    ScriptBoardContext makeConstScriptContext() const noexcept;

    uint32_t seed_{2026u};
    uint32_t layoutSeed_{0u};
    std::string lockedLayoutFamily_;
    bool layoutFilterActive_{false};
    int32_t enabledLayoutCount_{0};
    int32_t totalLayoutCount_{0};
    uint32_t rngState_{2026u};
    GameVariant variant_{GameVariant::KlondikeDraw1};
    SolitaireGameDef activeDef_;
    TableThemeId theme_{TableThemeId::PastelTan};
    std::string themeSlug_;
    std::string themeOption_;
    ResponsiveLayoutMode layoutMode_{ResponsiveLayoutMode::Auto};
    StockPosition stockPosition_{StockPosition::Auto};

    int32_t score_{0};
    uint32_t moveCount_{0};
    int selectedPileIdx_{-1};
    float elapsedSeconds_{0.0f};
    bool timerPaused_{false};
    float victorySeconds_{0.0f};
    bool victoryHookFired_{false};
    float viewportW_{1280.0f};
    float viewportH_{720.0f};
    float safeTop_{0.0f};
    float safeRight_{0.0f};
    float safeBottom_{0.0f};
    float safeLeft_{0.0f};
    float cardW_{96.0f};
    float cardH_{136.0f};
    float cardDeviation_{0.25f};
    int pixelGridW_{0};
    int pixelGridH_{0};
    bool pixelSnapTiers_{false};
    int pixelBakeW_{0};
    int pixelBakeH_{0};

    std::vector<Pile> piles_;
    std::vector<MoveCommand> undoStack_;
    std::vector<MoveCommand> redoStack_;
    std::vector<TurnTransaction> txUndoStack_;
    std::vector<TurnTransaction> txRedoStack_;
    std::vector<ScriptedSnapshot> sandboxUndoStack_;
    std::vector<ScriptedSnapshot> sandboxRedoStack_;
    bool sandboxLayoutInitialized_{false};
    uint8_t sandboxNextCardId_{52};
    std::string sandboxTemplateName_;
    BoardBlackboard blackboard_;
    mutable ScriptRuleEngine scriptEngine_;
    std::vector<PendingScriptAction> pendingActions_;
    std::vector<PendingEngineRequest> pendingEngineRequests_;
    mutable GameStatus cachedGameStatus_{GameStatus::Playing};
    mutable bool statusCacheDirty_{true};
    bool solverSim_{false};
    HintMove activeHint_{};
    std::array<float, 32> pendingDealPans_{};
    uint8_t pendingDealCount_{0};
    std::array<BoardSoundKind, 16> pendingBoardSounds_{};
    uint8_t pendingBoardSoundCount_{0};
    bool scatterDealActive_{false};
    bool stagedDealActive_{false};
    float scatterDealSec_{0.0f};
    float scatterDropX_{0.0f};
    float scatterDropY_{0.0f};
    bool scatterImpactSoundFired_{false};
    std::vector<std::vector<uint16_t>> scatterCanonicalBlockers_;

    void rebuildCanonicalScatterBlockers();

public:
    [[nodiscard]] std::vector<PendingEngineRequest> takePendingEngineRequests() {
        std::vector<PendingEngineRequest> out;
        out.swap(pendingEngineRequests_);
        return out;
    }
    [[nodiscard]] float cardWidth() const noexcept { return cardW_; }
    [[nodiscard]] float cardHeight() const noexcept { return cardH_; }
    [[nodiscard]] float cardDeviation() const noexcept { return cardDeviation_; }
    void setCardDeviation(float dev) noexcept;
};

} // namespace solengine

#endif // SOLENGINE_SOLITAIRE_BOARD_HPP
