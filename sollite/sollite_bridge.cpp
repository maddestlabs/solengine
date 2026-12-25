#include "solengine/solitaire_board.hpp"
#include "solengine/solitaire_solver.hpp"
#include "solengine/eats_package_loader.hpp"
#include "solengine/game_definition.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <sstream>
#include <string>
#include <vector>

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#define SOLLITE_API extern "C" EMSCRIPTEN_KEEPALIVE
#else
#define SOLLITE_API extern "C"
#endif

namespace {

using namespace solengine;

SolitaireBoard g_board;
bool g_initialized = false;
std::string g_lastError;
std::string g_hudJson;
std::string g_docJson;

// Cached SolitaireSolver plan for SolLite's attract/demo auto-play
std::vector<SolverMove> g_demoPlan;
size_t g_demoPlanIdx = 0;
bool g_demoPlanSolved = false;
int g_demoSolveAttempts = 0;

void clearDemoPlan() {
    g_demoPlan.clear();
    g_demoPlanIdx = 0;
    g_demoPlanSolved = false;
    g_demoSolveAttempts = 0;
}

bool executeDemoSolverMove(const SolverMove& m) {
    g_board.clearHint();
    if (m.action == SolverMove::Action::DrawStock) {
        return g_board.drawFromStock();
    }
    if (m.action == SolverMove::Action::PairPyramid) {
        return g_board.executePyramidPair(m.fromPile, m.secondFromPile, m.toPile);
    }
    if (m.action == SolverMove::Action::ClickCard) {
        return g_board.smartMove(m.fromPile, m.cardIndex);
    }
    if (m.action == SolverMove::Action::CardAction) {
        return g_board.invokeCardAction(m.actionId);
    }
    return g_board.executeMove(m.fromPile, m.cardIndex, m.toPile, true);
}

// Flat zero-copy frame buffer read directly via Module.HEAPF32 in JS.
// Header (16 floats):
//   [0]  cardW
//   [1]  cardH
//   [2]  pileCount
//   [3]  cardCount
//   [4]  score
//   [5]  moveCount
//   [6]  elapsedSeconds
//   [7]  gameStatus (0=Playing, 1=Victory, 2=Defeat)
//   [8]  canAutoFinish (0 or 1)
//   [9]  canUndo (0 or 1)
//   [10] canRedo (0 or 1)
//   [11] hintValid (0 or 1)
//   [12] hintFromPile
//   [13] hintCardIndex
//   [14] hintToPile
//   [15] selectedPile (-1 if none)
//
// Per Pile (7 floats each, starting at offset 16):
//   [0] type (0=Stock,1=Waste,2=Foundation,3=Tableau,4=FreeCell)
//   [1] showSlot (0 or 1)
//   [2] x
//   [3] y
//   [4] angle
//   [5] zIndex
//   [6] cardCount
//
// Per Card (14 floats each, starting at offset 16 + pileCount * 7):
//   [0]  pileIdx
//   [1]  cardIdx
//   [2]  id
//   [3]  suit (0=S,1=H,2=D,3=C)
//   [4]  rank (1..13)
//   [5]  faceUp (0 or 1)
//   [6]  x
//   [7]  y
//   [8]  angle
//   [9]  flipAngle
//   [10] elevation
//   [11] zOrder (pile.zIndex * 1000 + cardIdx)
//   [12] blocked (0 or 1)
//   [13] flags (bit 0 = enshadedGlow, bit 1 = animDelayed/hidden, bit 2 = isJoker)
std::vector<float> g_frameBuf;

// Sound event buffer: pairs of [kind, pan] where kind:
//   0 = Deal (pan in [-1, 1])
//   1 = MatchCollect (pan = 0)
//   2 = FlipDown (pan = 0)
std::vector<float> g_soundBuf;

std::string jsonEscape(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (unsigned char c : s) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned>(c));
                    out += buf;
                } else {
                    out.push_back(static_cast<char>(c));
                }
                break;
        }
    }
    return out;
}

