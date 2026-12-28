---
id: "hit_or_miss"
name: "Hit or Miss"
aka: ["The Talkative", "Roll Call", "Treize"]
family: "Hit or Miss"
ancestor: null
decks: 1
info_type: "hidden"
mechanic: "clearing"
status: "implemented"
eatscript: "../../../games/hit_or_miss.eats"
video: null
---

# Hit or Miss

> **One-line summary:** Pure-luck spoken-count patience: discard cards matching the repeating A–K count until all 52 clear or a full pass yields zero hits.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `hit_or_miss` |
| **Family** | [Hit or Miss](./README.md) |
| **Decks** | 1 (52 cards) |
| **Eatscript Source** | [games/hit_or_miss.eats](../../../games/hit_or_miss.eats) |

## Formal Rules

<GameLayoutDiagram />
First published by Professor Hoffmann in 1892 as *The Talkative* and popularized by Harris B. Dick in 1898 `[Dick1898]`, `[Parlett1979]`. Click Stock (`2`) to turn 1 card while reciting `A, 2, 3, ..., K` repeatedly. Any card matching the spoken rank is discarded (`0`); misses go to Waste (`1`). When Stock is exhausted, recycle Waste face-down without shuffling as long as at least one hit occurred during that pass. Win by discarding all 52 cards; lose on a zero-hit pass.

## Solver Considerations
- **Seed Status:** `not_applicable` (pure-luck, zero-branching game; `supports_solver: false`).

## References
- `[Dick1898]` — See [REFERENCES.md](../REFERENCES.md).
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
