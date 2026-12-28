#include "solengine/solitaire_solver.hpp"
#include "solver/solver_common.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <mutex>
#include <queue>
#include <string>
#include <vector>

namespace solengine {

std::string formatCardNotation(Suit suit, Rank rank) {
    const char* suits[] = { "\xE2\x99\xA0", "\xE2\x99\xA5", "\xE2\x99\xA6", "\xE2\x99\xA3" };
    const char* ranks[] = { "", "A", "2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K" };
    uint8_t sIdx = static_cast<uint8_t>(suit) % 4;
    uint8_t rIdx = static_cast<uint8_t>(rank);
    if (rIdx < 1 || rIdx > 13) rIdx = 1;
    return std::string(ranks[rIdx]) + suits[sIdx];
}

std::string buildMoveNotation(const SolitaireBoard& board, const SolverMove& m) {
    const auto& piles = board.piles();
    if (m.action == SolverMove::Action::DrawStock) {
        if (!piles.empty() && piles[0].cards.empty() && piles.size() > 1 && !piles[1].cards.empty()) {
            return "Recycle Waste to Stock";
        }
        return "Draw from Stock";
    }

    if (m.action == SolverMove::Action::CardAction) {
        return m.actionId.empty() ? "Use Ability" : ("Use " + m.actionId);
    }

    if (m.action == SolverMove::Action::ClickCard) {
        if (m.fromPile < piles.size() && m.cardIndex < piles[m.fromPile].cards.size()) {
            const auto& c = piles[m.fromPile].cards[m.cardIndex];
            return "Activate " + formatCardNotation(c.suit, c.rank);
        }
        return "Activate Card";
    }

    if (m.action == SolverMove::Action::PairPyramid) {
        if (m.fromPile < piles.size() && !piles[m.fromPile].cards.empty()) {
            const auto& cA = piles[m.fromPile].cards.back();
            if (cA.rank == Rank::King) {
                return "Discard " + formatCardNotation(cA.suit, cA.rank);
            }
            if (m.secondFromPile < piles.size() && !piles[m.secondFromPile].cards.empty()) {
                const auto& cB = piles[m.secondFromPile].cards.back();
                return "Pair " + formatCardNotation(cA.suit, cA.rank) + " + " + formatCardNotation(cB.suit, cB.rank);
            }
        }
        return "Pair Pyramid Cards";
    }

    if (m.fromPile < piles.size() && m.toPile < piles.size()) {
        const auto& src = piles[m.fromPile];
        const auto& dst = piles[m.toPile];
        if (m.cardIndex < src.cards.size()) {
            const auto& lead = src.cards[m.cardIndex];
            std::string cardStr = formatCardNotation(lead.suit, lead.rank);
            if (src.cards.size() - m.cardIndex > 1) {
                cardStr += " (" + std::to_string(src.cards.size() - m.cardIndex) + " cards)";
            }

            if (dst.type == PileType::Foundation) {
                return cardStr + " -> Foundation";
            }
            if (dst.type == PileType::FreeCell) {
                return cardStr + " -> FreeCell";
            }
            if (dst.type == PileType::Tableau) {
                if (dst.cards.empty()) {
                    return cardStr + " -> Empty Column " + std::to_string(dst.index + 1);
                } else {
                    const auto& target = dst.cards.back();
                    return cardStr + " -> " + formatCardNotation(target.suit, target.rank);
                }
            }
        }
    }
    return "Move Card";
}

namespace {

using namespace solver_detail;

enum class SolverMechanic : uint8_t { Building, Clearing, Pairing };
enum class TableauBuildRule : uint8_t { AltColor, SameSuit, SameColor, DiffSuit, AnySuit, SameSuitUpDown, AltColorUpDown, AnySuitUpDown, Any, None };
enum class EmptyTableauRule : uint8_t { KingOnly, AnyCard, BaseMinus1, None };
enum class MoveGroupRule : uint8_t { SingleCard, OrderedRun, AnyFaceUp, WholeColumn };
enum class FoundationMode : uint8_t { SuitUp, CompletedRun, CanfieldWrap, DualUpDown, AltColorUp, RankUp };
enum class StockMode : uint8_t { None, WasteDraw, DealAllColumns, DealFirstNColumns, DealToFoundation };

struct GameRules {
    GameVariant variant{GameVariant::KlondikeDraw1};
    uint8_t decks{1};
    uint32_t targetFoundationCards{52};
    SolverMechanic mechanic{SolverMechanic::Building};
    TableauBuildRule tableauBuild{TableauBuildRule::AltColor};
    EmptyTableauRule emptyTableau{EmptyTableauRule::KingOnly};
    MoveGroupRule moveGroup{MoveGroupRule::OrderedRun};
    FoundationMode foundationMode{FoundationMode::SuitUp};
    StockMode stockMode{StockMode::WasteDraw};
    uint8_t stockDrawCount{1};
    bool allowStockRecycle{true};
    uint8_t maxStockRecycles{3};
    bool requireNonEmptyBeforeStockDeal{false};
    bool blockStockWhenWasteNonEmpty{false};
    bool dealToReserveOnly{false};
    bool hasFreeCells{false};
    bool freeCellsNoDrop{false};
    uint64_t reserveMask{0};
    bool reserveKingOnly{false};
    bool reserveToFoundationOnly{false};
    bool autoRefillFromReserve{false};
    bool autoRefillFromWaste{false};
    bool autoRefillFromStockOnly{false};
    bool shiftLeftOnEmpty{false};
    bool uskGatherRedeal{false};
    bool antaresSplit{false};
    bool demonsSplit{false};
    uint8_t maxTableauSize{0};
    bool emptySingleOnly{false};
    bool shrinkingDraw{false};
    bool pickSameSuit{false};
    bool pickSameColor{false};
    bool completedRunAltColor{false};
    bool floradoraKings{false};
    uint8_t anyDropPile{255};
    uint8_t anyDropPileMax{0};
    bool dynamicBase{false};
    bool firstFoundationFromReserve{false};
    bool strategyPhase{false};
    bool allowWasteDropOnly{false};
    bool wasteToTableauOnly{false};
    bool emptyWasteOnly{false};
    bool blockWasteToFoundation{false};
    uint8_t downFoundationStart{6};
    bool triPeaksGraph{false};
    bool hasBlockingGraph{false};
    std::array<uint64_t, 64> blockingMask{};
    bool wrapRanks{false};
    bool kingDeadEnd{false};
    bool isOpenInfo{false};
    uint8_t canfieldBaseRank{1};
    bool clubUpperTrio{false};
    bool suitMatchedFreeCells{false};
    bool unlimitedSeqMove{false};
    bool hasFixedFoundationBases{false};
    uint8_t fixedFoundationBases[4]{0, 0, 0, 0};
    bool rittenhouseSpatial{false};
    bool skippyCells{false};
    bool bastilleUnlock{false};
    bool intermentTomb{false};
    bool leprechaunUnlock{false};
    bool reverseKlondike{false};
    bool aceHigh{false};
    bool rankDualUpDown{false};
    bool gatherRedealOnEmpty{false};
    bool terraceAltColorFnd{false};
    bool threeWasteDeal{false};
    bool winOnFourAltRuns{false};
    bool pyramidSum12{false};
    bool bigBerthaKings{false};
    bool zerlineMode{false};
    bool doubleLengthFnd{false};
    bool unionSquareMode{false};
    bool singleSparkMode{false};
    bool gothamWaste{false};
    bool aceyTableauSlots{false};
    bool deucesAndQueens{false};
    bool stripteaseMode{false};
    bool junctionPiquet{false};
    bool doverMode{false};
    bool winOnFourSuitRuns{false};
    bool flowSupermove{false};
    bool wadingPoolReserves{false};
    bool pittStock{false};
    bool trapdoorStock{false};
    bool bavarianMode{false};
    bool circleNineMode{false};
    bool foursomeMode{false};
    bool dutchMode{false};
    bool reservesAlhambra{false};
};

CompactBoard fromSolitaireBoard(const SolitaireBoard& board) {
    CompactBoard cb{};
    const auto& piles = board.piles();
    cb.numPiles = static_cast<uint8_t>(std::min(piles.size(), kMaxPiles));
    for (size_t p = 0; p < cb.numPiles; ++p) {
        cb.piles[p].type = piles[p].type;
        cb.piles[p].count = 0;
        for (const auto& c : piles[p].cards) {
            cb.piles[p].push_back(CompactCard(c.suit, c.rank, c.faceUp));
        }
    }
    return cb;
}

GameRules extractGameRules(const SolitaireBoard& board) {
    GameRules rules{};
    const auto& def = board.activeGameDef();
    rules.variant = board.variant();
    rules.decks = def.decks > 0 ? def.decks : (board.isSpider() ? 2 : 1);
    uint32_t boardCards = 0;
    for (const auto& p : board.piles()) boardCards += static_cast<uint32_t>(p.cards.size());
    rules.targetFoundationCards = (boardCards > 0) ? boardCards : (static_cast<uint32_t>(rules.decks) * 52u);

    // 1. Core mechanic
    if (def.mechanic == "pairing" || board.isPyramidGame()) {
        rules.mechanic = SolverMechanic::Pairing;
    } else if (def.mechanic == "clearing" || board.isGolf() || def.layout == "tripeaks" || def.layout == "radial_clock") {
        rules.mechanic = SolverMechanic::Clearing;
    } else {
        rules.mechanic = SolverMechanic::Building;
    }

    // 2. Foundation mode
    if (def.foundationMode == "completed_run" || (def.foundationMode.empty() && board.isSpider())) {
        rules.foundationMode = FoundationMode::CompletedRun;
    } else if (def.foundationMode == "canfield_wrap" || def.layout == "canfield") {
        rules.foundationMode = FoundationMode::CanfieldWrap;
    } else if (def.foundationMode == "dual_updown") {
        rules.foundationMode = FoundationMode::DualUpDown;
        const int fStart = (def.freecells > 0 && def.layout != "canfield") ? def.freecells : 2;
        rules.downFoundationStart = static_cast<uint8_t>(fStart + (def.foundations / 2));
    } else if (def.foundationMode == "alt_color_up") {
        rules.foundationMode = FoundationMode::AltColorUp;
    } else if (def.foundationMode == "rank_up") {
        rules.foundationMode = FoundationMode::RankUp;
    } else {
        rules.foundationMode = FoundationMode::SuitUp;
    }

    // 3. Tableau building, empty-slot fill, and group movement traits
    if (def.tableauBuild == "alt_color") rules.tableauBuild = TableauBuildRule::AltColor;
    else if (def.tableauBuild == "same_suit") rules.tableauBuild = TableauBuildRule::SameSuit;
    else if (def.tableauBuild == "same_color") rules.tableauBuild = TableauBuildRule::SameColor;
    else if (def.tableauBuild == "diff_suit") rules.tableauBuild = TableauBuildRule::DiffSuit;
    else if (def.tableauBuild == "any_suit") rules.tableauBuild = TableauBuildRule::AnySuit;
    else if (def.tableauBuild == "same_suit_updown") rules.tableauBuild = TableauBuildRule::SameSuitUpDown;
    else if (def.tableauBuild == "alt_color_updown") rules.tableauBuild = TableauBuildRule::AltColorUpDown;
    else if (def.tableauBuild == "any_suit_updown") rules.tableauBuild = TableauBuildRule::AnySuitUpDown;
    else if (def.tableauBuild == "any") rules.tableauBuild = TableauBuildRule::Any;
    else if (def.tableauBuild == "none") rules.tableauBuild = TableauBuildRule::None;
    else rules.tableauBuild = (rules.foundationMode == FoundationMode::CompletedRun) ? TableauBuildRule::AnySuit : TableauBuildRule::AltColor;
    rules.pickSameColor = (def.id == "tarantula");
    rules.completedRunAltColor = (def.id == "spidercells" || def.id == "trillium" || def.id == "lily" || def.id == "fair_maids" || def.id == "farmers_wife" || def.id == "microbe");
    rules.floradoraKings = (def.id == "floradora");
    rules.pickSameSuit = (def.id != "black_widow" && def.id != "tarantula" && def.id != "spidercells" && def.id != "trillium" && def.id != "lily" && def.id != "fair_maids" && def.id != "farmers_wife" && def.id != "microbe") &&
                         (def.id == "whitehead" || def.id == "smokey" || def.id == "spidike" || def.id == "freds_spider" || def.id == "incompatibility" || def.id == "lady_jane" || def.id == "waterloo" || def.id == "arabella" || def.id == "castle_mount" || def.id == "steve" || def.id == "little_napoleon" || def.id == "palace" || def.id == "gotham" || rules.tableauBuild == TableauBuildRule::SameSuit ||
                          rules.tableauBuild == TableauBuildRule::SameSuitUpDown ||
                          rules.foundationMode == FoundationMode::CompletedRun);

    if (def.emptyTableau == "any") rules.emptyTableau = EmptyTableauRule::AnyCard;
    else if (def.emptyTableau == "auto") { rules.emptyTableau = EmptyTableauRule::AnyCard; rules.autoRefillFromWaste = true; }
    else if (def.emptyTableau == "none") rules.emptyTableau = EmptyTableauRule::None;
    else if (def.emptyTableau == "king") rules.emptyTableau = EmptyTableauRule::KingOnly;
    else if (def.emptyTableau == "custom" && (def.id == "nine_across" || def.id == "agnes")) rules.emptyTableau = EmptyTableauRule::BaseMinus1;
    else rules.emptyTableau = (rules.variant == GameVariant::FreeCell || rules.foundationMode == FoundationMode::CompletedRun) ? EmptyTableauRule::AnyCard : EmptyTableauRule::KingOnly;

    if (def.moveGroup == "single") rules.moveGroup = MoveGroupRule::SingleCard;
    else if (def.moveGroup == "any_face_up") rules.moveGroup = MoveGroupRule::AnyFaceUp;
    else if (def.moveGroup == "whole_column") rules.moveGroup = MoveGroupRule::WholeColumn;
    else rules.moveGroup = MoveGroupRule::OrderedRun;

    // 4. Stock dealing & recycle traits
    if (def.stockDealMode == "none") {
        rules.stockMode = StockMode::None;
    } else if (def.stockDealMode == "deal_to_foundation") {
        rules.stockMode = StockMode::DealToFoundation;
    } else if (def.stockDealMode == "deal_first_n_columns") {
        rules.stockMode = StockMode::DealFirstNColumns;
        rules.stockDrawCount = static_cast<uint8_t>(std::max<int32_t>(1, def.stockDealCount));
    } else if (def.stockDealMode == "deal_to_all_columns") {
        if (def.stockDealCount > 0 && def.stockDealCount < static_cast<int32_t>(def.tableaus)) {
            rules.stockMode = StockMode::DealFirstNColumns;
            rules.stockDrawCount = static_cast<uint8_t>(def.stockDealCount);
        } else {
            rules.stockMode = StockMode::DealAllColumns;
            rules.requireNonEmptyBeforeStockDeal = ((rules.foundationMode == FoundationMode::CompletedRun && def.id != "beetle" && def.id != "kiev" && def.id != "sevastopol" && def.id != "trillium" && def.id != "lily") || def.id == "freds_spider" || def.id == "incompatibility");
        }
    } else {
        rules.stockMode = StockMode::WasteDraw;
        rules.stockDrawCount = static_cast<uint8_t>(std::clamp<int32_t>(
            def.stockDealCount > 0 ? def.stockDealCount : ((rules.variant == GameVariant::KlondikeDraw3) ? 3 : 1), 1, 3));
        rules.allowStockRecycle = (def.maxRedeals != 0);
        rules.maxStockRecycles = (def.maxRedeals > 0) ? static_cast<uint8_t>(def.maxRedeals)
                               : ((def.maxRedeals < 0) ? static_cast<uint8_t>(6) : static_cast<uint8_t>(0));
    }

    // 5. Auxiliary orthogonal traits
    rules.hasFreeCells = (rules.variant == GameVariant::FreeCell) || (def.freecells > 0 && rules.foundationMode != FoundationMode::CanfieldWrap);
    rules.triPeaksGraph = (def.layout == "tripeaks");
    rules.wrapRanks = def.wrapRanks || rules.triPeaksGraph || def.layout == "radial_clock";
    rules.kingDeadEnd = def.kingDeadEnd;
    rules.isOpenInfo = (def.visibility == "open") || (def.tableauAllFaceUp && def.stockDealMode == "none");

    // Precompute generic OBB spatial blocking bitmask for procedural layered clearing games (e.g. TriPeaks Infinite, Black Hole Infinite)
    if (rules.mechanic == SolverMechanic::Clearing && !rules.triPeaksGraph && board.hasScriptConfigure()) {
        const auto& piles = board.piles();
        const size_t nPiles = std::min<size_t>(piles.size(), 64u);
        for (size_t i = 0; i < nPiles; ++i) {
            if (piles[i].type != PileType::Tableau || piles[i].cards.empty()) continue;
            const size_t topIdx = piles[i].cards.size() - 1;
            uint64_t mask = 0;
            for (size_t j = 0; j < nPiles; ++j) {
                if (j == i || piles[j].type != PileType::Tableau || piles[j].cards.empty()) continue;
                if (ScriptRuleEngine::isCardBlockedByPile(piles, i, topIdx, j, board.cardWidth(), board.cardHeight())) {
                    mask |= (1ULL << j);
                }
            }
            if (mask != 0) {
                rules.blockingMask[i] = mask;
                rules.hasBlockingGraph = true;
            }
        }
    }

    if (rules.foundationMode == FoundationMode::CanfieldWrap) {
        const auto& piles = board.piles();
        if (piles.size() > 2 && !piles[2].cards.empty()) {
            rules.canfieldBaseRank = static_cast<uint8_t>(piles[2].cards[0].rank);
        } else if (def.id == "nine_across" || def.id == "chessboard" || def.id == "lasker" || def.id == "duchess" || def.id == "selective_castle" || def.id == "castles_end") {
            rules.canfieldBaseRank = 0;
            rules.dynamicBase = true;
            if (def.id == "castles_end") rules.hasFreeCells = true;
        } else {
            rules.canfieldBaseRank = static_cast<uint8_t>(std::clamp(board.blackboard().getInt("BASE_RANK", 1), 1, 13));
        }
        if (def.layout == "canfield") {
            rules.reserveMask = (1ULL << 6);
            rules.autoRefillFromReserve = true;
        }
    }

    // Per-variant native traits for embedded reserves, caps, and auto-refill
    auto setRange = [&](int a, int b) {
        for (int z = a; z <= b && z < 64; ++z) rules.reserveMask |= (1ULL << z);
    };
    if (def.id == "chameleon") { setRange(9, 9); rules.autoRefillFromReserve = true; rules.autoRefillFromWaste = true; }
    else if (def.id == "acme" || def.id == "storehouse") { setRange(10, 10); rules.autoRefillFromReserve = true; rules.autoRefillFromWaste = true; }
    else if (def.id == "double_canfield" || def.id == "variegated_canfield") { setRange(15, 15); rules.autoRefillFromReserve = true; rules.autoRefillFromWaste = true; }
    else if (def.id == "american_toad") { setRange(18, 18); rules.autoRefillFromReserve = true; rules.autoRefillFromWaste = true; }
    else if (def.id == "eagle_wing") { setRange(14, 14); rules.autoRefillFromReserve = true; rules.autoRefillFromWaste = true; rules.maxTableauSize = 3; }
    else if (def.id == "duchess") { setRange(10, 13); rules.firstFoundationFromReserve = true; rules.dynamicBase = true; }
    else if (def.id == "gate") { setRange(14, 15); rules.autoRefillFromReserve = true; rules.autoRefillFromWaste = true; }
    else if (def.id == "batsford" || def.id == "batsford_again") { setRange(20, 20); rules.reserveKingOnly = true; }
    else if (def.id == "raglan") { setRange(15, 15); }
    else if (def.id == "brigade") { setRange(13, 13); }
    else if (def.id == "yukonic_plague") { setRange(11, 11); }
    else if (def.id == "agnes") { setRange(13, 19); rules.stockMode = StockMode::DealAllColumns; rules.dealToReserveOnly = true; rules.requireNonEmptyBeforeStockDeal = false; }
    else if (def.id == "king_albert" || def.id == "queen_victoria" || def.id == "stonewall" || def.id == "phoenix" || def.id == "arizona" || def.id == "applegate" || def.id == "wildflower" || def.id == "northwest_territory" || def.id == "klondike_territory") { rules.freeCellsNoDrop = true; rules.hasFreeCells = false; }
    else if (def.id == "martha") { rules.emptySingleOnly = true; }
    else if (def.id == "eight_by_eight") { rules.emptySingleOnly = true; rules.shrinkingDraw = true; }
    else if (def.id == "congress" || def.id == "corona" || def.id == "quadrangle" || def.id == "red_and_black" || def.id == "fortunes_favor" || def.id == "preference" || def.id == "blockade" || def.id == "kingdom") { rules.autoRefillFromWaste = true; }
    else if (def.id == "grandfather" || def.id == "double_line") { rules.allowWasteDropOnly = true; rules.maxTableauSize = 2; rules.autoRefillFromWaste = true; }
    else if (def.id == "strategy") { rules.strategyPhase = true; rules.allowWasteDropOnly = true; rules.blockStockWhenWasteNonEmpty = true; }
    else if (def.id == "frog" || def.id == "fly" || def.id == "fanny") { setRange(15, 15); rules.allowWasteDropOnly = true; rules.blockStockWhenWasteNonEmpty = true; }
    else if (def.id == "sly_fox") { rules.allowWasteDropOnly = true; rules.blockStockWhenWasteNonEmpty = true; rules.blockWasteToFoundation = true; }
    else if (def.id == "lady_betty") { rules.allowWasteDropOnly = true; rules.blockStockWhenWasteNonEmpty = true; }
    else if (def.id == "corner_suite") { rules.wasteToTableauOnly = true; }
    else if (def.id == "haystack") { rules.anyDropPile = 15; }
    else if (def.id == "needle") { rules.anyDropPile = 15; rules.anyDropPileMax = 18; }
    else if (def.id == "pitchfork") { setRange(15, 15); }
    else if (def.id == "jacks_in_the_box") { rules.hasFreeCells = true; }
    else if (def.id == "astrocyte") { rules.stockMode = StockMode::DealAllColumns; rules.requireNonEmptyBeforeStockDeal = true; rules.hasFreeCells = true; }
    else if (def.id == "colorado") { rules.allowWasteDropOnly = true; rules.blockStockWhenWasteNonEmpty = true; rules.autoRefillFromStockOnly = true; }
    else if (def.id == "shamrocks") { rules.maxTableauSize = 3; }
    else if (def.id == "moving_left" || def.id == "souter") { rules.shiftLeftOnEmpty = true; }
    else if (def.id == "duke") { setRange(10, 13); }
    else if (def.id == "candike") { setRange(13, 13); rules.autoRefillFromReserve = true; rules.autoRefillFromWaste = false; }
    else if (def.id == "little_gate") { setRange(10, 11); rules.autoRefillFromReserve = true; rules.autoRefillFromWaste = false; }
    else if (def.id == "triple_canfield") { setRange(14, 14); rules.autoRefillFromReserve = true; rules.autoRefillFromWaste = false; }
    else if (def.id == "quadruple_canfield") { setRange(18, 18); rules.autoRefillFromReserve = true; rules.autoRefillFromWaste = false; }
    else if (def.id == "gnat") { setRange(10, 15); rules.allowWasteDropOnly = true; rules.blockStockWhenWasteNonEmpty = true; }
    else if (def.id == "housefly") { setRange(12, 17); rules.allowWasteDropOnly = true; rules.blockStockWhenWasteNonEmpty = true; }
    else if (def.id == "club") { rules.clubUpperTrio = true; }
    else if (def.id == "four_colours") { rules.suitMatchedFreeCells = true; rules.unlimitedSeqMove = true; }
    else if (def.id == "long_tail") { rules.anyDropPile = 11; rules.stockMode = StockMode::DealFirstNColumns; rules.stockDrawCount = 5; rules.requireNonEmptyBeforeStockDeal = false; }
    else if (def.id == "anno_domini") { rules.hasFixedFoundationBases = true; rules.fixedFoundationBases[0] = 3; rules.fixedFoundationBases[1] = 1; rules.fixedFoundationBases[2] = 3; rules.fixedFoundationBases[3] = 7; }
    else if (def.id == "rittenhouse") { rules.rittenhouseSpatial = true; }
    else if (def.id == "skippy") { rules.skippyCells = true; }
    else if (def.id == "bastille_day") { setRange(18, 19); rules.bastilleUnlock = true; }
    else if (def.id == "interment") { setRange(18, 23); rules.autoRefillFromStockOnly = true; rules.autoRefillFromWaste = false; rules.intermentTomb = true; }
    else if (def.id == "leprechaun") { setRange(18, 25); rules.stockMode = StockMode::DealFirstNColumns; rules.stockDrawCount = 8; rules.requireNonEmptyBeforeStockDeal = false; rules.leprechaunUnlock = true; }
    else if (def.id == "double_kingsley") { rules.reverseKlondike = true; }
    else if (def.id == "swiss") { rules.aceHigh = true; }
    else if (def.id == "mutual_acquaintance") { rules.rankDualUpDown = true; rules.gatherRedealOnEmpty = true; rules.allowStockRecycle = true; rules.maxStockRecycles = 1; }
    else if (def.id == "toni") { rules.gatherRedealOnEmpty = true; rules.allowStockRecycle = true; rules.maxStockRecycles = 2; }
    else if (def.id == "empress_of_italy") { setRange(29, 29); rules.reserveToFoundationOnly = true; rules.autoRefillFromWaste = true; rules.terraceAltColorFnd = true; }
    else if (def.id == "admirals_patience") { setRange(29, 29); rules.reserveToFoundationOnly = true; rules.autoRefillFromWaste = true; }
    else if (def.id == "madame") { setRange(24, 24); rules.reserveToFoundationOnly = true; rules.autoRefillFromWaste = true; rules.terraceAltColorFnd = true; }
    else if (def.id == "senate") { setRange(14, 21); rules.stockMode = StockMode::DealAllColumns; rules.dealToReserveOnly = true; rules.requireNonEmptyBeforeStockDeal = false; }
    else if (def.id == "senate_plus") { setRange(15, 22); rules.stockMode = StockMode::DealAllColumns; rules.dealToReserveOnly = true; rules.requireNonEmptyBeforeStockDeal = false; }
    else if (def.id == "agnes_two") { setRange(20, 29); rules.stockMode = StockMode::DealAllColumns; rules.dealToReserveOnly = true; rules.requireNonEmptyBeforeStockDeal = false; }
    else if (def.id == "three_pirates") { setRange(20, 22); rules.threeWasteDeal = true; }
    else if (def.id == "four_stacks") { rules.winOnFourAltRuns = true; }
    else if (def.id == "pyramid_dozen") { rules.pyramidSum12 = true; }
    else if (def.id == "big_bertha") { rules.freeCellsNoDrop = true; rules.hasFreeCells = false; rules.bigBerthaKings = true; }
    else if (def.id == "zerline") { rules.zerlineMode = true; rules.hasFreeCells = true; }
    else if (def.id == "gloucestershire") { setRange(14, 14); rules.doubleLengthFnd = true; }
    else if (def.id == "union_square") { rules.unionSquareMode = true; }
    else if (def.id == "single_spark") { setRange(14, 14); rules.singleSparkMode = true; }
    else if (def.id == "gotham") { rules.gothamWaste = true; rules.blockStockWhenWasteNonEmpty = true; }
    else if (def.id == "acey_and_kingsley") { setRange(10, 11); rules.rankDualUpDown = true; rules.autoRefillFromStockOnly = true; rules.aceyTableauSlots = true; }
    else if (def.id == "deuces_and_queens") { setRange(10, 11); rules.deucesAndQueens = true; }
    else if (def.id == "striptease") { rules.stripteaseMode = true; rules.targetFoundationCards = 48; }
    else if (def.id == "junction") { rules.junctionPiquet = true; }
    else if (def.id == "dover") { setRange(18, 20); rules.doverMode = true; rules.dynamicBase = true; rules.foundationMode = FoundationMode::CanfieldWrap; }
    else if (def.id == "flow") { rules.winOnFourSuitRuns = true; rules.flowSupermove = true; }
    else if (def.id == "wave_motion") { setRange(3, 10); rules.winOnFourSuitRuns = true; }
    else if (def.id == "wading_pool") { rules.winOnFourSuitRuns = true; rules.wadingPoolReserves = true; }
    else if (def.id == "pitt_the_younger") { setRange(20, 20); rules.reserveToFoundationOnly = true; rules.pittStock = true; }
    else if (def.id == "trapdoor_spider") { setRange(20, 29); rules.trapdoorStock = true; }
    else if (def.id == "bavarian") { rules.bavarianMode = true; rules.maxTableauSize = 13; }
    else if (def.id == "circle_nine") { rules.circleNineMode = true; rules.allowWasteDropOnly = true; }
    else if (def.id == "foursome") { rules.mechanic = SolverMechanic::Building; rules.foursomeMode = true; rules.hasFreeCells = true; rules.stockMode = StockMode::DealFirstNColumns; rules.stockDrawCount = 6; }
    else if (def.id == "dutch_solitaire") { rules.dutchMode = true; }
    else if (def.id == "reserves") { setRange(8, 11); rules.reservesAlhambra = true; rules.allowStockRecycle = true; rules.maxStockRecycles = 2; }
    else if (def.id == "usk") { rules.uskGatherRedeal = true; rules.stockMode = StockMode::WasteDraw; rules.allowStockRecycle = true; rules.maxStockRecycles = 1; }
    else if (def.id == "antares") { rules.antaresSplit = true; rules.tableauBuild = TableauBuildRule::AltColor; rules.emptyTableau = EmptyTableauRule::AnyCard; rules.moveGroup = MoveGroupRule::AnyFaceUp; }
    else if (def.id == "demons_and_thieves") { rules.demonsSplit = true; rules.reserveMask |= (1ULL << 10); rules.tableauBuild = TableauBuildRule::AltColor; rules.emptyTableau = EmptyTableauRule::AnyCard; rules.moveGroup = MoveGroupRule::AnyFaceUp; }
    else if (def.id == "mamy_susan") { setRange(20, 20); rules.reserveToFoundationOnly = true; }
    else if (def.id == "munger" || def.id == "mystique") { setRange(13, 13); }
    else if (def.id == "napoleons_shoulder") { rules.emptyWasteOnly = true; }
    return rules;
}

// ============================================================================
// Fast Stateless Hashing & State Evaluation
// ============================================================================

uint64_t computeBoardHash(const CompactBoard& board) {
    uint64_t h = 14695981039346656037ULL;
    auto hashByte = [&h](uint8_t b) {
        h ^= b;
        h *= 1099511628211ULL;
    };

    uint8_t freeCellCards[8];
    uint8_t fcCount = 0;

    for (size_t pIdx = 0; pIdx < board.numPiles; ++pIdx) {
        const auto& p = board.piles[pIdx];

        if (p.type == PileType::FreeCell) {
            if (p.empty()) {
                if (fcCount < 8) freeCellCards[fcCount++] = 0;
            } else {
                const auto& c = p.back();
                uint8_t val = (static_cast<uint8_t>(c.rank()) & 0x0F) |
                              ((static_cast<uint8_t>(c.suit()) & 0x03) << 4);
                if (fcCount < 8) freeCellCards[fcCount++] = val;
            }
            continue;
        }

        hashByte(static_cast<uint8_t>(p.type));
        hashByte(p.count);

        if (p.type == PileType::Foundation) {
            if (!p.empty()) {
                const auto& c = p.back();
                hashByte(static_cast<uint8_t>(c.suit()));
                hashByte(static_cast<uint8_t>(c.rank()));
            }
            continue;
        }

        for (size_t i = 0; i < p.count; ++i) {
            hashByte(p.cards[i].raw);
        }
    }

    if (fcCount > 0) {
        std::sort(freeCellCards, freeCellCards + fcCount);
        for (uint8_t i = 0; i < fcCount; ++i) {
            hashByte(freeCellCards[i]);
        }
    }

    return h;
}

bool isVictory(const CompactBoard& b, const GameRules& rules) noexcept {
    if (rules.winOnFourAltRuns) {
        int complete = 0;
        for (size_t p = 0; p < b.numPiles; ++p) {
            const auto& pile = b.piles[p];
            if (pile.type != PileType::Tableau || pile.count != 13 || pile.cards[0].rank() != Rank::King) continue;
            bool ok = true;
            for (size_t i = 0; i < 12; ++i) {
                if (isRedSuit(pile.cards[i].suit()) == isRedSuit(pile.cards[i + 1].suit()) ||
                    static_cast<int>(pile.cards[i].rank()) != static_cast<int>(pile.cards[i + 1].rank()) + 1) {
                    ok = false;
                    break;
                }
            }
            if (ok) ++complete;
        }
        return complete == 4;
    }
    if (rules.winOnFourSuitRuns) {
        int complete = 0;
        for (size_t p = 0; p < b.numPiles; ++p) {
            const auto& pile = b.piles[p];
            if (pile.type != PileType::Tableau) continue;
            if (pile.empty()) continue;
            if (pile.count != 13 || pile.cards[0].rank() != Rank::King) return false;
            for (size_t i = 0; i < 12; ++i) {
                if (pile.cards[i].suit() != pile.cards[i + 1].suit() ||
                    static_cast<int>(pile.cards[i].rank()) != static_cast<int>(pile.cards[i + 1].rank()) + 1) {
                    return false;
                }
            }
            ++complete;
        }
        return complete == 4;
    }
    if (rules.bavarianMode && b.numPiles >= 12) {
        if (!b.piles[11].empty() || !b.piles[10].empty()) return false;
        int full = 0;
        for (size_t p = 0; p <= 9; ++p) {
            if (b.piles[p].count == 13) ++full;
            else if (!b.piles[p].empty()) return false;
        }
        return full == 8;
    }
    if (rules.stripteaseMode) {
        uint32_t f = 0;
        for (size_t p = 2; p <= 7 && p < b.numPiles; ++p) f += b.piles[p].count;
        return f == 48u;
    }
    if (rules.mechanic == SolverMechanic::Pairing) {
        const size_t pyrBase = 3;
        for (size_t i = 0; i < 28 && (pyrBase + i) < b.numPiles; ++i) {
            if (!b.piles[pyrBase + i].empty()) return false;
        }
        return true;
    }
    if (rules.mechanic == SolverMechanic::Clearing) {
        for (size_t i = 0; i < b.numPiles; ++i) {
            if (b.piles[i].type == PileType::Tableau && !b.piles[i].empty()) return false;
        }
        return true;
    }
    uint32_t foundationCards = 0;
    for (size_t i = 0; i < b.numPiles; ++i) {
        if (b.piles[i].type == PileType::Foundation) {
            foundationCards += static_cast<uint32_t>(b.piles[i].count);
        }
    }
    return foundationCards == rules.targetFoundationCards;
}

int evaluateHeuristic(const CompactBoard& board, const GameRules& rules) {
    if (isVictory(board, rules)) {
        return 1000000;
    }

    if (rules.winOnFourAltRuns) {
        int score = 0;
        for (size_t p = 0; p < board.numPiles; ++p) {
            const auto& pile = board.piles[p];
            if (pile.type != PileType::Tableau) continue;
            if (pile.empty()) {
                score += 80;
            } else {
                if (pile.cards[0].rank() == Rank::King) score += 160;
                int run = 1;
                for (size_t i = 0; i + 1 < pile.count; ++i) {
                    if (isRedSuit(pile.cards[i].suit()) != isRedSuit(pile.cards[i + 1].suit()) &&
                        static_cast<int>(pile.cards[i].rank()) == static_cast<int>(pile.cards[i + 1].rank()) + 1) {
                        ++run;
                        score += 140 + run * 18;
                    } else {
                        run = 1;
                        score -= 220;
                    }
                }
                if (pile.count == 13 && run == 13 && pile.cards[0].rank() == Rank::King) score += 5000;
            }
        }
        return score;
    }

    if (rules.winOnFourSuitRuns) {
        int score = 0;
        for (size_t p = 0; p < board.numPiles; ++p) {
            const auto& pile = board.piles[p];
            if (pile.type != PileType::Tableau) continue;
            if (pile.empty()) {
                score += 80;
            } else {
                if (pile.cards[0].rank() == Rank::King) score += 160;
                int run = 1;
                for (size_t i = 0; i + 1 < pile.count; ++i) {
                    if (pile.cards[i].suit() == pile.cards[i + 1].suit() &&
                        static_cast<int>(pile.cards[i].rank()) == static_cast<int>(pile.cards[i + 1].rank()) + 1) {
                        ++run;
                        score += 140 + run * 18;
                    } else {
                        run = 1;
                        score -= 220;
                    }
                }
                if (pile.count == 13 && run == 13 && pile.cards[0].rank() == Rank::King) score += 5000;
            }
        }
        return score;
    }

    if (rules.bavarianMode && board.numPiles >= 12) {
        int score = (104 - static_cast<int>(board.piles[11].count) - static_cast<int>(board.piles[10].count)) * 200;
        for (size_t p = 0; p <= 9; ++p) {
            const int sz = static_cast<int>(board.piles[p].count);
            if (sz == 13) score += 900;
            else if (sz == 0) score += 90;
            else score += sz * 22;
        }
        return score;
    }

    if (rules.foursomeMode && board.numPiles > 12) {
        int score = static_cast<int>(board.piles[2].count) * 600 - static_cast<int>(board.piles[0].count) * 15;
        int rankCnt[14]{};
        for (size_t z = 9; z <= 12; ++z) {
            if (board.piles[z].empty()) score += 45;
            else ++rankCnt[static_cast<int>(board.piles[z].back().rank())];
        }
        for (int r = 1; r <= 13; ++r) {
            if (rankCnt[r] >= 2) score += rankCnt[r] * rankCnt[r] * 90;
        }
        for (size_t z = 3; z <= 8; ++z) {
            if (board.piles[z].empty()) score += 60;
        }
        return score;
    }

    if (rules.mechanic == SolverMechanic::Pairing) {
        int pyrRemaining = 0;
        for (size_t p = 0; p < board.numPiles; ++p) {
            if (board.piles[p].type == PileType::Tableau) {
                pyrRemaining += static_cast<int>(board.piles[p].count);
            }
        }
        return (28 - pyrRemaining) * 200;
    }

    if (rules.mechanic == SolverMechanic::Clearing) {
        int tabRemaining = 0;
        int deepPenalty = 0;
        for (size_t p = 0; p < board.numPiles; ++p) {
            if (board.piles[p].type == PileType::Tableau) {
                const int cnt = static_cast<int>(board.piles[p].count);
                tabRemaining += cnt;
                if (rules.isOpenInfo && cnt > 1) {
                    deepPenalty += cnt * cnt * 12;
                }
            }
        }
        return (52 - tabRemaining) * 200 - deepPenalty;
    }

    if (rules.foundationMode == FoundationMode::CompletedRun) {
        int completedFoundations = 0;
        int runScore = 0;
        int offSuitLinks = 0;
        int kingBases = 0;
        int breakpoints = 0;
        int faceDownCount = 0;
        int stockCount = 0;
        int emptyCols = 0;

        for (size_t p = 0; p < board.numPiles; ++p) {
            const auto& pile = board.piles[p];
            if (pile.type == PileType::Stock) {
                stockCount += static_cast<int>(pile.count);
            } else if (pile.type == PileType::Foundation) {
                completedFoundations += static_cast<int>(pile.count / 13);
            } else if (pile.type == PileType::Tableau) {
                if (pile.empty()) {
                    ++emptyCols;
                } else {
                    if (pile.cards[0].faceUp() && pile.cards[0].rank() == Rank::King) {
                        ++kingBases;
                    }
                    int curRun = 1;
                    for (size_t i = 0; i < pile.count; ++i) {
                        if (!pile.cards[i].faceUp()) {
                            ++faceDownCount;
                            curRun = 0;
                        } else if (i + 1 < pile.count && pile.cards[i + 1].faceUp()) {
                            const int rA = static_cast<int>(pile.cards[i].rank());
                            const int rB = static_cast<int>(pile.cards[i + 1].rank());
                            const bool linkOk = rules.completedRunAltColor
                                ? (isRedSuit(pile.cards[i].suit()) != isRedSuit(pile.cards[i + 1].suit()))
                                : (pile.cards[i].suit() == pile.cards[i + 1].suit());
                            if (rA == rB + 1 && linkOk) {
                                curRun = (curRun > 0 ? curRun : 1) + 1;
                            } else {
                                if (curRun >= 2) {
                                    runScore += curRun * 110 + curRun * curRun * 28;
                                }
                                curRun = 1;
                                if (rA == rB + 1) {
                                    ++offSuitLinks;
                                } else {
                                    ++breakpoints;
                                }
                            }
                        }
                    }
                    if (curRun >= 2) {
                        runScore += curRun * 110 + curRun * curRun * 28;
                    }
                }
            }
        }
        const int emptyWt = rules.isOpenInfo ? 950 : 600;
        const int stockBonus = (rules.decks >= 2) ? (stockCount * 35) : (stockCount * 15);
        return completedFoundations * 10000 + runScore + offSuitLinks * 35 +
               emptyCols * emptyWt + kingBases * 180 + stockBonus -
               faceDownCount * 220 - breakpoints * 45;
    }

    if (rules.circleNineMode && board.numPiles > 11) {
        int score = static_cast<int>(board.piles[2].count) * 600 - static_cast<int>(board.piles[0].count) * 90 - static_cast<int>(board.piles[1].count) * 20;
        const int fTop = board.piles[2].empty() ? 0 : static_cast<int>(board.piles[2].back().rank());
        for (size_t p = 3; p <= 11; ++p) {
            const auto& pile = board.piles[p];
            if (pile.empty()) { score += 50; continue; }
            for (size_t k = 1; k < pile.count; ++k) {
                const int rP = static_cast<int>(pile.cards[k - 1].rank());
                const int rK = static_cast<int>(pile.cards[k].rank());
                const int dP = (fTop > 0) ? ((rP - fTop + 13) % 13) : rP;
                const int dK = (fTop > 0) ? ((rK - fTop + 13) % 13) : rK;
                if (dK <= dP) score += 25;
                else score -= 180;
            }
        }
        return score;
    }

    // Waste-drop-only / Sir Tommy family (Strategy, Frog, Fly, Sly Fox)
    if (rules.allowWasteDropOnly) {
        int score = 0;
        int stockCount = 0;
        for (size_t p = 0; p < board.numPiles; ++p) {
            const auto& pile = board.piles[p];
            if (pile.type == PileType::Foundation) {
                score += static_cast<int>(pile.count) * 500;
            } else if (pile.type == PileType::Stock) {
                stockCount += static_cast<int>(pile.count);
            } else if (pile.type == PileType::Waste) {
                score -= static_cast<int>(pile.count) * 10;
            } else if (pile.type == PileType::Tableau) {
                if ((rules.reserveMask & (1ULL << p)) != 0) {
                    score -= static_cast<int>(pile.count) * 120;
                    continue;
                }
                if (pile.empty()) {
                    score += 20;
                    continue;
                }
                if (rules.foundationMode == FoundationMode::SuitUp) {
                    if (pile.cards[0].rank() == Rank::King) {
                        score += 25;
                    }
                    uint16_t minRankBySuit[4] = {15, 15, 15, 15};
                    for (size_t k = 0; k < pile.count; ++k) {
                        const int rK = static_cast<int>(pile.cards[k].rank());
                        const int sK = static_cast<int>(pile.cards[k].suit()) & 3;
                        if (k > 0) {
                            const int rP = static_cast<int>(pile.cards[k - 1].rank());
                            const int sP = static_cast<int>(pile.cards[k - 1].suit()) & 3;
                            if (rK < rP) {
                                score += 20 + (14 - (rP - rK)) * 3 + ((sK == sP) ? 25 : 0);
                            } else if (rK == rP) {
                                score += 15;
                            } else {
                                score -= 220 + (rK - rP) * 10;
                            }
                        }
                        if (rK > static_cast<int>(minRankBySuit[sK])) {
                            score -= (rules.decks == 1) ? 5000 : 250;
                        } else if (rK < static_cast<int>(minRankBySuit[sK])) {
                            minRankBySuit[sK] = static_cast<uint16_t>(rK);
                        }
                    }
                } else if (rules.foundationMode == FoundationMode::RankUp) {
                    if (pile.cards[0].rank() == Rank::King) {
                        score += 25;
                    }
                    for (size_t k = 1; k < pile.count; ++k) {
                        const int rK = static_cast<int>(pile.cards[k].rank());
                        const int rP = static_cast<int>(pile.cards[k - 1].rank());
                        if (rK < rP) {
                            score += 20 + (14 - (rP - rK)) * 3;
                        } else if (rK == rP) {
                            score += 15;
                        } else {
                            score -= 220 + (rK - rP) * 10;
                        }
                    }
                } else if (rules.foundationMode == FoundationMode::DualUpDown) {
                    // For Sly Fox: reward keeping low cards descending (for up-foundations) and high cards ascending (for down-foundations)
                    for (size_t k = 1; k < pile.count; ++k) {
                        const int rK = static_cast<int>(pile.cards[k].rank());
                        const int rP = static_cast<int>(pile.cards[k - 1].rank());
                        const int sK = static_cast<int>(pile.cards[k].suit()) & 3;
                        const int sP = static_cast<int>(pile.cards[k - 1].suit()) & 3;
                        const int distK = std::min(rK - 1, 13 - rK);
                        const int distP = std::min(rP - 1, 13 - rP);
                        if (distK <= distP) {
                            score += 25 + ((sK == sP) ? 25 : 0);
                        } else {
                            score -= 220 + ((sK == sP) ? 60 : 0);
                        }
                    }
                }
            }
        }
        // Always reward advancing deeper through the stock over stalling at shallow depth
        score -= stockCount * 250;
        return score;
    }

    // Classic Foundation Games (Klondike, FreeCell, Yukon, Forty Thieves, Baker's, etc.)
    int foundationCards = 0;
    int faceDownCards = 0;
    int wasteCards = 0;
    int emptyColumns = 0;
    int emptyFreeCells = 0;
    int tableauSequences = 0;

    for (size_t p = 0; p < board.numPiles; ++p) {
        const auto& pile = board.piles[p];
        if (pile.type == PileType::Foundation) {
            foundationCards += static_cast<int>(pile.count);
        } else if (pile.type == PileType::Waste) {
            wasteCards += static_cast<int>(pile.count);
        } else if (pile.type == PileType::FreeCell) {
            if (pile.empty()) ++emptyFreeCells;
        } else if (pile.type == PileType::Tableau) {
            if (pile.empty()) {
                ++emptyColumns;
            } else {
                for (size_t i = 0; i < pile.count; ++i) {
                    if (!pile.cards[i].faceUp()) {
                        ++faceDownCards;
                    } else if (i + 1 < pile.count && pile.cards[i + 1].faceUp()) {
                        const auto& cA = pile.cards[i];
                        const auto& cB = pile.cards[i + 1];
                        if (static_cast<int>(cA.rank()) == static_cast<int>(cB.rank()) + 1) {
                            if (cA.suit() == cB.suit()) {
                                tableauSequences += (rules.tableauBuild == TableauBuildRule::SameSuit) ? 3 : 2;
                            } else if (rules.tableauBuild == TableauBuildRule::AnySuit) {
                                tableauSequences += 1;
                            } else if (rules.tableauBuild != TableauBuildRule::SameSuit && isRedSuit(cA.suit()) != isRedSuit(cB.suit())) {
                                tableauSequences += 2;
                            }
                        }
                    }
                }
            }
        }
    }

    const int fdWeight = (rules.moveGroup == MoveGroupRule::AnyFaceUp && rules.decks >= 2) ? 220 : 80;
    int reservePenalty = 0;
    if (rules.aceyTableauSlots && board.numPiles > 11) {
        reservePenalty = static_cast<int>(board.piles[10].count + board.piles[11].count) * 180;
    } else if (rules.reservesAlhambra && board.numPiles > 13) {
        reservePenalty = static_cast<int>(board.piles[8].count + board.piles[9].count + board.piles[10].count + board.piles[11].count) * 180 + static_cast<int>(board.piles[13].count) * 15;
    } else if (rules.dutchMode && board.numPiles > 12) {
        reservePenalty = static_cast<int>(board.piles[12].count) * 20;
    }
    return (foundationCards * 400) + (emptyColumns * 120) + (emptyFreeCells * 80) +
           (tableauSequences * 30) - (faceDownCards * fdWeight) - (wasteCards * 12) - reservePenalty -
           (rules.anyDropPile < board.numPiles ? static_cast<int>(board.piles[rules.anyDropPile].count) * 45 : 0);
}

// Fast sound deadlock detector for waste-drop-only games (Strategy, Frog, Fly, Sly Fox).
// Simulates draining all reachable cards to foundations assuming any still-unplaced card
// (in stock/waste/reserve) is freely available. If some placed tableau card can still never
// leave, the current piles contain an unbreakable cycle.
bool hasWasteDropDeadlock(const CompactBoard& b, const GameRules& rules) noexcept {
    if (!rules.allowWasteDropOnly || rules.circleNineMode) return false;
    if (rules.foundationMode == FoundationMode::RankUp) {
        uint8_t top[kMaxPiles]{};
        uint8_t tabIdxs[kMaxPiles]{};
        uint8_t tabCount = 0;
        uint16_t placedRemaining = 0;
        uint8_t freeRank[14]{};
        uint8_t fRank[8]{};
        uint8_t fCount = 0;
        for (size_t p = 0; p < b.numPiles; ++p) {
            const auto& pile = b.piles[p];
            if (pile.type == PileType::Foundation && fCount < 8) {
                fRank[fCount++] = pile.empty() ? 0 : static_cast<uint8_t>(pile.back().rank());
            } else if (pile.type == PileType::Stock || pile.type == PileType::Waste) {
                for (size_t k = 0; k < pile.count; ++k) {
                    const int r = static_cast<int>(pile.cards[k].rank());
                    if (r >= 1 && r <= 13) ++freeRank[r];
                }
            } else if (pile.type == PileType::Tableau && !pile.empty()) {
                tabIdxs[tabCount] = static_cast<uint8_t>(p);
                top[tabCount] = static_cast<uint8_t>(pile.count);
                placedRemaining += static_cast<uint16_t>(pile.count);
                ++tabCount;
            }
        }
        bool progress = true;
        while (progress && placedRemaining > 0) {
            progress = false;
            for (uint8_t t = 0; t < tabCount; ++t) {
                if (top[t] == 0) continue;
                const uint8_t r = static_cast<uint8_t>(b.piles[tabIdxs[t]].cards[top[t] - 1].rank());
                for (uint8_t i = 0; i < fCount; ++i) {
                    if (fRank[i] < 13 && r == fRank[i] + 1) {
                        ++fRank[i];
                        --top[t];
                        --placedRemaining;
                        progress = true;
                        break;
                    }
                }
            }
            if (!progress) {
                for (uint8_t i = 0; i < fCount; ++i) {
                    if (fRank[i] < 13 && freeRank[fRank[i] + 1] > 0) {
                        --freeRank[fRank[i] + 1];
                        ++fRank[i];
                        progress = true;
                    }
                }
            }
        }
        return placedRemaining > 0;
    }
    if (rules.foundationMode != FoundationMode::SuitUp &&
        rules.foundationMode != FoundationMode::DualUpDown) return false;

    uint8_t top[kMaxPiles]{};
    uint8_t tabIdxs[kMaxPiles]{};
    uint8_t tabCount = 0;
    uint16_t placedRemaining = 0;
    uint8_t freeCount[4][14]{};

    uint8_t fUp[4][2]{};
    uint8_t fUpCount[4]{};
    uint8_t fDn[4]{14, 14, 14, 14};

    for (size_t p = 0; p < b.numPiles; ++p) {
        const auto& pile = b.piles[p];
        if (pile.type == PileType::Foundation) {
            if (rules.foundationMode == FoundationMode::DualUpDown) {
                if (!pile.empty()) {
                    const int s = static_cast<int>(pile.back().suit()) & 3;
                    const uint8_t r = static_cast<uint8_t>(pile.back().rank());
                    if (p >= rules.downFoundationStart) fDn[s] = r;
                    else { fUp[s][0] = r; fUpCount[s] = 1; }
                }
            } else if (!pile.empty()) {
                const int s = static_cast<int>(pile.back().suit()) & 3;
                if (fUpCount[s] < 2) fUp[s][fUpCount[s]++] = static_cast<uint8_t>(pile.back().rank());
            }
        } else if (pile.type == PileType::Stock || pile.type == PileType::Waste) {
            for (size_t k = 0; k < pile.count; ++k) {
                const int s = static_cast<int>(pile.cards[k].suit()) & 3;
                const int r = static_cast<int>(pile.cards[k].rank());
                if (r >= 1 && r <= 13) ++freeCount[s][r];
            }
        } else if (pile.type == PileType::Tableau && !pile.empty()) {
            // Includes LIFO reserve piles (e.g. Frog/Fly) since they can only exit from the top
            tabIdxs[tabCount] = static_cast<uint8_t>(p);
            top[tabCount] = static_cast<uint8_t>(pile.count);
            placedRemaining += static_cast<uint16_t>(pile.count);
            ++tabCount;
        }
    }
    if (placedRemaining == 0) return false;

    const uint8_t maxFPerSuit = (rules.foundationMode == FoundationMode::DualUpDown) ? 1 : std::min<uint8_t>(rules.decks, 2);
    for (int s = 0; s < 4; ++s) {
        while (fUpCount[s] < maxFPerSuit) fUp[s][fUpCount[s]++] = 0;
    }

    bool progress = true;
    while (progress && placedRemaining > 0) {
        progress = false;
        // 1. Pop any exposed tableau/reserve top matching a needed foundation rank
        for (uint8_t t = 0; t < tabCount; ++t) {
            if (top[t] == 0) continue;
            const CompactCard& c = b.piles[tabIdxs[t]].cards[top[t] - 1];
            const int s = static_cast<int>(c.suit()) & 3;
            const uint8_t r = static_cast<uint8_t>(c.rank());
            bool popped = false;
            for (uint8_t i = 0; i < fUpCount[s]; ++i) {
                if (fUp[s][i] < 13 && r == fUp[s][i] + 1) {
                    ++fUp[s][i];
                    --top[t];
                    --placedRemaining;
                    popped = true;
                    progress = true;
                    break;
                }
            }
            if (!popped && rules.foundationMode == FoundationMode::DualUpDown) {
                if (fDn[s] > 1 && fDn[s] <= 13 && r == fDn[s] - 1) {
                    --fDn[s];
                    --top[t];
                    --placedRemaining;
                    progress = true;
                }
            }
        }
        // 2. If no exposed top matched, advance foundations using exact unplaced stock/waste copies
        if (!progress) {
            for (int s = 0; s < 4; ++s) {
                for (uint8_t i = 0; i < fUpCount[s]; ++i) {
                    if (fUp[s][i] < 13 && freeCount[s][fUp[s][i] + 1] > 0) {
                        --freeCount[s][fUp[s][i] + 1];
                        ++fUp[s][i];
                        progress = true;
                    }
                }
                if (rules.foundationMode == FoundationMode::DualUpDown) {
                    if (fDn[s] > 1 && fDn[s] <= 13 && freeCount[s][fDn[s] - 1] > 0) {
                        --freeCount[s][fDn[s] - 1];
                        --fDn[s];
                        progress = true;
                    }
                }
            }
        }
    }
    return placedRemaining > 0;
}

// ============================================================================
// Pyramid & Spider Specific Rules
// ============================================================================

bool isCardExposedInPyramid(const CompactBoard& b, size_t pileIdx) noexcept {
    if (pileIdx < 3 || pileIdx > 30) return false;
    if (b.piles[pileIdx].empty()) return false;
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
    if (child1 >= b.numPiles || child2 >= b.numPiles) return true;

    return b.piles[child1].empty() && b.piles[child2].empty();
}

bool isCardPlayableInPyramid(const CompactBoard& b, size_t pileIdx) noexcept {
    if (pileIdx >= b.numPiles) return false;
    if (b.piles[pileIdx].empty()) return false;
    if (pileIdx == 1) return true; // Top card of Waste
    if (pileIdx >= 3 && pileIdx <= 30) return isCardExposedInPyramid(b, pileIdx);
    if (pileIdx >= 31 && pileIdx <= 38) return true; // Top card of Giza reserve
    return false;
}

bool collectCompletedSpiderRuns(CompactBoard& b, bool altColor = false) {
    bool collectedAny = false;
    for (size_t tIdx = 0; tIdx < b.numPiles; ++tIdx) {
        if (b.piles[tIdx].type != PileType::Tableau) continue;
        CompactPile& tab = b.piles[tIdx];
        if (tab.count < 13) continue;
        const size_t n = tab.count;
        if (!tab.back().faceUp() || tab.back().rank() != Rank::Ace) continue;
        const Suit leadSuit = tab.back().suit();

        bool isRun = true;
        for (size_t i = 0; i < 13; ++i) {
            const CompactCard& c = tab.cards[n - 1 - i];
            if (!c.faceUp() || static_cast<int>(c.rank()) != static_cast<int>(i + 1)) {
                isRun = false;
                break;
            }
            if (altColor) {
                if (i > 0 && isRedSuit(c.suit()) == isRedSuit(tab.cards[n - i].suit())) {
                    isRun = false;
                    break;
                }
            } else if (c.suit() != leadSuit) {
                isRun = false;
                break;
            }
        }
        if (!isRun) continue;

        int foundIdx = -1;
        for (size_t f = 0; f < b.numPiles; ++f) {
            if (b.piles[f].type == PileType::Foundation && b.piles[f].empty()) {
                foundIdx = static_cast<int>(f);
                break;
            }
        }
        if (foundIdx < 0) continue;

        CompactPile& found = b.piles[static_cast<size_t>(foundIdx)];
        for (size_t i = n - 13; i < n; ++i) {
            found.push_back(tab.cards[i]);
        }
        tab.count -= 13;

        if (!tab.empty() && !tab.back().faceUp()) {
            tab.back().setFaceUp(true);
        }
        collectedAny = true;
    }
    return collectedAny;
}

// ============================================================================
// Core Rule Verification & Move Execution on CompactBoard
// ============================================================================

bool canMoveCards(const CompactBoard& b, uint8_t fromPileIdx, size_t startCardIdx, uint8_t toPileIdx, const GameRules& rules) {
    if (fromPileIdx >= b.numPiles || toPileIdx >= b.numPiles || fromPileIdx == toPileIdx) {
        return false;
    }
    const CompactPile& src = b.piles[fromPileIdx];
    const CompactPile& dst = b.piles[toPileIdx];
    if (startCardIdx >= src.count) {
        return false;
    }

    const CompactCard& lead = src.cards[startCardIdx];
    if (!lead.faceUp()) {
        return false;
    }
    const size_t moveCount = src.count - startCardIdx;

    if (rules.mechanic == SolverMechanic::Pairing) {
        if (toPileIdx == 2) {
            if (moveCount != 1) return false;
            if (!isCardPlayableInPyramid(b, fromPileIdx)) return false;
            return lead.rank() == Rank::King;
        }
        if (!isCardPlayableInPyramid(b, fromPileIdx) || !isCardPlayableInPyramid(b, toPileIdx)) return false;
        if (dst.empty()) return false;
        const CompactCard& top = dst.back();
        return (static_cast<int>(lead.rank()) + static_cast<int>(top.rank()) == 13);
    }

    if (moveCount > 1 && src.type != PileType::Tableau) {
        return false;
    }

    if (rules.mechanic == SolverMechanic::Clearing) {
        if (src.type != PileType::Tableau || dst.type != PileType::Foundation || moveCount != 1) {
            return false;
        }
        if (startCardIdx != src.count - 1 || !lead.faceUp()) {
            return false;
        }
        if (rules.triPeaksGraph && fromPileIdx >= 2 && fromPileIdx <= 29) {
            const size_t idx = static_cast<size_t>(fromPileIdx - 2);
            if (idx < 18 && b.numPiles >= 30) {
                static constexpr uint8_t kChildren[18][2] = {
                    {3, 4}, {5, 6}, {7, 8},
                    {9, 10}, {10, 11}, {12, 13}, {13, 14}, {15, 16}, {16, 17},
                    {18, 19}, {19, 20}, {20, 21}, {21, 22}, {22, 23}, {23, 24}, {24, 25}, {25, 26}, {26, 27}
                };
                if (!b.piles[2 + kChildren[idx][0]].empty() || !b.piles[2 + kChildren[idx][1]].empty()) {
                    return false;
                }
            }
        } else if (rules.hasBlockingGraph && fromPileIdx < 64) {
            uint64_t mask = rules.blockingMask[fromPileIdx];
            for (size_t k = 0; mask != 0 && k < b.numPiles; ++k, mask >>= 1) {
                if ((mask & 1ULL) && !b.piles[k].empty()) {
                    return false;
                }
            }
        }
        if (rules.stripteaseMode) {
            if (src.count <= 1 || lead.rank() == Rank::Queen) return false;
            if (dst.empty()) return true;
            const int r1 = static_cast<int>(dst.back().rank());
            const int r2 = static_cast<int>(lead.rank());
            if ((r1 == 11 && r2 == 13) || (r1 == 13 && r2 == 11)) return true;
            if ((r1 == 13 && r2 == 1) || (r1 == 1 && r2 == 13)) return true;
            return (r2 == r1 + 1) || (r2 == r1 - 1);
        }
        if (dst.empty()) {
            return true;
        }
        const CompactCard& top = dst.back();
        const int movingRank = static_cast<int>(lead.rank());
        const int topRank = static_cast<int>(top.rank());
        if (rules.wrapRanks) {
            return (movingRank == topRank + 1) || (movingRank == topRank - 1) ||
                   (topRank == 13 && movingRank == 1) || (topRank == 1 && movingRank == 13);
        }
        if (rules.kingDeadEnd && top.rank() == Rank::King) {
            return false;
        }
        return (movingRank == topRank + 1) || (movingRank == topRank - 1);
    }

    // --- Unified Trait-Driven Building Rules ---
    const bool srcIsReserve = (rules.reserveMask & (1ULL << fromPileIdx)) != 0;
    const bool dstIsReserve = (rules.reserveMask & (1ULL << toPileIdx)) != 0;
    if (srcIsReserve && !rules.winOnFourSuitRuns && moveCount != 1) return false;
    if (dstIsReserve) {
        if (rules.reserveKingOnly) {
            return moveCount == 1 && lead.rank() == Rank::King && dst.count < 3;
        }
        return false;
    }

    auto getBaseRank = [&]() -> uint8_t {
        if (rules.canfieldBaseRank > 0 && !rules.dynamicBase) return rules.canfieldBaseRank;
        for (size_t p = 0; p < b.numPiles; ++p) {
            if (b.piles[p].type == PileType::Foundation && !b.piles[p].empty()) {
                return static_cast<uint8_t>(b.piles[p].cards[0].rank());
            }
        }
        return rules.dynamicBase ? 0 : rules.canfieldBaseRank;
    };
    auto allReservesEmpty = [&]() -> bool {
        uint64_t m = rules.reserveMask;
        while (m) {
            size_t bit = 0;
            uint64_t tmp = m;
            while ((tmp & 1ULL) == 0ULL) { tmp >>= 1; ++bit; }
            if (bit < b.numPiles && !b.piles[bit].empty()) return false;
            m &= (m - 1ULL);
        }
        return true;
    };

    // 1. Group-movement legality
    if (rules.demonsSplit && moveCount > 1) {
        if (fromPileIdx >= 11 && fromPileIdx <= 14) {
            for (size_t i = startCardIdx; i + 1 < src.count; ++i) {
                const CompactCard& upper = src.cards[i];
                const CompactCard& lower = src.cards[i + 1];
                if (isRedSuit(upper.suit()) == isRedSuit(lower.suit()) ||
                    static_cast<int>(upper.rank()) != static_cast<int>(lower.rank()) + 1) {
                    return false;
                }
            }
        } else if (fromPileIdx >= 15 && fromPileIdx <= 19) {
            for (size_t i = startCardIdx; i + 1 < src.count; ++i) {
                const CompactCard& upper = src.cards[i];
                const CompactCard& lower = src.cards[i + 1];
                if (upper.suit() != lower.suit() ||
                    static_cast<int>(upper.rank()) != static_cast<int>(lower.rank()) + 1) {
                    return false;
                }
            }
        } else {
            return false;
        }
    }
    if (rules.antaresSplit && fromPileIdx >= 8 && fromPileIdx <= 11 && moveCount > 1) {
        for (size_t i = startCardIdx; i + 1 < src.count; ++i) {
            const CompactCard& upper = src.cards[i];
            const CompactCard& lower = src.cards[i + 1];
            if (isRedSuit(upper.suit()) == isRedSuit(lower.suit()) ||
                static_cast<int>(upper.rank()) != static_cast<int>(lower.rank()) + 1) {
                return false;
            }
        }
        if (dst.type == PileType::Tableau) {
            size_t emptyFC = 0;
            size_t emptyLeft = 0;
            for (size_t p = 0; p <= 3 && p < b.numPiles; ++p) {
                if (b.piles[p].empty()) ++emptyFC;
            }
            for (size_t p = 8; p <= 11 && p < b.numPiles; ++p) {
                if (p != toPileIdx && b.piles[p].empty()) ++emptyLeft;
            }
            const size_t maxMovable = (emptyFC + 1) << std::min<size_t>(emptyLeft, 4);
            if (moveCount > maxMovable) return false;
        }
    }
    if (rules.moveGroup == MoveGroupRule::SingleCard && moveCount != 1) {
        return false;
    }
    if (rules.moveGroup == MoveGroupRule::WholeColumn && dst.type == PileType::Tableau &&
        src.type == PileType::Tableau && startCardIdx != 0) {
        return false;
    }
    if (rules.bastilleUnlock && fromPileIdx == 19) return false;
    if (rules.intermentTomb && fromPileIdx == 23) return false;
    if (rules.gothamWaste && fromPileIdx >= 18 && fromPileIdx <= 20 && moveCount != 1) return false;
    if (rules.anyDropPile < 64 && fromPileIdx == rules.anyDropPile && moveCount != 1) return false;
    if (rules.moveGroup == MoveGroupRule::OrderedRun && moveCount > 1) {
        const bool wrap = ((rules.foundationMode == FoundationMode::CanfieldWrap || rules.terraceAltColorFnd) && !rules.hasFreeCells && !rules.skippyCells);
        for (size_t i = startCardIdx; i + 1 < src.count; ++i) {
            const CompactCard& upper = src.cards[i];
            const CompactCard& lower = src.cards[i + 1];
            const int ur = (rules.aceHigh && upper.rank() == Rank::Ace) ? 14 : static_cast<int>(upper.rank());
            const int lr = (rules.aceHigh && lower.rank() == Rank::Ace) ? 14 : static_cast<int>(lower.rank());
            const bool rankOk = rules.reverseKlondike ? (lr == ur + 1) : (wrap ? (ur == (lr % 13) + 1) : (ur == lr + 1));
            if (!rankOk) return false;
            if (rules.pickSameSuit) {
                if (upper.suit() != lower.suit()) return false;
            } else if (rules.pickSameColor) {
                if (isRedSuit(upper.suit()) != isRedSuit(lower.suit())) return false;
            } else if (rules.completedRunAltColor) {
                if (isRedSuit(upper.suit()) == isRedSuit(lower.suit())) return false;
            } else if (rules.tableauBuild == TableauBuildRule::AltColor) {
                if (isRedSuit(upper.suit()) == isRedSuit(lower.suit())) return false;
            } else if (rules.tableauBuild == TableauBuildRule::SameColor) {
                if (isRedSuit(upper.suit()) != isRedSuit(lower.suit())) return false;
            } else if (rules.tableauBuild == TableauBuildRule::DiffSuit) {
                if (upper.suit() == lower.suit()) return false;
            }
        }
        if (rules.hasFreeCells && !rules.unlimitedSeqMove && rules.foundationMode != FoundationMode::CompletedRun && dst.type == PileType::Tableau) {
            size_t emptyFC = 0;
            size_t emptyOtherTab = 0;
            for (size_t p = 0; p < b.numPiles; ++p) {
                if (b.piles[p].type == PileType::FreeCell && b.piles[p].empty()) {
                    ++emptyFC;
                } else if (rules.emptyTableau != EmptyTableauRule::None && b.piles[p].type == PileType::Tableau && p != toPileIdx && b.piles[p].empty()) {
                    ++emptyOtherTab;
                }
            }
            const size_t shift = std::min<size_t>(emptyOtherTab, 10);
            const size_t maxMovable = (emptyFC + 1) << shift;
            if (moveCount > maxMovable) {
                return false;
            }
        }
    }

    // 2. Foundation destination rules
    if (dst.type == PileType::Foundation) {
        if (rules.foundationMode == FoundationMode::CompletedRun || rules.winOnFourSuitRuns || rules.winOnFourAltRuns || rules.foursomeMode) return false;
        if (moveCount != 1) return false;
        if (rules.blockWasteToFoundation && src.type == PileType::Waste) return false;
        if (rules.strategyPhase) {
            if (b.numPiles > 0 && !b.piles[0].empty()) return false;
            if (b.numPiles > 1 && b.piles[1].type == PileType::Waste && !b.piles[1].empty()) return false;
        }
        if (rules.terraceAltColorFnd) {
            const uint8_t br = getBaseRank();
            if (dst.empty()) return static_cast<uint8_t>(lead.rank()) == br;
            if (dst.count >= 13) return false;
            const CompactCard& top = dst.back();
            uint8_t nextR = static_cast<uint8_t>((static_cast<int>(top.rank()) % 13) + 1);
            return (isRedSuit(lead.suit()) != isRedSuit(top.suit())) && (static_cast<uint8_t>(lead.rank()) == nextR);
        }
        if (rules.reverseKlondike) {
            if (dst.empty()) return lead.rank() == Rank::King;
            const CompactCard& top = dst.back();
            return (lead.suit() == top.suit()) && (static_cast<int>(lead.rank()) == static_cast<int>(top.rank()) - 1);
        }
        if (rules.aceHigh) {
            const int lr = (lead.rank() == Rank::Ace) ? 14 : static_cast<int>(lead.rank());
            if (dst.empty()) return lr == 2;
            const CompactCard& top = dst.back();
            const int tr = (top.rank() == Rank::Ace) ? 14 : static_cast<int>(top.rank());
            return (lead.suit() == top.suit()) && (lr == tr + 1);
        }
        if (rules.floradoraKings) {
            if (toPileIdx == 10u) return lead.rank() == Rank::King;
            if (lead.rank() == Rank::King) return false;
        }
        if (rules.bigBerthaKings) {
            if (toPileIdx == 22u) return lead.rank() == Rank::King;
            if (lead.rank() == Rank::King) return false;
        }
        if (rules.zerlineMode) {
            if (dst.empty()) return lead.rank() == Rank::King;
            if (dst.count >= 13) return false;
            const CompactCard& top = dst.back();
            uint8_t nextR = static_cast<uint8_t>((static_cast<int>(top.rank()) % 13) + 1);
            return (lead.suit() == top.suit()) && (static_cast<uint8_t>(lead.rank()) == nextR);
        }
        if (rules.doubleLengthFnd) {
            if (dst.empty()) return lead.rank() == Rank::Ace;
            if (dst.count >= 26) return false;
            const CompactCard& top = dst.back();
            uint8_t nextR = static_cast<uint8_t>((static_cast<int>(top.rank()) % 13) + 1);
            return (lead.suit() == top.suit()) && (static_cast<uint8_t>(lead.rank()) == nextR);
        }
        if (rules.unionSquareMode) {
            if (dst.empty()) return lead.rank() == Rank::Ace;
            if (dst.count >= 26 || lead.suit() != dst.back().suit()) return false;
            const int fsz = static_cast<int>(dst.count);
            const int r = static_cast<int>(lead.rank());
            if (fsz < 13) return r == fsz + 1;
            if (fsz == 13) return r == 13;
            return r == 26 - fsz;
        }
        if (rules.singleSparkMode) {
            if (dst.empty()) return lead.rank() == Rank::King;
            const CompactCard& top = dst.back();
            return (lead.suit() == top.suit()) && (static_cast<int>(lead.rank()) == static_cast<int>(top.rank()) - 1);
        }
        if (rules.deucesAndQueens) {
            const int r = static_cast<int>(lead.rank());
            if (toPileIdx >= 2 && toPileIdx <= 5) {
                if (dst.empty()) return r == 2;
                if (dst.count >= 13) return false;
                return r == (static_cast<int>(dst.back().rank()) % 13) + 1;
            }
            if (toPileIdx >= 6 && toPileIdx <= 9) {
                if (dst.empty()) return r == 12;
                if (dst.count >= 13) return false;
                const int tr = static_cast<int>(dst.back().rank());
                const int exp = (tr == 1) ? 13 : (tr - 1);
                return r == exp;
            }
            return false;
        }
        if (rules.junctionPiquet) {
            const int r = static_cast<int>(lead.rank());
            if (dst.empty()) return r == 1;
            const CompactCard& top = dst.back();
            if (lead.suit() != top.suit()) return false;
            const int tr = static_cast<int>(top.rank());
            return (tr == 1) ? (r == 7) : (r == tr + 1);
        }
        if (rules.circleNineMode) {
            if (dst.empty()) return true;
            return static_cast<int>(lead.rank()) == (static_cast<int>(dst.back().rank()) % 13) + 1;
        }
        if (rules.dutchMode) {
            const int r = static_cast<int>(lead.rank());
            if (dst.empty()) return r == 1;
            const int tr = static_cast<int>(dst.back().rank());
            return (r == tr + 1) || (r == tr - 1);
        }
        if (rules.reservesAlhambra) {
            if (dst.empty()) return false;
            const CompactCard& top = dst.back();
            if (lead.suit() != top.suit()) return false;
            const int r = static_cast<int>(lead.rank());
            const int tr = static_cast<int>(top.rank());
            return (toPileIdx <= 3) ? (r == tr + 1) : (r == tr - 1);
        }
        if (rules.foundationMode == FoundationMode::CanfieldWrap) {
            if (rules.hasFixedFoundationBases && toPileIdx >= 2 && toPileIdx <= 5) {
                if (dst.empty()) return static_cast<uint8_t>(lead.rank()) == rules.fixedFoundationBases[toPileIdx - 2];
                const CompactCard& top = dst.back();
                uint8_t nextR = static_cast<uint8_t>((static_cast<int>(top.rank()) % 13) + 1);
                return (lead.suit() == top.suit()) && (static_cast<uint8_t>(lead.rank()) == nextR);
            }
            const uint8_t br = getBaseRank();
            if (dst.empty()) {
                if (br == 0) {
                    if (rules.firstFoundationFromReserve && !srcIsReserve) return false;
                    return true;
                }
                return static_cast<uint8_t>(lead.rank()) == br;
            }
            const CompactCard& top = dst.back();
            uint8_t nextR = static_cast<uint8_t>((static_cast<int>(top.rank()) % 13) + 1);
            return (lead.suit() == top.suit()) && (static_cast<uint8_t>(lead.rank()) == nextR);
        }
        if (rules.foundationMode == FoundationMode::DualUpDown) {
            if (rules.rittenhouseSpatial) {
                if (toPileIdx >= 2 && toPileIdx <= 5) {
                    if (fromPileIdx != toPileIdx + 8 && fromPileIdx != 14) return false;
                    return static_cast<int>(lead.rank()) == static_cast<int>(dst.count) + 1;
                }
                if (toPileIdx >= 6 && toPileIdx <= 9) {
                    if (fromPileIdx != toPileIdx + 9 && fromPileIdx != 14) return false;
                    return static_cast<int>(lead.rank()) == 13 - static_cast<int>(dst.count);
                }
                return false;
            }
            const bool isDown = (toPileIdx >= rules.downFoundationStart);
            if (dst.empty()) {
                if (isDown ? (lead.rank() != Rank::King) : (lead.rank() != Rank::Ace)) return false;
                if (!rules.rankDualUpDown) {
                    for (size_t f = 0; f < b.numPiles; ++f) {
                        if (f != toPileIdx && b.piles[f].type == PileType::Foundation &&
                            (f >= rules.downFoundationStart) == isDown &&
                            !b.piles[f].empty() && b.piles[f].cards[0].suit() == lead.suit()) {
                            return false;
                        }
                    }
                }
                return true;
            }
            const CompactCard& top = dst.back();
            if (!rules.rankDualUpDown && lead.suit() != top.suit()) return false;
            return isDown ? (static_cast<int>(lead.rank()) == static_cast<int>(top.rank()) - 1)
                          : (static_cast<int>(lead.rank()) == static_cast<int>(top.rank()) + 1);
        }
        if (rules.foundationMode == FoundationMode::AltColorUp) {
            if (rules.foundationMode == FoundationMode::RankUp) {
            if (dst.empty()) return lead.rank() == Rank::Ace;
            return static_cast<int>(lead.rank()) == static_cast<int>(dst.back().rank()) + 1;
        }
        if (dst.empty()) return lead.rank() == Rank::Ace;
            const CompactCard& top = dst.back();
            return (isRedSuit(lead.suit()) != isRedSuit(top.suit())) &&
                   (static_cast<int>(lead.rank()) == static_cast<int>(top.rank()) + 1);
        }
        if (rules.foundationMode == FoundationMode::RankUp) {
            if (dst.empty()) return lead.rank() == Rank::Ace;
            return static_cast<int>(lead.rank()) == static_cast<int>(dst.back().rank()) + 1;
        }
        if (dst.empty()) return lead.rank() == Rank::Ace;
        const CompactCard& top = dst.back();
        return (lead.suit() == top.suit()) &&
               (static_cast<int>(lead.rank()) == static_cast<int>(top.rank()) + 1);
    }

    // 3. FreeCell destination rules
    if (dst.type == PileType::FreeCell) {
        if ((rules.foundationMode == FoundationMode::CanfieldWrap && !rules.hasFreeCells) || rules.freeCellsNoDrop) return false;
        if (rules.dynamicBase && rules.hasFreeCells && getBaseRank() == 0) return false;
        if (rules.suitMatchedFreeCells && static_cast<size_t>(lead.suit()) != toPileIdx) return false;
        if (rules.zerlineMode && (fromPileIdx < 14 || fromPileIdx > 21)) return false;
        return moveCount == 1 && dst.empty();
    }

    // 4. Tableau destination rules
    if (dst.type == PileType::Tableau) {
        if (rules.reserveToFoundationOnly && srcIsReserve) return false;
        if (rules.clubUpperTrio && fromPileIdx >= 10 && fromPileIdx <= 12 && toPileIdx >= 13 && toPileIdx <= 20) return false;
        if (rules.skippyCells && toPileIdx >= 10 && toPileIdx <= 13) return moveCount == 1 && dst.empty();
        if (rules.gothamWaste && toPileIdx >= 18 && toPileIdx <= 20) return fromPileIdx == 1 && moveCount == 1;
        if (rules.aceyTableauSlots && toPileIdx >= 12 && toPileIdx <= 15) return fromPileIdx == 1 && moveCount == 1 && dst.empty();
        if (rules.wadingPoolReserves && toPileIdx >= 3 && toPileIdx <= 10 && moveCount != 1) return false;
        if (rules.flowSupermove && moveCount > 1) {
            size_t emp = 0;
            for (size_t p = 3; p <= 18 && p < b.numPiles; ++p) {
                if (p != toPileIdx && b.piles[p].empty()) ++emp;
            }
            const size_t cap = 1ULL << std::min<size_t>(emp, 4);
            if (moveCount > cap) return false;
        }
        if (rules.bavarianMode) {
            if (toPileIdx > 9 || moveCount != 1) return false;
            if (dst.empty()) return true;
            if (dst.count >= 13) return false;
            return static_cast<int>(lead.rank()) == (static_cast<int>(dst.back().rank()) % 13) + 1;
        }
        if (rules.reservesAlhambra) {
            if (toPileIdx != 12 || !srcIsReserve || dst.empty() || moveCount != 1) return false;
            const int r = static_cast<int>(lead.rank());
            const int wr = static_cast<int>(dst.back().rank());
            return (r == wr + 1) || (r == wr - 1) || (wr == 13 && r == 1) || (wr == 1 && r == 13);
        }
        if (rules.dynamicBase && rules.hasFreeCells && getBaseRank() == 0) return false;
        if (rules.demonsSplit) {
            if (dst.empty()) return true;
            const CompactCard& top = dst.back();
            if (!top.faceUp()) return false;
            if (toPileIdx >= 15 && toPileIdx <= 19) {
                return lead.suit() == top.suit() &&
                       static_cast<int>(top.rank()) == static_cast<int>(lead.rank()) + 1;
            }
            return (isRedSuit(lead.suit()) != isRedSuit(top.suit())) &&
                   static_cast<int>(top.rank()) == static_cast<int>(lead.rank()) + 1;
        }
        if (rules.antaresSplit) {
            if (toPileIdx >= 12 && toPileIdx <= 15) {
                if (dst.empty()) return lead.rank() == Rank::King;
                const CompactCard& top = dst.back();
                return top.faceUp() && lead.suit() == top.suit() &&
                       static_cast<int>(top.rank()) == static_cast<int>(lead.rank()) + 1;
            }
            if (dst.empty()) return true;
            const CompactCard& top = dst.back();
            return top.faceUp() && (isRedSuit(lead.suit()) != isRedSuit(top.suit())) &&
                   static_cast<int>(top.rank()) == static_cast<int>(lead.rank()) + 1;
        }
        if (rules.anyDropPile < 64 && toPileIdx == rules.anyDropPile) {
            if (rules.anyDropPileMax > 0 && dst.count >= rules.anyDropPileMax) return false;
            return moveCount == 1;
        }
        if (rules.tableauBuild == TableauBuildRule::None) return false;
        if (rules.allowWasteDropOnly) return src.type == PileType::Waste;
        if (rules.wasteToTableauOnly && src.type != PileType::Waste) return false;
        if (rules.maxTableauSize > 0 && dst.count + moveCount > rules.maxTableauSize) return false;
        if (dst.empty()) {
            if (rules.doverMode) return fromPileIdx >= 18 && fromPileIdx <= 20;
            if (rules.emptyWasteOnly && src.type != PileType::Waste) return false;
            if (rules.emptySingleOnly && moveCount != 1) return false;
            if (rules.reserveMask != 0 && !rules.reserveKingOnly && !rules.dealToReserveOnly &&
                (rules.autoRefillFromReserve || rules.firstFoundationFromReserve)) {
                if (srcIsReserve) return true;
                return allReservesEmpty();
            }
            if (rules.emptyTableau == EmptyTableauRule::None) return false;
            if (rules.emptyTableau == EmptyTableauRule::AnyCard) return true;
            if (rules.emptyTableau == EmptyTableauRule::BaseMinus1) {
                const uint8_t br = getBaseRank();
                if (br == 0) return true;
                const uint8_t prev = (br <= 1) ? 13 : static_cast<uint8_t>(br - 1);
                return static_cast<uint8_t>(lead.rank()) == prev;
            }
            if (rules.reverseKlondike || rules.aceHigh) return lead.rank() == Rank::Ace;
            if (rules.zerlineMode) return lead.rank() == Rank::Queen;
            return lead.rank() == Rank::King;
        }
        const CompactCard& top = dst.back();
        if (!top.faceUp()) return false;
        const int tr = (rules.aceHigh && top.rank() == Rank::Ace) ? 14 : static_cast<int>(top.rank());
        const int lr = (rules.aceHigh && lead.rank() == Rank::Ace) ? 14 : static_cast<int>(lead.rank());
        if (rules.reverseKlondike) {
            return (isRedSuit(lead.suit()) != isRedSuit(top.suit())) && (lr == tr + 1);
        }
        if (rules.singleSparkMode) {
            return (lead.suit() == top.suit()) && (lr == tr + 1);
        }
        if (rules.unionSquareMode) {
            if (lead.suit() != top.suit()) return false;
            if (dst.count == 1) return (lr == tr + 1) || (lr == tr - 1);
            const int prev = static_cast<int>(dst.cards[dst.count - 2].rank());
            return (tr > prev) ? (lr == tr + 1) : (lr == tr - 1);
        }
        if (rules.junctionPiquet) {
            if (isRedSuit(lead.suit()) == isRedSuit(top.suit())) return false;
            return (tr == 7) ? (lr == 1) : (tr == lr + 1);
        }
        const bool wrap = (((rules.foundationMode == FoundationMode::CanfieldWrap && !rules.doverMode) || rules.terraceAltColorFnd) && !rules.hasFreeCells && !rules.skippyCells) || rules.zerlineMode || rules.doubleLengthFnd || rules.deucesAndQueens;
        const bool downOk = wrap ? (tr == (lr % 13) + 1) : (tr == lr + 1);
        const bool upOk = wrap ? (lr == (tr % 13) + 1) : (lr == tr + 1);
        if (rules.tableauBuild == TableauBuildRule::SameSuitUpDown) {
            return lead.suit() == top.suit() && (downOk || upOk);
        }
        if (rules.tableauBuild == TableauBuildRule::AltColorUpDown) {
            return (isRedSuit(lead.suit()) != isRedSuit(top.suit())) && (downOk || upOk);
        }
        if (rules.tableauBuild == TableauBuildRule::AnySuitUpDown) {
            return downOk || upOk;
        }
        if (!downOk) return false;
        if (rules.tableauBuild == TableauBuildRule::SameSuit) return lead.suit() == top.suit();
        if (rules.tableauBuild == TableauBuildRule::SameColor) return isRedSuit(lead.suit()) == isRedSuit(top.suit());
        if (rules.tableauBuild == TableauBuildRule::DiffSuit) return lead.suit() != top.suit();
        if (rules.tableauBuild == TableauBuildRule::AnySuit || rules.tableauBuild == TableauBuildRule::Any) return true;
        return isRedSuit(lead.suit()) != isRedSuit(top.suit());
    }

    return false;
}

bool executeMove(CompactBoard& b, uint8_t fromPileIdx, size_t startCardIdx, uint8_t toPileIdx, const GameRules& rules) {
    if (!canMoveCards(b, fromPileIdx, startCardIdx, toPileIdx, rules)) {
        return false;
    }

    if (rules.mechanic == SolverMechanic::Pairing) {
        if (toPileIdx == 2) {
            CompactPile& src = b.piles[fromPileIdx];
            CompactPile& dst = b.piles[2];
            CompactCard c = src.back();
            src.pop_back();
            dst.push_back(c);
            return true;
        }
        return false;
    }

    CompactPile& src = b.piles[fromPileIdx];
    CompactPile& dst = b.piles[toPileIdx];

    for (size_t i = startCardIdx; i < src.count; ++i) {
        dst.push_back(src.cards[i]);
    }
    src.count = static_cast<uint8_t>(startCardIdx);

    if (src.type == PileType::Tableau && !src.empty() && !src.back().faceUp() && !rules.stripteaseMode) {
        src.back().setFaceUp(true);
    }

    if (rules.triPeaksGraph && b.numPiles >= 30) {
        static constexpr uint8_t kChildren[18][2] = {
            {3, 4}, {5, 6}, {7, 8},
            {9, 10}, {10, 11}, {12, 13}, {13, 14}, {15, 16}, {16, 17},
            {18, 19}, {19, 20}, {20, 21}, {21, 22}, {22, 23}, {23, 24}, {24, 25}, {25, 26}, {26, 27}
        };
        for (size_t idx = 0; idx < 18; ++idx) {
            CompactPile& parent = b.piles[2 + idx];
            if (!parent.empty() && !parent.back().faceUp() &&
                b.piles[2 + kChildren[idx][0]].empty() &&
                b.piles[2 + kChildren[idx][1]].empty()) {
                parent.back().setFaceUp(true);
            }
        }
    } else if (rules.hasBlockingGraph) {
        uint64_t occ = 0;
        const size_t nPiles = std::min<size_t>(b.numPiles, 64u);
        for (size_t p = 0; p < nPiles; ++p) {
            if (!b.piles[p].empty()) occ |= (1ULL << p);
        }
        for (size_t p = 0; p < nPiles; ++p) {
            CompactPile& parent = b.piles[p];
            if (parent.type == PileType::Tableau && !parent.empty() && !parent.back().faceUp()) {
                if ((occ & rules.blockingMask[p]) == 0) {
                    parent.back().setFaceUp(true);
                }
            }
        }
    }

    if (rules.autoRefillFromReserve || rules.autoRefillFromWaste || rules.autoRefillFromStockOnly) {
        for (size_t t = 0; t < b.numPiles; ++t) {
            if (b.piles[t].type != PileType::Tableau || (rules.reserveMask & (1ULL << t)) || !b.piles[t].empty()) continue;
            if (rules.autoRefillFromReserve) {
                for (size_t r = 0; r < b.numPiles && b.piles[t].empty(); ++r) {
                    if ((rules.reserveMask & (1ULL << r)) && !b.piles[r].empty()) {
                        CompactCard rc = b.piles[r].back();
                        b.piles[r].pop_back();
                        rc.setFaceUp(true);
                        b.piles[t].push_back(rc);
                    }
                }
            }
            if (b.piles[t].empty() && rules.autoRefillFromStockOnly) {
                if (b.numPiles > 0 && b.piles[0].type == PileType::Stock && !b.piles[0].empty()) {
                    CompactCard sc = b.piles[0].back();
                    b.piles[0].pop_back();
                    sc.setFaceUp(true);
                    b.piles[t].push_back(sc);
                }
            } else if (b.piles[t].empty() && rules.autoRefillFromWaste) {
                if (b.numPiles > 1 && b.piles[1].type == PileType::Waste && !b.piles[1].empty()) {
                    CompactCard wc = b.piles[1].back();
                    b.piles[1].pop_back();
                    wc.setFaceUp(true);
                    b.piles[t].push_back(wc);
                } else if (b.numPiles > 0 && b.piles[0].type == PileType::Stock && !b.piles[0].empty()) {
                    CompactCard sc = b.piles[0].back();
                    b.piles[0].pop_back();
                    sc.setFaceUp(true);
                    b.piles[t].push_back(sc);
                }
            }
        }
        for (size_t r = 0; r < b.numPiles; ++r) {
            if ((rules.reserveMask & (1ULL << r)) && !b.piles[r].empty() && !b.piles[r].back().faceUp()) {
                b.piles[r].back().setFaceUp(true);
            }
        }
    }

    if (rules.shiftLeftOnEmpty) {
        for (size_t t = 0; t + 1 < b.numPiles; ++t) {
            if (b.piles[t].type == PileType::Tableau && b.piles[t].empty() &&
                b.piles[t + 1].type == PileType::Tableau && !b.piles[t + 1].empty()) {
                auto& right = b.piles[t + 1];
                size_t fu = right.count - 1;
                while (fu > 0 && right.cards[fu - 1].faceUp()) --fu;
                for (size_t k = fu; k < right.count; ++k) {
                    b.piles[t].push_back(right.cards[k]);
                }
                right.count = static_cast<uint8_t>(fu);
                if (!right.empty() && !right.back().faceUp()) {
                    right.back().setFaceUp(true);
                }
            }
        }
    }

    if (rules.bastilleUnlock && b.numPiles > 19 && b.piles[18].empty() && !b.piles[19].empty()) {
        CompactCard bc = b.piles[19].back();
        b.piles[19].pop_back();
        bc.setFaceUp(true);
        b.piles[18].push_back(bc);
    }
    if (rules.intermentTomb && b.numPiles > 23) {
        for (size_t rz = 18; rz <= 22; ++rz) {
            if (b.piles[rz].empty() && !b.piles[23].empty()) {
                CompactCard tc = b.piles[23].back();
                b.piles[23].pop_back();
                tc.setFaceUp(true);
                b.piles[rz].push_back(tc);
            }
        }
    }
    if (rules.leprechaunUnlock && b.numPiles > 25) {
        for (size_t rz = 18; rz <= 25; ++rz) {
            if (!b.piles[rz].empty() && !b.piles[rz - 16].empty() && !b.piles[rz].back().faceUp()) {
                b.piles[rz].back().setFaceUp(true);
            }
        }
    }
    if (rules.stripteaseMode && b.numPiles > 11) {
        if (b.piles[8].count <= 2 && b.piles[9].count <= 2 && b.piles[10].count <= 2 && b.piles[11].count <= 2) {
            for (size_t z = 8; z <= 11; ++z) {
                if (b.piles[z].count == 2 && !b.piles[z].cards[1].faceUp()) {
                    b.piles[z].cards[1].setFaceUp(true);
                }
            }
        }
    }
    if (rules.foursomeMode && b.numPiles > 12) {
        if (b.piles[9].count == 1 && b.piles[10].count == 1 && b.piles[11].count == 1 && b.piles[12].count == 1) {
            const Rank r0 = b.piles[9].cards[0].rank();
            if (b.piles[10].cards[0].rank() == r0 && b.piles[11].cards[0].rank() == r0 && b.piles[12].cards[0].rank() == r0) {
                for (size_t z = 9; z <= 12; ++z) {
                    CompactCard c = b.piles[z].back();
                    b.piles[z].pop_back();
                    c.setFaceUp(true);
                    b.piles[2].push_back(c);
                }
            }
        }
    }
    if (rules.rittenhouseSpatial && b.numPiles > 18) {
        bool promoted = true;
        while (promoted) {
            promoted = false;
            for (size_t f = 2; f <= 5; ++f) {
                const int need = static_cast<int>(b.piles[f].count) + 1;
                if (need <= 13) {
                    const size_t srcZ = f + 8;
                    if (!b.piles[srcZ].empty() && static_cast<int>(b.piles[srcZ].back().rank()) == need) {
                        CompactCard c = b.piles[srcZ].back(); b.piles[srcZ].pop_back(); b.piles[f].push_back(c); promoted = true;
                    } else if (!b.piles[14].empty() && static_cast<int>(b.piles[14].back().rank()) == need) {
                        CompactCard c = b.piles[14].back(); b.piles[14].pop_back(); b.piles[f].push_back(c); promoted = true;
                    }
                }
            }
            for (size_t f = 6; f <= 9; ++f) {
                const int need = 13 - static_cast<int>(b.piles[f].count);
                if (need >= 1) {
                    const size_t srcZ = f + 9;
                    if (!b.piles[srcZ].empty() && static_cast<int>(b.piles[srcZ].back().rank()) == need) {
                        CompactCard c = b.piles[srcZ].back(); b.piles[srcZ].pop_back(); b.piles[f].push_back(c); promoted = true;
                    } else if (!b.piles[14].empty() && static_cast<int>(b.piles[14].back().rank()) == need) {
                        CompactCard c = b.piles[14].back(); b.piles[14].pop_back(); b.piles[f].push_back(c); promoted = true;
                    }
                }
            }
        }
    }

    if (rules.foundationMode == FoundationMode::CompletedRun) {
        collectCompletedSpiderRuns(b, rules.completedRunAltColor);
    }

    return true;
}

bool drawFromStock(CompactBoard& b, const GameRules& rules, uint8_t recyclesUsed = 0) {
    size_t stockIdx = b.numPiles;
    for (size_t i = 0; i < b.numPiles; ++i) {
        if (b.piles[i].type == PileType::Stock) {
            stockIdx = i;
            break;
        }
    }
    if (stockIdx >= b.numPiles) {
        return false;
    }
    CompactPile& stock = b.piles[stockIdx];

    if (rules.threeWasteDeal && b.numPiles > 22) {
        if (stock.empty()) return false;
        const size_t targets[3] = {20, 21, 22};
        for (size_t t = 0; t < 3 && !stock.empty(); ++t) {
            CompactCard c = stock.back();
            stock.pop_back();
            c.setFaceUp(true);
            b.piles[targets[t]].push_back(c);
        }
        return true;
    }

    if (rules.singleSparkMode && b.numPiles > 14) {
        if (stock.empty()) return false;
        for (int k = 0; k < 3 && !stock.empty(); ++k) {
            CompactCard c = stock.back();
            stock.pop_back();
            c.setFaceUp(true);
            b.piles[1].push_back(c);
        }
        for (int k = 0; k < 3 && !stock.empty(); ++k) {
            CompactCard c = stock.back();
            stock.pop_back();
            c.setFaceUp(true);
            b.piles[14].push_back(c);
        }
        return true;
    }

    if (rules.doverMode && b.numPiles > 20) {
        if (stock.empty()) return false;
        for (size_t w = 18; w <= 20 && !stock.empty(); ++w) {
            CompactCard c = stock.back();
            stock.pop_back();
            c.setFaceUp(true);
            b.piles[w].push_back(c);
        }
        return true;
    }

    if (rules.pittStock && b.numPiles > 19) {
        if (stock.empty()) return false;
        bool dealt = false;
        for (size_t z = 10; z <= 19 && !stock.empty(); ++z) {
            const auto& col = b.piles[z];
            bool isKingSeq = (!col.empty() && col.cards[0].faceUp() && col.cards[0].rank() == Rank::King);
            if (isKingSeq) {
                for (size_t k = 0; k + 1 < col.count; ++k) {
                    if (!col.cards[k + 1].faceUp() ||
                        isRedSuit(col.cards[k].suit()) == isRedSuit(col.cards[k + 1].suit()) ||
                        static_cast<int>(col.cards[k].rank()) != static_cast<int>(col.cards[k + 1].rank()) + 1) {
                        isKingSeq = false;
                        break;
                    }
                }
            }
            if (!isKingSeq) {
                CompactCard c = stock.back();
                stock.pop_back();
                c.setFaceUp(true);
                b.piles[z].push_back(c);
                dealt = true;
            }
        }
        return dealt;
    }

    if (rules.trapdoorStock && b.numPiles > 29) {
        bool hasRes = false;
        for (size_t z = 20; z <= 29; ++z) {
            if (!b.piles[z].empty()) { hasRes = true; break; }
        }
        if (!hasRes && stock.empty()) return false;
        for (size_t c = 0; c < 10; ++c) {
            auto& rz = b.piles[20 + c];
            auto& tz = b.piles[10 + c];
            while (!rz.empty()) {
                CompactCard card = rz.back();
                rz.pop_back();
                card.setFaceUp(true);
                tz.push_back(card);
            }
            if (!stock.empty()) {
                CompactCard card = stock.back();
                stock.pop_back();
                card.setFaceUp(true);
                rz.push_back(card);
            }
        }
        collectCompletedSpiderRuns(b, false);
        return true;
    }

    if (rules.bavarianMode && b.numPiles >= 12) {
        if (stock.empty()) return false;
        CompactCard c = stock.back();
        stock.pop_back();
        c.setFaceUp(true);
        b.piles[10].push_back(c);
        return true;
    }

    if (rules.dutchMode && b.numPiles >= 13) {
        if (stock.empty()) return false;
        CompactCard c = stock.back();
        stock.pop_back();
        c.setFaceUp(true);
        b.piles[11].push_back(c);
        return true;
    }

    if (rules.reservesAlhambra && b.numPiles >= 14) {
        if (!stock.empty()) {
            CompactCard c = stock.back();
            stock.pop_back();
            c.setFaceUp(true);
            b.piles[12].push_back(c);
            return true;
        }
        if (!b.piles[12].empty() && recyclesUsed < rules.maxStockRecycles) {
            while (!b.piles[12].empty()) {
                CompactCard c = b.piles[12].back();
                b.piles[12].pop_back();
                c.setFaceUp(false);
                stock.push_back(c);
            }
            return true;
        }
        return false;
    }

    if (rules.uskGatherRedeal) {
        uint8_t buf[64];
        size_t bufLen = 0;
        for (int z = static_cast<int>(b.numPiles) - 1; z >= 0; --z) {
            if (b.piles[z].type != PileType::Tableau) continue;
            for (size_t k = 0; k < b.piles[z].count; ++k) {
                buf[bufLen++] = b.piles[z].cards[k].raw;
            }
            b.piles[z].count = 0;
        }
        if (bufLen == 0) return false;
        size_t col = 0;
        for (size_t z = 0; z < b.numPiles && bufLen > 0; ++z) {
            if (b.piles[z].type != PileType::Tableau) continue;
            const size_t cap = (col < 3) ? 8 : (10 - col);
            for (size_t k = 0; k < cap && bufLen > 0; ++k) {
                CompactCard c{buf[--bufLen]};
                c.setFaceUp(true);
                b.piles[z].push_back(c);
            }
            ++col;
        }
        return true;
    }

    if (rules.stockMode == StockMode::DealFirstNColumns) {
        if (stock.empty()) return false;
        size_t dealt = 0;
        for (size_t i = 0; i < b.numPiles && dealt < rules.stockDrawCount && !stock.empty(); ++i) {
            if (b.piles[i].type == PileType::Tableau) {
                CompactCard c = stock.back();
                stock.pop_back();
                c.setFaceUp(true);
                b.piles[i].push_back(c);
                ++dealt;
            }
        }
        if (rules.foundationMode == FoundationMode::CompletedRun) {
            collectCompletedSpiderRuns(b, rules.completedRunAltColor);
        }
        return dealt > 0;
    }

    if (rules.stockMode == StockMode::DealAllColumns) {
        if (stock.empty()) {
            if (rules.gatherRedealOnEmpty && rules.allowStockRecycle && recyclesUsed < rules.maxStockRecycles) {
                bool anyMoved = false;
                for (int z = static_cast<int>(b.numPiles) - 1; z >= 0; --z) {
                    if (b.piles[z].type != PileType::Tableau) continue;
                    while (!b.piles[z].empty()) {
                        CompactCard c = b.piles[z].back();
                        b.piles[z].pop_back();
                        c.setFaceUp(false);
                        stock.push_back(c);
                        anyMoved = true;
                    }
                }
                if (!anyMoved) return false;
            } else {
                return false;
            }
        }
        std::vector<size_t> tabIndices;
        for (size_t i = 0; i < b.numPiles; ++i) {
            if (rules.dealToReserveOnly) {
                if ((rules.reserveMask & (1ULL << i)) != 0) tabIndices.push_back(i);
                continue;
            }
            if (b.piles[i].type == PileType::Tableau && (rules.reserveMask & (1ULL << i)) == 0) {
                if (rules.requireNonEmptyBeforeStockDeal && b.piles[i].empty()) {
                    return false;
                }
                tabIndices.push_back(i);
            }
        }
        const size_t dealCount = std::min(tabIndices.size(), static_cast<size_t>(stock.count));
        for (size_t col = 0; col < dealCount; ++col) {
            if (stock.empty()) break;
            CompactCard c = stock.back();
            stock.pop_back();
            c.setFaceUp(true);
            b.piles[tabIndices[col]].push_back(c);
        }
        if (rules.foundationMode == FoundationMode::CompletedRun) {
            collectCompletedSpiderRuns(b, rules.completedRunAltColor);
        }
        return true;
    }

    if (rules.stockMode == StockMode::DealToFoundation) {
        if (stock.empty()) return false;
        CompactCard c = stock.back();
        stock.pop_back();
        c.setFaceUp(true);
        for (size_t i = 0; i < b.numPiles; ++i) {
            if (b.piles[i].type == PileType::Foundation) {
                b.piles[i].push_back(c);
                return true;
            }
        }
        if (b.numPiles > 1) {
            b.piles[1].push_back(c);
        }
        return true;
    }

    if (b.numPiles < 2) {
        return false;
    }
    CompactPile& waste = b.piles[1];

    if (!stock.empty()) {
        const uint8_t effectiveDraw = rules.shrinkingDraw
            ? static_cast<uint8_t>((recyclesUsed < 2) ? (3 - recyclesUsed) : 1)
            : rules.stockDrawCount;
        const uint8_t drawCount = static_cast<uint8_t>(std::min<size_t>(effectiveDraw, stock.count));
        for (uint8_t i = 0; i < drawCount; ++i) {
            CompactCard c = stock.back();
            stock.pop_back();
            c.setFaceUp(true);
            waste.push_back(c);
        }
        return true;
    } else if (!waste.empty()) {
        if (!rules.allowStockRecycle) {
            return false;
        }
        while (!waste.empty()) {
            CompactCard c = waste.back();
            waste.pop_back();
            c.setFaceUp(false);
            stock.push_back(c);
        }
        return true;
    }
    return false;
}

bool executePyramidPair(CompactBoard& b, uint8_t pileA, uint8_t pileB, uint8_t foundationPile) {
    if (pileA >= b.numPiles || pileB >= b.numPiles || foundationPile >= b.numPiles) return false;
    CompactPile& srcA = b.piles[pileA];
    CompactPile& srcB = b.piles[pileB];
    CompactPile& dst = b.piles[foundationPile];
    if (srcA.empty() || srcB.empty()) return false;

    CompactCard cA = srcA.back();
    srcA.pop_back();
    dst.push_back(cA);

    CompactCard cB = srcB.back();
    srcB.pop_back();
    dst.push_back(cB);

    return true;
}

// ============================================================================
// Flat Array Search Arena Node
// ============================================================================

struct SearchNode {
    uint32_t id{0};
    uint32_t parentId{0};
    CompactMove move{};
    int score{0};
    uint16_t depth{0};
    uint8_t stockRecycles{0};
    PackedBoard board{};
};

struct NodeComparator {
    const std::vector<SearchNode>* allNodes{nullptr};
    bool operator()(uint32_t a, uint32_t b) const noexcept {
        const auto& na = (*allNodes)[a];
        const auto& nb = (*allNodes)[b];
        if (na.score != nb.score) {
            return na.score < nb.score; // Max-heap: highest heuristic score first
        }
        return na.depth > nb.depth; // Tie breaker: prefer shallower paths
    }
};

const char* solverActionName(SolverMove::Action a) noexcept {
    switch (a) {
        case SolverMove::Action::MoveCards:         return "MoveCards";
        case SolverMove::Action::DrawStock:         return "DrawStock";
        case SolverMove::Action::PairPyramid:       return "PairPyramid";
        case SolverMove::Action::ClickCard:         return "ClickCard";
        case SolverMove::Action::ReplayTransaction: return "ReplayTransaction";
        case SolverMove::Action::CardAction:        return "CardAction";
    }
    return "Unknown";
}

void logSolverVerifyFailure(
    const SolitaireBoard& initialBoard,
    size_t failedStep,
    size_t totalSteps,
    const SolverMove* step,
    const char* reason
) {
    static std::mutex s_logMutex;
    std::lock_guard<std::mutex> lock(s_logMutex);
    const std::string gameId = initialBoard.activeGameDef().id.empty()
        ? std::string("native_") + std::to_string(static_cast<int>(initialBoard.variant()))
        : initialBoard.activeGameDef().id;

    std::string line = "[SolverVerify] FAIL game=" + gameId +
        " seed=" + std::to_string(initialBoard.seed()) +
        " layout=" + std::to_string(initialBoard.effectiveLayoutSeed()) +
        " step=" + std::to_string(failedStep) + "/" + std::to_string(totalSteps);
    if (step) {
        line += " action=" + std::string(solverActionName(step->action)) +
            " from=" + std::to_string(step->fromPile) +
            " idx=" + std::to_string(step->cardIndex) +
            " to=" + std::to_string(step->toPile);
        if (step->secondFromPile != 255) {
            line += " second=" + std::to_string(step->secondFromPile);
        }
    }
    line += " reason=" + std::string(reason);

    std::cerr << line << "\n";
    std::ofstream logFile("solver_verify.log", std::ios::app);
    if (logFile.is_open()) {
        logFile << line << "\n";
    }
}

// Single-pass replay that both verifies a solved path on the real SolitaireBoard
// and populates any missing human-readable move notations (avoiding double replay).
void verifyAndAnnotateSolution(const SolitaireBoard& initialBoard, SolveResult& result, const std::atomic<bool>* cancelSignal = nullptr) {
    if (result.moves.empty()) return;

    // Skip verification if the path uses internal ReplayTransaction steps (already captured from real board)
    for (const auto& step : result.moves) {
        if (step.action == SolverMove::Action::ReplayTransaction) return;
    }

    // For partial demos, only replay if notations are missing
    if (!result.solved) {
        bool anyMissing = false;
        for (const auto& step : result.moves) {
            if (step.notation.empty()) { anyMissing = true; break; }
        }
        if (!anyMissing) return;
    }

    SolitaireBoard verifyBoard;
    verifyBoard.setSolverSimulation(true);
    verifyBoard.setLayoutSeed(initialBoard.layoutSeed());
    verifyBoard.setSafeAreaInsets(initialBoard.safeTop(), initialBoard.safeRight(),
                                  initialBoard.safeBottom(), initialBoard.safeLeft());
    verifyBoard.computeLayout(initialBoard.viewportWidth(), initialBoard.viewportHeight());
    if (!initialBoard.activeGameDef().id.empty()) {
        verifyBoard.newDeal(initialBoard.seed(), initialBoard.activeGameDef());
    } else {
        verifyBoard.newDeal(initialBoard.seed(), initialBoard.variant());
    }
    auto snap = initialBoard.captureSnapshot();
    verifyBoard.restoreSnapshot(snap);

    for (size_t i = 0; i < result.moves.size(); ++i) {
        if (cancelSignal && cancelSignal->load(std::memory_order_relaxed)) {
            if (result.solved) {
                result.solved = false;
                result.moves.clear();
            }
            return;
        }
        auto& step = result.moves[i];
        if (step.notation.empty()) {
            step.notation = buildMoveNotation(verifyBoard, step);
        }
        bool ok = false;
        if (step.action == SolverMove::Action::DrawStock) {
            ok = verifyBoard.drawFromStock();
        } else if (step.action == SolverMove::Action::ClickCard) {
            ok = verifyBoard.smartMove(step.fromPile, step.cardIndex);
        } else if (step.action == SolverMove::Action::CardAction) {
            ok = verifyBoard.invokeCardAction(step.actionId);
        } else if (step.action == SolverMove::Action::PairPyramid) {
            if (step.secondFromPile == 255) {
                ok = verifyBoard.smartMove(step.fromPile, step.cardIndex);
                if (!ok) ok = verifyBoard.executeMove(step.fromPile, step.cardIndex, step.toPile, false);
            } else if (step.secondFromPile < verifyBoard.piles().size() && !verifyBoard.piles()[step.secondFromPile].cards.empty()) {
                const size_t secTop = verifyBoard.piles()[step.secondFromPile].cards.size() - 1;
                ok = verifyBoard.executeCardTarget(step.fromPile, step.cardIndex, step.secondFromPile, secTop, false);
            }
        } else if (step.action == SolverMove::Action::MoveCards) {
            ok = verifyBoard.executeMove(step.fromPile, step.cardIndex, step.toPile, false);
            if (!ok && verifyBoard.hasScriptCanTarget() &&
                step.toPile < verifyBoard.piles().size() && !verifyBoard.piles()[step.toPile].cards.empty()) {
                const size_t dstTop = verifyBoard.piles()[step.toPile].cards.size() - 1;
                ok = verifyBoard.executeCardTarget(step.fromPile, step.cardIndex, step.toPile, dstTop, false);
            }
        }
        if (!ok) {
            if (result.solved) {
                logSolverVerifyFailure(initialBoard, i, result.moves.size(), &step, "move_rejected");
                result.solved = false;
                result.moves.clear();
            }
            return;
        }
    }

    if (result.solved && !verifyBoard.isVictory() && verifyBoard.gameStatus() != GameStatus::Victory) {
        logSolverVerifyFailure(initialBoard, result.moves.size(), result.moves.size(), nullptr, "not_victory");
        result.solved = false;
        result.moves.clear();
    }
}

SolveResult solveInternal(
    const SolitaireBoard& initialBoard,
    uint32_t maxStates,
    float timeoutMs,
    std::atomic<bool>* cancelSignal
) {
    auto startTime = std::chrono::high_resolution_clock::now();
    SolveResult result{};
    result.solved = false;

    if (isRpgCrawlGame(initialBoard)) {
        return solveRpgCrawlBoard(initialBoard, maxStates, timeoutMs, cancelSignal);
    }

    SolveResult specializedResult{};
    if (trySolveSpecializedBoard(initialBoard, maxStates, timeoutMs, cancelSignal, specializedResult)) {
        return specializedResult;
    }

    if (!initialBoard.activeGameDef().ribbonRule.empty()) {
        return solveRibbonBoard(initialBoard, maxStates, timeoutMs, cancelSignal);
    }

    if (canUseLayeredSum13Solver(initialBoard)) {
        return solveLayeredSum13Board(initialBoard, maxStates, timeoutMs, cancelSignal);
    }

    if (canUseRankFoundationSolver(initialBoard)) {
        return solveRankFoundationBoard(initialBoard, maxStates, timeoutMs, cancelSignal);
    }

    const auto& activeDef = initialBoard.activeGameDef();
    const bool hasCustomRules =
        (activeDef.foundationMode == "custom" && activeDef.id != "floradora" && activeDef.id != "double_kingsley" && activeDef.id != "swiss" && activeDef.id != "empress_of_italy" && activeDef.id != "madame" && activeDef.id != "four_stacks" && activeDef.id != "big_bertha" && activeDef.id != "zerline" && activeDef.id != "gloucestershire" && activeDef.id != "union_square" && activeDef.id != "deuces_and_queens" && activeDef.id != "striptease" && activeDef.id != "junction" && activeDef.id != "dover" && activeDef.id != "flow" && activeDef.id != "wave_motion" && activeDef.id != "wading_pool" && activeDef.id != "bavarian" && activeDef.id != "circle_nine" && activeDef.id != "foursome" && activeDef.id != "dutch_solitaire" && activeDef.id != "reserves") ||
        (activeDef.foundationMode == "rank_up" && activeDef.id != "frog" && activeDef.id != "fly" && activeDef.id != "fanny" && activeDef.id != "castle_of_indolence" && activeDef.id != "kingdom") ||
        activeDef.foundationMode == "discard" ||
        activeDef.foundationMode == "none" ||
        activeDef.foundationMode == "any_suit_up" ||
        activeDef.foundationMode == "any_suit_wrap" ||
        (activeDef.emptyTableau == "custom" && activeDef.id != "nine_across" && activeDef.id != "agnes" && activeDef.id != "antares" && activeDef.id != "double_kingsley" && activeDef.id != "swiss" && activeDef.id != "zerline") ||
        (activeDef.stockDealMode == "custom" && activeDef.id != "astrocyte" && activeDef.id != "usk" && activeDef.id != "eight_by_eight" && activeDef.id != "senate" && activeDef.id != "senate_plus" && activeDef.id != "agnes_two" && activeDef.id != "three_pirates" && activeDef.id != "single_spark" && activeDef.id != "dover" && activeDef.id != "pitt_the_younger" && activeDef.id != "trapdoor_spider" && activeDef.id != "bavarian" && activeDef.id != "circle_nine" && activeDef.id != "foursome" && activeDef.id != "dutch_solitaire" && activeDef.id != "reserves") ||
        (activeDef.layout == "grid" && activeDef.mechanic != "clearing" && activeDef.id != "tableau" && activeDef.id != "bavarian" && activeDef.id != "dutch_solitaire" && activeDef.id != "reserves") ||
        activeDef.id == "cruel" ||
        activeDef.id == "three_shuffles_and_a_draw" ||
        activeDef.id == "flower_garden" ||
        activeDef.id == "stalactites" ||
        activeDef.id == "miss_milligan" ||
        activeDef.id == "little_milligan" ||
        activeDef.id == "milligan_harp" ||
        activeDef.id == "aces_and_kings";
    const bool useScriptSolver = initialBoard.hasScriptHooks() &&
        (activeDef.category == "RPG" ||
         hasCustomRules ||
         ((initialBoard.hasScriptCardClick() || initialBoard.hasScriptCanTarget()) &&
          !initialBoard.isGolf() && !initialBoard.isPyramidGame()));
    if (useScriptSolver) {
        return solveScriptedBoard(initialBoard, maxStates, timeoutMs, cancelSignal);
    }

    if (initialBoard.isVictory()) {
        result.solved = true;
        return result;
    }

    const GameRules rules = extractGameRules(initialBoard);
    CompactBoard rootBoard = fromSolitaireBoard(initialBoard);
    if (activeDef.id == "jacks_in_the_box") {
        for (size_t p = 16; p <= 19 && p < rootBoard.numPiles; ++p) rootBoard.piles[p].type = PileType::FreeCell;
    } else if (activeDef.id == "astrocyte") {
        for (size_t p = 18; p <= 21 && p < rootBoard.numPiles; ++p) rootBoard.piles[p].type = PileType::FreeCell;
    } else if (activeDef.id == "zerline") {
        for (size_t p = 10; p <= 13 && p < rootBoard.numPiles; ++p) rootBoard.piles[p].type = PileType::FreeCell;
    } else if (activeDef.id == "bavarian" && rootBoard.numPiles >= 12) {
        for (size_t p = 0; p <= 9; ++p) rootBoard.piles[p].type = PileType::Tableau;
        rootBoard.piles[10].type = PileType::Waste;
        rootBoard.piles[11].type = PileType::Stock;
    } else if (activeDef.id == "foursome" && rootBoard.numPiles >= 13) {
        for (size_t p = 9; p <= 12; ++p) rootBoard.piles[p].type = PileType::FreeCell;
    } else if (activeDef.id == "dutch_solitaire" && rootBoard.numPiles >= 13) {
        rootBoard.piles[11].type = PileType::Waste;
        rootBoard.piles[12].type = PileType::Stock;
    } else if (activeDef.id == "reserves" && rootBoard.numPiles >= 14) {
        rootBoard.piles[12].type = PileType::Tableau;
        rootBoard.piles[13].type = PileType::Stock;
    }

    if (isVictory(rootBoard, rules)) {
        result.solved = true;
        return result;
    }

    std::vector<SearchNode> allNodes;
    allNodes.reserve(std::min<size_t>(maxStates + 1024, 65536u));

    std::priority_queue<uint32_t, std::vector<uint32_t>, NodeComparator> openQueue(NodeComparator{&allNodes});

    FlatHashSet64 visited;
    visited.reserve(std::min<size_t>(maxStates * 2, 65536u));

    SearchNode root;
    root.id = 0;
    root.parentId = 0;
    root.depth = 0;
    root.stockRecycles = 0;
    root.board = packBoard(rootBoard);
    root.score = evaluateHeuristic(rootBoard, rules);

    uint64_t rootHash = computeBoardHash(rootBoard);
    visited.insert(rootHash);
    allNodes.push_back(root);
    openQueue.push(0);

    uint32_t statesCount = 0;
    const uint32_t maxDepth = 500;
    uint32_t bestPartialId = 0;
    int32_t bestPartialScore = -2147483647;

    std::vector<CompactMove> candidates;
    candidates.reserve(32);

    while (!openQueue.empty()) {
        uint32_t currentId = openQueue.top();
        openQueue.pop();
        ++statesCount;

        // Check cancellation & timeout every 32 states for instant responsiveness
        if ((statesCount & 31u) == 0) {
            if (cancelSignal && cancelSignal->load(std::memory_order_relaxed)) {
                result.cancelled = true;
                break;
            }
            auto now = std::chrono::high_resolution_clock::now();
            float elapsed = std::chrono::duration<float, std::milli>(now - startTime).count();
            if (elapsed >= timeoutMs || statesCount >= maxStates) {
                result.timedOut = true;
                break;
            }
        }

        const CompactBoard currentBoard = unpackBoard(allNodes[currentId].board);
        const uint16_t currentDepth = allNodes[currentId].depth;
        const uint8_t currentStockRecycles = allNodes[currentId].stockRecycles;

        if (isVictory(currentBoard, rules)) {
            // Reconstruct path from current node back to root
            std::vector<CompactMove> compactPath;
            uint32_t curr = currentId;
            while (curr != 0) {
                compactPath.push_back(allNodes[curr].move);
                curr = allNodes[curr].parentId;
            }
            std::reverse(compactPath.begin(), compactPath.end());

            // Notations are populated in a single pass by verifyAndAnnotateSolution()
            std::vector<SolverMove> path;
            path.reserve(compactPath.size());
            for (const auto& cm : compactPath) {
                path.push_back(toSolverMove(cm));
            }

            result.solved = true;
            result.moves = std::move(path);
            break;
        }

        if (currentDepth >= maxDepth) {
            continue;
        }

        candidates.clear();

        if (rules.mechanic == SolverMechanic::Pairing) {
            // Pyramid Kings (not in Sum-12 Pyramid Dozen)
            if (!rules.pyramidSum12) {
                for (size_t i = 0; i < currentBoard.numPiles; ++i) {
                    if (!isCardPlayableInPyramid(currentBoard, i) || currentBoard.piles[i].empty()) continue;
                    const auto& c = currentBoard.piles[i].back();
                    if (c.rank() == Rank::King) {
                        CompactMove cm{SolverMove::Action::MoveCards, static_cast<uint8_t>(i), static_cast<uint8_t>(currentBoard.piles[i].count - 1), 2};
                        candidates.push_back(cm);
                    }
                }
            }

            // Pyramid Pairs totaling 13 (or 12 + Q+K for Pyramid Dozen)
            for (size_t a = 0; a < currentBoard.numPiles; ++a) {
                if (rules.pyramidSum12 && a < 3) continue;
                if (!isCardPlayableInPyramid(currentBoard, a) || currentBoard.piles[a].empty()) continue;
                int rankA = static_cast<int>(currentBoard.piles[a].back().rank());
                for (size_t b = a + 1; b < currentBoard.numPiles; ++b) {
                    if (rules.pyramidSum12 && b < 3) continue;
                    if (!isCardPlayableInPyramid(currentBoard, b) || currentBoard.piles[b].empty()) continue;
                    int rankB = static_cast<int>(currentBoard.piles[b].back().rank());
                    const bool match = rules.pyramidSum12
                        ? ((rankA + rankB == 12) || (rankA == 12 && rankB == 13) || (rankA == 13 && rankB == 12))
                        : (rankA + rankB == 13);
                    if (match) {
                        CompactMove cm{SolverMove::Action::PairPyramid, static_cast<uint8_t>(a), static_cast<uint8_t>(currentBoard.piles[a].count - 1), 2, static_cast<uint8_t>(b)};
                        candidates.push_back(cm);
                    }
                }
            }

            // Draw Stock
            if (!rules.pyramidSum12 && currentBoard.numPiles > 0 && (!currentBoard.piles[0].empty() || (currentBoard.numPiles > 1 && !currentBoard.piles[1].empty() && currentStockRecycles < 3))) {
                CompactMove cm{SolverMove::Action::DrawStock, 0, 0, 1};
                candidates.push_back(cm);
            }
        } else if (rules.mechanic == SolverMechanic::Clearing) {
            if (rules.stripteaseMode) {
                for (size_t s = 8; s <= 11 && s < currentBoard.numPiles; ++s) {
                    if (currentBoard.piles[s].count <= 1) continue;
                    size_t topIdx = currentBoard.piles[s].count - 1;
                    bool pushedEmpty = false;
                    for (size_t f = 2; f <= 7 && f < currentBoard.numPiles; ++f) {
                        if (currentBoard.piles[f].empty()) {
                            if (pushedEmpty) continue;
                            if (canMoveCards(currentBoard, static_cast<uint8_t>(s), topIdx, static_cast<uint8_t>(f), rules)) {
                                CompactMove cm{SolverMove::Action::MoveCards, static_cast<uint8_t>(s), static_cast<uint8_t>(topIdx), static_cast<uint8_t>(f)};
                                candidates.push_back(cm);
                                pushedEmpty = true;
                            }
                        } else if (canMoveCards(currentBoard, static_cast<uint8_t>(s), topIdx, static_cast<uint8_t>(f), rules)) {
                            CompactMove cm{SolverMove::Action::MoveCards, static_cast<uint8_t>(s), static_cast<uint8_t>(topIdx), static_cast<uint8_t>(f)};
                            candidates.push_back(cm);
                        }
                    }
                }
            } else {
                uint8_t foundIdx = 1;
                for (size_t i = 0; i < currentBoard.numPiles; ++i) {
                    if (currentBoard.piles[i].type == PileType::Foundation) {
                        foundIdx = static_cast<uint8_t>(i);
                        break;
                    }
                }
                for (size_t s = 0; s < currentBoard.numPiles; ++s) {
                    if (currentBoard.piles[s].type != PileType::Tableau || currentBoard.piles[s].empty()) continue;
                    size_t topIdx = currentBoard.piles[s].count - 1;
                    if (canMoveCards(currentBoard, static_cast<uint8_t>(s), topIdx, foundIdx, rules)) {
                        CompactMove cm{SolverMove::Action::MoveCards, static_cast<uint8_t>(s), static_cast<uint8_t>(topIdx), foundIdx};
                        candidates.push_back(cm);
                    }
                }
                for (size_t i = 0; i < currentBoard.numPiles; ++i) {
                    if (currentBoard.piles[i].type == PileType::Stock && !currentBoard.piles[i].empty()) {
                        CompactMove cm{SolverMove::Action::DrawStock, static_cast<uint8_t>(i), 0, foundIdx};
                        candidates.push_back(cm);
                        break;
                    }
                }
            }
        } else {
            bool foundDominant = false;

            auto findBestFoundation = [&](size_t srcPile, size_t topCardIdx) -> int {
                const Suit cardSuit = currentBoard.piles[srcPile].cards[topCardIdx].suit();
                int fallback = -1;
                size_t foundOrd = 0;
                for (size_t d = 0; d < currentBoard.numPiles; ++d) {
                    if (currentBoard.piles[d].type != PileType::Foundation) continue;
                    if (canMoveCards(currentBoard, static_cast<uint8_t>(srcPile), topCardIdx, static_cast<uint8_t>(d), rules)) {
                        if ((foundOrd % 4) == static_cast<size_t>(cardSuit)) {
                            return static_cast<int>(d);
                        }
                        if (fallback < 0) fallback = static_cast<int>(d);
                    }
                    ++foundOrd;
                }
                return fallback;
            };

            const bool noTabToTab = (rules.tableauBuild == TableauBuildRule::None || rules.allowWasteDropOnly);

            // 1. Dominant Safe Moves (Ace/2 to SuitUp, or any forced foundation move when no tableau-to-tableau building exists)
            if ((rules.foundationMode == FoundationMode::SuitUp && !rules.deucesAndQueens && !rules.zerlineMode) ||
                (rules.foundationMode == FoundationMode::CanfieldWrap && rules.canfieldBaseRank > 0 &&
                 rules.moveGroup == MoveGroupRule::SingleCard && rules.tableauBuild == TableauBuildRule::SameSuit) ||
                (noTabToTab && !rules.aceyTableauSlots && (rules.foundationMode == FoundationMode::DualUpDown ||
                                rules.foundationMode == FoundationMode::RankUp))) {
                for (size_t s = 0; s < currentBoard.numPiles; ++s) {
                    const auto& src = currentBoard.piles[s];
                    if (src.type == PileType::Foundation || src.type == PileType::Stock || src.empty()) continue;
                    size_t topIdx = src.count - 1;
                    const auto& card = src.cards[topIdx];
                    if (!card.faceUp()) continue;

                    const bool isDominantCandidate =
                        noTabToTab ||
                        (rules.moveGroup == MoveGroupRule::SingleCard && rules.tableauBuild == TableauBuildRule::SameSuit) ||
                        (rules.foundationMode == FoundationMode::SuitUp &&
                         (card.rank() == Rank::Ace || card.rank() == Rank::Two));
                    if (isDominantCandidate) {
                        int bestF = -1;
                        int matchCount = 0;
                        if (rules.foundationMode == FoundationMode::DualUpDown) {
                            for (size_t d = 0; d < currentBoard.numPiles; ++d) {
                                if (currentBoard.piles[d].type == PileType::Foundation &&
                                    canMoveCards(currentBoard, static_cast<uint8_t>(s), topIdx, static_cast<uint8_t>(d), rules)) {
                                    if (bestF < 0) bestF = static_cast<int>(d);
                                    ++matchCount;
                                }
                            }
                            if (matchCount != 1) bestF = -1;
                        } else {
                            bestF = findBestFoundation(s, topIdx);
                        }
                        if (bestF >= 0) {
                            CompactMove cm{SolverMove::Action::MoveCards, static_cast<uint8_t>(s), static_cast<uint8_t>(topIdx), static_cast<uint8_t>(bestF)};
                            candidates.clear();
                            candidates.push_back(cm);
                            foundDominant = true;
                            break;
                        }
                    }
                }
            }

            if (!foundDominant) {
                // 2. Foundation Moves
                if (rules.foundationMode != FoundationMode::CompletedRun) {
                    for (size_t s = 0; s < currentBoard.numPiles; ++s) {
                        const auto& src = currentBoard.piles[s];
                        if (src.type == PileType::Foundation || src.type == PileType::Stock || src.empty()) continue;
                        size_t topIdx = src.count - 1;
                        if (!src.cards[topIdx].faceUp()) continue;

                        if (rules.aceyTableauSlots) {
                            bool pushedUp = false;
                            bool pushedDown = false;
                            for (size_t d = 0; d < currentBoard.numPiles; ++d) {
                                if (d == s || currentBoard.piles[d].type != PileType::Foundation) continue;
                                const bool isDown = (d >= rules.downFoundationStart);
                                if (isDown ? pushedDown : pushedUp) continue;
                                if (canMoveCards(currentBoard, static_cast<uint8_t>(s), topIdx, static_cast<uint8_t>(d), rules)) {
                                    CompactMove cm{SolverMove::Action::MoveCards, static_cast<uint8_t>(s), static_cast<uint8_t>(topIdx), static_cast<uint8_t>(d)};
                                    candidates.push_back(cm);
                                    if (isDown) pushedDown = true; else pushedUp = true;
                                }
                            }
                        } else {
                            int bestF = findBestFoundation(s, topIdx);
                            if (bestF >= 0) {
                                CompactMove cm{SolverMove::Action::MoveCards, static_cast<uint8_t>(s), static_cast<uint8_t>(topIdx), static_cast<uint8_t>(bestF)};
                                candidates.push_back(cm);
                            }
                        }
                    }
                }

                // 3. Tableau-to-Tableau, Tableau-to-FreeCell, and FreeCell-to-Tableau Moves
                for (size_t s = 0; s < currentBoard.numPiles; ++s) {
                    const auto& src = currentBoard.piles[s];
                    if (src.type != PileType::Tableau && src.type != PileType::Waste && src.type != PileType::FreeCell) continue;
                    if (src.empty()) continue;

                    bool pushedFreeCellForThisPile = false;

                    for (size_t cIdx = 0; cIdx < src.count; ++cIdx) {
                        if (!src.cards[cIdx].faceUp()) continue;

                        if ((src.type == PileType::Waste || src.type == PileType::FreeCell) && cIdx + 1 != src.count) {
                            continue;
                        }
                        if ((rules.winOnFourSuitRuns || rules.winOnFourAltRuns) && src.type == PileType::Tableau && cIdx > 0 && !rules.wadingPoolReserves) {
                            const auto& prevC = src.cards[cIdx - 1];
                            const auto& curC = src.cards[cIdx];
                            const bool linked = rules.winOnFourSuitRuns
                                ? (prevC.suit() == curC.suit() && static_cast<int>(prevC.rank()) == static_cast<int>(curC.rank()) + 1)
                                : (isRedSuit(prevC.suit()) != isRedSuit(curC.suit()) && static_cast<int>(prevC.rank()) == static_cast<int>(curC.rank()) + 1);
                            if (linked) continue;
                        }

                        bool pushedEmptyTableau = false;

                        for (size_t d = 0; d < currentBoard.numPiles; ++d) {
                            if (d == s) continue;
                            const auto& dst = currentBoard.piles[d];

                            if (src.type == PileType::FreeCell && dst.type == PileType::FreeCell) {
                                continue;
                            }

                            if (src.type == PileType::Tableau && cIdx == 0 && dst.type == PileType::Tableau && dst.empty()) {
                                continue;
                            }

                            if (dst.type == PileType::Tableau && dst.empty()) {
                                if (pushedEmptyTableau) continue;
                            }

                            if (src.type == PileType::Tableau && dst.type == PileType::Tableau && cIdx > 0 && !dst.empty()) {
                                const auto& below = src.cards[cIdx - 1];
                                const auto& target = dst.back();
                                if (below.faceUp() && below.rank() == target.rank()) {
                                    if (below.suit() == target.suit()) {
                                        continue;
                                    }
                                    if (rules.tableauBuild == TableauBuildRule::AltColor && isRedSuit(below.suit()) == isRedSuit(target.suit())) {
                                        continue;
                                    }
                                    if (rules.tableauBuild == TableauBuildRule::AnySuit && rules.moveGroup == MoveGroupRule::OrderedRun &&
                                        !rules.pickSameSuit && !rules.pickSameColor) {
                                        if (findBestFoundation(s, cIdx - 1) < 0) continue;
                                    }
                                    if (rules.foundationMode == FoundationMode::CompletedRun && rules.decks >= 2 &&
                                        below.suit() == src.cards[cIdx].suit() && target.suit() != src.cards[cIdx].suit()) {
                                        continue;
                                    }
                                }
                            }

                            if (dst.type == PileType::Tableau) {
                                if (rules.allowWasteDropOnly && rules.decks == 1 && rules.foundationMode == FoundationMode::SuitUp) {
                                    const auto& moving = src.cards[cIdx];
                                    bool deadInvert = false;
                                    for (size_t k = 0; k < dst.count; ++k) {
                                        if (dst.cards[k].suit() == moving.suit() &&
                                            static_cast<int>(dst.cards[k].rank()) < static_cast<int>(moving.rank())) {
                                            deadInvert = true;
                                            break;
                                        }
                                    }
                                    if (deadInvert) continue;
                                }
                                if (canMoveCards(currentBoard, static_cast<uint8_t>(s), cIdx, static_cast<uint8_t>(d), rules)) {
                                    CompactMove cm{SolverMove::Action::MoveCards, static_cast<uint8_t>(s), static_cast<uint8_t>(cIdx), static_cast<uint8_t>(d)};
                                    candidates.push_back(cm);
                                    if (dst.empty() && !(rules.reserveMask & (1ULL << d)) && !(rules.gothamWaste && d >= 18 && d <= 20)) pushedEmptyTableau = true;
                                }
                            } else if (dst.type == PileType::FreeCell && rules.hasFreeCells) {
                                if (cIdx + 1 == src.count && dst.empty() && !pushedFreeCellForThisPile) {
                                    if (canMoveCards(currentBoard, static_cast<uint8_t>(s), cIdx, static_cast<uint8_t>(d), rules)) {
                                        CompactMove cm{SolverMove::Action::MoveCards, static_cast<uint8_t>(s), static_cast<uint8_t>(cIdx), static_cast<uint8_t>(d)};
                                        candidates.push_back(cm);
                                        pushedFreeCellForThisPile = true;
                                    }
                                }
                            }
                        }
                    }
                }

                // 4. Stock Draw Move
                if (rules.bavarianMode && currentBoard.numPiles >= 12) {
                    if (!currentBoard.piles[11].empty()) {
                        CompactMove cm{SolverMove::Action::DrawStock, 11, 0, 10};
                        candidates.push_back(cm);
                    }
                } else if (rules.dutchMode && currentBoard.numPiles >= 13) {
                    if (!currentBoard.piles[12].empty()) {
                        CompactMove cm{SolverMove::Action::DrawStock, 12, 0, 11};
                        candidates.push_back(cm);
                    }
                } else if (rules.reservesAlhambra && currentBoard.numPiles >= 14) {
                    if (!currentBoard.piles[13].empty() || (!currentBoard.piles[12].empty() && currentStockRecycles < rules.maxStockRecycles)) {
                        CompactMove cm{SolverMove::Action::DrawStock, 13, 0, 12};
                        candidates.push_back(cm);
                    }
                } else if (currentBoard.numPiles > 0 && currentBoard.piles[0].type == PileType::Stock &&
                    !(rules.tableauBuild == TableauBuildRule::None && !rules.aceyTableauSlots && !candidates.empty())) {
                    const auto& stock = currentBoard.piles[0];
                    bool canDraw = !stock.empty();
                    if (!canDraw && rules.trapdoorStock && currentBoard.numPiles > 29) {
                        for (size_t rz = 20; rz <= 29; ++rz) {
                            if (!currentBoard.piles[rz].empty()) { canDraw = true; break; }
                        }
                    }
                    if (canDraw && rules.blockStockWhenWasteNonEmpty &&
                        currentBoard.numPiles > 1 && currentBoard.piles[1].type == PileType::Waste &&
                        !currentBoard.piles[1].empty()) {
                        canDraw = false;
                    }
                    if (canDraw && rules.requireNonEmptyBeforeStockDeal) {
                        for (size_t p = 0; p < currentBoard.numPiles; ++p) {
                            if (currentBoard.piles[p].type == PileType::Tableau &&
                                (rules.reserveMask & (1ULL << p)) == 0 &&
                                currentBoard.piles[p].empty()) {
                                canDraw = false;
                                break;
                            }
                        }
                    }
                    if (!canDraw && rules.uskGatherRedeal && currentStockRecycles < rules.maxStockRecycles) {
                        canDraw = true;
                    }
                    if (!canDraw && rules.stockMode == StockMode::WasteDraw && rules.allowStockRecycle &&
                        currentBoard.numPiles > 1 && currentBoard.piles[1].type == PileType::Waste &&
                        !currentBoard.piles[1].empty() && currentStockRecycles < rules.maxStockRecycles) {
                        canDraw = true;
                    }
                    if (canDraw) {
                        CompactMove cm{SolverMove::Action::DrawStock, 0, 0, 1};
                        candidates.push_back(cm);
                    }
                }
            }
        }

        // Apply candidate moves and push valid, unvisited children
        for (const auto& sm : candidates) {
            CompactBoard nextBoard = currentBoard;
            bool ok = false;
            uint8_t nextRecycle = currentStockRecycles;

            if (sm.action == SolverMove::Action::DrawStock) {
                if (sm.fromPile < nextBoard.numPiles && nextBoard.piles[sm.fromPile].empty()) {
                    ++nextRecycle;
                }
                ok = drawFromStock(nextBoard, rules, currentStockRecycles);
            } else if (sm.action == SolverMove::Action::PairPyramid) {
                ok = executePyramidPair(nextBoard, sm.fromPile, sm.secondFromPile, sm.toPile);
            } else {
                ok = executeMove(nextBoard, sm.fromPile, sm.cardIndex, sm.toPile, rules);
            }

            if (!ok) continue;

            if (rules.allowWasteDropOnly && sm.action == SolverMove::Action::MoveCards &&
                nextBoard.piles[sm.toPile].type == PileType::Tableau &&
                hasWasteDropDeadlock(nextBoard, rules)) {
                continue;
            }

            uint64_t nextHash = computeBoardHash(nextBoard);
            if (!visited.insert(nextHash).second) {
                continue; // Already visited this state topology
            }

            uint32_t nextId = static_cast<uint32_t>(allNodes.size());
            SearchNode& child = allNodes.emplace_back();
            child.id = nextId;
            child.parentId = currentId;
            child.move = sm;
            child.depth = currentDepth + 1;
            child.stockRecycles = nextRecycle;
            child.board = packBoard(nextBoard);
            child.score = evaluateHeuristic(nextBoard, rules);

            if (child.depth >= 2u && child.score > bestPartialScore) {
                bestPartialScore = child.score;
                bestPartialId = nextId;
            }
            openQueue.push(nextId);
        }
    }

    if (!result.solved && !result.cancelled && bestPartialId != 0) {
        std::vector<CompactMove> compactPath;
        uint32_t trace = bestPartialId;
        while (trace != 0) {
            compactPath.push_back(allNodes[trace].move);
            trace = allNodes[trace].parentId;
        }
        std::reverse(compactPath.begin(), compactPath.end());

        SolitaireBoard replayBoard = initialBoard;
        std::vector<SolverMove> path;
        path.reserve(compactPath.size());
        for (const auto& cm : compactPath) {
            SolverMove sm{};
            sm.action = cm.action;
            sm.fromPile = cm.fromPile;
            sm.cardIndex = cm.cardIndex;
            sm.toPile = cm.toPile;
            sm.secondFromPile = cm.secondFromPile;
            sm.notation = buildMoveNotation(replayBoard, sm);
            path.push_back(std::move(sm));

            if (sm.action == SolverMove::Action::DrawStock) {
                replayBoard.drawFromStock();
            } else if (sm.action == SolverMove::Action::PairPyramid) {
                replayBoard.executePyramidPair(sm.fromPile, sm.secondFromPile, sm.toPile);
            } else {
                replayBoard.executeMove(sm.fromPile, sm.cardIndex, sm.toPile, true);
            }
        }
        result.moves = std::move(path);
        result.isPartialDemo = !result.moves.empty();
    }

    auto endTime = std::chrono::high_resolution_clock::now();
    result.solveTimeMs = std::chrono::duration<float, std::milli>(endTime - startTime).count();
    result.statesExplored = statesCount;

    return result;
}

} // namespace

SolveResult SolitaireSolver::solve(
    const SolitaireBoard& initialBoard,
    uint32_t maxStates,
    float timeoutMs,
    std::atomic<bool>* cancelSignal
) {
    SolveResult res = solveInternal(initialBoard, maxStates, timeoutMs, cancelSignal);
    verifyAndAnnotateSolution(initialBoard, res, cancelSignal);
    return res;
}

bool SolitaireSolver::isDealSolvable(uint32_t seed, GameVariant variant, float timeoutMs, std::atomic<bool>* cancelSignal) {
    SolitaireBoard testBoard;
    testBoard.newDeal(seed, variant);
    SolveResult res = solve(testBoard, 15000, timeoutMs, cancelSignal);
    return res.solved;
}

bool SolitaireSolver::isDealSolvable(uint32_t seed, const SolitaireGameDef& def, float timeoutMs, std::atomic<bool>* cancelSignal) {
    if (!def.supportsSolver) return true;
    SolitaireBoard testBoard;
    testBoard.setSolverSimulation(true);
    testBoard.newDeal(seed, def);
    SolveResult res = solve(testBoard, 15000, timeoutMs, cancelSignal);
    return res.solved;
}

} // namespace solengine