bool isBoardAnimating() {
    if (g_board.isInputLocked() || g_board.hasPendingFoundationSweep()) {
        return true;
    }
    for (const auto& pile : g_board.piles()) {
        for (const auto& c : pile.cards) {
            if (c.animDelaySec > 0.001f) return true;
            if (std::fabs(c.x - c.targetX) > 0.25f || std::fabs(c.y - c.targetY) > 0.25f) return true;
            if (std::fabs(c.vx) > 0.5f || std::fabs(c.vy) > 0.5f) return true;
            if (std::fabs(c.elevation - c.targetElevation) > 0.1f) return true;
            if (std::fabs(c.angle - c.targetAngle) > 0.002f) return true;
            const float targetFlip = c.faceUp ? 0.0f : 3.14159265f;
            if (std::fabs(c.flipAngle - targetFlip) > 0.01f) return true;
        }
    }
    for (const auto& b : g_board.blackboard().badges) {
        if (b.floatDurationSec > 0.0f && b.ageSec < b.floatDurationSec) return true;
    }
    return false;
}

} // namespace

SOLLITE_API void sollite_init() {
    if (g_initialized) return;
    // Registers built-in variants (Klondike, FreeCell, Spider, Golf) without touching filesystem.
    GameRegistry::instance();
    g_board.setCardDeviation(0.5f);
    g_initialized = true;
}

SOLLITE_API int sollite_load_eats(const char* source, const char* virtualPath) {
    sollite_init();
    g_lastError.clear();
    if (!source) {
        g_lastError = "Null source";
        return 0;
    }
    EatsLoadResult res;
    std::string path = virtualPath ? std::string(virtualPath) : std::string("game.eats");
    bool ok = EatsPackageLoader::loadSource(std::string(source), path, res, nullptr);
    if (!ok) {
        g_lastError = res.error;
        return 0;
    }
    return static_cast<int>(res.gameIds.size());
}

SOLLITE_API uint32_t sollite_get_game_demo_seed(const char* gameId) {
    sollite_init();
    if (!gameId) return 2026u;
    const SolitaireGameDef* def = GameRegistry::instance().findById(std::string(gameId));
    if (!def) return 2026u;
    if (def->demoSeed != 0u) return def->demoSeed;
    if (!def->demoSeeds.empty()) return def->demoSeeds[0];
    return 2026u;
}

SOLLITE_API uint32_t sollite_get_game_demo_seed_at(const char* gameId, int idx) {
    sollite_init();
    if (!gameId) return 2026u;
    const SolitaireGameDef* def = GameRegistry::instance().findById(std::string(gameId));
    if (!def) return 2026u;
    if (!def->demoSeeds.empty()) {
        size_t i = static_cast<size_t>(idx < 0 ? 0 : idx) % def->demoSeeds.size();
        return def->demoSeeds[i];
    }
    if (def->demoSeed != 0u) return def->demoSeed + static_cast<uint32_t>(idx < 0 ? 0 : idx);
    return 2026u + static_cast<uint32_t>(idx < 0 ? 0 : idx);
}

SOLLITE_API int sollite_demo_step() {
    if (g_board.gameStatus() != GameStatus::Playing) {
        return 0;
    }
    // 1. Scripted games with an explicit on_demo_step hook
    if (g_board.hasScriptDemoStep()) {
        return g_board.executeDemoStep() ? 1 : 0;
    }
    // 2. Continue replaying an active SolitaireSolver plan before auto-finish can hijack it
    if (g_demoPlanIdx < g_demoPlan.size()) {
        const SolverMove mv = g_demoPlan[g_demoPlanIdx++];
        if (executeDemoSolverMove(mv)) {
            return 1;
        }
        // Plan diverged — reset and allow a fresh solve
        g_demoPlan.clear();
        g_demoPlanIdx = 0;
        g_demoPlanSolved = false;
    }
    // 3. Auto-finish cascade when all remaining cards are genuinely unblocked and monotonic
    if (g_board.canAutoFinish()) {
        return g_board.stepAutoFoundation() ? 1 : 0;
    }
    // 4. Core SolEngine SolitaireSolver (bounded synchronous WASM budget, cached per deal)
    if (g_board.activeGameDef().supportsSolver) {
        constexpr int kMaxSolveAttempts = 6;
        if (!g_demoPlanSolved && g_demoSolveAttempts < kMaxSolveAttempts) {
            ++g_demoSolveAttempts;
            SolitaireBoard boardCopy = g_board;
            const uint32_t maxStates = (boardCopy.activeGameDef().decks >= 2) ? 35000u : 15000u;
            const float timeoutMs = 600.0f;
            SolitaireSolver solver;
            SolveResult res = solver.solve(boardCopy, maxStates, timeoutMs, nullptr);
            if (!res.moves.empty()) {
                g_demoPlan = std::move(res.moves);
                g_demoPlanIdx = 0;
                g_demoPlanSolved = res.solved;
                const SolverMove mv = g_demoPlan[g_demoPlanIdx++];
                if (executeDemoSolverMove(mv)) {
                    return 1;
                }
            }
        }
    }
    return 0;
}

