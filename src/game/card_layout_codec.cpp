#include "solengine/card_layout_codec.hpp"
#include "solengine/json_parser.hpp"
#include "eatsbits/ui/base64.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace solengine {

namespace {

constexpr float kEps = 1e-4f;

double round4(double v) noexcept {
    const double r = std::round(v * 10000.0) / 10000.0;
    return (std::abs(r) < 1e-6) ? 0.0 : r;
}

bool vec2Equal(float ax, float ay, float bx, float by) noexcept {
    return std::abs(ax - bx) <= kEps && std::abs(ay - by) <= kEps;
}

bool vec2Zero(float x, float y) noexcept {
    return std::abs(x) <= kEps && std::abs(y) <= kEps;
}

char rankToChar(uint8_t rank) noexcept {
    switch (rank) {
        case 1:  return 'A';
        case 2:  return '2';
        case 3:  return '3';
        case 4:  return '4';
        case 5:  return '5';
        case 6:  return '6';
        case 7:  return '7';
        case 8:  return '8';
        case 9:  return '9';
        case 10: return 'T';
        case 11: return 'J';
        case 12: return 'Q';
        case 13: return 'K';
        default: return 'A';
    }
}

char suitToChar(uint8_t suit) noexcept {
    switch (suit) {
        case 0: return 'S';
        case 1: return 'H';
        case 2: return 'D';
        case 3: return 'C';
        default: return 'S';
    }
}

} // namespace

std::string formatCardLayoutToken(const CardLayoutToken& tok) {
    std::string out;
    out.reserve(6);
    if (!tok.faceUp) out.push_back('~');
    if (tok.isJoker) {
        out.push_back('J');
        out.push_back((tok.suit == 1 || tok.suit == 2) ? 'R' : 'B');
    } else {
        out.push_back(rankToChar(tok.rank));
        out.push_back(suitToChar(tok.suit));
    }
    if (tok.deckCopy > 0) {
        out.push_back('#');
        out += std::to_string(tok.deckCopy);
    }
    return out;
}

bool parseCardLayoutToken(const std::string& tokenStr, CardLayoutToken& outTok) {
    outTok = CardLayoutToken{};
    if (tokenStr.empty()) return false;

    size_t pos = 0;
    while (pos < tokenStr.size() && std::isspace(static_cast<unsigned char>(tokenStr[pos]))) ++pos;
    if (pos >= tokenStr.size()) return false;

    if (tokenStr[pos] == '~' || tokenStr[pos] == '!') {
        outTok.faceUp = false;
        ++pos;
    } else {
        outTok.faceUp = true;
    }

    size_t hashPos = tokenStr.find('#', pos);
    std::string body = (hashPos == std::string::npos)
        ? tokenStr.substr(pos)
        : tokenStr.substr(pos, hashPos - pos);
    while (!body.empty() && std::isspace(static_cast<unsigned char>(body.back()))) {
        body.pop_back();
    }
    if (hashPos != std::string::npos && hashPos + 1 < tokenStr.size()) {
        try {
            int copyIdx = std::stoi(tokenStr.substr(hashPos + 1));
            if (copyIdx > 0 && copyIdx <= 255) {
                outTok.deckCopy = static_cast<uint8_t>(copyIdx);
            }
        } catch (...) {}
    }

    if (body.size() < 2 || body.size() > 3) return false;
    std::string up = body;
    for (char& c : up) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));

    if (up == "JB" || up == "JR") {
        outTok.isJoker = true;
        outTok.rank = 1;
        outTok.suit = (up[1] == 'R') ? 1u : 0u;
        return true;
    }

    uint8_t rank = 0;
    char suitCh = 0;
    if (up.size() == 3 && up[0] == '1' && up[1] == '0') {
        rank = 10;
        suitCh = up[2];
    } else if (up.size() == 2) {
        switch (up[0]) {
            case 'A': rank = 1; break;
            case '2': rank = 2; break;
            case '3': rank = 3; break;
            case '4': rank = 4; break;
            case '5': rank = 5; break;
            case '6': rank = 6; break;
            case '7': rank = 7; break;
            case '8': rank = 8; break;
            case '9': rank = 9; break;
            case 'T': rank = 10; break;
            case 'J': rank = 11; break;
            case 'Q': rank = 12; break;
            case 'K': rank = 13; break;
            default: return false;
        }
        suitCh = up[1];
    } else {
        return false;
    }

    uint8_t suit = 0;
    switch (suitCh) {
        case 'S': suit = 0; break;
        case 'H': suit = 1; break;
        case 'D': suit = 2; break;
        case 'C': suit = 3; break;
        default: return false;
    }

    outTok.isJoker = false;
    outTok.rank = rank;
    outTok.suit = suit;
    return true;
}

