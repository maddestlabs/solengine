#include "solengine/command_registry.hpp"
#include "solengine/i18n.hpp"

#include <algorithm>
#include <cctype>
#include <sstream>

namespace solengine {

namespace {

inline void appendUtf8(std::string& out, uint32_t cp) {
    if (cp < 0x80u) {
        out.push_back(static_cast<char>(cp));
    } else if (cp < 0x800u) {
        out.push_back(static_cast<char>(0xC0u | (cp >> 6)));
        out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
    } else {
        out.push_back(static_cast<char>(0xE0u | (cp >> 12)));
        out.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
    }
}

// UTF-8 lowercase + Latin diacritic folding so searching "espanol" or "francais" matches localized labels.
std::string toLowerCopy(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ) {
        const unsigned char b0 = static_cast<unsigned char>(s[i++]);
        if (b0 < 0x80u) {
            out.push_back(static_cast<char>(std::tolower(b0)));
            continue;
        }
        uint32_t cp = b0;
        if ((b0 & 0xE0u) == 0xC0u && i < s.size()) {
            const unsigned char b1 = static_cast<unsigned char>(s[i++]);
            cp = ((static_cast<uint32_t>(b0 & 0x1Fu) << 6) | static_cast<uint32_t>(b1 & 0x3Fu));
        } else if ((b0 & 0xF0u) == 0xE0u && i + 1 < s.size()) {
            const unsigned char b1 = static_cast<unsigned char>(s[i++]);
            const unsigned char b2 = static_cast<unsigned char>(s[i++]);
            cp = ((static_cast<uint32_t>(b0 & 0x0Fu) << 12) |
                  (static_cast<uint32_t>(b1 & 0x3Fu) << 6) |
                   static_cast<uint32_t>(b2 & 0x3Fu));
        }
        // Fold Latin-1 & Latin-Ext-A diacritics to ASCII base letter
        if ((cp >= 0x00C0u && cp <= 0x00C5u) || (cp >= 0x00E0u && cp <= 0x00E5u) || cp == 0x0104u || cp == 0x0105u) { out.push_back('a'); continue; }
        if (cp == 0x00C7u || cp == 0x00E7u || cp == 0x0106u || cp == 0x0107u || cp == 0x010Cu || cp == 0x010Du) { out.push_back('c'); continue; }
        if ((cp >= 0x00C8u && cp <= 0x00CBu) || (cp >= 0x00E8u && cp <= 0x00EBu) || cp == 0x0118u || cp == 0x0119u) { out.push_back('e'); continue; }
        if ((cp >= 0x00CCu && cp <= 0x00CFu) || (cp >= 0x00ECu && cp <= 0x00EFu)) { out.push_back('i'); continue; }
        if (cp == 0x0141u || cp == 0x0142u) { out.push_back('l'); continue; }
        if (cp == 0x00D1u || cp == 0x00F1u || cp == 0x0143u || cp == 0x0144u) { out.push_back('n'); continue; }
        if ((cp >= 0x00D2u && cp <= 0x00D6u) || (cp >= 0x00F2u && cp <= 0x00F6u) || cp == 0x00D8u || cp == 0x00F8u) { out.push_back('o'); continue; }
        if (cp == 0x015Au || cp == 0x015Bu || cp == 0x0160u || cp == 0x0161u) { out.push_back('s'); continue; }
        if (cp == 0x00DFu) { out.append("ss"); continue; }
        if ((cp >= 0x00D9u && cp <= 0x00DCu) || (cp >= 0x00F9u && cp <= 0x00FCu)) { out.push_back('u'); continue; }
        if (cp == 0x00DDu || cp == 0x00FDu || cp == 0x00FFu) { out.push_back('y'); continue; }
        if (cp == 0x0179u || cp == 0x017Au || cp == 0x017Bu || cp == 0x017Cu || cp == 0x017Du || cp == 0x017Eu) { out.push_back('z'); continue; }
        // Cyrillic uppercase -> lowercase
        if (cp >= 0x0410u && cp <= 0x042Fu) cp += 0x20u;
        else if (cp == 0x0401u) cp = 0x0451u;
        else if (cp >= 0x0404u && cp <= 0x0407u) cp += 0x50u;
        // Greek uppercase -> lowercase
        else if (cp >= 0x0391u && cp <= 0x03A9u) cp += 0x20u;
        appendUtf8(out, cp);
    }
    return out;
}

std::string trimCopy(const std::string& s) {
    size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) {
        ++start;
    }
    size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) {
        --end;
    }
    return s.substr(start, end - start);
}