SOLLITE_API int sollite_new_deal(const char* gameId, uint32_t seed, int instant) {
    sollite_init();
    g_lastError.clear();
    clearDemoPlan();
    std::string id = gameId ? std::string(gameId) : std::string("klondike_draw_1");
    const SolitaireGameDef* def = GameRegistry::instance().findById(id);
    if (!def) {
        // Fallback to Klondike Draw 1 if requested ID isn't registered yet
        g_lastError = "Game not found: " + id;
        g_board.newDeal(seed, GameVariant::KlondikeDraw1);
        g_board.computeLayout(g_board.viewportWidth(), g_board.viewportHeight(), true);
        if (!instant) g_board.triggerDealAnimation();
        return 0;
    }
    g_board.newDeal(seed, *def);
    g_board.computeLayout(g_board.viewportWidth(), g_board.viewportHeight(), true);
    if (!instant) g_board.triggerDealAnimation();
    return 1;
}

SOLLITE_API void sollite_restart_deal() {
    clearDemoPlan();
    g_board.restartDeal();
    g_board.computeLayout(g_board.viewportWidth(), g_board.viewportHeight(), true);
    g_board.triggerDealAnimation();
}

SOLLITE_API void sollite_set_viewport(float w, float h,
                                      float safeTop, float safeRight,
                                      float safeBottom, float safeLeft) {
    if (w < 100.0f) w = 100.0f;
    if (h < 100.0f) h = 100.0f;
    g_board.setSafeAreaInsets(safeTop, safeRight, safeBottom, safeLeft);
    g_board.computeLayout(w, h, false);
}

SOLLITE_API int sollite_tick(float dt) {
    if (dt < 0.0f) dt = 0.0f;
    if (dt > 0.05f) dt = 0.05f;
    g_board.updateAnimations(dt);

    int flags = 0;
    if (isBoardAnimating()) flags |= 1;
    const GameStatus st = g_board.gameStatus();
    if (st == GameStatus::Victory) flags |= 8;
    if (st == GameStatus::Defeat) flags |= 16;
    if (g_board.canAutoFinish()) flags |= 32;
    return flags;
}

