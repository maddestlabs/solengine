---
id: "pitchfork"
name: "Pitchfork"
aka: []
family: "FreeCell"
ancestor: "needle"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/freecell.eats"
video: null
---

# Pitchfork

> **One-line summary:** Strict U-shaped Needle variant with a random starter card setting wrapping Foundations and a strictly take-only 7-card central Reserve.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `pitchfork` |
| **Family** | [FreeCell](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open |
| **Status** | `implemented` *(documented & seed verified)* |
| **Eatscript Source** | [games/freecell.eats](../../../games/freecell.eats) |
| **Play Online** | [Play Pitchfork](https://solitaireengine.org/?game=pitchfork) |

---

## 1. History & Lineage

*Pitchfork* modifies [Needle](./needle.md) by making the central 7-card reserve strictly take-only and introducing a Canfield-style random base rank `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 1 standard 52-card deck.
- **Foundations (`2..5`):** Starter card sets the wrapping base rank for all 4 suits (up in suit, K → A wrap).
- **U-Shaped Tableau (`6..14`):** 9 open columns dealt `[8, 6, 4, 4, 0, 4, 4, 6, 8]`; build down alternating colors (wrapping A → K, single cards); any card fills empty spaces.
- **Take-Only Reserve (`15`):** 7 open cards; top card plays to Foundations or Tableau; no cards may be dropped back onto the Reserve.

---

## 3. Eatscript Implementation Mapping

Defined in [games/freecell.eats](../../../games/freecell.eats): `pfk_deal`, `pfk_drop`, `hstk_layout`, `hstk_eval`, `hstk_pick`, `hstk_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (replay-verified solvable seed: `1`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
