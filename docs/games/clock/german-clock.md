---
id: "german_clock"
name: "German Clock"
aka: ["Die Uhr"]
family: "Clock"
ancestor: null
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/clock.eats"
video: null
---

# German Clock

> **One-line summary:** Strategic stock-and-waste clock builder (*Die Uhr*) where 13 foundations each stack 4 cards upward in alternating colors.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `german_clock` |
| **Family** | [Clock](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Eatscript Source** | [games/clock.eats](../../../games/clock.eats) |
| **Play Online** | [Play German Clock](https://solitaireengine.org/?game=german_clock) |

## 1. Formal Rules

<GameLayoutDiagram />
Popularized in German patience literature as *Die Uhr* (and often called *The Clock*), **German Clock** places 12 empty foundation slots around a clock face (`A=1..Q=12`) plus a 13th central slot for Kings. Draw cards one at a time from Stock (`14`) to Waste (`13`) with 2 redeals:

- Each empty foundation accepts any card of its matching base rank (establishing its starting color).
- Each non-empty foundation builds **up in alternating colors** (wrapping K → A) to a maximum height of **4 cards** (total $13 \times 4 = 52$).
- Because every rank appears in four overlapping 4-card windows, choosing which color begins each foundation is the core strategic decision.

## 2. Solver Considerations

- **Seed Status:** `verified` (seed `29` verified via `solcli`).

## 3. References

- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
