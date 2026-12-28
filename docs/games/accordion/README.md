# Accordion Family

The **Accordion family** is the classic **linear compression** patience lineage: cards form a single row and fold leftward onto earlier piles matching **suit or rank**, collapsing the entire deck into a single stack (or uniting the Royal Couple in *Betrothal*) `[Dick1883]`, `[MoreheadMottSmith1949]`, `[Parlett1979]`.

- **Eatscript Source:** [games/accordion.eats](../../../games/accordion.eats)
- **Parent Index:** [Game Library](../README.md)

---

## Variant Comparison

| Variant | ID | Cards | Core Compression Rule | Status | Doc | Play |
| :--- | :--- | :---: | :--- | :--- | :--- | :---: |
| **Accordion** | `accordion` | 52 | Fold any pile 1 or 3 spaces left onto matching suit or rank | `documented` · `implemented` | [accordion.md](accordion.md) | [Play](https://solitaireengine.org/?game=accordion) |
| **Accordion (32-Card)** | `accordion_32` | 32 (7–A) | Brisk Piquet-deck Accordion (1 or 3 spaces left) | `documented` · `implemented` | [accordion-32.md](accordion-32.md) | [Play](https://solitaireengine.org/?game=accordion_32) |
| **Betrothal** | `betrothal` | 52 | Discard 1–2 cards sandwiched between matching suit or rank to unite `Q♥` & `K♥` | `documented` · `implemented` | [betrothal.md](betrothal.md) | [Play](https://solitaireengine.org/?game=betrothal) |
| **Push Pin** | `push_pin` | 1 | 52-card ribbon | 1–2 card sandwich discard (no anchors) | 0 | `documented` · `implemented` | [push-pin.md](push-pin.md) | [Play](https://solitaireengine.org/?game=push_pin) |
