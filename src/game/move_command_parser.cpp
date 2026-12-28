#include "solengine/move_command_parser.hpp"

#include <algorithm>
#include <cctype>
#include <optional>
#include <sstream>
#include <unordered_set>

namespace solengine {

namespace {

std::string toLowerAscii(std::string s) {
    for (char& c : s) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

const char* rankShort(Rank r) noexcept {
    switch (r) {
        case Rank::Ace:   return "A";
        case Rank::Two:   return "2";
        case Rank::Three: return "3";
        case Rank::Four:  return "4";
        case Rank::Five:  return "5";
        case Rank::Six:   return "6";
        case Rank::Seven: return "7";
        case Rank::Eight: return "8";
        case Rank::Nine:  return "9";
        case Rank::Ten:   return "10";
        case Rank::Jack:  return "J";
        case Rank::Queen: return "Q";
        case Rank::King:  return "K";
    }
    return "?";
}

const char* rankWord(Rank r) noexcept {
    switch (r) {
        case Rank::Ace:   return "Ace";
        case Rank::Two:   return "Two";
        case Rank::Three: return "Three";
        case Rank::Four:  return "Four";
        case Rank::Five:  return "Five";
        case Rank::Six:   return "Six";
        case Rank::Seven: return "Seven";
        case Rank::Eight: return "Eight";
        case Rank::Nine:  return "Nine";
        case Rank::Ten:   return "Ten";
        case Rank::Jack:  return "Jack";
        case Rank::Queen: return "Queen";
        case Rank::King:  return "King";
    }
    return "?";
}

char suitChar(Suit s) noexcept {
    switch (s) {
        case Suit::Spades:   return 'S';
        case Suit::Hearts:   return 'H';
        case Suit::Diamonds: return 'D';
        case Suit::Clubs:    return 'C';
    }
    return '?';
}

const char* suitWord(Suit s) noexcept {
    switch (s) {
        case Suit::Spades:   return "Spades";
        case Suit::Hearts:   return "Hearts";
        case Suit::Diamonds: return "Diamonds";
        case Suit::Clubs:    return "Clubs";
    }
    return "?";
}

std::optional<Rank> parseRankWord(const std::string& tok) {
    if (tok == "a" || tok == "ace" || tok == "1" || tok == "one") return Rank::Ace;
    if (tok == "2" || tok == "two" || tok == "deuce") return Rank::Two;
    if (tok == "3" || tok == "three") return Rank::Three;
    if (tok == "4" || tok == "four") return Rank::Four;
    if (tok == "5" || tok == "five") return Rank::Five;
    if (tok == "6" || tok == "six") return Rank::Six;
    if (tok == "7" || tok == "seven") return Rank::Seven;
    if (tok == "8" || tok == "eight") return Rank::Eight;
    if (tok == "9" || tok == "nine") return Rank::Nine;
    if (tok == "10" || tok == "t" || tok == "ten") return Rank::Ten;
    if (tok == "j" || tok == "jack" || tok == "knave") return Rank::Jack;
    if (tok == "q" || tok == "queen") return Rank::Queen;
    if (tok == "k" || tok == "king") return Rank::King;
    return std::nullopt;
}

std::optional<Suit> parseSuitWord(const std::string& tok) {
    if (tok == "s" || tok == "spade" || tok == "spades") return Suit::Spades;
    if (tok == "h" || tok == "heart" || tok == "hearts") return Suit::Hearts;
    if (tok == "d" || tok == "diamond" || tok == "diamonds") return Suit::Diamonds;
    if (tok == "c" || tok == "club" || tok == "clubs") return Suit::Clubs;
    return std::nullopt;
}

struct CardSpec {
    Rank rank{Rank::Ace};
    Suit suit{Suit::Spades};
};

std::optional<CardSpec> parseCompactCard(const std::string& tok) {
    if (tok.size() == 2) {
        auto r = parseRankWord(tok.substr(0, 1));
        auto s = parseSuitWord(tok.substr(1, 1));
        if (r && s) return CardSpec{*r, *s};
    } else if (tok.size() == 3 && tok[0] == '1' && tok[1] == '0') {
        auto s = parseSuitWord(tok.substr(2, 1));
        if (s) return CardSpec{Rank::Ten, *s};
    }
    return std::nullopt;
}

enum class TargetKind : uint8_t {
    None = 0,
    Card,
    Foundation,
    FreeCell,
    Tableau,
    EmptyTableau,
    Waste,
    Stock
};

struct SpecToken {
    TargetKind kind{TargetKind::None};
    CardSpec card{};
    int zoneIndex{-1}; // 0-based optional index (e.g. t3 -> 2, f1 -> 0, c2 -> 1); -1 = any
};

std::optional<int> parsePositiveInt(const std::string& s) {
    if (s.empty()) return std::nullopt;
    for (char c : s) {
        if (!std::isdigit(static_cast<unsigned char>(c))) return std::nullopt;
    }
    try {
        int v = std::stoi(s);
        return (v >= 1 && v <= 64) ? std::optional<int>(v) : std::nullopt;
    } catch (...) {
        return std::nullopt;
    }
}

std::optional<SpecToken> parseZoneToken(const std::vector<std::string>& toks, size_t& i, bool allowBareNumber) {
    const std::string& t = toks[i];

    // Empty tableau slot
    if (t == "e" || t == "empty" || t == "blank" || t == "space" || t == "open") {
        ++i;
        return SpecToken{TargetKind::EmptyTableau, {}, -1};
    }
    // Waste
    if (t == "w" || t == "wst" || t == "waste") {
        ++i;
        return SpecToken{TargetKind::Waste, {}, -1};
    }
    // Stock
    if (t == "stk" || t == "stock" || t == "deck") {
        ++i;
        return SpecToken{TargetKind::Stock, {}, -1};
    }
    // Foundation ("f", "found", "foundation", "f1".."f8", "foundation 2")
    if (t == "f" || t == "found" || t == "foundation" || t == "foundations" || t == "home") {
        ++i;
        int idx = -1;
        if (i < toks.size()) {
            if (auto n = parsePositiveInt(toks[i])) {
                idx = *n - 1;
                ++i;
            }
        }
        return SpecToken{TargetKind::Foundation, {}, idx};
    }
    if (t.size() >= 2 && t[0] == 'f') {
        if (auto n = parsePositiveInt(t.substr(1))) {
            ++i;
            return SpecToken{TargetKind::Foundation, {}, *n - 1};
        }
    }
    // FreeCell ("c", "cell", "freecell", "free cell", "c1".."c8")
    if (t == "c" || t == "cell" || t == "cells" || t == "freecell" || t == "freecells" || t == "reserve") {
        ++i;
        int idx = -1;
        if (i < toks.size()) {
            if (auto n = parsePositiveInt(toks[i])) {
                idx = *n - 1;
                ++i;
            }
        }
        return SpecToken{TargetKind::FreeCell, {}, idx};
    }
    if (t == "free" && i + 1 < toks.size() && (toks[i + 1] == "cell" || toks[i + 1] == "cells")) {
        i += 2;
        int idx = -1;
        if (i < toks.size()) {
            if (auto n = parsePositiveInt(toks[i])) {
                idx = *n - 1;
                ++i;
            }
        }
        return SpecToken{TargetKind::FreeCell, {}, idx};
    }
    if (t.size() >= 2 && t[0] == 'c') {
        if (auto n = parsePositiveInt(t.substr(1))) {
            ++i;
            return SpecToken{TargetKind::FreeCell, {}, *n - 1};
        }
    }
    // Tableau ("t1".."t18", "col 3", "column 3", "tableau 3", "pile 3")
    if (t == "col" || t == "column" || t == "tableau" || t == "pile" || t == "stack") {
        if (i + 1 < toks.size()) {
            if (auto n = parsePositiveInt(toks[i + 1])) {
                i += 2;
                return SpecToken{TargetKind::Tableau, {}, *n - 1};
            }
        }
    }
    if (t.size() >= 2 && t[0] == 't') {
        if (auto n = parsePositiveInt(t.substr(1))) {
            ++i;
            return SpecToken{TargetKind::Tableau, {}, *n - 1};
        }
    }
    if (allowBareNumber) {
        if (auto n = parsePositiveInt(t)) {
            ++i;
            return SpecToken{TargetKind::Tableau, {}, *n - 1};
        }
    }
    return std::nullopt;
}

std::optional<SpecToken> parseCardOrZone(const std::vector<std::string>& toks, size_t& i, bool allowBareNumber) {
    if (i >= toks.size()) return std::nullopt;

    // 1. Compact card ("jc", "10d", "td", "as")
    if (auto c = parseCompactCard(toks[i])) {
        ++i;
        return SpecToken{TargetKind::Card, *c, -1};
    }

    // 2. Spoken multi-word card ("jack clubs", "10 diamonds", "queen hearts")
    if (i + 1 < toks.size()) {
        auto r = parseRankWord(toks[i]);
        auto s = parseSuitWord(toks[i + 1]);
        if (r && s) {
            i += 2;
            return SpecToken{TargetKind::Card, CardSpec{*r, *s}, -1};
        }
    }

    // 3. Zone token
    return parseZoneToken(toks, i, allowBareNumber);
}

std::vector<std::string> tokenizeClean(const std::string& raw) {
    std::string cleaned;
    cleaned.reserve(raw.size());
    for (unsigned char ch : raw) {
        if (std::isalnum(ch) || ch == ' ') {
            cleaned.push_back(static_cast<char>(std::tolower(ch)));
        } else if (ch == '-' || ch == '>' || ch == ',' || ch == ':') {
            cleaned.push_back(' ');
        }
    }

    std::vector<std::string> out;
    std::istringstream iss(cleaned);
    std::string tok;
    while (iss >> tok) {
        if (tok == "the" || tok == "of" || tok == "to" || tok == "onto" ||
            tok == "on" || tok == "into" || tok == "card" || tok == "a" ||
            tok == "an" || tok == "please" || tok == "from" || tok == "with") {
            // Keep "a" ONLY if followed by a suit word ("a s" -> Ace of Spades)
            if (tok != "a") continue;
        }
        out.push_back(std::move(tok));
    }

    // Remove stray "a" that isn't followed by a suit word
    std::vector<std::string> filtered;
    filtered.reserve(out.size());
    for (size_t i = 0; i < out.size(); ++i) {
        if (out[i] == "a") {
            bool isAce = (i + 1 < out.size() && parseSuitWord(out[i + 1]).has_value());
            if (!isAce) continue;
        }
        filtered.push_back(out[i]);
    }
    return filtered;
}

std::string shorthandForCard(const Card& c) {
    std::string s = toLowerAscii(rankShort(c.rank));
    s.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(suitChar(c.suit)))));
    return s;
}

