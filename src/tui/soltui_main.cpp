#define EATS_TUI_IMPLEMENTATION
#include "eatsbits/tui/eats_tui.hpp"

#include "solengine/auto_play_controller.hpp"
#include "solengine/command_registry.hpp"
#include "solengine/eats_package_loader.hpp"
#include "solengine/game_definition.hpp"
#include "solengine/move_command_parser.hpp"
#include "solengine/solitaire_board.hpp"
#include "solengine/stats_manager.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <random>
#include <sstream>
#include <string>
#include <vector>

namespace solengine::tui {

using namespace eatsbits::tui;

namespace {

enum class CardStyle : uint8_t {
    Box = 0,          // Crisp box-drawing cards with ♠ ♥ ♦ ♣
    UnicodeGlyph = 1  // Unicode Playing Cards block (U+1F0A0..U+1F0DE)
};

enum class OverlayMode : uint8_t {
    None = 0,
    GameBrowser,
    CommandPalette,
    Help,
    Stats
};

struct CardHitbox {
    int x{0};
    int y{0};
    int w{0};
    int h{0};
    int pileIdx{-1};
    int cardIdx{-1}; // -1 = empty pile slot
    int zOrder{0};
};

struct ActionHotspot {
    int x{0};
    int y{0};
    int w{0};
    std::string actionId;
    std::string label;
    bool isUiCommand{false};
};

struct BrowserRowHitbox {
    int x{0};
    int y{0};
    int w{0};
    int filteredIdx{-1};
};

struct ThemePalette {
    Color feltBg        = Color::FromHex(0x0E2F1C);
    Color feltAccent    = Color::FromHex(0x164429);
    Color barBg         = Color::FromHex(0x0B1E14);
    Color panelBg       = Color::FromHex(0x12261C);
    Color panelBorder   = Color::FromHex(0x3B6E52);
    Color textPrimary   = Color::FromHex(0xEFF4EE);
    Color textMuted     = Color::FromHex(0x88A896);
    Color cardFaceBg    = Color::FromHex(0xF6F2E9);
    Color cardDimBg     = Color::FromHex(0xB8B5AC);
    Color cardBackBg    = Color::FromHex(0x1F3E7A);
    Color cardBackFg    = Color::FromHex(0x7DA8F0);
    Color cardBorder    = Color::FromHex(0x464B52);
    Color suitRed       = Color::FromHex(0xC9232B);
    Color suitBlack     = Color::FromHex(0x1A1E24);
    Color emptySlotFg   = Color::FromHex(0x3F7054);
    Color hoverBorder   = Color::FromHex(0x80D8FF);
    Color cursorBorder  = Color::FromHex(0x00E5FF);
    Color selectBorder  = Color::FromHex(0xFFD600);
    Color dropOkBorder  = Color::FromHex(0x69F0AE);
    Color hintBorder    = Color::FromHex(0xFF9100);
    Color shadowBg      = Color::FromHex(0x071B10);
    Color victoryFg     = Color::FromHex(0x69F0AE);
    Color defeatFg      = Color::FromHex(0xFF5252);
};

std::string toLowerAscii(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

const char* rankStr(Rank r) noexcept {
    switch (r) {
        case Rank::Ace:   return "A";
        case Rank::Two:   return "2";
        case Rank::Three: return "3";
        case Rank::Four:  return "4";
        case Rank::Five:  return "5";
        case Rank::Six:   return "6";
        case Rank::Seven: return "7";
        case Rank::Eight: return "8";
        case Rank::Nine:  return "9";
        case Rank::Ten:   return "10";
        case Rank::Jack:  return "J";
        case Rank::Queen: return "Q";
        case Rank::King:  return "K";
    }
    return "?";
}

char32_t suitSymbol(Suit s) noexcept {
    switch (s) {
        case Suit::Spades:   return U'♠';
        case Suit::Hearts:   return U'♥';
        case Suit::Diamonds: return U'♦';
        case Suit::Clubs:    return U'♣';
    }
    return U'?';
}

/// Maps Suit + Rank to the Unicode Playing Cards block (U+1F0A1..U+1F0DE).
/// Skips Knight (0xC) between Jack (0xB) and Queen (0xD).
char32_t unicodePlayingCard(Suit s, Rank r) noexcept {
    uint32_t base = 0x1F0A0u;
    switch (s) {
        case Suit::Spades:   base = 0x1F0A0u; break;
        case Suit::Hearts:   base = 0x1F0B0u; break;
        case Suit::Diamonds: base = 0x1F0C0u; break;
        case Suit::Clubs:    base = 0x1F0D0u; break;
    }
    uint32_t rv = static_cast<uint32_t>(r);
    if (rv >= 12u) rv += 1u;
    return static_cast<char32_t>(base + rv);
}

std::string pileShortTag(const Pile& p, int idx) {
    if (!p.id.empty() && p.id.size() <= 5) return p.id;
    switch (p.type) {
        case PileType::Stock:      return "STK";
        case PileType::Waste:      return "WST";
        case PileType::Foundation: return "F" + std::to_string(p.index + 1);
        case PileType::FreeCell:   return "C" + std::to_string(p.index + 1);
        case PileType::Tableau:    return "T" + std::to_string(p.index + 1);
    }
    return "P" + std::to_string(idx);
}

std::string formatTime(float seconds) {
    int total = std::max(0, static_cast<int>(seconds));
    int mins = total / 60;
    int secs = total % 60;
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%02d:%02d", mins, secs);
    return buf;
}

std::string resolveGamesDir(const std::string& exePath, const std::string& explicitDir, const std::string& name = "games") {
    namespace fs = std::filesystem;
    std::error_code ec;
    if (!explicitDir.empty()) return explicitDir;

    auto hasManifest = [&](const fs::path& dir) -> bool {
        return fs::exists(dir / "manifest.json", ec) && fs::is_regular_file(dir / "manifest.json", ec);
    };

    // 1. Prefer exe-adjacent games/ directory (synced automatically by build-tui.ps1 / CMake)
    if (!exePath.empty()) {
        fs::path cur = fs::weakly_canonical(fs::path(exePath), ec).parent_path();
        if (!cur.empty()) {
            fs::path beside = cur / name;
            if (hasManifest(beside)) return beside.string();
        }
    }

    // 2. Check CWD / repo-relative asset resolution
    std::string resolved = EatsPackageLoader::resolveAssetDirectory(name);
    if (!resolved.empty() && hasManifest(fs::path(resolved))) {
        return resolved;
    }

    // 3. Walk up from executable directory looking for games/manifest.json (or games/)
    if (!exePath.empty()) {
        fs::path cur = fs::weakly_canonical(fs::path(exePath), ec).parent_path();
        std::string fallbackDir;
        for (int depth = 0; depth < 6 && !cur.empty(); ++depth) {
            fs::path cand = cur / name;
            if (hasManifest(cand)) return cand.string();
            if (fallbackDir.empty() && fs::exists(cand, ec) && fs::is_directory(cand, ec)) {
                fallbackDir = cand.string();
            }
            cur = cur.parent_path();
        }
        if (!fallbackDir.empty()) return fallbackDir;
    }

    return resolved.empty() ? name : resolved;
}

class SolTuiApp {
public:
    bool init(const std::string& exePath, const std::string& gamesDir, const std::string& initialGameId, uint32_t initialSeed, CardStyle style) {
        cardStyle_ = style;

        const std::string targetDir = resolveGamesDir(exePath, gamesDir, "games");
        GameRegistry::instance().initialize(targetDir);
        if (GameRegistry::instance().allGames().size() <= 23) {
            GameRegistry::instance().scanDirectory(targetDir);
        }
        StatsManager::instance().ensureLoaded();

        games_ = GameRegistry::instance().allGames();
        std::sort(games_.begin(), games_.end(), [](const SolitaireGameDef& a, const SolitaireGameDef& b) {
            return naturalCompare(a.name, b.name) < 0;
        });
        if (games_.empty()) {
            std::cerr << "Error: No SolEngine games found.\n";
            return false;
        }

        const SolitaireGameDef* chosen = nullptr;
        if (!initialGameId.empty()) {
            chosen = GameRegistry::instance().findById(toLowerAscii(initialGameId));
            if (!chosen) {
                std::string q = toLowerAscii(initialGameId);
                for (const auto& g : games_) {
                    if (toLowerAscii(g.id).find(q) != std::string::npos ||
                        toLowerAscii(g.name).find(q) != std::string::npos) {
                        chosen = &g;
                        break;
                    }
                }
            }
        }
        if (!chosen) {
            chosen = GameRegistry::instance().findById("klondike_draw_1");
            if (!chosen) chosen = &games_.front();
        }

        if (!screen_.init()) {
            return false;
        }
        screen_.setTitle("SolEngine TUI");
        setupCommandRegistry();
        const bool isCustom = (initialSeed != 0u);
        startGame(*chosen, isCustom ? initialSeed : chosen->demoSeed, !isCustom && !chosen->demoSeeds.empty(), isCustom);
        return true;
    }

    int run() {
        using Clock = std::chrono::steady_clock;
        auto lastTime = Clock::now();
        bool dirty = true;

        while (running_) {
            auto now = Clock::now();
            float dt = std::chrono::duration<float>(now - lastTime).count();
            lastTime = now;
            dt = std::clamp(dt, 0.0f, 0.1f);

            const bool hadTimers = board_.isInputLocked() || board_.hasPendingFoundationSweep();
            const int prevSec = static_cast<int>(board_.elapsedSeconds());
            const AutoPlayState prevApState = autoPlay_.state();
            const size_t prevApIdx = autoPlay_.currentMoveIndex();
            const std::string prevApNote = autoPlay_.activeAutoRuleNote();

            if (autoPlay_.isActive() &&
                (!prevAutoPlayActive_ || prevAutoPlayCtx_ != autoPlay_.activeContext())) {
                syncAutoPlayProfile();
            }
            prevAutoPlayActive_ = autoPlay_.isActive();
            prevAutoPlayCtx_ = autoPlay_.activeContext();

            const AutoPlayProfile& apProf = activeAutoPlayProfile();
            const bool allowRuleNotes = apProf.fxEnabled && apProf.fxRuleNotes;
            autoPlay_.update(dt, board_, nullptr, allowRuleNotes);

            if (autoPlay_.isAutoFinishMode() &&
                (autoPlay_.state() == AutoPlayState::Completed ||
                 autoPlay_.state() == AutoPlayState::Failed)) {
                autoPlay_.stop();
                prevAutoPlayActive_ = false;
                dirty = true;
            }

            // Continuous Hardwood-style Auto-Finish (safe auto-foundation + context-aware auto-move)
            {
                const bool suppressed = (board_.seed() == autoFinishSuppressedSeed_ &&
                                         board_.moveCount() == autoFinishSuppressedMoveCount_);
                const bool eligible =
                    autoFinishEnabled_ && !suppressed &&
                    !screensaverActive_ && !autoPlay_.isActive() &&
                    overlay_ == OverlayMode::None && !dragging_ &&
                    !board_.isVictory() && board_.gameStatus() == GameStatus::Playing &&
                    !board_.isInputLocked() && !board_.hasPendingFoundationSweep() &&
                    board_.canAutoFinish();
                if (eligible) {
                    autoFinishDelayTimer_ += dt;
                    if (autoFinishDelayTimer_ >= 0.18f) {
                        autoFinishDelayTimer_ = 0.0f;
                        if (autoPlay_.startAutoFinish(board_)) {
                            syncAutoPlayProfile();
                            prevAutoPlayActive_ = true;
                            prevAutoPlayCtx_ = AutoPlayContext::AutoFinish;
                            statusMessage_ = "Auto-Moving... (press any key or click to stop)";
                            dirty = true;
                        }
                    }
                } else {
                    autoFinishDelayTimer_ = 0.0f;
                }
            }

            // Screensaver continuous showcase loop
            if (screensaverActive_) {
                if (board_.isVictory()) {
                    screensaverVictoryHold_ += dt;
                    if (screensaverVictoryHold_ >= 3.5f) {
                        screensaverVictoryHold_ = 0.0f;
                        dealNextScreensaverHand();
                        dirty = true;
                    }
                } else if (autoPlay_.state() == AutoPlayState::Completed ||
                           autoPlay_.state() == AutoPlayState::Failed ||
                           autoPlay_.state() == AutoPlayState::Inactive) {
                    screensaverVictoryHold_ = 0.0f;
                    dealNextScreensaverHand();
                    dirty = true;
                }
            }

            board_.updateAnimations(dt);
            if (!screensaverActive_ && !matchRecorded_) {
                const GameStatus gs = board_.gameStatus();
                if (gs == GameStatus::Victory) {
                    recordCurrentMatch(MatchOutcome::Won);
                } else if (gs == GameStatus::Defeat) {
                    recordCurrentMatch(MatchOutcome::Lost);
                }
            }
            if (hadTimers ||
                static_cast<int>(board_.elapsedSeconds()) != prevSec ||
                autoPlay_.state() != prevApState ||
                autoPlay_.currentMoveIndex() != prevApIdx ||
                autoPlay_.activeAutoRuleNote() != prevApNote) {
                clampCursorCard();
                dirty = true;
            }

            if (dirty) {
                render();
                screen_.present(false);
                dirty = false;
            }

            InputEvent ev{};
            if (screen_.pollEvent(ev, 16)) {
                if (handleEvent(ev)) {
                    dirty = true;
                }
            }
        }

        if (!screensaverActive_ && !matchRecorded_ && board_.moveCount() > 0u) {
            recordCurrentMatch(MatchOutcome::Abandoned);
        }
        screen_.shutdown();
        return 0;
    }

private:
    void recomputeBoardLayoutForViewport() {
        // Approximate cell aspect ratio (1 col ~ 10px, 1 row ~ 20px) so 2D layouts stay proportional on resize
        float vw = std::max(640.0f, static_cast<float>(screen_.width()) * 11.0f);
        float vh = std::max(400.0f, static_cast<float>(screen_.height()) * 22.0f);
        board_.computeLayout(vw, vh);
    }

    void recordCurrentMatch(MatchOutcome outcome) {
        if (matchRecorded_ || activeDef_.id.empty()) return;
        matchRecorded_ = true;

        MatchRecord rec{};
        rec.timestamp = static_cast<int64_t>(std::time(nullptr));
        rec.gameId = activeDef_.id;
        rec.gameName = activeDef_.name;
        rec.variant = static_cast<uint8_t>(activeDef_.nativeVariant);
        rec.seed = board_.seed();
        rec.outcome = outcome;
        rec.moves = board_.moveCount();
        rec.undos = matchUndos_;
        rec.hints = matchHints_;
        rec.durationSec = board_.elapsedSeconds();
        rec.score = board_.score();
        rec.flags = StatsFlag_None;
        if (matchIsSolvableDeal_) rec.flags |= StatsFlag_SolvableDeal;
        if (matchUndos_ > 0u) rec.flags |= StatsFlag_UsedUndo;
        if (matchHints_ > 0u) rec.flags |= StatsFlag_UsedHint;
        if (matchUsedAutoPlay_) rec.flags |= StatsFlag_UsedAutoPlay;
        if (matchIsCustomSeed_) rec.flags |= StatsFlag_CustomSeed;
        StatsManager::instance().recordMatch(std::move(rec));
    }

    void startGame(const SolitaireGameDef& def, uint32_t seed, bool isSolvableDeal = false, bool isCustomSeed = false) {
        if (!screensaverActive_ && !matchRecorded_ && !activeDef_.id.empty() && board_.moveCount() > 0u) {
            recordCurrentMatch(MatchOutcome::Abandoned);
        }
        autoPlay_.stop();
        prevAutoPlayActive_ = false;
        autoFinishDelayTimer_ = 0.0f;
        autoFinishSuppressedMoveCount_ = UINT32_MAX;
        matchRecorded_ = false;
        matchUndos_ = 0u;
        matchHints_ = 0u;
        matchUsedAutoPlay_ = false;
        matchIsSolvableDeal_ = isSolvableDeal;
        matchIsCustomSeed_ = isCustomSeed;
        activeDef_ = def;
        board_.newDeal(seed, def);
        recomputeBoardLayoutForViewport();
        clearSelection();
        cancelDrag();
        cursorPile_ = findFirstInteractivePile();
        clampCursorCard();
        statusMessage_ = "Dealt " + def.name + " (Seed #" + std::to_string(seed) +
                         (isSolvableDeal ? ", Curated Solvable)" : ")");
    }

    void dealNewHand(bool preferSolvable) {
        std::random_device rd;
        if ((preferSolvable || activeDef_.preferCuratedSolvable) && !activeDef_.demoSeeds.empty()) {
            uint32_t picked = activeDef_.demoSeeds[rd() % activeDef_.demoSeeds.size()];
            if (activeDef_.demoSeeds.size() > 1 && picked == board_.seed()) {
                for (size_t i = 0; i < activeDef_.demoSeeds.size(); ++i) {
                    if (activeDef_.demoSeeds[i] == board_.seed()) {
                        picked = activeDef_.demoSeeds[(i + 1) % activeDef_.demoSeeds.size()];
                        break;
                    }
                }
            }
            startGame(activeDef_, picked, true, false);
            return;
        }
        uint32_t nextSeed = (rd() % 899999u) + 100000u;
        startGame(activeDef_, nextSeed, false, false);
    }

    AutoPlayProfile& autoPlayProfile(AutoPlayContext ctx) noexcept {
        const size_t idx = static_cast<size_t>(ctx);
        return autoPlayProfiles_[idx < kAutoPlayContextCount ? idx : static_cast<size_t>(AutoPlayContext::Solver)];
    }

    const AutoPlayProfile& activeAutoPlayProfile() const noexcept {
        const size_t idx = static_cast<size_t>(autoPlay_.activeContext());
        return autoPlayProfiles_[idx < kAutoPlayContextCount ? idx : static_cast<size_t>(AutoPlayContext::Solver)];
    }

    void syncAutoPlayProfile() noexcept {
        autoPlay_.applyProfile(activeAutoPlayProfile());
    }

    void startSolverAutoPlay() {
        clearSelection();
        cancelDrag();
        matchUsedAutoPlay_ = true;
        autoPlay_.start(board_);
        syncAutoPlayProfile();
        statusMessage_ = "Solver Auto-Play started.";
    }

    void startShowMeDemo() {
        clearSelection();
        cancelDrag();
        matchUsedAutoPlay_ = true;
        autoPlay_.startDemo(board_);
        syncAutoPlayProfile();
        statusMessage_ = "Show Me tutorial started.";
    }

    void toggleHistoryMode() {
        clearSelection();
        cancelDrag();
        if (autoPlay_.isHistoryMode()) {
            autoPlay_.stop();
            statusMessage_ = "Exited History mode.";
        } else if (autoPlay_.startHistory(board_)) {
            syncAutoPlayProfile();
            statusMessage_ = "History scrubber active ([ / ] to step, Space to play).";
        } else {
            statusMessage_ = "No move history yet.";
        }
    }

    void dealNextScreensaverHand() {
        std::random_device rd;
        uint32_t seed = (rd() % 899999u) + 100000u;
        if (!activeDef_.demoSeeds.empty() && (rd() % 3 == 0)) {
            seed = activeDef_.demoSeeds[rd() % activeDef_.demoSeeds.size()];
        }
        autoPlay_.stop();
        board_.newDeal(seed, activeDef_);
        recomputeBoardLayoutForViewport();
        clearSelection();
        cancelDrag();
        autoPlay_.startScreensaver(board_);
        syncAutoPlayProfile();
    }

    void enterScreensaver() {
        overlay_ = OverlayMode::None;
        screensaverActive_ = true;
        screensaverVictoryHold_ = 0.0f;
        clearSelection();
        cancelDrag();
        autoPlay_.startScreensaver(board_);
        syncAutoPlayProfile();
    }

    void exitScreensaver() {
        if (!screensaverActive_) return;
        screensaverActive_ = false;
        autoPlay_.stop();
        statusMessage_ = "Exited Screensaver mode.";
    }

    int findFirstInteractivePile() const {
        const auto& piles = board_.piles();
        for (size_t i = 0; i < piles.size(); ++i) {
            if (piles[i].type == PileType::Tableau && !piles[i].cards.empty()) {
                return static_cast<int>(i);
            }
        }
        for (size_t i = 0; i < piles.size(); ++i) {
            if (!piles[i].cards.empty()) return static_cast<int>(i);
        }
        return piles.empty() ? -1 : 0;
    }

    void clearSelection() {
        selectedPile_ = -1;
        selectedCard_ = -1;
        board_.clearSelection();
    }

    void cancelDrag() {
        dragPending_ = false;
        dragging_ = false;
        dragPile_ = -1;
        dragCard_ = -1;
    }

    void clampCursorCard() {
        const auto& piles = board_.piles();
        if (piles.empty()) {
            cursorPile_ = -1;
            cursorCard_ = -1;
            return;
        }
        cursorPile_ = std::clamp(cursorPile_, 0, static_cast<int>(piles.size()) - 1);
        const auto& p = piles[static_cast<size_t>(cursorPile_)];
        if (p.cards.empty()) {
            cursorCard_ = -1;
        } else {
            if (cursorCard_ < 0 || cursorCard_ >= static_cast<int>(p.cards.size())) {
                cursorCard_ = static_cast<int>(p.cards.size()) - 1;
            }
        }
    }

    bool useProjected2DLayout() const {
        const std::string& lay = activeDef_.layout;
        if (lay == "columns" && activeDef_.tableaus > 12) return true;
        return (lay == "pyramid" || lay == "tripeaks" || lay == "mahjong" ||
                lay == "radial_clock" || lay == "fan_grid" || lay == "grid" ||
                lay == "canfield" || lay == "custom" || lay == "ribbon" ||
                lay == "scatter" || lay == "sandbox");
    }

    int cardWidth() const noexcept {
        if (useProjected2DLayout()) return 5;
        int tabCount = 0;
        for (const auto& p : board_.piles()) {
            if (p.type == PileType::Tableau) ++tabCount;
        }
        int cols = std::max(7, tabCount);
        const int availW = screen_.width() - (hasSidebarVisible() ? 28 : 4);
        return (availW >= cols * 8 + 4) ? 7 : 5;
    }

    int cardHeight() const noexcept {
        return (screen_.height() >= 30 && !useProjected2DLayout()) ? 4 : 3;
    }

    bool hasSidebarVisible() const noexcept {
        const auto& bb = board_.blackboard();
        return (!bb.hudStats.empty() || !bb.widgetCards.empty()) && screen_.width() >= 86;
    }

    bool handleEvent(const InputEvent& ev) {
        if (ev.key == KeyCode::Resize) {
            recomputeBoardLayoutForViewport();
            return true;
        }
        if (ev.ctrl && ev.key == KeyCode::Char) {
            if (ev.ch == 'c' || ev.ch == 'q') {
                running_ = false;
                return true;
            }
            if (ev.ch == 'k' || ev.ch == 'p') {
                if (overlay_ == OverlayMode::CommandPalette) {
                    overlay_ = OverlayMode::None;
                } else {
                    openCommandPalette("");
                }
                return true;
            }
            if (ev.ch == 'z') {
                cancelDrag();
                handleCharKey('z');
                return true;
            }
            if (ev.ch == 'y') {
                cancelDrag();
                handleCharKey('y');
                return true;
            }
        }

        // Screensaver: any key or mouse press exits cleanly
        if (screensaverActive_) {
            if (ev.key == KeyCode::MouseDown ||
                (ev.key != KeyCode::None && ev.key != KeyCode::MouseMove &&
                 ev.key != KeyCode::MouseUp && ev.key != KeyCode::Resize)) {
                exitScreensaver();
                return true;
            }
            return (ev.key == KeyCode::Resize);
        }

        // Auto-Finish: any key or mouse press stops immediately so player can take over
        if (autoPlay_.isAutoFinishMode() && autoPlay_.isActive() &&
            (ev.key == KeyCode::MouseDown ||
             (ev.key != KeyCode::None && ev.key != KeyCode::MouseMove &&
              ev.key != KeyCode::MouseUp && ev.key != KeyCode::Resize))) {
            autoPlay_.stop();
            prevAutoPlayActive_ = false;
            autoFinishSuppressedSeed_ = board_.seed();
            autoFinishSuppressedMoveCount_ = board_.moveCount();
            autoFinishDelayTimer_ = 0.0f;
            statusMessage_ = "Auto-Finish stopped.";
            return true;
        }

        if (overlay_ == OverlayMode::GameBrowser) {
            return handleBrowserEvent(ev);
        }
        if (overlay_ == OverlayMode::CommandPalette) {
            return handleCommandPaletteEvent(ev);
        }
        if (overlay_ == OverlayMode::Help) {
            if (ev.key == KeyCode::Char && (ev.ch == 's' || ev.ch == 'S')) {
                overlay_ = OverlayMode::None;
                startShowMeDemo();
                return true;
            }
            if (ev.key == KeyCode::Escape || ev.key == KeyCode::Enter || ev.key == KeyCode::MouseDown ||
                (ev.key == KeyCode::Char && (ev.ch == '?' || ev.ch == 'q' || ev.ch == ' '))) {
                overlay_ = OverlayMode::None;
                return true;
            }
            return false;
        }
        if (overlay_ == OverlayMode::Stats) {
            if (ev.key == KeyCode::Tab || (ev.key == KeyCode::Char && (ev.ch == 'a' || ev.ch == 'A'))) {
                statsAllGames_ = !statsAllGames_;
                return true;
            }
            if (ev.key == KeyCode::Escape || ev.key == KeyCode::Enter || ev.key == KeyCode::MouseDown ||
                (ev.key == KeyCode::Char && (ev.ch == 'i' || ev.ch == 'I' || ev.ch == 'q' || ev.ch == ' '))) {
                overlay_ = OverlayMode::None;
                return true;
            }
            return false;
        }

        // Full GUI-parity mouse handling
        switch (ev.key) {
            case KeyCode::MouseMove:
                return handleMouseMove(ev);
            case KeyCode::MouseDown:
                return handleMouseDown(ev);
            case KeyCode::MouseUp:
                return handleMouseUp(ev);
            case KeyCode::MouseWheelUp:
                moveCursorCard(-1);
                return true;
            case KeyCode::MouseWheelDown:
                moveCursorCard(+1);
                return true;
            default:
                break;
        }

        // Keyboard handling
        switch (ev.key) {
            case KeyCode::Left:
                cancelDrag();
                moveCursorPile(-1);
                return true;
            case KeyCode::Right:
                cancelDrag();
                moveCursorPile(+1);
                return true;
            case KeyCode::Up:
                cancelDrag();
                moveCursorCard(-1);
                return true;
            case KeyCode::Down:
                cancelDrag();
                moveCursorCard(+1);
                return true;
            case KeyCode::Tab:
                cancelDrag();
                moveCursorPile(ev.shift ? -1 : +1);
                return true;
            case KeyCode::Enter:
                cancelDrag();
                activateCursor();
                return true;
            case KeyCode::Escape:
                if (autoPlay_.isActive()) {
                    autoPlay_.stop();
                    prevAutoPlayActive_ = false;
                    statusMessage_ = "Auto-Play stopped.";
                } else if (dragging_ || dragPending_) {
                    cancelDrag();
                    statusMessage_ = "Drag cancelled.";
                } else if (selectedPile_ >= 0) {
                    clearSelection();
                    statusMessage_ = "Selection cleared.";
                } else {
                    board_.clearHint();
                }
                return true;
            case KeyCode::Char:
                cancelDrag();
                handleCharKey(ev.ch);
                return true;
            default:
                break;
        }
        return false;
    }

    const CardHitbox* hitTestCardAt(int mx, int my, int ignorePile = -1) const {
        const CardHitbox* best = nullptr;
        for (const auto& hb : hitboxes_) {
            if (hb.pileIdx == ignorePile) continue;
            if (mx >= hb.x && mx < hb.x + hb.w && my >= hb.y && my < hb.y + hb.h) {
                if (!best || hb.zOrder >= best->zOrder) {
                    best = &hb;
                }
            }
        }
        return best;
    }

    int findNearestDropPile(int cx, int cy, int fromPile, int fromCard) const {
        // 1. Direct hit under card center
        if (const CardHitbox* direct = hitTestCardAt(cx, cy, fromPile)) {
            return direct->pileIdx;
        }
        // 2. Nearest legal drop pile within a generous 5-cell snap radius
        int bestPile = -1;
        int bestDistSq = 26;
        for (const auto& hb : hitboxes_) {
            if (hb.pileIdx == fromPile) continue;
            if (!board_.canMoveCards(static_cast<uint8_t>(fromPile), static_cast<size_t>(fromCard),
                                     static_cast<uint8_t>(hb.pileIdx))) {
                continue;
            }
            int hcx = hb.x + hb.w / 2;
            int hcy = hb.y + hb.h / 2;
            int dx = cx - hcx;
            int dy = cy - hcy;
            int d2 = dx * dx + dy * dy;
            if (d2 < bestDistSq) {
                bestDistSq = d2;
                bestPile = hb.pileIdx;
            }
        }
        return bestPile;
    }

    bool handleMouseMove(const InputEvent& ev) {
        mouseX_ = ev.mouseX;
        mouseY_ = ev.mouseY;

        if (dragPending_ && ev.mouseButton == MouseButton::Left) {
            if (std::abs(mouseX_ - dragOriginX_) >= 1 || std::abs(mouseY_ - dragOriginY_) >= 1) {
                dragPending_ = false;
                dragging_ = true;
                clearSelection();
            }
            return true;
        }

        if (dragging_) {
            if (ev.mouseButton != MouseButton::Left) {
                // Button was released outside terminal window
                return finishDragDrop(mouseX_, mouseY_);
            }
            return true;
        }

        int prevHoverPile = hoverPile_;
        int prevHoverCard = hoverCard_;
        const CardHitbox* hb = hitTestCardAt(mouseX_, mouseY_);
        hoverPile_ = hb ? hb->pileIdx : -1;
        hoverCard_ = hb ? hb->cardIdx : -1;
        return (hoverPile_ != prevHoverPile || hoverCard_ != prevHoverCard);
    }

    bool handleMouseDown(const InputEvent& ev) {
        mouseX_ = ev.mouseX;
        mouseY_ = ev.mouseY;

        // Right-click: cancel drag or instant smart-move (matches GUI)
        if (ev.mouseButton == MouseButton::Right) {
            if (dragging_ || dragPending_) {
                cancelDrag();
                statusMessage_ = "Drag cancelled.";
                return true;
            }
            if (const CardHitbox* hb = hitTestCardAt(mouseX_, mouseY_)) {
                cursorPile_ = hb->pileIdx;
                cursorCard_ = hb->cardIdx;
                clampCursorCard();
                if (cursorPile_ >= 0 && cursorCard_ >= 0) {
                    if (board_.smartMove(static_cast<uint8_t>(cursorPile_), static_cast<size_t>(cursorCard_))) {
                        clearSelection();
                        clampCursorCard();
                        statusMessage_ = "Smart-moved card.";
                        return true;
                    }
                }
            }
            return true;
        }

        if (ev.mouseButton != MouseButton::Left) return false;

        // Check clickable UI toolbar & Eatscript sidebar buttons
        for (const auto& act : actionHotspots_) {
            if (mouseY_ == act.y && mouseX_ >= act.x && mouseX_ < act.x + act.w) {
                cancelDrag();
                if (act.isUiCommand) {
                    executeUiCommand(act.actionId);
                } else if (board_.invokeCardAction(act.actionId)) {
                    clearSelection();
                    clampCursorCard();
                    statusMessage_ = "Action: " + act.label;
                }
                return true;
            }
        }

        const CardHitbox* hb = hitTestCardAt(mouseX_, mouseY_);
        if (!hb) {
            clearSelection();
            cancelDrag();
            return true;
        }

        // Detect double-click (native or timing-based within 380ms on same card)
        auto now = std::chrono::steady_clock::now();
        float sinceLastMs = std::chrono::duration<float, std::milli>(now - lastClickTime_).count();
        bool isDouble = ev.doubleClick ||
            (sinceLastMs < 380.0f && lastClickPile_ == hb->pileIdx && lastClickCard_ == hb->cardIdx);
        lastClickTime_ = now;
        lastClickPile_ = hb->pileIdx;
        lastClickCard_ = hb->cardIdx;

        cursorPile_ = hb->pileIdx;
        cursorCard_ = hb->cardIdx;
        clampCursorCard();

        const auto& piles = board_.piles();
        if (cursorPile_ < 0 || cursorPile_ >= static_cast<int>(piles.size())) return true;
        const auto& p = piles[static_cast<size_t>(cursorPile_)];

        // Double-click -> instant smartMove (just like desktop GUI)
        if (isDouble && p.type != PileType::Stock && !p.cards.empty() && cursorCard_ >= 0) {
            cancelDrag();
            if (board_.smartMove(static_cast<uint8_t>(cursorPile_), static_cast<size_t>(cursorCard_))) {
                clearSelection();
                clampCursorCard();
                statusMessage_ = "Smart-moved card.";
                return true;
            }
        }

        // Start potential drag if pressing a face-up, unblocked card (and not clicking a destination for an existing selection)
        if (selectedPile_ < 0 && p.type != PileType::Stock && !p.cards.empty() && cursorCard_ >= 0) {
            const Card& c = p.cards[static_cast<size_t>(cursorCard_)];
            if (c.faceUp && !board_.isCardBlocked(static_cast<size_t>(cursorPile_), static_cast<size_t>(cursorCard_))) {
                dragPending_ = true;
                dragging_ = false;
                dragPile_ = cursorPile_;
                dragCard_ = cursorCard_;
                dragOriginX_ = mouseX_;
                dragOriginY_ = mouseY_;
                dragGrabOffsetX_ = std::clamp(mouseX_ - hb->x, 0, cardWidth() - 1);
                dragGrabOffsetY_ = std::clamp(mouseY_ - hb->y, 0, cardHeight() - 1);
                return true;
            }
        }

        // Otherwise immediate click activation (Stock draw, dropping onto target pile, or scripted click)
        activateCursor();
        return true;
    }

    bool handleMouseUp(const InputEvent& ev) {
        if (ev.mouseButton != MouseButton::Left) return false;
        mouseX_ = ev.mouseX;
        mouseY_ = ev.mouseY;

        if (dragging_) {
            return finishDragDrop(mouseX_, mouseY_);
        }

        if (dragPending_) {
            // Released without dragging -> treat as normal single click!
            int p = dragPile_;
            int c = dragCard_;
            cancelDrag();
            cursorPile_ = p;
            cursorCard_ = c;
            clampCursorCard();
            activateCursor();
            return true;
        }
        return false;
    }

    bool finishDragDrop(int mx, int my) {
        int fromPile = dragPile_;
        int fromCard = dragCard_;
        int dropCenterX = mx - dragGrabOffsetX_ + cardWidth() / 2;
        int dropCenterY = my - dragGrabOffsetY_ + cardHeight() / 2;
        cancelDrag();

        if (fromPile < 0 || fromCard < 0) return true;

        int targetPile = findNearestDropPile(dropCenterX, dropCenterY, fromPile, fromCard);
        if (targetPile < 0 || targetPile == fromPile) {
            statusMessage_ = "Returned card.";
            return true;
        }

        const auto& piles = board_.piles();
        bool ok = false;
        if (board_.isPyramidGame()) {
            uint8_t foundIdx = 0;
            for (size_t i = 0; i < piles.size(); ++i) {
                if (piles[i].type == PileType::Foundation) {
                    foundIdx = static_cast<uint8_t>(i);
                    break;
                }
            }
            ok = board_.executePyramidPair(static_cast<uint8_t>(fromPile),
                                           static_cast<uint8_t>(targetPile),
                                           foundIdx);
        }
        if (!ok && board_.hasScriptCanTarget() && !piles[static_cast<size_t>(targetPile)].cards.empty()) {
            size_t toCardIdx = piles[static_cast<size_t>(targetPile)].cards.size() - 1;
            ok = board_.executeCardTarget(static_cast<uint8_t>(fromPile),
                                          static_cast<size_t>(fromCard),
                                          static_cast<uint8_t>(targetPile),
                                          toCardIdx,
                                          true);
        }
        if (!ok) {
            ok = board_.executeMove(static_cast<uint8_t>(fromPile),
                                    static_cast<size_t>(fromCard),
                                    static_cast<uint8_t>(targetPile),
                                    true);
        }

        if (ok) {
            cursorPile_ = targetPile;
            clampCursorCard();
            statusMessage_ = "Moved to " + pileShortTag(board_.piles()[static_cast<size_t>(targetPile)], targetPile) + ".";
        } else {
            statusMessage_ = "Illegal drop.";
        }
        return true;
    }

    void executeUiCommand(const std::string& cmd) {
        if (cmd == "ui_games") {
            overlay_ = OverlayMode::GameBrowser;
            browserFilter_.clear();
            refreshBrowserList();
        } else if (cmd == "ui_undo") {
            handleCharKey('u');
        } else if (cmd == "ui_redo") {
            handleCharKey('r');
        } else if (cmd == "ui_hint") {
            handleCharKey('t');
        } else if (cmd == "ui_auto") {
            handleCharKey('a');
        } else if (cmd == "ui_deck") {
            handleCharKey('v');
        } else if (cmd == "ui_new") {
            handleCharKey('n');
        } else if (cmd == "ui_cmd") {
            openCommandPalette("");
        } else if (cmd == "ui_stats") {
            overlay_ = OverlayMode::Stats;
        } else if (cmd == "ui_help") {
            overlay_ = OverlayMode::Help;
        } else if (cmd == "ap_play_pause") {
            if (autoPlay_.isActive()) {
                autoPlay_.togglePlayPause(&board_);
            }
        } else if (cmd == "ap_restart") {
            if (autoPlay_.isActive()) {
                autoPlay_.restart(board_);
            }
        } else if (cmd == "ap_step_back") {
            if (autoPlay_.isActive()) {
                autoPlay_.stepBackward(board_);
            }
        } else if (cmd == "ap_step_fwd") {
            if (autoPlay_.isActive()) {
                autoPlay_.stepForward(board_);
            }
        } else if (cmd == "ap_jump_end") {
            if (autoPlay_.isActive()) {
                autoPlay_.jumpToEnd(board_);
            }
        } else if (cmd == "ap_speed") {
            if (autoPlay_.isActive()) {
                autoPlay_.cycleSpeed();
                autoPlayProfile(autoPlay_.activeContext()).speed = autoPlay_.speed();
                statusMessage_ = std::string(autoPlayContextLabel(autoPlay_.activeContext())) +
                                 " speed: " + autoPlay_.speedLabel();
            }
        } else if (cmd == "ap_fx_toggle") {
            if (autoPlay_.isActive()) {
                auto& prof = autoPlayProfile(autoPlay_.activeContext());
                prof.fxEnabled = !prof.fxEnabled;
                statusMessage_ = std::string(autoPlayContextLabel(autoPlay_.activeContext())) +
                                 " FX: " + (prof.fxEnabled ? "ON" : "OFF");
            }
        } else if (cmd == "ap_stop") {
            autoPlay_.stop();
            prevAutoPlayActive_ = false;
            statusMessage_ = "Auto-Play stopped.";
        }
    }

    void handleCharKey(char32_t ch) {
        switch (ch) {
            case 'q':
            case 'Q':
                running_ = false;
                return;
            case 'h':
                moveCursorPile(-1);
                return;
            case 'l':
                moveCursorPile(+1);
                return;
            case 'k':
                moveCursorCard(-1);
                return;
            case 'j':
                moveCursorCard(+1);
                return;
            case ' ':
                activateCursor();
                return;
            case 'd':
            case 'D':
                clearSelection();
                board_.clearHint();
                if (board_.drawFromStock()) {
                    clampCursorCard();
                    statusMessage_ = "Drew from stock.";
                } else {
                    statusMessage_ = "Cannot draw from stock.";
                }
                return;
            case 's':
            case 'S':
                if (cursorPile_ >= 0) {
                    const auto& p = board_.piles()[static_cast<size_t>(cursorPile_)];
                    if (p.type == PileType::Stock) {
                        if (board_.drawFromStock()) statusMessage_ = "Drew from stock.";
                        return;
                    }
                    if (!p.cards.empty() && cursorCard_ >= 0) {
                        board_.clearHint();
                        if (board_.smartMove(static_cast<uint8_t>(cursorPile_), static_cast<size_t>(cursorCard_))) {
                            clearSelection();
                            clampCursorCard();
                            statusMessage_ = "Smart-moved card.";
                        } else {
                            statusMessage_ = "No smart-move available for that card.";
                        }
                    }
                }
                return;
            case 'a':
                clearSelection();
                if (board_.stepAutoFoundation()) {
                    clampCursorCard();
                    statusMessage_ = "Promoted card to foundation.";
                } else {
                    statusMessage_ = "No auto-foundation moves available.";
                }
                return;
            case 'A':
                enterScreensaver();
                return;
            case 'p':
            case 'P':
                if (autoPlay_.isActive()) {
                    autoPlay_.togglePlayPause(&board_);
                } else {
                    startSolverAutoPlay();
                }
                return;
            case 'f':
            case 'F':
                if (autoPlay_.isActive()) {
                    autoPlay_.cycleSpeed();
                    autoPlayProfile(autoPlay_.activeContext()).speed = autoPlay_.speed();
                    statusMessage_ = std::string(autoPlayContextLabel(autoPlay_.activeContext())) +
                                     " speed: " + autoPlay_.speedLabel();
                }
                return;
            case '[':
                if (autoPlay_.isActive()) {
                    autoPlay_.stepBackward(board_);
                }
                return;
            case ']':
                if (autoPlay_.isActive()) {
                    autoPlay_.stepForward(board_);
                }
                return;
            case 'H':
                toggleHistoryMode();
                return;
            case 'z':
            case 'Z':
            case 'u':
            case 'U':
                clearSelection();
                board_.clearHint();
                if (board_.undo()) {
                    ++matchUndos_;
                    clampCursorCard();
                    statusMessage_ = "Undo.";
                } else {
                    statusMessage_ = "Nothing to undo.";
                }
                return;
            case 'y':
            case 'Y':
            case 'r':
                clearSelection();
                board_.clearHint();
                if (board_.redo()) {
                    clampCursorCard();
                    statusMessage_ = "Redo.";
                } else {
                    statusMessage_ = "Nothing to redo.";
                }
                return;
            case 'R':
                if (!screensaverActive_ && !matchRecorded_ && board_.moveCount() > 0u) {
                    recordCurrentMatch(MatchOutcome::Abandoned);
                }
                matchRecorded_ = false;
                matchUndos_ = 0u;
                matchHints_ = 0u;
                matchUsedAutoPlay_ = false;
                board_.restartDeal();
                recomputeBoardLayoutForViewport();
                clearSelection();
                clampCursorCard();
                statusMessage_ = "Restarted Seed #" + std::to_string(board_.seed());
                return;
            case 'n':
                dealNewHand(false);
                return;
            case 'N':
                dealNewHand(true);
                return;
            case 't':
            case 'T': {
                HintMove hm = board_.findBestHint();
                if (hm.valid) {
                    ++matchHints_;
                    cursorPile_ = hm.fromPile;
                    cursorCard_ = hm.cardIndex;
                    clampCursorCard();
                    statusMessage_ = "Hint: " + pileShortTag(board_.piles()[hm.fromPile], hm.fromPile) +
                                     " -> " + pileShortTag(board_.piles()[hm.toPile], hm.toPile);
                } else {
                    statusMessage_ = "No hints found.";
                }
                return;
            }
            case 'i':
            case 'I':
                overlay_ = OverlayMode::Stats;
                return;
            case 'v':
            case 'V':
                cardStyle_ = (cardStyle_ == CardStyle::Box) ? CardStyle::UnicodeGlyph : CardStyle::Box;
                statusMessage_ = std::string("Card style: ") +
                    (cardStyle_ == CardStyle::Box ? "Box-Drawing (♠♥♦♣)" : "Unicode Playing Cards (🂡)");
                return;
            case ':':
            case '/':
                openCommandPalette("");
                return;
            case 'm':
            case 'M':
                // Instant Move Command Palette pre-seeded with "m" so typing "mjc" + Enter works directly!
                openCommandPalette("m");
                return;
            case 'g':
            case 'G':
                overlay_ = OverlayMode::GameBrowser;
                browserFilter_.clear();
                refreshBrowserList();
                return;
            case '?':
                overlay_ = OverlayMode::Help;
                return;
            default:
                break;
        }

        // Number keys 1..9 trigger Eatscript blackboard button actions if present
        if (ch >= '1' && ch <= '9') {
            size_t targetBtn = static_cast<size_t>(ch - '1');
            size_t seen = 0;
            for (const auto& act : actionHotspots_) {
                if (act.isUiCommand) continue;
                if (seen == targetBtn) {
                    if (board_.invokeCardAction(act.actionId)) {
                        clearSelection();
                        clampCursorCard();
                        statusMessage_ = "Action: " + act.label;
                    }
                    return;
                }
                ++seen;
            }
        }
    }

    void moveCursorPile(int delta) {
        const auto& piles = board_.piles();
        if (piles.empty()) return;
        int n = static_cast<int>(piles.size());
        cursorPile_ = (cursorPile_ + delta + n) % n;
        const auto& p = piles[static_cast<size_t>(cursorPile_)];
        cursorCard_ = p.cards.empty() ? -1 : static_cast<int>(p.cards.size()) - 1;
    }

    void moveCursorCard(int delta) {
        const auto& piles = board_.piles();
        if (cursorPile_ < 0 || cursorPile_ >= static_cast<int>(piles.size())) return;
        const auto& p = piles[static_cast<size_t>(cursorPile_)];
        if (p.cards.empty()) {
            cursorCard_ = -1;
            return;
        }
        int next = std::clamp(cursorCard_ + delta, 0, static_cast<int>(p.cards.size()) - 1);
        if (delta < 0 && !p.cards[static_cast<size_t>(next)].faceUp) {
            return;
        }
        cursorCard_ = next;
    }

    void activateCursor() {
        const auto& piles = board_.piles();
        if (cursorPile_ < 0 || cursorPile_ >= static_cast<int>(piles.size())) return;
        const auto& p = piles[static_cast<size_t>(cursorPile_)];
        board_.clearHint();

        if (p.type == PileType::Stock && selectedPile_ < 0) {
            if (board_.drawFromStock()) {
                clampCursorCard();
                statusMessage_ = "Drew from stock.";
            } else {
                statusMessage_ = "Stock is empty / no redeals left.";
            }
            return;
        }

        if (selectedPile_ < 0 && board_.hasScriptCardClick() && !p.cards.empty() && cursorCard_ >= 0) {
            if (board_.smartMove(static_cast<uint8_t>(cursorPile_), static_cast<size_t>(cursorCard_))) {
                clampCursorCard();
                statusMessage_ = "Played card.";
                return;
            }
        }

        if (selectedPile_ < 0) {
            if (p.cards.empty() || cursorCard_ < 0) {
                statusMessage_ = "Empty pile.";
                return;
            }
            if (board_.isCardBlocked(static_cast<size_t>(cursorPile_), static_cast<size_t>(cursorCard_))) {
                statusMessage_ = "Card is blocked.";
                return;
            }
            selectedPile_ = cursorPile_;
            selectedCard_ = cursorCard_;
            statusMessage_ = "Selected " + pileShortTag(p, cursorPile_) + " — click or press Enter on target.";
            return;
        }

        if (selectedPile_ == cursorPile_) {
            if (selectedCard_ == cursorCard_ && cursorCard_ >= 0) {
                if (board_.smartMove(static_cast<uint8_t>(cursorPile_), static_cast<size_t>(cursorCard_))) {
                    clearSelection();
                    clampCursorCard();
                    statusMessage_ = "Smart-moved card.";
                    return;
                }
            }
            clearSelection();
            statusMessage_ = "Selection cleared.";
            return;
        }

        bool ok = false;
        if (board_.isPyramidGame()) {
            uint8_t foundIdx = 0;
            for (size_t i = 0; i < piles.size(); ++i) {
                if (piles[i].type == PileType::Foundation) {
                    foundIdx = static_cast<uint8_t>(i);
                    break;
                }
            }
            ok = board_.executePyramidPair(static_cast<uint8_t>(selectedPile_),
                                           static_cast<uint8_t>(cursorPile_),
                                           foundIdx);
        }
        if (!ok && board_.hasScriptCanTarget() && !p.cards.empty() && cursorCard_ >= 0) {
            ok = board_.executeCardTarget(static_cast<uint8_t>(selectedPile_),
                                          static_cast<size_t>(selectedCard_),
                                          static_cast<uint8_t>(cursorPile_),
                                          static_cast<size_t>(cursorCard_),
                                          true);
        }
        if (!ok) {
            ok = board_.executeMove(static_cast<uint8_t>(selectedPile_),
                                    static_cast<size_t>(selectedCard_),
                                    static_cast<uint8_t>(cursorPile_),
                                    true);
        }

        if (ok) {
            clearSelection();
            clampCursorCard();
            statusMessage_ = "Moved!";
        } else {
            statusMessage_ = "Illegal move.";
        }
    }

    void setupCommandRegistry() {
        commandRegistry_.clear();

        commandRegistry_.registerCommand({
            "play.undo", "Undo Move", "Step back one move", "Z", "undo back revert move",
            CommandCategory::Play, false, nullptr,
            [this](const std::string&) { handleCharKey('z'); }
        });
        commandRegistry_.registerCommand({
            "play.redo", "Redo Move", "Step forward one undone move", "Y", "redo forward repeat move",
            CommandCategory::Play, false, nullptr,
            [this](const std::string&) { handleCharKey('y'); }
        });
        commandRegistry_.registerCommand({
            "play.draw", "Draw from Stock", "Deal next card(s) from Stock", "D", "draw stock deal",
            CommandCategory::Play, false, nullptr,
            [this](const std::string&) { handleCharKey('d'); }
        });
        commandRegistry_.registerCommand({
            "play.hint", "Show Hint", "Highlight best legal move on the board", "T", "hint help suggest move",
            CommandCategory::Play, false, nullptr,
            [this](const std::string&) { handleCharKey('t'); }
        });
        commandRegistry_.registerCommand({
            "play.auto_foundation", "Auto-Foundation Step", "Promote eligible card to Foundation", "a", "auto foundation promote",
            CommandCategory::Play, false, nullptr,
            [this](const std::string&) { handleCharKey('a'); }
        });
        commandRegistry_.registerCommand({
            "play.autoplay", "Auto-Play (Solver)", "Run Solver Auto-Play showcase (no tutorial notes)", "P", "autoplay solver bot demo play",
            CommandCategory::Play, false,
            [this]() { return autoPlay_.isActive() ? autoPlayContextLabel(autoPlay_.activeContext()) : "Off"; },
            [this](const std::string&) { handleCharKey('p'); }
        });
        commandRegistry_.registerCommand({
            "play.show_me", "Show Me Tutorial", "Guided demo with highlights and rule notes", "", "show me tutorial demo guide learn",
            CommandCategory::Play, false, nullptr,
            [this](const std::string&) { startShowMeDemo(); }
        });
        commandRegistry_.registerCommand({
            "play.history", "History Timeline Scrubber", "Step backward and forward through undo/redo history", "Shift+H", "history undo redo timeline scrub",
            CommandCategory::Play, false, nullptr,
            [this](const std::string&) { toggleHistoryMode(); }
        });
        commandRegistry_.registerCommand({
            "play.screensaver", "Enter Screensaver Mode", "Minimal full-terminal tabletop showcase", "Shift+A", "screensaver idle ambient watch",
            CommandCategory::Play, false, nullptr,
            [this](const std::string&) { enterScreensaver(); }
        });
        commandRegistry_.registerCommand({
            "play.auto_finish_toggle", "Toggle Auto-Finish", "Auto-move safe cards to foundations & finish won hands (any key/click stops)", "", "auto finish automove cascade toggle",
            CommandCategory::Play, false,
            [this]() { return autoFinishEnabled_ ? "ON" : "OFF"; },
            [this](const std::string&) {
                autoFinishEnabled_ = !autoFinishEnabled_;
                statusMessage_ = std::string("Auto-Finish: ") + (autoFinishEnabled_ ? "ON" : "OFF");
            }
        });
        commandRegistry_.registerCommand({
            "play.autoplay_speed", "Cycle Auto-Play Speed", "Cycle playback speed (1x / 2x / 4x / MAX) for active context", "F", "speed fast hyper cascade",
            CommandCategory::Play, false, nullptr,
            [this](const std::string&) { handleCharKey('f'); }
        });
        commandRegistry_.registerCommand({
            "play.autoplay_stop", "Stop Auto-Play", "Stop active Auto-Play and resume manual control", "Esc", "stop autoplay cancel",
            CommandCategory::Play, false, nullptr,
            [this](const std::string&) {
                autoPlay_.stop();
                prevAutoPlayActive_ = false;
                statusMessage_ = "Auto-Play stopped.";
            }
        });
        commandRegistry_.registerCommand({
            "play.new_deal", "New Deal", "Deal a fresh seed of the current game", "n", "new deal shuffle",
            CommandCategory::Play, false, nullptr,
            [this](const std::string&) { handleCharKey('n'); }
        });
        commandRegistry_.registerCommand({
            "play.solvable_deal", "New Curated Solvable Deal", "Deal a curated solvable seed from this game's verified pool", "Shift+N", "solvable winnable curated deal seed",
            CommandCategory::Play, false, nullptr,
            [this](const std::string&) { handleCharKey('N'); }
        });
        commandRegistry_.registerCommand({
            "play.restart", "Restart Current Deal", "Reset current seed back to move 0", "Shift+R", "restart reset replay",
            CommandCategory::Play, false, nullptr,
            [this](const std::string&) { handleCharKey('R'); }
        });
        commandRegistry_.registerCommand({
            "play.seed", "Deal Seed...", "Type 'seed <number>' to deal a specific seed", "#", "seed number deal",
            CommandCategory::Play, true, nullptr,
            [this](const std::string& arg) {
                if (!arg.empty()) {
                    try {
                        uint32_t s = static_cast<uint32_t>(std::stoul(arg));
                        if (s > 0) startGame(activeDef_, s, false, true);
                    } catch (...) {
                        statusMessage_ = "Invalid seed number.";
                    }
                }
            }
        });
        commandRegistry_.registerCommand({
            "view.deck_style", "Toggle Deck Style", "Switch between Box-Drawing (♠♥♦♣) and Unicode Cards (🂡)", "V", "deck unicode box cards visual",
            CommandCategory::View, false, nullptr,
            [this](const std::string&) { handleCharKey('v'); }
        });
        commandRegistry_.registerCommand({
            "view.game_browser", "Open Game Browser", "Browse and filter all SolEngine games", "G", "games browser switch",
            CommandCategory::Game, false, nullptr,
            [this](const std::string&) { handleCharKey('g'); }
        });
        commandRegistry_.registerCommand({
            "view.stats", "Statistics", "View win rate, streaks, best times, and move records", "I", "stats statistics records history win rate",
            CommandCategory::View, false, nullptr,
            [this](const std::string&) { overlay_ = OverlayMode::Stats; }
        });
        commandRegistry_.registerCommand({
            "view.help", "Help & Rules", "View active game rules and keybindings", "?", "help rules controls",
            CommandCategory::View, false, nullptr,
            [this](const std::string&) { overlay_ = OverlayMode::Help; }
        });
        commandRegistry_.registerCommand({
            "app.quit", "Quit SolEngine TUI", "Exit to terminal", "Q", "quit exit close",
            CommandCategory::View, false, nullptr,
            [this](const std::string&) { running_ = false; }
        });

        for (const auto& g : games_) {
            SolitaireGameDef defCopy = g;
            commandRegistry_.registerCommand({
                "game." + g.id,
                "Switch Game: " + g.name,
                g.family + " — " + g.description,
                "",
                "game play switch " + g.family + " " + g.id,
                CommandCategory::Game,
                false,
                nullptr,
                [this, defCopy](const std::string&) {
                    startGame(defCopy, defCopy.demoSeed);
                }
            });
        }

        commandRegistry_.setDynamicProvider(MoveCommandParser::makeProvider(
            &board_,
            [this](bool ok, const std::string& narration) {
                if (ok) {
                    clearSelection();
                    cancelDrag();
                    clampCursorCard();
                }
                if (!narration.empty()) {
                    statusMessage_ = narration;
                }
            }
        ));
    }

    void openCommandPalette(const std::string& initialQuery) {
        overlay_ = OverlayMode::CommandPalette;
        cmdQuery_ = initialQuery;
        cmdCursor_ = 0;
        cmdScroll_ = 0;
        refreshCommandPalette();
    }

    void refreshCommandPalette() {
        cmdMatches_ = commandRegistry_.search(cmdQuery_, CommandCategory::All);
        cmdCursor_ = std::clamp(cmdCursor_, 0, std::max(0, static_cast<int>(cmdMatches_.size()) - 1));
        cmdScroll_ = std::clamp(cmdScroll_, 0, std::max(0, static_cast<int>(cmdMatches_.size()) - 1));
    }

    void ensureCmdCursorVisible(int listH) {
        if (listH <= 0) return;
        if (cmdCursor_ < cmdScroll_) cmdScroll_ = cmdCursor_;
        if (cmdCursor_ >= cmdScroll_ + listH) cmdScroll_ = cmdCursor_ - listH + 1;
        int maxScroll = std::max(0, static_cast<int>(cmdMatches_.size()) - listH);
        cmdScroll_ = std::clamp(cmdScroll_, 0, maxScroll);
    }

    void executeSelectedCommand() {
        if (cmdCursor_ < 0 || cmdCursor_ >= static_cast<int>(cmdMatches_.size())) return;
        const auto match = cmdMatches_[static_cast<size_t>(cmdCursor_)];
        if (!match.command) return;
        std::string id = match.command->id;
        std::string arg = match.extractedArg;
        overlay_ = OverlayMode::None;
        commandRegistry_.executeById(id, arg);
    }

    bool handleCommandPaletteEvent(const InputEvent& ev) {
        const int listH = std::max(1, (cmdModalH_ - 6) / 2);
        const int total = static_cast<int>(cmdMatches_.size());
        const int maxScroll = std::max(0, total - listH);

        switch (ev.key) {
            case KeyCode::Escape:
                overlay_ = OverlayMode::None;
                return true;
            case KeyCode::Tab:
                cycleBrowserSort();
                return true;
            case KeyCode::Up:
                if (total > 0) {
                    cmdCursor_ = (cmdCursor_ - 1 + total) % total;
                    ensureCmdCursorVisible(listH);
                }
                return true;
            case KeyCode::Down:
                if (total > 0) {
                    cmdCursor_ = (cmdCursor_ + 1) % total;
                    ensureCmdCursorVisible(listH);
                }
                return true;
            case KeyCode::PageUp:
                if (total > 0) {
                    cmdCursor_ = std::max(0, cmdCursor_ - listH);
                    ensureCmdCursorVisible(listH);
                }
                return true;
            case KeyCode::PageDown:
                if (total > 0) {
                    cmdCursor_ = std::min(total - 1, cmdCursor_ + listH);
                    ensureCmdCursorVisible(listH);
                }
                return true;
            case KeyCode::MouseWheelUp:
                if (total > 0) {
                    cmdScroll_ = std::clamp(cmdScroll_ - 2, 0, maxScroll);
                    cmdCursor_ = std::clamp(cmdCursor_, cmdScroll_, std::min(total - 1, cmdScroll_ + listH - 1));
                }
                return true;
            case KeyCode::MouseWheelDown:
                if (total > 0) {
                    cmdScroll_ = std::clamp(cmdScroll_ + 2, 0, maxScroll);
                    cmdCursor_ = std::clamp(cmdCursor_, cmdScroll_, std::min(total - 1, cmdScroll_ + listH - 1));
                }
                return true;
            case KeyCode::MouseMove:
                for (const auto& r : browserRows_) {
                    if ((ev.mouseY == r.y || ev.mouseY == r.y + 1) && ev.mouseX >= r.x && ev.mouseX < r.x + r.w) {
                        if (cmdCursor_ != r.filteredIdx) {
                            cmdCursor_ = r.filteredIdx;
                            return true;
                        }
                        return false;
                    }
                }
                return false;
            case KeyCode::MouseDown:
                if (ev.mouseButton == MouseButton::Left) {
                    for (const auto& r : browserRows_) {
                        if ((ev.mouseY == r.y || ev.mouseY == r.y + 1) && ev.mouseX >= r.x && ev.mouseX < r.x + r.w) {
                            cmdCursor_ = r.filteredIdx;
                            executeSelectedCommand();
                            return true;
                        }
                    }
                    if (ev.mouseX < cmdModalX_ || ev.mouseX >= cmdModalX_ + cmdModalW_ ||
                        ev.mouseY < cmdModalY_ || ev.mouseY >= cmdModalY_ + cmdModalH_) {
                        overlay_ = OverlayMode::None;
                        return true;
                    }
                }
                return false;
            case KeyCode::Backspace:
                if (!cmdQuery_.empty()) {
                    cmdQuery_.pop_back();
                    cmdCursor_ = 0;
                    cmdScroll_ = 0;
                    refreshCommandPalette();
                    return true;
                }
                return false;
            case KeyCode::Enter:
                executeSelectedCommand();
                return true;
            case KeyCode::Char:
                if (ev.ch >= 32 && ev.ch < 127) {
                    cmdQuery_.push_back(static_cast<char>(ev.ch));
                    cmdCursor_ = 0;
                    cmdScroll_ = 0;
                    refreshCommandPalette();
                    return true;
                }
                return false;
            default:
                break;
        }
        return false;
    }

    void renderCommandPalette(int W, int H) {
        cmdModalW_ = std::min(76, W - 4);
        cmdModalH_ = std::min(28, std::max(14, H - 4));
        cmdModalX_ = (W - cmdModalW_) / 2;
        cmdModalY_ = (H - cmdModalH_) / 2;

        screen_.fillRect(cmdModalX_, cmdModalY_, cmdModalW_, cmdModalH_, U' ', pal_.textPrimary, pal_.panelBg);
        screen_.drawBox(cmdModalX_, cmdModalY_, cmdModalW_, cmdModalH_, pal_.selectBorder, pal_.panelBg, true, true);
        screen_.drawText(cmdModalX_ + 2, cmdModalY_, " COMMAND & MOVE PALETTE (Ctrl+K / m) ",
                         pal_.selectBorder, pal_.panelBg, static_cast<uint8_t>(TextAttr::Bold));

        std::string prompt = "> " + cmdQuery_ + "_";
        screen_.fillRect(cmdModalX_ + 2, cmdModalY_ + 2, cmdModalW_ - 4, 1, U' ', pal_.textPrimary, pal_.barBg);
        screen_.drawText(cmdModalX_ + 3, cmdModalY_ + 2, prompt, pal_.cursorBorder, pal_.barBg, static_cast<uint8_t>(TextAttr::Bold), cmdModalW_ - 6);

        const int listH = std::max(1, (cmdModalH_ - 6) / 2);
        const int total = static_cast<int>(cmdMatches_.size());
        const int maxScroll = std::max(0, total - listH);
        cmdScroll_ = std::clamp(cmdScroll_, 0, maxScroll);

        for (int row = 0; row < listH; ++row) {
            int idx = cmdScroll_ + row;
            if (idx >= total) break;
            const auto& m = cmdMatches_[static_cast<size_t>(idx)];
            if (!m.command) continue;

            bool sel = (idx == cmdCursor_);
            Color bg = sel ? pal_.cursorBorder : pal_.panelBg;
            Color fg = sel ? pal_.barBg : pal_.textPrimary;
            Color subFg = sel ? pal_.barBg : pal_.textMuted;
            int ry = cmdModalY_ + 4 + row * 2;

            screen_.fillRect(cmdModalX_ + 2, ry, cmdModalW_ - 5, 2, U' ', fg, bg);
            screen_.drawText(cmdModalX_ + 3, ry, m.command->title, fg, bg, static_cast<uint8_t>(TextAttr::Bold), cmdModalW_ - 18);
            if (!m.command->shortcut.empty()) {
                std::string sc = "[" + m.command->shortcut + "]";
                int sx = cmdModalX_ + cmdModalW_ - 4 - static_cast<int>(sc.size());
                screen_.drawText(sx, ry, sc, sel ? pal_.barBg : pal_.selectBorder, bg, static_cast<uint8_t>(TextAttr::Bold));
            }
            screen_.drawText(cmdModalX_ + 3, ry + 1, m.command->subtitle, subFg, bg, 0, cmdModalW_ - 7);
            browserRows_.push_back(BrowserRowHitbox{cmdModalX_ + 2, ry, cmdModalW_ - 5, idx});
        }

        if (total == 0) {
            screen_.drawText(cmdModalX_ + 3, cmdModalY_ + 5,
                             "Try: mjc, m10d, mjc qh, mjc f, 'move jack of clubs', 'where is as', 'draw'",
                             pal_.textMuted, pal_.panelBg, 0, cmdModalW_ - 6);
        }

        std::string hintFooter = " Try: mjc │ m10d │ mjc qh │ 'move jack of clubs' │ 'where is as' │ Enter to run ";
        screen_.drawText(cmdModalX_ + 2, cmdModalY_ + cmdModalH_ - 1, hintFooter,
                         pal_.textMuted, pal_.panelBg, 0, cmdModalW_ - 4);
    }

    void cycleBrowserSort() {
        static constexpr GameSortMode kOrder[] = {
            GameSortMode::NameAsc,
            GameSortMode::PopularityDesc,
            GameSortMode::FamilyAsc,
            GameSortMode::SkillDesc,
            GameSortMode::DecksAsc,
            GameSortMode::InventorAsc
        };
        constexpr size_t kCount = sizeof(kOrder) / sizeof(kOrder[0]);
        size_t idx = 0;
        for (size_t i = 0; i < kCount; ++i) {
            if (kOrder[i] == browserSort_) { idx = i; break; }
        }
        browserSort_ = kOrder[(idx + 1) % kCount];
        refreshBrowserList();
    }

    void refreshBrowserList() {
        // Use GameRegistry::search so queries match name, id, family, inventors, tags, and aliases
        auto matched = GameRegistry::instance().search(browserFilter_);
        std::sort(matched.begin(), matched.end(), [this](const SolitaireGameDef& a, const SolitaireGameDef& b) {
            switch (browserSort_) {
                case GameSortMode::PopularityDesc:
                    if (a.popularity != b.popularity) return a.popularity > b.popularity;
                    return naturalCompare(a.name, b.name) < 0;
                case GameSortMode::FamilyAsc: {
                    int fc = naturalCompare(a.family, b.family);
                    if (fc != 0) return fc < 0;
                    return naturalCompare(a.name, b.name) < 0;
                }
                case GameSortMode::SkillDesc:
                    if (a.skillLevel != b.skillLevel) return a.skillLevel > b.skillLevel;
                    return naturalCompare(a.name, b.name) < 0;
                case GameSortMode::DecksAsc:
                    if (a.decks != b.decks) return a.decks < b.decks;
                    return naturalCompare(a.name, b.name) < 0;
                case GameSortMode::InventorAsc: {
                    int ic = naturalCompare(a.inventorSort, b.inventorSort);
                    if (ic != 0) return ic < 0;
                    return naturalCompare(a.name, b.name) < 0;
                }
                case GameSortMode::NameAsc:
                default:
                    return naturalCompare(a.name, b.name) < 0;
            }
        });
        browserFilteredDefs_ = std::move(matched);
        filteredGames_.clear();
        filteredGames_.reserve(browserFilteredDefs_.size());
        for (size_t i = 0; i < browserFilteredDefs_.size(); ++i) {
            filteredGames_.push_back(i);
        }
        browserCursor_ = std::clamp(browserCursor_, 0, std::max(0, static_cast<int>(browserFilteredDefs_.size()) - 1));
        browserScroll_ = std::clamp(browserScroll_, 0, std::max(0, static_cast<int>(browserFilteredDefs_.size()) - 1));
    }

    void ensureBrowserCursorVisible(int listH) {
        if (listH <= 0) return;
        if (browserCursor_ < browserScroll_) browserScroll_ = browserCursor_;
        if (browserCursor_ >= browserScroll_ + listH) browserScroll_ = browserCursor_ - listH + 1;
        int maxScroll = std::max(0, static_cast<int>(filteredGames_.size()) - listH);
        browserScroll_ = std::clamp(browserScroll_, 0, maxScroll);
    }

    bool handleBrowserEvent(const InputEvent& ev) {
        const bool twoCol = (screen_.width() >= 92);
        const int rowsPerCol = std::max(1, browserModalH_ - 6);
        const int listH = twoCol ? (rowsPerCol * 2) : rowsPerCol;
        const int total = static_cast<int>(filteredGames_.size());
        const int maxScroll = std::max(0, total - listH);

        switch (ev.key) {
            case KeyCode::Escape:
                overlay_ = OverlayMode::None;
                return true;
            case KeyCode::Tab:
                cycleBrowserSort();
                return true;
            case KeyCode::Left:
                if (twoCol && total > 0) {
                    browserCursor_ = std::max(0, browserCursor_ - rowsPerCol);
                    ensureBrowserCursorVisible(listH);
                }
                return true;
            case KeyCode::Right:
                if (twoCol && total > 0) {
                    browserCursor_ = std::min(total - 1, browserCursor_ + rowsPerCol);
                    ensureBrowserCursorVisible(listH);
                }
                return true;
            case KeyCode::Up:
                if (total > 0) {
                    browserCursor_ = (browserCursor_ - 1 + total) % total;
                    ensureBrowserCursorVisible(listH);
                }
                return true;
            case KeyCode::Down:
                if (total > 0) {
                    browserCursor_ = (browserCursor_ + 1) % total;
                    ensureBrowserCursorVisible(listH);
                }
                return true;
            case KeyCode::PageUp:
                if (total > 0) {
                    browserCursor_ = std::max(0, browserCursor_ - listH);
                    ensureBrowserCursorVisible(listH);
                }
                return true;
            case KeyCode::PageDown:
                if (total > 0) {
                    browserCursor_ = std::min(total - 1, browserCursor_ + listH);
                    ensureBrowserCursorVisible(listH);
                }
                return true;
            case KeyCode::Home:
                if (total > 0) {
                    browserCursor_ = 0;
                    browserScroll_ = 0;
                }
                return true;
            case KeyCode::End:
                if (total > 0) {
                    browserCursor_ = total - 1;
                    ensureBrowserCursorVisible(listH);
                }
                return true;
            case KeyCode::MouseWheelUp:
                if (total > 0) {
                    browserScroll_ = std::clamp(browserScroll_ - 3, 0, maxScroll);
                    browserCursor_ = std::clamp(browserCursor_, browserScroll_, std::min(total - 1, browserScroll_ + listH - 1));
                }
                return true;
            case KeyCode::MouseWheelDown:
                if (total > 0) {
                    browserScroll_ = std::clamp(browserScroll_ + 3, 0, maxScroll);
                    browserCursor_ = std::clamp(browserCursor_, browserScroll_, std::min(total - 1, browserScroll_ + listH - 1));
                }
                return true;
            case KeyCode::MouseMove:
                for (const auto& r : browserRows_) {
                    if (ev.mouseY == r.y && ev.mouseX >= r.x && ev.mouseX < r.x + r.w) {
                        if (browserCursor_ != r.filteredIdx) {
                            browserCursor_ = r.filteredIdx;
                            return true;
                        }
                        return false;
                    }
                }
                return false;
            case KeyCode::MouseDown:
                if (ev.mouseButton == MouseButton::Left) {
                    if (ev.mouseY == browserSortRectY_ &&
                        ev.mouseX >= browserSortRectX_ &&
                        ev.mouseX < browserSortRectX_ + browserSortRectW_) {
                        cycleBrowserSort();
                        return true;
                    }
                    for (const auto& r : browserRows_) {
                        if (ev.mouseY == r.y && ev.mouseX >= r.x && ev.mouseX < r.x + r.w) {
                            browserCursor_ = r.filteredIdx;
                            const auto& def = browserFilteredDefs_[static_cast<size_t>(browserCursor_)];
                            startGame(def, def.demoSeed, !def.demoSeeds.empty(), false);
                            overlay_ = OverlayMode::None;
                            return true;
                        }
                    }
                    // Click outside modal closes it
                    if (ev.mouseX < browserModalX_ || ev.mouseX >= browserModalX_ + browserModalW_ ||
                        ev.mouseY < browserModalY_ || ev.mouseY >= browserModalY_ + browserModalH_) {
                        overlay_ = OverlayMode::None;
                        return true;
                    }
                }
                return false;
            case KeyCode::Backspace:
                if (!browserFilter_.empty()) {
                    browserFilter_.pop_back();
                    refreshBrowserList();
                    return true;
                }
                return false;
            case KeyCode::Enter:
                if (browserCursor_ >= 0 && browserCursor_ < static_cast<int>(browserFilteredDefs_.size())) {
                    const auto& def = browserFilteredDefs_[static_cast<size_t>(browserCursor_)];
                    startGame(def, def.demoSeed, !def.demoSeeds.empty(), false);
                    overlay_ = OverlayMode::None;
                    return true;
                }
                return false;
            case KeyCode::Char:
                if (ev.ch >= 32 && ev.ch < 127) {
                    browserFilter_.push_back(static_cast<char>(ev.ch));
                    refreshBrowserList();
                    return true;
                }
                return false;
            default:
                break;
        }
        return false;
    }

    // -------------------------------------------------------------------------
    // Rendering
    // -------------------------------------------------------------------------
    void render() {
        hitboxes_.clear();
        actionHotspots_.clear();
        browserRows_.clear();

        const int W = screen_.width();
        const int H = screen_.height();
        screen_.clear(pal_.feltBg, pal_.textPrimary);

        if (!screensaverActive_) {
            renderTopBar(W);
        }

        const bool hasSidebar = !screensaverActive_ && hasSidebarVisible();
        const int sidebarW = hasSidebar ? 26 : 0;
        const int boardW = W - sidebarW;
        const int boardY = screensaverActive_ ? 0 : 2;
        const int boardH = screensaverActive_ ? std::max(8, H) : std::max(8, H - 4);

        if (useProjected2DLayout()) {
            renderProjectedBoard(1, boardY, boardW - 2, boardH);
        } else {
            renderColumnBoard(1, boardY, boardW - 2, boardH);
        }

        if (hasSidebar) {
            renderSidebar(boardW, boardY, sidebarW, boardH);
        }

        // Floating dragged card stack rendered on top of the board (GUI parity!)
        if (dragging_) {
            renderDraggedStack();
        }

        if (!screensaverActive_) {
            renderBottomBar(W, H);
        }

        if (overlay_ == OverlayMode::GameBrowser) {
            renderGameBrowser(W, H);
        } else if (overlay_ == OverlayMode::CommandPalette) {
            renderCommandPalette(W, H);
        } else if (overlay_ == OverlayMode::Help) {
            renderHelpOverlay(W, H);
        } else if (overlay_ == OverlayMode::Stats) {
            renderStatsOverlay(W, H);
        }
    }

    void addToolbarButton(int& x, int y, const std::string& label, const std::string& cmdId, int maxX) {
        int w = static_cast<int>(label.size()) + 2;
        if (x + w > maxX) return;
        bool hov = (mouseY_ == y && mouseX_ >= x && mouseX_ < x + w);
        Color bg = hov ? pal_.cursorBorder : pal_.feltAccent;
        Color fg = hov ? pal_.barBg : pal_.textPrimary;
        screen_.fillRect(x, y, w, 1, U' ', fg, bg);
        screen_.drawText(x + 1, y, label, fg, bg, hov ? static_cast<uint8_t>(TextAttr::Bold) : 0);
        actionHotspots_.push_back(ActionHotspot{x, y, w, cmdId, label, true});
        x += w + 1;
    }

    void renderTopBar(int W) {
        screen_.fillRect(0, 0, W, 1, U' ', pal_.textPrimary, pal_.barBg);
        std::string title = " ♠ SOLENGINE  │  " + activeDef_.name + " (#" + std::to_string(board_.seed()) + ")";
        screen_.drawText(0, 0, title, pal_.textPrimary, pal_.barBg, static_cast<uint8_t>(TextAttr::Bold), W - 32);

        std::ostringstream stats;
        stats << "Score:" << board_.score()
              << "  Moves:" << board_.moveCount()
              << "  " << formatTime(board_.elapsedSeconds()) << " ";
        std::string s = stats.str();
        int sx = std::max(0, W - static_cast<int>(s.size()));
        screen_.drawText(sx, 0, s, pal_.selectBorder, pal_.barBg, static_cast<uint8_t>(TextAttr::Bold));

        // Row 1: Victory/Defeat banner OR clickable GUI-style quick toolbar
        GameStatus st = board_.gameStatus();
        if (st == GameStatus::Victory) {
            std::string msg = " ★ VICTORY! Click [New] or press [n] New Deal / [g] Switch Game ★ ";
            int mx = std::max(0, (W - static_cast<int>(msg.size())) / 2);
            screen_.drawText(mx, 1, msg, pal_.barBg, pal_.victoryFg, static_cast<uint8_t>(TextAttr::Bold));
        } else if (st == GameStatus::Defeat) {
            std::string msg = " ✕ DEFEAT — Press [u] Undo, [R] Restart, or [n] New Deal ";
            int mx = std::max(0, (W - static_cast<int>(msg.size())) / 2);
            screen_.drawText(mx, 1, msg, pal_.barBg, pal_.defeatFg, static_cast<uint8_t>(TextAttr::Bold));
        } else {
            int bx = 1;
            addToolbarButton(bx, 1, "Games", "ui_games", W - 1);
            addToolbarButton(bx, 1, "Cmd", "ui_cmd", W - 1);
            addToolbarButton(bx, 1, "Undo", "ui_undo", W - 1);
            addToolbarButton(bx, 1, "Redo", "ui_redo", W - 1);
            addToolbarButton(bx, 1, "Hint", "ui_hint", W - 1);
            addToolbarButton(bx, 1, "Auto", "ui_auto", W - 1);
            addToolbarButton(bx, 1, cardStyle_ == CardStyle::Box ? "Deck:Box" : "Deck:🂡", "ui_deck", W - 1);
            addToolbarButton(bx, 1, "New", "ui_new", W - 1);
            addToolbarButton(bx, 1, "Stats", "ui_stats", W - 1);
            addToolbarButton(bx, 1, "?", "ui_help", W - 1);
        }
    }

    void renderBottomBar(int W, int H) {
        const AutoPlayProfile& apProf = activeAutoPlayProfile();
        const bool showApBar = autoPlay_.isActive() && apProf.showTransportBar;

        screen_.fillRect(0, H - 2, W, 1, U' ', pal_.textMuted, pal_.feltAccent);
        std::string statusLine = statusMessage_;
        if (autoPlay_.isActive()) {
            const std::string& ruleNote = autoPlay_.activeAutoRuleNote();
            if (apProf.fxEnabled && apProf.fxRuleNotes && !ruleNote.empty()) {
                statusLine = std::string(autoPlayContextLabel(autoPlay_.activeContext())) + " │ " + ruleNote;
            } else {
                statusLine = autoPlay_.getStatusText();
                if (autoPlay_.isAutoFinishMode()) {
                    statusLine += "  (any key or click to stop)";
                }
            }
        }
        screen_.drawText(1, H - 2, statusLine, pal_.textPrimary, pal_.feltAccent, 0, W - 2);

        screen_.fillRect(0, H - 1, W, 1, U' ', pal_.textMuted, pal_.barBg);
        if (showApBar) {
            int bx = 1;
            const std::string ctxTag = std::string(autoPlayContextLabel(autoPlay_.activeContext())) + ":";
            screen_.drawText(bx, H - 1, ctxTag, pal_.selectBorder, pal_.barBg, static_cast<uint8_t>(TextAttr::Bold));
            bx += static_cast<int>(ctxTag.size()) + 1;
            addToolbarButton(bx, H - 1, autoPlay_.isPlaying() ? "Pause" : "Play", "ap_play_pause", W - 1);
            addToolbarButton(bx, H - 1, "|<", "ap_restart", W - 1);
            addToolbarButton(bx, H - 1, "<", "ap_step_back", W - 1);
            addToolbarButton(bx, H - 1, ">", "ap_step_fwd", W - 1);
            addToolbarButton(bx, H - 1, ">|", "ap_jump_end", W - 1);
            addToolbarButton(bx, H - 1, std::string("Spd:") + autoPlay_.speedLabel(), "ap_speed", W - 1);
            addToolbarButton(bx, H - 1, apProf.fxEnabled ? "FX:ON" : "FX:OFF", "ap_fx_toggle", W - 1);
            addToolbarButton(bx, H - 1, "Stop", "ap_stop", W - 1);
        } else {
            std::string keys = " [p] Auto-Play │ [Shift+H] History │ [Shift+A] Screensaver │ [Ctrl+K/:] Cmd │ [z/y] Undo/Redo │ [s] Smart │ [g] Games │ [?] Help";
            screen_.drawText(0, H - 1, keys, pal_.textMuted, pal_.barBg, 0, W);
        }
    }

    bool isAutoPlayFocusCard(int pileIdx, int cardIdx, bool isTop) const noexcept {
        if (!autoPlay_.isActive()) return false;
        const auto& prof = activeAutoPlayProfile();
        if (!prof.fxEnabled || !prof.fxOutline) return false;
        const SolverMove* mv = autoPlay_.peekNextMove();
        if (!mv) return false;
        if (mv->fromPile == pileIdx && (cardIdx < 0 || cardIdx >= static_cast<int>(mv->cardIndex))) return true;
        if (mv->toPile == pileIdx && (cardIdx < 0 || isTop)) return true;
        return false;
    }

    bool isAutoPlayDimmedCard(int pileIdx, int cardIdx, bool isTop) const noexcept {
        if (!autoPlay_.isActive()) return false;
        const auto& prof = activeAutoPlayProfile();
        if (!prof.fxEnabled || !prof.fxDim) return false;
        const SolverMove* mv = autoPlay_.peekNextMove();
        if (!mv) return false;
        return !isAutoPlayFocusCard(pileIdx, cardIdx, isTop);
    }

    void drawCardFull(int x, int y, const Card& c, int pileIdx, int cardIdx, int zOrder,
                      bool isCursor, bool isHover, bool isSelected, bool isDropOk, bool isHint, bool isBlocked,
                      bool recordHitbox = true) {
        if (isAutoPlayFocusCard(pileIdx, cardIdx, true)) isHint = true;
        if (isAutoPlayDimmedCard(pileIdx, cardIdx, true)) isBlocked = true;
        const int cw = cardWidth();
        const int ch = cardHeight();

        Color border = pal_.cardBorder;
        bool doubleLine = false;
        if (isSelected) { border = pal_.selectBorder; doubleLine = true; }
        else if (isDropOk) { border = pal_.dropOkBorder; doubleLine = true; }
        else if (isHover) { border = pal_.hoverBorder; doubleLine = true; }
        else if (isCursor) { border = pal_.cursorBorder; doubleLine = true; }
        else if (isHint) { border = pal_.hintBorder; }

        if (!c.faceUp) {
            screen_.fillRect(x, y, cw, ch, U' ', pal_.cardBackFg, pal_.cardBackBg);
            screen_.drawBox(x, y, cw, ch, border, pal_.cardBackBg, true, doubleLine);
            if (cardStyle_ == CardStyle::UnicodeGlyph) {
                screen_.putCell(x + cw / 2, y + ch / 2, U'🂠', pal_.cardBackFg, pal_.cardBackBg);
            } else {
                for (int ry = 1; ry < ch - 1; ++ry) {
                    for (int rx = 1; rx < cw - 1; ++rx) {
                        screen_.putCell(x + rx, y + ry, U'░', pal_.cardBackFg, pal_.cardBackBg);
                    }
                }
            }
        } else {
            Color bg = isBlocked ? pal_.cardDimBg : pal_.cardFaceBg;
            Color ink = isRedSuit(c.suit) ? pal_.suitRed : pal_.suitBlack;
            uint8_t attrs = isBlocked ? static_cast<uint8_t>(TextAttr::Dim) : static_cast<uint8_t>(TextAttr::Bold);

            screen_.fillRect(x, y, cw, ch, U' ', ink, bg);
            screen_.drawBox(x, y, cw, ch, border, bg, true, doubleLine);

            if (cardStyle_ == CardStyle::UnicodeGlyph) {
                screen_.putCell(x + cw / 2, y + ch / 2, unicodePlayingCard(c.suit, c.rank), ink, bg, attrs);
            } else {
                const char* r = rankStr(c.rank);
                screen_.drawText(x + 1, y + 1, r, ink, bg, attrs);
                int suitX = (c.rank == Rank::Ten) ? (x + 3) : (x + 2);
                screen_.putCell(suitX, y + 1, suitSymbol(c.suit), ink, bg, attrs);
                if (ch >= 4 && cw >= 7) {
                    // Bottom-right pip on roomy terminals
                    int rLen = (c.rank == Rank::Ten) ? 2 : 1;
                    screen_.drawText(x + cw - 2 - rLen, y + ch - 2, r, ink, bg, attrs);
                    screen_.putCell(x + cw - 2, y + ch - 2, suitSymbol(c.suit), ink, bg, attrs);
                }
            }
        }

        if (recordHitbox) {
            hitboxes_.push_back(CardHitbox{x, y, cw, ch, pileIdx, cardIdx, zOrder});
        }
    }

    void drawCardHeaderStrip(int x, int y, const Card& c, int pileIdx, int cardIdx, int zOrder,
                             bool isCursor, bool isHover, bool isSelected, bool isHint, bool isBlocked,
                             bool recordHitbox = true) {
        if (isAutoPlayFocusCard(pileIdx, cardIdx, false)) isHint = true;
        if (isAutoPlayDimmedCard(pileIdx, cardIdx, false)) isBlocked = true;
        const int cw = cardWidth();
        Color border = pal_.cardBorder;
        if (isSelected) border = pal_.selectBorder;
        else if (isHover) border = pal_.hoverBorder;
        else if (isCursor) border = pal_.cursorBorder;
        else if (isHint) border = pal_.hintBorder;

        if (!c.faceUp) {
            screen_.putCell(x, y, U'╭', border, pal_.cardBackBg);
            for (int rx = 1; rx < cw - 1; ++rx) {
                screen_.putCell(x + rx, y, U'░', pal_.cardBackFg, pal_.cardBackBg);
            }
            screen_.putCell(x + cw - 1, y, U'╮', border, pal_.cardBackBg);
        } else {
            Color bg = isBlocked ? pal_.cardDimBg : pal_.cardFaceBg;
            Color ink = isRedSuit(c.suit) ? pal_.suitRed : pal_.suitBlack;
            uint8_t attrs = isBlocked ? static_cast<uint8_t>(TextAttr::Dim) : static_cast<uint8_t>(TextAttr::Bold);

            screen_.putCell(x, y, U'╭', border, bg);
            for (int rx = 1; rx < cw - 1; ++rx) {
                screen_.putCell(x + rx, y, U'─', border, bg);
            }
            screen_.putCell(x + cw - 1, y, U'╮', border, bg);

            if (cardStyle_ == CardStyle::UnicodeGlyph) {
                screen_.putCell(x + cw / 2, y, unicodePlayingCard(c.suit, c.rank), ink, bg, attrs);
            } else {
                const char* r = rankStr(c.rank);
                screen_.drawText(x + 1, y, r, ink, bg, attrs);
                int suitX = (c.rank == Rank::Ten) ? (x + 3) : (x + 2);
                screen_.putCell(suitX, y, suitSymbol(c.suit), ink, bg, attrs);
            }
        }

        if (recordHitbox) {
            hitboxes_.push_back(CardHitbox{x, y, cw, 1, pileIdx, cardIdx, zOrder});
        }
    }

    void drawEmptySlot(int x, int y, const Pile& p, int pileIdx, int zOrder,
                       bool isCursor, bool isHover, bool isDropOk, bool isHint) {
        const int cw = cardWidth();
        const int ch = cardHeight();
        Color border = pal_.emptySlotFg;
        bool dbl = false;
        if (isAutoPlayFocusCard(pileIdx, -1, true)) isHint = true;
        if (isDropOk) { border = pal_.dropOkBorder; dbl = true; }
        else if (isHover) { border = pal_.hoverBorder; dbl = true; }
        else if (isCursor) { border = pal_.cursorBorder; dbl = true; }
        else if (isHint) { border = pal_.hintBorder; }

        screen_.drawBox(x, y, cw, ch, border, pal_.feltBg, true, dbl);
        std::string tag = pileShortTag(p, pileIdx);
        screen_.drawText(x + 1, y + 1, tag, border, pal_.feltBg, 0, cw - 2);
        hitboxes_.push_back(CardHitbox{x, y, cw, ch, pileIdx, -1, zOrder});
    }

    bool isLegalDragDropTarget(int toPile) const {
        if (!dragging_ || dragPile_ < 0 || dragCard_ < 0 || toPile == dragPile_) return false;
        return board_.canMoveCards(static_cast<uint8_t>(dragPile_), static_cast<size_t>(dragCard_),
                                   static_cast<uint8_t>(toPile));
    }

    void renderDraggedStack() {
        const auto& piles = board_.piles();
        if (dragPile_ < 0 || dragPile_ >= static_cast<int>(piles.size())) return;
        const auto& p = piles[static_cast<size_t>(dragPile_)];
        if (dragCard_ < 0 || dragCard_ >= static_cast<int>(p.cards.size())) return;

        int fx = mouseX_ - dragGrabOffsetX_;
        int fy = mouseY_ - dragGrabOffsetY_;
        int n = static_cast<int>(p.cards.size());
        int cw = cardWidth();
        int ch = cardHeight();

        // Soft drop shadow behind floating stack
        int stackH = (n - dragCard_ - 1) + ch;
        screen_.fillRect(fx + 1, fy + 1, cw, stackH, U' ', pal_.shadowBg, pal_.shadowBg);

        int cy = fy;
        for (int cIdx = dragCard_; cIdx < n; ++cIdx) {
            const bool isTop = (cIdx == n - 1);
            if (isTop) {
                drawCardFull(fx, cy, p.cards[static_cast<size_t>(cIdx)], dragPile_, cIdx, 9000,
                             false, false, true, false, false, false, false);
            } else {
                drawCardHeaderStrip(fx, cy, p.cards[static_cast<size_t>(cIdx)], dragPile_, cIdx, 9000,
                                    false, false, true, false, false, false);
            }
            ++cy;
        }
    }

    void renderColumnBoard(int bx, int by, int bw, int bh) {
        const auto& piles = board_.piles();
        const auto& hint = board_.activeHint();
        const int cw = cardWidth();
        const int ch = cardHeight();

        std::vector<int> topRow;
        std::vector<int> tabRow;
        for (size_t i = 0; i < piles.size(); ++i) {
            if (piles[i].type == PileType::Tableau) {
                tabRow.push_back(static_cast<int>(i));
            } else {
                topRow.push_back(static_cast<int>(i));
            }
        }

        const int tabCols = std::max<int>(1, static_cast<int>(tabRow.size()));
        const int maxPerRow = std::max<int>(1, (bw - 2) / (cw + 1));
        const int topColsPerRow = std::min<int>(static_cast<int>(topRow.size()), maxPerRow);
        const int topRowsNeeded = topRow.empty() ? 0 : ((static_cast<int>(topRow.size()) + maxPerRow - 1) / maxPerRow);

        const int tabColStep = std::clamp((bw - 2) / tabCols, cw + 1, cw + 3);
        const int topColStep = (topColsPerRow > 0)
            ? std::clamp((bw - 2) / std::max(topColsPerRow, tabCols), cw + 1, cw + 3)
            : tabColStep;

        // Estimate natural board height to gently center vertically on tall terminals
        int maxTabCards = 0;
        for (int pIdx : tabRow) {
            maxTabCards = std::max(maxTabCards, static_cast<int>(piles[static_cast<size_t>(pIdx)].cards.size()));
        }
        const int topBandH = topRowsNeeded > 0 ? (topRowsNeeded * (ch + 2) + 1) : 0;
        const int estTabH = (maxTabCards > 0 ? (maxTabCards - 1 + ch) : ch) + 1;
        const int estTotalH = topBandH + estTabH;
        const int vertPad = (bh > estTotalH + 4) ? std::min(4, (bh - estTotalH) / 3) : 0;
        const int startY = by + vertPad;

        // Top band: Stock, Waste, FreeCells, Foundations (centered per row, wraps if > maxPerRow)
        for (int r = 0; r < topRowsNeeded; ++r) {
            int rowStart = r * maxPerRow;
            int rowCount = std::min(maxPerRow, static_cast<int>(topRow.size()) - rowStart);
            int rowPixelW = (rowCount > 0) ? (rowCount * topColStep - (topColStep - cw)) : 0;
            int tx = bx + std::max(0, (bw - rowPixelW) / 2);
            int ry = startY + r * (ch + 2);

            for (int k = 0; k < rowCount; ++k) {
                int pIdx = topRow[static_cast<size_t>(rowStart + k)];
                const auto& p = piles[static_cast<size_t>(pIdx)];
                const bool isCur = (pIdx == cursorPile_);
                const bool isHov = (pIdx == hoverPile_);
                const bool isSel = (pIdx == selectedPile_);
                const bool isDropOk = isLegalDragDropTarget(pIdx);
                const bool isHint = hint.valid && (hint.fromPile == pIdx || hint.toPile == pIdx);

                screen_.drawText(tx + 1, ry, pileShortTag(p, pIdx),
                                 isCur ? pal_.cursorBorder : pal_.textMuted, pal_.feltBg, 0, cw - 1);

                int visibleCount = static_cast<int>(p.cards.size());
                if (dragging_ && dragPile_ == pIdx && dragCard_ >= 0) {
                    visibleCount = std::min(visibleCount, dragCard_);
                }

                if (visibleCount <= 0) {
                    drawEmptySlot(tx, ry + 1, p, pIdx, 10, isCur, isHov, isDropOk, isHint);
                } else {
                    int topIdx = visibleCount - 1;
                    drawCardFull(tx, ry + 1, p.cards[static_cast<size_t>(topIdx)], pIdx, topIdx, 10,
                                 isCur, isHov, isSel, isDropOk, isHint, false);
                    if (p.type == PileType::Stock || p.type == PileType::Waste) {
                        std::string cnt = "(" + std::to_string(p.cards.size()) + ")";
                        screen_.drawText(tx, ry + 1 + ch, cnt, pal_.textMuted, pal_.feltBg, 0, cw);
                    }
                }
                tx += topColStep;
            }
        }

        // Tableau columns below (always centered horizontally)
        const int tabTopY = startY + topBandH + 1;
        const int maxTabRows = std::max(4, (by + bh) - tabTopY - 1);
        const int tabTotalW = tabRow.empty() ? 0 : (static_cast<int>(tabRow.size()) * tabColStep - (tabColStep - cw));
        int tabX = bx + std::max(0, (bw - tabTotalW) / 2);

        for (int pIdx : tabRow) {
            if (tabX + cw > bx + bw) break;
            const auto& p = piles[static_cast<size_t>(pIdx)];
            const bool isCurPile = (pIdx == cursorPile_);
            const bool isDropOk = isLegalDragDropTarget(pIdx);
            const bool isHintDest = hint.valid && hint.toPile == pIdx;

            screen_.drawText(tabX + 1, tabTopY - 1, pileShortTag(p, pIdx),
                             isCurPile ? pal_.cursorBorder : pal_.textMuted, pal_.feltBg, 0, cw - 1);

            int visibleCount = static_cast<int>(p.cards.size());
            if (dragging_ && dragPile_ == pIdx && dragCard_ >= 0) {
                visibleCount = std::min(visibleCount, dragCard_);
            }

            if (visibleCount <= 0) {
                drawEmptySlot(tabX, tabTopY, p, pIdx, 20, isCurPile, hoverPile_ == pIdx, isDropOk, isHintDest);
            } else {
                int startIdx = 0;
                if (visibleCount + (ch - 1) > maxTabRows) {
                    startIdx = std::max(0, visibleCount - (maxTabRows - (ch - 1)));
                }
                int cy = tabTopY;
                if (startIdx > 0) {
                    std::string hidden = "+" + std::to_string(startIdx);
                    screen_.drawText(tabX + 1, cy - 1, hidden, pal_.textMuted, pal_.feltBg, 0, cw - 1);
                }

                for (int cIdx = startIdx; cIdx < visibleCount; ++cIdx) {
                    const bool isTop = (cIdx == visibleCount - 1);
                    const bool isCur = isCurPile && (cIdx == cursorCard_);
                    const bool isHov = (hoverPile_ == pIdx && hoverCard_ == cIdx);
                    const bool isSel = (pIdx == selectedPile_ && cIdx >= selectedCard_);
                    const bool isHint = hint.valid &&
                        ((hint.fromPile == pIdx && cIdx >= hint.cardIndex) || (hint.toPile == pIdx && isTop));
                    const bool blocked = board_.isCardBlocked(static_cast<size_t>(pIdx), static_cast<size_t>(cIdx));

                    if (isTop) {
                        drawCardFull(tabX, cy, p.cards[static_cast<size_t>(cIdx)], pIdx, cIdx, 30 + cIdx,
                                     isCur, isHov, isSel, isDropOk, isHint, blocked);
                    } else {
                        drawCardHeaderStrip(tabX, cy, p.cards[static_cast<size_t>(cIdx)], pIdx, cIdx, 30 + cIdx,
                                            isCur, isHov, isSel, isHint, blocked);
                    }
                    ++cy;
                }
            }
            tabX += tabColStep;
        }
    }

    void renderProjectedBoard(int bx, int by, int bw, int bh) {
        const auto& piles = board_.piles();
        if (piles.empty()) return;
        const auto& hint = board_.activeHint();
        const int cw = cardWidth();
        const int ch = cardHeight();

        float minX = 1e9f, maxX = -1e9f, minY = 1e9f, maxY = -1e9f;
        for (const auto& p : piles) {
            minX = std::min(minX, p.x);
            maxX = std::max(maxX, p.x + 96.0f);
            minY = std::min(minY, p.y);
            maxY = std::max(maxY, p.y + 136.0f);
        }
        float spanX = std::max(1.0f, maxX - minX);
        float spanY = std::max(1.0f, maxY - minY);

        // Preserve aspect ratio (accounting for ~2:1 terminal cell aspect) and center the board
        const float maxProjW = static_cast<float>(std::max(6, bw - cw - 2));
        const float maxProjH = static_cast<float>(std::max(4, bh - ch - 2));
        const float naturalCellsW = spanX / 14.0f;
        const float naturalCellsH = spanY / 28.0f;
        const float scale = std::min(maxProjW / std::max(1.0f, naturalCellsW),
                                     maxProjH / std::max(1.0f, naturalCellsH));
        const float projW = std::min(maxProjW, naturalCellsW * scale);
        const float projH = std::min(maxProjH, naturalCellsH * scale);
        const int originX = bx + std::max(0, static_cast<int>(std::round((bw - (projW + cw)) * 0.5f)));
        const int originY = by + std::max(0, static_cast<int>(std::round((bh - (projH + ch)) * 0.5f)));

        std::vector<int> order(piles.size());
        for (size_t i = 0; i < piles.size(); ++i) order[i] = static_cast<int>(i);
        std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
            return piles[static_cast<size_t>(a)].zIndex < piles[static_cast<size_t>(b)].zIndex;
        });

        for (int pIdx : order) {
            const auto& p = piles[static_cast<size_t>(pIdx)];
            float nx = (p.x - minX) / spanX;
            float ny = (p.y - minY) / spanY;
            int px = originX + static_cast<int>(std::round(nx * projW));
            int py = originY + static_cast<int>(std::round(ny * projH));

            const bool isCur = (pIdx == cursorPile_);
            const bool isHov = (pIdx == hoverPile_);
            const bool isSel = (pIdx == selectedPile_);
            const bool isDropOk = isLegalDragDropTarget(pIdx);
            const bool isHint = hint.valid && (hint.fromPile == pIdx || hint.toPile == pIdx);
            const int zBase = p.zIndex * 100 + pIdx;

            int visibleCount = static_cast<int>(p.cards.size());
            if (dragging_ && dragPile_ == pIdx && dragCard_ >= 0) {
                visibleCount = std::min(visibleCount, dragCard_);
            }

            if (visibleCount <= 0) {
                if (p.showSlot || isCur || isHov || isSel || isDropOk || isHint) {
                    drawEmptySlot(px, py, p, pIdx, zBase, isCur, isHov, isDropOk, isHint);
                }
            } else {
                const bool canFanVert = (visibleCount > 1 &&
                                         (p.type == PileType::Tableau || p.type == PileType::Waste) &&
                                         p.fanDirY > 0.25f && p.fanOffsetUp > 1.0f);
                if (canFanVert) {
                    const int maxShown = std::min(visibleCount, 4);
                    const int startIdx = visibleCount - maxShown;
                    int cy = py;
                    for (int cIdx = startIdx; cIdx < visibleCount; ++cIdx) {
                        const bool isTop = (cIdx == visibleCount - 1);
                        const bool isCardCur = isCur && (cursorCard_ == cIdx || (isTop && cursorCard_ < startIdx));
                        const bool isCardHov = (hoverPile_ == pIdx && hoverCard_ == cIdx);
                        const bool isCardSel = (pIdx == selectedPile_ && cIdx >= selectedCard_);
                        const bool isCardHint = hint.valid &&
                            ((hint.fromPile == pIdx && cIdx >= hint.cardIndex) || (hint.toPile == pIdx && isTop));
                        const bool blocked = board_.isCardBlocked(static_cast<size_t>(pIdx), static_cast<size_t>(cIdx));
                        if (isTop) {
                            drawCardFull(px, cy, p.cards[static_cast<size_t>(cIdx)], pIdx, cIdx, zBase + cIdx,
                                         isCardCur, isCardHov, isCardSel, isDropOk, isCardHint, blocked);
                        } else {
                            drawCardHeaderStrip(px, cy, p.cards[static_cast<size_t>(cIdx)], pIdx, cIdx, zBase + cIdx,
                                                isCardCur, isCardHov, isCardSel, isCardHint, blocked);
                        }
                        ++cy;
                    }
                    if (startIdx > 0 && py > by) {
                        std::string more = "+" + std::to_string(startIdx);
                        screen_.drawText(px + 1, py - 1, more, pal_.textMuted, pal_.feltBg, 0, cw - 1);
                    }
                } else {
                    int topIdx = visibleCount - 1;
                    const bool blocked = board_.isCardBlocked(static_cast<size_t>(pIdx), static_cast<size_t>(topIdx));
                    drawCardFull(px, py, p.cards[static_cast<size_t>(topIdx)], pIdx, topIdx, zBase + topIdx,
                                 isCur, isHov, isSel, isDropOk, isHint, blocked);
                }
            }
        }
    }

