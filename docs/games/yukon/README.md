# Yukon Family

The **Yukon family** removes Klondike's stock and waste piles entirely — dealing all 52 cards onto 7 tableau columns — and introduces **free-stack movement**: any face-up card may be picked up along with *all* cards resting on top of it, regardless of whether those overlying cards form an ordered sequence `[MoreheadMottSmith1949]`, `[Parlett1979]`.

- **Eatscript Source:** [games/yukon.eats](../../../games/yukon.eats)
- **Parent Index:** [Game Library](../README.md)

---

## Family Lineage

```mermaid
flowchart LR
    Klondike["Klondike (7-Column Triangle)"]
    Klondike --> Yukon["Yukon (No Stock, Free-Stack)"]
    Yukon --> Russian["Russian Solitaire (Same-Suit)"]
    Yukon --> YukonCells["Yukon Cells & Russian Cell (2 Free Cells)"]
    Yukon --> Moosehide["Moosehide (Non-Matching Suit) & Brisbane (Any Suit)"]
    Russian --> Odessa["Odessa (3 Face-Down Rows)"]
    Yukon --> YukonKings["Yukon Kings (No Foundations, K-on-A Wrap)"]
    Yukon --> Alaska["Alaska (Up or Down in Suit)"]
    Yukon --> Australian["Australian Patience (Klondike Stock + Yukon Moves)"]
    Russian --> Ukrainian["Ukrainian Solitaire (Russian Spider)"]
    Ukrainian --> Kiev["Kiev (7×4 + Row-Deal Stock)"]
    Yukon --> YukonicPlague["Yukonic Plague (+13-Card Reserve)"]
    Yukon --> DoubleYukon["Double Yukon (2 Decks, 10 Cols)"]
    Russian --> DoubleRussian["Double Russian (2 Decks, 10 Cols)"]
```

---

## Variant Comparison

