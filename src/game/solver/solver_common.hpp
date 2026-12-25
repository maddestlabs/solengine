#ifndef SOLENGINE_SOLVER_COMMON_HPP
#define SOLENGINE_SOLVER_COMMON_HPP

#include "solengine/solitaire_solver.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <queue>
#include <string>
#include <type_traits>
#include <vector>

namespace solengine::solver_detail {

// ============================================================================
// FNV-1a & Card Packing Helpers
// ============================================================================

inline constexpr uint64_t kFnvOffsetBasis = 14695981039346656037ULL;
inline constexpr uint64_t kFnvPrime = 1099511628211ULL;

inline uint64_t fnvMix(uint64_t h, uint64_t v) noexcept {
    h ^= v;
    return h * kFnvPrime;
}

inline uint64_t fnvMixByte(uint64_t h, uint8_t b) noexcept {
    h ^= b;
    return h * kFnvPrime;
}

inline uint8_t pack2dCard(const Card& c) noexcept {
    return static_cast<uint8_t>((static_cast<uint8_t>(c.suit) << 4) | static_cast<uint8_t>(c.rank));
}
inline uint8_t c2dSuit(uint8_t c) noexcept { return c >> 4; }
inline uint8_t c2dRank(uint8_t c) noexcept { return c & 0x0F; }

// ============================================================================
// Open-Addressing 64-Bit Hash Set (Zero Per-Node Heap Allocations)
// ============================================================================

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

// ============================================================================
// Fixed-Capacity Zero-Heap Pile Helper (for Specialized Native Solvers)
// ============================================================================

template <size_t MaxN>
struct SmallPile {
    static_assert(MaxN <= 255, "SmallPile capacity must fit in uint8_t");
    uint8_t cards[MaxN]{};
    uint8_t count{0};

    [[nodiscard]] bool empty() const noexcept { return count == 0; }
    [[nodiscard]] uint8_t size() const noexcept { return count; }
    [[nodiscard]] uint8_t back() const noexcept { return cards[count - 1]; }
    [[nodiscard]] uint8_t& back() noexcept { return cards[count - 1]; }
    [[nodiscard]] uint8_t operator[](size_t i) const noexcept { return cards[i]; }
    [[nodiscard]] uint8_t& operator[](size_t i) noexcept { return cards[i]; }
    [[nodiscard]] const uint8_t* begin() const noexcept { return cards; }
    [[nodiscard]] const uint8_t* end() const noexcept { return cards + count; }
    [[nodiscard]] uint8_t* begin() noexcept { return cards; }
    [[nodiscard]] uint8_t* end() noexcept { return cards + count; }