    void renderSidebar(int sx, int sy, int sw, int sh) {
        screen_.fillRect(sx, sy, sw, sh, U' ', pal_.textPrimary, pal_.panelBg);
        screen_.drawBox(sx, sy, sw, sh, pal_.panelBorder, pal_.panelBg, true, false);

        int y = sy + 1;
        const auto& bb = board_.blackboard();

        if (!bb.hudStats.empty()) {
            screen_.drawText(sx + 2, y++, "STATS", pal_.selectBorder, pal_.panelBg, static_cast<uint8_t>(TextAttr::Bold));
            for (const auto& key : bb.hudStats) {
                if (y >= sy + sh - 1) break;
                std::string val = bb.getStr(key);
                if (val.empty()) val = std::to_string(bb.getInt(key));
                std::string line = key + ": " + val;
                screen_.drawText(sx + 2, y++, line, pal_.textPrimary, pal_.panelBg, 0, sw - 4);
            }
            ++y;
        }

        int btnNum = 1;
        for (const auto& card : bb.widgetCards) {
            if (y >= sy + sh - 2) break;
            if (!card.title.empty()) {
                screen_.drawText(sx + 2, y++, card.title, pal_.cursorBorder, pal_.panelBg, static_cast<uint8_t>(TextAttr::Bold), sw - 4);
            }
            for (const auto& row : card.rows) {
                if (y >= sy + sh - 1) break;
                if (row.kind == BoardCardRow::Kind::Button) {
                    bool hov = (mouseY_ == y && mouseX_ >= sx + 2 && mouseX_ < sx + sw - 2);
                    std::string lbl = "[" + std::to_string(btnNum++) + "] " + row.label;
                    Color bg = hov ? pal_.cursorBorder : (row.active ? pal_.selectBorder : pal_.feltAccent);
                    Color fg = (hov || row.active) ? pal_.barBg : pal_.textPrimary;
                    screen_.fillRect(sx + 2, y, sw - 4, 1, U' ', fg, bg);
                    screen_.drawText(sx + 2, y, lbl, fg, bg, static_cast<uint8_t>(TextAttr::Bold), sw - 4);
                    actionHotspots_.push_back(ActionHotspot{sx + 2, y, sw - 4, row.actionId, row.label, false});
                    ++y;
                } else if (row.kind == BoardCardRow::Kind::Bar) {
                    int barW = std::max(4, sw - 12);
                    int filled = (row.barMax > 0) ? std::clamp((row.barVal * barW) / row.barMax, 0, barW) : 0;
                    std::string bar = row.label + " ";
                    screen_.drawText(sx + 2, y, bar, pal_.textMuted, pal_.panelBg, 0, 8);
                    for (int i = 0; i < barW; ++i) {
                        screen_.putCell(sx + 10 + i, y, i < filled ? U'█' : U'░',
                                        i < filled ? pal_.victoryFg : pal_.textMuted, pal_.panelBg);
                    }
                    ++y;
                } else {
                    std::string line = row.label.empty() ? row.value : (row.label + ": " + row.value);
                    screen_.drawText(sx + 2, y++, line, pal_.textPrimary, pal_.panelBg, 0, sw - 4);
                }
            }
            ++y;
        }
    }

