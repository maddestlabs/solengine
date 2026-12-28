---
id: "pharaohs"
name: "Pharaohs"
aka: []
family: "Pyramid"
ancestor: "pyramid"
decks: 1
info_type: "half_open"
mechanic: "pairing"
status: "implemented"
eatscript: "../../../games/pyramid.eats"
---

# Pharaohs

> **One-line summary:** Three-pyramid Sum-to-13 classic clearing three 4-row (10-card) pyramids with uncovered pairs totaling 13 or solo Kings across 3 Stock passes.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `pharaohs` |
| **Family** | [Pyramid](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/pyramid.eats](../../../games/pyramid.eats) |
| **Play Online** | [Play Pharaohs](https://solitaireengine.org/?game=pharaohs) |

---

## 1. History & Lineage

- **Inventor:** Bryan Stout `[GoodsolPGS]`.
- **Lineage:** Three-peak variant of [Pyramid](./pyramid.md), documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 1 standard 52-card deck (52 cards).
- **Three Pyramids:** 30 face-up cards arranged as three 4-row overlapping pyramids (10 cards each).
- **Stock & Waste:** Remaining 22 cards in Stock; Draw 1 to Waste with **2 redeals** (3 passes total).

### Play Mechanics
- **Sum-to-13 Removal:** Pair any two uncovered cards (from the pyramids, Waste, or Stock) whose ranks total **13** (`A+Q`, `2+J`, `3+10`, `4+9`, `5+8`, `6+7`), or discard any uncovered **King** singly.

### Win & Loss Conditions
- **Victory:** All 30 cards across the three pyramids are cleared.
- **Loss / Deadlock:** All 3 Stock passes are exhausted with no legal pairs or Kings remaining.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..1` | Stock & Waste | 22 cards; Draw 1, 2 redeals |
| `2` | Discard | Cleared pairs and solo Kings |
| `3..32` | Three Pyramids | Three 10-card 4-row pyramids |

### Callbacks & Shared Helpers
- `phr_uncovered`, `phr_remaining`, `phr_eval`, `phr_pick`, `phr_drop`, `phr_can_target`, `phr_on_target`, `phr_click`, `phr_status` in [games/pyramid.eats](../../../games/pyramid.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (30 open pyramid cards + 22 Stock cards).
- **Search Profile:** Shallower 4-row pyramids expose more cards per removal than standard 7-row Pyramid, yielding fast solves.

---

## 5. References

- `[PySolFC]` — *Pharaohs* rules (`pysolfc.sourceforge.io/doc/rules/pharaohs.html`).
- `[WolterSolitaire]` — Politaire *Pharaohs* listing (`politaire.com/help/pharaohs`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).
