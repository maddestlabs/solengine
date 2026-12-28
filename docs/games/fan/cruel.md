---
id: "cruel"
name: "Cruel"
aka: ["Perseverance (Related)"]
family: "Fan"
ancestor: "la_belle_lucie"
decks: 1
info_type: "open"
mechanic: "building"
status: "documented"
eatscript: "../../../games/fan.eats"
video: null
---

# Cruel

> **One-line summary:** The classic Victorian mathematical puzzle — 4 pre-placed Aces, 12 piles of 4, strict same-suit building, and unlimited **unshuffled** redeals in packets of four.

| Field | Value |
| :--- | :--- |
| **Game ID** | `cruel` |
| **Family** | [Fan Family](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open (all 52 cards visible at deal) |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/fan.eats](../../../games/fan.eats#L289-L334) |
| **Play Online** | [Play Cruel](https://solitaireengine.org/?game=cruel) |

---

## 1. History & Lineage

- **19th-Century Origin:** A celebrated classic from `[Cadogan1870]`, `[Dick1883]`, `[MoreheadMottSmith1949]`, and `[Parlett1979]`. Its ingenious twist — **re-dealing without shuffling** — means every move you make (or choose *not* to make) shifts the modulo-4 alignment of every card behind it on the next redeal!

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Foundations (4 piles):** All **4 Aces** are pre-placed on the Foundations at the start of the deal.
- **Tableau (12 piles):** Remaining 48 cards dealt face-up into **12 piles of 4 cards**.

### Play Mechanics
- **Foundations:** Build **up in suit** from Ace to King.
- **Tableau:** Build **down in the same suit** (single top card only). Empty piles **cannot be filled** until the next redeal.
- **Unshuffled Redeals (Unlimited):** At any time, gather the 12 tableau piles in order (pile 12 back to pile 1) **without shuffling** and re-deal them into fresh packets of 4. Because shifting 1 card changes the parity of every subsequent packet, a seemingly deadlocked board can be unlocked by making just 1 strategic move before redealing.

### Win & Loss Conditions
- **Victory:** All 52 cards reach the 4 Foundations.
- **Loss / Deadlock:** No legal move can alter the card order across redeals.

---

## 3. Eatscript Implementation Mapping

Defined in [games/fan.eats](../../../games/fan.eats#L289-L334) with `tableaus: 12`, `foundations: 4`, `max_redeals: -1`.

---

## 4. Solver Considerations

- **Solvability:** Roughly **~85–90%** of Cruel deals are solvable under exact search (`[BlakeGent2019]`, `[WolterSolitaire]`), though human win rates are much lower (~25–35%) because seeing 2–3 unshuffled redeals ahead requires genuine modulo-4 planning.

---

## 5. References
- `[Cadogan1870]`, `[Dick1883]`, `[MoreheadMottSmith1949]`, `[Parlett1979]`, `[BlakeGent2019]`, `[WolterSolitaire]`.
