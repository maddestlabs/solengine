---
id: "jacks_in_the_box"
name: "Jacks in the Box"
aka: []
family: "Forty Thieves"
ancestor: "forty_thieves"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/forty_thieves.eats"
video: null
---

# Jacks in the Box

> **One-line summary:** Two-deck Jack-anchored patience — all 8 Jacks pre-dealt to Foundations building up in suit (wrapping K → A to 10), with 6 single-card columns, 4 Free Cells, Draw 1, and 0 redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `jacks_in_the_box` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; solver seed queued)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Jacks in the Box](https://solitaireengine.org/?game=jacks_in_the_box) |

---

## 1. History & Lineage

*Jacks in the Box* anchors all eight foundations on Jacks with wrapping progression (`J → Q → K → A → 2..10`) and provides four single-card Free Cells `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Foundations (`2..9`):** All 8 Jacks pre-placed; build up in suit wrapping K → A to finish on 10.
- **Tableau (`10..15`):** 6 single-card columns; build down in suit (wrapping, single cards); any card fills empty spaces.
- **Free Cells (`16..19`):** 4 single-card temporary holding cells.
- **Stock (`0`) & Waste (`1`):** 90 cards; Draw 1 to Waste, 0 redeals.

---

## 3. Eatscript Implementation Mapping

Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats): `jitb_deal`, `jitb_eval`, `jitb_pick`, `jitb_drop`, `ft_on_stock`, `ft_status`.

---

## 4. Solver Considerations

- **Seed Status:** `placeholder` — Native generic solver with dominant foundation moves scanned 250 seeds (35.0s) with 0 wins; 2-deck 6-column same-suit single-card 90-stock 0-redeal with 4 Free Cells has a very low natural win rate. Queued for deeper seed scan.

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
