# Pyramid Family

The **Pyramid family** is the classic **sum-to-13 pairing** lineage: 28 cards are arranged in a 7-row overlapping triangle, and exposed cards are cleared in pairs totaling **13** (with Kings clearing alone) `[MoreheadMottSmith1949]`, `[Parlett1979]`.

- **Eatscript Source:** [games/pyramid.eats](../../../games/pyramid.eats)
- **Parent Index:** [Game Library](../README.md)

---

## Family Lineage

```mermaid
flowchart LR
    Pyramid["Pyramid (7-Row Triangle, Stock + 2 Redeals)"]
    Pyramid --> Giza["Giza (Michael Keller — Open 8×3 Reserve, Pure Skill)"]
```

---

## Variant Comparison

| Variant | ID | Information Model | Reserve / Stock | Redeals | Status | Doc | Play |
| :--- | :--- | :--- | :--- | :---: | :--- | :--- | :---: |
| **Pyramid** | `pyramid` | Half-Open | 24-card Stock → Waste | 2 | `documented` · `implemented` | [pyramid.md](pyramid.md) | [Play](https://solitaireengine.org/?game=pyramid) |
| **Giza** | `giza` | Open (all 52 visible) | 8 × 3 open Reserve columns | 0 | `documented` · `implemented` | [giza.md](giza.md) | [Play](https://solitaireengine.org/?game=giza) |
| **Pharaoh's Grave** | `pharaohs_grave` | Half-Open (2 decks) | 8 Free Cells + Stock → Waste | Unlimited | `documented` · `implemented` | [pharaohs-grave.md](pharaohs-grave.md) | [Play](https://solitaireengine.org/?game=pharaohs_grave) |
| **Pyramid Dozen** | `pyramid_dozen` | Open (all 52 visible) | 8 × 3 open Reserve (Sum-12 + Q+K) | 0 | `documented` · `implemented` | [pyramid-dozen.md](pyramid-dozen.md) | [Play](https://solitaireengine.org/?game=pyramid_dozen) |
| **Pharaohs** | `pharaohs` | Half-Open (3 × 10 pyramids) | 22-card Stock → Waste | 2 | `documented` · `implemented` | [pharaohs.md](pharaohs.md) | [Play](https://solitaireengine.org/?game=pharaohs) |