    void renderGameBrowser(int W, int H) {
        const bool twoCol = (W >= 92);
        browserModalW_ = twoCol ? std::min(96, W - 4) : std::min(68, W - 4);
        browserModalH_ = std::min(38, std::max(12, H - 4));
        browserModalX_ = (W - browserModalW_) / 2;
        browserModalY_ = (H - browserModalH_) / 2;

        screen_.fillRect(browserModalX_, browserModalY_, browserModalW_, browserModalH_, U' ', pal_.textPrimary, pal_.panelBg);
        screen_.drawBox(browserModalX_, browserModalY_, browserModalW_, browserModalH_, pal_.cursorBorder, pal_.panelBg, true, true);
        screen_.drawText(browserModalX_ + 2, browserModalY_,
                         " GAME BROWSER — " + std::to_string(filteredGames_.size()) + " of " + std::to_string(games_.size()) + " Games ",
                         pal_.cursorBorder, pal_.panelBg, static_cast<uint8_t>(TextAttr::Bold));

        std::string sortPill = std::string(" Sort: ") + gameSortModeShortLabel(browserSort_) + " [Tab] ";
        browserSortRectW_ = static_cast<int>(sortPill.size());
        browserSortRectX_ = browserModalX_ + browserModalW_ - 2 - browserSortRectW_;
        browserSortRectY_ = browserModalY_ + 2;

        std::string searchLine = "Filter: " + browserFilter_ + "_";
        screen_.drawText(browserModalX_ + 2, browserModalY_ + 2, searchLine, pal_.selectBorder, pal_.panelBg, 0,
                         std::max(8, browserSortRectX_ - (browserModalX_ + 3)));

        bool sortHov = (mouseY_ == browserSortRectY_ && mouseX_ >= browserSortRectX_ && mouseX_ < browserSortRectX_ + browserSortRectW_);
        Color sortBg = sortHov ? pal_.cursorBorder : pal_.feltAccent;
        Color sortFg = sortHov ? pal_.barBg : pal_.selectBorder;
        screen_.drawText(browserSortRectX_, browserSortRectY_, sortPill, sortFg, sortBg, static_cast<uint8_t>(TextAttr::Bold));

        const int rowsPerCol = std::max(1, browserModalH_ - 6);
        const int visibleSlots = twoCol ? (rowsPerCol * 2) : rowsPerCol;
        const int total = static_cast<int>(browserFilteredDefs_.size());
        const int maxScroll = std::max(0, total - visibleSlots);
        browserScroll_ = std::clamp(browserScroll_, 0, maxScroll);

        const int innerW = browserModalW_ - 5;
        const int colW = twoCol ? ((innerW - 1) / 2) : innerW;

        for (int slot = 0; slot < visibleSlots; ++slot) {
            int idx = browserScroll_ + slot;
            if (idx >= total) break;
            const auto& g = browserFilteredDefs_[static_cast<size_t>(idx)];
            bool sel = (idx == browserCursor_);
            Color bg = sel ? pal_.cursorBorder : pal_.panelBg;
            Color fg = sel ? pal_.barBg : pal_.textPrimary;

            int col = twoCol ? (slot / rowsPerCol) : 0;
            int row = twoCol ? (slot % rowsPerCol) : slot;
            int rx = browserModalX_ + 2 + col * (colW + 1);
            int ry = browserModalY_ + 4 + row;

            screen_.fillRect(rx, ry, colW, 1, U' ', fg, bg);
            std::string tag = g.family;
            if (browserSort_ == GameSortMode::DecksAsc) {
                tag = std::to_string(g.decks) + "D • " + g.family;
            } else if (browserSort_ == GameSortMode::SkillDesc) {
                tag = std::string(skillLevelLabel(g.skillLevel));
            } else if (browserSort_ == GameSortMode::InventorAsc && !g.inventorNames.empty()) {
                tag = g.inventorNames.front();
            }
            std::string entry = g.name + " [" + tag + "]";
            screen_.drawText(rx + 1, ry, entry, fg, bg, sel ? static_cast<uint8_t>(TextAttr::Bold) : 0, colW - 2);
            browserRows_.push_back(BrowserRowHitbox{rx, ry, colW, idx});
        }

        // Vertical scrollbar on right side of list
        if (total > visibleSlots) {
            int sbX = browserModalX_ + browserModalW_ - 2;
            int thumbH = std::max(1, (rowsPerCol * visibleSlots) / total);
            int thumbY = (maxScroll > 0) ? ((browserScroll_ * (rowsPerCol - thumbH)) / maxScroll) : 0;
            for (int r = 0; r < rowsPerCol; ++r) {
                bool inThumb = (r >= thumbY && r < thumbY + thumbH);
                screen_.putCell(sbX, browserModalY_ + 4 + r, inThumb ? U'█' : U'│',
                                inThumb ? pal_.cursorBorder : pal_.panelBorder, pal_.panelBg);
            }
        }

        int firstShown = (total > 0) ? (browserScroll_ + 1) : 0;
        int lastShown = std::min(total, browserScroll_ + visibleSlots);
        std::string footer = " Showing " + std::to_string(firstShown) + "-" + std::to_string(lastShown) +
                             " of " + std::to_string(total) + "  │  [Tab] Sort  │  Type name/family/inventor/tag ";
        screen_.drawText(browserModalX_ + 2, browserModalY_ + browserModalH_ - 1, footer,
                         pal_.textMuted, pal_.panelBg, 0, browserModalW_ - 4);
    }