SOLLITE_API int sollite_pack_frame() {
    const auto& piles = g_board.piles();
    size_t totalCards = 0;
    for (const auto& p : piles) totalCards += p.cards.size();

    const size_t totalFloats = 16 + piles.size() * 7 + totalCards * 14;
    g_frameBuf.resize(totalFloats);
    float* out = g_frameBuf.data();

    const GameStatus st = g_board.gameStatus();
    const bool canUndo = !g_board.undoStack().empty() || !g_board.txUndoStack().empty();
    const bool canRedo = !g_board.redoStack().empty() || !g_board.txRedoStack().empty();
    const auto& hint = g_board.activeHint();

    out[0]  = g_board.cardWidth();
    out[1]  = g_board.cardHeight();
    out[2]  = static_cast<float>(piles.size());
    out[3]  = static_cast<float>(totalCards);
    out[4]  = static_cast<float>(g_board.score());
    out[5]  = static_cast<float>(g_board.moveCount());
    out[6]  = g_board.elapsedSeconds();
    out[7]  = static_cast<float>(static_cast<uint8_t>(st));
    out[8]  = g_board.canAutoFinish() ? 1.0f : 0.0f;
    out[9]  = canUndo ? 1.0f : 0.0f;
    out[10] = canRedo ? 1.0f : 0.0f;
    out[11] = hint.valid ? 1.0f : 0.0f;
    out[12] = static_cast<float>(hint.fromPile);
    out[13] = static_cast<float>(hint.cardIndex);
    out[14] = static_cast<float>(hint.toPile);
    out[15] = static_cast<float>(g_board.selectedPile());

    size_t off = 16;
    for (const auto& p : piles) {
        out[off + 0] = static_cast<float>(static_cast<uint8_t>(p.type));
        out[off + 1] = p.showSlot ? 1.0f : 0.0f;
        out[off + 2] = p.x;
        out[off + 3] = p.y;
        out[off + 4] = p.angle;
        out[off + 5] = static_cast<float>(p.zIndex);
        out[off + 6] = static_cast<float>(p.cards.size());
        off += 7;
    }

    for (size_t pi = 0; pi < piles.size(); ++pi) {
        const auto& p = piles[pi];
        for (size_t ci = 0; ci < p.cards.size(); ++ci) {
            const auto& c = p.cards[ci];
            const bool blocked = g_board.isCardBlocked(pi, ci);
            uint32_t cflags = 0;
            if (c.enshadedGlow) cflags |= 1u;
            if (c.animDelaySec > 0.001f) cflags |= 2u;
            if (c.hasTag("joker")) cflags |= 4u;

            out[off + 0]  = static_cast<float>(pi);
            out[off + 1]  = static_cast<float>(ci);
            out[off + 2]  = static_cast<float>(c.id);
            out[off + 3]  = static_cast<float>(static_cast<uint8_t>(c.suit));
            out[off + 4]  = static_cast<float>(static_cast<uint8_t>(c.rank));
            out[off + 5]  = c.faceUp ? 1.0f : 0.0f;
            out[off + 6]  = c.x;
            out[off + 7]  = c.y;
            out[off + 8]  = c.angle;
            out[off + 9]  = c.flipAngle;
            out[off + 10] = c.elevation;
            out[off + 11] = static_cast<float>(p.zIndex * 1000 + static_cast<int32_t>(ci));
            out[off + 12] = blocked ? 1.0f : 0.0f;
            out[off + 13] = static_cast<float>(cflags);
            off += 14;
        }
    }

    return static_cast<int>(totalFloats);
}

SOLLITE_API const float* sollite_frame_ptr() {
    return g_frameBuf.data();
}

SOLLITE_API int sollite_frame_len() {
    return static_cast<int>(g_frameBuf.size());
}

SOLLITE_API const char* sollite_get_hud_json() {
    const auto& bb = g_board.blackboard();
    std::ostringstream os;
    os << "{\"stats\":[";
    bool first = true;
    for (const auto& k : bb.hudStats) {
        if (!first) os << ",";
        first = false;
        os << "{\"k\":\"" << jsonEscape(k) << "\",\"v\":\"";
        auto sit = bb.strStats.find(k);
        if (sit != bb.strStats.end()) {
            os << jsonEscape(sit->second);
        } else {
            os << bb.getInt(k, 0);
        }
        os << "\"}";
    }
    os << "],\"widgets\":[";
    for (size_t i = 0; i < bb.widgetCards.size(); ++i) {
        if (i > 0) os << ",";
        const auto& w = bb.widgetCards[i];
        os << "{\"id\":\"" << jsonEscape(w.id)
           << "\",\"title\":\"" << jsonEscape(w.title)
           << "\",\"anchor\":\"" << jsonEscape(w.anchor)
           << "\",\"x\":" << w.x << ",\"y\":" << w.y
           << ",\"w\":" << w.w << ",\"h\":" << w.h
           << ",\"rows\":[";
        for (size_t j = 0; j < w.rows.size(); ++j) {
            if (j > 0) os << ",";
            const auto& r = w.rows[j];
            os << "{\"kind\":" << static_cast<int>(r.kind)
               << ",\"label\":\"" << jsonEscape(r.label)
               << "\",\"value\":\"" << jsonEscape(r.value)
               << "\",\"actionId\":\"" << jsonEscape(r.actionId)
               << "\",\"barVal\":" << r.barVal
               << ",\"barMax\":" << r.barMax
               << ",\"active\":" << (r.active ? "true" : "false") << "}";
        }
        os << "]}";
    }
    os << "],\"badges\":[";
    for (size_t i = 0; i < bb.badges.size(); ++i) {
        if (i > 0) os << ",";
        const auto& b = bb.badges[i];
        os << "{\"id\":\"" << jsonEscape(b.id)
           << "\",\"anchor\":\"" << jsonEscape(b.anchor)
           << "\",\"zoneIdx\":" << b.zoneIdx
           << ",\"x\":" << b.x << ",\"y\":" << b.y
           << ",\"text\":\"" << jsonEscape(b.text)
           << "\",\"highlight\":" << (b.highlight ? "true" : "false")
           << ",\"floatDur\":" << b.floatDurationSec
           << ",\"age\":" << b.ageSec << "}";
    }
    os << "],\"zoneHighlights\":[";
    for (size_t i = 0; i < bb.zoneHighlights.size(); ++i) {
        if (i > 0) os << ",";
        const auto& h = bb.zoneHighlights[i];
        os << "{\"zoneIdx\":" << h.zoneIdx
           << ",\"style\":" << static_cast<int>(h.style)
           << ",\"pulse\":" << (h.pulse ? "true" : "false") << "}";
    }
    os << "]}";
    g_hudJson = os.str();
    return g_hudJson.c_str();
}

