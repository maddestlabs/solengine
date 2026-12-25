# Clock Family

The **Clock family** arranges 12 (or 13) foundation or tableau piles in a circular clock face — spanning purely mechanical luck games (*Clock Patience*, *Watch*), alternating-color builders (*German Clock*), and classic open strategic builders (*Grandfather's Clock*, *Big Ben*) `[Parlett1979]`, `[MoreheadMottSmith1949]`.

- **Eatscript Source:** [games/clock.eats](../../../games/clock.eats)
- **Parent Index:** [Game Library](../README.md)

---

## Family Lineage

```mermaid
flowchart LR
    CP["Clock Patience (1 Deck, 12x4 + 4, 0 Skill)"] --> Watch["Watch (1 Grace Swap on 4th King)"]
    GC["Grandfather's Clock (1 Deck, Open, 8x5 Tableau)"] --> BB["Big Ben (2 Decks, 12x3 Outer Ring)"]
    GClk["German Clock / Die Uhr (1 Deck, 4-Layer Alt-Color)"]
```

---

## Variant Comparison

| Variant | ID | Decks | Information Model | Core Mechanic | Status | Doc | Play |
| :--- | :--- | :---: | :--- | :--- | :--- | :--- | :---: |
| **Clock Patience** | `clock_patience` | 1 | Hidden | Mechanical card routing (1/13 win) | `documented` · `implemented` | [clock-patience.md](clock-patience.md) | [Play](https://solitaireengine.org/?game=clock_patience) |
| **Watch** | `watch` | 1 | Hidden | Clock Patience + 1 grace swap | `documented` · `implemented` | [watch.md](watch.md) | [Play](https://solitaireengine.org/?game=watch) |
| **Grandfather's Clock** | `grandfathers_clock` | 1 | Open | 12 pre-seeded up-by-suit + 8×5 down-any | `documented` · `implemented` | [grandfathers-clock.md](grandfathers-clock.md) | [Play](https://solitaireengine.org/?game=grandfathers_clock) |
| **Big Ben** | `big_ben` | 2 | Half-Open | 12 inner up-by-suit + 12×3 outer down-suit | `documented` · `implemented` | [big-ben.md](big-ben.md) | [Play](https://solitaireengine.org/?game=big_ben) |
| **German Clock** | `german_clock` | 1 | Half-Open | 13 foundations × 4 alt-color layers | `documented` · `implemented` | [german-clock.md](german-clock.md) | [Play](https://solitaireengine.org/?game=german_clock) |
- [Dial](./dial.md) — One-redeal variant of German Clock.