struct RankedMoveEntry {
    int score{0};
    CommandEntry entry;
};

int scoreDestination(const SolitaireBoard& board, uint8_t fromPile, size_t fromCard, uint8_t toPile,
                     const HintMove& hint, bool exactDestMatch) {
    const auto& piles = board.piles();
    const auto& dst = piles[toPile];
    int sc = 60;
    if (dst.type == PileType::Foundation) sc = 150;
    else if (dst.type == PileType::Tableau && !dst.cards.empty()) sc = 125;
    else if (dst.type == PileType::Tableau && dst.cards.empty()) sc = 95;
    else if (dst.type == PileType::FreeCell) sc = 75;

    if (exactDestMatch) sc += 60;
    if (hint.valid && hint.fromPile == fromPile && hint.cardIndex == fromCard && hint.toPile == toPile) {
        sc += 80;
    }
    return sc;
}

bool matchesZoneTarget(const Pile& p, const SpecToken& dstSpec) {
    switch (dstSpec.kind) {
        case TargetKind::None:
            return true;
        case TargetKind::Card:
            return !p.cards.empty() && p.cards.back().faceUp &&
                   p.cards.back().rank == dstSpec.card.rank &&
                   p.cards.back().suit == dstSpec.card.suit;
        case TargetKind::Foundation:
            return p.type == PileType::Foundation &&
                   (dstSpec.zoneIndex < 0 || p.index == dstSpec.zoneIndex);
        case TargetKind::FreeCell:
            return p.type == PileType::FreeCell &&
                   (dstSpec.zoneIndex < 0 || p.index == dstSpec.zoneIndex);
        case TargetKind::Tableau:
            return p.type == PileType::Tableau &&
                   (dstSpec.zoneIndex < 0 || p.index == dstSpec.zoneIndex);
        case TargetKind::EmptyTableau:
            return p.type == PileType::Tableau && p.cards.empty();
        case TargetKind::Waste:
            return p.type == PileType::Waste;
        case TargetKind::Stock:
            return p.type == PileType::Stock;
    }
    return false;
}

