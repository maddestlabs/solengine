#include "solengine/game_definition.hpp"
#include "solengine/i18n.hpp"
#include "solengine/eats_package_loader.hpp"
#include "eatsbits/eatscript/evaluator.hpp"
#include <filesystem>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cctype>
#include <iostream>
#include <unordered_set>

namespace solengine {

namespace {
std::string toLowerStr(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) out += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

std::string deriveGameId(const std::string& filePath, const std::string& name) {
    if (!filePath.empty()) {
        std::string stem = toLowerStr(std::filesystem::path(filePath).stem().string());
        if (!stem.empty()) return stem;
    }
    std::string id;
    id.reserve(name.size());
    for (char ch : name) {
        unsigned char c = static_cast<unsigned char>(ch);
        if (std::isalnum(c)) {
            id += static_cast<char>(std::tolower(c));
        } else if (ch == ' ' || ch == '-' || ch == '_') {
            if (id.empty() || id.back() != '_') id += '_';
        }
    }
    while (!id.empty() && id.back() == '_') id.pop_back();
    return id;
}
} // namespace

GameRegistry& GameRegistry::instance() {
    static GameRegistry s_reg;
    return s_reg;
}

GameRegistry::GameRegistry() {
    registerBuiltins();
}

void GameRegistry::registerBuiltins() {
    games_.clear();

    // 1. Klondike Draw 1
    SolitaireGameDef k1{};
    k1.id = "klondike_draw_1";
    k1.name = "Klondike (Draw 1)";
    k1.family = "Klondike";
    k1.category = "POPULAR";
    k1.description = "The classic solitaire. Build down in alternating colors; single card draws to waste.";
    k1.decks = 1;
    k1.tableaus = 7;
    k1.foundations = 4;
    k1.freecells = 0;
    k1.tableauDealCounts = {1, 2, 3, 4, 5, 6, 7};
    k1.tableauAllFaceUp = false;
    k1.stockDealMode = "waste_draw_1";
    k1.stockDealCount = 1;
    k1.maxRedeals = 0;
    k1.nativeVariant = GameVariant::KlondikeDraw1;
    games_.push_back(k1);

    // 2. Klondike Draw 3
    SolitaireGameDef k3 = k1;
    k3.id = "klondike_draw_3";
    k3.name = "Klondike (Draw 3)";
    k3.description = "Tournament standard. Cards are drawn in packets of three with unlimited redeals.";
    k3.stockDealMode = "waste_draw_3";
    k3.stockDealCount = 3;
    k3.maxRedeals = -1;
    k3.nativeVariant = GameVariant::KlondikeDraw3;
    games_.push_back(k3);

    // 3. FreeCell
    SolitaireGameDef fc{};
    fc.id = "freecell";
    fc.name = "FreeCell";
    fc.family = "FreeCell";
    fc.category = "POPULAR";
    fc.description = "Open tableau game of skill. 4 reserve free cells; nearly every deal is winnable.";
    fc.decks = 1;
    fc.tableaus = 8;
    fc.foundations = 4;
    fc.freecells = 4;
    fc.tableauDealCounts = {7, 7, 7, 7, 6, 6, 6, 6};
    fc.tableauAllFaceUp = true;
    fc.stockDealMode = "none";
    fc.nativeVariant = GameVariant::FreeCell;
    games_.push_back(fc);

    // 4. Spider (1 Suit)
    SolitaireGameDef sp1{};
    sp1.id = "spider_1_suit";
    sp1.name = "Spider (1 Suit)";
    sp1.family = "Spider";
    sp1.category = "SPIDER";
    sp1.description = "Relaxed introductory Spider. All cards are Spades; assemble full King-to-Ace runs.";
    sp1.decks = 2;
    sp1.tableaus = 10;
    sp1.foundations = 8;
    sp1.freecells = 0;
    sp1.tableauDealCounts = {6, 6, 6, 6, 5, 5, 5, 5, 5, 5};
    sp1.tableauAllFaceUp = false;
    sp1.stockDealMode = "deal_to_all_columns";
    sp1.stockDealCount = 10;
    sp1.nativeVariant = GameVariant::Spider1Suit;
    games_.push_back(sp1);

    // 5. Spider (2 Suits)
    SolitaireGameDef sp2 = sp1;
    sp2.id = "spider_2_suits";
    sp2.name = "Spider (2 Suits)";
    sp2.description = "Strategic two-suit variant (Spades & Hearts). Stacking allowed across suits, lifting requires matching suit.";
    sp2.nativeVariant = GameVariant::Spider2Suits;
    games_.push_back(sp2);

    // 6. Spider (3 Suits)
    SolitaireGameDef sp3 = sp1;
    sp3.id = "spider_3_suits";
    sp3.name = "Spider (3 Suits)";
    sp3.description = "Advanced 3-suit configuration (Spades, Hearts, Diamonds).";
    sp3.nativeVariant = GameVariant::Spider3Suits;
    games_.push_back(sp3);

    // 7. Spider (4 Suits)
    SolitaireGameDef sp4 = sp1;
    sp4.id = "spider_4_suits";
    sp4.name = "Spider (4 Suits)";
    sp4.description = "The classic masterpiece. 104 cards across all 4 suits; rigorous planning required.";
    sp4.nativeVariant = GameVariant::Spider4Suits;
    games_.push_back(sp4);

    // 8. Golf
    SolitaireGameDef gf{};
    gf.id = "golf";
    gf.name = "Golf";
    gf.family = "Golf";
    gf.category = "POPULAR";
    gf.description = "Fast-paced elimination solitaire. Stack adjacent (+-1) ranks onto the foundation; Kings are dead ends.";
    gf.decks = 1;
    gf.tableaus = 7;
    gf.foundations = 1;
    gf.freecells = 0;
    gf.tableauDealCounts = {5, 5, 5, 5, 5, 5, 5};
    gf.tableauAllFaceUp = true;
    gf.foundationStarterCard = true;
    gf.stockDealMode = "deal_to_foundation";
    gf.stockDealCount = 1;
    gf.maxRedeals = 0;
    gf.nativeVariant = GameVariant::Golf;
    games_.push_back(gf);

    // 9. Baker's Game
    SolitaireGameDef bg{};
    bg.id = "bakers_game";
    bg.name = "Baker's Game";
    bg.family = "FreeCell";
    bg.category = "FREECELL";
    bg.description = "The historical predecessor to FreeCell. Strict same-suit tableau building; pure intellect.";
    bg.decks = 1;
    bg.tableaus = 8;
    bg.foundations = 4;
    bg.freecells = 4;
    bg.tableauDealCounts = {7, 7, 7, 7, 6, 6, 6, 6};
    bg.tableauAllFaceUp = true;
    bg.stockDealMode = "none";
    bg.nativeVariant = GameVariant::CustomScript;
    games_.push_back(bg);

    // 10. Spiderette
    SolitaireGameDef spd{};
    spd.id = "spiderette";
    spd.name = "Spiderette";
    spd.family = "Spider";
    spd.category = "SPIDER";
    spd.description = "Compact 52-card single-deck Spider. 7 tableaus; assemble complete King-to-Ace runs to score.";
    spd.decks = 1;
    spd.tableaus = 7;
    spd.foundations = 4;
    spd.freecells = 0;
    spd.tableauDealCounts = {1, 2, 3, 4, 5, 6, 7};
    spd.tableauAllFaceUp = false;
    spd.stockDealMode = "deal_to_all_columns";
    spd.stockDealCount = 7;
    spd.nativeVariant = GameVariant::Spider4Suits;
    games_.push_back(spd);

    // 11. TriPeaks
    SolitaireGameDef tp{};
    tp.id = "tri_peaks";
    tp.name = "TriPeaks";
    tp.family = "Golf";
    tp.category = "GOLF";
    tp.layout = "tripeaks";
    tp.description = "Fast-paced peak elimination. Stack cards +-1 rank onto foundation waste; streak bonuses.";
    tp.decks = 1;
    tp.tableaus = 28;
    tp.foundations = 1;
    tp.freecells = 0;
    tp.tableauDealCounts = std::vector<uint8_t>(28, 1);
    tp.tableauAllFaceUp = false;
    tp.foundationStarterCard = true;
    tp.stockDealMode = "deal_to_foundation";
    tp.stockDealCount = 1;
    tp.nativeVariant = GameVariant::CustomScript;
    games_.push_back(tp);

    // 12. Yukon
    SolitaireGameDef yk{};
    yk.id = "yukon";
    yk.name = "Yukon";
    yk.family = "Yukon";
    yk.category = "POPULAR";
    yk.description = "Beloved classic. Any face-up card stack can be moved regardless of sequence; Kings to spaces.";
    yk.decks = 1;
    yk.tableaus = 7;
    yk.foundations = 4;
    yk.freecells = 0;
    yk.tableauDealCounts = {1, 6, 7, 8, 9, 10, 11};
    yk.tableauAllFaceUp = false;
    yk.stockDealMode = "none";
    yk.nativeVariant = GameVariant::CustomScript;
    games_.push_back(yk);

    // 13. Russian Solitaire
    SolitaireGameDef rs{};
    rs.id = "russian_solitaire";
    rs.name = "Russian Solitaire";
    rs.family = "Yukon";
    rs.category = "POPULAR";
    rs.description = "High-mastery Yukon variant. Tableaux build down strictly in the same suit; any face-up stack can move.";
    rs.decks = 1;
    rs.tableaus = 7;
    rs.foundations = 4;
    rs.freecells = 0;
    rs.tableauDealCounts = {1, 6, 7, 8, 9, 10, 11};
    rs.tableauAllFaceUp = false;
    rs.stockDealMode = "none";
    rs.nativeVariant = GameVariant::CustomScript;
    games_.push_back(rs);

    // 14. Forty Thieves
    SolitaireGameDef ft{};
    ft.id = "forty_thieves";
    ft.name = "Forty Thieves";
    ft.family = "FortyThieves";
    ft.category = "POPULAR";
    ft.description = "Two-deck classic. 10 tableaus of 4 cards; build down in same suit; single card movement only.";
    ft.decks = 2;
    ft.tableaus = 10;
    ft.foundations = 8;
    ft.freecells = 0;
    ft.tableauDealCounts = {4, 4, 4, 4, 4, 4, 4, 4, 4, 4};
    ft.tableauAllFaceUp = true;
    ft.stockDealMode = "waste_draw_1";
    ft.stockDealCount = 1;
    ft.nativeVariant = GameVariant::CustomScript;
    games_.push_back(ft);

    // 15. Easthaven
    SolitaireGameDef eh{};
    eh.id = "easthaven";
    eh.name = "Easthaven";
    eh.family = "Klondike";
    eh.category = "KLONDIKE";
    eh.description = "Klondike mechanics with Spider stock deals. Tap stock to deal one card to all 7 columns.";
    eh.decks = 1;
    eh.tableaus = 7;
    eh.foundations = 4;
    eh.freecells = 0;
    eh.tableauDealCounts = {3, 3, 3, 3, 3, 3, 3};
    eh.tableauAllFaceUp = false;
    eh.stockDealMode = "deal_to_all_columns";
    eh.stockDealCount = 7;
    eh.nativeVariant = GameVariant::KlondikeDraw1;
    games_.push_back(eh);

    // 16. Eight Off
    SolitaireGameDef eo{};
    eo.id = "eight_off";
    eo.name = "Eight Off";
    eo.family = "FreeCell";
    eo.category = "FREECELL";
    eo.description = "FreeCell ancestor with 8 reserve cells. Strict same-suit building; Kings to empty spaces.";
    eo.decks = 1;
    eo.tableaus = 8;
    eo.foundations = 4;
    eo.freecells = 8;
    eo.tableauDealCounts = {6, 6, 6, 6, 6, 6, 6, 6};
    eo.tableauAllFaceUp = true;
    eo.stockDealMode = "none";
    eo.nativeVariant = GameVariant::CustomScript;
    games_.push_back(eo);

    // 17. Seahaven Towers
    SolitaireGameDef st{};
    st.id = "seahaven_towers";
    st.name = "Seahaven Towers";
    st.family = "FreeCell";
    st.category = "FREECELL";
    st.description = "Acclaimed 10-column open solitaire. Build down in same suit; Kings to empty spaces.";
    st.decks = 1;
    st.tableaus = 10;
    st.foundations = 4;
    st.freecells = 4;
    st.tableauDealCounts = {5, 5, 5, 5, 5, 5, 5, 5, 5, 5};
    st.tableauAllFaceUp = true;
    st.stockDealMode = "none";
    st.nativeVariant = GameVariant::CustomScript;
    games_.push_back(st);

    // 18. Pyramid
    SolitaireGameDef pyr{};
    pyr.id = "pyramid";
    pyr.name = "Pyramid";
    pyr.family = "Pyramid";
    pyr.category = "ADDING";
    pyr.layout = "pyramid";
    pyr.description = "Legendary pairing solitaire. Match exposed cards summing to 13 (A+Q, 2+J, etc.); Kings clear alone.";
    pyr.decks = 1;
    pyr.tableaus = 7;
    pyr.foundations = 1;
    pyr.freecells = 0;
    pyr.tableauDealCounts = {1, 2, 3, 4, 5, 6, 7};
    pyr.tableauAllFaceUp = true;
    pyr.stockDealMode = "waste_draw_1";
    pyr.stockDealCount = 1;
    pyr.maxRedeals = 2;
    pyr.nativeVariant = GameVariant::CustomScript;
    games_.push_back(pyr);

    // 19. Giza
    SolitaireGameDef gz{};
    gz.id = "giza";
    gz.name = "Giza";
    gz.family = "Pyramid";
    gz.category = "ADDING";
    gz.layout = "pyramid";
    gz.description = "Open Pyramid variant by Michael Keller. All 52 cards are face up; match pairs summing to 13.";
    gz.decks = 1;
    gz.tableaus = 7;
    gz.foundations = 1;
    gz.freecells = 8;
    gz.tableauDealCounts = {1, 2, 3, 4, 5, 6, 7};
    gz.tableauAllFaceUp = true;
    gz.stockDealMode = "none";
    gz.maxRedeals = 0;
    gz.nativeVariant = GameVariant::CustomScript;
    games_.push_back(gz);

    // 20. Canfield
    SolitaireGameDef can{};
    can.id = "canfield";
    can.name = "Canfield";
    can.family = "Canfield";
    can.category = "POPULAR";
    can.layout = "canfield";
    can.description = "Famous Saratoga casino classic. 13-card reserve, wrapping alternating cascades, and foundation starter card.";
    can.decks = 1;
    can.tableaus = 4;
    can.foundations = 4;
    can.freecells = 1;
    can.tableauDealCounts = {1, 1, 1, 1};
    can.tableauAllFaceUp = true;
    can.foundationStarterCard = true;
    can.stockDealMode = "waste_draw_3";
    can.stockDealCount = 3;
    can.maxRedeals = -1;
    can.nativeVariant = GameVariant::CustomScript;
    games_.push_back(can);

    // 21. Rainbow
    SolitaireGameDef rb = can;
    rb.id = "rainbow";
    rb.name = "Rainbow";
    rb.description = "Strict Canfield variant. 13-card reserve, same-suit building, and single-card draws to waste.";
    rb.stockDealMode = "waste_draw_1";
    rb.stockDealCount = 1;
    games_.push_back(rb);

    // 22. The Fan
    SolitaireGameDef fan{};
    fan.id = "the_fan";
    fan.name = "The Fan";
    fan.family = "Fan";
    fan.category = "FREECELL";
    fan.layout = "fan_grid";
    fan.description = "18 fans of cards. Build down in suit; Kings only can fill empty spaces; pure puzzle of skill.";
    fan.decks = 1;
    fan.tableaus = 18;
    fan.foundations = 4;
    fan.freecells = 0;
    fan.tableauDealCounts = {3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 1};
    fan.tableauAllFaceUp = true;
    fan.stockDealMode = "none";
    fan.nativeVariant = GameVariant::CustomScript;
    games_.push_back(fan);

    // 23. La Belle Lucie
    SolitaireGameDef lbl = fan;
    lbl.id = "la_belle_lucie";
    lbl.name = "La Belle Lucie";
    lbl.description = "18 fans of cards. Build down in suit; only top cards can move; spaces cannot be filled; redeals allowed.";
    lbl.maxRedeals = 2;
    games_.push_back(lbl);
}

namespace {
void inferClassificationDefaults(SolitaireGameDef& entry);
}

void GameRegistry::initialize(const std::string& gamesDir) {
    if (initialized_) return;
    registerBuiltins();
    for (auto& g : games_) {
        inferClassificationDefaults(g);
    }
    scanDirectory(gamesDir);
    initialized_ = true;
}

namespace {

// Minimal zero-dependency JSON parser for lazy games/manifest.json loading.
struct JsonVal {
    enum class Kind { Null, Bool, Num, Str, Arr, Obj } kind{Kind::Null};
    bool b{false};
    double n{0.0};
    std::string s;
    std::vector<JsonVal> arr;
    std::vector<std::pair<std::string, JsonVal>> obj;