    void renderHelpOverlay(int W, int H) {
        int mw = std::min(70, W - 4);
        int mh = std::min(22, H - 4);
        int mx = (W - mw) / 2;
        int my = (H - mh) / 2;

        screen_.fillRect(mx, my, mw, mh, U' ', pal_.textPrimary, pal_.panelBg);
        screen_.drawBox(mx, my, mw, mh, pal_.selectBorder, pal_.panelBg, true, true);
        screen_.drawText(mx + 2, my, " HELP & RULES — " + activeDef_.name + " ",
                         pal_.selectBorder, pal_.panelBg, static_cast<uint8_t>(TextAttr::Bold), mw - 4);

        int y = my + 2;
        const auto& doc = board_.docManifest();
        if (!doc.winGoal.empty()) {
            screen_.drawText(mx + 2, y++, "Goal: " + doc.winGoal, pal_.victoryFg, pal_.panelBg, 0, mw - 4);
        } else if (!activeDef_.description.empty()) {
            screen_.drawText(mx + 2, y++, activeDef_.description, pal_.textPrimary, pal_.panelBg, 0, mw - 4);
        }
        ++y;

        const char* lines[] = {
            "Mouse Drag & Drop  : Hold left button on any card/stack and drop on target",
            "Double / Right Click: Instant Smart-Move (same as desktop GUI)",
            "Mouse Wheel        : Scroll Game Browser or adjust pile depth",
            "Arrows / h j k l   : Move keyboard cursor across piles & card depth",
            "Enter / Space      : Pick card/stack, drop onto target, or draw Stock",
            "s / d / a          : Smart-Move / Draw Stock / Step Auto-Foundation",
            "p / [ ] / f        : Solver Auto-Play / Step Back-Fwd / Cycle Speed",
            "Shift+H / Shift+A  : History Scrubber / Screensaver Mode",
            "Press [S] here     : Launch 'Show Me' Guided Demo with Rule Notes",
            "m / Ctrl+K / :     : Command & Move Palette (mjc, m10d, Auto-Finish toggle)",
            "z / y (or u / r)   : Undo / Redo (also Ctrl+Z / Ctrl+Y)",
            "t                  : Highlight best Hint",
            "v                  : Toggle Box-Drawing vs Unicode Cards (🂡)",
            "g                  : Open Game Browser (Tab sorts, searches inventors/tags)",
            "n / Shift+N / R    : New Deal / Curated Solvable Deal / Restart Seed",
            "i                  : View Statistics (current game or all games)",
            "1..9               : Trigger Eatscript RPG/sidebar action buttons",
            "Esc / q            : Close overlay / Quit"
        };
        for (const char* ln : lines) {
            if (y >= my + mh - 1) break;
            screen_.drawText(mx + 2, y++, ln, pal_.textPrimary, pal_.panelBg, 0, mw - 4);
        }
    }

