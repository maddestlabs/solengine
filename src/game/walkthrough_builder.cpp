#include "solengine/walkthrough_builder.hpp"
#include "solengine/auto_play_controller.hpp"
#include "solengine/solitaire_board.hpp"
#include "solengine/i18n.hpp"

#include <algorithm>
#include <cctype>
#include <unordered_set>

namespace solengine {

namespace {

std::string normalizeConceptKey(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    bool lastSpace = false;
    for (unsigned char c : text) {
        if (std::isalnum(c)) {
            out.push_back(static_cast<char>(std::tolower(c)));
            lastSpace = false;
        } else if (!lastSpace && !out.empty()) {
            out.push_back(' ');
            lastSpace = true;
        }
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

std::string stripDocBrackets(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    for (size_t i = 0; i < text.size(); ++i) {
        if (i + 1 < text.size() &&
            ((text[i] == '[' && text[i + 1] == '[') || (text[i] == ']' && text[i + 1] == ']'))) {
            ++i;
            continue;
        }
        out.push_back(text[i]);
    }
    return out;
}

std::string truncateText(std::string text, size_t maxLen) {
    if (text.size() <= maxLen) return text;
    if (maxLen <= 3) return text.substr(0, maxLen);
    text.resize(maxLen - 3);
    while (!text.empty() && text.back() == ' ') text.pop_back();
    text += "...";
    return text;
}

bool parseDemoActionString(std::string_view str, SolverMove& outMove) {
    if (str.empty()) return false;
    size_t c1 = str.find(',');
    std::string_view act = (c1 == std::string_view::npos) ? str : str.substr(0, c1);

    int vals[3] = {0, 0, 0};
    int vi = 0;
    if (c1 != std::string_view::npos) {
        size_t pos = c1 + 1;
        while (pos < str.size() && vi < 3) {
            size_t comma = str.find(',', pos);
            if (comma == std::string_view::npos) comma = str.size();
            int acc = 0;
            for (size_t k = pos; k < comma; ++k) {
                if (str[k] >= '0' && str[k] <= '9') acc = acc * 10 + (str[k] - '0');
            }
            vals[vi++] = acc;
            pos = comma + 1;
        }
    }

    outMove = SolverMove{};
    if (act == "stock") {
        outMove.action = SolverMove::Action::DrawStock;
        outMove.fromPile = static_cast<uint8_t>(std::clamp(vals[0], 0, 255));
        outMove.toPile = static_cast<uint8_t>(std::clamp(vals[1], 0, 255));
        return true;
    }
    if (act == "click") {
        outMove.action = SolverMove::Action::ClickCard;
        outMove.fromPile = static_cast<uint8_t>(std::clamp(vals[0], 0, 255));
        outMove.toPile = outMove.fromPile;
        outMove.cardIndex = static_cast<uint8_t>(std::clamp(vals[2], 0, 255));
        return true;
    }
    if (act == "move") {
        outMove.action = SolverMove::Action::MoveCards;
        outMove.fromPile = static_cast<uint8_t>(std::clamp(vals[0], 0, 255));
        outMove.toPile = static_cast<uint8_t>(std::clamp(vals[1], 0, 255));
        outMove.cardIndex = static_cast<uint8_t>(std::clamp(vals[2], 0, 255));
        return true;
    }
    if (act == "pair") {
        outMove.action = SolverMove::Action::PairPyramid;
        outMove.fromPile = static_cast<uint8_t>(std::clamp(vals[0], 0, 255));
        outMove.secondFromPile = static_cast<uint8_t>(std::clamp(vals[1], 0, 255));
        outMove.toPile = static_cast<uint8_t>(std::clamp(vals[2], 0, 255));
        return true;
    }
    return false;
}

bool executeSolverMoveOnBoard(SolitaireBoard& board, const SolverMove& mv) {
    if (mv.action == SolverMove::Action::DrawStock) {
        return board.drawFromStock();
    }
    if (mv.action == SolverMove::Action::PairPyramid) {
        return board.executePyramidPair(mv.fromPile, mv.secondFromPile, mv.toPile);
    }
    if (mv.action == SolverMove::Action::ClickCard) {
        return board.smartMove(mv.fromPile, mv.cardIndex);
    }
    if (mv.action == SolverMove::Action::CardAction) {
        return board.invokeCardAction(mv.actionId);
    }
    return board.executeMove(mv.fromPile, mv.cardIndex, mv.toPile, true);
}

void appendDocOpeningHighlights(const SolitaireBoard& board, std::vector<ReplayHighlight>& out) {
    const auto& doc = board.docManifest();
    const size_t pileCount = board.piles().size();
    const HighlightStyle styles[3] = {
        HighlightStyle::Primary,
        HighlightStyle::Accent,
        HighlightStyle::Primary
    };
    size_t added = 0;
    for (const auto& zd : doc.zones) {
        if (added >= 2 || out.size() >= ReplayTrack::kMaxHighlightsPerNote) break;
        if (zd.zoneIndex >= pileCount) continue;
        ReplayHighlight hl{};
        hl.style = styles[added % 3];
        if (zd.zoneIndices.size() > 1) {
            bool contiguous = true;
            for (size_t i = 1; i < zd.zoneIndices.size(); ++i) {
                if (zd.zoneIndices[i] != zd.zoneIndices[i - 1] + 1) {
                    contiguous = false;
                    break;
                }
            }
            if (contiguous) {
                hl.kind = HighlightKind::PileSpan;
                hl.pileIdx = zd.zoneIndices.front();
                hl.count = static_cast<uint8_t>(std::min<size_t>(zd.zoneIndices.size(), 255));
            } else {
                hl.kind = HighlightKind::Pile;
                hl.pileIdx = zd.zoneIndex;
                hl.count = 1;
            }
        } else {
            hl.kind = HighlightKind::Pile;
            hl.pileIdx = zd.zoneIndex;
            hl.count = 1;
        }
        out.push_back(hl);
        ++added;
    }
}

} // namespace

std::vector<ReplayHighlight> WalkthroughBuilder::parseHighlights(std::string_view encoded) {
    std::vector<ReplayHighlight> out;
    if (encoded.empty()) return out;

    size_t pos = 0;
    while (pos < encoded.size() && out.size() < ReplayTrack::kMaxHighlightsPerNote) {
        size_t semi = encoded.find(';', pos);
        if (semi == std::string_view::npos) semi = encoded.size();
        std::string_view token = encoded.substr(pos, semi - pos);
        pos = semi + 1;

        int vals[5] = {0, 0, 0, 0, 1};
        int vi = 0;
        size_t tpos = 0;
        while (tpos < token.size() && vi < 5) {
            size_t comma = token.find(',', tpos);
            if (comma == std::string_view::npos) comma = token.size();
            int acc = 0;
            for (size_t k = tpos; k < comma; ++k) {
                if (token[k] >= '0' && token[k] <= '9') {
                    acc = acc * 10 + (token[k] - '0');
                }
            }
            vals[vi++] = acc;
            tpos = comma + 1;
        }
        if (vi >= 3) {
            ReplayHighlight hl{};
            hl.kind = static_cast<HighlightKind>(std::clamp(vals[0], 0, 3));
            hl.style = static_cast<HighlightStyle>(std::clamp(vals[1], 0, 2));
            hl.pileIdx = static_cast<uint8_t>(std::clamp(vals[2], 0, 255));
            hl.startCard = static_cast<uint8_t>(std::clamp(vals[3], 0, 255));
            hl.count = static_cast<uint8_t>(std::clamp(vals[4], 0, 255));
            out.push_back(hl);
        }
    }
    return out;
}

bool WalkthroughBuilder::buildFromDemoSteps(
    const SolitaireBoard& startBoard,
    ReplayTrack& outTrack,
    size_t maxSteps
) {
    if (!startBoard.hasScriptDemoStep()) return false;

    const auto& def = startBoard.activeGameDef();
    ReplayTrack track{};
    track.version = ReplayTrack::kFormatVersion;
    track.flags = ReplayTrack_None;
    track.gameId = def.id;
    track.seed = startBoard.seed();
    const std::string gameTitle = def.name.empty()
        ? std::string(tr("common.game", "Game"))
        : std::string(I18n::instance().trGameName(def.id, def.name));
    track.title = truncateText(trf("wt.title", "{0} Walkthrough", {gameTitle}), ReplayTrack::kMaxTitleLen);

    SolitaireBoard sim = startBoard;
    std::unordered_set<std::string> seenConcepts;

    const size_t limit = std::min(maxSteps, ReplayTrack::kMaxMoves);
    for (size_t step = 0; step < limit; ++step) {
        if (sim.isVictory() || sim.gameStatus() == GameStatus::Defeat) {
            break;
        }

        TurnTransaction tx;
        std::string noteText;
        std::string conceptId;
        std::string highlightsStr;
        std::string demoActionStr;
        if (!sim.peekDemoStepTransaction(tx, noteText, &conceptId, &highlightsStr, &demoActionStr)) {
            break;
        }

        SolverMove mv{};
        bool hasMove = parseDemoActionString(demoActionStr, mv);
        if (!hasMove) {
            const auto& piles = sim.piles();
            const bool isPairGame = sim.isPyramidGame() || def.mechanic == "pairing" || def.family == "Mahjong";
            std::vector<BoardOp> moveOps;
            bool hasTag = false;
            BoardOp tagOp{};
            bool hasFlip = false;
            BoardOp flipOp{};
            for (const auto& op : tx.ops) {
                if (op.type == BoardOpType::MoveCards) moveOps.push_back(op);
                else if (op.type == BoardOpType::AddCardTag && !hasTag) { hasTag = true; tagOp = op; }
                else if (op.type == BoardOpType::FlipCard && !hasFlip) { hasFlip = true; flipOp = op; }
            }
            if (isPairGame && moveOps.size() >= 2 && moveOps[0].toPile == moveOps[1].toPile &&
                moveOps[0].fromPile != moveOps[1].fromPile) {
                mv.action = SolverMove::Action::PairPyramid;
                mv.fromPile = moveOps[0].fromPile;
                mv.cardIndex = static_cast<uint8_t>(std::min<uint32_t>(moveOps[0].cardIdx, 255u));
                mv.secondFromPile = moveOps[1].fromPile;
                mv.toPile = moveOps[0].toPile;
                hasMove = true;
            } else if (hasTag && moveOps.empty()) {
                mv.action = SolverMove::Action::ClickCard;
                mv.fromPile = tagOp.fromPile;
                mv.toPile = tagOp.fromPile;
                mv.cardIndex = static_cast<uint8_t>(std::min<uint32_t>(tagOp.cardIdx, 255u));
                hasMove = true;
            } else if (!moveOps.empty()) {
                const auto& op = moveOps[0];
                const bool fromStock = (op.fromPile < piles.size() && piles[op.fromPile].type == PileType::Stock);
                mv.action = fromStock ? SolverMove::Action::DrawStock : SolverMove::Action::MoveCards;
                mv.fromPile = op.fromPile;
                mv.toPile = op.toPile;
                mv.cardIndex = static_cast<uint8_t>(std::min<uint32_t>(op.cardIdx, 255u));
                hasMove = true;
            } else if (hasFlip) {
                mv.action = SolverMove::Action::ClickCard;
                mv.fromPile = flipOp.fromPile;
                mv.toPile = flipOp.fromPile;
                mv.cardIndex = static_cast<uint8_t>(std::min<uint32_t>(flipOp.cardIdx, 255u));
                hasMove = true;
            }
        }

        if (!hasMove) {
            return false;
        }

        // Capture fallback note from pre-step board before mutating sim
        if (noteText.empty()) {
            noteText = AutoPlayController::buildAutoRuleNote(sim, mv);
        }

        // Verify this exact player-facing SolverMove executes cleanly on sim
        if (!executeSolverMoveOnBoard(sim, mv)) {
            return false;
        }

        track.moves.push_back(mv);

        std::vector<ReplayHighlight> highlights = parseHighlights(highlightsStr);
        bool keepText = false;
        if (!noteText.empty()) {
            const std::string key = !conceptId.empty()
                ? ("concept:" + conceptId)
                : normalizeConceptKey(noteText);
            if (!key.empty() && seenConcepts.insert(key).second) {
                keepText = true;
            }
        }

        if (keepText || !highlights.empty()) {
            if (keepText && highlights.empty()) {
                AutoPlayController::appendReferencedZoneHighlights(sim, noteText, highlights);
            }
            uint8_t flags = ReplayNote_HighlightMove;
            if (!highlights.empty()) flags |= ReplayNote_HasHighlights;
            track.setNote(
                step,
                keepText ? truncateText(stripDocBrackets(noteText), ReplayTrack::kMaxNoteTextLen) : "",
                flags,
                std::move(highlights)
            );
        }
    }

    if (track.moves.size() < 2) {
        return false;
    }

    // Ensure Step 0 has an inviting opening note if none was emitted
    if (const ReplayNote* n0 = track.findNote(0); !n0 || n0->text.empty()) {
        const auto& doc = startBoard.docManifest();
        std::string intro = !doc.winGoal.empty() ? stripDocBrackets(doc.winGoal) : def.description;
        if (!intro.empty()) {
            std::vector<ReplayHighlight> hls = n0 ? n0->highlights : std::vector<ReplayHighlight>{};
            if (hls.empty()) appendDocOpeningHighlights(startBoard, hls);
            uint8_t flags = ReplayNote_HighlightMove | (hls.empty() ? 0 : ReplayNote_HasHighlights);
            track.setNote(0, truncateText(trf("wt.goal", "Goal: {0}", {intro}), ReplayTrack::kMaxNoteTextLen), flags, std::move(hls));
        }
    }

    outTrack = std::move(track);
    return true;
}

void WalkthroughBuilder::enrichSolverTrack(
    const SolitaireBoard& startBoard,
    const std::vector<SolverMove>& solvedMoves,
    ReplayTrack& outTrack
) {
    const auto& def = startBoard.activeGameDef();
    ReplayTrack track{};
    track.version = ReplayTrack::kFormatVersion;
    track.flags = ReplayTrack_None;
    track.gameId = def.id;
    track.seed = startBoard.seed();
    const std::string gameTitle = def.name.empty()
        ? std::string(tr("common.game", "Game"))
        : std::string(I18n::instance().trGameName(def.id, def.name));
    track.title = truncateText(trf("wt.title", "{0} Walkthrough", {gameTitle}), ReplayTrack::kMaxTitleLen);

    const size_t limit = std::min(solvedMoves.size(), ReplayTrack::kMaxMoves);
    track.moves.assign(solvedMoves.begin(), solvedMoves.begin() + static_cast<ptrdiff_t>(limit));

    SolitaireBoard sim = startBoard;
    std::unordered_set<std::string> seenConcepts;

    for (size_t i = 0; i < limit && track.notes.size() < ReplayTrack::kMaxNotes; ++i) {
        const auto& mv = track.moves[i];
        std::string noteText = AutoPlayController::buildAutoRuleNote(sim, mv);
        std::vector<ReplayHighlight> highlights;

        if (i == 0) {
            const auto& doc = startBoard.docManifest();
            const std::string goal = !doc.winGoal.empty() ? stripDocBrackets(doc.winGoal) : def.description;
            if (!goal.empty()) {
                // Keep Step 0 focused purely on the Goal so the first move's rule
                // (Foundation, Tableau, Stock, etc.) appears cleanly as its own hint
                // on the next matching move without being marked seen prematurely.
                noteText = trf("wt.goal", "Goal: {0}", {goal});
                AutoPlayController::appendReferencedZoneHighlights(sim, noteText, highlights);
                if (highlights.empty()) {
                    appendDocOpeningHighlights(startBoard, highlights);
                }
            }
        }

        if (!noteText.empty()) {
            const std::string key = normalizeConceptKey(noteText);
            if (!key.empty() && seenConcepts.insert(key).second) {
                if (highlights.empty()) {
                    AutoPlayController::appendReferencedZoneHighlights(sim, noteText, highlights);
                }
                uint8_t flags = ReplayNote_HighlightMove | (highlights.empty() ? 0 : ReplayNote_HasHighlights);
                track.setNote(i, truncateText(noteText, ReplayTrack::kMaxNoteTextLen), flags, std::move(highlights));
            }
        }

        if (!executeSolverMoveOnBoard(sim, mv)) {
            break;
        }
    }

    outTrack = std::move(track);
}

int WalkthroughBuilder::scorePedagogicalRichness(const ReplayTrack& track) noexcept {
    int textNotes = 0;
    int totalHighlights = 0;
    for (const auto& n : track.notes) {
        if (!n.text.empty()) ++textNotes;
        totalHighlights += static_cast<int>(n.highlights.size());
    }
    return textNotes * 12 + totalHighlights * 3 + static_cast<int>(std::min<size_t>(track.moves.size(), 20));
}

} // namespace solengine
