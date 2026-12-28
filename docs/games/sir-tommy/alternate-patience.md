---
id: "alternate_patience"
name: "Alternate Patience"
aka: []
family: "Sir Tommy"
ancestor: "auld_lang_syne"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/sir_tommy.eats"
video: null
---

# Alternate Patience

> **One-line summary:** One-deck opposing alternating-color patience — two Aces build UP and two Kings build DOWN in alternating colors from 4 row-dealt no-build piles, with 1 redeal.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `alternate_patience` |
| **Family** | Sir Tommy |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/sir_tommy.eats](../../../games/sir_tommy.eats) |
| **Play Online** | [Play Alternate Patience](https://solitaireengine.org/?game=alternate_patience) |

---

## 1. History & Lineage

*Alternate Patience* pairs the four-pile row-deal structure of [Auld Lang Syne](../auld-lang-syne/auld-lang-syne.md) with opposing Ace-up and King-down alternating-color foundations and one redeal `[SolSuite]`, `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 1 standard 52-card deck.
- **Foundations Up (`2..3`):** Pre-seeded with 1 black Ace and 1 red Ace; build **UP in alternating colors** (A → K).
- **Foundations Down (`4..5`):** Pre-seeded with 1 black King and 1 red King; build **DOWN in alternating colors** (K → A).
- **Tableau (`6..9`):** 4 piles dealt 1 face-up card each; **no building** on the tableau.
- **Stock (`0`):** Remaining 44 cards; deals 1 card onto each of the 4 tableau piles (1 redeal gathers all 4 tableau piles back to Stock and redeals 1 card to each).

---

## 3. Eatscript Implementation Mapping

Defined in [games/sir_tommy.eats](../../../games/sir_tommy.eats): `altp_deal`, `altp_eval`, `altp_pick`, `altp_drop`, `altp_stock`, `st_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 379` replay-verified via `solcli`).

---

## 5. References

- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
