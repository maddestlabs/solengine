---
id: "bowling_solitaire"
name: "Bowling Solitaire"
aka: ["Sackson Bowling", "Ten-Pin Solitaire"]
family: "Bowling"
ancestor: null
decks: 1
info_type: "open"
mechanic: "clearing"
status: "documented"
eatscript: "../../../games/bowling.eats"
video: null
---

# Bowling Solitaire

> **One-line summary:** Sid Sackson's 10-frame Bowling Solitaire (1969) — knock down 1 to 3 adjacent pins using Ball cards matching their sum modulo 10, scoring strikes and spares across 10 frames.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `bowling_solitaire` |
| **Family** | Bowling |
| **Decks** | 20-card subset (A–10 of 2 suits; no J/Q/K) |
| **Information Model** | Open |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/bowling.eats](../../../games/bowling.eats#L756) |
| **Play Online** | [Play Bowling Solitaire](https://solitaireengine.org/?game=bowling_solitaire) |

---

## 1. History & Lineage

- **Invention:** Designed by American game designer **Sid Sackson** and published in *A Gamut of Games* (1969) `[Parlett1979]`. Also documented in `[GoodsolPGS]` and `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 20 cards — Aces through 10s of two suits (`suit_count: 2`, `exclude_ranks: [11, 12, 13]`). Card values are Ace = `1` through `9`, and `10 = 0` (modulo 10).
- **10 Bowling Pins:** 10 cards dealt face-up in a 4–3–2–1 triangular bowling-pin formation (`zones 1..10`).
- **Ball Rack:** The remaining 10 cards are dealt face-up into 3 piles of **5, 3, and 2** cards (`zones 11..13`). Only the top card of each pile is playable.

### Play Mechanics
- Select **1 to 3 adjacent, connected pins** and click a top Ball card whose value matches the **sum of the selected pins modulo 10** (e.g., `7 + 3 = 10 ≡ 0` knocked down by a `10`; `6 + 8 = 14 ≡ 4` knocked down by a `4`).
- Shortcut: drag a Ball card directly onto a single matching pin.
- Adjacency includes horizontal/diagonal neighbors in the triangle; a 3-pin selection must form a connected group.
- **Advancing the Frame:** Click the Next Ball / Next Frame control (`zone 14`) when no more knockdowns are possible. Ending Ball 1 discards 1 top card from the tallest Ball pile before Ball 2.
- **Scoring:** Standard ten-pin bowling rules across 10 frames, including **Strike** and **Spare** bonus rolls.

### Win & Loss Conditions
- **Victory:** Score **100 or more points** across the 10 frames.
- **Loss:** Finish Frame 10 with fewer than 100 points.

---

## 3. Eatscript Implementation Mapping

Defined in [games/bowling.eats](../../../games/bowling.eats#L756) (`layout: "grid"`, `dynamic_layout: True`, `allow_undo: False`).

- **Zones:** `1..10` = 10 Bowling Pins, `11..13` = 3 Ball Rack piles (5, 3, 2), `14` = Next Ball / Next Frame action slot.
- **Callbacks:** `bowl_on_deal`, `bowl_layout`, `bowl_can_pick`, `bowl_can_drop`, `bowl_on_drop`, `bowl_on_card_click`, `bowl_on_stock_click`, `bowl_on_demo_step`, `bowl_status`.

---

## 4. Solver Considerations

- **Seed Status:** `not_applicable` (`supports_solver: False`). Bowling Solitaire is a multi-frame re-dealt scoring game with multi-card subset selection and custom ball-advance transitions outside the standard single-deal foundation/clearing solver.

---

## 5. References

- `[Parlett1979]`, `[GoodsolPGS]`, `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