    void push_back(uint8_t v) noexcept {
        if (count < MaxN) cards[count++] = v;
    }
    void pop_back() noexcept {
        if (count > 0) --count;
    }
    void clear() noexcept { count = 0; }
    void resize(size_t n) noexcept {
        count = static_cast<uint8_t>(std::min<size_t>(n, MaxN));
    }
};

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

static constexpr size_t kMaxCardsPerPile = 184;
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

// Compact packed representation for storing open/closed nodes in the search arena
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

inline CompactBoard fromSolitaireBoard(const SolitaireBoard& board) {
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

struct CompactMove {
    SolverMove::Action action{SolverMove::Action::MoveCards};
    uint8_t fromPile{0};
    uint8_t cardIndex{0};
    uint8_t toPile{0};
    uint8_t secondFromPile{255};
};

inline SolverMove toSolverMove(const CompactMove& cm) noexcept {
    SolverMove sm{};
    sm.action = cm.action;
    sm.fromPile = cm.fromPile;
    sm.cardIndex = cm.cardIndex;
    sm.toPile = cm.toPile;
    sm.secondFromPile = cm.secondFromPile;
    return sm;
}

// ============================================================================
// Unified Best-First Search Driver (for New & Migrated Specialized Solvers)
// ============================================================================
//
// Policy requirements:
//   uint64_t hash(const State&) const noexcept;
//   int32_t  score(const State&) const noexcept;
//   bool     isGoal(const State&) const noexcept;
//   void     expand(const State&, auto&& emit) const;
//     where emit(State&& nextState, CompactMove mv) -> bool (returns true if goal reached)

struct SearchLimits {
    uint32_t maxStates{65000};
    float timeoutMs{2500.0f};
    uint16_t maxDepth{400};
    uint32_t clockCheckMask{63u};
    std::atomic<bool>* cancelSignal{nullptr};
    bool trackPartialDemo{false};
};

template <typename State, typename Policy>
SolveResult runBestFirstSearch(
    State rootState,
    const Policy& policy,
    const SearchLimits& limits
) {
    const auto startTime = std::chrono::high_resolution_clock::now();
    SolveResult result{};

    if (policy.isGoal(rootState)) {
        result.solved = true;
        return result;
    }

    struct Node {
        State st;
        uint32_t parent{UINT32_MAX};
        CompactMove move{};
        int32_t score{0};
        uint16_t depth{0};
    };

    std::vector<Node> nodes;
    nodes.reserve(std::min<size_t>(static_cast<size_t>(limits.maxStates) + 256u, 65536u));

    auto cmp = [&nodes](uint32_t a, uint32_t b) noexcept {
        if (nodes[a].score != nodes[b].score) return nodes[a].score < nodes[b].score;
        return nodes[a].depth > nodes[b].depth;
    };
    std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp);

    FlatHashSet64 visited;
    visited.reserve(std::min<size_t>(static_cast<size_t>(limits.maxStates) * 2u, 65536u));

    const uint64_t rootHash = policy.hash(rootState);
    const int32_t rootScore = policy.score(rootState);
    visited.insert(rootHash);
    nodes.push_back(Node{std::move(rootState), UINT32_MAX, CompactMove{}, rootScore, 0u});
    pq.push(0u);

    uint32_t states = 0;
    uint32_t bestPartialId = 0;
    int32_t bestPartialScore = -2147483647;

    auto reconstructPath = [&](uint32_t leafId) {
        std::vector<SolverMove> path;
        for (uint32_t u = leafId; u != UINT32_MAX && nodes[u].parent != UINT32_MAX; u = nodes[u].parent) {
            path.push_back(toSolverMove(nodes[u].move));
        }
        std::reverse(path.begin(), path.end());
        return path;
    };

    while (!pq.empty()) {
        const uint32_t cur = pq.top();
        pq.pop();
        ++states;

        if ((states & limits.clockCheckMask) == 0u) {
            if (limits.cancelSignal && limits.cancelSignal->load(std::memory_order_relaxed)) {
                result.cancelled = true;
                break;
            }
            const float elapsed = std::chrono::duration<float, std::milli>(
                std::chrono::high_resolution_clock::now() - startTime).count();
            if (elapsed >= limits.timeoutMs || states >= limits.maxStates) {
                result.timedOut = true;
                break;
            }
        }

        if (nodes[cur].depth >= limits.maxDepth) continue;

        const State st = nodes[cur].st;
        const uint16_t nextDepth = static_cast<uint16_t>(nodes[cur].depth + 1u);
        bool solvedNow = false;

        auto emit = [&](State nextState, CompactMove mv) -> bool {
            if (solvedNow) return true;
            const bool goal = policy.isGoal(nextState);
            if (!goal && !visited.insert(policy.hash(nextState)).second) {
                return false;
            }
            const int32_t sc = policy.score(nextState);
            const uint32_t nid = static_cast<uint32_t>(nodes.size());
            nodes.push_back(Node{std::move(nextState), cur, mv, sc, nextDepth});

            if (goal) {
                result.solved = true;
                result.moves = reconstructPath(nid);
                solvedNow = true;
                return true;
            }

            if (limits.trackPartialDemo && nextDepth >= 2u && sc > bestPartialScore) {
                bestPartialScore = sc;
                bestPartialId = nid;
            }
            pq.push(nid);
            return false;
        };

        policy.expand(st, emit);
        if (solvedNow) break;
    }

    if (!result.solved && !result.cancelled && limits.trackPartialDemo && bestPartialId != 0) {
        result.moves = reconstructPath(bestPartialId);
        result.isPartialDemo = !result.moves.empty();
    }

    result.statesExplored = states;
    result.solveTimeMs = std::chrono::duration<float, std::milli>(
        std::chrono::high_resolution_clock::now() - startTime).count();
    return result;
}

// ============================================================================
// Internal Solver Module Entrypoints
// ============================================================================

SolveResult solveScriptedBoard(
    const SolitaireBoard& initialBoard,
    uint32_t maxStates,
    float timeoutMs,
    std::atomic<bool>* cancelSignal
);

bool isRpgCrawlGame(const SolitaireBoard& board) noexcept;
SolveResult solveRpgCrawlBoard(
    const SolitaireBoard& initialBoard,
    uint32_t maxStates,
    float timeoutMs,
    std::atomic<bool>* cancelSignal
);

SolveResult solveRibbonBoard(
    const SolitaireBoard& initialBoard,
    uint32_t maxStates,
    float timeoutMs,
    std::atomic<bool>* cancelSignal
);

bool canUseRankFoundationSolver(const SolitaireBoard& board) noexcept;
SolveResult solveRankFoundationBoard(
    const SolitaireBoard& initialBoard,
    uint32_t maxStates,
    float timeoutMs,
    std::atomic<bool>* cancelSignal
);

bool canUseLayeredSum13Solver(const SolitaireBoard& board) noexcept;
SolveResult solveLayeredSum13Board(
    const SolitaireBoard& initialBoard,
    uint32_t maxStates,
    float timeoutMs,
    std::atomic<bool>* cancelSignal
);

bool trySolveSpecializedBoard(
    const SolitaireBoard& initialBoard,
    uint32_t maxStates,
    float timeoutMs,
    std::atomic<bool>* cancelSignal,
    SolveResult& outResult
);

} // namespace solengine::solver_detail

#endif // SOLENGINE_SOLVER_COMMON_HPP
