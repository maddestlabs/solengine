#ifndef SOLENGINE_MOVE_COMMAND_PARSER_HPP
#define SOLENGINE_MOVE_COMMAND_PARSER_HPP

#include "solengine/command_registry.hpp"
#include "solengine/solitaire_board.hpp"
#include <functional>
#include <string>
#include <vector>

namespace solengine {

/**
 * Pure-CPU board move command parser & live suggestion provider.
 * Supports both ultra-fast shorthand ("mjc", "m10d", "mjc qh", "mjc f", "m3 7")
 * and natural-language / speech-to-text phrases ("move jack of clubs to queen of hearts",
 * "move ten of diamonds to foundation", "draw stock", "where is 7 of spades").
 *
 * Shared identically by Desktop GUI, WebAssembly GUI, and Terminal (soltui).
 */
class MoveCommandParser {
public:
    using MoveExecutedCallback = std::function<void(bool ok, const std::string& narration)>;

    /// Build a CommandRegistry::DynamicCommandProvider bound to a live SolitaireBoard.
    /// `onExecuted` is called after any generated move command runs, with a speakable narration string.
    static CommandRegistry::DynamicCommandProvider makeProvider(
        SolitaireBoard* board,
        MoveExecutedCallback onExecuted = nullptr
    );

    /// Generate live CommandEntry suggestions for the current board state and query string.
    static std::vector<CommandEntry> queryBoardMoves(
        SolitaireBoard& board,
        const std::string& query,
        const MoveExecutedCallback& onExecuted = nullptr
    );

    /// Human-readable card name for speech/accessibility (e.g. "Jack of Clubs").
    [[nodiscard]] static std::string cardSpokenName(const Card& c);

    /// Compact card notation (e.g. "J♣", "10♦").
    [[nodiscard]] static std::string cardCompactName(const Card& c);

    /// Human-readable pile name (e.g. "Column 3", "Foundation 1", "FreeCell 2", "Waste").
    [[nodiscard]] static std::string pileSpokenName(const Pile& p);

    /// Compact pile tag (e.g. "T3", "F1", "C2", "WST", "STK").
    [[nodiscard]] static std::string pileCompactTag(const Pile& p);
};

} // namespace solengine

#endif // SOLENGINE_MOVE_COMMAND_PARSER_HPP
