---
title: Packages, Presets & Gist Sharing
---

# Packages, Presets & GitHub Gist Sharing

SolEngine's **`.eats` v2** format is self-describing: a single `.eats` file (or a multi-file GitHub Gist) can declare any combination of games, series, decks, card backs, tabletop themes, post-FX, sound packs, ambience, tracker music, playlists, and presets — with zero directory coupling and zero global name collisions.

👉 Looking for every function at a glance? See the [API Cheatsheet](/engine/cheatsheet#packages).

---

## Top-Level `sol.define_*` Constructors

| Constructor | Asset Type | Deep Guide |
| :--- | :--- | :--- |
| `sol.define_game({...})` | Solitaire game rules, layout, callbacks & help docs | [Games & Rules](/engine/games) |
| `sol.define_series({...})` | Multi-game campaign or progression series | [Games & Rules](/engine/games) |
| `sol.define_deck({...})` | Custom card face deck (canvas, vector, shader, bitmap) | [Decks & Card Backs](/engine/decks) |
| `sol.define_card_back({...})` | Standalone procedural or asset card back | [Decks & Card Backs](/engine/decks) |
| `sol.define_theme({...})` | Tabletop surface shader / ProcTex theme | [Themes & PostFX](/engine/themes) |
| `sol.define_postfx({...})` | Fullscreen WGSL/GLSL post-processing pass | [Themes & PostFX](/engine/themes) |
| `sol.define_sound_pack({...})` | Procedural DSP foley or embedded-sample pack | [Audio, Ambience & Music](/engine/audio) |
| `sol.define_ambience({...})` | Procedural environmental soundscape | [Audio, Ambience & Music](/engine/audio) |
| `sol.define_music({...})` | Tracker music module (`.mod`, `.xm`, `.it`, `.s3m`) | [Audio, Ambience & Music](/engine/audio) |
| `sol.define_playlist({...})` | Named playlist of tracker music tracks | [Audio, Ambience & Music](/engine/audio) |
| `sol.define_victory_anim({...})` | Custom multi-stage or scripted 3D victory celebration | [Victory Animations](/engine/victory) |
| `sol.define_preset({...})` | Complete visual + audio atmosphere bundle | Below |

---

## Presets (`sol.define_preset`)

A preset snapshots a complete SolEngine atmosphere — pairing deck, card stock/wear, card back, tabletop theme, PostFX, lighting, foley pack, ambience, and music:

```python
sol.define_preset({
    id: "8_bits",
    name: "8-bits",
    description: "Dithered arcane parchment tabletop with SolPoly Dark cards and campfire ambience.",
    deck: "solpoly_dark",
    low_poly_seed: 42,
    card_back: "solpoly",
    card_wear: 2,
    card_stock: 3,
    card_color_mode: 0,
    card_corners: 3,
    card_deviation: 0.5,
    theme: "shader_arcane_parchment",
    theme_option: "",
    table_tint: "auto",
    postfx: "dither",
    postfx_intensity: 1,
    show_table_markings: false,
    sound_pack: "default",
    ambience: "campfire",
    ambience_volume: 0.08,
    music: "off",
    music_volume: 0.32,
    victory_anim: "game_default",
    lighting: {
        preset: 5,
        angle: 2
    }
})
```

Games can also switch atmosphere dynamically mid-run via `apply_preset("preset_id")`, or read and modify individual engine settings via `sol.get_setting(key)`, `sol.set_setting(key, value)`, and `sol.list_settings()`.

---

## Sharing via GitHub Gist (`?gist=`)

Any `.eats` file — or a multi-file Gist containing an entire themed game bundle — can be launched directly in any browser without installing anything:

```text
https://solitaireengine.org/?gist=<GIST_ID>
```

You can combine `?gist=` with `?game=<id>` to immediately launch a specific game inside the bundle, or drag-and-drop any local `.eats` file straight onto the tabletop in desktop or web builds.

For the full v2 loader architecture and migration notes, see [Eatscript v2 Unified Format](../eats-v2-revamp.md).
