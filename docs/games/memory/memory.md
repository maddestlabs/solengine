---
id: "memory"
name: "Memory (Concentration)"
aka: ["Concentration", "Pelmanism", "Shinkei-Suijaku", "Match Match"]
family: "Memory"
ancestor: null
decks: 1
info_type: "hidden"
mechanic: "matching"
status: "documented"
eatscript: "../../../games/memory.eats"
video: null
---

# Memory (Concentration)

> **One-line summary:** The timeless closed-information card-matching classic — available in 4×4 quick sprints, 8×3 landscape boards, full 52-card 13×4 marathons, and SolEngine's seeded geometric & layered layouts.

| Field | Value |
| :--- | :--- |
| **Game IDs** | `memory` · `memory_4x4` · `memory_13x4` · `memory_figure8` · `clockwork_memory` |
| **Family** | [Memory Family](./README.md) |
| **Decks** | 1 (16, 24, or 52 cards depending on variant) |
| **Information Model** | Closed (all cards begin face-down) |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/memory.eats](../../../games/memory.eats#L339-L478) |
| **Play Online** | [8×3](https://solitaireengine.org/?game=memory) · [4×4](https://solitaireengine.org/?game=memory_4x4) · [13×4](https://solitaireengine.org/?game=memory_13x4) · [Infinite](https://solitaireengine.org/?game=memory_infinite) |

---

## 1. History & Lineage

- **Global Parlor Classic:** Known as **Concentration** in North America, **Pelmanism** in Britain (after the Pelman Institute's memory-training courses), and **Shinkei-Suijaku** ("nervous breakdown") in Japan `[Parlett1979]`.
- **SolEngine Geometric & Layered Extensions:** Alongside the three classic grids (`4×4`, `8×3`, `13×4`), SolEngine generalizes Memory into parametric **Figure-8**, **Clockwork Dial**, **Memory Infinite** (seeded procedural shapes), and **Buried Memory** (3-tier occluded Mahjong-style stacks dealt in reverse so every board is 100% deadlock-free).

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Setup:** All cards are dealt **face-down** in the variant's layout, guaranteed to contain exact equal-rank pairs.
- **Turn Loop:** Click any two face-down cards to flip them face-up:
  - **Match (same rank):** Both cards clear to the Discard pile (`+score`).
  - **Mismatch:** After a brief reveal window, both cards flip back face-down.
- **Victory:** Clear all pairs in as few turns as possible (every deal is 100% solvable).

---

## 3. References
- `[Parlett1979]`, `[PySolFC]`.
