---
id: "fourteens"
name: "Fourteens"
aka: ["Fourteen Out", "Take Fourteen"]
family: "Simple Addition"
ancestor: "thirteens"
decks: 1
info_type: "open"
mechanic: "pairing"
status: "documented"
eatscript: "../../../games/simple_addition.eats"
video: null
---

# Fourteens

> **One-line summary:** Pure-skill open addition puzzle — all 52 cards dealt face-up across 12 columns; clear exposed top-card pairs summing to 14 (`K+A` .. `7+7`).

| Field | Value |
| :--- | :--- |
| **Game ID** | `fourteens` |
| **Family** | [Simple Addition Family](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open (all 52 cards visible at deal) |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/simple_addition.eats](../../../games/simple_addition.eats#L380-L419) |
| **Play Online** | [Play Fourteens](https://solitaireengine.org/?game=fourteens) |

---

## 1. History & Lineage

- **Origin:** Classic open-information addition patience documented in `[Cadogan1870]`, `[MoreheadMottSmith1949]`, and `[Parlett1979]`. Because every rank `1..13` has an exact partner summing to `14` (`K+A`, `Q+2`, `J+3`, `10+4`, `9+5`, `8+6`, `7+7`), no singletons or trios are needed.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deal:** All 52 cards dealt face-up into **12 columns** (4 columns of 5 cards + 8 columns of 4 cards).
- **Pairing:** Clear any two exposed column top cards whose ranks sum to **14**.
- **Victory:** Clear all 52 cards.

---

## 3. Solver Considerations

- With perfect information and 12 columns, Fourteens is a rewarding tactical puzzle (~75–85% solvable under strong lookahead `[WolterSolitaire]`, `[GoodsolPGS]`).

---

## 4. References
- `[Cadogan1870]`, `[MoreheadMottSmith1949]`, `[Parlett1979]`, `[WolterSolitaire]`, `[GoodsolPGS]`.
