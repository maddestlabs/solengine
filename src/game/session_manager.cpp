#include "solengine/session_manager.hpp"
#include "solengine/solitaire_board.hpp"
#include "solengine/json_parser.hpp"
#include <fstream>
#include <sstream>
#include <filesystem>
#include <iostream>

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#endif

namespace solengine {

SessionManager& SessionManager::instance() {
    static SessionManager sInstance;
    return sInstance;
}

std::string SessionManager::getSessionFilePath() const {
#if defined(_WIN32)
    const char* appData = std::getenv("APPDATA");
    if (appData && *appData) {
        std::filesystem::path p(appData);
        std::filesystem::path newP = p / "SolEngine" / "session.json";
        std::filesystem::path oldP = p / "SolEnshaded" / "session.json";
        if (!std::filesystem::exists(newP) && std::filesystem::exists(oldP)) {
            return oldP.string();
        }
        return newP.string();
    }
#elif !defined(__EMSCRIPTEN__)
    const char* home = std::getenv("HOME");
    if (home && *home) {
        std::filesystem::path p(home);
        std::filesystem::path newP = p / ".config" / "solengine" / "session.json";
        std::filesystem::path oldP = p / ".config" / "solenshaded" / "session.json";
        if (!std::filesystem::exists(newP) && std::filesystem::exists(oldP)) {
            return oldP.string();
        }
        return newP.string();
    }
#endif
    return "session.json";
}

bool SessionManager::hasSavedSession() const {
#if defined(__EMSCRIPTEN__)
    int exists = MAIN_THREAD_EM_ASM_INT({
        try {
            var s = localStorage.getItem("solengine_session") || localStorage.getItem("solenshaded_session");
            return (s && s.length > 10) ? 1 : 0;
        } catch (e) {
            return 0;
        }
    });
    return exists != 0;
#else
    std::string path = getSessionFilePath();
    return std::filesystem::exists(path);
#endif
}

void SessionManager::clearSession() {
#if defined(__EMSCRIPTEN__)
    MAIN_THREAD_EM_ASM({
        try {
            localStorage.removeItem("solengine_session"); localStorage.removeItem("solenshaded_session");
        } catch (e) {}
    });
#else
    std::string path = getSessionFilePath();
    try {
        if (std::filesystem::exists(path)) {
            std::filesystem::remove(path);
        }
    } catch (...) {}
#endif
}

bool SessionManager::saveSession(const SolitaireBoard& board) {
    if (board.isVictory()) {
        clearSession();
        return true;
    }

    json::Object root;
    root["version"] = 2;
    root["seed"] = static_cast<double>(board.seed());
    root["rngState"] = static_cast<double>(board.rngState());
    root["variant"] = static_cast<int>(board.variant());
    root["gameId"] = board.activeGameDef().id;
    root["score"] = static_cast<double>(board.score());
    root["moveCount"] = static_cast<double>(board.moveCount());
    root["elapsedSeconds"] = static_cast<double>(board.elapsedSeconds());
    root["viewportW"] = static_cast<double>(board.viewportWidth());
    root["viewportH"] = static_cast<double>(board.viewportHeight());

    // Serialize piles
    json::Array pilesArr;
    for (const auto& pile : board.piles()) {
        json::Object pObj;
        pObj["type"] = static_cast<int>(pile.type);
        pObj["index"] = static_cast<int>(pile.index);
        if (board.isSandbox()) {
            pObj["x"] = static_cast<double>(pile.x);
            pObj["y"] = static_cast<double>(pile.y);
            pObj["angle"] = static_cast<double>(pile.angle);
            pObj["zIndex"] = static_cast<int>(pile.zIndex);
            pObj["fanDirX"] = static_cast<double>(pile.fanDirX);
            pObj["fanDirY"] = static_cast<double>(pile.fanDirY);
            pObj["customFanStepDown"] = static_cast<double>(pile.customFanStepDown);
            pObj["customFanStepUp"] = static_cast<double>(pile.customFanStepUp);
            pObj["showSlot"] = pile.showSlot;
            if (!pile.role.empty()) {
                pObj["role"] = pile.role;
            }
        }

        json::Array cardsArr;
        for (const auto& c : pile.cards) {
            json::Object cObj;
            cObj["id"] = static_cast<int>(c.id);
            cObj["suit"] = static_cast<int>(c.suit);
            cObj["rank"] = static_cast<int>(c.rank);
            cObj["faceUp"] = c.faceUp;
            if (!c.stats.empty()) {
                json::Object stObj;
                for (const auto& [k, v] : c.stats) {
                    stObj[k] = static_cast<int>(v);
                }
                cObj["stats"] = stObj;
            }
            if (!c.tags.empty()) {
                json::Array tgArr;
                for (const auto& t : c.tags) {
                    tgArr.push_back(json::Value{t});
                }
                cObj["tags"] = tgArr;
            }
            cardsArr.push_back(json::Value{cObj});
        }
        pObj["cards"] = cardsArr;
        pilesArr.push_back(json::Value{pObj});
    }
    root["piles"] = pilesArr;

    // Serialize blackboard (RPG stats, widget stat cards, zone badges)
    const auto& bb = board.blackboard();
    if (!bb.intStats.empty() || !bb.strStats.empty() || !bb.hudStats.empty() ||
        !bb.widgetCards.empty() || !bb.badges.empty() || !bb.zoneHighlights.empty() || std::abs(bb.cardBadgeScale - 1.0f) > 0.001f) {
        json::Object bbObj;
        if (std::abs(bb.cardBadgeScale - 1.0f) > 0.001f) {
            bbObj["cardBadgeScale"] = bb.cardBadgeScale;
        }
        if (!bb.intStats.empty()) {
            json::Object intObj;
            for (const auto& [k, v] : bb.intStats) intObj[k] = static_cast<int>(v);
            bbObj["intStats"] = intObj;
        }
        if (!bb.strStats.empty()) {
            json::Object strObj;
            for (const auto& [k, v] : bb.strStats) strObj[k] = v;
            bbObj["strStats"] = strObj;
        }
        if (!bb.hudStats.empty()) {
            json::Array hudArr;
            for (const auto& k : bb.hudStats) hudArr.push_back(json::Value{k});
            bbObj["hudStats"] = hudArr;
        }
        if (!bb.widgetCards.empty()) {
            json::Array wcArr;
            for (const auto& wc : bb.widgetCards) {
                json::Object wObj;
                wObj["id"] = wc.id;
                wObj["title"] = wc.title;
                wObj["anchor"] = wc.anchor;
                wObj["x"] = wc.x;
                wObj["y"] = wc.y;
                wObj["w"] = wc.w;
                wObj["h"] = wc.h;
                if (std::abs(wc.fontScale - 1.0f) > 0.001f) {
                    wObj["fontScale"] = wc.fontScale;
                }
                if (!wc.bgCard.empty()) {
                    wObj["bgCard"] = wc.bgCard;
                    wObj["bgCardOpacity"] = wc.bgCardOpacity;
                }
                json::Array rowsArr;
                for (const auto& row : wc.rows) {
                    json::Object rObj;
                    rObj["kind"] = static_cast<int>(row.kind);
                    rObj["label"] = row.label;
                    rObj["value"] = row.value;
                    if (!row.actionId.empty()) {
                        rObj["actionId"] = row.actionId;
                    }
                    if (!row.icon.empty()) {
                        rObj["icon"] = row.icon;
                    }
                    rObj["barVal"] = static_cast<int>(row.barVal);
                    rObj["barMax"] = static_cast<int>(row.barMax);
                    rObj["active"] = row.active;
                    rowsArr.push_back(json::Value{rObj});
                }
                wObj["rows"] = rowsArr;
                wcArr.push_back(json::Value{wObj});
            }
            bbObj["widgetCards"] = wcArr;
        }
        if (!bb.badges.empty()) {
            json::Array bArr;
            for (const auto& b : bb.badges) {
                json::Object bObj;
                bObj["id"] = b.id;
                bObj["anchor"] = b.anchor;
                bObj["zoneIdx"] = static_cast<int>(b.zoneIdx);
                bObj["x"] = b.x;
                bObj["y"] = b.y;
                bObj["text"] = b.text;
                bObj["highlight"] = b.highlight;
                bArr.push_back(json::Value{bObj});
            }
            bbObj["badges"] = bArr;
        }
        if (!bb.zoneHighlights.empty()) {
            json::Array hArr;
            for (const auto& h : bb.zoneHighlights) {
                json::Object hObj;
                hObj["zoneIdx"] = static_cast<int>(h.zoneIdx);
                hObj["style"] = static_cast<int>(h.style);
                hObj["pulse"] = h.pulse;
                hArr.push_back(json::Value{hObj});
            }
            bbObj["zoneHighlights"] = hArr;
        }
        root["blackboard"] = bbObj;
    }

    // Serialize undo stack
    json::Array undoArr;
    for (const auto& cmd : board.undoStack()) {
        json::Object cmdObj;
        cmdObj["fromPile"] = static_cast<int>(cmd.fromPile);
        cmdObj["toPile"] = static_cast<int>(cmd.toPile);
        cmdObj["cardCount"] = static_cast<int>(cmd.cardCount);
        cmdObj["flippedSourceTop"] = cmd.flippedSourceTop;
        cmdObj["recycledWaste"] = cmd.recycledWaste;
        cmdObj["scoreDelta"] = static_cast<double>(cmd.scoreDelta);
        undoArr.push_back(json::Value{cmdObj});
    }
    root["undoStack"] = undoArr;

    // Serialize redo stack
    json::Array redoArr;
    for (const auto& cmd : board.redoStack()) {
        json::Object cmdObj;
        cmdObj["fromPile"] = static_cast<int>(cmd.fromPile);
        cmdObj["toPile"] = static_cast<int>(cmd.toPile);
        cmdObj["cardCount"] = static_cast<int>(cmd.cardCount);
        cmdObj["flippedSourceTop"] = cmd.flippedSourceTop;
        cmdObj["recycledWaste"] = cmd.recycledWaste;
        cmdObj["scoreDelta"] = static_cast<double>(cmd.scoreDelta);
        redoArr.push_back(json::Value{cmdObj});
    }
    root["redoStack"] = redoArr;

    std::string jsonStr = json::stringify(json::Value{root});

#if defined(__EMSCRIPTEN__)
    MAIN_THREAD_EM_ASM({
        try {
            localStorage.setItem("solengine_session", UTF8ToString($0));
        } catch (e) {
            console.error("Failed to save session to localStorage:", e);
        }
    }, jsonStr.c_str());
    return true;
#else
    std::string path = getSessionFilePath();
    try {
        std::filesystem::path p(path);
        if (p.has_parent_path()) {
            std::filesystem::create_directories(p.parent_path());
        }
        std::ofstream ofs(path);
        if (ofs.is_open()) {
            ofs << jsonStr;
            return true;
        }
    } catch (const std::exception& e) {
        std::cerr << "[SolEngine] Failed to write session to " << path << ": " << e.what() << "\n";
    }
    return false;
#endif
}

bool SessionManager::loadSession(SolitaireBoard& board) {
    std::string content;
#if defined(__EMSCRIPTEN__)
    char* jsVal = reinterpret_cast<char*>(MAIN_THREAD_EM_ASM_PTR({
        try {
            var s = localStorage.getItem("solengine_session") || localStorage.getItem("solenshaded_session");
            if (!s) return 0;
            var len = lengthBytesUTF8(s) + 1;
            var buf = _malloc(len);
            stringToUTF8(s, buf, len);
            return buf;
        } catch (e) {
            return 0;
        }
    }));
    if (jsVal) {
        content = jsVal;
        free(jsVal);
    }
#else
    std::string path = getSessionFilePath();
    try {
        std::ifstream ifs(path);
        if (ifs.is_open()) {
            std::stringstream ss;
            ss << ifs.rdbuf();
            content = ss.str();
        }
    } catch (...) {}
#endif

    if (content.empty()) return false;

    try {
        json::Value root = json::parse(content);
        if (!root.isObject() || !root.contains("piles") || !root["piles"].isArray()) {
            return false;
        }

        uint32_t seed = root["seed"].asUInt(2026u);
        uint32_t rngState = root["rngState"].asUInt(seed);
        GameVariant variant = static_cast<GameVariant>(std::clamp(root["variant"].asInt(0), 0, static_cast<int>(GameVariant::CustomScript)));
        std::string gameId = (root.contains("gameId") && root["gameId"].isString()) ? root["gameId"].asString() : "";
        int32_t score = root["score"].asInt(0);
        uint32_t moveCount = root["moveCount"].asUInt(0u);
        float elapsedSeconds = root["elapsedSeconds"].asFloat(0.0f);
        float savedVpW = root.contains("viewportW") ? root["viewportW"].asFloat(0.0f) : 0.0f;
        float savedVpH = root.contains("viewportH") ? root["viewportH"].asFloat(0.0f) : 0.0f;
        const float scaleX = (savedVpW > 100.0f && board.viewportWidth() > 100.0f) ? (board.viewportWidth() / savedVpW) : 1.0f;
        const float scaleY = (savedVpH > 100.0f && board.viewportHeight() > 100.0f) ? (board.viewportHeight() / savedVpH) : 1.0f;

        std::vector<Pile> piles;
        const auto& pilesArr = root["piles"].asArray();
        piles.reserve(pilesArr.size());

        for (const auto& pVal : pilesArr) {
            if (!pVal.isObject()) continue;
            Pile pile{};
            pile.type = static_cast<PileType>(pVal["type"].asInt(3));
            pile.index = static_cast<uint8_t>(pVal["index"].asInt(0));
            if (pVal.contains("x")) pile.x = pVal["x"].asFloat(0.0f) * scaleX;
            if (pVal.contains("y")) pile.y = pVal["y"].asFloat(0.0f) * scaleY;
            if (pVal.contains("angle")) pile.angle = pVal["angle"].asFloat(0.0f);
            if (pVal.contains("zIndex")) pile.zIndex = static_cast<int32_t>(pVal["zIndex"].asInt(0));
            if (pVal.contains("fanDirX")) pile.fanDirX = pVal["fanDirX"].asFloat(0.0f);
            if (pVal.contains("fanDirY")) pile.fanDirY = pVal["fanDirY"].asFloat(0.0f);
            if (pVal.contains("customFanStepDown")) pile.customFanStepDown = pVal["customFanStepDown"].asFloat(0.0f);
            if (pVal.contains("customFanStepUp")) pile.customFanStepUp = pVal["customFanStepUp"].asFloat(0.0f);
            if (pVal.contains("showSlot")) pile.showSlot = pVal["showSlot"].asBool(false);
            if (pVal.contains("role") && pVal["role"].isString()) pile.role = pVal["role"].asString();

            if (pVal.contains("cards") && pVal["cards"].isArray()) {
                const auto& cardsArr = pVal["cards"].asArray();
                pile.cards.reserve(cardsArr.size());
                for (const auto& cVal : cardsArr) {
                    if (!cVal.isObject()) continue;
                    Card c{};
                    c.id = static_cast<uint8_t>(cVal["id"].asInt(0));
                    c.suit = static_cast<Suit>(cVal["suit"].asInt(0));
                    c.rank = static_cast<Rank>(cVal["rank"].asInt(1));
                    c.faceUp = cVal["faceUp"].asBool(false);
                    if (cVal.contains("stats") && cVal["stats"].isObject()) {
                        for (const auto& [k, v] : cVal["stats"].asObject()) {
                            c.stats[k] = static_cast<int32_t>(v.asInt(0));
                        }
                    }
                    if (cVal.contains("tags") && cVal["tags"].isArray()) {
                        for (const auto& tv : cVal["tags"].asArray()) {
                            if (tv.isString()) c.tags.push_back(tv.asString());
                        }
                    }
                    pile.cards.push_back(c);
                }
            }
            piles.push_back(std::move(pile));
        }

        std::vector<MoveCommand> undoStack;
        if (root.contains("undoStack") && root["undoStack"].isArray()) {
            const auto& arr = root["undoStack"].asArray();
            for (const auto& v : arr) {
                if (!v.isObject()) continue;
                MoveCommand cmd{};
                cmd.fromPile = static_cast<uint8_t>(v["fromPile"].asInt(0));
                cmd.toPile = static_cast<uint8_t>(v["toPile"].asInt(0));
                cmd.cardCount = static_cast<uint8_t>(v["cardCount"].asInt(1));
                cmd.flippedSourceTop = v["flippedSourceTop"].asBool(false);
                cmd.recycledWaste = v["recycledWaste"].asBool(false);
                cmd.scoreDelta = v["scoreDelta"].asInt(0);
                undoStack.push_back(cmd);
            }
        }

        std::vector<MoveCommand> redoStack;
        if (root.contains("redoStack") && root["redoStack"].isArray()) {
            const auto& arr = root["redoStack"].asArray();
            for (const auto& v : arr) {
                if (!v.isObject()) continue;
                MoveCommand cmd{};
                cmd.fromPile = static_cast<uint8_t>(v["fromPile"].asInt(0));
                cmd.toPile = static_cast<uint8_t>(v["toPile"].asInt(0));
                cmd.cardCount = static_cast<uint8_t>(v["cardCount"].asInt(1));
                cmd.flippedSourceTop = v["flippedSourceTop"].asBool(false);
                cmd.recycledWaste = v["recycledWaste"].asBool(false);
                cmd.scoreDelta = v["scoreDelta"].asInt(0);
                redoStack.push_back(cmd);
            }
        }

        BoardBlackboard restoredBb{};
        bool hasBlackboard = false;
        if (root.contains("blackboard") && root["blackboard"].isObject()) {
            hasBlackboard = true;
            const auto& bbVal = root["blackboard"];
            if (bbVal.contains("intStats") && bbVal["intStats"].isObject()) {
                for (const auto& [k, v] : bbVal["intStats"].asObject()) {
                    restoredBb.intStats[k] = static_cast<int32_t>(v.asInt(0));
                }
            }
            if (bbVal.contains("strStats") && bbVal["strStats"].isObject()) {
                for (const auto& [k, v] : bbVal["strStats"].asObject()) {
                    if (v.isString()) restoredBb.strStats[k] = v.asString();
                }
            }
            if (bbVal.contains("hudStats") && bbVal["hudStats"].isArray()) {
                for (const auto& v : bbVal["hudStats"].asArray()) {
                    if (v.isString()) restoredBb.hudStats.push_back(v.asString());
                }
            }
            if (bbVal.contains("widgetCards") && bbVal["widgetCards"].isArray()) {
                for (const auto& wv : bbVal["widgetCards"].asArray()) {
                    if (!wv.isObject()) continue;
                    BoardWidgetCard wc{};
                    wc.id = wv["id"].asString();
                    wc.title = wv["title"].asString();
                    wc.anchor = wv["anchor"].asString();
                    wc.x = wv["x"].asFloat(0.0f);
                    wc.y = wv["y"].asFloat(0.0f);
                    wc.w = wv["w"].asFloat(0.0f);
                    wc.h = wv["h"].asFloat(0.0f);
                    wc.fontScale = wv.contains("fontScale")
                        ? std::clamp(wv["fontScale"].asFloat(1.0f), 0.5f, 2.5f)
                        : 1.0f;
                    if (wv.contains("bgCard") && wv["bgCard"].isString()) {
                        wc.bgCard = wv["bgCard"].asString();
                    }
                    if (wv.contains("bgCardOpacity")) {
                        wc.bgCardOpacity = std::clamp(wv["bgCardOpacity"].asFloat(0.30f), 0.0f, 1.0f);
                    }
                    if (wv.contains("rows") && wv["rows"].isArray()) {
                        for (const auto& rv : wv["rows"].asArray()) {
                            if (!rv.isObject()) continue;
                            BoardCardRow row{};
                            row.kind = static_cast<BoardCardRow::Kind>(std::clamp(rv["kind"].asInt(0), 0, 3));
                            row.label = rv["label"].asString();
                            row.value = rv["value"].asString();
                            if (rv.contains("actionId")) {
                                row.actionId = rv["actionId"].asString();
                            }
                            if (rv.contains("icon")) {
                                row.icon = rv["icon"].asString();
                            }
                            row.barVal = static_cast<int32_t>(rv["barVal"].asInt(0));
                            row.barMax = std::max(1, static_cast<int32_t>(rv["barMax"].asInt(100)));
                            row.active = rv["active"].asBool(false);
                            wc.rows.push_back(std::move(row));
                        }
                    }
                    restoredBb.widgetCards.push_back(std::move(wc));
                }
            }
            if (bbVal.contains("cardBadgeScale")) {
                restoredBb.cardBadgeScale = std::clamp(bbVal["cardBadgeScale"].asFloat(1.0f), 0.5f, 2.5f);
            }
            if (bbVal.contains("badges") && bbVal["badges"].isArray()) {
                for (const auto& bv : bbVal["badges"].asArray()) {
                    if (!bv.isObject()) continue;
                    BoardBadge b{};
                    b.id = bv["id"].asString();
                    b.anchor = bv["anchor"].asString();
                    b.zoneIdx = static_cast<int32_t>(bv["zoneIdx"].asInt(-1));
                    b.x = bv["x"].asFloat(0.0f);
                    b.y = bv["y"].asFloat(0.0f);
                    b.text = bv["text"].asString();
                    b.highlight = bv["highlight"].asBool(false);
                    if (b.text.size() >= 6) {
                        std::string prefix = b.text.substr(0, 6);
                        for (char& ch : prefix) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
                        if (prefix == "STREAK") {
                            b.floatDurationSec = 2.0f;
                            b.ageSec = 2.1f; // Already faded out on session restore
                        }
                    }
                    restoredBb.badges.push_back(std::move(b));
                }
            }
            if (bbVal.contains("zoneHighlights") && bbVal["zoneHighlights"].isArray()) {
                for (const auto& hv : bbVal["zoneHighlights"].asArray()) {
                    if (!hv.isObject()) continue;
                    BoardZoneHighlight h{};
                    h.zoneIdx = static_cast<int32_t>(hv["zoneIdx"].asInt(-1));
                    h.style = static_cast<uint8_t>(std::clamp(hv["style"].asInt(0), 0, 2));
                    h.pulse = hv["pulse"].asBool(true);
                    if (h.zoneIdx >= 0) {
                        restoredBb.zoneHighlights.push_back(h);
                    }
                }
            }
        }

        bool ok = board.restoreSessionState(seed, rngState, variant, score, moveCount, elapsedSeconds,
                                            piles, undoStack, redoStack, gameId,
                                            hasBlackboard ? &restoredBb : nullptr);
        if (ok) {
            std::cout << "[SolEngine] Successfully restored in-progress game session (Seed #" << seed << ", Moves: " << moveCount << ").\n";
        }
        return ok;
    } catch (const std::exception& e) {
        std::cerr << "[SolEngine] Error loading session: " << e.what() << "\n";
        return false;
    }
}

} // namespace solengine