    void renderStatsOverlay(int W, int H) {
        int mw = std::min(72, W - 4);
        int mh = std::min(22, std::max(14, H - 4));
        int mx = (W - mw) / 2;
        int my = (H - mh) / 2;

        screen_.fillRect(mx, my, mw, mh, U' ', pal_.textPrimary, pal_.panelBg);
        screen_.drawBox(mx, my, mw, mh, pal_.cursorBorder, pal_.panelBg, true, true);

        StatsQueryOptions opts{};
        opts.gameId = statsAllGames_ ? std::string{} : activeDef_.id;
        const GameStatsSummary sum = StatsManager::instance().computeSummary(opts);

        std::string title = statsAllGames_
            ? " STATISTICS — ALL GAMES "
            : (" STATISTICS — " + activeDef_.name + " ");
        screen_.drawText(mx + 2, my, title, pal_.cursorBorder, pal_.panelBg,
                         static_cast<uint8_t>(TextAttr::Bold), mw - 4);

        auto pctStr = [](float pct) {
            char b[16];
            std::snprintf(b, sizeof(b), "%.1f%%", pct);
            return std::string(b);
        };

        int y = my + 2;
        screen_.drawText(mx + 3, y++,
                         "Scope: " + std::string(statsAllGames_ ? "All Games" : activeDef_.name) + "  (Press [Tab] to toggle)",
                         pal_.selectBorder, pal_.panelBg, 0, mw - 6);
        ++y;

        screen_.drawText(mx + 3, y++,
                         "Played: " + std::to_string(sum.played) +
                         "   Won: " + std::to_string(sum.won) +
                         "   Win Rate: " + pctStr(sum.winRate()),
                         pal_.textPrimary, pal_.panelBg, static_cast<uint8_t>(TextAttr::Bold), mw - 6);
        screen_.drawText(mx + 3, y++,
                         "Pure (No Undo/Hint/Auto): " + std::to_string(sum.pureWon) + "/" + std::to_string(sum.purePlayed) +
                         " (" + pctStr(sum.pureWinRate()) + ")",
                         pal_.textMuted, pal_.panelBg, 0, mw - 6);
        screen_.drawText(mx + 3, y++,
                         "Solvable Deals: " + std::to_string(sum.solvableWon) + "/" + std::to_string(sum.solvablePlayed) +
                         " (" + pctStr(sum.solvableWinRate()) + ")   Random: " +
                         std::to_string(sum.randomWon) + "/" + std::to_string(sum.randomPlayed),
                         pal_.textMuted, pal_.panelBg, 0, mw - 6);
        ++y;

        screen_.drawText(mx + 3, y++,
                         "Current Streak: " + std::to_string(sum.currentStreak) +
                         "   Best Win Streak: " + std::to_string(sum.bestWinStreak),
                         pal_.victoryFg, pal_.panelBg, 0, mw - 6);
        screen_.drawText(mx + 3, y++,
                         "Best Win Time: " + (sum.bestWinTimeSec > 0.0f ? formatTime(sum.bestWinTimeSec) : "--:--") +
                         "   Fewest Moves: " + (sum.fewestWinMoves > 0u ? std::to_string(sum.fewestWinMoves) : "--") +
                         "   Best Score: " + (sum.hasScore ? std::to_string(sum.bestScore) : "--"),
                         pal_.textPrimary, pal_.panelBg, 0, mw - 6);
        ++y;

        auto recent = StatsManager::instance().queryHistory(opts, true);
        if (!recent.empty() && y < my + mh - 3) {
            screen_.drawText(mx + 3, y++, "Recent Matches:", pal_.selectBorder, pal_.panelBg,
                             static_cast<uint8_t>(TextAttr::Bold), mw - 6);
            for (size_t i = 0; i < recent.size() && y < my + mh - 2; ++i) {
                const auto& r = recent[i];
                const char* resTag = (r.outcome == MatchOutcome::Won) ? "WIN " :
                                     (r.outcome == MatchOutcome::Lost) ? "LOSS" : "ABDN";
                Color resCol = (r.outcome == MatchOutcome::Won) ? pal_.victoryFg :
                               (r.outcome == MatchOutcome::Lost) ? pal_.defeatFg : pal_.textMuted;
                std::string line = std::string(resTag) + "  " + r.gameName +
                                   "  #" + std::to_string(r.seed) +
                                   "  " + std::to_string(r.moves) + "m  " + formatTime(r.durationSec);
                screen_.drawText(mx + 3, y++, line, resCol, pal_.panelBg, 0, mw - 6);
            }
        } else if (y < my + mh - 2) {
            screen_.drawText(mx + 3, y++, "No recorded matches yet. Play a hand to start tracking!",
                             pal_.textMuted, pal_.panelBg, 0, mw - 6);
        }

        screen_.drawText(mx + 2, my + mh - 1, " [Tab] Switch Scope  │  [Esc / i] Close ",
                         pal_.textMuted, pal_.panelBg, 0, mw - 4);
    }