std::vector<std::string> splitTokens(const std::string& s) {
    std::vector<std::string> tokens;
    std::istringstream iss(s);
    std::string tok;
    while (iss >> tok) {
        tokens.push_back(tok);
    }
    return tokens;
}

// Returns >0 if needle matches haystack (exact prefix > word boundary > substring > fuzzy subsequence).
int scoreFieldMatch(const std::string& haystackLower, const std::string& needleLower) {
    if (needleLower.empty() || haystackLower.empty()) return 0;

    if (haystackLower == needleLower) {
        return 120;
    }
    if (haystackLower.rfind(needleLower, 0) == 0) {
        return 95;
    }

    const size_t pos = haystackLower.find(needleLower);
    if (pos != std::string::npos) {
        // Word boundary bonus
        const bool wordBoundary = (pos == 0) ||
            !std::isalnum(static_cast<unsigned char>(haystackLower[pos - 1]));
        return wordBoundary ? 80 : 60;
    }

    // Fuzzy subsequence match (e.g. "nsd" -> "new solvable deal")
    size_t hIdx = 0;
    int consecutive = 0;
    int boundaryHits = 0;
    for (size_t nIdx = 0; nIdx < needleLower.size(); ++nIdx) {
        const char nc = needleLower[nIdx];
        size_t found = haystackLower.find(nc, hIdx);
        if (found == std::string::npos) {
            return 0;
        }
        if (found == hIdx && nIdx > 0) {
            ++consecutive;
        }
        if (found == 0 || !std::isalnum(static_cast<unsigned char>(haystackLower[found - 1]))) {
            ++boundaryHits;
        }
        hIdx = found + 1;
    }

    return 20 + std::min(25, boundaryHits * 6 + consecutive * 3);
}

int scoreCommandAgainstText(const CommandEntry& cmd, const std::string& queryLower) {
    const std::string titleL = toLowerCopy(cmd.title);
    const std::string locTitle = std::string(I18n::instance().tr("cmd." + cmd.id + ".title", cmd.title));
    const std::string locTitleL = (locTitle != cmd.title) ? toLowerCopy(locTitle) : std::string();
    const std::string subL = toLowerCopy(cmd.subtitle);
    const std::string idL = toLowerCopy(cmd.id);
    const std::string kwL = toLowerCopy(cmd.keywords);
    const std::string catL = toLowerCopy(commandCategoryName(cmd.category));

    const auto tokens = splitTokens(queryLower);
    if (tokens.empty()) return 1;

    int totalScore = 0;
    for (const auto& tok : tokens) {
        int bestTok = 0;
        bestTok = std::max(bestTok, scoreFieldMatch(titleL, tok) * 3);
        if (!locTitleL.empty()) {
            bestTok = std::max(bestTok, scoreFieldMatch(locTitleL, tok) * 3);
        }
        bestTok = std::max(bestTok, scoreFieldMatch(idL, tok) * 2);
        bestTok = std::max(bestTok, scoreFieldMatch(kwL, tok) * 2);
        bestTok = std::max(bestTok, scoreFieldMatch(subL, tok));
        bestTok = std::max(bestTok, scoreFieldMatch(catL, tok));
        if (bestTok <= 0) {
            return 0; // All tokens must match some field
        }
        totalScore += bestTok;
    }

    // Bonus for full phrase match in title
    const int phraseScore = scoreFieldMatch(titleL, queryLower);
    if (phraseScore > 0) {
        totalScore += phraseScore * 2;
    }

    return totalScore;
}

} // namespace

const char* commandCategoryName(CommandCategory cat) noexcept {
    switch (cat) {
        case CommandCategory::All:        return "ALL";
        case CommandCategory::Play:       return tr("cmd.cat.play", "PLAY").data();
        case CommandCategory::Game:       return tr("cmd.cat.games", "GAMES").data();
        case CommandCategory::Appearance: return tr("cmd.cat.appearance", "APPEARANCE").data();
        case CommandCategory::Settings:   return tr("cmd.cat.settings", "SETTINGS").data();
        case CommandCategory::View:       return tr("cmd.cat.view", "VIEW").data();
        default:                          return tr("cmd.cat.all", "ALL").data();
    }
}

void CommandRegistry::clear() {
    commands_.clear();
    dynamicCommands_.clear();
}

void CommandRegistry::setDynamicProvider(DynamicCommandProvider provider) {
    dynamicProvider_ = std::move(provider);
}

