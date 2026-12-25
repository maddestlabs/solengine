# FreeCell Family

The **FreeCell family** is the premier **open-information, pure-skill** solitaire lineage: all 52 cards are dealt face-up from the start, and temporary single-card holding spaces (**FreeCells**) replace the traditional stock and waste piles `[Gardner1968]`, `[KellerFreeCell]`, `[Parlett1979]`.

- **Eatscript Source:** [games/freecell.eats](../../../games/freecell.eats)
- **Parent Index:** [Game Library](../README.md)

---

## Family Lineage

```mermaid
flowchart LR
    Bakers["Baker's Game (Gardner 1968)"]
    Bakers --> FreeCell["FreeCell (Alfille 1978, PLATO)"]
    Bakers --> EightOff["Eight Off (8 Cells, 4 Pre-Filled)"]
    Bakers --> Seahaven["Seahaven Towers (Cabral 1988, 10 Cols)"]
    Bakers --> ForeCell["ForeCell (4 Pre-Filled Cells, Kings Empty)"]
    FreeCell --> KingCell["KingCell (Any Suit Down, Kings Empty)"]
    FreeCell --> ChallengeFC["Challenge & Super Challenge FreeCell"]
    FreeCell --> DoubleFC["Double FreeCell (2 Decks, 6 Cells)"]
    Bakers --> Bastion["Bastion (Fortress + 2 Cells)"]
    Bakers --> Penguin["Penguin (Parlett 1979)"]
    Penguin --> Tuxedo["Tuxedo (Ace-Based, 7 Cells)"]
    FreeCell --> Bath["Bath (10 Stair Cols, 2 Cells)"]
    FreeCell --> SevenByFive["Seven by Five (7 Cols, 5 Cells)"]
    FreeCell --> SevenByFour["Seven by Four (7 Cols, 4 Cells)"]
    FreeCell --> Antares["Antares (FreeCell + Scorpion Hybrid)"]
```

---

## Variant Comparison

