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
```

---

## Variant Comparison

| Variant | ID | Deal | Stock | Empty Column | Status | Doc | Play |
| :--- | :--- | :--- | :---: | :--- | :--- | :--- | :---: |
| **Scorpion** | `scorpion` | 7 × 7 (12 face-down) | 3 cards | Kings only | `documented` · `implemented` | [scorpion.md](scorpion.md) | [Play](https://solitaireengine.org/?game=scorpion) |
| **Wasp** | `wasp` | 7 × 7 (12 face-down) | 3 cards | Any card | `documented` · `implemented` | [wasp.md](wasp.md) | [Play](https://solitaireengine.org/?game=wasp) |