std::string buildDestShortHint(const Pile& dst) {
    if (dst.type == PileType::Foundation) return "f";
    if (dst.type == PileType::FreeCell) return "c" + std::to_string(dst.index + 1);
    if (dst.type == PileType::Tableau) {
        if (!dst.cards.empty() && dst.cards.back().faceUp) {
            return shorthandForCard(dst.cards.back());
        }
        return "t" + std::to_string(dst.index + 1);
    }
    return toLowerAscii(MoveCommandParser::pileCompactTag(dst));
}

} // namespace

std::string MoveCommandParser::cardSpokenName(const Card& c) {
    return std::string(rankWord(c.rank)) + " of " + suitWord(c.suit);
}

std::string MoveCommandParser::cardCompactName(const Card& c) {
    std::string out = rankShort(c.rank);
    out.push_back(suitChar(c.suit));
    return out;
}

std::string MoveCommandParser::pileSpokenName(const Pile& p) {
    switch (p.type) {
        case PileType::Stock:      return "Stock";
        case PileType::Waste:      return "Waste";
        case PileType::Foundation: return "Foundation " + std::to_string(p.index + 1);
        case PileType::FreeCell:   return "FreeCell " + std::to_string(p.index + 1);
        case PileType::Tableau:    return "Column " + std::to_string(p.index + 1);
    }
    return "Pile";
}