SOLLITE_API const char* sollite_get_doc_json() {
    const auto& doc = g_board.docManifest();
    const auto& def = g_board.activeGameDef();
    std::ostringstream os;
    os << "{\"id\":\"" << jsonEscape(def.id)
       << "\",\"name\":\"" << jsonEscape(def.name)
       << "\",\"family\":\"" << jsonEscape(def.family)
       << "\",\"description\":\"" << jsonEscape(def.description)
       << "\",\"winGoal\":\"" << jsonEscape(doc.winGoal)
       << "\",\"loseGoal\":\"" << jsonEscape(doc.loseGoal)
       << "\",\"victoryTitle\":\"" << jsonEscape(doc.victoryTitle)
       << "\",\"victorySubtitle\":\"" << jsonEscape(doc.victorySubtitle)
       << "\",\"defeatTitle\":\"" << jsonEscape(doc.defeatTitle)
       << "\",\"defeatSubtitle\":\"" << jsonEscape(doc.defeatSubtitle)
       << "\",\"timeLabel\":\"" << jsonEscape(doc.timeLabel)
       << "\",\"chanceLabel\":\"" << jsonEscape(doc.chanceLabel)
       << "\",\"skillLabel\":\"" << jsonEscape(doc.skillLabel)
       << "\",\"rules\":[";
    for (size_t i = 0; i < doc.rules.size(); ++i) {
        if (i > 0) os << ",";
        os << "{\"title\":\"" << jsonEscape(doc.rules[i].title) << "\",\"bullets\":[";
        for (size_t j = 0; j < doc.rules[i].bullets.size(); ++j) {
            if (j > 0) os << ",";
            os << "\"" << jsonEscape(doc.rules[i].bullets[j]) << "\"";
        }
        os << "]}";
    }
    os << "],\"zones\":[";
    for (size_t i = 0; i < doc.zones.size(); ++i) {
        if (i > 0) os << ",";
        os << "{\"title\":\"" << jsonEscape(doc.zones[i].title)
           << "\",\"description\":\"" << jsonEscape(doc.zones[i].description) << "\"}";
    }
    os << "]}";
    g_docJson = os.str();
    return g_docJson.c_str();
}

SOLLITE_API int sollite_hit_test(float x, float y) {
    int pileIdx = -1;
    int cardIdx = -1;
    if (!g_board.hitTestCard(x, y, pileIdx, cardIdx)) {
        return -1;
    }
    if (pileIdx < 0) return -1;
    int encodedCard = (cardIdx < 0) ? 0xFFFF : (cardIdx & 0xFFFF);
    return (pileIdx << 16) | encodedCard;
}

SOLLITE_API int sollite_can_pick(int pileIdx, int cardIdx) {
    const auto& piles = g_board.piles();
    if (pileIdx < 0 || static_cast<size_t>(pileIdx) >= piles.size()) return 0;
    const auto& p = piles[static_cast<size_t>(pileIdx)];
    if (cardIdx < 0 || static_cast<size_t>(cardIdx) >= p.cards.size()) return 0;
    if (p.type == PileType::Stock) return 0;
    if (!p.allowPick) return 0;
    if (!p.cards[static_cast<size_t>(cardIdx)].faceUp) return 0;
    if (g_board.isCardBlocked(static_cast<size_t>(pileIdx), static_cast<size_t>(cardIdx))) return 0;
    if (g_board.hasScriptCanPick()) {
        return g_board.canPickScriptCard(static_cast<uint8_t>(pileIdx), static_cast<size_t>(cardIdx)) ? 1 : 0;
    }
    return 1;
}

