#include "solver_common.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <queue>
#include <string>
#include <vector>

namespace solengine::solver_detail {

namespace {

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
        uint64_t h = kFnvOffsetBasis;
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
    FlatHashSet64 visited;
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
        uint64_t h = kFnvOffsetBasis;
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
    FlatHashSet64 visited;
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
        uint64_t h = kFnvOffsetBasis;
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
    FlatHashSet64 visited;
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
        uint64_t h = kFnvOffsetBasis;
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
    FlatHashSet64 visited;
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
        uint64_t h = kFnvOffsetBasis;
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
    FlatHashSet64 visited; visited.insert(hashState(init));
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
        uint64_t h = kFnvOffsetBasis;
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
    FlatHashSet64 visited; visited.insert(hashState(init));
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
        uint64_t h = kFnvOffsetBasis;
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
    FlatHashSet64 vis; vis.insert(hashState(init));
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
        uint64_t h=kFnvOffsetBasis;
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
    FlatHashSet64 vis; vis.insert(hashState(init));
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
        uint64_t h=kFnvOffsetBasis;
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
    FlatHashSet64 vis; vis.insert(hashState(init));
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
            uint64_t h=kFnvOffsetBasis;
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
        FlatHashSet64 vis; vis.insert(hashS(init));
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
            uint64_t h=kFnvOffsetBasis;
            h=fnvMix(h,(uint64_t(s.tot)<<18)|(s.red<<16)|(s.wLen<<8)|s.sLen);
            for(int k=0;k<8;++k) h=fnvMix(h,(uint64_t(s.pLen[k])<<4)|(s.pLen[k]?s.p[k][s.pLen[k]-1]:0));
            return h;
        };
        struct Node{State st;uint32_t parent;SolverMove mv;int score;};
        std::vector<Node> nodes;nodes.reserve(32768);
        nodes.push_back({init,0,{},init.tot*500});
        auto cmp=[&](uint32_t a,uint32_t b){return nodes[a].score<nodes[b].score;};
        std::priority_queue<uint32_t,std::vector<uint32_t>,decltype(cmp)> pq(cmp);pq.push(0);
        FlatHashSet64 vis;vis.insert(hashS(init));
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
            uint64_t h=kFnvOffsetBasis;
            h=fnvMix(h,(uint64_t(s.fCnt)<<16)|(s.act<<10)|(s.kgLen<<6)|(s.red<<4)|s.sLen);
            for(int k=0;k<8;++k)h=fnvMix(h,s.g[k]);
            for(int k=0;k<3;++k){h=fnvMix(h,0xFF00ULL|s.wLen[k]);for(int i=0;i<s.wLen[k];++i)h=fnvMix(h,s.w[k][i]);}
            return h;
        };
        struct Node{State st;uint32_t parent;SolverMove mv;int score;};
        std::vector<Node> nodes;nodes.reserve(32768);nodes.push_back({init,0,{},init.fCnt*500});
        auto cmp=[&](uint32_t a,uint32_t b){return nodes[a].score<nodes[b].score;};
        std::priority_queue<uint32_t,std::vector<uint32_t>,decltype(cmp)> pq(cmp);pq.push(0);
        FlatHashSet64 vis;vis.insert(hashS(init));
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
        auto hashS=[](const State& s)->uint64_t{uint64_t h=kFnvOffsetBasis;h=fnvMix(h,(uint64_t(s.fCnt)<<8)|s.sLen);for(int k=0;k<8;++k){h=fnvMix(h,0xFF00ULL|s.tLen[k]);for(int i=0;i<s.tLen[k];++i)h=fnvMix(h,s.t[k][i]);}for(int k=0;k<3;++k){h=fnvMix(h,0xEE00ULL|s.rLen[k]);for(int i=0;i<s.rLen[k];++i)h=fnvMix(h,s.r[k][i]);}return h;};
        struct Node{State st;uint32_t parent;SolverMove mv;int score;};
        std::vector<Node> nodes;nodes.reserve(32768);nodes.push_back({init,0,{},init.fCnt*500});
        auto cmp=[&](uint32_t a,uint32_t b){return nodes[a].score<nodes[b].score;};
        std::priority_queue<uint32_t,std::vector<uint32_t>,decltype(cmp)> pq(cmp);pq.push(0);
        FlatHashSet64 vis;vis.insert(hashS(init));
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
        auto hashS=[](const State& s)->uint64_t{uint64_t h=kFnvOffsetBasis;h=fnvMix(h,(uint64_t(s.fCnt)<<8)|s.sLen);for(int k=0;k<8;++k){h=fnvMix(h,0xFF00ULL|s.tLen[k]);for(int i=0;i<s.tLen[k];++i)h=fnvMix(h,s.t[k][i]);}for(int k=0;k<6;++k){h=fnvMix(h,0xEE00ULL|s.rLen[k]);if(s.rLen[k])h=fnvMix(h,s.r[k][s.rLen[k]-1]);}return h;};
        struct Node{State st;uint32_t parent;SolverMove mv;int score;};
        std::vector<Node> nodes;nodes.reserve(32768);nodes.push_back({init,0,{},init.fCnt*500});
        auto cmp=[&](uint32_t a,uint32_t b){return nodes[a].score<nodes[b].score;};
        std::priority_queue<uint32_t,std::vector<uint32_t>,decltype(cmp)> pq(cmp);pq.push(0);
        FlatHashSet64 vis;vis.insert(hashS(init));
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
        auto hashS=[](const State& s)->uint64_t{uint64_t h=kFnvOffsetBasis;h=fnvMix(h,(uint64_t(s.fCnt)<<16)|(s.wLen<<8)|s.sLen);for(int k=0;k<16;++k){h=fnvMix(h,0xFF00ULL|s.tLen[k]);for(int i=0;i<s.tLen[k];++i)h=fnvMix(h,s.t[k][i]);}return h;};
        struct Node{State st;uint32_t parent;SolverMove mv;int score;};
        std::vector<Node> nodes;nodes.reserve(32768);nodes.push_back({init,0,{},init.fCnt*500});
        auto cmp=[&](uint32_t a,uint32_t b){return nodes[a].score<nodes[b].score;};
        std::priority_queue<uint32_t,std::vector<uint32_t>,decltype(cmp)> pq(cmp);pq.push(0);
        FlatHashSet64 vis;vis.insert(hashS(init));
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
        auto hashS=[](const State& s)->uint64_t{uint64_t h=kFnvOffsetBasis;h=fnvMix(h,(uint64_t(s.fCnt)<<20)|(s.rLen<<16)|(s.wLen<<8)|s.sLen);for(int f=0;f<8;++f)h=fnvMix(h,s.fLen[f]);for(int k=0;k<12;++k){h=fnvMix(h,0xFF00ULL|s.tLen[k]);for(int i=0;i<s.tLen[k];++i)h=fnvMix(h,s.t[k][i]);}return h;};
        struct Node{State st;uint32_t parent;SolverMove mv;int score;};
        std::vector<Node> nodes;nodes.reserve(32768);nodes.push_back({init,0,{},init.fCnt*500});
        auto cmp=[&](uint32_t a,uint32_t b){return nodes[a].score<nodes[b].score;};
        std::priority_queue<uint32_t,std::vector<uint32_t>,decltype(cmp)> pq(cmp);pq.push(0);
        FlatHashSet64 vis;vis.insert(hashS(init));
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
        auto hashS=[&](const State& s)->uint64_t{uint64_t h=kFnvOffsetBasis;h=fnvMix(h,(uint64_t(s.fCnt)<<20)|(s.jLen<<16)|(s.wLen<<8)|s.sLen);for(int k=0;k<8;++k){h=fnvMix(h,0xFF00ULL|s.tLen[k]);for(int i=0;i<s.tLen[k];++i)h=fnvMix(h,s.t[k][i]);}for(int k=0;k<nR;++k){h=fnvMix(h,0xEE00ULL|s.rLen[k]);if(s.rLen[k])h=fnvMix(h,s.r[k][s.rLen[k]-1]);}return h;};
        struct Node{State st;uint32_t parent;SolverMove mv;int score;};
        std::vector<Node> nodes;nodes.reserve(32768);nodes.push_back({init,0,{},init.fCnt*600});
        auto cmp=[&](uint32_t a,uint32_t b){return nodes[a].score<nodes[b].score;};
        std::priority_queue<uint32_t,std::vector<uint32_t>,decltype(cmp)> pq(cmp);pq.push(0);
        FlatHashSet64 vis;vis.insert(hashS(init));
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
            uint64_t h = kFnvOffsetBasis;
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
        FlatHashSet64 vis; vis.insert(hashS(init));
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
            uint64_t h = kFnvOffsetBasis;
            h = fnvMix(h, (uint64_t(s.fCnt) << 18) | (s.red << 16) | (s.wLen << 8) | s.sLen);
            for (int k = 0; k < 6; ++k) { h = fnvMix(h, 0xFF00ULL | s.tLen[k]); for (int i = 0; i < s.tLen[k]; ++i) h = fnvMix(h, s.t[k][i]); }
            return h;
        };
        struct Node { State st; uint32_t parent; SolverMove mv; int score; };
        std::vector<Node> nodes; nodes.reserve(32768);
        nodes.push_back({init, 0, {}, init.fCnt * 600});
        auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
        std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp); pq.push(0);
        FlatHashSet64 vis; vis.insert(hashS(init));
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
            uint64_t h = kFnvOffsetBasis;
            h = fnvMix(h, (uint64_t(s.fCnt) << 18) | (s.red << 16) | (s.wLen << 8) | s.sLen);
            for (int k = 0; k < 8; ++k) { h = fnvMix(h, 0xFF00ULL | s.tLen[k]); for (int i = 0; i < s.tLen[k]; ++i) h = fnvMix(h, s.t[k][i]); }
            return h;
        };
        struct Node { State st; uint32_t parent; SolverMove mv; int score; };
        std::vector<Node> nodes; nodes.reserve(32768);
        nodes.push_back({init, 0, {}, init.fCnt * 600});
        auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
        std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp); pq.push(0);
        FlatHashSet64 vis; vis.insert(hashS(init));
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

    // --- Rouge et Noir (Charles Jewell's canonical 2d: 0 stk row-deal, 2..5 A->K by color [2R+2B], 6..9 completed K->A alt-color runs [2R-K+2B-K], 10..19 alt-color tab, Kings on empty) ---
    if (gid == "rouge_et_noir") {
        auto tPair = [&](uint8_t below, uint8_t above) noexcept -> bool { return isRedC(below) != isRedC(above) && c2dRank(below & 0x7F) == c2dRank(above & 0x7F) + 1; };
        struct State { uint8_t fTop[8]{}, fLen[8]{}, fCnt = 0, t[10][32]{}, tLen[10]{}, stk[104]{}, sLen = 0; };
        State init{};
        for (const auto& c : piles[0].cards) init.stk[init.sLen++] = pack2dCard(c);
        for (int f = 0; f < 8; ++f) {
            init.fLen[f] = static_cast<uint8_t>(piles[2 + f].cards.size());
            init.fCnt += init.fLen[f];
            if (init.fLen[f]) init.fTop[f] = pack2dCard(f < 4 ? piles[2 + f].cards.back() : piles[2 + f].cards.front());
        }
        for (int k = 0; k < 10; ++k) for (const auto& c : piles[10 + k].cards) if (init.tLen[k] < 32) init.t[k][init.tLen[k]++] = static_cast<uint8_t>(pack2dCard(c) | (c.faceUp ? 0x80 : 0));
        auto applyTE = [&](State& ns) {
            for (int k = 0; k < 10; ++k) {
                if (ns.tLen[k] >= 13) {
                    int start = ns.tLen[k] - 13;
                    bool ok = true;
                    for (int m = 0; m < 13 && ok; ++m) {
                        uint8_t c = ns.t[k][start + m];
                        if (!(c & 0x80) || c2dRank(c & 0x7F) != 13 - m) ok = false;
                        else if (m > 0 && isRedC(c) == isRedC(ns.t[k][start + m - 1])) ok = false;
                    }
                    if (ok) {
                        bool redK = isRedC(ns.t[k][start]);
                        int sameCol = 0;
                        for (int f = 4; f < 8; ++f) if (ns.fLen[f] > 0 && isRedC(ns.fTop[f]) == redK) ++sameCol;
                        if (sameCol < 2) {
                            for (int f = 4; f < 8; ++f) if (ns.fLen[f] == 0) {
                                ns.fTop[f] = static_cast<uint8_t>(ns.t[k][start] & 0x7F);
                                ns.fLen[f] = 13;
                                ns.fCnt += 13;
                                ns.tLen[k] = static_cast<uint8_t>(start);
                                break;
                            }
                        }
                    }
                }
            }
            for (int k = 0; k < 10; ++k) if (ns.tLen[k]) ns.t[k][ns.tLen[k] - 1] |= 0x80;
        };
        auto fndT = [&](const State& s, uint8_t c) -> int {
            uint8_t r = c2dRank(c & 0x7F); bool red = isRedC(c);
            for (int f = 0; f < 4; ++f) if (s.fLen[f] > 0 && isRedC(s.fTop[f]) == red && r == c2dRank(s.fTop[f]) + 1) return f;
            if (r == 1) {
                int sameCol = 0;
                for (int f = 0; f < 4; ++f) if (s.fLen[f] > 0 && isRedC(s.fTop[f]) == red) ++sameCol;
                if (sameCol < 2) for (int f = 0; f < 4; ++f) if (s.fLen[f] == 0) return f;
            }
            return -1;
        };
        auto hashS = [](const State& s) -> uint64_t {
            uint64_t h = kFnvOffsetBasis;
            h = fnvMix(h, (uint64_t(s.fCnt) << 8) | s.sLen);
            for (int f = 0; f < 8; ++f) h = fnvMix(h, (uint64_t(s.fLen[f]) << 8) | s.fTop[f]);
            for (int k = 0; k < 10; ++k) { h = fnvMix(h, 0xFF00ULL | s.tLen[k]); for (int i = 0; i < s.tLen[k]; ++i) h = fnvMix(h, s.t[k][i]); }
            return h;
        };
        struct Node { State st; uint32_t parent; SolverMove mv; int score; };
        std::vector<Node> nodes; nodes.reserve(32768);
        nodes.push_back({init, 0, {}, init.fCnt * 600});
        auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
        std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp); pq.push(0);
        FlatHashSet64 vis; vis.insert(hashS(init));
        auto push = [&](uint32_t pid, const State& ns, const SolverMove& mv) -> bool {
            if (!vis.insert(hashS(ns)).second) return false;
            int sc = ns.fCnt * 700 - ns.sLen * 3;
            for (int k = 0; k < 10; ++k) {
                if (!ns.tLen[k]) sc += 90;
                else for (int i = 0; i < ns.tLen[k]; ++i) {
                    if (!(ns.t[k][i] & 0x80)) sc -= 40;
                    else if (i > 0 && (ns.t[k][i - 1] & 0x80) && tPair(ns.t[k][i - 1], ns.t[k][i])) sc += 35;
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
            for (int k = 0; k < 10; ++k) if (cur.tLen[k]) {
                int ft = fndT(cur, cur.t[k][cur.tLen[k] - 1]);
                if (ft >= 0) {
                    State ns = cur; ns.fTop[ft] = static_cast<uint8_t>(ns.t[k][--ns.tLen[k]] & 0x7F);
                    ++ns.fLen[ft]; ++ns.fCnt;
                    applyTE(ns);
                    if (push(uid, ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(10 + k), static_cast<uint8_t>(cur.tLen[k] - 1), static_cast<uint8_t>(2 + ft)})) { res.statesExplored = exp; return res; }
                }
            }
            for (int i = 0; i < 10; ++i) if (cur.tLen[i]) {
                int runStart = cur.tLen[i] - 1;
                while (runStart > 0 && (cur.t[i][runStart - 1] & 0x80) && tPair(cur.t[i][runStart - 1], cur.t[i][runStart])) --runStart;
                for (int m = runStart; m < cur.tLen[i]; ++m) {
                    uint8_t ci = cur.t[i][m]; int len = cur.tLen[i] - m; bool se = false;
                    bool isKing = (c2dRank(ci & 0x7F) == 13);
                    for (int j = 0; j < 10; ++j) if (i != j && cur.tLen[j] + len <= 32) {
                        if (!cur.tLen[j]) { if (se || !isKing || m == 0) continue; se = true; }
                        else if (!tPair(cur.t[j][cur.tLen[j] - 1], ci)) continue;
                        // Avoid splitting a valid run onto an identical-parent rank unless exposing a different card or empty
                        if (m > runStart && cur.tLen[j] > 0 && tPair(cur.t[i][m - 1], ci) && m + 1 == cur.tLen[i] && fndT(cur, cur.t[i][m - 1]) < 0) continue;
                        State ns = cur; for (int q = 0; q < len; ++q) ns.t[j][ns.tLen[j]++] = cur.t[i][m + q];
                        ns.tLen[i] = static_cast<uint8_t>(m);
                        applyTE(ns);
                        if (push(uid, ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(10 + i), static_cast<uint8_t>(m), static_cast<uint8_t>(10 + j)})) { res.statesExplored = exp; return res; }
                    }
                }
            }
            if (cur.sLen) {
                State ns = cur;
                bool ok = true;
                for (int k = 0; k < 10 && ns.sLen > 0; ++k) {
                    if (ns.tLen[k] >= 32) { ok = false; break; }
                    ns.t[k][ns.tLen[k]++] = static_cast<uint8_t>(ns.stk[--ns.sLen] | 0x80);
                }
                if (ok) {
                    applyTE(ns);
                    if (push(uid, ns, {SolverMove::Action::DrawStock})) { res.statesExplored = exp; return res; }
                }
            }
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
            uint64_t h = kFnvOffsetBasis;
            h = fnvMix(h, (uint64_t(s.fCnt) << 20) | (s.rLen << 16) | (s.wLen << 8) | s.sLen);
            for (int k = 0; k < 7; ++k) { h = fnvMix(h, 0xFF00ULL | s.tLen[k]); for (int i = 0; i < s.tLen[k]; ++i) h = fnvMix(h, s.t[k][i]); }
            return h;
        };
        struct Node { State st; uint32_t parent; SolverMove mv; int score; uint16_t depth; };
        std::vector<Node> nodes; nodes.reserve(32768);
        nodes.push_back({init, 0, {}, init.fCnt * 600, 0});
        auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
        std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp); pq.push(0);
        FlatHashSet64 vis; vis.insert(hashS(init));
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
            uint64_t h = kFnvOffsetBasis;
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
        FlatHashSet64 vis; vis.insert(hashS(init));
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
            uint64_t h = kFnvOffsetBasis; h = fnvMix(h, s.cleared);
            for (int k = 0; k < 13; ++k) { h = fnvMix(h, 0xFF00ULL | s.tLen[k]); for (int i = 0; i < s.tLen[k]; ++i) h = fnvMix(h, s.t[k][i]); }
            return h;
        };
        struct Node { State st; uint32_t parent; SolverMove mv; int score; };
        std::vector<Node> nodes; nodes.reserve(32768);
        nodes.push_back({init, 0, {}, init.cleared * 2000});
        auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
        std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp); pq.push(0);
        FlatHashSet64 vis; vis.insert(hashS(init));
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


