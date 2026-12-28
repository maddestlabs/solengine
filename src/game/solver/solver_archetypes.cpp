#include "solver_common.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <queue>
#include <string>
#include <vector>

namespace solengine::solver_detail {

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
    uint32_t maxStates,
    float timeoutMs,
    std::atomic<bool>* cancelSignal
) {
    const RpgCrawlConfig cfg = extractRpgCrawlConfig(initialBoard);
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

        const bool protectRoyals = (def.id != "push_pin");
        const auto isWinState = [&](const BetNode& bn) noexcept {
            if (bn.stockRem != 0) return false;
            if (!protectRoyals) return bn.ribCount <= 2;
            return bn.ribCount == 2 && isBetrothalRoyal(bn.rib[0]) && isBetrothalRoyal(bn.rib[1]);
        };
        if (isWinState(root)) {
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
            const bool isWin = isWinState(child);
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
                if (protectRoyals && isBetrothalRoyal(cur.rib[i])) continue;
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

            // 2-card sandwich discards (between i-1 and i+2) â€” highest priority (top of LIFO stack)
            for (uint8_t i = 1; i + 2 < cur.ribCount; ++i) {
                if (protectRoyals && (isBetrothalRoyal(cur.rib[i]) || isBetrothalRoyal(cur.rib[i + 1]))) continue;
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


bool canUseRankFoundationSolver(const SolitaireBoard& board) noexcept {
    const auto& def = board.activeGameDef();
    if (def.id == "frog" || def.id == "fly" || def.id == "fanny") return false;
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
            // Notations populated in single-pass verifyAndAnnotateSolution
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

            // 1c. Corner -> Hub (symmetry: skip duplicate corner sizes â€” all have identical top rank needH)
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
        // Notations populated in single-pass verifyAndAnnotateSolution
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
            // Notations populated in single-pass verifyAndAnnotateSolution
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
        // Notations populated in single-pass verifyAndAnnotateSolution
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

        // Tableau/waste piles are completely symmetric â€” sort their per-pile hashes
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
            // Notations populated in single-pass verifyAndAnnotateSolution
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
        // Notations populated in single-pass verifyAndAnnotateSolution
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

} // namespace solengine::solver_detail