---
id: "pyramid_dozen"
name: "Pyramid Dozen"
aka: []
family: "Pyramid"
ancestor: "giza"
decks: 1
info_type: "open"
mechanic: "pairing"
status: "implemented"
eatscript: "../../../games/pyramid.eats"
---

# Pyramid Dozen

> **One-line summary:** Open Giza cousin pairing uncovered cards totaling 12 (A+J through 6+6) plus Queen+King pairs to clear a 7-row 28-card Pyramid with no Stock.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `pyramid_dozen` |
| **Family** | [Pyramid](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open |
| **Status** | `implemented` |
| **Seed Status** | `placeholder` |
| **Eatscript Source** | [games/pyramid.eats](../../../games/pyramid.eats) |
| **Play Online** | [Play Pyramid Dozen](https://solitaireengine.org/?game=pyramid_dozen) |

---

## 1. History & Lineage

- **Lineage:** Sum-to-12 variant of [Giza](./giza.md), documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 1 standard 52-card deck (52 cards).
- **Pyramid:** 28 open cards in 7 overlapping rows (`1..7`).
- **Open Reserve:** Remaining 24 cards dealt face-up into 8 open columns of 3 cards each (no Stock).

### Play Mechanics
- **Valid Pairs:** Remove any two uncovered cards whose ranks sum to **12** (`A+J`, `2+10`, `3+9`, `4+8`, `5+7`, `6+6`) or a **Queen + King** pair (`Q+K`).
- **No Solo Kings:** Kings must pair with Queens rather than discarding alone.

### Win & Loss Conditions
- **Victory:** All 28 cards in the Pyramid are cleared.
- **Loss / Deadlock:** No legal pairs remain while Pyramid cards still stand.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `2` | Discard | Cleared sum-to-12 and Q+K pairs |
| `3..30` | Pyramid | 28 cards in 7 overlapping rows |
| `31..38` | Open Reserve | 8 open columns × 3 cards |

### Callbacks & Shared Helpers
- `p12_pair`, `p12_can_target`, `p12_on_target`, `p12_drop` paired with `giza_*` and `pyr_status` in [games/pyramid.eats](../../../games/pyramid.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Fully open (52 visible cards).
- **Search Profile:** Pure open-information pairing puzzle; short search depth (at most 26 pairs).

---

## 5. References

- `[PySolFC]` — *Pyramid Dozen* rules (`pysolfc.sourceforge.io/doc/rules/pyramiddozen.html`).
- `[WolterSolitaire]` — Politaire *Pyramid Dozen* listing (`politaire.com/help/pyramiddozen`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).
