---
id: "flower_garden"
name: "Flower Garden"
aka: ["The Bouquet", "Le Parterre", "The Garden"]
family: "Flower Garden"
ancestor: null
decks: 1
info_type: "open"
mechanic: "building"
status: "documented"
eatscript: "../../../games/flower_garden.eats"
video: null
---

# Flower Garden

> **One-line summary:** The beloved Victorian open patience — 6 "Flower Beds" of 6 cards paired with a 16-card open "Bouquet" where every single reserve card is playable at any time.

| Field | Value |
| :--- | :--- |
| **Game ID** | `flower_garden` |
| **Family** | Flower Garden |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open (all 52 cards visible at deal) |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/flower_garden.eats](../../../games/flower_garden.eats#L13-L168) |
| **Play Online** | [Play Flower Garden](https://solitaireengine.org/?game=flower_garden) |

---

## 1. History & Lineage

- **Victorian Origin:** One of the signature open patiences of Lady Adelaide Cadogan `[Cadogan1870]` (under *Le Parterre* / *Flower Garden*), `[MoreheadMottSmith1949]`, and `[Parlett1979]`. Its massive 16-card hand-like **Bouquet** makes it feel like a cross between a trick-taking hand and FreeCell.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deal:** 36 cards face-up into **6 Flower Beds** of 6 cards each; remaining **16 cards** face-up in the **Bouquet** reserve.
- **Foundations (4 piles):** Build **up in suit** from Ace to King.
- **Flower Beds (6 columns):** Build **down by rank regardless of suit** (single top card only). Any single card (from a Flower Bed or the Bouquet) may fill an empty Flower Bed.
- **The Bouquet (16 cards):** Every card in the Bouquet is individually playable onto Foundations or Flower Beds at any time; cards may **never** be returned to the Bouquet.
- **Victory:** All 52 cards reach the 4 Foundations.

---

## 3. Eatscript Implementation Mapping

Defined in [games/flower_garden.eats](../../../games/flower_garden.eats#L13-L168):
- **Zone Map:** `0..15` Bouquet (16 single-card reserve slots), `16..19` Foundations, `20..25` 6 Flower Beds (`[6×6]`), custom `fg_layout(bw, bh)` positioning the Bouquet cleanly along the lower felt edge.

---

## 4. Solver Considerations

- **Solvability:** Very high (~80–90% under strong search `[WolterSolitaire]`, `[GoodsolPGS]`), with a crucial discipline: **keep cards in the Bouquet** until they are genuinely needed (reflected in `fg_eval()` awarding `+22` per retained Bouquet card).

---

## 5. References
- `[Cadogan1870]`, `[MoreheadMottSmith1949]`, `[Parlett1979]`, `[WolterSolitaire]`, `[GoodsolPGS]`, `[PySolFC]`.
