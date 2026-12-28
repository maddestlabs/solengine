---
id: "accordion_32"
name: "Accordion (32-Card)"
aka: ["Piquet Accordion", "Mini Accordion"]
family: "Accordion"
ancestor: "accordion"
decks: 1
info_type: "open"
mechanic: "clearing"
status: "documented"
eatscript: "../../../games/accordion.eats"
video: null
---

# Accordion (32-Card)

> **One-line summary:** Brisk 32-card Piquet-deck Accordion (`7` through `Ace`) — faster, tighter, and far more approachable than the 52-card marathon.

| Field | Value |
| :--- | :--- |
| **Game ID** | `accordion_32` |
| **Family** | [Accordion Family](./README.md) |
| **Decks** | 1 (32-card Piquet deck: 7–A) |
| **Information Model** | Open (all 32 cards visible) |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/accordion.eats](../../../games/accordion.eats#L401-L440) |
| **Play Online** | [Play Accordion (32-Card)](https://solitaireengine.org/?game=accordion_32) |

---

## 1. History & Lineage

- **European Piquet Heritage:** Stripping 2s–6s produces the traditional 32-card European Piquet/Skat deck `[Parlett1979]`, giving [Accordion](accordion.md) a higher rank-collision density and a snappy 2-minute session length.

---

## 2. Formal Rules

<GameLayoutDiagram />
- Identical to [Accordion](accordion.md) with 32 cards (`7, 8, 9, 10, J, Q, K, A` in all 4 suits): fold any pile **1 or 3 spaces left** onto a pile sharing its **suit or rank**.
- **Victory:** Compress all 32 cards into **1 single pile**.

---

## 3. References
- `[Parlett1979]`, `[GoodsolPGS]`, `[PySolFC]`.
