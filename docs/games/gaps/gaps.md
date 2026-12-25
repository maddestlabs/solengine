---
id: "gaps"
name: "Gaps"
aka: ["Montana", "Addiction", "Spaces", "Blue Moon"]
family: "Gaps"
ancestor: null
decks: 1
info_type: "open"
mechanic: "sequence"
status: "documented"
eatscript: "../../../games/gaps.eats"
video: null
---

# Gaps

> **One-line summary:** The beloved 4×13 spatial grid puzzle (Montana) — remove the 4 Aces to create four sliding gaps, then arrange each row into a clean `2 → K` same-suit sequence across 2 partial-lock redeals.

| Field | Value |
| :--- | :--- |
| **Game ID** | `gaps` |
| **Family** | Gaps |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open (all 52 cards visible at deal) |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/gaps.eats](../../../games/gaps.eats#L160-L212) |
| **Play Online** | [Play Gaps](https://solitaireengine.org/?game=gaps) |

---

## 1. History & Lineage

- **20th-Century Classic:** Documented in `[MoreheadMottSmith1949]` and `[Parlett1979]` under *Montana*, *Gaps*, and *Addiction*. Its sliding-tile puzzle feel (like the 15-puzzle played with a full deck of cards) makes it completely distinct from standard tableau-building solitaires.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Grid (4 rows × 13 columns):** All 52 cards dealt face-up; the **4 Aces are immediately removed**, leaving 4 empty **gaps**.

### Play Mechanics
- **Filling Gaps:** Into any empty gap, move the card that is **one rank higher in the same suit** than the card immediately to the gap's **left** (e.g., if `5♠` sits left of a gap, only `6♠` may move there).
- **Leftmost Column:** Any **Two (`2`)** may move into an empty gap in column 1.
- **Dead Gaps:** A gap immediately to the right of a **King** (or another empty gap) cannot be filled until a redeal.
- **Partial-Lock Redeals (2 allowed):** When no legal moves remain, click Redeal — all cards already in correct `2, 3, 4...` suit sequence anchored at the left edge of each row **stay locked in place**, while all remaining unsorted cards are gathered, shuffled, and re-dealt with fresh gaps right after each locked sequence.

### Win & Loss Conditions
- **Victory:** All 4 rows form complete `2 → K` same-suit runs (with the 4 trailing gaps on the right).
- **Loss / Deadlock:** Both redeals are spent and the grid is not solved.

---

## 3. Solver Considerations

- With 2 redeals, Gaps is a deep, tactical open puzzle: skilled players win **~35–50%** of deals (`[WolterSolitaire]`, `[GoodsolPGS]`). Never blindly move a King into the final column if it strands a chain — and plan which Twos open column 1 so you maximize locked cards before Redeal 1.

---

## 4. References
- `[MoreheadMottSmith1949]`, `[Parlett1979]`, `[WolterSolitaire]`, `[GoodsolPGS]`, `[PySolFC]`.
