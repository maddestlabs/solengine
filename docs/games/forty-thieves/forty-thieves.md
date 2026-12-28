---
id: "forty_thieves"
name: "Forty Thieves"
aka: ["Napoleon at St. Helena", "Big Forty", "Le Cadran", "Roosevelt at San Juan"]
family: "Forty Thieves"
ancestor: null
decks: 2
info_type: "half_open"
mechanic: "building"
status: "documented"
eatscript: "../../../games/forty_thieves.eats"
video: null
---

# Forty Thieves

> **One-line summary:** The classic 19th-century two-deck master challenge — 10 columns of 4 face-up cards, strict same-suit single-card building, 8 Foundations, and zero redeals.

| Field | Value |
| :--- | :--- |
| **Game ID** | `forty_thieves` |
| **Family** | [Forty Thieves Family](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open (40 face-up tableau cards + 64 face-down stock cards) |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats#L82-L124) |
| **Play Online** | [Play Forty Thieves](https://solitaireengine.org/?game=forty_thieves) |

---

## 1. History & Lineage

- **19th-Century Print Classic:** Appears across the earliest English and American patience anthologies, including Lady Adelaide Cadogan `[Cadogan1870]` (under the French/British title *Napoleon at St. Helena*) and William Brisbane Dick `[Dick1883]` as *Forty Thieves* `[Parlett1979]`, `[MoreheadMottSmith1949]`.
- **The Name:** "Forty Thieves" refers directly to the **40 cards** dealt onto the tableau (`10 columns × 4 cards`), evoking *Ali Baba and the Forty Thieves* `[Parlett1979]`.

> [!NOTE]
> **Unverified / Folklore Claims:** Despite its British nickname *Napoleon at St. Helena*, there is no primary historical evidence that Napoleon Bonaparte ever played Forty Thieves during his exile `[Parlett1979]`, `[KellerSolLab]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks shuffled together (104 cards).
- **Tableau (10 columns):** 4 face-up cards dealt to each column (40 cards total).
- **Foundations (8 piles):** Start empty.
- **Stock:** Remaining 64 cards face-down.

### Play Mechanics
- **Foundations:** Build **up in suit** from Ace (`1`) to King (`13`).
- **Tableau:** Build **down in the same suit** (e.g., `8♣` on `9♣`).
  - **Single-card movement only:** Only the top card of a tableau column or Waste pile may be picked up and moved.
  - **Empty Columns:** Any single exposed card may fill an empty tableau column.
- **Stock / Waste:** Click Stock to turn **1 card** face-up onto the Waste. **0 redeals** (single pass through the 64-card stock).

### Win & Loss Conditions
- **Victory:** All 104 cards reach the 8 Foundations.
- **Loss / Deadlock:** Stock is exhausted and no legal moves remain.

---

## 3. Eatscript Implementation Mapping

Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats#L9-L124).

### Zone Map
| Zone Index | Role | Count | Initial State |
| :---: | :--- | :---: | :--- |
| `0` | Stock | 1 | 64 face-down cards |
| `1` | Waste | 1 | Empty |
| `2..9` | Foundations | 8 | Empty |
| `10..19` | Tableau Columns | 10 | 4 face-up cards each (40 total) |

### Callbacks
- `ft_eval()` — scores Foundations (`+200`), empty columns (`+50`), in-suit descending pairs (`+35`), and penalizes Waste pile buildup (`-5`).
- `ft_can_pick`, `ft_can_drop`, `ft_on_stock`, `ft_status`.

---

## 4. Solver Considerations

- **Difficulty & Solvability:** Forty Thieves is famously brutal — expert human win rates hover around **~10%**, while strong solvers achieve ~45–55% under thoughtful (omniscient) play `[BlakeGent2019]`, `[WolterSolitaire]`.
- **Strategic Core:** Creating **2 or more empty tableau columns** transforms single-card movement into effective multi-card supermoves (just like FreeCell's empty columns), letting you shift whole same-suit runs onto higher bases.

---

## 5. References
- `[Cadogan1870]`, `[Dick1883]`, `[MoreheadMottSmith1949]`, `[Parlett1979]`, `[KellerSolLab]`, `[BlakeGent2019]`, `[WolterSolitaire]`.