SOLLITE_API int sollite_can_drop(int fromPile, int startCardIdx, int toPile) {
    if (fromPile < 0 || startCardIdx < 0 || toPile < 0) return 0;
    return g_board.canMoveCards(static_cast<uint8_t>(fromPile),
                                static_cast<size_t>(startCardIdx),
                                static_cast<uint8_t>(toPile)) ? 1 : 0;
}

SOLLITE_API int sollite_find_drop_pile(int fromPile, int startCardIdx, float dropCx, float dropCy) {
    if (fromPile < 0 || startCardIdx < 0) return -1;
    return g_board.findBestDropPile(static_cast<uint8_t>(fromPile),
                                    static_cast<size_t>(startCardIdx),
                                    dropCx, dropCy);
}

SOLLITE_API int sollite_execute_move(int fromPile, int startCardIdx, int toPile) {
    if (fromPile < 0 || startCardIdx < 0 || toPile < 0) return 0;
    return g_board.executeMove(static_cast<uint8_t>(fromPile),
                               static_cast<size_t>(startCardIdx),
                               static_cast<uint8_t>(toPile), true) ? 1 : 0;
}

SOLLITE_API int sollite_execute_card_target(int fromPile, int fromCardIdx, int toPile, int toCardIdx) {
    if (fromPile < 0 || fromCardIdx < 0 || toPile < 0 || toCardIdx < 0) return 0;
    return g_board.executeCardTarget(static_cast<uint8_t>(fromPile),
                                     static_cast<size_t>(fromCardIdx),
                                     static_cast<uint8_t>(toPile),
                                     static_cast<size_t>(toCardIdx), true) ? 1 : 0;
}

SOLLITE_API int sollite_smart_move(int fromPile, int startCardIdx) {
    if (fromPile < 0 || startCardIdx < 0) return 0;
    return g_board.smartMove(static_cast<uint8_t>(fromPile),
                             static_cast<size_t>(startCardIdx)) ? 1 : 0;
}

SOLLITE_API int sollite_click_stock() {
    return g_board.drawFromStock() ? 1 : 0;
}

SOLLITE_API int sollite_undo() {
    return g_board.undo() ? 1 : 0;
}

SOLLITE_API int sollite_redo() {
    return g_board.redo() ? 1 : 0;
}

SOLLITE_API int sollite_hint() {
    auto h = g_board.findBestHint();
    return h.valid ? 1 : 0;
}

SOLLITE_API void sollite_clear_hint() {
    g_board.clearHint();
}

SOLLITE_API int sollite_step_auto_finish() {
    return g_board.stepAutoFoundation() ? 1 : 0;
}

SOLLITE_API int sollite_invoke_action(const char* actionId) {
    if (!actionId) return 0;
    std::string engineAction;
    return g_board.invokeCardAction(std::string(actionId), &engineAction) ? 1 : 0;
}

SOLLITE_API int sollite_consume_sounds() {
    g_soundBuf.clear();
    float pans[32];
    uint8_t nPans = g_board.consumePendingDealPans(pans, 32);
    for (uint8_t i = 0; i < nPans; ++i) {
        g_soundBuf.push_back(0.0f); // Deal
        g_soundBuf.push_back(pans[i]);
    }
    SolitaireBoard::BoardSoundKind kinds[16];
    uint8_t nKinds = g_board.consumePendingBoardSounds(kinds, 16);
    for (uint8_t i = 0; i < nKinds; ++i) {
        g_soundBuf.push_back(kinds[i] == SolitaireBoard::BoardSoundKind::MatchCollect ? 1.0f : 2.0f);
        g_soundBuf.push_back(0.0f);
    }
    return static_cast<int>(g_soundBuf.size() / 2);
}

SOLLITE_API const float* sollite_sound_ptr() {
    return g_soundBuf.data();
}

SOLLITE_API int sollite_is_card_blocked(int pileIdx, int cardIdx) {
    if (pileIdx < 0 || cardIdx < 0) return 0;
    return g_board.isCardBlocked(static_cast<size_t>(pileIdx), static_cast<size_t>(cardIdx)) ? 1 : 0;
}

SOLLITE_API const char* sollite_get_last_error() {
    return g_lastError.c_str();
}
