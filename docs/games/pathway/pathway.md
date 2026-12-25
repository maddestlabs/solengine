---
id: "pathway"
name: "Pathway"
aka: []
family: "Pathway"
ancestor: null
decks: 1
info_type: "open"
mechanic: "expedition"
status: "documented"
eatscript: "../../../games/pathway.eats"
video: null
---

# Pathway

> **One-line summary:** Traverse a 12-card S-shaped path from start to destination by playing equal or higher cards from your 6-card hand (with 2 wild Jokers) and taking each crossed card into your hand.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `pathway` |
| **Family** | [Pathway](./README.md) |
| **Decks** | 1 (54 cards: standard 52 + 2 Jokers) |
| **Information Model** | Open |
| **Status** | `documented` |
| **Eatscript Source** | [games/pathway.eats](../../../games/pathway.eats) |
| **Play Online** | [Play Pathway](https://solitaireengine.org/?game=pathway) |

---

## 1. History & Lineage

- **Origin:** Original SolEngine expedition solitaire created in 2026.
- **Lineage:** Built around a hand-management "stepping-stone" mechanic where every crossing trades a stronger card from your hand for the weaker card on the path, turning the entire 12-card trail into a forward-looking resource puzzle.

---

## 2. Formal Rules

<GameLayoutDiagram />

### Setup & Deal
- **Deck:** One 54-card deck (52 standard cards plus 2 wild Jokers).
- **Zones:**
  - <ZoneRef zones="3-14">Path (Z3–Z14)</ZoneRef>: 12 cards dealt face-up in a sweeping **S-shaped path** rotated counter-clockwise so `Z3` (**Start**, Step 1) begins at the bottom-left right beside your Hand, climbs over the top-left arch, sweeps down through the center, curves under the bottom-right arch, and climbs to `Z14` (**Destination**, Step 12) at the top-right.
  - <ZoneRef zones="15-20">Player Hand (Z15–Z20)</ZoneRef>: 6 cards dealt face-up in a fan along the bottom of the board.
  - The remaining 36 cards remain unused in the hidden Stock (`Z0`).

### Play Mechanics
- **Sequential Traversal:** You must cross the path strictly in order from Step 1 (`Z3`) to Step 12 (`Z14`).
- **Crossing a Path Card:** Drag a card from your Hand onto the next face-up card on the path—or single-click the Hand card—to cross it.
  - **Equal or Higher Rank Wins (Suit Ignored):** Any card of equal or higher rank (`2 < 3 < 4 < 5 < 6 < 7 < 8 < 9 < 10 < J < Q < K < A`, Ace high) crosses the path card. Matching the exact rank lets you cross without losing hand strength.
  - **Wild Jokers:** A Joker in your Hand can cross *any* card on the path (including Aces and another Joker). Conversely, a Joker lying on the path is a wild space that *any* card from your Hand can cross—letting you pick the Joker up into your Hand.
- **Swap in Place:** When you cross a path card:
  1. Your played Hand card is placed **face-down** in that path slot (preserving the visual S-path and marking your progress).
  2. The crossed path card is taken **face-up** into your Hand in the vacated slot.

### Win & Loss Conditions
- **Victory:** Cross all 12 cards along the path (reaching and crossing Step 12, `Z14`).
- **Loss / Defeat:** You are stranded if no card in your 6-card Hand can beat the next uncrossed card on the path.

### Rule Ambiguities & SolEngine Conventions
| Rule Point | Possible Variations | SolEngine Convention |
| :--- | :--- | :--- |
| **Ace rank** | Ace low (1) vs. Ace high (14) | **Ace high (14)** — beats King; beaten only by a Joker. |
| **Joker on the path** | Unbeatable vs. wild free crossing | **Wild space** — any card in Hand may cross a path Joker and claim it into Hand. |
| **Ties (equal rank)** | Equal-or-higher vs. strictly higher | **Equal or higher** allowed — matching rank crosses cleanly without losing rank value. |

---

## 3. Eatscript Implementation Mapping

Synchronized with [games/pathway.eats](../../../games/pathway.eats).

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock (Hidden) | Holds the 36 undealt deck cards off-screen. |
| `1` | Waste (Hidden) | Empty transit buffer used for atomic card swaps. |
| `2` | Foundation (Hidden) | Unused, positioned off-screen. |
| `3..14` | Path Steps 1–12 | Sweeping rotated S-path (`Z3` bottom-left Start → `Z14` top-right Destination). Crossed cards flip face-down in place. |
| `15..20` | Player Hand | 6 face-up hand slots in a gentle arc along the bottom. |

### Callbacks & Shared Helpers
- `on_layout`: `pw_layout` — positions the 3×4 serpentine S-path and 6-card bottom hand arc, hiding `Z0..Z2`.
- `on_deal`: `pw_on_deal` — initializes `STEP = 0` and renders the `pathway_stats` HUD card.
- `can_pick` / `can_drop` / `on_drop`: `pw_can_pick`, `pw_can_drop`, `pw_on_drop` — enables dragging any valid hand card onto the current path step (`3 + STEP`).
- `on_card_click`: `pw_on_card_click` — enables single-click crossing from any valid hand card.
- `on_turn_end`: `pw_on_turn_end` — refreshes the `pathway_stats` progress card.
- `get_status`: `pw_get_status` — returns `"victory"` at `STEP >= 12`, `"defeat"` when `pw_legal_move_count() == 0`, else `"playing"`.

---

## 4. Solver Considerations

### Search & Information Profile
- **Information Visibility:** Fully open — all 12 path cards and all 6 hand cards are visible from move 1.
- **Branching Factor:** At most 6 legal choices per step (typically 2–4), with a fixed depth of 12 plies.
- **Cycles & Transpositions:** Zero cycles (every move strictly increments `STEP` from `0` to `12`). Distinct hand orderings with the same multiset of ranks are strategically equivalent.

### Heuristic (`eval_heuristic`) Design
- `pw_eval()` scores `STEP * 500 + hand_val * 24 + jokers * 80 + legal_moves * 15`, where Jokers carry high value (`22`) and Aces count as `14`.
- Because every non-Joker crossing either preserves rank (on an exact match) or lowers the sum of ranks in your hand, preserving high cards and Jokers in hand correlates strongly with surviving late high-rank path cards.
