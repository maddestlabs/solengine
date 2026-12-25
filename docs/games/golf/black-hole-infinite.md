---
id: "black_hole_infinite"
name: "Black Hole Infinite"
aka: ["Procedural Black Hole", "All in a Row Infinite", "Quasar"]
family: "Golf"
ancestor: "black_hole"
decks: 1
info_type: "open"
mechanic: "clearing"
status: "documented"
eatscript: "../../../games/golf.eats"
video: null
---

# Black Hole Infinite

> **One-line summary:** Seeded generative open-information Black Hole — synthesizes unique 51-card partitions across cosmic radial and cascading topologies with zero stock.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `black_hole_infinite` |
| **Family** | [Golf Family](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open (perfect information) |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/golf.eats](../../../games/golf.eats#L958) |
| **Play Online** | [Play Black Hole Infinite](https://solitaireengine.org/?game=black_hole_infinite) |

---

## 1. History & Lineage

- **Origin:** An original SolEngine procedural variant (2026) expanding David Parlett's [Black Hole](./black-hole.md) `[Parlett1979]` from a fixed 17×3 ring into a family of seeded generative layouts.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **Black Hole (Foundation):** Starts with the **Ace of Spades** (`A♠`).
- **Procedural Tableau (51 Cards):** All 51 remaining cards are dealt face-up into a seeded partition (13–21 piles of 2–4 cards) embedded into one of 6 layout families: `ORBITAL RINGS`, `SPIRAL`, `POLAR ROSE`, `CLUSTER`, `QUASAR HORIZON`, or `CASCADE`.
- **Stock:** None (`stock_deal_mode: "none"`).

### Play Mechanics
- Move any exposed/top card onto the Black Hole if its rank is **±1** from the current top card regardless of suit, wrapping `K ↔ A` (e.g., `A♠ → 2♥ → A♣ → K♦`).
- Any generated layout can be locked in the Seed Dialog to replay the same geometry with fresh deals.

### Win & Loss Conditions
- **Victory:** Pull all 51 face-up cards into the Black Hole (52 cards total).
- **Loss:** No exposed card is within ±1 rank of the Black Hole.

---

## 3. Eatscript Implementation Mapping

Defined in [games/golf.eats](../../../games/golf.eats#L958) (`layout: "radial_clock"`, `wrap_ranks: True`, `tableau_all_face_up: True`, `foundation_starter_card: True`).

- **Zones:** `0..16` = procedural tableau piles (51 cards total; dynamically configured in `bhi_configure`), `17` = Black Hole foundation.
- **Callbacks:** `bhi_configure`, `bhi_deal`, `bhi_layout`, `bhi_card_action`, `bhi_layout_family`, `bhi_pick`, `bhi_drop`, `bhi_click`, `bhi_turn_end`, `bh_victory`, `bhi_status`, `bhi_eval`.

---

## 4. Solver Considerations

- Like classic Black Hole, this is an open-information cycle-free search of depth 51; unsolvable seeds terminate quickly when a rank gap blocks remaining cards.
- **Seed Status:** `verified` (seeds `7`, `37` replay-verified via `solcli.exe` under default 25k-state budget; seed `6` also solves within 65k states).

---

## 5. References

- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
