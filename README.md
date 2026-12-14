# B34T

A drum machine that writes the beat. Pick a style, and B34T generates the groove across eight kit roles
(kick, snare, hat, open hat, perc, toms, cymbal, clap), varying it bar by bar the way real tracks do,
in any time signature. Swap in your own sounds per role until it works.

## Styles (first batch)

| Style | Sister styles |
|---|---|
| Trap | Atlanta, Rage, Memphis |
| UK Drill | UK Drill, NY Drill, Jerk |
| Grime | Eski, Skippy |
| UK Garage | 2-Step, 4x4, Speed Garage |
| Jungle | Amen, Ragga, Rollers |
| Gqom | Classic, Sgubhu, 3-Step |
| Halftime | Halftime, Halfstep, Neuro Halftime |
| Metal | Blast, Double Kick, Breakdown |

Plus presets in odd meters (7/8, 5/4, 13/16, 9/8 grouped 2+2+2+3, 13/5, A-B switches) and polyrhythms.

## How it works

- **Styles are rules, not loops.** Each role has a main pattern, alternatives, and rules for where variation
  may add, drop, move or roll hits. Accents (the backbeat) never move.
- **Variation** at 50% keeps about 60-75% of hits from one bar to the next and almost never repeats a bar
  exactly. At 0 the groove repeats exactly.
- **Any meter.** Patterns are written in 4/4 and read into the bar beat by beat, so jungle in 7/8 is
  generated, not cropped. Groupings (3+2+2) are typed per time signature. Odd denominators (/5, /7, /3)
  squeeze or stretch the whole bar.
- **A <-> B switch.** A for N bars, then B for N bars, with its own tempo (a speed ratio in Host mode).
- **Own cycles.** Any role can leave the style and play a Euclidean polyrhythm (N steps over the bar or over
  some beats) or polymeter (fixed-length steps that drift against the bar).
- **Your sounds.** Drop sounds or a folder on a role (up to 32). With several, Pick chooses which plays.
- **Outputs.** Each role can go to its own stereo output (enable them in FL's wrapper).
- **Drag MIDI** onto FL's playlist or piano roll (General MIDI drum notes).
- **MIDI in** plays the kit: GM drum notes, or C5-G5 in FL for the eight roles.
- Undo/redo (Ctrl+Z, Ctrl+Shift+Z), ? help tips, resizable window.

## Install (Windows)

Download `B34T-Windows-VST3` from the latest Actions run, close FL Studio, and copy `B34T.vst3` to
`C:\Program Files\Common Files\VST3\`.

## Build

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target B34T_VST3
```

Tests and the offline renderer: configure with `-DBT_BUILD_TESTS=ON`, then build `B34TTest` and `B34TRender`
(`B34TRender <out dir> [bars] [filter]` writes every style through the built-in kit).
