# Local to-do list
- card style support for Spanish cards. original deck art is cc0: https://en.wikipedia.org/wiki/Spanish-suited_playing_cards
- environmental shadows: subtractive blend mode
- eatsdither; dither shader + procedural library for easy reuse across eatsbits apps
- c header style apis from solengine
- Unsocial Score. Similar to badges in Steam and other platforms, Unsocial Scoring tracks player's use of the engine. Deck config, background choices, etc. Players earn points from being unsocial. Is this worth considering?

- stat cards and badges look terrible in 360p mode and visuals are disparate across higher res and this low res mode. can we based sizes of elements on our monospace font's metrics when in lower res modes?

Docs don't really cover sounds and ambience very well. These systems can handle a very broad range of sounds but we don't really provide details on how to make use of them.
Example, https://solitaireengine.org/docs/engine/audio:
We see stuff like this in json:
`generator: "noise",`

Or more complex:
```
    acoustics: {
        preset: "woodland",
        open_air: 0.80,
        reflection_gain: 0.03,
        room_size_ms: 28.0,
        wall_damping_hz: 2600.0
    },
    layers: [
        {
            name: "Fire Rumble",
            type: "noise_bed",
            color: "brown",
            filter: "lowpass",
            cutoff: 280.0,
            q: 0.707,
            gain: 0.36
        }
    ]
```
We don't have any of that documented, no details on the available generators, types, acoustics, etc.

- card throwing game
- from PySol, filter by author/inventor
Need all games by David Parlett: https://www.parlettgames.uk/patience/


### RESEARCH
LADY CADOGAN'S Illustrated Games of Solitaire or Patience is public domain. Is it considered an authoritative source?

- User needs to be able to override all sounds via sound sets. Can user override Scoundrel and TriPeaks Infinite sounds?

## Language and Accessibility

## Fastest, simplest base configuration
We want this engine to load blazing fast for the first time. New users wouldn't see the advanced visuals but they would be treated with a super fast startup. We need to build the defaults for fast startup but still with elegant minimalism.

We're going with clockwork theme for the engine. So we'll want core assets following that theme.