    Terminal screen_;
    ThemePalette pal_;
    SolitaireBoard board_;
    SolitaireGameDef activeDef_;
    std::vector<SolitaireGameDef> games_;
    std::vector<size_t> filteredGames_;
    std::vector<CardHitbox> hitboxes_;
    std::vector<ActionHotspot> actionHotspots_;
    std::vector<BrowserRowHitbox> browserRows_;

    CardStyle cardStyle_{CardStyle::Box};
    OverlayMode overlay_{OverlayMode::None};
    CommandRegistry commandRegistry_;
    std::string cmdQuery_;
    std::vector<CommandMatch> cmdMatches_;
    int cmdCursor_{0};
    int cmdScroll_{0};
    int cmdModalX_{0};
    int cmdModalY_{0};
    int cmdModalW_{0};
    int cmdModalH_{0};

    std::string browserFilter_;
    GameSortMode browserSort_{GameSortMode::NameAsc};
    std::vector<SolitaireGameDef> browserFilteredDefs_;
    int browserCursor_{0};
    int browserScroll_{0};
    int browserModalX_{0};
    int browserModalY_{0};
    int browserModalW_{0};
    int browserModalH_{0};
    int browserSortRectX_{0};
    int browserSortRectY_{0};
    int browserSortRectW_{0};
    bool statsAllGames_{false};
    bool matchRecorded_{false};
    uint32_t matchUndos_{0u};
    uint32_t matchHints_{0u};
    bool matchUsedAutoPlay_{false};
    bool matchIsSolvableDeal_{false};
    bool matchIsCustomSeed_{false};

