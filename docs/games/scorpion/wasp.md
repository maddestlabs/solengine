---
id: "wasp"
name: "Wasp"
aka: ["Wasp Solitaire"]
family: "Scorpion"
ancestor: "scorpion"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "documented"
eatscript: "../../../games/scorpion.eats"
video: null
---

# Wasp

> **One-line summary:** The forgiving cousin of Scorpion — identical deal and free-stack same-suit building, but **any face-up card** may fill an empty column.

| Field | Value |
| :--- | :--- |
| **Game ID** | `wasp` |
| **Family** | [Scorpion Family](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open (12 face-down tableau cards + 3-card Stock tail) |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/scorpion.eats](../../../games/scorpion.eats#L120-L125) · [L172-L215](../../../games/scorpion.eats#L172-L215) |
| **Play Online** | [Play Wasp](https://solitaireengine.org/?game=wasp) |

---

## 1. History & Lineage

- **Origin:** Modern relaxation of [Scorpion](scorpion.md) popularized across digital solitaire collections (`[GoodsolPGS]`, `[PySolFC]`, `[BVSSolitaire]`) to dramatically improve win rates while preserving Scorpion's tactile free-stack puzzles.

---

## 2. Formal Rules

<GameLayoutDiagram />
- Identical to [Scorpion](scorpion.md) in every detail **except empty tableau columns**: **any face-up card** (and any stack riding on top of it) may move into an empty column (`king_only_empty = False`).
- **Victory:** Assemble all 4 K→A same-suit runs onto Foundations.

---

## 3. Eatscript Implementation Mapping

Defined in [games/scorpion.eats](../../../games/scorpion.eats#L120-L215), sharing the exact same zone map and callbacks as Scorpion with `wasp_drop` passing `king_only_empty = False`.

---

## 4. Solver Considerations

- Lifting the King-only restriction transforms empty columns into powerful temporary sorting lanes — lifting win rates from Scorpion's ~5–10% up to **~45–60%** for skilled players `[GoodsolPGS]`, `[WolterSolitaire]`.

---

## 5. References
- `[Parlett1979]`, `[WolterSolitaire]`, `[GoodsolPGS]`, `[PySolFC]`, `[BVSSolitaire]`.