    const JsonVal* get(const char* key) const {
        if (kind != Kind::Obj) return nullptr;
        for (const auto& kv : obj) {
            if (kv.first == key) return &kv.second;
        }
        return nullptr;
    }
    std::string asStr(const std::string& def = "") const { return kind == Kind::Str ? s : def; }
    int asInt(int def = 0) const { return kind == Kind::Num ? static_cast<int>(n) : def; }
    bool asBool(bool def = false) const { return kind == Kind::Bool ? b : def; }
};

struct JsonParser {
    const std::string& src;
    size_t pos{0};

    void skipWs() {
        while (pos < src.size() && (src[pos] == ' ' || src[pos] == '\t' || src[pos] == '\r' || src[pos] == '\n')) ++pos;
    }
    bool parseString(std::string& out) {
        if (pos >= src.size() || src[pos] != '"') return false;
        ++pos;
        out.clear();
        while (pos < src.size()) {
            char c = src[pos++];
            if (c == '"') return true;
            if (c == '\\' && pos < src.size()) {
                char e = src[pos++];
                if (e == '"' || e == '\\' || e == '/') out.push_back(e);
                else if (e == 'n') out.push_back('\n');
                else if (e == 'r') out.push_back('\r');
                else if (e == 't') out.push_back('\t');
                else out.push_back(e);
            } else {
                out.push_back(c);
            }
        }
        return false;
    }
    bool parseValue(JsonVal& out) {
        skipWs();
        if (pos >= src.size()) return false;
        char c = src[pos];
        if (c == '"') {
            out.kind = JsonVal::Kind::Str;
            return parseString(out.s);
        }
        if (c == '{') {
            out.kind = JsonVal::Kind::Obj;
            ++pos;
            skipWs();
            if (pos < src.size() && src[pos] == '}') { ++pos; return true; }
            while (pos < src.size()) {
                skipWs();
                std::string k;
                if (!parseString(k)) return false;
                skipWs();
                if (pos >= src.size() || src[pos] != ':') return false;
                ++pos;
                JsonVal v;
                if (!parseValue(v)) return false;
                out.obj.emplace_back(std::move(k), std::move(v));
                skipWs();
                if (pos < src.size() && src[pos] == ',') { ++pos; continue; }
                if (pos < src.size() && src[pos] == '}') { ++pos; return true; }
                return false;
            }
            return false;
        }
        if (c == '[') {
            out.kind = JsonVal::Kind::Arr;
            ++pos;
            skipWs();
            if (pos < src.size() && src[pos] == ']') { ++pos; return true; }
            while (pos < src.size()) {
                JsonVal v;
                if (!parseValue(v)) return false;
                out.arr.push_back(std::move(v));
                skipWs();
                if (pos < src.size() && src[pos] == ',') { ++pos; continue; }
                if (pos < src.size() && src[pos] == ']') { ++pos; return true; }
                return false;
            }
            return false;
        }
        if (src.compare(pos, 4, "true") == 0) { out.kind = JsonVal::Kind::Bool; out.b = true; pos += 4; return true; }
        if (src.compare(pos, 5, "false") == 0) { out.kind = JsonVal::Kind::Bool; out.b = false; pos += 5; return true; }
        if (src.compare(pos, 4, "null") == 0) { out.kind = JsonVal::Kind::Null; pos += 4; return true; }
        if (c == '-' || (c >= '0' && c <= '9')) {
            size_t start = pos;
            if (src[pos] == '-') ++pos;
            while (pos < src.size() && ((src[pos] >= '0' && src[pos] <= '9') || src[pos] == '.' || src[pos] == 'e' || src[pos] == 'E' || src[pos] == '+' || src[pos] == '-')) ++pos;
            out.kind = JsonVal::Kind::Num;
            out.n = std::stod(src.substr(start, pos - start));
            return true;
        }
        return false;
    }
};

std::string toLowerAsciiLocal(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

} // namespace

void GameRegistry::scanDirectory(const std::string& gamesDir) {
    std::error_code ec;
    const std::vector<std::string> searchPaths = {
        gamesDir,
        "../" + gamesDir,
        "../../" + gamesDir,
        "../../../" + gamesDir,
        "./" + gamesDir,
        "/" + gamesDir
    };

    std::string targetDir;
    for (const auto& sp : searchPaths) {
        if (std::filesystem::exists(sp, ec) && std::filesystem::is_directory(sp, ec)) {
            targetDir = sp;
            break;
        }
    }
    if (targetDir.empty()) return;

    // 1. Fast Lazy-Load Path: read games/manifest.json without parsing .eats scripts at startup
    std::unordered_set<std::string> manifestFiles;
    const std::filesystem::path manifestPath = std::filesystem::path(targetDir) / "manifest.json";
    if (std::filesystem::exists(manifestPath, ec) && std::filesystem::is_regular_file(manifestPath, ec)) {
        std::ifstream mf(manifestPath);
        if (mf.is_open()) {
            std::stringstream buf;
            buf << mf.rdbuf();
            const std::string content = buf.str();
            JsonParser parser{content};
            JsonVal root;
            if (parser.parseValue(root)) {
                if (const JsonVal* gamesArr = root.get("games"); gamesArr && gamesArr->kind == JsonVal::Kind::Arr) {
                    for (const auto& item : gamesArr->arr) {
                        if (item.kind != JsonVal::Kind::Obj) continue;
                        const std::string id = toLowerAsciiLocal(item.get("id") ? item.get("id")->asStr() : "");
                        const std::string file = item.get("file") ? item.get("file")->asStr() : "";
                        if (id.empty() || file.empty()) continue;

                        SolitaireGameDef def{};
                        def.id = id;
                        def.name = item.get("name") ? item.get("name")->asStr(id) : id;
                        def.family = item.get("family") ? item.get("family")->asStr() : "";
                        def.category = item.get("category") ? item.get("category")->asStr("CUSTOM") : "CUSTOM";
                        def.mechanic = toLowerAsciiLocal(item.get("mechanic") ? item.get("mechanic")->asStr() : "");
                        def.visibility = toLowerAsciiLocal(item.get("visibility") ? item.get("visibility")->asStr() : "");
                        if (const JsonVal* tags = item.get("tags"); tags && tags->kind == JsonVal::Kind::Arr) {
                            for (const auto& t : tags->arr) {
                                std::string ts = toLowerAsciiLocal(t.asStr());
                                if (!ts.empty()) def.tags.push_back(std::move(ts));
                            }
                        }
                        def.layout = item.get("layout") ? item.get("layout")->asStr("columns") : "columns";
                        def.wrapRanks = item.get("wrap_ranks") ? item.get("wrap_ranks")->asBool(false) : false;
                        def.kingDeadEnd = item.get("king_dead_end") ? item.get("king_dead_end")->asBool(false) : false;
                        def.tableauBuild = toLowerAsciiLocal(item.get("tableau_build") ? item.get("tableau_build")->asStr() : "");
                        def.emptyTableau = toLowerAsciiLocal(item.get("empty_tableau") ? item.get("empty_tableau")->asStr() : "");
                        def.moveGroup = toLowerAsciiLocal(item.get("move_group") ? item.get("move_group")->asStr() : "");
                        def.foundationMode = toLowerAsciiLocal(item.get("foundation_mode") ? item.get("foundation_mode")->asStr() : "");
                        def.autoRefillTableau = toLowerAsciiLocal(item.get("auto_refill_tableau") ? item.get("auto_refill_tableau")->asStr() : "");
                        def.ribbonRule = toLowerAsciiLocal(item.get("ribbon_rule") ? item.get("ribbon_rule")->asStr() : "");
                        def.description = item.get("description") ? item.get("description")->asStr() : "";
                        def.decks = static_cast<uint8_t>(std::clamp(item.get("decks") ? item.get("decks")->asInt(1) : 1, 1, 8));
                        def.deckCards = static_cast<uint16_t>(std::max(0, item.get("deck_cards") ? item.get("deck_cards")->asInt(0) : 0));
                        def.excludeRedRoyals = item.get("exclude_red_royals") ? item.get("exclude_red_royals")->asBool(false) : false;
                        def.suitCount = static_cast<uint8_t>(std::clamp(item.get("suit_count") ? item.get("suit_count")->asInt(4) : 4, 1, 4));
                        def.jokers = static_cast<uint8_t>(std::clamp(item.get("jokers") ? item.get("jokers")->asInt(0) : 0, 0, 2));
                        def.gridCols = static_cast<uint8_t>(std::clamp(item.get("grid_cols") ? item.get("grid_cols")->asInt(0) : 0, 0, 20));
                        def.supportsSolver = item.get("supports_solver") ? item.get("supports_solver")->asBool(true) : true;
                        def.preferCuratedSolvable = item.get("prefer_curated_solvable") ? item.get("prefer_curated_solvable")->asBool(false) : false;
                        def.dynamicLayout = item.get("dynamic_layout") ? item.get("dynamic_layout")->asBool(false) : false;
                        def.layoutCl1 = item.get("layout_cl1") ? item.get("layout_cl1")->asStr() : "";
                        def.allowUndo = item.get("allow_undo") ? item.get("allow_undo")->asBool(true) : true;
                        if (const JsonVal* ex = item.get("exclude_ranks"); ex && ex->kind == JsonVal::Kind::Arr) {
                            for (const auto& v : ex->arr) {
                                int r = v.asInt(0);
                                if (r >= 1 && r <= 13) def.excludeRanks.push_back(static_cast<uint8_t>(r));
                            }
                        }
                        def.tableaus = static_cast<uint8_t>(std::clamp(item.get("tableaus") ? item.get("tableaus")->asInt(7) : 7, 0, 104));
                        def.foundations = static_cast<uint8_t>(std::clamp(item.get("foundations") ? item.get("foundations")->asInt(4) : 4, 0, 16));
                        def.freecells = static_cast<uint8_t>(std::clamp(item.get("freecells") ? item.get("freecells")->asInt(0) : 0, 0, 24));
                        if (const JsonVal* tdc = item.get("tableau_deal_counts"); tdc && tdc->kind == JsonVal::Kind::Arr) {
                            for (const auto& v : tdc->arr) {
                                def.tableauDealCounts.push_back(static_cast<uint8_t>(std::max(0, v.asInt(0))));
                            }
                        }
                        def.tableauAllFaceUp = item.get("tableau_all_face_up") ? item.get("tableau_all_face_up")->asBool(false) : false;
                        def.foundationStarterCard = item.get("foundation_starter_card") ? item.get("foundation_starter_card")->asBool(false) : false;
                        def.stockDealMode = item.get("stock_deal_mode") ? item.get("stock_deal_mode")->asStr("waste_draw_1") : "waste_draw_1";
                        def.stockDealCount = item.get("stock_deal_count") ? item.get("stock_deal_count")->asInt(1) : 1;
                        def.maxRedeals = item.get("max_redeals") ? item.get("max_redeals")->asInt(0) : 0;
                        def.demoSeed = static_cast<uint32_t>(std::max(1, item.get("demo_seed") ? item.get("demo_seed")->asInt(2026) : 2026));
                        if (const JsonVal* ds = item.get("demo_seeds"); ds && ds->kind == JsonVal::Kind::Arr) {
                            for (const auto& v : ds->arr) {
                                int s = v.asInt(0);
                                if (s > 0) def.demoSeeds.push_back(static_cast<uint32_t>(s));
                            }
                        }
                        if (const JsonVal* dk = item.get("deck") ? item.get("deck") : item.get("default_deck")) def.defaultDeckSlug = dk->asStr();
                        if (const JsonVal* th = item.get("theme") ? item.get("theme") : item.get("default_theme")) def.defaultTableThemeSlug = th->asStr();
                        if (const JsonVal* pf = item.get("postfx")) def.defaultPostFxId = pf->asStr();
                        if (const JsonVal* am = item.get("ambience")) def.defaultAmbienceId = am->asStr();
                        if (const JsonVal* sp = item.get("sound_pack")) def.defaultSoundPackId = sp->asStr();
                        if (const JsonVal* pr = item.get("preset")) def.defaultPresetId = pr->asStr();
                        if (const JsonVal* sid = item.get("series_id")) def.seriesId = toLowerAsciiLocal(sid->asStr());
                        if (const JsonVal* sn = item.get("series_name")) def.seriesName = sn->asStr();
                        def.seriesOrder = item.get("series_order") ? item.get("series_order")->asInt(0) : 0;
                        if (const JsonVal* invs = item.get("inventors"); invs && invs->kind == JsonVal::Kind::Arr) {
                            for (const auto& iv : invs->arr) {
                                std::string s = toLowerAsciiLocal(iv.asStr());
                                if (!s.empty()) def.inventors.push_back(std::move(s));
                            }
                        }
                        if (const JsonVal* inames = item.get("inventor_names"); inames && inames->kind == JsonVal::Kind::Arr) {
                            for (const auto& iv : inames->arr) {
                                std::string s = iv.asStr();
                                if (!s.empty()) def.inventorNames.push_back(std::move(s));
                            }
                        }
                        if (const JsonVal* isort = item.get("inventor_sort")) {
                            std::string s = isort->asStr();
                            if (!s.empty()) def.inventorSort = std::move(s);
                        }
                        if (def.inventors.empty()) {
                            def.inventors.push_back("traditional");
                            def.inventorNames.push_back("Traditional / Folk");
                        }
                        def.skillLevel = static_cast<uint8_t>(std::clamp(item.get("skill_level") ? item.get("skill_level")->asInt(3) : 3, 1, 5));
                        def.winChance = static_cast<uint8_t>(std::clamp(item.get("win_chance") ? item.get("win_chance")->asInt(3) : 3, 1, 5));
                        def.popularity = static_cast<uint8_t>(std::clamp(item.get("popularity") ? item.get("popularity")->asInt(35) : 35, 1, 100));
                        if (const JsonVal* als = item.get("aliases"); als && als->kind == JsonVal::Kind::Arr) {
                            for (const auto& av : als->arr) {
                                std::string s = av.asStr();
                                if (!s.empty()) def.alternateNames.push_back(std::move(s));
                            }
                        }
                        if (const JsonVal* ds = item.get("doc_slug")) {
                            def.docSlug = ds->asStr();
                        }

                        def.filePath = (std::filesystem::path(targetDir) / file).string();
                        def.isScripted = true;
                        // scriptSource intentionally left empty for O(1) lazy loading on newDeal()

                        const std::string nameLow = toLowerAsciiLocal(def.name);
                        const std::string famLow = toLowerAsciiLocal(def.family);
                        if (id == "spiderette_one_suit") def.nativeVariant = GameVariant::Spider1Suit;
                        else if (id == "spiderette_two_suits") def.nativeVariant = GameVariant::Spider2Suits;
                        else if (id == "spiderette" || nameLow == "spiderette") def.nativeVariant = GameVariant::Spider4Suits;
                        else if (id == "golf" || nameLow == "golf") def.nativeVariant = GameVariant::Golf;
                        else if (id == "spider_1_suit" || id == "spider_2_suits" || id == "spider_3_suits" || id == "spider_4_suits") {
                            if (nameLow.find("1") != std::string::npos || id.find("_1") != std::string::npos) def.nativeVariant = GameVariant::Spider1Suit;
                            else if (nameLow.find("2") != std::string::npos || id.find("_2") != std::string::npos) def.nativeVariant = GameVariant::Spider2Suits;
                            else if (nameLow.find("3") != std::string::npos || id.find("_3") != std::string::npos) def.nativeVariant = GameVariant::Spider3Suits;
                            else def.nativeVariant = GameVariant::Spider4Suits;
                        } else if (nameLow.find("freecell") != std::string::npos || id == "freecell") def.nativeVariant = GameVariant::FreeCell;
                        else if (nameLow.find("draw 3") != std::string::npos || id.find("draw_3") != std::string::npos) def.nativeVariant = GameVariant::KlondikeDraw3;
                        else if (nameLow.find("draw 1") != std::string::npos || id.find("draw_1") != std::string::npos) def.nativeVariant = GameVariant::KlondikeDraw1;
                        else def.nativeVariant = GameVariant::CustomScript;

                        registerGame(def);
                        manifestFiles.insert(toLowerAsciiLocal(file));
                    }
                }
            }
        }
    }

    // 2. Fallback scan: eagerly load any newly dropped .eats files not yet in manifest.json
    for (const auto& entry : std::filesystem::directory_iterator(targetDir, ec)) {
        if (!entry.is_regular_file(ec)) continue;
        const auto ext = entry.path().extension().string();
        if (ext == ".eats") {
            const std::string fnameLow = toLowerAsciiLocal(entry.path().filename().string());
            if (manifestFiles.count(fnameLow) > 0) continue;
            EatsLoadResult pkgRes;
            if (EatsPackageLoader::loadFile(entry.path().string(), pkgRes) && !pkgRes.gameIds.empty()) {
                continue;
            }
            SolitaireGameDef def{};
            if (loadGameFile(entry.path().string(), def)) {
                registerGame(def);
            }
        }
    }
}

bool GameRegistry::loadGameFile(const std::string& filePath, SolitaireGameDef& outDef) {
    std::ifstream f(filePath);
    if (!f.is_open()) return false;
    std::stringstream buf;
    buf << f.rdbuf();
    const std::string source = buf.str();

    eatsbits::eatscript::Evaluator ev;
    auto noop = [](const std::vector<eatsbits::eatscript::Value>&, const std::map<std::string, eatsbits::eatscript::Value>&) {
        return eatsbits::eatscript::Value(true);
    };
    ev.registerFunction("doc_goal", noop);
    ev.registerFunction("doc_victory", noop);
    ev.registerFunction("doc_victory_anim", noop);
    ev.registerFunction("victory_clear_stages", noop);
    ev.registerFunction("victory_add_stage", noop);
    ev.registerFunction("doc_zone", noop);
    ev.registerFunction("doc_stat", noop);
    ev.registerFunction("doc_tag", noop);
    ev.registerFunction("doc_rule", noop);
    ev.registerFunction("doc_meta", noop);
    ev.registerFunction("doc_aliases", noop);
    ev.registerFunction("doc_video", noop);
    ev.evaluateSource(source);

    if (!ev.hasVariable("name")) {
        // Fallback line-by-line metadata scanner for robust parsing of all .eats formats
        std::istringstream stream(source);
        std::string line;
        std::map<std::string, std::string> kv;
        while (std::getline(stream, line)) {
            size_t start = line.find_first_not_of(" \t\r\n");
            if (start == std::string::npos || line[start] == '#') continue;
            size_t eq = line.find('=');
            if (eq == std::string::npos) continue;
            std::string key = line.substr(start, eq - start);
            while (!key.empty() && (key.back() == ' ' || key.back() == '\t')) key.pop_back();
            std::string val = line.substr(eq + 1);
            size_t valStart = val.find_first_not_of(" \t\r\n");
            if (valStart != std::string::npos) val = val.substr(valStart);
            size_t hash = val.find('#');
            if (hash != std::string::npos) val = val.substr(0, hash);
            while (!val.empty() && (val.back() == ' ' || val.back() == '\t' || val.back() == '\r' || val.back() == '\n')) val.pop_back();
            if (val.size() >= 2 && ((val.front() == '"' && val.back() == '"') || (val.front() == '\'' && val.back() == '\''))) {
                val = val.substr(1, val.size() - 2);
            }
            kv[key] = val;
        }
        if (kv.find("name") == kv.end()) {
            return false;
        }
        outDef.name = kv["name"];
        outDef.id = deriveGameId(filePath, outDef.name);
        outDef.family = kv.count("family") ? kv["family"] : outDef.name;
        outDef.category = kv.count("category") ? kv["category"] : outDef.family;
        outDef.layout = kv.count("layout") ? kv["layout"] : "";
        outDef.description = kv.count("description") ? kv["description"] : "";
        outDef.decks = static_cast<uint8_t>(kv.count("decks") ? std::clamp(std::stoi(kv["decks"]), 1, 4) : 1);
        outDef.excludeRedRoyals = kv.count("exclude_red_royals") && (kv["exclude_red_royals"] == "True" || kv["exclude_red_royals"] == "true" || kv["exclude_red_royals"] == "1");
        outDef.deckCards = static_cast<uint16_t>(kv.count("deck_cards") ? std::clamp(std::stoi(kv["deck_cards"]), 0, 416) : (outDef.excludeRedRoyals ? outDef.decks * 44 : 0));
        outDef.suitCount = static_cast<uint8_t>(kv.count("suit_count") ? std::clamp(std::stoi(kv["suit_count"]), 1, 4) : 4);
        outDef.jokers = static_cast<uint8_t>(kv.count("jokers") ? std::clamp(std::stoi(kv["jokers"]), 0, 2) : 0);
        outDef.gridCols = static_cast<uint8_t>(kv.count("grid_cols") ? std::clamp(std::stoi(kv["grid_cols"]), 0, 20) : 0);
        if (kv.count("supports_solver")) {
            outDef.supportsSolver = (kv["supports_solver"] == "True" || kv["supports_solver"] == "true" || kv["supports_solver"] == "1");
        }
        if (kv.count("allow_undo")) {
            outDef.allowUndo = (kv["allow_undo"] == "True" || kv["allow_undo"] == "true" || kv["allow_undo"] == "1");
        }
        outDef.tableaus = static_cast<uint8_t>(kv.count("tableaus") ? std::clamp(std::stoi(kv["tableaus"]), 1, 104) : 7);
        outDef.foundations = static_cast<uint8_t>(kv.count("foundations") ? std::clamp(std::stoi(kv["foundations"]), 1, 8) : 4);
        outDef.freecells = static_cast<uint8_t>(kv.count("freecells") ? std::clamp(std::stoi(kv["freecells"]), 0, 24) : 0);
        outDef.tableauAllFaceUp = kv.count("tableau_all_face_up") && (kv["tableau_all_face_up"] == "True" || kv["tableau_all_face_up"] == "true" || kv["tableau_all_face_up"] == "1");
        outDef.foundationStarterCard = kv.count("foundation_starter_card") && (kv["foundation_starter_card"] == "True" || kv["foundation_starter_card"] == "true" || kv["foundation_starter_card"] == "1");
        outDef.stockDealMode = kv.count("stock_deal_mode") ? kv["stock_deal_mode"] : "waste_draw_1";
        outDef.stockDealCount = kv.count("stock_deal_count") ? std::stoi(kv["stock_deal_count"]) : 1;
        outDef.maxRedeals = kv.count("max_redeals") ? std::stoi(kv["max_redeals"]) : 0;
        outDef.tableauDealCounts.assign(outDef.tableaus, 5);
        outDef.filePath = filePath;
        outDef.isScripted = true;
        if (kv.count("default_deck")) outDef.defaultDeckSlug = kv["default_deck"];
        if (kv.count("default_theme")) outDef.defaultTableThemeSlug = kv["default_theme"];
        if (kv.count("default_postfx")) outDef.defaultPostFxId = kv["default_postfx"];
        if (kv.count("default_ambience")) outDef.defaultAmbienceId = kv["default_ambience"];
        if (ev.hasVariable("demo_seed")) {
            outDef.demoSeed = static_cast<uint32_t>(std::max(1, ev.getVariable("demo_seed").asInt(2026)));
        }
        if (ev.hasVariable("demo_seeds")) {
            auto ds = ev.getVariable("demo_seeds");
            if (ds.isList()) {
                for (const auto& v : ds.asList()) {
                    int s = v.asInt(0);
                    if (s > 0) outDef.demoSeeds.push_back(static_cast<uint32_t>(s));
                }
                if (!outDef.demoSeeds.empty() && !ev.hasVariable("demo_seed")) {
                    outDef.demoSeed = outDef.demoSeeds.front();
                }
            }
        }
        if (ev.hasVariable("alternate_names")) {
            auto alts = ev.getVariable("alternate_names");
            if (alts.isList()) {
                for (const auto& a : alts.asList()) {
                    if (a.isString() && !a.asString().empty()) {
                        outDef.alternateNames.push_back(a.asString());
                    }
                }
            }
        }
    } else {
        outDef.name = ev.getVariable("name").asString();
        outDef.id = deriveGameId(filePath, outDef.name);

        outDef.family = ev.hasVariable("family") ? ev.getVariable("family").asString() : outDef.name;
        outDef.category = ev.hasVariable("category") ? ev.getVariable("category").asString() : outDef.family;
        if (ev.hasVariable("mechanic")) outDef.mechanic = toLowerStr(ev.getVariable("mechanic").asString());
        if (ev.hasVariable("visibility")) outDef.visibility = toLowerStr(ev.getVariable("visibility").asString());
        if (ev.hasVariable("tags")) {
            auto tv = ev.getVariable("tags");
            if (tv.isList()) {
                for (const auto& t : tv.asList()) {
                    std::string ts = toLowerStr(t.asString());
                    if (!ts.empty()) outDef.tags.push_back(std::move(ts));
                }
            }
        }
        outDef.layout = ev.hasVariable("layout") ? ev.getVariable("layout").asString() : "";
        outDef.wrapRanks = ev.getVariable("wrap_ranks").asBoolean(false);
        outDef.kingDeadEnd = ev.getVariable("king_dead_end").asBoolean(false);
        if (ev.hasVariable("tableau_build")) outDef.tableauBuild = toLowerStr(ev.getVariable("tableau_build").asString());
        if (ev.hasVariable("empty_tableau")) outDef.emptyTableau = toLowerStr(ev.getVariable("empty_tableau").asString());
        if (ev.hasVariable("move_group")) outDef.moveGroup = toLowerStr(ev.getVariable("move_group").asString());
        if (ev.hasVariable("foundation_mode")) outDef.foundationMode = toLowerStr(ev.getVariable("foundation_mode").asString());
        if (ev.hasVariable("auto_refill_tableau")) outDef.autoRefillTableau = toLowerStr(ev.getVariable("auto_refill_tableau").asString());
        if (ev.hasVariable("ribbon_rule")) outDef.ribbonRule = toLowerStr(ev.getVariable("ribbon_rule").asString());
        outDef.description = ev.hasVariable("description") ? ev.getVariable("description").asString() : "";
        outDef.decks = static_cast<uint8_t>(std::clamp(ev.getVariable("decks").asInt(1), 1, 4));
        outDef.excludeRedRoyals = ev.getVariable("exclude_red_royals").asBoolean(false);
        outDef.deckCards = static_cast<uint16_t>(std::clamp(ev.getVariable("deck_cards").asInt(outDef.excludeRedRoyals ? outDef.decks * 44 : 0), 0, 416));
        outDef.suitCount = static_cast<uint8_t>(std::clamp(ev.getVariable("suit_count").asInt(4), 1, 4));
        outDef.jokers = static_cast<uint8_t>(std::clamp(ev.getVariable("jokers").asInt(0), 0, 2));
        outDef.gridCols = static_cast<uint8_t>(std::clamp(ev.getVariable("grid_cols").asInt(0), 0, 20));
        if (ev.hasVariable("supports_solver")) {
            outDef.supportsSolver = ev.getVariable("supports_solver").asBoolean(true);
        }
        if (ev.hasVariable("prefer_curated_solvable")) {
            outDef.preferCuratedSolvable = ev.getVariable("prefer_curated_solvable").asBoolean(false);
        }
        if (ev.hasVariable("dynamic_layout")) {
            outDef.dynamicLayout = ev.getVariable("dynamic_layout").asBoolean(false);
        }
        if (ev.hasVariable("allow_undo")) {
            outDef.allowUndo = ev.getVariable("allow_undo").asBoolean(true);
        }
        if (ev.hasVariable("exclude_ranks")) {
            auto er = ev.getVariable("exclude_ranks");
            if (er.isList()) {
                for (const auto& v : er.asList()) {
                    int r = v.asInt(0);
                    if (r >= 1 && r <= 13) outDef.excludeRanks.push_back(static_cast<uint8_t>(r));
                }
            }
        }
        outDef.tableaus = static_cast<uint8_t>(std::clamp(ev.getVariable("tableaus").asInt(7), 1, 104));
        outDef.foundations = static_cast<uint8_t>(std::clamp(ev.getVariable("foundations").asInt(4), 1, 8));
        outDef.freecells = static_cast<uint8_t>(std::clamp(ev.getVariable("freecells").asInt(0), 0, 24));

        if (ev.hasVariable("tableau_deal_counts")) {
            auto val = ev.getVariable("tableau_deal_counts");
            if (val.isList()) {
                outDef.tableauDealCounts.clear();
                for (const auto& c : val.asList()) {
                    outDef.tableauDealCounts.push_back(static_cast<uint8_t>(c.asInt(5)));
                }
            }
        }
        if (outDef.tableauDealCounts.empty()) {
            outDef.tableauDealCounts.assign(outDef.tableaus, 5);
        }

        outDef.tableauAllFaceUp = ev.getVariable("tableau_all_face_up").asBoolean(false);
        outDef.foundationStarterCard = ev.getVariable("foundation_starter_card").asBoolean(false);
        outDef.stockDealMode = ev.getVariable("stock_deal_mode").asString();
        if (outDef.stockDealMode.empty()) outDef.stockDealMode = "waste_draw_1";
        outDef.stockDealCount = ev.getVariable("stock_deal_count").asInt(1);
        outDef.maxRedeals = ev.getVariable("max_redeals").asInt(0);
        outDef.filePath = filePath;
        outDef.isScripted = true;
        if (ev.hasVariable("default_deck")) outDef.defaultDeckSlug = ev.getVariable("default_deck").asString();
        if (ev.hasVariable("default_theme")) outDef.defaultTableThemeSlug = ev.getVariable("default_theme").asString();
        if (ev.hasVariable("default_postfx")) outDef.defaultPostFxId = ev.getVariable("default_postfx").asString();
        if (ev.hasVariable("default_ambience")) outDef.defaultAmbienceId = ev.getVariable("default_ambience").asString();
        if (ev.hasVariable("demo_seed")) {
            outDef.demoSeed = static_cast<uint32_t>(std::max(1, ev.getVariable("demo_seed").asInt(2026)));
        }
        if (ev.hasVariable("demo_seeds")) {
            auto ds = ev.getVariable("demo_seeds");
            if (ds.isList()) {
                for (const auto& v : ds.asList()) {
                    int s = v.asInt(0);
                    if (s > 0) outDef.demoSeeds.push_back(static_cast<uint32_t>(s));
                }
                if (!outDef.demoSeeds.empty() && !ev.hasVariable("demo_seed")) {
                    outDef.demoSeed = outDef.demoSeeds.front();
                }
            }
        }
        if (ev.hasVariable("alternate_names")) {
            auto alts = ev.getVariable("alternate_names");
            if (alts.isList()) {
                for (const auto& a : alts.asList()) {
                    if (a.isString() && !a.asString().empty()) {
                        outDef.alternateNames.push_back(a.asString());
                    }
                }
            }
        }
    }

    // Match to native variant if applicable
    std::string famLower = toLowerStr(outDef.family);
    std::string nameLower = toLowerStr(outDef.name);

    if (outDef.layout.empty() || outDef.layout == "columns") {
        if (famLower == "pyramid" || nameLower.find("pyramid") != std::string::npos || outDef.id == "giza") {
            outDef.layout = "pyramid";
        } else if (famLower == "canfield" || outDef.id == "canfield" || outDef.id == "rainbow") {
            outDef.layout = "canfield";
        } else if (famLower == "fan" || outDef.id == "the_fan" || outDef.id == "la_belle_lucie" || outDef.tableaus > 12) {
            outDef.layout = "fan_grid";
        } else if (famLower == "clock" || nameLower.find("clock") != std::string::npos) {
            outDef.layout = "radial_clock";
        } else if (outDef.id == "tri_peaks" || outDef.id == "tripeaks") {
            outDef.layout = "tripeaks";
        } else {
            outDef.layout = "columns";
        }
    }
    if (nameLower.find("golf") != std::string::npos || famLower.find("golf") != std::string::npos) {
        outDef.nativeVariant = GameVariant::Golf;
    } else if (outDef.id == "spiderette_one_suit") {
        outDef.nativeVariant = GameVariant::Spider1Suit;
    } else if (outDef.id == "spiderette_two_suits") {
        outDef.nativeVariant = GameVariant::Spider2Suits;
    } else if (outDef.id == "spiderette" || nameLower == "spiderette") {
        outDef.nativeVariant = GameVariant::Spider4Suits;
    } else if (outDef.id == "spider_1_suit" || outDef.id == "spider_2_suits" || outDef.id == "spider_3_suits" || outDef.id == "spider_4_suits") {
        if (nameLower.find("1") != std::string::npos) outDef.nativeVariant = GameVariant::Spider1Suit;
        else if (nameLower.find("2") != std::string::npos) outDef.nativeVariant = GameVariant::Spider2Suits;
        else if (nameLower.find("3") != std::string::npos) outDef.nativeVariant = GameVariant::Spider3Suits;
        else outDef.nativeVariant = GameVariant::Spider4Suits;
    } else if (nameLower.find("freecell") != std::string::npos) {
        outDef.nativeVariant = GameVariant::FreeCell;
    } else if (nameLower.find("draw 3") != std::string::npos) {
        outDef.nativeVariant = GameVariant::KlondikeDraw3;
    } else if (nameLower.find("draw 1") != std::string::npos) {
        outDef.nativeVariant = GameVariant::KlondikeDraw1;
    } else {
        outDef.nativeVariant = GameVariant::CustomScript;
    }

    return true;
}

namespace {
void inferClassificationDefaults(SolitaireGameDef& entry) {
    auto lower = [](std::string s) {
        for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return s;
    };
    const std::string fam = lower(entry.family);
    const std::string cat = lower(entry.category);
    const std::string lay = lower(entry.layout);

    if (entry.mechanic.empty()) {
        if (lay == "pyramid" || fam == "pyramid" || cat == "adding") {
            entry.mechanic = "pairing";
        } else if (fam == "golf" || cat == "golf" || lay == "tripeaks" || lay == "radial_clock") {
            entry.mechanic = "clearing";
        } else if (fam == "memory" || cat == "matching") {
            entry.mechanic = "matching";
        } else if (fam == "scoundrel" || cat == "rpg") {
            entry.mechanic = "rpg";
        } else {
            entry.mechanic = "building";
        }
    }
    if (entry.visibility.empty()) {
        if (entry.mechanic == "matching" || entry.mechanic == "rpg") {
            entry.visibility = "closed";
        } else if (entry.tableauAllFaceUp && entry.stockDealMode == "none") {
            entry.visibility = "open";
        } else {
            entry.visibility = "half_open";
        }
    }
    if (entry.mechanic == "clearing" && !entry.wrapRanks && !entry.kingDeadEnd) {
        if (lay == "tripeaks" || lay == "radial_clock" || entry.id == "black_hole") {
            entry.wrapRanks = true;
        } else if (entry.id == "golf") {
            entry.kingDeadEnd = true;
        }
    }
    if (entry.foundationMode.empty()) {
        if (fam == "spider" || fam == "scorpion" || entry.id == "spiderette" || entry.id == "scorpion" || entry.id == "wasp") {
            entry.foundationMode = "completed_run";
        } else if (lay == "canfield" || fam == "canfield") {
            entry.foundationMode = "canfield_wrap";
        } else {
            entry.foundationMode = "suit_up";
        }
    }
    if (entry.tableauBuild.empty()) {
        if (entry.mechanic != "building") {
            entry.tableauBuild = "none";
        } else if (entry.foundationMode == "completed_run" && fam != "scorpion" && entry.id != "scorpion" && entry.id != "wasp") {
            entry.tableauBuild = "any_suit";
        } else if (entry.id == "bakers_dozen" || entry.id == "rainbow") {
            entry.tableauBuild = "any_suit";
        } else if (entry.id == "bakers_game" || entry.id == "eight_off" || entry.id == "seahaven_towers" ||
                   entry.id == "la_belle_lucie" || entry.id == "the_fan" || entry.id == "russian_solitaire" ||
                   fam == "fortythieves" || fam == "forty thieves" || fam == "scorpion" || entry.id == "scorpion" || entry.id == "wasp") {
            entry.tableauBuild = "same_suit";
        } else {
            entry.tableauBuild = "alt_color";
        }
    }
    if (entry.emptyTableau.empty()) {
        if (entry.mechanic != "building") {
            entry.emptyTableau = "none";
        } else if (entry.id == "bakers_dozen" || entry.id == "la_belle_lucie") {
            entry.emptyTableau = "none";
        } else if (entry.id == "freecell" || entry.id == "bakers_game" || fam == "fortythieves" || fam == "forty thieves" ||
                   entry.id == "wasp" || entry.id == "easthaven" ||
                   (entry.foundationMode == "completed_run" && entry.id != "scorpion")) {
            entry.emptyTableau = "any";
        } else if (fam == "klondike" || fam == "yukon" || fam == "scorpion" || fam == "fan" ||
                   entry.id == "klondike_draw_1" || entry.id == "klondike_draw_3" || entry.id == "scorpion") {
            entry.emptyTableau = "king";
        } else {
            entry.emptyTableau = "custom";
        }
    }
    if (entry.moveGroup.empty()) {
        if (entry.mechanic != "building") {
            entry.moveGroup = "single";
        } else if (entry.foundationMode == "canfield_wrap") {
            entry.moveGroup = "whole_column";
        } else if (fam == "yukon" || fam == "scorpion" || entry.id == "scorpion" || entry.id == "wasp") {
            entry.moveGroup = "any_face_up";
        } else if (fam == "fortythieves" || fam == "forty thieves" || fam == "fan" || lay == "fan_grid" || entry.id == "bakers_dozen") {
            entry.moveGroup = "single";
        } else {
            entry.moveGroup = "ordered";
        }
    }
}
} // namespace

void GameRegistry::registerGame(const SolitaireGameDef& def) {
    SolitaireGameDef entry = def;
    inferClassificationDefaults(entry);
    for (const auto& s : series_) {
        for (size_t idx = 0; idx < s.gameIds.size(); ++idx) {
            if (s.gameIds[idx] == entry.id) {
                if (entry.seriesId.empty()) entry.seriesId = s.id;
                if (entry.seriesName.empty()) entry.seriesName = s.name;
                if (entry.seriesOrder == 0) entry.seriesOrder = static_cast<int32_t>(idx + 1);
                if (entry.defaultPresetId.empty() && !s.presetId.empty()) entry.defaultPresetId = s.presetId;
                break;
            }
        }
    }
    for (auto& g : games_) {
        if ((!entry.id.empty() && g.id == entry.id) || (entry.id.empty() && g.name == entry.name)) {
            if (entry.nativeVariant == GameVariant::CustomScript && g.nativeVariant != GameVariant::CustomScript) {
                entry.nativeVariant = g.nativeVariant;
            }
            g = entry;
            return;
        }
    }
    games_.push_back(std::move(entry));
}

void GameRegistry::registerSeries(const GameSeriesDef& series) {
    if (series.id.empty()) return;
    bool updated = false;
    for (auto& s : series_) {
        if (s.id == series.id) {
            s = series;
            updated = true;
            break;
        }
    }
    if (!updated) {
        series_.push_back(series);
    }
    for (size_t idx = 0; idx < series.gameIds.size(); ++idx) {
        for (auto& g : games_) {
            if (g.id == series.gameIds[idx]) {
                if (g.seriesId.empty()) g.seriesId = series.id;
                if (g.seriesName.empty()) g.seriesName = series.name;
                if (g.seriesOrder == 0) g.seriesOrder = static_cast<int32_t>(idx + 1);
                if (g.defaultPresetId.empty() && !series.presetId.empty()) g.defaultPresetId = series.presetId;
            }
        }
    }
}

const GameSeriesDef* GameRegistry::findSeriesById(const std::string& id) const noexcept {
    for (const auto& s : series_) {
        if (s.id == id) return &s;
    }
    return nullptr;
}

const SolitaireGameDef* GameRegistry::findById(const std::string& id) const noexcept {
    for (const auto& g : games_) {
        if (g.id == id) return &g;
    }
    return nullptr;
}

const SolitaireGameDef* GameRegistry::findByName(const std::string& name) const noexcept {
    for (const auto& g : games_) {
        if (g.name == name) return &g;
    }
    return nullptr;
}

const SolitaireGameDef* GameRegistry::findByVariant(GameVariant v) const noexcept {
    for (const auto& g : games_) {
        if (g.nativeVariant == v) return &g;
    }
    return games_.empty() ? nullptr : &games_[0];
}

int naturalCompare(const std::string& a, const std::string& b) noexcept {
    size_t i = 0;
    size_t j = 0;
    const size_t na = a.size();
    const size_t nb = b.size();

    while (i < na && j < nb) {
        const unsigned char ca = static_cast<unsigned char>(a[i]);
        const unsigned char cb = static_cast<unsigned char>(b[j]);

        if (std::isdigit(ca) && std::isdigit(cb)) {
            const size_t startA = i;
            const size_t startB = j;
            while (i < na && std::isdigit(static_cast<unsigned char>(a[i]))) ++i;
            while (j < nb && std::isdigit(static_cast<unsigned char>(b[j]))) ++j;

            size_t nzA = startA;
            size_t nzB = startB;
            while (nzA < i && a[nzA] == '0') ++nzA;
            while (nzB < j && b[nzB] == '0') ++nzB;

            const size_t lenA = i - nzA;
            const size_t lenB = j - nzB;
            if (lenA != lenB) return (lenA < lenB) ? -1 : 1;

            for (size_t k = 0; k < lenA; ++k) {
                if (a[nzA + k] != b[nzB + k]) {
                    return (a[nzA + k] < b[nzB + k]) ? -1 : 1;
                }
            }
            const size_t rawA = i - startA;
            const size_t rawB = j - startB;
            if (rawA != rawB) return (rawA < rawB) ? -1 : 1;
        } else {
            const int la = std::tolower(ca);
            const int lb = std::tolower(cb);
            if (la != lb) return (la < lb) ? -1 : 1;
            ++i;
            ++j;
        }
    }
    if (i < na) return 1;
    if (j < nb) return -1;
    return 0;
}

int effectiveCardCount(const SolitaireGameDef& def) noexcept {
    if (def.deckCards > 0) return static_cast<int>(def.deckCards);
    const int decks = std::max(1, static_cast<int>(def.decks));
    const int suits = (def.suitCount > 0 && def.suitCount <= 4) ? static_cast<int>(def.suitCount) : 4;
    const int ranks = std::max(0, 13 - static_cast<int>(def.excludeRanks.size()));
    int total = decks * (suits * ranks + static_cast<int>(def.jokers));
    if (def.excludeRedRoyals) {
        total = std::max(0, total - 8 * decks);
    }
    return total;
}

std::string gameDocsUrl(const SolitaireGameDef& def) {
    if (!def.docSlug.empty()) {
        return "https://solitaireengine.org/docs/games/" + def.docSlug;
    }
    return "https://solitaireengine.org/docs/";
}

const char* skillLevelLabel(uint8_t level) noexcept {
    switch (level) {
        case 1: return tr("skill.1", "Pure Luck").data();
        case 2: return tr("skill.2", "Mostly Luck").data();
        case 3: return tr("skill.3", "Balanced").data();
        case 4: return tr("skill.4", "Mostly Skill").data();
        case 5: return tr("skill.5", "Pure Skill").data();
        default: return tr("skill.3", "Balanced").data();
    }
}

const char* gameSortModeKey(GameSortMode mode) noexcept {
    switch (mode) {
        case GameSortMode::NameAsc:        return "name_asc";
        case GameSortMode::NameDesc:       return "name_desc";
        case GameSortMode::FamilyAsc:      return "family_asc";
        case GameSortMode::DecksAsc:       return "decks_asc";
        case GameSortMode::DecksDesc:      return "decks_desc";
        case GameSortMode::FavoritesFirst: return "favorites";
        case GameSortMode::RecentlyPlayed: return "recent";
        case GameSortMode::PopularityDesc: return "popularity";
        case GameSortMode::SkillDesc:      return "skill_desc";
        case GameSortMode::SkillAsc:       return "skill_asc";
        case GameSortMode::InventorAsc:    return "inventor_asc";
    }
    return "name_asc";
}

GameSortMode gameSortModeFromKey(const std::string& key) noexcept {
    if (key == "name_desc")    return GameSortMode::NameDesc;
    if (key == "family_asc")   return GameSortMode::FamilyAsc;
    if (key == "decks_asc")    return GameSortMode::DecksAsc;
    if (key == "decks_desc")   return GameSortMode::DecksDesc;
    if (key == "favorites")    return GameSortMode::FavoritesFirst;
    if (key == "recent")       return GameSortMode::RecentlyPlayed;
    if (key == "popularity")   return GameSortMode::PopularityDesc;
    if (key == "skill_desc")   return GameSortMode::SkillDesc;
    if (key == "skill_asc")    return GameSortMode::SkillAsc;
    if (key == "inventor_asc") return GameSortMode::InventorAsc;
    return GameSortMode::NameAsc;
}

const char* gameSortModeLabel(GameSortMode mode) noexcept {
    switch (mode) {
        case GameSortMode::NameAsc:        return tr("sort.name_asc", "Name (A-Z)").data();
        case GameSortMode::NameDesc:       return tr("sort.name_desc", "Name (Z-A)").data();
        case GameSortMode::FamilyAsc:      return tr("sort.family", "Family").data();
        case GameSortMode::DecksAsc:       return tr("sort.decks", "Decks / Cards").data();
        case GameSortMode::DecksDesc:      return tr("sort.decks", "Decks / Cards").data();
        case GameSortMode::FavoritesFirst: return tr("sort.favorites", "Favorites First").data();
        case GameSortMode::RecentlyPlayed: return tr("sort.recent", "Recently Played").data();
        case GameSortMode::PopularityDesc: return tr("sort.popularity", "Popularity").data();
        case GameSortMode::SkillDesc:      return tr("sort.skill_desc", "Skill (Highest)").data();
        case GameSortMode::SkillAsc:       return tr("sort.skill_asc", "Skill (Luck First)").data();
        case GameSortMode::InventorAsc:    return tr("sort.inventor", "Inventor (A-Z)").data();
    }
    return tr("sort.name_asc", "Name (A-Z)").data();
}

const char* gameSortModeShortLabel(GameSortMode mode) noexcept {
    switch (mode) {
        case GameSortMode::NameAsc:        return "A-Z";
        case GameSortMode::NameDesc:       return "Z-A";
        case GameSortMode::FamilyAsc:      return tr("sort.short.family", "Family").data();
        case GameSortMode::DecksAsc:       return tr("sort.short.cards_asc", "Cards +").data();
        case GameSortMode::DecksDesc:      return tr("sort.short.cards_desc", "Cards -").data();
        case GameSortMode::FavoritesFirst: return tr("sort.short.favs", "Favs").data();
        case GameSortMode::RecentlyPlayed: return tr("sort.short.recent", "Recent").data();
        case GameSortMode::PopularityDesc: return tr("sort.short.popular", "Popular").data();
        case GameSortMode::SkillDesc:      return tr("sort.short.skill_desc", "Skill -").data();
        case GameSortMode::SkillAsc:       return tr("sort.short.skill_asc", "Skill +").data();
        case GameSortMode::InventorAsc:    return tr("sort.short.inventor", "Inventor").data();
    }
    return "A-Z";
}

const char* gameSortModeBadge(GameSortMode mode) noexcept {
    switch (mode) {
        case GameSortMode::NameAsc:        return "Default";
        case GameSortMode::NameDesc:       return "";
        case GameSortMode::FamilyAsc:      return "A-Z";
        case GameSortMode::DecksAsc:       return "Fewest";
        case GameSortMode::DecksDesc:      return "Most";
        case GameSortMode::FavoritesFirst: return "";
        case GameSortMode::RecentlyPlayed: return "";
        case GameSortMode::PopularityDesc: return "Top";
        case GameSortMode::SkillDesc:      return "Pure Skill";
        case GameSortMode::SkillAsc:       return "Pure Luck";
        case GameSortMode::InventorAsc:    return "A-Z";
    }
    return "";
}

std::vector<const SolitaireGameDef*> GameRegistry::searchPtrs(
    const std::string& query,
    const std::string& category,
    const std::string& mechanic,
    const std::string& visibility,
    const std::string& family,
    int decks,
    const std::string& inventor,
    int skillLevel
) const {
    std::vector<const SolitaireGameDef*> results;
    results.reserve(games_.size());
    std::string q = toLowerStr(query);
    std::string cat = toLowerStr(category);
    std::string mech = toLowerStr(mechanic);
    std::string vis = toLowerStr(visibility);
    std::string fam = toLowerStr(family);
    std::string inv = toLowerStr(inventor);

    for (const auto& g : games_) {
        if (cat == "favorites") {
            if (!favoritePredicate_ || !favoritePredicate_(g.id)) continue;
        } else if (cat == "infinite") {
            bool isInf = false;
            for (const auto& tag : g.tags) {
                std::string t = toLowerStr(tag);
                if (t == "infinite" || t == "procedural") { isInf = true; break; }
            }
            if (!isInf) continue;
        } else if (cat == "series") {
            if (g.seriesId.empty()) continue;
        } else if (cat != "all" && !cat.empty()) {
            std::string gCat = toLowerStr(g.category);
            std::string gFam = toLowerStr(g.family);
            std::string gSer = toLowerStr(g.seriesName);
            if (gCat != cat && gFam != cat && gSer != cat && toLowerStr(g.seriesId) != cat) continue;
        }
        if (fam != "all" && !fam.empty() && toLowerStr(g.family) != fam) {
            continue;
        }
        if (decks > 0 && static_cast<int>(g.decks) != decks) {
            continue;
        }
        if (inv != "all" && !inv.empty()) {
            bool invMatch = false;
            for (const auto& slug : g.inventors) {
                if (toLowerStr(slug) == inv) { invMatch = true; break; }
            }
            if (!invMatch) continue;
        }
        if (skillLevel > 0 && static_cast<int>(g.skillLevel) != skillLevel) {
            continue;
        }
        if (mech != "all" && !mech.empty() && toLowerStr(g.mechanic) != mech) {
            continue;
        }
        if (vis != "all" && vis != "any" && !vis.empty()) {
            std::string gVis = toLowerStr(g.visibility);
            if (gVis == "hidden") gVis = "closed";
            if (vis == "hidden") vis = "closed";
            if (gVis != vis) continue;
        }
        if (q.empty()) {
            results.push_back(&g);
            continue;
        }
        bool matched =
            toLowerStr(g.name).find(q) != std::string::npos ||
            toLowerStr(g.family).find(q) != std::string::npos ||
            toLowerStr(g.seriesName).find(q) != std::string::npos ||
            toLowerStr(g.mechanic).find(q) != std::string::npos ||
            toLowerStr(g.visibility).find(q) != std::string::npos ||
            toLowerStr(g.description).find(q) != std::string::npos;
        if (!matched) {
            for (const auto& alt : g.alternateNames) {
                if (toLowerStr(alt).find(q) != std::string::npos) { matched = true; break; }
            }
        }
        if (!matched) {
            for (const auto& iname : g.inventorNames) {
                if (toLowerStr(iname).find(q) != std::string::npos) { matched = true; break; }
            }
        }
        if (!matched) {
            for (const auto& tag : g.tags) {
                if (toLowerStr(tag).find(q) != std::string::npos) { matched = true; break; }
            }
        }
        if (matched) {
            results.push_back(&g);
        }
    }
    return results;
}

std::vector<SolitaireGameDef> GameRegistry::search(
    const std::string& query,
    const std::string& category,
    const std::string& mechanic,
    const std::string& visibility,
    const std::string& family,
    int decks,
    const std::string& inventor,
    int skillLevel
) const {
    auto ptrs = searchPtrs(query, category, mechanic, visibility, family, decks, inventor, skillLevel);
    std::vector<SolitaireGameDef> results;
    results.reserve(ptrs.size());
    for (const SolitaireGameDef* g : ptrs) {
        results.push_back(*g);
    }
    return results;
}

std::vector<std::pair<std::string, std::string>> GameRegistry::inventors() const {
    struct Entry {
        std::string slug;
        std::string name;
        std::string sortKey;
        bool isSpecial{false};
    };
    std::vector<Entry> list;
    std::unordered_set<std::string> seen;
    for (const auto& g : games_) {
        for (size_t i = 0; i < g.inventors.size(); ++i) {
            const std::string slug = toLowerStr(g.inventors[i]);
            if (slug.empty() || !seen.insert(slug).second) continue;
            std::string name = (i < g.inventorNames.size() && !g.inventorNames[i].empty())
                                   ? g.inventorNames[i]
                                   : slug;
            bool special = (slug == "traditional" || slug == "solengine");
            std::string sortKey = (i == 0 && !g.inventorSort.empty()) ? g.inventorSort : name;
            if (slug == "traditional") sortKey = "zzzz_Traditional";
            else if (slug == "solengine") sortKey = "zzzy_SolEngine";
            list.push_back({slug, std::move(name), std::move(sortKey), special});
        }
    }
    std::sort(list.begin(), list.end(), [](const Entry& a, const Entry& b) {
        if (a.isSpecial != b.isSpecial) return !a.isSpecial;
        return naturalCompare(a.sortKey, b.sortKey) < 0;
    });
    std::vector<std::pair<std::string, std::string>> out;
    out.reserve(list.size());
    for (auto& e : list) {
        out.emplace_back(std::move(e.slug), std::move(e.name));
    }
    return out;
}

std::vector<const SolitaireGameDef*> GameRegistry::findRelatedGames(
    const SolitaireGameDef& def,
    size_t maxCount
) const {
    if (maxCount == 0 || games_.empty()) return {};

    const std::string targetFam = toLowerStr(def.family);
    const std::string targetCat = toLowerStr(def.category);
    const std::string targetSeries = toLowerStr(def.seriesId);
    std::unordered_set<std::string> targetTags;
    for (const auto& t : def.tags) {
        if (!t.empty()) targetTags.insert(toLowerStr(t));
    }

    struct Scored {
        const SolitaireGameDef* ptr;
        int score;
    };
    std::vector<Scored> candidates;
    candidates.reserve(games_.size());

    for (const auto& g : games_) {
        if (g.id == def.id) continue;

        int score = 0;
        const std::string gFam = toLowerStr(g.family);
        if (!targetFam.empty() && gFam == targetFam) {
            score += 100;
            // Surface the eponymous parent game (e.g. "Salic Law" in family "Salic Law") first
            if (toLowerStr(g.name) == targetFam) {
                score += 14;
            }
        }
        if (!targetSeries.empty() && toLowerStr(g.seriesId) == targetSeries) {
            score += 70;
        }
        if (!def.layout.empty() && g.layout == def.layout) {
            score += (def.layout == "columns") ? 8 : 22;
        }
        if (!def.mechanic.empty() && g.mechanic == def.mechanic) {
            score += 16;
        }
        const std::string gCat = toLowerStr(g.category);
        if (!targetCat.empty() && targetCat != "custom" && gCat == targetCat) {
            score += 12;
        }
        if (!def.tableauBuild.empty() && def.tableauBuild != "none" && g.tableauBuild == def.tableauBuild) {
            score += 8;
        }
        if (g.decks == def.decks) {
            score += 5;
        }
        if (!def.visibility.empty() && g.visibility == def.visibility) {
            score += 4;
        }
        if (!targetTags.empty() && !g.tags.empty()) {
            int shared = 0;
            for (const auto& t : g.tags) {
                if (targetTags.count(toLowerStr(t)) > 0) {
                    if (++shared <= 4) score += 6;
                }
            }
        }
        if (score >= 20) {
            candidates.push_back({&g, score});
        }
    }

    std::sort(candidates.begin(), candidates.end(), [](const Scored& a, const Scored& b) {
        if (a.score != b.score) return a.score > b.score;
        if (a.ptr->popularity != b.ptr->popularity) return a.ptr->popularity > b.ptr->popularity;
        return naturalCompare(a.ptr->name, b.ptr->name) < 0;
    });

    std::vector<const SolitaireGameDef*> out;
    const size_t n = std::min(maxCount, candidates.size());
    out.reserve(n);
    for (size_t i = 0; i < n; ++i) {
        out.push_back(candidates[i].ptr);
    }
    return out;
}

std::vector<std::string> GameRegistry::families() const {
    std::vector<std::string> fams;
    std::unordered_set<std::string> seen;
    for (const auto& g : games_) {
        if (g.family.empty()) continue;
        std::string key = toLowerStr(g.family);
        if (seen.insert(key).second) {
            fams.push_back(g.family);
        }
    }
    std::sort(fams.begin(), fams.end(), [](const std::string& a, const std::string& b) {
        return naturalCompare(a, b) < 0;
    });
    return fams;
}

std::vector<std::string> GameRegistry::categories() const {
    std::vector<std::string> cats;
    cats.push_back("ALL");
    cats.push_back("FAVORITES");
    cats.push_back("INFINITE");
    if (!series_.empty()) {
        cats.push_back("SERIES");
    }
    cats.push_back("POPULAR");
    cats.push_back("SPIDER");
    cats.push_back("GOLF");
    cats.push_back("FREECELL");
    cats.push_back("KLONDIKE");
    cats.push_back("ADDING");

    for (const auto& g : games_) {
        std::string c = g.category;
        for (char& ch : c) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
        if (std::find(cats.begin(), cats.end(), c) == cats.end()) {
            cats.push_back(c);
        }
    }
    return cats;
}

} // namespace solengine
