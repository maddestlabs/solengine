# Scorpion Family

The **Scorpion family** fuses **Spider's in-tableau King-to-Ace same-suit pack building** with **Yukon's free-stack movement** — allowing any face-up card to be picked up along with every card resting on top of it `[MoreheadMottSmith1949]`, `[Parlett1979]`.

- **Eatscript Source:** [games/scorpion.eats](../../../games/scorpion.eats)
- **Parent Index:** [Game Library](../README.md)

---

## Family Lineage

```mermaid
flowchart LR
    Scorpion["Scorpion (Kings Only to Empty Columns)"]
    Scorpion --> Wasp["Wasp (Any Card to Empty Columns)"]
    Scorpion --> ScorpionII["Scorpion II (9 Face-Down Cards)"]
    Scorpion --> ScorpionHead["Scorpion Head (4 Free Cells)"]
    Scorpion --> ScorpionTowers["Scorpion Towers (10×5 Open + 4 Cells)"]
    Scorpion --> ScorpionTail["Scorpion Tail (Alternating Colors)"]
    Scorpion --> Chelicera["Chelicera (Open, 3 Auto-Fill Stock)"]
    Scorpion --> DoubleScorpion["Double Scorpion (2 Decks, 10×10 + 4 Stock)"]
    DoubleScorpion --> TripleScorpion["Triple Scorpion (3 Decks, 13×12, No Stock)"]
```

---

## Variant Comparison

| Variant | ID | Deal | Stock | Empty Column | Status | Doc | Play |
| :--- | :--- | :--- | :---: | :--- | :--- | :--- | :---: |
| **Scorpion** | `scorpion` | 7 × 7 (12 face-down) | 3 cards | Kings only | `documented` · `implemented` | [scorpion.md](scorpion.md) | [Play](https://solitaireengine.org/?game=scorpion) |
| **Wasp** | `wasp` | 7 × 7 (12 face-down) | 3 cards | Any card | `documented` · `implemented` | [wasp.md](wasp.md) | [Play](https://solitaireengine.org/?game=wasp) |
| **Scorpion Head** | `scorpion_head` | `[8,8,8,7,7,7,7]` + 4 Cells | None | Kings only | `documented` · `implemented` | [scorpion-head.md](scorpion-head.md) | [Play](https://solitaireengine.org/?game=scorpion_head) |
| **Scorpion Tail** | `scorpion_tail` | 7 × 7 (12 face-down, alt-color) | 3 cards | Kings only | `documented` · `implemented` | [scorpion-tail.md](scorpion-tail.md) | [Play](https://solitaireengine.org/?game=scorpion_tail) |
| **Chelicera** | `chelicera` | 7 × 7 (all open) | 3 auto-fill | Kings only | `documented` · `implemented` | [chelicera.md](chelicera.md) | [Play](https://solitaireengine.org/?game=chelicera) |
| **Scorpion II** | `scorpion_ii` | 7 × 7 (9 face-down) | 3 cards | Kings only | `documented` · `implemented` | [scorpion-ii.md](scorpion-ii.md) | [Play](https://solitaireengine.org/?game=scorpion_ii) |
| **Scorpion Towers** | `scorpion_towers` | 10 × 5 open + 4 Cells (2 filled) | None | Kings (then any) | `documented` · `implemented` | [scorpion-towers.md](scorpion-towers.md) | [Play](https://solitaireengine.org/?game=scorpion_towers) |
| **Double Scorpion** | `double_scorpion` | 10 × 10 (20 face-down, 2d) | 4 cards | Kings only | `documented` · `implemented` | [double-scorpion.md](double-scorpion.md) | [Play](https://solitaireengine.org/?game=double_scorpion) |
| **Triple Scorpion** | `triple_scorpion` | 13 × 12 (25 face-down, 3d) | None | Kings only | `documented` · `implemented` | [triple-scorpion.md](triple-scorpion.md) | [Play](https://solitaireengine.org/?game=triple_scorpion) |
| **How They Run** | `how_they_run` | 10 × 5 (9 face-down) + 2 Cells | None | Kings only | `documented` · `implemented` | [how-they-run.md](how-they-run.md) | [Play](https://solitaireengine.org/?game=how_they_run) |
| **Applegate** | `applegate` | 7 × 7 (12 face-down) + 3 open Res | None | Kings only | `documented` · `implemented` | [applegate.md](applegate.md) | [Play](https://solitaireengine.org/?game=applegate) |
| **Farmer's Wife** | `farmers_wife` | 10 × 5 (9 face-down, alt-color) | 2 cards | Kings only | `documented` · `implemented` | [farmers-wife.md](farmers-wife.md) | [Play](https://solitaireengine.org/?game=farmers_wife) |
| **Ten Across** | `ten_across` | 10 × 5 (V-deal 20 hidden) + 2 Cells | None | Kings only | `documented` · `implemented` | [ten-across.md](ten-across.md) | [Play](https://solitaireengine.org/?game=ten_across) |
