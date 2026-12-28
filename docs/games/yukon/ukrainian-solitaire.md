---
id: "ukrainian_solitaire"
name: "Ukrainian Solitaire"
aka: ["Russian Spider"]
family: "Yukon"
ancestor: "russian_solitaire"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/yukon.eats"
video: null
---

# Ukrainian Solitaire

> **One-line summary:** Also known as Russian Spider — combines Russian Solitaire's same-suit Yukon deal and free-stack movement with Spider's completed King-to-Ace run collection.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `ukrainian_solitaire` |
| **Family** | [Yukon](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open *(21 face-down, 31 face-up)* |
| **Status** | `implemented` |
| **Seed Status** | `verified` *(seed `7`)* |
| **Eatscript Source** | [games/yukon.eats](../../../games/yukon.eats) |
| **Play Online** | [Play Ukrainian Solitaire](https://solitaireengine.org/?game=ukrainian_solitaire) |

---

## 1. History & Lineage

- **Nomenclature & Reference Coverage:** Documented as *Ukrainian Solitaire* in `[GoodsolPGS]` and `[WolterSolitaire]` (Politaire), and as *Russian Spider* (noting the alias *Ukrainian Solitaire*) in `[PySolFC]`.
- **Lineage:** Fuses [Russian Solitaire](./russian-solitaire.md) with [Spider](../spider/README.md)'s completed-run foundations, and directly inspires [Kiev](./kiev.md).

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **Tableau (7 columns):** Standard Yukon deal `[1, 6, 7, 8, 9, 10, 11]` (`0..6` face-down cards beneath face-up cards; 21 face-down, 31 face-up) `[PySolFC]`.
- **Foundations (4 piles):** Start empty; receive completed 13-card K→A same-suit runs.

### Play Mechanics
- **Tableau:** Build down in the **same suit**. Any face-up card may be moved together with all cards stacked above it regardless of sequence `[PySolFC]`.
- **Empty Columns:** Only a **King** (or a group headed by a King) may fill an empty space `[PySolFC]`.
- **Completed-Run Foundations:** Whenever a complete 13-card same-suit sequence from King down to Ace sits at the top of a tableau column, it automatically collects to a Foundation `[PySolFC]`.

### Win & Loss Conditions
- **Victory:** All 4 suits (52 cards) collected as completed K→A runs.
- **Loss / Deadlock:** No productive legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..3` | Foundations | Receive completed K→A same-suit runs |
| `4..10` | Tableau | 7 Yukon columns (`[1,6,7,8,9,10,11]`), same-suit down, free-stack, Kings only to empty |

### Callbacks & Shared Helpers
- `on_deal`: `ukr_deal` — sets `0..6` face-down cards per column.
- `eval_heuristic`: `ukr_eval` — rewards collected runs, empty columns, and in-suit descending links.
- `can_pick` / `can_drop`: `ukr_pick` / `ukr_drop` — arbitrary face-up stacks, same-suit down, Kings only to empty.
- `on_turn_end`: `ukr_te` — flips exposed face-down cards and runs `ukr_collect()`.
- `get_status`: `ukr_status` — victory at 52 foundation cards.

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (21 hidden tableau cards).
- **Search Profile:** Native `CompletedRun` + `AnyFaceUp` solver handles K→A collection cleanly.

---

## 5. References

- `[PySolFC]` — PySolFC Rules for *Russian Spider / Ukrainian Solitaire* (`russianspider.html`).
- `[WolterSolitaire]` — Politaire Rules for *Ukrainian* (`politaire.com/help/ukrainian`).
- `[GoodsolPGS]` — Pretty Good Solitaire Rules for *Ukrainian Solitaire* (`goodsol.com/games/ukrainiansolitaire.html`).
