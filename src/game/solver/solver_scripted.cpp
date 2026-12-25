#include "solver_common.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <queue>
#include <string>
#include <vector>

namespace solengine::solver_detail {

namespace {

uint64_t hashScriptedSnapshot(const SolitaireBoard::ScriptedSnapshot& snap) noexcept {
    uint64_t h = kFnvOffsetBasis;
    auto mix = [&](uint64_t v) noexcept {
        h ^= v;
        h *= kFnvPrime;
    };
    for (const auto& p : snap.piles) {
        mix(0xFF00u | static_cast<uint64_t>(p.cards.size()));
        for (const auto& c : p.cards) {
            mix(static_cast<uint64_t>(c.id) |
                (c.faceUp ? 0x100ull : 0ull) |
                (static_cast<uint64_t>(c.tags.size()) << 12));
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

} // namespace

SolveResult solveScriptedBoard(
    const SolitaireBoard& initialBoard,
    uint32_t maxStates,
    float timeoutMs,
    std::atomic<bool>* cancelSignal
) {
    const auto startTime = std::chrono::high_resolution_clock::now();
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
        uint32_t parentId{0};
        uint32_t depth{0};
        int32_t score{0};
        CompactMove move{};
        uint16_t actionIdIdx{UINT16_MAX};
        SolitaireBoard::ScriptedSnapshot snapshot;
    };

    std::vector<ScriptNode> nodes;
    nodes.reserve(std::min<size_t>(maxStates, 4096u));
    std::vector<std::string> internedActions;

    auto internAction = [&](const std::string& actionId) -> uint16_t {
        for (size_t i = 0; i < internedActions.size(); ++i) {
            if (internedActions[i] == actionId) return static_cast<uint16_t>(i);
        }
        const uint16_t idx = static_cast<uint16_t>(internedActions.size());
        internedActions.push_back(actionId);
        return idx;
    };

    auto reconstructPath = [&](uint32_t leafId) {
        std::vector<SolverMove> path;
        uint32_t trace = leafId;
        while (trace != 0) {
            SolverMove sm = toSolverMove(nodes[trace].move);
            if (nodes[trace].actionIdIdx != UINT16_MAX) {
                sm.actionId = internedActions[nodes[trace].actionIdIdx];
            }
            path.push_back(std::move(sm));
            trace = nodes[trace].parentId;
        }
        std::reverse(path.begin(), path.end());
        return path;
    };

    auto cmp = [&nodes](uint32_t a, uint32_t b) noexcept {
        return nodes[a].score < nodes[b].score;
    };
    std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> open(cmp);
    FlatHashSet64 visited;
    visited.reserve(std::min<size_t>(static_cast<size_t>(maxStates) * 2u, 8192u));

    ScriptNode root{};
    root.snapshot = simBoard.captureSnapshot();
    root.score = simBoard.evaluateScriptHeuristic();
    visited.insert(hashScriptedSnapshot(root.snapshot));
    nodes.push_back(std::move(root));
    open.push(0);

    const uint32_t cappedMax = std::min<uint32_t>(maxStates, 250000u);
    uint32_t bestPartialId = 0;
    int32_t bestPartialScore = -2147483647;

    while (!open.empty()) {
        if ((result.statesExplored & 15u) == 0u) {
            if (cancelSignal && cancelSignal->load(std::memory_order_relaxed)) {
                result.cancelled = true;
                break;
            }
            const float elapsed = std::chrono::duration<float, std::milli>(
                std::chrono::high_resolution_clock::now() - startTime).count();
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

        const SolitaireBoard::ScriptedSnapshot curSnap = nodes[curId].snapshot;
        const uint32_t curDepth = nodes[curId].depth;
        const uint32_t maxDepth = (maxStates > 32000u) ? 640u : 256u;
        if (curDepth >= maxDepth) continue;

        auto tryPushChild = [&](CompactMove mv, uint16_t actionIdx = UINT16_MAX) -> bool {
            const GameStatus st = simBoard.gameStatus();
            if (st == GameStatus::Defeat) {
                return false;
            }
            auto childSnap = simBoard.captureSnapshot();
            const uint64_t h = hashScriptedSnapshot(childSnap);
            if (!visited.insert(h).second && st != GameStatus::Victory) {
                return false;
            }

            const uint32_t childId = static_cast<uint32_t>(nodes.size());
            const uint32_t childDepth = curDepth + 1u;
            const int32_t childScore = simBoard.evaluateScriptHeuristic() - static_cast<int32_t>(childDepth) * 2;

            ScriptNode child{};
            child.parentId = curId;
            child.depth = childDepth;
            child.score = childScore;
            child.move = mv;
            child.actionIdIdx = actionIdx;
            child.snapshot = std::move(childSnap);
            nodes.push_back(std::move(child));

            if (childDepth >= 2u && childScore > bestPartialScore) {
                bestPartialScore = childScore;
                bestPartialId = childId;
            }

            if (st == GameStatus::Victory) {
                result.moves = reconstructPath(childId);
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
                    result.cancelled = true;
                    result.solveTimeMs = std::chrono::duration<float, std::milli>(
                        std::chrono::high_resolution_clock::now() - startTime).count();
                    return result;
                }
                if (simBoard.hasScriptStockClick() && curSnap.piles[p].type == PileType::Stock) continue;
                if (adef.mechanic == "clearing" && curSnap.piles[p].type == PileType::Foundation) continue;
                const size_t cCount = curSnap.piles[p].cards.size();
                if (cCount == 0) continue;
                const size_t cIdx = cCount - 1;
                if (simBoard.hasScriptCanPick() && !simBoard.canPickScriptCard(static_cast<uint8_t>(p), cIdx)) continue;
                // For pair-targeting games (e.g. Thirteens Infinite, Apophis, Triangle), on_card_click
                // on non-Kings only sets a UI selection highlight; pairs are enumerated directly in Step 3.
                if (simBoard.hasScriptCanTarget() && static_cast<int>(curSnap.piles[p].cards[cIdx].rank) < 10) continue;
                CompactMove mv{SolverMove::Action::ClickCard, static_cast<uint8_t>(p), static_cast<uint8_t>(cIdx), static_cast<uint8_t>(p)};
                if (simBoard.smartMove(static_cast<uint8_t>(p), cIdx)) {
                    if (tryPushChild(mv)) {
                        result.solveTimeMs = std::chrono::duration<float, std::milli>(
                            std::chrono::high_resolution_clock::now() - startTime).count();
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
                (adef.tableauBuild != "alt_color" || adef.id == "persian_patience");
            simBoard.restoreSnapshot(curSnap);

            // Fast dominance pass: take safe foundation promotions immediately
            if (forceFoundations) {
                for (size_t p = 0; p < pCount && !tookForcedFoundation; ++p) {
                    if (curSnap.piles[p].type == PileType::Foundation) continue;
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
                        CompactMove mv{SolverMove::Action::MoveCards, static_cast<uint8_t>(p), static_cast<uint8_t>(cIdx), static_cast<uint8_t>(dst)};
                        if (simBoard.executeMove(static_cast<uint8_t>(p), cIdx, static_cast<uint8_t>(dst), false)) {
                            if (tryPushChild(mv)) {
                                result.solveTimeMs = std::chrono::duration<float, std::milli>(
                                    std::chrono::high_resolution_clock::now() - startTime).count();
                                return result;
                            }
                            simBoard.restoreSnapshot(curSnap);
                            tookForcedFoundation = true;
                            break;
                        }
                    }
                }
            }

            if (!tookForcedFoundation) {
                const bool isPersianRug = (adef.id == "persian_rug");
                const bool isMillCell = (adef.id == "milligan_cell");
                for (size_t p = 0; p < pCount; ++p) {
                    if (cancelSignal && cancelSignal->load(std::memory_order_relaxed)) {
                        result.cancelled = true;
                        result.solveTimeMs = std::chrono::duration<float, std::milli>(
                            std::chrono::high_resolution_clock::now() - startTime).count();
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
                        bool seenEmptySym = false;
                        for (size_t dst = 0; dst < pCount; ++dst) {
                            if (dst == p) continue;
                            const auto dstType = curSnap.piles[dst].type;
                            if (dstType == PileType::Stock || dstType == PileType::Waste) continue;
                            if (gridGapOnly && dstType == PileType::Tableau && !curSnap.piles[dst].cards.empty()) continue;
                            if (isPersianRug && dst >= 8 && dst <= 71) continue;
                            if (dstType == PileType::FreeCell && curSnap.piles[dst].cards.empty()) {
                                if (seenEmptyFreeCell) continue;
                                seenEmptyFreeCell = true;
                            }
                            if (((isMillCell && dst >= 18 && dst <= 21) ||
                                 (dstType == PileType::Tableau &&
                                  (adef.tableauBuild == "any" || (adef.tableauBuild == "none" && adef.id != "four_winds")))) &&
                                curSnap.piles[dst].cards.empty()) {
                                if (seenEmptySym) continue;
                                seenEmptySym = true;
                            }
                            if (!simBoard.canMoveCards(static_cast<uint8_t>(p), cIdx, static_cast<uint8_t>(dst))) {
                                continue;
                            }
                            CompactMove mv{SolverMove::Action::MoveCards, static_cast<uint8_t>(p), static_cast<uint8_t>(cIdx), static_cast<uint8_t>(dst)};
                            if (simBoard.executeMove(static_cast<uint8_t>(p), cIdx, static_cast<uint8_t>(dst), false)) {
                                if (tryPushChild(mv)) {
                                    result.solveTimeMs = std::chrono::duration<float, std::milli>(
                                        std::chrono::high_resolution_clock::now() - startTime).count();
                                    return result;
                                }
                                simBoard.restoreSnapshot(curSnap);
                            }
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
                        CompactMove mv{SolverMove::Action::MoveCards, static_cast<uint8_t>(p), static_cast<uint8_t>(cIdx), static_cast<uint8_t>(dst)};
                        if (tryPushChild(mv)) {
                            result.solveTimeMs = std::chrono::duration<float, std::milli>(
                                std::chrono::high_resolution_clock::now() - startTime).count();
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
            CompactMove mv{SolverMove::Action::DrawStock};
            if (simBoard.drawFromStock()) {
                if (tryPushChild(mv)) {
                    result.solveTimeMs = std::chrono::duration<float, std::milli>(
                        std::chrono::high_resolution_clock::now() - startTime).count();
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
                    CompactMove mv{SolverMove::Action::CardAction};
                    const uint16_t aIdx = internAction(actionId);
                    if (tryPushChild(mv, aIdx)) {
                        result.solveTimeMs = std::chrono::duration<float, std::milli>(
                            std::chrono::high_resolution_clock::now() - startTime).count();
                        return result;
                    }
                }
            }
        }
    }

    if (!result.solved && !result.cancelled && bestPartialId != 0) {
        result.moves = reconstructPath(bestPartialId);
        result.isPartialDemo = !result.moves.empty();
    }

    result.solveTimeMs = std::chrono::duration<float, std::milli>(
        std::chrono::high_resolution_clock::now() - startTime).count();
    return result;
}

} // namespace solengine::solver_detail
