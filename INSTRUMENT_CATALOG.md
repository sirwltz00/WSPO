# Instrument catalogue

The picker retains entries for planned instruments. The **Sound engine available** status is not maintained manually: it comes from the native C++ registry discovered at build time.

| Category | Instruments |
| --- | --- |
| Bowed strings | Cello, Double Bass, Viola, Violin |
| Brass | Euphonium, French Horn, Trombone, Trumpet, Tuba |
| Keyboards | Electric Piano, Organ, Piano |
| Percussions | Bass Drum, Cymbals, Mallets, Snare Drum, Timpani |
| Plucked strings | Acoustic Guitar, Bass Guitar, Electric Guitar, Harp |
| Woodwinds | Bassoon, Clarinet, Flute, Oboe |

## Current engines

- **Viola** — independent C3/G3/D4/A4 string profiles, viola-specific string friction and bow response, resonant wooden body model, and the shared bowed-string articulation/performance system.
- **Violin** — independent G3/D4/A4/E5 string profiles, violin-specific friction and bow response, body model, and the shared bowed-string articulation/performance system.

All other files in `app/src/main/cpp/instruments/` remain placeholders until they contain an actual synthesizer implementation. A placeholder is still visible in the picker, but its notes are skipped for playback and export.

## Adding another playable instrument

1. Implement the engine in `app/src/main/cpp/instruments/<id>.h` and include `../engine/instrument_api.h`.
2. Give the instrument its own namespace and implement a class derived from `wspo::Instrument` with `resonator`, `render`, `perform`, and `autoBend` methods.
3. Add the six metadata macros shown in `INSTRUMENT_IMPLEMENTATION.md` at the end of the header.
4. Use one of the existing picker categories, or provide another category string.

CMake detects the metadata and regenerates `engine/instrument_catalog.generated.h`. The native engine becomes available to rendering and live playback, and the Android picker automatically updates its availability. If the ID is new, the native name/category/range are also added to the picker without a separate availability flag or manual engine-index mapping.

Projects store instrument IDs per track, so adding or reordering engines does not change saved projects.