std::string serializeCardLayoutJson(const CardLayoutDoc& doc) {
    json::Object root;
    root["spec"] = doc.spec.empty() ? std::string("card-layout/1") : doc.spec;
    if (!doc.name.empty()) root["name"] = doc.name;
    if (!doc.author.empty()) root["author"] = doc.author;
    if (!doc.description.empty()) root["description"] = doc.description;
    if (!doc.tags.empty()) {
        json::Array tagsArr;
        for (const auto& t : doc.tags) tagsArr.push_back(json::Value{t});
        root["tags"] = tagsArr;
    }
    if (!doc.mode.empty() && doc.mode != "auto") root["mode"] = doc.mode;
    if (!doc.fit.empty() && doc.fit != "uniform") root["fit"] = doc.fit;
    if (!doc.origin.empty() && doc.origin != "center") root["origin"] = doc.origin;
    if (std::abs(doc.cardAspect - 1.4f) > 0.001f) root["card_aspect"] = round4(doc.cardAspect);
    root["decks"] = std::max(1, doc.decks);
    if (doc.jokers > 0) root["jokers"] = doc.jokers;
    if (doc.seats > 1) root["seats"] = doc.seats;
    if (doc.seed != 0u) root["seed"] = static_cast<double>(doc.seed);

    json::Array pilesArr;
    pilesArr.reserve(doc.piles.size());
    for (size_t i = 0; i < doc.piles.size(); ++i) {
        const auto& p = doc.piles[i];
        json::Object po;
        po["id"] = p.id.empty() ? ("p" + std::to_string(i)) : p.id;
        if (!p.role.empty() && p.role != "tableau") po["role"] = p.role;
        if (p.owner.has_value()) po["owner"] = *p.owner;
        if (!p.visibility.empty() && p.visibility != "public") po["visibility"] = p.visibility;

        po["x"] = round4(p.x);
        po["y"] = round4(p.y);
        if (std::abs(p.rot) > 0.01f) po["rot"] = round4(p.rot);
        if (p.z != 0) po["z"] = p.z;
        if (!p.slot) po["slot"] = false;

        const bool hasDown = !vec2Zero(p.fanDownX, p.fanDownY);
        const bool hasUp = !vec2Zero(p.fanUpX, p.fanUpY);
        if (hasDown || hasUp) {
            if (vec2Equal(p.fanDownX, p.fanDownY, p.fanUpX, p.fanUpY)) {
                json::Array fanArr;
                fanArr.push_back(json::Value{round4(p.fanUpX)});
                fanArr.push_back(json::Value{round4(p.fanUpY)});
                po["fan"] = fanArr;
            } else {
                if (hasDown) {
                    json::Array fd;
                    fd.push_back(json::Value{round4(p.fanDownX)});
                    fd.push_back(json::Value{round4(p.fanDownY)});
                    po["fan_down"] = fd;
                }
                if (hasUp) {
                    json::Array fu;
                    fu.push_back(json::Value{round4(p.fanUpX)});
                    fu.push_back(json::Value{round4(p.fanUpY)});
                    po["fan_up"] = fu;
                }
            }
        }
        if (std::abs(p.arc) > 0.01f) po["arc"] = round4(p.arc);

        if (p.hasDeal && p.deal.count > 0) {
            json::Object dealObj;
            dealObj["count"] = p.deal.count;
            dealObj["face"] = p.deal.face.empty() ? std::string("down") : p.deal.face;
            if (p.deal.face == "pattern" && !p.deal.pattern.empty()) {
                dealObj["pattern"] = p.deal.pattern;
            }
            po["deal"] = dealObj;
        }

        if (p.hasCards) {
            json::Array cardsArr;
            cardsArr.reserve(p.cards.size());
            for (const auto& tok : p.cards) {
                cardsArr.push_back(json::Value{formatCardLayoutToken(tok)});
            }
            po["cards"] = cardsArr;

            bool anyMeta = false;
            for (const auto& m : p.cardMeta) {
                if (!m.stats.empty() || !m.tags.empty()) {
                    anyMeta = true;
                    break;
                }
            }
            if (anyMeta && p.cardMeta.size() == p.cards.size()) {
                json::Array metaArr;
                for (const auto& m : p.cardMeta) {
                    if (m.stats.empty() && m.tags.empty()) {
                        metaArr.push_back(json::Value{nullptr});
                    } else {
                        json::Object mo;
                        if (!m.stats.empty()) {
                            json::Object stObj;
                            for (const auto& [k, v] : m.stats) stObj[k] = v;
                            mo["stats"] = stObj;
                        }
                        if (!m.tags.empty()) {
                            json::Array tgArr;
                            for (const auto& t : m.tags) tgArr.push_back(json::Value{t});
                            mo["tags"] = tgArr;
                        }
                        metaArr.push_back(json::Value{mo});
                    }
                }
                json::Object solExt;
                solExt["card_meta"] = metaArr;
                json::Object extObj;
                extObj["solengine"] = solExt;
                po["ext"] = extObj;
            }
        }

        pilesArr.push_back(json::Value{po});
    }
    root["piles"] = pilesArr;

    return json::stringify(json::Value{root});
}

