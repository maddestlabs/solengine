---
id: "accordion"
name: "Accordion"
aka: ["Idle Year", "Methuselah", "Tower of Babel"]
family: "Accordion"
ancestor: null
decks: 1
info_type: "open"
mechanic: "clearing"
status: "documented"
eatscript: "../../../games/accordion.eats"
video: null
---

# Accordion

> **One-line summary:** The legendary high-difficulty linear compression puzzle — fold any pile 1 or 3 spaces to the left onto a matching suit or rank until all 52 cards collapse into one single stack.

| Field | Value |
| :--- | :--- |
| **Game ID** | `accordion` |
| **Family** | [Accordion Family](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open (all 52 cards laid out in sequence) |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/accordion.eats](../../../games/accordion.eats#L442-L481) |
| **Play Online** | [Play Accordion](https://solitaireengine.org/?game=accordion) |

---

## 1. History & Lineage

- **19th-Century Origin:** Appears in `[Dick1883]`, `[MoreheadMottSmith1949]`, and `[Parlett1979]`, earning nicknames like *Idle Year* and *Methuselah* because winning a full 52-card game by hand was famously rare.
- **Lineage:** Parent of the brisk 32-card Piquet variant [Accordion (32-Card)](accordion-32.md) and closely related to sandwich-compression games like [Betrothal](betrothal.md).

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deal:** All 52 cards dealt face-up into a continuous linear sequence of 52 piles.
- **Compression:** Move any pile (as a complete stack) onto the pile **immediately to its left (`-1`)** OR **three spaces to its left (`-3`)** if their top cards share the **same suit or same rank**. Empty gaps close automatically from the right like an accordion bellows.
- **Victory:** Compress all 52 cards into **1 single pile**.

---

## 3. Solver Considerations

- Full 52-card open Accordion is a deep lookahead puzzle: naive greedy play wins under 2%, whereas strong lookahead solvers win roughly **~25–35%** of deals `[WolterSolitaire]`, `[GoodsolPGS]`. Work from the **right end** where possible so you preserve 3-step jumps further left.

---

## 4. References
- `[Dick1883]`, `[MoreheadMottSmith1949]`, `[Parlett1979]`, `[WolterSolitaire]`, `[GoodsolPGS]`.
