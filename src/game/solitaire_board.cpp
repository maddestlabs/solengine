#include "solengine/solitaire_board.hpp"
#include "solengine/deterministic_rng.hpp"
#include <algorithm>
#include <array>
#include <cmath>

namespace solengine {

namespace {
constexpr float kPi = 3.14159265358979323846f;
}

SolitaireBoard::SolitaireBoard() {
    newDeal(2026u, GameVariant::KlondikeDraw1);
}

uint32_t SolitaireBoard::nextRandom() noexcept {
    return mulberry32Next(rngState_);
}

const char* SolitaireBoard::variantName(GameVariant v) noexcept {
    switch (v) {
        case GameVariant::KlondikeDraw1: return "KLONDIKE (DRAW 1)";
        case GameVariant::KlondikeDraw3: return "KLONDIKE (DRAW 3)";
        case GameVariant::FreeCell:      return "FREECELL";
        case GameVariant::Spider1Suit:   return "SPIDER (1 SUIT)";
        case GameVariant::Spider2Suits:  return "SPIDER (2 SUITS)";
        case GameVariant::Spider3Suits:  return "SPIDER (3 SUITS)";
        case GameVariant::Spider4Suits:  return "SPIDER (4 SUITS)";
        case GameVariant::Golf:          return "GOLF";
        case GameVariant::CustomScript:  return "CUSTOM SCRIPT";
        default:                         return "KLONDIKE";
    }
}

const char* SolitaireBoard::layoutModeName(ResponsiveLayoutMode m) noexcept {
    switch (m) {
        case ResponsiveLayoutMode::Auto:            return "AUTO (ADAPTIVE)";
        case ResponsiveLayoutMode::DesktopStandard: return "DESKTOP (CLASSIC)";
        case ResponsiveLayoutMode::MobileCompact:   return "MOBILE (COMPACT)";
        default: return "AUTO (ADAPTIVE)";
    }
}

const char* SolitaireBoard::stockPositionName(StockPosition p) noexcept {
    switch (p) {
        case StockPosition::Auto:        return "AUTO (SMART)";
        case StockPosition::TopLeft:     return "TOP-LEFT (CLASSIC)";
        case StockPosition::BottomRight: return "BOT-RIGHT (THUMB)";
        case StockPosition::BottomLeft:  return "BOT-LEFT (LEFTY)";
        default: return "AUTO (SMART)";
    }
}

void SolitaireBoard::setLayoutMode(ResponsiveLayoutMode mode) noexcept {
    layoutMode_ = mode;
    computeLayout(viewportW_, viewportH_);
}

void SolitaireBoard::setStockPosition(StockPosition pos) noexcept {
    stockPosition_ = pos;
    computeLayout(viewportW_, viewportH_);
}

bool SolitaireBoard::isMobileLayout() const noexcept {
    if (layoutMode_ == ResponsiveLayoutMode::MobileCompact) return true;
    if (layoutMode_ == ResponsiveLayoutMode::DesktopStandard) return false;
    const float aspect = viewportW_ / std::max(1.0f, viewportH_);
    return (aspect < 1.05f) || (viewportW_ < 600.0f);
}

const char* SolitaireBoard::themeName(TableThemeId t) noexcept {
    switch (t) {
        case TableThemeId::PastelTan:       return "PASTEL";
        case TableThemeId::EmeraldLawn:     return "EMERALD LAWN";
        case TableThemeId::HopsackTweed:    return "HOPSACK TWEED";
        case TableThemeId::DenimChambray:   return "DENIM CHAMBRAY";
        case TableThemeId::StripedJersey:   return "STRIPED JERSEY";
        case TableThemeId::SunkenSanctum:   return "SUNKEN SANCTUM";
        case TableThemeId::PerilousShores:  return "PERILOUS SHORES";
        case TableThemeId::PebbledCowhide:  return "PEBBLED COWHIDE";
        case TableThemeId::LeatherNubuck:   return "DISTRESSED LEATHER";
        case TableThemeId::PaintedWood:     return "PAINTED WOOD";
        case TableThemeId::PixelDungeon:    return "PIXEL DUNGEON";
        case TableThemeId::PixelWater:            return "PIXEL WATER";
        case TableThemeId::ShaderVelvetNoir:      return "VELVET NOIR";
        case TableThemeId::ShaderCarraraMarble:   return "CARRARA MARBLE";
        case TableThemeId::ShaderWateredSilk:     return "WATERED SILK";
        case TableThemeId::ShaderPoolCaustics:    return "POOL CAUSTICS";
        case TableThemeId::ShaderArcaneParchment: return "ARCANE PARCHMENT";
        case TableThemeId::ShaderCosmicNebula:    return "COSMIC NEBULA";
        case TableThemeId::ShaderSynthwaveSunset: return "SYNTHWAVE SUNSET";
        case TableThemeId::ShaderTopographic:     return "TOPOGRAPHIC MAP";
        default:                                  return "EMERALD LAWN";
    }
}

bool SolitaireBoard::restoreSessionState(
    uint32_t seed,
    uint32_t rngState,
    GameVariant variant,
    int32_t score,
    uint32_t moveCount,
    float elapsedSeconds,
    const std::vector<Pile>& piles,
    const std::vector<MoveCommand>& undoStack,
    const std::vector<MoveCommand>& redoStack,
    const std::string& gameId,
    const BoardBlackboard* restoredBlackboard
) {
    if (piles.empty()) return false;
    constexpr float kLocalPi = 3.14159265358979323846f;

    GameRegistry::instance().initialize();
    const SolitaireGameDef* def = !gameId.empty() ? GameRegistry::instance().findById(gameId) : nullptr;
    if (!def) {
        def = GameRegistry::instance().findByVariant(variant);
    }
    if (def) {
        activeDef_ = *def;
        variant_ = def->nativeVariant;
    } else {
        activeDef_ = SolitaireGameDef{};
        activeDef_.nativeVariant = variant;
        variant_ = variant;
    }

    statusCacheDirty_ = true;
    seed_ = seed;
    rngState_ = rngState;
    score_ = score;
    moveCount_ = moveCount;
    elapsedSeconds_ = elapsedSeconds;
    victorySeconds_ = 0.0f;
    victoryHookFired_ = false;
    activeHint_ = {};
    piles_ = piles;
    undoStack_ = undoStack;
    redoStack_ = redoStack;
    txUndoStack_.clear();
    txRedoStack_.clear();
    sandboxUndoStack_.clear();
    sandboxRedoStack_.clear();
    sandboxLayoutInitialized_ = isSandbox();
    blackboard_ = restoredBlackboard ? *restoredBlackboard : BoardBlackboard{};
    if (isSandbox()) {
        sandboxTemplateName_ = blackboard_.getStr("sandbox_template", "");
        uint8_t maxId = 51;
        for (const auto& p : piles_) {
            for (const auto& c : p.cards) {
                if (c.id > maxId) maxId = c.id;
            }
        }
        sandboxNextCardId_ = static_cast<uint8_t>(maxId + 1);
    } else {
        sandboxTemplateName_.clear();
    }
    pendingEngineRequests_.clear();
    scriptEngine_.reset();
    if (!activeDef_.scriptSource.empty()) {
        scriptEngine_.loadScriptForGame(activeDef_.scriptSource, activeDef_.id);
    } else if (!activeDef_.filePath.empty()) {
        scriptEngine_.loadFileForGame(activeDef_.filePath, activeDef_.id);
    }
    computeLayout(viewportW_, viewportH_);
    updateCardTargets();
    if (isSandbox()) {
        sandboxRefreshHud();
    }
    for (auto& p : piles_) {
        for (auto& c : p.cards) {
            c.x = c.targetX;
            c.y = c.targetY;
            c.elevation = c.targetElevation;
            c.angle = c.targetAngle;
            c.flipAngle = isSandbox() ? 0.0f : (c.faceUp ? 0.0f : kLocalPi);
            c.vx = 0.0f;
            c.vy = 0.0f;
        }
    }
    return true;
}

void SolitaireBoard::restartDeal() {
    if (!activeDef_.id.empty()) {
        newDeal(seed_, activeDef_);
    } else {
        newDeal(seed_, variant_);
    }
}

void SolitaireBoard::newDeal(uint32_t seed, GameVariant variant) {
    const SolitaireGameDef* def = GameRegistry::instance().findByVariant(variant);
    if (def) {
        newDeal(seed, *def);
    } else {
        SolitaireGameDef fallback{};
        fallback.nativeVariant = variant;
        newDeal(seed, fallback);
    }
}

void SolitaireBoard::newDeal(uint32_t seed, const SolitaireGameDef& gameDef) {
    statusCacheDirty_ = true;
    pendingActions_.clear();
    if (!activeDef_.id.empty() && activeDef_.id != gameDef.id) {
        layoutSeed_ = 0u;
        lockedLayoutFamily_.clear();
    }
    activeDef_ = gameDef;
    seed_ = seed;
    rngState_ = seed;
    variant_ = gameDef.nativeVariant;
    score_ = 0;
    moveCount_ = 0;
    elapsedSeconds_ = 0.0f;
    victorySeconds_ = 0.0f;
    victoryHookFired_ = false;
    undoStack_.clear();
    redoStack_.clear();
    txUndoStack_.clear();
    txRedoStack_.clear();
    sandboxUndoStack_.clear();
    sandboxRedoStack_.clear();
    sandboxLayoutInitialized_ = false;
    sandboxNextCardId_ = 52;
    sandboxTemplateName_.clear();
    blackboard_ = {};
    pendingEngineRequests_.clear();
    scriptEngine_.reset();
    if (!gameDef.scriptSource.empty()) {
        scriptEngine_.loadScriptForGame(gameDef.scriptSource, gameDef.id);
    } else if (!gameDef.filePath.empty()) {
        scriptEngine_.loadFileForGame(gameDef.filePath, gameDef.id);
    }
    if (scriptEngine_.hasOnConfigure()) {
        auto cfgCtx = makeScriptContext(nullptr);
        cfgCtx.gameDef = &activeDef_;
        scriptEngine_.invokeOnConfigure(cfgCtx, effectiveLayoutSeed());
    }
    activeHint_ = {};
    piles_.clear();
    scatterCanonicalBlockers_.clear();

    // Build deck (52 cards for Klondike/FreeCell/Golf/Yukon/Spiderette, 104 cards for Spider/Forty Thieves)
    std::vector<Card> deck;
    if (isSpiderette()) {
        deck.reserve(52);
        uint8_t idCounter = 0;
        const uint8_t suits = spiderSuitCount(variant_);
        std::vector<Suit> suitDistribution;
        suitDistribution.reserve(4);
        if (suits == 1) {
            for (int k = 0; k < 4; ++k) suitDistribution.push_back(Suit::Spades);
        } else if (suits == 2) {
            for (int k = 0; k < 2; ++k) suitDistribution.push_back(Suit::Spades);
            for (int k = 0; k < 2; ++k) suitDistribution.push_back(Suit::Hearts);
        } else {
            suitDistribution.push_back(Suit::Spades);
            suitDistribution.push_back(Suit::Hearts);
            suitDistribution.push_back(Suit::Diamonds);
            suitDistribution.push_back(Suit::Clubs);
        }
        for (Suit s : suitDistribution) {
            for (uint8_t r = 1; r <= 13; ++r) {
                Card c{};
                c.id = idCounter++;
                c.suit = s;
                c.rank = static_cast<Rank>(r);
                c.faceUp = false;
                c.flipAngle = 0.0f;
                deck.push_back(c);
            }
        }
    } else if (isSpiderVariant(variant_)) {
        deck.reserve(104);
        uint8_t idCounter = 0;
        const uint8_t suits = spiderSuitCount(variant_);
        std::vector<Suit> suitDistribution;
        suitDistribution.reserve(8);
        if (suits == 1) {
            for (int k = 0; k < 8; ++k) suitDistribution.push_back(Suit::Spades);
        } else if (suits == 2) {
            for (int k = 0; k < 4; ++k) suitDistribution.push_back(Suit::Spades);
            for (int k = 0; k < 4; ++k) suitDistribution.push_back(Suit::Hearts);
        } else if (suits == 3) {
            for (int k = 0; k < 3; ++k) suitDistribution.push_back(Suit::Spades);
            for (int k = 0; k < 3; ++k) suitDistribution.push_back(Suit::Hearts);
            for (int k = 0; k < 2; ++k) suitDistribution.push_back(Suit::Diamonds);
        } else {
            for (int k = 0; k < 2; ++k) {
                suitDistribution.push_back(Suit::Spades);
                suitDistribution.push_back(Suit::Hearts);
                suitDistribution.push_back(Suit::Diamonds);
                suitDistribution.push_back(Suit::Clubs);
            }
        }
        for (Suit s : suitDistribution) {
            for (uint8_t r = 1; r <= 13; ++r) {
                Card c{};
                c.id = idCounter++;
                c.suit = s;
                c.rank = static_cast<Rank>(r);
                c.faceUp = false;
                c.flipAngle = 0.0f;
                deck.push_back(c);
            }
        }
    } else if (activeDef_.decks == 2 || activeDef_.family == "FortyThieves") {
        deck.reserve(104);
        uint8_t idCounter = 0;
        for (int copy = 0; copy < 2; ++copy) {
            for (uint8_t s = 0; s < 4; ++s) {
                for (uint8_t r = 1; r <= 13; ++r) {
                    Card c{};
                    c.id = idCounter++;
                    c.suit = static_cast<Suit>(s);
                    c.rank = static_cast<Rank>(r);
                    c.faceUp = false;
                    c.flipAngle = 0.0f;
                    deck.push_back(c);
                }
            }
        }
    } else {
        const uint8_t numDecks = std::max<uint8_t>(1, activeDef_.decks);
        const uint8_t numSuits = std::clamp<uint8_t>(activeDef_.suitCount, 1, 4);
        deck.reserve(static_cast<size_t>(numDecks) * numSuits * 13 + activeDef_.jokers * numDecks);
        uint8_t idCounter = 0;
        for (uint8_t copy = 0; copy < numDecks; ++copy) {
            for (uint8_t s = 0; s < numSuits; ++s) {
                for (uint8_t r = 1; r <= 13; ++r) {
                    if (!activeDef_.excludeRanks.empty() &&
                        std::find(activeDef_.excludeRanks.begin(), activeDef_.excludeRanks.end(), r) != activeDef_.excludeRanks.end()) {
                        continue;
                    }
                    Card c{};
                    c.id = idCounter++;
                    c.suit = static_cast<Suit>(s);
                    c.rank = static_cast<Rank>(r);
                    c.faceUp = false;
                    c.flipAngle = 0.0f;
                    deck.push_back(c);
                }
            }
            for (uint8_t j = 0; j < activeDef_.jokers; ++j) {
                Card c{};
                c.id = idCounter++;
                c.suit = (j % 2 == 0) ? Suit::Spades : Suit::Hearts;
                c.rank = Rank::Ace;
                c.faceUp = false;
                c.flipAngle = 0.0f;
                c.addTag("joker");
                deck.push_back(c);
            }
        }
    }

    if (activeDef_.excludeRedRoyals) {
        deck.erase(
            std::remove_if(deck.begin(), deck.end(), [](const Card& c) {
                return isRedSuit(c.suit) && (c.rank == Rank::Ace || c.rank >= Rank::Jack);
            }),
            deck.end()
        );
    }

    // Fisher-Yates shuffle with deterministic Mulberry32 seed
    if (deck.size() > 1) {
        for (size_t i = deck.size() - 1; i > 0; --i) {
            size_t j = static_cast<size_t>(nextRandom() % static_cast<uint32_t>(i + 1));
            std::swap(deck[i], deck[j]);
        }
    }

    if (activeDef_.family == "Yukon" && activeDef_.stockDealMode == "none" && activeDef_.freecells == 0) {
        // Yukon Layout: 0..3 = Foundations, 4..10 = 7 Tableau columns
        for (uint8_t i = 0; i < 4; ++i) {
            Pile f{};
            f.type = PileType::Foundation;
            f.index = i;
            piles_.push_back(f);
        }
        for (uint8_t i = 0; i < 7; ++i) {
            Pile t{};
            t.type = PileType::Tableau;
            t.index = i;
            piles_.push_back(t);
        }
        size_t cursor = 0;
        for (uint8_t col = 0; col < 7 && cursor < deck.size(); ++col) {
            if (col == 0) {
                Card c = deck[cursor++];
                c.faceUp = true;
                c.flipAngle = kPi * 0.75f;
                piles_[4].cards.push_back(c);
            } else {
                for (uint8_t d = 0; d < col && cursor < deck.size(); ++d) {
                    Card c = deck[cursor++];
                    c.faceUp = false;
                    piles_[4 + col].cards.push_back(c);
                }
                for (uint8_t u = 0; u < 5 && cursor < deck.size(); ++u) {
                    Card c = deck[cursor++];
                    c.faceUp = true;
                    c.flipAngle = kPi * 0.75f;
                    piles_[4 + col].cards.push_back(c);
                }
            }
        }
    } else if (activeDef_.family == "FortyThieves") {
        // Forty Thieves Layout: 0 = Stock, 1 = Waste, 2..9 = 8 Foundations, 10..19 = 10 Tableau columns
        Pile stock{};
        stock.type = PileType::Stock;
        stock.index = 0;
        piles_.push_back(stock);

        Pile waste{};
        waste.type = PileType::Waste;
        waste.index = 0;
        piles_.push_back(waste);

        for (uint8_t i = 0; i < 8; ++i) {
            Pile f{};
            f.type = PileType::Foundation;
            f.index = i;
            piles_.push_back(f);
        }
        for (uint8_t i = 0; i < 10; ++i) {
            Pile t{};
            t.type = PileType::Tableau;
            t.index = i;
            piles_.push_back(t);
        }
        size_t cursor = 0;
        for (uint8_t col = 0; col < 10; ++col) {
            for (uint8_t row = 0; row < 4 && cursor < deck.size(); ++row) {
                Card c = deck[cursor++];
                c.faceUp = true;
                c.flipAngle = kPi * 0.75f;
                piles_[10 + col].cards.push_back(c);
            }
        }
        while (cursor < deck.size()) {
            Card c = deck[cursor++];
            c.faceUp = false;
            piles_[0].cards.push_back(c);
        }
    } else if (isSpiderVariant(variant_)) {
        // Spider / Spiderette Layout:
        // Stock at pile 0; Foundations 1..N; Tableaus (1+N)..end
        Pile stock{};
        stock.type = PileType::Stock;
        stock.index = 0;
        piles_.push_back(stock);

        const uint8_t numFoundations = (activeDef_.foundations > 0) ? activeDef_.foundations : (isSpiderette() ? 4u : 8u);
        const uint8_t numTableaus = (activeDef_.tableaus > 0) ? activeDef_.tableaus : (isSpiderette() ? 7u : 10u);

        for (uint8_t i = 0; i < numFoundations; ++i) {
            Pile f{};
            f.type = PileType::Foundation;
            f.index = i;
            piles_.push_back(f);
        }
        for (uint8_t i = 0; i < numTableaus; ++i) {
            Pile t{};
            t.type = PileType::Tableau;
            t.index = i;
            piles_.push_back(t);
        }

        size_t cursor = 0;
        const size_t tabBase = 1 + numFoundations;
        if (isSpiderette()) {
            for (uint8_t col = 0; col < numTableaus; ++col) {
                const uint8_t count = col + 1; // 1, 2, 3, 4, 5, 6, 7 cards
                for (uint8_t row = 0; row < count && cursor < deck.size(); ++row) {
                    Card c = deck[cursor++];
                    c.faceUp = (row == count - 1);
                    if (c.faceUp) {
                        c.flipAngle = kPi * 0.75f;
                    }
                    piles_[tabBase + col].cards.push_back(c);
                }
            }
        } else {
            for (uint8_t col = 0; col < 10 && (tabBase + col) < piles_.size(); ++col) {
                const uint8_t count = (col < 4) ? 6u : 5u;
                for (uint8_t row = 0; row < count && cursor < deck.size(); ++row) {
                    Card c = deck[cursor++];
                    c.faceUp = (row == count - 1);
                    if (c.faceUp) {
                        c.flipAngle = kPi * 0.75f;
                    }
                    piles_[tabBase + col].cards.push_back(c);
                }
            }
        }
        while (cursor < deck.size()) {
            Card c = deck[cursor++];
            c.faceUp = false;
            piles_[0].cards.push_back(c);
        }
    } else if (activeDef_.layout == "tripeaks") {
        // Classic Overlapping TriPeaks Layout:
        // 0 = Stock (23 cards face down)
        // 1 = Foundation / Waste (1 starter card face up)
        // 2..29 = 28 overlapping peak nodes (rows 0..2 face down, row 3 face up)
        Pile stock{};
        stock.type = PileType::Stock;
        stock.index = 0;
        stock.zIndex = 10;
        piles_.push_back(stock);

        Pile found{};
        found.type = PileType::Foundation;
        found.index = 0;
        found.zIndex = 10;
        piles_.push_back(found);

        for (uint8_t i = 0; i < 28; ++i) {
            Pile node{};
            node.type = PileType::Tableau;
            node.index = i;
            if (i < 3) node.zIndex = 0;
            else if (i < 9) node.zIndex = 1;
            else if (i < 18) node.zIndex = 2;
            else node.zIndex = 3;
            piles_.push_back(node);
        }

        size_t cursor = 0;
        for (uint8_t i = 0; i < 28 && cursor < deck.size(); ++i) {
            Card c = deck[cursor++];
            c.faceUp = activeDef_.tableauAllFaceUp || (i >= 18);
            if (c.faceUp) {
                c.flipAngle = kPi * 0.75f;
            }
            piles_[2 + i].cards.push_back(c);
        }
        if (cursor < deck.size()) {
            Card startCard = deck[cursor++];
            startCard.faceUp = true;
            startCard.flipAngle = kPi * 0.75f;
            piles_[1].cards.push_back(startCard);
        }
        while (cursor < deck.size()) {
            Card c = deck[cursor++];
            c.faceUp = false;
            piles_[0].cards.push_back(c);
        }
    } else if (activeDef_.layout == "radial_clock") {
        // Radial Clock Layout:
        // 0..numTab-1 = Clock hour piles (default 12), numTab..numTab+numFound-1 = Center foundation/king piles
        const uint8_t numTab = activeDef_.tableaus > 0 ? activeDef_.tableaus : 12;
        const uint8_t numFound = activeDef_.foundations > 0 ? activeDef_.foundations : 1;
        for (uint8_t i = 0; i < numTab; ++i) {
            Pile t{};
            t.type = PileType::Tableau;
            t.index = i;
            piles_.push_back(t);
        }
        for (uint8_t i = 0; i < numFound; ++i) {
            Pile f{};
            f.type = PileType::Foundation;
            f.index = i;
            f.zIndex = 2;
            piles_.push_back(f);
        }
        const bool hasStock = (activeDef_.stockDealMode != "none");
        if (hasStock) {
            Pile stock{};
            stock.type = PileType::Stock;
            stock.index = 0;
            stock.zIndex = 2;
            piles_.push_back(stock);
        }

        size_t cursor = 0;
        for (uint8_t i = 0; i < numTab; ++i) {
            const uint8_t count = (i < activeDef_.tableauDealCounts.size()) ? activeDef_.tableauDealCounts[i] : 4;
            for (uint8_t r = 0; r < count && cursor < deck.size(); ++r) {
                Card c = deck[cursor++];
                c.faceUp = activeDef_.tableauAllFaceUp || (r + 1 == count);
                if (c.faceUp) {
                    c.flipAngle = kPi * 0.75f;
                }
                piles_[i].cards.push_back(c);
            }
        }
        if (activeDef_.foundationStarterCard && numFound > 0 && cursor < deck.size()) {
            Card c = deck[cursor++];
            c.faceUp = true;
            c.flipAngle = kPi * 0.75f;
            piles_[numTab].cards.push_back(c);
        }
        if (hasStock) {
            const size_t stockIdx = static_cast<size_t>(numTab) + numFound;
            while (cursor < deck.size()) {
                Card c = deck[cursor++];
                c.faceUp = false;
                piles_[stockIdx].cards.push_back(c);
            }
        }
    } else if (activeDef_.layout == "sandbox") {
        // Free Table / Tabletop Sandbox: starts with one neat face-down 52-card deck pile.
        Pile starter{};
        starter.type = PileType::Tableau;
        starter.index = 0;
        starter.id = "sandbox_deck_0";
        starter.role = "sandbox";
        starter.showSlot = false;
        starter.fanDirX = 0.0f;
        starter.fanDirY = 0.0f;
        starter.zIndex = 1;
        for (auto& c : deck) {
            c.faceUp = false;
            c.flipAngle = 0.0f;
            starter.cards.push_back(c);
        }
        piles_.push_back(std::move(starter));
        sandboxNextCardId_ = static_cast<uint8_t>(std::min<size_t>(255, deck.size()));
    } else if (activeDef_.layout == "grid" || activeDef_.layout == "scatter") {
        // Grid Layout:
        // 0..numFound-1 = Foundation / Discard piles
        // numFound..numFound+numTab-1 = Grid cell piles
        // optional Stock pile at end if stockDealMode != "none"
        const uint8_t numFound = activeDef_.foundations;
        const uint8_t numTab = activeDef_.tableaus > 0 ? activeDef_.tableaus : static_cast<uint8_t>(deck.size());
        for (uint8_t i = 0; i < numFound; ++i) {
            Pile f{};
            f.type = PileType::Foundation;
            f.index = i;
            f.role = "foundation";
            f.fanDirX = 0.0f;
            f.fanDirY = 0.0f;
            piles_.push_back(f);
        }
        for (uint8_t i = 0; i < numTab; ++i) {
            Pile t{};
            t.type = PileType::Tableau;
            t.index = i;
            t.role = "grid";
            t.fanDirX = 0.0f;
            t.fanDirY = 0.0f;
            piles_.push_back(t);
        }
        const bool hasStock = (activeDef_.stockDealMode != "none");
        if (hasStock) {
            Pile stock{};
            stock.type = PileType::Stock;
            stock.index = 0;
            stock.role = "stock";
            stock.fanDirX = 0.0f;
            stock.fanDirY = 0.0f;
            piles_.push_back(stock);
        }

        size_t cursor = 0;
        for (uint8_t i = 0; i < numTab; ++i) {
            const uint8_t count = (i < activeDef_.tableauDealCounts.size()) ? activeDef_.tableauDealCounts[i] : 1;
            for (uint8_t r = 0; r < count && cursor < deck.size(); ++r) {
                Card c = deck[cursor++];
                c.faceUp = activeDef_.tableauAllFaceUp;
                if (c.faceUp) {
                    c.flipAngle = kPi * 0.75f;
                }
                piles_[numFound + i].cards.push_back(c);
            }
        }
        if (hasStock) {
            const size_t stockIdx = static_cast<size_t>(numFound) + numTab;
            while (cursor < deck.size()) {
                Card c = deck[cursor++];
                c.faceUp = false;
                piles_[stockIdx].cards.push_back(c);
            }
        }
    } else if (variant_ == GameVariant::Golf) {
        // Golf Layout:
        // 0 = Stock (16 cards face down)
        // 1 = Foundation / Waste (1 starter card face up)
        // 2..8 = 7 Tableau columns (5 cards face up each)
        Pile stock{};
        stock.type = PileType::Stock;
        stock.index = 0;
        piles_.push_back(stock);

        Pile found{};
        found.type = PileType::Foundation;
        found.index = 0;
        piles_.push_back(found);

        for (uint8_t i = 0; i < 7; ++i) {
            Pile t{};
            t.type = PileType::Tableau;
            t.index = i;
            piles_.push_back(t);
        }

        size_t cursor = 0;
        for (uint8_t col = 0; col < 7; ++col) {
            const uint8_t count = (col < activeDef_.tableauDealCounts.size()) ? activeDef_.tableauDealCounts[col] : 5;
            for (uint8_t row = 0; row < count && cursor < deck.size(); ++row) {
                Card c = deck[cursor++];
                c.faceUp = activeDef_.tableauAllFaceUp || (row + 1 == count);
                if (c.faceUp) {
                    c.flipAngle = kPi * 0.75f;
                }
                piles_[2 + col].cards.push_back(c);
            }
        }
        if (cursor < deck.size()) {
            Card startCard = deck[cursor++];
            startCard.faceUp = true;
            startCard.flipAngle = kPi * 0.75f;
            piles_[1].cards.push_back(startCard);
        }
        while (cursor < deck.size()) {
            Card c = deck[cursor++];
            c.faceUp = false;
            piles_[0].cards.push_back(c);
        }
    } else if (isPyramidGame()) {
        // Pyramid Layout:
        // 0 = Stock, 1 = Waste, 2 = Foundation, 3..30 = 28 Pyramid piles, 31..38 = Giza Reserve (if Giza)
        Pile stock{};
        stock.type = PileType::Stock;
        stock.index = 0;
        piles_.push_back(stock);

        Pile waste{};
        waste.type = PileType::Waste;
        waste.index = 0;
        piles_.push_back(waste);

        Pile found{};
        found.type = PileType::Foundation;
        found.index = 0;
        piles_.push_back(found);

        for (uint8_t i = 0; i < 28; ++i) {
            Pile pyr{};
            pyr.type = PileType::Tableau;
            pyr.index = i;
            piles_.push_back(pyr);
        }

        const bool isGiza = (activeDef_.id == "giza");
        if (isGiza) {
            for (uint8_t i = 0; i < 8; ++i) {
                Pile res{};
                res.type = PileType::Tableau;
                res.index = 28 + i;
                piles_.push_back(res);
            }
        }

        size_t cursor = 0;
        for (uint8_t i = 0; i < 28 && cursor < deck.size(); ++i) {
            Card c = deck[cursor++];
            c.faceUp = true;
            c.flipAngle = kPi * 0.75f;
            piles_[3 + i].cards.push_back(c);
        }

        if (isGiza) {
            for (uint8_t col = 0; col < 8; ++col) {
                for (uint8_t row = 0; row < 3 && cursor < deck.size(); ++row) {
                    Card c = deck[cursor++];
                    c.faceUp = true;
                    c.flipAngle = kPi * 0.75f;
                    piles_[31 + col].cards.push_back(c);
                }
            }
        } else {
            while (cursor < deck.size()) {
                Card c = deck[cursor++];
                c.faceUp = false;
                piles_[0].cards.push_back(c);
            }
        }
    } else if (activeDef_.layout == "fan_grid" || (activeDef_.layout == "columns" && activeDef_.tableaus > 12 && !hasScriptHooks())) {
        // 4 Foundations (0..3)
        for (uint8_t i = 0; i < 4; ++i) {
            Pile f{};
            f.type = PileType::Foundation;
            f.index = i;
            piles_.push_back(f);
        }
        // Tableaus (4..)
        const uint8_t numTabs = activeDef_.tableaus > 0 ? activeDef_.tableaus : 18;
        for (uint8_t i = 0; i < numTabs; ++i) {
            Pile t{};
            t.type = PileType::Tableau;
            t.index = i;
            piles_.push_back(t);
        }
        size_t cursor = 0;
        for (uint8_t col = 0; col < numTabs; ++col) {
            uint8_t count = (col < activeDef_.tableauDealCounts.size()) ? activeDef_.tableauDealCounts[col] : 3;
            for (uint8_t row = 0; row < count && cursor < deck.size(); ++row) {
                Card c = deck[cursor++];
                c.faceUp = true;
                c.flipAngle = kPi * 0.75f;
                piles_[4 + col].cards.push_back(c);
            }
        }
    } else if (activeDef_.layout == "canfield") {
        // 0 = Stock, 1 = Waste, 2..5 = 4 Foundations, 6 = Reserve (13 cards), 7..10 = 4 Tableaus
        Pile stock{};
        stock.type = PileType::Stock;
        stock.index = 0;
        piles_.push_back(stock);

        Pile waste{};
        waste.type = PileType::Waste;
        waste.index = 0;
        piles_.push_back(waste);

        for (uint8_t i = 0; i < 4; ++i) {
            Pile f{};
            f.type = PileType::Foundation;
            f.index = i;
            piles_.push_back(f);
        }

        Pile res{};
        res.type = PileType::FreeCell;
        res.index = 0;
        piles_.push_back(res);

        for (uint8_t i = 0; i < 4; ++i) {
            Pile t{};
            t.type = PileType::Tableau;
            t.index = i;
            piles_.push_back(t);
        }

        size_t cursor = 0;
        for (uint8_t i = 0; i < 13 && cursor < deck.size(); ++i) {
            Card c = deck[cursor++];
            c.faceUp = (i == 12);
            if (c.faceUp) c.flipAngle = kPi * 0.75f;
            piles_[6].cards.push_back(c);
        }

        if (cursor < deck.size()) {
            Card st = deck[cursor++];
            st.faceUp = true;
            st.flipAngle = kPi * 0.75f;
            piles_[2].cards.push_back(st);
        }

        for (uint8_t i = 0; i < 4 && cursor < deck.size(); ++i) {
            Card c = deck[cursor++];
            c.faceUp = true;
            c.flipAngle = kPi * 0.75f;
            piles_[7 + i].cards.push_back(c);
        }

        while (cursor < deck.size()) {
            Card c = deck[cursor++];
            c.faceUp = false;
            piles_[0].cards.push_back(c);
        }
    } else if (variant_ == GameVariant::FreeCell || (activeDef_.freecells > 0 && activeDef_.layout != "canfield")) {
        // FreeCells (0..numFC-1), Foundations (numFC..numFC+numF-1), Tableaus (numFC+numF..)
        const uint8_t numFC = activeDef_.freecells > 0 ? activeDef_.freecells : 4;
        const uint8_t numF = activeDef_.foundations > 0 ? activeDef_.foundations : 4;
        const uint8_t numT = activeDef_.tableaus > 0 ? activeDef_.tableaus : 8;
        for (uint8_t i = 0; i < numFC; ++i) {
            Pile p{};
            p.type = PileType::FreeCell;
            p.index = i;
            piles_.push_back(p);
        }
        for (uint8_t i = 0; i < numF; ++i) {
            Pile p{};
            p.type = PileType::Foundation;
            p.index = i;
            piles_.push_back(p);
        }
        for (uint8_t i = 0; i < numT; ++i) {
            Pile p{};
            p.type = PileType::Tableau;
            p.index = i;
            piles_.push_back(p);
        }
        const size_t tabBase = static_cast<size_t>(numFC) + numF;
        if (!activeDef_.tableauDealCounts.empty()) {
            size_t cursor = 0;
            for (uint8_t col = 0; col < numT; ++col) {
                uint8_t count = (col < activeDef_.tableauDealCounts.size()) ? activeDef_.tableauDealCounts[col] : 0;
                for (uint8_t row = 0; row < count && cursor < deck.size(); ++row) {
                    Card c = deck[cursor++];
                    c.faceUp = true;
                    c.flipAngle = kPi * 0.65f;
                    piles_[tabBase + col].cards.push_back(c);
                }
            }
            for (uint8_t fc = 0; fc < numFC && cursor < deck.size(); ++fc) {
                Card c = deck[cursor++];
                c.faceUp = true;
                c.flipAngle = kPi * 0.65f;
                piles_[fc].cards.push_back(c);
            }
        } else {
            for (size_t i = 0; i < deck.size(); ++i) {
                Card c = deck[i];
                c.faceUp = true;
                c.flipAngle = kPi * 0.65f;
                piles_[tabBase + (i % numT)].cards.push_back(c);
            }
        }
    } else if (hasScriptHooks() && activeDef_.layout == "columns") {
        // Generic data-driven columns layout for Eatscript games:
        // 0 = Stock, 1 = Waste, 2..(2+F-1) = Foundations, (2+F).. = Tableaus
        const uint8_t numF = activeDef_.foundations > 0 ? activeDef_.foundations : 1;
        const uint8_t numT = activeDef_.tableaus > 0 ? activeDef_.tableaus : 4;

        Pile stock{};
        stock.type = PileType::Stock;
        stock.index = 0;
        stock.role = "stock";
        piles_.push_back(stock);

        Pile waste{};
        waste.type = PileType::Waste;
        waste.index = 0;
        waste.role = "waste";
        piles_.push_back(waste);

        for (uint8_t i = 0; i < numF; ++i) {
            Pile f{};
            f.type = PileType::Foundation;
            f.index = i;
            f.role = "foundation";
            piles_.push_back(f);
        }
        for (uint8_t i = 0; i < numT; ++i) {
            Pile t{};
            t.type = PileType::Tableau;
            t.index = i;
            t.role = "tableau";
            piles_.push_back(t);
        }

        size_t cursor = 0;
        const size_t tabBase = 2 + numF;
        for (uint8_t col = 0; col < numT; ++col) {
            uint8_t count = (col < activeDef_.tableauDealCounts.size()) ? activeDef_.tableauDealCounts[col] : 1;
            for (uint8_t row = 0; row < count && cursor < deck.size(); ++row) {
                Card c = deck[cursor++];
                c.faceUp = activeDef_.tableauAllFaceUp || (row == count - 1);
                if (c.faceUp) {
                    c.flipAngle = kPi * 0.75f;
                }
                piles_[tabBase + col].cards.push_back(c);
            }
        }
        while (cursor < deck.size()) {
            Card c = deck[cursor++];
            c.faceUp = false;
            piles_[0].cards.push_back(c);
        }
    } else {
        // Klondike:
        // 0 = Stock, 1 = Waste, 2..5 = Foundations, 6..12 = 7 Tableau columns
        Pile stock{};
        stock.type = PileType::Stock;
        stock.index = 0;
        piles_.push_back(stock);

        Pile waste{};
        waste.type = PileType::Waste;
        waste.index = 0;
        piles_.push_back(waste);

        for (uint8_t i = 0; i < 4; ++i) {
            Pile f{};
            f.type = PileType::Foundation;
            f.index = i;
            piles_.push_back(f);
        }
        for (uint8_t i = 0; i < 7; ++i) {
            Pile t{};
            t.type = PileType::Tableau;
            t.index = i;
            piles_.push_back(t);
        }

        size_t cursor = 0;
        for (uint8_t col = 0; col < 7; ++col) {
            uint8_t count = col + 1;
            for (uint8_t row = 0; row < count && cursor < deck.size(); ++row) {
                Card c = deck[cursor++];
                c.faceUp = (row == count - 1);
                if (c.faceUp) {
                    c.flipAngle = kPi * 0.75f;
                }
                piles_[6 + col].cards.push_back(c);
            }
        }
        while (cursor < deck.size()) {
            Card c = deck[cursor++];
            c.faceUp = false;
            piles_[0].cards.push_back(c);
        }
    }

    if (activeDef_.layout == "scatter") {
        rebuildCanonicalScatterBlockers();
    }

    if (scriptEngine_.hasOnDeal()) {
        TurnTransaction setupTx;
        auto ctx = makeScriptContext(&setupTx);
        scriptEngine_.invokeOnDeal(ctx);
    }

    computeLayout(viewportW_, viewportH_);
    if (scriptEngine_.hasOnConfigure() && scriptEngine_.hasOnTurnEnd()) {
        TurnTransaction postDealTx;
        auto postCtx = makeScriptContext(&postDealTx);
        scriptEngine_.invokeOnTurnEnd(postCtx);
        updateCardTargets();
    }
    if (activeDef_.layout == "scatter") {
        triggerDealAnimation();
        return;
    }
    float originX = 0.0f;
    float originY = 0.0f;
    dealOrigin(originX, originY);
    for (auto& p : piles_) {
        for (auto& c : p.cards) {
            c.x = originX;
            c.y = originY;
            c.elevation = 6.0f;
        }
    }
}

void SolitaireBoard::dealOrigin(float& outX, float& outY) const noexcept {
    bool hasHiddenStock = false;
    for (const auto& p : piles_) {
        if (p.type == PileType::Stock) {
            if (p.x > -500.0f && p.y > -500.0f) {
                outX = p.x;
                outY = p.y;
                return;
            }
            hasHiddenStock = true;
        }
    }
    if (hasHiddenStock && viewportW_ > 1.0f) {
        outX = std::max(28.0f, safeLeft_ + 28.0f);
        outY = std::max(24.0f, safeTop_ + 24.0f);
        return;
    }
    for (const auto& p : piles_) {
        if (p.x > -500.0f && p.y > -500.0f) {
            outX = p.x;
            outY = p.y;
            return;
        }
    }
    outX = std::max(0.0f, (viewportW_ - cardW_) * 0.5f);
    outY = safeTop_ + 16.0f;
}

void SolitaireBoard::stagedDealOrigin(float& outX, float& outY) const noexcept {
    for (const auto& p : piles_) {
        if (p.type == PileType::Stock && p.x > -500.0f && p.y > -500.0f) {
            outX = p.x;
            outY = p.y;
            return;
        }
    }
    outX = std::max(28.0f, safeLeft_ + 28.0f);
    outY = std::max(24.0f, safeTop_ + 24.0f);
}

void SolitaireBoard::triggerDealAnimation() noexcept {
    scatterDealActive_ = false;
    stagedDealActive_ = false;
    scatterDealSec_ = 0.0f;
    scatterImpactSoundFired_ = false;

    if (activeDef_.layout == "scatter") {
        // 52 Pickup DeckDrop deal: hold all 52 cards in one neat face-down deck high above
        // the felt, slam straight down under gravity, then burst outward with felt drag.
        scatterDropX_ = std::max(0.0f, (viewportW_ - cardW_) * 0.5f);
        scatterDropY_ = std::max(safeTop_ + 12.0f, (viewportH_ * 0.42f) - cardH_ * 0.5f);
        scatterDealActive_ = true;

        size_t dealtIdx = 0;
        for (auto& p : piles_) {
            for (auto& c : p.cards) {
                c.heldForDeal = false;
                c.x = scatterDropX_;
                c.y = scatterDropY_;
                c.elevation = 210.0f + static_cast<float>(dealtIdx) * 0.85f;
                c.angle = 0.0f;
                // Keep the falling deck uniformly face-down; face-up cards flip cleanly during the scatter hop
                c.flipAngle = c.faceUp ? 3.1415926f : 0.0f;
                c.animDelaySec = 0.0f;
                c.dealSoundPending = false;
                ++dealtIdx;
            }
        }
        return;
    }

    float originX = 0.0f;
    float originY = 0.0f;
    dealOrigin(originX, originY);

    size_t movingCount = 0;
    for (const auto& p : piles_) {
        for (const auto& c : p.cards) {
            if (std::hypot(c.targetX - originX, c.targetY - originY) > 2.0f) {
                ++movingCount;
            }
        }
    }
    const float stepSec = (movingCount > 0)
        ? std::min(0.022f, 0.72f / static_cast<float>(movingCount))
        : 0.0f;

    size_t dealtIdx = 0;
    for (auto& p : piles_) {
        for (auto& c : p.cards) {
            c.heldForDeal = false;
            c.x = originX;
            c.y = originY;
            c.elevation = 6.0f;
            if (std::hypot(c.targetX - originX, c.targetY - originY) > 2.0f) {
                c.animDelaySec = static_cast<float>(dealtIdx) * stepSec;
                c.dealSoundPending = (dealtIdx % 2 == 0);
                ++dealtIdx;
            } else {
                c.animDelaySec = 0.0f;
                c.dealSoundPending = false;
            }
        }
    }
}

void SolitaireBoard::stageDealEmpty() noexcept {
    scatterDealActive_ = false;
    stagedDealActive_ = true;
    scatterDealSec_ = 0.0f;
    scatterImpactSoundFired_ = false;

    float originX = 0.0f;
    float originY = 0.0f;
    stagedDealOrigin(originX, originY);

    size_t stackIdx = 0;
    for (auto& p : piles_) {
        for (auto& c : p.cards) {
            const float d = std::min(12.0f, static_cast<float>(stackIdx) * 0.22f);
            c.heldForDeal = true;
            c.x = originX - d * 0.40f;
            c.y = originY - d * 0.60f;
            c.elevation = 0.0f;
            c.angle = 0.0f;
            // Face-up cards wait face-down in the staged deck so they flip open smoothly on deal
            c.flipAngle = c.faceUp ? 3.1415926f : 0.0f;
            c.animDelaySec = 0.0f;
            c.dealSoundPending = false;
            ++stackIdx;
        }
    }
}

void SolitaireBoard::releaseDealZones(
    const std::vector<int>& zoneIndices,
    float totalSpanSec,
    bool roundRobin,
    bool flipInFlight,
    bool dismissRemainingDeck
) noexcept {
    struct CardRef {
        size_t pileIdx;
        size_t cardIdx;
    };
    std::vector<CardRef> toRelease;

    // Filter to valid, unique zone indices in requested order
    std::vector<size_t> validZones;
    validZones.reserve(zoneIndices.size());
    for (int zi : zoneIndices) {
        if (zi < 0 || static_cast<size_t>(zi) >= piles_.size()) continue;
        const size_t uz = static_cast<size_t>(zi);
        if (std::find(validZones.begin(), validZones.end(), uz) == validZones.end()) {
            validZones.push_back(uz);
        }
    }

    if (roundRobin) {
        size_t maxCards = 0;
        for (size_t pz : validZones) {
            maxCards = std::max(maxCards, piles_[pz].cards.size());
        }
        for (size_t ci = 0; ci < maxCards; ++ci) {
            for (size_t pz : validZones) {
                if (ci < piles_[pz].cards.size() && piles_[pz].cards[ci].heldForDeal) {
                    toRelease.push_back({pz, ci});
                }
            }
        }
    } else {
        for (size_t pz : validZones) {
            const auto& cards = piles_[pz].cards;
            for (size_t ci = 0; ci < cards.size(); ++ci) {
                if (cards[ci].heldForDeal) {
                    toRelease.push_back({pz, ci});
                }
            }
        }
    }

    const float clampedSpan = std::max(0.15f, totalSpanSec);
    const float stepSec = (toRelease.size() > 1)
        ? std::max(0.025f, clampedSpan / static_cast<float>(toRelease.size()))
        : 0.0f;
    const bool thinSounds = (toRelease.size() > 24);

    for (size_t k = 0; k < toRelease.size(); ++k) {
        Card& c = piles_[toRelease[k].pileIdx].cards[toRelease[k].cardIdx];
        c.heldForDeal = false;
        c.animDelaySec = static_cast<float>(k) * stepSec;
        c.dealSoundPending = thinSounds ? ((k % 2) == 0) : true;
        if (!flipInFlight) {
            c.flipAngle = 0.0f;
        }
    }

    if (dismissRemainingDeck) {
        const float dismissDelay = (!toRelease.empty())
            ? (static_cast<float>(toRelease.size() - 1) * stepSec + 0.28f)
            : 0.05f;
        bool playedSlideSound = false;
        for (auto& p : piles_) {
            for (auto& c : p.cards) {
                if (!c.heldForDeal) continue;
                c.heldForDeal = false;
                c.animDelaySec = dismissDelay;
                c.flipAngle = 0.0f;
                const bool movingFar = std::hypot(c.targetX - c.x, c.targetY - c.y) > 4.0f;
                c.dealSoundPending = (movingFar && !playedSlideSound);
                if (c.dealSoundPending) playedSlideSound = true;
            }
        }
    }

    stagedDealActive_ = hasHeldDealCards();
}

void SolitaireBoard::releaseAllHeldDealCards(bool instant) noexcept {
    size_t count = 0;
    for (const auto& p : piles_) {
        for (const auto& c : p.cards) {
            if (c.heldForDeal) ++count;
        }
    }
    const float stepSec = (!instant && count > 1)
        ? std::min(0.018f, 0.35f / static_cast<float>(count))
        : 0.0f;
    size_t k = 0;
    for (auto& p : piles_) {
        for (auto& c : p.cards) {
            if (!c.heldForDeal) continue;
            c.heldForDeal = false;
            if (instant) {
                c.x = c.targetX;
                c.y = c.targetY;
                c.angle = c.targetAngle;
                c.elevation = c.targetElevation;
                c.flipAngle = 0.0f;
                c.animDelaySec = 0.0f;
                c.dealSoundPending = false;
            } else {
                c.animDelaySec = static_cast<float>(k) * stepSec;
                c.dealSoundPending = (k % 2 == 0) && (std::hypot(c.targetX - c.x, c.targetY - c.y) > 4.0f);
                ++k;
            }
        }
    }
    stagedDealActive_ = false;
}

bool SolitaireBoard::hasHeldDealCards() const noexcept {
    for (const auto& p : piles_) {
        for (const auto& c : p.cards) {
            if (c.heldForDeal) return true;
        }
    }
    return false;
}

void SolitaireBoard::setSafeAreaInsets(float top, float right, float bottom, float left) noexcept {
    safeTop_ = std::max(0.0f, top);
    safeRight_ = std::max(0.0f, right);
    safeBottom_ = std::max(0.0f, bottom);
    safeLeft_ = std::max(0.0f, left);
}

void SolitaireBoard::setPixelGrid(int gridW, int gridH, bool snapTiers) noexcept {
    pixelGridW_ = std::max(0, gridW);
    pixelGridH_ = std::max(0, gridH);
    pixelSnapTiers_ = snapTiers;
    if (pixelGridW_ <= 0 || pixelGridH_ <= 0) {
        pixelBakeW_ = 0;
        pixelBakeH_ = 0;
    }
}

void SolitaireBoard::computeLayout(float viewportWidth, float viewportHeight, bool snapRestingCards) {
    struct RestingSnapGuard {
        std::vector<Pile>& piles;
        std::vector<uint8_t> wasResting;
        bool active{false};
        ~RestingSnapGuard() {
            if (!active) return;
            size_t idx = 0;
            for (auto& p : piles) {
                for (auto& c : p.cards) {
                    if (idx < wasResting.size() && wasResting[idx]) {
                        c.x = c.targetX;
                        c.y = c.targetY;
                        c.angle = c.targetAngle;
                        c.elevation = c.targetElevation;
                    }
                    ++idx;
                }
            }
        }
    };
    RestingSnapGuard snapGuard{piles_, {}, snapRestingCards};
    if (snapRestingCards) {
        size_t totalCards = 0;
        for (const auto& p : piles_) totalCards += p.cards.size();
        snapGuard.wasResting.reserve(totalCards);
        for (const auto& p : piles_) {
            for (const auto& c : p.cards) {
                const float dx = c.x - c.targetX;
                const float dy = c.y - c.targetY;
                const float da = c.angle - c.targetAngle;
                const float de = c.elevation - c.targetElevation;
                const bool resting = (!c.heldForDeal) &&
                                     (c.animDelaySec <= 0.0f) &&
                                     (dx * dx + dy * dy <= 0.25f) &&
                                     (std::abs(da) <= 0.003f) &&
                                     (std::abs(de) <= 0.15f) &&
                                     (c.flipAngle <= 0.005f);
                snapGuard.wasResting.push_back(resting ? 1u : 0u);
            }
        }
    }

    viewportW_ = std::max(240.0f, viewportWidth);
    viewportH_ = std::max(240.0f, viewportHeight);

    if (isSandbox()) {
        const float cw = std::clamp(std::min(viewportW_ / 10.5f, viewportH_ / 6.6f), 64.0f, 122.0f);
        cardW_ = std::round(cw);
        cardH_ = std::round(cardW_ * 1.40f);
        const float padLeft = std::max(24.0f, safeLeft_ + 20.0f);
        const float padTop = std::max(24.0f, safeTop_ + 20.0f);
        const float padRight = std::max(24.0f, safeRight_ + 20.0f);
        const float padBottom = std::max(56.0f, safeBottom_ + 48.0f);
        const float maxX = std::max(padLeft, viewportW_ - padRight - cardW_);
        const float maxY = std::max(padTop, viewportH_ - padBottom - cardH_);
        if (!sandboxLayoutInitialized_) {
            for (size_t i = 0; i < piles_.size(); ++i) {
                piles_[i].x = std::clamp(padLeft + static_cast<float>(i) * (cardW_ + 18.0f), padLeft, maxX);
                piles_[i].y = std::clamp(padTop + 12.0f, padTop, maxY);
                piles_[i].showSlot = false;
            }
            sandboxLayoutInitialized_ = true;
            sandboxRefreshHud();
        } else {
            for (auto& p : piles_) {
                p.x = std::clamp(p.x, padLeft * 0.5f, maxX);
                p.y = std::clamp(p.y, padTop * 0.5f, maxY);
            }
        }
        updateCardTargets();
        return;
    }

    uint32_t topCols = 0;
    if (activeDef_.freecells > 0) {
        topCols = activeDef_.freecells + (activeDef_.foundations > 0 ? activeDef_.foundations : 4);
    } else if (activeDef_.foundations > 0) {
        const bool hasWaste = (activeDef_.stockDealMode == "waste_draw_1" || activeDef_.stockDealMode == "waste_draw_3");
        topCols = (hasWaste ? 2u : 1u) + activeDef_.foundations;
    }
    const uint32_t tabCols = (activeDef_.tableaus > 0) ? activeDef_.tableaus :
        (isSpiderVariant(variant_) ? (isSpiderette() ? 7u : 10u) : ((variant_ == GameVariant::FreeCell) ? 8u : 7u));
    const uint32_t numCols = std::max(tabCols, topCols);
    const bool isMobile = isMobileLayout();

    StockPosition effectiveStock = stockPosition_;
    if (effectiveStock == StockPosition::Auto) {
        effectiveStock = isMobile ? StockPosition::BottomRight : StockPosition::TopLeft;
    }

    // Maximized Full-Felt Responsive Framing:
    // With header cleared and single-line telemetry docked at bottom edge,
    // we use lean modern margins (4-12px on mobile, 10-28px on desktop) to maximize card scale,
    // plus any hardware safe-area insets (e.g., iOS Dynamic Island / Home Indicator).
    const float baseMarginX = isMobile
        ? std::clamp(viewportW_ * 0.015f, 4.0f, 12.0f)
        : std::clamp(viewportW_ * 0.018f, 10.0f, 28.0f);
    const float baseMarginY = isMobile
        ? std::clamp(viewportH_ * 0.012f, 6.0f, 12.0f)
        : std::clamp(viewportH_ * 0.014f, 8.0f, 18.0f);
    bool hasTopBadge = false;
    for (const auto& b : blackboard_.badges) {
        if (!b.text.empty() && b.anchor == "top" && b.floatDurationSec <= 0.0f) {
            hasTopBadge = true;
            break;
        }
    }
    const float badgeTopPad = hasTopBadge ? (isMobile ? 16.0f : 22.0f) : 0.0f;
    const float marginX = baseMarginX + std::max(safeLeft_, safeRight_);

    // Reserve top space for full-width portrait stats banner when a `top_right_slot` card reflows above the board
    float portraitBannerTopPad = 0.0f;
    if (viewportH_ > viewportW_) {
        const float maxBannerW = std::max(140.0f, viewportW_ - 2.0f * marginX);
        for (const auto& wc : blackboard_.widgetCards) {
            if (wc.anchor == "top_right_slot" && (!wc.rows.empty() || !wc.title.empty())) {
                size_t barCount = 0;
                size_t kvCount = 0;
                for (const auto& row : wc.rows) {
                    if (row.kind == BoardCardRow::Kind::Bar) ++barCount;
                    else ++kvCount;
                }
                const size_t twoColRows = barCount + (kvCount + 1) / 2;
                const float bFontSz = std::clamp(maxBannerW * 0.036f, 8.5f, 12.5f);
                const float bPadY = std::clamp(maxBannerW * 0.022f, 6.0f, 10.0f);
                const float bRowH = bFontSz + 7.5f;
                const float bHeaderH = wc.title.empty() ? 0.0f : (bFontSz + 9.0f);
                const float bH = bPadY * 2.0f + bHeaderH + static_cast<float>(twoColRows) * bRowH;
                portraitBannerTopPad = std::max(portraitBannerTopPad, bH + 10.0f);
            }
        }
    }

    const float marginY = baseMarginY + safeTop_ + badgeTopPad + portraitBannerTopPad;
    const float bottomReserved = std::max(24.0f, 12.0f + safeBottom_); // Minimal reservation for bottom telemetry + safe area

    const float availW = std::max(120.0f, viewportW_ - 2.0f * marginX);
    const float playfieldH = std::max(120.0f, viewportH_ - bottomReserved);
    const float availH = std::max(120.0f, playfieldH - marginY);

    const bool isLowResPixelGrid = (pixelGridW_ > 0 && pixelGridH_ > 0 && pixelGridH_ <= 480);
    const float pxScale = isLowResPixelGrid
        ? std::max(1.0f, std::max(viewportW_ / static_cast<float>(pixelGridW_), viewportH_ / static_cast<float>(pixelGridH_)))
        : 1.0f;
    auto snapPx = [&](float v) noexcept -> float {
        return isLowResPixelGrid ? (std::round(v / pxScale) * pxScale) : std::round(v);
    };

    // Canonical proportions in units of Card Width (w):
    // Card aspect ratio: 1.40 (height = 1.40 * width)
    constexpr float kCardAspect = 1.40f;
    // On mobile portrait, squeeze column gap ratio down to 4%..8% so cards stay as large as possible.
    // In 360p pixel-art mode, tighten desktop gaps slightly so 7-13 column games gain crisp card pixels.
    const float kGapXRatio = isMobile
        ? std::clamp(viewportW_ * 0.00015f, 0.04f, 0.08f)
        : (isLowResPixelGrid ? 0.08f : 0.15f);
    const float kGapYRatio = isMobile ? 0.10f : (isLowResPixelGrid ? 0.09f : 0.16f);

    if (isPyramidGame()) {
        const bool isGiza = (activeDef_.id == "giza");

        if (!isGiza) {
            const bool useShoulders = (availW >= availH * 0.85f);
            const float stepYRatio = 0.44f;
            const float spanWPerCard = 7.0f + 6.0f * kGapXRatio;
            const float spanHPerCard = useShoulders
                ? (kCardAspect * (6.0f * stepYRatio + 1.0f))
                : (kCardAspect * (6.0f * stepYRatio + 2.0f + kGapYRatio));

            const float maxW_fromWidth = availW / spanWPerCard;
            const float maxW_fromHeight = availH / spanHPerCard;
            const float optimalCardW = std::min(maxW_fromWidth, maxW_fromHeight);
            cardW_ = std::clamp(optimalCardW, 32.0f, 320.0f);
            cardH_ = std::round(cardW_ * kCardAspect);

            const float colGap = std::max(2.0f, std::round(cardW_ * kGapXRatio));
            const float rowGap = std::max(4.0f, std::round(cardH_ * kGapYRatio));
            const float stepY = std::round(cardH_ * stepYRatio);

            const float pyrGridW = 7.0f * cardW_ + 6.0f * colGap;
            const float pyrStartX = std::round((viewportW_ - pyrGridW) * 0.5f);

            if (useShoulders) {
                const float pyrTotalH = 6.0f * stepY + cardH_;
                float pyrTopY = marginY;
                if (playfieldH > pyrTotalH) {
                    pyrTopY = std::round(marginY + (playfieldH - pyrTotalH) * 0.45f);
                }

                size_t pIdx = 3;
                for (uint8_t r = 0; r < 7; ++r) {
                    uint8_t count = r + 1;
                    float rowSpan = static_cast<float>(count) * cardW_ + static_cast<float>(count - 1) * colGap;
                    float rowX = std::round((viewportW_ - rowSpan) * 0.5f);
                    float rowY = pyrTopY + static_cast<float>(r) * stepY;
                    for (uint8_t c = 0; c < count; ++c) {
                        if (pIdx < piles_.size()) {
                            piles_[pIdx].x = rowX + static_cast<float>(c) * (cardW_ + colGap);
                            piles_[pIdx].y = rowY;
                        }
                        ++pIdx;
                    }
                }

                piles_[0].x = pyrStartX;
                piles_[0].y = pyrTopY;
                piles_[1].x = pyrStartX + cardW_ + colGap;
                piles_[1].y = pyrTopY;

                piles_[2].x = pyrStartX + 6.0f * (cardW_ + colGap);
                piles_[2].y = pyrTopY;
            } else {
                const float pyrTotalH = 6.0f * stepY + cardH_ + rowGap + cardH_;
                float pyrTopY = marginY;
                if (playfieldH > pyrTotalH) {
                    pyrTopY = std::round(marginY + (playfieldH - pyrTotalH) * 0.25f);
                }

                size_t pIdx = 3;
                for (uint8_t r = 0; r < 7; ++r) {
                    uint8_t count = r + 1;
                    float rowSpan = static_cast<float>(count) * cardW_ + static_cast<float>(count - 1) * colGap;
                    float rowX = std::round((viewportW_ - rowSpan) * 0.5f);
                    float rowY = pyrTopY + static_cast<float>(r) * stepY;
                    for (uint8_t c = 0; c < count; ++c) {
                        if (pIdx < piles_.size()) {
                            piles_[pIdx].x = rowX + static_cast<float>(c) * (cardW_ + colGap);
                            piles_[pIdx].y = rowY;
                        }
                        ++pIdx;
                    }
                }

                const float bottomY = pyrTopY + 6.0f * stepY + cardH_ + rowGap;
                const float bottomSpan = 3.0f * cardW_ + 2.0f * colGap + cardW_ * 0.5f;
                const float bStartX = std::round((viewportW_ - bottomSpan) * 0.5f);
                piles_[0].x = bStartX;
                piles_[0].y = bottomY;
                piles_[1].x = bStartX + cardW_ + colGap;
                piles_[1].y = bottomY;
                piles_[2].x = bStartX + 2.0f * (cardW_ + colGap) + cardW_ * 0.5f;
                piles_[2].y = bottomY;
            }
        } else {
            // Giza
            const bool useFlanks = (availW >= availH * 1.55f);
            const float stepYRatio = 0.44f;

            if (useFlanks) {
                const float spanWPerCard = 15.0f + 14.0f * kGapXRatio + 1.0f;
                const float spanHPerCard = kCardAspect * (6.0f * stepYRatio + 1.0f + 0.4f);
                const float maxW_fromWidth = availW / spanWPerCard;
                const float maxW_fromHeight = availH / spanHPerCard;
                const float optimalCardW = std::min(maxW_fromWidth, maxW_fromHeight);
                cardW_ = std::clamp(optimalCardW, 30.0f, 320.0f);
                cardH_ = std::round(cardW_ * kCardAspect);

                const float colGap = std::max(2.0f, std::round(cardW_ * kGapXRatio));
                const float stepY = std::round(cardH_ * stepYRatio);

                const float wingW = 4.0f * cardW_ + 3.0f * colGap;
                const float pyrW = 7.0f * cardW_ + 6.0f * colGap;
                const float aisle = std::max(colGap * 2.0f, cardW_ * 0.4f);
                const float totalSpan = 2.0f * wingW + pyrW + 2.0f * aisle;
                const float overallStartX = std::round((viewportW_ - totalSpan) * 0.5f);

                const float leftWingX = overallStartX;
                const float pyrStartX = leftWingX + wingW + aisle;
                const float rightWingX = pyrStartX + pyrW + aisle;

                const float pyrTotalH = 6.0f * stepY + cardH_;
                float pyrTopY = marginY;
                if (playfieldH > pyrTotalH) {
                    pyrTopY = std::round(marginY + (playfieldH - pyrTotalH) * 0.45f);
                }

                size_t pIdx = 3;
                for (uint8_t r = 0; r < 7; ++r) {
                    uint8_t count = r + 1;
                    float rowSpan = static_cast<float>(count) * cardW_ + static_cast<float>(count - 1) * colGap;
                    float rowX = pyrStartX + (pyrW - rowSpan) * 0.5f;
                    float rowY = pyrTopY + static_cast<float>(r) * stepY;
                    for (uint8_t c = 0; c < count; ++c) {
                        if (pIdx < piles_.size()) {
                            piles_[pIdx].x = rowX + static_cast<float>(c) * (cardW_ + colGap);
                            piles_[pIdx].y = rowY;
                        }
                        ++pIdx;
                    }
                }

                piles_[2].x = rightWingX + 3.0f * (cardW_ + colGap);
                piles_[2].y = std::max(marginY, pyrTopY - cardH_ * 0.4f);

                const float wingTopY = pyrTopY + cardH_ * 0.25f;
                for (uint8_t i = 0; i < 4 && (31 + i) < piles_.size(); ++i) {
                    piles_[31 + i].x = leftWingX + static_cast<float>(i) * (cardW_ + colGap);
                    piles_[31 + i].y = wingTopY;
                }
                for (uint8_t i = 0; i < 4 && (35 + i) < piles_.size(); ++i) {
                    piles_[35 + i].x = rightWingX + static_cast<float>(i) * (cardW_ + colGap);
                    piles_[35 + i].y = wingTopY;
                }

                piles_[0].x = -1000.0f;
                piles_[0].y = -1000.0f;
                piles_[1].x = -1000.0f;
                piles_[1].y = -1000.0f;
            } else {
                const float cascadeDepth = 1.0f + 2.0f * 0.20f;
                const float spanWPerCard = 8.0f + 7.0f * kGapXRatio;
                const float spanHPerCard = kCardAspect * (6.0f * stepYRatio + 1.0f + kGapYRatio + cascadeDepth);

                const float maxW_fromWidth = availW / spanWPerCard;
                const float maxW_fromHeight = availH / spanHPerCard;
                const float optimalCardW = std::min(maxW_fromWidth, maxW_fromHeight);
                cardW_ = std::clamp(optimalCardW, 30.0f, 320.0f);
                cardH_ = std::round(cardW_ * kCardAspect);

                const float colGap = std::max(2.0f, std::round(cardW_ * kGapXRatio));
                const float rowGap = std::max(4.0f, std::round(cardH_ * kGapYRatio));
                const float stepY = std::round(cardH_ * stepYRatio);

                const float pyrGridW = 7.0f * cardW_ + 6.0f * colGap;
                const float gizaGridW = 8.0f * cardW_ + 7.0f * colGap;
                const float pyrStartX = std::round((viewportW_ - pyrGridW) * 0.5f);
                const float gizaStartX = std::round((viewportW_ - gizaGridW) * 0.5f);

                const float totalGizaH = 6.0f * stepY + cardH_ + rowGap + cardH_ * cascadeDepth;
                float pyrTopY = marginY;
                if (playfieldH > totalGizaH) {
                    pyrTopY = std::round(marginY + (playfieldH - totalGizaH) * 0.20f);
                }

                size_t pIdx = 3;
                for (uint8_t r = 0; r < 7; ++r) {
                    uint8_t count = r + 1;
                    float rowSpan = static_cast<float>(count) * cardW_ + static_cast<float>(count - 1) * colGap;
                    float rowX = std::round((viewportW_ - rowSpan) * 0.5f);
                    float rowY = pyrTopY + static_cast<float>(r) * stepY;
                    for (uint8_t c = 0; c < count; ++c) {
                        if (pIdx < piles_.size()) {
                            piles_[pIdx].x = rowX + static_cast<float>(c) * (cardW_ + colGap);
                            piles_[pIdx].y = rowY;
                        }
                        ++pIdx;
                    }
                }

                piles_[2].x = pyrStartX + 6.0f * (cardW_ + colGap);
                piles_[2].y = pyrTopY;

                const float bottomY = pyrTopY + 6.0f * stepY + cardH_ + rowGap;
                for (uint8_t i = 0; i < 8 && (31 + i) < piles_.size(); ++i) {
                    piles_[31 + i].x = gizaStartX + static_cast<float>(i) * (cardW_ + colGap);
                    piles_[31 + i].y = bottomY;
                }

                piles_[0].x = -1000.0f;
                piles_[0].y = -1000.0f;
                piles_[1].x = -1000.0f;
                piles_[1].y = -1000.0f;
            }
        }

        updateCardTargets();
        return;
    }

    if (activeDef_.layout == "grid" || activeDef_.layout == "scatter") {
        const uint8_t numFound = activeDef_.foundations;
        const uint8_t numTab = activeDef_.tableaus > 0 ? activeDef_.tableaus : 16;
        const bool hasStock = (activeDef_.stockDealMode != "none");
        const uint8_t topSlots = static_cast<uint8_t>(numFound + (hasStock ? 1 : 0));

        uint8_t cols = activeDef_.gridCols;
        if (cols == 0) {
            const float aspect = availW / std::max(1.0f, availH);
            cols = static_cast<uint8_t>(std::clamp(
                static_cast<int>(std::round(std::sqrt(static_cast<float>(numTab) * aspect * kCardAspect))),
                2,
                static_cast<int>(numTab)
            ));
        }
        cols = static_cast<uint8_t>(std::clamp<int>(cols, 1, static_cast<int>(numTab)));
        const uint8_t rows = static_cast<uint8_t>((numTab + cols - 1) / cols);

        // Reserve comfortable top/bottom padding so grid cards sit clearly above the bottom toolbar
        const float gridTopPad = std::max(marginY, std::clamp(viewportH_ * 0.04f, 18.0f, 40.0f));
        const float gridBotPad = std::max(bottomReserved, std::clamp(viewportH_ * 0.11f, 68.0f, 96.0f) + safeBottom_);
        const float gridPlayH = std::max(120.0f, viewportH_ - gridTopPad - gridBotPad);

        // Choose the top-section row count (1..4) that maximizes card size while keeping
        // all foundations, stock, and tableau grid cells strictly inside the viewport.
        uint8_t bestTopRows = (topSlots > 0) ? 1 : 0;
        uint8_t bestFndPerRow = numFound;
        bool bestStockExtraCol = hasStock;
        uint8_t bestTopCols = topSlots;
        float bestCardW = 0.0f;

        const float gridUnitsH = static_cast<float>(rows) + static_cast<float>(rows > 1 ? rows - 1 : 0) * kGapYRatio;
        if (topSlots == 0) {
            const float spanWPerCard = static_cast<float>(cols) + static_cast<float>(cols > 1 ? cols - 1 : 0) * kGapXRatio;
            const float spanHPerCard = kCardAspect * gridUnitsH;
            bestCardW = std::min(availW / spanWPerCard, gridPlayH / spanHPerCard);
        } else {
            const uint8_t maxTopRows = (numFound > 0) ? std::min<uint8_t>(numFound, 4) : 1;
            for (uint8_t r = 1; r <= maxTopRows; ++r) {
                const uint8_t fndPerRow = (numFound > 0) ? static_cast<uint8_t>((numFound + r - 1) / r) : 0;
                const bool stockExtraCol = hasStock && (numFound == 0 || static_cast<uint16_t>(r) * fndPerRow <= numFound);
                const uint8_t candTopCols = (numFound == 0)
                    ? (hasStock ? 1 : 0)
                    : static_cast<uint8_t>(fndPerRow + (stockExtraCol ? 1 : 0));
                const uint8_t effCols = std::max(cols, candTopCols);

                const float spanWPerCard = static_cast<float>(effCols) + static_cast<float>(effCols > 1 ? effCols - 1 : 0) * kGapXRatio;
                const float topUnitsH = static_cast<float>(r) + (static_cast<float>(r - 1) + 1.2f) * kGapYRatio;
                const float spanHPerCard = kCardAspect * (topUnitsH + gridUnitsH);
                const float candW = std::min(availW / spanWPerCard, gridPlayH / spanHPerCard);

                if (r == 1 || candW > bestCardW * 1.02f) {
                    bestCardW = candW;
                    bestTopRows = r;
                    bestFndPerRow = fndPerRow;
                    bestStockExtraCol = stockExtraCol;
                    bestTopCols = candTopCols;
                }
            }
        }

        const uint8_t effCols = std::max(cols, bestTopCols);
        const float minCardW = std::min(28.0f, bestCardW);
        cardW_ = std::floor(std::clamp(bestCardW, minCardW, 320.0f));
        cardH_ = std::floor(cardW_ * kCardAspect);

        float colGap = std::max(2.0f, std::floor(cardW_ * kGapXRatio));
        float rowGap = std::max(3.0f, std::floor(cardH_ * kGapYRatio));

        // Guard against minimum pixel gap rounding pushing the layout past availW or gridPlayH
        if (effCols > 1) {
            const float maxRowW = static_cast<float>(effCols) * cardW_ + static_cast<float>(effCols - 1) * colGap;
            if (maxRowW > availW) {
                colGap = std::max(1.0f, std::floor((availW - static_cast<float>(effCols) * cardW_) / static_cast<float>(effCols - 1)));
                if (static_cast<float>(effCols) * cardW_ + static_cast<float>(effCols - 1) * colGap > availW) {
                    cardW_ = std::max(12.0f, std::floor((availW - static_cast<float>(effCols - 1) * colGap) / static_cast<float>(effCols)));
                    cardH_ = std::floor(cardW_ * kCardAspect);
                }
            }
        }
        const float topBlockH = (bestTopRows > 0)
            ? (static_cast<float>(bestTopRows) * cardH_ + static_cast<float>(bestTopRows - 1) * rowGap + rowGap * 1.2f)
            : 0.0f;
        const float gridH0 = static_cast<float>(rows) * cardH_ + static_cast<float>(rows > 1 ? rows - 1 : 0) * rowGap;
        if (topBlockH + gridH0 > gridPlayH) {
            const float totalCardRows = static_cast<float>(bestTopRows + rows);
            const float totalGapUnits = (bestTopRows > 0 ? (static_cast<float>(bestTopRows - 1) + 1.2f) : 0.0f)
                + static_cast<float>(rows > 1 ? rows - 1 : 0);
            const float fittedH = std::floor((gridPlayH - totalGapUnits * rowGap) / std::max(1.0f, totalCardRows));
            if (fittedH < cardH_ && fittedH >= 16.0f) {
                cardH_ = fittedH;
                cardW_ = std::max(12.0f, std::floor(cardH_ / kCardAspect));
            }
        }

        const float gridW = static_cast<float>(cols) * cardW_ + static_cast<float>(cols > 1 ? cols - 1 : 0) * colGap;
        const float gridH = static_cast<float>(rows) * cardH_ + static_cast<float>(rows > 1 ? rows - 1 : 0) * rowGap;
        const float topSectionH = (bestTopRows > 0)
            ? (static_cast<float>(bestTopRows) * cardH_ + static_cast<float>(bestTopRows - 1) * rowGap + rowGap * 1.2f)
            : 0.0f;
        const float totalH = topSectionH + gridH;
        const float startX = std::round((viewportW_ - gridW) * 0.5f);
        const float topY = std::round(gridTopPad + std::max(0.0f, (gridPlayH - totalH) * 0.5f));

        if (topSlots > 0) {
            const float topW = static_cast<float>(bestTopCols) * cardW_ + static_cast<float>(bestTopCols > 1 ? bestTopCols - 1 : 0) * colGap;
            const float topStartX = std::round((viewportW_ - topW) * 0.5f);
            for (uint8_t i = 0; i < numFound && i < piles_.size(); ++i) {
                const uint8_t tr = (bestFndPerRow > 0) ? static_cast<uint8_t>(i / bestFndPerRow) : 0;
                const uint8_t tc = (bestFndPerRow > 0) ? static_cast<uint8_t>(i % bestFndPerRow) : i;
                piles_[i].x = std::round(topStartX + static_cast<float>(tc) * (cardW_ + colGap));
                piles_[i].y = std::round(topY + static_cast<float>(tr) * (cardH_ + rowGap));
            }
            if (hasStock && static_cast<size_t>(numFound) + numTab < piles_.size()) {
                const uint8_t sr = bestStockExtraCol ? 0 : static_cast<uint8_t>(numFound / bestFndPerRow);
                const uint8_t sc = bestStockExtraCol ? bestFndPerRow : static_cast<uint8_t>(numFound % bestFndPerRow);
                piles_[static_cast<size_t>(numFound) + numTab].x = std::round(topStartX + static_cast<float>(sc) * (cardW_ + colGap));
                piles_[static_cast<size_t>(numFound) + numTab].y = std::round(topY + static_cast<float>(sr) * (cardH_ + rowGap));
            }
        }

        const float gridTopY = topY + topSectionH;
        for (uint8_t i = 0; i < numTab && (static_cast<size_t>(numFound) + i) < piles_.size(); ++i) {
            const uint8_t r = i / cols;
            const uint8_t c = i % cols;
            piles_[numFound + i].x = std::round(startX + static_cast<float>(c) * (cardW_ + colGap));
            piles_[numFound + i].y = std::round(gridTopY + static_cast<float>(r) * (cardH_ + rowGap));
            piles_[numFound + i].fanDirX = 0.0f;
            piles_[numFound + i].fanDirY = 0.0f;
        }

        if (scriptEngine_.hasOnLayout()) {
            auto ctx = makeScriptContext(nullptr);
            scriptEngine_.invokeOnLayout(ctx, viewportW_, viewportH_);
            cardW_ = ctx.cardW;
            cardH_ = ctx.cardH;
        }
        updateCardTargets();
        return;
    }

    if (activeDef_.layout == "fan_grid" || (activeDef_.layout == "columns" && activeDef_.tableaus > 12 && !hasScriptHooks())) {
        const float spanWPerCard = 6.0f + 5.0f * kGapXRatio;
        const float spanHPerCard = kCardAspect * (4.0f + 3.0f * kGapYRatio + 0.35f);
        const float maxW_fromWidth = availW / spanWPerCard;
        const float maxW_fromHeight = availH / spanHPerCard;
        const float optimalCardW = std::min(maxW_fromWidth, maxW_fromHeight);
        cardW_ = std::clamp(optimalCardW, 36.0f, 320.0f);
        cardH_ = std::round(cardW_ * kCardAspect);

        const float colGap = std::max(2.0f, std::round(cardW_ * kGapXRatio));
        const float rowGap = std::max(4.0f, std::round(cardH_ * kGapYRatio));

        const float fGridW = 4.0f * cardW_ + 3.0f * colGap;
        const float fStartX = std::round((viewportW_ - fGridW) * 0.5f);
        for (uint8_t i = 0; i < 4 && i < piles_.size(); ++i) {
            piles_[i].x = fStartX + static_cast<float>(i) * (cardW_ + colGap);
            piles_[i].y = marginY;
        }

        const float tGridW = 6.0f * cardW_ + 5.0f * colGap;
        const float tStartX = std::round((viewportW_ - tGridW) * 0.5f);
        const float tBaseY = marginY + cardH_ + rowGap;
        for (uint8_t i = 0; i < 18 && (4 + i) < piles_.size(); ++i) {
            uint8_t row = i / 6;
            uint8_t col = i % 6;
            piles_[4 + i].x = tStartX + static_cast<float>(col) * (cardW_ + colGap);
            piles_[4 + i].y = tBaseY + static_cast<float>(row) * (cardH_ + rowGap);
        }

        updateCardTargets();
        return;
    }

    if (activeDef_.layout == "canfield") {
        const float spanWPerCard = 5.2f + 4.0f * kGapXRatio;
        const float spanHPerCard = kCardAspect * (2.0f + kGapYRatio + 1.45f);
        const float maxW_fromWidth = availW / spanWPerCard;
        const float maxW_fromHeight = availH / spanHPerCard;
        const float optimalCardW = std::min(maxW_fromWidth, maxW_fromHeight);
        cardW_ = std::clamp(optimalCardW, 36.0f, 320.0f);
        cardH_ = std::round(cardW_ * kCardAspect);

        const float colGap = std::max(2.0f, std::round(cardW_ * kGapXRatio));
        const float rowGap = std::max(4.0f, std::round(cardH_ * kGapYRatio));

        const float totalGridW = 5.2f * cardW_ + 4.0f * colGap;
        const float startX = std::round((viewportW_ - totalGridW) * 0.5f);
        const float topRowY = marginY;
        const float tableauY = topRowY + cardH_ + rowGap;

        if (piles_.size() > 6) {
            piles_[6].x = startX;
            piles_[6].y = topRowY;
        }
        if (piles_.size() > 1) {
            piles_[0].x = startX;
            piles_[0].y = tableauY;
            piles_[1].x = startX;
            piles_[1].y = tableauY + cardH_ + rowGap;
        }
        const float rightBaseX = startX + 1.2f * (cardW_ + colGap);
        for (uint8_t i = 0; i < 4 && (2 + i) < piles_.size(); ++i) {
            piles_[2 + i].x = rightBaseX + static_cast<float>(i) * (cardW_ + colGap);
            piles_[2 + i].y = topRowY;
        }
        for (uint8_t i = 0; i < 4 && (7 + i) < piles_.size(); ++i) {
            piles_[7 + i].x = rightBaseX + static_cast<float>(i) * (cardW_ + colGap);
            piles_[7 + i].y = tableauY;
        }

        updateCardTargets();
        return;
    }

    if (activeDef_.layout == "tripeaks") {
        // 10-card-wide base, 4 overlapping peak rows (stepY = 0.48 * cardH) + Stock & Foundation row below
        constexpr float stepYRatio = 0.48f;
        const float spanWPerCard = 10.0f + 9.0f * kGapXRatio;
        const float spanHPerCard = kCardAspect * (3.0f * stepYRatio + 2.0f + kGapYRatio * 1.4f);
        const float maxW_fromWidth = availW / spanWPerCard;
        const float maxW_fromHeight = availH / spanHPerCard;
        cardW_ = std::clamp(std::min(maxW_fromWidth, maxW_fromHeight), 32.0f, 320.0f);
        cardH_ = std::round(cardW_ * kCardAspect);

        const float colGap = std::max(2.0f, std::round(cardW_ * kGapXRatio));
        const float rowGap = std::max(6.0f, std::round(cardH_ * kGapYRatio * 1.25f));
        const float stepX = cardW_ + colGap;
        const float stepY = std::round(cardH_ * stepYRatio);

        const float baseW = 10.0f * cardW_ + 9.0f * colGap;
        const float baseStartX = std::round((viewportW_ - baseW) * 0.5f);
        const float totalH = 3.0f * stepY + 2.0f * cardH_ + rowGap;
        const float topY = std::round(marginY + std::max(0.0f, (playfieldH - totalH) * 0.35f));

        // 28 peak nodes at piles_[2..29]
        static constexpr float kPeakCols[28] = {
            // Row 0 (3 peak tops)
            1.5f, 4.5f, 7.5f,
            // Row 1 (6 cards)
            1.0f, 2.0f, 4.0f, 5.0f, 7.0f, 8.0f,
            // Row 2 (9 cards)
            0.5f, 1.5f, 2.5f, 3.5f, 4.5f, 5.5f, 6.5f, 7.5f, 8.5f,
            // Row 3 (10 base cards)
            0.0f, 1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f, 9.0f
        };
        for (uint8_t i = 0; i < 28 && (2 + i) < piles_.size(); ++i) {
            uint8_t row = 3;
            if (i < 3) row = 0;
            else if (i < 9) row = 1;
            else if (i < 18) row = 2;
            piles_[2 + i].x = std::round(baseStartX + kPeakCols[i] * stepX);
            piles_[2 + i].y = topY + static_cast<float>(row) * stepY;
            piles_[2 + i].angle = 0.0f;
            piles_[2 + i].zIndex = static_cast<int32_t>(row);
        }

        // Stock & Foundation centered below the 3 peaks
        if (piles_.size() >= 2) {
            const float botY = topY + 3.0f * stepY + cardH_ + rowGap;
            const float pairW = 2.0f * cardW_ + colGap * 2.0f;
            const float pairX = std::round((viewportW_ - pairW) * 0.5f);
            piles_[0].x = pairX;
            piles_[0].y = botY;
            piles_[0].zIndex = 10;
            piles_[1].x = pairX + cardW_ + colGap * 2.0f;
            piles_[1].y = botY;
            piles_[1].zIndex = 10;
        }

        updateCardTargets();
        return;
    }

    if (activeDef_.layout == "radial_clock") {
        const uint8_t numTab = activeDef_.tableaus > 0 ? activeDef_.tableaus : 12;
        const float minDim = std::min(availW, availH);
        // Fit a ring of rotated cards + slight outward fan inside minDim
        cardW_ = std::clamp(minDim * 0.135f, 36.0f, 160.0f);
        cardH_ = std::round(cardW_ * kCardAspect);

        const float cx = viewportW_ * 0.5f;
        const float cy = marginY + playfieldH * 0.5f;
        const float radius = std::max(cardH_ * 1.15f, minDim * 0.5f - cardH_ * 0.72f);

        for (uint8_t i = 0; i < numTab && i < piles_.size(); ++i) {
            // Clockwise from 12 o'clock (-pi/2)
            const float theta = -kPi * 0.5f + (static_cast<float>(i) / static_cast<float>(numTab)) * (2.0f * kPi);
            const float px = cx + std::cos(theta) * radius - cardW_ * 0.5f;
            const float py = cy + std::sin(theta) * radius - cardH_ * 0.5f;
            piles_[i].x = px;
            piles_[i].y = py;
            piles_[i].angle = theta + kPi * 0.5f;
            piles_[i].fanDirX = std::cos(theta);
            piles_[i].fanDirY = std::sin(theta);
            piles_[i].zIndex = 0;
        }
        // Center foundation / reserve piles
        const size_t remCount = (piles_.size() > numTab) ? (piles_.size() - numTab) : 0;
        const float gap = std::max(4.0f, cardW_ * kGapXRatio);
        const float centerSpanW = static_cast<float>(remCount) * cardW_ + (remCount > 1 ? static_cast<float>(remCount - 1) * gap : 0.0f);
        const float centerStartX = cx - centerSpanW * 0.5f;
        for (size_t k = numTab; k < piles_.size(); ++k) {
            piles_[k].x = centerStartX + static_cast<float>(k - numTab) * (cardW_ + gap);
            piles_[k].y = cy - cardH_ * 0.5f;
            piles_[k].angle = 0.0f;
            piles_[k].zIndex = 2;
        }

        if (scriptEngine_.hasOnLayout()) {
            auto ctx = makeScriptContext(nullptr);
            scriptEngine_.invokeOnLayout(ctx, viewportW_, viewportH_);
            cardW_ = ctx.cardW;
            cardH_ = ctx.cardH;
        }

        updateCardTargets();
        return;
    }

    const bool isScoundrelBoard = (activeDef_.family == "Scoundrel" || activeDef_.category == "RPG");
    // Nominal cascade depth budget (in card heights) below the top tableau card:
    // RPG / Scoundrel boards use single-card Room slots (no tableau cascades), so we only
    // reserve subtle breathing room for shadows/hover rather than a full cascade.
    const float cascadeBudgetRatio = isScoundrelBoard
        ? 0.16f
        : ((variant_ == GameVariant::FreeCell) ? 1.38f : (isSpiderVariant(variant_) ? 1.55f : 1.48f));

    // Solve for maximum card width constrained by both width and height:
    // Horizontal span = numCols * w + (numCols - 1) * (kGapXRatio * w)
    const float spanWPerCard = static_cast<float>(numCols) + static_cast<float>(numCols - 1) * kGapXRatio;
    const float maxW_fromWidth = availW / spanWPerCard;

    // In bottom-stock mode, bottom rail needs a 1.0*h card row
    const bool hasBottomStock = (effectiveStock != StockPosition::TopLeft) &&
        (variant_ == GameVariant::KlondikeDraw1 || variant_ == GameVariant::KlondikeDraw3 || isSpiderVariant(variant_));
    const float spanHPerCard = hasBottomStock
        ? (kCardAspect * (3.0f + 2.0f * kGapYRatio + cascadeBudgetRatio))
        : (kCardAspect * (2.0f + kGapYRatio + cascadeBudgetRatio));
    const float maxW_fromHeight = availH / spanHPerCard;

    // Optimal card scale: perfectly fits in center of display maximizing card size
    // High-res monitors get cards up to 320px; small mobile viewports scale down smoothly without clipping
    const float optimalCardW = std::min(maxW_fromWidth, maxW_fromHeight);
    const float minCardW = std::min(36.0f, maxW_fromWidth);
    cardW_ = std::clamp(optimalCardW, minCardW, 320.0f);
    cardH_ = std::round(cardW_ * kCardAspect);
    pixelBakeW_ = 0;
    pixelBakeH_ = 0;

    if (isLowResPixelGrid) {
        const float gridCardW = cardW_ / pxScale;
        if (pixelSnapTiers_) {
            struct PixelTier { int dispW; int dispH; int bakeW; int bakeH; };
            static constexpr PixelTier kTiers[] = {
                { 110, 154, 55, 77 },
                {  90, 126, 45, 63 },
                {  80, 112, 40, 56 },
                {  70,  98, 70, 98 },
                {  65,  91, 65, 91 },
                {  55,  77, 55, 77 },
                {  45,  63, 45, 63 },
                {  40,  56, 40, 56 },
                {  35,  49, 35, 49 },
            };
            PixelTier chosen = kTiers[sizeof(kTiers) / sizeof(kTiers[0]) - 1];
            for (const auto& t : kTiers) {
                if (static_cast<float>(t.dispW) <= gridCardW + 0.5f) {
                    chosen = t;
                    break;
                }
            }
            cardW_ = static_cast<float>(chosen.dispW) * pxScale;
            cardH_ = static_cast<float>(chosen.dispH) * pxScale;
            pixelBakeW_ = chosen.bakeW;
            pixelBakeH_ = chosen.bakeH;
        } else {
            const float snappedW = std::max(28.0f, std::floor(gridCardW));
            cardW_ = snappedW * pxScale;
            cardH_ = std::round(snappedW * kCardAspect) * pxScale;
        }
    }

    const float colGap = std::max(isLowResPixelGrid ? pxScale * 2.0f : 2.0f, snapPx(cardW_ * kGapXRatio));
    const float rowGap = std::max(isLowResPixelGrid ? pxScale * 2.0f : 4.0f, snapPx(cardH_ * kGapYRatio));

    // 2D Centering: Center the entire board both horizontally and vertically
    const float totalGridW = static_cast<float>(numCols) * cardW_ + static_cast<float>(numCols - 1) * colGap;
    const float startX = snapPx((viewportW_ - totalGridW) * 0.5f);

    const float nominalGridH = cardH_ * (hasBottomStock ? 3.0f : 2.0f) + rowGap * (hasBottomStock ? 2.0f : 1.0f) + std::round(cardH_ * cascadeBudgetRatio);
    float topRowY = marginY;
    if (isScoundrelBoard) {
        const float actualGridH = cardH_ * 2.0f + rowGap;
        if (availH > actualGridH) {
            topRowY = std::round(marginY + (availH - actualGridH) * 0.50f);
        }
    } else if (playfieldH > nominalGridH) {
        const float slackY = playfieldH - nominalGridH;
        topRowY = std::round(marginY + slackY * (hasBottomStock ? 0.15f : 0.28f));
    }
    const float tableauY = topRowY + cardH_ + rowGap;

    if (activeDef_.family == "Yukon" && activeDef_.stockDealMode == "none" && activeDef_.freecells == 0) {
        for (uint8_t i = 0; i < 4; ++i) {
            piles_[i].x = startX + static_cast<float>(3 + i) * (cardW_ + colGap);
            piles_[i].y = topRowY;
        }
        for (uint8_t i = 0; i < 7; ++i) {
            piles_[4 + i].x = startX + static_cast<float>(i) * (cardW_ + colGap);
            piles_[4 + i].y = tableauY;
        }
    } else if (activeDef_.family == "FortyThieves") {
        piles_[0].x = startX;
        piles_[0].y = topRowY;
        piles_[1].x = startX + (cardW_ + colGap);
        piles_[1].y = topRowY;
        for (uint8_t i = 0; i < 8; ++i) {
            piles_[2 + i].x = startX + static_cast<float>(2 + i) * (cardW_ + colGap);
            piles_[2 + i].y = topRowY;
        }
        for (uint8_t i = 0; i < 10; ++i) {
            piles_[10 + i].x = startX + static_cast<float>(i) * (cardW_ + colGap);
            piles_[10 + i].y = tableauY;
        }
    } else if (isSpiderVariant(variant_)) {
        const uint8_t numFoundations = (activeDef_.foundations > 0) ? activeDef_.foundations : (isSpiderette() ? 4u : 8u);
        const uint8_t numTableaus = (activeDef_.tableaus > 0) ? activeDef_.tableaus : (isSpiderette() ? 7u : 10u);
        const size_t tabBase = 1 + numFoundations;

        if (isSpiderette()) {
            if (hasBottomStock) {
                const float bottomRailY = std::round(viewportH_ - bottomReserved - cardH_ - 4.0f);
                piles_[0].x = (effectiveStock == StockPosition::BottomRight)
                    ? (startX + 6.0f * (cardW_ + colGap))
                    : startX;
                piles_[0].y = bottomRailY;
                for (uint8_t i = 0; i < 4; ++i) {
                    piles_[1 + i].x = startX + static_cast<float>(3 + i) * (cardW_ + colGap);
                    piles_[1 + i].y = topRowY;
                }
            } else {
                piles_[0].x = startX;
                piles_[0].y = topRowY;
                for (uint8_t i = 0; i < 4; ++i) {
                    piles_[1 + i].x = startX + static_cast<float>(3 + i) * (cardW_ + colGap);
                    piles_[1 + i].y = topRowY;
                }
            }
            for (uint8_t i = 0; i < numTableaus && (tabBase + i) < piles_.size(); ++i) {
                piles_[tabBase + i].x = startX + static_cast<float>(i) * (cardW_ + colGap);
                piles_[tabBase + i].y = tableauY;
            }
        } else {
            if (hasBottomStock) {
                const float bottomRailY = std::round(viewportH_ - bottomReserved - cardH_ - 4.0f);
                piles_[0].x = (effectiveStock == StockPosition::BottomRight)
                    ? (startX + 9.0f * (cardW_ + colGap))
                    : startX;
                piles_[0].y = bottomRailY;
                for (uint8_t i = 0; i < 8 && (1 + i) < piles_.size(); ++i) {
                    piles_[1 + i].x = startX + static_cast<float>(1 + i) * (cardW_ + colGap);
                    piles_[1 + i].y = topRowY;
                }
            } else {
                piles_[0].x = startX;
                piles_[0].y = topRowY;
                for (uint8_t i = 0; i < 8 && (1 + i) < piles_.size(); ++i) {
                    piles_[1 + i].x = startX + static_cast<float>(2 + i) * (cardW_ + colGap);
                    piles_[1 + i].y = topRowY;
                }
            }
            for (uint8_t i = 0; i < numTableaus && (tabBase + i) < piles_.size(); ++i) {
                piles_[tabBase + i].x = startX + static_cast<float>(i) * (cardW_ + colGap);
                piles_[tabBase + i].y = tableauY;
            }
        }
    } else if (variant_ == GameVariant::Golf) {
        // Golf Layout: Stock at col 2, Foundation at col 4, Tableaux cols 0..6
        piles_[0].x = startX + 2.0f * (cardW_ + colGap);
        piles_[0].y = topRowY;
        piles_[1].x = startX + 4.0f * (cardW_ + colGap);
        piles_[1].y = topRowY;
        for (uint8_t i = 0; i < 7; ++i) {
            piles_[2 + i].x = startX + static_cast<float>(i) * (cardW_ + colGap);
            piles_[2 + i].y = tableauY;
        }
    } else if (variant_ == GameVariant::FreeCell || (activeDef_.freecells > 0 && activeDef_.layout != "canfield")) {
        const uint8_t numFC = activeDef_.freecells > 0 ? activeDef_.freecells : 4;
        const uint8_t numF = activeDef_.foundations > 0 ? activeDef_.foundations : 4;
        const uint8_t numT = activeDef_.tableaus > 0 ? activeDef_.tableaus : 8;
        const size_t tabBase = static_cast<size_t>(numFC) + numF;

        // Responsive wrapping for multi-deck FreeCell variants & narrow portrait viewports:
        // Keep 1x top / 1x tableau on desktop unless wrapping improves card width by >=12% or avoids <34px cards.
        const uint32_t top1Cols = static_cast<uint32_t>(numFC) + numF;
        const bool splitTopEvenly = (numFC > 10 || numF > 10);
        const uint32_t top2Cols = splitTopEvenly
            ? ((top1Cols + 1u) / 2u)
            : std::max<uint32_t>(numFC, numF);
        auto evalCandW = [&](uint32_t effCols, uint32_t tRows, uint32_t tabRows) -> float {
            const float sw = static_cast<float>(effCols) + static_cast<float>(effCols > 1 ? effCols - 1 : 0) * kGapXRatio;
            const float hUnits = static_cast<float>(tRows)
                + static_cast<float>(tRows > 1 ? tRows - 1 : 0) * (kGapYRatio * 0.75f)
                + kGapYRatio
                + static_cast<float>(tabRows) * (1.0f + (tabRows == 2 ? 0.65f : cascadeBudgetRatio))
                + static_cast<float>(tabRows > 1 ? tabRows - 1 : 0) * kGapYRatio;
            return std::min(availW / std::max(1.0f, sw), availH / std::max(1.0f, kCardAspect * hUnits));
        };

        uint32_t bestTopRows = 1u;
        uint32_t bestTabRows = 1u;
        const float w11 = evalCandW(std::max<uint32_t>(top1Cols, numT), 1u, 1u);
        float bestW = w11;
        if (top1Cols > 8u || w11 < 44.0f) {
            const float w21 = evalCandW(std::max<uint32_t>(top2Cols, numT), 2u, 1u);
            if (w21 > bestW * 1.12f || (w11 < 34.0f && w21 > bestW)) {
                bestW = w21;
                bestTopRows = 2u;
                bestTabRows = 1u;
            }
            if (numT >= 11u && w11 < 44.0f) {
                const uint32_t tab2Cols = (static_cast<uint32_t>(numT) + 1u) / 2u;
                const float w12 = evalCandW(std::max<uint32_t>(top1Cols, tab2Cols), 1u, 2u);
                if (w12 > bestW * 1.12f) {
                    bestW = w12;
                    bestTopRows = 1u;
                    bestTabRows = 2u;
                }
                const float w22 = evalCandW(std::max<uint32_t>(top2Cols, tab2Cols), 2u, 2u);
                if (w22 > bestW * 1.12f || (bestW < 34.0f && w22 > bestW)) {
                    bestW = w22;
                    bestTopRows = 2u;
                    bestTabRows = 2u;
                }
            }
        }

        if (bestTopRows == 1u && bestTabRows == 1u) {
            for (uint8_t i = 0; i < numFC && i < piles_.size(); ++i) {
                piles_[i].x = startX + static_cast<float>(i) * (cardW_ + colGap);
                piles_[i].y = topRowY;
            }
            for (uint8_t i = 0; i < numF && (numFC + i) < piles_.size(); ++i) {
                piles_[numFC + i].x = startX + static_cast<float>(numFC + i) * (cardW_ + colGap);
                piles_[numFC + i].y = topRowY;
            }
            const float tabOffset = (numCols > numT) ? 0.5f * static_cast<float>(numCols - numT) * (cardW_ + colGap) : 0.0f;
            for (uint8_t i = 0; i < numT && (tabBase + i) < piles_.size(); ++i) {
                piles_[tabBase + i].x = std::round(startX + tabOffset + static_cast<float>(i) * (cardW_ + colGap));
                piles_[tabBase + i].y = tableauY;
            }
        } else {
            cardW_ = std::floor(std::clamp(bestW, std::min(24.0f, bestW), 320.0f));
            cardH_ = std::floor(cardW_ * kCardAspect);
            const float rColGap = std::max(2.0f, std::floor(cardW_ * kGapXRatio));
            const float rRowGap = std::max(3.0f, std::floor(cardH_ * kGapYRatio));
            const float rTopGapY = std::max(2.0f, std::floor(rRowGap * 0.75f));
            const float rTopY = marginY;

            if (bestTopRows == 1u) {
                const float tw = static_cast<float>(top1Cols) * cardW_ + static_cast<float>(top1Cols > 1 ? top1Cols - 1 : 0) * rColGap;
                const float tx0 = std::round((viewportW_ - tw) * 0.5f);
                for (uint8_t i = 0; i < numFC && i < piles_.size(); ++i) {
                    piles_[i].x = tx0 + static_cast<float>(i) * (cardW_ + rColGap);
                    piles_[i].y = rTopY;
                }
                for (uint8_t i = 0; i < numF && (numFC + i) < piles_.size(); ++i) {
                    piles_[numFC + i].x = tx0 + static_cast<float>(numFC + i) * (cardW_ + rColGap);
                    piles_[numFC + i].y = rTopY;
                }
            } else if (!splitTopEvenly) {
                // Row 0: FreeCells (centered), Row 1: Foundations (centered)
                const float fcW = static_cast<float>(numFC) * cardW_ + static_cast<float>(numFC > 1 ? numFC - 1 : 0) * rColGap;
                const float fcX0 = std::round((viewportW_ - fcW) * 0.5f);
                for (uint8_t i = 0; i < numFC && i < piles_.size(); ++i) {
                    piles_[i].x = fcX0 + static_cast<float>(i) * (cardW_ + rColGap);
                    piles_[i].y = rTopY;
                }
                const float fW = static_cast<float>(numF) * cardW_ + static_cast<float>(numF > 1 ? numF - 1 : 0) * rColGap;
                const float fX0 = std::round((viewportW_ - fW) * 0.5f);
                for (uint8_t i = 0; i < numF && (numFC + i) < piles_.size(); ++i) {
                    piles_[numFC + i].x = fX0 + static_cast<float>(i) * (cardW_ + rColGap);
                    piles_[numFC + i].y = rTopY + cardH_ + rTopGapY;
                }
            } else {
                const uint32_t perRow = top2Cols;
                const float row0W = static_cast<float>(perRow) * cardW_ + static_cast<float>(perRow > 1 ? perRow - 1 : 0) * rColGap;
                const float row0X = std::round((viewportW_ - row0W) * 0.5f);
                const uint32_t rem = top1Cols - perRow;
                const float row1W = static_cast<float>(rem) * cardW_ + static_cast<float>(rem > 1 ? rem - 1 : 0) * rColGap;
                const float row1X = std::round((viewportW_ - row1W) * 0.5f);
                for (uint32_t k = 0; k < top1Cols && k < piles_.size(); ++k) {
                    const bool second = (k >= perRow);
                    const uint32_t col = second ? (k - perRow) : k;
                    piles_[k].x = (second ? row1X : row0X) + static_cast<float>(col) * (cardW_ + rColGap);
                    piles_[k].y = rTopY + (second ? (cardH_ + rTopGapY) : 0.0f);
                }
            }

            const float rTabY = rTopY + static_cast<float>(bestTopRows) * cardH_
                + static_cast<float>(bestTopRows > 1 ? bestTopRows - 1 : 0) * rTopGapY + rRowGap;
            const uint32_t tabPerRow = (bestTabRows == 2u) ? ((static_cast<uint32_t>(numT) + 1u) / 2u) : numT;
            const float availTabH = std::max(cardH_ * 2.1f, (viewportH_ - bottomReserved) - rTabY);
            const float tierStepY = std::floor(availTabH * 0.50f);
            for (uint8_t i = 0; i < numT && (tabBase + i) < piles_.size(); ++i) {
                const uint32_t tr = (bestTabRows == 2u && i >= tabPerRow) ? 1u : 0u;
                const uint32_t tc = (tr == 1u) ? (i - tabPerRow) : i;
                const uint32_t rc = (tr == 1u) ? (numT - tabPerRow) : std::min<uint32_t>(numT, tabPerRow);
                const float rw = static_cast<float>(rc) * cardW_ + static_cast<float>(rc > 1 ? rc - 1 : 0) * rColGap;
                const float rx0 = std::round((viewportW_ - rw) * 0.5f);
                piles_[tabBase + i].x = std::round(rx0 + static_cast<float>(tc) * (cardW_ + rColGap));
                piles_[tabBase + i].y = std::round(rTabY + static_cast<float>(tr) * tierStepY);
            }
        }
    } else if (hasScriptHooks() && activeDef_.layout == "columns" && piles_.size() >= 3 &&
               variant_ != GameVariant::KlondikeDraw1 && variant_ != GameVariant::KlondikeDraw3) {
        const uint8_t numF = activeDef_.foundations > 0 ? activeDef_.foundations : 1;
        const uint8_t numT = activeDef_.tableaus > 0 ? activeDef_.tableaus : 4;
        const size_t tabBase = 2 + numF;
        // Right-align foundations when extra top-row columns exist (e.g. 7-column Klondike variants)
        // so fanned Draw-3 waste piles have generous clearance before Foundation 0.
        // Keep the rightmost top-row slot open when a `top_right_slot` board card (e.g. Scoundrel STATUS) occupies it.
        bool hasTopRightSlotCard = isScoundrelBoard;
        if (!hasTopRightSlotCard) {
            for (const auto& wc : blackboard_.widgetCards) {
                if (wc.anchor == "top_right_slot" && (!wc.rows.empty() || !wc.title.empty())) {
                    hasTopRightSlotCard = true;
                    break;
                }
            }
        }
        const uint32_t rightReservedCols = hasTopRightSlotCard ? 1u : 0u;
        const bool hasStockPile = (activeDef_.stockDealMode != "none");
        const uint32_t top1Cols = (hasStockPile ? 2u : 0u) + static_cast<uint32_t>(numF) + rightReservedCols;
        const uint32_t top2Cols = (top1Cols + 1u) / 2u;

        auto evalCandW = [&](uint32_t effCols, uint32_t tRows, uint32_t tabRows) -> float {
            const float sw = static_cast<float>(effCols) + static_cast<float>(effCols > 1 ? effCols - 1 : 0) * kGapXRatio;
            const float hUnits = static_cast<float>(tRows)
                + static_cast<float>(tRows > 1 ? tRows - 1 : 0) * (kGapYRatio * 0.75f)
                + kGapYRatio
                + static_cast<float>(tabRows) * (1.0f + (tabRows == 2 ? 0.65f : cascadeBudgetRatio))
                + static_cast<float>(tabRows > 1 ? tabRows - 1 : 0) * kGapYRatio;
            return std::min(availW / std::max(1.0f, sw), availH / std::max(1.0f, kCardAspect * hUnits));
        };

        uint32_t bestTopRows = 1u;
        uint32_t bestTabRows = 1u;
        const float w11 = evalCandW(std::max<uint32_t>(std::max<uint32_t>(top1Cols, 2u + numF), numT), 1u, 1u);
        float bestW = w11;
        if (!isScoundrelBoard && !hasTopRightSlotCard && !scriptEngine_.hasOnLayout() &&
            (top1Cols > 8u || numT >= 11u || w11 < 44.0f)) {
            if (numF >= 6u) {
                const float w21 = evalCandW(std::max<uint32_t>(top2Cols, numT), 2u, 1u);
                if (w21 > bestW * 1.12f || (w11 < 34.0f && w21 > bestW)) {
                    bestW = w21;
                    bestTopRows = 2u;
                    bestTabRows = 1u;
                }
            }
            if (numT >= 11u && w11 < 44.0f) {
                const uint32_t tab2Cols = (static_cast<uint32_t>(numT) + 1u) / 2u;
                const float w12 = evalCandW(std::max<uint32_t>(top1Cols, tab2Cols), 1u, 2u);
                if (w12 > bestW * 1.12f) {
                    bestW = w12;
                    bestTopRows = 1u;
                    bestTabRows = 2u;
                }
                if (numF >= 6u) {
                    const float w22 = evalCandW(std::max<uint32_t>(top2Cols, tab2Cols), 2u, 2u);
                    if (w22 > bestW * 1.12f || (bestW < 34.0f && w22 > bestW)) {
                        bestW = w22;
                        bestTopRows = 2u;
                        bestTabRows = 2u;
                    }
                }
            }
        }

        if (bestTopRows == 1u && bestTabRows == 1u) {
            piles_[0].x = startX;
            piles_[0].y = topRowY;
            piles_[1].x = startX + (cardW_ + colGap);
            piles_[1].y = topRowY;
            const uint32_t foundStartCol = (numCols > static_cast<uint32_t>(numF) + 2u + rightReservedCols)
                ? (numCols - static_cast<uint32_t>(numF) - rightReservedCols)
                : 2u;
            for (uint8_t i = 0; i < numF && (2 + i) < piles_.size(); ++i) {
                piles_[2 + i].x = startX + static_cast<float>(foundStartCol + i) * (cardW_ + colGap);
                piles_[2 + i].y = topRowY;
            }
            for (uint8_t i = 0; i < numT && (tabBase + i) < piles_.size(); ++i) {
                piles_[tabBase + i].x = startX + static_cast<float>(i) * (cardW_ + colGap);
                piles_[tabBase + i].y = tableauY;
            }
        } else {
            cardW_ = std::floor(std::clamp(bestW, std::min(24.0f, bestW), 320.0f));
            cardH_ = std::floor(cardW_ * kCardAspect);
            const float rColGap = std::max(2.0f, std::floor(cardW_ * kGapXRatio));
            const float rRowGap = std::max(3.0f, std::floor(cardH_ * kGapYRatio));
            const float rTopGapY = std::max(2.0f, std::floor(rRowGap * 0.75f));
            const float rTopY = marginY;

            const uint32_t topSlots = (hasStockPile ? 2u : 0u) + numF;
            const uint32_t topPerRow = (bestTopRows == 2u) ? ((topSlots + 1u) / 2u) : topSlots;
            const float row0W = static_cast<float>(topPerRow) * cardW_ + static_cast<float>(topPerRow > 1 ? topPerRow - 1 : 0) * rColGap;
            const float row0X = std::round((viewportW_ - row0W) * 0.5f);
            const uint32_t remTop = (bestTopRows == 2u && topSlots > topPerRow) ? (topSlots - topPerRow) : 0u;
            const float row1W = static_cast<float>(remTop) * cardW_ + static_cast<float>(remTop > 1 ? remTop - 1 : 0) * rColGap;
            const float row1X = std::round((viewportW_ - row1W) * 0.5f);

            if (hasStockPile) {
                piles_[0].x = row0X;
                piles_[0].y = rTopY;
                piles_[1].x = row0X + (cardW_ + rColGap);
                piles_[1].y = rTopY;
            } else {
                piles_[0].x = -2000.0f;
                piles_[0].y = -2000.0f;
                piles_[1].x = -2000.0f;
                piles_[1].y = -2000.0f;
            }
            const uint32_t fOffset = hasStockPile ? 2u : 0u;
            for (uint8_t i = 0; i < numF && (2 + i) < piles_.size(); ++i) {
                const uint32_t slot = fOffset + i;
                const bool second = (bestTopRows == 2u && slot >= topPerRow);
                const uint32_t col = second ? (slot - topPerRow) : slot;
                piles_[2 + i].x = (second ? row1X : row0X) + static_cast<float>(col) * (cardW_ + rColGap);
                piles_[2 + i].y = rTopY + (second ? (cardH_ + rTopGapY) : 0.0f);
            }

            const float rTabY = rTopY + static_cast<float>(bestTopRows) * cardH_
                + static_cast<float>(bestTopRows > 1 ? bestTopRows - 1 : 0) * rTopGapY + rRowGap;
            const uint32_t tabPerRow = (bestTabRows == 2u) ? ((static_cast<uint32_t>(numT) + 1u) / 2u) : numT;
            const float availTabH = std::max(cardH_ * 2.1f, (viewportH_ - bottomReserved) - rTabY);
            const float tierStepY = std::floor(availTabH * 0.50f);
            for (uint8_t i = 0; i < numT && (tabBase + i) < piles_.size(); ++i) {
                const uint32_t tr = (bestTabRows == 2u && i >= tabPerRow) ? 1u : 0u;
                const uint32_t tc = (tr == 1u) ? (i - tabPerRow) : i;
                const uint32_t rc = (tr == 1u) ? (numT - tabPerRow) : std::min<uint32_t>(numT, tabPerRow);
                const float rw = static_cast<float>(rc) * cardW_ + static_cast<float>(rc > 1 ? rc - 1 : 0) * rColGap;
                const float rx0 = std::round((viewportW_ - rw) * 0.5f);
                piles_[tabBase + i].x = std::round(rx0 + static_cast<float>(tc) * (cardW_ + rColGap));
                piles_[tabBase + i].y = std::round(rTabY + static_cast<float>(tr) * tierStepY);
            }
        }
    } else {
        // Klondike Draw 1 & Draw 3
        if (hasBottomStock) {
            // Thumb-zone layout: 4 Foundations centered at top, Stock and Waste at bottom rail
            const float foundStartX = startX + 1.5f * (cardW_ + colGap);
            for (uint8_t i = 0; i < 4; ++i) {
                piles_[2 + i].x = std::round(foundStartX + static_cast<float>(i) * (cardW_ + colGap));
                piles_[2 + i].y = topRowY;
            }
            for (uint8_t i = 0; i < 7; ++i) {
                piles_[6 + i].x = startX + static_cast<float>(i) * (cardW_ + colGap);
                piles_[6 + i].y = tableauY;
            }

            const float bottomRailY = std::round(viewportH_ - bottomReserved - cardH_ - 4.0f);
            if (effectiveStock == StockPosition::BottomRight) {
                // Stock at column 6 (rightmost); leave extra room left of Stock for Draw-3 waste fan
                const bool isDraw3Layout = (variant_ == GameVariant::KlondikeDraw3 || activeDef_.stockDealMode == "waste_draw_3");
                piles_[0].x = startX + 6.0f * (cardW_ + colGap);
                piles_[0].y = bottomRailY;
                piles_[1].x = startX + (isDraw3Layout ? 4.50f : 5.0f) * (cardW_ + colGap);
                piles_[1].y = bottomRailY;
            } else {
                // BottomLeft: Stock at column 0 (leftmost), Waste at column 1
                piles_[0].x = startX;
                piles_[0].y = bottomRailY;
                piles_[1].x = startX + (cardW_ + colGap);
                piles_[1].y = bottomRailY;
            }
        } else {
            // Traditional Top-Left stock layout
            piles_[0].x = startX;
            piles_[0].y = topRowY;
            piles_[1].x = startX + (cardW_ + colGap);
            piles_[1].y = topRowY;

            for (uint8_t i = 0; i < 4; ++i) {
                piles_[2 + i].x = startX + static_cast<float>(3 + i) * (cardW_ + colGap);
                piles_[2 + i].y = topRowY;
            }
            for (uint8_t i = 0; i < 7; ++i) {
                piles_[6 + i].x = startX + static_cast<float>(i) * (cardW_ + colGap);
                piles_[6 + i].y = tableauY;
            }
        }
    }

    if (scriptEngine_.hasOnLayout()) {
        auto ctx = makeScriptContext(nullptr);
        scriptEngine_.invokeOnLayout(ctx, viewportW_, viewportH_);
        cardW_ = ctx.cardW;
        cardH_ = ctx.cardH;
    }

    updateCardTargets();
    if (stagedDealActive_) {
        float ox = 0.0f;
        float oy = 0.0f;
        stagedDealOrigin(ox, oy);
        size_t stackIdx = 0;
        for (auto& p : piles_) {
            for (auto& c : p.cards) {
                if (c.heldForDeal) {
                    const float d = std::min(12.0f, static_cast<float>(stackIdx) * 0.22f);
                    c.x = ox - d * 0.40f;
                    c.y = oy - d * 0.60f;
                    ++stackIdx;
                }
            }
        }
    }
}

void SolitaireBoard::setCardDeviation(float dev) noexcept {
    cardDeviation_ = std::clamp(dev, 0.0f, 1.0f);
    if (scriptEngine_.hasOnLayout()) {
        auto ctx = makeScriptContext(nullptr);
        scriptEngine_.invokeOnLayout(ctx, viewportW_, viewportH_);
        cardW_ = ctx.cardW;
        cardH_ = ctx.cardH;
    }

    updateCardTargets();
}

void SolitaireBoard::updateCardTargets() {
    statusCacheDirty_ = true;
    bool bottomStockActive = false;
    float bottomRailStockY = viewportH_ - 56.0f;
    if (variant_ == GameVariant::KlondikeDraw1 || variant_ == GameVariant::KlondikeDraw3) {
        if (!piles_.empty() && piles_[0].y > (viewportH_ * 0.5f)) {
            bottomStockActive = true;
            bottomRailStockY = piles_[0].y - 8.0f;
        }
    }
    // 14px safety clearance above bottom molding bar (or clearance above bottom stock)
    const float maxTableauBottom = bottomStockActive ? bottomRailStockY : (viewportH_ - 56.0f);

    const bool isLowResPixelGrid = (pixelGridW_ > 0 && pixelGridH_ > 0 && pixelGridH_ <= 480);
    const float pxScale = isLowResPixelGrid
        ? std::max(1.0f, std::max(viewportW_ / static_cast<float>(pixelGridW_), viewportH_ / static_cast<float>(pixelGridH_)))
        : 1.0f;
    auto snapPx = [&](float v) noexcept -> float {
        return isLowResPixelGrid ? (std::round(v / pxScale) * pxScale) : std::round(v);
    };

    // Vector-proportional deviation: 0% = 0px, 0 deg; 100% = up to +-10px, +-5 deg
    // Stacked piles (Stock, Waste, Foundation) use 50% of the deviation setting so they stay tidy.
    // In 360p pixel-art mode, lock resting cards to the pixel grid with zero micro-jitter.
    const float cardScale = cardW_ / 96.0f;
    const float maxPosDev = isLowResPixelGrid ? 0.0f : (10.0f * cardScale * cardDeviation_);
    const float maxAngleRad = isLowResPixelGrid ? 0.0f : ((5.0f * (kPi / 180.0f)) * cardDeviation_);
    const float stackPosDev = maxPosDev * 0.50f;
    const float stackAngleRad = maxAngleRad * 0.50f;

    for (size_t pIdx = 0; pIdx < piles_.size(); ++pIdx) {
        auto& p = piles_[pIdx];
        if ((isPyramidGame() && pIdx >= 3 && pIdx <= 30) ||
            (activeDef_.layout == "tripeaks" && pIdx >= 2 && pIdx <= 29)) {
            for (auto& c : p.cards) {
                c.targetX = p.x;
                c.targetY = p.y;
                c.targetAngle = p.angle;
                c.targetElevation = (static_cast<int>(pIdx) == selectedPileIdx_) ? 14.0f : 0.0f;
                c.enshadedGlow = (static_cast<int>(pIdx) == selectedPileIdx_);
            }
            continue;
        }
        if (activeDef_.layout == "scatter" && p.type == PileType::Tableau &&
            std::abs(p.fanDirX) < 0.001f && std::abs(p.fanDirY) < 0.001f) {
            for (auto& c : p.cards) {
                c.targetX = p.x;
                c.targetY = p.y;
                c.targetAngle = p.angle;
                c.targetElevation = 0.0f;
            }
            continue;
        }
        if (p.type == PileType::Tableau) {
            float downStep = snapPx(cardH_ * 0.14f);
            float upStep = snapPx(cardH_ * 0.24f);

            const bool isStandardVerticalFan = (std::abs(p.fanDirX) < 0.001f && p.fanDirY > 0.999f);
            if (isStandardVerticalFan) {
                size_t downCount = 0;
                size_t upCount = 0;
                for (const auto& c : p.cards) {
                    if (c.faceUp) ++upCount;
                    else ++downCount;
                }
                const float projectedH = p.y + cardH_ + static_cast<float>(downCount) * downStep +
                                         (upCount > 0 ? static_cast<float>(upCount - 1) * upStep : 0.0f);
                if (projectedH > maxTableauBottom && (downCount + upCount) > 1) {
                    const float availableSpan = maxTableauBottom - p.y - cardH_;
                    const float neededSpan = static_cast<float>(downCount) * downStep +
                                             static_cast<float>(upCount > 0 ? upCount - 1 : 0) * upStep;
                    const float scale = availableSpan / std::max(1.0f, neededSpan);

                    // Minimum step bounds proportional to card scale so indices/ranks are always clearly legible
                    const float minDownStep = isLowResPixelGrid
                        ? std::max(3.0f * pxScale, snapPx(cardH_ * 0.06f))
                        : std::max(6.0f, std::round(cardH_ * 0.06f));
                    const float pixelMinUp = ((cardW_ / pxScale >= 55.0f) ? 12.0f : 10.0f) * pxScale;
                    const float minUpStep = isLowResPixelGrid
                        ? std::max(pixelMinUp, snapPx(cardH_ * 0.14f))
                        : std::max(14.0f, std::round(cardH_ * 0.12f));

                    downStep = std::max(minDownStep, snapPx(downStep * scale));
                    upStep = std::max(minUpStep, snapPx(upStep * scale));
                }
            } else {
                downStep = std::round(cardH_ * 0.08f);
                upStep = std::round(cardH_ * 0.16f);
            }
            if (p.customFanStepUp > 0.0f) {
                upStep = std::round(p.customFanStepUp);
            }
            if (p.customFanStepDown > 0.0f) {
                downStep = std::round(p.customFanStepDown);
            }
            p.fanOffsetDown = downStep;
            p.fanOffsetUp = upStep;

            float curX = p.x;
            float curY = p.y;
            for (size_t i = 0; i < p.cards.size(); ++i) {
                // Subtle organic tactile micro-jitter for hand-dealt tableau feel
                const float jx = cardHashNoise(seed_, p.cards[i].id, 101) * maxPosDev;
                const float jy = cardHashNoise(seed_, p.cards[i].id, 102) * (maxPosDev * 0.60f);
                const float ja = cardHashNoise(seed_, p.cards[i].id, 103) * maxAngleRad;

                p.cards[i].targetX = curX + jx;
                p.cards[i].targetY = curY + jy;
                p.cards[i].targetAngle = p.angle + ja;
                p.cards[i].targetElevation = 0.0f;
                const float step = p.cards[i].faceUp ? upStep : downStep;
                curX += p.fanDirX * step;
                curY += p.fanDirY * step;
            }
        } else if (p.type == PileType::Waste) {
            const size_t n = p.cards.size();
            const bool isDraw3 = (variant_ == GameVariant::KlondikeDraw3 && n > 1);
            const size_t visibleStart = (isDraw3 && n > 3) ? (n - 3) : 0;
            auto computeStackLiftPx = [cardScale](size_t cardIdx) noexcept -> float {
                const float raw = static_cast<float>(cardIdx) * 0.32f;
                const float compressed = (raw <= 9.0f)
                    ? raw
                    : (9.0f + 3.8f * (1.0f - std::exp(-(raw - 9.0f) / 6.0f)));
                return compressed * cardScale;
            };
            for (size_t i = 0; i < n; ++i) {
                float fanOffset = 0.0f;
                size_t liftIdx = i;
                if (isDraw3) {
                    size_t visibleIdx = (i >= visibleStart) ? (i - visibleStart) : 0;
                    fanOffset = static_cast<float>(visibleIdx) * std::round(cardW_ * 0.22f);
                    // Base stack rises under the leftmost card; fanned cards step gently on top
                    liftIdx = (i <= visibleStart) ? i : (visibleStart + (visibleIdx > 0 ? 1u : 0u));
                }
                const float lift = computeStackLiftPx(liftIdx);
                const float liftX = -lift * 0.22f;
                const float liftY = -lift * 0.85f;
                const float jx = cardHashNoise(seed_, p.cards[i].id, 201) * stackPosDev;
                const float jy = cardHashNoise(seed_, p.cards[i].id, 202) * (stackPosDev * 0.60f);
                const float ja = cardHashNoise(seed_, p.cards[i].id, 203) * stackAngleRad;

                p.cards[i].targetX = p.x + fanOffset + liftX + jx;
                p.cards[i].targetY = p.y + liftY + jy;
                p.cards[i].targetAngle = p.angle + ja;
                p.cards[i].targetElevation = 0.0f;
            }
        } else if (p.type == PileType::Stock) {
            auto computeStackLiftPx = [cardScale](size_t cardIdx) noexcept -> float {
                const float raw = static_cast<float>(cardIdx) * 0.34f;
                const float compressed = (raw <= 9.5f)
                    ? raw
                    : (9.5f + 4.0f * (1.0f - std::exp(-(raw - 9.5f) / 6.0f)));
                return compressed * cardScale;
            };
            for (size_t i = 0; i < p.cards.size(); ++i) {
                // Progressive perspective stack lift + organic hand-stacked micro-jitter
                const float lift = computeStackLiftPx(i);
                const float liftX = -lift * 0.24f;
                const float liftY = -lift * 0.88f;
                const float jx = cardHashNoise(seed_, p.cards[i].id, 301) * stackPosDev;
                const float jy = cardHashNoise(seed_, p.cards[i].id, 302) * (stackPosDev * 0.60f);
                const float ja = cardHashNoise(seed_, p.cards[i].id, 303) * stackAngleRad;

                p.cards[i].targetX = p.x + liftX + jx;
                p.cards[i].targetY = p.y + liftY + jy;
                p.cards[i].targetAngle = p.angle + ja;
                p.cards[i].targetElevation = 0.0f;
            }
        } else if (p.type == PileType::Foundation) {
            auto computeStackLiftPx = [cardScale](size_t cardIdx) noexcept -> float {
                const float raw = static_cast<float>(cardIdx) * 0.32f;
                const float compressed = (raw <= 8.5f)
                    ? raw
                    : (8.5f + 3.5f * (1.0f - std::exp(-(raw - 8.5f) / 6.0f)));
                return compressed * cardScale;
            };
            for (size_t i = 0; i < p.cards.size(); ++i) {
                const float lift = computeStackLiftPx(i);
                const float liftX = -lift * 0.22f;
                const float liftY = -lift * 0.86f;
                const float jx = cardHashNoise(seed_, p.cards[i].id, 401) * stackPosDev;
                const float jy = cardHashNoise(seed_, p.cards[i].id, 402) * (stackPosDev * 0.60f);
                const float ja = cardHashNoise(seed_, p.cards[i].id, 403) * stackAngleRad;

                p.cards[i].targetX = p.x + liftX + jx;
                p.cards[i].targetY = p.y + liftY + jy;
                p.cards[i].targetAngle = p.angle + ja;
                p.cards[i].targetElevation = 0.0f;
            }
        } else {
            for (size_t i = 0; i < p.cards.size(); ++i) {
                const float jx = cardHashNoise(seed_, p.cards[i].id, 501) * (maxPosDev * 0.60f);
                const float jy = cardHashNoise(seed_, p.cards[i].id, 502) * (maxPosDev * 0.60f);
                const float ja = cardHashNoise(seed_, p.cards[i].id, 503) * (maxAngleRad * 0.65f);

                p.cards[i].targetX = p.x + jx;
                p.cards[i].targetY = p.y + jy;
                p.cards[i].targetAngle = p.angle + ja;
                p.cards[i].targetElevation = 0.0f;
            }
        }
    }

    if (selectedPileIdx_ >= 0 && static_cast<size_t>(selectedPileIdx_) < piles_.size()) {
        auto& sp = piles_[static_cast<size_t>(selectedPileIdx_)];
        if (!sp.cards.empty()) {
            sp.cards.back().targetElevation = 14.0f;
            sp.cards.back().enshadedGlow = true;
        }
    }
}

bool SolitaireBoard::isInputLocked() const noexcept {
    for (const auto& act : pendingActions_) {
        if (act.lockInput) return true;
    }
    return false;
}

void SolitaireBoard::updateAnimations(float dt) {
    const float clampedDt = std::min(dt, 0.05f);
    if (!pendingActions_.empty()) {
        std::vector<std::string> dueActions;
        for (size_t i = 0; i < pendingActions_.size();) {
            pendingActions_[i].remainingSec -= clampedDt;
            if (pendingActions_[i].remainingSec <= 0.0f) {
                dueActions.push_back(std::move(pendingActions_[i].fnName));
                pendingActions_.erase(pendingActions_.begin() + static_cast<ptrdiff_t>(i));
            } else {
                ++i;
            }
        }
        if (!dueActions.empty()) {
            clearHint();
            TurnTransaction tx;
            auto ctx = makeScriptContext(&tx);
            for (const auto& fn : dueActions) {
                scriptEngine_.invokeNamedAction(ctx, fn);
            }
            bool hadMoveOp = false;
            bool hadFlipOp = false;
            for (const auto& op : tx.ops) {
                if (op.type == BoardOpType::MoveCards) hadMoveOp = true;
                else if (op.type == BoardOpType::FlipCard) hadFlipOp = true;
            }
            if (hadMoveOp && pendingBoardSoundCount_ < pendingBoardSounds_.size()) {
                pendingBoardSounds_[pendingBoardSoundCount_++] = BoardSoundKind::MatchCollect;
            } else if (hadFlipOp && pendingBoardSoundCount_ < pendingBoardSounds_.size()) {
                pendingBoardSounds_[pendingBoardSoundCount_++] = BoardSoundKind::FlipDown;
            }
            if (activeDef_.allowUndo && (!tx.ops.empty() || tx.hasWidgetSnapshot)) {
                if (tx.hasWidgetSnapshot) {
                    tx.nextWidgetCards = blackboard_.widgetCards;
                    tx.nextBadges = blackboard_.badges;
                    tx.nextZoneHighlights = blackboard_.zoneHighlights;
                }
                txUndoStack_.push_back(std::move(tx));
                txRedoStack_.clear();
            }
            updateCardTargets();
        }
    }
    for (auto& b : blackboard_.badges) {
        if (b.floatDurationSec > 0.0f && !b.text.empty()) {
            b.ageSec = std::min(b.floatDurationSec + 0.1f, b.ageSec + clampedDt);
        }
    }

    if (!isVictory()) {
        if (!timerPaused_ && gameStatus() != GameStatus::Defeat && (moveCount_ > 0u || elapsedSeconds_ > 0.0f)) {
            elapsedSeconds_ += clampedDt;
        }
        victorySeconds_ = 0.0f;
        victoryHookFired_ = false;
    } else {
        if (!victoryHookFired_) {
            victoryHookFired_ = true;
            if (scriptEngine_.hasOnVictory()) {
                ScriptBoardContext ctx{&piles_, &blackboard_, &score_, &rngState_, nullptr, cardW_, cardH_, viewportW_, viewportH_};
                scriptEngine_.invokeOnVictory(ctx);
            }
        }
        victorySeconds_ += clampedDt;
    }

    const float springLerp = 1.0f - std::exp(-18.0f * clampedDt);
    const float flipLerp = 1.0f - std::exp(-10.0f * clampedDt);
    const bool isScatterLayout = (activeDef_.layout == "scatter");
    constexpr float kScatterDropDur = 0.32f;
    constexpr float kScatterSkidDur = 1.40f;
    constexpr float kScatterDragK   = 2.6f;
    bool scatterJustFinished = false;
    if (scatterDealActive_) {
        if (!isScatterLayout) {
            scatterDealActive_ = false;
        } else {
            scatterDealSec_ += clampedDt;
            if (!scatterImpactSoundFired_ && scatterDealSec_ >= kScatterDropDur) {
                scatterImpactSoundFired_ = true;
                if (pendingBoardSoundCount_ < pendingBoardSounds_.size()) {
                    pendingBoardSounds_[pendingBoardSoundCount_++] = BoardSoundKind::DeckDropImpact;
                }
            }
            if (scatterDealSec_ >= kScatterDropDur + kScatterSkidDur) {
                scatterDealActive_ = false;
                scatterJustFinished = true;
            }
        }
    }

    size_t scatterCardIdx = 0;
    for (auto& p : piles_) {
        for (auto& c : p.cards) {
            if (!c.rainFaceInitialized) {
                c.rainLastFaceUp = c.faceUp;
                c.rainFaceInitialized = true;
                if (c.flipAngle > 0.05f) {
                    c.rainExposureSec = 0.0f;
                }
            } else if (c.faceUp != c.rainLastFaceUp) {
                c.rainLastFaceUp = c.faceUp;
                c.rainExposureSec = 0.0f;
            }
            if (c.flipAngle > 0.05f) {
                c.rainExposureSec = 0.0f;
            } else if (c.rainExposureSec < 12.0f) {
                c.rainExposureSec = std::min(12.0f, c.rainExposureSec + clampedDt);
            }

            if (scatterJustFinished && p.type != PileType::Foundation) {
                c.x = c.targetX;
                c.y = c.targetY;
                c.elevation = c.targetElevation;
                c.angle = c.targetAngle;
                c.flipAngle = 0.0f;
                continue;
            }

            if (scatterDealActive_ && p.type != PileType::Foundation) {
                const float idxF = static_cast<float>(scatterCardIdx++);
                const float normH = std::clamp(idxF / 51.0f, 0.0f, 1.0f);
                if (scatterDealSec_ < kScatterDropDur) {
                    const float u = std::clamp(scatterDealSec_ / kScatterDropDur, 0.0f, 1.0f);
                    const float fall = u * u;
                    const float startZ = 210.0f + idxF * 0.85f;
                    const float impactZ = 0.25f + idxF * 0.35f;
                    c.x = scatterDropX_;
                    c.y = scatterDropY_;
                    c.elevation = startZ + (impactZ - startZ) * fall;
                    c.angle = 0.0f;
                    c.flipAngle = c.faceUp ? 3.1415926f : 0.0f;
                } else {
                    const float tS = std::clamp(scatterDealSec_ - kScatterDropDur, 0.0f, kScatterSkidDur);
                    const float denom = std::max(0.01f, 1.0f - std::exp(-kScatterDragK * kScatterSkidDur));
                    const float dispFrac = (1.0f - std::exp(-kScatterDragK * tS)) / denom;
                    // Strictly monotonic hop height & shared peak timing so higher zIndex cards
                    // never cross below lower cards during dispersion
                    const float hopH = 10.0f + normH * 44.0f;
                    constexpr float hopPeakT = 0.13f;
                    const float hopRatio = tS / hopPeakT;
                    const float hopEnv = hopRatio * std::exp(1.0f - hopRatio);

                    c.x = scatterDropX_ + (c.targetX - scatterDropX_) * dispFrac;
                    c.y = scatterDropY_ + (c.targetY - scatterDropY_) * dispFrac;
                    c.elevation = std::max(c.targetElevation, hopH * hopEnv);
                    c.angle = c.targetAngle * dispFrac;

                    if (c.faceUp) {
                        const float flipU = std::clamp(tS / (hopPeakT * 2.8f), 0.0f, 1.0f);
                        const float flipEase = flipU * flipU * (3.0f - 2.0f * flipU);
                        c.flipAngle = 3.1415926f * (1.0f - flipEase);
                    } else {
                        c.flipAngle = 0.0f;
                    }
                }
                continue;
            }

            if (c.heldForDeal) {
                continue;
            }

            if (c.animDelaySec > 0.0f) {
                c.animDelaySec -= clampedDt;
                if (c.heldForDeal) {
                continue;
            }

            if (c.animDelaySec > 0.0f) {
                    continue;
                }
                c.animDelaySec = 0.0f;
                if (c.dealSoundPending) {
                    c.dealSoundPending = false;
                    if (pendingDealCount_ < pendingDealPans_.size()) {
                        const float pan = (viewportW_ > 1.0f)
                            ? std::clamp(((c.x + cardW_ * 0.5f) / viewportW_) * 2.0f - 1.0f, -0.85f, 0.85f)
                            : 0.0f;
                        pendingDealPans_[pendingDealCount_++] = pan;
                    }
                }
            }

            const float posLerp = springLerp;
            const float elevLerp = springLerp;
            const float curFlipLerp = flipLerp;

            float dx = c.targetX - c.x;
            float dy = c.targetY - c.y;
            float dist = std::hypot(dx, dy);
            c.x += dx * posLerp;
            c.y += dy * posLerp;

            float flightLift = std::clamp(dist * 0.09f, 0.0f, 14.0f);
            float desiredElev = std::max(c.targetElevation, flightLift);
            c.elevation += (desiredElev - c.elevation) * elevLerp;

            // Aerodynamic flight banking proportional to horizontal motion + shortest-arc spring settling to resting angle
            const float flightBank = std::clamp(dx * 0.0016f, -0.065f, 0.065f);
            const float desiredAngle = (dist > 3.0f) ? (c.targetAngle + flightBank) : c.targetAngle;
            constexpr float kAnimPi = 3.14159265358979323846f;
            float angDiff = desiredAngle - c.angle;
            while (angDiff > kAnimPi) angDiff -= 2.0f * kAnimPi;
            while (angDiff < -kAnimPi) angDiff += 2.0f * kAnimPi;
            c.angle = desiredAngle - angDiff * (1.0f - posLerp);

            if (c.flipAngle > 0.001f) {
                c.flipAngle *= (1.0f - curFlipLerp);
                if (c.flipAngle < 0.01f) {
                    c.flipAngle = 0.0f;
                }
            }
        }
    }
}

void SolitaireBoard::finalizeScriptTurn(ScriptBoardContext& ctx, TurnTransaction& tx, bool recordUndo) {
    if (scriptEngine_.hasOnTurnEnd()) {
        // Refresh card target poses before on_turn_end so spatial checks like is_card_blocked()
        // see moved cards at their destination rather than their previous pile coordinates.
        updateCardTargets();
        scriptEngine_.invokeOnTurnEnd(ctx);
    }
    if (recordUndo && activeDef_.allowUndo && (!tx.ops.empty() || tx.hasWidgetSnapshot)) {
        if (tx.hasWidgetSnapshot) {
            tx.nextWidgetCards = blackboard_.widgetCards;
            tx.nextBadges = blackboard_.badges;
            tx.nextZoneHighlights = blackboard_.zoneHighlights;
        }
        txUndoStack_.push_back(std::move(tx));
        txRedoStack_.clear();
    }
    ++moveCount_;
    if (activeDef_.dynamicLayout && scriptEngine_.hasOnLayout()) {
        auto layoutCtx = makeScriptContext(nullptr);
        scriptEngine_.invokeOnLayout(layoutCtx, viewportW_, viewportH_);
        cardW_ = layoutCtx.cardW;
        cardH_ = layoutCtx.cardH;
    }
    updateCardTargets();
}

bool SolitaireBoard::executeDemoStep() {
    if (isInputLocked()) return false;
    if (!scriptEngine_.hasOnDemoStep()) return false;
    clearHint();
    TurnTransaction tx;
    auto ctx = makeScriptContext(&tx);
    if (!scriptEngine_.invokeOnDemoStep(ctx)) {
        return false;
    }
    finalizeScriptTurn(ctx, tx);
    return true;
}

bool SolitaireBoard::peekDemoStepTransaction(
    TurnTransaction& outTx,
    std::string& outRuleNote,
    std::string* outRuleConcept,
    std::string* outHighlights,
    std::string* outDemoAction
) const {
    if (!scriptEngine_.hasOnDemoStep()) return false;
    SolitaireBoard sim = *this;
    sim.blackboard_.setStr("AUTO_RULE_NOTE", "");
    sim.blackboard_.setStr("AUTO_RULE_CONCEPT", "");
    sim.blackboard_.setStr("AUTO_DEMO_HIGHLIGHTS", "");
    sim.blackboard_.setStr("AUTO_DEMO_ACTION", "");
    TurnTransaction tx;
    auto ctx = sim.makeScriptContext(&tx);
    ctx.isSolverSim = true;
    if (!sim.scriptEngine_.invokeOnDemoStep(ctx)) {
        return false;
    }
    outTx = std::move(tx);
    outRuleNote = sim.blackboard_.getStr("AUTO_RULE_NOTE", "");
    if (outRuleConcept) {
        *outRuleConcept = sim.blackboard_.getStr("AUTO_RULE_CONCEPT", "");
    }
    if (outHighlights) {
        *outHighlights = sim.blackboard_.getStr("AUTO_DEMO_HIGHLIGHTS", "");
    }
    if (outDemoAction) {
        *outDemoAction = sim.blackboard_.getStr("AUTO_DEMO_ACTION", "");
    }
    return true;
}

bool SolitaireBoard::drawFromStock() {
    if (isInputLocked()) return false;
    if (!solverSim_ && gameStatus() == GameStatus::Defeat) return false;
    if (scriptEngine_.hasOnStockClick()) {
        clearHint();
        TurnTransaction tx;
        auto ctx = makeScriptContext(&tx);
        if (!scriptEngine_.invokeOnStockClick(ctx)) {
            return false;
        }
        finalizeScriptTurn(ctx, tx);
        return true;
    }

    if (piles_.empty() || piles_[0].type != PileType::Stock) {
        return false;
    }
    clearHint();
    Pile& stock = piles_[0];

    if (isSpiderVariant(variant_)) {
        if (stock.cards.empty()) return false;
        // In standard Spider / Spiderette, no tableau column can be empty to deal from stock
        std::vector<size_t> tabIndices;
        for (size_t i = 0; i < piles_.size(); ++i) {
            if (piles_[i].type == PileType::Tableau) {
                if (piles_[i].cards.empty()) {
                    return false;
                }
                tabIndices.push_back(i);
            }
        }
        const size_t dealCount = std::min(tabIndices.size(), stock.cards.size());
        for (size_t col = 0; col < dealCount; ++col) {
            if (stock.cards.empty()) break;
            Card c = stock.cards.back();
            stock.cards.pop_back();
            c.faceUp = true;
            c.flipAngle = kPi;
            c.elevation = std::max(c.elevation, 6.0f);
            piles_[tabIndices[col]].cards.push_back(c);
        }
        MoveCommand cmd{};
        cmd.fromPile = 0;
        cmd.toPile = 0;
        cmd.cardCount = static_cast<uint8_t>(dealCount);
        cmd.spiderStockDeal = true;
        undoStack_.push_back(cmd);
        redoStack_.clear();
        ++moveCount_;
        collectCompletedSpiderRuns();
        updateCardTargets();
        return true;
    }

    if (isGolf()) {
        if (stock.cards.empty()) return false;
        Pile& found = piles_[1];
        Card c = stock.cards.back();
        stock.cards.pop_back();
        c.faceUp = true;
        c.flipAngle = kPi;
        c.elevation = std::max(c.elevation, 6.0f);
        found.cards.push_back(c);

        MoveCommand cmd{};
        cmd.fromPile = 0;
        cmd.toPile = 1;
        cmd.cardCount = 1;
        undoStack_.push_back(cmd);
        redoStack_.clear();
        ++moveCount_;
        updateCardTargets();
        return true;
    }

    if (piles_.size() < 2) {
        return false;
    }
    Pile& waste = piles_[1];

    if (!stock.cards.empty()) {
        const uint8_t drawCount = (variant_ == GameVariant::KlondikeDraw3)
            ? static_cast<uint8_t>(std::min<size_t>(3, stock.cards.size()))
            : 1u;
        for (uint8_t i = 0; i < drawCount; ++i) {
            Card c = stock.cards.back();
            stock.cards.pop_back();
            c.faceUp = true;
            c.flipAngle = kPi; // 2.5D turn-over animation
            c.elevation = 9.0f;
            waste.cards.push_back(c);
        }
        MoveCommand cmd{};
        cmd.fromPile = 0;
        cmd.toPile = 1;
        cmd.cardCount = drawCount;
        undoStack_.push_back(cmd);
        redoStack_.clear();
        ++moveCount_;
        updateCardTargets();
        return true;
    } else if (!waste.cards.empty()) {
        const uint8_t recycledCount = static_cast<uint8_t>(waste.cards.size());
        while (!waste.cards.empty()) {
            Card c = waste.cards.back();
            waste.cards.pop_back();
            c.faceUp = false;
            c.flipAngle = 0.0f;
            c.elevation = 6.0f;
            stock.cards.push_back(c);
        }
        MoveCommand cmd{};
        cmd.fromPile = 1;
        cmd.toPile = 0;
        cmd.cardCount = recycledCount;
        cmd.recycledWaste = true;
        undoStack_.push_back(cmd);
        redoStack_.clear();
        ++moveCount_;
        updateCardTargets();
        return true;
    }
    return false;
}

bool SolitaireBoard::isPyramidGame() const noexcept {
    return activeDef_.layout == "pyramid" || activeDef_.id == "pyramid" || activeDef_.id == "giza";
}

bool SolitaireBoard::isCardExposedInPyramid(size_t pileIdx) const noexcept {
    if (pileIdx < 3 || pileIdx > 30 || pileIdx >= piles_.size()) return false;
    if (piles_[pileIdx].cards.empty()) return false;
    const size_t k = pileIdx - 3;
    uint8_t r = 0;
    if (k >= 21) r = 6;
    else if (k >= 15) r = 5;
    else if (k >= 10) r = 4;
    else if (k >= 6) r = 3;
    else if (k >= 3) r = 2;
    else if (k >= 1) r = 1;
    else r = 0;

    if (r == 6) return true;

    const size_t child1 = 3 + k + r + 1;
    const size_t child2 = 3 + k + r + 2;
    if (child1 >= piles_.size() || child2 >= piles_.size()) return true;

    return piles_[child1].cards.empty() && piles_[child2].cards.empty();
}

bool SolitaireBoard::isCardPlayableInPyramid(size_t pileIdx) const noexcept {
    if (pileIdx >= piles_.size()) return false;
    if (piles_[pileIdx].cards.empty()) return false;
    if (pileIdx == 1) return true; // Top card of Waste
    if (pileIdx >= 3 && pileIdx <= 30) return isCardExposedInPyramid(pileIdx);
    if (pileIdx >= 31 && pileIdx <= 38) return true; // Top card of Giza reserve
    return false;
}

void SolitaireBoard::clearSelection() noexcept {
    if (selectedPileIdx_ >= 0 && static_cast<size_t>(selectedPileIdx_) < piles_.size()) {
        auto& sp = piles_[static_cast<size_t>(selectedPileIdx_)];
        if (!sp.cards.empty()) {
            sp.cards.back().targetElevation = 0.0f;
            sp.cards.back().enshadedGlow = false;
        }
    }
    selectedPileIdx_ = -1;
}

bool SolitaireBoard::executePyramidPair(uint8_t pileA, uint8_t pileB, uint8_t foundationPile) {
    if (pileA >= piles_.size() || pileB >= piles_.size() || foundationPile >= piles_.size()) return false;
    if (scriptEngine_.hasCanTarget() && scriptEngine_.hasOnTarget()) {
        if (piles_[pileA].cards.empty() || piles_[pileB].cards.empty()) return false;
        return executeCardTarget(pileA, piles_[pileA].cards.size() - 1, pileB, piles_[pileB].cards.size() - 1, true);
    }
    Pile& srcA = piles_[pileA];
    Pile& srcB = piles_[pileB];
    Pile& dst = piles_[foundationPile];
    if (srcA.cards.empty() || srcB.cards.empty()) return false;

    Card cA = srcA.cards.back();
    srcA.cards.pop_back();
    cA.elevation = 14.0f;
    cA.enshadedGlow = false;
    dst.cards.push_back(cA);

    Card cB = srcB.cards.back();
    srcB.cards.pop_back();
    cB.elevation = 14.0f;
    cB.enshadedGlow = false;
    dst.cards.push_back(cB);

    MoveCommand cmd{};
    cmd.fromPile = pileA;
    cmd.toPile = foundationPile;
    cmd.cardCount = 1;
    cmd.isPairMove = true;
    cmd.secondFromPile = pileB;
    cmd.scoreDelta = 100;
    undoStack_.push_back(cmd);
    redoStack_.clear();

    score_ += 100;
    ++moveCount_;
    updateCardTargets();
    return true;
}

bool SolitaireBoard::canMoveCards(uint8_t fromPileIdx, size_t startCardIdx, uint8_t toPileIdx) const {
    if (fromPileIdx >= piles_.size() || toPileIdx >= piles_.size() || fromPileIdx == toPileIdx) {
        return false;
    }
    const Pile& src = piles_[fromPileIdx];
    const Pile& dst = piles_[toPileIdx];
    if (startCardIdx >= src.cards.size()) {
        return false;
    }

    const Card& lead = src.cards[startCardIdx];
    if (scriptEngine_.hasCanPick() || scriptEngine_.hasCanDrop() || scriptEngine_.hasCanTarget()) {
        auto ctx = makeConstScriptContext();
        if (scriptEngine_.hasCanPick() && !scriptEngine_.invokeCanPick(ctx, fromPileIdx, startCardIdx)) {
            return false;
        }
        if (scriptEngine_.hasCanDrop()) {
            return scriptEngine_.invokeCanDrop(ctx, fromPileIdx, startCardIdx, toPileIdx);
        }
        if (scriptEngine_.hasCanTarget()) {
            return false;
        }
    }
    if (!lead.faceUp) {
        return false;
    }
    const size_t moveCount = src.cards.size() - startCardIdx;

    if (isPyramidGame()) {
        if (toPileIdx == 2) {
            if (moveCount != 1) return false;
            if (!isCardPlayableInPyramid(fromPileIdx)) return false;
            return lead.rank == Rank::King;
        }
        if (!isCardPlayableInPyramid(fromPileIdx) || !isCardPlayableInPyramid(toPileIdx)) return false;
        if (dst.cards.empty()) return false;
        const Card& top = dst.cards.back();
        return (static_cast<int>(lead.rank) + static_cast<int>(top.rank) == 13);
    }

    if (moveCount > 1 && src.type != PileType::Tableau) {
        return false;
    }

    if (isGolf()) {
        // In Golf, only top exposed card of a Tableau column can move to Foundation (Pile 1)
        if (src.type != PileType::Tableau || dst.type != PileType::Foundation || moveCount != 1) {
            return false;
        }
        if (startCardIdx != src.cards.size() - 1) {
            return false;
        }
        if (dst.cards.empty()) {
            return true;
        }
        const Card& top = dst.cards.back();
        // In classic Golf, Kings cannot be built upon
        if (top.rank == Rank::King) {
            return false;
        }
        const int movingRank = static_cast<int>(lead.rank);
        const int topRank = static_cast<int>(top.rank);
        return (movingRank == topRank + 1) || (movingRank == topRank - 1);
    }

    if (activeDef_.family == "Yukon" && activeDef_.stockDealMode == "none" && activeDef_.freecells == 0) {
        if (dst.type == PileType::Foundation) {
            if (moveCount != 1) return false;
            if (dst.cards.empty()) return lead.rank == Rank::Ace;
            const Card& top = dst.cards.back();
            return (lead.suit == top.suit) && (static_cast<int>(lead.rank) == static_cast<int>(top.rank) + 1);
        }
        if (dst.type == PileType::Tableau) {
            if (dst.cards.empty()) return lead.rank == Rank::King;
            const Card& top = dst.cards.back();
            if (!top.faceUp) return false;
            if (activeDef_.tableauBuild == "same_suit_updown") {
                const int d = static_cast<int>(lead.rank) - static_cast<int>(top.rank);
                return (lead.suit == top.suit) && (d == 1 || d == -1);
            }
            if (activeDef_.tableauBuild == "same_suit") {
                return (lead.suit == top.suit) && (static_cast<int>(top.rank) == static_cast<int>(lead.rank) + 1);
            }
            return (isRedSuit(lead.suit) != isRedSuit(top.suit)) && (static_cast<int>(top.rank) == static_cast<int>(lead.rank) + 1);
        }
        return false;
    }

    if (activeDef_.family == "FortyThieves") {
        if (moveCount != 1) return false;
        if (dst.type == PileType::Foundation) {
            if (dst.cards.empty()) return lead.rank == Rank::Ace;
            const Card& top = dst.cards.back();
            return (lead.suit == top.suit) && (static_cast<int>(lead.rank) == static_cast<int>(top.rank) + 1);
        }
        if (dst.type == PileType::Tableau) {
            if (dst.cards.empty()) return true;
            const Card& top = dst.cards.back();
            if (!top.faceUp) return false;
            return (lead.suit == top.suit) && (static_cast<int>(top.rank) == static_cast<int>(lead.rank) + 1);
        }
        return false;
    }

    if (isSpiderVariant(variant_)) {
        // In Spider, multi-card moves must be of the EXACT SAME SUIT and in descending rank sequence!
        if (moveCount > 1) {
            for (size_t i = startCardIdx; i + 1 < src.cards.size(); ++i) {
                const Card& upper = src.cards[i];
                const Card& lower = src.cards[i + 1];
                if (upper.suit != lower.suit || static_cast<int>(upper.rank) != static_cast<int>(lower.rank) + 1) {
                    return false;
                }
            }
        }
        // In Spider, destinations must be Tableau columns
        if (dst.type != PileType::Tableau) {
            return false;
        }
        if (dst.cards.empty()) {
            return true; // Any card or legal sequence can move to empty column
        }
        const Card& top = dst.cards.back();
        if (!top.faceUp) return false;
        // In Spider: can drop on any card of rank + 1, REGARDLESS OF SUIT!
        return static_cast<int>(top.rank) == static_cast<int>(lead.rank) + 1;
    }

    if (moveCount > 1) {
        for (size_t i = startCardIdx; i + 1 < src.cards.size(); ++i) {
            const Card& upper = src.cards[i];
            const Card& lower = src.cards[i + 1];
            if (activeDef_.tableauBuild == "same_suit") {
                if (upper.suit != lower.suit || static_cast<int>(upper.rank) != static_cast<int>(lower.rank) + 1) {
                    return false;
                }
            } else {
                if (isRedSuit(upper.suit) == isRedSuit(lower.suit) ||
                    static_cast<int>(upper.rank) != static_cast<int>(lower.rank) + 1) {
                    return false;
                }
            }
        }
    }

    if (dst.type == PileType::Foundation) {
        if (moveCount != 1) return false;
        if (dst.cards.empty()) {
            return lead.rank == Rank::Ace;
        }
        const Card& top = dst.cards.back();
        return (lead.suit == top.suit) &&
               (static_cast<int>(lead.rank) == static_cast<int>(top.rank) + 1);
    }

    if (dst.type == PileType::FreeCell) {
        return moveCount == 1 && dst.cards.empty();
    }

    if (dst.type == PileType::Tableau) {
        if (dst.cards.empty()) {
            if (variant_ == GameVariant::FreeCell || (activeDef_.freecells == 4 && activeDef_.tableaus == 8)) {
                return true;
            }
            return lead.rank == Rank::King;
        }
        const Card& top = dst.cards.back();
        if (!top.faceUp) return false;
        if (activeDef_.tableauBuild == "same_suit") {
            return (lead.suit == top.suit) && (static_cast<int>(top.rank) == static_cast<int>(lead.rank) + 1);
        }
        return (isRedSuit(lead.suit) != isRedSuit(top.suit)) &&
               (static_cast<int>(top.rank) == static_cast<int>(lead.rank) + 1);
    }

    return false;
}

bool SolitaireBoard::executeMove(uint8_t fromPileIdx, size_t startCardIdx, uint8_t toPileIdx, bool recordUndo) {
    if (isInputLocked()) return false;
    if (!solverSim_ && gameStatus() == GameStatus::Defeat) return false;
    if (hasScriptHooks() && (scriptEngine_.hasCanTarget() || scriptEngine_.hasCanDrop() || scriptEngine_.hasCanPick())) {
        if (fromPileIdx < piles_.size() && toPileIdx < piles_.size() && fromPileIdx != toPileIdx && !piles_[toPileIdx].cards.empty()) {
            const size_t dstTop = piles_[toPileIdx].cards.size() - 1;
            auto ctx = makeConstScriptContext();
            if (scriptEngine_.hasCanTarget() && scriptEngine_.invokeCanTarget(ctx, fromPileIdx, startCardIdx, toPileIdx, dstTop)) {
                return executeCardTarget(fromPileIdx, startCardIdx, toPileIdx, dstTop, recordUndo);
            }
        }
        if (scriptEngine_.hasCanTarget() && !scriptEngine_.hasCanDrop()) {
            return false;
        }
        if (!canMoveCards(fromPileIdx, startCardIdx, toPileIdx)) {
            return false;
        }
        clearHint();
        TurnTransaction tx;
        auto ctx = makeScriptContext(&tx);
        if (scriptEngine_.hasOnDrop()) {
            if (!scriptEngine_.invokeOnDrop(ctx, fromPileIdx, startCardIdx, toPileIdx)) {
                ScriptRuleEngine::revertTransaction(ctx, tx);
                return false;
            }
        } else {
            BoardOp op{};
            op.type = BoardOpType::MoveCards;
            op.fromPile = fromPileIdx;
            op.toPile = toPileIdx;
            op.cardIdx = static_cast<uint32_t>(startCardIdx);
            op.count = static_cast<uint32_t>(piles_[fromPileIdx].cards.size() - startCardIdx);
            if (ScriptRuleEngine::applyOp(ctx, op)) {
                tx.ops.push_back(std::move(op));
            }
        }
        finalizeScriptTurn(ctx, tx, recordUndo);
        return true;
    }

    if (!canMoveCards(fromPileIdx, startCardIdx, toPileIdx)) {
        return false;
    }
    clearHint();

    if (isPyramidGame()) {
        if (toPileIdx == 2) {
            Pile& src = piles_[fromPileIdx];
            Pile& dst = piles_[2];
            Card c = src.cards.back();
            src.cards.pop_back();
            c.elevation = 14.0f;
            c.enshadedGlow = false;
            dst.cards.push_back(c);

            MoveCommand cmd{};
            cmd.fromPile = fromPileIdx;
            cmd.toPile = 2;
            cmd.cardCount = 1;
            cmd.scoreDelta = 100;
            if (recordUndo) {
                undoStack_.push_back(cmd);
                redoStack_.clear();
            }
            score_ += 100;
            ++moveCount_;
            clearSelection();
            updateCardTargets();
            return true;
        } else {
            clearSelection();
            return executePyramidPair(fromPileIdx, toPileIdx, 2);
        }
    }

    Pile& src = piles_[fromPileIdx];
    Pile& dst = piles_[toPileIdx];
    const uint8_t count = static_cast<uint8_t>(src.cards.size() - startCardIdx);

    for (size_t i = startCardIdx; i < src.cards.size(); ++i) {
        Card c = src.cards[i];
        c.elevation = std::max(c.elevation, 11.0f);
        dst.cards.push_back(c);
    }
    src.cards.erase(src.cards.begin() + static_cast<std::ptrdiff_t>(startCardIdx), src.cards.end());

    bool flippedTop = false;
    if (src.type == PileType::Tableau && !src.cards.empty() && !src.cards.back().faceUp) {
        src.cards.back().faceUp = true;
        src.cards.back().flipAngle = kPi; // 2.5D card flip animation
        flippedTop = true;
    }

    int32_t scoreDelta = 0;
    if (dst.type == PileType::Foundation) scoreDelta += 10;
    if (src.type == PileType::Waste && dst.type == PileType::Tableau) scoreDelta += 5;
    if (flippedTop) scoreDelta += 5;
    score_ += scoreDelta;
    ++moveCount_;

    if (recordUndo) {
        MoveCommand cmd{};
        cmd.fromPile = fromPileIdx;
        cmd.toPile = toPileIdx;
        cmd.cardCount = count;
        cmd.flippedSourceTop = flippedTop;
        cmd.scoreDelta = scoreDelta;
        undoStack_.push_back(cmd);
        redoStack_.clear();
    }

    if (isSpiderVariant(variant_)) {
        collectCompletedSpiderRuns();
    }

    updateCardTargets();
    return true;
}

bool SolitaireBoard::collectCompletedSpiderRuns() {
    if (!isSpiderVariant(variant_)) return false;
    bool collectedAny = false;
    for (size_t tIdx = 0; tIdx < piles_.size(); ++tIdx) {
        if (piles_[tIdx].type != PileType::Tableau) continue;
        Pile& tab = piles_[tIdx];
        if (tab.cards.size() < 13) continue;
        const size_t n = tab.cards.size();
        if (!tab.cards.back().faceUp || tab.cards.back().rank != Rank::Ace) continue;
        const Suit leadSuit = tab.cards.back().suit;

        bool isRun = true;
        for (size_t i = 0; i < 13; ++i) {
            const Card& c = tab.cards[n - 1 - i];
            if (!c.faceUp || c.suit != leadSuit || static_cast<int>(c.rank) != static_cast<int>(i + 1)) {
                isRun = false;
                break;
            }
        }
        if (!isRun) continue;

        // Find empty foundation
        int foundIdx = -1;
        for (size_t f = 0; f < piles_.size(); ++f) {
            if (piles_[f].type == PileType::Foundation && piles_[f].cards.empty()) {
                foundIdx = static_cast<int>(f);
                break;
            }
        }
        if (foundIdx < 0) continue;

        Pile& found = piles_[static_cast<size_t>(foundIdx)];
        for (size_t k = 0; k < 13; ++k) {
            Card c = tab.cards[n - 13 + k];
            c.elevation = 0.0f;
            c.animDelaySec = 0.22f + static_cast<float>(k) * 0.052f;
            c.dealSoundPending = true;
            found.cards.push_back(c);
        }
        tab.cards.erase(tab.cards.begin() + static_cast<std::ptrdiff_t>(n - 13), tab.cards.end());

        if (!tab.cards.empty() && !tab.cards.back().faceUp) {
            tab.cards.back().faceUp = true;
            tab.cards.back().flipAngle = kPi;
            tab.cards.back().animDelaySec = 0.28f;
        }
        score_ += 100;
        collectedAny = true;
    }
    if (collectedAny) {
        updateCardTargets();
    }
    return collectedAny;
}

bool SolitaireBoard::hasPendingFoundationSweep() const noexcept {
    for (const auto& p : piles_) {
        if (p.type != PileType::Foundation) continue;
        for (const auto& c : p.cards) {
            if (c.animDelaySec > 0.0f) return true;
        }
    }
    return false;
}

bool SolitaireBoard::executeCardTarget(uint8_t fromPileIdx, size_t fromCardIdx, uint8_t toPileIdx, size_t toCardIdx, bool recordUndo) {
    if (isInputLocked()) return false;
    if (!solverSim_ && gameStatus() == GameStatus::Defeat) return false;
    if (!scriptEngine_.hasOnTarget()) return false;
    auto constCtx = makeConstScriptContext();
    if (scriptEngine_.hasCanTarget() && !scriptEngine_.invokeCanTarget(constCtx, fromPileIdx, fromCardIdx, toPileIdx, toCardIdx)) {
        return false;
    }
    clearHint();
    TurnTransaction tx;
    auto ctx = makeScriptContext(&tx);
    if (!scriptEngine_.invokeOnTarget(ctx, fromPileIdx, fromCardIdx, toPileIdx, toCardIdx)) {
        return false;
    }
    finalizeScriptTurn(ctx, tx, recordUndo);
    return true;
}

bool SolitaireBoard::smartMove(uint8_t fromPileIdx, size_t startCardIdx) {
    if (isInputLocked()) return false;
    if (!solverSim_ && gameStatus() == GameStatus::Defeat) return false;
    if (fromPileIdx >= piles_.size()) return false;
    const Pile& src = piles_[fromPileIdx];
    if (startCardIdx >= src.cards.size()) return false;

    if (scriptEngine_.hasOnCardClick()) {
        clearHint();
        TurnTransaction tx;
        auto ctx = makeScriptContext(&tx);
        if (scriptEngine_.invokeOnCardClick(ctx, fromPileIdx, startCardIdx)) {
            finalizeScriptTurn(ctx, tx);
            return true;
        }
        if (activeDef_.mechanic == "clearing" || solverSim_) {
            return false;
        }
    }

    // Unified weighted destination scorer for single-click smartMove:
    // Ranks every legal destination so cards automatically choose the optimal target
    // (e.g. Foundations first, longest same-suit or alternating-color run on Tableau,
    // empty Tableau, FreeCell), breaking equal-weight ties randomly during live play.
    auto scoreSmartDest = [&](uint8_t dstIdx) -> int {
        const Pile& dst = piles_[dstIdx];
        const Card& lead = src.cards[startCardIdx];
        const size_t moveCount = src.cards.size() - startCardIdx;

        if (dst.type == PileType::Foundation) {
            if (moveCount != 1) return -1;
            int score = 10000;
            if (lead.rank == Rank::Ace && (dst.index % 4) == static_cast<uint8_t>(lead.suit)) {
                score += 500;
            } else if (!dst.cards.empty()) {
                score += 200;
            }
            return score;
        }

        if (dst.type == PileType::Tableau) {
            if (dst.cards.empty()) {
                return 2000;
            }
            int score = 5000;
            const Card& top = dst.cards.back();
            if (top.faceUp) {
                // Measure contiguous descending same-suit, alternating-color, and rank-only runs at top of dst
                int sameSuitRun = 1;
                for (size_t k = dst.cards.size() - 1; k > 0; --k) {
                    const Card& cur = dst.cards[k];
                    const Card& prev = dst.cards[k - 1];
                    if (!prev.faceUp || prev.suit != cur.suit ||
                        static_cast<int>(prev.rank) != static_cast<int>(cur.rank) + 1) {
                        break;
                    }
                    ++sameSuitRun;
                }

                int altColorRun = 1;
                for (size_t k = dst.cards.size() - 1; k > 0; --k) {
                    const Card& cur = dst.cards[k];
                    const Card& prev = dst.cards[k - 1];
                    if (!prev.faceUp || isRedSuit(prev.suit) == isRedSuit(cur.suit) ||
                        static_cast<int>(prev.rank) != static_cast<int>(cur.rank) + 1) {
                        break;
                    }
                    ++altColorRun;
                }

                int anyRankRun = 1;
                for (size_t k = dst.cards.size() - 1; k > 0; --k) {
                    const Card& cur = dst.cards[k];
                    const Card& prev = dst.cards[k - 1];
                    if (!prev.faceUp || static_cast<int>(prev.rank) != static_cast<int>(cur.rank) + 1) {
                        break;
                    }
                    ++anyRankRun;
                }

                const bool suitPreference = isSpiderVariant(variant_) ||
                                            activeDef_.family == "Spider" ||
                                            activeDef_.tableauBuild == "any_suit" ||
                                            activeDef_.tableauBuild == "same_suit";

                if (top.suit == lead.suit) {
                    score += 2000 + sameSuitRun * 120;
                    if (sameSuitRun + static_cast<int>(moveCount) == 13) {
                        score += 1000; // Completing a full King-to-Ace suited run
                    }
                } else if (suitPreference) {
                    // Off-suit build in Spider/same-suit games: prefer longer rank runs,
                    // but avoid burying an existing multi-card same-suit run when a standalone card exists.
                    score += anyRankRun * 40 - (sameSuitRun > 1 ? sameSuitRun * 30 : 0);
                } else {
                    // Alternating-color games (Klondike, FreeCell, Yukon, etc.): prefer longer established runs
                    score += altColorRun * 80;
                }
            }
            return score;
        }

        if (dst.type == PileType::FreeCell) {
            if (src.type == PileType::FreeCell) return -1;
            return 1000;
        }

        return 500;
    };

    auto pickBestCandidate = [&](const std::vector<uint8_t>& bestDests) -> uint8_t {
        if (bestDests.size() <= 1 || solverSim_) {
            return bestDests.front();
        }
        static thread_local uint64_t rngState = 0x9E3779B97F4A7C15ULL;
        rngState ^= static_cast<uint64_t>(seed_) + (static_cast<uint64_t>(moveCount_) << 16) + 0x517CC1B727220A95ULL;
        rngState ^= rngState >> 12;
        rngState ^= rngState << 25;
        rngState ^= rngState >> 27;
        const size_t idx = static_cast<size_t>((rngState * 0x2545F4914F6CDD1DULL) % bestDests.size());
        return bestDests[idx];
    };

    if (hasScriptHooks() && (scriptEngine_.hasCanDrop() || scriptEngine_.hasCanTarget())) {
        int bestScore = -1;
        std::vector<uint8_t> bestDests;
        for (uint8_t dst = 0; dst < piles_.size(); ++dst) {
            if (dst == fromPileIdx) continue;
            const int sc = scoreSmartDest(dst);
            if (sc < 0 || sc < bestScore) continue;

            bool legal = canMoveCards(fromPileIdx, startCardIdx, dst);
            if (!legal && scriptEngine_.hasCanTarget() && !piles_[dst].cards.empty()) {
                auto constCtx = makeConstScriptContext();
                legal = scriptEngine_.invokeCanTarget(constCtx, fromPileIdx, startCardIdx, dst, piles_[dst].cards.size() - 1);
            }
            if (!legal) continue;

            if (sc > bestScore) {
                bestScore = sc;
                bestDests.clear();
                bestDests.push_back(dst);
            } else if (sc == bestScore) {
                bestDests.push_back(dst);
            }
        }
        if (!bestDests.empty()) {
            const uint8_t chosen = pickBestCandidate(bestDests);
            if (executeMove(fromPileIdx, startCardIdx, chosen)) {
                return true;
            }
            // Fallback in case a custom script hook rejected the chosen candidate
            for (uint8_t dst : bestDests) {
                if (dst != chosen && executeMove(fromPileIdx, startCardIdx, dst)) {
                    return true;
                }
            }
        }
        return false;
    }

    if (isPyramidGame()) {
        if (!isCardPlayableInPyramid(fromPileIdx)) return false;
        const Card& card = src.cards.back();

        if (card.rank == Rank::King) {
            clearSelection();
            return executeMove(fromPileIdx, src.cards.size() - 1, 2);
        }

        if (selectedPileIdx_ >= 0 && static_cast<size_t>(selectedPileIdx_) < piles_.size()) {
            if (selectedPileIdx_ == static_cast<int>(fromPileIdx)) {
                clearSelection();
                updateCardTargets();
                return true;
            }
            Pile& selPile = piles_[static_cast<size_t>(selectedPileIdx_)];
            if (!selPile.cards.empty() && isCardPlayableInPyramid(static_cast<size_t>(selectedPileIdx_))) {
                const int rankA = static_cast<int>(selPile.cards.back().rank);
                const int rankB = static_cast<int>(card.rank);
                if (rankA + rankB == 13) {
                    const uint8_t pA = static_cast<uint8_t>(selectedPileIdx_);
                    clearSelection();
                    return executePyramidPair(pA, fromPileIdx, 2);
                }
            }
            clearSelection();
            selectedPileIdx_ = static_cast<int>(fromPileIdx);
            updateCardTargets();
            return true;
        }

        if (fromPileIdx != 1 && piles_.size() > 1 && !piles_[1].cards.empty()) {
            const int rankW = static_cast<int>(piles_[1].cards.back().rank);
            if (rankW + static_cast<int>(card.rank) == 13) {
                clearSelection();
                return executePyramidPair(1, fromPileIdx, 2);
            }
        }

        selectedPileIdx_ = static_cast<int>(fromPileIdx);
        updateCardTargets();
        return true;
    }

    if (isGolf()) {
        if (src.type != PileType::Tableau || startCardIdx + 1 != src.cards.size()) return false;
        if (canMoveCards(fromPileIdx, startCardIdx, 1)) {
            return executeMove(fromPileIdx, startCardIdx, 1);
        }
        return false;
    }

    if (isSpiderVariant(variant_)) {
        const size_t moveCount = src.cards.size() - startCardIdx;
        const Card& lead = src.cards[startCardIdx];
        if (!lead.faceUp) return false;
        if (moveCount > 1) {
            for (size_t i = startCardIdx; i + 1 < src.cards.size(); ++i) {
                if (src.cards[i].suit != src.cards[i + 1].suit ||
                    static_cast<int>(src.cards[i].rank) != static_cast<int>(src.cards[i + 1].rank) + 1) {
                    return false;
                }
            }
        }
        int bestScore = -1;
        std::vector<uint8_t> bestDests;
        for (uint8_t dst = 0; dst < piles_.size(); ++dst) {
            if (piles_[dst].type != PileType::Tableau || dst == fromPileIdx) continue;
            const int sc = scoreSmartDest(dst);
            if (sc < 0 || sc < bestScore) continue;
            if (!canMoveCards(fromPileIdx, startCardIdx, dst)) continue;
            if (sc > bestScore) {
                bestScore = sc;
                bestDests.clear();
                bestDests.push_back(dst);
            } else if (sc == bestScore) {
                bestDests.push_back(dst);
            }
        }
        if (!bestDests.empty()) {
            return executeMove(fromPileIdx, startCardIdx, pickBestCandidate(bestDests));
        }
        return false;
    }

    // Native games (Klondike, FreeCell, etc.): unified weighted destination selection
    {
        int bestScore = -1;
        std::vector<uint8_t> bestDests;
        for (uint8_t dst = 0; dst < piles_.size(); ++dst) {
            if (dst == fromPileIdx) continue;
            const int sc = scoreSmartDest(dst);
            if (sc < 0 || sc < bestScore) continue;
            if (!canMoveCards(fromPileIdx, startCardIdx, dst)) continue;
            if (sc > bestScore) {
                bestScore = sc;
                bestDests.clear();
                bestDests.push_back(dst);
            } else if (sc == bestScore) {
                bestDests.push_back(dst);
            }
        }
        if (!bestDests.empty()) {
            return executeMove(fromPileIdx, startCardIdx, pickBestCandidate(bestDests));
        }
    }

    return false;
}

bool SolitaireBoard::findSmartMoveDest(uint8_t fromPileIdx, size_t startCardIdx, uint8_t& outToPile) const {
    if (isInputLocked()) return false;
    if (!solverSim_ && gameStatus() == GameStatus::Defeat) return false;
    if (fromPileIdx >= piles_.size()) return false;
    const Pile& src = piles_[fromPileIdx];
    if (startCardIdx >= src.cards.size()) return false;
    if (scriptEngine_.hasOnCardClick()) {
        // Custom on_card_click scripts mutate state directly via click hook
        return false;
    }

    auto scoreSmartDest = [&](uint8_t dstIdx) -> int {
        const Pile& dst = piles_[dstIdx];
        const Card& lead = src.cards[startCardIdx];
        const size_t moveCount = src.cards.size() - startCardIdx;

        if (dst.type == PileType::Foundation) {
            if (moveCount != 1) return -1;
            int score = 10000;
            if (lead.rank == Rank::Ace && (dst.index % 4) == static_cast<uint8_t>(lead.suit)) {
                score += 500;
            } else if (!dst.cards.empty()) {
                score += 200;
            }
            return score;
        }

        if (dst.type == PileType::Tableau) {
            if (dst.cards.empty()) {
                return 2000;
            }
            int score = 5000;
            const Card& top = dst.cards.back();
            if (top.faceUp) {
                int sameSuitRun = 1;
                for (size_t k = dst.cards.size() - 1; k > 0; --k) {
                    const Card& cur = dst.cards[k];
                    const Card& prev = dst.cards[k - 1];
                    if (!prev.faceUp || prev.suit != cur.suit ||
                        static_cast<int>(prev.rank) != static_cast<int>(cur.rank) + 1) {
                        break;
                    }
                    ++sameSuitRun;
                }

                int altColorRun = 1;
                for (size_t k = dst.cards.size() - 1; k > 0; --k) {
                    const Card& cur = dst.cards[k];
                    const Card& prev = dst.cards[k - 1];
                    if (!prev.faceUp || isRedSuit(prev.suit) == isRedSuit(cur.suit) ||
                        static_cast<int>(prev.rank) != static_cast<int>(cur.rank) + 1) {
                        break;
                    }
                    ++altColorRun;
                }

                int anyRankRun = 1;
                for (size_t k = dst.cards.size() - 1; k > 0; --k) {
                    const Card& cur = dst.cards[k];
                    const Card& prev = dst.cards[k - 1];
                    if (!prev.faceUp || static_cast<int>(prev.rank) != static_cast<int>(cur.rank) + 1) {
                        break;
                    }
                    ++anyRankRun;
                }

                const bool suitPreference = isSpiderVariant(variant_) ||
                                            activeDef_.family == "Spider" ||
                                            activeDef_.tableauBuild == "any_suit" ||
                                            activeDef_.tableauBuild == "same_suit";

                if (top.suit == lead.suit) {
                    score += 2000 + sameSuitRun * 120;
                    if (sameSuitRun + static_cast<int>(moveCount) == 13) {
                        score += 1000;
                    }
                } else if (suitPreference) {
                    score += anyRankRun * 40 - (sameSuitRun > 1 ? sameSuitRun * 30 : 0);
                } else {
                    score += altColorRun * 80;
                }
            }
            return score;
        }

        if (dst.type == PileType::FreeCell) {
            if (src.type == PileType::FreeCell) return -1;
            return 1000;
        }

        return 500;
    };

    if (hasScriptHooks() && (scriptEngine_.hasCanDrop() || scriptEngine_.hasCanTarget())) {
        int bestScore = -1;
        uint8_t bestDst = 0;
        for (uint8_t dst = 0; dst < piles_.size(); ++dst) {
            if (dst == fromPileIdx) continue;
            const int sc = scoreSmartDest(dst);
            if (sc < 0 || sc <= bestScore) continue;
            if (!canMoveCards(fromPileIdx, startCardIdx, dst)) continue;
            bestScore = sc;
            bestDst = dst;
        }
        if (bestScore >= 0) {
            outToPile = bestDst;
            return true;
        }
        return false;
    }

    if (isPyramidGame()) {
        if (!isCardPlayableInPyramid(fromPileIdx)) return false;
        if (src.cards.back().rank == Rank::King && piles_.size() > 2) {
            outToPile = 2;
            return true;
        }
        return false;
    }

    if (isGolf()) {
        if (src.type != PileType::Tableau || startCardIdx + 1 != src.cards.size()) return false;
        if (canMoveCards(fromPileIdx, startCardIdx, 1)) {
            outToPile = 1;
            return true;
        }
        return false;
    }

    if (isSpiderVariant(variant_)) {
        const size_t moveCount = src.cards.size() - startCardIdx;
        const Card& lead = src.cards[startCardIdx];
        if (!lead.faceUp) return false;
        if (moveCount > 1) {
            for (size_t i = startCardIdx; i + 1 < src.cards.size(); ++i) {
                if (src.cards[i].suit != src.cards[i + 1].suit ||
                    static_cast<int>(src.cards[i].rank) != static_cast<int>(src.cards[i + 1].rank) + 1) {
                    return false;
                }
            }
        }
        int bestScore = -1;
        uint8_t bestDst = 0;
        for (uint8_t dst = 0; dst < piles_.size(); ++dst) {
            if (piles_[dst].type != PileType::Tableau || dst == fromPileIdx) continue;
            const int sc = scoreSmartDest(dst);
            if (sc < 0 || sc <= bestScore) continue;
            if (!canMoveCards(fromPileIdx, startCardIdx, dst)) continue;
            bestScore = sc;
            bestDst = dst;
        }
        if (bestScore >= 0) {
            outToPile = bestDst;
            return true;
        }
        return false;
    }

    {
        int bestScore = -1;
        uint8_t bestDst = 0;
        for (uint8_t dst = 0; dst < piles_.size(); ++dst) {
            if (dst == fromPileIdx) continue;
            const int sc = scoreSmartDest(dst);
            if (sc < 0 || sc <= bestScore) continue;
            if (!canMoveCards(fromPileIdx, startCardIdx, dst)) continue;
            bestScore = sc;
            bestDst = dst;
        }
        if (bestScore >= 0) {
            outToPile = bestDst;
            return true;
        }
    }

    return false;
}

bool SolitaireBoard::isEndgameTriviallyWinnable() const noexcept {
    if (isVictory()) return false;
    if (isGolf() || isSpider() || isPyramidGame()) return false;
    if (activeDef_.foundationMode == "completed_run" ||
        activeDef_.foundationMode == "modular_steps" ||
        activeDef_.foundationMode == "hub_and_corners") {
        return false;
    }

    bool hasFoundation = false;
    bool hasRemainingCard = false;

    for (size_t pi = 0; pi < piles_.size(); ++pi) {
        const auto& p = piles_[pi];
        if (p.type == PileType::Foundation) {
            hasFoundation = true;
        } else if (p.type == PileType::Stock) {
            if (!p.cards.empty()) return false;
        } else if (p.type == PileType::Waste) {
            if (p.cards.size() > 1) return false;
            if (!p.cards.empty()) {
                if (!p.cards[0].faceUp) return false;
                hasRemainingCard = true;
            }
        } else if (p.type == PileType::Tableau) {
            for (size_t i = 0; i < p.cards.size(); ++i) {
                if (!p.cards[i].faceUp) return false;
                if (isCardBlocked(pi, i)) return false;
                if (i > 0 && static_cast<int>(p.cards[i].rank) > static_cast<int>(p.cards[i - 1].rank)) {
                    return false;
                }
                hasRemainingCard = true;
            }
        } else if (p.type == PileType::FreeCell) {
            if (p.cards.size() > 1) return false;
            for (const auto& c : p.cards) {
                if (!c.faceUp) return false;
                hasRemainingCard = true;
            }
        }
    }

    return hasFoundation && hasRemainingCard;
}

bool SolitaireBoard::findNextAutoMove(AutoMoveCandidate& outMove) const {
    outMove = AutoMoveCandidate{};
    if (isVictory() || (!solverSim_ && gameStatus() == GameStatus::Defeat)) {
        return false;
    }
    if (activeDef_.mechanic == "sandbox" ||
        activeDef_.mechanic == "rpg" ||
        activeDef_.mechanic == "grid_scoring") {
        return false;
    }

    // 1. Spider / completed-run games: auto-collect completed K->A same-suit runs
    if (isSpider() || activeDef_.foundationMode == "completed_run") {
        bool hasEmptyFoundation = false;
        for (const auto& p : piles_) {
            if (p.type == PileType::Foundation && p.cards.empty()) {
                hasEmptyFoundation = true;
                break;
            }
        }
        if (hasEmptyFoundation) {
            for (size_t pi = 0; pi < piles_.size(); ++pi) {
                const auto& tab = piles_[pi];
                if (tab.type != PileType::Tableau || tab.cards.size() < 13) continue;
                const size_t n = tab.cards.size();
                const Suit s = tab.cards[n - 1].suit;
                bool runOk = true;
                for (size_t k = 0; k < 13; ++k) {
                    const Card& c = tab.cards[n - 13 + k];
                    if (!c.faceUp || c.suit != s || static_cast<int>(c.rank) != static_cast<int>(13 - k)) {
                        runOk = false;
                        break;
                    }
                }
                if (runOk) {
                    outMove.kind = AutoMoveCandidate::Kind::SpiderCollect;
                    outMove.fromPile = static_cast<uint8_t>(pi);
                    outMove.cardIdx = n - 13;
                    return true;
                }
            }
        }
        return false;
    }

    // 2. Pyramid games: auto-remove exposed solo Kings to the discard/foundation pile
    if (isPyramidGame()) {
        if (piles_.size() > 2) {
            for (size_t s = 0; s < piles_.size(); ++s) {
                if (s == 0 || s == 2) continue; // skip Stock and Discard
                const auto& src = piles_[s];
                if (src.cards.empty() || !src.cards.back().faceUp) continue;
                if (!isCardPlayableInPyramid(s)) continue;
                if (src.cards.back().rank == Rank::King) {
                    outMove.kind = AutoMoveCandidate::Kind::MoveCards;
                    outMove.fromPile = static_cast<uint8_t>(s);
                    outMove.cardIdx = src.cards.size() - 1;
                    outMove.toPile = 2;
                    return true;
                }
            }
        }
        return false;
    }

    // 3. Clearing games without foundations (Golf, TriPeaks, Black Hole, etc.):
    //    When Stock is empty and there is a single unambiguous forced move to Waste, auto-clear it.
    if (isGolf() || (activeDef_.mechanic == "clearing" && activeDef_.foundations == 0)) {
        bool stockHasCards = false;
        int wastePileIdx = -1;
        for (size_t pi = 0; pi < piles_.size(); ++pi) {
            if (piles_[pi].type == PileType::Stock && !piles_[pi].cards.empty()) {
                stockHasCards = true;
            } else if (piles_[pi].type == PileType::Waste && wastePileIdx < 0) {
                wastePileIdx = static_cast<int>(pi);
            }
        }
        if (stockHasCards || wastePileIdx < 0) {
            return false;
        }
        int matchCount = 0;
        uint8_t singleFrom = 0;
        size_t singleCardIdx = 0;
        for (size_t s = 0; s < piles_.size(); ++s) {
            const auto& src = piles_[s];
            if (src.type != PileType::Tableau || src.cards.empty()) continue;
            const size_t topIdx = src.cards.size() - 1;
            if (!src.cards[topIdx].faceUp || isCardBlocked(s, topIdx)) continue;
            if (canMoveCards(static_cast<uint8_t>(s), topIdx, static_cast<uint8_t>(wastePileIdx))) {
                ++matchCount;
                singleFrom = static_cast<uint8_t>(s);
                singleCardIdx = topIdx;
                if (matchCount > 1) break;
            }
        }
        if (matchCount == 1) {
            outMove.kind = AutoMoveCandidate::Kind::MoveCards;
            outMove.fromPile = singleFrom;
            outMove.cardIdx = singleCardIdx;
            outMove.toPile = static_cast<uint8_t>(wastePileIdx);
            return true;
        }
        return false;
    }

    // 4. Foundation games: continuous safe auto-foundation (HW3-style) + full endgame cascade
    size_t totalFoundations = 0;
    size_t redFoundNonEmpty = 0;
    size_t blackFoundNonEmpty = 0;
    int minRedRank = 999;
    int minBlackRank = 999;
    int minRedSize = 999;
    int minBlackSize = 999;

    for (const auto& p : piles_) {
        if (p.type != PileType::Foundation) continue;
        ++totalFoundations;
        if (p.cards.empty()) continue;
        const Card& top = p.cards.back();
        const int r = static_cast<int>(top.rank);
        const int sz = static_cast<int>(p.cards.size());
        if (isRedSuit(top.suit)) {
            ++redFoundNonEmpty;
            minRedRank = std::min(minRedRank, r);
            minRedSize = std::min(minRedSize, sz);
        } else {
            ++blackFoundNonEmpty;
            minBlackRank = std::min(minBlackRank, r);
            minBlackSize = std::min(minBlackSize, sz);
        }
    }

    if (totalFoundations == 0) {
        return false;
    }

    const size_t expectedPerColor = std::max<size_t>(1, totalFoundations / 2);
    if (redFoundNonEmpty < expectedPerColor) {
        minRedRank = 0;
        minRedSize = 0;
    }
    if (blackFoundNonEmpty < expectedPerColor) {
        minBlackRank = 0;
        minBlackSize = 0;
    }

    const bool endgameSweep = isEndgameTriviallyWinnable();
    const bool isCanfieldWrap = (activeDef_.foundationMode == "canfield_wrap");
    const bool isSpecialFoundation =
        (activeDef_.foundationMode == "modular_steps" ||
         activeDef_.foundationMode == "hub_and_corners");
    const bool noTableauBuild = (activeDef_.tableauBuild == "none" && !isSpecialFoundation);
    const bool sameSuitTableau = (activeDef_.tableauBuild == "same_suit");
    const bool anySuitTableau = (activeDef_.tableauBuild == "any_suit");

    auto isSafeForFoundation = [&](const Card& card, const Pile& dstFound) -> bool {
        if (endgameSweep) return true;
        if (isSpecialFoundation) return false;
        if (noTableauBuild) return true;

        if (isCanfieldWrap) {
            // Base rank (into empty foundation) and base+1 are always safe
            if (dstFound.cards.size() <= 1) return true;
            const int nextSize = static_cast<int>(dstFound.cards.size()) + 1;
            const int oppMinSz = isRedSuit(card.suit) ? minBlackSize : minRedSize;
            return oppMinSz >= nextSize - 1;
        }

        // Guard against descending foundations (e.g. Bisley K->A slots) during mid-game
        if (!dstFound.cards.empty() &&
            static_cast<int>(card.rank) < static_cast<int>(dstFound.cards.back().rank)) {
            return false;
        }

        // Standard Ace-up foundation safety (Hardwood Solitaire 3 / FreeCell rule):
        // - Aces are ALWAYS auto-moved to foundation
        // - 2s are ALWAYS auto-moved (they can only ever hold an Ace on tableau)
        // - Higher ranks auto-move once no lower card still needs them on tableau
        const int rankVal = static_cast<int>(card.rank);
        if (rankVal <= 2) return true;

        if (sameSuitTableau && activeDef_.decks == 1) {
            // In single-deck same-suit tableau, if rank R legally fits its suit foundation,
            // then (R-1) of the same suit is already home on that foundation.
            return true;
        }
        if (anySuitTableau) {
            const int minAllRank = std::min(minRedRank, minBlackRank);
            return minAllRank >= rankVal - 1;
        }

        // Default / alternating-color tableau: safe once both opposite-color (rank - 1) are home
        const int oppMin = isRedSuit(card.suit) ? minBlackRank : minRedRank;
        return oppMin >= rankVal - 1;
    };

    bool found = false;
    int bestRank = 999;
    uint8_t bestFrom = 0;
    size_t bestCardIdx = 0;
    uint8_t bestTo = 0;

    for (size_t s = 0; s < piles_.size(); ++s) {
        const Pile& src = piles_[s];
        if (src.type == PileType::Foundation || src.type == PileType::Stock || src.cards.empty()) {
            continue;
        }
        const size_t topIdx = src.cards.size() - 1;
        const Card& lead = src.cards[topIdx];
        if (!lead.faceUp || isCardBlocked(s, topIdx)) {
            continue;
        }

        const int rankVal = static_cast<int>(lead.rank);
        if (found && rankVal >= bestRank) {
            continue;
        }

        // Prefer matching suit slot for Aces first
        if (lead.rank == Rank::Ace) {
            for (size_t d = 0; d < piles_.size(); ++d) {
                if (piles_[d].type == PileType::Foundation &&
                    (piles_[d].index % 4) == static_cast<uint8_t>(lead.suit) &&
                    canMoveCards(static_cast<uint8_t>(s), topIdx, static_cast<uint8_t>(d)) &&
                    isSafeForFoundation(lead, piles_[d])) {
                    outMove.kind = AutoMoveCandidate::Kind::MoveCards;
                    outMove.fromPile = static_cast<uint8_t>(s);
                    outMove.cardIdx = topIdx;
                    outMove.toPile = static_cast<uint8_t>(d);
                    return true;
                }
            }
        }

        for (size_t d = 0; d < piles_.size(); ++d) {
            if (piles_[d].type == PileType::Foundation &&
                canMoveCards(static_cast<uint8_t>(s), topIdx, static_cast<uint8_t>(d)) &&
                isSafeForFoundation(lead, piles_[d])) {
                found = true;
                bestRank = rankVal;
                bestFrom = static_cast<uint8_t>(s);
                bestCardIdx = topIdx;
                bestTo = static_cast<uint8_t>(d);
                break;
            }
        }
    }

    if (found) {
        outMove.kind = AutoMoveCandidate::Kind::MoveCards;
        outMove.fromPile = bestFrom;
        outMove.cardIdx = bestCardIdx;
        outMove.toPile = bestTo;
        return true;
    }
    return false;
}

bool SolitaireBoard::findNextAutoFinishMove(uint8_t& outFromPile, size_t& outCardIdx, uint8_t& outToPile) const {
    AutoMoveCandidate cand{};
    if (findNextAutoMove(cand) && cand.kind == AutoMoveCandidate::Kind::MoveCards) {
        outFromPile = cand.fromPile;
        outCardIdx = cand.cardIdx;
        outToPile = cand.toPile;
        return true;
    }
    return false;
}

bool SolitaireBoard::stepAutoFoundation() {
    AutoMoveCandidate cand{};
    if (!findNextAutoMove(cand)) {
        return false;
    }
    if (cand.kind == AutoMoveCandidate::Kind::SpiderCollect) {
        return collectCompletedSpiderRuns();
    }
    if (cand.kind == AutoMoveCandidate::Kind::MoveCards) {
        return executeMove(cand.fromPile, cand.cardIdx, cand.toPile);
    }
    return false;
}

bool SolitaireBoard::canAutoFinish() const noexcept {
    AutoMoveCandidate cand{};
    return findNextAutoMove(cand);
}

HintMove SolitaireBoard::findBestHint() {
    const HintMove prevHint = activeHint_;
    clearHint();
    if (!activeDef_.supportsSolver) {
        if (!scriptEngine_.hasOnDemoStep()) {
            return activeHint_;
        }
        TurnTransaction tx;
        std::string note;
        if (!peekDemoStepTransaction(tx, note)) {
            return activeHint_;
        }
        std::vector<BoardOp> moveOps;
        bool hasTag = false;
        BoardOp tagOp{};
        bool hasFlip = false;
        BoardOp flipOp{};
        for (const auto& op : tx.ops) {
            if (op.type == BoardOpType::MoveCards) {
                moveOps.push_back(op);
            } else if (op.type == BoardOpType::AddCardTag && !hasTag) {
                hasTag = true;
                tagOp = op;
            } else if (op.type == BoardOpType::FlipCard && !hasFlip) {
                hasFlip = true;
                flipOp = op;
            }
        }
        if (hasTag && moveOps.empty()) {
            activeHint_ = {true, tagOp.fromPile, static_cast<uint8_t>(std::min<uint32_t>(tagOp.cardIdx, 255u)), tagOp.fromPile};
        } else if (!moveOps.empty()) {
            // Prefer the last non-discard source (e.g. the Ball card in Bowling) if multiple cards move to discard
            const BoardOp& primary = moveOps.back();
            activeHint_ = {true, primary.fromPile, static_cast<uint8_t>(std::min<uint32_t>(primary.cardIdx, 255u)), primary.toPile};
            for (const auto& mop : moveOps) {
                if (mop.fromPile < piles_.size() && mop.cardIdx < piles_[mop.fromPile].cards.size()) {
                    piles_[mop.fromPile].cards[mop.cardIdx].enshadedGlow = true;
                }
            }
        } else if (hasFlip) {
            activeHint_ = {true, flipOp.fromPile, static_cast<uint8_t>(std::min<uint32_t>(flipOp.cardIdx, 255u)), flipOp.fromPile};
        }
        if (activeHint_.valid && activeHint_.fromPile < piles_.size() &&
            activeHint_.cardIndex < piles_[activeHint_.fromPile].cards.size()) {
            piles_[activeHint_.fromPile].cards[activeHint_.cardIndex].enshadedGlow = true;
        }
        return activeHint_;
    }

    std::vector<HintMove> candidates;
    auto pushUnique = [&](const HintMove& hm) {
        for (const auto& existing : candidates) {
            if (existing.fromPile == hm.fromPile &&
                existing.cardIndex == hm.cardIndex &&
                existing.toPile == hm.toPile) {
                return;
            }
        }
        candidates.push_back(hm);
    };

    if (isPyramidGame()) {
        for (size_t i = 0; i < piles_.size(); ++i) {
            if (isCardPlayableInPyramid(i) && piles_[i].cards.back().rank == Rank::King) {
                pushUnique({true, static_cast<uint8_t>(i), static_cast<uint8_t>(piles_[i].cards.size() - 1), 2});
            }
        }
        for (size_t a = 0; a < piles_.size(); ++a) {
            if (!isCardPlayableInPyramid(a)) continue;
            const int rankA = static_cast<int>(piles_[a].cards.back().rank);
            for (size_t b = a + 1; b < piles_.size(); ++b) {
                if (!isCardPlayableInPyramid(b)) continue;
                const int rankB = static_cast<int>(piles_[b].cards.back().rank);
                if (rankA + rankB == 13) {
                    pushUnique({true, static_cast<uint8_t>(a), static_cast<uint8_t>(piles_[a].cards.size() - 1), static_cast<uint8_t>(b)});
                }
            }
        }
        if (candidates.empty() && !piles_.empty() && !piles_[0].cards.empty()) {
            pushUnique({true, 0, static_cast<uint8_t>(piles_[0].cards.size() - 1), 1});
        }
    } else if (isGolf()) {
        uint8_t foundIdx = 1;
        for (size_t i = 0; i < piles_.size(); ++i) {
            if (piles_[i].type == PileType::Foundation) {
                foundIdx = static_cast<uint8_t>(i);
                break;
            }
        }
        for (size_t s = 0; s < piles_.size(); ++s) {
            const Pile& src = piles_[s];
            if (src.type != PileType::Tableau || src.cards.empty()) continue;
            const size_t topIdx = src.cards.size() - 1;
            if (canMoveCards(static_cast<uint8_t>(s), topIdx, foundIdx)) {
                pushUnique({true, static_cast<uint8_t>(s), static_cast<uint8_t>(topIdx), foundIdx});
            }
        }
        if (candidates.empty()) {
            for (size_t i = 0; i < piles_.size(); ++i) {
                if (piles_[i].type == PileType::Stock && !piles_[i].cards.empty()) {
                    pushUnique({true, static_cast<uint8_t>(i), static_cast<uint8_t>(piles_[i].cards.size() - 1), foundIdx});
                    break;
                }
            }
        }
    } else {
        for (size_t s = 0; s < piles_.size(); ++s) {
            const Pile& src = piles_[s];
            if (src.type == PileType::Foundation || src.type == PileType::Stock || src.cards.empty()) continue;
            size_t topIdx = src.cards.size() - 1;
            const Card& lead = src.cards[topIdx];
            if (lead.rank == Rank::Ace) {
                for (size_t d = 0; d < piles_.size(); ++d) {
                    if (piles_[d].type == PileType::Foundation &&
                        (piles_[d].index % 4) == static_cast<uint8_t>(lead.suit) &&
                        canMoveCards(static_cast<uint8_t>(s), topIdx, static_cast<uint8_t>(d))) {
                        pushUnique({true, static_cast<uint8_t>(s), static_cast<uint8_t>(topIdx), static_cast<uint8_t>(d)});
                    }
                }
            }
            for (size_t d = 0; d < piles_.size(); ++d) {
                if (piles_[d].type == PileType::Foundation &&
                    canMoveCards(static_cast<uint8_t>(s), topIdx, static_cast<uint8_t>(d))) {
                    pushUnique({true, static_cast<uint8_t>(s), static_cast<uint8_t>(topIdx), static_cast<uint8_t>(d)});
                }
            }
        }

        for (size_t s = 0; s < piles_.size(); ++s) {
            const Pile& src = piles_[s];
            if (src.type != PileType::Tableau && src.type != PileType::Waste && src.type != PileType::FreeCell) continue;
            for (size_t cIdx = 0; cIdx < src.cards.size(); ++cIdx) {
                if (!src.cards[cIdx].faceUp) continue;
                if (src.type == PileType::Tableau && cIdx == 0 && src.cards[cIdx].rank == Rank::King) continue;

                for (size_t d = 0; d < piles_.size(); ++d) {
                    if (piles_[d].type == PileType::Tableau &&
                        canMoveCards(static_cast<uint8_t>(s), cIdx, static_cast<uint8_t>(d))) {
                        pushUnique({true, static_cast<uint8_t>(s), static_cast<uint8_t>(cIdx), static_cast<uint8_t>(d)});
                    }
                }
            }
        }
    }

    if (candidates.empty()) {
        return activeHint_;
    }

    size_t nextIdx = 0;
    if (prevHint.valid) {
        for (size_t i = 0; i < candidates.size(); ++i) {
            if (candidates[i].fromPile == prevHint.fromPile &&
                candidates[i].cardIndex == prevHint.cardIndex &&
                candidates[i].toPile == prevHint.toPile) {
                nextIdx = (i + 1) % candidates.size();
                break;
            }
        }
    }

    activeHint_ = candidates[nextIdx];
    if (activeHint_.fromPile < piles_.size() && activeHint_.cardIndex < piles_[activeHint_.fromPile].cards.size()) {
        piles_[activeHint_.fromPile].cards[activeHint_.cardIndex].enshadedGlow = true;
    }
    if (isPyramidGame() && activeHint_.toPile < piles_.size() &&
        activeHint_.toPile != activeHint_.fromPile && !piles_[activeHint_.toPile].cards.empty() &&
        piles_[activeHint_.fromPile].cards[activeHint_.cardIndex].rank != Rank::King &&
        piles_[activeHint_.fromPile].type != PileType::Stock) {
        piles_[activeHint_.toPile].cards.back().enshadedGlow = true;
    }
    return activeHint_;
}

void SolitaireBoard::clearHint() noexcept {
    activeHint_ = {};
    for (auto& p : piles_) {
        for (auto& c : p.cards) {
            c.enshadedGlow = false;
        }
    }
}

uint8_t SolitaireBoard::consumePendingDealPans(float* outPans, uint8_t maxCount) noexcept {
    const uint8_t n = std::min(pendingDealCount_, maxCount);
    for (uint8_t i = 0; i < n; ++i) {
        outPans[i] = pendingDealPans_[i];
    }
    pendingDealCount_ = 0;
    return n;
}

uint8_t SolitaireBoard::consumePendingBoardSounds(BoardSoundKind* outKinds, uint8_t maxCount) noexcept {
    const uint8_t n = std::min(pendingBoardSoundCount_, maxCount);
    for (uint8_t i = 0; i < n; ++i) {
        outKinds[i] = pendingBoardSounds_[i];
    }
    pendingBoardSoundCount_ = 0;
    return n;
}

bool SolitaireBoard::undo() {
    if (!activeDef_.allowUndo) return false;
    pendingActions_.clear();
    pendingDealCount_ = 0;
    scatterDealActive_ = false;
    for (auto& p : piles_) {
        for (auto& c : p.cards) {
            c.animDelaySec = 0.0f;
            c.dealSoundPending = false;
        }
    }
    if (isSandbox()) {
        if (sandboxUndoStack_.empty()) return false;
        clearHint();
        clearSelection();
        sandboxRedoStack_.push_back(captureSnapshot());
        if (sandboxRedoStack_.size() > 200) {
            sandboxRedoStack_.erase(sandboxRedoStack_.begin());
        }
        restoreSnapshot(sandboxUndoStack_.back());
        sandboxUndoStack_.pop_back();
        updateCardTargets();
        sandboxRefreshHud();
        return true;
    }
    if (!txUndoStack_.empty()) {
        clearHint();
        clearSelection();
        statusCacheDirty_ = true;
        TurnTransaction tx = std::move(txUndoStack_.back());
        txUndoStack_.pop_back();
        auto ctx = makeScriptContext(nullptr);
        ScriptRuleEngine::revertTransaction(ctx, tx);
        txRedoStack_.push_back(std::move(tx));
        if (moveCount_ > 0) --moveCount_;
        if (activeDef_.dynamicLayout && scriptEngine_.hasOnLayout()) {
            auto layoutCtx = makeScriptContext(nullptr);
            scriptEngine_.invokeOnLayout(layoutCtx, viewportW_, viewportH_);
            cardW_ = layoutCtx.cardW;
            cardH_ = layoutCtx.cardH;
        }
        updateCardTargets();
        return true;
    }

    if (undoStack_.empty()) return false;
    clearHint();
    clearSelection();

    MoveCommand cmd = undoStack_.back();
    undoStack_.pop_back();

    if (cmd.fromPile >= piles_.size() || cmd.toPile >= piles_.size()) {
        return false;
    }

    Pile& src = piles_[cmd.fromPile];
    Pile& dst = piles_[cmd.toPile];

    if (cmd.isPairMove && cmd.secondFromPile < piles_.size()) {
        Pile& firstSrc = piles_[cmd.fromPile];
        Pile& secondSrc = piles_[cmd.secondFromPile];
        if (dst.cards.size() >= 2) {
            Card cB = dst.cards.back();
            dst.cards.pop_back();
            cB.faceUp = true;
            cB.elevation = 6.0f;
            secondSrc.cards.push_back(cB);

            Card cA = dst.cards.back();
            dst.cards.pop_back();
            cA.faceUp = true;
            cA.elevation = 6.0f;
            firstSrc.cards.push_back(cA);
        }
        score_ = std::max(0, score_ - cmd.scoreDelta);
        redoStack_.push_back(cmd);
        updateCardTargets();
        return true;
    }

    if (cmd.spiderStockDeal) {
        std::vector<size_t> tabIndices;
        for (size_t i = 0; i < piles_.size(); ++i) {
            if (piles_[i].type == PileType::Tableau) {
                tabIndices.push_back(i);
            }
        }
        const size_t count = std::min<size_t>(cmd.cardCount, tabIndices.size());
        for (size_t i = count; i > 0; --i) {
            Pile& tab = piles_[tabIndices[i - 1]];
            if (!tab.cards.empty()) {
                Card c = tab.cards.back();
                tab.cards.pop_back();
                c.faceUp = false;
                c.elevation = 6.0f;
                piles_[0].cards.push_back(c);
            }
        }
    } else if (cmd.recycledWaste) {
        while (!dst.cards.empty()) {
            Card c = dst.cards.back();
            dst.cards.pop_back();
            c.faceUp = true;
            c.elevation = 6.0f;
            src.cards.push_back(c);
        }
    } else {
        if (cmd.flippedSourceTop && !src.cards.empty()) {
            src.cards.back().faceUp = false;
            src.cards.back().flipAngle = 0.0f;
        }
        const size_t moveCount = std::min<size_t>(cmd.cardCount, dst.cards.size());
        const size_t startIdx = dst.cards.size() - moveCount;
        for (size_t i = startIdx; i < dst.cards.size(); ++i) {
            Card c = dst.cards[i];
            if (src.type == PileType::Stock) {
                c.faceUp = false;
            }
            c.elevation = 8.0f;
            src.cards.push_back(c);
        }
        dst.cards.erase(dst.cards.begin() + static_cast<std::ptrdiff_t>(startIdx), dst.cards.end());
    }

    score_ = std::max(0, score_ - cmd.scoreDelta);
    redoStack_.push_back(cmd);
    updateCardTargets();
    return true;
}

bool SolitaireBoard::redo() {
    if (isSandbox()) {
        if (sandboxRedoStack_.empty()) return false;
        clearHint();
        clearSelection();
        sandboxUndoStack_.push_back(captureSnapshot());
        if (sandboxUndoStack_.size() > 200) {
            sandboxUndoStack_.erase(sandboxUndoStack_.begin());
        }
        restoreSnapshot(sandboxRedoStack_.back());
        sandboxRedoStack_.pop_back();
        updateCardTargets();
        sandboxRefreshHud();
        return true;
    }
    if (!txRedoStack_.empty()) {
        clearHint();
        clearSelection();
        statusCacheDirty_ = true;
        TurnTransaction tx = std::move(txRedoStack_.back());
        txRedoStack_.pop_back();
        auto ctx = makeScriptContext(nullptr);
        ScriptRuleEngine::applyTransaction(ctx, tx);
        txUndoStack_.push_back(std::move(tx));
        ++moveCount_;
        if (activeDef_.dynamicLayout && scriptEngine_.hasOnLayout()) {
            auto layoutCtx = makeScriptContext(nullptr);
            scriptEngine_.invokeOnLayout(layoutCtx, viewportW_, viewportH_);
            cardW_ = layoutCtx.cardW;
            cardH_ = layoutCtx.cardH;
        }
        updateCardTargets();
        return true;
    }

    if (redoStack_.empty()) return false;
    MoveCommand cmd = redoStack_.back();
    redoStack_.pop_back();

    if (cmd.spiderStockDeal) {
        return drawFromStock();
    }
    if (cmd.fromPile == 0 && cmd.toPile == 1 && !piles_.empty() && piles_[0].type == PileType::Stock) {
        return drawFromStock();
    }
    if (cmd.recycledWaste) {
        return drawFromStock();
    }
    if (cmd.isPairMove && cmd.fromPile < piles_.size() && cmd.secondFromPile < piles_.size() && cmd.toPile < piles_.size()) {
        return executePyramidPair(cmd.fromPile, cmd.secondFromPile, cmd.toPile);
    }
    if (cmd.fromPile >= piles_.size() || cmd.toPile >= piles_.size()) {
        return false;
    }
    const Pile& src = piles_[cmd.fromPile];
    if (src.cards.size() >= cmd.cardCount) {
        return executeMove(cmd.fromPile, src.cards.size() - cmd.cardCount, cmd.toPile, true);
    }
    return false;
}

bool SolitaireBoard::applyTransaction(const TurnTransaction& tx) {
    clearHint();
    clearSelection();
    statusCacheDirty_ = true;
    auto ctx = makeScriptContext(nullptr);
    ScriptRuleEngine::applyTransaction(ctx, tx);
    txUndoStack_.push_back(tx);
    txRedoStack_.clear();
    ++moveCount_;
    updateCardTargets();
    return true;
}

void SolitaireBoard::rebuildCanonicalScatterBlockers() {
    scatterCanonicalBlockers_.clear();
    if (activeDef_.layout != "scatter" || !scriptEngine_.hasOnLayout() || piles_.empty()) {
        return;
    }

    constexpr float kCanonicalW = 1280.0f;
    constexpr float kCanonicalH = 720.0f;

    std::vector<Pile> canonPiles = piles_;
    ScriptBoardContext canonCtx = makeScriptContext(nullptr);
    canonCtx.piles = &canonPiles;
    canonCtx.viewportW = kCanonicalW;
    canonCtx.viewportH = kCanonicalH;
    canonCtx.safeTop = 0.0f;
    canonCtx.safeRight = 0.0f;
    canonCtx.safeBottom = 0.0f;
    canonCtx.safeLeft = 0.0f;
    canonCtx.suppressWidgets = true;
    canonCtx.isSolverSim = true;
    canonCtx.pendingActions = nullptr;
    canonCtx.pendingEngineRequests = nullptr;
    canonCtx.canonicalBlockers = nullptr;

    scriptEngine_.invokeOnLayout(canonCtx, kCanonicalW, kCanonicalH);
    const float cw = canonCtx.cardW;
    const float ch = canonCtx.cardH;

    for (auto& p : canonPiles) {
        for (auto& c : p.cards) {
            c.targetX = p.x;
            c.targetY = p.y;
            c.targetAngle = p.angle;
        }
    }

    const size_t n = canonPiles.size();
    scatterCanonicalBlockers_.resize(n);
    for (size_t i = 0; i < n; ++i) {
        const Pile& pi = canonPiles[i];
        if (pi.type != PileType::Tableau || pi.cards.empty()) continue;
        if (std::abs(pi.fanDirX) >= 0.001f || std::abs(pi.fanDirY) >= 0.001f) continue;
        for (size_t j = 0; j < n; ++j) {
            if (j == i) continue;
            const Pile& pj = canonPiles[j];
            if (pj.type != PileType::Tableau || pj.cards.empty()) continue;
            if (std::abs(pj.fanDirX) >= 0.001f || std::abs(pj.fanDirY) >= 0.001f) continue;
            if (ScriptRuleEngine::isCardBlockedByPile(canonPiles, i, 0, j, cw, ch)) {
                scatterCanonicalBlockers_[i].push_back(static_cast<uint16_t>(j));
            }
        }
    }
}

bool SolitaireBoard::isCardBlocked(size_t pileIdx, size_t cardIdx) const noexcept {
    const auto* cb = scatterCanonicalBlockers_.empty() ? nullptr : &scatterCanonicalBlockers_;
    return ScriptRuleEngine::isCardBlocked(piles_, pileIdx, cardIdx, cardW_, cardH_, cb);
}

bool SolitaireBoard::isPileBlocked(size_t pileIdx) const noexcept {
    if (pileIdx >= piles_.size() || piles_[pileIdx].cards.empty()) return false;
    return isCardBlocked(pileIdx, piles_[pileIdx].cards.size() - 1);
}

bool SolitaireBoard::hitTestCard(float px, float py, int& outPileIdx, int& outCardIdx) const noexcept {
    outPileIdx = -1;
    outCardIdx = -1;

    // Responsive touch halo: expand hit targets on narrow/small cards for finger tapping
    const float padX = (cardW_ < 64.0f) ? std::min(10.0f, (64.0f - cardW_) * 0.5f) : 0.0f;
    const float padY = (cardH_ < 90.0f) ? std::min(10.0f, (90.0f - cardH_) * 0.5f) : 0.0f;

    auto pointInRotatedRect = [padX, padY](float testX, float testY, float rx, float ry, float rw, float rh, float angleRad) noexcept -> bool {
        if (std::abs(angleRad) > 0.0001f) {
            const float cx = rx + rw * 0.5f;
            const float cy = ry + rh * 0.5f;
            const float dx = testX - cx;
            const float dy = testY - cy;
            const float c = std::cos(-angleRad);
            const float s = std::sin(-angleRad);
            testX = cx + dx * c - dy * s;
            testY = cy + dx * s + dy * c;
        }
        return testX >= rx - padX && testX <= rx + rw + padX && testY >= ry - padY && testY <= ry + rh + padY;
    };

    // Sort pile indices by descending (zIndex, pIdx) so higher-zIndex piles are hit-tested first
    // Stack buffer avoids heap allocation on every pointer click/hover for standard boards (<= 64 piles)
    std::array<size_t, 64> stackOrder{};
    std::vector<size_t> heapOrder;
    size_t* hitOrderPtr = stackOrder.data();
    const size_t numPiles = piles_.size();
    if (numPiles > stackOrder.size()) {
        heapOrder.resize(numPiles);
        hitOrderPtr = heapOrder.data();
    }
    for (size_t i = 0; i < numPiles; ++i) hitOrderPtr[i] = i;
    std::sort(hitOrderPtr, hitOrderPtr + numPiles, [this](size_t a, size_t b) noexcept {
        if (piles_[a].zIndex != piles_[b].zIndex) {
            return piles_[a].zIndex > piles_[b].zIndex;
        }
        return a > b;
    });

    for (size_t oi = 0; oi < numPiles; ++oi) {
        const size_t idx = hitOrderPtr[oi];
        const int pIdx = static_cast<int>(idx);
        const Pile& p = piles_[idx];
        if (p.type == PileType::Stock) {
            if (pointInRotatedRect(px, py, p.x, p.y, cardW_, cardH_, p.angle)) {
                outPileIdx = pIdx;
                outCardIdx = p.cards.empty() ? -1 : static_cast<int>(p.cards.size()) - 1;
                return true;
            }
            continue;
        }

        for (int cIdx = static_cast<int>(p.cards.size()) - 1; cIdx >= 0; --cIdx) {
            const Card& c = p.cards[static_cast<size_t>(cIdx)];
            if (pointInRotatedRect(px, py, c.x, c.y, cardW_, cardH_, c.angle)) {
                // In Waste/Foundation/FreeCell, only the top card is interactive
                if (p.type != PileType::Tableau && cIdx != static_cast<int>(p.cards.size()) - 1) {
                    continue;
                }
                if (!isSandbox() && !c.faceUp && !(scriptEngine_.hasOnCardClick() && cIdx == static_cast<int>(p.cards.size()) - 1)) {
                    return false;
                }
                outPileIdx = pIdx;
                outCardIdx = cIdx;
                return true;
            }
        }
    }
    return false;
}

int SolitaireBoard::findBestDropPile(uint8_t fromPileIdx, size_t startCardIdx, float dropCenterX, float dropCenterY) const noexcept {
    if (fromPileIdx >= piles_.size() || startCardIdx >= piles_[fromPileIdx].cards.size()) {
        return -1;
    }
    int bestPile = -1;
    const float maxDist = std::max(cardW_ * 1.15f, 54.0f); // Generous Hardwood 3.0 magnetic snap radius
    float bestDistSq = maxDist * maxDist;

    for (size_t d = 0; d < piles_.size(); ++d) {
        if (d == fromPileIdx) continue;

        // Distance-first squared-radius reject before invoking canMoveCards / EatScript hooks
        const Pile& dst = piles_[d];
        float targetX = dst.x + cardW_ * 0.5f;
        float targetY = dst.y + cardH_ * 0.5f;
        if (!dst.cards.empty()) {
            targetX = dst.cards.back().targetX + cardW_ * 0.5f;
            targetY = dst.cards.back().targetY + cardH_ * 0.5f;
        }

        const float dx = dropCenterX - targetX;
        const float dy = dropCenterY - targetY;
        const float distSq = dx * dx + dy * dy;
        if (distSq >= bestDistSq) continue;

        bool legal = false;
        if (scriptEngine_.hasCanTarget() && !dst.cards.empty()) {
            auto ctx = makeConstScriptContext();
            legal = scriptEngine_.invokeCanTarget(ctx, fromPileIdx, startCardIdx, static_cast<uint8_t>(d), dst.cards.size() - 1);
        }
        if (!legal) {
            legal = canMoveCards(fromPileIdx, startCardIdx, static_cast<uint8_t>(d));
        }
        if (!legal) continue;

        bestDistSq = distSq;
        bestPile = static_cast<int>(d);
    }
    return bestPile;
}

ScriptBoardContext SolitaireBoard::makeScriptContext(TurnTransaction* tx) noexcept {
    ScriptBoardContext ctx{};
    ctx.piles = &piles_;
    ctx.blackboard = &blackboard_;
    ctx.score = &score_;
    ctx.rngState = &rngState_;
    ctx.seed = seed_;
    ctx.layoutSeed = effectiveLayoutSeed();
    ctx.layoutSeedPtr = &layoutSeed_;
    ctx.isLayoutLocked = (layoutSeed_ != 0u);
    ctx.lockedLayoutFamilyPtr = &lockedLayoutFamily_;
    ctx.lockedLayoutFamily = lockedLayoutFamily_;
    ctx.layoutFilterActive = layoutFilterActive_;
    ctx.enabledLayoutCount = enabledLayoutCount_;
    ctx.totalLayoutCount = totalLayoutCount_;
    ctx.activeTx = tx;
    ctx.cardW = cardW_;
    ctx.cardH = cardH_;
    ctx.viewportW = viewportW_;
    ctx.viewportH = viewportH_;
    ctx.safeTop = safeTop_;
    ctx.safeRight = safeRight_;
    ctx.safeBottom = safeBottom_;
    ctx.safeLeft = safeLeft_;
    ctx.pendingActions = &pendingActions_;
    ctx.pendingEngineRequests = solverSim_ ? nullptr : &pendingEngineRequests_;
    ctx.seriesId = activeDef_.seriesId;
    ctx.gameId = activeDef_.id;
    ctx.suppressWidgets = solverSim_;
    ctx.isSolverSim = solverSim_;
    ctx.canonicalBlockers = scatterCanonicalBlockers_.empty() ? nullptr : &scatterCanonicalBlockers_;
    return ctx;
}

ScriptBoardContext SolitaireBoard::makeConstScriptContext() const noexcept {
    ScriptBoardContext ctx{};
    ctx.piles = const_cast<std::vector<Pile>*>(&piles_);
    ctx.blackboard = const_cast<BoardBlackboard*>(&blackboard_);
    ctx.score = const_cast<int32_t*>(&score_);
    ctx.rngState = const_cast<uint32_t*>(&rngState_);
    ctx.seed = seed_;
    ctx.layoutSeed = effectiveLayoutSeed();
    ctx.layoutSeedPtr = nullptr;
    ctx.isLayoutLocked = (layoutSeed_ != 0u);
    ctx.lockedLayoutFamilyPtr = nullptr;
    ctx.lockedLayoutFamily = lockedLayoutFamily_;
    ctx.layoutFilterActive = layoutFilterActive_;
    ctx.enabledLayoutCount = enabledLayoutCount_;
    ctx.totalLayoutCount = totalLayoutCount_;
    ctx.activeTx = nullptr;
    ctx.cardW = cardW_;
    ctx.cardH = cardH_;
    ctx.viewportW = viewportW_;
    ctx.viewportH = viewportH_;
    ctx.safeTop = safeTop_;
    ctx.safeRight = safeRight_;
    ctx.safeBottom = safeBottom_;
    ctx.safeLeft = safeLeft_;
    ctx.pendingActions = nullptr;
    ctx.pendingEngineRequests = nullptr;
    ctx.seriesId = activeDef_.seriesId;
    ctx.gameId = activeDef_.id;
    ctx.suppressWidgets = true;
    ctx.isSolverSim = solverSim_;
    ctx.canonicalBlockers = scatterCanonicalBlockers_.empty() ? nullptr : &scatterCanonicalBlockers_;
    return ctx;
}

std::string SolitaireBoard::layoutFamilyForSeed(uint32_t layoutSeed) const {
    if (!scriptEngine_.hasGetLayoutFamily()) return {};
    ScriptBoardContext ctx = makeConstScriptContext();
    ctx.layoutSeed = layoutSeed;
    return const_cast<ScriptRuleEngine&>(scriptEngine_).invokeGetLayoutFamily(ctx, layoutSeed);
}

bool SolitaireBoard::invokeCardAction(const std::string& actionId, std::string* outEngineAction) {
    if (!scriptEngine_.hasOnCardAction()) return false;
    ScriptBoardContext ctx = makeScriptContext(nullptr);
    ctx.requestedEngineAction = outEngineAction;
    bool ok = scriptEngine_.invokeOnCardAction(ctx, actionId);
    if (ok) {
        statusCacheDirty_ = true;
    }
    return ok;
}

std::vector<std::string> SolitaireBoard::getScriptSolverActions() const {
    if (!scriptEngine_.hasSolverActions()) return {};
    auto ctx = makeConstScriptContext();
    return const_cast<ScriptRuleEngine&>(scriptEngine_).invokeSolverActions(ctx);
}

GameStatus SolitaireBoard::gameStatus() const {
    if (isSandbox()) return GameStatus::Playing;
    if (scriptEngine_.hasGetStatus()) {
        if (statusCacheDirty_) {
            auto ctx = makeConstScriptContext();
            cachedGameStatus_ = scriptEngine_.invokeGetStatus(ctx);
            statusCacheDirty_ = false;
        }
        return cachedGameStatus_;
    }
    return isVictory() ? GameStatus::Victory : GameStatus::Playing;
}

int32_t SolitaireBoard::evaluateScriptHeuristic() const {
    if (scriptEngine_.hasEvalHeuristic()) {
        auto ctx = makeConstScriptContext();
        return scriptEngine_.invokeEvalHeuristic(ctx);
    }
    int32_t h = score_;
    h += blackboard_.getInt("HP", 0) * 100;
    for (const auto& p : piles_) {
        if (p.type == PileType::Foundation) {
            h += static_cast<int32_t>(p.cards.size()) * 50;
        }
    }
    return h;
}

std::string SolitaireBoard::describeScriptMove(const std::string& action,
                                               uint8_t fromPile,
                                               uint8_t toPile,
                                               size_t cardIdx) const {
    if (!scriptEngine_.hasDescribeMove()) return {};
    auto ctx = makeConstScriptContext();
    return scriptEngine_.invokeDescribeMove(ctx, action, fromPile, toPile, cardIdx);
}

bool SolitaireBoard::canPickScriptCard(uint8_t pileIdx, size_t cardIdx) const {
    if (!scriptEngine_.hasCanPick()) return true;
    auto ctx = makeConstScriptContext();
    return const_cast<ScriptRuleEngine&>(scriptEngine_).invokeCanPick(ctx, pileIdx, cardIdx);
}

SolitaireBoard::ScriptedSnapshot SolitaireBoard::captureSnapshot() const {
    ScriptedSnapshot snap;
    snap.piles = piles_;
    snap.blackboard = blackboard_;
    snap.score = score_;
    snap.rngState = rngState_;
    snap.moveCount = moveCount_;
    return snap;
}

void SolitaireBoard::restoreSnapshot(const ScriptedSnapshot& snap) {
    piles_ = snap.piles;
    blackboard_ = snap.blackboard;
    score_ = snap.score;
    rngState_ = snap.rngState;
    moveCount_ = snap.moveCount;
    statusCacheDirty_ = true;
}

bool SolitaireBoard::isVictory() const noexcept {
    if (isSandbox()) return false;
    if (scriptEngine_.hasGetStatus()) {
        return gameStatus() == GameStatus::Victory;
    }
    if (isPyramidGame()) {
        const size_t pyrBase = 3;
        for (size_t i = 0; i < 28 && (pyrBase + i) < piles_.size(); ++i) {
            if (!piles_[pyrBase + i].cards.empty()) return false;
        }
        return true;
    }
    if (isGolf()) {
        for (const auto& p : piles_) {
            if (p.type == PileType::Tableau && !p.cards.empty()) return false;
        }
        return true;
    }
    uint32_t foundationCards = 0;
    for (const auto& p : piles_) {
        if (p.type == PileType::Foundation) {
            foundationCards += static_cast<uint32_t>(p.cards.size());
        }
    }
    const uint32_t targetCount = (activeDef_.decks > 0 ? static_cast<uint32_t>(activeDef_.decks) : (isSpiderVariant(variant_) ? 2u : 1u)) * 52u;
    return foundationCards == targetCount;
}

// =============================================================================
// Free Table / Tabletop Sandbox Freeform Manipulation Primitives
// =============================================================================

void SolitaireBoard::sandboxPushUndo() {
    if (!isSandbox()) return;
    sandboxUndoStack_.push_back(captureSnapshot());
    if (sandboxUndoStack_.size() > 200) {
        sandboxUndoStack_.erase(sandboxUndoStack_.begin());
    }
    sandboxRedoStack_.clear();
    ++moveCount_;
}

int32_t SolitaireBoard::sandboxNextZIndex() const noexcept {
    int32_t maxZ = 0;
    for (const auto& p : piles_) {
        if (p.zIndex > maxZ) maxZ = p.zIndex;
    }
    return maxZ + 1;
}

int SolitaireBoard::sandboxHitTestDropTarget(int excludePile, float dropCx, float dropCy, bool& outCascadeIntent) const noexcept {
    outCascadeIntent = false;
    int bestPile = -1;
    int32_t bestZ = -1;
    const float stackRadiusX = cardW_ * 0.58f;
    const float stackRadiusY = cardH_ * 0.62f;

    for (size_t i = 0; i < piles_.size(); ++i) {
        if (static_cast<int>(i) == excludePile) continue;
        const Pile& p = piles_[i];
        const bool isSlotGuide = (p.role == "sandbox_slot" && p.showSlot);
        if (p.cards.empty() && !isSlotGuide) continue;

        const float topCx = (p.cards.empty() ? p.x : p.cards.back().targetX) + cardW_ * 0.5f;
        const float topCy = (p.cards.empty() ? p.y : p.cards.back().targetY) + cardH_ * 0.5f;
        const float dx = std::abs(dropCx - topCx);
        const float dy = dropCy - topCy;

        // Check stack center or cascade band (slightly below top card center)
        const bool inStackZone = (dx <= stackRadiusX && std::abs(dy) <= stackRadiusY * 0.55f);
        const bool inCascadeZone = (!p.cards.empty()) && (dx <= stackRadiusX && dy > stackRadiusY * 0.28f && dy <= cardH_ * 0.92f);
        if (inStackZone || inCascadeZone) {
            if (p.zIndex >= bestZ) {
                bestZ = p.zIndex;
                bestPile = static_cast<int>(i);
                outCascadeIntent = inCascadeZone && !inStackZone;
            }
        }
    }
    return bestPile;
}

int SolitaireBoard::sandboxDropToNewPile(int fromPileIdx, int startCardIdx, float x, float y, bool fanVertical) {
    if (!isSandbox()) return -1;
    if (fromPileIdx < 0 || fromPileIdx >= static_cast<int>(piles_.size())) return -1;
    Pile& src = piles_[static_cast<size_t>(fromPileIdx)];
    if (startCardIdx < 0 || static_cast<size_t>(startCardIdx) >= src.cards.size()) return -1;

    sandboxPushUndo();

    const float padX = std::max(8.0f, safeLeft_ + 6.0f);
    const float padY = std::max(8.0f, safeTop_ + 6.0f);
    const float maxX = std::max(padX, viewportW_ - std::max(8.0f, safeRight_ + 6.0f) - cardW_);
    const float maxY = std::max(padY, viewportH_ - std::max(48.0f, safeBottom_ + 42.0f) - cardH_);
    const float clampedX = std::clamp(x, padX, maxX);
    const float clampedY = std::clamp(y, padY, maxY);

    // If moving the ENTIRE dynamic pile to open felt, just relocate it in place!
    if (startCardIdx == 0 && src.role != "sandbox_slot") {
        src.x = clampedX;
        src.y = clampedY;
        src.zIndex = sandboxNextZIndex();
        updateCardTargets();
        sandboxRefreshHud();
        return fromPileIdx;
    }

    Pile np{};
    np.type = PileType::Tableau;
    np.index = static_cast<uint8_t>(std::min<size_t>(255, piles_.size()));
    np.role = "sandbox";
    np.showSlot = false;
    np.x = clampedX;
    np.y = clampedY;
    np.angle = src.angle;
    np.zIndex = sandboxNextZIndex();
    if (fanVertical || (std::abs(src.fanDirX) > 0.01f || std::abs(src.fanDirY) > 0.01f)) {
        const size_t movingCount = src.cards.size() - static_cast<size_t>(startCardIdx);
        if (movingCount > 1) {
            np.fanDirX = (std::abs(src.fanDirX) > 0.01f) ? src.fanDirX : 0.0f;
            np.fanDirY = (std::abs(src.fanDirX) > 0.01f) ? 0.0f : 1.0f;
        } else {
            np.fanDirX = 0.0f;
            np.fanDirY = 0.0f;
        }
    } else {
        np.fanDirX = 0.0f;
        np.fanDirY = 0.0f;
    }

    for (size_t i = static_cast<size_t>(startCardIdx); i < src.cards.size(); ++i) {
        np.cards.push_back(src.cards[i]);
    }
    src.cards.erase(src.cards.begin() + startCardIdx, src.cards.end());

    piles_.push_back(std::move(np));
    int newIdx = static_cast<int>(piles_.size()) - 1;
    if (piles_[static_cast<size_t>(fromPileIdx)].cards.empty() &&
        piles_[static_cast<size_t>(fromPileIdx)].role != "sandbox_slot") {
        piles_.erase(piles_.begin() + fromPileIdx);
        if (newIdx > fromPileIdx) --newIdx;
    }
    updateCardTargets();
    sandboxRefreshHud();
    return newIdx;
}

int SolitaireBoard::sandboxDropOntoPile(int fromPileIdx, int startCardIdx, int toPileIdx, bool cascadeMode) {
    if (!isSandbox()) return -1;
    if (fromPileIdx < 0 || fromPileIdx >= static_cast<int>(piles_.size())) return -1;
    if (toPileIdx < 0 || toPileIdx >= static_cast<int>(piles_.size()) || toPileIdx == fromPileIdx) return -1;
    Pile& src = piles_[static_cast<size_t>(fromPileIdx)];
    if (startCardIdx < 0 || static_cast<size_t>(startCardIdx) >= src.cards.size()) return -1;

    sandboxPushUndo();

    Pile& dst = piles_[static_cast<size_t>(toPileIdx)];
    for (size_t i = static_cast<size_t>(startCardIdx); i < src.cards.size(); ++i) {
        dst.cards.push_back(src.cards[i]);
    }
    src.cards.erase(src.cards.begin() + startCardIdx, src.cards.end());

    if (cascadeMode && std::abs(dst.fanDirX) < 0.01f && std::abs(dst.fanDirY) < 0.01f) {
        dst.fanDirX = 0.0f;
        dst.fanDirY = 1.0f;
    }
    dst.zIndex = sandboxNextZIndex();

    int resultIdx = toPileIdx;
    if (piles_[static_cast<size_t>(fromPileIdx)].cards.empty() &&
        piles_[static_cast<size_t>(fromPileIdx)].role != "sandbox_slot") {
        piles_.erase(piles_.begin() + fromPileIdx);
        if (resultIdx > fromPileIdx) --resultIdx;
    }
    updateCardTargets();
    sandboxRefreshHud();
    return resultIdx;
}

bool SolitaireBoard::sandboxMovePiles(const std::vector<int>& pileIndices, float dx, float dy) {
    if (!isSandbox() || pileIndices.empty()) return false;
    sandboxPushUndo();

    const float padX = std::max(8.0f, safeLeft_ + 6.0f);
    const float padY = std::max(8.0f, safeTop_ + 6.0f);
    const float maxX = std::max(padX, viewportW_ - std::max(8.0f, safeRight_ + 6.0f) - cardW_);
    const float maxY = std::max(padY, viewportH_ - std::max(48.0f, safeBottom_ + 42.0f) - cardH_);

    int32_t nextZ = sandboxNextZIndex();
    for (int idx : pileIndices) {
        if (idx < 0 || idx >= static_cast<int>(piles_.size())) continue;
        Pile& p = piles_[static_cast<size_t>(idx)];
        const float prevX = p.x;
        const float prevY = p.y;
        p.x = std::clamp(p.x + dx, padX, maxX);
        p.y = std::clamp(p.y + dy, padY, maxY);
        const float actualDx = p.x - prevX;
        const float actualDy = p.y - prevY;
        for (auto& c : p.cards) {
            c.x += actualDx;
            c.y += actualDy;
        }
        p.zIndex = nextZ++;
    }
    updateCardTargets();
    sandboxRefreshHud();
    return true;
}

bool SolitaireBoard::sandboxFlipCard(int pileIdx, int cardIdx) {
    if (!isSandbox()) return false;
    if (pileIdx < 0 || pileIdx >= static_cast<int>(piles_.size())) return false;
    Pile& p = piles_[static_cast<size_t>(pileIdx)];
    if (cardIdx < 0 || static_cast<size_t>(cardIdx) >= p.cards.size()) return false;

    sandboxPushUndo();
    Card& c = p.cards[static_cast<size_t>(cardIdx)];
    c.faceUp = !c.faceUp;
    c.flipAngle = kPi * 0.85f;
    c.elevation = 10.0f;
    p.zIndex = sandboxNextZIndex();
    updateCardTargets();
    sandboxRefreshHud();
    return true;
}

bool SolitaireBoard::sandboxFlipPiles(const std::vector<int>& pileIndices) {
    if (!isSandbox() || pileIndices.empty()) return false;
    sandboxPushUndo();

    int32_t nextZ = sandboxNextZIndex();
    for (int idx : pileIndices) {
        if (idx < 0 || idx >= static_cast<int>(piles_.size())) continue;
        Pile& p = piles_[static_cast<size_t>(idx)];
        if (p.cards.empty()) continue;
        if (p.cards.size() > 1 && std::abs(p.fanDirX) < 0.01f && std::abs(p.fanDirY) < 0.01f) {
            // Turning over a physical stack reverses its order and flips every card
            std::reverse(p.cards.begin(), p.cards.end());
        }
        for (auto& c : p.cards) {
            c.faceUp = !c.faceUp;
            c.flipAngle = kPi * 0.85f;
            c.elevation = 9.0f;
        }
        p.zIndex = nextZ++;
    }
    updateCardTargets();
    sandboxRefreshHud();
    return true;
}

bool SolitaireBoard::sandboxShufflePiles(const std::vector<int>& pileIndices) {
    if (!isSandbox() || pileIndices.empty()) return false;
    bool anyShuffled = false;
    for (int idx : pileIndices) {
        if (idx >= 0 && idx < static_cast<int>(piles_.size()) && piles_[static_cast<size_t>(idx)].cards.size() > 1) {
            anyShuffled = true;
            break;
        }
    }
    if (!anyShuffled) return false;

    sandboxPushUndo();
    for (int idx : pileIndices) {
        if (idx < 0 || idx >= static_cast<int>(piles_.size())) continue;
        Pile& p = piles_[static_cast<size_t>(idx)];
        if (p.cards.size() < 2) continue;
        for (size_t i = p.cards.size() - 1; i > 0; --i) {
            const size_t j = nextRandom() % (i + 1);
            std::swap(p.cards[i], p.cards[j]);
        }
        for (size_t i = 0; i < p.cards.size(); ++i) {
            p.cards[i].elevation = 8.0f + static_cast<float>(i % 5) * 1.5f;
            p.cards[i].x += ((i % 2 == 0) ? -14.0f : 14.0f);
        }
        p.zIndex = sandboxNextZIndex();
    }
    updateCardTargets();
    sandboxRefreshHud();
    return true;
}

bool SolitaireBoard::sandboxCycleFan(const std::vector<int>& pileIndices) {
    if (!isSandbox() || pileIndices.empty()) return false;
    sandboxPushUndo();

    for (int idx : pileIndices) {
        if (idx < 0 || idx >= static_cast<int>(piles_.size())) continue;
        Pile& p = piles_[static_cast<size_t>(idx)];
        const bool isStacked = (std::abs(p.fanDirX) < 0.01f && std::abs(p.fanDirY) < 0.01f);
        const bool isVert = (std::abs(p.fanDirX) < 0.01f && p.fanDirY > 0.5f);
        if (isStacked) {
            p.fanDirX = 0.0f;
            p.fanDirY = 1.0f;
            p.customFanStepDown = 0.0f;
            p.customFanStepUp = 0.0f;
        } else if (isVert) {
            p.fanDirX = 1.0f;
            p.fanDirY = 0.0f;
            p.customFanStepDown = std::round(cardW_ * 0.22f);
            p.customFanStepUp = std::round(cardW_ * 0.30f);
        } else {
            p.fanDirX = 0.0f;
            p.fanDirY = 0.0f;
            p.customFanStepDown = 0.0f;
            p.customFanStepUp = 0.0f;
        }
        p.zIndex = sandboxNextZIndex();
    }
    updateCardTargets();
    sandboxRefreshHud();
    return true;
}

int SolitaireBoard::sandboxGatherPiles(const std::vector<int>& pileIndices) {
    if (!isSandbox() || pileIndices.empty()) return -1;
    std::vector<int> valid;
    for (int idx : pileIndices) {
        if (idx >= 0 && idx < static_cast<int>(piles_.size()) && !piles_[static_cast<size_t>(idx)].cards.empty()) {
            if (std::find(valid.begin(), valid.end(), idx) == valid.end()) {
                valid.push_back(idx);
            }
        }
    }
    if (valid.empty()) return -1;

    sandboxPushUndo();

    // Sort by ascending zIndex so higher cards land on top of the gathered stack
    std::sort(valid.begin(), valid.end(), [this](int a, int b) {
        return piles_[static_cast<size_t>(a)].zIndex < piles_[static_cast<size_t>(b)].zIndex;
    });

    float sumX = 0.0f;
    float sumY = 0.0f;
    for (int idx : valid) {
        sumX += piles_[static_cast<size_t>(idx)].x;
        sumY += piles_[static_cast<size_t>(idx)].y;
    }
    const float cx = sumX / static_cast<float>(valid.size());
    const float cy = sumY / static_cast<float>(valid.size());

    const int dstIdx = valid.front();
    Pile& dst = piles_[static_cast<size_t>(dstIdx)];
    dst.x = cx;
    dst.y = cy;
    dst.angle = 0.0f;
    dst.fanDirX = 0.0f;
    dst.fanDirY = 0.0f;
    dst.customFanStepDown = 0.0f;
    dst.customFanStepUp = 0.0f;
    dst.zIndex = sandboxNextZIndex();

    for (size_t k = 1; k < valid.size(); ++k) {
        Pile& src = piles_[static_cast<size_t>(valid[k])];
        for (auto& c : src.cards) {
            c.elevation = 10.0f;
            dst.cards.push_back(c);
        }
        src.cards.clear();
    }

    // Prune emptied source piles in descending index order
    std::vector<int> toErase(valid.begin() + 1, valid.end());
    std::sort(toErase.begin(), toErase.end(), std::greater<int>());
    int finalIdx = dstIdx;
    for (int e : toErase) {
        piles_.erase(piles_.begin() + e);
        if (e < finalIdx) --finalIdx;
    }

    updateCardTargets();
    sandboxRefreshHud();
    return finalIdx;
}

bool SolitaireBoard::sandboxRotatePiles(const std::vector<int>& pileIndices, float deltaRad) {
    if (!isSandbox() || pileIndices.empty()) return false;
    std::vector<int> valid;
    for (int idx : pileIndices) {
        if (idx >= 0 && idx < static_cast<int>(piles_.size()) && !piles_[static_cast<size_t>(idx)].cards.empty()) {
            if (std::find(valid.begin(), valid.end(), idx) == valid.end()) valid.push_back(idx);
        }
    }
    if (valid.empty()) return false;

    sandboxPushUndo();

    if (valid.size() == 1) {
        Pile& p = piles_[static_cast<size_t>(valid[0])];
        p.angle += deltaRad;
        while (p.angle > kPi) p.angle -= 2.0f * kPi;
        while (p.angle < -kPi) p.angle += 2.0f * kPi;
        if (std::abs(p.angle) < 0.03f) p.angle = 0.0f;
        p.zIndex = sandboxNextZIndex();
    } else {
        // Orbit + rotate the whole group around its shared centroid
        float sumX = 0.0f, sumY = 0.0f;
        for (int idx : valid) {
            sumX += piles_[static_cast<size_t>(idx)].x + cardW_ * 0.5f;
            sumY += piles_[static_cast<size_t>(idx)].y + cardH_ * 0.5f;
        }
        const float pivotX = sumX / static_cast<float>(valid.size());
        const float pivotY = sumY / static_cast<float>(valid.size());
        const float cs = std::cos(deltaRad);
        const float sn = std::sin(deltaRad);
        const float padX = std::max(8.0f, safeLeft_ + 6.0f);
        const float padY = std::max(8.0f, safeTop_ + 6.0f);
        const float maxX = std::max(padX, viewportW_ - std::max(8.0f, safeRight_ + 6.0f) - cardW_);
        const float maxY = std::max(padY, viewportH_ - std::max(48.0f, safeBottom_ + 42.0f) - cardH_);

        for (int idx : valid) {
            Pile& p = piles_[static_cast<size_t>(idx)];
            const float cx = p.x + cardW_ * 0.5f - pivotX;
            const float cy = p.y + cardH_ * 0.5f - pivotY;
            const float rx = pivotX + cx * cs - cy * sn - cardW_ * 0.5f;
            const float ry = pivotY + cx * sn + cy * cs - cardH_ * 0.5f;
            p.x = std::clamp(rx, padX, maxX);
            p.y = std::clamp(ry, padY, maxY);
            p.angle += deltaRad;
            while (p.angle > kPi) p.angle -= 2.0f * kPi;
            while (p.angle < -kPi) p.angle += 2.0f * kPi;
            if (std::abs(p.angle) < 0.03f) p.angle = 0.0f;
        }
    }
    updateCardTargets();
    sandboxRefreshHud();
    return true;
}

bool SolitaireBoard::sandboxResetRotation(const std::vector<int>& pileIndices) {
    if (!isSandbox() || pileIndices.empty()) return false;
    bool anyNonZero = false;
    for (int idx : pileIndices) {
        if (idx >= 0 && idx < static_cast<int>(piles_.size()) && std::abs(piles_[static_cast<size_t>(idx)].angle) > 0.005f) {
            anyNonZero = true;
            break;
        }
    }
    if (!anyNonZero) return false;
    sandboxPushUndo();
    for (int idx : pileIndices) {
        if (idx >= 0 && idx < static_cast<int>(piles_.size())) {
            piles_[static_cast<size_t>(idx)].angle = 0.0f;
        }
    }
    updateCardTargets();
    sandboxRefreshHud();
    return true;
}

std::vector<int> SolitaireBoard::sandboxArrangeShape(const std::vector<int>& pileIndices, SandboxShape shape) {
    if (!isSandbox() || pileIndices.empty()) return {};
    std::vector<int> valid;
    for (int idx : pileIndices) {
        if (idx >= 0 && idx < static_cast<int>(piles_.size()) && !piles_[static_cast<size_t>(idx)].cards.empty()) {
            if (std::find(valid.begin(), valid.end(), idx) == valid.end()) {
                valid.push_back(idx);
            }
        }
    }
    if (valid.empty()) return {};

    sandboxPushUndo();

    // If a single multi-card stack is selected, deal/split its cards out into individual piles for the shape!
    if (valid.size() == 1 && piles_[static_cast<size_t>(valid[0])].cards.size() > 1) {
        const int srcIdx = valid[0];
        const float originX = piles_[static_cast<size_t>(srcIdx)].x;
        const float originY = piles_[static_cast<size_t>(srcIdx)].y;
        std::vector<Card> splitCards = std::move(piles_[static_cast<size_t>(srcIdx)].cards);
        piles_[static_cast<size_t>(srcIdx)].cards.clear();
        piles_[static_cast<size_t>(srcIdx)].fanDirX = 0.0f;
        piles_[static_cast<size_t>(srcIdx)].fanDirY = 0.0f;

        valid.clear();
        // Keep the first card in srcIdx (or create new piles if srcIdx is a template slot)
        piles_[static_cast<size_t>(srcIdx)].cards.push_back(splitCards[0]);
        valid.push_back(srcIdx);
        for (size_t k = 1; k < splitCards.size(); ++k) {
            Pile np{};
            np.type = PileType::Tableau;
            np.index = static_cast<uint8_t>(std::min<size_t>(255, piles_.size()));
            np.role = "sandbox";
            np.showSlot = false;
            np.x = originX;
            np.y = originY;
            np.fanDirX = 0.0f;
            np.fanDirY = 0.0f;
            np.cards.push_back(splitCards[k]);
            np.cards.back().x = originX;
            np.cards.back().y = originY;
            np.cards.back().elevation = 10.0f;
            piles_.push_back(std::move(np));
            valid.push_back(static_cast<int>(piles_.size()) - 1);
        }
    }

    const size_t N = valid.size();
    const float padLeft = std::max(28.0f, safeLeft_ + 24.0f);
    const float padTop = std::max(44.0f, safeTop_ + 36.0f);
    const float padRight = std::max(28.0f, safeRight_ + 24.0f);
    const float padBottom = std::max(64.0f, safeBottom_ + 56.0f);
    const float minX = padLeft;
    const float maxX = std::max(minX + 20.0f, viewportW_ - padRight - cardW_);
    const float minY = padTop;
    const float maxY = std::max(minY + 20.0f, viewportH_ - padBottom - cardH_);
    const float availW = std::max(cardW_, maxX - minX);
    const float availH = std::max(cardH_, maxY - minY);

    // Group centroid (nudged toward table center for large formations)
    float sumX = 0.0f, sumY = 0.0f;
    for (int idx : valid) {
        sumX += piles_[static_cast<size_t>(idx)].x + cardW_ * 0.5f;
        sumY += piles_[static_cast<size_t>(idx)].y + cardH_ * 0.5f;
    }
    const float tableCx = (minX + maxX + cardW_) * 0.5f;
    const float tableCy = (minY + maxY + cardH_) * 0.5f;
    const float blend = (N >= 10) ? 0.65f : 0.20f;
    const float centerX = (sumX / static_cast<float>(N)) * (1.0f - blend) + tableCx * blend;
    const float centerY = (sumY / static_cast<float>(N)) * (1.0f - blend) + tableCy * blend;

    int32_t nextZ = sandboxNextZIndex();

    if (shape == SandboxShape::Line) {
        const float idealStep = cardW_ * 1.08f;
        const float maxStep = (N > 1) ? (availW / static_cast<float>(N - 1)) : 0.0f;
        const float stepX = (N > 1) ? std::max(cardW_ * 0.22f, std::min(idealStep, maxStep)) : 0.0f;
        const float totalW = stepX * static_cast<float>(N > 0 ? N - 1 : 0);
        const float startX = std::clamp(centerX - (totalW + cardW_) * 0.5f, minX, std::max(minX, maxX - totalW));
        const float rowY = std::clamp(centerY - cardH_ * 0.5f, minY, maxY);
        for (size_t i = 0; i < N; ++i) {
            Pile& p = piles_[static_cast<size_t>(valid[i])];
            p.x = std::clamp(startX + static_cast<float>(i) * stepX, minX, maxX);
            p.y = rowY;
            p.angle = 0.0f;
            p.zIndex = nextZ++;
        }
    } else if (shape == SandboxShape::Arc) {
        const float totalArc = (N > 1) ? std::clamp(static_cast<float>(N - 1) * 0.13f, 0.28f, kPi * 0.82f) : 0.0f;
        const float perStep = (N > 1) ? (totalArc / static_cast<float>(N - 1)) : 1.0f;
        const float maxR = std::min(availW * 0.48f, availH * 0.85f);
        const float R = std::clamp((cardW_ * 0.62f) / std::max(0.08f, perStep), cardH_ * 1.1f, std::max(cardH_ * 1.2f, maxR));
        const float arcSag = R * (1.0f - std::cos(totalArc * 0.5f));
        const float pivotY = std::clamp(centerY, minY + cardH_ * 0.5f, maxY + cardH_ * 0.5f) + R - arcSag * 0.5f;
        const float clampedCx = std::clamp(centerX, minX + R * std::sin(totalArc * 0.5f) + cardW_ * 0.5f,
                                           std::max(minX + cardW_ * 0.5f, maxX - R * std::sin(totalArc * 0.5f) + cardW_ * 0.5f));
        for (size_t i = 0; i < N; ++i) {
            const float t = (N > 1) ? (static_cast<float>(i) / static_cast<float>(N - 1)) : 0.5f;
            const float theta = -totalArc * 0.5f + t * totalArc;
            Pile& p = piles_[static_cast<size_t>(valid[i])];
            p.x = std::clamp(clampedCx + R * std::sin(theta) - cardW_ * 0.5f, minX, maxX);
            p.y = std::clamp(pivotY - R * std::cos(theta) - cardH_ * 0.5f, minY, maxY);
            p.angle = theta * 0.85f;
            p.zIndex = nextZ++;
        }
    } else if (shape == SandboxShape::Circle) {
        const float maxR = std::min(availW, availH) * 0.44f;
        const float idealR = std::max(cardH_ * 0.90f, (static_cast<float>(N) * cardW_ * 0.62f) / (2.0f * kPi));
        const float R = std::min(idealR, std::max(cardH_ * 0.85f, maxR));
        const float cx = std::clamp(centerX, minX + R + cardW_ * 0.5f, std::max(minX + cardW_ * 0.5f, maxX - R + cardW_ * 0.5f));
        const float cy = std::clamp(centerY, minY + R + cardH_ * 0.5f, std::max(minY + cardH_ * 0.5f, maxY - R + cardH_ * 0.5f));
        for (size_t i = 0; i < N; ++i) {
            const float theta = -kPi * 0.5f + (2.0f * kPi * static_cast<float>(i)) / static_cast<float>(N);
            Pile& p = piles_[static_cast<size_t>(valid[i])];
            p.x = std::clamp(cx + R * std::cos(theta) - cardW_ * 0.5f, minX, maxX);
            p.y = std::clamp(cy + R * std::sin(theta) - cardH_ * 0.5f, minY, maxY);
            float ang = theta + kPi * 0.5f;
            while (ang > kPi) ang -= 2.0f * kPi;
            while (ang < -kPi) ang += 2.0f * kPi;
            p.angle = ang;
            p.zIndex = nextZ++;
        }
    } else if (shape == SandboxShape::Triangle) {
        size_t numRows = 0;
        size_t placed = 0;
        while (placed < N) {
            ++numRows;
            placed += numRows;
        }
        const float colStep = (numRows > 1) ? std::min(cardW_ * 1.08f, availW / static_cast<float>(numRows - 1)) : 0.0f;
        const float rowStep = (numRows > 1) ? std::min(cardH_ * 0.46f, availH / static_cast<float>(numRows - 1)) : 0.0f;
        const float totalH = rowStep * static_cast<float>(numRows > 0 ? numRows - 1 : 0);
        const float startY = std::clamp(centerY - (totalH + cardH_) * 0.5f, minY, std::max(minY, maxY - totalH));
        size_t idxCursor = 0;
        for (size_t r = 0; r < numRows && idxCursor < N; ++r) {
            const size_t rowCount = std::min(r + 1, N - idxCursor);
            const float rowW = colStep * static_cast<float>(rowCount > 0 ? rowCount - 1 : 0);
            const float rowStartX = std::clamp(centerX - (rowW + cardW_) * 0.5f, minX, std::max(minX, maxX - rowW));
            for (size_t c = 0; c < rowCount; ++c) {
                Pile& p = piles_[static_cast<size_t>(valid[idxCursor++])];
                p.x = std::clamp(rowStartX + static_cast<float>(c) * colStep, minX, maxX);
                p.y = std::clamp(startY + static_cast<float>(r) * rowStep, minY, maxY);
                p.angle = 0.0f;
                p.zIndex = nextZ++;
            }
        }
    } else if (shape == SandboxShape::Grid) {
        const float aspect = availW / std::max(1.0f, availH);
        const size_t cols = std::clamp<size_t>(static_cast<size_t>(std::ceil(std::sqrt(static_cast<double>(N) * aspect * 0.85))), 1, N);
        const size_t rows = (N + cols - 1) / cols;
        const float colStep = (cols > 1) ? std::min(cardW_ * 1.10f, availW / static_cast<float>(cols - 1)) : 0.0f;
        const float rowStep = (rows > 1) ? std::min(cardH_ * 1.08f, availH / static_cast<float>(rows - 1)) : 0.0f;
        const float totalW = colStep * static_cast<float>(cols - 1);
        const float totalH = rowStep * static_cast<float>(rows - 1);
        const float startX = std::clamp(centerX - (totalW + cardW_) * 0.5f, minX, std::max(minX, maxX - totalW));
        const float startY = std::clamp(centerY - (totalH + cardH_) * 0.5f, minY, std::max(minY, maxY - totalH));
        for (size_t i = 0; i < N; ++i) {
            const size_t r = i / cols;
            const size_t c = i % cols;
            Pile& p = piles_[static_cast<size_t>(valid[i])];
            p.x = std::clamp(startX + static_cast<float>(c) * colStep, minX, maxX);
            p.y = std::clamp(startY + static_cast<float>(r) * rowStep, minY, maxY);
            p.angle = 0.0f;
            p.zIndex = nextZ++;
        }
    } else { // Scatter
        const float spreadX = availW * 0.38f;
        const float spreadY = availH * 0.36f;
        for (size_t i = 0; i < N; ++i) {
            const float u1 = static_cast<float>(nextRandom() & 0xFFFFu) / 65535.0f;
            const float u2 = static_cast<float>(nextRandom() & 0xFFFFu) / 65535.0f;
            const float v1 = static_cast<float>(nextRandom() & 0xFFFFu) / 65535.0f;
            const float v2 = static_cast<float>(nextRandom() & 0xFFFFu) / 65535.0f;
            const float angU = static_cast<float>(nextRandom() & 0xFFFFu) / 65535.0f;
            const float nx = (u1 + u2) - 1.0f;
            const float ny = (v1 + v2) - 1.0f;
            Pile& p = piles_[static_cast<size_t>(valid[i])];
            p.x = std::clamp(centerX + nx * spreadX - cardW_ * 0.5f, minX, maxX);
            p.y = std::clamp(centerY + ny * spreadY - cardH_ * 0.5f, minY, maxY);
            p.angle = (angU * 2.0f - 1.0f) * kPi;
            p.zIndex = nextZ++;
        }
    }

    for (int idx : valid) {
        Pile& p = piles_[static_cast<size_t>(idx)];
        for (auto& c : p.cards) {
            c.elevation = 9.0f;
        }
    }

    updateCardTargets();
    sandboxRefreshHud();
    return valid;
}

int SolitaireBoard::sandboxSpawnDeck(bool jokersOnly) {
    if (!isSandbox()) return -1;
    size_t totalCards = 0;
    for (const auto& p : piles_) totalCards += p.cards.size();
    if (totalCards >= 260) return -1; // Soft safety cap (5 decks)

    sandboxPushUndo();

    const float padLeft = std::max(24.0f, safeLeft_ + 20.0f);
    const float padTop = std::max(24.0f, safeTop_ + 20.0f);
    const float maxX = std::max(padLeft, viewportW_ - std::max(24.0f, safeRight_ + 20.0f) - cardW_);
    const float maxY = std::max(padTop, viewportH_ - std::max(56.0f, safeBottom_ + 48.0f) - cardH_);

    // Find an open slot along the top shelf so newly added decks don't collide
    float spawnX = padLeft;
    float spawnY = padTop + 12.0f;
    for (int slot = 0; slot < 8; ++slot) {
        const float candX = std::clamp(padLeft + static_cast<float>(slot) * (cardW_ + 18.0f), padLeft, maxX);
        const float candY = std::clamp(padTop + 12.0f, padTop, maxY);
        bool occupied = false;
        for (const auto& p : piles_) {
            if (!p.cards.empty() && std::hypot(p.x - candX, p.y - candY) < cardW_ * 0.65f) {
                occupied = true;
                break;
            }
        }
        if (!occupied) {
            spawnX = candX;
            spawnY = candY;
            break;
        }
    }

    Pile np{};
    np.type = PileType::Tableau;
    np.index = static_cast<uint8_t>(std::min<size_t>(255, piles_.size()));
    np.role = "sandbox";
    np.showSlot = false;
    np.x = spawnX;
    np.y = spawnY;
    np.zIndex = sandboxNextZIndex();
    np.fanDirX = 0.0f;
    np.fanDirY = 0.0f;

    if (jokersOnly) {
        for (int j = 0; j < 2; ++j) {
            Card c{};
            c.id = sandboxNextCardId_++;
            c.suit = (j == 0) ? Suit::Spades : Suit::Hearts;
            c.rank = Rank::Ace;
            c.faceUp = true;
            c.flipAngle = kPi * 0.7f;
            c.x = spawnX;
            c.y = spawnY - 24.0f;
            c.elevation = 16.0f;
            c.addTag("joker");
            np.cards.push_back(c);
        }
        np.fanDirX = 1.0f;
        np.fanDirY = 0.0f;
        np.customFanStepUp = std::round(cardW_ * 0.35f);
    } else {
        std::vector<Card> fresh;
        fresh.reserve(52);
        for (uint8_t s = 0; s < 4; ++s) {
            for (uint8_t r = 1; r <= 13; ++r) {
                Card c{};
                c.id = sandboxNextCardId_++;
                c.suit = static_cast<Suit>(s);
                c.rank = static_cast<Rank>(r);
                c.faceUp = false;
                c.x = spawnX;
                c.y = spawnY - 24.0f;
                c.elevation = 14.0f;
                fresh.push_back(c);
            }
        }
        for (size_t i = fresh.size() - 1; i > 0; --i) {
            const size_t j = nextRandom() % (i + 1);
            std::swap(fresh[i], fresh[j]);
        }
        np.cards = std::move(fresh);
    }

    piles_.push_back(std::move(np));
    updateCardTargets();
    sandboxRefreshHud();
    return static_cast<int>(piles_.size()) - 1;
}

bool SolitaireBoard::sandboxGatherAll(bool shuffleAfter) {
    if (!isSandbox() || piles_.empty()) return false;
    sandboxPushUndo();

    const float padLeft = std::max(24.0f, safeLeft_ + 20.0f);
    const float padTop = std::max(24.0f, safeTop_ + 20.0f);

    Pile gathered{};
    gathered.type = PileType::Tableau;
    gathered.index = 0;
    gathered.role = "sandbox";
    gathered.showSlot = false;
    gathered.x = padLeft;
    gathered.y = padTop + 12.0f;
    gathered.angle = 0.0f;
    gathered.zIndex = 1;
    gathered.fanDirX = 0.0f;
    gathered.fanDirY = 0.0f;

    for (auto& p : piles_) {
        for (auto& c : p.cards) {
            c.faceUp = false;
            c.elevation = 10.0f;
            gathered.cards.push_back(c);
        }
    }
    if (shuffleAfter && gathered.cards.size() > 1) {
        for (size_t i = gathered.cards.size() - 1; i > 0; --i) {
            const size_t j = nextRandom() % (i + 1);
            std::swap(gathered.cards[i], gathered.cards[j]);
        }
    }

    piles_.clear();
    if (!gathered.cards.empty()) {
        piles_.push_back(std::move(gathered));
    }
    sandboxTemplateName_.clear();
    blackboard_.setStr("sandbox_template", "");
    updateCardTargets();
    sandboxRefreshHud();
    return true;
}

bool SolitaireBoard::sandboxLoadGameLayout(const SolitaireGameDef& templateDef, uint32_t layoutSeed) {
    if (!isSandbox()) return false;
    if (templateDef.id == "free_table" || templateDef.mechanic == "sandbox") {
        // Loading Free Table itself resets to the clean starter deck
        sandboxPushUndo();
        sandboxTemplateName_.clear();
        blackboard_.setStr("sandbox_template", "");
        sandboxGatherAll(true);
        return true;
    }

    SolitaireBoard temp;
    temp.setLayoutMode(layoutMode_);
    temp.setStockPosition(stockPosition_);
    temp.setSafeAreaInsets(safeTop_, safeRight_, safeBottom_, safeLeft_);
    temp.setCardDeviation(cardDeviation_);
    temp.newDeal(layoutSeed, templateDef);
    temp.computeLayout(viewportW_, viewportH_, true);

    if (temp.piles().empty()) return false;

    sandboxPushUndo();
    piles_.clear();
    cardW_ = temp.cardWidth();
    cardH_ = temp.cardHeight();

    uint8_t maxId = 51;
    int32_t fallbackZ = 1;
    for (const auto& tp : temp.piles()) {
        const bool isSlot = tp.showSlot && (tp.type == PileType::Foundation || tp.type == PileType::FreeCell ||
                                            tp.type == PileType::Stock || tp.type == PileType::Waste || tp.cards.empty());
        if (tp.cards.empty() && !isSlot) continue;

        Pile sp = tp;
        sp.type = PileType::Tableau;
        sp.allowPick = true;
        sp.allowDrop = true;
        sp.role = isSlot ? "sandbox_slot" : "sandbox";
        sp.showSlot = isSlot;
        if (sp.zIndex <= 0) sp.zIndex = fallbackZ;
        ++fallbackZ;

        // Convert Stock/Waste/Foundation non-fanned piles cleanly to tight stacks
        if (tp.type == PileType::Stock || tp.type == PileType::Foundation || tp.type == PileType::FreeCell) {
            sp.fanDirX = 0.0f;
            sp.fanDirY = 0.0f;
        }
        for (auto& c : sp.cards) {
            if (c.id > maxId) maxId = c.id;
            c.flipAngle = 0.0f;
            c.elevation = 8.0f;
            c.animDelaySec = 0.0f;
            c.dealSoundPending = false;
        }
        piles_.push_back(std::move(sp));
    }

    sandboxNextCardId_ = static_cast<uint8_t>(maxId + 1);
    sandboxLayoutInitialized_ = true;
    sandboxTemplateName_ = templateDef.name;
    blackboard_.setStr("sandbox_template", sandboxTemplateName_);
    updateCardTargets();
    sandboxRefreshHud();
    return true;
}

CardLayoutDoc SolitaireBoard::exportCardLayout(const std::string& name, bool includeCards) const {
    CardLayoutDoc doc{};
    doc.spec = "card-layout/1";
    doc.name = !name.empty() ? name
             : (!sandboxTemplateName_.empty() ? sandboxTemplateName_
             : (!activeDef_.name.empty() ? activeDef_.name : "Free Table Layout"));
    doc.mode = includeCards ? "snapshot" : "template";
    doc.fit = "uniform";
    doc.origin = "center";

    const float cw = std::max(1.0f, cardW_);
    const float ch = std::max(1.0f, cardH_);
    doc.cardAspect = ch / cw;
    doc.seats = 1;
    if (includeCards) {
        doc.seed = seed_;
    }

    // Compute bounding box of pile centers so exported coordinates are centered around (0, 0).
    float minCx = 1e9f, maxCx = -1e9f;
    float minCy = 1e9f, maxCy = -1e9f;
    int32_t nonJokerCount = 0;
    int32_t jokerCount = 0;
    for (const auto& p : piles_) {
        if (p.cards.empty() && !p.showSlot) continue;
        const float cx = p.x + cw * 0.5f;
        const float cy = p.y + ch * 0.5f;
        minCx = std::min(minCx, cx);
        maxCx = std::max(maxCx, cx);
        minCy = std::min(minCy, cy);
        maxCy = std::max(maxCy, cy);
        for (const auto& c : p.cards) {
            if (c.hasTag("joker")) ++jokerCount;
            else ++nonJokerCount;
        }
    }
    const float midCx = (minCx <= maxCx) ? (0.5f * (minCx + maxCx)) : (viewportW_ * 0.5f);
    const float midCy = (minCy <= maxCy) ? (0.5f * (minCy + maxCy)) : (viewportH_ * 0.5f);

    doc.decks = std::max(1, (nonJokerCount + 51) / 52);
    doc.jokers = jokerCount;

    doc.piles.reserve(piles_.size());
    for (size_t i = 0; i < piles_.size(); ++i) {
        const auto& p = piles_[i];
        if (p.cards.empty() && !p.showSlot) continue;

        CardLayoutPile cp{};
        cp.id = !p.id.empty() ? p.id : ("p" + std::to_string(i));
        if (p.role == "sandbox") {
            cp.role = "loose";
        } else if (p.role == "sandbox_slot") {
            cp.role = "tableau";
        } else if (!p.role.empty()) {
            cp.role = p.role;
        } else {
            switch (p.type) {
                case PileType::Stock:      cp.role = "stock"; break;
                case PileType::Waste:      cp.role = "waste"; break;
                case PileType::Foundation: cp.role = "foundation"; break;
                case PileType::FreeCell:   cp.role = "freecell"; break;
                case PileType::Tableau:
                default:                   cp.role = "tableau"; break;
            }
        }

        cp.x = (p.x + cw * 0.5f - midCx) / cw;
        cp.y = (p.y + ch * 0.5f - midCy) / cw;

        float deg = p.angle * (180.0f / kPi);
        while (deg > 180.0f) deg -= 360.0f;
        while (deg <= -180.0f) deg += 360.0f;
        cp.rot = deg;
        cp.z = p.zIndex;
        cp.slot = p.showSlot;

        const float dirLen = std::hypot(p.fanDirX, p.fanDirY);
        if (dirLen > 1e-4f && (p.type == PileType::Tableau || p.type == PileType::Waste)) {
            const float stepDown = (p.customFanStepDown > 0.0f ? p.customFanStepDown : p.fanOffsetDown) / cw;
            const float stepUp = (p.customFanStepUp > 0.0f ? p.customFanStepUp : p.fanOffsetUp) / cw;
            const float nx = p.fanDirX / dirLen;
            const float ny = p.fanDirY / dirLen;
            cp.fanDownX = nx * stepDown;
            cp.fanDownY = ny * stepDown;
            cp.fanUpX = nx * stepUp;
            cp.fanUpY = ny * stepUp;
        }

        if (includeCards) {
            cp.hasCards = true;
            cp.cards.reserve(p.cards.size());
            bool anyMeta = false;
            std::vector<CardLayoutCardMeta> meta;
            meta.reserve(p.cards.size());
            for (const auto& c : p.cards) {
                CardLayoutToken tok{};
                tok.suit = static_cast<uint8_t>(c.suit);
                tok.rank = static_cast<uint8_t>(c.rank);
                tok.faceUp = c.faceUp;
                tok.isJoker = c.hasTag("joker");
                cp.cards.push_back(tok);

                CardLayoutCardMeta m{};
                m.stats = c.stats;
                for (const auto& tg : c.tags) {
                    if (tg != "joker") m.tags.push_back(tg);
                }
                if (!m.stats.empty() || !m.tags.empty()) anyMeta = true;
                meta.push_back(std::move(m));
            }
            if (anyMeta) {
                cp.cardMeta = std::move(meta);
            }
        } else if (!p.cards.empty()) {
            cp.hasDeal = true;
            cp.deal.count = static_cast<int32_t>(p.cards.size());
            size_t upCount = 0;
            for (const auto& c : p.cards) {
                if (c.faceUp) ++upCount;
            }
            if (upCount == 0) {
                cp.deal.face = "down";
            } else if (upCount == p.cards.size()) {
                cp.deal.face = "up";
            } else if (upCount == 1 && p.cards.back().faceUp) {
                cp.deal.face = "top_up";
            } else {
                cp.deal.face = "pattern";
                cp.deal.pattern.reserve(p.cards.size());
                for (const auto& c : p.cards) {
                    cp.deal.pattern.push_back(c.faceUp ? 'U' : 'D');
                }
            }
        }

        doc.piles.push_back(std::move(cp));
    }

    return doc;
}

bool SolitaireBoard::sandboxLoadCardLayout(const CardLayoutDoc& doc, uint32_t dealSeed) {
    if (!isSandbox() || doc.piles.empty()) return false;

    const float aspect = std::clamp(doc.cardAspect, 0.5f, 3.0f);
    const float hw = 0.5f;
    const float hh = 0.5f * aspect;

    // 1. Compute exact rotated bounding box (in card-width units) including fanned extents.
    float minX = 1e9f, maxX = -1e9f;
    float minY = 1e9f, maxY = -1e9f;
    auto expandRotatedCard = [&](float cx, float cy, float rad) {
        const float ca = std::abs(std::cos(rad));
        const float sa = std::abs(std::sin(rad));
        const float ex = hw * ca + hh * sa;
        const float ey = hw * sa + hh * ca;
        minX = std::min(minX, cx - ex);
        maxX = std::max(maxX, cx + ex);
        minY = std::min(minY, cy - ey);
        maxY = std::max(maxY, cy + ey);
    };

    const bool useConcrete = doc.hasConcreteCards();
    int32_t totalTemplateCards = 0;
    for (const auto& cp : doc.piles) {
        const float rad = cp.rot * (kPi / 180.0f);
        expandRotatedCard(cp.x, cp.y, rad);

        int32_t count = 0;
        if (useConcrete && cp.hasCards) {
            count = static_cast<int32_t>(cp.cards.size());
        } else if (cp.hasDeal) {
            count = std::max(0, cp.deal.count);
            totalTemplateCards += count;
        }
        if (count > 1) {
            float fx = cp.x;
            float fy = cp.y;
            for (int32_t i = 0; i + 1 < count; ++i) {
                bool isUp = true;
                if (useConcrete && cp.hasCards && i < static_cast<int32_t>(cp.cards.size())) {
                    isUp = cp.cards[static_cast<size_t>(i)].faceUp;
                } else if (cp.hasDeal) {
                    if (cp.deal.face == "down") isUp = false;
                    else if (cp.deal.face == "top_up") isUp = (i == count - 1);
                    else if (cp.deal.face == "pattern" && i < static_cast<int32_t>(cp.deal.pattern.size())) {
                        isUp = (cp.deal.pattern[static_cast<size_t>(i)] == 'U' ||
                                cp.deal.pattern[static_cast<size_t>(i)] == 'u');
                    }
                }
                fx += isUp ? cp.fanUpX : cp.fanDownX;
                fy += isUp ? cp.fanUpY : cp.fanDownY;
            }
            expandRotatedCard(fx, fy, rad);
        }
    }

    if (minX > maxX || minY > maxY) {
        minX = -hw; maxX = hw;
        minY = -hh; maxY = hh;
    }

    // 2. Uniformly fit the bounding box inside the safe tabletop viewport.
    const float padLeft = std::max(28.0f, safeLeft_ + 20.0f);
    const float padRight = std::max(28.0f, safeRight_ + 20.0f);
    const float padTop = std::max(32.0f, safeTop_ + 24.0f);
    const float padBot = std::max(64.0f, safeBottom_ + 56.0f);
    const float availW = std::max(200.0f, viewportW_ - padLeft - padRight);
    const float availH = std::max(180.0f, viewportH_ - padTop - padBot);

    const float spanW = std::max(1.0f, maxX - minX);
    const float spanH = std::max(aspect, maxY - minY);
    const float fitCw = std::min(availW / spanW, availH / spanH);
    const float newCardW = std::round(std::clamp(fitCw, 44.0f, 118.0f));
    const float newCardH = std::round(newCardW * aspect);

    const float midX = 0.5f * (minX + maxX);
    const float midY = 0.5f * (minY + maxY);
    const float viewMidX = padLeft + availW * 0.5f;
    const float viewMidY = padTop + availH * 0.5f;

    // 3. Prepare shuffled template deck when loading a blueprint without concrete cards.
    std::vector<Card> templateDeck;
    size_t deckCursor = 0;
    if (!useConcrete && totalTemplateCards > 0) {
        const int32_t minDecks = std::max(1, (totalTemplateCards - std::max(0, doc.jokers) + 51) / 52);
        const int32_t numDecks = std::max(std::max(1, doc.decks), minDecks);
        const int32_t numJokers = std::max(0, doc.jokers);
        templateDeck.reserve(static_cast<size_t>(numDecks * 52 + numJokers));
        uint8_t idCounter = 0;
        for (int32_t d = 0; d < numDecks; ++d) {
            for (uint8_t s = 0; s < 4; ++s) {
                for (uint8_t r = 1; r <= 13; ++r) {
                    Card c{};
                    c.id = idCounter++;
                    c.suit = static_cast<Suit>(s);
                    c.rank = static_cast<Rank>(r);
                    c.faceUp = false;
                    templateDeck.push_back(c);
                }
            }
        }
        for (int32_t j = 0; j < numJokers; ++j) {
            Card c{};
            c.id = idCounter++;
            c.suit = (j % 2 == 0) ? Suit::Spades : Suit::Hearts;
            c.rank = Rank::Ace;
            c.faceUp = false;
            c.addTag("joker");
            templateDeck.push_back(c);
        }
        uint32_t rng = (dealSeed != 0u) ? dealSeed : ((doc.seed != 0u) ? doc.seed : seed_);
        if (rng == 0u) rng = 2026u;
        for (size_t i = templateDeck.size(); i > 1; --i) {
            const size_t j = static_cast<size_t>(mulberry32Next(rng) % static_cast<uint32_t>(i));
            std::swap(templateDeck[i - 1], templateDeck[j]);
        }
    }

    sandboxPushUndo();
    piles_.clear();
    cardW_ = newCardW;
    cardH_ = newCardH;

    uint8_t nextId = 0;
    int32_t fallbackZ = 1;
    piles_.reserve(doc.piles.size());

    for (size_t i = 0; i < doc.piles.size(); ++i) {
        const auto& cp = doc.piles[i];
        Pile sp{};
        sp.type = PileType::Tableau;
        sp.index = static_cast<uint8_t>(i);
        sp.id = cp.id;
        sp.allowPick = true;
        sp.allowDrop = true;
        sp.showSlot = cp.slot;
        sp.role = cp.slot ? "sandbox_slot" : "sandbox";
        sp.x = std::round(viewMidX + (cp.x - midX) * cardW_ - cardW_ * 0.5f);
        sp.y = std::round(viewMidY + (cp.y - midY) * cardW_ - cardH_ * 0.5f);
        sp.angle = cp.rot * (kPi / 180.0f);
        sp.zIndex = (cp.z != 0) ? cp.z : fallbackZ;
        ++fallbackZ;

        const float upLen = std::hypot(cp.fanUpX, cp.fanUpY);
        const float downLen = std::hypot(cp.fanDownX, cp.fanDownY);
        if (upLen > 1e-4f || downLen > 1e-4f) {
            const float refX = (upLen > 1e-4f) ? cp.fanUpX : cp.fanDownX;
            const float refY = (upLen > 1e-4f) ? cp.fanUpY : cp.fanDownY;
            const float refLen = std::hypot(refX, refY);
            sp.fanDirX = refX / refLen;
            sp.fanDirY = refY / refLen;
            if (upLen > 1e-4f) sp.customFanStepUp = std::max(4.0f, std::round(upLen * cardW_));
            if (downLen > 1e-4f) sp.customFanStepDown = std::max(4.0f, std::round(downLen * cardW_));
        } else {
            sp.fanDirX = 0.0f;
            sp.fanDirY = 0.0f;
        }

        if (useConcrete && cp.hasCards) {
            sp.cards.reserve(cp.cards.size());
            for (size_t ci = 0; ci < cp.cards.size(); ++ci) {
                const auto& tok = cp.cards[ci];
                Card c{};
                c.id = nextId++;
                c.suit = static_cast<Suit>(std::min<uint8_t>(3, tok.suit));
                c.rank = static_cast<Rank>(std::clamp<uint8_t>(tok.rank, 1, 13));
                c.faceUp = tok.faceUp;
                c.flipAngle = 0.0f;
                c.elevation = 8.0f;
                c.x = sp.x;
                c.y = sp.y - 18.0f;
                if (tok.isJoker) c.addTag("joker");
                if (ci < cp.cardMeta.size()) {
                    c.stats = cp.cardMeta[ci].stats;
                    for (const auto& tg : cp.cardMeta[ci].tags) c.addTag(tg);
                }
                sp.cards.push_back(std::move(c));
            }
        } else if (!useConcrete && cp.hasDeal && cp.deal.count > 0) {
            sp.cards.reserve(static_cast<size_t>(cp.deal.count));
            for (int32_t ci = 0; ci < cp.deal.count && deckCursor < templateDeck.size(); ++ci) {
                Card c = templateDeck[deckCursor++];
                c.id = nextId++;
                bool isUp = false;
                if (cp.deal.face == "up") isUp = true;
                else if (cp.deal.face == "top_up") isUp = (ci == cp.deal.count - 1);
                else if (cp.deal.face == "pattern" && ci < static_cast<int32_t>(cp.deal.pattern.size())) {
                    const char ch = cp.deal.pattern[static_cast<size_t>(ci)];
                    isUp = (ch == 'U' || ch == 'u');
                }
                c.faceUp = isUp;
                c.flipAngle = 0.0f;
                c.elevation = 8.0f;
                c.x = sp.x;
                c.y = sp.y - 18.0f;
                sp.cards.push_back(std::move(c));
            }
        }

        piles_.push_back(std::move(sp));
    }

    sandboxNextCardId_ = nextId;
    sandboxLayoutInitialized_ = true;
    sandboxTemplateName_ = !doc.name.empty() ? doc.name : "Custom Layout";
    blackboard_.setStr("sandbox_template", sandboxTemplateName_);
    updateCardTargets();
    sandboxRefreshHud();
    return true;
}

void SolitaireBoard::sandboxRefreshHud() {
    if (!isSandbox()) return;
    size_t totalCards = 0;
    size_t faceUpCards = 0;
    for (const auto& p : piles_) {
        totalCards += p.cards.size();
        for (const auto& c : p.cards) {
            if (c.faceUp) ++faceUpCards;
        }
    }

    BoardWidgetCard* card = nullptr;
    for (auto& wc : blackboard_.widgetCards) {
        if (wc.id == "free_table_tray") {
            card = &wc;
            break;
        }
    }
    if (!card) {
        BoardWidgetCard wc{};
        wc.id = "free_table_tray";
        wc.title = "FREE TABLE";
        wc.anchor = "top_right";
        blackboard_.widgetCards.push_back(std::move(wc));
        card = &blackboard_.widgetCards.back();
    }
    card->title = "FREE TABLE";
    card->anchor = "top_right";
    card->rows.clear();

    BoardCardRow rCards{};
    rCards.kind = BoardCardRow::Kind::KeyValue;
    rCards.label = "CARDS";
    rCards.value = std::to_string(totalCards) + " (" + std::to_string(faceUpCards) + " UP)";
    card->rows.push_back(rCards);

    BoardCardRow rPiles{};
    rPiles.kind = BoardCardRow::Kind::KeyValue;
    rPiles.label = "STACKS";
    rPiles.value = std::to_string(piles_.size());
    card->rows.push_back(rPiles);

    if (!sandboxTemplateName_.empty()) {
        BoardCardRow rTpl{};
        rTpl.kind = BoardCardRow::Kind::KeyValue;
        rTpl.label = "LAYOUT";
        rTpl.value = sandboxTemplateName_;
        card->rows.push_back(rTpl);
    }

    auto addBtn = [&](const char* label, const char* actionId) {
        BoardCardRow b{};
        b.kind = BoardCardRow::Kind::Button;
        b.label = label;
        b.actionId = actionId;
        card->rows.push_back(b);
    };
    addBtn("SAVE LAYOUT...", "sandbox:save_layout");
    addBtn("LOAD FILE...", "sandbox:load_file");
    addBtn("COPY JSON", "sandbox:copy_layout");
    addBtn("PASTE JSON", "sandbox:paste_layout");
    addBtn("GAME LAYOUTS...", "sandbox:load_layout");
    addBtn("+1 DECK (52)", "sandbox:add_deck");
    addBtn("+2 JOKERS", "sandbox:add_jokers");
    addBtn("GATHER ALL", "sandbox:gather_all");
    addBtn("SHUFFLE ALL", "sandbox:shuffle_all");
    addBtn("RESET TABLE", "sandbox:reset");
}

} // namespace solengine
