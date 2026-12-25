---
id: "betrothal"
name: "Betrothal"
aka: ["Royal Marriage", "Queen's Wedding", "Matrimony"]
family: "Accordion"
ancestor: "accordion"
decks: 1
info_type: "half_open"
mechanic: "clearing"
status: "documented"
eatscript: "../../../games/accordion.eats"
video: null
---

# Betrothal

> **One-line summary:** The charming Victorian narrative patience — deal cards between the Queen and King of Hearts, discarding 1 or 2 cards sandwiched between matching suit or rank until the Royal Couple finally sit side by side.

| Field | Value |
| :--- | :--- |
| **Game ID** | `betrothal` |
| **Family** | [Accordion Family](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open (dealt progressively from Stock) |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/accordion.eats](../../../games/accordion.eats#L356-L399) |
| **Play Online** | [Play Betrothal](https://solitaireengine.org/?game=betrothal) |

---

## 1. History & Lineage

- **Victorian Favorite:** Classic parlor patience documented in `[Cadogan1870]`, `[Dick1883]`, `[MoreheadMottSmith1949]`, and `[Parlett1979]` under *Royal Marriage* and *Betrothal*. The Queen of Hearts begins the row, the King of Hearts waits at the very bottom of the Stock, and the player's goal is to clear every single "chaperone" card standing between them.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- <ZoneRef z="53">Stock (Z53)</ZoneRef>: Holds the undealt deck with the **King of Hearts (`K♥`)** placed at the very bottom; click to deal onto the right end of the ribbon.
- <ZoneRef z="0">Discarded (Z0)</ZoneRef>: Collects all sandwiched cards cleared from the row.
- <ZoneRef zones="1-7">Card Ribbon (Z1+)</ZoneRef>: Starts with the **Queen of Hearts (`Q♥`)** at position 1 and grows rightward as cards are dealt.

### Play Mechanics
- **Sandwich Clearing:** Whenever **1 or 2 cards** are sandwiched immediately between two cards of the **same suit or same rank**, click to discard the sandwiched card(s) and close the gap. Never discard `Q♥` or `K♥`.
- **Victory:** The entire deck has been dealt and **only `Q♥` and `K♥` remain**, side by side.

---

## 3. References
- `[Cadogan1870]`, `[Dick1883]`, `[MoreheadMottSmith1949]`, `[Parlett1979]`, `[GoodsolPGS]`.