namespace {

std::string minifyJsonText(const std::string& src) {
    std::string out;
    out.reserve(src.size());
    bool inStr = false;
    bool escaped = false;
    for (char c : src) {
        if (inStr) {
            out.push_back(c);
            if (escaped) {
                escaped = false;
            } else if (c == '\\') {
                escaped = true;
            } else if (c == '"') {
                inStr = false;
            }
        } else {
            if (c == '"') {
                inStr = true;
                out.push_back(c);
            } else if (!std::isspace(static_cast<unsigned char>(c))) {
                out.push_back(c);
            }
        }
    }
    return out;
}

} // namespace

std::string encodeCardLayoutShareCode(const CardLayoutDoc& doc) {
    const std::string mini = minifyJsonText(serializeCardLayoutJson(doc));
    std::string b64 = eatsbits::ui::base64Encode(mini.data(), mini.size());
    for (char& c : b64) {
        if (c == '+') c = '-';
        else if (c == '/') c = '_';
    }
    while (!b64.empty() && b64.back() == '=') b64.pop_back();
    return "CL1:" + b64;
}

bool parseCardLayoutJson(const std::string& jsonOrShareCode, CardLayoutDoc& outDoc, std::string* outError) {
    outDoc = CardLayoutDoc{};
    if (jsonOrShareCode.empty()) {
        if (outError) *outError = "Empty layout text";
        return false;
    }

    size_t start = 0;
    while (start < jsonOrShareCode.size() && std::isspace(static_cast<unsigned char>(jsonOrShareCode[start]))) {
        ++start;
    }
    size_t end = jsonOrShareCode.size();
    while (end > start && std::isspace(static_cast<unsigned char>(jsonOrShareCode[end - 1]))) {
        --end;
    }
    if (start >= end) {
        if (outError) *outError = "Empty layout text";
        return false;
    }

    std::string jsonText = jsonOrShareCode.substr(start, end - start);
    if (jsonText.size() > 4 &&
        (jsonText[0] == 'C' || jsonText[0] == 'c') &&
        (jsonText[1] == 'L' || jsonText[1] == 'l') &&
        jsonText[2] == '1' && jsonText[3] == ':') {
        const auto bytes = eatsbits::ui::base64Decode(std::string_view(jsonText).substr(4));
        if (bytes.empty()) {
            if (outError) *outError = "Invalid CL1 share code payload";
            return false;
        }
        jsonText.assign(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    }

    json::Value root = json::parse(jsonText);
    if (!root.isObject()) {
        if (outError) *outError = "Layout root must be a JSON object";
        return false;
    }

    const std::string spec = root["spec"].asString();
    if (spec != "card-layout/1") {
        if (outError) *outError = spec.empty() ? "Missing \"spec\": \"card-layout/1\"" : ("Unsupported layout spec: " + spec);
        return false;
    }
    if (!root["piles"].isArray()) {
        if (outError) *outError = "Layout is missing \"piles\" array";
        return false;
    }

    outDoc.spec = spec;
    outDoc.name = root["name"].asString();
    outDoc.author = root["author"].asString();
    outDoc.description = root["description"].asString();
    if (root["tags"].isArray()) {
        for (const auto& t : root["tags"].asArray()) {
            if (t.isString() && !t.asString().empty()) outDoc.tags.push_back(t.asString());
        }
    }
    if (root["mode"].isString()) outDoc.mode = root["mode"].asString();
    if (root["fit"].isString()) outDoc.fit = root["fit"].asString();
    if (root["origin"].isString()) outDoc.origin = root["origin"].asString();
    if (root["card_aspect"].isNumber()) {
        outDoc.cardAspect = std::clamp(root["card_aspect"].asFloat(1.4f), 0.5f, 3.0f);
    }
    if (root["decks"].isNumber()) outDoc.decks = std::clamp(root["decks"].asInt(1), 1, 16);
    if (root["jokers"].isNumber()) outDoc.jokers = std::clamp(root["jokers"].asInt(0), 0, 32);
    if (root["seats"].isNumber()) outDoc.seats = std::clamp(root["seats"].asInt(1), 1, 16);
    if (root["seed"].isNumber()) outDoc.seed = root["seed"].asUInt(0u);

    const auto& pilesArr = root["piles"].asArray();
    outDoc.piles.reserve(pilesArr.size());
    for (size_t i = 0; i < pilesArr.size(); ++i) {
        const auto& pv = pilesArr[i];
        if (!pv.isObject()) continue;

        CardLayoutPile p{};
        p.id = pv["id"].isString() ? pv["id"].asString() : ("p" + std::to_string(i));
        if (pv["role"].isString() && !pv["role"].asString().empty()) p.role = pv["role"].asString();
        if (pv["owner"].isNumber()) p.owner = pv["owner"].asInt(0);
        if (pv["visibility"].isString() && !pv["visibility"].asString().empty()) {
            p.visibility = pv["visibility"].asString();
        }

        p.x = pv["x"].asFloat(0.0f);
        p.y = pv["y"].asFloat(0.0f);
        p.rot = pv["rot"].asFloat(0.0f);
        p.z = pv["z"].asInt(0);
        p.slot = pv.contains("slot") ? pv["slot"].asBool(true) : true;

        auto readVec2 = [](const json::Value& v, float& ox, float& oy) -> bool {
            if (!v.isArray() || v.asArray().size() < 2) return false;
            ox = v[0].asFloat(0.0f);
            oy = v[1].asFloat(0.0f);
            return true;
        };
        float fx = 0.0f, fy = 0.0f;
        if (readVec2(pv["fan"], fx, fy)) {
            p.fanDownX = fx; p.fanDownY = fy;
            p.fanUpX = fx;   p.fanUpY = fy;
        }
        if (readVec2(pv["fan_down"], fx, fy)) {
            p.fanDownX = fx; p.fanDownY = fy;
        }
        if (readVec2(pv["fan_up"], fx, fy)) {
            p.fanUpX = fx; p.fanUpY = fy;
        }
        p.arc = pv["arc"].asFloat(0.0f);

        if (pv["deal"].isObject()) {
            const auto& dv = pv["deal"];
            p.hasDeal = true;
            p.deal.count = std::max(0, dv["count"].asInt(0));
            p.deal.face = dv["face"].isString() ? dv["face"].asString() : "down";
            if (dv["pattern"].isString()) p.deal.pattern = dv["pattern"].asString();
        }

        if (pv["cards"].isArray()) {
            p.hasCards = true;
            const auto& ca = pv["cards"].asArray();
            p.cards.reserve(ca.size());
            for (const auto& cv : ca) {
                if (!cv.isString()) continue;
                CardLayoutToken tok{};
                if (parseCardLayoutToken(cv.asString(), tok)) {
                    p.cards.push_back(tok);
                }
            }
            if (pv["ext"].isObject() && pv["ext"]["solengine"].isObject() &&
                pv["ext"]["solengine"]["card_meta"].isArray()) {
                const auto& ma = pv["ext"]["solengine"]["card_meta"].asArray();
                if (ma.size() == p.cards.size()) {
                    p.cardMeta.resize(ma.size());
                    for (size_t ci = 0; ci < ma.size(); ++ci) {
                        if (!ma[ci].isObject()) continue;
                        if (ma[ci]["stats"].isObject()) {
                            for (const auto& [k, sv] : ma[ci]["stats"].asObject()) {
                                p.cardMeta[ci].stats[k] = sv.asInt(0);
                            }
                        }
                        if (ma[ci]["tags"].isArray()) {
                            for (const auto& tv : ma[ci]["tags"].asArray()) {
                                if (tv.isString() && !tv.asString().empty()) {
                                    p.cardMeta[ci].tags.push_back(tv.asString());
                                }
                            }
                        }
                    }
                }
            }
        }

        outDoc.piles.push_back(std::move(p));
    }

    if (outDoc.piles.empty()) {
        if (outError) *outError = "Layout contains no valid piles";
        return false;
    }
    return true;
}

std::string getSavedCardLayoutsDir() {
#if defined(_WIN32)
    const char* appData = std::getenv("APPDATA");
    if (appData && *appData) {
        return (std::filesystem::path(appData) / "SolEngine" / "layouts").string();
    }
#elif !defined(__EMSCRIPTEN__)
    const char* home = std::getenv("HOME");
    if (home && *home) {
        return (std::filesystem::path(home) / ".config" / "solengine" / "layouts").string();
    }
#endif
    return "layouts";
}

std::string sanitizeLayoutFilenameSlug(const std::string& name) {
    std::string slug;
    slug.reserve(name.size());
    bool lastDash = false;
    for (unsigned char ch : name) {
        if (std::isalnum(ch)) {
            slug.push_back(static_cast<char>(std::tolower(ch)));
            lastDash = false;
        } else if ((ch == ' ' || ch == '-' || ch == '_') && !slug.empty() && !lastDash) {
            slug.push_back('_');
            lastDash = true;
        }
    }
    while (!slug.empty() && slug.back() == '_') slug.pop_back();
    if (slug.empty()) slug = "custom_layout";
    if (slug.size() > 48) slug.resize(48);
    return slug;
}

bool saveCardLayoutToFile(const CardLayoutDoc& doc, const std::string& filePath, std::string* outError) {
#if defined(__EMSCRIPTEN__)
    (void)doc; (void)filePath;
    if (outError) *outError = "Filesystem save unavailable on WebAssembly (use clipboard export)";
    return false;
#else
    try {
        std::filesystem::path p(filePath);
        if (p.has_parent_path()) {
            std::filesystem::create_directories(p.parent_path());
        }
        std::ofstream ofs(p, std::ios::binary | std::ios::trunc);
        if (!ofs) {
            if (outError) *outError = "Failed to open file for writing: " + filePath;
            return false;
        }
        const std::string text = serializeCardLayoutJson(doc);
        ofs.write(text.data(), static_cast<std::streamsize>(text.size()));
        ofs.put('\n');
        return ofs.good();
    } catch (const std::exception& e) {
        if (outError) *outError = e.what();
        return false;
    }
#endif
}

bool loadCardLayoutFromFile(const std::string& filePath, CardLayoutDoc& outDoc, std::string* outError) {
#if defined(__EMSCRIPTEN__)
    (void)filePath; (void)outDoc;
    if (outError) *outError = "Filesystem load unavailable on WebAssembly (use clipboard import)";
    return false;
#else
    try {
        std::ifstream ifs(filePath, std::ios::binary);
        if (!ifs) {
            if (outError) *outError = "Failed to open layout file: " + filePath;
            return false;
        }
        std::ostringstream ss;
        ss << ifs.rdbuf();
        return parseCardLayoutJson(ss.str(), outDoc, outError);
    } catch (const std::exception& e) {
        if (outError) *outError = e.what();
        return false;
    }
#endif
}

std::vector<SavedLayoutEntry> listSavedCardLayouts() {
    std::vector<SavedLayoutEntry> entries;
#if !defined(__EMSCRIPTEN__)
    try {
        const std::filesystem::path dir(getSavedCardLayoutsDir());
        if (!std::filesystem::exists(dir) || !std::filesystem::is_directory(dir)) {
            return entries;
        }
        for (const auto& entry : std::filesystem::directory_iterator(dir)) {
            if (!entry.is_regular_file()) continue;
            const std::string fname = entry.path().filename().string();
            if (fname.size() < 6 || fname.substr(fname.size() - 5) != ".json") continue;

            CardLayoutDoc doc{};
            if (!loadCardLayoutFromFile(entry.path().string(), doc)) continue;

            SavedLayoutEntry item{};
            item.name = doc.name.empty() ? entry.path().stem().string() : doc.name;
            item.filePath = entry.path().string();
            item.isSnapshot = doc.hasConcreteCards();
            item.pileCount = static_cast<int32_t>(doc.piles.size());
            item.seats = doc.seats;
            int32_t cards = 0;
            for (const auto& p : doc.piles) {
                if (p.hasCards) cards += static_cast<int32_t>(p.cards.size());
                else if (p.hasDeal) cards += p.deal.count;
            }
            item.cardCount = cards;
            entries.push_back(std::move(item));
        }
        std::sort(entries.begin(), entries.end(), [](const SavedLayoutEntry& a, const SavedLayoutEntry& b) {
            return a.name < b.name;
        });
    } catch (...) {}
#endif
    return entries;
}

} // namespace solengine
