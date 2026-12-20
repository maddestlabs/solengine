#ifndef SOLENGINE_CARD_LAYOUT_CODEC_HPP
#define SOLENGINE_CARD_LAYOUT_CODEC_HPP

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace solengine {

/**
 * Engine-agnostic representation of a single playing card token in `card-layout/1`.
 * Notation: `[~]<Rank><Suit>[#<deckCopy>]` or `[~]JB` / `[~]JR` for Black/Red Jokers.
 */
struct CardLayoutToken {
    uint8_t suit{0};       // 0=Spades, 1=Hearts, 2=Diamonds, 3=Clubs
    uint8_t rank{1};       // 1=Ace .. 13=King
    bool faceUp{true};
    bool isJoker{false};   // Black Joker: suit=0 (Spades), Red Joker: suit=1 (Hearts)
    uint8_t deckCopy{0};   // Optional 1-based deck copy disambiguator (0 = unspecified)
};

/**
 * Optional template deal directive for a pile when concrete `cards` are omitted.
 */
struct CardLayoutDeal {
    int32_t count{0};
    std::string face{"down"}; // "down", "up", "top_up", "pattern"
    std::string pattern;      // Used when face == "pattern" (e.g. "DDDDU")
};

/**
 * Optional per-card metadata (stored under `ext.solengine.card_meta` when non-empty).
 */
struct CardLayoutCardMeta {
    std::map<std::string, int32_t> stats;
    std::vector<std::string> tags;
};

/**
 * A single pile / zone / hand / loose card in `card-layout/1`.
 * All spatial coordinates and fan vectors are in card-width units (1.0 = card width, 1.4 = card height).
 */
struct CardLayoutPile {
    std::string id;
    std::string role{"tableau"};      // tableau, foundation, stock, waste, freecell, reserve, hand, trick, meld, discard, kitty, loose
    std::optional<int32_t> owner;     // Optional 0-based seat index (nullopt = shared table pile)
    std::string visibility{"public"}; // "public", "owner", "hidden"

    float x{0.0f};                    // Center X in card-width units (cw)
    float y{0.0f};                    // Center Y in card-width units (cw)
    float rot{0.0f};                  // Clockwise rotation in degrees
    int32_t z{0};                     // Layer / draw order (higher renders on top)
    bool slot{true};                  // Render empty-slot well when 0 cards

    float fanDownX{0.0f};             // Face-down per-card fan offset X (cw)
    float fanDownY{0.0f};             // Face-down per-card fan offset Y (cw)
    float fanUpX{0.0f};               // Face-up per-card fan offset X (cw)
    float fanUpY{0.0f};               // Face-up per-card fan offset Y (cw)
    float arc{0.0f};                  // Optional total angular sweep in degrees (for curved hands / radial fans)

    bool hasDeal{false};
    CardLayoutDeal deal;

    bool hasCards{false};
    std::vector<CardLayoutToken> cards;
    std::vector<CardLayoutCardMeta> cardMeta; // Parallel to cards when non-empty
};

/**
 * Complete `card-layout/1` document supporting both single-player solitaire
 * and multiplayer card games (Hearts, Spades, Crazy Eights, Bridge, etc.).
 */
struct CardLayoutDoc {
    std::string spec{"card-layout/1"};
    std::string name;
    std::string author;
    std::string description;
    std::vector<std::string> tags;

    std::string mode{"auto"};         // "auto", "template", "snapshot"
    std::string fit{"uniform"};       // "uniform", "responsive"
    std::string origin{"center"};     // "center", "top_left"
    float cardAspect{1.4f};
    int32_t decks{1};
    int32_t jokers{0};
    int32_t seats{1};
    uint32_t seed{0};

    std::vector<CardLayoutPile> piles;

    [[nodiscard]] bool hasConcreteCards() const noexcept {
        for (const auto& p : piles) {
            if (p.hasCards && !p.cards.empty()) return true;
        }
        return false;
    }
};

struct SavedLayoutEntry {
    std::string name;
    std::string filePath;
    bool isSnapshot{false};
    int32_t pileCount{0};
    int32_t cardCount{0};
    int32_t seats{1};
};

// Card token helpers
[[nodiscard]] std::string formatCardLayoutToken(const CardLayoutToken& tok);
bool parseCardLayoutToken(const std::string& tokenStr, CardLayoutToken& outTok);

// Core JSON codec (engine-agnostic, `card-layout/1`)
[[nodiscard]] std::string serializeCardLayoutJson(const CardLayoutDoc& doc);
[[nodiscard]] std::string encodeCardLayoutShareCode(const CardLayoutDoc& doc);
bool parseCardLayoutJson(const std::string& jsonOrShareCode, CardLayoutDoc& outDoc, std::string* outError = nullptr);

// Cross-platform saved layouts folder & file I/O
[[nodiscard]] std::string getSavedCardLayoutsDir();
[[nodiscard]] std::string sanitizeLayoutFilenameSlug(const std::string& name);
bool saveCardLayoutToFile(const CardLayoutDoc& doc, const std::string& filePath, std::string* outError = nullptr);
bool loadCardLayoutFromFile(const std::string& filePath, CardLayoutDoc& outDoc, std::string* outError = nullptr);
[[nodiscard]] std::vector<SavedLayoutEntry> listSavedCardLayouts();

} // namespace solengine

#endif // SOLENGINE_CARD_LAYOUT_CODEC_HPP