void CommandRegistry::registerCommand(CommandEntry entry) {
    if (entry.id.empty()) return;
    for (auto& existing : commands_) {
        if (existing.id == entry.id) {
            existing = std::move(entry);
            return;
        }
    }
    commands_.push_back(std::move(entry));
}

const CommandEntry* CommandRegistry::findById(const std::string& id) const {
    for (const auto& cmd : dynamicCommands_) {
        if (cmd.id == id) return &cmd;
    }
    for (const auto& cmd : commands_) {
        if (cmd.id == id) return &cmd;
    }
    return nullptr;
}

bool CommandRegistry::executeById(const std::string& id, const std::string& arg) {
    const CommandEntry* cmd = findById(id);
    if (!cmd || !cmd->execute) return false;
    recordUsage(id);
    cmd->execute(arg);
    return true;
}

void CommandRegistry::recordUsage(const std::string& id) {
    if (id.empty()) return;
    auto it = std::find(recentIds_.begin(), recentIds_.end(), id);
    if (it != recentIds_.end()) {
        recentIds_.erase(it);
    }
    recentIds_.insert(recentIds_.begin(), id);
    constexpr size_t kMaxRecent = 16;
    if (recentIds_.size() > kMaxRecent) {
        recentIds_.resize(kMaxRecent);
    }
}

std::vector<CommandMatch> CommandRegistry::search(
    const std::string& query,
    CommandCategory category
) const {
    const std::string trimmed = trimCopy(query);
    const std::string queryLower = toLowerCopy(trimmed);

    std::vector<CommandMatch> results;
    results.reserve(commands_.size() + 16);

    // Query dynamic board/context commands (e.g. live move commands: "mjc", "move 10 of diamonds")
    dynamicCommands_.clear();
    if (dynamicProvider_ && !queryLower.empty() &&
        (category == CommandCategory::All || category == CommandCategory::Play)) {
        dynamicCommands_ = dynamicProvider_(trimmed);
        for (size_t i = 0; i < dynamicCommands_.size(); ++i) {
            const auto& dcmd = dynamicCommands_[i];
            if (category != CommandCategory::All && dcmd.category != category) {
                continue;
            }
            CommandMatch m;
            m.command = &dcmd;
            // Rank dynamic board moves above static fuzzy matches while preserving provider order
            m.score = 1200 - static_cast<int>(i) * 8;
            results.push_back(std::move(m));
        }
    }

    auto recencyBonus = [this](const std::string& id) -> int {
        for (size_t i = 0; i < recentIds_.size(); ++i) {
            if (recentIds_[i] == id) {
                return static_cast<int>(recentIds_.size() - i) * 3;
            }
        }
        return 0;
    };

    for (const auto& cmd : commands_) {
        if (category != CommandCategory::All && cmd.category != category) {
            continue;
        }

        if (queryLower.empty()) {
            CommandMatch m;
            m.command = &cmd;
            m.score = 1 + recencyBonus(cmd.id);
            results.push_back(std::move(m));
            continue;
        }

        int bestScore = scoreCommandAgainstText(cmd, queryLower);
        std::string extractedArg;

        // If the command accepts an inline argument (e.g. "seed 2026"), try splitting
        // on the first whitespace so the prefix matches the command and the rest is passed as arg.
        if (cmd.acceptsArgument) {
            const size_t spacePos = trimmed.find(' ');
            if (spacePos != std::string::npos) {
                const std::string headLower = toLowerCopy(trimCopy(trimmed.substr(0, spacePos)));
                const std::string tail = trimCopy(trimmed.substr(spacePos + 1));
                if (!headLower.empty() && !tail.empty()) {
                    const int headScore = scoreCommandAgainstText(cmd, headLower);
                    if (headScore > 0 && headScore + 40 > bestScore) {
                        bestScore = headScore + 40;
                        extractedArg = tail;
                    }
                }
            }
        }

        if (bestScore > 0) {
            CommandMatch m;
            m.command = &cmd;
            m.score = bestScore + recencyBonus(cmd.id);
            m.extractedArg = std::move(extractedArg);
            results.push_back(std::move(m));
        }
    }

    if (!queryLower.empty()) {
        std::stable_sort(results.begin(), results.end(), [](const CommandMatch& a, const CommandMatch& b) {
            return a.score > b.score;
        });
    } else if (!recentIds_.empty()) {
        // Keep recently used items at the top when browsing with an empty query
        std::stable_sort(results.begin(), results.end(), [](const CommandMatch& a, const CommandMatch& b) {
            return a.score > b.score;
        });
    }

    return results;
}

} // namespace solengine
