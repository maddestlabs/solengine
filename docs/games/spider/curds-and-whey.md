---
id: "curds_and_whey"
name: "Curds and Whey"
aka: []
family: "Spider"
ancestor: null
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/spider.eats"
video: null
---

# Curds and Whey

> **One-line summary:** David Parlett's open Spider-family puzzle: pack down in suit ('whey') or group equal ranks ('curds') to form four K→A runs.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `curds_and_whey` |
| **Family** | Spider |
| **Decks** | 1 |
| **Eatscript Source** | [games/spider.eats](../../../games/spider.eats) |

## Formal Rules

<GameLayoutDiagram />
Invented by David Parlett `[Parlett1979]`, `[ParlettSite]`. All 52 cards are dealt face-up into 13 columns of 4 (`4..16`). Build down by suit or stack equal-rank cards; valid chains move together and any card fills an empty column. Completed `K → A` same-suit runs automatically clear to `0..3`.

## Solver Considerations
- **Seed Status:** `verified` (verified via `solcli`).

## References
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[ParlettSite]` — See [REFERENCES.md](../REFERENCES.md).
