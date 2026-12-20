# Eatscript (`.eats`) v2 Unified Format Specification

> **Status:** Implemented & Active (`EatsPackageLoader`)  
> Looking for quick signatures or subsystem walkthroughs? See the **[One-Page API Cheatsheet](/engine/cheatsheet)** and **[Packages, Presets & Gists](/engine/packages)**.

## 1. Overview & Architecture

SolEngine uses self-describing `.eats` (Eatscript) files across all asset categories — games, multi-game series, tabletop themes, card decks, standalone card backs, post-FX shaders, foley sound packs, environmental ambience, tracker music, playlists, and curated presets.

**Core guarantees of `.eats` v2:**
1. **Self-describing assets:** Every `.eats` file declares what it defines via explicit `sol.define_*` API calls rather than relying on which directory it lives in.
2. **Single-file bundles & game series:** One `.eats` file can define multiple games or a full game series alongside custom decks, card backs, tabletop themes, ambience, foley sound packs, post-FX, music, and presets without variable or function-name collisions.
3. **Seamless GitHub Gist sharing (`?gist=`):** Players can load either a single bundled `.eats` file or a multi-file Gist containing an entire themed series (`https://solitaireengine.org/?gist=<GIST_ID>`), and all assets are registered immediately.
4. **Dynamic discovery across all categories:** All startup directories (`games/`, `themes/`, `decks/`, `card_backs/`, `ambience/`, `sounds/`, `postfx/`, `presets/`, `music/`, `user/`), drag-and-drop `.eats` files, and Gists route through the unified `EatsPackageLoader` and appear automatically in the Game Browser and Settings UI.

---

## 2. `.eats` v2 Unified API Constructors

All categories register under explicit, scoped `sol.define_*` constructors. Eatscript supports first-class callables (`Evaluator::invokeCallable`), allowing rule callbacks and shader functions to be passed directly as values inside definition dictionaries.

### 3.1 Games (`sol.define_game`)
```python
def dial_on_deal():
    # ...

def dial_can_pick(z, i):
    # ...

def dial_can_drop(from_z, i, to_z):
    # ...

def dial_eval():
    # ...

sol.define_game({
    id: "clockwork_dial",
    name: "Clockwork Dial",
    family: "Golf",
    category: "GOLF",
    layout: "radial_clock",
    description: "12 radial clock spokes fanning outward around a central dial.",
    decks: 1,
    tableaus: 12,
    foundations: 1,
    freecells: 0,
    tableau_deal_counts: [3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3],
    tableau_all_face_up: False,
    foundation_starter_card: True,
    stock_deal_mode: "deal_to_foundation",
    stock_deal_count: 1,
    max_redeals: 0,
    demo_seed: 2026,
    demo_seeds: [1, 7, 13, 21, 2026],
    # Recommended bundled/paired assets (optional)
    preset: "clockwork_parlor",
    # Bound rule callbacks (no global name collision)
    on_deal: dial_on_deal,
    can_pick: dial_can_pick,
    can_drop: dial_can_drop,
    eval_heuristic: dial_eval,
    doc: {
        meta: [2, "Quick", 3, "Balanced", 2, "Casual"],
        aliases: ["Radial Clock", "Sun Dial", "Watch"],
        goal: ["Clear all 12 radial clock spokes onto the center Foundation.", "No playable cards remain on the dial and the center Stock is empty."],
        zones: [
            { index: 0, name: "Clock Spokes (1-12)", desc: "12 radial piles fanning outward." },
            { index: 12, name: "Center Foundation", desc: "Build +-1 in rank regardless of suit.", examples: ["KH", "AS", "2D"] },
            { index: 13, name: "Center Stock", desc: "Click to deal a fresh card onto the center Foundation." }
        ]
    }
})
```

### 3.2 Themes (`sol.define_theme`)
Separates tabletop materials/shaders cleanly from card decks and binds the shader function explicitly:
```python
def sands_shader(u, v, nx, ny, in_r, in_g, in_b, px, py):
    # ...
    return [r, g, b]

sol.define_theme({
    id: "sands",
    name: "Sands",
    author: "Maddest Labs",
    description: "Pure procedural sand tabletops.",
    version: 1,
    procedural: true,
    lacquer: 0.2,
    relief_bump: 2.6,
    option_label: "Surface",
    options: [
        { id: "fine", name: "Fine Beach", u: [0.92, 0.79, 0.58, 0.2] }
    ],
    shader: sands_shader
})
```

### 3.3 Decks (`sol.define_deck`)
Replaces overloaded `sol.set_theme` + top-level `format` / `deck_blob` variables:
```python
sol.define_deck({
    id: "another_world",
    name: "Another World Low-Poly",
    author: "SolEngine",
    description: "Flat-shaded 1991 Another World-style pure binary vector deck.",
    corner_radius: 0.0,
    version: 1,
    format: "evecz",
    blob: "eNp0vQ14..."
})
```