SolveResult dispatchSpecialized(
    const SolitaireBoard& initialBoard,
    uint32_t maxStates,
    float timeoutMs,
    std::atomic<bool>* cancelSignal,
    bool& handled
) {
    auto startTime = std::chrono::high_resolution_clock::now();
    SolveResult result{};
    result.solved = false;
    handled = true;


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

    // Native solver for Robert (1d grid: 0 Foundation +-1 wrap, 1 Waste, 2 Stock; 2 redeals; zero-heap stack arrays)
    if (fastId == "robert") {
        const auto& piles = initialBoard.piles();
        if (piles.size() >= 3 && !piles[0].cards.empty()) {
            struct RobState {
                uint8_t fTop{0}, fCnt{0}, redeals{0}, sLen{0}, wLen{0};
                uint8_t stock[52]{};
                uint8_t waste[52]{};
            };
            RobState root{};
            root.fTop = static_cast<uint8_t>(piles[0].cards.back().rank);
            root.fCnt = static_cast<uint8_t>(piles[0].cards.size());
            for (const auto& c : piles[2].cards) if (root.sLen < 52) root.stock[root.sLen++] = static_cast<uint8_t>(c.rank);
            for (const auto& c : piles[1].cards) if (root.wLen < 52) root.waste[root.wLen++] = static_cast<uint8_t>(c.rank);

            auto hashSt = [](const RobState& st) noexcept -> uint64_t {
                uint64_t h = 14695981039346656037ULL;
                auto mix = [&](uint8_t b) noexcept { h ^= b; h *= 1099511628211ULL; };
                mix(st.fTop); mix(st.fCnt); mix(st.redeals); mix(st.sLen); mix(st.wLen);
                for (uint8_t i = 0; i < st.sLen; ++i) mix(st.stock[i]);
                for (uint8_t i = 0; i < st.wLen; ++i) mix(st.waste[i]);
                return h;
            };
            struct Node {
                RobState st;
                uint32_t parent{UINT32_MAX};
                SolverMove move{};
                int score{0};
                uint16_t depth{0};
            };
            std::vector<Node> nodes;
            nodes.reserve(std::min<size_t>(maxStates + 256u, 32768u));
            auto cmp = [&nodes](uint32_t a, uint32_t b) noexcept {
                if (nodes[a].score != nodes[b].score) return nodes[a].score < nodes[b].score;
                return nodes[a].depth > nodes[b].depth;
            };
            std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp);
            FlatHashSet64 visited;
            visited.reserve(std::min<size_t>(maxStates * 2u, 65536u));
            Node rn{}; rn.st = root; rn.score = static_cast<int>(rn.st.fCnt) * 200;
            nodes.push_back(rn); visited.insert(hashSt(nodes[0].st)); pq.push(0u);
            uint32_t states = 0;
            while (!pq.empty()) {
                uint32_t cur = pq.top(); pq.pop(); ++states;
                if ((states & 127u) == 0) {
                    if (cancelSignal && cancelSignal->load(std::memory_order_relaxed)) { result.cancelled = true; break; }
                    float el = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                    if (el >= timeoutMs || states >= maxStates) break;
                }
                const RobState st = nodes[cur].st;
                if (st.fCnt >= 52u) {
                    std::vector<SolverMove> path;
                    for (uint32_t u = cur; u != UINT32_MAX && nodes[u].parent != UINT32_MAX; u = nodes[u].parent) path.push_back(nodes[u].move);
                    std::reverse(path.begin(), path.end());
                    result.solved = true; result.moves = std::move(path); result.statesExplored = states;
                    result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                    return result;
                }
                if (nodes[cur].depth >= 260u) continue;
                auto pushNext = [&](const RobState& ns, SolverMove mv) {
                    if (!visited.insert(hashSt(ns)).second) return;
                    Node nn{}; nn.st = ns;
                    nn.score = static_cast<int>(ns.fCnt) * 500 + static_cast<int>(nodes[cur].depth) * 3;
                    nn.parent = cur; nn.move = mv; nn.depth = static_cast<uint16_t>(nodes[cur].depth + 1u);
                    uint32_t nid = static_cast<uint32_t>(nodes.size());
                    nodes.push_back(nn); pq.push(nid);
                };
                if (st.wLen > 0) {
                    uint8_t wr = st.waste[st.wLen - 1], ft = st.fTop;
                    if (wr == (ft % 13) + 1 || ft == (wr % 13) + 1) {
                        RobState ns = st; ns.wLen--; ns.fTop = wr; ns.fCnt++;
                        pushNext(ns, SolverMove{SolverMove::Action::MoveCards, 1, static_cast<uint8_t>(st.wLen - 1), 0});
                    }
                }
                if (st.sLen > 0) {
                    RobState ns = st; ns.waste[ns.wLen++] = ns.stock[--ns.sLen];
                    pushNext(ns, SolverMove{SolverMove::Action::DrawStock, 2, 0, 1});
                } else if (st.wLen > 0 && st.redeals < 2u) {
                    RobState ns = st;
                    while (ns.wLen > 0) ns.stock[ns.sLen++] = ns.waste[--ns.wLen];
                    ns.redeals++;
                    pushNext(ns, SolverMove{SolverMove::Action::DrawStock, 2, 0, 1});
                }
            }
            result.statesExplored = states;
            result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
            return result;
        }
    }

    // Native solver for Kingdom (2d: 2..9 rank-up A->K any suit, 10..17 8 auto-refill reserve slots, 0 redeals; zero-heap)
    if (fastId == "kingdom") {
        const auto& piles = initialBoard.piles();
        if (piles.size() >= 18) {
            struct KngState {
                uint8_t fTop[8]{};
                uint8_t res[8]{};
                uint8_t waste[104]{};
                uint8_t stock[104]{};
                uint8_t wLen{0}, sLen{0}, fTot{0};
            };
            KngState root{};
            for (int f = 0; f < 8; ++f) {
                root.fTop[f] = static_cast<uint8_t>(piles[2 + f].cards.size());
                root.fTot = static_cast<uint8_t>(root.fTot + root.fTop[f]);
            }
            for (int r = 0; r < 8; ++r) root.res[r] = piles[10 + r].cards.empty() ? 0u : static_cast<uint8_t>(piles[10 + r].cards.back().rank);
            for (const auto& c : piles[1].cards) if (root.wLen < 104) root.waste[root.wLen++] = static_cast<uint8_t>(c.rank);
            for (const auto& c : piles[0].cards) if (root.sLen < 104) root.stock[root.sLen++] = static_cast<uint8_t>(c.rank);

            auto hashSt = [](const KngState& st) noexcept -> uint64_t {
                uint64_t h = 14695981039346656037ULL;
                auto mix = [&](uint8_t b) noexcept { h ^= b; h *= 1099511628211ULL; };
                uint8_t fs[8]; for (int i = 0; i < 8; ++i) fs[i] = st.fTop[i];
                std::sort(fs, fs + 8);
                for (int i = 0; i < 8; ++i) mix(fs[i]);
                uint8_t rs[8]; for (int i = 0; i < 8; ++i) rs[i] = st.res[i];
                std::sort(rs, rs + 8);
                for (int i = 0; i < 8; ++i) mix(rs[i]);
                mix(st.wLen); mix(st.sLen);
                if (st.wLen > 0) mix(st.waste[st.wLen - 1]);
                return h;
            };
            struct Node { KngState st; uint32_t parent{UINT32_MAX}; SolverMove move{}; int score{0}; uint16_t depth{0}; };
            std::vector<Node> nodes; nodes.reserve(std::min<size_t>(maxStates + 256u, 32768u));
            auto cmp = [&nodes](uint32_t a, uint32_t b) noexcept {
                if (nodes[a].score != nodes[b].score) return nodes[a].score < nodes[b].score;
                return nodes[a].depth > nodes[b].depth;
            };
            std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp);
            FlatHashSet64 visited; visited.reserve(std::min<size_t>(maxStates * 2u, 65536u));
            Node rn{}; rn.st = root; rn.score = static_cast<int>(root.fTot) * 400;
            nodes.push_back(rn); visited.insert(hashSt(nodes[0].st)); pq.push(0u);
            uint32_t states = 0;
            while (!pq.empty()) {
                uint32_t cur = pq.top(); pq.pop(); ++states;
                if ((states & 127u) == 0) {
                    if (cancelSignal && cancelSignal->load(std::memory_order_relaxed)) { result.cancelled = true; break; }
                    float el = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                    if (el >= timeoutMs || states >= maxStates) break;
                }
                const KngState st = nodes[cur].st;
                if (st.fTot >= 104u) {
                    std::vector<SolverMove> path;
                    for (uint32_t u = cur; u != UINT32_MAX && nodes[u].parent != UINT32_MAX; u = nodes[u].parent) path.push_back(nodes[u].move);
                    std::reverse(path.begin(), path.end());
                    result.solved = true; result.moves = std::move(path); result.statesExplored = states;
                    result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                    return result;
                }
                if (nodes[cur].depth >= 250u) continue;
                auto pushNext = [&](const KngState& ns, SolverMove mv) {
                    if (!visited.insert(hashSt(ns)).second) return;
                    Node nn{}; nn.st = ns;
                    nn.score = static_cast<int>(ns.fTot) * 500 - static_cast<int>(ns.wLen) * 40 - static_cast<int>(ns.sLen) * 5;
                    nn.parent = cur; nn.move = mv; nn.depth = static_cast<uint16_t>(nodes[cur].depth + 1u);
                    uint32_t nid = static_cast<uint32_t>(nodes.size());
                    nodes.push_back(nn); pq.push(nid);
                };
                // Prefer Reserve -> Foundation (drains Waste via auto-refill!), deduplicating identical card ranks
                uint16_t triedRankMask = 0;
                for (int r = 0; r < 8; ++r) {
                    uint8_t rk = st.res[r];
                    if (rk == 0 || (triedRankMask & (1u << rk))) continue;
                    int bestF = -1;
                    for (int f = 0; f < 8; ++f) if (st.fTop[f] == rk - 1) { bestF = f; break; }
                    if (bestF >= 0) {
                        triedRankMask |= static_cast<uint16_t>(1u << rk);
                        KngState ns = st;
                        ns.fTop[bestF]++; ns.fTot++;
                        if (ns.wLen > 0) ns.res[r] = ns.waste[--ns.wLen];
                        else if (ns.sLen > 0) ns.res[r] = ns.stock[--ns.sLen];
                        else ns.res[r] = 0;
                        pushNext(ns, SolverMove{SolverMove::Action::MoveCards, static_cast<uint8_t>(10 + r), 0, static_cast<uint8_t>(2 + bestF)});
                    }
                }
                // Waste -> Foundation
                if (st.wLen > 0) {
                    uint8_t rk = st.waste[st.wLen - 1];
                    int bestF = -1;
                    for (int f = 0; f < 8; ++f) if (st.fTop[f] == rk - 1) { bestF = f; break; }
                    if (bestF >= 0) {
                        KngState ns = st; ns.fTop[bestF]++; ns.fTot++; ns.wLen--;
                        pushNext(ns, SolverMove{SolverMove::Action::MoveCards, 1, static_cast<uint8_t>(st.wLen - 1), static_cast<uint8_t>(2 + bestF)});
                    }
                }
                // Stock -> Waste (only if we didn't have a forced Reserve play when Waste is empty, or always explore drawing)
                if (st.sLen > 0) {
                    KngState ns = st; ns.waste[ns.wLen++] = ns.stock[--ns.sLen];
                    pushNext(ns, SolverMove{SolverMove::Action::DrawStock, 0, 0, 1});
                }
            }
            result.statesExplored = states;
            result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
            return result;
        }
    }

    // Native solver for Double Rail (2d: 8F 2..9 suit-up, 5T 10..14 any-suit ordered runs, 99 stock, 0 redeals; anti-churn)
    if (fastId == "double_rail") {
        const auto& piles = initialBoard.piles();
        if (piles.size() >= 15) {
            auto enc = [](const Card& c) noexcept -> uint8_t {
                return static_cast<uint8_t>((static_cast<uint8_t>(c.suit) << 4) | static_cast<uint8_t>(c.rank));
            };
            struct DRState {
                uint8_t fSuit[8]{};
                uint8_t fCnt[8]{};
                uint8_t fTot{0};
                std::array<std::vector<uint8_t>, 5> tab{};
                std::vector<uint8_t> waste;
                std::vector<uint8_t> stock;
            };
            DRState root{};
            for (int f = 0; f < 8; ++f) if (!piles[2 + f].cards.empty()) {
                root.fSuit[f] = static_cast<uint8_t>(piles[2 + f].cards[0].suit);
                root.fCnt[f] = static_cast<uint8_t>(piles[2 + f].cards.size());
                root.fTot = static_cast<uint8_t>(root.fTot + root.fCnt[f]);
            }
            for (int t = 0; t < 5; ++t) for (const auto& c : piles[10 + t].cards) root.tab[t].push_back(enc(c));
            for (const auto& c : piles[1].cards) root.waste.push_back(enc(c));
            for (const auto& c : piles[0].cards) root.stock.push_back(enc(c));

            auto findFnd = [](const DRState& st, uint8_t b) noexcept -> int {
                uint8_t s = b >> 4, r = b & 0xF;
                for (int f = 0; f < 8; ++f) {
                    if (st.fCnt[f] == 0 && r == 1) return f;
                    if (st.fCnt[f] > 0 && st.fCnt[f] < 13 && st.fSuit[f] == s && r == st.fCnt[f] + 1) return f;
                }
                return -1;
            };
            auto hashSt = [](const DRState& st) noexcept -> uint64_t {
                uint64_t h = 14695981039346656037ULL;
                auto mix = [&](uint64_t v) noexcept { h ^= v; h *= 1099511628211ULL; };
                uint16_t fh[8]; for (int f = 0; f < 8; ++f) fh[f] = static_cast<uint16_t>((st.fSuit[f] << 8) | st.fCnt[f]);
                std::sort(fh, fh + 8); for (int f = 0; f < 8; ++f) mix(fh[f]);
                mix(st.waste.size()); mix(st.stock.size());
                if (!st.waste.empty()) mix(st.waste.back());
                uint64_t th[5];
                for (int t = 0; t < 5; ++t) {
                    uint64_t v = 14695981039346656037ULL;
                    for (uint8_t b : st.tab[t]) { v ^= b; v *= 1099511628211ULL; }
                    th[t] = v;
                }
                std::sort(th, th + 5); for (int t = 0; t < 5; ++t) mix(th[t]);
                return h;
            };
            auto scoreSt = [](const DRState& st) noexcept -> int {
                int emp = 0, ssRuns = 0, anyRuns = 0, buried = 0;
                for (int t = 0; t < 5; ++t) {
                    if (st.tab[t].empty()) { ++emp; continue; }
                    uint8_t minR = 14;
                    for (size_t k = 0; k < st.tab[t].size(); ++k) {
                        uint8_t rk = st.tab[t][k] & 0xF;
                        if (rk > minR) buried += (rk - minR);
                        else minR = rk;
                        if (k + 1 < st.tab[t].size()) {
                            uint8_t r2 = st.tab[t][k + 1] & 0xF;
                            if (rk == r2 + 1) {
                                if ((st.tab[t][k] >> 4) == (st.tab[t][k + 1] >> 4)) ++ssRuns;
                                else ++anyRuns;
                            }
                        }
                    }
                }
                return static_cast<int>(st.fTot) * 800 + emp * 150 + ssRuns * 35 + anyRuns * 15 - buried * 15 - static_cast<int>(st.waste.size()) * 20 - static_cast<int>(st.stock.size()) * 18;
            };
            struct Node { DRState st; uint32_t parent{UINT32_MAX}; SolverMove move{}; int score{0}; uint16_t depth{0}; };
            std::vector<Node> nodes; nodes.reserve(std::min<size_t>(maxStates + 256u, 65536u));
            auto cmp = [&nodes](uint32_t a, uint32_t b) noexcept {
                if (nodes[a].score != nodes[b].score) return nodes[a].score < nodes[b].score;
                return nodes[a].depth > nodes[b].depth;
            };
            std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp);
            FlatHashSet64 visited; visited.reserve(std::min<size_t>(maxStates * 2u, 65536u));
            Node rn{}; rn.score = scoreSt(root); rn.st = std::move(root);
            nodes.push_back(std::move(rn)); visited.insert(hashSt(nodes[0].st)); pq.push(0u);
            uint32_t states = 0;
            while (!pq.empty()) {
                uint32_t cur = pq.top(); pq.pop(); ++states;
                if ((states & 63u) == 0) {
                    if (cancelSignal && cancelSignal->load(std::memory_order_relaxed)) { result.cancelled = true; break; }
                    float el = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                    if (el >= timeoutMs || states >= maxStates) break;
                }
                const DRState st = nodes[cur].st;
                if (st.fTot >= 104u) {
                    std::vector<SolverMove> path;
                    for (uint32_t u = cur; u != UINT32_MAX && nodes[u].parent != UINT32_MAX; u = nodes[u].parent) path.push_back(nodes[u].move);
                    std::reverse(path.begin(), path.end());
                    result.solved = true; result.moves = std::move(path); result.statesExplored = states;
                    result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                    return result;
                }
                if (nodes[cur].depth >= 350u) continue;
                auto pushNext = [&](DRState ns, SolverMove mv) {
                    if (!visited.insert(hashSt(ns)).second) return;
                    Node nn{}; nn.score = scoreSt(ns); nn.parent = cur; nn.move = mv;
                    nn.depth = static_cast<uint16_t>(nodes[cur].depth + 1u); nn.st = std::move(ns);
                    uint32_t nid = static_cast<uint32_t>(nodes.size());
                    nodes.push_back(std::move(nn)); pq.push(nid);
                };
                // 1. Dominant: any playable Foundation move! (In AnySuit, moving to foundation is almost always optimal!)
                bool dom = false;
                if (!st.waste.empty()) {
                    int f = findFnd(st, st.waste.back());
                    if (f >= 0) {
                        DRState ns = st; uint8_t b = ns.waste.back(); ns.waste.pop_back();
                        if (ns.fCnt[f] == 0) ns.fSuit[f] = b >> 4;
                        ns.fCnt[f]++; ns.fTot++;
                        pushNext(std::move(ns), SolverMove{SolverMove::Action::MoveCards, 1, static_cast<uint8_t>(st.waste.size() - 1), static_cast<uint8_t>(2 + f)});
                        dom = true;
                    }
                }
                for (int t = 0; t < 5 && !dom; ++t) if (!st.tab[t].empty()) {
                    int f = findFnd(st, st.tab[t].back());
                    if (f >= 0) {
                        DRState ns = st; uint8_t b = ns.tab[t].back(); ns.tab[t].pop_back();
                        if (ns.fCnt[f] == 0) ns.fSuit[f] = b >> 4;
                        ns.fCnt[f]++; ns.fTot++;
                        pushNext(std::move(ns), SolverMove{SolverMove::Action::MoveCards, static_cast<uint8_t>(10 + t), static_cast<uint8_t>(st.tab[t].size() - 1), static_cast<uint8_t>(2 + f)});
                        dom = true;
                    }
                }
                if (dom) continue;
                // 2. Tableau -> Tableau (ONLY maximal descending runs, OR split ONLY if exposing a card playable to Foundation!)
                for (int s = 0; s < 5; ++s) {
                    if (st.tab[s].empty()) continue;
                    size_t sz = st.tab[s].size();
                    size_t runStart = sz - 1;
                    while (runStart > 0 && (st.tab[s][runStart - 1] & 0xF) == (st.tab[s][runStart] & 0xF) + 1) --runStart;
                    for (size_t idx = runStart; idx < sz; ++idx) {
                        bool isMaxRun = (idx == runStart);
                        bool exposesFnd = (idx > 0 && findFnd(st, st.tab[s][idx - 1]) >= 0);
                        if (!isMaxRun && !exposesFnd) continue;
                        uint8_t r = st.tab[s][idx] & 0xF;
                        bool pushedEmpty = false;
                        for (int d = 0; d < 5; ++d) {
                            if (d == s) continue;
                            if (st.tab[d].empty()) {
                                if (idx == 0 || pushedEmpty) continue;
                                pushedEmpty = true;
                            } else {
                                if ((st.tab[d].back() & 0xF) != r + 1) continue;
                                if (idx > 0 && (st.tab[s][idx - 1] & 0xF) == (st.tab[d].back() & 0xF) && !exposesFnd) continue;
                            }
                            DRState ns = st;
                            for (size_t k = idx; k < sz; ++k) ns.tab[d].push_back(st.tab[s][k]);
                            ns.tab[s].resize(idx);
                            pushNext(std::move(ns), SolverMove{SolverMove::Action::MoveCards, static_cast<uint8_t>(10 + s), static_cast<uint8_t>(idx), static_cast<uint8_t>(10 + d)});
                        }
                    }
                }
                // 3. Waste -> Tableau
                if (!st.waste.empty()) {
                    uint8_t wb = st.waste.back(); uint8_t wr = wb & 0xF;
                    bool pushedEmpty = false;
                    for (int d = 0; d < 5; ++d) {
                        if (st.tab[d].empty()) { if (pushedEmpty) continue; pushedEmpty = true; }
                        else if ((st.tab[d].back() & 0xF) != wr + 1) continue;
                        DRState ns = st; ns.waste.pop_back(); ns.tab[d].push_back(wb);
                        pushNext(std::move(ns), SolverMove{SolverMove::Action::MoveCards, 1, static_cast<uint8_t>(st.waste.size() - 1), static_cast<uint8_t>(10 + d)});
                    }
                }
                // 4. Stock -> Waste
                if (!st.stock.empty()) {
                    DRState ns = st; ns.waste.push_back(ns.stock.back()); ns.stock.pop_back();
                    pushNext(std::move(ns), SolverMove{SolverMove::Action::DrawStock, 0, 0, 1});
                }
            }
            result.statesExplored = states;
            result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
            return result;
        }
    }

    // Native solver for Blondes and Brunettes / Falling Star / General's Patience / Signora (2d Terrace)
    if (fastId == "blondes_and_brunettes" || fastId == "falling_star" || fastId == "generals_patience" || fastId == "signora") {
        const bool isGP = (fastId == "generals_patience");
        const bool isBB = (fastId == "blondes_and_brunettes" || fastId == "signora" || isGP);
        const int numTab = isBB ? 9 : 8;
        const int resZ = isBB ? 19 : 18;
        const auto& piles = initialBoard.piles();
        if (piles.size() > static_cast<size_t>(resZ) && !piles[2].cards.empty()) {
            const uint8_t baseRank = static_cast<uint8_t>(piles[2].cards[0].rank);
            auto isRed = [](uint8_t b) noexcept -> bool { uint8_t s = b >> 4; return s == 1 || s == 2; }; // Hearts=1, Diamonds=2
            auto rUp = [](uint8_t r) noexcept -> uint8_t { return static_cast<uint8_t>((r % 13u) + 1u); };
            auto rDn = [](uint8_t r) noexcept -> uint8_t { return static_cast<uint8_t>(r == 1u ? 13u : r - 1u); };
            struct T2State {
                std::array<uint8_t, 8> fTop{}; // (suit<<4)|rank, 0 if empty
                std::array<uint8_t, 8> fCnt{};
                std::array<std::vector<uint8_t>, 9> tab{};
                std::vector<uint8_t> res;
                std::vector<uint8_t> waste;
                std::vector<uint8_t> stock;
            };
            auto enc = [](const Card& c) noexcept -> uint8_t {
                return static_cast<uint8_t>((static_cast<uint8_t>(c.suit) << 4) | static_cast<uint8_t>(c.rank));
            };
            T2State root{};
            for (int f = 0; f < 8; ++f) {
                if (!piles[2 + f].cards.empty()) {
                    root.fTop[f] = enc(piles[2 + f].cards.back());
                    root.fCnt[f] = static_cast<uint8_t>(piles[2 + f].cards.size());
                }
            }
            for (int t = 0; t < numTab; ++t) for (const auto& c : piles[10 + t].cards) root.tab[t].push_back(enc(c));
            for (const auto& c : piles[resZ].cards) root.res.push_back(enc(c));
            for (const auto& c : piles[1].cards) root.waste.push_back(enc(c));
            for (const auto& c : piles[0].cards) root.stock.push_back(enc(c));

            auto hashSt = [&](const T2State& st) noexcept -> uint64_t {
                uint64_t h = 14695981039346656037ULL;
                auto mix = [&](uint64_t v) noexcept { h ^= v; h *= 1099511628211ULL; };
                std::array<uint16_t, 8> fh{};
                for (int f = 0; f < 8; ++f) fh[f] = static_cast<uint16_t>((st.fCnt[f] << 8) | (isGP ? st.fTop[f] : ((st.fTop[f] & 0xF) | (isRed(st.fTop[f]) ? 0x10 : 0))));
                std::sort(fh.begin(), fh.end());
                for (uint16_t v : fh) mix(v);
                mix(st.res.size()); mix(st.waste.size()); mix(st.stock.size());
                if (!st.waste.empty()) mix(st.waste.back());
                std::array<uint64_t, 9> th{};
                for (int t = 0; t < numTab; ++t) {
                    uint64_t v = 14695981039346656037ULL;
                    for (uint8_t b : st.tab[t]) { v ^= (isGP ? b : ((b & 0xF) | (isRed(b) ? 0x10 : 0))); v *= 1099511628211ULL; }
                    th[t] = v;
                }
                std::sort(th.begin(), th.begin() + numTab);
                for (int t = 0; t < numTab; ++t) mix(th[t]);
                return h;
            };
            auto scoreSt = [&](const T2State& st) noexcept -> int {
                int fTot = 0; for (int f = 0; f < 8; ++f) fTot += st.fCnt[f];
                int runs = 0;
                for (int t = 0; t < numTab; ++t) {
                    for (size_t k = 0; k + 1 < st.tab[t].size(); ++k) {
                        if (isRed(st.tab[t][k]) != isRed(st.tab[t][k + 1]) && (st.tab[t][k + 1] & 0xF) == rDn(st.tab[t][k] & 0xF)) ++runs;
                    }
                }
                return fTot * 600 - static_cast<int>(st.res.size()) * 220 + runs * 25 - static_cast<int>(st.waste.size()) * 12 - static_cast<int>(st.stock.size()) * 2;
            };
            auto refill = [&](T2State& st) {
                if (isGP) return;
                for (int t = 0; t < numTab; ++t) {
                    if (st.tab[t].empty()) {
                        if (!st.waste.empty()) { st.tab[t].push_back(st.waste.back()); st.waste.pop_back(); }
                        else if (!st.stock.empty()) { st.tab[t].push_back(st.stock.back()); st.stock.pop_back(); }
                    }
                }
            };
            auto canFnd = [&](const T2State& st, uint8_t b, int f) noexcept -> bool {
                uint8_t r = b & 0xF;
                if (st.fCnt[f] == 0) return r == baseRank;
                if (st.fCnt[f] >= 13) return false;
                return (isGP ? ((st.fTop[f] >> 4) == (b >> 4)) : (isRed(st.fTop[f]) != isRed(b))) && r == rUp(st.fTop[f] & 0xF);
            };
            struct Node { T2State st; uint32_t parent{UINT32_MAX}; SolverMove move{}; int score{0}; uint16_t depth{0}; };
            std::vector<Node> nodes;
            nodes.reserve(std::min<size_t>(maxStates + 256u, 65536u));
            auto cmp = [&nodes](uint32_t a, uint32_t b) noexcept {
                if (nodes[a].score != nodes[b].score) return nodes[a].score < nodes[b].score;
                return nodes[a].depth > nodes[b].depth;
            };
            std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp);
            FlatHashSet64 visited;
            visited.reserve(std::min<size_t>(maxStates * 2u, 65536u));
            Node rn{}; rn.score = scoreSt(root); rn.st = std::move(root);
            nodes.push_back(std::move(rn)); visited.insert(hashSt(nodes[0].st)); pq.push(0u);
            uint32_t states = 0;
            while (!pq.empty()) {
                uint32_t cur = pq.top(); pq.pop(); ++states;
                if ((states & 63u) == 0) {
                    if (cancelSignal && cancelSignal->load(std::memory_order_relaxed)) { result.cancelled = true; break; }
                    float el = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                    if (el >= timeoutMs || states >= maxStates) break;
                }
                const T2State st = nodes[cur].st;
                int fTot = 0; for (int f = 0; f < 8; ++f) fTot += st.fCnt[f];
                if (fTot >= 104) {
                    std::vector<SolverMove> path;
                    for (uint32_t u = cur; u != UINT32_MAX && nodes[u].parent != UINT32_MAX; u = nodes[u].parent) path.push_back(nodes[u].move);
                    std::reverse(path.begin(), path.end());
                    result.solved = true; result.moves = std::move(path); result.statesExplored = states;
                    result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                    return result;
                }
                if (nodes[cur].depth >= 350u) continue;
                auto pushNext = [&](T2State ns, SolverMove mv) {
                    if (!visited.insert(hashSt(ns)).second) return;
                    Node nn{}; nn.score = scoreSt(ns); nn.parent = cur; nn.move = mv;
                    nn.depth = static_cast<uint16_t>(nodes[cur].depth + 1u); nn.st = std::move(ns);
                    uint32_t nid = static_cast<uint32_t>(nodes.size());
                    nodes.push_back(std::move(nn)); pq.push(nid);
                };
                // 1. Dominant: Reserve top -> Foundation
                bool dom = false;
                if (!st.res.empty()) {
                    uint8_t rb = st.res.back();
                    for (int f = 0; f < 8; ++f) {
                        if (canFnd(st, rb, f)) {
                            T2State ns = st; ns.res.pop_back(); ns.fTop[f] = rb; ns.fCnt[f]++;
                            pushNext(std::move(ns), SolverMove{SolverMove::Action::MoveCards, static_cast<uint8_t>(resZ), static_cast<uint8_t>(st.res.size() - 1), static_cast<uint8_t>(2 + f)});
                            dom = true; break;
                        }
                    }
                }
                if (dom) continue;
                // 2. Tableau & Waste -> Foundation
                for (int t = 0; t < numTab; ++t) {
                    if (st.tab[t].empty()) continue;
                    uint8_t tb = st.tab[t].back();
                    for (int f = 0; f < 8; ++f) {
                        if (canFnd(st, tb, f)) {
                            T2State ns = st; ns.tab[t].pop_back(); ns.fTop[f] = tb; ns.fCnt[f]++; refill(ns);
                            pushNext(std::move(ns), SolverMove{SolverMove::Action::MoveCards, static_cast<uint8_t>(10 + t), static_cast<uint8_t>(st.tab[t].size() - 1), static_cast<uint8_t>(2 + f)});
                            break;
                        }
                    }
                }
                if (!st.waste.empty()) {
                    uint8_t wb = st.waste.back();
                    for (int f = 0; f < 8; ++f) {
                        if (canFnd(st, wb, f)) {
                            T2State ns = st; ns.waste.pop_back(); ns.fTop[f] = wb; ns.fCnt[f]++;
                            pushNext(std::move(ns), SolverMove{SolverMove::Action::MoveCards, 1, static_cast<uint8_t>(st.waste.size() - 1), static_cast<uint8_t>(2 + f)});
                            break;
                        }
                    }
                }
                // 3. Tableau & Waste -> Tableau
                for (int s = 0; s < numTab; ++s) {
                    if (st.tab[s].empty()) continue;
                    uint8_t sb = st.tab[s].back();
                    bool seenEmpty = false;
                    for (int d = 0; d < numTab; ++d) {
                        if (d == s) continue;
                        if (st.tab[d].empty()) {
                            if (!isGP || seenEmpty || st.tab[s].size() <= 1) continue;
                            seenEmpty = true;
                            T2State ns = st; ns.tab[s].pop_back(); ns.tab[d].push_back(sb);
                            pushNext(std::move(ns), SolverMove{SolverMove::Action::MoveCards, static_cast<uint8_t>(10 + s), static_cast<uint8_t>(st.tab[s].size() - 1), static_cast<uint8_t>(10 + d)});
                            continue;
                        }
                        uint8_t db = st.tab[d].back();
                        if (isRed(db) != isRed(sb) && (sb & 0xF) == rDn(db & 0xF)) {
                            T2State ns = st; ns.tab[s].pop_back(); ns.tab[d].push_back(sb); refill(ns);
                            pushNext(std::move(ns), SolverMove{SolverMove::Action::MoveCards, static_cast<uint8_t>(10 + s), static_cast<uint8_t>(st.tab[s].size() - 1), static_cast<uint8_t>(10 + d)});
                        }
                    }
                }
                if (!st.waste.empty()) {
                    uint8_t wb = st.waste.back();
                    bool seenEmpty = false;
                    for (int d = 0; d < numTab; ++d) {
                        if (st.tab[d].empty()) {
                            if (!isGP || seenEmpty) continue;
                            seenEmpty = true;
                            T2State ns = st; ns.waste.pop_back(); ns.tab[d].push_back(wb);
                            pushNext(std::move(ns), SolverMove{SolverMove::Action::MoveCards, 1, static_cast<uint8_t>(st.waste.size() - 1), static_cast<uint8_t>(10 + d)});
                            continue;
                        }
                        uint8_t db = st.tab[d].back();
                        if (isRed(db) != isRed(wb) && (wb & 0xF) == rDn(db & 0xF)) {
                            T2State ns = st; ns.waste.pop_back(); ns.tab[d].push_back(wb);
                            pushNext(std::move(ns), SolverMove{SolverMove::Action::MoveCards, 1, static_cast<uint8_t>(st.waste.size() - 1), static_cast<uint8_t>(10 + d)});
                        }
                    }
                }
                // 4. Stock draw
                if (!st.stock.empty()) {
                    T2State ns = st; ns.waste.push_back(ns.stock.back()); ns.stock.pop_back();
                    pushNext(std::move(ns), SolverMove{SolverMove::Action::DrawStock, 0, 0, 1});
                }
            }
            result.statesExplored = states;
            result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
            return result;
        }
    }

    // Native solver for Shady Lanes (2d: 2..9 alt-color up A->K, 10..13 4 lanes, 14..17 4 linked reserves)
    if (fastId == "shady_lanes") {
        const auto& piles = initialBoard.piles();
        if (piles.size() >= 18) {
            auto isRed = [](uint8_t b) noexcept -> bool { uint8_t s = b >> 4; return s == 1 || s == 2; };
            auto enc = [](const Card& c) noexcept -> uint8_t {
                return static_cast<uint8_t>((static_cast<uint8_t>(c.suit) << 4) | static_cast<uint8_t>(c.rank));
            };
            struct SLState {
                std::array<uint8_t, 8> fTop{};
                std::array<uint8_t, 8> fCnt{};
                std::array<std::vector<uint8_t>, 4> tab{};
                std::array<uint8_t, 4> res{}; // 0 if empty
                std::vector<uint8_t> waste;
                std::vector<uint8_t> stock;
            };
            SLState root{};
            for (int f = 0; f < 8; ++f) if (!piles[2 + f].cards.empty()) { root.fTop[f] = enc(piles[2 + f].cards.back()); root.fCnt[f] = static_cast<uint8_t>(piles[2 + f].cards.size()); }
            for (int t = 0; t < 4; ++t) {
                for (const auto& c : piles[10 + t].cards) root.tab[t].push_back(enc(c));
                if (!piles[14 + t].cards.empty()) root.res[t] = enc(piles[14 + t].cards.back());
            }
            for (const auto& c : piles[1].cards) root.waste.push_back(enc(c));
            for (const auto& c : piles[0].cards) root.stock.push_back(enc(c));

            auto refill = [](SLState& st) {
                for (int t = 0; t < 4; ++t) {
                    if (st.tab[t].empty() && st.res[t] != 0) { st.tab[t].push_back(st.res[t]); st.res[t] = 0; }
                    if (st.res[t] == 0) {
                        if (!st.waste.empty()) { st.res[t] = st.waste.back(); st.waste.pop_back(); }
                        else if (!st.stock.empty()) { st.res[t] = st.stock.back(); st.stock.pop_back(); }
                    }
                }
            };
            auto canFnd = [&](const SLState& st, uint8_t b, int f) noexcept -> bool {
                uint8_t r = b & 0xF;
                if (st.fCnt[f] == 0) return r == 1;
                if (st.fCnt[f] >= 13) return false;
                return isRed(st.fTop[f]) != isRed(b) && r == (st.fTop[f] & 0xF) + 1;
            };
            auto hashSt = [&](const SLState& st) noexcept -> uint64_t {
                uint64_t h = 14695981039346656037ULL;
                auto mix = [&](uint64_t v) noexcept { h ^= v; h *= 1099511628211ULL; };
                std::array<uint16_t, 8> fh{};
                for (int f = 0; f < 8; ++f) fh[f] = static_cast<uint16_t>((st.fCnt[f] << 8) | (st.fTop[f] & 0xF) | (isRed(st.fTop[f]) ? 0x10 : 0));
                std::sort(fh.begin(), fh.end());
                for (uint16_t v : fh) mix(v);
                mix(st.waste.size()); mix(st.stock.size());
                if (!st.waste.empty()) mix(st.waste.back());
                for (int t = 0; t < 4; ++t) {
                    mix(st.res[t]);
                    mix(st.tab[t].size());
                    for (uint8_t b : st.tab[t]) mix((b & 0xF) | (isRed(b) ? 0x10 : 0));
                }
                return h;
            };
            auto scoreSt = [&](const SLState& st) noexcept -> int {
                int fTot = 0; for (int f = 0; f < 8; ++f) fTot += st.fCnt[f];
                int runs = 0;
                for (int t = 0; t < 4; ++t) for (size_t k = 0; k + 1 < st.tab[t].size(); ++k)
                    if (isRed(st.tab[t][k]) != isRed(st.tab[t][k + 1]) && (st.tab[t][k] & 0xF) == (st.tab[t][k + 1] & 0xF) + 1) ++runs;
                return fTot * 600 + runs * 25 - static_cast<int>(st.waste.size()) * 12 - static_cast<int>(st.stock.size()) * 2;
            };
            struct Node { SLState st; uint32_t parent{UINT32_MAX}; SolverMove move{}; int score{0}; uint16_t depth{0}; };
            std::vector<Node> nodes; nodes.reserve(std::min<size_t>(maxStates + 256u, 65536u));
            auto cmp = [&nodes](uint32_t a, uint32_t b) noexcept {
                if (nodes[a].score != nodes[b].score) return nodes[a].score < nodes[b].score;
                return nodes[a].depth > nodes[b].depth;
            };
            std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp);
            FlatHashSet64 visited; visited.reserve(std::min<size_t>(maxStates * 2u, 65536u));
            Node rn{}; rn.score = scoreSt(root); rn.st = std::move(root);
            nodes.push_back(std::move(rn)); visited.insert(hashSt(nodes[0].st)); pq.push(0u);
            uint32_t states = 0;
            while (!pq.empty()) {
                uint32_t cur = pq.top(); pq.pop(); ++states;
                if ((states & 63u) == 0) {
                    if (cancelSignal && cancelSignal->load(std::memory_order_relaxed)) { result.cancelled = true; break; }
                    float el = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                    if (el >= timeoutMs || states >= maxStates) break;
                }
                const SLState st = nodes[cur].st;
                int fTot = 0; for (int f = 0; f < 8; ++f) fTot += st.fCnt[f];
                if (fTot >= 104) {
                    std::vector<SolverMove> path;
                    for (uint32_t u = cur; u != UINT32_MAX && nodes[u].parent != UINT32_MAX; u = nodes[u].parent) path.push_back(nodes[u].move);
                    std::reverse(path.begin(), path.end());
                    result.solved = true; result.moves = std::move(path); result.statesExplored = states;
                    result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                    return result;
                }
                if (nodes[cur].depth >= 350u) continue;
                auto pushNext = [&](SLState ns, SolverMove mv) {
                    if (!visited.insert(hashSt(ns)).second) return;
                    Node nn{}; nn.score = scoreSt(ns); nn.parent = cur; nn.move = mv;
                    nn.depth = static_cast<uint16_t>(nodes[cur].depth + 1u); nn.st = std::move(ns);
                    uint32_t nid = static_cast<uint32_t>(nodes.size());
                    nodes.push_back(std::move(nn)); pq.push(nid);
                };
                // 1. Tableau & Waste -> Foundation
                for (int t = 0; t < 4; ++t) {
                    if (st.tab[t].empty()) continue;
                    uint8_t tb = st.tab[t].back();
                    for (int f = 0; f < 8; ++f) if (canFnd(st, tb, f)) {
                        SLState ns = st; ns.tab[t].pop_back(); ns.fTop[f] = tb; ns.fCnt[f]++; refill(ns);
                        pushNext(std::move(ns), SolverMove{SolverMove::Action::MoveCards, static_cast<uint8_t>(10 + t), static_cast<uint8_t>(st.tab[t].size() - 1), static_cast<uint8_t>(2 + f)});
                        break;
                    }
                }
                if (!st.waste.empty()) {
                    uint8_t wb = st.waste.back();
                    for (int f = 0; f < 8; ++f) if (canFnd(st, wb, f)) {
                        SLState ns = st; ns.waste.pop_back(); ns.fTop[f] = wb; ns.fCnt[f]++;
                        pushNext(std::move(ns), SolverMove{SolverMove::Action::MoveCards, 1, static_cast<uint8_t>(st.waste.size() - 1), static_cast<uint8_t>(2 + f)});
                        break;
                    }
                }
                // 2. Reserve, Tableau, Waste -> Tableau
                for (int r = 0; r < 4; ++r) {
                    if (st.res[r] == 0) continue;
                    uint8_t rb = st.res[r];
                    for (int d = 0; d < 4; ++d) {
                        if (st.tab[d].empty() || (isRed(st.tab[d].back()) != isRed(rb) && (st.tab[d].back() & 0xF) == (rb & 0xF) + 1)) {
                            SLState ns = st; ns.res[r] = 0; ns.tab[d].push_back(rb); refill(ns);
                            pushNext(std::move(ns), SolverMove{SolverMove::Action::MoveCards, static_cast<uint8_t>(14 + r), 0, static_cast<uint8_t>(10 + d)});
                        }
                    }
                }
                for (int s = 0; s < 4; ++s) {
                    if (st.tab[s].empty()) continue;
                    uint8_t sb = st.tab[s].back();
                    for (int d = 0; d < 4; ++d) {
                        if (d == s || st.tab[d].empty()) continue;
                        if (isRed(st.tab[d].back()) != isRed(sb) && (st.tab[d].back() & 0xF) == (sb & 0xF) + 1) {
                            SLState ns = st; ns.tab[s].pop_back(); ns.tab[d].push_back(sb); refill(ns);
                            pushNext(std::move(ns), SolverMove{SolverMove::Action::MoveCards, static_cast<uint8_t>(10 + s), static_cast<uint8_t>(st.tab[s].size() - 1), static_cast<uint8_t>(10 + d)});
                        }
                    }
                }
                if (!st.waste.empty()) {
                    uint8_t wb = st.waste.back();
                    for (int d = 0; d < 4; ++d) {
                        if (st.tab[d].empty() || (isRed(st.tab[d].back()) != isRed(wb) && (st.tab[d].back() & 0xF) == (wb & 0xF) + 1)) {
                            SLState ns = st; ns.waste.pop_back(); ns.tab[d].push_back(wb);
                            pushNext(std::move(ns), SolverMove{SolverMove::Action::MoveCards, 1, static_cast<uint8_t>(st.waste.size() - 1), static_cast<uint8_t>(10 + d)});
                        }
                    }
                }
                // 3. Stock draw
                if (!st.stock.empty()) {
                    SLState ns = st; ns.waste.push_back(ns.stock.back()); ns.stock.pop_back();
                    pushNext(std::move(ns), SolverMove{SolverMove::Action::DrawStock, 0, 0, 1});
                }
            }
            result.statesExplored = states;
            result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
            return result;
        }
    }

    // Native solver for Intelligence (2d: 2..9 suit-up, 10..27 18x3 fans up/down suit, auto-refill 3 from stock, 2 gather-redeals)
    if (fastId == "intelligence") {
        const auto& piles = initialBoard.piles();
        if (piles.size() >= 28) {
            auto enc = [](const Card& c) noexcept -> uint8_t {
                return static_cast<uint8_t>((static_cast<uint8_t>(c.suit) << 4) | static_cast<uint8_t>(c.rank));
            };
            struct IntState {
                std::array<uint8_t, 8> fSuit{};
                std::array<uint8_t, 8> fCnt{};
                std::array<std::vector<uint8_t>, 18> fan{};
                std::vector<uint8_t> stock;
                uint8_t redeals{0};
            };
            IntState root{};
            for (int f = 0; f < 8; ++f) if (!piles[2 + f].cards.empty()) {
                root.fSuit[f] = static_cast<uint8_t>(piles[2 + f].cards[0].suit);
                root.fCnt[f] = static_cast<uint8_t>(piles[2 + f].cards.size());
            }
            for (int t = 0; t < 18; ++t) for (const auto& c : piles[10 + t].cards) root.fan[t].push_back(enc(c));
            for (const auto& c : piles[0].cards) root.stock.push_back(enc(c));

            auto refill3 = [](IntState& st) {
                for (int t = 0; t < 18; ++t) {
                    if (st.fan[t].empty() && !st.stock.empty()) {
                        for (int k = 0; k < 3 && !st.stock.empty(); ++k) {
                            st.fan[t].push_back(st.stock.back()); st.stock.pop_back();
                        }
                    }
                }
            };
            auto hashSt = [](const IntState& st) noexcept -> uint64_t {
                uint64_t h = 14695981039346656037ULL;
                auto mix = [&](uint64_t v) noexcept { h ^= v; h *= 1099511628211ULL; };
                std::array<uint16_t, 8> fh{};
                for (int f = 0; f < 8; ++f) fh[f] = static_cast<uint16_t>((st.fSuit[f] << 8) | st.fCnt[f]);
                std::sort(fh.begin(), fh.end());
                for (uint16_t v : fh) mix(v);
                mix(st.redeals); mix(st.stock.size());
                std::array<uint64_t, 18> th{};
                for (int t = 0; t < 18; ++t) {
                    uint64_t v = 14695981039346656037ULL;
                    for (uint8_t b : st.fan[t]) { v ^= b; v *= 1099511628211ULL; }
                    th[t] = v;
                }
                std::sort(th.begin(), th.end());
                for (uint64_t v : th) mix(v);
                return h;
            };
            auto scoreSt = [](const IntState& st) noexcept -> int {
                int fTot = 0; for (int f = 0; f < 8; ++f) fTot += st.fCnt[f];
                int runs = 0;
                for (int t = 0; t < 18; ++t) for (size_t k = 0; k + 1 < st.fan[t].size(); ++k) {
                    uint8_t a = st.fan[t][k], b = st.fan[t][k + 1];
                    if ((a >> 4) == (b >> 4) && ((a & 0xF) == (b & 0xF) + 1 || (b & 0xF) == (a & 0xF) + 1)) ++runs;
                }
                return fTot * 500 - static_cast<int>(st.stock.size()) * 45 + runs * 25 + (2 - static_cast<int>(st.redeals)) * 40;
            };
            struct Node { IntState st; uint32_t parent{UINT32_MAX}; SolverMove move{}; int score{0}; uint16_t depth{0}; };
            std::vector<Node> nodes; nodes.reserve(std::min<size_t>(maxStates + 256u, 65536u));
            auto cmp = [&nodes](uint32_t a, uint32_t b) noexcept {
                if (nodes[a].score != nodes[b].score) return nodes[a].score < nodes[b].score;
                return nodes[a].depth > nodes[b].depth;
            };
            std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp);
            FlatHashSet64 visited; visited.reserve(std::min<size_t>(maxStates * 2u, 65536u));
            Node rn{}; rn.score = scoreSt(root); rn.st = std::move(root);
            nodes.push_back(std::move(rn)); visited.insert(hashSt(nodes[0].st)); pq.push(0u);
            uint32_t states = 0;
            while (!pq.empty()) {
                uint32_t cur = pq.top(); pq.pop(); ++states;
                if ((states & 63u) == 0) {
                    if (cancelSignal && cancelSignal->load(std::memory_order_relaxed)) { result.cancelled = true; break; }
                    float el = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                    if (el >= timeoutMs || states >= maxStates) break;
                }
                const IntState st = nodes[cur].st;
                int fTot = 0; for (int f = 0; f < 8; ++f) fTot += st.fCnt[f];
                if (fTot >= 104) {
                    std::vector<SolverMove> path;
                    for (uint32_t u = cur; u != UINT32_MAX && nodes[u].parent != UINT32_MAX; u = nodes[u].parent) path.push_back(nodes[u].move);
                    std::reverse(path.begin(), path.end());
                    result.solved = true; result.moves = std::move(path); result.statesExplored = states;
                    result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                    return result;
                }
                if (nodes[cur].depth >= 300u) continue;
                auto pushNext = [&](IntState ns, SolverMove mv) {
                    if (!visited.insert(hashSt(ns)).second) return;
                    Node nn{}; nn.score = scoreSt(ns); nn.parent = cur; nn.move = mv;
                    nn.depth = static_cast<uint16_t>(nodes[cur].depth + 1u); nn.st = std::move(ns);
                    uint32_t nid = static_cast<uint32_t>(nodes.size());
                    nodes.push_back(std::move(nn)); pq.push(nid);
                };
                // 1. Dominant: any card -> Foundation
                bool dom = false;
                for (int t = 0; t < 18 && !dom; ++t) {
                    if (st.fan[t].empty()) continue;
                    uint8_t b = st.fan[t].back(); uint8_t s = b >> 4, r = b & 0xF;
                    for (int f = 0; f < 8; ++f) {
                        if ((st.fCnt[f] == 0 && r == 1) || (st.fCnt[f] > 0 && st.fCnt[f] < 13 && st.fSuit[f] == s && r == st.fCnt[f] + 1)) {
                            IntState ns = st; ns.fan[t].pop_back(); if (ns.fCnt[f] == 0) ns.fSuit[f] = s; ns.fCnt[f]++; refill3(ns);
                            pushNext(std::move(ns), SolverMove{SolverMove::Action::MoveCards, static_cast<uint8_t>(10 + t), static_cast<uint8_t>(st.fan[t].size() - 1), static_cast<uint8_t>(2 + f)});
                            dom = true; break;
                        }
                    }
                }
                if (dom) continue;
                // 2. Fan -> Fan (up or down in same suit)
                for (int s = 0; s < 18; ++s) {
                    if (st.fan[s].empty()) continue;
                    uint8_t sb = st.fan[s].back(); uint8_t ss = sb >> 4, sr = sb & 0xF;
                    for (int d = 0; d < 18; ++d) {
                        if (d == s || st.fan[d].empty()) continue;
                        uint8_t db = st.fan[d].back();
                        if ((db >> 4) == ss && (sr == (db & 0xF) + 1 || (db & 0xF) == sr + 1)) {
                            IntState ns = st; ns.fan[s].pop_back(); ns.fan[d].push_back(sb); refill3(ns);
                            pushNext(std::move(ns), SolverMove{SolverMove::Action::MoveCards, static_cast<uint8_t>(10 + s), static_cast<uint8_t>(st.fan[s].size() - 1), static_cast<uint8_t>(10 + d)});
                        }
                    }
                }
                // 3. Gather & Redeal (matches fv_gather_redeal(10, 27, 3, 2))
                if (st.redeals < 2u) {
                    IntState ns = st;
                    for (int t = 17; t >= 0; --t) {
                        while (!ns.fan[t].empty()) { ns.stock.push_back(ns.fan[t].back()); ns.fan[t].pop_back(); }
                    }
                    if (!ns.stock.empty()) {
                        ns.redeals++;
                        for (int t = 0; t < 18 && !ns.stock.empty(); ++t) {
                            for (int k = 0; k < 3 && !ns.stock.empty(); ++k) { ns.fan[t].push_back(ns.stock.back()); ns.stock.pop_back(); }
                        }
                        pushNext(std::move(ns), SolverMove{SolverMove::Action::DrawStock, 0, 0, 10});
                    }
                }
            }
            result.statesExplored = states;
            result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
            return result;
        }
    }

    // Native solver for New York (2d: 0 Stock, 1 Draw, 2..9 dynamic wrap suit-up, 10..17 8x1 alt-color wrap, 18..20 3 Waste)
    if (fastId == "new_york") {
        const auto& piles = initialBoard.piles();
        if (piles.size() >= 21 && !piles[2].cards.empty()) {
            const uint8_t baseRank = static_cast<uint8_t>(piles[2].cards[0].rank);
            auto isRed = [](uint8_t b) noexcept -> bool { uint8_t s = b >> 4; return s == 1 || s == 2; };
            auto rUp = [](uint8_t r) noexcept -> uint8_t { return static_cast<uint8_t>((r % 13u) + 1u); };
            auto rDn = [](uint8_t r) noexcept -> uint8_t { return static_cast<uint8_t>(r == 1u ? 13u : r - 1u); };
            auto enc = [](const Card& c) noexcept -> uint8_t {
                return static_cast<uint8_t>((static_cast<uint8_t>(c.suit) << 4) | static_cast<uint8_t>(c.rank));
            };
            struct NYState {
                std::array<uint8_t, 8> fTop{};
                std::array<uint8_t, 8> fCnt{};
                std::array<std::vector<uint8_t>, 8> tab{};
                std::array<std::vector<uint8_t>, 3> waste{};
                uint8_t draw{0};
                std::vector<uint8_t> stock;
            };
            NYState root{};
            for (int f = 0; f < 8; ++f) if (!piles[2 + f].cards.empty()) { root.fTop[f] = enc(piles[2 + f].cards.back()); root.fCnt[f] = static_cast<uint8_t>(piles[2 + f].cards.size()); }
            for (int t = 0; t < 8; ++t) for (const auto& c : piles[10 + t].cards) root.tab[t].push_back(enc(c));
            for (int w = 0; w < 3; ++w) for (const auto& c : piles[18 + w].cards) root.waste[w].push_back(enc(c));
            if (!piles[1].cards.empty()) root.draw = enc(piles[1].cards.back());
            for (const auto& c : piles[0].cards) root.stock.push_back(enc(c));

            auto canFnd = [&](const NYState& st, uint8_t b, int f) noexcept -> bool {
                uint8_t s = b >> 4, r = b & 0xF;
                if (st.fCnt[f] == 0) return r == baseRank;
                if (st.fCnt[f] >= 13) return false;
                return (st.fTop[f] >> 4) == s && r == rUp(st.fTop[f] & 0xF);
            };
            auto hashSt = [](const NYState& st) noexcept -> uint64_t {
                uint64_t h = 14695981039346656037ULL;
                auto mix = [&](uint64_t v) noexcept { h ^= v; h *= 1099511628211ULL; };
                std::array<uint16_t, 8> fh{};
                for (int f = 0; f < 8; ++f) fh[f] = static_cast<uint16_t>((st.fCnt[f] << 8) | st.fTop[f]);
                std::sort(fh.begin(), fh.end());
                for (uint16_t v : fh) mix(v);
                mix(st.draw); mix(st.stock.size());
                std::array<uint64_t, 8> th{};
                for (int t = 0; t < 8; ++t) {
                    uint64_t v = 14695981039346656037ULL;
                    for (uint8_t b : st.tab[t]) { v ^= b; v *= 1099511628211ULL; }
                    th[t] = v;
                }
                std::sort(th.begin(), th.end());
                for (uint64_t v : th) mix(v);
                std::array<uint64_t, 3> wh{};
                for (int w = 0; w < 3; ++w) {
                    uint64_t v = 14695981039346656037ULL;
                    for (uint8_t b : st.waste[w]) { v ^= b; v *= 1099511628211ULL; }
                    wh[w] = v;
                }
                std::sort(wh.begin(), wh.end());
                for (uint64_t v : wh) mix(v);
                return h;
            };
            auto scoreSt = [&](const NYState& st) noexcept -> int {
                int fTot = 0; for (int f = 0; f < 8; ++f) fTot += st.fCnt[f];
                int runs = 0, emp = 0;
                for (int t = 0; t < 8; ++t) {
                    if (st.tab[t].empty()) ++emp;
                    for (size_t k = 0; k + 1 < st.tab[t].size(); ++k)
                        if (isRed(st.tab[t][k]) != isRed(st.tab[t][k + 1]) && (st.tab[t][k + 1] & 0xF) == rDn(st.tab[t][k] & 0xF)) ++runs;
                }
                int wTot = static_cast<int>(st.waste[0].size() + st.waste[1].size() + st.waste[2].size());
                return fTot * 600 + emp * 80 + runs * 25 - wTot * 8 - static_cast<int>(st.stock.size()) * 2;
            };
            struct Node { NYState st; uint32_t parent{UINT32_MAX}; SolverMove move{}; int score{0}; uint16_t depth{0}; };
            std::vector<Node> nodes; nodes.reserve(std::min<size_t>(maxStates + 256u, 65536u));
            auto cmp = [&nodes](uint32_t a, uint32_t b) noexcept {
                if (nodes[a].score != nodes[b].score) return nodes[a].score < nodes[b].score;
                return nodes[a].depth > nodes[b].depth;
            };
            std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp);
            FlatHashSet64 visited; visited.reserve(std::min<size_t>(maxStates * 2u, 65536u));
            Node rn{}; rn.score = scoreSt(root); rn.st = std::move(root);
            nodes.push_back(std::move(rn)); visited.insert(hashSt(nodes[0].st)); pq.push(0u);
            uint32_t states = 0;
            while (!pq.empty()) {
                uint32_t cur = pq.top(); pq.pop(); ++states;
                if ((states & 63u) == 0) {
                    if (cancelSignal && cancelSignal->load(std::memory_order_relaxed)) { result.cancelled = true; break; }
                    float el = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                    if (el >= timeoutMs || states >= maxStates) break;
                }
                const NYState st = nodes[cur].st;
                int fTot = 0; for (int f = 0; f < 8; ++f) fTot += st.fCnt[f];
                if (fTot >= 104) {
                    std::vector<SolverMove> path;
                    for (uint32_t u = cur; u != UINT32_MAX && nodes[u].parent != UINT32_MAX; u = nodes[u].parent) path.push_back(nodes[u].move);
                    std::reverse(path.begin(), path.end());
                    result.solved = true; result.moves = std::move(path); result.statesExplored = states;
                    result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                    return result;
                }
                if (nodes[cur].depth >= 400u) continue;
                auto pushNext = [&](NYState ns, SolverMove mv) {
                    if (!visited.insert(hashSt(ns)).second) return;
                    Node nn{}; nn.score = scoreSt(ns); nn.parent = cur; nn.move = mv;
                    nn.depth = static_cast<uint16_t>(nodes[cur].depth + 1u); nn.st = std::move(ns);
                    uint32_t nid = static_cast<uint32_t>(nodes.size());
                    nodes.push_back(std::move(nn)); pq.push(nid);
                };
                // 1. Dominant: Draw -> Foundation, or Tableau/Waste -> Foundation
                bool dom = false;
                if (st.draw != 0) {
                    for (int f = 0; f < 8; ++f) if (canFnd(st, st.draw, f)) {
                        NYState ns = st; ns.fTop[f] = ns.draw; ns.fCnt[f]++; ns.draw = 0;
                        pushNext(std::move(ns), SolverMove{SolverMove::Action::MoveCards, 1, 0, static_cast<uint8_t>(2 + f)});
                        dom = true; break;
                    }
                }
                for (int t = 0; t < 8 && !dom; ++t) if (!st.tab[t].empty()) {
                    uint8_t b = st.tab[t].back();
                    for (int f = 0; f < 8; ++f) if (canFnd(st, b, f)) {
                        NYState ns = st; ns.tab[t].pop_back(); ns.fTop[f] = b; ns.fCnt[f]++;
                        pushNext(std::move(ns), SolverMove{SolverMove::Action::MoveCards, static_cast<uint8_t>(10 + t), static_cast<uint8_t>(st.tab[t].size() - 1), static_cast<uint8_t>(2 + f)});
                        dom = true; break;
                    }
                }
                for (int w = 0; w < 3 && !dom; ++w) if (!st.waste[w].empty()) {
                    uint8_t b = st.waste[w].back();
                    for (int f = 0; f < 8; ++f) if (canFnd(st, b, f)) {
                        NYState ns = st; ns.waste[w].pop_back(); ns.fTop[f] = b; ns.fCnt[f]++;
                        pushNext(std::move(ns), SolverMove{SolverMove::Action::MoveCards, static_cast<uint8_t>(18 + w), static_cast<uint8_t>(st.waste[w].size() - 1), static_cast<uint8_t>(2 + f)});
                        dom = true; break;
                    }
                }
                if (dom) continue;
                // 2. If Draw slot has a card: play to Tableau or park on one of 3 Waste piles
                if (st.draw != 0) {
                    bool pushedEmptyT = false;
                    for (int d = 0; d < 8; ++d) {
                        if (st.tab[d].empty()) {
                            if (pushedEmptyT) continue;
                            pushedEmptyT = true;
                        } else {
                            uint8_t db = st.tab[d].back();
                            if (isRed(db) == isRed(st.draw) || (st.draw & 0xF) != rDn(db & 0xF)) continue;
                        }
                        NYState ns = st; ns.tab[d].push_back(ns.draw); ns.draw = 0;
                        pushNext(std::move(ns), SolverMove{SolverMove::Action::MoveCards, 1, 0, static_cast<uint8_t>(10 + d)});
                    }
                    bool pushedEmptyW = false;
                    for (int w = 0; w < 3; ++w) {
                        if (st.waste[w].empty()) { if (pushedEmptyW) continue; pushedEmptyW = true; }
                        NYState ns = st; ns.waste[w].push_back(ns.draw); ns.draw = 0;
                        pushNext(std::move(ns), SolverMove{SolverMove::Action::MoveCards, 1, 0, static_cast<uint8_t>(18 + w)});
                    }
                } else {
                    // 3. Tableau -> Tableau, Waste -> Tableau, or Draw from Stock
                    for (int s = 0; s < 8; ++s) if (!st.tab[s].empty()) {
                        uint8_t sb = st.tab[s].back();
                        for (int d = 0; d < 8; ++d) {
                            if (d == s || st.tab[d].empty()) continue;
                            uint8_t db = st.tab[d].back();
                            if (isRed(db) != isRed(sb) && (sb & 0xF) == rDn(db & 0xF)) {
                                NYState ns = st; ns.tab[s].pop_back(); ns.tab[d].push_back(sb);
                                pushNext(std::move(ns), SolverMove{SolverMove::Action::MoveCards, static_cast<uint8_t>(10 + s), static_cast<uint8_t>(st.tab[s].size() - 1), static_cast<uint8_t>(10 + d)});
                            }
                        }
                    }
                    for (int w = 0; w < 3; ++w) if (!st.waste[w].empty()) {
                        uint8_t wb = st.waste[w].back();
                        bool pushedEmptyT = false;
                        for (int d = 0; d < 8; ++d) {
                            if (st.tab[d].empty()) { if (pushedEmptyT) continue; pushedEmptyT = true; }
                            else {
                                uint8_t db = st.tab[d].back();
                                if (isRed(db) == isRed(wb) || (wb & 0xF) != rDn(db & 0xF)) continue;
                            }
                            NYState ns = st; ns.waste[w].pop_back(); ns.tab[d].push_back(wb);
                            pushNext(std::move(ns), SolverMove{SolverMove::Action::MoveCards, static_cast<uint8_t>(18 + w), static_cast<uint8_t>(st.waste[w].size() - 1), static_cast<uint8_t>(10 + d)});
                        }
                    }
                    if (!st.stock.empty()) {
                        NYState ns = st; ns.draw = ns.stock.back(); ns.stock.pop_back();
                        pushNext(std::move(ns), SolverMove{SolverMove::Action::DrawStock, 0, 0, 1});
                    }
                }
            }
            result.statesExplored = states;
            result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
            return result;
        }
    }

    // Native solver for Double Dot (1d columns: 0 Stock, 2..5 Fnd +2 mod 13 suit, 6..13 8T -2 mod 13 any suit, row deal)
    if (fastId == "double_dot") {
        const auto& piles = initialBoard.piles();
        if (piles.size() >= 14) {
            auto up2 = [](uint8_t r) noexcept -> uint8_t { return static_cast<uint8_t>(((r + 1u) % 13u) + 1u); };
            auto dn2 = [](uint8_t r) noexcept -> uint8_t { return static_cast<uint8_t>(((r + 10u) % 13u) + 1u); };
            struct DDState {
                std::array<uint8_t, 4> fSuit{};
                std::array<uint8_t, 4> fTop{};
                std::array<uint8_t, 4> fCnt{};
                std::array<std::vector<uint8_t>, 8> tab{}; // (suit<<4)|rank
                std::vector<uint8_t> stock;
            };
            DDState root{};
            for (int f = 0; f < 4; ++f) {
                if (!piles[2 + f].cards.empty()) {
                    root.fSuit[f] = static_cast<uint8_t>(piles[2 + f].cards.back().suit);
                    root.fTop[f] = static_cast<uint8_t>(piles[2 + f].cards.back().rank);
                    root.fCnt[f] = static_cast<uint8_t>(piles[2 + f].cards.size());
                }
            }
            for (int t = 0; t < 8; ++t) {
                for (const auto& c : piles[6 + t].cards)
                    root.tab[t].push_back(static_cast<uint8_t>((static_cast<uint8_t>(c.suit) << 4) | static_cast<uint8_t>(c.rank)));
            }
            for (const auto& c : piles[0].cards)
                root.stock.push_back(static_cast<uint8_t>((static_cast<uint8_t>(c.suit) << 4) | static_cast<uint8_t>(c.rank)));

            auto hashSt = [](const DDState& st) noexcept -> uint64_t {
                uint64_t h = 14695981039346656037ULL;
                auto mix = [&](uint64_t v) noexcept { h ^= v; h *= 1099511628211ULL; };
                for (int f = 0; f < 4; ++f) mix((static_cast<uint64_t>(st.fCnt[f]) << 8) | st.fTop[f]);
                mix(st.stock.size());
                std::array<uint64_t, 8> ch{};
                for (int t = 0; t < 8; ++t) {
                    uint64_t v = 14695981039346656037ULL;
                    for (uint8_t b : st.tab[t]) { v ^= b; v *= 1099511628211ULL; }
                    ch[t] = v;
                }
                std::sort(ch.begin(), ch.end());
                for (uint64_t v : ch) mix(v);
                return h;
            };
            auto scoreSt = [&](const DDState& st) noexcept -> int {
                int fTot = st.fCnt[0] + st.fCnt[1] + st.fCnt[2] + st.fCnt[3];
                int emp = 0, runs = 0;
                for (int t = 0; t < 8; ++t) {
                    if (st.tab[t].empty()) { ++emp; continue; }
                    for (size_t k = 0; k + 1 < st.tab[t].size(); ++k) {
                        if ((st.tab[t][k + 1] & 0xF) == dn2(st.tab[t][k] & 0xF)) ++runs;
                    }
                }
                return fTot * 400 + emp * 90 + runs * 35 - static_cast<int>(st.stock.size()) * 8;
            };
            struct Node { DDState st; uint32_t parent{UINT32_MAX}; SolverMove move{}; int score{0}; uint16_t depth{0}; };
            std::vector<Node> nodes;
            nodes.reserve(std::min<size_t>(maxStates + 256u, 65536u));
            auto cmp = [&nodes](uint32_t a, uint32_t b) noexcept {
                if (nodes[a].score != nodes[b].score) return nodes[a].score < nodes[b].score;
                return nodes[a].depth > nodes[b].depth;
            };
            std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp);
            FlatHashSet64 visited;
            visited.reserve(std::min<size_t>(maxStates * 2u, 65536u));
            Node rn{}; rn.score = scoreSt(root); rn.st = std::move(root);
            nodes.push_back(std::move(rn));
            visited.insert(hashSt(nodes[0].st));
            pq.push(0u);
            uint32_t states = 0;
            while (!pq.empty()) {
                uint32_t cur = pq.top(); pq.pop();
                ++states;
                if ((states & 63u) == 0) {
                    if (cancelSignal && cancelSignal->load(std::memory_order_relaxed)) { result.cancelled = true; break; }
                    float el = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                    if (el >= timeoutMs || states >= maxStates) break;
                }
                const DDState st = nodes[cur].st;
                if (st.fCnt[0] + st.fCnt[1] + st.fCnt[2] + st.fCnt[3] >= 52u) {
                    std::vector<SolverMove> path;
                    for (uint32_t u = cur; u != UINT32_MAX && nodes[u].parent != UINT32_MAX; u = nodes[u].parent) path.push_back(nodes[u].move);
                    std::reverse(path.begin(), path.end());
                    result.solved = true; result.moves = std::move(path); result.statesExplored = states;
                    result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                    return result;
                }
                if (nodes[cur].depth >= 250u) continue;
                auto pushNext = [&](DDState ns, SolverMove mv) {
                    if (!visited.insert(hashSt(ns)).second) return;
                    Node nn{}; nn.score = scoreSt(ns); nn.parent = cur; nn.move = mv;
                    nn.depth = static_cast<uint16_t>(nodes[cur].depth + 1u); nn.st = std::move(ns);
                    uint32_t nid = static_cast<uint32_t>(nodes.size());
                    nodes.push_back(std::move(nn)); pq.push(nid);
                };
                // 1. Dominant foundation move
                bool dom = false;
                for (int t = 0; t < 8 && !dom; ++t) {
                    if (st.tab[t].empty()) continue;
                    uint8_t b = st.tab[t].back();
                    uint8_t s = b >> 4, r = b & 0xF;
                    for (int f = 0; f < 4; ++f) {
                        if (st.fCnt[f] < 13 && st.fSuit[f] == s && r == up2(st.fTop[f])) {
                            DDState ns = st;
                            ns.tab[t].pop_back();
                            ns.fTop[f] = r; ns.fCnt[f]++;
                            pushNext(std::move(ns), SolverMove{SolverMove::Action::MoveCards, static_cast<uint8_t>(6 + t), static_cast<uint8_t>(st.tab[t].size() - 1), static_cast<uint8_t>(2 + f)});
                            dom = true; break;
                        }
                    }
                }
                if (dom) continue;
                // 2. Tableau-to-tableau (-2 mod 13 ordered runs)
                for (int s = 0; s < 8; ++s) {
                    if (st.tab[s].empty()) continue;
                    size_t sz = st.tab[s].size();
                    size_t runStart = sz - 1;
                    while (runStart > 0 && (st.tab[s][runStart] & 0xF) == dn2(st.tab[s][runStart - 1] & 0xF)) --runStart;
                    bool pushedEmpty = false;
                    for (size_t idx = runStart; idx < sz; ++idx) {
                        uint8_t r = st.tab[s][idx] & 0xF;
                        for (int d = 0; d < 8; ++d) {
                            if (d == s) continue;
                            if (st.tab[d].empty()) {
                                if (idx == 0 || pushedEmpty) continue;
                                pushedEmpty = true;
                            } else {
                                if (r != dn2(st.tab[d].back() & 0xF)) continue;
                                if (idx > 0 && (st.tab[s][idx - 1] & 0xF) == (st.tab[d].back() & 0xF)) continue;
                            }
                            DDState ns = st;
                            for (size_t k = idx; k < sz; ++k) ns.tab[d].push_back(st.tab[s][k]);
                            ns.tab[s].resize(idx);
                            pushNext(std::move(ns), SolverMove{SolverMove::Action::MoveCards, static_cast<uint8_t>(6 + s), static_cast<uint8_t>(idx), static_cast<uint8_t>(6 + d)});
                        }
                    }
                }
                // 3. Stock row deal
                if (!st.stock.empty()) {
                    DDState ns = st;
                    for (int t = 0; t < 8 && !ns.stock.empty(); ++t) {
                        ns.tab[t].push_back(ns.stock.back());
                        ns.stock.pop_back();
                    }
                    pushNext(std::move(ns), SolverMove{SolverMove::Action::DrawStock, 0, 0, 6});
                }
            }
            result.statesExplored = states;
            result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
            return result;
        }
    }

    // --- The Spark (2d: 0 Stock, 1 Waste1, 2..9 Fnd K->A suit, 10..21 Tab up suit single, 22 Waste2; Stock deals 3 to W1 + 3 to W2) ---
    if (initialBoard.activeGameDef().id == "the_spark") {
        handled = true;
        const auto& piles = initialBoard.piles();
        if (piles.size() >= 23) {
            struct SpkState {
                uint8_t fTop[8]{}, fLen[8]{}, fCnt = 0;
                uint8_t tab[12][24]{}, tLen[12]{};
                uint8_t w1[64]{}, w1Len = 0;
                uint8_t w2[64]{}, w2Len = 0;
                uint8_t stk[96]{}, sLen = 0;
            };
            auto enc = [](const Card& c) noexcept -> uint8_t {
                return static_cast<uint8_t>((static_cast<uint8_t>(c.suit) << 4) | static_cast<uint8_t>(c.rank));
            };
            SpkState init{};
            for (const auto& c : piles[0].cards) init.stk[init.sLen++] = enc(c);
            for (const auto& c : piles[1].cards) init.w1[init.w1Len++] = enc(c);
            for (const auto& c : piles[22].cards) init.w2[init.w2Len++] = enc(c);
            for (int f = 0; f < 8; ++f) {
                init.fLen[f] = static_cast<uint8_t>(piles[2 + f].cards.size());
                init.fCnt += init.fLen[f];
                if (init.fLen[f] > 0) init.fTop[f] = enc(piles[2 + f].cards.back());
            }
            for (int t = 0; t < 12; ++t) {
                for (const auto& c : piles[10 + t].cards) init.tab[t][init.tLen[t]++] = enc(c);
            }
            auto fndTarget = [](const SpkState& s, uint8_t card) noexcept -> int {
                uint8_t su = card >> 4, rk = card & 0xF;
                for (int f = 0; f < 8; ++f) {
                    if (s.fLen[f] == 0) { if (rk == 13) return f; }
                    else if ((s.fTop[f] >> 4) == su && rk + 1 == (s.fTop[f] & 0xF)) return f;
                }
                return -1;
            };
            auto hashSt = [](const SpkState& s) noexcept -> uint64_t {
                uint64_t h = kFnvOffsetBasis;
                h = fnvMix(h, (uint64_t(s.fCnt) << 24) | (uint64_t(s.sLen) << 16) | (uint64_t(s.w1Len) << 8) | s.w2Len);
                if (s.w1Len) h = fnvMix(h, s.w1[s.w1Len - 1]);
                if (s.w2Len) h = fnvMix(h, s.w2[s.w2Len - 1]);
                for (int t = 0; t < 12; ++t) {
                    h = fnvMix(h, 0xFF00ULL | s.tLen[t]);
                    for (int i = 0; i < s.tLen[t]; ++i) h = fnvMix(h, s.tab[t][i]);
                }
                return h;
            };
            auto scoreSt = [](const SpkState& s) noexcept -> int {
                int sc = static_cast<int>(s.fCnt) * 700 - static_cast<int>(s.w1Len + s.w2Len) * 6 - static_cast<int>(s.sLen) * 2;
                for (int t = 0; t < 12; ++t) {
                    if (s.tLen[t] == 0) sc += 90;
                    else {
                        for (int i = 0; i + 1 < s.tLen[t]; ++i) {
                            if ((s.tab[t][i] >> 4) == (s.tab[t][i + 1] >> 4) && ((s.tab[t][i] & 0xF) + 1) == (s.tab[t][i + 1] & 0xF)) sc += 45;
                        }
                    }
                }
                return sc;
            };
            struct Node { SpkState st; uint32_t parent; SolverMove move; int score; };
            std::vector<Node> nodes;
            nodes.reserve(std::min<uint32_t>(maxStates, 65536u));
            nodes.push_back({init, UINT32_MAX, {}, scoreSt(init)});
            auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
            std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp);
            pq.push(0);
            FlatHashSet64 visited;
            visited.insert(hashSt(init));
            uint32_t states = 0;
            while (!pq.empty() && states < maxStates) {
                if ((states & 511u) == 0u) {
                    if (cancelSignal && cancelSignal->load(std::memory_order_relaxed)) break;
                    if (std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count() >= timeoutMs) break;
                }
                uint32_t cur = pq.top(); pq.pop(); ++states;
                const SpkState st = nodes[cur].st;
                if (st.fCnt >= 104u) {
                    std::vector<SolverMove> path;
                    for (uint32_t u = cur; u != UINT32_MAX && nodes[u].parent != UINT32_MAX; u = nodes[u].parent) path.push_back(nodes[u].move);
                    std::reverse(path.begin(), path.end());
                    result.solved = true; result.moves = std::move(path); result.statesExplored = states;
                    result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                    return result;
                }
                auto pushNext = [&](const SpkState& ns, const SolverMove& mv) -> bool {
                    if (!visited.insert(hashSt(ns)).second) return false;
                    uint32_t nid = static_cast<uint32_t>(nodes.size());
                    nodes.push_back({ns, cur, mv, scoreSt(ns)});
                    if (ns.fCnt >= 104u) {
                        std::vector<SolverMove> path;
                        for (uint32_t u = nid; u != UINT32_MAX && nodes[u].parent != UINT32_MAX; u = nodes[u].parent) path.push_back(nodes[u].move);
                        std::reverse(path.begin(), path.end());
                        result.solved = true; result.moves = std::move(path); result.statesExplored = states;
                        result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                        return true;
                    }
                    pq.push(nid);
                    return false;
                };
                // 1. Dominant foundation move
                bool dom = false;
                for (int t = 0; t < 12 && !dom; ++t) if (st.tLen[t] > 0) {
                    int ft = fndTarget(st, st.tab[t][st.tLen[t] - 1]);
                    if (ft >= 0) {
                        SpkState ns = st; uint8_t fi = static_cast<uint8_t>(ns.tLen[t] - 1);
                        ns.fTop[ft] = ns.tab[t][--ns.tLen[t]]; ++ns.fLen[ft]; ++ns.fCnt;
                        if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(10 + t), fi, static_cast<uint8_t>(2 + ft)})) return result;
                        dom = true;
                    }
                }
                if (!dom && st.w1Len > 0) {
                    int ft = fndTarget(st, st.w1[st.w1Len - 1]);
                    if (ft >= 0) {
                        SpkState ns = st; uint8_t fi = static_cast<uint8_t>(ns.w1Len - 1);
                        ns.fTop[ft] = ns.w1[--ns.w1Len]; ++ns.fLen[ft]; ++ns.fCnt;
                        if (pushNext(ns, {SolverMove::Action::MoveCards, 1, fi, static_cast<uint8_t>(2 + ft)})) return result;
                        dom = true;
                    }
                }
                if (!dom && st.w2Len > 0) {
                    int ft = fndTarget(st, st.w2[st.w2Len - 1]);
                    if (ft >= 0) {
                        SpkState ns = st; uint8_t fi = static_cast<uint8_t>(ns.w2Len - 1);
                        ns.fTop[ft] = ns.w2[--ns.w2Len]; ++ns.fLen[ft]; ++ns.fCnt;
                        if (pushNext(ns, {SolverMove::Action::MoveCards, 22, fi, static_cast<uint8_t>(2 + ft)})) return result;
                        dom = true;
                    }
                }
                if (dom) continue;
                // 2. Waste1 / Waste2 -> Tableau
                if (st.w1Len > 0) {
                    uint8_t ci = st.w1[st.w1Len - 1]; bool seenEmpty = false;
                    for (int t = 0; t < 12; ++t) if (st.tLen[t] < 24) {
                        if (st.tLen[t] == 0) { if (seenEmpty) continue; seenEmpty = true; }
                        else { uint8_t top = st.tab[t][st.tLen[t] - 1]; if ((top >> 4) != (ci >> 4) || (ci & 0xF) != (top & 0xF) + 1) continue; }
                        SpkState ns = st; uint8_t fi = static_cast<uint8_t>(ns.w1Len - 1);
                        ns.tab[t][ns.tLen[t]++] = ns.w1[--ns.w1Len];
                        if (pushNext(ns, {SolverMove::Action::MoveCards, 1, fi, static_cast<uint8_t>(10 + t)})) return result;
                    }
                }
                if (st.w2Len > 0) {
                    uint8_t ci = st.w2[st.w2Len - 1]; bool seenEmpty = false;
                    for (int t = 0; t < 12; ++t) if (st.tLen[t] < 24) {
                        if (st.tLen[t] == 0) { if (seenEmpty) continue; seenEmpty = true; }
                        else { uint8_t top = st.tab[t][st.tLen[t] - 1]; if ((top >> 4) != (ci >> 4) || (ci & 0xF) != (top & 0xF) + 1) continue; }
                        SpkState ns = st; uint8_t fi = static_cast<uint8_t>(ns.w2Len - 1);
                        ns.tab[t][ns.tLen[t]++] = ns.w2[--ns.w2Len];
                        if (pushNext(ns, {SolverMove::Action::MoveCards, 22, fi, static_cast<uint8_t>(10 + t)})) return result;
                    }
                }
                // 3. Tableau -> Tableau (single card, build up in suit)
                for (int i = 0; i < 12; ++i) if (st.tLen[i] > 0) {
                    uint8_t ci = st.tab[i][st.tLen[i] - 1]; bool seenEmpty = false;
                    for (int j = 0; j < 12; ++j) if (i != j && st.tLen[j] < 24) {
                        if (st.tLen[j] == 0) { if (seenEmpty || st.tLen[i] == 1) continue; seenEmpty = true; }
                        else {
                            uint8_t top = st.tab[j][st.tLen[j] - 1];
                            if ((top >> 4) != (ci >> 4) || (ci & 0xF) != (top & 0xF) + 1) continue;
                            if (st.tLen[i] >= 2 && (st.tab[i][st.tLen[i] - 2] >> 4) == (ci >> 4) && ((st.tab[i][st.tLen[i] - 2] & 0xF) + 1) == (ci & 0xF)) continue;
                        }
                        SpkState ns = st; uint8_t fi = static_cast<uint8_t>(ns.tLen[i] - 1);
                        ns.tab[j][ns.tLen[j]++] = ns.tab[i][--ns.tLen[i]];
                        if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(10 + i), fi, static_cast<uint8_t>(10 + j)})) return result;
                    }
                }
                // 4. Stock click (3 to Waste 1, 3 to Waste 2)
                if (st.sLen > 0) {
                    SpkState ns = st;
                    for (int k = 0; k < 3 && ns.sLen > 0; ++k) ns.w1[ns.w1Len++] = ns.stk[--ns.sLen];
                    for (int k = 0; k < 3 && ns.sLen > 0; ++k) ns.w2[ns.w2Len++] = ns.stk[--ns.sLen];
                    if (pushNext(ns, {SolverMove::Action::DrawStock, 0, 0, 1})) return result;
                }
            }
            result.statesExplored = states;
            result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
            return result;
        }
    }

    // --- The Red and the Black (2d: 8 pre-placed Aces 2..9 up alt-color, 4 Tab 10..13 down alt-color single, 4 Cells 14..17 Waste-only in, Tab-only out) ---
    if (initialBoard.activeGameDef().id == "the_red_and_the_black") {
        handled = true;
        const auto& piles = initialBoard.piles();
        if (piles.size() >= 18) {
            auto enc = [](const Card& c) noexcept -> uint8_t { return static_cast<uint8_t>((static_cast<uint8_t>(c.suit) << 4) | static_cast<uint8_t>(c.rank)); };
            auto isRed = [](uint8_t b) noexcept -> bool { uint8_t s = b >> 4; return s == 1 || s == 2; };
            struct TrbState {
                uint8_t fTop[8]{}, fLen[8]{}, fCnt = 0;
                uint8_t tab[4][24]{}, tLen[4]{};
                uint8_t cell[4]{};
                uint8_t w[96]{}, wLen = 0, stk[96]{}, sLen = 0;
            };
            TrbState init{};
            for (const auto& c : piles[0].cards) init.stk[init.sLen++] = enc(c);
            for (const auto& c : piles[1].cards) init.w[init.wLen++] = enc(c);
            for (int f = 0; f < 8; ++f) { init.fLen[f] = static_cast<uint8_t>(piles[2 + f].cards.size()); init.fCnt += init.fLen[f]; if (init.fLen[f]) init.fTop[f] = enc(piles[2 + f].cards.back()); }
            for (int t = 0; t < 4; ++t) for (const auto& c : piles[10 + t].cards) init.tab[t][init.tLen[t]++] = enc(c);
            for (int c = 0; c < 4; ++c) if (!piles[14 + c].cards.empty()) init.cell[c] = enc(piles[14 + c].cards.back());
            auto fndTarget = [&](const TrbState& s, uint8_t card) noexcept -> int {
                uint8_t r = card & 0xF;
                for (int f = 0; f < 8; ++f) if (s.fLen[f] > 0 && s.fLen[f] < 13 && isRed(s.fTop[f]) != isRed(card) && r == (s.fTop[f] & 0xF) + 1) return f;
                return -1;
            };
            auto hashSt = [&](const TrbState& s) noexcept -> uint64_t {
                uint64_t h = kFnvOffsetBasis;
                h = fnvMix(h, (uint64_t(s.fCnt) << 16) | (uint64_t(s.sLen) << 8) | s.wLen);
                if (s.wLen) h = fnvMix(h, s.w[s.wLen - 1]);
                for (int c = 0; c < 4; ++c) h = fnvMix(h, s.cell[c]);
                for (int t = 0; t < 4; ++t) { h = fnvMix(h, 0xFF00ULL | s.tLen[t]); for (int i = 0; i < s.tLen[t]; ++i) h = fnvMix(h, (s.tab[t][i] & 0xF) | (isRed(s.tab[t][i]) ? 0x10 : 0)); }
                return h;
            };
            auto scoreSt = [&](const TrbState& s) noexcept -> int {
                int sc = static_cast<int>(s.fCnt) * 700 - static_cast<int>(s.wLen) * 8 - static_cast<int>(s.sLen) * 2;
                for (int c = 0; c < 4; ++c) if (s.cell[c] == 0) sc += 55;
                for (int t = 0; t < 4; ++t) {
                    if (s.tLen[t] == 0) sc += 75;
                    else for (int i = 0; i + 1 < s.tLen[t]; ++i) if (isRed(s.tab[t][i]) != isRed(s.tab[t][i + 1]) && (s.tab[t][i] & 0xF) == (s.tab[t][i + 1] & 0xF) + 1) sc += 35;
                }
                return sc;
            };
            struct Node { TrbState st; uint32_t parent; SolverMove move; int score; };
            std::vector<Node> nodes; nodes.reserve(std::min<uint32_t>(maxStates, 65536u));
            nodes.push_back({init, UINT32_MAX, {}, scoreSt(init)});
            auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
            std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp); pq.push(0);
            FlatHashSet64 visited; visited.insert(hashSt(init));
            uint32_t states = 0;
            while (!pq.empty() && states < maxStates) {
                if ((states & 511u) == 0u && ((cancelSignal && cancelSignal->load(std::memory_order_relaxed)) || std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count() >= timeoutMs)) break;
                uint32_t cur = pq.top(); pq.pop(); ++states;
                const TrbState st = nodes[cur].st;
                auto pushNext = [&](const TrbState& ns, const SolverMove& mv) -> bool {
                    if (!visited.insert(hashSt(ns)).second) return false;
                    uint32_t nid = static_cast<uint32_t>(nodes.size()); nodes.push_back({ns, cur, mv, scoreSt(ns)});
                    if (ns.fCnt >= 104u) {
                        std::vector<SolverMove> path;
                        for (uint32_t u = nid; u != UINT32_MAX && nodes[u].parent != UINT32_MAX; u = nodes[u].parent) path.push_back(nodes[u].move);
                        std::reverse(path.begin(), path.end());
                        result.solved = true; result.moves = std::move(path); result.statesExplored = states;
                        result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                        return true;
                    }
                    pq.push(nid); return false;
                };
                bool dom = false;
                for (int t = 0; t < 4 && !dom; ++t) if (st.tLen[t] > 0) {
                    int ft = fndTarget(st, st.tab[t][st.tLen[t] - 1]);
                    if (ft >= 0) { TrbState ns = st; uint8_t fi = static_cast<uint8_t>(ns.tLen[t] - 1); ns.fTop[ft] = ns.tab[t][--ns.tLen[t]]; ++ns.fLen[ft]; ++ns.fCnt; if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(10 + t), fi, static_cast<uint8_t>(2 + ft)})) return result; dom = true; }
                }
                if (!dom && st.wLen > 0) {
                    int ft = fndTarget(st, st.w[st.wLen - 1]);
                    if (ft >= 0) { TrbState ns = st; uint8_t fi = static_cast<uint8_t>(ns.wLen - 1); ns.fTop[ft] = ns.w[--ns.wLen]; ++ns.fLen[ft]; ++ns.fCnt; if (pushNext(ns, {SolverMove::Action::MoveCards, 1, fi, static_cast<uint8_t>(2 + ft)})) return result; dom = true; }
                }
                if (dom) continue;
                // Cell -> Tableau
                for (int c = 0; c < 4; ++c) if (st.cell[c] != 0) {
                    uint8_t ci = st.cell[c]; bool se = false;
                    for (int t = 0; t < 4; ++t) if (st.tLen[t] < 24) {
                        if (st.tLen[t] == 0) { if (se) continue; se = true; }
                        else { uint8_t top = st.tab[t][st.tLen[t] - 1]; if (isRed(top) == isRed(ci) || (top & 0xF) != (ci & 0xF) + 1) continue; }
                        TrbState ns = st; ns.tab[t][ns.tLen[t]++] = ci; ns.cell[c] = 0;
                        if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(14 + c), 0, static_cast<uint8_t>(10 + t)})) return result;
                    }
                }
                // Waste -> Tableau or Empty Cell
                if (st.wLen > 0) {
                    uint8_t ci = st.w[st.wLen - 1]; bool se = false;
                    for (int t = 0; t < 4; ++t) if (st.tLen[t] < 24) {
                        if (st.tLen[t] == 0) { if (se) continue; se = true; }
                        else { uint8_t top = st.tab[t][st.tLen[t] - 1]; if (isRed(top) == isRed(ci) || (top & 0xF) != (ci & 0xF) + 1) continue; }
                        TrbState ns = st; uint8_t fi = static_cast<uint8_t>(ns.wLen - 1); ns.tab[t][ns.tLen[t]++] = ns.w[--ns.wLen];
                        if (pushNext(ns, {SolverMove::Action::MoveCards, 1, fi, static_cast<uint8_t>(10 + t)})) return result;
                    }
                    for (int c = 0; c < 4; ++c) if (st.cell[c] == 0) {
                        TrbState ns = st; uint8_t fi = static_cast<uint8_t>(ns.wLen - 1); ns.cell[c] = ns.w[--ns.wLen];
                        if (pushNext(ns, {SolverMove::Action::MoveCards, 1, fi, static_cast<uint8_t>(14 + c)})) return result;
                        break;
                    }
                }
                // Tableau -> Tableau
                for (int i = 0; i < 4; ++i) if (st.tLen[i] > 0) {
                    uint8_t ci = st.tab[i][st.tLen[i] - 1]; bool se = false;
                    for (int j = 0; j < 4; ++j) if (i != j && st.tLen[j] < 24) {
                        if (st.tLen[j] == 0) { if (se || st.tLen[i] == 1) continue; se = true; }
                        else { uint8_t top = st.tab[j][st.tLen[j] - 1]; if (isRed(top) == isRed(ci) || (top & 0xF) != (ci & 0xF) + 1) continue; }
                        TrbState ns = st; uint8_t fi = static_cast<uint8_t>(ns.tLen[i] - 1); ns.tab[j][ns.tLen[j]++] = ns.tab[i][--ns.tLen[i]];
                        if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(10 + i), fi, static_cast<uint8_t>(10 + j)})) return result;
                    }
                }
                if (st.sLen > 0) {
                    TrbState ns = st; ns.w[ns.wLen++] = ns.stk[--ns.sLen];
                    if (pushNext(ns, {SolverMove::Action::DrawStock, 0, 0, 1})) return result;
                }
            }
            result.statesExplored = states;
            result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
            return result;
        }
    }

    // --- Octave (2d: 8 pre-placed Aces 2..9 up suit, 8x3 Tab 10..17 down alt-color single, 8 Pass-2 Reserves 18..25, Draw 1 + 1 redeal) ---
    if (initialBoard.activeGameDef().id == "octave") {
        handled = true;
        const auto& piles = initialBoard.piles();
        if (piles.size() >= 26) {
            auto enc = [](const Card& c) noexcept -> uint8_t { return static_cast<uint8_t>((static_cast<uint8_t>(c.suit) << 4) | static_cast<uint8_t>(c.rank)); };
            auto isRed = [](uint8_t b) noexcept -> bool { uint8_t s = b >> 4; return s == 1 || s == 2; };
            struct OctState {
                uint8_t fTop[8]{}, fLen[8]{}, fCnt = 0;
                uint8_t tab[8][20]{}, tLen[8]{};
                uint8_t res[8]{};
                uint8_t w[80]{}, wLen = 0, stk[80]{}, sLen = 0, red = 0;
            };
            OctState init{};
            for (const auto& c : piles[0].cards) init.stk[init.sLen++] = enc(c);
            for (const auto& c : piles[1].cards) init.w[init.wLen++] = enc(c);
            for (int f = 0; f < 8; ++f) { init.fLen[f] = static_cast<uint8_t>(piles[2 + f].cards.size()); init.fCnt += init.fLen[f]; if (init.fLen[f]) init.fTop[f] = enc(piles[2 + f].cards.back()); }
            for (int t = 0; t < 8; ++t) for (const auto& c : piles[10 + t].cards) init.tab[t][init.tLen[t]++] = enc(c);
            for (int r = 0; r < 8; ++r) if (!piles[18 + r].cards.empty()) init.res[r] = enc(piles[18 + r].cards.back());
            auto fndTarget = [&](const OctState& s, uint8_t card) noexcept -> int {
                uint8_t su = card >> 4, r = card & 0xF;
                for (int f = 0; f < 8; ++f) if (s.fLen[f] > 0 && s.fLen[f] < 13 && (s.fTop[f] >> 4) == su && r == (s.fTop[f] & 0xF) + 1) return f;
                return -1;
            };
            auto refillRes = [](OctState& s) noexcept {
                if (s.red >= 1 && s.sLen > 0) {
                    for (int r = 0; r < 8 && s.sLen > 0; ++r) if (s.res[r] == 0) s.res[r] = s.stk[--s.sLen];
                }
            };
            auto hashSt = [](const OctState& s) noexcept -> uint64_t {
                uint64_t h = kFnvOffsetBasis;
                h = fnvMix(h, (uint64_t(s.fCnt) << 18) | (uint64_t(s.red) << 16) | (uint64_t(s.sLen) << 8) | s.wLen);
                if (s.wLen) h = fnvMix(h, s.w[s.wLen - 1]);
                for (int r = 0; r < 8; ++r) h = fnvMix(h, s.res[r]);
                for (int t = 0; t < 8; ++t) { h = fnvMix(h, 0xFF00ULL | s.tLen[t]); for (int i = 0; i < s.tLen[t]; ++i) h = fnvMix(h, s.tab[t][i]); }
                return h;
            };
            auto scoreSt = [&](const OctState& s) noexcept -> int {
                int sc = static_cast<int>(s.fCnt) * 700 + static_cast<int>(s.red) * 120 - static_cast<int>(s.wLen) * 6 - static_cast<int>(s.sLen) * 2;
                for (int t = 0; t < 8; ++t) {
                    if (s.tLen[t] == 0) sc += 80;
                    else for (int i = 0; i + 1 < s.tLen[t]; ++i) if (isRed(s.tab[t][i]) != isRed(s.tab[t][i + 1]) && (s.tab[t][i] & 0xF) == (s.tab[t][i + 1] & 0xF) + 1) sc += 35;
                }
                return sc;
            };
            struct Node { OctState st; uint32_t parent; SolverMove move; int score; };
            std::vector<Node> nodes; nodes.reserve(std::min<uint32_t>(maxStates, 65536u));
            nodes.push_back({init, UINT32_MAX, {}, scoreSt(init)});
            auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
            std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp); pq.push(0);
            FlatHashSet64 visited; visited.insert(hashSt(init));
            uint32_t states = 0;
            while (!pq.empty() && states < maxStates) {
                if ((states & 511u) == 0u && ((cancelSignal && cancelSignal->load(std::memory_order_relaxed)) || std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count() >= timeoutMs)) break;
                uint32_t cur = pq.top(); pq.pop(); ++states;
                const OctState st = nodes[cur].st;
                auto pushNext = [&](const OctState& ns, const SolverMove& mv) -> bool {
                    if (!visited.insert(hashSt(ns)).second) return false;
                    uint32_t nid = static_cast<uint32_t>(nodes.size()); nodes.push_back({ns, cur, mv, scoreSt(ns)});
                    if (ns.fCnt >= 104u) {
                        std::vector<SolverMove> path;
                        for (uint32_t u = nid; u != UINT32_MAX && nodes[u].parent != UINT32_MAX; u = nodes[u].parent) path.push_back(nodes[u].move);
                        std::reverse(path.begin(), path.end());
                        result.solved = true; result.moves = std::move(path); result.statesExplored = states;
                        result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                        return true;
                    }
                    pq.push(nid); return false;
                };
                bool dom = false;
                for (int t = 0; t < 8 && !dom; ++t) if (st.tLen[t] > 0) {
                    int ft = fndTarget(st, st.tab[t][st.tLen[t] - 1]);
                    if (ft >= 0) { OctState ns = st; uint8_t fi = static_cast<uint8_t>(ns.tLen[t] - 1); ns.fTop[ft] = ns.tab[t][--ns.tLen[t]]; ++ns.fLen[ft]; ++ns.fCnt; if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(10 + t), fi, static_cast<uint8_t>(2 + ft)})) return result; dom = true; }
                }
                for (int r = 0; r < 8 && !dom; ++r) if (st.res[r] != 0) {
                    int ft = fndTarget(st, st.res[r]);
                    if (ft >= 0) { OctState ns = st; ns.fTop[ft] = ns.res[r]; ns.res[r] = 0; ++ns.fLen[ft]; ++ns.fCnt; refillRes(ns); if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(18 + r), 0, static_cast<uint8_t>(2 + ft)})) return result; dom = true; }
                }
                if (!dom && st.wLen > 0) {
                    int ft = fndTarget(st, st.w[st.wLen - 1]);
                    if (ft >= 0) { OctState ns = st; uint8_t fi = static_cast<uint8_t>(ns.wLen - 1); ns.fTop[ft] = ns.w[--ns.wLen]; ++ns.fLen[ft]; ++ns.fCnt; if (pushNext(ns, {SolverMove::Action::MoveCards, 1, fi, static_cast<uint8_t>(2 + ft)})) return result; dom = true; }
                }
                if (dom) continue;
                for (int r = 0; r < 8; ++r) if (st.res[r] != 0) {
                    uint8_t ci = st.res[r]; bool se = false;
                    for (int t = 0; t < 8; ++t) if (st.tLen[t] < 20) {
                        if (st.tLen[t] == 0) { if (se) continue; se = true; }
                        else { uint8_t top = st.tab[t][st.tLen[t] - 1]; if (isRed(top) == isRed(ci) || (top & 0xF) != (ci & 0xF) + 1) continue; }
                        OctState ns = st; ns.tab[t][ns.tLen[t]++] = ci; ns.res[r] = 0; refillRes(ns);
                        if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(18 + r), 0, static_cast<uint8_t>(10 + t)})) return result;
                    }
                }
                if (st.wLen > 0) {
                    uint8_t ci = st.w[st.wLen - 1]; bool se = false;
                    for (int t = 0; t < 8; ++t) if (st.tLen[t] < 20) {
                        if (st.tLen[t] == 0) { if (se) continue; se = true; }
                        else { uint8_t top = st.tab[t][st.tLen[t] - 1]; if (isRed(top) == isRed(ci) || (top & 0xF) != (ci & 0xF) + 1) continue; }
                        OctState ns = st; uint8_t fi = static_cast<uint8_t>(ns.wLen - 1); ns.tab[t][ns.tLen[t]++] = ns.w[--ns.wLen];
                        if (pushNext(ns, {SolverMove::Action::MoveCards, 1, fi, static_cast<uint8_t>(10 + t)})) return result;
                    }
                }
                for (int i = 0; i < 8; ++i) if (st.tLen[i] > 0) {
                    uint8_t ci = st.tab[i][st.tLen[i] - 1]; bool se = false;
                    for (int j = 0; j < 8; ++j) if (i != j && st.tLen[j] < 20) {
                        if (st.tLen[j] == 0) { if (se || st.tLen[i] == 1) continue; se = true; }
                        else { uint8_t top = st.tab[j][st.tLen[j] - 1]; if (isRed(top) == isRed(ci) || (top & 0xF) != (ci & 0xF) + 1) continue; }
                        OctState ns = st; uint8_t fi = static_cast<uint8_t>(ns.tLen[i] - 1); ns.tab[j][ns.tLen[j]++] = ns.tab[i][--ns.tLen[i]];
                        if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(10 + i), fi, static_cast<uint8_t>(10 + j)})) return result;
                    }
                }
                if (st.red == 0) {
                    if (st.sLen > 0) {
                        OctState ns = st; ns.w[ns.wLen++] = ns.stk[--ns.sLen];
                        if (pushNext(ns, {SolverMove::Action::DrawStock, 0, 0, 1})) return result;
                    } else if (st.wLen > 0) {
                        OctState ns = st;
                        while (ns.wLen > 0) ns.stk[ns.sLen++] = ns.w[--ns.wLen];
                        ns.red = 1; refillRes(ns);
                        if (pushNext(ns, {SolverMove::Action::DrawStock, 0, 0, 1})) return result;
                    }
                }
            }
            result.statesExplored = states;
            result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
            return result;
        }
    }

    // --- Alternation (2d: 8 Fnd 2..9 up suit, 7x7 Tab 10..16 alt face-up/down, alt-color runs, any on empty, Draw 1, 0 redeals) ---
    if (initialBoard.activeGameDef().id == "alternation") {
        handled = true;
        const auto& piles = initialBoard.piles();
        if (piles.size() >= 17) {
            auto enc = [](const Card& c) noexcept -> uint8_t { return static_cast<uint8_t>((static_cast<uint8_t>(c.suit) << 4) | static_cast<uint8_t>(c.rank) | (c.faceUp ? 0x80u : 0u)); };
            auto isRed = [](uint8_t b) noexcept -> bool { uint8_t s = (b >> 4) & 3u; return s == 1u || s == 2u; };
            auto isUp = [](uint8_t b) noexcept -> bool { return (b & 0x80u) != 0u; };
            struct AltnState {
                uint8_t fTop[8]{}, fLen[8]{}, fCnt = 0;
                uint8_t tab[7][28]{}, tLen[7]{};
                uint8_t w[64]{}, wLen = 0, stk[64]{}, sLen = 0;
            };
            AltnState init{};
            for (const auto& c : piles[0].cards) init.stk[init.sLen++] = enc(c) & 0x7Fu;
            for (const auto& c : piles[1].cards) init.w[init.wLen++] = enc(c) | 0x80u;
            for (int f = 0; f < 8; ++f) { init.fLen[f] = static_cast<uint8_t>(piles[2 + f].cards.size()); init.fCnt += init.fLen[f]; if (init.fLen[f]) init.fTop[f] = enc(piles[2 + f].cards.back()) & 0x7Fu; }
            for (int t = 0; t < 7; ++t) for (const auto& c : piles[10 + t].cards) init.tab[t][init.tLen[t]++] = enc(c);
            auto fndTarget = [](const AltnState& s, uint8_t card) noexcept -> int {
                uint8_t su = (card >> 4) & 3u, r = card & 0xFu;
                for (int f = 0; f < 8; ++f) {
                    if (s.fLen[f] == 0) { if (r == 1u) return f; }
                    else if (s.fLen[f] < 13u && ((s.fTop[f] >> 4) & 3u) == su && r == (s.fTop[f] & 0xFu) + 1u) return f;
                }
                return -1;
            };
            auto flipTops = [](AltnState& s) noexcept {
                for (int t = 0; t < 7; ++t) if (s.tLen[t] > 0) s.tab[t][s.tLen[t] - 1] |= 0x80u;
            };
            auto hashSt = [](const AltnState& s) noexcept -> uint64_t {
                uint64_t h = kFnvOffsetBasis;
                h = fnvMix(h, (uint64_t(s.fCnt) << 16) | (uint64_t(s.sLen) << 8) | s.wLen);
                if (s.wLen) h = fnvMix(h, s.w[s.wLen - 1]);
                for (int t = 0; t < 7; ++t) { h = fnvMix(h, 0xFF00ULL | s.tLen[t]); for (int i = 0; i < s.tLen[t]; ++i) h = fnvMix(h, s.tab[t][i]); }
                return h;
            };
            auto scoreSt = [&](const AltnState& s) noexcept -> int {
                int sc = static_cast<int>(s.fCnt) * 700 - static_cast<int>(s.wLen) * 10 - static_cast<int>(s.sLen) * 3;
                for (int t = 0; t < 7; ++t) {
                    if (s.tLen[t] == 0) sc += 140;
                    else {
                        for (int i = 0; i < s.tLen[t]; ++i) {
                            if (!isUp(s.tab[t][i])) sc -= 120;
                            else if (i + 1 < s.tLen[t] && isUp(s.tab[t][i + 1]) && isRed(s.tab[t][i]) != isRed(s.tab[t][i + 1]) && (s.tab[t][i] & 0xFu) == (s.tab[t][i + 1] & 0xFu) + 1u) sc += 40;
                        }
                    }
                }
                return sc;
            };
            struct Node { AltnState st; uint32_t parent; SolverMove move; int score; };
            std::vector<Node> nodes; nodes.reserve(std::min<uint32_t>(maxStates, 65536u));
            nodes.push_back({init, UINT32_MAX, {}, scoreSt(init)});
            auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
            std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp); pq.push(0);
            FlatHashSet64 visited; visited.insert(hashSt(init));
            uint32_t states = 0;
            while (!pq.empty() && states < maxStates) {
                if ((states & 511u) == 0u && ((cancelSignal && cancelSignal->load(std::memory_order_relaxed)) || std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count() >= timeoutMs)) break;
                uint32_t cur = pq.top(); pq.pop(); ++states;
                const AltnState st = nodes[cur].st;
                auto pushNext = [&](const AltnState& ns, const SolverMove& mv) -> bool {
                    if (!visited.insert(hashSt(ns)).second) return false;
                    uint32_t nid = static_cast<uint32_t>(nodes.size()); nodes.push_back({ns, cur, mv, scoreSt(ns)});
                    if (ns.fCnt >= 104u) {
                        std::vector<SolverMove> path;
                        for (uint32_t u = nid; u != UINT32_MAX && nodes[u].parent != UINT32_MAX; u = nodes[u].parent) path.push_back(nodes[u].move);
                        std::reverse(path.begin(), path.end());
                        result.solved = true; result.moves = std::move(path); result.statesExplored = states;
                        result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                        return true;
                    }
                    pq.push(nid); return false;
                };
                bool dom = false;
                for (int t = 0; t < 7 && !dom; ++t) if (st.tLen[t] > 0) {
                    int ft = fndTarget(st, st.tab[t][st.tLen[t] - 1]);
                    if (ft >= 0) { AltnState ns = st; uint8_t fi = static_cast<uint8_t>(ns.tLen[t] - 1); ns.fTop[ft] = ns.tab[t][--ns.tLen[t]] & 0x7Fu; ++ns.fLen[ft]; ++ns.fCnt; flipTops(ns); if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(10 + t), fi, static_cast<uint8_t>(2 + ft)})) return result; dom = true; }
                }
                if (!dom && st.wLen > 0) {
                    int ft = fndTarget(st, st.w[st.wLen - 1]);
                    if (ft >= 0) { AltnState ns = st; uint8_t fi = static_cast<uint8_t>(ns.wLen - 1); ns.fTop[ft] = ns.w[--ns.wLen] & 0x7Fu; ++ns.fLen[ft]; ++ns.fCnt; if (pushNext(ns, {SolverMove::Action::MoveCards, 1, fi, static_cast<uint8_t>(2 + ft)})) return result; dom = true; }
                }
                if (dom) continue;
                // Tableau maximal ordered run -> Tableau
                for (int i = 0; i < 7; ++i) if (st.tLen[i] > 0) {
                    int runStart = st.tLen[i] - 1;
                    while (runStart > 0 && isUp(st.tab[i][runStart - 1]) && isRed(st.tab[i][runStart - 1]) != isRed(st.tab[i][runStart]) && (st.tab[i][runStart - 1] & 0xFu) == (st.tab[i][runStart] & 0xFu) + 1u) --runStart;
                    uint8_t lead = st.tab[i][runStart]; int len = st.tLen[i] - runStart; bool se = false;
                    for (int j = 0; j < 7; ++j) if (i != j && st.tLen[j] + len <= 28) {
                        if (st.tLen[j] == 0) { if (se || runStart == 0) continue; se = true; }
                        else { uint8_t top = st.tab[j][st.tLen[j] - 1]; if (isRed(top) == isRed(lead) || (top & 0xFu) != (lead & 0xFu) + 1u) continue; }
                        AltnState ns = st; for (int k = 0; k < len; ++k) ns.tab[j][ns.tLen[j]++] = st.tab[i][runStart + k];
                        ns.tLen[i] = static_cast<uint8_t>(runStart); flipTops(ns);
                        if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(10 + i), static_cast<uint8_t>(runStart), static_cast<uint8_t>(10 + j)})) return result;
                    }
                }
                // Waste -> Tableau
                if (st.wLen > 0) {
                    uint8_t ci = st.w[st.wLen - 1]; bool se = false;
                    for (int j = 0; j < 7; ++j) if (st.tLen[j] < 28) {
                        if (st.tLen[j] == 0) { if (se) continue; se = true; }
                        else { uint8_t top = st.tab[j][st.tLen[j] - 1]; if (isRed(top) == isRed(ci) || (top & 0xFu) != (ci & 0xFu) + 1u) continue; }
                        AltnState ns = st; uint8_t fi = static_cast<uint8_t>(ns.wLen - 1); ns.tab[j][ns.tLen[j]++] = ns.w[--ns.wLen] | 0x80u;
                        if (pushNext(ns, {SolverMove::Action::MoveCards, 1, fi, static_cast<uint8_t>(10 + j)})) return result;
                    }
                }
                if (st.sLen > 0) {
                    AltnState ns = st; ns.w[ns.wLen++] = ns.stk[--ns.sLen] | 0x80u;
                    if (pushNext(ns, {SolverMove::Action::DrawStock, 0, 0, 1})) return result;
                }
            }
            result.statesExplored = states;
            result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
            return result;
        }
    }

    // --- Open Peek (1d Fully Open Osmosis: 0..3 Fnd, 4..7 4x4 piles, 8..42 35 single reserves) ---
    if (initialBoard.activeGameDef().id == "open_peek") {
        handled = true;
        const auto& piles = initialBoard.piles();
        if (piles.size() >= 43 && !piles[0].cards.empty()) {
            auto enc = [](const Card& c) noexcept -> uint8_t { return static_cast<uint8_t>((static_cast<uint8_t>(c.suit) << 4) | static_cast<uint8_t>(c.rank)); };
            const uint8_t baseRank = static_cast<uint8_t>(piles[0].cards[0].rank);
            struct OpState {
                uint16_t fMask[4]{};
                uint8_t fSuit[4]{255, 255, 255, 255};
                uint8_t fCnt{0};
                uint8_t pLen[4]{};
                uint64_t rMask{0};
            };
            uint8_t pCard[4][4]{};
            uint8_t rCard[35]{};
            OpState init{};
            init.fSuit[0] = static_cast<uint8_t>(piles[0].cards[0].suit);
            for (const auto& c : piles[0].cards) {
                init.fMask[0] |= static_cast<uint16_t>(1u << static_cast<int>(c.rank));
                ++init.fCnt;
            }
            for (int p = 0; p < 4; ++p) {
                init.pLen[p] = static_cast<uint8_t>(std::min<size_t>(piles[4 + p].cards.size(), 4u));
                for (uint8_t k = 0; k < init.pLen[p]; ++k) pCard[p][k] = enc(piles[4 + p].cards[k]);
            }
            for (int r = 0; r < 35; ++r) {
                if (!piles[8 + r].cards.empty()) {
                    rCard[r] = enc(piles[8 + r].cards[0]);
                    init.rMask |= (1ULL << r);
                }
            }
            auto hashSt = [](const OpState& s) noexcept -> uint64_t {
                uint64_t h = kFnvOffsetBasis;
                for (int f = 0; f < 4; ++f) h = fnvMix(h, (uint64_t(s.fSuit[f]) << 16) | s.fMask[f]);
                h = fnvMix(h, (uint64_t(s.pLen[0]) << 12) | (uint64_t(s.pLen[1]) << 8) | (uint64_t(s.pLen[2]) << 4) | s.pLen[3]);
                h = fnvMix(h, s.rMask);
                return h;
            };
            auto canPlay = [&](const OpState& s, uint8_t cv, int f) noexcept -> bool {
                uint8_t su = cv >> 4, rk = cv & 0xFu;
                if (f == 0) return (s.fSuit[0] == 255) ? (rk == baseRank) : (su == s.fSuit[0]);
                if (s.fMask[f - 1] == 0) return false;
                if (s.fSuit[f] == 255) return rk == baseRank;
                if (su != s.fSuit[f]) return false;
                return (s.fMask[f - 1] & static_cast<uint16_t>(1u << rk)) != 0;
            };
            struct Node { OpState st; uint32_t parent; SolverMove move; int score; };
            std::vector<Node> nodes; nodes.reserve(std::min<uint32_t>(maxStates, 32768u));
            nodes.push_back({init, UINT32_MAX, {}, init.fCnt * 100});
            auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
            std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp); pq.push(0);
            FlatHashSet64 visited; visited.insert(hashSt(init));
            uint32_t states = 0;
            while (!pq.empty() && states < maxStates) {
                if ((states & 511u) == 0u && ((cancelSignal && cancelSignal->load(std::memory_order_relaxed)) || std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count() >= timeoutMs)) break;
                uint32_t cur = pq.top(); pq.pop(); ++states;
                const OpState st = nodes[cur].st;
                auto tryPlay = [&](uint8_t cv, uint8_t fromZ, uint8_t cardIdx, int f, bool isPile, int idx) -> bool {
                    OpState ns = st;
                    uint8_t su = cv >> 4, rk = cv & 0xFu;
                    if (ns.fSuit[f] == 255) ns.fSuit[f] = su;
                    ns.fMask[f] |= static_cast<uint16_t>(1u << rk);
                    ++ns.fCnt;
                    if (isPile) --ns.pLen[idx]; else ns.rMask &= ~(1ULL << idx);
                    if (!visited.insert(hashSt(ns)).second) return false;
                    int sc = ns.fCnt * 200 - (ns.pLen[0] + ns.pLen[1] + ns.pLen[2] + ns.pLen[3]) * 60;
                    uint32_t nid = static_cast<uint32_t>(nodes.size());
                    nodes.push_back({ns, cur, {SolverMove::Action::MoveCards, fromZ, cardIdx, static_cast<uint8_t>(f)}, sc});
                    if (ns.fCnt == 52) {
                        std::vector<SolverMove> path;
                        for (uint32_t u = nid; u != UINT32_MAX && nodes[u].parent != UINT32_MAX; u = nodes[u].parent) path.push_back(nodes[u].move);
                        std::reverse(path.begin(), path.end());
                        result.solved = true; result.moves = std::move(path); result.statesExplored = states;
                        result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                        return true;
                    }
                    pq.push(nid);
                    return false;
                };
                // Force any non-base-rank card play immediately (100% dominant!)
                bool forced = false;
                for (int p = 0; p < 4 && !forced; ++p) if (st.pLen[p] > 0) {
                    uint8_t cv = pCard[p][st.pLen[p] - 1];
                    for (int f = 0; f < 4; ++f) if (st.fSuit[f] != 255 && canPlay(st, cv, f)) {
                        if (tryPlay(cv, static_cast<uint8_t>(4 + p), static_cast<uint8_t>(st.pLen[p] - 1), f, true, p)) return result;
                        forced = true; break;
                    }
                }
                for (int r = 0; r < 35 && !forced; ++r) if (st.rMask & (1ULL << r)) {
                    uint8_t cv = rCard[r];
                    for (int f = 0; f < 4; ++f) if (st.fSuit[f] != 255 && canPlay(st, cv, f)) {
                        if (tryPlay(cv, static_cast<uint8_t>(8 + r), 0, f, false, r)) return result;
                        forced = true; break;
                    }
                }
                if (forced) continue;
                // Otherwise branch on starting the next empty foundation with an available baseRank card
                int nextF = -1;
                for (int f = 1; f < 4; ++f) if (st.fSuit[f] == 255) { nextF = f; break; }
                if (nextF < 0) continue;
                for (int p = 0; p < 4; ++p) if (st.pLen[p] > 0) {
                    uint8_t cv = pCard[p][st.pLen[p] - 1];
                    if (canPlay(st, cv, nextF)) {
                        if (tryPlay(cv, static_cast<uint8_t>(4 + p), static_cast<uint8_t>(st.pLen[p] - 1), nextF, true, p)) return result;
                    }
                }
                for (int r = 0; r < 35; ++r) if (st.rMask & (1ULL << r)) {
                    uint8_t cv = rCard[r];
                    if (canPlay(st, cv, nextF)) {
                        if (tryPlay(cv, static_cast<uint8_t>(8 + r), 0, nextF, false, r)) return result;
                    }
                }
            }
            result.statesExplored = states;
            result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
            return result;
        }
    }

    // --- Boxing the Compass (2d Four Winds: 0..7 8 Aces, 8..39 8x4 suit-locked grid, 40 Waste, 41 Stock, 1 redeal) ---
    if (initialBoard.activeGameDef().id == "boxing_the_compass") {
        handled = true;
        const auto& piles = initialBoard.piles();
        if (piles.size() >= 42) {
            auto enc = [](const Card& c) noexcept -> uint8_t { return static_cast<uint8_t>((static_cast<uint8_t>(c.suit) << 4) | static_cast<uint8_t>(c.rank)); };
            struct BtcState {
                uint8_t fRank[8]{};
                uint8_t grid[32]{};
                uint8_t stk[64]{}, sLen{0};
                uint8_t wst[64]{}, wLen{0};
                uint8_t redeals{0};
                uint8_t fCnt{0};
            };
            BtcState init{};
            for (int f = 0; f < 8; ++f) {
                init.fRank[f] = piles[f].cards.empty() ? 0 : static_cast<uint8_t>(piles[f].cards.back().rank);
                init.fCnt += static_cast<uint8_t>(piles[f].cards.size());
            }
            for (int i = 0; i < 32; ++i) if (!piles[8 + i].cards.empty()) init.grid[i] = enc(piles[8 + i].cards[0]);
            for (const auto& c : piles[40].cards) init.wst[init.wLen++] = enc(c);
            for (const auto& c : piles[41].cards) init.stk[init.sLen++] = enc(c);
            auto hashSt = [](const BtcState& s) noexcept -> uint64_t {
                uint64_t h = kFnvOffsetBasis;
                for (int f = 0; f < 8; ++f) h = fnvMix(h, s.fRank[f]);
                for (int i = 0; i < 32; ++i) h = fnvMix(h, s.grid[i]);
                h = fnvMix(h, (uint64_t(s.sLen) << 16) | (uint64_t(s.wLen) << 8) | s.redeals);
                if (s.wLen > 0) h = fnvMix(h, s.wst[s.wLen - 1]);
                return h;
            };
            auto scoreSt = [](const BtcState& s) noexcept -> int {
                int emp = 0;
                for (int i = 0; i < 32; ++i) if (s.grid[i] == 0) ++emp;
                return static_cast<int>(s.fCnt) * 400 + emp * 30 + (1 - s.redeals) * 100 - static_cast<int>(s.sLen) * 3;
            };
            struct Node { BtcState st; uint32_t parent; SolverMove move; int score; };
            std::vector<Node> nodes; nodes.reserve(std::min<uint32_t>(maxStates, 32768u));
            nodes.push_back({init, UINT32_MAX, {}, scoreSt(init)});
            auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
            std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp); pq.push(0);
            FlatHashSet64 visited; visited.insert(hashSt(init));
            uint32_t states = 0;
            while (!pq.empty() && states < maxStates) {
                if ((states & 511u) == 0u && ((cancelSignal && cancelSignal->load(std::memory_order_relaxed)) || std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count() >= timeoutMs)) break;
                uint32_t cur = pq.top(); pq.pop(); ++states;
                const BtcState st = nodes[cur].st;
                auto pushNext = [&](const BtcState& ns, const SolverMove& mv) -> bool {
                    if (!visited.insert(hashSt(ns)).second) return false;
                    uint32_t nid = static_cast<uint32_t>(nodes.size()); nodes.push_back({ns, cur, mv, scoreSt(ns)});
                    if (ns.fCnt == 104) {
                        std::vector<SolverMove> path;
                        for (uint32_t u = nid; u != UINT32_MAX && nodes[u].parent != UINT32_MAX; u = nodes[u].parent) path.push_back(nodes[u].move);
                        std::reverse(path.begin(), path.end());
                        result.solved = true; result.moves = std::move(path); result.statesExplored = states;
                        result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                        return true;
                    }
                    pq.push(nid); return false;
                };
                // 1. Dominant foundation moves from grid or waste
                bool movedFnd = false;
                for (int i = 0; i < 32 && !movedFnd; ++i) if (st.grid[i] != 0) {
                    uint8_t su = st.grid[i] >> 4, rk = st.grid[i] & 0xFu;
                    for (int k = 0; k < 2; ++k) {
                        int f = static_cast<int>(su) + k * 4;
                        if (st.fRank[f] > 0 && rk == st.fRank[f] + 1) {
                            BtcState ns = st; ns.grid[i] = 0; ns.fRank[f] = rk; ++ns.fCnt;
                            if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(8 + i), 0, static_cast<uint8_t>(f)})) return result;
                            movedFnd = true; break;
                        }
                    }
                }
                if (!movedFnd && st.wLen > 0) {
                    uint8_t cv = st.wst[st.wLen - 1]; uint8_t su = cv >> 4, rk = cv & 0xFu;
                    for (int k = 0; k < 2; ++k) {
                        int f = static_cast<int>(su) + k * 4;
                        if (st.fRank[f] > 0 && rk == st.fRank[f] + 1) {
                            BtcState ns = st; --ns.wLen; ns.fRank[f] = rk; ++ns.fCnt;
                            if (pushNext(ns, {SolverMove::Action::MoveCards, 40, static_cast<uint8_t>(st.wLen - 1), static_cast<uint8_t>(f)})) return result;
                            movedFnd = true; break;
                        }
                    }
                }
                if (movedFnd) continue;
                // 2. Move Waste top to an empty suit-matched grid cell
                if (st.wLen > 0) {
                    uint8_t cv = st.wst[st.wLen - 1]; uint8_t su = cv >> 4;
                    for (int i = 0; i < 32; ++i) {
                        if (st.grid[i] == 0 && static_cast<uint8_t>((i / 4) % 4) == su) {
                            BtcState ns = st; --ns.wLen; ns.grid[i] = cv;
                            if (pushNext(ns, {SolverMove::Action::MoveCards, 40, static_cast<uint8_t>(st.wLen - 1), static_cast<uint8_t>(8 + i)})) return result;
                            break;
                        }
                    }
                }
                // 3. Draw or redeal
                if (st.sLen > 0) {
                    BtcState ns = st; ns.wst[ns.wLen++] = ns.stk[--ns.sLen];
                    if (pushNext(ns, {SolverMove::Action::DrawStock, 41, 0, 40})) return result;
                } else if (st.wLen > 0 && st.redeals < 1) {
                    BtcState ns = st; ++ns.redeals;
                    while (ns.wLen > 0) ns.stk[ns.sLen++] = ns.wst[--ns.wLen];
                    if (pushNext(ns, {SolverMove::Action::DrawStock, 41, 0, 40})) return result;
                }
            }
            result.statesExplored = states;
            result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
            return result;
        }
    }

    // --- Knotty Nines (1d 9-pile Trusty Twelve: 0 Stock 43, 3..11 9 piles down any suit, empty auto-refills) ---
    if (initialBoard.activeGameDef().id == "knotty_nines") {
        handled = true;
        const auto& piles = initialBoard.piles();
        if (piles.size() >= 12) {
            uint8_t stkDeck[52]{};
            uint8_t stkInitLen = static_cast<uint8_t>(std::min<size_t>(piles[0].cards.size(), 52u));
            for (uint8_t i = 0; i < stkInitLen; ++i) stkDeck[i] = static_cast<uint8_t>(piles[0].cards[i].rank);
            struct Kn9State {
                uint8_t top[9]{};
                uint8_t len[9]{};
                uint8_t sLen{0};
            };
            Kn9State init{};
            init.sLen = stkInitLen;
            for (int p = 0; p < 9; ++p) {
                init.len[p] = static_cast<uint8_t>(piles[3 + p].cards.size());
                if (init.len[p] > 0) init.top[p] = static_cast<uint8_t>(piles[3 + p].cards.back().rank);
            }
            auto hashSt = [](const Kn9State& s) noexcept -> uint64_t {
                uint64_t h = fnvMix(kFnvOffsetBasis, s.sLen);
                for (int p = 0; p < 9; ++p) h = fnvMix(h, (uint64_t(s.len[p]) << 4) | s.top[p]);
                return h;
            };
            auto scoreSt = [](const Kn9State& s) noexcept -> int {
                int sc = (43 - static_cast<int>(s.sLen)) * 600;
                for (int p = 0; p < 9; ++p) if (s.len[p] > 0) sc += static_cast<int>(s.top[p]) * 18 + (s.len[p] == 1 ? 25 : 0);
                return sc;
            };
            struct Node { Kn9State st; uint32_t parent; SolverMove move; int score; };
            std::vector<Node> nodes; nodes.reserve(std::min<uint32_t>(maxStates, 65536u));
            nodes.push_back({init, UINT32_MAX, {}, scoreSt(init)});
            auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
            std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp); pq.push(0);
            FlatHashSet64 visited; visited.insert(hashSt(init));
            uint32_t states = 0;
            // Store full pile ranks? Note: when len[src] > 1, we need the underlying rank!
            // Actually, since every move places r onto r+1, the underlying card is ALWAYS r+1!!
            while (!pq.empty() && states < maxStates) {
                if ((states & 511u) == 0u && ((cancelSignal && cancelSignal->load(std::memory_order_relaxed)) || std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count() >= timeoutMs)) break;
                uint32_t cur = pq.top(); pq.pop(); ++states;
                const Kn9State st = nodes[cur].st;
                for (int a = 0; a < 9; ++a) if (st.len[a] > 0) {
                    for (int b = 0; b < 9; ++b) if (a != b && st.len[b] > 0 && st.top[b] == st.top[a] + 1) {
                        Kn9State ns = st;
                        ns.top[b] = ns.top[a];
                        ++ns.len[b];
                        --ns.len[a];
                        if (ns.len[a] > 0) {
                            ns.top[a] = static_cast<uint8_t>(ns.top[a] + 1);
                        } else if (ns.sLen > 0) {
                            ns.top[a] = stkDeck[--ns.sLen];
                            ns.len[a] = 1;
                        } else {
                            ns.top[a] = 0;
                        }
                        if (!visited.insert(hashSt(ns)).second) continue;
                        SolverMove mv{SolverMove::Action::MoveCards, static_cast<uint8_t>(3 + a), static_cast<uint8_t>(st.len[a] - 1), static_cast<uint8_t>(3 + b)};
                        uint32_t nid = static_cast<uint32_t>(nodes.size());
                        nodes.push_back({ns, cur, mv, scoreSt(ns)});
                        if (ns.sLen == 0) {
                            std::vector<SolverMove> path;
                            for (uint32_t u = nid; u != UINT32_MAX && nodes[u].parent != UINT32_MAX; u = nodes[u].parent) path.push_back(nodes[u].move);
                            std::reverse(path.begin(), path.end());
                            result.solved = true; result.moves = std::move(path); result.statesExplored = states;
                            result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                            return result;
                        }
                        pq.push(nid);
                    }
                }
            }
            result.statesExplored = states;
            result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
            return result;
        }
    }

    // --- Boudoir (2d: 0..3 A->K suit, 4..7 4 Queens, 8..11 4 Jacks, 12..15 10->A->K suit, 16 Waste, 17 Stock, 2 redeals) ---
    if (initialBoard.activeGameDef().id == "boudoir") {
        handled = true;
        const auto& piles = initialBoard.piles();
        if (piles.size() >= 18) {
            auto enc = [](const Card& c) noexcept -> uint8_t { return static_cast<uint8_t>((static_cast<uint8_t>(c.suit) << 4) | static_cast<uint8_t>(c.rank)); };
            struct BdrState {
                uint8_t r1Suit[4]{255, 255, 255, 255}, r1Len[4]{};
                uint8_t r3Mask{0};
                uint8_t r4Suit[4]{255, 255, 255, 255}, r4Len[4]{};
                uint8_t stk[100]{}, sLen{0};
                uint8_t wst[100]{}, wLen{0};
                uint8_t redeals{0}, fCnt{4};
            };
            BdrState init{};
            for (const auto& c : piles[16].cards) init.wst[init.wLen++] = enc(c);
            for (const auto& c : piles[17].cards) init.stk[init.sLen++] = enc(c);
            auto hashSt = [](const BdrState& s) noexcept -> uint64_t {
                uint64_t h = fnvMix(kFnvOffsetBasis, (uint64_t(s.fCnt) << 24) | (uint64_t(s.sLen) << 16) | (uint64_t(s.wLen) << 8) | s.redeals);
                for (int i = 0; i < 4; ++i) h = fnvMix(h, (uint64_t(s.r1Len[i]) << 12) | (uint64_t(s.r4Len[i]) << 4) | (s.r1Suit[i] & 3));
                h = fnvMix(h, s.r3Mask);
                return h;
            };
            auto scoreSt = [](const BdrState& s) noexcept -> int {
                return static_cast<int>(s.fCnt) * 400 + (2 - s.redeals) * 150 - static_cast<int>(s.sLen) * 2;
            };
            struct Node { BdrState st; uint32_t parent; SolverMove move; int score; };
            std::vector<Node> nodes; nodes.reserve(std::min<uint32_t>(maxStates, 32768u));
            nodes.push_back({init, UINT32_MAX, {}, scoreSt(init)});
            auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
            std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp); pq.push(0);
            FlatHashSet64 visited; visited.insert(hashSt(init));
            uint32_t states = 0;
            while (!pq.empty() && states < maxStates) {
                if ((states & 511u) == 0u && ((cancelSignal && cancelSignal->load(std::memory_order_relaxed)) || std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count() >= timeoutMs)) break;
                uint32_t cur = pq.top(); pq.pop(); ++states;
                const BdrState st = nodes[cur].st;
                auto pushNext = [&](const BdrState& ns, const SolverMove& mv) -> bool {
                    if (!visited.insert(hashSt(ns)).second) return false;
                    uint32_t nid = static_cast<uint32_t>(nodes.size()); nodes.push_back({ns, cur, mv, scoreSt(ns)});
                    if (ns.fCnt == 104) {
                        std::vector<SolverMove> path;
                        for (uint32_t u = nid; u != UINT32_MAX && nodes[u].parent != UINT32_MAX; u = nodes[u].parent) path.push_back(nodes[u].move);
                        std::reverse(path.begin(), path.end());
                        result.solved = true; result.moves = std::move(path); result.statesExplored = states;
                        result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                        return true;
                    }
                    pq.push(nid); return false;
                };
                if (st.wLen > 0) {
                    uint8_t cv = st.wst[st.wLen - 1]; uint8_t su = cv >> 4, rk = cv & 0xFu;
                    uint8_t wIdx = static_cast<uint8_t>(st.wLen - 1);
                    // Row 1 (0..3): A->K
                    bool triedEmptyR1 = false;
                    for (int i = 0; i < 4; ++i) {
                        if (st.r1Len[i] == 0) {
                            if (rk == 1 && !triedEmptyR1) {
                                triedEmptyR1 = true;
                                BdrState ns = st; --ns.wLen; ns.r1Suit[i] = su; ns.r1Len[i] = 1; ++ns.fCnt;
                                if (pushNext(ns, {SolverMove::Action::MoveCards, 16, wIdx, static_cast<uint8_t>(i)})) return result;
                            }
                        } else if (st.r1Suit[i] == su && rk == st.r1Len[i] + 1) {
                            BdrState ns = st; --ns.wLen; ++ns.r1Len[i]; ++ns.fCnt;
                            if (pushNext(ns, {SolverMove::Action::MoveCards, 16, wIdx, static_cast<uint8_t>(i)})) return result;
                            break;
                        }
                    }
                    // Row 3 (8..11): 4 Jacks
                    if (rk == 11 && !(st.r3Mask & (1u << su))) {
                        BdrState ns = st; --ns.wLen; ns.r3Mask |= static_cast<uint8_t>(1u << su); ++ns.fCnt;
                        if (pushNext(ns, {SolverMove::Action::MoveCards, 16, wIdx, static_cast<uint8_t>(8 + su)})) return result;
                    }
                    // Row 4 (12..15): 10->A->K (len 0 expects 10, len 1..9 expects 10-len, len 10 expects 13)
                    bool triedEmptyR4 = false;
                    for (int i = 0; i < 4; ++i) {
                        if (st.r4Len[i] == 0) {
                            if (rk == 10 && !triedEmptyR4) {
                                triedEmptyR4 = true;
                                BdrState ns = st; --ns.wLen; ns.r4Suit[i] = su; ns.r4Len[i] = 1; ++ns.fCnt;
                                if (pushNext(ns, {SolverMove::Action::MoveCards, 16, wIdx, static_cast<uint8_t>(12 + i)})) return result;
                            }
                        } else if (st.r4Suit[i] == su && st.r4Len[i] < 11) {
                            uint8_t need = (st.r4Len[i] == 10) ? 13u : static_cast<uint8_t>(10u - st.r4Len[i]);
                            if (rk == need) {
                                BdrState ns = st; --ns.wLen; ++ns.r4Len[i]; ++ns.fCnt;
                                if (pushNext(ns, {SolverMove::Action::MoveCards, 16, wIdx, static_cast<uint8_t>(12 + i)})) return result;
                                break;
                            }
                        }
                    }
                }
                if (st.sLen > 0) {
                    BdrState ns = st; ns.wst[ns.wLen++] = ns.stk[--ns.sLen];
                    if (pushNext(ns, {SolverMove::Action::DrawStock, 17, 0, 16})) return result;
                } else if (st.wLen > 0 && st.redeals < 2) {
                    BdrState ns = st; ++ns.redeals;
                    while (ns.wLen > 0) ns.stk[ns.sLen++] = ns.wst[--ns.wLen];
                    if (pushNext(ns, {SolverMove::Action::DrawStock, 17, 0, 16})) return result;
                }
            }
            result.statesExplored = states;
            result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
            return result;
        }
    }

    // --- Free Parking (Bidirectional 4x13 Montana: 1..52, 2..K in suit, left or right neighbor, pass-1 open solver) ---
    if (initialBoard.activeGameDef().id == "free_parking") {
        handled = true;
        const auto& piles = initialBoard.piles();
        if (piles.size() >= 54) {
            auto enc = [](const Card& c) noexcept -> uint8_t { return static_cast<uint8_t>((static_cast<uint8_t>(c.suit) << 4) | static_cast<uint8_t>(c.rank)); };
            struct FpState { uint8_t cell[52]{}; };
            FpState init{};
            for (int i = 0; i < 52; ++i) if (!piles[1 + i].cards.empty()) init.cell[i] = enc(piles[1 + i].cards[0]);
            auto lockedLen = [](const FpState& s, int row) noexcept -> int {
                int base = row * 13;
                uint8_t c0 = s.cell[base];
                if ((c0 & 0xFu) != 2u) return 0;
                uint8_t su = c0 >> 4; int len = 1;
                for (int c = 1; c < 12; ++c) {
                    uint8_t ci = s.cell[base + c];
                    if (ci == 0 || (ci >> 4) != su || (ci & 0xFu) != static_cast<uint8_t>(c + 2)) break;
                    ++len;
                }
                return len;
            };
            auto hashSt = [](const FpState& s) noexcept -> uint64_t {
                uint64_t h = kFnvOffsetBasis;
                for (int i = 0; i < 52; ++i) h = fnvMix(h, s.cell[i]);
                return h;
            };
            auto scoreSt = [&](const FpState& s) noexcept -> int {
                int sc = (lockedLen(s, 0) + lockedLen(s, 1) + lockedLen(s, 2) + lockedLen(s, 3)) * 320;
                for (int i = 0; i < 52; ++i) if (s.cell[i] == 0) {
                    int col = i % 13;
                    if (col == 0) sc += 55;
                    else if (s.cell[i - 1] != 0 && (s.cell[i - 1] & 0xFu) < 13u) sc += 35;
                    if (col < 12 && s.cell[i + 1] != 0 && (s.cell[i + 1] & 0xFu) > 2u) sc += 25;
                }
                return sc;
            };
            struct Node { FpState st; uint32_t parent; SolverMove move; int score; };
            std::vector<Node> nodes; nodes.reserve(std::min<uint32_t>(maxStates, 65536u));
            nodes.push_back({init, UINT32_MAX, {}, scoreSt(init)});
            auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
            std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp); pq.push(0);
            FlatHashSet64 visited; visited.insert(hashSt(init));
            uint32_t states = 0;
            while (!pq.empty() && states < maxStates) {
                if ((states & 511u) == 0u && ((cancelSignal && cancelSignal->load(std::memory_order_relaxed)) || std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count() >= timeoutMs)) break;
                uint32_t cur = pq.top(); pq.pop(); ++states;
                const FpState st = nodes[cur].st;
                auto pushNext = [&](const FpState& ns, const SolverMove& mv) -> bool {
                    if (!visited.insert(hashSt(ns)).second) return false;
                    uint32_t nid = static_cast<uint32_t>(nodes.size()); nodes.push_back({ns, cur, mv, scoreSt(ns)});
                    if (lockedLen(ns, 0) + lockedLen(ns, 1) + lockedLen(ns, 2) + lockedLen(ns, 3) == 48) {
                        std::vector<SolverMove> path;
                        for (uint32_t u = nid; u != UINT32_MAX && nodes[u].parent != UINT32_MAX; u = nodes[u].parent) path.push_back(nodes[u].move);
                        std::reverse(path.begin(), path.end());
                        result.solved = true; result.moves = std::move(path); result.statesExplored = states;
                        result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                        return true;
                    }
                    pq.push(nid); return false;
                };
                for (int g = 0; g < 52; ++g) if (st.cell[g] == 0) {
                    int col = g % 13;
                    if (col == 0) {
                        for (int s = 0; s < 52; ++s) if ((st.cell[s] & 0xFu) == 2u && (s % 13) != 0) {
                            FpState ns = st; ns.cell[g] = ns.cell[s]; ns.cell[s] = 0;
                            if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(1 + s), 0, static_cast<uint8_t>(1 + g)})) return result;
                        }
                    } else {
                        uint8_t lv = st.cell[g - 1];
                        if (lv != 0 && (lv & 0xFu) < 13u) {
                            uint8_t want = static_cast<uint8_t>((lv & 0xF0u) | ((lv & 0xFu) + 1u));
                            for (int s = 0; s < 52; ++s) if (st.cell[s] == want) {
                                FpState ns = st; ns.cell[g] = want; ns.cell[s] = 0;
                                if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(1 + s), 0, static_cast<uint8_t>(1 + g)})) return result;
                                break;
                            }
                        }
                    }
                    if (col < 12) {
                        uint8_t rv = st.cell[g + 1];
                        if (rv != 0 && (rv & 0xFu) > 2u) {
                            uint8_t want = static_cast<uint8_t>((rv & 0xF0u) | ((rv & 0xFu) - 1u));
                            for (int s = 0; s < 52; ++s) if (st.cell[s] == want && (s % 13) >= lockedLen(st, s / 13)) {
                                FpState ns = st; ns.cell[g] = want; ns.cell[s] = 0;
                                if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(1 + s), 0, static_cast<uint8_t>(1 + g)})) return result;
                                break;
                            }
                        }
                    }
                }
            }
            result.statesExplored = states;
            result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
            return result;
        }
    }

    // --- Spaces and Aces (4x14 open 0-redeal Montana 0..55 with Aces in play, A..K in suit) ---
    if (initialBoard.activeGameDef().id == "spaces_and_aces") {
        handled = true;
        const auto& piles = initialBoard.piles();
        if (piles.size() >= 56) {
            auto enc = [](const Card& c) noexcept -> uint8_t { return static_cast<uint8_t>((static_cast<uint8_t>(c.suit) << 4) | static_cast<uint8_t>(c.rank)); };
            struct SaaState { uint8_t cell[56]{}; };
            SaaState init{};
            for (int i = 0; i < 56; ++i) if (!piles[i].cards.empty()) init.cell[i] = enc(piles[i].cards[0]);
            auto lockedLen = [](const SaaState& s, int row) noexcept -> int {
                int base = row * 14;
                uint8_t c0 = s.cell[base];
                if ((c0 & 0xFu) != 1u) return 0;
                uint8_t su = c0 >> 4; int len = 1;
                for (int c = 1; c < 13; ++c) {
                    uint8_t ci = s.cell[base + c];
                    if (ci == 0 || (ci >> 4) != su || (ci & 0xFu) != static_cast<uint8_t>(c + 1)) break;
                    ++len;
                }
                return len;
            };
            auto hashSt = [](const SaaState& s) noexcept -> uint64_t {
                uint64_t h = kFnvOffsetBasis;
                for (int i = 0; i < 56; ++i) h = fnvMix(h, s.cell[i]);
                return h;
            };
            auto scoreSt = [&](const SaaState& s) noexcept -> int {
                int sc = (lockedLen(s, 0) + lockedLen(s, 1) + lockedLen(s, 2) + lockedLen(s, 3)) * 320;
                for (int i = 0; i < 56; ++i) if (s.cell[i] == 0) {
                    int col = i % 14;
                    if (col == 0) sc += 55;
                    else if (s.cell[i - 1] != 0 && (s.cell[i - 1] & 0xFu) < 13u) sc += 40;
                }
                return sc;
            };
            struct Node { SaaState st; uint32_t parent; SolverMove move; int score; };
            std::vector<Node> nodes; nodes.reserve(std::min<uint32_t>(maxStates, 65536u));
            nodes.push_back({init, UINT32_MAX, {}, scoreSt(init)});
            auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
            std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp); pq.push(0);
            FlatHashSet64 visited; visited.insert(hashSt(init));
            uint32_t states = 0;
            while (!pq.empty() && states < maxStates) {
                if ((states & 511u) == 0u && ((cancelSignal && cancelSignal->load(std::memory_order_relaxed)) || std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count() >= timeoutMs)) break;
                uint32_t cur = pq.top(); pq.pop(); ++states;
                const SaaState st = nodes[cur].st;
                auto pushNext = [&](const SaaState& ns, const SolverMove& mv) -> bool {
                    if (!visited.insert(hashSt(ns)).second) return false;
                    uint32_t nid = static_cast<uint32_t>(nodes.size()); nodes.push_back({ns, cur, mv, scoreSt(ns)});
                    if (lockedLen(ns, 0) + lockedLen(ns, 1) + lockedLen(ns, 2) + lockedLen(ns, 3) == 52) {
                        std::vector<SolverMove> path;
                        for (uint32_t u = nid; u != UINT32_MAX && nodes[u].parent != UINT32_MAX; u = nodes[u].parent) path.push_back(nodes[u].move);
                        std::reverse(path.begin(), path.end());
                        result.solved = true; result.moves = std::move(path); result.statesExplored = states;
                        result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                        return true;
                    }
                    pq.push(nid); return false;
                };
                for (int g = 0; g < 56; ++g) if (st.cell[g] == 0) {
                    int col = g % 14;
                    if (col == 0) {
                        for (int s = 0; s < 56; ++s) if ((st.cell[s] & 0xFu) == 1u && (s % 14) != 0) {
                            SaaState ns = st; ns.cell[g] = ns.cell[s]; ns.cell[s] = 0;
                            if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(s), 0, static_cast<uint8_t>(g)})) return result;
                        }
                    } else {
                        uint8_t lv = st.cell[g - 1];
                        if (lv == 0 || (lv & 0xFu) >= 13u) continue;
                        uint8_t want = static_cast<uint8_t>((lv & 0xF0u) | ((lv & 0xFu) + 1u));
                        for (int s = 0; s < 56; ++s) if (st.cell[s] == want) {
                            SaaState ns = st; ns.cell[g] = want; ns.cell[s] = 0;
                            if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(s), 0, static_cast<uint8_t>(g)})) return result;
                            break;
                        }
                    }
                }
            }
            result.statesExplored = states;
            result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
            return result;
        }
    }

    // --- House of Commons (Stripped 40-card Montana: 4x10 grid 1..40, 2..10 in suit, pass-1 open solver) ---
    if (initialBoard.activeGameDef().id == "house_of_commons") {
        handled = true;
        const auto& piles = initialBoard.piles();
        if (piles.size() >= 42) {
            auto enc = [](const Card& c) noexcept -> uint8_t { return static_cast<uint8_t>((static_cast<uint8_t>(c.suit) << 4) | static_cast<uint8_t>(c.rank)); };
            struct HocState { uint8_t cell[40]{}; };
            HocState init{};
            for (int i = 0; i < 40; ++i) if (!piles[1 + i].cards.empty()) init.cell[i] = enc(piles[1 + i].cards[0]);
            auto lockedLen = [](const HocState& s, int row) noexcept -> int {
                int base = row * 10;
                uint8_t c0 = s.cell[base];
                if ((c0 & 0xFu) != 2u) return 0;
                uint8_t su = c0 >> 4; int len = 1;
                for (int c = 1; c < 9; ++c) {
                    uint8_t ci = s.cell[base + c];
                    if (ci == 0 || (ci >> 4) != su || (ci & 0xFu) != static_cast<uint8_t>(c + 2)) break;
                    ++len;
                }
                return len;
            };
            auto hashSt = [](const HocState& s) noexcept -> uint64_t {
                uint64_t h = kFnvOffsetBasis;
                for (int i = 0; i < 40; ++i) h = fnvMix(h, s.cell[i]);
                return h;
            };
            auto scoreSt = [&](const HocState& s) noexcept -> int {
                int sc = (lockedLen(s, 0) + lockedLen(s, 1) + lockedLen(s, 2) + lockedLen(s, 3)) * 300;
                for (int i = 0; i < 40; ++i) if (s.cell[i] == 0) {
                    int col = i % 10;
                    if (col == 0) sc += 50;
                    else if (s.cell[i - 1] != 0 && (s.cell[i - 1] & 0xFu) < 10u) sc += 40;
                }
                return sc;
            };
            struct Node { HocState st; uint32_t parent; SolverMove move; int score; };
            std::vector<Node> nodes; nodes.reserve(std::min<uint32_t>(maxStates, 65536u));
            nodes.push_back({init, UINT32_MAX, {}, scoreSt(init)});
            auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
            std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp); pq.push(0);
            FlatHashSet64 visited; visited.insert(hashSt(init));
            uint32_t states = 0;
            while (!pq.empty() && states < maxStates) {
                if ((states & 511u) == 0u && ((cancelSignal && cancelSignal->load(std::memory_order_relaxed)) || std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count() >= timeoutMs)) break;
                uint32_t cur = pq.top(); pq.pop(); ++states;
                const HocState st = nodes[cur].st;
                auto pushNext = [&](const HocState& ns, const SolverMove& mv) -> bool {
                    if (!visited.insert(hashSt(ns)).second) return false;
                    uint32_t nid = static_cast<uint32_t>(nodes.size()); nodes.push_back({ns, cur, mv, scoreSt(ns)});
                    if (lockedLen(ns, 0) + lockedLen(ns, 1) + lockedLen(ns, 2) + lockedLen(ns, 3) == 36) {
                        std::vector<SolverMove> path;
                        for (uint32_t u = nid; u != UINT32_MAX && nodes[u].parent != UINT32_MAX; u = nodes[u].parent) path.push_back(nodes[u].move);
                        std::reverse(path.begin(), path.end());
                        result.solved = true; result.moves = std::move(path); result.statesExplored = states;
                        result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                        return true;
                    }
                    pq.push(nid); return false;
                };
                for (int g = 0; g < 40; ++g) if (st.cell[g] == 0) {
                    int col = g % 10;
                    if (col == 0) {
                        for (int s = 0; s < 40; ++s) if ((st.cell[s] & 0xFu) == 2u && (s % 10) != 0) {
                            HocState ns = st; ns.cell[g] = ns.cell[s]; ns.cell[s] = 0;
                            if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(1 + s), 0, static_cast<uint8_t>(1 + g)})) return result;
                        }
                    } else {
                        uint8_t lv = st.cell[g - 1];
                        if (lv == 0 || (lv & 0xFu) >= 10u) continue;
                        uint8_t want = static_cast<uint8_t>((lv & 0xF0u) | ((lv & 0xFu) + 1u));
                        for (int s = 0; s < 40; ++s) if (st.cell[s] == want) {
                            HocState ns = st; ns.cell[g] = want; ns.cell[s] = 0;
                            if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(1 + s), 0, static_cast<uint8_t>(1 + g)})) return result;
                            break;
                        }
                    }
                }
            }
            result.statesExplored = states;
            result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
            return result;
        }
    }

    // --- S Patience (2d: 2..14 13 pre-seeded wrapping suitless Fnds max 8, 15..16 2 waste piles, Draw 1, 0 redeals) ---
    if (initialBoard.activeGameDef().id == "s_patience") {
        handled = true;
        const auto& piles = initialBoard.piles();
        if (piles.size() >= 17) {
            struct Sp2State {
                uint8_t fTop[13]{}, fLen[13]{}, fCnt = 0;
                uint8_t w[2][64]{}, wLen[2]{};
                uint8_t draw = 0, stk[96]{}, sLen = 0;
            };
            Sp2State init{};
            for (const auto& c : piles[0].cards) init.stk[init.sLen++] = static_cast<uint8_t>(c.rank);
            if (!piles[1].cards.empty()) init.draw = static_cast<uint8_t>(piles[1].cards.back().rank);
            for (int f = 0; f < 13; ++f) { init.fLen[f] = static_cast<uint8_t>(piles[2 + f].cards.size()); init.fCnt += init.fLen[f]; if (init.fLen[f]) init.fTop[f] = static_cast<uint8_t>(piles[2 + f].cards.back().rank); }
            for (int k = 0; k < 2; ++k) for (const auto& c : piles[15 + k].cards) init.w[k][init.wLen[k]++] = static_cast<uint8_t>(c.rank);
            auto fndTarget = [](const Sp2State& s, uint8_t r) noexcept -> int {
                for (int f = 0; f < 13; ++f) if (s.fLen[f] > 0 && s.fLen[f] < 8 && r == static_cast<uint8_t>((s.fTop[f] % 13u) + 1u)) return f;
                return -1;
            };
            auto hashSt = [](const Sp2State& s) noexcept -> uint64_t {
                uint64_t h = kFnvOffsetBasis;
                h = fnvMix(h, (uint64_t(s.fCnt) << 20) | (uint64_t(s.draw) << 16) | (uint64_t(s.sLen) << 8) | (s.wLen[0] << 4) ^ s.wLen[1]);
                for (int f = 0; f < 13; ++f) h = fnvMix(h, (uint64_t(s.fLen[f]) << 4) | s.fTop[f]);
                for (int k = 0; k < 2; ++k) { h = fnvMix(h, 0xFF00ULL | s.wLen[k]); for (int i = 0; i < s.wLen[k]; ++i) h = fnvMix(h, s.w[k][i]); }
                return h;
            };
            auto scoreSt = [](const Sp2State& s) noexcept -> int {
                return static_cast<int>(s.fCnt) * 700 - static_cast<int>(s.wLen[0] + s.wLen[1]) * 30 - static_cast<int>(s.sLen) * 5;
            };
            struct Node { Sp2State st; uint32_t parent; SolverMove move; int score; };
            std::vector<Node> nodes; nodes.reserve(std::min<uint32_t>(maxStates, 65536u));
            nodes.push_back({init, UINT32_MAX, {}, scoreSt(init)});
            auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
            std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp); pq.push(0);
            FlatHashSet64 visited; visited.insert(hashSt(init));
            uint32_t states = 0;
            while (!pq.empty() && states < maxStates) {
                if ((states & 511u) == 0u && ((cancelSignal && cancelSignal->load(std::memory_order_relaxed)) || std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count() >= timeoutMs)) break;
                uint32_t cur = pq.top(); pq.pop(); ++states;
                const Sp2State st = nodes[cur].st;
                auto pushNext = [&](const Sp2State& ns, const SolverMove& mv) -> bool {
                    if (!visited.insert(hashSt(ns)).second) return false;
                    uint32_t nid = static_cast<uint32_t>(nodes.size()); nodes.push_back({ns, cur, mv, scoreSt(ns)});
                    if (ns.fCnt >= 104u) {
                        std::vector<SolverMove> path;
                        for (uint32_t u = nid; u != UINT32_MAX && nodes[u].parent != UINT32_MAX; u = nodes[u].parent) path.push_back(nodes[u].move);
                        std::reverse(path.begin(), path.end());
                        result.solved = true; result.moves = std::move(path); result.statesExplored = states;
                        result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                        return true;
                    }
                    pq.push(nid); return false;
                };
                bool dom = false;
                for (int k = 0; k < 2 && !dom; ++k) if (st.wLen[k] > 0) {
                    int ft = fndTarget(st, st.w[k][st.wLen[k] - 1]);
                    if (ft >= 0) { Sp2State ns = st; uint8_t fi = static_cast<uint8_t>(ns.wLen[k] - 1); ns.fTop[ft] = ns.w[k][--ns.wLen[k]]; ++ns.fLen[ft]; ++ns.fCnt; if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(15 + k), fi, static_cast<uint8_t>(2 + ft)})) return result; dom = true; }
                }
                if (!dom && st.draw != 0) {
                    int ft = fndTarget(st, st.draw);
                    if (ft >= 0) { Sp2State ns = st; ns.fTop[ft] = ns.draw; ns.draw = 0; ++ns.fLen[ft]; ++ns.fCnt; if (pushNext(ns, {SolverMove::Action::MoveCards, 1, 0, static_cast<uint8_t>(2 + ft)})) return result; dom = true; }
                }
                if (dom) continue;
                if (st.draw != 0) {
                    for (int k = 0; k < 2; ++k) if (st.wLen[k] < 64) {
                        if (k == 1 && st.wLen[0] == 0 && st.wLen[1] == 0) continue;
                        Sp2State ns = st; ns.w[k][ns.wLen[k]++] = ns.draw; ns.draw = 0;
                        if (pushNext(ns, {SolverMove::Action::MoveCards, 1, 0, static_cast<uint8_t>(15 + k)})) return result;
                    }
                } else if (st.sLen > 0) {
                    Sp2State ns = st; ns.draw = ns.stk[--ns.sLen];
                    if (pushNext(ns, {SolverMove::Action::DrawStock, 0, 0, 1})) return result;
                }
            }
            result.statesExplored = states;
            result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
            return result;
        }
    }

    // --- Idle Aces (2d: 2..5 K-down suit, 6..9 2-up suit, 10..13 Ace slots, Draw 1, 2 redeals) ---
    if (initialBoard.activeGameDef().id == "idle_aces") {
        handled = true;
        const auto& piles = initialBoard.piles();
        if (piles.size() >= 14) {
            auto enc = [](const Card& c) noexcept -> uint8_t { return static_cast<uint8_t>((static_cast<uint8_t>(c.suit) << 4) | static_cast<uint8_t>(c.rank)); };
            struct IaState {
                uint8_t kd[4]{}, tu[4]{}, ac[4]{}, fCnt = 0;
                uint8_t w[100]{}, wLen = 0, stk[100]{}, sLen = 0, red = 0;
            };
            IaState init{};
            for (const auto& c : piles[0].cards) init.stk[init.sLen++] = enc(c);
            for (const auto& c : piles[1].cards) init.w[init.wLen++] = enc(c);
            for (int s = 0; s < 4; ++s) {
                init.kd[s] = static_cast<uint8_t>(piles[2 + s].cards.size()); init.fCnt += init.kd[s];
                init.tu[s] = static_cast<uint8_t>(piles[6 + s].cards.size()); init.fCnt += init.tu[s];
                init.ac[s] = static_cast<uint8_t>(piles[10 + s].cards.size()); init.fCnt += init.ac[s];
            }
            auto hashSt = [](const IaState& s) noexcept -> uint64_t {
                uint64_t h = kFnvOffsetBasis;
                h = fnvMix(h, (uint64_t(s.fCnt) << 18) | (uint64_t(s.red) << 16) | (uint64_t(s.sLen) << 8) | s.wLen);
                for (int i = 0; i < 4; ++i) h = fnvMix(h, (uint64_t(s.kd[i]) << 8) | (uint64_t(s.tu[i]) << 4) | s.ac[i]);
                return h;
            };
            struct Node { IaState st; uint32_t parent; SolverMove move; int score; };
            std::vector<Node> nodes; nodes.reserve(std::min<uint32_t>(maxStates, 32768u));
            nodes.push_back({init, UINT32_MAX, {}, init.fCnt * 500});
            auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
            std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp); pq.push(0);
            FlatHashSet64 visited; visited.insert(hashSt(init));
            uint32_t states = 0;
            while (!pq.empty() && states < maxStates) {
                if ((states & 511u) == 0u && ((cancelSignal && cancelSignal->load(std::memory_order_relaxed)) || std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count() >= timeoutMs)) break;
                uint32_t cur = pq.top(); pq.pop(); ++states;
                const IaState st = nodes[cur].st;
                auto pushNext = [&](const IaState& ns, const SolverMove& mv) -> bool {
                    if (!visited.insert(hashSt(ns)).second) return false;
                    uint32_t nid = static_cast<uint32_t>(nodes.size()); nodes.push_back({ns, cur, mv, ns.fCnt * 500 - ns.red * 20 - ns.wLen});
                    if (ns.fCnt >= 104u) {
                        std::vector<SolverMove> path;
                        for (uint32_t u = nid; u != UINT32_MAX && nodes[u].parent != UINT32_MAX; u = nodes[u].parent) path.push_back(nodes[u].move);
                        std::reverse(path.begin(), path.end());
                        result.solved = true; result.moves = std::move(path); result.statesExplored = states;
                        result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                        return true;
                    }
                    pq.push(nid); return false;
                };
                if (st.wLen > 0) {
                    uint8_t ci = st.w[st.wLen - 1]; uint8_t su = ci >> 4, r = ci & 0xFu; uint8_t fi = static_cast<uint8_t>(st.wLen - 1);
                    if (st.kd[su] < 13 && r == static_cast<uint8_t>(13 - st.kd[su])) {
                        IaState ns = st; --ns.wLen; ++ns.kd[su]; ++ns.fCnt;
                        if (pushNext(ns, {SolverMove::Action::MoveCards, 1, fi, static_cast<uint8_t>(2 + su)})) return result;
                    }
                    if (st.tu[su] < 12 && r == static_cast<uint8_t>(2 + st.tu[su])) {
                        IaState ns = st; --ns.wLen; ++ns.tu[su]; ++ns.fCnt;
                        if (pushNext(ns, {SolverMove::Action::MoveCards, 1, fi, static_cast<uint8_t>(6 + su)})) return result;
                    }
                    if (r == 1) {
                        for (int a = 0; a < 4; ++a) if (st.ac[a] == 0) {
                            IaState ns = st; --ns.wLen; ns.ac[a] = 1; ++ns.fCnt;
                            if (pushNext(ns, {SolverMove::Action::MoveCards, 1, fi, static_cast<uint8_t>(10 + a)})) return result;
                            break;
                        }
                    }
                }
                if (st.sLen > 0) {
                    IaState ns = st; ns.w[ns.wLen++] = ns.stk[--ns.sLen];
                    if (pushNext(ns, {SolverMove::Action::DrawStock, 0, 0, 1})) return result;
                } else if (st.wLen > 0 && st.red < 2) {
                    IaState ns = st; while (ns.wLen > 0) ns.stk[ns.sLen++] = ns.w[--ns.wLen]; ++ns.red;
                    if (pushNext(ns, {SolverMove::Action::DrawStock, 0, 0, 1})) return result;
                }
            }
            result.statesExplored = states;
            result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
            return result;
        }
    }

    // --- Cone (2d Gypsy cousin: 2..9 Fnd up suit, 10..16 7 Tab alt-color runs, 17..20 4 final-deal reserves) ---
    if (initialBoard.activeGameDef().id == "cone") {
        handled = true;
        const auto& piles = initialBoard.piles();
        if (piles.size() >= 21) {
            auto enc = [](const Card& c) noexcept -> uint8_t { return static_cast<uint8_t>((static_cast<uint8_t>(c.suit) << 4) | static_cast<uint8_t>(c.rank)); };
            auto isRed = [](uint8_t b) noexcept -> bool { uint8_t s = b >> 4; return s == 1 || s == 2; };
            struct ConeState {
                uint8_t fTop[8]{}, fLen[8]{}, fCnt = 0;
                uint8_t tab[7][28]{}, tLen[7]{};
                uint8_t res[4]{};
                uint8_t stk[92]{}, sLen = 0;
            };
            ConeState init{};
            for (const auto& c : piles[0].cards) init.stk[init.sLen++] = enc(c);
            for (int f = 0; f < 8; ++f) { init.fLen[f] = static_cast<uint8_t>(piles[2 + f].cards.size()); init.fCnt += init.fLen[f]; if (init.fLen[f]) init.fTop[f] = enc(piles[2 + f].cards.back()); }
            for (int t = 0; t < 7; ++t) for (const auto& c : piles[10 + t].cards) init.tab[t][init.tLen[t]++] = enc(c);
            for (int r = 0; r < 4; ++r) if (!piles[17 + r].cards.empty()) init.res[r] = enc(piles[17 + r].cards.back());
            auto fndTarget = [](const ConeState& s, uint8_t card) noexcept -> int {
                uint8_t su = card >> 4, r = card & 0xFu;
                for (int f = 0; f < 8; ++f) {
                    if (s.fLen[f] == 0) { if (r == 1u) return f; }
                    else if (s.fLen[f] < 13u && (s.fTop[f] >> 4) == su && r == (s.fTop[f] & 0xFu) + 1u) return f;
                }
                return -1;
            };
            auto hashSt = [](const ConeState& s) noexcept -> uint64_t {
                uint64_t h = kFnvOffsetBasis;
                h = fnvMix(h, (uint64_t(s.fCnt) << 8) | s.sLen);
                for (int r = 0; r < 4; ++r) h = fnvMix(h, s.res[r]);
                for (int t = 0; t < 7; ++t) { h = fnvMix(h, 0xFF00ULL | s.tLen[t]); for (int i = 0; i < s.tLen[t]; ++i) h = fnvMix(h, s.tab[t][i]); }
                return h;
            };
            auto scoreSt = [&](const ConeState& s) noexcept -> int {
                int sc = static_cast<int>(s.fCnt) * 700 - static_cast<int>(s.sLen) * 5;
                for (int t = 0; t < 7; ++t) {
                    if (s.tLen[t] == 0) sc += 100;
                    else for (int i = 0; i + 1 < s.tLen[t]; ++i) if (isRed(s.tab[t][i]) != isRed(s.tab[t][i + 1]) && (s.tab[t][i] & 0xFu) == (s.tab[t][i + 1] & 0xFu) + 1u) sc += 45;
                }
                return sc;
            };
            struct Node { ConeState st; uint32_t parent; SolverMove move; int score; };
            std::vector<Node> nodes; nodes.reserve(std::min<uint32_t>(maxStates, 65536u));
            nodes.push_back({init, UINT32_MAX, {}, scoreSt(init)});
            auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
            std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp); pq.push(0);
            FlatHashSet64 visited; visited.insert(hashSt(init));
            uint32_t states = 0;
            while (!pq.empty() && states < maxStates) {
                if ((states & 511u) == 0u && ((cancelSignal && cancelSignal->load(std::memory_order_relaxed)) || std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count() >= timeoutMs)) break;
                uint32_t cur = pq.top(); pq.pop(); ++states;
                const ConeState st = nodes[cur].st;
                auto pushNext = [&](const ConeState& ns, const SolverMove& mv) -> bool {
                    if (!visited.insert(hashSt(ns)).second) return false;
                    uint32_t nid = static_cast<uint32_t>(nodes.size()); nodes.push_back({ns, cur, mv, scoreSt(ns)});
                    if (ns.fCnt >= 104u) {
                        std::vector<SolverMove> path;
                        for (uint32_t u = nid; u != UINT32_MAX && nodes[u].parent != UINT32_MAX; u = nodes[u].parent) path.push_back(nodes[u].move);
                        std::reverse(path.begin(), path.end());
                        result.solved = true; result.moves = std::move(path); result.statesExplored = states;
                        result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                        return true;
                    }
                    pq.push(nid); return false;
                };
                bool dom = false;
                for (int t = 0; t < 7 && !dom; ++t) if (st.tLen[t] > 0) {
                    int ft = fndTarget(st, st.tab[t][st.tLen[t] - 1]);
                    if (ft >= 0) { ConeState ns = st; uint8_t fi = static_cast<uint8_t>(ns.tLen[t] - 1); ns.fTop[ft] = ns.tab[t][--ns.tLen[t]]; ++ns.fLen[ft]; ++ns.fCnt; if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(10 + t), fi, static_cast<uint8_t>(2 + ft)})) return result; dom = true; }
                }
                for (int r = 0; r < 4 && !dom; ++r) if (st.res[r] != 0) {
                    int ft = fndTarget(st, st.res[r]);
                    if (ft >= 0) { ConeState ns = st; ns.fTop[ft] = ns.res[r]; ns.res[r] = 0; ++ns.fLen[ft]; ++ns.fCnt; if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(17 + r), 0, static_cast<uint8_t>(2 + ft)})) return result; dom = true; }
                }
                if (dom) continue;
                for (int r = 0; r < 4; ++r) if (st.res[r] != 0) {
                    uint8_t ci = st.res[r]; bool se = false;
                    for (int t = 0; t < 7; ++t) if (st.tLen[t] < 28) {
                        if (st.tLen[t] == 0) { if (se) continue; se = true; }
                        else { uint8_t top = st.tab[t][st.tLen[t] - 1]; if (isRed(top) == isRed(ci) || (top & 0xFu) != (ci & 0xFu) + 1u) continue; }
                        ConeState ns = st; ns.tab[t][ns.tLen[t]++] = ci; ns.res[r] = 0;
                        if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(17 + r), 0, static_cast<uint8_t>(10 + t)})) return result;
                    }
                }
                for (int i = 0; i < 7; ++i) if (st.tLen[i] > 0) {
                    int rs = st.tLen[i] - 1;
                    while (rs > 0 && isRed(st.tab[i][rs - 1]) != isRed(st.tab[i][rs]) && (st.tab[i][rs - 1] & 0xFu) == (st.tab[i][rs] & 0xFu) + 1u) --rs;
                    uint8_t lead = st.tab[i][rs]; int len = st.tLen[i] - rs; bool se = false;
                    for (int j = 0; j < 7; ++j) if (i != j && st.tLen[j] + len <= 28) {
                        if (st.tLen[j] == 0) { if (se || rs == 0) continue; se = true; }
                        else { uint8_t top = st.tab[j][st.tLen[j] - 1]; if (isRed(top) == isRed(lead) || (top & 0xFu) != (lead & 0xFu) + 1u) continue; }
                        ConeState ns = st; for (int k = 0; k < len; ++k) ns.tab[j][ns.tLen[j]++] = st.tab[i][rs + k];
                        ns.tLen[i] = static_cast<uint8_t>(rs);
                        if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(10 + i), static_cast<uint8_t>(rs), static_cast<uint8_t>(10 + j)})) return result;
                    }
                }
                if (st.sLen == 4) {
                    ConeState ns = st; for (int r = 0; r < 4 && ns.sLen > 0; ++r) ns.res[r] = ns.stk[--ns.sLen];
                    if (pushNext(ns, {SolverMove::Action::DrawStock, 0, 0, 17})) return result;
                } else if (st.sLen > 0) {
                    bool anyEmpty = false; for (int t = 0; t < 7; ++t) if (st.tLen[t] == 0) { anyEmpty = true; break; }
                    if (!anyEmpty) {
                        ConeState ns = st; for (int t = 0; t < 7 && ns.sLen > 0; ++t) if (ns.tLen[t] < 28) ns.tab[t][ns.tLen[t]++] = ns.stk[--ns.sLen];
                        if (pushNext(ns, {SolverMove::Action::DrawStock, 0, 0, 10})) return result;
                    }
                }
            }
            result.statesExplored = states;
            result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
            return result;
        }
    }

    // --- Adela (2d: 2..9 J->A suit, 10..17 Q->K suit unlocked by J, 18..26 9 Tab up suit single auto-refill, row deal 9) ---
    if (initialBoard.activeGameDef().id == "adela") {
        handled = true;
        const auto& piles = initialBoard.piles();
        if (piles.size() >= 27) {
            auto enc = [](const Card& c) noexcept -> uint8_t { return static_cast<uint8_t>((static_cast<uint8_t>(c.suit) << 4) | static_cast<uint8_t>(c.rank)); };
            struct AdlState {
                uint8_t jTop[8]{}, jLen[8]{}, qkLen[8]{}, fCnt = 0;
                uint8_t tab[9][24]{}, tLen[9]{};
                uint8_t stk[96]{}, sLen = 0;
            };
            AdlState init{};
            for (const auto& c : piles[0].cards) init.stk[init.sLen++] = enc(c);
            for (int f = 0; f < 8; ++f) {
                init.jLen[f] = static_cast<uint8_t>(piles[2 + f].cards.size()); init.fCnt += init.jLen[f];
                if (init.jLen[f]) init.jTop[f] = enc(piles[2 + f].cards.back());
                init.qkLen[f] = static_cast<uint8_t>(piles[10 + f].cards.size()); init.fCnt += init.qkLen[f];
            }
            for (int t = 0; t < 9; ++t) for (const auto& c : piles[18 + t].cards) init.tab[t][init.tLen[t]++] = enc(c);
            auto refill = [](AdlState& s) noexcept {
                for (int t = 0; t < 9 && s.sLen > 0; ++t) if (s.tLen[t] == 0) s.tab[t][s.tLen[t]++] = s.stk[--s.sLen];
            };
            auto fndTarget = [](const AdlState& s, uint8_t card) noexcept -> int {
                uint8_t su = card >> 4, r = card & 0xFu;
                if (r <= 11u) {
                    for (int f = 0; f < 8; ++f) {
                        if (s.jLen[f] == 0) { if (r == 11u) return 2 + f; }
                        else if ((s.jTop[f] >> 4) == su && r + 1u == (s.jTop[f] & 0xFu)) return 2 + f;
                    }
                } else {
                    for (int f = 0; f < 8; ++f) {
                        if (s.jLen[f] > 0 && (s.jTop[f] >> 4) == su) {
                            if (r == 12u && s.qkLen[f] == 0) return 10 + f;
                            if (r == 13u && s.qkLen[f] == 1) return 10 + f;
                        }
                    }
                }
                return -1;
            };
            auto hashSt = [](const AdlState& s) noexcept -> uint64_t {
                uint64_t h = kFnvOffsetBasis;
                h = fnvMix(h, (uint64_t(s.fCnt) << 8) | s.sLen);
                for (int t = 0; t < 9; ++t) { h = fnvMix(h, 0xFF00ULL | s.tLen[t]); for (int i = 0; i < s.tLen[t]; ++i) h = fnvMix(h, s.tab[t][i]); }
                return h;
            };
            auto scoreSt = [](const AdlState& s) noexcept -> int {
                int sc = static_cast<int>(s.fCnt) * 700 - static_cast<int>(s.sLen) * 5;
                for (int t = 0; t < 9; ++t) {
                    if (s.tLen[t] == 0) sc += 80;
                    else for (int i = 0; i + 1 < s.tLen[t]; ++i) if ((s.tab[t][i] >> 4) == (s.tab[t][i + 1] >> 4) && ((s.tab[t][i] & 0xFu) + 1u) == (s.tab[t][i + 1] & 0xFu)) sc += 40;
                }
                return sc;
            };
            struct Node { AdlState st; uint32_t parent; SolverMove move; int score; };
            std::vector<Node> nodes; nodes.reserve(std::min<uint32_t>(maxStates, 65536u));
            nodes.push_back({init, UINT32_MAX, {}, scoreSt(init)});
            auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
            std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp); pq.push(0);
            FlatHashSet64 visited; visited.insert(hashSt(init));
            uint32_t states = 0;
            while (!pq.empty() && states < maxStates) {
                if ((states & 511u) == 0u && ((cancelSignal && cancelSignal->load(std::memory_order_relaxed)) || std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count() >= timeoutMs)) break;
                uint32_t cur = pq.top(); pq.pop(); ++states;
                const AdlState st = nodes[cur].st;
                auto pushNext = [&](const AdlState& ns, const SolverMove& mv) -> bool {
                    if (!visited.insert(hashSt(ns)).second) return false;
                    uint32_t nid = static_cast<uint32_t>(nodes.size()); nodes.push_back({ns, cur, mv, scoreSt(ns)});
                    if (ns.fCnt >= 104u) {
                        std::vector<SolverMove> path;
                        for (uint32_t u = nid; u != UINT32_MAX && nodes[u].parent != UINT32_MAX; u = nodes[u].parent) path.push_back(nodes[u].move);
                        std::reverse(path.begin(), path.end());
                        result.solved = true; result.moves = std::move(path); result.statesExplored = states;
                        result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                        return true;
                    }
                    pq.push(nid); return false;
                };
                bool dom = false;
                for (int t = 0; t < 9 && !dom; ++t) if (st.tLen[t] > 0) {
                    int ft = fndTarget(st, st.tab[t][st.tLen[t] - 1]);
                    if (ft >= 0) {
                        AdlState ns = st; uint8_t fi = static_cast<uint8_t>(ns.tLen[t] - 1); uint8_t c = ns.tab[t][--ns.tLen[t]];
                        if (ft < 10) { ns.jTop[ft - 2] = c; ++ns.jLen[ft - 2]; } else { ++ns.qkLen[ft - 10]; }
                        ++ns.fCnt; refill(ns);
                        if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(18 + t), fi, static_cast<uint8_t>(ft)})) return result;
                        dom = true;
                    }
                }
                if (dom) continue;
                for (int i = 0; i < 9; ++i) if (st.tLen[i] > 0) {
                    uint8_t ci = st.tab[i][st.tLen[i] - 1]; bool se = false;
                    for (int j = 0; j < 9; ++j) if (i != j && st.tLen[j] < 24) {
                        if (st.tLen[j] == 0) { if (se || st.tLen[i] == 1) continue; se = true; }
                        else { uint8_t top = st.tab[j][st.tLen[j] - 1]; if ((top >> 4) != (ci >> 4) || (ci & 0xFu) != (top & 0xFu) + 1u) continue; }
                        AdlState ns = st; uint8_t fi = static_cast<uint8_t>(ns.tLen[i] - 1); ns.tab[j][ns.tLen[j]++] = ns.tab[i][--ns.tLen[i]]; refill(ns);
                        if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(18 + i), fi, static_cast<uint8_t>(18 + j)})) return result;
                    }
                }
                if (st.sLen > 0) {
                    AdlState ns = st; for (int t = 0; t < 9 && ns.sLen > 0; ++t) if (ns.tLen[t] < 24) ns.tab[t][ns.tLen[t]++] = ns.stk[--ns.sLen];
                    if (pushNext(ns, {SolverMove::Action::DrawStock, 0, 0, 18})) return result;
                }
            }
            result.statesExplored = states;
            result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
            return result;
        }
    }

    // --- King's Way (2d Golf: 0 Stock, 1 Waste up/down alt-color wrap, 2 Ace Reserve, 3..10 8 cols [K+1D+4U], 1 Ace-banked redeal) ---
    if (initialBoard.activeGameDef().id == "kings_way") {
        handled = true;
        const auto& piles = initialBoard.piles();
        if (piles.size() >= 11) {
            auto enc = [](const Card& c) noexcept -> uint8_t { return static_cast<uint8_t>((static_cast<uint8_t>(c.suit) << 4) | static_cast<uint8_t>(c.rank)); };
            auto isRed = [](uint8_t b) noexcept -> bool { uint8_t s = b >> 4; return s == 1 || s == 2; };
            struct KwState {
                uint8_t tab[8][6]{}, tLen[8]{};
                uint8_t wTop = 0, wLen = 0, aceRes = 0, stk[64]{}, sLen = 0, red = 0, remTab = 0;
            };
            KwState init{};
            for (const auto& c : piles[0].cards) init.stk[init.sLen++] = enc(c);
            init.wLen = static_cast<uint8_t>(piles[1].cards.size());
            if (init.wLen) init.wTop = enc(piles[1].cards.back());
            init.aceRes = static_cast<uint8_t>(piles[2].cards.size());
            for (int t = 0; t < 8; ++t) {
                for (const auto& c : piles[3 + t].cards) init.tab[t][init.tLen[t]++] = enc(c);
                if (init.tLen[t] > 1) init.remTab += static_cast<uint8_t>(init.tLen[t] - 1);
            }
            auto hashSt = [](const KwState& s) noexcept -> uint64_t {
                uint64_t h = kFnvOffsetBasis;
                h = fnvMix(h, (uint64_t(s.remTab) << 24) | (uint64_t(s.wTop) << 16) | (uint64_t(s.red) << 12) | (uint64_t(s.aceRes) << 8) | s.sLen);
                for (int t = 0; t < 8; ++t) h = fnvMix(h, (uint64_t(t) << 4) | s.tLen[t]);
                return h;
            };
            struct Node { KwState st; uint32_t parent; SolverMove move; int score; };
            std::vector<Node> nodes; nodes.reserve(std::min<uint32_t>(maxStates, 65536u));
            nodes.push_back({init, UINT32_MAX, {}, (40 - init.remTab) * 400 + init.sLen * 20});
            auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
            std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp); pq.push(0);
            FlatHashSet64 visited; visited.insert(hashSt(init));
            uint32_t states = 0;
            while (!pq.empty() && states < maxStates) {
                if ((states & 511u) == 0u && ((cancelSignal && cancelSignal->load(std::memory_order_relaxed)) || std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count() >= timeoutMs)) break;
                uint32_t cur = pq.top(); pq.pop(); ++states;
                const KwState st = nodes[cur].st;
                auto pushNext = [&](const KwState& ns, const SolverMove& mv) -> bool {
                    if (!visited.insert(hashSt(ns)).second) return false;
                    uint32_t nid = static_cast<uint32_t>(nodes.size()); nodes.push_back({ns, cur, mv, (40 - ns.remTab) * 400 + ns.sLen * 15 + ns.aceRes * 40});
                    if (ns.remTab == 0) {
                        std::vector<SolverMove> path;
                        for (uint32_t u = nid; u != UINT32_MAX && nodes[u].parent != UINT32_MAX; u = nodes[u].parent) path.push_back(nodes[u].move);
                        std::reverse(path.begin(), path.end());
                        result.solved = true; result.moves = std::move(path); result.statesExplored = states;
                        result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                        return true;
                    }
                    pq.push(nid); return false;
                };
                if (st.wLen > 0) {
                    uint8_t wr = st.wTop & 0xFu;
                    for (int t = 0; t < 8; ++t) if (st.tLen[t] > 1) {
                        uint8_t ci = st.tab[t][st.tLen[t] - 1]; uint8_t r = ci & 0xFu;
                        if (r == 13u || isRed(ci) == isRed(st.wTop)) continue;
                        if (r == static_cast<uint8_t>((wr % 13u) + 1u) || wr == static_cast<uint8_t>((r % 13u) + 1u)) {
                            KwState ns = st; uint8_t fi = static_cast<uint8_t>(ns.tLen[t] - 1);
                            ns.wTop = ns.tab[t][--ns.tLen[t]]; ++ns.wLen; --ns.remTab;
                            if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(3 + t), fi, 1})) return result;
                        }
                    }
                    if (wr == 1u && st.red == 0) {
                        // Banking Waste Ace -> Reserve (2) is optional; try only if it doesn't expose empty waste
                    }
                }
                if (st.sLen > 0) {
                    KwState ns = st; ns.wTop = ns.stk[--ns.sLen]; ++ns.wLen;
                    if (pushNext(ns, {SolverMove::Action::DrawStock, 0, 0, 1})) return result;
                }
            }
            result.statesExplored = states;
            result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
            return result;
        }
    }

    // --- The Lucky Number (2d Pairing: 0 Discard, 1..12 12x4 Tab auto-refill, 13..15 J/Q/K Staging, 16 Waste, 17 Stock) ---
    if (initialBoard.activeGameDef().id == "the_lucky_number") {
        handled = true;
        const auto& piles = initialBoard.piles();
        if (piles.size() >= 18) {
            struct LknState {
                uint8_t tab[12][5]{}, tLen[12]{};
                uint8_t w[60]{}, wLen = 0, stk[60]{}, sLen = 0, disc = 0;
                uint8_t stg[3]{}; // J, Q, K staged flags
            };
            LknState init{};
            for (int t = 0; t < 12; ++t) for (const auto& c : piles[1 + t].cards) init.tab[t][init.tLen[t]++] = static_cast<uint8_t>(c.rank);
            for (const auto& c : piles[16].cards) init.w[init.wLen++] = static_cast<uint8_t>(c.rank);
            for (const auto& c : piles[17].cards) init.stk[init.sLen++] = static_cast<uint8_t>(c.rank);
            init.disc = static_cast<uint8_t>(piles[0].cards.size());
            auto refill = [](LknState& s) noexcept {
                if (s.stg[0] || s.stg[1] || s.stg[2]) return;
                for (int t = 0; t < 12; ++t) if (s.tLen[t] == 0) {
                    if (s.wLen > 0) s.tab[t][s.tLen[t]++] = s.w[--s.wLen];
                    else if (s.sLen > 0) s.tab[t][s.tLen[t]++] = s.stk[--s.sLen];
                }
            };
            auto hashSt = [](const LknState& s) noexcept -> uint64_t {
                uint64_t h = kFnvOffsetBasis;
                h = fnvMix(h, (uint64_t(s.disc) << 19) | (uint64_t(s.stg[0]) << 18) | (uint64_t(s.stg[1]) << 17) | (uint64_t(s.stg[2]) << 16) | (uint64_t(s.sLen) << 8) | s.wLen);
                for (int t = 0; t < 12; ++t) h = fnvMix(h, (uint64_t(t) << 4) | s.tLen[t]);
                return h;
            };
            struct Node { LknState st; uint32_t parent; SolverMove move; int score; };
            std::vector<Node> nodes; nodes.reserve(std::min<uint32_t>(maxStates, 65536u));
            nodes.push_back({init, UINT32_MAX, {}, init.disc * 400});
            auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
            std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp); pq.push(0);
            FlatHashSet64 visited; visited.insert(hashSt(init));
            uint32_t states = 0;
            while (!pq.empty() && states < maxStates) {
                if ((states & 511u) == 0u && ((cancelSignal && cancelSignal->load(std::memory_order_relaxed)) || std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count() >= timeoutMs)) break;
                uint32_t cur = pq.top(); pq.pop(); ++states;
                const LknState st = nodes[cur].st;
                auto pushNext = [&](const LknState& ns, const SolverMove& mv) -> bool {
                    if (!visited.insert(hashSt(ns)).second) return false;
                    uint32_t nid = static_cast<uint32_t>(nodes.size());
                    int stgN = ns.stg[0] + ns.stg[1] + ns.stg[2];
                    nodes.push_back({ns, cur, mv, ns.disc * 400 + stgN * 180 - ns.wLen * 12});
                    if (ns.disc >= 104u) {
                        std::vector<SolverMove> path;
                        for (uint32_t u = nid; u != UINT32_MAX && nodes[u].parent != UINT32_MAX; u = nodes[u].parent) path.push_back(nodes[u].move);
                        std::reverse(path.begin(), path.end());
                        result.solved = true; result.moves = std::move(path); result.statesExplored = states;
                        result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                        return true;
                    }
                    pq.push(nid); return false;
                };
                // Collect exposed tops: 0..11 => zones 1..12, 12 => zone 16 (Waste)
                uint8_t topR[13]{}, topZ[13]{}, topIdx[13]{};
                for (int t = 0; t < 12; ++t) if (st.tLen[t] > 0) { topR[t] = st.tab[t][st.tLen[t] - 1]; topZ[t] = static_cast<uint8_t>(1 + t); topIdx[t] = static_cast<uint8_t>(st.tLen[t] - 1); }
                if (st.wLen > 0) { topR[12] = st.w[st.wLen - 1]; topZ[12] = 16; topIdx[12] = static_cast<uint8_t>(st.wLen - 1); }
                int stgCnt = st.stg[0] + st.stg[1] + st.stg[2];
                // If staging J/Q/K in progress, or all 3 J/Q/K are available, stage next royal
                bool hasJ = st.stg[0] != 0, hasQ = st.stg[1] != 0, hasK = st.stg[2] != 0;
                for (int i = 0; i < 13; ++i) { if (topR[i] == 11) hasJ = true; else if (topR[i] == 12) hasQ = true; else if (topR[i] == 13) hasK = true; }
                if (stgCnt > 0 || (hasJ && hasQ && hasK)) {
                    uint8_t wantR = !st.stg[0] ? 11 : (!st.stg[1] ? 12 : 13);
                    uint8_t dstZ = static_cast<uint8_t>(13 + (wantR - 11));
                    for (int i = 0; i < 13; ++i) if (topR[i] == wantR) {
                        LknState ns = st;
                        if (i < 12) --ns.tLen[i]; else --ns.wLen;
                        ns.stg[wantR - 11] = 1;
                        if (ns.stg[0] && ns.stg[1] && ns.stg[2]) { ns.stg[0] = ns.stg[1] = ns.stg[2] = 0; ns.disc += 3; refill(ns); }
                        if (pushNext(ns, {SolverMove::Action::MoveCards, topZ[i], topIdx[i], dstZ})) return result;
                    }
                    if (stgCnt > 0) continue;
                }
                // Pair any 2 exposed cards summing to 11
                for (int i = 0; i < 13; ++i) if (topR[i] >= 1 && topR[i] <= 10) {
                    for (int j = i + 1; j < 13; ++j) if (topR[j] >= 1 && topR[j] <= 10 && topR[i] + topR[j] == 11) {
                        LknState ns = st;
                        if (i < 12) --ns.tLen[i]; else --ns.wLen;
                        if (j < 12) --ns.tLen[j]; else --ns.wLen;
                        ns.disc += 2; refill(ns);
                        SolverMove mv{}; mv.action = SolverMove::Action::PairPyramid; mv.fromPile = topZ[i]; mv.cardIndex = topIdx[i]; mv.toPile = 0; mv.secondFromPile = topZ[j];
                        if (pushNext(ns, mv)) return result;
                    }
                }
                // Stock draw
                if (st.sLen > 0) {
                    LknState ns = st; ns.w[ns.wLen++] = ns.stk[--ns.sLen];
                    if (pushNext(ns, {SolverMove::Action::DrawStock, 17, 0, 16})) return result;
                }
            }
            result.statesExplored = states;
            result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
            return result;
        }
    }

    // --- Grant's Reinforcement (2d Alhambra: 0..3 A-up, 4..7 K-down, 8..11 4x12 Reserves auto-refill from Stock, 12 Waste, 13 Stock, 2 redeals) ---
    if (initialBoard.activeGameDef().id == "grants_reinforcement") {
        handled = true;
        const auto& piles = initialBoard.piles();
        if (piles.size() >= 14) {
            auto enc = [](const Card& c) noexcept -> uint8_t { return static_cast<uint8_t>((static_cast<uint8_t>(c.suit) << 4) | static_cast<uint8_t>(c.rank)); };
            struct GtrState {
                uint8_t fTop[8]{}, fLen[8]{}, fCnt = 0;
                uint8_t res[4][14]{}, rLen[4]{};
                uint8_t w[96]{}, wLen = 0, stk[96]{}, sLen = 0, red = 0;
            };
            GtrState init{};
            for (int f = 0; f < 8; ++f) { init.fLen[f] = static_cast<uint8_t>(piles[f].cards.size()); init.fCnt += init.fLen[f]; if (init.fLen[f]) init.fTop[f] = enc(piles[f].cards.back()); }
            for (int r = 0; r < 4; ++r) for (const auto& c : piles[8 + r].cards) init.res[r][init.rLen[r]++] = enc(c);
            for (const auto& c : piles[12].cards) init.w[init.wLen++] = enc(c);
            for (const auto& c : piles[13].cards) init.stk[init.sLen++] = enc(c);
            auto refill = [](GtrState& s) noexcept {
                for (int r = 0; r < 4 && s.sLen > 0; ++r) if (s.rLen[r] == 0) s.res[r][s.rLen[r]++] = s.stk[--s.sLen];
            };
            auto fndTarget = [](const GtrState& s, uint8_t card) noexcept -> int {
                uint8_t su = card >> 4, r = card & 0xFu;
                if (s.fLen[su] > 0 && s.fLen[su] < 13 && r == (s.fTop[su] & 0xFu) + 1u) return su;
                if (s.fLen[4 + su] > 0 && s.fLen[4 + su] < 13 && r + 1u == (s.fTop[4 + su] & 0xFu)) return 4 + su;
                return -1;
            };
            auto hashSt = [](const GtrState& s) noexcept -> uint64_t {
                uint64_t h = kFnvOffsetBasis;
                h = fnvMix(h, (uint64_t(s.fCnt) << 18) | (uint64_t(s.red) << 16) | (uint64_t(s.sLen) << 8) | s.wLen);
                if (s.wLen) h = fnvMix(h, s.w[s.wLen - 1]);
                for (int r = 0; r < 4; ++r) { h = fnvMix(h, 0xFF00ULL | s.rLen[r]); if (s.rLen[r]) h = fnvMix(h, s.res[r][s.rLen[r] - 1]); }
                return h;
            };
            struct Node { GtrState st; uint32_t parent; SolverMove move; int score; };
            std::vector<Node> nodes; nodes.reserve(std::min<uint32_t>(maxStates, 65536u));
            nodes.push_back({init, UINT32_MAX, {}, init.fCnt * 700});
            auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
            std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp); pq.push(0);
            FlatHashSet64 visited; visited.insert(hashSt(init));
            uint32_t states = 0;
            while (!pq.empty() && states < maxStates) {
                if ((states & 511u) == 0u && ((cancelSignal && cancelSignal->load(std::memory_order_relaxed)) || std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count() >= timeoutMs)) break;
                uint32_t cur = pq.top(); pq.pop(); ++states;
                const GtrState st = nodes[cur].st;
                auto pushNext = [&](const GtrState& ns, const SolverMove& mv) -> bool {
                    if (!visited.insert(hashSt(ns)).second) return false;
                    int rTot = ns.rLen[0] + ns.rLen[1] + ns.rLen[2] + ns.rLen[3];
                    uint32_t nid = static_cast<uint32_t>(nodes.size()); nodes.push_back({ns, cur, mv, ns.fCnt * 700 - rTot * 35 - ns.red * 40 - ns.wLen * 3});
                    if (ns.fCnt >= 104u) {
                        std::vector<SolverMove> path;
                        for (uint32_t u = nid; u != UINT32_MAX && nodes[u].parent != UINT32_MAX; u = nodes[u].parent) path.push_back(nodes[u].move);
                        std::reverse(path.begin(), path.end());
                        result.solved = true; result.moves = std::move(path); result.statesExplored = states;
                        result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                        return true;
                    }
                    pq.push(nid); return false;
                };
                bool dom = false;
                for (int r = 0; r < 4 && !dom; ++r) if (st.rLen[r] > 0) {
                    int ft = fndTarget(st, st.res[r][st.rLen[r] - 1]);
                    if (ft >= 0) { GtrState ns = st; uint8_t fi = static_cast<uint8_t>(ns.rLen[r] - 1); ns.fTop[ft] = ns.res[r][--ns.rLen[r]]; ++ns.fLen[ft]; ++ns.fCnt; refill(ns); if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(8 + r), fi, static_cast<uint8_t>(ft)})) return result; dom = true; }
                }
                if (!dom && st.wLen > 0) {
                    int ft = fndTarget(st, st.w[st.wLen - 1]);
                    if (ft >= 0) { GtrState ns = st; uint8_t fi = static_cast<uint8_t>(ns.wLen - 1); ns.fTop[ft] = ns.w[--ns.wLen]; ++ns.fLen[ft]; ++ns.fCnt; if (pushNext(ns, {SolverMove::Action::MoveCards, 12, fi, static_cast<uint8_t>(ft)})) return result; dom = true; }
                }
                if (dom) continue;
                // Reserve -> Waste (+-1 in suit wrapping)
                if (st.wLen > 0 && st.wLen < 96) {
                    uint8_t wt = st.w[st.wLen - 1]; uint8_t ws = wt >> 4, wr = wt & 0xFu;
                    for (int r = 0; r < 4; ++r) if (st.rLen[r] > 0) {
                        uint8_t ci = st.res[r][st.rLen[r] - 1]; uint8_t cs = ci >> 4, cr = ci & 0xFu;
                        if (cs == ws && (cr == static_cast<uint8_t>((wr % 13u) + 1u) || wr == static_cast<uint8_t>((cr % 13u) + 1u))) {
                            GtrState ns = st; uint8_t fi = static_cast<uint8_t>(ns.rLen[r] - 1); ns.w[ns.wLen++] = ns.res[r][--ns.rLen[r]]; refill(ns);
                            if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(8 + r), fi, 12})) return result;
                        }
                    }
                }
                if (st.sLen > 0) {
                    GtrState ns = st; ns.w[ns.wLen++] = ns.stk[--ns.sLen];
                    if (pushNext(ns, {SolverMove::Action::DrawStock, 13, 0, 12})) return result;
                } else if (st.wLen > 0 && st.red < 2) {
                    GtrState ns = st; while (ns.wLen > 0) ns.stk[ns.sLen++] = ns.w[--ns.wLen]; ++ns.red;
                    if (pushNext(ns, {SolverMove::Action::DrawStock, 13, 0, 12})) return result;
                }
            }
            result.statesExplored = states;
            result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
            return result;
        }
    }

    // --- Great Wheel (2d 96-card [no Ks]: 2..9 Odd 3-5-7-9-J, 10..17 Even 2-4-6-8-10-Q, 18 Aces, 19..26 8x4 Tab) ---
    if (initialBoard.activeGameDef().id == "great_wheel") {
        handled = true;
        const auto& piles = initialBoard.piles();
        if (piles.size() >= 27) {
            auto enc = [](const Card& c) noexcept -> uint8_t { return static_cast<uint8_t>((static_cast<uint8_t>(c.suit) << 4) | static_cast<uint8_t>(c.rank)); };
            struct GwState {
                uint8_t oTop[8]{}, oLen[8]{}, eTop[8]{}, eLen[8]{}, aCnt = 0, fCnt = 0;
                uint8_t tab[8][20]{}, tLen[8]{};
                uint8_t w[68]{}, wLen = 0, stk[68]{}, sLen = 0;
            };
            GwState init{};
            for (const auto& c : piles[0].cards) init.stk[init.sLen++] = enc(c);
            for (const auto& c : piles[1].cards) init.w[init.wLen++] = enc(c);
            for (int f = 0; f < 8; ++f) {
                init.oLen[f] = static_cast<uint8_t>(piles[2 + f].cards.size()); init.fCnt += init.oLen[f]; if (init.oLen[f]) init.oTop[f] = enc(piles[2 + f].cards.back());
                init.eLen[f] = static_cast<uint8_t>(piles[10 + f].cards.size()); init.fCnt += init.eLen[f]; if (init.eLen[f]) init.eTop[f] = enc(piles[10 + f].cards.back());
            }
            init.aCnt = static_cast<uint8_t>(piles[26].cards.size()); init.fCnt += init.aCnt;
            for (int t = 0; t < 8; ++t) for (const auto& c : piles[18 + t].cards) init.tab[t][init.tLen[t]++] = enc(c);
            auto refill = [](GwState& s) noexcept {
                for (int t = 0; t < 8; ++t) if (s.tLen[t] == 0 && (s.wLen > 0 || s.sLen > 0)) {
                    for (int k = 0; k < 4 && (s.wLen > 0 || s.sLen > 0); ++k) {
                        if (s.wLen > 0) s.tab[t][s.tLen[t]++] = s.w[--s.wLen];
                        else if (s.sLen > 0) s.tab[t][s.tLen[t]++] = s.stk[--s.sLen];
                    }
                }
            };
            auto fndTarget = [](const GwState& s, uint8_t card) noexcept -> int {
                uint8_t su = card >> 4, r = card & 0xFu;
                if (r == 1u) return 26;
                if ((r & 1u) != 0u) {
                    for (int f = 0; f < 8; ++f) {
                        if (s.oLen[f] == 0) { if (r == 3u) return 2 + f; }
                        else if (s.oLen[f] < 5 && (s.oTop[f] >> 4) == su && r == (s.oTop[f] & 0xFu) + 2u) return 2 + f;
                    }
                } else {
                    for (int f = 0; f < 8; ++f) {
                        if (s.eLen[f] == 0) { if (r == 2u) return 10 + f; }
                        else if (s.eLen[f] < 6 && (s.eTop[f] >> 4) == su && r == (s.eTop[f] & 0xFu) + 2u) return 10 + f;
                    }
                }
                return -1;
            };
            auto hashSt = [](const GwState& s) noexcept -> uint64_t {
                uint64_t h = kFnvOffsetBasis;
                h = fnvMix(h, (uint64_t(s.fCnt) << 16) | (uint64_t(s.sLen) << 8) | s.wLen);
                if (s.wLen) h = fnvMix(h, s.w[s.wLen - 1]);
                for (int t = 0; t < 8; ++t) { h = fnvMix(h, 0xFF00ULL | s.tLen[t]); for (int i = 0; i < s.tLen[t]; ++i) h = fnvMix(h, s.tab[t][i]); }
                return h;
            };
            struct Node { GwState st; uint32_t parent; SolverMove move; int score; };
            std::vector<Node> nodes; nodes.reserve(std::min<uint32_t>(maxStates, 65536u));
            nodes.push_back({init, UINT32_MAX, {}, init.fCnt * 700});
            auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
            std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp); pq.push(0);
            FlatHashSet64 visited; visited.insert(hashSt(init));
            uint32_t states = 0;
            while (!pq.empty() && states < maxStates) {
                if ((states & 511u) == 0u && ((cancelSignal && cancelSignal->load(std::memory_order_relaxed)) || std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count() >= timeoutMs)) break;
                uint32_t cur = pq.top(); pq.pop(); ++states;
                const GwState st = nodes[cur].st;
                auto pushNext = [&](const GwState& ns, const SolverMove& mv) -> bool {
                    if (!visited.insert(hashSt(ns)).second) return false;
                    uint32_t nid = static_cast<uint32_t>(nodes.size()); nodes.push_back({ns, cur, mv, ns.fCnt * 700 - ns.wLen * 6 - ns.sLen * 2});
                    if (ns.fCnt >= 96u) {
                        std::vector<SolverMove> path;
                        for (uint32_t u = nid; u != UINT32_MAX && nodes[u].parent != UINT32_MAX; u = nodes[u].parent) path.push_back(nodes[u].move);
                        std::reverse(path.begin(), path.end());
                        result.solved = true; result.moves = std::move(path); result.statesExplored = states;
                        result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                        return true;
                    }
                    pq.push(nid); return false;
                };
                bool dom = false;
                for (int t = 0; t < 8 && !dom; ++t) if (st.tLen[t] > 0) {
                    int ft = fndTarget(st, st.tab[t][st.tLen[t] - 1]);
                    if (ft >= 0) {
                        GwState ns = st; uint8_t fi = static_cast<uint8_t>(ns.tLen[t] - 1); uint8_t c = ns.tab[t][--ns.tLen[t]];
                        if (ft == 26) ++ns.aCnt; else if (ft < 10) { ns.oTop[ft - 2] = c; ++ns.oLen[ft - 2]; } else { ns.eTop[ft - 10] = c; ++ns.eLen[ft - 10]; }
                        ++ns.fCnt; refill(ns);
                        if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(18 + t), fi, static_cast<uint8_t>(ft)})) return result;
                        dom = true;
                    }
                }
                if (!dom && st.wLen > 0) {
                    int ft = fndTarget(st, st.w[st.wLen - 1]);
                    if (ft >= 0) {
                        GwState ns = st; uint8_t fi = static_cast<uint8_t>(ns.wLen - 1); uint8_t c = ns.w[--ns.wLen];
                        if (ft == 26) ++ns.aCnt; else if (ft < 10) { ns.oTop[ft - 2] = c; ++ns.oLen[ft - 2]; } else { ns.eTop[ft - 10] = c; ++ns.eLen[ft - 10]; }
                        ++ns.fCnt;
                        if (pushNext(ns, {SolverMove::Action::MoveCards, 1, fi, static_cast<uint8_t>(ft)})) return result;
                        dom = true;
                    }
                }
                if (dom) continue;
                if (st.sLen == 0) {
                    // Endgame tableau building down by suit
                    if (st.wLen > 0) {
                        uint8_t ci = st.w[st.wLen - 1];
                        for (int t = 0; t < 8; ++t) if (st.tLen[t] > 0 && st.tLen[t] < 20) {
                            uint8_t top = st.tab[t][st.tLen[t] - 1];
                            if ((top >> 4) == (ci >> 4) && (top & 0xFu) == (ci & 0xFu) + 1u) {
                                GwState ns = st; uint8_t fi = static_cast<uint8_t>(ns.wLen - 1); ns.tab[t][ns.tLen[t]++] = ns.w[--ns.wLen];
                                if (pushNext(ns, {SolverMove::Action::MoveCards, 1, fi, static_cast<uint8_t>(18 + t)})) return result;
                            }
                        }
                    }
                    for (int i = 0; i < 8; ++i) if (st.tLen[i] > 0) {
                        uint8_t ci = st.tab[i][st.tLen[i] - 1]; bool se = false;
                        for (int j = 0; j < 8; ++j) if (i != j && st.tLen[j] < 20) {
                            if (st.tLen[j] == 0) { if (st.wLen > 0 || se || st.tLen[i] == 1) continue; se = true; }
                            else { uint8_t top = st.tab[j][st.tLen[j] - 1]; if ((top >> 4) != (ci >> 4) || (top & 0xFu) != (ci & 0xFu) + 1u) continue; }
                            GwState ns = st; uint8_t fi = static_cast<uint8_t>(ns.tLen[i] - 1); ns.tab[j][ns.tLen[j]++] = ns.tab[i][--ns.tLen[i]]; refill(ns);
                            if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(18 + i), fi, static_cast<uint8_t>(18 + j)})) return result;
                        }
                    }
                } else {
                    GwState ns = st; ns.w[ns.wLen++] = ns.stk[--ns.sLen];
                    if (pushNext(ns, {SolverMove::Action::DrawStock, 0, 0, 1})) return result;
                }
            }
            result.statesExplored = states;
            result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
            return result;
        }
    }

    // --- Solid Square (2d: 2..5 4 double Fnds A->K->A suit, 6..25 20x1 Tab up/down suit locked on card 2, auto-refill) ---
    if (initialBoard.activeGameDef().id == "solid_square") {
        handled = true;
        const auto& piles = initialBoard.piles();
        if (piles.size() >= 26) {
            auto enc = [](const Card& c) noexcept -> uint8_t { return static_cast<uint8_t>((static_cast<uint8_t>(c.suit) << 4) | static_cast<uint8_t>(c.rank)); };
            struct SsqState {
                uint8_t fLen[4]{}, fCnt = 0;
                uint8_t tab[20][14]{}, tLen[20]{};
                uint8_t w[84]{}, wLen = 0, stk[84]{}, sLen = 0;
            };
            SsqState init{};
            for (const auto& c : piles[0].cards) init.stk[init.sLen++] = enc(c);
            for (const auto& c : piles[1].cards) init.w[init.wLen++] = enc(c);
            for (int f = 0; f < 4; ++f) { init.fLen[f] = static_cast<uint8_t>(piles[2 + f].cards.size()); init.fCnt += init.fLen[f]; }
            for (int t = 0; t < 20; ++t) for (const auto& c : piles[6 + t].cards) init.tab[t][init.tLen[t]++] = enc(c);
            auto refill = [](SsqState& s) noexcept {
                for (int t = 0; t < 20; ++t) if (s.tLen[t] == 0) {
                    if (s.wLen > 0) s.tab[t][s.tLen[t]++] = s.w[--s.wLen];
                    else if (s.sLen > 0) s.tab[t][s.tLen[t]++] = s.stk[--s.sLen];
                }
            };
            auto fndTarget = [](const SsqState& s, uint8_t card) noexcept -> int {
                uint8_t su = card >> 4, r = card & 0xFu;
                uint8_t len = s.fLen[su];
                if (len == 0 || len >= 26) return -1;
                uint8_t want = (len < 13) ? static_cast<uint8_t>(len + 1u) : ((len == 13) ? 13u : static_cast<uint8_t>(26u - len));
                return (r == want) ? static_cast<int>(su) : -1;
            };
            auto canTab = [](const SsqState& s, int t, uint8_t card) noexcept -> bool {
                uint8_t len = s.tLen[t];
                if (len == 0) return true;
                if (len >= 14) return false;
                uint8_t top = s.tab[t][len - 1];
                if ((top >> 4) != (card >> 4)) return false;
                uint8_t tr = top & 0xFu, r = card & 0xFu;
                if (len == 1) return r == tr + 1u || r + 1u == tr;
                uint8_t pr = s.tab[t][len - 2] & 0xFu;
                return (tr > pr) ? (r == tr + 1u) : (r + 1u == tr);
            };
            auto hashSt = [](const SsqState& s) noexcept -> uint64_t {
                uint64_t h = kFnvOffsetBasis;
                h = fnvMix(h, (uint64_t(s.fCnt) << 16) | (uint64_t(s.sLen) << 8) | s.wLen);
                if (s.wLen) h = fnvMix(h, s.w[s.wLen - 1]);
                for (int t = 0; t < 20; ++t) { h = fnvMix(h, 0xFF00ULL | s.tLen[t]); if (s.tLen[t]) h = fnvMix(h, s.tab[t][s.tLen[t] - 1]); }
                return h;
            };
            struct Node { SsqState st; uint32_t parent; SolverMove move; int score; };
            std::vector<Node> nodes; nodes.reserve(std::min<uint32_t>(maxStates, 65536u));
            nodes.push_back({init, UINT32_MAX, {}, init.fCnt * 700});
            auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
            std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp); pq.push(0);
            FlatHashSet64 visited; visited.insert(hashSt(init));
            uint32_t states = 0;
            while (!pq.empty() && states < maxStates) {
                if ((states & 511u) == 0u && ((cancelSignal && cancelSignal->load(std::memory_order_relaxed)) || std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count() >= timeoutMs)) break;
                uint32_t cur = pq.top(); pq.pop(); ++states;
                const SsqState st = nodes[cur].st;
                auto pushNext = [&](const SsqState& ns, const SolverMove& mv) -> bool {
                    if (!visited.insert(hashSt(ns)).second) return false;
                    int sc = ns.fCnt * 700 - ns.wLen * 6 - ns.sLen * 2;
                    for (int t = 0; t < 20; ++t) if (ns.tLen[t] > 1) sc += (ns.tLen[t] - 1) * 35;
                    uint32_t nid = static_cast<uint32_t>(nodes.size()); nodes.push_back({ns, cur, mv, sc});
                    if (ns.fCnt >= 104u) {
                        std::vector<SolverMove> path;
                        for (uint32_t u = nid; u != UINT32_MAX && nodes[u].parent != UINT32_MAX; u = nodes[u].parent) path.push_back(nodes[u].move);
                        std::reverse(path.begin(), path.end());
                        result.solved = true; result.moves = std::move(path); result.statesExplored = states;
                        result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                        return true;
                    }
                    pq.push(nid); return false;
                };
                bool dom = false;
                for (int t = 0; t < 20 && !dom; ++t) if (st.tLen[t] > 0) {
                    int ft = fndTarget(st, st.tab[t][st.tLen[t] - 1]);
                    if (ft >= 0) { SsqState ns = st; uint8_t fi = static_cast<uint8_t>(ns.tLen[t] - 1); --ns.tLen[t]; ++ns.fLen[ft]; ++ns.fCnt; refill(ns); if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(6 + t), fi, static_cast<uint8_t>(2 + ft)})) return result; dom = true; }
                }
                if (!dom && st.wLen > 0) {
                    int ft = fndTarget(st, st.w[st.wLen - 1]);
                    if (ft >= 0) { SsqState ns = st; uint8_t fi = static_cast<uint8_t>(ns.wLen - 1); --ns.wLen; ++ns.fLen[ft]; ++ns.fCnt; if (pushNext(ns, {SolverMove::Action::MoveCards, 1, fi, static_cast<uint8_t>(2 + ft)})) return result; dom = true; }
                }
                if (dom) continue;
                if (st.wLen > 0) {
                    uint8_t ci = st.w[st.wLen - 1];
                    for (int t = 0; t < 20; ++t) if (st.tLen[t] > 0 && canTab(st, t, ci)) {
                        SsqState ns = st; uint8_t fi = static_cast<uint8_t>(ns.wLen - 1); ns.tab[t][ns.tLen[t]++] = ns.w[--ns.wLen];
                        if (pushNext(ns, {SolverMove::Action::MoveCards, 1, fi, static_cast<uint8_t>(6 + t)})) return result;
                    }
                }
                for (int i = 0; i < 20; ++i) if (st.tLen[i] > 0) {
                    uint8_t ci = st.tab[i][st.tLen[i] - 1]; bool se = false;
                    for (int j = 0; j < 20; ++j) if (i != j) {
                        if (st.tLen[j] == 0) { if (se || st.tLen[i] == 1) continue; se = true; }
                        else if (!canTab(st, j, ci)) continue;
                        SsqState ns = st; uint8_t fi = static_cast<uint8_t>(ns.tLen[i] - 1); ns.tab[j][ns.tLen[j]++] = ns.tab[i][--ns.tLen[i]]; refill(ns);
                        if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(6 + i), fi, static_cast<uint8_t>(6 + j)})) return result;
                    }
                }
                if (st.sLen > 0) {
                    SsqState ns = st; ns.w[ns.wLen++] = ns.stk[--ns.sLen];
                    if (pushNext(ns, {SolverMove::Action::DrawStock, 0, 0, 1})) return result;
                }
            }
            result.statesExplored = states;
            result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
            return result;
        }
    }

    // --- Princess Patience (2d: 2..9 Fnd up suit, 10..41 32 Tab [two 4x4 center-edge wings], down suit single, empty from Waste only) ---
    if (initialBoard.activeGameDef().id == "princess_patience") {
        handled = true;
        const auto& piles = initialBoard.piles();
        if (piles.size() >= 42) {
            auto enc = [](const Card& c) noexcept -> uint8_t { return static_cast<uint8_t>((static_cast<uint8_t>(c.suit) << 4) | static_cast<uint8_t>(c.rank)); };
            struct PrpState {
                uint8_t fTop[8]{}, fLen[8]{}, fCnt = 0;
                uint8_t tab[32][14]{}, tLen[32]{};
                uint8_t w[76]{}, wLen = 0, stk[76]{}, sLen = 0;
            };
            PrpState init{};
            for (const auto& c : piles[0].cards) init.stk[init.sLen++] = enc(c);
            for (const auto& c : piles[1].cards) init.w[init.wLen++] = enc(c);
            for (int f = 0; f < 8; ++f) { init.fLen[f] = static_cast<uint8_t>(piles[2 + f].cards.size()); init.fCnt += init.fLen[f]; if (init.fLen[f]) init.fTop[f] = enc(piles[2 + f].cards.back()); }
            for (int t = 0; t < 32; ++t) for (const auto& c : piles[10 + t].cards) init.tab[t][init.tLen[t]++] = enc(c);
            auto exposed = [](const PrpState& s, int t) noexcept -> bool {
                if (t < 16) {
                    int row = t / 4, col = t % 4;
                    for (int c = col + 1; c < 4; ++c) if (s.tLen[row * 4 + c] > 0) return false;
                    return true;
                }
                int rel = t - 16, row = rel / 4, col = rel % 4;
                for (int c = 0; c < col; ++c) if (s.tLen[16 + row * 4 + c] > 0) return false;
                return true;
            };
            auto fndTarget = [](const PrpState& s, uint8_t card) noexcept -> int {
                uint8_t su = card >> 4, r = card & 0xFu;
                for (int f = 0; f < 8; ++f) {
                    if (s.fLen[f] == 0) { if (r == 1u) return f; }
                    else if (s.fLen[f] < 13 && (s.fTop[f] >> 4) == su && r == (s.fTop[f] & 0xFu) + 1u) return f;
                }
                return -1;
            };
            auto hashSt = [](const PrpState& s) noexcept -> uint64_t {
                uint64_t h = kFnvOffsetBasis;
                h = fnvMix(h, (uint64_t(s.fCnt) << 16) | (uint64_t(s.sLen) << 8) | s.wLen);
                if (s.wLen) h = fnvMix(h, s.w[s.wLen - 1]);
                for (int t = 0; t < 32; ++t) { h = fnvMix(h, (uint64_t(t) << 4) | s.tLen[t]); if (s.tLen[t]) h = fnvMix(h, s.tab[t][s.tLen[t] - 1]); }
                return h;
            };
            struct Node { PrpState st; uint32_t parent; SolverMove move; int score; };
            std::vector<Node> nodes; nodes.reserve(std::min<uint32_t>(maxStates, 65536u));
            nodes.push_back({init, UINT32_MAX, {}, init.fCnt * 700});
            auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
            std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp); pq.push(0);
            FlatHashSet64 visited; visited.insert(hashSt(init));
            uint32_t states = 0;
            while (!pq.empty() && states < maxStates) {
                if ((states & 511u) == 0u && ((cancelSignal && cancelSignal->load(std::memory_order_relaxed)) || std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count() >= timeoutMs)) break;
                uint32_t cur = pq.top(); pq.pop(); ++states;
                const PrpState st = nodes[cur].st;
                auto pushNext = [&](const PrpState& ns, const SolverMove& mv) -> bool {
                    if (!visited.insert(hashSt(ns)).second) return false;
                    int sc = ns.fCnt * 700 - ns.wLen * 6 - ns.sLen * 2;
                    for (int t = 0; t < 32; ++t) if (ns.tLen[t] == 0) sc += 30; else if (ns.tLen[t] > 1) sc += (ns.tLen[t] - 1) * 40;
                    uint32_t nid = static_cast<uint32_t>(nodes.size()); nodes.push_back({ns, cur, mv, sc});
                    if (ns.fCnt >= 104u) {
                        std::vector<SolverMove> path;
                        for (uint32_t u = nid; u != UINT32_MAX && nodes[u].parent != UINT32_MAX; u = nodes[u].parent) path.push_back(nodes[u].move);
                        std::reverse(path.begin(), path.end());
                        result.solved = true; result.moves = std::move(path); result.statesExplored = states;
                        result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                        return true;
                    }
                    pq.push(nid); return false;
                };
                bool dom = false;
                for (int t = 0; t < 32 && !dom; ++t) if (st.tLen[t] > 0 && exposed(st, t)) {
                    int ft = fndTarget(st, st.tab[t][st.tLen[t] - 1]);
                    if (ft >= 0) { PrpState ns = st; uint8_t fi = static_cast<uint8_t>(ns.tLen[t] - 1); ns.fTop[ft] = ns.tab[t][--ns.tLen[t]]; ++ns.fLen[ft]; ++ns.fCnt; if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(10 + t), fi, static_cast<uint8_t>(2 + ft)})) return result; dom = true; }
                }
                if (!dom && st.wLen > 0) {
                    int ft = fndTarget(st, st.w[st.wLen - 1]);
                    if (ft >= 0) { PrpState ns = st; uint8_t fi = static_cast<uint8_t>(ns.wLen - 1); ns.fTop[ft] = ns.w[--ns.wLen]; ++ns.fLen[ft]; ++ns.fCnt; if (pushNext(ns, {SolverMove::Action::MoveCards, 1, fi, static_cast<uint8_t>(2 + ft)})) return result; dom = true; }
                }
                if (dom) continue;
                for (int i = 0; i < 32; ++i) if (st.tLen[i] > 0 && exposed(st, i)) {
                    uint8_t ci = st.tab[i][st.tLen[i] - 1];
                    for (int j = 0; j < 32; ++j) if (i != j && st.tLen[j] > 0 && st.tLen[j] < 14 && exposed(st, j)) {
                        uint8_t top = st.tab[j][st.tLen[j] - 1];
                        if ((top >> 4) == (ci >> 4) && (top & 0xFu) == (ci & 0xFu) + 1u) {
                            PrpState ns = st; uint8_t fi = static_cast<uint8_t>(ns.tLen[i] - 1); ns.tab[j][ns.tLen[j]++] = ns.tab[i][--ns.tLen[i]];
                            if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(10 + i), fi, static_cast<uint8_t>(10 + j)})) return result;
                        }
                    }
                }
                if (st.wLen > 0) {
                    uint8_t ci = st.w[st.wLen - 1]; bool se = false;
                    for (int t = 0; t < 32; ++t) if (st.tLen[t] < 14) {
                        if (st.tLen[t] == 0) { if (se || !exposed(st, t)) continue; se = true; }
                        else { if (!exposed(st, t)) continue; uint8_t top = st.tab[t][st.tLen[t] - 1]; if ((top >> 4) != (ci >> 4) || (top & 0xFu) != (ci & 0xFu) + 1u) continue; }
                        PrpState ns = st; uint8_t fi = static_cast<uint8_t>(ns.wLen - 1); ns.tab[t][ns.tLen[t]++] = ns.w[--ns.wLen];
                        if (pushNext(ns, {SolverMove::Action::MoveCards, 1, fi, static_cast<uint8_t>(10 + t)})) return result;
                    }
                }
                if (st.sLen > 0) {
                    PrpState ns = st; ns.w[ns.wLen++] = ns.stk[--ns.sLen];
                    if (pushNext(ns, {SolverMove::Action::DrawStock, 0, 0, 1})) return result;
                }
            }
            result.statesExplored = states;
            result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
            return result;
        }
    }

    // --- Step-Up (2d: 2..9 Fnd alt-color up wrap from starter, 10..22 13 Mid Reserves, 23..31 9 Lower Tab down alt-color wrap) ---
    if (initialBoard.activeGameDef().id == "step_up") {
        handled = true;
        const auto& piles = initialBoard.piles();
        if (piles.size() >= 32 && !piles[2].cards.empty()) {
            auto enc = [](const Card& c) noexcept -> uint8_t { return static_cast<uint8_t>((static_cast<uint8_t>(c.suit) << 4) | static_cast<uint8_t>(c.rank)); };
            auto isRed = [](uint8_t b) noexcept -> bool { uint8_t s = b >> 4; return s == 1 || s == 2; };
            const uint8_t baseRank = static_cast<uint8_t>(piles[2].cards[0].rank);
            struct SupState {
                uint8_t fTop[8]{}, fLen[8]{}, fCnt = 0;
                uint8_t mid[13]{};
                uint8_t low[9][20]{}, lLen[9]{};
                uint8_t w[84]{}, wLen = 0, stk[84]{}, sLen = 0;
            };
            SupState init{};
            for (const auto& c : piles[0].cards) init.stk[init.sLen++] = enc(c);
            for (const auto& c : piles[1].cards) init.w[init.wLen++] = enc(c);
            for (int f = 0; f < 8; ++f) { init.fLen[f] = static_cast<uint8_t>(piles[2 + f].cards.size()); init.fCnt += init.fLen[f]; if (init.fLen[f]) init.fTop[f] = enc(piles[2 + f].cards.back()); }
            for (int m = 0; m < 13; ++m) if (!piles[10 + m].cards.empty()) init.mid[m] = enc(piles[10 + m].cards.back());
            for (int t = 0; t < 9; ++t) for (const auto& c : piles[23 + t].cards) init.low[t][init.lLen[t]++] = enc(c);
            auto fndTarget = [&](const SupState& s, uint8_t card) noexcept -> int {
                uint8_t r = card & 0xFu;
                for (int f = 0; f < 8; ++f) {
                    if (s.fLen[f] == 0) { if (r == baseRank) return f; }
                    else if (s.fLen[f] < 13 && isRed(s.fTop[f]) != isRed(card) && r == static_cast<uint8_t>(((s.fTop[f] & 0xFu) % 13u) + 1u)) return f;
                }
                return -1;
            };
            auto hasEmptyMid = [](const SupState& s) noexcept -> bool {
                for (int m = 0; m < 13; ++m) if (s.mid[m] == 0) return true;
                return false;
            };
            auto hashSt = [](const SupState& s) noexcept -> uint64_t {
                uint64_t h = kFnvOffsetBasis;
                h = fnvMix(h, (uint64_t(s.fCnt) << 16) | (uint64_t(s.sLen) << 8) | s.wLen);
                if (s.wLen) h = fnvMix(h, s.w[s.wLen - 1]);
                for (int m = 0; m < 13; ++m) h = fnvMix(h, s.mid[m]);
                for (int t = 0; t < 9; ++t) { h = fnvMix(h, 0xFF00ULL | s.lLen[t]); if (s.lLen[t]) h = fnvMix(h, s.low[t][s.lLen[t] - 1]); }
                return h;
            };
            struct Node { SupState st; uint32_t parent; SolverMove move; int score; };
            std::vector<Node> nodes; nodes.reserve(std::min<uint32_t>(maxStates, 65536u));
            nodes.push_back({init, UINT32_MAX, {}, init.fCnt * 700});
            auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
            std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp); pq.push(0);
            FlatHashSet64 visited; visited.insert(hashSt(init));
            uint32_t states = 0;
            while (!pq.empty() && states < maxStates) {
                if ((states & 511u) == 0u && ((cancelSignal && cancelSignal->load(std::memory_order_relaxed)) || std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count() >= timeoutMs)) break;
                uint32_t cur = pq.top(); pq.pop(); ++states;
                const SupState st = nodes[cur].st;
                auto pushNext = [&](const SupState& ns, const SolverMove& mv) -> bool {
                    if (!visited.insert(hashSt(ns)).second) return false;
                    int emptyM = 0; for (int m = 0; m < 13; ++m) if (ns.mid[m] == 0) ++emptyM;
                    int sc = ns.fCnt * 700 + emptyM * 25 - ns.wLen * 6 - ns.sLen * 2;
                    for (int t = 0; t < 9; ++t) if (ns.lLen[t] == 0) sc += 50;
                    uint32_t nid = static_cast<uint32_t>(nodes.size()); nodes.push_back({ns, cur, mv, sc});
                    if (ns.fCnt >= 104u) {
                        std::vector<SolverMove> path;
                        for (uint32_t u = nid; u != UINT32_MAX && nodes[u].parent != UINT32_MAX; u = nodes[u].parent) path.push_back(nodes[u].move);
                        std::reverse(path.begin(), path.end());
                        result.solved = true; result.moves = std::move(path); result.statesExplored = states;
                        result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                        return true;
                    }
                    pq.push(nid); return false;
                };
                bool dom = false;
                for (int m = 0; m < 13 && !dom; ++m) if (st.mid[m] != 0) {
                    int ft = fndTarget(st, st.mid[m]);
                    if (ft >= 0) { SupState ns = st; ns.fTop[ft] = ns.mid[m]; ns.mid[m] = 0; ++ns.fLen[ft]; ++ns.fCnt; if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(10 + m), 0, static_cast<uint8_t>(2 + ft)})) return result; dom = true; }
                }
                if (!dom && hasEmptyMid(st)) {
                    for (int t = 0; t < 9 && !dom; ++t) if (st.lLen[t] > 0) {
                        int ft = fndTarget(st, st.low[t][st.lLen[t] - 1]);
                        if (ft >= 0) { SupState ns = st; uint8_t fi = static_cast<uint8_t>(ns.lLen[t] - 1); ns.fTop[ft] = ns.low[t][--ns.lLen[t]]; ++ns.fLen[ft]; ++ns.fCnt; if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(23 + t), fi, static_cast<uint8_t>(2 + ft)})) return result; dom = true; }
                    }
                }
                if (!dom && st.wLen > 0) {
                    int ft = fndTarget(st, st.w[st.wLen - 1]);
                    if (ft >= 0) { SupState ns = st; uint8_t fi = static_cast<uint8_t>(ns.wLen - 1); ns.fTop[ft] = ns.w[--ns.wLen]; ++ns.fLen[ft]; ++ns.fCnt; if (pushNext(ns, {SolverMove::Action::MoveCards, 1, fi, static_cast<uint8_t>(2 + ft)})) return result; dom = true; }
                }
                if (dom) continue;
                if (st.wLen > 0) {
                    uint8_t ci = st.w[st.wLen - 1]; bool se = false;
                    for (int t = 0; t < 9; ++t) if (st.lLen[t] < 20) {
                        if (st.lLen[t] == 0) { if (se) continue; se = true; }
                        else { uint8_t top = st.low[t][st.lLen[t] - 1]; uint8_t exp = ((top & 0xFu) == 1u) ? 13u : static_cast<uint8_t>((top & 0xFu) - 1u); if (isRed(top) == isRed(ci) || (ci & 0xFu) != exp) continue; }
                        SupState ns = st; uint8_t fi = static_cast<uint8_t>(ns.wLen - 1); ns.low[t][ns.lLen[t]++] = ns.w[--ns.wLen];
                        if (pushNext(ns, {SolverMove::Action::MoveCards, 1, fi, static_cast<uint8_t>(23 + t)})) return result;
                    }
                }
                for (int i = 0; i < 9; ++i) if (st.lLen[i] > 0) {
                    uint8_t ci = st.low[i][st.lLen[i] - 1]; bool se = false;
                    for (int j = 0; j < 9; ++j) if (i != j && st.lLen[j] < 20) {
                        if (st.lLen[j] == 0) { if (se || st.lLen[i] == 1) continue; se = true; }
                        else { uint8_t top = st.low[j][st.lLen[j] - 1]; uint8_t exp = ((top & 0xFu) == 1u) ? 13u : static_cast<uint8_t>((top & 0xFu) - 1u); if (isRed(top) == isRed(ci) || (ci & 0xFu) != exp) continue; }
                        SupState ns = st; uint8_t fi = static_cast<uint8_t>(ns.lLen[i] - 1); ns.low[j][ns.lLen[j]++] = ns.low[i][--ns.lLen[i]];
                        if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(23 + i), fi, static_cast<uint8_t>(23 + j)})) return result;
                    }
                }
                if (st.sLen > 0) {
                    SupState ns = st; ns.w[ns.wLen++] = ns.stk[--ns.sLen];
                    if (pushNext(ns, {SolverMove::Action::DrawStock, 0, 0, 1})) return result;
                }
            }
            result.statesExplored = states;
            result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
            return result;
        }
    }

    // --- Regal Family (2d: 2..7 H/C/S down 10->J wrap, 8 D up A->K, 9 D down J->Q wrap, 10..29 20 Tab [row deal 20, then up/down suit]) ---
    if (initialBoard.activeGameDef().id == "regal_family") {
        handled = true;
        const auto& piles = initialBoard.piles();
        if (piles.size() >= 30) {
            auto enc = [](const Card& c) noexcept -> uint8_t { return static_cast<uint8_t>((static_cast<uint8_t>(c.suit) << 4) | static_cast<uint8_t>(c.rank)); };
            struct RfmState {
                uint8_t fTop[8]{}, fLen[8]{}, fCnt = 0;
                uint8_t tab[20][14]{}, tLen[20]{};
                uint8_t stk[88]{}, sLen = 0;
            };
            RfmState init{};
            for (const auto& c : piles[0].cards) init.stk[init.sLen++] = enc(c);
            for (int f = 0; f < 8; ++f) { init.fLen[f] = static_cast<uint8_t>(piles[2 + f].cards.size()); init.fCnt += init.fLen[f]; if (init.fLen[f]) init.fTop[f] = enc(piles[2 + f].cards.back()); }
            for (int t = 0; t < 20; ++t) for (const auto& c : piles[10 + t].cards) init.tab[t][init.tLen[t]++] = enc(c);
            auto fndTarget = [](const RfmState& s, uint8_t card) noexcept -> int {
                uint8_t su = card >> 4, r = card & 0xFu;
                if (su == 2u) {
                    if (s.fLen[6] == 0 ? (r == 1u) : (s.fLen[6] < 13 && r == (s.fTop[6] & 0xFu) + 1u)) return 6;
                    uint8_t exp7 = (s.fLen[7] == 0) ? 11u : (((s.fTop[7] & 0xFu) == 1u) ? 13u : static_cast<uint8_t>((s.fTop[7] & 0xFu) - 1u));
                    if (s.fLen[7] < 13 && r == exp7) return 7;
                    return -1;
                }
                int base = (su == 1u) ? 0 : ((su == 3u) ? 2 : 4);
                for (int k = 0; k < 2; ++k) {
                    int f = base + k;
                    if (s.fLen[f] >= 13) continue;
                    uint8_t exp = (s.fLen[f] == 0) ? 10u : (((s.fTop[f] & 0xFu) == 1u) ? 13u : static_cast<uint8_t>((s.fTop[f] & 0xFu) - 1u));
                    if (r == exp) return f;
                }
                return -1;
            };
            auto hashSt = [](const RfmState& s) noexcept -> uint64_t {
                uint64_t h = kFnvOffsetBasis;
                h = fnvMix(h, (uint64_t(s.fCnt) << 8) | s.sLen);
                for (int t = 0; t < 20; ++t) { h = fnvMix(h, 0xFF00ULL | s.tLen[t]); if (s.tLen[t]) h = fnvMix(h, s.tab[t][s.tLen[t] - 1]); }
                return h;
            };
            struct Node { RfmState st; uint32_t parent; SolverMove move; int score; };
            std::vector<Node> nodes; nodes.reserve(std::min<uint32_t>(maxStates, 65536u));
            nodes.push_back({init, UINT32_MAX, {}, init.fCnt * 700});
            auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
            std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp); pq.push(0);
            FlatHashSet64 visited; visited.insert(hashSt(init));
            uint32_t states = 0;
            while (!pq.empty() && states < maxStates) {
                if ((states & 511u) == 0u && ((cancelSignal && cancelSignal->load(std::memory_order_relaxed)) || std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count() >= timeoutMs)) break;
                uint32_t cur = pq.top(); pq.pop(); ++states;
                const RfmState st = nodes[cur].st;
                auto pushNext = [&](const RfmState& ns, const SolverMove& mv) -> bool {
                    if (!visited.insert(hashSt(ns)).second) return false;
                    int sc = ns.fCnt * 700 - ns.sLen * 5;
                    for (int t = 0; t < 20; ++t) if (ns.tLen[t] == 0) sc += 50;
                    uint32_t nid = static_cast<uint32_t>(nodes.size()); nodes.push_back({ns, cur, mv, sc});
                    if (ns.fCnt >= 104u) {
                        std::vector<SolverMove> path;
                        for (uint32_t u = nid; u != UINT32_MAX && nodes[u].parent != UINT32_MAX; u = nodes[u].parent) path.push_back(nodes[u].move);
                        std::reverse(path.begin(), path.end());
                        result.solved = true; result.moves = std::move(path); result.statesExplored = states;
                        result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                        return true;
                    }
                    pq.push(nid); return false;
                };
                bool dom = false;
                for (int t = 0; t < 20 && !dom; ++t) if (st.tLen[t] > 0) {
                    int ft = fndTarget(st, st.tab[t][st.tLen[t] - 1]);
                    if (ft >= 0) { RfmState ns = st; uint8_t fi = static_cast<uint8_t>(ns.tLen[t] - 1); ns.fTop[ft] = ns.tab[t][--ns.tLen[t]]; ++ns.fLen[ft]; ++ns.fCnt; if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(10 + t), fi, static_cast<uint8_t>(2 + ft)})) return result; dom = true; }
                }
                if (dom) continue;
                if (st.sLen > 0) {
                    RfmState ns = st;
                    for (int t = 0; t < 20 && ns.sLen > 0; ++t) if (ns.tLen[t] < 14) ns.tab[t][ns.tLen[t]++] = ns.stk[--ns.sLen];
                    if (pushNext(ns, {SolverMove::Action::DrawStock, 0, 0, 10})) return result;
                } else {
                    for (int i = 0; i < 20; ++i) if (st.tLen[i] > 0) {
                        uint8_t ci = st.tab[i][st.tLen[i] - 1]; bool se = false;
                        for (int j = 0; j < 20; ++j) if (i != j && st.tLen[j] < 14) {
                            if (st.tLen[j] == 0) { if (se || st.tLen[i] == 1) continue; se = true; }
                            else {
                                uint8_t top = st.tab[j][st.tLen[j] - 1];
                                if ((top >> 4) != (ci >> 4)) continue;
                                uint8_t tr = top & 0xFu, r = ci & 0xFu;
                                if (r != static_cast<uint8_t>((tr % 13u) + 1u) && tr != static_cast<uint8_t>((r % 13u) + 1u)) continue;
                            }
                            RfmState ns = st; uint8_t fi = static_cast<uint8_t>(ns.tLen[i] - 1); ns.tab[j][ns.tLen[j]++] = ns.tab[i][--ns.tLen[i]];
                            if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(10 + i), fi, static_cast<uint8_t>(10 + j)})) return result;
                        }
                    }
                }
            }
            result.statesExplored = states;
            result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
            return result;
        }
    }

    // -------------------------------------------------------------------------
    // Double FreeCell: 6 FreeCells (0..5), 4 double-wrap Foundations (6..9, A->K->A->K), 10 Tableaus (10..19)
    // -------------------------------------------------------------------------
    if (initialBoard.activeGameDef().id == "double_freecell") {
        const auto& piles = initialBoard.piles();
        if (piles.size() >= 20u) {
            handled = true;
            auto enc = [](const Card& c) noexcept -> uint8_t { return static_cast<uint8_t>((static_cast<uint8_t>(c.suit) << 4) | static_cast<uint8_t>(c.rank)); };
            auto isRed = [](uint8_t c) noexcept -> bool { uint8_t su = c >> 4; return su == 1u || su == 2u; };
            struct DfcState {
                uint8_t fc[6]{};
                uint8_t fLen[4]{};
                uint8_t fTop[4]{};
                uint8_t fCnt{0};
                uint8_t tab[10][26]{};
                uint8_t tLen[10]{};
            };
            DfcState init{};
            for (int f = 0; f < 6; ++f) if (!piles[f].cards.empty()) init.fc[f] = enc(piles[f].cards.back());
            for (int f = 0; f < 4; ++f) {
                init.fLen[f] = static_cast<uint8_t>(piles[6 + f].cards.size());
                init.fCnt += init.fLen[f];
                if (init.fLen[f] > 0) init.fTop[f] = enc(piles[6 + f].cards.back());
            }
            for (int t = 0; t < 10; ++t) {
                for (const auto& c : piles[10 + t].cards) {
                    if (init.tLen[t] < 26) init.tab[t][init.tLen[t]++] = enc(c);
                }
            }
            auto canFnd = [](const DfcState& s, uint8_t card) noexcept -> int {
                uint8_t su = card >> 4, r = card & 0xFu;
                if (su >= 4u || s.fLen[su] == 0u || s.fLen[su] >= 26u) return -1;
                uint8_t exp = static_cast<uint8_t>(((s.fTop[su] & 0xFu) % 13u) + 1u);
                return (r == exp) ? static_cast<int>(su) : -1;
            };
            auto hashSt = [](const DfcState& s) noexcept -> uint64_t {
                uint64_t h = kFnvOffsetBasis;
                uint8_t fcs[6];
                for (int i = 0; i < 6; ++i) fcs[i] = s.fc[i];
                std::sort(fcs, fcs + 6);
                for (int i = 0; i < 6; ++i) h = fnvMix(h, fcs[i]);
                for (int i = 0; i < 4; ++i) h = fnvMix(h, s.fLen[i]);
                for (int t = 0; t < 10; ++t) {
                    h = fnvMix(h, 0xFF00ULL | s.tLen[t]);
                    for (int k = 0; k < s.tLen[t]; ++k) h = fnvMix(h, s.tab[t][k]);
                }
                return h;
            };
            auto scoreSt = [&](const DfcState& s) noexcept -> int {
                int sc = s.fCnt * 550;
                for (int f = 0; f < 6; ++f) if (s.fc[f] == 0) sc += 45;
                for (int t = 0; t < 10; ++t) {
                    if (s.tLen[t] == 0) { sc += 90; continue; }
                    for (int k = 0; k + 1 < s.tLen[t]; ++k) {
                        uint8_t a = s.tab[t][k], b = s.tab[t][k + 1];
                        if (isRed(a) != isRed(b) && (a & 0xFu) == (b & 0xFu) + 1u) sc += 26;
                    }
                    // Penalize cards needed soon on foundations that are deeply buried
                    for (int k = 0; k < s.tLen[t]; ++k) {
                        uint8_t c = s.tab[t][k];
                        uint8_t su = c >> 4, r = c & 0xFu;
                        if (su < 4u && s.fLen[su] < 26u) {
                            uint8_t exp = static_cast<uint8_t>(((s.fTop[su] & 0xFu) % 13u) + 1u);
                            if (r == exp) sc -= (s.tLen[t] - 1 - k) * 18;
                        }
                    }
                }
                return sc;
            };
            struct Node { DfcState st; uint32_t parent; SolverMove move; int score; };
            std::vector<Node> nodes; nodes.reserve(std::min<uint32_t>(maxStates, 65536u));
            nodes.push_back({init, UINT32_MAX, {}, scoreSt(init)});
            auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
            std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp); pq.push(0);
            FlatHashSet64 visited; visited.insert(hashSt(init));
            uint32_t states = 0;
            while (!pq.empty() && states < maxStates) {
                if ((states & 511u) == 0u && ((cancelSignal && cancelSignal->load(std::memory_order_relaxed)) || std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count() >= timeoutMs)) break;
                uint32_t cur = pq.top(); pq.pop(); ++states;
                const DfcState st = nodes[cur].st;
                auto pushNext = [&](const DfcState& ns, const SolverMove& mv) -> bool {
                    if (!visited.insert(hashSt(ns)).second) return false;
                    uint32_t nid = static_cast<uint32_t>(nodes.size());
                    nodes.push_back({ns, cur, mv, scoreSt(ns)});
                    if (ns.fCnt >= 104u) {
                        std::vector<SolverMove> path;
                        for (uint32_t u = nid; u != UINT32_MAX && nodes[u].parent != UINT32_MAX; u = nodes[u].parent) path.push_back(nodes[u].move);
                        std::reverse(path.begin(), path.end());
                        result.solved = true; result.moves = std::move(path); result.statesExplored = states;
                        result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                        return true;
                    }
                    pq.push(nid); return false;
                };
                // 1. Dominant foundation move
                bool dom = false;
                for (int f = 0; f < 6 && !dom; ++f) if (st.fc[f] != 0) {
                    int ft = canFnd(st, st.fc[f]);
                    if (ft >= 0) {
                        DfcState ns = st; ns.fTop[ft] = ns.fc[f]; ns.fc[f] = 0; ++ns.fLen[ft]; ++ns.fCnt;
                        if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(f), 0, static_cast<uint8_t>(6 + ft)})) return result;
                        dom = true;
                    }
                }
                for (int t = 0; t < 10 && !dom; ++t) if (st.tLen[t] > 0) {
                    int ft = canFnd(st, st.tab[t][st.tLen[t] - 1]);
                    if (ft >= 0) {
                        DfcState ns = st; uint8_t fi = static_cast<uint8_t>(ns.tLen[t] - 1);
                        ns.fTop[ft] = ns.tab[t][--ns.tLen[t]]; ++ns.fLen[ft]; ++ns.fCnt;
                        if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(10 + t), fi, static_cast<uint8_t>(6 + ft)})) return result;
                        dom = true;
                    }
                }
                if (dom) continue;

                int emptyFC = 0, firstEmptyFC = -1;
                for (int f = 0; f < 6; ++f) if (st.fc[f] == 0) { ++emptyFC; if (firstEmptyFC < 0) firstEmptyFC = f; }
                int emptyTabs = 0, firstEmptyTab = -1;
                for (int t = 0; t < 10; ++t) if (st.tLen[t] == 0) { ++emptyTabs; if (firstEmptyTab < 0) firstEmptyTab = t; }

                // 2. FreeCell -> Tableau
                for (int f = 0; f < 6; ++f) if (st.fc[f] != 0) {
                    uint8_t c = st.fc[f];
                    for (int t = 0; t < 10; ++t) {
                        if (st.tLen[t] >= 26) continue;
                        if (st.tLen[t] == 0) {
                            if (t != firstEmptyTab) continue;
                        } else {
                            uint8_t top = st.tab[t][st.tLen[t] - 1];
                            if (isRed(top) == isRed(c) || (top & 0xFu) != (c & 0xFu) + 1u) continue;
                        }
                        DfcState ns = st; ns.tab[t][ns.tLen[t]++] = c; ns.fc[f] = 0;
                        if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(f), 0, static_cast<uint8_t>(10 + t)})) return result;
                    }
                }

                // 3. Tableau -> Tableau (ordered alternating-color runs within supermove capacity)
                for (int i = 0; i < 10; ++i) if (st.tLen[i] > 0) {
                    // Find deepest ordered run start
                    int runStart = st.tLen[i] - 1;
                    while (runStart > 0) {
                        uint8_t a = st.tab[i][runStart - 1], b = st.tab[i][runStart];
                        if (isRed(a) != isRed(b) && (a & 0xFu) == (b & 0xFu) + 1u) --runStart;
                        else break;
                    }
                    for (int idx = st.tLen[i] - 1; idx >= runStart; --idx) {
                        int count = st.tLen[i] - idx;
                        uint8_t lead = st.tab[i][idx];
                        for (int j = 0; j < 10; ++j) if (i != j && st.tLen[j] + count <= 26) {
                            int effEmptyTabs = emptyTabs - (st.tLen[j] == 0 ? 1 : 0);
                            int maxMove = (emptyFC + 1) << std::min(effEmptyTabs, 6);
                            if (count > maxMove) continue;
                            if (st.tLen[j] == 0) {
                                if (j != firstEmptyTab || idx == 0) continue;
                            } else {
                                uint8_t top = st.tab[j][st.tLen[j] - 1];
                                if (isRed(top) == isRed(lead) || (top & 0xFu) != (lead & 0xFu) + 1u) continue;
                            }
                            DfcState ns = st;
                            for (int k = 0; k < count; ++k) ns.tab[j][ns.tLen[j]++] = st.tab[i][idx + k];
                            ns.tLen[i] = static_cast<uint8_t>(idx);
                            if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(10 + i), static_cast<uint8_t>(idx), static_cast<uint8_t>(10 + j)})) return result;
                        }
                    }
                }

                // 4. Tableau -> first empty FreeCell
                if (firstEmptyFC >= 0) {
                    for (int i = 0; i < 10; ++i) if (st.tLen[i] > 0) {
                        DfcState ns = st; uint8_t fi = static_cast<uint8_t>(ns.tLen[i] - 1);
                        ns.fc[firstEmptyFC] = ns.tab[i][--ns.tLen[i]];
                        if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(10 + i), fi, static_cast<uint8_t>(firstEmptyFC)})) return result;
                    }
                }
            }
            result.statesExplored = states;
            result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
            return result;
        }
    }

    // -------------------------------------------------------------------------
    // Ceiling Fan: 18 open fans (6..23), 4 Fnd (2..5), alt-color down, Kings empty, 2 redeals (0)
    // -------------------------------------------------------------------------
    if (initialBoard.activeGameDef().id == "ceiling_fan") {
        const auto& piles = initialBoard.piles();
        if (piles.size() >= 24u) {
            handled = true;
            auto enc = [](const Card& c) noexcept -> uint8_t { return static_cast<uint8_t>((static_cast<uint8_t>(c.suit) << 4) | static_cast<uint8_t>(c.rank)); };
            auto isRed = [](uint8_t c) noexcept -> bool { uint8_t su = c >> 4; return su == 1u || su == 2u; };
            struct CfnState {
                uint8_t fLen[4]{}, fSuit[4]{}, fCnt{0}, redeals{0};
                uint8_t tab[18][16]{}, tLen[18]{};
            };
            CfnState init{};
            for (int f = 0; f < 4; ++f) {
                init.fLen[f] = static_cast<uint8_t>(piles[2 + f].cards.size());
                init.fCnt += init.fLen[f];
                if (init.fLen[f] > 0) init.fSuit[f] = static_cast<uint8_t>(piles[2 + f].cards.back().suit);
            }
            for (int t = 0; t < 18; ++t) for (const auto& c : piles[6 + t].cards) if (init.tLen[t] < 16) init.tab[t][init.tLen[t]++] = enc(c);
            auto canFnd = [](const CfnState& s, uint8_t card) noexcept -> int {
                uint8_t su = card >> 4, r = card & 0xFu;
                for (int f = 0; f < 4; ++f) {
                    if (s.fLen[f] == 0) { if (r == 1u) return f; }
                    else if (s.fSuit[f] == su && r == s.fLen[f] + 1u) return f;
                }
                return -1;
            };
            auto hashSt = [](const CfnState& s) noexcept -> uint64_t {
                uint64_t h = kFnvOffsetBasis;
                h = fnvMix(h, (uint64_t(s.fCnt) << 8) | s.redeals);
                for (int t = 0; t < 18; ++t) {
                    h = fnvMix(h, 0xFF00ULL | s.tLen[t]);
                    for (int k = 0; k < s.tLen[t]; ++k) h = fnvMix(h, s.tab[t][k]);
                }
                return h;
            };
            auto scoreSt = [&](const CfnState& s) noexcept -> int {
                int sc = s.fCnt * 500 - s.redeals * 80;
                for (int t = 0; t < 18; ++t) {
                    if (s.tLen[t] == 0) { sc += 55; continue; }
                    for (int k = 0; k + 1 < s.tLen[t]; ++k) {
                        uint8_t a = s.tab[t][k], b = s.tab[t][k + 1];
                        if (isRed(a) != isRed(b) && (a & 0xFu) == (b & 0xFu) + 1u) sc += 32;
                    }
                }
                return sc;
            };
            struct Node { CfnState st; uint32_t parent; SolverMove move; int score; };
            std::vector<Node> nodes; nodes.reserve(std::min<uint32_t>(maxStates, 65536u));
            nodes.push_back({init, UINT32_MAX, {}, scoreSt(init)});
            auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
            std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp); pq.push(0);
            FlatHashSet64 visited; visited.insert(hashSt(init));
            uint32_t states = 0;
            while (!pq.empty() && states < maxStates) {
                if ((states & 511u) == 0u && ((cancelSignal && cancelSignal->load(std::memory_order_relaxed)) || std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count() >= timeoutMs)) break;
                uint32_t cur = pq.top(); pq.pop(); ++states;
                const CfnState st = nodes[cur].st;
                auto pushNext = [&](const CfnState& ns, const SolverMove& mv) -> bool {
                    if (!visited.insert(hashSt(ns)).second) return false;
                    uint32_t nid = static_cast<uint32_t>(nodes.size()); nodes.push_back({ns, cur, mv, scoreSt(ns)});
                    if (ns.fCnt >= 52u) {
                        std::vector<SolverMove> path;
                        for (uint32_t u = nid; u != UINT32_MAX && nodes[u].parent != UINT32_MAX; u = nodes[u].parent) path.push_back(nodes[u].move);
                        std::reverse(path.begin(), path.end());
                        result.solved = true; result.moves = std::move(path); result.statesExplored = states;
                        result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                        return true;
                    }
                    pq.push(nid); return false;
                };
                bool dom = false;
                for (int t = 0; t < 18 && !dom; ++t) if (st.tLen[t] > 0) {
                    int ft = canFnd(st, st.tab[t][st.tLen[t] - 1]);
                    if (ft >= 0) {
                        CfnState ns = st; uint8_t fi = static_cast<uint8_t>(ns.tLen[t] - 1);
                        uint8_t c = ns.tab[t][--ns.tLen[t]];
                        if (ns.fLen[ft] == 0) ns.fSuit[ft] = c >> 4;
                        ++ns.fLen[ft]; ++ns.fCnt;
                        if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(6 + t), fi, static_cast<uint8_t>(2 + ft)})) return result;
                        dom = true;
                    }
                }
                if (dom) continue;
                int firstEmpty = -1;
                for (int t = 0; t < 18; ++t) if (st.tLen[t] == 0) { firstEmpty = t; break; }
                for (int i = 0; i < 18; ++i) if (st.tLen[i] > 0) {
                    uint8_t c = st.tab[i][st.tLen[i] - 1]; uint8_t r = c & 0xFu;
                    for (int j = 0; j < 18; ++j) if (i != j && st.tLen[j] < 16) {
                        if (st.tLen[j] == 0) {
                            if (j != firstEmpty || r != 13u || st.tLen[i] == 1) continue;
                        } else {
                            uint8_t top = st.tab[j][st.tLen[j] - 1];
                            if (isRed(top) == isRed(c) || (top & 0xFu) != r + 1u) continue;
                        }
                        CfnState ns = st; uint8_t fi = static_cast<uint8_t>(ns.tLen[i] - 1);
                        ns.tab[j][ns.tLen[j]++] = ns.tab[i][--ns.tLen[i]];
                        if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(6 + i), fi, static_cast<uint8_t>(6 + j)})) return result;
                    }
                }
                if (st.redeals < 2u) {
                    CfnState ns = st; uint8_t pool[52]{}; int plen = 0;
                    for (int t = 0; t < 18; ++t) while (ns.tLen[t] > 0) pool[plen++] = ns.tab[t][--ns.tLen[t]];
                    if (plen > 0) {
                        ++ns.redeals;
                        for (int t = 0; t < 18 && plen > 0; ++t) {
                            for (int k = 0; k < 3 && plen > 0; ++k) ns.tab[t][ns.tLen[t]++] = pool[--plen];
                        }
                        if (pushNext(ns, {SolverMove::Action::DrawStock, 0, 0, 6})) return result;
                    }
                }
            }
            result.statesExplored = states;
            result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
            return result;
        }
    }

    // -------------------------------------------------------------------------
    // Rainbow Fan: 2d, 0 Stock/Rotate (3 rots), 2..5 Up A->K, 6..9 Down K->A, 10..29 20 fans up/down suit
    // -------------------------------------------------------------------------
    if (initialBoard.activeGameDef().id == "rainbow_fan") {
        const auto& piles = initialBoard.piles();
        if (piles.size() >= 30u) {
            handled = true;
            auto enc = [](const Card& c) noexcept -> uint8_t { return static_cast<uint8_t>((static_cast<uint8_t>(c.suit) << 4) | static_cast<uint8_t>(c.rank)); };
            struct RbfState {
                uint8_t stk[44]{}, sLen{0}, rots{0};
                uint8_t fLen[8]{}, fSuit[8]{}, fCnt{0};
                uint8_t tab[20][14]{}, tLen[20]{};
            };
            RbfState init{};
            for (const auto& c : piles[0].cards) if (init.sLen < 44) init.stk[init.sLen++] = enc(c);
            for (int f = 0; f < 8; ++f) {
                init.fLen[f] = static_cast<uint8_t>(piles[2 + f].cards.size());
                init.fCnt += init.fLen[f];
                if (init.fLen[f] > 0) init.fSuit[f] = static_cast<uint8_t>(piles[2 + f].cards.back().suit);
            }
            for (int t = 0; t < 20; ++t) for (const auto& c : piles[10 + t].cards) if (init.tLen[t] < 14) init.tab[t][init.tLen[t]++] = enc(c);
            auto canFnd = [](const RbfState& s, uint8_t card) noexcept -> int {
                uint8_t su = card >> 4, r = card & 0xFu;
                for (int f = 0; f < 4; ++f) {
                    if (s.fLen[f] == 0) { if (r == 1u) return f; }
                    else if (s.fSuit[f] == su && r == s.fLen[f] + 1u) return f;
                }
                for (int f = 4; f < 8; ++f) {
                    if (s.fLen[f] == 0) { if (r == 13u) return f; }
                    else if (s.fSuit[f] == su && r == 13u - s.fLen[f]) return f;
                }
                return -1;
            };
            auto refill = [](RbfState& s) noexcept {
                for (int t = 0; t < 20 && s.sLen > 0; ++t) {
                    if (s.tLen[t] == 0) s.tab[t][s.tLen[t]++] = s.stk[--s.sLen];
                }
            };
            auto hashSt = [](const RbfState& s) noexcept -> uint64_t {
                uint64_t h = kFnvOffsetBasis;
                h = fnvMix(h, (uint64_t(s.fCnt) << 16) | (uint64_t(s.sLen) << 8) | s.rots);
                for (int t = 0; t < 20; ++t) {
                    h = fnvMix(h, 0xFF00ULL | s.tLen[t]);
                    if (s.tLen[t] > 0) h = fnvMix(h, s.tab[t][s.tLen[t] - 1]);
                }
                return h;
            };
            auto scoreSt = [](const RbfState& s) noexcept -> int {
                int sc = s.fCnt * 600 - s.sLen * 15 - s.rots * 90;
                for (int t = 0; t < 20; ++t) {
                    for (int k = 0; k + 1 < s.tLen[t]; ++k) {
                        uint8_t a = s.tab[t][k], b = s.tab[t][k + 1];
                        if ((a >> 4) == (b >> 4)) {
                            int d = static_cast<int>(a & 0xFu) - static_cast<int>(b & 0xFu);
                            if (d == 1 || d == -1) sc += 25;
                        }
                    }
                }
                return sc;
            };
            struct Node { RbfState st; uint32_t parent; SolverMove move; int score; };
            std::vector<Node> nodes; nodes.reserve(std::min<uint32_t>(maxStates, 65536u));
            nodes.push_back({init, UINT32_MAX, {}, scoreSt(init)});
            auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
            std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp); pq.push(0);
            FlatHashSet64 visited; visited.insert(hashSt(init));
            uint32_t states = 0;
            while (!pq.empty() && states < maxStates) {
                if ((states & 511u) == 0u && ((cancelSignal && cancelSignal->load(std::memory_order_relaxed)) || std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count() >= timeoutMs)) break;
                uint32_t cur = pq.top(); pq.pop(); ++states;
                const RbfState st = nodes[cur].st;
                auto pushNext = [&](const RbfState& ns, const SolverMove& mv) -> bool {
                    if (!visited.insert(hashSt(ns)).second) return false;
                    uint32_t nid = static_cast<uint32_t>(nodes.size()); nodes.push_back({ns, cur, mv, scoreSt(ns)});
                    if (ns.fCnt >= 104u) {
                        std::vector<SolverMove> path;
                        for (uint32_t u = nid; u != UINT32_MAX && nodes[u].parent != UINT32_MAX; u = nodes[u].parent) path.push_back(nodes[u].move);
                        std::reverse(path.begin(), path.end());
                        result.solved = true; result.moves = std::move(path); result.statesExplored = states;
                        result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                        return true;
                    }
                    pq.push(nid); return false;
                };
                bool dom = false;
                for (int t = 0; t < 20 && !dom; ++t) if (st.tLen[t] > 0) {
                    int ft = canFnd(st, st.tab[t][st.tLen[t] - 1]);
                    if (ft >= 0) {
                        RbfState ns = st; uint8_t fi = static_cast<uint8_t>(ns.tLen[t] - 1);
                        uint8_t c = ns.tab[t][--ns.tLen[t]];
                        if (ns.fLen[ft] == 0) ns.fSuit[ft] = c >> 4;
                        ++ns.fLen[ft]; ++ns.fCnt;
                        refill(ns);
                        if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(10 + t), fi, static_cast<uint8_t>(2 + ft)})) return result;
                        dom = true;
                    }
                }
                if (dom) continue;
                for (int i = 0; i < 20; ++i) if (st.tLen[i] > 0) {
                    uint8_t c = st.tab[i][st.tLen[i] - 1]; uint8_t su = c >> 4, r = c & 0xFu;
                    for (int j = 0; j < 20; ++j) if (i != j && st.tLen[j] > 0 && st.tLen[j] < 14) {
                        uint8_t top = st.tab[j][st.tLen[j] - 1];
                        if ((top >> 4) != su) continue;
                        int d = static_cast<int>(top & 0xFu) - static_cast<int>(r);
                        if (d != 1 && d != -1) continue;
                        RbfState ns = st; uint8_t fi = static_cast<uint8_t>(ns.tLen[i] - 1);
                        ns.tab[j][ns.tLen[j]++] = ns.tab[i][--ns.tLen[i]];
                        refill(ns);
                        if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(10 + i), fi, static_cast<uint8_t>(10 + j)})) return result;
                    }
                }
                if (st.rots < 3u) {
                    RbfState ns = st; bool moved = false;
                    for (int t = 0; t < 20; ++t) if (ns.tLen[t] > 1) {
                        uint8_t top = ns.tab[t][ns.tLen[t] - 1];
                        for (int k = ns.tLen[t] - 1; k > 0; --k) ns.tab[t][k] = ns.tab[t][k - 1];
                        ns.tab[t][0] = top;
                        moved = true;
                    }
                    if (moved) {
                        ++ns.rots;
                        if (pushNext(ns, {SolverMove::Action::DrawStock, 0, 0, 10})) return result;
                    }
                }
            }
            result.statesExplored = states;
            result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
            return result;
        }
    }

    // -------------------------------------------------------------------------
    // Castle Mount: 3d, 2..13 12 pre-seeded Ace Fnd, 14..25 12x12 open Tab (down any suit, pick same-suit runs)
    // -------------------------------------------------------------------------
    if (initialBoard.activeGameDef().id == "castle_mount") {
        const auto& piles = initialBoard.piles();
        if (piles.size() >= 26u) {
            handled = true;
            auto enc = [](const Card& c) noexcept -> uint8_t { return static_cast<uint8_t>((static_cast<uint8_t>(c.suit) << 4) | static_cast<uint8_t>(c.rank)); };
            struct CmntState {
                uint8_t fLen[12]{}, fSuit[12]{}, fCnt{0};
                uint8_t tab[12][26]{}, tLen[12]{};
            };
            CmntState init{};
            for (int f = 0; f < 12; ++f) {
                init.fLen[f] = static_cast<uint8_t>(piles[2 + f].cards.size());
                init.fCnt += init.fLen[f];
                if (init.fLen[f] > 0) init.fSuit[f] = static_cast<uint8_t>(piles[2 + f].cards.back().suit);
            }
            for (int t = 0; t < 12; ++t) for (const auto& c : piles[14 + t].cards) if (init.tLen[t] < 26) init.tab[t][init.tLen[t]++] = enc(c);
            auto canFnd = [](const CmntState& s, uint8_t card) noexcept -> int {
                uint8_t su = card >> 4, r = card & 0xFu;
                for (int f = 0; f < 12; ++f) {
                    if (s.fLen[f] > 0 && s.fLen[f] < 13 && s.fSuit[f] == su && r == s.fLen[f] + 1u) return f;
                }
                return -1;
            };
            auto hashSt = [](const CmntState& s) noexcept -> uint64_t {
                uint64_t h = kFnvOffsetBasis;
                h = fnvMix(h, s.fCnt);
                for (int t = 0; t < 12; ++t) {
                    h = fnvMix(h, 0xFF00ULL | s.tLen[t]);
                    for (int k = 0; k < s.tLen[t]; ++k) h = fnvMix(h, s.tab[t][k]);
                }
                return h;
            };
            auto scoreSt = [](const CmntState& s) noexcept -> int {
                int sc = s.fCnt * 650;
                for (int t = 0; t < 12; ++t) {
                    if (s.tLen[t] == 0) { sc += 160; continue; }
                    for (int k = 0; k + 1 < s.tLen[t]; ++k) {
                        uint8_t a = s.tab[t][k], b = s.tab[t][k + 1];
                        if ((a & 0xFu) == (b & 0xFu) + 1u) sc += ((a >> 4) == (b >> 4)) ? 45 : 8;
                    }
                }
                return sc;
            };
            struct Node { CmntState st; uint32_t parent; SolverMove move; int score; };
            std::vector<Node> nodes; nodes.reserve(std::min<uint32_t>(maxStates, 65536u));
            nodes.push_back({init, UINT32_MAX, {}, scoreSt(init)});
            auto cmp = [&](uint32_t a, uint32_t b) { return nodes[a].score < nodes[b].score; };
            std::priority_queue<uint32_t, std::vector<uint32_t>, decltype(cmp)> pq(cmp); pq.push(0);
            FlatHashSet64 visited; visited.insert(hashSt(init));
            uint32_t states = 0;
            while (!pq.empty() && states < maxStates) {
                if ((states & 511u) == 0u && ((cancelSignal && cancelSignal->load(std::memory_order_relaxed)) || std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count() >= timeoutMs)) break;
                uint32_t cur = pq.top(); pq.pop(); ++states;
                const CmntState st = nodes[cur].st;
                auto pushNext = [&](const CmntState& ns, const SolverMove& mv) -> bool {
                    if (!visited.insert(hashSt(ns)).second) return false;
                    uint32_t nid = static_cast<uint32_t>(nodes.size()); nodes.push_back({ns, cur, mv, scoreSt(ns)});
                    if (ns.fCnt >= 156u) {
                        std::vector<SolverMove> path;
                        for (uint32_t u = nid; u != UINT32_MAX && nodes[u].parent != UINT32_MAX; u = nodes[u].parent) path.push_back(nodes[u].move);
                        std::reverse(path.begin(), path.end());
                        result.solved = true; result.moves = std::move(path); result.statesExplored = states;
                        result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
                        return true;
                    }
                    pq.push(nid); return false;
                };
                bool dom = false;
                for (int t = 0; t < 12 && !dom; ++t) if (st.tLen[t] > 0) {
                    int ft = canFnd(st, st.tab[t][st.tLen[t] - 1]);
                    if (ft >= 0) {
                        CmntState ns = st; uint8_t fi = static_cast<uint8_t>(ns.tLen[t] - 1);
                        --ns.tLen[t]; ++ns.fLen[ft]; ++ns.fCnt;
                        if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(14 + t), fi, static_cast<uint8_t>(2 + ft)})) return result;
                        dom = true;
                    }
                }
                if (dom) continue;
                int firstEmpty = -1;
                for (int t = 0; t < 12; ++t) if (st.tLen[t] == 0) { firstEmpty = t; break; }
                for (int i = 0; i < 12; ++i) if (st.tLen[i] > 0) {
                    int runStart = st.tLen[i] - 1;
                    while (runStart > 0) {
                        uint8_t a = st.tab[i][runStart - 1], b = st.tab[i][runStart];
                        if ((a >> 4) == (b >> 4) && (a & 0xFu) == (b & 0xFu) + 1u) --runStart;
                        else break;
                    }
                    for (int idx = st.tLen[i] - 1; idx >= runStart; --idx) {
                        int cnt = st.tLen[i] - idx;
                        uint8_t lead = st.tab[i][idx];
                        for (int j = 0; j < 12; ++j) if (i != j && st.tLen[j] + cnt <= 26) {
                            if (st.tLen[j] == 0) {
                                if (j != firstEmpty || idx == 0) continue;
                            } else {
                                if ((st.tab[j][st.tLen[j] - 1] & 0xFu) != (lead & 0xFu) + 1u) continue;
                            }
                            CmntState ns = st;
                            for (int k = 0; k < cnt; ++k) ns.tab[j][ns.tLen[j]++] = st.tab[i][idx + k];
                            ns.tLen[i] = static_cast<uint8_t>(idx);
                            if (pushNext(ns, {SolverMove::Action::MoveCards, static_cast<uint8_t>(14 + i), static_cast<uint8_t>(idx), static_cast<uint8_t>(14 + j)})) return result;
                        }
                    }
                }
            }
            result.statesExplored = states;
            result.solveTimeMs = std::chrono::duration<float, std::milli>(std::chrono::high_resolution_clock::now() - startTime).count();
            return result;
        }
    }

    handled = false;
    return result;
}

} // namespace

bool trySolveSpecializedBoard(
    const SolitaireBoard& initialBoard,
    uint32_t maxStates,
    float timeoutMs,
    std::atomic<bool>* cancelSignal,
    SolveResult& outResult
) {
    bool handled = false;
    SolveResult res = dispatchSpecialized(initialBoard, maxStates, timeoutMs, cancelSignal, handled);
    if (handled) {
        outResult = std::move(res);
        return true;
    }
    return false;
}

} // namespace solengine::solver_detail