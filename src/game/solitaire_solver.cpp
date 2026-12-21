#include "solengine/solitaire_solver.hpp"
#include <chrono>
#include <fstream>
#include <iostream>
#include <mutex>
#include <unordered_set>
#include <queue>
#include <memory>
#include <algorithm>
#include <vector>
#include <cstdint>
#include <cstring>
#include <string>

namespace solengine {

std::string formatCardNotation(Suit suit, Rank rank) {
    const char* suits[] = { "♠", "♡", "♢", "♣" };
    const char* ranks[] = { "", "A", "2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K" };
    uint8_t sIdx = static_cast<uint8_t>(suit) % 4;
    uint8_t rIdx = static_cast<uint8_t>(rank);
    if (rIdx < 1 || rIdx > 13) rIdx = 1;
    return std::string(suits[sIdx]) + ranks[rIdx];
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

// Open-addressing 64-bit hash set (contiguous vector, zero per-node heap allocations)
class FlatHashSet64 {
public:
    struct InsertResult {
        bool second;
    };

    void reserve(size_t expectedCount) {
        size_t need = 64u;
        const size_t target = expectedCount * 2u;
        while (need < target && need < (1u << 24)) {
            need <<= 1;
        }
        if (need > table_.size()) {
            rehash(need);
        }
    }

    InsertResult insert(uint64_t key) {
        // Remap 0 -> 1 so 0 can serve as the empty slot sentinel
        if (key == 0ull) key = 1ull;
        if (table_.empty()) {
            rehash(1024u);
        } else if ((size_ + 1u) * 2u > table_.size()) {
            rehash(table_.size() * 2u);
        }
        const size_t mask = table_.size() - 1u;
        size_t idx = mix(key) & mask;
        while (true) {
            uint64_t cur = table_[idx];
            if (cur == 0ull) {
                table_[idx] = key;
                ++size_;
                return {true};
            }
            if (cur == key) {
                return {false};
            }
            idx = (idx + 1u) & mask;
        }
    }

private:
    static inline size_t mix(uint64_t x) noexcept {
        x ^= x >> 30;
        x *= 0xbf58476d1ce4e5b9ull;
        x ^= x >> 27;
        x *= 0x94d049bb133111ebull;
        x ^= x >> 31;
        return static_cast<size_t>(x);
    }

    void rehash(size_t newCap) {
        std::vector<uint64_t> next(newCap, 0ull);
        const size_t mask = newCap - 1u;
        for (uint64_t k : table_) {
            if (k == 0ull) continue;
            size_t idx = mix(k) & mask;
            while (next[idx] != 0ull) {
                idx = (idx + 1u) & mask;
            }
            next[idx] = k;
        }
        table_.swap(next);
    }

    std::vector<uint64_t> table_;
    size_t size_{0};
};

uint64_t hashScriptedSnapshot(const SolitaireBoard::ScriptedSnapshot& snap) noexcept {
    uint64_t h = 14695981039346656037ull;
    auto mix = [&](uint64_t v) noexcept {
        h ^= v;
        h *= 1099511628211ull;
    };
    for (const auto& p : snap.piles) {
        mix(0xFF00u | static_cast<uint64_t>(p.cards.size()));
        for (const auto& c : p.cards) {
            mix(static_cast<uint64_t>(c.id) | (c.faceUp ? 0x100ull : 0ull) | (static_cast<uint64_t>(c.tags.size()) << 12));
            for (const auto& t : c.tags) {
                for (char ch : t) mix(static_cast<uint8_t>(ch));
            }
        }
    }
    for (const auto& [k, v] : snap.blackboard.intStats) {
        for (char ch : k) mix(static_cast<uint8_t>(ch));
        mix(static_cast<uint64_t>(static_cast<uint32_t>(v)));
    }
    return h;
}

SolveResult solveScriptedBoard(
    const SolitaireBoard& initialBoard,
    uint32_t maxStates,
    float timeoutMs,
    std::atomic<bool>* cancelSignal
) {
    auto startTime = std::chrono::high_resolution_clock::now();
    SolveResult result{};

    SolitaireBoard simBoard;
    simBoard.setSolverSimulation(true);
    simBoard.setLayoutSeed(initialBoard.layoutSeed());
    simBoard.setSafeAreaInsets(initialBoard.safeTop(), initialBoard.safeRight(),
                               initialBoard.safeBottom(), initialBoard.safeLeft());
    simBoard.computeLayout(initialBoard.viewportWidth(), initialBoard.viewportHeight());
    simBoard.newDeal(initialBoard.seed(), initialBoard.activeGameDef());
    auto rootSnap = initialBoard.captureSnapshot();
    rootSnap.blackboard.widgetCards.clear();
    rootSnap.blackboard.badges.clear();
    simBoard.restoreSnapshot(rootSnap);

    if (simBoard.gameStatus() == GameStatus::Victory) {
        result.solved = true;
        return result;
    }

    struct ScriptNode {
        uint32_t id{0};
        uint32_t parentId{0};
        uint32_t depth{0};
        int32_t score{0};
        SolverMove move{};
        SolitaireBoard::ScriptedSnapshot snapshot;
    };

    std::vector<ScriptNode> nodes;
    nodes.reserve(std::min<size_t>(maxStates, 4096u));

    auto cmp = [&nodes](uint32_t a, uint32_t b) {
        return nodes[a].score < nodes[b].score;
    };
    std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> open(cmp);
    FlatHashSet64 visited;
    visited.reserve(std::min<size_t>(maxStates * 2, 8192u));

    ScriptNode root{};
    root.id = 0;
    root.snapshot = simBoard.captureSnapshot();
    root.score = simBoard.evaluateScriptHeuristic();
    visited.insert(hashScriptedSnapshot(root.snapshot));
    nodes.push_back(std::move(root));
    open.push(0);

    const uint32_t cappedMax = std::min<uint32_t>(maxStates, 250000u);
    uint32_t bestPartialId = 0;
    int32_t bestPartialScore = -2147483647;

    while (!open.empty()) {
        if (cancelSignal && cancelSignal->load(std::memory_order_relaxed)) {
            result.cancelled = true;
            break;
        }
        auto now = std::chrono::high_resolution_clock::now();
        float elapsed = std::chrono::duration<float, std::milli>(now - startTime).count();
        if (elapsed >= timeoutMs) {
            result.timedOut = true;
            break;
        }
        if (nodes.size() >= cappedMax) {
            result.timedOut = true;
            break;
        }

        uint32_t curId = open.top();
        open.pop();
        ++result.statesExplored;

        const SolitaireBoard::ScriptedSnapshot curSnap = nodes[curId].snapshot;
        const uint32_t curDepth = nodes[curId].depth;
        const uint32_t maxDepth = (maxStates > 32000u) ? 640u : 256u;
        if (curDepth >= maxDepth) continue;

        auto tryPushChild = [&](SolverMove mv) -> bool {
            GameStatus st = simBoard.gameStatus();
            if (st == GameStatus::Defeat) {
                return false;
            }
            auto childSnap = simBoard.captureSnapshot();
            uint64_t h = hashScriptedSnapshot(childSnap);
            if (!visited.insert(h).second && st != GameStatus::Victory) {
                return false;
            }

            ScriptNode child{};
            child.id = static_cast<uint32_t>(nodes.size());
            child.parentId = curId;
            child.depth = curDepth + 1;
            child.move = std::move(mv);
            child.snapshot = std::move(childSnap);
            child.score = simBoard.evaluateScriptHeuristic() - static_cast<int32_t>(child.depth) * 2;
            uint32_t childId = child.id;
            const int32_t childScore = child.score;
            const uint32_t childDepth = child.depth;
            nodes.push_back(std::move(child));
            if (childDepth >= 2u && childScore > bestPartialScore) {
                bestPartialScore = childScore;
                bestPartialId = childId;
            }

            if (st == GameStatus::Victory) {
                std::vector<SolverMove> path;
                uint32_t trace = childId;
                while (trace != 0) {
                    path.push_back(nodes[trace].move);
                    trace = nodes[trace].parentId;
                }
                std::reverse(path.begin(), path.end());
                result.moves = std::move(path);
                result.solved = true;
                return true;
            }
            open.push(childId);
            return false;
        };

        const size_t pCount = curSnap.piles.size();
        const auto& adef = simBoard.activeGameDef();

        // 1. Enumerate card clicks (RPG / activation / Golf / Pyramid Kings).
        //    Skip for "building" games that already expose can_drop (where on_card_click is
        //    a convenience auto-drop shortcut) to avoid evaluating every playable card twice.
        if (simBoard.hasScriptCardClick() && !(adef.mechanic == "building" && simBoard.hasScriptCanDrop())) {
            simBoard.restoreSnapshot(curSnap);
            for (size_t p = 0; p < pCount; ++p) {
                if (cancelSignal && cancelSignal->load(std::memory_order_relaxed)) {
                    auto end = std::chrono::high_resolution_clock::now();
                    result.solveTimeMs = std::chrono::duration<float, std::milli>(end - startTime).count();
                    return result;
                }
                if (simBoard.hasScriptStockClick() && curSnap.piles[p].type == PileType::Stock) continue;
                if (adef.mechanic == "clearing" && curSnap.piles[p].type == PileType::Foundation) continue;
                const size_t cCount = curSnap.piles[p].cards.size();
                if (cCount == 0) continue;
                size_t cIdx = cCount - 1;
                if (simBoard.hasScriptCanPick() && !simBoard.canPickScriptCard(static_cast<uint8_t>(p), cIdx)) continue;
                // For pair-targeting games (e.g. Thirteens Infinite, Apophis, Triangle), on_card_click
                // on non-Kings only sets a UI selection highlight; pairs are enumerated directly in Step 3.
                if (simBoard.hasScriptCanTarget() && static_cast<int>(curSnap.piles[p].cards[cIdx].rank) < 10) continue;
                SolverMove mv{};
                mv.action = SolverMove::Action::ClickCard;
                mv.fromPile = static_cast<uint8_t>(p);
                mv.cardIndex = static_cast<uint8_t>(cIdx);
                mv.toPile = static_cast<uint8_t>(p);
                mv.notation = buildMoveNotation(simBoard, mv);
                if (simBoard.smartMove(static_cast<uint8_t>(p), cIdx)) {
                    if (tryPushChild(std::move(mv))) {
                        auto end = std::chrono::high_resolution_clock::now();
                        result.solveTimeMs = std::chrono::duration<float, std::milli>(end - startTime).count();
                        return result;
                    }
                    simBoard.restoreSnapshot(curSnap);
                }
            }
        }

        // 2. Enumerate pile-to-pile moves (can_pick + can_drop)
        //    Skip for "clearing" games that already expose on_card_click (e.g. Golf/TriPeaks/Peradventure)
        //    where click-to-clear already performs the exact Foundation drop.
        bool tookForcedFoundation = false;
        if (simBoard.hasScriptCanDrop() && !(adef.mechanic == "clearing" && simBoard.hasScriptCardClick())) {
            const bool singleOnly = (adef.moveGroup == "single");
            const bool gridGapOnly = (adef.layout == "grid" && adef.foundationMode == "none");
            const bool forceFoundations =
                (adef.foundationMode == "suit_up" || adef.foundationMode == "canfield_wrap" ||
                 adef.foundationMode == "custom" || adef.foundationMode == "rank_up" ||
                 adef.foundationMode == "dual_updown") &&
                (adef.tableauBuild != "alt_color" ||
                 adef.id == "persian_patience" || adef.id == "seven_devils" ||
                 adef.id == "british_constitution" || adef.id == "gavotte" ||
                 adef.id == "kingsdown_eights" || adef.id == "rouge_et_noir" ||
                 adef.id == "following");
            simBoard.restoreSnapshot(curSnap);

            // Fast dominance pass: take safe foundation promotions immediately
            const bool skipForce = (adef.id == "zodiac" && (!curSnap.piles[40].cards.empty() || !curSnap.piles[41].cards.empty()));
            if (forceFoundations && !skipForce) {
                for (size_t p = 0; p < pCount && !tookForcedFoundation; ++p) {
                    if (curSnap.piles[p].type == PileType::Foundation) continue;
                    if (simBoard.hasScriptStockClick() && curSnap.piles[p].type == PileType::Stock) continue;
                    const size_t cCount = curSnap.piles[p].cards.size();
                    if (cCount == 0) continue;
                    const size_t fStart = (adef.id == "archway" && p >= 12 && p <= 24) ? 0 : (cCount - 1);
                    for (size_t cIdx = fStart; cIdx < cCount && !tookForcedFoundation; ++cIdx) {
                    const bool isEndsOnly = (adef.id == "labyrinth" || adef.id == "parallels");
                    if (isEndsOnly && cIdx > 0 && cIdx + 1 < cCount) continue;
                    if (simBoard.hasScriptCanPick() && !simBoard.canPickScriptCard(static_cast<uint8_t>(p), cIdx)) {
                        continue;
                    }
                    for (size_t dst = 0; dst < pCount; ++dst) {
                        if (dst == p || curSnap.piles[dst].type != PileType::Foundation) continue;
                        if (!simBoard.canMoveCards(static_cast<uint8_t>(p), cIdx, static_cast<uint8_t>(dst))) continue;
                        SolverMove mv{};
                        mv.action = SolverMove::Action::MoveCards;
                        mv.fromPile = static_cast<uint8_t>(p);
                        mv.cardIndex = static_cast<uint8_t>(cIdx);
                        mv.toPile = static_cast<uint8_t>(dst);
                        mv.notation = buildMoveNotation(simBoard, mv);
                        if (simBoard.executeMove(static_cast<uint8_t>(p), cIdx, static_cast<uint8_t>(dst), false)) {
                            if (tryPushChild(std::move(mv))) {
                                auto end = std::chrono::high_resolution_clock::now();
                                result.solveTimeMs = std::chrono::duration<float, std::milli>(end - startTime).count();
                                return result;
                            }
                            simBoard.restoreSnapshot(curSnap);
                            tookForcedFoundation = true;
                            break;
                        }
                    }
                    }
                }
            }

            if (!tookForcedFoundation) for (size_t p = 0; p < pCount; ++p) {
                if (cancelSignal && cancelSignal->load(std::memory_order_relaxed)) {
                    auto end = std::chrono::high_resolution_clock::now();
                    result.solveTimeMs = std::chrono::duration<float, std::milli>(end - startTime).count();
                    return result;
                }
                if (simBoard.hasScriptStockClick() && curSnap.piles[p].type == PileType::Stock) continue;
                const size_t cCount = curSnap.piles[p].cards.size();
                if (cCount == 0) continue;
                const bool pileTopOnly = singleOnly ||
                    curSnap.piles[p].type == PileType::Waste ||
                    curSnap.piles[p].type == PileType::Foundation ||
                    curSnap.piles[p].type == PileType::FreeCell;
                const size_t startIdx = pileTopOnly ? (cCount - 1) : 0;
                for (size_t cIdx = startIdx; cIdx < cCount; ++cIdx) {
                    const bool isEndsOnly = (adef.id == "labyrinth" || adef.id == "parallels");
                    if (isEndsOnly && cIdx > 0 && cIdx + 1 < cCount) continue;
                    if (simBoard.hasScriptCanPick() && !simBoard.canPickScriptCard(static_cast<uint8_t>(p), cIdx)) {
                        continue;
                    }
                    bool seenEmptyFreeCell = false;
                    bool seenEmptySym = false;
                    const bool isQuilt = (adef.id == "crazy_quilt" || adef.id == "indian_carpet" || adef.id == "persian_rug");
                    const bool isZodiac = (adef.id == "zodiac");
                    const bool isImg13 = (adef.id == "imaginary_thirteen");
                    const bool isMillCell = (adef.id == "milligan_cell");
                    for (size_t dst = 0; dst < pCount; ++dst) {
                        if (dst == p) continue;
                        const auto dstType = curSnap.piles[dst].type;
                        if (dstType == PileType::Stock || dstType == PileType::Waste) continue;
                        if (gridGapOnly && dstType == PileType::Tableau && !curSnap.piles[dst].cards.empty()) continue;
                        if (isQuilt && dst >= 8 && dst <= 71) continue;
                        if (adef.id == "archway" && ((dst >= 12 && dst <= 24) || (dst >= 8 && dst <= 11 && !curSnap.piles[dst].cards.empty()))) continue;
                        if (isZodiac) {
                            if (dst <= 7 && (!curSnap.piles[40].cards.empty() || !curSnap.piles[41].cards.empty())) continue;
                            if (dst >= 8 && dst <= 31 && p >= 8 && p <= 31) continue;
                            if (dst >= 32 && dst <= 39 && (p != 40 || !curSnap.piles[dst].cards.empty())) continue;
                        }
                        if (dstType == PileType::FreeCell && curSnap.piles[dst].cards.empty()) {
                            if (seenEmptyFreeCell) continue;
                            seenEmptyFreeCell = true;
                        }
                        if (((isImg13 && dst >= 8 && dst <= 15) || (isMillCell && dst >= 18 && dst <= 21) ||
                             (dstType == PileType::Tableau && (adef.tableauBuild == "any" || (adef.tableauBuild == "none" && adef.id != "four_winds")))) &&
                            curSnap.piles[dst].cards.empty()) {
                            if (seenEmptySym) continue;
                            seenEmptySym = true;
                        }
                        if (!simBoard.canMoveCards(static_cast<uint8_t>(p), cIdx, static_cast<uint8_t>(dst))) {
                            continue;
                        }
                        SolverMove mv{};
                        mv.action = SolverMove::Action::MoveCards;
                        mv.fromPile = static_cast<uint8_t>(p);
                        mv.cardIndex = static_cast<uint8_t>(cIdx);
                        mv.toPile = static_cast<uint8_t>(dst);
                        mv.notation = buildMoveNotation(simBoard, mv);
                        if (simBoard.executeMove(static_cast<uint8_t>(p), cIdx, static_cast<uint8_t>(dst), false)) {
                            if (tryPushChild(std::move(mv))) {
                                auto end = std::chrono::high_resolution_clock::now();
                                result.solveTimeMs = std::chrono::duration<float, std::milli>(end - startTime).count();
                                return result;
                            }
                            simBoard.restoreSnapshot(curSnap);
                        }
                    }
                }
            }
        }

        // 3. Enumerate card-on-card targeting (Pyramid / Giza / Simple Pairs / Simple Addition)
        if (simBoard.hasScriptCanTarget()) {
            simBoard.restoreSnapshot(curSnap);
            for (size_t p = 0; p < pCount; ++p) {
                const size_t cCount = curSnap.piles[p].cards.size();
                if (cCount == 0) continue;
                const size_t cIdx = cCount - 1;
                if (simBoard.hasScriptCanPick() && !simBoard.canPickScriptCard(static_cast<uint8_t>(p), cIdx)) {
                    continue;
                }
                for (size_t dst = p + 1; dst < pCount; ++dst) {
                    if (curSnap.piles[dst].cards.empty()) continue;
                    const size_t dstTop = curSnap.piles[dst].cards.size() - 1;
                    if (simBoard.executeCardTarget(static_cast<uint8_t>(p), cIdx, static_cast<uint8_t>(dst), dstTop, false)) {
                        SolverMove mv{};
                        mv.action = SolverMove::Action::MoveCards;
                        mv.fromPile = static_cast<uint8_t>(p);
                        mv.cardIndex = static_cast<uint8_t>(cIdx);
                        mv.toPile = static_cast<uint8_t>(dst);
                        if (tryPushChild(std::move(mv))) {
                            auto end = std::chrono::high_resolution_clock::now();
                            result.solveTimeMs = std::chrono::duration<float, std::milli>(end - startTime).count();
                            return result;
                        }
                        simBoard.restoreSnapshot(curSnap);
                    }
                }
            }
        }

        // 4. Enumerate stock click (draw / room refill)
        if (!tookForcedFoundation && simBoard.hasScriptStockClick()) {
            simBoard.restoreSnapshot(curSnap);
            SolverMove mv{};
            mv.action = SolverMove::Action::DrawStock;
            mv.notation = buildMoveNotation(simBoard, mv);
            if (simBoard.drawFromStock()) {
                if (tryPushChild(std::move(mv))) {
                    auto end = std::chrono::high_resolution_clock::now();
                    result.solveTimeMs = std::chrono::duration<float, std::milli>(end - startTime).count();
                    return result;
                }
            }
        }

        // 5. Enumerate script-provided HUD ability actions (solver_actions -> on_card_action)
        if (!tookForcedFoundation && simBoard.hasScriptSolverActions()) {
            simBoard.restoreSnapshot(curSnap);
            const auto actions = simBoard.getScriptSolverActions();
            for (const auto& actionId : actions) {
                if (actionId.empty()) continue;
                simBoard.restoreSnapshot(curSnap);
                if (simBoard.invokeCardAction(actionId)) {
                    SolverMove mv{};
                    mv.action = SolverMove::Action::CardAction;
                    mv.actionId = actionId;
                    mv.notation = buildMoveNotation(simBoard, mv);
                    if (tryPushChild(std::move(mv))) {
                        auto end = std::chrono::high_resolution_clock::now();
                        result.solveTimeMs = std::chrono::duration<float, std::milli>(end - startTime).count();
                        return result;
                    }
                }
            }
        }
    }

    if (!result.solved && !result.cancelled && bestPartialId != 0) {
        std::vector<SolverMove> path;
        uint32_t trace = bestPartialId;
        while (trace != 0) {
            path.push_back(nodes[trace].move);
            trace = nodes[trace].parentId;
        }
        std::reverse(path.begin(), path.end());
        result.moves = std::move(path);
        result.isPartialDemo = !result.moves.empty();
    }

    auto end = std::chrono::high_resolution_clock::now();
    result.solveTimeMs = std::chrono::duration<float, std::milli>(end - startTime).count();
    return result;
}

// ============================================================================
// Compact Bitboard & Value-Type Game Model (Zero Heap Allocation)
// ============================================================================

struct CompactCard {
    uint8_t raw{0}; // bits 0..3: rank (1..13), bits 4..5: suit (0..3), bit 7: faceUp (0x80)

    constexpr CompactCard() = default;
    constexpr CompactCard(uint8_t r) : raw(r) {}
    constexpr CompactCard(Suit s, Rank r, bool faceUp)
        : raw((static_cast<uint8_t>(r) & 0x0F) |
              ((static_cast<uint8_t>(s) & 0x03) << 4) |
              (faceUp ? 0x80 : 0x00)) {}

    [[nodiscard]] constexpr Rank rank() const noexcept { return static_cast<Rank>(raw & 0x0F); }
    [[nodiscard]] constexpr Suit suit() const noexcept { return static_cast<Suit>((raw >> 4) & 0x03); }
    [[nodiscard]] constexpr bool faceUp() const noexcept { return (raw & 0x80) != 0; }
    constexpr void setFaceUp(bool up) noexcept {
        if (up) raw |= 0x80;
        else raw &= ~0x80;
    }
};

static constexpr size_t kMaxCardsPerPile = 156;
static constexpr size_t kMaxPiles = 64;

struct CompactPile {
    PileType type{PileType::Tableau};
    uint8_t count{0};
    CompactCard cards[kMaxCardsPerPile];

    [[nodiscard]] bool empty() const noexcept { return count == 0; }
    [[nodiscard]] size_t size() const noexcept { return count; }
    [[nodiscard]] const CompactCard& back() const noexcept { return cards[count - 1]; }
    [[nodiscard]] CompactCard& back() noexcept { return cards[count - 1]; }
    void push_back(CompactCard c) noexcept {
        if (count < kMaxCardsPerPile) {
            cards[count++] = c;
        }
    }
    void pop_back() noexcept { if (count > 0) --count; }
};

struct CompactBoard {
    uint8_t numPiles{0};
    CompactPile piles[kMaxPiles];
};

// Compact packed representation (~388 B vs 6,785 B) for storing open/closed nodes in the search arena
static constexpr size_t kMaxPackedCards = 256;
struct PackedBoard {
    uint8_t numPiles{0};
    uint16_t totalCards{0};
    PileType pileTypes[kMaxPiles]{};
    uint8_t pileCounts[kMaxPiles]{};
    CompactCard cards[kMaxPackedCards]{};
};

inline PackedBoard packBoard(const CompactBoard& src) noexcept {
    PackedBoard dst{};
    dst.numPiles = std::min<uint8_t>(src.numPiles, static_cast<uint8_t>(kMaxPiles));
    size_t cursor = 0;
    for (uint8_t p = 0; p < dst.numPiles; ++p) {
        dst.pileTypes[p] = src.piles[p].type;
        const size_t cnt = std::min<size_t>(src.piles[p].count, kMaxPackedCards - cursor);
        dst.pileCounts[p] = static_cast<uint8_t>(cnt);
        if (cnt > 0) {
            std::memcpy(&dst.cards[cursor], src.piles[p].cards, cnt * sizeof(CompactCard));
            cursor += cnt;
        }
    }
    dst.totalCards = static_cast<uint16_t>(cursor);
    return dst;
}

inline CompactBoard unpackBoard(const PackedBoard& src) noexcept {
    CompactBoard dst{};
    dst.numPiles = std::min<uint8_t>(src.numPiles, static_cast<uint8_t>(kMaxPiles));
    size_t cursor = 0;
    for (uint8_t p = 0; p < dst.numPiles; ++p) {
        dst.piles[p].type = src.pileTypes[p];
        const size_t cnt = std::min<size_t>(src.pileCounts[p], std::min<size_t>(kMaxCardsPerPile, kMaxPackedCards - cursor));
        dst.piles[p].count = static_cast<uint8_t>(cnt);
        if (cnt > 0) {
            std::memcpy(dst.piles[p].cards, &src.cards[cursor], cnt * sizeof(CompactCard));
            cursor += cnt;
        }
    }
    return dst;
}

struct CompactMove {
    SolverMove::Action action{SolverMove::Action::MoveCards};
    uint8_t fromPile{0};
    uint8_t cardIndex{0};
    uint8_t toPile{0};
    uint8_t secondFromPile{255};
};

enum class SolverMechanic : uint8_t { Building, Clearing, Pairing };
enum class TableauBuildRule : uint8_t { AltColor, SameSuit, SameColor, DiffSuit, AnySuit, SameSuitUpDown, AnySuitUpDown, Any, None };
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
    bool autoRefillFromReserve{false};
    bool autoRefillFromWaste{false};
    bool autoRefillFromStockOnly{false};
    uint8_t maxTableauSize{0};
    bool emptySingleOnly{false};
    bool pickSameSuit{false};
    bool dynamicBase{false};
    bool firstFoundationFromReserve{false};
    bool strategyPhase{false};
    bool allowWasteDropOnly{false};
    bool blockWasteToFoundation{false};
    uint8_t downFoundationStart{6};
    bool triPeaksGraph{false};
    bool hasBlockingGraph{false};
    std::array<uint64_t, 64> blockingMask{};
    bool wrapRanks{false};
    bool kingDeadEnd{false};
    bool isOpenInfo{false};
    uint8_t canfieldBaseRank{1};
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
    rules.targetFoundationCards = static_cast<uint32_t>(rules.decks) * 52u;

    // 1. Core mechanic
    if (def.mechanic == "pairing" || board.isPyramidGame()) {
        rules.mechanic = SolverMechanic::Pairing;
    } else if (def.mechanic == "clearing" || board.isGolf() || def.layout == "tripeaks" || def.layout == "radial_clock") {
        rules.mechanic = SolverMechanic::Clearing;
    } else {
        rules.mechanic = SolverMechanic::Building;
    }

    // 2. Foundation mode
    if (def.foundationMode == "completed_run" || board.isSpider()) {
        rules.foundationMode = FoundationMode::CompletedRun;
    } else if (def.foundationMode == "canfield_wrap" || def.layout == "canfield") {
        rules.foundationMode = FoundationMode::CanfieldWrap;
    } else if (def.foundationMode == "dual_updown") {
        rules.foundationMode = FoundationMode::DualUpDown;
        rules.downFoundationStart = static_cast<uint8_t>(2 + (def.foundations / 2));
    } else if (def.foundationMode == "alt_color_up") {
        rules.foundationMode = FoundationMode::AltColorUp;
    } else if (def.foundationMode == "rank_up") {
        rules.foundationMode = FoundationMode::RankUp;
    } else {
        rules.foundationMode = FoundationMode::SuitUp;
    }

    // 3. Tableau building, empty-slot fill, and group movement traits
    if (def.tableauBuild == "same_suit") rules.tableauBuild = TableauBuildRule::SameSuit;
    else if (def.tableauBuild == "same_color") rules.tableauBuild = TableauBuildRule::SameColor;
    else if (def.tableauBuild == "diff_suit") rules.tableauBuild = TableauBuildRule::DiffSuit;
    else if (def.tableauBuild == "any_suit") rules.tableauBuild = TableauBuildRule::AnySuit;
    else if (def.tableauBuild == "same_suit_updown") rules.tableauBuild = TableauBuildRule::SameSuitUpDown;
    else if (def.tableauBuild == "any_suit_updown") rules.tableauBuild = TableauBuildRule::AnySuitUpDown;
    else if (def.tableauBuild == "any") rules.tableauBuild = TableauBuildRule::Any;
    else if (def.tableauBuild == "none") rules.tableauBuild = TableauBuildRule::None;
    else rules.tableauBuild = (rules.foundationMode == FoundationMode::CompletedRun) ? TableauBuildRule::AnySuit : TableauBuildRule::AltColor;
    rules.pickSameSuit = (def.id == "whitehead" || rules.tableauBuild == TableauBuildRule::SameSuit ||
                          rules.tableauBuild == TableauBuildRule::SameSuitUpDown ||
                          rules.foundationMode == FoundationMode::CompletedRun);

    if (def.emptyTableau == "any") rules.emptyTableau = EmptyTableauRule::AnyCard;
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
    } else if (def.stockDealMode == "deal_to_all_columns") {
        if (def.stockDealCount > 0 && def.stockDealCount < static_cast<int32_t>(def.tableaus)) {
            rules.stockMode = StockMode::DealFirstNColumns;
            rules.stockDrawCount = static_cast<uint8_t>(def.stockDealCount);
        } else {
            rules.stockMode = StockMode::DealAllColumns;
            rules.requireNonEmptyBeforeStockDeal = (rules.foundationMode == FoundationMode::CompletedRun && def.id != "beetle");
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
        } else if (def.id == "nine_across" || def.id == "chessboard" || def.id == "duchess") {
            rules.canfieldBaseRank = 0;
            rules.dynamicBase = true;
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
    else if (def.id == "double_canfield") { setRange(15, 15); rules.autoRefillFromReserve = true; rules.autoRefillFromWaste = true; }
    else if (def.id == "american_toad") { setRange(18, 18); rules.autoRefillFromReserve = true; rules.autoRefillFromWaste = true; }
    else if (def.id == "eagle_wing") { setRange(14, 14); rules.autoRefillFromReserve = true; rules.autoRefillFromWaste = true; rules.maxTableauSize = 3; }
    else if (def.id == "duchess") { setRange(10, 13); rules.firstFoundationFromReserve = true; rules.dynamicBase = true; }
    else if (def.id == "gate") { setRange(14, 15); rules.autoRefillFromReserve = true; rules.autoRefillFromWaste = true; }
    else if (def.id == "batsford") { setRange(20, 20); rules.reserveKingOnly = true; }
    else if (def.id == "raglan") { setRange(15, 15); }
    else if (def.id == "brigade") { setRange(13, 13); }
    else if (def.id == "agnes") { setRange(13, 19); rules.stockMode = StockMode::DealAllColumns; rules.dealToReserveOnly = true; rules.requireNonEmptyBeforeStockDeal = false; }
    else if (def.id == "king_albert" || def.id == "stonewall" || def.id == "wildflower") { rules.freeCellsNoDrop = true; rules.hasFreeCells = false; }
    else if (def.id == "martha") { rules.emptySingleOnly = true; }
    else if (def.id == "congress" || def.id == "corona" || def.id == "red_and_black" || def.id == "fortunes_favor" || def.id == "blockade") { rules.autoRefillFromWaste = true; }
    else if (def.id == "strategy") { rules.strategyPhase = true; rules.allowWasteDropOnly = true; rules.blockStockWhenWasteNonEmpty = true; }
    else if (def.id == "frog" || def.id == "fly") { setRange(15, 15); rules.allowWasteDropOnly = true; rules.blockStockWhenWasteNonEmpty = true; }
    else if (def.id == "sly_fox") { rules.allowWasteDropOnly = true; rules.blockStockWhenWasteNonEmpty = true; rules.blockWasteToFoundation = true; }
    else if (def.id == "lady_betty") { rules.allowWasteDropOnly = true; rules.blockStockWhenWasteNonEmpty = true; }
    else if (def.id == "colorado") { rules.allowWasteDropOnly = true; rules.blockStockWhenWasteNonEmpty = true; rules.autoRefillFromStockOnly = true; }
    else if (def.id == "shamrocks") { rules.maxTableauSize = 3; }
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
                            if (rA == rB + 1 && pile.cards[i].suit() == pile.cards[i + 1].suit()) {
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
                                tableauSequences += (rules.tableauBuild == TableauBuildRule::SameSuit) ? 3 : 1;
                            } else if (rules.tableauBuild != TableauBuildRule::SameSuit && isRedSuit(cA.suit()) != isRedSuit(cB.suit())) {
                                tableauSequences += 2;
                            }
                        }
                    }
                }
            }
        }
    }

    return (foundationCards * 400) + (emptyColumns * 120) + (emptyFreeCells * 80) +
           (tableauSequences * 30) - (faceDownCards * 80) - (wasteCards * 12);
}

// Fast sound deadlock detector for waste-drop-only games (Strategy, Frog, Fly, Sly Fox).
// Simulates draining all reachable cards to foundations assuming any still-unplaced card
// (in stock/waste/reserve) is freely available. If some placed tableau card can still never
// leave, the current piles contain an unbreakable cycle.
bool hasWasteDropDeadlock(const CompactBoard& b, const GameRules& rules) noexcept {
    if (!rules.allowWasteDropOnly) return false;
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

bool collectCompletedSpiderRuns(CompactBoard& b) {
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
            if (!c.faceUp() || c.suit() != leadSuit || static_cast<int>(c.rank()) != static_cast<int>(i + 1)) {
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
    if (srcIsReserve && moveCount != 1) return false;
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
    if (rules.moveGroup == MoveGroupRule::SingleCard && moveCount != 1) {
        return false;
    }
    if (rules.moveGroup == MoveGroupRule::WholeColumn && dst.type == PileType::Tableau &&
        src.type == PileType::Tableau && startCardIdx != 0) {
        return false;
    }
    if (rules.moveGroup == MoveGroupRule::OrderedRun && moveCount > 1) {
        const bool wrap = (rules.foundationMode == FoundationMode::CanfieldWrap);
        for (size_t i = startCardIdx; i + 1 < src.count; ++i) {
            const CompactCard& upper = src.cards[i];
            const CompactCard& lower = src.cards[i + 1];
            const int ur = static_cast<int>(upper.rank());
            const int lr = static_cast<int>(lower.rank());
            const bool rankOk = wrap ? (ur == (lr % 13) + 1) : (ur == lr + 1);
            if (!rankOk) return false;
            if (rules.pickSameSuit) {
                if (upper.suit() != lower.suit()) return false;
            } else if (rules.tableauBuild == TableauBuildRule::AltColor) {
                if (isRedSuit(upper.suit()) == isRedSuit(lower.suit())) return false;
            } else if (rules.tableauBuild == TableauBuildRule::SameColor) {
                if (isRedSuit(upper.suit()) != isRedSuit(lower.suit())) return false;
            } else if (rules.tableauBuild == TableauBuildRule::DiffSuit) {
                if (upper.suit() == lower.suit()) return false;
            }
        }
        if (rules.hasFreeCells && dst.type == PileType::Tableau) {
            size_t emptyFC = 0;
            size_t emptyOtherTab = 0;
            for (size_t p = 0; p < b.numPiles; ++p) {
                if (b.piles[p].type == PileType::FreeCell && b.piles[p].empty()) {
                    ++emptyFC;
                } else if (b.piles[p].type == PileType::Tableau && p != toPileIdx && b.piles[p].empty()) {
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
        if (rules.foundationMode == FoundationMode::CompletedRun) return false;
        if (moveCount != 1) return false;
        if (rules.blockWasteToFoundation && src.type == PileType::Waste) return false;
        if (rules.strategyPhase) {
            if (b.numPiles > 0 && !b.piles[0].empty()) return false;
            if (b.numPiles > 1 && b.piles[1].type == PileType::Waste && !b.piles[1].empty()) return false;
        }
        if (rules.foundationMode == FoundationMode::CanfieldWrap) {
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
            const bool isDown = (toPileIdx >= rules.downFoundationStart);
            if (dst.empty()) {
                if (isDown ? (lead.rank() != Rank::King) : (lead.rank() != Rank::Ace)) return false;
                for (size_t f = 0; f < b.numPiles; ++f) {
                    if (f != toPileIdx && b.piles[f].type == PileType::Foundation &&
                        (f >= rules.downFoundationStart) == isDown &&
                        !b.piles[f].empty() && b.piles[f].cards[0].suit() == lead.suit()) {
                        return false;
                    }
                }
                return true;
            }
            const CompactCard& top = dst.back();
            if (lead.suit() != top.suit()) return false;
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
        if (rules.foundationMode == FoundationMode::CanfieldWrap || rules.freeCellsNoDrop) return false;
        return moveCount == 1 && dst.empty();
    }

    // 4. Tableau destination rules
    if (dst.type == PileType::Tableau) {
        if (rules.tableauBuild == TableauBuildRule::None) return false;
        if (rules.allowWasteDropOnly) return src.type == PileType::Waste;
        if (rules.maxTableauSize > 0 && dst.count + moveCount > rules.maxTableauSize) return false;
        if (dst.empty()) {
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
            return lead.rank() == Rank::King;
        }
        const CompactCard& top = dst.back();
        if (!top.faceUp()) return false;
        const int tr = static_cast<int>(top.rank());
        const int lr = static_cast<int>(lead.rank());
        const bool wrap = (rules.foundationMode == FoundationMode::CanfieldWrap);
        const bool downOk = wrap ? (tr == (lr % 13) + 1) : (tr == lr + 1);
        const bool upOk = wrap ? (lr == (tr % 13) + 1) : (lr == tr + 1);
        if (rules.tableauBuild == TableauBuildRule::SameSuitUpDown) {
            return lead.suit() == top.suit() && (downOk || upOk);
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

    if (src.type == PileType::Tableau && !src.empty() && !src.back().faceUp()) {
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

    if (rules.foundationMode == FoundationMode::CompletedRun) {
        collectCompletedSpiderRuns(b);
    }

    return true;
}

bool drawFromStock(CompactBoard& b, const GameRules& rules) {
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
            collectCompletedSpiderRuns(b);
        }
        return dealt > 0;
    }

    if (rules.stockMode == StockMode::DealAllColumns) {
        if (stock.empty()) return false;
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
            collectCompletedSpiderRuns(b);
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
        const uint8_t drawCount = static_cast<uint8_t>(std::min<size_t>(rules.stockDrawCount, stock.count));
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

// ============================================================================
// Reusable Fast Native Room-Crawl RPG Solver (Scoundrel / Card Crawl Archetype)
// ============================================================================

struct RpgCrawlConfig {
    uint8_t stockZone{0};
    uint8_t graveyardZone{1};
    uint8_t weaponZone{2};
    uint8_t roomStartZone{3};
    uint8_t roomEndZone{6};
    int16_t maxHp{20};
    int16_t acePower{14};
    uint8_t maxPotionsPerRoom{1}; // 1 for Scoundrel, 99 for unlimited
    bool durabilityLessOrEqual{true};
    bool allowBarehanded{true};
    bool allowFlee{true};
    bool allowConsecutiveFlee{false};
};

struct RpgCrawlState {
    int16_t hp{20};
    int16_t weapon{0};
    int16_t cap{99};
    uint8_t potionsUsed{0};
    uint8_t fleeUsed{0};
};

bool isRpgCrawlGame(const SolitaireBoard& board) noexcept {
    const auto& def = board.activeGameDef();
    if (board.piles().size() < static_cast<size_t>(3 + std::max<uint8_t>(1, def.tableaus))) return false;
    if (def.family == "Scoundrel") return true;
    return def.category == "RPG" &&
           def.tableaus >= 2 &&
           board.blackboard().intStats.count("HP") > 0;
}

RpgCrawlConfig extractRpgCrawlConfig(const SolitaireBoard& board) noexcept {
    RpgCrawlConfig cfg{};
    const auto& def = board.activeGameDef();
    const auto& bb = board.blackboard();
    cfg.roomStartZone = 3;
    const size_t maxPileIdx = board.piles().empty() ? 0u : std::min<size_t>(board.piles().size() - 1, kMaxPiles - 1);
    cfg.roomEndZone = static_cast<uint8_t>(std::min<size_t>(
        maxPileIdx,
        static_cast<size_t>(3 + std::max<uint8_t>(1, def.tableaus) - 1)
    ));
    cfg.maxHp = static_cast<int16_t>(std::max(1, bb.getInt("MAX_HP", bb.getInt("HP", 20))));
    cfg.acePower = 14;
    cfg.maxPotionsPerRoom = (bb.intStats.count("POTION_USED") > 0) ? 1 : 99;
    cfg.durabilityLessOrEqual = true;
    cfg.allowBarehanded = true;
    cfg.allowFlee = true;
    cfg.allowConsecutiveFlee = false;
    return cfg;
}

int16_t rpgCardPower(CompactCard c, const RpgCrawlConfig& cfg) noexcept {
    uint8_t r = static_cast<uint8_t>(c.rank());
    return (r == 1) ? cfg.acePower : static_cast<int16_t>(r);
}

uint8_t rpgRoomCount(const CompactBoard& b, const RpgCrawlConfig& cfg) noexcept {
    uint8_t cnt = 0;
    for (uint8_t z = cfg.roomStartZone; z <= cfg.roomEndZone; ++z) {
        if (!b.piles[z].empty()) ++cnt;
    }
    return cnt;
}

void rpgDealEmptyRoomSlots(CompactBoard& b, const RpgCrawlConfig& cfg) noexcept {
    auto& stock = b.piles[cfg.stockZone];
    for (uint8_t z = cfg.roomStartZone; z <= cfg.roomEndZone; ++z) {
        if (b.piles[z].empty() && !stock.empty()) {
            CompactCard c = stock.back();
            stock.pop_back();
            c.setFaceUp(true);
            b.piles[z].push_back(c);
        }
    }
}

void rpgRefillRoom(CompactBoard& b, RpgCrawlState& st, const RpgCrawlConfig& cfg) noexcept {
    rpgDealEmptyRoomSlots(b, cfg);
    st.potionsUsed = 0;
    st.fleeUsed = 0;
}

bool rpgApplyAction(
    CompactBoard& b,
    RpgCrawlState& st,
    const RpgCrawlConfig& cfg,
    SolverMove::Action action,
    uint8_t zoneIdx,
    bool useWeapon
) noexcept {
    if (action == SolverMove::Action::DrawStock) {
        if (!cfg.allowFlee || b.piles[cfg.stockZone].empty()) return false;
        const uint8_t numSlots = static_cast<uint8_t>(cfg.roomEndZone - cfg.roomStartZone + 1);
        if (rpgRoomCount(b, cfg) != numSlots) return false;
        if (!cfg.allowConsecutiveFlee && st.fleeUsed != 0) return false;

        auto& stock = b.piles[cfg.stockZone];
        for (uint8_t z = cfg.roomStartZone; z <= cfg.roomEndZone; ++z) {
            if (!b.piles[z].empty()) {
                CompactCard c = b.piles[z].back();
                b.piles[z].pop_back();
                c.setFaceUp(false);
                if (stock.count < kMaxCardsPerPile) {
                    std::memmove(&stock.cards[1], &stock.cards[0], stock.count * sizeof(CompactCard));
                    stock.cards[0] = c;
                    ++stock.count;
                }
            }
        }
        rpgDealEmptyRoomSlots(b, cfg);
        st.potionsUsed = 0;
        st.fleeUsed = 1;
        return true;
    }

    if (zoneIdx < cfg.roomStartZone || zoneIdx > cfg.roomEndZone || b.piles[zoneIdx].empty()) {
        return false;
    }

    CompactCard c = b.piles[zoneIdx].back();
    const Suit s = c.suit();
    const int16_t p = rpgCardPower(c, cfg);

    if (s == Suit::Hearts) {
        if (st.potionsUsed < cfg.maxPotionsPerRoom) {
            st.hp = static_cast<int16_t>(std::min<int>(cfg.maxHp, st.hp + p));
            if (cfg.maxPotionsPerRoom < 99) ++st.potionsUsed;
        }
        b.piles[zoneIdx].pop_back();
        b.piles[cfg.graveyardZone].push_back(c);
    } else if (s == Suit::Diamonds) {
        if (!b.piles[cfg.weaponZone].empty()) {
            CompactCard oldWpn = b.piles[cfg.weaponZone].back();
            b.piles[cfg.weaponZone].pop_back();
            b.piles[cfg.graveyardZone].push_back(oldWpn);
        }
        b.piles[zoneIdx].pop_back();
        b.piles[cfg.weaponZone].push_back(c);
        st.weapon = p;
        st.cap = 99;
    } else {
        int16_t dmg = p;
        const bool canBlock = useWeapon && st.weapon > 0 &&
            (cfg.durabilityLessOrEqual ? (p <= st.cap) : (p < st.cap));
        if (canBlock) {
            dmg = static_cast<int16_t>(std::max(0, p - st.weapon));
            st.cap = p;
        }
        st.hp = static_cast<int16_t>(std::max(0, st.hp - dmg));
        b.piles[zoneIdx].pop_back();
        b.piles[cfg.graveyardZone].push_back(c);
    }

    if (st.hp <= 0) {
        return false; // Defeat branch: prune immediately
    }

    if (rpgRoomCount(b, cfg) <= 1 && !b.piles[cfg.stockZone].empty()) {
        rpgRefillRoom(b, st, cfg);
    }
    return true;
}

uint64_t hashRpgCrawlState(const CompactBoard& b, const RpgCrawlState& st, const RpgCrawlConfig& cfg) noexcept {
    uint64_t h = 0xcbf29ce484222325ULL;
    for (uint8_t p = 0; p < b.numPiles; ++p) {
        if (p == cfg.graveyardZone) continue; // Graveyard order is inert
        h ^= static_cast<uint64_t>(b.piles[p].count) + 0x9e3779b97f4a7c15ULL;
        h *= 0x100000001b3ULL;
        for (uint8_t c = 0; c < b.piles[p].count; ++c) {
            h ^= b.piles[p].cards[c].raw;
            h *= 0x100000001b3ULL;
        }
    }
    auto mix = [&](uint64_t v) noexcept {
        h ^= v + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2);
    };
    mix(static_cast<uint64_t>(st.hp));
    mix(static_cast<uint64_t>(st.weapon));
    mix(static_cast<uint64_t>(st.cap));
    mix(static_cast<uint64_t>(st.potionsUsed));
    mix(static_cast<uint64_t>(st.fleeUsed));
    return h;
}

int32_t evalRpgCrawlHeuristic(const CompactBoard& b, const RpgCrawlState& st, const RpgCrawlConfig& cfg, uint32_t depth) noexcept {
    const int32_t remaining = static_cast<int32_t>(b.piles[cfg.stockZone].count) +
                              static_cast<int32_t>(rpgRoomCount(b, cfg));
    const int32_t effCap = (st.cap >= 99) ? 14 : static_cast<int32_t>(st.cap);
    return static_cast<int32_t>(st.hp) * 70 +
           static_cast<int32_t>(st.weapon) * 35 +
           effCap * 30 -
           remaining * 180 -
           static_cast<int32_t>(st.fleeUsed) * 40 -
           static_cast<int32_t>(depth) * 2;
}

SolveResult solveRpgCrawlBoard(
    const SolitaireBoard& initialBoard,
    const RpgCrawlConfig& cfg,
    uint32_t maxStates,
    float timeoutMs,
    std::atomic<bool>* cancelSignal
) {
    auto startTime = std::chrono::high_resolution_clock::now();
    SolveResult result{};

    if (initialBoard.isVictory()) {
        result.solved = true;
        return result;
    }

    const auto& bb = initialBoard.blackboard();
    RpgCrawlState rootState{};
    rootState.hp = static_cast<int16_t>(bb.getInt("HP", cfg.maxHp));
    rootState.weapon = static_cast<int16_t>(bb.getInt("WEAPON", 0));
    rootState.cap = static_cast<int16_t>(bb.getInt("CAP", 99));
    rootState.potionsUsed = static_cast<uint8_t>(bb.getInt("POTION_USED", 0));
    rootState.fleeUsed = static_cast<uint8_t>(bb.getInt("FLEE_USED", 0));

    CompactBoard rootBoard = fromSolitaireBoard(initialBoard);
    if (rootState.hp > 0 && rootBoard.piles[cfg.stockZone].empty() && rpgRoomCount(rootBoard, cfg) == 0) {
        result.solved = true;
        return result;
    }

    struct RpgNode {
        uint32_t id{0};
        uint32_t parentId{0};
        uint32_t depth{0};
        int32_t score{0};
        SolverMove move{};
        PackedBoard board{};
        RpgCrawlState state{};
    };

    const uint32_t cappedMax = std::max<uint32_t>(1000u, maxStates);
    std::vector<RpgNode> nodes;
    nodes.reserve(std::min<size_t>(cappedMax + 256u, 65536u));

    auto cmp = [&nodes](uint32_t a, uint32_t b) noexcept {
        if (nodes[a].score != nodes[b].score) return nodes[a].score < nodes[b].score;
        return nodes[a].depth > nodes[b].depth;
    };
    std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> open(cmp);

    FlatHashSet64 visited;
    visited.reserve(std::min<size_t>(cappedMax * 2u, 131072u));

    RpgNode root{};
    root.id = 0;
    root.board = packBoard(rootBoard);
    root.state = rootState;
    root.score = evalRpgCrawlHeuristic(rootBoard, rootState, cfg, 0);
    nodes.push_back(root);
    visited.insert(hashRpgCrawlState(rootBoard, rootState, cfg));
    open.push(0);

    uint32_t bestPartialId = 0;
    int32_t bestPartialScore = std::numeric_limits<int32_t>::min();

    while (!open.empty()) {
        if (cancelSignal && cancelSignal->load(std::memory_order_relaxed)) {
            result.cancelled = true;
            break;
        }
        if ((result.statesExplored & 255u) == 0u) {
            auto now = std::chrono::high_resolution_clock::now();
            float elapsed = std::chrono::duration<float, std::milli>(now - startTime).count();
            if (elapsed >= timeoutMs) {
                result.timedOut = true;
                break;
            }
        }
        if (nodes.size() >= cappedMax) {
            result.timedOut = true;
            break;
        }

        const uint32_t curId = open.top();
        open.pop();
        ++result.statesExplored;

        const uint32_t curDepth = nodes[curId].depth;
        const uint32_t maxDepth = (maxStates > 32000u) ? 640u : 256u;
        if (curDepth >= maxDepth) continue;

        auto tryPush = [&](const CompactBoard& nextBoard, const RpgCrawlState& nextState, SolverMove mv) -> bool {
            const bool won = (nextState.hp > 0 &&
                              nextBoard.piles[cfg.stockZone].empty() &&
                              rpgRoomCount(nextBoard, cfg) == 0);
            const uint64_t h = hashRpgCrawlState(nextBoard, nextState, cfg);
            if (!won && !visited.insert(h).second) {
                return false;
            }

            const uint32_t childId = static_cast<uint32_t>(nodes.size());
            RpgNode& child = nodes.emplace_back();
            child.id = childId;
            child.parentId = curId;
            child.depth = curDepth + 1;
            child.move = std::move(mv);
            child.board = packBoard(nextBoard);
            child.state = nextState;
            child.score = evalRpgCrawlHeuristic(nextBoard, nextState, cfg, child.depth);
            const int32_t childScore = child.score;

            if (child.depth >= 2u && childScore > bestPartialScore) {
                bestPartialScore = childScore;
                bestPartialId = childId;
            }

            if (won) {
                std::vector<SolverMove> path;
                uint32_t trace = childId;
                while (trace != 0) {
                    path.push_back(nodes[trace].move);
                    trace = nodes[trace].parentId;
                }
                std::reverse(path.begin(), path.end());
                result.moves = std::move(path);
                result.solved = true;
                return true;
            }
            open.push(childId);
            return false;
        };

        const CompactBoard curBoard = unpackBoard(nodes[curId].board);
        const RpgCrawlState curState = nodes[curId].state;

        // 1. Room card actions (ClickCard, plus barehanded MoveCards to graveyard when armed)
        for (uint8_t z = cfg.roomStartZone; z <= cfg.roomEndZone; ++z) {
            if (curBoard.piles[z].empty()) continue;
            const CompactCard c = curBoard.piles[z].back();
            const Suit s = c.suit();
            const int16_t p = rpgCardPower(c, cfg);

            {
                CompactBoard nb = curBoard;
                RpgCrawlState ns = curState;
                if (rpgApplyAction(nb, ns, cfg, SolverMove::Action::ClickCard, z, true)) {
                    SolverMove mv{};
                    mv.action = SolverMove::Action::ClickCard;
                    mv.fromPile = z;
                    mv.cardIndex = 0;
                    mv.toPile = z;
                    if (tryPush(nb, ns, std::move(mv))) {
                        auto end = std::chrono::high_resolution_clock::now();
                        result.solveTimeMs = std::chrono::duration<float, std::milli>(end - startTime).count();
                        return result;
                    }
                }
            }

            const bool isMonster = (s == Suit::Spades || s == Suit::Clubs);
            const bool weaponEligible = (curState.weapon > 0) &&
                (cfg.durabilityLessOrEqual ? (p <= curState.cap) : (p < curState.cap));
            if (cfg.allowBarehanded && isMonster && weaponEligible) {
                CompactBoard nb = curBoard;
                RpgCrawlState ns = curState;
                if (rpgApplyAction(nb, ns, cfg, SolverMove::Action::MoveCards, z, false)) {
                    SolverMove mv{};
                    mv.action = SolverMove::Action::MoveCards;
                    mv.fromPile = z;
                    mv.cardIndex = 0;
                    mv.toPile = cfg.graveyardZone;
                    if (tryPush(nb, ns, std::move(mv))) {
                        auto end = std::chrono::high_resolution_clock::now();
                        result.solveTimeMs = std::chrono::duration<float, std::milli>(end - startTime).count();
                        return result;
                    }
                }
            }
        }

        // 2. Flee Room (DrawStock when all room slots are occupied and not fleeing consecutively)
        if (cfg.allowFlee) {
            CompactBoard nb = curBoard;
            RpgCrawlState ns = curState;
            if (rpgApplyAction(nb, ns, cfg, SolverMove::Action::DrawStock, cfg.stockZone, false)) {
                SolverMove mv{};
                mv.action = SolverMove::Action::DrawStock;
                mv.fromPile = cfg.stockZone;
                mv.toPile = cfg.stockZone;
                if (tryPush(nb, ns, std::move(mv))) {
                    auto end = std::chrono::high_resolution_clock::now();
                    result.solveTimeMs = std::chrono::duration<float, std::milli>(end - startTime).count();
                    return result;
                }
            }
        }
    }

    if (!result.solved && !result.cancelled && bestPartialId != 0) {
        std::vector<SolverMove> path;
        uint32_t trace = bestPartialId;
        while (trace != 0) {
            path.push_back(nodes[trace].move);
            trace = nodes[trace].parentId;
        }
        std::reverse(path.begin(), path.end());
        result.moves = std::move(path);
        result.isPartialDemo = !result.moves.empty();
    }

    auto end = std::chrono::high_resolution_clock::now();
    result.solveTimeMs = std::chrono::duration<float, std::milli>(end - startTime).count();
    return result;
}

} // namespace

// ============================================================================
// Fast Native Ribbon Solver Archetype (Accordion compress_1_3 & Betrothal sandwich_1_2)
// ============================================================================

inline uint8_t packRibbonCard(Suit s, Rank r) noexcept {
    return static_cast<uint8_t>((static_cast<uint8_t>(s) << 4) | (static_cast<uint8_t>(r) & 0x0Fu));
}

inline bool ribbonCardsMatch(uint8_t a, uint8_t b) noexcept {
    return ((a >> 4) == (b >> 4)) || ((a & 0x0Fu) == (b & 0x0Fu));
}

inline bool isBetrothalRoyal(uint8_t c) noexcept {
    return c == static_cast<uint8_t>((1u << 4) | 12u) || c == static_cast<uint8_t>((1u << 4) | 13u);
}

inline uint64_t hashRibbonArray(const uint8_t* arr, uint8_t n, uint8_t extra = 0) noexcept {
    uint64_t h = 14695981039346656037ULL;
    h ^= static_cast<uint64_t>(n);
    h *= 1099511628211ULL;
    h ^= static_cast<uint64_t>(extra);
    h *= 1099511628211ULL;
    for (uint8_t i = 0; i < n; ++i) {
        h ^= static_cast<uint64_t>(arr[i]);
        h *= 1099511628211ULL;
    }
    return h;
}

SolveResult solveRibbonBoard(
    const SolitaireBoard& initialBoard,
    uint32_t maxStates,
    float timeoutMs,
    std::atomic<bool>* cancelSignal
) {
    auto startTime = std::chrono::high_resolution_clock::now();
    SolveResult result{};
    const auto& def = initialBoard.activeGameDef();
    const auto& piles = initialBoard.piles();

    // Locate first Tableau index (ribbon start) and optional Stock index
    uint8_t baseIdx = 255;
    uint8_t stockIdx = 255;
    for (size_t i = 0; i < piles.size(); ++i) {
        if (piles[i].type == PileType::Tableau && baseIdx == 255) {
            baseIdx = static_cast<uint8_t>(i);
        } else if (piles[i].type == PileType::Stock && stockIdx == 255) {
            stockIdx = static_cast<uint8_t>(i);
        }
    }
    if (baseIdx == 255) return result;

    if (def.ribbonRule == "compress_1_3") {
        struct CompNode {
            uint32_t parentId{0};
            uint8_t topCards[56]{};
            uint8_t pileCounts[56]{};
            uint8_t count{0};
            SolverMove move{};
        };

        CompNode root{};
        for (size_t i = baseIdx; i < piles.size() && root.count < 56; ++i) {
            if (piles[i].type != PileType::Tableau) break;
            if (piles[i].cards.empty()) break;
            const Card& top = piles[i].cards.back();
            root.topCards[root.count] = packRibbonCard(top.suit, top.rank);
            root.pileCounts[root.count] = static_cast<uint8_t>(std::min<size_t>(255, piles[i].cards.size()));
            ++root.count;
        }
        if (root.count <= 1) {
            result.solved = (root.count == 1);
            return result;
        }

        const uint32_t limit = std::max<uint32_t>(maxStates, 30000u);
        std::vector<CompNode> nodes;
        nodes.reserve(std::min<size_t>(limit, 32768u));
        std::vector<uint32_t> dfsStack;
        dfsStack.reserve(4096u);
        FlatHashSet64 visited;
        visited.reserve(std::min<size_t>(limit * 2, 65536u));

        visited.insert(hashRibbonArray(root.topCards, root.count));
        nodes.push_back(root);
        dfsStack.push_back(0);

        uint32_t bestPartialId = 0;
        uint8_t bestPartialCount = root.count;
        uint32_t explored = 0;

        while (!dfsStack.empty()) {
            if ((explored & 63u) == 0) {
                if (cancelSignal && cancelSignal->load(std::memory_order_relaxed)) {
                    result.cancelled = true;
                    break;
                }
                auto now = std::chrono::high_resolution_clock::now();
                if (std::chrono::duration<float, std::milli>(now - startTime).count() >= timeoutMs) {
                    result.timedOut = true;
                    break;
                }
            }
            if (explored >= limit || nodes.size() >= limit * 2u) {
                result.timedOut = true;
                break;
            }

            const uint32_t curId = dfsStack.back();
            dfsStack.pop_back();
            ++explored;

            const CompNode cur = nodes[curId];
            if (cur.count < bestPartialCount) {
                bestPartialCount = cur.count;
                bestPartialId = curId;
            }

            const uint8_t n = cur.count;
            for (uint8_t i = 1; i < n; ++i) {
                const uint8_t c1 = cur.topCards[i];
                for (uint8_t d : {static_cast<uint8_t>(1), static_cast<uint8_t>(3)}) {
                    if (i < d) continue;
                    const uint8_t j = static_cast<uint8_t>(i - d);
                    if (!ribbonCardsMatch(cur.topCards[j], c1)) continue;

                    CompNode child{};
                    child.parentId = curId;
                    child.count = static_cast<uint8_t>(n - 1);
                    for (uint8_t k = 0; k < i; ++k) {
                        child.topCards[k] = cur.topCards[k];
                        child.pileCounts[k] = cur.pileCounts[k];
                    }
                    child.topCards[j] = c1;
                    child.pileCounts[j] = static_cast<uint8_t>(std::min<int>(255, cur.pileCounts[j] + cur.pileCounts[i]));
                    for (uint8_t k = static_cast<uint8_t>(i + 1); k < n; ++k) {
                        child.topCards[k - 1] = cur.topCards[k];
                        child.pileCounts[k - 1] = cur.pileCounts[k];
                    }

                    const uint64_t h = hashRibbonArray(child.topCards, child.count);
                    if (!visited.insert(h).second && child.count > 1) continue;

                    child.move.action = SolverMove::Action::MoveCards;
                    child.move.fromPile = static_cast<uint8_t>(baseIdx + i);
                    child.move.cardIndex = static_cast<uint8_t>(cur.pileCounts[i] > 0 ? cur.pileCounts[i] - 1 : 0);
                    child.move.toPile = static_cast<uint8_t>(baseIdx + j);
                    child.move.notation = "Accordion Merge";

                    const uint32_t childId = static_cast<uint32_t>(nodes.size());
                    nodes.push_back(child);

                    if (child.count == 1) {
                        std::vector<SolverMove> path;
                        uint32_t t = childId;
                        while (t != 0) {
                            path.push_back(nodes[t].move);
                            t = nodes[t].parentId;
                        }
                        std::reverse(path.begin(), path.end());
                        result.moves = std::move(path);
                        result.solved = true;
                        result.statesExplored = explored;
                        auto end = std::chrono::high_resolution_clock::now();
                        result.solveTimeMs = std::chrono::duration<float, std::milli>(end - startTime).count();
                        return result;
                    }
                    dfsStack.push_back(childId);
                }
            }
        }

        result.statesExplored = explored;
        if (!result.solved && bestPartialId != 0) {
            std::vector<SolverMove> path;
            uint32_t t = bestPartialId;
            while (t != 0) {
                path.push_back(nodes[t].move);
                t = nodes[t].parentId;
            }
            std::reverse(path.begin(), path.end());
            result.moves = std::move(path);
        }
        auto end = std::chrono::high_resolution_clock::now();
        result.solveTimeMs = std::chrono::duration<float, std::milli>(end - startTime).count();
        return result;
    }

    if (def.ribbonRule == "sandwich_1_2") {
        struct BetNode {
            uint32_t parentId{0};
            uint8_t rib[54]{};
            uint8_t ribCount{0};
            uint8_t stockRem{0};
            SolverMove move{};
        };

        std::vector<uint8_t> stockCards;
        if (stockIdx != 255) {
            stockCards.reserve(piles[stockIdx].cards.size());
            for (const auto& c : piles[stockIdx].cards) {
                stockCards.push_back(packRibbonCard(c.suit, c.rank));
            }
        }

        BetNode root{};
        for (size_t i = baseIdx; i < piles.size() && root.ribCount < 54; ++i) {
            if (piles[i].type != PileType::Tableau) break;
            if (piles[i].cards.empty()) break;
            const Card& top = piles[i].cards.back();
            root.rib[root.ribCount++] = packRibbonCard(top.suit, top.rank);
        }
        root.stockRem = static_cast<uint8_t>(std::min<size_t>(54, stockCards.size()));

        if (root.stockRem == 0 && root.ribCount == 2 && isBetrothalRoyal(root.rib[0]) && isBetrothalRoyal(root.rib[1])) {
            result.solved = true;
            return result;
        }

        const uint32_t limit = std::max<uint32_t>(maxStates, 20000u);
        std::vector<BetNode> nodes;
        nodes.reserve(std::min<size_t>(limit, 16384u));
        std::vector<uint32_t> dfsStack;
        dfsStack.reserve(2048u);
        FlatHashSet64 visited;
        visited.reserve(std::min<size_t>(limit * 2, 32768u));

        visited.insert(hashRibbonArray(root.rib, root.ribCount, root.stockRem));
        nodes.push_back(root);
        dfsStack.push_back(0);

        uint32_t bestPartialId = 0;
        uint16_t bestPartialRem = static_cast<uint16_t>(root.ribCount + root.stockRem);
        uint32_t explored = 0;

        auto pushBetChild = [&](const BetNode& child) -> bool {
            const uint64_t h = hashRibbonArray(child.rib, child.ribCount, child.stockRem);
            const bool isWin = (child.stockRem == 0 && child.ribCount == 2 &&
                                isBetrothalRoyal(child.rib[0]) && isBetrothalRoyal(child.rib[1]));
            if (!isWin && !visited.insert(h).second) return false;

            const uint32_t childId = static_cast<uint32_t>(nodes.size());
            nodes.push_back(child);
            if (isWin) {
                std::vector<SolverMove> path;
                uint32_t t = childId;
                while (t != 0) {
                    path.push_back(nodes[t].move);
                    t = nodes[t].parentId;
                }
                std::reverse(path.begin(), path.end());
                result.moves = std::move(path);
                result.solved = true;
                result.statesExplored = explored;
                auto end = std::chrono::high_resolution_clock::now();
                result.solveTimeMs = std::chrono::duration<float, std::milli>(end - startTime).count();
                return true;
            }
            dfsStack.push_back(childId);
            return false;
        };

        while (!dfsStack.empty()) {
            if ((explored & 63u) == 0) {
                if (cancelSignal && cancelSignal->load(std::memory_order_relaxed)) {
                    result.cancelled = true;
                    break;
                }
                auto now = std::chrono::high_resolution_clock::now();
                if (std::chrono::duration<float, std::milli>(now - startTime).count() >= timeoutMs) {
                    result.timedOut = true;
                    break;
                }
            }
            if (explored >= limit || nodes.size() >= limit * 2u) {
                result.timedOut = true;
                break;
            }

            const uint32_t curId = dfsStack.back();
            dfsStack.pop_back();
            ++explored;

            const BetNode cur = nodes[curId];
            const uint16_t totalRem = static_cast<uint16_t>(cur.ribCount + cur.stockRem);
            if (totalRem < bestPartialRem) {
                bestPartialRem = totalRem;
                bestPartialId = curId;
            }

            // Push lowest priority first (LIFO): 1) Stock draw, 2) 1-card discard, 3) 2-card discard
            if (cur.stockRem > 0 && cur.ribCount < 52) {
                BetNode child = cur;
                child.parentId = curId;
                child.rib[child.ribCount++] = stockCards[cur.stockRem - 1];
                child.stockRem = static_cast<uint8_t>(cur.stockRem - 1);
                child.move.action = SolverMove::Action::DrawStock;
                child.move.fromPile = stockIdx;
                child.move.toPile = static_cast<uint8_t>(baseIdx + cur.ribCount);
                child.move.notation = "Deal Stock";
                if (pushBetChild(child)) return result;
            }

            // 1-card sandwich discards (between i-1 and i+1)
            for (uint8_t i = 1; i + 1 < cur.ribCount; ++i) {
                if (isBetrothalRoyal(cur.rib[i])) continue;
                if (!ribbonCardsMatch(cur.rib[i - 1], cur.rib[i + 1])) continue;
                BetNode child{};
                child.parentId = curId;
                child.stockRem = cur.stockRem;
                child.ribCount = static_cast<uint8_t>(cur.ribCount - 1);
                for (uint8_t k = 0; k < i; ++k) child.rib[k] = cur.rib[k];
                for (uint8_t k = static_cast<uint8_t>(i + 1); k < cur.ribCount; ++k) child.rib[k - 1] = cur.rib[k];
                child.move.action = SolverMove::Action::MoveCards;
                child.move.fromPile = static_cast<uint8_t>(baseIdx + i + 1);
                child.move.cardIndex = 0;
                child.move.toPile = static_cast<uint8_t>(baseIdx + i - 1);
                child.move.notation = "Discard 1 Sandwiched";
                if (pushBetChild(child)) return result;
            }

            // 2-card sandwich discards (between i-1 and i+2) — highest priority (top of LIFO stack)
            for (uint8_t i = 1; i + 2 < cur.ribCount; ++i) {
                if (isBetrothalRoyal(cur.rib[i]) || isBetrothalRoyal(cur.rib[i + 1])) continue;
                if (!ribbonCardsMatch(cur.rib[i - 1], cur.rib[i + 2])) continue;
                BetNode child{};
                child.parentId = curId;
                child.stockRem = cur.stockRem;
                child.ribCount = static_cast<uint8_t>(cur.ribCount - 2);
                for (uint8_t k = 0; k < i; ++k) child.rib[k] = cur.rib[k];
                for (uint8_t k = static_cast<uint8_t>(i + 2); k < cur.ribCount; ++k) child.rib[k - 2] = cur.rib[k];
                child.move.action = SolverMove::Action::MoveCards;
                child.move.fromPile = static_cast<uint8_t>(baseIdx + i + 2);
                child.move.cardIndex = 0;
                child.move.toPile = static_cast<uint8_t>(baseIdx + i - 1);
                child.move.notation = "Discard 2 Sandwiched";
                if (pushBetChild(child)) return result;
            }
        }

        result.statesExplored = explored;
        if (!result.solved && bestPartialId != 0) {
            std::vector<SolverMove> path;
            uint32_t t = bestPartialId;
            while (t != 0) {
                path.push_back(nodes[t].move);
                t = nodes[t].parentId;
            }
            std::reverse(path.begin(), path.end());
            result.moves = std::move(path);
        }
        auto end = std::chrono::high_resolution_clock::now();
        result.solveTimeMs = std::chrono::duration<float, std::milli>(end - startTime).count();
        return result;
    }

    return result;
}

// ============================================================================
// Fast Native Suit-Agnostic Rank-Foundation Solver Archetype
// Declaratively driven by SolitaireGameDef::foundationMode:
//   - "hub_and_corners":     1 wrapping center hub (A->K) + N descending corners (K->A) (Windmill, Propeller)
//   - "hub_down_corners_up": 1 wrapping center hub (6->A) + N ascending corners (7->K) (Napoleon's Tomb)
//   - "rank_up":             N ascending rank-only foundations (Sir Tommy, Auld Lang Syne, Tam O'Shanter)
//   - "modular_steps":       N modular-interval foundations +1,+2,... (Calculation, Broken Intervals)
// ============================================================================

namespace {

inline void populateScriptReplayNotations(const SolitaireBoard& initialBoard, std::vector<SolverMove>& path) {
    if (path.empty()) return;
    SolitaireBoard replayBoard;
    replayBoard.setSolverSimulation(true);
    replayBoard.newDeal(initialBoard.seed(), initialBoard.activeGameDef());
    auto snap = initialBoard.captureSnapshot();
    snap.blackboard.widgetCards.clear();
    snap.blackboard.badges.clear();
    replayBoard.restoreSnapshot(snap);

    for (auto& sm : path) {
        sm.notation = buildMoveNotation(replayBoard, sm);
        if (sm.action == SolverMove::Action::DrawStock) {
            replayBoard.drawFromStock();
        } else {
            replayBoard.executeMove(sm.fromPile, sm.cardIndex, sm.toPile, false);
        }
    }
}

bool canUseRankFoundationSolver(const SolitaireBoard& board) noexcept {
    const auto& def = board.activeGameDef();
    if (def.id == "frog" || def.id == "fly") return false;
    const auto& piles = board.piles();
    if (def.foundationMode != "hub_and_corners" &&
        def.foundationMode != "hub_down_corners_up" &&
        def.foundationMode != "rank_up" &&
        def.foundationMode != "modular_steps") {
        return false;
    }

    uint8_t foundCount = 0;
    uint8_t tabCount = 0;
    bool hasWaste = false;
    size_t totalCards = 0;
    size_t maxTabSize = 0;
    for (const auto& p : piles) {
        totalCards += p.cards.size();
        if (p.type == PileType::Foundation) ++foundCount;
        else if (p.type == PileType::Tableau) {
            ++tabCount;
            if (p.cards.size() > maxTabSize) maxTabSize = p.cards.size();
        } else if (p.type == PileType::Waste) {
            hasWaste = true;
        }
    }
    if (totalCards == 0 || totalCards > 104) return false;

    if (def.foundationMode == "hub_and_corners" || def.foundationMode == "hub_down_corners_up") {
        return foundCount >= 3 && foundCount <= 9 && (foundCount % 2 == 1) &&
               tabCount >= 1 && tabCount <= 16 && maxTabSize <= 1 &&
               def.maxRedeals == 0;
    }
    if (def.foundationMode == "rank_up") {
        return foundCount >= 1 && foundCount <= 8 &&
               tabCount >= 1 && tabCount <= 12 &&
               (def.tableauBuild == "none" || def.tableauBuild == "any") &&
               def.maxRedeals == 0;
    }
    // modular_steps
    return foundCount >= 2 && foundCount <= 8 &&
           tabCount >= 1 && tabCount <= 12 &&
           hasWaste && def.maxRedeals == 0;
}

SolveResult solveHubAndCornersBoard(
    const SolitaireBoard& initialBoard,
    uint32_t maxStates,
    float timeoutMs,
    std::atomic<bool>* cancelSignal
) {
    auto startTime = std::chrono::high_resolution_clock::now();
    SolveResult result{};
    const auto& def = initialBoard.activeGameDef();
    const auto& piles = initialBoard.piles();

    uint8_t stockIdx = 255;
    uint8_t wasteIdx = 255;
    uint8_t foundIdxs[9]{};
    uint8_t foundCount = 0;
    uint8_t tabIdxs[16]{};
    uint8_t tabCount = 0;
    uint16_t totalCards = 0;

    for (size_t i = 0; i < piles.size(); ++i) {
        totalCards += static_cast<uint16_t>(piles[i].cards.size());
        if (piles[i].type == PileType::Stock && stockIdx == 255) {
            stockIdx = static_cast<uint8_t>(i);
        } else if (piles[i].type == PileType::Waste && wasteIdx == 255) {
            wasteIdx = static_cast<uint8_t>(i);
        } else if (piles[i].type == PileType::Foundation && foundCount < 9) {
            foundIdxs[foundCount++] = static_cast<uint8_t>(i);
        } else if (piles[i].type == PileType::Tableau && tabCount < 16) {
            tabIdxs[tabCount++] = static_cast<uint8_t>(i);
        }
    }

    const uint8_t hubOrd = foundCount / 2;
    const uint8_t hubPileIdx = foundIdxs[hubOrd];
    uint8_t cornerIdxs[8]{};
    uint8_t cornerCount = 0;
    for (uint8_t f = 0; f < foundCount; ++f) {
        if (f != hubOrd) cornerIdxs[cornerCount++] = foundIdxs[f];
    }

    const bool hubDown = (def.foundationMode == "hub_down_corners_up");
    const uint8_t cornerCap = hubDown ? 7u : 13u;
    const uint8_t hubTarget = static_cast<uint8_t>(
        totalCards > cornerCount * cornerCap ? (totalCards - cornerCount * cornerCap) : (hubDown ? 24u : 52u)
    );
    const uint8_t hubBaseRank = piles[hubPileIdx].cards.empty()
        ? (hubDown ? 6u : 1u)
        : static_cast<uint8_t>(piles[hubPileIdx].cards[0].rank);
    const bool allowCornerToHub = !hubDown;
    const bool allowWasteToEmptyCell = (def.emptyTableau == "any" && def.autoRefillTableau != "waste_then_stock" && def.autoRefillTableau != "stock");

    // 0 = none, 1 = waste_then_stock, 2 = stock
    uint8_t refillMode = 0;
    if (def.autoRefillTableau == "waste_then_stock") refillMode = 1;
    else if (def.autoRefillTableau == "stock") refillMode = 2;

    uint8_t stockRanks[104]{};
    uint8_t initialStockRem = 0;
    if (stockIdx != 255) {
        initialStockRem = static_cast<uint8_t>(std::min<size_t>(piles[stockIdx].cards.size(), 104u));
        for (uint8_t i = 0; i < initialStockRem; ++i) {
            stockRanks[i] = static_cast<uint8_t>(piles[stockIdx].cards[i].rank);
        }
    }

    auto hubNextRank = [hubDown, hubBaseRank, hubTarget](uint8_t hubSz) noexcept -> uint8_t {
        if (hubSz >= hubTarget) return 0;
        if (hubDown) {
            return static_cast<uint8_t>(6u - (hubSz % 6u));
        }
        return static_cast<uint8_t>(((hubBaseRank - 1u + hubSz) % 13u) + 1u);
    };
    auto cornerTopRank = [hubDown](uint8_t cSz) noexcept -> uint8_t {
        if (cSz == 0) return 0u;
        return hubDown ? static_cast<uint8_t>(6u + cSz) : static_cast<uint8_t>(14u - cSz);
    };
    auto cornerNextRank = [hubDown, cornerCap](uint8_t cSz) noexcept -> uint8_t {
        if (cSz >= cornerCap) return 0u;
        return hubDown ? static_cast<uint8_t>(7u + cSz) : static_cast<uint8_t>(13u - cSz);
    };

    struct HubNode {
        uint32_t parentId{0};
        uint16_t depth{0};
        int32_t score{0};
        uint8_t hubSize{0};
        uint8_t corners[8]{};
        uint8_t sails[16]{};
        uint8_t stockRem{0};
        uint8_t wasteCount{0};
        uint8_t waste[104]{};
        SolverMove move{};
    };

    auto applyRefill = [&](HubNode& st) noexcept {
        if (refillMode == 0) return;
        for (uint8_t s = 0; s < tabCount; ++s) {
            if (st.sails[s] == 0) {
                if (refillMode == 1 && st.wasteCount > 0) {
                    st.sails[s] = st.waste[--st.wasteCount];
                } else if (st.stockRem > 0) {
                    st.sails[s] = stockRanks[--st.stockRem];
                }
            }
        }
    };

    auto hashHubNode = [&](const HubNode& st) noexcept -> uint64_t {
        uint8_t sc[8];
        for (uint8_t i = 0; i < cornerCount; ++i) sc[i] = st.corners[i];
        std::sort(sc, sc + cornerCount);

        uint8_t ss[16];
        for (uint8_t i = 0; i < tabCount; ++i) ss[i] = st.sails[i];
        std::sort(ss, ss + tabCount);

        uint64_t h = 14695981039346656037ULL;
        auto mix = [&](uint64_t v) noexcept {
            h ^= v;
            h *= 1099511628211ULL;
        };
        mix(st.hubSize);
        mix(st.stockRem);
        mix(st.wasteCount);
        for (uint8_t i = 0; i < cornerCount; ++i) mix(sc[i]);
        for (uint8_t i = 0; i < tabCount; ++i) mix(ss[i]);
        for (uint8_t i = 0; i < st.wasteCount; ++i) mix(st.waste[i]);
        return h;
    };

    auto isDeadEnd = [&](const HubNode& st) noexcept -> bool {
        if (st.stockRem > 0 || st.wasteCount > 0) return false;
        const uint8_t needH = hubNextRank(st.hubSize);
        if (needH == 0) return false;
        for (uint8_t s = 0; s < tabCount; ++s) {
            if (st.sails[s] == needH) return false;
        }
        for (uint8_t c = 0; c < cornerCount; ++c) {
            if (st.corners[c] > 0 && cornerTopRank(st.corners[c]) == needH) return false;
        }
        // With Stock and Waste empty, no new card can appear on Sails and building corners
        // only covers corner tops. If needH is neither on a Sail nor a Corner top, Hub is deadlocked.
        return true;
    };

    auto evalHubNode = [&](const HubNode& st) noexcept -> int32_t {
        int32_t totalCorners = 0;
        for (uint8_t c = 0; c < cornerCount; ++c) totalCorners += st.corners[c];

        // Weight Hub higher than Corners so Corner -> Hub transfers are strongly rewarded
        int32_t score = static_cast<int32_t>(st.hubSize) * 185 +
                        totalCorners * 125 -
                        static_cast<int32_t>(st.wasteCount) * 14 -
                        static_cast<int32_t>(st.depth) * 2;

        // Track available ranks across Sails, Waste top, and Corner tops
        uint16_t sailMask = 0;
        uint16_t availMask = 0;
        uint8_t distinctSails = 0;
        for (uint8_t s = 0; s < tabCount; ++s) {
            uint8_t r = st.sails[s];
            if (r >= 1 && r <= 13) {
                uint16_t bit = static_cast<uint16_t>(1u << r);
                if ((sailMask & bit) == 0) {
                    sailMask |= bit;
                    ++distinctSails;
                }
                availMask |= bit;
            }
        }
        if (st.wasteCount > 0) {
            uint8_t wr = st.waste[st.wasteCount - 1];
            if (wr >= 1 && wr <= 13) availMask |= static_cast<uint16_t>(1u << wr);
        }
        for (uint8_t c = 0; c < cornerCount; ++c) {
            if (st.corners[c] > 0) {
                uint8_t cr = cornerTopRank(st.corners[c]);
                availMask |= static_cast<uint16_t>(1u << cr);
            }
        }

        // Reward having a live Hub chain ready (next 1..3 ranks immediately playable)
        if (st.hubSize < hubTarget) {
            const uint8_t r1 = hubNextRank(st.hubSize);
            if (availMask & (1u << r1)) {
                score += 45;
                if (st.hubSize + 1 < hubTarget) {
                    const uint8_t r2 = hubNextRank(static_cast<uint8_t>(st.hubSize + 1));
                    if (availMask & (1u << r2)) {
                        score += 25;
                        if (st.hubSize + 2 < hubTarget) {
                            const uint8_t r3 = hubNextRank(static_cast<uint8_t>(st.hubSize + 2));
                            if (availMask & (1u << r3)) score += 12;
                        }
                    }
                }
            }
        }

        // Reward rank diversity across open Sails (avoids getting stuck with duplicate ranks)
        score += static_cast<int32_t>(distinctSails) * 9;
        return score;
    };

    HubNode root{};
    root.hubSize = static_cast<uint8_t>(piles[hubPileIdx].cards.size());
    for (uint8_t c = 0; c < cornerCount; ++c) {
        root.corners[c] = static_cast<uint8_t>(piles[cornerIdxs[c]].cards.size());
    }
    for (uint8_t s = 0; s < tabCount; ++s) {
        root.sails[s] = piles[tabIdxs[s]].cards.empty()
            ? 0u
            : static_cast<uint8_t>(piles[tabIdxs[s]].cards.back().rank);
    }
    root.stockRem = initialStockRem;
    if (wasteIdx != 255) {
        root.wasteCount = static_cast<uint8_t>(std::min<size_t>(piles[wasteIdx].cards.size(), 104u));
        for (uint8_t i = 0; i < root.wasteCount; ++i) {
            root.waste[i] = static_cast<uint8_t>(piles[wasteIdx].cards[i].rank);
        }
    }

    auto isWin = [&](const HubNode& st) noexcept -> bool {
        uint16_t placed = st.hubSize;
        for (uint8_t c = 0; c < cornerCount; ++c) placed += st.corners[c];
        return placed >= totalCards;
    };

    if (isWin(root)) {
        result.solved = true;
        return result;
    }

    root.score = evalHubNode(root);

    std::vector<HubNode> nodes;
    nodes.reserve(std::min<size_t>(maxStates + 1024u, 131072u));
    auto cmp = [&nodes](uint32_t a, uint32_t b) noexcept {
        return nodes[a].score < nodes[b].score;
    };
    std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> open(cmp);
    FlatHashSet64 visited;
    visited.reserve(std::min<size_t>(maxStates * 2u, 262144u));

    visited.insert(hashHubNode(root));
    nodes.push_back(root);
    open.push(0);

    uint32_t explored = 0;
    uint32_t bestPartialId = 0;
    uint16_t bestPartialPlaced = 0;
    int32_t bestPartialScore = -2147483647;

    auto pushChild = [&](HubNode& child) -> bool {
        if (isWin(child)) {
            uint32_t winId = static_cast<uint32_t>(nodes.size());
            nodes.push_back(child);
            std::vector<SolverMove> path;
            uint32_t trace = winId;
            while (trace != 0) {
                path.push_back(nodes[trace].move);
                trace = nodes[trace].parentId;
            }
            std::reverse(path.begin(), path.end());
            populateScriptReplayNotations(initialBoard, path);
            result.moves = std::move(path);
            result.solved = true;
            result.statesExplored = explored;
            auto end = std::chrono::high_resolution_clock::now();
            result.solveTimeMs = std::chrono::duration<float, std::milli>(end - startTime).count();
            return true;
        }
        if (isDeadEnd(child)) return false;
        uint64_t h = hashHubNode(child);
        if (!visited.insert(h).second) return false;
        child.score = evalHubNode(child);
        uint32_t cid = static_cast<uint32_t>(nodes.size());
        uint16_t placed = child.hubSize;
        for (uint8_t c = 0; c < cornerCount; ++c) placed += child.corners[c];
        if (child.depth >= 2u && (placed > bestPartialPlaced || (placed == bestPartialPlaced && child.score > bestPartialScore))) {
            bestPartialPlaced = placed;
            bestPartialScore = child.score;
            bestPartialId = cid;
        }
        nodes.push_back(child);
        open.push(cid);
        return false;
    };

    while (!open.empty()) {
        if ((explored & 63u) == 0) {
            if (cancelSignal && cancelSignal->load(std::memory_order_relaxed)) {
                result.cancelled = true;
                break;
            }
            auto now = std::chrono::high_resolution_clock::now();
            float elapsed = std::chrono::duration<float, std::milli>(now - startTime).count();
            if (elapsed >= timeoutMs || nodes.size() >= maxStates) {
                result.timedOut = true;
                break;
            }
        }

        const uint32_t curId = open.top();
        open.pop();
        ++explored;

        const HubNode cur = nodes[curId];
        if (cur.depth >= 320u) continue;

        const uint8_t needH = hubNextRank(cur.hubSize);
        const uint8_t wasteTop = (cur.wasteCount > 0) ? cur.waste[cur.wasteCount - 1] : 0u;

        // 1. Moves to Center Hub
        if (needH != 0) {
            // 1a. Waste -> Hub
            if (wasteIdx != 255 && cur.wasteCount > 0 && wasteTop == needH) {
                HubNode child = cur;
                child.parentId = curId;
                child.depth = static_cast<uint16_t>(cur.depth + 1);
                child.move.action = SolverMove::Action::MoveCards;
                child.move.fromPile = wasteIdx;
                child.move.cardIndex = static_cast<uint8_t>(cur.wasteCount - 1);
                child.move.toPile = hubPileIdx;
                --child.wasteCount;
                ++child.hubSize;
                applyRefill(child);
                if (pushChild(child)) return result;
            }

            // 1b. Sail -> Hub (symmetry: only 1 sail of rank needH; skip if identical Waste top refills it)
            if (!(refillMode == 1 && cur.wasteCount > 0 && wasteTop == needH)) {
                for (uint8_t s = 0; s < tabCount; ++s) {
                    if (cur.sails[s] != needH) continue;
                    HubNode child = cur;
                    child.parentId = curId;
                    child.depth = static_cast<uint16_t>(cur.depth + 1);
                    child.move.action = SolverMove::Action::MoveCards;
                    child.move.fromPile = tabIdxs[s];
                    child.move.cardIndex = 0;
                    child.move.toPile = hubPileIdx;
                    child.sails[s] = 0;
                    ++child.hubSize;
                    applyRefill(child);
                    if (pushChild(child)) return result;
                    break; // All sails with rank needH are symmetric
                }
            }

            // 1c. Corner -> Hub (symmetry: skip duplicate corner sizes — all have identical top rank needH)
            if (allowCornerToHub) {
                for (uint8_t c = 0; c < cornerCount; ++c) {
                    if (cur.corners[c] == 0 || cornerTopRank(cur.corners[c]) != needH) continue;
                    HubNode child = cur;
                    child.parentId = curId;
                    child.depth = static_cast<uint16_t>(cur.depth + 1);
                    child.move.action = SolverMove::Action::MoveCards;
                    child.move.fromPile = cornerIdxs[c];
                    child.move.cardIndex = static_cast<uint8_t>(cur.corners[c] - 1);
                    child.move.toPile = hubPileIdx;
                    --child.corners[c];
                    ++child.hubSize;
                    applyRefill(child);
                    if (pushChild(child)) return result;
                    break; // All corners with top rank needH have the exact same size
                }
            }
        }

        // 2. Moves to Corner Foundations (deduplicate symmetric corner sizes and sail ranks)
        uint16_t triedCornerSizes = 0;
        for (uint8_t c = 0; c < cornerCount; ++c) {
            const uint8_t cSz = cur.corners[c];
            if (cSz >= cornerCap) continue;
            const uint16_t cBit = static_cast<uint16_t>(1u << cSz);
            if (triedCornerSizes & cBit) continue;
            triedCornerSizes |= cBit;

            const uint8_t needC = cornerNextRank(cSz);

            // 2a. Waste -> Corner
            if (wasteIdx != 255 && cur.wasteCount > 0 && wasteTop == needC) {
                HubNode child = cur;
                child.parentId = curId;
                child.depth = static_cast<uint16_t>(cur.depth + 1);
                child.move.action = SolverMove::Action::MoveCards;
                child.move.fromPile = wasteIdx;
                child.move.cardIndex = static_cast<uint8_t>(cur.wasteCount - 1);
                child.move.toPile = cornerIdxs[c];
                --child.wasteCount;
                ++child.corners[c];
                applyRefill(child);
                if (pushChild(child)) return result;
            }

            // 2b. Sail -> Corner (symmetry: only 1 sail of rank needC; skip if Waste top == needC under waste_then_stock)
            if (!(refillMode == 1 && cur.wasteCount > 0 && wasteTop == needC)) {
                for (uint8_t s = 0; s < tabCount; ++s) {
                    if (cur.sails[s] != needC) continue;
                    HubNode child = cur;
                    child.parentId = curId;
                    child.depth = static_cast<uint16_t>(cur.depth + 1);
                    child.move.action = SolverMove::Action::MoveCards;
                    child.move.fromPile = tabIdxs[s];
                    child.move.cardIndex = 0;
                    child.move.toPile = cornerIdxs[c];
                    child.sails[s] = 0;
                    ++child.corners[c];
                    applyRefill(child);
                    if (pushChild(child)) return result;
                    break;
                }
            }
        }

        // 2c. Waste -> Empty Helper Cell (for manual-refill hub_down_corners_up / Napoleon's Tomb)
        if (allowWasteToEmptyCell && wasteIdx != 255 && cur.wasteCount > 0) {
            for (uint8_t s = 0; s < tabCount; ++s) {
                if (cur.sails[s] != 0) continue;
                HubNode child = cur;
                child.parentId = curId;
                child.depth = static_cast<uint16_t>(cur.depth + 1);
                child.move.action = SolverMove::Action::MoveCards;
                child.move.fromPile = wasteIdx;
                child.move.cardIndex = static_cast<uint8_t>(cur.wasteCount - 1);
                child.move.toPile = tabIdxs[s];
                child.sails[s] = child.waste[--child.wasteCount];
                if (pushChild(child)) return result;
                break; // All empty helper cells are symmetric
            }
        }

        // 3. Draw from Stock -> Waste
        if (stockIdx != 255 && wasteIdx != 255 && cur.stockRem > 0 && cur.wasteCount < 104u) {
            HubNode child = cur;
            child.parentId = curId;
            child.depth = static_cast<uint16_t>(cur.depth + 1);
            child.move.action = SolverMove::Action::DrawStock;
            child.move.fromPile = stockIdx;
            child.move.cardIndex = 0;
            child.move.toPile = wasteIdx;
            child.waste[child.wasteCount++] = stockRanks[--child.stockRem];
            if (pushChild(child)) return result;
        }
    }

    result.statesExplored = explored;
    if (!result.solved && !result.cancelled && bestPartialId != 0) {
        std::vector<SolverMove> path;
        uint32_t trace = bestPartialId;
        while (trace != 0) {
            path.push_back(nodes[trace].move);
            trace = nodes[trace].parentId;
        }
        std::reverse(path.begin(), path.end());
        populateScriptReplayNotations(initialBoard, path);
        result.moves = std::move(path);
        result.isPartialDemo = !result.moves.empty();
    }
    auto end = std::chrono::high_resolution_clock::now();
    result.solveTimeMs = std::chrono::duration<float, std::milli>(end - startTime).count();
    return result;
}

SolveResult solveRankUpBoard(
    const SolitaireBoard& initialBoard,
    uint32_t maxStates,
    float timeoutMs,
    std::atomic<bool>* cancelSignal
) {
    auto startTime = std::chrono::high_resolution_clock::now();
    SolveResult result{};
    const auto& def = initialBoard.activeGameDef();
    const auto& piles = initialBoard.piles();

    uint8_t stockIdx = 255;
    uint8_t wasteIdx = 255;
    uint8_t foundIdxs[8]{};
    uint8_t foundCount = 0;
    uint8_t tabIdxs[12]{};
    uint8_t tabCount = 0;
    uint16_t totalCards = 0;

    for (size_t i = 0; i < piles.size(); ++i) {
        totalCards += static_cast<uint16_t>(piles[i].cards.size());
        if (piles[i].type == PileType::Stock && stockIdx == 255) {
            stockIdx = static_cast<uint8_t>(i);
        } else if (piles[i].type == PileType::Waste && wasteIdx == 255) {
            wasteIdx = static_cast<uint8_t>(i);
        } else if (piles[i].type == PileType::Foundation && foundCount < 8) {
            foundIdxs[foundCount++] = static_cast<uint8_t>(i);
        } else if (piles[i].type == PileType::Tableau && tabCount < 12) {
            tabIdxs[tabCount++] = static_cast<uint8_t>(i);
        }
    }

    const bool dealToAll = (def.stockDealMode == "deal_to_all_columns");
    const bool allowWasteToTab = (def.tableauBuild == "any");

    uint8_t stockRanks[104]{};
    uint8_t initialStockRem = 0;
    if (stockIdx != 255) {
        initialStockRem = static_cast<uint8_t>(std::min<size_t>(piles[stockIdx].cards.size(), 104u));
        for (uint8_t i = 0; i < initialStockRem; ++i) {
            stockRanks[i] = static_cast<uint8_t>(piles[stockIdx].cards[i].rank);
        }
    }

    struct RankUpNode {
        uint32_t parentId{0};
        uint16_t depth{0};
        int32_t score{0};
        uint8_t foundSizes[8]{};
        uint8_t tabSizes[12]{};
        uint8_t tabCards[12][32]{};
        uint8_t stockRem{0};
        uint8_t wasteCount{0};
        uint8_t waste[52]{};
        SolverMove move{};
    };

    auto hashNode = [&](const RankUpNode& st) noexcept -> uint64_t {
        uint8_t sf[8];
        for (uint8_t f = 0; f < foundCount; ++f) sf[f] = st.foundSizes[f];
        std::sort(sf, sf + foundCount);

        uint64_t h = 14695981039346656037ULL;
        auto mix = [&](uint64_t v) noexcept {
            h ^= v;
            h *= 1099511628211ULL;
        };
        mix(st.stockRem);
        mix(st.wasteCount);
        for (uint8_t f = 0; f < foundCount; ++f) mix(sf[f]);
        for (uint8_t i = 0; i < st.wasteCount; ++i) mix(st.waste[i]);

        if (!dealToAll && allowWasteToTab) {
            // Tableau piles are symmetric when dealing to Waste instead of column-order rows
            uint64_t th[12]{};
            for (uint8_t t = 0; t < tabCount; ++t) {
                uint64_t ph = 14695981039346656037ULL ^ st.tabSizes[t];
                ph *= 1099511628211ULL;
                for (uint8_t k = 0; k < st.tabSizes[t]; ++k) {
                    ph ^= st.tabCards[t][k];
                    ph *= 1099511628211ULL;
                }
                th[t] = ph;
            }
            std::sort(th, th + tabCount);
            for (uint8_t t = 0; t < tabCount; ++t) mix(th[t]);
        } else {
            for (uint8_t t = 0; t < tabCount; ++t) {
                mix(0xFF00u | st.tabSizes[t]);
                for (uint8_t k = 0; k < st.tabSizes[t]; ++k) mix(st.tabCards[t][k]);
            }
        }
        return h;
    };

    auto evalNode = [&](const RankUpNode& st) noexcept -> int32_t {
        int32_t placed = 0;
        for (uint8_t f = 0; f < foundCount; ++f) placed += st.foundSizes[f];
        int32_t score = placed * 250 + static_cast<int32_t>(st.stockRem) * 12 - static_cast<int32_t>(st.depth) * 2;
        for (uint8_t t = 0; t < tabCount; ++t) {
            const uint8_t sz = st.tabSizes[t];
            if (sz == 0) {
                score += 30;
            } else if (allowWasteToTab) {
                // Reward descending stacks (high cards on bottom, low cards on top)
                // and penalize burying lower cards beneath higher ones (Sir Tommy strategy)
                for (uint8_t k = 1; k < sz; ++k) {
                    if (st.tabCards[t][k] <= st.tabCards[t][k - 1]) {
                        score += 22;
                    } else {
                        score -= static_cast<int32_t>(st.tabCards[t][k] - st.tabCards[t][k - 1]) * 18;
                    }
                }
                if (st.tabCards[t][0] == 13u) score += 35;
            }
        }
        return score;
    };

    RankUpNode root{};
    for (uint8_t f = 0; f < foundCount; ++f) {
        root.foundSizes[f] = static_cast<uint8_t>(piles[foundIdxs[f]].cards.size());
    }
    for (uint8_t t = 0; t < tabCount; ++t) {
        uint8_t sz = static_cast<uint8_t>(std::min<size_t>(piles[tabIdxs[t]].cards.size(), 32u));
        root.tabSizes[t] = sz;
        for (uint8_t k = 0; k < sz; ++k) {
            root.tabCards[t][k] = static_cast<uint8_t>(piles[tabIdxs[t]].cards[k].rank);
        }
    }
    root.stockRem = initialStockRem;
    if (wasteIdx != 255) {
        root.wasteCount = static_cast<uint8_t>(std::min<size_t>(piles[wasteIdx].cards.size(), 52u));
        for (uint8_t i = 0; i < root.wasteCount; ++i) {
            root.waste[i] = static_cast<uint8_t>(piles[wasteIdx].cards[i].rank);
        }
    }

    auto isWin = [&](const RankUpNode& st) noexcept -> bool {
        uint16_t placed = 0;
        for (uint8_t f = 0; f < foundCount; ++f) placed += st.foundSizes[f];
        return placed >= totalCards;
    };

    if (isWin(root)) {
        result.solved = true;
        return result;
    }

    root.score = evalNode(root);
    std::vector<RankUpNode> nodes;
    nodes.reserve(std::min<size_t>(maxStates + 512u, 65536u));
    auto cmp = [&nodes](uint32_t a, uint32_t b) noexcept {
        return nodes[a].score < nodes[b].score;
    };
    std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> open(cmp);
    FlatHashSet64 visited;
    visited.reserve(std::min<size_t>(maxStates * 2u, 131072u));

    visited.insert(hashNode(root));
    nodes.push_back(root);
    open.push(0);

    uint32_t explored = 0;
    uint32_t bestPartialId = 0;
    int32_t bestPartialScore = -2147483647;

    auto pushChild = [&](RankUpNode& child) -> bool {
        if (isWin(child)) {
            uint32_t winId = static_cast<uint32_t>(nodes.size());
            nodes.push_back(child);
            std::vector<SolverMove> path;
            uint32_t trace = winId;
            while (trace != 0) {
                path.push_back(nodes[trace].move);
                trace = nodes[trace].parentId;
            }
            std::reverse(path.begin(), path.end());
            populateScriptReplayNotations(initialBoard, path);
            result.moves = std::move(path);
            result.solved = true;
            result.statesExplored = explored;
            auto end = std::chrono::high_resolution_clock::now();
            result.solveTimeMs = std::chrono::duration<float, std::milli>(end - startTime).count();
            return true;
        }
        uint64_t h = hashNode(child);
        if (!visited.insert(h).second) return false;
        child.score = evalNode(child);
        uint32_t cid = static_cast<uint32_t>(nodes.size());
        if (child.depth >= 2u && child.score > bestPartialScore) {
            bestPartialScore = child.score;
            bestPartialId = cid;
        }
        nodes.push_back(child);
        open.push(cid);
        return false;
    };

    while (!open.empty()) {
        if ((explored & 63u) == 0) {
            if (cancelSignal && cancelSignal->load(std::memory_order_relaxed)) {
                result.cancelled = true;
                break;
            }
            auto now = std::chrono::high_resolution_clock::now();
            float elapsed = std::chrono::duration<float, std::milli>(now - startTime).count();
            if (elapsed >= timeoutMs || nodes.size() >= maxStates) {
                result.timedOut = true;
                break;
            }
        }

        const uint32_t curId = open.top();
        open.pop();
        ++explored;

        const RankUpNode cur = nodes[curId];
        if (cur.depth >= 260u) continue;

        bool pushedFoundationMove = false;

        // 1. Tableau top -> Foundation (symmetry: deduplicate foundation sizes)
        for (uint8_t t = 0; t < tabCount; ++t) {
            if (cur.tabSizes[t] == 0) continue;
            const uint8_t topR = cur.tabCards[t][cur.tabSizes[t] - 1];
            for (uint8_t f = 0; f < foundCount; ++f) {
                if (cur.foundSizes[f] >= 13u) continue;
                if (topR != cur.foundSizes[f] + 1u) continue;
                RankUpNode child = cur;
                child.parentId = curId;
                child.depth = static_cast<uint16_t>(cur.depth + 1);
                child.move.action = SolverMove::Action::MoveCards;
                child.move.fromPile = tabIdxs[t];
                child.move.cardIndex = static_cast<uint8_t>(cur.tabSizes[t] - 1);
                child.move.toPile = foundIdxs[f];
                --child.tabSizes[t];
                ++child.foundSizes[f];
                pushedFoundationMove = true;
                if (pushChild(child)) return result;
                break; // All foundations needing topR have the exact same size
            }
        }

        // 2. Waste top -> Foundation
        if (wasteIdx != 255 && cur.wasteCount > 0) {
            const uint8_t wTop = cur.waste[cur.wasteCount - 1];
            for (uint8_t f = 0; f < foundCount; ++f) {
                if (cur.foundSizes[f] >= 13u) continue;
                if (wTop != cur.foundSizes[f] + 1u) continue;
                RankUpNode child = cur;
                child.parentId = curId;
                child.depth = static_cast<uint16_t>(cur.depth + 1);
                child.move.action = SolverMove::Action::MoveCards;
                child.move.fromPile = wasteIdx;
                child.move.cardIndex = static_cast<uint8_t>(cur.wasteCount - 1);
                child.move.toPile = foundIdxs[f];
                --child.wasteCount;
                ++child.foundSizes[f];
                pushedFoundationMove = true;
                if (pushChild(child)) return result;
                break;
            }
        }

        // 3. Waste top -> Tableau (if tableau_build == "any", e.g. Sir Tommy)
        //    Skip parking if the drawn card can immediately go to a Foundation.
        if (allowWasteToTab && wasteIdx != 255 && cur.wasteCount > 0 && !pushedFoundationMove) {
            bool seenEmpty = false;
            for (uint8_t t = 0; t < tabCount; ++t) {
                if (cur.tabSizes[t] >= 32u) continue;
                if (cur.tabSizes[t] == 0) {
                    if (seenEmpty) continue;
                    seenEmpty = true;
                }
                RankUpNode child = cur;
                child.parentId = curId;
                child.depth = static_cast<uint16_t>(cur.depth + 1);
                child.move.action = SolverMove::Action::MoveCards;
                child.move.fromPile = wasteIdx;
                child.move.cardIndex = static_cast<uint8_t>(cur.wasteCount - 1);
                child.move.toPile = tabIdxs[t];
                child.tabCards[t][child.tabSizes[t]++] = child.waste[--child.wasteCount];
                if (pushChild(child)) return result;
            }
        }

        // 4. Stock Draw
        if (stockIdx != 255 && cur.stockRem > 0) {
            if (dealToAll) {
                // In deal_to_all_columns with no tableau building (Auld Lang Syne / Tam O'Shanter),
                // always play available foundation promotions before burying them under a new row.
                if (!pushedFoundationMove) {
                    RankUpNode child = cur;
                    child.parentId = curId;
                    child.depth = static_cast<uint16_t>(cur.depth + 1);
                    child.move.action = SolverMove::Action::DrawStock;
                    child.move.fromPile = stockIdx;
                    child.move.cardIndex = 0;
                    child.move.toPile = tabIdxs[0];
                    for (uint8_t t = 0; t < tabCount && child.stockRem > 0; ++t) {
                        if (child.tabSizes[t] < 32u) {
                            child.tabCards[t][child.tabSizes[t]++] = stockRanks[--child.stockRem];
                        }
                    }
                    if (pushChild(child)) return result;
                }
            } else if (wasteIdx != 255 && cur.wasteCount < 52u) {
                // In Sir Tommy (allowWasteToTab), the draw slot must be played/parked before turning next card
                if (!allowWasteToTab || (cur.wasteCount == 0 && !pushedFoundationMove)) {
                    RankUpNode child = cur;
                    child.parentId = curId;
                    child.depth = static_cast<uint16_t>(cur.depth + 1);
                    child.move.action = SolverMove::Action::DrawStock;
                    child.move.fromPile = stockIdx;
                    child.move.cardIndex = 0;
                    child.move.toPile = wasteIdx;
                    child.waste[child.wasteCount++] = stockRanks[--child.stockRem];
                    if (pushChild(child)) return result;
                }
            }
        }
    }

    result.statesExplored = explored;
    if (!result.solved && !result.cancelled && bestPartialId != 0) {
        std::vector<SolverMove> path;
        uint32_t trace = bestPartialId;
        while (trace != 0) {
            path.push_back(nodes[trace].move);
            trace = nodes[trace].parentId;
        }
        std::reverse(path.begin(), path.end());
        populateScriptReplayNotations(initialBoard, path);
        result.moves = std::move(path);
        result.isPartialDemo = !result.moves.empty();
    }
    auto end = std::chrono::high_resolution_clock::now();
    result.solveTimeMs = std::chrono::duration<float, std::milli>(end - startTime).count();
    return result;
}

SolveResult solveModularStepsBoard(
    const SolitaireBoard& initialBoard,
    uint32_t maxStates,
    float timeoutMs,
    std::atomic<bool>* cancelSignal
) {
    auto startTime = std::chrono::high_resolution_clock::now();
    SolveResult result{};
    const auto& piles = initialBoard.piles();

    uint8_t stockIdx = 255;
    uint8_t wasteIdx = 255;
    uint8_t foundIdxs[8]{};
    uint8_t foundCount = 0;
    uint8_t tabIdxs[12]{};
    uint8_t tabCount = 0;
    uint16_t totalCards = 0;

    for (size_t i = 0; i < piles.size(); ++i) {
        totalCards += static_cast<uint16_t>(piles[i].cards.size());
        if (piles[i].type == PileType::Stock && stockIdx == 255) {
            stockIdx = static_cast<uint8_t>(i);
        } else if (piles[i].type == PileType::Waste && wasteIdx == 255) {
            wasteIdx = static_cast<uint8_t>(i);
        } else if (piles[i].type == PileType::Foundation && foundCount < 8) {
            foundIdxs[foundCount++] = static_cast<uint8_t>(i);
        } else if (piles[i].type == PileType::Tableau && tabCount < 12) {
            tabIdxs[tabCount++] = static_cast<uint8_t>(i);
        }
    }

    uint8_t stockRanks[104]{};
    uint8_t initialStockRem = 0;
    if (stockIdx != 255) {
        initialStockRem = static_cast<uint8_t>(std::min<size_t>(piles[stockIdx].cards.size(), 104u));
        for (uint8_t i = 0; i < initialStockRem; ++i) {
            stockRanks[i] = static_cast<uint8_t>(piles[stockIdx].cards[i].rank);
        }
    }

    // Foundation f has step (f + 1) mod 13, starting at rank (f + 1)
    auto modNextRank = [](uint8_t fIdx, uint8_t fSz) noexcept -> uint8_t {
        if (fSz == 0 || fSz >= 13u) return 0u;
        const uint8_t step = static_cast<uint8_t>(fIdx + 1u);
        return static_cast<uint8_t>((((static_cast<uint32_t>(fSz) + 1u) * step - 1u) % 13u) + 1u);
    };

    struct ModNode {
        uint32_t parentId{0};
        uint16_t depth{0};
        int32_t score{0};
        uint8_t foundSizes[8]{};
        uint8_t tabSizes[12]{};
        uint8_t tabCards[12][26]{};
        uint8_t stockRem{0};
        uint8_t drawCard{0}; // 0 = empty draw slot, 1..13 = rank in draw slot
        SolverMove move{};
    };

    auto minDist = [&](const ModNode& st, uint8_t r) noexcept -> int32_t {
        if (r == 13u) return 12;
        int32_t best = 12;
        for (uint8_t f = 0; f < foundCount; ++f) {
            const uint8_t fsz = st.foundSizes[f];
            if (fsz == 0 || fsz >= 13u) continue;
            const uint8_t step = static_cast<uint8_t>(f + 1u);
            const uint8_t rem = static_cast<uint8_t>(13u - fsz);
            uint8_t cur = static_cast<uint8_t>((((static_cast<uint32_t>(fsz) * step) - 1u) % 13u) + 1u);
            for (int32_t d = 1; d <= rem && d < best; ++d) {
                cur = static_cast<uint8_t>(((cur - 1u + step) % 13u) + 1u);
                if (cur == r) {
                    best = d;
                    break;
                }
            }
        }
        return best;
    };

    auto hashModNode = [&](const ModNode& st) noexcept -> uint64_t {
        uint64_t h = 14695981039346656037ULL;
        auto mix = [&](uint64_t v) noexcept {
            h ^= v;
            h *= 1099511628211ULL;
        };
        mix(st.stockRem);
        mix(st.drawCard);
        for (uint8_t f = 0; f < foundCount; ++f) mix(st.foundSizes[f]);

        // Tableau/waste piles are completely symmetric — sort their per-pile hashes
        uint64_t th[12]{};
        for (uint8_t t = 0; t < tabCount; ++t) {
            uint64_t ph = 14695981039346656037ULL ^ st.tabSizes[t];
            ph *= 1099511628211ULL;
            for (uint8_t k = 0; k < st.tabSizes[t]; ++k) {
                ph ^= st.tabCards[t][k];
                ph *= 1099511628211ULL;
            }
            th[t] = ph;
        }
        std::sort(th, th + tabCount);
        for (uint8_t t = 0; t < tabCount; ++t) mix(th[t]);
        return h;
    };

    auto evalModNode = [&](const ModNode& st) noexcept -> int32_t {
        int32_t score = 0;
        for (uint8_t f = 0; f < foundCount; ++f) {
            score += static_cast<int32_t>(st.foundSizes[f]) * 350;
        }
        for (uint8_t t = 0; t < tabCount; ++t) {
            const uint8_t sz = st.tabSizes[t];
            if (sz == 0) {
                score += 18;
            } else {
                int32_t prevD = 13;
                for (uint8_t k = 0; k < sz; ++k) {
                    const uint8_t r = st.tabCards[t][k];
                    const int32_t d = minDist(st, r);
                    if (r == 13u) {
                        score += (k == 0) ? 45 : (-static_cast<int32_t>(k) * 90);
                    } else if (k > 0) {
                        score += (d <= prevD) ? 25 : (-(d - prevD) * 18);
                    }
                    prevD = d;
                }
            }
        }
        return score - static_cast<int32_t>(st.depth) * 2;
    };

    ModNode root{};
    for (uint8_t f = 0; f < foundCount; ++f) {
        root.foundSizes[f] = static_cast<uint8_t>(piles[foundIdxs[f]].cards.size());
    }
    for (uint8_t t = 0; t < tabCount; ++t) {
        uint8_t sz = static_cast<uint8_t>(std::min<size_t>(piles[tabIdxs[t]].cards.size(), 26u));
        root.tabSizes[t] = sz;
        for (uint8_t k = 0; k < sz; ++k) {
            root.tabCards[t][k] = static_cast<uint8_t>(piles[tabIdxs[t]].cards[k].rank);
        }
    }
    root.stockRem = initialStockRem;
    if (wasteIdx != 255 && !piles[wasteIdx].cards.empty()) {
        root.drawCard = static_cast<uint8_t>(piles[wasteIdx].cards.back().rank);
    }

    auto isWin = [&](const ModNode& st) noexcept -> bool {
        uint16_t placed = 0;
        for (uint8_t f = 0; f < foundCount; ++f) placed += st.foundSizes[f];
        return placed >= totalCards;
    };

    if (isWin(root)) {
        result.solved = true;
        return result;
    }

    root.score = evalModNode(root);
    std::vector<ModNode> nodes;
    nodes.reserve(std::min<size_t>(maxStates + 512u, 65536u));
    auto cmp = [&nodes](uint32_t a, uint32_t b) noexcept {
        return nodes[a].score < nodes[b].score;
    };
    std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> open(cmp);
    FlatHashSet64 visited;
    visited.reserve(std::min<size_t>(maxStates * 2u, 131072u));

    visited.insert(hashModNode(root));
    nodes.push_back(root);
    open.push(0);

    uint32_t explored = 0;
    uint32_t bestPartialId = 0;
    int32_t bestPartialScore = -2147483647;

    auto pushChild = [&](ModNode& child) -> bool {
        if (isWin(child)) {
            uint32_t winId = static_cast<uint32_t>(nodes.size());
            nodes.push_back(child);
            std::vector<SolverMove> path;
            uint32_t trace = winId;
            while (trace != 0) {
                path.push_back(nodes[trace].move);
                trace = nodes[trace].parentId;
            }
            std::reverse(path.begin(), path.end());
            populateScriptReplayNotations(initialBoard, path);
            result.moves = std::move(path);
            result.solved = true;
            result.statesExplored = explored;
            auto end = std::chrono::high_resolution_clock::now();
            result.solveTimeMs = std::chrono::duration<float, std::milli>(end - startTime).count();
            return true;
        }
        uint64_t h = hashModNode(child);
        if (!visited.insert(h).second) return false;
        child.score = evalModNode(child);
        uint32_t cid = static_cast<uint32_t>(nodes.size());
        if (child.depth >= 2u && child.score > bestPartialScore) {
            bestPartialScore = child.score;
            bestPartialId = cid;
        }
        nodes.push_back(child);
        open.push(cid);
        return false;
    };

    while (!open.empty()) {
        if ((explored & 63u) == 0) {
            if (cancelSignal && cancelSignal->load(std::memory_order_relaxed)) {
                result.cancelled = true;
                break;
            }
            auto now = std::chrono::high_resolution_clock::now();
            float elapsed = std::chrono::duration<float, std::milli>(now - startTime).count();
            if (elapsed >= timeoutMs || nodes.size() >= maxStates) {
                result.timedOut = true;
                break;
            }
        }

        const uint32_t curId = open.top();
        open.pop();
        ++explored;

        const ModNode cur = nodes[curId];
        if (cur.depth >= 260u) continue;

        // 1. Tableau top -> Foundation
        bool anyTabToFound = false;
        for (uint8_t t = 0; t < tabCount; ++t) {
            if (cur.tabSizes[t] == 0) continue;
            const uint8_t topR = cur.tabCards[t][cur.tabSizes[t] - 1];
            for (uint8_t f = 0; f < foundCount; ++f) {
                if (modNextRank(f, cur.foundSizes[f]) != topR) continue;
                ModNode child = cur;
                child.parentId = curId;
                child.depth = static_cast<uint16_t>(cur.depth + 1);
                child.move.action = SolverMove::Action::MoveCards;
                child.move.fromPile = tabIdxs[t];
                child.move.cardIndex = static_cast<uint8_t>(cur.tabSizes[t] - 1);
                child.move.toPile = foundIdxs[f];
                --child.tabSizes[t];
                ++child.foundSizes[f];
                anyTabToFound = true;
                if (pushChild(child)) return result;
            }
        }

        // 2. Draw slot -> Foundation
        bool drawToFound = false;
        if (cur.drawCard != 0) {
            for (uint8_t f = 0; f < foundCount; ++f) {
                if (modNextRank(f, cur.foundSizes[f]) != cur.drawCard) continue;
                ModNode child = cur;
                child.parentId = curId;
                child.depth = static_cast<uint16_t>(cur.depth + 1);
                child.move.action = SolverMove::Action::MoveCards;
                child.move.fromPile = wasteIdx;
                child.move.cardIndex = 0;
                child.move.toPile = foundIdxs[f];
                child.drawCard = 0;
                ++child.foundSizes[f];
                drawToFound = true;
                if (pushChild(child)) return result;
            }

            // 3. Draw slot -> Tableau/Waste pile (skip parking if it can go straight to a Foundation)
            if (!drawToFound) {
                bool seenEmpty = false;
                for (uint8_t t = 0; t < tabCount; ++t) {
                    if (cur.tabSizes[t] >= 26u) continue;
                    if (cur.tabSizes[t] == 0) {
                        if (seenEmpty) continue;
                        seenEmpty = true;
                    }
                    ModNode child = cur;
                    child.parentId = curId;
                    child.depth = static_cast<uint16_t>(cur.depth + 1);
                    child.move.action = SolverMove::Action::MoveCards;
                    child.move.fromPile = wasteIdx;
                    child.move.cardIndex = 0;
                    child.move.toPile = tabIdxs[t];
                    child.tabCards[t][child.tabSizes[t]++] = child.drawCard;
                    child.drawCard = 0;
                    if (pushChild(child)) return result;
                }
            }
        } else if (!anyTabToFound && stockIdx != 255 && cur.stockRem > 0) {
            // 4. Draw next card from Stock when Draw slot is empty
            ModNode child = cur;
            child.parentId = curId;
            child.depth = static_cast<uint16_t>(cur.depth + 1);
            child.move.action = SolverMove::Action::DrawStock;
            child.move.fromPile = stockIdx;
            child.move.cardIndex = 0;
            child.move.toPile = wasteIdx;
            child.drawCard = stockRanks[--child.stockRem];
            if (pushChild(child)) return result;
        }
    }

    result.statesExplored = explored;
    if (!result.solved && !result.cancelled && bestPartialId != 0) {
        std::vector<SolverMove> path;
        uint32_t trace = bestPartialId;
        while (trace != 0) {
            path.push_back(nodes[trace].move);
            trace = nodes[trace].parentId;
        }
        std::reverse(path.begin(), path.end());
        populateScriptReplayNotations(initialBoard, path);
        result.moves = std::move(path);
        result.isPartialDemo = !result.moves.empty();
    }
    auto end = std::chrono::high_resolution_clock::now();
    result.solveTimeMs = std::chrono::duration<float, std::milli>(end - startTime).count();
    return result;
}

SolveResult solveRankFoundationBoard(
    const SolitaireBoard& initialBoard,
    uint32_t maxStates,
    float timeoutMs,
    std::atomic<bool>* cancelSignal
) {
    const auto& fm = initialBoard.activeGameDef().foundationMode;
    if (fm == "hub_and_corners" || fm == "hub_down_corners_up") {
        return solveHubAndCornersBoard(initialBoard, maxStates, timeoutMs, cancelSignal);
    }
    if (fm == "rank_up") {
        return solveRankUpBoard(initialBoard, maxStates, timeoutMs, cancelSignal);
    }
    return solveModularStepsBoard(initialBoard, maxStates, timeoutMs, cancelSignal);
}

bool canUseLayeredSum13Solver(const SolitaireBoard& board) noexcept {
    const auto& def = board.activeGameDef();
    if (def.family != "Pyramid" || def.layout != "grid" || def.mechanic != "clearing" || def.foundations != 1) return false;
    const auto& piles = board.piles();
    if (piles.size() < 6 || piles.size() > 64) return false;
    if (piles[0].type != PileType::Foundation) return false;
    if (piles.back().type != PileType::Stock) return false;
    return true;
}

SolveResult solveLayeredSum13Board(
    const SolitaireBoard& initialBoard,
    uint32_t maxStates,
    float timeoutMs,
    std::atomic<bool>* cancelSignal
) {
    auto startTime = std::chrono::high_resolution_clock::now();
    SolveResult result{};

    const auto& def = initialBoard.activeGameDef();
    const auto& piles = initialBoard.piles();
    const size_t stockIdx = piles.size() - 1;
    const size_t numWaste = (def.id == "apophis") ? 3u : 1u;
    if (stockIdx <= numWaste + 1) return result;
    const size_t wasteStart = stockIdx - numWaste;
    const size_t tabEnd = wasteStart - 1;
    const int maxRedeals = def.maxRedeals;

    // Precompute exact OBB blocking bitmask once for all tableau piles (1..tabEnd)
    std::array<uint64_t, 64> blockingMask{};
    std::array<uint8_t, 64> tabRank{};
    uint64_t initTabMask = 0;
    for (size_t i = 1; i <= tabEnd; ++i) {
        if (piles[i].cards.empty()) continue;
        initTabMask |= (1ULL << i);
        tabRank[i] = static_cast<uint8_t>(piles[i].cards.back().rank);
        for (size_t j = 1; j <= tabEnd; ++j) {
            if (j == i || piles[j].cards.empty()) continue;
            if (ScriptRuleEngine::isCardBlockedByPile(piles, i, 0, j, initialBoard.cardWidth(), initialBoard.cardHeight())) {
                blockingMask[i] |= (1ULL << j);
            }
        }
    }

    if (initTabMask == 0) {
        result.solved = true;
        return result;
    }

    struct Sum13State {
        uint64_t tabMask{0};
        uint8_t stockLen{0};
        uint8_t stock[32]{};
        uint8_t wasteLen[3]{};
        uint8_t waste[3][32]{};
        uint8_t redeals{0};
    };

    auto hashState = [&](const Sum13State& s) noexcept -> uint64_t {
        uint64_t h = 14695981039346656037ULL;
        auto mix = [&](uint64_t v) noexcept { h ^= v; h *= 1099511628211ULL; };
        mix(s.tabMask);
        mix(s.redeals);
        mix(s.stockLen);
        for (uint8_t i = 0; i < s.stockLen; ++i) mix(s.stock[i]);
        for (size_t w = 0; w < numWaste; ++w) {
            mix(0xF0u + w);
            mix(s.wasteLen[w]);
            for (uint8_t i = 0; i < s.wasteLen[w]; ++i) mix(s.waste[w][i]);
        }
        return h;
    };

    auto scoreState = [&](const Sum13State& s, uint32_t depth) noexcept -> int32_t {
        int32_t rem = 0;
        int32_t openCnt = 0;
        for (size_t i = 1; i <= tabEnd; ++i) {
            if (s.tabMask & (1ULL << i)) {
                ++rem;
                if ((s.tabMask & blockingMask[i]) == 0) ++openCnt;
            }
        }
        const int32_t cleared = static_cast<int32_t>(tabEnd) - rem;
        return cleared * 160 + openCnt * 14 - static_cast<int32_t>(s.redeals) * 35 - static_cast<int32_t>(depth) * 2;
    };

    Sum13State rootState{};
    rootState.tabMask = initTabMask;
    rootState.redeals = static_cast<uint8_t>(std::clamp(initialBoard.blackboard().getInt("REDEALS", 0), 0, 255));
    for (const auto& c : piles[stockIdx].cards) {
        if (rootState.stockLen < 32) rootState.stock[rootState.stockLen++] = static_cast<uint8_t>(c.rank);
    }
    for (size_t w = 0; w < numWaste; ++w) {
        for (const auto& c : piles[wasteStart + w].cards) {
            if (rootState.wasteLen[w] < 32) rootState.waste[w][rootState.wasteLen[w]++] = static_cast<uint8_t>(c.rank);
        }
    }

    struct Node {
        Sum13State state;
        SolverMove move;
        uint32_t parentId{0};
        uint32_t depth{0};
        int32_t score{0};
    };

    const uint32_t cappedMax = std::clamp(maxStates, 1024u, 65536u);
    std::vector<Node> nodes;
    nodes.reserve(std::min<size_t>(cappedMax, 16384u));
    nodes.push_back({rootState, SolverMove{}, 0, 0, scoreState(rootState, 0)});

    auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
    std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> open(cmp);
    open.push(0);

    FlatHashSet64 visited;
    visited.reserve(std::min<size_t>(cappedMax, 16384u));
    visited.insert(hashState(rootState));

    uint32_t bestPartialId = 0;
    int32_t bestPartialScore = std::numeric_limits<int32_t>::min();

    while (!open.empty()) {
        if ((result.statesExplored & 127u) == 0u) {
            if (cancelSignal && cancelSignal->load(std::memory_order_relaxed)) {
                result.cancelled = true;
                break;
            }
            auto now = std::chrono::high_resolution_clock::now();
            if (std::chrono::duration<float, std::milli>(now - startTime).count() >= timeoutMs) {
                result.timedOut = true;
                break;
            }
        }
        if (nodes.size() >= cappedMax) {
            result.timedOut = true;
            break;
        }

        const uint32_t curId = open.top();
        open.pop();
        ++result.statesExplored;

        const Sum13State cur = nodes[curId].state;
        const uint32_t curDepth = nodes[curId].depth;
        if (curDepth >= 200u) continue;

        auto pushChild = [&](const Sum13State& next, const SolverMove& mv) -> bool {
            if (next.tabMask == 0) {
                std::vector<SolverMove> path;
                path.push_back(mv);
                uint32_t trace = curId;
                while (trace != 0) {
                    path.push_back(nodes[trace].move);
                    trace = nodes[trace].parentId;
                }
                std::reverse(path.begin(), path.end());
                result.moves = std::move(path);
                result.solved = true;
                return true;
            }
            uint64_t h = hashState(next);
            if (!visited.insert(h).second) return false;
            const uint32_t id = static_cast<uint32_t>(nodes.size());
            const int32_t sc = scoreState(next, curDepth + 1);
            nodes.push_back({next, mv, curId, curDepth + 1, sc});
            if (curDepth + 1 >= 2u && sc > bestPartialScore) {
                bestPartialScore = sc;
                bestPartialId = id;
            }
            open.push(id);
            return false;
        };

        // Collect currently unblocked tableau piles
        uint8_t openTabs[64];
        size_t openTabCount = 0;
        for (size_t i = 1; i <= tabEnd; ++i) {
            if ((cur.tabMask & (1ULL << i)) && (cur.tabMask & blockingMask[i]) == 0) {
                openTabs[openTabCount++] = static_cast<uint8_t>(i);
            }
        }

        // 1. Dominating move: clear any exposed Tableau King immediately
        bool tookKing = false;
        for (size_t k = 0; k < openTabCount; ++k) {
            const uint8_t p = openTabs[k];
            if (tabRank[p] == 13) {
                Sum13State nxt = cur;
                nxt.tabMask &= ~(1ULL << p);
                SolverMove mv{};
                mv.action = SolverMove::Action::ClickCard;
                mv.fromPile = p;
                mv.cardIndex = 0;
                mv.toPile = p;
                if (pushChild(nxt, mv)) {
                    result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                    return result;
                }
                tookKing = true;
                break;
            }
        }
        if (tookKing) continue;

        // 2. Exposed Tableau + Tableau pairs summing to 13
        for (size_t a = 0; a < openTabCount; ++a) {
            const uint8_t pa = openTabs[a];
            for (size_t b = a + 1; b < openTabCount; ++b) {
                const uint8_t pb = openTabs[b];
                if (tabRank[pa] + tabRank[pb] == 13) {
                    Sum13State nxt = cur;
                    nxt.tabMask &= ~((1ULL << pa) | (1ULL << pb));
                    SolverMove mv{};
                    mv.action = SolverMove::Action::MoveCards;
                    mv.fromPile = pa;
                    mv.cardIndex = 0;
                    mv.toPile = pb;
                    if (pushChild(nxt, mv)) {
                        result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                        return result;
                    }
                }
            }
        }

        // 3. Exposed Tableau + Waste top pairs summing to 13
        for (size_t w = 0; w < numWaste; ++w) {
            if (cur.wasteLen[w] == 0) continue;
            const uint8_t wRank = cur.waste[w][cur.wasteLen[w] - 1];
            const uint8_t wPile = static_cast<uint8_t>(wasteStart + w);
            if (wRank == 13) {
                Sum13State nxt = cur;
                nxt.wasteLen[w]--;
                SolverMove mv{};
                mv.action = SolverMove::Action::ClickCard;
                mv.fromPile = wPile;
                mv.cardIndex = static_cast<uint8_t>(cur.wasteLen[w] - 1);
                mv.toPile = wPile;
                if (pushChild(nxt, mv)) {
                    result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                    return result;
                }
            }
            for (size_t a = 0; a < openTabCount; ++a) {
                const uint8_t pa = openTabs[a];
                if (tabRank[pa] + wRank == 13) {
                    Sum13State nxt = cur;
                    nxt.tabMask &= ~(1ULL << pa);
                    nxt.wasteLen[w]--;
                    SolverMove mv{};
                    mv.action = SolverMove::Action::MoveCards;
                    mv.fromPile = pa;
                    mv.cardIndex = 0;
                    mv.toPile = wPile;
                    if (pushChild(nxt, mv)) {
                        result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                        return result;
                    }
                }
            }
        }

        // 4. Waste + Waste pairs (for 3-waste Apophis)
        for (size_t w1 = 0; w1 < numWaste; ++w1) {
            if (cur.wasteLen[w1] == 0) continue;
            const uint8_t r1 = cur.waste[w1][cur.wasteLen[w1] - 1];
            for (size_t w2 = w1 + 1; w2 < numWaste; ++w2) {
                if (cur.wasteLen[w2] == 0) continue;
                if (r1 + cur.waste[w2][cur.wasteLen[w2] - 1] == 13) {
                    Sum13State nxt = cur;
                    nxt.wasteLen[w1]--;
                    nxt.wasteLen[w2]--;
                    SolverMove mv{};
                    mv.action = SolverMove::Action::MoveCards;
                    mv.fromPile = static_cast<uint8_t>(wasteStart + w1);
                    mv.cardIndex = static_cast<uint8_t>(cur.wasteLen[w1] - 1);
                    mv.toPile = static_cast<uint8_t>(wasteStart + w2);
                    if (pushChild(nxt, mv)) {
                        result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                        return result;
                    }
                }
            }
        }

        // 5. Stock draw or redeal
        if (cur.stockLen > 0) {
            Sum13State nxt = cur;
            for (size_t w = 0; w < numWaste && nxt.stockLen > 0; ++w) {
                const uint8_t c = nxt.stock[--nxt.stockLen];
                if (nxt.wasteLen[w] < 32) nxt.waste[w][nxt.wasteLen[w]++] = c;
            }
            SolverMove mv{};
            mv.action = SolverMove::Action::DrawStock;
            if (pushChild(nxt, mv)) {
                result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                return result;
            }
        } else if (maxRedeals < 0 || static_cast<int>(cur.redeals) < maxRedeals) {
            bool hasWaste = false;
            for (size_t w = 0; w < numWaste; ++w) if (cur.wasteLen[w] > 0) hasWaste = true;
            if (hasWaste) {
                Sum13State nxt = cur;
                for (int w = static_cast<int>(numWaste) - 1; w >= 0; --w) {
                    while (nxt.wasteLen[w] > 0 && nxt.stockLen < 32) {
                        nxt.stock[nxt.stockLen++] = nxt.waste[w][--nxt.wasteLen[w]];
                    }
                }
                nxt.redeals++;
                SolverMove mv{};
                mv.action = SolverMove::Action::DrawStock;
                if (pushChild(nxt, mv)) {
                    result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                    return result;
                }
            }
        }
    }

    if (!result.solved && !result.cancelled && bestPartialId != 0) {
        std::vector<SolverMove> path;
        uint32_t trace = bestPartialId;
        while (trace != 0) {
            path.push_back(nodes[trace].move);
            trace = nodes[trace].parentId;
        }
        std::reverse(path.begin(), path.end());
        result.moves = std::move(path);
        result.isPartialDemo = !result.moves.empty();
    }
    result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
    return result;
}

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

void verifySolutionOnBoard(const SolitaireBoard& initialBoard, SolveResult& result, const std::atomic<bool>* cancelSignal = nullptr) {
    if (!result.solved || result.moves.empty()) return;

    // Skip verification if the path uses internal ReplayTransaction steps (already captured from real board)
    for (const auto& step : result.moves) {
        if (step.action == SolverMove::Action::ReplayTransaction) return;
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
            result.solved = false;
            result.moves.clear();
            return;
        }
        const auto& step = result.moves[i];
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
            logSolverVerifyFailure(initialBoard, i, result.moves.size(), &step, "move_rejected");
            result.solved = false;
            result.moves.clear();
            return;
        }
    }

    if (!verifyBoard.isVictory() && verifyBoard.gameStatus() != GameStatus::Victory) {
        logSolverVerifyFailure(initialBoard, result.moves.size(), result.moves.size(), nullptr, "not_victory");
        result.solved = false;
        result.moves.clear();
    }
}

} // namespace

// ============================================================================
// SolitaireSolver Public Implementation
// ============================================================================

namespace {

// ============================================================================
// Dedicated Fast Native Solvers for Deep 2-Deck Games
// ============================================================================

inline uint8_t pack2dCard(const Card& c) noexcept {
    return static_cast<uint8_t>((static_cast<uint8_t>(c.suit) << 4) | static_cast<uint8_t>(c.rank));
}
inline uint8_t c2dSuit(uint8_t c) noexcept { return c >> 4; }
inline uint8_t c2dRank(uint8_t c) noexcept { return c & 0x0F; }
inline uint64_t fnvMix(uint64_t h, uint64_t v) noexcept {
    h ^= v;
    return h * 1099511628211ULL;
}

SolveResult solveCrazyQuiltBoard(
    const SolitaireBoard& initialBoard,
    uint32_t maxStates,
    float timeoutMs,
    std::atomic<bool>* cancelSignal
) {
    auto t0 = std::chrono::high_resolution_clock::now();
    SolveResult res{};
    const auto& piles = initialBoard.piles();
    if (piles.size() < 74) return res;
    const uint8_t maxRedeals = (initialBoard.activeGameDef().maxRedeals > 0)
        ? static_cast<uint8_t>(initialBoard.activeGameDef().maxRedeals) : 0;

    uint8_t qCard[64]{};
    struct State {
        uint8_t fTop[8]{};
        uint64_t present = 0;
        uint8_t waste[96]{};
        uint8_t stock[96]{};
        uint8_t wLen = 0, sLen = 0, fCnt = 0, redeals = 0;
    };
    State init{};
    for (int f = 0; f < 8; ++f) {
        init.fCnt += static_cast<uint8_t>(piles[f].cards.size());
        if (!piles[f].cards.empty()) init.fTop[f] = pack2dCard(piles[f].cards.back());
    }
    for (int i = 0; i < 64; ++i) {
        if (!piles[8 + i].cards.empty()) {
            qCard[i] = pack2dCard(piles[8 + i].cards.back());
            init.present |= (1ULL << i);
        }
    }
    for (const auto& c : piles[72].cards) if (init.wLen < 96) init.waste[init.wLen++] = pack2dCard(c);
    for (const auto& c : piles[73].cards) if (init.sLen < 96) init.stock[init.sLen++] = pack2dCard(c);

    auto isFree = [](uint64_t pres, int idx) noexcept -> bool {
        if (!(pres & (1ULL << idx))) return false;
        int r = idx >> 3, c = idx & 7;
        if (((r + c) & 1) == 0)
            return r == 0 || r == 7 || !(pres & (1ULL << (idx - 8))) || !(pres & (1ULL << (idx + 8)));
        return c == 0 || c == 7 || !(pres & (1ULL << (idx - 1))) || !(pres & (1ULL << (idx + 1)));
    };
    auto fndTarget = [](const State& s, uint8_t card) noexcept -> int {
        uint8_t su = c2dSuit(card), rk = c2dRank(card);
        for (int f = 0; f < 4; ++f)
            if (s.fTop[f] && c2dSuit(s.fTop[f]) == su && rk == c2dRank(s.fTop[f]) + 1) return f;
        for (int f = 4; f < 8; ++f)
            if (s.fTop[f] && c2dSuit(s.fTop[f]) == su && rk == c2dRank(s.fTop[f]) - 1) return f;
        return -1;
    };
    auto hashState = [](const State& s) noexcept -> uint64_t {
        uint64_t h = 1469598103934665603ULL;
        h = fnvMix(h, s.present);
        for (int f = 0; f < 8; ++f) h = fnvMix(h, s.fTop[f]);
        h = fnvMix(h, (uint64_t(s.wLen) << 16) | (uint64_t(s.sLen) << 8) | s.redeals);
        for (int i = 0; i < s.wLen; ++i) h = fnvMix(h, s.waste[i]);
        return h;
    };

    struct Node { State st; uint32_t parent; SolverMove mv; int score; };
    std::vector<Node> nodes;
    nodes.reserve(std::min<uint32_t>(maxStates, 65536));
    nodes.push_back({init, 0, {}, init.fCnt * 1000});
    auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
    std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp);
    pq.push(0);
    std::unordered_set<uint64_t> visited;
    visited.reserve(std::min<uint32_t>(maxStates, 65536));
    visited.insert(hashState(init));

    auto push = [&](uint32_t pid, const State& ns, const SolverMove& mv) -> bool {
        uint64_t h = hashState(ns);
        if (!visited.insert(h).second) return false;
        uint32_t id = static_cast<uint32_t>(nodes.size());
        uint64_t rem = ns.present;
        int qLeft = 0;
        while (rem) { rem &= (rem - 1); ++qLeft; }
        int sc = ns.fCnt * 2000 + (64 - qLeft) * 120 + ns.redeals * 80 - ns.sLen;
        nodes.push_back({ns, pid, mv, sc});
        if (ns.fCnt == 104) {
            uint32_t cur = id;
            while (cur != 0) { res.moves.push_back(nodes[cur].mv); cur = nodes[cur].parent; }
            std::reverse(res.moves.begin(), res.moves.end());
            res.solved = true;
            return true;
        }
        pq.push(id);
        return false;
    };

    uint32_t expanded = 0;
    while (!pq.empty() && expanded < maxStates) {
        if ((expanded & 1023) == 0) {
            if (cancelSignal && cancelSignal->load(std::memory_order_relaxed)) break;
            float ms = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - t0).count();
            if (ms > timeoutMs) break;
        }
        uint32_t uid = pq.top(); pq.pop();
        ++expanded;
        const State cur = nodes[uid].st;

        bool forced = false;
        if (cur.wLen > 0) {
            int ft = fndTarget(cur, cur.waste[cur.wLen - 1]);
            if (ft >= 0) {
                State ns = cur; ns.fTop[ft] = ns.waste[--ns.wLen]; ++ns.fCnt;
                SolverMove mv{SolverMove::Action::MoveCards, 72, static_cast<uint8_t>(cur.wLen - 1), static_cast<uint8_t>(ft)};
                if (push(uid, ns, mv)) break;
                forced = true;
            }
        }
        if (!forced) {
            for (int i = 0; i < 64; ++i) {
                if (!isFree(cur.present, i)) continue;
                int ft = fndTarget(cur, qCard[i]);
                if (ft >= 0) {
                    State ns = cur; ns.present &= ~(1ULL << i); ns.fTop[ft] = qCard[i]; ++ns.fCnt;
                    SolverMove mv{SolverMove::Action::MoveCards, static_cast<uint8_t>(8 + i), 0, static_cast<uint8_t>(ft)};
                    if (push(uid, ns, mv)) goto done_cq;
                    forced = true;
                    break;
                }
            }
        }
        if (forced) continue;

        if (cur.wLen > 0) {
            uint8_t wc = cur.waste[cur.wLen - 1];
            uint8_t ws = c2dSuit(wc), wr = c2dRank(wc);
            for (int i = 0; i < 64; ++i) {
                if (!isFree(cur.present, i)) continue;
                uint8_t qc = qCard[i];
                if (c2dSuit(qc) == ws && (c2dRank(qc) == wr + 1 || c2dRank(qc) + 1 == wr)) {
                    State ns = cur; ns.present &= ~(1ULL << i); ns.waste[ns.wLen++] = qc;
                    SolverMove mv{SolverMove::Action::MoveCards, static_cast<uint8_t>(8 + i), 0, 72};
                    if (push(uid, ns, mv)) goto done_cq;
                }
            }
        }
        if (cur.sLen > 0) {
            State ns = cur; ns.waste[ns.wLen++] = ns.stock[--ns.sLen];
            SolverMove mv{SolverMove::Action::DrawStock};
            if (push(uid, ns, mv)) break;
        } else if (cur.wLen > 0 && cur.redeals < maxRedeals) {
            State ns = cur;
            while (ns.wLen > 0) ns.stock[ns.sLen++] = ns.waste[--ns.wLen];
            ++ns.redeals;
            SolverMove mv{SolverMove::Action::DrawStock};
            if (push(uid, ns, mv)) break;
        }
    }
done_cq:
    res.statesExplored = expanded;
    res.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - t0).count();
    return res;
}

SolveResult solveImaginaryThirteenBoard(
    const SolitaireBoard& initialBoard,
    uint32_t maxStates,
    float timeoutMs,
    std::atomic<bool>* cancelSignal
) {
    auto t0 = std::chrono::high_resolution_clock::now();
    SolveResult res{};
    const auto& piles = initialBoard.piles();
    if (piles.size() < 18) return res;
    static constexpr uint8_t kInv[9] = {0, 1, 7, 9, 10, 8, 11, 2, 5};

    struct State {
        uint8_t fTop[8]{}, fLen[8]{};
        uint8_t w[8][40]{}, wLen[8]{};
        uint8_t active = 0, sLen = 0, fCnt = 0;
        uint8_t stock[96]{};
    };
    State init{};
    for (int f = 0; f < 8; ++f) {
        init.fLen[f] = static_cast<uint8_t>(piles[f].cards.size());
        init.fCnt += init.fLen[f];
        if (!piles[f].cards.empty()) init.fTop[f] = static_cast<uint8_t>(piles[f].cards.back().rank);
    }
    for (int k = 0; k < 8; ++k)
        for (const auto& c : piles[8 + k].cards) if (init.wLen[k] < 40) init.w[k][init.wLen[k]++] = static_cast<uint8_t>(c.rank);
    if (!piles[16].cards.empty()) init.active = static_cast<uint8_t>(piles[16].cards.back().rank);
    for (const auto& c : piles[17].cards) if (init.sLen < 96) init.stock[init.sLen++] = static_cast<uint8_t>(c.rank);

    auto nextR = [](const State& s, int f) noexcept -> uint8_t {
        if (s.fLen[f] >= 13 || s.fLen[f] == 0) return 0;
        return static_cast<uint8_t>(((s.fTop[f] - 1 + (f + 1)) % 13) + 1);
    };
    auto fndTarget = [&](const State& s, uint8_t rk) noexcept -> int {
        for (int f = 0; f < 8; ++f) if (nextR(s, f) == rk) return f;
        return -1;
    };
    auto minDist = [](const State& s, uint8_t rk) noexcept -> int {
        if (rk == 13) return 12;
        int best = 12;
        for (int f = 0; f < 8; ++f) {
            if (s.fLen[f] > 0 && s.fLen[f] < 13) {
                int d = ((rk - s.fTop[f] + 13) * kInv[f + 1]) % 13;
                if (d == 0) d = 13;
                if (d <= 13 - s.fLen[f] && d < best) best = d;
            }
        }
        return best;
    };
    auto scoreOf = [&](const State& s) noexcept -> int {
        int emptyW = 0, pen = 0;
        for (int k = 0; k < 8; ++k) {
            if (s.wLen[k] == 0) { ++emptyW; continue; }
            for (int i = 0; i + 1 < s.wLen[k]; ++i) {
                int d0 = minDist(s, s.w[k][i]), d1 = minDist(s, s.w[k][i + 1]);
                if (d0 < d1) pen += (d1 - d0) + 1;
            }
        }
        return s.fCnt * 5000 - pen * 80 + emptyW * 200 - s.sLen;
    };
    auto hashState = [](const State& s) noexcept -> uint64_t {
        uint64_t h = 1469598103934665603ULL;
        for (int f = 0; f < 8; ++f) h = fnvMix(h, (uint64_t(s.fLen[f]) << 4) | s.fTop[f]);
        h = fnvMix(h, (uint64_t(s.active) << 8) | s.sLen);
        for (int k = 0; k < 8; ++k) {
            h = fnvMix(h, 0xFF00ULL | s.wLen[k]);
            for (int i = 0; i < s.wLen[k]; ++i) h = fnvMix(h, s.w[k][i]);
        }
        return h;
    };

    struct Node { State st; uint32_t parent; SolverMove mv; int score; };
    std::vector<Node> nodes;
    nodes.reserve(std::min<uint32_t>(maxStates, 65536));
    nodes.push_back({init, 0, {}, scoreOf(init)});
    auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
    std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp);
    pq.push(0);
    std::unordered_set<uint64_t> visited;
    visited.reserve(std::min<uint32_t>(maxStates, 65536));
    visited.insert(hashState(init));

    auto push = [&](uint32_t pid, const State& ns, const SolverMove& mv) -> bool {
        if (!visited.insert(hashState(ns)).second) return false;
        uint32_t id = static_cast<uint32_t>(nodes.size());
        nodes.push_back({ns, pid, mv, scoreOf(ns)});
        if (ns.fCnt == 104) {
            uint32_t cur = id;
            while (cur != 0) { res.moves.push_back(nodes[cur].mv); cur = nodes[cur].parent; }
            std::reverse(res.moves.begin(), res.moves.end());
            res.solved = true;
            return true;
        }
        pq.push(id);
        return false;
    };

    uint32_t expanded = 0;
    while (!pq.empty() && expanded < maxStates) {
        if ((expanded & 1023) == 0) {
            if (cancelSignal && cancelSignal->load(std::memory_order_relaxed)) break;
            float ms = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - t0).count();
            if (ms > timeoutMs) break;
        }
        uint32_t uid = pq.top(); pq.pop();
        ++expanded;
        const State cur = nodes[uid].st;

        bool forced = false;
        if (cur.active > 0) {
            int ft = fndTarget(cur, cur.active);
            if (ft >= 0) {
                State ns = cur; ns.fTop[ft] = ns.active; ++ns.fLen[ft]; ++ns.fCnt; ns.active = 0;
                if (push(uid, ns, {SolverMove::Action::MoveCards, 16, 0, static_cast<uint8_t>(ft)})) break;
                forced = true;
            }
        }
        if (!forced) {
            for (int k = 0; k < 8; ++k) {
                if (cur.wLen[k] == 0) continue;
                uint8_t rk = cur.w[k][cur.wLen[k] - 1];
                int ft = fndTarget(cur, rk);
                if (ft >= 0) {
                    State ns = cur; ns.fTop[ft] = rk; ++ns.fLen[ft]; ++ns.fCnt; --ns.wLen[k];
                    if (push(uid, ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(8 + k), static_cast<uint8_t>(cur.wLen[k] - 1), static_cast<uint8_t>(ft)})) goto done_i13;
                    forced = true;
                    break;
                }
            }
        }
        if (forced) continue;

        if (cur.active == 0) {
            if (cur.sLen > 0) {
                State ns = cur; ns.active = ns.stock[--ns.sLen];
                if (push(uid, ns, {SolverMove::Action::DrawStock})) break;
            }
        } else {
            bool seenEmpty = false;
            for (int k = 0; k < 8; ++k) {
                if (cur.wLen[k] >= 40) continue;
                if (cur.wLen[k] == 0) { if (seenEmpty) continue; seenEmpty = true; }
                State ns = cur; ns.w[k][ns.wLen[k]++] = ns.active; ns.active = 0;
                if (push(uid, ns, {SolverMove::Action::MoveCards, 16, 0, static_cast<uint8_t>(8 + k)})) goto done_i13;
            }
        }
    }
done_i13:
    res.statesExplored = expanded;
    res.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - t0).count();
    return res;
}

SolveResult solveStHelenaBoard(
    const SolitaireBoard& initialBoard,
    uint32_t maxStates,
    float timeoutMs,
    std::atomic<bool>* cancelSignal
) {
    auto t0 = std::chrono::high_resolution_clock::now();
    SolveResult res{};
    const auto& piles = initialBoard.piles();
    if (piles.size() < 21) return res;

    const std::string& gid = initialBoard.activeGameDef().id;
    const bool isBoxKite = (gid == "box_kite");
    const bool isSuitMatch = (gid == "louis" || gid == "capricieuse");
    const bool hasFirstRestrict = (gid == "st_helena" || gid == "louis");

    struct State {
        uint8_t fTop[8]{}, fCnt = 0, redealsLeft = 2;
        uint8_t tab[12][32]{}, tLen[12]{};
    };
    State init{};
    init.redealsLeft = isBoxKite ? 0 : 2;
    for (int f = 0; f < 8; ++f) {
        init.fCnt += static_cast<uint8_t>(piles[f].cards.size());
        if (!piles[f].cards.empty()) init.fTop[f] = pack2dCard(piles[f].cards.back());
    }
    for (int k = 0; k < 12; ++k)
        for (const auto& c : piles[8 + k].cards) if (init.tLen[k] < 32) init.tab[k][init.tLen[k]++] = pack2dCard(c);

    auto fndTarget = [hasFirstRestrict](const State& s, int fromK, uint8_t card) noexcept -> int {
        uint8_t su = c2dSuit(card), rk = c2dRank(card);
        bool first = hasFirstRestrict && (s.redealsLeft == 2);
        if (!(first && fromK >= 8)) {
            for (int f = 0; f < 4; ++f)
                if (s.fTop[f] && c2dSuit(s.fTop[f]) == su && rk + 1 == c2dRank(s.fTop[f])) return f;
        }
        if (!(first && fromK <= 3)) {
            for (int f = 4; f < 8; ++f)
                if (s.fTop[f] && c2dSuit(s.fTop[f]) == su && rk == c2dRank(s.fTop[f]) + 1) return f;
        }
        return -1;
    };
    auto scoreOf = [](const State& s) noexcept -> int {
        int emp = 0, adj = 0;
        for (int k = 0; k < 12; ++k) {
            if (s.tLen[k] == 0) { ++emp; continue; }
            if (s.tLen[k] > 1) {
                uint8_t a = s.tab[k][s.tLen[k] - 2], b = s.tab[k][s.tLen[k] - 1];
                if (c2dRank(a) + 1 == c2dRank(b) || c2dRank(b) + 1 == c2dRank(a))
                    adj += (c2dSuit(a) == c2dSuit(b)) ? 4 : 1;
            }
        }
        return s.fCnt * 5000 + emp * 180 + adj * 25 + s.redealsLeft * 30;
    };
    auto hashState = [](const State& s) noexcept -> uint64_t {
        uint64_t h = 1469598103934665603ULL;
        h = fnvMix(h, (uint64_t(s.fCnt) << 4) | s.redealsLeft);
        for (int f = 0; f < 8; ++f) h = fnvMix(h, s.fTop[f]);
        for (int k = 0; k < 12; ++k) {
            h = fnvMix(h, 0xFF00ULL | s.tLen[k]);
            for (int i = 0; i < s.tLen[k]; ++i) h = fnvMix(h, s.tab[k][i]);
        }
        return h;
    };

    struct Node { State st; uint32_t parent; SolverMove mv; int score; };
    std::vector<Node> nodes;
    nodes.reserve(std::min<uint32_t>(maxStates, 65536));
    nodes.push_back({init, 0, {}, scoreOf(init)});
    auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
    std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp);
    pq.push(0);
    std::unordered_set<uint64_t> visited;
    visited.reserve(std::min<uint32_t>(maxStates, 65536));
    visited.insert(hashState(init));

    auto push = [&](uint32_t pid, const State& ns, const SolverMove& mv) -> bool {
        if (!visited.insert(hashState(ns)).second) return false;
        uint32_t id = static_cast<uint32_t>(nodes.size());
        nodes.push_back({ns, pid, mv, scoreOf(ns)});
        if (ns.fCnt == 104) {
            uint32_t cur = id;
            while (cur != 0) { res.moves.push_back(nodes[cur].mv); cur = nodes[cur].parent; }
            std::reverse(res.moves.begin(), res.moves.end());
            res.solved = true;
            return true;
        }
        pq.push(id);
        return false;
    };

    uint32_t expanded = 0;
    while (!pq.empty() && expanded < maxStates) {
        if ((expanded & 1023) == 0) {
            if (cancelSignal && cancelSignal->load(std::memory_order_relaxed)) break;
            float ms = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - t0).count();
            if (ms > timeoutMs) break;
        }
        uint32_t uid = pq.top(); pq.pop();
        ++expanded;
        const State cur = nodes[uid].st;

        bool forced = false;
        for (int k = 0; k < 12; ++k) {
            if (cur.tLen[k] == 0) continue;
            uint8_t c = cur.tab[k][cur.tLen[k] - 1];
            int ft = fndTarget(cur, k, c);
            if (ft >= 0) {
                State ns = cur; ns.fTop[ft] = c; ++ns.fCnt; --ns.tLen[k];
                if (push(uid, ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(8 + k), static_cast<uint8_t>(cur.tLen[k] - 1), static_cast<uint8_t>(ft)})) goto done_sth;
                forced = true;
                break;
            }
        }
        if (forced) continue;

        for (int i = 0; i < 12; ++i) {
            if (cur.tLen[i] == 0) continue;
            uint8_t ci = cur.tab[i][cur.tLen[i] - 1];
            uint8_t ri = c2dRank(ci);
            bool seenEmp = false;
            for (int j = 0; j < 12; ++j) {
                if (i == j || cur.tLen[j] >= 32) continue;
                if (cur.tLen[j] == 0) {
                    if (cur.tLen[i] == 1) continue;
                    if (cur.redealsLeft < 2 && seenEmp) continue;
                    seenEmp = true;
                    State ns = cur; ns.tab[j][ns.tLen[j]++] = ci; --ns.tLen[i];
                    if (push(uid, ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(8 + i), static_cast<uint8_t>(cur.tLen[i] - 1), static_cast<uint8_t>(8 + j)})) goto done_sth;
                } else {
                    uint8_t cj = cur.tab[j][cur.tLen[j] - 1];
                    uint8_t rj = c2dRank(cj);
                    if (isSuitMatch && c2dSuit(ci) != c2dSuit(cj)) continue;
                    bool adj = (ri == rj + 1 || ri + 1 == rj) || (isBoxKite && ((ri == 1 && rj == 13) || (ri == 13 && rj == 1)));
                    if (adj) {
                        State ns = cur; ns.tab[j][ns.tLen[j]++] = ci; --ns.tLen[i];
                        if (push(uid, ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(8 + i), static_cast<uint8_t>(cur.tLen[i] - 1), static_cast<uint8_t>(8 + j)})) goto done_sth;
                    }
                }
            }
        }
        if (cur.redealsLeft > 0) {
            State ns = cur;
            uint8_t stk[104]{}; int sn = 0;
            for (int k = 11; k >= 0; --k)
                while (ns.tLen[k] > 0) stk[sn++] = ns.tab[k][--ns.tLen[k]];
            if (sn > 0) {
                int z = 0;
                while (sn > 0) {
                    ns.tab[z][ns.tLen[z]++] = stk[--sn];
                    if (++z == 12) z = 0;
                }
                --ns.redealsLeft;
                if (push(uid, ns, {SolverMove::Action::DrawStock})) break;
            }
        }
    }
done_sth:
    res.statesExplored = expanded;
    res.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - t0).count();
    return res;
}

SolveResult solveZodiacBoard(
    const SolitaireBoard& initialBoard,
    uint32_t maxStates,
    float timeoutMs,
    std::atomic<bool>* cancelSignal
) {
    auto t0 = std::chrono::high_resolution_clock::now();
    SolveResult res{};
    const auto& piles = initialBoard.piles();
    if (piles.size() < 42) return res;

    struct State {
        uint8_t fTop[8]{}, fCnt = 0;
        uint8_t zod[24][24]{}, zLen[24]{};
        uint8_t eq[8]{};
        uint8_t waste[72]{}, stock[72]{};
        uint8_t wLen = 0, sLen = 0;
    };
    State init{};
    for (int f = 0; f < 8; ++f) {
        init.fCnt += static_cast<uint8_t>(piles[f].cards.size());
        if (!piles[f].cards.empty()) init.fTop[f] = pack2dCard(piles[f].cards.back());
    }
    for (int z = 0; z < 24; ++z)
        for (const auto& c : piles[8 + z].cards) if (init.zLen[z] < 24) init.zod[z][init.zLen[z]++] = pack2dCard(c);
    for (int e = 0; e < 8; ++e)
        if (!piles[32 + e].cards.empty()) init.eq[e] = pack2dCard(piles[32 + e].cards.back());
    for (const auto& c : piles[40].cards) if (init.wLen < 72) init.waste[init.wLen++] = pack2dCard(c);
    for (const auto& c : piles[41].cards) if (init.sLen < 72) init.stock[init.sLen++] = pack2dCard(c);

    auto fndTarget = [](const State& s, uint8_t card) noexcept -> int {
        uint8_t su = c2dSuit(card), rk = c2dRank(card);
        if (s.fTop[su] == 0) { if (rk == 1) return su; }
        else if (c2dSuit(s.fTop[su]) == su && rk == c2dRank(s.fTop[su]) + 1) return su;
        if (s.fTop[4 + su] == 0) { if (rk == 13) return 4 + su; }
        else if (c2dSuit(s.fTop[4 + su]) == su && rk + 1 == c2dRank(s.fTop[4 + su])) return 4 + su;
        return -1;
    };

    uint32_t rng = 0x9E3779B9u ^ initialBoard.seed();
    if (rng == 0) rng = 1;
    auto nextRng = [&]() noexcept -> uint32_t {
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        return rng;
    };

    std::vector<SolverMove> moves;
    moves.reserve(600);
    uint32_t rollouts = 0;
    const uint32_t maxRollouts = std::max<uint32_t>(5000, maxStates);
    while (rollouts < maxRollouts) {
        if ((rollouts & 127) == 0) {
            if (cancelSignal && cancelSignal->load(std::memory_order_relaxed)) break;
            float ms = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - t0).count();
            if (ms > timeoutMs) break;
        }
        ++rollouts;
        State s = init;
        moves.clear();
        int8_t zdir[24]{}; // 0 = uncommitted, +1 = asc (for dn), -1 = desc (for up)
        uint16_t ascMask[4]{}, descMask[4]{};
        int stuck = 0;
        while ((s.wLen > 0 || s.sLen > 0) && stuck < 2 && moves.size() < 2000) {
            bool prog = false;
            auto tryPlaceZod = [&](uint8_t card) -> int {
                uint8_t su = c2dSuit(card), rk = c2dRank(card);
                uint16_t bit = static_cast<uint16_t>(1u << rk);
                int bestZ = -1, bestSc = -100000;
                int8_t bestDir = 0;
                for (int z = 0; z < 24; ++z) {
                    if (s.zLen[z] == 0 || s.zLen[z] >= 24) continue;
                    uint8_t zc = s.zod[z][s.zLen[z] - 1];
                    if (c2dSuit(zc) != su) continue;
                    uint8_t zr = c2dRank(zc);
                    if (rk != zr + 1 && rk + 1 != zr) continue;
                    int8_t nd = (rk > zr) ? 1 : -1;
                    if (zdir[z] != 0 && zdir[z] != nd) continue;
                    uint16_t mask = (nd == 1) ? ascMask[su] : descMask[su];
                    if (mask & bit) continue;
                    if (zdir[z] == 0 && (mask & static_cast<uint16_t>(1u << zr))) continue;
                    int sc = (zdir[z] != 0 ? 40 : 0) + int(nextRng() & 63);
                    if (sc > bestSc) { bestSc = sc; bestZ = z; bestDir = nd; }
                }
                if (bestZ >= 0) {
                    uint8_t zr = c2dRank(s.zod[bestZ][s.zLen[bestZ] - 1]);
                    if (zdir[bestZ] == 0) {
                        zdir[bestZ] = bestDir;
                        if (bestDir == 1) ascMask[su] |= static_cast<uint16_t>(1u << zr);
                        else descMask[su] |= static_cast<uint16_t>(1u << zr);
                    }
                    if (bestDir == 1) ascMask[su] |= bit;
                    else descMask[su] |= bit;
                }
                return bestZ;
            };

            // Try eq -> zod in randomized start order
            int eOff = int(nextRng() & 7);
            for (int t = 0; t < 8; ++t) {
                int e = (eOff + t) & 7;
                if (!s.eq[e]) continue;
                int z = tryPlaceZod(s.eq[e]);
                if (z >= 0) {
                    s.zod[z][s.zLen[z]++] = s.eq[e]; s.eq[e] = 0;
                    moves.push_back({SolverMove::Action::MoveCards, static_cast<uint8_t>(32 + e), 0, static_cast<uint8_t>(8 + z)});
                    prog = true;
                }
            }
            if (s.wLen > 0) {
                uint8_t wc = s.waste[s.wLen - 1];
                int z = tryPlaceZod(wc);
                if (z >= 0) {
                    s.zod[z][s.zLen[z]++] = wc; --s.wLen;
                    moves.push_back({SolverMove::Action::MoveCards, 40, s.wLen, static_cast<uint8_t>(8 + z)});
                    prog = true;
                } else {
                    for (int e = 0; e < 8; ++e) {
                        if (s.eq[e] == 0) {
                            s.eq[e] = wc; --s.wLen;
                            moves.push_back({SolverMove::Action::MoveCards, 40, s.wLen, static_cast<uint8_t>(32 + e)});
                            prog = true;
                            break;
                        }
                    }
                }
            }
            if (!prog) {
                if (s.sLen > 0) {
                    s.waste[s.wLen++] = s.stock[--s.sLen];
                    moves.push_back({SolverMove::Action::DrawStock});
                } else if (s.wLen > 0) {
                    while (s.wLen > 0) s.stock[s.sLen++] = s.waste[--s.wLen];
                    moves.push_back({SolverMove::Action::DrawStock});
                    ++stuck;
                }
            } else {
                stuck = 0;
            }
        }
        if (s.wLen == 0 && s.sLen == 0) {
            bool moved = true;
            while (moved) {
                moved = false;
                for (int z = 0; z < 24; ++z) {
                    if (s.zLen[z] == 0) continue;
                    uint8_t c = s.zod[z][s.zLen[z] - 1];
                    int ft = fndTarget(s, c);
                    if (ft >= 0) {
                        s.fTop[ft] = c; ++s.fCnt; --s.zLen[z];
                        moves.push_back({SolverMove::Action::MoveCards, static_cast<uint8_t>(8 + z), s.zLen[z], static_cast<uint8_t>(ft)});
                        moved = true;
                    }
                }
                for (int e = 0; e < 8; ++e) {
                    if (!s.eq[e]) continue;
                    int ft = fndTarget(s, s.eq[e]);
                    if (ft >= 0) {
                        s.fTop[ft] = s.eq[e]; ++s.fCnt; s.eq[e] = 0;
                        moves.push_back({SolverMove::Action::MoveCards, static_cast<uint8_t>(32 + e), 0, static_cast<uint8_t>(ft)});
                        moved = true;
                    }
                }
            }
            if (s.fCnt == 104) {
                res.moves = std::move(moves);
                res.solved = true;
                break;
            }
        }
    }
    res.statesExplored = rollouts;
    res.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - t0).count();
    return res;
}

SolveResult solveArchwayBoard(
    const SolitaireBoard& initialBoard,
    uint32_t maxStates,
    float timeoutMs,
    std::atomic<bool>* cancelSignal
) {
    auto t0 = std::chrono::high_resolution_clock::now();
    SolveResult res{};
    const auto& piles = initialBoard.piles();
    if (piles.size() < 25) return res;
    const bool allowArchReturn = (initialBoard.activeGameDef().id == "relaxed_archway");

    struct State {
        uint8_t fLen[8]{}, fSuit[8]{}, fCnt = 0;
        uint8_t tab[4][12]{}, tLen[4]{};
        uint8_t arch[13][8]{}, aLen[13]{};
    };
    State init{};
    for (int f = 0; f < 8; ++f) {
        init.fLen[f] = static_cast<uint8_t>(piles[f].cards.size());
        init.fCnt += init.fLen[f];
        if (!piles[f].cards.empty()) init.fSuit[f] = c2dSuit(pack2dCard(piles[f].cards.back()));
    }
    for (int c = 0; c < 4; ++c)
        for (const auto& card : piles[8 + c].cards) if (init.tLen[c] < 12) init.tab[c][init.tLen[c]++] = pack2dCard(card);
    for (int r = 0; r < 13; ++r)
        for (const auto& card : piles[12 + r].cards) if (init.aLen[r] < 8) init.arch[r][init.aLen[r]++] = pack2dCard(card);

    auto fndTopRank = [](const State& s, int f) noexcept -> uint8_t {
        if (s.fLen[f] == 0) return 0;
        return (f < 4) ? s.fLen[f] : static_cast<uint8_t>(14 - s.fLen[f]);
    };
    auto canDropFnd = [&](const State& s, uint8_t card, int f) noexcept -> bool {
        if (s.fLen[f] == 0 || s.fLen[f] >= 13) return false;
        if (c2dSuit(card) != s.fSuit[f]) return false;
        uint8_t rk = c2dRank(card);
        uint8_t tr = fndTopRank(s, f);
        return (f < 4) ? (rk == tr + 1) : (rk + 1 == tr);
    };
    auto hashState = [](const State& s) noexcept -> uint64_t {
        uint64_t h = 1469598103934665603ULL;
        for (int f = 0; f < 8; ++f) h = fnvMix(h, s.fLen[f]);
        for (int c = 0; c < 4; ++c) {
            h = fnvMix(h, 0xFF00ULL | s.tLen[c]);
            for (int i = 0; i < s.tLen[c]; ++i) h = fnvMix(h, s.tab[c][i]);
        }
        return h;
    };
    auto scoreState = [](const State& s) noexcept -> int {
        int empT = (s.tLen[0] == 0) + (s.tLen[1] == 0) + (s.tLen[2] == 0) + (s.tLen[3] == 0);
        int tabCards = s.tLen[0] + s.tLen[1] + s.tLen[2] + s.tLen[3];
        return static_cast<int>(s.fCnt) * 2000 - tabCards * 120 + empT * 500;
    };

    struct Node { State st; uint32_t parent; SolverMove mv; int score; };
    std::vector<Node> nodes;
    nodes.reserve(std::min<uint32_t>(maxStates, 32768));
    nodes.push_back({init, 0, {}, scoreState(init)});
    auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
    std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp);
    pq.push(0);
    std::unordered_set<uint64_t> visited;
    visited.reserve(std::min<uint32_t>(maxStates, 32768));
    visited.insert(hashState(init));

    auto push = [&](uint32_t pid, const State& ns, const SolverMove& mv) -> bool {
        if (!visited.insert(hashState(ns)).second) return false;
        uint32_t id = static_cast<uint32_t>(nodes.size());
        nodes.push_back({ns, pid, mv, scoreState(ns)});
        if (ns.fCnt == 104) {
            uint32_t cur = id;
            while (cur != 0) { res.moves.push_back(nodes[cur].mv); cur = nodes[cur].parent; }
            std::reverse(res.moves.begin(), res.moves.end());
            res.solved = true;
            return true;
        }
        pq.push(id);
        return false;
    };

    uint32_t expanded = 0;
    while (!pq.empty() && expanded < maxStates) {
        if ((expanded & 1023) == 0) {
            if (cancelSignal && cancelSignal->load(std::memory_order_relaxed)) break;
            float ms = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - t0).count();
            if (ms > timeoutMs) break;
        }
        uint32_t uid = pq.top(); pq.pop();
        ++expanded;
        const State cur = nodes[uid].st;

        // 0. Dominant safe forced foundation plays to collapse permutation blowup:
        //    (a) Tableau top -> unique foundation target
        bool forced = false;
        for (int c = 0; c < 4 && !forced; ++c) {
            if (cur.tLen[c] == 0) continue;
            uint8_t card = cur.tab[c][cur.tLen[c] - 1];
            int matchF = -1, matchCnt = 0;
            for (int f = 0; f < 8; ++f) {
                if (canDropFnd(cur, card, f)) { matchF = f; ++matchCnt; }
            }
            if (matchCnt == 1) {
                State ns = cur;
                ++ns.fLen[matchF]; ++ns.fCnt; --ns.tLen[c];
                if (push(uid, ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(8 + c), ns.tLen[c], static_cast<uint8_t>(matchF)})) goto done_arc;
                forced = true;
            }
        }
        //    (b) Arch card -> unique foundation target when piles haven't met yet (fLen[s]+fLen[4+s] < 12)
        //        and no tableau card of the same (suit, rank) is still buried in tableau
        if (!forced) {
            for (int r = 0; r < 13 && !forced; ++r) {
                for (int i = 0; i < cur.aLen[r] && !forced; ++i) {
                    uint8_t card = cur.arch[r][i];
                    uint8_t su = c2dSuit(card);
                    if (cur.fLen[su] + cur.fLen[4 + su] >= 12) continue;
                    int matchF = -1, matchCnt = 0;
                    for (int f = 0; f < 8; ++f) {
                        if (canDropFnd(cur, card, f)) { matchF = f; ++matchCnt; }
                    }
                    if (matchCnt != 1) continue;
                    bool inTab = false;
                    for (int c = 0; c < 4 && !inTab; ++c) {
                        for (int k = 0; k < cur.tLen[c]; ++k) {
                            if (cur.tab[c][k] == card) { inTab = true; break; }
                        }
                    }
                    if (!inTab) {
                        State ns = cur;
                        ++ns.fLen[matchF]; ++ns.fCnt;
                        for (int j = i; j + 1 < ns.aLen[r]; ++j) ns.arch[r][j] = ns.arch[r][j + 1];
                        --ns.aLen[r];
                        if (push(uid, ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(12 + r), static_cast<uint8_t>(i), static_cast<uint8_t>(matchF)})) goto done_arc;
                        forced = true;
                    }
                }
            }
        }
        if (forced) continue;

        // 1. Tableau top -> Foundation (branching when multiple targets exist)
        for (int c = 0; c < 4; ++c) {
            if (cur.tLen[c] == 0) continue;
            uint8_t card = cur.tab[c][cur.tLen[c] - 1];
            for (int f = 0; f < 8; ++f) {
                if (!canDropFnd(cur, card, f)) continue;
                State ns = cur;
                ++ns.fLen[f]; ++ns.fCnt; --ns.tLen[c];
                if (push(uid, ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(8 + c), ns.tLen[c], static_cast<uint8_t>(f)})) goto done_arc;
            }
        }

        // 2. Arch packet card -> Foundation (deduplicate identical suit within a rank packet)
        for (int r = 0; r < 13; ++r) {
            uint8_t seenSuitMask = 0;
            for (int i = 0; i < cur.aLen[r]; ++i) {
                uint8_t card = cur.arch[r][i];
                uint8_t sm = static_cast<uint8_t>(1u << c2dSuit(card));
                if (seenSuitMask & sm) continue;
                seenSuitMask |= sm;
                for (int f = 0; f < 8; ++f) {
                    if (!canDropFnd(cur, card, f)) continue;
                    State ns = cur;
                    ++ns.fLen[f]; ++ns.fCnt;
                    for (int j = i; j + 1 < ns.aLen[r]; ++j) ns.arch[r][j] = ns.arch[r][j + 1];
                    --ns.aLen[r];
                    if (push(uid, ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(12 + r), static_cast<uint8_t>(i), static_cast<uint8_t>(f)})) goto done_arc;
                }
            }
        }

        // 3. Foundation reversing between Ace pile (s) and King pile (4 + s) of same suit
        for (int s = 0; s < 4; ++s) {
            int af = s, kf = 4 + s;
            if (cur.fLen[af] + cur.fLen[kf] == 13) {
                // Ace -> King
                if (cur.fLen[af] > 1 && cur.fLen[kf] < 13) {
                    State ns = cur;
                    --ns.fLen[af]; ++ns.fLen[kf];
                    if (push(uid, ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(af), static_cast<uint8_t>(cur.fLen[af] - 1), static_cast<uint8_t>(kf)})) goto done_arc;
                }
                // King -> Ace
                if (cur.fLen[kf] > 1 && cur.fLen[af] < 13) {
                    State ns = cur;
                    --ns.fLen[kf]; ++ns.fLen[af];
                    if (push(uid, ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(kf), static_cast<uint8_t>(cur.fLen[kf] - 1), static_cast<uint8_t>(af)})) goto done_arc;
                }
            }
        }

        // 4. Move a tableau top into an empty tableau column (first empty slot only to avoid symmetry)
        for (int j = 0; j < 4; ++j) {
            if (cur.tLen[j] != 0) continue;
            for (int i = 0; i < 4; ++i) {
                if (i == j || cur.tLen[i] <= 1) continue;
                State ns = cur; ns.tab[j][0] = ns.tab[i][--ns.tLen[i]]; ns.tLen[j] = 1;
                if (push(uid, ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(8 + i), ns.tLen[i], static_cast<uint8_t>(8 + j)})) goto done_arc;
            }
            break;
        }

        // 5. Relaxed Archway: return a tableau top to its matching rank Arch packet
        if (allowArchReturn) {
            for (int c = 0; c < 4; ++c) {
                if (cur.tLen[c] == 0) continue;
                uint8_t card = cur.tab[c][cur.tLen[c] - 1];
                uint8_t rIdx = static_cast<uint8_t>(c2dRank(card) - 1);
                if (rIdx < 13 && cur.aLen[rIdx] < 8) {
                    State ns = cur;
                    --ns.tLen[c];
                    ns.arch[rIdx][ns.aLen[rIdx]++] = card;
                    if (push(uid, ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(8 + c), ns.tLen[c], static_cast<uint8_t>(12 + rIdx)})) goto done_arc;
                }
            }
        }
    }
done_arc:
    res.statesExplored = expanded;
    res.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - t0).count();
    return res;
}


// ============================================================================
// Compact Native Fast-Solvers for Batch 4-8 Expansion Games
// (All returned move sequences are replay-verified on the real SolitaireBoard)
// ============================================================================

SolveResult solveDeterministicWasteBoard(
    const SolitaireBoard& initialBoard,
    uint32_t maxStates,
    float timeoutMs,
    std::atomic<bool>* cancelSignal
) {
    auto t0 = std::chrono::high_resolution_clock::now();
    SolveResult res{};
    (void)maxStates; (void)timeoutMs; (void)cancelSignal;
    const std::string& gid = initialBoard.activeGameDef().id;
    const auto& piles = initialBoard.piles();
    const int nP = static_cast<int>(piles.size());
    if (nP > 48) return res;

    uint8_t pz[48][108]{}, pLen[48]{};
    bool pUp[48][108]{};
    for (int p = 0; p < nP; ++p) {
        for (const auto& c : piles[p].cards) {
            if (pLen[p] < 108) {
                pUp[p][pLen[p]] = c.faceUp;
                pz[p][pLen[p]++] = pack2dCard(c);
            }
        }
    }
    int redeals = 0;
    std::vector<SolverMove> moves;
    moves.reserve(512);

    auto mvTop = [&](int fz, int tz, bool up = true) {
        uint8_t c = pz[fz][--pLen[fz]];
        pUp[tz][pLen[tz]] = up;
        pz[tz][pLen[tz]++] = c;
    };
    auto mvIdx = [&](int fz, int fi, int tz, bool up = true) {
        uint8_t c = pz[fz][fi];
        for (int k = fi; k + 1 < pLen[fz]; ++k) { pz[fz][k] = pz[fz][k+1]; pUp[fz][k] = pUp[fz][k+1]; }
        --pLen[fz];
        pUp[tz][pLen[tz]] = up;
        pz[tz][pLen[tz]++] = c;
    };
    auto isVictory = [&]() -> bool {
        int s = 0;
        if (gid == "contradance") { for (int f=0;f<16;++f) s+=pLen[f]; return s>=104; }
        if (gid == "labyrinth" || gid == "moojub") { for (int f=0;f<4;++f) s+=pLen[f]; return s>=52; }
        for (int f=0;f<8;++f) s+=pLen[f];
        return s >= 104;
    };
    auto suitTaken = [&](int fs, int fe, uint8_t su) -> bool {
        for (int f=fs; f<=fe; ++f) if (pLen[f]>0 && c2dSuit(pz[f][0])==su) return true;
        return false;
    };

    for (int step = 0; step < 1200; ++step) {
        if (isVictory()) { res.solved = true; res.moves = std::move(moves); break; }
        bool moved = false;
        auto tryFnd = [&](int fz, int fi, int tz) -> bool {
            uint8_t c = pz[fz][fi], r = c2dRank(c), s = c2dSuit(c);
            uint8_t tl = pLen[tz];
            bool ok = false;
            if (gid == "contradance") {
                if (tz <= 7) { ok = tl < 6 && c2dSuit(pz[tz][tl-1]) == s && r == (c2dRank(pz[tz][tl-1])==1?13:c2dRank(pz[tz][tl-1])-1); }
                else { ok = tl < 7 && c2dSuit(pz[tz][tl-1]) == s && r == c2dRank(pz[tz][tl-1]) + 1; }
            } else if (gid == "precedence") {
                if (tl == 0) ok = (tz==0 || pLen[tz-1]>0) && r == (13 - tz);
                else ok = tl < 13 && r == (c2dRank(pz[tz][tl-1])==1?13:c2dRank(pz[tz][tl-1])-1);
            } else if (gid == "patriarchs" || gid == "picture_patience" || gid == "babette" || gid == "parallels" || gid == "grand_duchess" || gid == "parisienne") {
                if (tz <= 3) ok = (tl==0) ? (r==1 && tz==s) : (c2dSuit(pz[tz][tl-1])==s && r==c2dRank(pz[tz][tl-1])+1);
                else ok = (tl==0) ? (r==13 && tz==4+s) : (c2dSuit(pz[tz][tl-1])==s && r==c2dRank(pz[tz][tl-1])-1);
            } else if (gid == "labyrinth") {
                ok = tl > 0 && tz == s && r == c2dRank(pz[tz][tl-1]) + 1;
            } else if (gid == "moojub") {
                if (tl == 0) ok = !suitTaken(0, 3, s);
                else ok = tl < 13 && c2dSuit(pz[tz][tl-1]) == s && r == (c2dRank(pz[tz][tl-1]) % 13) + 1;
            }
            if (!ok) return false;
            mvIdx(fz, fi, tz, true);
            moves.push_back({SolverMove::Action::MoveCards, static_cast<uint8_t>(fz), static_cast<uint8_t>(fi), static_cast<uint8_t>(tz)});
            if (gid == "patriarchs" || gid == "picture_patience") {
                for (int z=8;z<=16;++z) if (pLen[z]==0) { if (pLen[17]>0) mvTop(17,z,true); else if (pLen[18]>0) mvTop(18,z,true); }
            } else if (gid == "labyrinth") {
                for (int z=4;z<=11;++z) if (pLen[z]==0 && pLen[12]>0) mvTop(12,z,true);
            }
            return true;
        };

        if (gid == "contradance") {
            if (pLen[16]>0) for (int t=0;t<16 && !moved;++t) moved = tryFnd(16, pLen[16]-1, t);
            if (!moved) {
                if (pLen[17]>0) { mvTop(17,16,true); moves.push_back({SolverMove::Action::DrawStock}); moved=true; }
                else if (redeals<1 && pLen[16]>0) { while(pLen[16]>0) mvTop(16,17,false); ++redeals; moves.push_back({SolverMove::Action::DrawStock}); moved=true; }
            }
        } else if (gid == "precedence") {
            if (pLen[8]>0) for (int t=7;t>=0 && !moved;--t) moved = tryFnd(8, pLen[8]-1, t);
            if (!moved) {
                if (pLen[9]>0) { mvTop(9,8,true); moves.push_back({SolverMove::Action::DrawStock}); moved=true; }
                else if (redeals<2 && pLen[8]>0) { while(pLen[8]>0) mvTop(8,9,false); ++redeals; moves.push_back({SolverMove::Action::DrawStock}); moved=true; }
            }
        } else if (gid == "patriarchs" || gid == "picture_patience") {
            for (int z=8;z<=17 && !moved;++z) if (pLen[z]>0) for (int t=0;t<8 && !moved;++t) moved = tryFnd(z, pLen[z]-1, t);
            if (!moved) {
                if (pLen[18]>0) { mvTop(18,17,true); moves.push_back({SolverMove::Action::DrawStock}); moved=true; }
                else if (redeals<1 && pLen[17]>0) { while(pLen[17]>0) mvTop(17,18,false); ++redeals; moves.push_back({SolverMove::Action::DrawStock}); moved=true; }
            }
        } else if (gid == "babette") {
            for (int z=8;z<=15 && !moved;++z) if (pLen[z]>0) {
                for (int t=0;t<8 && !moved;++t) moved = tryFnd(z, pLen[z]-1, t);
                if (!moved && pLen[z]>1) for (int t=0;t<8 && !moved;++t) moved = tryFnd(z, 0, t);
            }
            if (!moved) {
                if (pLen[16]>0) { for(int z=8;z<=15 && pLen[16]>0;++z) mvTop(16,z,true); moves.push_back({SolverMove::Action::DrawStock}); moved=true; }
                else if (redeals<1) {
                    for(int z=15;z>=8;--z) while(pLen[z]>0) mvTop(z,16,false);
                    if (pLen[16]>0) { ++redeals; for(int z=8;z<=15 && pLen[16]>0;++z) mvTop(16,z,true); moves.push_back({SolverMove::Action::DrawStock}); moved=true; }
                }
            }
        } else if (gid == "labyrinth") {
            for (int z=4;z<=11 && !moved;++z) if (pLen[z]>0) {
                for (int t=0;t<4 && !moved;++t) moved = tryFnd(z, pLen[z]-1, t);
                if (!moved && pLen[z]>1) for (int t=0;t<4 && !moved;++t) moved = tryFnd(z, 0, t);
            }
            if (!moved && pLen[12]>0) { for(int z=4;z<=11 && pLen[12]>0;++z) mvTop(12,z,true); moves.push_back({SolverMove::Action::DrawStock}); moved=true; }
        } else if (gid == "parallels") {
            for (int z=8;z<=17 && !moved;++z) if (pLen[z]>0) {
                for (int t=0;t<8 && !moved;++t) moved = tryFnd(z, pLen[z]-1, t);
                if (!moved && pLen[z]>1) for (int t=0;t<8 && !moved;++t) moved = tryFnd(z, 0, t);
            }
            if (!moved && pLen[18]>0) {
                bool hadE = false;
                for(int z=8;z<=17 && pLen[18]>0;++z) if (pLen[z]==0) { mvTop(18,z,true); hadE=true; }
                if (!hadE) for(int z=8;z<=17 && pLen[18]>0;++z) mvTop(18,z,true);
                moves.push_back({SolverMove::Action::DrawStock}); moved=true;
            }
        } else if (gid == "moojub") {
            for (int z=4;z<=7 && !moved;++z) if (pLen[z]>0) for (int t=0;t<4 && !moved;++t) moved = tryFnd(z, pLen[z]-1, t);
            if (!moved) {
                if (pLen[8]>0) { for(int z=4;z<=7 && pLen[8]>0;++z) mvTop(8,z,true); moves.push_back({SolverMove::Action::DrawStock}); moved=true; }
                else if (redeals<25 && (pLen[4]+pLen[5]+pLen[6]+pLen[7])>0) {
                    for(int z=7;z>=4;--z) while(pLen[z]>0) mvTop(z,8,false);
                    ++redeals; for(int z=4;z<=7 && pLen[8]>0;++z) mvTop(8,z,true);
                    moves.push_back({SolverMove::Action::DrawStock}); moved=true;
                }
            }
        } else if (gid == "grand_duchess" || gid == "parisienne") {
            for (int z=8;z<=11 && !moved;++z) if (pLen[z]>0) for (int t=0;t<8 && !moved;++t) moved = tryFnd(z, pLen[z]-1, t);
            if (!moved && pLen[13]==0) {
                for (int i=pLen[12]-1; i>=0 && !moved; --i) if (pUp[12][i]) for (int t=0;t<8 && !moved;++t) moved = tryFnd(12, i, t);
            }
            if (!moved) {
                auto dealStep = [&]() {
                    for(int z=8;z<=11 && pLen[13]>0;++z) mvTop(13,z,true);
                    if (redeals<3) for(int k=0;k<2 && pLen[13]>0;++k) mvTop(13,12,false);
                    if (pLen[13]==0) for(int i=0;i<pLen[12];++i) pUp[12][i]=true;
                };
                if (pLen[13]>0) { dealStep(); moves.push_back({SolverMove::Action::DrawStock}); moved=true; }
                else if (redeals<3 && (pLen[8]+pLen[9]+pLen[10]+pLen[11]+pLen[12])>0) {
                    for(int z=12;z>=8;--z) while(pLen[z]>0) mvTop(z,13,false);
                    ++redeals; dealStep(); moves.push_back({SolverMove::Action::DrawStock}); moved=true;
                }
            }
        }
        if (!moved) break;
        ++res.statesExplored;
    }
    res.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - t0).count();
    return res;
}

SolveResult solveSalicLawBoard(
    const SolitaireBoard& initialBoard,
    uint32_t maxStates,
    float timeoutMs,
    std::atomic<bool>* cancelSignal
) {
    auto t0 = std::chrono::high_resolution_clock::now();
    SolveResult res{};
    const std::string& gid = initialBoard.activeGameDef().id;
    const auto& piles = initialBoard.piles();
    const bool isSal = (gid == "salic_law");
    const bool isFQ = (gid == "faerie_queen");
    const bool isLL = (gid == "laggard_lady");
    const int nF = (isSal || isFQ) ? 8 : 16;
    const int colStart = isSal ? 9 : (isFQ ? 8 : 16);
    const int target = isSal ? 88 : 96;

    struct State { uint8_t fLen[16]{}, fTop[16]{}, fCnt = 0; uint8_t c[8][40]{}, cLen[8]{}; };
    State init{};
    for (int f = 0; f < nF; ++f) {
        init.fLen[f] = static_cast<uint8_t>(piles[f].cards.size());
        init.fCnt += init.fLen[f];
        if (!piles[f].cards.empty()) init.fTop[f] = pack2dCard(piles[f].cards.back());
    }
    for (int k = 0; k < 8; ++k)
        for (const auto& card : piles[colStart + k].cards)
            if (init.cLen[k] < 40) init.c[k][init.cLen[k]++] = pack2dCard(card);

    auto fndTarget = [&](const State& s, uint8_t card) -> int {
        uint8_t r = c2dRank(card), su = c2dSuit(card);
        for (int f = 0; f < nF; ++f) {
            uint8_t fl = s.fLen[f];
            if (isSal) { if (fl==0?r==1:(fl<11 && r==c2dRank(s.fTop[f])+1)) return f; }
            else if (isFQ) { if (fl==0?r==1:(fl<12 && r==c2dRank(s.fTop[f])+1)) return f; }
            else if (isLL) {
                if (f<8) { if (fl==0?r==5:(fl<6 && r==(c2dRank(s.fTop[f])==1?13:c2dRank(s.fTop[f])-1))) return f; }
                else { if (fl==0?r==6:(fl<6 && r==c2dRank(s.fTop[f])+1)) return f; }
            } else { // glencoe (5/6 start above matching-suit Queen, build suitless)
                uint8_t qsu = s.cLen[f % 8] > 0 ? c2dSuit(s.c[f % 8][0]) : 255;
                if (f<8) { if (fl==0?(r==5 && su==qsu):(fl<6 && r==(c2dRank(s.fTop[f])==1?13:c2dRank(s.fTop[f])-1))) return f; }
                else { if (fl==0?(r==6 && su==qsu):(fl<6 && r==c2dRank(s.fTop[f])+1)) return f; }
            }
        }
        return -1;
    };
    auto scoreOf = [&](const State& s) -> int {
        int emp = 0;
        for (int k=0;k<8;++k) if (s.cLen[k]==1) ++emp;
        return s.fCnt * 500 + emp * 120;
    };
    auto hashState = [&](const State& s) -> uint64_t {
        uint64_t h = 1469598103934665603ULL;
        h = fnvMix(h, s.fCnt);
        for (int k=0;k<8;++k) { h = fnvMix(h, 0xFF00ULL | s.cLen[k]); for (int i=1;i<s.cLen[k];++i) h = fnvMix(h, s.c[k][i]); }
        return h;
    };

    struct Node { State st; uint32_t parent; SolverMove mv; int score; };
    std::vector<Node> nodes; nodes.reserve(std::min<uint32_t>(maxStates, 32768));
    nodes.push_back({init, 0, {}, scoreOf(init)});
    auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
    std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp);
    pq.push(0);
    std::unordered_set<uint64_t> visited; visited.insert(hashState(init));
    auto push = [&](uint32_t pid, const State& ns, const SolverMove& mv) -> bool {
        if (!visited.insert(hashState(ns)).second) return false;
        uint32_t id = static_cast<uint32_t>(nodes.size());
        nodes.push_back({ns, pid, mv, scoreOf(ns)});
        if (ns.fCnt >= target) {
            uint32_t cur = id;
            while (cur != 0) { res.moves.push_back(nodes[cur].mv); cur = nodes[cur].parent; }
            std::reverse(res.moves.begin(), res.moves.end());
            res.solved = true; return true;
        }
        pq.push(id); return false;
    };

    uint32_t exp = 0;
    while (!pq.empty() && exp < maxStates) {
        if ((exp & 1023) == 0) {
            if (cancelSignal && cancelSignal->load(std::memory_order_relaxed)) break;
            if (std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - t0).count() > timeoutMs) break;
        }
        uint32_t uid = pq.top(); pq.pop(); ++exp;
        const State cur = nodes[uid].st;
        bool forced = false;
        for (int k=0;k<8;++k) {
            if (cur.cLen[k] <= 1) continue;
            uint8_t card = cur.c[k][static_cast<uint8_t>(cur.cLen[k]-1)];
            int ft = fndTarget(cur, card);
            if (ft >= 0) {
                State ns = cur; ns.fTop[ft] = card; ++ns.fLen[ft]; ++ns.fCnt; --ns.cLen[k];
                if (push(uid, ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(colStart+k), ns.cLen[k], static_cast<uint8_t>(ft)})) goto done_sal;
                forced = true; break;
            }
        }
        if (forced) continue;
        for (int i=0;i<8;++i) {
            if (cur.cLen[i] <= 1) continue;
            uint8_t ci = cur.c[i][static_cast<uint8_t>(cur.cLen[i]-1)];
            bool seenEmp = false;
            for (int j=0;j<8;++j) {
                if (i==j || cur.cLen[j] >= 40) continue;
                if (cur.cLen[j] == 1) {
                    if (cur.cLen[i] == 2 || seenEmp) continue;
                    seenEmp = true;
                    State ns = cur; ns.c[j][ns.cLen[j]++] = ci; --ns.cLen[i];
                    if (push(uid, ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(colStart+i), ns.cLen[i], static_cast<uint8_t>(colStart+j)})) goto done_sal;
                } else if (isFQ && c2dRank(cur.c[j][cur.cLen[j]-1]) == c2dRank(ci) + 1) {
                    State ns = cur; ns.c[j][ns.cLen[j]++] = ci; --ns.cLen[i];
                    if (push(uid, ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(colStart+i), ns.cLen[i], static_cast<uint8_t>(colStart+j)})) goto done_sal;
                }
            }
        }
    }
done_sal:
    res.statesExplored = exp;
    res.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - t0).count();
    return res;
}

SolveResult solveWastePackBoard(
    const SolitaireBoard& initialBoard,
    uint32_t maxStates,
    float timeoutMs,
    std::atomic<bool>* cancelSignal
) {
    auto t0 = std::chrono::high_resolution_clock::now();
    SolveResult res{};
    const std::string& gid = initialBoard.activeGameDef().id;
    const auto& piles = initialBoard.piles();
    const bool isCol = (gid == "colours");
    const bool isLC = (gid == "last_chance");
    const bool isBD = (gid == "birthday");
    const int fStart = (isCol || isLC) ? 2 : 0;
    const int nF = (gid == "jubilee") ? 8 : 4;
    const int wStart = isCol ? 6 : (isLC ? 6 : (isBD ? 4 : 8));
    const int nW = isCol ? 6 : (isLC ? 7 : 4);
    const int drawZ = (isCol || isLC) ? 1 : (isBD ? 8 : 12);
    const int stockZ = (isCol || isLC) ? 0 : (isBD ? 9 : 13);
    const int maxRed = (isBD || gid == "jubilee") ? 2 : 0;
    const int target = (gid == "jubilee") ? 104 : 52;

    static const uint8_t kJubNext[14] = {0,11,10,9,8,7,12,6,5,4,3,2,0,1};
    struct State { uint8_t fTop[8]{}, fLen[8]{}, fCnt = 0, active = 0, lc = 0, redeals = 0; uint8_t w[8][52]{}, wLen[8]{}, stk[104]{}, sLen = 0; };
    State init{};
    for (int f=0;f<nF;++f) { init.fLen[f] = static_cast<uint8_t>(piles[fStart+f].cards.size()); init.fCnt += init.fLen[f]; if (init.fLen[f]>0) init.fTop[f]=pack2dCard(piles[fStart+f].cards.back()); }
    for (int k=0;k<nW;++k) for (const auto& c : piles[wStart+k].cards) init.w[k][init.wLen[k]++]=pack2dCard(c);
    if (!piles[drawZ].cards.empty()) init.active = pack2dCard(piles[drawZ].cards.back());
    if (isLC && !piles[13].cards.empty()) init.lc = pack2dCard(piles[13].cards.back());
    for (const auto& c : piles[stockZ].cards) init.stk[init.sLen++]=pack2dCard(c);

    auto fndTarget = [&](const State& s, uint8_t card) -> int {
        uint8_t r = c2dRank(card), su = c2dSuit(card);
        bool red = (su==1||su==2);
        for (int f=0;f<nF;++f) {
            uint8_t fl = s.fLen[f];
            if (isCol) {
                if (fl>0 && fl<13 && ((c2dSuit(s.fTop[f])==1||c2dSuit(s.fTop[f])==2)==red) && r==(c2dRank(s.fTop[f])%13)+1) return f;
            } else if (isLC) {
                if (fl==0?r==1:(c2dSuit(s.fTop[f])==su && r==c2dRank(s.fTop[f])+1)) return f;
            } else if (isBD) {
                if (fl>0 && fl<13 && f==su && r==(c2dRank(s.fTop[f])%13)+1) return f;
            } else { // jubilee
                if (fl>0 && fl<13 && c2dSuit(s.fTop[f])==su && r==kJubNext[c2dRank(s.fTop[f])]) return f;
            }
        }
        return -1;
    };
    static const uint8_t kJubPos[14] = {0,1,3,5,7,9,11,10,8,6,4,2,12,0};
    auto cardDist = [&](const State& s, uint8_t card) -> int {
        uint8_t r = c2dRank(card), su = c2dSuit(card);
        bool red = (su==1||su==2);
        int best = 20;
        for (int f=0;f<nF;++f) {
            uint8_t fl = s.fLen[f];
            if (isCol) {
                if (fl>0 && fl<13 && ((c2dSuit(s.fTop[f])==1||c2dSuit(s.fTop[f])==2)==red)) {
                    int d = (int(r) - int(c2dRank(s.fTop[f])) + 13) % 13;
                    if (d==0) d=13;
                    if (d < best) best = d;
                }
            } else if (isLC) {
                if (fl==0) { int d = r; if (d<best) best=d; }
                else if (c2dSuit(s.fTop[f])==su && r > c2dRank(s.fTop[f])) { int d = int(r)-int(c2dRank(s.fTop[f])); if (d<best) best=d; }
            } else if (isBD) {
                if (fl>0 && fl<13 && f==su) {
                    int d = (int(r) - int(c2dRank(s.fTop[f])) + 13) % 13;
                    if (d==0) d=13;
                    if (d < best) best = d;
                }
            } else {
                if (fl>0 && fl<13 && c2dSuit(s.fTop[f])==su) {
                    int d = int(kJubPos[r]) - int(kJubPos[c2dRank(s.fTop[f])]);
                    if (d > 0 && d < best) best = d;
                }
            }
        }
        return best;
    };
    auto scoreOf = [&](const State& s) -> int {
        int emp = 0, inv = 0, ord = 0;
        for (int k=0;k<nW;++k) {
            if (s.wLen[k]==0) { ++emp; continue; }
            int prevD = cardDist(s, s.w[k][0]);
            for (int i=1;i<s.wLen[k];++i) {
                int curD = cardDist(s, s.w[k][i]);
                if (curD <= prevD) ord += 20;
                else inv += (curD - prevD) * 18;
                prevD = curD;
            }
        }
        return s.fCnt * 800 + emp * 80 + ord - inv + s.redeals * 120 - s.sLen;
    };
    auto hashState = [&](const State& s) -> uint64_t {
        uint64_t h = 1469598103934665603ULL;
        h = fnvMix(h, (uint64_t(s.fCnt)<<16) | (uint64_t(s.active)<<8) | (s.redeals<<4) | (s.lc?1:0));
        h = fnvMix(h, s.sLen);
        for (int k=0;k<nW;++k) { h = fnvMix(h, 0xFF00ULL | s.wLen[k]); for (int i=0;i<s.wLen[k];++i) h = fnvMix(h, s.w[k][i]); }
        return h;
    };
    struct Node { State st; uint32_t parent; SolverMove mv; int score; };
    std::vector<Node> nodes; nodes.reserve(std::min<uint32_t>(maxStates, 32768));
    nodes.push_back({init, 0, {}, scoreOf(init)});
    auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
    std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp);
    pq.push(0);
    std::unordered_set<uint64_t> visited; visited.insert(hashState(init));
    auto push = [&](uint32_t pid, const State& ns, const SolverMove& mv) -> bool {
        if (!visited.insert(hashState(ns)).second) return false;
        uint32_t id = static_cast<uint32_t>(nodes.size());
        nodes.push_back({ns, pid, mv, scoreOf(ns)});
        if (ns.fCnt >= target) {
            uint32_t cur = id;
            while (cur != 0) { res.moves.push_back(nodes[cur].mv); cur = nodes[cur].parent; }
            std::reverse(res.moves.begin(), res.moves.end());
            res.solved = true; return true;
        }
        pq.push(id); return false;
    };

    uint32_t exp = 0;
    while (!pq.empty() && exp < maxStates) {
        if ((exp & 1023) == 0) {
            if (cancelSignal && cancelSignal->load(std::memory_order_relaxed)) break;
            if (std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - t0).count() > timeoutMs) break;
        }
        uint32_t uid = pq.top(); pq.pop(); ++exp;
        const State cur = nodes[uid].st;
        bool forced = false;
        if (cur.active) {
            int ft = fndTarget(cur, cur.active);
            if (ft >= 0) {
                State ns = cur; ns.fTop[ft]=ns.active; ++ns.fLen[ft]; ++ns.fCnt; ns.active=0;
                if (push(uid, ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(drawZ), 0, static_cast<uint8_t>(fStart+ft)})) goto done_wp;
                forced = true;
            }
        }
        if (!forced && isLC && cur.sLen == 0 && cur.lc) {
            int ft = fndTarget(cur, cur.lc);
            if (ft >= 0) {
                State ns = cur; ns.fTop[ft]=ns.lc; ++ns.fLen[ft]; ++ns.fCnt; ns.lc=0;
                if (push(uid, ns, {SolverMove::Action::MoveCards, 13, 0, static_cast<uint8_t>(fStart+ft)})) goto done_wp;
                forced = true;
            }
        }
        if (!forced) {
            for (int k=0;k<nW;++k) {
                if (cur.wLen[k]==0) continue;
                int ft = fndTarget(cur, cur.w[k][cur.wLen[k]-1]);
                if (ft >= 0) {
                    State ns = cur; ns.fTop[ft]=ns.w[k][--ns.wLen[k]]; ++ns.fLen[ft]; ++ns.fCnt;
                    if (push(uid, ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(wStart+k), ns.wLen[k], static_cast<uint8_t>(fStart+ft)})) goto done_wp;
                    forced = true; break;
                }
            }
        }
        if (forced) continue;
        if (cur.active == 0) {
            if (cur.sLen > 0) {
                State ns = cur; ns.active = ns.stk[--ns.sLen];
                if (push(uid, ns, {SolverMove::Action::DrawStock})) goto done_wp;
            } else if (cur.redeals < maxRed) {
                State ns = cur;
                for (int k=nW-1;k>=0;--k) while (ns.wLen[k]>0) ns.stk[ns.sLen++]=ns.w[k][--ns.wLen[k]];
                if (ns.sLen > 0) {
                    ++ns.redeals; ns.active = ns.stk[--ns.sLen];
                    if (push(uid, ns, {SolverMove::Action::DrawStock})) goto done_wp;
                }
            }
        } else {
            bool seenE = false;
            for (int k=0;k<nW;++k) {
                if (cur.wLen[k] >= 52) continue;
                if (cur.wLen[k] == 0) { if (seenE) continue; seenE = true; }
                State ns = cur; ns.w[k][ns.wLen[k]++] = ns.active; ns.active = 0;
                if (push(uid, ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(drawZ), 0, static_cast<uint8_t>(wStart+k)})) goto done_wp;
            }
        }
    }
done_wp:
    res.statesExplored = exp;
    res.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - t0).count();
    return res;
}


SolveResult solvePerpetualMotionBoard(
    const SolitaireBoard& initialBoard,
    uint32_t maxStates,
    float timeoutMs,
    std::atomic<bool>* cancelSignal
) {
    auto t0 = std::chrono::high_resolution_clock::now();
    SolveResult res{};
    const auto& piles = initialBoard.piles();
    struct State { uint8_t p[4][52]{}, pLen[4]{}, stk[52]{}, sLen = 0, disc = 0; };
    State init{};
    for (int k=0;k<4;++k) for (const auto& c : piles[3+k].cards) init.p[k][init.pLen[k]++]=pack2dCard(c);
    for (const auto& c : piles[0].cards) init.stk[init.sLen++]=pack2dCard(c);
    init.disc = static_cast<uint8_t>(piles[2].cards.size());

    auto clearQuads = [](State& s) {
        bool cl = true;
        while (cl) {
            cl = false;
            if (s.pLen[0]&&s.pLen[1]&&s.pLen[2]&&s.pLen[3]) {
                uint8_t r0 = c2dRank(s.p[0][s.pLen[0]-1]);
                if (c2dRank(s.p[1][s.pLen[1]-1])==r0 && c2dRank(s.p[2][s.pLen[2]-1])==r0 && c2dRank(s.p[3][s.pLen[3]-1])==r0) {
                    for (int k=0;k<4;++k) --s.pLen[k];
                    s.disc += 4; cl = true;
                }
            }
            for (int k=0;k<4;++k) {
                uint8_t l = s.pLen[k];
                if (l >= 4) {
                    uint8_t r0 = c2dRank(s.p[k][l-1]);
                    if (c2dRank(s.p[k][l-2])==r0 && c2dRank(s.p[k][l-3])==r0 && c2dRank(s.p[k][l-4])==r0) {
                        s.pLen[k] -= 4; s.disc += 4; cl = true;
                    }
                }
            }
        }
    };
    clearQuads(init);
    auto scoreOf = [](const State& s) -> int {
        int sc = s.disc * 600 - s.sLen * 2;
        for (int k=0;k<4;++k) {
            uint8_t l = s.pLen[k];
            if (l>=2) {
                uint8_t r0 = c2dRank(s.p[k][l-1]); int cnt=1;
                for (int i=int(l)-2;i>=0 && c2dRank(s.p[k][i])==r0;--i) ++cnt;
                sc += cnt * cnt * 60;
            }
        }
        return sc;
    };
    auto hashState = [](const State& s) -> uint64_t {
        uint64_t h = 1469598103934665603ULL;
        h = fnvMix(h, (uint64_t(s.disc)<<8)|s.sLen);
        for (int k=0;k<4;++k) { h=fnvMix(h,0xFF00ULL|s.pLen[k]); for (int i=0;i<s.pLen[k];++i) h=fnvMix(h,s.p[k][i]); }
        return h;
    };
    struct Node { State st; uint32_t parent; SolverMove mv; int score; };
    std::vector<Node> nodes; nodes.reserve(std::min<uint32_t>(maxStates, 32768));
    nodes.push_back({init, 0, {}, scoreOf(init)});
    auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
    std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp);
    pq.push(0);
    std::unordered_set<uint64_t> vis; vis.insert(hashState(init));
    auto push = [&](uint32_t pid, const State& ns, const SolverMove& mv) -> bool {
        if (!vis.insert(hashState(ns)).second) return false;
        uint32_t id = static_cast<uint32_t>(nodes.size());
        nodes.push_back({ns, pid, mv, scoreOf(ns)});
        if (ns.disc >= 52) {
            uint32_t cur = id; while (cur!=0) { res.moves.push_back(nodes[cur].mv); cur=nodes[cur].parent; }
            std::reverse(res.moves.begin(), res.moves.end()); res.solved = true; return true;
        }
        pq.push(id); return false;
    };
    uint32_t exp = 0;
    while (!pq.empty() && exp < maxStates) {
        if ((exp & 1023) == 0) {
            if (cancelSignal && cancelSignal->load(std::memory_order_relaxed)) break;
            if (std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - t0).count() > timeoutMs) break;
        }
        uint32_t uid = pq.top(); pq.pop(); ++exp;
        const State cur = nodes[uid].st;
        for (int f=1;f<4;++f) {
            if (!cur.pLen[f]) continue;
            uint8_t rf = c2dRank(cur.p[f][static_cast<uint8_t>(cur.pLen[f]-1)]);
            for (int t=0;t<f;++t) {
                if (!cur.pLen[t] || c2dRank(cur.p[t][cur.pLen[t]-1])!=rf) continue;
                State ns = cur; ns.p[t][ns.pLen[t]++] = ns.p[f][--ns.pLen[f]]; clearQuads(ns);
                if (push(uid, ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(3+f), static_cast<uint8_t>(cur.pLen[f]-1), static_cast<uint8_t>(3+t)})) goto done_pm;
            }
        }
        {
            State ns = cur;
            if (ns.sLen > 0) {
                for (int k=0;k<4 && ns.sLen>0;++k) ns.p[k][ns.pLen[k]++]=ns.stk[--ns.sLen];
                clearQuads(ns);
                if (push(uid, ns, {SolverMove::Action::DrawStock})) goto done_pm;
            } else if (ns.pLen[0]+ns.pLen[1]+ns.pLen[2]+ns.pLen[3] > 0) {
                for (int k=3;k>=0;--k) while (ns.pLen[k]>0) ns.stk[ns.sLen++]=ns.p[k][--ns.pLen[k]];
                for (int k=0;k<4 && ns.sLen>0;++k) ns.p[k][ns.pLen[k]++]=ns.stk[--ns.sLen];
                clearQuads(ns);
                if (push(uid, ns, {SolverMove::Action::DrawStock})) goto done_pm;
            }
        }
    }
done_pm:
    res.statesExplored = exp;
    res.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - t0).count();
    return res;
}

SolveResult solveNivernaiseBoard(
    const SolitaireBoard& initialBoard,
    uint32_t maxStates,
    float timeoutMs,
    std::atomic<bool>* cancelSignal
) {
    auto t0 = std::chrono::high_resolution_clock::now();
    SolveResult res{};
    const std::string& gid = initialBoard.activeGameDef().id;
    const auto& piles = initialBoard.piles();
    const bool isCic = (gid == "cicely");
    const bool isKD8 = (gid == "kingsdown_eights");
    const int nT = (isCic || isKD8) ? 8 : 6;
    const int cStart = 8 + nT;
    const int stkZ = cStart + 8;
    const int maxRed = (isCic || isKD8) ? 0 : 2;

    struct State { uint8_t fTop[8]{}, fLen[8]{}, fCnt=0, redeals=0; uint8_t t[8][40]{}, tLen[8]{}, cell[8][20]{}, cLen[8]{}, stk[104]{}, sLen=0; };
    State init{};
    for (int f=0;f<8;++f) { init.fLen[f]=static_cast<uint8_t>(piles[f].cards.size()); init.fCnt+=init.fLen[f]; if (init.fLen[f]) init.fTop[f]=pack2dCard(piles[f].cards.back()); }
    for (int k=0;k<nT;++k) for (const auto& c : piles[8+k].cards) init.t[k][init.tLen[k]++]=pack2dCard(c);
    for (int k=0;k<8;++k) for (const auto& c : piles[cStart+k].cards) init.cell[k][init.cLen[k]++]=pack2dCard(c);
    for (const auto& c : piles[stkZ].cards) init.stk[init.sLen++]=pack2dCard(c);

    auto refill = [&](State& s) {
        if (isKD8) return;
        for (int k=0;k<nT && s.sLen>0;++k) if (s.tLen[k]==0) for (int i=0;i<4 && s.sLen>0;++i) s.t[k][s.tLen[k]++]=s.stk[--s.sLen];
    };
    auto fndTarget = [&](const State& s, uint8_t card) -> int {
        uint8_t r=c2dRank(card), su=c2dSuit(card);
        if (isKD8) {
            for (int f=0;f<8;++f) if (s.fLen[f]==0?r==1:(c2dSuit(s.fTop[f])==su && r==c2dRank(s.fTop[f])+1)) return f;
            return -1;
        }
        for (int f=0;f<4;++f) if (s.fLen[f]==0?(r==1&&f==su):(c2dSuit(s.fTop[f])==su&&r==c2dRank(s.fTop[f])+1)) return f;
        for (int f=4;f<8;++f) if (s.fLen[f]==0?(r==13&&f==4+su):(c2dSuit(s.fTop[f])==su&&r==c2dRank(s.fTop[f])-1)) return f;
        return -1;
    };
    auto scoreOf = [&](const State& s) -> int {
        int ec=0; for (int k=0;k<8;++k) if (s.cLen[k]==0) ++ec;
        return s.fCnt*500 + ec*40 + s.redeals*80 - s.sLen;
    };
    auto hashState = [&](const State& s) -> uint64_t {
        uint64_t h=1469598103934665603ULL;
        h=fnvMix(h,(uint64_t(s.fCnt)<<12)|(s.redeals<<8)|s.sLen);
        for (int k=0;k<nT;++k) { h=fnvMix(h,0xFF00ULL|s.tLen[k]); for (int i=0;i<s.tLen[k];++i) h=fnvMix(h,s.t[k][i]); }
        for (int k=0;k<8;++k) { h=fnvMix(h,0xEE00ULL|s.cLen[k]); for (int i=0;i<s.cLen[k];++i) h=fnvMix(h,s.cell[k][i]); }
        return h;
    };
    struct Node { State st; uint32_t parent; SolverMove mv; int score; };
    std::vector<Node> nodes; nodes.reserve(std::min<uint32_t>(maxStates, 32768));
    nodes.push_back({init, 0, {}, scoreOf(init)});
    auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
    std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp);
    pq.push(0);
    std::unordered_set<uint64_t> vis; vis.insert(hashState(init));
    auto push = [&](uint32_t pid, const State& ns, const SolverMove& mv) -> bool {
        if (!vis.insert(hashState(ns)).second) return false;
        uint32_t id = static_cast<uint32_t>(nodes.size());
        nodes.push_back({ns, pid, mv, scoreOf(ns)});
        if (ns.fCnt >= 104) {
            uint32_t cur=id; while(cur!=0){res.moves.push_back(nodes[cur].mv);cur=nodes[cur].parent;}
            std::reverse(res.moves.begin(),res.moves.end()); res.solved=true; return true;
        }
        pq.push(id); return false;
    };
    uint32_t exp=0;
    while (!pq.empty() && exp < maxStates) {
        if ((exp&1023)==0) {
            if (cancelSignal && cancelSignal->load(std::memory_order_relaxed)) break;
            if (std::chrono::duration<float,std::milli>(std::chrono::high_resolution_clock::now()-t0).count()>timeoutMs) break;
        }
        uint32_t uid=pq.top(); pq.pop(); ++exp;
        const State cur = nodes[uid].st;
        bool forced=false;
        for (int k=0;k<nT && !forced;++k) if (cur.tLen[k]) {
            uint8_t c=cur.t[k][static_cast<uint8_t>(cur.tLen[k]-1)]; int ft=fndTarget(cur,c);
            if (ft>=0) { State ns=cur; ns.fTop[ft]=c; ++ns.fLen[ft]; ++ns.fCnt; --ns.tLen[k]; refill(ns);
                if (push(uid,ns,{SolverMove::Action::MoveCards,static_cast<uint8_t>(8+k),static_cast<uint8_t>(cur.tLen[k]-1),static_cast<uint8_t>(ft)})) goto done_niv; forced=true; }
        }
        for (int k=0;k<8 && !forced;++k) if (cur.cLen[k]) {
            uint8_t c=cur.cell[k][static_cast<uint8_t>(cur.cLen[k]-1)]; int ft=fndTarget(cur,c);
            if (ft>=0) { State ns=cur; ns.fTop[ft]=c; ++ns.fLen[ft]; ++ns.fCnt; --ns.cLen[k];
                if (push(uid,ns,{SolverMove::Action::MoveCards,static_cast<uint8_t>(cStart+k),static_cast<uint8_t>(cur.cLen[k]-1),static_cast<uint8_t>(ft)})) goto done_niv; forced=true; }
        }
        if (forced) continue;
        // Move tableau top to empty cell (for niv/trn/cic)
        if (!isKD8) {
            int empC = -1; for (int k=0;k<8;++k) if (cur.cLen[k]==0) { empC=k; break; }
            if (empC >= 0) {
                for (int k=0;k<nT;++k) if (cur.tLen[k]>0) {
                    State ns=cur; ns.cell[empC][0]=ns.t[k][--ns.tLen[k]]; ns.cLen[empC]=1; refill(ns);
                    if (push(uid,ns,{SolverMove::Action::MoveCards,static_cast<uint8_t>(8+k),static_cast<uint8_t>(cur.tLen[k]-1),static_cast<uint8_t>(cStart+empC)})) goto done_niv;
                }
            }
        }
        // Tableau building for cicely (up/down suit) & kd8 (alt-color down)
        if (isCic || isKD8) {
            auto canTab = [&](uint8_t ci, uint8_t cj) {
                uint8_t ri=c2dRank(ci), rj=c2dRank(cj);
                if (isCic) return c2dSuit(ci)==c2dSuit(cj) && (ri==rj+1 || ri+1==rj);
                bool redi=(c2dSuit(ci)==1||c2dSuit(ci)==2), redj=(c2dSuit(cj)==1||c2dSuit(cj)==2);
                return redi!=redj && ri+1==rj;
            };
            for (int i=0;i<nT;++i) if (cur.tLen[i]) {
                uint8_t ci=cur.t[i][static_cast<uint8_t>(cur.tLen[i]-1)];
                for (int j=0;j<nT;++j) if (i!=j && cur.tLen[j]<40) {
                    if (cur.tLen[j]==0 ? (cur.tLen[i]>1 && cur.sLen==0) : canTab(ci, cur.t[j][cur.tLen[j]-1])) {
                        State ns=cur; ns.t[j][ns.tLen[j]++]=ns.t[i][--ns.tLen[i]]; refill(ns);
                        if (push(uid,ns,{SolverMove::Action::MoveCards,static_cast<uint8_t>(8+i),static_cast<uint8_t>(cur.tLen[i]-1),static_cast<uint8_t>(8+j)})) goto done_niv;
                    }
                }
            }
            if (isKD8) {
                for (int i=0;i<8;++i) if (cur.cLen[i]) {
                    uint8_t ci=cur.cell[i][static_cast<uint8_t>(cur.cLen[i]-1)];
                    bool seenE=false;
                    for (int j=0;j<nT;++j) if (cur.tLen[j]<40) {
                        if (cur.tLen[j]==0) { if (seenE) continue; seenE=true; }
                        else if (!canTab(ci, cur.t[j][cur.tLen[j]-1])) continue;
                        State ns=cur; ns.t[j][ns.tLen[j]++]=ns.cell[i][--ns.cLen[i]];
                        if (push(uid,ns,{SolverMove::Action::MoveCards,static_cast<uint8_t>(cStart+i),static_cast<uint8_t>(cur.cLen[i]-1),static_cast<uint8_t>(8+j)})) goto done_niv;
                    }
                }
            }
        }
        // Stock click
        if (cur.sLen > 0) {
            State ns=cur;
            if (isKD8) { for (int k=0;k<8 && ns.sLen>0;++k) for (int i=0;i<4 && ns.sLen>0;++i) if (ns.cLen[k]<20) ns.cell[k][ns.cLen[k]++]=ns.stk[--ns.sLen]; }
            else { for (int k=0;k<nT && ns.sLen>0;++k) for (int i=0;i<4 && ns.sLen>0;++i) if (ns.tLen[k]<40) ns.t[k][ns.tLen[k]++]=ns.stk[--ns.sLen]; }
            if (push(uid,ns,{SolverMove::Action::DrawStock})) goto done_niv;
        } else if (cur.redeals < maxRed) {
            State ns=cur;
            for (int k=nT-1;k>=0;--k) while (ns.tLen[k]>0) ns.stk[ns.sLen++]=ns.t[k][--ns.tLen[k]];
            if (ns.sLen > 0) { ++ns.redeals; refill(ns); if (push(uid,ns,{SolverMove::Action::DrawStock})) goto done_niv; }
        }
    }
done_niv:
    res.statesExplored = exp;
    res.solveTimeMs = std::chrono::duration<float,std::milli>(std::chrono::high_resolution_clock::now()-t0).count();
    return res;
}

SolveResult solveAcesAndKingsBoard(
    const SolitaireBoard& initialBoard,
    uint32_t maxStates,
    float timeoutMs,
    std::atomic<bool>* cancelSignal
) {
    auto t0 = std::chrono::high_resolution_clock::now();
    SolveResult res{};
    const auto& piles = initialBoard.piles();
    struct State { uint8_t fLen[8]{}, fTop[8]{}, fCnt=0; uint8_t r[2][13]{}, rLen[2]{}, t[4]{}, w[104]{}, wLen=0, stk[104]{}, sLen=0; };
    State init{};
    for (int f=0;f<8;++f) { init.fLen[f]=static_cast<uint8_t>(piles[2+f].cards.size()); init.fCnt+=init.fLen[f]; if (init.fLen[f]) init.fTop[f]=c2dRank(pack2dCard(piles[2+f].cards.back())); }
    for (int k=0;k<2;++k) for (const auto& c : piles[10+k].cards) init.r[k][init.rLen[k]++]=c2dRank(pack2dCard(c));
    for (int k=0;k<4;++k) if (!piles[12+k].cards.empty()) init.t[k]=c2dRank(pack2dCard(piles[12+k].cards.back()));
    for (const auto& c : piles[1].cards) init.w[init.wLen++]=c2dRank(pack2dCard(c));
    for (const auto& c : piles[0].cards) init.stk[init.sLen++]=c2dRank(pack2dCard(c));

    auto fndTarget = [](const State& s, uint8_t rk, int skipF = -1) -> int {
        for (int f=0;f<4;++f) if (f!=skipF && (s.fLen[f]==0?rk==1:rk==s.fTop[f]+1)) return f;
        for (int f=4;f<8;++f) if (f!=skipF && (s.fLen[f]==0?rk==13:rk+1==s.fTop[f])) return f;
        return -1;
    };
    auto scoreOf = [](const State& s) -> int {
        int et=0; for (int k=0;k<4;++k) if (!s.t[k]) ++et;
        return s.fCnt*500 - (s.rLen[0]+s.rLen[1])*30 + et*35 - s.sLen;
    };
    auto hashState = [](const State& s) -> uint64_t {
        uint64_t h=1469598103934665603ULL;
        h=fnvMix(h,(uint64_t(s.fCnt)<<16)|(s.wLen<<8)|s.sLen);
        for (int f=0;f<8;++f) h=fnvMix(h,s.fTop[f]);
        for (int k=0;k<2;++k) h=fnvMix(h,s.rLen[k]);
        for (int k=0;k<4;++k) h=fnvMix(h,s.t[k]);
        return h;
    };
    struct Node { State st; uint32_t parent; SolverMove mv; int score; };
    std::vector<Node> nodes; nodes.reserve(std::min<uint32_t>(maxStates, 32768));
    nodes.push_back({init, 0, {}, scoreOf(init)});
    auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
    std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp);
    pq.push(0);
    std::unordered_set<uint64_t> vis; vis.insert(hashState(init));
    auto push = [&](uint32_t pid, const State& ns, const SolverMove& mv) -> bool {
        if (!vis.insert(hashState(ns)).second) return false;
        uint32_t id=static_cast<uint32_t>(nodes.size());
        nodes.push_back({ns, pid, mv, scoreOf(ns)});
        if (ns.fCnt >= 104) {
            uint32_t cur=id; while(cur!=0){res.moves.push_back(nodes[cur].mv);cur=nodes[cur].parent;}
            std::reverse(res.moves.begin(),res.moves.end()); res.solved=true; return true;
        }
        pq.push(id); return false;
    };
    uint32_t exp=0;
    while (!pq.empty() && exp < maxStates) {
        if ((exp&1023)==0) {
            if (cancelSignal && cancelSignal->load(std::memory_order_relaxed)) break;
            if (std::chrono::duration<float,std::milli>(std::chrono::high_resolution_clock::now()-t0).count()>timeoutMs) break;
        }
        uint32_t uid=pq.top(); pq.pop(); ++exp;
        const State cur=nodes[uid].st;
        // Forced foundation promotions from reserve/tableau/waste (preferring reserve first)
        bool forced=false;
        for (int k=0;k<2 && !forced;++k) if (cur.rLen[k]) {
            uint8_t rk=cur.r[k][static_cast<uint8_t>(cur.rLen[k]-1)]; int ft=fndTarget(cur,rk);
            if (ft>=0) { State ns=cur; ns.fTop[ft]=rk; ++ns.fLen[ft]; ++ns.fCnt; --ns.rLen[k];
                if (push(uid,ns,{SolverMove::Action::MoveCards,static_cast<uint8_t>(10+k),static_cast<uint8_t>(cur.rLen[k]-1),static_cast<uint8_t>(2+ft)})) goto done_aak; forced=true; }
        }
        for (int k=0;k<4 && !forced;++k) if (cur.t[k]) {
            uint8_t rk=cur.t[k]; int ft=fndTarget(cur,rk);
            if (ft>=0) { State ns=cur; ns.fTop[ft]=rk; ++ns.fLen[ft]; ++ns.fCnt; ns.t[k]=0;
                if (push(uid,ns,{SolverMove::Action::MoveCards,static_cast<uint8_t>(12+k),0,static_cast<uint8_t>(2+ft)})) goto done_aak; forced=true; }
        }
        if (!forced && cur.wLen) {
            uint8_t rk=cur.w[static_cast<uint8_t>(cur.wLen-1)]; int ft=fndTarget(cur,rk);
            if (ft>=0) { State ns=cur; ns.fTop[ft]=rk; ++ns.fLen[ft]; ++ns.fCnt; --ns.wLen;
                if (push(uid,ns,{SolverMove::Action::MoveCards,1,static_cast<uint8_t>(cur.wLen-1),static_cast<uint8_t>(2+ft)})) goto done_aak; forced=true; }
        }
        if (forced) continue;
        // Waste -> empty tableau slot
        if (cur.wLen) {
            for (int k=0;k<4;++k) if (!cur.t[k]) {
                State ns=cur; ns.t[k]=ns.w[--ns.wLen];
                if (push(uid,ns,{SolverMove::Action::MoveCards,1,static_cast<uint8_t>(cur.wLen-1),static_cast<uint8_t>(12+k)})) goto done_aak;
                break;
            }
        }
        // Cross-foundation worrying (Up <-> Down)
        for (int f=0;f<8;++f) if (cur.fLen[f]>1) {
            uint8_t rk=cur.fTop[f];
            int ds=(f<4)?4:0, de=(f<4)?8:4;
            for (int d=ds;d<de;++d) {
                bool ok=(d<4)?(cur.fLen[d]==0?rk==1:rk==cur.fTop[d]+1):(cur.fLen[d]==0?rk==13:rk+1==cur.fTop[d]);
                if (!ok) continue;
                State ns=cur; ns.fTop[d]=rk; ++ns.fLen[d]; --ns.fLen[f];
                ns.fTop[f] = (f<4) ? (rk-1) : (rk+1);
                if (push(uid,ns,{SolverMove::Action::MoveCards,static_cast<uint8_t>(2+f),static_cast<uint8_t>(cur.fLen[f]-1),static_cast<uint8_t>(2+d)})) goto done_aak;
            }
        }
        if (cur.sLen) {
            State ns=cur; ns.w[ns.wLen++]=ns.stk[--ns.sLen];
            if (push(uid,ns,{SolverMove::Action::DrawStock})) goto done_aak;
        }
    }
done_aak:
    res.statesExplored = exp;
    res.solveTimeMs = std::chrono::duration<float,std::milli>(std::chrono::high_resolution_clock::now()-t0).count();
    return res;
}


SolveResult solveGranadaAndRosamundBoard(
    const SolitaireBoard& initialBoard,
    uint32_t maxStates,
    float timeoutMs,
    std::atomic<bool>* cancelSignal
) {
    auto t0 = std::chrono::high_resolution_clock::now();
    SolveResult res{};
    const std::string& gid = initialBoard.activeGameDef().id;
    const auto& piles = initialBoard.piles();

    if (gid == "granada") {
        struct State { uint8_t fTop[8]{}, fCnt=0, red=0; uint8_t r[8][24]{}, rLen[8]{}, w[104]{}, wLen=0, stk[104]{}, sLen=0; };
        State init{};
        for (int f=0;f<8;++f) { init.fCnt+=static_cast<uint8_t>(piles[f].cards.size()); if (!piles[f].cards.empty()) init.fTop[f]=pack2dCard(piles[f].cards.back()); }
        for (int k=0;k<8;++k) for (const auto& c : piles[8+k].cards) init.r[k][init.rLen[k]++]=pack2dCard(c);
        for (const auto& c : piles[16].cards) init.w[init.wLen++]=pack2dCard(c);
        for (const auto& c : piles[17].cards) init.stk[init.sLen++]=pack2dCard(c);
        auto wrapAdj = [](uint8_t a, uint8_t b) {
            if (c2dSuit(a)!=c2dSuit(b)) return false;
            uint8_t ra=c2dRank(a), rb=c2dRank(b);
            return ra==rb+1 || rb==ra+1 || (ra==1&&rb==13) || (ra==13&&rb==1);
        };
        auto fndT = [](const State& s, uint8_t c) -> int {
            uint8_t r=c2dRank(c), su=c2dSuit(c);
            for (int f=0;f<4;++f) if (c2dSuit(s.fTop[f])==su && r==c2dRank(s.fTop[f])+1) return f;
            for (int f=4;f<8;++f) if (c2dSuit(s.fTop[f])==su && r+1==c2dRank(s.fTop[f])) return f;
            return -1;
        };
        auto hashS = [](const State& s) -> uint64_t {
            uint64_t h=1469598103934665603ULL;
            h=fnvMix(h,(uint64_t(s.fCnt)<<18)|(s.red<<16)|(s.wLen<<8)|s.sLen);
            for (int k=0;k<8;++k) { h=fnvMix(h,0xFF00ULL|s.rLen[k]); for (int i=0;i<s.rLen[k];++i) h=fnvMix(h,s.r[k][i]); }
            if (s.wLen) h=fnvMix(h,s.w[s.wLen-1]);
            return h;
        };
        struct Node { State st; uint32_t parent; SolverMove mv; int score; };
        std::vector<Node> nodes; nodes.reserve(32768);
        nodes.push_back({init,0,{},init.fCnt*500});
        auto cmp=[&](uint32_t a,uint32_t b){return nodes[a].score<nodes[b].score;};
        std::priority_queue<uint32_t,std::vector<uint32_t>,decltype(cmp)> pq(cmp); pq.push(0);
        std::unordered_set<uint64_t> vis; vis.insert(hashS(init));
        auto push=[&](uint32_t pid,const State& ns,const SolverMove& mv)->bool{
            if(!vis.insert(hashS(ns)).second) return false;
            int sc=ns.fCnt*500+ns.red*80-ns.sLen;
            uint32_t id=static_cast<uint32_t>(nodes.size()); nodes.push_back({ns,pid,mv,sc});
            if(ns.fCnt>=104){uint32_t c=id;while(c){res.moves.push_back(nodes[c].mv);c=nodes[c].parent;}std::reverse(res.moves.begin(),res.moves.end());res.solved=true;return true;}
            pq.push(id); return false;
        };
        uint32_t exp=0;
        while(!pq.empty()&&exp<maxStates){
            if((exp&1023)==0&&((cancelSignal&&cancelSignal->load())||std::chrono::duration<float,std::milli>(std::chrono::high_resolution_clock::now()-t0).count()>timeoutMs)) break;
            uint32_t uid=pq.top();pq.pop();++exp; const State cur=nodes[uid].st;
            bool forced=false;
            for(int k=0;k<8&&!forced;++k) if(cur.rLen[k]){int ft=fndT(cur,cur.r[k][cur.rLen[k]-1]); if(ft>=0){State ns=cur;ns.fTop[ft]=ns.r[k][--ns.rLen[k]];++ns.fCnt;if(push(uid,ns,{SolverMove::Action::MoveCards,static_cast<uint8_t>(8+k),ns.rLen[k],static_cast<uint8_t>(ft)}))return res;forced=true;}}
            if(!forced&&cur.wLen){int ft=fndT(cur,cur.w[cur.wLen-1]); if(ft>=0){State ns=cur;ns.fTop[ft]=ns.w[--ns.wLen];++ns.fCnt;if(push(uid,ns,{SolverMove::Action::MoveCards,16,ns.wLen,static_cast<uint8_t>(ft)}))return res;forced=true;}}
            if(forced) continue;
            if(cur.wLen){
                for(int k=0;k<8;++k) if(cur.rLen[k]&&wrapAdj(cur.r[k][cur.rLen[k]-1],cur.w[cur.wLen-1])){
                    State ns=cur;ns.w[ns.wLen++]=ns.r[k][--ns.rLen[k]];
                    if(push(uid,ns,{SolverMove::Action::MoveCards,static_cast<uint8_t>(8+k),ns.rLen[k],16}))return res;
                }
            }
            for(int i=0;i<8;++i) if(cur.rLen[i]){
                for(int j=0;j<8;++j) if(i!=j&&cur.rLen[j]&&cur.rLen[j]<24&&wrapAdj(cur.r[i][cur.rLen[i]-1],cur.r[j][cur.rLen[j]-1])){
                    State ns=cur;ns.r[j][ns.rLen[j]++]=ns.r[i][--ns.rLen[i]];
                    if(push(uid,ns,{SolverMove::Action::MoveCards,static_cast<uint8_t>(8+i),ns.rLen[i],static_cast<uint8_t>(8+j)}))return res;
                }
            }
            if(cur.sLen){State ns=cur;ns.w[ns.wLen++]=ns.stk[--ns.sLen];if(push(uid,ns,{SolverMove::Action::DrawStock}))return res;}
            else if(cur.red<2&&cur.wLen){State ns=cur;while(ns.wLen)ns.stk[ns.sLen++]=ns.w[--ns.wLen];++ns.red;if(push(uid,ns,{SolverMove::Action::DrawStock}))return res;}
        }
        return res;
    }

    if (gid == "german_patience") {
        struct State { uint8_t p[8][13]{}, pLen[8]{}, tot=0, red=0, w[104]{}, wLen=0, stk[104]{}, sLen=0; };
        State init{};
        for(int k=0;k<8;++k){for(const auto& c:piles[k].cards)init.p[k][init.pLen[k]++]=c2dRank(pack2dCard(c));init.tot+=init.pLen[k];}
        for(const auto& c:piles[8].cards)init.w[init.wLen++]=c2dRank(pack2dCard(c));
        for(const auto& c:piles[9].cards)init.stk[init.sLen++]=c2dRank(pack2dCard(c));
        auto hashS=[](const State& s)->uint64_t{
            uint64_t h=1469598103934665603ULL;
            h=fnvMix(h,(uint64_t(s.tot)<<18)|(s.red<<16)|(s.wLen<<8)|s.sLen);
            for(int k=0;k<8;++k) h=fnvMix(h,(uint64_t(s.pLen[k])<<4)|(s.pLen[k]?s.p[k][s.pLen[k]-1]:0));
            return h;
        };
        struct Node{State st;uint32_t parent;SolverMove mv;int score;};
        std::vector<Node> nodes;nodes.reserve(32768);
        nodes.push_back({init,0,{},init.tot*500});
        auto cmp=[&](uint32_t a,uint32_t b){return nodes[a].score<nodes[b].score;};
        std::priority_queue<uint32_t,std::vector<uint32_t>,decltype(cmp)> pq(cmp);pq.push(0);
        std::unordered_set<uint64_t> vis;vis.insert(hashS(init));
        auto push=[&](uint32_t pid,const State& ns,const SolverMove& mv)->bool{
            if(!vis.insert(hashS(ns)).second)return false;
            int emp=0;for(int k=0;k<8;++k)if(!ns.pLen[k])++emp;
            int sc=ns.tot*500+emp*80+ns.red*100-ns.sLen;
            uint32_t id=static_cast<uint32_t>(nodes.size());nodes.push_back({ns,pid,mv,sc});
            if(ns.tot>=104){uint32_t c=id;while(c){res.moves.push_back(nodes[c].mv);c=nodes[c].parent;}std::reverse(res.moves.begin(),res.moves.end());res.solved=true;return true;}
            pq.push(id);return false;
        };
        uint32_t exp=0;
        while(!pq.empty()&&exp<maxStates){
            if((exp&1023)==0&&((cancelSignal&&cancelSignal->load())||std::chrono::duration<float,std::milli>(std::chrono::high_resolution_clock::now()-t0).count()>timeoutMs))break;
            uint32_t uid=pq.top();pq.pop();++exp;const State cur=nodes[uid].st;
            bool forced=false;
            if(cur.wLen){
                uint8_t rk=cur.w[cur.wLen-1];
                for(int k=0;k<8&&!forced;++k) if(cur.pLen[k]>0&&cur.pLen[k]<13&&rk==(cur.p[k][cur.pLen[k]-1]%13)+1){
                    State ns=cur;ns.p[k][ns.pLen[k]++]=ns.w[--ns.wLen];++ns.tot;
                    if(push(uid,ns,{SolverMove::Action::MoveCards,8,ns.wLen,static_cast<uint8_t>(k)}))return res;forced=true;
                }
                if(!forced) for(int k=0;k<8&&!forced;++k) if(cur.pLen[k]==0){
                    State ns=cur;ns.p[k][0]=ns.w[--ns.wLen];ns.pLen[k]=1;++ns.tot;
                    if(push(uid,ns,{SolverMove::Action::MoveCards,8,ns.wLen,static_cast<uint8_t>(k)}))return res;forced=true;
                }
            }
            if(forced)continue;
            for(int i=0;i<8;++i) if(cur.pLen[i]>1){
                uint8_t rk=cur.p[i][cur.pLen[i]-1];
                for(int j=0;j<8;++j) if(i!=j&&cur.pLen[j]<13&&(cur.pLen[j]==0||rk==(cur.p[j][cur.pLen[j]-1]%13)+1)){
                    State ns=cur;ns.p[j][ns.pLen[j]++]=ns.p[i][--ns.pLen[i]];
                    if(push(uid,ns,{SolverMove::Action::MoveCards,static_cast<uint8_t>(i),ns.pLen[i],static_cast<uint8_t>(j)}))return res;
                }
            }
            if(cur.sLen){State ns=cur;ns.w[ns.wLen++]=ns.stk[--ns.sLen];if(push(uid,ns,{SolverMove::Action::DrawStock}))return res;}
            else if(cur.red<1&&cur.wLen){State ns=cur;while(ns.wLen)ns.stk[ns.sLen++]=ns.w[--ns.wLen];++ns.red;if(push(uid,ns,{SolverMove::Action::DrawStock}))return res;}
        }
        return res;
    }

    if (gid == "rosamunds_bower") {
        struct State{uint8_t fTop=0,fCnt=0,g[8]{},w[3][40]{},wLen[3]{},act=0,kg[7]{},kgLen=0,stk[52]{},sLen=0,red=0;};
        State init{};
        init.fCnt=static_cast<uint8_t>(piles[0].cards.size()); if(init.fCnt)init.fTop=c2dRank(pack2dCard(piles[0].cards.back()));
        for(int k=0;k<8;++k) if(!piles[1+k].cards.empty())init.g[k]=c2dRank(pack2dCard(piles[1+k].cards.back()));
        for(int k=0;k<3;++k) for(const auto& c:piles[9+k].cards)init.w[k][init.wLen[k]++]=c2dRank(pack2dCard(c));
        if(!piles[12].cards.empty())init.act=c2dRank(pack2dCard(piles[12].cards.back()));
        for(const auto& c:piles[13].cards)init.kg[init.kgLen++]=c2dRank(pack2dCard(c));
        for(const auto& c:piles[14].cards)init.stk[init.sLen++]=c2dRank(pack2dCard(c));
        auto want=[](uint8_t top)->uint8_t{return top==1?13:top-1;};
        auto dist=[](uint8_t top,uint8_t r)->int{int d=(int(top)-int(r)+13)%13;return d==0?13:d;};
        auto hashS=[](const State& s)->uint64_t{
            uint64_t h=1469598103934665603ULL;
            h=fnvMix(h,(uint64_t(s.fCnt)<<16)|(s.act<<10)|(s.kgLen<<6)|(s.red<<4)|s.sLen);
            for(int k=0;k<8;++k)h=fnvMix(h,s.g[k]);
            for(int k=0;k<3;++k){h=fnvMix(h,0xFF00ULL|s.wLen[k]);for(int i=0;i<s.wLen[k];++i)h=fnvMix(h,s.w[k][i]);}
            return h;
        };
        struct Node{State st;uint32_t parent;SolverMove mv;int score;};
        std::vector<Node> nodes;nodes.reserve(32768);nodes.push_back({init,0,{},init.fCnt*500});
        auto cmp=[&](uint32_t a,uint32_t b){return nodes[a].score<nodes[b].score;};
        std::priority_queue<uint32_t,std::vector<uint32_t>,decltype(cmp)> pq(cmp);pq.push(0);
        std::unordered_set<uint64_t> vis;vis.insert(hashS(init));
        auto push=[&](uint32_t pid,const State& ns,const SolverMove& mv)->bool{
            if(!vis.insert(hashS(ns)).second)return false;
            int sc=ns.fCnt*600+ns.red*100-ns.sLen;
            for(int k=0;k<3;++k) for(int i=1;i<ns.wLen[k];++i){int d0=dist(ns.fTop,ns.w[k][i-1]),d1=dist(ns.fTop,ns.w[k][i]);sc+=(d1<=d0)?15:-(d1-d0)*12;}
            uint32_t id=static_cast<uint32_t>(nodes.size());nodes.push_back({ns,pid,mv,sc});
            if(ns.fCnt>=52){uint32_t c=id;while(c){res.moves.push_back(nodes[c].mv);c=nodes[c].parent;}std::reverse(res.moves.begin(),res.moves.end());res.solved=true;return true;}
            pq.push(id);return false;
        };
        uint32_t exp=0;
        while(!pq.empty()&&exp<maxStates){
            if((exp&1023)==0&&((cancelSignal&&cancelSignal->load())||std::chrono::duration<float,std::milli>(std::chrono::high_resolution_clock::now()-t0).count()>timeoutMs))break;
            uint32_t uid=pq.top();pq.pop();++exp;const State cur=nodes[uid].st;
            uint8_t wr=want(cur.fTop); bool forced=false;
            if(cur.act==wr){State ns=cur;ns.fTop=wr;++ns.fCnt;ns.act=0;if(push(uid,ns,{SolverMove::Action::MoveCards,12,0,0}))return res;forced=true;}
            for(int k=0;k<8&&!forced;++k) if(cur.g[k]==wr){State ns=cur;ns.fTop=wr;++ns.fCnt;ns.g[k]=ns.kgLen?ns.kg[--ns.kgLen]:0;if(push(uid,ns,{SolverMove::Action::MoveCards,static_cast<uint8_t>(1+k),0,0}))return res;forced=true;}
            for(int k=0;k<3&&!forced;++k) if(cur.wLen[k]&&cur.w[k][cur.wLen[k]-1]==wr){State ns=cur;ns.fTop=wr;++ns.fCnt;--ns.wLen[k];if(push(uid,ns,{SolverMove::Action::MoveCards,static_cast<uint8_t>(9+k),ns.wLen[k],0}))return res;forced=true;}
            if(forced)continue;
            if(cur.act==0){
                if(cur.sLen){State ns=cur;ns.act=ns.stk[--ns.sLen];if(push(uid,ns,{SolverMove::Action::DrawStock}))return res;}
                else if(cur.red<1&&(cur.wLen[0]+cur.wLen[1]+cur.wLen[2])>0){State ns=cur;for(int k=2;k>=0;--k)while(ns.wLen[k])ns.stk[ns.sLen++]=ns.w[k][--ns.wLen[k]];++ns.red;ns.act=ns.stk[--ns.sLen];if(push(uid,ns,{SolverMove::Action::DrawStock}))return res;}
            } else {
                bool se=false; for(int k=0;k<3;++k) if(cur.wLen[k]<40){if(!cur.wLen[k]){if(se)continue;se=true;}State ns=cur;ns.w[k][ns.wLen[k]++]=ns.act;ns.act=0;if(push(uid,ns,{SolverMove::Action::MoveCards,12,0,static_cast<uint8_t>(9+k)}))return res;}
            }
        }
        return res;
    }
    return res;
}


SolveResult solveBelvedereAndPlotBoard(
    const SolitaireBoard& initialBoard,
    uint32_t maxStates,
    float timeoutMs,
    std::atomic<bool>* cancelSignal
) {
    auto t0 = std::chrono::high_resolution_clock::now();
    SolveResult res{};
    const std::string& gid = initialBoard.activeGameDef().id;
    const auto& piles = initialBoard.piles();

    if (gid == "belvedere") {
        struct State{uint8_t fTop[4]{},fLen[4]{},fCnt=0,t[8][16]{},tLen[8]{},r[3][20]{},rLen[3]{},stk[52]{},sLen=0;};
        State init{};
        for(int f=0;f<4;++f){init.fLen[f]=static_cast<uint8_t>(piles[f].cards.size());init.fCnt+=init.fLen[f];if(init.fLen[f])init.fTop[f]=pack2dCard(piles[f].cards.back());}
        for(int k=0;k<8;++k)for(const auto& c:piles[4+k].cards)init.t[k][init.tLen[k]++]=pack2dCard(c);
        for(int k=0;k<3;++k)for(const auto& c:piles[12+k].cards)init.r[k][init.rLen[k]++]=pack2dCard(c);
        for(const auto& c:piles[15].cards)init.stk[init.sLen++]=pack2dCard(c);
        auto fndT=[](const State& s,uint8_t c)->int{uint8_t r=c2dRank(c),su=c2dSuit(c);for(int f=0;f<4;++f)if(s.fLen[f]==0?r==1:(c2dSuit(s.fTop[f])==su&&r==c2dRank(s.fTop[f])+1))return f;return -1;};
        auto hashS=[](const State& s)->uint64_t{uint64_t h=1469598103934665603ULL;h=fnvMix(h,(uint64_t(s.fCnt)<<8)|s.sLen);for(int k=0;k<8;++k){h=fnvMix(h,0xFF00ULL|s.tLen[k]);for(int i=0;i<s.tLen[k];++i)h=fnvMix(h,s.t[k][i]);}for(int k=0;k<3;++k){h=fnvMix(h,0xEE00ULL|s.rLen[k]);for(int i=0;i<s.rLen[k];++i)h=fnvMix(h,s.r[k][i]);}return h;};
        struct Node{State st;uint32_t parent;SolverMove mv;int score;};
        std::vector<Node> nodes;nodes.reserve(32768);nodes.push_back({init,0,{},init.fCnt*500});
        auto cmp=[&](uint32_t a,uint32_t b){return nodes[a].score<nodes[b].score;};
        std::priority_queue<uint32_t,std::vector<uint32_t>,decltype(cmp)> pq(cmp);pq.push(0);
        std::unordered_set<uint64_t> vis;vis.insert(hashS(init));
        auto push=[&](uint32_t pid,const State& ns,const SolverMove& mv)->bool{
            if(!vis.insert(hashS(ns)).second)return false;
            int sc=ns.fCnt*500-ns.sLen*5;
            uint32_t id=static_cast<uint32_t>(nodes.size());nodes.push_back({ns,pid,mv,sc});
            if(ns.fCnt>=52){uint32_t c=id;while(c){res.moves.push_back(nodes[c].mv);c=nodes[c].parent;}std::reverse(res.moves.begin(),res.moves.end());res.solved=true;return true;}
            pq.push(id);return false;
        };
        uint32_t exp=0;
        while(!pq.empty()&&exp<maxStates){
            if((exp&1023)==0&&((cancelSignal&&cancelSignal->load())||std::chrono::duration<float,std::milli>(std::chrono::high_resolution_clock::now()-t0).count()>timeoutMs))break;
            uint32_t uid=pq.top();pq.pop();++exp;const State cur=nodes[uid].st;
            bool forced=false;
            for(int k=0;k<8&&!forced;++k)if(cur.tLen[k]){int ft=fndT(cur,cur.t[k][cur.tLen[k]-1]);if(ft>=0){State ns=cur;ns.fTop[ft]=ns.t[k][--ns.tLen[k]];++ns.fLen[ft];++ns.fCnt;if(push(uid,ns,{SolverMove::Action::MoveCards,static_cast<uint8_t>(4+k),ns.tLen[k],static_cast<uint8_t>(ft)}))return res;forced=true;}}
            for(int k=0;k<3&&!forced;++k)if(cur.rLen[k]){int ft=fndT(cur,cur.r[k][cur.rLen[k]-1]);if(ft>=0){State ns=cur;ns.fTop[ft]=ns.r[k][--ns.rLen[k]];++ns.fLen[ft];++ns.fCnt;if(push(uid,ns,{SolverMove::Action::MoveCards,static_cast<uint8_t>(12+k),ns.rLen[k],static_cast<uint8_t>(ft)}))return res;forced=true;}}
            if(forced)continue;
            for(int i=0;i<8;++i)if(cur.tLen[i]){uint8_t ci=cur.t[i][cur.tLen[i]-1];for(int j=0;j<8;++j)if(i!=j&&cur.tLen[j]>0&&cur.tLen[j]<16&&c2dRank(cur.t[j][cur.tLen[j]-1])==c2dRank(ci)+1){State ns=cur;ns.t[j][ns.tLen[j]++]=ns.t[i][--ns.tLen[i]];if(push(uid,ns,{SolverMove::Action::MoveCards,static_cast<uint8_t>(4+i),ns.tLen[i],static_cast<uint8_t>(4+j)}))return res;}}
            for(int i=0;i<3;++i)if(cur.rLen[i]){uint8_t ci=cur.r[i][cur.rLen[i]-1];for(int j=0;j<8;++j)if(cur.tLen[j]>0&&cur.tLen[j]<16&&c2dRank(cur.t[j][cur.tLen[j]-1])==c2dRank(ci)+1){State ns=cur;ns.t[j][ns.tLen[j]++]=ns.r[i][--ns.rLen[i]];if(push(uid,ns,{SolverMove::Action::MoveCards,static_cast<uint8_t>(12+i),ns.rLen[i],static_cast<uint8_t>(4+j)}))return res;}}
            if(cur.sLen){State ns=cur;for(int k=0;k<3&&ns.sLen;++k)if(ns.rLen[k]<20)ns.r[k][ns.rLen[k]++]=ns.stk[--ns.sLen];if(push(uid,ns,{SolverMove::Action::DrawStock}))return res;}
        }
        return res;
    }

    if (gid == "algerian") {
        struct State{uint8_t fTop[8]{},fLen[8]{},fCnt=0,t[8][20]{},tLen[8]{},r[6][20]{},rLen[6]{},stk[80]{},sLen=0;};
        State init{};
        for(int f=0;f<8;++f){init.fLen[f]=static_cast<uint8_t>(piles[f].cards.size());init.fCnt+=init.fLen[f];if(init.fLen[f])init.fTop[f]=pack2dCard(piles[f].cards.back());}
        for(int k=0;k<8;++k)for(const auto& c:piles[8+k].cards)init.t[k][init.tLen[k]++]=pack2dCard(c);
        for(int k=0;k<6;++k)for(const auto& c:piles[16+k].cards)init.r[k][init.rLen[k]++]=pack2dCard(c);
        for(const auto& c:piles[22].cards)init.stk[init.sLen++]=pack2dCard(c);
        auto suitT=[](const State& s,int fs,int fe,uint8_t su){for(int f=fs;f<=fe;++f)if(s.fLen[f]&&c2dSuit(s.fTop[f])==su)return true;return false;};
        auto fndT=[&](const State& s,uint8_t c)->int{uint8_t r=c2dRank(c),su=c2dSuit(c);for(int f=0;f<4;++f)if(s.fLen[f]==0?(r==1&&!suitT(s,0,3,su)):(c2dSuit(s.fTop[f])==su&&r==c2dRank(s.fTop[f])+1))return f;for(int f=4;f<8;++f)if(s.fLen[f]==0?(r==13&&!suitT(s,4,7,su)):(c2dSuit(s.fTop[f])==su&&r+1==c2dRank(s.fTop[f])))return f;return -1;};
        auto wrapAdj=[](uint8_t a,uint8_t b){if(c2dSuit(a)!=c2dSuit(b))return false;uint8_t ra=c2dRank(a),rb=c2dRank(b);return ra==rb+1||rb==ra+1||(ra==1&&rb==13)||(ra==13&&rb==1);};
        auto hashS=[](const State& s)->uint64_t{uint64_t h=1469598103934665603ULL;h=fnvMix(h,(uint64_t(s.fCnt)<<8)|s.sLen);for(int k=0;k<8;++k){h=fnvMix(h,0xFF00ULL|s.tLen[k]);for(int i=0;i<s.tLen[k];++i)h=fnvMix(h,s.t[k][i]);}for(int k=0;k<6;++k){h=fnvMix(h,0xEE00ULL|s.rLen[k]);if(s.rLen[k])h=fnvMix(h,s.r[k][s.rLen[k]-1]);}return h;};
        struct Node{State st;uint32_t parent;SolverMove mv;int score;};
        std::vector<Node> nodes;nodes.reserve(32768);nodes.push_back({init,0,{},init.fCnt*500});
        auto cmp=[&](uint32_t a,uint32_t b){return nodes[a].score<nodes[b].score;};
        std::priority_queue<uint32_t,std::vector<uint32_t>,decltype(cmp)> pq(cmp);pq.push(0);
        std::unordered_set<uint64_t> vis;vis.insert(hashS(init));
        auto push=[&](uint32_t pid,const State& ns,const SolverMove& mv)->bool{
            if(!vis.insert(hashS(ns)).second)return false;
            int et=0;for(int k=0;k<8;++k)if(!ns.tLen[k])++et;
            int rc=0;for(int k=0;k<6;++k)rc+=ns.rLen[k];
            int sc=ns.fCnt*600+et*40-rc*15-ns.sLen*2;
            uint32_t id=static_cast<uint32_t>(nodes.size());nodes.push_back({ns,pid,mv,sc});
            if(ns.fCnt>=104){uint32_t c=id;while(c){res.moves.push_back(nodes[c].mv);c=nodes[c].parent;}std::reverse(res.moves.begin(),res.moves.end());res.solved=true;return true;}
            pq.push(id);return false;
        };
        uint32_t exp=0;
        while(!pq.empty()&&exp<maxStates){
            if((exp&1023)==0&&((cancelSignal&&cancelSignal->load())||std::chrono::duration<float,std::milli>(std::chrono::high_resolution_clock::now()-t0).count()>timeoutMs))break;
            uint32_t uid=pq.top();pq.pop();++exp;const State cur=nodes[uid].st;
            bool forced=false;
            for(int k=0;k<8&&!forced;++k)if(cur.tLen[k]){int ft=fndT(cur,cur.t[k][cur.tLen[k]-1]);if(ft>=0){State ns=cur;ns.fTop[ft]=ns.t[k][--ns.tLen[k]];++ns.fLen[ft];++ns.fCnt;if(push(uid,ns,{SolverMove::Action::MoveCards,static_cast<uint8_t>(8+k),ns.tLen[k],static_cast<uint8_t>(ft)}))return res;forced=true;}}
            for(int k=0;k<6&&!forced;++k)if(cur.rLen[k]){int ft=fndT(cur,cur.r[k][cur.rLen[k]-1]);if(ft>=0){State ns=cur;ns.fTop[ft]=ns.r[k][--ns.rLen[k]];++ns.fLen[ft];++ns.fCnt;if(push(uid,ns,{SolverMove::Action::MoveCards,static_cast<uint8_t>(16+k),ns.rLen[k],static_cast<uint8_t>(ft)}))return res;forced=true;}}
            if(forced)continue;
            for(int i=0;i<6;++i)if(cur.rLen[i]){uint8_t ci=cur.r[i][cur.rLen[i]-1];bool se=false;for(int j=0;j<8;++j)if(cur.tLen[j]<20){if(!cur.tLen[j]){if(se)continue;se=true;}else if(!wrapAdj(ci,cur.t[j][cur.tLen[j]-1]))continue;State ns=cur;ns.t[j][ns.tLen[j]++]=ns.r[i][--ns.rLen[i]];if(push(uid,ns,{SolverMove::Action::MoveCards,static_cast<uint8_t>(16+i),ns.rLen[i],static_cast<uint8_t>(8+j)}))return res;}}
            for(int i=0;i<8;++i)if(cur.tLen[i]>1){uint8_t ci=cur.t[i][cur.tLen[i]-1];bool se=false;for(int j=0;j<8;++j)if(i!=j&&cur.tLen[j]<20){if(!cur.tLen[j]){if(se)continue;se=true;}else if(!wrapAdj(ci,cur.t[j][cur.tLen[j]-1]))continue;State ns=cur;ns.t[j][ns.tLen[j]++]=ns.t[i][--ns.tLen[i]];if(push(uid,ns,{SolverMove::Action::MoveCards,static_cast<uint8_t>(8+i),ns.tLen[i],static_cast<uint8_t>(8+j)}))return res;}}
            if(cur.sLen){
                State ns=cur;
                if(ns.sLen<=8){for(int k=0;k<8&&ns.sLen;++k)if(ns.tLen[k]<20)ns.t[k][ns.tLen[k]++]=ns.stk[--ns.sLen];}
                else{for(int k=0;k<6&&ns.sLen;++k)for(int q=0;q<2&&ns.sLen;++q)if(ns.rLen[k]<20)ns.r[k][ns.rLen[k]++]=ns.stk[--ns.sLen];}
                if(push(uid,ns,{SolverMove::Action::DrawStock}))return res;
            }
        }
        return res;
    }

    if (gid == "british_square") {
        struct State{uint8_t fLen[4]{},fCnt=0,t[16][16]{},tLen[16]{},w[104]{},wLen=0,stk[104]{},sLen=0;};
        State init{};
        for(int f=0;f<4;++f){init.fLen[f]=static_cast<uint8_t>(piles[f].cards.size());init.fCnt+=init.fLen[f];}
        for(int k=0;k<16;++k)for(const auto& c:piles[4+k].cards)init.t[k][init.tLen[k]++]=pack2dCard(c);
        for(const auto& c:piles[20].cards)init.w[init.wLen++]=pack2dCard(c);
        for(const auto& c:piles[21].cards)init.stk[init.sLen++]=pack2dCard(c);
        auto refill=[](State& s){for(int k=0;k<16;++k)if(!s.tLen[k]){if(s.wLen)s.t[k][s.tLen[k]++]=s.w[--s.wLen];else if(s.sLen)s.t[k][s.tLen[k]++]=s.stk[--s.sLen];}};
        auto fndT=[](const State& s,uint8_t c)->int{uint8_t r=c2dRank(c),su=c2dSuit(c);uint8_t fl=s.fLen[su];if(fl>=26)return -1;uint8_t want=(fl<13)?(fl+1):(26-fl);return r==want?su:-1;};
        auto canT=[](const uint8_t* p,uint8_t l,uint8_t c){if(l==0)return true;if(l>=16||c2dSuit(p[l-1])!=c2dSuit(c))return false;uint8_t r=c2dRank(c),tr=c2dRank(p[l-1]);if(l==1)return r==tr+1||r+1==tr;return (tr>c2dRank(p[l-2]))?(r==tr+1):(r+1==tr);};
        auto hashS=[](const State& s)->uint64_t{uint64_t h=1469598103934665603ULL;h=fnvMix(h,(uint64_t(s.fCnt)<<16)|(s.wLen<<8)|s.sLen);for(int k=0;k<16;++k){h=fnvMix(h,0xFF00ULL|s.tLen[k]);for(int i=0;i<s.tLen[k];++i)h=fnvMix(h,s.t[k][i]);}return h;};
        struct Node{State st;uint32_t parent;SolverMove mv;int score;};
        std::vector<Node> nodes;nodes.reserve(32768);nodes.push_back({init,0,{},init.fCnt*500});
        auto cmp=[&](uint32_t a,uint32_t b){return nodes[a].score<nodes[b].score;};
        std::priority_queue<uint32_t,std::vector<uint32_t>,decltype(cmp)> pq(cmp);pq.push(0);
        std::unordered_set<uint64_t> vis;vis.insert(hashS(init));
        auto push=[&](uint32_t pid,const State& ns,const SolverMove& mv)->bool{
            if(!vis.insert(hashS(ns)).second)return false;
            int sc=ns.fCnt*600-ns.sLen*2;
            uint32_t id=static_cast<uint32_t>(nodes.size());nodes.push_back({ns,pid,mv,sc});
            if(ns.fCnt>=104){uint32_t c=id;while(c){res.moves.push_back(nodes[c].mv);c=nodes[c].parent;}std::reverse(res.moves.begin(),res.moves.end());res.solved=true;return true;}
            pq.push(id);return false;
        };
        uint32_t exp=0;
        while(!pq.empty()&&exp<maxStates){
            if((exp&1023)==0&&((cancelSignal&&cancelSignal->load())||std::chrono::duration<float,std::milli>(std::chrono::high_resolution_clock::now()-t0).count()>timeoutMs))break;
            uint32_t uid=pq.top();pq.pop();++exp;const State cur=nodes[uid].st;
            bool forced=false;
            for(int k=0;k<16&&!forced;++k)if(cur.tLen[k]){int ft=fndT(cur,cur.t[k][cur.tLen[k]-1]);if(ft>=0){State ns=cur;--ns.tLen[k];++ns.fLen[ft];++ns.fCnt;refill(ns);if(push(uid,ns,{SolverMove::Action::MoveCards,static_cast<uint8_t>(4+k),static_cast<uint8_t>(cur.tLen[k]-1),static_cast<uint8_t>(ft)}))return res;forced=true;}}
            if(!forced&&cur.wLen){int ft=fndT(cur,cur.w[cur.wLen-1]);if(ft>=0){State ns=cur;--ns.wLen;++ns.fLen[ft];++ns.fCnt;if(push(uid,ns,{SolverMove::Action::MoveCards,20,static_cast<uint8_t>(cur.wLen-1),static_cast<uint8_t>(ft)}))return res;forced=true;}}
            if(forced)continue;
            if(cur.wLen){uint8_t c=cur.w[cur.wLen-1];for(int j=0;j<16;++j)if(cur.tLen[j]>0&&canT(cur.t[j],cur.tLen[j],c)){State ns=cur;ns.t[j][ns.tLen[j]++]=ns.w[--ns.wLen];if(push(uid,ns,{SolverMove::Action::MoveCards,20,ns.wLen,static_cast<uint8_t>(4+j)}))return res;}}
            for(int i=0;i<16;++i)if(cur.tLen[i]){uint8_t c=cur.t[i][cur.tLen[i]-1];for(int j=0;j<16;++j)if(i!=j&&cur.tLen[j]>0&&canT(cur.t[j],cur.tLen[j],c)){State ns=cur;ns.t[j][ns.tLen[j]++]=ns.t[i][--ns.tLen[i]];refill(ns);if(push(uid,ns,{SolverMove::Action::MoveCards,static_cast<uint8_t>(4+i),static_cast<uint8_t>(cur.tLen[i]-1),static_cast<uint8_t>(4+j)}))return res;}}
            if(cur.sLen){State ns=cur;ns.w[ns.wLen++]=ns.stk[--ns.sLen];if(push(uid,ns,{SolverMove::Action::DrawStock}))return res;}
        }
        return res;
    }

    if (gid == "the_plot") {
        struct State{uint8_t fLen[8]{},fTop[8]{},fCnt=0,base=1,t[12][20]{},tLen[12]{},res[13]{},rLen=0,w[104]{},wLen=0,stk[104]{},sLen=0;};
        State init{};
        for(int f=0;f<8;++f){init.fLen[f]=static_cast<uint8_t>(piles[f].cards.size());init.fCnt+=init.fLen[f];if(init.fLen[f])init.fTop[f]=c2dRank(pack2dCard(piles[f].cards.back()));}
        if(!piles[0].cards.empty())init.base=c2dRank(pack2dCard(piles[0].cards[0]));
        for(int k=0;k<12;++k)for(const auto& c:piles[8+k].cards)init.t[k][init.tLen[k]++]=c2dRank(pack2dCard(c));
        for(const auto& c:piles[20].cards)init.res[init.rLen++]=c2dRank(pack2dCard(c));
        for(const auto& c:piles[21].cards)init.w[init.wLen++]=c2dRank(pack2dCard(c));
        for(const auto& c:piles[22].cards)init.stk[init.sLen++]=c2dRank(pack2dCard(c));
        auto fndT=[](const State& s,uint8_t rk)->int{int lim=(s.fLen[0]<13)?1:8;for(int f=0;f<lim;++f){if(s.fLen[f]>=13)continue;if(s.fLen[f]==0?rk==s.base:rk==(s.fTop[f]%13)+1)return f;}return -1;};
        auto hashS=[](const State& s)->uint64_t{uint64_t h=1469598103934665603ULL;h=fnvMix(h,(uint64_t(s.fCnt)<<20)|(s.rLen<<16)|(s.wLen<<8)|s.sLen);for(int f=0;f<8;++f)h=fnvMix(h,s.fLen[f]);for(int k=0;k<12;++k){h=fnvMix(h,0xFF00ULL|s.tLen[k]);for(int i=0;i<s.tLen[k];++i)h=fnvMix(h,s.t[k][i]);}return h;};
        struct Node{State st;uint32_t parent;SolverMove mv;int score;};
        std::vector<Node> nodes;nodes.reserve(32768);nodes.push_back({init,0,{},init.fCnt*500});
        auto cmp=[&](uint32_t a,uint32_t b){return nodes[a].score<nodes[b].score;};
        std::priority_queue<uint32_t,std::vector<uint32_t>,decltype(cmp)> pq(cmp);pq.push(0);
        std::unordered_set<uint64_t> vis;vis.insert(hashS(init));
        auto push=[&](uint32_t pid,const State& ns,const SolverMove& mv)->bool{
            if(!vis.insert(hashS(ns)).second)return false;
            int sc=ns.fCnt*600+ns.fLen[0]*200-ns.rLen*35-ns.sLen*2;
            uint32_t id=static_cast<uint32_t>(nodes.size());nodes.push_back({ns,pid,mv,sc});
            if(ns.fCnt>=104){uint32_t c=id;while(c){res.moves.push_back(nodes[c].mv);c=nodes[c].parent;}std::reverse(res.moves.begin(),res.moves.end());res.solved=true;return true;}
            pq.push(id);return false;
        };
        uint32_t exp=0;
        while(!pq.empty()&&exp<maxStates){
            if((exp&1023)==0&&((cancelSignal&&cancelSignal->load())||std::chrono::duration<float,std::milli>(std::chrono::high_resolution_clock::now()-t0).count()>timeoutMs))break;
            uint32_t uid=pq.top();pq.pop();++exp;const State cur=nodes[uid].st;
            bool forced=false;
            if(cur.rLen){int ft=fndT(cur,cur.res[cur.rLen-1]);if(ft>=0){State ns=cur;ns.fTop[ft]=ns.res[--ns.rLen];++ns.fLen[ft];++ns.fCnt;if(push(uid,ns,{SolverMove::Action::MoveCards,20,ns.rLen,static_cast<uint8_t>(ft)}))return res;forced=true;}}
            for(int k=0;k<12&&!forced;++k)if(cur.tLen[k]){int ft=fndT(cur,cur.t[k][cur.tLen[k]-1]);if(ft>=0){State ns=cur;ns.fTop[ft]=ns.t[k][--ns.tLen[k]];++ns.fLen[ft];++ns.fCnt;if(push(uid,ns,{SolverMove::Action::MoveCards,static_cast<uint8_t>(8+k),ns.tLen[k],static_cast<uint8_t>(ft)}))return res;forced=true;}}
            if(!forced&&cur.wLen){int ft=fndT(cur,cur.w[cur.wLen-1]);if(ft>=0){State ns=cur;ns.fTop[ft]=ns.w[--ns.wLen];++ns.fLen[ft];++ns.fCnt;if(push(uid,ns,{SolverMove::Action::MoveCards,21,ns.wLen,static_cast<uint8_t>(ft)}))return res;forced=true;}}
            if(forced)continue;
            if(cur.wLen){
                uint8_t rk=cur.w[cur.wLen-1]; bool se=false;
                for(int j=0;j<12;++j)if(cur.tLen[j]<20){
                    if(!cur.tLen[j]){if(se)continue;se=true;}
                    else{uint8_t tr=cur.t[j][cur.tLen[j]-1];if(rk!=(tr==1?13:tr-1))continue;}
                    State ns=cur;ns.t[j][ns.tLen[j]++]=ns.w[--ns.wLen];
                    if(push(uid,ns,{SolverMove::Action::MoveCards,21,ns.wLen,static_cast<uint8_t>(8+j)}))return res;
                }
            }
            for(int i=0;i<12;++i)if(cur.tLen[i]){
                uint8_t rk=cur.t[i][cur.tLen[i]-1];
                for(int j=0;j<12;++j)if(i!=j&&cur.tLen[j]>0&&cur.tLen[j]<20){
                    uint8_t tr=cur.t[j][cur.tLen[j]-1];if(rk!=(tr==1?13:tr-1))continue;
                    State ns=cur;ns.t[j][ns.tLen[j]++]=ns.t[i][--ns.tLen[i]];
                    if(push(uid,ns,{SolverMove::Action::MoveCards,static_cast<uint8_t>(8+i),ns.tLen[i],static_cast<uint8_t>(8+j)}))return res;
                }
            }
            if(cur.sLen){State ns=cur;ns.w[ns.wLen++]=ns.stk[--ns.sLen];if(push(uid,ns,{SolverMove::Action::DrawStock}))return res;}
        }
        return res;
    }

    if (gid == "carthage" || gid == "casket") {
        const bool isCsk = (gid == "casket");
        const int nR = isCsk ? 5 : 6;
        struct State{uint8_t fTop[8]{},fLen[8]{},fCnt=0,t[8][24]{},tLen[8]{},r[6][12]{},rLen[6]{},jw[13]{},jLen=0,w[104]{},wLen=0,stk[104]{},sLen=0;};
        State init{};
        for(int f=0;f<8;++f){init.fLen[f]=static_cast<uint8_t>(piles[f].cards.size());init.fCnt+=init.fLen[f];if(init.fLen[f])init.fTop[f]=pack2dCard(piles[f].cards.back());}
        for(int k=0;k<8;++k)for(const auto& c:piles[8+k].cards)init.t[k][init.tLen[k]++]=pack2dCard(c);
        for(int k=0;k<nR;++k)for(const auto& c:piles[16+k].cards)init.r[k][init.rLen[k]++]=pack2dCard(c);
        if(isCsk)for(const auto& c:piles[21].cards)init.jw[init.jLen++]=pack2dCard(c);
        for(const auto& c:piles[22].cards)init.w[init.wLen++]=pack2dCard(c);
        for(const auto& c:piles[23].cards)init.stk[init.sLen++]=pack2dCard(c);
        auto refill=[&](State& s){if(!isCsk)return;for(int k=0;k<5&&s.jLen;++k)if(!s.rLen[k])s.r[k][s.rLen[k]++]=s.jw[--s.jLen];};
        auto fndT=[](const State& s,uint8_t c)->int{uint8_t r=c2dRank(c),su=c2dSuit(c);for(int f=0;f<8;++f)if(s.fLen[f]==0?r==1:(c2dSuit(s.fTop[f])==su&&r==c2dRank(s.fTop[f])+1))return f;return -1;};
        auto canTD=[](uint8_t ci,uint8_t cj){return c2dSuit(ci)==c2dSuit(cj)&&c2dRank(cj)==c2dRank(ci)+1;};
        auto hashS=[&](const State& s)->uint64_t{uint64_t h=1469598103934665603ULL;h=fnvMix(h,(uint64_t(s.fCnt)<<20)|(s.jLen<<16)|(s.wLen<<8)|s.sLen);for(int k=0;k<8;++k){h=fnvMix(h,0xFF00ULL|s.tLen[k]);for(int i=0;i<s.tLen[k];++i)h=fnvMix(h,s.t[k][i]);}for(int k=0;k<nR;++k){h=fnvMix(h,0xEE00ULL|s.rLen[k]);if(s.rLen[k])h=fnvMix(h,s.r[k][s.rLen[k]-1]);}return h;};
        struct Node{State st;uint32_t parent;SolverMove mv;int score;};
        std::vector<Node> nodes;nodes.reserve(32768);nodes.push_back({init,0,{},init.fCnt*600});
        auto cmp=[&](uint32_t a,uint32_t b){return nodes[a].score<nodes[b].score;};
        std::priority_queue<uint32_t,std::vector<uint32_t>,decltype(cmp)> pq(cmp);pq.push(0);
        std::unordered_set<uint64_t> vis;vis.insert(hashS(init));
        auto push=[&](uint32_t pid,const State& ns,const SolverMove& mv)->bool{
            if(!vis.insert(hashS(ns)).second)return false;
            int sc=ns.fCnt*700-ns.jLen*40-ns.sLen*2;
            for(int k=0;k<8;++k){
                if(!ns.tLen[k]) sc+=75;
                else for(int i=1;i<ns.tLen[k];++i) if(canTD(ns.t[k][i],ns.t[k][i-1])) sc+=45;
            }
            for(int k=0;k<nR;++k){
                if(!ns.rLen[k]) sc+=65;
                else sc-=int(ns.rLen[k])*18;
            }
            uint32_t id=static_cast<uint32_t>(nodes.size());nodes.push_back({ns,pid,mv,sc});
            if(ns.fCnt>=104){uint32_t c=id;while(c){res.moves.push_back(nodes[c].mv);c=nodes[c].parent;}std::reverse(res.moves.begin(),res.moves.end());res.solved=true;return true;}
            pq.push(id);return false;
        };
        uint32_t exp=0;
        while(!pq.empty()&&exp<maxStates){
            if((exp&1023)==0&&((cancelSignal&&cancelSignal->load())||std::chrono::duration<float,std::milli>(std::chrono::high_resolution_clock::now()-t0).count()>timeoutMs))break;
            uint32_t uid=pq.top();pq.pop();++exp;const State cur=nodes[uid].st;
            bool forced=false;
            for(int k=0;k<nR&&!forced;++k)if(cur.rLen[k]){int ft=fndT(cur,cur.r[k][cur.rLen[k]-1]);if(ft>=0){State ns=cur;ns.fTop[ft]=ns.r[k][--ns.rLen[k]];++ns.fLen[ft];++ns.fCnt;refill(ns);if(push(uid,ns,{SolverMove::Action::MoveCards,static_cast<uint8_t>(16+k),static_cast<uint8_t>(cur.rLen[k]-1),static_cast<uint8_t>(ft)})){res.statesExplored=exp;return res;}forced=true;}}
            for(int k=0;k<8&&!forced;++k)if(cur.tLen[k]){int ft=fndT(cur,cur.t[k][cur.tLen[k]-1]);if(ft>=0){State ns=cur;ns.fTop[ft]=ns.t[k][--ns.tLen[k]];++ns.fLen[ft];++ns.fCnt;if(push(uid,ns,{SolverMove::Action::MoveCards,static_cast<uint8_t>(8+k),ns.tLen[k],static_cast<uint8_t>(ft)})){res.statesExplored=exp;return res;}forced=true;}}
            if(!forced&&cur.wLen){int ft=fndT(cur,cur.w[cur.wLen-1]);if(ft>=0){State ns=cur;ns.fTop[ft]=ns.w[--ns.wLen];++ns.fLen[ft];++ns.fCnt;if(push(uid,ns,{SolverMove::Action::MoveCards,22,ns.wLen,static_cast<uint8_t>(ft)})){res.statesExplored=exp;return res;}forced=true;}}
            if(forced)continue;
            const bool canUseFreeR = (!isCsk || cur.jLen == 0);
            int firstEmptyR = -1;
            if(canUseFreeR) for(int k=0;k<nR;++k) if(!cur.rLen[k]){firstEmptyR=k;break;}
            for(int i=0;i<nR;++i)if(cur.rLen[i]){
                uint8_t ci=cur.r[i][cur.rLen[i]-1]; bool se=false;
                for(int j=0;j<8;++j)if(cur.tLen[j]<24){if(!cur.tLen[j]){if(se)continue;se=true;}else if(!canTD(ci,cur.t[j][cur.tLen[j]-1]))continue;State ns=cur;ns.t[j][ns.tLen[j]++]=ns.r[i][--ns.rLen[i]];refill(ns);if(push(uid,ns,{SolverMove::Action::MoveCards,static_cast<uint8_t>(16+i),static_cast<uint8_t>(cur.rLen[i]-1),static_cast<uint8_t>(8+j)})){res.statesExplored=exp;return res;}}
                if(firstEmptyR>=0 && cur.rLen[i]>1){State ns=cur;ns.r[firstEmptyR][0]=ns.r[i][--ns.rLen[i]];ns.rLen[firstEmptyR]=1;if(push(uid,ns,{SolverMove::Action::MoveCards,static_cast<uint8_t>(16+i),static_cast<uint8_t>(cur.rLen[i]-1),static_cast<uint8_t>(16+firstEmptyR)})){res.statesExplored=exp;return res;}}
            }
            if(cur.wLen){
                uint8_t ci=cur.w[cur.wLen-1]; bool se=false;
                for(int j=0;j<8;++j)if(cur.tLen[j]<24){if(!cur.tLen[j]){if(se)continue;se=true;}else if(!canTD(ci,cur.t[j][cur.tLen[j]-1]))continue;State ns=cur;ns.t[j][ns.tLen[j]++]=ns.w[--ns.wLen];if(push(uid,ns,{SolverMove::Action::MoveCards,22,ns.wLen,static_cast<uint8_t>(8+j)})){res.statesExplored=exp;return res;}}
                if(firstEmptyR>=0){State ns=cur;ns.r[firstEmptyR][0]=ns.w[--ns.wLen];ns.rLen[firstEmptyR]=1;if(push(uid,ns,{SolverMove::Action::MoveCards,22,ns.wLen,static_cast<uint8_t>(16+firstEmptyR)})){res.statesExplored=exp;return res;}}
            }
            for(int i=0;i<8;++i)if(cur.tLen[i]>0){
                uint8_t ci=cur.t[i][cur.tLen[i]-1]; bool se=false;
                for(int j=0;j<8;++j)if(i!=j&&cur.tLen[j]<24){if(!cur.tLen[j]){if(se||cur.tLen[i]==1)continue;se=true;}else if(!canTD(ci,cur.t[j][cur.tLen[j]-1]))continue;State ns=cur;ns.t[j][ns.tLen[j]++]=ns.t[i][--ns.tLen[i]];if(push(uid,ns,{SolverMove::Action::MoveCards,static_cast<uint8_t>(8+i),ns.tLen[i],static_cast<uint8_t>(8+j)})){res.statesExplored=exp;return res;}}
                if(firstEmptyR>=0 && cur.tLen[i]>1){State ns=cur;ns.r[firstEmptyR][0]=ns.t[i][--ns.tLen[i]];ns.rLen[firstEmptyR]=1;if(push(uid,ns,{SolverMove::Action::MoveCards,static_cast<uint8_t>(8+i),ns.tLen[i],static_cast<uint8_t>(16+firstEmptyR)})){res.statesExplored=exp;return res;}}
            }
            if(cur.sLen){State ns=cur;ns.w[ns.wLen++]=ns.stk[--ns.sLen];if(push(uid,ns,{SolverMove::Action::DrawStock})){res.statesExplored=exp;return res;}}
        }
        res.statesExplored=exp;
        return res;
    }
    return res;
}


SolveResult solveFinalNineBoard(
    const SolitaireBoard& initialBoard,
    uint32_t maxStates,
    float timeoutMs,
    std::atomic<bool>* cancelSignal
) {
    auto t0 = std::chrono::high_resolution_clock::now();
    SolveResult res{};
    const std::string& gid = initialBoard.activeGameDef().id;
    const auto& piles = initialBoard.piles();
    auto isRedC = [](uint8_t c) noexcept -> bool {
        return isRedSuit(static_cast<Suit>(c2dSuit(c & 0x7F)));
    };

    // --- Devil's Grip & Virginia Reel ---
    if (gid == "devils_grip" || gid == "virginia_reel") {
        const bool isDG = (gid == "devils_grip");
        const size_t needPiles = isDG ? 27u : 34u;
        if (piles.size() < needPiles) return res;
        uint8_t g[24][8]{}, gLen[24]{};
        for (int z = 0; z < 24; ++z) for (const auto& c : piles[z].cards) if (gLen[z] < 8) g[z][gLen[z]++] = pack2dCard(c);
        uint8_t w[104]{}, stk[104]{}, r[8][16]{}, rLen[8]{};
        int wLen = 0, sLen = 0, red = 0, progressInPass = 0;
        if (isDG) {
            for (const auto& c : piles[25].cards) if (wLen < 104) w[wLen++] = pack2dCard(c);
            for (const auto& c : piles[26].cards) if (sLen < 104) stk[sLen++] = pack2dCard(c);
        } else {
            for (int k = 0; k < 8; ++k) for (const auto& c : piles[25 + k].cards) if (rLen[k] < 16) r[k][rLen[k]++] = pack2dCard(c);
            for (const auto& c : piles[33].cards) if (sLen < 104) stk[sLen++] = pack2dCard(c);
        }
        auto refillDG = [&]() {
            if (!isDG) return;
            for (int z = 0; z < 24; ++z) if (gLen[z] == 0) {
                if (wLen > 0) g[z][gLen[z]++] = w[--wLen];
                else if (sLen > 0) g[z][gLen[z]++] = stk[--sLen];
            }
        };
        auto isBase = [&](int z) -> bool { return gLen[z] > 0 && c2dRank(g[z][0]) == (z / 8) + 2; };
        auto isWin = [&]() -> bool {
            for (int z = 0; z < 24; ++z) if (gLen[z] != 4 || c2dRank(g[z][0]) != (z / 8) + 2) return false;
            return true;
        };
        std::vector<SolverMove> moves; moves.reserve(256);
        for (int step = 0; step < 3000; ++step) {
            if (isWin()) { res.solved = true; res.moves = std::move(moves); res.statesExplored = static_cast<uint32_t>(step); return res; }
            bool moved = false;
            // 1. Build +3 in suit from non-base grid pile onto grid stack (whole-stack in DG, single onto base-matched in VR)
            for (int fz = 0; fz < 24 && !moved; ++fz) {
                if (gLen[fz] == 0 || isBase(fz) || (!isDG && gLen[fz] != 1)) continue;
                uint8_t c = g[fz][0];
                for (int tz = 0; tz < 24 && !moved; ++tz) {
                    if (tz == fz || gLen[tz] == 0 || gLen[fz] + gLen[tz] > 4) continue;
                    if (!isDG && !isBase(tz)) continue;
                    uint8_t tc = g[tz][gLen[tz] - 1];
                    if (c2dSuit(c) == c2dSuit(tc) && c2dRank(c) == c2dRank(tc) + 3) {
                        for (int m = 0; m < gLen[fz]; ++m) g[tz][gLen[tz]++] = g[fz][m];
                        gLen[fz] = 0;
                        refillDG();
                        moves.push_back({SolverMove::Action::MoveCards, static_cast<uint8_t>(fz), 0, static_cast<uint8_t>(tz)});
                        moved = true; ++progressInPass;
                    }
                }
            }
            // 2. Productive swap between two non-base grid piles (any size in DG, singletons in VR)
            for (int i = 0; i < 24 && !moved; ++i) {
                if (gLen[i] == 0 || isBase(i) || (!isDG && gLen[i] != 1)) continue;
                uint8_t r1 = c2dRank(g[i][0]);
                int bi = (i / 8) + 2;
                for (int j = i + 1; j < 24 && !moved; ++j) {
                    if (gLen[j] == 0 || isBase(j) || (!isDG && gLen[j] != 1)) continue;
                    // Avoid ambiguity with +3 build when swapping in DG
                    if (isDG && gLen[i] + gLen[j] <= 4 && c2dSuit(g[i][0]) == c2dSuit(g[j][gLen[j] - 1]) && c2dRank(g[i][0]) == c2dRank(g[j][gLen[j] - 1]) + 3) continue;
                    uint8_t r2 = c2dRank(g[j][0]);
                    int bj = (j / 8) + 2;
                    if (r1 == bj || r2 == bi) {
                        uint8_t tmp[8]; uint8_t tl = gLen[i];
                        for (int m = 0; m < tl; ++m) tmp[m] = g[i][m];
                        for (int m = 0; m < gLen[j]; ++m) g[i][m] = g[j][m];
                        gLen[i] = gLen[j];
                        for (int m = 0; m < tl; ++m) g[j][m] = tmp[m];
                        gLen[j] = tl;
                        moves.push_back({SolverMove::Action::MoveCards, static_cast<uint8_t>(i), 0, static_cast<uint8_t>(j)});
                        moved = true; ++progressInPass;
                    }
                }
            }
            // 3. Move non-base grid pile whose bottom is 2/3/4 into empty matching row slot
            for (int fz = 0; fz < 24 && !moved; ++fz) {
                if (gLen[fz] == 0 || isBase(fz) || (!isDG && gLen[fz] != 1)) continue;
                uint8_t rk = c2dRank(g[fz][0]);
                if (rk >= 2 && rk <= 4) {
                    int row = rk - 2;
                    for (int c = 0; c < 8 && !moved; ++c) {
                        int tz = row * 8 + c;
                        if (gLen[tz] == 0) {
                            for (int m = 0; m < gLen[fz]; ++m) g[tz][m] = g[fz][m];
                            gLen[tz] = gLen[fz]; gLen[fz] = 0;
                            refillDG();
                            moves.push_back({SolverMove::Action::MoveCards, static_cast<uint8_t>(fz), 0, static_cast<uint8_t>(tz)});
                            moved = true; ++progressInPass;
                        }
                    }
                }
            }
            // 4. Play from waste (DG) or reserve (VR)
            if (!moved && isDG && wLen > 0) {
                uint8_t c = w[wLen - 1];
                for (int tz = 0; tz < 24 && !moved; ++tz) {
                    if (gLen[tz] == 0 || gLen[tz] >= 4) continue;
                    uint8_t tc = g[tz][gLen[tz] - 1];
                    if (c2dSuit(c) == c2dSuit(tc) && c2dRank(c) == c2dRank(tc) + 3) {
                        uint8_t fi = static_cast<uint8_t>(wLen - 1);
                        g[tz][gLen[tz]++] = w[--wLen];
                        refillDG();
                        moves.push_back({SolverMove::Action::MoveCards, 25, fi, static_cast<uint8_t>(tz)});
                        moved = true; ++progressInPass;
                    }
                }
            } else if (!moved && !isDG) {
                for (int k = 0; k < 8 && !moved; ++k) if (rLen[k] > 0) {
                    uint8_t c = r[k][rLen[k] - 1];
                    uint8_t rk = c2dRank(c);
                    for (int tz = 0; tz < 24 && !moved; ++tz) {
                        if (gLen[tz] == 0) {
                            if (rk == (tz / 8) + 2) {
                                uint8_t fi = static_cast<uint8_t>(rLen[k] - 1);
                                g[tz][0] = r[k][--rLen[k]]; gLen[tz] = 1;
                                moves.push_back({SolverMove::Action::MoveCards, static_cast<uint8_t>(25 + k), fi, static_cast<uint8_t>(tz)});
                                moved = true; ++progressInPass;
                            }
                        } else if (isBase(tz) && gLen[tz] < 4) {
                            uint8_t tc = g[tz][gLen[tz] - 1];
                            if (c2dSuit(c) == c2dSuit(tc) && rk == c2dRank(tc) + 3) {
                                uint8_t fi = static_cast<uint8_t>(rLen[k] - 1);
                                g[tz][gLen[tz]++] = r[k][--rLen[k]];
                                moves.push_back({SolverMove::Action::MoveCards, static_cast<uint8_t>(25 + k), fi, static_cast<uint8_t>(tz)});
                                moved = true; ++progressInPass;
                            }
                        }
                    }
                }
            }
            // 5. Stock click
            if (!moved) {
                if (isDG) {
                    if (sLen > 0) {
                        for (int k = 0; k < 3 && sLen > 0; ++k) w[wLen++] = stk[--sLen];
                        moves.push_back({SolverMove::Action::DrawStock});
                        moved = true;
                    } else if (wLen > 0 && progressInPass > 0 && red < 40) {
                        while (wLen > 0) stk[sLen++] = w[--wLen];
                        ++red; progressInPass = 0;
                        moves.push_back({SolverMove::Action::DrawStock});
                        moved = true;
                    }
                } else if (sLen > 0) {
                    for (int k = 0; k < 8 && sLen > 0; ++k) if (rLen[k] < 14) r[k][rLen[k]++] = stk[--sLen];
                    moves.push_back({SolverMove::Action::DrawStock});
                    moved = true;
                }
            }
            if (!moved) break;
        }
        res.statesExplored = 1;
        return res;
    }

    // --- British Constitution ---
    if (gid == "british_constitution") {
        struct State {
            uint8_t fTop[8]{}, fLen[8]{}, fCnt = 0;
            uint8_t r0[8][14]{}, r0Len[8]{};
            uint8_t lo[3][8]{}; // rows 1,2,3 (single card or 0)
            uint8_t stk[64]{}, sLen = 0;
        };
        State init{};
        for (int f = 0; f < 8; ++f) { init.fLen[f] = static_cast<uint8_t>(piles[f].cards.size()); init.fCnt += init.fLen[f]; if (init.fLen[f]) init.fTop[f] = pack2dCard(piles[f].cards.back()); }
        for (int c = 0; c < 8; ++c) for (const auto& cd : piles[9 + c].cards) init.r0[c][init.r0Len[c]++] = pack2dCard(cd);
        for (int rr = 1; rr <= 3; ++rr) for (int c = 0; c < 8; ++c) if (!piles[9 + rr * 8 + c].cards.empty()) init.lo[rr - 1][c] = pack2dCard(piles[9 + rr * 8 + c].cards.back());
        for (const auto& cd : piles[41].cards) init.stk[init.sLen++] = pack2dCard(cd);
        auto refill = [](State& s) {
            for (int pass = 0; pass < 3; ++pass) {
                for (int rr = 3; rr >= 0; --rr) {
                    for (int c = 0; c < 8; ++c) {
                        if (rr == 3) {
                            if (s.lo[2][c] == 0 && s.sLen > 0) s.lo[2][c] = s.stk[--s.sLen];
                        } else if (rr >= 1) {
                            if (s.lo[rr - 1][c] == 0 && s.lo[rr][c] != 0) { s.lo[rr - 1][c] = s.lo[rr][c]; s.lo[rr][c] = 0; }
                        } else {
                            if (s.r0Len[c] == 0 && s.lo[0][c] != 0) { s.r0[c][0] = s.lo[0][c]; s.r0Len[c] = 1; s.lo[0][c] = 0; }
                        }
                    }
                }
            }
        };
        auto fndT = [](const State& s, uint8_t c) -> int {
            uint8_t rk = c2dRank(c), su = c2dSuit(c);
            for (int f = 0; f < 8; ++f) if (s.fLen[f] > 0 && s.fLen[f] < 11 && c2dSuit(s.fTop[f]) == su && rk == c2dRank(s.fTop[f]) + 1) return f;
            return -1;
        };
        auto hashS = [](const State& s) -> uint64_t {
            uint64_t h = 1469598103934665603ULL;
            h = fnvMix(h, (uint64_t(s.fCnt) << 8) | s.sLen);
            for (int c = 0; c < 8; ++c) { h = fnvMix(h, 0xFF00ULL | s.r0Len[c]); for (int i = 0; i < s.r0Len[c]; ++i) h = fnvMix(h, s.r0[c][i]); }
            for (int rr = 0; rr < 3; ++rr) for (int c = 0; c < 8; ++c) h = fnvMix(h, s.lo[rr][c]);
            return h;
        };
        struct Node { State st; uint32_t parent; SolverMove mv; int score; };
        std::vector<Node> nodes; nodes.reserve(32768);
        nodes.push_back({init, 0, {}, init.fCnt * 600});
        auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
        std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp); pq.push(0);
        std::unordered_set<uint64_t> vis; vis.insert(hashS(init));
        auto push = [&](uint32_t pid, const State& ns, const SolverMove& mv) -> bool {
            if (!vis.insert(hashS(ns)).second) return false;
            int sc = ns.fCnt * 700 - ns.sLen * 15;
            for (int c = 0; c < 8; ++c) {
                if (ns.r0Len[c] == 0) sc += 80;
                else if (ns.r0Len[c] > 1) sc += 15 * (ns.r0Len[c] - 1);
            }
            uint32_t id = static_cast<uint32_t>(nodes.size()); nodes.push_back({ns, pid, mv, sc});
            if (ns.fCnt >= 88) { uint32_t x = id; while (x) { res.moves.push_back(nodes[x].mv); x = nodes[x].parent; } std::reverse(res.moves.begin(), res.moves.end()); res.solved = true; return true; }
            pq.push(id); return false;
        };
        uint32_t exp = 0;
        while (!pq.empty() && exp < maxStates) {
            if ((exp & 1023) == 0 && ((cancelSignal && cancelSignal->load()) || std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - t0).count() > timeoutMs)) break;
            uint32_t uid = pq.top(); pq.pop(); ++exp; const State cur = nodes[uid].st;
            bool forced = false;
            for (int c = 0; c < 8 && !forced; ++c) if (cur.r0Len[c]) {
                int ft = fndT(cur, cur.r0[c][cur.r0Len[c] - 1]);
                if (ft >= 0) {
                    State ns = cur; uint8_t fi = static_cast<uint8_t>(ns.r0Len[c] - 1);
                    ns.fTop[ft] = ns.r0[c][--ns.r0Len[c]]; ++ns.fLen[ft]; ++ns.fCnt; refill(ns);
                    if (push(uid, ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(9 + c), fi, static_cast<uint8_t>(ft)})) { res.statesExplored = exp; return res; }
                    forced = true;
                }
            }
            if (forced) continue;
            // Move from row 0 or row 1 onto row 0
            for (int c = 0; c < 8; ++c) if (cur.lo[0][c]) {
                uint8_t ci = cur.lo[0][c];
                for (int tc = 0; tc < 8; ++tc) if (cur.r0Len[tc] < 14) {
                    if (cur.r0Len[tc] > 0) { uint8_t top = cur.r0[tc][cur.r0Len[tc] - 1]; if (isRedC(ci) == isRedC(top) || c2dRank(top) != c2dRank(ci) + 1) continue; }
                    State ns = cur; ns.r0[tc][ns.r0Len[tc]++] = ci; ns.lo[0][c] = 0; refill(ns);
                    if (push(uid, ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(17 + c), 0, static_cast<uint8_t>(9 + tc)})) { res.statesExplored = exp; return res; }
                }
            }
            for (int c = 0; c < 8; ++c) if (cur.r0Len[c] > 0) {
                uint8_t ci = cur.r0[c][cur.r0Len[c] - 1];
                for (int tc = 0; tc < 8; ++tc) if (tc != c && cur.r0Len[tc] < 14) {
                    if (cur.r0Len[tc] == 0) { if (cur.r0Len[c] == 1) continue; }
                    else { uint8_t top = cur.r0[tc][cur.r0Len[tc] - 1]; if (isRedC(ci) == isRedC(top) || c2dRank(top) != c2dRank(ci) + 1) continue; }
                    State ns = cur; uint8_t fi = static_cast<uint8_t>(ns.r0Len[c] - 1);
                    ns.r0[tc][ns.r0Len[tc]++] = ns.r0[c][--ns.r0Len[c]]; refill(ns);
                    if (push(uid, ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(9 + c), fi, static_cast<uint8_t>(9 + tc)})) { res.statesExplored = exp; return res; }
                }
            }
        }
        res.statesExplored = exp; return res;
    }

    // --- Following (1d cyclic suit H(1)->C(3)->D(2)->S(0)->H(1), 6 tab, draw 1, 1 redeal) ---
    if (gid == "following") {
        auto nextS = [](uint8_t s) noexcept -> uint8_t { return s == 1 ? 3 : (s == 3 ? 2 : (s == 2 ? 0 : 1)); };
        auto tPair = [&](uint8_t below, uint8_t above) noexcept -> bool { return c2dRank(below) == c2dRank(above) + 1 && c2dSuit(above) == nextS(c2dSuit(below)); };
        struct State { uint8_t fTop[4]{}, fLen[4]{}, fCnt = 0, t[6][20]{}, tLen[6]{}, w[52]{}, wLen = 0, stk[52]{}, sLen = 0, red = 0; };
        State init{};
        for (const auto& c : piles[0].cards) init.stk[init.sLen++] = pack2dCard(c);
        for (const auto& c : piles[1].cards) init.w[init.wLen++] = pack2dCard(c);
        for (int f = 0; f < 4; ++f) { init.fLen[f] = static_cast<uint8_t>(piles[2 + f].cards.size()); init.fCnt += init.fLen[f]; if (init.fLen[f]) init.fTop[f] = pack2dCard(piles[2 + f].cards.back()); }
        for (int k = 0; k < 6; ++k) for (const auto& c : piles[6 + k].cards) init.t[k][init.tLen[k]++] = pack2dCard(c);
        auto fndT = [&](const State& s, uint8_t c) -> int {
            uint8_t r = c2dRank(c), su = c2dSuit(c);
            for (int f = 0; f < 4; ++f) if (s.fLen[f] == 0 ? r == 1 : (r == c2dRank(s.fTop[f]) + 1 && su == nextS(c2dSuit(s.fTop[f])))) return f;
            return -1;
        };
        auto hashS = [](const State& s) -> uint64_t {
            uint64_t h = 1469598103934665603ULL;
            h = fnvMix(h, (uint64_t(s.fCnt) << 18) | (s.red << 16) | (s.wLen << 8) | s.sLen);
            for (int k = 0; k < 6; ++k) { h = fnvMix(h, 0xFF00ULL | s.tLen[k]); for (int i = 0; i < s.tLen[k]; ++i) h = fnvMix(h, s.t[k][i]); }
            return h;
        };
        struct Node { State st; uint32_t parent; SolverMove mv; int score; };
        std::vector<Node> nodes; nodes.reserve(32768);
        nodes.push_back({init, 0, {}, init.fCnt * 600});
        auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
        std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp); pq.push(0);
        std::unordered_set<uint64_t> vis; vis.insert(hashS(init));
        auto push = [&](uint32_t pid, const State& ns, const SolverMove& mv) -> bool {
            if (!vis.insert(hashS(ns)).second) return false;
            int sc = ns.fCnt * 700 + ns.red * 100 - ns.sLen;
            for (int k = 0; k < 6; ++k) { if (!ns.tLen[k]) sc += 60; else for (int i = 1; i < ns.tLen[k]; ++i) if (tPair(ns.t[k][i - 1], ns.t[k][i])) sc += 35; }
            uint32_t id = static_cast<uint32_t>(nodes.size()); nodes.push_back({ns, pid, mv, sc});
            if (ns.fCnt >= 52) { uint32_t x = id; while (x) { res.moves.push_back(nodes[x].mv); x = nodes[x].parent; } std::reverse(res.moves.begin(), res.moves.end()); res.solved = true; return true; }
            pq.push(id); return false;
        };
        uint32_t exp = 0;
        while (!pq.empty() && exp < maxStates) {
            if ((exp & 1023) == 0 && ((cancelSignal && cancelSignal->load()) || std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - t0).count() > timeoutMs)) break;
            uint32_t uid = pq.top(); pq.pop(); ++exp; const State cur = nodes[uid].st;
            bool forced = false;
            for (int k = 0; k < 6 && !forced; ++k) if (cur.tLen[k]) {
                int ft = fndT(cur, cur.t[k][cur.tLen[k] - 1]);
                if (ft >= 0) { State ns = cur; ns.fTop[ft] = ns.t[k][--ns.tLen[k]]; ++ns.fLen[ft]; ++ns.fCnt; if (push(uid, ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(6 + k), ns.tLen[k], static_cast<uint8_t>(2 + ft)})) { res.statesExplored = exp; return res; } forced = true; }
            }
            if (!forced && cur.wLen) {
                int ft = fndT(cur, cur.w[cur.wLen - 1]);
                if (ft >= 0) { State ns = cur; ns.fTop[ft] = ns.w[--ns.wLen]; ++ns.fLen[ft]; ++ns.fCnt; if (push(uid, ns, {SolverMove::Action::MoveCards, 1, ns.wLen, static_cast<uint8_t>(2 + ft)})) { res.statesExplored = exp; return res; } forced = true; }
            }
            if (forced) continue;
            if (cur.wLen) {
                uint8_t ci = cur.w[cur.wLen - 1]; bool se = false;
                for (int j = 0; j < 6; ++j) if (cur.tLen[j] < 20) {
                    if (!cur.tLen[j]) { if (se) continue; se = true; }
                    else if (!tPair(cur.t[j][cur.tLen[j] - 1], ci)) continue;
                    State ns = cur; ns.t[j][ns.tLen[j]++] = ns.w[--ns.wLen];
                    if (push(uid, ns, {SolverMove::Action::MoveCards, 1, ns.wLen, static_cast<uint8_t>(6 + j)})) { res.statesExplored = exp; return res; }
                }
            }
            for (int i = 0; i < 6; ++i) if (cur.tLen[i]) {
                int runStart = cur.tLen[i] - 1;
                while (runStart > 0 && tPair(cur.t[i][runStart - 1], cur.t[i][runStart])) --runStart;
                uint8_t ci = cur.t[i][runStart]; int len = cur.tLen[i] - runStart; bool se = false;
                for (int j = 0; j < 6; ++j) if (i != j && cur.tLen[j] + len <= 20) {
                    if (!cur.tLen[j]) { if (se || runStart == 0) continue; se = true; }
                    else if (!tPair(cur.t[j][cur.tLen[j] - 1], ci)) continue;
                    State ns = cur; for (int m = 0; m < len; ++m) ns.t[j][ns.tLen[j]++] = cur.t[i][runStart + m];
                    ns.tLen[i] = static_cast<uint8_t>(runStart);
                    if (push(uid, ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(6 + i), static_cast<uint8_t>(runStart), static_cast<uint8_t>(6 + j)})) { res.statesExplored = exp; return res; }
                }
            }
            if (cur.sLen) { State ns = cur; ns.w[ns.wLen++] = ns.stk[--ns.sLen]; if (push(uid, ns, {SolverMove::Action::DrawStock})) { res.statesExplored = exp; return res; } }
            else if (cur.red < 1 && cur.wLen) { State ns = cur; while (ns.wLen) ns.stk[ns.sLen++] = ns.w[--ns.wLen]; ++ns.red; if (push(uid, ns, {SolverMove::Action::DrawStock})) { res.statesExplored = exp; return res; } }
        }
        res.statesExplored = exp; return res;
    }

    // --- Gavotte (2d +2 mod 13 in suit foundations 0..7, 8 alt-color rails 8..15, 16 waste, 17 stock, 1 redeal) ---
    if (gid == "gavotte") {
        auto next2 = [](uint8_t r) noexcept -> uint8_t { return static_cast<uint8_t>(((r - 1 + 2) % 13) + 1); };
        auto tPair = [&](uint8_t below, uint8_t above) noexcept -> bool { return isRedC(below) != isRedC(above) && c2dRank(below) == c2dRank(above) + 1; };
        struct State { uint8_t fTop[8]{}, fLen[8]{}, fCnt = 0, t[8][24]{}, tLen[8]{}, w[104]{}, wLen = 0, stk[104]{}, sLen = 0, red = 0; };
        State init{};
        for (int f = 0; f < 8; ++f) { init.fLen[f] = static_cast<uint8_t>(piles[f].cards.size()); init.fCnt += init.fLen[f]; if (init.fLen[f]) init.fTop[f] = pack2dCard(piles[f].cards.back()); }
        for (int k = 0; k < 8; ++k) for (const auto& c : piles[8 + k].cards) init.t[k][init.tLen[k]++] = pack2dCard(c);
        for (const auto& c : piles[16].cards) init.w[init.wLen++] = pack2dCard(c);
        for (const auto& c : piles[17].cards) init.stk[init.sLen++] = pack2dCard(c);
        auto fndT = [&](const State& s, uint8_t c) -> int {
            uint8_t r = c2dRank(c), su = c2dSuit(c);
            for (int f = 0; f < 8; ++f) if (s.fLen[f] < 13 && c2dSuit(s.fTop[f]) == su && r == next2(c2dRank(s.fTop[f]))) return f;
            return -1;
        };
        auto hashS = [](const State& s) -> uint64_t {
            uint64_t h = 1469598103934665603ULL;
            h = fnvMix(h, (uint64_t(s.fCnt) << 18) | (s.red << 16) | (s.wLen << 8) | s.sLen);
            for (int k = 0; k < 8; ++k) { h = fnvMix(h, 0xFF00ULL | s.tLen[k]); for (int i = 0; i < s.tLen[k]; ++i) h = fnvMix(h, s.t[k][i]); }
            return h;
        };
        struct Node { State st; uint32_t parent; SolverMove mv; int score; };
        std::vector<Node> nodes; nodes.reserve(32768);
        nodes.push_back({init, 0, {}, init.fCnt * 600});
        auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
        std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp); pq.push(0);
        std::unordered_set<uint64_t> vis; vis.insert(hashS(init));
        auto push = [&](uint32_t pid, const State& ns, const SolverMove& mv) -> bool {
            if (!vis.insert(hashS(ns)).second) return false;
            int sc = ns.fCnt * 700 + ns.red * 100 - ns.sLen;
            for (int k = 0; k < 8; ++k) { if (!ns.tLen[k]) sc += 70; else for (int i = 1; i < ns.tLen[k]; ++i) if (tPair(ns.t[k][i - 1], ns.t[k][i])) sc += 30; }
            uint32_t id = static_cast<uint32_t>(nodes.size()); nodes.push_back({ns, pid, mv, sc});
            if (ns.fCnt >= 104) { uint32_t x = id; while (x) { res.moves.push_back(nodes[x].mv); x = nodes[x].parent; } std::reverse(res.moves.begin(), res.moves.end()); res.solved = true; return true; }
            pq.push(id); return false;
        };
        uint32_t exp = 0;
        while (!pq.empty() && exp < maxStates) {
            if ((exp & 1023) == 0 && ((cancelSignal && cancelSignal->load()) || std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - t0).count() > timeoutMs)) break;
            uint32_t uid = pq.top(); pq.pop(); ++exp; const State cur = nodes[uid].st;
            bool forced = false;
            for (int k = 0; k < 8 && !forced; ++k) if (cur.tLen[k]) {
                int ft = fndT(cur, cur.t[k][cur.tLen[k] - 1]);
                if (ft >= 0) { State ns = cur; ns.fTop[ft] = ns.t[k][--ns.tLen[k]]; ++ns.fLen[ft]; ++ns.fCnt; if (push(uid, ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(8 + k), ns.tLen[k], static_cast<uint8_t>(ft)})) { res.statesExplored = exp; return res; } forced = true; }
            }
            if (!forced && cur.wLen) {
                int ft = fndT(cur, cur.w[cur.wLen - 1]);
                if (ft >= 0) { State ns = cur; ns.fTop[ft] = ns.w[--ns.wLen]; ++ns.fLen[ft]; ++ns.fCnt; if (push(uid, ns, {SolverMove::Action::MoveCards, 16, ns.wLen, static_cast<uint8_t>(ft)})) { res.statesExplored = exp; return res; } forced = true; }
            }
            if (forced) continue;
            if (cur.wLen) {
                uint8_t ci = cur.w[cur.wLen - 1]; bool se = false;
                for (int j = 0; j < 8; ++j) if (cur.tLen[j] < 24) {
                    if (!cur.tLen[j]) { if (se) continue; se = true; }
                    else if (!tPair(cur.t[j][cur.tLen[j] - 1], ci)) continue;
                    State ns = cur; ns.t[j][ns.tLen[j]++] = ns.w[--ns.wLen];
                    if (push(uid, ns, {SolverMove::Action::MoveCards, 16, ns.wLen, static_cast<uint8_t>(8 + j)})) { res.statesExplored = exp; return res; }
                }
            }
            for (int i = 0; i < 8; ++i) if (cur.tLen[i]) {
                int runStart = cur.tLen[i] - 1;
                while (runStart > 0 && tPair(cur.t[i][runStart - 1], cur.t[i][runStart])) --runStart;
                uint8_t ci = cur.t[i][runStart]; int len = cur.tLen[i] - runStart; bool se = false;
                for (int j = 0; j < 8; ++j) if (i != j && cur.tLen[j] + len <= 24) {
                    if (!cur.tLen[j]) { if (se || runStart == 0) continue; se = true; }
                    else if (!tPair(cur.t[j][cur.tLen[j] - 1], ci)) continue;
                    State ns = cur; for (int m = 0; m < len; ++m) ns.t[j][ns.tLen[j]++] = cur.t[i][runStart + m];
                    ns.tLen[i] = static_cast<uint8_t>(runStart);
                    if (push(uid, ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(8 + i), static_cast<uint8_t>(runStart), static_cast<uint8_t>(8 + j)})) { res.statesExplored = exp; return res; }
                }
            }
            if (cur.sLen) { State ns = cur; ns.w[ns.wLen++] = ns.stk[--ns.sLen]; if (push(uid, ns, {SolverMove::Action::DrawStock})) { res.statesExplored = exp; return res; } }
            else if (cur.red < 1 && cur.wLen) { State ns = cur; while (ns.wLen) ns.stk[ns.sLen++] = ns.w[--ns.wLen]; ++ns.red; if (push(uid, ns, {SolverMove::Action::DrawStock})) { res.statesExplored = exp; return res; } }
        }
        res.statesExplored = exp; return res;
    }

    // --- Rouge et Noir (2d: 0 stk, 1 w, 2..5 same-color up, 6..9 alt-color up, 10..19 alt-color tab ordered runs) ---
    if (gid == "rouge_et_noir") {
        auto tPair = [&](uint8_t below, uint8_t above) noexcept -> bool { return isRedC(below) != isRedC(above) && c2dRank(below & 0x7F) == c2dRank(above & 0x7F) + 1; };
        struct State { uint8_t fTop[8]{}, fLen[8]{}, fCnt = 0, t[10][24]{}, tLen[10]{}, w[104]{}, wLen = 0, stk[104]{}, sLen = 0; };
        State init{};
        for (const auto& c : piles[0].cards) init.stk[init.sLen++] = pack2dCard(c);
        for (const auto& c : piles[1].cards) init.w[init.wLen++] = pack2dCard(c);
        for (int f = 0; f < 8; ++f) { init.fLen[f] = static_cast<uint8_t>(piles[2 + f].cards.size()); init.fCnt += init.fLen[f]; if (init.fLen[f]) init.fTop[f] = pack2dCard(piles[2 + f].cards.back()); }
        for (int k = 0; k < 10; ++k) for (const auto& c : piles[10 + k].cards) init.t[k][init.tLen[k]++] = static_cast<uint8_t>(pack2dCard(c) | (c.faceUp ? 0x80 : 0));
        auto fndT = [&](const State& s, uint8_t c) -> int {
            uint8_t r = c2dRank(c & 0x7F); bool red = isRedC(c);
            for (int f = 0; f < 4; ++f) if (s.fLen[f] == 0 ? r == 1 : (isRedC(s.fTop[f]) == red && r == c2dRank(s.fTop[f]) + 1)) return f;
            for (int f = 4; f < 8; ++f) if (s.fLen[f] == 0 ? r == 1 : (isRedC(s.fTop[f]) != red && r == c2dRank(s.fTop[f]) + 1)) return f;
            return -1;
        };
        auto hashS = [](const State& s) -> uint64_t {
            uint64_t h = 1469598103934665603ULL;
            h = fnvMix(h, (uint64_t(s.fCnt) << 16) | (s.wLen << 8) | s.sLen);
            for (int k = 0; k < 10; ++k) { h = fnvMix(h, 0xFF00ULL | s.tLen[k]); for (int i = 0; i < s.tLen[k]; ++i) h = fnvMix(h, s.t[k][i]); }
            return h;
        };
        struct Node { State st; uint32_t parent; SolverMove mv; int score; };
        std::vector<Node> nodes; nodes.reserve(32768);
        nodes.push_back({init, 0, {}, init.fCnt * 600});
        auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
        std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp); pq.push(0);
        std::unordered_set<uint64_t> vis; vis.insert(hashS(init));
        auto push = [&](uint32_t pid, const State& ns, const SolverMove& mv) -> bool {
            if (!vis.insert(hashS(ns)).second) return false;
            int sc = ns.fCnt * 700 - ns.sLen;
            for (int k = 0; k < 10; ++k) {
                if (!ns.tLen[k]) sc += 75;
                else for (int i = 0; i < ns.tLen[k]; ++i) {
                    if (!(ns.t[k][i] & 0x80)) sc -= 35;
                    else if (i > 0 && (ns.t[k][i - 1] & 0x80) && tPair(ns.t[k][i - 1], ns.t[k][i])) sc += 30;
                }
            }
            uint32_t id = static_cast<uint32_t>(nodes.size()); nodes.push_back({ns, pid, mv, sc});
            if (ns.fCnt >= 104) { uint32_t x = id; while (x) { res.moves.push_back(nodes[x].mv); x = nodes[x].parent; } std::reverse(res.moves.begin(), res.moves.end()); res.solved = true; return true; }
            pq.push(id); return false;
        };
        uint32_t exp = 0;
        while (!pq.empty() && exp < maxStates) {
            if ((exp & 1023) == 0 && ((cancelSignal && cancelSignal->load()) || std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - t0).count() > timeoutMs)) break;
            uint32_t uid = pq.top(); pq.pop(); ++exp; const State cur = nodes[uid].st;
            bool forced = false;
            for (int k = 0; k < 10 && !forced; ++k) if (cur.tLen[k]) {
                int ft = fndT(cur, cur.t[k][cur.tLen[k] - 1]);
                if (ft >= 0) {
                    State ns = cur; ns.fTop[ft] = static_cast<uint8_t>(ns.t[k][--ns.tLen[k]] & 0x7F);
                    if (ns.tLen[k]) ns.t[k][ns.tLen[k] - 1] |= 0x80;
                    ++ns.fLen[ft]; ++ns.fCnt;
                    if (push(uid, ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(10 + k), ns.tLen[k], static_cast<uint8_t>(2 + ft)})) { res.statesExplored = exp; return res; }
                    forced = true;
                }
            }
            if (!forced && cur.wLen) {
                int ft = fndT(cur, cur.w[cur.wLen - 1]);
                if (ft >= 0) { State ns = cur; ns.fTop[ft] = ns.w[--ns.wLen]; ++ns.fLen[ft]; ++ns.fCnt; if (push(uid, ns, {SolverMove::Action::MoveCards, 1, ns.wLen, static_cast<uint8_t>(2 + ft)})) { res.statesExplored = exp; return res; } forced = true; }
            }
            if (forced) continue;
            if (cur.wLen) {
                uint8_t ci = cur.w[cur.wLen - 1]; bool se = false;
                for (int j = 0; j < 10; ++j) if (cur.tLen[j] < 24) {
                    if (!cur.tLen[j]) { if (se) continue; se = true; }
                    else if (!tPair(cur.t[j][cur.tLen[j] - 1], ci)) continue;
                    State ns = cur; ns.t[j][ns.tLen[j]++] = static_cast<uint8_t>(ns.w[--ns.wLen] | 0x80);
                    if (push(uid, ns, {SolverMove::Action::MoveCards, 1, ns.wLen, static_cast<uint8_t>(10 + j)})) { res.statesExplored = exp; return res; }
                }
            }
            for (int i = 0; i < 10; ++i) if (cur.tLen[i]) {
                int runStart = cur.tLen[i] - 1;
                while (runStart > 0 && (cur.t[i][runStart - 1] & 0x80) && tPair(cur.t[i][runStart - 1], cur.t[i][runStart])) --runStart;
                uint8_t ci = cur.t[i][runStart]; int len = cur.tLen[i] - runStart; bool se = false;
                for (int j = 0; j < 10; ++j) if (i != j && cur.tLen[j] + len <= 24) {
                    if (!cur.tLen[j]) { if (se || runStart == 0) continue; se = true; }
                    else if (!tPair(cur.t[j][cur.tLen[j] - 1], ci)) continue;
                    State ns = cur; for (int m = 0; m < len; ++m) ns.t[j][ns.tLen[j]++] = cur.t[i][runStart + m];
                    ns.tLen[i] = static_cast<uint8_t>(runStart);
                    if (ns.tLen[i]) ns.t[i][ns.tLen[i] - 1] |= 0x80;
                    if (push(uid, ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(10 + i), static_cast<uint8_t>(runStart), static_cast<uint8_t>(10 + j)})) { res.statesExplored = exp; return res; }
                }
            }
            if (cur.sLen) { State ns = cur; ns.w[ns.wLen++] = ns.stk[--ns.sLen]; if (push(uid, ns, {SolverMove::Action::DrawStock})) { res.statesExplored = exp; return res; } }
        }
        res.statesExplored = exp; return res;
    }

    // --- Seven Devils (2d: 0 stk, 1 w, 2..9 suit up, 10..16 alt-color single card, 17 7-card reserve -> fnd only) ---
    if (gid == "seven_devils") {
        auto tPair = [&](uint8_t below, uint8_t above) noexcept -> bool { return isRedC(below) != isRedC(above) && c2dRank(below & 0x7F) == c2dRank(above & 0x7F) + 1; };
        struct State { uint8_t fTop[8]{}, fLen[8]{}, fCnt = 0, t[7][24]{}, tLen[7]{}, res[7]{}, rLen = 0, w[104]{}, wLen = 0, stk[104]{}, sLen = 0; };
        State init{};
        for (const auto& c : piles[0].cards) init.stk[init.sLen++] = pack2dCard(c);
        for (const auto& c : piles[1].cards) init.w[init.wLen++] = pack2dCard(c);
        for (int f = 0; f < 8; ++f) { init.fLen[f] = static_cast<uint8_t>(piles[2 + f].cards.size()); init.fCnt += init.fLen[f]; if (init.fLen[f]) init.fTop[f] = pack2dCard(piles[2 + f].cards.back()); }
        for (int k = 0; k < 7; ++k) for (const auto& c : piles[10 + k].cards) init.t[k][init.tLen[k]++] = static_cast<uint8_t>(pack2dCard(c) | (c.faceUp ? 0x80 : 0));
        for (const auto& c : piles[17].cards) init.res[init.rLen++] = pack2dCard(c);
        auto fndT = [](const State& s, uint8_t c) -> int {
            uint8_t r = c2dRank(c & 0x7F), su = c2dSuit(c & 0x7F);
            for (int f = 0; f < 8; ++f) if (s.fLen[f] == 0 ? r == 1 : (c2dSuit(s.fTop[f]) == su && r == c2dRank(s.fTop[f]) + 1)) return f;
            return -1;
        };
        auto hashS = [](const State& s) -> uint64_t {
            uint64_t h = 1469598103934665603ULL;
            h = fnvMix(h, (uint64_t(s.fCnt) << 20) | (s.rLen << 16) | (s.wLen << 8) | s.sLen);
            for (int k = 0; k < 7; ++k) { h = fnvMix(h, 0xFF00ULL | s.tLen[k]); for (int i = 0; i < s.tLen[k]; ++i) h = fnvMix(h, s.t[k][i]); }
            return h;
        };
        struct Node { State st; uint32_t parent; SolverMove mv; int score; uint16_t depth; };
        std::vector<Node> nodes; nodes.reserve(32768);
        nodes.push_back({init, 0, {}, init.fCnt * 600, 0});
        auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
        std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp); pq.push(0);
        std::unordered_set<uint64_t> vis; vis.insert(hashS(init));
        int maxFCnt = init.fCnt;
        auto push = [&](uint32_t pid, const State& ns, const SolverMove& mv) -> bool {
            if (!vis.insert(hashS(ns)).second) return false;
            if (ns.fCnt > maxFCnt) maxFCnt = ns.fCnt;
            uint16_t dep = static_cast<uint16_t>(nodes[pid].depth + 1);
            int sc = ns.fCnt * 800 - ns.rLen * 250 - ns.wLen * 22 - ns.sLen - int(dep) * 6;
            if (ns.rLen) {
                uint8_t rs = c2dSuit(ns.res[ns.rLen - 1]);
                for (int f = 0; f < 8; ++f) if (ns.fLen[f] && c2dSuit(ns.fTop[f]) == rs) sc += ns.fLen[f] * 35;
            }
            for (int k = 0; k < 7; ++k) {
                if (!ns.tLen[k]) sc += 260;
                else for (int i = 0; i < ns.tLen[k]; ++i) {
                    if (!(ns.t[k][i] & 0x80)) sc -= 140;
                    else if (i > 0 && (ns.t[k][i - 1] & 0x80) && tPair(ns.t[k][i - 1], ns.t[k][i])) sc += 15;
                }
            }
            uint32_t id = static_cast<uint32_t>(nodes.size()); nodes.push_back({ns, pid, mv, sc, dep});
            if (ns.fCnt >= 104) { uint32_t x = id; while (x) { res.moves.push_back(nodes[x].mv); x = nodes[x].parent; } std::reverse(res.moves.begin(), res.moves.end()); res.solved = true; return true; }
            pq.push(id); return false;
        };
        uint32_t exp = 0;
        while (!pq.empty() && exp < maxStates) {
            if ((exp & 1023) == 0 && ((cancelSignal && cancelSignal->load()) || std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - t0).count() > timeoutMs)) break;
            uint32_t uid = pq.top(); pq.pop(); ++exp; const State cur = nodes[uid].st;
            bool forced = false;
            if (cur.rLen) {
                int ft = fndT(cur, cur.res[cur.rLen - 1]);
                if (ft >= 0) { State ns = cur; ns.fTop[ft] = ns.res[--ns.rLen]; ++ns.fLen[ft]; ++ns.fCnt; if (push(uid, ns, {SolverMove::Action::MoveCards, 17, ns.rLen, static_cast<uint8_t>(2 + ft)})) { res.statesExplored = exp; return res; } forced = true; }
            }
            for (int k = 0; k < 7 && !forced; ++k) if (cur.tLen[k]) {
                int ft = fndT(cur, cur.t[k][cur.tLen[k] - 1]);
                if (ft >= 0) {
                    State ns = cur; ns.fTop[ft] = static_cast<uint8_t>(ns.t[k][--ns.tLen[k]] & 0x7F);
                    if (ns.tLen[k]) ns.t[k][ns.tLen[k] - 1] |= 0x80;
                    ++ns.fLen[ft]; ++ns.fCnt;
                    if (push(uid, ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(10 + k), ns.tLen[k], static_cast<uint8_t>(2 + ft)})) { res.statesExplored = exp; return res; }
                    forced = true;
                }
            }
            if (!forced && cur.wLen) {
                int ft = fndT(cur, cur.w[cur.wLen - 1]);
                if (ft >= 0) { State ns = cur; ns.fTop[ft] = ns.w[--ns.wLen]; ++ns.fLen[ft]; ++ns.fCnt; if (push(uid, ns, {SolverMove::Action::MoveCards, 1, ns.wLen, static_cast<uint8_t>(2 + ft)})) { res.statesExplored = exp; return res; } forced = true; }
            }
            if (forced) continue;
            if (cur.wLen) {
                uint8_t ci = cur.w[cur.wLen - 1]; bool se = false;
                for (int j = 0; j < 7; ++j) if (cur.tLen[j] < 24) {
                    if (!cur.tLen[j]) { if (se) continue; se = true; }
                    else if (!tPair(cur.t[j][cur.tLen[j] - 1], ci)) continue;
                    State ns = cur; ns.t[j][ns.tLen[j]++] = static_cast<uint8_t>(ns.w[--ns.wLen] | 0x80);
                    if (push(uid, ns, {SolverMove::Action::MoveCards, 1, ns.wLen, static_cast<uint8_t>(10 + j)})) { res.statesExplored = exp; return res; }
                }
            }
            for (int i = 0; i < 7; ++i) if (cur.tLen[i]) {
                uint8_t ci = cur.t[i][cur.tLen[i] - 1]; bool se = false;
                for (int j = 0; j < 7; ++j) if (i != j && cur.tLen[j] < 24) {
                    if (!cur.tLen[j]) { if (se || cur.tLen[i] == 1) continue; se = true; }
                    else if (!tPair(cur.t[j][cur.tLen[j] - 1], ci)) continue;
                    State ns = cur; ns.t[j][ns.tLen[j]++] = ns.t[i][--ns.tLen[i]];
                    if (ns.tLen[i]) ns.t[i][ns.tLen[i] - 1] |= 0x80;
                    if (push(uid, ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(10 + i), ns.tLen[i], static_cast<uint8_t>(10 + j)})) { res.statesExplored = exp; return res; }
                }
            }
            if (cur.sLen) { State ns = cur; ns.w[ns.wLen++] = ns.stk[--ns.sLen]; if (push(uid, ns, {SolverMove::Action::DrawStock})) { res.statesExplored = exp; return res; } }
        }
        res.statesExplored = exp; return res;
    }

    // --- Grandmother's Patience (2d: 0..3 dn from br, 4..7 up from br+1, 8..29 22 piles max 2 auto-refill, 30..33 4 cells, 34 waste, 35 stock) ---
    if (gid == "grandmothers_patience") {
        struct State { uint8_t fTop[8]{}, fLen[8]{}, fCnt = 0, br = 1, p[22][2]{}, pLen[22]{}, cell[4]{}, w[104]{}, wLen = 0, stk[104]{}, sLen = 0; };
        State init{};
        for (int f = 0; f < 8; ++f) { init.fLen[f] = static_cast<uint8_t>(piles[f].cards.size()); init.fCnt += init.fLen[f]; if (init.fLen[f]) init.fTop[f] = pack2dCard(piles[f].cards.back()); }
        if (!piles[0].cards.empty()) init.br = c2dRank(pack2dCard(piles[0].cards[0]));
        for (int k = 0; k < 22; ++k) for (const auto& c : piles[8 + k].cards) init.p[k][init.pLen[k]++] = pack2dCard(c);
        for (int k = 0; k < 4; ++k) if (!piles[30 + k].cards.empty()) init.cell[k] = pack2dCard(piles[30 + k].cards.back());
        for (const auto& c : piles[34].cards) init.w[init.wLen++] = pack2dCard(c);
        for (const auto& c : piles[35].cards) init.stk[init.sLen++] = pack2dCard(c);
        const uint8_t upBr = static_cast<uint8_t>((init.br % 13) + 1);
        auto refill = [](State& s) { for (int k = 0; k < 22 && s.sLen; ++k) if (!s.pLen[k]) { s.p[k][0] = s.stk[--s.sLen]; s.pLen[k] = 1; } };
        auto fndT = [&](const State& s, uint8_t c) -> int {
            uint8_t r = c2dRank(c), su = c2dSuit(c);
            bool takenDn = false; for (int f = 0; f < 4; ++f) if (s.fLen[f] && c2dSuit(s.fTop[f]) == su) takenDn = true;
            for (int f = 0; f < 4; ++f) {
                if (s.fLen[f] == 0) { if (r == s.br && !takenDn) return f; }
                else if (c2dSuit(s.fTop[f]) == su) { uint8_t dn = c2dRank(s.fTop[f]) == 1 ? 13 : static_cast<uint8_t>(c2dRank(s.fTop[f]) - 1); if (r == dn) return f; }
            }
            bool takenUp = false; for (int f = 4; f < 8; ++f) if (s.fLen[f] && c2dSuit(s.fTop[f]) == su) takenUp = true;
            for (int f = 4; f < 8; ++f) {
                if (s.fLen[f] == 0) { if (r == upBr && !takenUp) return f; }
                else if (c2dSuit(s.fTop[f]) == su && r == (c2dRank(s.fTop[f]) % 13) + 1) return f;
            }
            return -1;
        };
        auto distC = [&](const State& s, uint8_t c) -> int {
            uint8_t r = c2dRank(c), su = c2dSuit(c); int best = 20;
            for (int f = 0; f < 4; ++f) if (s.fLen[f] && c2dSuit(s.fTop[f]) == su) { int d = (int(c2dRank(s.fTop[f])) - int(r) + 13) % 13; if (d == 0) d = 13; best = std::min(best, d); }
            for (int f = 4; f < 8; ++f) if (s.fLen[f] && c2dSuit(s.fTop[f]) == su) { int d = (int(r) - int(c2dRank(s.fTop[f])) + 13) % 13; if (d == 0) d = 13; best = std::min(best, d); }
            return best;
        };
        auto hashS = [](const State& s) -> uint64_t {
            uint64_t h = 1469598103934665603ULL;
            h = fnvMix(h, (uint64_t(s.fCnt) << 16) | (s.wLen << 8) | s.sLen);
            for (int k = 0; k < 22; ++k) h = fnvMix(h, (uint64_t(s.pLen[k]) << 16) | (uint64_t(s.p[k][0]) << 8) | s.p[k][1]);
            for (int k = 0; k < 4; ++k) h = fnvMix(h, s.cell[k]);
            return h;
        };
        struct Node { State st; uint32_t parent; SolverMove mv; int score; };
        std::vector<Node> nodes; nodes.reserve(32768);
        nodes.push_back({init, 0, {}, init.fCnt * 600});
        auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
        std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp); pq.push(0);
        std::unordered_set<uint64_t> vis; vis.insert(hashS(init));
        auto push = [&](uint32_t pid, const State& ns, const SolverMove& mv) -> bool {
            if (!vis.insert(hashS(ns)).second) return false;
            int sc = ns.fCnt * 700 - ns.sLen;
            for (int k = 0; k < 22; ++k) {
                if (ns.pLen[k] == 2) { int d0 = distC(ns, ns.p[k][0]), d1 = distC(ns, ns.p[k][1]); sc += (d1 <= d0) ? 10 : -(d1 - d0) * 18; }
                else if (ns.pLen[k] == 1) sc += 20;
            }
            for (int k = 0; k < 4; ++k) if (!ns.cell[k]) sc += 30;
            uint32_t id = static_cast<uint32_t>(nodes.size()); nodes.push_back({ns, pid, mv, sc});
            if (ns.fCnt >= 104) { uint32_t x = id; while (x) { res.moves.push_back(nodes[x].mv); x = nodes[x].parent; } std::reverse(res.moves.begin(), res.moves.end()); res.solved = true; return true; }
            pq.push(id); return false;
        };
        uint32_t exp = 0;
        while (!pq.empty() && exp < maxStates) {
            if ((exp & 1023) == 0 && ((cancelSignal && cancelSignal->load()) || std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - t0).count() > timeoutMs)) break;
            uint32_t uid = pq.top(); pq.pop(); ++exp; const State cur = nodes[uid].st;
            bool forced = false;
            for (int k = 0; k < 4 && !forced; ++k) if (cur.cell[k]) { int ft = fndT(cur, cur.cell[k]); if (ft >= 0) { State ns = cur; ns.fTop[ft] = ns.cell[k]; ns.cell[k] = 0; ++ns.fLen[ft]; ++ns.fCnt; if (push(uid, ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(30 + k), 0, static_cast<uint8_t>(ft)})) { res.statesExplored = exp; return res; } forced = true; } }
            for (int k = 0; k < 22 && !forced; ++k) if (cur.pLen[k]) { int ft = fndT(cur, cur.p[k][cur.pLen[k] - 1]); if (ft >= 0) { State ns = cur; uint8_t fi = static_cast<uint8_t>(ns.pLen[k] - 1); ns.fTop[ft] = ns.p[k][--ns.pLen[k]]; ns.p[k][ns.pLen[k]] = 0; ++ns.fLen[ft]; ++ns.fCnt; refill(ns); if (push(uid, ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(8 + k), fi, static_cast<uint8_t>(ft)})) { res.statesExplored = exp; return res; } forced = true; } }
            if (!forced && cur.wLen) { int ft = fndT(cur, cur.w[cur.wLen - 1]); if (ft >= 0) { State ns = cur; ns.fTop[ft] = ns.w[--ns.wLen]; ++ns.fLen[ft]; ++ns.fCnt; if (push(uid, ns, {SolverMove::Action::MoveCards, 34, ns.wLen, static_cast<uint8_t>(ft)})) { res.statesExplored = exp; return res; } forced = true; } }
            if (forced) continue;
            if (cur.wLen) {
                // Place waste top onto first empty cell, first empty pile, or the 2 best size-1 piles (furthest bottom)
                for (int k = 0; k < 4; ++k) if (!cur.cell[k]) { State ns = cur; ns.cell[k] = ns.w[--ns.wLen]; if (push(uid, ns, {SolverMove::Action::MoveCards, 34, ns.wLen, static_cast<uint8_t>(30 + k)})) { res.statesExplored = exp; return res; } break; }
                for (int k = 0; k < 22; ++k) if (!cur.pLen[k]) { State ns = cur; ns.p[k][0] = ns.w[--ns.wLen]; ns.pLen[k] = 1; if (push(uid, ns, {SolverMove::Action::MoveCards, 34, ns.wLen, static_cast<uint8_t>(8 + k)})) { res.statesExplored = exp; return res; } break; }
                int b1 = -1, b2 = -1, d1 = -1, d2 = -1;
                for (int k = 0; k < 22; ++k) if (cur.pLen[k] == 1) { int d = distC(cur, cur.p[k][0]); if (d > d1) { b2 = b1; d2 = d1; b1 = k; d1 = d; } else if (d > d2) { b2 = k; d2 = d; } }
                for (int bk : {b1, b2}) if (bk >= 0) { State ns = cur; ns.p[bk][1] = ns.w[--ns.wLen]; ns.pLen[bk] = 2; if (push(uid, ns, {SolverMove::Action::MoveCards, 34, ns.wLen, static_cast<uint8_t>(8 + bk)})) { res.statesExplored = exp; return res; } }
            }
            if (cur.sLen) { State ns = cur; ns.w[ns.wLen++] = ns.stk[--ns.sLen]; if (push(uid, ns, {SolverMove::Action::DrawStock})) { res.statesExplored = exp; return res; } }
        }
        res.statesExplored = exp; return res;
    }

    // --- Curds and Whey (1d open: 0..3 cleared runs, 4..16 13 cols, build down same suit OR equal rank, ordered chains) ---
    if (gid == "curds_and_whey") {
        auto pairOk = [](uint8_t below, uint8_t above) noexcept -> bool {
            uint8_t r1 = c2dRank(below), r2 = c2dRank(above);
            return r1 == r2 || (c2dSuit(below) == c2dSuit(above) && r1 == r2 + 1);
        };
        auto suitOk = [](uint8_t below, uint8_t above) noexcept -> bool {
            return c2dSuit(below) == c2dSuit(above) && c2dRank(below) == c2dRank(above) + 1;
        };
        struct State { uint8_t t[13][20]{}, tLen[13]{}, cleared = 0; };
        State init{};
        for (int f = 0; f < 4; ++f) if (piles[f].cards.size() >= 13) ++init.cleared;
        for (int k = 0; k < 13; ++k) for (const auto& c : piles[4 + k].cards) init.t[k][init.tLen[k]++] = pack2dCard(c);
        auto clearRuns = [](State& s) {
            for (int k = 0; k < 13; ++k) if (s.tLen[k] >= 13) {
                uint8_t su = c2dSuit(s.t[k][s.tLen[k] - 1]); bool ok = true;
                for (int m = 0; m < 13; ++m) { uint8_t c = s.t[k][s.tLen[k] - 1 - m]; if (c2dSuit(c) != su || c2dRank(c) != m + 1) { ok = false; break; } }
                if (ok) { s.tLen[k] -= 13; ++s.cleared; }
            }
        };
        auto hashS = [](const State& s) -> uint64_t {
            uint64_t h = 1469598103934665603ULL; h = fnvMix(h, s.cleared);
            for (int k = 0; k < 13; ++k) { h = fnvMix(h, 0xFF00ULL | s.tLen[k]); for (int i = 0; i < s.tLen[k]; ++i) h = fnvMix(h, s.t[k][i]); }
            return h;
        };
        struct Node { State st; uint32_t parent; SolverMove mv; int score; };
        std::vector<Node> nodes; nodes.reserve(32768);
        nodes.push_back({init, 0, {}, init.cleared * 2000});
        auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
        std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp); pq.push(0);
        std::unordered_set<uint64_t> vis; vis.insert(hashS(init));
        auto push = [&](uint32_t pid, const State& ns, const SolverMove& mv) -> bool {
            if (!vis.insert(hashS(ns)).second) return false;
            int sc = ns.cleared * 2500;
            for (int k = 0; k < 13; ++k) {
                if (!ns.tLen[k]) sc += 55;
                else {
                    if (c2dRank(ns.t[k][0]) == 13) sc += 25;
                    for (int i = 1; i < ns.tLen[k]; ++i) {
                        if (suitOk(ns.t[k][i - 1], ns.t[k][i])) sc += 65;
                        else if (c2dRank(ns.t[k][i - 1]) == c2dRank(ns.t[k][i])) sc += 15;
                    }
                }
            }
            uint32_t id = static_cast<uint32_t>(nodes.size()); nodes.push_back({ns, pid, mv, sc});
            if (ns.cleared >= 4) { uint32_t x = id; while (x) { res.moves.push_back(nodes[x].mv); x = nodes[x].parent; } std::reverse(res.moves.begin(), res.moves.end()); res.solved = true; return true; }
            pq.push(id); return false;
        };
        uint32_t exp = 0;
        while (!pq.empty() && exp < maxStates) {
            if ((exp & 1023) == 0 && ((cancelSignal && cancelSignal->load()) || std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - t0).count() > timeoutMs)) break;
            uint32_t uid = pq.top(); pq.pop(); ++exp; const State cur = nodes[uid].st;
            for (int i = 0; i < 13; ++i) if (cur.tLen[i]) {
                int minStart = cur.tLen[i] - 1;
                while (minStart > 0 && pairOk(cur.t[i][minStart - 1], cur.t[i][minStart])) --minStart;
                for (int st = minStart; st < cur.tLen[i]; ++st) {
                    // Don't split in the middle of a pure same-suit run unless moving onto a same-suit or empty slot? Actually skip splitting same-suit runs.
                    if (st > 0 && suitOk(cur.t[i][st - 1], cur.t[i][st])) continue;
                    uint8_t ci = cur.t[i][st]; int len = cur.tLen[i] - st; bool se = false;
                    for (int j = 0; j < 13; ++j) if (i != j && cur.tLen[j] + len <= 20) {
                        if (!cur.tLen[j]) { if (se || st == 0) continue; se = true; }
                        else if (!pairOk(cur.t[j][cur.tLen[j] - 1], ci)) continue;
                        State ns = cur; for (int m = 0; m < len; ++m) ns.t[j][ns.tLen[j]++] = cur.t[i][st + m];
                        ns.tLen[i] = static_cast<uint8_t>(st); clearRuns(ns);
                        if (push(uid, ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(4 + i), static_cast<uint8_t>(st), static_cast<uint8_t>(4 + j)})) { res.statesExplored = exp; return res; }
                    }
                }
            }
        }
        res.statesExplored = exp; return res;
    }

    return res;
}

SolveResult solveFiftyTwoSortBoard(
    const SolitaireBoard& initialBoard,
    uint32_t maxStates,
    float timeoutMs,
    std::atomic<bool>* cancelSignal
) {
    SolveResult result{};
    const auto startTime = std::chrono::steady_clock::now();
    const auto& piles = initialBoard.piles();
    constexpr int kNumStg = 6;
    constexpr size_t kHeapStart = 4u + static_cast<size_t>(kNumStg);
    if (piles.size() < kHeapStart + 52u) {
        return result;
    }

    // Precompute OBB blocking bitmask for the 52 scattered heap slots (zones 10..61)
    std::array<uint64_t, 52> blockMask{};
    std::array<Card, 52> heapCards{};
    uint64_t initHeapMask = 0ULL;
    for (size_t i = 0; i < 52u; ++i) {
        if (!piles[kHeapStart + i].cards.empty()) {
            heapCards[i] = piles[kHeapStart + i].cards[0];
            initHeapMask |= (1ULL << i);
        }
    }
    const float cw = initialBoard.cardWidth();
    const float ch = initialBoard.cardHeight();
    for (size_t i = 0; i < 52u; ++i) {
        if (!(initHeapMask & (1ULL << i))) continue;
        for (size_t j = 0; j < 52u; ++j) {
            if (i == j || !(initHeapMask & (1ULL << j))) continue;
            if (ScriptRuleEngine::isCardBlockedByPile(piles, kHeapStart + i, 0u, kHeapStart + j, cw, ch)) {
                blockMask[i] |= (1ULL << j);
            }
        }
    }

    struct State {
        uint64_t heapMask{0ULL};
        std::array<uint8_t, 4> fRank{0, 0, 0, 0};
        std::array<uint8_t, 4> fSuit{255, 255, 255, 255};
        std::array<std::vector<Card>, kNumStg> stg;
    };

    State root;
    root.heapMask = initHeapMask;
    for (size_t f = 0; f < 4u; ++f) {
        if (!piles[f].cards.empty()) {
            root.fRank[f] = static_cast<uint8_t>(piles[f].cards.back().rank);
            root.fSuit[f] = static_cast<uint8_t>(piles[f].cards.back().suit);
        }
    }
    for (int s = 0; s < kNumStg; ++s) {
        root.stg[s] = piles[4u + static_cast<size_t>(s)].cards;
    }

    auto findFoundation = [](const State& st, const Card& c) noexcept -> int {
        const uint8_t r = static_cast<uint8_t>(c.rank);
        const uint8_t s = static_cast<uint8_t>(c.suit);
        if (r == 1u) {
            for (int f = 0; f < 4; ++f) {
                if (st.fRank[f] == 0u) return f;
            }
            return -1;
        }
        for (int f = 0; f < 4; ++f) {
            if (st.fRank[f] > 0u && st.fSuit[f] == s && st.fRank[f] + 1u == r) {
                return f;
            }
        }
        return -1;
    };

    auto hashState = [](const State& st) noexcept -> uint64_t {
        uint64_t h = 14695981039346656037ULL;
        auto mix = [&](uint64_t v) noexcept {
            h ^= v;
            h *= 1099511628211ULL;
        };
        mix(st.heapMask);
        for (int f = 0; f < 4; ++f) {
            mix((static_cast<uint64_t>(st.fSuit[f]) << 8) | st.fRank[f]);
        }
        std::array<uint64_t, kNumStg> colH{};
        for (int s = 0; s < kNumStg; ++s) {
            uint64_t chVal = 14695981039346656037ULL;
            for (const auto& c : st.stg[s]) {
                chVal ^= (static_cast<uint64_t>(c.suit) << 8) | static_cast<uint64_t>(c.rank);
                chVal *= 1099511628211ULL;
            }
            colH[s] = chVal;
        }
        std::sort(colH.begin(), colH.end());
        for (uint64_t v : colH) mix(v);
        return h;
    };

    auto scoreState = [&](const State& st) noexcept -> int {
        int fCards = st.fRank[0] + st.fRank[1] + st.fRank[2] + st.fRank[3];
        int emptyStg = 0;
        int buildBonus = 0;
        for (int s = 0; s < kNumStg; ++s) {
            if (st.stg[s].empty()) {
                ++emptyStg;
            } else if (st.stg[s].size() > 1u) {
                buildBonus += static_cast<int>(st.stg[s].size() - 1u) * 18;
            }
        }
        int openHeap = 0;
        for (size_t i = 0; i < 52u; ++i) {
            if ((st.heapMask & (1ULL << i)) && ((st.heapMask & blockMask[i]) == 0ULL)) {
                ++openHeap;
            }
        }
        return fCards * 250 + buildBonus + emptyStg * 32 + openHeap * 4;
    };

    struct Node {
        State st;
        uint32_t parent{UINT32_MAX};
        SolverMove move{};
        int score{0};
        uint16_t depth{0};
    };

    std::vector<Node> nodes;
    nodes.reserve(std::min<size_t>(static_cast<size_t>(maxStates) + 256u, 65536u));

    auto cmp = [&nodes](uint32_t a, uint32_t b) noexcept {
        if (nodes[a].score != nodes[b].score) return nodes[a].score < nodes[b].score;
        return nodes[a].depth > nodes[b].depth;
    };
    std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp);
    FlatHashSet64 visited;
    visited.reserve(std::min<size_t>(static_cast<size_t>(maxStates) * 2u, 65536u));

    Node rootNode{};
    rootNode.st = std::move(root);
    rootNode.score = scoreState(rootNode.st);
    nodes.push_back(std::move(rootNode));
    visited.insert(hashState(nodes[0].st));
    pq.push(0u);

    auto reconstruct = [&](uint32_t idx) {
        std::vector<SolverMove> path;
        for (uint32_t cur = idx; cur != UINT32_MAX && nodes[cur].parent != UINT32_MAX; cur = nodes[cur].parent) {
            path.push_back(nodes[cur].move);
        }
        std::reverse(path.begin(), path.end());
        return path;
    };

    while (!pq.empty() && result.statesExplored < maxStates) {
        if ((result.statesExplored & 255u) == 0u) {
            if (cancelSignal && cancelSignal->load(std::memory_order_relaxed)) {
                result.timedOut = true;
                break;
            }
            const float elapsed = std::chrono::duration<float, std::milli>(
                std::chrono::steady_clock::now() - startTime).count();
            if (elapsed >= timeoutMs) {
                result.timedOut = true;
                break;
            }
        }

        const uint32_t curIdx = pq.top();
        pq.pop();
        ++result.statesExplored;

        const State cur = nodes[curIdx].st;
        const int totalF = cur.fRank[0] + cur.fRank[1] + cur.fRank[2] + cur.fRank[3];
        if (totalF >= 52) {
            result.solved = true;
            result.moves = reconstruct(curIdx);
            return result;
        }

        const uint16_t nextDepth = static_cast<uint16_t>(nodes[curIdx].depth + 1u);
        auto tryPush = [&](State&& nxt, SolverMove mv) -> bool {
            const uint64_t h = hashState(nxt);
            if (!visited.insert(h).second) return false;
            Node nn{};
            nn.score = scoreState(nxt) - static_cast<int>(nextDepth) * 2;
            nn.st = std::move(nxt);
            nn.parent = curIdx;
            nn.move = mv;
            nn.depth = nextDepth;
            const uint32_t newIdx = static_cast<uint32_t>(nodes.size());
            nodes.push_back(std::move(nn));
            pq.push(newIdx);
            return true;
        };

        // 1. Forced foundation move (cards never leave foundations in 52 Sort)
        bool forcedFoundation = false;
        for (int s = 0; s < kNumStg && !forcedFoundation; ++s) {
            if (cur.stg[s].empty()) continue;
            const Card c = cur.stg[s].back();
            const int tf = findFoundation(cur, c);
            if (tf >= 0) {
                State nxt = cur;
                nxt.stg[s].pop_back();
                nxt.fRank[tf] = static_cast<uint8_t>(c.rank);
                nxt.fSuit[tf] = static_cast<uint8_t>(c.suit);
                SolverMove mv{};
                mv.action = SolverMove::Action::MoveCards;
                mv.fromPile = static_cast<uint8_t>(4 + s);
                mv.toPile = static_cast<uint8_t>(tf);
                mv.cardIndex = static_cast<uint8_t>(cur.stg[s].size() - 1u);
                tryPush(std::move(nxt), mv);
                forcedFoundation = true;
            }
        }
        for (size_t i = 0; i < 52u && !forcedFoundation; ++i) {
            if (!(cur.heapMask & (1ULL << i)) || ((cur.heapMask & blockMask[i]) != 0ULL)) continue;
            const Card c = heapCards[i];
            const int tf = findFoundation(cur, c);
            if (tf >= 0) {
                State nxt = cur;
                nxt.heapMask &= ~(1ULL << i);
                nxt.fRank[tf] = static_cast<uint8_t>(c.rank);
                nxt.fSuit[tf] = static_cast<uint8_t>(c.suit);
                SolverMove mv{};
                mv.action = SolverMove::Action::MoveCards;
                mv.fromPile = static_cast<uint8_t>(kHeapStart + i);
                mv.toPile = static_cast<uint8_t>(tf);
                mv.cardIndex = 0u;
                tryPush(std::move(nxt), mv);
                forcedFoundation = true;
            }
        }
        if (forcedFoundation) continue;

        // 2. Staging -> Staging moves
        int firstEmptyStg = -1;
        for (int s = 0; s < kNumStg; ++s) {
            if (cur.stg[s].empty()) {
                firstEmptyStg = s;
                break;
            }
        }
        for (int s = 0; s < kNumStg; ++s) {
            if (cur.stg[s].empty()) continue;
            const Card c = cur.stg[s].back();
            for (int t = 0; t < kNumStg; ++t) {
                if (s == t) continue;
                if (cur.stg[t].empty()) {
                    if (t != firstEmptyStg || cur.stg[s].size() <= 1u) continue;
                } else {
                    const Card top = cur.stg[t].back();
                    if (static_cast<int>(c.rank) != static_cast<int>(top.rank) - 1) {
                        continue;
                    }
                }
                State nxt = cur;
                nxt.stg[s].pop_back();
                nxt.stg[t].push_back(c);
                SolverMove mv{};
                mv.action = SolverMove::Action::MoveCards;
                mv.fromPile = static_cast<uint8_t>(4 + s);
                mv.toPile = static_cast<uint8_t>(4 + t);
                mv.cardIndex = static_cast<uint8_t>(cur.stg[s].size() - 1u);
                tryPush(std::move(nxt), mv);
            }
        }

        // 3. Unblocked Heap -> Staging moves
        for (size_t i = 0; i < 52u; ++i) {
            if (!(cur.heapMask & (1ULL << i)) || ((cur.heapMask & blockMask[i]) != 0ULL)) continue;
            const Card c = heapCards[i];
            for (int t = 0; t < kNumStg; ++t) {
                if (cur.stg[t].empty()) {
                    if (t != firstEmptyStg) continue;
                } else {
                    const Card top = cur.stg[t].back();
                    if (static_cast<int>(c.rank) != static_cast<int>(top.rank) - 1) {
                        continue;
                    }
                }
                State nxt = cur;
                nxt.heapMask &= ~(1ULL << i);
                nxt.stg[t].push_back(c);
                SolverMove mv{};
                mv.action = SolverMove::Action::MoveCards;
                mv.fromPile = static_cast<uint8_t>(kHeapStart + i);
                mv.toPile = static_cast<uint8_t>(4 + t);
                mv.cardIndex = 0u;
                tryPush(std::move(nxt), mv);
            }
        }
    }

    return result;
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
        const RpgCrawlConfig cfg = extractRpgCrawlConfig(initialBoard);
        return solveRpgCrawlBoard(initialBoard, cfg, maxStates, timeoutMs, cancelSignal);
    }

    const std::string& fastId = initialBoard.activeGameDef().id;
    if (fastId == "fifty_two_sort") {
        return solveFiftyTwoSortBoard(initialBoard, maxStates, timeoutMs, cancelSignal);
    }
    if (fastId == "crazy_quilt" || fastId == "indian_carpet") {
        return solveCrazyQuiltBoard(initialBoard, maxStates, timeoutMs, cancelSignal);
    }
    if (fastId == "imaginary_thirteen") {
        return solveImaginaryThirteenBoard(initialBoard, maxStates, timeoutMs, cancelSignal);
    }
    if (fastId == "st_helena" || fastId == "box_kite" || fastId == "louis" || fastId == "capricieuse") {
        return solveStHelenaBoard(initialBoard, maxStates, timeoutMs, cancelSignal);
    }
    if (fastId == "zodiac") {
        return solveZodiacBoard(initialBoard, maxStates, timeoutMs, cancelSignal);
    }
    if (fastId == "archway" || fastId == "relaxed_archway") {
        return solveArchwayBoard(initialBoard, maxStates, timeoutMs, cancelSignal);
    }
    if (fastId == "contradance" || fastId == "precedence" || fastId == "patriarchs" ||
        fastId == "picture_patience" || fastId == "babette" || fastId == "labyrinth" ||
        fastId == "parallels" || fastId == "moojub" || fastId == "grand_duchess" ||
        fastId == "parisienne") {
        return solveDeterministicWasteBoard(initialBoard, maxStates, timeoutMs, cancelSignal);
    }
    if (fastId == "salic_law" || fastId == "laggard_lady" || fastId == "glencoe" ||
        fastId == "faerie_queen") {
        return solveSalicLawBoard(initialBoard, maxStates, timeoutMs, cancelSignal);
    }
    if (fastId == "colours" || fastId == "last_chance" || fastId == "birthday" ||
        fastId == "jubilee") {
        return solveWastePackBoard(initialBoard, maxStates, timeoutMs, cancelSignal);
    }
    if (fastId == "perpetual_motion") {
        return solvePerpetualMotionBoard(initialBoard, maxStates, timeoutMs, cancelSignal);
    }
    if (fastId == "nivernaise" || fastId == "tournament" || fastId == "cicely" || fastId == "kingsdown_eights") {
        return solveNivernaiseBoard(initialBoard, maxStates, timeoutMs, cancelSignal);
    }
    if (fastId == "aces_and_kings") {
        return solveAcesAndKingsBoard(initialBoard, maxStates, timeoutMs, cancelSignal);
    }
    if (fastId == "granada" || fastId == "german_patience" || fastId == "rosamunds_bower") {
        return solveGranadaAndRosamundBoard(initialBoard, maxStates, timeoutMs, cancelSignal);
    }
    if (fastId == "belvedere" || fastId == "algerian" || fastId == "british_square" ||
        fastId == "the_plot" || fastId == "carthage" || fastId == "casket") {
        return solveBelvedereAndPlotBoard(initialBoard, maxStates, timeoutMs, cancelSignal);
    }
    if (fastId == "devils_grip" || fastId == "virginia_reel" || fastId == "british_constitution" ||
        fastId == "following" || fastId == "gavotte" || fastId == "rouge_et_noir" ||
        fastId == "seven_devils" || fastId == "grandmothers_patience" || fastId == "curds_and_whey") {
        return solveFinalNineBoard(initialBoard, maxStates, timeoutMs, cancelSignal);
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
        activeDef.foundationMode == "custom" ||
        (activeDef.foundationMode == "rank_up" && activeDef.id != "frog" && activeDef.id != "fly") ||
        activeDef.foundationMode == "discard" ||
        activeDef.foundationMode == "none" ||
        activeDef.foundationMode == "any_suit_up" ||
        activeDef.foundationMode == "any_suit_wrap" ||
        (activeDef.emptyTableau == "custom" && activeDef.id != "nine_across" && activeDef.id != "agnes") ||
        activeDef.stockDealMode == "custom" ||
        (activeDef.layout == "grid" && activeDef.mechanic != "clearing" && activeDef.id != "tableau") ||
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

            // Build human-readable notations by replaying the winning moves on initialBoard
            SolitaireBoard replayBoard = initialBoard;
            std::vector<SolverMove> path;
            path.reserve(compactPath.size());
            for (const auto& cm : compactPath) {
                SolverMove sm;
                sm.action = cm.action;
                sm.fromPile = cm.fromPile;
                sm.cardIndex = cm.cardIndex;
                sm.toPile = cm.toPile;
                sm.secondFromPile = cm.secondFromPile;
                sm.notation = buildMoveNotation(replayBoard, sm);
                path.push_back(sm);

                if (sm.action == SolverMove::Action::DrawStock) {
                    replayBoard.drawFromStock();
                } else if (sm.action == SolverMove::Action::PairPyramid) {
                    replayBoard.executePyramidPair(sm.fromPile, sm.secondFromPile, sm.toPile);
                } else {
                    replayBoard.executeMove(sm.fromPile, sm.cardIndex, sm.toPile, true);
                }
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
            // Pyramid Kings
            for (size_t i = 0; i < currentBoard.numPiles; ++i) {
                if (!isCardPlayableInPyramid(currentBoard, i) || currentBoard.piles[i].empty()) continue;
                const auto& c = currentBoard.piles[i].back();
                if (c.rank() == Rank::King) {
                    CompactMove cm{SolverMove::Action::MoveCards, static_cast<uint8_t>(i), static_cast<uint8_t>(currentBoard.piles[i].count - 1), 2};
                    candidates.push_back(cm);
                }
            }

            // Pyramid Pairs totaling 13
            for (size_t a = 0; a < currentBoard.numPiles; ++a) {
                if (!isCardPlayableInPyramid(currentBoard, a) || currentBoard.piles[a].empty()) continue;
                int rankA = static_cast<int>(currentBoard.piles[a].back().rank());
                for (size_t b = a + 1; b < currentBoard.numPiles; ++b) {
                    if (!isCardPlayableInPyramid(currentBoard, b) || currentBoard.piles[b].empty()) continue;
                    int rankB = static_cast<int>(currentBoard.piles[b].back().rank());
                    if (rankA + rankB == 13) {
                        CompactMove cm{SolverMove::Action::PairPyramid, static_cast<uint8_t>(a), static_cast<uint8_t>(currentBoard.piles[a].count - 1), 2, static_cast<uint8_t>(b)};
                        candidates.push_back(cm);
                    }
                }
            }

            // Draw Stock
            if (currentBoard.numPiles > 0 && (!currentBoard.piles[0].empty() || (currentBoard.numPiles > 1 && !currentBoard.piles[1].empty() && currentStockRecycles < 3))) {
                CompactMove cm{SolverMove::Action::DrawStock, 0, 0, 1};
                candidates.push_back(cm);
            }
        } else if (rules.mechanic == SolverMechanic::Clearing) {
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
            if (rules.foundationMode == FoundationMode::SuitUp ||
                (noTabToTab && (rules.foundationMode == FoundationMode::DualUpDown ||
                                rules.foundationMode == FoundationMode::RankUp))) {
                for (size_t s = 0; s < currentBoard.numPiles; ++s) {
                    const auto& src = currentBoard.piles[s];
                    if (src.type == PileType::Foundation || src.type == PileType::Stock || src.empty()) continue;
                    size_t topIdx = src.count - 1;
                    const auto& card = src.cards[topIdx];
                    if (!card.faceUp()) continue;

                    const bool isDominantCandidate =
                        noTabToTab ||
                        (rules.foundationMode == FoundationMode::SuitUp &&
                         (card.rank() == Rank::Ace || card.rank() == Rank::Two ||
                          (rules.moveGroup == MoveGroupRule::SingleCard && rules.tableauBuild == TableauBuildRule::SameSuit)));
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

                        int bestF = findBestFoundation(s, topIdx);
                        if (bestF >= 0) {
                            CompactMove cm{SolverMove::Action::MoveCards, static_cast<uint8_t>(s), static_cast<uint8_t>(topIdx), static_cast<uint8_t>(bestF)};
                            candidates.push_back(cm);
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
                                    if (dst.empty() && !(rules.reserveMask & (1ULL << d))) pushedEmptyTableau = true;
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
                if (currentBoard.numPiles > 0 && currentBoard.piles[0].type == PileType::Stock &&
                    !(rules.tableauBuild == TableauBuildRule::None && !candidates.empty())) {
                    const auto& stock = currentBoard.piles[0];
                    bool canDraw = !stock.empty();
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
                if (nextBoard.piles[0].empty()) {
                    ++nextRecycle;
                }
                ok = drawFromStock(nextBoard, rules);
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
    verifySolutionOnBoard(initialBoard, res, cancelSignal);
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