std::string MoveCommandParser::pileCompactTag(const Pile& p) {
    switch (p.type) {
        case PileType::Stock:      return "STK";
        case PileType::Waste:      return "WST";
        case PileType::Foundation: return "F" + std::to_string(p.index + 1);
        case PileType::FreeCell:   return "C" + std::to_string(p.index + 1);
        case PileType::Tableau:    return "T" + std::to_string(p.index + 1);
    }
    return "P";
}

CommandRegistry::DynamicCommandProvider MoveCommandParser::makeProvider(
    SolitaireBoard* board,
    MoveExecutedCallback onExecuted
) {
    return [board, onExecuted](const std::string& query) -> std::vector<CommandEntry> {
        if (!board) return {};
        return queryBoardMoves(*board, query, onExecuted);
    };
}

std::vector<CommandEntry> MoveCommandParser::queryBoardMoves(
    SolitaireBoard& board,
    const std::string& query,
    const MoveExecutedCallback& onExecuted
) {
    std::vector<std::string> toks = tokenizeClean(query);
    if (toks.empty()) return {};

    // Handle glued "m" shorthand: "mjc" -> {"m", "jc"}, "m10d" -> {"m", "10d"}, "m3" -> {"m", "3"}, "mw" -> {"m", "w"}
    bool explicitMove = false;
    bool locateMode = false;

    const std::string& first = toks[0];
    if (first == "draw" || first == "deal") {
        const bool isStockQuery = (toks.size() == 1 || toks[1] == "stock" || toks[1] == "card" || toks[1] == "deck");
        if (isStockQuery) {
            size_t stockCount = 0;
            for (const auto& p : board.piles()) {
                if (p.type == PileType::Stock) { stockCount = p.cards.size(); break; }
            }
            CommandEntry entry;
            entry.id = "board.draw_stock";
            entry.title = "Draw from Stock (" + std::to_string(stockCount) + " left)";
            entry.subtitle = "Deal next card(s) from the Stock pile";
            entry.shortcut = "D";
            entry.category = CommandCategory::Play;
            entry.execute = [&board, onExecuted](const std::string&) {
                bool ok = board.drawFromStock();
                if (onExecuted) {
                    onExecuted(ok, ok ? "Drew from Stock." : "Cannot draw from Stock.");
                }
            };
            return {std::move(entry)};
        }
    }

    if (first == "where" || first == "find" || first == "locate") {
        locateMode = true;
        toks.erase(toks.begin());
        if (!toks.empty() && toks[0] == "is") toks.erase(toks.begin());
    } else if (first == "m" || first == "move" || first == "play" || first == "pair" || first == "click") {
        explicitMove = true;
        toks.erase(toks.begin());
    } else if (first.size() >= 2 && first[0] == 'm') {
        // Check if tail is a valid compact card, zone, or column number (e.g. "mjc", "m10d", "mtd", "m3", "mw", "mf")
        const std::string tail = first.substr(1);
        std::vector<std::string> probe = {tail};
        size_t pi = 0;
        if (parseCompactCard(tail).has_value() || parseZoneToken(probe, pi, true).has_value()) {
            explicitMove = true;
            toks[0] = tail;
        }
    }

    // Locate mode ("where is jc" / "find jack of clubs")
    if (locateMode) {
        size_t idx = 0;
        auto spec = parseCardOrZone(toks, idx, false);
        if (!spec || spec->kind != TargetKind::Card) return {};
        std::vector<CommandEntry> out;
        const auto& piles = board.piles();
        for (size_t pIdx = 0; pIdx < piles.size(); ++pIdx) {
            const auto& p = piles[pIdx];
            for (size_t cIdx = 0; cIdx < p.cards.size(); ++cIdx) {
                const auto& c = p.cards[cIdx];
                if (c.faceUp && c.rank == spec->card.rank && c.suit == spec->card.suit) {
                    const bool blocked = board.isCardBlocked(pIdx, cIdx);
                    const size_t above = p.cards.size() - 1 - cIdx;
                    std::string desc = cardSpokenName(c) + " is in " + pileSpokenName(p);
                    if (blocked) desc += " (blocked)";
                    else if (above > 0) desc += " (" + std::to_string(above) + " card(s) on top)";
                    else desc += " (top card, playable)";

                    CommandEntry e;
                    e.id = "board.locate." + std::to_string(pIdx) + "." + std::to_string(cIdx);
                    e.title = "Locate: " + cardCompactName(c) + " in " + pileCompactTag(p);
                    e.subtitle = desc;
                    e.shortcut = "LOC";
                    e.category = CommandCategory::Play;
                    e.execute = [desc, onExecuted](const std::string&) {
                        if (onExecuted) onExecuted(true, desc);
                    };
                    out.push_back(std::move(e));
                }
            }
        }
        return out;
    }

    // Parse source & optional destination specs
    SpecToken srcSpec{};
    SpecToken dstSpec{};
    size_t cursor = 0;
    if (!toks.empty()) {
        if (auto s = parseCardOrZone(toks, cursor, explicitMove)) {
            srcSpec = *s;
        } else {
            return {}; // Doesn't look like a move command
        }
        if (cursor < toks.size()) {
            if (auto d = parseCardOrZone(toks, cursor, true)) {
                dstSpec = *d;
            } else {
                return {}; // Trailing non-move tokens
            }
        }
    } else if (!explicitMove) {
        return {};
    }

    // If user typed just "m" or "move" alone, surface top legal moves (hint first)
    const auto& piles = board.piles();
    HintMove hint = board.findBestHint();
    board.clearHint(); // Don't leave board hint glow stuck just from typing in palette

    // Special case: "m stock" / "ms"
    if (srcSpec.kind == TargetKind::Stock) {
        CommandEntry e;
        e.id = "board.move.draw_stock";
        e.title = "Draw from Stock";
        e.subtitle = "Deal next card(s) from Stock";
        e.shortcut = "D";
        e.category = CommandCategory::Play;
        e.execute = [&board, onExecuted](const std::string&) {
            bool ok = board.drawFromStock();
            if (onExecuted) onExecuted(ok, ok ? "Drew from Stock." : "Cannot draw from Stock.");
        };
        return {std::move(e)};
    }

    std::vector<RankedMoveEntry> ranked;
    std::unordered_set<std::string> seenIds;
    bool foundMatchingSourceCard = false;
    std::string blockedFeedback;

    auto addRanked = [&](int score, CommandEntry entry) {
        if (seenIds.insert(entry.id).second) {
            ranked.push_back(RankedMoveEntry{score, std::move(entry)});
        }
    };

    for (size_t pIdx = 0; pIdx < piles.size(); ++pIdx) {
        const auto& srcPile = piles[pIdx];
        if (srcPile.cards.empty() || srcPile.type == PileType::Stock) continue;

        // If srcSpec is a zone, check if this pile matches
        if (srcSpec.kind != TargetKind::None && srcSpec.kind != TargetKind::Card) {
            if (!matchesZoneTarget(srcPile, srcSpec)) continue;
        }

        // Determine candidate card indices in this pile
        size_t startC = 0;
        size_t endC = srcPile.cards.size();
        if (srcSpec.kind != TargetKind::Card) {
            // For zone-based or bare "m" queries, check top card first (or all face-up in tableau)
            startC = (srcPile.type == PileType::Tableau) ? 0 : (srcPile.cards.size() - 1);
        }

        for (size_t cIdx = startC; cIdx < endC; ++cIdx) {
            const Card& c = srcPile.cards[cIdx];
            if (!c.faceUp) continue;

            if (srcSpec.kind == TargetKind::Card) {
                if (c.rank != srcSpec.card.rank || c.suit != srcSpec.card.suit) continue;
                foundMatchingSourceCard = true;
            }

            if (board.isCardBlocked(pIdx, cIdx)) {
                if (srcSpec.kind == TargetKind::Card && blockedFeedback.empty()) {
                    blockedFeedback = cardSpokenName(c) + " in " + pileSpokenName(srcPile) + " is currently blocked.";
                }
                continue;
            }

            // 1. Scripted single-click games (Memory, Mahjong, Golf, etc.)
            if (board.hasScriptCardClick() && dstSpec.kind == TargetKind::None) {
                if (srcSpec.kind == TargetKind::Card || (hint.valid && hint.fromPile == pIdx && hint.cardIndex == cIdx)) {
                    std::string narration = "Played " + cardSpokenName(c) + " from " + pileSpokenName(srcPile) + ".";
                    CommandEntry e;
                    e.id = "board.click." + std::to_string(pIdx) + "." + std::to_string(cIdx);
                    e.title = "Play " + cardCompactName(c) + " (" + pileCompactTag(srcPile) + ")";
                    e.subtitle = "Play " + cardSpokenName(c) + " from " + pileSpokenName(srcPile);
                    e.shortcut = "m" + shorthandForCard(c);
                    e.category = CommandCategory::Play;
                    e.execute = [&board, pIdx, cIdx, narration, onExecuted](const std::string&) {
                        bool ok = board.smartMove(static_cast<uint8_t>(pIdx), cIdx);
                        if (onExecuted) onExecuted(ok, ok ? narration : "Cannot play that card.");
                    };
                    addRanked(130, std::move(e));
                }
            }

            // 2. Pyramid pairing ("m 8h 5s" or "m ks")
            if (board.isPyramidGame() && cIdx == srcPile.cards.size() - 1) {
                uint8_t foundIdx = 0;
                for (size_t fi = 0; fi < piles.size(); ++fi) {
                    if (piles[fi].type == PileType::Foundation) { foundIdx = static_cast<uint8_t>(fi); break; }
                }
                if (c.rank == Rank::King && dstSpec.kind == TargetKind::None) {
                    std::string narration = "Cleared " + cardSpokenName(c) + " to Foundation.";
                    CommandEntry e;
                    e.id = "board.pyrking." + std::to_string(pIdx);
                    e.title = "Clear " + cardCompactName(c) + " (" + pileCompactTag(srcPile) + ") -> Foundation";
                    e.subtitle = "Clear solo King " + cardSpokenName(c);
                    e.shortcut = "m" + shorthandForCard(c);
                    e.category = CommandCategory::Play;
                    e.execute = [&board, pIdx, foundIdx, narration, onExecuted](const std::string&) {
                        bool ok = board.executeMove(static_cast<uint8_t>(pIdx), 0, foundIdx, true);
                        if (!ok) ok = board.smartMove(static_cast<uint8_t>(pIdx), 0);
                        if (onExecuted) onExecuted(ok, ok ? narration : "Cannot clear King.");
                    };
                    addRanked(160, std::move(e));
                } else {
                    for (size_t qIdx = 0; qIdx < piles.size(); ++qIdx) {
                        if (qIdx == pIdx || piles[qIdx].cards.empty()) continue;
                        if (piles[qIdx].type == PileType::Stock || piles[qIdx].type == PileType::Foundation) continue;
                        if (!matchesZoneTarget(piles[qIdx], dstSpec)) continue;
                        const Card& other = piles[qIdx].cards.back();
                        if (!other.faceUp || board.isCardBlocked(qIdx, piles[qIdx].cards.size() - 1)) continue;
                        if (static_cast<int>(c.rank) + static_cast<int>(other.rank) == 13) {
                            std::string narration = "Paired " + cardSpokenName(c) + " and " + cardSpokenName(other) + ".";
                            CommandEntry e;
                            e.id = "board.pair." + std::to_string(std::min(pIdx, qIdx)) + "." + std::to_string(std::max(pIdx, qIdx));
                            e.title = "Pair " + cardCompactName(c) + " + " + cardCompactName(other);
                            e.subtitle = "Pair " + cardSpokenName(c) + " with " + cardSpokenName(other);
                            e.shortcut = "m" + shorthandForCard(c) + " " + shorthandForCard(other);
                            e.category = CommandCategory::Play;
                            e.execute = [&board, pIdx, qIdx, foundIdx, narration, onExecuted](const std::string&) {
                                bool ok = board.executePyramidPair(static_cast<uint8_t>(pIdx),
                                                                   static_cast<uint8_t>(qIdx),
                                                                   foundIdx);
                                if (onExecuted) onExecuted(ok, ok ? narration : "Illegal pair.");
                            };
                            addRanked(dstSpec.kind != TargetKind::None ? 210 : 140, std::move(e));
                        }
                    }
                }
            }

            // 3. Standard & scripted pile-to-pile moves
            for (size_t toIdx = 0; toIdx < piles.size(); ++toIdx) {
                if (toIdx == pIdx) continue;
                const auto& dstPile = piles[toIdx];
                if (dstPile.type == PileType::Stock) continue;
                if (!matchesZoneTarget(dstPile, dstSpec)) continue;

                if (!board.canMoveCards(static_cast<uint8_t>(pIdx), cIdx, static_cast<uint8_t>(toIdx))) {
                    continue;
                }

                // Avoid flooding bare "m" with redundant empty-freecell / empty-foundation duplicates
                std::string dstDesc = pileSpokenName(dstPile);
                std::string dstShort = pileCompactTag(dstPile);
                if (dstPile.type == PileType::Tableau && !dstPile.cards.empty() && dstPile.cards.back().faceUp) {
                    dstDesc = cardSpokenName(dstPile.cards.back()) + " in " + pileSpokenName(dstPile);
                    dstShort = cardCompactName(dstPile.cards.back()) + " (" + pileCompactTag(dstPile) + ")";
                }

                std::string narration = "Moved " + cardSpokenName(c) + " from " + pileSpokenName(srcPile) +
                                        " to " + dstDesc + ".";
                CommandEntry e;
                e.id = "board.move." + std::to_string(pIdx) + "." + std::to_string(cIdx) + "." + std::to_string(toIdx);
                e.title = "Move " + cardCompactName(c) + " (" + pileCompactTag(srcPile) + ") -> " + dstShort;
                e.subtitle = cardSpokenName(c) + " from " + pileSpokenName(srcPile) + " to " + dstDesc;
                e.shortcut = "m" + shorthandForCard(c) + " " + buildDestShortHint(dstPile);
                e.category = CommandCategory::Play;
                e.execute = [&board, pIdx, cIdx, toIdx, narration, onExecuted](const std::string&) {
                    bool ok = board.executeMove(static_cast<uint8_t>(pIdx), cIdx, static_cast<uint8_t>(toIdx), true);
                    if (onExecuted) onExecuted(ok, ok ? narration : "Move is no longer legal.");
                };

                int sc = scoreDestination(board, static_cast<uint8_t>(pIdx), cIdx, static_cast<uint8_t>(toIdx),
                                          hint, dstSpec.kind != TargetKind::None);
                addRanked(sc, std::move(e));
            }
        }
    }

    std::stable_sort(ranked.begin(), ranked.end(), [](const RankedMoveEntry& a, const RankedMoveEntry& b) {
        return a.score > b.score;
    });

    const size_t maxResults = (srcSpec.kind == TargetKind::None) ? 6u : 12u;
    std::vector<CommandEntry> results;
    results.reserve(std::min(ranked.size(), maxResults));
    for (size_t i = 0; i < ranked.size() && i < maxResults; ++i) {
        results.push_back(std::move(ranked[i].entry));
    }

    // Helpful feedback when user asked for a specific card that exists on board but has no legal move
    if (results.empty() && srcSpec.kind == TargetKind::Card && foundMatchingSourceCard) {
        Card dummy{};
        dummy.rank = srcSpec.card.rank;
        dummy.suit = srcSpec.card.suit;
        std::string msg = blockedFeedback.empty()
            ? ("No legal moves available for " + cardSpokenName(dummy) + ".")
            : blockedFeedback;
        CommandEntry info;
        info.id = "board.move.none";
        info.title = cardCompactName(dummy) + " - No legal moves";
        info.subtitle = msg;
        info.category = CommandCategory::Play;
        info.execute = [msg, onExecuted](const std::string&) {
            if (onExecuted) onExecuted(false, msg);
        };
        results.push_back(std::move(info));
    }

    return results;
}

} // namespace solengine