    int cursorPile_{0};
    int cursorCard_{-1};
    int selectedPile_{-1};
    int selectedCard_{-1};

    // GUI-style mouse state
    int mouseX_{-1};
    int mouseY_{-1};
    int hoverPile_{-1};
    int hoverCard_{-1};
    bool dragPending_{false};
    bool dragging_{false};
    int dragPile_{-1};
    int dragCard_{-1};
    int dragOriginX_{0};
    int dragOriginY_{0};
    int dragGrabOffsetX_{0};
    int dragGrabOffsetY_{0};
    std::chrono::steady_clock::time_point lastClickTime_{};
    int lastClickPile_{-1};
    int lastClickCard_{-1};

    std::string statusMessage_;
    bool running_{true};

    // Unified Auto-Play & Per-Context Profiles
    AutoPlayController autoPlay_;
    std::array<AutoPlayProfile, kAutoPlayContextCount> autoPlayProfiles_{makeDefaultAutoPlayProfiles()};
    bool autoFinishEnabled_{true};
    float autoFinishDelayTimer_{0.0f};
    uint32_t autoFinishSuppressedSeed_{0u};
    uint32_t autoFinishSuppressedMoveCount_{UINT32_MAX};
    bool screensaverActive_{false};
    float screensaverVictoryHold_{0.0f};
    bool prevAutoPlayActive_{false};
    AutoPlayContext prevAutoPlayCtx_{AutoPlayContext::Solver};
};

} // namespace

} // namespace solengine::tui