### 3.4 Ambience (`sol.define_ambience`)
Standardizes `ambience.define_environment` under `sol.define_ambience`:
```python
sol.define_ambience({
    id: "rain",
    name: "Rain",
    master_gain: 1.0,
    layers: [ ... ]
})
```

### 3.5 Sound Packs (`sol.define_sound_pack`)
Replaces global `audio.set_master_volume` / `audio.set_physical_params` calls with a named pack:
```python
sol.define_sound_pack({
    id: "default",
    name: "Default",
    master_volume: 0.85,
    master_variance: 1.0,
    physical_params: {
        velvet_density: 4400.0,
        edge_snap: 0.90,
        air_boost: 5.5,
        comb_delay: 0.00018,
        felt_damping: 7500.0,
        card_rigidity: 3200.0
    }
    # Optional custom embedded/procedural sounds & sequences
})
```

### 3.6 Post-FX (`sol.define_postfx`)
Standardizes `sol.set_postfx`:
```python
sol.define_postfx({
    id: "crt_trinitron",
    name: "Trinitron CRT",
    author: "Maddest Labs",
    description: "CRT scanlines, subtle barrel curvature, and RGB phosphor mask",
    filter: "crt",
    option_label: "Tube",
    gpu_cost: "Low",
    options: [
        { id: "curved", name: "Curved Glass", param1: 0.95 },
        { id: "flat",   name: "Flat Aperture", param1: 0.35 }
    ]
})
```

### 3.7 Presets (`sol.define_preset`)
```python
sol.define_preset({
    id: "classic_parlor",
    name: "Classic Parlor",
    description: "Traditional felt tabletop with classic cards and warm lighting.",
    deck: "classic",
    card_back: "classic_sapphire",
    card_wear: 1,
    card_stock: 1,
    card_corners: 0,
    card_deviation: 0.35,
    theme: "shader_royal_velvet",
    table_tint: "auto",
    postfx: "none",
    postfx_intensity: 1.0,
    show_table_markings: true,
    sound_pack: "vintage_bicycle",
    ambience: "off",
    ambience_volume: 0.55,
    lighting: {
        preset: 6,
        angle: 0,
        shadow_gobo: 1,
        waver: 0.45,
        waver_speed: 0.30,
        flicker: 0.0,
        gobo_softness: 0.50,
        cloud_opacity: 0.15,
        god_rays: 0.25,
        dust_motes: 0.35,
        scene_darkness: 0.22,
        light_strength: 1.20
    }
})
```

### 3.8 Game Series (`sol.define_series`)
Enables bundling a curated sequence or collection of games with shared theming:
```python
sol.define_series({
    id: "clockwork_chronicles",
    name: "Clockwork Chronicles",
    author: "Maddest Labs",
    description: "A 3-part mechanical solitaire trilogy.",
    preset: "clockwork_parlor",
    games: ["clockwork_dial", "escapement_freecell", "pendulum_klondike"]
})
```

### 2.9 Standalone Card Backs (`sol.define_card_back`), Music (`sol.define_music`) & Playlists (`sol.define_playlist`)
Standalone card backs can be mixed and matched with any deck (including `seeded: true` procedural backs), while tracker modules (`.mod`, `.xm`, `.it`, `.s3m`) and playlists register independently:
```python
sol.define_card_back({
    id: "classic_atelier",
    name: "Classic Atelier",
    author: "Maddest Labs",
    seeded: true
})

sol.define_music({
    id: "parlor_waltz",
    name: "Parlor Waltz",
    url: "./music/parlor_waltz.xm"
})

sol.define_playlist({
    id: "evening_study",
    name: "Evening Study",
    tracks: ["parlor_waltz"]
})
```

### 2.10 Runtime Settings (`sol.get_setting`, `sol.set_setting`, `sol.list_settings`)
Scripts can also inspect or adjust engine settings dynamically at runtime through the unified `SettingRegistry`:
```python
wear = sol.get_setting("card_wear")
sol.set_setting("table_tint", "emerald")
keys = sol.list_settings()
```

---

## 3. Unified Loading & Distribution

- **Runtime Loader (`EatsPackageLoader`):** All asset directories, drag-and-drop `.eats` files, and Web `?gist=` bundles execute through `EatsPackageLoader` (`src/game/eats_package_loader.cpp`), registering assets into their respective runtime registries (`GameRegistry`, `ThemeRegistry`, `DeckRegistry`, `CardBackRegistry`, `SoundRegistry`, `AmbienceRegistry`, `PostFxRegistry`, `PresetRegistry`, `MusicRegistry`).
- **Multi-File Gists (`?gist=<GIST_ID>`):** The web client fetches every `.eats` file in a Gist, stages them into the virtual filesystem, registers all declared assets, and auto-launches the bundled game or series (or a specific game via `&game=<id>`).
- **Backward Compatibility:** Convenience aliases (`sol.set_theme`, `sol.set_deck`, `sol.set_postfx`, `sol.add_card_back`, `ambience.define_environment`) remain supported alongside the canonical `sol.define_*` API.