| Variant | ID | FreeCells (Pre-Filled) | Tableau Columns | Build Rule | Empty Column | Solvability `[BlakeGent2019]` | Status | Doc | Play |
| :--- | :--- | :---: | :---: | :--- | :--- | :---: | :---: | :--- | :---: |
| **Baker's Game** | `bakers_game` | 4 (0) | 8 (`7×4, 6×4`) | Same suit | Any card | ~75.05% | `documented` · `implemented` | [bakers-game.md](bakers-game.md) | [Play](https://solitaireengine.org/?game=bakers_game) |
| **FreeCell** | `freecell` | 4 (0) | 8 (`7×4, 6×4`) | Alternating color | Any card | ~99.999% | `documented` · `implemented` | [freecell.md](freecell.md) | [Play](https://solitaireengine.org/?game=freecell) |
| **Eight Off** | `eight_off` | 8 (4) | 8 (`6×8`) | Same suit | Kings only | ~99.88% | `documented` · `implemented` | [eight-off.md](eight-off.md) | [Play](https://solitaireengine.org/?game=eight_off) |
| **Seahaven Towers** | `seahaven_towers` | 4 (2) | 10 (`5×10`) | Same suit | Kings only | ~89.33% | `documented` · `implemented` | [seahaven-towers.md](seahaven-towers.md) | [Play](https://solitaireengine.org/?game=seahaven_towers) |
| **Penguin** | `penguin` | 7 (0) | 7 (`7×7`) | Same suit (wrap) | Rank below Beak | ~95%+ | `documented` · `implemented` | [penguin.md](penguin.md) | [Play](https://solitaireengine.org/?game=penguin) |
| **Thirty** | `thirty` | 1 (32-card) | 6×5 + 2 Reserve | Any suit (same-suit runs; Fnd A-7..K) | 0 | `documented` · `implemented` | [thirty.md](thirty.md) | [Play](https://solitaireengine.org/?game=thirty) |
| **Napoleon** | `napoleon` | 1 | 8×5 + 2×6 Res + 2 Cells | Up/down suit wrap (blocked cells) | 0 | `documented` · `implemented` | [napoleon.md](napoleon.md) | [Play](https://solitaireengine.org/?game=napoleon) |
| **Kings** | `kings` | 2 | 8 (King-anchored) + 8 Cells | Alt color (ordered runs; spaces empty) | 0 | `documented` · `implemented` | [kings.md](kings.md) | [Play](https://solitaireengine.org/?game=kings) |
| **ForeCell** | `forecell` | 4 (4) | 8 (`6×8`) | Alternating color | Kings only | — | `documented` · `implemented` | [forecell.md](forecell.md) | [Play](https://solitaireengine.org/?game=forecell) |
| **KingCell** | `kingcell` | 4 (0) | 8 (`7×4, 6×4`) | Any suit down | Kings only | — | `documented` · `implemented` | [kingcell.md](kingcell.md) | [Play](https://solitaireengine.org/?game=kingcell) |
| **Challenge FreeCell** | `challenge_freecell` | 4 (0) | 8 (`7×4, 6×4`, A/2 base) | Alternating color | Any card | — | `documented` · `implemented` | [challenge-freecell.md](challenge-freecell.md) | [Play](https://solitaireengine.org/?game=challenge_freecell) |
| **Super Challenge FreeCell** | `super_challenge_freecell` | 4 (0) | 8 (`7×4, 6×4`, A/2 base) | Alternating color | Kings only | — | `documented` · `implemented` | [super-challenge-freecell.md](super-challenge-freecell.md) | [Play](https://solitaireengine.org/?game=super_challenge_freecell) |
| **Double FreeCell** | `double_freecell` | 6 (0) | 10 (`10×10`, 2 decks) | Alternating color (4×26 wrap Fnd) | Any card | — | `documented` · `implemented` | [double-freecell.md](double-freecell.md) | [Play](https://solitaireengine.org/?game=double_freecell) |
| **Bastion** | `bastion` | 2 (2) | 10 (`5×10`) | Up or down in suit | Any card | — | `documented` · `implemented` | [bastion.md](bastion.md) | [Play](https://solitaireengine.org/?game=bastion) |
| **Bath** | `bath` | 2 (0) | 10 (`1..8, 8, 8`) | Alternating color | Any card | — | `documented` · `implemented` | [bath.md](bath.md) | [Play](https://solitaireengine.org/?game=bath) |
| **Seven by Five** | `seven_by_five` | 5 (0) | 7 (`8×3, 7×4`) | Alternating color | Any card | — | `documented` · `implemented` | [seven-by-five.md](seven-by-five.md) | [Play](https://solitaireengine.org/?game=seven_by_five) |
| **Seven by Four** | `seven_by_four` | 4 (0) | 7 (`8×3, 7×4`) | Alternating color | Any card | — | `documented` · `implemented` | [seven-by-four.md](seven-by-four.md) | [Play](https://solitaireengine.org/?game=seven_by_four) |
| **Tuxedo** | `tuxedo` | 7 (0) | 7 (`8,7,7,8,7,7,8`) | Same suit (any-len runs) | Kings only | — | `documented` · `implemented` | [tuxedo.md](tuxedo.md) | [Play](https://solitaireengine.org/?game=tuxedo) |
| **Antares** | `antares` | 4 (0) | 8 (`7×4` FC + `6×4` Scorp) | Split: alt-color / same-suit | Split: any / K | — | `documented` · `implemented` | [antares.md](antares.md) | [Play](https://solitaireengine.org/?game=antares) |
| **Ten By One** | `ten_by_one` | 1 (0) | 10 (`6,6,5×8`) | Up or down in suit | Any card | — | `documented` · `implemented` | [ten-by-one.md](ten-by-one.md) | [Play](https://solitaireengine.org/?game=ten_by_one) |
| **Repair** | `repair` | 4 (4) | 10 (`10×10`, 2d) | Alternating color (runs) | Any card | — | `documented` · `implemented` | [repair.md](repair.md) | [Play](https://solitaireengine.org/?game=repair) |
| **Opus** | `opus` | 5 (0) | 7 (`7×7` + 3 Beak Fnd) | Same suit (wrap) | Beak − 1 | — | `documented` · `implemented` | [opus.md](opus.md) | [Play](https://solitaireengine.org/?game=opus) |
| **Triple FreeCell** | `triple_freecell` | 10 (0) | 13 (`13×12`, 3d) | Alternating color | Any card | — | `documented` · `implemented` | [triple-freecell.md](triple-freecell.md) | [Play](https://solitaireengine.org/?game=triple_freecell) |
| **Flow** | `flow` | 0 (8 empty cols) | 16 (`7×4,6×4` + 8 empty) | Same suit (4 K→A runs) | Any card | — | `documented` · `implemented` | [flow.md](flow.md) | [Play](https://solitaireengine.org/?game=flow) |
| **Skippy** | `skippy` | 4 (0) | 16 (`16×4`, 2d + 39 Stock) | Any suit (wrap Fnd) | Any card | — | `documented` · `implemented` | [skippy.md](skippy.md) | [Play](https://solitaireengine.org/?game=skippy) |
| **Wave Motion** | `wave_motion` | 0 (8 Res + 8 Build) | 16 (`7×4,6×4` + 8 empty) | Same suit (outflow Res) | Any card | — | `documented` · `implemented` | [wave-motion.md](wave-motion.md) | [Play](https://solitaireengine.org/?game=wave_motion) |
| **Wading Pool** | `wading_pool` | 0 (8 Res + 8 Build) | 16 (`7×4,6×4` + 8 empty) | Same suit (1-card Res) | Any card | — | `documented` · `implemented` | [wading-pool.md](wading-pool.md) | [Play](https://solitaireengine.org/?game=wading_pool) |
| **Sarlacc** | `sarlacc` | 6 (0) | 10 (`6,6,5×8`) | Alternating color | Any card | — | `documented` · `implemented` | [sarlacc.md](sarlacc.md) | [Play](https://solitaireengine.org/?game=sarlacc) |

---

## Shared Family Architecture

In [games/freecell.eats](../../../games/freecell.eats), all four variants are driven by a single parameterized rule engine:
- `fc_eval(fc_end, f_start, f_end, t_start, t_end, same_suit, fc_wt, empty_wt, seq_wt)` ([L12-L40](../../../games/freecell.eats#L12-L40)) — scores foundation cards (`+150`), empty free cells, empty tableau columns, and in-order adjacent tableau pairs.
- `fc_max_supermove(fc_end, t_start, t_end, exclude_z)` ([L42-L55](../../../games/freecell.eats#L42-L55)) — computes supermove capacity `(empty_fc + 1) * 2^(empty_non_target_tableaus)`.
- `fc_can_pick(...)` ([L57-L76](../../../games/freecell.eats#L57-L76)) — validates free-cell picks and ordered tableau runs within supermove capacity.
- `fc_can_drop(...)` ([L78-L109](../../../games/freecell.eats#L78-L109)) — enforces single-card cell drops, Ace-to-King suit foundations, supermove limits excluding the destination column, and `same_suit` / `king_only` tableau rules.
- `fc_status(f_start, f_end)` ([L111-L119](../../../games/freecell.eats#L111-L119)) — victory check at 52 foundation cards.
- [Double Eight Off](./double-eight-off.md) — Two-deck Eight Off with 12 columns of 8 cards and 8 pre-filled FreeCells.
- [Four Colours](./four-colours.md) — Suit-segregated FreeCell with 4 suit-matched FreeCells and 3 empty starting columns.
- [Cell 11](./cell-11.md) — Three-deck FreeCell with 11 FreeCells (2 pre-filled) and 14 open columns of 11.
- [Four Stacks](./four-stacks.md) — Foundationless open puzzle assembling 4 complete K→A alternating-color runs.
- [Snake](./snake.md) — German two-deck FreeCell (Die Schlange) with 9 King-delimited columns and unfillable empty columns.