| Variant | ID | Deal Layout | Build Rule | Empty Column | Move Group | Status | Doc | Play |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- | :---: |
| **Yukon** | `yukon` | `[1, 6, 7, 8, 9, 10, 11]` (21 face-down, 31 face-up) | Alternating color | Kings only | Any face-up stack | `documented` · `implemented` | [yukon.md](yukon.md) | [Play](https://solitaireengine.org/?game=yukon) |
| **Russian Solitaire** | `russian_solitaire` | `[1, 6, 7, 8, 9, 10, 11]` (21 face-down, 31 face-up) | Same suit | Kings only | Any face-up stack | `documented` · `implemented` | [russian-solitaire.md](russian-solitaire.md) | [Play](https://solitaireengine.org/?game=russian_solitaire) |
| **Yukon Cells** | `yukon_cells` | `[1, 6, 7, 8, 9, 10, 11]` + 2 Free Cells | Alternating color | Kings only | Any face-up stack | `documented` · `implemented` | [yukon-cells.md](yukon-cells.md) | [Play](https://solitaireengine.org/?game=yukon_cells) |
| **Russian Cell** | `russian_cell` | `[1, 6, 7, 8, 9, 10, 11]` + 2 Free Cells | Same suit | Kings only | Any face-up stack | `documented` · `implemented` | [russian-cell.md](russian-cell.md) | [Play](https://solitaireengine.org/?game=russian_cell) |
| **Moosehide** | `moosehide` | `[1, 6, 7, 8, 9, 10, 11]` (21 face-down, 31 face-up) | Different suit (not same suit) | Kings only | Any face-up stack | `documented` · `implemented` | [moosehide.md](moosehide.md) | [Play](https://solitaireengine.org/?game=moosehide) |
| **Brisbane** | `brisbane` | `[4, 5, 6, 7, 9, 10, 11]` (21 face-down, 31 face-up) | Any suit | Kings only | Any face-up stack | `documented` · `implemented` | [brisbane.md](brisbane.md) | [Play](https://solitaireengine.org/?game=brisbane) |
| **Odessa** | `odessa` | `[6, 8, 8, 8, 8, 8, 6]` (3 face-down each col) | Same suit | Kings only | Any face-up stack | `documented` · `implemented` | [odessa.md](odessa.md) | [Play](https://solitaireengine.org/?game=odessa) |
| **Yukon Kings** | `yukon_kings` | `[1, 6, 7, 8, 9, 10, 11]` (no foundations) | Alt color (K wraps on A) | Kings only | Any face-up stack | `documented` · `implemented` | [yukon-kings.md](yukon-kings.md) | [Play](https://solitaireengine.org/?game=yukon_kings) |
| **Ukrainian Solitaire** | `ukrainian_solitaire` | `[1, 6, 7, 8, 9, 10, 11]` (K→A run Fnd) | Same suit | Kings only | Any face-up stack | `documented` · `implemented` | [ukrainian-solitaire.md](ukrainian-solitaire.md) | [Play](https://solitaireengine.org/?game=ukrainian_solitaire) |
| **Kiev** | `kiev` | `7 × 4` + 24-card row Stock (K→A run Fnd) | Same suit | Kings only | Any face-up stack | `documented` · `implemented` | [kiev.md](kiev.md) | [Play](https://solitaireengine.org/?game=kiev) |
| **Yukonic Plague** | `yukonic_plague` | `[1, 4, 5, 6, 7, 8, 8]` + 13-card Reserve | Alternating color | Kings only | Any face-up stack | `documented` · `implemented` | [yukonic-plague.md](yukonic-plague.md) | [Play](https://solitaireengine.org/?game=yukonic_plague) |
| **Double Yukon** | `double_yukon` | 2d: `[5, 7, 8, 9, 10, 11, 12, 13, 14, 15]` | Alternating color | Kings only | Any face-up stack | `documented` · `implemented` | [double-yukon.md](double-yukon.md) | [Play](https://solitaireengine.org/?game=double_yukon) |
| **Double Russian** | `double_russian` | 2d: `[5, 7, 8, 9, 10, 11, 12, 13, 14, 15]` | Same suit | Kings only | Any face-up stack | `documented` · `implemented` | [double-russian.md](double-russian.md) | [Play](https://solitaireengine.org/?game=double_russian) |
| **Dnieper** | `dnieper` | `7 × 4` + 24-card row Stock (K→A run Fnd) | Same suit (K wraps on A) | Any card | Any face-up stack | `documented` · `implemented` | [dnieper.md](dnieper.md) | [Play](https://solitaireengine.org/?game=dnieper) |
| **Outback** | `outback` | 2d: `8 × 7` open + 48 Stock (Draw 1, 0R) | Same suit | Kings only | Any face-up stack | `documented` · `implemented` | [outback.md](outback.md) | [Play](https://solitaireengine.org/?game=outback) |
| **Chinese** | `chinese_solitaire` | `7 × 7` (0,0,0,3,4,5,6 hidden) + 3 Stock | Alternating color | Kings only | Any face-up stack | `documented` · `implemented` | [chinese-solitaire.md](chinese-solitaire.md) | [Play](https://solitaireengine.org/?game=chinese_solitaire) |
| **Tvete's Grandfather** | `tvetes_grandfather` | 7 cols (uneven hidden, 2 ordered redeals) | Same suit | Kings only | Any face-up stack | `documented` · `implemented` | [tvetes-grandfather.md](tvetes-grandfather.md) | [Play](https://solitaireengine.org/?game=tvetes_grandfather) |
| **Love a Duck** | `love_a_duck` | 11 open cols (`[5×8, 4×3]`) | Alternating color | Kings only | Any face-up stack | `documented` · `implemented` | [love-a-duck.md](love-a-duck.md) | [Play](https://solitaireengine.org/?game=love_a_duck) |
| **Triple Yukon** | `triple_yukon` | 3d: 13 cols (`[6..18]` = 156) | Alternating color | Kings only | Any face-up stack | `documented` · `implemented` | [triple-yukon.md](triple-yukon.md) | [Play](https://solitaireengine.org/?game=triple_yukon) |
| **Triple Russian** | `triple_russian` | 3d: 13 cols (`[6..18]` = 156) | Same suit | Kings only | Any face-up stack | `documented` · `implemented` | [triple-russian.md](triple-russian.md) | [Play](https://solitaireengine.org/?game=triple_russian) |
| **Quadruple Yukon** | `quadruple_yukon` | 4d: 16 cols (`[6..13, 13..20]` = 208) | Alternating color | Kings only | Any face-up stack | `documented` · `implemented` | [quadruple-yukon.md](quadruple-yukon.md) | [Play](https://solitaireengine.org/?game=quadruple_yukon) |

---

## Shared Family Architecture

In [games/yukon.eats](../../../games/yukon.eats), both variants share the exact same layout, pick rule, turn-end reveal, victory check, and heuristic:
- `yukon_eval()` ([L10-L32](../../../games/yukon.eats#L10-L32)) — foundation progress (`+500`), empty columns (`+150`), hidden-card penalty (`-200`), and a buried-depth penalty (`-15` per face-up card sitting on top of face-down cards).
- `yukon_can_pick(z, i)` ([L34-L38](../../../games/yukon.eats#L34-L38)) — permits picking **any** face-up card in tableau columns `4..10` (no sequence check on cards above `i`).
- `yukon_can_drop(same_suit, from_z, i, to_z)` ([L40-L64](../../../games/yukon.eats#L40-L64)) — parameterized by `same_suit` (`False` for Yukon, `True` for Russian Solitaire).
- `yukon_on_turn_end()` & `yukon_status()` ([L66-L79](../../../games/yukon.eats#L66-L79)) — flips exposed face-down cards and checks for 52 foundation cards.
- [Geoffrey](./geoffrey.md) — Same-suit Yukon on 8 columns (4×7 open, 4×6 with 4 down + 2 up).
- [Canberra](./canberra.md) — Australian Patience with 1 redeal.
- [Raw Prawn](./raw-prawn.md) — Relaxed Australian Patience where any card or stack fills empty columns.
- [Tasmanian Patience](./tasmanian-patience.md) — Australian Patience with Draw-3 unlimited Stock.