int main(int argc, char** argv) {
    std::string gameId;
    std::string gamesDir;
    uint32_t seed = 0u;
    bool listGames = false;
    solengine::tui::CardStyle style = solengine::tui::CardStyle::Box;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if ((arg == "--game" || arg == "-g") && i + 1 < argc) {
            gameId = argv[++i];
        } else if ((arg == "--seed" || arg == "-s") && i + 1 < argc) {
            seed = static_cast<uint32_t>(std::stoul(argv[++i]));
        } else if (arg == "--games-dir" && i + 1 < argc) {
            gamesDir = argv[++i];
        } else if (arg == "--deck" && i + 1 < argc) {
            std::string d = argv[++i];
            if (d == "unicode" || d == "glyph" || d == "cards") {
                style = solengine::tui::CardStyle::UnicodeGlyph;
            }
        } else if (arg == "--list") {
            listGames = true;
        } else if (arg == "--help" || arg == "-h") {
            std::cout << "SolEngine Terminal Edition (soltui)\n"
                      << "Usage: soltui [options]\n"
                      << "  --game, -g <id>       Start a specific game (e.g. klondike_draw_1, freecell, spider_4, pyramid)\n"
                      << "  --seed, -s <N>        Deal a specific numeric seed\n"
                      << "  --deck <box|unicode>  Card style: box-drawing (default) or Unicode Playing Cards (🂡)\n"
                      << "  --games-dir <path>    Override games/ directory\n"
                      << "  --list                List all discovered .eats games and exit\n";
            return 0;
        }
    }

    if (listGames) {
        const std::string exePath = (argc > 0 && argv[0]) ? std::string(argv[0]) : std::string{};
        const std::string resolved = solengine::tui::resolveGamesDir(exePath, gamesDir, "games");
        solengine::GameRegistry::instance().initialize(resolved);
        auto all = solengine::GameRegistry::instance().allGames();
        std::sort(all.begin(), all.end(), [](const solengine::SolitaireGameDef& a, const solengine::SolitaireGameDef& b) {
            return solengine::naturalCompare(a.name, b.name) < 0;
        });
        for (const auto& g : all) {
            std::cout << std::left << std::setw(28) << g.id << " " << g.name << " (" << g.family << ")\n";
        }
        std::cout << "\nTotal: " << all.size() << " games (from " << resolved << ")\n";
        return 0;
    }

    solengine::tui::SolTuiApp app;
    if (!app.init(argc > 0 && argv[0] ? std::string(argv[0]) : std::string{}, gamesDir, gameId, seed, style)) {
        return 1;
    }
    return app.run();
}
