#ifndef SOLENGINE_WALKTHROUGH_BUILDER_HPP
#define SOLENGINE_WALKTHROUGH_BUILDER_HPP

#include "solengine/replay_track.hpp"
#include <cstddef>
#include <string_view>
#include <vector>

namespace solengine {

class SolitaireBoard;

/**
 * Auto-generates annotated, interactive ReplayTracks from either:
 *  - Scripted games implementing on_demo_step() (e.g., Bowling Solitaire), or
 *  - Solver-backed games via SolitaireSolver move sequences + GameDocManifest.
 *
 * Output tracks work directly with AutoPlayController::startReplay(), unlocking
 * WATCH / GUIDE interactive mode, multi-color ember highlights, timeline scrubbing,
 * soft-branching, and shareable "sol1:" tutorial codes for any game.
 */
class WalkthroughBuilder {
public:
    /// Parse compact serialized highlight specs ("kind,style,pile,start,count;...").
    [[nodiscard]] static std::vector<ReplayHighlight> parseHighlights(std::string_view encoded);

    /// Compile a verified, annotated ReplayTrack by simulating on_demo_step() on a copy of board.
    /// Returns true if at least 2 real player-verified moves were compiled.
    [[nodiscard]] static bool buildFromDemoSteps(
        const SolitaireBoard& startBoard,
        ReplayTrack& outTrack,
        size_t maxSteps = 28
    );

    /// Enrich a solver move sequence into an annotated ReplayTrack with a Step 0 doc tour
    /// and deduplicated rule notes synthesized from GameDocManifest + buildAutoRuleNote().
    static void enrichSolverTrack(
        const SolitaireBoard& startBoard,
        const std::vector<SolverMove>& solvedMoves,
        ReplayTrack& outTrack
    );

    /// Score a walkthrough track by pedagogical richness (unique rule notes + highlights + length).
    [[nodiscard]] static int scorePedagogicalRichness(const ReplayTrack& track) noexcept;
};

} // namespace solengine

#endif // SOLENGINE_WALKTHROUGH_BUILDER_HPP
