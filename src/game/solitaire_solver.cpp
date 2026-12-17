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
                 adef.foundationMode == "custom" || adef.foundationMode == "rank_up") &&
                adef.tableauBuild != "alt_color";
            simBoard.restoreSnapshot(curSnap);

            // Fast dominance pass: take safe foundation promotions immediately
            if (forceFoundations) {
                for (size_t p = 0; p < pCount && !tookForcedFoundation; ++p) {
                    if (simBoard.hasScriptStockClick() && curSnap.piles[p].type == PileType::Stock) continue;
                    const size_t cCount = curSnap.piles[p].cards.size();
                    if (cCount == 0) continue;
                    const size_t cIdx = cCount - 1;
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
                    if (simBoard.hasScriptCanPick() && !simBoard.canPickScriptCard(static_cast<uint8_t>(p), cIdx)) {
                        continue;
                    }
                    bool seenEmptyFreeCell = false;
                    for (size_t dst = 0; dst < pCount; ++dst) {
                        if (dst == p) continue;
                        const auto dstType = curSnap.piles[dst].type;
                        if (dstType == PileType::Stock || dstType == PileType::Waste) continue;
                        if (gridGapOnly && dstType == PileType::Tableau && !curSnap.piles[dst].cards.empty()) continue;
                        if (dstType == PileType::FreeCell && curSnap.piles[dst].cards.empty()) {
                            if (seenEmptyFreeCell) continue;
                            seenEmptyFreeCell = true;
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
    else if (def.id == "congress" || def.id == "corona" || def.id == "red_and_black") { rules.autoRefillFromWaste = true; }
    else if (def.id == "strategy") { rules.strategyPhase = true; rules.allowWasteDropOnly = true; rules.blockStockWhenWasteNonEmpty = true; }
    else if (def.id == "frog" || def.id == "fly") { setRange(15, 15); rules.allowWasteDropOnly = true; rules.blockStockWhenWasteNonEmpty = true; }
    else if (def.id == "sly_fox") { rules.allowWasteDropOnly = true; rules.blockStockWhenWasteNonEmpty = true; rules.blockWasteToFoundation = true; }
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
            if (dst.empty()) return isDown ? (lead.rank() == Rank::King) : (lead.rank() == Rank::Ace);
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

    if (rules.autoRefillFromReserve || rules.autoRefillFromWaste) {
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
            if (b.piles[t].empty() && rules.autoRefillFromWaste) {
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
    if (def.family != "Pyramid" || def.layout != "grid") return false;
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
        (activeDef.layout == "grid" && activeDef.mechanic != "clearing") ||
        activeDef.id == "cruel" ||
        activeDef.id == "three_shuffles_and_a_draw" ||
        activeDef.id == "flower_garden" ||
        activeDef.id == "stalactites" ||
        activeDef.id == "miss_milligan";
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
