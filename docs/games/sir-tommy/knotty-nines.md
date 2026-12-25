---
id: "knotty_nines"
name: "Knotty Nines"
aka: []
family: "Sir Tommy"
ancestor: "trusty_twelve"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/sir_tommy.eats"
video: null
---

# Knotty Nines

> **One-line summary:** Tighter 9-pile cousin of Trusty Twelve on a 3×3 grid — build down regardless of suit (single cards), auto-refilling empty slots from Stock until the 43-card Stock is empty.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `knotty_nines` |
| **Family** | Sir Tommy |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; low-win-rate solver blocker logged)* |
| **Eatscript Source** | [games/sir_tommy.eats](../../../games/sir_tommy.eats) |
| **Play Online** | [Play Knotty Nines](https://solitaireengine.org/?game=knotty_nines) |

---

## 1. History & Lineage

*Knotty Nines* tightens [Trusty Twelve](./trusty-twelve.md) from twelve piles down to a 3×3 grid of nine piles `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 1 standard 52-card deck.
- **Stock (`0`):** 43 cards; automatically deals 1 face-up card into any emptied grid slot.
- **3×3 Grid (`3..11`):** 9 single-card piles; build down regardless of suit (single cards only). Win as soon as the Stock is completely emptied.

---

## 3. Eatscript Implementation Mapping

Defined in [games/sir_tommy.eats](../../../games/sir_tommy.eats): `kn9_layout`, `kn9_eval`, `kn9_pick`, `kn9_drop`, `kn9_te`, `kn9_status`.

---

## 4. Solver Considerations

- **Seed Status:** `placeholder` — scripted solver scanned 350 seeds with 0 wins (tight 9-pile Trusty Twelve variant; queued for native solver in `catalog.json` `seed_notes`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
